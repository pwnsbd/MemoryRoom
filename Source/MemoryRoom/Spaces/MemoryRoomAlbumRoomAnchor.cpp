// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomAlbumRoomAnchor.h"

#include "App/AMemoryRoomManager.h"
#include "Spaces/MemoryRoomAlbumBookActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Engine/PointLight.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "MemoryRoom.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"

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

static TAutoConsoleVariable<int32> CVarMRAlbumAnchor_Ambience(
	TEXT("mr.Album.Ambience"),
	1,
	TEXT("1 = the Album Room's fire lights flicker and its fire, pops and room tone play; 0 = silent, steady lights."),
	ECVF_Default);

namespace
{
	// Album Room ambience (sound.md): fire loop 3D at the fire, room tone 2D, a pop every 6-20 s.
	const FName MRW3_FireLightTag(TEXT("FireLight"));
	const TCHAR* const MRW3_FireLoopPath = TEXT("/Game/Audio/Overnight/AMB/AMB_Album_FireLoop.AMB_Album_FireLoop");
	const TCHAR* const MRW3_RoomTonePath = TEXT("/Game/Audio/Overnight/AMB/AMB_Album_RoomTone.AMB_Album_RoomTone");
	const TCHAR* const MRW3_FirePopPaths[] = {
		TEXT("/Game/Audio/Overnight/SFX_Fire/SFX_Fire_Pop_01.SFX_Fire_Pop_01"),
		TEXT("/Game/Audio/Overnight/SFX_Fire/SFX_Fire_Pop_02.SFX_Fire_Pop_02"),
		TEXT("/Game/Audio/Overnight/SFX_Fire/SFX_Fire_Pop_03.SFX_Fire_Pop_03"),
		TEXT("/Game/Audio/Overnight/SFX_Fire/SFX_Fire_Pop_04.SFX_Fire_Pop_04"),
		TEXT("/Game/Audio/Overnight/SFX_Fire/SFX_Fire_Pop_05.SFX_Fire_Pop_05"),
	};
	constexpr float MRW3_FireLoopVolume = 1.0f;
	constexpr float MRW3_RoomToneVolume = 0.5f;
	constexpr float MRW3_FireInnerRadiusCm = 150.0f;
	constexpr float MRW3_FireFalloffCm = 2000.0f;
	constexpr float MRW3_PopMinSeconds = 6.0f;
	constexpr float MRW3_PopMaxSeconds = 20.0f;
	constexpr float MRW3_FlickerSeconds = 0.05f;
	// Two summed sines plus a slow drift; the sum never leaves +-18% of the authored intensity.
	constexpr float MRW3_FlickerMax = 0.18f;
	constexpr float MRW3_SineAAmount = 0.07f;
	constexpr float MRW3_SineAHz = 1.7f;
	constexpr float MRW3_SineBAmount = 0.05f;
	constexpr float MRW3_SineBHz = 4.3f;
	constexpr float MRW3_DriftAmount = 0.06f;
	constexpr float MRW3_DriftRate = 0.6f;

	// Loads a sound by soft path; a missing one logs one warning and is skipped.
	USoundBase* MRW3_LoadSound(const TCHAR* Path)
	{
		USoundBase* Sound = Cast<USoundBase>(FSoftObjectPath(Path).TryLoad());
		if (!Sound)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("Album Room ambience: sound %s is missing; skipped."), Path);
		}
		return Sound;
	}
}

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

	if (CVarMRAlbumAnchor_Ambience.GetValueOnGameThread() != 0)
	{
		StartAmbience();
	}
}

void AMemoryRoomAlbumRoomAnchor::StartAmbience()
{
	UWorld* World = GetWorld();
	if (!World || bAmbienceRunning)
	{
		return;
	}
	bAmbienceRunning = true;

	bool bHasFire = false;
	for (TActorIterator<APointLight> It(World); It; ++It)
	{
		ULightComponent* Light = It->ActorHasTag(MRW3_FireLightTag) ? It->GetLightComponent() : nullptr;
		if (!Light)
		{
			continue;
		}
		if (!bHasFire)
		{
			FireLocation = Light->GetComponentLocation();
			bHasFire = true;
		}
		FireLights.Add(Light);
		FireBaseIntensity.Add(Light->Intensity);
		FirePhase.Add(FMath::FRandRange(0.0f, 2.0f * PI));
	}
	if (!bHasFire)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("Album Room ambience: no point light tagged %s; no fire light or fire sound."), *MRW3_FireLightTag.ToString());
	}
	else
	{
		World->GetTimerManager().SetTimer(FlickerTimer, this, &AMemoryRoomAlbumRoomAnchor::UpdateFireFlicker, MRW3_FlickerSeconds, true);
		if (USoundBase* Loop = MRW3_LoadSound(MRW3_FireLoopPath))
		{
			FireLoop = MakeAmbienceComponent(Loop, MRW3_FireLoopVolume, true);
		}
		for (const TCHAR* const PopPath : MRW3_FirePopPaths)
		{
			if (USoundBase* Pop = MRW3_LoadSound(PopPath))
			{
				FirePops.Add(Pop);
			}
		}
		if (FirePops.Num() > 0)
		{
			FirePopAudio = MakeAmbienceComponent(nullptr, 1.0f, true);
			ScheduleFirePop();
		}
	}

	if (USoundBase* Tone = MRW3_LoadSound(MRW3_RoomTonePath))
	{
		RoomTone = MakeAmbienceComponent(Tone, MRW3_RoomToneVolume, false);
	}
}

