// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Bare-hand glue (T2b, architecture.md 3): reads Quest hand tracking each tick (hand-api.md), runs the pure
// per-hand pipeline (MemoryRoomHandSignals / MemoryRoomReleaseLogic) and drives the selection component
// through its pointer override. Untracked hands clear the override, so controllers behave exactly as before.

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/OverlapResult.h"
#include "HeadMountedDisplayTypes.h"
#include "Interaction/MemoryRoomHandSignals.h"
#include "Interaction/MemoryRoomReleaseLogic.h"
#include "MemoryRoomHandInputComponent.generated.h"

class AMemoryPhotoActor;
class AMemoryRoomManager;
class UMemoryRoomSelectionComponent;

/** Folds a held summon into one toggle: fires on the first summon edge, re-arms only once the pinch opens. Pure. */
struct MEMORYROOM_API FMRHandSummonFold
{
	/** True on the one tick the summon should toggle the menu. */
	bool Update(bool bSummonPressed, bool bSelectDown);
	void Reset() { bLatched = false; }

private:
	bool bLatched = false;
};

/** Near take (interaction.md 1): pinch within 6 cm of a print, or 12 cm of its face centre. Pure. */
struct MEMORYROOM_API FMRNearTakeRule
{
	float EdgeRadiusCm = 6.f;
	float CentreRadiusCm = 12.f;

	/** DistanceToPrintCm < 0 means unknown (only the centre test applies). */
	bool Qualifies(float DistanceToPrintCm, float DistanceToCentreCm) const;

	/** Ranking among qualifying prints: smaller is better (distance to the print, else to its centre). */
	float Score(float DistanceToPrintCm, float DistanceToCentreCm) const;
};

/**
 * Created by the manager on the player pawn (class path /Script/MemoryRoom.MemoryRoomHandInputComponent).
 * Kill switch mr.Hands.Enabled (1); mr.HandDebug 1 draws the ray, pinch point and gap.
 */
UCLASS(ClassGroup=(MemoryRoom), meta=(BlueprintSpawnableComponent))
class MEMORYROOM_API UMemoryRoomHandInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMemoryRoomHandInputComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** This hand currently drives the selection component (tracked, or inside the lost grace). */
	bool IsHandDriving(EMemoryRoomHand Hand) const;

	/** The intent produced for this hand on the last tick. */
	const FMemoryRoomHandIntent& GetLastIntent(EMemoryRoomHand Hand) const;

	FMRNearTakeRule NearTake;

private:
	struct FHandSlot
	{
		FMRHandPipeline Pipeline;
		FMemoryRoomHandIntent Intent;
		FXRHandTrackingState Tracking;
		FMRHandSummonFold SummonFold;
		bool bDriving = false;
		bool bHolding = false;
		bool bRayHadTarget = false;
		double GrabTime = 0.0;
		FMRReleaseResult LastRelease;
		bool bHasLastRelease = false;
		// Page swipe (mr.Hands.PageSwipe): last hand position and the current fast-sideways run.
		FVector SwipeLastPos = FVector::ZeroVector;
		double SwipeLastTime = 0.0;
		double SwipeStart = 0.0;
		double SwipeLockUntil = 0.0;
		int32 SwipeSign = 0;
		bool bSwipeHasLast = false;
	};

	FHandSlot Hands[2];
	FMRReleaseClassifier Classifier;

	TWeakObjectPtr<UMemoryRoomSelectionComponent> Selection;
	TWeakObjectPtr<AMemoryRoomManager> Manager;
	bool bPrerequisiteAdded = false;
	bool bGrabDelegateBound = false;

	// Reused by the near-take query (only on a press frame).
	TArray<FOverlapResult> NearOverlaps;

	// Album Room: an open hand moving fast sideways near the book turns a page (mr.Hands.PageSwipe).
	void TickPageSwipe(FHandSlot& Slot, double Now, bool bTracked);
	TWeakObjectPtr<class AMemoryRoomAlbumBookActor> SwipeBook;

	UMemoryRoomSelectionComponent* ResolveSelection();
	AMemoryRoomManager* ResolveManager();
	FTransform GetHeadTransform() const;
	void ApplyConfigs();
	void StopAll();
	void TickHand(EMemoryRoomHand Hand, double Now, const FTransform& Head);
	AMemoryPhotoActor* FindNearPrint(const FVector& PinchPoint, FVector& OutAimPoint);
	void PlayPinchSound(bool bDown, const FVector& Location) const;
	void DrawDebug(EMemoryRoomHand Hand) const;
	void HandlePhotoGrabbed(AMemoryPhotoActor* Photo, EMemoryRoomHand Hand);

	FDelegateHandle GrabbedHandle;
};
