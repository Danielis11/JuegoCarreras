"""Calcula, desde el .glb original de un circuito (circuitos.py), la linea central del asfalto de carrera,
su medio ancho y la linea del carril de boxes, en cm de Unreal. Escribe Importar/<C>_glb/trazado.json
(lo lee carrera_circuito.py) y una vista cenital trazado.png para revisarlo.

- Solo cuenta el asfalto que esta cerca de las lineas blancas de borde: asi ignora los tramos de otras
  configuraciones del circuito y los aparcamientos.
- La linea se sigue en cortes transversales: en cada paso busca el tramo continuo de asfalto que contiene
  el punto previsto y se centra en el (si el tramo es demasiado ancho, por ejemplo donde se junta el carril
  de boxes, no se mueve de lado).
- El carril de boxes es el asfalto que queda fuera de la pista junto a la recta de meta.

uso: python -P trazado_circuito.py <Circuito> <carpeta_proyecto>
"""
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import circuitos  # noqa: E402
import glb_circuito as G  # noqa: E402

PASO = 500.0


def muestras(prims, mids, densidad_m2, rng):
    pts = []
    for p in prims:
        if p["material"] not in mids:
            continue
        V, I = p["V"], p["I"]
        a, b, c = V[I[:, 0]], V[I[:, 1]], V[I[:, 2]]
        cr = np.cross(b - a, c - a)
        area = 0.5 * np.linalg.norm(cr, axis=1) / 1e4
        plano = np.abs(cr[:, 2]) > 0.8 * np.linalg.norm(cr, axis=1)
        n = rng.poisson(area * densidad_m2) * plano
        idx = np.repeat(np.arange(len(I)), n)
        r1 = np.sqrt(rng.random(len(idx)))
        r2 = rng.random(len(idx))
        pts.append((1 - r1)[:, None] * a[idx] + (r1 * (1 - r2))[:, None] * b[idx] + (r1 * r2)[:, None] * c[idx])
    return np.concatenate(pts)


def dentro(pts, poli):
    """Puntos dentro de un poligono (par/impar)."""
    x, y = pts[:, 0], pts[:, 1]
    res = np.zeros(len(pts), bool)
    j = len(poli) - 1
    for i in range(len(poli)):
        xi, yi = poli[i]
        xj, yj = poli[j]
        cruza = ((yi > y) != (yj > y)) & (x < (xj - xi) * (y - yi) / (yj - yi + 1e-9) + xi)
        res ^= cruza
        j = i
    return res


LINEAS = None   # (arbol, puntos) de las lineas de borde; lo pone main()


def corte_lineas(q, d, largo=150.0, alcance=2600.0):
    """Par de lineas de borde (izq, der) que encierra el punto q (o el mas cercano), o None."""
    if LINEAS is None:
        return None
    arbol, pts = LINEAS
    n = np.array([-d[1], d[0]])
    cand = pts[arbol.query_ball_point(q, alcance)]
    if len(cand) < 4:
        return None
    rel = cand[:, :2] - q
    sel = np.abs(rel @ d) < largo
    lat = np.sort(rel[sel] @ n)
    if len(lat) < 4:
        return None
    grupos = np.split(lat, np.nonzero(np.diff(lat) > 150)[0] + 1)
    centros = [float(g.mean()) for g in grupos if len(g) >= 2]
    mejor, mejor_d = None, 1e9
    for i in range(len(centros) - 1):
        izq, der = centros[i], centros[i + 1]
        if not 800 <= der - izq <= 2200:
            continue
        dist = 0.0 if izq <= 0 <= der else min(abs(izq), abs(der))
        if dist < mejor_d:
            mejor, mejor_d = (izq, der), dist
    if mejor is None or mejor_d > 500:
        return None
    return mejor


