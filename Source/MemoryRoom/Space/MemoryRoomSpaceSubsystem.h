// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MemoryRoomSpaceSubsystem.generated.h"

class AMemoryRoomFadeActor;

/** The places Memory Room can show your photos in. */
UENUM(BlueprintType)
enum class EMemoryRoomSpace : uint8
{
	// The open clearing with the spiral of photos. You can walk and turn here.
	Meadow,
	// The infinity hallway. You stay still; the frames slide along the walls.
	Hallway
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMemoryRoomSpaceChangedSignature, EMemoryRoomSpace, NewSpace, bool, bInstant);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMemoryRoomStillModeChangedSignature, bool, bStillMode);

/**
 * Owns which space is showing and moves between them.
 *
 * A switch never moves the camera in view: the view fades to dark paper, the space swaps
 * while nothing is visible, and the view fades back in. Listeners (the manager, the wrist
 * dial) do the actual swap in OnSpaceChanged, which fires at the darkest point.
 *
 * Also keeps the hallway's Still mode (photos dissolve between stops instead of sliding),
 * and saves both, so Memory Room opens the way it was left.
 */
UCLASS()
class MEMORYROOM_API UMemoryRoomSpaceSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UMemoryRoomSpaceSubsystem* Get(const UObject* WorldContext);

	// --- UTickableWorldSubsystem ---
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	UFUNCTION(BlueprintPure, Category = "Memory Room|Space")
	EMemoryRoomSpace GetCurrentSpace() const;

	// Fade out, swap to Space, fade in. Ignored while a switch is already running or when
	// Space is already showing.
	UFUNCTION(BlueprintCallable, Category = "Memory Room|Space")
	void RequestSpace(EMemoryRoomSpace Space);

	UFUNCTION(BlueprintCallable, Category = "Memory Room|Space")
	void ToggleSpace();

	UFUNCTION(BlueprintPure, Category = "Memory Room|Space")
	bool IsSwitching() const { return Phase != EPhase::Idle; }

	UFUNCTION(BlueprintPure, Category = "Memory Room|Space")
	bool IsStillMode() const;

	UFUNCTION(BlueprintCallable, Category = "Memory Room|Space")
	void SetStillMode(bool bInStillMode);

	// Play a short dip to dark and back with no space change. The hallway's Still mode uses it
	// to swap photos while nothing is visible. OnDark runs at the darkest point.
	void PlayDip(float OutSeconds, float InSeconds, TFunction<void()> OnDark);

	// 0 = clear, 1 = fully dark. Read by the fade actor.
	float GetFadeAmount() const { return FadeAmount; }

	static FText GetSpaceDisplayName(EMemoryRoomSpace Space);

	// Fires at the darkest point of a switch (bInstant false). The space Memory Room opens in
	// is not broadcast: whoever sets up the scene reads GetCurrentSpace at BeginPlay.
	UPROPERTY(BlueprintAssignable, Category = "Memory Room|Space")
	FMemoryRoomSpaceChangedSignature OnSpaceChanged;

	UPROPERTY(BlueprintAssignable, Category = "Memory Room|Space")
	FMemoryRoomStillModeChangedSignature OnStillModeChanged;

	// Timing of a space switch. Slow enough to read as calm, short enough not to feel like a
	// loading screen.
	float SwitchFadeOutSeconds = 0.35f;
	float SwitchHoldSeconds = 0.08f;
	float SwitchFadeInSeconds = 0.45f;

private:
	enum class EPhase : uint8
	{
		Idle,
		FadingOut,
		Holding,
		FadingIn
	};

	void EnsureLoaded() const;
	void Save() const;
	void EnsureFadeActor();
	void StartPhase(EPhase NewPhase, float Seconds);
	void ApplyFadeToActor();

	mutable bool bLoaded = false;
	mutable EMemoryRoomSpace CurrentSpace = EMemoryRoomSpace::Meadow;
	mutable bool bStillMode = false;

	EPhase Phase = EPhase::Idle;
	float PhaseElapsed = 0.0f;
	float PhaseSeconds = 0.0f;
	float FadeAmount = 0.0f;
	float FadeInSecondsForThisDip = 0.0f;
	EMemoryRoomSpace PendingSpace = EMemoryRoomSpace::Meadow;
	bool bPendingSpaceChange = false;
	TFunction<void()> PendingDarkCallback;

	TWeakObjectPtr<AMemoryRoomFadeActor> FadeActor;
};
