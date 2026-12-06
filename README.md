# Juego de Carreras (Unreal Engine 5.3, C++ + Blueprints)

## Versión actual: Gran Premio de F1 en Catalunya

El juego es solo de F1: el catálogo tiene 7 monoplazas (Audi R26, Red Bull RB22, Concept, Ferrari SF-26, Mercedes W17, Aston Martin AMR23 y un F1 genérico) y una única pista, **Circuito_Catalunya** (`/Game/JuegoCarreras/Mapas/Circuito_Catalunya`). Las secciones de más abajo sobre otros coches y circuitos son históricas.

- **Menú** (estilo arcade propio): filas inclinadas con acento cian, tarjeta de controles, ficha del monoplaza con barras por segmentos y plataforma con anillo de neón. Opciones: monoplaza, circuito, vueltas, hora de salida, **rivales IA** (0-9), **caja de cambios** (manual/automática), **cámara inicial**, jugadores y monoplaza del J2. Arriba/abajo eligen fila, izquierda/derecha cambian el valor, Enter sale a pista (también con el ratón).
- **Bots** (`Carrera/ControladorBot`): siguen el trazado con un perfil de velocidad según la curvatura, esquivan el tráfico, paran en boxes con desgaste ≥ 70 % o pinchazo y reaparecen si se atascan o se salen.
- **Boxes**: un carril de boxes separado de la pista (spline `CarrilBoxes`) con un limitador de **80 km/h** y la luz de lluvia parpadeando. Hay un **muro con colisión** entre el carril y la pista (unos 146 tramos invisibles sobre la barrera, salvo en la entrada y la salida; `-VerMuroBoxes` los muestra).
- **Cambio de neumáticos animado** (sin mecánicos): en la parada desaparecen las 4 ruedas, las viejas salen de lado, las nuevas entran con una banda del color del compuesto y encajan.
- **Neumáticos**: el desgaste quita agarre trasero, así que el coche sobrevira más. Hay pinchazos por impacto fuerte o con la goma gastada: la rueda baja, salen chispas, la velocidad máxima queda en 150 km/h y la rueda se repara en boxes.
- **Luces F1**: luz de lluvia central y tiras LED traseras que se encienden al frenar.
- **Cámaras** (C siguiente, X anterior, B mantenido mira atrás): 8 vistas: persecución cercana, persecución lejana, helicóptero, cabina, T-cam, morro, pontón y **onboard** (alta, sobre el piloto). Los F1 llevan un casco de piloto que se oculta en la vista de cabina.
- **Torre de posiciones** (arriba a la izquierda, como en la tele): vuelta, posición, color del equipo, dorsal, abreviatura y diferencia con el líder (o `+1 VTA`, `BOX`, `META`). Los bots llevan pilotos inventados y tu fila sale resaltada (TÚ, o J1/J2).
- **Tablero de a bordo** (en las vistas interiores): LEDs de revoluciones, barras de acelerador y freno, posición, velocidad, marcha, tira de marchas R N 1-8 y la próxima curva numerada con su distancia ("CURVA 5 >> 120 m").
- **HUD**: velocímetro redondo (km/h, RPM, marcha, DRS, PIT, estado de las 4 ruedas) y minimapa circular que gira con el coche.
- **Ciclo de día y noche siempre activo**: un día dura 12 minutos. El menú solo elige la hora de salida. Los faros se encienden de noche.
- **Torres de luz** (`Pistas/LucesPista`): unas 56 torres a lo largo del circuito, alternando lados y colocadas detrás de muros y vallas. Se encienden solas al anochecer. El GameMode las crea si el mapa no tiene ninguna (`-SinLuces` las quita).
- **Cambio manual** (por defecto): Shift izq. sube y Ctrl izq. baja (LB/RB en el mando; Re Pág/Av Pág para el J2), y M pasa a automático. Tiene limitador de revoluciones y no deja bajar una marcha si el motor se pasaría de vueltas. Al pararse vuelve a primera; frenando parado entra la marcha atrás. Encima del velocímetro aparece "¡SUBE MARCHA!".
- **Aceleración**: menos par y un acelerador más progresivo: 0-100 en ~3,1 s, 0-200 en ~5,9 s y unos 300 km/h de punta.
- **Retrovisor**: cámara trasera que se ve arriba en el centro, invertida como un espejo. La V la muestra u oculta.
- **Cámaras**: el campo de visión aumenta con la velocidad, la cámara mira hacia dentro de la curva y, en la de cabina, la cabeza se mueve con las fuerzas g.
- **Alertas en pantalla**: curva (con su número desde la meta), frenada y distancia al box salen en un panel bajo el retrovisor. Ya no hay carteles sobre la pista y el letrero "PIT BOX" solo se ve en el editor.
- **Ruedas**: suspensión con más recorrido, más amortiguación y suavizado, para que no tiemblen sobre los triángulos del asfalto. Además `preparar_f1.py` **endereza cada rueda** (los modelos traen 2-4° de caída en las delanteras y, al girar sobre el eje del hueso, la rueda bailaba) y calcula el centro con el radio longitudinal.
- **Cambio manual**: Chaos volvía a automático cada vez que recreaba el vehículo y descartaba las marchas; ahora se fuerza manual en cada tick y en la configuración. Cambios inmediatos (levas). También Shift/Ctrl derechos y la rueda del ratón.
- **Noche**: torres cada 50 m (alternando lados), más alcance, luna más fuerte y faros algo más potentes.
- **Avisos del equipo** (panel bajo el retrovisor, con prioridad sobre las curvas): `¡REVENTÓN! <rueda>` en rojo parpadeante, `BOX, BOX · NEUMÁTICOS AL 72 %` desde el 70 % de desgaste y `PREPARA LA PARADA` desde el 50 %. Incluyen la distancia a la entrada de boxes cuando queda menos de 1,5 km.

