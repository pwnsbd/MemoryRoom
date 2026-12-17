// Fill out your copyright notice in the Description page of Project Settings.

#include "Interaction/MemoryRoomThrowView.h"

namespace
{
	constexpr double MRThrowView_MinHorizontalCmS = 1.0;

	FVector MRThrowView_Horizontal(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}
}

FMRThrowViewTarget MemoryRoomThrowView::ComputeViewTarget(const FVector& HeadLocation, const FVector& HeadForward,
	const FVector& ReleaseLocation, const FVector& VelocityCmS, float PrintAspect, const FMRThrowViewConfig& Config)
{
	FMRThrowViewTarget Out;

	const FVector HorizontalVelocity = MRThrowView_Horizontal(VelocityCmS);
	const double HorizontalSpeed = HorizontalVelocity.Size();
	FVector Direction = HorizontalVelocity.GetSafeNormal();
	if (HorizontalSpeed < MRThrowView_MinHorizontalCmS || Direction.IsNearlyZero())
	{
		Direction = MRThrowView_Horizontal(ReleaseLocation - HeadLocation).GetSafeNormal();
	}
	if (Direction.IsNearlyZero())
	{
		Direction = MRThrowView_Horizontal(HeadForward).GetSafeNormal();
	}
	if (Direction.IsNearlyZero())
	{
		Direction = FVector::ForwardVector;
	}

	double ElevationDeg = 0.0;
	if (HorizontalSpeed >= MRThrowView_MinHorizontalCmS)
	{
		ElevationDeg = FMath::RadiansToDegrees(FMath::Atan2(VelocityCmS.Z, HorizontalSpeed));
	}
	ElevationDeg = FMath::Clamp(ElevationDeg, -static_cast<double>(Config.MaxElevationDeg), static_cast<double>(Config.MaxElevationDeg));

	const double Distance = Config.DistanceCm;
	Out.Location = HeadLocation + Direction * Distance
		+ FVector::UpVector * (Distance * FMath::Tan(FMath::DegreesToRadians(ElevationDeg)));
	Out.ThrowDirection = Direction;
	Out.ElevationDeg = static_cast<float>(ElevationDeg);

	// Front toward the head; MakeFromXZ keeps Z as close to world up as it can (upright, tilted only by the
	// vertical angle, at most MaxElevationDeg).
	Out.FacingDirection = (HeadLocation - Out.Location).GetSafeNormal();
	Out.Rotation = FRotationMatrix::MakeFromXZ(Out.FacingDirection, FVector::UpVector).ToQuat();

	Out.PrintWidthCm = Config.PrintWidthCm;
	Out.PrintHeightCm = Config.PrintWidthCm / FMath::Max(PrintAspect, 0.01f);
	return Out;
}

float MemoryRoomThrowView::ScaleForSheetWidth(float SheetWidthLocal, const FMRThrowViewConfig& Config)
{
	return SheetWidthLocal > KINDA_SMALL_NUMBER ? Config.PrintWidthCm / SheetWidthLocal : 1.f;
}

float MemoryRoomThrowView::EaseOut(float Alpha01)
{
	const float T = 1.f - FMath::Clamp(Alpha01, 0.f, 1.f);
	return 1.f - T * T * T;
}

FVector MemoryRoomThrowView::EvaluateFlightLocation(const FVector& Start, const FVector& Target, const FVector& StartVelocityCmS,
	float Alpha01, const FMRThrowViewConfig& Config)
{
	const double T = FMath::Clamp(static_cast<double>(Alpha01), 0.0, 1.0);
	FVector StartTangent = StartVelocityCmS * Config.FlightSeconds;
	const double MaxTangent = FVector::Dist(Start, Target) * Config.MaxStartTangentRatio;
	if (StartTangent.Size() > MaxTangent)
	{
		StartTangent = StartTangent.GetSafeNormal() * MaxTangent;
	}
	// Cubic Hermite with a zero end tangent: leaves along the throw, arrives at rest.
	const double T2 = T * T;
	const double T3 = T2 * T;
	const double H00 = 2.0 * T3 - 3.0 * T2 + 1.0;
	const double H10 = T3 - 2.0 * T2 + T;
	const double H01 = -2.0 * T3 + 3.0 * T2;
	return Start * H00 + StartTangent * H10 + Target * H01;
}
