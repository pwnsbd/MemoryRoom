// Fill out your copyright notice in the Description page of Project Settings.

#include "Menu/MemoryRoomWristDialActor.h"

#include "App/AMemoryRoomManager.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MemoryRoom.h"
#include "Menu/MemoryRoomMenuActor.h"
#include "Spaces/MemoryRoomSkyDomeActor.h"
#include "Menu/MemoryRoomUIGlass.h"
#include "Spaces/MemoryRoomSpaceSubsystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Sizes in cm at DialScale 1. The engine cylinder and cube are both 100 cm.
	constexpr float DialFaceDiameterCm = 6.0f;
	constexpr float DialRimDiameterCm = 6.6f;
	constexpr float DialCardWidthCm = 4.8f;
	constexpr float DialCardHeightCm = 6.4f;
	constexpr float DialCardThicknessCm = 0.12f;
	constexpr float DialPrintSizeCm = 4.2f;
	// The fan: cards sit on an arc above the face, spread across this many degrees.
	constexpr float DialFanRadiusCm = 10.5f;
	constexpr float DialFanSpreadDegrees = 116.0f;
	constexpr float DialHoverLiftCm = 0.8f;
	// Ignore repeat presses inside this window, so a held trigger fires once.
	constexpr double DialPressDebounceSeconds = 0.35;

	FText DialCardFixedCaption(EMemoryRoomDialCard Kind)
	{
		switch (Kind)
		{
		case EMemoryRoomDialCard::Album: return NSLOCTEXT("MemoryRoom", "DialAlbum", "Album");
		case EMemoryRoomDialCard::Tidy: return NSLOCTEXT("MemoryRoom", "DialTidy", "Tidy up");
		default: return FText::GetEmpty();
		}
	}
}

