"""Convierte catalunya.fbx (FBX ASCII que Blender no abre) en un solo .glb listo para Unreal.

- Agrupa las ~3600 mallas por categoria (pista, terreno, muros, edificios, props, publico, arboles)
  y por baldosas de 250 m: pocas mallas grandes = pocas llamadas de dibujo, y cada baldosa
  se puede descartar por distancia/oclusion.
- Una primitiva por material dentro de cada malla. Texturas PNG incrustadas (reducidas a 1024 px max.).
- Las texturas con transparencia real se marcan MASK (hojas, rejas) y a doble cara.
- Reduce los arboles al porcentaje indicado (rendimiento).
El nombre de cada malla empieza por su categoria; importar_catalunya.py usa ese prefijo
para poner colision solo en pista, terreno, muros y edificios.

uso: python -I convertir_catalunya.py catalunya.fbx salida.glb [porcentaje_arboles]
"""
import io
import json
import os
import re
import struct
import sys
import zlib
from collections import defaultdict

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pista_fbx_ascii  # noqa: E402

BALDOSA = 250.0
TEX_MAX = 1024

REGLAS = [
    ("pista", r"^(gnd_catalunya_track|gnd_catalunya_road)"),
    ("lineas", r"^overlay_"),
    ("terreno", r"^gnd_"),
    ("muros", r"^fence_"),
    ("edificios", r"^arc_"),
    ("arboles", r"^(org_|billboarded_org_)"),
    ("publico", r"^crowd_"),
    ("props", r"."),
]


def categoria(nombre):
    for cat, patron in REGLAS:
        if re.match(patron, nombre):
            return cat
    return "props"


def conservar_arbol(nombre, porcentaje):
    h = zlib.crc32(nombre.encode()) % 100
    return h < porcentaje


def preparar_textura(ruta):
    """Devuelve (bytes_png, tiene_alfa_recortado)."""
    img = Image.open(ruta)
    img.load()
    alfa = False
    if img.mode in ("RGBA", "LA", "P"):
        img = img.convert("RGBA")
        a = np.asarray(img)[:, :, 3]
        alfa = (a < 128).mean() > 0.02
        if not alfa:
            img = img.convert("RGB")
    else:
        img = img.convert("RGB")
    if max(img.size) > TEX_MAX:
        f = TEX_MAX / max(img.size)
        img = img.resize((max(1, int(img.size[0] * f)), max(1, int(img.size[1] * f))), Image.LANCZOS)
    b = io.BytesIO()
    img.save(b, "PNG", optimize=False)
    return b.getvalue(), alfa


