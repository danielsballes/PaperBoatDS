"""Message archives: read their tables and match US message ids to PAL ones.

An archive starts with a table of section offsets, ended by 0. Each section's
messages are followed by the section's own table of message offsets, ended by
an entry that points at the table itself. Offsets are from the archive start.
A message runs up to the next message of its section, or up to the table.

The port's code uses US message ids (section << 16 | index). The PAL archives
(one per language, same layout) have the same sections, but a few hold extra
messages, so an index can mean a different message. Inside such a section the
US and PAL English messages are aligned by content to find each US message's
PAL index. The German, French and Spanish archives use the same indexes as the
English one.
"""

from __future__ import annotations

import difflib
from dataclasses import dataclass

MAX_SECTIONS = 0x100
MAX_MESSAGES = 0x10000


@dataclass(frozen=True)
class Message:
    offset: int  # from the archive start
    size: int


def _word(rom: bytes, address: int) -> int:
    if address + 4 > len(rom):
        raise ValueError(f"message table runs past the ROM end at 0x{address:X}")
    return int.from_bytes(rom[address : address + 4], "big")


def read_archive(rom: bytes, base: int) -> list[list[Message]]:
    """The messages of each section of the archive at `base`."""
    sections = []
    for index in range(MAX_SECTIONS):
        table = _word(rom, base + 4 * index)
        if table == 0:
            break
        offsets = []
        for entry in range(MAX_MESSAGES):
            offset = _word(rom, base + table + 4 * entry)
            if offset == table:
                break
            offsets.append(offset)
        else:
            raise ValueError(f"section {index:#x} at 0x{base + table:X} has no end marker")
        ends = offsets[1:] + [table]
        for offset, end in zip(offsets, ends, strict=True):
            if not 0 < offset < end:
                raise ValueError(f"section {index:#x} has an out-of-order message at 0x{offset:X}")
        sections.append([Message(offset, end - offset) for offset, end in zip(offsets, ends, strict=True)])
    else:
        raise ValueError(f"archive at 0x{base:X} has no section table end")
    return sections


def message_bytes(rom: bytes, base: int, message: Message) -> bytes:
    """The message up to its end code (0xFD), without the padding after it."""
    data = rom[base + message.offset : base + message.offset + message.size]
    end = data.find(b"\xfd")
    return data[: end + 1] if end >= 0 else data


@dataclass
class SectionMatch:
    """US index -> PAL index (None: the US message has no PAL counterpart)."""

    section: int
    indexes: list
    aligned: bool  # False: same count, matched index by index
    identical: int  # how many matched messages have the same bytes


def match_sections(
    us_rom: bytes, us_base: int, us: list[list[Message]], pal_rom: bytes, pal_base: int, pal: list[list[Message]]
) -> list[SectionMatch]:
    if len(us) != len(pal):
        raise ValueError(f"the archives have {len(us)} and {len(pal)} sections")
    matches = []
    for section, (us_messages, pal_messages) in enumerate(zip(us, pal, strict=True)):
        us_text = [message_bytes(us_rom, us_base, message) for message in us_messages]
        pal_text = [message_bytes(pal_rom, pal_base, message) for message in pal_messages]
        if len(us_messages) == len(pal_messages):
            indexes = list(range(len(us_messages)))
            aligned = False
        else:
            indexes = _align(us_text, pal_text)
            aligned = True
        identical = sum(1 for u, p in enumerate(indexes) if p is not None and us_text[u] == pal_text[p])
        matches.append(SectionMatch(section, indexes, aligned, identical))
    return matches


def _align(us_text: list[bytes], pal_text: list[bytes]) -> list:
    """Each US message's PAL index: equal runs first, then the messages left
    between them paired in order when both sides have the same number."""
    matcher = difflib.SequenceMatcher(a=us_text, b=pal_text, autojunk=False)
    indexes: list = [None] * len(us_text)
    for tag, us_start, us_end, pal_start, pal_end in matcher.get_opcodes():
        if tag == "equal" or (tag == "replace" and us_end - us_start == pal_end - pal_start):
            for offset in range(us_end - us_start):
                indexes[us_start + offset] = pal_start + offset
        elif tag == "replace":
            # Unequal blocks: pair each US message with the most similar PAL one, in order.
            pal_index = pal_start
            for us_index in range(us_start, us_end):
                best, best_ratio = None, 0.6
                for candidate in range(pal_index, pal_end):
                    ratio = difflib.SequenceMatcher(a=us_text[us_index], b=pal_text[candidate]).ratio()
                    if ratio > best_ratio:
                        best, best_ratio = candidate, ratio
                if best is not None:
                    indexes[us_index] = best
                    pal_index = best + 1
    return indexes
