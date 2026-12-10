# PAL asset YAMLs

`assets/yaml/pal` is generated from `assets/yaml/us` by `make_pal_yamls.py`.
It is the same set of assets with the PAL ROM's addresses (Paper Mario
(Europe) (En,Fr,De,Es), SHA1 `2111d39265a317414d359e35a7d971c4dfa5f9e1`).

```sh
python3 tools/pal/make_pal_yamls.py \
    --us-rom roms/baserom.us.z64 --pal-rom roms/baserom.pal.z64 \
    --report build/pal-report.md
```

Both ROMs are needed (any byte order). The script writes addresses only, never
ROM data, and CI can't run it, so **regenerate it whenever `assets/yaml/us`
changes** and commit both together.

## How assets are found

The PAL release recompiled the code, so data inside code segments moved by
amounts that change from one place to the next. Instead of computing where an
asset went, the script looks for it:

1. **By name**: whole mapfs files (map shapes, collisions, backgrounds, party
   portraits) and each texture in the map texture archives, by the name in its
   header (`mapfs.py`, `textures.py`).
2. **By bytes**: everything else is searched for in the PAL ROM near where the
   previous asset of its file landed (`relocate.py`). Display lists are matched
   with their addresses masked out. Bytes that repeat nearby (zeros, a shared
   palette) are placed where their neighbours in the file say.
3. **By neighbours**: an asset whose bytes changed keeps its place between
   neighbours that moved together, if it fits there.
4. **By hand**: `overrides.yml`, for what the above can't do (a texture PAL
   redrew in another format, assets PAL doesn't have).

Messages come from the PAL English archive, matched to US message ids section
by section (`messages.py`): five sections gained messages in PAL and are
aligned by content. English keeps one asset per message (`messages.yml`, as for
the US ROM). Every language is also one asset, the whole archive
(`messages_de.yml`...): one asset per message would take the game archive past
the 65,535 entries its zip format holds. German, French and Spanish read all
their text from it; English only the PAL-only messages, which have no US id
(`messages_en.yml`). The port reads a message out of an
archive with its own tables (`src/port/lang/MessageArchive`), after mapping the
US id to its PAL index with `src/port/lang/PalMessageIndex.inc`, which the
script also writes (`--index-table`).

The report lists every asset whose bytes changed, what `overrides.yml` set, and
any display list pointer that lands on no asset (it should be empty). Changed
assets are mostly map texture palettes whose unused entries hold leftover
bytes, and a few redrawn textures.

## Per-language images

Some PAL images come in one version per language (menu options, labels and
other graphics with words on them). The US ROM only has the English one, so
the search above can't find the others. `language_assets.yml` lists them: name,
format, size and PAL address of each image and its palette, taken once from
pmret/papermario's PAL splat by `language_assets.py`:

```sh
python3 tools/pal/language_assets.py --splat path/to/papermario/ver/pal/splat.yaml
```

It covers the parts of the game already ported (`DEFAULT_PREFIXES`; pass
`--prefix` to add more). `make_pal_yamls.py` turns the table into
`assets/yaml/pal/<language>/<folder>.yml` (asset paths such as
`de/ui/files/option_mono_on`) and `include/assets/pal_languages.h`, which names
them for the game code. Only a PAL extraction has these assets, so the code
uses them only with a language other than English.

Two details of the splat: entries listed as `auto` are placed right after the
previous one, as long as every size on the way is known (images and their
palettes); and the pause banners (`de/banner_hp`, in segment `pause_gfx_de`)
become `de/misc/pause/banner_hp`, next to the US `misc/pause/banner_hp`.

A few per-language graphics change their geometry too: the big French and
Spanish "Level up!" letters. Their vertex lists (`vtx` in the splat, under
`DEFAULT_VERTEX_PREFIXES` only) are extracted as VTX assets; each list ends
where the splat's next entry starts.
The game loads the big IA8 letters as 64×64 images, even where the splat lists
them shorter, so `LOAD_SIZES` extracts them that way (the French "PE" is a real
IA16 64×32 image and keeps its size). A prefix
ending in `_` (`level_up/big_`) matches by the start of the name.

An image can have more palettes than its own: the FP and POW cost icons have
"reduced", "reduced_twice" and "notenough" colours (`de/ui/fp_cost.reduced` in
the splat). Each becomes a TLUT asset (`de/ui/fp_cost.reduced.pal`), and the
header names the image again for it (`de_ui_fp_cost_reduced_png`), as the US
headers do.

## Per-language effects

Two effects come in one copy per language: the "Lucky!/Miss/Good/Nice/Super"
battle text and the chapter cards. Each copy has the English layout exactly
(byte-identical display lists, pointers included, since they are
segment-relative); only the images change. `language_effects.py` lists their
segment addresses, and `make_pal_yamls.py` writes each language's copy of the
relocated effect YAML (`assets/yaml/pal/de/effects/...`) with only the segment
moved, plus the asset names in `include/assets/pal_languages.h`
(`de_effect_gfx_attack_result_text_dlist_1658`).

## Map textures only the PAL ROM has

Some PAL map texture archives hold textures the US ones don't: the language
variants of the signs (`mac_kanban_ekiP1tif`..`P3tif` right after
`mac_kanban_ekitif`, marked `isVariant`) and the Spanish "Game Over" letters.
`textures.py` walks the PAL archive the way the game does, and
`make_pal_yamls.py` appends those textures to the relocated texture YAMLs and
writes `include/assets/pal_map_textures.h`: their asset paths and, for the
map texture loader, each one's header data and the texture it comes after
(the game numbers textures by their place in the archive, and a script picks
a variant as "texture + variant").

Tests use synthetic ROMs: `python3 -m unittest discover -s tools/pal/tests`. Format,
lint and types: ruff and mypy (see `CONTRIBUTING.md`).
