#include "Interaction/MemoryRoomPointerVisual.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace
{
	// Engine assets, loaded at runtime. The cursor material ships with the MetaXRInteraction plugin
	// content (the same one the SDK's own IsdkRayVisualComponent puts on its cursor plane).
	const TCHAR* MRPtrVis_CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* MRPtrVis_PlanePath = TEXT("/Engine/BasicShapes/Plane.Plane");
	const TCHAR* MRPtrVis_RayMaterialPath = TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent");
	const TCHAR* MRPtrVis_CursorMaterialPath = TEXT("/OculusInteraction/Materials/CursorMaterial.CursorMaterial");

	// Ray: fades out over this length (cm), drawn as this many cylinders.
	constexpr float MRPtrVis_RayLengthCm = 25.0f;
	constexpr int32 MRPtrVis_RaySegmentCount = 6;
	// Radius at the hand and at the faded tip (cm).
	constexpr float MRPtrVis_RayStartRadiusCm = 0.18f;
	constexpr float MRPtrVis_RayEndRadiusCm = 0.07f;
	// Opacity of the first segment, idle and while trigger/pinch is held.
	constexpr float MRPtrVis_RayIdleOpacity = 0.45f;
	constexpr float MRPtrVis_RayHeldOpacity = 0.65f;

	// Cursor sizing copied from the SDK's IsdkRayVisualComponent: plane scale 0.02 (idle) to
	// 0.015 (fully pressed) at 50 cm from the HMD, growing linearly with distance.
	constexpr float MRPtrVis_CursorScaleIdle = 0.02f;
	constexpr float MRPtrVis_CursorScalePressed = 0.015f;
	constexpr float MRPtrVis_CursorReferenceDistanceCm = 50.0f;
	// Lift off the surface (cm) so it never z-fights the photo or menu it rests on.
	constexpr float MRPtrVis_CursorLiftCm = 0.2f;
	constexpr int32 MRPtrVis_CursorSortPriority = 10;
	constexpr int32 MRPtrVis_RaySortPriority = 9;

	const FName MRPtrVis_TintParam(TEXT("TintColorAndOpacity"));
	const FName MRPtrVis_SelectStrengthParam(TEXT("SelectStrength"));
	const FName MRPtrVis_ColorParam(TEXT("Color"));
	const FName MRPtrVis_AccentColorParam(TEXT("AccentColor"));
	const FName MRPtrVis_ShadowColorParam(TEXT("ShadowColor"));

	UMaterialInstanceDynamic* MRPtrVis_EnsureMid(UStaticMeshComponent* Component, const TCHAR* ParentPath)
	{
		if (UMaterialInstanceDynamic* Existing = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(0)))
		{
			return Existing;
		}
		UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, ParentPath);
		if (!Parent)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Parent, Component);
		Component->SetMaterial(0, Mid);
		return Mid;
	}

	void MRPtrVis_ConfigureVisualOnly(UStaticMeshComponent* Component)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCastShadow(false);
		Component->bCastDynamicShadow = false;
		Component->SetReceivesDecals(false);
	}
}

void FMemoryRoomPointerVisual::CreateRaySegments(AActor* Owner, const TCHAR* NamePrefix, TArray<TObjectPtr<UStaticMeshComponent>>& OutSegments)
{
	if (!Owner || OutSegments.Num() > 0)
	{
		return;
	}

	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, MRPtrVis_CylinderPath);
	for (int32 Index = 0; Index < MRPtrVis_RaySegmentCount; ++Index)
	{
		const FName Name(*FString::Printf(TEXT("%s%d"), NamePrefix, Index));
		UStaticMeshComponent* Segment = NewObject<UStaticMeshComponent>(Owner, Name);
		if (!Segment)
		{
			continue;
		}
		MRPtrVis_ConfigureVisualOnly(Segment);
		Segment->SetStaticMesh(Cylinder);
		Segment->SetTranslucentSortPriority(MRPtrVis_RaySortPriority);
		Segment->RegisterComponent();
		Segment->SetHiddenInGame(true);
		MRPtrVis_EnsureMid(Segment, MRPtrVis_RayMaterialPath);
		OutSegments.Add(Segment);
	}
}

void FMemoryRoomPointerVisual::SetupCursor(UStaticMeshComponent* Cursor)
{
	if (!Cursor)
	{
		return;
	}
	MRPtrVis_ConfigureVisualOnly(Cursor);
	if (UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, MRPtrVis_PlanePath))
	{
		Cursor->SetStaticMesh(Plane);
	}
	Cursor->SetTranslucentSortPriority(MRPtrVis_CursorSortPriority);
	if (UMaterialInstanceDynamic* Mid = MRPtrVis_EnsureMid(Cursor, MRPtrVis_CursorMaterialPath))
	{
		// The SDK's own cursor colours: white dot, blue accent ring, black shadow edge.
		Mid->SetVectorParameterValue(MRPtrVis_ColorParam, FLinearColor(1.0f, 1.0f, 1.0f, 1.0f)); // R, G, B, A
		Mid->SetVectorParameterValue(MRPtrVis_AccentColorParam, FLinearColor(0.031f, 0.376f, 0.965f, 1.0f)); // R, G, B, A
		Mid->SetVectorParameterValue(MRPtrVis_ShadowColorParam, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f)); // R, G, B, A
	}
}

