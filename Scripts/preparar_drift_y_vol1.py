# 1) Animacion de ruedas para los coches del Vehicle Variety Pack vol. 1 (copia de la del Sedan del vol. 2)
# 2) Mapa Circuito_Drift con el circuito "Drift Track Short" (Nicholas 3D, Fab) importado en /Game/DriftTrack:
#    cielo y ciclo dia/noche, colisiones, checkpoints y salida calculados siguiendo el asfalto.
# Ejecutar despues de importar_drift.py. No sobrescribe el mapa si ya existe.

import math
import os

import unreal

EAL = unreal.EditorAssetLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
V = unreal.Vector

out = open(os.path.join(unreal.Paths.project_saved_dir(), "preparar_drift_y_vol1.log"), "w", encoding="utf-8")
def w(s):
    unreal.log("[drift] " + s)
    out.write(s + "\n"); out.flush()


def rot(yaw=0.0, pitch=0.0):
    return unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw)


def crear_cielo(hora=15.5):
    """Sol, luna, cielo, nubes, niebla, postproceso y ciclo dia/noche (igual que crear_escenarios.py)."""
    sol = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 2000), rot(yaw=35, pitch=-40))
    sol.set_actor_label("Sol")
    ls = sol.get_component_by_class(unreal.DirectionalLightComponent)
    ls.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    ls.set_editor_property("atmosphere_sun_light", True)
    ls.set_editor_property("atmosphere_sun_light_index", 0)
    luna = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 2100), rot(yaw=60, pitch=40))
    luna.set_actor_label("Luna")
    ll = luna.get_component_by_class(unreal.DirectionalLightComponent)
    ll.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    ll.set_editor_property("atmosphere_sun_light", True)
    ll.set_editor_property("atmosphere_sun_light_index", 1)
    ll.set_editor_property("intensity", 0.0)
    cielo = eas.spawn_actor_from_class(unreal.SkyLight, V(0, 0, 2200), rot())
    cielo.set_actor_label("LuzCielo")
    cl = cielo.get_component_by_class(unreal.SkyLightComponent)
    cl.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
    cl.set_editor_property("real_time_capture", True)
    eas.spawn_actor_from_class(unreal.SkyAtmosphere, V(0, 0, 0), rot()).set_actor_label("Atmosfera")
    eas.spawn_actor_from_class(unreal.VolumetricCloud, V(0, 0, 0), rot()).set_actor_label("Nubes")
    niebla = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 300), rot())
    niebla.set_actor_label("Niebla")
    niebla.get_component_by_class(unreal.ExponentialHeightFogComponent).set_editor_property("fog_density", 0.01)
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

# ------------------------------------------------------------------ 1) animacion vol. 1
ABP = "/Game/JuegoCarreras/Vehiculos/ABP_Vol1_Chaos"
ESQ1 = "/Game/VehicleVarietyPack/Skeletons/SK_Vehicle_Skeleton"
ESQ2 = "/Game/VehicleVarietyVol2/Skeletons/SK_Vehicle_Skeleton"
if not EAL.does_asset_exist(ABP):
    abp = EAL.duplicate_asset("/Game/VehicleVarietyVol2/Blueprints/Sedan/Sedan_Config/ABP_Sedan_Chaos", ABP)
    esq = unreal.load_asset(ESQ1)
    abp.set_editor_property("target_skeleton", esq)
    unreal.BlueprintEditorLibrary.compile_blueprint(abp)
    EAL.save_loaded_asset(abp)
    w("Creada %s (esqueleto %s)" % (ABP, abp.get_editor_property("target_skeleton").get_path_name()))
else:
    w(ABP + " ya existe")
# por si acaso, los dos esqueletos se declaran compatibles entre si
for a, b in [(ESQ1, ESQ2), (ESQ2, ESQ1)]:
    try:
        s = unreal.load_asset(a)
        lista = list(s.get_editor_property("compatible_skeletons"))
        if not any(str(x.get_path_name() if hasattr(x, "get_path_name") else x).startswith(b) for x in lista):
            lista.append(unreal.load_asset(b))
            s.set_editor_property("compatible_skeletons", lista)
            EAL.save_loaded_asset(s)
            w("Compatible: %s -> %s" % (a, b))
    except Exception as e:
        w("No se pudo marcar compatible %s: %s" % (a, e))

