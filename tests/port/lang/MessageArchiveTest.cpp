#include "port/lang/MessageArchive.h"
#include "port/lang/PalMessageIndex.h"

#include <gtest/gtest.h>

#include <vector>

using namespace Paperboat::Language;

namespace {

void PutWord(std::vector<uint8_t>& data, size_t at, uint32_t value) {
    if (data.size() < at + 4) {
        data.resize(at + 4);
    }
    data[at] = static_cast<uint8_t>(value >> 24);
    data[at + 1] = static_cast<uint8_t>(value >> 16);
    data[at + 2] = static_cast<uint8_t>(value >> 8);
    data[at + 3] = static_cast<uint8_t>(value);
}

// Two sections: {"A", "BC"} and {"D"}, laid out like the game's archives.
//   0x00 section offsets 0x14, 0x24, then 0
//   0x0C "A\xFD", 0x10 "BC\xFD", table at 0x14: 0x0C, 0x10, 0x14 (end marker)
//   0x20 "D\xFD", table at 0x24: 0x20, 0x24 (end marker)
std::vector<uint8_t> TwoSections() {
    std::vector<uint8_t> data(0x2C, 0);
    PutWord(data, 0x00, 0x14);
    PutWord(data, 0x04, 0x24);
    PutWord(data, 0x08, 0);
    data[0x0C] = 'A';
    data[0x0D] = 0xFD;
    data[0x10] = 'B';
    data[0x11] = 'C';
    data[0x12] = 0xFD;
    PutWord(data, 0x14, 0x0C);
    PutWord(data, 0x18, 0x10);
    PutWord(data, 0x1C, 0x14);
    data[0x20] = 'D';
    data[0x21] = 0xFD;
    PutWord(data, 0x24, 0x20);
    PutWord(data, 0x28, 0x24);
    return data;
}

} // namespace

TEST(MessageArchive, FindsMessagesBySectionAndIndex) {
    const std::vector<uint8_t> data = TwoSections();
    EXPECT_EQ(FindMessage(data.data(), data.size(), 0, 0), std::optional<size_t>(0x0C));
    EXPECT_EQ(FindMessage(data.data(), data.size(), 0, 1), std::optional<size_t>(0x10));
    EXPECT_EQ(FindMessage(data.data(), data.size(), 1, 0), std::optional<size_t>(0x20));
}

TEST(MessageArchive, StopsAtEachTablesEnd) {
    const std::vector<uint8_t> data = TwoSections();
    EXPECT_FALSE(FindMessage(data.data(), data.size(), 0, 2).has_value());
    EXPECT_FALSE(FindMessage(data.data(), data.size(), 1, 1).has_value());
    EXPECT_FALSE(FindMessage(data.data(), data.size(), 2, 0).has_value());
    EXPECT_FALSE(FindMessage(data.data(), data.size(), -1, 0).has_value());
    EXPECT_FALSE(FindMessage(data.data(), data.size(), 0, -1).has_value());
}

TEST(MessageArchive, NeverReadsPastTheData) {
    const std::vector<uint8_t> data = TwoSections();
    // Cut inside the second section's table.
    EXPECT_FALSE(FindMessage(data.data(), 0x26, 1, 0).has_value());
    EXPECT_FALSE(FindMessage(data.data(), 0, 0, 0).has_value());
    EXPECT_FALSE(FindMessage(nullptr, 0x2C, 0, 0).has_value());

    // A section offset pointing outside the data.
    std::vector<uint8_t> broken = TwoSections();
    PutWord(broken, 0x04, 0x1000);
    EXPECT_FALSE(FindMessage(broken.data(), broken.size(), 1, 0).has_value());
    // A message offset pointing outside the data.
    PutWord(broken, 0x14, 0x1000);
    EXPECT_FALSE(FindMessage(broken.data(), broken.size(), 0, 0).has_value());
}

TEST(PalMessageIndex, SectionsWithoutExtraMessagesKeepTheUsIndex) {
    EXPECT_EQ(PalMessageIndex(0x00, 0), std::optional<int32_t>(0));
    EXPECT_EQ(PalMessageIndex(0x00, 98), std::optional<int32_t>(98));
}

TEST(PalMessageIndex, SectionsWithExtraMessagesAreLookedUp) {
    // Section 0x08 (MGM): PAL added messages after index 32.
    EXPECT_EQ(PalMessageIndex(0x08, 32), std::optional<int32_t>(32));
    EXPECT_EQ(PalMessageIndex(0x08, 33), std::optional<int32_t>(34));
    // MSG_MGM_0022, an empty US placeholder with no PAL counterpart.
    EXPECT_FALSE(PalMessageIndex(0x08, 34).has_value());
    // Past the end of the US section.
    EXPECT_FALSE(PalMessageIndex(0x08, 73).has_value());
}
