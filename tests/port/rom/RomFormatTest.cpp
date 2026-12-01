#include "port/rom/RomFormat.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using Paperboat::Rom::ByteOrder;
using Paperboat::Rom::DetectByteOrder;
using Paperboat::Rom::NormalizeToBigEndian;

namespace {

// A synthetic big-endian (z64) image: the cartridge magic followed by a
// recognisable counting pattern. No real ROM bytes, by design.
std::vector<uint8_t> MakeBigEndianImage(size_t size = 16) {
    std::vector<uint8_t> image(size);
    const uint8_t magic[] = { 0x80, 0x37, 0x12, 0x40 };
    for (size_t i = 0; i < image.size(); i++) {
        image[i] = i < sizeof(magic) ? magic[i] : static_cast<uint8_t>(i);
    }
    return image;
}

// .v64: every 16-bit halfword byte-swapped.
std::vector<uint8_t> ToByteSwapped(std::vector<uint8_t> image) {
    for (size_t i = 0; i + 1 < image.size(); i += 2) {
        std::swap(image[i], image[i + 1]);
    }
    return image;
}

// .n64: every 32-bit word reversed.
std::vector<uint8_t> ToLittleEndian(std::vector<uint8_t> image) {
    for (size_t i = 0; i + 3 < image.size(); i += 4) {
        std::swap(image[i], image[i + 3]);
        std::swap(image[i + 1], image[i + 2]);
    }
    return image;
}

} // namespace

TEST(RomFormat, DetectsBigEndianMagic) {
    EXPECT_EQ(DetectByteOrder(MakeBigEndianImage()), ByteOrder::BigEndian);
}

TEST(RomFormat, DetectsByteSwappedMagic) {
    const auto image = ToByteSwapped(MakeBigEndianImage());
    ASSERT_EQ(image[0], 0x37);
    EXPECT_EQ(DetectByteOrder(image), ByteOrder::ByteSwapped);
}

TEST(RomFormat, DetectsLittleEndianMagic) {
    const auto image = ToLittleEndian(MakeBigEndianImage());
    ASSERT_EQ(image[0], 0x40);
    EXPECT_EQ(DetectByteOrder(image), ByteOrder::LittleEndian);
}

TEST(RomFormat, UnknownForForeignMagic) {
    const std::vector<uint8_t> image = { 0x50, 0x4B, 0x03, 0x04, 0x00, 0x00, 0x00, 0x00 }; // a zip
    EXPECT_EQ(DetectByteOrder(image), ByteOrder::Unknown);
}

TEST(RomFormat, UnknownWhenShorterThanMagic) {
    EXPECT_EQ(DetectByteOrder({}), ByteOrder::Unknown);
    EXPECT_EQ(DetectByteOrder(std::vector<uint8_t> { 0x80, 0x37, 0x12 }), ByteOrder::Unknown);
}

TEST(RomFormat, NormalizeLeavesBigEndianUntouched) {
    auto image = MakeBigEndianImage();
    const auto original = image;
    EXPECT_TRUE(NormalizeToBigEndian(image));
    EXPECT_EQ(image, original);
}

TEST(RomFormat, NormalizeUnswapsByteSwappedImage) {
    const auto expected = MakeBigEndianImage();
    auto image = ToByteSwapped(expected);
    EXPECT_TRUE(NormalizeToBigEndian(image));
    EXPECT_EQ(image, expected);
}

TEST(RomFormat, NormalizeReversesLittleEndianImage) {
    const auto expected = MakeBigEndianImage();
    auto image = ToLittleEndian(expected);
    EXPECT_TRUE(NormalizeToBigEndian(image));
    EXPECT_EQ(image, expected);
}

TEST(RomFormat, NormalizeRejectsUnknownAndLeavesItUntouched) {
    std::vector<uint8_t> image = { 0x50, 0x4B, 0x03, 0x04, 0x00, 0x00, 0x00, 0x00 };
    const auto original = image;
    EXPECT_FALSE(NormalizeToBigEndian(image));
    EXPECT_EQ(image, original);
}

TEST(RomFormat, NormalizeRejectsTruncatedSwappedImages) {
    // A cartridge image is always whole words; a ragged tail means a damaged
    // dump, and a half-swapped buffer would hash to garbage anyway.
    auto byteSwapped = ToByteSwapped(MakeBigEndianImage(16));
    byteSwapped.push_back(0xAA);
    const auto swappedOriginal = byteSwapped;
    EXPECT_FALSE(NormalizeToBigEndian(byteSwapped));
    EXPECT_EQ(byteSwapped, swappedOriginal);

    auto littleEndian = ToLittleEndian(MakeBigEndianImage(16));
    littleEndian.resize(18);
    const auto littleOriginal = littleEndian;
    EXPECT_FALSE(NormalizeToBigEndian(littleEndian));
    EXPECT_EQ(littleEndian, littleOriginal);
}

TEST(RomFormat, AllThreeOrdersNormalizeToTheSameBytes) {
    const auto expected = MakeBigEndianImage(64);
    for (auto image : { expected, ToByteSwapped(expected), ToLittleEndian(expected) }) {
        ASSERT_TRUE(NormalizeToBigEndian(image));
        EXPECT_EQ(image, expected);
    }
}

TEST(RomFormat, RecognisesTheThreeDumpExtensionsInAnyCase) {
    using Paperboat::Rom::HasRomExtension;
    EXPECT_TRUE(HasRomExtension("baserom.us.z64"));
    EXPECT_TRUE(HasRomExtension("Paper Mario (USA).n64"));
    EXPECT_TRUE(HasRomExtension("dump.v64"));
    EXPECT_TRUE(HasRomExtension("DUMP.Z64"));
    EXPECT_FALSE(HasRomExtension("paperboat.o2r"));
    EXPECT_FALSE(HasRomExtension("z64"));
    EXPECT_FALSE(HasRomExtension("rom.z64.zip"));
    EXPECT_FALSE(HasRomExtension(""));
}
