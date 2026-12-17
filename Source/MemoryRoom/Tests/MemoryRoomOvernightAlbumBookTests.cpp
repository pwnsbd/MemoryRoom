// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Spaces/MemoryRoomAlbumBookActor.h"

// Which prints show while a page turns (brief, T11): the old spread's prints are hidden at mid-turn and
// the new spread's shown; the page that rides the leaf is never shown.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMemoryRoomOvernightAlbumBookVisibilityTest, "MemoryRoom.Overnight.AlbumBook.TurnVisibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMemoryRoomOvernightAlbumBookVisibilityTest::RunTest(const FString& Parameters)
{
	using Book = AMemoryRoomAlbumBookActor;

	// At rest: only the open spread, both pages.
	TestTrue(TEXT("rest: open spread left"), Book::IsPrintVisible(2, false, 2, false, 0, 0, false));
	TestTrue(TEXT("rest: open spread right"), Book::IsPrintVisible(2, true, 2, false, 0, 0, false));
	TestFalse(TEXT("rest: other spread"), Book::IsPrintVisible(3, true, 2, false, 0, 0, false));

	// Forward 2 -> 3, before mid-turn: the old left page shows, the old right page rides the leaf.
	TestTrue(TEXT("fwd early: old left shows"), Book::IsPrintVisible(2, false, 2, true, 2, 3, false));
	TestFalse(TEXT("fwd early: old right hidden"), Book::IsPrintVisible(2, true, 2, true, 2, 3, false));
	TestFalse(TEXT("fwd early: new spread hidden"), Book::IsPrintVisible(3, true, 2, true, 2, 3, false));

	// Forward after mid-turn: old prints are hidden, the new right page shows.
	TestFalse(TEXT("fwd late: old left hidden"), Book::IsPrintVisible(2, false, 2, true, 2, 3, true));
	TestTrue(TEXT("fwd late: new right shows"), Book::IsPrintVisible(3, true, 2, true, 2, 3, true));
	TestFalse(TEXT("fwd late: new left waits for the leaf"), Book::IsPrintVisible(3, false, 2, true, 2, 3, true));

	// Back 2 -> 1 mirrors it.
	TestTrue(TEXT("back early: old right shows"), Book::IsPrintVisible(2, true, 2, true, 2, 1, false));
	TestFalse(TEXT("back early: old left hidden"), Book::IsPrintVisible(2, false, 2, true, 2, 1, false));
	TestTrue(TEXT("back late: new left shows"), Book::IsPrintVisible(1, false, 2, true, 2, 1, true));
	TestFalse(TEXT("back late: new right waits for the leaf"), Book::IsPrintVisible(1, true, 2, true, 2, 1, true));
	TestFalse(TEXT("back late: old right hidden"), Book::IsPrintVisible(2, true, 2, true, 2, 1, true));

	// When the turn ends the new spread is open and shows on both pages.
	TestTrue(TEXT("end: new left"), Book::IsPrintVisible(3, false, 3, false, 2, 3, true));
	TestTrue(TEXT("end: new right"), Book::IsPrintVisible(3, true, 3, false, 2, 3, true));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
