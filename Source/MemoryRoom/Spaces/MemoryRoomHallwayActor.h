// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MemoryRoomHallwayActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * The infinity hallway's room: floor, walls, ceiling, a closed wall behind you and a warm
 * glow at the far end. The room itself never moves; only the photo frames slide along it.
 *
 * Local space: X runs down the hall, Y to the right, Z up. The viewer stands at the origin on
 * the floor (Z 0). The manager places this actor and hangs the frames in the same space.
 *
 * Every surface is unlit and built from engine cubes, so the hallway needs no art assets and
 * costs a handful of draw calls on Quest. The pilasters along the walls are fixed landmarks on
 * purpose: when the frames move, a still frame of reference in view is what keeps the motion
 * from being felt as your own.
 */
UCLASS(Blueprintable)
class MEMORYROOM_API AMemoryRoomHallwayActor : public AActor
{
	GENERATED_BODY()

public:
	// Changes the hall's width and rebuilds the walls, floor and ceiling to match.
	void SetWallHalfWidth(float Cm)
	{
		WallHalfWidthCm = Cm;
		LayOutSurfaces();
	}

	AMemoryRoomHallwayActor();

	static AMemoryRoomHallwayActor* FindOrSpawn(UWorld* World, TSubclassOf<AMemoryRoomHallwayActor> HallwayClass = nullptr);

	virtual void OnConstruction(const FTransform& Transform) override;

	// Put the hallway's viewer spot at FloorLocation, facing Yaw.
	void PlaceAt(const FVector& FloorLocation, float Yaw);

	void SetHallVisible(bool bVisible);

	// Must match the layout's WallHalfWidthCm, so frames hang just in front of the walls.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway", meta = (ClampMin = "100"))
	float WallHalfWidthCm = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway", meta = (ClampMin = "500"))
	float HallLengthCm = 3000.0f;

	// How far the closed wall sits behind the viewer.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway", meta = (ClampMin = "60"))
	float BackWallDistanceCm = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway", meta = (ClampMin = "220"))
	float CeilingHeightCm = 340.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway", meta = (ClampMin = "100"))
	float PilasterSpacingCm = 420.0f;

	// Colours, linear. A warm gallery: soft putty walls lit from above, dark oak floor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor WallTopColor = FLinearColor(0.30f, 0.27f, 0.23f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor WallBottomColor = FLinearColor(0.15f, 0.13f, 0.11f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor PilasterColor = FLinearColor(0.11f, 0.095f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor FloorColor = FLinearColor(0.06f, 0.045f, 0.033f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor RunnerColor = FLinearColor(0.16f, 0.075f, 0.055f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor CeilingColor = FLinearColor(0.10f, 0.09f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory Room|Hallway|Look")
	FLinearColor EndGlowColor = FLinearColor(0.95f, 0.82f, 0.62f);

protected:
	virtual void BeginPlay() override;

private:
	void LayOutSurfaces();
	void ApplyMaterials();

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> Floor;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> Runner;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> Ceiling;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> LeftWall;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> RightWall;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> BackWall;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UStaticMeshComponent> EndGlow;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Hallway")
	TObjectPtr<UInstancedStaticMeshComponent> Pilasters;
};
