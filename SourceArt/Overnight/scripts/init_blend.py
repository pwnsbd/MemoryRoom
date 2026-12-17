import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import mr_common as C

# Fresh factory file: rename its default scene, drop the default cube/camera/light of THIS new file only.
sc = bpy.context.scene
sc.name = C.SCENE
for o in list(sc.collection.all_objects):
    bpy.data.objects.remove(o, do_unlink=True)
for c in list(sc.collection.children):
    bpy.data.collections.remove(c)
C.render_rig()
print("ENGINE", sc.render.engine)
C.save()
