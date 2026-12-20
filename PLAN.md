# PLAN — MemoryRoom release-prep

Branch: `release-prep` (base `c92b23d`). Goal: polish and fix what exists so it can be released.

## PIE test session 2026-10-13 (Quest Link, VR Preview)

| # | Issue | Status | Owner | Done when |
|---|---|---|---|---|
| P1 | Photos never load: `PhotoFolderPath` = `D:/img/jpg` (BP instance) doesn't exist on this PC; scan returns 0 files (cpp:1945). Fix: real folder + non-Android fallback | need folder from user | builder | Images show in PIE |
| P2 ✅ seen in PIE 2026-10-13 (crash on toggle fixed 6a01b0b) | Leaves never shown: `MoteStyle` defaults to Dust (h:61), nothing sets Leaf; no runtime setter (BuildMotes only in BeginPlay, cpp:49). Not a material bug. Fix: setter + theme/manager drives style; two-sided leaf look | merged bac7af9 (dc979bb); themes default Dust → set Leaf on a theme asset to see it | builder | Leaves visible in PIE |
| P3 | Hitches. Suspects: sync `LoadImageFromFile` on game thread (cpp:2839, PrepareFromFile per photo cpp:2716); per-frame layout over 1000 photos (cpp:3199-3309); "Editor is currently in a play mode" error log spam every frame (source not in our code? check) | merged 725d405 (4edd9b2): async first photo, layout skipped when inputs unchanged, Pictures fallback on PC; reviewer running | builder | No visible hitches in PIE |
| P4 | Swap hands to Meta Quest hands as in RayForge. RayForge uses Meta Interaction SDK v1.207.0 (`Plugins/MetaXRInteraction`, ~2.9 GB, git-ignored) controller rig components (ForgedVRPawn.cpp:102-125). MemoryRoom has no such plugin; hands = SKM_MannyXR via EnsureHandVisuals (SelectionComponent.cpp:124-230) | merged 8589c39: 51 assets in Content/MetaHands + CoreRedirect; both hands on; SDK wrist offsets as defaults. TODO: resave MetaHands in editor, then drop redirect; check curl (GripTrigger_Down may be a 1-frame pose); fix stale left-hand comments cpp ~261/~783; check Meta Fab EULA | builder | Both hands visible and aligned in PIE |
| P5 | In-headset photo source picker (user 2026-10-13: keep `PhotoFolderPath` as is; let the user choose images from the headset) | merged 0c41307 (6770dc4): PhotoAlbum row, async album query, 0.6 s debounced reload, PhotoAlbumId saved. MediaStore/JNI path never executed yet | builder | User picks an album/folder in VR, choice persists |
| — | Right-stick smooth turn | OK | — | Verified by user 2026-10-13 |

## Follow-ups from P3 review (2026-10-13, verdict: merge OK)
- F1: layout skip ignores photos hidden by other code (cpp:4059) → add `Photo->IsHidden() != !ViewingState.bVisible` to the skip condition. Queue after P5 merges (same file).
- F2: Pictures fallback uses UserDir()/../Pictures, wrong when Documents is OneDrive-redirected → use the Windows known-folder Pictures path. Same timing.
- Note: head-centred mode (bCenterHelixOnUser, locomotion off) gets no skip benefit; output still correct.

## Not yet tested
Spiral boundary, float + boundary, lantern UI flips, grab pull-in.

