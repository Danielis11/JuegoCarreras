# Convierte un .glb de F1 en un FBX con esqueleto de vehiculo para Unreal (Chaos):
#   huesos Root + Wheel_Front_Left/Right + Wheel_Rear_Left/Right, ruedas separadas de la carroceria,
#   frente hacia +X, suelo en Z=0, centro entre ejes en el origen.
# Uso: blender -b --factory-startup -P preparar_f1.py -- entrada.glb salida.fbx [largo_m]
import bpy, sys, math, json
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index("--") + 1:]
ENTRADA, SALIDA = args[0], args[1]
LARGO = float(args[2]) if len(args) > 2 else 0.0   # >0: largo total en m; <0: batalla (entre ejes) en m

PALABRAS_RUEDA = ("wheel", "hub", "disc", "tread", "sidewall", "tyre", "tire", "rim")
PALABRAS_NEUMATICO = ("tread", "sidewall", "tyre", "tire", "wheels")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=ENTRADA)
for o in list(bpy.context.scene.objects):
    if o.type != 'MESH':
        continue
    mw = o.matrix_world.copy()
    o.parent = None
    o.matrix_world = mw
for o in list(bpy.context.scene.objects):
    if o.type != 'MESH':
        bpy.data.objects.remove(o)
mallas = [o for o in bpy.context.scene.objects if o.type == 'MESH']
for o in mallas:
    if o.data.users > 1:
        o.data = o.data.copy()
    o.data.transform(o.matrix_world)
    o.matrix_world = Matrix.Identity(4)


def material(o):
    return " ".join(s.material.name.lower() for s in o.material_slots if s.material)


def es(o, palabras):
    m = material(o)
    return any(p in m for p in palabras)


# ---- separar piezas sueltas de las mallas de ruedas
# modelos "horneados" en una sola malla (sin materiales de rueda): se buscan las ruedas por geometria
POR_GEOMETRIA = not any(es(o, PALABRAS_RUEDA) for o in mallas)
if POR_GEOMETRIA:
    print("SIN MATERIALES DE RUEDA: se buscan los neumaticos por su forma")
piezas_rueda = []
for o in mallas:
    if not POR_GEOMETRIA and not es(o, PALABRAS_RUEDA):
        continue
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.separate(type='LOOSE')
    bpy.ops.object.mode_set(mode='OBJECT')
    piezas_rueda += list(bpy.context.selected_objects)
cuerpo = [o for o in bpy.context.scene.objects if o.type == 'MESH' and o not in piezas_rueda]


def caja(objs):
    lo = Vector((1e9,) * 3)
    hi = -lo
    for o in objs:
        for v in o.data.vertices:
            lo = Vector(map(min, lo, v.co))
            hi = Vector(map(max, hi, v.co))
    return lo, hi


lo, hi = caja([o for o in bpy.context.scene.objects if o.type == 'MESH'])
eje = 0 if (hi.x - lo.x) > (hi.y - lo.y) else 1  # eje longitudinal = el horizontal mas largo
lat = 1 - eje
if POR_GEOMETRIA:
    # neumatico: pieza redonda de lado (alto ~ largo), apoyada en el suelo, mas estrecha que alta y en una esquina
    def parece_neumatico(o):
        a, b = caja([o])
        alto, largo, ancho = b.z - a.z, b[eje] - a[eje], b[lat] - a[lat]
        return (alto > 0.12 * (hi.z - lo.z) and abs(alto - largo) < 0.12 * alto and ancho < alto * 0.9
                and a.z - lo.z < 0.04 * (hi.z - lo.z) and len(o.data.vertices) > 40)
    neum = [o for o in piezas_rueda if parece_neumatico(o)]
    # nos quedamos con la pieza mas grande de cada esquina (la goma), por si hay varias
    mejor = {}
    ml, mt = (lo[eje] + hi[eje]) / 2, (lo[lat] + hi[lat]) / 2
    for o in neum:
        a, b = caja([o])
        cc = (a + b) / 2
        q = (cc[eje] > ml, cc[lat] > mt)
        if q not in mejor or (b.z - a.z) > mejor[q][1]:
            mejor[q] = (o, b.z - a.z)
    neum = [v[0] for v in mejor.values()]
    print("NEUMATICOS POR FORMA", len(neum))
else:
    neum = [o for o in piezas_rueda if es(o, PALABRAS_NEUMATICO)]
