// Fill out your copyright notice in the Description page of Project Settings.

#include "Menu/MemoryRoomMenuTableActor.h"

#include "App/AMemoryRoomManager.h"
#include "Menu/MemoryRoomMenuActor.h"
#include "Interaction/MemoryRoomSelectionComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Shared/MemoryRoomOvernightTypes.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "UObject/UObjectIterator.h"

namespace
{
	// Feel numbers: artist.md / interaction.md table talk (hover 1.0 cm over 0.12 s after a 150 ms
	// dwell), the brief (press dip 0.6 cm over 120 ms; appear 6 cm rise over 250 ms).
	constexpr float MRMenuTable_HoverDwellSeconds = 0.15f;
	constexpr float MRMenuTable_HoverLiftCm = 1.0f;
	constexpr float MRMenuTable_HoverRiseSeconds = 0.12f;
	constexpr float MRMenuTable_HoverBrightness = 1.25f;
	constexpr float MRMenuTable_PressDipCm = 0.6f;
	constexpr float MRMenuTable_PressSeconds = 0.12f;
	constexpr float MRMenuTable_AppearSeconds = 0.25f;
	constexpr float MRMenuTable_AppearRiseCm = 6.0f;
	constexpr float MRMenuTable_AppearMinScale = 0.85f;
	constexpr float MRMenuTable_SpacePressGuardSeconds = 0.5f;
	constexpr float MRMenuTable_ToggleGuardSeconds = 0.25f;
	constexpr float MRMenuTable_CurrentCardRaiseCm = 2.0f;
	constexpr float MRMenuTable_LabelWorldSize = 2.0f;   // about 1.4 cm cap height
	constexpr float MRMenuTable_CaptionWorldSize = 1.6f;

	FLinearColor MRMenuTable_Hex(const TCHAR* Hex)
	{
		return FLinearColor(FColor::FromHex(Hex));
	}

	double MRMenuTable_Now()
	{
		return FPlatformTime::Seconds();
	}

	void MRMenuTable_OnEnabledChanged(IConsoleVariable* Var);
}

static TAutoConsoleVariable<int32> CVarMRMenuTable_Enabled(
	TEXT("mr.Menu.Table"),
	0,
	TEXT("1 = the menu toggle shows the diegetic menu table instead of the floating panel. 0 = panel (default)."),
	FConsoleVariableDelegate::CreateStatic(&MRMenuTable_OnEnabledChanged),
	ECVF_Default);

