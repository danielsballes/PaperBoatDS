#include "port/patches/MapTextureFormat.h"

namespace Paperboat::MapTexture {

std::optional<Format> FormatOfTextureType(uint32_t textureType) {
    switch (textureType) {
        case 1:
            return Format { Fmt::kRgba, Siz::k32b };
        case 2:
            return Format { Fmt::kRgba, Siz::k16b };
        case 3:
            return Format { Fmt::kCi, Siz::k4b };
        case 4:
            return Format { Fmt::kCi, Siz::k8b };
        case 5:
            return Format { Fmt::kI, Siz::k4b };
        case 6:
            return Format { Fmt::kI, Siz::k8b };
        case 7:
            return Format { Fmt::kIa, Siz::k4b };
        case 8:
            return Format { Fmt::kIa, Siz::k8b };
        case 9:
            return Format { Fmt::kIa, Siz::k16b };
        default:
            return std::nullopt;
    }
}

Format ResolveFormat(Format table, std::optional<Format> extracted) {
    return extracted.value_or(table);
}

const char* FormatName(Format format) {
    static constexpr const char* kNames[5][4] = {
        { "RGBA4", "RGBA8", "RGBA16", "RGBA32" }, { "?", "?", "?", "?" },       { "CI4", "CI8", "CI16", "CI32" },
        { "IA4", "IA8", "IA16", "IA32" },         { "I4", "I8", "I16", "I32" },
    };
    if (format.fmt >= 5 || format.siz >= 4) {
        return "?";
    }
    return kNames[format.fmt][format.siz];
}

std::vector<int32_t>
ArchiveOrder(const std::vector<std::string>& us, const std::vector<std::pair<std::string, std::string>>& pal) {
    std::vector<int32_t> order;
    for (size_t i = 0; i < us.size(); i++) {
        order.push_back(static_cast<int32_t>(i));
        const std::string* last = &us[i];
        // Its PAL followers, in archive order: a variant follows its base
        // texture or the previous variant.
        for (size_t j = 0; j < pal.size(); j++) {
            if (pal[j].first == *last) {
                order.push_back(-static_cast<int32_t>(j) - 1);
                last = &pal[j].second;
            }
        }
    }
    return order;
}

} // namespace Paperboat::MapTexture
