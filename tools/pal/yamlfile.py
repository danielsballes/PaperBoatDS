"""Read a Torch asset YAML and write it back with new addresses.

Torch reads an asset's `offset` in one of three forms, set by the file's
`:config:` block:
  - segmented (0x0A000BA8): `segments: [[0x0A, base]]` maps it to base + 0xBA8;
  - plain: a ROM address;
  - `virtual: [vram, rom]` doesn't change how offsets are read: it tells Torch
    which ROM address a VRAM pointer inside a display list refers to.

The rewrite keeps the file as it is (comments, order, spacing, decimal sizes)
and only replaces the numbers that change, so a PAL file diffs cleanly against
its US original.
"""

from __future__ import annotations

import re
from collections.abc import Callable, Set
from dataclasses import dataclass, field

import yaml

# Fields that hold an address in the same form as `offset`.
ADDRESS_FIELDS = ("offset", "tlut", "raster_header", "raster_sets", "raster_descriptors", "raster_image_data")

_KEY_LINE = re.compile(r"^([^\s#][^:]*(?::[^\s:][^:]*)*):\s*$")
_VIRTUAL_LINE = re.compile(r"^(\s*virtual: \[)\s*(0x[0-9A-Fa-f]+|\d+),\s*(0x[0-9A-Fa-f]+|\d+)\s*\]")
_SEGMENT_LINE = re.compile(r"^(\s*- \[)\s*(0x[0-9A-Fa-f]+|\d+),\s*(0x[0-9A-Fa-f]+|\d+)\s*\]")


@dataclass
class Config:
    segments: dict[int, int] = field(default_factory=dict)
    virtual: tuple[int, int] | None = None

    @staticmethod
    def parse(node: dict | None) -> Config:
        node = node or {}
        segments = {}
        for pair in node.get("segments") or []:
            if not isinstance(pair[1], int):
                raise ValueError(f"segment {pair[0]} names a file ({pair[1]}); only ROM addresses are supported")
            segments[int(pair[0])] = int(pair[1])
        virtual = node.get("virtual")
        return Config(segments, (int(virtual[0]), int(virtual[1])) if virtual else None)

    def segment_of(self, value: int) -> int | None:
        """The configured segment an offset is written in, if any."""
        segment = value >> 24
        return segment if 0 < segment < 0x20 and segment in self.segments else None

    def to_rom(self, value: int) -> int:
        segment = self.segment_of(value)
        if segment is not None:
            return self.segments[segment] + (value & 0xFFFFFF)
        return value

    def from_rom(self, rom: int, written_as: int) -> int:
        """`rom` written in the same form as the original value `written_as`."""
        segment = self.segment_of(written_as)
        if segment is None or self.segments[segment] == segment << 24:
            # Plain ROM address (an identity segment reads the same as one).
            clash = self.segment_of(rom)
            if clash is not None and self.segments[clash] != clash << 24:
                raise ValueError(f"0x{rom:X} would be read as segment 0x{clash:02X}")
            return rom
        relative = rom - self.segments[segment]
        if not 0 <= relative <= 0xFFFFFF:
            raise ValueError(f"0x{rom:X} is outside segment 0x{segment:02X} at 0x{self.segments[segment]:X}")
        return (segment << 24) | relative

    def relocatable_segments(self) -> list[int]:
        """Segments based on a file's ROM address, which moves in PAL. A segment
        mapped onto its own number (0x01 -> 0x01000000) is a plain ROM window."""
        return [segment for segment, base in self.segments.items() if base != segment << 24]


@dataclass
class AssetFile:
    path: str  # relative to the YAML root
    text: str
    config: Config
    entries: dict[str, dict]

    @staticmethod
    def load(path: str, text: str) -> AssetFile:
        data = yaml.safe_load(text) or {}
        config = Config.parse(data.get(":config"))
        entries = {
            str(key): value
            for key, value in data.items()
            if key != ":config" and isinstance(value, dict) and "offset" in value
        }
        return AssetFile(path, text, config, entries)

    def rewrite(
        self,
        new_config: Config,
        fields: dict[str, dict[str, int]],
        dropped: Set[str] = frozenset(),
    ) -> str:
        """The file text with `new_config`, the new values in `fields`
        (key -> field -> value) and the entries in `dropped` removed."""
        out = []
        key = None
        segment_index = 0
        old_segments = list(self.config.segments.items())
        new_segments = new_config.segments
        lines = self.text.splitlines(keepends=True)
        index = 0
        while index < len(lines):
            line = lines[index]
            match = _KEY_LINE.match(line)
            if match:
                key = match.group(1).strip().strip("'\"")
                if key in dropped:
                    index += 1
                    while index < len(lines) and lines[index].startswith((" ", "\t")):
                        index += 1
                    continue
            elif key == ":config" and new_config.virtual and _VIRTUAL_LINE.match(line):
                vram, rom = new_config.virtual
                # sub() calls the lambda before the loop moves on; B023 can't tell.
                line = _VIRTUAL_LINE.sub(
                    lambda m: f"{m.group(1)}{hex_like(vram, m.group(2))}, {hex_like(rom, m.group(3))}]",  # noqa: B023
                    line,
                )
            elif key == ":config" and _SEGMENT_LINE.match(line) and segment_index < len(old_segments):
                segment = old_segments[segment_index][0]
                segment_index += 1
                base = new_segments[segment]
                line = _SEGMENT_LINE.sub(
                    lambda m: f"{m.group(1)}{m.group(2)}, {hex_like(base, m.group(3))}]",  # noqa: B023
                    line,
                )
            elif key in fields and line.lstrip().startswith("{"):
                line = _set_fields(line, fields[key])
            out.append(line)
            index += 1
        return "".join(out)


def hex_like(value: int, original: str) -> str:
    """`value` in hex, zero-padded to as many digits as `original` had."""
    digits = len(original) - 2 if original.lower().startswith("0x") else 0
    return f"0x{value:0{digits}X}"


def _set_fields(line: str, values: dict) -> str:
    """Replace, add (before the closing brace) or, for None, remove each field
    of a flow-map line. Numbers are written in hex, text as it is."""
    for name, value in values.items():
        pattern = re.compile(r"\b" + re.escape(name) + r": ([^,}]+?)\s*(?=[,}])")
        match = pattern.search(line)
        if value is None:
            if match:
                line = re.sub(r",\s*" + re.escape(name) + r": [^,}]+?\s*(?=[,}])", "", line, count=1)
            continue
        if isinstance(value, int):
            text = hex_like(value, match.group(1)) if match else f"0x{value:X}"
            if match and _same_number(match.group(1), value):
                continue
        else:
            text = str(value)
        if match:
            line = line[: match.start(1)] + text + line[match.end(1) :]
        else:
            line = re.sub(r"\s*\}", f", {name}: {text} }}", line, count=1)
    return line


def _same_number(text: str, value: int) -> bool:
    try:
        return int(text, 0) == value
    except ValueError:
        return False


def rewrite_fields(
    entry: dict, config: Config, new_config: Config, relocate: Callable[[int], int | None]
) -> dict[str, int] | None:
    """New values for the address fields of one entry, or None if one can't be relocated."""
    values = {}
    for name in ADDRESS_FIELDS:
        value = entry.get(name)
        if not isinstance(value, int):
            continue
        rom = relocate(config.to_rom(value))
        if rom is None:
            return None
        values[name] = new_config.from_rom(rom, value)
    return values
