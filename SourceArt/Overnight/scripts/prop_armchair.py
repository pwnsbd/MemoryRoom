import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Vector, Matrix
import mr_common as C
import geo as G

EXPORT = "export" in sys.argv
leather = C.mat("M_MR_Leather_Saddle", "#6B3E26", 0.45, coat=0.15)
wood = C.mat("M_MR_Wood_Walnut", "#5A3E2B", 0.55)

col = C.fresh_collection("MR_Armchair")
P = []
R = math.radians
# plinth / seat frame
P.append(C.box("plinth", col, (0.80, 0.765, 0.19), (0, -0.0175, 0.255), leather, bevel=0.025, segs=2))
# seat cushion: top at 42 cm, slight front overhang
P.append(C.box("seat", col, (0.585, 0.70, 0.105), (0, -0.045, 0.372), leather, bevel=0.04, segs=4))
# arms: panel + rolled top
for s in (-1, 1):
    P.append(C.box(f"arm{s}", col, (0.105, 0.74, 0.43), (s * 0.3475, -0.02, 0.385), leather, bevel=0.02, segs=3))
    roll = C.cyl(f"roll{s}", col, 0.068, 0.76, (s * 0.352, -0.025, 0.60), verts=16, material=leather,
                 bevel=0.025, segs=3, rot=(R(90), 0, 0))
    P.append(roll)
# back panel, raked 7 deg
back = C.box("back", col, (0.80, 0.13, 0.74), (0, 0.33, 0.66), leather, bevel=0.03, segs=3)
back.rotation_euler = (R(-7), 0, 0)
P.append(back)
# back cushion, raked 11 deg
bc = C.box("backcush", col, (0.585, 0.13, 0.54), (0, 0.235, 0.70), leather, bevel=0.05, segs=4)
bc.rotation_euler = (R(-11), 0, 0)
P.append(bc)
# wings (profile in side view: profile-x = world y)
wing = [(0.40, 0.60), (0.405, 1.00), (0.37, 1.035), (0.31, 1.048), (0.25, 1.045), (0.19, 1.032), (0.14, 1.01),
        (0.10, 0.98), (0.07, 0.94), (0.05, 0.89), (0.038, 0.83), (0.036, 0.77), (0.045, 0.71), (0.065, 0.66),
        (0.10, 0.625), (0.18, 0.60)]
for s in (-1, 1):
    w = G.extrude_profile_y(f"wing{s}", col, wing, -0.035, 0.035, leather)
    C.add_bevel(w, 0.022, 2, angle=50)
    w.rotation_euler = (0, 0, R(90))
    w.location = (s * 0.365, 0, 0)
    P.append(w)
# legs: short turned walnut, back legs splayed
legp = [(0.0, 0.0), (0.017, 0.0), (0.019, 0.012), (0.021, 0.10), (0.026, 0.14), (0.028, 0.17), (0.0, 0.17)]
for sx in (-1, 1):
    for sy in (-1, 1):
        leg = C.lathe(f"leg{sx}{sy}", col, legp, steps=12, material=wood)
        leg.location = (sx * 0.34, sy * 0.34, 0)
        if sy > 0:
            leg.rotation_euler = (R(-8), 0, 0)
            leg.location.z = 0.006
        P.append(leg)

chair = C.join(P, "SM_MR_Armchair")
C.finish(chair, smooth_angle=50)
C.wrap_up("armchair", ["MR_Armchair"], [chair], export=EXPORT,
          weak="Leather wingback built from bevelled solids: no seams, piping or buttoning in the geometry (put stitching/creases in the normal map). Parts interpenetrate (hidden), so lightmap UVs need a generated channel in Unreal.",
          extra_views=[("front", 'ORTHO')])
