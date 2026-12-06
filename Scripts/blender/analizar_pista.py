# Analiza un FBX de circuito: objetos, triangulos, materiales y limites.
# uso: blender -b --factory-startup -P analizar_pista.py -- pista.fbx salida.txt
import sys
from collections import Counter

import bpy
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=args[0])
out = open(args[1], "w", encoding="utf-8")

mallas = [o for o in bpy.context.scene.objects if o.type == "MESH"]
out.write("objetos: %d  mallas: %d  unidad escena: %s\n" % (len(bpy.context.scene.objects), len(mallas), bpy.context.scene.unit_settings.scale_length))
tipos = Counter(o.type for o in bpy.context.scene.objects)
out.write("tipos: %s\n" % dict(tipos))
lo = Vector((1e18, 1e18, 1e18))
hi = -lo
total = 0
filas = []
mats = Counter()
for o in mallas:
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    total += tris
    bb = [o.matrix_world @ Vector(c) for c in o.bound_box]
    a = Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))
    b = Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb)))
    lo = Vector((min(lo.x, a.x), min(lo.y, a.y), min(lo.z, a.z)))
    hi = Vector((max(hi.x, b.x), max(hi.y, b.y), max(hi.z, b.z)))
    ms = [s.material.name if s.material else "-" for s in o.material_slots]
    for m in ms:
        mats[m] += tris
    filas.append((tris, o.name, ms, b - a))
out.write("triangulos: %d\nlimites: %s .. %s  tam %s\n\n" % (total, tuple(round(v, 1) for v in lo), tuple(round(v, 1) for v in hi), tuple(round(v, 1) for v in hi - lo)))
filas.sort(reverse=True)
for t, n, ms, tam in filas[:150]:
    out.write("%8d  %-45s tam=%s mats=%s\n" % (t, n[:45], tuple(round(v, 1) for v in tam), ",".join(ms)[:150]))
out.write("\n--- materiales por triangulos ---\n")
for m, t in mats.most_common(200):
    out.write("%8d  %s\n" % (t, m))
out.close()
