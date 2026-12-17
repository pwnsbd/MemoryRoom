// Fill out your copyright notice in the Description page of Project Settings.

#include "Prints/MemoryRoomPrintMotion.h"

namespace
{
	// For a critically damped spring released from rest, x(t) = e^-a (1 + a) with a = Omega * t; it
	// is 0.5 at a = this, so Omega = this / half-life makes the gap halve in the half-life.
	constexpr float MRPrintMotion_CriticalHalfLifeA = 1.6783470f;
	// Integration step cap for the underdamped springs (flex, hang swing).
	constexpr float MRPrintMotion_MaxSubstepSeconds = 1.0f / 240.0f;
	constexpr int32 MRPrintMotion_MaxSubsteps = 64;
	// Peak of sin(2 pi U) * (1 - U) on 0..1, so the settle wobble peaks at RotationDegrees.
	constexpr float MRPrintMotion_WobblePeak = 0.766f;
	// Hard cap on the hang swing (artist: never above 8 degrees).
	constexpr float MRPrintMotion_HangCapDegrees = 8.0f;
	// Yaw twist runs at a different rate than the pitch swing so the two never lock.
	constexpr float MRPrintMotion_YawPeriodRatio = 1.31f;
	// The kicked swing's decay envelope falls to this share after ImpulseSettleSeconds, which keeps
	// the swing itself within about 5 % of its peak from then on.
	constexpr float MRPrintMotion_SettleResidual = 0.025f;

	FVector MRPrintMotion_ArcPoint(const FVector& From, const FVector& To, float E, float ApexLiftCm, const FVector& Up)
	{
		// Lift 4 E (1 - E): 0 at both ends, ApexLiftCm at the middle.
		return FMath::Lerp(From, To, E) + Up.GetSafeNormal() * (ApexLiftCm * 4.0f * E * (1.0f - E));
	}

	uint32 MRPrintMotion_Hash(int64 Index, int32 Seed)
	{
		uint32 H = static_cast<uint32>(Index) * 0x9E3779B1u ^ static_cast<uint32>(Index >> 32) * 0xC2B2AE35u
			^ static_cast<uint32>(Seed) * 0x85EBCA6Bu;
		H ^= H >> 16;
		H *= 0x85EBCA6Bu;
		H ^= H >> 13;
		H *= 0xC2B2AE35u;
		H ^= H >> 16;
		return H;
	}

	float MRPrintMotion_Hash01(int64 Index, int32 Seed)
	{
		return static_cast<float>(MRPrintMotion_Hash(Index, Seed) & 0xFFFFFFu) / 16777216.0f;
	}
}

// ---------------------------------------------------------------------------------------------
// Eases
// ---------------------------------------------------------------------------------------------

float MRPrintMotion::EaseOutCubic(float U)
{
	const float X = 1.0f - FMath::Clamp(U, 0.0f, 1.0f);
	return 1.0f - X * X * X;
}

float MRPrintMotion::EaseInOutCubic(float U)
{
	const float X = FMath::Clamp(U, 0.0f, 1.0f);
	if (X < 0.5f)
	{
		return 4.0f * X * X * X;
	}
	const float Y = -2.0f * X + 2.0f;
	return 1.0f - Y * Y * Y * 0.5f;
}

// ---------------------------------------------------------------------------------------------
// FMRPrintFollower
// ---------------------------------------------------------------------------------------------

void FMRPrintFollower::Reset(const FTransform& Transform)
{
	Position = Transform.GetLocation();
	Velocity = FVector::ZeroVector;
	Rotation = Transform.GetRotation().GetNormalized();
	Scale = Transform.GetScale3D();
	PreviousTargetPosition = Position;
	PreviousTargetRotation = Rotation;
	Flex = 0.0f;
	FlexVelocity = 0.0f;
	bInitialized = true;
}

FTransform FMRPrintFollower::GetTransform() const
{
	return FTransform(Rotation, Position, Scale);
}

