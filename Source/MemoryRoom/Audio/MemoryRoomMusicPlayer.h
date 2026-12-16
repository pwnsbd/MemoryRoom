#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "TimerManager.h"
#include "UObject/SoftObjectPtr.h"
#include "MemoryRoomMusicPlayer.generated.h"

class UAudioComponent;
class USoundBase;

// Quiet background-music playlist: plays one track at a time with a long fade in and out, waits a
// random silence between tracks, and loops the list forever. Timer-driven only (no tick). Sits
// under the theme's ambient bed; the user's "Music" setting scales it live.
UCLASS(ClassGroup = (Audio), meta = (BlueprintSpawnableComponent))
class MEMORYROOM_API UMemoryRoomMusicPlayer : public UActorComponent
{
	GENERATED_BODY()

public:
	UMemoryRoomMusicPlayer();

	// Tracks in play order. Entries that are missing or fail to load are skipped with a warning.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Music")
	TArray<TSoftObjectPtr<USoundBase>> MusicPlaylist;

	// How loud music sits under the ambient bed at 100% user volume.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Music", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MusicMixLevel = 0.35f;

	// Fade in at the start of a track and fade out at its end.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Music", meta = (ClampMin = "0.0"))
	float MusicFadeSeconds = 6.0f;

	// Random silence between one track finishing and the next starting.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Music", meta = (ClampMin = "0.0"))
	float MusicGapSecondsMin = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Music", meta = (ClampMin = "0.0"))
	float MusicGapSecondsMax = 45.0f;

	// False plays the list in order; true picks a random other track each time.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio|Music")
	bool bShuffleMusic = false;

	// Begins the playlist from track 0 (no-op if already started).
	void StartPlaylist();

	// The user's Music setting as a 0..1 fraction (0 = Off). Applied live to the playing track.
	void SetUserVolume(float Fraction);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void PlayNextTrack();
	void BeginFadeOut();
	void HandleTrackFinished(UAudioComponent* Finished);
	float GetTargetVolume() const;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicAudioComponent;

	// Index of the track to try next, and the one currently playing (INDEX_NONE if none).
	int32 NextTrackIndex = 0;
	int32 CurrentTrackIndex = INDEX_NONE;
	float UserFraction = 0.5f;
	bool bStarted = false;
	bool bTrackPlaying = false;

	// Entries already warned about, so a bad entry logs once rather than every lap.
	TSet<int32> WarnedEntries;

	FTimerHandle FadeOutTimer;
	FTimerHandle GapTimer;
};
