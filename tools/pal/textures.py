"""Map texture archives (the mapfs files named "<area>_tex").

Each texture in an archive starts with a 0x30-byte header: its name (32 bytes)
and its size, format and tiling (16 bytes). Its raster, palette and any aux
image or mipmaps follow (tools/splat_ext/tex_archives.py). The YAML names each
main raster after its header and lists the palette and aux image after it.

PAL redrew a few of these textures (signs with words on them), and a byte
search can't find those. So each texture is placed by its header's name, and
what follows it keeps its distance from the header. A texture whose header
changed (another size or format) is left to the byte search.
"""

from __future__ import annotations

from dataclasses import dataclass

from mapfs import MapfsFile
from relocate import Asset, Status

HEADER_SIZE = 0x30
NAME_SIZE = 0x20


def header_name(rom: bytes, raster: int) -> str | None:
    """The name in the header right before `raster`, if there is one."""
    if raster < HEADER_SIZE:
        return None
    name, terminator, _ = rom[raster - HEADER_SIZE : raster - HEADER_SIZE + NAME_SIZE].partition(b"\0")
    if not terminator or not name or not all(0x20 < c < 0x7F for c in name):
        return None
    return name.decode("ascii")


def find_header(rom: bytes, archive: MapfsFile, header: bytes) -> int | None:
    """Where a header with this name and these attributes is in the archive."""
    pos = rom.find(header, archive.address, archive.address + archive.size)
    return pos if pos >= 0 else None


def place_texture_assets(
    group: list[Asset], us_rom: bytes, pal_rom: bytes, us_archive: MapfsFile, pal_archive: MapfsFile
) -> None:
    """Place the assets of one texture YAML (sorted by US address) by name."""
    owner: Asset | None = None
    owner_shift: int | None = None  # PAL header - US header of the current texture
    for asset in sorted(group, key=lambda a: a.us):
        if not us_archive.address <= asset.us < us_archive.address + us_archive.size:
            continue
        if header_name(us_rom, asset.us) == asset.key:
            header = us_rom[asset.us - HEADER_SIZE : asset.us]
            found = find_header(pal_rom, pal_archive, header)
            owner = asset
            owner_shift = None if found is None else found + HEADER_SIZE - asset.us
        if owner is None or owner_shift is None or asset.pal is not None:
            continue
        asset.pal = asset.us + owner_shift
        size = asset.size or 0
        same = us_rom[asset.us : asset.us + size] == pal_rom[asset.pal : asset.pal + size]
        asset.status = Status.FOUND if same else Status.CHANGED
        asset.size_used = size


# --- Textures only the PAL ROM has --------------------------------------------
#
# PAL added language variants of the signs (mac_kanban_ekiP1tif..P3tif right
# after mac_kanban_ekitif, marked isVariant) and a few textures of its own (the
# Spanish "Game Over" letters). The US YAMLs can't name them, so they are found
# by walking the PAL archive the way the game does (model.c, mdl_get_texture...).

FORMATS = {
    (0, 2): "RGBA16",
    (0, 3): "RGBA32",
    (2, 0): "CI4",
    (2, 1): "CI8",
    (3, 0): "IA4",
    (3, 1): "IA8",
    (3, 2): "IA16",
    (4, 0): "I4",
    (4, 1): "I8",
}
_MIPMAP_MIN_WIDTH = {0: 16, 1: 8, 2: 4, 3: 2}  # by bit depth (model.c)
EXTRA_TILE_MIPMAPS = 1
EXTRA_TILE_AUX_INDEPENDENT = 3
FMT_CI = 2


