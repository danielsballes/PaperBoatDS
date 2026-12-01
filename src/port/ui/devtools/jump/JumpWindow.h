#pragma once

#include <libultraship/libultraship.h>

#define CVAR_JUMP_BUTTON CVAR_DEVELOPER_TOOLS("Jump.OnScreenButton")

// Dev Tools > Jump: warp to any map entrance (optionally setting the story
// progress first) or start any battle formation, to reach a scene fast when
// checking assets or reproducing a bug. See port/DevTools/DebugJump.h.
class JumpWindow final : public Ship::GuiWindow {
public:
    using GuiWindow::GuiWindow;

    void InitElement() override;
    void DrawElement() override;
    void UpdateElement() override { };
};

// Optional on-screen button that repeats the last jump with one tap, for bugs
// that need many attempts. Shown when CVAR_JUMP_BUTTON is on and a jump exists.
class JumpButtonOverlay final : public Ship::GuiWindow {
public:
    using GuiWindow::GuiWindow;

    void Draw() override;
    void InitElement() override { };
    void DrawElement() override { };
    void UpdateElement() override { };
};
