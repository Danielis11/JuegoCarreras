# Importa el circuito "Drift Track Short" (Nicholas 3D, Fab, gratis con credito) desde Importar/DriftTrack/track.fbx
# a /Game/DriftTrack, con colision exacta (la propia malla) para poder conducir encima.

import os
import unreal

EAL = unreal.EditorAssetLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
DESTINO = "/Game/DriftTrack"
FBX = os.path.join(unreal.Paths.project_dir(), "Importar", "DriftTrack", "track.fbx")

out = open(os.path.join(unreal.Paths.project_saved_dir(), "importar_drift.log"), "w", encoding="utf-8")
def w(s):
    out.write(s + "\n"); out.flush()

if not EAL.does_directory_exist(DESTINO + "/Meshes") or not EAL.list_assets(DESTINO + "/Meshes"):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_textures", True)
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("automated_import_should_detect_type", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", False)
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    sm.set_editor_property("convert_scene", True)
    sm.set_editor_property("transform_vertex_to_absolute", True)
    sm.set_editor_property("remove_degenerates", True)

    t = unreal.AssetImportTask()
    t.set_editor_property("filename", FBX)
    t.set_editor_property("destination_path", DESTINO + "/Meshes")
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    w("Importados: %d objetos" % len(t.get_editor_property("imported_object_paths")))

mallas = [d for d in AR.get_assets_by_path(DESTINO, recursive=True) if str(d.asset_class_path.asset_name) == "StaticMesh"]
w("Mallas: %d" % len(mallas))
for d in mallas:
    m = unreal.load_asset(str(d.package_name))
    bs = m.get_editor_property("body_setup")
    if bs:
        bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    b = m.get_bounds()
    mats = [s.get_editor_property("material_interface").get_name() if s.get_editor_property("material_interface") else None for s in m.get_editor_property("static_materials")]
    w("  %-40s centro=(%.0f,%.0f,%.0f) ext=(%.0f,%.0f,%.0f) tris=%d mats=%s" % (d.asset_name, b.origin.x, b.origin.y, b.origin.z,
      b.box_extent.x, b.box_extent.y, b.box_extent.z, m.get_num_triangles(0), mats))
    EAL.save_loaded_asset(m)
EAL.save_directory(DESTINO, only_if_is_dirty=True, recursive=True)

otros = [d for d in AR.get_assets_by_path(DESTINO, recursive=True) if str(d.asset_class_path.asset_name) != "StaticMesh"]
w("Otros: %d (%s)" % (len(otros), sorted(set(str(d.asset_class_path.asset_name) for d in otros))))

# --- Huesos de los coches (volumen 1 y 2) para ver si son compatibles
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.new_level("/Temp/Untitled_Huesos")
for ruta in ["/Game/VehicleVarietyVol2/Skeletons/SK_Sedan_01a",
             "/Game/VehicleVarietyPack/Skeletons/SK_Hatchback", "/Game/VehicleVarietyPack/Skeletons/SK_Pickup",
             "/Game/VehicleVarietyPack/Skeletons/SK_SportsCar", "/Game/VehicleVarietyPack/Skeletons/SK_SUV",
             "/Game/VehicleVarietyPack/Skeletons/SK_Truck_Box", "/Game/VehicleVarietyPack/Skeletons/SK_Truck_Chassis"]:
    m = unreal.load_asset(ruta)
    if not m:
        w("NO " + ruta); continue
    a = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator())
    c = a.skeletal_mesh_component
    c.set_skeletal_mesh_asset(m)
    huesos = [str(c.get_bone_name(i)) for i in range(c.get_num_bones())]
    b = m.get_bounds()
    mats = [str(s.get_editor_property("material_slot_name")) for s in m.get_editor_property("materials")]
    w("== %s esqueleto=%s fisica=%s" % (ruta, m.get_editor_property("skeleton").get_path_name(), m.get_editor_property("physics_asset").get_name() if m.get_editor_property("physics_asset") else None))
    w("   bounds origin=(%.0f,%.0f,%.0f) ext=(%.0f,%.0f,%.0f)" % (b.origin.x, b.origin.y, b.origin.z, b.box_extent.x, b.box_extent.y, b.box_extent.z))
    w("   huesos=%s" % huesos)
    w("   materiales=%s" % mats)
    for h in huesos:
        if "heel" in h:
            p = c.get_socket_location(h)
            w("     %s en (%.0f,%.0f,%.0f)" % (h, p.x, p.y, p.z))
    eas.destroy_actor(a)

out.close()
unreal.SystemLibrary.quit_editor()
