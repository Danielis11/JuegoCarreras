#!/bin/bash
# Regenera los FBX de los F1 (y la aleta del DRS) con la misma escala que los actuales.
# Uso: Scripts/blender/regenerar_f1.sh carpeta_salida [Coche ...]
B="/c/Program Files/Blender Foundation/Blender 5.2/blender.exe"
cd "$(dirname "$0")/../.."
SAL="$1"; shift
mkdir -p "$SAL"
declare -A GLB=([Audi]=2026_audi_r26.glb [RB22]=2026_redbull_rb22.glb [Concept]=f1_car_concept.glb [Ferrari]=2026_ferrari_sf-26.glb
  [W17]=2026_mercedes_w17.glb [AMR23]=aston_martin_f1_amr23_2023.glb [Generico]=f1_2022_generic.glb [Cadillac]=2026_cadillac_mac-26.glb
  [Alpine]=2025_alpine_a525.glb [McLaren]=gulf_mclaren_f1_2022_car.glb)
COCHES="${@:-Audi RB22 Concept Ferrari W17 AMR23 Generico Cadillac Alpine McLaren}"
for c in $COCHES; do
  J="Importar/F1/fbx/F1_$c.json"
  L=$(python -c "import json;c=json.load(open('$J'))['caja_cm'];print((c[1][0]-c[0][0])/100)")
  "$B" -b --factory-startup -P Scripts/blender/preparar_f1.py -- "Importar/F1/${GLB[$c]}" "$SAL/F1_$c.fbx" "$L" > "$SAL/F1_$c.log" 2>&1
  echo "$c largo=$L $(grep -E '^ALETA' "$SAL/F1_$c.log")"
done
