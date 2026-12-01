#pragma once

#include <filesystem>
#include <vector>

namespace Paperboat::Rom {

// The regular files directly inside `dir` whose names look like N64 dumps
// (see HasRomExtension), sorted by path. Never throws: a missing, unreadable
// or non-directory path, or an error part-way through, yields what was found.
std::vector<std::filesystem::path> ListRomFiles(const std::filesystem::path& dir);

} // namespace Paperboat::Rom
