#!/usr/bin/env python3
"""Make a custom language pack for PaperBoatDS from your own ROM.

  langpack.py extract ROM OUT_DIR [--language en|de|fr|es]
      Writes the ROM's messages in one language to editable .msg files (one per
      section) and a manifest.json to fill in. Output stays on your machine.

  langpack.py build MSG_DIR OUT.zip [--check-rom ROM]
      Compiles the edited .msg files and manifest.json into a pack. With
      --check-rom it also checks the pack against the ROM it was extracted from:
      same sections, same message counts, and every [Var] kept.

The pack format is described in src/port/lang/LanguagePack.h and the README.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
import zipfile
from dataclasses import dataclass
from pathlib import Path

import decomp

# Message archives in the normalised (z64) ROM.
US_ARCHIVE = 0x1B83000
PAL_ARCHIVES = {"en": 0x2030000, "de": 0x21B0000, "fr": 0x2330000, "es": 0x24B0000}

END_CODE = 0xFD
MAX_MESSAGE_SIZE = 0x400  # the game's message buffer (dma_load_msg)
MAX_SECTIONS = 0x100
MAX_MESSAGES = 0x10000
FORMAT_VERSION = 1
MAX_NAME_BYTES = 64
MANIFEST = "manifest.json"
MESSAGES = "messages.bin"
VAR_TAG = re.compile(r"\[Var\b[^\]]*\]", re.IGNORECASE)


class LangpackError(Exception):
    """A problem to report to the user, without a traceback."""


# ROM


def normalise(rom: bytes) -> bytes:
    """The ROM in z64 (big-endian) order, from any of the three dump orders."""
    magic = rom[:4]
    if magic == b"\x80\x37\x12\x40":
        return rom
    if magic == b"\x37\x80\x40\x12":  # .v64: 16-bit words swapped
        swapped = bytearray(rom)
        swapped[0::2], swapped[1::2] = rom[1::2], rom[0::2]
        return bytes(swapped)
    if magic == b"\x40\x12\x37\x80":  # .n64: 32-bit words reversed
        out = bytearray(len(rom))
        for i in range(0, len(rom) - len(rom) % 4, 4):
            out[i : i + 4] = rom[i : i + 4][::-1]
        return bytes(out)
    raise LangpackError("not an N64 ROM (unknown header)")


def region_of(rom: bytes) -> str:
    country = chr(rom[0x3E]) if len(rom) > 0x3E else "?"
    if country == "E":
        return "us"
    if country == "P":
        return "pal"
    raise LangpackError(f"unknown ROM region (country code {country!r})")


def archive_base(region: str, language: str) -> int:
    if region == "us":
        if language != "en":
            raise LangpackError("the US ROM has English only")
        return US_ARCHIVE
    if language not in PAL_ARCHIVES:
        raise LangpackError(f"the PAL ROM has no language {language!r} (en, de, fr, es)")
    return PAL_ARCHIVES[language]


# Archives


@dataclass(frozen=True)
class Message:
    offset: int  # from the archive start
    size: int


def _word(data: bytes, at: int) -> int:
    if at < 0 or at + 4 > len(data):
        raise LangpackError(f"message table runs past the end at 0x{at:X}")
    return int.from_bytes(data[at : at + 4], "big")


def read_archive(data: bytes, base: int = 0) -> list[list[Message]]:
    """The messages of each section of the archive at `base` in `data`."""
    sections: list[list[Message]] = []
    for section in range(MAX_SECTIONS + 1):
        table = _word(data, base + section * 4)
        if table == 0:
            return sections
        offsets = []
        for entry in range(MAX_MESSAGES + 1):
            offset = _word(data, base + table + entry * 4)
            if offset == table:
                break
            offsets.append(offset)
        else:
            raise LangpackError(f"section {section:02X} has no end marker")
        ends = offsets[1:] + [table]
        if any(not 0 < start < end for start, end in zip(offsets, ends, strict=True)):
            raise LangpackError(f"section {section:02X} has out-of-order messages")
        sections.append([Message(start, end - start) for start, end in zip(offsets, ends, strict=True)])
    raise LangpackError("the archive has no section table end")


def write_archive(sections: list[list[bytes]]) -> bytes:
    """An archive in the game's layout (as the decomp's combine.py writes it)."""
    out = bytearray((len(sections) + 1) * 4)
    for section, messages in enumerate(sections):
        offsets = []
        for message in messages:
            offsets.append(len(out))
            out += message
        table = len(out)
        out[section * 4 : section * 4 + 4] = table.to_bytes(4, "big")
        for offset in offsets:
            out += offset.to_bytes(4, "big")
        out += table.to_bytes(4, "big")
        while len(out) % 0x10:
            out += b"\0\0\0\0"
    return bytes(out)


# Manifest


def check_manifest(manifest: object) -> dict[str, object]:
    """The manifest if it follows the game's rules (LanguagePack::ParseManifest)."""
    if not isinstance(manifest, dict):
        raise LangpackError(f"{MANIFEST} is not a JSON object")
    if manifest.get("format") != FORMAT_VERSION or isinstance(manifest.get("format"), bool):
        raise LangpackError(f'{MANIFEST}: "format" must be {FORMAT_VERSION}')
    name = manifest.get("name")
    if (
        not isinstance(name, str)
        or not name.strip()
        or len(name.encode()) > MAX_NAME_BYTES
        or "\n" in name
        or "\r" in name
    ):
        raise LangpackError(f'{MANIFEST}: "name" must be non-blank, one line, at most {MAX_NAME_BYTES} bytes')
    rom = manifest.get("rom")
    if rom not in ("us", "pal"):
        raise LangpackError(f'{MANIFEST}: "rom" must be "us" or "pal"')
    allowed = ["en"] if rom == "us" else list(PAL_ARCHIVES)
    if manifest.get("base") not in allowed:
        raise LangpackError(f'{MANIFEST}: "base" must be one of {", ".join(allowed)} for the {rom} ROM')
    return manifest


