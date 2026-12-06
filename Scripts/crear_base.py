# Crea la base jugable del juego de carreras dentro de Unreal 5.3:
#   - /Game/JuegoCarreras/Blueprints/BP_Coche  (hijo de CocheDeportivo)
#   - /Game/JuegoCarreras/Mapas/Pista01        (suelo, luz, circuito ovalado, checkpoints, salida)
# No sobrescribe nada que ya exista.
#
# Uso desde el editor: Tools > Execute Python Script... > este archivo
# o desde fuera (con la variable de entorno CREAR_BASE_SALIR=1 el editor se cierra al terminar):
#   UnrealEditor.exe JuegoCarreras.uproject -ExecutePythonScript="Scripts/crear_base.py"

import math
import os
import sys

import unreal

EAL = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

LOG_PATH = os.path.join(unreal.Paths.project_saved_dir(), "crear_base.log")
_log_file = open(LOG_PATH, "w", encoding="utf-8")


def log(msg):
    unreal.log("[crear_base] " + msg)
    _log_file.write(msg + "\n")
    _log_file.flush()


V = unreal.Vector


def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


# ------------------------------------------------------------------ BP_Coche
BP_CARPETA = "/Game/JuegoCarreras/Blueprints"
BP_RUTA = BP_CARPETA + "/BP_Coche"

if EAL.does_asset_exist(BP_RUTA):
    log("BP_Coche ya existe, no se toca.")
else:
    fabrica = unreal.BlueprintFactory()
    fabrica.set_editor_property("parent_class", unreal.CocheDeportivo)
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BP_Coche", BP_CARPETA, unreal.Blueprint, fabrica)
    if bp:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        EAL.save_loaded_asset(bp)
        log("BP_Coche creado.")
    else:
        log("ERROR: no se pudo crear BP_Coche.")

# ------------------------------------------------------------------ Mapa
MAPA = "/Game/JuegoCarreras/Mapas/Pista01"

if EAL.does_asset_exist(MAPA):
    log("Pista01 ya existe, no se toca.")
