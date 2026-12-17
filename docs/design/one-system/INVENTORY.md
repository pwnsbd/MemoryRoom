# Inventory: who reads input today (2026-12-17)

Built from three read-only scouts and the editor's mapping assets, on `feature/one-system` (9e8a3c4). Paths are under `Source/MemoryRoom/`. "All" means the code runs the same way in the Meadow, Hallway and Album Room.

## 1. Where input enters the game

| Where | What it reads | What it does | Space |
|---|---|---|---|
| `BP_VRPawn` event graph | `IA_SelectPhoto_Left/right` (trigger click) | calls `SelectionComponent::ActivateHoveredPhoto` | all |
| `BP_VRPawn` event graph | `IA_GrabPhoto_Left/right` (grip click) | `GrabHoveredPhoto` / `ReleaseGrabbedPhoto` | all |
| `BP_VRPawn` event graph | `IA_MemoryRoomMove`, `IA_MemoryRoomTurn` (sticks) | `SetLocomotionMoveInput`, `SetTurnInput` → manager | all |
| `BP_VRPawn` event graph | `IA_MemoryRoomScroll` (right stick Y) | `Add/Forward/Backward/StopScrollInput` → manager | all |
| `BP_VRPawn` event graph | `IA_MemoryRoomFloat` (X) | float toggle | all |
| `AMemoryRoomManager.cpp:3430-3444` | legacy `BindAxis(ScrollInputAxisName)` | second scroll path, `AddScrollInput :1150` | Meadow, Hallway, Album (feeds `AlbumBook::HandleStickInput`) |
| `AMemoryRoomManager.cpp:3494-3496` | legacy `BindAxis MoveX/MoveY`, `BindAction MemoryRoomToggleFloat` | second locomotion/float path | all |
| `MemoryRoomMenuActor.cpp:1093-1097` | legacy action `IA_ToggleMemoryRoomMenu` (Y, B, plus 4 more keys) | `ToggleMenu`, 0.25 s debounce because it repeats while held | all |
| `MemoryRoomMenuActor.cpp:710-850` | wrist roll from a component found by name ("Controller"/"Hand") | opens/closes and attaches the menu on the left wrist | all |
| `WristDial/MemoryRoomWristDialActor.cpp:227-294` | same name search, retried every 0.5 s | attaches the dial to the wrist | all |
| `MemoryRoomSelectionComponent.cpp:1551` | raw `GetInputAnalogKeyState(Trigger_Axis)` | beam "press strength" look only | all |
| `MemoryRoomSelectionComponent.cpp:393-433` | motion controller poses (grip and aim) | ray origin, grab hold, two-hand zoom | all |
| `Interaction/MemoryRoomHandInputComponent.cpp:319` | `GetHandTrackingState` every tick, both hands | pinch → `FMemoryRoomHandIntent` → `SelectionComponent::SetPointerOverride` (:379) | all |
| `Interaction/MemoryRoomHandInputComponent.cpp:416-423` | palm-up pinch hold | toggles menu (behind `mr.Hands.PalmSummon`, off) | all |
| `Interaction/MemoryRoomHandInputComponent.cpp:447-495` | grip position history | page swipe (behind a CVar) | Album Room |
| `Album/MemoryRoomAlbumBookActor.cpp:240,516,580,590` | stick X from the manager; selection's `OnPhotoGrabbed/Released` | page turns, pull-back flip | Album Room |
| `MemoryRoomMetaRig.cpp:213-219` | adds the Meta SDK `AnimationContext` at priority 0 | animates the SDK hand/controller models only | all |

## 2. Six mapping contexts at the same priority

`Config/DefaultInput.ini:131-136` adds six Enhanced Input contexts to every player, all at priority 0: `IMC_MemoryRoom` plus five left over from the XRFramework template (`IMC_Default`, `IMC_Hands`, `IMC_Menu`, `IMC_Weapon_Left`, `IMC_Weapon_Right`). The template contexts map the same trigger and grip keys to actions nothing in MemoryRoom uses: `IA_Shoot_*` on trigger click, `IA_Menu_Interact_*` and `IA_Hand_IndexCurl_*` on trigger axis, and `IA_Grab_*` on grip axis. When two contexts share a priority, Enhanced Input does not define which one runs first. If a template action that consumes input wins, `IA_SelectPhoto` never fires. **This is a suspect for "the trigger does not work in places".** It is not yet confirmed.

