# Conductor state — overnight spatial build (keep current; read this first after any context loss)

Pawan is asleep until 09:00 on 2026-12-17. Unsupervised; full artistic freedom; he asked for a team of agents (artist, VR dev, sound, architect, engineers) that uplift each other. He said: use Fable until 70% usage, then switch the session to Opus 5.5. He wants a morning walkthrough, not a grade.

## Pacing

- 5-hour usage window was 35% at 00:20 and resets about 04:30 local. Run at most 2-3 agents at once; Sonnet for builders unless the task is design-heavy. Check `get_usage` each hour. At 70% switch this session to Opus (`set_session_model` self).
- Disk: each builder worktree needs ~8.6 GB while it builds (Z: had 73 GB free at 00:16). Builders delete Intermediate/Binaries/Plugins when done.
- Memory: free commit is tight (page file fixed at 31 GB; many other apps open). Do not change system settings. Editor agents check `FreeVirtualMemory` before heavy work.

## Where things are

- Main checkout `Z:\PM Journey\Game\MemoryRoom`, branch `integration/2026-12-17` (from `feature/time-of-day-menu` 0da8d1b). Editor is OPEN on it (started by me, MCP on port 8001, Live Coding on). Nothing pushed yet. No PR yet.
- Build checkout `Z:\PM Journey\Game\MemoryRoom-build`, branch `build/2026-12-17`, source only (no Content), Meta plugin copied in. Editor target cannot build while the editor is open (Live Coding); the GAME target can: `Build.bat MemoryRoom Win64 Development -Project=...MemoryRoom-build\MemoryRoom.uproject -WaitMutex`.
- Builder branches `overnight/<task>` merge into the integration branch with `--no-ff`.
- Contract `docs/contracts/overnight-spatial.md`; spec `docs/design/overnight/architecture.md` (task table in section 6); builder rules `BUILDER_RULES.md`; handoffs `wave2-handoffs.md`; hand API `hand-api.md`.

## Done and merged

T0a shared types, T0b frozen headers + stubs, T1 load flow, T2a hand logic, T3 readable glass (0.88 dark smoke, `mr.Menu.GlassAlpha`), T4a feedback bus, T5 album layout, T6 clothesline layout, Build.cs `bForceIncludeTestsFolder` (48ed169). Assets committed: 75 WAVs in `SourceAudio/Overnight` (+ `Tools/Audio/synth_sounds.py`), 24 prop FBX in `SourceArt/Overnight/Props`, Album Room map pass 1 (`Content/Maps/AlbumRoom.umap`, `Content/AlbumRoom/`, renders in `docs/design/overnight/renders/albumroom`).

## Running at 00:20

- T7 print: part a (pure motion, `Print/MemoryRoomPrintMotion`) on `overnight/t7`; when it reports, SEND part b to the same agent: `MemoryPhotoActor.cpp` — paper border, thickness, back face, flip, held follow, settle, return flight, hang sway, using the wave-0 print API and tunables in `MemoryPhotoActor.h`.
- T8 space registry + map travel on `overnight/t8`.
- T3b menu "Space" row on `overnight/t3b` (owns MenuActor.h/.cpp).
- Test compile fixer in the build checkout (commits on `build/2026-12-17`; merge that branch back into integration when green).
- Album Room pass 2 in the editor (big window wall, real view with /Game/Stylized_PBR_Nature trees, one bake attempt if commit > 8 GB). Commit its content when it reports, after looking at `renders/albumroom/20_*.png`.

## Still to dispatch (wave 2, one or two at a time)

