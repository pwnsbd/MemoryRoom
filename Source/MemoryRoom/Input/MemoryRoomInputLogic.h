// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

// Pure input logic for UMemoryRoomInputComponent (contracts/one-system-input.md). No engine tick, no world:
// tests drive these with made-up button states and frame times. Nothing here allocates.

#include "CoreMinimal.h"
#include "Shared/MemoryRoomOvernightTypes.h"

/** Down state plus one-frame Pressed/Released edges for one button. */
struct MEMORYROOM_API FMRButtonEdge
{
	bool bDown = false;
	bool bPressed = false;
	bool bReleased = false;

	/** Call once per frame with the raw button state. Pressed/Released are true for exactly that one Tick. */
	void Tick(bool bInDown);
};

/**
 * Folds a held button (or one the engine reports as repeating every frame) into one event per physical press.
 * Fires on the rising edge; re-arms only after the button has been up for at least MinUpSeconds.
 */
struct MEMORYROOM_API FMRPressFold
{
	float MinUpSeconds = 0.08f;

	/** Returns true on the one frame a new press is accepted. */
	bool Tick(bool bDown, float DeltaSeconds);

	void Reset();

private:
	bool bArmed = true;
	float UpSeconds = 0.f;
};

/** Hand beats Controller beats None. */
MEMORYROOM_API EMemoryRoomPointerSource MRInput_ChooseSource(bool bHandTracked, bool bControllerTracked);
