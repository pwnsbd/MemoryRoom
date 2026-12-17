// Fill out your copyright notice in the Description page of Project Settings.

#include "Feedback/MemoryRoomFeedbackSubsystem.h"

#include "Containers/Ticker.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Haptics/HapticFeedbackEffect_Base.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Spaces/MemoryRoomThemeAsset.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"

DEFINE_LOG_CATEGORY(LogMemoryRoomFeedback);

static TAutoConsoleVariable<int32> CVarMRFeedback_Enabled(
	TEXT("mr.Feedback.Enabled"),
	1,
	TEXT("1 = sounds and haptics go through the feedback bus; 0 = the old theme cues play directly."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRFeedback_Haptics(
	TEXT("mr.Feedback.Haptics"),
	1,
	TEXT("1 = the feedback bus plays controller haptics; 0 = sound only."),
	ECVF_Default);

static TAutoConsoleVariable<float> CVarMRFeedback_HapticGain(
	TEXT("mr.Feedback.HapticGain"),
	0.6f,
	TEXT("Scales every haptic amplitude the feedback bus plays."),
	ECVF_Default);

namespace
{
	// One haptic per hand per 40 ms (architecture.md section 5).
	constexpr double MRFeedback_HapticSpacingSeconds = 0.04;

	constexpr int32 MRFeedback_EventCount = static_cast<int32>(EMemoryRoomFeedback::Count);

	// 0 = left, 1 = right, -1 = no controller hand.
	int32 MRFeedback_HandIndex(EControllerHand Hand)
	{
		switch (Hand)
		{
		case EControllerHand::Left: return 0;
		case EControllerHand::Right: return 1;
		default: return -1;
		}
	}

	// Debounce slot: 0 left, 1 right, 2 any/other.
	int32 MRFeedback_DebounceSlot(EControllerHand Hand)
	{
		const int32 Index = MRFeedback_HandIndex(Hand);
		return Index >= 0 ? Index : 2;
	}

	FName MRFeedback_RowName(EMemoryRoomFeedback Event)
	{
		const UEnum* Enum = StaticEnum<EMemoryRoomFeedback>();
		return Enum ? FName(*Enum->GetNameStringByValue(static_cast<int64>(Event))) : NAME_None;
	}

	// Which variant plays: a requested in-range index wins; otherwise a random one that differs
	// from the last pick when there is more than one.
	int32 MRFeedback_PickVariant(int32 Count, int32 Requested, int32 Last)
	{
		if (Count <= 0)
		{
			return INDEX_NONE;
		}
		if (Requested >= 0 && Requested < Count)
		{
			return Requested;
		}
		if (Count == 1)
		{
			return 0;
		}
		int32 Pick = FMath::RandRange(0, Count - 2);
		if (Last >= 0 && Last < Count && Pick >= Last)
		{
			++Pick;
		}
		return Pick;
	}

	// True when this (event, hand) played too recently.
	bool MRFeedback_IsDebounced(double Now, double LastPlay, float MinInterval)
	{
		return LastPlay > -1.0e8 && MinInterval > 0.f && (Now - LastPlay) < MinInterval;
	}

	// True when a haptic on this hand is still inside the 40 ms spacing window.
	bool MRFeedback_HapticTooSoon(double Now, double LastHaptic)
	{
		return LastHaptic > -1.0e8 && (Now - LastHaptic) < MRFeedback_HapticSpacingSeconds;
	}
}

struct FMemoryRoomFeedbackSubsystemState
{
	// Last play time per (event, hand slot).
	double LastPlay[MRFeedback_EventCount][3];
	int32 LastVariant[MRFeedback_EventCount];
	bool bWarned[MRFeedback_EventCount];

	// Per controller hand: last haptic start, and when a value haptic must be stopped (<0 = none).
	double LastHaptic[2];
	double StopAt[2];
	FTSTicker::FDelegateHandle StopTicker;

	FMemoryRoomFeedbackSubsystemState()
	{
		for (int32 Event = 0; Event < MRFeedback_EventCount; ++Event)
		{
			for (int32 Slot = 0; Slot < 3; ++Slot)
			{
				LastPlay[Event][Slot] = -1.0e9;
			}
			LastVariant[Event] = INDEX_NONE;
			bWarned[Event] = false;
		}
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			LastHaptic[Hand] = -1.0e9;
			StopAt[Hand] = -1.0;
		}
	}
};

UMemoryRoomFeedbackSubsystem::UMemoryRoomFeedbackSubsystem()
{
	State = MakePimpl<FMemoryRoomFeedbackSubsystemState>();
}

UMemoryRoomFeedbackSubsystem* UMemoryRoomFeedbackSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UMemoryRoomFeedbackSubsystem>() : nullptr;
}

void UMemoryRoomFeedbackSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Stats = FMemoryRoomFeedbackStats();
	State = MakePimpl<FMemoryRoomFeedbackSubsystemState>();
}

void UMemoryRoomFeedbackSubsystem::Deinitialize()
{
	if (State.IsValid())
	{
		if (State->StopTicker.IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(State->StopTicker);
			State->StopTicker.Reset();
		}
		// Do not leave a value haptic buzzing past the world.
		const UWorld* World = GetWorld();
		APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
		for (int32 Hand = 0; Hand < 2; ++Hand)
		{
			if (PC && State->StopAt[Hand] >= 0.0)
			{
				PC->SetHapticsByValue(0.f, 0.f, Hand == 0 ? EControllerHand::Left : EControllerHand::Right);
			}
			State->StopAt[Hand] = -1.0;
		}
	}
	Super::Deinitialize();
}

bool UMemoryRoomFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Play worlds only: editor preview worlds have no player to hear or feel anything.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMemoryRoomFeedbackSubsystem::IsEnabled() const
{
	return CVarMRFeedback_Enabled.GetValueOnGameThread() != 0;
}

void UMemoryRoomFeedbackSubsystem::Play(EMemoryRoomFeedback Event, const FMemoryRoomFeedbackContext& Ctx)
{
	const int32 EventIndex = static_cast<int32>(Event);
	if (!IsEnabled() || Event == EMemoryRoomFeedback::None || EventIndex < 0 || EventIndex >= MRFeedback_EventCount)
	{
		return;
	}

	++Stats.Requests;

	const UWorld* World = GetWorld();
	const double Now = TimeSourceForTests ? TimeSourceForTests()
		: (World ? static_cast<double>(World->GetTimeSeconds()) : FPlatformTime::Seconds());

	const bool bWantSound = !Ctx.Location.IsNearlyZero();
	const FName RowName = MRFeedback_RowName(Event);
	const FMemoryRoomFeedbackRow* Row = (FeedbackTable && !RowName.IsNone())
		? FeedbackTable->FindRow<FMemoryRoomFeedbackRow>(RowName, TEXT("MemoryRoomFeedback"), false)
		: nullptr;

	if (!Row)
	{
		// No table or no row: the theme's single cue slots, exactly as before the bus existed.
		if (!bWantSound)
		{
			return;
		}
		const UMemoryRoomThemeAsset* Theme = ThemeFallback.Get();
		if (!Theme)
		{
			return;
		}
		USoundBase* Cue = nullptr;
		float Volume = 1.f;
		switch (Event)
		{
		case EMemoryRoomFeedback::ScrollWhoosh:
			Cue = Theme->Audio.ScrollWhoosh;
			Volume = Theme->Audio.ScrollWhooshVolume;
			break;
		case EMemoryRoomFeedback::PhotoHover:
			Cue = Theme->Audio.HoverChime;
			Volume = Theme->Audio.HoverChimeVolume;
			break;
		case EMemoryRoomFeedback::PhotoGrab:
			Cue = Theme->Audio.GrabTone;
			Volume = Theme->Audio.GrabToneVolume;
			break;
		default:
			break;
		}
		if (!Cue)
		{
			return;
		}
		++Stats.SoundsFromTheme;
		if (World)
		{
			Volume = FMath::Max(Volume, 0.f);
			UGameplayStatics::PlaySoundAtLocation(World, Cue, Ctx.Location, Volume);
		}
		return;
	}

	// Debounce per (event, hand), using the row's own interval.
	double& LastPlay = State->LastPlay[EventIndex][MRFeedback_DebounceSlot(Ctx.Hand)];
	if (MRFeedback_IsDebounced(Now, LastPlay, Row->MinIntervalSeconds))
	{
		++Stats.Debounced;
		return;
	}
	LastPlay = Now;

	if (bWantSound && Row->Sounds.Num() > 0)
	{
		const int32 Pick = MRFeedback_PickVariant(Row->Sounds.Num(), Ctx.Variant, State->LastVariant[EventIndex]);
		State->LastVariant[EventIndex] = Pick;
		USoundBase* Sound = Row->Sounds.IsValidIndex(Pick) ? Row->Sounds[Pick].LoadSynchronous() : nullptr;
		if (!Sound)
		{
			if (!State->bWarned[EventIndex])
			{
				State->bWarned[EventIndex] = true;
				UE_LOG(LogMemoryRoomFeedback, Warning, TEXT("Feedback %s: sound variant %d is missing; staying silent."),
					*RowName.ToString(), Pick);
			}
		}
		else
		{
			++Stats.SoundsFromTable;
			if (World)
			{
				const float Volume = FMath::Max(Row->VolumeMultiplier * Ctx.Intensity, 0.f);
				const float Jitter = FMath::Max(Row->PitchJitter, 0.f);
				const float Pitch = 1.f + (Jitter > 0.f ? FMath::FRandRange(-Jitter, Jitter) : 0.f);
				USoundAttenuation* Attenuation = Row->Attenuation.LoadSynchronous();
				USoundConcurrency* Concurrency = Row->Concurrency.LoadSynchronous();
				if (Ctx.bSpatial && Row->bSpatial)
				{
					UGameplayStatics::PlaySoundAtLocation(World, Sound, Ctx.Location, FRotator(0.f, 0.f, 0.f),
						Volume, Pitch, 0.f, Attenuation, Concurrency);
				}
				else
				{
					UGameplayStatics::PlaySound2D(World, Sound, Volume, Pitch, 0.f, Concurrency);
				}
			}
		}
	}

	// Haptics: controllers only, never for a bare-hand source, never when silenced by CVar.
	if (CVarMRFeedback_Haptics.GetValueOnGameThread() == 0)
	{
		return;
	}
	const int32 HandIndex = MRFeedback_HandIndex(Ctx.Hand);
	const bool bHasHaptic = Row->HapticEffect.ToSoftObjectPath().IsValid()
		|| (Row->HapticAmplitude > 0.f && Row->HapticSeconds > 0.f);
	if (HandIndex < 0 || !bHasHaptic)
	{
		return;
	}
	if (Ctx.Source == EMemoryRoomPointerSource::Hand)
	{
		++Stats.HapticsSkippedHandSource;
		return;
	}
	if (MRFeedback_HapticTooSoon(Now, State->LastHaptic[HandIndex]))
	{
		++Stats.HapticsDropped;
		return;
	}
	State->LastHaptic[HandIndex] = Now;
	++Stats.HapticsPlayed;

	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!PC)
	{
		return;
	}
	const EControllerHand Hand = HandIndex == 0 ? EControllerHand::Left : EControllerHand::Right;
	const float Gain = FMath::Max(CVarMRFeedback_HapticGain.GetValueOnGameThread(), 0.f) * FMath::Max(Ctx.Intensity, 0.f);
	if (UHapticFeedbackEffect_Base* Effect = Row->HapticEffect.LoadSynchronous())
	{
		PC->PlayHapticEffect(Effect, Hand, Gain, false);
		return;
	}

	PC->SetHapticsByValue(FMath::Clamp(Row->HapticFrequency, 0.f, 1.f), FMath::Clamp(Row->HapticAmplitude * Gain, 0.f, 1.f), Hand);
	State->StopAt[HandIndex] = Now + Row->HapticSeconds;
	if (!State->StopTicker.IsValid())
	{
		// One shared ticker while any value haptic runs; it removes itself when both hands are idle.
		TWeakObjectPtr<UMemoryRoomFeedbackSubsystem> WeakThis(this);
		State->StopTicker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateLambda([WeakThis](float) -> bool
			{
				UMemoryRoomFeedbackSubsystem* Self = WeakThis.Get();
				if (!Self || !Self->State.IsValid())
				{
					return false;
				}
				const UWorld* TickWorld = Self->GetWorld();
				const double TickNow = Self->TimeSourceForTests ? Self->TimeSourceForTests()
					: (TickWorld ? static_cast<double>(TickWorld->GetTimeSeconds()) : FPlatformTime::Seconds());
				APlayerController* TickPC = TickWorld ? UGameplayStatics::GetPlayerController(TickWorld, 0) : nullptr;
				bool bAnyActive = false;
				for (int32 H = 0; H < 2; ++H)
				{
					double& StopAt = Self->State->StopAt[H];
					if (StopAt < 0.0)
					{
						continue;
					}
					if (TickNow >= StopAt)
					{
						if (TickPC)
						{
							TickPC->SetHapticsByValue(0.f, 0.f, H == 0 ? EControllerHand::Left : EControllerHand::Right);
						}
						StopAt = -1.0;
					}
					else
					{
						bAnyActive = true;
					}
				}
				if (!bAnyActive)
				{
					Self->State->StopTicker.Reset();
				}
				return bAnyActive;
			}), 0.f);
	}
}

