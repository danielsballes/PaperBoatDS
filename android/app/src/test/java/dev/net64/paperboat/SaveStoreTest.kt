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
