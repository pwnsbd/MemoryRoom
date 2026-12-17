// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Layout/MemoryRoomLayout.h"

// The meadow's spiral, as plain numbers. Filled from AMemoryRoomManager's Gallery* settings.
struct FMemoryRoomSpiralSettings
{
	// Shape: one path unit turns this many degrees and rises this many centimetres. The
	// radius tapers from BaseRadius to TopRadius over TaperHeight.
	float DegreesPerUnit = 24.0f;
	float RisePerUnit = 34.0f;
	float BaseRadius = 620.0f;
	float TopRadius = 380.0f;
	float TaperHeight = 1400.0f;

	// Spacing: gap between neighbouring photo edges, and how many earlier photos a new one
	// is checked against so a wide photo never clips into the turn below it.
	float EdgeGapCm = 40.0f;
	int32 OverlapLookback = 10;

	// Viewing window, in path units relative to the viewer.
	int32 WindowCount = 44;
	int32 BottomMargin = 3;
	int32 FadeTopCount = 12;
	float TopMaxBlur = 1.0f;
};

/**
 * The meadow's photo spiral. Pure arithmetic lifted out of AMemoryRoomManager with no change
 * in behaviour: photo i rests at path offset Offsets[i], and sits at Offsets[i] + Scroll.
 *
 * Positions are relative to the spiral's centre at photo height; the manager adds the
 * centre (the room anchor or the viewer) and the photo height.
 */
class MEMORYROOM_API FMemoryRoomSpiralLayout : public IMemoryRoomLayout
{
public:
	FMemoryRoomSpiralSettings Settings;

	// --- Stateless helpers, shared with the manager ---

	// Point on the spiral at a path offset, relative to its centre at photo height.
	static FVector EvaluateLocalPosition(const FMemoryRoomSpiralSettings& InSettings, float PathOffset);

	// Cumulative path offset per photo, spaced by each photo's real width. Monotonically
	// increasing. OutMaxNudgeCm reports the largest overlap correction, for the log.
	static void BuildPathOffsets(const FMemoryRoomSpiralSettings& InSettings, const TArray<float>& PhotoWidthsCm, TArray<float>& OutOffsets, float& OutMaxNudgeCm);

	// Fade, shrink and blur for a photo at PathIndex = Offsets[i] + Scroll.
	static void EvaluateViewingWindow(const FMemoryRoomSpiralSettings& InSettings, float PathIndex, FMemoryRoomLayoutSlot& InOutSlot);

	// First index whose offset is at least Target (binary search; Offsets is increasing).
	static int32 FirstOffsetAtLeast(const TArray<float>& Offsets, float Target);

	// --- IMemoryRoomLayout ---
	virtual const TCHAR* GetLayoutName() const override { return TEXT("Spiral"); }
	virtual void Rebuild(const TArray<float>& PhotoWidthsCm) override;
	virtual int32 Num() const override { return Offsets.Num(); }
	virtual bool EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const override;
	virtual void GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const override;
	virtual void GetScrollLimits(float& OutMin, float& OutMax) const override;

	const TArray<float>& GetOffsets() const { return Offsets; }

private:
	TArray<float> Offsets;
};
