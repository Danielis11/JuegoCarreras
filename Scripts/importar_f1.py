# Importa los monoplazas de F1 (Importar/F1/fbx/*.fbx, generados con Scripts/blender/preparar_f1.py) en /Game/F1:
#   - malla esqueletica con huesos de rueda (esqueleto comun para los tres)
#   - materiales PBR del .glb original (importado con el importador glTF de Unreal) asignados por nombre
#   - asset de fisica de vehiculo: un solo cuerpo-caja en Root
#   - animacion de ruedas ABP_F1_Chaos (copia de la del vol. 1 apuntando al esqueleto F1)
import json
import os
import re

import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PROY = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DIR_F1 = os.path.join(PROY, "Importar", "F1")

out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_f1.log"), "w", encoding="utf-8")


def w(s):
    unreal.log("[F1] " + s)
    out.write(s + "\n")
    out.flush()


COCHES = [  # (carpeta, nombre del asset, glb original)
    ("Audi", "F1_Audi", "2026_audi_r26.glb"),
    ("RB22", "F1_RB22", "2026_redbull_rb22.glb"),
    ("Concept", "F1_Concept", "f1_car_concept.glb"),
    ("Ferrari", "F1_Ferrari", "2026_ferrari_sf-26.glb"),
    ("W17", "F1_W17", "2026_mercedes_w17.glb"),
    ("AMR23", "F1_AMR23", "aston_martin_f1_amr23_2023.glb"),
    ("Generico", "F1_Generico", "f1_2022_generic.glb"),
    ("Cadillac", "F1_Cadillac", "2026_cadillac_mac-26.glb"),
    ("Alpine", "F1_Alpine", "2025_alpine_a525.glb"),
    ("McLaren", "F1_McLaren", "gulf_mclaren_f1_2022_car.glb"),
]
# F1_SOLO=Cadillac[,Otro]: importa solo esos coches sin borrar los demas (reutiliza el esqueleto comun)
SOLO = [c for c in os.environ.get("F1_SOLO", "").split(",") if c]
if SOLO:
    COCHES = [c for c in COCHES if c[0] in SOLO]


def normal(n):
    n = str(n).lower()
    n = re.sub(r"^(mi_|m_|mat_)", "", n)
    return re.sub(r"[^a-z0-9]", "", n)


def importar_fbx(fbx, destino, nombre, esqueleto):
    t = unreal.AssetImportTask()
    t.filename = fbx
    t.destination_path = destino
    t.destination_name = nombre
    t.automated = True
    t.save = True
    t.replace_existing = True
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = True
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.import_materials = True
    ui.import_textures = True
    ui.import_animations = False
    ui.create_physics_asset = True
    if esqueleto:
        ui.skeleton = esqueleto
    d = ui.skeletal_mesh_import_data
    d.set_editor_property("import_morph_targets", False)
    d.set_editor_property("convert_scene", True)
    d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    t.options = ui
    AT.import_asset_tasks([t])
    return list(t.imported_object_paths)


def importar_glb(glb, destino):
    t = unreal.AssetImportTask()
    t.filename = glb
    t.destination_path = destino
    t.automated = True
    t.save = True
    t.replace_existing = True
    AT.import_asset_tasks([t])
    return list(t.imported_object_paths)


def materiales_en(carpeta):
    res = {}
    for ruta in EAL.list_assets(carpeta, recursive=True, include_folder=False):
        a = EAL.find_asset_data(ruta)
        clase = str(a.asset_class_path.asset_name)
        if "Material" in clase and "Function" not in clase:
            res[normal(a.asset_name)] = ruta
    return res


