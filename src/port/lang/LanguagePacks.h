#pragma once

#include "port/lang/LanguagePack.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// The custom language packs installed in languages/ (LanguagePack.h has the
// format), and the one chosen in Settings > General > Language. Thread-safe:
// the menu lists and rescans while the game thread reads messages.

namespace Paperboat::LanguagePacks {

// The folder packs are read from, created with a note on first use.
std::string Folder();

struct Installed {
    std::string path; // the .zip
    LanguagePack::Manifest manifest;
};

// Scans languages/ again: every .zip with a valid manifest, by name (a
// duplicate name keeps the first file found). Invalid packs are logged.
void Rescan();

// The packs found by the last scan, by name.
std::vector<Installed> All();

// The installed packs made for `rom`, by name.
std::vector<Installed> For(Language::Region rom);

// The pack named `name` made for `rom`, loading its messages on first use, or
// nullptr if there is none or its messages are unusable (logged once).
// Returns the pack's base language through `baseLanguage`.
const std::vector<uint8_t>* Messages(const std::string& name, Language::Region rom, int32_t* baseLanguage);

} // namespace Paperboat::LanguagePacks
