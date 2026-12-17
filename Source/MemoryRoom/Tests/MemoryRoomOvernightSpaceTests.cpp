// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "Spaces/MemoryRoomTravelSubsystem.h"

// These tests drive the real space and travel subsystems without a world: dark holds, the watchdog
// and the startup decision all run; only spawning the fade card and OpenLevel need a world and are
// skipped. Expected values come from the spec: holds released after 8 s, AlbumRoom in
// /Game/Maps/AlbumRoom, Meadow and Hallway in /Game/Maps/Meadow, fallback to the Meadow.

namespace
{
	struct FMRSpaceTest_Fixture
	{
		UMemoryRoomSpaceSubsystem* Spaces = nullptr;
		double Clock = 1000.0;

		FMRSpaceTest_Fixture()
		{
			Spaces = NewObject<UMemoryRoomSpaceSubsystem>(GetTransientPackage());
			Spaces->AddToRoot();
			FMemoryRoomSpaceRules::SetClockForTests([this]() { return Clock; });
		}

		~FMRSpaceTest_Fixture()
		{
			Spaces->ReleaseAllDark(0.0f);
			FMemoryRoomSpaceRules::SetClockForTests(TFunction<double()>());
			Spaces->RemoveFromRoot();
		}

		// Advance the clock and tick the subsystem by the same amount.
		void Step(float Seconds)
		{
			Clock += Seconds;
			Spaces->Tick(Seconds);
		}
	};

