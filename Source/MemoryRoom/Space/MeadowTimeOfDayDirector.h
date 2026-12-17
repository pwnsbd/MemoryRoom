// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MeadowTimeOfDayDirector.generated.h"

/** One time-of-day view: a baked lighting sublevel and the hour it starts at. */
USTRUCT(BlueprintType)
struct MEMORYROOM_API FMeadowTimeOfDayView
{
	GENERATED_BODY()

	// Short name of the view, e.g. "Evening".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Meadow")
	FName ViewName;

	// Package short name of the lighting scenario sublevel, e.g. "Meadow_Evening".
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Meadow")
	FName LevelName;

	// Local hour (0 to 24) this view starts at. It lasts until the next view's start.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Meadow", meta = (ClampMin = "0.0", ClampMax = "24.0"))
	float StartHour = 0.0f;
};

/**
 * Placed in the Meadow map. On BeginPlay it reads the device's local clock, picks one of the
 * baked time-of-day views and loads that lighting scenario sublevel. Exactly one is loaded.
 */
UCLASS(Blueprintable, ClassGroup = "Memory Room")
class MEMORYROOM_API AMeadowTimeOfDayDirector : public AActor
{
	GENERATED_BODY()

public:
	AMeadowTimeOfDayDirector();

	// The views, in any order. Filled with Morning / Day / Evening / Night by default.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meadow|Time Of Day")
	TArray<FMeadowTimeOfDayView> Views;

	// When set, this view is used instead of the clock (for testing).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meadow|Time Of Day")
	FName ForcedView;

	// Used when the picked view has no level name.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meadow|Time Of Day")
	FName FallbackView = FName(TEXT("Evening"));

	// Name of the view whose StartHour is the latest one at or before Hour. Before every start,
	// it is the view with the latest start (wraps past midnight). Hour is wrapped into [0, 24).
	// Returns NAME_None for an empty array.
	UFUNCTION(BlueprintCallable, Category = "Meadow|Time Of Day")
	static FName PickView(float Hour, const TArray<FMeadowTimeOfDayView>& InViews);

protected:
	virtual void BeginPlay() override;
};
