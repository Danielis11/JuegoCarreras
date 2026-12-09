# Importa en el editor un circuito convertido con convertir_glb_circuito.py y crea su mapa.
# Circuito en la variable de entorno CIRCUITO (Spa, Shanghai, Sepang, Monza). Ver circuitos.py.
#   - Importa Importar/<C>_glb/<c>.glb a /Game/Circuitos/<C>.
#   - Colision exacta (la propia malla) en pista, suelo y muros; arboles sin colision.
#   - Sustituye los materiales del importador por instancias de las bases de Catalunya (compilan muchos
#     menos shaders) con su textura (materiales.json); el asfalto usa M_Cat_Asfalto (detalle 2K proyectado).
#   - Crea /Game/JuegoCarreras/Mapas/Circuito_<C> con cielo, sol, luna, niebla y ciclo de dia.
# Despues: carrera_circuito.py (trazado, checkpoints, parrilla, boxes).
import json
import os
import re

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
AR = unreal.AssetRegistryHelpers.get_asset_registry()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
V = unreal.Vector

C = os.environ.get("CIRCUITO", "Sepang")
DATOS = os.path.join(unreal.Paths.project_dir(), "Importar", C + "_glb")
GLB = os.path.join(DATOS, C.lower() + ".glb")
DESTINO = "/Game/Circuitos/" + C
DIR_MI = DESTINO + "/Instancias"
BASES = "/Game/Catalunya/Instancias/"
MAPA = "/Game/JuegoCarreras/Mapas/Circuito_" + C
CON_COLISION = ("pista", "suelo", "muros")
SIN_SOMBRA = ("pista", "suelo")
CORTE = {"arboles": 70000}
HORA = {"Sepang": 16.0, "Shanghai": 14.0, "Spa": 13.5, "Monza": 15.0}.get(C, 14.5)

out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_%s.log" % C.lower()), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def rot(yaw=0.0, pitch=0.0):
    return unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)


def limpio(s):
    return re.sub(r"[^A-Za-z0-9_]", "_", s).lower()


def crear_cielo(hora):
    sol = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 2000), rot(yaw=35, pitch=-40))
    sol.set_actor_label("Sol")
    ls = sol.get_component_by_class(unreal.DirectionalLightComponent)
    ls.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    ls.set_editor_property("atmosphere_sun_light", True)
    ls.set_editor_property("atmosphere_sun_light_index", 0)
    ls.set_editor_property("dynamic_shadow_distance_movable_light", 12000.0)
    luna = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 2100), rot(yaw=60, pitch=40))
    luna.set_actor_label("Luna")
    ll = luna.get_component_by_class(unreal.DirectionalLightComponent)
    ll.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    ll.set_editor_property("atmosphere_sun_light", True)
    ll.set_editor_property("atmosphere_sun_light_index", 1)
    ll.set_editor_property("intensity", 0.0)
    ll.set_editor_property("cast_shadows", False)
    cielo = eas.spawn_actor_from_class(unreal.SkyLight, V(0, 0, 2200), rot())
    cielo.set_actor_label("LuzCielo")
    cl = cielo.get_component_by_class(unreal.SkyLightComponent)
    cl.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    cl.set_editor_property("real_time_capture", True)
    cl.set_editor_property("intensity", 2.0)
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, V(0, 0, 0), rot()).set_actor_label("Atmosfera")
    niebla = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 300), rot())
    niebla.set_actor_label("Niebla")
    niebla.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property("fog_density", 0.004)
    ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, V(0, 0, 0), rot())
    ppv.set_actor_label("PostProceso")
    ppv.set_editor_property("unbound", True)
    aj = ppv.get_editor_property("settings")
    aj.set_editor_property("override_auto_exposure_bias", True)
    aj.set_editor_property("auto_exposure_bias", -0.5)
    aj.set_editor_property("override_auto_exposure_min_brightness", True)
    aj.set_editor_property("auto_exposure_min_brightness", -1.0)   # de noche lo sube CicloDia (ExposicionMinNoche)
    aj.set_editor_property("override_auto_exposure_max_brightness", True)
    aj.set_editor_property("auto_exposure_max_brightness", 4.0)
    aj.set_editor_property("override_bloom_intensity", True)
    aj.set_editor_property("bloom_intensity", 0.8)
    ppv.set_editor_property("settings", aj)
    ciclo = eas.spawn_actor_from_class(unreal.CicloDia, V(0, 0, 500), rot())
    ciclo.set_actor_label("CicloDia")
    ciclo.set_editor_property("sol", sol)
    ciclo.set_editor_property("luna", luna)
    ciclo.set_editor_property("ciclo_activo", True)
    ciclo.set_editor_property("intensidad_luna", 1.2)
    ciclo.set_hora(hora)


