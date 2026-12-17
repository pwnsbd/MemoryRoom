# One system: architecture (approved by Pawan, 2026-12-17)

> "Controller is just a controller that controls everything. Viewer is just a viewer that just views everything."

Three layers, each with one owner. Information flows one way: **Input → Interaction → things you touch (photos, menu, album, dial) → Viewer.** Nothing below a layer reads what is above it. Nothing outside the Input layer reads a button, a stick or a hand joint.

```
 controllers ─┐
              ├─► [1 Input]  ──intents──►  [2 Interaction]  ──hover/select──►  photo · menu button · album page · dial · sky button
 tracked hands┘       │                     (one trace per hand)                    │
                      │ move/turn/scroll/menu/back                                  │ "open this photo"
                      ▼                                                             ▼
                 pawn / manager                                              [3 Viewer]  ◄── viewing spot ── active space
```

The current state is in [INVENTORY.md](INVENTORY.md).

## 1. Input: `UMemoryRoomInputComponent` (on the pawn)

This is the only class that reads the controllers or the hands. Each frame it produces one `FMemoryRoomHandIntent` per hand, plus a few global intents.

| Intent | Controller | Tracked hand | Notes |
|---|---|---|---|
| **Point** (ray origin + direction) | aim pose | aim ray from the hand joints (existing `FMRAimRay`) | always on while that hand is tracked |
| **Select** (down / pressed / released) | trigger | index pinch | the same intent from either source |
| **Grab** (down / pressed / released) | grip | closing the fist (new `FMRFistRecognizer`: all four fingers curled, with hysteresis like the pinch) | brings the pointed-at photo into the hand (see Grab below) |
| **Back** | B (right controller) | a second pinch on the open photo | |
| **Menu** | Y | palm up (the palm-summon gesture, already built; switched on) | one press folds a held button into one event |
| **Move / Turn / Scroll** | left stick / right stick X / right stick Y | none | |

- **Source per hand.** A hand that is tracked uses the hand. Otherwise that side uses its controller. The intent records which source it came from (`Controller`, `Hand` or `None`), so the ray look and haptics can follow it. Nothing else cares.
- **Controllers come in through Enhanced Input only.** `IMC_MemoryRoom` is added by this component at a high priority. The five template contexts (`IMC_Default`, `IMC_Hands`, `IMC_Menu`, `IMC_Weapon_*`) come out of `DefaultInput.ini`. They map the same trigger and grip keys at the same priority and are the main suspect for the dead trigger. The legacy `BindAxis`/`BindAction` mappings in the manager and the menu are deleted. BP_VRPawn's input graph is emptied.
- **Hands come in through `GetHandTrackingState`.** We keep the pure-logic pieces that already have tests (`FMRHandFrame`, `FMRPinchRecognizer`, `FMRAimRay` in `HandSignals`) and drop the component around them.
- Output: `const FMemoryRoomHandIntent& GetHand(EMemoryRoomHand)`, plus delegates `OnMenu`, `OnBack`, and `GetMove/GetTurn/GetScroll`.

## 2. Interaction: `UMemoryRoomInteractionComponent` (on the pawn) + `IMemoryRoomInteractable`

- **One trace per hand per frame,** from the Point intent, on a new trace channel `MRInteract`. Things you can touch block it, and so do walls and the floor, so you cannot select through a wall. The sky, the fog shell, glass backs and invisible helpers ignore it. This ends "something invisible eats the trigger".
- The hit actor is asked through one interface:

```cpp
class IMemoryRoomInteractable
{
    bool CanInteract(const UPrimitiveComponent* Part) const;     // is this part live?
    void OnHover(EMemoryRoomHand Hand, const UPrimitiveComponent* Part, bool bHovered);
    void OnSelect(EMemoryRoomHand Hand, const UPrimitiveComponent* Part, const FHitResult& Hit);
    bool CanGrab(const UPrimitiveComponent* Part) const;          // photos only in V1
    void OnGrab(EMemoryRoomHand Hand, const UPrimitiveComponent* Part);
    void OnRelease(EMemoryRoomHand Hand);                         // V2 adds the release velocity for throwing
};
```

