"""Saca de las grabaciones reales de F1 (Importar/Sonidos/F1/wav: Goodwood, Wikimedia Commons, autor Edvvc,
CC BY-SA 3.0, ver README) sonidos sueltos para el coche:

- F1_Cambio_1..N: subidas de marcha (corte de encendido: el tono cae de golpe con el gas a fondo).
- F1_Reduccion_1..N: reducciones con golpe de gas (el tono sube de golpe mientras el coche frena).
- F1_Motor_Retencion: bucle del motor con el gas levantado (petardeo y escape apagado), afinado a un tono
  fijo para mezclarlo como una capa mas segun las rpm.
- F1_Motor_<Coche>_Bajo/Medio/Alto: juegos de bucles de otros coches de las grabaciones, para que no
  todos los coches suenen igual.

Para encontrar los momentos se sigue la frecuencia de encendido del motor (armonico principal) en el
espectrograma. Los bucles se "aplanan": se remuestrea cada trozo con la velocidad variable que deja el tono
constante (como si el motor girase siempre a las mismas rpm) y se funde el final con el principio.

uso: python -P Scripts/sonidos_reales_f1.py
"""
import os

import numpy as np
from scipy import signal
from scipy.io import wavfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENTRADA = os.path.join(RAIZ, "Importar", "Sonidos", "F1", "wav")
SALIDA = os.path.join(RAIZ, "Importar", "Sonidos", "F1", "loops")
SR = 44100
HOP = 256


def leer(nombre):
    sr, d = wavfile.read(os.path.join(ENTRADA, nombre))
    d = d.astype(np.float64)
    if d.ndim > 1:
        d = d.mean(1)
    if sr != SR:
        d = signal.resample_poly(d, SR, sr)
    return d / (np.max(np.abs(d)) + 1e-9)


def seguir_tono(x, fmin=120.0, fmax=1400.0):
    """Frecuencia fundamental del motor por trama (producto armonico) y volumen (dB)."""
    f, t, Z = signal.stft(x, SR, nperseg=4096, noverlap=4096 - HOP)
    S = np.abs(Z)
    sel = (f >= fmin / 2) & (f <= fmax * 3)
    S = S[sel]
    f = f[sel]
    logS = np.log(S + 1e-6)
    cand = np.nonzero((f >= fmin) & (f <= fmax))[0]
    hps = np.zeros((len(cand), S.shape[1]))
    for k, i in enumerate(cand):
        tot = logS[i]
        for h in (2, 3):
            j = np.searchsorted(f, f[i] * h)
            if j < len(f):
                tot = tot + logS[j]
        hps[k] = tot
    f0 = f[cand[np.argmax(hps, 0)]]
    # suavizado de mediana para quitar saltos de octava sueltos
    f0 = signal.medfilt(f0, 9)
    vol = 20 * np.log10(np.sqrt((S ** 2).mean(0)) + 1e-9)
    return t, f0, vol


def guardar(nombre, x, pico=0.85):
    x = x - x.mean()
    x = x / (np.max(np.abs(x)) + 1e-9) * pico
    wavfile.write(os.path.join(SALIDA, nombre + ".wav"), SR, (x * 32767).astype(np.int16))
    print("  %s %.2f s" % (nombre, len(x) / SR))


def fundido(x, ms=8):
    k = int(SR * ms / 1000)
    x = x.copy()
    x[:k] *= np.linspace(0, 1, k)
    x[-k * 4:] *= np.linspace(1, 0, k * 4)
    return x


def aplanar(x, t, f0, i0, i1, f_obj):
    """Trozo [i0, i1) de tramas remuestreado para que el tono quede en f_obj."""
    a, b = int(t[i0] * SR), int(t[i1] * SR)
    trozo = x[a:b]
    tt = (np.arange(len(trozo)) + a) / SR
    fi = np.interp(tt, t, f0)
    # velocidad de lectura: f_obj / f(t). Posicion acumulada en la entrada por cada muestra de salida
    pos, sal = 0.0, []
    vel = f_obj / np.maximum(fi, 1.0)
    while pos < len(trozo) - 2:
        sal.append(pos)
        pos += 1.0 / vel[int(pos)]
    sal = np.array(sal)
    return np.interp(sal, np.arange(len(trozo)), trozo)


def bucle(x, fundido_s=0.12):
    f = int(SR * fundido_s)
    if len(x) < 3 * f:
        return x
    r = np.linspace(0, 1, f)
    y = x[f:].copy()
    y[-f:] = y[-f:] * (1 - r) + x[:f] * r
    return y


def eventos(t, f0, vol, sube):
    """Indices de tramas donde el tono cae (subida de marcha) o sube (reduccion) de golpe."""
    paso = int(0.07 * SR / HOP)
    res = []
    i = paso
    umbral_vol = np.percentile(vol, 55)
    while i < len(f0) - paso:
        a, b = f0[i - paso], f0[i + paso]
        r = b / max(a, 1.0)
        estable_antes = np.std(f0[max(0, i - 3 * paso):i - paso]) < 0.08 * a
        if vol[i] > umbral_vol and estable_antes and ((not sube and 0.62 < r < 0.86) or (sube and 1.12 < r < 1.6)):
            res.append(i)
            i += 4 * paso
        else:
            i += 1
    return res


