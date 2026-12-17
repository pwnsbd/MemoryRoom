// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Pure bare-hand logic (interaction.md 3 and 7.2, table-talk numbers). No engine tick, no world, no XR:
// everything is fed with joint positions (world, cm) and time, so tests drive it with made-up frames.
// Nothing here allocates per frame; every buffer is a fixed-size ring.

#include "CoreMinimal.h"
#include "Interaction/MemoryRoomSelectionComponent.h"
#include "Shared/MemoryRoomOvernightTypes.h"

/** One hand, one tick. World space, cm. Filled by the glue from GetHandTrackingState (hand-api.md). */
struct MEMORYROOM_API FMRHandFrame
{
	double TimeSeconds = 0.0;

	// Runtime says Tracked and all 26 keypoints are present.
	bool bTracked = false;

	// False when the joint radii collapse or the runtime reports low confidence: no new pinch starts.
	bool bHighConfidence = true;

	FVector ThumbTip = FVector::ZeroVector;
	FVector IndexTip = FVector::ZeroVector;
	FVector MiddleTip = FVector::ZeroVector;
	FVector ThumbProximal = FVector::ZeroVector;
	FVector IndexProximal = FVector::ZeroVector;
	FVector LittleProximal = FVector::ZeroVector;
	FVector Wrist = FVector::ZeroVector;
	FVector Palm = FVector::ZeroVector;

	// Unit, out of the palm (away from the back of the hand).
	FVector PalmNormal = FVector::DownVector;

	float ThumbTipRadius = 0.f;
	float IndexTipRadius = 0.f;

	// Optional runtime signals (XR_EXT_hand_interaction); unset tonight.
	TOptional<float> RuntimePinchStrength;
	TOptional<FTransform> RuntimeAimPose;

	// Head pose, world.
	FTransform Hmd = FTransform::Identity;

	EMemoryRoomHand Hand = EMemoryRoomHand::Right;

	// Last frame's hover found a target under this hand's ray (blocks the palm-up summon).
	bool bRayHasTarget = false;

	/**
	 * Fills the joints from the 26 OpenXR keypoints in EHandKeypoint order (hand-api.md). Radii may be empty.
	 * Sets bTracked = false and returns false when the array is not 26 long. PalmNormal is derived from the
	 * wrist and the index/little knuckles (geometric, so it does not depend on the runtime's joint axes).
	 */
	bool SetFromKeypoints(TConstArrayView<FVector> Locations, TConstArrayView<float> Radii);

	/** Midpoint of the thumb and index tips: where a pinched print is held. */
	FVector GetPinchPoint() const { return (ThumbTip + IndexTip) * 0.5; }

	/** |Wrist - IndexProximal| / 9.5 cm, clamped to the config range. */
	float GetHandScale(float ReferenceCm, float MinScale, float MaxScale) const;
};

// ---------------------------------------------------------------------------------------------
// Motion history

/** Fixed-size ring of (time, position). No allocation after construction. */
struct MEMORYROOM_API FMRMotionHistory
{
	static constexpr int32 Capacity = 64;

	void Reset() { Count = 0; Head = 0; }
	void Add(double TimeSeconds, const FVector& Position);

	int32 Num() const { return Count; }
	bool IsEmpty() const { return Count == 0; }

	// 0 = oldest, Num()-1 = newest.
	double GetTime(int32 Index) const;
	const FVector& GetPosition(int32 Index) const;
	double GetLatestTime() const { return Count > 0 ? GetTime(Count - 1) : 0.0; }
	const FVector& GetLatestPosition() const { return GetPosition(Count - 1); }

	/**
	 * Least-squares slope of position over the samples in [Latest - SkipLast - Window, Latest - SkipLast].
	 * cm/s. Returns false (and zero) with fewer than two samples in the window.
	 * Release velocity: Window 0.10, SkipLast 0.02 (interaction.md 4.3).
	 */
	bool EstimateVelocity(FVector& OutVelocityCmS, double WindowSeconds = 0.10, double SkipLastSeconds = 0.02) const;
	FVector EstimateVelocity(double WindowSeconds = 0.10, double SkipLastSeconds = 0.02) const;

private:
	double Times[Capacity] = {};
	FVector Positions[Capacity];
	int32 Head = 0;   // next write slot
	int32 Count = 0;
};