void UMemoryRoomFeedbackSubsystem::PlayAt(EMemoryRoomFeedback Event, FVector Location, EControllerHand Hand)
{
	FMemoryRoomFeedbackContext Ctx;
	Ctx.Location = Location;
	Ctx.Hand = Hand;
	Play(Event, Ctx);
}

void UMemoryRoomFeedbackSubsystem::SetTable(UDataTable* Table)
{
	FeedbackTable = Table;
	LoadedAssets.Reset();
	if (!Table)
	{
		return;
	}

	// Load every row's assets now so the first play has no hitch; keep them alive in LoadedAssets.
	Table->ForeachRow<FMemoryRoomFeedbackRow>(TEXT("MemoryRoomFeedback"),
		[this](const FName& Key, const FMemoryRoomFeedbackRow& Row)
		{
			for (const TSoftObjectPtr<USoundBase>& Soft : Row.Sounds)
			{
				if (Soft.IsNull())
				{
					continue;
				}
				if (USoundBase* Sound = Soft.LoadSynchronous())
				{
					LoadedAssets.AddUnique(Sound);
				}
				else
				{
					UE_LOG(LogMemoryRoomFeedback, Warning, TEXT("Feedback row %s: sound %s did not load."),
						*Key.ToString(), *Soft.ToString());
				}
			}
			if (!Row.Attenuation.IsNull())
			{
				LoadedAssets.AddUnique(Row.Attenuation.LoadSynchronous());
			}
			if (!Row.Concurrency.IsNull())
			{
				LoadedAssets.AddUnique(Row.Concurrency.LoadSynchronous());
			}
			if (!Row.HapticEffect.IsNull())
			{
				LoadedAssets.AddUnique(Row.HapticEffect.LoadSynchronous());
			}
		});
	LoadedAssets.RemoveAll([](const TObjectPtr<UObject>& Asset) { return Asset == nullptr; });
}

void UMemoryRoomFeedbackSubsystem::SetThemeFallback(const UMemoryRoomThemeAsset* Theme)
{
	ThemeFallback = Theme;
}

void UMemoryRoomFeedbackSubsystem::SetTimeSourceForTests(TFunction<double()> InTimeSource)
{
	TimeSourceForTests = MoveTemp(InTimeSource);
}
