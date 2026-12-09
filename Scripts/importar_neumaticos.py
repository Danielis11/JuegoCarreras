# Importa el pack de neumaticos (Importar/Neumaticos/f1_tyres_pack_2022.glb, de "zordew" en Sketchfab,
# CC-BY 4.0) en /Game/JuegoCarreras/Neumaticos/Gltf y deja un registro de lo importado.
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PROY = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
GLB = os.path.join(PROY, "Importar", "Neumaticos", "f1_tyres_pack_2022.glb")
DESTINO = "/Game/JuegoCarreras/Neumaticos/Gltf"
out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_neumaticos.log"), "w", encoding="utf-8")


def w(s):
    unreal.log("[NEUM] " + s)
    out.write(s + "\n")
    out.flush()


if EAL.does_directory_exist(DESTINO):
    EAL.delete_directory(DESTINO)
t = unreal.AssetImportTask()
t.filename = GLB
t.destination_path = DESTINO
t.automated = True
t.save = True
t.replace_existing = True
AT.import_asset_tasks([t])
for ruta in sorted(EAL.list_assets(DESTINO, recursive=True, include_folder=False)):
    a = EAL.find_asset_data(ruta)
    clase = str(a.asset_class_path.asset_name)
    extra = ""
    if clase == "StaticMesh":
        m = unreal.load_asset(ruta)
        caja = m.get_bounding_box()
        mats = [str(s.material_interface.get_name()) if s.material_interface else "-" for s in m.static_materials]
        extra = " min=%s max=%s mats=%s" % (caja.min, caja.max, mats)
    w("%s  %s%s" % (clase, ruta, extra))
w("FIN")
out.close()
