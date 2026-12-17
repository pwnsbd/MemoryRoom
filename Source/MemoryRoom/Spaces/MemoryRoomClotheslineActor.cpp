// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomClotheslineActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Rope samples per span are reused; the sag curve is smooth, so 12 segments is plenty.
	constexpr int32 MRCloth_MaxSegments = 32;

	// Colours from artist.md, set as linear values (never positional colour constructors).
	FLinearColor MRCloth_Wood() { return FLinearColor::FromSRGBColor(FColor(0x7A, 0x6A, 0x55, 0xFF)); }
	FLinearColor MRCloth_Peg() { return FLinearColor::FromSRGBColor(FColor(0xC9, 0xA8, 0x78, 0xFF)); }
	FLinearColor MRCloth_Rope() { return FLinearColor::FromSRGBColor(FColor(0xE6, 0xDD, 0xC8, 0xFF)); }

	UInstancedStaticMeshComponent* MRCloth_MakeComponent(AMemoryRoomClotheslineActor* Owner, const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		UInstancedStaticMeshComponent* Component = Owner->CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->bCastDynamicShadow = false;
		Component->bAffectDistanceFieldLighting = false;
		Component->bReceivesDecals = false;
		if (Mesh)
		{
			Component->SetStaticMesh(Mesh);
		}
		if (Material)
		{
			Component->SetMaterial(0, Material);
		}
		return Component;
	}
}

AMemoryRoomClotheslineActor::AMemoryRoomClotheslineActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// Engine basic shapes only; anything else is a soft reference loaded at BeginPlay.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BasicMaterial = MaterialFinder.Succeeded() ? MaterialFinder.Object : nullptr;

	PostInstances = MRCloth_MakeComponent(this, TEXT("PostInstances"), CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr, BasicMaterial);
	RopeInstances = MRCloth_MakeComponent(this, TEXT("RopeInstances"), CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr, BasicMaterial);
	PegInstances = MRCloth_MakeComponent(this, TEXT("PegInstances"), CubeFinder.Succeeded() ? CubeFinder.Object : nullptr, BasicMaterial);
	SetRootComponent(PostInstances);
	RopeInstances->SetupAttachment(PostInstances);
	PegInstances->SetupAttachment(PostInstances);
}

FVector AMemoryRoomClotheslineActor::UnitScaleOf(const UStaticMesh* Mesh)
{
	if (!Mesh)
	{
		return FVector(0.01f);
	}
	const FVector Size = Mesh->GetBounds().BoxExtent * 2.0;
	return FVector(1.0 / FMath::Max(Size.X, 0.01), 1.0 / FMath::Max(Size.Y, 0.01), 1.0 / FMath::Max(Size.Z, 0.01));
}

void AMemoryRoomClotheslineActor::ApplyOverride(UInstancedStaticMeshComponent* Component, const TSoftObjectPtr<UStaticMesh>& Override)
{
	if (Override.IsNull())
	{
		return;
	}
	if (UStaticMesh* Mesh = Override.LoadSynchronous())
	{
		Component->SetStaticMesh(Mesh);
	}
}

void AMemoryRoomClotheslineActor::TintComponent(UInstancedStaticMeshComponent* Component, const FLinearColor& Color)
{
	if (!Component || !BasicMaterial)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Material = Component->CreateDynamicMaterialInstance(0, BasicMaterial))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void AMemoryRoomClotheslineActor::BeginPlay()
{
	Super::BeginPlay();

	ApplyOverride(PostInstances, PostMeshOverride);
	ApplyOverride(RopeInstances, RopeMeshOverride);
	ApplyOverride(PegInstances, PegMeshOverride);
	PostUnit = UnitScaleOf(PostInstances->GetStaticMesh());
	RopeUnit = UnitScaleOf(RopeInstances->GetStaticMesh());
	PegUnit = UnitScaleOf(PegInstances->GetStaticMesh());

	TintComponent(PostInstances, MRCloth_Wood());
	TintComponent(RopeInstances, MRCloth_Rope());
	TintComponent(PegInstances, MRCloth_Peg());
}

