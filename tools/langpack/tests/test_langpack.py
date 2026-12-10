"""Tests for langpack.py on synthetic ROMs and invented messages: never game data."""

from __future__ import annotations

import io
import json
import sys
import tempfile
import unittest
import zipfile
from collections.abc import Callable
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import decomp  # noqa: E402
import langpack  # noqa: E402

# Small archive positions so the synthetic ROMs stay small.
ARCHIVE = 0x100
PAL_ARCHIVES = {"en": 0x100, "de": 0x800, "fr": 0x1000, "es": 0x1800}

MSG = """#message:00:000 {
\tHello, test![BR]
\tLine two.[Next]
\tVar: [Var 0][End]
}

#message:00:001 {
\tAB[End]
}
"""

MSG_SECTION_1 = """#message:01:000 {
\tSecond section.[End]
}
"""


def write(directory: Path, name: str, text: str) -> Path:
    path = directory / name
    path.write_text(text, encoding="utf-8")
    return path


def compiled(directory: Path, text: str) -> list[bytes]:
    return [bytes(m["bytes"]) for m in decomp.compile_msg(write(directory, "tmp.msg", text))]


def rom(country: str, archives: dict[int, bytes], size: int = 0x2000) -> bytes:
    data = bytearray(size)
    data[0:4] = b"\x80\x37\x12\x40"
    data[0x3E] = ord(country)
    for base, archive in archives.items():
        data[base : base + len(archive)] = archive
    return bytes(data)


def manifest(**fields: object) -> str:
    return json.dumps({"format": 1, "name": "Test", "rom": "pal", "base": "es", **fields})


