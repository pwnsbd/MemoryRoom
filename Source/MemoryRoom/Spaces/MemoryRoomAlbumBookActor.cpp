// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomAlbumBookActor.h"

#include "App/AMemoryRoomManager.h"
#include "Layout/MemoryRoomAlbumLayout.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Prints/MemoryPhotoActor.h"
#include "MemoryRoom.h"
#include "Interaction/MemoryRoomSelectionComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Engine basic shapes are 100 cm across, centred on their origin.
	constexpr float MRAlbumBook_ShapeCm = 100.0f;
	// Page card is 32 x 28 cm (FMemoryRoomAlbumSettings): Y across, X up the page.
	constexpr float MRAlbumBook_PageWidthCm = 32.0f;
	constexpr float MRAlbumBook_PageHeightCm = 28.0f;
	constexpr float MRAlbumBook_CoverMarginCm = 1.0f;
	constexpr float MRAlbumBook_CoverThicknessCm = 1.2f;
	constexpr float MRAlbumBook_LeafThicknessCm = 0.4f;
	// The turning leaf's pivot sits above the tallest stack of overlapping prints.
	constexpr float MRAlbumBook_LeafLiftCm = 1.2f;
	// Corner click boxes on the outer page edges, lower corner (toward the reader).
	constexpr float MRAlbumBook_CornerCentreX = -6.0f;
	constexpr float MRAlbumBook_CornerCentreY = 31.2f;
	constexpr float MRAlbumBook_CornerHalfX = 8.0f;
	constexpr float MRAlbumBook_CornerHalfY = 2.0f;
	constexpr float MRAlbumBook_CornerHalfZ = 1.5f;
	constexpr float MRAlbumBook_StickFire = 0.7f;
	constexpr float MRAlbumBook_StickRearm = 0.3f;
	constexpr int32 MRAlbumBook_MaxQueuedPages = 6;
	constexpr float MRAlbumBook_SyncSeconds = 0.5f;
	constexpr float MRAlbumBook_PrintBorderCm = 0.4f;
	constexpr float MRAlbumBook_DefaultPhotoWidthCm = 20.0f;

	// The albums' album black card, and forest-green cloth (artist.md).
	const FColor MRAlbumBook_PageColor(0x1E, 0x1B, 0x18);
	const FColor MRAlbumBook_CoverColor(0x3E, 0x4A, 0x3D);

	bool MRAlbumBook_CVarOn(const TCHAR* Name, bool bDefault)
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var ? Var->GetInt() != 0 : bDefault;
	}

	UMaterialInstanceDynamic* MRAlbumBook_MakeMaterial(UObject* Outer, const FColor& Colour)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Base)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Outer);
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Colour));
		}
		return Material;
	}
}

