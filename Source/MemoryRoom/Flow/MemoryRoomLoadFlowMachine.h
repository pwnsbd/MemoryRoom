// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Shared/MemoryRoomOvernightTypes.h"

/** What the load-flow machine tells its owner, in order. */
enum class EMRLoadFlowEventType : uint8
{
	Phase,    // the phase changed: From -> To (FromSeconds = how long From lasted)
	Swap,     // run OnSwap now (clear + start the load), then call NotifyCleared
	Summary   // a run ended: totals for the summary log line
};

struct FMRLoadFlowEvent
{
	EMRLoadFlowEventType Type = EMRLoadFlowEventType::Phase;
	int32 RunId = 0;
	EMemoryRoomLoadReason Reason = EMemoryRoomLoadReason::Folder;
	EMemoryRoomLoadMode Mode = EMemoryRoomLoadMode::PrintReveal;
	double Time = 0.0;

	// Phase
	EMemoryRoomLoadPhase From = EMemoryRoomLoadPhase::Idle;
	EMemoryRoomLoadPhase To = EMemoryRoomLoadPhase::Idle;
	double FromSeconds = 0.0;
	int32 Ready = 0;
	int32 Total = INDEX_NONE;   // INDEX_NONE until the manager has reported a total
	bool bTimedOut = false;     // Phase: this change came from the load timeout or the watchdog

	// Summary
	double TotalSeconds = 0.0;
	double HiddenSeconds = 0.0;      // time the view was dark (DarkCover only)
	double FirstFaceSeconds = -1.0;  // run start -> first ready texture; < 0 = none
};

/**
 * The covered-reload state machine (architecture.md section 2). Pure: no UObject, no world; time comes in
 * as seconds on any monotonic clock. The owner pumps events out with PopEvent after every call.
 *
 * Idle -Begin-> Covering -CoverSeconds-> Clearing (Swap) -NotifyCleared-> Loading
 *   -ready >= min(MinReady, Total) | finished | LoadTimeout-> Revealing -RevealSeconds-> Idle.
 * DarkCover also keeps the view dark for MinDarkSeconds after the swap. Watchdog: once a run is older than
 * WatchdogSeconds, Covering swaps at once and Clearing / Loading go straight to Revealing (timed out).
 * Begin while Covering keeps the cover and swaps once; while Clearing / Loading it swaps again under the
 * same cover (the watchdog keeps counting from the first Begin); while Revealing it ends the run and
 * starts a new one.
 */
class MEMORYROOM_API FMRLoadFlowMachine
{
public:
	// Space switches, startup and the console override always use the dark card.
	static EMemoryRoomLoadMode ResolveMode(EMemoryRoomLoadReason Reason, EMemoryRoomLoadMode Requested, bool bForceDarkCover);

	// Negative values are clamped to 0. Read at every transition, so set it before Begin.
	void SetConfig(const FMemoryRoomLoadFlowConfig& InConfig);
	const FMemoryRoomLoadFlowConfig& GetConfig() const { return Config; }

	// Returns true when a new run started, false when a busy run was restarted.
	bool Begin(EMemoryRoomLoadReason Reason, EMemoryRoomLoadMode Mode, double Now);

	// The owner has run OnSwap (old prints cleared, load started).
	void NotifyCleared(double Now);
	void NotifyPhotoReady(int32 Ready, int32 Total, double Now);
	void NotifyLoadFinished(int32 Total, double Now);

	// Checks timers. Cheap when Idle.
	void Advance(double Now);

	// Ends any run at once (world teardown): straight to Idle with a summary.
	void Abort(double Now);

	bool PopEvent(FMRLoadFlowEvent& OutEvent);

	EMemoryRoomLoadPhase GetPhase() const { return Phase; }
	EMemoryRoomLoadMode GetMode() const { return Mode; }
	EMemoryRoomLoadReason GetReason() const { return Reason; }
	int32 GetRunId() const { return RunId; }
	bool IsBusy() const { return Phase != EMemoryRoomLoadPhase::Idle; }

	// PrintReveal from the swap until the load reports finished (prints spawned after the reveal still
	// arrive face-down and flip as their textures land). Survives into Idle; the next Begin resets it.
	bool ShouldSpawnFaceDown() const;

private:
	void Evaluate(double Now);
	void EnterPhase(EMemoryRoomLoadPhase NewPhase, double Now, bool bTimedOut);
	void EmitSwap(double Now);
	void EndRun(double Now);
	void ResetLoadCounters(double Now);
	bool IsWatchdogDue(double Now) const;

	FMemoryRoomLoadFlowConfig Config;

	EMemoryRoomLoadPhase Phase = EMemoryRoomLoadPhase::Idle;
	EMemoryRoomLoadMode Mode = EMemoryRoomLoadMode::PrintReveal;
	EMemoryRoomLoadReason Reason = EMemoryRoomLoadReason::Folder;
	int32 RunId = 0;

	double RunStart = 0.0;
	double PhaseStart = 0.0;
	double LoadingStart = 0.0;
	double DarkSince = 0.0;
	double RevealStart = -1.0;
	double FirstFaceSeconds = -1.0;

	int32 Ready = 0;
	int32 Total = INDEX_NONE;
	bool bFinished = false;
	bool bSwapAgain = false;
	bool bRunTimedOut = false;
	bool bLoadOpen = false;

	TArray<FMRLoadFlowEvent> Events;
	int32 EventReadIndex = 0;
};
