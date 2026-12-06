#pragma once

#include "port/lang/Language.h"

#include <string>
#include <string_view>
#include <vector>

// Where the game keeps its saves. US and PAL saves live apart (saves/us/,
// saves/pal/), so a save made with one ROM never loads with the other: the
// other region's saves are simply not there. Engine-free; SaveManager.cpp does
// the file system work.

namespace Paperboat::Saves {

// The folder under saves/ that holds `region`'s saves.
std::string_view RegionFolder(Language::Region region);

// fileN.json (a slot) or globals.json: what the game writes under saves/.
bool IsGameSaveFile(std::string_view name);

// Saves left directly in saves/ by builds before region folders, to move into
// the region folder of the ROM opened first. A name already in that folder is
// left where it is, so nothing is ever overwritten. Sorted.
std::vector<std::string>
LegacySavesToMove(const std::vector<std::string>& legacyFolder, const std::vector<std::string>& regionFolder);

} // namespace Paperboat::Saves
