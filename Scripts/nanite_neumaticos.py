# Activa Nanite en las piezas del pack de neumaticos que llevan los F1 (la llanta tiene ~30.000 triangulos
# y con 18 coches son 72 ruedas en pista).
import os
import unreal

EAL = unreal.EditorAssetLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "nanite_neumaticos.log"), "w", encoding="utf-8")
for n in ("Object_4", "Object_5", "Object_6", "Object_7", "Object_8"):
    m = unreal.load_asset("/Game/JuegoCarreras/Neumaticos/Gltf/" + n)
    if not m:
        out.write("%s: no existe\n" % n)
        continue
    ns = m.get_editor_property("nanite_settings")
    ns.set_editor_property("enabled", True)
    m.set_editor_property("nanite_settings", ns)
    EAL.save_loaded_asset(m, only_if_is_dirty=False)
    out.write("%s: nanite\n" % n)
out.write("LISTO\n")
out.close()
