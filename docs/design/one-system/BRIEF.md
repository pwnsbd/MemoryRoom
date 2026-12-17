# One system: input, interaction, viewer (fresh start, 2026-12-17)

## Where we are

Everything is on GitHub:
- `integration/2026-12-17`: the overnight build (PR #15 into main, waiting for the headset verdict).
- Five feature branches with PRs #16–#20 into that branch: no info card, tracked hands, throw-to-view, menu without auto folder browser, Meta-style pointer.
- `test/viewing-all`: all five combined. Editor + game build, 54/54 automation tests pass.

## What Pawan saw in the headset (2026-12-17, afternoon)

- Selecting works.
- Throwing does not work.
- He does not see his hands.
- The controller trigger does not work in places.
- He is not satisfied: "we are doing too many things and we are not thinking about the system altogether."

## What he asked for, in his words

- "It's one system. It's not like three different maps are using three different approaches. It's the same hand gesture in one, same controller gesture in one. So the whole code needs to follow that structure."
- "It's not like one small chunk of codes lying around different places doing their own thing."
- "Controller is just a controller that controls everything. Viewer is just a viewer that just views everything."
- New main gesture: point at a photo and pinch (or press the trigger), and it opens up big near a wall. Throwing and its explanation come later.

## What the redesign must do

1. **One input layer.** A single component on the pawn reads both the controllers and the tracked hands. It turns them into the same few intents: point (a ray), select press and release, grab press and release, back, menu. Trigger and pinch are the same intent. Nothing else in the game reads buttons or hand joints directly.
2. **One interaction layer.** It hit-tests the ray once a frame. It sends hover, select and grab to whatever is hit through one interface, which photos, menu buttons, menu-table objects, album pages and the wrist dial all implement. There is no per-space or per-actor input code.
3. **One viewer.** "Open this photo" means the same thing everywhere. The photo goes to a viewing spot near a wall (or the best open spot the current space offers) at a big size, facing the player. A second open or a back gesture closes it, and it goes home. Each space (Meadow, Hallway, Album Room) supplies only its layout and its viewing spot.
4. **Hands are visible.** The tracked hands draw whenever hands are tracked. Probe this live in the headset first (renderers and data-source state near the hands) before changing code.
5. **Remove the old paths.** When a piece moves into the new layers, delete the old per-place code. The selection component's private release logic, the hand input component's own pinch handling, the album book's own input and the menu table's own input all fold into the layers above.

## How to start

1. Map every place that reads controller buttons, the trigger, grip, thumbstick or hand joints today (SelectionComponent, HandInputComponent, MetaRig, MenuActor, MenuTable, AlbumBook, ManagerSpaces, BP_VRPawn). For each, note what it reads, what it does and in which space. This is the inventory.
2. Write the architecture (classes, interface, intent list, viewer API, what gets deleted) and agree it with Pawan before any code.
3. Probe the missing hands live in the headset with Pawan.
4. Build in small steps, each its own branch and PR, each checked in the headset.
