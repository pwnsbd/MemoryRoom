# Contract: image viewing (V1–V3)

Requested by Pawan on 2026-12-17 after his first headset look at PR #15. Each task is its own feature branch from `integration/2026-12-17` and its own PR into that branch. A headset verdict from Pawan blocks the merge of V2 and V3; V1 also changes what he sees, so it waits for him too.

## V1 — no info card under a held photo (branch `feature/no-photo-info-card`)

Pawan: "whenever I grab an image, there is this small thing that comes underneath it ... let's destroy that and keep the border photo album theme".

- Inputs: today `AMemoryPhotoActor` builds `MetadataRoot` + `MetadataPanelMesh` + `TitleText`, `DateText`, `LocationText`, `CaptionText` (MemoryPhotoActor.cpp ~1326-1342), fades them with `StartMetadataFade` / `SetMetadataAlpha`, fills them with `UpdateMetadataText` / `PopulateMetadataFromFilePath`, gated by `bShowMetadataPanel`.
- Output: those components, the fade, the text fill and `bShowMetadataPanel` are deleted. No panel, plane or text appears near any photo in any state (held, enlarged, browsing, in any space).
- Keep: the print border and the print back (including `PrintBackDate` on the back), the frame, everything else the photo does.
- If some other code reads a metadata field (title/date) for something else (sorting, the menu, the print back), keep the data, delete only the visuals.
- Errors: none new.
- Out of scope: any new way of showing photo info.
- Done-check: game target builds; `grep -n "MetadataPanel\|TitleText\|CaptionText\|StartMetadataFade" Source/` finds nothing; all existing automation tests that do not test the card still pass (tests that only test the card are deleted with it).

## V2 — real tracked hands (branch `feature/tracked-hands`)

Pawan: "Hand tracking should give us our actual hand moving around. We don't want like gloves ... We could use Meta's own hand tracking."

- Inputs: `UMemoryRoomMetaRigComponent` (Source/MemoryRoom/MemoryRoomMetaRig.cpp) builds only `UIsdkControllerRigComponentLeft/Right` with `EControllerHandBehavior::HandsOnlyAnimated`. Nothing draws the bare tracked hands. The Meta Interaction SDK plugin (`Plugins/MetaXRInteraction`, git-ignored) ships `UIsdkHandRigComponentLeft/Right` (Rig/IsdkHandRigComponent.h), whose `UIsdkHandVisualsRigComponent` draws `UIsdkHandMeshComponent` (TrackedHandVisual / SyntheticHandVisual) from the OpenXR hand joints.
- Output: when Pawan puts the controllers down, his own hands appear as Meta's standard tracked hand mesh, every finger following his real fingers, in the place of his real hands. When he picks a controller up, the controller hands come back (the SDK switches between hand and controller rigs). Never both at once on one side; never the stock device models.
- The SDK's own ray / poke / grab interactors on the hand rig stay deactivated, as on the controller rig: MemoryRoom's own pinch (`UMemoryRoomHandInputComponent`) stays the one interaction path. MemoryRoom pinch, point-and-pinch and menu presses must keep working.
- Follow how the plugin's own sample pawn sets up hand rigs (parent motion controller, motion source, any data-source / input context it needs); write in the code comment which sample it follows.
- Errors: if the hand rig classes fail to build, log once (LogMemoryRoom Warning) and keep the controller rig working.
- Out of scope: custom hand materials, gloves, hand shadows.
- Done-check: game target builds; in a desktop play session the pawn has exactly one `UIsdkHandRigComponentLeft` and one `...Right` with their interactors inactive; existing tests pass. Pawan's headset verdict decides the merge.

## V4 — the folder browser opens only when asked (branch `feature/menu-no-auto-folder`)

Pawan: "whenever I open a menu, the file system is on the side ... I did not even click file".

