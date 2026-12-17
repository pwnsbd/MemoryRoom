# SourceAudio / Overnight

Synthesised by `Tools/Audio/synth_sounds.py` (seed 20261216, fixed; rerun regenerates byte-identical files). 48 kHz, 16-bit PCM, TPDF dither. Design: `docs/design/overnight/sound.md`. NOT yet listened to by a human; every level below is a number, not a judgement.

75 files, 24.0 MB total. Import to `Content/Audio/...` per design section 4 (folder = prefix: SFX_Photo, SFX_Album, SFX_UI, SFX_Transition, SFX_Prop/SFX_Fire, AMB_*).

## Import notes
- Mono files are the 3D ones (spatialiser needs mono). Stereo files are 2D: whoosh, first-run chime, room tone, Meadow night.
- Loops (`AMB_*`) are seamless by construction (circular FFT noise, wrap-around events, integer-cycle LFOs); set Looping on, Streaming, no crossfade needed.
- Peak targets are baked in (per design table). The design's LUFS targets are applied in engine with the Sound Class volume; the `~LUFS` column shows where each file sits at unity.
- Engine adds pitch +-3% and volume +-1.5 dB random; variants are separate files (_01, _02, ...).
- Quick page flip peak is -15 dBFS (design says 3 dB under the slow flip).
- Menu touch 01-04: base pitch -3, -1, +1, +3 semitones (rows climb 2 semitones).
- Loading shimmer is mono (3D at the vine/folder); for the 2D fallback play it 2D, no stereo version made.
- Meadow night: wind + crickets only. Campfire = play AMB_Album_FireLoop as a 3D actor at -4 dB (inner 150 cm, falloff 2000 cm). Owl hoot omitted (design: headset decides).
- Fire pops: engine-triggered every 6-20 s random, max 2, cooldown 5 s.
- Haptics: mapped Hz are normalised 160 Hz = 0.2, 320 Hz = 0.5, 500 Hz = 1.0. Haptic starts within 10 ms of the sound and is shorter than it. '(tonight)' = design says implement haptic tonight; others are table-ready.

## Event -> file -> space -> paired haptic (amplitude, frequency, duration)

Suggested Sound Class volume = gain to apply so the file's approximate LUFS lands on its category target when it is above it (0 dB = already at or below target; never boost). Files marked `_B` are table-talk retimes; the un-suffixed originals are unchanged.