AMemoryRoomWristDialActor::AMemoryRoomWristDialActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the controller has its pose for the frame, so the dial never trails the wrist.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	DialRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DialRoot"));
	SetRootComponent(DialRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr;
	UStaticMesh* Cube = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;

	// Pointer traces use the Visibility channel; block that and nothing else.
	auto MakePressTarget = [](UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	};
	auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		if (Mesh)
		{
			Component->SetStaticMesh(Mesh);
		}
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->bReceivesDecals = false;
		return Component;
	};
	auto MakeText = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& Location, float Size) -> UTextRenderComponent*
	{
		UTextRenderComponent* Text = CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Parent);
		Text->SetRelativeLocation(Location);
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetCastShadow(false);
		return Text;
	};

	// The face. The cylinder's axis is laid along +X, the axis Tick aims at your eyes.
	FaceRim = MakeMesh(TEXT("FaceRim"), DialRoot, Cylinder);
	FaceRim->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	FaceRim->SetRelativeLocation(FVector(-0.15f, 0.0f, 0.0f));
	FaceRim->SetRelativeScale3D(FVector(DialRimDiameterCm / 100.0f, DialRimDiameterCm / 100.0f, 0.4f / 100.0f));

	FaceDisc = MakeMesh(TEXT("FaceDisc"), DialRoot, Cylinder);
	FaceDisc->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	FaceDisc->SetRelativeScale3D(FVector(DialFaceDiameterCm / 100.0f, DialFaceDiameterCm / 100.0f, 0.5f / 100.0f));
	MakePressTarget(FaceDisc);

	FaceTitle = MakeText(TEXT("FaceTitle"), DialRoot, FVector(0.3f, 0.0f, 0.6f), 0.85f);
	FaceSubtitle = MakeText(TEXT("FaceSubtitle"), DialRoot, FVector(0.3f, 0.0f, -0.9f), 0.55f);

	// The cards: a paper back, a print on it and a caption under the print, like a small
	// instant photo. Built once and hidden until the fan opens.
	const int32 CardCount = static_cast<int32>(EMemoryRoomDialCard::Count);
	for (int32 Index = 0; Index < CardCount; ++Index)
	{
		FDialCard Card;
		Card.Kind = static_cast<EMemoryRoomDialCard>(Index);

		Card.Root = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Card%d"), Index));
		Card.Root->SetupAttachment(DialRoot);

		Card.Paper = MakeMesh(*FString::Printf(TEXT("Card%dPaper"), Index), Card.Root, Cube);
		Card.Paper->SetRelativeScale3D(FVector(DialCardThicknessCm, DialCardWidthCm, DialCardHeightCm) / 100.0f);
		MakePressTarget(Card.Paper);

		// The print sits in the upper part of the card, with the wider margin at the bottom
		// for the caption, the way an instant photo is laid out.
		const float PrintZ = (DialCardHeightCm - DialPrintSizeCm) * 0.5f - (DialCardWidthCm - DialPrintSizeCm) * 0.5f;
		Card.Print = MakeMesh(*FString::Printf(TEXT("Card%dPrint"), Index), Card.Root, Cube);
		Card.Print->SetRelativeLocation(FVector(DialCardThicknessCm * 0.5f + 0.02f, 0.0f, PrintZ));
		Card.Print->SetRelativeScale3D(FVector(0.02f, DialPrintSizeCm, DialPrintSizeCm) / 100.0f);

		const float CaptionZ = PrintZ - DialPrintSizeCm * 0.5f - (DialCardHeightCm * 0.5f + PrintZ - DialPrintSizeCm * 0.5f) * 0.5f;
		Card.Caption = MakeText(*FString::Printf(TEXT("Card%dCaption"), Index), Card.Root, FVector(DialCardThicknessCm * 0.5f + 0.05f, 0.0f, CaptionZ), 0.6f);

		// Fan position: viewer's left to right. The actor's +X faces you, so your left is +Y.
		const float Fraction = CardCount > 1 ? static_cast<float>(Index) / static_cast<float>(CardCount - 1) : 0.5f;
		const float AngleDegrees = FMath::Lerp(-DialFanSpreadDegrees * 0.5f, DialFanSpreadDegrees * 0.5f, Fraction);
		const float AngleRadians = FMath::DegreesToRadians(AngleDegrees);
		// Later cards sit a hair nearer, so neighbours overlap like a hand of prints.
		Card.OpenLocation = FVector(0.15f * Index, -DialFanRadiusCm * FMath::Sin(AngleRadians), DialFanRadiusCm * FMath::Cos(AngleRadians) - 1.5f);
		Card.OpenRoll = AngleDegrees;

		// Folded into the face until the fan opens.
		Card.Root->SetRelativeScale3D(FVector(0.3f));
		Card.Root->SetVisibility(false, true);
		CardComponents.Add(Card.Root);
		CardComponents.Add(Card.Paper);
		CardComponents.Add(Card.Print);
		CardComponents.Add(Card.Caption);
		Cards.Add(Card);
	}
}

AMemoryRoomWristDialActor* AMemoryRoomWristDialActor::FindOrSpawn(UWorld* World, TSubclassOf<AMemoryRoomWristDialActor> DialClass)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AMemoryRoomWristDialActor> It(World); It;)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* ClassToSpawn = DialClass ? DialClass.Get() : AMemoryRoomWristDialActor::StaticClass();
	return World->SpawnActor<AMemoryRoomWristDialActor>(ClassToSpawn, FTransform::Identity, Params);
}

void AMemoryRoomWristDialActor::BeginPlay()
{
	Super::BeginPlay();

	DialRoot->SetRelativeScale3D(FVector(FMath::Max(DialScale, 0.2f)));
	BuildMaterials();
	SetCardsInteractive(false);

	if (UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this))
	{
		Spaces->OnSpaceChanged.AddUniqueDynamic(this, &AMemoryRoomWristDialActor::HandleSpaceChanged);
		Spaces->OnStillModeChanged.AddUniqueDynamic(this, &AMemoryRoomWristDialActor::HandleStillModeChanged);
	}

	bAttached = AttachToPlayerController();
	RefreshFace();
	RefreshCaptions();
}

void AMemoryRoomWristDialActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HapticsTimer);
	}
	if (UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this))
	{
		Spaces->OnSpaceChanged.RemoveDynamic(this, &AMemoryRoomWristDialActor::HandleSpaceChanged);
		Spaces->OnStillModeChanged.RemoveDynamic(this, &AMemoryRoomWristDialActor::HandleStillModeChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void AMemoryRoomWristDialActor::BuildMaterials()
{
	UMaterialInterface* Base = MemoryRoomUI::LoadGlassBaseMaterial();

	UMaterialInstanceDynamic* PaperMaterial = MemoryRoomUI::MakeSolidMaterial(Base, PaperColor, this);
	FaceDisc->SetMaterial(0, PaperMaterial);
	FaceRim->SetMaterial(0, MemoryRoomUI::MakeSolidMaterial(Base, InkColor, this));
	FaceTitle->SetTextRenderColor(InkColor.ToFColor(true));
	FaceSubtitle->SetTextRenderColor(InkColor.ToFColor(true));

	CardTextures.Reset();
	for (FDialCard& Card : Cards)
	{
		Card.Paper->SetMaterial(0, PaperMaterial);
		// Each print starts as blank paper and develops toward its tone, so it needs its own
		// texture to repaint.
		Card.PrintTexture = MemoryRoomUI::MakeSolidTexture(PaperColor);
		CardTextures.Add(Card.PrintTexture);
		Card.Print->SetMaterial(0, MemoryRoomUI::MakeTextureMaterial(Base, Card.PrintTexture, this));
		Card.Caption->SetTextRenderColor(InkColor.ToFColor(true));
	}
}

bool AMemoryRoomWristDialActor::AttachToPlayerController()
{
	const UWorld* World = GetWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PlayerController ? PlayerController->GetPawn() : nullptr;
	if (!Pawn)
	{
		return false;
	}

	TArray<USceneComponent*> SceneComponents;
	Pawn->GetComponents<USceneComponent>(SceneComponents);
	const FString Filter = AttachControllerNameFilter.IsNone() ? FString() : AttachControllerNameFilter.ToString();
	for (USceneComponent* Component : SceneComponents)
	{
		if (!Component || Component->IsA<UCameraComponent>())
		{
			continue;
		}
		const FString Name = Component->GetName();
		const bool bLooksLikeController = Name.Contains(TEXT("Controller"), ESearchCase::IgnoreCase)
			|| Name.Contains(TEXT("Motion"), ESearchCase::IgnoreCase)
			|| Name.Contains(TEXT("Hand"), ESearchCase::IgnoreCase);
		if (bLooksLikeController && (Filter.IsEmpty() || Name.Contains(Filter, ESearchCase::IgnoreCase)))
		{
			AttachToComponent(Component, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			SetActorRelativeLocation(AttachRelativeLocation);
			UE_LOG(LogMemoryRoom, Log, TEXT("%s attached to controller component %s."), *GetName(), *Name);
			return true;
		}
	}
	return false;
}

void AMemoryRoomWristDialActor::FaceViewer()
{
	const UWorld* World = GetWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		return;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	// Aim +X at your eyes. Rotation() leaves roll at zero, so the captions stay upright
	// however the wrist is turned.
	const FVector ToViewer = ViewLocation - GetActorLocation();
	if (!ToViewer.IsNearlyZero())
	{
		SetActorRotation(ToViewer.Rotation());
	}
}

void AMemoryRoomWristDialActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The XR pawn may build its controller components after this actor spawns.
	if (!bAttached)
	{
		AttachRetrySeconds += DeltaSeconds;
		if (AttachRetrySeconds >= 0.5f)
		{
			AttachRetrySeconds = 0.0f;
			bAttached = AttachToPlayerController();
		}
	}

	FaceViewer();
	TickFan(DeltaSeconds);

	if (bOpen && AutoCloseSeconds > 0.0f)
	{
		IdleSeconds = (HoveredCardIndex != INDEX_NONE || bFaceHovered) ? 0.0f : IdleSeconds + DeltaSeconds;
		if (IdleSeconds >= AutoCloseSeconds)
		{
			CloseDial();
		}
	}
}

void AMemoryRoomWristDialActor::TickFan(float DeltaSeconds)
{
	const float FanTarget = bOpen ? 1.0f : 0.0f;
	const float PreviousFan = FanBlend;
	FanBlend = FMath::FInterpConstantTo(FanBlend, FanTarget, DeltaSeconds, 1.0f / FMath::Max(FanOpenSeconds, 0.05f));

	// Prints develop only once the fan is out, and reset to blank paper when it closes, so
	// every opening shows the develop again.
	const float PreviousDevelop = DevelopBlend;
	if (bOpen && FanBlend >= 0.999f)
	{
		DevelopBlend = FMath::Min(DevelopBlend + DeltaSeconds / FMath::Max(DevelopSeconds, 0.05f), 1.0f);
	}
	else if (!bOpen)
	{
		DevelopBlend = 0.0f;
	}

	const bool bFanMoving = !FMath::IsNearlyEqual(PreviousFan, FanBlend);
	const bool bDeveloping = !FMath::IsNearlyEqual(PreviousDevelop, DevelopBlend);

	// Ease out: quick to leave the face, soft to land.
	const float FanEased = 1.0f - FMath::Square(1.0f - FanBlend);
	// A developing print darkens slowly at first, then quickly, then settles.
	const float DevelopEased = FMath::SmoothStep(0.0f, 1.0f, DevelopBlend);

	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		FDialCard& Card = Cards[Index];
		const float HoverTarget = (Index == HoveredCardIndex) ? 1.0f : 0.0f;
		const float PreviousHover = Card.HoverBlend;
		Card.HoverBlend = FMath::FInterpTo(Card.HoverBlend, HoverTarget, DeltaSeconds, 18.0f);
		const bool bHoverMoving = !FMath::IsNearlyEqual(PreviousHover, Card.HoverBlend, 0.001f);

		if (bFanMoving || bHoverMoving)
		{
			const FVector Location = FMath::Lerp(FVector::ZeroVector, Card.OpenLocation, FanEased) + FVector(DialHoverLiftCm * Card.HoverBlend, 0.0f, 0.0f);
			Card.Root->SetRelativeLocationAndRotation(Location, FRotator(0.0f, 0.0f, Card.OpenRoll * FanEased));
			Card.Root->SetRelativeScale3D(FVector(FMath::Lerp(0.3f, 1.0f, FanEased) * (1.0f + 0.06f * Card.HoverBlend)));
		}

		if (bDeveloping && Card.PrintTexture)
		{
			MemoryRoomUI::UpdateSolidTexture(Card.PrintTexture, FLinearColor::LerpUsingHSV(PaperColor, GetPrintTone(Card.Kind), DevelopEased));
		}
	}

	if (bFanMoving && FanBlend <= 0.001f && !bOpen)
	{
		for (FDialCard& Card : Cards)
		{
			Card.Root->SetVisibility(false, true);
		}
	}
}

void AMemoryRoomWristDialActor::SetCardsInteractive(bool bInteractive)
{
	for (FDialCard& Card : Cards)
	{
		Card.Paper->SetCollisionEnabled(bInteractive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void AMemoryRoomWristDialActor::OpenDial()
{
	if (bOpen)
	{
		return;
	}
	bOpen = true;
	IdleSeconds = 0.0f;
	DevelopBlend = 0.0f;
	RefreshCaptions();
	for (FDialCard& Card : Cards)
	{
		if (Card.PrintTexture)
		{
			MemoryRoomUI::UpdateSolidTexture(Card.PrintTexture, PaperColor);
		}
		Card.Root->SetVisibility(true, true);
	}
	SetCardsInteractive(true);
}

void AMemoryRoomWristDialActor::CloseDial()
{
	if (!bOpen)
	{
		return;
	}
	bOpen = false;
	HoveredCardIndex = INDEX_NONE;
	for (FDialCard& Card : Cards)
	{
		Card.Caption->SetTextRenderColor(InkColor.ToFColor(true));
	}
	SetCardsInteractive(false);
	RefreshCaptions();
}

bool AMemoryRoomWristDialActor::IsPressableComponent(const UPrimitiveComponent* Component) const
{
	if (!Component)
	{
		return false;
	}
	if (Component == FaceDisc)
	{
		return true;
	}
	if (!bOpen)
	{
		return false;
	}
	for (const FDialCard& Card : Cards)
	{
		if (Component == Card.Paper)
		{
			return true;
		}
	}
	return false;
}

AMemoryRoomWristDialActor::FDialCard* AMemoryRoomWristDialActor::FindCard(const UPrimitiveComponent* Component)
{
	for (FDialCard& Card : Cards)
	{
		if (Component && Component == Card.Paper)
		{
			return &Card;
		}
	}
	return nullptr;
}

void AMemoryRoomWristDialActor::SetPressableHover(const UPrimitiveComponent* Component)
{
	bFaceHovered = Component != nullptr && Component == FaceDisc;
	const int32 PreviousIndex = HoveredCardIndex;
	HoveredCardIndex = INDEX_NONE;
	if (const FDialCard* Card = bOpen ? FindCard(Component) : nullptr)
	{
		HoveredCardIndex = static_cast<int32>(Card->Kind);
	}

	if (PreviousIndex != HoveredCardIndex)
	{
		for (int32 Index = 0; Index < Cards.Num(); ++Index)
		{
			const FLinearColor Color = Index == HoveredCardIndex ? HoverInkColor : InkColor;
			Cards[Index].Caption->SetTextRenderColor(Color.ToFColor(true));
		}
	}
	FaceRim->SetRelativeScale3D(FVector(DialRimDiameterCm / 100.0f * (bFaceHovered ? 1.08f : 1.0f), DialRimDiameterCm / 100.0f * (bFaceHovered ? 1.08f : 1.0f), 0.4f / 100.0f));
}

bool AMemoryRoomWristDialActor::PressPressable()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastPressSeconds >= 0.0 && Now - LastPressSeconds < DialPressDebounceSeconds)
	{
		// Swallow the repeat so the pointer does not act on what is behind the dial.
		return true;
	}
	LastPressSeconds = Now;

	if (bFaceHovered)
	{
		if (bOpen)
		{
			CloseDial();
		}
		else
		{
			OpenDial();
		}
		PulseHaptics();
		return true;
	}
	if (bOpen && Cards.IsValidIndex(HoveredCardIndex))
	{
		PressCard(Cards[HoveredCardIndex].Kind);
		PulseHaptics();
		return true;
	}
	return false;
}

void AMemoryRoomWristDialActor::PressCard(EMemoryRoomDialCard Kind)
{
	IdleSeconds = 0.0f;
	switch (Kind)
	{
	case EMemoryRoomDialCard::Space:
		if (UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this))
		{
			Spaces->ToggleSpace();
		}
		// The fan closes when the space actually changes (HandleSpaceChanged).
		break;

	case EMemoryRoomDialCard::Album:
		if (AMemoryRoomMenuActor* Menu = ResolveMenu())
		{
			Menu->ToggleMenu();
		}
		CloseDial();
		break;

	case EMemoryRoomDialCard::Light:
		if (AMemoryRoomSkyDomeActor* Sky = ResolveSkyDome())
		{
			Sky->CycleTimeOfDay();
		}
		// Stays open, so you can step through dawn, sunset and night.
		RefreshFace();
		RefreshCaptions();
		break;

	case EMemoryRoomDialCard::Still:
		if (UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this))
		{
			Spaces->SetStillMode(!Spaces->IsStillMode());
		}
		break;

	case EMemoryRoomDialCard::Tidy:
		if (AMemoryRoomManager* Manager = ResolveManager())
		{
			Manager->ResetAllPlacedPhotos();
		}
		CloseDial();
		break;

	default:
		break;
	}
}

