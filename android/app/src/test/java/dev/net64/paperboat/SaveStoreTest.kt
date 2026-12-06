package dev.net64.paperboat

import org.junit.Assert.assertEquals
import org.junit.Test
import java.io.File

class SaveStoreTest {
    @Test
    fun `engine save slots are labelled from one`() {
        assertEquals("File 1", SaveStore.Save(File("file0.json")).label)
        assertEquals("File 4", SaveStore.Save(File("file3.json")).label)
    }

    @Test
    fun `files that are not engine slots keep their name`() {
        assertEquals("backup.json", SaveStore.Save(File("backup.json")).label)
        assertEquals("fileA.json", SaveStore.Save(File("fileA.json")).label)
    }
}

class LegacySavesTest {
    @Test
    fun `legacy saves move into the region folder`() {
        assertEquals(
            listOf("file0.json", "file2.json", "globals.json"),
            SaveStore.legacySavesToMove(listOf("file2.json", "default.sav", "file0.json", "globals.json"), emptyList()),
        )
    }

    @Test
    fun `a save already in the region folder is never overwritten`() {
        assertEquals(
            listOf("file1.json"),
            SaveStore.legacySavesToMove(listOf("file0.json", "file1.json"), listOf("file0.json")),
        )
    }

    @Test
    fun `only the engine's save files move`() {
        assertEquals(
            emptyList<String>(),
            SaveStore.legacySavesToMove(listOf("backup.json", "fileA.json", "file.json"), emptyList()),
        )
    }
}
