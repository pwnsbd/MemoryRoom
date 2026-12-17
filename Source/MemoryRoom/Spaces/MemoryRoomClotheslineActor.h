// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Layout/MemoryRoomClotheslineLayout.h"
#include "MemoryRoomClotheslineActor.generated.h"

class AMemoryPhotoActor;
class AMemoryRoomManager;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
enum class EMemoryRoomSpace : uint8;

/**
 * The Meadow clothesline you can see: wooden posts, two tiers of sagging rope and a pair of pegs
 * at every print's hang point. It only draws; every position comes from FMemoryRoomClotheslineLayout
 * (the same functions the prints are placed with), so prints and pegs always agree.
 *
 * Built from engine basic shapes, one instanced component per kind, no collision, no shadows.
 * The soft mesh references let artist meshes (SourceArt SM_MR_*) replace the shapes later; an
 * override mesh must be centred on its pivot and long axis up (Z), and is scaled to the same size.
 */
UCLASS(NotBlueprintable)
class MEMORYROOM_API AMemoryRoomClotheslineActor : public AActor
{
	GENERATED_BODY()

public:
	AMemoryRoomClotheslineActor();

	virtual void BeginPlay() override;

	// Redraws everything for one page of each tier. Lower may be null (one tier). Posts are
	// skipped when the level's own tagged posts already have meshes.
	void Redraw(const FMemoryRoomClotheslineLayout& Upper, const FMemoryRoomClotheslineLayout* Lower, int32 UpperPage, int32 LowerPage, bool bDrawPosts);

	// Looks (artist.md): weathered timber posts, jute rope, wooden pegs. Centimetres.
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	float PostWidthCm = 8.0f;
	// Full post height; PostSinkCm of it is below the ground.
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	float PostHeightCm = 220.0f;
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	float PostSinkCm = 30.0f;
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	float RopeDiameterCm = 0.8f;
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	int32 RopeSegmentsPerSpan = 12;
	// Peg: along the print's width, depth, then height.
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	FVector PegSizeCm = FVector(1.4f, 1.0f, 7.2f);
	// How far the peg's bottom reaches below the print's top edge.
	UPROPERTY(EditAnywhere, Category = "Clothesline|Size")
	float PegClampCm = 2.5f;

	// Artist replacements; empty = the engine basic shape.
	UPROPERTY(EditAnywhere, Category = "Clothesline|Art")
	TSoftObjectPtr<UStaticMesh> PostMeshOverride;
	UPROPERTY(EditAnywhere, Category = "Clothesline|Art")
	TSoftObjectPtr<UStaticMesh> RopeMeshOverride;
	UPROPERTY(EditAnywhere, Category = "Clothesline|Art")
	TSoftObjectPtr<UStaticMesh> PegMeshOverride;

private:
	static FVector UnitScaleOf(const UStaticMesh* Mesh);
	void ApplyOverride(UInstancedStaticMeshComponent* Component, const TSoftObjectPtr<UStaticMesh>& Override);
	void TintComponent(UInstancedStaticMeshComponent* Component, const FLinearColor& Color);
	void AddTier(const FMemoryRoomClotheslineLayout& Layout, int32 Page, TArray<FTransform>& OutRope, TArray<FTransform>& OutPegs) const;

	UPROPERTY(VisibleAnywhere, Category = "Clothesline")
	TObjectPtr<UInstancedStaticMeshComponent> PostInstances;
	UPROPERTY(VisibleAnywhere, Category = "Clothesline")
	TObjectPtr<UInstancedStaticMeshComponent> RopeInstances;
	UPROPERTY(VisibleAnywhere, Category = "Clothesline")
	TObjectPtr<UInstancedStaticMeshComponent> PegInstances;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BasicMaterial;

	// Instance scale for a 1 cm size on each axis, per kind (a basic shape is 100 cm wide).
	FVector PostUnit = FVector(0.01f);
	FVector RopeUnit = FVector(0.01f);
	FVector PegUnit = FVector(0.01f);
};

/**
 * The manager's private spaces and clothesline state (the friend struct named in the manager's
 * header). Declared here so AMemoryRoomManager.cpp's layout pass can call it; defined in
 * Space/MemoryRoomManagerSpaces.cpp. Created on first use, so with mr.Meadow.Layout 0 it never
 * exists and nothing changes.
 */
struct FMemoryRoomManagerOvernightSpaces
{
	// The second (lower) rope tier. The upper tier is the layout GetInterfaceLayout() returns.
	FMemoryRoomClotheslineLayout Lower;
	// Display scale per photo: the print's long photo edge comes out at 36 cm.
	TArray<float> PhotoScales;
	TSet<TWeakObjectPtr<AMemoryPhotoActor>> Hanging;

	bool bBuilt = false;
	bool bActive = false;
	bool bPostsHaveMeshes = false;
	uint32 BuiltKey = 0;
	int32 DrawnUpperPage = INDEX_NONE;
	int32 DrawnLowerPage = INDEX_NONE;
	// The upper tier (inside the manager's overnight state); valid during a layout pass only.
	FMemoryRoomClotheslineLayout* Upper = nullptr;
	// What the previous poll of "is the clothesline wanted" said.
	bool bWanted = false;

	static FMemoryRoomManagerOvernightSpaces& Get(AMemoryRoomManager& M);

	// --- Album Room ---
	static bool IsAlbumWorld(const UWorld* World);
	// True when the map opened is the Album Room map and the saved space is the Album Room.
	static bool StartsInAlbumRoom(const AMemoryRoomManager& M);
	static void EnterAlbumRoom(AMemoryRoomManager& M);
	static void EnsureAlbumAnchor(AMemoryRoomManager& M);

	// --- Clothesline (called from the manager's layout pass) ---
	// True once per change of "clothesline wanted" (CVar or space), so the layout pass runs.
	static bool ConsumeLayoutModeChange(AMemoryRoomManager& M);
	// Spawns, rebuilds and redraws when the clothesline is wanted, tears it down when it is not.
	// Returns true when prints should take clothesline slots this pass.
	static bool PrepareClothesline(AMemoryRoomManager& M, int32 TotalPhotos);
	static float GetClothesScroll(AMemoryRoomManager& M);
	static void GetClothesVisibleRange(AMemoryRoomManager& M, float Scroll, int32& OutFirst, int32& OutLast);
	static void EvaluateClothes(AMemoryRoomManager& M, int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot);
	static float GetClothesBaseScale(AMemoryRoomManager& M, int32 PhotoIndex);
	static FTransform MakeClothesTransform(const AMemoryRoomManager& M, const FMemoryRoomLayoutSlot& Slot);
	static void ApplyClothesPrint(AMemoryRoomManager& M, AMemoryPhotoActor* Photo, int32 PhotoIndex, const FTransform& World);
	static void Deactivate(AMemoryRoomManager& M);
};
