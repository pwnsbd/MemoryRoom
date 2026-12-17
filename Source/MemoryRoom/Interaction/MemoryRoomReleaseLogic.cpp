// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/MemoryRoomReleaseLogic.h"

namespace
{
	constexpr double MRReleaseLogic_TimeEps = 1e-6;
}

// ---------------------------------------------------------------------------------------------
// FMRReleaseClassifier

FMRReleaseResult FMRReleaseClassifier::Classify(const FMRReleaseInput& Input) const
{
	FMRReleaseResult Result;

	if (Input.bTrackingLost)
	{
		// Release in place: the print stays, turns to face you and settles; it never falls.
		Result.Kind = EMemoryRoomReleaseKind::PlaceInSpace;
		Result.bTrackingLost = true;
		return Result;
	}

	FVector Velocity = FVector::ZeroVector;
	if (Input.History != nullptr)
	{
		Input.History->EstimateVelocity(Velocity, Config.VelocityWindowSeconds, Config.VelocitySkipLastSeconds);
	}
	const double Speed = Velocity.Size();
	const double Horizontal = FVector2D(Velocity.X, Velocity.Y).Size();
	const double ElevationDeg = (Speed > KINDA_SMALL_NUMBER) ? FMath::RadiansToDegrees(FMath::Atan2(Velocity.Z, Horizontal)) : 0.0;

	Result.VelocityCmS = Velocity;
	Result.SpeedCmS = static_cast<float>(Speed);
	Result.ElevationDeg = static_cast<float>(ElevationDeg);

	// Away from the head, judged on the ground plane: a throw toward (or past) the head is no throw.
	const FVector2D HorizontalDir = FVector2D(Velocity.X, Velocity.Y).GetSafeNormal();
	const FVector2D HeadToHandDir = FVector2D(Input.ReleaseLocation.X - Input.HeadLocation.X, Input.ReleaseLocation.Y - Input.HeadLocation.Y).GetSafeNormal();
	const double AwayDot = FVector2D::DotProduct(HorizontalDir, HeadToHandDir);
	const bool bThrow = Speed >= Config.ThrowMinSpeedCmS && AwayDot >= Config.ThrowMinAwayDot;
	const bool bAbovePage = !Input.PagePlane.IsSet()
		|| Input.PagePlane->PlaneDot(Input.ReleaseLocation) >= Config.ThrowMinAbovePageCm;

	if (Config.bThrowEnabled && bThrow && bAbovePage
		&& Input.HeldSeconds >= Config.ThrowMinHeldSeconds - MRReleaseLogic_TimeEps)
	{
		Result.Kind = EMemoryRoomReleaseKind::ThrowEnlarge;
		Result.ThrowDirection = Velocity / Speed;
		return Result;
	}

	if (Config.bPlaceInSpaceEnabled && Speed < Config.PlaceMaxSpeedCmS
		&& FVector::Dist(Input.ReleaseLocation, Input.HeadLocation) > Config.PlaceMinHeadDistanceCm)
	{
		Result.Kind = EMemoryRoomReleaseKind::PlaceInSpace;
		return Result;
	}

	Result.Kind = EMemoryRoomReleaseKind::LetGo;
	return Result;
}

// ---------------------------------------------------------------------------------------------
// FMRPullBackDetector

void FMRPullBackDetector::Begin(const FVector& GrabPoint, const FVector& HeadLocation, double TimeSeconds)
{
	StartPoint = GrabPoint;
	TowardHead = (HeadLocation - GrabPoint).GetSafeNormal();
	History.Reset();
	History.Add(TimeSeconds, GrabPoint);
	bActive = !TowardHead.IsNearlyZero();
	bTriggered = false;
}

FMRPullBackOutput FMRPullBackDetector::Tick(const FVector& GrabPoint, double TimeSeconds)
{
	FMRPullBackOutput Out;
	if (!bActive)
	{
		return Out;
	}

	History.Add(TimeSeconds, GrabPoint);
	const float Pulled = static_cast<float>(FVector::DotProduct(GrabPoint - StartPoint, TowardHead));
	const float Speed = static_cast<float>(FVector::DotProduct(History.EstimateVelocity(Config.SpeedWindowSeconds, 0.0), TowardHead));

	Out.bActive = true;
	Out.PulledCm = Pulled;
	Out.SpeedTowardHeadCmS = Speed;
	Out.Progress01 = FMath::Clamp(Pulled / FMath::Max(Config.TriggerDistanceCm, KINDA_SMALL_NUMBER), 0.f, 1.f);

	if (!bTriggered
		&& (Pulled >= Config.TriggerDistanceCm || (Pulled >= Config.FastMinDistanceCm && Speed >= Config.FastSpeedCmS)))
	{
		bTriggered = true;
		Out.bTriggered = true;
	}
	return Out;
}