void AMemoryRoomWristDialActor::PulseHaptics()
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	if (!PlayerController)
	{
		return;
	}
	// A short tick on the pointing hand, like the click of a dial. The right hand points at
	// the left wrist, so that is the one that feels it.
	PlayerController->SetHapticsByValue(0.6f, 0.35f, EControllerHand::Right);
	TWeakObjectPtr<APlayerController> WeakController(PlayerController);
	World->GetTimerManager().SetTimer(HapticsTimer, FTimerDelegate::CreateWeakLambda(this, [WeakController]()
	{
		if (APlayerController* Controller = WeakController.Get())
		{
			Controller->SetHapticsByValue(0.0f, 0.0f, EControllerHand::Right);
		}
	}), 0.05f, false);
}

FLinearColor AMemoryRoomWristDialActor::GetPrintTone(EMemoryRoomDialCard Kind) const
{
	switch (Kind)
	{
	case EMemoryRoomDialCard::Space:
	{
		// The tone of where the card will take you: warm umber for the hallway, sage for
		// the meadow.
		const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
		const bool bInHallway = Spaces && Spaces->GetCurrentSpace() == EMemoryRoomSpace::Hallway;
		return bInHallway ? FLinearColor(0.20f, 0.27f, 0.13f) : FLinearColor(0.30f, 0.17f, 0.09f);
	}
	case EMemoryRoomDialCard::Album: return FLinearColor(0.12f, 0.17f, 0.25f);
	case EMemoryRoomDialCard::Light: return FLinearColor(0.62f, 0.36f, 0.10f);
	case EMemoryRoomDialCard::Still: return FLinearColor(0.16f, 0.16f, 0.18f);
	case EMemoryRoomDialCard::Tidy: return FLinearColor(0.36f, 0.17f, 0.15f);
	default: return InkColor;
	}
}

