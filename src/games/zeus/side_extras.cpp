#include "games/zeus/side_extras.h"

#include "core/diag/guard.h"
#include "core/ui/side_extras.h"
#include "games/zeus/keys.h"
#include "games/zeus/options_original.h"
#include "games/zeus/painter.h"
#include "games/zeus/resolution.h"
#include "games/zeus/side_info.h"
#include "games/zeus/side_panel.h"
#include "games/zeus/sidebar_space.h"

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57):
// - The P key in game_wndproc (0x5c568f..0x5c56c1): on screen 1, 0x48 or 0x20 and with editor_mode 0 it flips sim_paused
//   0xf2a768 (a byte: test al, al; sete) and calls centered_slots_reset 0x5233a0 (__cdecl, no arguments, ret).
// - The game speed: game_speed_step 0x402430 (games/zeus/options_original).
// - screen_clip_reset 0x59fcf0 writes 0xf139b0, b4, b8 and bc; text_draw leaves its line height at 0xf13960. Both are put
//   back after drawing, so the rest of the sidebar's drawing goes on as without us.
// - The left button's state of this frame: 0xf2a707 pressed, 0xf2a708 let go, 0xf2a704 held (input_update_mouse).
namespace zeus::side_extras {
namespace {

namespace se = core::ui::side_extras;

const Site kSlotsReset{"centered_slots_reset", 0x5233a0, {0xa1, 0xb4, 0xa6, 0xf2, 0x00, 0x56, 0x05, 0x4c}};
using Void_fn = void(__cdecl *)();

const Var<unsigned char> kGameScreen{0xf2a6dd};
const Var<unsigned char> kScreenRedraw{0xf2a6ce};
const Var<int> kEditorMode{0x665e2c};
const Var<unsigned char> kPaused{0xf2a768};
const Var<unsigned char *> kDrawBuffer{0xf9c100};
const Var<int> kPitch{0xf2a698}, kDdWidth{0xf2a6a0}, kDdHeight{0xf2a69c};
const Var<int> kMouseX{0xf2a738}, kMouseY{0xf2a734};
const Var<unsigned char> kMousePressed{0xf2a707}, kMouseReleased{0xf2a708}, kMouseHeld{0xf2a704};
const Var<int> kClip[] = {{0xf139b0}, {0xf139b4}, {0xf139b8}, {0xf139bc}};
const Var<int> kLineHeight{0xf13960};
const Var<int> kNoSidebar{0x10dff60}; // not 0: the city without its sidebar
constexpr int kScreenCity = 1;
constexpr int kTextSpeedGroup = 45, kTextSpeed = 2; // Zeus_Text.eng: "Game speed"

core::diag::Feature g_feature{"side panel extras (games/zeus/side_extras)"};
core::diag::Feature g_rowsFeature{"side panel rows (games/zeus/side_info)"};

bool ShownNow()
{
    return *kEditorMode == 0;
}

bool City()
{
    return *kGameScreen == kScreenCity && *kNoSidebar == 0;
}

bool Canvas(se::Canvas *out)
{
    out->px = reinterpret_cast<unsigned short *>(*kDrawBuffer);
    out->pitch = *kPitch / 2;
    out->w = *kDdWidth;
    out->h = *kDdHeight;
    return out->px != nullptr && out->pitch > 0;
}

se::Mouse Mouse()
{
    return se::Mouse{*kMouseX, *kMouseY, *kMousePressed != 0, *kMouseReleased != 0, *kMouseHeld != 0};
}

int Paused()
{
    return *kPaused;
}

void TogglePause() // as the P key
{
    *kPaused = *kPaused == 0 ? 1 : 0;
    Function<Void_fn>(kSlotsReset)();
}

std::string SpeedLabel()
{
    const char *s = zeus::keys::GameText(kTextSpeedGroup, kTextSpeed);
    return s ? s : "";
}

core::options::Painter &Begin(core::diag::Restore &keep)
{
    for (const Var<int> &v : kClip) {
        keep.Save(v.ptr());
    }
    keep.Save(kLineHeight.ptr());
    return zeus::painter::OnScreen();
}

void Redraw()
{
    *kScreenRedraw = 1;
}

// The information panel's small letters set close, as on the rest of the side panel; the rows in the same letters (they are
// drawn 3 higher than the top of their row, and so are the lines between them). The inset panel is there already
// (games/zeus/resolution, games/zeus/side_panel).
const se::Game kGame("zeus", g_feature, se::Look(se::Pads(10, 10, 8, 8, 8, 8), -3, 14, 5, 5, 0, 32), &ShownNow, &City,
                     &Canvas, nullptr, &Mouse, &zeus::options_original::GameSpeed, &zeus::options_original::SetGameSpeed,
                     &Paused, &TogglePause, &SpeedLabel, &Begin, &Redraw, g_rowsFeature,
                     core::ui::side_rows::Look(13, 13, 13, -3, -3, 8), &zeus::side_info::Read);

const zeus::side_panel::Extras kExtras{&se::EveryDraw, &se::Input};

void AfterSidebar(const RECT &panel, bool controls)
{
    se::SpaceDrawn(se::Box{static_cast<int>(panel.left), static_cast<int>(panel.top),
                           static_cast<int>(panel.right - panel.left), static_cast<int>(panel.bottom - panel.top)},
                   controls);
}

void Connect()
{
    zeus::sidebar_space::SetPanelWanted(&se::On);
    zeus::side_panel::SetExtras(&kExtras);
    zeus::resolution::SetAfterSidebar(&AfterSidebar);
}

} // namespace

// Without our resolutions nothing fills the space and nobody tells us of it: nothing is shown, and nothing is asked for.
void Attach(bool resolution, bool sidePanel, bool painter)
{
    const char *why = !resolution            ? "our resolutions are not"
                      : !sidePanel           ? "the side panel is not"
                      : !painter             ? "the painter is not"
                      : !Matches(kSlotsReset) ? "centered_slots_reset does not match the known Zeus.exe"
                                              : nullptr;
    se::Attach(kGame, why == nullptr, why);
    if (!why) {
        Connect();
    }
}

void AttachForTest()
{
    se::Attach(kGame, true, nullptr);
    Connect();
}

} // namespace zeus::side_extras
