"""PAL effects whose graphics come in one copy per language.

The PAL ROM holds the "Lucky!/Miss/Good/Nice/Super" battle text and the chapter
cards four times, one segment per language. Each copy has exactly the English
layout (the display lists are byte-identical, pointers included, since they
are segment-relative); only the images change. So a language's copy of the
effect is the relocated English YAML (assets/yaml/pal/effects/...) with the
segment moved to that language's ROM address, and Torch extracts its images,
display lists and vertices already linked together.

The segment addresses come from pmret/papermario's ver/pal/splat.yaml
(effect_gfx_attack_result_text_de...). No ROM data.
"""

from __future__ import annotations

import re

# Effect YAML (path under assets/yaml/pal) -> each language's segment address.
LANGUAGE_EFFECTS: dict[str, dict[str, int]] = {
    "effects/effect_gfx_attack_result_text.yml": {"de": 0x3BAAF0, "fr": 0x3BC450, "es": 0x3BDDB0},
    "effects/effect_gfx_chapter_change.yml": {"de": 0x425E60, "fr": 0x4323F0, "es": 0x43E980},
}

_SEGMENT = re.compile(r"^(\s*-\s*\[0x09,\s*)0x[0-9A-Fa-f]+(\])", re.MULTILINE)
_SYMBOL = re.compile(r"symbol: ([^ }]+)")
_KEY = re.compile(r"^([A-Za-z0-9_.]+):\s*$", re.MULTILINE)


def language_copy(text: str, language: str, segment: int) -> str:
    """`text` (an effect YAML) with its segment 0x09 moved to `segment`, and
    its symbols prefixed with the language so they don't clash with the
    English copy's."""
    copy, moved = _SEGMENT.subn(rf"\g<1>0x{segment:X}\g<2>", text)
    if moved != 1:
        raise ValueError("expected exactly one segment 0x09 in the effect YAML")
    return _SYMBOL.sub(lambda m: f"symbol: {language}_{_c_name(m.group(1))}", copy)


def asset_keys(text: str) -> list[str]:
    """The asset keys of an effect YAML, in order (":config" is not one)."""
    return [key for key in _KEY.findall(text) if not key.startswith(":")]


def emit_copies(files: dict[str, str]) -> tuple[dict[str, str], list[str]]:
    """The language copies of every effect in LANGUAGE_EFFECTS found in
    `files` (relocated YAMLs by path), keyed by path under assets/yaml/pal
    ("de/effects/..."), and the header lines naming their assets for the game
    code (de_effect_gfx_attack_result_text_dlist_1658...)."""
    copies: dict[str, str] = {}
    header: list[str] = []
    for path, segments in LANGUAGE_EFFECTS.items():
        if path not in files:
            raise ValueError(f"{path}: no relocated YAML to copy")
        stem = path[: -len(".yml")]
        for language, segment in segments.items():
            copies[f"{language}/{path}"] = language_copy(files[path], language, segment)
            for key in asset_keys(files[path]):
                name = _c_name(f"{language}_{stem.split('/')[-1]}_{key}")
                header.append(f'static const ALIGN_ASSET(2) char {name}[] = "__OTR__{language}/{stem}/{key}";')
    return copies, header


def _c_name(text: str) -> str:
    return re.sub(r"[^0-9A-Za-z]", "_", text)
