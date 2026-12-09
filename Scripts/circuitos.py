"""Datos de los circuitos importados desde .glb (Sketchfab). Los usan convertir_glb_circuito.py,
trazado_circuito.py y los scripts del editor (importar_circuito.py, carrera_circuito.py).

Coordenadas en metros de Unreal (X, Y) tal como quedan tras importar (X = x del glTF, Y = z del glTF).
- pista: materiales (indice en el glb) del asfalto de carrera y del carril de boxes.
- semilla: punto en la recta de meta y rumbo de la carrera (grados en el plano XY de Unreal).
- lineas: materiales de las lineas blancas de borde (solo estan en el trazado de carrera; sirven para
  descartar los tramos de asfalto de otras configuraciones del circuito).
- meta: punto de la linea de meta (si no se da, la semilla). El primer cajon de la parrilla, 25 m antes.
- boxes: {lado (+1 derecha / -1 izquierda del piloto: en Unreal Y apunta a la derecha), desde, hasta (m respecto a la meta)}
  para elegir el carril de boxes si hay otros asfaltos junto a la recta.
- excluir: poligonos (m) donde no se busca la linea de carrera (carril de boxes pegado a la pista).
"""
import os

GLB_DIR = "D:/"

CIRCUITOS = {
    "Spa": {
        "glb": "circuit_de_spa-francorchamps_2022_layout.glb",
        "nombre": "Circuit de Spa-Francorchamps",
        "descripcion": "7 km y 19 curvas entre bosques: Eau Rouge y Raidillon, la larga recta de Kemmel y la chicane de la parada de autobus.",
        "pista": [84, 60, 61, 46],
        "lineas": [9],
        # en la recta de meta y La Source las lineas de borde no bastan (la salida de boxes y un vial van pegados):
        # alli se sigue la capa de goma de la pista de carrera (29)
        "trazar": [29], "trazar_zonas": [[(-319.8, -806.8), (-105.3, -480.9), (-163.7, -442.4), (-378.3, -768.3)], [(-210, -525), (-115, -525), (-115, -435), (-210, -435)]],
        "semilla": (-352, -785), "rumbo": 58, "meta": (-330, -750),
        "boxes": {"lado": -1, "desde": -120, "hasta": 320},
        # carril paralelo bajo la chicane de la parada de autobus
        "excluir": [[(-452, -992), (-441, -977), (-330, -934), (-300, -945), (-320, -1010)],
                    # camino de servicio paralelo a la recta de salida, separado de la pista por un muro
                    [(-396, -826), (-338, -729), (-327, -736), (-385, -833)],],
        "vegetacion": r"tree|bush|hedge|leaf|branch|grass-side|treesline",
    },
    "Shanghai": {
        "glb": "shanghai_international_circuit_2018_layout.glb",
        "nombre": "Shanghai International Circuit",
        "descripcion": "5,45 km: el caracol de las curvas 1 y 2, la recta trasera de 1,2 km y la horquilla final.",
        "pista": [82],
        "lineas": [], "trazar": [16],   # 16: capa oscura sobre la trazada de carrera (no hay lineas de borde)
        "semilla": (-100, 378), "rumbo": 168, "medio_ancho": 720,
        "vegetacion": r"tree|bush|leaf|branch",
    },
    "Sepang": {
        "glb": "sepang_international_circuit_2025_layout.glb",
        "nombre": "Sepang International Circuit",
        "descripcion": "5,54 km con dos rectas paralelas unidas por la horquilla final, curvas rapidas y calor tropical.",
        "pista": [23],
        "lineas": [85],
        "semilla": (0, -52), "rumbo": -1.3,
        # carril de boxes y su entrada desde la horquilla (para que la linea de carrera no se meta)
        "excluir": [[(-475, -20), (-448, -20), (-430, 4), (440, -43), (440, 40), (-475, 90)]],
        "vegetacion": r"tree|bush|leaf|branch",
    },
    "Monza": {
        "glb": "autodromo_nazionale_monza_circuit_2020_layout.glb",
        "nombre": "Autodromo Nazionale Monza",
        "descripcion": "5,8 km, el templo de la velocidad: rectas larguisimas, las chicanes, Lesmo y la Parabolica.",
        "pista": [0, 22, 23, 27],
        "lineas": [54],
        "semilla": (-148, -200), "rumbo": -84, "meta": (-178, 107),
        "boxes": {"lado": 1, "desde": -400, "hasta": 520},
        # carril de boxes, pegado a la derecha de la recta de meta
        "excluir": [[(-208, 500), (-168, 100), (-128, -300), (-113, -450), (-60, -450), (-60, 500)]],
        "vegetacion": r"tree|bush|leaf|branch",
    },
}


def ruta_glb(c):
    return os.path.join(GLB_DIR, CIRCUITOS[c]["glb"])


def carpeta_datos(proyecto, c):
    return os.path.join(proyecto, "Importar", c + "_glb")
