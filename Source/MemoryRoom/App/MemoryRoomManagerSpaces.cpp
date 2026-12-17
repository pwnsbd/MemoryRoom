// Fill out your copyright notice in the Description page of Project Settings.

// The parts of AMemoryRoomManager that move between the meadow and the infinity hallway, and
// step the hallway's frames. Kept out of AMemoryRoomManager.cpp so the spaces can be read on
// their own; a later pass can lift this into its own component.

#include "App/AMemoryRoomManager.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "MemoryRoom.h"
#include "Spaces/MemoryRoomDustActor.h"
#include "Spaces/MemoryRoomSkyDomeActor.h"
#include "Spaces/MemoryRoomClotheslineActor.h"
#include "Spaces/MemoryRoomHallwayActor.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "Spaces/MemoryRoomTravelSubsystem.h"
#include "Layout/MemoryRoomClotheslineLayout.h"
#include "HAL/IConsoleManager.h"
#include "Prints/MemoryPhotoActor.h"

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

	// The Album Room is its own map: no hallway there.
	if (bAutoSpawnHallway && !FMemoryRoomManagerOvernightSpaces::StartsInAlbumRoom(*this))
	{
		if (AMemoryRoomHallwayActor* Hall = AMemoryRoomHallwayActor::FindOrSpawn(GetWorld(), HallwayActorClass))
		{
			HallwayActor = Hall;
			Hall->SetWallHalfWidth(HallwayWallHalfWidthCm);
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
	UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	const bool bAlbumWorld = FMemoryRoomManagerOvernightSpaces::IsAlbumWorld(GetWorld());
	if (bAlbumWorld)
	{
		// This map has no meadow and no hallway; leaving it is a map travel, not an in-world swap.
		// Whatever was asked, stay put, and never leave the arrival cover on.
		if (Space != EMemoryRoomSpace::AlbumRoom)
		{
			UE_LOG(LogMemoryRoom, Warning, TEXT("%s is in the Album Room map and cannot show %s here; staying."), *GetName(), *UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Space).ToString());
			Space = EMemoryRoomSpace::AlbumRoom;
		}
	}
	else if (Space == EMemoryRoomSpace::AlbumRoom)
	{
		// The Album Room lives in another map. If we are asked for it here the travel has not
		// happened (map missing, switch off): fall back to the meadow and never stay dark.
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s was asked for the Album Room outside its map; staying in the meadow."), *GetName());
		Space = EMemoryRoomSpace::Meadow;
		if (Spaces)
		{
			Spaces->ReleaseDark(UMemoryRoomTravelSubsystem::ArrivalDarkOwner(), 0.45f);
		}
	}
	if (Space == EMemoryRoomSpace::Hallway && !HallwayActor.IsValid())
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s has no hallway actor (bAutoSpawnHallway off?); staying in the meadow."), *GetName());
		Space = EMemoryRoomSpace::Meadow;
	}
	if (Space == ActiveSpace && (Space == EMemoryRoomSpace::Meadow || Space == EMemoryRoomSpace::AlbumRoom || bHasMeadowPawnTransform))
	{
		if (Space == EMemoryRoomSpace::AlbumRoom)
		{
			FMemoryRoomManagerOvernightSpaces::EnsureAlbumAnchor(*this);
		}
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
	else if (Space == EMemoryRoomSpace::AlbumRoom)
	{
		FMemoryRoomManagerOvernightSpaces::EnterAlbumRoom(*this);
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
	Hall->SetWallHalfWidth(HallwayWallHalfWidthCm);
	Hall->PlaceAt(HallFloor, HeadRotation.Yaw);
	Hall->SetHallVisible(true);

	// Stand the pawn on the hallway floor (even if it was floating in the meadow), and keep
	// the head where it was relative to the pawn (room-scale tracking puts the head anywhere
	// in the play space), so the head lands on the hallway's viewer spot.
	FVector HeadToPawn = Pawn->GetActorLocation() - HeadLocation;
	HeadToPawn.Z = 0.0f;
	Pawn->SetActorLocation(FVector(HallFloor.X, HallFloor.Y, HallFloor.Z) + HeadToPawn, false, nullptr, ETeleportType::TeleportPhysics);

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

// ---- Overnight (T10): the Album Room and the Meadow clothesline ----

namespace
{
	// Actors the level author tags to place the clothesline posts (ground position of each post).
	const FName MRSpacesB_AnchorTag(TEXT("ClotheslineAnchor"));
	// Class path of the album anchor (another task); looked up at run time, never linked.
	const TCHAR* const MRSpacesB_AlbumAnchorClassPath = TEXT("/Script/MemoryRoom.MemoryRoomAlbumRoomAnchor");
	// Photos per tier page, for turning the manager's scroll into pages.
	constexpr float MRSpacesB_PhotosPerPage = 24.0f;
	// The lower rope: 55 cm under the upper one, its prints half a print further along.
	constexpr float MRSpacesB_LowerDropCm = 55.0f;
	constexpr float MRSpacesB_LowerEndMarginExtraCm = 20.0f;
	// Long edge of the photo area, artist.md.
	constexpr float MRSpacesB_PhotoLongEdgeCm = 36.0f;
	constexpr float MRSpacesB_BorderSideCm = 4.0f;
	constexpr float MRSpacesB_BorderTopBottomCm = 8.0f;

	bool MRSpacesB_ClotheslineWanted(const AMemoryRoomManager& M)
	{
		static IConsoleVariable* MRSpacesB_Cvar = nullptr;
		if (!MRSpacesB_Cvar)
		{
			MRSpacesB_Cvar = IConsoleManager::Get().FindConsoleVariable(TEXT("mr.Meadow.Layout"));
		}
		return MRSpacesB_Cvar && MRSpacesB_Cvar->GetInt() == 1 && M.GetActiveSpace() == EMemoryRoomSpace::Meadow;
	}

	// The clothesline layout the manager hands out, or null when the spiral (or another space) is on.
	FMemoryRoomClotheslineLayout* MRSpacesB_GetUpper(AMemoryRoomManager& M)
	{
		if (!MRSpacesB_ClotheslineWanted(M))
		{
			return nullptr;
		}
		IMemoryRoomLayout* Layout = M.GetInterfaceLayout();
		if (!Layout || FCString::Strcmp(Layout->GetLayoutName(), TEXT("Clothesline")) != 0)
		{
			return nullptr;
		}
		return static_cast<FMemoryRoomClotheslineLayout*>(Layout);
	}
}

FMemoryRoomManagerOvernightSpaces& FMemoryRoomManagerOvernightSpaces::Get(AMemoryRoomManager& M)
{
	if (!M.OvernightSpaces.IsValid())
	{
		M.OvernightSpaces = MakePimpl<FMemoryRoomManagerOvernightSpaces>();
	}
	return *M.OvernightSpaces;
}

bool FMemoryRoomManagerOvernightSpaces::IsAlbumWorld(const UWorld* World)
{
	if (!World)
	{
		return false;
	}
	const FName Map = FMemoryRoomSpaceRules::NormalizeMapName(World->GetOutermost()->GetName());
	return FMemoryRoomSpaceRules::LivesInMap(EMemoryRoomSpace::AlbumRoom, Map);
}

bool FMemoryRoomManagerOvernightSpaces::StartsInAlbumRoom(const AMemoryRoomManager& M)
{
	if (!IsAlbumWorld(M.GetWorld()))
	{
		return false;
	}
	const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(&M);
	return !Spaces || Spaces->GetCurrentSpace() == EMemoryRoomSpace::AlbumRoom;
}

void FMemoryRoomManagerOvernightSpaces::EnsureAlbumAnchor(AMemoryRoomManager& M)
{
	UWorld* World = M.GetWorld();
	UClass* AnchorClass = FindObject<UClass>(nullptr, MRSpacesB_AlbumAnchorClassPath);
	if (!World || !AnchorClass)
	{
		static bool MRSpacesB_bWarned = false;
		if (!MRSpacesB_bWarned)
		{
			MRSpacesB_bWarned = true;
			UE_LOG(LogMemoryRoom, Warning, TEXT("%s: the album anchor class is not available; the Album Room has no seat anchor."), *M.GetName());
		}
		return;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA(AnchorClass))
		{
			return;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	World->SpawnActor<AActor>(AnchorClass, M.GetActorTransform(), Params);
	UE_LOG(LogMemoryRoom, Log, TEXT("%s spawned the album anchor (none was placed in the map)."), *M.GetName());
}

void FMemoryRoomManagerOvernightSpaces::EnterAlbumRoom(AMemoryRoomManager& M)
{
	// No vine, hallway or clothesline here; photos still load and the anchor exists.
	Deactivate(M);
	if (AMemoryRoomHallwayActor* Hall = M.HallwayActor.Get())
	{
		Hall->SetHallVisible(false);
	}
	M.bHasMeadowPawnTransform = false;
	M.bHallwayStepping = false;
	M.ActiveSpace = EMemoryRoomSpace::AlbumRoom;
	EnsureAlbumAnchor(M);
}

bool FMemoryRoomManagerOvernightSpaces::ConsumeLayoutModeChange(AMemoryRoomManager& M)
{
	const bool bWants = MRSpacesB_ClotheslineWanted(M);
	if (!M.OvernightSpaces.IsValid() && !bWants)
	{
		return false;
	}
	FMemoryRoomManagerOvernightSpaces& S = Get(M);
	if (S.bWanted == bWants)
	{
		return false;
	}
	S.bWanted = bWants;
	return true;
}

void FMemoryRoomManagerOvernightSpaces::Deactivate(AMemoryRoomManager& M)
{
	if (!M.OvernightSpaces.IsValid())
	{
		return;
	}
	FMemoryRoomManagerOvernightSpaces& S = *M.OvernightSpaces;
	S.Upper = nullptr;
	for (const TWeakObjectPtr<AMemoryPhotoActor>& Photo : S.Hanging)
	{
		if (AMemoryPhotoActor* Print = Photo.Get())
		{
			Print->SetHangPivot(false, 0.0f);
		}
	}
	S.Hanging.Reset();
	if (AActor* Actor = M.ClotheslineActor)
	{
		Actor->Destroy();
	}
	M.ClotheslineActor = nullptr;
	if (S.bActive || S.bBuilt)
	{
		// Prints go back to the spiral on the next full pass.
		M.bHasVirtualLayoutKey = false;
		++M.HallwayLayoutRevision;
	}
	S.bActive = false;
	S.bBuilt = false;
	S.DrawnUpperPage = INDEX_NONE;
	S.DrawnLowerPage = INDEX_NONE;
}

bool FMemoryRoomManagerOvernightSpaces::PrepareClothesline(AMemoryRoomManager& M, int32 TotalPhotos)
{
	FMemoryRoomClotheslineLayout* Upper = MRSpacesB_GetUpper(M);
	if (!Upper || TotalPhotos <= 0)
	{
		Deactivate(M);
		return false;
	}
	FMemoryRoomManagerOvernightSpaces& S = Get(M);
	S.Upper = Upper;

	uint32 Key = HashCombine(GetTypeHash(TotalPhotos), GetTypeHash(M.PhotoClass.Get()));
	for (int32 Index = 0; Index < TotalPhotos; ++Index)
	{
		Key = HashCombine(Key, GetTypeHash(M.PhotoAspectRatios.IsValidIndex(Index) ? M.PhotoAspectRatios[Index] : 1.0f));
	}

	UWorld* World = M.GetWorld();
	if (!S.bBuilt || Key != S.BuiltKey)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		FVector HeadLocation = FVector::ZeroVector;
		FRotator HeadRotation = FRotator(0.0f, M.GetActorRotation().Yaw, 0.0f);
		if (PC)
		{
			PC->GetPlayerViewPoint(HeadLocation, HeadRotation);
		}
		const FVector Viewer = Pawn ? Pawn->GetActorLocation() : M.GetActorLocation();
		const float YawDegrees = HeadRotation.Yaw;

		FMemoryRoomClotheslineSettings Base;
		Base.ViewerPosition = Viewer;

		// Posts: the level's tagged actors when there are at least two, else a crescent round the player.
		struct FMRSpacesB_Anchor { float RelativeYaw; FVector Ground; bool bHasMesh; };
		TArray<FMRSpacesB_Anchor> Anchors;
		if (World)
		{
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* Actor = *It;
				if (!Actor->ActorHasTag(MRSpacesB_AnchorTag))
				{
					continue;
				}
				const FVector Ground = Actor->GetActorLocation();
				const UStaticMeshComponent* Mesh = Actor->FindComponentByClass<UStaticMeshComponent>();
				FMRSpacesB_Anchor Anchor;
				Anchor.RelativeYaw = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(Ground.Y - Viewer.Y, Ground.X - Viewer.X)) - YawDegrees);
				Anchor.Ground = Ground;
				Anchor.bHasMesh = Mesh && Mesh->GetStaticMesh();
				Anchors.Add(Anchor);
			}
		}
		TArray<FVector> Posts;
		S.bPostsHaveMeshes = false;
		if (Anchors.Num() >= 2)
		{
			Anchors.Sort([](const FMRSpacesB_Anchor& A, const FMRSpacesB_Anchor& B) { return A.RelativeYaw < B.RelativeYaw; });
			for (const FMRSpacesB_Anchor& Anchor : Anchors)
			{
				Posts.Add(Anchor.Ground + FVector(0.0f, 0.0f, Base.RopeHeightAtPostsCm));
				S.bPostsHaveMeshes |= Anchor.bHasMesh;
			}
		}
		else
		{
			FMemoryRoomClotheslineLayout::BuildCrescentPosts(Base, Posts);
			const FRotator Turn(0.0f, YawDegrees, 0.0f);
			for (FVector& Post : Posts)
			{
				Post = Viewer + Turn.RotateVector(Post - Viewer);
			}
		}
		TArray<FVector> LowerPosts = Posts;
		for (FVector& Post : LowerPosts)
		{
			Post.Z -= MRSpacesB_LowerDropCm;
		}

		// Card sizes: the photo's long edge is 36 cm, plus the print border. Even photos hang on the
		// upper rope, odd ones on the lower, so the two tiers together show about 24 per page.
		const AMemoryPhotoActor* Defaults = M.PhotoClass ? M.PhotoClass->GetDefaultObject<AMemoryPhotoActor>() : nullptr;
		S.PhotoScales.SetNumUninitialized(TotalPhotos);
		TArray<FVector2D> UpperSizes;
		TArray<FVector2D> LowerSizes;
		for (int32 Index = 0; Index < TotalPhotos; ++Index)
		{
			const float Aspect = M.PhotoAspectRatios.IsValidIndex(Index) ? M.PhotoAspectRatios[Index] : 1.0f;
			float Width = 40.0f;
			float Height = 30.0f;
			if (Defaults)
			{
				Defaults->GetDisplaySizeForAspect(Aspect, Width, Height);
			}
			const float Scale = MRSpacesB_PhotoLongEdgeCm / FMath::Max(FMath::Max(Width, Height), 1.0f);
			S.PhotoScales[Index] = Scale;
			const FVector2D Card(Width * Scale + MRSpacesB_BorderSideCm, Height * Scale + MRSpacesB_BorderTopBottomCm);
			((Index & 1) ? LowerSizes : UpperSizes).Add(Card);
		}

		Upper->Settings = Base;
		Upper->SetPosts(Posts);
		Upper->RebuildFromSizes(UpperSizes);
		S.Lower.Settings = Base;
		S.Lower.Settings.RopeHeightAtPostsCm -= MRSpacesB_LowerDropCm;
		S.Lower.Settings.EndMarginCm += MRSpacesB_LowerEndMarginExtraCm;
		S.Lower.SetPosts(LowerPosts);
		S.Lower.RebuildFromSizes(LowerSizes);

		S.bBuilt = true;
		S.BuiltKey = Key;
		S.DrawnUpperPage = INDEX_NONE;
		M.bHasVirtualLayoutKey = false;
		++M.HallwayLayoutRevision;
		UE_LOG(LogMemoryRoom, Log, TEXT("%s clothesline: %d photos, %d posts (%s), pages %d / %d."), *M.GetName(), TotalPhotos, Posts.Num(),
			Anchors.Num() >= 2 ? TEXT("level anchors") : TEXT("default crescent"), Upper->GetPageCount(), S.Lower.GetPageCount());
	}

	AMemoryRoomClotheslineActor* Actor = Cast<AMemoryRoomClotheslineActor>(M.ClotheslineActor);
	if (!IsValid(Actor) && World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Actor = World->SpawnActor<AMemoryRoomClotheslineActor>(AMemoryRoomClotheslineActor::StaticClass(), FTransform::Identity, Params);
		M.ClotheslineActor = Actor;
		S.DrawnUpperPage = INDEX_NONE;
	}
	S.bActive = true;

	if (Actor)
	{
		const float Scroll = GetClothesScroll(M);
		const int32 UpperPage = Upper->GetNearestPage(Scroll);
		const int32 LowerPage = S.Lower.GetNearestPage(Scroll);
		if (UpperPage != S.DrawnUpperPage || LowerPage != S.DrawnLowerPage)
		{
			Actor->Redraw(*Upper, &S.Lower, UpperPage, LowerPage, !S.bPostsHaveMeshes);
			S.DrawnUpperPage = UpperPage;
			S.DrawnLowerPage = LowerPage;
		}
	}
	return true;
}

