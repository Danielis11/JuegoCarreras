# Decora Circuito_Valle y Circuito_Bosque con el pack "Freeway" de Dekogon (Fab):
#   - postes reflectantes en el exterior de las curvas
#   - barreras de trafico y barriles en las horquillas
#   - espectaculares (en V) en las rectas
# Se puede ejecutar varias veces: borra primero lo que puso antes (actores "Fab_*").
# Si cambias el trazado de un circuito, vuelve a ejecutarlo.

import math
import os

import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

FWY = "/Game/Deko_MatrixDemo/Freeway/Meshes/"
LOG_PATH = os.path.join(unreal.Paths.project_saved_dir(), "decorar_fab.log")
_log = open(LOG_PATH, "w", encoding="utf-8")


def log(msg):
    unreal.log("[fab] " + msg)
    _log.write(msg + "\n")
    _log.flush()


def malla(nombre):
    m = unreal.load_asset(FWY + nombre)
    if not m:
        log("FALTA " + nombre)
    return m


V = unreal.Vector

REFLECTOR = malla("SM_FWYSignWarn_Reflector_A01_N1")
BARRIL = malla("SM_FWYBarrier_Barrel_A01_N1")
TRAFICO = malla("SM_FWYBarrier_Traffic_A01_N1")
SACOS = [malla("SM_Sandbags_A01_N1"), malla("SM_Sandbags_B01_N1"), malla("SM_Sandbags_C01_N1")]
ESPECTACULARES = [malla("SM_Billboard_A01_N1"), malla("SM_Billboard_B01_N1"), malla("SM_Billboard_C01_N1"), malla("SM_Billboard_D01_N1")]


