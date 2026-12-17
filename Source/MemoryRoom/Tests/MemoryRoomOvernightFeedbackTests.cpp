// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "Spaces/MemoryRoomThemeAsset.h"
#include "Sound/SoundWave.h"

// These tests drive the real subsystem object without a world: the decision logic (row lookup,
// debounce, hand rule, haptic spacing, theme fallback) runs and is counted in GetStats(); only the
// engine calls that need a world (spawning audio, the player controller) are skipped.
// Stats therefore count decisions, not sounds actually heard.

namespace
{
	struct FMRFeedbackTest_Fixture
	{
		UMemoryRoomFeedbackSubsystem* Bus = nullptr;
		UDataTable* Table = nullptr;
		USoundWave* Sound = nullptr;
		double Clock = 100.0;

		FMRFeedbackTest_Fixture()
		{
			Bus = NewObject<UMemoryRoomFeedbackSubsystem>(GetTransientPackage());
			Bus->AddToRoot();
			Table = NewObject<UDataTable>(GetTransientPackage());
			Table->AddToRoot();
			Table->RowStruct = FMemoryRoomFeedbackRow::StaticStruct();
			Sound = NewObject<USoundWave>(GetTransientPackage());
			Sound->AddToRoot();
			Bus->SetTimeSourceForTests([this]() { return Clock; });
		}

		~FMRFeedbackTest_Fixture()
		{
			Bus->SetTimeSourceForTests(TFunction<double()>());
			Bus->RemoveFromRoot();
			Table->RemoveFromRoot();
			Sound->RemoveFromRoot();
		}

		void AddRow(const TCHAR* Name, float MinInterval, float HapticAmplitude, float HapticSeconds)
		{
			FMemoryRoomFeedbackRow Row;
			Row.Sounds.Add(TSoftObjectPtr<USoundBase>(Sound));
			Row.MinIntervalSeconds = MinInterval;
			Row.HapticAmplitude = HapticAmplitude;
			Row.HapticSeconds = HapticSeconds;
			Table->AddRow(FName(Name), Row);
		}

