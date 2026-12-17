"""Extra geometry helpers (profiles, prisms) for the overnight props."""
import bpy, bmesh, math
from mathutils import Vector
import mr_common as C


def extrude_profile_y(name, col, pts_xz, y0, y1, material=None, triangulate_caps=True):
    """Closed polygon in XZ (counter-clockwise seen from -Y), extruded from y0 to y1."""
    bm = bmesh.new()
    a = [bm.verts.new((x, y0, z)) for x, z in pts_xz]
    b = [bm.verts.new((x, y1, z)) for x, z in pts_xz]
    n = len(pts_xz)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    f0 = bm.faces.new(list(reversed(a)))
    f1 = bm.faces.new(b)
    if triangulate_caps:
        bmesh.ops.triangulate(bm, faces=[f0, f1], quad_method='BEAUTY', ngon_method='BEAUTY')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return C.obj_from_bm(name, bm, col, material)


def extrude_profile_z(name, col, pts_xy, z0, z1, material=None, triangulate_caps=True):
    """Closed polygon in XY, extruded from z0 to z1."""
    bm = bmesh.new()
    a = [bm.verts.new((x, y, z0)) for x, y in pts_xy]
    b = [bm.verts.new((x, y, z1)) for x, y in pts_xy]
    n = len(pts_xy)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((a[i], a[j], b[j], b[i]))
    f0 = bm.faces.new(list(reversed(a)))
    f1 = bm.faces.new(b)
    if triangulate_caps:
        bmesh.ops.triangulate(bm, faces=[f0, f1], quad_method='BEAUTY', ngon_method='BEAUTY')
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return C.obj_from_bm(name, bm, col, material)


def ellipse_xy(rx, ry, n, cx=0.0, cy=0.0):
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n)) for i in range(n)]


def smoothstep(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)
