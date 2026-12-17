// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Interaction/MemoryRoomHandSignals.h"
#include "Interaction/MemoryRoomReleaseLogic.h"
#include "Interaction/MemoryRoomThrowView.h"

// Expected values come from docs/contracts/image-viewing.md V3: a throw is >= 100 cm/s with the horizontal
// velocity direction . head->hand horizontal direction >= 0.3 (no upward requirement); the print comes to
// rest 250 cm from the head horizontally, in the thrown direction, at eye height plus the throw's vertical
// angle clamped to +-25 deg, facing the head, 110 cm wide including the border; the flight lasts 0.55 s,
// eases out and starts in the throw direction.

#define MRThrowViewTests_Flags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	constexpr double MRThrowViewTests_Dt = 1.0 / 72.0;

	// 0.3 s of constant velocity at 72 Hz ending at EndPoint.
	void MRThrowViewTests_FillHistory(FMRMotionHistory& History, const FVector& VelocityCmS, const FVector& EndPoint)
	{
		History.Reset();
		const int32 Frames = 22;
		for (int32 i = 0; i < Frames; ++i)
		{
			const double FromEnd = (Frames - 1 - i) * MRThrowViewTests_Dt;
			History.Add(i * MRThrowViewTests_Dt, EndPoint - VelocityCmS * FromEnd);
		}
	}

	EMemoryRoomReleaseKind MRThrowViewTests_Classify(const FVector& Head, const FVector& Hand, const FVector& VelocityCmS)
	{
		FMRReleaseClassifier Classifier;
		Classifier.Config.bThrowEnabled = true;
		FMRMotionHistory History;
		MRThrowViewTests_FillHistory(History, VelocityCmS, Hand);
		FMRReleaseInput In;
		In.History = &History;
		In.HeadLocation = Head;
		In.ReleaseLocation = Hand;
		In.HeldSeconds = 1.f;
		return Classifier.Classify(In).Kind;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRThrowViewTestsClassify, "MemoryRoom.ThrowView.WhatCountsAsAThrow", MRThrowViewTests_Flags)
