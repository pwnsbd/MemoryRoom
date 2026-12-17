// Fill out your copyright notice in the Description page of Project Settings.

#include "Input/MemoryRoomHandInputComponent.h"

#include "App/AMemoryRoomManager.h"
#include "Spaces/MemoryRoomAlbumBookActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputCoreTypes.h"
#include "Prints/MemoryPhotoActor.h"
#include "Interaction/MemoryRoomSelectionComponent.h"

// Kill switches (architecture.md 3, interaction.md table talk 3). T2b owns their registration.
static TAutoConsoleVariable<int32> CVarMRHandIn_Enabled(
	TEXT("mr.Hands.Enabled"), 1,
	TEXT("Bare hands drive the photo pointer (1). 0: hands do nothing and controllers behave as before."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRHandIn_Throw(
	TEXT("mr.Hands.Throw"), 1,
	TEXT("A fast release away from the head throws the print to a viewing spot 250 cm away (1, image-viewing.md V3). 0: releases behave as before."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRHandIn_PageSwipe(
	TEXT("mr.Hands.PageSwipe"), 0,
	TEXT("Fingertip swipe across an album page flips it (0 off until tuned; read by the album)."),
	ECVF_Default);

namespace
{
	// Page swipe: hand within this of the book, sideways faster than this for this long, then a lockout.
	constexpr float MRW3_SwipeReachCm = 45.0f;
	constexpr float MRW3_SwipeSpeedCmS = 90.0f;
	constexpr double MRW3_SwipeHoldSeconds = 0.08;
	constexpr double MRW3_SwipeLockSeconds = 0.4;
}

static TAutoConsoleVariable<int32> CVarMRHandIn_PalmSummon(
	TEXT("mr.Hands.PalmSummon"), 0,
	TEXT("Palm up + pinch held 400 ms toggles the menu (0 off until tuned in the headset)."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRHandIn_PlaceInSpace(
	TEXT("mr.Hands.PlaceInSpace"), 0,
	TEXT("A still release away from the head leaves the print in the air (0: it goes home)."),
	ECVF_Default);

static TAutoConsoleVariable<int32> CVarMRHandIn_Debug(
	TEXT("mr.HandDebug"), 0,
	TEXT("1: draw each hand's ray, pinch point, pinch gap and last release."),
	ECVF_Default);

namespace
{
	constexpr int32 MRHandIn_KeypointCount = 26;
	constexpr float MRHandIn_DebugRayCm = 300.f;
	// The near-take aim starts this far behind the pinch point so the selection trace enters the print.
	constexpr float MRHandIn_NearAimBackCm = 10.f;

	int32 MRHandIn_Index(EMemoryRoomHand Hand)
	{
		return Hand == EMemoryRoomHand::Left ? 1 : 0;
	}

	EControllerHand MRHandIn_ToControllerHand(EMemoryRoomHand Hand)
	{
		return Hand == EMemoryRoomHand::Left ? EControllerHand::Left : EControllerHand::Right;
	}

	const TCHAR* MRHandIn_KindName(EMemoryRoomReleaseKind Kind)
	{
		switch (Kind)
		{
		case EMemoryRoomReleaseKind::Auto: return TEXT("Auto");
		case EMemoryRoomReleaseKind::LetGo: return TEXT("LetGo");
		case EMemoryRoomReleaseKind::PlaceInSpace: return TEXT("PlaceInSpace");
		case EMemoryRoomReleaseKind::ThrowEnlarge: return TEXT("ThrowEnlarge");
		case EMemoryRoomReleaseKind::PullBack: return TEXT("PullBack");
		case EMemoryRoomReleaseKind::Cancel: return TEXT("Cancel");
		default: return TEXT("?");
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Pure helpers

bool FMRHandSummonFold::Update(bool bSummonPressed, bool bSelectDown)
{
	if (bLatched)
	{
		// One pinch-and-hold is one toggle, however long it is held: re-arm only when the pinch opens.
		if (!bSelectDown && !bSummonPressed)
		{
			bLatched = false;
		}
		return false;
	}
	if (bSummonPressed)
	{
		bLatched = true;
		return true;
	}
	return false;
}

bool FMRNearTakeRule::Qualifies(float DistanceToPrintCm, float DistanceToCentreCm) const
{
	const bool bNearEdge = DistanceToPrintCm >= 0.f && DistanceToPrintCm <= EdgeRadiusCm;
	const bool bNearCentre = DistanceToCentreCm >= 0.f && DistanceToCentreCm <= CentreRadiusCm;
	return bNearEdge || bNearCentre;
}

float FMRNearTakeRule::Score(float DistanceToPrintCm, float DistanceToCentreCm) const
{
	return DistanceToPrintCm >= 0.f ? DistanceToPrintCm : DistanceToCentreCm;
}

// ---------------------------------------------------------------------------------------------
// Component

UMemoryRoomHandInputComponent::UMemoryRoomHandInputComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UMemoryRoomHandInputComponent::BeginPlay()
{
	Super::BeginPlay();
	ResolveSelection();
}

void UMemoryRoomHandInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopAll();
	if (UMemoryRoomSelectionComponent* Sel = Selection.Get())
	{
		Sel->OnPhotoGrabbed.Remove(GrabbedHandle);
	}
	GrabbedHandle.Reset();
	bGrabDelegateBound = false;
	Super::EndPlay(EndPlayReason);
}

bool UMemoryRoomHandInputComponent::IsHandDriving(EMemoryRoomHand Hand) const
{
	return Hands[MRHandIn_Index(Hand)].bDriving;
}

const FMemoryRoomHandIntent& UMemoryRoomHandInputComponent::GetLastIntent(EMemoryRoomHand Hand) const
{
	return Hands[MRHandIn_Index(Hand)].Intent;
}

UMemoryRoomSelectionComponent* UMemoryRoomHandInputComponent::ResolveSelection()
{
	UMemoryRoomSelectionComponent* Sel = Selection.Get();
	if (!Sel)
	{
		AActor* Owner = GetOwner();
		Sel = Owner ? Owner->FindComponentByClass<UMemoryRoomSelectionComponent>() : nullptr;
		Selection = Sel;
		bPrerequisiteAdded = false;
		bGrabDelegateBound = false;
	}
	if (Sel)
	{
		if (!bPrerequisiteAdded)
		{
			// The selection component reads this tick's override (and its rewound press ray) in its own tick.
			Sel->AddTickPrerequisiteComponent(this);
			bPrerequisiteAdded = true;
		}
		if (!bGrabDelegateBound)
		{
			GrabbedHandle = Sel->OnPhotoGrabbed.AddUObject(this, &UMemoryRoomHandInputComponent::HandlePhotoGrabbed);
			bGrabDelegateBound = true;
		}
	}
	return Sel;
}

AMemoryRoomManager* UMemoryRoomHandInputComponent::ResolveManager()
{
	if (!Manager.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AMemoryRoomManager> It(World); It; ++It)
			{
				Manager = *It;
				break;
			}
		}
	}
	return Manager.Get();
}

FTransform UMemoryRoomHandInputComponent::GetHeadTransform() const
{
	if (const AActor* Owner = GetOwner())
	{
		if (const UCameraComponent* Camera = Owner->FindComponentByClass<UCameraComponent>())
		{
			return Camera->GetComponentTransform();
		}
	}
	if (const UWorld* World = GetWorld())
	{
		if (const APlayerController* PC = World->GetFirstPlayerController())
		{
			FVector Location;
			FRotator Rotation;
			PC->GetPlayerViewPoint(Location, Rotation);
			return FTransform(Rotation, Location);
		}
	}
	return FTransform::Identity;
}

void UMemoryRoomHandInputComponent::ApplyConfigs()
{
	const bool bPalmSummon = CVarMRHandIn_PalmSummon.GetValueOnGameThread() != 0;
	for (FHandSlot& Slot : Hands)
	{
		Slot.Pipeline.Pinch.Config.bPalmSummonEnabled = bPalmSummon;
	}
	Classifier.Config.bThrowEnabled = CVarMRHandIn_Throw.GetValueOnGameThread() != 0;
	Classifier.Config.bPlaceInSpaceEnabled = CVarMRHandIn_PlaceInSpace.GetValueOnGameThread() != 0;
}

void UMemoryRoomHandInputComponent::StopAll()
{
	UMemoryRoomSelectionComponent* Sel = Selection.Get();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FHandSlot& Slot = Hands[Index];
		const EMemoryRoomHand Hand = Index == 1 ? EMemoryRoomHand::Left : EMemoryRoomHand::Right;
		if (Sel)
		{
			if (Slot.bHolding && Sel->GetGrabbedPhoto(Hand))
			{
				// A switch mid-grab lets go first (architecture.md 3).
				Sel->ReleaseGrabbedPhotoAs(Hand, EMemoryRoomReleaseKind::LetGo, FVector::ZeroVector);
			}
			if (Sel->HasPointerOverride(Hand))
			{
				Sel->ClearPointerOverride(Hand);
			}
		}
		Slot.Pipeline.Reset();
		Slot.Intent = FMemoryRoomHandIntent();
		Slot.SummonFold.Reset();
		Slot.bDriving = false;
		Slot.bHolding = false;
		Slot.bRayHadTarget = false;
	}
}

void UMemoryRoomHandInputComponent::HandlePhotoGrabbed(AMemoryPhotoActor* Photo, EMemoryRoomHand Hand)
{
	FHandSlot& Slot = Hands[MRHandIn_Index(Hand)];
	if (!Slot.bDriving)
	{
		// A controller grab: not ours.
		return;
	}
	Slot.bHolding = true;
	if (const UWorld* World = GetWorld())
	{
		Slot.GrabTime = World->GetTimeSeconds();
	}
}

void UMemoryRoomHandInputComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (CVarMRHandIn_Enabled.GetValueOnGameThread() == 0)
	{
		bool bAnyActive = false;
		for (const FHandSlot& Slot : Hands)
		{
			bAnyActive |= Slot.bDriving || Slot.bHolding;
		}
		if (bAnyActive)
		{
			StopAll();
		}
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !ResolveSelection())
	{
		return;
	}

	ApplyConfigs();
	const double Now = World->GetTimeSeconds();
	const FTransform Head = GetHeadTransform();
	TickHand(EMemoryRoomHand::Right, Now, Head);
	TickHand(EMemoryRoomHand::Left, Now, Head);
}

void UMemoryRoomHandInputComponent::TickHand(EMemoryRoomHand Hand, double Now, const FTransform& Head)
{
	UMemoryRoomSelectionComponent* Sel = Selection.Get();
	FHandSlot& Slot = Hands[MRHandIn_Index(Hand)];

	UHeadMountedDisplayFunctionLibrary::GetHandTrackingState(this, EXRSpaceType::UnrealWorldSpace, MRHandIn_ToControllerHand(Hand), Slot.Tracking);
	// Last-known poses come back bValid when untracked, so the status must be checked too (hand-api.md).
	const bool bTracked = Slot.Tracking.bValid
		&& Slot.Tracking.TrackingStatus == ETrackingStatus::Tracked
		&& Slot.Tracking.HandKeyLocations.Num() == MRHandIn_KeypointCount;

	FMRHandFrame Frame;
	if (bTracked)
	{
		Frame.SetFromKeypoints(Slot.Tracking.HandKeyLocations, Slot.Tracking.HandKeyRadii);
	}
	Frame.TimeSeconds = Now;
	Frame.bTracked = bTracked;
	Frame.Hmd = Head;
	Frame.Hand = Hand;
	Frame.bRayHasTarget = Slot.bRayHadTarget;

	Slot.Pipeline.Tick(Frame, Slot.Intent);
	Slot.Intent.bSummonPressed = Slot.Pipeline.SummonPressed();
	Slot.Intent.bInLostGrace = Slot.Pipeline.IsInLostGrace();

	// A controller grab in progress on this hand keeps the controller in charge.
	const bool bControllerHolding = !Slot.bHolding && Sel->GetGrabbedPhoto(Hand) != nullptr;
	const bool bWantDrive = (bTracked || Slot.Intent.bInLostGrace || Slot.bHolding) && !bControllerHolding;

	if (bTracked && Slot.Intent.bSelectPressed)
	{
		PlayPinchSound(true, Slot.Intent.GripTransform.GetLocation());

		// Near take wins over far: aim this press frame's ray into the print within reach.
		if (bWantDrive && !Sel->GetGrabbedPhoto(EMemoryRoomHand::Right) && !Sel->GetGrabbedPhoto(EMemoryRoomHand::Left))
		{
			FVector AimPoint;
			if (FindNearPrint(Frame.GetPinchPoint(), AimPoint))
			{
				FVector Dir = AimPoint - Frame.GetPinchPoint();
				if (!Dir.Normalize())
				{
					Dir = AimPoint - Head.GetLocation();
					if (!Dir.Normalize())
					{
						Dir = Slot.Intent.RayDirection;
					}
				}
				Slot.Intent.RayDirection = Dir;
				Slot.Intent.RayOrigin = Frame.GetPinchPoint() - Dir * MRHandIn_NearAimBackCm;
			}
		}
	}

	// Release: classified here (tracking loss -> in place), sent before the override goes away.
	if (Slot.Intent.bSelectReleased)
	{
		if (!Slot.Pipeline.ReleasedByTrackingLoss())
		{
			PlayPinchSound(false, Slot.Intent.GripTransform.GetLocation());
		}
		if (Slot.bHolding)
		{
			FMRReleaseInput Input;
			Input.History = &Slot.Pipeline.Motion;
			Input.HeldSeconds = static_cast<float>(Now - Slot.GrabTime);
			Input.HeadLocation = Head.GetLocation();
			Input.ReleaseLocation = Slot.Intent.GripTransform.GetLocation();
			Input.bTrackingLost = Slot.Pipeline.ReleasedByTrackingLoss();
			Slot.LastRelease = Classifier.Classify(Input);
			Slot.bHasLastRelease = true;
			Slot.bHolding = false;
			if (Sel->GetGrabbedPhoto(Hand))
			{
				Sel->ReleaseGrabbedPhotoAs(Hand, Slot.LastRelease.Kind, Slot.LastRelease.VelocityCmS);
			}
		}
	}
	if (Slot.bHolding && !Sel->GetGrabbedPhoto(Hand))
	{
		// Released elsewhere (trigger, reset, destroyed).
		Slot.bHolding = false;
	}

	if (bWantDrive && (bTracked || Slot.Intent.bInLostGrace))
	{
		Sel->SetPointerOverride(Hand, Slot.Intent);
		Slot.bDriving = true;
	}
	else if (Slot.bDriving || Sel->HasPointerOverride(Hand))
	{
		Sel->ClearPointerOverride(Hand);
		Slot.bDriving = false;
	}

	if (CVarMRHandIn_PageSwipe.GetValueOnGameThread() != 0)
	{
		TickPageSwipe(Slot, Now, bTracked);
	}

	// Palm-up summon: one pinch-and-hold is one menu toggle (mr.Hands.PalmSummon, off by default).
	if (Slot.SummonFold.Update(Slot.Intent.bSummonPressed, Slot.Intent.bSelectDown)
		&& CVarMRHandIn_PalmSummon.GetValueOnGameThread() != 0)
	{
		if (AMemoryRoomManager* RoomManager = ResolveManager())
		{
			RoomManager->ToggleMemoryRoomMenu();
		}
	}

	// Next frame's palm-up gate needs to know whether the ray rests on a photo; only traced when summon is on.
	Slot.bRayHadTarget = false;
	if (bTracked && CVarMRHandIn_PalmSummon.GetValueOnGameThread() != 0)
	{
		if (UWorld* World = GetWorld())
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MemoryRoomHandSummonGate), false, GetOwner());
			const FVector Start = Slot.Intent.RayOrigin;
			if (World->LineTraceSingleByChannel(Hit, Start, Start + Slot.Intent.RayDirection * 2000.f, ECC_Visibility, Params))
			{
				Slot.bRayHadTarget = Cast<AMemoryPhotoActor>(Hit.GetActor()) != nullptr;
			}
		}
	}

	if (CVarMRHandIn_Debug.GetValueOnGameThread() != 0)
	{
		DrawDebug(Hand);
	}
}

void UMemoryRoomHandInputComponent::TickPageSwipe(FHandSlot& Slot, double Now, bool bTracked)
{
	AMemoryRoomManager* RoomManager = bTracked ? ResolveManager() : nullptr;
	AMemoryRoomAlbumBookActor* Book = nullptr;
	if (RoomManager && RoomManager->GetActiveSpace() == EMemoryRoomSpace::AlbumRoom)
	{
		if (!SwipeBook.IsValid())
		{
			SwipeBook = AMemoryRoomAlbumBookActor::Find(GetWorld());
		}
		Book = SwipeBook.Get();
	}
	const FVector Pos = Slot.Intent.GripTransform.GetLocation();
	// Open hand only: a pinch or a held print is not a swipe.
	if (!Book || Slot.Intent.bSelectDown || Slot.bHolding || FVector::Dist(Pos, Book->GetActorLocation()) > MRW3_SwipeReachCm)
	{
		Slot.bSwipeHasLast = false;
		Slot.SwipeSign = 0;
		return;
	}
	if (Slot.bSwipeHasLast && Now > Slot.SwipeLastTime)
	{
		// The book's Y runs left to right across the spread.
		const float SideCmS = static_cast<float>(FVector::DotProduct(Pos - Slot.SwipeLastPos, Book->GetActorRightVector()) / (Now - Slot.SwipeLastTime));
		const int32 Sign = SideCmS > MRW3_SwipeSpeedCmS ? 1 : (SideCmS < -MRW3_SwipeSpeedCmS ? -1 : 0);
		if (Sign == 0 || Sign != Slot.SwipeSign)
		{
			Slot.SwipeSign = Sign;
			Slot.SwipeStart = Now;
		}
		else if (Now >= Slot.SwipeLockUntil && Now - Slot.SwipeStart >= MRW3_SwipeHoldSeconds)
		{
			// Right to left turns forward, as when flipping a real page.
			if (Sign < 0)
			{
				Book->NextPage();
			}
			else
			{
				Book->PrevPage();
			}
			Slot.SwipeLockUntil = Now + MRW3_SwipeLockSeconds;
			Slot.SwipeSign = 0;
		}
	}
	Slot.SwipeLastPos = Pos;
	Slot.SwipeLastTime = Now;
	Slot.bSwipeHasLast = true;
}

AMemoryPhotoActor* UMemoryRoomHandInputComponent::FindNearPrint(const FVector& PinchPoint, FVector& OutAimPoint)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const float QueryRadius = FMath::Max(NearTake.EdgeRadiusCm, NearTake.CentreRadiusCm);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MemoryRoomHandNearTake), false, GetOwner());
	NearOverlaps.Reset();
	World->OverlapMultiByChannel(NearOverlaps, PinchPoint, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(QueryRadius), Params);

	AMemoryPhotoActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : NearOverlaps)
	{
		AMemoryPhotoActor* Photo = Cast<AMemoryPhotoActor>(Overlap.GetActor());
		const UPrimitiveComponent* Prim = Overlap.GetComponent();
		if (!Photo || !Prim || Photo->IsHidden())
		{
			continue;
		}

		FVector Closest = Prim->Bounds.Origin;
		float ToPrint = Prim->GetClosestPointOnCollision(PinchPoint, Closest);
		if (ToPrint < 0.f)
		{
			// No simple collision to query: fall back to the bounds box.
			const FBox Box = Prim->Bounds.GetBox();
			Closest = Box.GetClosestPointTo(PinchPoint);
			ToPrint = FVector::Dist(Closest, PinchPoint);
		}
		const FVector Centre = Prim->Bounds.Origin;
		const float ToCentre = FVector::Dist(Centre, PinchPoint);
		if (!NearTake.Qualifies(ToPrint, ToCentre))
		{
			continue;
		}
		const float Score = NearTake.Score(ToPrint, ToCentre);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Photo;
			// Aim at the centre: a trace through the middle of the print cannot slip past its edge.
			OutAimPoint = Centre;
		}
	}
	return Best;
}

