"""Shared helpers for the MemoryRoom overnight prop scripts (Blender 5.3, run with blender -b).

Every prop script: build into its own collection MR_<Prop> in scene MemoryRoom_Overnight,
then call check_and_export(). Units: metres, +Z up, origin = prop pivot at world origin.
"""
import bpy, bmesh, math, os, json
from mathutils import Vector, Matrix

ROOT = r"Z:\PM Journey\Game\MemoryRoom"
BLEND = os.path.join(ROOT, r"SourceArt\Overnight\MemoryRoom_Props.blend")
FBX_DIR = os.path.join(ROOT, r"SourceArt\Overnight\Props")
RENDER_DIR = os.path.join(ROOT, r"docs\design\overnight\renders\props")
STATS = os.path.join(ROOT, r"SourceArt\Overnight\scripts\stats.json")
SCENE = "MemoryRoom_Overnight"


# ---------------------------------------------------------------- scene / collections
def scene():
    sc = bpy.data.scenes.get(SCENE)
    if sc is None:
        sc = bpy.data.scenes.new(SCENE)
    bpy.context.window_manager  # noqa
    if bpy.context.window is not None:
        bpy.context.window.scene = sc
    sc.unit_settings.system = 'METRIC'
    sc.unit_settings.scale_length = 1.0
    return sc


def fresh_collection(name):
    """Create (or empty and reuse) a collection owned by this pipeline only."""
    sc = scene()
    col = bpy.data.collections.get(name)
    if col is None:
        col = bpy.data.collections.new(name)
        sc.collection.children.link(col)
    else:
        for o in list(col.objects):
            bpy.data.objects.remove(o, do_unlink=True)
    col.hide_viewport = False
    col.hide_render = False
    lc = bpy.context.view_layer.layer_collection.children.get(name)
    if lc:
        lc.exclude = False
        lc.hide_viewport = False
    return col


def link(obj, col):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    col.objects.link(obj)
    return obj


# ---------------------------------------------------------------- materials
def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def hexcol(h):
    h = h.lstrip('#')
    return tuple(srgb_to_lin(int(h[i:i + 2], 16) / 255.0) for i in (0, 2, 4)) + (1.0,)


def mat(name, hex_, rough, metal=0.0, transmission=0.0, alpha=1.0, sheen=0.0, coat=0.0, ior=1.45):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = hexcol(hex_)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["IOR"].default_value = ior
    for k, v in (("Transmission Weight", transmission), ("Sheen Weight", sheen), ("Coat Weight", coat)):
        if k in b.inputs:
            b.inputs[k].default_value = v
    b.inputs["Alpha"].default_value = alpha
    if transmission > 0:
        for attr in ("use_raytrace_refraction", "use_screen_refraction"):
            if hasattr(m, attr):
                setattr(m, attr, True)
    m.diffuse_color = hexcol(hex_)
    m["mr_hex"] = hex_
    m["mr_rough"] = rough
    m["mr_metal"] = metal
    return m


# ---------------------------------------------------------------- mesh building
def obj_from_bm(name, bm, col, material=None):
    me = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    col.objects.link(o)
    if material:
        me.materials.append(material)
    return o


def box(name, col, size, loc=(0, 0, 0), material=None, bevel=0.0, segs=2, rot=None):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    o = obj_from_bm(name, bm, col, material)
    if bevel > 0:
        add_bevel(o, bevel, segs)
    if rot:
        o.rotation_euler = rot
    o.location = loc
    return o


def cyl(name, col, r, depth, loc=(0, 0, 0), verts=16, material=None, bevel=0.0, segs=2, rot=None, r2=None):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=verts,
                          radius1=r, radius2=(r if r2 is None else r2), depth=depth)
    o = obj_from_bm(name, bm, col, material)
    if bevel > 0:
        add_bevel(o, bevel, segs)
    if rot:
        o.rotation_euler = rot
    o.location = loc
    return o


def add_bevel(o, width, segs=2, angle=40):
    m = o.modifiers.new("Bevel", 'BEVEL')
    m.width = width
    m.segments = segs
    m.limit_method = 'ANGLE'
    m.angle_limit = math.radians(angle)
    m.harden_normals = False
    return m