- Today: opening the menu (Y button, `ToggleMemoryRoomMenu` / `AMemoryRoomMenuActor`) also shows the folder browser window beside the panel without any press.
- Output: opening the menu shows only the menu panel. The folder browser appears only after a press on "Choose folder" (or its menu-table object), and closes when a folder is picked, when its close/back is pressed, or when the menu closes. Re-opening the menu starts with it closed again.
- First find WHY it opens (state left open from a previous session, default visibility, a save game, a first-run path, the menu table's "Choose folder" being pressed by the opening press itself, etc.) and fix the cause; write the cause in the commit message.
- Done-check: game target builds; an automation test (or a play-session check the builder scripts) shows: open menu → folder browser hidden; press Choose folder → shown; close menu, open again → hidden. Existing tests pass.

## V5 — Meta-style pointer instead of the arrow (branch `feature/meta-pointer`)

Pawan: "I don't like the arrow that is coming out of the controller. Use the Meta's own small point that they use in their own home."

- Today: a laser/arrow drawn from the controller (MemoryRoom's own pointer visuals in the selection component; the SDK rays are deactivated).
- Output, matching the Quest Home pointer: a short, thin ray from the controller (or pinch point for bare hands) that fades from soft white near the hand to transparent within about 25 cm, and a small round cursor dot (about 1.2 cm across at 1 m, scaled with distance so it looks the same size) lying flat on whatever it points at. The dot shrinks slightly and brightens while the trigger / pinch is pressed. No arrowhead, no full-length beam. When pointing at nothing, only the short fading ray shows.
- Prefer the Meta Interaction SDK's own ray cursor / ray visual assets if the plugin ships them (check `Plugins/MetaXRInteraction/Content` for ray, cursor, pointer materials and meshes); otherwise build it with a plane + a simple translucent unlit material.
- Hit testing, selection and every existing interaction stay exactly as they are; this is visuals only.
- Done-check: game target builds; existing tests pass; a play-session capture shows the dot on a photo and on the menu with no arrow. Pawan's headset verdict decides the merge.

## V3 — throw a photo to view it at a distance (branch `feature/throw-to-view`)

Pawan: "When I grab on something and I throw it, it should be viewed in a distance." Original brief: "throw it up in this space, it becomes a big picture ... if I pinch and pull it back, the whole photo should come back".

- Inputs: release classification `FMemoryRoomReleaseClassifier` (Interaction/MemoryRoomReleaseLogic.h), CVar `mr.Hands.Throw` (default 0), `AMemoryPhotoActor::EndHeld(Kind, VelocityCmS)` which ignores the velocity; `ThrowEnlarge` only sets state `Enlarged`. Controller release in MemoryRoomSelectionComponent.cpp ~2009, hand release in MemoryRoomHandInputComponent.cpp ~384, album in Album/MemoryRoomAlbumBookActor.cpp ~603.
- Throw = release speed ≥ 100 cm/s with the horizontal part of the velocity pointing away from the head (dot of horizontal velocity direction with the head→hand horizontal direction ≥ 0.3). No upward-speed requirement. Slower releases behave exactly as today (let go → goes home).
- Output on a throw:
  - The photo flies, in the thrown direction, to a viewing spot 250 cm from the head (horizontal), at eye height plus a vertical offset that follows the throw's upward angle, clamped to ±25°. The flight lasts 0.55 s and eases out. The photo starts in the throw direction (no snap backwards).
  - On arrival it is upright, facing the head, and enlarged so the print is 110 cm wide, border included (aspect kept).
  - It stays there until grabbed again (state `Enlarged`). Grabbing it again (controller grip, or point-and-pinch) brings it into the hand at normal held size; a gentle release then sends it home (to its vine / line / album page) as today.
  - One thrown photo at a time: throwing a second sends the first home.
  - Same behaviour for controller grip release, bare-hand pinch release, and album photos (an album photo thrown goes home to its page when released gently later).
- `mr.Hands.Throw` defaults to 1. With 0, everything behaves as before this change.
- Math lives in a pure function (e.g. `MemoryRoomThrowView::ComputeViewTarget(HeadLocation, HeadForward, ReleaseLocation, VelocityCmS, PhotoAspect) -> FTransform + scale`) so tests cover it without a world.
- Errors: no head (no camera) → fall back to today's let-go behaviour.
- Perf: no per-frame allocation during flight.
- Out of scope: physics simulation, the 3D-photo button, placing photos freely in space.
- Done-check: game target builds; new automation tests cover: speed below threshold → not a throw; throw toward the head → not a throw; target 250 cm away horizontally in the thrown direction; vertical angle clamped to 25°; target faces the head; print width 110 cm. Every existing test passes. Pawan's headset verdict decides the merge.
