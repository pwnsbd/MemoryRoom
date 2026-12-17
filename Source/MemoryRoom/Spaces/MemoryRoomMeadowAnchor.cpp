// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MemoryRoomMeadowAnchor.h"

#include "Components/ArrowComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "MemoryRoom.h"

AMemoryRoomMeadowAnchor::AMemoryRoomMeadowAnchor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

#if WITH_EDITORONLY_DATA
	FacingArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	if (FacingArrow)
	{
		FacingArrow->SetupAttachment(Root);
		FacingArrow->ArrowSize = 2.0f;
		FacingArrow->bIsScreenSizeScaled = true;
		FacingArrow->SetRelativeLocation(FVector(0.0f, 0.0f, 20.0f));
	}
#endif
}

AMemoryRoomMeadowAnchor* AMemoryRoomMeadowAnchor::Find(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	AMemoryRoomMeadowAnchor* First = nullptr;
	int32 Count = 0;
	for (TActorIterator<AMemoryRoomMeadowAnchor> It(World); It; ++It)
	{
		if (!First)
		{
			First = *It;
		}
		++Count;
	}
	if (Count > 1)
	{
		UE_LOG(LogMemoryRoom, Warning, TEXT("%d meadow anchors in the level; using %s."), Count, *GetNameSafe(First));
	}
	return First;
}
