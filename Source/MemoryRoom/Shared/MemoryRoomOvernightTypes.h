// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Shared enums and structs for the overnight spatial build (docs/design/overnight/architecture.md 1.1).
// Header-only. Builders include this and never redefine these types.

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Engine/DataTable.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "MemoryRoomOvernightTypes.generated.h"

class USoundBase;
class USoundAttenuation;
class USoundConcurrency;
class UHapticFeedbackEffect_Base;

/** Who is pointing: a tracked controller or a bare hand. */
UENUM(BlueprintType)
enum class EMemoryRoomPointerSource : uint8
{
	None,
	Controller,
	Hand
};

/** What both controllers and hands produce each frame. */
USTRUCT(BlueprintType)
struct FMemoryRoomHandIntent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	EMemoryRoomPointerSource Source = EMemoryRoomPointerSource::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bTracked = false;

	// World space.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	FVector RayOrigin = FVector::ZeroVector;

	// World space, unit length.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	FVector RayDirection = FVector::ForwardVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	FTransform GripTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	float PinchStrength = 0.f;

	// Post-debounce select state and edges.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bSelectDown = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bSelectPressed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bSelectReleased = false;

	// Grab (grip / fist) state and edges. Pressed/Released last one frame.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bGrabDown = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bGrabPressed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bGrabReleased = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	float Confidence = 0.f;

	// Palm-up pinch held long enough to summon the album or menu (mr.Hands.PalmSummon). One frame.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bSummonPressed = false;

	// Tracking was lost while selecting and the grace window (0.30 s) is still running.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Input")
	bool bInLostGrace = false;
};

/** How a grab ended. Controllers get the same verbs: their release is classified from motion history too. */
UENUM(BlueprintType)
enum class EMemoryRoomReleaseKind : uint8
{
	Auto,
	LetGo,
	PlaceInSpace,
	ThrowEnlarge,
	PullBack,
	Cancel
};

/** Where a print belongs. Set by the manager's layout pass only; read by everyone else. */
USTRUCT(BlueprintType)
struct FMemoryRoomPhotoHome
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Print")
	EMemoryRoomSpace Space = EMemoryRoomSpace::Meadow;

	// Index in the manager's photo list = slot in the active layout.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Print")
	int32 PhotoIndex = INDEX_NONE;

	// Refreshed every layout pass while the print is Home or Returning.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Print")
	FTransform HomeWorld = FTransform::Identity;

	// Album only: the spread holding the slot (pull-back flips to it).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Print")
	int32 AlbumSpread = INDEX_NONE;
};

/** A print's own state. Owned by AMemoryPhotoActor; the layout pass only moves prints in Home. */
UENUM(BlueprintType)
enum class EMemoryRoomPrintState : uint8
{
	Home,
	Held,
	Returning,
	Placed,
	Enlarged
};

UENUM(BlueprintType)
enum class EMemoryRoomPrintFace : uint8
{
	Front,
	Back,
	Flipping
};

UENUM(BlueprintType)
enum class EMemoryRoomLoadPhase : uint8
{
	Idle,
	Covering,
	Clearing,
	Loading,
	Revealing
};

UENUM(BlueprintType)
enum class EMemoryRoomLoadReason : uint8
{
	Album,
	Folder,
	Space,
	Startup
};

UENUM(BlueprintType)
enum class EMemoryRoomLoadMode : uint8
{
	PrintReveal,
	DarkCover
};

/** Timing of one covered reload (architecture.md section 2). */
USTRUCT(BlueprintType)
struct FMemoryRoomLoadFlowConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Load Flow")
	float CoverSeconds = 0.30f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Load Flow")
	float MinDarkSeconds = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Load Flow")
	int32 MinReady = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Load Flow")
	float LoadTimeoutSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Load Flow")
	float RevealSeconds = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Load Flow")
	float WatchdogSeconds = 7.0f;
};

/** Every feedback event. Append only, never reorder. Row names in the feedback table = these names. */
UENUM(BlueprintType)
enum class EMemoryRoomFeedback : uint8
{
	None,
	PhotoHover,          // after 150 ms dwell
	PhotoGrab,
	PhotoLetGo,
	PhotoSettle,
	PhotoReturn,         // arrives home
	PhotoThrowEnlarge,
	PhotoPullBack,
	PrintFlip,           // one print turns face-up; throttled
	PinchDown,
	PinchUp,
	ScrollWhoosh,
	MenuHover,
	MenuPress,
	MenuTouch,
	PageFlip,            // Variant 0 slow, 1 quick, 2 double
	AlbumOpen,
	AlbumClose,
	FolderLoaded,        // once per folder, at reveal
	LoadCover,
	LoadReveal,
	SpaceEnter,
	HintAppear,
	Error,
	Count UMETA(Hidden)
};

/** Payload for every feedback event: world position and hand always present. */
USTRUCT(BlueprintType)
struct FMemoryRoomFeedbackContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	FVector Location = FVector::ZeroVector;

	// False => 2D.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	bool bSpatial = true;

	// AnyHand => no haptic.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	EControllerHand Hand = EControllerHand::AnyHand;

	// Hand source => no haptic, sound only.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	EMemoryRoomPointerSource Source = EMemoryRoomPointerSource::None;

	// E.g. PageFlip 0 slow / 1 quick / 2 double; INDEX_NONE = random.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	int32 Variant = INDEX_NONE;

	// Scales volume and haptic amplitude.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float Intensity = 1.f;
};

/** One row of the feedback table: sound variants plus a haptic for one event. */
USTRUCT(BlueprintType)
struct FMemoryRoomFeedbackRow : public FTableRowBase
{
	GENERATED_BODY()

	// Variants (sound.md section 4 names).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	TArray<TSoftObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	TSoftObjectPtr<USoundAttenuation> Attenuation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	TSoftObjectPtr<USoundConcurrency> Concurrency;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float VolumeMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float PitchJitter = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float MinIntervalSeconds = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	bool bSpatial = true;

	// Preferred over the value fields below (sound.md: curve assets).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	TSoftObjectPtr<UHapticFeedbackEffect_Base> HapticEffect;

	// Used only when HapticEffect is not set.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float HapticAmplitude = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float HapticFrequency = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Feedback")
	float HapticSeconds = 0.f;
};
