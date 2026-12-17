// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/MemoryRoomHandSignals.h"

namespace
{
	// EHandKeypoint order (hand-api.md). Kept as plain indices so this file needs no XR header.
	constexpr int32 MRHandSignals_KeypointCount = 26;
	constexpr int32 MRHandSignals_Palm = 0;
	constexpr int32 MRHandSignals_Wrist = 1;
	constexpr int32 MRHandSignals_ThumbProximal = 3;
	constexpr int32 MRHandSignals_ThumbTip = 5;
	constexpr int32 MRHandSignals_IndexProximal = 7;
	constexpr int32 MRHandSignals_IndexTip = 10;
	constexpr int32 MRHandSignals_MiddleTip = 15;
	constexpr int32 MRHandSignals_LittleProximal = 22;

	// Slack on time comparisons so 72 Hz frame times that land exactly on a threshold count as reached.
	constexpr double MRHandSignals_TimeEps = 1e-6;

	double MRHandSignals_OneEuroAlpha(double CutoffHz, double Dt)
	{
		const double Tau = 1.0 / (2.0 * PI * FMath::Max(CutoffHz, 1e-3));
		return 1.0 / (1.0 + Tau / Dt);
	}
}

// ---------------------------------------------------------------------------------------------
// FMRHandFrame

bool FMRHandFrame::SetFromKeypoints(TConstArrayView<FVector> Locations, TConstArrayView<float> Radii)
{
	if (Locations.Num() != MRHandSignals_KeypointCount)
	{
		bTracked = false;
		return false;
	}

	Palm = Locations[MRHandSignals_Palm];
	Wrist = Locations[MRHandSignals_Wrist];
	ThumbProximal = Locations[MRHandSignals_ThumbProximal];
	ThumbTip = Locations[MRHandSignals_ThumbTip];
	IndexProximal = Locations[MRHandSignals_IndexProximal];
	IndexTip = Locations[MRHandSignals_IndexTip];
	MiddleTip = Locations[MRHandSignals_MiddleTip];
	LittleProximal = Locations[MRHandSignals_LittleProximal];

	if (Radii.Num() == MRHandSignals_KeypointCount)
	{
		ThumbTipRadius = Radii[MRHandSignals_ThumbTip];
		IndexTipRadius = Radii[MRHandSignals_IndexTip];
		// Collapsed radii = the runtime is guessing (interaction.md 3.2 confidence guard).
		if (ThumbTipRadius <= 0.f && IndexTipRadius <= 0.f)
		{
			bHighConfidence = false;
		}
	}

	// Palm-down right hand with fingers forward: index knuckle left of the little knuckle, so
	// (Little x Index) points down, out of the palm. The left hand mirrors it.
	const FVector ToIndex = IndexProximal - Wrist;
	const FVector ToLittle = LittleProximal - Wrist;
	const FVector Normal = (Hand == EMemoryRoomHand::Right)
		? FVector::CrossProduct(ToLittle, ToIndex)
		: FVector::CrossProduct(ToIndex, ToLittle);
	if (!Normal.IsNearlyZero())
	{
		PalmNormal = Normal.GetSafeNormal();
	}
	return true;
}

float FMRHandFrame::GetHandScale(float ReferenceCm, float MinScale, float MaxScale) const
{
	const float Span = static_cast<float>(FVector::Dist(Wrist, IndexProximal));
	if (ReferenceCm <= 0.f || Span <= KINDA_SMALL_NUMBER)
	{
		return 1.f;
	}
	return FMath::Clamp(Span / ReferenceCm, MinScale, MaxScale);
}

// ---------------------------------------------------------------------------------------------
// FMRMotionHistory

void FMRMotionHistory::Add(double TimeSeconds, const FVector& Position)
{
	Times[Head] = TimeSeconds;
	Positions[Head] = Position;
	Head = (Head + 1) % Capacity;
	Count = FMath::Min(Count + 1, Capacity);
}

double FMRMotionHistory::GetTime(int32 Index) const
{
	check(Index >= 0 && Index < Count);
	return Times[(Head - Count + Index + Capacity) % Capacity];
}

const FVector& FMRMotionHistory::GetPosition(int32 Index) const
{
	check(Index >= 0 && Index < Count);
	return Positions[(Head - Count + Index + Capacity) % Capacity];
}