namespace
{
	void MRMenuTable_OnEnabledChanged(IConsoleVariable* Var)
	{
		if (!Var || Var->GetInt() != 0)
		{
			return;
		}
		for (TObjectIterator<UMemoryRoomMenuTableSubsystem> It; It; ++It)
		{
			if (IsValid(*It) && It->GetWorld())
			{
				It->RemoveTable();
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Pure maths

FTransform FMemoryRoomMenuTableMath::ComputeSummonTransform(const FVector& HeadLocation, float HeadYawDeg, float FloorZ, float DistanceCm, float SideAngleDeg)
{
	const float Yaw = HeadYawDeg + SideAngleDeg;
	const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Location(HeadLocation.X + Dir.X * DistanceCm, HeadLocation.Y + Dir.Y * DistanceCm, FloorZ);
	// Facing away from the player: +X points from the head to the table.
	return FTransform(FRotator(0.f, Yaw, 0.f), Location, FVector::OneVector);
}

bool FMemoryRoomMenuTableMath::NeedsResummon(const FVector& TableLocation, const FVector& HeadLocation, float HeadYawDeg, float MaxDistanceCm)
{
	const FVector2D ToTable(TableLocation.X - HeadLocation.X, TableLocation.Y - HeadLocation.Y);
	if (ToTable.Size() > MaxDistanceCm)
	{
		return true;
	}
	const FVector Forward = FRotator(0.f, HeadYawDeg, 0.f).Vector();
	return FVector2D::DotProduct(ToTable, FVector2D(Forward.X, Forward.Y)) < 0.f;
}

float FMemoryRoomMenuTableMath::PressDipCm(float AgeSeconds, float DipCm, float DurationSeconds)
{
	if (AgeSeconds <= 0.f || DurationSeconds <= 0.f || AgeSeconds >= DurationSeconds)
	{
		return 0.f;
	}
	return -DipCm * FMath::Sin(PI * AgeSeconds / DurationSeconds);
}

void FMemoryRoomMenuTableMath::AppearPose(float Blend, float RiseCm, float MinScale, float& OutOffsetCm, float& OutScale)
{
	const float T = FMath::Clamp(Blend, 0.f, 1.f);
	const float Ease = 1.f - FMath::Pow(1.f - T, 3.f);
	OutOffsetCm = -RiseCm * (1.f - Ease);
	OutScale = FMath::Lerp(MinScale, 1.f, Ease);
}

// ---------------------------------------------------------------------------------------------
// Actor

AMemoryRoomMenuTableActor::AMemoryRoomMenuTableActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	FloorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FloorRoot"));
	RootComponent = FloorRoot;
	AnimRoot = CreateDefaultSubobject<USceneComponent>(TEXT("AnimRoot"));
	AnimRoot->SetupAttachment(FloorRoot);
}

void AMemoryRoomMenuTableActor::BeginPlay()
{
	Super::BeginPlay();
	BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	SetActorHiddenInGame(true);
}

UStaticMeshComponent* AMemoryRoomMenuTableActor::AddPart(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& CenterCm, const FVector& SizeCm, const FLinearColor& Color, const FRotator& Rotation, FMemoryRoomMenuTableItem* Item)
{
	if (!Mesh || !Parent)
	{
		return nullptr;
	}
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent);
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(false);
	Part->SetRelativeLocation(CenterCm);
	Part->SetRelativeRotation(Rotation);
	// Engine basic shapes are 100 cm across.
	Part->SetRelativeScale3D(SizeCm / 100.f);
	Part->RegisterComponent();
	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Part->SetMaterial(0, Mid);
		if (Item)
		{
			Item->Mids.Add(Mid);
			Item->BaseColors.Add(Color);
		}
	}
	Parts.Add(Part);
	return Part;
}

UTextRenderComponent* AMemoryRoomMenuTableActor::AddLabel(USceneComponent* Parent, const FString& Text, const FVector& LocationCm, const FRotator& Rotation, float WorldSize, const FLinearColor& Color)
{
	UTextRenderComponent* Label = NewObject<UTextRenderComponent>(this);
	Label->SetupAttachment(Parent);
	Label->SetText(FText::FromString(Text));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(WorldSize);
	Label->SetTextRenderColor(Color.ToFColor(true));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCastShadow(false);
	Label->SetRelativeLocation(LocationCm);
	Label->SetRelativeRotation(Rotation);
	Label->RegisterComponent();
	Parts.Add(Label);
	return Label;
}

FMemoryRoomMenuTableItem& AMemoryRoomMenuTableActor::AddItem(EMemoryRoomMenuTableAction Action, int32 Row, const FVector& PivotCm, const FVector& HitCenterCm, const FVector& HitSizeCm)
{
	FMemoryRoomMenuTableItem& Item = Items.AddDefaulted_GetRef();
	Item.Action = Action;
	Item.Row = Row;
	Item.Pivot = NewObject<USceneComponent>(this);
	Item.Pivot->SetupAttachment(AnimRoot);
	Item.Pivot->SetRelativeLocation(PivotCm);
	Item.Pivot->RegisterComponent();
	Item.RestZ = PivotCm.Z;

	// The hit box hangs off the animated root, not the pivot, so the hover lift never moves the target.
	UBoxComponent* Box = NewObject<UBoxComponent>(this);
	Box->SetupAttachment(AnimRoot);
	Box->SetRelativeLocation(PivotCm + HitCenterCm);
	Box->SetBoxExtent(HitSizeCm * 0.5f);
	Box->SetHiddenInGame(true);
	Box->SetCanEverAffectNavigation(false);
	Box->SetCollisionObjectType(ECC_WorldDynamic);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->RegisterComponent();
	Item.HitBox = Box;
	Parts.Add(Box);
	return Item;
}

void AMemoryRoomMenuTableActor::BuildTable(float TopHeightCm)
{
	if (FMath::IsNearlyEqual(BuiltTopHeightCm, TopHeightCm))
	{
		return;
	}
	// Rebuild for a new height (standing vs seated).
	for (UPrimitiveComponent* Part : Parts)
	{
		if (Part) Part->DestroyComponent();
	}
	for (FMemoryRoomMenuTableItem& Item : Items)
	{
		if (Item.Pivot) Item.Pivot->DestroyComponent();
	}
	Parts.Reset();
	Items.Reset();
	HoveredBox.Reset();
	BuiltTopHeightCm = TopHeightCm;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));

	const FLinearColor Wood = MRMenuTable_Hex(TEXT("6E5A44"));
	const FLinearColor CrateWood = MRMenuTable_Hex(TEXT("8B7356"));
	const FLinearColor Paper = MRMenuTable_Hex(TEXT("F3EEE4"));
	const FLinearColor Twine = MRMenuTable_Hex(TEXT("B9A27C"));
	const FLinearColor Ink = MRMenuTable_Hex(TEXT("2B2420"));
	const FLinearColor Brass = MRMenuTable_Hex(TEXT("B08D57"));
	const FLinearColor Glow = MRMenuTable_Hex(TEXT("FFB46B"));
	const FLinearColor Iron = MRMenuTable_Hex(TEXT("3A3632"));
	const FLinearColor Walnut = MRMenuTable_Hex(TEXT("5A3E2B"));
	const float H = TopHeightCm;
	const FRotator Flat = FRotator::ZeroRotator;
	// Labels lie on the table top, tilted 30 degrees up toward the player (FRotator(Pitch, Yaw, Roll)).
	const FRotator LabelOnTable(60.f, 180.f, 0.f);
	const FRotator LabelUpright(0.f, 180.f, 0.f);

	// Table: 90 x 55 cm top, 4 cm thick, four legs. No collision anywhere on it.
	UStaticMesh* TableMesh = TableMeshOverride.IsNull() ? nullptr : TableMeshOverride.LoadSynchronous();
	if (TableMesh)
	{
		UStaticMeshComponent* Table = AddPart(AnimRoot, TableMesh, FVector::ZeroVector, FVector(100.f), Wood, Flat, nullptr);
		if (Table) Table->SetMaterial(0, TableMesh->GetMaterial(0));
	}
	else
	{
		AddPart(AnimRoot, Cube, FVector(0.f, 0.f, H - 2.f), FVector(55.f, 90.f, 4.f), Wood, Flat, nullptr);
		for (const FVector2D Corner : { FVector2D(-22.f, -39.f), FVector2D(-22.f, 39.f), FVector2D(22.f, -39.f), FVector2D(22.f, 39.f) })
		{
			AddPart(AnimRoot, Cylinder, FVector(Corner.X, Corner.Y, (H - 4.f) * 0.5f), FVector(5.f, 5.f, H - 4.f), Wood, Flat, nullptr);
		}
	}

	// 0-2: postcards upright in a slot at the right back, one per space; the caption is on the card.
	AddPart(AnimRoot, Cube, FVector(16.f, 26.f, H + 1.5f), FVector(4.f, 38.f, 3.f), Walnut, Flat, nullptr);
	struct FMRMenuTableCard { EMemoryRoomMenuTableAction Action; float Y; const TCHAR* Hex; const TCHAR* Caption; };
	const FMRMenuTableCard Cards[] = {
		{ EMemoryRoomMenuTableAction::SpaceMeadow, 14.f, TEXT("7FA35A"), TEXT("Meadow") },
		{ EMemoryRoomMenuTableAction::SpaceHallway, 26.f, TEXT("9C8B78"), TEXT("Hallway") },
		{ EMemoryRoomMenuTableAction::SpaceAlbumRoom, 38.f, TEXT("8C3B2E"), TEXT("Album room") },
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Cards); ++i)
	{
		FMemoryRoomMenuTableItem& Card = AddItem(Cards[i].Action, i, FVector(16.f, Cards[i].Y, H + 2.f), FVector(0.f, 0.f, 6.f), FVector(4.f, 11.5f, 14.f));
		const FRotator LeanBack(-10.f, 0.f, 0.f);
		AddPart(Card.Pivot, Cube, FVector(0.f, 0.f, 6.f), FVector(0.4f, 11.f, 13.f), MRMenuTable_Hex(Cards[i].Hex), LeanBack, &Card);
		AddPart(Card.Pivot, Cube, FVector(-0.3f, 0.f, 1.6f), FVector(0.2f, 11.f, 3.0f), Paper, LeanBack, &Card);
		AddLabel(Card.Pivot, Cards[i].Caption, FVector(-0.6f, 0.f, 1.6f), FRotator(-10.f, 180.f, 0.f), MRMenuTable_CaptionWorldSize, Ink);
	}

	// 3: lantern at the back left corner = time of day (base 12 cm, 26 cm tall, warm glass).
	{
		FMemoryRoomMenuTableItem& Lantern = AddItem(EMemoryRoomMenuTableAction::TimeOfDay, 3, FVector(16.f, -36.f, H), FVector(0.f, 0.f, 13.f), FVector(14.f, 14.f, 27.f));
		AddPart(Lantern.Pivot, Cylinder, FVector(0.f, 0.f, 1.5f), FVector(12.f, 12.f, 3.f), Iron, Flat, &Lantern);
		AddPart(Lantern.Pivot, Cylinder, FVector(0.f, 0.f, 11.f), FVector(9.f, 9.f, 16.f), Glow, Flat, &Lantern);
		AddPart(Lantern.Pivot, Cone, FVector(0.f, 0.f, 22.f), FVector(11.f, 11.f, 6.f), Iron, Flat, &Lantern);
		AddPart(Lantern.Pivot, Cylinder, FVector(0.f, 0.f, 25.5f), FVector(4.f, 4.f, 1.f), Iron, Flat, &Lantern);
		AddLabel(Lantern.Pivot, TEXT("Time of day"), FVector(0.f, 0.f, 29.f), LabelUpright, MRMenuTable_LabelWorldSize, Ink);
	}

	// 4: open crate of twine-tied print bundles at the front left = choose folder.
	{
		FMemoryRoomMenuTableItem& Crate = AddItem(EMemoryRoomMenuTableAction::ChooseFolder, 4, FVector(-12.f, -26.f, H), FVector(0.f, 0.f, 5.f), FVector(20.f, 26.f, 11.f));
		UStaticMesh* CrateMesh = CrateMeshOverride.IsNull() ? nullptr : CrateMeshOverride.LoadSynchronous();
		if (CrateMesh)
		{
			UStaticMeshComponent* Mesh = AddPart(Crate.Pivot, CrateMesh, FVector::ZeroVector, FVector(100.f), CrateWood, Flat, &Crate);
			if (Mesh) Mesh->SetMaterial(0, CrateMesh->GetMaterial(0));
		}
		else
		{
			AddPart(Crate.Pivot, Cube, FVector(0.f, 0.f, 0.5f), FVector(18.f, 24.f, 1.f), CrateWood, Flat, &Crate);
			AddPart(Crate.Pivot, Cube, FVector(-8.5f, 0.f, 4.5f), FVector(1.f, 24.f, 8.f), CrateWood, Flat, &Crate);
			AddPart(Crate.Pivot, Cube, FVector(8.5f, 0.f, 4.5f), FVector(1.f, 24.f, 8.f), CrateWood, Flat, &Crate);
			AddPart(Crate.Pivot, Cube, FVector(0.f, -11.5f, 4.5f), FVector(18.f, 1.f, 8.f), CrateWood, Flat, &Crate);
			AddPart(Crate.Pivot, Cube, FVector(0.f, 11.5f, 4.5f), FVector(18.f, 1.f, 8.f), CrateWood, Flat, &Crate);
		}
		for (int32 b = 0; b < 3; ++b)
		{
			const float Y = -7.f + 7.f * b;
			AddPart(Crate.Pivot, Cube, FVector(0.f, Y, 3.f), FVector(6.f, 4.f, 2.5f), Paper, FRotator(0.f, 90.f, 0.f), &Crate);
			AddPart(Crate.Pivot, Cube, FVector(0.f, Y, 3.f), FVector(0.4f, 4.2f, 2.7f), Twine, FRotator(0.f, 90.f, 0.f), &Crate);
		}
		AddLabel(AnimRoot, TEXT("Choose folder"), FVector(-25.f, -26.f, H + 0.2f), LabelOnTable, MRMenuTable_LabelWorldSize, Ink);
	}

	// 5: small brass bell = reload photos.
	{
		FMemoryRoomMenuTableItem& Bell = AddItem(EMemoryRoomMenuTableAction::ReloadPhotos, 5, FVector(6.f, 0.f, H), FVector(0.f, 0.f, 5.f), FVector(11.f, 11.f, 11.f));
		AddPart(Bell.Pivot, Cylinder, FVector(0.f, 0.f, 0.5f), FVector(10.f, 10.f, 1.f), Walnut, Flat, &Bell);
		AddPart(Bell.Pivot, Cone, FVector(0.f, 0.f, 5.f), FVector(9.f, 9.f, 8.f), Brass, Flat, &Bell);
		AddPart(Bell.Pivot, Sphere, FVector(0.f, 0.f, 9.5f), FVector(2.f, 2.f, 2.f), Brass, Flat, &Bell);
		AddLabel(AnimRoot, TEXT("Reload photos"), FVector(-1.f, 0.f, H + 0.2f), LabelOnTable, MRMenuTable_LabelWorldSize, Ink);
	}

	// 6: brass compass = reset view.
	{
		FMemoryRoomMenuTableItem& Compass = AddItem(EMemoryRoomMenuTableAction::ResetView, 6, FVector(-14.f, -6.f, H), FVector(0.f, 0.f, 2.f), FVector(11.f, 11.f, 5.f));
		AddPart(Compass.Pivot, Cylinder, FVector(0.f, 0.f, 1.25f), FVector(10.f, 10.f, 2.5f), Brass, Flat, &Compass);
		AddPart(Compass.Pivot, Cylinder, FVector(0.f, 0.f, 2.6f), FVector(8.5f, 8.5f, 0.3f), Paper, Flat, &Compass);
		AddPart(Compass.Pivot, Cube, FVector(1.5f, 0.f, 2.9f), FVector(3.5f, 0.8f, 0.3f), MRMenuTable_Hex(TEXT("A23A2A")), Flat, &Compass);
		AddPart(Compass.Pivot, Cube, FVector(-1.5f, 0.f, 2.9f), FVector(3.5f, 0.8f, 0.3f), Iron, Flat, &Compass);
		AddLabel(AnimRoot, TEXT("Reset view"), FVector(-23.f, -6.f, H + 0.2f), LabelOnTable, MRMenuTable_LabelWorldSize, Ink);
	}

	// 7: wooden arrow pointing right (toward the newest) = jump to newest.
	{
		FMemoryRoomMenuTableItem& Arrow = AddItem(EMemoryRoomMenuTableAction::JumpToNewest, 7, FVector(-14.f, 14.f, H), FVector(0.f, 0.f, 1.5f), FVector(8.f, 14.f, 5.f));
		AddPart(Arrow.Pivot, Cube, FVector(0.f, -2.f, 1.f), FVector(2.f, 8.f, 2.f), Walnut, Flat, &Arrow);
		// The cone's tip is +Z; roll it so the tip points along +Y (the player's right).
		AddPart(Arrow.Pivot, Cone, FVector(0.f, 4.f, 1.5f), FVector(5.f, 5.f, 5.f), Walnut, FRotator(0.f, 0.f, -90.f), &Arrow);
		AddLabel(AnimRoot, TEXT("Jump to newest"), FVector(-23.f, 14.f, H + 0.2f), LabelOnTable, MRMenuTable_LabelWorldSize, Ink);
	}
}

