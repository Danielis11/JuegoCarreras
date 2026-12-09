# Ajusta la exposicion automatica de los mapas de circuito importados (Monza, Spa, Sepang, Shanghai):
# con un minimo bajo la camara se aclaraba mucho de noche y el asfalto bajo los focos salia blanco.
# Variable de entorno CIRCUITOS=Sepang,Spa (por defecto, todos).
import os
import unreal

MIN = float(os.environ.get("EXPOSICION_MIN", "-1.0"))
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
out = open(os.path.join(unreal.Paths.project_saved_dir(), "exposicion_circuitos.log"), "w", encoding="utf-8")
lista = [c for c in os.environ.get("CIRCUITOS", "Monza,Spa,Sepang,Shanghai").split(",") if c]
for c in lista:
    mapa = "/Game/JuegoCarreras/Mapas/Circuito_%s" % c
    if not unreal.EditorAssetLibrary.does_asset_exist(mapa):
        out.write("%s: no existe\n" % c)
        continue
    les.load_level(mapa)
    n = 0
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.PostProcessVolume) and a.get_actor_label() == "PostProceso":
            aj = a.get_editor_property("settings")
            aj.set_editor_property("override_auto_exposure_min_brightness", True)
            aj.set_editor_property("auto_exposure_min_brightness", MIN)
            a.set_editor_property("settings", aj)
            n += 1
    les.save_current_level()
    out.write("%s: %d volumenes\n" % (c, n))
out.write("LISTO\n")
out.close()
