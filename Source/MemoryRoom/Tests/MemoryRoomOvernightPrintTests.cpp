// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Prints/MemoryRoomPrintMotion.h"

namespace
{
	// Frame times: mode 0 is a steady 72 Hz headset; mode 1 drops every fifth frame to a 1/36 s hitch.
	constexpr int32 MRPrintTest_ModeCount = 2;
	constexpr float MRPrintTest_Frame = 1.0f / 72.0f;

	float MRPrintTest_Dt(int32 Mode, int32 Frame)
	{
		return (Mode == 1 && Frame % 5 == 3) ? 1.0f / 36.0f : MRPrintTest_Frame;
	}

	const TCHAR* MRPrintTest_ModeName(int32 Mode)
	{
		return Mode == 0 ? TEXT("72Hz") : TEXT("hitch");
	}

	float MRPrintTest_AngleDegrees(const FQuat& A, const FQuat& B)
	{
		return FMath::RadiansToDegrees(A.GetNormalized().AngularDistance(B.GetNormalized()));
	}
}

// interaction.md 2.7: placed or arriving prints overshoot to 3 % past the target and back over 220 ms,
// with a 1.0 cm drop and recovery; one contact tick at the midpoint.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRPrintSettleOvershoot3pctTest, "MemoryRoom.Overnight.Print.SettleOvershoot3pct",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMRPrintSettleOvershoot3pctTest::RunTest(const FString& Parameters)
{
	const FMRPrintSettleConfig Config;
	TestEqual(TEXT("default settle is 220 ms"), Config.Seconds, 0.22f, 1e-6f);
	TestEqual(TEXT("default overshoot is 3 %"), Config.OvershootFraction, 0.03f, 1e-6f);

	// The curve itself: peak exactly 1.03, never above it, ends exactly on 1.
	float CurveMax = 0.0f;
	for (int32 Sample = 0; Sample <= 2000; ++Sample)
	{
		CurveMax = FMath::Max(CurveMax, FMRPrintSettle::EvaluateProgress(Sample / 2000.0f, Config));
	}
	TestEqual(TEXT("curve peaks at 1.03"), CurveMax, 1.03f, 1e-4f);
	TestEqual(TEXT("curve at the peak fraction"), FMRPrintSettle::EvaluateProgress(Config.PeakFraction, Config), 1.03f, 1e-5f);
	TestEqual(TEXT("curve starts at 0"), FMRPrintSettle::EvaluateProgress(0.0f, Config), 0.0f);
	TestEqual(TEXT("curve ends exactly at 1"), FMRPrintSettle::EvaluateProgress(1.0f, Config), 1.0f);

	// Stepped: a 100 cm move must peak at 103 cm and end exactly on the target.
	const FTransform From(FQuat::Identity, FVector::ZeroVector);
	const FTransform To(FQuat::Identity, FVector(100.0f, 0.0f, 0.0f));
	for (int32 Mode = 0; Mode < MRPrintTest_ModeCount; ++Mode)
	{
		FMRPrintSettle Settle;
		Settle.Start(From, To);
		float MaxX = -1.0f;
		float MinZ = 0.0f;
		float Time = 0.0f;
		float FinishTime = -1.0f;
		int32 Contacts = 0;
		float ContactTime = -1.0f;
		FTransform Last = From;
		for (int32 Frame = 0; Frame < 200 && Settle.IsActive(); ++Frame)
		{
			const float Dt = MRPrintTest_Dt(Mode, Frame);
			Time += Dt;
			const FMRPrintMotionStep Step = Settle.Step(Dt);
			Last = Step.Transform;
			MaxX = FMath::Max(MaxX, Step.Transform.GetLocation().X);
			MinZ = FMath::Min(MinZ, Step.Transform.GetLocation().Z);
			if (Step.bContactNow)
			{
				++Contacts;
				ContactTime = Time;
			}
			if (Step.bFinished)
			{
				FinishTime = Time;
			}
		}

		const FString M = MRPrintTest_ModeName(Mode);
		TestTrue(*(M + TEXT(": peak reaches 3 % past (>= 102.8 cm)")), MaxX >= 102.8f);
		TestTrue(*(M + TEXT(": peak never past 103 cm")), MaxX <= 103.0f + 1e-3f);
		TestTrue(*(M + TEXT(": ends exactly on the target")), Last.GetLocation().Equals(To.GetLocation(), 0.0f));
		TestTrue(*(M + TEXT(": finishes at 220 ms")), FinishTime >= 0.22f - 1e-5f && FinishTime < 0.22f + 1.0f / 36.0f + 1e-5f);
		TestEqual(*(M + TEXT(": one contact tick")), Contacts, 1);
		TestTrue(*(M + TEXT(": contact at the midpoint")), ContactTime >= 0.11f - 1e-5f && ContactTime < 0.11f + 1.0f / 36.0f + 1e-5f);
		TestTrue(*(M + TEXT(": drops about 1 cm")), MinZ <= -0.95f && MinZ >= -1.0f - 1e-3f);
	}

	// From == To (placed in space where it is): no overshoot, only the drop and wobble, ends there.
	{
		FMRPrintSettle Settle;
		Settle.Start(To, To);
		FTransform Last;
		for (int32 Frame = 0; Frame < 100 && Settle.IsActive(); ++Frame)
		{
			Last = Settle.Step(MRPrintTest_Frame).Transform;
			TestTrue(TEXT("in place: no sideways overshoot"), FMath::Abs(Last.GetLocation().X - 100.0f) < 1e-3f);
		}
		TestTrue(TEXT("in place: ends exactly there"), Last.Equals(To, 0.0f));
	}
	return true;
}

