#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace Paperboat::Rom {

// How a dump stores the cartridge's 32-bit words, told apart by where the
// 0x80371240 magic lands in the first four bytes. The file extension is not
// trusted: plenty of ".n64" dumps are really byte-swapped.
enum class ByteOrder {
    BigEndian,    // .z64: 80 37 12 40, the cartridge's native order
    ByteSwapped,  // .v64: 37 80 40 12, every 16-bit halfword swapped
    LittleEndian, // .n64: 40 12 37 80, every 32-bit word reversed
    Unknown,
};

ByteOrder DetectByteOrder(std::span<const uint8_t> data);

// Rewrites data in place as a big-endian (.z64) image, the form the ROM hashes
// in config.yml are taken over. Returns false, leaving data untouched, when the
// byte order is unknown or the size isn't a whole number of swapped units.
bool NormalizeToBigEndian(std::vector<uint8_t>& data);

// True for the extensions N64 dumps go by (.z64, .v64, .n64), in any case.
// Only a hint for file pickers and folder scans: DetectByteOrder decides.
bool HasRomExtension(std::string_view fileName);

} // namespace Paperboat::Rom
