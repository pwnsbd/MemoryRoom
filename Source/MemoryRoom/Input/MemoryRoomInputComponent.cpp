// Fill out your copyright notice in the Description page of Project Settings.

#include "Input/MemoryRoomInputComponent.h"

#include "Components/TextRenderComponent.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "MemoryRoom.h"
#include "MotionControllerComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogMRInputComp, Log, All);

static TAutoConsoleVariable<int32> CVarMRInput_Debug(
	TEXT("mr.Input.Debug"),
	0,
	TEXT("1 = show the Input component's readout (source, Select, Grab per hand, last Menu/Back/Float) above the left controller."),
	ECVF_Default);

// While no aim controller has been found, look again this often (s).
static constexpr float MRInputComp_AimSearchInterval = 1.f;
// Debug text refresh period (s); the readout is the only part that formats strings.
static constexpr float MRInputComp_DebugRefresh = 0.1f;
static constexpr float MRInputComp_DebugOffsetCm = 10.f;
static constexpr float MRInputComp_DebugTextSize = 1.2f;

static const TCHAR* MRInputComp_SourceName(EMemoryRoomPointerSource Source)
{
	switch (Source)
	{
	case EMemoryRoomPointerSource::Controller: return TEXT("Controller");
	case EMemoryRoomPointerSource::Hand: return TEXT("Hand");
	default: return TEXT("None");
	}
}

static UInputAction* MRInputComp_MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* Action = NewObject<UInputAction>(Outer, Name, RF_Transient);
	Action->ValueType = Type;
	return Action;
}

UMemoryRoomInputComponent::UMemoryRoomInputComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UMemoryRoomInputComponent::BeginPlay()
{
	Super::BeginPlay();
	BuildMappingContext();
	TryAddMappingContext();
	FindAimControllers();
}

void UMemoryRoomInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = InputSubsystem.Get())
	{
		if (MappingContext)
		{
			Subsystem->RemoveMappingContext(MappingContext);
		}
	}
	InputSubsystem.Reset();

	if (DebugText)
	{
		DebugText->DestroyComponent();
		DebugText = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UMemoryRoomInputComponent::BuildMappingContext()
{
	if (MappingContext)
	{
		return;
	}

	SelectLeftAction = MRInputComp_MakeAction(this, TEXT("MRInput_SelectLeft"), EInputActionValueType::Boolean);
	SelectRightAction = MRInputComp_MakeAction(this, TEXT("MRInput_SelectRight"), EInputActionValueType::Boolean);
	GrabLeftAction = MRInputComp_MakeAction(this, TEXT("MRInput_GrabLeft"), EInputActionValueType::Boolean);
	GrabRightAction = MRInputComp_MakeAction(this, TEXT("MRInput_GrabRight"), EInputActionValueType::Boolean);
	BackAction = MRInputComp_MakeAction(this, TEXT("MRInput_Back"), EInputActionValueType::Boolean);
	MenuAction = MRInputComp_MakeAction(this, TEXT("MRInput_Menu"), EInputActionValueType::Boolean);
	FloatAction = MRInputComp_MakeAction(this, TEXT("MRInput_Float"), EInputActionValueType::Boolean);
	MoveAction = MRInputComp_MakeAction(this, TEXT("MRInput_Move"), EInputActionValueType::Axis2D);
	TurnAction = MRInputComp_MakeAction(this, TEXT("MRInput_Turn"), EInputActionValueType::Axis1D);
	ScrollAction = MRInputComp_MakeAction(this, TEXT("MRInput_Scroll"), EInputActionValueType::Axis1D);

	// The whole controller key table (contracts/one-system-input.md, Inputs).
	MappingContext = NewObject<UInputMappingContext>(this, TEXT("MRInput_Context"), RF_Transient);
	MappingContext->MapKey(SelectLeftAction, EKeys::OculusTouch_Left_Trigger_Click);
	MappingContext->MapKey(SelectRightAction, EKeys::OculusTouch_Right_Trigger_Click);
	MappingContext->MapKey(GrabLeftAction, EKeys::OculusTouch_Left_Grip_Click);
	MappingContext->MapKey(GrabRightAction, EKeys::OculusTouch_Right_Grip_Click);
	MappingContext->MapKey(BackAction, EKeys::OculusTouch_Right_B_Click);
	MappingContext->MapKey(MenuAction, EKeys::OculusTouch_Left_Y_Click);
	MappingContext->MapKey(MoveAction, EKeys::OculusTouch_Left_Thumbstick_2D);
	MappingContext->MapKey(TurnAction, EKeys::OculusTouch_Right_Thumbstick_X);
	MappingContext->MapKey(ScrollAction, EKeys::OculusTouch_Right_Thumbstick_Y);
	MappingContext->MapKey(FloatAction, EKeys::OculusTouch_Left_X_Click);
}

bool UMemoryRoomInputComponent::TryAddMappingContext()
{
	if (InputSubsystem.IsValid())
	{
		return true;
	}

	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	ULocalPlayer* LocalPlayer = (PC && PC->IsLocalController()) ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer
		? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer)
		: nullptr;

	if (!Subsystem || !MappingContext)
	{
		if (!bLoggedContextWait)
		{
			bLoggedContextWait = true;
			UE_LOG(LogMRInputComp, Log, TEXT("%s: no local player input subsystem yet (owner %s); retrying each frame."),
				*GetName(), *GetNameSafe(GetOwner()));
		}
		return false;
	}

	Subsystem->AddMappingContext(MappingContext, MappingPriority);
	InputSubsystem = Subsystem;

	// Read this frame's input, not last frame's: tick after the controller has processed it.
	PrimaryComponentTick.AddPrerequisite(PC, PC->PrimaryActorTick);

	UE_LOG(LogMRInputComp, Log, TEXT("%s: mapping context added at priority %d."), *GetName(), MappingPriority);
	return true;
}