// artist.md: a hanging print pivots on its top edge, never above 8 degrees; a returned print lands with
// a 6 degree swing that settles over about 2 s; the wind travels along the line at 1.5 m/s.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRPrintSwayMax8degTest, "MemoryRoom.Overnight.Print.SwayMax8deg",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMRPrintSwayMax8degTest::RunTest(const FString& Parameters)
{
	// Worst case: full wind with gusts, repeated return swings and neighbour tugs on top.
	for (int32 Mode = 0; Mode < MRPrintTest_ModeCount; ++Mode)
	{
		for (int32 Seed = 0; Seed < 6; ++Seed)
		{
			FMRPrintHangSway Sway;
			Sway.Init(Seed * 7919 + 3, 11);
			Sway.SetWindScale(1.0f);
			double Time = 0.0;
			float Max = 0.0f;
			float NextKick = 0.5f;
			int32 Kick = 0;
			for (int32 Frame = 0; Time < 60.0; ++Frame)
			{
				const float Dt = MRPrintTest_Dt(Mode, Frame);
				Time += Dt;
				if (Time >= NextKick)
				{
					Sway.AddSwing(Kick % 3 == 2 ? -Sway.Config.NeighbourTakenSwingDegrees : Sway.Config.ReturnSwingDegrees);
					NextKick += 1.3f;
					++Kick;
				}
				const FMRPrintHangPose Pose = Sway.Step(Dt, Time, 40.0f * Seed);
				Max = FMath::Max(Max, Pose.GetMagnitudeDegrees());
				if (Pose.GetMagnitudeDegrees() > 8.0f + 1e-4f)
				{
					AddError(FString::Printf(TEXT("%s seed %d: %.3f deg at %.2f s"), MRPrintTest_ModeName(Mode), Seed, Pose.GetMagnitudeDegrees(), Time));
					break;
				}
			}
			TestTrue(*FString::Printf(TEXT("%s seed %d actually swings (max %.2f)"), MRPrintTest_ModeName(Mode), Seed, Max), Max >= 6.0f);
		}
	}

	// A 6 degree return swing from rest, no wind: swings out to about 6, then settles by 2 s.
	for (int32 Mode = 0; Mode < MRPrintTest_ModeCount; ++Mode)
	{
		FMRPrintHangSway Sway;
		Sway.Init(42);
		Sway.SetWindScale(0.0f);
		Sway.AddSwing(6.0f);
		double Time = 0.0;
		float Peak = 0.0f;
		float LateMax = 0.0f;
		for (int32 Frame = 0; Time < 4.0; ++Frame)
		{
			const float Dt = MRPrintTest_Dt(Mode, Frame);
			Time += Dt;
			const float Angle = FMath::Abs(Sway.Step(Dt, Time, 0.0f).PitchDegrees);
			Peak = FMath::Max(Peak, Angle);
			if (Time >= 2.0)
			{
				LateMax = FMath::Max(LateMax, Angle);
			}
		}
		const FString M = MRPrintTest_ModeName(Mode);
		TestTrue(*FString::Printf(TEXT("%s: return swing peaks near 6 deg (%.2f)"), *M, Peak), Peak >= 5.5f && Peak <= 6.5f);
		// Settled = within 5 % of the 6 degree swing.
		TestTrue(*FString::Printf(TEXT("%s: settled after 2 s (%.3f)"), *M, LateMax), LateMax <= 0.3f);
	}

	// Wind travels at 1.5 m/s: a print 150 cm further along does now what the first did 1 s ago.
	{
		FMRPrintHangSway A;
		FMRPrintHangSway B;
		A.Init(5, 9);
		B.Init(5, 9);
		for (int32 Sample = 0; Sample < 400; ++Sample)
		{
			const double T = 0.05 * Sample;
			const FMRPrintHangPose PoseA = A.Step(0.0f, T, 0.0f);
			const FMRPrintHangPose PoseB = B.Step(0.0f, T + 1.0, 150.0f);
			if (!FMath::IsNearlyEqual(PoseA.PitchDegrees, PoseB.PitchDegrees, 1e-3f) || !FMath::IsNearlyEqual(PoseA.YawDegrees, PoseB.YawDegrees, 1e-3f))
			{
				AddError(FString::Printf(TEXT("wind not travelling at 1.5 m/s at t=%.2f"), T));
				break;
			}
		}
	}

	// Gusts double the amplitude at most, every 8 to 14 s.
	{
		const FMRPrintHangSwayConfig Config;
		double LastGustStart = -1.0;
		bool bInGust = false;
		int32 Gusts = 0;
		for (int32 Sample = 0; Sample < 300 * 100; ++Sample)
		{
			const double T = 0.01 * Sample;
			const float Gain = FMRPrintHangSway::GustGainAt(T, 0.0f, 9, Config);
			if (Gain < 1.0f - 1e-5f || Gain > 2.0f + 1e-5f)
			{
				AddError(FString::Printf(TEXT("gust gain %.3f outside 1..2"), Gain));
				break;
			}
			const bool bNow = Gain > 1.0f + 1e-4f;
			if (bNow && !bInGust)
			{
				if (LastGustStart >= 0.0)
				{
					const double Interval = T - LastGustStart;
					TestTrue(*FString::Printf(TEXT("gust interval %.2f s in 8..14"), Interval), Interval >= 8.0 - 0.05 && Interval <= 14.0 + 0.05);
				}
				LastGustStart = T;
				++Gusts;
			}
			bInGust = bNow;
		}
		TestTrue(TEXT("gusts happen"), Gusts >= 20);
	}

	// ApplyPose pivots on the top edge: the top edge's middle does not move.
	{
		const FTransform Home(FRotator(0.0f, 30.0f, 0.0f), FVector(300.0f, 50.0f, 150.0f));
		FMRPrintHangPose Pose;
		Pose.PitchDegrees = 7.0f;
		Pose.YawDegrees = 2.0f;
		const FTransform Swung = FMRPrintHangSway::ApplyPose(Home, 16.0f, Pose);
		const FVector TopBefore = Home.TransformPosition(FVector(0.0f, 0.0f, 16.0f));
		const FVector TopAfter = Swung.GetLocation() + Swung.GetRotation().RotateVector(FVector(0.0f, 0.0f, 16.0f));
		TestTrue(TEXT("top edge stays on the peg line"), TopBefore.Equals(TopAfter, 1e-3f));
		TestEqual(TEXT("swing angle applied"), MRPrintTest_AngleDegrees(Home.GetRotation(), Swung.GetRotation()), Pose.GetMagnitudeDegrees(), 0.05f);
	}
	return true;
}

