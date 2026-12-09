# Juego de Carreras (Unreal Engine 5.3, C++ + Blueprints)

## Versión actual: Gran Premio de F1 (5 circuitos)

El juego es solo de F1. Hay 9 monoplazas: Audi R26, Red Bull RB22, Ferrari SF-26, Mercedes W17, Aston Martin AMR23, Cadillac MAC-26, **Alpine A525**, **McLaren (decoración Gulf)** y un F1 genérico. Con dos coches por equipo la parrilla llega a 18 coches.

Hay 5 circuitos, en `/Game/JuegoCarreras/Mapas/`:
- **Circuito_Catalunya**
- **Circuito_Monza**
- **Circuito_Spa**
- **Circuito_Sepang**
- **Circuito_Shanghai**

Los cuatro últimos tienen carril de boxes con limitador, un box para cada coche, checkpoints y mástiles de focos en las orillas. Las secciones de más abajo sobre otros coches y circuitos son históricas.

- **Menú** (diseño propio, estilo "parrilla": casi negro, acento rojo y la opción elegida en una placa blanca). **Portada**: CARRERA RÁPIDA, CAMPEONATO, AJUSTES, CONTROLES y SALIR. Después, tres pasos: jugadores, monoplaza (ficha con barras y tira de equipos) y carrera (modo, clasificación, circuito, vueltas, hora de salida, **clima**, **rivales IA** hasta llenar la parrilla, dificultad, **caja de cambios**, **cámara inicial**). Arriba/abajo eligen, izquierda/derecha cambian, Enter acepta, Esc vuelve (también con ratón y mando).
- **Ajustes** (en la portada, con el botón AJUSTES de arriba, con **G** o desde la **pausa**). Cuatro apartados (Q/E o LB/RB para cambiar), cada opción con su explicación al lado; todo se aplica al momento y se guarda en `GameUserSettings.ini`:
  - **Gráficos**: calidad general (BAJA, MEDIA, ALTA, ÉPICA), detectar equipo (mide CPU y GPU; se hace sola la primera vez), resolución interna 50-100 %, sombras, iluminación, efectos, texturas, distancia de visión, vegetación, antialiasing, límite de FPS, sincronización vertical, modo de pantalla y contador de FPS en carrera.
  - **Sonido**: volumen general, motores, efectos (frenos, derrapes, pianos, lluvia, salida) y radio del equipo.
  - **Controles**: caja de cambios, vibración del mando (0 = apagada), sensibilidad de la dirección con stick y la **tabla de controles** de teclado y mando.
  - **Accesibilidad**: tamaño del HUD (80-130 %), **daltonismo** (protanopia, deuteranopia o tritanopia: corrige los colores de toda la imagen), desenfoque de movimiento, movimiento de cámara (el ángulo no se abre con la velocidad) y **ayuda a la frenada** (el coche frena solo lo justo antes de cada curva).
