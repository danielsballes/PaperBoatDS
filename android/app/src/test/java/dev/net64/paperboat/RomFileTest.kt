package dev.net64.paperboat

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class RomFileTest {
    @get:Rule
    val folder = TemporaryFolder()

    private fun dir(): File = folder.root

    @Test
    fun `the ROM has a name that doesn't claim a region`() {
        assertEquals("baserom.z64", RomFile.NAME)
        assertEquals(File(dir(), "baserom.z64"), RomFile.inDir(dir()))
    }

    @Test
    fun `a ROM stored under the old US name is renamed`() {
        File(dir(), "baserom.us.z64").writeText("rom")

        val rom = RomFile.migrate(dir())

        assertEquals(File(dir(), "baserom.z64"), rom)
        assertEquals("rom", rom.readText())
        assertFalse(File(dir(), "baserom.us.z64").exists())
    }

    @Test
    fun `the current ROM wins over a leftover old one`() {
        File(dir(), "baserom.z64").writeText("new")
        File(dir(), "baserom.us.z64").writeText("old")

        val rom = RomFile.migrate(dir())

        assertEquals("new", rom.readText())
        assertFalse(File(dir(), "baserom.us.z64").exists())
    }

    @Test
    fun `nothing to migrate`() {
        val rom = RomFile.migrate(dir())

        assertFalse(rom.exists())
        assertTrue(dir().list().isNullOrEmpty())
    }
}
