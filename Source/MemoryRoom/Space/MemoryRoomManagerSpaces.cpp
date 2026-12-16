// Fill out your copyright notice in the Description page of Project Settings.

// The parts of AMemoryRoomManager that move between the meadow and the infinity hallway, and
// step the hallway's frames. Kept out of AMemoryRoomManager.cpp so the spaces can be read on
// their own; a later pass can lift this into its own component.

#include "AMemoryRoomManager.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MemoryRoom.h"
#include "MemoryRoomDustActor.h"
#include "MemoryRoomSkyDomeActor.h"
#include "Space/MemoryRoomHallwayActor.h"
#include "Space/MemoryRoomSpaceSubsystem.h"

namespace
{
	// Stick past this starts a step; it has to come back under the re-arm level before the
	// next push counts.
	constexpr float HallwayStickTrigger = 0.6f;
	constexpr float HallwayStickRearm = 0.3f;
}

void AMemoryRoomManager::SetUpSpaces()
{
	UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	if (!Spaces)
	{
		return;
	}
	Spaces->OnSpaceChanged.AddUniqueDynamic(this, &AMemoryRoomManager::HandleSpaceChanged);

	if (bAutoSpawnHallway)
	{
		if (AMemoryRoomHallwayActor* Hall = AMemoryRoomHallwayActor::FindOrSpawn(GetWorld(), HallwayActorClass))
		{
			HallwayActor = Hall;
			Hall->WallHalfWidthCm = HallwayWallHalfWidthCm;
			Hall->SetHallVisible(false);
		}
	}

	// Open where Memory Room was left, with no fade: there is nothing to hide yet.
	ApplySpace(Spaces->GetCurrentSpace());
}

void AMemoryRoomManager::HandleSpaceChanged(EMemoryRoomSpace NewSpace, bool bInstant)
{
	// Called at the darkest point of the subsystem's fade, so the swap is never seen.
	ApplySpace(NewSpace);
}

void AMemoryRoomManager::ApplySpace(EMemoryRoomSpace Space)
{
	if (Space == EMemoryRoomSpace::Hallway && !HallwayActor.IsValid())
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s has no hallway actor (bAutoSpawnHallway off?); staying in the meadow."), *GetName());
		Space = EMemoryRoomSpace::Meadow;
	}
	if (Space == ActiveSpace && (Space == EMemoryRoomSpace::Meadow || bHasMeadowPawnTransform))
	{
		return;
	}

	// An open photo belongs to the space it was opened in. Put it back first.
	for (const TObjectPtr<AMemoryPhotoActor>& Photo : SpawnedPhotos)
	{
		if (Photo && Photo->IsExpanded())
		{
			Photo->Collapse();
		}
	}
	StopScrollInput();

	if (Space == EMemoryRoomSpace::Hallway)
	{
		EnterHallway();
	}
	else
	{
		LeaveHallway();
	}

	// Force a full layout pass in the new space.
	bHasVirtualLayoutKey = false;
	bHallwayLayoutDirty = true;
	LayoutSpawnedPhotos();

	UE_LOG(LogMemoryRoom, Log, TEXT("%s is now in the %s."), *GetName(), *UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(ActiveSpace).ToString());
}

void AMemoryRoomManager::EnterHallway()
{
	AMemoryRoomHallwayActor* Hall = HallwayActor.Get();
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Hall || !Pawn)
	{
		return;
	}

	FVector HeadLocation = FVector::ZeroVector;
	FRotator HeadRotation = FRotator::ZeroRotator;
	PC->GetPlayerViewPoint(HeadLocation, HeadRotation);

	MeadowPawnTransform = Pawn->GetActorTransform();
	bHasMeadowPawnTransform = true;

	// The hall faces wherever you are looking, so you open on the frames without turning.
	const FVector HallFloor = GetActorLocation() + HallwayWorldOffset;
	Hall->WallHalfWidthCm = HallwayWallHalfWidthCm;
	Hall->PlaceAt(HallFloor, HeadRotation.Yaw);
	Hall->SetHallVisible(true);

	// Keep the pawn the same height above its floor, and the head where it was relative to
	// the pawn (room-scale tracking puts the head anywhere in the play space), so the head
	// lands on the hallway's viewer spot.
	const float PawnAboveFloor = Pawn->GetActorLocation().Z - LocomotionFloorZ;
	FVector HeadToPawn = Pawn->GetActorLocation() - HeadLocation;
	HeadToPawn.Z = 0.0f;
	Pawn->SetActorLocation(FVector(HallFloor.X, HallFloor.Y, HallFloor.Z + PawnAboveFloor) + HeadToPawn, false, nullptr, ETeleportType::TeleportPhysics);

	SetMeadowSceneVisible(false);
	ActiveSpace = EMemoryRoomSpace::Hallway;

	// Start at the first pair each time: the hall is built facing you, and a mid-hall start
	// would open with frames already beside you.
	if (bHallwayLayoutStale || HallwayLayout.Num() != GalleryPhotoFiles.Num())
	{
		RebuildHallwayLayout();
	}
	HallwayStop = 0;
	bHallwayStepping = false;
	HallwayScrollCm = HallwayLayout.GetScrollForStop(0);
	bHallwayStickArmed = true;
}