# Commands


def extract(rom_path: Path, out_dir: Path, language: str) -> int:
    rom = normalise(rom_path.read_bytes())
    region = region_of(rom)
    base = archive_base(region, language)
    sections = read_archive(rom, base)

    out_dir.mkdir(parents=True, exist_ok=True)
    count = 0
    for section, messages in enumerate(sections):
        blocks = []
        for index, message in enumerate(messages):
            start = base + message.offset
            markup = decomp.decode(rom[start : start + message.size])
            # The decoder already indents every line after the first.
            blocks.append(f"#message:{section:02X}:{index:03X} {{\n\t{markup}\n}}\n")
            count += 1
        (out_dir / f"{section:02X}.msg").write_text("\n".join(blocks), encoding="utf-8")

    manifest = {"format": FORMAT_VERSION, "name": "My language", "rom": region, "base": language}
    (out_dir / MANIFEST).write_text(json.dumps(manifest, indent=4) + "\n", encoding="utf-8")
    print(f"Wrote {count} messages in {len(sections)} sections to {out_dir}. Edit them, set the name in {MANIFEST},")
    print(f"then run: {Path(sys.argv[0]).name} build {out_dir} my_language.zip --check-rom {rom_path}")
    return count


def compile_dir(msg_dir: Path) -> list[list[bytes]]:
    """Every message of the .msg files in `msg_dir`, by section and index, checked for the game."""
    files = sorted(msg_dir.glob("*.msg"))
    if not files:
        raise LangpackError(f"no .msg files in {msg_dir}")
    by_id: dict[tuple[int, int], bytes] = {}
    for path in files:
        try:
            compiled = decomp.compile_msg(path)
        except decomp.CompileError as e:
            raise LangpackError(str(e)) from e
        for message in compiled:
            section, index = message.get("section"), message.get("index")
            if section is None or index is None:
                raise LangpackError(f"{path.name}: every message needs a #message:SECTION:INDEX id")
            if (section, index) in by_id:
                raise LangpackError(f"{path.name}: message {section:02X}:{index:03X} is defined twice")
            data = bytes(message["bytes"])
            # The compiler pads each message with zeros after its end code.
            text = data.rstrip(b"\0")
            if not text or text[-1] != END_CODE:
                raise LangpackError(f"{path.name}: message {section:02X}:{index:03X} does not end with [End]")
            if len(text) > MAX_MESSAGE_SIZE:
                raise LangpackError(
                    f"{path.name}: message {section:02X}:{index:03X} is {len(text)} bytes; "
                    f"the game's buffer holds {MAX_MESSAGE_SIZE}"
                )
            by_id[(section, index)] = data

    count = max(section for section, _ in by_id) + 1
    sections: list[list[bytes]] = []
    for section in range(count):
        indexes = sorted(index for s, index in by_id if s == section)
        if indexes != list(range(len(indexes))):
            raise LangpackError(f"section {section:02X}: message indexes must run from 000 with no gaps")
        sections.append([by_id[(section, index)] for index in indexes])
    return sections