bool FMRMotionHistory::EstimateVelocity(FVector& OutVelocityCmS, double WindowSeconds, double SkipLastSeconds) const
{
	OutVelocityCmS = FVector::ZeroVector;
	if (Count < 2)
	{
		return false;
	}

	const double WindowEnd = GetLatestTime() - SkipLastSeconds + MRHandSignals_TimeEps;
	const double WindowStart = WindowEnd - WindowSeconds - 2.0 * MRHandSignals_TimeEps;

	int32 N = 0;
	double SumT = 0.0;
	FVector SumP = FVector::ZeroVector;
	for (int32 i = 0; i < Count; ++i)
	{
		const double T = GetTime(i);
		if (T >= WindowStart && T <= WindowEnd)
		{
			++N;
			SumT += T;
			SumP += GetPosition(i);
		}
	}
	if (N < 2)
	{
		return false;
	}

	const double MeanT = SumT / N;
	const FVector MeanP = SumP / static_cast<double>(N);
	double Den = 0.0;
	FVector Num = FVector::ZeroVector;
	for (int32 i = 0; i < Count; ++i)
	{
		const double T = GetTime(i);
		if (T >= WindowStart && T <= WindowEnd)
		{
			const double Dt = T - MeanT;
			Den += Dt * Dt;
			Num += (GetPosition(i) - MeanP) * Dt;
		}
	}
	if (Den <= 1e-12)
	{
		return false;
	}
	OutVelocityCmS = Num / Den;
	return true;
}

FVector FMRMotionHistory::EstimateVelocity(double WindowSeconds, double SkipLastSeconds) const
{
	FVector Velocity;
	EstimateVelocity(Velocity, WindowSeconds, SkipLastSeconds);
	return Velocity;
}

// ---------------------------------------------------------------------------------------------
// FMRPinchRecognizer

void FMRPinchRecognizer::Reset()
{
	State = EMRPinchState::NoHand;
	CandidateFrames = 0;
	bHasPrev = false;
	bSummonBlocked = false;
	bSummonFired = false;
}

void FMRPinchRecognizer::ResetSummon(const FMRHandFrame& Frame)
{
	SummonStartPalm = Frame.Palm;
	bSummonBlocked = false;
	bSummonFired = false;
}

bool FMRPinchRecognizer::TickSummon(const FMRHandFrame& Frame)
{
	if (!Config.bPalmSummonEnabled || bSummonBlocked || bSummonFired)
	{
		return false;
	}

	const FVector HmdLocation = Frame.Hmd.GetLocation();
	const FVector ToEyes = (HmdLocation - Frame.Palm).GetSafeNormal();
	const bool bFacesEyes = FVector::DotProduct(Frame.PalmNormal, ToEyes) > Config.PalmFacingDot;
	const bool bBelowEyes = Frame.Palm.Z < HmdLocation.Z;
	const bool bStill = FVector::Dist(Frame.Palm, SummonStartPalm) <= Config.PalmSummonMaxMoveCm;
	if (!bFacesEyes || !bBelowEyes || !bStill || Frame.bRayHasTarget)
	{
		// One pinch, one chance: a pinch that was a take never turns into a summon.
		bSummonBlocked = true;
		return false;
	}

	if (Frame.TimeSeconds - PinchBeganTime >= Config.PalmSummonHoldSeconds - MRHandSignals_TimeEps)
	{
		bSummonFired = true;
		return true;
	}
	return false;
}

