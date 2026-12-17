# One system: architecture (draft for Pawan's OK, 2026-12-17)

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
| **Grab** (down / pressed / released) | grip | *(none in V1)* | produced now, but nothing uses it in V1 (see the open questions) |
| **Back** | B | *(none in V1; a second pinch on the open photo closes it)* | |
| **Menu** | Y | palm-up pinch (already built, will be switched on) | one press folds a held button into one event |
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
    // V2 (throwing): OnGrab / OnGrabMove / OnRelease
};
```

- Implemented by the photo, the menu actor, the menu table, the album book, the sky button and the wrist dial. `IMemoryRoomPressable` and the menu's private hover/press path are replaced by this interface.
- It owns the ray and cursor look (`PointerVisual`, reused) and the press haptic, on the hand that pressed.
- There are no modes inside it. "A photo is open" is the Viewer's state, not the interaction layer's.

## 3. Viewer: `UMemoryRoomPhotoViewer` (world subsystem)

"Open this photo" works the same way everywhere.

- `Open(Photo)`: the photo flies (using the existing print motion) to the active space's **viewing spot** at viewing size, facing the player. Only one photo is open at a time. Opening another photo swaps them, and the first goes home.
- `Close()`: the open photo flies home. Triggered by **Back**, by **Select on the open photo**, or by a change of space.
- `GetOpenPhoto()` and `OnOpened` / `OnClosed`. Focus dimming (other photos fade, the sky dims) listens to these instead of living in the manager.
- What a photo does on Select: `OnSelect` → `Viewer->Toggle(this)`. That is the whole photo-side input code.
- The photo keeps one state field: `Home | Hovered | Opening | Open | Closing`. The loose flags (`bExpanded`, `bThrownToView`, `bThrowFlying`, `bTakenFromView`) are removed.

### Viewing spot: the only thing a space adds

```cpp
struct FMemoryRoomViewingSpot { FVector Center; FVector FacingDir; float WidthCm; };
FMemoryRoomViewingSpot GetViewingSpot(const FTransform& Head) const;   // per space
```

| Space | Viewing spot (proposal) |
|---|---|
| **Hallway** | the wall straight ahead of where you look (trace from the head along its yaw; the spot is 10 cm off the wall, centred at eye height), up to 3 m away |
| **Album Room** | a fixed spot on the wall the player faces from the armchair (marked by a placed actor `MemoryRoomViewingSpot` so it can be moved in the editor) |
| **Meadow** | no walls: 2.2 m ahead of the head at eye height, about 1.4 m wide (an "invisible wall") |
| **Fallback** | the Meadow rule, used when the space returns nothing or the wall is too close |

The space still provides its home layout (spiral, clothesline, hallway, album pages). The manager keeps photo loading and layout and loses everything about input.

## What gets deleted

| Old code | Why it goes |
|---|---|
| `MemoryRoomSelectionComponent` (2,000 lines): traces, hover, `ActivateHoveredPhoto`, grab/release, `SetPointerOverride`, two-hand zoom, release classification | split into Input + Interaction |
| `Interaction/MemoryRoomHandInputComponent` | its job moves into Input; the pinch/ray maths it wraps stays |
| `Interaction/MemoryRoomReleaseLogic`, `Interaction/MemoryRoomThrowView`, `MemoryPhotoActor::ThrowToView` and the throw flags | throwing comes later, on top of Grab; parked, not patched |
| `MemoryPhotoActor::Expand/Collapse`, `BuildHoverTargetTransform` viewing-window code | replaced by the Viewer |
| Manager focus mode (`FocusBlend`, `bHasExpandedPhoto`, `ActiveExpandedPhotoActor`) as an input state | becomes a listener of `Viewer::OnOpened` |
| Manager `BindScrollInput`, `BindLocomotionInput` (legacy axes), MenuActor's `BindAction` + debounce | replaced by Input intents |
| `IMemoryRoomPressable`, MenuActor `IsMenuComponent/PressHoveredButton` | replaced by `IMemoryRoomInteractable` |
| Album `HandleStickInput`, its `OnPhotoGrabbed/Released` pull-back flip, hand page-swipe | the album gets Scroll from Input and Select from Interaction |
| BP_VRPawn input event graph; template contexts in `DefaultInput.ini`; `ActionMappings` for the menu/float | one context, read in C++ |
| The second wrist-attach search (menu and dial each have one) | one shared helper on the rig: `GetWrist(EMemoryRoomHand)` |

## Hands not showing

These are not code changes yet. We probe them live with you in the headset first (step 3 of the brief): is the SDK hand rig built, is its data source connected, is hand tracking enabled in the project and manifest, and does our "hide all device models" loop also hide the SDK rig?

## Build order (each one is its own branch and PR, and each waits for your headset verdict)

1. **Hands visible:** the fix from the live probe.
2. **Input:** `UMemoryRoomInputComponent` with one mapping context, template contexts removed, and an on-wrist debug readout of the intents. Old consumers are fed from it temporarily, so the game keeps working. Check: the trigger and pinch both show "Select" in every space.
3. **Interaction:** the trace channel, `IMemoryRoomInteractable` on the menu, table, album, dial, sky button and photo; Selection component and Pressable deleted. Check: hover and select work on every kind of thing in all three spaces.
4. **Viewer:** viewing spots per space, Open/Close/Back, focus dimming moved; expand/throw code deleted. Check: point + pinch/trigger opens the photo big on the wall in each space; Back or a second select sends it home.
5. **Cleanup:** remove the temporary feeders, the leftover manager input code and BP_VRPawn's graph.

Each step has its own contract in `docs/contracts/` before code starts, and existing tests move with the logic they cover.

## Questions for you

1. **Back button:** B on the right controller? And with hands, is "pinch the open photo again" enough for now?
2. **Grab:** in V1, grip/grab does nothing until throwing returns. OK, or do you still want to pick up and hold a print?
3. **Viewing spots:** do the three proposals above match what you picture, especially the Album Room wall and the Meadow "invisible wall" distance (2.2 m)?
4. **Menu with hands:** turn on the palm-up pinch (already built, currently off), or something else?
