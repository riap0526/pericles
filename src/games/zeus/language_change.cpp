// See language_change.h.
#include "games/zeus/language_change.h"

#include "core/lang/originals.h"
#include "core/log.h"
#include "core/options/options_host.h"
#include "core/options/save_host.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/language.h"
#include "games/zeus/notice.h"
#include "games/zeus/options_entry.h"
#include "games/zeus/site.h"
#include "games/zeus/text_layout.h"

namespace zeus::language_change {
namespace {

// No arguments, ret: the width of each text group's drop-down. The game calls it once, at the start.
const Site kMenuWidths{"menu_popup_widths_init", 0x5127c0, {0x56, 0x57, 0x33, 0xff, 0xbe, 0x50, 0xd9, 0xf9}};
// No arguments, ret: the width of the build submenus, from the longest name of a building, and with it the right edge of
// each line's button. The game calls it once, when it first asks where a part of the screen is (0x512780).
const Site kBuildWidth{"build_submenu_width_init", 0x5127f0, {0x6a, 0x1c, 0xe8, 0x89, 0x00, 0x00, 0x00, 0x8b}};
bool g_widthsKnown = true, g_buildWidthKnown = true; // they are the functions we know

// In the function of a click on the list of names a player can take (0x409920): the call of lang_text_select 0x508060,
// after which the text at 0xf13a60 is copied into the player's name.
const Site kClickedName{"the call for a name taken from the list", 0x40992d, {0xe8, 0x2e, 0xe7, 0x0f, 0x00, 0x8b, 0x3d, 0x60}};
constexpr DWORD kSelectedText = 0xf13a60;

const Var<unsigned char> kGameScreen{0xf2a6dd};
const Var<char> kRedraw{0xf2a6ce}; // screen_redraw
// A question of the game (modal_dialog_run keeps its texts while it is open) and its message and help window (lines and
// scrolling are counted for the text it was opened with).
constexpr unsigned char kQuestion = 0x54, kMessage = 0x05;

bool Ready()
{
    const unsigned char screen = *kGameScreen;
    return screen != kQuestion && screen != kMessage && !core::options::options_host::WindowOpen() &&
           !core::options::save_host::IsOpen();
}

void Rebuilt()
{
    using Void_fn = void(__cdecl *)();
    *kRedraw = 1; // first: also when something below fails
    text_layout::Apply();
    if (g_widthsKnown) {
        Function<Void_fn>(kMenuWidths)();
    }
    if (g_buildWidthKnown) {
        Function<Void_fn>(kBuildWidth)();
    }
    options_entry::TextsChanged();
    notice::CloseBoxes();
    game_menu::TextsChanged();
}

// lang_load 0x50ada0 reads the text file's start (0x1c bytes) and index (0x1f40) into one place, the messages' index
// (0x13898) into another, and the texts into two buffers it allocates.
const core::lang::change::Game kGame{language::Files(), "Zeus_Text.eng", "Zeus_MM.eng", "Model\\Zeus eventmsg.txt",
                                     core::lang::change::Memory(0xf29f64, 0xf29f68, 0xf27f30, 0xf13c98, 0x916bc0, 0x5fbc38),
                                     language::Names(), &Ready, &Rebuilt};

} // namespace

void Attach()
{
    g_widthsKnown = Matches(kMenuWidths);
    if (!g_widthsKnown) {
        core_log("language: %s at 0x%lx does not match; the menus keep their widths when the language changes",
                 kMenuWidths.name, static_cast<unsigned long>(kMenuWidths.address));
    }
    g_buildWidthKnown = Matches(kBuildWidth);
    if (!g_buildWidthKnown) {
        core_log("language: %s at 0x%lx does not match; the build submenus keep their width when the language changes",
                 kBuildWidth.name, static_cast<unsigned long>(kBuildWidth.address));
    }
    core::lang::change::Attach(kGame);
    core::lang::originals::AttachName(kClickedName, kSelectedText);
}

const core::lang::change::Game &TheGame()
{
    return kGame;
}

} // namespace zeus::language_change
