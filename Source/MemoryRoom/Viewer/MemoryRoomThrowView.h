// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Throw to view (image-viewing.md V3): where a thrown print comes to rest and how it flies there.
// Pure math: no world, no actor. Positions in world cm, Z up.

#include "CoreMinimal.h"

struct MEMORYROOM_API FMRThrowViewConfig
{
	// Horizontal distance from the head to the viewing spot.
	float DistanceCm = 250.f;
	// The vertical angle follows the throw, clamped to this either way.
	float MaxElevationDeg = 25.f;
	// Print width on arrival, border included.
	float PrintWidthCm = 110.f;
	// Flight time, eased out.
	float FlightSeconds = 0.55f;
	// The flight's start tangent (release velocity x flight time) is capped at this many times the
	// straight distance, so a very hard throw does not overshoot far past the spot.
	float MaxStartTangentRatio = 1.5f;
};

struct MEMORYROOM_API FMRThrowViewTarget
{
	// Centre of the print at rest.
	FVector Location = FVector::ZeroVector;
	// Unit, from the print toward the head (the print's front normal).
	FVector FacingDirection = FVector::ForwardVector;
	// X = FacingDirection, Z = as close to world up as the facing allows.
	FQuat Rotation = FQuat::Identity;
	// Unit horizontal direction of the throw.
	FVector ThrowDirection = FVector::ForwardVector;
	// The clamped vertical angle used (degrees, + = up).
	float ElevationDeg = 0.f;
	float PrintWidthCm = 0.f;
	float PrintHeightCm = 0.f;
};

namespace MemoryRoomThrowView
{
	/**
	 * Viewing spot for a throw. Direction = horizontal release velocity (falls back to head->hand, then
	 * HeadForward, then +X); vertical angle = the velocity's elevation clamped to +-MaxElevationDeg.
	 * PrintAspect is width / height of the whole print, border included.
	 */
	MEMORYROOM_API FMRThrowViewTarget ComputeViewTarget(const FVector& HeadLocation, const FVector& HeadForward,
		const FVector& ReleaseLocation, const FVector& VelocityCmS, float PrintAspect,
		const FMRThrowViewConfig& Config = FMRThrowViewConfig());

	/** Uniform actor scale that makes a sheet SheetWidthLocal wide (actor-local units) Config.PrintWidthCm wide. */
	MEMORYROOM_API float ScaleForSheetWidth(float SheetWidthLocal, const FMRThrowViewConfig& Config = FMRThrowViewConfig());

	/** Cubic ease-out, 0..1 -> 0..1. */
	MEMORYROOM_API float EaseOut(float Alpha01);

	/**
	 * Flight position at Alpha01 (time / flight time): a Hermite curve that leaves Start along the release
	 * velocity and arrives at Target with zero speed (ease-out, no snap backwards).
	 */
	MEMORYROOM_API FVector EvaluateFlightLocation(const FVector& Start, const FVector& Target, const FVector& StartVelocityCmS,
		float Alpha01, const FMRThrowViewConfig& Config = FMRThrowViewConfig());
}