- Implemented by the menu actor, the menu table, the album book, the sky button and the wrist dial, which each handle themselves. Prints have a separate route: the Viewer registers as the handler for the print class (`RegisterHandler`), so the print actor carries no interaction code. `IMemoryRoomPressable` and the menu's private hover/press path are replaced by this interface.
- It owns the ray and cursor look (`PointerVisual`, reused) and the press haptic, on the hand that pressed.
- There are no modes inside it. "A photo is open" is the Viewer's state, not the interaction layer's.

### Grab (Pawan: "I can use my fist so that it comes as a horizontal image on my hand")

- Point the hand's ray (the centre line) at a photo, then close the fist, or squeeze the grip on a controller. The photo flies along the ray into that hand and lies **flat on the palm, face up**, like a print held in your hand. It follows the hand while the fist stays closed.
- Open the fist (or let go of the grip) and the photo goes home in V1. Throwing comes later, as a different release.
- Pinch on a photo you are holding opens it in the Viewer. That is the same Select as anywhere else.
- While a hand holds a photo, that hand's ray hides. The other hand keeps working.
- The pose on the palm is computed from the hand's grip transform (palm centre and palm normal) from the Input layer. It is not a hand-tuned offset (Agent notes, 2026-10-13).

## 3. Viewer: `UMemoryRoomPhotoViewer` (world subsystem)

"Open this photo" works the same way everywhere.

- `Open(Photo)`: the photo flies (using the existing print motion) to the active space's **viewing spot** at viewing size, facing the player. Only one photo is open at a time. Opening another photo swaps them, and the first goes home.
- `Close()`: the open photo flies home. Triggered by **Back**, by **Select on the open photo**, or by a change of space.
- `GetOpenPhoto()` and `OnOpened` / `OnClosed`. Focus dimming (other photos fade, the sky dims) listens to these instead of living in the manager.
- Select on a print reaches the Viewer through the handler registry and becomes `Toggle(print)`. Grab becomes `Hold(print, hand)`. The print actor itself has no input code.
- The photo keeps one state field: `Home | Hovered | Opening | Open | Closing`. The loose flags (`bExpanded`, `bThrownToView`, `bThrowFlying`, `bTakenFromView`) are removed.

### Viewing spot: the only thing a space adds

```cpp
struct FMemoryRoomViewingSpot { FVector Center; FVector FacingDir; float WidthCm; };
FMemoryRoomViewingSpot GetViewingSpot(const FTransform& Head) const;   // per space
```

| Space | Viewing spot (proposal) |
|---|---|
| **Hallway** | the wall straight ahead of where you look (trace from the head along its yaw; the spot is 10 cm off the wall, centred at eye height), up to 3 m away; if the wall is nearer than 1 m, use the fallback |
| **Album Room** | a fixed spot on the wall the player faces from the armchair (marked by a placed actor `MemoryRoomViewingSpot` so it can be moved in the editor) |
| **Meadow** | no walls: **2.25 m** ahead of the head at eye height, about 1.4 m wide (an "invisible wall") |
| **Fallback** | the Meadow rule, used when the space returns nothing or the wall is too close |

The space still provides its home layout (spiral, clothesline, hallway, album pages). The manager keeps photo loading and layout and loses everything about input.

## What gets deleted