nlo, nhi = caja(neum)
medio_l = (nlo[eje] + nhi[eje]) / 2
medio_t = (nlo[lat] + nhi[lat]) / 2


def centro(o):
    a, b = caja([o])
    return (a + b) / 2


def cuadrante(p):
    return (1 if p[eje] > medio_l else 0, 1 if p[lat] > medio_t else 0)


grupos = {}
for o in neum:
    grupos.setdefault(cuadrante(centro(o)), []).append(o)
import numpy as np


def eje_giro(objs):
    """Eje real de la rueda: la direccion de menor varianza de los vertices del neumatico (PCA)."""
    p = np.array([v.co[:] for o in objs for v in o.data.vertices])
    c = p.mean(axis=0)
    val, vec = np.linalg.eigh(np.cov((p - c).T))
    a = Vector(vec[:, 0])
    return a if a[lat] >= 0 else -a


ruedas = {}
for q, objs in grupos.items():
    a, b = caja(objs)
    ax = eje_giro(objs)
    # radio con la extension longitudinal (no le afecta que el neumatico este aplastado por abajo)
    radio = (b[eje] - a[eje]) / 2
    c = (a + b) / 2
    c.z = b.z - radio
    ruedas[q] = {"c": c, "ancho": b[lat] - a[lat], "radio": radio, "eje": ax}
    print("EJE_RUEDA", q, "caida %.2f conv %.2f grados, centro caja vs real %.1f mm" % (
        math.degrees(math.asin(max(-1.0, min(1.0, ax.z)))), math.degrees(math.asin(max(-1.0, min(1.0, ax[eje])))), ((a.z + b.z) / 2 - c.z) * 1000))
print("RUEDAS", {str(k): (tuple(round(x, 3) for x in v["c"]), round(v["ancho"], 3), round(v["radio"], 3)) for k, v in ruedas.items()})
assert len(ruedas) == 4, "no se encontraron 4 neumaticos"

# frente: en un F1 los neumaticos traseros son mas anchos
ancho_0 = ruedas[(0, 0)]["ancho"] + ruedas[(0, 1)]["ancho"]
ancho_1 = ruedas[(1, 0)]["ancho"] + ruedas[(1, 1)]["ancho"]
frente = 0 if ancho_0 < ancho_1 else 1
print("EJE", "XY"[eje], "frente", "+" if frente == 1 else "-", "anchos", round(ancho_0, 3), round(ancho_1, 3))

# ---- cada pieza suelta va a la rueda de su cuadrante si su centro cae en el buje
asign = {q: [] for q in ruedas}
rechazos = {}
for o in piezas_rueda:
    c = centro(o)
    q = cuadrante(c)
    r = ruedas[q]
    a, b = caja([o])
    # la pieza entera tiene que caber en el cilindro de la rueda (radios, tuercas, llanta, neumatico)
    d = max(math.hypot(v.co[eje] - r["c"][eje], v.co.z - r["c"].z) for v in o.data.vertices)
    dentro_lat = a[lat] > r["c"][lat] - r["ancho"] * 0.8 and b[lat] < r["c"][lat] + r["ancho"] * 0.8
    if d < r["radio"] * 1.08 and dentro_lat:
        asign[q].append(o)
    else:
        cuerpo.append(o)
        k = material(o)[:20]
        rech = rechazos.setdefault(k, [0, 0, 0.0])
        rech[0] += 1
        rech[1] += len(o.data.vertices)
        rech[2] = max(rech[2], round(d / r["radio"], 2))
print("RECHAZOS (material: piezas, vertices, d/R max)", rechazos)
print("PIEZAS_RUEDA", {str(q): len(v) for q, v in asign.items()}, "a_carroceria", len(piezas_rueda) - sum(len(v) for v in asign.values()))

# ---- enderezar cada rueda: si el modelo trae caida o convergencia, al girar sobre el eje del hueso
#      la rueda "baila" (tiembla). Se gira cada rueda sobre su centro para que su eje quede lateral puro.
for q, objs in asign.items():
    r = ruedas[q]
    destino = Vector((0.0, 0.0, 0.0)); destino[lat] = 1.0
    giro = r["eje"].rotation_difference(destino).to_matrix().to_4x4()
    if r["eje"].angle(destino) < math.radians(0.05):
        continue
    T = Matrix.Translation(r["c"]) @ giro @ Matrix.Translation(-r["c"])
    for o in objs:
        o.data.transform(T)
    print("ENDEREZADA", q, "%.2f grados" % math.degrees(r["eje"].angle(destino)))

