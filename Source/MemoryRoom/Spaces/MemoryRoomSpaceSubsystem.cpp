// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomSpaceSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Spaces/MemoryRoomFadeActor.h"
#include "Spaces/MemoryRoomSpaceSaveGame.h"
#include "Spaces/MemoryRoomTravelSubsystem.h"
#include "MemoryRoom.h"

static TAutoConsoleVariable<int32> CVarMRSpaces_AlbumRoom(
	TEXT("mr.Spaces.AlbumRoom"),
	1,
	TEXT("1 = the Album Room (its own map) can be chosen; 0 = requests and a saved Album Room fall back to the Meadow."),
	ECVF_Default);

/**
 * Dark holds and map travel (overnight T8). Holds are counted per owner; the view stays dark
 * while any owner holds it, and each owner is let go after MaxHoldDarkSeconds whatever happens.
 */
struct FMemoryRoomSpaceOvernightState
{
	struct FHold
	{
		int32 Count = 0;
		double StartSeconds = 0.0;
	};

	TMap<FName, FHold> Holds;
	// OnDark callbacks waiting for the card to reach full dark, with the owner that asked.
	TArray<TPair<FName, TFunction<void()>>> DarkCallbacks;

	// 0 = clear, 1 = dark; eased into the fade amount.
	float HoldProgress = 0.0f;
	float HoldOutSeconds = 0.3f;
	float HoldInSeconds = 0.45f;
	// The switch/dip fade of the existing phases; the card shows the larger of the two.
	float DipAmount = 0.0f;

	bool bStartupResolved = false;
	FName CurrentMap = NAME_None;
	TMap<FName, bool> MapExists;

	bool bTravelling = false;
	bool bTravelIssued = false;
	EMemoryRoomSpace TravelFrom = EMemoryRoomSpace::Meadow;
	bool bAutoTravelQueued = false;
	EMemoryRoomSpace AutoTravelSpace = EMemoryRoomSpace::Meadow;

	FDelegateHandle BeginPlayHandle;

	static FName TravelOwner()
	{
		static const FName MRSpaceSub_TravelOwner(TEXT("SpaceTravel"));
		return MRSpaceSub_TravelOwner;
	}

	static FMemoryRoomSpaceOvernightState& Get(const UMemoryRoomSpaceSubsystem& Self)
	{
		UMemoryRoomSpaceSubsystem& Mutable = const_cast<UMemoryRoomSpaceSubsystem&>(Self);
		if (!Mutable.OvernightState.IsValid())
		{
			Mutable.OvernightState = MakePimpl<FMemoryRoomSpaceOvernightState>();
		}
		return *Mutable.OvernightState;
	}

	static int32 ToMs(double Seconds)
	{
		return FMath::RoundToInt(Seconds * 1000.0);
	}

