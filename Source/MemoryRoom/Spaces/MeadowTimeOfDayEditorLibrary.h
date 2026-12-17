// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MeadowTimeOfDayEditorLibrary.generated.h"

class ULevelStreaming;

/** Editor-only helpers for setting up the Meadow lighting scenarios (Python cannot set the flag). */
UCLASS()
class MEMORYROOM_API UMeadowTimeOfDayEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Marks the streaming level's loaded level as a lighting scenario (or not). Works in editor
	// builds only; returns false when the level is not loaded or outside the editor.
	UFUNCTION(BlueprintCallable, Category = "Meadow|Editor")
	static bool SetStreamingLevelLightingScenario(ULevelStreaming* StreamingLevel, bool bIsLightingScenario);

	// True when the streaming level's loaded level is a lighting scenario.
	UFUNCTION(BlueprintCallable, Category = "Meadow|Editor")
	static bool IsStreamingLevelLightingScenario(ULevelStreaming* StreamingLevel);
};