bool FMRThrowViewTestsClassify::RunTest(const FString& Parameters)
{
	const FVector Head(0.0, 0.0, 160.0);
	const FVector Hand(40.0, 0.0, 130.0);   // in front of the head along +X

	TestTrue(TEXT("90 cm/s away: below 100, not a throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(90.0, 0.0, 0.0)) == EMemoryRoomReleaseKind::LetGo);
	TestTrue(TEXT("150 cm/s level, away: throw (no upward requirement)"),
		MRThrowViewTests_Classify(Head, Hand, FVector(150.0, 0.0, 0.0)) == EMemoryRoomReleaseKind::ThrowEnlarge);
	TestTrue(TEXT("150 cm/s slightly down, away: throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(150.0, 0.0, -30.0)) == EMemoryRoomReleaseKind::ThrowEnlarge);
	TestTrue(TEXT("200 cm/s toward the head: not a throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(-200.0, 0.0, 0.0)) == EMemoryRoomReleaseKind::LetGo);
	TestTrue(TEXT("200 cm/s sideways (dot 0): not a throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(0.0, 200.0, 0.0)) == EMemoryRoomReleaseKind::LetGo);
	// Dot 0.4 (>= 0.3) and dot 0.2 (< 0.3).
	TestTrue(TEXT("200 cm/s at dot 0.4: throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(0.4, FMath::Sqrt(1.0 - 0.16), 0.0) * 200.0) == EMemoryRoomReleaseKind::ThrowEnlarge);
	TestTrue(TEXT("200 cm/s at dot 0.2: not a throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(0.2, FMath::Sqrt(1.0 - 0.04), 0.0) * 200.0) == EMemoryRoomReleaseKind::LetGo);
	TestTrue(TEXT("200 cm/s straight up: no horizontal part, not a throw"),
		MRThrowViewTests_Classify(Head, Hand, FVector(0.0, 0.0, 200.0)) == EMemoryRoomReleaseKind::LetGo);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRThrowViewTestsTarget, "MemoryRoom.ThrowView.ViewingSpot", MRThrowViewTests_Flags)
bool FMRThrowViewTestsTarget::RunTest(const FString& Parameters)
{
	const FVector Head(10.0, -20.0, 165.0);
	const FVector Forward = FVector::ForwardVector;
	const FVector Hand = Head + FVector(30.0, 30.0, -30.0);

	// Level throw along +Y: 250 cm away along +Y, at eye height.
	FMRThrowViewTarget T = MemoryRoomThrowView::ComputeViewTarget(Head, Forward, Hand, FVector(0.0, 300.0, 0.0), 1.5f);
	const FVector Flat = FVector(T.Location.X - Head.X, T.Location.Y - Head.Y, 0.0);
	TestEqual(TEXT("250 cm from the head horizontally"), Flat.Size(), 250.0, 0.01);
	TestTrue(TEXT("in the thrown direction (+Y)"), Flat.GetSafeNormal().Equals(FVector(0.0, 1.0, 0.0), 1e-4));
	TestEqual(TEXT("level throw: eye height"), T.Location.Z, Head.Z, 0.01);

	// Diagonal throw, 20 deg up: 250 cm along the diagonal, 250 * tan 20 above the eye.
	const double Up20 = FMath::DegreesToRadians(20.0);
	const FVector Diagonal = FVector(1.0, 1.0, 0.0).GetSafeNormal();
	T = MemoryRoomThrowView::ComputeViewTarget(Head, Forward, Hand, (Diagonal * FMath::Cos(Up20) + FVector::UpVector * FMath::Sin(Up20)) * 200.0, 1.f);
	const FVector Flat2 = FVector(T.Location.X - Head.X, T.Location.Y - Head.Y, 0.0);
	TestEqual(TEXT("diagonal: 250 cm horizontally"), Flat2.Size(), 250.0, 0.01);
	TestTrue(TEXT("diagonal: in the thrown direction"), Flat2.GetSafeNormal().Equals(Diagonal, 1e-4));
	TestEqual(TEXT("20 deg up follows the throw"), T.Location.Z - Head.Z, 250.0 * FMath::Tan(Up20), 0.01);

	// 60 deg up and 50 deg down clamp to +-25 deg.
	const double Up60 = FMath::DegreesToRadians(60.0);
	T = MemoryRoomThrowView::ComputeViewTarget(Head, Forward, Hand, FVector(FMath::Cos(Up60), 0.0, FMath::Sin(Up60)) * 300.0, 1.f);
	TestEqual(TEXT("60 deg up clamps to 25 deg"), T.ElevationDeg, 25.f, 0.01f);
	TestEqual(TEXT("clamped height = 250 tan 25"), T.Location.Z - Head.Z, 250.0 * FMath::Tan(FMath::DegreesToRadians(25.0)), 0.01);
	const double Down50 = FMath::DegreesToRadians(50.0);
	T = MemoryRoomThrowView::ComputeViewTarget(Head, Forward, Hand, FVector(FMath::Cos(Down50), 0.0, -FMath::Sin(Down50)) * 300.0, 1.f);
	TestEqual(TEXT("50 deg down clamps to -25 deg"), T.ElevationDeg, -25.f, 0.01f);
	TestEqual(TEXT("clamped depth = -250 tan 25"), T.Location.Z - Head.Z, -250.0 * FMath::Tan(FMath::DegreesToRadians(25.0)), 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRThrowViewTestsFacingAndSize, "MemoryRoom.ThrowView.FacesHeadAndSize", MRThrowViewTests_Flags)
bool FMRThrowViewTestsFacingAndSize::RunTest(const FString& Parameters)
{
	const FVector Head(0.0, 0.0, 160.0);
	const FVector Hand(30.0, 0.0, 130.0);

	for (const FVector& Velocity : { FVector(200.0, 0.0, 0.0), FVector(150.0, 150.0, 80.0), FVector(100.0, -50.0, -300.0) })
	{
		const FMRThrowViewTarget T = MemoryRoomThrowView::ComputeViewTarget(Head, FVector::ForwardVector, Hand, Velocity, 1.25f);
		const FVector ToHead = (Head - T.Location).GetSafeNormal();
		TestTrue(TEXT("front normal points at the head"), T.FacingDirection.Equals(ToHead, 1e-4));
		TestTrue(TEXT("rotation X is the front"), T.Rotation.GetForwardVector().Equals(ToHead, 1e-4));
		TestTrue(TEXT("upright: rotation Z leans at most 25 deg from world up"),
			FVector::DotProduct(T.Rotation.GetUpVector(), FVector::UpVector) >= FMath::Cos(FMath::DegreesToRadians(25.0)) - 1e-4);
		TestTrue(TEXT("no roll: rotation Y is level"), FMath::Abs(T.Rotation.GetRightVector().Z) < 1e-4);
		TestEqual(TEXT("print 110 cm wide"), T.PrintWidthCm, 110.f, 0.001f);
		TestEqual(TEXT("aspect kept: 110 / 1.25 tall"), T.PrintHeightCm, 88.f, 0.001f);
	}

	// A sheet 24 local units wide (20 cm photo + 2 x 2 cm border at scale 1) scales to 110 cm.
	const float Scale = MemoryRoomThrowView::ScaleForSheetWidth(24.f);
	TestEqual(TEXT("24-unit sheet x scale = 110 cm"), 24.f * Scale, 110.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRThrowViewTestsFlight, "MemoryRoom.ThrowView.Flight", MRThrowViewTests_Flags)
bool FMRThrowViewTestsFlight::RunTest(const FString& Parameters)
{
	const FMRThrowViewConfig Config;
	TestEqual(TEXT("flight lasts 0.55 s"), Config.FlightSeconds, 0.55f, 0.0001f);

	const FVector Start(40.0, 0.0, 130.0);
	const FVector Target(250.0, 0.0, 160.0);
	const FVector Velocity(0.0, 200.0, 50.0);   // thrown partly sideways: the path must leave along it

	TestTrue(TEXT("starts at the release point"), MemoryRoomThrowView::EvaluateFlightLocation(Start, Target, Velocity, 0.f).Equals(Start, 0.01));
	TestTrue(TEXT("ends at the viewing spot"), MemoryRoomThrowView::EvaluateFlightLocation(Start, Target, Velocity, 1.f).Equals(Target, 0.01));

	const FVector Early = MemoryRoomThrowView::EvaluateFlightLocation(Start, Target, Velocity, 0.01f);
	TestTrue(TEXT("first step goes along the throw (no snap backwards)"),
		FVector::DotProduct((Early - Start).GetSafeNormal(), Velocity.GetSafeNormal()) > 0.5);

	// Eases out: the last 10% of time covers less ground than the first 10%.
	const FVector A = MemoryRoomThrowView::EvaluateFlightLocation(Start, Target, Velocity, 0.1f);
	const FVector B = MemoryRoomThrowView::EvaluateFlightLocation(Start, Target, Velocity, 0.9f);
	TestTrue(TEXT("eases out"), FVector::Dist(B, Target) < FVector::Dist(Start, A));
	TestEqual(TEXT("ease-out 0"), MemoryRoomThrowView::EaseOut(0.f), 0.f, 1e-5f);
	TestEqual(TEXT("ease-out 1"), MemoryRoomThrowView::EaseOut(1.f), 1.f, 1e-5f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
