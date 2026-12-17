// Fill out your copyright notice in the Description page of Project Settings.

#include "Rig/MemoryRoomMetaRig.h"
#include "MemoryRoom.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "IMotionController.h"
#include "InputMappingContext.h"
#include "IsdkFunctionLibrary.h"
#include "MotionControllerComponent.h"
#include "Rig/IsdkControllerRigComponent.h"
#include "Rig/IsdkGrabInteractionRigComponent.h"
#include "Rig/IsdkHandRigComponent.h"
#include "Rig/IsdkPokeInteractionRigComponent.h"
#include "Rig/IsdkRayInteractionRigComponent.h"
#include "StructTypesNonGenerated.h"
#include "XRDeviceVisualizationComponent.h"

namespace
{
	// Marks the runtime controllers that only carry the SDK rigs; pointer lookups skip them.
	const FName MetaRigVisualGripTag(TEXT("MemoryRoomVisualGrip"));
	// Where the SDK ships the controller-animation mapping context (RayForge loads the same path).
	const TCHAR* const MetaRigAnimationContextPath = TEXT("/OculusInteraction/Inputs/IMC_IsdkControllerAnimation.IMC_IsdkControllerAnimation");

	// Switches the SDK's ray / poke / grab interactors off so they never compete with MemoryRoom's
	// laser, selection, grab and pinch (or draw a second ray). Their enabled conditionals watch IsActive.
	void MetaRigDeactivateInteractors(UIsdkRigComponent* Rig)
	{
		if (Rig->GetRayInteraction())
		{
			Rig->GetRayInteraction()->Deactivate();
		}
		if (Rig->GetPokeInteraction())
		{
			Rig->GetPokeInteraction()->Deactivate();
		}
		if (Rig->GetGrabInteraction())
		{
			Rig->GetGrabInteraction()->Deactivate();
		}
	}
}

// Tracked hands — how the Meta Interaction SDK (Plugins/MetaXRInteraction) sets them up.
// The plugin ships no sample pawn or prefab; its own rig test actor
// (Source/OculusInteractionEditor/Private/Tests/IsdkTestRigComponents.h, the test actor's constructor)
// is the reference: a UMotionControllerComponent attached under the actor root with
// MotionSource = IMotionController::LeftHandSourceId ("Left"), and the hand rig attached directly
// beneath it with no offset.
// - UIsdkHandRigComponent::BeginPlay calls HandVisuals->TryAttachToParentMotionController(this),
//   which walks up to that motion controller and attaches TrackedHandVisual to it (keep relative);
//   the synthetic hand goes on the pawn root. The motion controller must not be the actor root.
// - The hand data source (IsdkFromOpenXRHandDataSource::Create) warns unless the controller's source
//   is "Left"/"Right"; at runtime it flips the source itself between "Left" (hand joints) and
//   "LeftAim", and the wrist fix-up rotation / offset is applied inside GetRootPose — so no
//   transform is set here.
// - Switching: UIsdkTrackedDataSourceRigComponent::UpdateComponentVisibility shows a rig's visuals
//   only while its root pose is connected; the hand data source connects only while hands are the
//   active modality, the controller data source only while controllers are. The SDK alone decides
//   which rig draws; this component only builds both.
// - Input: the hand rig auto-binds its pinch actions (bAutoBindInputActions) like the controller
//   rig; with the interactors deactivated those bindings drive nothing MemoryRoom uses.
//   UMemoryRoomHandInputComponent (GetHandTrackingState) stays the pinch path.

UMemoryRoomMetaRigComponent::UMemoryRoomMetaRigComponent()
{
	// Only ticks until the animation context is added, then switches itself off.
	PrimaryComponentTick.bCanEverTick = true;
}

void UMemoryRoomMetaRigComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// The stock device models are never wanted: the SDK rigs draw every controller and hand.
	TArray<UXRDeviceVisualizationComponent*> Visualizations;
	Owner->GetComponents<UXRDeviceVisualizationComponent>(Visualizations);
	for (UXRDeviceVisualizationComponent* Visualization : Visualizations)
	{
		if (Visualization)
		{
			Visualization->SetIsVisualizationActive(false);
			Visualization->SetVisibility(false, true);
		}
	}

	LeftController = BuildSide(true);
	RightController = BuildSide(false);

	// The controllers appear as hands: the SDK draws its animated hand in place of the
	// controller model, driven by the controller's buttons and triggers.
	UIsdkFunctionLibrary::SetControllerHandBehavior(this, EControllerHandBehavior::HandsOnlyAnimated);

	AnimationContext = LoadObject<UInputMappingContext>(nullptr, MetaRigAnimationContextPath);
	if (!AnimationContext)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s could not load %s; the Meta hands will not animate."), *GetNameSafe(this), MetaRigAnimationContextPath);
	}
	TryAddAnimationContext();
	SetComponentTickEnabled(!bAnimationContextAdded && AnimationContext != nullptr);
}

