// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Input/MemoryRoomInputLogic.h"

namespace MRInputTests
{
	constexpr float FrameSeconds = 1.f / 90.f;

	/** Feeds Frames ticks of one state at 90 fps and returns how many events fired. */
	int32 Feed(FMRPressFold& Fold, bool bDown, int32 Frames)
	{
		int32 Events = 0;
		for (int32 i = 0; i < Frames; ++i)
		{
			Events += Fold.Tick(bDown, FrameSeconds) ? 1 : 0;
		}
		return Events;
	}

	int32 FramesFor(float Seconds)
	{
		return FMath::Max(1, FMath::RoundToInt(Seconds / FrameSeconds));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRInputEdgeTest, "MemoryRoom.Input.Edge.OneFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRInputEdgeTest::RunTest(const FString& Parameters)
{
	FMRButtonEdge Edge;

	// Frame 0: up -> nothing.
	Edge.Tick(false);
	TestFalse(TEXT("idle down"), Edge.bDown);
	TestFalse(TEXT("idle pressed"), Edge.bPressed);
	TestFalse(TEXT("idle released"), Edge.bReleased);

	// Frame 1: goes down -> Pressed this frame only.
	Edge.Tick(true);
	TestTrue(TEXT("press frame down"), Edge.bDown);
	TestTrue(TEXT("press frame pressed"), Edge.bPressed);
	TestFalse(TEXT("press frame released"), Edge.bReleased);

	// Frames 2-3: held -> down, no edges.
	for (int32 i = 0; i < 2; ++i)
	{
		Edge.Tick(true);
		TestTrue(TEXT("held down"), Edge.bDown);
		TestFalse(TEXT("held pressed"), Edge.bPressed);
		TestFalse(TEXT("held released"), Edge.bReleased);
	}

	// Frame 4: goes up -> Released this frame only.
	Edge.Tick(false);
	TestFalse(TEXT("release frame down"), Edge.bDown);
	TestFalse(TEXT("release frame pressed"), Edge.bPressed);
	TestTrue(TEXT("release frame released"), Edge.bReleased);

	// Frame 5: still up -> no edges.
	Edge.Tick(false);
	TestFalse(TEXT("after release down"), Edge.bDown);
	TestFalse(TEXT("after release pressed"), Edge.bPressed);
	TestFalse(TEXT("after release released"), Edge.bReleased);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRInputFoldHoldTest, "MemoryRoom.Input.Fold.HoldLengths",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRInputFoldHoldTest::RunTest(const FString& Parameters)
{
	const float Holds[] = { 0.05f, 0.5f, 2.0f };
	for (const float Hold : Holds)
	{
		FMRPressFold Fold;
		int32 Events = MRInputTests::Feed(Fold, false, MRInputTests::FramesFor(0.5f));
		Events += MRInputTests::Feed(Fold, true, MRInputTests::FramesFor(Hold));
		Events += MRInputTests::Feed(Fold, false, MRInputTests::FramesFor(1.0f));
		TestEqual(FString::Printf(TEXT("held %.2f s gives one event"), Hold), Events, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRInputFoldRepeatTest, "MemoryRoom.Input.Fold.RepeatEveryFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRInputFoldRepeatTest::RunTest(const FString& Parameters)
{
	const int32 Frames = MRInputTests::FramesFor(2.0f);

	// Reported down on every frame for 2 s.
	{
		FMRPressFold Fold;
		int32 Events = MRInputTests::Feed(Fold, true, Frames);
		Events += MRInputTests::Feed(Fold, false, MRInputTests::FramesFor(1.0f));
		TestEqual(TEXT("down every frame for 2 s gives one event"), Events, 1);
	}

	// Flickering down/up on alternate frames for 2 s (each up gap is one frame, well under MinUpSeconds).
	{
		FMRPressFold Fold;
		int32 Events = 0;
		for (int32 i = 0; i < Frames; ++i)
		{
			Events += Fold.Tick((i % 2) == 0, MRInputTests::FrameSeconds) ? 1 : 0;
		}
		Events += MRInputTests::Feed(Fold, false, MRInputTests::FramesFor(1.0f));
		TestEqual(TEXT("flicker every frame for 2 s gives one event"), Events, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRInputFoldTwoPressTest, "MemoryRoom.Input.Fold.TwoPresses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRInputFoldTwoPressTest::RunTest(const FString& Parameters)
{
	FMRPressFold Fold;
	int32 Events = MRInputTests::Feed(Fold, true, MRInputTests::FramesFor(0.1f));
	Events += MRInputTests::Feed(Fold, false, MRInputTests::FramesFor(0.3f));
	Events += MRInputTests::Feed(Fold, true, MRInputTests::FramesFor(0.1f));
	Events += MRInputTests::Feed(Fold, false, MRInputTests::FramesFor(1.0f));
	TestEqual(TEXT("two presses 0.3 s apart give two events"), Events, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRInputSourceTest, "MemoryRoom.Input.Source.Choice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRInputSourceTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("nothing tracked"), MRInput_ChooseSource(false, false) == EMemoryRoomPointerSource::None);
	TestTrue(TEXT("controller only"), MRInput_ChooseSource(false, true) == EMemoryRoomPointerSource::Controller);
	TestTrue(TEXT("hand only"), MRInput_ChooseSource(true, false) == EMemoryRoomPointerSource::Hand);
	TestTrue(TEXT("hand beats controller"), MRInput_ChooseSource(true, true) == EMemoryRoomPointerSource::Hand);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
