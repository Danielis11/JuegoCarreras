"""Convierte un circuito .glb de Sketchfab (ver circuitos.py) en un .glb listo para Unreal, como
convertir_catalunya.py:
- Agrupa los triangulos por categoria y baldosas de 250 m (pocas mallas grandes, descartables por distancia).
  Categorias: pista (asfalto de carrera y boxes), suelo (superficies casi planas: hierba, grava, pianos,
  lineas), arboles (vegetacion y materiales con transparencia), muros (el resto: barreras, edificios, gradas).
  importar_circuito.py pone colision en pista, suelo y muros.
- Una primitiva por material; texturas base reducidas (2048 px en el asfalto, 1024 el resto) e incrustadas.
- Escribe materiales.json (material -> textura, color, modo, categoria) para crear las instancias en Unreal.

uso: python -P convertir_glb_circuito.py <Circuito> <carpeta_proyecto>
"""
import io
import json
import os
import re
import struct
import sys
from collections import defaultdict

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import circuitos  # noqa: E402
import glb_circuito as G  # noqa: E402

BALDOSA = 25000.0


def preparar_textura(datos, maximo):
    img = Image.open(io.BytesIO(datos))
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
    if max(img.size) > maximo:
        f = maximo / max(img.size)
        img = img.resize((max(1, int(img.size[0] * f)), max(1, int(img.size[1] * f))), Image.LANCZOS)
    b = io.BytesIO()
    img.save(b, "PNG")
    return b.getvalue(), alfa


