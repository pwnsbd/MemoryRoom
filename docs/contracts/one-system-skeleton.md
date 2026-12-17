# Contract: one-system step 2, module skeleton (move only)

Design: `docs/design/one-system/ARCHITECTURE.md` ("Module map"; approved by Pawan, 2026-12-17).
Branch: `feature/one-system-skeleton` from `feature/one-system`; the PR targets `feature/one-system`.
Kind: **move step**. It merges on green checks; no headset verdict is needed.

## Inputs

Today's files under `Source/MemoryRoom/`.

## Outputs

1. Every file below is moved with `git mv`. Contents change only in `#include` lines.

| From | To |
|---|---|
| `Interaction/MemoryRoomHandSignals.*`, `Interaction/MemoryRoomHandInputComponent.*` | `Input/` |
| `MemoryRoomSelectionComponent.*`, `MemoryRoomPressable.h` | `Interaction/` |
| `Interaction/MemoryRoomReleaseLogic.*`, `Interaction/MemoryRoomThrowView.*`, `MemoryPanoramaActor.*` | `Viewer/` |
| `MemoryRoomMetaRig.*`, `Interaction/MemoryRoomPointerVisual.*` | `Rig/` |
| `MemoryPhotoActor.*`, `Print/MemoryRoomPrintMotion.*` | `Prints/` |
| `MemoryPhotoLibrarySubsystem.*`, `MemoryPhotoSource.h`, `AndroidMediaStorePhotoSource.*`, `MemoryRoomQualitySaveGame.h`, `MemoryRoomPlacedPhotosSaveGame.h` | `Photos/` |
| `Core/*`, `Album/MemoryRoomAlbumLayout.*` | `Layout/` |
| `Space/*` except `MemoryRoomManagerSpaces.cpp`; `MemoryRoomSkyDomeActor.*`, `MemoryRoomDustActor.*`, `MemoryRoomGroundActor.*`, `MemoryRoomThemeAsset.*`, `Album/MemoryRoomAlbumBookActor.*`, `Album/MemoryRoomAlbumRoomAnchor.*` | `Spaces/` |
| `MemoryRoomMenuActor.*`, `WristDial/*`, `MemoryRoomSkyButtonActor.*`, `MemoryRoomUIGlass.*` (`Menu/` keeps its file) | `Menu/` |
| `AMemoryRoomManager.*`, `Space/MemoryRoomManagerSpaces.cpp` | `App/` (until the manager is split) |
| `Shared/`, `Feedback/`, `Flow/`, `Tests/`, `MemoryRoom.cpp/.h`, `MemoryRoom.Build.cs`, `MemoryRoom_APL.xml` | unchanged |

   Afterwards, the folders `Core/`, `Album/`, `Print/`, `Space/` and `WristDial/` no longer exist.
2. Every `#include "..."` of a project header is rewritten to its new path relative to `Source/MemoryRoom/`, for example `#include "Prints/MemoryPhotoActor.h"`. A header's own `.generated.h` include stays a bare file name.
3. Every one of the 15 module folders has a `README.md` (≤10 lines) giving the folder's one job, its public interface and the folders it may depend on, copied from the module map. `Gallery/` and `Locomotion/` hold only their README for now.
4. `Tools/check_module_deps.py`:
   - Reads the module order from the module map (hard-coded list: Shared, Input, Feedback, Photos, Layout, Interaction, Prints, Rig, Viewer, Gallery, Spaces, Locomotion, Menu, Flow, App, plus Tests, which may include anything).
   - Scans every `#include "X/..."` in `Source/MemoryRoom`.
   - Reports each include from a module to one that is not before it in the order.
   - Known violations are listed in `Tools/module_deps_baseline.txt`, one `from_file -> included_header` per line. The script exits 1 on any violation not in the baseline, prints baseline lines that no longer occur (so the list only shrinks), and exits 0 otherwise.
   - The step ships the baseline generated from the moved tree.

## Errors

- No `UCLASS`, `USTRUCT`, `UENUM` or function is renamed. Blueprints and maps find classes by `/Script/MemoryRoom.<Name>`, so folder moves do not break them. No core redirects are needed.
- If a move breaks the build in a way the include rewrite cannot fix, stop and report. Do not change code to fix it.

## Performance budget

None. No runtime change.

## Out of scope

Splitting any class, renaming anything, behaviour changes, Blueprint or asset edits, deleting code.

## Done-check

1. `git diff --stat feature/one-system...HEAD -M` shows renames plus include-only edits. `git diff -M feature/one-system...HEAD -- '*.cpp' '*.h'` contains no changed line except `#include` lines.
2. The game target builds in the worktree with unity on: `Build.bat MemoryRoom Win64 Development -Project=<worktree>\MemoryRoom.uproject -DisableAdaptiveUnity -WaitMutex`.
3. `python Tools/check_module_deps.py` exits 0. Deleting one line of the baseline makes it exit 1.
4. After the merge, the Conductor builds the editor target with the editor closed, runs `Automation RunTests MemoryRoom` headless (54 tests listed and passing, same as before), and plays each space once in a play session (manager count 1, photos present).