// ---------------------------------------------------------------------------------------------
// FMRPageSwipeDetector

void FMRPageSwipeDetector::Reset()
{
	for (FMRMotionHistory& Tip : Tips)
	{
		Tip.Reset();
	}
	SameBlockedUntil = -1.0;
	OppositeBlockedUntil = -1.0;
	LastSwipe = EMRPageSwipe::None;
}

EMRPageSwipe FMRPageSwipeDetector::Tick(TConstArrayView<FVector> FingertipsWorld, const FMRPageFrame& Page, bool bPinching, double TimeSeconds)
{
	EMRPageSwipe Result = EMRPageSwipe::None;
	const int32 NumTips = FMath::Min(FingertipsWorld.Num(), MaxTips);
	const double HalfX = Page.HalfExtentCm.X - Config.ZoneInsetCm;
	const double HalfY = Page.HalfExtentCm.Y - Config.ZoneInsetCm;

	for (int32 i = 0; i < MaxTips; ++i)
	{
		FMRMotionHistory& Track = Tips[i];
		if (i >= NumTips)
		{
			Track.Reset();
			continue;
		}

		const FVector Local = Page.Transform.InverseTransformPosition(FingertipsWorld[i]);
		const bool bInZone = FMath::Abs(Local.X) <= HalfX && FMath::Abs(Local.Y) <= HalfY
			&& Local.Z >= 0.0 && Local.Z <= Config.ZoneMaxHeightCm;
		if (!bInZone || bPinching)
		{
			// A pinch on the page means "pick", never "flip".
			Track.Reset();
			continue;
		}

		Track.Add(TimeSeconds, Local);
		if (Result != EMRPageSwipe::None)
		{
			continue;
		}

		FVector Velocity;
		if (!Track.EstimateVelocity(Velocity, Config.VelocityWindowSeconds, 0.0))
		{
			continue;
		}
		const double Lateral = Velocity.X;
		if (FMath::Abs(Lateral) < Config.MinLateralSpeedCmS
			|| FMath::Abs(Velocity.Z) >= Config.MaxOffAxisRatio * FMath::Abs(Lateral))
		{
			continue;
		}

		double MinX = Local.X;
		double MaxX = Local.X;
		for (int32 s = 0; s < Track.Num(); ++s)
		{
			if (Track.GetTime(s) >= TimeSeconds - Config.TravelWindowSeconds - MRReleaseLogic_TimeEps)
			{
				MinX = FMath::Min(MinX, Track.GetPosition(s).X);
				MaxX = FMath::Max(MaxX, Track.GetPosition(s).X);
			}
		}

		EMRPageSwipe Candidate = EMRPageSwipe::None;
		if (Lateral < 0.0 && MaxX - Local.X >= Config.MinTravelCm)
		{
			Candidate = EMRPageSwipe::Next;   // right to left
		}
		else if (Lateral > 0.0 && Local.X - MinX >= Config.MinTravelCm)
		{
			Candidate = EMRPageSwipe::Prev;   // left to right
		}
		if (Candidate == EMRPageSwipe::None)
		{
			continue;
		}

		const double BlockedUntil = (Candidate == LastSwipe) ? SameBlockedUntil : OppositeBlockedUntil;
		if (TimeSeconds < BlockedUntil)
		{
			continue;
		}
		Result = Candidate;
	}

	if (Result != EMRPageSwipe::None)
	{
		// Each flip needs a fresh stroke; the return stroke is swallowed by the opposite-direction block.
		for (FMRMotionHistory& Tip : Tips)
		{
			Tip.Reset();
		}
		LastSwipe = Result;
		SameBlockedUntil = TimeSeconds + Config.CooldownSeconds;
		OppositeBlockedUntil = TimeSeconds + Config.FlipSeconds + Config.CooldownSeconds;
	}
	return Result;
}
