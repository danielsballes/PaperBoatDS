#include "port/lang/MessageArchive.h"

namespace Paperboat::Language {

namespace {
    // The big-endian word at `at`, if all four bytes are inside the archive.
    std::optional<uint32_t> Word(const uint8_t* archive, size_t size, size_t at) {
        if (at > size || size - at < 4) {
            return std::nullopt;
        }
        return (uint32_t { archive[at] } << 24) | (uint32_t { archive[at + 1] } << 16)
            | (uint32_t { archive[at + 2] } << 8) | uint32_t { archive[at + 3] };
    }
} // namespace

std::optional<size_t> FindMessage(const uint8_t* archive, size_t size, int32_t section, int32_t index) {
    if (archive == nullptr || section < 0 || index < 0) {
        return std::nullopt;
    }
    // Walk the section offsets up to `section`, so an index past their end
    // marker is refused rather than read as a section.
    std::optional<uint32_t> table;
    for (int32_t i = 0; i <= section; i++) {
        table = Word(archive, size, static_cast<size_t>(i) * 4);
        if (!table || *table == 0) {
            return std::nullopt;
        }
    }
    for (int32_t i = 0; i <= index; i++) {
        const std::optional<uint32_t> offset = Word(archive, size, *table + static_cast<size_t>(i) * 4);
        if (!offset || *offset == *table) {
            return std::nullopt;
        }
        if (i == index) {
            return *offset < size ? std::optional<size_t>(*offset) : std::nullopt;
        }
    }
    return std::nullopt;
}

} // namespace Paperboat::Language
