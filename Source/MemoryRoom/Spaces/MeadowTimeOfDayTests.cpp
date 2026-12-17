// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Reverse.h"
#include "Spaces/MeadowTimeOfDayDirector.h"

namespace
{
	FMeadowTimeOfDayView MeadowTodTestView(const TCHAR* Name, const TCHAR* Level, float Start)
	{
		FMeadowTimeOfDayView V;
		V.ViewName = FName(Name);
		V.LevelName = FName(Level);
		V.StartHour = Start;
		return V;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeadowTodPickViewTest, "MemoryRoom.Meadow.TimeOfDay.PickView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMeadowTodPickViewTest::RunTest(const FString& Parameters)
{
	TArray<FMeadowTimeOfDayView> Table;
	Table.Add(MeadowTodTestView(TEXT("Morning"), TEXT("Meadow_Morning"), 6.0f));
	Table.Add(MeadowTodTestView(TEXT("Day"), TEXT("Meadow_Day"), 10.0f));
	Table.Add(MeadowTodTestView(TEXT("Evening"), TEXT("Meadow_Evening"), 15.5f));
	Table.Add(MeadowTodTestView(TEXT("Night"), TEXT("Meadow_Night"), 20.0f));

	struct FCase { float Hour; const TCHAR* Expected; };
	const FCase Cases[] = {
		{ 6.0f, TEXT("Morning") }, { 10.0f, TEXT("Day") }, { 15.5f, TEXT("Evening") }, { 20.0f, TEXT("Night") },
		{ 8.0f, TEXT("Morning") }, { 12.0f, TEXT("Day") }, { 17.0f, TEXT("Evening") }, { 22.0f, TEXT("Night") },
		{ 2.0f, TEXT("Night") }, { 23.99f, TEXT("Night") }, { 0.0f, TEXT("Night") }, { 5.99f, TEXT("Night") },
		{ 9.99f, TEXT("Morning") }, { 15.49f, TEXT("Day") }, { 19.99f, TEXT("Evening") },
		{ 25.0f, TEXT("Night") },   // wraps to 1.0
		{ -1.0f, TEXT("Night") },   // wraps to 23.0
		{ 30.0f, TEXT("Morning") }, // wraps to 6.0
		{ -14.0f, TEXT("Day") },    // wraps to 10.0
	};

	TArray<FMeadowTimeOfDayView> Reversed(Table);
	Algo::Reverse(Reversed);
	TArray<FMeadowTimeOfDayView> Rotated;
	Rotated.Add(Table[2]);
	Rotated.Add(Table[0]);
	Rotated.Add(Table[3]);
	Rotated.Add(Table[1]);

	for (const FCase& C : Cases)
	{
		const FName Expected(C.Expected);
		TestEqual(FString::Printf(TEXT("Hour %.2f"), C.Hour), AMeadowTimeOfDayDirector::PickView(C.Hour, Table), Expected);
		TestEqual(FString::Printf(TEXT("Hour %.2f (reversed)"), C.Hour), AMeadowTimeOfDayDirector::PickView(C.Hour, Reversed), Expected);
		TestEqual(FString::Printf(TEXT("Hour %.2f (shuffled)"), C.Hour), AMeadowTimeOfDayDirector::PickView(C.Hour, Rotated), Expected);
	}

	TestEqual(TEXT("Empty array"), AMeadowTimeOfDayDirector::PickView(12.0f, TArray<FMeadowTimeOfDayView>()), FName(NAME_None));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