- **Pausa** rediseñada: columna lateral con CONTINUAR, AJUSTES, CONTROLES, REINICIAR CARRERA y MENÚ PRINCIPAL (W/S o cruceta y Enter, o ratón).
- **Bots** (`Carrera/ControladorBot`): siguen el trazado con un perfil de velocidad según la curvatura, esquivan el tráfico, paran en boxes con desgaste ≥ 70 % o pinchazo y reaparecen si se atascan o se salen.
- **Boxes**: un carril de boxes separado de la pista (spline `CarrilBoxes`) con un limitador de **80 km/h** y la luz de lluvia parpadeando. Hay un **muro con colisión** entre el carril y la pista (unos 146 tramos invisibles sobre la barrera, salvo en la entrada y la salida; `-VerMuroBoxes` los muestra).
- **Cambio de neumáticos animado** (sin mecánicos): en la parada desaparecen las 4 ruedas, las viejas salen de lado, las nuevas entran con una banda del color del compuesto y encajan.
- **Neumáticos**: el desgaste quita agarre trasero, así que el coche sobrevira más. Hay pinchazos por impacto fuerte o con la goma gastada: la rueda baja, salen chispas, la velocidad máxima queda en 150 km/h y la rueda se repara en boxes.
- **Luces F1**: luz de lluvia central y tiras LED traseras que se encienden al frenar.
- **Cámaras** (C siguiente, X anterior, B mantenido mira atrás): 6 vistas: persecución cercana, persecución lejana, helicóptero, cabina, T-cam y **onboard** (alta, sobre el piloto). Los F1 llevan un casco de piloto que se oculta en la vista de cabina.
- **Torre de posiciones** (arriba a la izquierda, como en la tele): vuelta, posición, **emblema de la escudería**, dorsal, abreviatura y diferencia con el líder (o `+1 VTA`, `BOX`, `META`). Los bots llevan pilotos inventados y tu fila sale resaltada (TÚ, o J1/J2).
- **Tablero de a bordo** (en las vistas interiores): LEDs de revoluciones, barras de acelerador y freno, posición, velocidad, marcha, tira de marchas R N 1-8 y la próxima curva numerada con su distancia ("CURVA 5 >> 120 m").
- **HUD**: velocímetro redondo (km/h, RPM, marcha, DRS, PIT, estado de las 4 ruedas) y minimapa circular que gira con el coche.
- **Ciclo de día y noche siempre activo**: un día dura 12 minutos. El menú solo elige la hora de salida. Los faros se encienden de noche.
- **Mástiles de iluminación** (`Pistas/LucesPista`): ~100 mástiles de 24 m en las orillas (detrás de muros y vallas), como en los circuitos nocturnos. Nunca quedan sobre el asfalto de otro tramo ni en el carril de boxes. Se encienden solos al anochecer; los F1 no llevan faros (solo la luz roja trasera).
- **Escuderías**: cada equipo tiene un emblema propio (placa con su color, banda del color secundario y un código de tres letras: FER, RBR, MER, AMR, AUD, CAD, ALP, MCL y GPR para el genérico). Sale en la ficha del garaje, en las tarjetas de coches, en el resumen y en la torre de posiciones. No son los logotipos oficiales, que son marcas registradas (`UI/Escuderias.h`).
- **Parrilla como en la F1**: dos coches por carrocería (9 equipos → 18 coches), barajados en la salida.
- **Sonido real de F1** (`Audio/F1_Motor_*`): tres bucles (bajo, medio, alto) mezclados y afinados con las rpm; los rivales suenan en 3D con efecto Doppler. Rugido de la salida al apagarse el semáforo. Se generan desde `Importar/Sonidos/F1` y se importan con `Scripts/importar_sonidos.py`.
- **Conducción sin tirones**: sin la "marcha atrás como freno" de Chaos (metía reversa al frenar y luego 1.ª a 200 km/h), cambios instantáneos, control de tracción progresivo, pedales progresivos y física a 120 Hz. `-MedirTirones` registra los saltos de aceleración de un bot. El GameMode las crea si el mapa no tiene ninguna (`-SinLuces` las quita).
- **Cambio manual** (por defecto): Shift izq. sube y Ctrl izq. baja (LB/RB en el mando; Re Pág/Av Pág para el J2), y M pasa a automático. Tiene limitador de revoluciones y no deja bajar una marcha si el motor se pasaría de vueltas. Al pararse vuelve a primera; frenando parado entra la marcha atrás. Encima del velocímetro aparece "¡SUBE MARCHA!".
- **Aceleración**: menos par y un acelerador más progresivo: 0-100 en ~3,1 s, 0-200 en ~5,9 s y unos 300 km/h de punta.
- **Retrovisor**: cámara trasera que se ve arriba en el centro, invertida como un espejo. La V la muestra u oculta.
- **Cámaras**: el campo de visión aumenta con la velocidad, la cámara de persecución va fija al coche (sin retraso de posición, para que no tiemble a alta velocidad), solo el giro lleva algo de inercia, mira hacia dentro de la curva y, en la de cabina, la cabeza se mueve con las fuerzas g.
- **Alertas en pantalla**: curva (con su número desde la meta), frenada y distancia al box salen en un panel bajo el retrovisor. Ya no hay carteles sobre la pista y el letrero "PIT BOX" solo se ve en el editor.
- **Ruedas**: suspensión con más recorrido, más amortiguación y suavizado, para que no tiemblen sobre los triángulos del asfalto. Además `preparar_f1.py` **endereza cada rueda** (los modelos traen 2-4° de caída en las delanteras y, al girar sobre el eje del hueso, la rueda bailaba) y calcula el centro con el radio longitudinal.
- **Cambio manual**: Chaos volvía a automático cada vez que recreaba el vehículo y descartaba las marchas; ahora se fuerza manual en cada tick y en la configuración. Cambios inmediatos (levas). También Shift/Ctrl derechos y la rueda del ratón.
- **Noche**: torres cada 50 m (alternando lados), más alcance, luna más fuerte y faros algo más potentes.
- **Campeonato y clasificación**: 3, 5 u 8 rondas con los 18 pilotos (tú y 17 rivales inventados con su talento). Antes de cada carrera hay una clasificación opcional (vuelta de salida + vuelta lanzada, sin rivales en pista) que decide la parrilla; si no, se sale por el orden del campeonato. Puntos de la F1 (25-18-15-12-10-8-6-4-2-1), la hora cambia en cada ronda y puede llover. Al final, la clasificación del mundial y la celebración de campeón.
- **Lluvia** (fila CLIMA del menú, o al azar en cada ronda del campeonato): cielo cubierto, sol apagado, niebla gris, colores lavados, focos de la pista encendidos de día, **spray** de agua detrás de cada coche, luz de lluvia parpadeando, trazos de lluvia y **gotas en la pantalla** que el viento arrastra con la velocidad, y ruido de lluvia. En mojado no hay DRS.
- **Neumáticos de lluvia**: además de blando, medio y duro hay **intermedio** (verde, tecla 4) y **lluvia** (azul, tecla 5). En mojado los lisos agarran ~55 % y los de lluvia ~90 %; en seco los de lluvia van lentos y se destrozan. Con lluvia todos salen con intermedios; los bots alternan intermedio y lluvia en las paradas y bajan su ritmo.
- **Más sonido**: chirrido de gomas al cruzar el coche o arrastrar las ruedas (casi nada en mojado), vibración al pisar pianos (se detecta por la suspensión), pistola de boxes en las paradas (las de los rivales en 3D) y lluvia. Efectos sintetizados con `Scripts/generar_sonidos.py`.
- **Radio del equipo** (voz con filtro de radio): "box, box" con las gomas al 70 % o un reventón, última vuelta, lluvia, bandera amarilla, safety car y victoria.
- **Repetición con cámaras de TV**: en los resultados, `▶ VER REPETICIÓN` muestra el último minuto de la carrera (en bucle) con un realizador que alterna cámaras de pista con zoom de tele (una cada ~170 m, por fuera de las curvas y sin nada delante), helicóptero, cámara a bordo y travelling. Se puede cambiar de coche y salir con los botones de abajo. Se graban los últimos 100 s de todos los coches (20 muestras por segundo).
- **Banderas amarillas y safety car**: un coche parado en pista, que se sale o que vuelve a pista provoca bandera amarilla en ese tramo (rótulo amarillo bajo el retrovisor con la distancia, y los bots levantan el pie). A veces sale el **safety car** (deportivo con barra de luces naranjas): el pelotón se pone en fila detrás de él con un límite de velocidad para cada coche, después "entra en boxes" y llega la bandera verde.
- **Paneles flotantes** con fondo de cristal (azul noche translúcido con un filo claro): banderas, avisos del equipo y guía de curva van apilados bajo el retrovisor sin taparse; las notificaciones entran por la derecha, bajo el panel de neumáticos (2 como máximo en pantalla dividida). En pantalla dividida todo se encoge y el panel de la parada en boxes es una franja baja (sin el dibujo de las ruedas: la rueda que toca sale en el texto).
- **Avisos del equipo** (panel bajo el retrovisor): `¡REVENTÓN! <rueda>` en rojo parpadeante, `BOX, BOX · NEUMÁTICOS AL 72 %` desde el 70 % de desgaste y `PREPARA LA PARADA` desde el 50 %. Incluyen la distancia a la entrada de boxes cuando queda menos de 1,5 km.

