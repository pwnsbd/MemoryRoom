# Album Room build log (task M1, overnight 2026-12-16/17)

Map: `/Game/Maps/AlbumRoom` (`Content/Maps/AlbumRoom.umap`), saved. World Settings game mode = `BP_MemoryRoomGameMode_C`. No level blueprint logic, no manager actor (a later task places it). 152 actors.

Coordinates: origin = the seat on the floor, player faces +X, seated eye at z 120. Room interior x -300..450, y -300..300 (logs bulge in to about ±289), ceiling 340 with three log beams (bottom at 284).

## Anchors for code (exact labels)
| Label | Class | Location (cm) | Rotation | Notes |
|---|---|---|---|---|
| `PlayerStart_AlbumSeat` | PlayerStart | 0, 0, 0 | yaw 0 | floor level at the seat, facing +X |
| `AlbumRoomSeat` | TargetPoint (tag `AlbumRoomSeat`) | 0, 0, 0 | yaw 0 | "empty actor" for code |
| `AlbumStandAnchor` | TargetPoint (tag `AlbumStandAnchor`) | 50, 0, 85 | pitch 20 (`Rotator(roll=0, pitch=20, yaw=0)`) | top surface of the lectern; local +Z = page normal tilted 20° toward the seat, local +X runs up the slope |

The open album sits on the anchor: `AR_Album_Left` / `AR_Album_Right` (SM_MR_AlbumOpen_Left/Right) at the anchor location, world rotation (pitch 0, yaw 90, roll 20) = anchor rotation composed with a local yaw of 90°. Attaching to the TargetPoint failed from Python, so they are NOT attached; code that moves the stand must move them too (or attach at runtime).

Photo stage volume (3 m wide x 2 m high x 1.5 m deep, centred x 250, z 150) is empty: nothing between x 175..325, y ±150, z 50..250 (only the window fill light actor at 390, 0, 190, which has no geometry).

## What is placed
- **Shell** (pack meshes, `StylizedlogCabin_A1`): `AR_Floor_*` (6 x SM_Floor_A1), `AR_Ceiling_*` (6, flipped), `AR_WallLeft_0..2`, `AR_WallRight_0..2`, `AR_WallBack_0..1` (SM_WallLog_A1), `AR_TopLog*`, `AR_Beam_0..2`, `AR_CornerPost_0..1`, `AR_UnderFloor` (dark plate closing floor/wall seams).
- **Window wall** (x 450): `AR_WindowSill`, `AR_WindowLintel` (SM_PillarLog_B2), `AR_Mullion_0..3` (SM_PillarLog_A1 at y -300, -100, 100, 300). Opening z 56..284, 600 wide in three bays. No glass pane (open frame).
- **Outside**: `AR_BackdropSky` (engine sphere r 6000 cm, `M_AR_Backdrop`, collision off, no shadow), `AR_OutsideGround` (plane at z -250, `MI_AR_GroundFar`, collision off), `AR_Pine_00..13` + `AR_PineSkirt_00..13` (cones, `MI_AR_PineFar`, unlit, collision off) 22-52 m out, clustered left and right.
- **Props (real FBX from SourceArt/Overnight/Props)**: `AR_AlbumStand` (50,0,0 yaw 90), `AR_Armchair` (-12,0,0 yaw -90), `AR_SideTable` (8,64,0), `AR_Tumbler` + `AR_TumblerWhiskey` (12,60,55.2), `AR_Rug` (20,0,0.2), `AR_Fireplace` + `AR_FireLogs` + `AR_LogStack` + `AR_Flame_A/B/C` (all at 100,292,0 yaw 180; the FBX "faces -Y" comes into Unreal facing +Y, hence the yaw), `AR_Album_Left/Right`.
- **Still primitives (placeholders)**: `AR_Fire_Breast` (chimney breast above the mantel, cube with `M_AR_Fieldstone`), `AR_Fire_EmberBed` (emissive plane in the firebox), shelf (`AR_Shelf_*`, 6 album spines `AR_AlbumSpine_1..6` on the eye-height shelf at z 134, 40 filler books `AR_Book_00..39`), floor lamp (`AR_Lamp_Foot/Pole/Shade`), blob shadows `AR_Blob_*` (modulate planes).

