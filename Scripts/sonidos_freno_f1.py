"""Efectos sintetizados que completan las grabaciones reales:

- F1_Freno (bucle): rumor de los discos de carbono y del aire frenando, con un leve silbido agudo que cambia.
- F1_Petardeo_1..4: petardeos del escape con el gas levantado a muchas vueltas (rafagas cortas de chasquidos).

uso: python -P Scripts/sonidos_freno_f1.py   (escribe en Importar/Sonidos/Efectos)
"""
import os

import numpy as np
from scipy import signal
from scipy.io import wavfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SALIDA = os.path.join(RAIZ, "Importar", "Sonidos", "Efectos")
SR = 44100
rng = np.random.default_rng(7)


def banda(x, lo, hi, orden=3):
    sos = signal.butter(orden, [lo, hi], "bandpass", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def guardar(nombre, x, pico=0.85):
    x = x / (np.max(np.abs(x)) + 1e-9) * pico
    wavfile.write(os.path.join(SALIDA, nombre + ".wav"), SR, (x * 32767).astype(np.int16))
    print(nombre, "%.2f s" % (len(x) / SR))


def freno(seg=3.0):
    n = int(seg * SR)
    t = np.arange(n) / SR
    rumor = banda(rng.standard_normal(n), 120, 900) * (1 + 0.25 * np.sin(2 * np.pi * 7.3 * t))
    aire = banda(rng.standard_normal(n), 900, 4000) * 0.35
    # silbido de pastillas: tono agudo que deriva un poco, muy bajito
    f = 3100 + 180 * np.sin(2 * np.pi * 0.33 * t) + 60 * np.sin(2 * np.pi * 2.1 * t)
    silbido = np.sin(2 * np.pi * np.cumsum(f) / SR) * (0.08 + 0.05 * np.sin(2 * np.pi * 0.9 * t) ** 2)
    x = rumor / np.std(rumor) + aire / np.std(aire) * 0.35 + silbido * 3
    # bucle sin corte: fundido del final con el principio
    m = int(0.3 * SR)
    r = np.linspace(0, 1, m)
    x[:m] = x[:m] * r + x[-m:] * (1 - r)
    return x[:-m]


def petardeo(golpes):
    n = int(0.5 * SR)
    x = np.zeros(n)
    pos = 0.01
    for _ in range(golpes):
        i = int(pos * SR)
        largo = int(rng.uniform(0.006, 0.02) * SR)
        env = np.exp(-np.arange(largo) / (largo / 4))
        g = rng.standard_normal(largo) * env * rng.uniform(0.4, 1.0)
        # cuerpo grave del escape
        f = rng.uniform(70, 140)
        g += np.sin(2 * np.pi * f * np.arange(largo) / SR) * env * 1.5
        x[i:i + largo] += g
        pos += rng.uniform(0.025, 0.09)
        if pos > 0.45:
            break
    x = banda(x, 60, 5000, 2)
    cola = int(0.03 * SR)
    x[-cola:] *= np.linspace(1, 0, cola)
    return x


if __name__ == "__main__":
    os.makedirs(SALIDA, exist_ok=True)
    guardar("F1_Freno", freno(), 0.7)
    for k, g in enumerate((2, 3, 4, 6)):
        guardar("F1_Petardeo_%d" % (k + 1), petardeo(g), 0.9)