// ---------------------------------------------------------------------------------------------
// Pinch

enum class EMRPinchState : uint8
{
	NoHand,
	Open,
	PinchCandidate,
	Pinched,
	ReleaseCandidate,
	HeldLost
};

/** Thresholds for one pinch recognizer (interaction.md table talk). Tip-to-tip distances, cm at scale 1. */
struct MEMORYROOM_API FMRPinchConfig
{
	float PinchOnCm = 1.6f;
	float PinchOffCm = 3.0f;
	// Strength01 reaches 0 at PinchOnCm + this.
	float StrengthRangeCm = 3.0f;
	float PressDebounceSeconds = 0.05f;
	float ReleaseDebounceSeconds = 0.05f;
	int32 MinPressFrames = 2;

	// Hand-size normalisation: scale = |Wrist - IndexProximal| / ReferenceCm, clamped.
	float HandReferenceCm = 9.5f;
	float MinHandScale = 0.8f;
	float MaxHandScale = 1.25f;

	// A flailing hand does not start a pinch.
	float MaxPinchStartSpeedCmS = 120.f;

	// Optional runtime strength: start OR, release AND.
	float RuntimeStartStrength = 0.85f;
	float RuntimeReleaseStrength = 0.45f;

	// Hold the last intent while the hand is lost; back pinched = resume, else release in place.
	float LostGraceSeconds = 0.30f;

	// Palm-up summon (interaction.md 3.5). Off until tuned in the headset (mr.Hands.PalmSummon 0).
	bool bPalmSummonEnabled = false;
	float PalmFacingDot = 0.6f;
	float PalmSummonHoldSeconds = 0.4f;
	float PalmSummonMaxMoveCm = 5.f;
};

struct MEMORYROOM_API FMRPinchOutput
{
	EMRPinchState State = EMRPinchState::NoHand;
	// Post-debounce; stays true through HeldLost.
	bool bPinched = false;
	bool bBegan = false;
	bool bEnded = false;
	// bEnded came from tracking loss (grace ran out, or the hand came back open): release in place.
	bool bEndedByTrackingLoss = false;
	float Strength01 = 0.f;
	bool bHeldLost = false;
	bool bPalmUpPinchFired = false;
	// Tip-to-tip distance and the hand scale used this frame (debug draw).
	float TipDistanceCm = 0.f;
	float HandScale = 1.f;
};

/** NoHand -> Open -> PinchCandidate -> Pinched -> ReleaseCandidate -> Open, plus HeldLost. One per hand. */
struct MEMORYROOM_API FMRPinchRecognizer
{
	FMRPinchConfig Config;

	FMRPinchOutput Tick(const FMRHandFrame& Frame);
	void Reset();
	EMRPinchState GetState() const { return State; }

private:
	EMRPinchState State = EMRPinchState::NoHand;
	double CandidateStartTime = 0.0;
	int32 CandidateFrames = 0;
	double LostStartTime = 0.0;
	double PinchBeganTime = 0.0;

	FVector PrevIndexTip = FVector::ZeroVector;
	double PrevTime = 0.0;
	bool bHasPrev = false;

	FVector SummonStartPalm = FVector::ZeroVector;
	bool bSummonBlocked = false;
	bool bSummonFired = false;

	void ResetSummon(const FMRHandFrame& Frame);
	bool TickSummon(const FMRHandFrame& Frame);
};

// ---------------------------------------------------------------------------------------------
// Aim ray

struct MEMORYROOM_API FMRRay
{
	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	bool bValid = false;
};

