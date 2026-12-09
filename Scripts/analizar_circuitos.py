# Cuenta mallas, triangulos, secciones (llamadas de dibujo) y Nanite de cada circuito, por categoria.
import os
import unreal

EAL = unreal.EditorAssetLibrary
AR = unreal.AssetRegistryHelpers.get_asset_registry()
SML = unreal.EditorStaticMeshLibrary
out = open(os.path.join(unreal.Paths.project_saved_dir(), "analizar_circuitos.log"), "w", encoding="utf-8")
for ruta in ("/Game/Circuitos/Spa", "/Game/Circuitos/Monza", "/Game/Circuitos/Sepang", "/Game/Circuitos/Shanghai", "/Game/Catalunya"):
    tot = {}
    for d in AR.get_assets_by_path(ruta, recursive=True):
        if str(d.asset_class_path.asset_name) != "StaticMesh":
            continue
        m = unreal.load_asset(str(d.package_name))
        cat = str(d.asset_name).split("_")[0]
        t = tot.setdefault(cat, [0, 0, 0, 0, 0])
        t[0] += 1
        t[1] += SML.get_number_verts(m, 0)
        t[2] += m.get_num_sections(0)
        t[3] += 1 if m.get_editor_property("nanite_settings").enabled else 0
        mats = [s.material_interface for s in m.static_materials]
        t[4] += sum(1 for x in mats if x and x.get_blend_mode() != unreal.BlendMode.BLEND_OPAQUE) if mats else 0
    out.write("== %s\n" % ruta)
    for cat, t in sorted(tot.items(), key=lambda x: -x[1][2]):
        out.write("  %-14s mallas=%4d verts=%9d secciones=%5d nanite=%4d mat_no_opacos=%4d\n" % (cat, *t))
    out.flush()
out.write("LISTO\n")
out.close()