| Old code | Why it goes |
|---|---|
| `MemoryRoomSelectionComponent` (2,000 lines): traces, hover, `ActivateHoveredPhoto`, grab/release, `SetPointerOverride`, two-hand zoom, release classification | split into Input + Interaction |
| `Interaction/MemoryRoomHandInputComponent` | its job moves into Input; the pinch/ray maths it wraps stays |
| `Interaction/MemoryRoomReleaseLogic`, `Interaction/MemoryRoomThrowView`, `MemoryPhotoActor::ThrowToView` and the throw flags | throwing comes later, on top of the new Grab; parked, not patched |
| Two-hand pinch zoom and the old pinch-is-grab path | grab is now the fist; pinch is only Select |
| `MemoryPhotoActor::Expand/Collapse`, `BuildHoverTargetTransform` viewing-window code | replaced by the Viewer |
| Manager focus mode (`FocusBlend`, `bHasExpandedPhoto`, `ActiveExpandedPhotoActor`) as an input state | becomes a listener of `Viewer::OnOpened` |
| Manager `BindScrollInput`, `BindLocomotionInput` (legacy axes), MenuActor's `BindAction` + debounce | replaced by Input intents |
| `IMemoryRoomPressable`, MenuActor `IsMenuComponent/PressHoveredButton` | replaced by `IMemoryRoomInteractable` |
| Album `HandleStickInput`, its `OnPhotoGrabbed/Released` pull-back flip, hand page-swipe | the album gets Scroll from Input and Select from Interaction |
| BP_VRPawn input event graph; template contexts in `DefaultInput.ini`; `ActionMappings` for the menu/float | one context, read in C++ |
| The second wrist-attach search (menu and dial each have one) | one shared helper on the rig: `GetWrist(EMemoryRoomHand)` |

## Hands not showing

These are not code changes yet. We probe them live with you in the headset first (step 3 of the brief): is the SDK hand rig built, is its data source connected, is hand tracking enabled in the project and manifest, and does our "hide all device models" loop also hide the SDK rig?

## Module map (Pawan: "things should be split based on what they can do")

Each folder under `Source/MemoryRoom/` is one module with one job. A module includes headers only from modules **listed before it** in the table, so the dependency arrows all point one way. A small check script (`Tools/check_module_deps.py`, run in the test step) fails the build if any `#include` points the wrong way. Nothing outside `Input/` reads a device. Nothing outside `Interaction/` traces for targets.

| # | Folder | One job | Public interface (what others may call) | Depends on |
|---|---|---|---|---|
| 0 | `Shared/` | plain types used everywhere | `EMemoryRoomHand`, `FMemoryRoomHandIntent`, `FMemoryRoomViewingSpot`, cue ids | — |
| 1 | `Input/` | devices → intents | `UMemoryRoomInputComponent`: `GetHand(Hand)`, `OnMenu`, `OnBack`, `GetMove/GetTurn/GetScroll`; pure maths `FMRHandFrame`, `FMRPinchRecognizer`, `FMRFistRecognizer`, `FMRAimRay` | Shared |
| 2 | `Feedback/` | sounds and haptics | `UMemoryRoomFeedbackSubsystem::Play(Cue, Hand)` | Shared |
| 3 | `Photos/` | the photo library: find, load, decode, quality, caches, saves | `UMemoryPhotoLibrarySubsystem`: `GetCount`, `RequestTexture(Index, Quality)`, `OnLibraryChanged`, folder list | Shared |
| 4 | `Layout/` | pure maths: where photo *i* lives in a layout | `IMemoryRoomLayout::GetSlot(i)` (spiral, clothesline, hallway, album pages); `IMemoryRoomViewingSpotProvider::GetViewingSpot(Head)` | Shared |
| 5 | `Interaction/` | targets and dispatch: one trace per hand, hover, select, grab | `IMemoryRoomInteractable` (self-handling targets); `RegisterHandler(Class, Handler)` (a service that handles a whole class of targets); `GetHover(Hand)` | Input |
| 6 | `Prints/` | how a photo *looks and moves* (no decisions) | `AMemoryPhotoActor`: `SetTexture`, `SetHome`, `MoveTo(Transform, Ease)`, `SetHoverLook`, `SetDim` | Photos |
| 7 | `Rig/` | hands, controller models, pointer beam and cursor, wrist sockets | `GetWrist(Hand)`, `GetPalm(Hand)`; draws the beam from Input + Interaction | Input, Interaction |
| 8 | `Viewer/` | open / close / hold a photo | `UMemoryRoomPhotoViewer`: `Open`, `Close`, `Toggle`, `GetOpenPhoto`, `OnOpened/OnClosed`; `Hold`/`Drop` (fist grab). Registers itself as the Interaction handler for prints | Interaction, Prints, Rig, Layout (spot interface only) |
| 9 | `Gallery/` | owns the prints in the world: spawn, pool, give each its home from the space's layout, scroll | `UMemoryRoomGallerySubsystem`: `Relayout`, `Scroll(Delta)`; dims the others on `Viewer::OnOpened` | Photos, Layout, Prints, Viewer, Input |
| 10 | `Spaces/` | which space you are in, switching, fades, scene actors (meadow, hallway, album room, sky, ground, dust, time of day) | `UMemoryRoomSpaceSubsystem`: `GetActive`, `TravelTo`; each space is an `IMemoryRoomSpace` that returns its layout and its viewing spot | Layout, Viewer, Gallery |
| 11 | `Locomotion/` | move, turn, float | `UMemoryRoomLocomotionComponent` reads Input | Input, Spaces |
| 12 | `Menu/` | wrist menu, menu table, wrist dial, sky button, folder browser, settings | each is an `IMemoryRoomInteractable`; opens on `Input::OnMenu` | Interaction, Rig, Photos, Spaces, Feedback |
| 13 | `Flow/` | first run and loading flow | `UMemoryRoomLoadFlowSubsystem` | Photos, Menu, Spaces |
| 14 | `App/` | wiring only: game mode, pawn setup, adds the components | no logic of its own | everything |