def instancias(mallas):
    info = {limpio(k): v for k, v in json.load(open(os.path.join(DATOS, "materiales.json"))).items()}
    texturas = {}
    for d in AR.get_assets_by_path(DESTINO, recursive=True):
        if str(d.asset_class_path.asset_name) == "Texture2D":
            texturas[str(d.asset_name).lower()] = str(d.package_name)
    bases = {k: unreal.load_asset(BASES + v) for k, v in
             {"opaco": "M_Cat_Opaco", "doble": "M_Cat_OpacoDoble", "mascara": "M_Cat_Mascara",
              "cristal": "M_Cat_Cristal", "asfalto": "M_Cat_Asfalto", "goma": "M_Cat_Goma"}.items()
             if EAL.does_asset_exist(BASES + v)}
    hechas, sin_tex = {}, 0
    ruta_brillo = os.path.join(DATOS, "brillo_asfalto.json")
    brillo = {k.lower(): v for k, v in json.load(open(ruta_brillo)).items()} if os.path.exists(ruta_brillo) else {}
    for d in mallas:
        malla = unreal.load_asset(str(d.package_name))
        cambios = 0
        for i, slot in enumerate(malla.get_editor_property("static_materials")):
            orig = slot.get_editor_property("material_interface")
            if not orig or orig.get_path_name().startswith(DIR_MI):
                continue
            clave = orig.get_name()
            if clave not in hechas:
                k = limpio(clave)
                if k.startswith("mi_"):
                    k = k[3:]
                datos = info.get(k)
                while not datos and k and (k[-1].isdigit() or k[-1] == "_"):
                    k = k[:-1]
                    datos = info.get(k)
                datos = datos or {"modo": "opaco", "categoria": "muros"}
                modo = datos.get("modo", "opaco")
                if modo == "cristal" and datos.get("textura"):
                    modo = "mascara"   # arboles y vallas con transparencia: recorte por el alfa de la textura (el cristal la ignora)
                base = bases["asfalto"] if datos.get("categoria") == "pista" else bases[modo]
                if re.search(r"groove|patch_joint", clave, re.I) and "goma" in bases:
                    base = bases["goma"]   # capa de goma casi transparente sobre el asfalto (capas_goma.py)
                nombre = "MI_" + re.sub(r"[^A-Za-z0-9_]", "_", clave)
                ruta = DIR_MI + "/" + nombre
                if EAL.does_asset_exist(ruta):
                    EAL.delete_asset(ruta)
                mi = AT.create_asset(nombre, DIR_MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
                MEL.set_material_instance_parent(mi, base)
                tex = datos.get("textura")
                if tex and tex.lower() in texturas:
                    MEL.set_material_instance_texture_parameter_value(mi, "Textura", unreal.load_asset(texturas[tex.lower()]))
                else:
                    sin_tex += 1
                col = datos.get("color")
                if col:
                    MEL.set_material_instance_vector_parameter_value(mi, "Tinte", unreal.LinearColor(col[0], col[1], col[2], 1.0))
                if datos.get("categoria") == "pista":
                    MEL.set_material_instance_scalar_parameter_value(mi, "Rugosidad", 0.75)
                    f = brillo.get((tex or "").lower())   # asfalto al brillo del de Catalunya (brillo_asfalto.py)
                    if f is not None:
                        MEL.set_material_instance_vector_parameter_value(mi, "Tinte", unreal.LinearColor(f, f, f, 1.0))
                MEL.update_material_instance(mi)
                EAL.save_loaded_asset(mi, only_if_is_dirty=False)
                hechas[clave] = mi
            malla.set_material(i, hechas[clave])
            cambios += 1
        if cambios:
            EAL.save_loaded_asset(malla, only_if_is_dirty=False)
    w("Instancias: %d (sin textura: %d)" % (len(hechas), sin_tex))


try:
    if not EAL.list_assets(DESTINO, recursive=True):
        t = unreal.AssetImportTask()
        t.filename = GLB
        t.destination_path = DESTINO
        t.automated = True
        t.save = False
        t.replace_existing = True
        AT.import_asset_tasks([t])
        w("Importados: %d objetos" % len(t.imported_object_paths))

    mallas = sorted([d for d in AR.get_assets_by_path(DESTINO, recursive=True)
                     if str(d.asset_class_path.asset_name) == "StaticMesh"], key=lambda d: str(d.asset_name))
    w("Mallas: %d" % len(mallas))
    for d in mallas:
        m = unreal.load_asset(str(d.package_name))
        cat = str(d.asset_name).split("_")[0]
        bs = m.get_editor_property("body_setup")
        if bs:
            bs.set_editor_property("collision_trace_flag",
                                   unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if cat in CON_COLISION
                                   else unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        EAL.save_loaded_asset(m, only_if_is_dirty=False)
    instancias(mallas)
    EAL.save_directory(DESTINO, only_if_is_dirty=True, recursive=True)

    if EAL.does_asset_exist(MAPA):
        EAL.delete_asset(MAPA)
    les.new_level(MAPA)
    crear_cielo(HORA)
    for d in mallas:
        m = unreal.load_asset(str(d.package_name))
        nombre = str(d.asset_name)
        cat = nombre.split("_")[0]
        a = eas.spawn_actor_from_object(m, V(0, 0, 0), rot())
        a.set_actor_label(nombre)
        a.set_folder_path("Circuito/" + cat)
        c = a.static_mesh_component
        c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        c.set_collision_profile_name("BlockAll" if cat in CON_COLISION else "NoCollision")
        if cat in SIN_SOMBRA:
            c.set_editor_property("cast_shadow", False)
        if cat in CORTE:
            c.set_editor_property("ld_max_draw_distance", float(CORTE[cat]))
    les.save_current_level()
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