FText AMemoryRoomWristDialActor::GetCaption(EMemoryRoomDialCard Kind) const
{
	const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	switch (Kind)
	{
	case EMemoryRoomDialCard::Space:
	{
		// Name the place the card goes to, not the one you are in.
		const bool bInHallway = Spaces && Spaces->GetCurrentSpace() == EMemoryRoomSpace::Hallway;
		return UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(bInHallway ? EMemoryRoomSpace::Meadow : EMemoryRoomSpace::Hallway);
	}
	case EMemoryRoomDialCard::Light:
	{
		const AMemoryRoomSkyDomeActor* Sky = CachedSkyDome.Get();
		return Sky ? Sky->GetTimeOfDayDisplayName() : NSLOCTEXT("MemoryRoom", "DialLight", "Light");
	}
	case EMemoryRoomDialCard::Still:
		return (Spaces && Spaces->IsStillMode())
			? NSLOCTEXT("MemoryRoom", "DialStillOn", "Still: on")
			: NSLOCTEXT("MemoryRoom", "DialStillOff", "Still: off");
	default:
		return DialCardFixedCaption(Kind);
	}
}

void AMemoryRoomWristDialActor::RefreshFace()
{
	const UMemoryRoomSpaceSubsystem* Spaces = UMemoryRoomSpaceSubsystem::Get(this);
	const EMemoryRoomSpace Space = Spaces ? Spaces->GetCurrentSpace() : EMemoryRoomSpace::Meadow;
	FaceTitle->SetText(UMemoryRoomSpaceSubsystem::GetSpaceDisplayName(Space));
	const AMemoryRoomSkyDomeActor* Sky = ResolveSkyDome();
	FaceSubtitle->SetText(Sky ? Sky->GetTimeOfDayDisplayName() : FText::GetEmpty());
}

