// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * The print's motion maths (overnight T7): how a photo print follows the hand, settles, flips,
 * flies and hangs. Pure: no UObject, no world, no allocation. Every function takes the time step
 * or the time and the targets it needs, so the tests drive it with made-up frames.
 *
 * Conventions: centimetres, seconds, degrees. A print's front faces its local FrontAxisLocal
 * (default +X), its width runs along local Y and its height along local Z (the clothesline layout
 * uses the same axes). Numbers are the table-talk defaults from interaction.md and artist.md.
 */

namespace MRPrintMotion
{
	// Eases on U in 0..1. Out of range U is clamped.
	MEMORYROOM_API float EaseOutCubic(float U);
	MEMORYROOM_API float EaseInOutCubic(float U);
}

enum class EMRPrintEase : uint8
{
	Linear,
	OutCubic,
	InOutCubic,
};

// ---------------------------------------------------------------------------------------------
// Held follow
// ---------------------------------------------------------------------------------------------

struct FMRPrintFollowerConfig
{
	// Critically damped position spring: half the gap closes in this time.
	float PositionHalfLifeSeconds = 0.035f;
	// Rotation slerps toward the target: half the angle closes in this time.
	float RotationHalfLifeSeconds = 0.06f;
	// Positional lag never exceeds this; a gap beyond SnapDistanceCm teleports.
	float MaxLagCm = 4.0f;
	float SnapDistanceCm = 25.0f;

	// Tilt toward the eyes: this share of the angle between the print's front and the eyes, capped.
	// Once the front points more than EyeTiltStopDegrees away from the eyes the user is turning the
	// print over on purpose, and the help fades to zero over EyeTiltFadeDegrees.
	float EyeTiltBlend = 0.25f;
	float EyeTiltMaxDegrees = 12.0f;
	float EyeTiltStopDegrees = 70.0f;
	float EyeTiltFadeDegrees = 10.0f;

	// Paper flex on fast moves: target = clamp(Angular * |w| rad/s + Linear * |v| m/s, 0, 1), then an
	// underdamped spring (one soft wobble). FlexMaxDegrees is the curl at FlexAmount 1 (1.5 for
	// throw-enlarged prints).
	float FlexAngularGain = 0.4f;
	float FlexLinearGain = 0.6f;
	float FlexStiffness = 180.0f;
	float FlexDampingRatio = 0.35f;
	float FlexMaxDegrees = 6.0f;

	// The print's front and up axes in its local space.
	FVector FrontAxisLocal = FVector::ForwardVector;
	FVector UpAxisLocal = FVector::UpVector;

	// Edge grip: the print is held by its bottom edge, this far in from the edge, offset this share
	// of the width from the centre toward the thumb.
	float EdgeGripInsetCm = 1.5f;
	float EdgeGripThumbOffsetFraction = 0.30f;

	// Contact shadow: fully dark at 0 cm above the surface, gone at this height.
	float ContactShadowFadeHeightCm = 15.0f;
};

/**
 * The held print: follows a target transform on a critically damped spring (no overshoot from
 * rest), with the rotation tilted toward the eyes and a flex amount for the material.
 * Reset() to place it, then Step() once per frame.
 */
struct MEMORYROOM_API FMRPrintFollower
{
	FMRPrintFollowerConfig Config;

	// Start exactly at Transform, at rest.
	void Reset(const FTransform& Transform);
	bool IsInitialized() const { return bInitialized; }

	// One frame. Target = where the print's centre should be (see MakeEdgeGripTarget). Dt <= 0
	// returns the current transform. An uninitialized follower starts at the target.
	FTransform Step(float Dt, const FTransform& Target, const FVector& EyeLocation);

	FTransform GetTransform() const;
	const FVector& GetVelocityCmS() const { return Velocity; }
	// Signed flex, about -1..1 (the wobble goes slightly past zero); curl in degrees below.
	float GetFlexAmount() const { return Flex; }
	float GetFlexDegrees() const { return Flex * Config.FlexMaxDegrees; }

	// The rotation Step steers toward: Target tilted toward the eyes (at most EyeTiltMaxDegrees).
	FQuat ComputeTiltedRotation(const FTransform& Target, const FVector& EyeLocation) const;

