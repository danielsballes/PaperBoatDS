"""Tests for yamlfile.py."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from yamlfile import AssetFile, Config, hex_like, rewrite_fields  # noqa: E402

ENTITY = """\
:config:
  segments:
    - [0x0A, 0xE4B2E0]
  virtual: [0x0A000000, 0xE4B2E0]

# Vertices
vtx_0:
  { type: VTX, offset: 0x0A000000, count: 20, symbol: vtx_0 }
tex_900:
  { type: TEXTURE, format: CI4, offset: 0x0A000900, width: 32, height: 32, tlut: 0x0A000B00, symbol: tex_900 }
gone:
  { type: GFX, offset: 0x0A001000, symbol: gone }
"""

OVERLAY = """\
:config:
  virtual: [0x80240000, 0x8EBE20]

records_screen:
  { type: GFX, offset: 0x8FEB70, size: 0x70, symbol: kmr_20_records_screen_gfx }
"""


class ConfigTest(unittest.TestCase):
    def test_segmented_offsets(self):
        config = Config({0x0A: 0xE4B2E0})
        self.assertEqual(config.to_rom(0x0A000900), 0xE4BBE0)
        self.assertEqual(Config({0x0A: 0xEB82F0}).from_rom(0xEB8BF0, 0x0A000900), 0x0A000900)

    def test_plain_offsets(self):
        config = Config({0x01: 0x01000000})
        self.assertEqual(config.to_rom(0x8FEB70), 0x8FEB70)
        self.assertEqual(config.from_rom(0x2610186, 0x22F1DC6), 0x2610186)

    def test_an_identity_segment_is_a_plain_window(self):
        # sprites.yml: segment 1 at 0x01000000; PAL addresses past 0x01FFFFFF stay plain.
        config = Config({0x01: 0x01000000})
        self.assertEqual(config.to_rom(0x01943010), 0x01943010)
        self.assertEqual(config.from_rom(0x02610186, 0x01943010), 0x02610186)
        self.assertEqual(config.relocatable_segments(), [])

    def test_outside_the_segment(self):
        with self.assertRaises(ValueError):
            Config({0x0A: 0x100000}).from_rom(0x2000000, 0x0A000000)

    def test_a_plain_address_that_reads_as_a_segment(self):
        with self.assertRaises(ValueError):
            Config({0x0A: 0x100000}).from_rom(0x0A000010, 0x500)

    def test_segments_named_by_file_are_rejected(self):
        with self.assertRaises(ValueError):
            Config.parse({"segments": [[0x06, "object_jya_obj"]]})


class HexTest(unittest.TestCase):
    def test_keeps_the_padding(self):
        self.assertEqual(hex_like(0xA000900, "0x0A000000"), "0x0A000900")
        self.assertEqual(hex_like(0x1234, "0x10"), "0x1234")
        self.assertEqual(hex_like(0x18, "24"), "0x18")


class RewriteTest(unittest.TestCase):
    def test_moves_the_segment_and_keeps_everything_else(self):
        file = AssetFile.load("entities/SaveBlock.yml", ENTITY)
        config = Config({0x0A: 0xEB82F0}, (0x0A000000, 0xEB82F0))
        text = file.rewrite(config, {}, dropped={"gone"})
        self.assertIn("    - [0x0A, 0xEB82F0]\n", text)
        self.assertIn("  virtual: [0x0A000000, 0xEB82F0]\n", text)
        self.assertIn("# Vertices\n", text)
        self.assertIn("{ type: VTX, offset: 0x0A000000, count: 20, symbol: vtx_0 }", text)
        self.assertNotIn("gone", text)

    def test_replaces_fields_in_place(self):
        file = AssetFile.load("entities/SaveBlock.yml", ENTITY)
        text = file.rewrite(file.config, {"tex_900": {"offset": 0x0A000880, "tlut": 0x0A000A80}})
        self.assertIn(
            "{ type: TEXTURE, format: CI4, offset: 0x0A000880, width: 32, height: 32, tlut: 0x0A000A80, symbol: tex_900 }",  # noqa: E501
            text,
        )

    def test_adds_a_missing_field(self):
        file = AssetFile.load("world/world_kmr_20.yml", OVERLAY)
        text = file.rewrite(file.config, {"records_screen": {"extra": 0x10}})
        self.assertIn("symbol: kmr_20_records_screen_gfx, extra: 0x10 }", text)

    def test_sets_text_and_removes_fields(self):
        file = AssetFile.load("entities/SaveBlock.yml", ENTITY)
        text = file.rewrite(file.config, {"tex_900": {"format": "IA4", "tlut": None}})
        self.assertIn(
            "{ type: TEXTURE, format: IA4, offset: 0x0A000900, width: 32, height: 32, symbol: tex_900 }", text
        )

    def test_moves_the_vram_window(self):
        file = AssetFile.load("world/world_kmr_20.yml", OVERLAY)
        text = file.rewrite(Config({}, (0x80240000, 0x9532B0)), {"records_screen": {"offset": 0x966000}})
        self.assertIn("  virtual: [0x80240000, 0x9532B0]\n", text)
        self.assertIn("offset: 0x966000, size: 0x70", text)

    def test_unchanged_values_keep_their_spelling(self):
        file = AssetFile.load("world/world_kmr_20.yml", OVERLAY)
        self.assertEqual(file.rewrite(file.config, {"records_screen": {"offset": 0x8FEB70, "size": 0x70}}), OVERLAY)


class RewriteFieldsTest(unittest.TestCase):
    def test_moves_every_address_field(self):
        entry = {"type": "TEXTURE", "offset": 0x0A000900, "tlut": 0x0A000B00, "width": 32}
        old, new = Config({0x0A: 0x1000}), Config({0x0A: 0x5000})
        values = rewrite_fields(entry, old, new, lambda rom: rom + 0x4000 + 0x10)
        self.assertEqual(values, {"offset": 0x0A000910, "tlut": 0x0A000B10})

    def test_gives_up_when_an_address_has_nowhere_to_go(self):
        entry = {"type": "TEXTURE", "offset": 0x100, "tlut": 0x300}
        self.assertIsNone(rewrite_fields(entry, Config(), Config(), lambda rom: None if rom == 0x300 else rom))


if __name__ == "__main__":
    unittest.main()
