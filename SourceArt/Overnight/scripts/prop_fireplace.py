import sys, os, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
from mathutils import Vector, Matrix
import mr_common as C
import geo as G

EXPORT = "export" in sys.argv
rnd = random.Random(7)
R = math.radians

stone = C.mat("M_MR_Stone", "#8C8276", 0.85)
soot = C.mat("M_MR_Soot", "#1E1915", 0.95)
oak = C.mat("M_MR_Wood_Beam", "#4A3A2C", 0.7)
bark = C.mat("M_MR_Wood_Bark", "#4B3B2D", 0.9)
endg = C.mat("M_MR_Wood_EndGrain", "#B08A5E", 0.8)
iron = C.mat("M_MR_Iron", "#2B2A28", 0.6, metal=0.8)
flame = C.mat("M_MR_Flame", "#FF9A4D", 0.5)


def tint_by_vcol(m):
    """Render preview: multiply base colour by the per-stone vertex colour (exported as FBX vertex colour)."""
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    if "VC" in nt.nodes:
        return
    a = nt.nodes.new("ShaderNodeVertexColor"); a.name = "VC"; a.layer_name = "Col"
    mix = nt.nodes.new("ShaderNodeMix"); mix.data_type = 'RGBA'; mix.blend_type = 'MULTIPLY'
    mix.inputs[0].default_value = 1.0
    mix.inputs[6].default_value = b.inputs["Base Color"].default_value
    nt.links.new(a.outputs[0], mix.inputs[7])
    nt.links.new(mix.outputs[2], b.inputs["Base Color"])


def paint(o, rgb):
    me = o.data
    if "Col" not in me.color_attributes:
        me.color_attributes.new("Col", 'BYTE_COLOR', 'CORNER')
    ca = me.color_attributes["Col"]
    for d in ca.data:
        d.color = (rgb[0], rgb[1], rgb[2], 1.0)


def recalc(o):
    C.apply_all(o)
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(o.data); bm.free()
    return o


col = C.fresh_collection("MR_Fireplace")
SW, SH, SD = 1.80, 1.50, 0.45   # surround width, height, depth (wall plane at y = 0)
OW, OH, Z0 = 0.90, 0.70, 0.10   # opening; firebox floor height
GAP = 0.006
parts = []


def stone_block(x0, x1, z0, z1, depth=SD, y_front=-SD):
    w, h = x1 - x0 - 2 * GAP, z1 - z0 - 2 * GAP
    jit = rnd.uniform(-0.02, 0.02)
    d = depth + jit
    o = C.box("st", col, (w, d, h), ((x0 + x1) / 2, y_front + d / 2 - jit, (z0 + z1) / 2), stone,
              bevel=min(0.04, h * 0.28, w * 0.28), segs=2)
    o.rotation_euler = (R(rnd.uniform(-1.5, 1.5)), R(rnd.uniform(-1.5, 1.5)), R(rnd.uniform(-1.0, 1.0)))
    recalc(o)
    for v in o.data.vertices:   # hand-cut irregularity
        v.co += Vector((rnd.uniform(-0.006, 0.006), rnd.uniform(-0.006, 0.006), rnd.uniform(-0.006, 0.006)))
    g = rnd.uniform(0.68, 1.15)
    warm = rnd.uniform(-0.06, 0.06)
    paint(o, (g * (1 + warm), g, g * (1 - warm * 1.5)))
    parts.append(o)


def fill_row(x0, x1, z0, z1):
    x = x0
    while x < x1 - 1e-4:
        w = rnd.uniform(0.22, 0.40)
        if x1 - (x + w) < 0.16:
            w = x1 - x
        stone_block(x, min(x + w, x1), z0, z1)
        x += w


# courses
z = 0.0
lintel_done = False
while z < SH - 1e-4:
    h = rnd.uniform(0.15, 0.21)
    if SH - (z + h) < 0.12:
        h = SH - z
    top = z + h
    if not lintel_done and top > Z0 + OH - 0.02:
        # lintel course: one long stone over the opening
        top = Z0 + OH + 0.22
        fill_row(-SW / 2, -0.62, z, top)
        stone_block(-0.62, 0.62, Z0 + OH, top)
        if z < Z0 + OH:   # the side stones fill down to the course start, the lintel starts at the opening top
            fill_row(-0.62, -OW / 2, z, Z0 + OH)
            fill_row(OW / 2, 0.62, z, Z0 + OH)
        fill_row(0.62, SW / 2, z, top)
        lintel_done = True
    elif not lintel_done:
        fill_row(-SW / 2, -OW / 2, z, top)
        fill_row(OW / 2, SW / 2, z, top)
    else:
        fill_row(-SW / 2, SW / 2, z, top)
    z = top