### Scripts del circuito (orden)

1. `python -P Scripts/convertir_catalunya.py <fbx> Importar/Catalunya_glb/catalunya.glb 45`: convierte el FBX ASCII a GLB. El último número es el % de árboles que se conservan.
2. `importar_catalunya.py` (editor): importa el GLB y crea el mapa.
3. `materiales_catalunya.py`: crea 4 materiales base con instancias, para compilar menos shaders y evitar tirones.
   Después `texturas_catalunya.py` asigna a cada instancia su textura original, leyendo `texturas.json` (lo escribe el paso 1). Sin este paso todo se ve con la textura gris por defecto del motor.
   Por último `asfalto_catalunya.py` crea `M_Cat_Asfalto`: conserva la textura original y le añade grano, relieve y rugosidad de asfalto 2K (Poly Haven, CC0), más una variación grande.
4. `python -P Scripts/trazado_catalunya.py`: genera `trazado.json`.
5. `carrera_catalunya.py`: añade checkpoints, parrilla, carril de boxes, boxes y exposición.
6. `luces_f1.py`: crea el material emisivo de las luces.

Los scripts de editor se lanzan con `UnrealEditor-Cmd.exe JuegoCarreras.uproject -ExecutePythonScript=<ruta> -nullrhi -unattended`.

### Opciones de prueba

`-Bots=N`, `-DesgasteX=N` (multiplica el desgaste), `-HoraSalida=H`, `-CambioAuto`, `-CamaraInicial=N` (0-7), `-AcelMedir=X` (registra la aceleración), `-SinLuces`, `-MedirFPS`, `-SalirTras=s`, `-CapturaEn=a,b,c`, `-Jugadores=2`, `-Coche=`, `-PruebaParada` (parada con animación a los 7 s), `-SubirCada=s` (con `-MedirFPS -AcelMedir`, sube de marcha cada s segundos), `-VerMuroBoxes`. En el menú, `-CapturaEn=s` y `-SalirTras=s` también funcionan.

> El modelo del circuito parece extraído de un juego comercial: úsalo solo de forma privada y no lo distribuyas.

## Estructura

```
Source/JuegoCarreras/
├── Core/CarreraGameInstance   ← catálogo de coches y pistas, selección del menú, cambio de mapa
├── Vehiculos/                 ← coche base (faros, pintura, dirección según velocidad), Deportivo, Todoterreno, ruedas
├── Carrera/                   ← checkpoints, GameMode (cuenta atrás, vueltas), PlayerController (pausa)
├── Pistas/CircuitoSpline      ← circuito por spline: asfalto, barreras, árboles, farolas, arco de meta
├── Mundo/CicloDia             ← sol y luna que giran según la hora; enciende faros y farolas de noche
├── Menu/                      ← menú principal, exhibidor giratorio del coche, GameMode del menú
└── UI/                        ← HUD de carrera y estilo común
Scripts/
├── crear_base.py              ← BP_Coche y Pista01
├── crear_escenarios.py        ← materiales, Circuito_Valle, Circuito_Bosque, MenuPrincipal y mejoras de Pista01
└── decorar_fab.py             ← coloca los objetos de Freeway en los circuitos
```

## Mapas (`Content/JuegoCarreras/Mapas`)

