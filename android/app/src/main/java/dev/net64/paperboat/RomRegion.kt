package dev.net64.paperboat

import java.io.File

/**
 * The region of the user's ROM, read from its header's country code. Saves
 * are kept apart per region (saves/us/, saves/pal/: see
 * src/port/save/SaveLocation.h), so a save made with one ROM never loads with
 * the other.
 */
enum class RomRegion(val saveFolder: String) {
    US("us"),
    PAL("pal"),
    ;

    companion object {
        private const val HEADER_SIZE = 0x40
        private const val COUNTRY_OFFSET = 0x3E

        // The first byte of the header in each byte order.
        private const val Z64_FIRST = 0x80.toByte() // big-endian
        private const val V64_FIRST = 0x37.toByte() // 16-bit swapped
        private const val N64_FIRST = 0x40.toByte() // 32-bit swapped

        // XOR an index with these to find a z64 byte in the swapped orders.
        private const val V64_SWAP = 1
        private const val N64_SWAP = 3

        /** The region of [rom], or null without a ROM or with an unknown one. */
        fun of(rom: File): RomRegion? = runCatching {
            rom.inputStream().use { input -> fromHeader(input.readNBytes(HEADER_SIZE)) }
        }.getOrNull()

        /** The region from a ROM's first 0x40 bytes, in any of the three byte orders. */
        fun fromHeader(header: ByteArray): RomRegion? {
            if (header.size < HEADER_SIZE) return null
            val country = when (header[0]) {
                Z64_FIRST -> header[COUNTRY_OFFSET]
                V64_FIRST -> header[COUNTRY_OFFSET xor V64_SWAP]
                N64_FIRST -> header[COUNTRY_OFFSET xor N64_SWAP]
                else -> return null
            }
            return when (country.toInt().toChar()) {
                'E' -> US
                'P' -> PAL
                else -> null
            }
        }
    }
}