FMRPinchOutput FMRPinchRecognizer::Tick(const FMRHandFrame& Frame)
{
	FMRPinchOutput Out;
	const double Now = Frame.TimeSeconds;

	if (!Frame.bTracked)
	{
		bHasPrev = false;
		switch (State)
		{
		case EMRPinchState::Pinched:
		case EMRPinchState::ReleaseCandidate:
			State = EMRPinchState::HeldLost;
			LostStartTime = Now;
			break;
		case EMRPinchState::HeldLost:
			if (Now - LostStartTime >= Config.LostGraceSeconds - MRHandSignals_TimeEps)
			{
				State = EMRPinchState::NoHand;
				Out.bEnded = true;
				Out.bEndedByTrackingLoss = true;
			}
			break;
		default:
			State = EMRPinchState::NoHand;
			break;
		}
		Out.State = State;
		Out.bHeldLost = (State == EMRPinchState::HeldLost);
		Out.bPinched = Out.bHeldLost;
		Out.Strength01 = Out.bHeldLost ? 1.f : 0.f;
		return Out;
	}

	const float Scale = Frame.GetHandScale(Config.HandReferenceCm, Config.MinHandScale, Config.MaxHandScale);
	const float OnCm = Config.PinchOnCm * Scale;
	const float OffCm = Config.PinchOffCm * Scale;
	const float TipCm = static_cast<float>(FVector::Dist(Frame.ThumbTip, Frame.IndexTip));
	Out.TipDistanceCm = TipCm;
	Out.HandScale = Scale;

	// Generous to start (OR), sticky to keep (AND).
	bool bClosed = TipCm < OnCm;
	bool bOpen = TipCm > OffCm;
	if (Frame.RuntimePinchStrength.IsSet())
	{
		const float Runtime = Frame.RuntimePinchStrength.GetValue();
		bClosed = bClosed || Runtime >= Config.RuntimeStartStrength;
		bOpen = bOpen && Runtime <= Config.RuntimeReleaseStrength;
	}

	float TipSpeed = 0.f;
	if (bHasPrev && Now > PrevTime)
	{
		TipSpeed = static_cast<float>(FVector::Dist(Frame.IndexTip, PrevIndexTip) / (Now - PrevTime));
	}
	PrevIndexTip = Frame.IndexTip;
	PrevTime = Now;
	bHasPrev = true;
	const bool bCanStart = Frame.bHighConfidence && TipSpeed <= Config.MaxPinchStartSpeedCmS;

	switch (State)
	{
	case EMRPinchState::HeldLost:
		if (Now - LostStartTime <= Config.LostGraceSeconds + MRHandSignals_TimeEps && !bOpen)
		{
			// Back and still pinched: resume, no new Began.
			State = EMRPinchState::Pinched;
		}
		else
		{
			// Back open (or too late): release in place.
			State = EMRPinchState::Open;
			Out.bEnded = true;
			Out.bEndedByTrackingLoss = true;
		}
		break;

	case EMRPinchState::NoHand:
	case EMRPinchState::Open:
		State = EMRPinchState::Open;
		if (bClosed && bCanStart)
		{
			State = EMRPinchState::PinchCandidate;
			CandidateStartTime = Now;
			CandidateFrames = 1;
		}
		break;

	case EMRPinchState::PinchCandidate:
		if (!bClosed || !bCanStart)
		{
			State = EMRPinchState::Open;
		}
		else
		{
			++CandidateFrames;
			if (Now - CandidateStartTime >= Config.PressDebounceSeconds - MRHandSignals_TimeEps
				&& CandidateFrames >= Config.MinPressFrames)
			{
				State = EMRPinchState::Pinched;
				Out.bBegan = true;
				PinchBeganTime = Now;
				ResetSummon(Frame);
			}
		}
		break;

	case EMRPinchState::Pinched:
		if (bOpen)
		{
			State = EMRPinchState::ReleaseCandidate;
			CandidateStartTime = Now;
		}
		break;

	case EMRPinchState::ReleaseCandidate:
		if (!bOpen)
		{
			State = EMRPinchState::Pinched;
		}
		else if (Now - CandidateStartTime >= Config.ReleaseDebounceSeconds - MRHandSignals_TimeEps)
		{
			State = EMRPinchState::Open;
			Out.bEnded = true;
		}
		break;
	}

	Out.State = State;
	Out.bPinched = (State == EMRPinchState::Pinched || State == EMRPinchState::ReleaseCandidate);

	if (Out.bPinched && !Out.bBegan)
	{
		Out.bPalmUpPinchFired = TickSummon(Frame);
	}

	const float RangeCm = FMath::Max(Config.StrengthRangeCm * Scale, KINDA_SMALL_NUMBER);
	float Strength = 1.f - FMath::Clamp((TipCm - OnCm) / RangeCm, 0.f, 1.f);
	if (Frame.RuntimePinchStrength.IsSet())
	{
		Strength = FMath::Max(Strength, FMath::Clamp(Frame.RuntimePinchStrength.GetValue(), 0.f, 1.f));
	}
	Out.Strength01 = Strength;
	return Out;
}

// ---------------------------------------------------------------------------------------------
// FMRAimRay

