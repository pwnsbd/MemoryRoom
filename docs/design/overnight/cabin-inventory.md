# StylizedlogCabin_A1 inventory (recon, read-only)

Method: Asset Registry tags only. No asset or level was loaded, because free commit was 5.01 GB at the time (under the safe margin for mesh loads). Bounds are the registry `ApproxSize` (cm, X x Y x Z, rounded). Triangles are the registry total, which is LOD0 when a mesh has more than one LOD. Material slot names and exact per-slot materials were NOT read, only the slot count. Blueprint contents come from string scans of the .uasset files, so they are indicative, not exact. Total pack on disk: 579 MB.

## KEY FINDING
The pack is a **log-cabin shell kit plus landscape**. It has **no furniture**: no armchair, no sofa, no tables, no fireplace or stove, no books or shelves, no cups, glasses or bottles, no rugs. It has no Niagara systems, no fire or smoke effects, no sounds, and no fire material. Only the shell (walls, floor, roof parts, windows, door), hanging lamps, one candle, and outdoor props are usable. The level M_StylizedStudyLogCabin_A1 (14.6 MB) probably contains the furniture as level geometry or other packs, but those assets are not in /Game/StylizedlogCabin_A1.

## 1. Folder tree and counts (162 assets)
Classes: StaticMesh 55, Texture2D 38, MaterialInstanceConstant 26, Blueprint 18, Material 10, FoliageType_InstancedStaticMesh 8, LandscapeLayerInfoObject 3, World 2, MapBuildDataRegistry 2.

```
/Game/StylizedlogCabin_A1
  Cabin/                       StaticMesh 1 (SM_BackgroundView)
    BP/                        Blueprint 18
    Lights/                    StaticMesh 5
    Materials/                 Texture2D 27, Material 3, MaterialInstance 12
    Modular/                   StaticMesh 17
      SmallProps/              StaticMesh 15
  Landscape/                   StaticMesh 2 (SM_Ground_A1, SM_PlaneWaer_A1)
    LandscapeLayers/           LayerInfo 3
    Materials/                 Texture2D 7, Material 2, MaterialInstance 3
    Rocks/                     StaticMesh 6, FoliageType 3
    Vegetation/                StaticMesh 9
      FoliageType/             FoliageType 5
      Materials/               Material 5, MaterialInstance 11, Texture2D 4 (in Textures/)
  Levels/                      World 2 (M_Overview, M_StylizedStudyLogCabin_A1), BuiltData 2
```

## 2. Static meshes (55). Bounds in cm, tris = LOD0, LODs, Nanite
Nanite is off on every mesh that reports it. The Cabin meshes have no NaniteEnabled tag, so treat them as off. All Cabin meshes have 1 LOD. Slot count is in brackets.

**Structure: walls, floor, foundation (Cabin/Modular)**
| Mesh | Size X,Y,Z | Tris | Slots |
|---|---|---|---|
| SM_Floor_A1 | 300x300x0 | 512 | 1 |
| SM_WallFoundation_A1 | 300x36x70 | 2804 | 1 |
| SM_WallLog_A1 | 300x35x299 | 2656 | 1 |
| SM_WallLog_A2 | 300x52x305 | 1864 | 1 |
| SM_WallLog_A3 | 300x45x299 | 2036 | 1 |
| SM_WallLog_A4 | 150x35x299 | 972 | 1 |
| SM_WallLog_A5 | 300x24x299 | 1024 | 1 |
| SM_WallLog_A6 | 300x45x298 | 4224 | 1 |
| SM_WallLog_A7 | 300x52x305 | 488 | 1 |
| SM_WallLog_A8 | 150x24x299 | 264 | 1 |
| SM_WallMod_A1 | 900x10x489 | 3288 | 1 |
| SM_WallPlank_A1 | 301x29x300 | 1580 | 1 |
| SM_WallPlank_A2 | 301x29x201 | 1984 | 1 |
| SM_WallPlank_A3 | 301x29x200 | 1690 | 1 |
| SM_WallPlank_A4 | 300x24x299 | 256 | 1 |
| SM_WallPlank_A5 | 301x33x300 | 2840 | 1 |
| SM_WallSupport_A1 | 179x231x356 | 1744 | 1 |