else:
    if not les.new_level(MAPA):
        log("ERROR: no se pudo crear el mapa.")
        raise RuntimeError("new_level fallo")

    # --- Cielo y luz (todo dinamico, Lumen)
    sol = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 1000), rot(yaw=35, pitch=-40))
    sol.set_actor_label("Sol")
    luz = sol.get_component_by_class(unreal.DirectionalLightComponent)
    luz.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    luz.set_editor_property("atmosphere_sun_light", True)
    luz.set_editor_property("intensity", 8.0)

    cielo = eas.spawn_actor_from_class(unreal.SkyLight, V(0, 0, 1200), rot())
    cielo.set_actor_label("LuzCielo")
    cl = cielo.get_component_by_class(unreal.SkyLightComponent)
    cl.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    cl.set_editor_property("real_time_capture", True)

    eas.spawn_actor_from_class(unreal.SkyAtmosphere, V(0, 0, 0), rot()).set_actor_label("Atmosfera")
    eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 200), rot()).set_actor_label("Niebla")
    eas.spawn_actor_from_class(unreal.VolumetricCloud, V(0, 0, 0), rot()).set_actor_label("Nubes")

    # --- Utilidad para colocar mallas usando sus limites reales
    def colocar_malla(malla, centro, yaw, escala, nombre, material=None, tope_z=None):
        """Coloca 'malla' con el centro de sus limites en 'centro' (y su cara superior en tope_z si se da)."""
        limites = malla.get_bounds()
        o = limites.origin
        e = limites.box_extent
        a = math.radians(yaw)
        ox, oy, oz = o.x * escala.x, o.y * escala.y, o.z * escala.z
        # rotar el offset del pivote al centro
        rx = ox * math.cos(a) - oy * math.sin(a)
        ry = ox * math.sin(a) + oy * math.cos(a)
        z = centro.z - oz
        if tope_z is not None:
            z = tope_z - (o.z + e.z) * escala.z
        pos = V(centro.x - rx, centro.y - ry, z)
        actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, pos, rot(yaw=yaw))
        actor.set_actor_scale3d(escala)
        smc = actor.static_mesh_component
        smc.set_static_mesh(malla)
        if material:
            smc.set_material(0, material)
        actor.set_actor_label(nombre)
        return actor

    # --- Suelo de 600 x 600 m
    cubo = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cube")
    gris = unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray")
    ec = cubo.get_bounds().box_extent  # medio tamano del cubo
    escala_suelo = V(30000.0 / ec.x, 30000.0 / ec.y, 50.0 / ec.z)
    colocar_malla(cubo, V(0, 0, 0), 0.0, escala_suelo, "Suelo", gris, tope_z=0.0)
    log("Suelo colocado (cubo de %.0f cm)." % (ec.x * 2))

    # --- Circuito ovalado con piezas SM_Track_10M
    pieza = unreal.load_asset("/Game/Track/SM_Track_10M")
    ep = pieza.get_bounds().box_extent
    # eje largo de la pieza
    if ep.x >= ep.y:
        largo, ancho, giro_extra = ep.x * 2, ep.y * 2, 0.0
    else:
        largo, ancho, giro_extra = ep.y * 2, ep.x * 2, 90.0
    log("Pieza de pista: largo %.0f cm, ancho %.0f cm." % (largo, ancho))

    RECTA = 30000.0   # 300 m de recta
    RADIO = 8000.0    # 80 m de radio en las curvas
    piezas = 0

    def poner_pieza(x, y, yaw, escala_largo=1.0):
        global piezas
        # alterna 1 mm de altura para evitar parpadeo donde se solapan
        z_top = 2.0 + (piezas % 2) * 0.1
        if giro_extra == 0.0:
            esc = V(escala_largo, 1.0, 1.0)
        else:
            esc = V(1.0, escala_largo, 1.0)
        colocar_malla(pieza, V(x, y, 0), yaw + giro_extra, esc, "Pista_%03d" % piezas, tope_z=z_top)
        piezas += 1

    n_recta = int(math.ceil(RECTA / largo))
    paso = RECTA / n_recta
    esc_recta = paso / largo + 0.001
    # recta inferior (sentido +X) y recta superior (sentido -X)
    for i in range(n_recta):
        x = -RECTA / 2 + paso * (i + 0.5)
        poner_pieza(x, -RADIO, 0.0, esc_recta)
        poner_pieza(-x, RADIO, 180.0, esc_recta)

    # curvas: alarga cada pieza para cubrir el borde exterior
    n_curva = int(math.ceil(math.pi * RADIO / largo))
    dtheta = math.pi / n_curva
    esc_curva = (RADIO + ancho / 2) * dtheta / largo * 1.05
    for i in range(n_curva):
        t = -math.pi / 2 + dtheta * (i + 0.5)
        # curva derecha, centro (RECTA/2, 0)
        poner_pieza(RECTA / 2 + RADIO * math.cos(t), RADIO * math.sin(t), math.degrees(t) + 90.0, esc_curva)
        # curva izquierda, centro (-RECTA/2, 0)
        t2 = t + math.pi
        poner_pieza(-RECTA / 2 + RADIO * math.cos(t2), RADIO * math.sin(t2), math.degrees(t2) + 90.0, esc_curva)
    log("Circuito: %d piezas." % piezas)

    # --- Checkpoints (0 = meta) en sentido antihorario
    puntos = [
        (V(0, -RADIO, 0), 0.0),
        (V(RECTA / 2 + RADIO, 0, 0), 90.0),
        (V(0, RADIO, 0), 180.0),
        (V(-RECTA / 2 - RADIO, 0, 0), 270.0),
    ]
    for i, (p, yaw) in enumerate(puntos):
        cp = eas.spawn_actor_from_class(unreal.CarreraCheckpoint, V(p.x, p.y, 250), rot(yaw=yaw))
        cp.set_editor_property("indice", i)
        caja = cp.get_component_by_class(unreal.BoxComponent)
        caja.set_box_extent(V(150, ancho / 2 + 400, 300))
        cp.set_actor_label("Meta" if i == 0 else "Checkpoint_%d" % i)
    log("Checkpoints: %d." % len(puntos))

    # --- Salida: 30 m detras de la meta
    salida = eas.spawn_actor_from_class(unreal.PlayerStart, V(-3000, -RADIO, 120), rot(yaw=0))
    salida.set_actor_label("Salida")

    les.save_current_level()
    log("Pista01 guardada.")

EAL.save_directory("/Game/JuegoCarreras", only_if_is_dirty=True, recursive=True)
log("LISTO")
_log_file.close()

if os.environ.get("CREAR_BASE_SALIR") == "1":
    unreal.SystemLibrary.quit_editor()
