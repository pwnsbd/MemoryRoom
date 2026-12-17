// Fill out your copyright notice in the Description page of Project Settings.

#include "Layout/MemoryRoomSpiralLayout.h"

FVector FMemoryRoomSpiralLayout::EvaluateLocalPosition(const FMemoryRoomSpiralSettings& InSettings, float PathOffset)
{
	const float TaperHeight = FMath::Max(InSettings.TaperHeight, 1.0f);
	const float RisePerUnit = FMath::Max(InSettings.RisePerUnit, 0.0f);

	const float HeightOffset = PathOffset * RisePerUnit;
	const float TaperAlpha = FMath::Clamp(HeightOffset / TaperHeight, 0.0f, 1.0f);
	const float CurrentRadius = FMath::Lerp(InSettings.BaseRadius, InSettings.TopRadius, TaperAlpha);
	const float AngleDegrees = PathOffset * InSettings.DegreesPerUnit;

	const FVector RingOffset = FVector(CurrentRadius, 0.0f, 0.0f).RotateAngleAxis(AngleDegrees, FVector::UpVector);
	return FVector(RingOffset.X, RingOffset.Y, HeightOffset);
}

void FMemoryRoomSpiralLayout::BuildPathOffsets(const FMemoryRoomSpiralSettings& InSettings, const TArray<float>& PhotoWidthsCm, TArray<float>& OutOffsets, float& OutMaxNudgeCm)
{
	OutMaxNudgeCm = 0.0f;
	const int32 Count = PhotoWidthsCm.Num();
	OutOffsets.SetNumUninitialized(Count);
	if (Count <= 0)
	{
		return;
	}

	const float EdgeGap = FMath::Max(InSettings.EdgeGapCm, 0.0f);
	const int32 Lookback = FMath::Clamp(InSettings.OverlapLookback, 0, 24);

	// Convert a centre-to-centre distance into path units at this point on the spiral. Arc
	// length per unit is roughly constant here (rise + circumference), so one division is
	// enough - no iterative solve.
	auto PathUnitsForDistance = [&InSettings](float PathOffset, float WorldDistance) -> float
	{
		const float Epsilon = 0.25f;
		const float ArcPerUnit = FMath::Max(
			FVector::Distance(EvaluateLocalPosition(InSettings, PathOffset), EvaluateLocalPosition(InSettings, PathOffset + Epsilon)) / Epsilon,
			1.0f);
		return WorldDistance / ArcPerUnit;
	};

	OutOffsets[0] = 0.0f;
	for (int32 Index = 1; Index < Count; ++Index)
	{
		const float PrevOffset = OutOffsets[Index - 1];
		const float RequiredCentreDistance = (PhotoWidthsCm[Index - 1] + PhotoWidthsCm[Index]) * 0.5f + EdgeGap;
		float Offset = PrevOffset + FMath::Max(PathUnitsForDistance(PrevOffset, RequiredCentreDistance), 0.05f);

		// Nudge forward if the new photo's centre lands too close to any recent one - this is
		// what stops a wide photo clipping into one a turn below it.
		const int32 First = FMath::Max(0, Index - Lookback);
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			const FVector Candidate = EvaluateLocalPosition(InSettings, Offset);
			float DeepestOverlap = 0.0f;
			for (int32 Prev = First; Prev < Index; ++Prev)
			{
				const float MinCentre = (PhotoWidthsCm[Prev] + PhotoWidthsCm[Index]) * 0.5f * 0.9f;
				const float Actual = FVector::Distance(Candidate, EvaluateLocalPosition(InSettings, OutOffsets[Prev]));
				DeepestOverlap = FMath::Max(DeepestOverlap, MinCentre - Actual);
			}
			if (DeepestOverlap <= 1.0f)
			{
				break;
			}
			Offset += PathUnitsForDistance(Offset, DeepestOverlap);
			OutMaxNudgeCm = FMath::Max(OutMaxNudgeCm, DeepestOverlap);
		}

		OutOffsets[Index] = Offset;
	}
}

