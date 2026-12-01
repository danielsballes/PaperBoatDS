# pm64-thor (PaperBoatDS): contexto para agentes

Port nativo **BYOR** (cada jugador aporta su propia ROM) de Paper Mario 64 para **Android en
consolas de doble pantalla**, empezando por la AYN Thor Max (pantalla superior de 1920×1080 a
16:9 y pantalla inferior de 1080×1240). No es un emulador: el código decompilado se compila de
forma nativa. El usuario es Daniel. Escríbele en español.

Plan completo y aprobado: [`docs/thor/PLAN.md`](docs/thor/PLAN.md). Léelo antes de empezar.

## Objetivos
- Texto en español. **ROM PAL** → inglés, alemán, francés, castellano (el de la ROM) y español
  neutro (un pack generado). **ROM US** → inglés y español neutro.
- Resolución interna escalable, 16:9, 30 fps (original) o 60 fps (interpolado).
- **Prioridad visual: mipmaps fieles.** Los degradados que el original consigue con LOD
  TEXEL0→TEXEL1 tienen que verse igual a cualquier resolución.
- Interfaz de Android al estilo de **peanuts-native** (solo la parte visual y de UX), con la
  segunda pantalla como panel o companion. Si no hay segunda pantalla, se juega en una sola.
- Importar y exportar partidas de Project64, RetroArch (mupen64plus-next, ParaLLEl) y M64Plus FZ.

## Repositorio
- Ruta local: `/home/daniel/proyectos/pm64-thor`, en la rama `main`.
- `origin` → `git@github.com:danielsballes/PaperBoatDS.git` (**privado**).
- `paperboat` → HarbourMasters/PaperBoat (el motor, CC0). Solo para `fetch`; el push está
  desactivado.
- `peanuts` → igawa6/peanuts-native (referencia de la interfaz, GPL-3.0-or-later). Solo para
  `fetch`; el push está desactivado.
- Submódulos: `external/libultraship` (fork de JeodC, rama `lus-converge`) y `external/torch`.
  Para la Fase 3 (mipmaps) habrá que hacer fork de libultraship o parchearla. Consúltalo con
  Daniel.
- Delta: worktree `84bdc7a2-a322-46d1-9889-1d4124aba60c` (repo PaperBoatDS). Para sincronizar
  hay que tener corriendo
  `delta worktree mount 84bdc7a2-a322-46d1-9889-1d4124aba60c ~/proyectos/pm64-thor --existing-checkout`.

## Reglas
- **Nunca uses `~/Paper Mario`.** Las ROMs válidas son las de `roms/`, que está en `.gitignore`
  y **nunca se suben** ni se copian fuera:
  - `roms/Paper Mario (USA).n64` y la copia normalizada `roms/baserom.us.z64` (SHA1 `3837f44cda784b466c9a2d99df70d77c322b97a0`)
  - `roms/Paper Mario (Europe) (En,Fr,De,Es).n64` y la copia normalizada `roms/baserom.pal.z64` (SHA1 `2111d39265a317414d359e35a7d971c4dfa5f9e1`)
  - Los `.n64` del usuario vienen con los bytes intercambiados (magic `37 80 40 12`).
- Ningún dato de la ROM va al repo, al APK ni a los tests.
- Antes de cualquier `git push`, de crear repos o PRs, o de cualquier acción visible fuera de la
  máquina, **pide confirmación a Daniel**.
- Daniel no tiene sudo sin contraseña. Si hace falta `apt`, pídele que lo ejecute él con
  `! sudo apt ...`.
- La máquina tiene 12 hilos y **14 GB de RAM, casi siempre ocupados**: compila con `-j4` y
  **siempre dentro de un cgroup con límite de memoria** (una compilación sin límite colgó el PC
  el 2026-11-30):
  `systemd-run --user --scope -p MemoryMax=6G -p MemorySwapMax=0 <comando>`. Para Gradle, añade
  `--no-daemon -Dorg.gradle.jvmargs=-Xmx2g -Pkotlin.compiler.execution.strategy=in-process`.
  Lanza las tareas largas en segundo plano y sigue trabajando mientras tanto.
- **Conventional Commits** obligatorios (commitlint con un hook de husky; ejecuta `npm install`
  si faltan los hooks). El tipo decide la versión: `fix` → patch, `feat` → minor. Se trabaja en
  ramas y se integra en `main`; semantic-release publica desde `main` (etiquetas `v*`, la primera
  será la 0.1.0). La versión vive en `CMakeLists.txt` y nunca se toca a mano.
