# Contract: Meadow map (hand-built environment)

Branch `feature/meadow-map`. Owner: Conductor + Pawan (taste). Status: draft, 2026-12-16.

## Goal

Replace the code-and-script-generated meadow with a hand-built `Meadow` map of the best quality the Quest can hold at 72 fps. Code only places photos. The space itself is authored in the editor through Unreal MCP, with Pawan judging the look.

## Decided (Pawan, 2026-12-16)

- **Art direction:** stylized, built entirely from the Stylized Nature Pack (Fab, owned). Its own ground meshes and materials make the terrain. No separate landscape auto material.
- **Mood:** a pleasant evening, a calm place to watch your memories.
- **Static space:** the viewer stays in one spot. The scene is a fixed piece built for the views from that spot, not an open world. Detail goes where the eye lands near the spiral. Anything beyond reach is a cheap backdrop: low-poly silhouettes, billboards, sky.
- **Layout (sketch approved):** concentric rings around the anchor. Walk zone (to about 5.6 m), photo helix ring (about 6.2 m), ferns, rocks and clover (to about 12 m), broadleaf trees (12–30 m) with a gap toward the sun, pines (30–90 m), then **mountains beyond the pines** as the far backdrop. The pack has no mountains. Build them as low-poly silhouettes (scaled rock meshes or simple mountain meshes), unlit or with baked light, no collision.
- **Sun by time of day, baked:** lighting stays baked, but in **several lighting scenarios** (UE Lighting Scenario sublevels, each with its own lightmaps): **Morning, Evening and Night** (confirmed by Pawan, 2026-12-16), to match the existing Dawn/Sunset/Night sky presets. When the app starts, it picks the scenario from the device's local time. No dynamic sun at runtime. Cost: one set of lightmaps loaded at a time. Check memory and load time on the device.
- **Walking:** allowed, but only inside the photo helix ring. The existing boundary (`SpiralBoundaryMarginCm`, 60 cm inside the ring, tapering with height) enforces it. The anchor sets the helix centre, so the pawn start, the spiral and the boundary share one centre. Scenery inside the ring (about 3.8–6.2 m radius) stays clear and walkable. The richest detail sits just outside the ring and between the photos.

## Open decisions (Pawan)

- **Positioning fixes:** which photo, dial or menu placements feel wrong today (a list from the headset).

## Inputs

- UE 5.9 editor with Unreal MCP on port 8001 (`FabToolset`, `LevelToolset`, `PCGToolset`, `SceneCaptureToolset`).
- Fab assets Pawan picks. Free, or owned with a licence that allows a shipped Quest app.
- Existing photo code: `FMemoryRoomSpiralLayout` (Core layer), `AMemoryRoomManager`, the space subsystem and the hallway (500 m below the meadow).

## Outputs

- `Content/Maps/Meadow.umap`: landscape or sculpted terrain, foliage, sky, fog and baked lighting. It becomes the game and editor default map.
- An anchor actor placed in the map (`AMemoryRoomMeadowAnchor`): the spiral's centre, a clear radius and the ground height. The manager reads it instead of hard-coded values.
- The hallway still works from the new map: switch, fade and saved choice.
- Unused content removed, from a delete list Pawan approves.
- All new named things logged in Lingo.

## Errors and edge cases

- No anchor in the map: the manager logs one warning and falls back to today's spiral centre. It does not crash.
- A photo slot inside a tree or rock: the clear radius keeps the spiral area free, checked in the editor.
- An asset with no mobile LODs or too many triangles is not placed until it has been reduced.

## Perf budget (Quest 3, mobile renderer, `r.MobileHDR=False`)