void AMemoryRoomManager::LeaveHallway()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn && bHasMeadowPawnTransform)
	{
		Pawn->SetActorTransform(MeadowPawnTransform, false, nullptr, ETeleportType::TeleportPhysics);
	}
	bHasMeadowPawnTransform = false;

	if (AMemoryRoomHallwayActor* Hall = HallwayActor.Get())
	{
		Hall->SetHallVisible(false);
	}
	SetMeadowSceneVisible(true);
	ActiveSpace = EMemoryRoomSpace::Meadow;
	bHallwayStepping = false;
}

void AMemoryRoomManager::SetMeadowSceneVisible(bool bVisible)
{
	// The hallway is a closed box far from the meadow, so most of the level is never in view
	// from it. These two follow the player, so they would show up inside the hall.
	if (AMemoryRoomSkyDomeActor* Sky = FindSkyDome())
	{
		Sky->SetActorHiddenInGame(!bVisible);
	}
	if (AMemoryRoomDustActor* Dust = FindDustActor())
	{
		Dust->SetActorHiddenInGame(!bVisible);
	}
}

FMemoryRoomHallwaySettings AMemoryRoomManager::MakeHallwaySettings() const
{
	FMemoryRoomHallwaySettings Settings;
	Settings.WallHalfWidthCm = HallwayWallHalfWidthCm;
	Settings.FrameCenterHeightCm = HallwayFrameCenterHeightCm;
	Settings.FrameGapCm = HallwayFrameGapCm;
	Settings.FirstFrameDistanceCm = HallwayFirstFrameDistanceCm;
	Settings.ToeInDegrees = HallwayToeInDegrees;
	return Settings;
}

float AMemoryRoomManager::GetHallwayPhotoWidth(int32 LogicalPhotoIndex) const
{
	const float Aspect = PhotoAspectRatios.IsValidIndex(LogicalPhotoIndex) ? PhotoAspectRatios[LogicalPhotoIndex] : 1.0f;
	const float Scale = FMath::Max(HallwayPhotoScale, 0.05f);
	if (const AMemoryPhotoActor* Defaults = PhotoClass ? PhotoClass->GetDefaultObject<AMemoryPhotoActor>() : nullptr)
	{
		float Width = 1.0f;
		float Height = 1.0f;
		Defaults->GetDisplaySizeForAspect(Aspect, Width, Height);
		return FMath::Max(Width, 1.0f) * Scale;
	}
	return GetEstimatedPhotoWidth(Scale);
}

void AMemoryRoomManager::RebuildHallwayLayout()
{
	const int32 Count = GalleryPhotoFiles.Num();
	TArray<float> WidthsCm;
	WidthsCm.SetNumUninitialized(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		WidthsCm[Index] = GetHallwayPhotoWidth(Index);
	}

	HallwayLayout.Settings = MakeHallwaySettings();
	HallwayLayout.Rebuild(WidthsCm);
	bHallwayLayoutStale = false;
	++HallwayLayoutRevision;

	// Sizes may have changed under a resting stop; settle on the same pair again.
	HallwayStop = FMath::Clamp(HallwayStop, 0, HallwayLayout.GetStopCount() - 1);
	if (!bHallwayStepping)
	{
		HallwayScrollCm = HallwayLayout.GetScrollForStop(HallwayStop);
	}
	bHallwayLayoutDirty = true;
}

