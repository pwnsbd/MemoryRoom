import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Vector, Matrix
import mr_common as C
import geo as G

EXPORT = "export" in sys.argv
wood = C.mat("M_MR_Wood_Walnut", "#5A3E2B", 0.55)
brass = C.mat("M_MR_Brass", "#B08D57", 0.35, metal=1.0)

col = C.fresh_collection("MR_Stand")
TILT = math.radians(20)
TOPZ = 0.85      # top surface centre
BW, BD, BT = 0.64, 0.42, 0.022

parts = []
# --- slanted top: board + book ledge, built flat then tilted (reader at -Y)
board = C.box("board", col, (BW, BD, BT), (0, 0, -BT / 2), wood, bevel=0.004, segs=2)
lip = C.box("lip", col, (BW, 0.028, 0.032), (0, -BD / 2 + 0.014, 0.016 - 0.004), wood, bevel=0.005, segs=2)
# shallow back rail so the top reads as a crafted tray, not a plank
rail = C.box("rail", col, (BW - 0.04, 0.018, 0.010), (0, BD / 2 - 0.02, 0.005), wood, bevel=0.003, segs=2)
for o in (board, lip, rail):
    C.apply_all(o)
    o.data.transform(Matrix.Translation((0, 0, TOPZ)) @ Matrix.Rotation(TILT, 4, 'X'))
    parts.append(o)

# --- wedge block under the top
def under(y):
    return TOPZ + y * math.tan(TILT) - BT / math.cos(TILT) + 0.002
yw = 0.11
prof = [(-0.05, 0.735), (0.05, 0.735), (yw, under(yw) - 0.03), (yw, under(yw)), (-yw, under(-yw)), (-yw, under(-yw) - 0.015)]
wedge = G.extrude_profile_y("wedge", col, [(p[0], p[1]) for p in prof], -0.10, 0.10, wood)
C.add_bevel(wedge, 0.004, 2)
wedge.rotation_euler = (0, 0, math.radians(90))
C.apply_all(wedge)
parts.append(wedge)

# --- turned column
colp = [(0.0, 0.045), (0.048, 0.045), (0.048, 0.062), (0.040, 0.072), (0.031, 0.095), (0.029, 0.30),
        (0.027, 0.60), (0.029, 0.665), (0.036, 0.69), (0.044, 0.705), (0.044, 0.74), (0.0, 0.74)]
column = C.lathe("column", col, colp, steps=16, material=wood)
parts.append(column)
ring = C.cyl("ring", col, 0.034, 0.012, (0, 0, 0.68), verts=16, material=brass, bevel=0.002, segs=1)
parts.append(ring)

# --- cross base: two tapered bars + brass foot caps
for ang in (45, 135):
    bar_prof = [(-0.30, 0.010), (0.30, 0.010), (0.30, 0.030), (0.12, 0.050), (-0.12, 0.050), (-0.30, 0.030)]
    bar = G.extrude_profile_y(f"bar{ang}", col, bar_prof, -0.028, 0.028, wood)
    C.add_bevel(bar, 0.004, 2, angle=20)
    bar.rotation_euler = (0, 0, math.radians(ang))
    parts.append(bar)
    for s in (-1, 1):
        a = math.radians(ang)
        p = Vector((math.cos(a), math.sin(a), 0)) * 0.275 * s
        foot = C.cyl(f"foot{ang}{s}", col, 0.022, 0.010, (p.x, p.y, 0.005), verts=12, material=brass, bevel=0.002, segs=1)
        parts.append(foot)

stand = C.join(parts, "SM_MR_AlbumStand")
C.finish(stand, smooth_angle=40)
C.wrap_up("stand", ["MR_Stand"], [stand], export=EXPORT,
          weak="Pedestal on a cross base; the top tray is 64 x 42 cm, so a fully open 68 cm album overhangs 2 cm per side (on purpose, like a real lectern).",
          extra_views=[("front", 'ORTHO')])