- **Sonidos más variados**: al subir de marcha suena un corte de encendido real (5 variantes sacadas de las grabaciones, con un breve bajón del motor). Al reducir suena el golpe de gas (5 variantes). Con el gas levantado y el motor alto de vueltas hay petardeos del escape. Al frenar fuerte se oye el rumor de los discos y del aire.
  Cada sonido sale al azar y con un tono algo distinto, así que no se repite igual. Ferrari, McLaren, Alpine y Aston Martin usan otro motor de las grabaciones (STR1 V10), así que no todos los coches suenan igual.
  Los sonidos se generan así:
  - `python -P Scripts/sonidos_reales_f1.py`: cambios, reducciones y bucles V10.
  - `python -P Scripts/sonidos_freno_f1.py`: freno y petardeos (sintetizados).
  - `importar_sonidos.py`: los importa al proyecto.

- **Ruedas del pack de neumáticos** en todos los F1, en carrera y en el menú: cubierta con el color del compuesto montado (cambia en la parada), llanta, buje, freno y tornillos.
  - Las ruedas propias de cada modelo se ocultan y las del pack siguen el giro, la dirección y la suspensión. Se escalan al radio de cada coche y las traseras son un 22 % más anchas.
  - Los rivales no llevan buje, para tener menos piezas en pantalla, y las mallas usan Nanite (`Scripts/nanite_neumaticos.py`).
  - `-RuedasOriginales` vuelve a las ruedas de cada modelo.