def corte(arbol, pts, q, d, ancho_max=2600.0, celda=50.0, largo=200.0):
    """Tramo de pista en el corte transversal por q: entre las lineas de borde si las hay; si no, el tramo
    continuo de asfalto. Devuelve (izq, der, z) en cm laterales o None."""
    n = np.array([-d[1], d[0]])
    cand = pts[arbol.query_ball_point(q, ancho_max)]
    if len(cand) == 0:
        return None
    rel = cand[:, :2] - q
    a = rel @ d
    lat = rel @ n
    sel = np.abs(a) < largo
    lat = lat[sel]
    if len(lat) < 5:
        return None
    nb = int(2 * ancho_max / celda)
    h = np.histogram(lat, bins=nb, range=(-ancho_max, ancho_max))[0] > 0
    centro = nb // 2
    if not h[centro]:
        ocupadas = np.nonzero(h)[0]
        k = ocupadas[np.argmin(np.abs(ocupadas - centro))]
        if abs(k - centro) * celda > 400:
            return None
        centro = k
    i = centro
    while i > 0 and (h[i - 1] or (i > 1 and h[i - 2])):
        i -= 1
    j = centro
    while j < nb - 1 and (h[j + 1] or (j < nb - 2 and h[j + 2])):
        j += 1
    izq = -ancho_max + i * celda
    der = -ancho_max + (j + 1) * celda
    z = float(np.median(cand[sel][:, 2]))
    par = corte_lineas(q, d)
    if par is not None and par[0] >= izq - 300 and par[1] <= der + 300:
        return par[0], par[1], z
    return izq, der, z


