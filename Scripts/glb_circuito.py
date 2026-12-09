"""Lector de circuitos en .glb (exportados de Sketchfab) para los scripts de conversion y trazado.

leer(ruta) -> (prims, materiales, imagenes)
  prims: lista de dicts {malla, material, V (Nx3 en cm de Unreal), N, UV, I (Mx3)}
         ya con las transformaciones de los nodos aplicadas y en ejes de Unreal (X=gx, Y=gz, Z=gy, x100),
         que es como los coloca el importador glTF de Unreal.
  materiales: lista de dicts del glTF (name, pbrMetallicRoughness, alphaMode...)
  imagenes: lista de (nombre, mime, bytes)
"""
import json
import struct

import numpy as np

COMP = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def _abrir(ruta):
    with open(ruta, "rb") as f:
        datos = f.read()
    magia, _, _ = struct.unpack_from("<III", datos, 0)
    assert magia == 0x46546C67, "no es glb"
    off = 12
    js, binario = None, None
    while off < len(datos):
        largo, tipo = struct.unpack_from("<II", datos, off)
        trozo = datos[off + 8: off + 8 + largo]
        if tipo == 0x4E4F534A:
            js = json.loads(trozo)
        elif tipo == 0x004E4942:
            binario = trozo
        off += 8 + largo
    return js, binario


def _accesor(gl, binario, i):
    a = gl["accessors"][i]
    tipo = COMP[a["componentType"]]
    nc = NCOMP[a["type"]]
    n = a["count"]
    if "bufferView" not in a:
        return np.zeros((n, nc), tipo)
    v = gl["bufferViews"][a["bufferView"]]
    base = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    paso = v.get("byteStride", 0)
    tam = np.dtype(tipo).itemsize * nc
    if paso and paso != tam:
        crudo = np.frombuffer(binario, np.uint8, count=paso * (n - 1) + tam, offset=base)
        filas = np.lib.stride_tricks.as_strided(crudo, shape=(n, tam), strides=(paso, 1))
        arr = np.frombuffer(filas.copy().tobytes(), tipo).reshape(n, nc)
    else:
        arr = np.frombuffer(binario, tipo, count=n * nc, offset=base).reshape(n, nc)
    if a.get("normalized"):
        arr = arr.astype(np.float32) / float(np.iinfo(tipo).max)
    return arr


def _matriz(nodo):
    if "matrix" in nodo:
        return np.array(nodo["matrix"], float).reshape(4, 4).T
    t = np.array(nodo.get("translation", [0, 0, 0]), float)
    q = nodo.get("rotation", [0, 0, 0, 1])
    s = np.array(nodo.get("scale", [1, 1, 1]), float)
    x, y, z, w = q
    r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                  [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                  [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
    m = np.eye(4)
    m[:3, :3] = r * s
    m[:3, 3] = t
    return m


def _uv_transform(uv, info):
    ext = (info or {}).get("extensions", {}).get("KHR_texture_transform")
    if not ext:
        return uv
    off = np.array(ext.get("offset", [0, 0]), float)
    rot = float(ext.get("rotation", 0.0))
    esc = np.array(ext.get("scale", [1, 1]), float)
    c, s = np.cos(rot), np.sin(rot)
    u = uv[:, 0] * esc[0]
    v = uv[:, 1] * esc[1]
    return np.stack([c * u + s * v + off[0], -s * u + c * v + off[1]], 1).astype(np.float32)


def leer(ruta):
    gl, binario = _abrir(ruta)
    mats = gl.get("materials", [])
    prims = []

    def visitar(i, padre):
        nodo = gl["nodes"][i]
        m = padre @ _matriz(nodo)
        if "mesh" in nodo:
            normal_m = np.linalg.inv(m[:3, :3]).T
            for pr in gl["meshes"][nodo["mesh"]]["primitives"]:
                if pr.get("mode", 4) != 4:
                    continue
                at = pr["attributes"]
                v = _accesor(gl, binario, at["POSITION"]).astype(np.float64)
                v = v @ m[:3, :3].T + m[:3, 3]
                n = _accesor(gl, binario, at["NORMAL"]).astype(np.float64) @ normal_m.T if "NORMAL" in at else None
                uv = _accesor(gl, binario, at["TEXCOORD_0"]).astype(np.float32) if "TEXCOORD_0" in at else None
                mid = pr.get("material", -1)
                if uv is not None and mid >= 0:
                    uv = _uv_transform(uv, mats[mid].get("pbrMetallicRoughness", {}).get("baseColorTexture"))
                if "indices" in pr:
                    idx = _accesor(gl, binario, pr["indices"]).reshape(-1).astype(np.int64)
                else:
                    idx = np.arange(len(v))
                idx = idx[: len(idx) // 3 * 3].reshape(-1, 3)
                if np.linalg.det(m[:3, :3]) < 0:
                    idx = idx[:, ::-1]
                ue = np.stack([v[:, 0], v[:, 2], v[:, 1]], 1) * 100.0
                nue = None
                if n is not None:
                    nue = np.stack([n[:, 0], n[:, 2], n[:, 1]], 1)
                    nue /= np.maximum(np.linalg.norm(nue, axis=1, keepdims=True), 1e-9)
                prims.append({"malla": nodo["mesh"], "material": mid, "V": ue, "N": nue, "UV": uv, "I": idx})
        for h in nodo.get("children", []):
            visitar(h, m)

    escena = gl["scenes"][gl.get("scene", 0)]
    for r in escena["nodes"]:
        visitar(r, np.eye(4))

    imagenes = []
    for im in gl.get("images", []):
        if "bufferView" in im:
            v = gl["bufferViews"][im["bufferView"]]
            b = binario[v.get("byteOffset", 0): v.get("byteOffset", 0) + v["byteLength"]]
        else:
            b = b""
        imagenes.append((im.get("name", ""), im.get("mimeType", ""), b))
    return prims, mats, imagenes, gl


def imagen_de(gl, mat, clave="baseColorTexture"):
    """Indice de imagen de la textura base de un material (o None)."""
    t = mat.get("pbrMetallicRoughness", {}).get(clave)
    if not t:
        return None
    return gl["textures"][t["index"]].get("source")


def nombre_material(mats, mid):
    return mats[mid].get("name", "mat%d" % mid) if mid >= 0 else "sin_material"