// artist.md: flip to face 0.45 s, to back 0.30 s, ease-out, texture swapped exactly edge-on; the flip
// always ends exactly face-up or face-down.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRPrintFlipEndsFaceUpTest, "MemoryRoom.Overnight.Print.FlipEndsFaceUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMRPrintFlipEndsFaceUpTest::RunTest(const FString& Parameters)
{
	struct FMRPrintTestFlipRun
	{
		int32 Swaps = 0;
		float SwapTime = -1.0f;
		float SwapAngle = -1.0f;
		float FinishTime = -1.0f;
		bool bFacesConsistent = true;
		FMRPrintFlipStep Last;
	};

	auto Run = [](FMRPrintFlip& Flip, int32 Mode) {
		FMRPrintTestFlipRun Out;
		float Time = 0.0f;
		for (int32 Frame = 0; Frame < 400; ++Frame)
		{
			const float Dt = MRPrintTest_Dt(Mode, Frame);
			Time += Dt;
			const FMRPrintFlipStep Step = Flip.Step(Dt);
			Out.Last = Step;
			if (Step.bSwapNow)
			{
				++Out.Swaps;
				Out.SwapTime = Time;
				Out.SwapAngle = Step.AngleDegrees;
			}
			else if (Step.bFrontVisible != (Step.AngleDegrees < 90.0f))
			{
				// Outside the swap frame, the visible face must be the one toward the viewer.
				Out.bFacesConsistent = false;
			}
			if (Step.bFinished)
			{
				Out.FinishTime = Time;
				break;
			}
		}
		return Out;
	};

	for (int32 Mode = 0; Mode < MRPrintTest_ModeCount; ++Mode)
	{
		const FString M = MRPrintTest_ModeName(Mode);

		// Face-down to face-up: 0.45 s; edge-on when the ease-out cubic reaches half: U = 1 - cbrt(0.5).
		FMRPrintFlip Flip;
		Flip.SetFace(false);
		Flip.StartFlip(true);
		const float ExpectedSwap = 0.45f * (1.0f - FMath::Pow(0.5f, 1.0f / 3.0f));
		TestEqual(*(M + TEXT(": swap time from the spec")), Flip.GetSwapTimeSeconds(), ExpectedSwap, 1e-4f);
		FMRPrintTestFlipRun Up = Run(Flip, Mode);
		TestEqual(*(M + TEXT(": one swap to face")), Up.Swaps, 1);
		TestEqual(*(M + TEXT(": swap frame is exactly edge-on")), Up.SwapAngle, 90.0f);
		TestTrue(*(M + TEXT(": swap on the edge-on frame")), Up.SwapTime >= ExpectedSwap - 1e-5f && Up.SwapTime < ExpectedSwap + 1.0f / 36.0f + 1e-5f);
		TestTrue(*(M + TEXT(": visible face matches the angle")), Up.bFacesConsistent);
		TestEqual(*(M + TEXT(": ends exactly face-up")), Up.Last.AngleDegrees, 0.0f);
		TestTrue(*(M + TEXT(": front visible at the end")), Up.Last.bFrontVisible);
		TestTrue(*(M + TEXT(": face-up flip takes 0.45 s")), Up.FinishTime >= 0.45f - 1e-5f && Up.FinishTime < 0.45f + 1.0f / 36.0f + 1e-5f);
		TestTrue(*(M + TEXT(": rests face-up")), FMRPrintFlip::AngleToRotation(Up.Last.AngleDegrees).Equals(FQuat::Identity, 0.0f));

		// Face-up to face-down: 0.30 s, ends exactly at 180.
		Flip.StartFlip(false);
		FMRPrintTestFlipRun Down = Run(Flip, Mode);
		TestEqual(*(M + TEXT(": one swap to back")), Down.Swaps, 1);
		TestEqual(*(M + TEXT(": back swap exactly edge-on")), Down.SwapAngle, 90.0f);
		TestEqual(*(M + TEXT(": ends exactly face-down")), Down.Last.AngleDegrees, 180.0f);
		TestFalse(*(M + TEXT(": back visible at the end")), Down.Last.bFrontVisible);
		TestTrue(*(M + TEXT(": backs-down flip takes 0.30 s")), Down.FinishTime >= 0.30f - 1e-5f && Down.FinishTime < 0.30f + 1.0f / 36.0f + 1e-5f);

		// Reversed mid-flip, after its swap: turns back and still ends exactly face-up, one more swap.
		Flip.SetFace(true);
		Flip.StartFlip(false);
		int32 EarlySwaps = 0;
		for (int32 Frame = 0; Frame < 8; ++Frame)
		{
			EarlySwaps += Flip.Step(MRPrintTest_Dt(Mode, Frame)).bSwapNow ? 1 : 0;
		}
		TestEqual(*(M + TEXT(": swapped before the reversal")), EarlySwaps, 1);
		TestTrue(*(M + TEXT(": still flipping at the reversal")), Flip.IsFlipping());
		Flip.StartFlip(true);
		FMRPrintTestFlipRun Back = Run(Flip, Mode);
		TestEqual(*(M + TEXT(": reversal swaps once")), Back.Swaps, 1);
		TestEqual(*(M + TEXT(": reversal ends exactly face-up")), Back.Last.AngleDegrees, 0.0f);
		TestTrue(*(M + TEXT(": reversal front visible")), Back.Last.bFrontVisible);
	}

	// One huge hitch: the swap still shows edge-on, and the next step lands exactly face-up.
	{
		FMRPrintFlip Flip;
		Flip.SetFace(false);
		Flip.StartFlip(true);
		const FMRPrintFlipStep First = Flip.Step(1.0f);
		TestTrue(TEXT("hitch: swap on the long step"), First.bSwapNow);
		TestEqual(TEXT("hitch: swap shown edge-on"), First.AngleDegrees, 90.0f);
		TestFalse(TEXT("hitch: not finished on the swap step"), First.bFinished);
		const FMRPrintFlipStep Second = Flip.Step(MRPrintTest_Frame);
		TestTrue(TEXT("hitch: finished next step"), Second.bFinished);
		TestEqual(TEXT("hitch: exactly face-up"), Second.AngleDegrees, 0.0f);
	}

	// Asking for the face it already rests on does nothing.
	{
		FMRPrintFlip Flip;
		Flip.SetFace(true);
		Flip.StartFlip(true);
		TestFalse(TEXT("no flip to the same face"), Flip.IsFlipping());
	}
	return true;
}