float FMemoryRoomManagerOvernightSpaces::GetClothesScroll(AMemoryRoomManager& M)
{
	FMemoryRoomManagerOvernightSpaces& S = Get(M);
	if (!S.Upper)
	{
		return 0.0f;
	}
	float UpperMin = 0.0f, UpperMax = 0.0f, LowerMin = 0.0f, LowerMax = 0.0f;
	S.Upper->GetScrollLimits(UpperMin, UpperMax);
	S.Lower.GetScrollLimits(LowerMin, LowerMax);
	const float Low = FMath::Max(UpperMin, LowerMin);
	const float High = FMath::Max(Low, FMath::Min(UpperMax, LowerMax));
	// Scrolling forward through the photos turns the pages.
	return FMath::Clamp(-M.ScrollOffset / MRSpacesB_PhotosPerPage, Low, High);
}

void FMemoryRoomManagerOvernightSpaces::GetClothesVisibleRange(AMemoryRoomManager& M, float Scroll, int32& OutFirst, int32& OutLast)
{
	FMemoryRoomManagerOvernightSpaces& S = Get(M);
	int32 UpperFirst = 0, UpperLast = -1, LowerFirst = 0, LowerLast = -1;
	if (S.Upper)
	{
		S.Upper->GetVisibleRange(Scroll, UpperFirst, UpperLast);
	}
	S.Lower.GetVisibleRange(Scroll, LowerFirst, LowerLast);
	OutFirst = MAX_int32;
	OutLast = -1;
	if (UpperLast >= UpperFirst)
	{
		OutFirst = FMath::Min(OutFirst, UpperFirst * 2);
		OutLast = FMath::Max(OutLast, UpperLast * 2);
	}
	if (LowerLast >= LowerFirst)
	{
		OutFirst = FMath::Min(OutFirst, LowerFirst * 2 + 1);
		OutLast = FMath::Max(OutLast, LowerLast * 2 + 1);
	}
	if (OutLast < 0)
	{
		OutFirst = 0;
	}
}

