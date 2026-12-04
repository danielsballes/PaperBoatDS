"""Tests for language_assets.py."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from language_assets import LanguageAsset, emit_header, emit_yamls, from_splat  # noqa: E402

SPLAT = {
    "segments": [
        {
            "name": "menus",
            "subsegments": [
                {
                    "type": ".data",
                    "subsegments": [
                        [0x135E80, "ci4", "ui/files/option_mono_on", 64, 16],
                        [0x136080, "palette", "ui/files/option_mono_on"],
                        [0x136700, "ci4", "de/ui/files/option_mono_on", 64, 16],
                        [0x136900, "palette", "de/ui/files/option_mono_on"],
                        [0x136F80, "ia8", "fr/ui/files/label", 32, 8],
                        [0x137000, "ci8", "es/ui/pause/label_items", 48, 16],
                        [0x137300, "palette", "es/ui/pause/label_items"],
                        [0x137500, "c", "de/ui/files/code"],
                    ],
                }
            ],
        },
        [0x200000, "bin", "de/something"],
    ]
}


class FromSplatTest(unittest.TestCase):
    def test_keeps_language_images_under_the_prefixes(self):
        assets = from_splat(SPLAT, prefixes=["ui/files"])
        self.assertEqual(
            assets,
            [
                LanguageAsset("de/ui/files/option_mono_on", "CI4", 0x136700, 64, 16, 0x136900),
                LanguageAsset("fr/ui/files/label", "IA8", 0x136F80, 32, 8, None),
            ],
        )

    def test_palette_size_follows_the_format(self):
        assets = from_splat(SPLAT, prefixes=["ui/pause"])
        self.assertEqual(assets, [LanguageAsset("es/ui/pause/label_items", "CI8", 0x137000, 48, 16, 0x137300)])
        self.assertEqual(assets[0].palette_colors, 256)

    def test_a_colour_indexed_image_without_palette_is_an_error(self):
        broken = {"segments": [[0x10, "ci4", "de/ui/files/x", 8, 8]]}
        with self.assertRaises(ValueError):
            from_splat(broken, prefixes=["ui/files"])


class EmitTest(unittest.TestCase):
    def setUp(self):
        self.assets = [
            LanguageAsset("de/ui/files/option_mono_on", "CI4", 0x136700, 64, 16, 0x136900),
            LanguageAsset("fr/ui/files/label", "IA8", 0x136F80, 32, 8, None),
        ]

    def test_one_yaml_per_language_and_top_folder(self):
        files = emit_yamls(self.assets)
        self.assertEqual(sorted(files), ["de/ui.yml", "fr/ui.yml"])
        german = files["de/ui.yml"]
        self.assertIn(
            "files/option_mono_on:\n  { type: TEXTURE, format: CI4, offset: 0x136700, width: 64, height: 16, "
            "symbol: de_ui_files_option_mono_on_png }\n",
            german,
        )
        self.assertIn(
            "files/option_mono_on.pal:\n  { type: TEXTURE, format: TLUT, offset: 0x136900, colors: 16, "
            "symbol: de_ui_files_option_mono_on_pal }\n",
            german,
        )
        self.assertNotIn(".pal", files["fr/ui.yml"])

    def test_header_names_each_asset_path(self):
        header = emit_header(self.assets)
        self.assertIn(
            'static const ALIGN_ASSET(2) char de_ui_files_option_mono_on_png[] = "__OTR__de/ui/files/option_mono_on";',
            header,
        )
        self.assertIn(
            "static const ALIGN_ASSET(2) char de_ui_files_option_mono_on_pal[] = "
            '"__OTR__de/ui/files/option_mono_on.pal";',
            header,
        )
        self.assertIn('char fr_ui_files_label_png[] = "__OTR__fr/ui/files/label";', header)
        self.assertNotIn("fr_ui_files_label_pal", header)


if __name__ == "__main__":
    unittest.main()