def decorar(nombre_mapa):
    les.load_level("/Game/JuegoCarreras/Mapas/" + nombre_mapa)
    actores = eas.get_all_level_actors()
    for a in actores:
        if a.get_actor_label().startswith("Fab_"):
            eas.destroy_actor(a)
    circuito = next((a for a in eas.get_all_level_actors() if isinstance(a, unreal.CircuitoSpline)), None)
    if not circuito:
        log(nombre_mapa + ": sin circuito")
        return

    ruta = circuito.get_ruta()
    largo = ruta.get_spline_length()
    medio = circuito.get_ancho_pista() / 2.0
    barrera = medio + circuito.get_editor_property("separacion_barrera")
    W = unreal.SplineCoordinateSpace.WORLD

    # Muestras de la pista cada 3 m
    paso = 300.0
    n = int(largo / paso)
    muestras = []
    for i in range(n):
        d = i * paso
        p = ruta.get_location_at_distance_along_spline(d, W)
        t = ruta.get_direction_at_distance_along_spline(d, W)
        yaw = math.degrees(math.atan2(t.y, t.x))
        muestras.append((d, p, yaw))

    def curvatura(i):
        # grados por metro (positivo = gira a la derecha)
        a = muestras[(i - 3) % n][2]
        b = muestras[(i + 3) % n][2]
        dy = (b - a + 540.0) % 360.0 - 180.0
        return dy / (6 * paso / 100.0)

    curv = [curvatura(i) for i in range(n)]

    def lejos_de_pista(pos, minimo):
        m2 = minimo * minimo
        for _, p, _ in muestras:
            dx, dy = p.x - pos.x, p.y - pos.y
            if dx * dx + dy * dy < m2:
                return False
        return True

    contador = {"n": 0}

    def poner(m, pos, yaw, etiqueta, escala=1.0):
        if not m:
            return None
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(pos.x, pos.y, 0.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        a.static_mesh_component.set_static_mesh(m)
        if escala != 1.0:
            a.set_actor_scale3d(V(escala, escala, escala))
        a.set_actor_label("Fab_%s_%03d" % (etiqueta, contador["n"]))
        a.set_folder_path("Fab")
        contador["n"] += 1
        return a

    def punto(i, lateral):
        _, p, yaw = muestras[i % n]
        r = math.radians(yaw)
        der = V(-math.sin(r), math.cos(r), 0)
        return V(p.x + der.x * lateral, p.y + der.y * lateral, 0), yaw

    # --- Curvas: tramos con curvatura > 0.6 grados/m (radio < ~95 m)
    UMBRAL = 0.6
    i = 0
    curvas = []
    while i < n:
        if abs(curv[i]) > UMBRAL:
            j = i
            while j < n and abs(curv[j]) > UMBRAL * 0.7:
                j += 1
            curvas.append((i, j))
            i = j + 1
        else:
            i += 1

    reflectores = barriles = vallas = 0
    for (a, b) in curvas:
        tramo = range(a - 6, b + 6)
        signo = 1.0 if sum(curv[k % n] for k in range(a, b)) > 0 else -1.0
        exterior = -signo  # girando a la derecha, el exterior queda a la izquierda
        # postes reflectantes cada 12 m
        for k in tramo[::4]:
            pos, yaw = punto(k, exterior * (barrera + 120))
            if lejos_de_pista(pos, barrera + 50):
                poner(REFLECTOR, pos, yaw + 90, "Reflector")
                reflectores += 1
        # vertice de la curva
        apice = max(range(a, b), key=lambda k: abs(curv[k % n]))
        if abs(curv[apice]) > 1.0:
            # horquilla: barreras de trafico detras de la barrera y barriles
            for k in range(apice - 5, apice + 6):
                pos, yaw = punto(k, exterior * (barrera + 220))
                if lejos_de_pista(pos, barrera + 120):
                    poner(TRAFICO, pos, yaw, "Valla")
                    vallas += 1
            for f in range(5):
                pos, yaw = punto(apice + f - 2, exterior * (barrera + 450 + (f % 2) * 110))
                if lejos_de_pista(pos, barrera + 300):
                    poner(BARRIL, pos, yaw + f * 37, "Barril")
                    barriles += 1
            pos, yaw = punto(apice + 3, exterior * (barrera + 650))
            if lejos_de_pista(pos, barrera + 450):
                poner(SACOS[apice % len(SACOS)], pos, yaw, "Sacos")

    # --- Rectas: espectaculares en V cada ~350 m, alternando lados
    espect = 0
    ultimo = -1e9
    lado = 1.0
    for k in range(n):
        d = muestras[k][0]
        if d - ultimo < 35000:
            continue
        if all(abs(curv[(k + o) % n]) < 0.15 for o in range(-25, 26)):
            for tramo_v, giro in ((-700.0, 30.0), (700.0, -30.0)):
                pos, yaw = punto(k, lado * (barrera + 2600))
                r = math.radians(yaw)
                pos = V(pos.x + math.cos(r) * tramo_v, pos.y + math.sin(r) * tramo_v, 0)
                if lejos_de_pista(pos, barrera + 1500):
                    # una cara mira a los coches que llegan y la otra a los que se van
                    poner(ESPECTACULARES[espect % len(ESPECTACULARES)], pos, yaw + 180 + giro * lado, "Espectacular")
                    espect += 1
            ultimo = d
            lado = -lado

    les.save_current_level()
    log("%s: %d curvas, %d reflectores, %d vallas, %d barriles, %d espectaculares" % (nombre_mapa, len(curvas), reflectores, vallas, barriles, espect))


for mapa in ["Circuito_Valle", "Circuito_Bosque"]:
    decorar(mapa)

# Comprobacion de los coches nuevos
for clase in [unreal.CocheSedan, unreal.CocheSUV, unreal.CocheCamper, unreal.CocheCamion]:
    cdo = unreal.get_default_object(clase)
    mesh = cdo.get_editor_property("mesh")
    mov = cdo.get_editor_property("vehicle_movement_component")
    ruedas = [(str(s.get_editor_property("bone_name")), s.get_editor_property("wheel_class").get_name() if s.get_editor_property("wheel_class") else None) for s in mov.get_editor_property("wheel_setups")]
    log("%s: malla=%s anim=%s ruedas=%s" % (clase.__name__, mesh.get_editor_property("skeletal_mesh_asset").get_name() if mesh.get_editor_property("skeletal_mesh_asset") else None,
        mesh.get_editor_property("anim_class").get_name() if mesh.get_editor_property("anim_class") else None, ruedas))

log("LISTO")
_log.close()
if os.environ.get("CREAR_BASE_SALIR") == "1":
    unreal.SystemLibrary.quit_editor()