# slab under the firebox, hearth flags in front
stone_block(-OW / 2, OW / 2, 0.0, Z0, depth=SD)
for i, (x0, x1) in enumerate(((-1.0, -0.36), (-0.36, 0.34), (0.34, 1.0))):
    w = x1 - x0 - 2 * GAP
    o = C.box(f"flag{i}", col, (w, 0.46, 0.10), ((x0 + x1) / 2, -0.45 - 0.23 + 0.01, 0.05), stone, bevel=0.02, segs=1)
    o.rotation_euler = (0, 0, R(rnd.uniform(-0.6, 0.6)))
    recalc(o)
    g = rnd.uniform(0.85, 1.0)
    paint(o, (g, g, g * 0.96))
    parts.append(o)

# mortar / backing core (recessed, soot-free stone colour, darker tint)
for (x0, x1, z0, z1) in ((-SW / 2 + 0.01, -OW / 2 - 0.005, 0.0, SH - 0.01), (OW / 2 + 0.005, SW / 2 - 0.01, 0.0, SH - 0.01),
                         (-OW / 2, OW / 2, Z0 + OH + 0.005, SH - 0.01)):
    o = C.box("core", col, (x1 - x0, SD - 0.03, z1 - z0), ((x0 + x1) / 2, -SD / 2 + 0.005, (z0 + z1) / 2), stone)
    recalc(o)
    paint(o, (0.55, 0.53, 0.5))
    parts.append(o)

# mantel beam (oak) on top
mant = C.box("mantel", col, (1.96, 0.30, 0.11), (0, -0.30 / 2 + 0.0, SH + 0.055), oak, bevel=0.012, segs=2)
recalc(mant); paint(mant, (1, 1, 1)); parts.append(mant)

# firebox shell, faces pointing inward (splayed Rumford-style sides)
bm = bmesh.new()
fy, by = -SD + 0.02, -0.07
fl = [bm.verts.new(v) for v in ((-OW / 2, fy, Z0 + 0.001), (OW / 2, fy, Z0 + 0.001), (0.30, by, Z0 + 0.001), (-0.30, by, Z0 + 0.001))]
ce = [bm.verts.new(v) for v in ((-OW / 2, fy, Z0 + OH), (OW / 2, fy, Z0 + OH), (0.30, by, Z0 + OH + 0.08), (-0.30, by, Z0 + OH + 0.08))]
bm.faces.new((fl[0], fl[1], fl[2], fl[3]))          # floor
bm.faces.new((ce[3], ce[2], ce[1], ce[0]))          # ceiling
bm.faces.new((fl[3], fl[2], ce[2], ce[3]))          # back
bm.faces.new((fl[0], fl[3], ce[3], ce[0]))          # left
bm.faces.new((fl[2], fl[1], ce[1], ce[2]))          # right
for f in bm.faces:
    c = f.calc_center_median()
    inward = Vector((0, -0.25, Z0 + OH / 2)) - c
    if f.normal.dot(inward) < 0:
        f.normal_flip()
fb = C.obj_from_bm("firebox", bm, col, soot)
paint(fb, (1, 1, 1))
parts.append(fb)

fire = C.join(parts, "SM_MR_Fireplace")
C.finish(fire, smooth_angle=30, recalc=False)
tint_by_vcol(stone)


# ---------------------------------------------------------------- logs
def log(name, c, r, length, axis_rot, sides=9):
    bm = bmesh.new()
    res = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=sides, radius1=r, radius2=r * rnd.uniform(0.9, 1.0), depth=length)
    for v in bm.verts:
        k = rnd.uniform(0.9, 1.08)
        v.co.x *= k; v.co.y *= k
    caps = [f for f in bm.faces if len(f.verts) == sides]
    for f in bm.faces:
        f.material_index = 1 if f in caps else 0
    # rings on the end caps: inset once so end grain reads
    bmesh.ops.inset_individual(bm, faces=caps, thickness=r * 0.18, depth=-0.004)
    o = C.obj_from_bm(name, bm, col)
    o.data.materials.append(bark); o.data.materials.append(endg)
    o.rotation_euler = axis_rot
    o.location = c
    return o