void AMemoryRoomMenuTableActor::SetHitBoxesEnabled(bool bEnabled)
{
	for (FMemoryRoomMenuTableItem& Item : Items)
	{
		if (Item.HitBox)
		{
			Item.HitBox->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		}
	}
}

bool AMemoryRoomMenuTableActor::IsSeatedSpace() const
{
	const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	return Spaces && Spaces->GetCurrentSpace() == EMemoryRoomSpace::AlbumRoom;
}

bool AMemoryRoomMenuTableActor::GetHead(FVector& OutHead, float& OutYawDeg, float& OutFloorZ, bool bSeated) const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return false;
	}
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(OutHead, ViewRotation);
	OutYawDeg = ViewRotation.Yaw;
	// The VR pawn's origin is the tracking floor (the manager snaps it to the ground), so the
	// pawn's height is the floor whether or not a headset is lifting the camera above it.
	// Only without a pawn do we fall back to an assumed eye height.
	const APawn* Pawn = PC->GetPawn();
	OutFloorZ = Pawn ? Pawn->GetActorLocation().Z : OutHead.Z - (bSeated ? 115.f : 165.f);
	return true;
}

bool AMemoryRoomMenuTableActor::WantsReplace() const
{
	if (!bPlaced)
	{
		return true;
	}
	FVector Head;
	float Yaw = 0.f;
	float FloorZ = 0.f;
	if (!GetHead(Head, Yaw, FloorZ, false))
	{
		return false;
	}
	return FMemoryRoomMenuTableMath::NeedsResummon(GetActorLocation(), Head, Yaw, ResummonDistanceCm);
}

