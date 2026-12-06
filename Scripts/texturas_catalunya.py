# Asigna a cada instancia MI_<material> de /Game/Catalunya/Instancias su textura original (parametro "Textura").
# El mapa material -> textura sale del GLB (Importar/Catalunya_glb/texturas.json, lo escribe convertir_catalunya.py).
# Hace falta porque MaterialEditingLibrary.get_used_textures devuelve vacio al ejecutar sin render (-nullrhi)
# y las instancias se quedaban con la textura por defecto del motor (gris con piedras). Se puede volver a ejecutar.
import json
import os
import re

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
DIR = "/Game/Catalunya"
DIR_MI = "/Game/Catalunya/Instancias"
MAPA = os.path.join(unreal.Paths.project_dir(), "Importar", "Catalunya_glb", "texturas.json")
out = open(os.path.join(unreal.Paths.project_saved_dir(), "texturas_catalunya.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def limpio(s):
    return re.sub(r"[^A-Za-z0-9_]", "_", s).lower()


try:
    mapa = {limpio(k): v for k, v in json.load(open(MAPA)).items()}
    ok, faltan = 0, []
    for ruta in EAL.list_assets(DIR_MI, recursive=False, include_folder=False):
        mi = unreal.load_asset(ruta)
        if not isinstance(mi, unreal.MaterialInstanceConstant) or not mi.get_name().startswith("MI_"):
            continue
        clave = limpio(mi.get_name()[3:])
        info = mapa.get(clave)
        while not info and clave and clave[-1].isdigit():   # UE anade un numero si el nombre se repite
            clave = clave[:-1]
            info = mapa.get(clave)
        if not info or not info.get("textura"):
            faltan.append(mi.get_name())
            continue
        ruta_tex = "%s/%s" % (DIR, info["textura"])
        if not EAL.does_asset_exist(ruta_tex):
            faltan.append("%s (no existe %s)" % (mi.get_name(), ruta_tex))
            continue
        MEL.set_material_instance_texture_parameter_value(mi, "Textura", unreal.load_asset(ruta_tex))
        if info.get("color"):
            c = info["color"]
            MEL.set_material_instance_vector_parameter_value(mi, "Tinte", unreal.LinearColor(c[0], c[1], c[2], 1.0))
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi, only_if_is_dirty=False)
        ok += 1
    w("Texturas asignadas: %d" % ok)
    for f in faltan:
        w("  sin textura: " + f)
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
