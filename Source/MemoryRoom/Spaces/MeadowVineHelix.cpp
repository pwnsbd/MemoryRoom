// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MeadowVineHelix.h"

#include "App/AMemoryRoomManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogMeadowVine);

namespace
{
	// Path-unit step used when walking the curve; about 5 cm on the default spiral.
	constexpr float MeadowVineWalkStepUnits = 0.01f;
	constexpr float MeadowVinePollSeconds = 0.5f;
	constexpr float MeadowVineRiseExtraCm = 14.0f;
	constexpr float MeadowVineMaxLeafOffsetCm = 8.0f;
	// Hard cap so a bad setting cannot ask for millions of instances.
	constexpr int32 MeadowVineMaxInstances = 20000;

	void MeadowVineSetupComponent(UInstancedStaticMeshComponent* Component)
	{
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->bCastDynamicShadow = false;
		Component->PrimaryComponentTick.bCanEverTick = false;
	}
}

AMeadowVineHelix::AMeadowVineHelix()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Stem = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Stem"));
	Stem->SetupAttachment(Root);
	MeadowVineSetupComponent(Stem);

	Leaves = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Leaves"));
	Leaves->SetupAttachment(Root);
	MeadowVineSetupComponent(Leaves);
}

void AMeadowVineHelix::BuildSamplePoints(const FMemoryRoomSpiralSettings& InSettings, float InStartOffset, float InEndOffset, float InSegmentLengthCm, TArray<FVector>& OutLocalPoints)
{
	OutLocalPoints.Reset();
	if (!(InEndOffset > InStartOffset) || !(InSegmentLengthCm > KINDA_SMALL_NUMBER))
	{
		return;
	}

	FVector Last = FMemoryRoomSpiralLayout::EvaluateLocalPosition(InSettings, InStartOffset);
	OutLocalPoints.Add(Last);

	float U = InStartOffset;
	while (U < InEndOffset && OutLocalPoints.Num() < MeadowVineMaxInstances)
	{
		const float NextU = FMath::Min(U + MeadowVineWalkStepUnits, InEndOffset);
		const FVector Next = FMemoryRoomSpiralLayout::EvaluateLocalPosition(InSettings, NextU);
		if (FVector::Dist(Next, Last) >= InSegmentLengthCm)
		{
			// Crossed one segment length inside this step: bisect for the exact crossing.
			float Lo = U;
			float Hi = NextU;
			for (int32 Iteration = 0; Iteration < 24; ++Iteration)
			{
				const float Mid = 0.5f * (Lo + Hi);
				if (FVector::Dist(FMemoryRoomSpiralLayout::EvaluateLocalPosition(InSettings, Mid), Last) >= InSegmentLengthCm)
				{
					Hi = Mid;
				}
				else
				{
					Lo = Mid;
				}
			}
			Last = FMemoryRoomSpiralLayout::EvaluateLocalPosition(InSettings, Hi);
			OutLocalPoints.Add(Last);
			U = Hi;
		}
		else
		{
			U = NextU;
		}
	}

	// Close the vine on the exact end of the range.
	const FVector End = FMemoryRoomSpiralLayout::EvaluateLocalPosition(InSettings, InEndOffset);
	if (FVector::Dist(End, Last) > 1.0f)
	{
		OutLocalPoints.Add(End);
	}
}

void AMeadowVineHelix::BeginPlay()
{
	Super::BeginPlay();

	if (AMemoryRoomManager* Found = FindManager())
	{
		Found->OnPhotoCountChanged.AddUniqueDynamic(this, &AMeadowVineHelix::HandlePhotoCountChanged);
		Found->OnPhotoLibraryReloadCompleted.AddUniqueDynamic(this, &AMeadowVineHelix::HandleLibraryReloadCompleted);
	}

	RebuildVine();
	GetWorldTimerManager().SetTimer(PollTimer, this, &AMeadowVineHelix::PollForChanges, MeadowVinePollSeconds, true);
}

