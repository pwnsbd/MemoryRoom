# MemoryRoom overnight props

Made in Blender 5.3 (scripts in `../scripts/`, working file `../MemoryRoom_Props.blend`, scene `MemoryRoom_Overnight`).
Every FBX: metres in Blender exported with FBX_SCALE_ALL (1 m = 100 Unreal cm), forward -Y, up Z, smoothing Face, mesh only, transforms applied, smart-project UVs in channel 0.
Materials are plain Principled BSDF colours; rebuild them in Unreal by slot name (colours below are sRGB hex).
Check renders: `docs/design/overnight/renders/props/<prop>_<view>.png` (three-quarter with a 170 cm grey-blue reference box, side and top orthographic, plus a detail view for small props).

**Not verified:** none of these has been imported into Unreal or seen in the headset. The FBX files were re-imported into an empty Blender scene (`scripts/verify_fbx.py`): sizes, triangle counts, slots and identity transforms match the table. EEVEE preview renders read lighter than the hex colours, and the liquids are hidden by the refracting glass in the glasses/jar renders (their fit inside the glass was checked by numbers only). Lightmap UVs are not authored (let Unreal generate channel 1).

## Photo album (closed + open set + turning page)

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_AlbumClosed | SM_MR_AlbumClosed.fbx | 34.3 x 30.2 x 4.2 | 1254 | M_MR_AlbumCloth, M_MR_Leather, M_MR_PageBlack |
| SM_MR_AlbumOpen_Left | SM_MR_AlbumOpen_Left.fbx | 35.2 x 30.2 x 1.8 | 396 | M_MR_AlbumCloth, M_MR_Leather, M_MR_PageBlack |
| SM_MR_AlbumOpen_Right | SM_MR_AlbumOpen_Right.fbx | 33.1 x 30.2 x 1.7 | 288 | M_MR_AlbumCloth, M_MR_Leather, M_MR_PageBlack |
| SM_MR_AlbumPage | SM_MR_AlbumPage.fbx | 32 x 28 x 0.9 | 68 | M_MR_PageBlack |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_AlbumCloth | `#3E4A3D` | 0.85 | 0.0 |
| M_MR_Leather | `#5A3A26` | 0.5 | 0.0 |
| M_MR_PageBlack | `#1E1B18` | 0.9 | 0.0 |

**Pivot:** Closed: hinge line at the spine, mid-thickness (book spans x 0 to +33.4 cm, spine bulges to -0.9 cm; head of the book is +Y, front cover +Z). Open set (Left, Right, Page): shared origin on the hinge line at the bottom of the gutter; page surfaces rise to z = +0.8 cm away from the gutter. The turning page rests on the right block; rotate it about local Y by 0 to -180 deg to turn it onto the left block.

**Known weaknesses:** No deboss geometry for the title (the leather label on the front cover is where the gold-foiled folder name goes, as a decal or material). Page block is one solid; leaf lines on the edges should come from the material. The turning page rest pose follows the gutter curve; bending it while it turns is left to a vertex shader or morph (8 width segments, dense near the spine).

## Album stand / lectern

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_AlbumStand | SM_MR_AlbumStand.fbx | 64 x 46 x 92.6 | 1532 | M_MR_Wood_Walnut, M_MR_Brass |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Wood_Walnut | `#5A3E2B` | 0.55 | 0.0 |
| M_MR_Brass | `#B08D57` | 0.35 | 1.0 |

**Pivot:** Floor, centre of the column. The top tilts 20 deg down toward -Y (the reader sits at -Y); top surface centre at (0, 0, 85 cm); the book ledge runs along the low edge.

**Known weaknesses:** Pedestal on a cross base; the top tray is 64 x 42 cm, so a fully open 68 cm album overhangs 2 cm per side (on purpose, like a real lectern).

## Armchair

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_Armchair | SM_MR_Armchair.fbx | 84 x 84.1 x 104.8 | 2664 | M_MR_Leather_Saddle, M_MR_Wood_Walnut |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Leather_Saddle | `#6B3E26` | 0.45 | 0.0 |
| M_MR_Wood_Walnut | `#5A3E2B` | 0.55 | 0.0 |