@dataclass(frozen=True)
class ArchiveTexture:
    name: str
    header: bytes  # the 0x30-byte header
    raster: int  # ROM address of the main raster

    @property
    def main_w(self) -> int:
        return int.from_bytes(self.header[0x22:0x24], "big")

    @property
    def main_h(self) -> int:
        return int.from_bytes(self.header[0x26:0x28], "big")

    @property
    def aux_w(self) -> int:
        return int.from_bytes(self.header[0x20:0x22], "big")

    @property
    def aux_h(self) -> int:
        return int.from_bytes(self.header[0x24:0x26], "big")

    @property
    def is_variant(self) -> int:
        return self.header[0x28]

    @property
    def extra_tiles(self) -> int:
        return self.header[0x29]

    @property
    def main_fmt(self) -> int:
        return self.header[0x2B] & 0xF

    @property
    def aux_fmt(self) -> int:
        return self.header[0x2B] >> 4

    @property
    def main_depth(self) -> int:
        return self.header[0x2C] & 0xF

    @property
    def aux_depth(self) -> int:
        return self.header[0x2C] >> 4

    @property
    def format(self) -> str:
        return FORMATS[(self.main_fmt, self.main_depth)]

    @property
    def raster_size(self) -> int:
        size = self.main_w * self.main_h
        if self.extra_tiles == EXTRA_TILE_MIPMAPS:
            d = 2
            while self.main_w // d >= _MIPMAP_MIN_WIDTH[self.main_depth] and self.main_h // d > 0:
                size += (self.main_w // d) * (self.main_h // d)
                d *= 2
        return _scale(size, self.main_depth)

    @property
    def palette_size(self) -> int:
        if self.main_fmt != FMT_CI:
            return 0
        return 0x200 if self.main_depth == 1 else 0x20

    @property
    def aux_size(self) -> int:
        if self.extra_tiles != EXTRA_TILE_AUX_INDEPENDENT:
            return 0
        size = _scale(self.aux_w * self.aux_h, self.aux_depth)
        if self.aux_fmt == FMT_CI:
            size += 0x200 if self.aux_depth == 1 else 0x20
        return size

    @property
    def total_size(self) -> int:
        return HEADER_SIZE + self.raster_size + self.palette_size + self.aux_size


def _scale(pixels: int, depth: int) -> int:
    return {0: pixels // 2, 1: pixels, 2: pixels * 2, 3: pixels * 4}[depth]


def walk_archive(rom: bytes, archive: MapfsFile) -> list[ArchiveTexture]:
    """Every texture of an (uncompressed) map texture archive, in order."""
    textures = []
    pos, end = archive.address, archive.address + archive.size
    while pos + HEADER_SIZE <= end:
        name, terminator, _ = rom[pos : pos + NAME_SIZE].partition(b"\0")
        if not terminator or not name:
            break
        texture = ArchiveTexture(name.decode("ascii"), rom[pos : pos + HEADER_SIZE], pos + HEADER_SIZE)
        textures.append(texture)
        pos += texture.total_size
    return textures


@dataclass(frozen=True)
class PalOnlyTexture:
    texture: ArchiveTexture
    after: str  # the texture right before it in the PAL archive


def pal_only_textures(us_names: list[str], pal: list[ArchiveTexture]) -> list[PalOnlyTexture]:
    """The PAL archive's textures the US one lacks, each with the texture it
    follows. The US textures must keep their order in PAL, since the game
    numbers textures by their place in the archive."""
    us_set = set(us_names)
    shared = [t.name for t in pal if t.name in us_set]
    if shared != [name for name in us_names if name in set(shared)]:
        raise ValueError("the PAL archive has the US textures in another order")
    extra = []
    for index, texture in enumerate(pal):
        if texture.name in us_set:
            continue
        if index == 0:
            raise ValueError(f"{texture.name}: a PAL-only texture first in its archive")
        if texture.extra_tiles:
            raise ValueError(f"{texture.name}: PAL-only textures with aux tiles or mipmaps aren't handled")
        extra.append(PalOnlyTexture(texture, pal[index - 1].name))
    return extra


def yaml_entries(extra: list[PalOnlyTexture]) -> str:
    """YAML entries for PAL-only textures, in the style of the US texture YAMLs."""
    lines = ["", "# PAL-only textures (language variants and the like), found in the PAL archive."]
    for item in extra:
        t = item.texture
        tlut = t.raster + t.raster_size if t.palette_size else None
        fields = f"type: TEXTURE, format: {t.format}, offset: 0x{t.raster:X}, width: {t.main_w}, height: {t.main_h}"
        if tlut is not None:
            fields += f", tlut: 0x{tlut:X}"
        lines.append(f"{t.name}:")
        lines.append(f"  {{ {fields}, symbol: {t.name} }}")
        if tlut is not None:
            colors = 256 if t.palette_size == 0x200 else 16
            lines.append(f"{t.name}_tlut:")
            lines.append(
                f"  {{ type: TEXTURE, format: TLUT, offset: 0x{tlut:X}, colors: {colors}, symbol: {t.name}_tlut }}"
            )
    return "\n".join(lines) + "\n"


def c_table(extras: dict[str, list[PalOnlyTexture]]) -> str:
    """A header listing the PAL-only textures for the map texture loader
    (src/port/patches/MapTexturePatches.cpp): their asset paths, and each one's
    MapTexMeta (MapTextureMeta.inc.c) and the texture it comes after."""
    lines = [
        "#pragma once",
        "",
        "// Generated by tools/pal/make_pal_yamls.py (tools/pal/textures.py): do not edit.",
        "// The map textures only the PAL ROM has, in archive order. Only a PAL extraction has",
        "// them. Include after MapTextureMeta.inc.c (it defines MapTexMeta).",
        "",
        '#include "alignment.h"',
        "",
    ]
    for archive, extra in extras.items():
        for item in extra:
            name = item.texture.name
            lines.append(f'static const ALIGN_ASSET(2) char {name}[] = "__OTR__textures/{archive}/{name}";')
    lines += [
        "",
        "typedef struct PalMapTexture {",
        "    const char* archive;",
        "    const char* after;",
        "    MapTexMeta meta;",
        "} PalMapTexture;",
        "",
    ]
    lines.append("static const PalMapTexture k_pal_map_textures[] = {")
    for archive, extra in extras.items():
        for item in extra:
            t = item.texture
            h = t.header
            meta = (
                f'"{t.name}", {t.name}, NULL, {t.main_w}, {t.main_h}, {t.main_fmt}, {t.main_depth}, '
                f"{h[0x2D] & 0xF}, {h[0x2E] & 0xF}, {h[0x2F]}, {h[0x2A] >> 2}, {h[0x2A] & 3}, {t.extra_tiles}, "
                f"{t.is_variant}, {t.aux_w}, {t.aux_h}, {t.aux_fmt}, {t.aux_depth}, {h[0x2D] >> 4}, {h[0x2E] >> 4}, 0"
            )
            lines.append(f'    {{ "{archive}", "{item.after}", {{ {meta} }} }},')
    lines += ["};", ""]
    return "\n".join(lines)
