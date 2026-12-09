"""Tests for the PAL-only map textures in textures.py."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mapfs import MapfsFile  # noqa: E402
from textures import c_table, pal_only_textures, walk_archive, yaml_entries  # noqa: E402

BASE = 0x100


def header(name, w, h, fmt=2, depth=0, variant=0, extra=0):
    raw = name.encode().ljust(32, b"\0")
    raw += (0).to_bytes(2, "big") + w.to_bytes(2, "big") + (0).to_bytes(2, "big") + h.to_bytes(2, "big")
    raw += bytes([variant, extra, 0, fmt, depth, 0x22, 0x22, 2])
    return raw


def archive(*textures):
    """A ROM with an archive at BASE: each texture is (name, w, h, fmt, depth, variant)."""
    data = b""
    for name, w, h, fmt, depth, variant in textures:
        data += header(name, w, h, fmt, depth, variant)
        raster = w * h // 2 if depth == 0 else w * h * (1, 2)[depth - 1] if depth in (1, 2) else w * h
        data += bytes(raster) + (bytes(0x20) if fmt == 2 and depth == 0 else b"")
    rom = bytes(BASE) + data + bytes(0x40)
    return rom, MapfsFile("mac_tex", BASE, len(data), len(data))


class WalkArchiveTest(unittest.TestCase):
    def test_steps_over_each_raster_and_palette(self):
        rom, arch = archive(("signtif", 64, 32, 2, 0, 0), ("walltif", 32, 32, 3, 1, 0))
        textures = walk_archive(rom, arch)
        self.assertEqual([t.name for t in textures], ["signtif", "walltif"])
        self.assertEqual(textures[0].raster, BASE + 0x30)
        self.assertEqual(textures[1].raster, BASE + 0x30 + 0x400 + 0x20 + 0x30)
        self.assertEqual((textures[0].format, textures[1].format), ("CI4", "IA8"))


class PalOnlyTexturesTest(unittest.TestCase):
    def setUp(self):
        self.rom, arch = archive(
            ("signtif", 64, 32, 2, 0, 0),
            ("signP1tif", 64, 32, 2, 0, 1),
            ("signP2tif", 64, 32, 2, 0, 1),
            ("walltif", 32, 32, 3, 1, 0),
        )
        self.pal = walk_archive(self.rom, arch)

    def test_finds_the_textures_the_us_archive_lacks_and_what_they_follow(self):
        extra = pal_only_textures(["signtif", "walltif"], self.pal)
        self.assertEqual(
            [(e.texture.name, e.after) for e in extra], [("signP1tif", "signtif"), ("signP2tif", "signP1tif")]
        )

    def test_the_us_textures_must_keep_their_order(self):
        with self.assertRaises(ValueError):
            pal_only_textures(["walltif", "signtif"], self.pal)

    def test_yaml_entries_follow_the_us_style(self):
        text = yaml_entries(pal_only_textures(["signtif", "walltif"], self.pal))
        raster = BASE + 0x30 + 0x420 + 0x30
        self.assertIn(
            f"signP1tif:\n  {{ type: TEXTURE, format: CI4, offset: 0x{raster:X}, width: 64, height: 32, "
            f"tlut: 0x{raster + 0x400:X}, symbol: signP1tif }}\n",
            text,
        )
        self.assertIn("signP1tif_tlut:\n  { type: TEXTURE, format: TLUT", text)

    def test_the_c_table_names_each_texture_and_its_place(self):
        table = c_table({"mac_tex": pal_only_textures(["signtif", "walltif"], self.pal)})
        self.assertIn('static const ALIGN_ASSET(2) char signP1tif[] = "__OTR__textures/mac_tex/signP1tif";', table)
        self.assertIn(
            '{ "mac_tex", "signtif", { "signP1tif", signP1tif, NULL, 64, 32, 2, 0, 2, 2, 2, 0, 0, 0, 1,', table
        )


if __name__ == "__main__":
    unittest.main()
