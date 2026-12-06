# Crea /Game/JuegoCarreras/Materiales/M_LuzEmisiva: material sin iluminacion cuyo color emisivo es
# Color * Brillo. Lo usan las luces de freno / lluvia de los F1 (ACocheF1::CrearLuces).
import os

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
RUTA = "/Game/JuegoCarreras/Materiales/M_LuzEmisiva"
out = open(os.path.join(unreal.Paths.project_saved_dir(), "luces_f1.log"), "w", encoding="utf-8")
try:
    if EAL.does_asset_exist(RUTA):
        EAL.delete_asset(RUTA)
    at = unreal.AssetToolsHelpers.get_asset_tools()
    m = at.create_asset("M_LuzEmisiva", "/Game/JuegoCarreras/Materiales", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.02, 0.01, 1.0))
    brillo = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 200)
    brillo.set_editor_property("parameter_name", "Brillo")
    brillo.set_editor_property("default_value", 4.0)
    mult = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 100)
    MEL.connect_material_expressions(color, "", mult, "A")
    MEL.connect_material_expressions(brillo, "", mult, "B")
    MEL.connect_material_property(mult, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    EAL.save_asset(RUTA, only_if_is_dirty=False)
    out.write("LISTO\n")
except Exception:
    import traceback
    out.write("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