UMotionControllerComponent* UMemoryRoomMetaRigComponent::BuildSide(bool bLeft)
{
	AActor* Owner = GetOwner();

	// Share the parent of the pawn's own controller on this side so the tracking space matches.
	const FString SidePrefix = bLeft ? TEXT("Left") : TEXT("Right");
	TArray<UMotionControllerComponent*> PawnControllers;
	Owner->GetComponents<UMotionControllerComponent>(PawnControllers);
	UMotionControllerComponent* ParentSource = nullptr;
	for (UMotionControllerComponent* Existing : PawnControllers)
	{
		if (Existing && !Existing->ComponentHasTag(MetaRigVisualGripTag) && Existing->GetTrackingMotionSource().ToString().StartsWith(SidePrefix))
		{
			ParentSource = Existing;
			break;
		}
	}
	USceneComponent* Parent = ParentSource ? ParentSource->GetAttachParent() : nullptr;

	// Names keep the "...Grip" pattern the old hand visuals used: the menu actor's wrist lookup
	// name-matches pawn components, so renaming them could change what it attaches to.
	const TCHAR* GripName = bLeft ? TEXT("MemoryRoomLeftGrip") : TEXT("MemoryRoomRightGrip");
	UMotionControllerComponent* Controller = NewObject<UMotionControllerComponent>(Owner, MakeUniqueObjectName(Owner, UMotionControllerComponent::StaticClass(), GripName));
	// The AIM pose: the SDK switches its controller to LeftAim/RightAim itself whenever a controller
	// is tracked, so starting there keeps the pre-tracking frame consistent and gives the left laser its origin.
	Controller->SetTrackingMotionSource(bLeft ? FName(TEXT("LeftAim")) : FName(TEXT("RightAim")));
	Controller->ComponentTags.Add(MetaRigVisualGripTag);
	Controller->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
	Controller->SetRelativeTransform(FTransform::Identity);
	Controller->RegisterComponent();

	UIsdkControllerRigComponent* Rig = nullptr;
	if (bLeft)
	{
		Rig = NewObject<UIsdkControllerRigComponentLeft>(Owner, MakeUniqueObjectName(Owner, UIsdkControllerRigComponentLeft::StaticClass(), TEXT("MemoryRoomLeftMetaRig")));
	}
	else
	{
		Rig = NewObject<UIsdkControllerRigComponentRight>(Owner, MakeUniqueObjectName(Owner, UIsdkControllerRigComponentRight::StaticClass(), TEXT("MemoryRoomRightMetaRig")));
	}
	Rig->SetupAttachment(Controller);
	// Visuals only.
	MetaRigDeactivateInteractors(Rig);
	Rig->RegisterComponent();
	(bLeft ? LeftRig : RightRig) = Rig;

	UE_LOG(LogMemoryRoom, Log, TEXT("%s built %s Meta controller rig on %s (parent %s)."), *GetNameSafe(this), *SidePrefix, *Controller->GetName(), *GetNameSafe(Parent));

	BuildHandSide(bLeft, Parent ? Parent : Owner->GetRootComponent());
	return Controller;
}

void UMemoryRoomMetaRigComponent::BuildHandSide(bool bLeft, USceneComponent* Parent)
{
	AActor* Owner = GetOwner();
	const TCHAR* SideName = bLeft ? TEXT("Left") : TEXT("Right");

	// Name must not end in "Grip": the menu actor's wrist lookup name-matches pawn components.
	// The tag keeps MemoryRoom's pointer lookups off it, as on the controller side.
	const TCHAR* HandName = bLeft ? TEXT("MemoryRoomLeftTrackedHand") : TEXT("MemoryRoomRightTrackedHand");
	UMotionControllerComponent* HandController = NewObject<UMotionControllerComponent>(Owner, MakeUniqueObjectName(Owner, UMotionControllerComponent::StaticClass(), HandName));
	HandController->SetTrackingMotionSource(bLeft ? IMotionController::LeftHandSourceId : IMotionController::RightHandSourceId);
	HandController->ComponentTags.Add(MetaRigVisualGripTag);
	HandController->SetupAttachment(Parent);
	HandController->SetRelativeTransform(FTransform::Identity);
	HandController->RegisterComponent();

	UIsdkHandRigComponent* HandRig = nullptr;
	if (bLeft)
	{
		HandRig = NewObject<UIsdkHandRigComponentLeft>(Owner, MakeUniqueObjectName(Owner, UIsdkHandRigComponentLeft::StaticClass(), TEXT("MemoryRoomLeftHandRig")));
	}
	else
	{
		HandRig = NewObject<UIsdkHandRigComponentRight>(Owner, MakeUniqueObjectName(Owner, UIsdkHandRigComponentRight::StaticClass(), TEXT("MemoryRoomRightHandRig")));
	}
	if (!HandRig)
	{
		// The controller rig is already built and keeps working without the tracked hand.
		UE_LOG(LogMemoryRoom, Warning, TEXT("%s could not build the %s Meta hand rig; bare tracked hands will not draw."), *GetNameSafe(this), SideName);
		HandController->DestroyComponent();
		return;
	}
	HandRig->SetupAttachment(HandController);
	// Visuals only: MemoryRoom's own pinch (UMemoryRoomHandInputComponent) is the interaction path.
	MetaRigDeactivateInteractors(HandRig);
	HandRig->RegisterComponent();

	(bLeft ? LeftHandController : RightHandController) = HandController;
	(bLeft ? LeftHandRig : RightHandRig) = HandRig;

	UE_LOG(LogMemoryRoom, Log, TEXT("%s built %s Meta hand rig on %s (parent %s)."), *GetNameSafe(this), SideName, *HandController->GetName(), *GetNameSafe(Parent));
}

void UMemoryRoomMetaRigComponent::TryAddAnimationContext()
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem || !AnimationContext)
	{
		return;
	}
	// Priority 0, as RayForge: the rigs read grip/trigger through this context, which the SDK leaves to the pawn to add.
	Subsystem->AddMappingContext(AnimationContext, 0);
	bAnimationContextAdded = true;
}

void UMemoryRoomMetaRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// The local player may not exist yet at BeginPlay; retry until it does.
	if (!bAnimationContextAdded)
	{
		TryAddAnimationContext();
	}
	if (bAnimationContextAdded)
	{
		SetComponentTickEnabled(false);
	}
}
