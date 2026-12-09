# Crea /Game/JuegoCarreras/Materiales/M_SprayAgua: cortina de agua translucida para la lluvia.
# Ruido de Perlin desplazandose (dos capas a distinta velocidad), desvanecido en los bordes de la malla
# (U = a lo largo de la estela, V = a lo alto) y suavizado contra el suelo (DepthFade).
# Parametros: Color, Opacidad, Velocidad. Uso:
#   UnrealEditor-Cmd.exe JuegoCarreras.uproject -ExecutePythonScript=Scripts/material_spray.py -nullrhi -unattended
import unreal

RUTA = "/Game/JuegoCarreras/Materiales"
NOMBRE = "M_SprayAgua"
MEL = unreal.MaterialEditingLibrary
out = open(unreal.Paths.project_saved_dir() + "material_spray.log", "w")

if unreal.EditorAssetLibrary.does_asset_exist(RUTA + "/" + NOMBRE):
    unreal.EditorAssetLibrary.delete_asset(RUTA + "/" + NOMBRE)
m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NOMBRE, RUTA, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property("two_sided", True)
m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)

ruido = unreal.load_asset("/Game/StarterContent/Textures/T_Perlin_Noise_M")


def nodo(clase, x, y):
    return MEL.create_material_expression(m, clase, x, y)


def con(a, salida, b, entrada):
    MEL.connect_material_expressions(a, salida, b, entrada)


tc = nodo(unreal.MaterialExpressionTextureCoordinate, -1600, 0)
vel = nodo(unreal.MaterialExpressionScalarParameter, -1600, 200)
vel.set_editor_property("parameter_name", "Velocidad")
vel.set_editor_property("default_value", 1.0)
tiempo = nodo(unreal.MaterialExpressionTime, -1600, 300)
t = nodo(unreal.MaterialExpressionMultiply, -1400, 250)
con(tiempo, "", t, "A")
con(vel, "", t, "B")

capas = []
for i, (escala, vx, vy) in enumerate([((1.6, 1.0), -1.3, 0.15), ((2.7, 1.6), -0.8, -0.35)]):
    esc = nodo(unreal.MaterialExpressionMultiply, -1200, -200 + i * 400)
    k = nodo(unreal.MaterialExpressionConstant2Vector, -1400, -100 + i * 400)
    k.set_editor_property("r", escala[0])
    k.set_editor_property("g", escala[1])
    con(tc, "", esc, "A")
    con(k, "", esc, "B")
    p = nodo(unreal.MaterialExpressionPanner, -1000, -200 + i * 400)
    p.set_editor_property("speed_x", vx)
    p.set_editor_property("speed_y", vy)
    con(esc, "", p, "Coordinate")
    con(t, "", p, "Time")
    tex = nodo(unreal.MaterialExpressionTextureSample, -800, -200 + i * 400)
    tex.set_editor_property("texture", ruido)
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    con(p, "", tex, "UVs")
    capas.append(tex)

ruido_mul = nodo(unreal.MaterialExpressionMultiply, -550, 0)
con(capas[0], "R", ruido_mul, "A")
con(capas[1], "R", ruido_mul, "B")
realce = nodo(unreal.MaterialExpressionMultiply, -400, 0)
realce.set_editor_property("const_b", 3.0)
con(ruido_mul, "", realce, "A")

# mascara: U (a lo largo) aparece rapido y se apaga hacia el final; V (a lo alto) seno
u = nodo(unreal.MaterialExpressionComponentMask, -1200, 600)
u.set_editor_property("r", True)
con(tc, "", u, "")
v = nodo(unreal.MaterialExpressionComponentMask, -1200, 750)
v.set_editor_property("g", True)
con(tc, "", v, "")
inicio = nodo(unreal.MaterialExpressionMultiply, -1000, 550)
inicio.set_editor_property("const_b", 6.0)
con(u, "", inicio, "A")
inicio_s = nodo(unreal.MaterialExpressionSaturate, -850, 550)
con(inicio, "", inicio_s, "")
uno_menos = nodo(unreal.MaterialExpressionOneMinus, -1000, 650)
con(u, "", uno_menos, "")
final = nodo(unreal.MaterialExpressionPower, -850, 650)
final.set_editor_property("const_exponent", 1.6)
con(uno_menos, "", final, "Base")
seno = nodo(unreal.MaterialExpressionSine, -1000, 750)
seno.set_editor_property("period", 2.0)
con(v, "", seno, "")
m1 = nodo(unreal.MaterialExpressionMultiply, -650, 600)
con(inicio_s, "", m1, "A")
con(final, "", m1, "B")
m2 = nodo(unreal.MaterialExpressionMultiply, -500, 650)
con(m1, "", m2, "A")
con(seno, "", m2, "B")

opac_p = nodo(unreal.MaterialExpressionScalarParameter, -500, 300)
opac_p.set_editor_property("parameter_name", "Opacidad")
opac_p.set_editor_property("default_value", 0.5)
m3 = nodo(unreal.MaterialExpressionMultiply, -300, 200)
con(realce, "", m3, "A")
con(m2, "", m3, "B")
m4 = nodo(unreal.MaterialExpressionMultiply, -150, 250)
con(m3, "", m4, "A")
con(opac_p, "", m4, "B")
sat = nodo(unreal.MaterialExpressionSaturate, 0, 250)
con(m4, "", sat, "")
fade = nodo(unreal.MaterialExpressionDepthFade, 150, 250)
fade.set_editor_property("fade_distance_default", 60.0)
con(sat, "", fade, "Opacity")
MEL.connect_material_property(fade, "", unreal.MaterialProperty.MP_OPACITY)

color = nodo(unreal.MaterialExpressionVectorParameter, -300, -300)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(0.78, 0.82, 0.88, 1.0))
MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
rug = nodo(unreal.MaterialExpressionConstant, -100, -150)
rug.set_editor_property("r", 1.0)
MEL.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)

MEL.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(RUTA + "/" + NOMBRE, only_if_is_dirty=False)
out.write("LISTO %s\n" % m.get_path_name())
out.close()
unreal.SystemLibrary.quit_editor()