	// The print's centre when the hand holds its bottom edge. ThumbSide is +1 or -1 along the
	// print's width axis (local Y), the side the thumb is on.
	static FTransform MakeEdgeGripTarget(const FTransform& GripWorld, float CardWidthCm, float CardHeightCm,
		float ThumbSide, const FMRPrintFollowerConfig& InConfig);

	// 0..1 opacity of the contact shadow for a print this high above the hand or page.
	static float ContactShadowAlpha(float HeightCm, const FMRPrintFollowerConfig& InConfig);

private:
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FQuat Rotation = FQuat::Identity;
	FVector Scale = FVector::OneVector;
	FVector PreviousTargetPosition = FVector::ZeroVector;
	FQuat PreviousTargetRotation = FQuat::Identity;
	float Flex = 0.0f;
	float FlexVelocity = 0.0f;
	bool bInitialized = false;
};

// ---------------------------------------------------------------------------------------------
// Settle
// ---------------------------------------------------------------------------------------------

struct FMRPrintSettleConfig
{
	// Overshoot past the target by this share of the move, then back, over Seconds in total.
	float Seconds = 0.22f;
	float OvershootFraction = 0.03f;
	// Share of Seconds spent reaching the overshoot peak.
	float PeakFraction = 0.55f;
	// A small drop and recovery ("lands on air") and a rotation wobble about the width axis.
	float DropCm = 1.0f;
	float RotationDegrees = 2.0f;
	FVector UpAxisWorld = FVector::UpVector;
	FVector RotationAxisLocal = FVector::RightVector;
};

struct FMRPrintMotionStep
{
	FTransform Transform;
	// True on the one step that passes the contact moment (settle midpoint, peg or slot contact).
	bool bContactNow = false;
	bool bFinished = false;
};

/**
 * The soft settle when a print is placed or arrives home: progress overshoots 3 % past the target
 * and comes back, ending exactly on the target. Works when From == To too (only the drop and the
 * wobble show).
 */
struct MEMORYROOM_API FMRPrintSettle
{
	FMRPrintSettleConfig Config;

	void Start(const FTransform& From, const FTransform& To);
	void SetTarget(const FTransform& To) { End = To; }
	bool IsActive() const { return bActive; }
	FMRPrintMotionStep Step(float Dt);
	// The transform at Seconds since Start (clamped to the end).
	FTransform Evaluate(float Seconds) const;

	// 0 at U = 0, 1 + OvershootFraction at U = PeakFraction, exactly 1 at U >= 1.
	static float EvaluateProgress(float U, const FMRPrintSettleConfig& InConfig);
	// Downward drop in cm (>= 0), zero at both ends.
	static float EvaluateDropCm(float U, const FMRPrintSettleConfig& InConfig);
	// Wobble angle in degrees, zero at both ends.
	static float EvaluateWobbleDegrees(float U, const FMRPrintSettleConfig& InConfig);

private:
	FTransform Begin = FTransform::Identity;
	FTransform End = FTransform::Identity;
	float Elapsed = 0.0f;
	bool bActive = false;
	bool bContactFired = false;
};

// ---------------------------------------------------------------------------------------------
// Flip
// ---------------------------------------------------------------------------------------------

struct FMRPrintFlipConfig
{
	// Face-up flip (texture reveal) and the quicker backs-down flip, both ease-out cubic.
	float ToFaceSeconds = 0.45f;
	float ToBackSeconds = 0.30f;
};

struct FMRPrintFlipStep
{
	// Yaw about the print's vertical axis: 0 = face-up (front toward the viewer), 180 = face-down.
	float AngleDegrees = 0.0f;
	// True on exactly one step per flip that crosses edge-on; that step reports exactly 90 degrees,
	// so the face (and the texture) swap while nothing of either face is visible.
	bool bSwapNow = false;
	// Which face is toward the viewer after this step.
	bool bFrontVisible = true;
	bool bFinished = true;
};

/**
 * The 180 degree flip about the vertical axis. A flip always ends exactly at 0 or 180. Starting a
 * flip mid-flip turns from the current angle, for the remaining share of the duration.
 */
struct MEMORYROOM_API FMRPrintFlip
{
	FMRPrintFlipConfig Config;

