// Fill out your copyright notice in the Description page of Project Settings.

#include "Spaces/MeadowTimeOfDayDirector.h"

#include "Components/SceneComponent.h"
#include "Engine/LatentActionManager.h"
#include "Engine/LevelStreaming.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"

DEFINE_LOG_CATEGORY_STATIC(LogMeadowTimeOfDay, Log, All);

namespace
{
	const FMeadowTimeOfDayView* MeadowTodFindView(const TArray<FMeadowTimeOfDayView>& Views, FName ViewName)
	{
		if (ViewName.IsNone())
		{
			return nullptr;
		}
		return Views.FindByPredicate([ViewName](const FMeadowTimeOfDayView& V) { return V.ViewName == ViewName; });
	}
}

AMeadowTimeOfDayDirector::AMeadowTimeOfDayDirector()
{
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	auto MakeView = [](const TCHAR* Name, const TCHAR* Level, float Start)
	{
		FMeadowTimeOfDayView V;
		V.ViewName = FName(Name);
		V.LevelName = FName(Level);
		V.StartHour = Start;
		return V;
	};
	Views.Add(MakeView(TEXT("Morning"), TEXT("Meadow_Morning"), 6.0f));
	Views.Add(MakeView(TEXT("Day"), TEXT("Meadow_Day"), 10.0f));
	Views.Add(MakeView(TEXT("Evening"), TEXT("Meadow_Evening"), 15.5f));
	Views.Add(MakeView(TEXT("Night"), TEXT("Meadow_Night"), 20.0f));
}

FName AMeadowTimeOfDayDirector::PickView(float Hour, const TArray<FMeadowTimeOfDayView>& InViews)
{
	if (InViews.IsEmpty())
	{
		return NAME_None;
	}

	// Wrap into [0, 24).
	Hour = FMath::Fmod(Hour, 24.0f);
	if (Hour < 0.0f)
	{
		Hour += 24.0f;
	}
	if (Hour >= 24.0f)
	{
		Hour = 0.0f;
	}

	const FMeadowTimeOfDayView* Latest = nullptr;       // latest start overall (wrap case)
	const FMeadowTimeOfDayView* LatestBefore = nullptr; // latest start <= Hour
	for (const FMeadowTimeOfDayView& V : InViews)
	{
		if (!Latest || V.StartHour > Latest->StartHour)
		{
			Latest = &V;
		}
		if (V.StartHour <= Hour && (!LatestBefore || V.StartHour > LatestBefore->StartHour))
		{
			LatestBefore = &V;
		}
	}
	return (LatestBefore ? LatestBefore : Latest)->ViewName;
}

void AMeadowTimeOfDayDirector::BeginPlay()
{
	Super::BeginPlay();

	if (Views.IsEmpty())
	{
		UE_LOG(LogMeadowTimeOfDay, Error, TEXT("No views set; loading no time-of-day sublevel."));
		return;
	}

	const FDateTime Now = FDateTime::Now();
	const float Hour = Now.GetHour() + Now.GetMinute() / 60.0f + Now.GetSecond() / 3600.0f;

	FName Picked = NAME_None;
	const TCHAR* Why = TEXT("clock");
	if (!ForcedView.IsNone())
	{
		if (MeadowTodFindView(Views, ForcedView))
		{
			Picked = ForcedView;
			Why = TEXT("forced");
		}
		else
		{
			UE_LOG(LogMeadowTimeOfDay, Warning, TEXT("ForcedView '%s' is not in Views; using the clock."), *ForcedView.ToString());
		}
	}
	if (Picked.IsNone())
	{
		Picked = PickView(Hour, Views);
	}

	const FMeadowTimeOfDayView* View = MeadowTodFindView(Views, Picked);
	if (!View || View->LevelName.IsNone())
	{
		const FMeadowTimeOfDayView* Fallback = MeadowTodFindView(Views, FallbackView);
		if (Fallback && !Fallback->LevelName.IsNone())
		{
			UE_LOG(LogMeadowTimeOfDay, Warning, TEXT("View '%s' has no level; falling back to '%s'."), *Picked.ToString(), *FallbackView.ToString());
			View = Fallback;
		}
		else
		{
			UE_LOG(LogMeadowTimeOfDay, Error, TEXT("View '%s' has no level and there is no usable fallback; loading nothing."), *Picked.ToString());
			return;
		}
	}

	UE_LOG(LogMeadowTimeOfDay, Log, TEXT("Chose view '%s' (%s, local hour %.2f); loading '%s'."),
		*View->ViewName.ToString(), Why, Hour, *View->LevelName.ToString());

	CurrentView = View->ViewName;
	bFollowingClock = FCString::Strcmp(Why, TEXT("clock")) == 0;
	UGameplayStatics::LoadStreamLevel(this, View->LevelName, true, true, FLatentActionInfo());
}

