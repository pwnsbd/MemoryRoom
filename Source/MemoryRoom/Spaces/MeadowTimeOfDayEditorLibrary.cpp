// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MeadowTimeOfDayEditorLibrary.h"

#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"

bool UMeadowTimeOfDayEditorLibrary::SetStreamingLevelLightingScenario(ULevelStreaming* StreamingLevel, bool bIsLightingScenario)
{
#if WITH_EDITOR
	ULevel* Level = StreamingLevel ? StreamingLevel->GetLoadedLevel() : nullptr;
	if (!Level)
	{
		return false;
	}
	Level->SetLightingScenario(bIsLightingScenario);
	Level->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool UMeadowTimeOfDayEditorLibrary::IsStreamingLevelLightingScenario(ULevelStreaming* StreamingLevel)
{
	const ULevel* Level = StreamingLevel ? StreamingLevel->GetLoadedLevel() : nullptr;
	return Level && Level->bIsLightingScenario;
}