| P7 | Right hand missing: BP_VRPawn RightController tracks RightAim, no right grip controller → spawn a RightGrip controller at runtime; rotations → (0,0,0) (left calibrated in PIE) | merged 730c17f (e5f5248); editor built | builder | Both hands right in PIE |
| P9 | PIE 2026-10-13: left = Meta ghost hand (good), right = Unreal Manny hand. Cause: BP_VRPawn overrides HandMeshPath/HandGraspAnimPath with SKM_MannyXR_right. User wants Meta hands on both + Meta controller models. Plan: rename props to Right* (orphans stale override), hide stock XRDeviceVisualization on both sides, copy Meta controller meshes, controller = SDK's static Quest Pro mesh (the only one in the SDK) at identity on the grip pose | merged f00caa8; editor built | builder | Meta hand + Meta controller on both sides |
| P10 | Hands+controllers show but orientation wrong. BP controllers are customised (left reads X=up/Z=back). Fix: own runtime grip controllers on both sides, controller mesh at identity, hand child of controller with SDK transforms (props renamed to drop stale values), log BP controller transforms | merged a6f95b3 (762690d); editor built | builder | Hand holds controller naturally in PIE |
| P11 | P10 still wrong. BP controllers are clean (log: identity, Left / RightAim) — cause is the SDK places the hand by solving wrist bone `XRHand_Wrist` to a target relative to the controller mesh (SK_, offset -4.1 X), not a component offset. Rewrite per docs/contracts/hand-visuals.md; delete old hand code (user OK'd removing Manny fallback + calibration gizmo) | merged 3072d9d; editor built | builder | Hands hold controllers like RayForge |
| P11b | Aim-pose fix 2a25b12: controllers now point right ✅. Remaining: (a) left laser line offset differs from right (BP LeftController is the grip pose); (b) finger curl does nothing (GripTrigger_Down likely 1-frame) | (a) building: left ray from LeftAim visual controller, grab/watch stay on grip. (b) building: C++ anim instance blending Idle/GripTrigger_Down/FrontTrigger_Down by per-bone mask; runtime Enhanced Input for grip/trigger axes (SetHandCurlInput was never wired in BP) | (a) merged 6b1e2bd, editor built; (b) merged 9b114cd + unity-clash fix b3955da, needs editor build | builder ×2 | Left ray matches right; fingers curl |
| P12 | Finger/button anim can't be reproduced without the SDK → user chose to copy the full SDK from RayForge (Plugins/MetaXRInteraction, 679 MB w/o Intermediate, git-ignored). Integrate SDK rigs like RayForge; delete HandVisuals/HandAnimInstance/MetaHands/redirect. Contract rewritten | merged d76290a; editor built. TODO: check SDK ray visual hidden; Quest launch check (plugin not editor-only) | builder | Hands/fingers/buttons like RayForge; laser/watch/grab unchanged |
| P13 | Glass menu + separate folder window (user 2026-10-15: drop current menu look; warm-tinted glassmorphism, not themed; Choose → own window listing MediaStore folders). See docs/contracts/glass-menu.md | merged (4eb5b09); editor built. Unverified: plane UV flip (bFlipGlassFaces), alpha/premultiply of pass-through material, text legibility ; P13b layout rev 2 merged (3272057); P13c rev 3 tabs/smoky glass/placement merged (b92cdca), editor built | builder | Done-check in contract passes in PIE |
| P8 | Leaves render as flat squares → leaf texture/material (masked, two-sided) | later | — | Leaves look like leaves |
| P6 | Menu: replace Theme row with "Particles: Dust / Leaves"; always Hearth, Void hidden (asset kept) | merged 9fc5c55 (fc423d6); editor target built |  builder | Row toggles leaves in PIE |

## Decisions
- 2026-10-13 — Theme fixed to Hearth; Void removed from the menu for now. Particle style is a user setting (Dust/Leaves), not a theme property in the UI.
- 2026-10-13 — DefaultEngine.ini Python remote execution, Content/Python, SceneIndexer test assets stay uncommitted (editor tooling, not release).

## Refactor and new spaces (branch `refactor/layers-hallway-wrist-dial`, 2026-12-16)

| # | Item | Status | Done when |
|---|---|---|---|
| R1 | Core layout layer; spiral maths moved out of the manager | committed, not compiled | Meadow looks the same in PIE |
| R2 | Infinity hallway space with fade switch and saved choice | committed, not compiled | Switch works on Quest at 72 fps, no dizziness |
| R3 | Wrist dial with photo-paper cards replaces the pucks | committed, not compiled | All five cards work in PIE |

See docs/architecture.md.

## Meadow map (branch `feature/meadow-map`, 2026-12-16)

Contract: docs/contracts/meadow-map.md. Art direction and the positioning list are Pawan's calls.

| # | Item | Owner | Status | Done when |
|---|---|---|---|---|
| M1 | Content audit: what the map, BP_VRPawn and code reference; proposed delete list | scout (MCP, read-only) | proposed | Pawan approves the list |
| M2 | Fab shortlist per category (terrain, grass, flowers, trees, rocks, sky) with fabUrls, tris, LODs and licence | sonnet (MCP Fab search, no installs) | proposed | Pawan picks assets |
| M3 | Quest 3 visual budget for UE 5.9 mobile: foliage, LODs, baked lighting, fog, sky | sonnet (web) | proposed | Numbers written into the contract |
| M4 | Meadow anchor actor; spiral reads it, with fallback | builder (worktree) | proposed | Editor builds; PIE spiral follows the anchor |
| M5 | Build Meadow.umap through MCP: terrain, foliage, sky, lighting bake | Conductor + Pawan | after M1–M3 | Headset verdict |
| M6 | Delete the approved content; validate references | builder | after M1 approved | Asset validation clean |
| M7 | Quest packaged-build perf capture | verifier | after M5 | 72 fps held |
## Meadow time-of-day views (branch `feature/meadow-time-of-day`, 2026-12-16)

Contract: docs/contracts/meadow-map.md, section "Time-of-day views".

| Task | Owner | Files | Done when |
|---|---|---|---|
| T1 Director actor + PickView tests | builder (sonnet) | Source/MemoryRoom/MeadowTimeOfDayDirector.h/.cpp, Source/MemoryRoom/Tests/MeadowTimeOfDayTests.cpp | code written; compiled by the Conductor at T5 |
| T2 Split Evening into a scenario sublevel | Conductor (MCP) | Content/Maps/Meadow*, Meadow_Evening | Evening renders as before |
| T3 Morning and Day scenarios | Conductor (MCP) | Content/Maps/Meadow_Morning, Meadow_Day | baked, rendered |
| T4 Night: stars + campfire | Conductor (MCP) | Content/Maps/Meadow_Night, Meadow_Sky | baked, rendered |
| T5 Rebuild editor, place director, check all four | Conductor | Meadow.umap | ForcedView shows each view in PIE |

## Overnight spatial build (branch `integration/2026-12-17`, 2026-12-17)

Contract: docs/contracts/overnight-spatial.md. Spec and task table: docs/design/overnight/architecture.md section 6 (T0a–T13, M1). Builder branches are named `overnight/<task>` and merge into `integration/2026-12-17`; that branch reaches `main` by one PR after Pawan's headset verdict.

| Wave | Tasks | Owner | Status |
|---|---|---|---|
| design | artist, interaction, sound, architecture proposals + table talk | 4 design agents | done |
| assets | 52+ synthesised sounds (`SourceAudio/Overnight`), props in Blender (`SourceArt/Overnight`) | sound agent, prop artist | done (75 sounds imported under /Game/Audio/Overnight; 24 props) |
| 0 | T0a shared types, T0b header declarations | builder | done, merged |
| 1 | T1 load flow, T2a hand logic, T3 glass, T4 feedback, T5 album layout, T6 clothesline layout, T7 print, T8 space travel, M1 AlbumRoom map | builders + editor agent | done, merged |
| 2 | T2b hand glue, T9 manager hooks, T10 spaces + clothesline actor, T11 album book, T12 menu table | builders | done, merged, plus T4b first-run cards, W3 integration pass, T12 menu table (behind mr.Menu.Table, off) |
| 3 | T13 integrate, all tests, play-session checks, renders | Conductor + verifier | 49/49 automation tests pass; play-session checks run 2026-12-17; headset verdict pending (blocks merge to main) |

## Image viewing (2026-12-17, after Pawan's first headset look)

Pawan's order: image viewing first, cabin beautifying after. Contract: docs/contracts/image-viewing.md. Branches start from `integration/2026-12-17` (PR #15); each PR targets that branch.

| Task | What | Owner | Status |
|---|---|---|---|
| V1 | Remove the info card under a held photo; the bordered print stays | builder | built (`feature/no-photo-info-card` 592716b) |
| V2 | Real tracked hands: Meta's hand mesh following his fingers, no gloves | builder | built (`feature/tracked-hands` 3e94b77) |
| V3 | Throw a held photo and it flies out and stays big at a distance to view; pinch-and-pull brings it back | builder + reviewer | built, review fixes in (`feature/throw-to-view` 592b2bb) |
| V4 | Menu opens without the folder browser; it appears only on Choose folder | builder | built (`feature/menu-no-auto-folder` 4eef3c6); cause: constructor visibility never reached children |
| V5 | Meta-style pointer: short fading ray + small cursor dot, no arrow | builder | built (`feature/meta-pointer` 5da0c73); uses the SDK's CursorMaterial |

All five merge together on `test/viewing-all` (one line conflict, resolved) and the game target builds. Next: editor build + automation tests + play-session check (needs the editor closed), then PRs into `integration/2026-12-17`.

Queued after the viewing PRs get a headset verdict:
- Cabin assets: replace the low-quality props with real high-quality assets (Fab/Megascans or similar).
- Cabin layout: armchair on the left side of the big window, angled to look outside, fire about 20-25° to the right of his view.
## One system (branch `feature/one-system`, 2026-12-17)

After the headset test of PRs #16-#20, Pawan asked for a fresh start: one input, one interaction layer and one viewer for every space, with code split by what it does. Design (approved by Pawan, 2026-12-17): docs/design/one-system/ARCHITECTURE.md; inventory: docs/design/one-system/INVENTORY.md. Each step below is its own branch and PR into `feature/one-system`. Move steps merge on green checks; behaviour steps wait for Pawan's headset verdict.

| Step | What | Kind | Owner | Status |
|---|---|---|---|---|
| S1 | Hands visible: enable XR_EXT_hand_interaction in a new `MemoryRoomXR` module (contract: docs/contracts/hands-visible.md; cause found from source 2026-12-19, no probe needed) | behaviour | builder | branch `feature/hands-visible`, builder dispatched 2026-12-19; waits for headset verdict |
| S2 | Module skeleton: folders, READMEs, file moves, include-direction check (contract: docs/contracts/one-system-skeleton.md) | move | builder | merged (PR #21): editor build green, 54/54 tests, play check ok in all three spaces |
| S3 | Input module (draft contract: docs/contracts/one-system-input.md; S3a controllers, S3b hands) | behaviour | builder | S3a merged (PR #22, then main via PR #23, 2026-12-17) at Pawan's request with NO headset verdict; first device build 2026-12-19. S3b not started |
| M-shake | Meadow looks shaky / dizzy on Quest (Pawan 2026-12-19). Measure first (M7 never done): fps, GPU/CPU time at 90 Hz. Known from source: `r.MobileMSAA=2` in AndroidEngine.ini is not a 5.9 cvar (engine default `r.MSAACount=4` applies); no Android device profile; refresh rate unset (device at 90 Hz, contract assumes 72); foliage wind unchecked | behaviour | Conductor | waiting for a device measurement |
| S4 | Interaction module + interface + handler registry | behaviour | | |
| S5 | Prints split out of the photo actor | move | | |
| S6 | Viewer + viewing spots | behaviour | | |
| S7 | Grab (fist/grip, print flat on the palm) | behaviour | | |
| S8 | Photos out of the manager | move | | |
| S9 | Gallery and Layout out of the manager | move | | |
| S10 | Last of the manager; selection component deleted; App wiring | behaviour | | |
