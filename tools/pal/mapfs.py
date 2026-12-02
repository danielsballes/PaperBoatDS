"""The map file system (mapfs): map shapes, collisions, backgrounds, party
portraits and title data, stored as named files behind a table of contents.

Layout (tools/splat_ext/pm_map_data.py): a 0x20-byte header, then 0x1C-byte
entries (name[16], offset, size, decompressed size) up to one named
"end_data". A file's data starts at mapfs + 0x20 + offset.

Both ROMs have the same file names, so a mapfs asset is relocated by name: this
also covers the few files whose contents changed in PAL, which a byte search
can't find.
"""

from __future__ import annotations

from dataclasses import dataclass

HEADER_SIZE = 0x20
ENTRY_SIZE = 0x1C
NAME_SIZE = 0x10
END_NAME = b"end_data"


@dataclass(frozen=True)
class MapfsFile:
    name: str
    address: int  # ROM address of the (possibly compressed) data
    size: int
    decompressed_size: int


def _entry(rom: bytes, address: int) -> tuple[bytes, int, int, int]:
    raw = rom[address : address + ENTRY_SIZE]
    name = raw[:NAME_SIZE].split(b"\0", 1)[0]
    words = [int.from_bytes(raw[pos : pos + 4], "big") for pos in (0x10, 0x14, 0x18)]
    return name, words[0], words[1], words[2]


def _is_name(raw: bytes) -> bool:
    # The bytes after the terminator are leftovers, not always zero.
    name, terminator, _ = raw[:NAME_SIZE].partition(b"\0")
    return bool(terminator) and bool(name) and all(0x20 < c < 0x7F for c in name)


def find_mapfs(rom: bytes) -> int:
    """The mapfs start: found from the "end_data" entry by walking back over
    entries while they still look like file names."""
    end = rom.find(END_NAME + b"\0")
    while end >= 0:
        start = end
        while start - ENTRY_SIZE >= 0 and _is_name(rom[start - ENTRY_SIZE : start]):
            start -= ENTRY_SIZE
        if end - start >= ENTRY_SIZE * 8:
            return start - HEADER_SIZE
        end = rom.find(END_NAME + b"\0", end + 1)
    raise ValueError("no mapfs table of contents in this ROM")


def read_mapfs(rom: bytes) -> dict[str, MapfsFile]:
    base = find_mapfs(rom)
    files = {}
    address = base + HEADER_SIZE
    while True:
        name, offset, size, decompressed = _entry(rom, address)
        if name == END_NAME:
            break
        text = name.decode("ascii")
        files[text] = MapfsFile(text, base + HEADER_SIZE + offset, size, decompressed)
        address += ENTRY_SIZE
    return files