**Pivot:** Floor, centre of the seat footprint, front of the chair faces -Y.

**Known weaknesses:** Leather wingback built from bevelled solids: no seams, piping or buttoning in the geometry (put stitching/creases in the normal map). Parts interpenetrate (hidden), so lightmap UVs need a generated channel in Unreal.

## Stone fireplace + logs + flame cards

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_Fireplace | SM_MR_Fireplace.fbx | 199 x 91 x 161.9 | 3958 | M_MR_Stone, M_MR_Wood_Beam, M_MR_Soot |
| SM_MR_FireLogs | SM_MR_FireLogs.fbx | 56.6 x 34 x 26.3 | 588 | M_MR_Wood_Bark, M_MR_Wood_EndGrain, M_MR_Iron |
| SM_MR_LogStack | SM_MR_LogStack.fbx | 51.1 x 42 x 35.2 | 612 | M_MR_Wood_Bark, M_MR_Wood_EndGrain |
| SM_MR_Flame_A | SM_MR_Flame_A.fbx | 24 x 24 x 46 | 4 | M_MR_Flame |
| SM_MR_Flame_B | SM_MR_Flame_B.fbx | 20.8 x 20.8 x 34 | 4 | M_MR_Flame |
| SM_MR_Flame_C | SM_MR_Flame_C.fbx | 19.1 x 19.1 x 30 | 4 | M_MR_Flame |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Stone | `#8C8276` | 0.85 | 0.0 |
| M_MR_Wood_Beam | `#4A3A2C` | 0.7 | 0.0 |
| M_MR_Soot | `#1E1915` | 0.95 | 0.0 |
| M_MR_Wood_Bark | `#4B3B2D` | 0.9 | 0.0 |
| M_MR_Wood_EndGrain | `#B08A5E` | 0.8 | 0.0 |
| M_MR_Iron | `#2B2A28` | 0.6 | 0.8 |
| M_MR_Flame | `#FF9A4D` | 0.5 | 0.0 |

**Pivot:** All six meshes share one origin: floor level, centred on the opening, on the wall plane (back face of the surround, y = 0); the fire faces -Y. Surround 180 x 45 x 150 cm plus a 196 cm oak mantel on top; opening 90 x 70 cm with the firebox floor at 10 cm; hearth flags 200 x 46 cm in front. Log stack sits to the right of the surround (x = +99 to +150 cm).

**Known weaknesses:** Stones are chamfered blocks (reads as dressed fieldstone, not rounded river stone); per-stone tint is in vertex colour 'Col' (multiply it in the Unreal material). Firebox is a one-sided inward shell, open at the front only. Flame cards: each plane has its own 0-1 UV for a flipbook; double-sided material needed.

## Side table

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_SideTable | SM_MR_SideTable.fbx | 42 x 42.3 x 55.2 | 1000 | M_MR_Wood_Walnut |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Wood_Walnut | `#5A3E2B` | 0.55 | 0.0 |

**Pivot:** Floor, centre of the table.

**Known weaknesses:** Tripod with a lower shelf; no drawer. Top is 42 cm across (artist asked 40).

## Whiskey tumbler + milk glass (kid mode)

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_Tumbler | SM_MR_Tumbler.fbx | 8.2 x 8.2 x 9 | 256 | M_MR_Glass |
| SM_MR_TumblerWhiskey | SM_MR_TumblerWhiskey.fbx | 7.3 x 7.3 x 2 | 96 | M_MR_Whiskey |
| SM_MR_MilkGlass | SM_MR_MilkGlass.fbx | 7 x 7 x 12.5 | 384 | M_MR_Glass |
| SM_MR_MilkLiquid | SM_MR_MilkLiquid.fbx | 6.2 x 6.2 x 8.7 | 144 | M_MR_Milk |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Glass | `#E9EEF0` | 0.04 | 0.0 |
| M_MR_Whiskey | `#A8641E` | 0.08 | 0.0 |
| M_MR_Milk | `#F4F1EA` | 0.3 | 0.0 |

**Pivot:** Each glass and its liquid share one origin: centre of the glass base (put it on the table top at z = 55 cm).