try:
    # Se rehace todo desde cero (los .fbx/.glb de Importar/F1 son la fuente)
    esqueleto = None
    if SOLO:
        for carpeta, _, _ in COCHES:
            if EAL.does_directory_exist("/Game/F1/" + carpeta):
                EAL.delete_directory("/Game/F1/" + carpeta)
        esqueleto = unreal.load_asset("/Game/F1/Audi/F1_Audi").get_editor_property("skeleton")
        w("Solo %s, esqueleto %s" % (SOLO, esqueleto.get_path_name()))
    elif EAL.does_directory_exist("/Game/F1"):
        EAL.delete_directory("/Game/F1")
        w("Borrado /Game/F1 anterior")
    for carpeta, nombre, glb in COCHES:
        destino = "/Game/F1/" + carpeta
        fbx = os.path.join(DIR_F1, "fbx", nombre + ".fbx")
        info = json.load(open(fbx.replace(".fbx", ".json")))
        w("== %s" % nombre)
        rutas = importar_fbx(fbx, destino, nombre, esqueleto)
        w("FBX importado: %s" % rutas)
        sk = unreal.load_asset("%s/%s.%s" % (destino, nombre, nombre))
        if not sk:
            w("ERROR: no se creo la malla esqueletica")
            continue
        if esqueleto is None:
            esqueleto = sk.get_editor_property("skeleton")
            w("Esqueleto: %s" % esqueleto.get_path_name())
            try:
                pose = unreal.AnimPoseExtensions.get_reference_pose(esqueleto)
                for h in unreal.AnimPoseExtensions.get_bone_names(pose):
                    tr = unreal.AnimPoseExtensions.get_bone_pose(pose, h, unreal.AnimPoseSpaces.WORLD)
                    w("  hueso %-18s %s" % (h, tr.translation))
            except Exception as e:
                w("  (no se pudo leer la pose: %s)" % e)
        b = sk.get_bounds()
        w("Limites: origen %s extension %s" % (b.origin, b.box_extent))

        # ---- materiales PBR del glb
        dir_gltf = destino + "/GLTF"
        if not EAL.does_directory_exist(dir_gltf) or not EAL.list_assets(dir_gltf):
            r = importar_glb(os.path.join(DIR_F1, glb), dir_gltf)
            w("GLB importado: %d assets" % len(r))
        pbr = materiales_en(dir_gltf)
        mats = sk.get_editor_property("materials")
        cambiados = 0
        sk.modify(True)
        for m in mats:
            clave = normal(m.get_editor_property("material_slot_name"))
            ruta = pbr.get(clave)
            if not ruta:
                cand = [k for k in pbr if k.endswith(clave) or clave.endswith(k)]
                ruta = pbr[cand[0]] if cand else None
            if ruta:
                m.set_editor_property("material_interface", unreal.load_asset(ruta))
                cambiados += 1
            else:
                w("  sin material PBR para la ranura %s" % m.get_editor_property("material_slot_name"))
        sk.set_editor_property("materials", mats)
        w("Materiales PBR asignados: %d de %d" % (cambiados, len(mats)))
        # las mallas estaticas del glb y los materiales/texturas basicos del FBX no se usan: fuera
        for ruta in EAL.list_assets(dir_gltf, recursive=True, include_folder=False):
            if str(EAL.find_asset_data(ruta).asset_class_path.asset_name) == "StaticMesh":
                EAL.delete_asset(ruta)
        for ruta in EAL.list_assets(destino, recursive=False, include_folder=False):
            clase = str(EAL.find_asset_data(ruta).asset_class_path.asset_name)
            if clase.startswith("Material") or clase.startswith("Texture"):
                EAL.delete_asset(ruta)

        # ---- fisica: una caja para el chasis (sin alerones, que el suelo los rozaria)
        lo, hi = info["caja_cm"]
        # solo el monocasco, de 30 a 86 cm sobre el suelo: si la caja roza el asfalto o los pianos
        # (mallas de colision complejas) la fisica se atasca y el juego cae a 1-2 FPS
        largo = (hi[0] - lo[0]) * 0.62
        centro = unreal.Vector((hi[0] + lo[0]) / 2 - 10, 0, 58)
        medidas = unreal.Vector(largo, 120, 56)
        pa = sk.get_editor_property("physics_asset")
        w("Fisica: " + unreal.HerramientasF1.preparar_fisica_vehiculo(pa, "Root", centro, medidas))
        EAL.save_asset(pa.get_path_name(), only_if_is_dirty=False)
        EAL.save_asset(sk.get_path_name(), only_if_is_dirty=False)
        EAL.save_asset(sk.get_editor_property("skeleton").get_path_name(), only_if_is_dirty=False)
        for n, r in info["ruedas"].items():
            w("  rueda %-18s pos %s radio %.1f" % (n, [round(v, 1) for v in r["pos_cm"]], r["radio_cm"]))

    # ---- animacion de ruedas
    ABP = "/Game/F1/ABP_F1_Chaos"
    if esqueleto and not EAL.does_asset_exist(ABP):
        abp = EAL.duplicate_asset("/Game/JuegoCarreras/Vehiculos/ABP_Vol1_Chaos", ABP)
        abp.set_editor_property("target_skeleton", esqueleto)
        unreal.BlueprintEditorLibrary.compile_blueprint(abp)
        EAL.save_asset(ABP, only_if_is_dirty=False)
        w("Creada %s" % ABP)
    # Unreal no siempre guarda todo lo importado (esqueleto, texturas): se guarda la carpeta entera
    EAL.save_directory("/Game/F1", only_if_is_dirty=False, recursive=True)
    for carpeta, nombre, _ in COCHES:
        sk = unreal.load_asset("/Game/F1/%s/%s" % (carpeta, nombre))
        esq = sk.get_editor_property("skeleton") if sk else None
        con_mat = sum(1 for m in sk.get_editor_property("materials") if m.get_editor_property("material_interface")) if sk else 0
        w("Comprobacion %s: esqueleto=%s materiales=%d" % (nombre, esq.get_path_name() if esq else None, con_mat))
    w("LISTO")
except Exception as e:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
