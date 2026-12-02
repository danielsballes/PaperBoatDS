"""Tests for relocate.py, on small synthetic ROMs (no game data)."""

import os
import random
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from relocate import Asset, Locator, Needle, Status, asset_size, display_list_size  # noqa: E402


def noise(size, seed):
    """Bytes that won't match anything else by chance."""
    return random.Random(seed).randbytes(size)


def command(opcode, w1, w0_rest=0):
    return bytes([opcode]) + w0_rest.to_bytes(3, "big") + w1.to_bytes(4, "big")


class AssetSizeTest(unittest.TestCase):
    def test_textures(self):
        rom = bytes(64)
        self.assertEqual(asset_size({"type": "TEXTURE", "format": "CI4", "width": 32, "height": 32}, rom, 0), 512)
        self.assertEqual(asset_size({"type": "TEXTURE", "format": "RGBA16", "width": 64, "height": 32}, rom, 0), 4096)
        self.assertEqual(asset_size({"type": "TEXTURE", "format": "RGBA32", "width": 2, "height": 2}, rom, 0), 16)
        self.assertEqual(asset_size({"type": "TEXTURE", "format": "TLUT", "colors": 16}, rom, 0), 32)

    def test_counted_types(self):
        rom = bytes(64)
        self.assertEqual(asset_size({"type": "VTX", "count": 3}, rom, 0), 48)
        self.assertEqual(asset_size({"type": "VEC3S", "count": 2}, rom, 0), 12)
        self.assertEqual(asset_size({"type": "MTX"}, rom, 0), 64)
        self.assertEqual(asset_size({"type": "BLOB", "size": 0x18}, rom, 0), 0x18)

    def test_display_list_runs_to_its_end_command(self):
        rom = bytes(8) + command(0xE7, 0) + command(0xDE, 0x0A000100) + command(0xDF, 0) + command(0xE7, 0)
        self.assertEqual(asset_size({"type": "GFX"}, rom, 8), 24)
        self.assertIsNone(display_list_size(command(0xE7, 0) * 4, 0))

    def test_compressed_data_has_no_known_size(self):
        rom = b"Yay0" + bytes(60)
        self.assertIsNone(asset_size({"type": "PM64:SHAPE", "size": 0x200}, rom, 0))

    def test_unknown_types_have_no_size(self):
        self.assertIsNone(asset_size({"type": "PM64:SPRITE"}, bytes(16), 0))


class NeedleTest(unittest.TestCase):
    def test_display_lists_match_with_other_addresses(self):
        us = command(0xFD, 0x80241000, 0x100000) + command(0xE7, 0) + command(0xDF, 0)
        pal = command(0xFD, 0x80245678, 0x100000) + command(0xE7, 0) + command(0xDF, 0)
        needle = Needle.for_asset("GFX", us)
        self.assertTrue(needle.matches_at(pal, 0))

    def test_display_lists_dont_match_other_commands(self):
        us = command(0xFD, 0x80241000, 0x100000) + command(0xE7, 0) + command(0xDF, 0)
        pal = command(0xFD, 0x80241000, 0x100000) + command(0xE7, 1) + command(0xDF, 0)
        self.assertFalse(Needle.for_asset("GFX", us).matches_at(pal, 0))

    def test_alignment_rejects_matches_at_another_phase(self):
        data = noise(16, 1)
        rom = bytes(2) + data + bytes(6) + data
        needle = Needle.for_asset("BLOB", data, us=0x100)
        self.assertEqual(needle.find_all(rom, 0, len(rom)), [24])

    def test_nearest_between_searches_outwards(self):
        data = noise(8, 2)
        rom = bytearray(0x10000)
        for pos in (0x100, 0x8000, 0x8100, 0xF000):
            rom[pos : pos + 8] = data
        needle = Needle.for_asset("BLOB", data, us=0)
        self.assertEqual(needle.nearest_between(bytes(rom), 0, len(rom), 0x80F0), 0x8100)
        self.assertEqual(needle.nearest_between(bytes(rom), 0x9000, len(rom), 0x80F0), 0xF000)
        self.assertIsNone(needle.nearest_between(bytes(rom), 0x200, 0x7000, 0x80F0))


def build(layout, size):
    """A ROM with `layout` = [(address, bytes)] written into zeros."""
    rom = bytearray(size)
    for address, data in layout:
        rom[address : address + len(data)] = data
    return bytes(rom)


def blob(file, key, us, size):
    return Asset(file, key, {"type": "BLOB", "size": size}, us, size)


