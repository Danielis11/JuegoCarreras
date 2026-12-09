# Rendimiento de los circuitos de Sketchfab (Spa, Monza, Sepang, Shanghai):
#   - Nanite en las mallas opacas (pista, suelo, muros): cientos de secciones dejan de ser llamadas de dibujo
#     sueltas (en la imagen y en cada cascada de sombras).
#   - Arboles (material con transparencia, lo mas caro): se dejan de dibujar antes y sin sombra lejana.
# Copia de seguridad previa en Saved/Copias. Circuitos en la variable CIRCUITOS (por defecto los cuatro).
import os
import unreal

EAL = unreal.EditorAssetLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
NANITE = ("pista", "suelo", "muros")
CORTE_ARBOLES = 45000.0
out = open(os.path.join(unreal.Paths.project_saved_dir(), "optimizar_circuitos.log"), "w", encoding="utf-8")


def w(s):
    out.write(s + "\n")
    out.flush()


try:
    for C in os.environ.get("CIRCUITOS", "Spa,Monza,Sepang,Shanghai").split(","):
        n = 0
        for d in AR.get_assets_by_path("/Game/Circuitos/" + C, recursive=True):
            if str(d.asset_class_path.asset_name) != "StaticMesh":
                continue
            cat = str(d.asset_name).split("_")[0]
            if cat not in NANITE:
                continue
            m = unreal.load_asset(str(d.package_name))
            mats = [s.material_interface for s in m.static_materials]
            if any(x and x.get_blend_mode() != unreal.BlendMode.BLEND_OPAQUE for x in mats):
                continue
            ns = m.get_editor_property("nanite_settings")
            if ns.enabled:
                continue
            ns.set_editor_property("enabled", True)
            m.set_editor_property("nanite_settings", ns)
            EAL.save_loaded_asset(m, only_if_is_dirty=False)
            n += 1
        w("%s: nanite en %d mallas" % (C, n))

        les.load_level("/Game/JuegoCarreras/Mapas/Circuito_" + C)
        a_n = 0
        for a in eas.get_all_level_actors():
            if not isinstance(a, unreal.StaticMeshActor) or not a.get_actor_label().startswith("arboles"):
                continue
            c = a.static_mesh_component
            c.set_editor_property("ld_max_draw_distance", CORTE_ARBOLES)
            c.set_editor_property("cast_far_shadow", False)
            a_n += 1
        les.save_current_level()
        w("%s: %d grupos de arboles a %.0f m" % (C, a_n, CORTE_ARBOLES / 100))
    w("LISTO")
except Exception:
    import traceback
    w("ERROR " + traceback.format_exc())
out.close()
