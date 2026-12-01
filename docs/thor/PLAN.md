# Plan: port nativo de Paper Mario 64 para Android de doble pantalla (AYN Thor Max)

## Contexto

Daniel quiere jugar Paper Mario 64 en español en su AYN Thor Max (Android, clamshell: pantalla
superior de 1920×1080 a 16:9 y pantalla inferior de 1080×1240) con un port nativo del tipo
"trae tu propia ROM" (BYOR): la app pide la ROM, extrae los recursos y la juega de forma
nativa, sin emulación. Requisitos: más resolución interna, 16:9, 30 o 60 fps, compatibilidad
con otras consolas de doble pantalla y, por encima de todo, **mantener los degradados que el
juego original consigue con mipmaps**.

Lo que ya está comprobado (todo en solo lectura):
- **ROMs:** Daniel proporcionará sus propios dumpeos de la **US** y de la **PAL**. El archivo
  `~/Paper Mario` **no se usa**. Al recibir cada dumpeo, se comprueba su SHA1 en formato z64
  contra los de pmret: US `3837f44c…`, PAL `2111d392…`. Se aceptan `.z64`, `.v64` y `.n64`
  (se normalizan con byte-swap). La PAL trae inglés, alemán, francés y castellano. Los dumpeos
  van en `~/proyectos/pm64-thor/roms/`, que está en `.gitignore` y nunca se sube.
- **PaperBoat** (HarbourMasters/PaperBoat, CC0, sobre libultraship + Torch) ya compila un
  **APK arm64** con un lanzador BYOR (`LauncherActivity` → selector de documentos → Torch genera
  `pm64.o2r` en el dispositivo). Limitación: **solo reconoce la ROM US** (en `config.yml` solo
  está el SHA1 de la US). Con el dumpeo US de Daniel se valida todo desde el principio, y el
  soporte PAL se añade después.
- **StarHaven** (port para 3DS, Apache-2.0) ya resolvió PAL+US desde la misma base: une los
  mensajes de la EU con los ids de la US (las secciones 08 y 2E), tiene language packs
  (`port/3ds/tools/make_langpack.py`, `source/n64_shim/langpack.c`,
  `docs/language_packs.md`) y una pantalla inferior (`source/platform/bottom_screen.c`,
  `hud_info.c`, `journal.c`). Lo usaremos como referencia y le daremos crédito según su
  NOTICE.
- **Riesgo con los mipmaps confirmado:** en libultraship (`src/fast/interpreter.cpp`, en torno a
  la línea 2233), `G_CCMUX_LOD_FRACTION` con `G_TL_LOD` es un **truco basado en la distancia
  pensado para Super Mario 64** ("Bowser - Peach painting"). No emula el LOD por píxel del RDP.
  Paper Mario hace la interpolación TEXEL0→TEXEL1 por LOD (`extraTiles = 1` mipmap en
  `include/common_structs.h`), así que hoy esos degradados no salen como en el original.
- La CLI de **Delta 0.29.1 ya está instalada** (`~/.local/bin/delta`) y con sesión iniciada
  (cuenta danielsballes). No hay que instalar nada.
- Máquina: 12 hilos y 14 GB de RAM (casi toda en uso). No hay Java, Android SDK, cmake ni ninja.

## Decisiones tomadas

- Motor: **PaperBoat** (libultraship + Torch, CC0). **LUS = libultraship**: la capa que
  sustituye al hardware de la N64. Incluye el renderizador Fast3D (de N64 a OpenGL), el audio,
  la entrada, los archivos `.o2r`, el menú interno y `paperboat.cfg.json`. **Torch** es el
  extractor que convierte la ROM en `pm64.o2r`.
- Interfaz de la app Android: **la de peanuts-native** (igawa6/peanuts-native, GPL-3.0-or-later),
  solo como base visual y de interfaz. Se toma su estilo de biblioteca con portadas, la página de
  cada juego (imagen y velocidad, partidas, almacenamiento), los Ajustes por secciones con
  buscador, Ajustes › Pantallas (intercambiar pantallas), el panel dentro del juego y la
  presentación en la segunda pantalla (`dev/peanuts/CompanionPresentation.java`,
  `display/RunningDisplayPolicy.java`, `ui/*`, `settings/*`). **No** usamos nada de Switch:
  recompilador, claves, firmware, NVN ni Vulkan. Si copiamos código suyo, la app pasa a ser
  GPL-3.0-or-later; es compatible con CC0 y con Apache-2.0, y lo indicaremos en `NOTICE.md`.
- Repositorio: **repo nuevo y privado `pm64-thor`** en el GitHub de Daniel, clonado en
  **`~/proyectos/pm64-thor`**, con remotos de solo lectura `paperboat` (motor) y `peanuts`
  (referencia de la interfaz). No es un fork de GitHub, porque un fork no puede ser privado.
- Idiomas: **ROM PAL → inglés, alemán, francés, castellano y español neutro. ROM US → inglés y
  español neutro.**

