"""Tests for the pieces of make_pal_yamls.py that don't need the real ROMs."""

import os
import random
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from test_messages import archive  # noqa: E402

from make_pal_yamls import (  # noqa: E402
    FileRelocation,
    dangling_pointers,
    make_messages,
    message_file_name,
    read_rom,
    relocate_files,
)
from relocate import Asset, Status  # noqa: E402
from yamlfile import AssetFile, Config  # noqa: E402


def command(opcode, w1, w0_rest=0):
    return bytes([opcode]) + w0_rest.to_bytes(3, "big") + w1.to_bytes(4, "big")


class ReadRomTest(unittest.TestCase):
    def read(self, data):
        with tempfile.NamedTemporaryFile(delete=False) as out:
            out.write(data)
        try:
            return read_rom(out.name)
        finally:
            os.unlink(out.name)

    def test_every_byte_order_reads_big_endian(self):
        z64 = bytes.fromhex("80371240") + bytes(range(1, 13))
        v64 = bytes(b for pair in zip(z64[1::2], z64[0::2], strict=True) for b in pair)
        n64 = b"".join(z64[pos : pos + 4][::-1] for pos in range(0, len(z64), 4))
        self.assertEqual(self.read(z64), z64)
        self.assertEqual(self.read(v64), z64)
        self.assertEqual(self.read(n64), z64)

    def test_not_a_rom(self):
        with self.assertRaises(SystemExit):
            self.read(b"PK\x03\x04" + bytes(12))


def placed(key, us, pal, status=Status.FOUND, size=16):
    asset = Asset("f", key, {"type": "BLOB"}, us, size)
    asset.pal, asset.status, asset.size_used = pal, status, size
    return asset


class FileRelocationTest(unittest.TestCase):
    def test_asset_starts_and_addresses_inside(self):
        moved = FileRelocation([placed("a", 0x1000, 0x5000), placed("b", 0x1100, 0x5200)])
        self.assertEqual(moved.move(0x1100), 0x5200)
        self.assertEqual(moved.move(0x1010), 0x5010)  # moves with "a"
        self.assertEqual(moved.move(0x1180), 0x5280)  # moves with "b"
        self.assertEqual(moved.move(0x0F00), 0x4F00)  # before everything: with "a"

    def test_nothing_placed(self):
        self.assertIsNone(FileRelocation([]).move(0x1000))


class DanglingPointersTest(unittest.TestCase):
    def test_reports_pointers_to_no_asset(self):
        rom = bytearray(0x200)
        rom[0x100:0x118] = command(0x01, 0x0A000000, 0x1000) + command(0xDE, 0x0A000080) + command(0xDF, 0)
        config = Config({0x0A: 0x0})
        spans = [(0x0, 0x40, "vtx"), (0x100, 0x18, "dl")]
        self.assertEqual(dangling_pointers(bytes(rom), config, spans, {"dl"}), ["dl: G_DL 0x0A000080"])

    def test_vram_pointers_use_the_window(self):
        rom = bytearray(0x200)
        rom[0x100:0x110] = command(0xDC, 0x80241008, 0x080000) + command(0xDF, 0)
        config = Config({}, (0x80241000, 0x40))
        self.assertEqual(
            dangling_pointers(bytes(rom), config, [(0x40, 0x18, "lights"), (0x100, 0x10, "dl")], {"dl"}), []
        )

    def test_other_segments_are_not_checked(self):
        rom = bytearray(0x200)
        rom[0x100:0x110] = command(0xFD, 0x09000000) + command(0xDF, 0)
        self.assertEqual(dangling_pointers(bytes(rom), Config({0x0A: 0}), [(0x100, 0x10, "dl")], {"dl"}), [])


