#include "port/lang/LanguagePacks.h"

#include <ship/Context.h>
#include <spdlog/spdlog.h>
#include <zip.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>

namespace Paperboat::LanguagePacks {

namespace {

    namespace fs = std::filesystem;

    // Largest entry read from a pack: the ROM's archives are about 200 KiB,
    // so this only stops a broken or hostile .zip from eating the heap.
    constexpr zip_uint64_t kMaxEntrySize = 8 * 1024 * 1024;

    // The menu (UI thread) lists and rescans packs while the game thread reads
    // messages, so everything below is guarded by sMutex.
    std::mutex sMutex;
    std::vector<Installed> sPacks;
    bool sScanned = false;

    // Messages loaded per pack path; nullopt once a pack's messages failed.
    // Never erased: the game keeps pointers into them (std::map nodes don't
    // move), so a pack changed on disk is reloaded on the next start.
    std::map<std::string, std::optional<std::vector<uint8_t>>> sMessages;

    struct ZipCloser {
        void operator()(zip_t* zip) const {
            zip_discard(zip);
        }
    };

    std::optional<std::vector<uint8_t>> ReadEntry(zip_t* zip, const char* name, const std::string& path) {
        zip_stat_t stat;
        zip_stat_init(&stat);
        if (zip_stat(zip, name, 0, &stat) != 0 || (stat.valid & ZIP_STAT_SIZE) == 0) {
            SPDLOG_WARN("[LanguagePacks] {}: no {} in the .zip", path, name);
            return std::nullopt;
        }
        if (stat.size > kMaxEntrySize) {
            SPDLOG_WARN("[LanguagePacks] {}: {} is too large ({} bytes)", path, name, stat.size);
            return std::nullopt;
        }
        zip_file_t* file = zip_fopen(zip, name, 0);
        if (file == nullptr) {
            SPDLOG_WARN("[LanguagePacks] {}: cannot open {}", path, name);
            return std::nullopt;
        }
        std::vector<uint8_t> data(stat.size);
        const zip_int64_t read = zip_fread(file, data.data(), stat.size);
        zip_fclose(file);
        if (read < 0 || static_cast<zip_uint64_t>(read) != stat.size) {
            SPDLOG_WARN("[LanguagePacks] {}: cannot read {}", path, name);
            return std::nullopt;
        }
        return data;
    }

    std::unique_ptr<zip_t, ZipCloser> Open(const std::string& path) {
        int error = 0;
        zip_t* zip = zip_open(path.c_str(), ZIP_RDONLY, &error);
        if (zip == nullptr) {
            SPDLOG_WARN("[LanguagePacks] {}: not a readable .zip (libzip error {})", path, error);
        }
        return std::unique_ptr<zip_t, ZipCloser>(zip);
    }

    std::optional<Installed> ReadPack(const std::string& path) {
        const auto zip = Open(path);
        if (!zip) {
            return std::nullopt;
        }
        const std::optional<std::vector<uint8_t>> json = ReadEntry(zip.get(), LanguagePack::kManifestEntry, path);
        if (!json) {
            return std::nullopt;
        }
        const LanguagePack::ParsedManifest parsed =
            LanguagePack::ParseManifest(std::string_view(reinterpret_cast<const char*>(json->data()), json->size()));
        if (!parsed.manifest) {
            SPDLOG_WARN("[LanguagePacks] {}: ignored, {}", path, LanguagePack::ManifestErrorName(parsed.error));
            return std::nullopt;
        }
        return Installed { path, *parsed.manifest };
    }

    void ScanLocked();

    void EnsureScannedLocked() {
        if (!sScanned) {
            ScanLocked();
        }
    }

} // namespace

std::string Folder() {
    std::string folder = Ship::Context::LocateFileAcrossAppDirs("languages", "boat");
    if (!fs::exists(folder)) {
        folder = Ship::Context::GetPathRelativeToAppDirectory("languages", "boat");
        std::error_code error;
        if (fs::create_directories(folder, error)) {
            std::ofstream(folder + "/language_packs_go_here.txt")
                << "Put custom language packs (.zip) here. The project's README explains how to make one.\n";
        }
    }
    return folder;
}

void Rescan() {
    const std::lock_guard lock(sMutex);
    ScanLocked();
}

namespace {

    void ScanLocked() {
        sScanned = true;
        sPacks.clear();

        const std::string folder = Folder();
        std::error_code error;
        std::vector<std::string> paths;
        for (const fs::directory_entry& entry : fs::directory_iterator(folder, error)) {
            std::string extension = entry.path().extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
            if (entry.is_regular_file(error) && extension == ".zip") {
                paths.push_back(entry.path().string());
            }
        }
        if (error) {
            SPDLOG_WARN("[LanguagePacks] Cannot list {}: {}", folder, error.message());
        }
        std::sort(paths.begin(), paths.end());

        for (const std::string& path : paths) {
            std::optional<Installed> pack = ReadPack(path);
            if (!pack) {
                continue;
            }
            const bool duplicate = std::any_of(sPacks.begin(), sPacks.end(), [&](const Installed& other) {
                return other.manifest.name == pack->manifest.name;
            });
            if (duplicate) {
                SPDLOG_WARN(
                    "[LanguagePacks] {}: ignored, another pack is already named \"{}\"", path, pack->manifest.name
                );
                continue;
            }
            SPDLOG_INFO("[LanguagePacks] Found \"{}\" ({})", pack->manifest.name, path);
            sPacks.push_back(std::move(*pack));
        }
        std::sort(sPacks.begin(), sPacks.end(), [](const Installed& a, const Installed& b) {
            return a.manifest.name < b.manifest.name;
        });
    }

} // namespace

std::vector<Installed> All() {
    const std::lock_guard lock(sMutex);
    EnsureScannedLocked();
    return sPacks;
}

std::vector<Installed> For(Language::Region rom) {
    std::vector<Installed> packs;
    for (const Installed& pack : All()) {
        if (pack.manifest.rom == rom) {
            packs.push_back(pack);
        }
    }
    return packs;
}

const std::vector<uint8_t>* Messages(const std::string& name, Language::Region rom, int32_t* baseLanguage) {
    const std::lock_guard lock(sMutex);
    EnsureScannedLocked();
    const std::vector<Installed>& packs = sPacks;
    const auto pack = std::find_if(packs.begin(), packs.end(), [&](const Installed& installed) {
        return installed.manifest.name == name && installed.manifest.rom == rom;
    });
    if (pack == packs.end()) {
        return nullptr;
    }

    auto loaded = sMessages.find(pack->path);
    if (loaded == sMessages.end()) {
        std::optional<std::vector<uint8_t>> messages;
        if (const auto zip = Open(pack->path)) {
            messages = ReadEntry(zip.get(), LanguagePack::kMessagesEntry, pack->path);
        }
        if (messages && !LanguagePack::IsWellFormedArchive(*messages)) {
            SPDLOG_WARN("[LanguagePacks] {}: {} is not a message archive", pack->path, LanguagePack::kMessagesEntry);
            messages.reset();
        }
        if (messages) {
            SPDLOG_INFO("[LanguagePacks] Loaded \"{}\" ({} bytes of messages)", name, messages->size());
        } else {
            SPDLOG_WARN("[LanguagePacks] \"{}\" unusable; showing its base language", name);
        }
        loaded = sMessages.emplace(pack->path, std::move(messages)).first;
    }
    if (!loaded->second) {
        return nullptr;
    }
    if (baseLanguage != nullptr) {
        *baseLanguage = pack->manifest.baseLanguage;
    }
    return &*loaded->second;
}

} // namespace Paperboat::LanguagePacks
