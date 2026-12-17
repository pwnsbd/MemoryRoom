// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomTravelSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryRoom.h"

namespace
{
	TFunction<double()>& MRTravel_TestClock()
	{
		static TFunction<double()> Clock;
		return Clock;
	}
}

// ---- FMemoryRoomSpaceRules ----

FName FMemoryRoomSpaceRules::MeadowMapPackage()
{
	static const FName MRTravel_MeadowMap(TEXT("/Game/Maps/Meadow"));
	return MRTravel_MeadowMap;
}

FName FMemoryRoomSpaceRules::MapForSpace(EMemoryRoomSpace Space)
{
	const FName Own = UMemoryRoomSpaceSubsystem::GetSpaceInfo(Space).MapPackage;
	return Own.IsNone() ? MeadowMapPackage() : Own;
}

FName FMemoryRoomSpaceRules::NormalizeMapName(const FString& PackageName)
{
	return FName(*UWorld::RemovePIEPrefix(PackageName));
}

bool FMemoryRoomSpaceRules::IsSpaceOwnMap(FName CurrentMap, EMemoryRoomSpace* OutSpace)
{
	if (CurrentMap.IsNone())
	{
		return false;
	}
	for (uint8 Index = 0; Index <= static_cast<uint8>(EMemoryRoomSpace::AlbumRoom); ++Index)
	{
		const EMemoryRoomSpace Space = static_cast<EMemoryRoomSpace>(Index);
		const FName Own = UMemoryRoomSpaceSubsystem::GetSpaceInfo(Space).MapPackage;
		if (!Own.IsNone() && Own == CurrentMap)
		{
			if (OutSpace)
			{
				*OutSpace = Space;
			}
			return true;
		}
	}
	return false;
}

bool FMemoryRoomSpaceRules::LivesInMap(EMemoryRoomSpace Space, FName CurrentMap)
{
	const FName Own = UMemoryRoomSpaceSubsystem::GetSpaceInfo(Space).MapPackage;
	if (!Own.IsNone())
	{
		return Own == CurrentMap;
	}
	return !IsSpaceOwnMap(CurrentMap);
}

bool FMemoryRoomSpaceRules::IsAvailable(EMemoryRoomSpace Space, bool bSwitchOn, bool bMapExists)
{
	if (UMemoryRoomSpaceSubsystem::GetSpaceInfo(Space).MapPackage.IsNone())
	{
		return Space == EMemoryRoomSpace::Meadow || Space == EMemoryRoomSpace::Hallway;
	}
	return bSwitchOn && bMapExists;
}

EMemoryRoomSpace FMemoryRoomSpaceRules::FallbackIfUnavailable(EMemoryRoomSpace Space, bool bAvailable)
{
	return bAvailable ? Space : EMemoryRoomSpace::Meadow;
}

bool FMemoryRoomSpaceRules::IsHoldExpired(double StartSeconds, double NowSeconds, float MaxSeconds)
{
	return NowSeconds - StartSeconds >= static_cast<double>(FMath::Max(MaxSeconds, 0.0f));
}

