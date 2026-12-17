// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/MemoryRoomPressable.h"
#include "Interaction/MemoryRoomSelectionComponent.h" // EMemoryRoomHand
#include "Shared/MemoryRoomOvernightTypes.h"
#include "TimerManager.h"
#include "MemoryRoomAlbumBookActor.generated.h"

class AMemoryPhotoActor;
class AMemoryRoomManager;
class FMemoryRoomAlbumLayout;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * The photo album in the Album Room: an open book on its stand that shows the photo library as
 * collage spreads (FMemoryRoomAlbumLayout) and turns pages in about 0.35 s.
 *
 * The actor's transform is the book space of the layout: origin on the page surface at the spine,
 * X up the page (away from the reader), Y to the right across the spread, Z out of the page. Put it
 * at the stand anchor (AMemoryRoomAlbumRoomAnchor does).
 *
 * Built from engine basic shapes (two page planes, a turning leaf, a cover); ArtistBookMesh swaps
 * the cover and spine for an authored mesh. Prints are the manager's photo actors, found by their
 * assigned photo index; the book places the ones that are Home on the open spread and gives each a
 * FMemoryRoomPhotoHome so a released print returns to its slot.
 *
 * Input: two invisible corner boxes on the page edges the laser can click (IMemoryRoomPressable),
 * HandleStickInput for a thumbstick, NextPage / PrevPage for anything else (the hand input
 * component's swipe intent while mr.Hands.PageSwipe is 1).
 *
 * Console: mr.Album.Enabled (1) is read by the anchor. mr.Hands.Throw / mr.Hands.PlaceInSpace
 * decide whether a thrown or placed print may stay in the air.
 */
UCLASS(Blueprintable, ClassGroup = "Memory Room")
class MEMORYROOM_API AMemoryRoomAlbumBookActor : public AActor, public IMemoryRoomPressable
{
	GENERATED_BODY()

public:
	AMemoryRoomAlbumBookActor();

	virtual void Tick(float DeltaSeconds) override;

	// The first book in the world, or null.
	static AMemoryRoomAlbumBookActor* Find(UWorld* World);

	// One page forward / back. Calls while a page is turning queue up (up to a few) and turn quicker.
	UFUNCTION(BlueprintCallable, Category = "Memory Room|Album")
	void NextPage();

	UFUNCTION(BlueprintCallable, Category = "Memory Room|Album")
	void PrevPage();

	// Turns (one page at a time) until this spread is open.
	UFUNCTION(BlueprintCallable, Category = "Memory Room|Album")
	void GoToSpread(int32 Spread);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory Room|Album")
	int32 GetOpenSpread() const { return OpenSpread; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory Room|Album")
	bool IsTurning() const { return bTurning; }

	// A thumbstick X value: past 0.7 turns one page, then the stick must come back under 0.3.
	// Positive = next. Any wiring that has the stick value can call this each frame.
	UFUNCTION(BlueprintCallable, Category = "Memory Room|Album")
	void HandleStickInput(float AxisX);

	// Whether a print on page side `bRightPage` of `PhotoSpread` shows while the book is in the given
	// state: open on OpenSpread, or turning from TurnFrom to TurnTo (forward when TurnTo > TurnFrom),
	// with the swap at mid-turn. Pure; the actor and the tests use the same rule.
	// Forward: before the swap the old left page shows (the old right page rides the leaf); after
	// the swap the new right page shows; the new left page shows when the turn ends. Back mirrors it.
	static bool IsPrintVisible(int32 PhotoSpread, bool bRightPage, int32 OpenSpread, bool bTurning, int32 TurnFrom, int32 TurnTo, bool bSwapped);

	// A mesh made by the artist for the cover and spine. When it loads, the basic cover shapes hide.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album")
	TSoftObjectPtr<UStaticMesh> ArtistBookMesh;

	// Hide map actors showing SM_MR_AlbumOpen_* meshes at the stand (the greybox album), because
	// this actor draws the pages itself.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album")
	bool bHideMapAlbumHalves = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album", meta = (ClampMin = "0.05", Units = "s"))
	float PageTurnSeconds = 0.35f;

	// Each queued page turn after the first takes this long.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Album", meta = (ClampMin = "0.05", Units = "s"))
	float RiffleSeconds = 0.18f;

	// --- IMemoryRoomPressable (the laser clicks the corner boxes) ---
	virtual bool IsPressableComponent(const UPrimitiveComponent* Component) const override;
	virtual void SetPressableHover(const UPrimitiveComponent* Component) override;
	virtual bool PressPressable() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// The layout that decides slots: the manager's album layout when it has one, else our own.
	const FMemoryRoomAlbumLayout* ResolveLayout();
	AMemoryRoomManager* ResolveManager();
	int32 GetSpreadCount();

	// Finds the prints, refreshes homes and positions, shows and hides by the current state.
	void SyncPrints();
	void ApplyVisibility();
	void StartTurn(int32 To);
	void FinishTurn();
	void SetLeafAngle(float Degrees);
	void UpdateSelectionBinding();

	void HandlePhotoGrabbed(AMemoryPhotoActor* Photo, EMemoryRoomHand Hand);
	void HandlePhotoReleased(AMemoryPhotoActor* Photo, EMemoryRoomReleaseKind Kind, EMemoryRoomHand Hand);

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UStaticMeshComponent> LeftPage;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UStaticMeshComponent> RightPage;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UStaticMeshComponent> Cover;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UStaticMeshComponent> Spine;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<USceneComponent> LeafPivot;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UStaticMeshComponent> Leaf;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UBoxComponent> NextCorner;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Album")
	TObjectPtr<UBoxComponent> PrevCorner;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ArtistMeshComponent;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PageMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoverMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> HiddenMapActors;

	TWeakObjectPtr<AMemoryRoomManager> CachedManager;
	TWeakObjectPtr<UMemoryRoomSelectionComponent> BoundSelection;
	FDelegateHandle GrabbedHandle;
	FDelegateHandle ReleasedHandle;
	FTimerHandle SyncTimer;

	// Our own layout, used when the manager has no album layout (shared pointer keeps this header
	// free of the layout include).
	TSharedPtr<FMemoryRoomAlbumLayout> OwnLayout;
	int32 OwnLayoutPhotoCount = INDEX_NONE;

	// What was last applied to each print: skips re-applying an unchanged home every sync.
	TMap<TWeakObjectPtr<AMemoryPhotoActor>, FTransform> AppliedHome;
	TMap<TWeakObjectPtr<AMemoryPhotoActor>, bool> AppliedVisible;

	// Photos on the open spread, then the spreads either side; handed to the manager each sync.
	TArray<int32> WantedPhotos;

	const UPrimitiveComponent* HoveredCorner = nullptr;

	int32 OpenSpread = 0;
	int32 TargetSpread = 0;
	bool bTurning = false;
	bool bSwapped = false;
	int32 TurnFrom = 0;
	int32 TurnTo = 0;
	float TurnElapsed = 0.0f;
	float TurnDuration = 0.35f;
	bool bStickArmed = true;
};
