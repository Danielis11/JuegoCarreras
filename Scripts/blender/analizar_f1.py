# Analiza un .glb de F1: dimensiones y piezas sueltas con forma de neumatico.
import bpy, sys, mathutils
glb = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
mallas = [o for o in bpy.context.scene.objects if o.type == 'MESH']
mn = mathutils.Vector((1e9,)*3); mx = -mn
for o in mallas:
    for c in o.bound_box:
        w = o.matrix_world @ mathutils.Vector(c)
        mn = mathutils.Vector(map(min, mn, w)); mx = mathutils.Vector(map(max, mx, w))
print("TOTAL min", tuple(round(v,3) for v in mn), "max", tuple(round(v,3) for v in mx), "objs", len(mallas))
for o in mallas:
    m = [o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
    a = mathutils.Vector(map(min, *[[p[i] for p in m] for i in range(3)])) if False else None
    lo = [min(p[i] for p in m) for i in range(3)]; hi = [max(p[i] for p in m) for i in range(3)]
    mat = o.active_material.name if o.active_material else "-"
    print("OBJ %-12s %-28s verts %6d  min %s max %s" % (o.name, mat[:28], len(o.data.vertices), [round(v,2) for v in lo], [round(v,2) for v in hi]))