def check_against_rom(sections: list[list[bytes]], rom_path: Path, manifest: dict[str, object]) -> None:
    """Same sections and message counts as the ROM's base language, and every [Var] kept."""
    rom = normalise(rom_path.read_bytes())
    region = region_of(rom)
    if region != manifest["rom"]:
        raise LangpackError(f'the manifest says "rom": "{manifest["rom"]}" but {rom_path.name} is the {region} ROM')
    base = archive_base(region, str(manifest["base"]))
    original = read_archive(rom, base)
    if len(original) != len(sections):
        raise LangpackError(f"the pack has {len(sections)} sections; the ROM has {len(original)}")
    for section, (ours, theirs) in enumerate(zip(sections, original, strict=True)):
        if len(ours) != len(theirs):
            raise LangpackError(f"section {section:02X} has {len(ours)} messages; the ROM has {len(theirs)}")
        for index, (data, message) in enumerate(zip(ours, theirs, strict=True)):
            start = base + message.offset
            expected = sorted(VAR_TAG.findall(decomp.decode(rom[start : start + message.size])))
            found = sorted(VAR_TAG.findall(decomp.decode(data)))
            if expected != found:
                raise LangpackError(
                    f"message {section:02X}:{index:03X} must keep its variables {expected or 'none'}, has {found}"
                )


def build(msg_dir: Path, out: Path, check_rom: Path | None) -> int:
    manifest_path = msg_dir / MANIFEST
    try:
        manifest = check_manifest(json.loads(manifest_path.read_text(encoding="utf-8")))
    except FileNotFoundError as e:
        raise LangpackError(f"no {MANIFEST} in {msg_dir}") from e
    except json.JSONDecodeError as e:
        raise LangpackError(f"{MANIFEST} is not valid JSON: {e}") from e

    sections = compile_dir(msg_dir)
    if check_rom is not None:
        check_against_rom(sections, check_rom, manifest)

    archive = write_archive(sections)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as pack:
        pack.writestr(MANIFEST, json.dumps(manifest, indent=4, ensure_ascii=False) + "\n")
        pack.writestr(MESSAGES, archive)
    count = sum(len(s) for s in sections)
    print(f'Built "{manifest["name"]}": {count} messages in {len(sections)} sections, {out}')
    return count


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    extract_cmd = commands.add_parser("extract", help="write a ROM's messages to editable .msg files")
    extract_cmd.add_argument("rom", type=Path)
    extract_cmd.add_argument("out_dir", type=Path)
    extract_cmd.add_argument("--language", default="en", choices=["en", "de", "fr", "es"])
    build_cmd = commands.add_parser("build", help="compile .msg files and manifest.json into a pack")
    build_cmd.add_argument("msg_dir", type=Path)
    build_cmd.add_argument("out", type=Path)
    build_cmd.add_argument("--check-rom", type=Path)
    args = parser.parse_args(argv)
    try:
        if args.command == "extract":
            extract(args.rom, args.out_dir, args.language)
        else:
            build(args.msg_dir, args.out, args.check_rom)
    except (LangpackError, OSError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
