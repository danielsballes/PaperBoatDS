#include "port/DevTools/JumpLogic.h"

#include <charconv>
#include <utility>

namespace Paperboat::Jump {

namespace {

    bool InRange(int32_t index, size_t size) {
        return index >= 0 && static_cast<size_t>(index) < size;
    }

    std::vector<std::string_view> SplitWords(std::string_view text) {
        std::vector<std::string_view> words;
        size_t pos = 0;
        while (pos < text.size()) {
            while (pos < text.size() && text[pos] == ' ') {
                pos++;
            }
            const size_t start = pos;
            while (pos < text.size() && text[pos] != ' ') {
                pos++;
            }
            if (pos > start) {
                words.push_back(text.substr(start, pos - start));
            }
        }
        return words;
    }

    // A whole word as a decimal int32; anything else (hex, decimals, junk) fails.
    std::optional<int32_t> ParseInt(std::string_view word) {
        int32_t value = 0;
        const char* end = word.data() + word.size();
        const auto [ptr, ec] = std::from_chars(word.data(), end, value);
        if (ec != std::errc() || ptr != end) {
            return std::nullopt;
        }
        return value;
    }

    std::optional<Target> ParseMap(const std::vector<std::string_view>& words, const Catalog& catalog) {
        // map <name> <entry> [story <progress>]
        if (words.size() != 3 && words.size() != 5) {
            return std::nullopt;
        }
        Target target;
        target.kind = Kind::Map;
        bool found = false;
        for (size_t a = 0; a < catalog.areas.size() && !found; a++) {
            const auto& maps = catalog.areas[a].maps;
            for (size_t m = 0; m < maps.size(); m++) {
                if (maps[m].name == words[1]) {
                    target.area = static_cast<int32_t>(a);
                    target.map = static_cast<int32_t>(m);
                    found = true;
                    break;
                }
            }
        }
        const std::optional<int32_t> entry = ParseInt(words[2]);
        if (!found || !entry) {
            return std::nullopt;
        }
        target.entry = *entry;
        if (words.size() == 5) {
            const std::optional<int32_t> story = ParseInt(words[4]);
            if (words[3] != "story" || !story) {
                return std::nullopt;
            }
            target.storyProgress = *story;
        }
        return target;
    }