FMemoryRoomStartupDecision FMemoryRoomSpaceRules::DecideStartup(const FMemoryRoomStartupInput& Input)
{
	FMemoryRoomStartupDecision Decision;

	EMemoryRoomSpace MapSpace = EMemoryRoomSpace::Meadow;
	const bool bSpaceOwnMap = IsSpaceOwnMap(Input.CurrentMap, &MapSpace);

	if (Input.bHasArrival)
	{
		// Arrived from a travel: start dark, never travel again from here.
		Decision.bStartDark = Input.Arrival.bArriveDark;
		if (Input.CurrentMap == Input.Arrival.ExpectedMap && LivesInMap(Input.Arrival.Space, Input.CurrentMap))
		{
			Decision.ShowSpace = Input.Arrival.Space;
		}
		else
		{
			// The engine opened another map (load failure, default map): stay here.
			Decision.ShowSpace = bSpaceOwnMap ? MapSpace : EMemoryRoomSpace::Meadow;
			Decision.bFellBack = true;
			Decision.bResave = true;
		}
		return Decision;
	}

	if (bSpaceOwnMap)
	{
		// The map itself says which space it is (opened directly, e.g. PIE in the Album Room).
		Decision.ShowSpace = MapSpace;
		return Decision;
	}

	if (LivesInMap(Input.SavedSpace, Input.CurrentMap))
	{
		Decision.ShowSpace = Input.SavedSpace;
		return Decision;
	}

	// The saved space lives in another map.
	Decision.ShowSpace = EMemoryRoomSpace::Meadow;
	if (!Input.bSavedSpaceAvailable || Input.bAutoTravelUsed)
	{
		Decision.bFellBack = true;
		return Decision;
	}
	Decision.bTravel = true;
	Decision.TravelSpace = Input.SavedSpace;
	Decision.bStartDark = true;
	return Decision;
}

double FMemoryRoomSpaceRules::Now()
{
	const TFunction<double()>& Clock = MRTravel_TestClock();
	return Clock ? Clock() : FPlatformTime::Seconds();
}

void FMemoryRoomSpaceRules::SetClockForTests(TFunction<double()> Clock)
{
	MRTravel_TestClock() = MoveTemp(Clock);
}

// ---- UMemoryRoomTravelSubsystem ----

UMemoryRoomTravelSubsystem* UMemoryRoomTravelSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UMemoryRoomTravelSubsystem>() : nullptr;
}

FName UMemoryRoomTravelSubsystem::ArrivalDarkOwner()
{
	static const FName MRTravel_ArrivalOwner(TEXT("SpaceArrival"));
	return MRTravel_ArrivalOwner;
}

bool UMemoryRoomTravelSubsystem::TravelToSpace(const UObject* WorldContext, EMemoryRoomSpace Space, FName MapPackage, bool bAutomatic)
{
	if (!WorldContext || MapPackage.IsNone())
	{
		return false;
	}
	if (bAutomatic)
	{
		if (bAutoTravelUsed)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("[Space] Automatic travel to %s refused: this launch already made one."), *MapPackage.ToString());
			return false;
		}
		bAutoTravelUsed = true;
	}

	FMemoryRoomPendingArrival Arrival;
	Arrival.Space = Space;
	Arrival.ExpectedMap = MapPackage;
	Arrival.bArriveDark = true;
	SetPendingArrival(Arrival);

	UE_LOG(LogMemoryRoom, Log, TEXT("[Space] Travel to %s (%s)%s"), *UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Space).ToString(), *MapPackage.ToString(), bAutomatic ? TEXT(" automatic") : TEXT(""));
	UGameplayStatics::OpenLevel(WorldContext, MapPackage, true);
	return true;
}

bool UMemoryRoomTravelSubsystem::ConsumeArrival(FMemoryRoomPendingArrival& OutArrival)
{
	if (!bHasPendingArrival)
	{
		return false;
	}
	OutArrival = PendingArrival;
	ClearPendingArrival();
	return true;
}

void UMemoryRoomTravelSubsystem::SetPendingArrival(const FMemoryRoomPendingArrival& Arrival)
{
	PendingArrival = Arrival;
	bHasPendingArrival = true;
}

void UMemoryRoomTravelSubsystem::ClearPendingArrival()
{
	PendingArrival = FMemoryRoomPendingArrival();
	bHasPendingArrival = false;
}

void UMemoryRoomTravelSubsystem::ApplyArrivalDark(UMemoryRoomSpaceSubsystem& Spaces)
{
	// Zero fade-out: the hold is fully dark the moment it is made, before any frame is drawn.
	Spaces.HoldDark(ArrivalDarkOwner(), 0.0f, nullptr);
}
