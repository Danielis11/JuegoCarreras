"""Quita del modelo de Catalunya los objetos que estorban en el carril de boxes: la cuna de llantas de la
entrada, los comisarios de pie sobre el carril, las barreras de plastico y el camion de combustible de la
salida. Esos objetos estan fusionados en las mallas por baldosas (/Game/Catalunya/<categoria>_X_Y), asi que
se borran los poligonos cuyos vertices coinciden con los de cada objeto del FBX (despejar_carril.json,
generado desde catalunya.fbx). Se puede ejecutar mas de una vez: si ya no hay nada que borrar, no cambia nada."""
import json
import os
import unreal

DATOS = os.path.join(unreal.Paths.project_dir(), "Scripts", "despejar_carril.json")
CATEGORIAS = ("muros", "publico", "props")

objetos = json.load(open(DATOS))
claves = set()
caja_min = [1e9] * 3
caja_max = [-1e9] * 3
for verts in objetos.values():
    for v in verts:
        claves.add(tuple(v))
        for k in range(3):
            caja_min[k] = min(caja_min[k], v[k])
            caja_max[k] = max(caja_max[k], v[k])


def coincide(p):
    x, y, z = int(round(p.x)), int(round(p.y)), int(round(p.z))
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                if (x + dx, y + dy, z + dz) in claves:
                    return True
    return False


rutas = [a for a in unreal.EditorAssetLibrary.list_assets("/Game/Catalunya", recursive=False)
         if os.path.basename(a).split(".")[0].split("_")[0] in CATEGORIAS]
for ruta in rutas:
    sm = unreal.load_asset(ruta)
    if not isinstance(sm, unreal.StaticMesh):
        continue
    b = sm.get_bounds()
    if any(b.origin.to_tuple()[k] + b.box_extent.to_tuple()[k] < caja_min[k] - 5 or
           b.origin.to_tuple()[k] - b.box_extent.to_tuple()[k] > caja_max[k] + 5 for k in range(3)):
        continue
    d = sm.get_static_mesh_description(0)
    borrar = []
    for i in range(d.get_polygon_count()):
        pid = unreal.PolygonID(i)
        vs = d.get_polygon_vertices(pid)
        if len(vs) >= 3 and all(coincide(d.get_vertex_position(v)) for v in vs):
            borrar.append(pid)
    unreal.log("DESPEJAR %s: %d poligonos" % (ruta, len(borrar)))
    if borrar:
        for pid in borrar:
            d.delete_polygon(pid)
        sm.build_from_static_mesh_descriptions([d])
        unreal.EditorAssetLibrary.save_loaded_asset(sm)
unreal.log("DESPEJAR LISTO")
