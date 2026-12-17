import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import mr_common as C
import geo as G

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DO_EXPORT = "export" in ARGS

cloth = C.mat("M_MR_AlbumCloth", "#3E4A3D", 0.85, sheen=0.4)
leather = C.mat("M_MR_Leather", "#5A3A26", 0.5)
page = C.mat("M_MR_PageBlack", "#1E1B18", 0.9)

BOARD_T = 0.003
LEA = 0.0008  # leather thickness


def corners(col, x_out, y_half, z0, z1, tag):
    out = []
    for sy in (1, -1):
        e = 0.0008
        pts = [(x_out + e, sy * (y_half + e)), (x_out - 0.04, sy * (y_half + e)), (x_out + e, sy * (y_half - 0.04))]
        if sy < 0:
            pts = list(reversed(pts))
        o = G.extrude_profile_z(f"{tag}_corner{sy}", col, pts, z0 - e, z1 + e, leather)
        C.add_bevel(o, 0.0004, 1)
        out.append(o)
    return out


def arc(a, b, n, x_sign=-1, t0=-90, t1=90):
    return [(x_sign * a * math.cos(math.radians(t)), b * math.sin(math.radians(t)))
            for t in [t0 + (t1 - t0) * i / n for i in range(n + 1)]]


# ------------------------------------------------------------------ closed album
col = C.fresh_collection("MR_AlbumClosed")
W, H, T = 0.334, 0.30, 0.040  # board span from hinge, board height, total thickness
zt = T / 2
parts = []
for sz, tag in ((1, "front"), (-1, "back")):
    z0 = sz * (zt - BOARD_T / 2)
    parts.append(C.box(f"board_{tag}", col, (W, H, BOARD_T), (W / 2, 0, z0), cloth, bevel=0.0012, segs=2))
    zlo, zhi = z0 - BOARD_T / 2, z0 + BOARD_T / 2
    parts += corners(col, W, H / 2, zlo, zhi, tag)
# page block (black card edges)
blk = C.box("pages", col, (0.322, 0.284, T - 2 * BOARD_T - 0.0004), (0.003 + 0.161, 0, 0), page, bevel=0.0015, segs=2)
parts.append(blk)
# leather spine wrap: C-profile, quarter-bound 4.5 cm onto each board
ql = 0.045
outer = arc(0.0065, zt + LEA, 10)
inner = arc(0.0035, zt, 10)
prof = [(ql, -(zt + LEA))] + outer + [(ql, zt + LEA), (ql, zt)] + list(reversed(inner)) + [(ql, -zt)]
spine = G.extrude_profile_y("spine", col, prof, -H / 2 - 0.0005, H / 2 + 0.0005, leather)
C.add_bevel(spine, 0.0004, 1, angle=50)
parts.append(spine)
# two raised bands on the spine
for yb in (-0.085, 0.085):
    bo = arc(0.0085, zt + LEA + 0.0012, 10, t0=-62, t1=62)
    bi = arc(0.0060, zt + LEA - 0.0005, 10, t0=-62, t1=62)
    bprof = bo + list(reversed(bi))
    band = G.extrude_profile_y(f"band{yb}", col, bprof, yb - 0.004, yb + 0.004, leather)
    C.add_bevel(band, 0.0012, 2, angle=30)
    parts.append(band)
# leather title label on the front cover (the folder name is debossed into it in Unreal)
lab = C.box("label", col, (0.13, 0.045, 0.0012), (0.045 + (W - 0.045) / 2, 0.075, zt + 0.0006), leather, bevel=0.0005, segs=1)
parts.append(lab)
closed = C.join(parts, "SM_MR_AlbumClosed")
C.finish(closed)

# ------------------------------------------------------------------ open set (origin = hinge line at gutter)
col2 = C.fresh_collection("MR_AlbumOpen")
DIP = 0.008      # page surface rise from gutter to the flat area
BOT = -0.005     # page block bottom
XS = [0.0015, 0.012, 0.025, 0.045, 0.075, 0.12, 0.18, 0.25, 0.3215]  # 8 segments, dense near the spine


def ztop(x):
    return DIP * G.smoothstep(0.0, 0.075, abs(x))


def block(side):
    s = 1 if side == "R" else -1
    xs = [0.0015, 0.008, 0.016, 0.026, 0.038, 0.052, 0.068, 0.09, 0.2, 0.3215]
    top = [(s * x, ztop(x)) for x in reversed(xs)]
    prof = [(s * 0.0015, BOT), (s * 0.3215, BOT)] + top
    if s < 0:
        prof = list(reversed(prof))
    o = G.extrude_profile_y(f"pages{side}", col2, prof, -0.14, 0.14, page)
    C.add_bevel(o, 0.001, 1, angle=60)
    return o


def board(side):
    s = 1 if side == "R" else -1
    x0, x1 = 0.010, 0.332
    o = C.box(f"board{side}", col2, (x1 - x0, 0.30, BOARD_T), (s * (x0 + x1) / 2, 0, BOT - BOARD_T / 2), cloth, bevel=0.0012)
    cs = corners(col2, x1, 0.15, BOT - BOARD_T, BOT, f"c{side}")
    if s < 0:
        for c in cs:
            C.apply_all(c)
            c.data.transform(__import__("mathutils").Matrix.Scale(-1, 4, (1, 0, 0)))
            c.data.flip_normals()
    return [o] + cs


left_parts = board("L") + [block("L")]
right_parts = board("R") + [block("R")]
sp = C.box("spineO", col2, (0.038, 0.301, 0.0032), (0, 0, BOT - BOARD_T - 0.0006), leather, bevel=0.0012)
left_parts.append(sp)
left = C.join(left_parts, "SM_MR_AlbumOpen_Left")
right = C.join(right_parts, "SM_MR_AlbumOpen_Right")
for o in (left, right):
    C.finish(o)

# turning page: 8 width segments, rest pose lying on the right block, hinge = origin, Y axis
PT = 0.0008
lift = 0.0002
topc = [(x, ztop(x) + lift + PT) for x in XS]
botc = [(x, ztop(x) + lift) for x in XS]
pprof = list(reversed(topc)) + botc
pg = G.extrude_profile_y("SM_MR_AlbumPage", col2, pprof, -0.14, 0.14, page, triangulate_caps=False)
C.finish(pg, smooth_angle=60)

# ------------------------------------------------------------------ check renders
C.render_rig()
C.isolate(["MR_AlbumClosed"])
C.render_views("album_closed", [closed], small=True, extra_views=[("detail", 'PERSP')])
C.isolate(["MR_AlbumOpen"])
C.render_views("album_open", [left, right, pg], small=True, extra_views=[("detail", 'PERSP')])
# a posed check: the page mid-turn (render-only pose, reset afterwards)
pg.rotation_euler = (0, math.radians(-75), 0)
C.render_views("album_open_turning", [left, right, pg], small=True, extra_views=[])
pg.rotation_euler = (0, 0, 0)

objs = [closed, left, right, pg]
info = C.describe(objs)
print("ALBUMINFO", info)
if DO_EXPORT:
    files = [C.export_fbx([closed], "SM_MR_AlbumClosed.fbx"),
             C.export_fbx([left], "SM_MR_AlbumOpen_Left.fbx"),
             C.export_fbx([right], "SM_MR_AlbumOpen_Right.fbx"),
             C.export_fbx([pg], "SM_MR_AlbumPage.fbx")]
    C.record("album", {"objects": info, "files": files, "mats": C.mat_table(objs)})
C.save()
