# Muros del Drift Track (muros invisibles "Collidior", vallas y guardarrailes): colision de doble cara.
import os, unreal
EAL = unreal.EditorAssetLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "muros_drift.log"), "w", encoding="utf-8")
for r in EAL.list_assets("/Game/DriftTrack", recursive=True, include_folder=False):
    nombre = r.split(".")[-1]
    if not any(k in nombre for k in ("Collidior", "Fence", "Rails")):
        continue
    m = unreal.load_asset(r)
    if not isinstance(m, unreal.StaticMesh):
        continue
    bs = m.get_editor_property("body_setup")
    bs.set_editor_property("double_sided_geometry", True)
    bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    m.modify(True)
    EAL.save_asset(r.split(".")[0], only_if_is_dirty=False)
    out.write("doble cara: %s\n" % nombre)
out.close()
unreal.SystemLibrary.quit_editor()
