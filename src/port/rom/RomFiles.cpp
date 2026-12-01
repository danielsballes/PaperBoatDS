#include "port/rom/RomFiles.h"

#include "port/rom/RomFormat.h"

#include <algorithm>
#include <system_error>

namespace Paperboat::Rom {

std::vector<std::filesystem::path> ListRomFiles(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> roms;
    std::error_code ec;
    if (dir.empty() || !std::filesystem::is_directory(dir, ec)) {
        return roms;
    }

    // Explicit increment(ec): a range-for would advance with operator++, which
    // throws on the first unreadable entry and takes the whole scan down.
    std::filesystem::directory_iterator it(dir, std::filesystem::directory_options::skip_permission_denied, ec);
    for (const std::filesystem::directory_iterator end; !ec && it != end; it.increment(ec)) {
        std::error_code entryEc;
        if (it->is_regular_file(entryEc) && HasRomExtension(it->path().filename().string())) {
            roms.push_back(it->path());
        }
    }

    std::sort(roms.begin(), roms.end());
    return roms;
}

} // namespace Paperboat::Rom