def seguir(pts, inicio, rumbo, avance=400.0, max_pasos=8000, ancho_normal=2200.0):
    arbol = cKDTree(pts[:, :2])
    p = np.array(inicio, float)
    d = np.array([math.cos(math.radians(rumbo)), math.sin(math.radians(rumbo))])
    r = corte(arbol, pts, p, d)
    if r is None:
        raise RuntimeError("la semilla no esta sobre el asfalto")
    n = np.array([-d[1], d[0]])
    p = p + n * (r[0] + r[1]) / 2
    ref, dref = p.copy(), d.copy()
    camino, anchos, zs = [p.copy()], [(r[1] - r[0]) / 2], [r[2]]
    rumbos = [rumbo]
    recorrido = 0.0
    for _ in range(max_pasos):
        q = p + d * avance
        r = corte(arbol, pts, q, d)
        if r is None:
            # curva muy cerrada: probar girando el rumbo y con pasos mas cortos
            # primero hacia donde ya venia girando (en una horquilla no hay que saltar a otro tramo)
            giro = 0.0
            if len(rumbos) > 8:
                giro = (rumbos[-1] - rumbos[-9] + 180) % 360 - 180
            signo = -1 if giro < 0 else 1
            angulos = [signo * a for a in (12, 25, 40, 55, 70, 85)] + [-signo * a for a in (12, 25, 40, 55, 70, 85)]
            for ang in angulos:
                ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
                d2 = np.array([ca * d[0] - sa * d[1], sa * d[0] + ca * d[1]])
                q = p + d2 * avance * 0.6
                r = corte(arbol, pts, q, d2)
                if r is not None:
                    # no volver por donde ya se ha pasado
                    nuevo_c = q + np.array([-d2[1], d2[0]]) * (r[0] + r[1]) / 2
                    recientes = np.array(camino[-40:-3]) if len(camino) > 5 else np.zeros((0, 2))
                    if len(recientes) and np.min(np.linalg.norm(recientes - nuevo_c, axis=1)) < avance * 1.2:
                        r = None
                        continue
                    d = d2
                    break
        if r is None:
            print("  se pierde el asfalto en", (q / 100).round(1))
            break
        if r[1] - r[0] > ancho_normal:
            # corte demasiado ancho: puede ser el vertice de una horquilla (el corte recto atraviesa la
            # escapatoria); probar rumbos girados y quedarse con el primero que de un ancho normal
            giro = 0.0
            if len(rumbos) > 8:
                giro = (rumbos[-1] - rumbos[-9] + 180) % 360 - 180
            signo = -1 if giro < 0 else 1
            for ang in [signo * a for a in (15, 30, 45, 60, 75)] + [-signo * a for a in (15, 30)]:
                ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
                d2 = np.array([ca * d[0] - sa * d[1], sa * d[0] + ca * d[1]])
                q2 = p + d2 * avance * 0.7
                r2 = corte(arbol, pts, q2, d2)
                if r2 is not None and r2[1] - r2[0] <= ancho_normal and abs((r2[0] + r2[1]) / 2) < 500:
                    nuevo_c = q2 + np.array([-d2[1], d2[0]]) * (r2[0] + r2[1]) / 2
                    recientes = np.array(camino[-40:-3]) if len(camino) > 5 else np.zeros((0, 2))
                    if len(recientes) and np.min(np.linalg.norm(recientes - nuevo_c, axis=1)) < avance * 1.2:
                        continue
                    d, q, r = d2, q2, r2
                    break
        izq, der, z = r
        n = np.array([-d[1], d[0]])
        if der - izq <= ancho_normal:
            c = (izq + der) / 2
            medio = (der - izq) / 2
        else:
            # tramo demasiado ancho (se junta otro asfalto): seguir recto, sin salirse del tramo
            c = float(np.clip(0.0, izq + 600, der - 600))
            medio = anchos[-1]
        nuevo = q + n * c
        delta = nuevo - p
        L = np.linalg.norm(delta)
        nd = 0.5 * d + 0.5 * delta / max(L, 1e-6)
        d = nd / np.linalg.norm(nd)
        recorrido += L
        p = nuevo
        camino.append(p.copy())
        rumbos.append(math.degrees(math.atan2(d[1], d[0])))
        anchos.append(medio)
        zs.append(z)
        if len(camino) == 11:
            ref, dref = p.copy(), d.copy()
        if recorrido > 100000:
            # cierra al cruzar el corte del punto 10 (ya centrado en la pista) en el mismo sentido
            a0 = (camino[-2] - ref) @ dref
            a1 = (p - ref) @ dref
            lat = abs((p - ref) @ np.array([-dref[1], dref[0]]))
            if a0 < 0 <= a1 and lat < 3000:
                break
    camino, anchos, zs = camino[10:], anchos[10:], zs[10:]
    # costura del cierre: el ultimo punto ya ha pasado el primero y puede llegar desplazado de lado (en Spa
    # quedaba un escalon de ~4 m y un hueco justo en la salida). Se quita lo que sobra y el error se reparte
    # poco a poco en los ultimos 40 puntos para que la vuelta empalme sin saltos.
    c0 = camino[0]
    while len(camino) > 50 and (camino[-1] - c0) @ dref > -avance * 0.5:
        camino.pop(); anchos.pop(); zs.pop()
    error = (c0 - dref * avance) - camino[-1]
    M = 40
    for k in range(M):
        camino[-M + k] = camino[-M + k] + error * ((k + 1) / M)
    camino, anchos, zs = quitar_lazos(np.array(camino), np.array(anchos), np.array(zs), avance)
    return camino, anchos, zs, recorrido


def quitar_lazos(c, anchos, zs, avance, ventana=80):
    """Quita los rodeos (entrar en una escapatoria y volver): si el camino vuelve cerca de un punto
    anterior poco despues, se salta lo de en medio."""
    keep = []
    i = 0
    n = len(c)
    while i < n:
        keep.append(i)
        fin = min(n, i + ventana)
        dist = np.linalg.norm(c[i + 4:fin] - c[i], axis=1) if i + 4 < fin else np.array([])
        cerca = np.nonzero(dist < avance * 0.9)[0]
        i = i + 4 + int(cerca[-1]) if len(cerca) else i + 1
    if len(keep) < n:
        print("  rodeos quitados: %d puntos" % (n - len(keep)))
    return c[keep], anchos[keep], zs[keep]