AMemoryRoomAlbumBookActor::AMemoryRoomAlbumBookActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	auto MakeShape = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Shape = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Shape->SetupAttachment(Parent);
		if (Mesh)
		{
			Shape->SetStaticMesh(Mesh);
		}
		Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shape->SetCastShadow(false);
		Shape->SetGenerateOverlapEvents(false);
		Shape->bAffectDistanceFieldLighting = false;
		return Shape;
	};
	UStaticMesh* Plane = PlaneMesh.Succeeded() ? PlaneMesh.Object : nullptr;
	UStaticMesh* Cube = CubeMesh.Succeeded() ? CubeMesh.Object : nullptr;

	const float PageScaleX = MRAlbumBook_PageHeightCm / MRAlbumBook_ShapeCm;
	const float PageScaleY = MRAlbumBook_PageWidthCm / MRAlbumBook_ShapeCm;
	const float HalfPage = MRAlbumBook_PageWidthCm * 0.5f;

	LeftPage = MakeShape(TEXT("LeftPage"), Root, Plane);
	LeftPage->SetRelativeLocation(FVector(0.0f, -HalfPage, 0.0f));
	LeftPage->SetRelativeScale3D(FVector(PageScaleX, PageScaleY, 1.0f));

	RightPage = MakeShape(TEXT("RightPage"), Root, Plane);
	RightPage->SetRelativeLocation(FVector(0.0f, HalfPage, 0.0f));
	RightPage->SetRelativeScale3D(FVector(PageScaleX, PageScaleY, 1.0f));

	// Cover under both pages, a little larger all round.
	Cover = MakeShape(TEXT("Cover"), Root, Cube);
	Cover->SetRelativeLocation(FVector(0.0f, 0.0f, -(MRAlbumBook_CoverThicknessCm * 0.5f + 0.05f)));
	Cover->SetRelativeScale3D(FVector((MRAlbumBook_PageHeightCm + 2.0f * MRAlbumBook_CoverMarginCm) / MRAlbumBook_ShapeCm,
		(2.0f * MRAlbumBook_PageWidthCm + 2.0f * MRAlbumBook_CoverMarginCm) / MRAlbumBook_ShapeCm,
		MRAlbumBook_CoverThicknessCm / MRAlbumBook_ShapeCm));

	// A low ridge along the spine.
	Spine = MakeShape(TEXT("Spine"), Root, Cube);
	Spine->SetRelativeLocation(FVector(0.0f, 0.0f, -0.2f));
	Spine->SetRelativeScale3D(FVector((MRAlbumBook_PageHeightCm + 2.0f * MRAlbumBook_CoverMarginCm) / MRAlbumBook_ShapeCm, 0.025f, 0.01f));

	// The leaf turns about the spine (book +X); at rest on the right page it points to +Y.
	LeafPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeafPivot"));
	LeafPivot->SetupAttachment(Root);
	LeafPivot->SetRelativeLocation(FVector(0.0f, 0.0f, MRAlbumBook_LeafLiftCm));

	Leaf = MakeShape(TEXT("Leaf"), LeafPivot, Cube);
	Leaf->SetRelativeLocation(FVector(0.0f, HalfPage, 0.0f));
	Leaf->SetRelativeScale3D(FVector(PageScaleX, PageScaleY, MRAlbumBook_LeafThicknessCm / MRAlbumBook_ShapeCm));
	Leaf->SetVisibility(false);

	auto MakeCorner = [this](const TCHAR* Name, float SideSign) -> UBoxComponent*
	{
		UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Name);
		Box->SetupAttachment(Root);
		Box->SetBoxExtent(FVector(MRAlbumBook_CornerHalfX, MRAlbumBook_CornerHalfY, MRAlbumBook_CornerHalfZ));
		Box->SetRelativeLocation(FVector(MRAlbumBook_CornerCentreX, SideSign * MRAlbumBook_CornerCentreY, 0.5f));
		Box->SetHiddenInGame(true);
		Box->SetCanEverAffectNavigation(false);
		Box->SetGenerateOverlapEvents(false);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		return Box;
	};
	NextCorner = MakeCorner(TEXT("NextCorner"), 1.0f);
	PrevCorner = MakeCorner(TEXT("PrevCorner"), -1.0f);
}

