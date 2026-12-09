"""Tests for language_effects.py."""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from language_effects import LANGUAGE_EFFECTS, asset_keys, emit_copies, language_copy  # noqa: E402

EFFECT = """\
:config:
  segments:
    - [0x09, 0x3B9190]

tex_0:
  { type: TEXTURE, format: IA4, offset: 0x09000000, width: 64, height: 32, symbol: battle/lucky }

dlist_1658:
  { type: GFX, offset: 0x09001658, symbol: D_09001658_391A28 }
"""


class LanguageCopyTest(unittest.TestCase):
    def test_moves_the_segment_and_keeps_the_offsets(self):
        copy = language_copy(EFFECT, "de", 0x3BAAF0)
        self.assertIn("- [0x09, 0x3BAAF0]", copy)
        self.assertNotIn("0x3B9190", copy)
        self.assertIn("offset: 0x09001658", copy)

    def test_prefixes_the_symbols_with_the_language(self):
        copy = language_copy(EFFECT, "fr", 0x3BC450)
        self.assertIn("symbol: fr_battle_lucky }", copy)
        self.assertIn("symbol: fr_D_09001658_391A28 }", copy)

    def test_a_yaml_without_its_segment_is_an_error(self):
        with self.assertRaises(ValueError):
            language_copy("tex_0:\n  { type: TEXTURE }\n", "de", 0x10)

    def test_lists_the_asset_keys(self):
        self.assertEqual(asset_keys(EFFECT), ["tex_0", "dlist_1658"])


class EmitCopiesTest(unittest.TestCase):
    def setUp(self):
        self.files = {path: EFFECT for path in LANGUAGE_EFFECTS}

    def test_one_copy_per_effect_and_language(self):
        copies, _ = emit_copies(self.files)
        self.assertIn("de/effects/effect_gfx_attack_result_text.yml", copies)
        self.assertIn("es/effects/effect_gfx_chapter_change.yml", copies)
        self.assertEqual(len(copies), sum(len(segments) for segments in LANGUAGE_EFFECTS.values()))
        self.assertIn("- [0x09, 0x425E60]", copies["de/effects/effect_gfx_chapter_change.yml"])

    def test_the_header_names_each_copys_assets(self):
        _, header = emit_copies(self.files)
        self.assertIn(
            "static const ALIGN_ASSET(2) char de_effect_gfx_attack_result_text_dlist_1658[] = "
            '"__OTR__de/effects/effect_gfx_attack_result_text/dlist_1658";',
            header,
        )

    def test_a_missing_effect_is_an_error(self):
        with self.assertRaises(ValueError):
            emit_copies({})


if __name__ == "__main__":
    unittest.main()
