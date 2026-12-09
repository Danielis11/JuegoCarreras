# Pone en Circuito_<C> lo de la carrera, leyendo Importar/<C>_glb/trazado.json (de trazado_circuito.py):
# trazado (minimapa, bots, carteles), checkpoints, meta, salida, carril de boxes (spline que usan los bots
# y el limitador) y el box que marca el centro de la fila de garajes (el GameMode crea uno por coche).
# Circuito en la variable de entorno CIRCUITO. Se puede volver a ejecutar.
import json
import math
import os

import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
V = unreal.Vector
C = os.environ.get("CIRCUITO", "Sepang")
MAPA = "/Game/JuegoCarreras/Mapas/Circuito_" + C
DATOS = os.path.join(unreal.Paths.project_dir(), "Importar", C + "_glb", "trazado.json")
N_CHECKPOINTS = 16
PARRILLA_ANTES = 2500.0   # cm entre la meta y el primer cajon

out = open(os.path.join(unreal.Paths.project_saved_dir(), "carrera_%s.log" % C.lower()), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


def suelo(x, y, z0):
    mundo = unreal.EditorLevelLibrary.get_editor_world()
    r = unreal.SystemLibrary.line_trace_single(mundo, V(x, y, z0 + 3000.0), V(x, y, z0 - 3000.0),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [],
                                               unreal.DrawDebugTrace.NONE, True)
    if r:
        return r.to_tuple()[4].z
    return None


try:
    les.load_level(MAPA)
    for a in eas.get_all_level_actors():
        if isinstance(a, (unreal.TrazadoPista, unreal.CarreraCheckpoint, unreal.PlayerStart, unreal.ZonaPits)):
            eas.destroy_actor(a)
    d = json.load(open(DATOS))
    linea = d["linea"]
    ancho = d["medio_ancho"]
    carril = d["carril_boxes"]
    i_meta = d["meta"]
    n = len(linea)

    def rumbo(i):
        a, b = linea[(i - 1) % n], linea[(i + 1) % n]
        return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))

    def cerca_boxes(p, dist=3500.0):
        return any(math.hypot(p[0] - q[0], p[1] - q[1]) < dist for q in carril)

    # z de la linea sobre la malla real (la del glb es la mediana del corte)
    puntos = []
    for p in linea:
        z = suelo(p[0], p[1], p[2])
        puntos.append(V(p[0], p[1], (z if z is not None else p[2]) + 20.0))
    anchos = sorted(ancho)
    medio = min(anchos[len(anchos) // 2], 800.0)
    t = eas.spawn_actor_from_class(unreal.TrazadoPista, V(0, 0, 0), unreal.Rotator())
    t.set_actor_label("TrazadoPista")
    t.set_folder_path("Carrera")
    t.set_editor_property("medio_ancho_asfalto", medio)
    t.establecer_puntos(puntos)
    w("Trazado: %d puntos, %.0f m, medio ancho %.0f" % (n, d.get("vuelta_m", 0), medio))

    # ---- checkpoints repartidos por la vuelta desde la meta (ninguno junto al carril de boxes salvo la meta)
    orden = [(i_meta + k) % n for k in range(n)]
    acum = [0.0]
    for k in range(1, n):
        a, b = linea[orden[k - 1]], linea[orden[k]]
        acum.append(acum[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    total = acum[-1]
    idx = 0
    for k in range(N_CHECKPOINTS):
        objetivo = total * k / N_CHECKPOINTS
        j = min(range(n), key=lambda q: abs(acum[q] - objetivo))
        i = orden[j]
        p = puntos[i]
        if k > 0 and carril and cerca_boxes(linea[i]):
            continue
        cp = eas.spawn_actor_from_class(unreal.CarreraCheckpoint, V(p.x, p.y, p.z + 230),
                                        unreal.Rotator(roll=0, pitch=0, yaw=rumbo(i)))
        cp.set_editor_property("indice", idx)
        if idx == 0:
            # la meta cubre tambien el carril de boxes
            lat = min([math.hypot(linea[i][0] - q[0], linea[i][1] - q[1]) for q in carril] or [0.0])
            cp.set_medio_ancho(max(ancho[i] + 500.0, lat + 900.0) if lat < 8000 else ancho[i] + 500.0)
        else:
            cp.set_medio_ancho(min(ancho[i], 1100.0) + 500.0)
        cp.set_actor_label("Meta" if idx == 0 else "Checkpoint_%02d" % idx)
        cp.set_folder_path("Carrera")
        idx += 1
    w("Checkpoints: %d, meta en (%.0f, %.0f) rumbo %.0f" % (idx, linea[i_meta][0], linea[i_meta][1], rumbo(i_meta)))

    # ---- salida: primer cajon de la parrilla, PARRILLA_ANTES por detras de la meta
    k, rec = i_meta, 0.0
    while rec < PARRILLA_ANTES:
        a, b = linea[(k - 1) % n], linea[k]
        rec += math.hypot(b[0] - a[0], b[1] - a[1])
        k = (k - 1) % n
    p = puntos[k]
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(p.x, p.y, p.z + 100),
                                    unreal.Rotator(roll=0, pitch=0, yaw=rumbo(k)))
    ps.set_actor_label("Salida")
    ps.set_folder_path("Carrera")
    w("Salida en (%.0f, %.0f, %.0f) rumbo %.0f" % (p.x, p.y, p.z, rumbo(k)))

    # ---- carril de boxes
    if len(carril) >= 10:
        pc = []
        for q in carril:
            z = suelo(q[0], q[1], q[2])
            pc.append(V(q[0], q[1], (z if z is not None else q[2]) + 20.0))
        cb = eas.spawn_actor_from_class(unreal.TrazadoPista, V(0, 0, 0), unreal.Rotator())
        cb.set_actor_label("CarrilBoxes")
        cb.set_folder_path("Carrera")
        cb.set_editor_property("medio_ancho_asfalto", 500.0)
        cb.set_editor_property("es_carril_boxes", True)
        cb.establecer_puntos(pc)
        # el box del mapa marca el centro de la fila (a mitad del carril)
        largo = [0.0]
        for a, b in zip(pc[:-1], pc[1:]):
            largo.append(largo[-1] + math.hypot(b.x - a.x, b.y - a.y))
        j = min(range(len(pc)), key=lambda q: abs(largo[q] - largo[-1] / 2))
        a, b = pc[max(j - 1, 0)], pc[min(j + 1, len(pc) - 1)]
        yaw = math.degrees(math.atan2(b.y - a.y, b.x - a.x))
        box = eas.spawn_actor_from_class(unreal.ZonaPits, V(pc[j].x, pc[j].y, pc[j].z - 15), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
        box.set_tamano(1600.0, 1300.0)
        box.set_actor_label("Box_1")
        box.set_folder_path("Carrera")
        w("Carril de boxes: %d puntos, %.0f m" % (len(pc), largo[-1] / 100))
    else:
        w("AVISO: sin carril de boxes")

    les.save_current_level()
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
