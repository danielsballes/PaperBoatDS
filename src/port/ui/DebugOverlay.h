#pragma once

#include <libultraship/libultraship.h>

namespace PaperboatGui {

// Always-on-top diagnostics: render rate and frame times, the game's logic rate,
// the audio backend and queue, where the game is (mode, battle state), the
// GameTrace warning counters and the size of Paperboat.log. Shown by default for
// now; gDeveloperTools.DebugOverlay = 0 hides it until the app gets its settings.
class DebugOverlay final : public Ship::GuiWindow {
  public:
    using GuiWindow::GuiWindow;

    void Draw() override;
    void InitElement() override;
    void DrawElement() override {};
    void UpdateElement() override {};
};

} // namespace PaperboatGui
