# Plan: native Paper Mario 64 port for dual-screen Android (AYN Thor Max)

## Context

Daniel wants to play Paper Mario 64 in Spanish on his AYN Thor Max (Android clamshell: a
1920×1080 16:9 top screen and a 1080×1240 bottom screen) with a native "bring your own ROM"
(BYOR) port: the app asks for the ROM, extracts the assets and plays it natively, with no
emulation. Requirements: higher internal resolution, 16:9, 30 or 60 fps, support for other
dual-screen handhelds and, above all, **keeping the gradients the original game gets from
mipmaps**.

Already verified (all read-only):
- **ROMs:** Daniel will provide his own **US** and **PAL** dumps. The `~/Paper Mario` file is
  **not used**. Each dump's SHA1, in z64 form, is checked against pmret's: US `3837f44c…`, PAL
  `2111d392…`. `.z64`, `.v64` and `.n64` are accepted (normalised with a byte swap). The PAL
  ROM has English, German, French and Castilian Spanish. Dumps go in
  `~/proyectos/pm64-thor/roms/`, which is gitignored and never pushed.
- **PaperBoat** (HarbourMasters/PaperBoat, CC0, on libultraship + Torch) already builds an
  **arm64 APK** with a BYOR launcher (`LauncherActivity` → document picker → Torch generates
  `pm64.o2r` on the device). Limitation: **it only recognises the US ROM** (`config.yml` only
  has the US SHA1). Daniel's US dump validates everything from the start; PAL support comes
  later.
- **StarHaven** (a 3DS port, Apache-2.0) already solved PAL+US from the same base: it maps the
  EU messages onto the US ids (sections 08 and 2E), has language packs
  (`port/3ds/tools/make_langpack.py`, `source/n64_shim/langpack.c`,
  `docs/language_packs.md`) and a bottom screen (`source/platform/bottom_screen.c`,
  `hud_info.c`, `journal.c`). We will use it as a reference and credit it as its NOTICE
  requires.
- **Mipmap risk confirmed:** in libultraship (`src/fast/interpreter.cpp`, around line 2233),
  `G_CCMUX_LOD_FRACTION` with `G_TL_LOD` is a **distance-based hack meant for Super Mario 64**
  ("Bowser - Peach painting"). It does not emulate the RDP's per-pixel LOD. Paper Mario
  interpolates TEXEL0→TEXEL1 by LOD (`extraTiles = 1` mipmap in `include/common_structs.h`), so
  today those gradients don't look like the original.
- The **Delta 0.29.1 CLI is already installed** (`~/.local/bin/delta`) and logged in (account
  danielsballes). Nothing to install.
- Machine: 12 threads and 14 GB of RAM (nearly all in use). No Java, Android SDK, cmake or ninja
  yet.

## Decisions

- Engine: **PaperBoat** (libultraship + Torch, CC0). **LUS = libultraship**: the layer that
  replaces the N64 hardware. It includes the Fast3D renderer (N64 to OpenGL), audio, input,
  `.o2r` archives, the in-game menu and `paperboat.cfg.json`. **Torch** is the extractor that
  turns the ROM into `pm64.o2r`.
- Android app UI: **peanuts-native's** (igawa6/peanuts-native, GPL-3.0-or-later), as a visual
  and UX base only. We take its cover-art library, the per-game page (graphics and speed,
  saves, storage), the sectioned Settings with search, Settings › Displays (swap screens), the
  in-game panel and the second-screen presentation (`dev/peanuts/CompanionPresentation.java`,
  `display/RunningDisplayPolicy.java`, `ui/*`, `settings/*`). We use **nothing** Switch-related:
  recompiler, keys, firmware, NVN or Vulkan. Copying their code makes the app
  GPL-3.0-or-later, which is compatible with CC0 and Apache-2.0; we record it in `NOTICE.md`.
- Repository: a **new private `pm64-thor` repo** on Daniel's GitHub, cloned at
  **`~/proyectos/pm64-thor`**, with read-only remotes `paperboat` (engine) and `peanuts` (UI
  reference). Not a GitHub fork, because a fork can't be private.
- Languages: **PAL ROM → English, German, French and Castilian Spanish. US ROM → English.**
  Anything else comes from **custom language packs** that users make and import themselves
  (Phase 2, decided 2026-12-09). The project ships no translations of its own.
