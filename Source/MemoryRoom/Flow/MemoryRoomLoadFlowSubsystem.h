// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/PimplPtr.h"
#include "Shared/MemoryRoomOvernightTypes.h"
#include "MemoryRoomLoadFlowSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogMemoryRoomFlow, Log, All);

// Fires on every phase change of a covered reload (Idle included, at the end).
DECLARE_MULTICAST_DELEGATE_TwoParams(FMemoryRoomLoadPhaseChanged, EMemoryRoomLoadPhase /*NewPhase*/, EMemoryRoomLoadReason /*Reason*/);

// Private run state of the flow; defined in the .cpp.
struct FMemoryRoomLoadFlowSubsystemState;

/**
 * Covers a photo reload so nobody sees prints pop in (architecture.md section 2).
 *
 * One machine, two looks: PrintReveal turns the old prints face-down and lets the new ones flip
 * face-up as their textures land; DarkCover holds the view dark through the space subsystem.
 * Idle -> Covering -> Clearing -> Loading -> Revealing -> Idle, with a watchdog so it never sticks.
 *
 * Console: mr.LoadFlow.Enabled (1), mr.LoadFlow.Mode (0 PrintReveal, 1 DarkCover), mr.LoadFlow.MinReady (8).
 */
UCLASS()
class MEMORYROOM_API UMemoryRoomLoadFlowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UMemoryRoomLoadFlowSubsystem();

	static UMemoryRoomLoadFlowSubsystem* Get(const UObject* WorldContext);

	// --- UTickableWorldSubsystem ---
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// False => flow off (CVar): the caller does the old direct reload. OnSwap runs once: in DarkCover
	// at full dark, in PrintReveal after the old prints have turned face-down. It must clear and start
	// the load. Begin while busy reuses the current cover and swaps again.
	bool BeginReload(EMemoryRoomLoadReason Reason, EMemoryRoomLoadMode Mode, TFunction<void()> OnSwap);

	// Manager reports load progress: textures ready so far out of Total.
	void NotifyPhotoReady(int32 Ready, int32 Total);
	void NotifyLoadFinished(int32 Total);

	EMemoryRoomLoadPhase GetPhase() const;
	EMemoryRoomLoadMode GetMode() const;

	// The manager asks when spawning a print: true => spawn visible and face-down.
	bool ShouldSpawnFaceDown() const;

	FMemoryRoomLoadPhaseChanged OnPhaseChanged;

	// Cover 0.30 s, MinDark 0.10 s, MinReady 8, LoadTimeout 4 s, Reveal 0.45 s, Watchdog 7 s.
	FMemoryRoomLoadFlowConfig Config;

private:
	TPimplPtr<FMemoryRoomLoadFlowSubsystemState> State;
};