def main():
    ruta_fbx, salida = sys.argv[1], sys.argv[2]
    pct_arboles = int(sys.argv[3]) if len(sys.argv) > 3 else 45
    carpeta = os.path.dirname(os.path.abspath(ruta_fbx))
    mallas, mats = pista_fbx_ascii.leer(ruta_fbx)

    # (categoria, baldosa) -> material -> lista de mallas
    grupos = defaultdict(lambda: defaultdict(list))
    quitados = 0
    for m in mallas:
        cat = categoria(m["nombre"])
        if cat == "arboles" and not conservar_arbol(m["nombre"], pct_arboles):
            quitados += 1
            continue
        c = m["vertices"].mean(0)
        clave = (cat, int(np.floor(c[0] / BALDOSA)), int(np.floor(c[2] / BALDOSA)))
        grupos[clave][m["material"]].append(m)

    gl = {"asset": {"version": "2.0", "generator": "convertir_catalunya.py"},
          "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [],
          "materials": [], "textures": [], "images": [], "samplers": [{"wrapS": 10497, "wrapT": 10497}],
          "accessors": [], "bufferViews": [], "buffers": []}
    binario = bytearray()

    def vista(datos, destino=None):
        while len(binario) % 4:
            binario.append(0)
        off = len(binario)
        binario.extend(datos)
        v = {"buffer": 0, "byteOffset": off, "byteLength": len(datos)}
        if destino:
            v["target"] = destino
        gl["bufferViews"].append(v)
        return len(gl["bufferViews"]) - 1

    def accesor(arr, tipo, comp, destino, minmax=False):
        a = {"bufferView": vista(arr.tobytes(), destino), "componentType": comp,
             "count": int(arr.shape[0]), "type": tipo}
        if minmax:
            a["min"] = arr.min(0).tolist()
            a["max"] = arr.max(0).tolist()
        gl["accessors"].append(a)
        return len(gl["accessors"]) - 1

    indice_mat = {}

    def material(mid):
        if mid in indice_mat:
            return indice_mat[mid]
        info = mats.get(mid, {"nombre": "sin_material", "textura": None, "blend": "opaque", "doble_cara": False})
        nombre = re.sub(r"[^A-Za-z0-9_]", "_", info["nombre"]).strip("_") or "mat"
        m = {"name": nombre, "pbrMetallicRoughness": {"metallicFactor": 0.0, "roughnessFactor": 0.85}}
        ruta = os.path.join(carpeta, os.path.basename(info["textura"] or ""))
        alfa = False
        if info["textura"] and os.path.isfile(ruta):
            png, alfa = preparar_textura(ruta)
            gl["images"].append({"bufferView": vista(png), "mimeType": "image/png",
                                 "name": os.path.basename(ruta).split(".")[0]})
            gl["textures"].append({"source": len(gl["images"]) - 1, "sampler": 0})
            m["pbrMetallicRoughness"]["baseColorTexture"] = {"index": len(gl["textures"]) - 1}
        if info["blend"] == "alpha":
            m["alphaMode"] = "BLEND"
            m["pbrMetallicRoughness"]["baseColorFactor"] = [1, 1, 1, 0.5]
            m["pbrMetallicRoughness"]["roughnessFactor"] = 0.1
        elif alfa:
            m["alphaMode"] = "MASK"
            m["alphaCutoff"] = 0.5
        if info["doble_cara"] or alfa:
            m["doubleSided"] = True
        gl["materials"].append(m)
        indice_mat[mid] = len(gl["materials"]) - 1
        return indice_mat[mid]

    resumen = defaultdict(int)
    for (cat, bx, bz), por_mat in sorted(grupos.items()):
        prims = []
        for mid, lista in por_mat.items():
            V, N, UV, I = [], [], [], []
            base = 0
            for m in lista:
                V.append(m["vertices"])
                N.append(m["normales"] if m["normales"] is not None else np.tile([0.0, 1.0, 0.0], (len(m["vertices"]), 1)))
                UV.append(m["uv"] if m["uv"] is not None else np.zeros((len(m["vertices"]), 2)))
                I.append(m["indices"] + base)
                base += len(m["vertices"])
            V = np.concatenate(V).astype(np.float32)
            N = np.concatenate(N).astype(np.float32)
            largo = np.linalg.norm(N, axis=1, keepdims=True)
            N = np.where(largo > 1e-6, N / np.maximum(largo, 1e-6), [0, 1, 0]).astype(np.float32)
            UV = np.concatenate(UV).astype(np.float32)
            UV[:, 1] = 1.0 - UV[:, 1]
            I = np.concatenate(I).astype(np.uint32).reshape(-1)
            prims.append({"attributes": {"POSITION": accesor(V, "VEC3", 5126, 34962, True),
                                         "NORMAL": accesor(N, "VEC3", 5126, 34962),
                                         "TEXCOORD_0": accesor(UV, "VEC2", 5126, 34962)},
                          "indices": accesor(I, "SCALAR", 5125, 34963),
                          "material": material(mid)})
            resumen[cat] += len(I) // 3
        nombre = "%s_%d_%d" % (cat, bx + 10, bz + 10)
        gl["meshes"].append({"name": nombre, "primitives": prims})
        gl["nodes"].append({"name": nombre, "mesh": len(gl["meshes"]) - 1})
        gl["scenes"][0]["nodes"].append(len(gl["nodes"]) - 1)

    while len(binario) % 4:
        binario.append(0)
    gl["buffers"].append({"byteLength": len(binario)})
    js = json.dumps(gl, separators=(",", ":")).encode()
    while len(js) % 4:
        js += b" "
    with open(salida, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(binario)))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(binario), 0x004E4942))
        f.write(binario)
    # material -> textura, para texturas_catalunya.py (asigna la textura a cada instancia de material)
    mapa = {}
    for m in gl["materials"]:
        t = m["pbrMetallicRoughness"].get("baseColorTexture")
        mapa[m["name"]] = {"textura": gl["images"][gl["textures"][t["index"]]["source"]]["name"] if t else None,
                           "color": m["pbrMetallicRoughness"].get("baseColorFactor")}
    with open(os.path.join(os.path.dirname(salida), "texturas.json"), "w") as f:
        json.dump(mapa, f, indent=0)
    print("mallas:", len(gl["meshes"]), "materiales:", len(gl["materials"]), "arboles quitados:", quitados)
    for k, v in sorted(resumen.items()):
        print("  %-10s %7d triangulos" % (k, v))
    print("MASK:", [m["name"] for m in gl["materials"] if m.get("alphaMode") == "MASK"])
    print("tamano MB: %.1f" % (os.path.getsize(salida) / 1e6))


if __name__ == "__main__":
    main()