struct MEMORYROOM_API FMRAimRayConfig
{
	// Shoulder estimate from the HMD, yaw only (interaction.md 3.3).
	float ShoulderDownCm = 15.f;
	float ShoulderBackCm = 8.f;
	float ShoulderLateralCm = 17.f;
	// Drawn origin = hand point + this along the ray.
	float OriginForwardCm = 3.f;

	// One-Euro filter on the direction.
	float MinCutoffHz = 1.2f;
	float Beta = 0.6f;
	float DerivativeCutoffHz = 1.0f;

	// On the press frame the intent carries the ray from this long ago.
	float PressRewindSeconds = 0.08f;
	// How much ray history is kept (>= PressRewindSeconds).
	float HistorySeconds = 0.15f;
};

/** Estimated shoulder -> knuckle-midpoint ray, One-Euro smoothed, with a rewind buffer. */
struct MEMORYROOM_API FMRAimRay
{
	static constexpr int32 Capacity = 48;

	FMRAimRayConfig Config;

	// Returns the live (filtered) ray and records it for rewind. Invalid when the frame is not tracked.
	FMRRay Tick(const FMRHandFrame& Frame);

	// The recorded ray from SecondsAgo before the newest sample (interpolated; clamped to the oldest kept).
	FMRRay GetRewoundRay(double SecondsAgo) const;

	FMRRay GetLiveRay() const { return LiveRay; }
	void Reset();

	static FVector EstimateShoulder(const FTransform& Hmd, EMemoryRoomHand Hand, const FMRAimRayConfig& Config);

private:
	FMRRay LiveRay;

	// One-Euro state.
	FVector FilteredDir = FVector::ForwardVector;
	FVector FilteredDeriv = FVector::ZeroVector;
	double LastFilterTime = 0.0;
	bool bFilterPrimed = false;

	double Times[Capacity] = {};
	FVector Origins[Capacity];
	FVector Directions[Capacity];
	int32 Head = 0;
	int32 Count = 0;

	void Record(double TimeSeconds, const FMRRay& Ray);
	int32 SlotOf(int32 Index) const;
};

// ---------------------------------------------------------------------------------------------
// Whole per-hand pipeline: the one call the glue (T2b) makes each tick.

struct MEMORYROOM_API FMRHandPipeline
{
	FMRPinchRecognizer Pinch;
	FMRAimRay Aim;
	// Pinch point history (for velocity and release classification).
	FMRMotionHistory Motion;

	/**
	 * Run every recognizer on one frame and fill OutIntent (Source = Hand). Call once per hand per tick,
	 * also when the hand is not tracked (bTracked = false): that drives the lost-grace timer.
	 * On the bSelectPressed frame the ray is the rewound one (PressRewindSeconds ago).
	 * While in lost grace the previous ray/grip are held, bSelectDown stays true and Confidence is 0.
	 */
	void Tick(const FMRHandFrame& Frame, FMemoryRoomHandIntent& OutIntent);

	void Reset();

	const FMRPinchOutput& GetLastPinch() const { return LastPinch; }
	bool IsInLostGrace() const { return LastPinch.bHeldLost; }
	// The select released this tick because the hand was lost: classify as tracking loss (release in place).
	bool ReleasedByTrackingLoss() const { return LastPinch.bEnded && LastPinch.bEndedByTrackingLoss; }
	bool SummonPressed() const { return LastPinch.bPalmUpPinchFired; }

	/** Pure fill from already-computed outputs (used by Tick; exposed for tests and other producers). */
	static void FillHandIntent(const FMRHandFrame& Frame, const FMRPinchOutput& PinchOut, const FMRRay& Ray,
		const FMemoryRoomHandIntent& Previous, FMemoryRoomHandIntent& OutIntent);

	/** Pinch point, X along the hand (wrist -> index knuckle), Z out of the back of the hand. */
	static FTransform MakeGripTransform(const FMRHandFrame& Frame);

private:
	FMRPinchOutput LastPinch;
	FMemoryRoomHandIntent LastIntent;
};