void AMemoryRoomMenuTableActor::Summon(bool bForcePlace)
{
	const bool bSeated = IsSeatedSpace();
	BuildTable(bSeated ? SeatedTopHeightCm : StandingTopHeightCm);
	if (bForcePlace || bSeated || WantsReplace())
	{
		FVector Head;
		float Yaw = 0.f;
		float FloorZ = 0.f;
		if (GetHead(Head, Yaw, FloorZ, bSeated))
		{
			SetActorTransform(FMemoryRoomMenuTableMath::ComputeSummonTransform(Head, Yaw, FloorZ,
				bSeated ? SeatedDistanceCm : StandingDistanceCm, bSeated ? SeatedSideAngleDeg : StandingSideAngleDeg));
			bPlaced = true;
		}
	}
	RefreshCurrentSpaceCard();
	if (!bShown)
	{
		bShown = true;
		AppearBlend = 0.f;
	}
	SetActorHiddenInGame(false);
	SetHitBoxesEnabled(true);
	WakeTick();
}

void AMemoryRoomMenuTableActor::Dismiss()
{
	if (!bShown)
	{
		return;
	}
	bShown = false;
	HoveredBox.Reset();
	SetHitBoxesEnabled(false);
	WakeTick();
}

void AMemoryRoomMenuTableActor::RefreshCurrentSpaceCard()
{
	const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	for (FMemoryRoomMenuTableItem& Item : Items)
	{
		EMemoryRoomSpace Space;
		switch (Item.Action)
		{
		case EMemoryRoomMenuTableAction::SpaceMeadow: Space = EMemoryRoomSpace::Meadow; break;
		case EMemoryRoomMenuTableAction::SpaceHallway: Space = EMemoryRoomSpace::Hallway; break;
		case EMemoryRoomMenuTableAction::SpaceAlbumRoom: Space = EMemoryRoomSpace::AlbumRoom; break;
		default: continue;
		}
		Item.ExtraRaiseCm = (Spaces && Spaces->GetCurrentSpace() == Space) ? MRMenuTable_CurrentCardRaiseCm : 0.f;
	}
}

