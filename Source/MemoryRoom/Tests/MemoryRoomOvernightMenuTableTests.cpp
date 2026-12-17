// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Menu/MemoryRoomMenuTableActor.h"

// Spec: artist.md keeper's table, 120 cm from the head, 35 degrees left of forward, on the floor,
// facing away from the player (its +X points from the head to the table).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRMenuTableSummonPlacementTest, "MemoryRoom.Overnight.MenuTable.SummonPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRMenuTableSummonPlacementTest::RunTest(const FString& Parameters)
{
	const FVector Head(100.f, 200.f, 170.f);
	const FTransform T = FMemoryRoomMenuTableMath::ComputeSummonTransform(Head, 0.f, 5.f, 120.f, -35.f);
	const float Rad = FMath::DegreesToRadians(35.f);
	const FVector Expected(100.f + 120.f * FMath::Cos(Rad), 200.f - 120.f * FMath::Sin(Rad), 5.f);
	TestTrue(TEXT("table stands 120 cm away, 35 degrees to the left, on the floor"), T.GetLocation().Equals(Expected, 0.01f));
	const FVector2D Horizontal(T.GetLocation().X - Head.X, T.GetLocation().Y - Head.Y);
	TestEqual(TEXT("horizontal distance is 120 cm"), static_cast<float>(Horizontal.Size()), 120.f, 0.01f);
	const FVector Forward = T.GetRotation().GetForwardVector();
	TestTrue(TEXT("table +X points away from the player"), FVector2D::DotProduct(FVector2D(Forward.X, Forward.Y), Horizontal.GetSafeNormal()) > 0.999f);

	// Turned around (yaw 180), the same offset is mirrored behind the old view.
	const FTransform Back = FMemoryRoomMenuTableMath::ComputeSummonTransform(FVector::ZeroVector, 180.f, 0.f, 120.f, -35.f);
	TestTrue(TEXT("yaw 180 puts the table at negative X"), Back.GetLocation().X < -90.f);
	return true;
}

// Spec: a summon brings the table back when it is farther than the limit or behind the player.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRMenuTableResummonTest, "MemoryRoom.Overnight.MenuTable.Resummon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRMenuTableResummonTest::RunTest(const FString& Parameters)
{
	const FVector Table(98.f, -69.f, 0.f);
	TestFalse(TEXT("in front and near: stays"), FMemoryRoomMenuTableMath::NeedsResummon(Table, FVector(0.f, 0.f, 170.f), 0.f, 400.f));
	TestTrue(TEXT("walked 5 m away: comes back"), FMemoryRoomMenuTableMath::NeedsResummon(Table, FVector(-500.f, 0.f, 170.f), 0.f, 400.f));
	TestTrue(TEXT("turned around: comes back"), FMemoryRoomMenuTableMath::NeedsResummon(Table, FVector(0.f, 0.f, 170.f), 180.f, 400.f));
	return true;
}

// Spec: pressing dips 0.6 cm and springs back in 120 ms; the table rises 6 cm over the appear.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRMenuTableMotionTest, "MemoryRoom.Overnight.MenuTable.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMRMenuTableMotionTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no dip before the press"), FMemoryRoomMenuTableMath::PressDipCm(0.f, 0.6f, 0.12f), 0.f, 0.0001f);
	TestEqual(TEXT("full 0.6 cm dip at half time"), FMemoryRoomMenuTableMath::PressDipCm(0.06f, 0.6f, 0.12f), -0.6f, 0.001f);
	TestEqual(TEXT("back at rest after 120 ms"), FMemoryRoomMenuTableMath::PressDipCm(0.12f, 0.6f, 0.12f), 0.f, 0.0001f);

	float Offset = 0.f;
	float Scale = 0.f;
	FMemoryRoomMenuTableMath::AppearPose(0.f, 6.f, 0.85f, Offset, Scale);
	TestEqual(TEXT("hidden pose is 6 cm low"), Offset, -6.f, 0.001f);
	TestEqual(TEXT("hidden pose is scaled down"), Scale, 0.85f, 0.001f);
	FMemoryRoomMenuTableMath::AppearPose(1.f, 6.f, 0.85f, Offset, Scale);
	TestEqual(TEXT("rest pose has no offset"), Offset, 0.f, 0.001f);
	TestEqual(TEXT("rest pose is full size"), Scale, 1.f, 0.001f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