AMemoryRoomAlbumBookActor* AMemoryRoomAlbumBookActor::Find(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AMemoryRoomAlbumBookActor> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AMemoryRoomAlbumBookActor::BeginPlay()
{
	Super::BeginPlay();

	if (!MRAlbumBook_CVarOn(TEXT("mr.Album.Enabled"), true))
	{
		// Kill switch: a book placed in the map stays out of the way.
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		return;
	}

	PageMaterial = MRAlbumBook_MakeMaterial(this, MRAlbumBook_PageColor);
	CoverMaterial = MRAlbumBook_MakeMaterial(this, MRAlbumBook_CoverColor);
	if (PageMaterial)
	{
		LeftPage->SetMaterial(0, PageMaterial);
		RightPage->SetMaterial(0, PageMaterial);
		Leaf->SetMaterial(0, PageMaterial);
	}
	if (CoverMaterial)
	{
		Cover->SetMaterial(0, CoverMaterial);
		Spine->SetMaterial(0, CoverMaterial);
	}

	// An artist's mesh for the cover and spine replaces the shapes once it loads.
	if (!ArtistBookMesh.IsNull())
	{
		if (UStaticMesh* Mesh = ArtistBookMesh.LoadSynchronous())
		{
			ArtistMeshComponent = NewObject<UStaticMeshComponent>(this, TEXT("ArtistBook"));
			ArtistMeshComponent->SetStaticMesh(Mesh);
			ArtistMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ArtistMeshComponent->SetupAttachment(Root);
			ArtistMeshComponent->RegisterComponent();
			Cover->SetVisibility(false);
			Spine->SetVisibility(false);
		}
	}

	// The map's greybox album halves sit on the same spot; this actor draws the pages itself.
	if (bHideMapAlbumHalves)
	{
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
			const UStaticMesh* Asset = Mesh ? Mesh->GetStaticMesh() : nullptr;
			if (Asset && Asset->GetName().StartsWith(TEXT("SM_MR_AlbumOpen_")))
			{
				It->SetActorHiddenInGame(true);
				HiddenMapActors.Add(*It);
			}
		}
	}

	SetLeafAngle(0.0f);
	SyncPrints();
	UpdateSelectionBinding();
	GetWorldTimerManager().SetTimer(SyncTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UpdateSelectionBinding();
		SyncPrints();
	}), MRAlbumBook_SyncSeconds, true);
}

void AMemoryRoomAlbumBookActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(SyncTimer);
	if (UMemoryRoomSelectionComponent* Selection = BoundSelection.Get())
	{
		Selection->OnPhotoGrabbed.Remove(GrabbedHandle);
		Selection->OnPhotoReleased.Remove(ReleasedHandle);
	}
	BoundSelection.Reset();
	Super::EndPlay(EndPlayReason);
}

AMemoryRoomManager* AMemoryRoomAlbumBookActor::ResolveManager()
{
	if (!CachedManager.IsValid())
	{
		for (TActorIterator<AMemoryRoomManager> It(GetWorld()); It; ++It)
		{
			CachedManager = *It;
			break;
		}
	}
	return CachedManager.Get();
}

const FMemoryRoomAlbumLayout* AMemoryRoomAlbumBookActor::ResolveLayout()
{
	AMemoryRoomManager* Manager = ResolveManager();
	if (Manager)
	{
		const IMemoryRoomLayout* Shared = Manager->GetInterfaceLayout();
		if (Shared && FCString::Strcmp(Shared->GetLayoutName(), TEXT("Album")) == 0)
		{
			return static_cast<const FMemoryRoomAlbumLayout*>(Shared);
		}
	}

	const int32 Count = Manager ? Manager->GetAlbumPhotoCount() : 0;
	if (!OwnLayout.IsValid() || OwnLayoutPhotoCount != Count)
	{
		OwnLayout = MakeShared<FMemoryRoomAlbumLayout>();
		TArray<float> Widths;
		Widths.Init(MRAlbumBook_DefaultPhotoWidthCm, Count);
		OwnLayout->Rebuild(Widths);
		OwnLayoutPhotoCount = Count;
	}
	return OwnLayout.Get();
}

int32 AMemoryRoomAlbumBookActor::GetSpreadCount()
{
	const FMemoryRoomAlbumLayout* Layout = ResolveLayout();
	return Layout ? Layout->GetSpreadCount() : 0;
}

bool AMemoryRoomAlbumBookActor::IsPrintVisible(int32 PhotoSpread, bool bRightPage, int32 InOpenSpread, bool bInTurning, int32 InTurnFrom, int32 InTurnTo, bool bInSwapped)
{
	if (!bInTurning)
	{
		return PhotoSpread == InOpenSpread;
	}
	if (InTurnTo > InTurnFrom)
	{
		// Forward: the old right page rides the leaf, so it is hidden from the start.
		return bInSwapped ? (PhotoSpread == InTurnTo && bRightPage) : (PhotoSpread == InTurnFrom && !bRightPage);
	}
	return bInSwapped ? (PhotoSpread == InTurnTo && !bRightPage) : (PhotoSpread == InTurnFrom && bRightPage);
}

