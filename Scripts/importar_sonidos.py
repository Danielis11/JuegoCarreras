# Importa los sonidos de F1 (Importar/Sonidos/F1/loops/*.wav, hechos con grabaciones reales de Wikimedia Commons,
# CC BY-SA 3.0, autor Edvvc: ver README) en /Game/JuegoCarreras/Audio. Los F1_Motor_* quedan en bucle.
import glob, os, unreal
PROY = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_sonidos.log"), "w", encoding="utf-8")
tareas = []
# + los efectos sintetizados por Scripts/generar_sonidos.py (Importar/Sonidos/Efectos)
ficheros = sorted(glob.glob(os.path.join(PROY, "Importar", "Sonidos", "F1", "loops", "*.wav")))
ficheros += sorted(glob.glob(os.path.join(PROY, "Importar", "Sonidos", "Efectos", "*.wav")))
for f in ficheros:
    t = unreal.AssetImportTask()
    t.filename = f
    t.destination_path = "/Game/JuegoCarreras/Audio"
    t.replace_existing = True
    t.automated = True
    t.save = True
    tareas.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tareas)
for t in tareas:
    for ruta in t.imported_object_paths:
        s = unreal.load_asset(ruta)
        bucle = any(ruta.split("/")[-1].startswith(k) for k in ("F1_Motor", "F1_Derrape", "F1_Piano", "F1_Lluvia", "F1_Freno"))
        s.set_editor_property("looping", bucle)
        unreal.EditorAssetLibrary.save_asset(ruta, only_if_is_dirty=False)
        out.write("%s looping=%s dur=%.2f\n" % (ruta, bucle, s.get_editor_property("duration")))
out.write("LISTO\n")
out.close()
unreal.SystemLibrary.quit_editor()