void UMemoryRoomInputComponent::FindAimControllers()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	static const FName MRInputComp_LeftAimSource(TEXT("LeftAim"));
	static const FName MRInputComp_RightAimSource(TEXT("RightAim"));

	TInlineComponentArray<UMotionControllerComponent*> Controllers(Owner);
	for (UMotionControllerComponent* Controller : Controllers)
	{
		if (!Controller)
		{
			continue;
		}
		const FName Source = Controller->GetTrackingMotionSource();
		if (!LeftAim.IsValid() && Source == MRInputComp_LeftAimSource)
		{
			LeftAim = Controller;
		}
		else if (!RightAim.IsValid() && Source == MRInputComp_RightAimSource)
		{
			RightAim = Controller;
		}
	}

	bAimSearchDone = LeftAim.IsValid() || RightAim.IsValid();
	AimSearchCooldown = MRInputComp_AimSearchInterval;
}

void UMemoryRoomInputComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Probe: log the OpenXR interaction profile of each hand when it changes.
	{
		FString LeftProfile;
		FString RightProfile;
		UHeadMountedDisplayFunctionLibrary::GetCurrentInteractionProfile(EControllerHand::Left, LeftProfile);
		UHeadMountedDisplayFunctionLibrary::GetCurrentInteractionProfile(EControllerHand::Right, RightProfile);
		if (LeftProfile != LastLoggedProfileLeft || RightProfile != LastLoggedProfileRight)
		{
			LastLoggedProfileLeft = LeftProfile;
			LastLoggedProfileRight = RightProfile;
			UE_LOG(LogMemoryRoom, Log, TEXT("Interaction profile Left='%s' Right='%s'"), *LeftProfile, *RightProfile);
		}
	}

	TryAddMappingContext();

	if (!bAimSearchDone)
	{
		AimSearchCooldown -= DeltaTime;
		if (AimSearchCooldown <= 0.f)
		{
			FindAimControllers();
		}
	}

	bool bSelectL = false, bSelectR = false, bGrabL = false, bGrabR = false;
	bool bBack = false, bMenu = false, bFloat = false;
	Move = FVector2D::ZeroVector;
	Turn = 0.f;
	Scroll = 0.f;

	const UEnhancedInputLocalPlayerSubsystem* Subsystem = InputSubsystem.Get();
	if (const UEnhancedPlayerInput* PlayerInput = Subsystem ? Subsystem->GetPlayerInput() : nullptr)
	{
		bSelectL = PlayerInput->GetActionValue(SelectLeftAction).Get<bool>();
		bSelectR = PlayerInput->GetActionValue(SelectRightAction).Get<bool>();
		bGrabL = PlayerInput->GetActionValue(GrabLeftAction).Get<bool>();
		bGrabR = PlayerInput->GetActionValue(GrabRightAction).Get<bool>();
		bBack = PlayerInput->GetActionValue(BackAction).Get<bool>();
		bMenu = PlayerInput->GetActionValue(MenuAction).Get<bool>();
		bFloat = PlayerInput->GetActionValue(FloatAction).Get<bool>();
		Move = PlayerInput->GetActionValue(MoveAction).Get<FVector2D>();
		Turn = PlayerInput->GetActionValue(TurnAction).Get<float>();
		Scroll = PlayerInput->GetActionValue(ScrollAction).Get<float>();
	}

	UpdateHand(LeftHand, LeftSelectEdge, LeftGrabEdge, LeftAim.Get(), bSelectL, bGrabL);
	UpdateHand(RightHand, RightSelectEdge, RightGrabEdge, RightAim.Get(), bSelectR, bGrabR);

	// Fold every press first, then broadcast, so a listener that removes itself cannot skip a fold tick.
	const bool bFireMenu = MenuFold.Tick(bMenu, DeltaTime);
	const bool bFireBack = BackFold.Tick(bBack, DeltaTime);
	const bool bFireFloat = FloatFold.Tick(bFloat, DeltaTime);
	if (bFireMenu)
	{
		LastEventName = TEXT("Menu");
		OnMenu.Broadcast();
	}
	if (bFireBack)
	{
		LastEventName = TEXT("Back");
		OnBack.Broadcast();
	}
	if (bFireFloat)
	{
		LastEventName = TEXT("Float");
		OnFloat.Broadcast();
	}

	UpdateDebug(DeltaTime);
}

