// Fill out your copyright notice in the Description page of Project Settings.

#include "Space/MemoryRoomSpaceSubsystem.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Space/MemoryRoomFadeActor.h"
#include "Space/MemoryRoomSpaceSaveGame.h"
#include "MemoryRoom.h"

UMemoryRoomSpaceSubsystem* UMemoryRoomSpaceSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UMemoryRoomSpaceSubsystem>() : nullptr;
}

bool UMemoryRoomSpaceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Play worlds only: the editor's own preview worlds have no player to fade.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMemoryRoomSpaceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// T8 fills this (start dark when arriving from another map)
}

void UMemoryRoomSpaceSubsystem::Deinitialize()
{
	if (AMemoryRoomFadeActor* Actor = FadeActor.Get())
	{
		Actor->Destroy();
	}
	FadeActor.Reset();
	PendingDarkCallback = nullptr;
	Super::Deinitialize();
}

TStatId UMemoryRoomSpaceSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMemoryRoomSpaceSubsystem, STATGROUP_Tickables);
}

FText UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(EMemoryRoomSpace Space)
{
	switch (Space)
	{
	case EMemoryRoomSpace::Hallway:
		return NSLOCTEXT("MemoryRoom", "SpaceHallway", "Hallway");
	case EMemoryRoomSpace::AlbumRoom:
		return NSLOCTEXT("MemoryRoom", "SpaceAlbumRoom", "Album Room");
	default:
		return NSLOCTEXT("MemoryRoom", "SpaceMeadow", "Meadow");
	}
}

void UMemoryRoomSpaceSubsystem::EnsureLoaded() const
{
	if (bLoaded)
	{
		return;
	}
	bLoaded = true;

	if (!UGameplayStatics::DoesSaveGameExist(UMemoryRoomSpaceSaveGame::SlotName(), 0))
	{
		return;
	}
	if (const UMemoryRoomSpaceSaveGame* SaveGame = Cast<UMemoryRoomSpaceSaveGame>(UGameplayStatics::LoadGameFromSlot(UMemoryRoomSpaceSaveGame::SlotName(), 0)))
	{
		CurrentSpace = SaveGame->LastSpace == static_cast<uint8>(EMemoryRoomSpace::Hallway) ? EMemoryRoomSpace::Hallway : EMemoryRoomSpace::Meadow;
		bStillMode = SaveGame->bStillMode;
	}
}

void UMemoryRoomSpaceSubsystem::Save() const
{
	UMemoryRoomSpaceSaveGame* SaveGame = Cast<UMemoryRoomSpaceSaveGame>(UGameplayStatics::CreateSaveGameObject(UMemoryRoomSpaceSaveGame::StaticClass()));
	if (!SaveGame)
	{
		return;
	}
	SaveGame->LastSpace = static_cast<uint8>(CurrentSpace);
	SaveGame->bStillMode = bStillMode;
	UGameplayStatics::AsyncSaveGameToSlot(SaveGame, UMemoryRoomSpaceSaveGame::SlotName(), 0);
}

EMemoryRoomSpace UMemoryRoomSpaceSubsystem::GetCurrentSpace() const
{
	EnsureLoaded();
	return CurrentSpace;
}

bool UMemoryRoomSpaceSubsystem::IsStillMode() const
{
	EnsureLoaded();
	return bStillMode;
}

void UMemoryRoomSpaceSubsystem::SetStillMode(bool bInStillMode)
{
	EnsureLoaded();
	if (bStillMode == bInStillMode)
	{
		return;
	}
	bStillMode = bInStillMode;
	Save();
	OnStillModeChanged.Broadcast(bStillMode);
}

void UMemoryRoomSpaceSubsystem::RequestSpace(EMemoryRoomSpace Space)
{
	EnsureLoaded();
	if (!IsSpaceAvailable(Space))
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("Space %d is not available; showing the meadow instead."), static_cast<int32>(Space));
		Space = EMemoryRoomSpace::Meadow;
	}
	if (IsSwitching() || Space == CurrentSpace)
	{
		return;
	}
	PendingSpace = Space;
	bPendingSpaceChange = true;
	PendingDarkCallback = nullptr;
	FadeInSecondsForThisDip = SwitchFadeInSeconds;
	EnsureFadeActor();
	StartPhase(EPhase::FadingOut, SwitchFadeOutSeconds);
}

void UMemoryRoomSpaceSubsystem::ToggleSpace()
{
	RequestSpace(GetCurrentSpace() == EMemoryRoomSpace::Meadow ? EMemoryRoomSpace::Hallway : EMemoryRoomSpace::Meadow);
}

void UMemoryRoomSpaceSubsystem::PlayDip(float OutSeconds, float InSeconds, TFunction<void()> OnDark)
{
	if (IsSwitching())
	{
		// Going dark already: run the callback at the darkest point of this fade too, rather
		// than stacking a second fade. Past that point the jump would show, so drop it.
		if (OnDark && Phase == EPhase::FadingOut)
		{
			if (PendingDarkCallback)
			{
				TFunction<void()> Earlier = MoveTemp(PendingDarkCallback);
				PendingDarkCallback = [Earlier = MoveTemp(Earlier), Later = MoveTemp(OnDark)]()
				{
					Earlier();
					Later();
				};
			}
			else
			{
				PendingDarkCallback = MoveTemp(OnDark);
			}
		}
		return;
	}
	bPendingSpaceChange = false;
	PendingDarkCallback = MoveTemp(OnDark);
	FadeInSecondsForThisDip = InSeconds;
	EnsureFadeActor();
	StartPhase(EPhase::FadingOut, OutSeconds);
}