void UMemoryRoomHandInputComponent::PlayPinchSound(bool bDown, const FVector& Location) const
{
	// Bare hands get sound only: AnyHand + Hand source means the bus plays no haptic.
	UMemoryRoomFeedbackSubsystem* Bus = UMemoryRoomFeedbackSubsystem::Get(this);
	if (!Bus || !Bus->IsEnabled())
	{
		return;
	}
	FMemoryRoomFeedbackContext Ctx;
	Ctx.Location = Location.IsNearlyZero() ? FVector(0.0, 0.0, 1.0) : Location;
	Ctx.bSpatial = false;
	Ctx.Hand = EControllerHand::AnyHand;
	Ctx.Source = EMemoryRoomPointerSource::Hand;
	Bus->Play(bDown ? EMemoryRoomFeedback::PinchDown : EMemoryRoomFeedback::PinchUp, Ctx);
}

void UMemoryRoomHandInputComponent::DrawDebug(EMemoryRoomHand Hand) const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	const FHandSlot& Slot = Hands[MRHandIn_Index(Hand)];
	if (!World || !(Slot.Intent.bTracked || Slot.Intent.bInLostGrace))
	{
		return;
	}

	const FMRPinchOutput& Pinch = Slot.Pipeline.GetLastPinch();
	const FVector Origin = Slot.Intent.RayOrigin;
	const FColor RayColor = Slot.Intent.bSelectDown ? FColor::Green : (Slot.Intent.bInLostGrace ? FColor::Orange : FColor::White);
	DrawDebugLine(World, Origin, Origin + Slot.Intent.RayDirection * MRHandIn_DebugRayCm, RayColor, false, 0.f, 0, 0.3f);

	const FMRRay Rewound = Slot.Pipeline.Aim.GetRewoundRay(Slot.Pipeline.Aim.Config.PressRewindSeconds);
	if (Rewound.bValid)
	{
		DrawDebugLine(World, Rewound.Origin, Rewound.Origin + Rewound.Direction * MRHandIn_DebugRayCm, FColor::Blue, false, 0.f, 0, 0.15f);
	}

	const FVector Pinch3D = Slot.Intent.GripTransform.GetLocation();
	DrawDebugSphere(World, Pinch3D, 0.8f, 8, Pinch.bPinched ? FColor::Green : FColor::Yellow, false, 0.f);

	FString Text = FString::Printf(TEXT("%s gap %.1f cm x%.2f %s"),
		Hand == EMemoryRoomHand::Left ? TEXT("L") : TEXT("R"), Pinch.TipDistanceCm, Pinch.HandScale,
		Slot.bHolding ? TEXT("HOLD") : TEXT(""));
	if (Slot.bHasLastRelease)
	{
		Text += FString::Printf(TEXT("\nlast %s %.0f cm/s %.0f deg%s"), MRHandIn_KindName(Slot.LastRelease.Kind),
			Slot.LastRelease.SpeedCmS, Slot.LastRelease.ElevationDeg, Slot.LastRelease.bTrackingLost ? TEXT(" lost") : TEXT(""));
	}
	DrawDebugString(World, Pinch3D + FVector(0.0, 0.0, 8.0), Text, nullptr, FColor::White, 0.f, false, 1.0f);
#endif
}