void AMemoryRoomAlbumBookActor::SyncPrints()
{
	UWorld* World = GetWorld();
	const FMemoryRoomAlbumLayout* Layout = ResolveLayout();
	if (!World || !Layout)
	{
		return;
	}

	const int32 SpreadCount = Layout->GetSpreadCount();
	OpenSpread = SpreadCount > 0 ? FMath::Clamp(OpenSpread, 0, SpreadCount - 1) : 0;

	FTransform BookWorld = GetActorTransform();
	BookWorld.SetScale3D(FVector::OneVector);

	AMemoryRoomManager* Manager = ResolveManager();
	if (!Manager)
	{
		return;
	}

	// The open spread first (it gets pool actors first), then a queued turn's target and the
	// spreads either side, so their textures are loaded before the page turns.
	WantedPhotos.Reset();
	const int32 WantedSpreads[] = { OpenSpread, bTurning ? TurnTo : OpenSpread, TargetSpread, OpenSpread + 1, OpenSpread - 1 };
	for (int32 SpreadIdx = 0; SpreadIdx < UE_ARRAY_COUNT(WantedSpreads); ++SpreadIdx)
	{
		int32 First = 0;
		int32 Last = -1;
		Layout->GetSpreadPhotoRange(WantedSpreads[SpreadIdx], First, Last);
		for (int32 Index = First; Index <= Last; ++Index)
		{
			WantedPhotos.AddUnique(Index);
		}
	}
	Manager->SetAlbumWantedPhotos(this, WantedPhotos);

	for (const int32 WantedIndex : WantedPhotos)
	{
		AMemoryPhotoActor* Photo = Manager->GetAlbumPrintForPhoto(WantedIndex);
		const FMemoryRoomAlbumPlacement* Placement = Photo ? Layout->GetPlacement(WantedIndex) : nullptr;
		if (!Placement)
		{
			continue;
		}

		const EMemoryRoomPrintState State = Photo->GetPrintState();
		// A grabbed, thrown or placed print is away from its slot: the slot stays empty.
		const bool bAtHome = State == EMemoryRoomPrintState::Home && !Photo->IsExpanded() && !Photo->IsPlacedInWorld();
		if (!bAtHome && State != EMemoryRoomPrintState::Returning)
		{
			continue;
		}

		FTransform HomeWorld;
		if (!Layout->GetHomeWorld(Photo->GetAssignedPhotoIndex(), BookWorld, HomeWorld))
		{
			continue;
		}
		if (!Photo->HasLoadedTexture())
		{
			Photo->ApplyAspectRatioHint(Placement->Size.X / FMath::Max(Placement->Size.Y, 0.1f));
		}
		const float PrintScale = Placement->Size.X / FMath::Max(Photo->GetDisplayWidth(), 1.0f);
		HomeWorld.SetScale3D(FVector(PrintScale));

		FMemoryRoomPhotoHome Home;
		Home.Space = EMemoryRoomSpace::AlbumRoom;
		Home.PhotoIndex = Photo->GetAssignedPhotoIndex();
		Home.HomeWorld = HomeWorld;
		Home.AlbumSpread = Placement->Spread;
		Photo->SetHome(Home);

		if (!bAtHome)
		{
			continue;
		}

		FTransform& Applied = AppliedHome.FindOrAdd(Photo);
		if (!Applied.Equals(HomeWorld, 0.01f))
		{
			Photo->SetPrintBorderOverrideCm(MRAlbumBook_PrintBorderCm, MRAlbumBook_PrintBorderCm);
			Photo->SetLayoutTransform(HomeWorld, 0.0f);
			Applied = HomeWorld;
		}

		const bool bRightPage = Placement->Centre.X >= 0.0f;
		const bool bShow = IsPrintVisible(Placement->Spread, bRightPage, OpenSpread, bTurning, TurnFrom, TurnTo, bSwapped);
		bool& bWasVisible = AppliedVisible.FindOrAdd(Photo, !bShow);
		// The manager hides prints it recycles, so the actor's own state counts too.
		if (bWasVisible != bShow || Photo->IsHidden() == bShow)
		{
			Photo->ApplyViewingWindowState(bShow ? 1.0f : 0.0f, 1.0f, bShow);
			bWasVisible = bShow;
		}
	}

	for (auto It = AppliedHome.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			AppliedVisible.Remove(It.Key());
			It.RemoveCurrent();
		}
	}
}