void AMemoryRoomMenuTableActor::WakeTick()
{
	SetActorTickEnabled(true);
}

void AMemoryRoomMenuTableActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	bool bBusy = false;

	// Appear / disappear.
	const float AppearTarget = bShown ? 1.f : 0.f;
	AppearBlend = FMath::FInterpConstantTo(AppearBlend, AppearTarget, DeltaSeconds, 1.f / MRMenuTable_AppearSeconds);
	float Offset = 0.f;
	float Scale = 1.f;
	FMemoryRoomMenuTableMath::AppearPose(AppearBlend, MRMenuTable_AppearRiseCm, MRMenuTable_AppearMinScale, Offset, Scale);
	AnimRoot->SetRelativeLocation(FVector(0.f, 0.f, Offset));
	AnimRoot->SetRelativeScale3D(FVector(Scale));
	if (!FMath::IsNearlyEqual(AppearBlend, AppearTarget))
	{
		bBusy = true;
	}
	else if (!bShown)
	{
		SetActorHiddenInGame(true);
	}

	// Per object: hover lift after the dwell, press dip, brightness.
	const double Now = MRMenuTable_Now();
	const UPrimitiveComponent* Hovered = HoveredBox.Get();
	for (FMemoryRoomMenuTableItem& Item : Items)
	{
		const bool bHovered = Hovered && Item.HitBox == Hovered;
		const bool bDwelled = bHovered && Item.HoverStartSeconds >= 0.0 && Now - Item.HoverStartSeconds >= MRMenuTable_HoverDwellSeconds;
		if (bHovered && !bDwelled)
		{
			bBusy = true;
		}
		if (bDwelled && !Item.bHoverSoundPlayed)
		{
			Item.bHoverSoundPlayed = true;
			if (UMemoryRoomFeedbackSubsystem* Feedback = UMemoryRoomFeedbackSubsystem::Get(this))
			{
				// Hover: sound only (hover haptic is off); the row index picks the pitch step.
				FMemoryRoomFeedbackContext Ctx;
				Ctx.Location = Item.HitBox->GetComponentLocation();
				Ctx.Hand = EControllerHand::AnyHand;
				Ctx.Source = IsHandPointerActive() ? EMemoryRoomPointerSource::Hand : EMemoryRoomPointerSource::Controller;
				Ctx.Variant = Item.Row;
				Feedback->Play(EMemoryRoomFeedback::MenuTouch, Ctx);
			}
		}
		const float LiftTarget = bDwelled ? 1.f : 0.f;
		Item.HoverLift = FMath::FInterpConstantTo(Item.HoverLift, LiftTarget, DeltaSeconds, 1.f / MRMenuTable_HoverRiseSeconds);
		if (!FMath::IsNearlyEqual(Item.HoverLift, LiftTarget))
		{
			bBusy = true;
		}
		float Dip = 0.f;
		if (Item.PressStartSeconds >= 0.0)
		{
			const float Age = static_cast<float>(Now - Item.PressStartSeconds);
			Dip = FMath::Max(FMemoryRoomMenuTableMath::PressDipCm(Age, MRMenuTable_PressDipCm, MRMenuTable_PressSeconds), -MRMenuTable_PressDipCm);
			if (Age < MRMenuTable_PressSeconds)
			{
				bBusy = true;
			}
			else
			{
				Item.PressStartSeconds = -1.0;
			}
		}
		if (Item.Pivot)
		{
			FVector Location = Item.Pivot->GetRelativeLocation();
			const float WantZ = Item.RestZ + Item.ExtraRaiseCm + Item.HoverLift * MRMenuTable_HoverLiftCm + Dip;
			if (!FMath::IsNearlyEqual(Location.Z, WantZ, 0.001f))
			{
				Location.Z = WantZ;
				Item.Pivot->SetRelativeLocation(Location);
			}
		}
		const float Brightness = FMath::Lerp(1.f, MRMenuTable_HoverBrightness, Item.HoverLift);
		if (!FMath::IsNearlyEqual(Brightness, Item.AppliedBrightness, 0.002f))
		{
			Item.AppliedBrightness = Brightness;
			for (int32 i = 0; i < Item.Mids.Num(); ++i)
			{
				if (Item.Mids[i])
				{
					FLinearColor Color = Item.BaseColors[i] * Brightness;
					Color.A = 1.f;
					Item.Mids[i]->SetVectorParameterValue(TEXT("Color"), Color);
				}
			}
		}
	}

	if (!bBusy)
	{
		SetActorTickEnabled(false);
	}
}

