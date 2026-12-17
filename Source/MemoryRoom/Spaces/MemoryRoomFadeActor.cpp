// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomFadeActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Menu/MemoryRoomUIGlass.h"
#include "UObject/ConstructorHelpers.h"

AMemoryRoomFadeActor::AMemoryRoomFadeActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the camera has its final pose for the frame, so the card never lags a head turn.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));

	auto MakeCard = [this, Root](const TCHAR* Name, float Pitch) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Card = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Card->SetupAttachment(Root);
		if (PlaneMesh.Succeeded())
		{
			Card->SetStaticMesh(PlaneMesh.Object);
		}
		// The engine plane lies flat with its face up (+Z). Pitch 90 turns that face toward
		// -X, back at the eyes; -90 turns it away.
		Card->SetRelativeRotation(FRotator(Pitch, 0.0f, 0.0f));
		// The 100 cm plane at 2x reaches well past the edge of view at 12 cm.
		Card->SetRelativeScale3D(FVector(2.0f));
		Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Card->SetCastShadow(false);
		Card->SetGenerateOverlapEvents(false);
		Card->SetHiddenInGame(true);
		// Draw over everything else that is translucent.
		Card->SetTranslucentSortPriority(1000);
		return Card;
	};

	FrontCard = MakeCard(TEXT("FrontCard"), 90.0f);
	BackCard = MakeCard(TEXT("BackCard"), -90.0f);
}

void AMemoryRoomFadeActor::BeginPlay()
{
	Super::BeginPlay();

	FadeTexture = MemoryRoomUI::MakeSolidTexture(FLinearColor(FadeColor.R, FadeColor.G, FadeColor.B, 0.0f));
	FadeMaterial = MemoryRoomUI::MakeTranslucentMaterial(nullptr, FadeTexture, this);
	if (FadeMaterial)
	{
		FrontCard->SetMaterial(0, FadeMaterial);
		BackCard->SetMaterial(0, FadeMaterial);
	}
	FollowView();
}

void AMemoryRoomFadeActor::SetFadeAmount(float Amount)
{
	const float Clamped = FMath::Clamp(Amount, 0.0f, 1.0f);
	if (FMath::IsNearlyEqual(Clamped, CurrentAmount, 0.001f))
	{
		return;
	}
	CurrentAmount = Clamped;

	const bool bShow = CurrentAmount > 0.001f;
	FrontCard->SetHiddenInGame(!bShow);
	BackCard->SetHiddenInGame(!bShow);
	if (FadeTexture)
	{
		MemoryRoomUI::UpdateSolidTexture(FadeTexture, FLinearColor(FadeColor.R, FadeColor.G, FadeColor.B, CurrentAmount));
	}
	FollowView();
}

void AMemoryRoomFadeActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (CurrentAmount > 0.001f)
	{
		FollowView();
	}
}

void AMemoryRoomFadeActor::FollowView()
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	// Ride on the pawn's camera, so the card goes wherever the camera goes in the same frame,
	// including the jump between spaces while the screen is dark. GetPlayerViewPoint would
	// read last frame's camera and leave the card behind for one frame.
	const APawn* Pawn = PC->GetPawn();
	UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (Camera)
	{
		if (GetRootComponent()->GetAttachParent() != Camera)
		{
			AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		}
		SetActorRelativeLocation(FVector(DistanceCm, 0.0f, 0.0f));
		SetActorRelativeRotation(FRotator::ZeroRotator);
		return;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	SetActorLocationAndRotation(ViewLocation + ViewRotation.Vector() * DistanceCm, ViewRotation, false, nullptr, ETeleportType::TeleportPhysics);
}