- **MenuPrincipal**: mapa inicial del juego. Elige coche (con estadísticas), pista, vueltas (1-10), hora (amanecer, mediodía, atardecer, noche o ciclo completo), **jugadores** (1 o 2 en pantalla dividida) y el **coche del J2**.
- **Circuito_Drift**: circuito "Drift Track Short" (1,6 km, 12 m de asfalto + zonas de escape con pianos, rieles, vallas, pancartas). Checkpoints y salida calculados siguiendo el asfalto (`Scripts/preparar_drift_y_vol1.py`).
- **Circuito_Valle**: gran circuito de 3 km y 16 m de ancho (recta de 300 m, horquillas, chicane), ~1.500 árboles, 47 farolas y 16 checkpoints. Es el mapa que abre el editor.
- **Circuito_Bosque**: circuito de 1 km y 13 m de ancho, bosque, rocas, montañas, 23 farolas y 10 checkpoints.
- **Pista01**: el óvalo de pruebas, con asfalto, pasto y ciclo de día.

## Controles

| Acción | Teclado | Mando |
|---|---|---|
| Acelerar | W / ↑ | Gatillo derecho |
| Frenar / reversa | S / ↓ | Gatillo izquierdo |
| Dirección | A-D / ← → | Stick izquierdo |
| Freno de mano | Espacio | A |
| Volver al checkpoint (también automático si el coche cae fuera del mapa) | R | Y |
| Subir / bajar marcha (cambio manual) | Shift izq. / Ctrl izq. | RB / LB |
| Cambio manual ↔ automático | M | Botón izquierdo del centro |
| Cámara siguiente / anterior (8 vistas) | C / X | B / Cruceta ↓ |
| Mirar atrás (mantener) | B | Clic del stick izquierdo |
| Mostrar / ocultar retrovisor | V | Clic del stick derecho |
| DRS (solo F1, desde 100 km/h; se cierra al frenar) | E | X |
| Neumático blando / medio / duro (solo F1) | 1 / 2 / 3 | Cruceta ← ↑ → |
| Pausa | P / Esc | Start |
| Menú: elegir fila / cambiar valor / salir a pista | W-S o ↑ ↓ / A-D o ← → / Enter | Cruceta / A |

En el editor usa **P** para pausar (Esc cierra el Play).

### Dos jugadores (pantalla dividida)

Elige **JUGADORES: 2** en el menú. La pantalla se parte arriba (J1) / abajo (J2); cada uno tiene su HUD,
su minimapa y su posición (POS 1/2). Salen en parrilla escalonada (el J2, 8 m detrás).

| Acción | Jugador 1 | Jugador 2 |
|---|---|---|
| Acelerar / frenar / girar | W S A D | ↑ ↓ ← → o mando |
| Freno de mano | Espacio | Ctrl derecho / Num 0 o A del mando |
| Volver al checkpoint | R | Shift derecho o Y |
| Cámara | C | Fin o B |
| DRS (F1) | E | Enter o RB (gatillo superior derecho) |
| Neumático blando / medio / duro (F1) | 1 / 2 / 3 | 8 / 9 / 0 o cruceta ← ↑ → |

El primer mando conectado es siempre del J2 (`bOffsetPlayerGamepadIds` en `Config/DefaultEngine.ini`).
Con dos jugadores se dibuja la escena dos veces: espera ~40 FPS donde con uno tienes ~60.

## Minimapa, carteles de frenado y aviso de curva

- **Minimapa** (abajo a la izquierda, `UI/MinimapaWidget`): el trazado, la meta (cuadro blanco), tu coche en
  amarillo y el rival en azul.
- **Carteles** (`Carrera/SenalPista`): el GameMode busca las curvas fuertes del trazado (más de 30° en 60 m)
  y coloca por fuera de la curva carteles **150 / 100 / 50** m (solo en curvas de 45° o más y si la recta
  da para ello) y flechas rojas **>>>** / **<<<** en la curva. Se desactiva con `bColocarSenalesFrenado`.
- **Aviso en el HUD**: a menos de 160 m de una curva fuerte y a más de 60 km/h aparece
  "CURVA DERECHA >> 120 m"; en rojo y con **¡FRENA!** si la curva es muy cerrada y vas a más de 120 km/h.
- El trazado sale de `ACircuitoSpline` (Valle, Bosque, Pista01). En el Drift Track lo da el actor
  `TrazadoPista`, creado con `Scripts/trazado_drift.py` (si no hay ninguno, se usan los checkpoints).

## Editar el circuito

