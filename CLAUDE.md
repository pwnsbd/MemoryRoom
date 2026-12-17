# CLAUDE.md

<!-- lingo:start -->
## Lingo — keep the project dictionary current

This project uses **Lingo**: a shared record of every named thing, exposed
through the `lingo` MCP server. The developer reads these names from the Lingo
sidebar and will refer to them — so keep the record accurate.

**Call `log_element` whenever you create, rename, restyle, or meaningfully
change a named part of the game — scenes and levels, entities and prefabs, systems, state-machine states, abilities and items, signals, assets** — as part of that same change, not batched later.
Re-logging something that already exists just updates its row, so log freely.
Pass:

- `area` — the scene it belongs to (e.g. MainMenu, Level1, BossArena, Inventory)
- `name` — what you call it in the code
- `file` — workspace-relative path to the file that defines it
- `description` — one plain-English sentence
- `kind` (optional) — entity | actor | character | enemy | npc | prop | prefab | system | component | state | transition | ability | item | weapon | pickup | hud | menu | signal | trigger | spawner | asset | sfx | music | vfx | other
- `parent` (optional) — the name of a containing element in the same area
- `codeId` (optional) — the exact code identifier (export name, DOM id, selector)
- `previousName` — only on a rename

**Especially log these — they're the ones people forget:**

- State names + transitions in every state machine
- Prefab / entity names and which scene they belong to
- Scene / level names and load / unlock order
- Input action names (Jump, Interact, Dodge)
- Signal / event names
- Asset keys — the string you load by
- Ability / item / weapon IDs

**Before changing something that already exists**, call `list_elements`
(optionally filtered by `area`) or `get_element` to recall the exact name.

Lingo never scans or edits code — it only records what you tell it.
<!-- lingo:end -->

## Agent notes

- 2026-10-13 — user tested in PIE after merges, but the editor was still running the Sep 12 module (game-target builds do not update the editor DLL) → after merging C++ changes, close the editor, build the MemoryRoomEditor target, and only then ask for a headset test
- 2026-10-13 — Meta hands placed with SDK wrist targets as plain component offsets came out mis-rotated three times (BP_VRPawn controllers are actually clean: identity, sources Left / RightAim) → reproduce the SDK's wrist-bone solve exactly; never turn an SDK bone target into a component offset or calibrate by guessed rotations
- 2026-10-13 — five rounds closing/reopening the editor for .cpp-only fixes → for .cpp-only changes ask the user to press Ctrl+Alt+F11 (Live Coding) in the open editor; close + full editor build only when a header/UPROPERTY changed
- 2026-10-13 — two unity-build clashes (same-named constants in anonymous namespaces across .cpp files) broke the merged build though each worktree built alone → briefs say: file-local constants get a file-specific prefix; builders build with unity ON
- 2026-12-16 — ran BuildLightMaps while the editor preview platform was Android (mobile); it asserts `FeatureLevel >= SM5` and crashed the editor → before any lighting bake call `EditorSubsystemBlueprintLibrary.disable_preview_platform()`, bake, then set the Android_OpenXR preview again for screenshots
- 2026-12-16 — Meadow map played with the engine default game mode/pawn (user spawned 2 m up, no photos) because a new map had no game mode override or manager → every playable map sets World Settings game mode to BP_MemoryRoomGameMode and has a placed BPMemoryRoomManager before anyone tests it in the headset
- 2026-12-16 — turned Nanite off on Megascans trees (0.6–1.6M-triangle LODs) in one script; the mesh rebuild ran the editor out of memory and crashed it → never rebuild heavy Megascans meshes; leave Nanite on and force the instances to the built-in fallback LOD (forced_lod_model = 1), and check free commit before any mesh rebuild
- 2026-10-15 — P13 glass menu shipped with a 2-column uppercase board, no icons, and a folder window floating far off to the side, unlike the approved mockup, because the brief described behaviour but not geometry → UI briefs include a layout spec (panel sizes in cm, row/column structure, text case, icons, relative placement) taken from the approved mockup, and the done-check names each mockup element

