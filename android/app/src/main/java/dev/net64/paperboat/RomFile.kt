package dev.net64.paperboat

import java.io.File

/**
 * Where the user's ROM is kept in the game directory.
 *
 * The name says nothing about the region: the US and the PAL ROM are both
 * stored here, and Torch tells them apart by their contents (config.yml).
 * Earlier builds stored it as baserom.us.z64, which [migrate] renames.
 */
object RomFile {
    // GameExtractor.cpp's mobile fallback looks for the same name.
    const val NAME = "baserom.z64"
    private const val LEGACY_NAME = "baserom.us.z64"

    fun inDir(dir: File) = File(dir, NAME)

    /**
     * Renames a ROM left under the old name, so an update keeps the imported
     * ROM. If both exist, the current one wins and the old one is removed. A
     * rename that fails leaves the old file alone rather than lose the ROM.
     * Returns the ROM's file (which may not exist).
     */
    fun migrate(dir: File): File {
        val rom = inDir(dir)
        val legacy = File(dir, LEGACY_NAME)
        when {
            !legacy.exists() -> Unit
            rom.exists() -> legacy.delete()
            else -> legacy.renameTo(rom)
        }
        return rom
    }
}