Selecciona el actor *Circuito* del mapa y mueve los puntos de la spline (Alt+arrastrar duplica un punto). El asfalto, las barreras, los árboles y las farolas se recolocan solos. Luego pulsa **Generar Elementos Carrera** en el panel Details para recolocar checkpoints y la salida. Densidad de árboles, semilla, farolas, etc. están en el mismo panel.

## Assets de Fab

- **Vehicle Variety Pack Volume 2** (`Content/VehicleVarietyVol2`): Sedán, SUV 4x4, Camper y Camión de Caja, seleccionables en el menú. Clases en `Vehiculos/CocheVariedad` (malla, animación y ruedas del pack + controles, cámara, faros y ayudas del juego).
- **Vehicle Variety Pack (vol. 1)** (`Content/VehicleVarietyPack`): Hatchback, Pickup, Deportivo GT, SUV Clásico y Camión Grande. Sus Blueprints eran de Unreal 4 (PhysX) y cerraban el editor, así que se quitaron de esta copia (el original sigue en `Documents/Unreal Projects/VehicleVarietyPackVolume2`). Se conducen con las ruedas Chaos del Sedán (radio ajustado por coche) y `JuegoCarreras/Vehiculos/ABP_Vol1_Chaos`, copia de la animación del Sedán para el esqueleto del vol. 1.
- **Dekogon Freeway** (`Content/Deko_MatrixDemo`): señales, espectaculares, barriles, barreras, farolas… `Scripts/decorar_fab.py` los coloca en Circuito_Valle y Circuito_Bosque (reflectores en curvas, barreras y barriles en horquillas, espectaculares en rectas). Se puede volver a ejecutar si cambias el trazado.
- La caché de Unreal (DDC) se guarda en `DerivedDataCache/` dentro del proyecto porque C: estaba lleno (ver `Config/DefaultEngine.ini`).

## Créditos

- Circuito **"Drift Track Short"** por **Nicholas 3D** (Fab, gratuito con crédito obligatorio). Importado desde `Importar/DriftTrack/track.fbx` con `Scripts/importar_drift.py`.
- Vehículos: Vehicle Variety Pack vol. 1 y 2 (Switchboard Studios). Objetos de autopista: Freeway Props (Dekogon Studios).

