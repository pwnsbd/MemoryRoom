// Fill out your copyright notice in the Description page of Project Settings.

#include "Flow/MemoryRoomFirstRunActor.h"

#include "App/AMemoryRoomManager.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/MemoryRoomFeedbackSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Menu/MemoryRoomMenuActor.h"
#include "Interaction/MemoryRoomSelectionComponent.h"
#include "Shared/MemoryRoomOvernightTypes.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TAutoConsoleVariable<int32> MRFirstRun_CVarEnabled(
		TEXT("mr.FirstRun.Enabled"), 1,
		TEXT("1 shows the first-run hint cards once; 0 never shows them."),
		ECVF_Default);

	void MRFirstRun_ResetSavedFlag()
	{
		UGameplayStatics::DeleteGameInSlot(UMemoryRoomFirstRunSaveGame::SlotName(), 0);
		UE_LOG(LogTemp, Log, TEXT("MemoryRoom first run: saved flag cleared; the hint cards show again next start."));
	}

	FAutoConsoleCommand MRFirstRun_CmdReset(
		TEXT("mr.FirstRun.Reset"),
		TEXT("Clears the saved first-run-done flag so the hint cards show again."),
		FConsoleCommandDelegate::CreateStatic(&MRFirstRun_ResetSavedFlag));

	// Card: 28 x 18 cm paper, 0.5 cm thick (engine cube is 100 cm).
	constexpr float MRFirstRun_CardWidthCm = 28.f;
	constexpr float MRFirstRun_CardHeightCm = 18.f;
	constexpr float MRFirstRun_CardThicknessCm = 0.5f;
	// World text size; cap height is about 0.72 of it, so about 2.0 cm.
	constexpr float MRFirstRun_TextSizeCm = 2.8f;

	// Placement: ahead, a bit left, a bit below the eyes.
	constexpr float MRFirstRun_AheadCm = 110.f;
	constexpr float MRFirstRun_LeftCm = 25.f;
	constexpr float MRFirstRun_BelowEyeCm = 20.f;
	constexpr float MRFirstRun_ReplaceYawDeg = 50.f;
	constexpr float MRFirstRun_ReplaceMoveCm = 80.f;
	constexpr float MRFirstRun_EaseSeconds = 0.5f;

	constexpr float MRFirstRun_PollSeconds = 0.25f;
	constexpr float MRFirstRun_BeatSeconds = 1.2f;
	constexpr float MRFirstRun_StepTimeoutSeconds = 45.f;
	constexpr float MRFirstRun_ClosingSeconds = 3.f;

	// Card texts, wrapped by hand to fit the card at the text size above.
	const TCHAR* MRFirstRun_StepTexts[] =
	{
		TEXT("Point at a photo\nand squeeze the\ngrip, or pinch,\nto take it."),
		TEXT("Let go, and it\nfinds its way\nhome."),
		TEXT("Press Y on the\nleft controller\nto open the menu."),
	};
	const TCHAR* MRFirstRun_ClosingText = TEXT("That's all.");
	constexpr int32 MRFirstRun_StepGrab = 0;
	constexpr int32 MRFirstRun_StepRelease = 1;
	constexpr int32 MRFirstRun_StepMenu = 2;

	bool MRFirstRun_IsDone()
	{
		if (!UGameplayStatics::DoesSaveGameExist(UMemoryRoomFirstRunSaveGame::SlotName(), 0))
		{
			return false;
		}
		const UMemoryRoomFirstRunSaveGame* Save = Cast<UMemoryRoomFirstRunSaveGame>(UGameplayStatics::LoadGameFromSlot(UMemoryRoomFirstRunSaveGame::SlotName(), 0));
		return Save && Save->bOnboardingDone;
	}

	void MRFirstRun_SaveDone()
	{
		if (UMemoryRoomFirstRunSaveGame* Save = Cast<UMemoryRoomFirstRunSaveGame>(UGameplayStatics::CreateSaveGameObject(UMemoryRoomFirstRunSaveGame::StaticClass())))
		{
			Save->bOnboardingDone = true;
			UGameplayStatics::AsyncSaveGameToSlot(Save, UMemoryRoomFirstRunSaveGame::SlotName(), 0);
		}
	}

	// Paper cream #F3EEE4 and warm dark grey ink, as linear colours from sRGB bytes.
	FLinearColor MRFirstRun_PaperColor()
	{
		return FLinearColor::FromSRGBColor(FColor(0xF3, 0xEE, 0xE4, 255));
	}
	FColor MRFirstRun_InkColor()
	{
		return FColor(0x2B, 0x24, 0x20, 255);
	}
}