# ---- transformacion final: frente a +X, centro entre ejes al origen, suelo a Z=0, escala
c_l = (ruedas[(0, 0)]["c"][eje] + ruedas[(1, 0)]["c"][eje]) / 2
suelo = nlo.z
largo = hi[eje] - lo[eje]
batalla = abs(ruedas[(0, 0)]["c"][eje] - ruedas[(1, 0)]["c"][eje])
esc = LARGO / largo if LARGO > 0 else (-LARGO / batalla if LARGO < 0 else 1.0)
print("ESCALA", round(esc, 4), "batalla", round(batalla * esc, 3), "largo", round(largo * esc, 3))
desp = Vector((0.0, 0.0, -suelo))
desp[eje] = -c_l
desp[lat] = -medio_t
if eje == 0:
    ang = 0.0 if frente == 1 else math.pi
else:
    ang = -math.pi / 2 if frente == 1 else math.pi / 2
M = Matrix.Scale(esc, 4) @ Matrix.Rotation(ang, 4, 'Z') @ Matrix.Translation(desp)
for o in bpy.context.scene.objects:
    if o.type == 'MESH':
        o.data.transform(M)


# ---- aleta del DRS: el elemento superior (el mas alto) del aleron trasero se exporta aparte
#      (<salida>_Aleta.fbx, en coordenadas del coche) para poder girarlo en el juego al abrir el DRS
import bmesh


def componentes(o):
    """Piezas conexas de una malla: lista de (indices de cara, caja)."""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.verts.ensure_lookup_table()
    padre = list(range(len(bm.verts)))

    def raiz(i):
        while padre[i] != i:
            padre[i] = padre[padre[i]]
            i = padre[i]
        return i
    for e in bm.edges:
        a, b = raiz(e.verts[0].index), raiz(e.verts[1].index)
        if a != b:
            padre[a] = b
    piezas = {}
    for f in bm.faces:
        r = raiz(f.verts[0].index)
        d = piezas.setdefault(r, [[], Vector((1e9,) * 3), Vector((-1e9,) * 3)])
        d[0].append(f.index)
        for v in f.verts:
            d[1] = Vector(map(min, d[1], v.co))
            d[2] = Vector(map(max, d[2], v.co))
    bm.free()
    return list(piezas.values())


def separar_aleta():
    xmin = min(v.co.x for o in cuerpo for v in o.data.vertices)
    piezas = []   # (objeto, caras, lo, hi)
    for o in cuerpo:
        for caras, a, b in componentes(o):
            if b.x < xmin + 0.6:
                piezas.append((o, caras, a, b))
    anchas = [p for p in piezas if p[3].y - p[2].y > 0.5 and p[3].x - p[2].x < 0.45 and p[3].z - p[2].z < 0.3]
    if not anchas:
        print("ALETA: sin elementos anchos en el aleron trasero")
        return None
    ztop = max(p[3].z for p in anchas)
    aleta = [p for p in anchas if p[3].z > ztop - 0.012]
    lo = Vector(map(min, *[p[2] for p in aleta])) if len(aleta) > 1 else aleta[0][2].copy()
    hi = Vector(map(max, *[p[3] for p in aleta])) if len(aleta) > 1 else aleta[0][3].copy()
    if hi.x - lo.x < 0.03 or hi.z - lo.z < 0.03:
        print("ALETA: el elemento superior es una varilla (%.3f x %.3f m), no una aleta: sin DRS movil" % (hi.x - lo.x, hi.z - lo.z))
        return None
    if hi.x - lo.x > 0.3 or hi.z - lo.z > 0.16:
        print("ALETA: el elemento superior no esta separado del resto (%.2f x %.2f m): sin DRS movil" % (hi.x - lo.x, hi.z - lo.z))
        return None
    # tornilleria y detalles pequenos que estan dentro de la aleta
    for p in piezas:
        if p in aleta:
            continue
        if all(lo[k] - 0.008 <= p[2][k] and p[3][k] <= hi[k] + 0.008 for k in range(3)) and (p[3] - p[2]).length < 0.12:
            aleta.append(p)
    # separar las caras elegidas de cada objeto
    resultado = []
    por_obj = {}
    for o, caras, a, b in aleta:
        por_obj.setdefault(o, []).extend(caras)
    for o, caras in por_obj.items():
        sel = set(caras)
        bpy.ops.object.select_all(action='DESELECT')
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_mode(type='FACE')
        bpy.ops.mesh.select_all(action='DESELECT')
        bm = bmesh.from_edit_mesh(o.data)
        bm.faces.ensure_lookup_table()
        for i in sel:
            bm.faces[i].select_set(True)
        bm.select_flush_mode()
        bmesh.update_edit_mesh(o.data)
        bpy.ops.mesh.separate(type='SELECTED')
        bpy.ops.object.mode_set(mode='OBJECT')
        resultado += [x for x in bpy.context.selected_objects if x != o]
    print("ALETA piezas %d, caja x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f" % (len(aleta), lo.x, hi.x, lo.y, hi.y, lo.z, hi.z))
    return resultado, lo, hi


