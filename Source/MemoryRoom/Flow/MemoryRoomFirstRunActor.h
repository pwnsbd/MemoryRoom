// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "MemoryRoomFirstRunActor.generated.h"

class AMemoryPhotoActor;
class AMemoryRoomMenuActor;
class UMemoryRoomSelectionComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
enum class EMemoryRoomHand : uint8;
enum class EMemoryRoomReleaseKind : uint8;

/** Saved "first run done" flag, slot "MemoryRoomFirstRun". */
UCLASS()
class MEMORYROOM_API UMemoryRoomFirstRunSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* SlotName() { return TEXT("MemoryRoomFirstRun"); }

	UPROPERTY()
	bool bOnboardingDone = false;
};

/**
 * First-run hint cards: paper cards in the world (about 28 x 18 cm), one at a time, each waiting
 * for the player to do what it says (take a photo, let go, open the menu). Shown once; the
 * saved flag is set after the last card and the actor destroys itself.
 *
 * Can be spawned by class with no setup; UMemoryRoomFirstRunSubsystem spawns one at game start.
 * Console: mr.FirstRun.Enabled (1), mr.FirstRun.Reset (clears the saved flag).
 */
UCLASS(NotBlueprintable)
class MEMORYROOM_API AMemoryRoomFirstRunActor : public AActor
{
	GENERATED_BODY()

public:
	AMemoryRoomFirstRunActor();

	virtual void Tick(float DeltaSeconds) override;

	// Number of cards (steps) shown; the closing "That's all." card is extra.
	static int32 GetStepCount();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ShowStep(int32 Step);
	void CompleteStep(int32 Step);
	void AdvanceAfterBeat();
	void FinishAll();

	// 0.25 s poll: finds the selection component, reads the menu, re-places the card, times out.
	void Poll();
	void TryBindSelection();
	void PlaceCard(bool bImmediate);

	void OnGrabbed(AMemoryPhotoActor* Photo, EMemoryRoomHand Hand);
	void OnReleased(AMemoryPhotoActor* Photo, EMemoryRoomReleaseKind Kind, EMemoryRoomHand Hand);
	void PlayHintFeedback();
	void SetCardText(const FString& Text);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CardMesh;

	UPROPERTY(Transient)
	TObjectPtr<UTextRenderComponent> CardText;

	TWeakObjectPtr<UMemoryRoomSelectionComponent> BoundSelection;
	FDelegateHandle GrabHandle;
	FDelegateHandle ReleaseHandle;

	FTimerHandle PollTimer;
	FTimerHandle BeatTimer;

	int32 CurrentStep = INDEX_NONE;
	bool bBeat = false;
	bool bClosing = false;
	bool bMenuSeenEarly = false;
	bool bMenuWasOpen = false;
	double StepStartTime = 0.0;

	// Where the card was last put: the eye position and yaw it was placed for.
	FVector PlacedEye = FVector::ZeroVector;
	float PlacedYaw = 0.f;

	// Ease between two poses.
	bool bEasing = false;
	float EaseElapsed = 0.f;
	FVector EaseFromLoc = FVector::ZeroVector;
	FVector EaseToLoc = FVector::ZeroVector;
	FQuat EaseFromRot = FQuat::Identity;
	FQuat EaseToRot = FQuat::Identity;
};

/** Spawns the first-run actor once per game world, unless disabled or already done. */
UCLASS()
class MEMORYROOM_API UMemoryRoomFirstRunSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
};