fire_logs = []
# andirons / grate
for sx in (-1, 1):
    fire_logs.append(C.box(f"andiron{sx}", col, (0.025, 0.34, 0.03), (sx * 0.20, -0.27, Z0 + 0.06), iron, bevel=0.004, segs=1))
    fire_logs.append(C.cyl(f"andleg{sx}a", col, 0.012, 0.06, (sx * 0.20, -0.40, Z0 + 0.03), verts=8, material=iron))
    fire_logs.append(C.cyl(f"andleg{sx}b", col, 0.012, 0.06, (sx * 0.20, -0.14, Z0 + 0.03), verts=8, material=iron))
    fire_logs.append(C.cyl(f"finial{sx}", col, 0.018, 0.16, (sx * 0.20, -0.42, Z0 + 0.12), verts=8, material=iron, bevel=0.005, segs=1))
fire_logs.append(log("fl1", (0, -0.21, Z0 + 0.13), 0.055, 0.56, (0, R(90), R(4))))
fire_logs.append(log("fl2", (0.02, -0.33, Z0 + 0.12), 0.05, 0.52, (0, R(90), R(-6))))
fire_logs.append(log("fl3", (-0.03, -0.27, Z0 + 0.22), 0.045, 0.50, (R(8), R(90), R(25))))
for o in fire_logs:
    if o.data.materials and o.data.materials[0] == iron:
        o.data.materials.clear(); o.data.materials.append(bark); o.data.materials.append(endg); o.data.materials.append(iron)
        for p in o.data.polygons:
            p.material_index = 2
flogs = C.join(fire_logs, "SM_MR_FireLogs")
C.finish(flogs, smooth_angle=50)

# log stack beside the fireplace (right), end grain facing the room
stack = []
rows = [4, 3, 2]
rr = 0.062
for ri, n in enumerate(rows):
    for i in range(n):
        x = 1.24 + (i - (n - 1) / 2) * rr * 2.05
        zc = rr + 0.007 + ri * rr * 1.75
        stack.append(log(f"s{ri}{i}", (x, -0.23, zc), rr * rnd.uniform(0.9, 1.05), 0.40 + rnd.uniform(-0.03, 0.03),
                         (R(90), R(rnd.uniform(0, 40)), R(rnd.uniform(-3, 3)))))
lstack = C.join(stack, "SM_MR_LogStack")
C.finish(lstack, smooth_angle=50)


# ---------------------------------------------------------------- flame cards (crossed planes, full 0-1 UV per plane)
def flame_card(name, x, y, w, h, yaw):
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    for a in (0, 90):
        rot = Matrix.Rotation(R(a + yaw), 3, 'Z')
        vs = [bm.verts.new(rot @ Vector(p)) for p in ((-w / 2, 0, 0), (w / 2, 0, 0), (w / 2, 0, h), (-w / 2, 0, h))]
        f = bm.faces.new(vs)
        for l, t in zip(f.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
            l[uv].uv = t
    o = C.obj_from_bm(name, bm, col, flame)
    o.location = (x, y, Z0 + 0.12)
    C.apply_all(o)
    C.set_active(o)
    bpy.ops.object.shade_flat()
    return o


flames = [flame_card("SM_MR_Flame_A", -0.02, -0.26, 0.34, 0.46, 45),
          flame_card("SM_MR_Flame_B", -0.15, -0.24, 0.24, 0.34, 30),
          flame_card("SM_MR_Flame_C", 0.13, -0.28, 0.22, 0.30, 60)]

objs = [fire, flogs, lstack] + flames
C.wrap_up("fireplace", ["MR_Fireplace"], objs, export=EXPORT,
          weak="Stones are chamfered blocks (reads as dressed fieldstone, not rounded river stone); per-stone tint is in vertex colour 'Col' (multiply it in the Unreal material). "
               "Firebox is a one-sided inward shell, open at the front only. Flame cards: each plane has its own 0-1 UV for a flipbook; double-sided material needed.",
          extra_views=[("front", 'ORTHO')])
