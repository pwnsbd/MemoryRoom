// Fill out your copyright notice in the Description page of Project Settings.

#include "Flow/MemoryRoomLoadFlowMachine.h"

// Absorbs float config vs double clock rounding, so 0.30 s after Begin counts as 0.30 s.
static constexpr double MRLoadFlowMachine_TimeEpsilon = 1.0e-4;

static bool MRLoadFlowMachine_HasElapsed(double Since, double Now, float Seconds)
{
	return Now - Since + MRLoadFlowMachine_TimeEpsilon >= static_cast<double>(Seconds);
}

EMemoryRoomLoadMode FMRLoadFlowMachine::ResolveMode(EMemoryRoomLoadReason InReason, EMemoryRoomLoadMode Requested, bool bForceDarkCover)
{
	if (bForceDarkCover || InReason == EMemoryRoomLoadReason::Space || InReason == EMemoryRoomLoadReason::Startup)
	{
		return EMemoryRoomLoadMode::DarkCover;
	}
	return Requested;
}

void FMRLoadFlowMachine::SetConfig(const FMemoryRoomLoadFlowConfig& InConfig)
{
	Config = InConfig;
	Config.CoverSeconds = FMath::Max(Config.CoverSeconds, 0.0f);
	Config.MinDarkSeconds = FMath::Max(Config.MinDarkSeconds, 0.0f);
	Config.MinReady = FMath::Max(Config.MinReady, 0);
	Config.LoadTimeoutSeconds = FMath::Max(Config.LoadTimeoutSeconds, 0.0f);
	Config.RevealSeconds = FMath::Max(Config.RevealSeconds, 0.0f);
	Config.WatchdogSeconds = FMath::Max(Config.WatchdogSeconds, 0.0f);
}

bool FMRLoadFlowMachine::Begin(EMemoryRoomLoadReason InReason, EMemoryRoomLoadMode InMode, double Now)
{
	if (Phase == EMemoryRoomLoadPhase::Revealing)
	{
		// The cover is already lifting: finish this run and cover again from the start.
		EndRun(Now);
	}

	if (Phase != EMemoryRoomLoadPhase::Idle)
	{
		// Busy: keep the cover that is up (and its mode and watchdog), swap again.
		Reason = InReason;
		if (Phase == EMemoryRoomLoadPhase::Clearing)
		{
			bSwapAgain = true;
		}
		else if (Phase == EMemoryRoomLoadPhase::Loading)
		{
			EnterPhase(EMemoryRoomLoadPhase::Clearing, Now, false);
			EmitSwap(Now);
		}
		// Covering: the one swap at the end of the cover picks up the new request.
		return false;
	}

	++RunId;
	Reason = InReason;
	Mode = InMode;
	RunStart = Now;
	PhaseStart = Now;
	DarkSince = Now;
	RevealStart = -1.0;
	FirstFaceSeconds = -1.0;
	bSwapAgain = false;
	bRunTimedOut = false;
	bLoadOpen = false;
	ResetLoadCounters(Now);

	EnterPhase(EMemoryRoomLoadPhase::Covering, Now, false);
	Evaluate(Now);
	return true;
}

void FMRLoadFlowMachine::NotifyCleared(double Now)
{
	if (Phase != EMemoryRoomLoadPhase::Clearing)
	{
		return;
	}
	if (bSwapAgain)
	{
		// Restarted while the swap ran: swap once more under the same cover.
		bSwapAgain = false;
		EmitSwap(Now);
		return;
	}
	EnterPhase(EMemoryRoomLoadPhase::Loading, Now, false);
	LoadingStart = Now;
	Evaluate(Now);
}

void FMRLoadFlowMachine::NotifyPhotoReady(int32 InReady, int32 InTotal, double Now)
{
	const bool bCounting = Phase == EMemoryRoomLoadPhase::Clearing || Phase == EMemoryRoomLoadPhase::Loading;
	if (!bCounting && Phase != EMemoryRoomLoadPhase::Revealing)
	{
		return;
	}
	if (InReady > 0 && FirstFaceSeconds < 0.0)
	{
		FirstFaceSeconds = Now - RunStart;
	}
	if (bCounting)
	{
		Ready = FMath::Max(InReady, 0);
		if (InTotal >= 0)
		{
			Total = InTotal;
		}
		Evaluate(Now);
	}
}

void FMRLoadFlowMachine::NotifyLoadFinished(int32 InTotal, double Now)
{
	// Later prints no longer need to spawn face-down, whatever phase the flow is in.
	bLoadOpen = false;
	if (Phase == EMemoryRoomLoadPhase::Clearing || Phase == EMemoryRoomLoadPhase::Loading)
	{
		bFinished = true;
		Total = FMath::Max(InTotal, 0);
		Evaluate(Now);
	}
}

void FMRLoadFlowMachine::Advance(double Now)
{
	if (Phase != EMemoryRoomLoadPhase::Idle)
	{
		Evaluate(Now);
	}
}

void FMRLoadFlowMachine::Abort(double Now)
{
	bLoadOpen = false;
	bSwapAgain = false;
	if (Phase != EMemoryRoomLoadPhase::Idle)
	{
		EndRun(Now);
	}
}

bool FMRLoadFlowMachine::PopEvent(FMRLoadFlowEvent& OutEvent)
{
	if (EventReadIndex >= Events.Num())
	{
		return false;
	}
	OutEvent = Events[EventReadIndex++];
	if (EventReadIndex >= Events.Num())
	{
		// Keeps the allocation: no heap work once the array has grown to its working size.
		Events.Reset();
		EventReadIndex = 0;
	}
	return true;
}