Rules that keep it that way:
- **Prints do not know about input, spaces or the viewer.** The Viewer handles "a print was selected or grabbed" (handler registry), so the print actor has zero interaction code.
- **Spaces supply data, not behaviour:** a layout, a viewing spot, and their scenery. No space reads input or moves a print.
- **Feedback is the only place a sound or haptic plays.** Others call `Play(Cue, Hand)`.
- **The manager disappears.** Its jobs go to Photos, Gallery, Layout, Spaces, Locomotion, Menu and App (see below).
- Shared state lives in exactly one owner. Example: which photo is open lives only in `Viewer`, and everyone else listens.

## Migration: today's classes → modules

| Today (lines) | Goes to |
|---|---|
| `AMemoryRoomManager` (5,200) | **Photos:** library control, quality and saves, Android folder/MediaStore load, thumbnail/expanded queues and caches, incremental load, visible-texture requests, covered reload swap (~2,500) · **Gallery:** spawn/pool/layout of prints, virtualized placement, placed photos, scroll state, album hook (~1,100) · **Layout:** helix maths and path cache (~410) · **Spaces:** sky/glow lights, floor snap, ambient theme (~300) · **Locomotion:** move/turn/float input and tick (~340) · **Menu:** settings handlers (~250) · **Feedback:** cues (~100) · **App:** BeginPlay wiring · **deleted:** legacy input bindings, focus mode, hand-input spawning |
| `MemoryPhotoActor` (2,850) | **Prints:** texture slot, size and aspect, style and glow, print face and border, idle drift, home and settle motion (~1,500 incl. constants) · **Viewer:** "held" behaviour becomes `Hold` · **deleted:** expand/collapse, viewing window, throw flight and its flags (~400) |
| `MemoryRoomSelectionComponent` (2,060) | **Input:** pointer-pose resolving, hand override (~250) · **Interaction:** trace, hover, dispatch (~400) · **Rig:** beam and cursor visuals (~475) · **Viewer:** grab-pose maths (~185) · **deleted:** two-hand zoom, expanded navigation, panorama special cases, scroll/turn forwarders; the class goes away |
| `MemoryRoomMenuActor` (1,900) | **Menu:** board, animations, buttons, folder browser · **Rig:** wrist attach and reveal (shared with the dial) · **deleted:** its own input binding and debounce, its private hover path |
| `Interaction/HandInputComponent`, `HandSignals` | **Input** (component folded in; the tested pinch/aim maths moves as-is) |
| `Interaction/PointerVisual`, `MemoryRoomMetaRig` | **Rig** |
| `Interaction/ReleaseLogic`, `ThrowView` | parked in `Viewer/Parked/` for throwing later, not compiled into any path |
| `MemoryRoomPressable` | replaced by `IMemoryRoomInteractable` |
| `Album/*` | layout templates → **Layout**; book actor → **Spaces** (Album Room scenery) + `IMemoryRoomInteractable`; its own stick and pull-back input deleted |
| `Core/*Layout` | **Layout** (unchanged maths) |
| `Space/*`, sky/ground/dust actors | **Spaces** |
| `Menu/MenuTable`, `WristDial`, `SkyButton`, `UIGlass` | **Menu** |
| `Print/PrintMotion` | **Prints** |
| `Flow/*`, `Feedback/*` | stay; they stop calling the manager directly |