| Event | File | 2D/3D | Ch | Haptic | Suggested Sound Class volume |
|---|---|---|---|---|---|
| #1 Photo hover | `SFX_Photo_Hover_01.wav` | 3D | mono | 0.10, 320 Hz, 18 ms (fallback 0.15 if not felt) (tonight) | +0 dB |
| #2 Photo pick up | `SFX_Photo_Pickup_01.wav` | 3D | mono | 0.30 ramp 0.10 to 0.35 over 120 ms, 180 to 280 Hz sweep, 140 ms (tonight) | -1 dB |
| #3 Photo settle / place | `SFX_Photo_Settle_01.wav` | 3D | mono | 0.45, 180 Hz, 35 ms (single soft thud) (tonight) | -1 dB |
| #1 Photo hover | `SFX_Photo_Hover_02.wav` | 3D | mono | 0.10, 320 Hz, 18 ms (fallback 0.15 if not felt) (tonight) | +0 dB |
| #2 Photo pick up | `SFX_Photo_Pickup_02.wav` | 3D | mono | 0.30 ramp 0.10 to 0.35 over 120 ms, 180 to 280 Hz sweep, 140 ms (tonight) | -2 dB |
| #3 Photo settle / place | `SFX_Photo_Settle_02.wav` | 3D | mono | 0.45, 180 Hz, 35 ms (single soft thud) (tonight) | +0 dB |
| #1 Photo hover | `SFX_Photo_Hover_03.wav` | 3D | mono | 0.10, 320 Hz, 18 ms (fallback 0.15 if not felt) (tonight) | +0 dB |
| #2 Photo pick up | `SFX_Photo_Pickup_03.wav` | 3D | mono | 0.30 ramp 0.10 to 0.35 over 120 ms, 180 to 280 Hz sweep, 140 ms (tonight) | -3 dB |
| #3 Photo settle / place | `SFX_Photo_Settle_03.wav` | 3D | mono | 0.45, 180 Hz, 35 ms (single soft thud) (tonight) | -1 dB |
| #4 Photo return to vine | `SFX_Photo_ReturnVine_01.wav` | 3D | mono | 0.30, 200 Hz, 60 ms, ramp-down 0.30 to 0.10 (table-ready) | +0 dB |
| #4 Photo return to album | `SFX_Photo_ReturnAlbum_01.wav` | 3D | mono | 0.30, 200 Hz, 60 ms, ramp-down 0.30 to 0.10 (table-ready) | +0 dB |
| #5 Throw to enlarge | `SFX_Photo_ThrowEnlarge_01.wav` | 3D | mono | 0.35 ramp up 0.1 to 0.5 over 250 ms, 220 to 380 Hz, 300 ms (tonight) | -3 dB |
| #6 Pull back (throw back into book) | `SFX_Photo_PullBack_01.wav` | 3D | mono | 0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms, then 25 ms tick 0.35 at 340 ms (tonight) | -1 dB |
| #4 Photo return to vine | `SFX_Photo_ReturnVine_02.wav` | 3D | mono | 0.30, 200 Hz, 60 ms, ramp-down 0.30 to 0.10 (table-ready) | +0 dB |
| #4 Photo return to album | `SFX_Photo_ReturnAlbum_02.wav` | 3D | mono | 0.30, 200 Hz, 60 ms, ramp-down 0.30 to 0.10 (table-ready) | +0 dB |
| #5 Throw to enlarge | `SFX_Photo_ThrowEnlarge_02.wav` | 3D | mono | 0.35 ramp up 0.1 to 0.5 over 250 ms, 220 to 380 Hz, 300 ms (tonight) | -3 dB |
| #6 Pull back (throw back into book) | `SFX_Photo_PullBack_02.wav` | 3D | mono | 0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms, then 25 ms tick 0.35 at 340 ms (tonight) | +0 dB |
| #7 Page flip, slow lift | `SFX_Album_PageFlip_Slow_01.wav` | 3D | mono | 0.20, 150 Hz, 220 ms following the rustle envelope; end tick 0.30, 220 Hz, 20 ms (tonight) | +0 dB |
| #7 Page flip, slow lift | `SFX_Album_PageFlip_Slow_02.wav` | 3D | mono | 0.20, 150 Hz, 220 ms following the rustle envelope; end tick 0.30, 220 Hz, 20 ms (tonight) | -3 dB |
| #8 Page flip, quick flick (peak 3 dB under the slow flip, per design) | `SFX_Album_PageFlip_Quick_01.wav` | 3D | mono | 0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms (tonight) | -2 dB |
| #8 Page flip, quick flick (peak 3 dB under the slow flip, per design) | `SFX_Album_PageFlip_Quick_02.wav` | 3D | mono | 0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms (tonight) | -3 dB |
| #8 Page flip, quick flick (peak 3 dB under the slow flip, per design) | `SFX_Album_PageFlip_Quick_03.wav` | 3D | mono | 0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms (tonight) | -1 dB |
| #9 Page flip, double page (chapter jump) | `SFX_Album_PageFlip_Double_01.wav` | 3D | mono | 0.28, 140 Hz, 300 ms; end thud 0.40, 170 Hz, 35 ms (tonight) | -2 dB |
| #9 Page flip, double page (chapter jump) | `SFX_Album_PageFlip_Double_02.wav` | 3D | mono | 0.28, 140 Hz, 300 ms; end thud 0.40, 170 Hz, 35 ms (tonight) | -1 dB |
| #10 Album open | `SFX_Album_Open_01.wav` | 3D | mono | 0.35, 160 Hz, 90 ms, then 0.20, 200 Hz, 160 ms (table-ready) | +0 dB |
| #11 Album close | `SFX_Album_Close_01.wav` | 3D | mono | 0.50, 150 Hz, 40 ms (pat) (table-ready) | +0 dB |
| #12 Pinch click, down | `SFX_UI_PinchDown_01.wav` | 2D | mono | 0.35, 400 Hz, 12 ms (tonight) | -8 dB |
| #12 Pinch click, up (0.7 gain, freqs x0.92) | `SFX_UI_PinchUp_01.wav` | 2D | mono | 0.20, 300 Hz, 8 ms (tonight) | -2 dB |
| #12 Pinch click, down | `SFX_UI_PinchDown_02.wav` | 2D | mono | 0.35, 400 Hz, 12 ms (tonight) | -7 dB |
| #12 Pinch click, up (0.7 gain, freqs x0.92) | `SFX_UI_PinchUp_02.wav` | 2D | mono | 0.20, 300 Hz, 8 ms (tonight) | -4 dB |
| #13 Menu object touch, row 1 (pitch -3 semitones; rows climb 2 semitones) | `SFX_UI_MenuTouch_01.wav` | 2D | mono | 0.18, 360 Hz, 25 ms (table-ready) | -7 dB |
| #13 Menu object touch, row 2 (pitch -1 semitones; rows climb 2 semitones) | `SFX_UI_MenuTouch_02.wav` | 2D | mono | 0.18, 360 Hz, 25 ms (table-ready) | -7 dB |
| #13 Menu object touch, row 3 (pitch +1 semitones; rows climb 2 semitones) | `SFX_UI_MenuTouch_03.wav` | 2D | mono | 0.18, 360 Hz, 25 ms (table-ready) | -9 dB |
| #13 Menu object touch, row 4 (pitch +3 semitones; rows climb 2 semitones) | `SFX_UI_MenuTouch_04.wav` | 2D | mono | 0.18, 360 Hz, 25 ms (table-ready) | -11 dB |
| #16 First-run instruction chime | `SFX_UI_FirstRunChime_01.wav` | 2D | stereo | 0.15, 440 Hz, 50 ms (table-ready); duck music 3 dB for 2 s in code | -10 dB |
| #17 Error / none-found knock | `SFX_UI_Error_01.wav` | 2D | mono | two pulses 0.30, 160 Hz, 40 ms each, 100 ms gap (table-ready) | -6 dB |
| #17 Error / none-found knock | `SFX_UI_Error_02.wav` | 2D | mono | two pulses 0.30, 160 Hz, 40 ms each, 100 ms gap (table-ready) | -7 dB |
| #14 Space transition whoosh | `SFX_Transition_Whoosh_01.wav` | 2D | stereo | 0.15 ramp 0 to 0.30 to 0, 120 to 200 Hz, 700 ms, both hands (table-ready); duck music 2 dB | -7 dB |
| #15 Loading-in shimmer | `SFX_Transition_LoadShimmer_01.wav` | 3D (2D fallback) | mono | 0.12 pulses x4, 360 Hz, 15 ms each, 90 ms gaps, grain-synced (table-ready) | -5 dB |
| Glass clink (clink only) | `SFX_Prop_GlassClink_01.wav` | 3D | mono | 0.30, 450 Hz, 30 ms (if the glass can be held) | -9 dB |
| #14 Space transition whoosh | `SFX_Transition_Whoosh_02.wav` | 2D | stereo | 0.15 ramp 0 to 0.30 to 0, 120 to 200 Hz, 700 ms, both hands (table-ready); duck music 2 dB | -5 dB |
| #15 Loading-in shimmer | `SFX_Transition_LoadShimmer_02.wav` | 3D (2D fallback) | mono | 0.12 pulses x4, 360 Hz, 15 ms each, 90 ms gaps, grain-synced (table-ready) | -5 dB |
| Glass clink (clink + ice + slosh) | `SFX_Prop_GlassClink_02.wav` | 3D | mono | 0.30, 450 Hz, 30 ms (if the glass can be held) | -6 dB |
| Fire random pop (engine-triggered every 6-20 s) | `SFX_Fire_Pop_01.wav` | 3D | mono | none | -3 dB |
| Fire random pop (engine-triggered every 6-20 s) | `SFX_Fire_Pop_02.wav` | 3D | mono | none | -1 dB |
| Fire random pop (engine-triggered every 6-20 s) | `SFX_Fire_Pop_03.wav` | 3D | mono | none | +0 dB |
| Fire random pop (engine-triggered every 6-20 s) | `SFX_Fire_Pop_04.wav` | 3D | mono | none | -1 dB |
| Fire random pop (engine-triggered every 6-20 s) | `SFX_Fire_Pop_05.wav` | 3D | mono | none | +0 dB |
| Album Room fire crackle loop 30 s | `AMB_Album_FireLoop.wav` | 3D at fireplace | mono | none | +0 dB |
| Album Room room tone loop 24 s | `AMB_Album_RoomTone.wav` | 2D | stereo | none | -5 dB |
| Faint wind on glass loop 36 s | `AMB_Album_WindGlass.wav` | 3D at window actor | mono | none | -6 dB |
| Meadow night bed 48 s (wind + crickets; campfire = separate 3D actor reusing AMB_Album_FireLoop at -4 dB; owl omitted) | `AMB_Meadow_Night_Loop.wav` | 2D | stereo | none | -9 dB |
| #3 Photo settle, retimed 220 ms (table talk; use with the 220 ms animation) | `SFX_Photo_Settle_01_B.wav` | 3D | mono | 0.45, 180 Hz, 35 ms (grabbing hand) | -1 dB |
| #6 Pull back, retimed 600 ms, tuck at 480 ms (table talk) | `SFX_Photo_PullBack_01_B.wav` | 3D | mono | 0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms (stretch to 400 ms), then 25 ms tick 0.35 at 480 ms | +0 dB |
| #7 Page flip slow, trimmed to the 450 ms page animation (table talk) | `SFX_Album_PageFlip_Slow_01_B.wav` | 3D | mono | 0.20, 150 Hz, 220 ms following the rustle envelope; end tick 0.30, 220 Hz, 20 ms | -1 dB |
| #8 Page flip quick, 280 ms for stick flicks (table talk) | `SFX_Album_PageFlip_Quick_01_B.wav` | 3D | mono | 0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms | -1 dB |
| #3 Photo settle, retimed 220 ms (table talk; use with the 220 ms animation) | `SFX_Photo_Settle_02_B.wav` | 3D | mono | 0.45, 180 Hz, 35 ms (grabbing hand) | -1 dB |
| #6 Pull back, retimed 600 ms, tuck at 480 ms (table talk) | `SFX_Photo_PullBack_02_B.wav` | 3D | mono | 0.40 ramp 0.5 to 0.1, 300 to 200 Hz, 260 ms (stretch to 400 ms), then 25 ms tick 0.35 at 480 ms | +0 dB |
| #7 Page flip slow, trimmed to the 450 ms page animation (table talk) | `SFX_Album_PageFlip_Slow_02_B.wav` | 3D | mono | 0.20, 150 Hz, 220 ms following the rustle envelope; end tick 0.30, 220 Hz, 20 ms | -3 dB |
| #8 Page flip quick, 280 ms for stick flicks (table talk) | `SFX_Album_PageFlip_Quick_02_B.wav` | 3D | mono | 0.22, 180 Hz, 130 ms; end tick 0.25, 260 Hz, 15 ms | -4 dB |
| R2-1 Peg unclip | `SFX_Peg_Unclip_01.wav` | 3D | mono | grabbing hand 0.2, 450 Hz, 12 ms | -2 dB |
| R2-2 Peg close (two clacks; play +60 ms after settle on return landing) | `SFX_Peg_Close_01.wav` | 3D | mono | none | +0 dB |
| R2-7 Gust travelling rustle (design peak -42 dB, very quiet by design; raise in engine if needed) | `SFX_Meadow_PrintGust_01.wav` | 3D moving along span at 1.5 m/s | mono | none | +0 dB |
| R2-1 Peg unclip | `SFX_Peg_Unclip_02.wav` | 3D | mono | grabbing hand 0.2, 450 Hz, 12 ms | +0 dB |
| R2-2 Peg close (two clacks; play +60 ms after settle on return landing) | `SFX_Peg_Close_02.wav` | 3D | mono | none | -2 dB |
| R2-7 Gust travelling rustle (design peak -42 dB, very quiet by design; raise in engine if needed) | `SFX_Meadow_PrintGust_02.wav` | 3D moving along span at 1.5 m/s | mono | none | -2 dB |
| R2-3 Print flip reveal (-6 dB re quick flick; up to 4 overlapping voices) | `SFX_Print_FlipReveal_01.wav` | 3D | mono | none | +0 dB |
| R2-4 Riffle page (-1.5 dB per queued page in engine; no edge click) | `SFX_Album_PageRiffle_01.wav` | 3D | mono | 0.08 per page | -1 dB |
| R2-3 Print flip reveal (-6 dB re quick flick; up to 4 overlapping voices) | `SFX_Print_FlipReveal_02.wav` | 3D | mono | none | +0 dB |
| R2-4 Riffle page (-1.5 dB per queued page in engine; no edge click) | `SFX_Album_PageRiffle_02.wav` | 3D | mono | 0.08 per page | -3 dB |
| R2-3 Print flip reveal (-6 dB re quick flick; up to 4 overlapping voices) | `SFX_Print_FlipReveal_03.wav` | 3D | mono | none | -1 dB |
| R2-4 Riffle page (-1.5 dB per queued page in engine; no edge click) | `SFX_Album_PageRiffle_03.wav` | 3D | mono | 0.08 per page | -1 dB |
| R2-5 Radio knob detent (one per 10% volume, pitch +2% per step) | `SFX_UI_KnobTick_01.wav` | 3D at radio | mono | 0.2, 320 Hz, 15 ms | -4 dB |
| R2-6 Rope creak (off by default; return swing only) | `SFX_Rope_Creak_01.wav` | 3D | mono | none | +0 dB |
| R2-8 Time-of-day commit (A4 then E5, 120 ms apart) | `SFX_UI_TimeOfDay_01.wav` | 2D | mono | lantern double-tap haptic (see design) | -4 dB |

