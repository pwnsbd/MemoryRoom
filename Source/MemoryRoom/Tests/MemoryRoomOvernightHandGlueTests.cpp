// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Interaction/MemoryRoomHandInputComponent.h"

// Expected values from the spec: a menu toggle reached from an input folds a held press into one
// (BUILDER_RULES 9, interaction.md 3.5 "fire once per pinch"); near take = pinch within 6 cm of a print
// or 12 cm of its face centre, nearest wins (interaction.md 1, table talk 3.5).

#define MRHandGlueTests_Flags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandGlueTests_SummonFoldOnePerHold, "MemoryRoom.Overnight.HandGlue.SummonFoldOnePerHold", MRHandGlueTests_Flags)
bool FMRHandGlueTests_SummonFoldOnePerHold::RunTest(const FString& Parameters)
{
	FMRHandSummonFold Fold;
	int32 Toggles = 0;

	// One pinch held for 3 s at 72 Hz, with the summon signal repeating every frame of the hold.
	for (int32 Frame = 0; Frame < 216; ++Frame)
	{
		Toggles += Fold.Update(true, true) ? 1 : 0;
	}
	TestEqual(TEXT("a held summon toggles once"), Toggles, 1);

	// Signal drops while the pinch is still held: still no new toggle.
	Toggles += Fold.Update(false, true) ? 1 : 0;
	Toggles += Fold.Update(true, true) ? 1 : 0;
	TestEqual(TEXT("no re-toggle until the pinch opens"), Toggles, 1);

	// Pinch opens, then a second summon: a second toggle.
	Toggles += Fold.Update(false, false) ? 1 : 0;
	Toggles += Fold.Update(true, true) ? 1 : 0;
	TestEqual(TEXT("second pinch toggles again"), Toggles, 2);

	// Single-frame summon edges with a release in between: one toggle each.
	Fold.Reset();
	Toggles = 0;
	for (int32 Press = 0; Press < 3; ++Press)
	{
		Toggles += Fold.Update(true, true) ? 1 : 0;
		Toggles += Fold.Update(false, true) ? 1 : 0;
		Toggles += Fold.Update(false, false) ? 1 : 0;
	}
	TestEqual(TEXT("three separate pinches toggle three times"), Toggles, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandGlueTests_NearTakeRadii, "MemoryRoom.Overnight.HandGlue.NearTakeRadii", MRHandGlueTests_Flags)
bool FMRHandGlueTests_NearTakeRadii::RunTest(const FString& Parameters)
{
	const FMRNearTakeRule Rule;
	TestTrue(TEXT("5.9 cm from the print qualifies"), Rule.Qualifies(5.9f, 30.f));
	TestTrue(TEXT("6.0 cm from the print qualifies"), Rule.Qualifies(6.0f, 30.f));
	TestFalse(TEXT("6.5 cm from the print and 30 cm from centre does not"), Rule.Qualifies(6.5f, 30.f));
	TestTrue(TEXT("11.9 cm from the centre qualifies"), Rule.Qualifies(8.f, 11.9f));
	TestFalse(TEXT("12.5 cm from the centre, 8 cm from the print does not"), Rule.Qualifies(8.f, 12.5f));
	TestTrue(TEXT("unknown print distance falls back to the centre rule"), Rule.Qualifies(-1.f, 10.f));
	TestFalse(TEXT("unknown print distance, far centre"), Rule.Qualifies(-1.f, 13.f));
	TestTrue(TEXT("touching the print qualifies"), Rule.Qualifies(0.f, 20.f));
	TestTrue(TEXT("nearer print scores lower"), Rule.Score(2.f, 15.f) < Rule.Score(4.f, 5.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
