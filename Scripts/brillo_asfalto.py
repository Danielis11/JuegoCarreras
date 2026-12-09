# Mide el brillo de las texturas de asfalto de los circuitos importados (glb) y escribe
# Importar/<C>_glb/brillo_asfalto.json con el factor de tinte que las deja al nivel del asfalto de Catalunya
# (albedo lineal ~0.06, como el asfalto real). Los modelos de Sketchfab traen el asfalto 2-4 veces mas claro y
# por eso se veia lavado de dia y blanco bajo los focos de noche. Lo aplica tinte_asfalto.py (en Unreal).
# Uso: python -P Scripts/brillo_asfalto.py [Spa Monza ...]
import io, json, os, struct, sys
import numpy as np
from PIL import Image

OBJETIVO = 0.06
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
for C in (sys.argv[1:] or ["Monza", "Spa", "Sepang", "Shanghai"]):
    dir_c = os.path.join(RAIZ, "Importar", C + "_glb")
    f = open(os.path.join(dir_c, C.lower() + ".glb"), "rb").read()
    jl = struct.unpack("<I", f[12:16])[0]
    gl = json.loads(f[20:20 + jl])
    b0 = 20 + jl + 8
    mats = json.load(open(os.path.join(dir_c, "materiales.json")))
    pista = {v["textura"] for v in mats.values() if v.get("categoria") == "pista" and v.get("textura")}
    factores = {}
    for im in gl["images"]:
        if im.get("name") not in pista:
            continue
        bv = gl["bufferViews"][im["bufferView"]]
        ini = b0 + bv.get("byteOffset", 0)
        a = np.asarray(Image.open(io.BytesIO(f[ini:ini + bv["byteLength"]])).convert("RGB"), float) / 255
        lin = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
        media = float((lin @ [0.2126, 0.7152, 0.0722]).mean())
        factores[im["name"]] = round(min(1.0, OBJETIVO / max(media, 1e-3)), 3)
        print(C, im["name"], "media %.3f -> tinte %.3f" % (media, factores[im["name"]]))
    json.dump(factores, open(os.path.join(dir_c, "brillo_asfalto.json"), "w"), indent=1)