bool AMemoryRoomMenuTableActor::IsPressableComponent(const UPrimitiveComponent* Component) const
{
	if (!bShown || !Component)
	{
		return false;
	}
	return Items.ContainsByPredicate([Component](const FMemoryRoomMenuTableItem& Item) { return Item.HitBox == Component; });
}

void AMemoryRoomMenuTableActor::SetPressableHover(const UPrimitiveComponent* Component)
{
	const UPrimitiveComponent* Next = IsPressableComponent(Component) ? Component : nullptr;
	if (Next == HoveredBox.Get())
	{
		return;
	}
	HoveredBox = Next;
	for (FMemoryRoomMenuTableItem& Item : Items)
	{
		if (Next && Item.HitBox == Next)
		{
			Item.HoverStartSeconds = MRMenuTable_Now();
			Item.bHoverSoundPlayed = false;
		}
		else
		{
			Item.HoverStartSeconds = -1.0;
		}
	}
	WakeTick();
}

bool AMemoryRoomMenuTableActor::PressPressable()
{
	const UPrimitiveComponent* Hovered = HoveredBox.Get();
	if (!bShown || !Hovered)
	{
		return false;
	}
	FMemoryRoomMenuTableItem* Item = Items.FindByPredicate([Hovered](const FMemoryRoomMenuTableItem& Candidate) { return Candidate.HitBox == Hovered; });
	if (!Item)
	{
		return false;
	}
	const bool bFromHand = IsHandPointerActive();
	Item->PressStartSeconds = MRMenuTable_Now();
	WakeTick();
	if (UMemoryRoomFeedbackSubsystem* Feedback = UMemoryRoomFeedbackSubsystem::Get(this))
	{
		// Press: controllers get the light press haptic through the feedback row; hands sound only.
		FMemoryRoomFeedbackContext Ctx;
		Ctx.Location = Item->HitBox->GetComponentLocation();
		Ctx.Hand = bFromHand ? EControllerHand::AnyHand : EControllerHand::Right;
		Ctx.Source = bFromHand ? EMemoryRoomPointerSource::Hand : EMemoryRoomPointerSource::Controller;
		Ctx.Variant = Item->Row;
		Feedback->Play(EMemoryRoomFeedback::MenuPress, Ctx);
	}
	const FMemoryRoomMenuTableItem Pressed = *Item;
	RunAction(Pressed, bFromHand);
	return true;
}

