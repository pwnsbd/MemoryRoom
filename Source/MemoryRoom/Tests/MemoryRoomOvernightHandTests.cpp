// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Interaction/MemoryRoomHandSignals.h"
#include "Interaction/MemoryRoomReleaseLogic.h"
#include "Math/RandomStream.h"

// Synthetic 72 Hz frames. Expected values come from interaction.md 3, 4, 7.4 and its table talk:
// pinch on < 1.6 cm, off > 3.0 cm tip-to-tip, 50 ms debounce both ways, scale = |wrist - index knuckle| / 9.5
// clamped 0.8..1.25, 0.30 s lost grace, 80 ms press rewind, release velocity over 100 ms skipping 20 ms,
// throw >= 1.0 m/s away from the head (image-viewing.md V3; no upward requirement), held >= 250 ms,
// place < 0.15 m/s and > 35 cm from the head, pull-back 20 cm (or 0.8 m/s over 10 cm),
// swipe >= 0.30 m/s and >= 7 cm within 300 ms, 0..6 cm above the page.

#define MRHandTests_Flags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	constexpr double MRHandTests_Dt = 1.0 / 72.0;

	// Right hand, palm down, fingers along +X, in front of a seated head at 160 cm. HandSize scales the hand.
	FMRHandFrame MRHandTests_Frame(double Time, float TipGapCm, float HandSize = 1.f, const FVector& Offset = FVector::ZeroVector)
	{
		FMRHandFrame F;
		F.TimeSeconds = Time;
		F.bTracked = true;
		F.bHighConfidence = true;
		F.Hand = EMemoryRoomHand::Right;
		F.Hmd = FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, 160.0));
		F.Wrist = FVector(30.0, 20.0, 120.0) + Offset;
		F.IndexProximal = F.Wrist + FVector(9.5, 0.0, 0.0) * HandSize;
		F.ThumbProximal = F.Wrist + FVector(4.0, -4.0, -1.0) * HandSize;
		F.LittleProximal = F.Wrist + FVector(8.5, 4.0, 0.0) * HandSize;
		F.Palm = F.Wrist + FVector(5.0, 1.0, -1.0) * HandSize;
		F.PalmNormal = FVector::DownVector;
		const FVector PinchCentre = F.Wrist + FVector(14.0, -4.0, -2.0) * HandSize;
		F.ThumbTip = PinchCentre - FVector(0.0, 0.0, TipGapCm * 0.5);
		F.IndexTip = PinchCentre + FVector(0.0, 0.0, TipGapCm * 0.5);
		F.MiddleTip = F.IndexTip + FVector(0.0, 2.0, 0.0);
		return F;
	}

	FMRHandFrame MRHandTests_Lost(double Time)
	{
		FMRHandFrame F;
		F.TimeSeconds = Time;
		F.bTracked = false;
		return F;
	}

	// Ticks a fixed gap for Seconds; counts edges.
	struct FMRHandTests_Runner
	{
		FMRPinchRecognizer Pinch;
		double Time = 0.0;
		int32 Began = 0;
		int32 Ended = 0;
		int32 EndedByLoss = 0;
		double LastBeganTime = -1.0;
		double LastEndedTime = -1.0;
		FMRPinchOutput Last;

		void Step(const FMRHandFrame& Frame)
		{
			Last = Pinch.Tick(Frame);
			if (Last.bBegan) { ++Began; LastBeganTime = Frame.TimeSeconds; }
			if (Last.bEnded) { ++Ended; LastEndedTime = Frame.TimeSeconds; }
			if (Last.bEndedByTrackingLoss) { ++EndedByLoss; }
			Time += MRHandTests_Dt;
		}

		void Hold(float GapCm, double Seconds, float HandSize = 1.f)
		{
			const int32 Frames = FMath::RoundToInt(Seconds / MRHandTests_Dt);
			for (int32 i = 0; i < Frames; ++i)
			{
				Step(MRHandTests_Frame(Time, GapCm, HandSize));
			}
		}

		void Lose(double Seconds)
		{
			const int32 Frames = FMath::RoundToInt(Seconds / MRHandTests_Dt);
			for (int32 i = 0; i < Frames; ++i)
			{
				Step(MRHandTests_Lost(Time));
			}
		}

		void ResetCounts() { Began = 0; Ended = 0; EndedByLoss = 0; }
	};

	double MRHandTests_AngleDeg(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A.GetSafeNormal(), B.GetSafeNormal()), -1.0, 1.0)));
	}

	// 0.3 s of constant velocity at 72 Hz ending at EndPoint, optionally with a release-frame spike.
	void MRHandTests_FillHistory(FMRMotionHistory& History, const FVector& VelocityCmS, const FVector& EndPoint, const FVector& LastFrameSpike = FVector::ZeroVector)
	{
		History.Reset();
		const int32 Frames = 22;
		for (int32 i = 0; i < Frames; ++i)
		{
			const double T = i * MRHandTests_Dt;
			const double FromEnd = (Frames - 1 - i) * MRHandTests_Dt;
			FVector P = EndPoint - VelocityCmS * FromEnd;
			if (i == Frames - 1)
			{
				P += LastFrameSpike;
			}
			History.Add(T, P);
		}
	}

	FVector MRHandTests_AtElevation(double SpeedCmS, double ElevationDeg)
	{
		const double Rad = FMath::DegreesToRadians(ElevationDeg);
		return FVector(FMath::Cos(Rad), 0.0, FMath::Sin(Rad)) * SpeedCmS;
	}
}