## Fase 0: preparar el entorno
1. `git clone --recursive https://github.com/HarbourMasters/PaperBoat ~/proyectos/pm64-thor`.
   Se renombra `origin` a `paperboat` y se añade `peanuts`
   (`https://github.com/igawa6/peanuts-native`, solo `fetch`). Después,
   `gh repo create pm64-thor --private --source . --push` como `origin` (este paso lo
   confirmaré contigo antes de hacerlo). Se trabaja en la rama `main`.
2. Delta: `delta worktree create` dentro del repositorio (antes revisaré su `--help`) y
   `delta thread` para compartir la sesión colaborativa.
3. Herramientas de desarrollo: JDK 17, Android cmdline-tools, NDK 30.0.15729638 y CMake ≥ 3.30
   (con el SDK manager, dentro de `~/Android`), además de cmake, ninja y las dependencias de
   compilación de Linux (`docs/BUILDING.md`). Compilaremos con `-j4` por la RAM.
4. Compilar primero la **versión de escritorio para Linux** (para iterar rápido) y luego el APK
   sin cambios, y **jugar con el dumpeo US** para tener una referencia que funciona.

## Fase 1: soporte de la ROM PAL
- El lanzador acepta `.z64`, `.v64` y `.n64`, y normaliza la ROM a z64 antes de calcular el hash.
- Añadir `2111d39…` a `config.yml` con `path: ./assets/yaml/pal`. Generar `assets/yaml/pal/*`
  desde los YAML de la US, cambiando los offsets con los segmentos de `ver/pal/splat.yaml` y
  los símbolos `ver/pal/symbol_addrs.txt` de pmret. Se comprueba cada recurso comparándolo con
  el binario de la US.
- El código del juego sigue siendo el de la US. Las diferencias de la PAL (mensajes por idioma,
  menú de idioma en la selección de archivo, gráficos con texto por idioma como el título o los
  carteles de capítulo) se manejan con un indicador `gRomRegion`/`gGameLanguage` **en tiempo de
  ejecución**, no con `#ifdef VERSION_PAL`. Usaremos la tabla EU→US de StarHaven como guía.
- Ventaja extra: se juega a la velocidad de la US (30/60) y no a la lógica de 50 Hz de la PAL.

## Fase 2: sistema de idiomas
- Un selector de "Texto del juego" en el menú de LUS que guarda la opción en `paperboat.cfg.json`.
  Se filtra según la región de la ROM: la PAL muestra EN, DE, FR, ES y ES-neutro; la US, EN y
  ES-neutro.
- Los idiomas de la PAL se extraen de la propia ROM. El neutro es un **language pack** con el
  formato de StarHaven (ids de la US) que lee `dma_load_msg` (en `src/msg.c`) antes de usar la
  ROM.
- Herramienta `tools/neutral/`: extrae los `.msg` de la US, los traduce con un LLM conservando los
  códigos de control (`[Var]`, `[End]`, colores, pausas), valida longitudes (búferes de 1024 y de
  256 en los créditos) y glifos, y lo compila con el compilador `msg` de la decompilación. Habrá
  una revisión humana por secciones.
- Revisar que la fuente de la **ROM US** tenga `ñ ¿ ¡ á é í ó ú`. Si le faltan, el pack traerá
  glifos propios.
- Aspecto legal: el APK no lleva ningún dato de la ROM. El pack neutro es una traducción de fans
  y se distribuye aparte, como los packs de StarHaven.

## Fase 3: mipmaps fieles (prioridad máxima en calidad visual)
- En el shader GL de libultraship (Fast3D), cuando `G_TL_LOD` está activo y el combinador usa
  `LOD_FRACTION`: calcular el LOD por píxel con `dFdx/dFdy` de las coordenadas de textura,
  **escaladas al espacio nativo de 320×240** (es decir, divididas por el factor de resolución
  interna). Así el degradado se ve igual a 1080p que en el N64. Después se aplica la fórmula del
  RDP (`lod_frac`, tile base + nivel, interpolación entre TEXEL0 y TEXEL1).
- Se elimina el truco de distancia de Super Mario 64 solo para PM64 (con una opción del juego,
  para no romper otros proyectos de LUS).
- Desactivar cualquier mipmapping automático de GL o filtrado anisotrópico en esas texturas.
- Antes, confirmar si la rama `lus-converge` de JeodC ya cambió algo de esto.

## Fase 4: opciones gráficas
- Comprobar y exponer lo que ya trae LUS/PaperBoat: resolución interna (escala ×N), relación de
  aspecto 16:9 con el HUD anclado a los bordes, y fps de 30 (original) o 60 (interpolación de
  fotogramas de LUS).
- Ajustes por defecto para la Thor: 16:9, resolución interna 1080p y 60 fps.

