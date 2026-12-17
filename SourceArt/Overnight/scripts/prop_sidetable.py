import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Vector, Matrix
import mr_common as C

EXPORT = "export" in sys.argv
R = math.radians
wood = C.mat("M_MR_Wood_Walnut", "#5A3E2B", 0.55)
glass = C.mat("M_MR_Glass", "#E9EEF0", 0.04, transmission=1.0, ior=1.5)
whisky = C.mat("M_MR_Whiskey", "#A8641E", 0.08, transmission=0.0, ior=1.36)
milk = C.mat("M_MR_Milk", "#F4F1EA", 0.3, sheen=0.2)

# ---------------------------------------------------------------- table
col = C.fresh_collection("MR_SideTable")
H = 0.55
P = []
top = [(0.0, H - 0.026), (0.196, H - 0.026), (0.205, H - 0.021), (0.210, H - 0.012), (0.210, H - 0.006), (0.205, H), (0.0, H)]
P.append(C.lathe("top", col, top, steps=32, material=wood))
P.append(C.cyl("apron", col, 0.155, 0.05, (0, 0, H - 0.05), verts=24, material=wood, bevel=0.004, segs=1))
S = R(9)
L = (H - 0.05) / math.cos(S) + 0.01
legp = [(0.0, -L), (0.013, -L), (0.0145, -L + 0.01), (0.017, -L * 0.5), (0.021, -0.03), (0.021, 0.0), (0.0, 0.0)]
for i in range(3):
    a = R(90 + 120 * i)
    leg = C.lathe(f"leg{i}", col, legp, steps=10, material=wood)
    C.apply_all(leg)
    k = Vector((-math.sin(a), math.cos(a), 0))
    leg.data.transform(Matrix.Translation((0.12 * math.cos(a), 0.12 * math.sin(a), H - 0.04)) @ Matrix.Rotation(-S, 4, k))
    P.append(leg)
# lower shelf, held by the splayed legs
zs = 0.17
rs = 0.12 + (H - 0.04 - zs) * math.tan(S) - 0.004
P.append(C.lathe("shelf", col, [(0.0, zs - 0.009), (rs - 0.004, zs - 0.009), (rs, zs - 0.004), (rs, zs + 0.004), (rs - 0.004, zs + 0.009), (0.0, zs + 0.009)], steps=24, material=wood))
table = C.join(P, "SM_MR_SideTable")
C.finish(table, smooth_angle=40)

# ---------------------------------------------------------------- glasses (origin = glass base centre)
gcol = C.fresh_collection("MR_Glasses")
# heavy cut-crystal tumbler: 8 cm wide, 9 cm tall, 1.6 cm base, flat vertical facets
tum = [(0.0, 0.0), (0.036, 0.0), (0.039, 0.003), (0.040, 0.016), (0.041, 0.088), (0.0405, 0.090),
       (0.0375, 0.090), (0.0368, 0.020), (0.033, 0.0165), (0.0, 0.016)]
tumbler = C.lathe("SM_MR_Tumbler", gcol, tum, steps=16, material=glass)
C.finish(tumbler, smooth_angle=12)
liq = [(0.0, 0.0162), (0.0332, 0.0162), (0.0364, 0.020), (0.0366, 0.036), (0.0, 0.036)]
whisky_liq = C.lathe("SM_MR_TumblerWhiskey", gcol, liq, steps=16, material=whisky)
C.finish(whisky_liq, smooth_angle=12)
# milk glass: 7 cm wide, 12.5 cm tall, smooth, filled to 9.5 cm
mg = [(0.0, 0.0), (0.030, 0.0), (0.0315, 0.004), (0.0315, 0.008), (0.035, 0.123), (0.0346, 0.125),
      (0.0325, 0.125), (0.0290, 0.012), (0.026, 0.0085), (0.0, 0.008)]
milkglass = C.lathe("SM_MR_MilkGlass", gcol, mg, steps=24, material=glass)
C.finish(milkglass, smooth_angle=50)
ml = [(0.0, 0.0083), (0.0258, 0.0083), (0.0287, 0.0125), (0.0311, 0.095), (0.0, 0.095)]
milk_liq = C.lathe("SM_MR_MilkLiquid", gcol, ml, steps=24, material=milk)
C.finish(milk_liq, smooth_angle=50)
glasses = [tumbler, whisky_liq, milkglass, milk_liq]

# ---------------------------------------------------------------- renders
C.render_rig()
C.isolate(["MR_SideTable", "MR_Glasses"])
for o in (tumbler, whisky_liq):
    o.location = (-0.06, -0.04, H)
for o in (milkglass, milk_liq):
    o.location = (0.08, 0.05, H)
C.render_views("sidetable", [table] + glasses, small=False, extra_views=[("detail", 'PERSP')])
C.isolate(["MR_Glasses"])
for o in (tumbler, whisky_liq):
    o.location = (0, 0, 0)
for o in (milkglass, milk_liq):
    o.location = (0.10, 0, 0)
C.render_views("glasses", glasses, small=True, extra_views=[("detail", 'PERSP')])
for o in glasses:
    o.location = (0, 0, 0)

C.wrap_up("sidetable", [], [table], export=EXPORT, render=False,
          weak="Tripod with a lower shelf; no drawer. Top is 42 cm across (artist asked 40).")
C.wrap_up("glasses", [], glasses, export=EXPORT, render=False,
          weak="Glass needs a translucent or masked material in Unreal (costly on Quest); a cheap option is an opaque, very glossy dark-glass material with the liquid as the main read. "
               "Liquid surfaces are flat discs sitting inside the glass walls (0.2 mm clearance).")
