# Contributing to PaperBoatDS

Everything in the repo and on GitHub is written in English: code, comments, tests, docs,
commit messages and PRs.

## Setup

```sh
npm install                      # commitlint, semantic-release and the git hooks (husky)
pipx install clang-format==21.1.8
sudo apt install clang-tidy      # or: pipx install clang-tidy==21.1.6
```

`npm install` enables two hooks:

- **commit-msg** rejects messages that don't follow Conventional Commits.
- **pre-commit** checks the formatting of the staged C/C++ files in `src/port` and `tests/`. If
  it fails, run `./run-clang-format.sh` and stage the result.

## Commit messages: Conventional Commits

```
<type>(<optional scope>): <imperative summary>

<optional body: why the change was made>
```

| Type | For | Release |
|---|---|---|
| `feat` | A new feature | minor (0.1.0 → 0.2.0) |
| `fix` | A bug fix | patch (0.1.0 → 0.1.1) |
| `perf` | A performance improvement | patch |
| `docs`, `style`, `refactor`, `test`, `build`, `ci`, `chore` | Everything else | none |
| `feat!:` or a `BREAKING CHANGE:` footer | An incompatible change | major |

Usual scopes: `android`, `extractor`, `render`, `save`, `lang`, `ui`, `build`, `ci`, `deps`.

Examples: `feat(extractor): accept PAL ROM`, `fix(render): keep LOD fraction at 4x`.

> While we are on 0.x, a breaking change jumps straight to **1.0.0**. Keep `!` and
> `BREAKING CHANGE` for when we want to declare the first stable version.

Commits merged in from upstream (PaperBoat) are not linted: they follow its own conventions.

## Branches and pull requests

Work on a branch and open a PR into `main`; GitHub fills the description from
`.github/pull_request_template.md`. Merge only once every check is green: the repo is on GitHub
Free, which can't enforce required checks on a private repository.

Commits carry no AI co-author trailers. A PR description may note that it was generated with
Claude Code.

## Versions and releases (semantic-release)

Every push to `main` runs `.github/workflows/release.yml`:

1. semantic-release reads the commits since the last `v*` tag and works out the version.
2. If there is something to release, the APK is built with that version.
3. The version is written to `CMakeLists.txt` (the single source: the build name and Android's
   `versionName`/`versionCode` come from it) and to `CHANGELOG.md`, committed as
   `chore(release): X.Y.Z`, tagged `vX.Y.Z` and published as a GitHub release with the APK.

Never change the version by hand.

The release notes and `CHANGELOG.md` list every commit since the previous release, grouped by
type (Features, Bug Fixes, Documentation, Tests, Build System, CI…), so write commit subjects
that make sense to someone reading the changelog. Only `feat`, `fix`, `perf` and breaking
changes trigger a release; the other types are listed in the next one.

### APK signing

Release APKs are signed with the keystore in the `KEYSTORE_BASE64`, `KEYSTORE_PASSWORD`,
`KEY_ALIAS` and `KEY_PASSWORD` repository secrets. Without them, every build gets a different
debug key and can't be installed over the previous one. Locally, `android/key.properties`
(gitignored, like `*.jks`) takes `storeFile`, `storePassword`, `keyAlias` and `keyPassword`.
Keep a backup of the keystore and its password: losing them means no more updates.

## Code quality

### C and C++ (`src/port`, `tests/`)

- **Formatting:** clang-format 21.1.8 with upstream's `.clang-format` (WebKit-based, 4 spaces,
  120 columns). The decompiled game C (`src/*.c`) is not formatted.
- **Static analysis:** clang-tidy with `.clang-tidy`, over the code under test.
- **Unit tests:** GoogleTest + CTest in `tests/`, a standalone CMake project that builds in
  seconds without the engine:

  ```sh
  cmake -S tests -B build/tests -G Ninja -DPAPERBOAT_TESTS_CLANG_TIDY=ON
  cmake --build build/tests -j4
  ctest --test-dir build/tests --output-on-failure
  ```

  It builds with `-Werror`, AddressSanitizer and UBSan. Logic worth testing goes into small
  modules under `src/port` with no engine dependencies (e.g. `src/port/rom/RomFormat`) that are
  listed in `paperboat_testable` in `tests/CMakeLists.txt`.

