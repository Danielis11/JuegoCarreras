# Pone en Circuito_Catalunya todo lo de la carrera: trazado (minimapa, carteles, bots), checkpoints,
# salida en la parrilla real y los boxes en el carril de boxes (fuera de la pista, frente a los garajes).
# Lee Importar/Catalunya_glb/trazado.json (de trazado_catalunya.py). Se puede volver a ejecutar.
import json
import math
import os

import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
V = unreal.Vector
MAPA = "/Game/JuegoCarreras/Mapas/Circuito_Catalunya"
DATOS = os.path.join(unreal.Paths.project_dir(), "Importar", "Catalunya_glb", "trazado.json")
X_META = 15950.0        # semaforo de salida
X_PARRILLA = 19800.0    # primer cajon de la parrilla
# zona del carril de boxes (paralelo a la recta): ningun checkpoint intermedio aqui
BOXES_MIN = (-20000.0, 4000.0)
BOXES_MAX = (66500.0, 22000.0)
# linea central del carril de boxes (de las vistas cenitales del modelo), sentido de la carrera
# linea central real del asfalto del carril (sacada del modelo con Scripts: ver README)
CARRIL_BOXES = [(65000, 4500), (64207, 5801), (64127, 7236), (64059, 8857), (63909, 10301), (63415, 11812), (62681, 13255), (61548, 14565), (60227, 15551), (58777, 16326), (57250, 16710), (55490, 16895), (53979, 17004), (52503, 17010), (50962, 17033), (49457, 17018), (48003, 17073), (46520, 17040), (45047, 17022), (43531, 17017), (41942, 17010), (40460, 16967), (39039, 17007), (37456, 16968), (35985, 17004), (34490, 17017), (33003, 17002), (31481, 16974), (29941, 16979), (28476, 16959), (26985, 16962), (25538, 16954), (23995, 16936), (22495, 16937), (20998, 16895), (19450, 16932), (18014, 16909), (16506, 16888), (15009, 16842), (13500, 16790), (11977, 16823), (10502, 16823), (9026, 16807), (7469, 16860), (5975, 16804), (4496, 16790), (2946, 16781), (1493, 16771), (-4, 16794), (-1453, 16780), (-3020, 16832), (-4518, 16865), (-5995, 16941), (-7526, 16937), (-8969, 16969), (-10529, 17019), (-12053, 17092), (-13478, 17140), (-14958, 17200), (-16384, 17127), (-17918, 17176), (-22000, 17700)]