- T9 manager hooks (`AMemoryRoomManager.cpp` only): load-flow calls, face-down spawn, `GetInterfaceLayout` body with `mr.Meadow.Layout`, feedback call sites via `PlayFeedbackOrThemeCue`, SetTable/SetThemeFallback at BeginPlay, create the hand-input component, route `SelectPhotoAlbumById`'s reload through `BeginCoveredReload`, plus whatever T3b says the manager must add for the Space row.
- T2b hand glue (`Interaction/MemoryRoomHandInputComponent.h/.cpp` + `MemoryRoomSelectionComponent.cpp`): after T7b.
- T10 spaces wiring + clothesline actor (`Space/MemoryRoomManagerSpaces.cpp`, `Space/MemoryRoomClotheslineActor.h/.cpp`): two rope tiers; after T8 and T9.
- T11 album book actor + anchor (`Album/MemoryRoomAlbumBookActor`, `Album/MemoryRoomAlbumRoomAnchor`): uses T5 layout; map anchors are TargetPoints tagged `AlbumRoomSeat` (0,0,0) and `AlbumStandAnchor` (50,0,85, pitch 20).
- T4b first-run instructions actor (`Flow/MemoryRoomFirstRunActor`): three beats, text + chime, artist's plant-label stake idea.
- T12 diegetic menu table: lowest priority; skip if usage is short. Hallway polish is dropped first (artist's ranking).
- Editor work after the C++ lands: import the 75 WAVs as SoundWaves, build the feedback data table (row layout in wave2-handoffs.md), set it on the theme asset; place manager + anchors in AlbumRoom; clothesline posts in Meadow (tag 4 posts); Lingo `log_element` for every new named thing (map, anchors, CVars, events, assets) — the builders could not reach Lingo.

## Integration steps (wave 3)

1. Merge everything; game-target build green in the build checkout.
2. Close the editor (ask nothing; it is mine), build `MemoryRoomEditor` in the main checkout, reopen the editor.
3. Run automation tests: `UnrealEditor-Cmd.exe <uproject> -ExecCmds="Automation RunTests MemoryRoom; Quit" -unattended -nullrhi -log` and read the results from the log.
4. Play-session checks through MCP (Meadow default switches; folder change shows flip reveal; Meadow -> Album Room -> Meadow with no stuck dark, one manager per map); renders for the morning report.
5. Push the integration branch, open ONE PR to main, do NOT merge (headset verdict blocks). Add lessons to project CLAUDE.md "Agent notes" and a spend-log line in `~/.claude/BUDGET.md`.
6. Morning report for Pawan: what to try first in the headset, every kill switch, what is unverified (nothing was seen or heard in a headset), renders.

## Lessons to record at the end

- UBT skips a module's top-level `Tests/` folder unless `bForceIncludeTestsFolder = true`; five builders' tests were never compiled until one noticed.
- Editor open + Live Coding blocks editor-target builds even in another checkout; game target works.
- `GetMotionControllerData` does not exist in UE 5.9 (scout checked engine source before any builder wrote hand code).
- Builder worktrees lack the git-ignored Meta plugin: robocopy it in; ~8.6 GB of build output per worktree.
- 12 parallel Opus agents used 35% of a 5-hour window in 45 minutes.

## Update ~01:30 (after first context compaction)
- Merged into integration: t9 (manager load-flow hooks), t7 (print actor), t9b (layout switch `mr.Meadow.Layout` registered by manager, feedback call sites, hand component by class path, EndPlay). 43/43 tests pass at the t7 merge (editor target, headless).
- Feedback: no theme asset exists on disk (themes are built at runtime), so the manager loads `/Game/Audio/Overnight/DT_MemoryRoomFeedback` by path. Table has 17 rows; PhotoLetGo, ScrollWhoosh, MenuHover, MenuPress, FolderLoaded, LoadCover have no row and fall back to theme cues. DefaultGame.ini now cooks the AlbumRoom map and /Game/Audio/Overnight.
- In flight: T11 album book (overnight/t11), T2b hand glue (overnight/t2b, opus), T10 spaces + clothesline (overnight/t10), editor agent placing manager/anchors in AlbumRoom.
- Still to do: T4b first-run actor; fire flicker; merge all; close editor, build editor target, tests; reopen, PIE checks; Lingo; push + PR (no merge); PLAN.md, lessons, budget line; morning report.
- Editor tool notes: never call unreal-mcp list_toolsets (huge). Python: toolset `editor_toolset.toolsets.python_scripting.PythonScriptingTools`, tool `execute_python`, arg `{"script":{"language":"Python","content":...}}`, result = final expression.
- Editor PID I started: 63440.

## Update ~01:20
- ALL builder branches merged into integration: t9, t7, t9b, t11, t2b, t10, t4b, w3 (integration pass), t7fix (print paper was on the viewer's side; fixed). 46/46 tests pass headless. Editor target built. Editor PID I started: 68260.
- Editor work done and committed: 75 sounds + DT_MemoryRoomFeedback (17 rows), AlbumRoom map has manager, anchors, FireLight tag, armchair collision off. DefaultGame.ini cooks AlbumRoom + /Game/Audio/Overnight.
- PIE run 1 facts: one manager per map; clothesline appears/destroys with mr.Meadow.Layout; covered reload = 1575 ms, no dark hold stuck; travel Meadow<->AlbumRoom works both ways, dark released; fire flickers; fire loop + room tone playing; hand component on pawn; first-run card shows. Captures in docs/design/overnight/renders/pie.
- In flight: PIE run 2 (agent a319a17b58a4c96b7) confirming pictures show after t7fix; captures 20-32.
- Not built: T12 diegetic menu table; hallway polish; Lingo logging (server not connected; entries in docs/design/overnight/lingo-pending.md).
- Left: view run-2 captures, fix anything found; push branch; open PR (do NOT merge: headset verdict); BUDGET.md spend line; morning report (kill switches, what to try first, unverified list). Switch to Opus at 70% of the 5-hour window (62% at 01:19).