- Renderer on Android: **OpenGL ES** (decided 2026-12-01). libultraship's Vulkan backend
  (`src/fast/backends/gfx_vulkan.cpp`) is desktop-only: its CMake skips Vulkan on Android and
  iOS, and Fast3D builds shaders at runtime, so Vulkan on Android would need shaderc bundled
  for arm64, a Vulkan surface through SDL and the ImGui Vulkan backend. OpenGL ES is the
  backend every HarbourMasters port is tested on and is far more GPU than this game needs. A
  desktop Linux build renders the Thor's own `pm64.o2r` correctly, so the Android glitches
  seen in v0.1.0 are a bug to fix, not a reason to switch renderers. Vulkan stays an optional
  future phase (below).

## Phase 0: environment
**Done 2026-12-01** (v0.1.1 plays on the Thor; the open black-screen report is #15).

1. `git clone --recursive https://github.com/HarbourMasters/PaperBoat ~/proyectos/pm64-thor`.
   Rename `origin` to `paperboat` and add `peanuts`
   (`https://github.com/igawa6/peanuts-native`, fetch only). Then
   `gh repo create pm64-thor --private --source . --push` as `origin` (confirmed with Daniel
   before running it). Work happens on `main`.
2. Delta: `delta worktree create` inside the repository (after reading its `--help`) and
   `delta thread` to share the collaborative session.
3. Dev tools: JDK 17, Android cmdline-tools, NDK 30.0.15729638 and CMake ≥ 3.30 (through the
   SDK manager, in `~/Android`), plus cmake, ninja and the Linux build dependencies
   (`docs/BUILDING.md`). Build with `-j4` because of the RAM.
4. Build the **Linux desktop version** first (to iterate fast), then the unmodified APK, and
   **play with the US dump** to have a known-good reference.

## Phase 1: PAL ROM support
**Done** (2026-12-09). Tested on the Thor with Daniel's PAL and US dumps: import, region-separated
saves, an M64Plus FZ save, file select and name keyboard, the prologue to Goomba Village,
save and load, pause and popup menus, battles (FP costs, action commands, status labels, the
danger warning, star points, level up and its "Can't increase" popup, running away), the
prologue chapter card, Game Over and the Toad Town minigames, in English, German, French and
Spanish. Daniel decided the Linux pass was not needed. Known limits of switching the language
in game: the status bar labels and map textures (signs) change at the next map load; the rest
changes at once. Not seen in the tests, both optional: the "can't run away" warning of a boss
that forbids it and the minigame's "1 coin" reward.

- The launcher accepts `.z64`, `.v64` and `.n64`, and normalises the ROM to z64 before hashing.
- Add `2111d39…` to `config.yml` with `path: ./assets/yaml/pal`. Generate `assets/yaml/pal/*`
  from the US YAMLs with `tools/pal/make_pal_yamls.py`. Moving offsets with the splat segments
  turned out not to work (PAL recompiled the code, so data inside a code segment moves by
  different amounts), so the script finds each US asset in the PAL ROM: by name for mapfs files
  and map textures, by its bytes for the rest, which also checks it. Done 2026-12-01: 9,797 of
  9,981 assets identical, the rest placed and listed in its report (see `tools/pal/README.md`).
- The game code stays the US code. PAL differences (per-language messages, the language menu in
  file select, graphics with per-language text such as the title or chapter cards) are handled
  with a `gRomRegion`/`gGameLanguage` flag **at runtime**, not with `#ifdef VERSION_PAL`.
  StarHaven's EU→US table is the guide.
  - The language is picked in Settings > General > Language (done in step 3a). PAL per-language
    graphics and layouts are ported section by section in step 3b, starting with the file
    select: with the PAL ROM and a language other than English the PAL code runs, otherwise the
    US code, unchanged.
  - Done in step 3b, as of 2026-12-08:
    - file select and name entry keyboard;
    - pause menu;
    - status bar;
    - battle status labels, star point labels and level up (stat labels, the French and Spanish
      big letters, the "Can't increase" popup);
    - battle menus (FP/POW cost icons, layout) and action command tips;
    - "Lucky/Miss/Good/Nice/Super" and the chapter cards (per-language effect copies,
      `tools/pal/language_effects.py`);
    - world signs and textures (about 13 maps pick a variant with `GetLanguage` +
      `SetModelTexVariant`; `gv_01` runs the PAL scripts with the PAL ROM) and the battle slot
      machine;
    - the save block's Spanish letter (`entity/SaveBlock.c`);
    - world popup menus (items, partners), with two-line messages (`8a860_len_3f30.c`);
    - the German plural in Chuck Quizmo's questions and the cake ingredient names in Peach's
      kitchen;
    - the Toad Town minigames: record box, singular and plural messages, and no tattle during
      Smash Attack (`mgm_00`, `mgm_01`, `mgm_02`).
  - **Left for later** (decided 2026-12-08): the PAL credits (`end_00`, `end_01`), which add the
    European translation staff (27 PAL-only messages in section 0x2E). They depend on the ROM,
    not the language. Their tables are timed for 50 Hz, so every time must be converted for
    60 Hz and checked against the parade and its music: `end_00` lasts as long in seconds as the
    US credits (138 s against 137 s), `end_01` does not (82 s against 90 s). Until then the PAL
    ROM shows the US credits, with the PAL texts.
  - **Not ported, on purpose:** the 50 Hz timing blocks (`DT`, waits and speeds), most of the
    review; and gameplay changes (Kooky Cookie, Electro Pop), which are Phase 7.
  - **Optional, last** (decided 2026-12-03): the PAL language selection screen at boot. The menu
    setting already covers choosing the language. The PAL title screen goes with it, since its
    "Start game / Languages" menu leads to that screen (decided 2026-12-08).
- Bonus: the game runs at US speed (30/60) rather than PAL's 50 Hz logic.
- **Debug jump tools** (decided 2026-12-01). Checking PAL assets and reproducing bugs means
  reaching specific scenes fast: per-language graphics (title, chapter cards) and battles such
  as the prologue Bowser fight, which went black on Android. Add a Dev Tools window and an
  optional on-screen button to warp to a map and entry, or start a given battle, through the
  game's own map-change and battle-start functions. Much cheaper than save states and enough
  for most reproductions. Until then, back up a save made right before the scene
  (`files/saves/file0.json`) with `adb` and restore it.
- **Save states (optional, later)**, only if the jump tools fall short. A native port has no
  single RAM block to dump: the game state is spread over the decompiled code's globals, its
  heaps, the audio engine and the script engine, mixed with engine state that must not be
  copied. Ship of Harkinian (HarbourMasters/Shipwright, `soh/soh/Enhancements/savestates.*`)
  does it by copying the heaps and every static marked with a macro, and its states only live
  for one session (they hold absolute pointers). Expect days of work and silent corruption if
  a variable is missed.

## Phase 2: custom language packs
Restarted on 2026-12-09: the project no longer makes a neutral Spanish translation. Instead the
port supports **importing custom language packs** that users make themselves from their own
ROM; the README explains how. No pack ships with the project.
- **Pack format:** a `.zip` holding `manifest.json` and `messages.bin`. The manifest gives the
  name shown in the menu, the ROM it is for (US or PAL), the **base language** whose font, name
  entry keyboard, graphics and layouts the game uses with it (English, or with the PAL ROM also
  German, French or Spanish), and the format version. `messages.bin` is a whole message archive
  in the ROM's own layout (`src/port/lang/MessageArchive.h`), keyed by that ROM's message ids.
- **Install:** packs go in a `languages/` folder next to `mods/`, found when the game starts.
- **Selection:** Settings > General > Language lists the ROM's languages plus the installed
  packs made for the loaded ROM. A pack is stored by name in `gSettings.LanguagePack`, beside
  the existing `gSettings.Language`, which then holds the pack's base language.
- **Safety:** a malformed pack is ignored, and a message the pack lacks or that does not fit
  the game's 1024-byte message buffer shows the base language's text instead. Both are logged
  at `warn`.
- **`tools/langpack/`**, for users: extracts the messages of their own ROM to editable `.msg`
  files with the decomp's decoder (`tools/splat_ext/pm_msg.py`), then compiles edited `.msg`
  files into a pack with the decomp's compiler (`tools/build/msg/parse_compile.py`), checking
  that control codes survive, that each message fits its buffer (256 bytes in the credits) and
  that only glyphs the base language's font has are used. Its tests use synthetic archives.
- **README:** the pack format and a step-by-step guide to make, check and install a pack.
- Legal: the repo, the APK and the tests contain no ROM data and no game text. Packs are made
  by users from their own ROM and are their responsibility.

## Phase 3: faithful mipmaps (top visual priority)
- In libultraship's GL shader (Fast3D), when `G_TL_LOD` is on and the combiner uses
  `LOD_FRACTION`: compute the per-pixel LOD with `dFdx/dFdy` of the texture coordinates,
  **scaled to the native 320×240 space** (i.e. divided by the internal resolution factor), so
  the gradient looks the same at 1080p as on the N64. Then apply the RDP formula (`lod_frac`,
  base tile + level, TEXEL0/TEXEL1 interpolation).
- Remove the Super Mario 64 distance hack for PM64 only (behind a game option, so other LUS
  projects don't break).
- Disable any automatic GL mipmapping or anisotropic filtering on those textures.
- First, check whether JeodC's `lus-converge` branch already changed any of this.
- **Fork libultraship for this phase** (decided 2026-12-01): `danielsballes/libultraship`, based
  on the commit we pin, with the submodule pointing at it. Move the Android tagged-pointer fix
  (today applied at configure time by `android/patches/patch_libultraship_android_tbi.py`)
  into the fork as a regular commit and drop the script, unless upstream has merged
  HarbourMasters/PaperBoat#275 by then.

## Phase 4: graphics options
- Check and expose what LUS/PaperBoat already has: internal resolution (×N scale), 16:9 aspect
  with the HUD anchored to the edges, and 30 fps (original) or 60 fps (LUS frame
  interpolation).
- Thor defaults: 16:9, 1080p internal resolution and 60 fps.

## Phase 5: Peanuts-style Android UI and dual screen
- **Two apps** (decided 2026-12-09): the **game port**, which ships the native game prebuilt and
  only plays, and the **build manager**, a separate app that turns the user's ROM into the
  port's game archive and manages its settings. Until the split, today's launcher stays a light
  screen inside the game's APK, and what it sets goes through files (`paperboat.cfg.json`, the
  game archive, `languages/`, saves), never in-process state, so it moves to the manager
  unchanged. Open question: how the manager writes the port's files across two APKs (shared
  storage, a `ContentProvider`, or a shared user id).
