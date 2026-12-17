"""Re-import every exported FBX into an empty scene and report size, triangles, materials, scale. Run: blender -b --factory-startup --python verify_fbx.py"""
import bpy, os, glob
D = r"Z:\PM Journey\Game\MemoryRoom\SourceArt\Overnight\Props"
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o)
for f in sorted(glob.glob(os.path.join(D, "*.fbx"))):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=f)
    new = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    for o in new:
        me = o.data
        me.calc_loop_triangles()
        dims = [round(v * 100, 1) for v in o.dimensions]
        print("VERIFYINFO", os.path.basename(f), o.name, "dims_cm", dims, "tris", len(me.loop_triangles),
              "scale", [round(s, 3) for s in o.scale], "rot", [round(r, 3) for r in o.rotation_euler], "mats", [m.name for m in me.materials],
              "uv", len(me.uv_layers))
    if not new:
        print("VERIFYINFO", os.path.basename(f), "NO MESH")
