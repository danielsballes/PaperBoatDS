#include "JumpWindow.h"

#include "port/DevTools/DebugJump.h"
#include "port/ui/UIWidgets.hpp"
#include "port/ui/cvar_prefixes.h"

#include <imgui.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include <algorithm>
#include <cfloat>
#include <functional>
#include <string>
#include <vector>

namespace Jump = Paperboat::Jump;
namespace DebugJump = Paperboat::DebugJump;

namespace {

// What the window has selected. Starts from the last jump, if any.
struct Selection {
    bool initialized = false;
    Jump::Target map;
    Jump::Target battle;
    bool setStory = false;
    int32_t story = 0;
    uint32_t ticket = 0; // the last jump this window posted
};

Selection sSel;

void InitSelection() {
    sSel.initialized = true;
    sSel.map.kind = Jump::Kind::Map;
    sSel.battle.kind = Jump::Kind::Battle;
    if (const std::optional<Jump::Target> last = DebugJump::LastJump()) {
        if (last->kind == Jump::Kind::Map) {
            sSel.map = *last;
            sSel.setStory = last->storyProgress.has_value();
            sSel.story = last->storyProgress.value_or(0);
        } else {
            sSel.battle = *last;
        }
    }
}

std::vector<std::string> Labels(size_t count, const std::function<std::string(size_t)>& label) {
    std::vector<std::string> labels;
    labels.reserve(count);
    for (size_t i = 0; i < count; i++) {
        labels.push_back(label(i));
    }
    return labels;
}

// The window is meant for a finger on a handheld as much as for a mouse: sizes
// grow with the screen (about 1.6x on a 1080-line screen), on top of the menu's own
// ImGui scale setting, and never shrink below the default.
float TouchScale() {
    const ImGuiIO& io = ImGui::GetIO();
    const float shortSide = std::min(io.DisplaySize.x, io.DisplaySize.y);
    const float wanted = std::clamp(shortSide / 680.0f, 1.0f, 3.0f);
    return std::max(1.0f, wanted / std::max(io.FontGlobalScale, 0.01f));
}

// A full-width combo whose popup list is as large as the window: popups are
// separate ImGui windows and don't inherit SetWindowFontScale.
bool Combo(const char* label, int32_t* value, const std::vector<std::string>& items) {
    if (items.empty()) {
        ImGui::TextDisabled("%s: none", label);
        return false;
    }
    *value = std::clamp<int32_t>(*value, 0, static_cast<int32_t>(items.size()) - 1);
    const float scale = TouchScale();
    bool changed = false;

    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::PushID(label);
    if (ImGui::BeginCombo("##combo", items[*value].c_str(), ImGuiComboFlags_HeightLarge)) {
        ImGui::SetWindowFontScale(scale);
        for (int32_t i = 0; i < static_cast<int32_t>(items.size()); i++) {
            const bool selected = i == *value;
            if (ImGui::Selectable(items[i].c_str(), selected, 0, ImVec2(0.0f, ImGui::GetFrameHeight()))) {
                *value = i;
                changed = true;
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
    return changed;
}

const char* ModeName(int32_t mode) {
    switch (mode) {
        case Jump::GameMode::kWorld:
            return "overworld";
        case Jump::GameMode::kBattle:
            return "battle";
        case Jump::GameMode::kPause:
            return "pause menu";
        case Jump::GameMode::kChangeMap:
            return "changing map";
        case Jump::GameMode::kTitleScreen:
            return "title screen";
        case Jump::GameMode::kFileSelect:
            return "file select";
        default:
            return "busy";
    }
}

void DrawWhereWeAre(const Jump::Catalog& catalog, const DebugJump::Snapshot& now) {
    std::string where = ModeName(now.state.gameMode);
    if (now.area >= 0 && static_cast<size_t>(now.area) < catalog.areas.size() && now.map >= 0
        && static_cast<size_t>(now.map) < catalog.areas[now.area].maps.size()
        && Jump::CheckGameState(now.state) != Jump::Blocker::NoFileLoaded)
    {
        where += " - " + catalog.areas[now.area].maps[now.map].name + " entry " + std::to_string(now.entry) + ", story "
            + std::to_string(now.storyProgress);
    }
    ImGui::Text("Now: %s", where.c_str());
}

bool JumpButton(const char* label, const Jump::Target& target, Jump::Blocker blocker) {
    const Jump::TargetError error = Jump::CheckTarget(target, DebugJump::GetCatalog());
    const char* why =
        error != Jump::TargetError::None ? Jump::DescribeTargetError(error) : Jump::DescribeBlocker(blocker);
    const bool disabled = error != Jump::TargetError::None || blocker != Jump::Blocker::None;
    ImGui::BeginDisabled(disabled);
    const float scale = TouchScale();
    const bool pressed = UIWidgets::Button(
        label, UIWidgets::ButtonOptions().Color(UIWidgets::Colors::Green).Padding(ImVec2(10.0f * scale, 10.0f * scale))
    );
    ImGui::EndDisabled();
    if (disabled && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", why);
    }
    if (disabled) {
        ImGui::TextDisabled("%s", why);
    }
    return pressed && !disabled;
}

void DrawMapSection(const Jump::Catalog& catalog, Jump::Blocker blocker) {
    ImGui::SeparatorText("Warp to a map");
    if (catalog.areas.empty()) {
        return;
    }
    Jump::Target& t = sSel.map;
    if (Combo("Area", &t.area, Labels(catalog.areas.size(), [&](size_t i) { return catalog.areas[i].name; }))) {
        t.map = 0;
        t.entry = 0;
    }
    const auto& maps = catalog.areas[t.area].maps;
    if (Combo("Map", &t.map, Labels(maps.size(), [&](size_t i) { return maps[i].name; }))) {
        t.entry = 0;
    }
    if (!maps.empty()) {
        const int32_t entries = std::max<int32_t>(maps[t.map].entryCount, 0);
        Combo("Entry", &t.entry, Labels(entries, [](size_t i) { return "Entry " + std::to_string(i); }));
    }

    ImGui::Checkbox("Set story progress first", &sSel.setStory);
    if (sSel.setStory) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(160.0f * TouchScale());
        ImGui::InputInt("##story", &sSel.story);
        sSel.story = std::clamp(sSel.story, Jump::kMinStoryProgress, Jump::kMaxStoryProgress);
    }
    t.storyProgress = sSel.setStory ? std::optional<int32_t>(sSel.story) : std::nullopt;

    if (JumpButton("Go to map", t, blocker)) {
        sSel.ticket = DebugJump::Request(t);
    }
}

void DrawBattleSection(const Jump::Catalog& catalog, Jump::Blocker blocker) {
    ImGui::SeparatorText("Start a battle");
    if (catalog.battleAreas.empty()) {
        return;
    }
    Jump::Target& t = sSel.battle;
    if (Combo(
            "Battle area", &t.battleArea,
            Labels(catalog.battleAreas.size(), [&](size_t i) { return catalog.battleAreas[i].name; })
        ))
    {
        t.formation = 0;
        t.stage = -1;
    }
    const Jump::BattleAreaInfo& area = catalog.battleAreas[t.battleArea];
    Combo("Formation", &t.formation, Labels(area.formations.size(), [&](size_t i) {
              return "#" + std::to_string(i) + " " + area.formations[i];
          }));

    // Index 0 is "its own stage" (-1).
    int32_t stageChoice = t.stage + 1;
    Combo("Stage", &stageChoice, Labels(area.stages.size() + 1, [&](size_t i) {
              return i == 0 ? std::string("Formation's own") : area.stages[i - 1];
          }));
    t.stage = stageChoice - 1;

    if (JumpButton("Start battle", t, blocker)) {
        sSel.ticket = DebugJump::Request(t);
    }
}

void DrawQuickSection(const Jump::Catalog& catalog, Jump::Blocker blocker) {
    ImGui::SeparatorText("Repeat");
    const std::optional<Jump::Target> last = DebugJump::LastJump();
    if (!last) {
        ImGui::TextDisabled("No jump yet");
    } else {
        ImGui::Text("Last: %s", Jump::DescribeTarget(*last, catalog).c_str());
        if (JumpButton("Repeat last jump", *last, blocker)) {
            sSel.ticket = DebugJump::Request(*last);
        }
    }
    bool onScreen = CVarGetInteger(CVAR_JUMP_BUTTON, 0) != 0;
    if (ImGui::Checkbox("On-screen button", &onScreen)) {
        CVarSetInteger(CVAR_JUMP_BUTTON, onScreen ? 1 : 0);
        CVarSave();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Shows a button under the touch menu button that repeats the last jump.");
    }

    const Jump::Report report = DebugJump::LastReport();
    if (DebugJump::HasPending()) {
        ImGui::TextDisabled("Jumping...");
    } else if (report.ticket != 0 && report.ticket == sSel.ticket) {
        ImGui::TextColored(
            report.started ? ImVec4(0.6f, 1.0f, 0.6f, 1.0f) : ImVec4(1.0f, 0.8f, 0.35f, 1.0f), "%s",
            report.message.c_str()
        );
    }
}

} // namespace

void JumpWindow::InitElement() {
    CVarRegisterInteger(CVAR_JUMP_BUTTON, 0);
}

void JumpWindow::DrawElement() {
    if (!sSel.initialized) {
        InitSelection();
    }
    const Jump::Catalog& catalog = DebugJump::GetCatalog();
    const DebugJump::Snapshot now = DebugJump::GetSnapshot();
    const Jump::Blocker blocker = Jump::CheckGameState(now.state);

    const float scale = TouchScale();
    ImGui::SetWindowFontScale(scale);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f * scale, 8.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * scale, 8.0f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 16.0f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 16.0f * scale);

    DrawWhereWeAre(catalog, now);
    DrawMapSection(catalog, blocker);
    DrawBattleSection(catalog, blocker);
    DrawQuickSection(catalog, blocker);

    ImGui::PopStyleVar(4);
    ImGui::SetWindowFontScale(1.0f);
}

void JumpButtonOverlay::Draw() {
    if (CVarGetInteger(CVAR_JUMP_BUTTON, 0) == 0) {
        return;
    }
    const std::optional<Jump::Target> last = DebugJump::LastJump();
    if (!last) {
        return;
    }
    const DebugJump::Snapshot now = DebugJump::GetSnapshot();
    const bool ready = Jump::CheckGameState(now.state) == Jump::Blocker::None && !DebugJump::HasPending();

    // Under the touch overlay's menu button (2u, 1.8u), and above 25% of the screen
    // height so a tap never anchors the touch stick.
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float u = std::min(display.x, display.y) * 0.055f;
    ImGui::SetNextWindowPos(ImVec2(1.0f * u, 3.3f * u), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.0f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav
        | ImGuiWindowFlags_NoMove;
    if (ImGui::Begin("##JumpButton", nullptr, kFlags)) {
        const std::string label = "Jump: " + Jump::DescribeTarget(*last, DebugJump::GetCatalog());
        ImGui::SetWindowFontScale(TouchScale());
        ImGui::BeginDisabled(!ready);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.35f * u, 0.25f * u));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.08f, 0.08f, 0.10f, 0.65f));
        if (ImGui::Button(label.c_str())) {
            DebugJump::Request(*last);
        }
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::EndDisabled();
    }
    ImGui::End();
}
