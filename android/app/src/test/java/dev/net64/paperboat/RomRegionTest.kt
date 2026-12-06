package dev.net64.paperboat

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class RomRegionTest {
    /** A z64 (big-endian) header with [country] at 0x3E. */
    private fun z64(country: Char): ByteArray = ByteArray(0x40).also {
        byteArrayOf(0x80.toByte(), 0x37, 0x12, 0x40).copyInto(it)
        it[0x3E] = country.code.toByte()
    }

    /** Swaps every pair of bytes: the .v64 order. */
    private fun v64(z64: ByteArray) = ByteArray(z64.size) { z64[it xor 1] }

    /** Reverses every 4 bytes: the .n64 order. */
    private fun n64(z64: ByteArray) = ByteArray(z64.size) { z64[it xor 3] }

    @Test
    fun `the country code tells US from PAL`() {
        assertEquals(RomRegion.US, RomRegion.fromHeader(z64('E')))
        assertEquals(RomRegion.PAL, RomRegion.fromHeader(z64('P')))
    }

    @Test
    fun `byte-swapped dumps are read in their own order`() {
        assertEquals(RomRegion.PAL, RomRegion.fromHeader(v64(z64('P'))))
        assertEquals(RomRegion.PAL, RomRegion.fromHeader(n64(z64('P'))))
        assertEquals(RomRegion.US, RomRegion.fromHeader(n64(z64('E'))))
    }

    @Test
    fun `anything else has no region`() {
        assertNull(RomRegion.fromHeader(z64('J')))
        assertNull(RomRegion.fromHeader(ByteArray(0x40)))
        assertNull(RomRegion.fromHeader(ByteArray(8)))
    }

    @Test
    fun `each region has the engine's save folder`() {
        assertEquals("us", RomRegion.US.saveFolder)
        assertEquals("pal", RomRegion.PAL.saveFolder)
    }
}
