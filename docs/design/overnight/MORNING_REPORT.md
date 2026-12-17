# Overnight build, 2026-12-17: what to look at

Branch `integration/2026-12-17`, local only. **Not pushed and no pull request yet**: the push was blocked by the app's safety check as a possible leak of sensitive information. The play-session captures in `docs/design/overnight/renders/pie/` show your own photos (faces included); say whether to push them as they are or have them removed from the branch first. The merge to `main` waits for your headset verdict either way.
Nothing here has been seen in a headset or heard by a person. It was checked by automated tests and by desktop play sessions in the editor, with captures.

## Before you test

The editor is closed and the editor build is current, so open the project and play. To put it on the Quest, package as usual; the Album Room map and the new sounds are added to the cook list.

## Try these, in this order

1. **Start in the Meadow.** A cream paper card ahead and slightly left teaches three things: grab a photo, let go, open the menu. It shows once (`mr.FirstRun.Reset` brings it back).
2. **Photos are prints now.** Each has a cream paper border, a thin edge and a back. Grab one and turn it over.
3. **Open the menu (Y).** The glass is dark smoke and no longer see-through. Under Home there is a Space row: Meadow, Hallway, Album Room.
4. **Reload photos / pick a folder.** Prints turn face-down, stay on the vine as paper backs, and flip up as each picture arrives. No empty moment, no dark screen.
5. **Clothesline.** In the console: `mr.Meadow.Layout 1`. Two ropes between wooden posts, photos pegged on. `0` returns the vine. This is the answer to "the photos are just floating"; the vine stays the default until you choose.
6. **Album Room** (menu, Space row). You sit in an armchair facing a window wall onto green hills and mountains, fire on your right with crackle and flicker, whiskey glass on the side table. The album is on a stand in front of you with collage pages. Flick the thumbstick left or right to turn a page, or point at a lower page corner and pull the trigger. Take a photo off the page; let go and it returns to its place.
7. **Bare hands.** Put the controllers down. Point and pinch takes a photo into your hand; open the pinch and it goes home. Pinch right beside a photo to take it directly. A pinch also presses menu buttons. `mr.HandDebug 1` draws the rays.
8. **The scene as menu** (off by default; console `mr.Menu.Table 1`, then press Y). A small wooden table appears beside you in place of the panel: three postcards for the spaces (Meadow, Hallway, Album room), a lantern for time of day, a crate of prints to choose a folder, a bell to reload photos, a compass to reset the view, an arrow to jump to the newest. Point and press, or pinch. In the Meadow it stands ahead-left; in the Album Room it sits to the left of the armchair. Captures: `53_menu_table_eye_fixed.png`, `58_menu_table_albumroom_final.png`.
9. **Sound and touch.** New paper sounds for hover, pick up, settle, return and flip; page turns; pinch clicks; a whoosh on space change. Controller haptics are quiet by design (`mr.Feedback.HapticGain`, default 0.6).

## Switches (console)

| Switch | Default | What it does |
|---|---|---|
| `mr.Print.Enabled` | 1 | 0 = photos as before, no paper |
| `mr.Meadow.Layout` | 0 | 1 = clothesline |
| `mr.LoadFlow.Enabled` | 1 | 0 = reload as before |
| `mr.LoadFlow.Mode` | 0 | 1 = dark cover in place of the flip reveal |
| `mr.Feedback.Enabled` | 1 | 0 = old sounds only |
| `mr.Feedback.Haptics` | 1 | 0 = no haptics from the new system |
| `mr.Menu.GlassAlpha` | 0.88 | menu darkness, 0.3 to 1.0 |
| `mr.Hands.Enabled` | 1 | 0 = controllers only |
| `mr.Spaces.AlbumRoom` | 1 | 0 = Album Room cannot be chosen |
| `mr.Album.Enabled` / `mr.Album.Ambience` | 1 / 1 | the book; the fire sound and flicker |
| `mr.Album.SeatedEyeCm` | 120 | seated eye height in the Album Room |
| `mr.FirstRun.Enabled` | 1 | 0 = no hint cards |
| `mr.Menu.Table` | 0 | 1 = the menu table in place of the panel |

Built but **off** until you have felt them: `mr.Hands.Throw` (flick up to throw a photo large), `mr.Hands.PlaceInSpace` (leave a photo in the air), `mr.Hands.PageSwipe` (swipe a hand to turn a page), `mr.Hands.PalmSummon` (palm up + pinch opens the menu).

## What was checked, and how

- 49 of 49 automated tests pass (run headless after the last change).
- Editor build and game build both succeed with no errors.
- Desktop play sessions, captures in `docs/design/overnight/renders/pie/`:
  - `20_meadow_eye_view.png`: prints on the vine. `23_clothesline_eye_view.png`: clothesline.
  - `40_reload_fix_*.png`, `41_facedown_*.png`: the reload reveal, frame by frame.
  - `28_menu_close.png`: the dark menu. `30_album_seated_view.png`, `31_album_pages_top.png`, `08_albumroom_fire.png`: Album Room.
  - Meadow to Album Room and back: one photo manager in each map, the dark fade released both times.

## Not verified: needs you in the headset

- Whether Quest gives hand data with the current project settings, and whether a pinch also fires the controller grip event (which would double a grab).
- How everything feels: print size in the hand, seated height, book reach, page-turn speed, hint card size and placement, haptic strength.
- Every sound. Levels were set by measurement only.
- Frame rate on the device. Each print adds two small meshes; the Album Room is unbaked (dynamic lights).
- The 3D-photo button on a photo taken from the album, and the "throw it up to make it big" gesture, exist only behind the off switches above.

## Known gaps

- The menu table is built but kept off: it has no music-volume radio yet (no volume setting exists to call), "Choose folder" opens the panel's folder window, and nobody has used it in the headset. Whether your Y button reaches it depends on the pawn Blueprint calling the manager's menu toggle; if Y still opens the panel with `mr.Menu.Table 1`, that is the reason.
- Hallway as a separate map: not done. The Hallway is still a space inside the Meadow map.
- Album Room lighting is not baked; the Blender props need lightmap UVs first. Soft contact shadows under furniture do not draw on the mobile preview.
- Reveal speed: prints flip about 8 per second, so a full window of 41 takes about 5 seconds to finish. One number to tune.
- Six feedback events have no new sound yet and use the old cues (let go, scroll whoosh, menu hover, menu press, folder loaded, load cover).
- The Lingo dictionary was not reachable; the new names are listed in `docs/design/overnight/lingo-pending.md`.
- Your machine was short on memory all night (about 8 to 13 GB of commit free). Nothing crashed, and no system setting was changed.

## Things changed that were not created tonight

- 12 cabin-pack textures capped at 1024 px (for the Quest).
- `Config/DefaultGame.ini`: Album Room map and `/Game/Audio/Overnight` added to the cook.
- Existing sources: manager, selection component, photo actor, menu actor, sky button, theme asset, space subsystem, `MemoryRoom.Build.cs` (tests folder now compiles).
- Your uncommitted files (English Ivy assets, `Content/Audio/Music`) were left alone.
