# Mejora el asfalto de Circuito_Catalunya: crea /Game/Catalunya/Instancias/M_Cat_Asfalto, que conserva la textura
# original (marcas de neumaticos, juntas) y le suma detalle de asfalto 2K proyectado desde arriba (grano de color,
# relieve con normal map y rugosidad), mas una variacion grande para que no se note la repeticion.
# Repadrea a ese material las instancias de asfalto (road / asphalt). Ejecutar despues de materiales_catalunya.py.
# Se puede volver a ejecutar.
import os

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
DIR_MI = "/Game/Catalunya/Instancias"
RUTA = DIR_MI + "/M_Cat_Asfalto"
TEX = "/Game/DriftTrack/Meshes/aerial_asphalt_01_%s_2k"   # Poly Haven, CC0
MEDIA_COLOR = 0.139      # valor lineal medio de aerial_asphalt_01_diff (para que el detalle no oscurezca)
MEDIA_RUG = 0.564
out = open(os.path.join(unreal.Paths.project_saved_dir(), "asfalto_catalunya.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def nodo(m, clase, x, y, **props):
    e = MEL.create_material_expression(m, clase, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def unir(a, sa, b, sb):
    MEL.connect_material_expressions(a, sa, b, sb)


try:
    diff = unreal.load_asset(TEX % "diff")
    nor = unreal.load_asset(TEX % "nor_gl")
    rug = unreal.load_asset(TEX % "rough")
    if nor.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_NORMALMAP:
        nor.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        nor.set_editor_property("srgb", False)
        EAL.save_loaded_asset(nor, only_if_is_dirty=False)
    if rug.get_editor_property("srgb"):
        rug.set_editor_property("srgb", False)
        EAL.save_loaded_asset(rug, only_if_is_dirty=False)

    # ---- material base nuevo (si existe, se reconstruye el grafo en el mismo asset para no romper las instancias)
    m = unreal.load_asset(RUTA) if EAL.does_asset_exist(RUTA) else \
        AT.create_asset("M_Cat_Asfalto", DIR_MI, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(m)
    m.set_editor_property("two_sided", True)

    tex = nodo(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, -300, parameter_name="Textura")
    tinte = nodo(m, unreal.MaterialExpressionVectorParameter, -900, -50, parameter_name="Tinte",
                 default_value=unreal.LinearColor(1, 1, 1, 1))
    # coordenadas de mundo vistas desde arriba
    wp = nodo(m, unreal.MaterialExpressionWorldPosition, -1700, 300)
    xy = nodo(m, unreal.MaterialExpressionComponentMask, -1500, 300, r=True, g=True, b=False, a=False)
    unir(wp, "", xy, "")
    escala = nodo(m, unreal.MaterialExpressionScalarParameter, -1500, 450, parameter_name="EscalaDetalle",
                  default_value=1.0 / 350.0)
    uv = nodo(m, unreal.MaterialExpressionMultiply, -1300, 300)
    unir(xy, "", uv, "A")
    unir(escala, "", uv, "B")
    uv_macro = nodo(m, unreal.MaterialExpressionMultiply, -1300, 500, const_b=0.045)
    unir(uv, "", uv_macro, "A")

    det = nodo(m, unreal.MaterialExpressionTextureSampleParameter2D, -1100, 200, parameter_name="DetalleColor", texture=diff)
    unir(uv, "", det, "UVs")
    macro = nodo(m, unreal.MaterialExpressionTextureSampleParameter2D, -1100, 500, parameter_name="DetalleColor", texture=diff)
    unir(uv_macro, "", macro, "UVs")
    dnor = nodo(m, unreal.MaterialExpressionTextureSampleParameter2D, -1100, 800, parameter_name="DetalleNormal", texture=nor,
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    unir(uv, "", dnor, "UVs")
    drug = nodo(m, unreal.MaterialExpressionTextureSampleParameter2D, -1100, 1100, parameter_name="DetalleRugosidad", texture=rug,
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    unir(uv, "", drug, "UVs")

    # color: original * tinte * grano * variacion grande (ambos normalizados a media 1)
    grano_n = nodo(m, unreal.MaterialExpressionMultiply, -850, 200, const_b=1.0 / MEDIA_COLOR)
    unir(det, "RGB", grano_n, "A")
    f_grano = nodo(m, unreal.MaterialExpressionScalarParameter, -850, 350, parameter_name="FuerzaGrano", default_value=0.45)
    grano = nodo(m, unreal.MaterialExpressionLinearInterpolate, -650, 200, const_a=1.0)
    unir(grano_n, "", grano, "B")
    unir(f_grano, "", grano, "Alpha")
    macro_n = nodo(m, unreal.MaterialExpressionMultiply, -850, 500, const_b=1.0 / MEDIA_COLOR)
    unir(macro, "RGB", macro_n, "A")
    f_macro = nodo(m, unreal.MaterialExpressionScalarParameter, -850, 650, parameter_name="FuerzaVariacion", default_value=0.3)
    var = nodo(m, unreal.MaterialExpressionLinearInterpolate, -650, 500, const_a=1.0)
    unir(macro_n, "", var, "B")
    unir(f_macro, "", var, "Alpha")
    c1 = nodo(m, unreal.MaterialExpressionMultiply, -650, -200)
    unir(tex, "RGB", c1, "A")
    unir(tinte, "RGB", c1, "B")
    c2 = nodo(m, unreal.MaterialExpressionMultiply, -450, 0)
    unir(c1, "", c2, "A")
    unir(grano, "", c2, "B")
    c3 = nodo(m, unreal.MaterialExpressionMultiply, -250, 100)
    unir(c2, "", c3, "A")
    unir(var, "", c3, "B")
    MEL.connect_material_property(c3, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # relieve
    plano = nodo(m, unreal.MaterialExpressionConstant3Vector, -850, 950, constant=unreal.LinearColor(0, 0, 1, 1))
    f_nor = nodo(m, unreal.MaterialExpressionScalarParameter, -850, 1050, parameter_name="FuerzaRelieve", default_value=0.7)
    normal = nodo(m, unreal.MaterialExpressionLinearInterpolate, -450, 900)
    unir(plano, "", normal, "A")
    unir(dnor, "RGB", normal, "B")
    unir(f_nor, "", normal, "Alpha")
    MEL.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    # rugosidad: parametro * detalle normalizado
    p_rug = nodo(m, unreal.MaterialExpressionScalarParameter, -850, 1250, parameter_name="Rugosidad", default_value=0.75)
    r1 = nodo(m, unreal.MaterialExpressionMultiply, -650, 1200, const_b=1.0 / MEDIA_RUG)
    unir(drug, "R", r1, "A")
    r2 = nodo(m, unreal.MaterialExpressionMultiply, -450, 1200)
    unir(r1, "", r2, "A")
    unir(p_rug, "", r2, "B")
    MEL.connect_material_property(r2, "", unreal.MaterialProperty.MP_ROUGHNESS)
    esp = nodo(m, unreal.MaterialExpressionScalarParameter, -450, 1400, parameter_name="Especular", default_value=0.35)
    MEL.connect_material_property(esp, "", unreal.MaterialProperty.MP_SPECULAR)

    MEL.recompile_material(m)
    EAL.save_asset(RUTA, only_if_is_dirty=False)

    # ---- repadrear las instancias de asfalto opacas
    bases_opacas = ("M_Cat_Opaco", "M_Cat_OpacoDoble", "M_Cat_Asfalto")
    n = 0
    for ruta in EAL.list_assets(DIR_MI, recursive=False, include_folder=False):
        mi = unreal.load_asset(ruta)
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            continue
        nombre = mi.get_name().lower()
        padre = mi.get_editor_property("parent")
        if not padre or padre.get_name() not in bases_opacas:
            continue
        if not ("road" in nombre or "asphalt" in nombre):
            continue
        MEL.set_material_instance_parent(mi, m)
        if "painted" in nombre:   # escapatorias pintadas: menos grano
            MEL.set_material_instance_scalar_parameter_value(mi, "FuerzaGrano", 0.25)
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi, only_if_is_dirty=False)
        w("  " + mi.get_name())
        n += 1
    w("Instancias de asfalto: %d" % n)
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