- The build manager replaces PaperBoat's basic `LauncherActivity`, with a UI based on Peanuts':
  - Home: the game card. Without a ROM, the button asks for the file; with one, "Build" runs
    Torch with a progress bar, then "Play" appears. The build log can be shared.
  - A ROM manager, as in Peanuts: it shows which ROM is installed (region, file) and lets the
    user switch between the US and PAL ROMs and rebuild the `.o2r`. Today the launcher only asks for a ROM the first time and then goes straight to the game, so
    switching ROMs means deleting `pm64.o2r` and `baserom.z64` by hand (found while testing
    Phase 1 on 2026-12-08).
  - Game page: Graphics (internal resolution, 16:9 or 4:3, 30 or 60 fps, filtering), Language
    (by ROM region, plus importing custom language packs into `languages/`), Saves (backup, restore, import `.fla`/`.srm`) and Storage (rebuild the
    `.o2r`).
  - Sectioned Settings (App, Displays, Controls) and the in-game panel to change options
    without leaving the game.
  - What the engine keeps in `paperboat.cfg.json` is read and written from Kotlin, so the
    Android UI and the LUS menu never disagree.
- Use `DisplayManager` to detect a second screen and show a `Presentation` on it with a native
  Kotlin UI, fed by a light JNI bridge that reads game state: HP/FP/SP, map, partner, items and
  journal (ideas from StarHaven's bottom screen).
- An option to choose which screen shows the game: on the Thor the primary display is the top
  one; on the Pocket DS and the Retroid Dual it's the other way round. Second-screen modes:
  panel, touch controls or off. Without a second screen, the game plays normally on one.
- Controls: the built-in gamepad through SDL, with a default mapping for the Thor (its GUID
  `05007e98416e64726f69642000000300` is missing from `gamecontrollerdb.txt` today).
- **A user-configurable button combination that opens the in-game menu**, set from the app's
  Settings › Controls. Today the menu only opens from the touch overlay's "=" button, so turning
  touch controls off leaves no way back into the menu (it happened on the Thor on 2026-12-01).
  Ship a sensible default for the Thor and keep the "=" button as a fallback.

## Phase 6: import and export emulator saves
- Starting point: PaperBoat's `src/port/save/SaveConverter.cpp` (`ImportFromFlash`). It looks
  for the game's save signature in the file and tries both word orders, so it already covers
  `.fla` (128 KB FlashRAM) and RetroArch/mupen64plus `.srm`, where the FlashRAM sits inside the
  combined block. Android already has `SavesActivity.kt` and `SaveStore.kt`.
- To add:
  - **PAL** saves: check that their layout matches the US one. If not, use StarHaven's
    conversion as a reference (`pm3ds_save_import.h`, `os_flash.c` and
    `port/3ds/web/converter/`).
  - **M64Plus FZ** saves (mupen64plus `.fla` on Android) and the RetroArch cores
    **mupen64plus-next and ParaLLEl-N64**. Verify with real files from each.
  - **Export** back to `.fla` or `.srm`, to carry on in an emulator.
  - A UI in the game page's **Saves** tab (Peanuts style): pick the file with the Android
    picker, preview each slot (name, chapter, play time), choose source and destination slots,
    and back up the current save automatically before overwriting it.
- Tests: a round trip (import then export must give the same slot bytes) with test saves we
  create ourselves, never with ROM data.

## Phase 7 (optional): PAL gameplay fixes
The port runs the US game code with either ROM. A few `VERSION_PAL` blocks are gameplay fixes
rather than language or 50 Hz timing changes; they can be offered as options in
**Enhancements > Gameplay**, off by default, so the US behaviour stays the default with either ROM.
- **Kooky Cookie** (decided 2026-12-02): eaten in battle, the US version restores its FP twice
  (30 instead of the 15 its description says); PAL restores it once. Option "Kooky Cookie: PAL
  FP Fix". Code and unit tests are written on the local branch `feat/kooky-cookie-pal-fix`
  (`src/battle/move/item/strange_cake.c`, `src/port/enhancements/gameplay/KookyCookie*`), not
  yet tested in game.
- Checked and not needed: the Electro Pop's code differs between US and PAL, but both restore
  15 FP.
- Before adding more, review the remaining non-language `VERSION_PAL` blocks one by one.

## Future (optional): Vulkan renderer on Android
Only if OpenGL ES on Adreno causes problems that can't be worked around, or performance or
battery fall short:
- Build shaderc for arm64 and ship it in the APK (runtime GLSL → SPIR-V for Fast3D's
  generated shaders), create the Vulkan surface through SDL, and enable the ImGui Vulkan
  backend; lift the Android exclusion in libultraship's `cmake/dependencies/common.cmake`.
- Phase 3's per-pixel LOD then has to exist in both the GL and the Vulkan shaders.
- Keep OpenGL ES as the fallback, selectable in the menu ("Renderer API").

## Key files
- `config.yml`, `assets/yaml/pal/` (new), `android/app/src/main/java/.../LauncherActivity`
- `src/msg.c`, `src/filemenu/*`, `port/` (menu and settings)
- `external/libultraship/src/fast/interpreter.cpp` and the Fast3D GL shader
- `android/app/`: the new UI adapted from `peanuts/android/app/src/main/java/dev/peanuts/`
  (`ui/`, `settings/`, `CompanionPresentation.java`, `display/RunningDisplayPolicy.java`), the
  in-game panel and the state JNI bridge, plus a `NOTICE.md` with the licences

## Verification
- Phase 0: the Linux binary and the APK build unmodified, and the game boots with the US dump.
- Phase 1: with Daniel's PAL dump, Torch generates `pm64.o2r` and the game boots on Linux and on
  the Thor (`adb install` + `adb logcat`). Route: title → file select → Goomba Village → a
  battle.
- Phase 2: a test pack made with `tools/langpack/` from Daniel's ROM installs, shows up in the
  menu for the right ROM only, and replaces the text; a broken pack falls back to the base
  language with a warning. No message is cut off or shows broken glyphs (checked by walking
  every id).
- Phase 3: compare screenshots of mipmap-gradient areas against an accurate emulator
  (ares/paraLLEl-RDP) at 1× and 4×. The gradient must match.
- Phase 6: import a real save from Project64, RetroArch and M64Plus FZ (US and PAL), keep
  playing in the port, export it and open it again in the emulator.
- Phases 4 and 5: on the Thor Max, a steady 16:9 1080p at 30 and 60 fps, the second screen and
  single-screen mode.
