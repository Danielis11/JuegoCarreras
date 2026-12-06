# Crea en Unreal 5.3:
#   Materiales: pinturas de coche, asfalto y pasto con textura continua (world aligned), hojas, farolas, estudio
#   Mapas Circuito_Bosque (1 km) y Circuito_Valle (3 km): circuito por spline con barreras, arboles, farolas, checkpoints y ciclo dia/noche
#   Mapa MenuPrincipal: estudio con plataforma giratoria, camara y luces
#   Pista01: le anade ciclo dia/noche, asfalto y pasto
# No sobrescribe mapas que ya existan (borra el mapa si quieres regenerarlo).
#
# Uso: en el editor, Tools > Execute Python Script... > este archivo
# (con la variable de entorno CREAR_BASE_SALIR=1 cierra el editor al terminar)

import math
import random
import os

import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

CARP_MAT = "/Game/JuegoCarreras/Materiales"
CARP_MAPAS = "/Game/JuegoCarreras/Mapas"

LOG_PATH = os.path.join(unreal.Paths.project_saved_dir(), "crear_escenarios.log")
_log = open(LOG_PATH, "w", encoding="utf-8")


def log(msg):
    unreal.log("[escenarios] " + msg)
    _log.write(msg + "\n")
    _log.flush()


V = unreal.Vector
C = unreal.LinearColor


