// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * Core layer: where each photo sits, with no actors, no world and no engine state.
 *
 * A layout turns "photo i, at this scroll position" into a slot: a location and facing in
 * the layout's own local space, a scale, and how visible it is. The manager owns the world
 * transform that places that local space in the level, the pooled photo actors and the
 * textures; a layout only does the arithmetic, so it can be read, tuned and tested alone.
 *
 * Two layouts exist: FMemoryRoomSpiralLayout (the meadow) and FMemoryRoomHallwayLayout
 * (the infinity hallway, where the viewer stays still and only the frames move).
 */

// One photo's place in a layout, in the layout's local space (centimetres, X forward,
// Y right, Z up). Rotation is the photo's facing; the photo's front is its local +X.
struct FMemoryRoomLayoutSlot
{
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	// Multiplies the photo's own size-variation scale.
	float ScaleMultiplier = 1.0f;
	float Opacity = 0.0f;
	float BlurAmount = 0.0f;
	bool bVisible = false;
	// False while a photo is fading in or out, so the pointer cannot pick a half-faded one.
	bool bInteractive = false;
};

class IMemoryRoomLayout
{
public:
	virtual ~IMemoryRoomLayout() = default;

	// Short name for logs.
	virtual const TCHAR* GetLayoutName() const = 0;

	// Rebuilds every photo's resting place from its display width in centimetres (already
	// including the photo's size-variation scale). Called once per library load, or when a
	// setting that changes spacing is edited.
	virtual void Rebuild(const TArray<float>& PhotoWidthsCm) = 0;

	// Number of photos the last Rebuild placed.
	virtual int32 Num() const = 0;

	// Fills Slot for one photo at the given scroll position. Returns Slot.bVisible.
	virtual bool EvaluateSlot(int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot) const = 0;

	// The smallest and largest photo index that can be visible at this scroll position. Every
	// photo outside the range is hidden; photos inside it still go through EvaluateSlot,
	// which may hide some of them. OutLast < OutFirst means nothing is visible.
	virtual void GetVisibleRange(float Scroll, int32& OutFirst, int32& OutLast) const = 0;

	// The scroll range in which photos exist, with a little slack at each end.
	virtual void GetScrollLimits(float& OutMin, float& OutMax) const = 0;
};
