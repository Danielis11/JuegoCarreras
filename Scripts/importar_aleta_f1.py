# DRS: reimporta la malla de los F1 sin la aleta superior del aleron trasero (Importar/F1/fbx_drs, de
# Scripts/blender/regenerar_f1.sh) y crea la aleta como malla estatica /Game/F1/<coche>/<nombre>_Aleta,
# que ACocheF1 gira al abrir el DRS. Conserva esqueleto, fisica y materiales de cada coche.
import os, re
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PROY = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DIR = os.path.join(PROY, "Importar", "F1", "fbx_drs")
COCHES = [c for c in os.environ.get("F1_DRS", "Audi,RB22,Ferrari,W17,AMR23,Cadillac,Alpine").split(",") if c]
out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_aleta_f1.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def normal(n):
    n = str(n).lower()
    n = re.sub(r"^(mi_|m_|mat_)", "", n)
    return re.sub(r"[^a-z0-9]", "", n)


def tarea(fbx, destino, nombre, ui):
    t = unreal.AssetImportTask()
    t.filename = fbx
    t.destination_path = destino
    t.destination_name = nombre
    t.automated = True
    t.save = True
    t.replace_existing = True
    t.options = ui
    AT.import_asset_tasks([t])
    return list(t.imported_object_paths)


try:
    for c in COCHES:
        nombre = "F1_" + c
        destino = "/Game/F1/" + c
        fbx = os.path.join(DIR, nombre + ".fbx")
        fbx_aleta = os.path.join(DIR, nombre + "_Aleta.fbx")
        if not os.path.exists(fbx_aleta):
            w("%s: sin aleta, se deja igual" % c)
            continue
        sk = unreal.load_asset("%s/%s" % (destino, nombre))
        esqueleto = sk.get_editor_property("skeleton")
        fisica = sk.get_editor_property("physics_asset")
        mats = {normal(m.get_editor_property("material_slot_name")): m.get_editor_property("material_interface")
                for m in sk.get_editor_property("materials")}
        n_antes = len(mats)

        # ---- malla esqueletica sin la aleta
        ui = unreal.FbxImportUI()
        ui.import_mesh = True
        ui.import_as_skeletal = True
        ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
        ui.import_materials = False
        ui.import_textures = False
        ui.import_animations = False
        ui.create_physics_asset = False
        ui.physics_asset = fisica
        ui.skeleton = esqueleto
        d = ui.skeletal_mesh_import_data
        d.set_editor_property("import_morph_targets", False)
        d.set_editor_property("convert_scene", True)
        d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        tarea(fbx, destino, nombre, ui)
        sk = unreal.load_asset("%s/%s" % (destino, nombre))
        sk.modify(True)
        nuevos = sk.get_editor_property("materials")
        sin = 0
        for m in nuevos:
            mat = mats.get(normal(m.get_editor_property("material_slot_name")))
            if mat:
                m.set_editor_property("material_interface", mat)
            else:
                sin += 1
        sk.set_editor_property("materials", nuevos)
        sk.set_editor_property("physics_asset", fisica)
        EAL.save_asset(sk.get_path_name(), only_if_is_dirty=False)
        w("%s: malla reimportada, ranuras %d -> %d, sin material %d, esqueleto %s, fisica %s" % (
            c, n_antes, len(nuevos), sin, sk.get_editor_property("skeleton") == esqueleto,
            sk.get_editor_property("physics_asset") == fisica))

        # ---- aleta (malla estatica en coordenadas del coche)
        ua = unreal.FbxImportUI()
        ua.import_mesh = True
        ua.import_as_skeletal = False
        ua.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        ua.import_materials = False
        ua.import_textures = False
        sd = ua.static_mesh_import_data
        sd.set_editor_property("combine_meshes", True)
        sd.set_editor_property("auto_generate_collision", False)
        sd.set_editor_property("convert_scene", True)
        sd.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        tarea(fbx_aleta, destino, nombre + "_Aleta", ua)
        al = unreal.load_asset("%s/%s_Aleta" % (destino, nombre))
        sm = al.get_editor_property("static_materials")
        sin = 0
        for m in sm:
            mat = mats.get(normal(m.get_editor_property("material_slot_name")))
            if mat:
                m.set_editor_property("material_interface", mat)
            else:
                sin += 1
        al.set_editor_property("static_materials", sm)
        EAL.save_asset(al.get_path_name(), only_if_is_dirty=False)
        b = al.get_bounding_box()
        w("%s: aleta %d ranuras (sin material %d) caja %s .. %s" % (c, len(sm), sin, b.min, b.max))
    # materiales sobrantes que haya creado el importador
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