## Fase 5: interfaz de Android al estilo Peanuts y doble pantalla
- Sustituir el `LauncherActivity` básico de PaperBoat por una interfaz basada en la de Peanuts:
  - Inicio: tarjeta del juego. Si no hay ROM, el botón pide el archivo; si la hay, «Build» lanza
    Torch con una barra de progreso, y al terminar aparece «Jugar». El registro de la
    compilación se puede compartir.
  - Página del juego: Imagen (resolución interna, 16:9 o 4:3, 30 o 60 fps, filtrado), Idioma
    (según la región de la ROM), Partidas (copia de seguridad, restaurar, importar `.fla`/`.srm`)
    y Almacenamiento (volver a compilar el `.o2r`).
  - Ajustes por secciones (App, Pantallas, Controles) y el panel dentro del juego para cambiar
    opciones sin salir.
  - Lo que el motor tiene en `paperboat.cfg.json` se lee y se escribe desde Kotlin, para que la
    interfaz de Android y el menú de LUS no se contradigan.
- Usar `DisplayManager` para detectar una segunda pantalla y mostrar en ella un `Presentation`
  con una interfaz nativa en Kotlin. Se alimenta de un puente JNI ligero que lee el estado del
  juego: PV/PF/PE, mapa, compañero, objetos y bitácora (ideas tomadas de la pantalla inferior de
  StarHaven).
- Opción para elegir qué pantalla muestra el juego: en la Thor la principal es la superior, y en
  la Pocket DS y la Retroid Dual es al revés. Modos de la segunda pantalla: panel, controles
  táctiles o apagada. Si no hay segunda pantalla, se juega normal en una sola.
- Controles: el mando integrado vía SDL, con una asignación por defecto para la Thor.

## Fase 6: importar y exportar partidas de emuladores
- Punto de partida: `src/port/save/SaveConverter.cpp` de PaperBoat (`ImportFromFlash`). Busca
  la firma de partida del juego en el archivo y prueba los dos órdenes de palabra, así que ya
  cubre `.fla` (FlashRAM de 128 KB) y `.srm` de RetroArch/mupen64plus, donde la FlashRAM va
  dentro del bloque combinado. Android ya tiene `SavesActivity.kt` y `SaveStore.kt`.
- Lo que hay que añadir:
  - Partidas de la **PAL**: comprobar que su estructura de guardado coincide con la de la US.
    Si cambia, usar como referencia la conversión de StarHaven (`pm3ds_save_import.h`,
    `os_flash.c` y `port/3ds/web/converter/`).
  - Partidas de **M64Plus FZ** (`.fla` de mupen64plus en Android) y de los núcleos de RetroArch
    **mupen64plus-next y ParaLLEl-N64**. Verificarlo con archivos reales de cada uno.
  - **Exportar** de vuelta a `.fla` o `.srm`, para seguir la partida en un emulador.
  - Interfaz en la pestaña **Partidas** de la página del juego (estilo Peanuts): elegir el
    archivo con el selector de Android, ver una vista previa de cada ranura (nombre, capítulo,
    tiempo de juego), elegir ranura de origen y de destino, y hacer una copia automática de la
    partida actual antes de sobrescribirla.
- Tests: una prueba de ida y vuelta (importar y exportar debe dar los mismos bytes en las
  ranuras) con partidas de prueba creadas por nosotros, nunca con datos de la ROM.

## Archivos clave
- `config.yml`, `assets/yaml/pal/` (nuevos), `android/app/src/main/java/.../LauncherActivity`
- `src/msg.c`, `src/filemenu/*`, `port/` (menú y ajustes)
- `external/libultraship/src/fast/interpreter.cpp` y el shader GL de Fast3D
- `android/app/`: la interfaz nueva adaptada de `peanuts/android/app/src/main/java/dev/peanuts/`
  (`ui/`, `settings/`, `CompanionPresentation.java`, `display/RunningDisplayPolicy.java`), el
  panel del juego y el puente JNI de estado, más un `NOTICE.md` con las licencias

## Verificación
- Fase 0: el binario de Linux y el APK se compilan sin modificaciones, y el juego arranca con el
  dumpeo US.
- Fase 1: con el dumpeo PAL de Daniel, Torch genera `pm64.o2r` y el juego arranca en Linux y en la Thor
  (`adb install` + `adb logcat`). Recorrido: título → selección de archivo → Goomba Village →
  una batalla.
- Fase 2: cambiar entre los 5 idiomas en caliente. Ningún mensaje se corta ni muestra glifos
  rotos (con un script que recorre todos los ids).
- Fase 3: comparar capturas en zonas con degradados mipmap contra un emulador preciso
  (ares/paraLLEl-RDP) en 1× y 4×. El degradado debe ser el mismo.
- Fase 6: importar una partida real de Project64, de RetroArch y de M64Plus FZ (US y PAL), seguir
  jugando en el port, exportarla y abrirla otra vez en el emulador.
- Fases 4 y 5: probar en la Thor Max el 16:9 a 1080p, 30 y 60 fps estables, la segunda pantalla
  y el modo de una sola pantalla.
