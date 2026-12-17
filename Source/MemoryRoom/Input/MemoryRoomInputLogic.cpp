// Fill out your copyright notice in the Description page of Project Settings.

#include "Input/MemoryRoomInputLogic.h"

void FMRButtonEdge::Tick(bool bInDown)
{
	bPressed = bInDown && !bDown;
	bReleased = !bInDown && bDown;
	bDown = bInDown;
}

bool FMRPressFold::Tick(bool bDown, float DeltaSeconds)
{
	if (bDown)
	{
		UpSeconds = 0.f;
		if (bArmed)
		{
			bArmed = false;
			return true;
		}
		return false;
	}

	UpSeconds += FMath::Max(DeltaSeconds, 0.f);
	if (!bArmed && UpSeconds >= MinUpSeconds)
	{
		bArmed = true;
	}
	return false;
}

void FMRPressFold::Reset()
{
	bArmed = true;
	UpSeconds = 0.f;
}

EMemoryRoomPointerSource MRInput_ChooseSource(bool bHandTracked, bool bControllerTracked)
{
	if (bHandTracked)
	{
		return EMemoryRoomPointerSource::Hand;
	}
	if (bControllerTracked)
	{
		return EMemoryRoomPointerSource::Controller;
	}
	return EMemoryRoomPointerSource::None;
}