FVector FMRAimRay::EstimateShoulder(const FTransform& Hmd, EMemoryRoomHand Hand, const FMRAimRayConfig& Config)
{
	// Yaw only, so head pitch does not swing the shoulder. FRotator(Pitch, Yaw, Roll).
	const FRotator YawOnly(0.0, Hmd.Rotator().Yaw, 0.0);
	const FRotationMatrix YawMatrix(YawOnly);
	const FVector Forward = YawMatrix.GetUnitAxis(EAxis::X);
	const FVector Right = YawMatrix.GetUnitAxis(EAxis::Y);
	const double Side = (Hand == EMemoryRoomHand::Right) ? 1.0 : -1.0;
	return Hmd.GetLocation()
		- FVector::UpVector * Config.ShoulderDownCm
		- Forward * Config.ShoulderBackCm
		+ Right * (Side * Config.ShoulderLateralCm);
}

void FMRAimRay::Reset()
{
	LiveRay = FMRRay();
	bFilterPrimed = false;
	FilteredDeriv = FVector::ZeroVector;
	Head = 0;
	Count = 0;
}

int32 FMRAimRay::SlotOf(int32 Index) const
{
	return (Head - Count + Index + Capacity) % Capacity;
}

void FMRAimRay::Record(double TimeSeconds, const FMRRay& Ray)
{
	Times[Head] = TimeSeconds;
	Origins[Head] = Ray.Origin;
	Directions[Head] = Ray.Direction;
	Head = (Head + 1) % Capacity;
	Count = FMath::Min(Count + 1, Capacity);
}

FMRRay FMRAimRay::Tick(const FMRHandFrame& Frame)
{
	if (!Frame.bTracked)
	{
		// Restart the filter on return so it does not sweep from a stale direction.
		LiveRay.bValid = false;
		bFilterPrimed = false;
		return LiveRay;
	}

	FVector HandPoint;
	FVector RawDir;
	if (Frame.RuntimeAimPose.IsSet())
	{
		HandPoint = Frame.RuntimeAimPose->GetLocation();
		RawDir = Frame.RuntimeAimPose->GetRotation().GetForwardVector();
	}
	else
	{
		// Knuckles, not tips: the tips move during the pinch.
		HandPoint = (Frame.ThumbProximal + Frame.IndexProximal) * 0.5;
		RawDir = (HandPoint - EstimateShoulder(Frame.Hmd, Frame.Hand, Config)).GetSafeNormal();
	}
	if (RawDir.IsNearlyZero())
	{
		LiveRay.bValid = false;
		return LiveRay;
	}

	const double Now = Frame.TimeSeconds;
	if (!bFilterPrimed)
	{
		FilteredDir = RawDir;
		FilteredDeriv = FVector::ZeroVector;
		bFilterPrimed = true;
	}
	else if (Now > LastFilterTime)
	{
		const double Dt = Now - LastFilterTime;
		const FVector Deriv = (RawDir - FilteredDir) / Dt;
		FilteredDeriv = FMath::Lerp(FilteredDeriv, Deriv, MRHandSignals_OneEuroAlpha(Config.DerivativeCutoffHz, Dt));
		const double Cutoff = Config.MinCutoffHz + Config.Beta * FilteredDeriv.Size();
		const FVector Blended = FMath::Lerp(FilteredDir, RawDir, MRHandSignals_OneEuroAlpha(Cutoff, Dt));
		if (!Blended.IsNearlyZero())
		{
			FilteredDir = Blended.GetSafeNormal();
		}
	}
	LastFilterTime = Now;

	LiveRay.Direction = FilteredDir;
	LiveRay.Origin = HandPoint + FilteredDir * Config.OriginForwardCm;
	LiveRay.bValid = true;
	Record(Now, LiveRay);
	return LiveRay;
}