FName AMeadowTimeOfDayDirector::GetClockView() const
{
	const FDateTime Now = FDateTime::Now();
	return PickView(Now.GetHour() + Now.GetMinute() / 60.0f + Now.GetSecond() / 3600.0f, Views);
}

bool AMeadowTimeOfDayDirector::SetView(FName ViewName)
{
	const bool bClock = ViewName.IsNone();
	const FMeadowTimeOfDayView* View = MeadowTodFindView(Views, bClock ? GetClockView() : ViewName);
	if (!View || View->LevelName.IsNone())
	{
		UE_LOG(LogMeadowTimeOfDay, Warning, TEXT("SetView: '%s' is not a view with a level."), *ViewName.ToString());
		return false;
	}

	// Only one lighting scenario may show at a time, so every other view's level goes first.
	for (const FMeadowTimeOfDayView& Other : Views)
	{
		if (Other.LevelName.IsNone() || Other.LevelName == View->LevelName)
		{
			continue;
		}
		if (ULevelStreaming* Old = UGameplayStatics::GetStreamingLevel(this, Other.LevelName))
		{
			Old->SetShouldBeVisible(false);
			Old->SetShouldBeLoaded(false);
		}
	}

	ULevelStreaming* New = UGameplayStatics::GetStreamingLevel(this, View->LevelName);
	if (!New)
	{
		UE_LOG(LogMeadowTimeOfDay, Error, TEXT("SetView: no streaming level named '%s'."), *View->LevelName.ToString());
		return false;
	}
	New->SetShouldBeLoaded(true);
	New->SetShouldBeVisible(true);

	CurrentView = View->ViewName;
	bFollowingClock = bClock;
	UE_LOG(LogMeadowTimeOfDay, Log, TEXT("Switched to view '%s' (%s)."), *CurrentView.ToString(), bClock ? TEXT("clock") : TEXT("chosen"));
	return true;
}

void AMeadowTimeOfDayDirector::CycleView(int32 Direction)
{
	// Slot 0 is Auto; the rest are the views by start hour.
	TArray<FName> Order;
	Order.Add(NAME_None);
	TArray<FMeadowTimeOfDayView> Sorted = Views;
	Sorted.Sort([](const FMeadowTimeOfDayView& A, const FMeadowTimeOfDayView& B) { return A.StartHour < B.StartHour; });
	for (const FMeadowTimeOfDayView& V : Sorted)
	{
		if (!V.ViewName.IsNone() && !V.LevelName.IsNone())
		{
			Order.Add(V.ViewName);
		}
	}

	const int32 Current = bFollowingClock ? 0 : FMath::Max(Order.IndexOfByKey(CurrentView), 0);
	const int32 Step = Direction < 0 ? -1 : 1;
	SetView(Order[(Current + Step + Order.Num()) % Order.Num()]);
}

FString AMeadowTimeOfDayDirector::GetViewDisplayName() const
{
	const FString Name = CurrentView.IsNone() ? FString(TEXT("-")) : CurrentView.ToString();
	return bFollowingClock ? FString::Printf(TEXT("Auto (%s)"), *Name) : Name;
}
