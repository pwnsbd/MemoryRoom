// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Interaction/MemoryRoomPressable.h"
#include "MemoryRoomMenuTableActor.generated.h"

class UBoxComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;
class AMemoryRoomManager;

/**
 * Pure maths for the menu table (no world access), so it can be tested with made-up input.
 * Table space: the table's +X points away from the player, +Y to the player's right, the
 * actor origin sits on the floor under the table centre.
 */
struct MEMORYROOM_API FMemoryRoomMenuTableMath
{
	// Where the table stands when summoned: DistanceCm from the head (horizontally), turned
	// SideAngleDeg from the view yaw (negative = left), on the floor, facing away from the player.
	static FTransform ComputeSummonTransform(const FVector& HeadLocation, float HeadYawDeg, float FloorZ, float DistanceCm, float SideAngleDeg);

	// A summon brings the table back when it is farther than MaxDistanceCm or behind the player.
	static bool NeedsResummon(const FVector& TableLocation, const FVector& HeadLocation, float HeadYawDeg, float MaxDistanceCm);

	// Press dip: 0 at the start, -DipCm at half time, back to 0 at DurationSeconds and after.
	static float PressDipCm(float AgeSeconds, float DipCm, float DurationSeconds);

	// Appear blend 0..1 to (rise offset cm, uniform scale). 0 = hidden pose, 1 = rest.
	static void AppearPose(float Blend, float RiseCm, float MinScale, float& OutOffsetCm, float& OutScale);
};

/** What one object on the table does. Each calls the same function as the panel row. */
enum class EMemoryRoomMenuTableAction : uint8
{
	SpaceMeadow,
	SpaceHallway,
	SpaceAlbumRoom,
	TimeOfDay,
	ChooseFolder,
	ReloadPhotos,
	ResetView,
	JumpToNewest
};

/** One pressable object (runtime only; components are also held in AMemoryRoomMenuTableActor::Parts). */
struct FMemoryRoomMenuTableItem
{
	EMemoryRoomMenuTableAction Action = EMemoryRoomMenuTableAction::ResetView;
	int32 Row = 0;
	USceneComponent* Pivot = nullptr;
	UBoxComponent* HitBox = nullptr;
	TArray<UMaterialInstanceDynamic*> Mids;
	TArray<FLinearColor> BaseColors;
	float RestZ = 0.f;
	float ExtraRaiseCm = 0.f;      // current space card sits raised
	float HoverLift = 0.f;         // 0..1
	double HoverStartSeconds = -1.0;
	bool bHoverSoundPlayed = false;
	double PressStartSeconds = -1.0;
	float AppliedBrightness = 1.f;
};

/**
 * The scene as menu (T12, behind mr.Menu.Table): a small table of objects the player points at
 * to do what the floating panel does. Spawned and toggled by UMemoryRoomMenuTableSubsystem.
 * Only the object hit boxes collide; the table itself never blocks a pointer trace.
 */
UCLASS()
class MEMORYROOM_API AMemoryRoomMenuTableActor : public AActor, public IMemoryRoomPressable
{
	GENERATED_BODY()

public:
	AMemoryRoomMenuTableActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// IMemoryRoomPressable
	virtual bool IsPressableComponent(const UPrimitiveComponent* Component) const override;
	virtual void SetPressableHover(const UPrimitiveComponent* Component) override;
	virtual bool PressPressable() override;

	// Places the table for the player's current view (or keeps its place) and plays the rise.
	void Summon(bool bForcePlace);
	void Dismiss();
	bool IsShown() const { return bShown; }
	bool IsPlaced() const { return bPlaced; }
	// True when a summon now would move it (too far, behind, or never placed).
	bool WantsReplace() const;

	// --- Placement (artist.md keeper's table; seated values for the Album Room) ---
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	float StandingDistanceCm = 120.f;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	float StandingSideAngleDeg = -35.f;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	float StandingTopHeightCm = 82.f;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	// Album Room: to the left of the armchair. The right side holds the whiskey side table and the
	// fireplace, and straight ahead is the album stand.
	float SeatedDistanceCm = 90.f;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	float SeatedSideAngleDeg = -75.f;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	float SeatedTopHeightCm = 55.f;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table")
	float ResummonDistanceCm = 400.f;

	// Artist meshes can replace the primitives later (soft, loaded at BeginPlay only when set).
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table|Art")
	TSoftObjectPtr<UStaticMesh> TableMeshOverride;
	UPROPERTY(EditAnywhere, Category = "Memory Room|Menu Table|Art")
	TSoftObjectPtr<UStaticMesh> CrateMeshOverride;

private:
	UStaticMeshComponent* AddPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& CenterCm, const FVector& SizeCm, const FLinearColor& Color, const FRotator& Rotation, FMemoryRoomMenuTableItem* Item);
	UTextRenderComponent* AddLabel(USceneComponent* Parent, const FString& Text, const FVector& LocationCm, const FRotator& Rotation, float WorldSize, const FLinearColor& Color);
	FMemoryRoomMenuTableItem& AddItem(EMemoryRoomMenuTableAction Action, int32 Row, const FVector& PivotCm, const FVector& HitCenterCm, const FVector& HitSizeCm);
	void BuildTable(float TopHeightCm);
	void SetHitBoxesEnabled(bool bEnabled);
	void RefreshCurrentSpaceCard();
	void RunAction(const FMemoryRoomMenuTableItem& Item, bool bFromHand);
	void StepTimeOfDay(AMemoryRoomManager* Manager);
	void OpenPanelForFolders();
	AMemoryRoomManager* FindManager() const;
	bool IsHandPointerActive() const;
	bool GetHead(FVector& OutHead, float& OutYawDeg, float& OutFloorZ, bool bSeated) const;
	bool IsSeatedSpace() const;
	void WakeTick();

	UPROPERTY()
	TObjectPtr<USceneComponent> FloorRoot;
	UPROPERTY()
	TObjectPtr<USceneComponent> AnimRoot;
	UPROPERTY()
	TArray<TObjectPtr<UPrimitiveComponent>> Parts;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	TArray<FMemoryRoomMenuTableItem> Items;
	TWeakObjectPtr<const UPrimitiveComponent> HoveredBox;
	float BuiltTopHeightCm = -1.f;
	bool bShown = false;
	bool bPlaced = false;
	float AppearBlend = 0.f;
	double LastSpaceRequestSeconds = -10.0;
};

/** Spawns the menu table on demand and takes the menu toggle while mr.Menu.Table is 1. */
UCLASS()
class MEMORYROOM_API UMemoryRoomMenuTableSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// True when mr.Menu.Table is 1 and the table took this toggle (the panel must not open).
	static bool TryToggleTable(const UObject* WorldContext);
	static bool IsTableEnabled();

	void ToggleTable();
	// Removes the table (kill switch turned off while shown).
	void RemoveTable();

private:
	TWeakObjectPtr<AMemoryRoomMenuTableActor> Table;
	double LastToggleSeconds = -10.0;
};
