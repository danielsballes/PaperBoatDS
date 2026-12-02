"""Tests for mapfs.py, on a synthetic map file system."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mapfs import find_mapfs, read_mapfs  # noqa: E402


def entry(name, offset, size, decompressed, leftovers=b""):
    raw = name + b"\0" + leftovers
    raw = raw[:16] + bytes(16 - len(raw[:16]))
    return raw + offset.to_bytes(4, "big") + size.to_bytes(4, "big") + decompressed.to_bytes(4, "big")


NAMES = [
    b"machi_shape",
    b"machi_hit",
    b"kmr_00_shape",
    b"kmr_00_hit",
    b"kmr_01_shape",
    b"kmr_01_hit",
    b"kmr_bg",
    b"kmr_tex",
    b"gv_01_shape",
]


def mapfs(base, rom_size=0x4000):
    header = b"Map Ver.00/11/07 15:36".ljust(0x20, b"\0")
    table = b"".join(entry(name, 0x400 + 0x40 * i, 0x30, 0x60, b"e\0\0") for i, name in enumerate(NAMES))
    table += entry(b"end_data", 0, 0, 0)
    rom = bytearray(rom_size)
    rom[base : base + len(header) + len(table)] = header + table
    return bytes(rom)


class MapfsTest(unittest.TestCase):
    def test_finds_the_table_despite_leftover_name_bytes(self):
        self.assertEqual(find_mapfs(mapfs(0x1000)), 0x1000)

    def test_reads_every_file(self):
        files = read_mapfs(mapfs(0x1000))
        self.assertEqual(list(files), [name.decode() for name in NAMES])
        gv = files["gv_01_shape"]
        self.assertEqual(gv.address, 0x1000 + 0x20 + 0x400 + 0x40 * 8)
        self.assertEqual((gv.size, gv.decompressed_size), (0x30, 0x60))

    def test_ignores_a_stray_end_data_string(self):
        rom = bytearray(mapfs(0x1000))
        rom[0x100:0x109] = b"end_data\0"
        self.assertEqual(find_mapfs(bytes(rom)), 0x1000)

    def test_no_mapfs(self):
        with self.assertRaises(ValueError):
            find_mapfs(bytes(0x100))


if __name__ == "__main__":
    unittest.main()