void AMeadowVineHelix::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PollTimer);
	if (AMemoryRoomManager* Found = Manager.Get())
	{
		Found->OnPhotoCountChanged.RemoveDynamic(this, &AMeadowVineHelix::HandlePhotoCountChanged);
		Found->OnPhotoLibraryReloadCompleted.RemoveDynamic(this, &AMeadowVineHelix::HandleLibraryReloadCompleted);
	}
	Super::EndPlay(EndPlayReason);
}

AMemoryRoomManager* AMeadowVineHelix::FindManager()
{
	if (!Manager.IsValid())
	{
		Manager = Cast<AMemoryRoomManager>(UGameplayStatics::GetActorOfClass(this, AMemoryRoomManager::StaticClass()));
	}
	return Manager.Get();
}

void AMeadowVineHelix::HandlePhotoCountChanged(int32 PhotoCount)
{
	RebuildVine();
}

void AMeadowVineHelix::HandleLibraryReloadCompleted(int32 PhotoCount, bool bSuccess)
{
	RebuildVine();
}

void AMeadowVineHelix::PollForChanges()
{
	const AMemoryRoomManager* Found = FindManager();
	if (!Found)
	{
		return;
	}

	const FMemoryRoomSpiralSettings Settings = Found->GetSpiralSettingsCopy();
	float LastPhotoOffset = 0.0f;
	const bool bHasPhotos = Found->GetGalleryLastPathOffset(LastPhotoOffset);
	const bool bChanged = !bHasBuilt
		|| FMemory::Memcmp(&Settings, &LastSettings, sizeof(FMemoryRoomSpiralSettings)) != 0
		|| !Found->GetSpiralWorldOrigin().Equals(LastOrigin, 0.1f)
		|| bHasPhotos != bLastHadPhotos
		|| !FMath::IsNearlyEqual(LastPhotoOffset, LastEndOffset, 0.001f);
	if (bChanged)
	{
		RebuildVine();
	}
}

