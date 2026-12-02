#include "port/lang/PalMessageIndex.h"

#include <cstddef>
#include <iterator>

namespace Paperboat::Language {

namespace {
    struct SectionIndex {
        int32_t section;
        const int16_t* indexes;
        size_t count;
    };

#include "port/lang/PalMessageIndex.inc"
} // namespace

std::optional<int32_t> PalMessageIndex(int32_t section, int32_t usIndex) {
    for (const SectionIndex& entry : kSectionIndexes) {
        if (entry.section != section) {
            continue;
        }
        if (usIndex < 0 || static_cast<size_t>(usIndex) >= entry.count || entry.indexes[usIndex] < 0) {
            return std::nullopt;
        }
        return entry.indexes[usIndex];
    }
    return usIndex;
}

} // namespace Paperboat::Language
