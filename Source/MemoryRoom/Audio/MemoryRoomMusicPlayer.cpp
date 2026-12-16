#include "Audio/MemoryRoomMusicPlayer.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogMemoryRoomMusic, Log, All);

namespace
{
	// Seconds the volume takes to follow a change of the user's Music setting.
	constexpr float MusicPlayer_VolumeAdjustSeconds = 0.5f;
	// Floor on the gap between tracks so a track that ends instantly can never loop tightly.
	constexpr float MusicPlayer_MinGapFloorSeconds = 1.0f;
	// A track must be at least this long (seconds) for a fade-out to be scheduled inside it.
	constexpr float MusicPlayer_MinTrackSeconds = 0.5f;
}

UMemoryRoomMusicPlayer::UMemoryRoomMusicPlayer()
{
	PrimaryComponentTick.bCanEverTick = false;

	MusicPlaylist = {
		TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Music_MeadowBreeze.Music_MeadowBreeze"))),
		TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Music_Meadow.Music_Meadow"))),
		TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Music_MemoryForTwo.Music_MemoryForTwo"))) };
}

void UMemoryRoomMusicPlayer::StartPlaylist()
{
	if (bStarted)
	{
		return;
	}
	bStarted = true;
	NextTrackIndex = 0;
	PlayNextTrack();
}

void UMemoryRoomMusicPlayer::SetUserVolume(float Fraction)
{
	UserFraction = FMath::Clamp(Fraction, 0.0f, 1.0f);
	// Off just drops the volume to 0; the track and the schedule keep running underneath so
	// turning it back on is audible straight away.
	if (MusicAudioComponent && bTrackPlaying)
	{
		MusicAudioComponent->AdjustVolume(MusicPlayer_VolumeAdjustSeconds, GetTargetVolume());
	}
}

float UMemoryRoomMusicPlayer::GetTargetVolume() const
{
	return FMath::Max(MusicMixLevel, 0.0f) * UserFraction;
}

void UMemoryRoomMusicPlayer::PlayNextTrack()
{
	UWorld* World = GetWorld();
	const int32 Num = MusicPlaylist.Num();
	if (!World || Num == 0)
	{
		return;
	}

	int32 Start = NextTrackIndex % Num;
	if (bShuffleMusic && Num > 1)
	{
		Start = FMath::RandRange(0, Num - 1);
		if (Start == CurrentTrackIndex)
		{
			Start = (Start + 1) % Num;
		}
	}

	// Walk the list from Start until something loads; at most one lap, so a list with no
	// playable entry ends here instead of looping.
	for (int32 Attempt = 0; Attempt < Num; ++Attempt)
	{
		const int32 Index = (Start + Attempt) % Num;
		USoundBase* Sound = MusicPlaylist[Index].LoadSynchronous();
		const TCHAR* Problem = nullptr;
		if (!Sound)
		{
			Problem = TEXT("could not be loaded");
		}
		else if (Sound->IsLooping())
		{
			Problem = TEXT("is a looping asset with no fixed length (turn Looping off)");
		}
		else if (Sound->GetDuration() < MusicPlayer_MinTrackSeconds)
		{
			Problem = TEXT("is too short to play");
		}
		if (Problem)
		{
			if (!WarnedEntries.Contains(Index))
			{
				WarnedEntries.Add(Index);
				UE_LOG(LogMemoryRoomMusic, Warning, TEXT("Music playlist entry %d (%s) %s; skipping it."),
					Index, *MusicPlaylist[Index].ToString(), Problem);
			}
			continue;
		}

		if (!MusicAudioComponent)
		{
			// One persistent 2D component, reused for every track (not auto-destroyed).
			MusicAudioComponent = UGameplayStatics::CreateSound2D(
				World, Sound, 1.0f, 1.0f, 0.0f, nullptr, /*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ false);
			if (!MusicAudioComponent)
			{
				return;
			}
			// Keep playing (silently) at volume 0 so Off does not stop the track.
			MusicAudioComponent->bAlwaysPlay = true;
			MusicAudioComponent->OnAudioFinishedNative.AddUObject(this, &UMemoryRoomMusicPlayer::HandleTrackFinished);
		}
		else
		{
			MusicAudioComponent->SetSound(Sound);
		}

		const float Duration = Sound->GetDuration();
		const float Fade = FMath::Clamp(MusicFadeSeconds, 0.0f, Duration * 0.5f);
		CurrentTrackIndex = Index;
		NextTrackIndex = (Index + 1) % Num;
		bTrackPlaying = true;
		MusicAudioComponent->FadeIn(Fade, GetTargetVolume());

		World->GetTimerManager().SetTimer(FadeOutTimer, this, &UMemoryRoomMusicPlayer::BeginFadeOut,
			FMath::Max(Duration - Fade, MusicPlayer_MinTrackSeconds * 0.5f), false);
		return;
	}
}

void UMemoryRoomMusicPlayer::BeginFadeOut()
{
	if (MusicAudioComponent && bTrackPlaying)
	{
		const USoundBase* Sound = MusicAudioComponent->Sound;
		const float Fade = Sound ? FMath::Clamp(MusicFadeSeconds, 0.0f, Sound->GetDuration() * 0.5f) : MusicFadeSeconds;
		MusicAudioComponent->FadeOut(Fade, 0.0f);
	}
}

void UMemoryRoomMusicPlayer::HandleTrackFinished(UAudioComponent* Finished)
{
	if (Finished != MusicAudioComponent || !bTrackPlaying)
	{
		return;
	}
	bTrackPlaying = false;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FTimerManager& Timers = World->GetTimerManager();
	Timers.ClearTimer(FadeOutTimer);

	const float GapMin = FMath::Max(MusicGapSecondsMin, MusicPlayer_MinGapFloorSeconds);
	const float GapMax = FMath::Max(MusicGapSecondsMax, GapMin);
	Timers.SetTimer(GapTimer, this, &UMemoryRoomMusicPlayer::PlayNextTrack, FMath::FRandRange(GapMin, GapMax), false);
}

void UMemoryRoomMusicPlayer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeOutTimer);
		World->GetTimerManager().ClearTimer(GapTimer);
	}
	if (MusicAudioComponent)
	{
		MusicAudioComponent->OnAudioFinishedNative.RemoveAll(this);
		MusicAudioComponent->Stop();
		MusicAudioComponent = nullptr;
	}
	bTrackPlaying = false;
	bStarted = false;
	Super::EndPlay(EndPlayReason);
}