def lathe(name, col, profile, steps=24, material=None, loc=(0, 0, 0), cap_top=False, cap_bottom=False):
    """profile: list of (r, z) from bottom to top. Revolves around Z."""
    bm = bmesh.new()
    rings = []
    for i in range(steps):
        a = 2 * math.pi * i / steps
        ring = [bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for r, z in profile]
        rings.append(ring)
    for i in range(steps):
        a, b = rings[i], rings[(i + 1) % steps]
        for j in range(len(profile) - 1):
            if profile[j][0] == 0 and profile[j + 1][0] == 0:
                continue
            bm.faces.new((a[j], b[j], b[j + 1], a[j + 1]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    if cap_bottom:
        ring = [rings[i][0] for i in range(steps)]
        ring = [v for v in ring if v.is_valid]
        if len(ring) > 2:
            bm.faces.new(list(reversed(ring)))
    if cap_top:
        ring = [rings[i][-1] for i in range(steps) if rings[i][-1].is_valid]
        if len(ring) > 2:
            bm.faces.new(ring)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = obj_from_bm(name, bm, col, material)
    o.location = loc
    return o


def set_active(o):
    for x in bpy.context.view_layer.objects:
        x.select_set(False)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)


def apply_all(o):
    """Apply modifiers and transforms."""
    set_active(o)
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return o


def join(objs, name):
    for o in objs:
        apply_all(o)
    set_active(objs[0])
    for o in objs:
        o.select_set(True)
    bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = name
    o.data.name = name
    return o


def finish(o, smooth_angle=35, uv=True, recalc=True):
    """Apply, clean, fix normals, smooth-by-angle, UV, origin stays at world origin."""
    apply_all(o)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6)
    if recalc:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(o.data)
    bm.free()
    set_active(o)
    try:
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(smooth_angle))
    except Exception:
        bpy.ops.object.shade_smooth()
    if uv:
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.01)
        bpy.ops.object.mode_set(mode='OBJECT')
    return o


def tris(o):
    dg = bpy.context.evaluated_depsgraph_get()
    me = o.evaluated_get(dg).to_mesh()
    me.calc_loop_triangles()
    n = len(me.loop_triangles)
    o.evaluated_get(dg).to_mesh_clear()
    return n


def dims_cm(objs):
    bpy.context.view_layer.update()
    lo = Vector((1e9,) * 3)
    hi = Vector((-1e9,) * 3)
    for o in objs:
        for c in o.bound_box:
            w = o.matrix_world @ Vector(c)
            lo = Vector(map(min, lo, w))
            hi = Vector(map(max, hi, w))
    return lo, hi


def mesh_health(o):
    bm = bmesh.new()
    bm.from_mesh(o.data)
    nonmanifold = sum(1 for e in bm.edges if not e.is_manifold)
    boundary = sum(1 for e in bm.edges if e.is_boundary)
    bm.free()
    return {"nonmanifold_edges": nonmanifold, "boundary_edges": boundary}