void FMemoryRoomPointerVisual::UpdateRay(const TArray<TObjectPtr<UStaticMeshComponent>>& Segments, const FVector& Start, const FVector& End, bool bVisible, float SelectStrength)
{
	const FVector ToEnd = End - Start;
	const float Length = FMath::Min(ToEnd.Size(), MRPtrVis_RayLengthCm);
	const bool bShow = bVisible && Length > KINDA_SMALL_NUMBER && Segments.Num() > 0;
	if (!bShow)
	{
		for (UStaticMeshComponent* Segment : Segments)
		{
			if (Segment)
			{
				Segment->SetHiddenInGame(true);
			}
		}
		return;
	}

	const FVector Direction = ToEnd.GetSafeNormal();
	const FRotator Rotation = FRotationMatrix::MakeFromZ(Direction).Rotator();
	const float Strength = FMath::Clamp(SelectStrength, 0.0f, 1.0f);
	const float BaseOpacity = FMath::Lerp(MRPtrVis_RayIdleOpacity, MRPtrVis_RayHeldOpacity, Strength);
	// Each segment covers 1/N of the full fade length; a hit closer than that just cuts the ray short.
	const int32 Count = Segments.Num();
	const float SegmentLength = MRPtrVis_RayLengthCm / Count;

	for (int32 Index = 0; Index < Count; ++Index)
	{
		UStaticMeshComponent* Segment = Segments[Index];
		if (!Segment)
		{
			continue;
		}
		const float From = Index * SegmentLength;
		const float To = FMath::Min(From + SegmentLength, Length);
		if (To - From <= KINDA_SMALL_NUMBER)
		{
			Segment->SetHiddenInGame(true);
			continue;
		}

		// 0 at the hand, 1 at the faded tip; opacity falls off faster than linear so the tip vanishes.
		const float Along = (From + To) * 0.5f / MRPtrVis_RayLengthCm;
		const float Fade = FMath::Square(1.0f - Along);
		const float Radius = FMath::Lerp(MRPtrVis_RayStartRadiusCm, MRPtrVis_RayEndRadiusCm, Along);

		// The engine cylinder is 100 uu across and 100 uu tall, centred on its pivot, along +Z.
		Segment->SetWorldLocationAndRotation(Start + Direction * ((From + To) * 0.5f), Rotation);
		Segment->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, (To - From) / 100.0f));
		if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Segment->GetMaterial(0)))
		{
			Mid->SetVectorParameterValue(MRPtrVis_TintParam, FLinearColor(1.0f, 1.0f, 1.0f, BaseOpacity * Fade)); // R, G, B, A
		}
		Segment->SetHiddenInGame(false);
	}
}

void FMemoryRoomPointerVisual::UpdateCursor(UStaticMeshComponent* Cursor, const UWorld* World, const AActor* IgnoreActor, const FVector& Start, const FVector& End, const FVector& ViewLocation, bool bVisible, float SelectStrength)
{
	if (!Cursor)
	{
		return;
	}
	const FVector Direction = (End - Start).GetSafeNormal();
	if (!bVisible || Direction.IsNearlyZero())
	{
		Cursor->SetHiddenInGame(true);
		return;
	}

	// Surface normal at the hit, re-read with a short visual-only trace; facing back along the ray
	// when that misses (thin or one-sided geometry).
	FVector Normal = -Direction;
	if (World)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MemoryRoomPointerCursorNormal), false, IgnoreActor);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, End - Direction * 2.0f, End + Direction * 2.0f, ECC_Visibility, Params) && !Hit.ImpactNormal.IsNearlyZero())
		{
			Normal = Hit.ImpactNormal;
		}
	}
	if (FVector::DotProduct(Normal, Direction) > 0.0f)
	{
		Normal = -Normal;
	}

	const float Strength = FMath::Clamp(SelectStrength, 0.0f, 1.0f);
	const float DistanceScale = FVector::Dist(ViewLocation, End) / MRPtrVis_CursorReferenceDistanceCm;
	const float Scale = FMath::Max(FMath::Lerp(MRPtrVis_CursorScaleIdle, MRPtrVis_CursorScalePressed, Strength) * DistanceScale, 0.001f);

	// The engine plane faces +Z.
	Cursor->SetWorldLocationAndRotation(End + Normal * MRPtrVis_CursorLiftCm, FRotationMatrix::MakeFromZ(Normal).Rotator());
	Cursor->SetWorldScale3D(FVector(Scale));
	if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Cursor->GetMaterial(0)))
	{
		Mid->SetScalarParameterValue(MRPtrVis_SelectStrengthParam, Strength);
	}
	Cursor->SetHiddenInGame(false);
}
