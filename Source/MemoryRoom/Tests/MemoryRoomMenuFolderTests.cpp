// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Menu/MemoryRoomMenuActor.h"

// Spec: docs/contracts/image-viewing.md V4. The menu cannot be built without a world, so this
// tests the folder window's state logic (FMemoryRoomMenuFolderState), which the menu actor uses.
// Opening the menu shows no folder window; only a Choose folder press opens it; picking a folder,
// its Close button, and closing and reopening the menu all leave it closed.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRMenuFolderStateTest, "MemoryRoom.Menu.FolderWindow.OnlyOnChooseFolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRMenuFolderStateTest::RunTest(const FString& Parameters)
{
	FMemoryRoomMenuFolderState State;
	TestFalse(TEXT("closed before the menu ever opens"), State.bOpen);

	State.OnMenuOpened();
	TestFalse(TEXT("opening the menu does not open the folder window"), State.bOpen);

	State.OnChooseFolderPressed();
	TestTrue(TEXT("Choose folder opens the folder window"), State.bOpen);

	State.OnMenuClosed();
	TestFalse(TEXT("closing the menu closes the folder window"), State.bOpen);
	State.OnMenuOpened();
	TestFalse(TEXT("reopening the menu starts with the folder window closed"), State.bOpen);

	State.OnChooseFolderPressed();
	State.OnFolderPicked();
	TestFalse(TEXT("picking a folder closes the folder window"), State.bOpen);

	State.OnChooseFolderPressed();
	State.OnBrowserClosed();
	TestFalse(TEXT("the window's Close button closes it"), State.bOpen);

	// A stale open state from the previous session must not survive a menu open.
	State.bOpen = true;
	State.OnMenuOpened();
	TestFalse(TEXT("a stale open state is cleared when the menu opens"), State.bOpen);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
