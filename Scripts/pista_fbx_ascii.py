"""Lector minimo de FBX ASCII (7.x) exportado por "Monkey Tool": geometria en coordenadas de mundo,
normales y UV por vertice, un material por malla. Lo usa convertir_catalunya.py.

leer(ruta) -> (mallas, materiales)
  mallas: lista de dict(nombre, vertices[N,3], normales[N,3] o None, uv[N,2] o None, indices[M,3], material)
  materiales: dict id -> dict(nombre, textura, blend, doble_cara)
"""
import re

import numpy as np

_RE_OBJ = re.compile(r'^    (Geometry|Model|Material|Texture): (\d+), "(?:\w+)::([^"]*)"')


def _numeros(lineas):
    texto = "".join(lineas).replace("a:", "")
    if not texto.strip():
        return np.zeros(0)
    return np.fromstring(texto, sep=",")


def leer(ruta):
    geos, modelos, mats, texs = {}, {}, {}, {}
    conexiones = []
    actual = None          # (tipo, id)
    campo = None           # nombre del array que se esta leyendo
    buffer = []
    capa_uv = None
    with open(ruta, "r", encoding="utf-8", errors="replace") as f:
        en_conexiones = False
        for linea in f:
            if en_conexiones:
                if linea.startswith("    C:"):
                    p = linea.split(",")
                    conexiones.append((int(p[1]), int(p[2])))
                continue
            if linea.startswith("Connections:"):
                en_conexiones = True
                continue
            m = _RE_OBJ.match(linea)
            if m:
                tipo, ident, nombre = m.group(1), int(m.group(2)), m.group(3)
                actual = (tipo, ident)
                if tipo == "Geometry":
                    geos[ident] = {"nombre": nombre}
                elif tipo == "Model":
                    modelos[ident] = {"nombre": nombre}
                elif tipo == "Material":
                    mats[ident] = {"nombre": nombre, "blend": "opaque", "doble_cara": False, "textura": None}
                elif tipo == "Texture":
                    texs[ident] = {"nombre": nombre}
                capa_uv = None
                continue
            if actual is None:
                continue
            tipo, ident = actual
            s = linea.strip()
            if campo is not None:
                if s.startswith("}"):
                    datos = _numeros(buffer)
                    g = geos[ident]
                    if campo == "Vertices":
                        g["v"] = datos.reshape(-1, 3)
                    elif campo == "PolygonVertexIndex":
                        g["pvi"] = datos.astype(np.int64)
                    elif campo == "Normals":
                        g.setdefault("n", datos.reshape(-1, 3))
                    elif campo == "UV" and capa_uv == 0:
                        g["uv"] = datos.reshape(-1, 2)
                    campo = None
                    buffer = []
                else:
                    buffer.append(s)
                continue
            if tipo == "Geometry":
                if s.startswith("LayerElementUV:"):
                    capa_uv = int(s.split(":")[1].split("{")[0])
                elif s.startswith("LayerElementNormal:") and "ByPolygonVertex" in s:
                    pass
                elif s.startswith("MappingInformationType:"):
                    geos[ident].setdefault("mapeos", []).append(s.split('"')[1])
                for nombre_campo in ("Vertices", "PolygonVertexIndex", "Normals", "UV"):
                    if s.startswith(nombre_campo + ":") and s.endswith("{"):
                        campo = nombre_campo
                        buffer = []
                        break
            elif tipo == "Material":
                if '"NFS_BlendMode"' in s:
                    mats[ident]["blend"] = s.split('"')[-2]
                elif '"NFS_TwoSided"' in s:
                    mats[ident]["doble_cara"] = s.rstrip().endswith("1")
            elif tipo == "Texture":
                if s.startswith("RelativeFilename:"):
                    texs[ident]["archivo"] = s.split('"')[1]

    geo_de_modelo, mat_de_modelo = {}, {}
    for a, b in conexiones:
        if a in geos and b in modelos:
            geo_de_modelo[b] = a
        elif a in mats and b in modelos:
            mat_de_modelo[b] = a
        elif a in texs and b in mats:
            mats[b]["textura"] = texs[a].get("archivo")

    mallas = []
    for mid, gid in geo_de_modelo.items():
        g = geos[gid]
        if "v" not in g or "pvi" not in g:
            continue
        tris = []
        poli = []
        for i in g["pvi"]:
            if i < 0:
                poli.append(-i - 1)
                for k in range(1, len(poli) - 1):
                    tris.append((poli[0], poli[k], poli[k + 1]))
                poli = []
            else:
                poli.append(i)
        if not tris:
            continue
        nv = len(g["v"])
        n = g.get("n")
        uv = g.get("uv")
        mallas.append({
            "nombre": modelos[mid]["nombre"],
            "vertices": g["v"],
            "normales": n if n is not None and len(n) == nv else None,
            "uv": uv if uv is not None and len(uv) == nv else None,
            "indices": np.array(tris, dtype=np.int64),
            "material": mat_de_modelo.get(mid),
        })
    return mallas, mats
