// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Layout/MemoryRoomSpiralLayout.h"
#include "MeadowVineHelix.generated.h"

class AMemoryRoomManager;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

DECLARE_LOG_CATEGORY_EXTERN(LogMeadowVine, Log, All);

/**
 * A vine that follows the meadow's photo spiral: instanced stem segments plus instanced leaf
 * cards. It samples the curve through FMemoryRoomSpiralLayout (no copied maths) and takes the
 * centre, rise and photo count from the AMemoryRoomManager in the level.
 *
 * Stem mesh: unit cylinder, 100 cm tall along Z, 100 cm across, pivot at its middle.
 * Leaf mesh: a 100 cm plane facing +Z.
 *
 * It rebuilds on BeginPlay, when the manager reports a new photo count or library, and when a
 * 0.5 s timer sees the spiral settings, centre or last photo offset change. It never ticks.
 */
UCLASS(Blueprintable, ClassGroup = "Memory Room")
class MEMORYROOM_API AMeadowVineHelix : public AActor
{
	GENERATED_BODY()

public:
	AMeadowVineHelix();

	// Points along the spiral (local to its centre at photo height), about SegmentLengthCm apart
	// by straight-line distance, from StartOffset to EndOffset (path units). The first point is
	// the curve at StartOffset; the last may be closer than a full segment. Empty or a single
	// point when EndOffset <= StartOffset.
	static void BuildSamplePoints(const FMemoryRoomSpiralSettings& InSettings, float InStartOffset, float InEndOffset, float InSegmentLengthCm, TArray<FVector>& OutLocalPoints);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Meshes")
	TObjectPtr<UStaticMesh> StemMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Meshes")
	TObjectPtr<UMaterialInterface> StemMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Meshes")
	TObjectPtr<UStaticMesh> LeafMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Meshes")
	TObjectPtr<UMaterialInterface> LeafMaterial;

	// Height of the vine above the photo spiral line, in cm. Negative means half the base photo
	// height plus 14 cm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Shape")
	float VineRiseCm = -1.0f;

	// Path units the vine starts before the first photo and ends after the last.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Shape", meta = (ClampMin = "0.0"))
	float StartMarginUnits = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Shape", meta = (ClampMin = "0.0"))
	float EndMarginUnits = 4.0f;

	// The vine is never longer than this many path units.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Shape", meta = (ClampMin = "1.0"))
	float MaxPathUnits = 75.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Stem", meta = (ClampMin = "5.0"))
	float SegmentLengthCm = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Stem", meta = (ClampMin = "0.1"))
	float StemThicknessCm = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Leaves", meta = (ClampMin = "5.0"))
	float LeafSpacingCm = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Leaves", meta = (ClampMin = "0.1"))
	float LeafSizeCm = 22.0f;

	// Seed for the leaves' yaw, droop, size and offset. Same seed, same vine.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vine|Leaves")
	int32 LeafSeed = 1234;

	// Rebuilds the vine now.
	UFUNCTION(BlueprintCallable, Category = "Vine")
	void RebuildVine();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandlePhotoCountChanged(int32 PhotoCount);

	UFUNCTION()
	void HandleLibraryReloadCompleted(int32 PhotoCount, bool bSuccess);

	// Timer: rebuild only if the inputs differ from the last build.
	void PollForChanges();

	AMemoryRoomManager* FindManager();

	UPROPERTY(VisibleAnywhere, Category = "Vine")
	TObjectPtr<UInstancedStaticMeshComponent> Stem;

	UPROPERTY(VisibleAnywhere, Category = "Vine")
	TObjectPtr<UInstancedStaticMeshComponent> Leaves;

	TWeakObjectPtr<AMemoryRoomManager> Manager;
	FTimerHandle PollTimer;

	// Inputs of the last build, compared by the timer.
	FMemoryRoomSpiralSettings LastSettings;
	FVector LastOrigin = FVector::ZeroVector;
	float LastEndOffset = 0.0f;
	bool bLastHadPhotos = false;
	bool bHasBuilt = false;
	bool bWarnedNoManager = false;
	bool bWarnedNoMesh = false;
};
