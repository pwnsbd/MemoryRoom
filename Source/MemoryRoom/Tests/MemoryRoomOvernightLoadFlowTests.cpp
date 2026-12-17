// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Flow/MemoryRoomLoadFlowMachine.h"

// Expected numbers come from architecture.md section 2 and FMemoryRoomLoadFlowConfig defaults:
// Cover 0.30 s, MinDark 0.10 s, MinReady 8, LoadTimeout 4 s, Reveal 0.45 s, Watchdog 7 s.
static constexpr double MRLoadFlowTests_Tolerance = 1.0e-3;

// Drains the machine and remembers what came out, for assertions.
struct FMRLoadFlowTests_Recorder
{
	TArray<FMRLoadFlowEvent> Phases;
	TArray<FMRLoadFlowEvent> Summaries;
	int32 Swaps = 0;

	// Returns the events drained by this call (phases only), so a test can assert "nothing happened".
	int32 Drain(FMRLoadFlowMachine& Machine)
	{
		int32 NewPhases = 0;
		FMRLoadFlowEvent Event;
		while (Machine.PopEvent(Event))
		{
			switch (Event.Type)
			{
			case EMRLoadFlowEventType::Phase: Phases.Add(Event); ++NewPhases; break;
			case EMRLoadFlowEventType::Swap: ++Swaps; break;
			case EMRLoadFlowEventType::Summary: Summaries.Add(Event); break;
			}
		}
		return NewPhases;
	}

	const FMRLoadFlowEvent& Last() const { return Phases.Last(); }
};

static bool MRLoadFlowTests_ExpectChange(FAutomationTestBase& Test, const FMRLoadFlowTests_Recorder& Rec, const TCHAR* What,
	EMemoryRoomLoadPhase From, EMemoryRoomLoadPhase To, double FromSeconds, bool bTimedOut)
{
	if (!Test.TestTrue(FString::Printf(TEXT("%s: a phase change was recorded"), What), Rec.Phases.Num() > 0))
	{
		return false;
	}
	const FMRLoadFlowEvent& Event = Rec.Last();
	Test.TestEqual(FString::Printf(TEXT("%s: from"), What), static_cast<int32>(Event.From), static_cast<int32>(From));
	Test.TestEqual(FString::Printf(TEXT("%s: to"), What), static_cast<int32>(Event.To), static_cast<int32>(To));
	Test.TestEqual(FString::Printf(TEXT("%s: seconds in previous phase"), What), Event.FromSeconds, FromSeconds, MRLoadFlowTests_Tolerance);
	Test.TestEqual(FString::Printf(TEXT("%s: timed out"), What), Event.bTimedOut, bTimedOut);
	return true;
}