FQuat FMRPrintFollower::ComputeTiltedRotation(const FTransform& Target, const FVector& EyeLocation) const
{
	const FQuat TargetRotation = Target.GetRotation().GetNormalized();
	const FVector Front = TargetRotation.RotateVector(Config.FrontAxisLocal).GetSafeNormal();
	const FVector ToEye = (EyeLocation - Target.GetLocation()).GetSafeNormal();
	if (Front.IsNearlyZero() || ToEye.IsNearlyZero())
	{
		return TargetRotation;
	}

	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Front, ToEye), -1.0f, 1.0f)));
	float Fade = 1.0f;
	if (AngleDegrees > Config.EyeTiltStopDegrees)
	{
		Fade = Config.EyeTiltFadeDegrees > KINDA_SMALL_NUMBER
			? 1.0f - FMath::Clamp((AngleDegrees - Config.EyeTiltStopDegrees) / Config.EyeTiltFadeDegrees, 0.0f, 1.0f)
			: 0.0f;
	}

	const float TiltDegrees = FMath::Min(AngleDegrees * Config.EyeTiltBlend, Config.EyeTiltMaxDegrees) * Fade;
	const FVector Axis = FVector::CrossProduct(Front, ToEye).GetSafeNormal();
	if (TiltDegrees <= KINDA_SMALL_NUMBER || Axis.IsNearlyZero())
	{
		return TargetRotation;
	}
	return (FQuat(Axis, FMath::DegreesToRadians(TiltDegrees)) * TargetRotation).GetNormalized();
}

FTransform FMRPrintFollower::Step(float Dt, const FTransform& Target, const FVector& EyeLocation)
{
	if (!bInitialized)
	{
		Reset(Target);
	}
	if (Dt <= 0.0f)
	{
		return GetTransform();
	}

	const FVector Goal = Target.GetLocation();
	const FQuat GoalRotation = ComputeTiltedRotation(Target, EyeLocation);
	Scale = Target.GetScale3D();

	// Flex is driven by how fast the hand (the target) moves, before any smoothing.
	const float LinearSpeedMS = (Goal - PreviousTargetPosition).Size() / Dt * 0.01f;
	const float AngularSpeedRadS = PreviousTargetRotation.AngularDistance(Target.GetRotation().GetNormalized()) / Dt;
	PreviousTargetPosition = Goal;
	PreviousTargetRotation = Target.GetRotation().GetNormalized();

	if ((Goal - Position).Size() > Config.SnapDistanceCm)
	{
		// Too far to chase (tracking jump): teleport, at rest.
		Position = Goal;
		Velocity = FVector::ZeroVector;
		Rotation = GoalRotation;
	}
	else
	{
		// Exact critically damped step: stable and identical at any frame time.
		const float Omega = MRPrintMotion_CriticalHalfLifeA / FMath::Max(Config.PositionHalfLifeSeconds, 0.001f);
		const FVector J0 = Position - Goal;
		const FVector J1 = Velocity + J0 * Omega;
		const float Decay = FMath::Exp(-Omega * Dt);
		Position = Goal + (J0 + J1 * Dt) * Decay;
		Velocity = (Velocity - J1 * (Omega * Dt)) * Decay;

		// Lag clamp.
		FVector Offset = Position - Goal;
		const float Lag = Offset.Size();
		if (Lag > Config.MaxLagCm)
		{
			Position = Goal + Offset * (Config.MaxLagCm / Lag);
		}

		// No overshoot: a critically damped spring at gap D crosses its goal only if it closes
		// faster than Omega * D. Cap the closing speed there (only bites after the lag clamp).
		Offset = Goal - Position;
		const float Gap = Offset.Size();
		if (Gap > KINDA_SMALL_NUMBER)
		{
			const FVector Toward = Offset / Gap;
			const float Closing = FVector::DotProduct(Velocity, Toward);
			const float MaxClosing = Omega * Gap;
			if (Closing > MaxClosing)
			{
				Velocity -= Toward * (Closing - MaxClosing);
			}
		}

		const float Alpha = 1.0f - FMath::Exp2(-Dt / FMath::Max(Config.RotationHalfLifeSeconds, 0.001f));
		Rotation = FQuat::Slerp(Rotation, GoalRotation, Alpha).GetNormalized();
	}

	// Flex: underdamped spring toward the motion-driven target.
	const float FlexTarget = FMath::Clamp(Config.FlexAngularGain * AngularSpeedRadS + Config.FlexLinearGain * LinearSpeedMS, 0.0f, 1.0f);
	const float K = FMath::Max(Config.FlexStiffness, 0.0f);
	const float C = 2.0f * Config.FlexDampingRatio * FMath::Sqrt(K);
	const int32 Substeps = FMath::Clamp(FMath::CeilToInt(Dt / MRPrintMotion_MaxSubstepSeconds), 1, MRPrintMotion_MaxSubsteps);
	const float H = Dt / Substeps;
	for (int32 Index = 0; Index < Substeps; ++Index)
	{
		FlexVelocity += (K * (FlexTarget - Flex) - C * FlexVelocity) * H;
		Flex += FlexVelocity * H;
	}
	Flex = FMath::Clamp(Flex, -1.0f, 1.0f);

	return GetTransform();
}

