# MemoryRoom: Sound and Haptics Design (Sound Designer voice)

Status: first version, overnight. Everything here is synthesised by script (Python 3.12, numpy 2.4, scipy 1.18 confirmed available). No third-party audio.

## 0. What exists today (read-only survey)

Content/Audio: `Ambient_carloscarty__celestial.uasset`, `Music/Music_Meadow`, `Music/Music_MeadowBreeze`, `Music/Music_MemoryForTwo` (music playlist; names only, not opened).

Source hooks already in place:
- `AMemoryRoomManager.cpp:1666-1688` `ApplyAmbientAudio` spawns the theme's AmbientLoop with SpawnSound2D; `PlayThemeCue` plays a cue 2D or at a location (PlaySound2D / PlaySoundAtLocation).
- `MemoryRoomThemeAsset.h:33-54` slots: `AmbientLoop`, `ScrollWhoosh`, `HoverChime`, `GrabTone` (overrides on the manager at `AMemoryRoomManager.h:368-377`). So the cue slots exist; we mostly need new WAVs and more slots.
- Haptics: `MemoryRoomMenuActor.cpp:1151-1155` (PressHapticEffect, right hand), `MemoryRoomSkyButtonActor.cpp:511-517` (PressHapticEffect, left hand), `WristDialActor.cpp:551-567` PulseHaptics via SetHapticsByValue(0.6 amp, 0.35 freq) with a timer reset. The wrist dial is being removed, so its haptic goes with it.

Gap: no per-event cue slots for photos (hover, pickup, settle, return, throw, pull-back), pages, album, loading, error. Haptics are only on menu and sky button presses.

## 1. Palette principles, loudness, spatialisation

1. Material, not musical. Every sound is a physical gesture: paper, glass, wood, felt, air. No synth beeps, no pitched "game" blips except the one first-run chime, which is a soft glass tone.
2. Quiet and short. Most events are 60-400 ms, peak below -12 dBFS, with soft attacks (3-12 ms) except true clicks. Silence is part of the design: hover is almost nothing.
3. One family of materials per space (paper and felt for photos, glass for UI/menu, air for transitions), tuned to one reference pitch (A3 = 220 Hz family) so overlaps never clash.
4. Never repeat identically: every one-shot ships 2-3 variants; engine adds pitch random +-3% and volume random +-1.5 dB.
5. Sound confirms touch, haptics confirm contact. Haptic and sound start within 10 ms of each other; haptic is shorter than the sound.