# ---------------------------------------------------------------- render rig
def render_rig():
    sc = scene()
    col = bpy.data.collections.get("MR_RenderRig")
    if col is None:
        col = bpy.data.collections.new("MR_RenderRig")
        sc.collection.children.link(col)
    for o in list(col.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    grey = mat("RIG_Floor", "#8E8B86", 0.8)
    refm = mat("RIG_Ref", "#7D8C99", 0.6)
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=20)
    obj_from_bm("RIG_Floor", bm, col, grey)
    ref = box("RIG_Ref170", col, (0.40, 0.25, 1.70), (0, 0, 0.85), refm)
    cam_data = bpy.data.cameras.new("RIG_Cam")
    cam = bpy.data.objects.new("RIG_Cam", cam_data)
    col.objects.link(cam)
    sc.camera = cam
    for name, energy, loc, size, colr in (
            ("RIG_Key", 1.0, (3, -3, 4), 2.5, (1.0, 0.96, 0.9)),
            ("RIG_Fill", 0.35, (-4, -2, 2), 4.0, (0.9, 0.95, 1.0)),
            ("RIG_Rim", 0.8, (-1, 4, 3.5), 2.0, (1, 1, 1))):
        ld = bpy.data.lights.new(name, 'AREA')
        ld.size = size
        ld.color = colr
        ld["rel"] = energy
        lo = bpy.data.objects.new(name, ld)
        lo.location = loc
        col.objects.link(lo)
    w = sc.world or bpy.data.worlds.new("RIG_World")
    sc.world = w
    w.use_nodes = True
    bg = w.node_tree.nodes.get("Background")
    bg.inputs[0].default_value = (0.35, 0.35, 0.36, 1)
    bg.inputs[1].default_value = 0.6
    r = sc.render
    engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
    r.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in engines else ('BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in engines else 'CYCLES')
    if r.engine == 'CYCLES':
        sc.cycles.samples = 48
    else:
        try:
            sc.eevee.taa_render_samples = 32
            sc.eevee.use_raytracing = True
        except Exception:
            pass
    r.resolution_x = 800
    r.resolution_y = 800
    r.film_transparent = False
    sc.view_settings.view_transform = 'AgX' if 'AgX' in [i.identifier for i in sc.view_settings.bl_rna.properties['view_transform'].enum_items] else 'Filmic'
    sc.view_settings.exposure = -0.9
    return col


def isolate(prop_cols):
    """Show only the rig and the given prop collections in renders."""
    sc = scene()
    keep = set(prop_cols) | {"MR_RenderRig"}
    for c in sc.collection.children:
        c.hide_render = c.name not in keep
        c.hide_viewport = c.name not in keep


def render_views(prop, objs, small=False, extra_views=()):
    """3 views: three-quarter (with 170 cm ref), side (ortho), top (ortho)."""
    sc = scene()
    rig = bpy.data.collections["MR_RenderRig"]
    cam = sc.camera
    lo, hi = dims_cm(objs)
    ctr = (lo + hi) / 2
    ext = hi - lo
    rad = max(ext.length / 2, 0.02)
    ref = bpy.data.objects["RIG_Ref170"]
    floor = bpy.data.objects["RIG_Floor"]
    floor.location.z = min(0.0, lo.z) - 0.0005
    # reference box beside the prop (left, slightly behind)
    ref.location = (lo.x - 0.35, ctr.y + 0.10, floor.location.z + 0.85)
    # light energy scaled to prop size
    s = max(rad, 0.15)
    _place_lights(ctr, s)
    out = []
    views = [("threequarter", 'PERSP'), ("side", 'ORTHO'), ("top", 'ORTHO')] + list(extra_views)
    for view, kind in views:
        ref.hide_render = (view != "threequarter") and small
        if view == "threequarter":
            if small:
                # frame prop + ref: tall frame
                fr_lo = Vector((min(lo.x, ref.location.x - 0.2), lo.y, floor.location.z))
                fr_hi = Vector((hi.x, hi.y, max(hi.z, 1.70)))
            else:
                fr_lo = Vector((min(lo.x, ref.location.x - 0.2), min(lo.y, ref.location.y - 0.13), floor.location.z))
                fr_hi = Vector((hi.x, hi.y, max(hi.z, 1.70)))
            c = (fr_lo + fr_hi) / 2
            r = (fr_hi - fr_lo).length / 2
            d = Vector((1.0, -1.35, 0.75)).normalized()
            cam.data.type = 'PERSP'
            cam.data.lens = 50
            dist = r / math.tan(math.radians(39.6 / 2)) * 1.02
            cam.location = c + d * dist
            _aim(cam, c)
        elif view == "side":
            cam.data.type = 'ORTHO'
            cam.data.ortho_scale = max(ext.y, ext.z, 0.05) * 1.35
            cam.location = ctr + Vector((rad * 6 + 1, 0, 0))
            _aim(cam, ctr)
        elif view == "top":
            cam.data.type = 'ORTHO'
            cam.data.ortho_scale = max(ext.x, ext.y, 0.05) * 1.35
            cam.location = ctr + Vector((0, 0, rad * 6 + 1))
            cam.rotation_euler = (0, 0, 0)
        elif view == "front":
            cam.data.type = 'ORTHO'
            cam.data.ortho_scale = max(ext.x, ext.z, 0.05) * 1.35
            cam.location = ctr + Vector((0, -(rad * 6 + 1), 0))
            _aim(cam, ctr)
        elif view == "detail":
            d = Vector((1.0, -1.2, 0.9)).normalized()
            cam.data.type = 'PERSP'
            cam.data.lens = 50
            cam.location = ctr + d * (rad / math.tan(math.radians(39.6 / 2)) * 1.1)
            _aim(cam, ctr)
        cam.data.clip_start = 0.001
        cam.data.clip_end = 200
        path = os.path.join(RENDER_DIR, f"{prop}_{view}.png")
        sc.render.filepath = path
        bpy.ops.render.render(write_still=True, scene=sc.name)
        out.append(path)
    ref.hide_render = False
    return out


def _aim(cam, target):
    d = target - cam.location
    cam.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()


def _place_lights(ctr, s):
    k = s / 0.6 * 1.2 + 0.8
    for name, off in (("RIG_Key", (2.5, -3.0, 3.2)), ("RIG_Fill", (-3.5, -2.0, 1.5)), ("RIG_Rim", (-1.0, 3.5, 3.0))):
        L = bpy.data.objects[name]
        L.location = ctr + Vector(off) * k
        _aim(L, ctr)
        L.data.size = 2.5 * k / 2
        L.data.energy = 300 * L.data["rel"] * k * k


# ---------------------------------------------------------------- export + stats
def export_fbx(objs, fname):
    path = os.path.join(FBX_DIR, fname)
    for o in objs:   # renders isolate collections; a hidden object cannot be selected and would export empty
        for c in o.users_collection:
            c.hide_viewport = False
            lc = bpy.context.view_layer.layer_collection.children.get(c.name)
            if lc:
                lc.exclude = False
                lc.hide_viewport = False
        o.hide_set(False)
    bpy.context.view_layer.update()
    for x in bpy.context.view_layer.objects:
        x.select_set(False)
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    assert all(o.select_get() for o in objs), f"could not select {[o.name for o in objs]} for {fname}"
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'MESH'},
                             apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL',
                             axis_forward='-Y', axis_up='Z', mesh_smooth_type='FACE',
                             use_mesh_modifiers=True, bake_anim=False, add_leaf_bones=False,
                             use_custom_props=False, path_mode='AUTO')
    return path