void UMemoryRoomInputComponent::UpdateHand(FMemoryRoomHandIntent& Intent, FMRButtonEdge& SelectEdge, FMRButtonEdge& GrabEdge,
	const UMotionControllerComponent* Aim, bool bSelectRaw, bool bGrabRaw)
{
	// Edges always run, so a button held while tracking drops out does not fake a press when it comes back.
	SelectEdge.Tick(bSelectRaw);
	GrabEdge.Tick(bGrabRaw);

	const bool bControllerTracked = Aim && Aim->IsTracked();
	Intent.Source = MRInput_ChooseSource(false, bControllerTracked);
	Intent.PinchStrength = 0.f;
	Intent.bSummonPressed = false;
	Intent.bInLostGrace = false;

	if (Intent.Source == EMemoryRoomPointerSource::None)
	{
		// Contract, Errors: no source -> all flags false, ray zero-length.
		Intent.bTracked = false;
		Intent.RayOrigin = FVector::ZeroVector;
		Intent.RayDirection = FVector::ZeroVector;
		Intent.GripTransform = FTransform::Identity;
		Intent.Confidence = 0.f;
		Intent.bSelectDown = Intent.bSelectPressed = Intent.bSelectReleased = false;
		Intent.bGrabDown = Intent.bGrabPressed = Intent.bGrabReleased = false;
		return;
	}

	const FTransform AimTransform = Aim->GetComponentTransform();
	Intent.bTracked = true;
	Intent.RayOrigin = AimTransform.GetLocation();
	Intent.RayDirection = Aim->GetForwardVector();
	Intent.GripTransform = AimTransform;
	Intent.Confidence = 1.f;
	Intent.bSelectDown = SelectEdge.bDown;
	Intent.bSelectPressed = SelectEdge.bPressed;
	Intent.bSelectReleased = SelectEdge.bReleased;
	Intent.bGrabDown = GrabEdge.bDown;
	Intent.bGrabPressed = GrabEdge.bPressed;
	Intent.bGrabReleased = GrabEdge.bReleased;
}

const FMemoryRoomHandIntent& UMemoryRoomInputComponent::GetHand(EControllerHand Hand) const
{
	return Hand == EControllerHand::Left ? LeftHand : RightHand;
}

void UMemoryRoomInputComponent::UpdateDebug(float DeltaTime)
{
	const bool bWanted = CVarMRInput_Debug.GetValueOnGameThread() > 0;
	if (!bWanted)
	{
		if (DebugText && DebugText->IsVisible())
		{
			DebugText->SetVisibility(false);
		}
		return;
	}

	UMotionControllerComponent* Anchor = LeftAim.Get();
	if (!Anchor)
	{
		return;
	}

	if (!DebugText)
	{
		DebugText = NewObject<UTextRenderComponent>(GetOwner(), TEXT("MRInput_DebugText"), RF_Transient);
		DebugText->SetupAttachment(Anchor);
		DebugText->SetRelativeLocation(FVector(0.f, 0.f, MRInputComp_DebugOffsetCm));
		DebugText->SetHorizontalAlignment(EHTA_Center);
		DebugText->SetVerticalAlignment(EVRTA_TextBottom);
		DebugText->SetWorldSize(MRInputComp_DebugTextSize);
		DebugText->SetTextRenderColor(FColor::White);
		DebugText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DebugText->RegisterComponent();
		DebugRefreshCooldown = 0.f;
	}

	if (!DebugText->IsVisible())
	{
		DebugText->SetVisibility(true);
	}

	// Debug only: formatting allocates, so refresh at 10 Hz rather than every frame.
	DebugRefreshCooldown -= DeltaTime;
	if (DebugRefreshCooldown > 0.f)
	{
		return;
	}
	DebugRefreshCooldown = MRInputComp_DebugRefresh;

	const FString Text = FString::Printf(
		TEXT("L %s Sel %d Grab %d\nR %s Sel %d Grab %d\nLast: %s"),
		MRInputComp_SourceName(LeftHand.Source), LeftHand.bSelectDown ? 1 : 0, LeftHand.bGrabDown ? 1 : 0,
		MRInputComp_SourceName(RightHand.Source), RightHand.bSelectDown ? 1 : 0, RightHand.bGrabDown ? 1 : 0,
		LastEventName);
	DebugText->SetText(FText::FromString(Text));
}