void AMemoryRoomAlbumBookActor::SetLeafAngle(float Degrees)
{
	// Y turns toward Z for a positive turn about X, so the leaf rises out of the right page.
	LeafPivot->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Degrees)));
}

void AMemoryRoomAlbumBookActor::NextPage()
{
	const int32 Count = GetSpreadCount();
	if (Count <= 0 || TargetSpread >= Count - 1 || TargetSpread >= OpenSpread + MRAlbumBook_MaxQueuedPages)
	{
		return;
	}
	GoToSpread(TargetSpread + 1);
}

void AMemoryRoomAlbumBookActor::PrevPage()
{
	if (TargetSpread <= 0 || TargetSpread <= OpenSpread - MRAlbumBook_MaxQueuedPages)
	{
		return;
	}
	GoToSpread(TargetSpread - 1);
}

void AMemoryRoomAlbumBookActor::GoToSpread(int32 Spread)
{
	const int32 Count = GetSpreadCount();
	if (Count <= 0)
	{
		return;
	}
	TargetSpread = FMath::Clamp(Spread, 0, Count - 1);
	if (!bTurning && TargetSpread != OpenSpread)
	{
		StartTurn(OpenSpread + (TargetSpread > OpenSpread ? 1 : -1));
	}
}

void AMemoryRoomAlbumBookActor::StartTurn(int32 To)
{
	bTurning = true;
	bSwapped = false;
	TurnFrom = OpenSpread;
	TurnTo = To;
	TurnElapsed = 0.0f;
	const bool bRiffle = TargetSpread != To;
	TurnDuration = FMath::Max(bRiffle ? RiffleSeconds : PageTurnSeconds, 0.05f);

	Leaf->SetVisibility(true);
	SetLeafAngle(To > TurnFrom ? 0.0f : 180.0f);
	SyncPrints();
	SetActorTickEnabled(true);

	if (UMemoryRoomFeedbackSubsystem* Feedback = UMemoryRoomFeedbackSubsystem::Get(this))
	{
		FMemoryRoomFeedbackContext Context;
		Context.Location = GetActorLocation() + GetActorUpVector() * 5.0f;
		Context.Variant = bRiffle ? 1 : 0;
		Feedback->Play(EMemoryRoomFeedback::PageFlip, Context);
	}
}

void AMemoryRoomAlbumBookActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bTurning)
	{
		SetActorTickEnabled(false);
		return;
	}

	TurnElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(TurnElapsed / TurnDuration, 0.0f, 1.0f);
	const float Eased = Alpha * Alpha * (3.0f - 2.0f * Alpha);
	const bool bForward = TurnTo > TurnFrom;
	SetLeafAngle(180.0f * (bForward ? Eased : 1.0f - Eased));

	if (!bSwapped && Alpha >= 0.5f)
	{
		bSwapped = true;
		SyncPrints();
	}
	if (Alpha >= 1.0f)
	{
		FinishTurn();
	}
}

void AMemoryRoomAlbumBookActor::FinishTurn()
{
	OpenSpread = TurnTo;
	bTurning = false;
	Leaf->SetVisibility(false);
	SyncPrints();
	if (OpenSpread != TargetSpread)
	{
		StartTurn(OpenSpread + (TargetSpread > OpenSpread ? 1 : -1));
	}
	else
	{
		SetActorTickEnabled(false);
	}
}