	// Snap to a face with no animation.
	void SetFace(bool bFaceUp);
	// Animate to a face. No-op if already resting on it.
	void StartFlip(bool bToFaceUp);
	FMRPrintFlipStep Step(float Dt);

	bool IsFlipping() const { return bFlipping; }
	bool IsTargetFaceUp() const { return bTargetFaceUp; }
	float GetAngleDegrees() const { return Angle; }
	// Seconds from the start of the current flip to the edge-on swap (negative = no swap pending).
	float GetSwapTimeSeconds() const;
	// The local rotation for an angle (about local Z).
	static FQuat AngleToRotation(float AngleDegrees);

private:
	float StartAngle = 0.0f;
	float EndAngle = 0.0f;
	float Angle = 0.0f;
	float Duration = 0.0f;
	float Elapsed = 0.0f;
	bool bTargetFaceUp = true;
	// Which face shows; changes only on the edge-on swap step.
	bool bFrontVisible = true;
	bool bFlipping = false;
	bool bSwapPending = false;
};

// ---------------------------------------------------------------------------------------------
// Arc flights
// ---------------------------------------------------------------------------------------------

struct FMRPrintArcConfig
{
	float Seconds = 0.32f;
	// Height of the arc's apex above the straight line, at its middle.
	float ApexLiftCm = 15.0f;
	EMRPrintEase Ease = EMRPrintEase::OutCubic;
	// Spin about the print's long (width) axis, peaking mid-flight and back to 0 on arrival.
	float SpinDegrees = 0.0f;
	FVector UpAxisWorld = FVector::UpVector;

	// Summon / far take: 320 ms, 15 cm apex, ease-out cubic, an 8 degree spin.
	static FMRPrintArcConfig FlyToHand();
};

/**
 * A flight from one transform to another along an arc lifted at its middle. The end can move
 * during the flight (a hand, a layout pass); the flight ends exactly on it.
 */
struct MEMORYROOM_API FMRPrintArcFlight
{
	FMRPrintArcConfig Config;

	void Start(const FTransform& From, const FTransform& To);
	void SetEnd(const FTransform& To) { End = To; }
	bool IsActive() const { return bActive; }
	FMRPrintMotionStep Step(float Dt);
	FTransform Evaluate(float Seconds) const;

	static float ApplyEase(EMRPrintEase Ease, float U);

private:
	FTransform Begin = FTransform::Identity;
	FTransform End = FTransform::Identity;
	float Elapsed = 0.0f;
	bool bActive = false;
};

struct FMRPrintReturnConfig
{
	// Arc to AboveSlotCm over the slot, then drop into it.
	float ArcSeconds = 0.5f;
	float ApexLiftCm = 15.0f;
	float AboveSlotCm = 4.0f;
	float DropSeconds = 0.12f;
	// The swing the caller kicks the hang sway with at contact (clothesline).
	float LandSwingDegrees = 6.0f;
	FVector UpAxisWorld = FVector::UpVector;

	// Back into an album slot: 600 ms arc to 3 cm above, 150 ms descent, no swing.
	static FMRPrintReturnConfig Album();
};

/**
 * Going home: an InOut arc to just above the slot, then a short drop into it. bContactNow fires
 * once when the print reaches the slot (pegs close, settle sound, sway kick).
 */
struct MEMORYROOM_API FMRPrintReturnFlight
{
	FMRPrintReturnConfig Config;

	void Start(const FTransform& From, const FTransform& Home);
	void SetHome(const FTransform& Home) { HomeTransform = Home; }
	bool IsActive() const { return bActive; }
	FMRPrintMotionStep Step(float Dt);
	FTransform Evaluate(float Seconds) const;
	float GetTotalSeconds() const;

private:
	FTransform Begin = FTransform::Identity;
	FTransform HomeTransform = FTransform::Identity;
	float Elapsed = 0.0f;
	bool bActive = false;
};

// ---------------------------------------------------------------------------------------------
// Hang sway (clothesline)
// ---------------------------------------------------------------------------------------------

struct FMRPrintHangSwayConfig
{
	// Wind sway, randomised per print within these ranges.
	float PeriodMinSeconds = 2.6f;
	float PeriodMaxSeconds = 3.4f;
	float PitchAmplitudeMinDegrees = 2.0f;
	float PitchAmplitudeMaxDegrees = 4.0f;
	float YawAmplitudeMinDegrees = 1.0f;
	float YawAmplitudeMaxDegrees = 2.0f;

