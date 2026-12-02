"""Tests for messages.py, on synthetic message archives."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from messages import Message, match_sections, message_bytes, read_archive  # noqa: E402


def archive(sections, base=0, rom_size=0x4000):
    """A ROM holding an archive at `base`. Each section is a list of message
    bytes; messages are 4-aligned and padded, as in the game."""
    table_size = 4 * (len(sections) + 1)
    body = bytearray()
    section_tables = []
    for messages in sections:
        offsets = []
        for text in messages:
            offsets.append(table_size + len(body))
            body += text + bytes(-len(text) % 4)
        table = table_size + len(body)
        section_tables.append(table)
        for offset in offsets:
            body += offset.to_bytes(4, "big")
        body += table.to_bytes(4, "big")
    header = b"".join(table.to_bytes(4, "big") for table in section_tables) + bytes(4)
    rom = bytearray(rom_size)
    rom[base : base + len(header) + len(body)] = header + body
    return bytes(rom)


class ReadArchiveTest(unittest.TestCase):
    def test_reads_sections_and_sizes(self):
        rom = archive([[b"\x10\x11\xfd", b"\x12\xfd"], [b"\x13\x14\x15\x16\xfd"]], base=0x100)
        sections = read_archive(rom, 0x100)
        self.assertEqual([len(s) for s in sections], [2, 1])
        # Header: two section offsets and the end marker (12 bytes).
        self.assertEqual(sections[0][0], Message(12, 4))
        self.assertEqual(sections[0][1], Message(16, 4))
        self.assertEqual(sections[1][0].size, 8)

    def test_message_bytes_stop_at_the_end_code(self):
        rom = archive([[b"\x10\x11\xfd"]])
        message = read_archive(rom, 0)[0][0]
        self.assertEqual(message_bytes(rom, 0, message), b"\x10\x11\xfd")

    def test_a_section_without_end_marker(self):
        rom = bytearray(archive([[b"\x10\xfd"]]))
        table = int.from_bytes(rom[0:4], "big")
        rom[table + 4 : table + 8] = (0x10).to_bytes(4, "big")  # replaces the end marker
        with self.assertRaises(ValueError):
            read_archive(bytes(rom[: table + 8]), 0)


class MatchSectionsTest(unittest.TestCase):
    def match(self, us_sections, pal_sections):
        us, pal = archive(us_sections), archive(pal_sections)
        return match_sections(us, 0, read_archive(us, 0), pal, 0, read_archive(pal, 0))

    def test_same_counts_match_by_index(self):
        result = self.match([[b"\x10\xfd", b"\x11\xfd"]], [[b"\x10\xfd", b"\x12\xfd"]])
        self.assertEqual(result[0].indexes, [0, 1])
        self.assertFalse(result[0].aligned)
        self.assertEqual(result[0].identical, 1)

    def test_inserted_messages_are_skipped(self):
        us = [[b"\x10\xfd", b"\x11\xfd", b"\x12\xfd"]]
        pal = [[b"\x10\xfd", b"\x20\x21\xfd", b"\x11\xfd", b"\x12\xfd"]]
        result = self.match(us, pal)
        self.assertEqual(result[0].indexes, [0, 2, 3])
        self.assertTrue(result[0].aligned)

    def test_reworded_messages_pair_with_the_closest_text(self):
        us = [[b"\x10\xfd", b"Hello there friend\xfd", b"\x12\xfd"]]
        pal = [[b"\x10\xfd", b"\x30\x31\x32\xfd", b"Hello there, friend\xfd", b"\x12\xfd"]]
        self.assertEqual(self.match(us, pal)[0].indexes, [0, 2, 3])

    def test_a_message_with_no_counterpart(self):
        us = [[b"\x10\xfd", b"\x99\x98\x97\x96\xfd", b"\x12\xfd"]]
        pal = [[b"\x10\xfd", b"\x12\xfd", b"\x13\xfd", b"\x14\xfd"]]
        self.assertIsNone(self.match(us, pal)[0].indexes[1])

    def test_section_counts_must_agree(self):
        with self.assertRaises(ValueError):
            self.match([[b"\xfd"]], [[b"\xfd"], [b"\xfd"]])


if __name__ == "__main__":
    unittest.main()