void FMemoryRoomManagerOvernightSpaces::EvaluateClothes(AMemoryRoomManager& M, int32 PhotoIndex, float Scroll, FMemoryRoomLayoutSlot& OutSlot)
{
	FMemoryRoomManagerOvernightSpaces& S = Get(M);
	const FMemoryRoomClotheslineLayout* Layout = (PhotoIndex & 1) ? &S.Lower : S.Upper;
	OutSlot = FMemoryRoomLayoutSlot();
	if (Layout)
	{
		Layout->EvaluateSlot(PhotoIndex >> 1, Scroll, OutSlot);
	}
}

float FMemoryRoomManagerOvernightSpaces::GetClothesBaseScale(AMemoryRoomManager& M, int32 PhotoIndex)
{
	const FMemoryRoomManagerOvernightSpaces& S = Get(M);
	return S.PhotoScales.IsValidIndex(PhotoIndex) ? S.PhotoScales[PhotoIndex] : 1.0f;
}

FTransform FMemoryRoomManagerOvernightSpaces::MakeClothesTransform(const AMemoryRoomManager& M, const FMemoryRoomLayoutSlot& Slot)
{
	// Slot is already in world space (the layout was built from the player's world position).
	return FTransform(Slot.Rotation + M.PhotoRotationOffset, Slot.Location, FVector::OneVector);
}

void FMemoryRoomManagerOvernightSpaces::ApplyClothesPrint(AMemoryRoomManager& M, AMemoryPhotoActor* Photo, int32 PhotoIndex, const FTransform& World)
{
	M.SetPhotoHome(Photo, PhotoIndex, World);
	FMemoryRoomManagerOvernightSpaces& S = Get(M);
	if (!S.Hanging.Contains(Photo))
	{
		// Pivot on the top edge, sway never above 8 degrees (the print owns the motion).
		Photo->SetHangPivot(true, 1.0f);
		S.Hanging.Add(Photo);
	}
}

void AMemoryRoomManager::SetPhotoHome(AMemoryPhotoActor* Photo, int32 PhotoIndex, const FTransform& HomeWorld, int32 AlbumSpread)
{
	if (!Photo)
	{
		return;
	}
	FMemoryRoomPhotoHome Home;
	Home.Space = ActiveSpace;
	Home.PhotoIndex = PhotoIndex;
	Home.HomeWorld = HomeWorld;
	Home.AlbumSpread = AlbumSpread;
	Photo->SetHome(Home);
}
