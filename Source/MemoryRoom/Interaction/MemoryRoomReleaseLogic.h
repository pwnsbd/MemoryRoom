// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Pure release verbs (interaction.md 1, 4 and table talk): how a grab ended, pull-back on a big picture,
// and the page swipe. No engine tick, no world: fed with positions (world, cm) and time.

#include "CoreMinimal.h"
#include "Interaction/MemoryRoomHandSignals.h"
#include "Shared/MemoryRoomOvernightTypes.h"

// ---------------------------------------------------------------------------------------------
// Release classifier

struct MEMORYROOM_API FMRReleaseConfig
{
	// Velocity window: least-squares over the last 100 ms before release, skipping the final 20 ms.
	float VelocityWindowSeconds = 0.10f;
	float VelocitySkipLastSeconds = 0.02f;

	// Throw to view (image-viewing.md V3): this fast, with the horizontal velocity pointing away from the head
	// (dot of its direction with the head->hand horizontal direction at least ThrowMinAwayDot). No upward
	// requirement. The callers switch it on from mr.Hands.Throw (default 1).
	bool bThrowEnabled = false;
	float ThrowMinSpeedCmS = 100.f;
	float ThrowMinAwayDot = 0.3f;
	float ThrowMinHeldSeconds = 0.25f;
	// Over an album page the hand must be at least this high above it.
	float ThrowMinAbovePageCm = 10.f;

	// Place in space: a still release away from the head. Off until tuned (mr.Hands.PlaceInSpace 0).
	bool bPlaceInSpaceEnabled = false;
	float PlaceMaxSpeedCmS = 15.f;
	float PlaceMinHeadDistanceCm = 35.f;
};

struct MEMORYROOM_API FMRReleaseInput
{
	const FMRMotionHistory* History = nullptr;
	float HeldSeconds = 0.f;
	FVector HeadLocation = FVector::ZeroVector;
	FVector ReleaseLocation = FVector::ZeroVector;
	// The hand was lost (grace ran out or it came back open): always release in place.
	bool bTrackingLost = false;
	// Album page under the hand (normal = up out of the page), if any.
	TOptional<FPlane> PagePlane;
};

struct MEMORYROOM_API FMRReleaseResult
{
	EMemoryRoomReleaseKind Kind = EMemoryRoomReleaseKind::LetGo;
	FVector VelocityCmS = FVector::ZeroVector;
	// Unit; only meaningful for ThrowEnlarge.
	FVector ThrowDirection = FVector::ZeroVector;
	float SpeedCmS = 0.f;
	float ElevationDeg = 0.f;
	bool bTrackingLost = false;
};

/**
 * LetGo (goes home) by default; ThrowEnlarge on a fast release away from the head; PlaceInSpace on a still release far from the head.
 * Tracking loss maps to PlaceInSpace (release in place): the shared enum has no TrackingLost value, so
 * FMRReleaseResult::bTrackingLost carries it. Used for hands and controllers alike.
 */
struct MEMORYROOM_API FMRReleaseClassifier
{
	FMRReleaseConfig Config;

	FMRReleaseResult Classify(const FMRReleaseInput& Input) const;
};

// ---------------------------------------------------------------------------------------------
// Pull-back on a big (thrown) picture

struct MEMORYROOM_API FMRPullBackConfig
{
	float TriggerDistanceCm = 20.f;
	// Or a fast pull: at least this speed toward the head once it has moved this far.
	float FastSpeedCmS = 80.f;
	float FastMinDistanceCm = 10.f;
	float SpeedWindowSeconds = 0.10f;
};

struct MEMORYROOM_API FMRPullBackOutput
{
	// Distance pulled toward the head / TriggerDistanceCm, clamped 0..1 (drives the shrink preview).
	float Progress01 = 0.f;
	float PulledCm = 0.f;
	float SpeedTowardHeadCmS = 0.f;
	// Edge: true on the one tick the threshold is crossed.
	bool bTriggered = false;
	bool bActive = false;
};

struct MEMORYROOM_API FMRPullBackDetector
{
	FMRPullBackConfig Config;

	/** Grab of an enlarged print starts. The pull axis is grab point -> head, fixed for this grab. */
	void Begin(const FVector& GrabPoint, const FVector& HeadLocation, double TimeSeconds);
	FMRPullBackOutput Tick(const FVector& GrabPoint, double TimeSeconds);
	void End() { bActive = false; }

	bool IsActive() const { return bActive; }
	bool HasTriggered() const { return bTriggered; }

private:
	FMRMotionHistory History;
	FVector StartPoint = FVector::ZeroVector;
	FVector TowardHead = FVector::ZeroVector;
	bool bActive = false;
	bool bTriggered = false;
};

// ---------------------------------------------------------------------------------------------
// Page swipe

enum class EMRPageSwipe : uint8
{
	None,
	Next,
	Prev
};

/**
 * The open spread. Transform: origin at the spread centre on the paper, X = page-width axis pointing to the
 * reader's right, Z = out of the paper. No scale.
 */
struct MEMORYROOM_API FMRPageFrame
{
	FTransform Transform = FTransform::Identity;
	// Half the spread size (about 60 x 40 cm).
	FVector2D HalfExtentCm = FVector2D(30.f, 20.f);
};

struct MEMORYROOM_API FMRPageSwipeConfig
{
	// Off until tuned in the headset (mr.Hands.PageSwipe 0); the detector itself always runs when ticked.
	float ZoneMaxHeightCm = 6.f;
	float ZoneInsetCm = 2.f;
	float MinLateralSpeedCmS = 30.f;
	float MinTravelCm = 7.f;
	float TravelWindowSeconds = 0.30f;
	float VelocityWindowSeconds = 0.10f;
	// Off-axis (along the page normal) velocity must stay below this fraction of the lateral velocity.
	float MaxOffAxisRatio = 0.6f;
	// The opposite direction is blocked for the flip animation plus its cooldown (return stroke).
	float FlipSeconds = 0.45f;
	float CooldownSeconds = 0.12f;
};

/** Index / middle fingertip brushes across the page: right to left = Next, left to right = Prev. */
struct MEMORYROOM_API FMRPageSwipeDetector
{
	static constexpr int32 MaxTips = 2;

	FMRPageSwipeConfig Config;

	EMRPageSwipe Tick(TConstArrayView<FVector> FingertipsWorld, const FMRPageFrame& Page, bool bPinching, double TimeSeconds);
	void Reset();

private:
	FMRMotionHistory Tips[MaxTips];
	double SameBlockedUntil = -1.0;
	double OppositeBlockedUntil = -1.0;
	EMRPageSwipe LastSwipe = EMRPageSwipe::None;
};