- 2026-12-16 — Meadow trees came out slanted up to 84° because `unreal.Rotator(0, yaw, 0)` is (roll, pitch, yaw) in Python, so the random turn went into pitch; a ground trace also hit other trees' crowns → always build rotators with keywords (`Rotator(roll=, pitch=, yaw=)`), trace ground with every non-landscape actor ignored, and assert max tilt and z range before rendering
- 2026-12-16 — third out-of-memory editor crash: merely loading four freshly installed Megascans tree meshes (first load builds the mesh and compresses its 8K textures in parallel, 1 GB allocations) with 12.8 GB commit free → before the first load of any new Megascans mesh, require 25 GB+ free commit (Unity and other heavy apps closed) and load ONE mesh per call, checking commit between loads
- 2026-12-16 — Meadow was lit by a blue sun from the first bake (blue rocks, teal grass) because `unreal.Color(...)` takes (b, g, r, a) positionally, and three material tints were tuned against it → set light and material colours with keyword `LinearColor(r=, g=, b=)` and read the value back; when several surfaces share a wrong cast, check the lights before touching materials
- 2026-12-16 — committed a new bake while `git push` was still uploading; GitHub rejected the push (GH008, two LFS objects from the new commit not uploaded) → never commit while a push is running; wait for it, then push again
- 2026-12-16 — Meadow played with the old cartoon ground, trees, sky and a second sun on top of the new map: its level blueprint (copied from the MemoryRoom map) spawns a second BPMemoryRoomManager with default settings at BeginPlay, and editor renders never show it → check every new map in a play session, count managers and runtime-spawned actors against the saved map, and judge the look from play-session renders, not editor-world renders
- 2026-12-16 — ivy on the vine (and the Ribbon/Wild Grass scatter) drew as grey untextured cards because the Megascans parent material M_MS_Foliage did not have Used With Instanced Static Meshes set; no warning is logged → before putting any material on an instanced or PCG-scattered mesh, read used_with_instanced_static_meshes on its parent material and set it; a grey slab where foliage should be means the default material, not texture streaming
- 2026-12-16 — a scripted text replace added BindInput() to the menu actor's constructor as well as BeginPlay (the anchor lines existed twice); the editor crashed at the next play session → scripted source edits assert the anchor occurs exactly once before replacing
- 2026-12-16 — the Y-button menu action in BP_VRPawn fires every frame while held, so one press toggled the menu a random number of times and it looked dead → any toggle reached from an input action must fold a held button into one press; test input with InputToolset.ApplyInput at several hold lengths, with a pause between presses
- 2026-12-16 — nothing in the Meadow could be clicked: the sky sphere (a scaled engine Sphere) kept its default collision, the player stands inside it, and every pointer trace returned the sky at distance 0 → any mesh that encloses the player (sky, fog shell, backdrop) is placed with collision off, and a new map is not done until a trace from the pawn to the open menu hits the menu
- 2026-12-17 — six overnight test files were never compiled: UBT skips a module's top-level `Tests/` folder, so "build succeeded" said nothing about them → `MemoryRoom.Build.cs` sets `bForceIncludeTestsFolder = true`; a new test counts only after a headless `Automation RunTests MemoryRoom` run lists it
- 2026-12-17 — an editor-target build from a second checkout failed with "Unable to build while Live Coding is active" while the editor was open → builders compile the GAME target (`MemoryRoom Win64 Development -DisableAdaptiveUnity`) in their worktree; the editor target is built only with the editor closed
- 2026-12-17 — a hand-interaction design assumed `GetMotionControllerData`, which UE 5.9 does not have → hand tracking reads `UHeadMountedDisplayFunctionLibrary::GetHandTrackingState` (see docs/design/overnight/hand-api.md); verify an engine API in the engine source before a design depends on it
- 2026-12-17 — builder worktrees lack the git-ignored Meta XR plugin and each build leaves about 8.6 GB → briefs say: copy the plugin from the build checkout, and delete Intermediate, Binaries and Plugins when done
- 2026-12-17 — builders on big files (manager, print actor, hand glue) hit the 40-turn limit with no report four times → briefs for large tasks say "commit work in progress by call 25, start the build by call 30", and big tasks are split into part a / part b
- 2026-12-17 — a Preview lighting bake of the Album Room looked worse than unbaked because the Blender props have no lightmap UVs → props get a second UV channel (or generated lightmap UVs at import) before any bake
- 2026-12-17 — the feedback table was wired to the theme asset, but no theme asset exists on disk (themes are built at runtime), so no new sound would ever have played → before wiring data to an asset, check that asset exists; data loaded by path also needs a cook rule in DefaultGame.ini
- 2026-12-17 — the menu's folder window showed on every open: the constructor hid FolderRoot with SetVisibility(false, propagate), but SetupAttachment does not fill the parent's child list yet, so no child was hidden → never rely on propagated visibility from a constructor; hide child components individually (or again in BeginPlay)
- 2026-12-17 — `unreal-mcp` `list_toolsets` returned about 20,000 tokens → never call it; use toolset `editor_toolset.toolsets.python_scripting.PythonScriptingTools` (`execute_python`, result = the script's final expression)