Class and asset names that maps and Blueprints reference (`AMemoryPhotoActor`, `AMemoryRoomManager` while it still exists, BP_VRPawn) keep their names, so nothing placed in a level breaks. Folders move with redirect-free C++ moves; no `UCLASS` is renamed without a core redirect.

## Build order (each one is its own branch and PR)

Two kinds of step. **Move steps** relocate code without changing behaviour: they merge on a green build, the 54 automation tests and the include-direction check, plus my own play-session check in each space (renders, manager and actor counts). **Behaviour steps** change what you see or do: each waits for your headset verdict.

1. **Hands visible** (behaviour): the fix from the live probe.
2. **Skeleton** (move): the folders above, `Shared/` types, the include-direction check script; existing files moved into their folders unchanged.
3. **Input** (behaviour): `UMemoryRoomInputComponent`, one mapping context, template contexts removed, BP_VRPawn input graph emptied, the manager's and the menu's legacy bindings deleted. Old consumers are fed from it for now. Check: trigger and pinch both read as Select in every space; B, Y and palm-up work.
4. **Interaction** (behaviour): trace channel, `IMemoryRoomInteractable` and the handler registry; menu, table, dial, sky button and album ported; Pressable and the selection component's trace/hover deleted. Check: hover and select on every kind of thing in all three spaces.
5. **Prints split** (move): the look-and-motion code moves out of `MemoryPhotoActor.cpp` into `Prints/`; interaction code leaves the actor.
6. **Viewer** (behaviour): viewing spots per space, Open/Close/Toggle/Back, dimming via `OnOpened`; expand, throw and focus-mode code deleted. Check: point and pinch/trigger opens the photo big on the wall in each space; B or a second pinch sends it home.
7. **Grab** (behaviour): fist/grip `Hold`, the photo lies flat on the palm, open the hand and it goes home. Check: in each space, grab, hold, let go.
8. **Photos out of the manager** (move): library, queues, caches and quality move to `Photos/`.
9. **Gallery and Layout out of the manager** (move): spawn, pool and layout move to `Gallery/`; helix maths to `Layout/`.
10. **Last of the manager** (behaviour, small): Locomotion, settings and cues move out; the selection component and the manager are deleted; App wiring. Check: a full run through all three spaces.

Each step gets its own contract in `docs/contracts/` before code starts. A builder brief covers at most 8 files; bigger steps are split into part a / part b. Tests move with the code they cover.

## Pawan's answers (2026-12-17)

1. Back = B. With hands, pinching the open photo again brings it back.
2. Grab = fist: the hand's centre line points at a picture, and a fist brings it onto the hand as a horizontal image. With a controller, grab is the grip.
3. The Meadow viewing distance is 2.25 m in front of him.
4. Palm up = menu with hands.