class RelocateFilesTest(unittest.TestCase):
    """The whole pipeline on a two-file synthetic layout."""

    def test_entity_and_overlay(self):
        rng = random.Random(7)
        texture, vertices = rng.randbytes(0x200), rng.randbytes(0x40)
        lights = bytes(0x18)
        us, pal = bytearray(0x10000), bytearray(0x10000)

        # Entity at 0x2000 (US) and 0x3000 (PAL): texture, then a display list loading it.
        entity_list = command(0xFD, 0x0A000000, 0x100000) + command(0xDF, 0)
        us[0x2000:0x2200], us[0x2200:0x2210] = texture, entity_list
        pal[0x3000:0x3200], pal[0x3200:0x3210] = texture, entity_list

        # Overlay data at 0x6000 (US, VRAM 0x80240000) and 0x8100 (PAL, the data
        # now 0x100 into the overlay): lights, vertices, a display list using both.
        def overlay_list(vram):
            return command(0xDC, vram, 0x080000) + command(0x01, vram + 0x18, 0x004008) + command(0xDF, 0)

        us[0x6000:0x6018], us[0x6018:0x6058], us[0x6058:0x6070] = lights, vertices, overlay_list(0x80240000)
        pal[0x8100:0x8118], pal[0x8118:0x8158], pal[0x8158:0x8170] = lights, vertices, overlay_list(0x80240100)

        entity = AssetFile.load(
            "entities/Thing.yml",
            ":config:\n  segments:\n    - [0x0A, 0x2000]\n  virtual: [0x0A000000, 0x2000]\n\n"
            "tex:\n  { type: TEXTURE, format: CI8, offset: 0x0A000000, width: 32, height: 16, symbol: tex }\n"
            "dl:\n  { type: GFX, offset: 0x0A000200, symbol: dl }\n",
        )
        overlay = AssetFile.load(
            "world/thing.yml",
            ":config:\n  virtual: [0x80240000, 0x6000]\n\n"
            "lights:\n  { type: LIGHTS, offset: 0x6000, symbol: lights }\n"
            "vtx:\n  { type: VTX, offset: 0x6018, count: 4, symbol: vtx }\n"
            "dl:\n  { type: GFX, offset: 0x6058, symbol: dl }\n",
        )
        result = relocate_files([entity, overlay], bytes(us), bytes(pal), {}, by_name=False)

        self.assertEqual(result["dangling"], [])
        self.assertTrue(all(asset.status == Status.FOUND for asset in result["assets"]))
        entity_text = result["files"]["entities/Thing.yml"]
        self.assertIn("    - [0x0A, 0x3000]", entity_text)
        self.assertIn("offset: 0x0A000200", entity_text)
        overlay_text = result["files"]["world/thing.yml"]
        self.assertIn("virtual: [0x80240100, 0x8100]", overlay_text)
        self.assertIn("{ type: LIGHTS, offset: 0x8100, symbol: lights }", overlay_text)
        self.assertIn("{ type: GFX, offset: 0x8158, symbol: dl }", overlay_text)

    def test_overrides_place_what_the_search_cannot(self):
        file = AssetFile.load("charset.yml", "charset:\n  { type: PM64:CHARSET, offset: 0x1000, size: 0x40 }\n")
        us, pal = bytes(0x4000), bytes(0x4000)
        overrides = {"charset.yml": {"charset": {"offset": 0x2000}}}
        result = relocate_files([file], us, pal, overrides, by_name=False)
        self.assertIn("offset: 0x2000, size: 0x40", result["files"]["charset.yml"])

    def test_overrides_can_leave_an_asset_out(self):
        file = AssetFile.load("t.yml", "a:\n  { type: BLOB, offset: 0x1000, size: 0x40 }\n")
        result = relocate_files([file], bytes(0x4000), bytes(0x4000), {"t.yml": {"a": None}}, by_name=False)
        self.assertNotIn("a:", result["files"]["t.yml"])


class MessagesTest(unittest.TestCase):
    """Message YAMLs and the index table, on synthetic archives."""

    def setUp(self):
        self.us = archive([[b"\x10\xfd", b"Hello\xfd", b"Bye\xfd"]], base=0x100)
        # PAL English gained a message in the middle; German has the same layout.
        en = archive([[b"\x10\xfd", b"Hello\xfd", b"New\xfd", b"Bye\xfd"]], base=0x1000, rom_size=0x2000)
        de = archive([[b"\x10\xfd", b"Hallo\xfd", b"Neu\xfd", b"Tschuess\xfd"]], base=0x1000, rom_size=0x2000)
        pal = bytearray(0x4000)
        pal[0x1000:0x2000] = en[0x1000:0x2000]
        pal[0x3000:0x4000] = de[0x1000:0x2000]
        self.pal = bytes(pal)
        self.us_file = AssetFile.load(
            "messages.yml",
            ":config:\n  segments:\n    - [1, 0x100]\n  no_compression: true\n\n"
            "MSG_A:\n  { type: BLOB, offset: 0x8, size: 0x4 }\n"
            "MSG_B:\n  { type: BLOB, offset: 0xC, size: 0x8 }\n"
            "MSG_C:\n  { type: BLOB, offset: 0x14, size: 0x4 }\n",
        )
        self.messages = make_messages(self.us_file, self.us, self.pal, {"en": 0x1000, "de": 0x3000})

    def test_english_keeps_one_asset_per_message(self):
        english = self.messages.files["messages.yml"]
        self.assertIn("- [1, 0x1000]", english)
        # MSG_C is "Bye", the PAL archive's fourth message (offset 0x18).
        self.assertIn("MSG_C:\n  { type: BLOB, offset: 0x18, size: 0x4 }", english)
        self.assertEqual(self.messages.unmatched, [])

    def test_other_languages_are_one_archive_asset(self):
        german = self.messages.files["messages_de.yml"]
        # Header (8 bytes: one section, end marker), 4 messages up to 0x24,
        # then the section table: 4 offsets and its end marker.
        self.assertIn("- [1, 0x3000]", german)
        self.assertIn("{ type: BLOB, offset: 0x0, size: 0x38, symbol: gMessageArchive_de }", german)
        self.assertEqual(sorted(self.messages.files), ["messages.yml", "messages_de.yml", "messages_en.yml"])

    def test_english_is_also_one_archive_asset(self):
        # For the PAL-only messages, which have no US id to be extracted under.
        english = self.messages.files["messages_en.yml"]
        self.assertIn("- [1, 0x1000]", english)
        self.assertIn("symbol: gMessageArchive_en }", english)

    def test_the_index_table_lists_sections_that_moved(self):
        table = self.messages.index_table
        self.assertIn("constexpr int16_t kSection00[] = {\n    0, 1, 3,\n};", table)
        self.assertIn("{ 0x00, kSection00, std::size(kSection00) },", table)

    def test_file_names(self):
        self.assertEqual(message_file_name("en"), "messages.yml")
        self.assertEqual(message_file_name("fr"), "messages_fr.yml")


if __name__ == "__main__":
    unittest.main()