Walls are a 300 cm grid, about 300 cm high. SM_WallMod_A1 is a 900 cm long, 489 cm high wall panel (likely the gable or a long wall).

**Beams, pillars, planks (Cabin/Modular/SmallProps)**
| Mesh | Size | Tris |
|---|---|---|
| SM_PillarLog_A1 | 56x56x343 | 740 |
| SM_PillarLog_A2 | 56x56x434 | 452 |
| SM_PillarLog_A3 | 56x56x527 | 1152 |
| SM_PillarLog_B1 | 298x56x56 | 960 |
| SM_PillarLog_B2 | 899x56x56 | 1408 |
| SM_Plank_A1 | 200x2x30 | 80 |
| SM_Plank_A2 | 300x2x30 | 100 |
| SM_Plank_A3 | 500x2x30 | 120 |

Roofs exist only as Blueprints (BP_Roof_A1..A4, built from SM_WallPlank_* and SM_PillarLog_B*), not as single meshes.

**Windows and door (SmallProps), 2 slots each (frame + glass)**
| Mesh | Size | Tris |
|---|---|---|
| SM_WindowsFrame_A1 | 179x45x181 | 408 |
| SM_Windows_A1 | 146x8x167 | 1720 |
| SM_Windows_A2 | 146x8x167 | 1720 |
| SM_Windows_B1 | 146x10x167 | 4246 |
| SM_Windows_B1_Frame | 146x9x167 | 1388 |
| SM_Windows_B1_Open | 134x4x87 | 2858 |
| SM_Door_A1 | 179x14x228 | 4934 |

No window is larger than about 1.5 x 1.7 m, and the largest opening frame is 1.8 x 1.8 m. Each is a single pane in one mesh. There is no panoramic window.

**Fireplace / stove, seating, tables, books, shelves, glass or bottles, rugs, fabric, decor: NONE in the pack.**

**Lamps and candles (Cabin/Lights)**
| Mesh | Size | Tris | Slots |
|---|---|---|---|
| SM_Candle_A1 | 16x17x25 | 4796 | 1 |
| SM_Light_A1 | 29x29x56 | 2830 | 2 |
| SM_ChainPendant_A1 | 48x48x56 | 5524 | 1 |
| SM_Chain_A1 | 6x6x46 | 5120 | 1 |
| SM_ChainFix_A1 | 19x2x9 | 360 | 1 |

These are heavy for their size (a 25 cm candle at 4.8k tris). Consider using them only as one hero object, or replace.

**Exterior and backdrop**
| Mesh | Size | Tris | Notes |
|---|---|---|---|
| SM_BackgroundView | 2280x2280x2000 | 34 | 34-tri backdrop shell, 1 slot. Possibly the mountain or sky backdrop used by the windows. Look at it in the editor before relying on it. |
| SM_Ground_A1 | 421x400x240 | 100 | 2 slots |
| SM_PlaneWaer_A1 | 100x100x0 | 2 | water plane, name typo is in the pack |
| SM_Rock_A1 / A2 / A3 | 236x302x129 / 402x413x492 / 370x468x276 | 2032 / 394 / 1808 | |
| SM_RockSmall_A1 / A2 / A3 | 33x54x26 / 31x37x26 / 30x47x16 | 302 / 394 / 254 | foliage types exist |
| SM_Bush_A1 / A2 | 708x781x353 / 905x766x623 | 746 / 1381 | 2 LODs |
| SM_Grass_A1..A4 | 234x198x201 | 56 each | foliage types exist |
| SM_Pine_A1 / A2 / A3 | ~3350x3300x5700 | 39658 / 39534 / 33534 | LODs 4 / 3 / 3, 2 slots, too heavy for Quest at LOD0 |

