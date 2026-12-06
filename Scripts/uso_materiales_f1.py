# Marca "Used with Skeletal Mesh" en los materiales de los F1 (/Game/F1/*/GLTF).
# El importador glTF los crea para mallas estaticas; sin la marca, fuera del editor (juego, empaquetado)
# Unreal los sustituye por el material por defecto y los F1 salen grises.
import os

import unreal

EAL = unreal.EditorAssetLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "uso_materiales_f1.log"), "w", encoding="utf-8")
cambiados = 0
for ruta in EAL.list_assets("/Game/F1", recursive=True, include_folder=False):
    a = EAL.find_asset_data(ruta)
    if str(a.asset_class_path.asset_name) != "Material":
        continue
    m = unreal.load_asset(ruta)
    if not m.get_editor_property("used_with_skeletal_mesh"):
        m.set_editor_property("used_with_skeletal_mesh", True)
        unreal.MaterialEditingLibrary.recompile_material(m)
        EAL.save_asset(ruta, only_if_is_dirty=False)
        cambiados += 1
out.write("Materiales marcados: %d\nLISTO\n" % cambiados)
out.close()
unreal.SystemLibrary.quit_editor()
