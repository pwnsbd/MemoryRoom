// Fill out your copyright notice in the Description page of Project Settings.

#include "Flow/MemoryRoomLoadFlowSubsystem.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogMemoryRoomFlow);

static TAutoConsoleVariable<int32> CVarMRLoadFlow_Enabled(
	TEXT("mr.LoadFlow.Enabled"),
	1,
	TEXT("1 = cover photo reloads with the load flow; 0 = reload directly, as before."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRLoadFlow_Mode(
	TEXT("mr.LoadFlow.Mode"),
	0,
	TEXT("0 = prints turn face-down and flip back as textures land (PrintReveal); 1 = always use the dark card (DarkCover)."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRLoadFlow_MinReady(
	TEXT("mr.LoadFlow.MinReady"),
	8,
	TEXT("Photos that must be ready before the reveal starts."),
	ECVF_Default);

// T1 fills this: run state of the flow (the pure machine, timings, OnSwap, counters).
struct FMemoryRoomLoadFlowSubsystemState
{
};

UMemoryRoomLoadFlowSubsystem::UMemoryRoomLoadFlowSubsystem() = default;

UMemoryRoomLoadFlowSubsystem* UMemoryRoomLoadFlowSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UMemoryRoomLoadFlowSubsystem>() : nullptr;
}

void UMemoryRoomLoadFlowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// T1 fills this
}

void UMemoryRoomLoadFlowSubsystem::Deinitialize()
{
	// T1 fills this
	Super::Deinitialize();
}

void UMemoryRoomLoadFlowSubsystem::Tick(float DeltaTime)
{
	// T1 fills this
}

TStatId UMemoryRoomLoadFlowSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMemoryRoomLoadFlowSubsystem, STATGROUP_Tickables);
}

bool UMemoryRoomLoadFlowSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Play worlds only, like the space subsystem it drives.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMemoryRoomLoadFlowSubsystem::BeginReload(EMemoryRoomLoadReason Reason, EMemoryRoomLoadMode Mode, TFunction<void()> OnSwap)
{
	// T1 fills this. Until then the flow is off: the caller reloads directly.
	return false;
}

void UMemoryRoomLoadFlowSubsystem::NotifyPhotoReady(int32 Ready, int32 Total)
{
	// T1 fills this
}

void UMemoryRoomLoadFlowSubsystem::NotifyLoadFinished(int32 Total)
{
	// T1 fills this
}

EMemoryRoomLoadPhase UMemoryRoomLoadFlowSubsystem::GetPhase() const
{
	// T1 fills this
	return EMemoryRoomLoadPhase::Idle;
}

EMemoryRoomLoadMode UMemoryRoomLoadFlowSubsystem::GetMode() const
{
	// T1 fills this
	return EMemoryRoomLoadMode::PrintReveal;
}

bool UMemoryRoomLoadFlowSubsystem::ShouldSpawnFaceDown() const
{
	// T1 fills this
	return false;
}
