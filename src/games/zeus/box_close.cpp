// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57):
// - modal_dialog_run 0x5a0980 (__cdecl(title, text, buttons), plain ret): game_screen is 0x54 while its own message
//   loop runs. The loop ends when a button was pressed or when GetMessage returns 0 (0x5a09cd..0x5a09d5, answer -1 or 0; it leaves no trace of the WM_QUIT).
//   With the quit flag at 1 it posts WM_CLOSE itself (0x5a0a20..0x5a0a3c).
// - game_wndproc on screen 0x54 passes everything but a list of messages to DefWindowProc (0x5c4ad6..0x5c4b4e);
//   WM_CLOSE and WM_DESTROY (whose own case, 0x5c4ce3, calls PostQuitMessage) are not in the list.
// - Callers that take every answer but 7 (No) as Yes: 0x401a54 (a file overwritten), 0x426906, 0x42a981, 0x511959.
// - The main loop sends WM_CLOSE when the quit flag 0xf1389d is 1 (0x5c3c59..0x5c3c77).
#include "games/zeus/box_close.h"

#include "core/display/virtual_display.h"
#include "core/log.h"
#include "core/ui/box_close.h"
#include "games/zeus/site.h"

namespace zeus::box_close {
namespace {

const Site kBox{"modal_dialog_run", 0x5a0980, {0x83, 0xec, 0x20, 0x53, 0x33, 0xc0, 0xa0, 0xdd}};
core::ui::box_close::Box_fn o_Box = nullptr;
const Var<char> kQuit{0xf1389d}; // quit_request
const Var<int> kButtons{0x10df2f0}; // modal_dialog_buttons: written by the box's drawing

const core::ui::box_close::Game kGame{[] { *kQuit = 1; }, [] { *kButtons = 0; }};

int __cdecl Box_detour(const char *title, const char *text, int buttons)
{
    return core::ui::box_close::Run(kGame, Original(o_Box, kBox), title, text, buttons);
}

} // namespace

bool Attach()
{
    if (!Matches(kBox) || !Install(kBox, &Box_detour, o_Box)) {
        core_log("close: %s at 0x%lx does not match or could not be hooked: closing the window while a message box is "
                 "open leaves the program running, as in the original game", kBox.name,
                 static_cast<unsigned long>(kBox.address));
        return false;
    }
    core::display::SetCloseHandler(&core::ui::box_close::OnClose);
    return true;
}

} // namespace zeus::box_close
