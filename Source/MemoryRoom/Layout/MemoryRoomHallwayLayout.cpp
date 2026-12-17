// Fill out your copyright notice in the Description page of Project Settings.

#include "Layout/MemoryRoomHallwayLayout.h"

void FMemoryRoomHallwayLayout::Rebuild(const TArray<float>& PhotoWidthsCm)
{
	const int32 Count = PhotoWidthsCm.Num();
	Distances.SetNumUninitialized(Count);

	const float Gap = FMath::Max(Settings.FrameGapCm, 0.0f);
	const float First = FMath::Max(Settings.FirstFrameDistanceCm, 0.0f);

	// Each wall keeps its own running edge. A frame's centre sits half its width past the
	// edge, and the edge moves on by the full width plus the gap.
	float WallEdge[2] = { First, First };
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Wall = IsOnLeftWall(Index) ? 0 : 1;
		const float Width = FMath::Max(PhotoWidthsCm[Index], 1.0f);
		// The first frame on each wall is centred on the first-frame spot rather than starting
		// at it, so pair 0 lines up across the hall.
		const float Centre = (Index < 2) ? First : WallEdge[Wall] + Width * 0.5f;
		Distances[Index] = Centre;
		WallEdge[Wall] = Centre + Width * 0.5f + Gap;
	}
}

float FMemoryRoomHallwayLayout::ComputeOpacity(float DistanceAhead) const
{
	const float NearHide = FMath::Max(Settings.NearHideCm, 0.0f);
	const float NearFadeEnd = FMath::Max(Settings.NearFadeEndCm, NearHide + 1.0f);
	const float VisibleLength = FMath::Max(Settings.VisibleLengthCm, NearFadeEnd + 1.0f);
	const float FarFadeStart = VisibleLength - FMath::Clamp(Settings.FarFadeLengthCm, 0.0f, VisibleLength - NearFadeEnd);

	if (DistanceAhead <= NearHide || DistanceAhead >= VisibleLength)
	{
		return 0.0f;
	}

	float Opacity = 1.0f;
	if (DistanceAhead < NearFadeEnd)
	{
		// Smoothstep, so a frame leaving past the viewer fades without a visible edge.
		Opacity *= FMath::SmoothStep(NearHide, NearFadeEnd, DistanceAhead);
	}
	if (DistanceAhead > FarFadeStart)
	{
		Opacity *= 1.0f - FMath::SmoothStep(FarFadeStart, VisibleLength, DistanceAhead);
	}
	return FMath::Clamp(Opacity, 0.0f, 1.0f);
}

bool FMemoryRoomHallwayLayout::EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const
{
	OutSlot = FMemoryRoomLayoutSlot();
	if (!Distances.IsValidIndex(PhotoIndex))
	{
		return false;
	}

	const float DistanceAhead = Distances[PhotoIndex] - Scroll;
	const bool bLeft = IsOnLeftWall(PhotoIndex);
	const float Side = bLeft ? -1.0f : 1.0f;

	// X runs down the hall, Y is right. A left-wall frame faces +Y (into the hall), turned a
	// little back toward the viewer at the near end (-X); the right wall mirrors it.
	OutSlot.Location = FVector(DistanceAhead, Side * FMath::Max(Settings.WallHalfWidthCm, 50.0f), FMath::Max(Settings.FrameCenterHeightCm, 0.0f));
	const float FacingYaw = bLeft ? 90.0f : -90.0f;
	const float ToeIn = FMath::Clamp(Settings.ToeInDegrees, 0.0f, 45.0f);
	OutSlot.Rotation = FRotator(0.0f, FacingYaw + (bLeft ? ToeIn : -ToeIn), 0.0f);

	OutSlot.Opacity = ComputeOpacity(DistanceAhead);
	OutSlot.ScaleMultiplier = 1.0f;
	OutSlot.BlurAmount = 0.0f;
	OutSlot.bVisible = OutSlot.Opacity > KINDA_SMALL_NUMBER;
	// Only frames that are fully in and not about to leave can be picked.
	OutSlot.bInteractive = OutSlot.bVisible && OutSlot.Opacity > 0.6f;
	return OutSlot.bVisible;
}

void FMemoryRoomHallwayLayout::GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const
{
	OutFirst = 0;
	OutLast = -1;
	const int32 Total = Distances.Num();
	if (Total <= 0)
	{
		return;
	}

	const float Low = Scroll + FMath::Max(Settings.NearHideCm, 0.0f);
	const float High = Scroll + FMath::Max(Settings.VisibleLengthCm, 1.0f);

	// The two walls interleave, so the list is only nearly sorted: photo i+2 is always past
	// photo i, but i+1 may sit a little behind i. A binary search on pairs finds the start,
	// then the window is walked from there. Both ends are widened by one so a frame on the
	// other wall is never missed.
	int32 LowPair = 0;
	int32 HighPair = (Total + 1) / 2;
	while (LowPair < HighPair)
	{
		const int32 MidPair = (LowPair + HighPair) / 2;
		const int32 A = MidPair * 2;
		const int32 B = FMath::Min(A + 1, Total - 1);
		if (FMath::Max(Distances[A], Distances[B]) < Low)
		{
			LowPair = MidPair + 1;
		}
		else
		{
			HighPair = MidPair;
		}
	}

	OutFirst = FMath::Clamp(LowPair * 2 - 1, 0, Total - 1);
	int32 Last = OutFirst;
	for (int32 Index = OutFirst; Index < Total; ++Index)
	{
		if (Distances[Index] <= High)
		{
			Last = Index;
		}
		else if (Index > OutFirst + 1 && Distances[Index - 1] > High)
		{
			// Both walls are past the far end now.
			break;
		}
	}
	OutLast = FMath::Clamp(Last + 1, OutFirst, Total - 1);
}

void FMemoryRoomHallwayLayout::GetScrollLimits(float& OutMin, float& OutMax) const
{
	OutMin = 0.0f;
	OutMax = GetScrollForStop(GetStopCount() - 1);
}

int32 FMemoryRoomHallwayLayout::GetStopCount() const
{
	return FMath::Max((Distances.Num() + 1) / 2, 1);
}

float FMemoryRoomHallwayLayout::GetScrollForStop(int32 StopIndex) const
{
	const int32 Total = Distances.Num();
	if (Total <= 0)
	{
		return 0.0f;
	}
	const int32 Stop = FMath::Clamp(StopIndex, 0, GetStopCount() - 1);
	const int32 A = Stop * 2;
	const int32 B = FMath::Min(A + 1, Total - 1);
	// Bring the nearer of the pair to the first-frame spot.
	const float PairDistance = FMath::Min(Distances[A], Distances[B]);
	return FMath::Max(PairDistance - FMath::Max(Settings.FirstFrameDistanceCm, 0.0f), 0.0f);
}

int32 FMemoryRoomHallwayLayout::FindNearestStop(float Scroll) const
{
	const int32 Count = GetStopCount();
	int32 Best = 0;
	float BestError = TNumericLimits<float>::Max();
	// Stops are increasing, so stop at the first one that gets worse.
	for (int32 Stop = 0; Stop < Count; ++Stop)
	{
		const float Error = FMath::Abs(GetScrollForStop(Stop) - Scroll);
		if (Error < BestError)
		{
			BestError = Error;
			Best = Stop;
		}
		else
		{
			break;
		}
	}
	return Best;
}