def record(prop, entry):
    data = {}
    if os.path.exists(STATS):
        with open(STATS) as f:
            data = json.load(f)
    data[prop] = entry
    with open(STATS, "w") as f:
        json.dump(data, f, indent=1)


def describe(objs):
    info = []
    for o in objs:
        lo, hi = dims_cm([o])
        info.append({
            "name": o.name, "tris": tris(o),
            "size_cm": [round((hi - lo)[i] * 100, 1) for i in range(3)],
            "min_cm": [round(lo[i] * 100, 1) for i in range(3)],
            "mats": [m.name for m in o.data.materials],
            "health": mesh_health(o),
            "uv": len(o.data.uv_layers),
            "loc": list(o.location), "scale": list(o.scale),
        })
    return info


def mat_table(objs):
    seen = {}
    for o in objs:
        for m in o.data.materials:
            seen[m.name] = {"hex": m.get("mr_hex"), "rough": m.get("mr_rough"), "metal": m.get("mr_metal")}
    return seen


def wrap_up(prop, cols, objs, export=False, weak="", small=False, extra_views=(), info_extra=None, render=True):
    """Render checks; if export: write one FBX per object (named after the object), record stats, rebuild README."""
    if render:
        render_rig()
        isolate(cols)
        render_views(prop, objs, small=small, extra_views=extra_views)
    info = describe(objs)
    print("PROPINFO", prop, json.dumps(info))
    if export:
        files = [export_fbx([o], o.name + ".fbx") for o in objs]
        entry = {"objects": info, "files": files, "mats": mat_table(objs), "weak": weak}
        if info_extra:
            entry.update(info_extra)
        record(prop, entry)
        exec(open(os.path.join(os.path.dirname(__file__), "make_readme.py")).read(), {"__name__": "readme"})
    save()
    return info


def save():
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