## 3. Materials, Blueprints, FX, audio
Parent materials (blend mode from registry):
- M_Master (Cabin): Opaque, DefaultLit. Used by all Cabin instances: MI_WallLog_A1, MI_WallPlank_A1/A2, MI_SmallProps_A1, MI_DoorWind_A1, MI_Lights_A1, MI_Rock_A1/A2.
- M_MasterGlass: Opaque, DefaultLit. Instances: MI_GlassEmissive_A1/A2. These are "glass" that is actually opaque with emissive.
- M_MasterGlassOP: **Translucent**, DefaultLit. Instances: MI_GlassOP_A1/A2. This is the real see-through glass.
- M_MasterGround, M_Landscape_A1, M_MasterBark, M_MaterWater: Opaque. M_MasterGrass: Masked. M_MasterLeaf: Masked with **TwoSidedFoliage** shading. M_MasterDecal: Translucent deferred decal (MI_DecalWater_A1).
- Not readable without loading: whether any is Used With Instanced Static Meshes, whether the emissive is fire-like, refraction. These need a follow-up when memory allows (load only the materials, not their textures).

Blueprints (18, all Actor-parent, no logic beyond placement):
- BP_LogCabin_A1: whole cabin assembled from the modular meshes (floor, walls, pillars, planks, foundation).
- BP_Roof_A1..A4, BP_Bridge_A1, BP_RiverDuct_A1, BP_LogFirewood_A1/A2: static-mesh assemblies (firewood stacks are made of SM_PillarLog_B*).
- BP_Door_A1: SM_Door_A1 on a scene root.
- BP_Windows_A1/A2: SM_WindowsFrame_A1 plus SM_Windows_A2 and a second window mesh.
- BP_Windows_B1: adds a BoxComponent with begin/end overlap events (opens the window, uses SM_Windows_B1_Open). Overlap events fire on pawns, check before using in VR.
- BP_light_A1..A5: SM_Light_A1 / SM_Candle_A1 / SM_ChainPendant_A1 / chains, plus a **PointLightComponent** (LightColor, IndirectLightingIntensity). These are the only lamps with real lights. Check each light's mobility, shadow and attenuation settings before baking on Quest.
- Niagara/particle systems: none. Sounds: none. Fire: none (no fire mesh, texture or system; MI_GlassEmissive and T_Lights_Emissive are the only emissive items).

## 4. Textures and memory (38 textures)
By resolution: **4096x4096: 32; 8192x8192: 3; 2048x2048: 2; 2000x2000: 1.**
Over 2K: 35 textures, all of them except T_MaskNoise_A1, T_MaskDecal_A1 (2048) and T_Leaf_A1 (2000).
**The 8K offenders (Cabin/Materials): T_SmallProps_A1_Diff, T_SmallProps_A1_Normal, T_SmallProps_A1_ORM** (8192, DXT1/BC5/DXT1). They are the atlas for the windows, door, pillars and planks (MI_SmallProps_A1).
Formats are PC (DXT1, BC5, DXT5). Quest will recompress to ASTC.
Memory estimate with mips (PC formats, at full res): about 637 MB for the whole pack, of which about 501 MB are the Cabin textures. The three 8K textures alone are about 171 MB. Estimated ASTC on Quest roughly 60 percent of that, so about 300 MB for the Cabin textures. That is too much for a Quest 3 room if used at full size.
Cabin 4K sets: T_WallLog_A1, T_WallPlank_A1, T_Glass, T_GlassLight, T_Lights (Diff/Normal/ORM, plus Emissive), T_DoorWind, T_Rock, T_Rock_A2. Landscape and vegetation: T_GrassA, T_DirtA, T_RockA, T_Grass_A1 (3 of them 4K), T_Leaf_A1, masks.
Recommendation: cap textures at 1024 or 2048 through a LOD bias or per-texture MaxTextureSize on Android, and downsize the three 8K atlas textures first. Do not edit the originals, use the platform override.

