# Genera los efectos de sonido del juego (sintetizados aqui mismo, sin grabaciones de terceros) en
# Importar/Sonidos/Efectos/*.wav. Los mensajes de radio salen de la voz del sistema (Windows SAPI)
# pasada por un filtro de radio. Despues: Scripts/importar_sonidos.py los mete en /Game/JuegoCarreras/Audio.
#   python Scripts/generar_sonidos.py
import os, subprocess, tempfile
import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 44100
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SALIDA = os.path.join(RAIZ, "Importar", "Sonidos", "Efectos")
os.makedirs(SALIDA, exist_ok=True)
rng = np.random.default_rng(7)


def t(seg):
    return np.arange(int(SR * seg)) / SR


def banda(x, lo, hi, orden=4):
    sos = signal.butter(orden, [lo, hi], btype="band", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def paso_bajo(x, fc, orden=4):
    return signal.sosfilt(signal.butter(orden, fc, btype="low", fs=SR, output="sos"), x)


def paso_alto(x, fc, orden=2):
    return signal.sosfilt(signal.butter(orden, fc, btype="high", fs=SR, output="sos"), x)


def ruido_suave(n, fc):
    """Curva aleatoria lenta (para modular)."""
    return paso_bajo(rng.standard_normal(n), fc, 2)


def bucle(x, fundido=0.25):
    """Hace un bucle sin salto: el final se funde con el principio."""
    f = int(SR * fundido)
    rampa = np.linspace(0, 1, f)
    y = x[f:].copy()
    y[-f:] = y[-f:] * (1 - rampa) + x[:f] * rampa
    return y


def guardar(nombre, x, pico=0.85):
    x = x / (np.max(np.abs(x)) + 1e-9) * pico
    wavfile.write(os.path.join(SALIDA, nombre + ".wav"), SR, (x * 32767).astype(np.int16))
    print(nombre, "%.2f s" % (len(x) / SR))


# ---- chirrido de neumaticos (bucle): banda de ruido aguda + chillido tonal que tiembla
n = t(3.25)
tono = 1050 + 120 * ruido_suave(len(n), 3) / 0.05
fase = 2 * np.pi * np.cumsum(tono) / SR
chillido = sum(np.sin(fase * k) / k for k in (1, 2, 3, 4)) * (0.6 + 0.4 * np.abs(ruido_suave(len(n), 6)) / 0.05)
rasgado = banda(rng.standard_normal(len(n)), 1400, 5200) * 2.5
x = chillido * 0.5 + rasgado
x *= 0.75 + 0.25 * np.sin(2 * np.pi * 11 * n + 2 * np.sin(2 * np.pi * 0.7 * n))
guardar("F1_Derrape", bucle(x))

# ---- piano (bucle): golpes secos y graves a ritmo de las franjas, con zumbido de la carroceria
n = t(2.25)
golpes = np.zeros(len(n))
periodo = SR // 32
for i in range(0, len(n), periodo):
    k = min(len(n) - i, 900)
    golpes[i:i + k] += np.exp(-np.arange(k) / 140.0) * (0.8 + 0.4 * rng.random())
golpes = paso_bajo(golpes * rng.choice([-1, 1], len(n)) * 0 + golpes, 420)
zumbido = paso_bajo(np.sign(np.sin(2 * np.pi * 32 * n)), 260) * 0.35
x = golpes + zumbido + banda(rng.standard_normal(len(n)), 80, 600) * 0.15
guardar("F1_Piano", bucle(paso_alto(x, 35)))

# ---- pistola de boxes: arranque, traqueteo del impacto (~45 golpes/s) con silbido y parada seca
n = t(0.85)
env = np.clip(n / 0.03, 0, 1) * np.clip((0.78 - n) / 0.05, 0, 1)
golpes = np.zeros(len(n))
pos = 0.0
while pos < len(n):
    i = int(pos)
    k = min(len(n) - i, 400)
    golpes[i:i + k] += np.exp(-np.arange(k) / 45.0) * banda(rng.standard_normal(k), 900, 7000)[:k] * 4
    pos += SR / (38 + 14 * min(1.0, i / SR / 0.15))
silbido_f = 2600 + 900 * np.clip(n / 0.2, 0, 1)
silbido = np.sin(2 * np.pi * np.cumsum(silbido_f) / SR) * 0.18 + banda(rng.standard_normal(len(n)), 3000, 9000) * 0.25
x = (golpes + silbido) * env
guardar("F1_Pistola", x)

# ---- lluvia (bucle): siseo rosado + gotas sueltas
n = t(6.25)
blanco = rng.standard_normal(len(n))
rosa = signal.lfilter([0.049922035, -0.095993537, 0.050612699, -0.004408786], [1, -2.494956002, 2.017265875, -0.522189400], blanco)
siseo = banda(rosa, 300, 9000) * (0.85 + 0.15 * ruido_suave(len(n), 0.5) / 0.02)
gotas = np.zeros(len(n))
for _ in range(900):
    i = rng.integers(0, len(n) - 600)
    f = rng.uniform(2500, 7000)
    k = np.arange(600)
    gotas[i:i + 600] += np.sin(2 * np.pi * f * k / SR) * np.exp(-k / rng.uniform(40, 120)) * rng.uniform(0.05, 0.4)
x = siseo / np.std(siseo) * 0.3 + gotas
guardar("F1_Lluvia", bucle(x, 0.5), 0.7)

# ---- radio del equipo: voz del sistema + filtro de telefono, saturacion, ruido y "clic" al abrir y cerrar
MENSAJES = {
    "Radio_Box": "Box, box. Box, box.",
    "Radio_UltimaVuelta": "Ultima vuelta. Vamos, vamos.",
    "Radio_SafetyCar": "Safety car, safety car. Mantén la distancia.",
    "Radio_Amarilla": "Bandera amarilla, cuidado.",
    "Radio_Victoria": "¡Sí! ¡Ganamos la carrera! ¡Increíble!",
    "Radio_Lluvia": "Empieza a llover. La pista está mojada.",
}


def voz(texto):
    tmp = os.path.join(tempfile.gettempdir(), "voz_gp.wav")
    ps = ("Add-Type -AssemblyName System.Speech; $s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "
          "try { $s.SelectVoice('Microsoft Sabina Desktop') } catch { }; $s.Rate = 1; "
          "$s.SetOutputToWaveFile('%s'); $s.Speak([Console]::In.ReadToEnd()); $s.Dispose()" % tmp)
    subprocess.run(["powershell", "-NoProfile", "-Command", ps], input=texto.encode("utf-8"), check=True)
    sr, d = wavfile.read(tmp)
    d = d.astype(np.float64)
    if d.ndim > 1:
        d = d.mean(axis=1)
    return signal.resample_poly(d, SR, sr) / 32768.0


def clic(seg=0.06):
    k = t(seg)
    return (np.sin(2 * np.pi * 1600 * k) * 0.5 + rng.standard_normal(len(k)) * 0.6) * np.exp(-k / 0.015)


for nombre, texto in MENSAJES.items():
    v = voz(texto)
    v = v / (np.max(np.abs(v)) + 1e-9)
    v = np.tanh(banda(v, 320, 3200) * 3.5)                 # radio: banda estrecha y saturada
    pre = np.zeros(int(SR * 0.12))
    x = np.concatenate([clic(), pre, v, pre, clic(0.05)])
    x += banda(rng.standard_normal(len(x)), 500, 4500) * 0.035
    guardar(nombre, x, 0.9)
print("LISTO ->", SALIDA)
