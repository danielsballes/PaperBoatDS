#pragma once

#include "port/lang/Language.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Custom language packs (docs/thor/PLAN.md, Phase 2): users make them from
// their own ROM and drop them in languages/. A pack is a .zip holding
//
//   manifest.json   { "format": 1, "name": "My language", "rom": "pal", "base": "es" }
//   messages.bin    a whole message archive in the ROM's layout (MessageArchive.h),
//                   keyed by that ROM's message ids
//
// `rom` is "us" or "pal"; `base` ("en", "de", "fr" or "es") is the ROM
// language whose font, name entry keyboard, graphics and layouts the game
// uses with the pack, so it must be one the ROM has. Engine-free, so it is
// unit-tested; reading the .zip and the folder is the engine's job.

namespace Paperboat::LanguagePack {

constexpr int kFormatVersion = 1;
constexpr const char* kManifestEntry = "manifest.json";
constexpr const char* kMessagesEntry = "messages.bin";
// Longest name the menu shows.
constexpr size_t kMaxNameLength = 64;
// The game copies a message into a buffer this size (dma_load_msg in src/msg.c).
constexpr size_t kMaxMessageSize = 0x400;
// A message's end code (MSG_CHAR_READ_END).
constexpr uint8_t kEndCode = 0xFD;

struct Manifest {
    std::string name;
    Language::Region rom = Language::Region::Us;
    int32_t baseLanguage = Language::kEnglish;
};

// Why a manifest was refused, for the log.
enum class ManifestError : uint8_t {
    None,
    NotJson,
    UnknownFormat,
    BadName,
    BadRom,
    BadBase, // unknown, or not a language of the pack's ROM
};

struct ParsedManifest {
    std::optional<Manifest> manifest;
    ManifestError error = ManifestError::None;
};
ParsedManifest ParseManifest(std::string_view json);

const char* ManifestErrorName(ManifestError error);

// Whether `archive` has the layout the game reads: a section table ended by
// 0, and per section increasing message offsets inside the archive followed
// by a table ended by its own offset. Messages are not checked here.
bool IsWellFormedArchive(std::span<const uint8_t> archive);

// The offset of message `index` of `section` in a pack's archive, if the pack
// has it and it ends (with kEndCode) inside the archive and within the game's
// message buffer. nullopt means the game should show the base language's text.
std::optional<size_t> FindUsableMessage(std::span<const uint8_t> archive, int32_t section, int32_t index);

} // namespace Paperboat::LanguagePack