AMemoryRoomManager* AMemoryRoomMenuTableActor::FindManager() const
{
	for (TActorIterator<AMemoryRoomManager> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AMemoryRoomMenuTableActor::IsHandPointerActive() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UMemoryRoomSelectionComponent* Selection = Pawn ? Pawn->FindComponentByClass<UMemoryRoomSelectionComponent>() : nullptr;
	return Selection && (Selection->HasPointerOverride(EMemoryRoomHand::Right) || Selection->HasPointerOverride(EMemoryRoomHand::Left));
}

void AMemoryRoomMenuTableActor::RunAction(const FMemoryRoomMenuTableItem& Item, bool bFromHand)
{
	AMemoryRoomManager* Manager = FindManager();
	switch (Item.Action)
	{
	case EMemoryRoomMenuTableAction::SpaceMeadow:
	case EMemoryRoomMenuTableAction::SpaceHallway:
	case EMemoryRoomMenuTableAction::SpaceAlbumRoom:
	{
		const EMemoryRoomSpace Space = Item.Action == EMemoryRoomMenuTableAction::SpaceMeadow ? EMemoryRoomSpace::Meadow
			: Item.Action == EMemoryRoomMenuTableAction::SpaceHallway ? EMemoryRoomSpace::Hallway : EMemoryRoomSpace::AlbumRoom;
		UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
		// Same rules as the panel's Space chips: a held trigger is one press; the current space is a no-op.
		const double Now = MRMenuTable_Now();
		const bool bSamePress = Now - LastSpaceRequestSeconds < MRMenuTable_SpacePressGuardSeconds;
		if (Spaces && Spaces->IsSpaceAvailable(Space) && !bSamePress && Spaces->GetCurrentSpace() != Space)
		{
			LastSpaceRequestSeconds = Now;
			Spaces->RequestSpace(Space);
			Dismiss();
		}
		break;
	}
	case EMemoryRoomMenuTableAction::TimeOfDay:
		StepTimeOfDay(Manager);
		break;
	case EMemoryRoomMenuTableAction::ChooseFolder:
		OpenPanelForFolders();
		break;
	case EMemoryRoomMenuTableAction::ReloadPhotos:
		if (Manager) Manager->BeginCoveredReload(EMemoryRoomLoadReason::Folder);
		break;
	case EMemoryRoomMenuTableAction::ResetView:
		if (Manager) Manager->ResetGalleryScroll();
		break;
	case EMemoryRoomMenuTableAction::JumpToNewest:
		if (Manager) Manager->JumpToNewestPhoto();
		break;
	}
}

void AMemoryRoomMenuTableActor::StepTimeOfDay(AMemoryRoomManager* Manager)
{
	if (!Manager)
	{
		return;
	}
	// The panel's "+" on the Time of day row. At the last view it does not move, so wrap to the first.
	FText Name;
	FText Before;
	FText After;
	Manager->GetUserSettingParts(EMemoryRoomUserSetting::TimeOfDay, Name, Before);
	Manager->AdjustUserSetting(EMemoryRoomUserSetting::TimeOfDay, 1);
	Manager->GetUserSettingParts(EMemoryRoomUserSetting::TimeOfDay, Name, After);
	if (After.EqualTo(Before))
	{
		for (int32 Step = 0; Step < 8; ++Step)
		{
			FText Previous = After;
			Manager->AdjustUserSetting(EMemoryRoomUserSetting::TimeOfDay, -1);
			Manager->GetUserSettingParts(EMemoryRoomUserSetting::TimeOfDay, Name, After);
			if (After.EqualTo(Previous))
			{
				break;
			}
		}
	}
}

void AMemoryRoomMenuTableActor::OpenPanelForFolders()
{
	// The folder window stays a panel tonight. Its open call is private to the menu actor, so the
	// crate opens the panel (Choose folder is one press away) and puts the table away.
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	AMemoryRoomMenuActor* MenuActor = nullptr;
	for (TActorIterator<AMemoryRoomMenuActor> It(World); It; ++It)
	{
		MenuActor = *It;
		break;
	}
	if (!MenuActor)
	{
		const AMemoryRoomManager* Manager = FindManager();
		UClass* MenuClass = (Manager && Manager->MemoryRoomMenuActorClass) ? Manager->MemoryRoomMenuActorClass.Get() : AMemoryRoomMenuActor::StaticClass();
		const FTransform SpawnTransform = Manager ? Manager->GetActorTransform() : FTransform::Identity;
		MenuActor = World->SpawnActor<AMemoryRoomMenuActor>(MenuClass, SpawnTransform);
	}
	if (MenuActor && !MenuActor->IsMenuOpen())
	{
		MenuActor->OpenMenu();
	}
	Dismiss();
}

// ---------------------------------------------------------------------------------------------
// Subsystem

bool UMemoryRoomMenuTableSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UMemoryRoomMenuTableSubsystem::IsTableEnabled()
{
	return CVarMRMenuTable_Enabled.GetValueOnGameThread() != 0;
}

bool UMemoryRoomMenuTableSubsystem::TryToggleTable(const UObject* WorldContext)
{
	if (!IsTableEnabled())
	{
		return false;
	}
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UMemoryRoomMenuTableSubsystem* Subsystem = World ? World->GetSubsystem<UMemoryRoomMenuTableSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return false;
	}
	Subsystem->ToggleTable();
	return true;
}