int32 AMemoryRoomFirstRunActor::GetStepCount()
{
	return UE_ARRAY_COUNT(MRFirstRun_StepTexts);
}

AMemoryRoomFirstRunActor::AMemoryRoomFirstRunActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	CardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CardMesh"));
	CardMesh->SetupAttachment(Root);
	CardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CardMesh->SetGenerateOverlapEvents(false);
	CardMesh->SetCanEverAffectNavigation(false);
	CardMesh->SetCastShadow(false);
	CardMesh->SetRelativeScale3D(FVector(MRFirstRun_CardThicknessCm / 100.f, MRFirstRun_CardWidthCm / 100.f, MRFirstRun_CardHeightCm / 100.f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		CardMesh->SetStaticMesh(CubeFinder.Object);
	}

	CardText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("CardText"));
	CardText->SetupAttachment(Root);
	// Text faces the actor's +X, which is turned toward the player; a hair in front of the paper.
	CardText->SetRelativeLocation(FVector(MRFirstRun_CardThicknessCm * 0.5f + 0.1f, 0.f, 0.f));
	CardText->SetHorizontalAlignment(EHTA_Center);
	CardText->SetVerticalAlignment(EVRTA_TextCenter);
	CardText->SetTextRenderColor(MRFirstRun_InkColor());
	CardText->SetWorldSize(MRFirstRun_TextSizeCm);
	CardText->SetCastShadow(false);
	CardText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CardText->SetText(FText::GetEmpty());
}

void AMemoryRoomFirstRunActor::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || MRFirstRun_CVarEnabled.GetValueOnGameThread() == 0)
	{
		Destroy();
		return;
	}

	if (CardMesh)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			if (UMaterialInstanceDynamic* Paper = UMaterialInstanceDynamic::Create(Base, this))
			{
				const FLinearColor Cream = MRFirstRun_PaperColor();
				// BasicShapeMaterial reads Color; the other names are harmless.
				Paper->SetVectorParameterValue(TEXT("Color"), Cream);
				Paper->SetVectorParameterValue(TEXT("BaseColor"), Cream);
				CardMesh->SetMaterial(0, Paper);
			}
		}
	}

	World->GetTimerManager().SetTimer(PollTimer, this, &AMemoryRoomFirstRunActor::Poll, MRFirstRun_PollSeconds, true);
	TryBindSelection();
	ShowStep(MRFirstRun_StepGrab);
}

void AMemoryRoomFirstRunActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PollTimer);
		World->GetTimerManager().ClearTimer(BeatTimer);
	}
	if (UMemoryRoomSelectionComponent* Selection = BoundSelection.Get())
	{
		Selection->OnPhotoGrabbed.Remove(GrabHandle);
		Selection->OnPhotoReleased.Remove(ReleaseHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AMemoryRoomFirstRunActor::TryBindSelection()
{
	if (BoundSelection.IsValid())
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	UMemoryRoomSelectionComponent* Found = nullptr;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Found = Pawn->FindComponentByClass<UMemoryRoomSelectionComponent>();
		}
	}
	if (!Found)
	{
		for (TActorIterator<AMemoryRoomManager> It(World); It && !Found; ++It)
		{
			Found = It->FindComponentByClass<UMemoryRoomSelectionComponent>();
		}
	}
	if (!Found)
	{
		for (TActorIterator<AActor> It(World); It && !Found; ++It)
		{
			Found = It->FindComponentByClass<UMemoryRoomSelectionComponent>();
		}
	}
	if (Found)
	{
		BoundSelection = Found;
		GrabHandle = Found->OnPhotoGrabbed.AddUObject(this, &AMemoryRoomFirstRunActor::OnGrabbed);
		ReleaseHandle = Found->OnPhotoReleased.AddUObject(this, &AMemoryRoomFirstRunActor::OnReleased);
	}
}

