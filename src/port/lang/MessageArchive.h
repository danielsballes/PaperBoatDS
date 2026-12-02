#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

// Reads messages out of a whole message archive, as the PAL German, French and
// Spanish text is extracted (assets/yaml/pal/messages_<language>.yml).
//
// Layout (tools/pal/messages.py): a table of big-endian section offsets ended
// by 0; each section's messages are followed by its table of message offsets,
// ended by an entry that points at the table itself. Offsets are from the
// archive start.

namespace Paperboat::Language {

// The offset of message `index` of `section` in the archive, or nullopt if
// there is no such message or the archive is cut short or malformed.
std::optional<size_t> FindMessage(const uint8_t* archive, size_t size, int32_t section, int32_t index);

} // namespace Paperboat::Language