FTransform AMemoryRoomManager::BuildHallwayPhotoTransform(const FMemoryRoomLayoutSlot& Slot) const
{
	const AMemoryRoomHallwayActor* Hall = HallwayActor.Get();
	const FTransform HallTransform = Hall ? Hall->GetActorTransform() : FTransform(GetActorLocation() + HallwayWorldOffset);

	const FVector WorldLocation = HallTransform.TransformPosition(Slot.Location);
	// Slot.Rotation is the direction the frame faces, in hall space. The photo actor's own
	// convention (same as the meadow) is X toward the viewer, plus PhotoRotationOffset.
	const FRotator Facing(0.0f, HallTransform.Rotator().Yaw + Slot.Rotation.Yaw, 0.0f);
	return FTransform(Facing + PhotoRotationOffset, WorldLocation, FVector(Slot.ScaleMultiplier));
}

void AMemoryRoomManager::StepHallway(int32 Direction)
{
	if (!IsInHallway() || Direction == 0)
	{
		return;
	}
	const int32 Target = FMath::Clamp(HallwayStop + (Direction > 0 ? 1 : -1), 0, HallwayLayout.GetStopCount() - 1);
	if (Target == HallwayStop && !bHallwayStepping)
	{
		return;
	}
	StartHallwayStepTo(Target);
}

void AMemoryRoomManager::StartHallwayStepTo(int32 Stop)
{
	HallwayStop = Stop;
	const float Target = HallwayLayout.GetScrollForStop(Stop);

	UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	if (Spaces && Spaces->IsStillMode())
	{
		// Still mode: nothing slides. Dip to dark, jump, and come back.
		bHallwayStepping = false;
		TWeakObjectPtr<AMemoryRoomManager> WeakThis(this);
		Spaces->PlayDip(HallwayStillFadeOutSeconds, HallwayStillFadeInSeconds, [WeakThis, Target]()
		{
			if (AMemoryRoomManager* Manager = WeakThis.Get())
			{
				Manager->HallwayScrollCm = Target;
				Manager->bHallwayLayoutDirty = true;
			}
		});
		return;
	}

	HallwayStepFromCm = HallwayScrollCm;
	HallwayStepToCm = Target;
	HallwayStepElapsed = 0.0f;
	bHallwayStepping = !FMath::IsNearlyEqual(HallwayStepFromCm, HallwayStepToCm, 0.1f);
	if (!bHallwayStepping)
	{
		HallwayScrollCm = Target;
		bHallwayLayoutDirty = true;
	}
	PlayThemeCue(ActiveAudio.ScrollWhoosh, ActiveAudio.ScrollWhooshVolume, FVector::ZeroVector);
}

void AMemoryRoomManager::TickHallway(float DeltaSeconds, float ScrollInput)
{
	UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	const bool bBlocked = bGalleryScrollSuppressed || (Spaces && Spaces->IsSwitching());

	// One push, one step. Holding the stick does nothing more until it comes back.
	const float Input = bInvertHallwaySteps ? -ScrollInput : ScrollInput;
	if (FMath::Abs(Input) < HallwayStickRearm)
	{
		bHallwayStickArmed = true;
	}
	else if (bHallwayStickArmed && !bBlocked && FMath::Abs(Input) >= HallwayStickTrigger)
	{
		bHallwayStickArmed = false;
		StepHallway(Input > 0.0f ? 1 : -1);
	}

	if (!bHallwayStepping)
	{
		return;
	}

	HallwayStepElapsed += DeltaSeconds;
	const float Duration = FMath::Max(HallwayStepSeconds, 0.2f);
	const float Alpha = FMath::Clamp(HallwayStepElapsed / Duration, 0.0f, 1.0f);
	// Cosine ease in and out: starts and ends at rest, so there is no jolt and no coast.
	const float Eased = 0.5f - 0.5f * FMath::Cos(Alpha * PI);
	HallwayScrollCm = FMath::Lerp(HallwayStepFromCm, HallwayStepToCm, Eased);
	bHallwayLayoutDirty = true;
	if (Alpha >= 1.0f)
	{
		HallwayScrollCm = HallwayStepToCm;
		bHallwayStepping = false;
	}
}