		FMemoryRoomFeedbackContext Ctx(EControllerHand Hand, EMemoryRoomPointerSource Source = EMemoryRoomPointerSource::Controller) const
		{
			FMemoryRoomFeedbackContext C;
			C.Location = FVector(100.0, 50.0, 120.0);
			C.Hand = Hand;
			C.Source = Source;
			return C;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRFeedbackDebounceTest, "MemoryRoom.Overnight.Feedback.Debounce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRFeedbackDebounceTest::RunTest(const FString& Parameters)
{
	FMRFeedbackTest_Fixture F;
	F.AddRow(TEXT("PhotoHover"), 0.5f, 0.f, 0.f);
	F.Bus->SetTable(F.Table);

	F.Bus->Play(EMemoryRoomFeedback::PhotoHover, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("first hover plays"), F.Bus->GetStats().SoundsFromTable, 1);

	F.Clock += 0.1;
	F.Bus->Play(EMemoryRoomFeedback::PhotoHover, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("hover 100 ms later on the same hand is dropped"), F.Bus->GetStats().Debounced, 1);
	TestEqual(TEXT("still one sound"), F.Bus->GetStats().SoundsFromTable, 1);

	F.Bus->Play(EMemoryRoomFeedback::PhotoHover, F.Ctx(EControllerHand::Left));
	TestEqual(TEXT("the other hand is its own debounce slot"), F.Bus->GetStats().SoundsFromTable, 2);

	F.Clock += 0.5;
	F.Bus->Play(EMemoryRoomFeedback::PhotoHover, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("after the row's interval the hover plays again"), F.Bus->GetStats().SoundsFromTable, 3);
	TestEqual(TEXT("debounce count unchanged"), F.Bus->GetStats().Debounced, 1);
	TestEqual(TEXT("four requests"), F.Bus->GetStats().Requests, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRFeedbackFallbackTest, "MemoryRoom.Overnight.Feedback.FallbackToTheme",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRFeedbackFallbackTest::RunTest(const FString& Parameters)
{
	FMRFeedbackTest_Fixture F;
	UMemoryRoomThemeAsset* Theme = NewObject<UMemoryRoomThemeAsset>(GetTransientPackage());
	Theme->AddToRoot();
	Theme->Audio.HoverChime = F.Sound;
	Theme->Audio.GrabTone = F.Sound;
	Theme->Audio.ScrollWhoosh = F.Sound;
	F.Bus->SetThemeFallback(Theme);

	// No table at all.
	F.Bus->Play(EMemoryRoomFeedback::PhotoHover, F.Ctx(EControllerHand::Right));
	F.Bus->Play(EMemoryRoomFeedback::PhotoGrab, F.Ctx(EControllerHand::Right));
	F.Bus->Play(EMemoryRoomFeedback::ScrollWhoosh, F.Ctx(EControllerHand::AnyHand));
	TestEqual(TEXT("hover, grab and scroll fall back to the theme cues"), F.Bus->GetStats().SoundsFromTheme, 3);
	TestEqual(TEXT("nothing from the table"), F.Bus->GetStats().SoundsFromTable, 0);

	// Events the theme has no cue for stay silent.
	F.Bus->Play(EMemoryRoomFeedback::PageFlip, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("an event with no theme cue is silent"), F.Bus->GetStats().SoundsFromTheme, 3);

	// A table with a row for hover only: hover uses the table, grab (no row) still uses the theme.
	F.AddRow(TEXT("PhotoHover"), 0.f, 0.f, 0.f);
	F.Bus->SetTable(F.Table);
	F.Clock += 1.0;
	F.Bus->Play(EMemoryRoomFeedback::PhotoHover, F.Ctx(EControllerHand::Right));
	F.Bus->Play(EMemoryRoomFeedback::PhotoGrab, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("hover now comes from the table"), F.Bus->GetStats().SoundsFromTable, 1);
	TestEqual(TEXT("grab has no row and still uses the theme"), F.Bus->GetStats().SoundsFromTheme, 4);

	Theme->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRFeedbackHandSourceTest, "MemoryRoom.Overnight.Feedback.HandSourceNoHaptic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRFeedbackHandSourceTest::RunTest(const FString& Parameters)
{
	FMRFeedbackTest_Fixture F;
	F.AddRow(TEXT("PhotoGrab"), 0.f, 1.f, 0.05f);
	F.Bus->SetTable(F.Table);

	F.Bus->Play(EMemoryRoomFeedback::PhotoGrab, F.Ctx(EControllerHand::Right, EMemoryRoomPointerSource::Hand));
	TestEqual(TEXT("a bare hand still gets the sound"), F.Bus->GetStats().SoundsFromTable, 1);
	TestEqual(TEXT("a bare hand gets no haptic"), F.Bus->GetStats().HapticsPlayed, 0);
	TestEqual(TEXT("and it is counted as skipped for the hand source"), F.Bus->GetStats().HapticsSkippedHandSource, 1);

	F.Clock += 1.0;
	F.Bus->Play(EMemoryRoomFeedback::PhotoGrab, F.Ctx(EControllerHand::Right, EMemoryRoomPointerSource::Controller));
	TestEqual(TEXT("a controller gets the haptic"), F.Bus->GetStats().HapticsPlayed, 1);

	F.Clock += 1.0;
	F.Bus->Play(EMemoryRoomFeedback::PhotoGrab, F.Ctx(EControllerHand::AnyHand, EMemoryRoomPointerSource::Controller));
	TestEqual(TEXT("AnyHand has no haptic"), F.Bus->GetStats().HapticsPlayed, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRFeedbackHapticSpacingTest, "MemoryRoom.Overnight.Feedback.HapticSpacing40ms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRFeedbackHapticSpacingTest::RunTest(const FString& Parameters)
{
	FMRFeedbackTest_Fixture F;
	// Two different events so the per-event debounce does not hide the haptic rule.
	F.AddRow(TEXT("PhotoGrab"), 0.f, 1.f, 0.05f);
	F.AddRow(TEXT("MenuPress"), 0.f, 1.f, 0.05f);
	F.Bus->SetTable(F.Table);

	F.Bus->Play(EMemoryRoomFeedback::PhotoGrab, F.Ctx(EControllerHand::Right));
	F.Clock += 0.030;
	F.Bus->Play(EMemoryRoomFeedback::MenuPress, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("30 ms later on the same hand: dropped"), F.Bus->GetStats().HapticsDropped, 1);
	TestEqual(TEXT("only the first haptic played"), F.Bus->GetStats().HapticsPlayed, 1);
	TestEqual(TEXT("the sound of the second call still played"), F.Bus->GetStats().SoundsFromTable, 2);

	F.Bus->Play(EMemoryRoomFeedback::MenuPress, F.Ctx(EControllerHand::Left));
	TestEqual(TEXT("the other hand has its own spacing"), F.Bus->GetStats().HapticsPlayed, 2);

	F.Clock += 0.020; // 50 ms after the first right-hand haptic
	F.Bus->Play(EMemoryRoomFeedback::MenuPress, F.Ctx(EControllerHand::Right));
	TestEqual(TEXT("50 ms after the first haptic: allowed"), F.Bus->GetStats().HapticsPlayed, 3);
	TestEqual(TEXT("no further drops"), F.Bus->GetStats().HapticsDropped, 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
