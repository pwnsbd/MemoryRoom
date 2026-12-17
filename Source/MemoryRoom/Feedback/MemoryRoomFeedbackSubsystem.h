// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/PimplPtr.h"
#include "Shared/MemoryRoomOvernightTypes.h"
#include "MemoryRoomFeedbackSubsystem.generated.h"

class UDataTable;
class UMemoryRoomThemeAsset;

DECLARE_LOG_CATEGORY_EXTERN(LogMemoryRoomFeedback, Log, All);

// Private bus state (debounce times, haptic spacing per hand); defined in the .cpp.
struct FMemoryRoomFeedbackSubsystemState;

/** Counters for tests and logs: what the bus did with the calls it got. */
struct FMemoryRoomFeedbackStats
{
	int32 Requests = 0;
	int32 SoundsFromTable = 0;
	int32 SoundsFromTheme = 0;
	int32 Debounced = 0;
	int32 HapticsPlayed = 0;
	int32 HapticsSkippedHandSource = 0;
	int32 HapticsDropped = 0;
};

/**
 * One feedback bus: an event becomes a sound variant and, for controllers, a haptic
 * (architecture.md section 5).
 *
 * Rows come from the feedback table (row name = event name); with no table or no row the theme's
 * single cue slots play, so the app sounds as before. Debounced per (event, hand); one haptic per
 * hand per 40 ms; bare hands get sound only.
 *
 * Console: mr.Feedback.Enabled (1), mr.Feedback.Haptics (1), mr.Feedback.HapticGain (0.6).
 */
UCLASS()
class MEMORYROOM_API UMemoryRoomFeedbackSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UMemoryRoomFeedbackSubsystem();

	static UMemoryRoomFeedbackSubsystem* Get(const UObject* WorldContext);

	// --- UWorldSubsystem ---
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// False => bus off (CVar): call sites play their old theme cue instead.
	bool IsEnabled() const;

	// Ctx.Location == ZeroVector => haptic only, no sound.
	void Play(EMemoryRoomFeedback Event, const FMemoryRoomFeedbackContext& Ctx);

	UFUNCTION(BlueprintCallable, Category = "Memory Room|Feedback")
	void PlayAt(EMemoryRoomFeedback Event, FVector Location, EControllerHand Hand);

	// Rows are FMemoryRoomFeedbackRow. Null => theme fallback only.
	void SetTable(UDataTable* Table);
	void SetThemeFallback(const UMemoryRoomThemeAsset* Theme);

	const FMemoryRoomFeedbackStats& GetStats() const { return Stats; }

	// Tests only: replaces the world clock used for debounce and haptic spacing. Empty => world time.
	void SetTimeSourceForTests(TFunction<double()> InTimeSource);

private:
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> FeedbackTable = nullptr;

	TWeakObjectPtr<const UMemoryRoomThemeAsset> ThemeFallback;

	// Sounds, attenuations and haptic effects loaded from soft row references, kept alive here.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedAssets;

	FMemoryRoomFeedbackStats Stats;

	TFunction<double()> TimeSourceForTests;

	TPimplPtr<FMemoryRoomFeedbackSubsystemState> State;
};