## 3. Hit-testing today

- `SelectionComponent::TickHandInteraction` runs one `ECC_Visibility` line trace per hand per frame (:454-455, trace at :514). It ignores only the pawn. The first blocking hit wins, in this order: menu actor, then `IMemoryRoomPressable`, then photo. Anything else that blocks Visibility (walls, invisible boxes, a menu board part that is not a button) hides whatever is behind it.
- Second trace: `HandInputComponent.cpp:434`, per tracked hand (palm summon). Overlap: `HandInputComponent.cpp:508`, the "near take" check on the pinch-press frame. Third trace: `PointerVisual.cpp:196`, for the dot at the end of the ray.
- State gates turn the trigger into something else. While a panorama is open, there is no hover and the next press closes it (:381, :596). While a photo is grabbed, hover is cleared and the trigger means "send back" (:406-452). During a bare-hand grab, the controller trigger is ignored (:599). Grip does nothing while you hover a menu or pressable (:726).

## 4. Hover and press interfaces today

- `IMemoryRoomPressable` (`MemoryRoomPressable.h:22`): `IsPressableComponent`, `SetPressableHover`, `PressPressable`. Album book, sky button, menu table and wrist dial implement it. The selection component is its only caller.
- `AMemoryRoomMenuActor` has its own separate path: `IsMenuComponent`, `HoveredComponent`, `PressHoveredButton`.
- Photos have a third path: `AMemoryPhotoActor::SetHovered`, `Expand`/`Collapse`, grab, and `ThrowToView`.

## 5. Two press paths into one component

- Controller: BP input event → `ActivateHoveredPhoto` / `GrabHoveredPhoto`.
- Hand: `FMRPinchRecognizer` (`HandSignals.cpp:210`) → `FillHandIntent` (:552) → `SetPointerOverride` → `bPressPending` (`SelectionComponent.cpp:1967`) → `GrabHoveredPhoto`. A pinch is a grab, while a trigger press is an activate. They are not the same intent.

## 6. Photo states and viewing today

- `EMemoryRoomPrintState {Home, Held, Returning, Placed, Enlarged}` (`Shared/MemoryRoomOvernightTypes.h:112`), plus loose flags on the photo: `bHovered`, `bExpanded`, `bThrownToView`, `bThrowFlying`, `bTakenFromView`.
- Three "big photo" paths: `Expand/Collapse` (trigger), `ThrowToView` (`MemoryPhotoActor.cpp:2681`, target from `ThrowView::ComputeViewTarget`, which uses head + throw direction and knows nothing about walls or spaces), and the manager's focus mode (`FocusBlend`, sky dim, opacity of the other photos, `AMemoryRoomManager.cpp:987-1015`).
- There is no viewing-spot concept. Spaces differ only in home layout (`GetInterfaceLayout :5175`, `BuildHallwayPhotoTransform` in `Spaces.cpp:261`, `SetPhotoHome :745`) and in where the scroll goes.

## 7. Hands: what draws them

- `MemoryRoomMetaRig.cpp:174-203`: `UIsdkHandRigComponentLeft/Right` (Meta Interaction SDK), under a motion controller with the hand source. Its interactors are switched off (:199).
- `MemoryRoomMetaRig.cpp:87-94`: every `UXRDeviceVisualizationComponent` on the pawn is hidden, so nothing else draws hands if the Meta rig does not.
- The SDK shows a hand rig only while its data source is connected, and the hand source connects only while hands are the active input mode (comment at :61-64). Things to check live: whether the rig is built (log line near :158), whether its data source is connected, whether hand tracking is on in the project and manifest, and whether the hide loop catches the SDK rig.

## 8. Duplication

- Two scroll bindings (BP and the manager's legacy axis) and two locomotion bindings.
- Two wrist-attach searches: the menu (`:710-756`) and the wrist dial (`:227-258`).
- Three hover/press styles: menu actor, Pressable, photo.
- Three ways to make a photo big: expand, throw-to-view and focus mode.
- Haptics hard-wired to the right hand in the menu (:1251) and the dial (:561).
