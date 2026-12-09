"""Tests for language_assets.py."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from language_assets import LanguageAsset, emit_header, emit_yamls, from_splat, read_table, write_table  # noqa: E402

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


AUTO_SPLAT = {
    "segments": [
        {
            "name": "engine1",
            "subsegments": [
                {
                    "start": 0x8DA40,
                    "type": ".data",
                    "name": "global_hud_scripts",
                    "subsegments": [
                        ["auto", "ci4", "ui/fp_cost", 16, 8],  # 0x8DA40, 64 bytes
                        ["auto", "palette", "ui/fp_cost"],  # 0x8DA80, 32 bytes
                        ["auto", "palette", "ui/fp_cost.reduced"],  # 0x8DAA0
                        ["auto", "ci8", "ui/big", 8, 8],  # 0x8DAC0, 64 bytes
                        ["auto", "palette", "ui/big"],  # 0x8DB00, 512 bytes
                        ["auto", "ci4", "de/ui/fp_cost", 16, 8],  # 0x8DD00
                        ["auto", "palette", "de/ui/fp_cost"],  # 0x8DD40
                        ["auto", "palette", "de/ui/fp_cost.reduced"],
                        ["auto", "c", "code"],
                        ["auto", "ci4", "fr/ui/fp_cost", 16, 8],  # unknown: follows code
                        ["auto", "palette", "fr/ui/fp_cost"],
                    ],
                }
            ],
        },
        {
            "name": "pause_gfx_de",
            "subsegments": [
                {
                    "start": 0x169350,
                    "type": ".data",
                    "name": "pause_gfx_de",
                    "subsegments": [
                        [0x169350, "ci4", "de/banner_hp", 64, 16],
                        [0x169550, "palette", "de/banner_hp"],
                    ],
                }
            ],
        },
    ]
}


class AutoAddressTest(unittest.TestCase):
    def test_auto_entries_follow_the_previous_one(self):
        data = AUTO_SPLAT["segments"][0]["subsegments"][0]
        known = {"segments": [{**data, "subsegments": data["subsegments"][:8]}]}
        assets = from_splat(known, ["ui/fp_cost"])
        self.assertEqual(
            assets,
            [LanguageAsset("de/ui/fp_cost", "CI4", 0x8DD00, 16, 8, 0x8DD40, variants=(("reduced", 0x8DD60),))],
        )

    def test_an_auto_entry_after_one_of_unknown_size_is_an_error(self):
        with self.assertRaises(ValueError):
            from_splat(AUTO_SPLAT, ["ui/fp_cost", "misc/pause"])

    def test_a_prefix_matches_whole_path_parts(self):
        assets = from_splat({"segments": AUTO_SPLAT["segments"][:1]}, ["ui/fp"])
        self.assertEqual(assets, [])

    def test_pause_banners_go_under_misc_pause(self):
        assets = from_splat({"segments": AUTO_SPLAT["segments"][1:]}, ["misc/pause"])
        self.assertEqual(assets, [LanguageAsset("de/misc/pause/banner_hp", "CI4", 0x169350, 64, 16, 0x169550)])


LETTERS_SPLAT = {
    "segments": [
        {
            "name": "level_up_letters_fr",
            "subsegments": [
                {
                    "start": 0x7FEAD0,
                    "type": ".data",
                    "subsegments": [
                        [0x7FEAD0],
                        [0x7FEAE8, "vtx", "fr/level_up/draw_NI"],
                        [0x7FEB68, "vtx", "fr/level_up/draw_VE"],
                        [0x7FEBE8, "ia8", "fr/level_up/big_NI", 64, 54],
                        [0x804E68, "ia16", "fr/level_up/big_PE", 64, 32],
                        [0x805E68, "gfx", "fr/level_up/big_NI"],
                        [0x806000, "ia8", "fr/level_up/HPX", 32, 24],
                    ],
                }
            ],
        },
    ]
}


class VerticesAndLoadSizesTest(unittest.TestCase):
    def test_a_vertex_list_ends_at_the_next_entry(self):
        assets = from_splat(LETTERS_SPLAT, [], ["level_up/draw_"])
        self.assertEqual(
            assets,
            [
                LanguageAsset("fr/level_up/draw_NI", "VTX", 0x7FEAE8, 0, 0, count=8),
                LanguageAsset("fr/level_up/draw_VE", "VTX", 0x7FEB68, 0, 0, count=8),
            ],
        )

    def test_big_letters_are_extracted_as_the_game_loads_them(self):
        assets = from_splat(LETTERS_SPLAT, ["level_up/big_"], [])
        self.assertEqual(
            assets,
            [
                LanguageAsset("fr/level_up/big_NI", "IA8", 0x7FEBE8, 64, 64),
                LanguageAsset("fr/level_up/big_PE", "IA16", 0x804E68, 64, 32),
            ],
        )

    def test_vertices_only_where_asked(self):
        both = {"segments": [[0x10, "vtx", "de/starpoint/starpoint"], [0x50, "ia8", "de/starpoint/starpoint", 4, 4]]}
        self.assertEqual(
            from_splat(both, ["starpoint"], []), [LanguageAsset("de/starpoint/starpoint", "IA8", 0x50, 4, 4)]
        )

    def test_an_underscore_prefix_matches_the_start_of_the_name_only(self):
        self.assertEqual(from_splat(LETTERS_SPLAT, ["level_up/big"], []), [])

    def test_a_last_vertex_list_without_an_end_is_an_error(self):
        broken = {"segments": [[0x10, "vtx", "fr/level_up/draw_NI"]]}
        with self.assertRaises(ValueError):
            from_splat(broken, [], ["level_up/draw_"])

    def test_vertices_survive_the_table(self):
        assets = [LanguageAsset("fr/level_up/draw_NI", "VTX", 0x7FEAE8, 0, 0, count=8)]
        table = write_table(assets)
        self.assertIn("fr/level_up/draw_NI: { format: VTX, offset: 0x7FEAE8, count: 8 }", table)
        self.assertEqual(read_table(table), assets)

    def test_vertices_become_vtx_assets(self):
        assets = [LanguageAsset("fr/level_up/draw_NI", "VTX", 0x7FEAE8, 0, 0, count=8)]
        self.assertEqual(
            emit_yamls(assets)["fr/level_up.yml"],
            "draw_NI:\n  { type: VTX, offset: 0x7FEAE8, count: 8, symbol: fr_level_up_draw_NI_vtx }\n",
        )
        self.assertIn(
            'static const ALIGN_ASSET(2) char fr_level_up_draw_NI_vtx[] = "__OTR__fr/level_up/draw_NI";',
            emit_header(assets),
        )


class LanguageImageNamesTest(unittest.TestCase):
    def test_a_named_image_gets_its_language_path(self):
        splat = {"segments": [[0xEBA460, "ia8", "SaveBlock_letterG", 64, 32]]}
        self.assertEqual(
            from_splat(splat, ["entity/model"], []),
            [LanguageAsset("es/entity/model/SaveBlock_letterG", "IA8", 0xEBA460, 64, 32)],
        )


class PaletteVariantsTest(unittest.TestCase):
    def setUp(self):
        self.asset = LanguageAsset(
            "de/ui/fp_cost", "CI4", 0x8DD00, 16, 8, 0x8DD40, variants=(("reduced", 0x8DD60), ("notenough", 0x8DD80))
        )

    def test_variants_survive_the_table(self):
        table = write_table([self.asset])
        self.assertIn("variants: { reduced: 0x8DD60, notenough: 0x8DD80 }", table)
        self.assertEqual(read_table(table), [self.asset])

    def test_each_variant_becomes_a_palette_asset(self):
        german = emit_yamls([self.asset])["de/ui.yml"]
        self.assertIn(
            "fp_cost.reduced.pal:\n  { type: TEXTURE, format: TLUT, offset: 0x8DD60, colors: 16, "
            "symbol: de_ui_fp_cost_reduced_pal }\n",
            german,
        )

    def test_a_variant_reuses_the_image_in_the_header(self):
        header = emit_header([self.asset])
        self.assertIn('char de_ui_fp_cost_notenough_pal[] = "__OTR__de/ui/fp_cost.notenough.pal";', header)
        self.assertIn("#define de_ui_fp_cost_notenough_png de_ui_fp_cost_png", header)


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
