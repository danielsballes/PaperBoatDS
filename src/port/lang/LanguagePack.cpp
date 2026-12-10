#include "port/lang/LanguagePack.h"

#include "port/lang/MessageArchive.h"

#include <nlohmann/json.hpp>
#include <algorithm>

namespace Paperboat::LanguagePack {

namespace {

    // Upper bounds on a table's entries, so a corrupt archive can't make the walk long.
    constexpr size_t kMaxSections = 0x100;
    constexpr size_t kMaxMessages = 0x10000;

    std::optional<uint32_t> Word(std::span<const uint8_t> data, size_t at) {
        if (at > data.size() || data.size() - at < 4) {
            return std::nullopt;
        }
        return (uint32_t { data[at] } << 24) | (uint32_t { data[at + 1] } << 16) | (uint32_t { data[at + 2] } << 8)
            | uint32_t { data[at + 3] };
    }

    std::optional<Language::Region> ParseRom(const std::string& rom) {
        if (rom == "us") {
            return Language::Region::Us;
        }
        if (rom == "pal") {
            return Language::Region::Pal;
        }
        return std::nullopt;
    }

    std::optional<int32_t> ParseBase(const std::string& base) {
        if (base == "en") {
            return Language::kEnglish;
        }
        if (base == "de") {
            return Language::kGerman;
        }
        if (base == "fr") {
            return Language::kFrench;
        }
        if (base == "es") {
            return Language::kSpanish;
        }
        return std::nullopt;
    }

    ParsedManifest Refuse(ManifestError error) {
        return { std::nullopt, error };
    }

} // namespace

ParsedManifest ParseManifest(std::string_view json) {
    const nlohmann::json root = nlohmann::json::parse(json, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        return Refuse(ManifestError::NotJson);
    }
    if (!root.contains("format") || !root["format"].is_number_integer() || root["format"].get<int>() != kFormatVersion)
    {
        return Refuse(ManifestError::UnknownFormat);
    }
    if (!root.contains("name") || !root["name"].is_string()) {
        return Refuse(ManifestError::BadName);
    }
    const std::string name = root["name"].get<std::string>();
    const bool blank = std::all_of(name.begin(), name.end(), [](char c) { return c == ' ' || c == '\t'; });
    if (blank || name.size() > kMaxNameLength || name.find_first_of("\r\n") != std::string::npos) {
        return Refuse(ManifestError::BadName);
    }
    const std::optional<Language::Region> rom =
        root.contains("rom") && root["rom"].is_string() ? ParseRom(root["rom"].get<std::string>()) : std::nullopt;
    if (!rom) {
        return Refuse(ManifestError::BadRom);
    }
    const std::optional<int32_t> base =
        root.contains("base") && root["base"].is_string() ? ParseBase(root["base"].get<std::string>()) : std::nullopt;
    if (!base || Language::Resolve(*rom, *base) != *base) {
        return Refuse(ManifestError::BadBase);
    }
    return { Manifest { name, *rom, *base }, ManifestError::None };
}

const char* ManifestErrorName(ManifestError error) {
    switch (error) {
        case ManifestError::None:
            return "valid";
        case ManifestError::NotJson:
            return "manifest.json is not a JSON object";
        case ManifestError::UnknownFormat:
            return "unknown \"format\" (this version reads format 1)";
        case ManifestError::BadName:
            return "\"name\" is missing, blank, over 64 bytes or has a line break";
        case ManifestError::BadRom:
            return "\"rom\" must be \"us\" or \"pal\"";
        case ManifestError::BadBase:
            return "\"base\" must be a language of that ROM (\"en\"; with \"pal\" also \"de\", \"fr\", \"es\")";
    }
    return "?";
}

bool IsWellFormedArchive(std::span<const uint8_t> archive) {
    for (size_t section = 0; section <= kMaxSections; section++) {
        const std::optional<uint32_t> table = Word(archive, section * 4);
        if (!table) {
            return false;
        }
        if (*table == 0) {
            return section > 0;
        }
        uint32_t previous = 0;
        for (size_t entry = 0;; entry++) {
            if (entry > kMaxMessages) {
                return false;
            }
            const std::optional<uint32_t> offset = Word(archive, *table + entry * 4);
            if (!offset) {
                return false;
            }
            if (*offset == *table) {
                break;
            }
            if (*offset <= previous || *offset >= *table) {
                return false;
            }
            previous = *offset;
        }
    }
    return false;
}

std::optional<size_t> FindUsableMessage(std::span<const uint8_t> archive, int32_t section, int32_t index) {
    const std::optional<size_t> offset = Language::FindMessage(archive.data(), archive.size(), section, index);
    if (!offset) {
        return std::nullopt;
    }
    const size_t limit = std::min(archive.size(), *offset + kMaxMessageSize);
    for (size_t at = *offset; at < limit; at++) {
        if (archive[at] == kEndCode) {
            return offset;
        }
    }
    return std::nullopt;
}

} // namespace Paperboat::LanguagePack
