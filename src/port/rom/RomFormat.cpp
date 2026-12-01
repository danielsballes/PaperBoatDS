#include "port/rom/RomFormat.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace Paperboat::Rom {

namespace {
    constexpr std::array<uint8_t, 4> kBigEndianMagic = { 0x80, 0x37, 0x12, 0x40 };
    constexpr std::array<uint8_t, 4> kByteSwappedMagic = { 0x37, 0x80, 0x40, 0x12 };
    constexpr std::array<uint8_t, 4> kLittleEndianMagic = { 0x40, 0x12, 0x37, 0x80 };

    bool StartsWith(std::span<const uint8_t> data, const std::array<uint8_t, 4>& magic) {
        return data.size() >= magic.size() && std::equal(magic.begin(), magic.end(), data.begin());
    }

    // Reverses every run of `unit` bytes: 2 undoes .v64, 4 undoes .n64.
    void ReverseUnits(std::vector<uint8_t>& data, size_t unit) {
        for (auto it = data.begin(); it != data.end(); it += static_cast<std::ptrdiff_t>(unit)) {
            std::reverse(it, it + static_cast<std::ptrdiff_t>(unit));
        }
    }
} // namespace

ByteOrder DetectByteOrder(std::span<const uint8_t> data) {
    if (StartsWith(data, kBigEndianMagic)) {
        return ByteOrder::BigEndian;
    }
    if (StartsWith(data, kByteSwappedMagic)) {
        return ByteOrder::ByteSwapped;
    }
    if (StartsWith(data, kLittleEndianMagic)) {
        return ByteOrder::LittleEndian;
    }
    return ByteOrder::Unknown;
}

bool NormalizeToBigEndian(std::vector<uint8_t>& data) {
    size_t unit = 0;
    switch (DetectByteOrder(data)) {
        case ByteOrder::BigEndian:
            return true;
        case ByteOrder::ByteSwapped:
            unit = 2;
            break;
        case ByteOrder::LittleEndian:
            unit = 4;
            break;
        case ByteOrder::Unknown:
            return false;
    }

    if (data.size() % unit != 0) {
        return false;
    }
    ReverseUnits(data, unit);
    return true;
}

bool HasRomExtension(std::string_view fileName) {
    constexpr std::array<std::string_view, 3> kExtensions = { ".z64", ".v64", ".n64" };
    const auto dot = fileName.rfind('.');
    if (dot == std::string_view::npos || dot == 0) {
        return false;
    }

    const std::string_view extension = fileName.substr(dot);
    return std::any_of(kExtensions.begin(), kExtensions.end(), [extension](std::string_view candidate) {
        return std::equal(extension.begin(), extension.end(), candidate.begin(), candidate.end(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == b;
        });
    });
}

} // namespace Paperboat::Rom