	const FName MRSpaceTest_AlbumMap(TEXT("/Game/Maps/AlbumRoom"));
	const FName MRSpaceTest_MeadowMap(TEXT("/Game/Maps/Meadow"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightSpaceHoldDarkWatchdogTest, "MemoryRoom.Overnight.Space.HoldDarkWatchdog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightSpaceHoldDarkWatchdogTest::RunTest(const FString& Parameters)
{
	FMRSpaceTest_Fixture F;
	UMemoryRoomSpaceSubsystem* Spaces = F.Spaces;
	TestEqual(TEXT("MaxHoldDarkSeconds is 8 s"), Spaces->MaxHoldDarkSeconds, 8.0f);

	// OnDark fires once, when the card is fully dark, not before.
	int32 DarkCalls = 0;
	Spaces->HoldDark(TEXT("LoadFlow"), 0.30f, [&DarkCalls]() { ++DarkCalls; });
	TestTrue(TEXT("holding after HoldDark"), Spaces->IsHoldingDark());
	TestEqual(TEXT("OnDark waits for the fade-out"), DarkCalls, 0);
	F.Step(0.15f);
	TestEqual(TEXT("OnDark still waiting half-way"), DarkCalls, 0);
	TestTrue(TEXT("half-way is not fully dark"), Spaces->GetFadeAmount() < 1.0f);
	F.Step(0.16f);
	TestEqual(TEXT("OnDark ran at full dark"), DarkCalls, 1);
	TestEqual(TEXT("fully dark"), Spaces->GetFadeAmount(), 1.0f);
	F.Step(0.5f);
	TestEqual(TEXT("OnDark runs only once"), DarkCalls, 1);

	// A second owner joining while dark gets its callback at once.
	int32 SecondCalls = 0;
	Spaces->HoldDark(TEXT("Other"), 0.30f, [&SecondCalls]() { ++SecondCalls; });
	TestEqual(TEXT("already dark: OnDark at once"), SecondCalls, 1);
	Spaces->ReleaseDark(TEXT("Other"), 0.45f);
	TestTrue(TEXT("first owner still holds"), Spaces->IsHoldingDark());

	// Reference counted per owner.
	Spaces->HoldDark(TEXT("LoadFlow"), 0.30f, nullptr);
	Spaces->ReleaseDark(TEXT("LoadFlow"), 0.45f);
	TestTrue(TEXT("one of two LoadFlow holds left"), Spaces->IsHoldingDark());
	F.Step(0.1f);
	TestEqual(TEXT("still fully dark while held"), Spaces->GetFadeAmount(), 1.0f);

	// The watchdog counts from the owner's first hold (clock 1000.0), not from the re-hold.
	F.Clock = 1000.0 + 7.9;
	Spaces->Tick(0.016f);
	TestTrue(TEXT("7.9 s: still held"), Spaces->IsHoldingDark());
	F.Clock = 1000.0 + 8.0;
	Spaces->Tick(0.016f);
	TestFalse(TEXT("8 s: watchdog released the hold"), Spaces->IsHoldingDark());
	F.Step(1.0f);
	TestEqual(TEXT("view clear after the watchdog"), Spaces->GetFadeAmount(), 0.0f);

	// Pure expiry rule.
	TestFalse(TEXT("7.99 s not expired"), FMemoryRoomSpaceRules::IsHoldExpired(10.0, 17.99, 8.0f));
	TestTrue(TEXT("8 s expired"), FMemoryRoomSpaceRules::IsHoldExpired(10.0, 18.0, 8.0f));

	// ReleaseAllDark drops every owner; zero seconds clears at once.
	Spaces->HoldDark(TEXT("A"), 0.0f, nullptr);
	Spaces->HoldDark(TEXT("B"), 0.0f, nullptr);
	TestEqual(TEXT("zero fade-out is dark at once"), Spaces->GetFadeAmount(), 1.0f);
	Spaces->ReleaseAllDark(0.0f);
	TestFalse(TEXT("ReleaseAllDark: nothing held"), Spaces->IsHoldingDark());
	TestEqual(TEXT("ReleaseAllDark(0): clear at once"), Spaces->GetFadeAmount(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightSpaceSavedAlbumRoomFallsBackWhenMissingTest, "MemoryRoom.Overnight.Space.SavedAlbumRoomFallsBackWhenMissing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightSpaceSavedAlbumRoomFallsBackWhenMissingTest::RunTest(const FString& Parameters)
{
	// Space table.
	TestEqual(TEXT("AlbumRoom map"), FMemoryRoomSpaceRules::MapForSpace(EMemoryRoomSpace::AlbumRoom), MRSpaceTest_AlbumMap);
	TestEqual(TEXT("Meadow map"), FMemoryRoomSpaceRules::MapForSpace(EMemoryRoomSpace::Meadow), MRSpaceTest_MeadowMap);
	TestEqual(TEXT("Hallway lives in the Meadow map"), FMemoryRoomSpaceRules::MapForSpace(EMemoryRoomSpace::Hallway), MRSpaceTest_MeadowMap);
	TestTrue(TEXT("AlbumRoom is seated"), UMemoryRoomSpaceSubsystem::GetSpaceInfo(EMemoryRoomSpace::AlbumRoom).bSeated);

	// A missing map package makes the Album Room unavailable.
	const bool bMissingExists = FPackageName::DoesPackageExist(TEXT("/Game/Maps/MRSpaceTest_NoSuchMap"));
	TestFalse(TEXT("test map really is missing"), bMissingExists);
	TestFalse(TEXT("switch on, map missing: unavailable"), FMemoryRoomSpaceRules::IsAvailable(EMemoryRoomSpace::AlbumRoom, true, bMissingExists));
	TestFalse(TEXT("switch off, map present: unavailable"), FMemoryRoomSpaceRules::IsAvailable(EMemoryRoomSpace::AlbumRoom, false, true));
	TestTrue(TEXT("Meadow always available"), FMemoryRoomSpaceRules::IsAvailable(EMemoryRoomSpace::Meadow, false, false));
	TestTrue(TEXT("Hallway always available"), FMemoryRoomSpaceRules::IsAvailable(EMemoryRoomSpace::Hallway, false, false));
	TestEqual(TEXT("request falls back to the Meadow"), static_cast<int32>(FMemoryRoomSpaceRules::FallbackIfUnavailable(EMemoryRoomSpace::AlbumRoom, false)), static_cast<int32>(EMemoryRoomSpace::Meadow));

	// Saved AlbumRoom, map missing, game opens the Meadow map: stay in the Meadow, no travel.
	FMemoryRoomStartupInput Input;
	Input.CurrentMap = MRSpaceTest_MeadowMap;
	Input.SavedSpace = EMemoryRoomSpace::AlbumRoom;
	Input.bSavedSpaceAvailable = false;
	FMemoryRoomStartupDecision D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestEqual(TEXT("missing: shows the Meadow"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::Meadow));
	TestFalse(TEXT("missing: no travel"), D.bTravel);
	TestFalse(TEXT("missing: not dark"), D.bStartDark);
	TestTrue(TEXT("missing: warns"), D.bFellBack);

	// Available but this launch already travelled once: no loop.
	Input.bSavedSpaceAvailable = true;
	Input.bAutoTravelUsed = true;
	D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestEqual(TEXT("loop guard: shows the Meadow"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::Meadow));
	TestFalse(TEXT("loop guard: no second travel"), D.bTravel);
	TestTrue(TEXT("loop guard: warns"), D.bFellBack);

	// Available, first launch: travel once, starting dark.
	Input.bAutoTravelUsed = false;
	D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestTrue(TEXT("available: travels"), D.bTravel);
	TestEqual(TEXT("available: to the Album Room"), static_cast<int32>(D.TravelSpace), static_cast<int32>(EMemoryRoomSpace::AlbumRoom));
	TestTrue(TEXT("available: dark while travelling"), D.bStartDark);

	// Saved Hallway in the Meadow map stays today's in-world behaviour.
	Input.SavedSpace = EMemoryRoomSpace::Hallway;
	D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestEqual(TEXT("saved Hallway shows the Hallway"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::Hallway));
	TestFalse(TEXT("saved Hallway: no travel"), D.bTravel);
	TestFalse(TEXT("saved Hallway: not dark"), D.bStartDark);

	// The real subsystem: the kill switch makes the Album Room unavailable.
	IConsoleVariable* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("mr.Spaces.AlbumRoom"));
	if (!TestNotNull(TEXT("mr.Spaces.AlbumRoom exists"), Switch))
	{
		return false;
	}
	TestEqual(TEXT("mr.Spaces.AlbumRoom defaults to 1"), Switch->GetInt(), 1);
	const int32 Previous = Switch->GetInt();
	{
		FMRSpaceTest_Fixture F;
		Switch->Set(0, ECVF_SetByConsole);
		TestFalse(TEXT("switch 0: AlbumRoom unavailable"), F.Spaces->IsSpaceAvailable(EMemoryRoomSpace::AlbumRoom));
		TestTrue(TEXT("switch 0: Meadow available"), F.Spaces->IsSpaceAvailable(EMemoryRoomSpace::Meadow));
		TestTrue(TEXT("switch 0: Hallway available"), F.Spaces->IsSpaceAvailable(EMemoryRoomSpace::Hallway));
		Switch->Set(1, ECVF_SetByConsole);
		TestEqual(TEXT("switch 1: AlbumRoom available exactly when its map exists"),
			F.Spaces->IsSpaceAvailable(EMemoryRoomSpace::AlbumRoom), FPackageName::DoesPackageExist(MRSpaceTest_AlbumMap.ToString()));
	}
	Switch->Set(Previous, ECVF_SetByConsole);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightSpaceArriveDarkTest, "MemoryRoom.Overnight.Space.ArriveDark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightSpaceArriveDarkTest::RunTest(const FString& Parameters)
{
	// Travel or in-world switch.
	TestTrue(TEXT("Meadow -> AlbumRoom travels"), FMemoryRoomSpaceRules::NeedsTravel(EMemoryRoomSpace::AlbumRoom, MRSpaceTest_MeadowMap));
	TestFalse(TEXT("Meadow -> Hallway stays in-world"), FMemoryRoomSpaceRules::NeedsTravel(EMemoryRoomSpace::Hallway, MRSpaceTest_MeadowMap));
	TestTrue(TEXT("AlbumRoom -> Meadow travels"), FMemoryRoomSpaceRules::NeedsTravel(EMemoryRoomSpace::Meadow, MRSpaceTest_AlbumMap));
	TestTrue(TEXT("AlbumRoom -> Hallway travels"), FMemoryRoomSpaceRules::NeedsTravel(EMemoryRoomSpace::Hallway, MRSpaceTest_AlbumMap));
	TestFalse(TEXT("another map keeps the in-world switch"), FMemoryRoomSpaceRules::NeedsTravel(EMemoryRoomSpace::Hallway, FName(TEXT("/Game/Maps/SomeTestMap"))));
	TestEqual(TEXT("PIE prefix removed"), FMemoryRoomSpaceRules::NormalizeMapName(TEXT("/Game/Maps/UEDPIE_0_AlbumRoom")), MRSpaceTest_AlbumMap);

	// The travel subsystem carries the arrival across OpenLevel, once.
	// A game-instance subsystem must live inside a game instance.
	UGameInstance* TravelOwner = NewObject<UGameInstance>(GetTransientPackage());
	TravelOwner->AddToRoot();
	UMemoryRoomTravelSubsystem* Travel = NewObject<UMemoryRoomTravelSubsystem>(TravelOwner);
	Travel->AddToRoot();
	FMemoryRoomPendingArrival Sent;
	Sent.Space = EMemoryRoomSpace::AlbumRoom;
	Sent.ExpectedMap = MRSpaceTest_AlbumMap;
	Sent.bArriveDark = true;
	Travel->SetPendingArrival(Sent);
	FMemoryRoomStartupInput Input;
	Input.CurrentMap = MRSpaceTest_AlbumMap;
	Input.bHasArrival = Travel->ConsumeArrival(Input.Arrival);
	TestTrue(TEXT("arrival carried"), Input.bHasArrival);
	TestEqual(TEXT("arrival space"), static_cast<int32>(Input.Arrival.Space), static_cast<int32>(EMemoryRoomSpace::AlbumRoom));
	FMemoryRoomPendingArrival Again;
	TestFalse(TEXT("arrival is one-shot"), Travel->ConsumeArrival(Again));
	TestFalse(TEXT("TravelToSpace without a world does nothing"), Travel->TravelToSpace(nullptr, EMemoryRoomSpace::AlbumRoom, MRSpaceTest_AlbumMap, true));
	TestFalse(TEXT("a refused travel leaves no arrival"), Travel->HasPendingArrival());
	Travel->RemoveFromRoot();
	TravelOwner->RemoveFromRoot();

	FMemoryRoomStartupDecision D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestEqual(TEXT("arrived: shows the Album Room"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::AlbumRoom));
	TestTrue(TEXT("arrived: starts dark"), D.bStartDark);
	TestFalse(TEXT("arrived: never travels again"), D.bTravel);
	TestFalse(TEXT("arrived: no fallback"), D.bFellBack);

	// Back to the Hallway: the in-world space is applied on arrival in the Meadow map.
	Input.CurrentMap = MRSpaceTest_MeadowMap;
	Input.Arrival.Space = EMemoryRoomSpace::Hallway;
	Input.Arrival.ExpectedMap = MRSpaceTest_MeadowMap;
	D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestEqual(TEXT("arrived in Meadow map: shows the Hallway"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::Hallway));
	TestTrue(TEXT("arrived in Meadow map: starts dark"), D.bStartDark);

	// The engine opened a different map than the travel asked for: stay, fall back, still dark.
	Input.Arrival.Space = EMemoryRoomSpace::AlbumRoom;
	Input.Arrival.ExpectedMap = MRSpaceTest_AlbumMap;
	D = FMemoryRoomSpaceRules::DecideStartup(Input);
	TestEqual(TEXT("wrong map: shows the Meadow"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::Meadow));
	TestTrue(TEXT("wrong map: warns"), D.bFellBack);
	TestFalse(TEXT("wrong map: no travel"), D.bTravel);
	TestTrue(TEXT("wrong map: still starts dark"), D.bStartDark);

	// Album Room map opened directly (no travel): it is the Album Room, not dark.
	FMemoryRoomStartupInput Direct;
	Direct.CurrentMap = MRSpaceTest_AlbumMap;
	D = FMemoryRoomSpaceRules::DecideStartup(Direct);
	TestEqual(TEXT("direct: Album Room"), static_cast<int32>(D.ShowSpace), static_cast<int32>(EMemoryRoomSpace::AlbumRoom));
	TestFalse(TEXT("direct: not dark"), D.bStartDark);

	// The real space subsystem: an arrival is fully dark at once, stays dark until the load flow
	// releases it, then clears.
	{
		FMRSpaceTest_Fixture F;
		UMemoryRoomTravelSubsystem::ApplyArrivalDark(*F.Spaces);
		TestEqual(TEXT("arrival dark before the first tick"), F.Spaces->GetFadeAmount(), 1.0f);
		TestTrue(TEXT("arrival is a hold"), F.Spaces->IsHoldingDark());
		F.Step(2.0f);
		TestEqual(TEXT("still dark while loading"), F.Spaces->GetFadeAmount(), 1.0f);
		F.Spaces->ReleaseDark(UMemoryRoomTravelSubsystem::ArrivalDarkOwner(), 0.45f);
		TestFalse(TEXT("load-flow reveal releases the arrival"), F.Spaces->IsHoldingDark());
		F.Step(0.25f);
		TestTrue(TEXT("revealing"), F.Spaces->GetFadeAmount() > 0.0f && F.Spaces->GetFadeAmount() < 1.0f);
		F.Step(0.25f);
		TestEqual(TEXT("clear after the reveal"), F.Spaces->GetFadeAmount(), 0.0f);
	}

	// Nothing reveals (stuck-dark risk): the watchdog clears the arrival at 8 s.
	{
		FMRSpaceTest_Fixture F;
		UMemoryRoomTravelSubsystem::ApplyArrivalDark(*F.Spaces);
		F.Step(7.9f);
		TestTrue(TEXT("7.9 s: arrival still dark"), F.Spaces->IsHoldingDark());
		F.Step(0.2f);
		TestFalse(TEXT("8.1 s: watchdog released the arrival"), F.Spaces->IsHoldingDark());
		F.Step(1.0f);
		TestEqual(TEXT("clear after the watchdog"), F.Spaces->GetFadeAmount(), 0.0f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
