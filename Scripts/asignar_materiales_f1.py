# Asigna a cada ranura de los F1 el material del .glb importado en /Game/F1/<coche>/GLTF (mismo nombre).
import os, re, unreal
EAL = unreal.EditorAssetLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "asignar_materiales_f1.log"), "w", encoding="utf-8")

def normal(n):
    return re.sub(r"[^a-z0-9]", "", str(n).lower())

for carpeta, nombre in [("Audi", "F1_Audi"), ("RB22", "F1_RB22"), ("Concept", "F1_Concept"), ("Ferrari", "F1_Ferrari"), ("W17", "F1_W17"), ("AMR23", "F1_AMR23"), ("Generico", "F1_Generico"), ("Cadillac", "F1_Cadillac"), ("Alpine", "F1_Alpine"), ("McLaren", "F1_McLaren")]:
    pbr = {}
    for ruta in EAL.list_assets("/Game/F1/%s/GLTF" % carpeta, recursive=True, include_folder=False):
        d = EAL.find_asset_data(ruta)
        if str(d.asset_class_path.asset_name) in ("Material", "MaterialInstanceConstant"):
            pbr[normal(d.asset_name)] = ruta.split(".")[0]
    sk = unreal.load_asset("/Game/F1/%s/%s" % (carpeta, nombre))
    mats = sk.get_editor_property("materials")
    nuevos = []
    ok = 0
    for m in mats:
        clave = normal(m.get_editor_property("material_slot_name"))
        ruta = pbr.get(clave) or next((v for k, v in pbr.items() if k.endswith(clave) or clave.endswith(k)), None)
        mat = unreal.load_asset(ruta) if ruta else None
        m.set_editor_property("material_interface", mat)
        nuevos.append(m)
        ok += 1 if mat else 0
        if not mat:
            out.write("  %s: sin material\n" % m.get_editor_property("material_slot_name"))
    sk.modify(True)
    sk.set_editor_property("materials", nuevos)
    guardado = EAL.save_asset(sk.get_path_name(), only_if_is_dirty=False)
    comprobado = sum(1 for m in sk.get_editor_property("materials") if m.get_editor_property("material_interface"))
    out.write("%s: %d/%d asignados, en memoria %d, guardado=%s\n" % (nombre, ok, len(mats), comprobado, guardado))
out.close()
unreal.SystemLibrary.quit_editor()
