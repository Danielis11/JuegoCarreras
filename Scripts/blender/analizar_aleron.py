# Lista las piezas sueltas de la zona alta del aleron trasero de un FBX de F1 (ya preparado: frente +X, suelo Z=0)
import bpy, sys
from mathutils import Vector
args = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=args[0])
car = [o for o in bpy.context.scene.objects if o.type == 'MESH' and o.name.startswith("Carroceria")][0]
mw = car.matrix_world
P = [mw @ v.co for v in car.data.vertices]
xs = [p.x for p in P]; zs = [p.z for p in P]
xmin = min(xs)
tras = [p for p in P if p.x < xmin + 0.45]
ztop = max(p.z for p in tras)
print("CAJA x %.2f..%.2f z %.2f..%.2f  top aleron %.3f" % (xmin, max(xs), min(zs), max(zs), ztop))
bpy.context.view_layer.objects.active = car
car.select_set(True)
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.separate(type='LOOSE'); bpy.ops.object.mode_set(mode='OBJECT')
n = 0
for o in [o for o in bpy.context.selected_objects if o.type == "MESH"]:
    Q = [o.matrix_world @ v.co for v in o.data.vertices]
    lo = Vector((min(q.x for q in Q), min(q.y for q in Q), min(q.z for q in Q)))
    hi = Vector((max(q.x for q in Q), max(q.y for q in Q), max(q.z for q in Q)))
    if hi.x < xmin + 0.6 and hi.z > ztop - 0.35:
        mats = ",".join(s.material.name[:18] for s in o.material_slots if s.material)
        print("PIEZA v=%6d x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f %s" % (len(Q), lo.x, hi.x, lo.y, hi.y, lo.z, hi.z, mats))
        n += 1
print("PIEZAS", n, "de", len(bpy.context.selected_objects))
