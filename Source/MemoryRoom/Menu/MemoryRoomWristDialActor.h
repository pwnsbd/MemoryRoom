// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/MemoryRoomPressable.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "MemoryRoomWristDialActor.generated.h"

class AMemoryRoomManager;
class AMemoryRoomMenuActor;
class AMemoryRoomSkyDomeActor;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTextRenderComponent;
class UTexture2D;

// What each card on the dial does.
UENUM()
enum class EMemoryRoomDialCard : uint8
{
	// Switch between the meadow and the hallway.
	Space,
	// Open the album and settings board.
	Album,
	// Cycle dawn, sunset and night.
	Light,
	// Hallway Still mode: frames dissolve between stops instead of sliding.
	Still,
	// Send every photo you placed around the room back to the gallery.
	Tidy,
	Count UMETA(Hidden)
};

/**
 * The wrist dial: one round face on the left wrist that replaces the row of pucks.
 *
 * Closed, it is a small photo-paper disc that shows where you are and the light. Point at it
 * and pull the trigger and it opens a fan of photo-paper cards above it, each one a print with
 * a caption, which develop in like a print in a tray. Pressing a card does one thing and, for
 * anything that changes the room, closes the fan.
 *
 * It sits in one fixed spot on the controller, so there is nothing to place or adjust, and it
 * turns to face you so the captions stay upright at any wrist angle.
 *
 * Every surface is the unlit glass base material fed a tiny painted texture, the same way the
 * rest of Memory Room's UI is built, so it needs no art assets.
 */
UCLASS(Blueprintable)
class MEMORYROOM_API AMemoryRoomWristDialActor : public AActor, public IMemoryRoomPressable
{
	GENERATED_BODY()

public:
	AMemoryRoomWristDialActor();

	static AMemoryRoomWristDialActor* FindOrSpawn(UWorld* World, TSubclassOf<AMemoryRoomWristDialActor> DialClass = nullptr);

	virtual void Tick(float DeltaSeconds) override;

	// --- IMemoryRoomPressable ---
	virtual bool IsPressableComponent(const UPrimitiveComponent* Component) const override;
	virtual void SetPressableHover(const UPrimitiveComponent* Component) override;
	virtual bool PressPressable() override;

	UFUNCTION(BlueprintCallable, Category = "Memory Room|Wrist Dial")
	void OpenDial();

	UFUNCTION(BlueprintCallable, Category = "Memory Room|Wrist Dial")
	void CloseDial();

	UFUNCTION(BlueprintPure, Category = "Memory Room|Wrist Dial")
	bool IsDialOpen() const { return bOpen; }

	// Matched against the pawn's scene components by name, like the older pucks.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial")
	FName AttachControllerNameFilter = TEXT("Left");

	// Where the face sits on the controller, in its grip-pose axes: +Z toward the wrist. The
	// same spot the first puck used, which testing showed clear of the hand's own work.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial")
	FVector AttachRelativeLocation = FVector(2.0f, 0.0f, 7.0f);

	// Scales the whole dial. At 1 the face is 6 cm across and each card about 5 by 6.5 cm.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial", meta = (ClampMin = "0.2", ClampMax = "3.0"))
	float DialScale = 1.0f;

	// Closes the fan after this long with nothing hovered. 0 keeps it open.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial", meta = (ClampMin = "0"))
	float AutoCloseSeconds = 6.0f;

	// --- Photo-paper look (linear colours) ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial|Look")
	FLinearColor PaperColor = FLinearColor(0.86f, 0.83f, 0.76f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial|Look")
	FLinearColor InkColor = FLinearColor(0.09f, 0.075f, 0.06f);

	// Caption colour under the pointer: a darkroom safelight red.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial|Look")
	FLinearColor HoverInkColor = FLinearColor(0.55f, 0.12f, 0.06f);

	// How long a print takes to develop after the fan opens.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial|Look", meta = (ClampMin = "0.05"))
	float DevelopSeconds = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory Room|Wrist Dial|Look", meta = (ClampMin = "0.05"))
	float FanOpenSeconds = 0.28f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FDialCard
	{
		EMemoryRoomDialCard Kind = EMemoryRoomDialCard::Space;
		TObjectPtr<USceneComponent> Root;
		TObjectPtr<UStaticMeshComponent> Paper;
		TObjectPtr<UStaticMeshComponent> Print;
		TObjectPtr<UTextRenderComponent> Caption;
		TObjectPtr<UTexture2D> PrintTexture;
		FVector OpenLocation = FVector::ZeroVector;
		float OpenRoll = 0.0f;
		float HoverBlend = 0.0f;
	};

	bool AttachToPlayerController();
	void FaceViewer();
	void BuildMaterials();
	void RefreshFace();
	void RefreshCaptions();
	void TickFan(float DeltaSeconds);
	void SetCardsInteractive(bool bInteractive);
	void PressCard(EMemoryRoomDialCard Kind);
	void PulseHaptics();
	FLinearColor GetPrintTone(EMemoryRoomDialCard Kind) const;
	FText GetCaption(EMemoryRoomDialCard Kind) const;
	FDialCard* FindCard(const UPrimitiveComponent* Component);

	AMemoryRoomSkyDomeActor* ResolveSkyDome();
	AMemoryRoomMenuActor* ResolveMenu();
	AMemoryRoomManager* ResolveManager();

	UFUNCTION()
	void HandleSpaceChanged(EMemoryRoomSpace NewSpace, bool bInstant);

	UFUNCTION()
	void HandleStillModeChanged(bool bStillMode);

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Wrist Dial")
	TObjectPtr<USceneComponent> DialRoot;

	// The closed face: a paper disc on a thin ink rim.
	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Wrist Dial")
	TObjectPtr<UStaticMeshComponent> FaceDisc;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Wrist Dial")
	TObjectPtr<UStaticMeshComponent> FaceRim;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Wrist Dial")
	TObjectPtr<UTextRenderComponent> FaceTitle;

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Wrist Dial")
	TObjectPtr<UTextRenderComponent> FaceSubtitle;

	// Keeps every card component referenced for the garbage collector; Cards holds the same
	// pointers with the per-card state.
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> CardComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> CardTextures;

	TArray<FDialCard> Cards;

	bool bOpen = false;
	bool bAttached = false;
	bool bFaceHovered = false;
	float AttachRetrySeconds = 0.0f;
	float FanBlend = 0.0f;
	float DevelopBlend = 0.0f;
	float IdleSeconds = 0.0f;
	double LastPressSeconds = -1.0;
	int32 HoveredCardIndex = INDEX_NONE;

	TWeakObjectPtr<AMemoryRoomSkyDomeActor> CachedSkyDome;
	TWeakObjectPtr<AMemoryRoomMenuActor> CachedMenu;
	TWeakObjectPtr<AMemoryRoomManager> CachedManager;
	FTimerHandle HapticsTimer;
};