	// Push the larger of the dip and the hold to the card. The card is only spawned once the world
	// plays: one spawned earlier would make its texture clear at BeginPlay.
	static void Refresh(UMemoryRoomSpaceSubsystem& Self)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		const float HoldAmount = S.HoldProgress >= 1.0f ? 1.0f : FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp(S.HoldProgress, 0.0f, 1.0f), 2.0f);
		Self.FadeAmount = FMath::Max(S.DipAmount, HoldAmount);
		if (Self.FadeAmount > 0.0f)
		{
			const UWorld* World = Self.GetWorld();
			if (World && World->HasBegunPlay())
			{
				Self.EnsureFadeActor();
			}
		}
		Self.ApplyFadeToActor();
	}

	static void FireDarkCallbacks(UMemoryRoomSpaceSubsystem& Self)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		if (S.DarkCallbacks.Num() == 0)
		{
			return;
		}
		TArray<TPair<FName, TFunction<void()>>> Ready = MoveTemp(S.DarkCallbacks);
		S.DarkCallbacks.Reset();
		for (TPair<FName, TFunction<void()>>& Entry : Ready)
		{
			if (Entry.Value)
			{
				Entry.Value();
			}
		}
	}

	// A travel hold ended without the world going away: the map never opened. Undo the choice.
	static void OnTravelHoldEnded(UMemoryRoomSpaceSubsystem& Self)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		if (!S.bTravelling)
		{
			return;
		}
		if (S.bTravelIssued)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("[Space] Travel did not happen; staying in the %s."), *UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(S.TravelFrom).ToString());
			Self.CurrentSpace = S.TravelFrom;
			Self.Save();
			if (UMemoryRoomTravelSubsystem* Travel = UMemoryRoomTravelSubsystem::Get(&Self))
			{
				Travel->ClearPendingArrival();
			}
		}
		S.bTravelling = false;
		S.bTravelIssued = false;
	}

	// Drop Owner's hold entirely. Returns false when it held nothing.
	static bool RemoveHold(UMemoryRoomSpaceSubsystem& Self, FName Owner)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		if (S.Holds.Remove(Owner) == 0)
		{
			return false;
		}
		S.DarkCallbacks.RemoveAll([Owner](const TPair<FName, TFunction<void()>>& Entry) { return Entry.Key == Owner; });
		if (Owner == TravelOwner())
		{
			OnTravelHoldEnded(Self);
		}
		return true;
	}

	static void StartFadeIn(UMemoryRoomSpaceSubsystem& Self, float InSeconds)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		if (S.Holds.Num() > 0)
		{
			return;
		}
		S.HoldInSeconds = FMath::Max(InSeconds, 0.0f);
		if (S.HoldInSeconds <= KINDA_SMALL_NUMBER)
		{
			S.HoldProgress = 0.0f;
		}
		Refresh(Self);
	}

	static void TickHolds(UMemoryRoomSpaceSubsystem& Self, float DeltaTime)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);

		if (S.Holds.Num() > 0)
		{
			const double Now = FMemoryRoomSpaceRules::Now();
			TArray<FName, TInlineAllocator<4>> Expired;
			for (const TPair<FName, FHold>& Pair : S.Holds)
			{
				if (FMemoryRoomSpaceRules::IsHoldExpired(Pair.Value.StartSeconds, Now, Self.MaxHoldDarkSeconds))
				{
					Expired.Add(Pair.Key);
				}
			}
			for (const FName Owner : Expired)
			{
				const FHold* Hold = S.Holds.Find(Owner);
				const int32 HeldMs = Hold ? ToMs(Now - Hold->StartSeconds) : 0;
				if (RemoveHold(Self, Owner))
				{
					UE_LOG(LogMemoryRoom, Warning, TEXT("[Space] HoldDark watchdog released owner=%s ms=%d max_ms=%d holds=%d"),
						*Owner.ToString(), HeldMs, ToMs(Self.MaxHoldDarkSeconds), S.Holds.Num());
				}
			}
			if (Expired.Num() > 0)
			{
				StartFadeIn(Self, Self.SwitchFadeInSeconds);
			}
		}

		if (S.Holds.Num() > 0)
		{
			if (S.HoldProgress < 1.0f)
			{
				S.HoldProgress = S.HoldOutSeconds > KINDA_SMALL_NUMBER ? FMath::Min(1.0f, S.HoldProgress + DeltaTime / S.HoldOutSeconds) : 1.0f;
			}
			if (S.HoldProgress >= 1.0f)
			{
				FireDarkCallbacks(Self);
			}
		}
		else if (S.HoldProgress > 0.0f)
		{
			S.HoldProgress = S.HoldInSeconds > KINDA_SMALL_NUMBER ? FMath::Max(0.0f, S.HoldProgress - DeltaTime / S.HoldInSeconds) : 0.0f;
		}
	}

	static void DoTravel(UMemoryRoomSpaceSubsystem& Self, EMemoryRoomSpace Space, bool bAutomatic)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		UMemoryRoomTravelSubsystem* Travel = UMemoryRoomTravelSubsystem::Get(&Self);
		if (Travel && Travel->TravelToSpace(&Self, Space, FMemoryRoomSpaceRules::MapForSpace(Space), bAutomatic))
		{
			S.bTravelIssued = true;
			return;
		}
		if (!Travel)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("[Space] No travel subsystem; cannot open the %s."), *UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Space).ToString());
		}
		// Nothing opened: put the choice back (an automatic travel saved nothing) and clear the view.
		S.bTravelIssued = false;
		Self.CurrentSpace = S.TravelFrom;
		if (!bAutomatic)
		{
			Self.Save();
		}
		Self.ReleaseDark(TravelOwner(), Self.SwitchFadeInSeconds);
	}

	// Fade out under the travel hold, save the choice at full dark, then open the map.
	static void BeginTravel(UMemoryRoomSpaceSubsystem& Self, EMemoryRoomSpace Space)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		S.bTravelling = true;
		S.bTravelIssued = false;
		S.TravelFrom = Self.CurrentSpace;
		UMemoryRoomSpaceSubsystem* SelfPtr = &Self;
		Self.HoldDark(TravelOwner(), Self.SwitchFadeOutSeconds, [SelfPtr, Space]()
		{
			SelfPtr->CurrentSpace = Space;
			SelfPtr->Save();
			DoTravel(*SelfPtr, Space, false);
		});
	}

	// Decide once per world which space it shows, whether it starts dark and whether it travels.
	// Needs the game instance (worlds without one, such as the engine's start-up dummy world, keep
	// today's behaviour and never travel).
	static void ResolveStartup(UMemoryRoomSpaceSubsystem& Self)
	{
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		if (S.bStartupResolved)
		{
			return;
		}
		const UWorld* World = Self.GetWorld();
		UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		if (!GameInstance)
		{
			return;
		}
		S.bStartupResolved = true;
		Self.EnsureLoaded();

		S.CurrentMap = FMemoryRoomSpaceRules::NormalizeMapName(World->GetPackage()->GetName());
		UMemoryRoomTravelSubsystem* Travel = GameInstance->GetSubsystem<UMemoryRoomTravelSubsystem>();

		FMemoryRoomStartupInput Input;
		Input.CurrentMap = S.CurrentMap;
		Input.SavedSpace = Self.CurrentSpace;
		Input.bSavedSpaceAvailable = Self.IsSpaceAvailable(Self.CurrentSpace);
		Input.bHasArrival = Travel && Travel->ConsumeArrival(Input.Arrival);
		Input.bAutoTravelUsed = !Travel || Travel->HasUsedAutoTravel();

		const FMemoryRoomStartupDecision Decision = FMemoryRoomSpaceRules::DecideStartup(Input);
		const EMemoryRoomSpace Wanted = Input.bHasArrival ? Input.Arrival.Space : Input.SavedSpace;
		Self.CurrentSpace = Decision.ShowSpace;

		if (Decision.bFellBack)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("[Space] The %s is not available here (map=%s); showing the %s instead."),
				*UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Wanted).ToString(), *S.CurrentMap.ToString(),
				*UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Decision.ShowSpace).ToString());
		}
		if (Decision.bResave)
		{
			Self.Save();
		}
		UE_LOG(LogMemoryRoom, Log, TEXT("[Space] Startup map=%s show=%s arrival=%d dark=%d travel=%d"),
			*S.CurrentMap.ToString(), *UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Decision.ShowSpace).ToString(),
			Input.bHasArrival ? 1 : 0, Decision.bStartDark ? 1 : 0, Decision.bTravel ? 1 : 0);

		if (Decision.bTravel)
		{
			// Dark under the travel hold, so a reveal in this world cannot uncover the meadow first.
			S.bTravelling = true;
			S.bTravelIssued = false;
			S.TravelFrom = Decision.ShowSpace;
			S.bAutoTravelQueued = true;
			S.AutoTravelSpace = Decision.TravelSpace;
			Self.HoldDark(TravelOwner(), 0.0f, nullptr);
			if (World->HasBegunPlay())
			{
				OnWorldBeganPlay(Self);
			}
		}
		else if (Decision.bStartDark)
		{
			UMemoryRoomTravelSubsystem::ApplyArrivalDark(Self);
		}
	}

	// The pawn exists now: put the card in front of it (already dark) and run a queued travel.
	static void OnWorldBeganPlay(UMemoryRoomSpaceSubsystem& Self)
	{
		ResolveStartup(Self);
		FMemoryRoomSpaceOvernightState& S = Get(Self);
		if (S.Holds.Num() > 0 || S.HoldProgress > 0.0f)
		{
			Refresh(Self);
		}
		if (S.bAutoTravelQueued)
		{
			S.bAutoTravelQueued = false;
			DoTravel(Self, S.AutoTravelSpace, true);
		}
	}
};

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
	FMemoryRoomSpaceOvernightState& State = FMemoryRoomSpaceOvernightState::Get(*this);
	if (UWorld* World = GetWorld())
	{
		State.BeginPlayHandle = World->OnWorldBeginPlay.AddWeakLambda(this, [this]()
		{
			FMemoryRoomSpaceOvernightState::OnWorldBeganPlay(*this);
		});
	}
	// Arriving from another map starts dark here, before any frame is drawn.
	FMemoryRoomSpaceOvernightState::ResolveStartup(*this);
}

