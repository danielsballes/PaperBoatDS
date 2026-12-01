#include "DebugOverlay.h"

#include "cvar_prefixes.h"
#include "port/DevTools/GameTrace.h"
#include "port/Engine.h"

#include <SDL2/SDL.h>
#include <imgui.h>
#include <libultraship/bridge/audiobridge.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace {

constexpr const char* kEnabledCVar = CVAR_DEVELOPER_TOOLS("DebugOverlay");

// Everything is aggregated over one second, so the numbers are readable and a
// single slow frame still shows up in the max.
struct Window {
    double start = 0.0;
    uint32_t frames = 0;
    float maxFrameMs = 0.0f;
    uint64_t gameFramesAtStart = 0;
    int32_t minAudioQueue = INT32_MAX;
};

struct Shown {
    float fps = 0.0f;
    float avgFrameMs = 0.0f;
    float maxFrameMs = 0.0f;
    float gameHz = 0.0f;
    int32_t minAudioQueue = 0;
    uint64_t logBytes = 0;
};

Window sWindow;
Shown sShown;
double sLastLogCheck = -1e9;

constexpr ImU32 kOk = IM_COL32(170, 255, 170, 255);
constexpr ImU32 kWarn = IM_COL32(255, 210, 90, 255);
constexpr ImU32 kInfo = IM_COL32(235, 235, 235, 255);

void Aggregate(double now, const ImGuiIO& io, const GameTraceStats& stats, int32_t audioQueue) {
    if (sWindow.frames == 0) {
        sWindow.start = now;
        sWindow.gameFramesAtStart = stats.gameFrames;
    }
    sWindow.frames++;
    sWindow.maxFrameMs = std::max(sWindow.maxFrameMs, io.DeltaTime * 1000.0f);
    sWindow.minAudioQueue = std::min(sWindow.minAudioQueue, audioQueue);

    const double elapsed = now - sWindow.start;
    if (elapsed >= 1.0) {
        sShown.fps = static_cast<float>(sWindow.frames / elapsed);
        sShown.avgFrameMs = static_cast<float>(elapsed * 1000.0 / sWindow.frames);
        sShown.maxFrameMs = sWindow.maxFrameMs;
        sShown.gameHz = static_cast<float>((stats.gameFrames - sWindow.gameFramesAtStart) / elapsed);
        sShown.minAudioQueue = sWindow.minAudioQueue;
        sWindow = Window {};
    }

    // Cheap, but no need to stat a file every frame.
    if (now - sLastLogCheck >= 2.0) {
        sLastLogCheck = now;
        std::error_code ec;
        const auto size =
            std::filesystem::file_size(Ship::Context::GetPathRelativeToAppDirectory("logs/Paperboat.log"), ec);
        sShown.logBytes = ec ? 0 : static_cast<uint64_t>(size);
    }
}

} // namespace

namespace PaperboatGui {

void DebugOverlay::InitElement() {
    CVarRegisterInteger(kEnabledCVar, 1);
}

void DebugOverlay::Draw() {
    if (CVarGetInteger(kEnabledCVar, 1) == 0) {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    GameTraceStats stats {};
    GameTrace_GetStats(&stats);
    const int32_t audioQueue = AudioPlayerBuffered();
    const int32_t audioTarget = AudioPlayerGetDesiredBuffered();
    const uint32_t targetFps = GameEngine::GetInterpolationFPS();
    Aggregate(ImGui::GetTime(), io, stats, audioQueue);

    const char* audioDriver = SDL_GetCurrentAudioDriver();
    struct Line {
        char text[128];
        ImU32 color;
    } lines[5];

    std::snprintf(
        lines[0].text, sizeof(lines[0].text), "FPS %.1f / %u   frame %.1f ms (max %.1f)", sShown.fps, targetFps,
        sShown.avgFrameMs, sShown.maxFrameMs
    );
    lines[0].color = sShown.fps >= targetFps * 0.95f ? kOk : kWarn;

    // The game's logic runs at 30 Hz; interpolation only adds rendered frames.
    std::snprintf(lines[1].text, sizeof(lines[1].text), "Game logic %.1f Hz", sShown.gameHz);
    lines[1].color = sShown.gameHz >= 29.0f ? kOk : kWarn;

    std::snprintf(
        lines[2].text, sizeof(lines[2].text), "Audio %s   queue %d / %d (min %d)",
        audioDriver != nullptr ? audioDriver : "none", audioQueue, audioTarget, sShown.minAudioQueue
    );
    lines[2].color = (audioDriver != nullptr && sShown.minAudioQueue > 0) ? kOk : kWarn;

    std::snprintf(
        lines[3].text, sizeof(lines[3].text), "%.0fx%.0f   game mode %d   battle %d/%d", io.DisplaySize.x,
        io.DisplaySize.y, stats.gameMode, stats.battleState, stats.battleSubState
    );
    lines[3].color = kInfo;

    std::snprintf(
        lines[4].text, sizeof(lines[4].text), "Blocked scripts %u   tagged ptrs %u   log %.0f KB", stats.blockedReports,
        stats.taggedValues, sShown.logBytes / 1024.0
    );
    lines[4].color = (stats.blockedReports == 0 && stats.taggedValues == 0) ? kInfo : kWarn;

    // Top centre: the touch overlay owns the corners.
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    ImFont* font = ImGui::GetFont();
    const float fontSize = std::max(14.0f, io.DisplaySize.y * 0.022f);
    const float pad = fontSize * 0.35f;
    float width = 0.0f;
    for (const auto& line : lines) {
        width = std::max(width, font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, line.text).x);
    }
    const float height = fontSize * 5.0f;
    const ImVec2 origin((io.DisplaySize.x - width) * 0.5f, pad);

    drawList->AddRectFilled(
        ImVec2(origin.x - pad, origin.y - pad * 0.5f), ImVec2(origin.x + width + pad, origin.y + height + pad * 0.5f),
        IM_COL32(0, 0, 0, 150), pad
    );
    for (int i = 0; i < 5; i++) {
        drawList->AddText(font, fontSize, ImVec2(origin.x, origin.y + fontSize * i), lines[i].color, lines[i].text);
    }
}

} // namespace PaperboatGui