FMRRay FMRAimRay::GetRewoundRay(double SecondsAgo) const
{
	if (Count == 0)
	{
		return FMRRay();
	}

	const double Back = FMath::Clamp(SecondsAgo, 0.0, static_cast<double>(FMath::Max(Config.HistorySeconds, Config.PressRewindSeconds)));
	const double Target = Times[SlotOf(Count - 1)] - Back;

	FMRRay Ray;
	Ray.bValid = true;
	for (int32 i = Count - 1; i >= 0; --i)
	{
		const int32 Slot = SlotOf(i);
		if (Times[Slot] <= Target + MRHandSignals_TimeEps)
		{
			if (i == Count - 1)
			{
				Ray.Origin = Origins[Slot];
				Ray.Direction = Directions[Slot];
				return Ray;
			}
			const int32 Next = SlotOf(i + 1);
			const double Span = Times[Next] - Times[Slot];
			const double Alpha = Span > 0.0 ? FMath::Clamp((Target - Times[Slot]) / Span, 0.0, 1.0) : 0.0;
			Ray.Origin = FMath::Lerp(Origins[Slot], Origins[Next], Alpha);
			Ray.Direction = FMath::Lerp(Directions[Slot], Directions[Next], Alpha).GetSafeNormal();
			if (Ray.Direction.IsNearlyZero())
			{
				Ray.Direction = Directions[Slot];
			}
			return Ray;
		}
	}

	// Older than anything kept: the oldest sample.
	const int32 Oldest = SlotOf(0);
	Ray.Origin = Origins[Oldest];
	Ray.Direction = Directions[Oldest];
	return Ray;
}

// ---------------------------------------------------------------------------------------------
// FMRHandPipeline

void FMRHandPipeline::Reset()
{
	Pinch.Reset();
	Aim.Reset();
	Motion.Reset();
	LastPinch = FMRPinchOutput();
	LastIntent = FMemoryRoomHandIntent();
}

FTransform FMRHandPipeline::MakeGripTransform(const FMRHandFrame& Frame)
{
	const FVector Along = (Frame.IndexProximal - Frame.Wrist).GetSafeNormal();
	const FVector Back = -Frame.PalmNormal;
	FQuat Rotation = FQuat::Identity;
	if (!Along.IsNearlyZero() && !Back.IsNearlyZero() && FMath::Abs(FVector::DotProduct(Along, Back)) < 0.99)
	{
		Rotation = FRotationMatrix::MakeFromXZ(Along, Back).ToQuat();
	}
	return FTransform(Rotation, Frame.GetPinchPoint());
}

void FMRHandPipeline::FillHandIntent(const FMRHandFrame& Frame, const FMRPinchOutput& PinchOut, const FMRRay& Ray,
	const FMemoryRoomHandIntent& Previous, FMemoryRoomHandIntent& OutIntent)
{
	const bool bHolding = !Frame.bTracked && (PinchOut.bHeldLost || PinchOut.bEndedByTrackingLoss);

	if (Frame.bTracked && Ray.bValid)
	{
		OutIntent = FMemoryRoomHandIntent();
		OutIntent.bTracked = true;
		OutIntent.RayOrigin = Ray.Origin;
		OutIntent.RayDirection = Ray.Direction;
		OutIntent.GripTransform = MakeGripTransform(Frame);
		OutIntent.PinchStrength = PinchOut.Strength01;
		OutIntent.Confidence = Frame.bHighConfidence ? 1.f : 0.5f;
	}
	else if (bHolding)
	{
		// Lost grace: hold the last intent where it was; Confidence 0 says it is a held pose.
		OutIntent = Previous;
		OutIntent.bTracked = true;
		OutIntent.Confidence = 0.f;
	}
	else
	{
		OutIntent = Previous;
		OutIntent.bTracked = false;
		OutIntent.PinchStrength = 0.f;
		OutIntent.Confidence = 0.f;
	}

	OutIntent.Source = EMemoryRoomPointerSource::Hand;
	OutIntent.bSelectDown = PinchOut.bPinched;
	OutIntent.bSelectPressed = PinchOut.bBegan;
	OutIntent.bSelectReleased = PinchOut.bEnded;
}

void FMRHandPipeline::Tick(const FMRHandFrame& Frame, FMemoryRoomHandIntent& OutIntent)
{
	const FMRPinchOutput PinchOut = Pinch.Tick(Frame);

	FMRRay Ray = Aim.Tick(Frame);
	if (Frame.bTracked)
	{
		if (PinchOut.bBegan && Ray.bValid)
		{
			// Closing the pinch tilts the hand: select with the ray from before the pinch.
			const FMRRay Rewound = Aim.GetRewoundRay(Aim.Config.PressRewindSeconds);
			if (Rewound.bValid)
			{
				Ray = Rewound;
			}
		}
		Motion.Add(Frame.TimeSeconds, Frame.GetPinchPoint());
	}

	FillHandIntent(Frame, PinchOut, Ray, LastIntent, OutIntent);
	LastIntent = OutIntent;
	LastPinch = PinchOut;
}
