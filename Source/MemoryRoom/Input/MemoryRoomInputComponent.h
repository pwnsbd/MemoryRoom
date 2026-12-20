// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// The one place that reads the controllers (contracts/one-system-input.md, ARCHITECTURE.md 1). It builds its own
// Enhanced Input mapping context at runtime, polls the action values each tick, and turns them into one
// FMemoryRoomHandIntent per hand plus Move/Turn/Scroll and once-per-press Menu/Back/Float events.
// S3a part 1: controllers only; tracked hands come in S3b.

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "Input/MemoryRoomInputLogic.h"
#include "Shared/MemoryRoomOvernightTypes.h"
#include "MemoryRoomInputComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedInputLocalPlayerSubsystem;
class UMotionControllerComponent;
class UTextRenderComponent;

DECLARE_MULTICAST_DELEGATE(FMemoryRoomInputEvent);

UCLASS(ClassGroup = (MemoryRoom), meta = (BlueprintSpawnableComponent))
class MEMORYROOM_API UMemoryRoomInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMemoryRoomInputComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** This frame's intent for one hand. Anything other than Left reads the right hand. */
	const FMemoryRoomHandIntent& GetHand(EControllerHand Hand) const;

	/** Left stick, x = right, y = forward, each in [-1, 1]. */
	FVector2D GetMove() const { return Move; }

	/** Right stick X in [-1, 1]. */
	float GetTurn() const { return Turn; }

	/** Right stick Y in [-1, 1]. */
	float GetScroll() const { return Scroll; }

	/** Y (left). Once per press, however long it is held. */
	FMemoryRoomInputEvent OnMenu;

	/** B (right). Once per press. */
	FMemoryRoomInputEvent OnBack;

	/** X (left). Once per press. */
	FMemoryRoomInputEvent OnFloat;

	/** Enhanced Input priority of the runtime mapping context. */
	static constexpr int32 MappingPriority = 100;

private:
	/** Last interaction profile strings logged by the probe in TickComponent. */
	FString LastLoggedProfileLeft;
	FString LastLoggedProfileRight;

	void BuildMappingContext();
	bool TryAddMappingContext();
	void FindAimControllers();
	void UpdateHand(FMemoryRoomHandIntent& Intent, FMRButtonEdge& SelectEdge, FMRButtonEdge& GrabEdge,
		const UMotionControllerComponent* Aim, bool bSelectRaw, bool bGrabRaw);
	void UpdateDebug(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SelectLeftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SelectRightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GrabLeftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GrabRightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FloatAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TurnAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ScrollAction;

	UPROPERTY(Transient)
	TObjectPtr<UTextRenderComponent> DebugText;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
	TWeakObjectPtr<UMotionControllerComponent> LeftAim;
	TWeakObjectPtr<UMotionControllerComponent> RightAim;

	FMemoryRoomHandIntent LeftHand;
	FMemoryRoomHandIntent RightHand;

	FMRButtonEdge LeftSelectEdge;
	FMRButtonEdge RightSelectEdge;
	FMRButtonEdge LeftGrabEdge;
	FMRButtonEdge RightGrabEdge;

	FMRPressFold MenuFold;
	FMRPressFold BackFold;
	FMRPressFold FloatFold;

	FVector2D Move = FVector2D::ZeroVector;
	float Turn = 0.f;
	float Scroll = 0.f;

	bool bAimSearchDone = false;
	float AimSearchCooldown = 0.f;
	bool bLoggedContextWait = false;

	// Debug readout only.
	const TCHAR* LastEventName = TEXT("-");
	float DebugRefreshCooldown = 0.f;
};
