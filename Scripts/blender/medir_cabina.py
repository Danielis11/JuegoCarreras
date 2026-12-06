# Perfil de la cabina de un FBX de F1 ya preparado (frente +X, suelo Z=0): altura maxima de la carroceria
# en el eje central por tramos de 10 cm, para colocar la camara del piloto.
import bpy, sys
from mathutils import Vector
fbx = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=fbx)
perfil = {}
volante = []
for o in bpy.context.scene.objects:
    if o.type != 'MESH' or not o.name.startswith("Carroceria"):
        continue
    mw = o.matrix_world
    mats = [s.material.name.lower() if s.material else "" for s in o.material_slots]
    for p in o.data.polygons:
        es_volante = "steering" in mats[p.material_index] if p.material_index < len(mats) else False
        for vi in p.vertices:
            v = mw @ o.data.vertices[vi].co
            if abs(v.y) < 0.2 and -1.0 < v.x < 1.2:
                k = round(v.x * 10) / 10
                perfil[k] = max(perfil.get(k, -9), v.z)
            if es_volante:
                volante.append(v)
for k in sorted(perfil):
    print("PERFIL x=%5.2f  zmax=%.2f" % (k, perfil[k]))
if volante:
    c = sum(volante, Vector()) / len(volante)
    print("VOLANTE", tuple(round(x, 2) for x in c))