## Verification (read back from the WAVs on disk)

Columns: length, sample peak dBFS, RMS dBFS, approximate integrated loudness (BS.1770 K-weighting, ungated over the active blocks), spectral centroid Hz. Flags: CLIP, PEAK>TARGET, LENGTH (off by >10%), CENTROID>6k, LOUD(+6dB over the category LUFS target), DC, EDGE (first/last sample >0.002), SEAM, PERIODIC.

```
file                             len ms  peak dB   RMS dB     ~LUFS  centroid  flags
SFX_Photo_Hover_01                   90    -20.0    -36.5     -33.3      3826  -
SFX_Photo_Pickup_01                 320    -14.0    -32.0     -29.3      2622  -
SFX_Photo_Settle_01                 260    -14.0    -29.4     -29.2       268  -
SFX_Photo_Hover_02                   90    -20.0    -38.0     -34.8      4063  -
SFX_Photo_Pickup_02                 320    -14.0    -30.8     -27.9      2869  -
SFX_Photo_Settle_02                 260    -14.0    -30.2     -29.9       267  -
SFX_Photo_Hover_03                   90    -20.0    -38.3     -35.2      3481  -
SFX_Photo_Pickup_03                 320    -14.0    -30.0     -27.4      2425  -
SFX_Photo_Settle_03                 260    -14.0    -29.4     -29.2       268  -
SFX_Photo_ReturnVine_01             380    -14.0    -32.6     -31.2      1016  -
SFX_Photo_ReturnAlbum_01            380    -14.0    -30.4     -29.7       591  -
SFX_Photo_ThrowEnlarge_01           620    -14.0    -30.1     -27.5      2555  -
SFX_Photo_PullBack_01               420    -14.0    -31.5     -29.3      1811  -
SFX_Photo_ReturnVine_02             380    -14.0    -31.1     -30.2       745  -
SFX_Photo_ReturnAlbum_02            380    -14.0    -32.0     -30.8       827  -
SFX_Photo_ThrowEnlarge_02           620    -14.0    -30.1     -27.3      2773  -
SFX_Photo_PullBack_02               420    -14.0    -32.5     -30.3      1823  -
SFX_Album_PageFlip_Slow_01          520    -12.0    -32.6     -29.8      2688  -
SFX_Album_PageFlip_Slow_02          520    -12.0    -30.1     -27.3      2508  -
SFX_Album_PageFlip_Quick_01         320    -15.0    -31.2     -27.8      3434  -
SFX_Album_PageFlip_Quick_02         320    -15.0    -30.6     -27.3      3455  -
SFX_Album_PageFlip_Quick_03         320    -15.0    -31.9     -28.6      3581  -
SFX_Album_PageFlip_Double_01        640    -12.0    -30.2     -28.4      1708  -
SFX_Album_PageFlip_Double_02        640    -12.0    -30.8     -29.1      1614  -
SFX_Album_Open_01                   700    -14.0    -31.6     -31.0      1442  -
SFX_Album_Close_01                  540    -14.0    -31.2     -32.8       212  -
SFX_UI_PinchDown_01                  70    -14.0    -27.0     -24.4      2168  LOUD(+6dB)
SFX_UI_PinchUp_01                    70    -17.0    -32.4     -29.8      2158  -
SFX_UI_PinchDown_02                  70    -14.0    -27.7     -25.1      2249  LOUD(+6dB)
SFX_UI_PinchUp_02                    70    -17.0    -30.4     -27.9      2082  -
SFX_UI_MenuTouch_01                 140    -14.0    -27.0     -24.8      1302  LOUD(+6dB)
SFX_UI_MenuTouch_02                 140    -14.0    -28.6     -25.1      1653  LOUD(+6dB)
SFX_UI_MenuTouch_03                 140    -14.0    -25.5     -22.6      1609  LOUD(+6dB)
SFX_UI_MenuTouch_04                 140    -14.0    -24.4     -21.1      1780  LOUD(+6dB)
SFX_UI_FirstRunChime_01            1600    -14.0    -25.5     -22.4      1010  LOUD(+6dB)
SFX_UI_Error_01                     300    -14.0    -25.2     -26.2       200  -
SFX_UI_Error_02                     300    -14.0    -24.3     -25.4       185  LOUD(+6dB)
SFX_Transition_Whoosh_01           1800    -10.0    -25.1     -20.5      1552  LOUD(+6dB)
SFX_Transition_LoadShimmer_01      1400    -10.0    -24.1     -23.0      1357  -
SFX_Prop_GlassClink_01              900    -14.0    -26.1     -23.3      2435  LOUD(+6dB)
SFX_Transition_Whoosh_02           1800    -10.0    -27.1     -22.7      1450  -
SFX_Transition_LoadShimmer_02      1400    -10.0    -23.9     -22.9      1293  -
SFX_Prop_GlassClink_02              900    -14.0    -29.3     -26.2      3278  -
SFX_Fire_Pop_01                     120    -18.0    -34.6     -31.3      3665  -
SFX_Fire_Pop_02                     150    -18.0    -36.8     -32.8      2432  -
SFX_Fire_Pop_03                     180    -18.0    -37.3     -33.9      2412  -
SFX_Fire_Pop_04                     210    -18.0    -35.6     -33.0      2750  -
SFX_Fire_Pop_05                     250    -18.0    -38.3     -35.0      4061  -
AMB_Album_FireLoop                30000    -20.0    -42.1     -41.0      1909  -
AMB_Album_RoomTone                24000    -20.0    -32.8     -34.6        88  -
AMB_Album_WindGlass               36000    -20.0    -35.3     -34.0      1484  -
AMB_Meadow_Night_Loop             48000    -20.0    -35.3     -31.4      1427  LOUD(+6dB)
SFX_Photo_Settle_01_B               220    -14.0    -28.0     -28.6       214  -
SFX_Photo_PullBack_01_B             600    -14.0    -31.9     -29.9      1769  -
SFX_Album_PageFlip_Slow_01_B        450    -12.0    -31.9     -28.7      2633  -
SFX_Album_PageFlip_Quick_01_B       280    -15.0    -33.9     -29.4      3672  -
SFX_Photo_Settle_02_B               220    -14.0    -28.6     -29.1       275  -
SFX_Photo_PullBack_02_B             600    -14.0    -34.0     -32.0      1755  -
SFX_Album_PageFlip_Slow_02_B        450    -12.0    -30.5     -27.4      2669  -
SFX_Album_PageFlip_Quick_02_B       280    -15.0    -30.7     -26.2      3509  -
SFX_Peg_Unclip_01                    70    -16.0    -32.2     -30.0      2182  -
SFX_Peg_Close_01                     90    -16.0    -34.5     -32.8      1811  -
SFX_Meadow_PrintGust_01            3200    -42.0    -62.3     -59.9      2580  -
SFX_Peg_Unclip_02                    70    -16.0    -34.5     -32.0      2610  -
SFX_Peg_Close_02                     90    -16.0    -31.9     -30.5      1544  -
SFX_Meadow_PrintGust_02            3200    -42.0    -61.1     -58.4      2589  -
SFX_Print_FlipReveal_01             450    -21.0    -38.5     -35.0      3195  -
SFX_Album_PageRiffle_01             170    -18.0    -35.7     -30.9      3943  -
SFX_Print_FlipReveal_02             450    -21.0    -38.5     -34.9      3437  -
SFX_Album_PageRiffle_02             170    -18.0    -34.4     -29.2      4166  -
SFX_Print_FlipReveal_03             450    -21.0    -36.6     -33.2      3025  -
SFX_Album_PageRiffle_03             170    -18.0    -34.9     -30.8      4050  -
SFX_UI_KnobTick_01                   30    -16.0    -29.6     -27.9      1511  -
SFX_Rope_Creak_01                   180    -38.0    -58.9     -58.6       535  -
SFX_UI_TimeOfDay_01                 500    -34.0    -45.2     -45.7       625  -
```

