// Fill out your copyright notice in the Description page of Project Settings.

#include "Feedback/MemoryRoomFeedbackSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogMemoryRoomFeedback);

static TAutoConsoleVariable<int32> CVarMRFeedback_Enabled(
	TEXT("mr.Feedback.Enabled"),
	1,
	TEXT("1 = sounds and haptics go through the feedback bus; 0 = the old theme cues play directly."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRFeedback_Haptics(
	TEXT("mr.Feedback.Haptics"),
	1,
	TEXT("1 = the feedback bus plays controller haptics; 0 = sound only."),
	ECVF_Default);

static TAutoConsoleVariable<float> CVarMRFeedback_HapticGain(
	TEXT("mr.Feedback.HapticGain"),
	0.6f,
	TEXT("Scales every haptic amplitude the feedback bus plays."),
	ECVF_Default);

// T4 fills this: per (event, hand) last play times, per-hand haptic spacing, timers.
struct FMemoryRoomFeedbackSubsystemState
{
};

UMemoryRoomFeedbackSubsystem::UMemoryRoomFeedbackSubsystem() = default;

UMemoryRoomFeedbackSubsystem* UMemoryRoomFeedbackSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UMemoryRoomFeedbackSubsystem>() : nullptr;
}

void UMemoryRoomFeedbackSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// T4 fills this
}

void UMemoryRoomFeedbackSubsystem::Deinitialize()
{
	// T4 fills this
	Super::Deinitialize();
}

bool UMemoryRoomFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Play worlds only: editor preview worlds have no player to hear or feel anything.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMemoryRoomFeedbackSubsystem::IsEnabled() const
{
	// T4 fills this. Until then the bus is off: call sites keep their old theme cues.
	return false;
}

void UMemoryRoomFeedbackSubsystem::Play(EMemoryRoomFeedback Event, const FMemoryRoomFeedbackContext& Ctx)
{
	// T4 fills this
}

void UMemoryRoomFeedbackSubsystem::PlayAt(EMemoryRoomFeedback Event, FVector Location, EControllerHand Hand)
{
	// T4 fills this
}

void UMemoryRoomFeedbackSubsystem::SetTable(UDataTable* Table)
{
	// T4 fills this
}

void UMemoryRoomFeedbackSubsystem::SetThemeFallback(const UMemoryRoomThemeAsset* Theme)
{
	// T4 fills this
}

void UMemoryRoomFeedbackSubsystem::SetTimeSourceForTests(TFunction<double()> InTimeSource)
{
	// T4 fills this
}
