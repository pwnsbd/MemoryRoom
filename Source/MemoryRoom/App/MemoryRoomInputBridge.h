// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Temporary bridge (contracts/one-system-input.md, deleted in S10). Reads UMemoryRoomInputComponent once per
// frame, after it has ticked, and calls the consumers BP_VRPawn's input events used to call: the selection
// component (select, grab, move, turn, scroll), the manager (float) and the menu actor (menu).

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MemoryRoomInputBridge.generated.h"

class AMemoryRoomManager;
class AMemoryRoomMenuActor;
class UMemoryRoomInputComponent;
class UMemoryRoomSelectionComponent;
enum class EMemoryRoomHand : uint8;

UCLASS(ClassGroup = (MemoryRoom))
class MEMORYROOM_API UMemoryRoomInputBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UMemoryRoomInputBridge();

	/** The Input component this bridge reads. Ticks after it. */
	void SetInput(UMemoryRoomInputComponent* InInput);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void BindEvents();
	void UnbindEvents();
	UMemoryRoomSelectionComponent* ResolveSelection();
	AMemoryRoomManager* ResolveManager();
	AMemoryRoomMenuActor* ResolveMenu();
	void TickHand(UMemoryRoomSelectionComponent& Sel, EMemoryRoomHand Hand, bool bSelectPressed, bool bGrabPressed, bool bGrabReleased);

	void HandleMenu();
	void HandleBack();
	void HandleFloat();

	UPROPERTY(Transient)
	TObjectPtr<UMemoryRoomInputComponent> Input;

	TWeakObjectPtr<UMemoryRoomSelectionComponent> Selection;
	TWeakObjectPtr<AMemoryRoomManager> Manager;
	TWeakObjectPtr<AMemoryRoomMenuActor> Menu;

	FDelegateHandle MenuHandle;
	FDelegateHandle BackHandle;
	FDelegateHandle FloatHandle;

	// Whether the last frame sent a non-zero value, so the matching Stop is sent once.
	bool bMoveActive = false;
	bool bTurnActive = false;
	bool bScrollActive = false;

	// While the selection component is missing, look again this often (s).
	float SelectionSearchCooldown = 0.f;
	bool bLoggedMissingSelection = false;
};