void FMemoryRoomSpiralLayout::EvaluateViewingWindow(const FMemoryRoomSpiralSettings& InSettings, float PathIndex, FMemoryRoomLayoutSlot& InOutSlot)
{
	const float BottomEdge = -FMath::Max(static_cast<float>(InSettings.BottomMargin), 0.0f);
	const float TopEdge = FMath::Max(static_cast<float>(InSettings.WindowCount), 1.0f);

	InOutSlot.Opacity = 0.0f;
	InOutSlot.ScaleMultiplier = 1.0f;
	InOutSlot.BlurAmount = 0.0f;
	InOutSlot.bVisible = false;
	InOutSlot.bInteractive = false;

	if (PathIndex < BottomEdge - 1.5f || PathIndex > TopEdge + 0.5f)
	{
		return;
	}

	float Opacity = 1.0f;
	float ScaleMultiplier = 1.0f;
	float BlurAmount = 0.0f;

	// Ease in over the bottom couple of slots so photos do not pop at the lower edge.
	if (PathIndex < BottomEdge + 2.0f)
	{
		const float Alpha = FMath::Clamp((PathIndex - BottomEdge) / 2.0f, 0.0f, 1.0f);
		Opacity *= Alpha;
		ScaleMultiplier = FMath::Lerp(0.85f, 1.0f, Alpha);
	}

	// The last FadeTopCount slots taper and blur into the thread.
	const float FadeStart = TopEdge - FMath::Max(static_cast<float>(InSettings.FadeTopCount), 1.0f);
	if (PathIndex > FadeStart)
	{
		const float Alpha = FMath::Clamp((PathIndex - FadeStart) / FMath::Max(TopEdge - FadeStart, 1.0f), 0.0f, 1.0f);
		Opacity *= FMath::Lerp(1.0f, 0.12f, Alpha);
		ScaleMultiplier = FMath::Min(ScaleMultiplier, FMath::Lerp(1.0f, 0.68f, Alpha));
		BlurAmount = FMath::Lerp(0.0f, FMath::Max(InSettings.TopMaxBlur, 1.0f), Alpha);
	}

	InOutSlot.Opacity = FMath::Clamp(Opacity, 0.0f, 1.0f);
	InOutSlot.ScaleMultiplier = ScaleMultiplier;
	InOutSlot.BlurAmount = FMath::Max(BlurAmount, 0.0f);
	InOutSlot.bVisible = InOutSlot.Opacity > KINDA_SMALL_NUMBER;
	InOutSlot.bInteractive = InOutSlot.bVisible && InOutSlot.Opacity > 0.2f && PathIndex < FadeStart;
}

int32 FMemoryRoomSpiralLayout::FirstOffsetAtLeast(const TArray<float>& InOffsets, float Target)
{
	int32 Low = 0;
	int32 High = InOffsets.Num();
	while (Low < High)
	{
		const int32 Mid = (Low + High) / 2;
		if (InOffsets[Mid] < Target)
		{
			Low = Mid + 1;
		}
		else
		{
			High = Mid;
		}
	}
	return Low;
}

void FMemoryRoomSpiralLayout::Rebuild(const TArray<float>& PhotoWidthsCm)
{
	float MaxNudgeCm = 0.0f;
	BuildPathOffsets(Settings, PhotoWidthsCm, Offsets, MaxNudgeCm);
}

bool FMemoryRoomSpiralLayout::EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const
{
	const float PathOffset = Offsets.IsValidIndex(PhotoIndex) ? Offsets[PhotoIndex] : static_cast<float>(PhotoIndex);
	const float PathIndex = PathOffset + Scroll;
	EvaluateViewingWindow(Settings, PathIndex, OutSlot);

	OutSlot.Location = EvaluateLocalPosition(Settings, PathIndex);
	// Face the spiral's axis, upright.
	FVector ToAxis = -OutSlot.Location;
	ToAxis.Z = 0.0f;
	OutSlot.Rotation = ToAxis.IsNearlyZero() ? FRotator::ZeroRotator : FRotator(0.0f, ToAxis.Rotation().Yaw, 0.0f);
	return OutSlot.bVisible;
}

void FMemoryRoomSpiralLayout::GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const
{
	const int32 Total = Offsets.Num();
	if (Total <= 0)
	{
		OutFirst = 0;
		OutLast = -1;
		return;
	}

	// The layout pass looks a little wider than the fade window (at least four slots up), so
	// photos are already assigned before they fade in.
	const float BottomEdge = -FMath::Max(static_cast<float>(Settings.BottomMargin), 0.0f);
	const float TopEdge = FMath::Max(static_cast<float>(Settings.WindowCount), 4.0f);
	OutFirst = FMath::Clamp(FirstOffsetAtLeast(Offsets, BottomEdge - Scroll), 0, Total - 1);
	OutLast = FMath::Clamp(FirstOffsetAtLeast(Offsets, TopEdge - Scroll) - 1, 0, Total - 1);
}

void FMemoryRoomSpiralLayout::GetScrollLimits(float& OutMin, float& OutMax) const
{
	// Photo i sits at Offsets[i] + Scroll. Allow scrolling from photo 0 at the bottom of the
	// band to the last photo just past it.
	OutMin = Offsets.Num() > 0 ? -Offsets.Last() - 3.0f : 0.0f;
	OutMax = static_cast<float>(FMath::Clamp(Settings.BottomMargin, 0, 20)) + 3.0f;
}