## Lighting (NOT baked)
All lights Movable, no shadows. Not baked by choice: Table talk decision 2 (unbaked tonight) and free commit was ~4 GB for most of the session. Preview platform was disabled again at the end (`EditorSubsystemBlueprintLibrary.disable_preview_platform()`, confirmed `None`).
- `AR_FireLight` point (100,228,45), 10 cd, colour (1.0,0.55,0.25), radius 600. **No flicker yet**: the flames animate in their material, the light is static. Code should drive ±12% (artist spec) / crackle-synced spikes.
- `AR_WindowFill` point (390,0,190), 3 cd, cool (0.78,0.87,1.0), radius 900.
- `AR_ReadingLamp` spot from the lamp shade to the album, 28 cd, cone 30°.
- `AR_ShelfLight` point (60,-200,240), 4 cd, warm, radius 320.
- `AR_SkyLight` movable 0.3. `AR_PostProcess` unbound (exposure min/max 1; Quest has r.MobileHDR 0 so exposure does not apply there).
- The directional sun was tried and removed (it added nothing indoors and costs CSM on Quest).
Light values were tuned for r.MobileHDR=0 (no tonemapper): renders were judged with the Android_OpenXR preview ON.

## Renders (docs/design/overnight/renders/albumroom/)
Best current set: `10_a_forward`, `11_b_fire`, `10_c_left`, `10_d_stand`, `10_e_plan`, `11_f_wide_back`. Earlier passes 01-09 show the iterations (01-02 are without the mobile preview and overexposed).

## Free commit readings
12.9 GB at start; 12.8 after the new level; dropped to 2.45 GB right after switching to the Android preview (shader compile plus an unrelated `cl` C++ compile; nothing was loaded then), recovered to ~4.0, 6.2 at prop import, 10.8 GB at the end.

## Known weaknesses
- Chimney breast uses a procedural Voronoi stone that is more cartoon than the dressed stone of the fireplace FBX.
- Pines are cones; the view is pleasant but simple. The backdrop is a procedural unlit material (~430 pixel instructions): fine on a window's area, could be baked to a texture later.
- Shelf books are 40 separate cubes (draw calls); merge them into one mesh before shipping. Shelf and lamp are primitives.
- Fire light does not flicker; the three flames share one seed so they move in sync.
- Album pages are plain black (photos come from code). Album Left/Right not attached to the anchor.
- Unbaked: no contact shadows except blob quads, no bounce. Firebox interior reads light because the fire light is close.
- Not checked in a play session (no PIE tonight) or headset.

## Project dictionary (for Lingo)
| Area | Name | Kind | Path / note |
|---|---|---|---|
| AlbumRoom | AlbumRoom | scene | /Game/Maps/AlbumRoom |
| AlbumRoom | PlayerStart_AlbumSeat | spawner | PlayerStart at the seat |
| AlbumRoom | AlbumRoomSeat | trigger/anchor | TargetPoint, tag AlbumRoomSeat |
| AlbumRoom | AlbumStandAnchor | anchor | TargetPoint, tag AlbumStandAnchor, pitch 20 |
| AlbumRoom | AR_FireLight | component (light) | flicker target |
| AlbumRoom | M_AR_Solid | asset | /Game/AlbumRoom/Materials/M_AR_Solid (Color, Roughness, Metallic, EmissiveStrength) |
| AlbumRoom | M_AR_SolidVC | asset | same with vertex-colour multiply (used by M_MR_Stone) |
| AlbumRoom | M_AR_Backdrop | asset | unlit procedural mountains/sky (param Brightness) |
| AlbumRoom | M_AR_Fire | asset | additive unlit procedural flame (param Intensity); M_MR_Flame is its instance |
| AlbumRoom | M_AR_BlobShadow | asset | modulate contact shadow (param Darkness) |
| AlbumRoom | M_AR_Fieldstone | asset | procedural stone (world space) |
| AlbumRoom | M_AR_UnlitScenery | asset | unlit scenery with haze; MI_AR_PineFar, MI_AR_GroundFar |
| AlbumRoom | M_AR_GlassSimple | asset | translucent unlit fresnel glass; M_MR_Glass is its instance |
| AlbumRoom | M_MR_* (19) | asset | /Game/AlbumRoom/Materials, named after the FBX slots (README colours) |
| AlbumRoom | MI_AR_* (23) | asset | /Game/AlbumRoom/Materials (spines, oak, walnut, ember, lamp shade, ...) |
| AlbumRoom | SM_MR_* (18) | asset | /Game/AlbumRoom/Meshes (album set, stand, armchair, fireplace, logs, flames, rug, side table, tumbler, whiskey, milk glass/liquid) |

Pack textures changed (max_texture_size 1024, saved): T_WallLog_A1_*, T_WallPlank_A1_*, T_Rock_*, T_SmallProps_A1_* (Diff, Normal, ORM). No pack mesh was rebuilt or resaved.
