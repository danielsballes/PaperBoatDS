# pm64-thor (PaperBoatDS): context for agents

A native **BYOR** (bring your own ROM) port of Paper Mario 64 for **dual-screen Android
handhelds**, starting with the AYN Thor Max (1920×1080 16:9 top screen, 1080×1240 bottom
screen). Not an emulator: the decompiled code is compiled natively. The user is Daniel.

**Language:** everything that goes into the repo or GitHub is **English**: code, comments,
tests, docs, commit messages, PR titles and descriptions. Chat with Daniel in Spanish.

Full approved plan: [`docs/thor/PLAN.md`](docs/thor/PLAN.md). Read it before starting.

## Goals
- Game text: **PAL ROM** → English, German, French and Castilian Spanish (the ROM's); **US ROM**
  → English. Other languages come from **custom language packs** that users make from their own
  ROM and import (Phase 2, decided 2026-12-09); the project ships no translations.
- Scalable internal resolution, 16:9, 30 fps (original) or 60 fps (interpolated).
- **Visual priority: faithful mipmaps.** The gradients the original gets from TEXEL0→TEXEL1 LOD
  must look the same at any resolution.
- An Android UI in the style of **peanuts-native** (look and UX only), as two apps: the game
  port and its build manager (Phase 5). The second screen works as a panel or companion.
  Without a second screen, the game plays on one.
- Import and export saves from Project64, RetroArch (mupen64plus-next, ParaLLEl) and M64Plus FZ.

## Repository
- Local path: `/home/daniel/proyectos/pm64-thor`.
- `origin` → `git@github.com:danielsballes/PaperBoatDS.git` (public). A ruleset on `main`
  requires pull requests (squash only) and the Linux, Android, C++, Kotlin, clang-format and
  Conventional commits checks. A required check must always report: skip a job with `if:`
  (skipped counts as passed), never a whole workflow with `paths`/`paths-ignore`, or the PR
  stays blocked (see the `changes` job in `build.yml`).
- `paperboat` → HarbourMasters/PaperBoat (the engine, CC0; default branch `develop`). Fetch
  only; push is disabled.
- `peanuts` → igawa6/peanuts-native (UI reference, GPL-3.0-or-later). Fetch only; push is
  disabled.
- Submodules: `external/libultraship` (JeodC's fork, branch `lus-converge`) and
  `external/torch`. Phase 3 (mipmaps) will need a libultraship fork or patch; check with Daniel.
- Delta: worktree `84bdc7a2-a322-46d1-9889-1d4124aba60c` (PaperBoatDS repo). Syncing needs
  `delta worktree mount 84bdc7a2-a322-46d1-9889-1d4124aba60c ~/proyectos/pm64-thor --existing-checkout`
  running. The mounted checkout can lag behind the worktree: don't build from it to verify
  worktree changes.

## Rules
- **Never use `~/Paper Mario`.** The valid ROMs are in `roms/`, which is gitignored and
  **never pushed** or copied elsewhere:
  - `roms/Paper Mario (USA).n64` and the normalised copy `roms/baserom.us.z64` (SHA1 `3837f44cda784b466c9a2d99df70d77c322b97a0`)
  - `roms/Paper Mario (Europe) (En,Fr,De,Es).n64` and the normalised copy `roms/baserom.pal.z64` (SHA1 `2111d39265a317414d359e35a7d971c4dfa5f9e1`)
  - Daniel's `.n64` files are actually byte-swapped (magic `37 80 40 12`).
- No ROM data goes into the repo, the APK or the tests.
- Before any `git push`, creating repos or PRs, or any other action visible outside the
  machine, **ask Daniel first**.
- Daniel has no passwordless sudo. If `apt` is needed, ask him to run it with `! sudo apt ...`.
- The machine has 12 threads and **14 GB of RAM, usually mostly in use**: build with `-j4` at
  most and **always inside a memory-capped cgroup** (an uncapped build froze the PC on
  2026-11-30):
  `systemd-run --user --scope -p MemoryMax=6G -p MemorySwapMax=0 <command>`. For Gradle, add
  `--no-daemon -Dorg.gradle.jvmargs=-Xmx2g -Pkotlin.compiler.execution.strategy=in-process`.
  Run long tasks in the background and keep working meanwhile.
- **Conventional Commits** are mandatory (commitlint through a husky hook; run `npm install` if
  the hooks are missing). The type decides the version: `fix` → patch, `feat` → minor. Work on
  branches and open PRs into `main`; Daniel reviews them. semantic-release publishes from
  `main` (`v*` tags; the first release will be 0.1.0). The version lives in `CMakeLists.txt`
  and is never edited by hand.
- Quality: C/C++ → clang-format 21.1.8 (upstream's WebKit-based style, `src/port` and `tests/`
  only), clang-tidy and GoogleTest in `tests/` (with `-Werror`, ASan and UBSan). Kotlin →
  ktlint, detekt and JUnit. Details in [`CONTRIBUTING.md`](CONTRIBUTING.md). New logic comes
  with tests (TDD).
- **No AI attribution in commits**: no `Co-Authored-By` trailer or similar. A PR description
  may end with a "Generated with Claude Code" line; that is the only attribution allowed. PRs
  follow `.github/pull_request_template.md`.
- **Debugging: look upstream before investigating.** Most bugs we hit, someone hit first. Before
  forming hypotheses, search the issues and PRs (open *and* closed) of HarbourMasters/PaperBoat,
  Kenix3/libultraship (and JeodC's `lus-converge` fork we pin) and the Android ports
  YlPorts/PaperBoat-android and almost-drowned-rat/PaperBoat-Android, by symptom and by
  platform. Then prefer cheap, decisive experiments (compare data, reproduce on desktop, shader
  mods in `mods/`) over 15-minute CI round trips. Don't trust comments over code: check that
  what they claim is actually set.
- **Instrument, don't guess.** Once a bug is narrowed to a platform or a code path, stop
  testing hypotheses one APK at a time. Add logging at each step of the failing path (or attach
  a debugger), reproduce once, and read where it stops: that is the bug. Experiments and global
  workarounds (a compiler flag, a manifest switch) may confirm the *kind* of bug, but the fix
  goes where the instrumentation points. Keep useful diagnostics in the code, at `warn` when
  something is silently skipped.
- **Validate on the Thor before calling anything done.** CI can't run the device; a phase or a
  release isn't finished until the APK has been installed with `adb` and the title screen, the
  intro and the sound checked on the device.

## Android pitfalls
Things that work on desktop and break on the device, all hit on 2026-12-01:
- **Tagged heap pointers.** Android 11+ (Scudo) puts a tag in the top byte of heap pointers
  (`0xb4000070…`). Dereferencing works (Top Byte Ignore), but any numeric comparison or range
  check on a pointer fails, silently. libultraship's interpreter does this; it is patched by
  `android/patches/patch_libultraship_android_tbi.py` (PaperBoat#274/#275). Quick diagnosis:
  `android:allowNativeHeapPointerTagging="false"` in the manifest disables tagging; if a bug
  disappears with it, a pointer is being compared as a number, provided the bug reproduces
  reliably with tagging on (see the next point).
- **One run each way proves nothing for an intermittent bug.** The prologue Bowser battle went
  black once with tagging on and started once with it off, which looked conclusive; then it
  started fine twice with tagging on (#15). Before blaming a cause, reproduce the failure
  several times, and record only what was observed: times, APK, how the scene was reached.
- **Audio backend.** SDL 2 tries OpenSL ES before AAudio; on the Thor OpenSL ES opens and never
  plays, with no error. We ask for `aaudio,openslES`. `Paperboat.log` names the driver in use.
- **GL errors are invisible.** Nothing calls `glGetError` and Adreno logs nothing, so "no GL
  errors in logcat" proves nothing.
- **`mediump` is real on Adreno**: fp16 in the fragment shader (desktop GL ignores precision).
  Not the cause of the v0.1.0 glitches (tested), but suspect it for banding or wobbly UVs.
- **`char` is unsigned on AArch64** (signed on x86-64, Apple arm64 and MSVC). Not the cause of
  the v0.1.0 glitches either, but keep it in mind for byte-twiddling code.
- **`Paperboat.log` used to miss the startup lines and lag behind**: libultraship started it at
  `warn` and it only flushed on warnings. Fixed in #10 (starts at `info`, flushes on `info`).

## Installed environment
- System packages: cmake 4.2, ninja, gcc 15, JDK 17, SDL2, GLEW, libpng, spdlog, fmt 10,
  tinyxml2, nlohmann-json, boost, ogg/vorbis, libzip, clang-tidy 21, clang-format 21.1.8
  (pipx), actionlint (`~/go/bin`), Node 24 (nvm).
- Android SDK in `~/Android` (licences accepted by Daniel): platform-tools,
  `platforms;android-36`, `build-tools;36.1.0`, `ndk;30.0.15729638` and `cmake;3.31.6`. For
  Gradle, create `android/local.properties` with `sdk.dir=/home/daniel/Android`, or export
  `ANDROID_HOME`.
- Daniel also works from a **Windows PC**. There the repo is cloned without submodules at
  `C:\Users\danie\proyectos\pm64-thor` (enough for CI, docs and Kotlin; the game can't be built
  there). `adb` comes from winget (`Google.PlatformTools`), clang-format 21.1.8 from
  `pip install --user clang-format==21.1.8`. In Git Bash, prefix `adb shell` paths with
  `MSYS_NO_PATHCONV=1`, or `/sdcard/...` turns into a Windows path. The global git email there
  is a work one: the repo-local `user.email` is the GitHub noreply address.

## Status (2026-12-09)
- **Phase 0 done.** v0.1.1 plays on the Thor: graphics (tagged-pointer patch, #8), audio
  (AAudio), menus and battles. Linux builds and plays. Signed release APKs come from CI;
  Android CI builds take ~3 min with a warm ccache (#14).
- Tooling: Conventional Commits, semantic-release with a full changelog, C++/Kotlin quality
  checks, `tools/thor-smoke.sh` and a weekly upstream watch.
- Diagnostics: GameTrace and the debug overlay (#12) are on in every build, with heap pointer
  tagging on, to catch #15 (the intermittent black screen entering the prologue Bowser battle).
- **Phase 1 done** (2026-12-09): the PAL ROM plays on the Thor in English, German, French and
  Spanish, with the PAL per-language graphics and layouts (see `docs/thor/PLAN.md`). Left for
  later: the PAL credits. Next: Phase 2 (custom language packs), started 2026-12-09.
- Open, for later phases: the Thor controller missing from `gamecontrollerdb.txt` and an
  in-game menu shortcut (Phase 5); `dramLoc` truncated to 32 bits in
  `src/audio/core/pull_voice.c` (YlPorts fixed it in their port); moving the libultraship
  patch into a fork (Phase 3).

## Technical findings
- ~~The ROM hash isn't normalised.~~ **Solved** by `src/port/rom/RomFormat`, which detects the
  byte order from the magic and normalises to z64 before hashing. Original context:
  `GameExtractor::DetectVersion()` (in `src/port/extractor/GameExtractor.cpp`) ran
  `Companion::CalculateHash()` (in `external/torch/src/Companion.cpp:2493`) over the raw
  bytes, so a `.v64` or `.n64` hashed to no match. Magics: `80371240` z64, `37804012` v64,
  `40123780` n64.
- **Mipmaps:** `external/libultraship/src/fast/interpreter.cpp`, around line 2233.
  `G_CCMUX_LOD_FRACTION` with `G_TL_LOD` uses a distance hack meant for Super Mario 64. We need
  a real per-pixel LOD in the shader (`dFdx`/`dFdy`) scaled to the native 320×240 space. The
  game uses `extraTiles = 1` (mipmap) in `include/common_structs.h`.
- **PAL:** `config.yml` has the PAL SHA1 with `assets/yaml/pal/`, generated from the US YAMLs by
  `tools/pal/make_pal_yamls.py` (needs both ROMs; regenerate whenever `assets/yaml/us` changes,
  CI can't). It finds each asset by name or by its bytes; `tools/pal/README.md` explains it.
  Messages come from the English archive (`msg_pal_en`, 0x2030000); sections 08, 1D, 1E, 1F and
  2E gained messages in PAL and are aligned by content. `MapTextureMeta.inc.c` describes the US
  map textures; the loader takes each texture's format from the extracted file instead (PAL
  redrew `iwa_roadtif` as IA4). Settings > General > Language picks the text language at
  runtime (`src/port/lang/`, PAL only: EN, DE, FR, ES). `gCurrentLanguage` is a real variable
  in every build; index per-language tables with `LANGUAGE_ROW(table)`, since the US build
  only has their English row. Left for step 3b: per-language graphics and layouts (the
  `VERSION_PAL` language blocks: file select, pause menu, star point labels, chapter cards,
  title). Not ported on purpose: the 50 Hz timing blocks and PAL gameplay fixes. StarHaven (SecondaryLifer/StarHaven, Apache-2.0) already maps EU→US messages and has
  language packs (`port/3ds/tools/make_langpack.py`, `docs/language_packs.md`).
- **Saves:** `src/port/save/SaveConverter.cpp` already imports FlashRAM saves by looking for
  the `"Mario Story 006"` signature in both byte orders. Android already has
  `SavesActivity.kt` and `SaveStore.kt`. Export, PAL and the UI are missing.
- **Android:** the APK exists (`android/`, arm64 only). `LauncherActivity.kt` unpacks
  `gamedata.zip`, asks for the ROM and runs Torch. Guide: `docs/android-ios-web.md`.
- **Peanuts (UI only):** the useful pieces are in `android/app/src/main/java/dev/peanuts/`:
  `ui/`, `settings/`, `CompanionPresentation.java` and `display/RunningDisplayPolicy.java`.
  Copying their code makes the app GPL-3.0-or-later and requires a `NOTICE.md`.
- On the Thor the system treats the top screen as the primary display. On the Pocket DS and
  the Retroid Dual it's the other way round, so screens must be swappable.
