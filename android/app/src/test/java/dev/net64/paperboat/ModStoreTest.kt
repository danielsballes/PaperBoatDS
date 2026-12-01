package dev.net64.paperboat

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class ModStoreTest {
    @get:Rule
    val folder = TemporaryFolder()

    private fun mod(fileName: String, name: String, enabled: Boolean = true): ModStore.Mod {
        val file = folder.newFile(fileName)
        return ModStore.Mod(file, name, enabled, isFolder = false)
    }

    @Test
    fun `kind follows the file type`() {
        val dir = folder.newFolder("000_textures")
        assertEquals("folder", ModStore.Mod(dir, "textures", enabled = true, isFolder = true).kind)
        assertEquals("zip", ModStore.Mod(File("pack.ZIP"), "pack.ZIP", enabled = true, isFolder = false).kind)
        assertEquals("o2r", ModStore.Mod(File("pack.o2r"), "pack.o2r", enabled = true, isFolder = false).kind)
    }

    @Test
    fun `disabling appends the marker the engine skips and enabling removes it`() {
        val enabled = mod("000_pack.o2r", "pack.o2r")

        assertNull(ModStore.setEnabled(enabled, enabled = false))
        val disabledFile = File(folder.root, "000_pack.o2r.disabled")
        assertTrue(disabledFile.exists())
        assertFalse(enabled.file.exists())

        val disabled = ModStore.Mod(disabledFile, "pack.o2r", enabled = false, isFolder = false)
        assertNull(ModStore.setEnabled(disabled, enabled = true))
        assertTrue(File(folder.root, "000_pack.o2r").exists())
        assertFalse(disabledFile.exists())
    }

    @Test
    fun `setting the current state is a no-op`() {
        val enabled = mod("000_pack.o2r", "pack.o2r")
        assertNull(ModStore.setEnabled(enabled, enabled = true))
        assertTrue(enabled.file.exists())
    }

    @Test
    fun `applyOrder rewrites prefixes even when names swap`() {
        // Moving b in front of a means each one's new name is the other's old one.
        val a = mod("000_a.o2r", "a.o2r")
        val b = mod("001_b.zip", "b.zip")

        assertNull(ModStore.applyOrder(listOf(b, a)))

        val names = folder.root.list()!!.sorted()
        assertEquals(listOf("000_b.zip", "001_a.o2r"), names)
    }

    @Test
    fun `applyOrder adds a prefix to unprefixed mods`() {
        val loose = mod("loose.o2r", "loose.o2r")

        assertNull(ModStore.applyOrder(listOf(loose)))

        assertEquals(listOf("000_loose.o2r"), folder.root.list()!!.toList())
    }
}
