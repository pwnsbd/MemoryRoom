# Memory Room architecture

Branch `refactor/layers-hallway-wrist-dial` starts splitting the 5,600-line
`AMemoryRoomManager` into four layers, and adds the infinity hallway and the
wrist dial. The full plan, with sketches, is the "Memory Room plan" doc.

## The four layers

| Layer | Folder | Holds | Depends on |
|---|---|---|---|
| Core | `Source/MemoryRoom/Core` | Pure C++ maths: where each photo slot sits for a scroll position. No actors, no engine objects. | CoreMinimal only |
| Space | `Source/MemoryRoom/Space` | Which space you are in (meadow or hallway), the dip-to-dark fade, the hallway room, the saved choice. | Core |
| Input | `MemoryRoomSelectionComponent`, `MemoryRoomPressable.h` | Pointing, grabbing, pressing. Presses anything that implements `IMemoryRoomPressable`. | nothing above it |
| Scene actors | `WristDial`, the photo, sky, dust and menu actors | What you see and touch. | Core, Space, Input |

`AMemoryRoomManager` still owns the photo list, loading and per-frame layout.
It now asks a layout (`FMemoryRoomSpiralLayout` or `FMemoryRoomHallwayLayout`)
for each slot instead of doing the maths inline.

## What is in this branch

1. **Core layouts.** `IMemoryRoomLayout` with `FMemoryRoomLayoutSlot`. The
   meadow spiral moved here unchanged (`FMemoryRoomSpiralLayout`). The hallway
   is `FMemoryRoomHallwayLayout`: photos alternate left and right walls, and
   scrolling moves the frames past you while you stand still.
2. **Spaces.** `UMemoryRoomSpaceSubsystem` (world subsystem) switches spaces
   behind a short fade to dark and back (`AMemoryRoomFadeActor`, a card in front
   of the eyes, because Quest runs with `r.MobileHDR=False` and post-process
   fades do not show). `AMemoryRoomHallwayActor` is a closed gallery room built
   from engine cubes, placed 500 m below the meadow; the pawn moves there while
   the screen is dark. The choice and Still mode are saved in slot
   `MemoryRoomSpace`.
   A hand-built meadow map can place one `AMemoryRoomMeadowAnchor` (`Space/`): its
   XY and yaw set where the player stands and faces, and the photo spiral centres
   there. With no anchor the Manager's own location is used, as before.
3. **Hallway stepping** (`Space/MemoryRoomManagerSpaces.cpp`). Right stick
   forward or back moves one pair of frames. Movement eases over 0.6 s, or in
   Still mode the frames dissolve to the next pair. Walking and smooth turning
   are off in the hallway.
4. **Wrist dial** (`WristDial/MemoryRoomWristDialActor`). One paper disc on the
   left controller replaces the three pucks (`bUseWristDial`, on by default).
   Point and pull the trigger on it to fan out five photo-paper cards: Space,
   Album, Light, Still, Tidy. Prints develop in when the fan opens.

## Not yet done (next rounds)

- Texture cache, library and settings subsystems out of the manager.
- Locomotion as its own component.
- The glass menu restyled as paper (the Album card opens the current menu).
- Opening the dial with a palm-up wrist turn, and pressing cards by touch.
- Removing flight.