def rot(yaw=0.0, pitch=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


import traceback

def principal():
    # =================================================================== Materiales

    def nuevo_material(nombre):
        ruta = CARP_MAT + "/" + nombre
        if EAL.does_asset_exist(ruta):
            return None
        return AT.create_asset(nombre, CARP_MAT, unreal.Material, unreal.MaterialFactoryNew())


    def expr(mat, clase, x, y, **props):
        e = MEL.create_material_expression(mat, clase, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e


    def conectar(a, salida, b, entrada):
        MEL.connect_material_expressions(a, salida, b, entrada)


    def a_propiedad(e, prop, salida=""):
        MEL.connect_material_property(e, salida, prop)


    def guardar_material(mat, nombre):
        MEL.recompile_material(mat)
        EAL.save_loaded_asset(mat)
        log("Material creado: " + nombre)


    def material_color(nombre, color, rugosidad, metalico=0.0, emisivo=0.0, capa_barniz=False):
        mat = nuevo_material(nombre)
        if not mat:
            return
        col = expr(mat, unreal.MaterialExpressionVectorParameter, -600, 0, parameter_name="Color", default_value=color)
        a_propiedad(col, unreal.MaterialProperty.MP_BASE_COLOR)
        r = expr(mat, unreal.MaterialExpressionScalarParameter, -600, 200, parameter_name="Rugosidad", default_value=rugosidad)
        a_propiedad(r, unreal.MaterialProperty.MP_ROUGHNESS)
        m = expr(mat, unreal.MaterialExpressionScalarParameter, -600, 300, parameter_name="Metalico", default_value=metalico)
        a_propiedad(m, unreal.MaterialProperty.MP_METALLIC)
        if capa_barniz:
            mp = unreal.MaterialProperty
            p0 = getattr(mp, "MP_CUSTOM_DATA0", None) or getattr(mp, "MP_CUSTOMDATA0", None)
            p1 = getattr(mp, "MP_CUSTOM_DATA1", None) or getattr(mp, "MP_CUSTOMDATA1", None)
            if p0 is not None and p1 is not None:
                cc = expr(mat, unreal.MaterialExpressionConstant, -600, 400, r=1.0)
                a_propiedad(cc, p0)
                ccr = expr(mat, unreal.MaterialExpressionConstant, -600, 500, r=0.05)
                a_propiedad(ccr, p1)
                mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
            else:
                log("Sin capa de barniz (propiedades: %s)" % [n for n in dir(mp) if n.startswith("MP_")])
        if emisivo > 0:
            mul = expr(mat, unreal.MaterialExpressionMultiply, -300, 600, const_b=emisivo)
            conectar(col, "", mul, "A")
            a_propiedad(mul, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        guardar_material(mat, nombre)


    def material_mundo(nombre, textura_d, textura_n, escala, brillo, rugosidad, escala_variacion=0.0):
        """Material con textura repetida segun la posicion en el mundo (no se estira en mallas grandes)."""
        mat = nuevo_material(nombre)
        if not mat:
            return
        td = unreal.load_asset(textura_d)
        tn = unreal.load_asset(textura_n) if textura_n else None

        wp = expr(mat, unreal.MaterialExpressionWorldPosition, -1400, 0)
        mask = expr(mat, unreal.MaterialExpressionComponentMask, -1200, 0, r=True, g=True, b=False, a=False)
        conectar(wp, "", mask, "")
        uv = expr(mat, unreal.MaterialExpressionDivide, -1000, 0, const_b=escala)
        conectar(mask, "", uv, "A")

        sd = expr(mat, unreal.MaterialExpressionTextureSample, -800, -100, texture=td)
        conectar(uv, "", sd, "UVs")
        color = expr(mat, unreal.MaterialExpressionMultiply, -500, -100, const_b=brillo)
        conectar(sd, "RGB", color, "A")

        if escala_variacion > 0:
            uv2 = expr(mat, unreal.MaterialExpressionDivide, -1000, -300, const_b=escala_variacion)
            conectar(mask, "", uv2, "A")
            sv = expr(mat, unreal.MaterialExpressionTextureSample, -800, -350, texture=td)
            conectar(uv2, "", sv, "UVs")
            var = expr(mat, unreal.MaterialExpressionMultiply, -500, -350, const_b=2.2)
            conectar(sv, "G", var, "A")
            final = expr(mat, unreal.MaterialExpressionMultiply, -300, -200)
            conectar(color, "", final, "A")
            conectar(var, "", final, "B")
            a_propiedad(final, unreal.MaterialProperty.MP_BASE_COLOR)
        else:
            a_propiedad(color, unreal.MaterialProperty.MP_BASE_COLOR)

        if tn:
            sn = expr(mat, unreal.MaterialExpressionTextureSample, -800, 250, texture=tn,
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            conectar(uv, "", sn, "UVs")
            a_propiedad(sn, unreal.MaterialProperty.MP_NORMAL, "RGB")

        r = expr(mat, unreal.MaterialExpressionConstant, -500, 450, r=rugosidad)
        a_propiedad(r, unreal.MaterialProperty.MP_ROUGHNESS)
        guardar_material(mat, nombre)


    def instancia_pintura(nombre, color, rugosidad, metalico):
        ruta = CARP_MAT + "/" + nombre
        if EAL.does_asset_exist(ruta):
            return
        padre = unreal.load_asset(CARP_MAT + "/M_PinturaCoche")
        mi = AT.create_asset(nombre, CARP_MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, padre)
        MEL.set_material_instance_vector_parameter_value(mi, "Color", color)
        MEL.set_material_instance_scalar_parameter_value(mi, "Rugosidad", rugosidad)
        MEL.set_material_instance_scalar_parameter_value(mi, "Metalico", metalico)
        MEL.update_material_instance(mi)
        EAL.save_loaded_asset(mi)
        log("Pintura creada: " + nombre)


    material_color("M_PinturaCoche", C(0.6, 0.02, 0.02, 1), 0.3, 0.55, capa_barniz=True)
    instancia_pintura("MI_Pintura_Rojo", C(0.55, 0.01, 0.01, 1), 0.28, 0.55)
    instancia_pintura("MI_Pintura_Azul", C(0.01, 0.08, 0.6, 1), 0.25, 0.6)
    instancia_pintura("MI_Pintura_Amarillo", C(0.85, 0.55, 0.01, 1), 0.3, 0.45)
    instancia_pintura("MI_Pintura_Negro", C(0.012, 0.012, 0.014, 1), 0.6, 0.2)

    material_mundo("M_Asfalto", "/Game/StarterContent/Textures/T_Concrete_Poured_D",
                   "/Game/StarterContent/Textures/T_Concrete_Poured_N", 450.0, 0.32, 0.82)
    material_mundo("M_SueloPasto", "/Game/StarterContent/Textures/T_Ground_Grass_D",
                   "/Game/StarterContent/Textures/T_Ground_Grass_N", 500.0, 1.0, 0.95, escala_variacion=6000.0)
    material_mundo("M_Montana", "/Game/StarterContent/Textures/T_ground_Moss_D",
                   "/Game/StarterContent/Textures/T_Ground_Moss_N", 1500.0, 0.8, 0.95, escala_variacion=20000.0)
    material_color("M_Hojas", C(0.035, 0.16, 0.025, 1), 0.85)
    material_color("M_Lampara", C(1.0, 0.8, 0.5, 1), 0.5, emisivo=25.0)
    material_color("M_Estudio", C(0.018, 0.02, 0.026, 1), 0.22, 0.3)

    # =================================================================== Utilidades de escena


    def colocar_malla(malla, centro, yaw, escala, nombre, material=None, tope_z=None):
        limites = malla.get_bounds()
        o, e = limites.origin, limites.box_extent
        a = math.radians(yaw)
        ox, oy = o.x * escala.x, o.y * escala.y
        rx = ox * math.cos(a) - oy * math.sin(a)
        ry = ox * math.sin(a) + oy * math.cos(a)
        z = centro.z - o.z * escala.z
        if tope_z is not None:
            z = tope_z - (o.z + e.z) * escala.z
        actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(centro.x - rx, centro.y - ry, z), rot(yaw=yaw))
        actor.set_actor_scale3d(escala)
        smc = actor.static_mesh_component
        smc.set_static_mesh(malla)
        if material:
            smc.set_material(0, material)
        actor.set_actor_label(nombre)
        return actor


    def crear_cielo(hora=15.5, ciclo=False, exposicion_min=-1.5):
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
        ajustes = ppv.get_editor_property("settings")
        ajustes.set_editor_property("override_auto_exposure_min_brightness", True)
        ajustes.set_editor_property("auto_exposure_min_brightness", exposicion_min)
        ajustes.set_editor_property("override_bloom_intensity", True)
        ajustes.set_editor_property("bloom_intensity", 0.8)
        ppv.set_editor_property("settings", ajustes)

        ciclo_actor = eas.spawn_actor_from_class(unreal.CicloDia, V(0, 0, 500), rot())
        ciclo_actor.set_actor_label("CicloDia")
        ciclo_actor.set_editor_property("sol", sol)
        ciclo_actor.set_editor_property("luna", luna)
        ciclo_actor.set_editor_property("ciclo_activo", ciclo)
        ciclo_actor.set_hora(hora)
        return ciclo_actor


    # =================================================================== Circuitos

    def crear_circuito(nombre, trazado=None, ajustes=None, hora=15.5, semilla_montanas=11):
        ruta_mapa = CARP_MAPAS + "/" + nombre
        if EAL.does_asset_exist(ruta_mapa):
            log(nombre + " ya existe, no se toca.")
            return
        les.new_level(ruta_mapa)
        crear_cielo(hora=hora)

        circuito = eas.spawn_actor_from_class(unreal.CircuitoSpline, V(0, 0, 0), rot())
        circuito.set_actor_label("Circuito")
        for k, v in (ajustes or {}).items():
            circuito.set_editor_property(k, v)
        if trazado:
            circuito.establecer_trazado([V(x, y, 0) for x, y in trazado])
        circuito.generar_elementos_carrera()
        ruta = circuito.get_ruta()
        log("%s: %.0f m de vuelta, %.1f m de ancho." % (nombre, ruta.get_spline_length() / 100.0, circuito.get_ancho_pista() / 100.0))

        # Suelo y montanas segun el tamano del circuito
        pts = [ruta.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD) for i in range(ruta.get_number_of_spline_points())]
        min_x, max_x = min(p.x for p in pts), max(p.x for p in pts)
        min_y, max_y = min(p.y for p in pts), max(p.y for p in pts)
        cx, cy = (min_x + max_x) / 2, (min_y + max_y) / 2
        radio = max(max_x - min_x, max_y - min_y) / 2
        mitad = radio + 45000

        cubo = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cube")
        ec = cubo.get_bounds().box_extent
        pasto = unreal.load_asset(CARP_MAT + "/M_SueloPasto")
        colocar_malla(cubo, V(cx, cy, 0), 0.0, V(mitad / ec.x, mitad / ec.y, 50 / ec.z), "Suelo", pasto, tope_z=0.0)

        cono = unreal.load_asset("/Game/StarterContent/Shapes/Shape_Cone")
        montana = unreal.load_asset(CARP_MAT + "/M_Montana")
        azar = random.Random(semilla_montanas)
        n = 16 if radio < 30000 else 24
        for i in range(n):
            ang = i / float(n) * 2 * math.pi + azar.uniform(-0.1, 0.1)
            dist = mitad + azar.uniform(5000, 25000)
            ancho = azar.uniform(25000, 45000) * (1.0 if radio < 30000 else 1.4)
            alto = azar.uniform(9000, 22000) * (1.0 if radio < 30000 else 1.3)
            centro = V(cx + math.cos(ang) * dist, cy + math.sin(ang) * dist, 0)
            m = colocar_malla(cono, centro, azar.uniform(0, 360), V(ancho / 100, ancho / 100, alto / 100), "Montana_%02d" % i, montana)
            m.set_actor_location(V(m.get_actor_location().x, m.get_actor_location().y, -300), False, False)

        les.save_current_level()
        log(nombre + " guardado.")

    crear_circuito("Circuito_Bosque")

    # Gran circuito (~3 km, metros): recta de salida larga, horquilla, chicane, curvas rapidas
    crear_circuito("Circuito_Valle", trazado=[
        (0, 0), (300, 0), (420, 20), (480, 90), (470, 180), (400, 230), (330, 220), (280, 260),
        (290, 340), (360, 380), (470, 390), (560, 440), (580, 540), (520, 610), (400, 620), (280, 580),
        (180, 520), (80, 540), (-20, 600), (-140, 600), (-230, 530), (-250, 420), (-200, 330), (-120, 290),
        (-110, 200), (-180, 140), (-220, 60), (-160, 0),
    ], ajustes={
        "escala_ancho": 1.6,
        "numero_arboles": 1500,
        "numero_arbustos": 2000,
        "numero_rocas": 220,
        "margen_decorado": 22000.0,
        "distancia_farolas": 6500.0,
        "numero_checkpoints": 16,
        "semilla": 21,
    }, hora=10.5, semilla_montanas=23)

    # =================================================================== Menu principal

    MAPA_MENU = CARP_MAPAS + "/MenuPrincipal"
    if EAL.does_asset_exist(MAPA_MENU):
        log("MenuPrincipal ya existe, no se toca.")
    else:
        les.new_level(MAPA_MENU)
        mundo = ues.get_editor_world()
        mundo.get_world_settings().set_editor_property("default_game_mode", unreal.MenuGameMode.static_class())

        ciclo = crear_cielo(hora=18.0, exposicion_min=0.5)

        estudio = unreal.load_asset(CARP_MAT + "/M_Estudio")
        cubo = unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Cube")
        ec = cubo.get_bounds().box_extent
        colocar_malla(cubo, V(0, 0, 0), 0.0, V(6000 / ec.x, 6000 / ec.y, 50 / ec.z), "Suelo", estudio, tope_z=-20.0)

        exhibidor = eas.spawn_actor_from_class(unreal.ExhibidorCoche, V(0, 0, 0), rot())
        exhibidor.set_actor_label("Exhibidor")
        plataforma = exhibidor.get_component_by_class(unreal.StaticMeshComponent)
        if plataforma:
            plataforma.set_material(0, unreal.load_asset("/Game/StarterContent/Materials/M_Metal_Brushed_Nickel"))

        for pos, color, nombre in [
            (V(-200, 450, 350), C(1.0, 0.45, 0.1, 1), "LuzNaranja"),
            (V(-200, -450, 350), C(0.2, 0.6, 1.0, 1), "LuzAzul"),
            (V(450, 0, 500), C(1, 1, 1, 1), "LuzContra"),
        ]:
            luz = eas.spawn_actor_from_class(unreal.PointLight, pos, rot())
            luz.set_actor_label(nombre)
            lc = luz.get_component_by_class(unreal.PointLightComponent)
            lc.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
            lc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
            lc.set_editor_property("intensity", 1500.0)
            lc.set_light_color(color)
            lc.set_editor_property("attenuation_radius", 1600.0)

        # Camara: mira un punto a la izquierda del coche para que el coche quede a la derecha del menu
        pos_cam = V(-820, -260, 230)
        objetivo = V(0, -260, 70)
        camara = eas.spawn_actor_from_class(unreal.CameraActor, pos_cam, unreal.MathLibrary.find_look_at_rotation(pos_cam, objetivo))
        camara.set_actor_label("CamaraMenu")
        cc = camara.get_component_by_class(unreal.CameraComponent)
        cc.set_editor_property("constrain_aspect_ratio", False)
        cc.set_editor_property("field_of_view", 70.0)

        les.save_current_level()
        log("MenuPrincipal guardado.")

    # =================================================================== Pista01 (ovalo)

    MAPA_OVALO = CARP_MAPAS + "/Pista01"
    if EAL.does_asset_exist(MAPA_OVALO):
        les.load_level(MAPA_OVALO)
        actores = eas.get_all_level_actors()
        if any(isinstance(a, unreal.CicloDia) for a in actores):
            log("Pista01 ya estaba actualizada.")
        else:
            asfalto = unreal.load_asset(CARP_MAT + "/M_Asfalto")
            pasto = unreal.load_asset(CARP_MAT + "/M_SueloPasto")
            for a in actores:
                etiqueta = a.get_actor_label()
                if etiqueta.startswith("Pista_"):
                    a.static_mesh_component.set_material(1, asfalto)
                elif etiqueta == "Suelo":
                    a.static_mesh_component.set_material(0, pasto)
                elif isinstance(a, (unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere,
                                    unreal.ExponentialHeightFog, unreal.VolumetricCloud)):
                    eas.destroy_actor(a)
            crear_cielo(hora=11.0)

            les.save_current_level()
            log("Pista01 actualizada (ciclo dia/noche, asfalto, pasto).")

    EAL.save_directory("/Game/JuegoCarreras", only_if_is_dirty=True, recursive=True)
    log("LISTO")
    _log.close()



try:
    principal()
except Exception:
    log("ERROR: " + traceback.format_exc())
    _log.close()

if os.environ.get("CREAR_BASE_SALIR") == "1":
    unreal.SystemLibrary.quit_editor()
