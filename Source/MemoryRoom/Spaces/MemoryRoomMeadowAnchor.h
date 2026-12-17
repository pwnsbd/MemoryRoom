// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MemoryRoomMeadowAnchor.generated.h"

class UArrowComponent;

/**
 * Placed in a hand-built meadow map to say where the player stands and where the photo spiral
 * centres. The actor's XY is the stand point, its yaw is the way the player faces, and the floor
 * height is found by tracing down from it. Without one in the level, the Manager falls back to
 * its own location, exactly as before.
 */
UCLASS(Blueprintable, ClassGroup = "Memory Room")
class MEMORYROOM_API AMemoryRoomMeadowAnchor : public AActor
{
	GENERATED_BODY()

public:
	AMemoryRoomMeadowAnchor();

	// Keep scenery out of this radius around the spiral. Informational for map authors; nothing
	// at runtime reads it.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Meadow", meta = (ClampMin = "0.0", Units = "cm"))
	float ClearRadiusCm = 900.0f;

	// The first anchor in the world, or null if there is none. Logs a warning when several exist.
	static AMemoryRoomMeadowAnchor* Find(UWorld* World);

private:
#if WITH_EDITORONLY_DATA
	// Arrow showing the facing direction; editor only.
	UPROPERTY()
	TObjectPtr<UArrowComponent> FacingArrow;
#endif
};