- 72 fps (13.9 ms/frame) held while standing and turning, measured on the device (not PIE) with the OVR Metrics Tool, `stat unit` and `stat rhi`.
- **Draw calls:** 300 target, 500 hard cap. (Meta's Quest 3 guidance is 200–300 for a busy scene and up to 700–1000 for a light one. The meadow is light but foliage-heavy, so stay low.)
- **Triangles in view:** 1.0M target, 1.5M cap. (Meta: 1.3–1.8M on Quest 3, 0.75–1M on Quest 2.)
- **Memory:** within 5.75 GiB PSS on Quest 3. Textures ASTC 6x6, 5x5 for hero assets.
- **Materials:** one per mesh, at most 5 texture samplers. Masked foliage only where small on screen. Check overdraw with Shader Complexity (Alt+8).
- **Foliage:** HISM with start and end cull fade, LODs on every mesh, impostors or billboards for distant trees, a few grass clump sizes. No sourced numbers exist for density or distances, so tune on device.
- **Terrain:** a static-mesh terrain, or a Landscape with at most 4 layers. Test Landscape draw-call cost on the device before committing to it.
- **Lighting:** static, baked. At most one stationary directional light. One reflection capture. Indirect Lighting Quality 10 for the final bake. Lightmap directionality off. Max movable point lights 0. Precomputed visibility volumes.
- **Rendering:** forward, Mobile Multi-View, MSAA (no TAA/FXAA), Mobile HDR off (current), Fixed Foveated Rendering High with Dynamic FFR. Photos and UI must stay sharp under FFR (check edge photos).
- **Sky and fog:** Sky Atmosphere and Exponential Height Fog are supported on mobile. Volumetric fog and clouds are not. Measure the cost on the device.
- Sources: Meta Quest Unreal debug, perf and FFR docs, and Epic's mobile performance guidelines (M3 research, 2026-12-16).

## Out of scope

- Hallway visuals (its own later map).
- New photo features, the menu restyle, locomotion changes.
- Gaussian splats, Dynamic Wind (later, if the perf budget allows).

## Done-check

1. The editor builds and the map opens on `feature/meadow-map`. The anchor drives the spiral in PIE.
2. Pawan's headset verdict on the look ("best quality"), and the positioning list is fixed.
3. 72 fps on the Quest in a packaged build, with the profiler capture attached to the PR.
4. Removing content broke no references: the editor's asset validation passes and the map has no missing assets.

## Time-of-day views (branch `feature/meadow-time-of-day`; Pawan, 2026-12-16, by voice)

Supersedes the three-scenario line above: **four** baked views, chosen from the device's local clock when the map starts.

| View | Local time | Look |
|---|---|---|
| Morning | 06:00-10:00 | low cool-gold sun from the east side, light mist |
| Day | 10:00-15:30 | high neutral sun, blue sky, short shadows |
| Evening | 15:30-20:00 | the current sunset look, unchanged |
| Night | 20:00-06:00 | dark blue sky with stars; a campfire that lights the ground and nearest trees warmly |

Boundaries are my reading of Pawan's spoken ranges ("6 to 10", "to 2, like 3", "3:30 to 8-ish"); they are data on the director actor, not constants.

**Structure.** `/Game/Maps/Meadow` keeps everything that does not change (landscape, trees, grass, anchor, manager). Each view is a Lighting Scenario sublevel `/Game/Maps/Meadow_<View>` holding its sun/moon, sky light, fog, sky sphere and view-only props (the campfire). Streaming method: Blueprint (not always loaded). Exactly one is loaded at a time.

**Runtime picker.** `AMeadowTimeOfDayDirector` (placed in `Meadow`): on BeginPlay reads local time, picks the view, loads that sublevel blocking, visible. `ForcedView` (name, default None) overrides the clock for testing. Pure function `PickView(Hour, Views)` is unit-tested: boundaries, wrap past midnight, empty list -> None, unsorted input.

**Errors.** Sublevel missing or fails to load -> log a warning and load Evening. No views configured -> load nothing, log an error.

**Perf.** One scenario's lightmaps in memory. Night's campfire: one small movable or stationary point light at most, no dynamic shadows; flame is emissive cards or a tiny particle system. Stars are in the sky material (no extra geometry).

**Done-check.** Four sublevels exist, each flagged Lighting Scenario and baked; with `ForcedView` set to each in turn, PIE shows that view; with it unset, the view matches the PC clock; `PickView` tests pass; Pawan's headset verdict on all four.

**Out of scope.** Changing view while the app is running; weather; moving sun.
## Vine helix (branch feature/meadow-vine-helix; Pawan, 2026-12-16, by voice)

"The helix is just vines where photos are hanging": one vine winds around the player along the photo spiral and the photos hang from it.

- **Input:** the photo spiral curve, sampled with `FMemoryRoomSpiralLayout::EvaluateLocalPosition(MakeSpiralSettings(), PathOffset)` plus the manager's helix centre and `PhotoHeight`. No second copy of the curve maths.
- **Output:** `AMeadowVineHelix`, an actor placed in the Meadow map. It draws the vine with two instanced static mesh components: stem segments and leaf clusters. Meshes and materials are editable properties (set in the map, not hard-coded paths).
- **Placement:** the stem runs along the curve, raised by `VineRiseCm` (default: half the base photo height + 14 cm) so it sits just above the photos' top edges. It covers path offsets from `-StartMarginUnits` (default 4) to the last photo's offset + `EndMarginUnits` (default 4), capped at `MaxPathUnits` (default 75, five turns).
- **Segments:** one stem instance per `SegmentLengthCm` (default 80) of arc, aimed at the next sample; leaf clusters every `LeafSpacingCm` (default 45) with deterministic variation (seeded by index, no `FMath::Rand`): yaw, a droop of 10 to 50 degrees, scale 0.8 to 1.25.
- **Rebuild:** on BeginPlay, on `OnPhotoCountChanged` and `OnPhotoLibraryReloadCompleted`, and when any spiral setting or the helix centre has changed (cheap compare on a 0.5 s timer, not every frame).
- **Errors:** no manager in the world, or a null mesh: log one warning and draw nothing.
- **Perf:** 2 draw calls, at most 25k triangles in total with the default meshes, no tick, no dynamic shadows (cast shadow off), no collision.
- **Out of scope:** changing how photos are placed or scroll; hanging strings between vine and photo; ivy assets from Fab.
- **Done-check:** editor target builds with unity on; an automation test covers the pure sampling function (count and spacing of samples for a known settings struct, cap respected, deterministic for the same input); in a play session the vine follows the photo ring and rebuilds when the photo count changes. Headset verdict from Pawan before merge.
### Vine helix: as built (2026-12-16)

- Leaves are the free Megascans English Ivy (Low tier, 1K), spray `SM_rkEit_VarF` with `MI_rkEit`; each spray lies along the stem and stands up from it so nothing hangs over the photos. Leaves are held on their middle detail level.
- Stem is the engine cylinder with `M_MeadowVineStem`. Settings on the placed actor: leaf size 130, leaf spacing 100 cm, stem thickness 4 cm, start and end margin 1 unit.
- Measured with 56 photos: 180 stem segments and 144 sprays, about 62k triangles in 2 draw calls. This is over the 25k first set here; the limit is now 70k, and the stem (124 triangles a segment) is the first place to cut.
- `M_MS_Foliage` now has Used With Instanced Static Meshes set (it also fixes the Ribbon Grass and Wild Grass scatter).
- The Meadow level blueprint no longer spawns a second room manager.
