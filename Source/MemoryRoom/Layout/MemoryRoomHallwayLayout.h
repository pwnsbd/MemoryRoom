// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Layout/MemoryRoomLayout.h"

// The infinity hallway's numbers. Centimetres unless named otherwise. All of these are first
// guesses for seated use and are meant to be tuned in the headset.
struct FMemoryRoomHallwaySettings
{
	// Distance from the centre line to each wall. 2.4 m keeps the walls well outside arm's
	// reach and the frames at a comfortable angle.
	float WallHalfWidthCm = 240.0f;

	// Height of each frame's centre above the hallway floor. Seated eye height is around
	// 115-125 cm; a little above it reads as a gallery hang.
	float FrameCenterHeightCm = 135.0f;

	// Gap between neighbouring frames on the same wall.
	float FrameGapCm = 70.0f;

	// Where the first pair of frames rests, ahead of the viewer.
	float FirstFrameDistanceCm = 230.0f;

	// Frames turn this far from flat-on-the-wall toward the viewer, so the near ones are not
	// seen edge-on.
	float ToeInDegrees = 12.0f;

	// Near fade: a frame closer than NearFadeEndCm starts fading, and is gone at
	// NearHideCm. This keeps moving frames out of the edge of view, where motion is felt most.
	float NearHideCm = 90.0f;
	float NearFadeEndCm = 190.0f;

	// Far fade: frames melt into the glow at the end of the hall.
	float VisibleLengthCm = 2200.0f;
	float FarFadeLengthCm = 700.0f;
};

/**
 * The infinity hallway: frames hang on both walls of a long straight hall, the viewer stays
 * still at the near end, and scrolling slides the frames along the walls.
 *
 * Scroll is in centimetres along the hall. Photo i rests at distance Distances[i] from the
 * viewer when Scroll is 0, and at Distances[i] - Scroll otherwise. Even photos hang on the
 * left wall, odd photos on the right, each wall packed by the photos' real widths.
 *
 * Movement rules live in the manager (one eased step per pull, no auto-scroll); this class
 * only says where things are and where the steps land.
 */
class MEMORYROOM_API FMemoryRoomHallwayLayout : public IMemoryRoomLayout
{
public:
	FMemoryRoomHallwaySettings Settings;

	// --- IMemoryRoomLayout ---
	virtual const TCHAR* GetLayoutName() const override { return TEXT("Hallway"); }
	virtual void Rebuild(const TArray<float>& PhotoWidthsCm) override;
	virtual int32 Num() const override { return Distances.Num(); }
	virtual bool EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const override;
	virtual void GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const override;
	virtual void GetScrollLimits(float& OutMin, float& OutMax) const override;

	// --- Steps ---
	// A step brings the next pair of frames to the first-frame spot. Stop k is the scroll at
	// which pair k (photos 2k and 2k+1) rests where pair 0 started.
	int32 GetStopCount() const;
	float GetScrollForStop(int32 StopIndex) const;
	// The stop nearest a scroll value, for snapping after a load or a settings change.
	int32 FindNearestStop(float Scroll) const;

	// True for photos on the left wall.
	static bool IsOnLeftWall(int32 PhotoIndex) { return (PhotoIndex % 2) == 0; }

private:
	float ComputeOpacity(float DistanceAhead) const;

	// Each photo's resting distance ahead of the viewer at Scroll 0.
	TArray<float> Distances;
};