class LangpackTest(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = Path(tempfile.mkdtemp())
        for name, value in (("US_ARCHIVE", ARCHIVE), ("PAL_ARCHIVES", PAL_ARCHIVES)):
            patcher = mock.patch.object(langpack, name, value)
            patcher.start()
            self.addCleanup(patcher.stop)
        self.section0 = compiled(self.dir, MSG)
        self.section1 = compiled(self.dir, MSG_SECTION_1)
        self.archive = langpack.write_archive([self.section0, self.section1])

    def quietly(self, function: Callable[..., int], *args: object) -> int:
        with redirect_stdout(io.StringIO()):
            return function(*args)

    # Decoder and compiler

    def test_the_decomp_tools_round_trip(self) -> None:
        for data in self.section0 + self.section1:
            self.assertEqual(data.rstrip(b"\0")[-1], langpack.END_CODE)
            markup = decomp.decode(data)
            self.assertTrue(markup.endswith("[End]"))
            body = "\n\t".join(markup.split("\n\t"))
            self.assertEqual(compiled(self.dir, "#message:00:000 {\n\t" + body + "\n}\n"), [data])

    def test_pal_variant_codes_compile_and_decode(self) -> None:
        data = compiled(self.dir, "#message:00:000 {\n\tA[Variant0]B[Variant3][End]\n}\n")[0]
        self.assertEqual(data.rstrip(b"\0"), bytes([0x21, 0xF3, 0x22, 0xF6, langpack.END_CODE]))
        self.assertEqual(decomp.decode(data), "A[Variant0]B[Variant3][End]")

    def test_compile_errors_are_reported(self) -> None:
        for text in ["#message:00:000 {\n\tA[NotATag][End]\n}\n", "garbage\n"]:
            with self.subTest(text=text), self.assertRaises(decomp.CompileError):
                decomp.compile_msg(write(self.dir, "bad.msg", text))

    # ROMs and archives

    def test_every_dump_order_normalises_to_z64(self) -> None:
        z64 = rom("P", {})
        v64 = bytearray(z64)
        v64[0::2], v64[1::2] = z64[1::2], z64[0::2]
        n64 = bytearray(len(z64))
        for i in range(0, len(z64), 4):
            n64[i : i + 4] = z64[i : i + 4][::-1]
        self.assertEqual(langpack.normalise(bytes(v64)), z64)
        self.assertEqual(langpack.normalise(bytes(n64)), z64)
        with self.assertRaises(langpack.LangpackError):
            langpack.normalise(b"\0" * 0x40)

    def test_the_region_comes_from_the_country_code(self) -> None:
        self.assertEqual(langpack.region_of(rom("E", {})), "us")
        self.assertEqual(langpack.region_of(rom("P", {})), "pal")
        with self.assertRaises(langpack.LangpackError):
            langpack.region_of(rom("J", {}))

    def test_each_rom_has_its_languages(self) -> None:
        self.assertEqual(langpack.archive_base("us", "en"), ARCHIVE)
        self.assertEqual(langpack.archive_base("pal", "es"), PAL_ARCHIVES["es"])
        with self.assertRaises(langpack.LangpackError):
            langpack.archive_base("us", "es")
        with self.assertRaises(langpack.LangpackError):
            langpack.archive_base("pal", "it")

    def test_archives_round_trip(self) -> None:
        sections = langpack.read_archive(self.archive)
        self.assertEqual([len(s) for s in sections], [2, 1])
        read = [[self.archive[m.offset : m.offset + m.size] for m in s] for s in sections]
        self.assertEqual(read, [self.section0, self.section1])

    def test_malformed_archives_are_refused(self) -> None:
        with self.assertRaises(langpack.LangpackError):
            langpack.read_archive(b"\0\0\0\x08")
        broken = bytearray(self.archive)
        broken[0:4] = (0x10000).to_bytes(4, "big")
        with self.assertRaises(langpack.LangpackError):
            langpack.read_archive(bytes(broken))

    # Manifest

    def test_manifests_follow_the_games_rules(self) -> None:
        langpack.check_manifest(json.loads(manifest()))
        langpack.check_manifest(json.loads(manifest(rom="us", base="en")))
        for bad in [
            manifest(format=2),
            manifest(format=True),
            manifest(name=" "),
            manifest(name="x" * 65),
            manifest(name="a\nb"),
            manifest(rom="jp"),
            manifest(rom="us", base="es"),
            manifest(base="it"),
            "[1]",
        ]:
            with self.subTest(bad=bad), self.assertRaises(langpack.LangpackError):
                langpack.check_manifest(json.loads(bad))

    # Commands

    def test_extract_then_build_gives_back_the_same_archive(self) -> None:
        rom_path = self.dir / "rom.z64"
        rom_path.write_bytes(rom("P", {PAL_ARCHIVES["es"]: self.archive}))
        out = self.dir / "out"
        self.assertEqual(self.quietly(langpack.extract, rom_path, out, "es"), 3)
        self.assertEqual(sorted(p.name for p in out.iterdir()), ["00.msg", "01.msg", "manifest.json"])
        self.assertEqual(json.loads((out / "manifest.json").read_text())["base"], "es")

        pack = self.dir / "pack.zip"
        self.assertEqual(self.quietly(langpack.build, out, pack, rom_path), 3)
        with zipfile.ZipFile(pack) as z:
            self.assertEqual(sorted(z.namelist()), ["manifest.json", "messages.bin"])
            self.assertEqual(z.read("messages.bin"), self.archive)

    def test_build_refuses_gaps_duplicates_and_long_messages(self) -> None:
        cases = {
            "gap": "#message:00:001 {\n\tA[End]\n}\n",
            "no end": "#message:00:000 {\n\tNo end\n}\n",
            "duplicate": "#message:00:000 {\n\tA[End]\n}\n\n#message:00:000 {\n\tB[End]\n}\n",
            "too long": "#message:00:000 {\n\t" + "A" * (langpack.MAX_MESSAGE_SIZE) + "[End]\n}\n",
        }
        for name, text in cases.items():
            with self.subTest(name):
                folder = self.dir / name.replace(" ", "_")
                folder.mkdir()
                write(folder, "00.msg", text)
                write(folder, "manifest.json", manifest())
                with self.assertRaises(langpack.LangpackError):
                    self.quietly(langpack.build, folder, self.dir / "x.zip", None)

    def test_build_checks_variables_and_counts_against_the_rom(self) -> None:
        rom_path = self.dir / "rom.z64"
        rom_path.write_bytes(rom("P", {PAL_ARCHIVES["es"]: self.archive}))
        out = self.dir / "edited"
        self.quietly(langpack.extract, rom_path, out, "es")

        text = (out / "00.msg").read_text()
        (out / "00.msg").write_text(text.replace("[Var 0]", ""))
        with self.assertRaisesRegex(langpack.LangpackError, "variables"):
            self.quietly(langpack.build, out, self.dir / "x.zip", rom_path)

        (out / "00.msg").write_text(text)
        (out / "01.msg").unlink()
        with self.assertRaisesRegex(langpack.LangpackError, "sections"):
            self.quietly(langpack.build, out, self.dir / "x.zip", rom_path)

    def test_build_refuses_a_pack_for_the_other_rom(self) -> None:
        rom_path = self.dir / "rom.z64"
        rom_path.write_bytes(rom("E", {ARCHIVE: self.archive}))
        out = self.dir / "us"
        self.quietly(langpack.extract, rom_path, out, "en")
        write(out, "manifest.json", manifest())  # says pal
        with self.assertRaisesRegex(langpack.LangpackError, "rom"):
            self.quietly(langpack.build, out, self.dir / "x.zip", rom_path)

    def test_the_command_line_reports_errors_without_a_traceback(self) -> None:
        stderr = io.StringIO()
        with mock.patch("sys.stderr", stderr):
            self.assertEqual(langpack.main(["build", str(self.dir / "missing"), str(self.dir / "x.zip")]), 1)
        self.assertIn("error:", stderr.getvalue())


if __name__ == "__main__":
    unittest.main()
