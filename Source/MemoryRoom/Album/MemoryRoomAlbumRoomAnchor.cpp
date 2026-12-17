// Fill out your copyright notice in the Description page of Project Settings.

#include "Album/MemoryRoomAlbumRoomAnchor.h"

#include "AMemoryRoomManager.h"
#include "Album/MemoryRoomAlbumBookActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryRoom.h"
#include "Space/MemoryRoomSpaceSubsystem.h"

static TAutoConsoleVariable<int32> CVarMRAlbumAnchor_Enabled(
	TEXT("mr.Album.Enabled"),
	1,
	TEXT("1 = the Album Room spawns the photo album book; 0 = the player is seated but no book appears."),
	ECVF_Default);

static TAutoConsoleVariable<float> CVarMRAlbumAnchor_SeatedEyeCm(
	TEXT("mr.Album.SeatedEyeCm"),
	120.0f,
	TEXT("Eye height above the seat in the Album Room, in cm. 0 leaves the player's height alone."),
	ECVF_Default);

namespace
{
	const FName MRAlbumAnchor_SeatTag(TEXT("AlbumRoomSeat"));
	const FName MRAlbumAnchor_StandTag(TEXT("AlbumStandAnchor"));
	// A pawn's camera closer to or farther from its origin than this is not a headset pose yet.
	constexpr float MRAlbumAnchor_MinEyeCm = 40.0f;
	constexpr float MRAlbumAnchor_MaxEyeCm = 240.0f;
	constexpr float MRAlbumAnchor_SeatRetrySeconds = 0.25f;
	constexpr int32 MRAlbumAnchor_MaxSeatRetries = 20;
	// The headset pose is not valid at BeginPlay; correct the height once after this.
	constexpr float MRAlbumAnchor_EyeDelaySeconds = 1.0f;

	// The first target point carrying Tag, or null.
	ATargetPoint* MRAlbumAnchor_FindTagged(UWorld* World, FName Tag)
	{
		for (TActorIterator<ATargetPoint> It(World); It; ++It)
		{
			if (It->ActorHasTag(Tag))
			{
				return *It;
			}
		}
		return nullptr;
	}
}

AMemoryRoomAlbumRoomAnchor::AMemoryRoomAlbumRoomAnchor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BookClass = AMemoryRoomAlbumBookActor::StaticClass();
}

AMemoryRoomAlbumRoomAnchor* AMemoryRoomAlbumRoomAnchor::Find(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	AMemoryRoomAlbumRoomAnchor* First = nullptr;
	int32 Count = 0;
	for (TActorIterator<AMemoryRoomAlbumRoomAnchor> It(World); It; ++It)
	{
		if (!First)
		{
			First = *It;
		}
		++Count;
	}
	if (Count > 1)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%d album room anchors in the level; using %s."), Count, *GetNameSafe(First));
	}
	return First;
}

void AMemoryRoomAlbumRoomAnchor::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Only in the Album Room. The space comes from the map; the manager's own answer counts too.
	bool bAlbumRoom = false;
	if (const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this))
	{
		bAlbumRoom = Spaces->GetCurrentSpace() == EMemoryRoomSpace::AlbumRoom;
	}
	if (!bAlbumRoom)
	{
		for (TActorIterator<AMemoryRoomManager> It(World); It; ++It)
		{
			bAlbumRoom = It->GetActiveSpace() == EMemoryRoomSpace::AlbumRoom;
			break;
		}
	}
	if (!bAlbumRoom)
	{
		return;
	}

	if (const ATargetPoint* Seat = MRAlbumAnchor_FindTagged(World, MRAlbumAnchor_SeatTag))
	{
		SeatTransform = Seat->GetActorTransform();
	}
	else
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("No target point tagged %s; seating the player at the expected spot."), *MRAlbumAnchor_SeatTag.ToString());
		SeatTransform = FallbackSeat;
	}
	if (const ATargetPoint* Stand = MRAlbumAnchor_FindTagged(World, MRAlbumAnchor_StandTag))
	{
		StandTransform = Stand->GetActorTransform();
	}
	else
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("No target point tagged %s; placing the album at the expected spot."), *MRAlbumAnchor_StandTag.ToString());
		StandTransform = FallbackStand;
	}
	SeatTransform.SetScale3D(FVector::OneVector);
	StandTransform.SetScale3D(FVector::OneVector);

	if (!SeatPlayer())
	{
		// The pawn can arrive after BeginPlay; keep trying for a few seconds.
		World->GetTimerManager().SetTimer(SeatRetryTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			++SeatRetries;
			if (SeatPlayer() || SeatRetries >= MRAlbumAnchor_MaxSeatRetries)
			{
				GetWorldTimerManager().ClearTimer(SeatRetryTimer);
			}
		}), MRAlbumAnchor_SeatRetrySeconds, true);
	}

	if (CVarMRAlbumAnchor_Enabled.GetValueOnGameThread() != 0)
	{
		SpawnBook();
	}
}

void AMemoryRoomAlbumRoomAnchor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SeatRetryTimer);
		World->GetTimerManager().ClearTimer(EyeTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool AMemoryRoomAlbumRoomAnchor::SeatPlayer()
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return false;
	}

	// Face the way the seat faces; keep the pawn upright.
	const FRotator Facing(0.0f, SeatTransform.Rotator().Yaw, 0.0f);
	Pawn->SetActorLocationAndRotation(SeatTransform.GetLocation(), Facing, false, nullptr, ETeleportType::TeleportPhysics);

	if (CVarMRAlbumAnchor_SeatedEyeCm.GetValueOnGameThread() > 0.0f)
	{
		GetWorldTimerManager().SetTimer(EyeTimer, this, &AMemoryRoomAlbumRoomAnchor::AdjustEyeHeight, MRAlbumAnchor_EyeDelaySeconds, false);
	}
	return true;
}

void AMemoryRoomAlbumRoomAnchor::AdjustEyeHeight()
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return;
	}

	// The eye height the player really has above the seat. A standing player is lowered so the room
	// and the book keep their proportions; a seated one stays where they are.
	const float Eye = Camera->GetComponentLocation().Z - SeatTransform.GetLocation().Z;
	const float Wanted = CVarMRAlbumAnchor_SeatedEyeCm.GetValueOnGameThread();
	if (Eye < MRAlbumAnchor_MinEyeCm || Eye > MRAlbumAnchor_MaxEyeCm)
	{
		return;
	}
	FVector Location = Pawn->GetActorLocation();
	Location.Z += Wanted - Eye;
	Pawn->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	UE_LOG(LogMemoryRoom, Log, TEXT("Album room: eye was %.0f cm above the seat; moved the pawn %.0f cm to make it %.0f."), Eye, Wanted - Eye, Wanted);
}

void AMemoryRoomAlbumRoomAnchor::SpawnBook()
{
	UWorld* World = GetWorld();
	if (Book || !World)
	{
		return;
	}

	// A book already in the world (placed in the map, or spawned earlier) is moved to the stand.
	Book = AMemoryRoomAlbumBookActor::Find(World);
	if (Book)
	{
		Book->SetActorTransform(StandTransform);
		return;
	}

	UClass* ClassToSpawn = BookClass ? BookClass.Get() : AMemoryRoomAlbumBookActor::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Book = World->SpawnActor<AMemoryRoomAlbumBookActor>(ClassToSpawn, StandTransform, Params);
	if (!Book)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("Album room: could not spawn the album book."));
	}
}