class LocatorTest(unittest.TestCase):
    def locate(self, us, pal, assets):
        Locator(us, pal).locate_all(assets)
        return {asset.key: (asset.status, asset.pal) for asset in assets}

    def test_follows_a_block_that_moved(self):
        a, b = noise(64, 10), noise(64, 11)
        us = build([(0x1000, a), (0x1040, b)], 0x4000)
        pal = build([(0x2000, a), (0x2040, b)], 0x4000)
        result = self.locate(us, pal, [blob("f", "a", 0x1000, 64), blob("f", "b", 0x1040, 64)])
        self.assertEqual(result, {"a": (Status.FOUND, 0x2000), "b": (Status.FOUND, 0x2040)})

    def test_follows_different_moves_inside_one_file(self):
        a, b = noise(64, 12), noise(64, 13)
        us = build([(0x1000, a), (0x1100, b)], 0x4000)
        pal = build([(0x1800, a), (0x1A00, b)], 0x4000)
        result = self.locate(us, pal, [blob("f", "a", 0x1000, 64), blob("f", "b", 0x1100, 64)])
        self.assertEqual(result["b"], (Status.FOUND, 0x1A00))

    def test_zeros_go_where_their_file_neighbours_say(self):
        # Like level_up's lights: 24 zero bytes, which match anywhere.
        texture = noise(64, 14)
        us = build([(0x1000 + 24, texture)], 0x8000)
        pal = build([(0x5000, bytes(24)), (0x5000 + 24, texture)], 0x8000)
        lights = Asset("level_up", "lights", {"type": "LIGHTS"}, 0x1000, 24)
        result = self.locate(us, pal, [lights, blob("level_up", "texture", 0x1018, 64)])
        self.assertEqual(result["lights"], (Status.FOUND, 0x5000))

    def test_repeated_palettes_follow_their_neighbours(self):
        palette, texture_a, texture_b = noise(32, 15), noise(128, 16), noise(128, 17)
        us = build([(0x1000, texture_a), (0x1080, palette), (0x10A0, texture_b), (0x1120, palette)], 0x8000)
        moved = [(0x3000, texture_a), (0x3080, palette), (0x30A0, texture_b), (0x3120, palette)]
        pal = build(moved + [(0x2000, palette), (0x4000, palette)], 0x8000)
        assets = [
            blob("ui", "a", 0x1000, 128),
            blob("ui", "a.pal", 0x1080, 32),
            blob("ui", "b", 0x10A0, 128),
            blob("ui", "b.pal", 0x1120, 32),
        ]
        result = self.locate(us, pal, assets)
        self.assertEqual(result["a.pal"], (Status.FOUND, 0x3080))
        self.assertEqual(result["b.pal"], (Status.FOUND, 0x3120))

    def test_a_redrawn_asset_keeps_its_place_between_its_neighbours(self):
        before, old, after = noise(64, 18), noise(64, 19), noise(64, 20)
        us = build([(0x1000, before), (0x1040, old), (0x1080, after)], 0x4000)
        pal = build([(0x2000, before), (0x2040, noise(64, 21)), (0x2080, after)], 0x4000)
        assets = [blob("f", "before", 0x1000, 64), blob("f", "old", 0x1040, 64), blob("f", "after", 0x1080, 64)]
        self.assertEqual(self.locate(us, pal, assets)["old"], (Status.CHANGED, 0x2040))

    def test_an_asset_that_is_gone_is_missing(self):
        # PAL dropped "old" and closed the gap: putting it anywhere would
        # land on top of "after".
        before, old, after = noise(64, 22), noise(64, 23), noise(64, 24)
        us = build([(0x1000, before), (0x1040, old), (0x1080, after)], 0x4000)
        pal = build([(0x2000, before), (0x2040, after)], 0x4000)
        assets = [blob("f", "before", 0x1000, 64), blob("f", "old", 0x1040, 64), blob("f", "after", 0x1080, 64)]
        result = self.locate(us, pal, assets)
        self.assertEqual(result["old"], (Status.MISSING, None))
        self.assertEqual(result["after"], (Status.FOUND, 0x2040))

    def test_neighbours_that_swapped_places(self):
        # Like the star point digits, which PAL put before the star points.
        # The digit quad also appears elsewhere, so it is ambiguous.
        stars, digit_vtx, digit = noise(64, 25), noise(32, 28), noise(64, 26)
        us = build([(0x1000, stars), (0x1040, digit_vtx), (0x1060, digit)], 0x8000)
        pal = build([(0x2000, digit_vtx), (0x2020, digit), (0x5000, stars), (0x7000, digit_vtx)], 0x8000)
        assets = [blob("sp", "stars", 0x1000, 64), blob("sp", "digit_vtx", 0x1040, 32), blob("sp", "digit", 0x1060, 64)]
        self.assertEqual(self.locate(us, pal, assets)["digit_vtx"], (Status.FOUND, 0x2000))

    def test_assets_placed_beforehand_are_kept(self):
        a = noise(64, 27)
        us = build([(0x1000, a)], 0x4000)
        pal = build([(0x3000, a)], 0x4000)
        asset = blob("f", "a", 0x1000, 64)
        asset.pal, asset.status = 0x2000, Status.CHANGED
        self.assertEqual(self.locate(us, pal, [asset])["a"], (Status.CHANGED, 0x2000))


if __name__ == "__main__":
    unittest.main()
