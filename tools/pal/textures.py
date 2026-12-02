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

from typing import Optional

from mapfs import MapfsFile
from relocate import Asset, Status

HEADER_SIZE = 0x30
NAME_SIZE = 0x20


def header_name(rom: bytes, raster: int) -> Optional[str]:
    """The name in the header right before `raster`, if there is one."""
    if raster < HEADER_SIZE:
        return None
    name, terminator, _ = rom[raster - HEADER_SIZE : raster - HEADER_SIZE + NAME_SIZE].partition(b"\0")
    if not terminator or not name or not all(0x20 < c < 0x7F for c in name):
        return None
    return name.decode("ascii")


def find_header(rom: bytes, archive: MapfsFile, header: bytes) -> Optional[int]:
    """Where a header with this name and these attributes is in the archive."""
    pos = rom.find(header, archive.address, archive.address + archive.size)
    return pos if pos >= 0 else None


def place_texture_assets(
    group: list[Asset], us_rom: bytes, pal_rom: bytes, us_archive: MapfsFile, pal_archive: MapfsFile
) -> None:
    """Place the assets of one texture YAML (sorted by US address) by name."""
    owner: Optional[Asset] = None
    owner_shift: Optional[int] = None  # PAL header - US header of the current texture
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