def suave(f0, n=31):
    """Media movil (~0,18 s): el tono sale en escalones de 10 Hz y sin suavizar la pendiente es casi siempre 0."""
    return np.convolve(np.pad(f0, n // 2, mode="edge"), np.ones(n) / n, mode="valid")


def main():
    os.makedirs(SALIDA, exist_ok=True)
    grabaciones = ["RB1_2005.wav", "BGP001_2009.wav", "MP4-23_2008.wav", "STR1_2006.wav"]
    cambios, reducciones, retencion = [], [], []
    datos = {}
    for g in grabaciones:
        x = leer(g)
        t, f0, vol = seguir_tono(x)
        datos[g] = (x, t, f0, vol)
        up = eventos(t, f0, vol, False)
        down = eventos(t, f0, vol, True)
        print(g, "%.1f s, tono %.0f..%.0f Hz, subidas %d, reducciones %d" % (len(x) / SR, np.percentile(f0, 5), np.percentile(f0, 95), len(up), len(down)))
        for i in up:
            a = int((t[i] - 0.10) * SR)
            cambios.append((vol[i], g, fundido(x[a:a + int(0.42 * SR)])))
        for i in down:
            a = int((t[i] - 0.12) * SR)
            reducciones.append((vol[i], g, fundido(x[a:a + int(0.45 * SR)])))
        # retencion: tramos de >0.6 s con el tono bajando poco a poco y volumen por debajo de la media
        d = np.gradient(suave(f0)) / np.maximum(f0, 1)
        baja = (d < -0.00015) & (d > -0.02) & (vol < np.percentile(vol, 70)) & (vol > np.percentile(vol, 20))
        i = 0
        while i < len(baja):
            if baja[i]:
                j = i
                while j < len(baja) and baja[j]:
                    j += 1
                if (t[min(j, len(t) - 1)] - t[i]) > 0.45:
                    retencion.append((t[j - 1] - t[i], g, i, j - 1))
                i = j
            else:
                i += 1

    cambios.sort(key=lambda c: -c[0])
    reducciones.sort(key=lambda c: -c[0])
    for k, (_, g, s) in enumerate(cambios[:5]):
        guardar("F1_Cambio_%d" % (k + 1), s, 0.8)
    for k, (_, g, s) in enumerate(reducciones[:5]):
        guardar("F1_Reduccion_%d" % (k + 1), s, 0.8)

    # retencion: une los tramos mas largos, aplanados al tono del bucle medio (9.200 rpm)
    retencion.sort(key=lambda r: -r[0])
    trozos = []
    for dur, g, i0, i1 in retencion[:6]:
        x, t, f0, vol = datos[g]
        trozos.append(aplanar(x, t, f0, i0, i1, 549.0))
    if trozos:
        r = trozos[0]
        for tr in trozos[1:]:
            f = int(0.05 * SR)
            rr = np.linspace(0, 1, f)
            r = np.concatenate([r[:-f], r[-f:] * (1 - rr) + tr[:f] * rr, tr[f:]])
        guardar("F1_Motor_Retencion", bucle(r), 0.8)
        print("  retencion: %d tramos, %.1f s antes de aplanar" % (len(trozos), sum(d for d, *_ in retencion[:6])))

    # juegos de bucles de otros coches: tramos acelerando (el tono sube) aplanados a tres tonos
    for g, nombre in (("STR1_2006.wav", "V10"), ("MP4-23_2008.wav", "V8B")):
        x, t, f0, vol = datos[g]
        d = np.gradient(suave(f0)) / np.maximum(f0, 1)
        sube = (d > 0.0001) & (d < 0.02) & (vol > np.percentile(vol, 50))
        tramos = []
        i = 0
        while i < len(sube):
            if sube[i]:
                j = i
                while j < len(sube) and sube[j]:
                    j += 1
                if t[min(j, len(t) - 1)] - t[i] > 0.3:
                    tramos.append((i, j - 1))
                i = j
            else:
                i += 1
        if not tramos:
            print("  %s: sin tramos acelerando" % g)
            continue
        for capa, f_obj in (("Bajo", 370.0), ("Medio", 549.0), ("Alto", 716.0)):   # mismos tonos que los bucles originales (6.200, 9.200 y 12.000 rpm)
            partes = [aplanar(x, t, f0, a, b, f_obj) for a, b in tramos[:8]]
            r = np.concatenate(partes)
            guardar("F1_Motor_%s_%s" % (nombre, capa), bucle(r), 0.8)
    print("LISTO ->", SALIDA)


if __name__ == "__main__":
    main()