- **Árboles con recorte**: los materiales semitransparentes de los circuitos de Sketchfab usan el material con máscara (`M_Cat_Mascara`) en lugar del de cristal, que ignoraba el alfa y dejaba los árboles como bloques grises (`Scripts/arboles_mascara.py` corrige los mapas ya importados).
- **Noche**: `CicloDia` sube la exposición automática mínima a 4 EV solo de noche (`-ExposicionNoche=X` para probar otros valores) (`ExposicionMinNoche`), así el asfalto bajo los focos no sale blanco y de día no se oscurece (`Scripts/exposicion_circuitos.py` deja el mínimo del mapa en -1). Los mástiles de los focos no proyectan sombra (pintaban franjas negras en la pista).
- **Asfalto como el de Catalunya**: los modelos de Sketchfab traen el asfalto 2-4 veces más claro que el real; `Scripts/brillo_asfalto.py` mide cada textura y `Scripts/tinte_asfalto.py` le pone un tinte para dejarla a ~0,06 de albedo. Las capas de goma (`groove`, juntas) son casi transparentes y salían como manchas negras con el material de máscara: `Scripts/capas_goma.py` las pasa a un material traslúcido (`M_Cat_Goma`). El importador ya hace las dos cosas.
- **Mástiles fuera del asfalto**: antes de poner un mástil se mira el material del suelo y, si es asfalto, se aparta más.
- **Trazado de Spa**: en la recta de meta y La Source la salida de boxes y un vial van pegados a la pista; allí el trazado sigue la capa de goma de la pista de carrera (`trazar_zonas` en `circuitos.py`).
- **HUD renovado**: letra propia (Roboto Bold Condensed, Black Italic para las cifras y Medium; los .ttf van en `Content/JuegoCarreras/UI/Fuentes` y se empaquetan como archivos sueltos). Mapa del circuito entero sin fondo, con línea fina, carril de boxes punteado, meta y un punto por coche con el color de su escudería (el tuyo, amarillo con pulso). Velocímetro con revoluciones en LEDs (verde, amarillo y rojo; el aviso de cambio lo da la barra de encima), marcha grande, velocidad en cifras cursivas y pastillas de DRS y PIT. Panel de neumático en cristal translúcido: neumático dibujado con la banda del compuesto, vida en grande, coche con sus 4 ruedas y compuestos de la próxima parada con su tecla.
- **Torre de posiciones**: una sola placa de cristal con cabecera (marca GP, sesión, vuelta e intervalo con el líder), posición sin caja (el líder en dorado), franja y emblema de la escudería, código, dorsal e intervalo; tu fila va en blanco.
- **Cronos por sector**: debajo del tiempo de vuelta, tres casillas S1–S3 (morado = mejor marca personal, verde = mejor que la vuelta anterior, amarillo = más lento) y un delta en vivo frente a tu mejor vuelta (verde si vas más rápido, rojo si no). La vuelta se divide en tercios por distancia desde la meta.
- **Alerón con DRS animado**: al abrir el DRS la aleta superior del alerón trasero gira sobre su borde de salida (unos 0,25 s, 28°) y se ve la ranura abierta; al frenar se cierra. La aleta es una malla aparte (`<coche>_Aleta`) que sacan `Scripts/blender/regenerar_f1.sh` + `Scripts/importar_aleta_f1.py`; la tienen Audi, Red Bull, Ferrari, Mercedes, Aston Martin, Cadillac y Alpine (en McLaren, Genérico y Concept el alerón es de una pieza). Prueba: `-AletaAbierta`.
- **Mapa con sectores y DRS**: la línea del circuito va teñida por sector, con una marca blanca en cada cambio, y una banda verde en las rectas de más de 350 m donde el trazado va a más de 250 km/h.
- **Ficha de boxes**: mismo cristal oscuro; cada compuesto es un neumático dibujado con su nombre y tecla.
- **Ruedas del pack**: cuelgan de la malla y un componente (`UGiroRuedasF1`, grupo PostUpdateWork) las coloca en cada fotograma después de la animación, con la posición del hueso (suspensión) y la dirección. El giro visual va aparte, limitado a 14° por fotograma: con el giro real (unos 130° por fotograma a 160 km/h) la llanta parecía saltar y el desenfoque de movimiento deformaba la cubierta. El AMR23, que no tiene las ruedas en secciones aparte, esconde sus ruedas con `HideBoneByName` y lleva también las del pack. `-MedirRuedas` escribe en `Saved/ruedas.txt` la altura, suspensión y giro de cada rueda por fotograma.
- **IA de tráfico**: cada bot mide a los demás sobre el trazado (distancia a lo largo de la pista y lateral), así que un coche en plena curva sigue contando como "delante". Mantiene una distancia de seguridad que crece con la velocidad y limita su velocidad a la que le deja frenar a tiempo detrás del otro. No gira hacia un coche que va a su lado y se separa si va pegado. Si queda enganchado a otro más de 4 s por debajo de 60 km/h, vuelve al checkpoint. Con 17 bots y 100 s, los contactos pasaron de 1070 a 19 en Monza y de 66 a 26 en Catalunya (`-MedirChoques` los apunta en `Saved/choques.txt`; `-IAAntigua` usa la versión anterior para comparar).
- **Pruebas en el juego empaquetado**: `-Carrera=Circuito_X` salta el menú; `-MedirFPS` escribe FPS y el coste por sistema (GameMode, bots, coches, HUD, minimapa) en `Saved/rendimiento.txt` (en Shipping, `%LOCALAPPDATA%/JuegoCarreras/Saved`). `-PruebaSinAnim`, `-PruebaSinSonido` y `-PruebaSinEfectos` apagan eso en los bots.