	// Wind travels along the line at this speed; a gust every GustInterval seconds doubles the
	// amplitude (GustGain) for about GustSeconds.
	float WindSpeedCmS = 150.0f;
	float GustIntervalMinSeconds = 8.0f;
	float GustIntervalMaxSeconds = 14.0f;
	float GustSeconds = 1.5f;
	float GustGain = 2.0f;

	// A kicked swing (print returned, neighbour taken) swings at its own pendulum period (a card
	// hanging from its top edge) and is within 5 % of its peak after ImpulseSettleSeconds.
	float SwingPeriodSeconds = 1.2f;
	float ImpulseSettleSeconds = 2.0f;
	float ReturnSwingDegrees = 6.0f;
	float NeighbourTakenSwingDegrees = 2.0f;

	// Hard cap on the combined swing. Never above 8 whatever this says.
	float MaxDegrees = 8.0f;
};

struct FMRPrintHangPose
{
	// About the print's width axis (bottom swings forward/back) and its vertical axis.
	float PitchDegrees = 0.0f;
	float YawDegrees = 0.0f;
	float GetMagnitudeDegrees() const { return FMath::Sqrt(PitchDegrees * PitchDegrees + YawDegrees * YawDegrees); }
};

/**
 * A print hanging from its top edge: a wind sway whose phase travels along the line, plus a damped
 * pendulum swing that impulses kick. The combined swing never exceeds MaxDegrees (8).
 */
struct MEMORYROOM_API FMRPrintHangSway
{
	FMRPrintHangSwayConfig Config;

	// Picks this print's period, amplitudes and phases. LineSeed is shared by all prints on a line
	// (it sets the gust schedule).
	void Init(int32 PrintSeed, int32 InLineSeed = 0);
	// WindScale scales the wind part (SetHangPivot's SwayScale); impulses are not scaled.
	void SetWindScale(float InWindScale) { WindScale = FMath::Max(0.0f, InWindScale); }
	// Kick the pendulum by this many degrees (sign = direction).
	void AddSwing(float Degrees);
	// Stop the pendulum (e.g. the print was taken).
	void ResetSwing();

	// One frame. TimeSeconds is the shared clock; AlongLineCm is the print's distance along its line.
	FMRPrintHangPose Step(float Dt, double TimeSeconds, float AlongLineCm);

	float GetSwingDegrees() const { return SwingAngle; }

	// 1 outside gusts, up to GustGain inside one. Same for every print with this LineSeed at the
	// same local time TimeSeconds - AlongLineCm / WindSpeedCmS.
	static float GustGainAt(double TimeSeconds, float AlongLineCm, int32 LineSeed, const FMRPrintHangSwayConfig& InConfig);
	// The print's transform hanging from its top edge: Home is its rest centre, HalfHeightCm the
	// distance from centre to top edge along local Z.
	static FTransform ApplyPose(const FTransform& Home, float HalfHeightCm, const FMRPrintHangPose& Pose);

private:
	float PeriodSeconds = 3.0f;
	float PitchAmplitude = 3.0f;
	float YawAmplitude = 1.5f;
	float PitchPhase = 0.0f;
	float YawPhase = 0.0f;
	int32 LineSeed = 0;
	float WindScale = 1.0f;
	float SwingAngle = 0.0f;
	float SwingVelocity = 0.0f;
};

// ---------------------------------------------------------------------------------------------
// Hover
// ---------------------------------------------------------------------------------------------

struct FMRPrintHoverConfig
{
	float LiftCm = 1.0f;
	// Scale grows by at most this share.
	float ScaleFraction = 0.04f;
	float Seconds = 0.12f;
};

// Hover lift and grow, eased in and out over Seconds.
struct MEMORYROOM_API FMRPrintHover
{
	FMRPrintHoverConfig Config;

	// Returns the eased 0..1 amount.
	float Step(float Dt, bool bHovered);
	float GetLiftCm() const;
	float GetScale() const;

private:
	float Linear = 0.0f;
	float Amount = 0.0f;
};