FTransform FMRPrintFollower::MakeEdgeGripTarget(const FTransform& GripWorld, float CardWidthCm, float CardHeightCm,
	float ThumbSide, const FMRPrintFollowerConfig& InConfig)
{
	const FVector Up = InConfig.UpAxisLocal.GetSafeNormal();
	const FVector Width = FVector::CrossProduct(Up, InConfig.FrontAxisLocal.GetSafeNormal()).GetSafeNormal();
	// The grip point sits EdgeGripInsetCm above the bottom edge and EdgeGripThumbOffsetFraction of
	// the width toward the thumb; the centre is the opposite way from it.
	const FVector LocalCentre = Up * (CardHeightCm * 0.5f - InConfig.EdgeGripInsetCm)
		- Width * (FMath::Sign(ThumbSide) * InConfig.EdgeGripThumbOffsetFraction * CardWidthCm);
	FTransform Out = GripWorld;
	Out.SetLocation(GripWorld.GetLocation() + GripWorld.GetRotation().RotateVector(LocalCentre));
	return Out;
}

float FMRPrintFollower::ContactShadowAlpha(float HeightCm, const FMRPrintFollowerConfig& InConfig)
{
	if (InConfig.ContactShadowFadeHeightCm <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	return 1.0f - FMath::Clamp(HeightCm / InConfig.ContactShadowFadeHeightCm, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------------------------
// FMRPrintSettle
// ---------------------------------------------------------------------------------------------

float FMRPrintSettle::EvaluateProgress(float U, const FMRPrintSettleConfig& InConfig)
{
	if (U <= 0.0f)
	{
		return 0.0f;
	}
	if (U >= 1.0f)
	{
		return 1.0f;
	}
	const float Peak = 1.0f + FMath::Max(InConfig.OvershootFraction, 0.0f);
	const float A = FMath::Clamp(InConfig.PeakFraction, 0.05f, 0.95f);
	if (U <= A)
	{
		// Ease-out to the peak: zero speed there, so the turn back is soft.
		return Peak * MRPrintMotion::EaseOutCubic(U / A);
	}
	// Smoothstep from the peak back to exactly 1.
	const float X = (U - A) / (1.0f - A);
	return Peak + (1.0f - Peak) * (X * X * (3.0f - 2.0f * X));
}

float FMRPrintSettle::EvaluateDropCm(float U, const FMRPrintSettleConfig& InConfig)
{
	const float X = FMath::Clamp(U, 0.0f, 1.0f);
	return InConfig.DropCm * FMath::Sin(PI * X);
}

float FMRPrintSettle::EvaluateWobbleDegrees(float U, const FMRPrintSettleConfig& InConfig)
{
	const float X = FMath::Clamp(U, 0.0f, 1.0f);
	return InConfig.RotationDegrees * FMath::Sin(2.0f * PI * X) * (1.0f - X) / MRPrintMotion_WobblePeak;
}

void FMRPrintSettle::Start(const FTransform& From, const FTransform& To)
{
	Begin = From;
	End = To;
	Elapsed = 0.0f;
	bActive = true;
	bContactFired = false;
}

FTransform FMRPrintSettle::Evaluate(float Seconds) const
{
	const float U = Config.Seconds > KINDA_SMALL_NUMBER ? Seconds / Config.Seconds : 1.0f;
	if (U >= 1.0f)
	{
		return End;
	}

	const float P = EvaluateProgress(U, Config);
	const FVector Location = FMath::Lerp(Begin.GetLocation(), End.GetLocation(), P)
		- Config.UpAxisWorld.GetSafeNormal() * EvaluateDropCm(U, Config);

	// Rotation overshoots by the same share as position: scale the begin-to-end angle by P.
	const FQuat BeginRotation = Begin.GetRotation().GetNormalized();
	FQuat Delta = (End.GetRotation().GetNormalized() * BeginRotation.Inverse()).GetNormalized();
	if (Delta.W < 0.0f)
	{
		Delta = FQuat(-Delta.X, -Delta.Y, -Delta.Z, -Delta.W);
	}
	FVector Axis;
	float Angle;
	Delta.ToAxisAndAngle(Axis, Angle);
	FQuat Rotation = FQuat(Axis, Angle * P) * BeginRotation;
	Rotation = Rotation * FQuat(Config.RotationAxisLocal.GetSafeNormal(), FMath::DegreesToRadians(EvaluateWobbleDegrees(U, Config)));

	const FVector Scale = FMath::Lerp(Begin.GetScale3D(), End.GetScale3D(), FMath::Min(P, 1.0f));
	return FTransform(Rotation.GetNormalized(), Location, Scale);
}

FMRPrintMotionStep FMRPrintSettle::Step(float Dt)
{
	FMRPrintMotionStep Out;
	if (!bActive)
	{
		Out.Transform = End;
		Out.bFinished = true;
		return Out;
	}

	Elapsed += FMath::Max(Dt, 0.0f);
	if (!bContactFired && Elapsed >= Config.Seconds * 0.5f)
	{
		bContactFired = true;
		Out.bContactNow = true;
	}
	if (Elapsed >= Config.Seconds)
	{
		bActive = false;
		Out.Transform = End;
		Out.bFinished = true;
		return Out;
	}
	Out.Transform = Evaluate(Elapsed);
	return Out;
}

// ---------------------------------------------------------------------------------------------
// FMRPrintFlip
// ---------------------------------------------------------------------------------------------

void FMRPrintFlip::SetFace(bool bFaceUp)
{
	Angle = bFaceUp ? 0.0f : 180.0f;
	StartAngle = EndAngle = Angle;
	bTargetFaceUp = bFaceUp;
	bFrontVisible = bFaceUp;
	bFlipping = false;
	bSwapPending = false;
	Elapsed = Duration = 0.0f;
}

void FMRPrintFlip::StartFlip(bool bToFaceUp)
{
	if (bTargetFaceUp == bToFaceUp && (bFlipping || bFrontVisible == bToFaceUp))
	{
		return;
	}

	StartAngle = Angle;
	EndAngle = bToFaceUp ? 0.0f : 180.0f;
	const float FullSeconds = bToFaceUp ? Config.ToFaceSeconds : Config.ToBackSeconds;
	Duration = FMath::Max(FullSeconds * FMath::Abs(EndAngle - StartAngle) / 180.0f, KINDA_SMALL_NUMBER);
	Elapsed = 0.0f;
	bTargetFaceUp = bToFaceUp;
	bFlipping = true;
	bSwapPending = bFrontVisible != bToFaceUp;
}

float FMRPrintFlip::GetSwapTimeSeconds() const
{
	if (!bFlipping || !bSwapPending || FMath::IsNearlyEqual(StartAngle, EndAngle))
	{
		return -1.0f;
	}
	// EaseOutCubic(U) = F  =>  U = 1 - cbrt(1 - F).
	const float F = FMath::Clamp((90.0f - StartAngle) / (EndAngle - StartAngle), 0.0f, 1.0f);
	return (1.0f - FMath::Pow(1.0f - F, 1.0f / 3.0f)) * Duration;
}

FQuat FMRPrintFlip::AngleToRotation(float AngleDegrees)
{
	return FQuat(FVector::UpVector, FMath::DegreesToRadians(AngleDegrees));
}

FMRPrintFlipStep FMRPrintFlip::Step(float Dt)
{
	FMRPrintFlipStep Out;
	if (!bFlipping)
	{
		Out.AngleDegrees = Angle;
		Out.bFrontVisible = bFrontVisible;
		Out.bFinished = true;
		return Out;
	}

	Elapsed += FMath::Max(Dt, 0.0f);
	const float U = Elapsed / Duration;
	const bool bTimeUp = U >= 1.0f;
	const float CurveAngle = bTimeUp ? EndAngle : StartAngle + (EndAngle - StartAngle) * MRPrintMotion::EaseOutCubic(U);

	if (bSwapPending)
	{
		const bool bCrossed = EndAngle > StartAngle ? CurveAngle >= 90.0f : CurveAngle <= 90.0f;
		if (bCrossed)
		{
			// This frame shows the print exactly edge-on and swaps the face. Even if the time is up,
			// the end angle waits for the next step so the swap is never seen face-on.
			bSwapPending = false;
			bFrontVisible = bTargetFaceUp;
			Angle = 90.0f;
			Out.AngleDegrees = Angle;
			Out.bSwapNow = true;
			Out.bFrontVisible = bFrontVisible;
			Out.bFinished = false;
			return Out;
		}
	}

	Angle = CurveAngle;
	if (bTimeUp)
	{
		Angle = EndAngle;
		bFlipping = false;
	}
	Out.AngleDegrees = Angle;
	Out.bFrontVisible = bFrontVisible;
	Out.bFinished = !bFlipping;
	return Out;
}

// ---------------------------------------------------------------------------------------------
// Arc flights
// ---------------------------------------------------------------------------------------------

FMRPrintArcConfig FMRPrintArcConfig::FlyToHand()
{
	FMRPrintArcConfig Out;
	Out.Seconds = 0.32f;
	Out.ApexLiftCm = 15.0f;
	Out.Ease = EMRPrintEase::OutCubic;
	Out.SpinDegrees = 8.0f;
	return Out;
}

float FMRPrintArcFlight::ApplyEase(EMRPrintEase Ease, float U)
{
	switch (Ease)
	{
	case EMRPrintEase::OutCubic: return MRPrintMotion::EaseOutCubic(U);
	case EMRPrintEase::InOutCubic: return MRPrintMotion::EaseInOutCubic(U);
	default: return FMath::Clamp(U, 0.0f, 1.0f);
	}
}

void FMRPrintArcFlight::Start(const FTransform& From, const FTransform& To)
{
	Begin = From;
	End = To;
	Elapsed = 0.0f;
	bActive = true;
}

FTransform FMRPrintArcFlight::Evaluate(float Seconds) const
{
	const float U = Config.Seconds > KINDA_SMALL_NUMBER ? Seconds / Config.Seconds : 1.0f;
	if (U >= 1.0f)
	{
		return End;
	}
	const float E = ApplyEase(Config.Ease, U);
	const FVector Location = MRPrintMotion_ArcPoint(Begin.GetLocation(), End.GetLocation(), E, Config.ApexLiftCm, Config.UpAxisWorld);
	FQuat Rotation = FQuat::Slerp(Begin.GetRotation().GetNormalized(), End.GetRotation().GetNormalized(), E);
	if (Config.SpinDegrees != 0.0f)
	{
		// About the long (width) axis, out and back so it arrives with no spin.
		Rotation = Rotation * FQuat(FVector::RightVector, FMath::DegreesToRadians(Config.SpinDegrees * FMath::Sin(PI * E)));
	}
	return FTransform(Rotation.GetNormalized(), Location, FMath::Lerp(Begin.GetScale3D(), End.GetScale3D(), E));
}

FMRPrintMotionStep FMRPrintArcFlight::Step(float Dt)
{
	FMRPrintMotionStep Out;
	if (!bActive)
	{
		Out.Transform = End;
		Out.bFinished = true;
		return Out;
	}
	Elapsed += FMath::Max(Dt, 0.0f);
	if (Elapsed >= Config.Seconds)
	{
		bActive = false;
		Out.Transform = End;
		Out.bContactNow = true;
		Out.bFinished = true;
		return Out;
	}
	Out.Transform = Evaluate(Elapsed);
	return Out;
}

FMRPrintReturnConfig FMRPrintReturnConfig::Album()
{
	FMRPrintReturnConfig Out;
	Out.ArcSeconds = 0.6f;
	Out.AboveSlotCm = 3.0f;
	Out.DropSeconds = 0.15f;
	Out.LandSwingDegrees = 0.0f;
	return Out;
}

void FMRPrintReturnFlight::Start(const FTransform& From, const FTransform& Home)
{
	Begin = From;
	HomeTransform = Home;
	Elapsed = 0.0f;
	bActive = true;
}

float FMRPrintReturnFlight::GetTotalSeconds() const
{
	return FMath::Max(Config.ArcSeconds, 0.0f) + FMath::Max(Config.DropSeconds, 0.0f);
}

FTransform FMRPrintReturnFlight::Evaluate(float Seconds) const
{
	if (Seconds >= GetTotalSeconds())
	{
		return HomeTransform;
	}

	const FVector Up = Config.UpAxisWorld.GetSafeNormal();
	const FVector Above = HomeTransform.GetLocation() + Up * Config.AboveSlotCm;
	if (Seconds < Config.ArcSeconds)
	{
		const float E = MRPrintMotion::EaseInOutCubic(Seconds / Config.ArcSeconds);
		const FVector Location = MRPrintMotion_ArcPoint(Begin.GetLocation(), Above, E, Config.ApexLiftCm, Up);
		const FQuat Rotation = FQuat::Slerp(Begin.GetRotation().GetNormalized(), HomeTransform.GetRotation().GetNormalized(), E);
		return FTransform(Rotation.GetNormalized(), Location, FMath::Lerp(Begin.GetScale3D(), HomeTransform.GetScale3D(), E));
	}

	const float E = Config.DropSeconds > KINDA_SMALL_NUMBER ? MRPrintMotion::EaseInOutCubic((Seconds - Config.ArcSeconds) / Config.DropSeconds) : 1.0f;
	FTransform Out = HomeTransform;
	Out.SetLocation(FMath::Lerp(Above, HomeTransform.GetLocation(), E));
	return Out;
}

FMRPrintMotionStep FMRPrintReturnFlight::Step(float Dt)
{
	FMRPrintMotionStep Out;
	if (!bActive)
	{
		Out.Transform = HomeTransform;
		Out.bFinished = true;
		return Out;
	}
	Elapsed += FMath::Max(Dt, 0.0f);
	if (Elapsed >= GetTotalSeconds())
	{
		bActive = false;
		Out.Transform = HomeTransform;
		Out.bContactNow = true;
		Out.bFinished = true;
		return Out;
	}
	Out.Transform = Evaluate(Elapsed);
	return Out;
}

// ---------------------------------------------------------------------------------------------
// FMRPrintHangSway
// ---------------------------------------------------------------------------------------------

void FMRPrintHangSway::Init(int32 PrintSeed, int32 InLineSeed)
{
	FRandomStream Random(PrintSeed);
	PeriodSeconds = FMath::Max(Random.FRandRange(Config.PeriodMinSeconds, Config.PeriodMaxSeconds), 0.1f);
	PitchAmplitude = Random.FRandRange(Config.PitchAmplitudeMinDegrees, Config.PitchAmplitudeMaxDegrees);
	YawAmplitude = Random.FRandRange(Config.YawAmplitudeMinDegrees, Config.YawAmplitudeMaxDegrees);
	PitchPhase = Random.FRandRange(0.0f, 2.0f * PI);
	YawPhase = Random.FRandRange(0.0f, 2.0f * PI);
	LineSeed = InLineSeed;
	ResetSwing();
}

void FMRPrintHangSway::ResetSwing()
{
	SwingAngle = 0.0f;
	SwingVelocity = 0.0f;
}

void FMRPrintHangSway::AddSwing(float Degrees)
{
	// A velocity kick sized so a pendulum at rest swings out to Degrees and back (no pop).
	const float Omega0 = 2.0f * PI / FMath::Max(Config.SwingPeriodSeconds, 0.1f);
	const float Decay = -FMath::Loge(MRPrintMotion_SettleResidual) / FMath::Max(Config.ImpulseSettleSeconds, 0.05f);
	float PeakPerVelocity;
	if (Decay < Omega0)
	{
		const float OmegaD = FMath::Sqrt(Omega0 * Omega0 - Decay * Decay);
		const float PeakTime = FMath::Atan2(OmegaD, Decay) / OmegaD;
		PeakPerVelocity = FMath::Exp(-Decay * PeakTime) * FMath::Sin(OmegaD * PeakTime) / OmegaD;
	}
	else
	{
		// Over- or critically damped: treat as critical, peak at 1 / Decay.
		PeakPerVelocity = FMath::Exp(-1.0f) / Decay;
	}
	SwingVelocity += Degrees / FMath::Max(PeakPerVelocity, KINDA_SMALL_NUMBER);
}

float FMRPrintHangSway::GustGainAt(double TimeSeconds, float AlongLineCm, int32 InLineSeed, const FMRPrintHangSwayConfig& InConfig)
{
	const double LocalTime = TimeSeconds - static_cast<double>(AlongLineCm) / FMath::Max(InConfig.WindSpeedCmS, 1.0f);
	const double Mean = FMath::Max(0.5 * (InConfig.GustIntervalMinSeconds + InConfig.GustIntervalMaxSeconds), 0.1);
	// Start k = k Mean + jitter, jitter within a quarter of the range each way, so two starts are
	// GustIntervalMin..Max apart.
	const double JitterHalf = 0.25 * FMath::Max(InConfig.GustIntervalMaxSeconds - InConfig.GustIntervalMinSeconds, 0.0f);
	const double GustSeconds = FMath::Max(InConfig.GustSeconds, 0.01f);
	const int64 Center = static_cast<int64>(FMath::FloorToDouble(LocalTime / Mean));

	float Gain = 1.0f;
	for (int64 Index = Center - 1; Index <= Center + 1; ++Index)
	{
		const double Start = Index * Mean + JitterHalf * (2.0 * MRPrintMotion_Hash01(Index, InLineSeed) - 1.0);
		const double X = LocalTime - Start;
		if (X >= 0.0 && X < GustSeconds)
		{
			const float S = FMath::Sin(static_cast<float>(PI * X / GustSeconds));
			Gain = FMath::Max(Gain, 1.0f + (InConfig.GustGain - 1.0f) * S * S);
		}
	}
	return Gain;
}

FMRPrintHangPose FMRPrintHangSway::Step(float Dt, double TimeSeconds, float AlongLineCm)
{
	const float Cap = FMath::Clamp(Config.MaxDegrees, 0.0f, MRPrintMotion_HangCapDegrees);
	const float Omega0 = 2.0f * PI / PeriodSeconds;

	// Kicked pendulum: damped spring, sub-stepped so a hitch cannot blow it up.
	if (Dt > 0.0f)
	{
		const float SwingOmega = 2.0f * PI / FMath::Max(Config.SwingPeriodSeconds, 0.1f);
		const float Decay = -FMath::Loge(MRPrintMotion_SettleResidual) / FMath::Max(Config.ImpulseSettleSeconds, 0.05f);
		const int32 Substeps = FMath::Clamp(FMath::CeilToInt(Dt / MRPrintMotion_MaxSubstepSeconds), 1, MRPrintMotion_MaxSubsteps);
		const float H = Dt / Substeps;
		for (int32 Index = 0; Index < Substeps; ++Index)
		{
			SwingVelocity += (-SwingOmega * SwingOmega * SwingAngle - 2.0f * Decay * SwingVelocity) * H;
			SwingAngle += SwingVelocity * H;
			if (FMath::Abs(SwingAngle) > Cap)
			{
				SwingAngle = FMath::Sign(SwingAngle) * Cap;
				if (SwingVelocity * SwingAngle > 0.0f)
				{
					SwingVelocity = 0.0f;
				}
			}
		}
	}

	// Wind: phase taken at the local time, so it travels along the line at WindSpeedCmS.
	const double LocalTime = TimeSeconds - static_cast<double>(AlongLineCm) / FMath::Max(Config.WindSpeedCmS, 1.0f);
	const float Gain = GustGainAt(TimeSeconds, AlongLineCm, LineSeed, Config) * WindScale;
	const float PitchWave = static_cast<float>(FMath::Sin(Omega0 * LocalTime + PitchPhase));
	const float YawWave = static_cast<float>(FMath::Sin(Omega0 / MRPrintMotion_YawPeriodRatio * LocalTime + YawPhase));

	FMRPrintHangPose Pose;
	Pose.PitchDegrees = PitchAmplitude * Gain * PitchWave + SwingAngle;
	Pose.YawDegrees = YawAmplitude * Gain * YawWave;

	const float Magnitude = Pose.GetMagnitudeDegrees();
	if (Magnitude > Cap && Magnitude > KINDA_SMALL_NUMBER)
	{
		const float Shrink = Cap / Magnitude;
		Pose.PitchDegrees *= Shrink;
		Pose.YawDegrees *= Shrink;
	}
	return Pose;
}

FTransform FMRPrintHangSway::ApplyPose(const FTransform& Home, float HalfHeightCm, const FMRPrintHangPose& Pose)
{
	const FQuat HomeRotation = Home.GetRotation().GetNormalized();
	const FVector TopEdgeLocal(0.0f, 0.0f, HalfHeightCm);
	const FVector Pivot = Home.GetLocation() + HomeRotation.RotateVector(TopEdgeLocal);
	// FRotator(Pitch, Yaw, Roll): pitch about the width axis, yaw about the vertical axis.
	const FQuat Rotation = (HomeRotation * FRotator(Pose.PitchDegrees, Pose.YawDegrees, 0.0f).Quaternion()).GetNormalized();
	return FTransform(Rotation, Pivot - Rotation.RotateVector(TopEdgeLocal), Home.GetScale3D());
}

// ---------------------------------------------------------------------------------------------
// FMRPrintHover
// ---------------------------------------------------------------------------------------------

float FMRPrintHover::Step(float Dt, bool bHovered)
{
	const float Rate = Config.Seconds > KINDA_SMALL_NUMBER ? FMath::Max(Dt, 0.0f) / Config.Seconds : 1.0f;
	Linear = FMath::Clamp(Linear + (bHovered ? Rate : -Rate), 0.0f, 1.0f);
	Amount = MRPrintMotion::EaseInOutCubic(Linear);
	return Amount;
}

float FMRPrintHover::GetLiftCm() const
{
	return Amount * Config.LiftCm;
}

float FMRPrintHover::GetScale() const
{
	return 1.0f + Amount * Config.ScaleFraction;
}
