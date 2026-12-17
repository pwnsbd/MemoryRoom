// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "MemoryRoomAlbumRoomAnchor.generated.h"

class AMemoryRoomAlbumBookActor;

/**
 * Sets the Album Room up when it starts: seats the player and puts the photo album on its stand.
 *
 * At BeginPlay, and only while the active space is the Album Room, it finds the map's target
 * points tagged AlbumRoomSeat (expected at 0,0,0) and AlbumStandAnchor (expected at 50,0,85,
 * pitch 20), moves the player's pawn to the seat and spawns one AMemoryRoomAlbumBookActor at the
 * stand. A missing tag logs one warning and falls back to the expected values.
 *
 * Spawn it by class from code (World->SpawnActor<AMemoryRoomAlbumRoomAnchor>) or place it in the map.
 *
 * Console: mr.Album.Enabled (1). At 0 the anchor only seats the player and spawns no book.
 * mr.Album.SeatedEyeCm (120) is the eye height above the seat; 0 leaves the pawn's height alone.
 */
UCLASS(Blueprintable, ClassGroup = "Memory Room")
class MEMORYROOM_API AMemoryRoomAlbumRoomAnchor : public AActor
{
	GENERATED_BODY()

public:
	AMemoryRoomAlbumRoomAnchor();

	// The first anchor in the world, or null. Warns when several exist.
	static AMemoryRoomAlbumRoomAnchor* Find(UWorld* World);

	AMemoryRoomAlbumBookActor* GetBook() const { return Book; }

	// The book class to spawn; set it to a Blueprint subclass to dress the book.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album")
	TSubclassOf<AMemoryRoomAlbumBookActor> BookClass;

	// Used when no target point is tagged AlbumRoomSeat. Expected values from the AlbumRoom map.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album")
	FTransform FallbackSeat = FTransform::Identity;

	// Used when no target point is tagged AlbumStandAnchor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album")
	FTransform FallbackStand = FTransform(FRotator(20.0f, 0.0f, 0.0f), FVector(50.0f, 0.0f, 85.0f));

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Moves the pawn to the seat. False when there is no pawn yet.
	bool SeatPlayer();
	// One-time correction of the pawn's height so the eyes sit at the seated eye height.
	void AdjustEyeHeight();
	void SpawnBook();

	UPROPERTY(Transient)
	TObjectPtr<AMemoryRoomAlbumBookActor> Book;

	FTransform SeatTransform = FTransform::Identity;
	FTransform StandTransform = FTransform::Identity;
	FTimerHandle SeatRetryTimer;
	FTimerHandle EyeTimer;
	int32 SeatRetries = 0;
};