### Kotlin (`android/`)

```sh
cd android
./gradlew ktlintFormat                          # fix style
./gradlew ktlintCheck detekt testDebugUnitTest
```

- **Style:** ktlint (`intellij_idea`, 120 columns; set in `.editorconfig`).
- **Static analysis:** detekt (`android/config/detekt/detekt.yml`). `detekt-baseline.xml` only
  holds findings in the launcher inherited from upstream; never regenerate it to silence new
  ones.
- **Unit tests:** JUnit 4 in `android/app/src/test/`, on the JVM.
- `-Ppaperboat.jvmOnly` leaves the native build out of the configuration, so these checks run
  without the NDK (CI uses it). Never pass it when building an APK.

### Python (`tools/pal`)

```sh
cd tools/pal
pip install --user ruff==0.17.6 mypy==2.4.1 types-PyYAML==6.0.12.20261122 pyyaml==6.0.4
ruff format . && ruff check --fix .              # fix format and lint
ruff format --check . && ruff check . && mypy
python3 -m unittest discover -s tests
```

- **Format and lint:** ruff (120 columns; rules in `tools/pal/pyproject.toml`).
- **Types:** mypy, standard mode.
- **Unit tests:** `unittest`, on synthetic ROMs, never game data.
- Only `tools/pal`: the rest of `tools/` is the decomp's, kept as upstream has it.

### On the device (AYN Thor)

CI can't run the game on a device, so nothing Android is done until it has been checked on the
Thor. With the Thor connected over USB (debugging on) and the game data already generated once
in the app:

```sh
tools/thor-smoke.sh path/to/Paperboat.apk   # or no argument to test what is installed
```

It installs the APK over the current one (same key, so saves survive), runs the game, takes four
screenshots and collects `logcat` and this run's part of `Paperboat.log` into
`build/thor-smoke/<timestamp>/`. The report flags a crash, an engine stall, a silent audio
backend and an unmapped controller. Garbage textures show up in no log: look at the screenshots.

### Golden rule: no ROM data

Not in the repo, not in the APK, not in the tests. Tests build synthetic inputs.

## CI

| Workflow | When | What |
|---|---|---|
| `quality.yml` | Every push and PR | commitlint, C++ tests with clang-tidy, ktlint, detekt and Kotlin tests, ruff, mypy and Python tests |
| `clang-format.yml` | Every PR | Formatting of `src/port` and `tests/` |
| `build.yml` | Pushes to `main` and PRs | Builds Linux and Android. Run it by hand with "all platforms" for Windows, macOS, iOS and web |
| `release.yml` | Pushes to `main` | semantic-release and the APK |
| `upstream-watch.yml` | Mondays | Opens an issue listing the week's upstream issues and PRs (PaperBoat, YlPorts' Android port, libultraship on our platforms) |
| `ndk-update.yml` | 1st of each month | If Google has a newer stable NDK, pushes a `deps/ndk-<version>` branch, starts its build and opens a PR (an issue if Actions may not open PRs). Merge only after `tools/thor-smoke.sh` passes on the device |

Dependabot (`.github/dependabot.yml`) opens one grouped PR a month each for GitHub Actions, Gradle and npm, with `ci(deps)` / `build(deps)` commits that never cut a release. Submodules are left out on purpose: libultraship and Torch are updated by hand.

The repo is private and Actions minutes are metered (macOS ten times over), so the platforms
we don't target are only built on demand.

## Building on this machine

RAM is tight. Build with `-j4` at most and cap the memory of long builds so a spike can't
freeze the PC:

```sh
systemd-run --user --scope -p MemoryMax=6G -p MemorySwapMax=0 cmake --build --preset ninja-release -j4
```
