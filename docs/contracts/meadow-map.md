# Contract: Meadow map (hand-built environment)

Branch `feature/meadow-map`. Owner: Conductor + Pawan (taste). Status: draft, 2026-12-16.

## Goal

Replace the code-and-script-generated meadow with a hand-built `Meadow` map of the best quality the Quest can hold at 72 fps. Code only places photos. The space itself is authored in the editor through Unreal MCP, with Pawan judging the look.

## Open decisions (Pawan)

- **Art direction:** stylized (painterly, soft) or realistic (photo-scanned)? Time of day and mood?
- **Size:** how far the player can walk, and what sits on the horizon.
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