void UMemoryRoomSpaceSubsystem::Deinitialize()
{
	if (OvernightState.IsValid())
	{
		// Leaving play (or the map, after a travel) lets go of every hold. The world is going, so
		// no callback runs and a travel in flight is not undone.
		FMemoryRoomSpaceOvernightState& State = *OvernightState;
		if (State.Holds.Num() > 0)
		{
			UE_LOG(LogMemoryRoom, Log, TEXT("[Space] ReleaseAllDark owners=%d in_ms=0 reason=EndPlay"), State.Holds.Num());
		}
		State.Holds.Reset();
		State.DarkCallbacks.Reset();
		State.HoldProgress = 0.0f;
		State.bTravelling = false;
		State.bAutoTravelQueued = false;
		if (UWorld* World = GetWorld())
		{
			World->OnWorldBeginPlay.Remove(State.BeginPlayHandle);
		}
		State.BeginPlayHandle.Reset();
	}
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
	if (!bLoaded)
	{
		bLoaded = true;
		if (UGameplayStatics::DoesSaveGameExist(UMemoryRoomSpaceSaveGame::SlotName(), 0))
		{
			if (const UMemoryRoomSpaceSaveGame* SaveGame = Cast<UMemoryRoomSpaceSaveGame>(UGameplayStatics::LoadGameFromSlot(UMemoryRoomSpaceSaveGame::SlotName(), 0)))
			{
				CurrentSpace = SaveGame->LastSpace <= static_cast<uint8>(EMemoryRoomSpace::AlbumRoom) ? static_cast<EMemoryRoomSpace>(SaveGame->LastSpace) : EMemoryRoomSpace::Meadow;
				bStillMode = SaveGame->bStillMode;
			}
		}
	}
	// Which space this world shows depends on its map and any travel that opened it, not only on
	// the save. Runs once per world.
	FMemoryRoomSpaceOvernightState::ResolveStartup(const_cast<UMemoryRoomSpaceSubsystem&>(*this));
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
		Space = FMemoryRoomSpaceRules::FallbackIfUnavailable(Space, false);
	}
	FMemoryRoomSpaceOvernightState& State = FMemoryRoomSpaceOvernightState::Get(*this);
	if (IsSwitching() || State.bTravelling || Space == CurrentSpace)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const FName CurrentMap = World ? FMemoryRoomSpaceRules::NormalizeMapName(World->GetPackage()->GetName()) : NAME_None;
	if (FMemoryRoomSpaceRules::NeedsTravel(Space, CurrentMap))
	{
		// Another map: dark card in, save, OpenLevel. The next world arrives dark.
		FMemoryRoomSpaceOvernightState::BeginTravel(*this, Space);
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
	FMemoryRoomSpaceOvernightState& State = FMemoryRoomSpaceOvernightState::Get(*this);
	const bool bDarkHoldActive = State.Holds.Num() > 0 || State.HoldProgress > 0.0f;
	if (Phase == EPhase::Idle && !bDarkHoldActive && State.DipAmount <= 0.0f)
	{
		return;
	}

	FMemoryRoomSpaceOvernightState::TickHolds(*this, DeltaTime);
	if (Phase == EPhase::Idle)
	{
		State.DipAmount = 0.0f;
		FMemoryRoomSpaceOvernightState::Refresh(*this);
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
				// A space switch lets go of every dark hold (the switch's own dip covers the swap).
				if (IsHoldingDark())
				{
					ReleaseAllDark(SwitchFadeInSeconds);
				}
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

	// The phases above write only the dip; the card shows the larger of the dip and any hold.
	State.DipAmount = Phase == EPhase::Idle ? 0.0f : FadeAmount;
	FMemoryRoomSpaceOvernightState::Refresh(*this);
}

// ---- Overnight: space table, dark holds, map travel (T8) ----

const FMemoryRoomSpaceInfo& UMemoryRoomSpaceSubsystem::GetSpaceInfo(EMemoryRoomSpace Space)
{
	// Meadow and Hallway share the Meadow map (hallway 500 m below); the Album Room is its own map.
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
	const FName MapPackage = GetSpaceInfo(Space).MapPackage;
	if (MapPackage.IsNone())
	{
		return FMemoryRoomSpaceRules::IsAvailable(Space, true, true);
	}
	const bool bSwitchOn = Space != EMemoryRoomSpace::AlbumRoom || CVarMRSpaces_AlbumRoom.GetValueOnGameThread() != 0;
	if (!bSwitchOn)
	{
		return false;
	}
	// Ask the package list once per world; the answer cannot change while it plays.
	FMemoryRoomSpaceOvernightState& State = FMemoryRoomSpaceOvernightState::Get(*this);
	bool* Cached = State.MapExists.Find(MapPackage);
	if (!Cached)
	{
		Cached = &State.MapExists.Add(MapPackage, FPackageName::DoesPackageExist(MapPackage.ToString()));
	}
	return FMemoryRoomSpaceRules::IsAvailable(Space, bSwitchOn, *Cached);
}

void UMemoryRoomSpaceSubsystem::HoldDark(FName Owner, float OutSeconds, TFunction<void()> OnDark)
{
	FMemoryRoomSpaceOvernightState& State = FMemoryRoomSpaceOvernightState::Get(*this);
	if (Owner.IsNone())
	{
		Owner = FName(TEXT("Unnamed"));
	}
	FMemoryRoomSpaceOvernightState::FHold& Hold = State.Holds.FindOrAdd(Owner);
	if (Hold.Count == 0)
	{
		// The watchdog counts from the owner's first hold; holding again does not extend it.
		Hold.StartSeconds = FMemoryRoomSpaceRules::Now();
	}
	++Hold.Count;
	State.HoldOutSeconds = FMath::Max(OutSeconds, 0.0f);
	UE_LOG(LogMemoryRoom, Log, TEXT("[Space] HoldDark owner=%s count=%d out_ms=%d holds=%d"),
		*Owner.ToString(), Hold.Count, FMemoryRoomSpaceOvernightState::ToMs(State.HoldOutSeconds), State.Holds.Num());

	if (OnDark)
	{
		State.DarkCallbacks.Emplace(Owner, MoveTemp(OnDark));
	}
	if (State.HoldOutSeconds <= KINDA_SMALL_NUMBER)
	{
		State.HoldProgress = 1.0f;
	}
	FMemoryRoomSpaceOvernightState::Refresh(*this);
	if (State.HoldProgress >= 1.0f)
	{
		// Already dark: no one waits a frame.
		FMemoryRoomSpaceOvernightState::FireDarkCallbacks(*this);
	}
}

void UMemoryRoomSpaceSubsystem::ReleaseDark(FName Owner, float InSeconds)
{
	if (!OvernightState.IsValid())
	{
		return;
	}
	FMemoryRoomSpaceOvernightState& State = *OvernightState;
	FMemoryRoomSpaceOvernightState::FHold* Hold = State.Holds.Find(Owner);
	if (!Hold)
	{
		return;
	}
	const int32 HeldMs = FMemoryRoomSpaceOvernightState::ToMs(FMemoryRoomSpaceRules::Now() - Hold->StartSeconds);
	--Hold->Count;
	const int32 Remaining = Hold->Count;
	if (Remaining <= 0)
	{
		FMemoryRoomSpaceOvernightState::RemoveHold(*this, Owner);
	}
	UE_LOG(LogMemoryRoom, Log, TEXT("[Space] ReleaseDark owner=%s count=%d held_ms=%d in_ms=%d holds=%d"),
		*Owner.ToString(), FMath::Max(Remaining, 0), HeldMs, FMemoryRoomSpaceOvernightState::ToMs(FMath::Max(InSeconds, 0.0f)), State.Holds.Num());
	FMemoryRoomSpaceOvernightState::StartFadeIn(*this, InSeconds);
}

void UMemoryRoomSpaceSubsystem::ReleaseAllDark(float InSeconds)
{
	if (!OvernightState.IsValid() || OvernightState->Holds.Num() == 0)
	{
		return;
	}
	FMemoryRoomSpaceOvernightState& State = *OvernightState;
	const int32 Owners = State.Holds.Num();
	const bool bHadTravel = State.Holds.Contains(FMemoryRoomSpaceOvernightState::TravelOwner());
	State.Holds.Reset();
	State.DarkCallbacks.Reset();
	if (bHadTravel)
	{
		FMemoryRoomSpaceOvernightState::OnTravelHoldEnded(*this);
	}
	UE_LOG(LogMemoryRoom, Log, TEXT("[Space] ReleaseAllDark owners=%d in_ms=%d"), Owners, FMemoryRoomSpaceOvernightState::ToMs(FMath::Max(InSeconds, 0.0f)));
	FMemoryRoomSpaceOvernightState::StartFadeIn(*this, InSeconds);
}

bool UMemoryRoomSpaceSubsystem::IsHoldingDark() const
{
	return OvernightState.IsValid() && OvernightState->Holds.Num() > 0;
}
