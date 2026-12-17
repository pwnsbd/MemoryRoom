// Fill out your copyright notice in the Description page of Project Settings.

#include "App/MemoryRoomInputBridge.h"
#include "MemoryRoom.h"
#include "App/AMemoryRoomManager.h"
#include "EngineUtils.h"
#include "Input/MemoryRoomInputComponent.h"
#include "Interaction/MemoryRoomSelectionComponent.h"
#include "Menu/MemoryRoomMenuActor.h"

// Turn and scroll below this magnitude count as released (BP_VRPawn's Triggered/Completed edge).
static constexpr float MRInputBridge_AxisThreshold = 0.1f;
// While the pawn has no selection component, look again this often (s).
static constexpr float MRInputBridge_SelectionSearchInterval = 1.f;

UMemoryRoomInputBridge::UMemoryRoomInputBridge()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UMemoryRoomInputBridge::SetInput(UMemoryRoomInputComponent* InInput)
{
	if (Input == InInput)
	{
		return;
	}
	UnbindEvents();
	if (Input)
	{
		RemoveTickPrerequisiteComponent(Input);
	}
	Input = InInput;
	if (Input)
	{
		AddTickPrerequisiteComponent(Input);
	}
	if (HasBegunPlay())
	{
		BindEvents();
	}
}

void UMemoryRoomInputBridge::BeginPlay()
{
	Super::BeginPlay();
	if (!Input)
	{
		if (AActor* Owner = GetOwner())
		{
			SetInput(Owner->FindComponentByClass<UMemoryRoomInputComponent>());
		}
	}
	BindEvents();
}

void UMemoryRoomInputBridge::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindEvents();
	Super::EndPlay(EndPlayReason);
}

void UMemoryRoomInputBridge::BindEvents()
{
	if (!Input || MenuHandle.IsValid())
	{
		return;
	}
	MenuHandle = Input->OnMenu.AddUObject(this, &UMemoryRoomInputBridge::HandleMenu);
	BackHandle = Input->OnBack.AddUObject(this, &UMemoryRoomInputBridge::HandleBack);
	FloatHandle = Input->OnFloat.AddUObject(this, &UMemoryRoomInputBridge::HandleFloat);
}

void UMemoryRoomInputBridge::UnbindEvents()
{
	if (Input)
	{
		Input->OnMenu.Remove(MenuHandle);
		Input->OnBack.Remove(BackHandle);
		Input->OnFloat.Remove(FloatHandle);
	}
	MenuHandle.Reset();
	BackHandle.Reset();
	FloatHandle.Reset();
}

UMemoryRoomSelectionComponent* UMemoryRoomInputBridge::ResolveSelection()
{
	if (UMemoryRoomSelectionComponent* Cached = Selection.Get())
	{
		return Cached;
	}
	if (SelectionSearchCooldown > 0.f)
	{
		return nullptr;
	}
	SelectionSearchCooldown = MRInputBridge_SelectionSearchInterval;
	if (AActor* Owner = GetOwner())
	{
		Selection = Owner->FindComponentByClass<UMemoryRoomSelectionComponent>();
	}
	if (!Selection.IsValid() && !bLoggedMissingSelection)
	{
		bLoggedMissingSelection = true;
		UE_LOG(LogMemoryRoom, Warning, TEXT("MemoryRoom input bridge: %s has no MemoryRoomSelectionComponent; select, grab, move, turn and scroll go nowhere until it appears."), *GetNameSafe(GetOwner()));
	}
	return Selection.Get();
}

AMemoryRoomManager* UMemoryRoomInputBridge::ResolveManager()
{
	if (!Manager.IsValid() && GetWorld())
	{
		for (TActorIterator<AMemoryRoomManager> It(GetWorld()); It; ++It)
		{
			Manager = *It;
			break;
		}
	}
	return Manager.Get();
}

AMemoryRoomMenuActor* UMemoryRoomInputBridge::ResolveMenu()
{
	if (!Menu.IsValid() && GetWorld())
	{
		for (TActorIterator<AMemoryRoomMenuActor> It(GetWorld()); It; ++It)
		{
			Menu = *It;
			break;
		}
	}
	return Menu.Get();
}

