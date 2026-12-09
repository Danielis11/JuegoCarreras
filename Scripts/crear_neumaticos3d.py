# Crea los 5 compuestos 3D a partir del pack importado (importar_neumaticos.py):
#  - importa las texturas limpias Importar/Neumaticos/T_Neumatico_*.png (solo franjas de color, sin marcas)
#  - crea M_Neumatico3D (parametro "Color") y una instancia por compuesto
#  - asigna la instancia a las cubiertas del pack y borra los materiales/texturas originales (llevan marcas)
import os
import unreal

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
PROY = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DIR = "/Game/JuegoCarreras/Neumaticos"
GLTF = DIR + "/Gltf"
out = open(os.path.join(unreal.Paths.project_saved_dir(), "crear_neumaticos3d.log"), "w", encoding="utf-8")


def w(s):
    unreal.log("[NEUM3D] " + s)
    out.write(s + "\n")
    out.flush()


NOMBRES = ["Blando", "Medio", "Duro", "Intermedio", "Lluvia"]
texturas = {}
for n in NOMBRES:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(PROY, "Importar", "Neumaticos", "T_Neumatico_%s.png" % n)
    t.destination_path = DIR
    t.automated = True
    t.save = True
    t.replace_existing = True
    AT.import_asset_tasks([t])
    texturas[n] = unreal.load_asset("%s/T_Neumatico_%s" % (DIR, n))
    w("textura %s %s" % (n, texturas[n]))

RUTA_M = DIR + "/M_Neumatico3D"
if EAL.does_asset_exist(RUTA_M):
    EAL.delete_asset(RUTA_M)
mat = AT.create_asset("M_Neumatico3D", DIR, unreal.Material, unreal.MaterialFactoryNew())
tex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
tex.set_editor_property("parameter_name", "Color")
tex.set_editor_property("texture", texturas["Blando"])
MEL.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
rug = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 200)
rug.set_editor_property("r", 0.78)
MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)
MEL.recompile_material(mat)
EAL.save_loaded_asset(mat)

instancias = {}
for n in NOMBRES:
    ruta = "%s/MI_Neumatico_%s" % (DIR, n)
    if EAL.does_asset_exist(ruta):
        EAL.delete_asset(ruta)
    mi = AT.create_asset("MI_Neumatico_%s" % n, DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    MEL.set_material_instance_texture_parameter_value(mi, "Color", texturas[n])
    EAL.save_loaded_asset(mi)
    instancias[n] = mi
    w("instancia %s" % ruta)

# cubiertas del pack -> instancias limpias
for obj, n in (("Object_12", "Duro"), ("Object_6", "Medio"), ("Object_18", "Blando")):
    m = unreal.load_asset("%s/%s" % (GLTF, obj))
    if m:
        m.set_material(0, instancias[n])
        EAL.save_loaded_asset(m)
        w("%s -> %s" % (obj, n))

# borrar materiales y texturas originales de las cubiertas (llevan logotipos)
for a in ("SOFT_TYRE", "MEDIUM_TYRE_001", "HARD_TYRE"):
    r = "%s/%s" % (GLTF, a)
    if EAL.does_asset_exist(r):
        w("borrar %s: %s" % (a, EAL.delete_asset(r)))
for ruta in sorted(EAL.list_assets(GLTF, recursive=True, include_folder=False)):
    a = EAL.find_asset_data(ruta)
    if str(a.asset_class_path.asset_name).startswith("Texture"):
        refs = unreal.EditorAssetLibrary.find_package_referencers_for_asset(ruta.split(".")[0], False)
        if not refs:
            w("borrar textura sin uso %s: %s" % (ruta, EAL.delete_asset(ruta)))
        else:
            w("textura usada %s <- %s" % (ruta, list(refs)))
w("FIN")
out.close()
