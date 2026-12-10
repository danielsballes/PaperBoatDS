#include "port/lang/LanguagePack.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace Paperboat::LanguagePack;
namespace Language = Paperboat::Language;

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

// A synthetic archive in the game's layout, one section per entry of
// `sections`, each message's bytes as given. Never game text.
std::vector<uint8_t> Archive(const std::vector<std::vector<std::vector<uint8_t>>>& sections) {
    std::vector<uint8_t> data((sections.size() + 1) * 4, 0);
    for (size_t s = 0; s < sections.size(); s++) {
        std::vector<uint32_t> offsets;
        for (const auto& message : sections[s]) {
            offsets.push_back(static_cast<uint32_t>(data.size()));
            data.insert(data.end(), message.begin(), message.end());
        }
        const auto table = static_cast<uint32_t>(data.size());
        PutWord(data, s * 4, table);
        for (size_t i = 0; i < offsets.size(); i++) {
            PutWord(data, table + i * 4, offsets[i]);
        }
        PutWord(data, table + offsets.size() * 4, table);
    }
    return data;
}

ManifestError ErrorOf(const std::string& json) {
    return ParseManifest(json).error;
}

} // namespace

TEST(LanguagePack, ReadsAValidManifest) {
    const ParsedManifest parsed =
        ParseManifest(R"({"format": 1, "name": "Test language", "rom": "pal", "base": "es"})");
    ASSERT_EQ(parsed.error, ManifestError::None);
    ASSERT_TRUE(parsed.manifest.has_value());
    EXPECT_EQ(parsed.manifest->name, "Test language");
    EXPECT_EQ(parsed.manifest->rom, Language::Region::Pal);
    EXPECT_EQ(parsed.manifest->baseLanguage, Language::kSpanish);
}

TEST(LanguagePack, AUsPackUsesEnglishAsItsBase) {
    const ParsedManifest parsed = ParseManifest(R"({"format": 1, "name": "X", "rom": "us", "base": "en"})");
    ASSERT_TRUE(parsed.manifest.has_value());
    EXPECT_EQ(parsed.manifest->rom, Language::Region::Us);
    EXPECT_EQ(parsed.manifest->baseLanguage, Language::kEnglish);
}

TEST(LanguagePack, TheBaseMustBeALanguageOfThePacksRom) {
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "rom": "us", "base": "es"})"), ManifestError::BadBase);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "rom": "pal", "base": "it"})"), ManifestError::BadBase);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "rom": "pal"})"), ManifestError::BadBase);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "rom": "pal", "base": "de"})"), ManifestError::None);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "rom": "pal", "base": "fr"})"), ManifestError::None);
}

TEST(LanguagePack, RefusesMalformedManifests) {
    EXPECT_EQ(ErrorOf("not json"), ManifestError::NotJson);
    EXPECT_EQ(ErrorOf("[1, 2]"), ManifestError::NotJson);
    EXPECT_EQ(ErrorOf(R"({"name": "X", "rom": "us", "base": "en"})"), ManifestError::UnknownFormat);
    EXPECT_EQ(ErrorOf(R"({"format": 2, "name": "X", "rom": "us", "base": "en"})"), ManifestError::UnknownFormat);
    EXPECT_EQ(ErrorOf(R"({"format": "1", "name": "X", "rom": "us", "base": "en"})"), ManifestError::UnknownFormat);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "rom": "us", "base": "en"})"), ManifestError::BadName);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "  ", "rom": "us", "base": "en"})"), ManifestError::BadName);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "a\nb", "rom": "us", "base": "en"})"), ManifestError::BadName);
    EXPECT_EQ(
        ErrorOf(
            R"({"format": 1, "name": ")" + std::string(kMaxNameLength + 1, 'x') + R"(", "rom": "us", "base": "en"})"
        ),
        ManifestError::BadName
    );
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "rom": "jp", "base": "en"})"), ManifestError::BadRom);
    EXPECT_EQ(ErrorOf(R"({"format": 1, "name": "X", "base": "en"})"), ManifestError::BadRom);
}

TEST(LanguagePack, NamesEveryManifestError) {
    for (ManifestError error : { ManifestError::None, ManifestError::NotJson, ManifestError::UnknownFormat,
                                 ManifestError::BadName, ManifestError::BadRom, ManifestError::BadBase })
    {
        EXPECT_STRNE(ManifestErrorName(error), "?");
    }
}

TEST(LanguagePack, AcceptsArchivesInTheGamesLayout) {
    EXPECT_TRUE(
        IsWellFormedArchive(Archive({ { { 0x10, kEndCode }, { 0x11, 0x12, kEndCode } }, { { 0x13, kEndCode } } }))
    );
    EXPECT_TRUE(IsWellFormedArchive(Archive({ {} })));
}

TEST(LanguagePack, RefusesMalformedArchives) {
    EXPECT_FALSE(IsWellFormedArchive({}));
    EXPECT_FALSE(IsWellFormedArchive(std::vector<uint8_t>(4, 0))); // no sections

    std::vector<uint8_t> cut = Archive({ { { 0x10, kEndCode } } });
    cut.resize(cut.size() - 1); // the table's end marker is cut short
    EXPECT_FALSE(IsWellFormedArchive(cut));

    std::vector<uint8_t> past = Archive({ { { 0x10, kEndCode } } });
    PutWord(past, 0, 0x1000); // the section table points past the end
    EXPECT_FALSE(IsWellFormedArchive(past));

    std::vector<uint8_t> unordered = Archive({ { { 0x10, kEndCode }, { 0x11, kEndCode } } });
    const uint32_t table = (uint32_t { unordered[0] } << 24) | (uint32_t { unordered[1] } << 16)
        | (uint32_t { unordered[2] } << 8) | unordered[3];
    PutWord(unordered, table + 4, 0x08); // second message before the first
    EXPECT_FALSE(IsWellFormedArchive(unordered));
}

TEST(LanguagePack, FindsMessagesThatFitTheGamesBuffer) {
    const std::vector<uint8_t> archive = Archive({ { { 0x10, kEndCode }, { 0x11, 0x12, kEndCode } } });
    const auto offset = FindUsableMessage(archive, 0, 1);
    ASSERT_TRUE(offset.has_value());
    EXPECT_EQ(archive[*offset], 0x11);
}

TEST(LanguagePack, MissingMessagesFallBack) {
    const std::vector<uint8_t> archive = Archive({ { { 0x10, kEndCode } } });
    EXPECT_FALSE(FindUsableMessage(archive, 0, 1).has_value());
    EXPECT_FALSE(FindUsableMessage(archive, 1, 0).has_value());
    EXPECT_FALSE(FindUsableMessage(archive, -1, 0).has_value());
}

TEST(LanguagePack, MessagesTooLongOrUnendedFallBack) {
    std::vector<uint8_t> fits(kMaxMessageSize - 1, 0x10);
    fits.push_back(kEndCode);
    std::vector<uint8_t> tooLong(kMaxMessageSize, 0x10);
    tooLong.push_back(kEndCode);
    const std::vector<uint8_t> unended = { 0x10, 0x11 };
    const std::vector<uint8_t> archive = Archive({ { fits, tooLong, unended } });

    EXPECT_TRUE(FindUsableMessage(archive, 0, 0).has_value());
    EXPECT_FALSE(FindUsableMessage(archive, 0, 1).has_value());
    EXPECT_FALSE(FindUsableMessage(archive, 0, 2).has_value());
}
