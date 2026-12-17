// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MemoryRoomPressable.generated.h"

class UPrimitiveComponent;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UMemoryRoomPressable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Anything on the wrist the pointer can hover and press: the wrist dial, and the older
 * pucks while they remain. UMemoryRoomSelectionComponent talks to this instead of to each
 * actor type, so a new control needs no changes to the pointer code.
 */
class MEMORYROOM_API IMemoryRoomPressable
{
	GENERATED_BODY()

public:
	// True when Component is one of this actor's press targets.
	virtual bool IsPressableComponent(const UPrimitiveComponent* Component) const = 0;

	// The pointer is over Component, or over nothing of this actor when Component is null.
	virtual void SetPressableHover(const UPrimitiveComponent* Component) = 0;

	// The trigger was pulled while hovering. Returns true when the press did something, so
	// the pointer does not also act on whatever is behind.
	virtual bool PressPressable() = 0;
};
