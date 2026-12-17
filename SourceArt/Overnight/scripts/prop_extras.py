import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Vector, Matrix
import mr_common as C
import geo as G

EXPORT = "export" in sys.argv
R = math.radians
walnut = C.mat("M_MR_Wood_Walnut", "#5A3E2B", 0.55)
cloth = C.mat("M_MR_Fabric_Grille", "#8C7A5E", 0.95, sheen=0.4)
brass = C.mat("M_MR_Brass", "#B08D57", 0.35, metal=1.0)
glass = C.mat("M_MR_Glass", "#E9EEF0", 0.04, transmission=1.0, ior=1.5)
iron = C.mat("M_MR_Iron", "#2B2A28", 0.6, metal=0.8)
twine = C.mat("M_MR_Twine", "#B9A27C", 0.9)
pine = C.mat("M_MR_Wood_Pine", "#A07A52", 0.75)

# ---------------------------------------------------------------- radio (front faces -Y), 28 x 14 x 18 cm
col = C.fresh_collection("MR_Radio")
P = []
W, D, H, SH = 0.28, 0.14, 0.18, 0.11
prof = [(-W / 2, 0.006), (W / 2, 0.006), (W / 2, SH)]
for i in range(1, 12):
    a = math.pi * i / 12
    prof.append((W / 2 * math.cos(a), SH + (H - SH) * math.sin(a)))
prof.append((-W / 2, SH))
body = G.extrude_profile_y("body", col, prof, -D / 2, D / 2, walnut)
C.add_bevel(body, 0.008, 2, angle=35)
P.append(body)
# speaker grille (left), slats over it
P.append(C.box("grille", col, (0.13, 0.004, 0.10), (-0.055, -D / 2 - 0.0005, 0.075), cloth, bevel=0.003, segs=1))
for i in range(4):
    x = -0.055 + (i - 1.5) * 0.03
    P.append(C.box(f"slat{i}", col, (0.008, 0.008, 0.105), (x, -D / 2 - 0.003, 0.075), walnut, bevel=0.002, segs=1))
# dial (brass ring + face) and one knob, right side
P.append(C.cyl("dialring", col, 0.034, 0.008, (0.075, -D / 2 - 0.002, 0.10), verts=24, material=brass, bevel=0.002, segs=1, rot=(R(90), 0, 0)))
P.append(C.cyl("dialface", col, 0.029, 0.004, (0.075, -D / 2 - 0.005, 0.10), verts=24, material=cloth, rot=(R(90), 0, 0)))
P.append(C.box("needle", col, (0.002, 0.002, 0.026), (0.075, -D / 2 - 0.0075, 0.104), iron))
P.append(C.cyl("knob", col, 0.016, 0.018, (0.075, -D / 2 - 0.009, 0.04), verts=14, material=brass, bevel=0.003, segs=2, rot=(R(90), 0, 0)))
for sx in (-1, 1):
    for sy in (-1, 1):
        P.append(C.cyl(f"foot{sx}{sy}", col, 0.009, 0.007, (sx * 0.11, sy * 0.045, 0.0035), verts=8, material=walnut))
# swap the needle to brass so the radio keeps 3 slots
P[-6].data.materials[0] = brass
radio = C.join(P, "SM_MR_Radio")
C.finish(radio, smooth_angle=35)

# ---------------------------------------------------------------- firefly jar, 10 x 16 cm, hollow glass, iron lid, twine at the neck
jcol = C.fresh_collection("MR_Jar")
jp = [(0.0, 0.0), (0.044, 0.0), (0.050, 0.006), (0.050, 0.118), (0.046, 0.128), (0.040, 0.134), (0.040, 0.148),
      (0.0365, 0.148), (0.0365, 0.136), (0.0425, 0.128), (0.0465, 0.118), (0.0465, 0.010), (0.042, 0.006), (0.0, 0.006)]
jar = C.lathe("jar", jcol, jp, steps=24, material=glass)
lid = C.lathe("lid", jcol, [(0.0, 0.142), (0.0425, 0.142), (0.0425, 0.150), (0.0435, 0.152), (0.0435, 0.158), (0.040, 0.162), (0.0, 0.162)],
              steps=24, material=iron)
bpy.ops.mesh.primitive_torus_add(major_radius=0.0425, minor_radius=0.0035, major_segments=24, minor_segments=6, location=(0, 0, 0.131))
tw = bpy.context.active_object
C.link(tw, jcol)
tw.data.materials.append(twine)
# twine carry loop over the lid
bpy.ops.mesh.primitive_torus_add(major_radius=0.035, minor_radius=0.0025, major_segments=20, minor_segments=5, location=(0, 0, 0.162), rotation=(R(90), 0, 0))
loop = bpy.context.active_object
C.link(loop, jcol)
loop.data.materials.append(twine)
jarobj = C.join([jar, lid, tw, loop], "SM_MR_FireflyJar")
C.finish(jarobj, smooth_angle=40)

# ---------------------------------------------------------------- shallow wooden crate, 50 x 35 x 15 cm, slatted
ccol = C.fresh_collection("MR_Crate")
CP = []
L, Wd, Hc, T = 0.50, 0.35, 0.15, 0.012
for i, y in enumerate((-0.115, 0.0, 0.115)):     # bottom boards
    CP.append(C.box(f"bot{i}", ccol, (L - 0.004, 0.105, T), (0, y, T / 2), pine, bevel=0.002, segs=1))
for s in (-1, 1):                                 # long sides: two slats with a gap
    for z in (0.035, 0.11):
        CP.append(C.box(f"side{s}{z}", ccol, (L, T, 0.06), (0, s * (Wd / 2 - T / 2), z + T * 0.2), pine, bevel=0.002, segs=1))
    # end boards with a hand hole gap at the top
    CP.append(C.box(f"end{s}", ccol, (T * 1.6, Wd - 2 * T, 0.09), (s * (L / 2 - T * 0.8), 0, 0.012 + 0.045), pine, bevel=0.002, segs=1))
    CP.append(C.box(f"endtop{s}", ccol, (T * 1.6, Wd - 2 * T, 0.022), (s * (L / 2 - T * 0.8), 0, Hc - 0.011), pine, bevel=0.002, segs=1))
    for sy in (-1, 1):                             # corner posts
        CP.append(C.box(f"post{s}{sy}", ccol, (0.022, 0.022, Hc - 0.004), (s * (L / 2 - 0.028), sy * (Wd / 2 - T - 0.011), Hc / 2), pine, bevel=0.002, segs=1))
crate = C.join(CP, "SM_MR_Crate")
C.finish(crate, smooth_angle=35)

C.render_rig()
C.isolate(["MR_Radio"])
C.render_views("radio", [radio], small=True, extra_views=[("detail", 'PERSP')])
C.isolate(["MR_Jar"])
C.render_views("jar", [jarobj], small=True, extra_views=[("detail", 'PERSP')])
C.isolate(["MR_Crate"])
C.render_views("crate", [crate], small=True, extra_views=[("detail", 'PERSP')])
C.wrap_up("extras", [], [radio, jarobj, crate], export=EXPORT, render=False,
          weak="Radio: grille cloth and dial face share M_MR_Fabric_Grille (the dial wants its own printed texture later). "
               "Jar: hollow glass with 3.5 mm walls; fireflies are particles to place inside, lid is solid. Crate: slats are separate overlapping solids, no nails.")
