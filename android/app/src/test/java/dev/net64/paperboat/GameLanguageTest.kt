package dev.net64.paperboat

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class GameLanguageTest {
    @get:Rule
    val folder = TemporaryFolder()

    private fun config(): File = File(folder.root, "paperboat.cfg.json")

    /** A pack .zip with the given entries; the messages are synthetic bytes, never game text. */
    private fun pack(name: String, manifest: String?, messages: ByteArray? = byteArrayOf(0, 0, 0, 0)): File {
        val file = File(folder.root, name)
        ZipOutputStream(file.outputStream()).use { zip ->
            manifest?.let {
                zip.putNextEntry(ZipEntry("manifest.json"))
                zip.write(it.toByteArray())
            }
            messages?.let {
                zip.putNextEntry(ZipEntry("messages.bin"))
                zip.write(it)
            }
        }
        return file
    }

    private fun manifest(name: String = "Test", rom: String = "pal", base: String = "es") =
        """{"format": 1, "name": "$name", "rom": "$rom", "base": "$base"}"""

    private fun reason(json: String) = LanguagePacks.parseManifest(json).exceptionOrNull()?.message

    @Test
    fun `each ROM offers its own languages`() {
        assertEquals(RomLanguage.entries, RomLanguage.available(RomRegion.PAL))
        assertEquals(listOf(RomLanguage.ENGLISH), RomLanguage.available(RomRegion.US))
        assertEquals(listOf(0, 1, 2, 3), RomLanguage.entries.map { it.settingValue })
    }

    @Test
    fun `a valid manifest is read`() {
        val parsed = LanguagePacks.parseManifest(manifest(name = "My pack", rom = "pal", base = "de")).getOrThrow()
        assertEquals(PackManifest("My pack", RomRegion.PAL, RomLanguage.GERMAN), parsed)
        assertEquals(RomRegion.US, LanguagePacks.parseManifest(manifest(rom = "us", base = "en")).getOrThrow().rom)
    }

    @Test
    fun `bad manifests are refused with a reason`() {
        assertTrue(reason("not json")!!.contains("JSON"))
        assertTrue(reason("""{"format": 2, "name": "X", "rom": "us", "base": "en"}""")!!.contains("format"))
        assertTrue(reason("""{"format": "1", "name": "X", "rom": "us", "base": "en"}""")!!.contains("format"))
        assertTrue(reason(manifest(name = " "))!!.contains("name"))
        assertTrue(reason(manifest(name = "x".repeat(65)))!!.contains("name"))
        assertTrue(reason(manifest(rom = "jp"))!!.contains("rom"))
        assertTrue(reason(manifest(rom = "us", base = "es"))!!.contains("base"))
        assertTrue(reason(manifest(base = "it"))!!.contains("base"))
    }

    @Test
    fun `a pack needs a valid manifest and messages`() {
        assertTrue(LanguagePacks.read(pack("ok.zip", manifest())) is PackFile.Valid)
        assertTrue((LanguagePacks.read(pack("a.zip", null)) as PackFile.Invalid).reason.contains("manifest.json"))
        val noMessages = LanguagePacks.read(pack("b.zip", manifest(), null)) as PackFile.Invalid
        assertTrue(noMessages.reason.contains("messages"))
        val notZip = File(folder.root, "c.zip").apply { writeText("plain text") }
        assertTrue(LanguagePacks.read(notZip) is PackFile.Invalid)
    }

    @Test
    fun `installed packs are the valid ones for the ROM, by name`() {
        val dir = folder.newFolder("languages")
        fun put(file: File) = file.copyTo(File(dir, file.name))
        put(pack("2.zip", manifest(name = "Zeta")))
        put(pack("1.zip", manifest(name = "Alpha")))
        put(pack("3.zip", manifest(name = "Alpha", base = "fr"))) // duplicate name: the first file wins
        put(pack("4.zip", manifest(name = "For US", rom = "us", base = "en")))
        put(pack("5.zip", "broken"))

        val pal = LanguagePacks.installed(dir, RomRegion.PAL)
        assertEquals(listOf("Alpha", "Zeta"), pal.map { it.manifest.name })
        assertEquals(RomLanguage.SPANISH, pal.first().manifest.base)
        assertEquals(listOf("For US"), LanguagePacks.installed(dir, RomRegion.US).map { it.manifest.name })
    }

    @Test
    fun `the choice is written to the config and read back`() {
        LanguageSetting.write(config(), LanguageChoice(RomLanguage.SPANISH, "My pack"))

        val settings = JSONObject(config().readText()).getJSONObject("CVars").getJSONObject("gSettings")
        assertEquals(3, settings.getInt("Language"))
        assertEquals("My pack", settings.getString("LanguagePack"))
        assertEquals(LanguageChoice(RomLanguage.SPANISH, "My pack"), LanguageSetting.read(config()))

        LanguageSetting.write(config(), LanguageChoice(RomLanguage.FRENCH))
        assertEquals(LanguageChoice(RomLanguage.FRENCH, null), LanguageSetting.read(config()))
    }

    @Test
    fun `writing keeps every other key and leaves no temporary file`() {
        config().writeText(
            """{"ConfigVersion": 3, "CVars": {"gSettings": {"Menu": {"Theme": 2}}, "gCheats": {"x": 1}}}""",
        )

        LanguageSetting.write(config(), LanguageChoice(RomLanguage.GERMAN))

        val root = JSONObject(config().readText())
        assertEquals(3, root.getInt("ConfigVersion"))
        assertEquals(1, root.getJSONObject("CVars").getJSONObject("gCheats").getInt("x"))
        assertEquals(2, root.getJSONObject("CVars").getJSONObject("gSettings").getJSONObject("Menu").getInt("Theme"))
        assertEquals(false, File(folder.root, "paperboat.cfg.json.part").exists())
    }

    @Test
    fun `an unreadable or missing config gives no choice and is replaced on write`() {
        assertNull(LanguageSetting.read(config()))
        config().writeText("{ not json")
        assertNull(LanguageSetting.read(config()))
        LanguageSetting.write(config(), LanguageChoice(RomLanguage.ENGLISH))
        assertEquals(LanguageChoice(RomLanguage.ENGLISH), LanguageSetting.read(config()))
    }

    @Test
    fun `a pack is stored under a safe file name`() {
        assertEquals("My pack.zip", LanguagePacks.fileNameFor("My pack"))
        assertEquals("Espa_ol _neutro_.zip", LanguagePacks.fileNameFor("Español (neutro)"))
        assertEquals("_.._x.zip", LanguagePacks.fileNameFor("/../x"))
        assertEquals("pack.zip", LanguagePacks.fileNameFor("   "))
    }
}
