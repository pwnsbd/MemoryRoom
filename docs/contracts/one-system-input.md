# Contract: one-system step 3, Input module (draft; dispatched after S2 merges)

Design: `docs/design/one-system/ARCHITECTURE.md` §1 and the module map (Input = module 1, depends only on Shared).
Kind: **behaviour step**. It waits for Pawan's headset verdict. Split into two builders:
- **S3a:** controllers, intents, legacy bindings removed.
- **S3b:** tracked hands folded in, plus the fist recognizer.

## Inputs

- Controllers: Enhanced Input only. The mapping context is **built in C++ by the component** (runtime `UInputAction`/`UInputMappingContext` objects), so the whole key table lives in one place in code. It is added at priority 100 when the pawn is possessed.
- Hands (S3b): `UHeadMountedDisplayFunctionLibrary::GetHandTrackingState`, the same call `HandInputComponent` uses today. The pinch/aim maths (`FMRHandFrame`, `FMRPinchRecognizer`, `FMRAimRay`) moves unchanged.

| Intent | Controller key (Quest Touch) | Hand (S3b) |
|---|---|---|
| Select L/R | `OculusTouch_{Left,Right}_Trigger_Click` | index pinch |
| Grab L/R | `OculusTouch_{Left,Right}_Grip_Click` | fist (new `FMRFistRecognizer`: four fingertips within `FistCurlCm` of the palm, on/off hysteresis, 0.1 s hold-lost grace like the pinch) |
| Back | `OculusTouch_Right_B_Click` | none (a second pinch on the open photo is handled by the Viewer) |
| Menu | `OculusTouch_Left_Y_Click` | palm-up summon (existing `TickSummon`, now on by default) |
| Move | `OculusTouch_Left_Thumbstick_2D` | none |
| Turn | `OculusTouch_Right_Thumbstick_X` | none |
| Scroll | `OculusTouch_Right_Thumbstick_Y` | none |
| Float | `OculusTouch_Left_X_Click` | none |

## Outputs (`Input/MemoryRoomInputComponent.h`)

- `const FMemoryRoomHandIntent& GetHand(EControllerHand Hand) const`. The existing struct gains `bGrabDown/bGrabPressed/bGrabReleased`. `Source` is Hand when that hand is tracked, Controller when its controller is tracked, otherwise None. Pressed/Released are true for exactly one frame.
- Point: the controller's ray comes from its aim pose (motion source `LeftAim`/`RightAim`, found once; the same components the Meta rig builds). The hand's ray comes from `FMRAimRay`.
- Multicast delegates `OnMenu`, `OnBack` and `OnFloat` fire **once per press**, however long the button is held. Test at hold lengths 0.05 s, 0.5 s and 2 s.
- `FVector2D GetMove()`, `float GetTurn()`, `float GetScroll()`.
- Debug readout behind `mr.Input.Debug 1`: a small text above the left wrist showing, per hand, the source, Select, Grab and the ray hit distance, plus the last Back/Menu.

## Temporary bridge (deleted in S10)

`App/MemoryRoomInputBridge` (an actor component the manager adds where it adds `HandInputComponent` today) reads the Input component and calls the old consumers. Input itself includes nothing above Shared.
- Select pressed → `SelectionComponent::ActivateHoveredPhoto(Hand)`
- Grab pressed/released → `GrabHoveredPhoto` / `ReleaseGrabbedPhoto`
- Move/Turn → the manager's `SetLocomotionMoveInput`/`SetTurnInput`
- Scroll → `AddScrollInput`
- Float → the manager's float toggle
- Menu → `MenuActor::ToggleMenu`
- Back → collapse the expanded photo, if any. Otherwise nothing.
- S3b only: hand intents → `SelectionComponent::SetPointerOverride`, so pinch reaches the same Activate path as the trigger, and fist reaches Grab.

## Deleted in this step

- `Config/DefaultInput.ini`: the six `+DefaultMappingContexts` lines (the five template contexts and `IMC_MemoryRoom`) and the legacy `ActionMappings` for `IA_ToggleMemoryRoomMenu` and `MemoryRoomToggleFloat`.
- `AMemoryRoomManager::BindScrollInput`, `BindLocomotionInput` and their axis/action names.
- `MemoryRoomMenuActor` `BindAction` + debounce.
- S3b: `Input/MemoryRoomHandInputComponent` (its logic now lives in the Input component).
- BP_VRPawn's input events become dead, because their context is no longer added. The graph is emptied in S10.

## Errors

- No controller and no tracked hand on a side: `Source = None`, all flags false, the ray zero-length. Consumers must ignore it.
- If the mapping-context subsystem is missing at possession, retry each frame until it appears, and log once.

## Performance budget

No per-frame heap allocation. One `GetHandTrackingState` call per hand per frame. No traces in Input (S3b deletes the palm-summon trace).

## Out of scope

The new interaction layer, the viewer, hand visuals, BP_VRPawn asset edits.

## Done-check

1. Automation tests: the fold-a-held-press rule at three hold lengths; the fist recognizer on/off with hysteresis and grace (S3b); Source arbitration; one-frame Pressed/Released. Test names `MemoryRoom.Input.*`.
2. `Tools/check_module_deps.py` passes with no new baseline lines from `Input/`.
3. Play session with `mr.Input.Debug 1` (Conductor): `InputToolset.ApplyInput` for trigger, grip, B, Y and the sticks shows the right intents, and Y held for 2 s toggles the menu once.
4. Headset (Pawan), in the Meadow, Hallway and Album Room: the trigger opens a photo wherever a photo is under the ray; B closes it; Y opens the menu once per press; the sticks move, turn and scroll. S3b: pinch does the same as the trigger, a fist grabs, palm up opens the menu.