## 5. Mobile (Quest) concerns visible from the registry
- M_MasterGlassOP is **Translucent**, DefaultLit. On mobile this is a lit translucent surface. The windows are 2-slot meshes with glass, so the whole window wall uses translucency. Large translucent areas are costly on Quest. Prefer M_MasterGlass opaque-emissive or a simple unlit masked/translucent material.
- M_MasterLeaf uses **TwoSidedFoliage** shading and M_MasterGrass is Masked. The pine meshes (about 40k tris at LOD0) and grass are not suitable for the room. If the mountains come from the landscape or SM_BackgroundView, keep the vegetation out.
- The M_Master family uses ORM and Normal on 4K textures with no mobile fallback info visible. Complexity of M_Master is unknown (not loaded).
- Used With Instanced Static Meshes is unverified on M_Master, M_MasterGrass, M_MasterLeaf, M_MasterBark. It matters if the PCG/foliage scatter or HISM instances these (see project note 2026-12-16 on grey foliage). Check before scattering.
- Nanite is off on the pine meshes, good. Candle (4.8k tris) and pendant (5.5k) are unusually dense for small props.
- Lights in BP_light_A* are PointLightComponents, which on Quest should be Static or Stationary with a limited count.
- No Niagara or sound assets, so there is nothing to disable for Quest in those categories.

## 6. Kit list for the Album Room
Use from the pack:
- Walls: SM_WallLog_A1 (300x35x299) for solid walls, SM_WallLog_A4/A8 (150 wide) as half pieces, SM_WallMod_A1 (900x10x489) for a long or tall wall, SM_WallPlank_A1/A4 as an interior plank alternative.
- Floor: SM_Floor_A1 (300x300, 512 tris), tiled. SM_WallFoundation_A1 (300x36x70) as a baseboard or footing.
- Window wall: no panoramic window exists. Build a glass wall from a missing-wall frame using SM_PillarLog_A1..A3 (56x56 posts, 343 to 527 tall) and SM_PillarLog_B1/B2 (298 and 899 long horizontals) as mullions and lintels, and fill the openings with a translucent plane using MI_GlassOP_A1. SM_Windows_B1 (146x167) can be repeated as a series of panes if needed.
- Mountains: SM_BackgroundView (2280x2280x2000, 34 tris) as the backdrop shell. Verify its look in the editor. Otherwise use the Landscape pieces SM_Ground_A1 and SM_Rock_A*, or make a simple textured mountain card.
- Roof / ceiling: BP_Roof_A1..A4 (assemblies, costly) or build a ceiling from SM_Plank_A3 (500x2x30) strips and SM_PillarLog_B2 beams.
- Lamp: BP_light_A3 (SM_Light_A1 plus a point light) or SM_Light_A1 alone. Candle on the side table: SM_Candle_A1 (4.8k tris, heavy).
- Glass material: MI_GlassOP_A1 for translucent glass, MI_GlassEmissive_A1 for opaque emissive glass.
- Door: SM_Door_A1 or BP_Door_A1 if a door is needed at all.

MISSING and to be made from primitives or modelled (not in the pack):
- Armchair, side table, low table or lap stand: build from cubes/cylinders, wood from MI_WallLog_A1 or MI_WallPlank_A1 so it matches. An armchair is the hardest, probably worth a modelled asset or another pack.
- Fireplace and fire: no mesh, no stone material (MI_Rock_A1/A2 plus SM_Rock_A* can fake a stone surround), no flame mesh, no Niagara, no fire sound. Build a stone-box hearth from primitives with rock material; flames as a few emissive cards or a cheap flipbook; a flickering PointLight; BP_LogFirewood_A1/A2 for the stacked logs.
- Whiskey glass and bottle: no glass or bottle meshes. Make a cylinder with MI_GlassOP_A1.
- Photo album: primitives (two thin boxes plus a spine), with the project's photo material.
- Panoramic window: see above, built from pillars plus a translucent plane.
- Rug: a flat plane or box with a custom textured material (no fabric textures in the pack).
- Books and shelves: none.
- Sounds and ambient audio: none.

Free commit at the end of this recon: see the report message.