void AMemoryRoomFirstRunActor::SetCardText(const FString& Text)
{
	if (CardText)
	{
		CardText->SetText(FText::FromString(Text));
	}
}

void AMemoryRoomFirstRunActor::PlayHintFeedback()
{
	if (UMemoryRoomFeedbackSubsystem* Feedback = UMemoryRoomFeedbackSubsystem::Get(this))
	{
		Feedback->PlayAt(EMemoryRoomFeedback::HintAppear, GetActorLocation(), EControllerHand::AnyHand);
	}
}

void AMemoryRoomFirstRunActor::ShowStep(int32 Step)
{
	CurrentStep = Step;
	bBeat = false;
	StepStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetCardText(MRFirstRun_StepTexts[Step]);
	SetActorHiddenInGame(false);
	PlaceCard(true);
	PlayHintFeedback();
}

void AMemoryRoomFirstRunActor::CompleteStep(int32 Step)
{
	if (bBeat || bClosing || Step != CurrentStep)
	{
		return;
	}
	bBeat = true;
	PlayHintFeedback();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(BeatTimer, this, &AMemoryRoomFirstRunActor::AdvanceAfterBeat, MRFirstRun_BeatSeconds, false);
	}
	// The card goes away for the beat so the next one reads as new.
	SetActorHiddenInGame(true);
}

void AMemoryRoomFirstRunActor::AdvanceAfterBeat()
{
	int32 Next = CurrentStep + 1;
	// Doing a later action early skips the cards it already covers.
	if (Next == MRFirstRun_StepMenu && bMenuSeenEarly)
	{
		Next++;
	}
	if (Next >= GetStepCount())
	{
		// Closing card, then done.
		bClosing = true;
		bBeat = false;
		SetCardText(MRFirstRun_ClosingText);
		SetActorHiddenInGame(false);
		PlaceCard(true);
		PlayHintFeedback();
		MRFirstRun_SaveDone();
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(BeatTimer, this, &AMemoryRoomFirstRunActor::FinishAll, MRFirstRun_ClosingSeconds, false);
		}
		return;
	}
	ShowStep(Next);
}

void AMemoryRoomFirstRunActor::FinishAll()
{
	Destroy();
}

void AMemoryRoomFirstRunActor::OnGrabbed(AMemoryPhotoActor* Photo, EMemoryRoomHand Hand)
{
	if (CurrentStep == MRFirstRun_StepGrab)
	{
		CompleteStep(MRFirstRun_StepGrab);
	}
}

void AMemoryRoomFirstRunActor::OnReleased(AMemoryPhotoActor* Photo, EMemoryRoomReleaseKind Kind, EMemoryRoomHand Hand)
{
	if (CurrentStep == MRFirstRun_StepRelease)
	{
		CompleteStep(MRFirstRun_StepRelease);
	}
}