- Calidad: C/C++ → clang-format 21.1.8 (estilo WebKit de upstream, solo `src/port` y `tests/`),
  clang-tidy y GoogleTest en `tests/` (con `-Werror`, ASan y UBSan). Kotlin → ktlint, detekt y
  JUnit. Detalles en [`CONTRIBUTING.md`](CONTRIBUTING.md). Lo nuevo con lógica va con tests (TDD).
- Commits con el pie de autoría que indique el entorno.

## Entorno ya instalado
- Paquetes de sistema: cmake 4.2, ninja, gcc 15, JDK 17, SDL2, GLEW, libpng, spdlog, fmt 10,
  tinyxml2, nlohmann-json, boost, ogg/vorbis, libzip.
- Android SDK en `~/Android` (licencias aceptadas por Daniel): platform-tools, `platforms;android-36`,
  `build-tools;36.1.0`, `ndk;30.0.15729638` y `cmake;3.31.6`. Para Gradle, crea
  `android/local.properties` con `sdk.dir=/home/daniel/Android`, o exporta `ANDROID_HOME`.

## Estado (2026-11-30)
- Fase 0 casi terminada:
  - Hecho: clon, remotos, repo privado con push, Delta, ROMs verificadas y SDK instalado.
  - `cmake --preset ninja-release` configura bien. El build sale en `build/ninja-release/` y su
    log en `build/linux-build.log`.
  - Arreglo local en `include/macros.h`: incluye `<spdlog/fmt/fmt.h>` antes de definir
    `PACKED`, porque fmt ≥ 10 usa `PACKED` como parámetro de plantilla. Upstream no lo ve
    porque compila con el fmt 9 de Ubuntu 24.04. Ya tiene commit.
  - **La compilación de Linux con ese arreglo termina sin errores**: genera
    `build/ninja-release/Paperboat` (44 MB) y `paperboat.o2r`. Para recompilar:
    `cmake --build --preset ninja-release -j4`.
- Siguiente paso: arrancar PaperBoat en Linux con `roms/baserom.us.z64`, compilar el APK
  (`cd android && ./gradlew assembleDebug`) y probarlo en la Thor (`adb install`).

## Hallazgos técnicos
- ~~El hash de la ROM no se normaliza.~~ **Resuelto** con `src/port/rom/RomFormat` (detecta el
  orden de bytes por el magic y normaliza a z64 antes del hash). Contexto original:
  `GameExtractor::DetectVersion()` (en
  `src/port/extractor/GameExtractor.cpp`) usa `Companion::CalculateHash()` (en
  `external/torch/src/Companion.cpp:2493`) sobre los bytes tal cual. Con un `.v64` o `.n64` sale
  un hash que no coincide. Tarea de la Fase 1: detectar el magic (`80371240` z64, `37804012`
  v64, `40123780` n64) y convertir a z64 en memoria antes de calcular el hash.
- **Mipmaps:** `external/libultraship/src/fast/interpreter.cpp`, en torno a la línea 2233.
  `G_CCMUX_LOD_FRACTION` con `G_TL_LOD` usa un truco de distancia pensado para Super Mario 64.
  Hay que calcular un LOD real por píxel en el shader (`dFdx`/`dFdy`) escalado al espacio nativo
  de 320×240. El juego usa `extraTiles = 1` (mipmap) en `include/common_structs.h`.
- **PAL:** `config.yml` solo tiene el SHA1 de la US. Para la PAL hay que añadir su entrada y
  crear `assets/yaml/pal/`, con los offsets sacados de `ver/pal/splat.yaml` de pmret/papermario.
  StarHaven (SecondaryLifer/StarHaven, Apache-2.0) ya mapea los mensajes EU→US (secciones 08 y
  2E) y tiene language packs (`port/3ds/tools/make_langpack.py`, `docs/language_packs.md`).
- **Partidas:** `src/port/save/SaveConverter.cpp` ya importa partidas de FlashRAM buscando la
  firma `"Mario Story 006"` y probando los dos órdenes de bytes. En Android ya existen
  `SavesActivity.kt` y `SaveStore.kt`. Falta la exportación, la PAL y la interfaz.
- **Android:** el APK ya existe (`android/`, solo arm64). `LauncherActivity.kt` descomprime
  `gamedata.zip`, pide la ROM y ejecuta Torch. Guía: `docs/android-ios-web.md`.
- **Peanuts (solo interfaz):** las piezas útiles están en
  `android/app/src/main/java/dev/peanuts/`: `ui/`, `settings/`, `CompanionPresentation.java` y
  `display/RunningDisplayPolicy.java`. Si se copia código suyo, la app pasa a ser
  GPL-3.0-or-later; hay que añadir `NOTICE.md`.
- En la Thor, el sistema trata la pantalla superior como la principal. En la Pocket DS y la
  Retroid Dual es al revés, así que hay que permitir intercambiarlas.