**Known weaknesses:** Glass needs a translucent or masked material in Unreal (costly on Quest); a cheap option is an opaque, very glossy dark-glass material with the liquid as the main read. Liquid surfaces are flat discs sitting inside the glass walls (0.2 mm clearance).

## Clothes peg + clothesline post

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_Peg | SM_MR_Peg.fbx | 1.2 x 1.4 x 7.2 | 164 | M_MR_Wood_Peg, M_MR_Steel |
| SM_MR_ClotheslinePost | SM_MR_ClotheslinePost.fbx | 62 x 9.7 x 222.5 | 618 | M_MR_Wood_Weathered, M_MR_Iron |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Wood_Peg | `#C9A878` | 0.7 | 0.0 |
| M_MR_Steel | `#8C8C88` | 0.4 | 1.0 |
| M_MR_Wood_Weathered | `#7A6A55` | 0.85 | 0.0 |
| M_MR_Iron | `#2B2A28` | 0.6 | 0.8 |

**Pivot:** Peg: modelled in use (tail up, jaw down, the two halves at -Y and +Y so it straddles a print facing -Y); origin at the rope notch in the jaw, 1.5 cm above the jaw tip, so place it on the rope point. Post: ground centre; crossbar 62 cm along X at 193 cm, eye hooks under its ends at 188 cm.

**Known weaknesses:** Peg spring is a coil cylinder plus two wire strips in the grooves (reads at arm's length, not in close-up). The post is 220 cm out of the ground; the artist's spec is 190 cm with the rope at 178 cm, so either sink it 30 cm or scale it. Eye hooks hang at 188 cm.

## Oval woven rug

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_Rug | SM_MR_Rug.fbx | 200 x 140 x 1 | 2876 | M_MR_Wool_Oat, M_MR_Wool_Rust, M_MR_Wool_Moss |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Wool_Oat | `#B8A58C` | 0.95 | 0.0 |
| M_MR_Wool_Rust | `#7A4632` | 0.95 | 0.0 |
| M_MR_Wool_Moss | `#5F634A` | 0.95 | 0.0 |

**Pivot:** Floor, rug centre.

**Known weaknesses:** Braided cabin rug as a stadium oval (straight centre line, equal-width bands), so its ends are rounder than a true ellipse. Band colour comes from 3 material slots; the braid texture itself should come from a tiling normal map along each band.

## Radio, firefly jar, wooden crate (optional extras)

| Mesh | File | Size X x Y x Z (cm) | Triangles | Material slots |
|---|---|---|---|---|
| SM_MR_Radio | SM_MR_Radio.fbx | 28 x 15.8 x 18 | 980 | M_MR_Wood_Walnut, M_MR_Fabric_Grille, M_MR_Brass |
| SM_MR_FireflyJar | SM_MR_FireflyJar.fbx | 10 x 10 x 19.9 | 1304 | M_MR_Glass, M_MR_Iron, M_MR_Twine |
| SM_MR_Crate | SM_MR_Crate.fbx | 50 x 35 x 15 | 660 | M_MR_Wood_Pine |

| Material | Colour | Roughness | Metallic |
|---|---|---|---|
| M_MR_Wood_Walnut | `#5A3E2B` | 0.55 | 0.0 |
| M_MR_Fabric_Grille | `#8C7A5E` | 0.95 | 0.0 |
| M_MR_Brass | `#B08D57` | 0.35 | 1.0 |
| M_MR_Glass | `#E9EEF0` | 0.04 | 0.0 |
| M_MR_Iron | `#2B2A28` | 0.6 | 0.8 |
| M_MR_Twine | `#B9A27C` | 0.9 | 0.0 |
| M_MR_Wood_Pine | `#A07A52` | 0.75 | 0.0 |

**Pivot:** Each: centre of its base, at the contact surface. Radio front (grille, dial, knob) faces -Y.

**Known weaknesses:** Radio: grille cloth and dial face share M_MR_Fabric_Grille (the dial wants its own printed texture later). Jar: hollow glass with 3.5 mm walls; fireflies are particles to place inside, lid is solid. Crate: slats are separate overlapping solids, no nails.

