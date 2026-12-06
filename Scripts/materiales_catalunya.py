# Sustituye los ~180 materiales que crea el importador glTF en /Game/Catalunya por instancias de
# 3 materiales base (opaco, mascara a doble cara, cristal). Cada material suelto compila sus propios
# shaders (miles en total: tirones al jugar); con instancias se compilan solo los de las 3 bases.
# Tambien baja algo el brillo especular (el asfalto parecia mojado). Se puede volver a ejecutar.
# Despues ejecuta texturas_catalunya.py: sin render (-nullrhi) get_used_textures no devuelve nada.
import os

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
AT = unreal.AssetToolsHelpers.get_asset_tools()
DIR = "/Game/Catalunya"
DIR_MI = "/Game/Catalunya/Instancias"
out = open(os.path.join(unreal.Paths.project_saved_dir(), "materiales_catalunya.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def crear_base(nombre, modo, doble, translucido=False):
    ruta = "%s/%s" % (DIR_MI, nombre)
    if EAL.does_asset_exist(ruta):
        EAL.delete_asset(ruta)
    m = AT.create_asset(nombre, DIR_MI, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", modo)
    m.set_editor_property("two_sided", doble)
    if translucido:
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    tex = MEL.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    tex.set_editor_property("parameter_name", "Textura")
    tinte = MEL.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, 250)
    tinte.set_editor_property("parameter_name", "Tinte")
    tinte.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mult = MEL.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 50)
    MEL.connect_material_expressions(tex, "RGB", mult, "A")
    MEL.connect_material_expressions(tinte, "RGB", mult, "B")
    MEL.connect_material_property(mult, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rug = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -300, 300)
    rug.set_editor_property("parameter_name", "Rugosidad")
    rug.set_editor_property("default_value", 0.85)
    MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)
    esp = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -300, 400)
    esp.set_editor_property("parameter_name", "Especular")
    esp.set_editor_property("default_value", 0.3)
    MEL.connect_material_property(esp, "", unreal.MaterialProperty.MP_SPECULAR)
    if modo == unreal.BlendMode.BLEND_MASKED:
        MEL.connect_material_property(tex, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    if translucido:
        op = MEL.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -300, 500)
        op.set_editor_property("parameter_name", "Opacidad")
        op.set_editor_property("default_value", 0.45)
        MEL.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(ruta, only_if_is_dirty=False)
    return m


try:
    bases = {
        "opaco": crear_base("M_Cat_Opaco", unreal.BlendMode.BLEND_OPAQUE, False),
        "opaco2": crear_base("M_Cat_OpacoDoble", unreal.BlendMode.BLEND_OPAQUE, True),
        "mascara": crear_base("M_Cat_Mascara", unreal.BlendMode.BLEND_MASKED, True),
        "cristal": crear_base("M_Cat_Cristal", unreal.BlendMode.BLEND_TRANSLUCENT, True, True),
    }
    instancias = {}
    mallas = [d for d in AR.get_assets_by_path(DIR, recursive=False) if str(d.asset_class_path.asset_name) == "StaticMesh"]
    for d in mallas:
        malla = unreal.load_asset(str(d.package_name))
        cambios = 0
        for i, slot in enumerate(malla.get_editor_property("static_materials")):
            orig = slot.get_editor_property("material_interface")
            if not orig or orig.get_path_name().startswith(DIR_MI):
                continue
            clave = orig.get_name()
            if clave not in instancias:
                mat = orig if isinstance(orig, unreal.Material) else orig.get_base_material()
                modo = mat.get_editor_property("blend_mode")
                doble = mat.get_editor_property("two_sided")
                if modo == unreal.BlendMode.BLEND_TRANSLUCENT:
                    base = bases["cristal"]
                elif modo == unreal.BlendMode.BLEND_MASKED:
                    base = bases["mascara"]
                else:
                    base = bases["opaco2" if doble else "opaco"]
                texs = MEL.get_used_textures(orig)
                ruta_mi = "%s/MI_%s" % (DIR_MI, clave)
                if EAL.does_asset_exist(ruta_mi):
                    EAL.delete_asset(ruta_mi)
                mi = AT.create_asset("MI_" + clave, DIR_MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
                MEL.set_material_instance_parent(mi, base)
                if texs:
                    MEL.set_material_instance_texture_parameter_value(mi, "Textura", texs[0])
                n = clave.lower()
                if "road" in n or "asphalt" in n:
                    MEL.set_material_instance_scalar_parameter_value(mi, "Rugosidad", 0.75)
                    MEL.set_material_instance_scalar_parameter_value(mi, "Especular", 0.35)
                elif "metal" in n or "chrome" in n:
                    MEL.set_material_instance_scalar_parameter_value(mi, "Rugosidad", 0.5)
                EAL.save_asset(ruta_mi, only_if_is_dirty=False)
                instancias[clave] = mi
            malla.set_material(i, instancias[clave])
            cambios += 1
        if cambios:
            EAL.save_loaded_asset(malla, only_if_is_dirty=False)
    w("Instancias creadas: %d en %d mallas" % (len(instancias), len(mallas)))
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