bool FMRLoadFlowMachine::ShouldSpawnFaceDown() const
{
	return Mode == EMemoryRoomLoadMode::PrintReveal && bLoadOpen;
}

void FMRLoadFlowMachine::Evaluate(double Now)
{
	// Loop so zero-length phases (e.g. RevealSeconds 0) finish in one call. Clearing always waits for
	// NotifyCleared (or a later watchdog check), so the owner gets to run the swap first.
	for (int32 Guard = 0; Guard < 8; ++Guard)
	{
		const EMemoryRoomLoadPhase Before = Phase;
		switch (Phase)
		{
		case EMemoryRoomLoadPhase::Covering:
			if (MRLoadFlowMachine_HasElapsed(PhaseStart, Now, Config.CoverSeconds) || IsWatchdogDue(Now))
			{
				EnterPhase(EMemoryRoomLoadPhase::Clearing, Now, false);
				DarkSince = Now;
				EmitSwap(Now);
				return;
			}
			break;

		case EMemoryRoomLoadPhase::Clearing:
			if (IsWatchdogDue(Now))
			{
				EnterPhase(EMemoryRoomLoadPhase::Revealing, Now, true);
			}
			break;

		case EMemoryRoomLoadPhase::Loading:
		{
			const bool bEnough = bFinished || Config.MinReady <= 0
				|| (Total >= 0 && Ready >= FMath::Min(Config.MinReady, Total));
			const bool bDarkLongEnough = Mode != EMemoryRoomLoadMode::DarkCover
				|| MRLoadFlowMachine_HasElapsed(DarkSince, Now, Config.MinDarkSeconds);
			if (IsWatchdogDue(Now))
			{
				EnterPhase(EMemoryRoomLoadPhase::Revealing, Now, true);
			}
			else if (bEnough && bDarkLongEnough)
			{
				EnterPhase(EMemoryRoomLoadPhase::Revealing, Now, false);
			}
			else if (bDarkLongEnough && MRLoadFlowMachine_HasElapsed(LoadingStart, Now, Config.LoadTimeoutSeconds))
			{
				EnterPhase(EMemoryRoomLoadPhase::Revealing, Now, true);
			}
			break;
		}

		case EMemoryRoomLoadPhase::Revealing:
			if (MRLoadFlowMachine_HasElapsed(PhaseStart, Now, Config.RevealSeconds))
			{
				EndRun(Now);
			}
			break;

		default:
			break;
		}

		if (Phase == Before)
		{
			return;
		}
	}
}

void FMRLoadFlowMachine::EnterPhase(EMemoryRoomLoadPhase NewPhase, double Now, bool bTimedOut)
{
	FMRLoadFlowEvent& Event = Events.AddDefaulted_GetRef();
	Event.Type = EMRLoadFlowEventType::Phase;
	Event.RunId = RunId;
	Event.Reason = Reason;
	Event.Mode = Mode;
	Event.Time = Now;
	Event.From = Phase;
	Event.To = NewPhase;
	Event.FromSeconds = Phase == EMemoryRoomLoadPhase::Idle ? 0.0 : Now - PhaseStart;
	Event.Ready = Ready;
	Event.Total = Total;
	Event.bTimedOut = bTimedOut;

	if (bTimedOut)
	{
		bRunTimedOut = true;
	}
	if (NewPhase == EMemoryRoomLoadPhase::Revealing)
	{
		RevealStart = Now;
	}
	Phase = NewPhase;
	PhaseStart = Now;
}

void FMRLoadFlowMachine::EmitSwap(double Now)
{
	FMRLoadFlowEvent& Event = Events.AddDefaulted_GetRef();
	Event.Type = EMRLoadFlowEventType::Swap;
	Event.RunId = RunId;
	Event.Reason = Reason;
	Event.Mode = Mode;
	Event.Time = Now;
	Event.From = Phase;
	Event.To = Phase;

	// The old load is about to be cleared: its counts no longer mean anything.
	ResetLoadCounters(Now);
	bLoadOpen = Mode == EMemoryRoomLoadMode::PrintReveal;
}

void FMRLoadFlowMachine::EndRun(double Now)
{
	const double End = Now;
	EnterPhase(EMemoryRoomLoadPhase::Idle, Now, false);

	FMRLoadFlowEvent& Event = Events.AddDefaulted_GetRef();
	Event.Type = EMRLoadFlowEventType::Summary;
	Event.RunId = RunId;
	Event.Reason = Reason;
	Event.Mode = Mode;
	Event.Time = Now;
	Event.Ready = Ready;
	Event.Total = Total;
	Event.bTimedOut = bRunTimedOut;
	Event.TotalSeconds = End - RunStart;
	Event.HiddenSeconds = Mode == EMemoryRoomLoadMode::DarkCover
		? (RevealStart >= 0.0 ? RevealStart : End) - RunStart
		: 0.0;
	Event.FirstFaceSeconds = FirstFaceSeconds;
	bSwapAgain = false;
}

void FMRLoadFlowMachine::ResetLoadCounters(double Now)
{
	Ready = 0;
	Total = INDEX_NONE;
	bFinished = false;
	LoadingStart = Now;
}

bool FMRLoadFlowMachine::IsWatchdogDue(double Now) const
{
	return MRLoadFlowMachine_HasElapsed(RunStart, Now, Config.WatchdogSeconds);
}
