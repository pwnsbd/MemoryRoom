import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, bmesh
from mathutils import Vector
import mr_common as C

EXPORT = "export" in sys.argv
oat = C.mat("M_MR_Wool_Oat", "#B8A58C", 0.95, sheen=0.5)
rust = C.mat("M_MR_Wool_Rust", "#7A4632", 0.95, sheen=0.5)
moss = C.mat("M_MR_Wool_Moss", "#5F634A", 0.95, sheen=0.5)
col = C.fresh_collection("MR_Rug")

# braided oval (stadium) rug: 200 x 140 cm, concentric braid bands of equal width
HL = 0.30                 # half length of the centre line
BANDS = [1, 0, 0, 2, 0, 0, 0, 1, 0, 0, 2, 0, 0, 1]   # material index per band, centre to edge (0 oat, 1 rust, 2 moss)
D0, DW = 0.0, 0.07
SUB = 2
K, M = 21, 4              # points per end arc, per straight side


def ring(d):
    pts = []
    for i in range(K):                       # right arc, -90..90
        a = math.radians(-90 + 180 * i / (K - 1))
        pts.append((HL + d * math.cos(a), d * math.sin(a)))
    for i in range(1, M):                    # top straight, right to left
        pts.append((HL - 2 * HL * i / M, d))
    for i in range(K):                       # left arc, 90..270
        a = math.radians(90 + 180 * i / (K - 1))
        pts.append((-HL + d * math.cos(a), d * math.sin(a)))
    for i in range(1, M):                    # bottom straight, left to right
        pts.append((-HL + 2 * HL * i / M, -d))
    return pts


bm = bmesh.new()
rings, mats = [], []
d_start = 0.035
nb = len(BANDS)
for b in range(nb):
    for s in range(SUB):
        f = s / SUB
        d = d_start + (b + f) * (0.70 - d_start) / nb
        z = 0.004 + 0.006 * math.sin(math.pi * f) if b > 0 or s > 0 else 0.008
        rings.append([bm.verts.new((x, y, z)) for x, y in ring(d)])
        mats.append(BANDS[b])
rings.append([bm.verts.new((x, y, 0.004)) for x, y in ring(0.70)])
N = len(rings[0])
for r in range(len(rings) - 1):
    a, c = rings[r], rings[r + 1]
    for i in range(N):
        j = (i + 1) % N
        f = bm.faces.new((a[i], a[j], c[j], c[i]))
        f.material_index = mats[r]
# centre cap (raised oat-rust knot) and outer wall + flat bottom
cap = bm.faces.new(list(reversed(rings[0])))
cap.material_index = BANDS[0]
bot = [bm.verts.new((v.co.x, v.co.y, 0.0)) for v in rings[-1]]
for i in range(N):
    j = (i + 1) % N
    f = bm.faces.new((rings[-1][i], bot[i], bot[j], rings[-1][j]))
    f.material_index = BANDS[-1]
fb = bm.faces.new(bot)
fb.material_index = BANDS[-1]
bmesh.ops.triangulate(bm, faces=[cap, fb], quad_method='BEAUTY', ngon_method='BEAUTY')
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
rug = C.obj_from_bm("SM_MR_Rug", bm, col)
for m in (oat, rust, moss):
    rug.data.materials.append(m)
C.finish(rug, smooth_angle=60)
C.wrap_up("rug", ["MR_Rug"], [rug], export=EXPORT,
          weak="Braided cabin rug as a stadium oval (straight centre line, equal-width bands), so its ends are rounder than a true ellipse. "
               "Band colour comes from 3 material slots; the braid texture itself should come from a tiling normal map along each band.",
          extra_views=[("detail", 'PERSP')])