def main():
    nombre_c, proyecto = sys.argv[1], sys.argv[2]
    cfg = circuitos.CIRCUITOS[nombre_c]
    salida_dir = circuitos.carpeta_datos(proyecto, nombre_c)
    os.makedirs(salida_dir, exist_ok=True)
    prims, mats, imagenes, gl_in = G.leer(circuitos.ruta_glb(nombre_c))
    pista = set(cfg["pista"])
    veg = re.compile(cfg.get("vegetacion", r"tree"), re.I)

    # superficie plana / total por material
    plana, total = defaultdict(float), defaultdict(float)
    for p in prims:
        V, I = p["V"], p["I"]
        cr = np.cross(V[I[:, 1]] - V[I[:, 0]], V[I[:, 2]] - V[I[:, 0]])
        ar = np.linalg.norm(cr, axis=1)
        total[p["material"]] += ar.sum()
        plana[p["material"]] += (ar * (np.abs(cr[:, 2]) > 0.9 * ar)).sum()

    def categoria(mid):
        if mid in pista:
            return "pista"
        m = mats[mid] if mid >= 0 else {}
        nombre = m.get("name", "")
        if m.get("alphaMode") in ("MASK", "BLEND") or veg.search(nombre):
            return "arboles"
        if total[mid] > 0 and plana[mid] / total[mid] > 0.6:
            return "suelo"
        return "muros"

    gl = {"asset": {"version": "2.0", "generator": "convertir_glb_circuito.py"},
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

    indice_mat, indice_img, info_mats = {}, {}, {}

    def material(mid):
        if mid in indice_mat:
            return indice_mat[mid]
        m_in = mats[mid] if mid >= 0 else {"name": "sin_material"}
        base = re.sub(r"[^A-Za-z0-9_]", "_", m_in.get("name", "mat")).strip("_") or "mat"
        nombre = "%s_%d_%s" % (nombre_c, max(mid, 0), base)
        pbr = m_in.get("pbrMetallicRoughness", {})
        m = {"name": nombre, "pbrMetallicRoughness": {"metallicFactor": 0.0, "roughnessFactor": 0.85}}
        color = pbr.get("baseColorFactor")
        ii = G.imagen_de(gl_in, m_in) if mid >= 0 else None
        alfa = False
        tex_nombre = None
        if ii is not None and imagenes[ii][2]:
            if ii not in indice_img:
                png, a = preparar_textura(imagenes[ii][2], 2048 if mid in pista else 1024)
                gl["images"].append({"bufferView": vista(png), "mimeType": "image/png", "name": "T_%s_%d" % (nombre_c, ii)})
                gl["textures"].append({"source": len(gl["images"]) - 1, "sampler": 0})
                indice_img[ii] = (len(gl["textures"]) - 1, a)
            t, alfa = indice_img[ii]
            m["pbrMetallicRoughness"]["baseColorTexture"] = {"index": t}
            tex_nombre = "T_%s_%d" % (nombre_c, ii)
        if color:
            m["pbrMetallicRoughness"]["baseColorFactor"] = color
        modo_in = m_in.get("alphaMode", "OPAQUE")
        if modo_in == "BLEND" and not alfa:
            m["alphaMode"] = "BLEND"
            modo = "cristal"
        elif modo_in == "MASK" or alfa:
            m["alphaMode"] = "MASK"
            m["alphaCutoff"] = 0.5
            modo = "mascara"
        else:
            modo = "doble" if m_in.get("doubleSided") else "opaco"
        if m_in.get("doubleSided") or modo == "mascara":
            m["doubleSided"] = True
        gl["materials"].append(m)
        indice_mat[mid] = len(gl["materials"]) - 1
        info_mats[nombre] = {"textura": tex_nombre, "color": color, "modo": modo, "categoria": categoria(mid)}
        return indice_mat[mid]

    grupos = defaultdict(lambda: defaultdict(list))
    for p in prims:
        cat = categoria(p["material"])
        V = p["V"]
        cen = V[p["I"]].mean(1)
        bx = np.floor(cen[:, 0] / BALDOSA).astype(int)
        by = np.floor(cen[:, 1] / BALDOSA).astype(int)
        for clave in set(zip(bx.tolist(), by.tolist())):
            sel = (bx == clave[0]) & (by == clave[1])
            grupos[(cat,) + clave][p["material"]].append((p, sel))

    resumen = defaultdict(int)
    for (cat, bx, by), por_mat in sorted(grupos.items()):
        prims_out = []
        for mid, lista in por_mat.items():
            Vs, Ns, UVs, Is = [], [], [], []
            base = 0
            for p, sel in lista:
                I = p["I"][sel]
                usados, inv = np.unique(I.reshape(-1), return_inverse=True)
                V = p["V"][usados]
                Vs.append(V)
                Ns.append(p["N"][usados] if p["N"] is not None else np.tile([0.0, 0.0, 1.0], (len(V), 1)))
                UVs.append(p["UV"][usados] if p["UV"] is not None else np.zeros((len(V), 2), np.float32))
                Is.append(inv.reshape(-1, 3) + base)
                base += len(V)
            V = np.concatenate(Vs)
            # de vuelta a ejes y metros del glTF (Unreal vuelve a convertir al importar)
            Vg = (np.stack([V[:, 0], V[:, 2], V[:, 1]], 1) / 100.0).astype(np.float32)
            N = np.concatenate(Ns)
            Ng = np.stack([N[:, 0], N[:, 2], N[:, 1]], 1).astype(np.float32)
            UV = np.concatenate(UVs).astype(np.float32)
            I = np.concatenate(Is).astype(np.uint32)
            prims_out.append({"attributes": {"POSITION": accesor(Vg, "VEC3", 5126, 34962, True),
                                             "NORMAL": accesor(Ng, "VEC3", 5126, 34962),
                                             "TEXCOORD_0": accesor(UV, "VEC2", 5126, 34962)},
                              "indices": accesor(I.reshape(-1).copy(), "SCALAR", 5125, 34963),
                              "material": material(mid)})
            resumen[cat] += len(I)
        nombre = "%s_%d_%d" % (cat, bx + 50, by + 50)
        gl["meshes"].append({"name": nombre, "primitives": prims_out})
        gl["nodes"].append({"name": nombre, "mesh": len(gl["meshes"]) - 1})
        gl["scenes"][0]["nodes"].append(len(gl["nodes"]) - 1)

    while len(binario) % 4:
        binario.append(0)
    gl["buffers"].append({"byteLength": len(binario)})
    js = json.dumps(gl, separators=(",", ":")).encode()
    while len(js) % 4:
        js += b" "
    salida = os.path.join(salida_dir, nombre_c.lower() + ".glb")
    with open(salida, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(binario)))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(binario), 0x004E4942))
        f.write(binario)
    with open(os.path.join(salida_dir, "materiales.json"), "w") as f:
        json.dump(info_mats, f, indent=0)
    print(nombre_c, "mallas:", len(gl["meshes"]), "materiales:", len(gl["materials"]), "texturas:", len(gl["images"]))
    for k, v in sorted(resumen.items()):
        print("  %-8s %8d triangulos" % (k, v))
    print("tamano MB: %.1f" % (os.path.getsize(salida) / 1e6))


if __name__ == "__main__":
    main()