// interaction.md 2.2: the held print follows on a critically damped spring (half-life 35 ms position,
// 60 ms rotation), lag never over 4 cm, snap past 25 cm, eye tilt capped at 12 degrees. A step input
// must never overshoot the target by more than 2 cm.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMRPrintFollowerNoOvershoot2cmTest, "MemoryRoom.Overnight.Print.FollowerNoOvershoot2cm",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMRPrintFollowerNoOvershoot2cmTest::RunTest(const FString& Parameters)
{
	const FVector Eye(-60.0f, 0.0f, 0.0f);

	for (int32 Mode = 0; Mode < MRPrintTest_ModeCount; ++Mode)
	{
		const FString M = MRPrintTest_ModeName(Mode);

		// Step inputs below the lag cap, above it, and just under the snap distance.
		for (const float StepCm : { 3.0f, 10.0f, 24.0f })
		{
			FMRPrintFollower Follower;
			Follower.Reset(FTransform::Identity);
			const FTransform Target(FQuat::Identity, FVector(StepCm, 0.0f, 0.0f));
			float Time = 0.0f;
			float MaxX = 0.0f;
			float MaxLag = 0.0f;
			float Reach95 = -1.0f;
			for (int32 Frame = 0; Time < 1.0f; ++Frame)
			{
				const float Dt = MRPrintTest_Dt(Mode, Frame);
				Time += Dt;
				const FVector P = Follower.Step(Dt, Target, Eye).GetLocation();
				MaxX = FMath::Max(MaxX, P.X);
				MaxLag = FMath::Max(MaxLag, FVector::Dist(P, Target.GetLocation()));
				if (Reach95 < 0.0f && P.X >= 0.95f * StepCm)
				{
					Reach95 = Time;
				}
			}
			TestTrue(*FString::Printf(TEXT("%s %.0f cm: overshoot %.4f cm <= 2"), *M, StepCm, MaxX - StepCm), MaxX - StepCm <= 2.0f);
			TestTrue(*FString::Printf(TEXT("%s %.0f cm: lag after the first frame <= 4 cm (%.3f)"), *M, StepCm, MaxLag), MaxLag <= 4.0f + 1e-3f);
			TestTrue(*FString::Printf(TEXT("%s %.0f cm: 95 %% within about 150 ms (%.3f)"), *M, StepCm, Reach95), Reach95 > 0.0f && Reach95 <= 0.15f + 1.0f / 36.0f);
		}

		// A 3 cm step from rest is the pure spring (no clamp): the gap halves in 35 ms.
		{
			FMRPrintFollower Follower;
			Follower.Reset(FTransform::Identity);
			const FTransform Target(FQuat::Identity, FVector(3.0f, 0.0f, 0.0f));
			const FVector P = Follower.Step(0.035f, Target, Eye).GetLocation();
			TestEqual(*(M + TEXT(": half the gap closes in 35 ms")), static_cast<float>(P.X), 1.5f, 0.01f);
		}

		// The hand sweeps at 1 m/s for half a second, then stops dead.
		{
			FMRPrintFollower Follower;
			Follower.Reset(FTransform::Identity);
			float Time = 0.0f;
			float MaxLag = 0.0f;
			float MaxX = 0.0f;
			float HandX = 0.0f;
			for (int32 Frame = 0; Time < 1.5f; ++Frame)
			{
				const float Dt = MRPrintTest_Dt(Mode, Frame);
				Time += Dt;
				HandX = FMath::Min(100.0f * Time, 50.0f);
				const FVector P = Follower.Step(Dt, FTransform(FQuat::Identity, FVector(HandX, 0.0f, 0.0f)), Eye).GetLocation();
				MaxLag = FMath::Max(MaxLag, HandX - P.X);
				MaxX = FMath::Max(MaxX, P.X);
			}
			TestTrue(*FString::Printf(TEXT("%s sweep: lag <= 4 cm (%.3f)"), *M, MaxLag), MaxLag <= 4.0f + 1e-3f);
			TestTrue(*FString::Printf(TEXT("%s sweep: stop overshoot <= 2 cm (%.4f)"), *M, MaxX - 50.0f), MaxX - 50.0f <= 2.0f);
		}
	}

	// Past 25 cm it snaps (tracking jump), at rest.
	{
		FMRPrintFollower Follower;
		Follower.Reset(FTransform::Identity);
		const FTransform Target(FQuat::Identity, FVector(30.0f, 0.0f, 0.0f));
		const FVector P = Follower.Step(MRPrintTest_Frame, Target, Eye).GetLocation();
		TestTrue(TEXT("snap past 25 cm"), P.Equals(Target.GetLocation(), 1e-4f));
		TestTrue(TEXT("snap leaves it at rest"), Follower.GetVelocityCmS().IsNearlyZero());
	}

	// Eye tilt: 25 % of the angle to the eyes, capped at 12 degrees, none when turned over (> 70 + fade).
	{
		const FMRPrintFollowerConfig Config;
		FMRPrintFollower Follower;
		const FTransform Target = FTransform::Identity; // front +X
		auto TiltFor = [&](float ElevationDegrees) {
			const float Rad = FMath::DegreesToRadians(ElevationDegrees);
			const FVector EyeAt(100.0f * FMath::Cos(Rad), 0.0f, 100.0f * FMath::Sin(Rad));
			return MRPrintTest_AngleDegrees(Follower.ComputeTiltedRotation(Target, EyeAt), Target.GetRotation());
		};
		TestEqual(TEXT("tilt 25 % of 40 deg"), TiltFor(40.0f), 10.0f, 0.05f);
		TestEqual(TEXT("tilt capped at 12"), TiltFor(65.0f), Config.EyeTiltMaxDegrees, 0.05f);
		TestEqual(TEXT("no help when turned over"), TiltFor(120.0f), 0.0f, 0.05f);

		// The stepped follower converges onto the tilted rotation and stays within the cap.
		Follower.Reset(Target);
		const FVector EyeAt(100.0f * FMath::Cos(FMath::DegreesToRadians(65.0f)), 0.0f, 100.0f * FMath::Sin(FMath::DegreesToRadians(65.0f)));
		float MaxTilt = 0.0f;
		for (int32 Frame = 0; Frame < 72; ++Frame)
		{
			MaxTilt = FMath::Max(MaxTilt, MRPrintTest_AngleDegrees(Follower.Step(MRPrintTest_Dt(1, Frame), Target, EyeAt).GetRotation(), Target.GetRotation()));
		}
		TestTrue(*FString::Printf(TEXT("held tilt <= 12 deg (%.3f)"), MaxTilt), MaxTilt <= 12.0f + 0.01f);
		TestTrue(TEXT("held tilt reached"), MaxTilt >= 11.9f);
	}

	// Edge grip: centre sits half a card minus 1.5 cm above the grip, 30 % of the width off the thumb.
	{
		const FMRPrintFollowerConfig Config;
		const FTransform Grip(FQuat::Identity, FVector(10.0f, 20.0f, 30.0f));
		const FTransform Centre = FMRPrintFollower::MakeEdgeGripTarget(Grip, 40.0f, 32.0f, 1.0f, Config);
		TestTrue(TEXT("edge grip centre"), Centre.GetLocation().Equals(FVector(10.0f, 20.0f - 12.0f, 30.0f + 14.5f), 1e-3f));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