void AMemoryRoomClotheslineActor::AddTier(const FMemoryRoomClotheslineLayout& Layout, int32 Page, TArray<FTransform>& OutRope, TArray<FTransform>& OutPegs) const
{
	const int32 Segments = FMath::Clamp(RopeSegmentsPerSpan, 2, MRCloth_MaxSegments);
	TArray<FVector> Samples;
	Samples.Reserve(Segments + 1);
	for (int32 Span = 0; Span < Layout.GetSpanCount(); ++Span)
	{
		Layout.GetRopeSamples(Page, Span, Segments, Samples);
		for (int32 Index = 0; Index + 1 < Samples.Num(); ++Index)
		{
			const FVector Delta = Samples[Index + 1] - Samples[Index];
			const float Length = Delta.Size();
			if (Length < KINDA_SMALL_NUMBER)
			{
				continue;
			}
			// A cylinder's axis is local Z; lay it along the segment.
			const FQuat Rotation = FRotationMatrix::MakeFromZ(Delta / Length).ToQuat();
			const FVector Scale(RopeDiameterCm * RopeUnit.X, RopeDiameterCm * RopeUnit.Y, Length * 1.02f * RopeUnit.Z);
			OutRope.Emplace(Rotation, (Samples[Index] + Samples[Index + 1]) * 0.5f, Scale);
		}
	}

	int32 First = 0;
	int32 Last = -1;
	Layout.GetPhotoRangeOfPage(Page, First, Last);
	// A peg stays on the rope when its print is taken, so every print of the page gets its two.
	static const float MRCloth_PegFractions[2] = { 0.18f, 0.82f };
	for (int32 PhotoIndex = First; PhotoIndex <= Last; ++PhotoIndex)
	{
		const FMemoryRoomClotheslinePrint& Print = Layout.GetPrint(PhotoIndex);
		if (Print.Page != Page)
		{
			continue;
		}
		const FQuat PrintRotation = Print.Rotation.Quaternion();
		const FVector PrintUp = PrintRotation.GetUpVector();
		// The peg clamps PegClampCm of the top border; the rest stands above the rope contact.
		const float CenterAboveEdge = PegSizeCm.Z * 0.5f - PegClampCm;
		for (const float Fraction : MRCloth_PegFractions)
		{
			const FVector Point = Layout.GetPegPointAtFraction(PhotoIndex, Fraction);
			const FVector Scale(PegSizeCm.X * PegUnit.X, PegSizeCm.Y * PegUnit.Y, PegSizeCm.Z * PegUnit.Z);
			OutPegs.Emplace(PrintRotation, Point + PrintUp * CenterAboveEdge, Scale);
		}
	}
}

void AMemoryRoomClotheslineActor::Redraw(const FMemoryRoomClotheslineLayout& Upper, const FMemoryRoomClotheslineLayout* Lower, int32 UpperPage, int32 LowerPage, bool bDrawPosts)
{
	TArray<FTransform> Posts;
	TArray<FTransform> Rope;
	TArray<FTransform> Pegs;

	if (bDrawPosts)
	{
		const float RopeHeight = Upper.Settings.RopeHeightAtPostsCm;
		for (const FVector& Post : Upper.GetPosts())
		{
			// The rope height is measured from the ground; the post is sunk PostSinkCm into it.
			const float GroundZ = Post.Z - RopeHeight;
			const FVector Centre(Post.X, Post.Y, GroundZ - PostSinkCm + PostHeightCm * 0.5f);
			Posts.Emplace(FQuat::Identity, Centre, FVector(PostWidthCm * PostUnit.X, PostWidthCm * PostUnit.Y, PostHeightCm * PostUnit.Z));
		}
	}
	AddTier(Upper, UpperPage, Rope, Pegs);
	if (Lower)
	{
		AddTier(*Lower, LowerPage, Rope, Pegs);
	}

	PostInstances->ClearInstances();
	RopeInstances->ClearInstances();
	PegInstances->ClearInstances();
	if (Posts.Num() > 0)
	{
		PostInstances->AddInstances(Posts, false, true);
	}
	if (Rope.Num() > 0)
	{
		RopeInstances->AddInstances(Rope, false, true);
	}
	if (Pegs.Num() > 0)
	{
		PegInstances->AddInstances(Pegs, false, true);
	}
}