- Monoplazas de F1 (licencia CC-BY 4.0):
  - **"2026 Audi R26"** y **"2026 Redbull RB22"** por **Dave Love** (Sketchfab: https://sketchfab.com/Tyler_Dave).
    Fuentes: https://sketchfab.com/3d-models/2026-audi-r26-32bf228264b047669b100b0f1b8769ac y
    https://sketchfab.com/3d-models/2026-redbull-rb22-0a3d24a58e0549d591a5a48c22eec383
  - **"F1 Car Concept"** (Fab/Sketchfab, CC-BY): añadir aquí el nombre del autor.
  - Cambios: ruedas separadas y esqueleto de vehículo añadido (`Scripts/blender/preparar_f1.py`).

## Monoplazas de F1 (`Content/F1`)

1. `Importar/F1/*.glb` → `Scripts/blender/preparar_f1.py` (Blender; argumentos `entrada.glb salida.fbx [escala]`, donde la escala es el largo total en m o, en negativo, la batalla en m: AMR23 `-3.6`, genérico `-3.5`, Concept `5.6`) separa las ruedas (por material o, si el modelo viene horneado en una sola malla, buscando los neumáticos por su forma), crea los huesos
   `Root` + `Wheel_Front_Left/Right` + `Wheel_Rear_Left/Right` y exporta `Importar/F1/fbx/*.fbx`.
2. `Scripts/importar_f1.py` (Unreal) importa los FBX, pone los materiales PBR del .glb, crea la física
   (una caja en `Root`) y la animación de ruedas `ABP_F1_Chaos`.
   Después ejecuta `Scripts/asignar_materiales_f1.py`: vuelve a poner los materiales PBR en las ranuras
   (al limpiar los restos del import, Unreal las deja vacías y los F1 salen sin texturas), y
   `Scripts/uso_materiales_f1.py`: marca los materiales como "Used with Skeletal Mesh" (si no, fuera del
   editor los F1 salen grises).
3. Clases `ACocheF1Audi`, `ACocheF1RB22`, `ACocheF1Concept`, `ACocheF1Ferrari`, `ACocheF1W17`, `ACocheF1AMR23`, `ACocheF1Generico` (`Vehiculos/CocheF1.*`): 798 kg, 13.000 rpm,
   8 marchas, propulsión trasera, carga aerodinámica alta, suspensión dura y frenos muy potentes.
4. Salida con semáforo de F1: 5 luces rojas que se encienden una por segundo y se apagan para salir.
5. **Neumáticos**: blando (+10 % agarre, se gasta rápido), medio y duro (−7 %, dura mucho). El desgaste
   depende de la distancia, más en curva y con el freno de mano; con mucho desgaste se pierde agarre.
   Antes de la salida 1/2/3 cambia el compuesto de salida; en carrera elige el de la próxima parada.
6. **Boxes**: con un F1, el GameMode pinta un cuadro amarillo "BOX" en la recta, 45 m antes de la meta
   (`AZonaPits`, también se puede colocar a mano). Detente dentro: 2,6 s y neumáticos nuevos.
7. **DRS** (E): menos resistencia y menos carga aerodinámica = más velocidad punta en recta.
8. **Manejo**: la trasera agarra más de lado que la delantera, el centro de masa va bajo (8 cm) y hay un
   control de estabilidad que frena el trompo cuando la cola se va (no actúa con el freno de mano).
   Ajustes en Details del F1, categoría *F1 → Manejo*: `AyudaEstabilidad` (0 apagada, 1 normal, 2 fuerte)
   y `AgarreTraseroExtra`. Ojo: el hueso `Root` del FBX lleva escala ×100; `ConfigurarF1` compensa la
   posición de las ruedas y `PrepararFisicaVehiculo` la caja de colisión.

## Medir el rendimiento

```
UnrealEditor.exe JuegoCarreras.uproject Circuito_Drift -game -windowed -ResX=1280 -ResY=720 -Coche="F1 Audi" -MedirFPS -SalirTras=40
```
`-Coche=` elige el coche por nombre sin pasar por el menú; `-MedirFPS` escribe cada 2 s en `Saved/Logs/JuegoCarreras.log`
líneas `MEDIR fps=... juego=...ms render=...ms gpu=...ms` con la posición y velocidad del coche (acelera solo);
`-SalirTras=` cierra el juego tras esos segundos. Para probar curvas: `-AcelMedir=1 -GiroMedir=1 -GiroDesde=2.5` (acelerador, volante y desde qué segundo),
escribe `MEDIR giro ... deriva=... alabeo=...` cada 0,25 s. `-Jugadores=2` prueba la pantalla dividida y
`-CapturaEn=10,20` guarda capturas en `Saved/Screenshots` en esos segundos.

## Manejo

El coche base (`CarreraVehiculo`) usa par 520, resistencia 0.45 y carga 0.6; la dirección gira menos cuanto más rápido vas (`ConfigurarDireccionSegunVelocidad`, curva en mph) y las ruedas llevan ABS y control de tracción (`CarreraRuedas`). Ajusta esos valores si lo quieres más rápido o más suelto.

## Añadir coches

Añade una entrada en `Coches` dentro de `UCarreraGameInstance` (clase del coche, pintura, potencia y estadísticas). Las pinturas son instancias de `M_PinturaCoche` (parámetro *Color*). Para coches de Fab, crea una clase hija de `CarreraVehiculo` como `CocheTodoterreno`.

## Eventos para Blueprints (en el GameMode)

`AlDarSalida`, `AlEmpezarCarrera`, `AlCompletarVuelta`, `AlTerminarCarrera`.

## Regenerar

Los scripts no sobrescriben mapas existentes: borra el mapa y vuelve a ejecutar el script (*Tools → Execute Python Script*).

## Requisito

Visual Studio 2022 con la carga de trabajo **"Desarrollo de juegos con C++"** (incluye el componente de Unreal Engine) y el SDK de Windows 10/11.

## Versión ejecutable (empaquetada)

El juego empaquetado está en `Empaquetado/Windows/`: abre `JuegoCarreras.exe`. Para pasarlo a otro PC con Windows 10/11 de 64 bits, copia la carpeta `Windows` entera (unos 2 GB); no hace falta tener Unreal instalado.

Para volver a generarlo después de cambios:

```
D:\UE_5.3\Engine\Build\BatchFiles\RunUAT.bat BuildCookRun -project=D:\PROYECTOS\JuegoCarreras\JuegoCarreras.uproject -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -iterate -stage -pak -iostore -prereqs -archive -archivedirectory=D:\PROYECTOS\JuegoCarreras\Empaquetado -nocompileeditor -unattended
```

Solo se cocinan los mapas `MenuPrincipal` y `Circuito_Catalunya` (lista en `Config/DefaultGame.ini`). Prueba automática: `-MenuCorrer=3` arranca la carrera desde el menú a los 3 s.
