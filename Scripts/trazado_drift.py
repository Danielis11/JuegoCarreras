# Crea en Circuito_Drift un actor TrazadoPista con la linea central del asfalto
# (la usan el minimapa y los carteles de frenado). Mismo calculo que preparar_drift_y_vol1.py.
# Se puede volver a ejecutar: borra el trazado anterior.
import math
import os

import unreal

EAL = unreal.EditorAssetLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
V = unreal.Vector
MAPA = "/Game/JuegoCarreras/Mapas/Circuito_Drift"

out = open(os.path.join(unreal.Paths.project_saved_dir(), "trazado_drift.log"), "w", encoding="utf-8")


def w(s):
    unreal.log("[trazado] " + s)
    out.write(s + "\n")
    out.flush()


try:
    les.load_level(MAPA)
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.TrazadoPista):
            eas.destroy_actor(a)

    # centros de los triangulos del asfalto (ranura "Road")
    cent = []
    for d in AR.get_assets_by_path("/Game/DriftTrack", recursive=True):
        if str(d.asset_class_path.asset_name) != "StaticMesh" or "Road_Part" not in str(d.asset_name):
            continue
        m = unreal.load_asset(str(d.package_name))
        mats = m.get_editor_property("static_materials")
        for s_i in range(len(mats)):
            if str(mats[s_i].get_editor_property("material_slot_name")) != "Road":
                continue
            sec = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(m, 0, s_i)
            vs, tr = sec[0], sec[1]
            for t in range(0, len(tr), 3):
                a_, b_, c_ = vs[tr[t]], vs[tr[t + 1]], vs[tr[t + 2]]
                cent.append(V((a_.x + b_.x + c_.x) / 3, (a_.y + b_.y + c_.y) / 3, (a_.z + b_.z + c_.z) / 3))
    w("Triangulos de asfalto: %d" % len(cent))

    def vecinos(c, radio):
        r2 = radio * radio
        return [p for p in cent if (p.x - c.x) ** 2 + (p.y - c.y) ** 2 < r2]

    def centro(lista):
        n = float(len(lista))
        return V(sum(p.x for p in lista) / n, sum(p.y for p in lista) / n, sum(p.z for p in lista) / n)

    c0 = min(cent, key=lambda c: c.x * c.x + c.y * c.y)
    p = centro(vecinos(c0, 700))
    rumbo = (1.0, 0.0)
    camino = [p]
    recorrido = 0.0
    for it in range(2000):
        q = V(p.x + rumbo[0] * 600, p.y + rumbo[1] * 600, p.z)
        cand = [v for v in vecinos(q, 700) if ((v.x - p.x) * rumbo[0] + (v.y - p.y) * rumbo[1]) > 150]
        if len(cand) < 2:
            w("Se perdio el asfalto en la iteracion %d" % it)
            break
        c = centro(cand)
        dx, dy = c.x - p.x, c.y - p.y
        L = math.hypot(dx, dy) or 1.0
        rx, ry = rumbo[0] * 0.3 + dx / L * 0.7, rumbo[1] * 0.3 + dy / L * 0.7
        Lr = math.hypot(rx, ry) or 1.0
        rumbo = (rx / Lr, ry / Lr)
        recorrido += L
        p = c
        camino.append(p)
        if recorrido > 20000 and math.hypot(p.x - camino[0].x, p.y - camino[0].y) < 500:
            camino.pop()
            break
    w("Linea central: %d puntos, %.0f m" % (len(camino), recorrido / 100.0))

    t = eas.spawn_actor_from_class(unreal.TrazadoPista, V(0, 0, 0), unreal.Rotator())
    t.set_actor_label("TrazadoPista")
    t.set_folder_path("Carrera")
    t.set_editor_property("medio_ancho_asfalto", 600.0)
    t.establecer_puntos(camino)
    les.save_current_level()
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
unreal.SystemLibrary.quit_editor()
