// Fill out your copyright notice in the Description page of Project Settings.

#include "Flow/MemoryRoomLoadFlowSubsystem.h"

#include "Engine/World.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "Flow/MemoryRoomLoadFlowMachine.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

DEFINE_LOG_CATEGORY(LogMemoryRoomFlow);

static TAutoConsoleVariable<int32> CVarMRLoadFlow_Enabled(
	TEXT("mr.LoadFlow.Enabled"),
	1,
	TEXT("1 = cover photo reloads with the load flow; 0 = reload directly, as before."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRLoadFlow_Mode(
	TEXT("mr.LoadFlow.Mode"),
	0,
	TEXT("0 = prints turn face-down and flip back as textures land (PrintReveal); 1 = always use the dark card (DarkCover)."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRLoadFlow_MinReady(
	TEXT("mr.LoadFlow.MinReady"),
	8,
	TEXT("Photos that must be ready before the reveal starts."),
	ECVF_Default);

// Wall clock: loads run on real time, and the watchdog must hold even if the game clock stalls.
static double MRLoadFlowSubsystem_Now()
{
	return FPlatformTime::Seconds();
}

static int32 MRLoadFlowSubsystem_Ms(double Seconds)
{
	return FMath::RoundToInt(Seconds * 1000.0);
}

template <typename TEnum>
static FString MRLoadFlowSubsystem_EnumName(TEnum Value)
{
	return StaticEnum<TEnum>()->GetNameStringByValue(static_cast<int64>(Value));
}

// Run state of the flow: the pure machine, the caller's swap and the pump guard.
struct FMemoryRoomLoadFlowSubsystemState
{
	FMRLoadFlowMachine Machine;
	TFunction<void()> OnSwap;
	bool bPumping = false;
	bool bTearingDown = false;
};

static void MRLoadFlowSubsystem_LogPhase(const FMRLoadFlowEvent& Event)
{
	// One line per finished phase, timed: "phase=Covering ms=301" is how long Covering lasted.
	UE_LOG(LogMemoryRoomFlow, Log, TEXT("[LoadFlow] #%d reason=%s mode=%s phase=%s ms=%d ready=%d/%d timeout=%d"),
		Event.RunId,
		*MRLoadFlowSubsystem_EnumName(Event.Reason),
		*MRLoadFlowSubsystem_EnumName(Event.Mode),
		*MRLoadFlowSubsystem_EnumName(Event.From),
		MRLoadFlowSubsystem_Ms(Event.FromSeconds),
		Event.Ready,
		FMath::Max(Event.Total, 0),
		Event.bTimedOut ? 1 : 0);
}

static void MRLoadFlowSubsystem_PlayFeedback(UMemoryRoomLoadFlowSubsystem& Subsystem, const FMRLoadFlowEvent& Event)
{
	if (Event.To != EMemoryRoomLoadPhase::Covering && Event.To != EMemoryRoomLoadPhase::Revealing)
	{
		return;
	}
	UMemoryRoomFeedbackSubsystem* Feedback = UMemoryRoomFeedbackSubsystem::Get(&Subsystem);
	if (!Feedback)
	{
		return;
	}
	FMemoryRoomFeedbackContext Context;
	Context.bSpatial = false;
	const bool bDark = Event.Mode == EMemoryRoomLoadMode::DarkCover;

	if (Event.To == EMemoryRoomLoadPhase::Covering && bDark)
	{
		Feedback->Play(EMemoryRoomFeedback::LoadCover, Context);
	}
	else if (Event.To == EMemoryRoomLoadPhase::Revealing)
	{
		if (bDark)
		{
			Feedback->Play(EMemoryRoomFeedback::LoadReveal, Context);
		}
		const bool bFolder = Event.Reason == EMemoryRoomLoadReason::Album || Event.Reason == EMemoryRoomLoadReason::Folder;
		if (bFolder && Event.Total > 0)
		{
			Feedback->Play(EMemoryRoomFeedback::FolderLoaded, Context);
		}
	}
}

// Drains the machine's events in order: logs, broadcasts, feedback, and runs the caller's swap.
// Re-entrant calls (a swap or listener that notifies or begins again) only queue; the outer loop drains them.
static void MRLoadFlowSubsystem_Pump(UMemoryRoomLoadFlowSubsystem& Subsystem, FMemoryRoomLoadFlowSubsystemState& State)
{
	if (State.bPumping)
	{
		return;
	}
	State.bPumping = true;

	FMRLoadFlowEvent Event;
	while (State.Machine.PopEvent(Event))
	{
		switch (Event.Type)
		{
		case EMRLoadFlowEventType::Phase:
			if (Event.From != EMemoryRoomLoadPhase::Idle)
			{
				MRLoadFlowSubsystem_LogPhase(Event);
			}
			Subsystem.OnPhaseChanged.Broadcast(Event.To, Event.Reason);
			MRLoadFlowSubsystem_PlayFeedback(Subsystem, Event);
			break;

		case EMRLoadFlowEventType::Swap:
		{
			// Copy: the swap may begin a new reload, which replaces State.OnSwap while this one runs.
			TFunction<void()> Swap = State.OnSwap;
			if (Swap)
			{
				Swap();
			}
			State.Machine.NotifyCleared(MRLoadFlowSubsystem_Now());
			break;
		}

		case EMRLoadFlowEventType::Summary:
			UE_LOG(LogMemoryRoomFlow, Log, TEXT("[LoadFlow] #%d total_ms=%d hidden_ms=%d first_face_ms=%d timedout=%d"),
				Event.RunId,
				MRLoadFlowSubsystem_Ms(Event.TotalSeconds),
				MRLoadFlowSubsystem_Ms(Event.HiddenSeconds),
				Event.FirstFaceSeconds >= 0.0 ? MRLoadFlowSubsystem_Ms(Event.FirstFaceSeconds) : -1,
				Event.bTimedOut ? 1 : 0);
			if (Event.bTimedOut)
			{
				UE_LOG(LogMemoryRoomFlow, Warning, TEXT("[LoadFlow] #%d revealed on timeout with %d/%d ready"),
					Event.RunId, Event.Ready, FMath::Max(Event.Total, 0));
			}
			break;
		}
	}

	State.bPumping = false;
}

UMemoryRoomLoadFlowSubsystem::UMemoryRoomLoadFlowSubsystem() = default;

UMemoryRoomLoadFlowSubsystem* UMemoryRoomLoadFlowSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UMemoryRoomLoadFlowSubsystem>() : nullptr;
}

void UMemoryRoomLoadFlowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	State = MakePimpl<FMemoryRoomLoadFlowSubsystemState>();
	State->Machine.SetConfig(Config);
}

void UMemoryRoomLoadFlowSubsystem::Deinitialize()
{
	if (State)
	{
		// World teardown mid-flow: end at Idle so listeners release any dark they hold.
		State->bTearingDown = true;
		State->OnSwap = nullptr;
		State->Machine.Abort(MRLoadFlowSubsystem_Now());
		MRLoadFlowSubsystem_Pump(*this, *State);
		State.Reset();
	}
	Super::Deinitialize();
}

void UMemoryRoomLoadFlowSubsystem::Tick(float DeltaTime)
{
	if (State && State->Machine.IsBusy())
	{
		State->Machine.Advance(MRLoadFlowSubsystem_Now());
		MRLoadFlowSubsystem_Pump(*this, *State);
	}
}

TStatId UMemoryRoomLoadFlowSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMemoryRoomLoadFlowSubsystem, STATGROUP_Tickables);
}

bool UMemoryRoomLoadFlowSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Play worlds only, like the space subsystem it drives.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMemoryRoomLoadFlowSubsystem::BeginReload(EMemoryRoomLoadReason Reason, EMemoryRoomLoadMode Mode, TFunction<void()> OnSwap)
{
	if (CVarMRLoadFlow_Enabled.GetValueOnGameThread() == 0 || !State || State->bTearingDown)
	{
		return false;
	}

	FMemoryRoomLoadFlowConfig Effective = Config;
	if ((CVarMRLoadFlow_MinReady.AsVariable()->GetFlags() & ECVF_SetByMask) != ECVF_SetByConstructor)
	{
		// Someone set the console variable (ini or console): it wins over the property.
		Effective.MinReady = CVarMRLoadFlow_MinReady.GetValueOnGameThread();
	}
	State->Machine.SetConfig(Effective);

	const bool bForceDark = CVarMRLoadFlow_Mode.GetValueOnGameThread() == 1;
	const EMemoryRoomLoadMode Resolved = FMRLoadFlowMachine::ResolveMode(Reason, Mode, bForceDark);

	// Only the latest request's swap runs (a restart swaps again with it).
	State->OnSwap = MoveTemp(OnSwap);
	if (!State->Machine.Begin(Reason, Resolved, MRLoadFlowSubsystem_Now()))
	{
		UE_LOG(LogMemoryRoomFlow, Log, TEXT("[LoadFlow] #%d restart reason=%s phase=%s (cover kept)"),
			State->Machine.GetRunId(),
			*MRLoadFlowSubsystem_EnumName(Reason),
			*MRLoadFlowSubsystem_EnumName(State->Machine.GetPhase()));
	}
	MRLoadFlowSubsystem_Pump(*this, *State);
	return true;
}

void UMemoryRoomLoadFlowSubsystem::NotifyPhotoReady(int32 Ready, int32 Total)
{
	if (State)
	{
		State->Machine.NotifyPhotoReady(Ready, Total, MRLoadFlowSubsystem_Now());
		MRLoadFlowSubsystem_Pump(*this, *State);
	}
}

void UMemoryRoomLoadFlowSubsystem::NotifyLoadFinished(int32 Total)
{
	if (State)
	{
		State->Machine.NotifyLoadFinished(Total, MRLoadFlowSubsystem_Now());
		MRLoadFlowSubsystem_Pump(*this, *State);
	}
}

EMemoryRoomLoadPhase UMemoryRoomLoadFlowSubsystem::GetPhase() const
{
	return State ? State->Machine.GetPhase() : EMemoryRoomLoadPhase::Idle;
}

EMemoryRoomLoadMode UMemoryRoomLoadFlowSubsystem::GetMode() const
{
	return State ? State->Machine.GetMode() : EMemoryRoomLoadMode::PrintReveal;
}

bool UMemoryRoomLoadFlowSubsystem::ShouldSpawnFaceDown() const
{
	return State && CVarMRLoadFlow_Enabled.GetValueOnGameThread() != 0 && State->Machine.ShouldSpawnFaceDown();
}