Loudness targets (integrated LUFS, measured on the one-shot's active length; peak is sample peak):

| Category | LUFS-I | Peak dBFS |
|---|---|---|
| Photo handling (pickup, settle, return, hover) | -34 to -30 | -14 |
| Page flips | -30 | -12 |
| UI / glass (pinch click, menu touch, chimes) | -32 | -14 |
| Transitions (whoosh, loading shimmer) | -28 | -10 |
| Error / none-found | -32 | -14 |
| Ambience beds | -42 to -38 (Album Room fire -40, Meadow -40) | -20 |
| Music (existing) | leave; duck 3 dB during first-run chime only | n/a |

Rationale: Quest 3 speakers and headphones hit comfortable level around -30 LUFS for foreground detail; ambience sits 8-10 dB under it so the room feels quiet and sounds feel precise.

Spatialisation rule:
- 3D at the object (spatialised, HRTF/Oculus Spatializer, attenuation below): photo hover, pickup, settle, return, throw, pull-back, page flip (at the book), fire crackle (at the fireplace), glass clink (at the glass), loading shimmer (at the vine/folder point).
- 2D (head-locked, centered): pinch click, menu touch (menu is at hand-distance, 2D reads cleaner and avoids Doppler-like drift), first-run chime, error, space-transition whoosh, music, room tone, Meadow bed.
- Wide beds (wind on glass, Meadow wind): 2D stereo with a slow stereo width, or 3D at a window actor with big inner radius. Recommend 2D stereo for Meadow and 3D at the window for the Album Room.

## 2. Event table

Global synthesis conventions for the script (`tools/audio/synth.py`, one function per sound, all return float32 mono/stereo, then normalise to the target peak, apply 2 ms fade-in/out minimum, write 48 kHz 16-bit with TPDF dither):
- `pink(n)`: white noise through a -3 dB/oct filter (Voss or FFT shaping). `brown(n)`: integrated white, high-passed at 20 Hz.
- `bp(x, lo, hi)`: 2nd-order Butterworth band-pass via scipy.signal.sosfilt. `lp`/`hp` likewise (2nd order unless stated).
- Envelopes: A (attack ms), D (exponential decay time constant ms, i.e. exp(-t/tau)); "hann" means raised-cosine window over the length.
- `modal(freqs, amps, decays_ms)`: sum of exponentially decaying sines, used for glass and wood.
- All seeds fixed per variant so output is reproducible.
- Haptic columns: amp 0-1, freq Hz (Quest: Touch Pro/Touch Plus support amp + frequency; frequency 0.0-1.0 normalised in SetHapticsByValue, mapped here as Hz in the clip and normalised 160 Hz = 0.2, 320 Hz = 0.5, 500 Hz = 1.0), duration ms.

| # | Event | Sound | Len ms | Synthesis recipe | Space | Haptic (amp, Hz, ms) |
|---|---|---|---|---|---|---|
| 1 | Photo hover | Barely there paper breath, a soft "tick" of air when the ray lands on a photo | 90 | pink noise, bp 2.4-5.5 kHz, A 6 ms, D tau 22 ms, hann tail; layer: sine 880 Hz at -34 dB, A 4 ms D 30 ms. Peak -20 dBFS (quietest sound in the app). | 3D at photo | 0.10, 320, 18 |
| 2 | Photo pick up (paper lift) | Photo leaves the surface: a dry slide-lift with a tiny flutter | 320 | Layer A: pink noise bp 1.2-6 kHz, amplitude env rises A 40 ms to peak then D tau 120 ms, bp centre sweeps 1.8 k to 4.2 kHz over 200 ms (lift). Layer B (flutter): noise bp 700-2000 Hz amplitude-modulated by 24 Hz sine depth 0.5, env D tau 90 ms, delayed 30 ms. Layer C (card thump): brown noise lp 300 Hz, A 3 ms, D 35 ms at -18 dB. Stereo-decorrelate not needed (mono). | 3D at photo | 0.30 ramp 0.10 to 0.35 over 120 ms, 180 to 280 Hz sweep, 140 ms |
| 3 | Photo settle / place | Felt-soft land of paper on wood: a tiny pad, a settle slide | 260 | Layer A: modal wood, freqs 168, 331, 612 Hz amps 1, 0.5, 0.25, decays 55, 40, 28 ms, excited by 2 ms noise burst lp 1.5 kHz. Layer B: pink bp 2-5 kHz, A 2 ms D tau 30 ms at -12 dB (paper slap). Layer C: noise bp 1-3 kHz, A 30 ms D tau 90 ms, delay 40 ms at -20 dB (paper settling slide). | 3D at photo | 0.45, 180, 35 (single soft thud) |
| 4 | Photo return to vine / album | Gentle slide-in then soft tuck | 380 | Settle recipe (#3) but A: pitch ratio 0.9 (lower), plus a descending tonal-less "swish" in front: pink bp sweeping 4 k to 1.5 kHz over 220 ms, A 60 ms, D tau 100 ms at -8 dB. For vine variant add 3 leaf rustle grains: 25 ms noise bursts bp 3-7 kHz, random times in 60-220 ms, -22 dB. For album variant add a book-page hush (#9 recipe at -18 dB). | 3D at destination | 0.30, 200, 60 ramp-down 0.30 to 0.10 |
| 5 | Throw to enlarge | Rising airy lift, resolves into a soft open (photo grows) | 620 | Layer A: pink noise bp centre sweep 600 Hz to 3.2 kHz (exponential), Q about 1.2, A 120 ms to peak at 260 ms, D tau 160 ms. Layer B: sine 440 Hz glides to 660 Hz over 300 ms with 3rd harmonic -20 dB, env hann, peak -26 dB (a whisper of tone, not melody). Layer C at 300 ms: airy "open" bloom: noise bp 4-9 kHz A 80 ms D tau 150 ms -16 dB. | 3D at photo | 0.35 ramp up 0.1 to 0.5 over 250 ms, 220 to 380 Hz, 300 ms |
| 6 | Pull back (throw back into book) | Mirror of #5, shorter, inward | 420 | Layer A: pink bp sweep 2.8 kHz down to 500 Hz over 300 ms, A 30 ms D tau 100 ms. Layer B: sine 660 to 440 Hz, -28 dB. End with #3 settle at -10 dB delayed 300 ms (it tucks into the book). | 3D at photo | 0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms, then a 25 ms tick 0.35 at 340 ms |
| 7 | Page flip, variation 1 (slow lift) | A slow, careful turn of a heavy-ish page | 520 | Noise grain model: pink noise bp 900-4500 Hz; amplitude envelope = smooth bump (hann, 420 ms) times a slow-varying rustle (low-pass noise at 18 Hz, depth 0.6). Spectral tilt: bp centre rises 1.4 to 3.2 kHz across the first 60% then falls. Add paper "edge release" click at 70% (noise 3 ms, hp 3 kHz, -14 dB). Add soft bed thump at end: brown lp 250 Hz A 3 D 40 ms, -20 dB. | 3D at book | 0.20, 150, 220 amplitude following the rustle envelope; end tick 0.30, 220 Hz, 20 ms |
| 8 | Page flip, variation 2 (quick flick) | Quick, lighter | 320 | As #7 but length 230 ms hann, bp 1.6-6 kHz, rustle depth 0.4, edge release at 55%, no bed thump, overall -3 dB, different seed. | 3D at book | 0.22, 180, 130; end tick 0.25, 260 Hz, 15 ms |
| 9 | Page flip, variation 3 (double page, deeper) | Larger, with more air, for chapter jumps | 640 | As #7 but bp 500-3500 Hz, hann 560 ms, two rustle layers offset 40 ms, add air layer: brown lp 600 Hz hann 500 ms at -16 dB, end bed thump -16 dB. | 3D at book | 0.28, 140, 300; end thud 0.40, 170 Hz, 35 ms |
| 10 | Album open | Leather and paper: cover creak-free lift, soft pages settle | 700 | Layer A: brown lp 400 Hz hann 380 ms at -14 dB (cover mass). Layer B: #7 recipe at -8 dB delayed 120 ms. Layer C: modal wood 150, 290 Hz decays 80, 60 ms, hit at 0 and again at 420 ms (cover rests) at -20 dB. Optional faint leather: noise bp 200-900 Hz amplitude-modulated 11 Hz, -26 dB. | 3D at book | 0.35, 160, 90, then 0.20, 200, 160 |
| 11 | Album close | Closing with a soft pat | 540 | Reverse the envelope structure of #10: page air 0-250 ms (#8 at -10 dB), cover pat at 250 ms: modal wood 142, 275 Hz decays 70, 50 ms at -10 dB, plus brown lp 300 Hz A 3 D 60 ms; tail room-air hush at -30 dB. | 3D at book | 0.50, 150, 40 (pat) |
| 12 | Pinch click | Fine glass-and-air tick, the "Vision Pro tap" | 70 | Layer A: modal glass, freqs 2150, 3420, 5100 Hz, amps 1, 0.5, 0.25, decays 18, 12, 8 ms, excited by 1 ms noise click (hp 1 kHz). Layer B: sine 1200 Hz A 1 ms D 14 ms at -22 dB. Make a down click (above) and an up click (same, 0.7 gain, freqs x0.92) so release is quieter and lower. | 2D | down: 0.35, 400, 12; up: 0.20, 300, 8 |
| 13 | Menu object touch | Glass bead touch when a hand reaches a menu object | 140 | modal glass, 1480, 2210, 3310 Hz amps 1, 0.4, 0.2 decays 70, 40, 25 ms; excitation 2 ms noise bp 1-5 kHz; lp 6 kHz. Add faint sine 740 Hz -30 dB D 80 ms. Pitch the base +-1 semitone per menu item index so rows feel distinct (rows climb by 2 semitones). | 2D | 0.18, 360, 25 |
| 14 | Space transition whoosh | Soft air passing, you are moving elsewhere | 1800 | Stereo. Pink noise bp sweep 250 Hz to 2.2 kHz over first 800 ms then back down to 400 Hz over 1000 ms, Q 0.8, hann envelope, A 500 ms, tail 1000 ms. Decorrelate L/R: same noise, R delayed 7 ms and sweep offset +4%. Add sub body: brown lp 120 Hz hann at -20 dB. No tone. A 3-4 s reverb-like tail is created by convolving with an exponentially decaying noise impulse response (RT60 1.6 s, lp 4 kHz). | 2D | 0.15 ramp 0 to 0.30 to 0, 120 to 200 Hz, 700 (both hands) |
| 15 | Loading-in shimmer (folder's photos arrive) | Light glassy sparkle as photos fade in, gentle | 1400 | 9 grains, each: modal glass partials from a pentatonic set rooted at A5 (880, 990, 1175, 1320, 1760 Hz; one partial + 2.01x partial at -10 dB), grain decay tau 160 ms, A 4 ms, level -30 dB descending to -40 dB. Grain times: quasi-random in 0-900 ms with minimum gap 60 ms (seeded). Add air bed: pink bp 5-10 kHz, hann 1200 ms, -34 dB. Reverb: convolution as #14 with RT60 1.0 s. Variant 2 uses a different seed and a different 9-note subset so repeats do not feel identical. | 3D at the vine/folder point (so the arrival is located); fall back to 2D if source unknown | 0.12 pulses x 4, 360 Hz, 15 ms each, 90 ms gaps (grain-synced) |
| 16 | First-run instruction chime | One soft glass tone that says "listen/look here" | 1600 | modal glass fundamental 880 Hz plus partials 2.76x, 5.40x, 8.93x (bell-like ratios) amps 1, 0.35, 0.15, 0.06, decays 900, 500, 280, 150 ms; A 6 ms; soft tail via reverb conv (RT60 1.8 s) -18 dB wet. Peak -14 dBFS. Duck music 3 dB for 2 s (code). | 2D | 0.15, 440, 50 |
| 17 | Error / none-found | A soft, low, dull knock, not a buzz | 300 | modal wood-felt: 196, 392 Hz, amps 1, 0.3, decays 90, 40 ms, excitation 3 ms noise lp 900 Hz; second knock at 120 ms at -4 dB lower; no high content (lp 1.2 kHz overall). It reads as "no, gently". | 2D | two pulses 0.30, 160, 40 ms each, 100 ms gap |

Existing theme slots map: `HoverChime` = #1 (retire "chime" feel; it becomes the paper breath), `GrabTone` = #2, `ScrollWhoosh` = #14 (shorter variant of it for scrolling: #8-style bp noise 120 ms). New slots needed on the theme asset (flag to the architect): `PhotoPickup`, `PhotoSettle`, `PhotoReturn`, `ThrowEnlarge`, `PullBack`, `PageFlip[3]`, `AlbumOpen`, `AlbumClose`, `PinchDown`, `PinchUp`, `MenuTouch`, `LoadShimmer`, `FirstRunChime`, `ErrorNone`.

## 3. Ambience beds

Seamless loop method for all synthesised beds (script `make_loop(x, xfade_ms)`): generate length N + X samples, then crossfade the final X samples (equal-power) with the first X samples and trim to N; X = 2000 ms for noise beds. For tonal parts use integer-cycle frequencies (frequency x loop seconds is an integer) so the phase wraps exactly. Check: last-sample to first-sample difference below 0.001 and spectrogram has no seam line. Slow modulations (LFOs) must use integer cycles per loop too.

### Meadow (2D stereo, per time of day)
All four share base: pink noise bp 150-4000 Hz at -44 LUFS-ish wind, slow gust LFO (0.07 Hz, depth 0.5, integer cycles in the loop) controlling bp centre 400-1100 Hz and gain +-4 dB. Loop 48 s (4 gust cycles of 12 s).

- Morning: add bird layer: sparse sinusoidal chirps (3.2-5.5 kHz, 80-180 ms, FM glide +-400 Hz, 3 per 10 s at random times, -34 dB), plus dew-fresh high air (noise hp 6 kHz, -48 dB). Wind lower, -42 LUFS.
- Day: fuller wind (-39 LUFS), insect hum: noise bp 3.8-4.4 kHz AM at 55 Hz depth 0.4, -46 dB, stereo-decorrelated; sparse single birds, 1 per 12 s.
- Evening: wind softens, warm (lp 2.5 kHz), crickets begin: 4.6 kHz sine bursts AM 28 Hz, group of 3 pulses, 2-3 voices -40 dB; one distant bird per 20 s.
- Night: wind very low (-45), crickets denser and lower (3.8 kHz, 2 voices layered, -40 dB), campfire (2D at the campfire actor, 3D, see below): reuse Album Room fire recipe at -4 dB (further away); owl-like soft hoot optional (sine 420 Hz with 6 Hz vibrato 0.4 s, once per 40 s, -36 dB; NEEDS HEADSET to decide if cute or intrusive).
- Time-of-day switch: crossfade beds over 3 s (cue manager spawns the new bed, fades the old).

### Album Room
- Fire crackle loop (3D at the fireplace, loop 30 s, mono, attenuation as below): base fire hiss: pink noise bp 600-6000 Hz, slow flicker AM: low-pass noise at 4 Hz depth 0.35, -48 dB. Rumble: brown lp 90 Hz, AM 0.6 Hz depth 0.3, -52 dB. Crackles: 90 events over 30 s, Poisson with minimum gap 80 ms; each = 1-3 ms click (hp 2 kHz noise) into modal ping (freq random 1.4-4.5 kHz, decay 6-25 ms, amp random log -42 to -30 dB) plus 20% chance of a "snap": 40 ms noise burst bp 1-3 kHz at -26 dB. Loop closes by crossfade; ensure no crackle event straddles the seam (place events only in [0, N-X]).
- Random pops one-shots (engine-triggered, 3D at fireplace, 5 variants, every 6-20 s random): single snap: A 1 ms, noise bp 800-2800 Hz, D tau 18 ms, followed by 2-4 small crackles; length 120-250 ms; -30 dB.
- Room tone (2D, loop 24 s stereo): brown lp 180 Hz at -50 dB plus pink lp 1 kHz at -56 dB; 50 Hz? no hum; add very faint clock-less quiet only. Purpose: makes silence feel carpeted.
- Faint wind on glass (3D at the window actor, big inner radius; loop 36 s): pink bp 700-2400 Hz, gust LFO 0.083 Hz (3 cycles per loop), plus tonal whistle edge: sine 1180 Hz +-30 Hz drift, amp follows gust, -54 dB (very subtle).
- Glass clink one-shot (3D at the whiskey glass, on touch/pick up only): modal glass: 2380, 3790, 5610 Hz amps 1, 0.45, 0.2 decays 380, 220, 120 ms, excitation 1 ms noise; add ice tick: 2 transients 60 ms apart (hp 3 kHz noise, 2 ms, -14 dB) and small liquid slosh: noise bp 300-1200 Hz hann 160 ms at -26 dB. Length 900 ms. 2 variants (clink only; clink plus ice). Haptic 0.30, 450 Hz, 30 ms (if the glass can be held).

### Hallway (2D stereo, loop 40 s)
Soft air: pink bp 80-1200 Hz at -46 LUFS with a slow 0.05 Hz swell (2 cycles per loop). Distant reverb tail: every 8-14 s a muffled "memory": a very low-level (-52 dB) bloom of filtered noise (bp 400-1500 Hz, A 400 ms, D tau 700 ms) convolved with a RT60 3.5 s decay, to imply a very long room. Photos passed in the hallway get no extra sound beyond hover (#1) so the hallway stays quiet; optional per-photo faint "air parting" at -40 dB when passing within 40 cm (NEEDS HEADSET).

## 4. Naming, folders, format, Unreal settings

Folder plan under Content/Audio (keep existing Music/ and the celestial asset; later move celestial into Ambience/Misc):
```
Content/Audio/
  SFX/
    Photo/      SFX_Photo_Hover_01-03, SFX_Photo_Pickup_01-03, SFX_Photo_Settle_01-03,
                SFX_Photo_ReturnVine_01-02, SFX_Photo_ReturnAlbum_01-02,
                SFX_Photo_ThrowEnlarge_01-02, SFX_Photo_PullBack_01-02
    Album/      SFX_Album_PageFlip_Slow_01-02, SFX_Album_PageFlip_Quick_01-03, SFX_Album_PageFlip_Double_01-02,
                SFX_Album_Open_01, SFX_Album_Close_01
    UI/         SFX_UI_PinchDown_01-02, SFX_UI_PinchUp_01-02, SFX_UI_MenuTouch_01-04, SFX_UI_FirstRunChime_01, SFX_UI_Error_01-02
    Transition/ SFX_Transition_Whoosh_01-02, SFX_Transition_LoadShimmer_01-02
    Props/      SFX_Prop_GlassClink_01-02, SFX_Fire_Pop_01-05
  Ambience/
    Meadow/     AMB_Meadow_Morning_Loop, _Day_, _Evening_, _Night_
    AlbumRoom/  AMB_Album_FireLoop, AMB_Album_RoomTone, AMB_Album_WindGlass
    Hallway/    AMB_Hallway_Air
  Music/        (existing)
  Cues/         Sound Cues / MetaSounds: SC_Photo_Pickup (random variant + pitch), etc.
  Attenuation/  ATT_Photo, ATT_Book, ATT_Fire, ATT_Window, ATT_Shimmer
  Concurrency/  CON_PhotoHandling, CON_PageFlip, CON_UI
```
Source WAVs and the generator script live outside Content (e.g. `SourceAudio/` and `tools/audio/`), WAVs imported to Content. Files are 48 kHz, 16-bit.

Mono vs stereo:
- Mono: every 3D one-shot (#1-6, 7-11 at the book, 13 ok, clink, fire pops, fire loop, window wind). Spatialiser needs mono.
- Stereo: 2D beds (Meadow, Room tone, Hallway), whoosh (#14), loading shimmer 2D fallback, first-run chime (stereo reverb tail).
- Pinch click, menu touch, error: mono, played 2D.

Unreal settings:
- Attenuation (Spatialization on, HRTF binaural via Meta XR audio spatialiser, inverse-curve or natural sound, inner radius = full level):
  - ATT_Photo (hover/pickup/settle/return/throw): inner 30 cm, falloff to 500 cm, spatialisation algorithm HRTF, air absorption on (lp 18 kHz to 8 kHz across the range).
  - ATT_Book (page flips, open/close): inner 25 cm, falloff 400 cm.
  - ATT_Fire: inner 80 cm, falloff 700 cm (so it fades as you cross the room), non-spatialised low-pass beyond 400 cm.
  - ATT_Window: inner 200 cm, falloff 900 cm (wide source, so it does not pin to a point).
  - ATT_Shimmer: inner 50 cm, falloff 600 cm.
  - Meadow campfire: inner 150 cm, falloff 2000 cm.
- Concurrency (Sound Concurrency assets):
  - CON_PhotoHandling: max 4, resolve by stop quietest, volume scale 0.8 for ducked ones.
  - CON_PageFlip: max 2, stop oldest, retrigger cooldown 120 ms.
  - CON_UI: max 3, stop lowest priority; pinch click cooldown 40 ms.
  - Fire pops: max 2, cooldown 5 s.
  - Hover: max 1, cooldown 100 ms, to avoid ticking as the ray sweeps across photos.
- Compression and loading: Sound Wave settings: SFX under 2 s decompressed on load (Force Inline off, Loading Behaviour Retain on load) with Compression Quality 50 (Ogg Vorbis on Android) or ADPCM for sounds under 200 ms to avoid decode cost; Beds (30-48 s loops) Streaming, quality 40, loop flag on; sample rate ok at 48 kHz native (Quest hardware rate, avoids resample). Total estimated memory for all SFX under 4 MB compressed.
- Class/mixer: Sound Classes: SFX_Photo, SFX_UI, SFX_Transition, Ambience, Music; a Sound Mix that ducks Music -3 dB for 2 s on first-run chime and -2 dB during whoosh. Master volume fixed conservatively (no user slider tonight).
- Spatialisation plugin: Meta XR Audio (Oculus Audio) for HRTF; if unavailable use built-in binaural. Reverb: a single small room reverb send for the Album Room (decay 0.7 s, wet -26 dB) is optional; do not reverb the Meadow.
- Randomisation: Sound Cue with Random node over variants, Modulator pitch 0.97-1.03, volume 0.85-1.0.
- Programmatic haptics: use Haptic Feedback Effect (curve) assets (Amplitude + Frequency curves) played with PlayHapticEffect on the correct hand; remove manual SetHapticsByValue+timer patterns (wrist dial one dies with the wrist dial).

## 5. TONIGHT list (the 12 sounds that give most feel)

1. #1 Photo hover (paper breath) - makes every photo feel touchable.
2. #2 Photo pick up (paper lift) - core feel moment.
3. #3 Photo settle / place.
4. #4 Photo return to vine/album.
5. #7 Page flip slow + #8 quick + #9 double (three together as the album's voice).
6. #10/#11 Album open/close (one pair).
7. #12 Pinch click (down and up).
8. #5 Throw to enlarge and #6 pull back.
9. #14 Space transition whoosh.
10. #15 Loading shimmer.
11. Album Room fire loop plus pops (the single biggest "cozy" lever).
12. #16 First-run chime, #17 error knock, #13 menu touch (small, quick to make).
Stretch: Meadow Night bed (cricket plus fire), glass clink, window wind.
Haptics tonight: 1, 2, 3, 5, 6, 7, 12 (the touch-critical ones); the rest are table-ready.

## 6. NEEDS HEADSET (Pawan's ear)

- Hover loudness: -20 dBFS peak may be inaudible or irritating over a sweeping ray; adjust +-6 dB and the 100 ms cooldown.
- Pickup vs settle balance: does the "paper" read as paper or as cloth/foam; tune band edges (bp 1.2-6 kHz).
- Page flip choice among 3 variations and whether the book-position 3D panning feels natural at arm's length.
- Fire level and pop frequency at the right side; whether crackle feels cozy or like an alarm; distance falloff.
- Meadow night bed: crickets and optional owl; wind-on-glass whistle (could read as tinnitus).
- Whoosh length 1.8 s versus how fast the transition actually is; tail vs music.
- Loading shimmer: sparkle vs "game level-up"; if it feels gamey, thin to 5 grains and drop partial 2.01x.
- First-run chime: pitch and whether music ducking is audible.
- Haptic strengths: whether 0.1-0.45 amplitude is felt at all on Quest 3 controllers (hover 0.10 may be below threshold; fallback 0.15). Frequency mapping (160-500 Hz) feel and fatigue after 10 minutes of use.
- Hallway per-photo "air parting" accent: wanted or not.
- Overall mix: the music must remain the emotional layer; ambience at -40 LUFS may need +-3 dB.
- Spatialiser and attenuation distances at real room scale (all cm values above are first guesses).

## 7. Open questions for other voices

- To the interaction designer: is hover meant to fire per photo (every ray enter) or only on a dwell of 150 ms? It decides whether #1 exists at all. Which hand grips/throws (so haptics go to the right controller)?
- To the architect: need event hooks for photo state transitions (hover, grabbed, settled, returned, thrown, pulled-back, page index changed, folder loaded, error) each carrying the world position and the hand, and the theme asset needs per-event slots and variant arrays instead of single cue slots. Is the loading event per photo or per folder?
- To the artist: when the book opens and a photo enlarges, how long are the visual animations? Sounds #5, #6, #10 lengths should match them (I can stretch sweeps to fit).

## Table talk
Moderator calls adopted: hover sound only after 150 ms dwell (haptic off); bare hands get sound only, so pickup/settle/flip carry the feel (onset <80 ms); haptic goes to the grabbing hand; Meadow/Hallway standing, Album Room seated. Existing recipes and file names are unchanged; new sounds are only in "Round 2 additions".

**1. Final lengths (sound starts with the animation; engine fades out at the length given, a longer recipe is simply cut with a 30 ms fade):**
- Photo hover (#1) 90 ms, fires at dwell 150 ms. Take/fly-to-hand (#2, fly 320 ms): 320 ms, starts at flight start, so the lift peak (40 ms attack) lands inside the first frame window. Photo arrives in hand: no new sound (the #2 tail ends as it lands).
- Settle (#3, animation 220 ms): 220 ms (trim from 260; the felt "pad" is at 0-120 ms, so nothing is lost). Fire at touchdown. Return home (#4, grace 600 ms then 700 ms drift): 380 ms starting at drift start, then #3 at landing, so two events, not one long sound.
- Throw-enlarge (#5, 250 ms follow + unfurl): 620 ms (bloom at 300 ms hits the unfurl). Pull-back (#6, animation 600 ms): stretch sweeps to 600 ms; the tuck (#3 at -10 dB) at 480 ms.
- Album page flip (animation 450 ms): #7 trimmed to 450, #8 for stick flicks (320 -> 280), #9 for chapter jumps stays 640. Riffle (180 ms per page): R2-4 below. Album open (#10) 700 ms, close (#11) 540 ms; artist/interaction gave no book timing, so these are my proposal: open animation 700 ms, close 540 ms (NEEDS HEADSET).
- Loading print flip (artist, 0.45 s, at least 120 ms between flips): R2-3, 450 ms, so overlaps of up to 4 voices at once.
**2. Clothesline:** the peg unclip tick earns its place (it is the tactile "it was held by something" moment, and the only sound for bare hands when taking the print off the rope). The rope creak does not earn a default slot: ship it, off by default, only on the return swing (a 6 degree swing for 2 s is visible, a faint creak makes the rope heavy). See R2-1, R2-2, R2-6.
**3. Missing feedback events (append to EMemoryRoomFeedback, after HintAppear, never reorder):** `PhotoFlyToHand`, `PhotoLetGo`, `PhotoReturnToVine`, `PhotoReturnToAlbum`, `PhotoPullBack`, `PegUnclip`, `PegClose`, `PrintFlipReveal`, `PageFlipRiffle`, `PinchDown`, `PinchUp`, `FirstRunChime`, `ErrorNoneFound`, `RadioKnobTick`, `TimeOfDayCommit`, `GlassClink`, `FireletPop`. Existing names map: PhotoPlace = settle, MenuHover = menu touch, HintAppear = first-run chime (use FirstRunChime if HintAppear is a visual cue only), LoadReveal = shimmer (folder), PhotoReturn = default. Row fields requested: `bPlaySoundForHands` (true), `bHapticForControllersOnly` (true), `TArray<USoundBase*> Variants`, `PitchJitter`, `MaxConcurrent`, `CooldownMs` (replaces my concurrency assets), `Spatial2D3D`. Preload every row sound (retain on load) or the 80 ms target will be missed.
**4. Music from the radio?** Recommendation: hybrid. Keep the music stream as a 2D bed at -6 dB (the emotional layer must never fall off when you turn your head or walk), and add a second voice of the same asset started on the same frame at the artist's radio, 3D, lowpassed at 6 kHz, inner 150 cm, falloff 1200 cm (+0 dB at the radio). Result: the radio is audibly "the source" when you face it and the music stays full everywhere else. The knob scales both; knob detent R2-5. In Album Room and Hallway there is no radio, so music stays 2D. Cost: one extra voice. If the headset test says it sounds doubled, drop the 2D bed to -10 dB; if still muddy, make it pure 3D with a 35% floor.
**5. One idea from each voice that improves the design:** Artist: the gust is a phase moving along the line at 1.5 m/s, so I add a travelling paper rustle (R2-7) that is 3D and follows that phase, which makes the wind audible as space. Interaction: the one-haptic-per-hand-per-40 ms rule and "riffle haptic 0.08 per page" give me a clean debounce rule that I now use for sounds too (CooldownMs 40 for UI; riffle sound lowers 1.5 dB per queued page); also the in-context teaching moments are where my first-run chime should fire (once, not on launch). Architect: the data-table row with kill switch `mr.Feedback.Enabled` plus the old PlayThemeCue fallback lets me ship new WAVs without any risk to existing audio; I will name WAVs to match enum names in the Cues folder.

### Round 2 additions (new sounds; recipes as in section 2 conventions)
- **R2-1 Peg unclip** `SFX_Peg_Unclip_01-02`, 3D, 70 ms, mono: modal wood 1900, 3100 Hz amps 1, 0.4 decays 6, 4 ms from a 1 ms noise click; plus spring ping 4200 Hz decay 25 ms at -30 dB; peak -16 dBFS; second variant 5% lower. Haptic: grabbing hand 0.2, 450 Hz, 12 ms.
- **R2-2 Peg close** `SFX_Peg_Close_01-02`, 3D, 90 ms: two clacks 45 ms apart (pegs at 18% and 82%), each modal wood 1500, 2400 Hz decays 8, 5 ms, second at -3 dB and +4% pitch. On return landing, played at +60 ms after #3.
- **R2-3 Print flip reveal** `SFX_Print_FlipReveal_01-03`, 3D, 450 ms: #8 recipe with hann 400 ms, bp 1.6-5 kHz, edge release at 50% (the edge-on moment of the texture swap), level -6 dB relative to #8 so four overlapping flips sit at the loudness of one #8. Pitch random +-5%. No haptic.
- **R2-4 Riffle page** `SFX_Album_PageRiffle_01-03`, 3D, 170 ms: #8 shortened to hann 150 ms, bp 2-6.5 kHz, no edge click except on last of the run, -3 dB.
- **R2-5 Radio knob detent** `SFX_UI_KnobTick_01`, 3D at radio, 30 ms: brass-wood click: modal 1100, 2300 Hz decays 10, 6 ms; one per 10% of volume; pitch +2% per step. Haptic 0.2, 320 Hz, 15 ms.
- **R2-6 Rope creak (off by default)** `SFX_Rope_Creak_01`, 3D, 180 ms: noise bp 300-900 Hz, amplitude pulse train at 38 Hz with random jitter 20% and hann envelope, -38 dB peak.
- **R2-7 Gust travelling rustle** `SFX_Meadow_PrintGust_01-02`, 3D moving source along the span at 1.5 m/s, 3.2 s mono: pink bp 1-5 kHz, AM by 5 Hz low-pass noise depth 0.5, hann, -42 dB; engine moves a sound component with the gust phase.
- **R2-8 Time-of-day commit** `SFX_UI_TimeOfDay_01`, 2D, 500 ms: two soft glass notes (A4 440, E5 660) 120 ms apart, modal glass decays 300 ms, -34 dB; matches the lantern double-tap haptic.