def remuestrear(c, valores, paso):
    c = np.vstack([c, c[:1]])
    valores = [np.append(v, v[0]) for v in valores]
    seg = np.linalg.norm(np.diff(c, axis=0), axis=1)
    acum = np.concatenate([[0], np.cumsum(seg)])
    total = acum[-1]
    s = np.linspace(0, total, int(total // paso), endpoint=False)
    r = np.stack([np.interp(s, acum, c[:, k]) for k in range(2)], 1)
    vs = [np.interp(s, acum, v) for v in valores]
    # suavizado (media movil circular)
    k = 3
    ker = np.ones(2 * k + 1) / (2 * k + 1)

    def suave(x):
        ext = np.concatenate([x[-k:], x, x[:k]])
        return np.convolve(ext, ker, mode="valid")

    r = np.stack([suave(r[:, 0]), suave(r[:, 1])], 1)
    vs = [suave(v) for v in vs]
    return r, vs, total


def main():
    nombre_c, proyecto = sys.argv[1], sys.argv[2]
    cfg = circuitos.CIRCUITOS[nombre_c]
    salida_dir = circuitos.carpeta_datos(proyecto, nombre_c)
    os.makedirs(salida_dir, exist_ok=True)
    prims, mats, _, _ = G.leer(circuitos.ruta_glb(nombre_c))
    rng = np.random.default_rng(1)
    asfalto = muestras(prims, set(cfg["pista"]), 3.0, rng)
    global LINEAS
    if cfg.get("lineas") and not (cfg.get("trazar") and not cfg.get("trazar_zonas")):
        lineas = muestras(prims, set(cfg["lineas"]), 40.0, rng)
        print("puntos asfalto %d, lineas %d" % (len(asfalto), len(lineas)))
        dist, _ = cKDTree(lineas[:, :2]).query(asfalto[:, :2], distance_upper_bound=1300)
        carrera = asfalto[np.isfinite(dist)]
        LINEAS = (cKDTree(lineas[:, :2]), lineas)
    else:
        if cfg.get("lineas"):
            lin_pts = muestras(prims, set(cfg["lineas"]), 40.0, rng)
            LINEAS = (cKDTree(lin_pts[:, :2]), lin_pts)
        # superficie propia de la trazada de carrera (p. ej. una capa de goma encima del asfalto)
        carrera = muestras(prims, set(cfg["trazar"]), 4.0, rng)
        print("puntos asfalto %d, superficie de carrera %d" % (len(asfalto), len(carrera)))
    if cfg.get("trazar_zonas"):
        # en estas zonas manda la superficie de carrera (capa de goma) en vez de las lineas de borde
        capa = muestras(prims, set(cfg["trazar"]), 4.0, rng)
        for zona in cfg["trazar_zonas"]:
            z = np.array(zona, float) * 100
            carrera = np.vstack([carrera[~dentro(carrera[:, :2], z)], capa[dentro(capa[:, :2], z)]])
        print("zonas con capa de carrera: %d puntos" % len(carrera))
    for poli in cfg.get("excluir", []):
        carrera = carrera[~dentro(carrera[:, :2], np.array(poli, float) * 100)]
    semilla = np.array(cfg["semilla"], float) * 100
    # ajustar la semilla al asfalto de carrera mas cercano y el rumbo a la direccion local de la pista
    arbol_c = cKDTree(carrera[:, :2])
    _, k = arbol_c.query(semilla)
    semilla = carrera[k, :2].copy()
    cerca = carrera[arbol_c.query_ball_point(semilla, 3000), :2]
    rumbo = cfg["rumbo"]
    if len(cerca) > 20:
        cov = np.cov((cerca - cerca.mean(0)).T)
        eje = np.linalg.eigh(cov)[1][:, -1]
        dr = np.array([math.cos(math.radians(rumbo)), math.sin(math.radians(rumbo))])
        if eje @ dr < 0:
            eje = -eje
        rumbo = math.degrees(math.atan2(eje[1], eje[0]))
    print("semilla (%.0f, %.0f) m, rumbo %.1f" % (semilla[0] / 100, semilla[1] / 100, rumbo))
    linea, anchos, zs, recorrido = seguir(carrera, semilla, rumbo)
    print("recorrido %.0f m en %d pasos; cierre %.0f cm" % (recorrido / 100, len(linea), np.linalg.norm(linea[-1] - linea[0])))
    lin, (anchos, zs), total = remuestrear(linea, [anchos, zs], PASO)
    if "medio_ancho" in cfg:
        anchos = np.full(len(lin), float(cfg["medio_ancho"]))
    n = len(lin)
    print("linea %d puntos, %.0f m, medio ancho min/med/max %.0f/%.0f/%.0f" % (n, total / 100, anchos.min(), np.median(anchos), anchos.max()))

    # tangentes y normales
    t = np.roll(lin, -1, 0) - np.roll(lin, 1, 0)
    t /= np.linalg.norm(t, axis=1, keepdims=True)
    nor = np.stack([-t[:, 1], t[:, 0]], 1)
    s_lin = np.arange(n) * (total / n)
    # meta: el punto mas cercano a la semilla
    punto_meta = np.array(cfg["meta"], float) * 100 if "meta" in cfg else semilla
    i_meta = int(np.argmin(np.linalg.norm(lin - punto_meta, axis=1)))

    # ---- carril de boxes: asfalto fuera de la pista, a menos de 70 m, cerca de la recta de meta
    arbol_lin = cKDTree(lin)
    dl, il = arbol_lin.query(asfalto[:, :2])
    fuera = dl > anchos[il] + 250
    # distancia por la linea desde la meta (con signo)
    ds = (il - i_meta + n // 2) % n - n // 2
    ds = ds * (total / n)
    rb = cfg.get("boxes", {})
    cand = fuera & (dl < 7000) & (ds > rb.get("desde", -1100) * 100) & (ds < rb.get("hasta", 900) * 100)
    if "lado" in rb:
        lat_all = np.einsum("ij,ij->i", asfalto[:, :2] - lin[il], nor[il])
        cand &= lat_all * rb["lado"] > 0
    pb = asfalto[cand]
    print("puntos candidatos de boxes:", len(pb))
    carril = []
    lado = 0
    if len(pb) > 200:
        # componente conexa mas grande (celdas de 3 m) que toque la zona de la meta
        celdas = {}
        for k, (x, y) in enumerate(np.floor(pb[:, :2] / 300).astype(int)):
            celdas.setdefault((x, y), []).append(k)
        visto, comps = set(), []
        for c0 in celdas:
            if c0 in visto:
                continue
            pila, comp = [c0], []
            visto.add(c0)
            while pila:
                c = pila.pop()
                comp.extend(celdas[c])
                for dx in (-1, 0, 1):
                    for dy in (-1, 0, 1):
                        v = (c[0] + dx, c[1] + dy)
                        if v in celdas and v not in visto:
                            visto.add(v)
                            pila.append(v)
            comps.append(comp)
        comps.sort(key=len, reverse=True)
        print("  componentes:", [len(c) for c in comps[:8]])
        # la componente con mas asfalto a menos de 300 m de la meta
        comp, mejor = None, 150
        for cc in comps[:8]:
            sel = np.array(cc)
            _, ii = arbol_lin.query(pb[sel, :2])
            dsm = ((ii - i_meta + n // 2) % n - n // 2) * (total / n)
            cuenta = int((np.abs(dsm) < 30000).sum())
            print("    comp %d: ds %.0f..%.0f m, centro (%.0f, %.0f) m, cerca de meta %d" % (len(cc), dsm.min() / 100, dsm.max() / 100, pb[sel, 0].mean() / 100, pb[sel, 1].mean() / 100, cuenta))
            if cuenta > mejor:
                comp, mejor = sel, cuenta
        if comp is not None:
            q = pb[comp]
            _, ii = arbol_lin.query(q[:, :2])
            lat = np.einsum("ij,ij->i", q[:, :2] - lin[ii], nor[ii])
            lado = 1 if np.median(lat) > 0 else -1
            dsq = ((ii - i_meta + n // 2) % n - n // 2) * (total / n)
            bins = np.arange(np.floor(dsq.min() / 1000) * 1000, dsq.max() + 1000, 1000)
            print("  componente: %d puntos, ds %.0f..%.0f m, lateral %.0f..%.0f cm" % (len(q), dsq.min() / 100, dsq.max() / 100, lat.min(), lat.max()))
            filas = []
            for b0 in bins:
                m = (dsq >= b0) & (dsq < b0 + 1000) & (lat * lado > 0)
                if m.sum() < 8:
                    continue
                l_med = float(np.median(lat[m]))
                s_c = b0 + 500
                k = int(round(i_meta + s_c / (total / n))) % n
                filas.append((s_c, k, l_med, float(np.median(q[m][:, 2]))))
            # tramo continuo mas largo (huecos de mas de 30 m lo cortan)
            tramos, actual = [], []
            for f in filas:
                if actual and f[0] - actual[-1][0] > 3000:
                    tramos.append(actual)
                    actual = []
                actual.append(f)
            if actual:
                tramos.append(actual)
            tramo = max(tramos, key=len) if tramos else []
            print("  filas %d, tramos %s" % (len(filas), [len(t) for t in tramos]))
            if len(tramo) >= 8:
                lat_s = np.array([f[2] for f in tramo])
                if len(lat_s) > 5:
                    lat_s = np.convolve(np.pad(lat_s, 2, mode="edge"), np.ones(5) / 5, mode="valid")
                pts_c = []
                # entrada: desde la pista, 120 m antes del primer punto del carril
                k0 = tramo[0][1]
                for back in (24, 16, 8):
                    k = (k0 - back) % n
                    frac = (24 - back) / 24.0
                    l = lado * anchos[k] * 0.3 + (lat_s[0] - lado * anchos[k] * 0.3) * frac
                    pts_c.append((lin[k] + nor[k] * l).tolist() + [float(zs[k])])
                for f, l in zip(tramo, lat_s):
                    k = f[1]
                    pts_c.append((lin[k] + nor[k] * l).tolist() + [f[3]])
                k1 = tramo[-1][1]
                for fwd in (8, 16, 24):
                    k = (k1 + fwd) % n
                    frac = 1 - fwd / 24.0
                    l = lado * anchos[k] * 0.3 + (lat_s[-1] - lado * anchos[k] * 0.3) * frac
                    pts_c.append((lin[k] + nor[k] * l).tolist() + [float(zs[k])])
                carril = pts_c
                print("carril de boxes: %d puntos, %.0f m, lado %d, lateral medio %.0f cm" % (
                    len(carril), (tramo[-1][0] - tramo[0][0]) / 100, lado, float(np.median(lat_s))))
    if not carril:
        print("AVISO: no se encontro el carril de boxes")

    res = {"linea": [[round(float(p[0]), 1), round(float(p[1]), 1), round(float(z), 1)] for p, z in zip(lin, zs)],
           "medio_ancho": [round(float(a), 1) for a in anchos],
           "meta": i_meta, "carril_boxes": [[round(v, 1) for v in p] for p in carril], "lado_boxes": lado,
           "vuelta_m": round(total / 100, 1)}
    with open(os.path.join(salida_dir, "trazado.json"), "w") as f:
        json.dump(res, f)

    # vista de control
    todo = np.vstack([asfalto[:, :2], lin])
    lo, hi = todo.min(0) - 3000, todo.max(0) + 3000
    S = 1600
    esc = S / max(hi - lo)
    W, H = int((hi - lo)[0] * esc) + 1, int((hi - lo)[1] * esc) + 1
    im = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)

    def P(x, y):
        return ((x - lo[0]) * esc, H - (y - lo[1]) * esc)

    for x, y in asfalto[::3, :2]:
        d.point(P(x, y), fill=(90, 90, 90))
    for x, y in carrera[::3, :2]:
        d.point(P(x, y), fill=(170, 170, 170))
    d.line([P(*p) for p in lin] + [P(*lin[0])], fill=(255, 60, 60), width=2)
    if carril:
        d.line([P(p[0], p[1]) for p in carril], fill=(0, 220, 255), width=3)
    mx, my = P(*lin[i_meta])
    d.ellipse([mx - 6, my - 6, mx + 6, my + 6], outline=(255, 255, 0), width=2)
    im.save(os.path.join(salida_dir, "trazado.png"))


if __name__ == "__main__":
    main()
