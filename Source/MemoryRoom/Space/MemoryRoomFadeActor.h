// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MemoryRoomFadeActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;

/**
 * A dark-paper card held just in front of the eyes, faded in and out to hide a space switch.
 *
 * The usual camera fade is drawn in post-processing, which this project turns off on Quest
 * (r.MobileHDR=False), so it would show on PC and do nothing in the headset. A translucent
 * card riding on the camera works on both.
 */
UCLASS(NotBlueprintable, Transient)
class MEMORYROOM_API AMemoryRoomFadeActor : public AActor
{
	GENERATED_BODY()

public:
	AMemoryRoomFadeActor();

	virtual void Tick(float DeltaSeconds) override;

	// 0 = clear, 1 = fully dark.
	void SetFadeAmount(float Amount);

	// Dark paper rather than black: closer to the room's own colours, so the dip feels like a
	// blink instead of a cut.
	FLinearColor FadeColor = FLinearColor(0.045f, 0.040f, 0.034f, 1.0f);

	// How far in front of the eyes the card rides. Nearer than any photo can come.
	float DistanceCm = 12.0f;

protected:
	virtual void BeginPlay() override;

private:
	void FollowView();

	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Fade")
	TObjectPtr<UStaticMeshComponent> FrontCard;

	// A second card facing the other way, so the fade still shows if the base material
	// turns out to be one-sided.
	UPROPERTY(VisibleAnywhere, Category = "Memory Room|Fade")
	TObjectPtr<UStaticMeshComponent> BackCard;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FadeTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FadeMaterial;

	float CurrentAmount = 0.0f;
};