void UMemoryRoomSpaceSubsystem::StartPhase(EPhase NewPhase, float Seconds)
{
	Phase = NewPhase;
	PhaseElapsed = 0.0f;
	PhaseSeconds = FMath::Max(Seconds, 0.0f);
}

void UMemoryRoomSpaceSubsystem::EnsureFadeActor()
{
	if (FadeActor.IsValid())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		FadeActor = World->SpawnActor<AMemoryRoomFadeActor>(AMemoryRoomFadeActor::StaticClass(), FTransform::Identity, Params);
	}
}

void UMemoryRoomSpaceSubsystem::ApplyFadeToActor()
{
	if (AMemoryRoomFadeActor* Actor = FadeActor.Get())
	{
		Actor->SetFadeAmount(FadeAmount);
	}
}

void UMemoryRoomSpaceSubsystem::Tick(float DeltaTime)
{
	if (Phase == EPhase::Idle)
	{
		return;
	}

	PhaseElapsed += DeltaTime;
	const float Alpha = PhaseSeconds > KINDA_SMALL_NUMBER ? FMath::Clamp(PhaseElapsed / PhaseSeconds, 0.0f, 1.0f) : 1.0f;

	switch (Phase)
	{
	case EPhase::FadingOut:
		FadeAmount = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
		if (Alpha >= 1.0f)
		{
			FadeAmount = 1.0f;
			// The darkest point: swap now, while nothing is visible.
			if (bPendingSpaceChange)
			{
				bPendingSpaceChange = false;
				CurrentSpace = PendingSpace;
				Save();
				OnSpaceChanged.Broadcast(CurrentSpace, false);
			}
			if (PendingDarkCallback)
			{
				TFunction<void()> Callback = MoveTemp(PendingDarkCallback);
				PendingDarkCallback = nullptr;
				Callback();
			}
			StartPhase(EPhase::Holding, SwitchHoldSeconds);
		}
		break;

	case EPhase::Holding:
		FadeAmount = 1.0f;
		if (Alpha >= 1.0f)
		{
			StartPhase(EPhase::FadingIn, FadeInSecondsForThisDip);
		}
		break;

	case EPhase::FadingIn:
		FadeAmount = FMath::InterpEaseInOut(1.0f, 0.0f, Alpha, 2.0f);
		if (Alpha >= 1.0f)
		{
			FadeAmount = 0.0f;
			Phase = EPhase::Idle;
		}
		break;

	default:
		break;
	}

	ApplyFadeToActor();
}

// ---- Overnight wave-0 stubs (T8 replaces these) ----

const FMemoryRoomSpaceInfo& UMemoryRoomSpaceSubsystem::GetSpaceInfo(EMemoryRoomSpace Space)
{
	// T8 fills this (the table below is the spec's; T8 may keep it)
	static const FMemoryRoomSpaceInfo SpaceInfoMeadow{ EMemoryRoomSpace::Meadow, NAME_None, false, true, NSLOCTEXT("MemoryRoom", "SpaceMeadow", "Meadow") };
	static const FMemoryRoomSpaceInfo SpaceInfoHallway{ EMemoryRoomSpace::Hallway, NAME_None, false, false, NSLOCTEXT("MemoryRoom", "SpaceHallway", "Hallway") };
	static const FMemoryRoomSpaceInfo SpaceInfoAlbumRoom{ EMemoryRoomSpace::AlbumRoom, FName(TEXT("/Game/Maps/AlbumRoom")), true, false, NSLOCTEXT("MemoryRoom", "SpaceAlbumRoom", "Album Room") };
	switch (Space)
	{
	case EMemoryRoomSpace::Hallway:
		return SpaceInfoHallway;
	case EMemoryRoomSpace::AlbumRoom:
		return SpaceInfoAlbumRoom;
	default:
		return SpaceInfoMeadow;
	}
}

bool UMemoryRoomSpaceSubsystem::IsSpaceAvailable(EMemoryRoomSpace Space) const
{
	// T8 fills this. Until then only the spaces that exist today are available.
	return Space == EMemoryRoomSpace::Meadow || Space == EMemoryRoomSpace::Hallway;
}

void UMemoryRoomSpaceSubsystem::HoldDark(FName Owner, float OutSeconds, TFunction<void()> OnDark)
{
	// T8 fills this. Until then no fade: the callback runs at once, like a direct reload.
	if (OnDark)
	{
		OnDark();
	}
}

void UMemoryRoomSpaceSubsystem::ReleaseDark(FName Owner, float InSeconds)
{
	// T8 fills this
}

void UMemoryRoomSpaceSubsystem::ReleaseAllDark(float InSeconds)
{
	// T8 fills this
}

bool UMemoryRoomSpaceSubsystem::IsHoldingDark() const
{
	// T8 fills this
	return false;
}