### Circuitos de Sketchfab (Monza, Spa, Sepang, Shanghai)

La configuración de cada circuito está en `Scripts/circuitos.py`: materiales del asfalto y de las líneas, semilla del trazado, lado del carril de boxes y zonas excluidas.

1. `python -P Scripts/convertir_glb_circuito.py <C> D:/PROYECTOS/JuegoCarreras`: hace un GLB más ligero en `Importar/<C>_glb`, con mallas en bloques de 250 m divididas en pista, suelo, árboles y muros, y escribe `materiales.json`.
2. `python -P Scripts/trazado_circuito.py <C> D:/PROYECTOS/JuegoCarreras`: sigue el asfalto (entre las líneas blancas si las hay) y saca la línea central, el ancho, la meta y el carril de boxes. Lo escribe en `trazado.json` y deja una imagen de control, `trazado.png`.
3. `importar_circuito.py` (editor, con la variable `CIRCUITO=<C>`):
   - importa las mallas, con colisión en pista, suelo y muros;
   - crea instancias de los materiales base de Catalunya;
   - crea el mapa `Circuito_<C>` con cielo, sol, luna, niebla y ciclo de día.
4. `carrera_circuito.py` (editor, `CIRCUITO=<C>`): coloca el trazado, 16 checkpoints, la salida, el carril de boxes y el box. El GameMode crea luego un box para cada coche y los mástiles de focos.

Los modelos de estos circuitos no traen postes de iluminación. Los focos son los mástiles del juego (`ALucesPista`), que se colocan siempre fuera del asfalto, detrás del primer muro o valla.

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

