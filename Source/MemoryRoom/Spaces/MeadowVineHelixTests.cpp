// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Layout/MemoryRoomSpiralLayout.h"
#include "Spaces/MeadowVineHelix.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMeadowVineSamplesTest, "MemoryRoom.Meadow.VineHelix.Samples",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMeadowVineSamplesTest::RunTest(const FString& Parameters)
{
	const FMemoryRoomSpiralSettings Settings;
	constexpr float SegmentCm = 80.0f;

	TArray<FVector> Points;
	AMeadowVineHelix::BuildSamplePoints(Settings, 0.0f, 15.0f, SegmentCm, Points);

	TestTrue(TEXT("a 15 unit range yields several points"), Points.Num() > 3);
	if (Points.Num() > 0)
	{
		TestTrue(TEXT("first point is the curve at offset 0"),
			Points[0].Equals(FMemoryRoomSpiralLayout::EvaluateLocalPosition(Settings, 0.0f), 0.01f));
	}
	// Every gap except the last (the range end closes the vine) is one segment long.
	for (int32 i = 0; i + 2 < Points.Num(); ++i)
	{
		const float Gap = FVector::Dist(Points[i], Points[i + 1]);
		TestTrue(*FString::Printf(TEXT("gap %d is 80 cm +/- 5 (got %.2f)"), i, Gap), FMath::Abs(Gap - SegmentCm) <= 5.0f);
	}
	if (Points.Num() >= 2)
	{
		TestTrue(TEXT("last gap is no longer than a segment (+5)"),
			FVector::Dist(Points.Last(1), Points.Last()) <= SegmentCm + 5.0f);
		TestTrue(TEXT("last point is the curve at offset 15"),
			Points.Last().Equals(FMemoryRoomSpiralLayout::EvaluateLocalPosition(Settings, 15.0f), 0.01f));
	}

	TArray<FVector> Again;
	AMeadowVineHelix::BuildSamplePoints(Settings, 0.0f, 15.0f, SegmentCm, Again);
	bool bIdentical = Again.Num() == Points.Num();
	for (int32 i = 0; bIdentical && i < Points.Num(); ++i)
	{
		bIdentical = Points[i] == Again[i];
	}
	TestTrue(TEXT("same input gives identical output"), bIdentical);

	TArray<FVector> Empty;
	AMeadowVineHelix::BuildSamplePoints(Settings, 5.0f, 5.0f, SegmentCm, Empty);
	TestTrue(TEXT("EndOffset == StartOffset gives at most one point"), Empty.Num() <= 1);
	AMeadowVineHelix::BuildSamplePoints(Settings, 5.0f, -3.0f, SegmentCm, Empty);
	TestTrue(TEXT("EndOffset < StartOffset gives at most one point"), Empty.Num() <= 1);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