void UMemoryRoomInputBridge::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	SelectionSearchCooldown = FMath::Max(0.f, SelectionSearchCooldown - DeltaTime);

	if (!Input)
	{
		return;
	}
	UMemoryRoomSelectionComponent* Sel = ResolveSelection();
	if (!Sel)
	{
		return;
	}

	const FMemoryRoomHandIntent& Left = Input->GetHand(EControllerHand::Left);
	const FMemoryRoomHandIntent& Right = Input->GetHand(EControllerHand::Right);
	TickHand(*Sel, EMemoryRoomHand::Left, Left.bSelectPressed, Left.bGrabPressed, Left.bGrabReleased);
	TickHand(*Sel, EMemoryRoomHand::Right, Right.bSelectPressed, Right.bGrabPressed, Right.bGrabReleased);

	// Move: Triggered -> SetLocomotionMoveInput every frame, Completed -> StopLocomotionMoveInput once.
	const FVector2D Move = Input->GetMove();
	if (!Move.IsZero())
	{
		Sel->SetLocomotionMoveInput(Move);
		bMoveActive = true;
	}
	else if (bMoveActive)
	{
		Sel->StopLocomotionMoveInput();
		bMoveActive = false;
	}

	const float Turn = Input->GetTurn();
	if (FMath::Abs(Turn) > MRInputBridge_AxisThreshold)
	{
		Sel->SetTurnInput(Turn);
		bTurnActive = true;
	}
	else if (bTurnActive)
	{
		Sel->StopTurnInput();
		bTurnActive = false;
	}

	const float Scroll = Input->GetScroll();
	if (FMath::Abs(Scroll) > MRInputBridge_AxisThreshold)
	{
		Sel->AddScrollInput(Scroll);
		bScrollActive = true;
	}
	else if (bScrollActive)
	{
		Sel->StopScrollInput();
		bScrollActive = false;
	}
}

void UMemoryRoomInputBridge::TickHand(UMemoryRoomSelectionComponent& Sel, EMemoryRoomHand Hand, bool bSelectPressed, bool bGrabPressed, bool bGrabReleased)
{
	if (bSelectPressed)
	{
		Sel.ActivateHoveredPhoto(Hand);
	}
	if (bGrabPressed)
	{
		Sel.GrabHoveredPhoto(Hand);
	}
	if (bGrabReleased)
	{
		Sel.ReleaseGrabbedPhoto(Hand);
	}
}

void UMemoryRoomInputBridge::HandleMenu()
{
	if (AMemoryRoomMenuActor* MenuActor = ResolveMenu())
	{
		MenuActor->ToggleMenu();
	}
	else if (AMemoryRoomManager* M = ResolveManager())
	{
		// No menu in the world yet: the manager's toggle spawns one.
		M->ToggleMemoryRoomMenu();
	}
}

void UMemoryRoomInputBridge::HandleBack()
{
	UMemoryRoomSelectionComponent* Sel = ResolveSelection();
	if (!Sel)
	{
		return;
	}
	if (Sel->IsPanoramaOpen())
	{
		Sel->ClosePanorama();
		return;
	}
	// A held photo goes back through ActivateHoveredPhoto's trigger-while-holding path. Only the hand
	// that drives the grab acts there (the other returns untouched), so ask each holding hand in turn;
	// once one has sent it back, the other no longer holds anything.
	if (Sel->GetGrabbedPhoto(EMemoryRoomHand::Right))
	{
		Sel->ActivateHoveredPhoto(EMemoryRoomHand::Right);
	}
	if (Sel->GetGrabbedPhoto(EMemoryRoomHand::Left))
	{
		Sel->ActivateHoveredPhoto(EMemoryRoomHand::Left);
	}
}

void UMemoryRoomInputBridge::HandleFloat()
{
	if (AMemoryRoomManager* M = ResolveManager())
	{
		M->ToggleFloat();
	}
}