void AMemoryRoomFirstRunActor::Poll()
{
	UWorld* World = GetWorld();
	if (!World || bClosing)
	{
		return;
	}
	TryBindSelection();

	// Menu: read its open state.
	bool bMenuOpen = false;
	for (TActorIterator<AMemoryRoomMenuActor> It(World); It; ++It)
	{
		if (It->IsMenuOpen())
		{
			bMenuOpen = true;
			break;
		}
	}
	if (bMenuOpen && !bMenuWasOpen)
	{
		if (CurrentStep == MRFirstRun_StepMenu)
		{
			CompleteStep(MRFirstRun_StepMenu);
		}
		else if (CurrentStep < MRFirstRun_StepMenu)
		{
			bMenuSeenEarly = true;
		}
	}
	bMenuWasOpen = bMenuOpen;

	if (bBeat)
	{
		return;
	}

	// Nobody gets stuck: a card that was not acted on moves on.
	if (World->GetTimeSeconds() - StepStartTime > MRFirstRun_StepTimeoutSeconds)
	{
		CompleteStep(CurrentStep);
		return;
	}

	// Re-place only when the player has turned or walked away.
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(World, 0))
	{
		const FVector Eye = Cam->GetCameraLocation();
		const float Yaw = Cam->GetCameraRotation().Yaw;
		const float YawDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(PlacedYaw, Yaw));
		const float MovedCm = FVector::Dist2D(Eye, PlacedEye);
		if (YawDelta > MRFirstRun_ReplaceYawDeg || MovedCm > MRFirstRun_ReplaceMoveCm)
		{
			PlaceCard(false);
		}
	}
}

void AMemoryRoomFirstRunActor::PlaceCard(bool bImmediate)
{
	UWorld* World = GetWorld();
	const APlayerCameraManager* Cam = World ? UGameplayStatics::GetPlayerCameraManager(World, 0) : nullptr;
	if (!Cam)
	{
		return;
	}
	const FVector Eye = Cam->GetCameraLocation();
	const float Yaw = Cam->GetCameraRotation().Yaw;
	const FRotator FlatYaw(0.f, Yaw, 0.f);
	const FVector Forward = FlatYaw.RotateVector(FVector::ForwardVector);
	const FVector Right = FlatYaw.RotateVector(FVector::RightVector);

	FVector Target = Eye + Forward * MRFirstRun_AheadCm - Right * MRFirstRun_LeftCm;
	Target.Z = Eye.Z - MRFirstRun_BelowEyeCm;

	// +X (the readable side) toward the player, upright.
	const FVector ToEye = FVector(Eye.X - Target.X, Eye.Y - Target.Y, 0.f);
	const FRotator Facing(0.f, ToEye.Rotation().Yaw, 0.f);

	PlacedEye = Eye;
	PlacedYaw = Yaw;

	if (bImmediate)
	{
		bEasing = false;
		SetActorTickEnabled(false);
		SetActorLocationAndRotation(Target, Facing);
		return;
	}
	EaseFromLoc = GetActorLocation();
	EaseFromRot = GetActorQuat();
	EaseToLoc = Target;
	EaseToRot = Facing.Quaternion();
	EaseElapsed = 0.f;
	bEasing = true;
	SetActorTickEnabled(true);
}

void AMemoryRoomFirstRunActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bEasing)
	{
		SetActorTickEnabled(false);
		return;
	}
	EaseElapsed += DeltaSeconds;
	const float T = FMath::Clamp(EaseElapsed / MRFirstRun_EaseSeconds, 0.f, 1.f);
	const float S = T * T * (3.f - 2.f * T);
	SetActorLocationAndRotation(FMath::Lerp(EaseFromLoc, EaseToLoc, S), FQuat::Slerp(EaseFromRot, EaseToRot, S));
	if (T >= 1.f)
	{
		bEasing = false;
		SetActorTickEnabled(false);
	}
}

bool UMemoryRoomFirstRunSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMemoryRoomFirstRunSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (MRFirstRun_CVarEnabled.GetValueOnGameThread() == 0 || MRFirstRun_IsDone())
	{
		return;
	}
	// Only maps that actually are the photo space (they have a manager).
	bool bHasManager = false;
	for (TActorIterator<AMemoryRoomManager> It(&InWorld); It; ++It)
	{
		bHasManager = true;
		break;
	}
	if (!bHasManager)
	{
		return;
	}
	for (TActorIterator<AMemoryRoomFirstRunActor> It(&InWorld); It; ++It)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	InWorld.SpawnActor<AMemoryRoomFirstRunActor>(AMemoryRoomFirstRunActor::StaticClass(), FTransform::Identity, Params);
}