Loop seam (jump and slope across the wrap no larger than the biggest ordinary sample step; level across seam within 6 dB; envelope autocorrelation peak, <0.75 = no short repeat):

- `AMB_Album_FireLoop`: seam ok, jump = 0.33 x rms step, level diff 0.9 dB, envelope autocorr peak 0.14
- `AMB_Album_RoomTone`: seam ok, jump = 0.82 x rms step, level diff 1.2 dB, envelope autocorr peak 0.27
- `AMB_Album_WindGlass`: seam ok, jump = 2.59 x rms step, level diff 0.1 dB, envelope autocorr peak 0.39
- `AMB_Meadow_Night_Loop`: seam ok, jump = 0.18 x rms step, level diff 0.3 dB, envelope autocorr peak 0.41

## Cannot be judged without ears
- Whether the paper sounds like paper (vs cloth or foam), pickup vs settle balance, flip variant choice.
- Hover loudness (-20 dBFS) and whether hover ticks irritate while the ray sweeps.
- Fire level, pop rate and whether the crackle reads cozy or alarming; Meadow cricket density; wind-glass whistle (tinnitus risk).
- Shimmer: sparkle vs game level-up; chime pitch and reverb level (wet set -14 dB, design said -18); whoosh length vs the real transition.
- Sub-bass content (page-turn thump, album cover, whoosh body) may not reproduce on Quest speakers.
- Haptic strengths; all attenuation distances at room scale.
