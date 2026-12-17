// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomHallwayActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Menu/MemoryRoomUIGlass.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The engine cube is 100 cm on a side, centred on its origin.
	constexpr float HallwayCubeSizeCm = 100.0f;
	constexpr float HallwaySlabThicknessCm = 10.0f;

	// A box from its centre and its full size in centimetres.
	FTransform HallwayBox(const FVector& Centre, const FVector& SizeCm)
	{
		return FTransform(FRotator::ZeroRotator, Centre, SizeCm / HallwayCubeSizeCm);
	}
}

AMemoryRoomHallwayActor::AMemoryRoomHallwayActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	auto MakeSurface = [this, Root](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Surface = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Surface->SetupAttachment(Root);
		if (CubeMesh.Succeeded())
		{
			Surface->SetStaticMesh(CubeMesh.Object);
		}
		Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Surface->SetCastShadow(false);
		Surface->SetGenerateOverlapEvents(false);
		Surface->bAffectDistanceFieldLighting = false;
		return Surface;
	};

	Floor = MakeSurface(TEXT("Floor"));
	// The floor is the one solid surface, in case the player's pawn has gravity.
	Floor->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Runner = MakeSurface(TEXT("Runner"));
	Ceiling = MakeSurface(TEXT("Ceiling"));
	LeftWall = MakeSurface(TEXT("LeftWall"));
	RightWall = MakeSurface(TEXT("RightWall"));
	BackWall = MakeSurface(TEXT("BackWall"));
	EndGlow = MakeSurface(TEXT("EndGlow"));

	Pilasters = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Pilasters"));
	Pilasters->SetupAttachment(Root);
	if (CubeMesh.Succeeded())
	{
		Pilasters->SetStaticMesh(CubeMesh.Object);
	}
	Pilasters->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pilasters->SetCastShadow(false);
	Pilasters->SetGenerateOverlapEvents(false);
}

AMemoryRoomHallwayActor* AMemoryRoomHallwayActor::FindOrSpawn(UWorld* World, TSubclassOf<AMemoryRoomHallwayActor> HallwayClass)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AMemoryRoomHallwayActor> It(World); It;)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* ClassToSpawn = HallwayClass ? HallwayClass.Get() : AMemoryRoomHallwayActor::StaticClass();
	return World->SpawnActor<AMemoryRoomHallwayActor>(ClassToSpawn, FTransform::Identity, Params);
}

void AMemoryRoomHallwayActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	LayOutSurfaces();
}

void AMemoryRoomHallwayActor::BeginPlay()
{
	Super::BeginPlay();
	LayOutSurfaces();
	ApplyMaterials();
}

void AMemoryRoomHallwayActor::LayOutSurfaces()
{
	const float HalfWidth = FMath::Max(WallHalfWidthCm, 100.0f);
	// Walls stand a little behind the frames so a frame never sinks into its wall.
	const float WallFace = HalfWidth + 8.0f;
	const float Height = FMath::Max(CeilingHeightCm, 220.0f);
	const float Back = FMath::Max(BackWallDistanceCm, 60.0f);
	const float Length = FMath::Max(HallLengthCm, 500.0f);
	const float SpanX = Length + Back;
	const float CentreX = (Length - Back) * 0.5f;
	const float InnerWidth = WallFace * 2.0f;
	const float T = HallwaySlabThicknessCm;

	Floor->SetRelativeTransform(HallwayBox(FVector(CentreX, 0.0f, -T * 0.5f), FVector(SpanX, InnerWidth + 2.0f * T, T)));
	// A long rug down the middle: it runs to the glow, which gives the eye a line to follow.
	Runner->SetRelativeTransform(HallwayBox(FVector(CentreX, 0.0f, 0.3f), FVector(SpanX, 130.0f, 0.6f)));
	Ceiling->SetRelativeTransform(HallwayBox(FVector(CentreX, 0.0f, Height + T * 0.5f), FVector(SpanX, InnerWidth + 2.0f * T, T)));
	LeftWall->SetRelativeTransform(HallwayBox(FVector(CentreX, -(WallFace + T * 0.5f), Height * 0.5f), FVector(SpanX, T, Height)));
	RightWall->SetRelativeTransform(HallwayBox(FVector(CentreX, WallFace + T * 0.5f, Height * 0.5f), FVector(SpanX, T, Height)));
	BackWall->SetRelativeTransform(HallwayBox(FVector(-Back - T * 0.5f, 0.0f, Height * 0.5f), FVector(T, InnerWidth, Height)));
	EndGlow->SetRelativeTransform(HallwayBox(FVector(Length + T * 0.5f, 0.0f, Height * 0.5f), FVector(T, InnerWidth, Height)));

	Pilasters->ClearInstances();
	const float Spacing = FMath::Max(PilasterSpacingCm, 100.0f);
	const FVector PilasterSize(24.0f, 6.0f, Height);
	for (float X = -Back + Spacing * 0.5f; X < Length; X += Spacing)
	{
		for (const float Side : { -1.0f, 1.0f })
		{
			const FVector Centre(X, Side * (WallFace - PilasterSize.Y * 0.5f), Height * 0.5f);
			Pilasters->AddInstance(HallwayBox(Centre, PilasterSize));
		}
	}
}

void AMemoryRoomHallwayActor::ApplyMaterials()
{
	UMaterialInterface* Base = MemoryRoomUI::LoadGlassBaseMaterial();

	// Walls get a top-lit ramp: the cube maps V down each face, so the top of the wall is the
	// top of the texture.
	UMaterialInstanceDynamic* WallMaterial = MemoryRoomUI::MakeTextureMaterial(Base, MemoryRoomUI::MakeVerticalGradientTexture(WallTopColor, WallBottomColor, 64, 1.2f), this);
	LeftWall->SetMaterial(0, WallMaterial);
	RightWall->SetMaterial(0, WallMaterial);
	BackWall->SetMaterial(0, WallMaterial);

	Floor->SetMaterial(0, MemoryRoomUI::MakeSolidMaterial(Base, FloorColor, this));
	Runner->SetMaterial(0, MemoryRoomUI::MakeSolidMaterial(Base, RunnerColor, this));
	Ceiling->SetMaterial(0, MemoryRoomUI::MakeSolidMaterial(Base, CeilingColor, this));
	Pilasters->SetMaterial(0, MemoryRoomUI::MakeSolidMaterial(Base, PilasterColor, this));
	EndGlow->SetMaterial(0, MemoryRoomUI::MakeSolidMaterial(Base, EndGlowColor, this));
}

void AMemoryRoomHallwayActor::PlaceAt(const FVector& FloorLocation, float Yaw)
{
	SetActorLocationAndRotation(FloorLocation, FRotator(0.0f, Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AMemoryRoomHallwayActor::SetHallVisible(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}
