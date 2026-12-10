package dev.net64.paperboat

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class GameLanguageTest {
    @get:Rule
    val folder = TemporaryFolder()

    private fun config(): File = File(folder.root, "paperboat.cfg.json")

    @Test
    fun `the PAL ROM offers its four languages and neutral Spanish`() {
        assertEquals(
            listOf(
                GameLanguage.ENGLISH,
                GameLanguage.GERMAN,
                GameLanguage.FRENCH,
                GameLanguage.SPANISH,
                GameLanguage.NEUTRAL_SPANISH,
            ),
            GameLanguage.available(RomRegion.PAL),
        )
    }

    @Test
    fun `the US ROM offers English only`() {
        assertEquals(listOf(GameLanguage.ENGLISH), GameLanguage.available(RomRegion.US))
    }

    @Test
    fun `setting values match the engine's`() {
        assertEquals(listOf(0, 1, 2, 3, 4), GameLanguage.entries.map { it.settingValue })
        assertEquals(GameLanguage.NEUTRAL_SPANISH, GameLanguage.fromSettingValue(4))
        assertNull(GameLanguage.fromSettingValue(5))
    }

    @Test
    fun `writing creates the config with the setting`() {
        LanguageSetting.write(config(), GameLanguage.NEUTRAL_SPANISH)

        val root = JSONObject(config().readText())
        assertEquals(4, root.getJSONObject("CVars").getJSONObject("gSettings").getInt("Language"))
        assertEquals(GameLanguage.NEUTRAL_SPANISH, LanguageSetting.read(config()))
    }

    @Test
    fun `writing keeps every other key`() {
        config().writeText(
            """{"ConfigVersion": 3, "CVars": {"gSettings": {"Menu": {"Theme": 2}}, "gCheats": {"x": 1}}}""",
        )

        LanguageSetting.write(config(), GameLanguage.GERMAN)

        val root = JSONObject(config().readText())
        assertEquals(3, root.getInt("ConfigVersion"))
        val cvars = root.getJSONObject("CVars")
        assertEquals(1, cvars.getJSONObject("gCheats").getInt("x"))
        val settings = cvars.getJSONObject("gSettings")
        assertEquals(2, settings.getJSONObject("Menu").getInt("Theme"))
        assertEquals(1, settings.getInt("Language"))
        assertEquals(false, File(folder.root, "paperboat.cfg.json.part").exists())
    }

    @Test
    fun `writing replaces an unreadable config`() {
        config().writeText("{ not json")

        LanguageSetting.write(config(), GameLanguage.FRENCH)

        assertEquals(GameLanguage.FRENCH, LanguageSetting.read(config()))
    }

    @Test
    fun `reading without a config, a setting or a known value gives nothing`() {
        assertNull(LanguageSetting.read(config()))

        config().writeText("""{"CVars": {"gSettings": {}}}""")
        assertNull(LanguageSetting.read(config()))

        config().writeText("""{"CVars": {"gSettings": {"Language": 9}}}""")
        assertNull(LanguageSetting.read(config()))

        config().writeText("{ not json")
        assertNull(LanguageSetting.read(config()))
    }
}
