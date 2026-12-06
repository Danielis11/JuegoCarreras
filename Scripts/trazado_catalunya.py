"""Calcula, desde catalunya.fbx, la linea central del asfalto de carrera y la del carril de boxes,
en coordenadas de Unreal (cm, X=gx, Y=gz, Z=gy). Escribe un JSON que lee carrera_catalunya.py.

uso: python -P trazado_catalunya.py catalunya.fbx salida.json
"""
import json
import math
import os
import sys

import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pista_fbx_ascii  # noqa: E402

PASO = 500.0  # cm entre puntos de la linea


def a_ue(v):
    return np.stack([v[:, 0], v[:, 2], v[:, 1]], 1) * 100.0


def muestras(mallas, rng, densidad_m2=2.0):
    pts = []
    for m in mallas:
        v = a_ue(m["vertices"])
        t = v[m["indices"]]
        a, b, c = t[:, 0], t[:, 1], t[:, 2]
        area = 0.5 * np.linalg.norm(np.cross(b - a, c - a), axis=1) / 1e4
        n = np.maximum(1, (area * densidad_m2).astype(int))
        idx = np.repeat(np.arange(len(t)), n)
        r1 = np.sqrt(rng.random(len(idx)))
        r2 = rng.random(len(idx))
        p = (1 - r1)[:, None] * a[idx] + (r1 * (1 - r2))[:, None] * b[idx] + (r1 * r2)[:, None] * c[idx]
        pts.append(p)
    return np.concatenate(pts)


def caminar(pts, inicio, rumbo, max_pasos=3000, cerrar=True, fin=None, radio=900.0, avance=700.0):
    arbol = cKDTree(pts[:, :2])
    p = np.array(inicio, float)
    d = np.array(rumbo, float)
    d /= np.linalg.norm(d)
    # centrar el inicio
    vec = pts[arbol.query_ball_point(p[:2], radio)]
    if len(vec):
        p = vec.mean(0)
    camino = [p.copy()]
    recorrido = 0.0
    for _ in range(max_pasos):
        q = p[:2] + d * avance
        cand = pts[arbol.query_ball_point(q, radio)]
        if len(cand) < 5:
            break
        cand = cand[((cand[:, :2] - p[:2]) @ d) > 200]
        if len(cand) < 5:
            break
        c = cand.mean(0)
        delta = c[:2] - p[:2]
        L = np.linalg.norm(delta)
        nd = 0.35 * d + 0.65 * delta / max(L, 1e-6)
        d = nd / np.linalg.norm(nd)
        recorrido += L
        p = c
        camino.append(p.copy())
        if cerrar and recorrido > 50000 and np.linalg.norm(p[:2] - camino[0][:2]) < avance:
            break
        if fin is not None and np.linalg.norm(p[:2] - np.array(fin[:2])) < 1500:
            break
    return np.array(camino), recorrido


def remuestrear(c, paso, cerrado):
    if cerrado:
        c = np.vstack([c, c[:1]])
    seg = np.linalg.norm(np.diff(c[:, :2], axis=0), axis=1)
    acum = np.concatenate([[0], np.cumsum(seg)])
    total = acum[-1]
    n = int(total // paso)
    s = np.linspace(0, total, n, endpoint=not cerrado)
    r = np.stack([np.interp(s, acum, c[:, k]) for k in range(3)], 1)
    # suavizado ligero (media movil de 5) en XY
    if len(r) > 6:
        k = 2
        if cerrado:
            ext = np.vstack([r[-k:], r, r[:k]])
        else:
            ext = np.vstack([np.repeat(r[:1], k, 0), r, np.repeat(r[-1:], k, 0)])
        sm = np.stack([np.convolve(ext[:, j], np.ones(2 * k + 1) / (2 * k + 1), mode="valid") for j in range(3)], 1)
        r[:, :2] = sm[:, :2]
    return r, total


def medio_ancho(pts, linea, cerrado):
    arbol = cKDTree(pts[:, :2])
    res = []
    for i in range(len(linea)):
        a = linea[i - 1] if (cerrado or i > 0) else linea[i]
        b = linea[(i + 1) % len(linea)] if (cerrado or i < len(linea) - 1) else linea[i]
        t = (b - a)[:2]
        t /= max(np.linalg.norm(t), 1e-6)
        n = np.array([-t[1], t[0]])
        vec = pts[arbol.query_ball_point(linea[i, :2], 2500)]
        rel = vec[:, :2] - linea[i, :2]
        franja = vec[np.abs(rel @ t) < 150]
        lat = (franja[:, :2] - linea[i, :2]) @ n
        res.append(float(np.percentile(np.abs(lat), 97)) if len(lat) > 10 else 600.0)
    return res


def main():
    mallas, mats = pista_fbx_ascii.leer(sys.argv[1])
    rng = np.random.default_rng(1)
    nombre_mat = {k: v["nombre"] for k, v in mats.items()}
    carrera = [m for m in mallas if m["nombre"].startswith("gnd_catalunya_road")]
    boxes = [m for m in mallas if m["nombre"].startswith("gnd_catalunya_track")
             and nombre_mat.get(m["material"], "").startswith("road_common")]
    for m in boxes:
        v = a_ue(m["vertices"])
        print("boxes:", m["nombre"], v.min(0).astype(int), v.max(0).astype(int))

    pts = muestras(carrera, rng)
    # salida: parrilla en la recta principal (y ~ 18300), sentido -X (el semaforo esta en x ~ 15950)
    linea, total = caminar(pts, (30000, 18300, 650), (-1, 0))
    print("recorrido bruto %.0f m, puntos %d, cierre %.0f cm" % (total / 100, len(linea),
                                                                  np.linalg.norm(linea[-1, :2] - linea[0, :2])))
    linea, total = remuestrear(linea, PASO, True)
    ancho = medio_ancho(pts, linea, True)
    print("linea: %d puntos, %.0f m, medio ancho min/med/max %.0f/%.0f/%.0f" % (
        len(linea), total / 100, min(ancho), np.median(ancho), max(ancho)))

    res = {"linea": linea.round(1).tolist(), "medio_ancho": [round(a, 1) for a in ancho]}
    with open(sys.argv[2], "w") as f:
        json.dump(res, f)


if __name__ == "__main__":
    main()
