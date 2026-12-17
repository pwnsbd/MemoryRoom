// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "MemoryRoomSpaceSaveGame.generated.h"

/** Which space Memory Room opens in, and whether the hallway moves in Still mode. */
UCLASS()
class MEMORYROOM_API UMemoryRoomSpaceSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* SlotName() { return TEXT("MemoryRoomSpace"); }

	// EMemoryRoomSpace stored as its number, so a renamed enum never breaks an old save.
	UPROPERTY()
	uint8 LastSpace = 0;

	UPROPERTY()
	bool bStillMode = false;
};