# ------------------------------------------------------------------ 2) mapa del circuito
MAPA = "/Game/JuegoCarreras/Mapas/Circuito_Drift"
if EAL.does_asset_exist(MAPA):
    w("Circuito_Drift ya existe, no se toca.")
else:
    les.new_level(MAPA)
    crear_cielo(hora=16.0)

    mallas = sorted([d for d in AR.get_assets_by_path("/Game/DriftTrack", recursive=True)
                     if str(d.asset_class_path.asset_name) == "StaticMesh"], key=lambda d: str(d.asset_name))
    carreteras = []
    for d in mallas:
        nombre = str(d.asset_name)
        if nombre == "track_DirectionBanner":
            continue  # plantilla de pancarta, no forma parte de la pista
        m = unreal.load_asset(str(d.package_name))
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), unreal.Rotator())
        a.static_mesh_component.set_static_mesh(m)
        a.set_actor_label(nombre.replace("track_", "Drift_"))
        a.set_folder_path("DriftTrack")
        smc = a.static_mesh_component
        if "Collidior" in nombre:
            # muros invisibles que impiden salirse del recinto
            a.set_actor_hidden_in_game(True)
            smc.set_editor_property("cast_shadow", False)
        elif "TreeChunks" in nombre:
            smc.set_collision_profile_name("NoCollision")
            smc.set_editor_property("cast_shadow", False)
        if "Road_Part" in nombre:
            carreteras.append(m)

    # ---- linea central: centros de los triangulos del asfalto (ranura "Road", sin las zonas de escape),
    #      recorridos desde el punto mas cercano al origen en direccion +X
    cent = []
    for m in carreteras:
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
    cerrado = math.hypot(camino[-1].x - camino[0].x, camino[-1].y - camino[0].y) < 800
    w("Linea central: %d puntos, %.0f m, cerrada=%s" % (len(camino), recorrido / 100.0, cerrado))

    def rumbo_en(i):
        a, b = camino[(i - 1) % len(camino)], camino[(i + 1) % len(camino)]
        return math.degrees(math.atan2(b.y - a.y, b.x - a.x))

    def medio_ancho(i):
        return 1700.0  # 6 m de asfalto + 8 m de pianos/escape + margen

    # ---- checkpoints repartidos por distancia
    N = 12
    acum = [0.0]
    for i in range(1, len(camino)):
        acum.append(acum[-1] + math.hypot(camino[i].x - camino[i - 1].x, camino[i].y - camino[i - 1].y))
    total = acum[-1]
    for k in range(N):
        objetivo = total * k / N
        i = min(range(len(camino)), key=lambda j: abs(acum[j] - objetivo))
        c = camino[i]
        cp = eas.spawn_actor_from_class(unreal.CarreraCheckpoint, V(c.x, c.y, c.z + 250), unreal.Rotator(roll=0, pitch=0, yaw=rumbo_en(i)))
        cp.set_editor_property("indice", k)
        cp.set_medio_ancho(medio_ancho(i) + 300)
        cp.set_actor_label("Meta" if k == 0 else "Checkpoint_%02d" % k)
        cp.set_folder_path("Carrera")

    # ---- salida 25 m antes de la meta
    i = min(range(len(camino)), key=lambda j: abs(acum[j] - (total - 2500)))
    c = camino[i]
    ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(c.x, c.y, c.z + 150), unreal.Rotator(roll=0, pitch=0, yaw=rumbo_en(i)))
    ps.set_actor_label("Salida")
    ps.set_folder_path("Carrera")
    w("Salida en (%.0f, %.0f, %.0f) rumbo %.0f; ancho en meta %.1f m" % (c.x, c.y, c.z, rumbo_en(i), medio_ancho(0) * 2 / 100))

    les.save_current_level()
    w("Circuito_Drift guardado.")

w("LISTO")
out.close()
unreal.SystemLibrary.quit_editor()
