import sys, os, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
from mathutils import Vector, Matrix
import mr_common as C
import geo as G

EXPORT = "export" in sys.argv
R = math.radians
rnd = random.Random(11)
pegwood = C.mat("M_MR_Wood_Peg", "#C9A878", 0.7)
steel = C.mat("M_MR_Steel", "#8C8C88", 0.4, metal=1.0)
post_w = C.mat("M_MR_Wood_Weathered", "#7A6A55", 0.85)
iron = C.mat("M_MR_Iron", "#2B2A28", 0.6, metal=0.8)

# ---------------------------------------------------------------- peg (in use: tail up, jaw down; halves front -Y and back +Y)
col = C.fresh_collection("MR_Peg")
NOTCH = 0.016
half = [  # (length x, thickness z) of the +z half, inner face near z = 0
    (0.000, 0.0004), (0.011, 0.0004), (0.0135, 0.0016), (0.0175, 0.0016), (0.020, 0.0004), (0.029, 0.0),
    (0.044, 0.0), (0.072, 0.0016),
    (0.072, 0.0068), (0.046, 0.0068), (0.0415, 0.0054), (0.0335, 0.0054), (0.029, 0.0068), (0.012, 0.0058), (0.0, 0.0036)]
P = []
for s in (1, -1):
    pts = [(x, s * (z + 0.0001)) for x, z in half]
    if s < 0:
        pts = list(reversed(pts))
    h = G.extrude_profile_y(f"half{s}", col, pts, -0.005, 0.005, pegwood)
    P.append(h)
coil = C.cyl("coil", col, 0.0024, 0.0118, (0.0375, 0, 0), verts=8, material=steel, rot=(R(90), 0, 0))
P.append(coil)
for s in (1, -1):
    P.append(C.box(f"wire{s}", col, (0.0075, 0.0105, 0.0008), (0.0375, 0, s * 0.0059), steel))
peg = C.join(P, "SM_MR_Peg")
NOTCH = 0.0155
perm = Matrix(((0, 1, 0, 0), (0, 0, 1, 0), (1, 0, 0, 0), (0, 0, 0, 1)))  # width->X, thickness->Y, length->Z
peg.data.transform(Matrix.Translation((0, 0, -NOTCH)) @ perm)
C.finish(peg, smooth_angle=35)

# ---------------------------------------------------------------- post (ground origin), weathered, chamfered top, crossbar with eye hooks
pcol = C.fresh_collection("MR_Post")
PH, PW = 2.20, 0.09
bm = bmesh.new()
bmesh.ops.create_cube(bm, size=1.0)
bmesh.ops.scale(bm, vec=Vector((PW, PW, PH)), verts=bm.verts)
bmesh.ops.translate(bm, vec=Vector((0, 0, PH / 2)), verts=bm.verts)
edges = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 0.5]
bmesh.ops.subdivide_edges(bm, edges=edges, cuts=7, use_grid_fill=True)
for v in bm.verts:   # gentle hand-hewn waviness, ring by ring
    k = round(v.co.z / (PH / 8))
    r2 = random.Random(100 + k)
    v.co.x += r2.uniform(-0.004, 0.004) + rnd.uniform(-0.0015, 0.0015)
    v.co.y += r2.uniform(-0.004, 0.004) + rnd.uniform(-0.0015, 0.0015)
post = C.obj_from_bm("post", bm, pcol, post_w)
C.add_bevel(post, 0.008, 1, angle=60)
C.apply_all(post)
# pyramid cap: chamfer the top by pulling the top face centre up
bm = bmesh.new(); bm.from_mesh(post.data)
top = max(bm.faces, key=lambda f: f.calc_center_median().z)
res = bmesh.ops.poke(bm, faces=[top])
for v in res["verts"]:
    v.co.z += 0.025
bm.to_mesh(post.data); bm.free()
PP = [post]
cb = C.box("crossbar", pcol, (0.62, 0.065, 0.055), (0, 0, 1.93), post_w, bevel=0.007, segs=1)
cb.rotation_euler = (0, R(0.6), 0)
PP.append(cb)
for s in (-1, 1):
    br = C.box(f"brace{s}", pcol, (0.25, 0.045, 0.04), (s * 0.12, 0, 1.815), post_w, bevel=0.005, segs=1)
    br.rotation_euler = (0, R(-s * 47.6), 0)
    PP.append(br)
    # eye hooks under the crossbar ends, rope runs through them at 178 cm
    bpy.ops.mesh.primitive_torus_add(major_radius=0.016, minor_radius=0.0032, major_segments=12, minor_segments=6,
                                     location=(s * 0.27, 0, 1.885), rotation=(R(90), 0, 0))
    eye = bpy.context.active_object
    C.link(eye, pcol)
    eye.name = f"eye{s}"
    eye.data.materials.append(iron)
    PP.append(eye)
    PP.append(C.cyl(f"shank{s}", pcol, 0.003, 0.03, (s * 0.27, 0, 1.912), verts=6, material=iron))
postobj = C.join(PP, "SM_MR_ClotheslinePost")
C.finish(postobj, smooth_angle=35)

# ---------------------------------------------------------------- renders: post alone (with ref), peg alone (detail), peg on a rope scrap
C.render_rig()
C.isolate(["MR_Post"])
C.render_views("clothesline_post", [postobj], extra_views=[("front", 'ORTHO')])
C.isolate(["MR_Peg"])
C.render_views("peg", [peg], small=True, extra_views=[("front", 'ORTHO'), ("detail", 'PERSP')])

C.wrap_up("clothesline", [], [peg, postobj], export=EXPORT, render=False,
          weak="Peg spring is a coil cylinder plus two wire strips in the grooves (reads at arm's length, not in close-up). "
               "The post is 220 cm out of the ground; the artist's spec is 190 cm with the rope at 178 cm, so either sink it 30 cm or scale it. Eye hooks hang at 188 cm.")
