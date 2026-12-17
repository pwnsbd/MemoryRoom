// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MemoryRoomTravelSubsystem.generated.h"

/** What the next world should do when it opens: which space to show, and whether to start dark. */
struct FMemoryRoomPendingArrival
{
	EMemoryRoomSpace Space = EMemoryRoomSpace::Meadow;
	// Long package name of the map the travel opened, without a PIE prefix.
	FName ExpectedMap = NAME_None;
	bool bArriveDark = true;
};

/** Everything the space subsystem knows when a world opens. */
struct FMemoryRoomStartupInput
{
	// Long package name of the map that opened, without a PIE prefix.
	FName CurrentMap = NAME_None;
	// The saved choice (Meadow when there is no save).
	EMemoryRoomSpace SavedSpace = EMemoryRoomSpace::Meadow;
	bool bSavedSpaceAvailable = true;
	bool bHasArrival = false;
	FMemoryRoomPendingArrival Arrival;
	// The one automatic travel of this launch has already happened.
	bool bAutoTravelUsed = false;
};

/** What the space subsystem does when a world opens. */
struct FMemoryRoomStartupDecision
{
	// The space this world shows (GetCurrentSpace).
	EMemoryRoomSpace ShowSpace = EMemoryRoomSpace::Meadow;
	// Hold dark from the first frame until the load flow reveals (or the watchdog fires).
	bool bStartDark = false;
	// Travel at once, still dark, to TravelSpace's map (a saved space that lives elsewhere).
	bool bTravel = false;
	EMemoryRoomSpace TravelSpace = EMemoryRoomSpace::Meadow;
	// The wanted space could not be shown; ShowSpace is the fallback. Log one warning.
	bool bFellBack = false;
	// Write ShowSpace back to the save (an arrival that landed in the wrong map).
	bool bResave = false;
};

/**
 * The space rules with no world: which map a space lives in, travel or in-world switch, the
 * fallback for a space that is not available, and the dark-hold watchdog. The space and travel
 * subsystems decide only through these, so the tests drive the same code.
 */
struct MEMORYROOM_API FMemoryRoomSpaceRules
{
	// The map Meadow and Hallway live in (GameDefaultMap).
	static FName MeadowMapPackage();

	// Long package name of the map Space lives in (the Meadow map for in-world spaces).
	static FName MapForSpace(EMemoryRoomSpace Space);

	// "/Game/Maps/UEDPIE_0_Meadow" -> "/Game/Maps/Meadow".
	static FName NormalizeMapName(const FString& PackageName);

	// Some space has its own map and that map is CurrentMap (e.g. the Album Room map).
	static bool IsSpaceOwnMap(FName CurrentMap, EMemoryRoomSpace* OutSpace = nullptr);

	// Space can show in CurrentMap without travel. In-world spaces live in every map that is not
	// a space's own map, so a test map keeps today's Meadow/Hallway switch.
	static bool LivesInMap(EMemoryRoomSpace Space, FName CurrentMap);
	static bool NeedsTravel(EMemoryRoomSpace Space, FName CurrentMap) { return !LivesInMap(Space, CurrentMap); }

	// Meadow and Hallway are always available; a space in its own map needs its kill switch on and
	// its map package present.
	static bool IsAvailable(EMemoryRoomSpace Space, bool bSwitchOn, bool bMapExists);
	static EMemoryRoomSpace FallbackIfUnavailable(EMemoryRoomSpace Space, bool bAvailable);

	// A hold that began at StartSeconds is over its limit at NowSeconds.
	static bool IsHoldExpired(double StartSeconds, double NowSeconds, float MaxSeconds);

	static FMemoryRoomStartupDecision DecideStartup(const FMemoryRoomStartupInput& Input);

	// The clock the space subsystem reads for dark holds (FPlatformTime::Seconds unless a test set one).
	static double Now();
	static void SetClockForTests(TFunction<double()> Clock);
};

/**
 * Survives OpenLevel and carries "arrive dark" plus the target space into the next world.
 *
 * The space subsystem is the only caller: it holds the view dark, saves the choice and calls
 * TravelToSpace; the next world's space subsystem consumes the arrival at startup.
 */
UCLASS()
class MEMORYROOM_API UMemoryRoomTravelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UMemoryRoomTravelSubsystem* Get(const UObject* WorldContext);

	// The dark-hold owner of a world that opened after a travel. The load flow's first reveal
	// (reason Startup) releases it: Spaces->ReleaseDark(ArrivalDarkOwner(), RevealSeconds).
	static FName ArrivalDarkOwner();

	// Remember the arrival and OpenLevel MapPackage. An automatic travel (saved space at startup)
	// is refused when this launch already made one. False => nothing happened.
	bool TravelToSpace(const UObject* WorldContext, EMemoryRoomSpace Space, FName MapPackage, bool bAutomatic);

	// One-shot: the arrival set by the last travel, cleared on read.
	bool ConsumeArrival(FMemoryRoomPendingArrival& OutArrival);
	void SetPendingArrival(const FMemoryRoomPendingArrival& Arrival);
	void ClearPendingArrival();
	bool HasPendingArrival() const { return bHasPendingArrival; }

	bool HasUsedAutoTravel() const { return bAutoTravelUsed; }

	// Hold the space subsystem dark at once (no fade-out) under ArrivalDarkOwner().
	static void ApplyArrivalDark(UMemoryRoomSpaceSubsystem& Spaces);

private:
	FMemoryRoomPendingArrival PendingArrival;
	bool bHasPendingArrival = false;
	bool bAutoTravelUsed = false;
};