void UMemoryRoomMenuTableSubsystem::ToggleTable()
{
	// One press is one toggle: the Y-button action repeats while held.
	const double Now = MRMenuTable_Now();
	const bool bSamePress = Now - LastToggleSeconds < MRMenuTable_ToggleGuardSeconds;
	LastToggleSeconds = Now;
	if (bSamePress)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	// The panel is open (the crate opened it): this press closes it.
	for (TActorIterator<AMemoryRoomMenuActor> It(World); It; ++It)
	{
		if (It->IsMenuOpen())
		{
			It->CloseMenu();
			return;
		}
	}
	AMemoryRoomMenuTableActor* Actor = Table.Get();
	if (!Actor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Actor = World->SpawnActor<AMemoryRoomMenuTableActor>(AMemoryRoomMenuTableActor::StaticClass(), FTransform::Identity, Params);
		Table = Actor;
	}
	if (!Actor)
	{
		return;
	}
	if (Actor->IsShown() && !Actor->WantsReplace())
	{
		Actor->Dismiss();
	}
	else
	{
		Actor->Summon(Actor->IsShown());
	}
}

void UMemoryRoomMenuTableSubsystem::RemoveTable()
{
	if (AMemoryRoomMenuTableActor* Actor = Table.Get())
	{
		Actor->Destroy();
	}
	Table.Reset();
}
