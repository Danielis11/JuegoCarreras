# Arboles y vallas de los circuitos importados: las instancias con textura que colgaban de M_Cat_Cristal
# (translucido, ignora el alfa de la textura y los arboles salian como bloques grises) pasan a M_Cat_Mascara.
# Variable de entorno CIRCUITOS=Sepang,Shanghai (por defecto, los cuatro).
import os
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
mascara = unreal.load_asset("/Game/Catalunya/Instancias/M_Cat_Mascara")
out = open(os.path.join(unreal.Paths.project_saved_dir(), "arboles_mascara.log"), "w", encoding="utf-8")
for c in [x for x in os.environ.get("CIRCUITOS", "Monza,Spa,Sepang,Shanghai").split(",") if x]:
    carpeta = "/Game/Circuitos/%s/Instancias" % c
    if not EAL.does_directory_exist(carpeta):
        out.write("%s: sin instancias\n" % c)
        continue
    n = 0
    for ruta in EAL.list_assets(carpeta, recursive=False, include_folder=False):
        mi = unreal.load_asset(ruta)
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            continue
        padre = mi.get_editor_property("parent")
        if not padre or padre.get_name() != "M_Cat_Cristal":
            continue
        if not MEL.get_material_instance_texture_parameter_value(mi, "Textura"):
            continue
        MEL.set_material_instance_parent(mi, mascara)
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi, only_if_is_dirty=False)
        n += 1
    out.write("%s: %d instancias a mascara\n" % (c, n))
out.write("LISTO\n")
out.close()