// ---------------------------------------------------------------------------------------------
// Pinch

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsCleanPinch, "MemoryRoom.Overnight.Hands.CleanCloseOpen", MRHandTests_Flags)
bool FMRHandTestsCleanPinch::RunTest(const FString& Parameters)
{
	FMRHandTests_Runner R;
	R.Hold(4.0f, 0.3);
	R.Hold(1.0f, 0.5);
	TestTrue(TEXT("pinched while closed"), R.Last.bPinched);
	R.Hold(4.0f, 0.5);
	TestEqual(TEXT("one Began"), R.Began, 1);
	TestEqual(TEXT("one Ended"), R.Ended, 1);
	TestFalse(TEXT("open at the end"), R.Last.bPinched);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsHysteresis, "MemoryRoom.Overnight.Hands.HysteresisNoChatter", MRHandTests_Flags)
bool FMRHandTestsHysteresis::RunTest(const FString& Parameters)
{
	FRandomStream Rng(1234);

	// Pinched, then noisy 1.8 +- 0.6 cm (never above 3.0): held, no chatter.
	FMRHandTests_Runner R;
	R.Hold(4.0f, 0.2);
	R.Hold(1.0f, 0.3);
	TestEqual(TEXT("began once"), R.Began, 1);
	R.ResetCounts();
	for (int32 i = 0; i < 144; ++i)
	{
		R.Step(MRHandTests_Frame(R.Time, 1.8f + Rng.FRandRange(-0.6f, 0.6f)));
		TestTrue(TEXT("stays pinched in the band"), R.Last.bPinched);
	}
	TestEqual(TEXT("no Began from noise"), R.Began, 0);
	TestEqual(TEXT("no Ended from noise"), R.Ended, 0);

	// 2.9 cm (inside the band) holds; 3.1 cm releases.
	R.Hold(2.9f, 0.3);
	TestEqual(TEXT("2.9 cm holds"), R.Ended, 0);
	R.Hold(3.1f, 0.2);
	TestEqual(TEXT("3.1 cm releases"), R.Ended, 1);

	// Open, then noisy 2.3 +- 0.6 cm (never below 1.6): no pinch starts.
	FMRHandTests_Runner O;
	O.Hold(4.0f, 0.2);
	for (int32 i = 0; i < 144; ++i)
	{
		O.Step(MRHandTests_Frame(O.Time, 2.3f + Rng.FRandRange(-0.6f, 0.6f)));
	}
	TestEqual(TEXT("open band: no Began"), O.Began, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsDebounce, "MemoryRoom.Overnight.Hands.Debounce", MRHandTests_Flags)
bool FMRHandTestsDebounce::RunTest(const FString& Parameters)
{
	FMRHandTests_Runner R;
	R.Hold(4.0f, 0.2);

	// Closed for 2 frames (28 ms < 50 ms): no press.
	R.Hold(1.0f, 2 * MRHandTests_Dt);
	R.Hold(4.0f, 0.1);
	TestEqual(TEXT("28 ms close: no Began"), R.Began, 0);

	// Held closed: Began on the first frame at >= 50 ms after the close.
	const double CloseStart = R.Time;
	R.Hold(1.0f, 0.3);
	TestEqual(TEXT("press after debounce"), R.Began, 1);
	TestTrue(TEXT("press not before 50 ms"), R.LastBeganTime - CloseStart >= 0.05 - 1e-6);
	TestTrue(TEXT("press within one frame of 50 ms"), R.LastBeganTime - CloseStart < 0.05 + MRHandTests_Dt);

	// Open for 2 frames: no release.
	R.Hold(4.0f, 2 * MRHandTests_Dt);
	R.Hold(1.0f, 0.1);
	TestEqual(TEXT("28 ms open: no Ended"), R.Ended, 0);

	const double OpenStart = R.Time;
	R.Hold(4.0f, 0.3);
	TestEqual(TEXT("release after debounce"), R.Ended, 1);
	TestTrue(TEXT("release not before 50 ms"), R.LastEndedTime - OpenStart >= 0.05 - 1e-6);
	TestTrue(TEXT("release within one frame of 50 ms"), R.LastEndedTime - OpenStart < 0.05 + MRHandTests_Dt);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsHandScale, "MemoryRoom.Overnight.Hands.HandSizeScaling", MRHandTests_Flags)
bool FMRHandTestsHandScale::RunTest(const FString& Parameters)
{
	// Small hand (scale 0.8): on < 1.28 cm, off > 2.4 cm.
	{
		FMRHandTests_Runner R;
		R.Hold(4.0f, 0.2, 0.8f);
		TestEqual(TEXT("scale reads 0.8"), R.Last.HandScale, 0.8f);
		R.Hold(1.4f, 0.3, 0.8f);
		TestEqual(TEXT("small hand: 1.4 cm is not a pinch"), R.Began, 0);
		R.Hold(1.0f, 0.3, 0.8f);
		TestEqual(TEXT("small hand: 1.0 cm pinches"), R.Began, 1);
		R.Hold(2.6f, 0.3, 0.8f);
		TestEqual(TEXT("small hand: 2.6 cm releases"), R.Ended, 1);
	}
	// Big hand (scale 1.25): on < 2.0 cm, off > 3.75 cm.
	{
		FMRHandTests_Runner R;
		R.Hold(5.0f, 0.2, 1.25f);
		TestEqual(TEXT("scale reads 1.25"), R.Last.HandScale, 1.25f);
		R.Hold(1.9f, 0.3, 1.25f);
		TestEqual(TEXT("big hand: 1.9 cm pinches"), R.Began, 1);
		R.Hold(3.4f, 0.3, 1.25f);
		TestEqual(TEXT("big hand: 3.4 cm holds"), R.Ended, 0);
		R.Hold(3.9f, 0.3, 1.25f);
		TestEqual(TEXT("big hand: 3.9 cm releases"), R.Ended, 1);
	}
	// Beyond the clamp: a 2x hand behaves like 1.25.
	{
		FMRHandTests_Runner R;
		R.Hold(5.0f, 0.2, 2.0f);
		TestEqual(TEXT("scale clamps at 1.25"), R.Last.HandScale, 1.25f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsFastHand, "MemoryRoom.Overnight.Hands.FastHandNoStart", MRHandTests_Flags)
bool FMRHandTestsFastHand::RunTest(const FString& Parameters)
{
	FMRPinchRecognizer Pinch;
	int32 Began = 0;
	double T = 0.0;
	// Closed fingers on a hand sweeping at 150 cm/s (> 120): no pinch starts.
	for (int32 i = 0; i < 36; ++i, T += MRHandTests_Dt)
	{
		Began += Pinch.Tick(MRHandTests_Frame(T, 1.0f, 1.f, FVector(0.0, 150.0 * T, 0.0))).bBegan ? 1 : 0;
	}
	TestEqual(TEXT("flailing hand: no Began"), Began, 0);
	// The hand stops, still closed: it starts.
	const FVector Stop(0.0, 150.0 * T, 0.0);
	for (int32 i = 0; i < 18; ++i, T += MRHandTests_Dt)
	{
		Began += Pinch.Tick(MRHandTests_Frame(T, 1.0f, 1.f, Stop)).bBegan ? 1 : 0;
	}
	TestEqual(TEXT("still hand: one Began"), Began, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsLostRelease, "MemoryRoom.Overnight.Hands.TrackingLossGraceThenRelease", MRHandTests_Flags)
bool FMRHandTestsLostRelease::RunTest(const FString& Parameters)
{
	// One-frame dropout mid-pinch does not end it.
	{
		FMRHandTests_Runner R;
		R.Hold(1.0f, 0.3);
		R.Lose(MRHandTests_Dt);
		TestTrue(TEXT("dropout frame: held lost"), R.Last.bHeldLost);
		TestTrue(TEXT("dropout frame: still pinched"), R.Last.bPinched);
		R.Hold(1.0f, 0.2);
		TestEqual(TEXT("1-frame dropout: no Ended"), R.Ended, 0);
		TestEqual(TEXT("1-frame dropout: no second Began"), R.Began, 1);
	}

	// 600 ms dropout: held through 0.30 s, then released in place exactly once.
	{
		FMRHandPipeline Pipe;
		FMemoryRoomHandIntent Intent;
		double T = 0.0;
		for (int32 i = 0; i < 22; ++i, T += MRHandTests_Dt)
		{
			Pipe.Tick(MRHandTests_Frame(T, 1.0f), Intent);
		}
		TestTrue(TEXT("pinched before loss"), Intent.bSelectDown);
		const FVector HeldOrigin = Intent.RayOrigin;

		const double LostAt = T;
		int32 Released = 0;
		double ReleasedAt = -1.0;
		bool bReleasedByLoss = false;
		for (int32 i = 0; i < 43; ++i, T += MRHandTests_Dt)
		{
			Pipe.Tick(MRHandTests_Lost(T), Intent);
			if (T - LostAt < 0.30 - 1e-6)
			{
				TestTrue(TEXT("grace: select still down"), Intent.bSelectDown);
				TestTrue(TEXT("grace: intent held"), Intent.bTracked && Intent.RayOrigin.Equals(HeldOrigin));
				TestTrue(TEXT("grace: flagged"), Pipe.IsInLostGrace());
			}
			if (Intent.bSelectReleased)
			{
				++Released;
				ReleasedAt = T;
				bReleasedByLoss = Pipe.ReleasedByTrackingLoss();
			}
		}
		TestEqual(TEXT("released once"), Released, 1);
		TestTrue(TEXT("released at 0.30 s"), ReleasedAt - LostAt >= 0.30 - 1e-6 && ReleasedAt - LostAt < 0.30 + MRHandTests_Dt);
		TestTrue(TEXT("release marked as tracking loss"), bReleasedByLoss);
		TestFalse(TEXT("select up afterwards"), Intent.bSelectDown);

		FMRReleaseClassifier Classifier;
		FMRReleaseInput In;
		In.History = &Pipe.Motion;
		In.bTrackingLost = bReleasedByLoss;
		In.HeldSeconds = 1.f;
		const FMRReleaseResult Result = Classifier.Classify(In);
		TestTrue(TEXT("tracking loss releases in place"), Result.Kind == EMemoryRoomReleaseKind::PlaceInSpace);
		TestTrue(TEXT("result carries tracking loss"), Result.bTrackingLost);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsLostResume, "MemoryRoom.Overnight.Hands.GraceResumeWhenStillPinched", MRHandTests_Flags)
bool FMRHandTestsLostResume::RunTest(const FString& Parameters)
{
	// 300 ms is the grace; back pinched at ~200 ms: resume, no edges.
	{
		FMRHandTests_Runner R;
		R.Hold(1.0f, 0.3);
		R.Lose(0.2);
		R.Hold(1.0f, 0.3);
		TestEqual(TEXT("resume: one Began total"), R.Began, 1);
		TestEqual(TEXT("resume: no Ended"), R.Ended, 0);
		TestTrue(TEXT("resume: pinched"), R.Last.bPinched);
		TestTrue(TEXT("resume: state Pinched"), R.Last.State == EMRPinchState::Pinched);
	}
	// Back open inside the grace: release in place at once.
	{
		FMRHandTests_Runner R;
		R.Hold(1.0f, 0.3);
		R.Lose(0.2);
		R.Hold(4.0f, MRHandTests_Dt);
		TestEqual(TEXT("back open: Ended"), R.Ended, 1);
		TestEqual(TEXT("back open: by tracking loss"), R.EndedByLoss, 1);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
// Aim ray

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsAimRewind, "MemoryRoom.Overnight.Hands.AimRewindCancelsPinchTilt", MRHandTests_Flags)
bool FMRHandTestsAimRewind::RunTest(const FString& Parameters)
{
	FMRHandPipeline Pipe;
	FMemoryRoomHandIntent Intent;
	double T = 0.0;

	// Arm still, hand open, for 1 s.
	for (int32 i = 0; i < 72; ++i, T += MRHandTests_Dt)
	{
		Pipe.Tick(MRHandTests_Frame(T, 4.0f), Intent);
	}
	const FVector SteadyDir = Intent.RayDirection;

	// Close the pinch; the hand dips 50 cm/s while it closes (the tilt the rewind undoes).
	const double CloseAt = T;
	bool bPressed = false;
	FVector PressedDir = FVector::ZeroVector;
	FVector LiveDir = FVector::ZeroVector;
	for (int32 i = 0; i < 20 && !bPressed; ++i, T += MRHandTests_Dt)
	{
		const FVector Dip(0.0, 0.0, -50.0 * (T - CloseAt));
		Pipe.Tick(MRHandTests_Frame(T, 1.0f, 1.f, Dip), Intent);
		if (Intent.bSelectPressed)
		{
			bPressed = true;
			PressedDir = Intent.RayDirection;
			LiveDir = Pipe.Aim.GetLiveRay().Direction;
		}
	}
	TestTrue(TEXT("pressed"), bPressed);
	TestTrue(TEXT("live ray tilted by the pinch (> 0.3 deg)"), MRHandTests_AngleDeg(LiveDir, SteadyDir) > 0.3);
	TestTrue(TEXT("pressed ray = ray from 80 ms earlier (< 0.1 deg)"), MRHandTests_AngleDeg(PressedDir, SteadyDir) < 0.1);

	// The next frame carries the live ray again.
	Pipe.Tick(MRHandTests_Frame(T, 1.0f, 1.f, FVector(0.0, 0.0, -50.0 * (T - CloseAt))), Intent);
	TestFalse(TEXT("press is one frame"), Intent.bSelectPressed);
	TestTrue(TEXT("after the press the live ray is used"), MRHandTests_AngleDeg(Intent.RayDirection, Pipe.Aim.GetLiveRay().Direction) < 1e-3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsAimRewindExact, "MemoryRoom.Overnight.Hands.AimRewindMatchesHistory", MRHandTests_Flags)
bool FMRHandTestsAimRewindExact::RunTest(const FString& Parameters)
{
	// A slow sweep (20 deg/s around the shoulder): the rewound ray equals the live ray recorded 80 ms earlier.
	FMRAimRay Aim;
	TArray<FVector> LiveDirs;
	double T = 0.0;
	for (int32 i = 0; i < 72; ++i, T += MRHandTests_Dt)
	{
		const FVector Sweep(0.0, 18.0 * T, 0.0);
		LiveDirs.Add(Aim.Tick(MRHandTests_Frame(T, 4.0f, 1.f, Sweep)).Direction);
	}
	// 80 ms at 72 Hz is 5.76 frames: between frames n-6 and n-5.
	const int32 Newest = LiveDirs.Num() - 1;
	const double Alpha = 1.0 - (0.08 / MRHandTests_Dt - 5.0);
	const FVector Expected = FMath::Lerp(LiveDirs[Newest - 6], LiveDirs[Newest - 5], Alpha).GetSafeNormal();
	const FMRRay Rewound = Aim.GetRewoundRay(0.08);
	TestTrue(TEXT("rewound valid"), Rewound.bValid);
	TestTrue(TEXT("rewound = recorded 80 ms ago (< 0.1 deg)"), MRHandTests_AngleDeg(Rewound.Direction, Expected) < 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsAimJitter, "MemoryRoom.Overnight.Hands.AimFilterJitter", MRHandTests_Flags)
bool FMRHandTestsAimJitter::RunTest(const FString& Parameters)
{
	FRandomStream Rng(77);
	FMRAimRay Aim;
	const FMRHandFrame Clean = MRHandTests_Frame(0.0, 4.0f);
	const FVector Knuckles = (Clean.ThumbProximal + Clean.IndexProximal) * 0.5;
	const FVector TrueDir = (Knuckles - FMRAimRay::EstimateShoulder(Clean.Hmd, Clean.Hand, Aim.Config)).GetSafeNormal();

	double MaxDeg = 0.0;
	double T = 0.0;
	for (int32 i = 0; i < 144; ++i, T += MRHandTests_Dt)
	{
		FMRHandFrame F = MRHandTests_Frame(T, 4.0f);
		F.ThumbProximal += FVector(Rng.FRandRange(-0.3f, 0.3f), Rng.FRandRange(-0.3f, 0.3f), Rng.FRandRange(-0.3f, 0.3f));
		F.IndexProximal += FVector(Rng.FRandRange(-0.3f, 0.3f), Rng.FRandRange(-0.3f, 0.3f), Rng.FRandRange(-0.3f, 0.3f));
		const FMRRay Ray = Aim.Tick(F);
		if (T > 0.5)
		{
			MaxDeg = FMath::Max(MaxDeg, MRHandTests_AngleDeg(Ray.Direction, TrueDir));
		}
	}
	TestTrue(FString::Printf(TEXT("+-3 mm noise stays under 0.2 deg (got %.3f)"), MaxDeg), MaxDeg < 0.2);

	// Shoulder estimate: 15 down, 8 back, 17 to the right for the right hand (HMD yaw 0).
	const FVector Shoulder = FMRAimRay::EstimateShoulder(Clean.Hmd, EMemoryRoomHand::Right, Aim.Config);
	TestTrue(TEXT("right shoulder"), Shoulder.Equals(FVector(-8.0, 17.0, 145.0), 1e-3));
	const FVector LeftShoulder = FMRAimRay::EstimateShoulder(Clean.Hmd, EMemoryRoomHand::Left, Aim.Config);
	TestTrue(TEXT("left shoulder"), LeftShoulder.Equals(FVector(-8.0, -17.0, 145.0), 1e-3));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Release

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsMotionHistory, "MemoryRoom.Overnight.Hands.MotionHistoryVelocity", MRHandTests_Flags)
bool FMRHandTestsMotionHistory::RunTest(const FString& Parameters)
{
	FMRMotionHistory History;
	for (int32 i = 0; i < 200; ++i)
	{
		History.Add(i * MRHandTests_Dt, FVector(50.0, -20.0, 10.0) * (i * MRHandTests_Dt));
	}
	TestEqual(TEXT("ring keeps capacity"), History.Num(), FMRMotionHistory::Capacity);
	TestTrue(TEXT("constant velocity recovered"), History.EstimateVelocity(0.10, 0.02).Equals(FVector(50.0, -20.0, 10.0), 1e-3));

	FMRMotionHistory Single;
	Single.Add(0.0, FVector::ZeroVector);
	FVector V;
	TestFalse(TEXT("one sample: no estimate"), Single.EstimateVelocity(V));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsReleaseKinds, "MemoryRoom.Overnight.Hands.ThrowLetGoPlace", MRHandTests_Flags)
bool FMRHandTestsReleaseKinds::RunTest(const FString& Parameters)
{
	FMRReleaseClassifier Classifier;
	Classifier.Config.bThrowEnabled = true;
	Classifier.Config.bPlaceInSpaceEnabled = true;

	const FVector Head(0.0, 0.0, 160.0);
	const FVector HandAt(40.0, 0.0, 120.0);   // 56.6 cm from the head
	FMRMotionHistory History;
	FMRReleaseInput In;
	In.History = &History;
	In.HeadLocation = Head;
	In.ReleaseLocation = HandAt;
	In.HeldSeconds = 1.f;

	MRHandTests_FillHistory(History, MRHandTests_AtElevation(130.0, 40.0), HandAt);
	FMRReleaseResult R = Classifier.Classify(In);
	TestTrue(TEXT("1.3 m/s at 40 deg: throw"), R.Kind == EMemoryRoomReleaseKind::ThrowEnlarge);
	TestTrue(TEXT("throw direction along the flick"), MRHandTests_AngleDeg(R.ThrowDirection, MRHandTests_AtElevation(1.0, 40.0)) < 0.5);

	MRHandTests_FillHistory(History, FVector(90.0, 0.0, 0.0), HandAt);
	TestTrue(TEXT("0.9 m/s horizontal: let go"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);

	MRHandTests_FillHistory(History, MRHandTests_AtElevation(70.0, 50.0), HandAt);
	TestTrue(TEXT("0.7 m/s at 50 deg: below 1 m/s, let go (V3 dropped the seated toss)"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);

	MRHandTests_FillHistory(History, MRHandTests_AtElevation(50.0, 60.0), HandAt);
	TestTrue(TEXT("0.5 m/s up: too slow to throw"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);

	MRHandTests_FillHistory(History, MRHandTests_AtElevation(130.0, 40.0), HandAt);
	In.HeldSeconds = 0.2f;
	TestTrue(TEXT("held 0.2 s: no throw"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);
	In.HeldSeconds = 1.f;

	MRHandTests_FillHistory(History, FVector::ZeroVector, HandAt);
	TestTrue(TEXT("still, 57 cm from the head: place"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::PlaceInSpace);

	const FVector Near(20.0, 0.0, 150.0);   // 22 cm from the head
	MRHandTests_FillHistory(History, FVector::ZeroVector, Near);
	In.ReleaseLocation = Near;
	TestTrue(TEXT("still, 22 cm from the head: let go"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);
	In.ReleaseLocation = HandAt;

	// A 5 cm jump on the release frame (pinch-open jitter) is skipped by the 20 ms window.
	MRHandTests_FillHistory(History, FVector::ZeroVector, HandAt, FVector(0.0, 0.0, 5.0));
	R = Classifier.Classify(In);
	TestTrue(TEXT("release spike ignored: still place"), R.Kind == EMemoryRoomReleaseKind::PlaceInSpace);
	TestTrue(TEXT("release spike ignored: speed ~0"), R.SpeedCmS < 1.f);

	// Over the album page: the hand must be >= 10 cm above it.
	MRHandTests_FillHistory(History, MRHandTests_AtElevation(130.0, 40.0), HandAt);
	In.PagePlane = FPlane(FVector(0.0, 0.0, 115.0), FVector::UpVector);
	TestTrue(TEXT("5 cm above the page: no throw"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);
	In.PagePlane = FPlane(FVector(0.0, 0.0, 105.0), FVector::UpVector);
	TestTrue(TEXT("15 cm above the page: throw"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::ThrowEnlarge);
	In.PagePlane.Reset();

	// Kill switches off (defaults): the same flick and the still release both go home.
	const FMRReleaseClassifier Defaults;
	TestTrue(TEXT("throw switch off: let go"), Defaults.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);
	MRHandTests_FillHistory(History, FVector::ZeroVector, HandAt);
	TestTrue(TEXT("place switch off: let go"), Defaults.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);
	In.bTrackingLost = true;
	TestTrue(TEXT("tracking loss places even with switches off"), Defaults.Classify(In).Kind == EMemoryRoomReleaseKind::PlaceInSpace);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsPullBack, "MemoryRoom.Overnight.Hands.PullBackDistance", MRHandTests_Flags)
bool FMRHandTestsPullBack::RunTest(const FString& Parameters)
{
	const FVector Head(0.0, 0.0, 160.0);
	const FVector Grab(100.0, 0.0, 140.0);
	const FVector Toward = (Head - Grab).GetSafeNormal();
	const FVector Side = FVector::CrossProduct(Toward, FVector::UpVector).GetSafeNormal();

	// Moves Distance along Dir at SpeedCmS, then holds; returns the trigger count.
	auto Run = [&](const FVector& Dir, double Distance, double SpeedCmS, float& OutMaxProgress)
	{
		FMRPullBackDetector Detector;
		Detector.Begin(Grab, Head, 0.0);
		int32 Triggers = 0;
		OutMaxProgress = 0.f;
		const int32 MoveFrames = FMath::CeilToInt((Distance / SpeedCmS) / MRHandTests_Dt);
		for (int32 i = 1; i <= MoveFrames + 20; ++i)
		{
			const double T = i * MRHandTests_Dt;
			const double D = FMath::Min(Distance, SpeedCmS * T);
			const FMRPullBackOutput Out = Detector.Tick(Grab + Dir * D, T);
			Triggers += Out.bTriggered ? 1 : 0;
			OutMaxProgress = FMath::Max(OutMaxProgress, Out.Progress01);
		}
		return Triggers;
	};

	float Progress = 0.f;
	TestEqual(TEXT("22 cm toward the head (slow): triggers once"), Run(Toward, 22.0, 40.0, Progress), 1);
	TestEqual(TEXT("progress reaches 1"), Progress, 1.f);
	TestEqual(TEXT("15 cm toward the head (slow): no trigger"), Run(Toward, 15.0, 40.0, Progress), 0);
	TestTrue(TEXT("15 cm reads 0.75 progress"), FMath::IsNearlyEqual(Progress, 0.75f, 0.01f));
	TestEqual(TEXT("30 cm sideways: no trigger"), Run(Side, 30.0, 40.0, Progress), 0);
	TestEqual(TEXT("12 cm at 1.2 m/s: fast pull triggers"), Run(Toward, 12.0, 120.0, Progress), 1);
	TestEqual(TEXT("8 cm at 1.2 m/s: under 10 cm, no trigger"), Run(Toward, 8.0, 120.0, Progress), 0);
	return true;
}

// ---------------------------------------------------------------------------------------------
// Page swipe

namespace
{
	struct FMRHandTests_Swiper
	{
		FMRPageSwipeDetector Detector;
		FMRPageFrame Page;
		double Time = 0.0;
		int32 Next = 0;
		int32 Prev = 0;

		FMRHandTests_Swiper()
		{
			// Album stand 50 cm forward, 35 cm below the eyes, tilted 20 deg toward the reader about its
			// width axis (X): FRotator(Pitch 0, Yaw 0, Roll 20).
			Page.Transform = FTransform(FRotator(0.0, 0.0, 20.0), FVector(50.0, 0.0, 125.0));
		}

		// Moves the index tip along the page width (local X) from FromX to ToX over Seconds at HeightCm above the paper.
		void Stroke(double FromX, double ToX, double Seconds, double HeightCm = 3.0, bool bPinching = false)
		{
			const int32 Frames = FMath::Max(1, FMath::RoundToInt(Seconds / MRHandTests_Dt));
			for (int32 i = 0; i <= Frames; ++i)
			{
				const double X = FMath::Lerp(FromX, ToX, static_cast<double>(i) / Frames);
				Tick(FVector(X, 0.0, HeightCm), bPinching);
			}
		}

		void Wait(double X, double Seconds, double HeightCm = 3.0)
		{
			const int32 Frames = FMath::RoundToInt(Seconds / MRHandTests_Dt);
			for (int32 i = 0; i < Frames; ++i)
			{
				Tick(FVector(X, 0.0, HeightCm), false);
			}
		}

		void Tick(const FVector& Local, bool bPinching)
		{
			const FVector Tips[1] = { Page.Transform.TransformPosition(Local) };
			const EMRPageSwipe S = Detector.Tick(TConstArrayView<FVector>(Tips, 1), Page, bPinching, Time);
			Next += (S == EMRPageSwipe::Next) ? 1 : 0;
			Prev += (S == EMRPageSwipe::Prev) ? 1 : 0;
			Time += MRHandTests_Dt;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsSwipe, "MemoryRoom.Overnight.Hands.PageSwipeWindow", MRHandTests_Flags)
bool FMRHandTestsSwipe::RunTest(const FString& Parameters)
{
	// 10 cm right to left in 200 ms (0.5 m/s): one Next.
	{
		FMRHandTests_Swiper S;
		S.Wait(5.0, 0.2);
		S.Stroke(5.0, -5.0, 0.2);
		S.Wait(-5.0, 0.2);
		TestEqual(TEXT("10 cm in 200 ms: one Next"), S.Next, 1);
		TestEqual(TEXT("10 cm in 200 ms: no Prev"), S.Prev, 0);

		// The return stroke right after the flip (inside flip + cooldown) does nothing.
		S.Stroke(-5.0, 5.0, 0.2);
		TestEqual(TEXT("return stroke swallowed"), S.Prev, 0);

		// Later, a deliberate left-to-right stroke flips back.
		S.Wait(5.0, 0.6);
		S.Stroke(5.0, -5.0, 0.2);
		S.Wait(-5.0, 0.6);
		S.Stroke(-5.0, 5.0, 0.2);
		TestEqual(TEXT("later strokes: second Next"), S.Next, 2);
		TestEqual(TEXT("later strokes: one Prev"), S.Prev, 1);
	}
	// Fast but short: 5 cm at 0.5 m/s (under 7 cm).
	{
		FMRHandTests_Swiper S;
		S.Wait(2.5, 0.2);
		S.Stroke(2.5, -2.5, 0.1);
		S.Wait(-2.5, 0.4);
		TestEqual(TEXT("5 cm: no flip"), S.Next + S.Prev, 0);
	}
	// Long but slow: 7 cm over 300 ms = 0.23 m/s (under 0.30).
	{
		FMRHandTests_Swiper S;
		S.Wait(3.5, 0.2);
		S.Stroke(3.5, -3.5, 0.3);
		TestEqual(TEXT("0.23 m/s: no flip"), S.Next + S.Prev, 0);
	}
	// Pinching on the page means pick, not flip.
	{
		FMRHandTests_Swiper S;
		S.Stroke(5.0, -5.0, 0.2, 3.0, true);
		TestEqual(TEXT("pinching: no flip"), S.Next + S.Prev, 0);
	}
	// Above the 6 cm zone.
	{
		FMRHandTests_Swiper S;
		S.Stroke(5.0, -5.0, 0.2, 8.0);
		TestEqual(TEXT("8 cm above the page: no flip"), S.Next + S.Prev, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsSlowDrift, "MemoryRoom.Overnight.Hands.NoTriggerFromSlowDrift", MRHandTests_Flags)
bool FMRHandTestsSlowDrift::RunTest(const FString& Parameters)
{
	// Swipe: 20 cm over 2 s (0.1 m/s).
	FMRHandTests_Swiper S;
	S.Stroke(10.0, -10.0, 2.0);
	TestEqual(TEXT("slow drift across the page: no flip"), S.Next + S.Prev, 0);

	// Pull-back: 30 cm toward the head over 3 s still counts by distance, but 18 cm over 3 s does not.
	FMRPullBackDetector Pull;
	const FVector Head(0.0, 0.0, 160.0);
	const FVector Grab(100.0, 0.0, 140.0);
	const FVector Toward = (Head - Grab).GetSafeNormal();
	Pull.Begin(Grab, Head, 0.0);
	int32 Triggers = 0;
	for (int32 i = 1; i <= 216; ++i)
	{
		Triggers += Pull.Tick(Grab + Toward * (18.0 * i / 216.0), i * MRHandTests_Dt).bTriggered ? 1 : 0;
	}
	TestEqual(TEXT("18 cm drift toward the head: no pull-back"), Triggers, 0);

	// Release: a hand drifting at 0.1 m/s upward is no throw.
	FMRReleaseClassifier Classifier;
	Classifier.Config.bThrowEnabled = true;
	FMRMotionHistory History;
	MRHandTests_FillHistory(History, FVector(0.0, 0.0, 10.0), FVector(40.0, 0.0, 120.0));
	FMRReleaseInput In;
	In.History = &History;
	In.HeadLocation = Head;
	In.ReleaseLocation = FVector(40.0, 0.0, 120.0);
	In.HeldSeconds = 1.f;
	TestTrue(TEXT("slow upward drift: let go"), Classifier.Classify(In).Kind == EMemoryRoomReleaseKind::LetGo);

	// Pinch: fingers drifting closed slowly to 1.7 cm never start a pinch.
	FMRHandTests_Runner R;
	for (int32 i = 0; i <= 144; ++i)
	{
		R.Step(MRHandTests_Frame(R.Time, FMath::Lerp(4.0f, 1.7f, i / 144.f)));
	}
	TestEqual(TEXT("drift to 1.7 cm: no pinch"), R.Began, 0);
	return true;
}

// ---------------------------------------------------------------------------------------------
// Palm-up summon and frame plumbing

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsPalmSummon, "MemoryRoom.Overnight.Hands.PalmUpSummon", MRHandTests_Flags)
bool FMRHandTestsPalmSummon::RunTest(const FString& Parameters)
{
	auto Run = [](const FVector& PalmNormal, bool bTarget, bool bEnabled)
	{
		FMRPinchRecognizer Pinch;
		Pinch.Config.bPalmSummonEnabled = bEnabled;
		int32 Fired = 0;
		double T = 0.0;
		for (int32 i = 0; i < 14; ++i, T += MRHandTests_Dt)
		{
			FMRHandFrame F = MRHandTests_Frame(T, 4.0f);
			F.PalmNormal = PalmNormal;
			F.bRayHasTarget = bTarget;
			Pinch.Tick(F);
		}
		for (int32 i = 0; i < 144; ++i, T += MRHandTests_Dt)
		{
			FMRHandFrame F = MRHandTests_Frame(T, 1.0f);
			F.PalmNormal = PalmNormal;
			F.bRayHasTarget = bTarget;
			Fired += Pinch.Tick(F).bPalmUpPinchFired ? 1 : 0;
		}
		return Fired;
	};

	TestEqual(TEXT("palm up, 2 s hold: fires once"), Run(FVector::UpVector, false, true), 1);
	TestEqual(TEXT("palm down: never"), Run(FVector::DownVector, false, true), 0);
	TestEqual(TEXT("target under the ray: never"), Run(FVector::UpVector, true, true), 0);
	TestEqual(TEXT("switch off: never"), Run(FVector::UpVector, false, false), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRHandTestsKeypoints, "MemoryRoom.Overnight.Hands.FrameFromKeypoints", MRHandTests_Flags)
bool FMRHandTestsKeypoints::RunTest(const FString& Parameters)
{
	TArray<FVector> Locations;
	Locations.SetNum(26);
	for (int32 i = 0; i < 26; ++i)
	{
		Locations[i] = FVector(static_cast<double>(i), 0.0, 0.0);
	}
	// Right hand, palm down, fingers +X: index knuckle on the thumb side (-Y), little knuckle +Y.
	Locations[1] = FVector(0.0, 0.0, 100.0);
	Locations[7] = FVector(9.5, -2.0, 100.0);
	Locations[22] = FVector(8.5, 4.0, 100.0);

	FMRHandFrame F;
	F.Hand = EMemoryRoomHand::Right;
	F.bTracked = true;
	TestTrue(TEXT("26 keypoints accepted"), F.SetFromKeypoints(Locations, TConstArrayView<float>()));
	TestTrue(TEXT("thumb tip = 5"), F.ThumbTip.Equals(FVector(5.0, 0.0, 0.0)));
	TestTrue(TEXT("index tip = 10"), F.IndexTip.Equals(FVector(10.0, 0.0, 0.0)));
	TestTrue(TEXT("middle tip = 15"), F.MiddleTip.Equals(FVector(15.0, 0.0, 0.0)));
	TestTrue(TEXT("palm-down right hand: normal points down"), F.PalmNormal.Z < -0.99);

	FMRHandFrame L;
	L.Hand = EMemoryRoomHand::Left;
	L.bTracked = true;
	Locations[7] = FVector(9.5, 2.0, 100.0);
	Locations[22] = FVector(8.5, -4.0, 100.0);
	L.SetFromKeypoints(Locations, TConstArrayView<float>());
	TestTrue(TEXT("palm-down left hand: normal points down"), L.PalmNormal.Z < -0.99);

	Locations.SetNum(25);
	FMRHandFrame Bad;
	Bad.bTracked = true;
	TestFalse(TEXT("25 keypoints rejected"), Bad.SetFromKeypoints(Locations, TConstArrayView<float>()));
	TestFalse(TEXT("rejected frame is untracked"), Bad.bTracked);
	return true;
}

#undef MRHandTests_Flags

#endif // WITH_DEV_AUTOMATION_TESTS
