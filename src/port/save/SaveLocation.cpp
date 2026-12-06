#include "port/save/SaveLocation.h"

#include <algorithm>
#include <cctype>

namespace Paperboat::Saves {

std::string_view RegionFolder(Language::Region region) {
    return region == Language::Region::Pal ? "pal" : "us";
}

bool IsGameSaveFile(std::string_view name) {
    if (name == "globals.json") {
        return true;
    }
    constexpr std::string_view kPrefix = "file";
    constexpr std::string_view kSuffix = ".json";
    if (name.size() <= kPrefix.size() + kSuffix.size() || !name.starts_with(kPrefix) || !name.ends_with(kSuffix)) {
        return false;
    }
    const std::string_view slot = name.substr(kPrefix.size(), name.size() - kPrefix.size() - kSuffix.size());
    return std::ranges::all_of(slot, [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });
}

std::vector<std::string>
LegacySavesToMove(const std::vector<std::string>& legacyFolder, const std::vector<std::string>& regionFolder) {
    std::vector<std::string> moves;
    for (const std::string& name : legacyFolder) {
        if (IsGameSaveFile(name) && std::ranges::find(regionFolder, name) == regionFolder.end()) {
            moves.push_back(name);
        }
    }
    std::ranges::sort(moves);
    return moves;
}

} // namespace Paperboat::Saves
