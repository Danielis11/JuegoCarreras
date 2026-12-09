# Capas de goma sobre el asfalto de los circuitos importados (groove, juntas de parcheo): son texturas casi
# transparentes (alfa medio 0.06-0.3) que el importador trataba como follaje con recorte por mascara y salian
# como manchas negras opacas. Crea /Game/Catalunya/Instancias/M_Cat_Goma (traslucido: opacidad = alfa * Opacidad)
# y repadrea a el esas instancias. Variable de entorno CIRCUITOS (por defecto Spa,Monza). Se puede volver a ejecutar.
import os, re
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/Catalunya/Instancias"
RUTA = DIR + "/M_Cat_Goma"
PATRON = re.compile(r"groove|patch_joint", re.I)
out = open(os.path.join(unreal.Paths.project_saved_dir(), "capas_goma.log"), "w", encoding="utf-8")
try:
    m = unreal.load_asset(RUTA) if EAL.does_asset_exist(RUTA) else AT.create_asset("M_Cat_Goma", DIR, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(m)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", False)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    tex = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    tex.set_editor_property("parameter_name", "Textura")
    tinte = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -700, 250)
    tinte.set_editor_property("parameter_name", "Tinte")
    tinte.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    col = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 50)
    MEL.connect_material_expressions(tex, "RGB", col, "A")
    MEL.connect_material_expressions(tinte, "RGB", col, "B")
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    op = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 450)
    op.set_editor_property("parameter_name", "Opacidad")
    op.set_editor_property("default_value", 0.7)
    opa = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 400)
    MEL.connect_material_expressions(tex, "A", opa, "A")
    MEL.connect_material_expressions(op, "", opa, "B")
    MEL.connect_material_property(opa, "", unreal.MaterialProperty.MP_OPACITY)
    rug = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -350, 600)
    rug.set_editor_property("r", 0.85)
    MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_asset(RUTA, only_if_is_dirty=False)
    for C in [c for c in os.environ.get("CIRCUITOS", "Spa,Monza").split(",") if c]:
        n = 0
        for ruta in EAL.list_assets("/Game/Circuitos/%s/Instancias" % C, recursive=False, include_folder=False):
            mi = unreal.load_asset(ruta)
            if not isinstance(mi, unreal.MaterialInstanceConstant) or not PATRON.search(mi.get_name()):
                continue
            MEL.set_material_instance_parent(mi, m)
            MEL.update_material_instance(mi)
            EAL.save_loaded_asset(mi, only_if_is_dirty=False)
            out.write("  %s\n" % mi.get_name())
            n += 1
        out.write("%s: %d capas\n" % (C, n))
    out.write("LISTO\n")
except Exception:
    import traceback
    out.write("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
