# Importa Importar/Catalunya_glb/catalunya.glb (generado por convertir_catalunya.py) a /Game/Catalunya
# y crea el mapa Circuito_Catalunya con el circuito, cielo y luces.
# Colision exacta (la propia malla) en pista, terreno, muros y edificios; el resto sin colision.
# Los trazos de carrera (checkpoints, salida, boxes) los pone carrera_catalunya.py.
import os

import unreal

EAL = unreal.EditorAssetLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
V = unreal.Vector
DESTINO = "/Game/Catalunya"
MAPA = "/Game/JuegoCarreras/Mapas/Circuito_Catalunya"
GLB = os.path.join(unreal.Paths.project_dir(), "Importar", "Catalunya_glb", "catalunya.glb")
CON_COLISION = ("pista", "terreno", "muros", "edificios")
SIN_SOMBRA = ("lineas", "publico", "pista", "terreno")
# distancia (cm) a la que deja de dibujarse cada categoria; 0 = siempre
CORTE = {"publico": 45000, "props": 60000, "arboles": 70000, "lineas": 50000}

out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_catalunya.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def rot(yaw=0.0, pitch=0.0):
    return unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)


def crear_cielo(hora=14.5):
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
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, V(0, 0, 0), rot()).set_actor_label("Atmosfera")
    niebla = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 300), rot())
    niebla.set_actor_label("Niebla")
    niebla.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property("fog_density", 0.004)
    ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, V(0, 0, 0), rot())
    ppv.set_actor_label("PostProceso")
    ppv.set_editor_property("unbound", True)
    aj = ppv.get_editor_property("settings")
    aj.set_editor_property("override_auto_exposure_min_brightness", True)
    aj.set_editor_property("auto_exposure_min_brightness", -1.5)
    aj.set_editor_property("override_bloom_intensity", True)
    aj.set_editor_property("bloom_intensity", 0.8)
    ppv.set_editor_property("settings", aj)
    ciclo = eas.spawn_actor_from_class(unreal.CicloDia, V(0, 0, 500), rot())
    ciclo.set_actor_label("CicloDia")
    ciclo.set_editor_property("sol", sol)
    ciclo.set_editor_property("luna", luna)
    ciclo.set_editor_property("ciclo_activo", False)
    ciclo.set_hora(hora)


try:
    if not EAL.list_assets(DESTINO, recursive=True):
        t = unreal.AssetImportTask()
        t.filename = GLB
        t.destination_path = DESTINO
        t.automated = True
        t.save = False
        t.replace_existing = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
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
    EAL.save_directory(DESTINO, only_if_is_dirty=True, recursive=True)

    if EAL.does_asset_exist(MAPA):
        EAL.delete_asset(MAPA)
    les.new_level(MAPA)
    crear_cielo()
    lo, hi = None, None
    for d in mallas:
        m = unreal.load_asset(str(d.package_name))
        nombre = str(d.asset_name)
        cat = nombre.split("_")[0]
        a = eas.spawn_actor_from_object(m, V(0, 0, 0), rot())
        a.set_actor_label(nombre)
        a.set_folder_path("Circuito/" + cat)
        c = a.static_mesh_component
        c.set_editor_property("mobility", unreal.ComponentMobility.STATIC)
        if cat in CON_COLISION:
            c.set_collision_profile_name("BlockAll")
        else:
            c.set_collision_profile_name("NoCollision")
        if cat in SIN_SOMBRA:
            c.set_editor_property("cast_shadow", False)
        if cat in CORTE:
            c.set_editor_property("ld_max_draw_distance", float(CORTE[cat]))
        b = m.get_bounds()
        if cat == "pista":
            mn, mx = b.origin - b.box_extent, b.origin + b.box_extent
            lo = mn if lo is None else V(min(lo.x, mn.x), min(lo.y, mn.y), min(lo.z, mn.z))
            hi = mx if hi is None else V(max(hi.x, mx.x), max(hi.y, mx.y), max(hi.z, mx.z))
            w("  %s origen=(%.0f,%.0f,%.0f) ext=(%.0f,%.0f,%.0f)" % (nombre, b.origin.x, b.origin.y, b.origin.z,
                                                                b.box_extent.x, b.box_extent.y, b.box_extent.z))
    w("Pista UE min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f)" % (lo.x, lo.y, lo.z, hi.x, hi.y, hi.z))
    les.save_current_level()
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