    std::optional<Target> ParseBattle(const std::vector<std::string_view>& words, const Catalog& catalog) {
        // battle <area> <formation> [stage]
        if (words.size() != 3 && words.size() != 4) {
            return std::nullopt;
        }
        Target target;
        target.kind = Kind::Battle;
        bool found = false;
        for (size_t a = 0; a < catalog.battleAreas.size(); a++) {
            if (catalog.battleAreas[a].name == words[1]) {
                target.battleArea = static_cast<int32_t>(a);
                found = true;
                break;
            }
        }
        const std::optional<int32_t> formation = ParseInt(words[2]);
        if (!found || !formation) {
            return std::nullopt;
        }
        target.formation = *formation;
        if (words.size() == 4) {
            const std::optional<int32_t> stage = ParseInt(words[3]);
            if (!stage) {
                return std::nullopt;
            }
            target.stage = *stage;
        }
        return target;
    }

} // namespace

TargetError CheckTarget(const Target& target, const Catalog& catalog) {
    if (target.kind == Kind::Map) {
        if (!InRange(target.area, catalog.areas.size())) {
            return TargetError::BadArea;
        }
        const auto& maps = catalog.areas[target.area].maps;
        if (!InRange(target.map, maps.size())) {
            return TargetError::BadMap;
        }
        if (target.entry < 0 || target.entry >= maps[target.map].entryCount) {
            return TargetError::BadEntry;
        }
        if (target.storyProgress
            && (*target.storyProgress < kMinStoryProgress || *target.storyProgress > kMaxStoryProgress))
        {
            return TargetError::BadStoryProgress;
        }
        return TargetError::None;
    }

    if (!InRange(target.battleArea, catalog.battleAreas.size()) || target.battleArea > 0xFF) {
        return TargetError::BadBattleArea;
    }
    const BattleAreaInfo& area = catalog.battleAreas[target.battleArea];
    if (!InRange(target.formation, area.formations.size()) || target.formation > 0xFF) {
        return TargetError::BadFormation;
    }
    if (target.stage != -1 && !InRange(target.stage, area.stages.size())) {
        return TargetError::BadStage;
    }
    return TargetError::None;
}

const char* DescribeTargetError(TargetError error) {
    switch (error) {
        case TargetError::None:
            return "";
        case TargetError::BadArea:
            return "Unknown area";
        case TargetError::BadMap:
            return "Unknown map";
        case TargetError::BadEntry:
            return "The map has no such entrance";
        case TargetError::BadStoryProgress:
            return "Story progress must be between -128 and 127";
        case TargetError::BadBattleArea:
            return "Unknown battle area";
        case TargetError::BadFormation:
            return "Unknown formation";
        case TargetError::BadStage:
            return "Unknown stage";
    }
    return "Invalid jump";
}

Blocker CheckGameState(const GameState& state) {
    if (state.demoState != 0) {
        return Blocker::NoFileLoaded;
    }
    switch (state.gameMode) {
        case GameMode::kStartup:
        case GameMode::kLogos:
        case GameMode::kTitleScreen:
        case GameMode::kEnterDemoWorld:
        case GameMode::kFileSelect:
        case GameMode::kEndFileSelect:
        case GameMode::kIntro:
        case GameMode::kDemo:
            return Blocker::NoFileLoaded;
        case GameMode::kWorld:
            return state.encounterState == kEncounterNeutral ? Blocker::None : Blocker::Busy;
        default:
            return Blocker::NotInWorld;
    }
}

const char* DescribeBlocker(Blocker blocker) {
    switch (blocker) {
        case Blocker::None:
            return "";
        case Blocker::NoFileLoaded:
            return "Load a save file first";
        case Blocker::NotInWorld:
            return "Only from the overworld (not in battle, the pause menu or a map change)";
        case Blocker::Busy:
            return "Wait for the current encounter or conversation to end";
    }
    return "Can't jump now";
}

std::string FormationLabel(const std::vector<std::string>& actorNames) {
    if (actorNames.empty()) {
        return "(empty)";
    }
    std::vector<std::pair<std::string, int>> counts;
    for (const std::string& name : actorNames) {
        const std::string shown = name.empty() ? "?" : name;
        bool counted = false;
        for (auto& entry : counts) {
            if (entry.first == shown) {
                entry.second++;
                counted = true;
                break;
            }
        }
        if (!counted) {
            counts.emplace_back(shown, 1);
        }
    }
    std::string label;
    for (const auto& [name, count] : counts) {
        if (!label.empty()) {
            label += ", ";
        }
        label += name;
        if (count > 1) {
            label += " x" + std::to_string(count);
        }
    }
    return label;
}

std::string DescribeTarget(const Target& target, const Catalog& catalog) {
    if (CheckTarget(target, catalog) != TargetError::None) {
        return "?";
    }
    if (target.kind == Kind::Map) {
        std::string text = catalog.areas[target.area].maps[target.map].name + " entry " + std::to_string(target.entry);
        if (target.storyProgress) {
            text += ", story " + std::to_string(*target.storyProgress);
        }
        return text;
    }
    const BattleAreaInfo& area = catalog.battleAreas[target.battleArea];
    std::string text = area.name + " #" + std::to_string(target.formation) + " " + area.formations[target.formation];
    if (target.stage >= 0) {
        text += ", stage " + area.stages[target.stage];
    }
    return text;
}

std::string FormatTarget(const Target& target, const Catalog& catalog) {
    if (CheckTarget(target, catalog) != TargetError::None) {
        return "";
    }
    if (target.kind == Kind::Map) {
        std::string text =
            "map " + catalog.areas[target.area].maps[target.map].name + " " + std::to_string(target.entry);
        if (target.storyProgress) {
            text += " story " + std::to_string(*target.storyProgress);
        }
        return text;
    }
    return "battle " + catalog.battleAreas[target.battleArea].name + " " + std::to_string(target.formation) + " "
        + std::to_string(target.stage);
}

std::optional<Target> ParseTarget(std::string_view text, const Catalog& catalog) {
    const std::vector<std::string_view> words = SplitWords(text);
    if (words.empty()) {
        return std::nullopt;
    }
    std::optional<Target> target;
    if (words[0] == "map") {
        target = ParseMap(words, catalog);
    } else if (words[0] == "battle") {
        target = ParseBattle(words, catalog);
    }
    if (!target || CheckTarget(*target, catalog) != TargetError::None) {
        return std::nullopt;
    }
    return target;
}

uint32_t Channel::Post(const Target& target) {
    std::lock_guard lock(mMutex);
    const uint32_t ticket = mNextTicket++;
    if (mNextTicket == 0) {
        mNextTicket = 1;
    }
    mPending = Job { ticket, target };
    return ticket;
}

bool Channel::HasPending() const {
    std::lock_guard lock(mMutex);
    return mPending.has_value();
}

Report Channel::LastReport() const {
    std::lock_guard lock(mMutex);
    return mReport;
}

std::optional<Job> Channel::Take() {
    std::lock_guard lock(mMutex);
    std::optional<Job> job = std::move(mPending);
    mPending.reset();
    return job;
}

void Channel::Finish(uint32_t ticket, bool started, std::string message) {
    std::lock_guard lock(mMutex);
    mReport = Report { ticket, started, std::move(message) };
}

} // namespace Paperboat::Jump