void AMemoryRoomWristDialActor::RefreshCaptions()
{
	ResolveSkyDome();
	for (FDialCard& Card : Cards)
	{
		Card.Caption->SetText(GetCaption(Card.Kind));
	}
}

void AMemoryRoomWristDialActor::HandleSpaceChanged(EMemoryRoomSpace NewSpace, bool bInstant)
{
	CloseDial();
	RefreshFace();
	RefreshCaptions();
}

void AMemoryRoomWristDialActor::HandleStillModeChanged(bool bStillMode)
{
	RefreshCaptions();
}

AMemoryRoomSkyDomeActor* AMemoryRoomWristDialActor::ResolveSkyDome()
{
	if (!CachedSkyDome.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AMemoryRoomSkyDomeActor> It(World); It;)
			{
				CachedSkyDome = *It;
				break;
			}
		}
	}
	return CachedSkyDome.Get();
}

AMemoryRoomMenuActor* AMemoryRoomWristDialActor::ResolveMenu()
{
	if (!CachedMenu.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AMemoryRoomMenuActor> It(World); It;)
			{
				CachedMenu = *It;
				break;
			}
		}
	}
	return CachedMenu.Get();
}

AMemoryRoomManager* AMemoryRoomWristDialActor::ResolveManager()
{
	if (!CachedManager.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<AMemoryRoomManager> It(World); It;)
			{
				CachedManager = *It;
				break;
			}
		}
	}
	return CachedManager.Get();
}