`-Bots=N`, `-DesgasteX=N` (multiplica el desgaste), `-HoraSalida=H`, `-CambioAuto`, `-CamaraInicial=N` (0-4 o 7), `-AcelMedir=X` (registra la aceleración), `-SinLuces`, `-MedirFPS`, `-SalirTras=s`, `-CapturaEn=a,b,c`, `-Jugadores=2`, `-Coche=`, `-PruebaParada` (parada con animación a los 7 s), `-SubirCada=s` (con `-MedirFPS -AcelMedir`, sube de marcha cada s segundos), `-VerMuroBoxes`, `-Lluvia` (fuerza la lluvia), `-CampeonatoPrueba=Q|C` (ronda 1 del campeonato: clasificación o carrera), `-FinalPrueba=T` (termina tu carrera a los T s), `-RepeticionPrueba` (abre la repetición al salir los resultados), `-SafetyCarEn=T`, `-AmarillaEn=T` (incidente de un bot), `-VerBot` (cámara detrás del bot que va primero), `-MedirSonido` (también registra el temblor de la cámara), `-PilotoPista` (conduce a los jugadores por el trazado; `-PilotoFactor=1.08` para ir pasado y ver las frenadas), `-MedirTirones`, `-PausaEn=T`, `-SinSonidoMotor`, `-SinAmbiente`, `-MenuPagina=N` (0 jugadores, 1 monoplaza, 2 carrera, 3 portada) y `-MenuJugadores=N`, `-MenuAjustes=N` y `-PausaAjustes=N` (abren los ajustes en el apartado N, en el menú o al pausar). En el menú, `-CapturaEn=s` y `-SalirTras=s` también funcionan.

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
| Cámara siguiente / anterior (6 vistas) | C / X | B / Cruceta ↓ |
| Mirar atrás (mantener) | B | Clic del stick izquierdo |
| Mostrar / ocultar retrovisor | V | Clic del stick derecho |
| DRS (solo F1, desde 100 km/h; se cierra al frenar) | E | X |
| Neumático blando / medio / duro (solo F1) | 1 / 2 / 3 | Cruceta ← ↑ → |
| Neumático intermedio / lluvia (solo F1) | 4 / 5 | Stick derecho ← / → |
| Pausa | P / Esc | Start |
| Menú: elegir fila / cambiar valor / aceptar / volver | W-S o ↑ ↓ / A-D o ← → / Enter / Esc | Cruceta / A / B |
| Ajustes: cambiar de apartado | Q / E | LB / RB |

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
- **Guía de curva en el HUD** (bajo el retrovisor, a más de 60 km/h): flechas hacia el lado de la curva
  (una, dos o tres según lo cerrada que sea), número de curva y distancia, y un **medidor de frenada** que se
  llena en los últimos 150 m antes del punto de frenada (verde → ámbar → rojo). A la derecha: los metros hasta
  ese punto, **FRENA** en rojo cuando toca (parpadea si vas muy pasado) con la velocidad recomendada debajo, o
  **A FONDO** si la curva no pide frenar. El punto de frenada sale del perfil de velocidades del trazado (el mismo
  que usan los bots: agarre en curva y frenada hacia atrás desde cada curva).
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
  - **"2026 Cadillac MAC-26"** por **Dave Love** (CC-BY 4.0).
    Fuente: https://sketchfab.com/3d-models/2026-cadillac-mac-26-95bcd37aa7c649779efc33b90b6c023e
  - **"2025 alpine A525"** por **Abu Saif** (https://sketchfab.com/abuhossain844), CC-BY 4.0.
    Fuente: https://sketchfab.com/3d-models/2025-alpine-a525-5f029644bc2d4eaebbec88712ea46dfa
  - **"Gulf Mclaren F1 2022 Car"** por **chwashere123** (https://sketchfab.com/chwashere123), CC-BY 4.0.
    Fuente: https://sketchfab.com/3d-models/gulf-mclaren-f1-2022-car-dabbf81921e94065bfadbb5fd1b2ee5b
  - Cambios: ruedas separadas y esqueleto de vehículo añadido (`Scripts/blender/preparar_f1.py`).

- Neumáticos de la ficha del garaje: **"F1 TYRES PACK 2022"** por **zordew** (Sketchfab), CC-BY 4.0. Se quitó el logotipo de la marca.
- Circuitos (todos por **Dave Love**, https://sketchfab.com/Tyler_Dave, CC-BY 4.0). Cambios: mallas agrupadas y simplificadas, materiales propios del juego, colisiones y elementos de carrera añadidos.
  - "Autodromo Nazionale Monza Circuit 2020 layout": https://sketchfab.com/3d-models/autodromo-nazionale-monza-circuit-2020-layout-25ed955115094de382935aa6d1a1e9c6
  - "Circuit de Spa-Francorchamps 2022 layout": https://sketchfab.com/3d-models/circuit-de-spa-francorchamps-2022-layout-ac681fbf548144498c130c3aa0adeb54
  - "Sepang International Circuit 2025 layout": https://sketchfab.com/3d-models/sepang-international-circuit-2025-layout-590bf243480e43f18e588a3908daa4df
  - "Shanghai International Circuit 2018 layout": https://sketchfab.com/3d-models/shanghai-international-circuit-2018-layout-4d3365f4de6442a5ae56e8807c518c4f
  - Nota: los modelos traen vallas publicitarias con marcas reales. Si el juego se distribuye, conviene sustituir esas texturas.
- Sonidos de motor (licencia **CC BY-SA 3.0**), grabaciones de **Edvvc** en Wikimedia Commons (Goodwood Festival of Speed):
  "Red Bull-Cosworth RB1 (2005)", "Brawn-Mercedes BGP 001 (2009)", "F1-start-echoing-in-the-grounds-of-Goodwood-House",
  "McLaren-Mercedes-MP4-23-2008-Chris-Goodwin" y "Red-Bull-Cosworth-STR1-2006-David-Coulthard"
  (https://commons.wikimedia.org/wiki/User:Edvvc). Cambios: recortados, nivelados y convertidos en bucles;
  los sonidos derivados (`Importar/Sonidos/F1/loops` y los `F1_Motor_*`, `F1_Cambio_*`, `F1_Reduccion_*` y `F1_Salida` de `Content/JuegoCarreras/Audio`) se distribuyen con la misma licencia CC BY-SA 3.0.
- Chirrido, pianos, pistola de boxes y lluvia: sintetizados para este proyecto (`Scripts/generar_sonidos.py`). Freno y petardeos: `Scripts/sonidos_freno_f1.py`. Las voces de la radio se generan con la voz del sistema de Windows (SAPI) y un filtro de radio.
- Coche de seguridad: el deportivo de las plantillas de vehículos de Unreal (`/Game/Vehicles/SportsCar`) con una barra de luces añadida.

## Monoplazas de F1 (`Content/F1`)

1. `Importar/F1/*.glb` → `Scripts/blender/preparar_f1.py` (Blender; argumentos `entrada.glb salida.fbx [escala]`, donde la escala es el largo total en m o, en negativo, la batalla en m: AMR23, Alpine y McLaren `-3.6`, genérico `-3.5`, Concept `5.6`) separa las ruedas (por material o, si el modelo viene horneado en una sola malla, buscando los neumáticos por su forma), crea los huesos
   `Root` + `Wheel_Front_Left/Right` + `Wheel_Rear_Left/Right` y exporta `Importar/F1/fbx/*.fbx`.
2. `Scripts/importar_f1.py` (Unreal) importa los FBX, pone los materiales PBR del .glb, crea la física
   (una caja en `Root`) y la animación de ruedas `ABP_F1_Chaos`.
   Después ejecuta `Scripts/asignar_materiales_f1.py`: vuelve a poner los materiales PBR en las ranuras
   (al limpiar los restos del import, Unreal las deja vacías y los F1 salen sin texturas), y
   `Scripts/uso_materiales_f1.py`: marca los materiales como "Used with Skeletal Mesh" (si no, fuera del
   editor los F1 salen grises).
3. Clases `ACocheF1Audi`, `ACocheF1RB22`, `ACocheF1Concept`, `ACocheF1Ferrari`, `ACocheF1W17`, `ACocheF1AMR23`, `ACocheF1Cadillac`, `ACocheF1Alpine`, `ACocheF1McLaren`, `ACocheF1Generico` (`Vehiculos/CocheF1.*`): 798 kg, 13.000 rpm,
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

Se cocinan los mapas `MenuPrincipal`, `Circuito_Catalunya`, `Circuito_Monza`, `Circuito_Spa`, `Circuito_Sepang` y `Circuito_Shanghai` (lista en `Config/DefaultGame.ini`). Prueba automática: `-MenuCorrer=3` arranca la carrera desde el menú a los 3 s.