out = open(os.path.join(unreal.Paths.project_saved_dir(), "carrera_catalunya.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def suelo(x, y, z0=5000.0):
    r = unreal.SystemLibrary.line_trace_single(unreal.EditorLevelLibrary.get_editor_world(), V(x, y, z0), V(x, y, -5000.0),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [],
                                               unreal.DrawDebugTrace.NONE, True)
    if r:
        return r.to_tuple()[4].z
    return None


try:
    les.load_level(MAPA)
    for a in eas.get_all_level_actors():
        if isinstance(a, (unreal.TrazadoPista, unreal.CarreraCheckpoint, unreal.PlayerStart, unreal.ZonaPits)) \
                or a.get_actor_label().startswith("CarrilBoxes"):
            eas.destroy_actor(a)
    d = json.load(open(DATOS))
    linea = d["linea"]
    ancho = d["medio_ancho"]
    n = len(linea)

    def rumbo(i):
        a, b = linea[(i - 1) % n], linea[(i + 1) % n]
        return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))

    def en_boxes(p):
        return BOXES_MIN[0] < p[0] < BOXES_MAX[0] and BOXES_MIN[1] < p[1] < BOXES_MAX[1]

    t = eas.spawn_actor_from_class(unreal.TrazadoPista, V(0, 0, 0), unreal.Rotator())
    t.set_actor_label("TrazadoPista")
    t.set_folder_path("Carrera")
    t.set_editor_property("medio_ancho_asfalto", 650.0)
    t.establecer_puntos([V(p[0], p[1], p[2]) for p in linea])

    # ---- meta en el semaforo: el punto de la recta mas cercano a X_META
    recta = [i for i in range(n) if linea[i][1] > 17000]
    i_meta = min(recta, key=lambda i: abs(linea[i][0] - X_META))
    orden = [(i_meta + k) % n for k in range(n)]
    acum = [0.0]
    for k in range(1, n):
        a, b = linea[orden[k - 1]], linea[orden[k]]
        acum.append(acum[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    total = acum[-1]
    N = 16
    idx = 0
    for k in range(N):
        objetivo = total * k / N
        j = min(range(n), key=lambda q: abs(acum[q] - objetivo))
        i = orden[j]
        p = linea[i]
        if k > 0 and en_boxes(p):
            continue
        cp = eas.spawn_actor_from_class(unreal.CarreraCheckpoint, V(p[0], p[1], p[2] + 250),
                                        unreal.Rotator(roll=0, pitch=0, yaw=rumbo(i)))
        cp.set_editor_property("indice", idx)
        # la meta tambien cubre el carril de boxes (paralelo, a ~14 m)
        cp.set_medio_ancho(2600.0 if idx == 0 else min(ancho[i], 1200.0) + 500.0)
        cp.set_actor_label("Meta" if idx == 0 else "Checkpoint_%02d" % idx)
        cp.set_folder_path("Carrera")
        idx += 1
    w("Checkpoints: %d, vuelta %.0f m, meta en (%.0f, %.0f) rumbo %.0f" % (idx, total / 100, linea[i_meta][0],
                                                                          linea[i_meta][1], rumbo(i_meta)))

    # ---- salida: primer cajon de la parrilla
    i_s = min(recta, key=lambda i: abs(linea[i][0] - X_PARRILLA))
    p = linea[i_s]
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(p[0], p[1], p[2] + 120),
                                    unreal.Rotator(roll=0, pitch=0, yaw=rumbo(i_s)))
    ps.set_actor_label("Salida")
    ps.set_folder_path("Carrera")
    w("Salida en (%.0f, %.0f, %.0f) rumbo %.0f" % (p[0], p[1], p[2], rumbo(i_s)))

    # ---- carril de boxes: spline (lo usan los bots para entrar) y dos boxes frente a los garajes
    carril = []
    for x, y in CARRIL_BOXES:
        z = suelo(x, y)
        carril.append(V(x, y, (z if z is not None else 600.0) + 20))
    cb = eas.spawn_actor_from_class(unreal.TrazadoPista, V(0, 0, 0), unreal.Rotator())
    cb.set_actor_label("CarrilBoxes")
    cb.set_folder_path("Carrera")
    cb.set_editor_property("medio_ancho_asfalto", 500.0)
    cb.set_editor_property("es_carril_boxes", True)
    cb.establecer_puntos(carril)
    for k, x in enumerate((24000.0, 13000.0)):
        z = suelo(x, 16700.0)
        box = eas.spawn_actor_from_class(unreal.ZonaPits, V(x, 16700.0, (z or 580.0) + 5), unreal.Rotator(roll=0, pitch=0, yaw=180))
        box.set_tamano(1600.0, 1300.0)
        box.set_actor_label("Box_%d" % (k + 1))
        box.set_folder_path("Carrera")
    w("Carril de boxes: %d puntos; 2 boxes" % len(carril))

    # ---- exposicion: sin Lumen la escena se sobreexponia (asfalto blanco); compensacion fija y cielo algo mas fuerte
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.PostProcessVolume):
            aj = a.get_editor_property("settings")
            aj.set_editor_property("override_auto_exposure_bias", True)
            aj.set_editor_property("auto_exposure_bias", -0.5)
            aj.set_editor_property("override_auto_exposure_min_brightness", True)
            aj.set_editor_property("auto_exposure_min_brightness", -1.0)
            aj.set_editor_property("override_auto_exposure_max_brightness", True)
            aj.set_editor_property("auto_exposure_max_brightness", 4.0)
            a.set_editor_property("settings", aj)
        elif isinstance(a, unreal.CicloDia):
            a.set_editor_property("ciclo_activo", True)
            a.set_editor_property("intensidad_luna", 1.2)
        elif isinstance(a, unreal.SkyLight):
            a.get_component_by_class(unreal.SkyLightComponent).set_editor_property("intensity", 2.0)
    w("Exposicion ajustada")

    les.save_current_level()
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