UAudioComponent* AMemoryRoomAlbumRoomAnchor::MakeAmbienceComponent(USoundBase* Sound, float Volume, bool bSpatial)
{
	UAudioComponent* Audio = NewObject<UAudioComponent>(this);
	if (!Audio)
	{
		return nullptr;
	}
	Audio->bAutoActivate = false;
	Audio->bAutoDestroy = false;
	Audio->SetupAttachment(GetRootComponent());
	Audio->RegisterComponent();
	Audio->SetWorldLocation(bSpatial ? FireLocation : GetActorLocation());
	Audio->bAllowSpatialization = bSpatial;
	if (bSpatial)
	{
		FSoundAttenuationSettings Attenuation;
		Attenuation.bAttenuate = true;
		Attenuation.bSpatialize = true;
		Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Attenuation.AttenuationShapeExtents = FVector(MRW3_FireInnerRadiusCm, 0.0f, 0.0f);
		Attenuation.FalloffDistance = MRW3_FireFalloffCm;
		Audio->bOverrideAttenuation = true;
		Audio->AttenuationOverrides = Attenuation;
	}
	Audio->SetVolumeMultiplier(Volume);
	if (Sound)
	{
		Audio->SetSound(Sound);
		// Loops whether or not the asset itself is set to loop.
		Audio->OnAudioFinishedNative.AddUObject(this, &AMemoryRoomAlbumRoomAnchor::HandleLoopFinished);
		Audio->Play();
	}
	return Audio;
}

void AMemoryRoomAlbumRoomAnchor::HandleLoopFinished(UAudioComponent* Component)
{
	if (bAmbienceRunning && Component && (Component == FireLoop || Component == RoomTone))
	{
		Component->Play();
	}
}

void AMemoryRoomAlbumRoomAnchor::UpdateFireFlicker()
{
	FlickerSeconds += MRW3_FlickerSeconds;
	// The drift wanders slowly toward a new random target whenever it gets close.
	if (FMath::Abs(FireDrift - FireDriftTarget) < 0.005f)
	{
		FireDriftTarget = FMath::FRandRange(-MRW3_DriftAmount, MRW3_DriftAmount);
	}
	FireDrift = FMath::FInterpConstantTo(FireDrift, FireDriftTarget, MRW3_FlickerSeconds, MRW3_DriftAmount * MRW3_DriftRate);

	for (int32 Index = 0; Index < FireLights.Num(); ++Index)
	{
		ULightComponent* Light = FireLights[Index].Get();
		if (!Light)
		{
			continue;
		}
		const float Phase = FirePhase[Index];
		const float Wave = MRW3_SineAAmount * FMath::Sin(2.0f * PI * MRW3_SineAHz * FlickerSeconds + Phase)
			+ MRW3_SineBAmount * FMath::Sin(2.0f * PI * MRW3_SineBHz * FlickerSeconds + 1.3f * Phase);
		const float Offset = FMath::Clamp(Wave + FireDrift, -MRW3_FlickerMax, MRW3_FlickerMax);
		Light->SetIntensity(FireBaseIntensity[Index] * (1.0f + Offset));
	}
}

void AMemoryRoomAlbumRoomAnchor::ScheduleFirePop()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(FirePopTimer, this, &AMemoryRoomAlbumRoomAnchor::PlayFirePop, FMath::FRandRange(MRW3_PopMinSeconds, MRW3_PopMaxSeconds), false);
	}
}

void AMemoryRoomAlbumRoomAnchor::PlayFirePop()
{
	if (!bAmbienceRunning || FirePops.Num() == 0 || !FirePopAudio)
	{
		return;
	}
	FirePopAudio->SetSound(FirePops[FMath::RandRange(0, FirePops.Num() - 1)]);
	FirePopAudio->Play();
	ScheduleFirePop();
}

void AMemoryRoomAlbumRoomAnchor::StopAmbience()
{
	bAmbienceRunning = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FlickerTimer);
		World->GetTimerManager().ClearTimer(FirePopTimer);
	}
	for (UAudioComponent* Audio : { FireLoop.Get(), RoomTone.Get(), FirePopAudio.Get() })
	{
		if (Audio)
		{
			Audio->OnAudioFinishedNative.RemoveAll(this);
			Audio->Stop();
		}
	}
	// Lights go back to their authored intensity.
	for (int32 Index = 0; Index < FireLights.Num(); ++Index)
	{
		if (ULightComponent* Light = FireLights[Index].Get())
		{
			Light->SetIntensity(FireBaseIntensity[Index]);
		}
	}
	FireLights.Reset();
	FireBaseIntensity.Reset();
	FirePhase.Reset();
	FirePops.Reset();
}

void AMemoryRoomAlbumRoomAnchor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SeatRetryTimer);
		World->GetTimerManager().ClearTimer(EyeTimer);
	}
	StopAmbience();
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
