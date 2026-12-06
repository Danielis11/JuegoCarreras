# Caja de colision de los F1: solo el monocasco, alta y compacta (sin alerones ni fondo plano),
# para que no roce el asfalto ni los pianos (si roza, la fisica se atasca contra mallas complejas).
import os, json, unreal
EAL = unreal.EditorAssetLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "fisica_f1.log"), "w", encoding="utf-8")
for carpeta, nombre in [("Audi", "F1_Audi"), ("RB22", "F1_RB22"), ("Concept", "F1_Concept"), ("Ferrari", "F1_Ferrari"), ("W17", "F1_W17"), ("AMR23", "F1_AMR23"), ("Generico", "F1_Generico")]:
    sk = unreal.load_asset("/Game/F1/%s/%s" % (carpeta, nombre))
    pa = sk.get_editor_property("physics_asset")
    info = json.load(open(os.path.join(unreal.Paths.project_dir(), "Importar", "F1", "fbx", nombre + ".json")))
    lo, hi = info["caja_cm"]
    largo = (hi[0] - lo[0]) * 0.62
    centro = unreal.Vector((hi[0] + lo[0]) / 2 - 10, 0, 58)
    medidas = unreal.Vector(largo, 120, 56)   # de 30 a 86 cm sobre el suelo
    out.write("%s: %s\n" % (nombre, unreal.HerramientasF1.preparar_fisica_vehiculo(pa, "Root", centro, medidas)))
    EAL.save_asset(pa.get_path_name(), only_if_is_dirty=False)
out.close()
unreal.SystemLibrary.quit_editor()
