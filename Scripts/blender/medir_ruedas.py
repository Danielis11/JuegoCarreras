# Mide como estan modelados los neumaticos de un .glb de F1: eje de giro (caida/convergencia) y
# si el centro de la caja coincide con el centro real de la rueda (neumaticos aplastados por abajo).
# Uso: blender -b --factory-startup -P medir_ruedas.py -- coche.glb
import bpy, sys, math
from mathutils import Vector, Matrix

glb = sys.argv[sys.argv.index("--") + 1]
PALABRAS_NEUMATICO = ("tread", "sidewall", "tyre", "tire", "wheels")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
verts = []
for o in bpy.context.scene.objects:
    if o.type != 'MESH':
        continue
    m = " ".join(s.material.name.lower() for s in o.material_slots if s.material)
    if any(p in m for p in PALABRAS_NEUMATICO):
        verts += [o.matrix_world @ v.co for v in o.data.vertices]
lo = Vector(map(min, *zip(*verts)))
hi = Vector(map(max, *zip(*verts)))
eje = 0 if (hi.x - lo.x) > (hi.y - lo.y) else 1
lat = 1 - eje
ml, mt = (lo[eje] + hi[eje]) / 2, (lo[lat] + hi[lat]) / 2
grupos = {}
for v in verts:
    grupos.setdefault((v[eje] > ml, v[lat] > mt), []).append(v)
for q, vs in sorted(grupos.items()):
    n = len(vs)
    c = sum(vs, Vector()) / n
    cov = [[sum((v[i] - c[i]) * (v[j] - c[j]) for v in vs) / n for j in range(3)] for i in range(3)]
    # vector propio de menor varianza (iteracion de potencia sobre la inversa aproximada)
    M = Matrix(cov)
    try:
        Mi = M.inverted()
    except ValueError:
        Mi = M
    a = Vector((0, 0, 0)); a[lat] = 1
    for _ in range(60):
        a = (Mi @ a).normalized()
    if a[lat] < 0:
        a = -a
    caida = math.degrees(math.asin(max(-1, min(1, a.z))))
    conv = math.degrees(math.atan2(a[eje], a[lat]))
    blo = Vector(map(min, *zip(*vs))); bhi = Vector(map(max, *zip(*vs)))
    r_long = (bhi[eje] - blo[eje]) / 2
    r_alt = (bhi.z - blo.z) / 2
    cz_caja = (bhi.z + blo.z) / 2
    cz_real = bhi.z - r_long
    print("RUEDA %s verts %d  caida %.2f grados  convergencia %.2f grados  radio largo %.4f alto %.4f  desfase centro Z %.2f mm  centro medio vs caja %.2f mm" % (
        q, n, caida, conv, r_long, r_alt, (cz_caja - cz_real) * 1000, (c.z - cz_caja) * 1000))