static FMRLoadFlowMachine MRLoadFlowTests_MakeMachine()
{
	FMRLoadFlowMachine Machine;
	Machine.SetConfig(FMemoryRoomLoadFlowConfig());
	return Machine;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRLoadFlowPrintRevealHappyTest, "MemoryRoom.Overnight.LoadFlow.PrintRevealHappy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FMRLoadFlowPrintRevealHappyTest::RunTest(const FString& Parameters)
{
	FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
	FMRLoadFlowTests_Recorder Rec;

	// A folder change in the same space keeps the print reveal.
	TestEqual(TEXT("Folder resolves to PrintReveal"),
		static_cast<int32>(FMRLoadFlowMachine::ResolveMode(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, false)),
		static_cast<int32>(EMemoryRoomLoadMode::PrintReveal));

	TestTrue(TEXT("Begin from Idle starts a run"), Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, 10.0));
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("begin"), EMemoryRoomLoadPhase::Idle, EMemoryRoomLoadPhase::Covering, 0.0, false);
	TestFalse(TEXT("old prints are still on screen: no face-down spawns yet"), Machine.ShouldSpawnFaceDown());

	Machine.Advance(10.29);
	TestEqual(TEXT("cover not finished at 0.29 s"), Rec.Drain(Machine), 0);
	TestEqual(TEXT("no swap before the cover ends"), Rec.Swaps, 0);

	Machine.Advance(10.30);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("cover done"), EMemoryRoomLoadPhase::Covering, EMemoryRoomLoadPhase::Clearing, 0.30, false);
	TestEqual(TEXT("one swap after the prints turned face-down"), Rec.Swaps, 1);
	TestTrue(TEXT("new prints spawn face-down"), Machine.ShouldSpawnFaceDown());

	Machine.NotifyCleared(10.35);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("cleared"), EMemoryRoomLoadPhase::Clearing, EMemoryRoomLoadPhase::Loading, 0.05, false);

	Machine.NotifyPhotoReady(3, 143, 10.60);
	TestEqual(TEXT("3 of 143 ready is below MinReady 8"), Rec.Drain(Machine), 0);

	Machine.NotifyPhotoReady(8, 143, 11.00);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("min ready"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 0.65, false);
	TestEqual(TEXT("ready count carried"), Rec.Last().Ready, 8);
	TestEqual(TEXT("total carried"), Rec.Last().Total, 143);

	Machine.Advance(11.44);
	TestEqual(TEXT("reveal not finished at 0.44 s"), Rec.Drain(Machine), 0);
	Machine.Advance(11.45);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("revealed"), EMemoryRoomLoadPhase::Revealing, EMemoryRoomLoadPhase::Idle, 0.45, false);

	TestEqual(TEXT("five phase changes: Covering, Clearing, Loading, Revealing, Idle"), Rec.Phases.Num(), 5);
	TestEqual(TEXT("exactly one swap"), Rec.Swaps, 1);
	if (TestEqual(TEXT("one summary"), Rec.Summaries.Num(), 1))
	{
		const FMRLoadFlowEvent& Summary = Rec.Summaries[0];
		TestEqual(TEXT("total 1.45 s"), Summary.TotalSeconds, 1.45, MRLoadFlowTests_Tolerance);
		TestEqual(TEXT("print reveal never hides the view"), Summary.HiddenSeconds, 0.0, MRLoadFlowTests_Tolerance);
		TestEqual(TEXT("first face at 0.60 s"), Summary.FirstFaceSeconds, 0.60, MRLoadFlowTests_Tolerance);
		TestFalse(TEXT("not timed out"), Summary.bTimedOut);
	}

	// Prints of the same load that spawn after the reveal still arrive face-down until the load finishes.
	TestTrue(TEXT("still face-down spawns while the load runs"), Machine.ShouldSpawnFaceDown());
	Machine.NotifyLoadFinished(143, 12.0);
	TestFalse(TEXT("load finished: normal spawns again"), Machine.ShouldSpawnFaceDown());
	TestEqual(TEXT("back to Idle"), static_cast<int32>(Machine.GetPhase()), static_cast<int32>(EMemoryRoomLoadPhase::Idle));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRLoadFlowDarkCoverTimeoutTest, "MemoryRoom.Overnight.LoadFlow.DarkCoverTimeout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FMRLoadFlowDarkCoverTimeoutTest::RunTest(const FString& Parameters)
{
	FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
	FMRLoadFlowTests_Recorder Rec;

	// Space switches, startup and mr.LoadFlow.Mode 1 always take the dark card.
	const EMemoryRoomLoadMode Mode = FMRLoadFlowMachine::ResolveMode(EMemoryRoomLoadReason::Space, EMemoryRoomLoadMode::PrintReveal, false);
	TestEqual(TEXT("Space resolves to DarkCover"), static_cast<int32>(Mode), static_cast<int32>(EMemoryRoomLoadMode::DarkCover));
	TestEqual(TEXT("Startup resolves to DarkCover"),
		static_cast<int32>(FMRLoadFlowMachine::ResolveMode(EMemoryRoomLoadReason::Startup, EMemoryRoomLoadMode::PrintReveal, false)),
		static_cast<int32>(EMemoryRoomLoadMode::DarkCover));
	TestEqual(TEXT("console override resolves to DarkCover"),
		static_cast<int32>(FMRLoadFlowMachine::ResolveMode(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, true)),
		static_cast<int32>(EMemoryRoomLoadMode::DarkCover));

	Machine.Begin(EMemoryRoomLoadReason::Space, Mode, 0.0);
	Machine.Advance(0.30);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("full dark"), EMemoryRoomLoadPhase::Covering, EMemoryRoomLoadPhase::Clearing, 0.30, false);
	TestEqual(TEXT("swap at full dark"), Rec.Swaps, 1);
	TestFalse(TEXT("dark cover spawns prints hidden as today, not face-down"), Machine.ShouldSpawnFaceDown());

	Machine.NotifyCleared(0.30);
	Machine.NotifyPhotoReady(2, 100, 1.0);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("loading"), EMemoryRoomLoadPhase::Clearing, EMemoryRoomLoadPhase::Loading, 0.0, false);

	Machine.Advance(4.29);
	TestEqual(TEXT("still waiting 3.99 s into loading"), Rec.Drain(Machine), 0);

	Machine.Advance(4.30);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("load timeout"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 4.0, true);
	TestEqual(TEXT("timeout reveals with what is ready"), Rec.Last().Ready, 2);

	Machine.Advance(4.75);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("light back"), EMemoryRoomLoadPhase::Revealing, EMemoryRoomLoadPhase::Idle, 0.45, false);
	if (TestEqual(TEXT("one summary"), Rec.Summaries.Num(), 1))
	{
		TestTrue(TEXT("summary says timed out"), Rec.Summaries[0].bTimedOut);
		TestEqual(TEXT("dark from begin to reveal: 4.30 s"), Rec.Summaries[0].HiddenSeconds, 4.30, MRLoadFlowTests_Tolerance);
		TestEqual(TEXT("total 4.75 s"), Rec.Summaries[0].TotalSeconds, 4.75, MRLoadFlowTests_Tolerance);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRLoadFlowZeroPhotosTest, "MemoryRoom.Overnight.LoadFlow.ZeroPhotos",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FMRLoadFlowZeroPhotosTest::RunTest(const FString& Parameters)
{
	// Dark card (empty folder): finishes at once, but keeps the dark for MinDark 0.10 s after the swap.
	{
		FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
		FMRLoadFlowTests_Recorder Rec;
		Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::DarkCover, 0.0);
		Machine.Advance(0.30);
		Rec.Drain(Machine);
		TestEqual(TEXT("dark: swapped"), Rec.Swaps, 1);

		// The manager finds nothing and finishes inside the swap, before the flow hears it cleared.
		Machine.NotifyLoadFinished(0, 0.30);
		Machine.NotifyCleared(0.32);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("dark: loading"), EMemoryRoomLoadPhase::Clearing, EMemoryRoomLoadPhase::Loading, 0.02, false);

		Machine.Advance(0.39);
		TestEqual(TEXT("dark: held until MinDark"), Rec.Drain(Machine), 0);
		Machine.Advance(0.40);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("dark: reveal"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 0.08, false);
		TestEqual(TEXT("dark: total 0"), Rec.Last().Total, 0);

		Machine.Advance(0.85);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("dark: idle"), EMemoryRoomLoadPhase::Revealing, EMemoryRoomLoadPhase::Idle, 0.45, false);
		if (TestEqual(TEXT("dark: one summary"), Rec.Summaries.Num(), 1))
		{
			TestFalse(TEXT("dark: not a timeout"), Rec.Summaries[0].bTimedOut);
			TestTrue(TEXT("dark: no face ever"), Rec.Summaries[0].FirstFaceSeconds < 0.0);
		}
	}

	// Print reveal with nothing to show: no waiting at all once cleared.
	{
		FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
		FMRLoadFlowTests_Recorder Rec;
		Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, 0.0);
		Machine.Advance(0.30);
		Machine.NotifyLoadFinished(0, 0.30);
		Machine.NotifyCleared(0.30);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("print: reveal at once"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 0.0, false);
		TestFalse(TEXT("print: finished load spawns nothing face-down"), Machine.ShouldSpawnFaceDown());
		Machine.Advance(0.75);
		Rec.Drain(Machine);
		TestEqual(TEXT("print: Idle after the reveal"), static_cast<int32>(Machine.GetPhase()), static_cast<int32>(EMemoryRoomLoadPhase::Idle));
		TestEqual(TEXT("print: five phase changes"), Rec.Phases.Num(), 5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRLoadFlowRestartWhileLoadingTest, "MemoryRoom.Overnight.LoadFlow.RestartWhileLoading",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FMRLoadFlowRestartWhileLoadingTest::RunTest(const FString& Parameters)
{
	FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
	FMRLoadFlowTests_Recorder Rec;

	Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, 0.0);

	// Begin during the cover: keeps the cover, still one swap at 0.30 s.
	TestFalse(TEXT("begin while covering is a restart"), Machine.Begin(EMemoryRoomLoadReason::Album, EMemoryRoomLoadMode::PrintReveal, 0.10));
	Rec.Drain(Machine);
	TestEqual(TEXT("no swap during the cover"), Rec.Swaps, 0);
	Machine.Advance(0.30);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("cover not restarted"), EMemoryRoomLoadPhase::Covering, EMemoryRoomLoadPhase::Clearing, 0.30, false);
	TestEqual(TEXT("one swap for two requests"), Rec.Swaps, 1);
	TestEqual(TEXT("latest reason wins"), static_cast<int32>(Rec.Last().Reason), static_cast<int32>(EMemoryRoomLoadReason::Album));

	Machine.NotifyCleared(0.30);
	Machine.NotifyPhotoReady(5, 6, 1.0);
	Rec.Drain(Machine);
	TestEqual(TEXT("5 of 6 is not enough"), static_cast<int32>(Machine.GetPhase()), static_cast<int32>(EMemoryRoomLoadPhase::Loading));

	// Begin while loading: reuse the cover (prints stay face-down), swap again.
	TestFalse(TEXT("begin while loading is a restart"), Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, 1.20));
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("back to clearing"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Clearing, 0.90, false);
	TestEqual(TEXT("second swap at once"), Rec.Swaps, 2);
	TestTrue(TEXT("still face-down spawns"), Machine.ShouldSpawnFaceDown());

	Machine.NotifyCleared(1.25);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("loading again"), EMemoryRoomLoadPhase::Clearing, EMemoryRoomLoadPhase::Loading, 0.05, false);

	// Counts of the cleared load are gone: 6 ready out of a new 40 is below MinReady 8.
	Machine.NotifyPhotoReady(6, 40, 2.0);
	// The load timeout counts from the second loading start (1.25 s), not the first (0.30 s).
	Machine.Advance(4.50);
	TestEqual(TEXT("no reveal: below MinReady and the new load is 3.25 s old"), Rec.Drain(Machine), 0);

	Machine.NotifyPhotoReady(8, 40, 4.60);
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("min ready after restart"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 3.35, false);

	// Begin while revealing ends that run and starts a fresh cover.
	TestTrue(TEXT("begin while revealing starts a new run"), Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, 4.80));
	Rec.Drain(Machine);
	MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("new cover"), EMemoryRoomLoadPhase::Idle, EMemoryRoomLoadPhase::Covering, 0.0, false);
	TestEqual(TEXT("first run summarised"), Rec.Summaries.Num(), 1);
	TestEqual(TEXT("two swaps in the first run only"), Rec.Swaps, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRLoadFlowWatchdogTest, "MemoryRoom.Overnight.LoadFlow.Watchdog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FMRLoadFlowWatchdogTest::RunTest(const FString& Parameters)
{
	// Restarts keep the load timeout from firing; the 7 s watchdog counts from the first Begin.
	{
		FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
		FMRLoadFlowTests_Recorder Rec;
		Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::DarkCover, 0.0);
		Machine.Advance(0.30);
		Machine.NotifyCleared(0.30);
		Machine.NotifyPhotoReady(1, 100, 1.0);
		Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::DarkCover, 3.50);
		Machine.NotifyCleared(3.50);
		Rec.Drain(Machine);

		Machine.Advance(6.99);
		TestEqual(TEXT("restart: nothing before 7 s"), Rec.Drain(Machine), 0);
		Machine.Advance(7.00);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("restart: watchdog"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 3.50, true);
		Machine.Advance(7.45);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("restart: idle"), EMemoryRoomLoadPhase::Revealing, EMemoryRoomLoadPhase::Idle, 0.45, false);
		if (TestEqual(TEXT("restart: one summary"), Rec.Summaries.Num(), 1))
		{
			TestTrue(TEXT("restart: summary timed out"), Rec.Summaries[0].bTimedOut);
		}
	}

	// The swap never reports cleared: the watchdog still lifts the cover.
	{
		FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
		FMRLoadFlowTests_Recorder Rec;
		Machine.Begin(EMemoryRoomLoadReason::Startup, EMemoryRoomLoadMode::DarkCover, 0.0);
		Machine.Advance(0.30);
		Rec.Drain(Machine);
		Machine.Advance(6.99);
		TestEqual(TEXT("stuck clearing: nothing before 7 s"), Rec.Drain(Machine), 0);
		Machine.Advance(7.00);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("stuck clearing: watchdog"), EMemoryRoomLoadPhase::Clearing, EMemoryRoomLoadPhase::Revealing, 6.70, true);
		Machine.Advance(7.45);
		Rec.Drain(Machine);
		TestEqual(TEXT("stuck clearing: Idle"), static_cast<int32>(Machine.GetPhase()), static_cast<int32>(EMemoryRoomLoadPhase::Idle));
	}

	// A 10 s hitch during the cover: the swap still runs (the reload must happen), then the reveal.
	{
		FMRLoadFlowMachine Machine = MRLoadFlowTests_MakeMachine();
		FMRLoadFlowTests_Recorder Rec;
		Machine.Begin(EMemoryRoomLoadReason::Folder, EMemoryRoomLoadMode::PrintReveal, 0.0);
		Machine.Advance(10.0);
		Rec.Drain(Machine);
		TestEqual(TEXT("hitch: swapped"), Rec.Swaps, 1);
		Machine.NotifyCleared(10.0);
		Rec.Drain(Machine);
		MRLoadFlowTests_ExpectChange(*this, Rec, TEXT("hitch: watchdog reveal"), EMemoryRoomLoadPhase::Loading, EMemoryRoomLoadPhase::Revealing, 0.0, true);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