void AMeadowVineHelix::RebuildVine()
{
	Stem->ClearInstances();
	Leaves->ClearInstances();

	const AMemoryRoomManager* Found = FindManager();
	if (!Found)
	{
		if (!bWarnedNoManager)
		{
			bWarnedNoManager = true;
			UE_LOG(LogMeadowVine, Warning, TEXT("%s: no AMemoryRoomManager in the level, drawing no vine."), *GetName());
		}
		return;
	}
	if (!StemMesh || !LeafMesh)
	{
		if (!bWarnedNoMesh)
		{
			bWarnedNoMesh = true;
			UE_LOG(LogMeadowVine, Warning, TEXT("%s: StemMesh or LeafMesh is not set, drawing no vine."), *GetName());
		}
		return;
	}

	Stem->SetStaticMesh(StemMesh);
	Leaves->SetStaticMesh(LeafMesh);
	if (StemMaterial) { Stem->SetMaterial(0, StemMaterial); }
	if (LeafMaterial) { Leaves->SetMaterial(0, LeafMaterial); }
	// Hold the leaves on their middle detail level: the last one is a flat card that reads
	// as a solid shape across the ring, and the first costs more than the ring needs.
	Leaves->SetForcedLodModel(FMath::Min(2, LeafMesh->GetNumLODs()));

	// Inputs, remembered so the timer can tell when something moved.
	const FMemoryRoomSpiralSettings Settings = Found->GetSpiralSettingsCopy();
	const FVector Origin = Found->GetSpiralWorldOrigin();
	float LastPhotoOffset = 0.0f;
	const bool bHasPhotos = Found->GetGalleryLastPathOffset(LastPhotoOffset);
	LastSettings = Settings;
	LastOrigin = Origin;
	LastEndOffset = LastPhotoOffset;
	bLastHadPhotos = bHasPhotos;
	bHasBuilt = true;

	const float StartOffset = -StartMarginUnits;
	float EndOffset = (bHasPhotos ? LastPhotoOffset : 0.0f) + EndMarginUnits;
	EndOffset = FMath::Min(EndOffset, StartOffset + MaxPathUnits);

	TArray<FVector> Points;
	BuildSamplePoints(Settings, StartOffset, EndOffset, SegmentLengthCm, Points);
	if (Points.Num() < 2)
	{
		return;
	}

	const float RiseCm = VineRiseCm >= 0.0f ? VineRiseCm : 0.5f * Found->GetBasePhotoHeightCm() + MeadowVineRiseExtraCm;
	const FVector WorldOffset = Origin + FVector(0.0f, 0.0f, RiseCm);
	for (FVector& Point : Points)
	{
		Point += WorldOffset;
	}

	// Stem: one stretched cylinder per pair of points, Z pointing at the next point.
	TArray<FTransform> StemTransforms;
	StemTransforms.Reserve(Points.Num() - 1);
	const float Thickness = FMath::Max(StemThicknessCm, 0.1f) / 100.0f;
	for (int32 i = 0; i + 1 < Points.Num(); ++i)
	{
		const FVector Delta = Points[i + 1] - Points[i];
		const float Length = Delta.Size();
		if (Length < 1.0f)
		{
			continue;
		}
		const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Delta / Length);
		StemTransforms.Add(FTransform(Rotation, 0.5f * (Points[i] + Points[i + 1]), FVector(Thickness, Thickness, Length / 100.0f)));
	}
	Stem->AddInstances(StemTransforms, false, true);

	// Leaves: one every LeafSpacingCm along the polyline, varied by a hash of the leaf index.
	TArray<FTransform> LeafTransforms;
	const float Spacing = FMath::Max(LeafSpacingCm, 5.0f);
	float Walked = 0.0f;
	float NextLeafAt = 0.0f;
	int32 LeafIndex = 0;
	for (int32 i = 0; i + 1 < Points.Num() && LeafTransforms.Num() < MeadowVineMaxInstances; ++i)
	{
		const float SegLength = FVector::Dist(Points[i], Points[i + 1]);
		while (NextLeafAt <= Walked + SegLength && LeafTransforms.Num() < MeadowVineMaxInstances)
		{
			const float Alpha = SegLength > KINDA_SMALL_NUMBER ? (NextLeafAt - Walked) / SegLength : 0.0f;
			FRandomStream Random(static_cast<int32>(HashCombineFast(GetTypeHash(LeafSeed), GetTypeHash(LeafIndex))));
			const float Lean = Random.FRandRange(-60.0f, 60.0f);
			const bool bFlip = Random.FRand() < 0.5f;
			const float Scale = Random.FRandRange(0.8f, 1.25f);
			const FVector Jitter = Random.VRand() * Random.FRandRange(0.0f, MeadowVineMaxLeafOffsetCm);

			// Ivy sprays are flat sheets with the long side on X. Lay X along the vine and let
			// the sheet stand up from it, leaning to either side, so nothing hangs over the photos.
			const FVector Tangent = SegLength > KINDA_SMALL_NUMBER ? (Points[i + 1] - Points[i]) / SegLength : FVector::ForwardVector;
			const FVector SprayUp = FQuat(Tangent, FMath::DegreesToRadians(Lean)).RotateVector(FVector::UpVector);
			const FQuat Rotation = FRotationMatrix::MakeFromXZ(bFlip ? -Tangent : Tangent, SprayUp).ToQuat();

			const FVector Position = FMath::Lerp(Points[i], Points[i + 1], Alpha) + Jitter;
			const float UniformScale = FMath::Max(LeafSizeCm, 0.1f) / 100.0f * Scale;
			LeafTransforms.Add(FTransform(Rotation, Position, FVector(UniformScale)));

			++LeafIndex;
			NextLeafAt += Spacing;
		}
		Walked += SegLength;
	}
	Leaves->AddInstances(LeafTransforms, false, true);
}
