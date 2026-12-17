# Contract: overnight spatial build (2026-12-17)

Pawan's brief (2026-12-16 night, unsupervised until 09:00): make MemoryRoom feel like handling real prints in a space, not a screen. Full artistic freedom given. Nobody can wear the headset tonight.

The design is in `docs/design/overnight/`:
- `architecture.md` v2 — module map, shared types (section 1.1), public APIs (1.2), load flow (2), input (3), spaces (4), feedback (5), work split (6), risks (7). **This is the binding spec for every builder.**
- `artist.md`, `interaction.md`, `sound.md` — the look, the gestures, the sounds; each ends with a "Table talk" section holding the agreed numbers.
- `hand-api.md` — the only verified way to read bare hands in UE 5.9.
- `cabin-inventory.md` — what the log-cabin pack contains.

## Moderator decisions (Conductor)

1. Posture: standing in Meadow and Hallway, seated in the Album Room.
2. Album: on a stand tilted 20°, 50 cm forward and 35 cm below the eyes.
3. Loading: prints turn face-down and flip face-up as textures arrive (`mr.LoadFlow.Mode 0`, default for a folder change in the same space). The dark card (`Mode 1`) covers space switches, startup and empty folders, and is the fallback.
4. Album Room is its own baked map, `Content/Maps/AlbumRoom.umap`; switching = dark card + OpenLevel. If the bake cannot run tonight the map ships with movable lights.
5. Meadow clothesline is a new layout behind `mr.Meadow.Layout 1`; the vine stays the default until Pawan has seen both.
6. Hands on by default: far point + pinch take, release goes home, near take, 0.30 s tracking-loss grace then release in place. Off by default until tuned in the headset: `mr.Hands.Throw`, `mr.Hands.PageSwipe`, `mr.Hands.PalmSummon`, `mr.Hands.PlaceInSpace`.
7. Hover sound fires after 150 ms dwell; hover haptic off. Bare hands get sound only.
8. Menu: glass fill 0.88 tonight (readable); the diegetic menu table is built behind `mr.Menu.Table` and does not replace the panel until Pawan chooses.

## Inputs / outputs

Inputs: photo folder or Android album, controller or bare-hand pose, saved settings. Outputs: prints in a space, sound and haptic feedback, saved space choice.

## Errors

- A cover can never stay dark: load flow gives up after 7 s, the space subsystem releases a dark hold after 8 s, end of play releases it.
- A missing map, data table, sound or hand-tracking support falls back to today's behaviour and logs one warning.
- Every feature has a console-variable kill switch that restores today's behaviour without a rebuild.

## Perf budget

Quest 3, 72 fps. No new per-frame work over 0.3 ms on the game thread per feature; no per-frame allocation in recognizers or layouts. Load flow logs one line per phase with milliseconds (`LogMemoryRoomLoadFlow`).

## Out of scope tonight

Passing photos between people, 3D-photo button changes, Quest packaging, removing the old menu panel, removing the vine.

## Done-check

1. Game target and editor target build with unity ON, zero new warnings from `Source/MemoryRoom`.
2. All `MemoryRoom.Overnight.*` automation tests pass, plus the two existing `MemoryRoom.Meadow.*` tests.
3. With every new switch at its default, a play session in the Meadow behaves as before except: readable menu, print look, flip reveal on folder change.
4. Play session: Meadow -> Album Room -> Meadow with no stuck dark and exactly one manager per map.
5. Headset verdict from Pawan on look, feel and sound: **blocks the merge to main**.