aleta = separar_aleta()


def nombre(q):
    p = M @ ruedas[q]["c"]
    # tras la rotacion el frente es +X y el lado izquierdo del coche es +Y en Blender
    return ("Wheel_Front_" if p.x > 0 else "Wheel_Rear_") + ("Left" if p.y > 0 else "Right")


def unir(objs, nombre_obj):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = nombre_obj
    return ob


info = {"escala": esc, "ruedas": {}}
objs_finales = {"Root": unir(cuerpo, "Carroceria")}
for q, objs in asign.items():
    n = nombre(q)
    p = M @ ruedas[q]["c"]
    info["ruedas"][n] = {"pos_cm": [p.x * 100, -p.y * 100, p.z * 100], "radio_cm": ruedas[q]["radio"] * esc * 100,
                         "ancho_cm": ruedas[q]["ancho"] * esc * 100, "piezas": len(objs)}
    if not objs:
        raise RuntimeError("rueda sin piezas: " + n)
    objs_finales[n] = unir(objs, "Malla_" + n)
lo2, hi2 = caja(list(objs_finales.values()))
info["caja_cm"] = [[lo2.x * 100, -hi2.y * 100, lo2.z * 100], [hi2.x * 100, -lo2.y * 100, hi2.z * 100]]

if aleta:
    objs_aleta, alo, ahi = aleta
    bpy.ops.object.select_all(action='DESELECT')
    ob_aleta = unir(objs_aleta, "Aleta")
    ob_aleta.select_set(True)
    bpy.ops.export_scene.fbx(filepath=SALIDA.replace(".fbx", "_Aleta.fbx"), use_selection=True, object_types={'MESH'},
                             mesh_smooth_type='FACE', path_mode='COPY', embed_textures=False, apply_unit_scale=True,
                             apply_scale_options='FBX_SCALE_NONE')
    # en Unreal: X igual, Y cambiado de signo, cm
    info["aleta_cm"] = [[alo.x * 100, -ahi.y * 100, alo.z * 100], [ahi.x * 100, -alo.y * 100, ahi.z * 100]]
    bpy.data.objects.remove(ob_aleta)

# ---- armadura (el objeto se llama "Armature" para que Unreal no lo convierta en un hueso extra)
bpy.ops.object.select_all(action='DESELECT')
arm_data = bpy.data.armatures.new("Armature")
arm = bpy.data.objects.new("Armature", arm_data)
bpy.context.scene.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
raiz = arm_data.edit_bones.new("Root")
raiz.head = (0, 0, 0)
raiz.tail = (0, 0.3, 0)
for q in asign:
    p = M @ ruedas[q]["c"]
    b = arm_data.edit_bones.new(nombre(q))
    b.head = p
    b.tail = p + Vector((0, 0.2, 0))
    b.parent = raiz
bpy.ops.object.mode_set(mode='OBJECT')

for hueso, ob in objs_finales.items():
    ob.vertex_groups.clear()
    g = ob.vertex_groups.new(name=hueso)
    g.add(list(range(len(ob.data.vertices))), 1.0, 'REPLACE')
    ob.parent = arm
    mod = ob.modifiers.new("Armature", 'ARMATURE')
    mod.object = arm

bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.fbx(filepath=SALIDA, use_selection=False, object_types={'ARMATURE', 'MESH'},
                         add_leaf_bones=False, bake_anim=False, mesh_smooth_type='FACE',
                         path_mode='COPY', embed_textures=True, apply_unit_scale=True,
                         apply_scale_options='FBX_SCALE_NONE', use_armature_deform_only=True)
json.dump(info, open(SALIDA.replace(".fbx", ".json"), "w"), indent=1)
print("INFO", json.dumps(info))
print("LISTO", SALIDA)
