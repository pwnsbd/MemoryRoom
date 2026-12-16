# Contract: meadow-music

Quiet background-music playlist plus a persisted "Music" volume row in the settings menu.
Requested by Pawan (voice, 2026-12-16): minimal, in the background, with a volume setting.

## Inputs (UMemoryRoomMusicPlayer, owned by AMemoryRoomManager)
- `UPROPERTY(EditAnywhere, Category="Audio|Music") TArray<TSoftObjectPtr<USoundBase>> MusicPlaylist`
  defaults: `/Game/Audio/Music/Music_MeadowBreeze`, `/Game/Audio/Music/Music_Meadow`, `/Game/Audio/Music/Music_MemoryForTwo`
  (the assets do not exist yet; they are imported later).
- `MusicMixLevel` float, default 0.35: how loud music sits under the ambient bed at 100% user volume.
- `MusicFadeSeconds` default 6.
- `MusicGapSecondsMin` / `MusicGapSecondsMax` default 20 / 45.
- `bShuffleMusic` default false.

## Behaviour
- On manager BeginPlay (after settings load) start track 0 with `FadeIn(MusicFadeSeconds)` on a 2D,
  non-spatialised `UAudioComponent` owned by the music player (not auto-destroyed).
- `FadeOut` starts `MusicFadeSeconds` before the track ends. When it finishes, wait a random gap in
  [Min, Max] (FTimerHandle), then play the next track. Wrap around forever.
- Missing or unloadable entries are skipped with one `UE_LOG` Warning each. An empty or all-missing
  playlist plays nothing and never loops tightly.

## User setting
- New `EMemoryRoomUserSetting::Music`, label "Music", values Off, 10%..100% in 10% steps, default 50%.
- Effective volume = `MusicMixLevel` * user fraction. Changing it adjusts the playing component live
  (`AdjustVolume` over ~0.5 s). Off silences but keeps the loop state; setting it back on is audible again.
- The row lives on the Comfort tab, after Thumbnail Quality.
- Persisted as float `MusicVolume` (default 0.5) in `UMemoryRoomQualitySaveGame`; an old save loads as 0.5.

## Out of scope
Ambient loop behaviour, menu visuals/layout beyond the new row, importing audio assets, SoundClass/SoundMix.

## Errors
Missing asset: one warning per entry, entry skipped. No playable entry: nothing plays, no timers kept.

## Perf
No per-tick work; timers only.

## Done-check
MemoryRoomEditor Win64 Development builds ("Result: Succeeded", no warnings from MemoryRoom sources).
Not verifiable without a headset: audibility, fade feel, loudness balance.
