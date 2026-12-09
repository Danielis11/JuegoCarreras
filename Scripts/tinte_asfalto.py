# Aplica a las instancias de asfalto (padre M_Cat_Asfalto) de los circuitos importados el tinte calculado por
# brillo_asfalto.py, para que el asfalto tenga el mismo brillo que el de Catalunya.
# Variable de entorno CIRCUITOS=Spa,Monza (por defecto, todos). Se puede volver a ejecutar.
import json, os
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "tinte_asfalto.log"), "w", encoding="utf-8")
for C in [c for c in os.environ.get("CIRCUITOS", "Monza,Spa,Sepang,Shanghai").split(",") if c]:
    ruta_json = os.path.join(unreal.Paths.project_dir(), "Importar", C + "_glb", "brillo_asfalto.json")
    if not os.path.exists(ruta_json):
        out.write("%s: falta brillo_asfalto.json\n" % C)
        continue
    factores = {k.lower(): v for k, v in json.load(open(ruta_json)).items()}
    n = 0
    for ruta in EAL.list_assets("/Game/Circuitos/%s/Instancias" % C, recursive=False, include_folder=False):
        mi = unreal.load_asset(ruta)
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            continue
        padre = mi.get_editor_property("parent")
        if not padre or padre.get_name() != "M_Cat_Asfalto":
            continue
        tex = MEL.get_material_instance_texture_parameter_value(mi, "Textura")
        f = factores.get(tex.get_name().lower()) if tex else None
        if f is None:
            continue
        MEL.set_material_instance_vector_parameter_value(mi, "Tinte", unreal.LinearColor(f, f, f, 1.0))
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi, only_if_is_dirty=False)
        out.write("  %s %s tinte %.3f\n" % (mi.get_name(), tex.get_name(), f))
        n += 1
    out.write("%s: %d instancias\n" % (C, n))
out.write("LISTO\n")
out.close()
unreal.SystemLibrary.quit_editor()