void AMemoryRoomAlbumBookActor::HandleStickInput(float AxisX)
{
	const float Magnitude = FMath::Abs(AxisX);
	if (Magnitude < MRAlbumBook_StickRearm)
	{
		bStickArmed = true;
		return;
	}
	if (bStickArmed && Magnitude > MRAlbumBook_StickFire)
	{
		bStickArmed = false;
		if (AxisX > 0.0f)
		{
			NextPage();
		}
		else
		{
			PrevPage();
		}
	}
}

bool AMemoryRoomAlbumBookActor::IsPressableComponent(const UPrimitiveComponent* Component) const
{
	return Component && (Component == NextCorner || Component == PrevCorner);
}

void AMemoryRoomAlbumBookActor::SetPressableHover(const UPrimitiveComponent* Component)
{
	HoveredCorner = Component;
}

bool AMemoryRoomAlbumBookActor::PressPressable()
{
	if (HoveredCorner && HoveredCorner == NextCorner)
	{
		NextPage();
		return true;
	}
	if (HoveredCorner && HoveredCorner == PrevCorner)
	{
		PrevPage();
		return true;
	}
	return false;
}

void AMemoryRoomAlbumBookActor::UpdateSelectionBinding()
{
	if (BoundSelection.IsValid())
	{
		return;
	}
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	UMemoryRoomSelectionComponent* Selection = Pawn ? Pawn->FindComponentByClass<UMemoryRoomSelectionComponent>() : nullptr;
	if (!Selection)
	{
		return;
	}
	BoundSelection = Selection;
	GrabbedHandle = Selection->OnPhotoGrabbed.AddUObject(this, &AMemoryRoomAlbumBookActor::HandlePhotoGrabbed);
	ReleasedHandle = Selection->OnPhotoReleased.AddUObject(this, &AMemoryRoomAlbumBookActor::HandlePhotoReleased);
}

void AMemoryRoomAlbumBookActor::HandlePhotoGrabbed(AMemoryPhotoActor* Photo, EMemoryRoomHand Hand)
{
	// The slot empties by itself: SyncPrints only places prints that are Home.
	if (Photo)
	{
		AppliedHome.Remove(Photo);
		AppliedVisible.Remove(Photo);
	}
}

void AMemoryRoomAlbumBookActor::HandlePhotoReleased(AMemoryPhotoActor* Photo, EMemoryRoomReleaseKind Kind, EMemoryRoomHand Hand)
{
	if (!Photo)
	{
		return;
	}
	const FMemoryRoomPhotoHome& Home = Photo->GetHome();
	if (Home.Space != EMemoryRoomSpace::AlbumRoom || Home.PhotoIndex == INDEX_NONE)
	{
		return;
	}

	// A throw or a still release may leave the print in the air only while its switch is on. A thrown print
	// waits at its viewing spot (V3); a gentle release after re-grabbing it comes here as LetGo and goes home.
	const bool bStaysInAir = (Kind == EMemoryRoomReleaseKind::ThrowEnlarge && Photo->IsThrownToView() && MRAlbumBook_CVarOn(TEXT("mr.Hands.Throw"), true))
		|| (Kind == EMemoryRoomReleaseKind::PlaceInSpace && MRAlbumBook_CVarOn(TEXT("mr.Hands.PlaceInSpace"), false));
	if (bStaysInAir)
	{
		return;
	}
	if (Kind == EMemoryRoomReleaseKind::ThrowEnlarge || Kind == EMemoryRoomReleaseKind::PlaceInSpace)
	{
		Photo->StartReturnHome();
	}

	// Going home: open the page it belongs to so it lands in view.
	if (Home.AlbumSpread != INDEX_NONE)
	{
		GoToSpread(Home.AlbumSpread);
	}
}
