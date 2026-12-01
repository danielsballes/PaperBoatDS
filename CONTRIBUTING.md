# Cómo contribuir a PaperBoatDS

## Puesta en marcha

```sh
npm install                      # commitlint, semantic-release y los hooks de git (husky)
pipx install clang-format==21.1.8
sudo apt install clang-tidy      # o pipx install clang-tidy==21.1.6
```

`npm install` activa dos hooks:

- **commit-msg**: rechaza los mensajes que no siguen Conventional Commits.
- **pre-commit**: comprueba el formato de los ficheros C/C++ que vas a commitear en `src/port`
  y `tests/`. Si fallan, ejecuta `./run-clang-format.sh` y vuelve a añadirlos.

## Mensajes de commit: Conventional Commits

```
<tipo>(<ámbito opcional>): <resumen en imperativo, en inglés>

<cuerpo opcional: el porqué del cambio>
```

| Tipo | Para qué | Versión |
|---|---|---|
| `feat` | Funcionalidad nueva | minor (0.1.0 → 0.2.0) |
| `fix` | Corrección de un fallo | patch (0.1.0 → 0.1.1) |
| `perf` | Mejora de rendimiento | patch |
| `docs`, `style`, `refactor`, `test`, `build`, `ci`, `chore` | Lo demás | ninguna |
| `feat!:` o un pie `BREAKING CHANGE:` | Cambio incompatible | major |

Ámbitos habituales: `android`, `extractor`, `render`, `save`, `lang`, `ui`, `build`, `ci`, `deps`.

Ejemplos: `feat(extractor): accept PAL ROM`, `fix(render): keep LOD fraction at 4x`.

> Mientras estemos en 0.x, un cambio incompatible saltaría directamente a **1.0.0**. Reserva
> `!` y `BREAKING CHANGE` para cuando queramos declarar la primera versión estable.

Los commits que llegan al hacer merge de upstream (PaperBoat) no se validan: siguen sus
propias convenciones.

## Versiones y releases (semantic-release)

Cada push a `main` ejecuta `.github/workflows/release.yml`:

1. semantic-release revisa los commits desde la última etiqueta `v*` y calcula la versión.
2. Si hay algo que publicar, compila el APK con esa versión.
3. Escribe la versión en `CMakeLists.txt` (la única fuente; de ahí salen el nombre de la build y
   el `versionName`/`versionCode` de Android) y en `CHANGELOG.md`, hace un commit
   `chore(release): X.Y.Z`, crea la etiqueta `vX.Y.Z` y publica el release en GitHub con el APK.

Nunca se cambia la versión a mano.

## Calidad del código

### C y C++ (`src/port`, `tests/`)

- **Formato:** clang-format 21.1.8 con el `.clang-format` de upstream (base WebKit, 4
  espacios, 120 columnas). El C decompilado del juego (`src/*.c`) no se formatea.
- **Análisis estático:** clang-tidy con `.clang-tidy`, sobre el código que tiene tests.
- **Tests unitarios:** GoogleTest + CTest en `tests/`, un proyecto CMake independiente que
  compila en segundos sin el motor:

  ```sh
  cmake -S tests -B build/tests -G Ninja -DPAPERBOAT_TESTS_CLANG_TIDY=ON
  cmake --build build/tests -j4
  ctest --test-dir build/tests --output-on-failure
  ```

  Se compila con `-Werror`, AddressSanitizer y UBSan. La lógica que merezca tests va en
  módulos pequeños y sin dependencias del motor dentro de `src/port` (por ejemplo,
  `src/port/rom/RomFormat`), y se añade a `paperboat_testable` en `tests/CMakeLists.txt`.

### Kotlin (`android/`)

```sh
cd android
./gradlew ktlintFormat                         # corrige el estilo
./gradlew ktlintCheck detekt testDebugUnitTest
```

- **Estilo:** ktlint (`intellij_idea`, 120 columnas; está en `.editorconfig`).
- **Análisis estático:** detekt (`android/config/detekt/detekt.yml`).
- **Tests unitarios:** JUnit 4 en `android/app/src/test/`, sobre la JVM.

### Regla de oro: ningún dato de la ROM

Ni en el repo, ni en el APK, ni en los tests. Los tests construyen entradas sintéticas.

## CI

| Workflow | Cuándo | Qué hace |
|---|---|---|
| `quality.yml` | Cada push y cada PR | commitlint, tests de C++ con clang-tidy, ktlint, detekt y tests de Kotlin |
| `clang-format.yml` | Cada PR | Formato de `src/port` y `tests/` |
| `build.yml` | Push a `main` y PR | Compila Linux y Android. Para Windows, macOS, iOS y web, lánzalo a mano con «all platforms» |
| `release.yml` | Push a `main` | semantic-release y el APK |

El repo es privado y los minutos de Actions cuentan (los de macOS, ×10), así que las
plataformas que no usamos solo se compilan a mano.

## Compilar en esta máquina

La RAM es justa. Compila con `-j4` como mucho y, para compilaciones largas, limita la memoria
para que un pico no cuelgue el PC:

```sh
systemd-run --user --scope -p MemoryMax=6G -p MemorySwapMax=0 cmake --build --preset ninja-release -j4
```
