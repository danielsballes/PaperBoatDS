#pragma once

#include <cstdint>
#include <optional>

// Engine-free logic for the map texture loader (MapTexturePatches.cpp).
//
// MapTextureMeta.inc.c describes each map texture as it is in the US ROM. The
// PAL ROM redrew one of them in another format (iwa_roadtif: CI4 with a
// palette in US, IA4 without one in PAL), and loading it with the US format
// asks for a palette that isn't there. The extracted texture knows its own
// format, so the loader trusts that over the table.

namespace Paperboat::MapTexture {

// Image formats and texel sizes as the GBI numbers them (G_IM_FMT_*, G_IM_SIZ_*).
// MapTexturePatches.cpp static_asserts that they still match.
namespace Fmt {
    constexpr uint8_t kRgba = 0;
    constexpr uint8_t kCi = 2;
    constexpr uint8_t kIa = 3;
    constexpr uint8_t kI = 4;
} // namespace Fmt
namespace Siz {
    constexpr uint8_t k4b = 0;
    constexpr uint8_t k8b = 1;
    constexpr uint8_t k16b = 2;
    constexpr uint8_t k32b = 3;
} // namespace Siz

struct Format {
    uint8_t fmt = Fmt::kRgba;
    uint8_t siz = Siz::k16b;

    bool operator==(const Format&) const = default;
};

// The format of an extracted texture, from its resource type (Fast::TextureType
// in libultraship). nullopt for an unknown type or a missing texture (0).
std::optional<Format> FormatOfTextureType(uint32_t textureType);

// The format to draw with: the extracted texture's when it is known and
// differs from the table's, the table's otherwise.
Format ResolveFormat(Format table, std::optional<Format> extracted);

// "CI4", "IA4"... for the log. "?" for anything else.
const char* FormatName(Format format);

} // namespace Paperboat::MapTexture
