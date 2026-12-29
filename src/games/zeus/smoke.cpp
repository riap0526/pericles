#include "games/zeus/smoke.h"

#include "core/capture/city_picture.h"
#include "core/display/virtual_display.h"
#include "core/lang/setting.h"
#include "core/log.h"
#include "core/options/options_host.h"
#include "core/options/save_host.h"
#include "core/scroll/zoom.h"
#include "core/ui/side_extras.h"
#include "core/settings/settings.h"
#include "core/ui/notice.h"
#include "games/zeus/display_options.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/message_list.h"
#include "games/zeus/options_original.h"
#include "games/zeus/save_svx.h"
#include "games/zeus/save_window.h"
#include "games/zeus/site.h"

#include <cstdio>
#include <cstring>

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57; Ghidra and
// the exe's bytes).
namespace zeus::smoke {
namespace {

// cheat_run: one argument [esp+4] (the table index), returns al, plain ret: __cdecl. 0..99: the cheat count
// 0xfeaef8 + 1, then the handler of entry n of the table chosen by 0x661510 (1 in the exe, only ever read:
// cheat_table 0x5d8730, entry 0 Ambrosia = cheat_ambrosia 0x42c560), called with no arguments; returns 1.
// Checked before the call: cheat_run's bytes after its first 8 (cmp eax, 100; jge; mov edx, [0xfeaef8]), the table
// choice, entry 0's handler and cheat_ambrosia's bytes (mov al, 1; mov [0xf2a6db], al; mov [0xf2a6da], al). Read
// through At (the offline test's copy of the game; its fake jumps from cheat_run's start).
const Site kCheatRun{"cheat_run", 0x42c5a0, {}};
constexpr BYTE kCheatRunBody[8] = {0x83, 0xf8, 0x64, 0x7d, 0x3d, 0x8b, 0x15, 0xf8}; // at 0x42c5a8
constexpr DWORD kCheatRunBodyAt = 0x42c5a8;
using CheatRun_fn = char(__cdecl *)(int);
const Var<char> kCheatTableChoice{0x661510};
constexpr DWORD kCheatTableHandler0 = 0x5d8734; // cheat_table entry 0's handler
constexpr DWORD kCheatAmbrosia = 0x42c560;
constexpr BYTE kAmbrosiaCode[8] = {0xb0, 0x01, 0xa2, 0xdb, 0xa6, 0xf2, 0x00, 0xa2};

// box_ok_esc, box_early_esc: Esc, once, from a timer that the box's own loop runs.
void CALLBACK EscTimer(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    core_log("smoke: Esc");
    core::display::SendKey(VK_ESCAPE);
}

bool Same(DWORD address, const BYTE (&expect)[8])
{
    return std::memcmp(At<BYTE>(address), expect, sizeof(expect)) == 0;
}

const Var<unsigned char> kGameScreen{0xf2a6dd};
const Var<int> kContinueGoverning{0xfeaf28};  // continue_governing_on: mission_check returns at once while set
const Var<char> kCheatWin{0xf2a6db};
const Var<int> kLoseReason{0xfeb160};          // -1: not lost (4 bytes: mov dword)
const Var<short> kLoseMessage{0xfeb054};       // objectives_check: 0xb91 (2 bytes: 66 c7 05 / 66 a3)
const Var<short> kLoseMessage2{0xfeb056};      // objectives_check: 0xb90 (2 bytes)
const Var<int> kDialogX{0xf2a6ac}, kDialogY{0xf2a6a8};
const Var<short> kMouseX{0xf2a70e}, kMouseY{0xf2a70c};
const Var<unsigned char> kMouseButtons{0xf2a70b};
const Var<char> kLeftReleased{0xf2a708}, kRightReleased{0xf2a6fc};
const Var<int> kEdgeScrolling{0xf2a6d0};
// game_main's loop runs frames only while app_active is nonzero and gfx_suspended is 0 (otherwise WaitMessage):
// app_active 0xf2ab04 (WM_ACTIVATEAPP's other branch writes 0), gfx_suspended 0xf2ab00 (minimized). Only read.
const Var<int> kAppActive{0xf2ab04}, kGfxSuspended{0xf2ab00};
constexpr int kCityScreen = 0x01;

bool InCity(const char *name, char *why, int size)
{
    if (*kGameScreen != kCityScreen) {
        std::snprintf(why, size, "%s: not on the city screen (screen 0x%02x)", name, *kGameScreen);
        return false;
    }
    if (*kContinueGoverning != 0) {
        std::snprintf(why, size, "%s: the city is governed on after a won mission (0xfeaf28 = %d): mission_check "
                                 "ignores wins and losses", name, *kContinueGoverning);
        return false;
    }
    return true;
}

bool Win(char *why, int size)
{
    if (!InCity("win", why, size)) {
        return false;
    }
    if (!Same(kCheatRunBodyAt, kCheatRunBody) || *kCheatTableChoice == 0 ||
        *At<DWORD>(kCheatTableHandler0) != kCheatAmbrosia || !Same(kCheatAmbrosia, kAmbrosiaCode)) {
        std::snprintf(why, size, "win: cheat_run or the cheat table is not as expected (not the tested exe?)");
        return false;
    }
    const char ok = Function<CheatRun_fn>(kCheatRun)(0);
    core_log("zeus: smoke: win: cheat_run(0) (Ambrosia) returned %d, cheat_win %d; mission_check takes it at the end "
             "of the month", static_cast<int>(ok), static_cast<int>(*kCheatWin));
    if (!ok || !*kCheatWin) {
        std::snprintf(why, size, "win: cheat_run(0) did not set cheat_win");
        return false;
    }
    return true;
}

bool Lose(char *why, int size)
{
    if (!InCity("lose", why, size)) {
        return false;
    }
    if (*kLoseReason >= 0) {
        std::snprintf(why, size, "lose: already lost (lose_reason 0x%x)", *kLoseReason);
        return false;
    }
    *kLoseReason = 0xb91;
    *kLoseMessage = 0xb91;
    *kLoseMessage2 = 0xb90;
    core_log("zeus: smoke: lose: lose_reason = 0xb91 (in debt too long), as objectives_check writes it; "
             "mission_check takes it on its next two monthly checks");
    return true;
}

// The main menu's two animated logos (screen_draw case 0 -> 0x420240 -> 0x5860f0 twice): 0x5860f0 calls
// anim_advance(picture, &frame, 0, 100), which moves the frame byte on when anim_due[10] is lit (both pictures have
// speed 10: every 200 ms of real time, counted from the first game frame), then draws it. So which frame a screenshot
// shows depends on the milliseconds since the start, and a shot taken about 200 ms in lands on the boundary. Checked
// before writing: 0x5860f0's two "mov eax, <frame byte>" (b8 48 a4 ff 00 74 05 b8 at 0x586102) and
// anim_timers_update's clearing code (anim_due_clear_code).
constexpr DWORD kLogoFrameCodeAt = 0x586102;
constexpr BYTE kLogoFrameCode[8] = {0xb8, 0x48, 0xa4, 0xff, 0x00, 0x74, 0x05, 0xb8};
constexpr DWORD kAnimDueClearAt = 0x413339;
constexpr BYTE kAnimDueClear[8] = {0xbf, 0xec, 0x68, 0x66, 0x00, 0x8b, 0x35, 0xf4};
const Var<unsigned char> kLogoFrameLeft{0xffa448};  // picture 0x6a8b, 4 frames
const Var<unsigned char> kLogoFrameRight{0xffa449}; // picture 0x6a8a, 3 frames
constexpr DWORD kAnimTimer = 0x666820;              // anim_timer: 51 dwords, when each timer last fired (ms)
const Var<int> kFrameTime{0xf9c0f4};                // timeGetTime at the start of this game frame
constexpr int kAnimTimers = 51;
// The frames the baseline pictures show: the ones both logos have before their first 200 ms boundary on the menu
// (frame 0; the next frame, 1 and 1, differs from the baseline in 2379 pixels).
constexpr unsigned char kBaselineLeft = 0, kBaselineRight = 0;
// The timers are set this far ahead: anim_timers_update lights timer i only when frame_time >= timer + i * 20 (a
// signed compare), so none is lit again for that long.
constexpr int kHoldMs = 10 * 60 * 1000;

// menu_logos: the logos at the baseline's frames and every animation timer held, so the frames drawn after this one
// (and so any screenshot of them) are the same whatever the time.
bool MenuLogos(char *why, int size)
{
    if (*kGameScreen != 0x00) {
        std::snprintf(why, size, "menu_logos: not on the main menu (screen 0x%02x)", *kGameScreen);
        return false;
    }
    if (!Same(kLogoFrameCodeAt, kLogoFrameCode) || !Same(kAnimDueClearAt, kAnimDueClear)) {
        std::snprintf(why, size, "menu_logos: the logos' code or anim_timers_update is not as expected (not the tested "
                                 "exe?)");
        return false;
    }
    const int now = *kFrameTime;
    if (now > 0x7fffffff - 2 * kHoldMs) { // the signed compare would wrap: the timers could not be held
        std::snprintf(why, size, "menu_logos: frame_time %d too close to the signed limit to hold the timers", now);
        return false;
    }
    core_log("zeus: smoke: menu_logos: the logos were at frames %d and %d at frame_time %d; now %d and %d, the %d "
             "animation timers held for %d s",
             static_cast<int>(*kLogoFrameLeft), static_cast<int>(*kLogoFrameRight), now,
             static_cast<int>(kBaselineLeft), static_cast<int>(kBaselineRight), kAnimTimers, kHoldMs / 1000);
    *kLogoFrameLeft = kBaselineLeft;
    *kLogoFrameRight = kBaselineRight;
    int *timers = At<int>(kAnimTimer);
    for (int i = 0; i < kAnimTimers; ++i) {
        timers[i] = now + kHoldMs;
    }
    return true;
}

// The building preview (the colorblind mode's shots): the building tool as the sidebar sets it, with the cursor where the
// script's last click left it; nothing is built without a click.
const Var<int> kBuildTool{0x665dcc};
const struct {
    const char *name;
    int tool;
} kPreviews[] = {{"preview_small", 48}, {"preview_large", 82}, {"preview_none", 0}}; // 2 x 2 and 5 x 5 tiles

bool Preview(const char *name)
{
    for (const auto &p : kPreviews) {
        if (std::strcmp(name, p.name) == 0) {
            *kBuildTool = p.tool;
            return true;
        }
    }
    for (const char *value : {"on", "off"}) {
        if (std::strncmp(name, "colorblind_", 11) == 0 && std::strcmp(name + 11, value) == 0) {
            core::settings::Request(core::settings::Find("video", "colorblind_mode"), value, false); // not saved
            return true;
        }
    }
    return false;
}

// The window of a message or a help page, one after the other, to look at every text there is: message_window_open
// 0x4f2600 (number, 0 or 1, 0: not one of the list's), __cdecl, 3 arguments. The table: 1000 of 80 bytes, the text's place
// at 0xf13cfc (0x4f2d86 .. 0x4f2dad); 0: there is none. The screen it goes back to, 0xef8cb0, stays the first one's.
bool NextMessage(char *why, int size)
{
    static int next = 0;
    const auto text = [](int i) { return *At<int>(0xf13cfc + 80u * static_cast<DWORD>(i)); };
    while (next < 1000 && text(next) == 0) {
        ++next;
    }
    if (next >= 1000) {
        std::snprintf(why, size, "message_next: there are no more");
        return false;
    }
    int *const back = At<int>(0xef8cb0);
    const int before = *back;
    const bool open = *At<BYTE>(0xf2a6dd) == 5;
    reinterpret_cast<void(__cdecl *)(int, int, int)>(0x4f2600 + g_imageShift)(next, 0, 0);
    if (open) {
        *back = before;
    }
    core_log("zeus: smoke: message %d", next++);
    return true;
}

// The window of one building of each kind the city has, one kind after the other, to look at every window there is:
// info_window_open 0x5717d0, __cdecl without arguments, which takes the tile the cursor is on (0xda2f70, 0xda2f74; the map's
// first tile is [0xda2f80], a row is 228 tiles: 0x571802 .. 0x57185f), the building there (building_grid 0xd26e98) and its
// kind (0x92e668, 280 bytes a building: 0x57187a).
bool NextWindow(char *why, int size)
{
    static bool shown[0x200];
    constexpr DWORD kOpen = 0x5717d0;
    constexpr BYTE kOpenCode[8] = {0xa1, 0x2c, 0x5e, 0x66, 0x00, 0x53, 0x55, 0xbd};
    constexpr BYTE kInfoWindow = 9;
    BYTE *const screen = At<BYTE>(0xf2a6dd);
    if ((*screen != kCityScreen && *screen != kInfoWindow) || !Same(kOpen, kOpenCode)) {
        std::snprintf(why, size, "window_next: not on the city screen (screen 0x%02x), or not the tested exe", *screen);
        return false;
    }
    const int first = *At<int>(0xda2f80);
    for (int y = 0; y < 228; ++y) {
        for (int x = 0; x < 228; ++x) {
            const int tile = first + y * 228 + x;
            if (tile < 0 || tile >= 228 * 228) {
                continue;
            }
            const int building = At<short>(0xd26e98)[tile];
            const int kind = building > 0 ? *At<short>(0x92e668 + 280u * static_cast<DWORD>(building)) : 0;
            if (kind <= 0 || kind >= 0x200 || shown[kind]) {
                continue;
            }
            shown[kind] = true;
            *screen = kCityScreen; // what the window goes back to
            *At<int>(0xda2f70) = x;
            *At<int>(0xda2f74) = y;
            reinterpret_cast<int(__cdecl *)()>(kOpen + g_imageShift)();
            core_log("zeus: smoke: the window of building %d, kind 0x%x, at %d, %d", building, kind, x, y);
            return true;
        }
    }
    core_log("zeus: smoke: window_next: there are no more"); // the script goes on: how many there are depends on the city
    return true;
}

} // namespace

const char kActions[] =
    "win lose side_pause companies notice notice_long notice_bracket notice_red zoom_50 zoom_75 zoom_125 picture_city picture_minimap "
    "message_kinds message_list display_options menu_logos "
    "preview_small preview_large preview_none colorblind_on colorblind_off save_load save_save save_delete box_ok box_yes_no box_ok_esc box_early_esc "
    "save_export_check replay replay_menu options_next pause_menu language_next message_next window_next";

bool Action(const char *name, char *why, int size)
{
    if (Preview(name)) {
        return true;
    }
    // The notice tests: texts for the smoke test only, never shown otherwise.
    static const struct {
        const char *name, *text;
        bool red;
    } kNotices[] = {
        {"notice", "Pericles test notice.", false},
        {"notice_long", "Minimap screenshot saved in the shots folder.", false},
        {"notice_bracket", "Bracket test: [city] and [unclosed", false},
        {"notice_red", "Red test: Zeus shows it in the plain font.", true},
    };
    for (const auto &n : kNotices) {
        if (std::strcmp(name, n.name) == 0) {
            core::ui::notice::Post(n.text, n.red);
            return true;
        }
    }
    static const struct {
        const char *name;
        int percent;
    } kZooms[] = {{"zoom_50", 50}, {"zoom_75", 75}, {"zoom_125", 125}};
    for (const auto &z : kZooms) {
        if (std::strcmp(name, z.name) == 0) {
            core::ui::notice::Zoom(z.percent);
            return true;
        }
    }
    // city_picture: as the keys F10 and Shift+F10 (the picture is drawn at
    // a later city_render; the log and shots\ show the result, e.g. a colony's name in the file name).
    if (std::strcmp(name, "picture_city") == 0) {
        core::capture::city_picture::RequestCity();
        return true;
    }
    if (std::strcmp(name, "picture_minimap") == 0) {
        core::capture::city_picture::RequestMinimap();
        return true;
    }
    if (std::strcmp(name, "message_kinds") == 0) {
        zeus::options_original::LogMessageKinds();
        return true;
    }
    // The game paused, or let go on, on a screen where the script has no button for it: what side_extras shows there.
    if (std::strcmp(name, "side_pause") == 0) {
        if (!core::ui::side_extras::PauseForRun()) {
            std::snprintf(why, size, "side_pause: side_extras is not attached, or no city in progress");
            return false;
        }
        return true;
    }
    // The companies (or ships) the last drag selection chose: drag_select's list 0x7818e4 (+0x34) and its count 0x782884
    // (+0xfd4), which only drag_select_finish writes for a frame; a release without a frame leaves them.
    if (std::strcmp(name, "companies") == 0) {
        const int n = *At<int>(0x782884);
        const int *const list = At<int>(0x7818e4);
        core_log("zeus: smoke: companies: %d chosen (first %d, %d, %d); zoom %d%%", n, n > 0 ? list[0] : 0,
                 n > 1 ? list[1] : 0, n > 2 ? list[2] : 0, core::scroll::zoom::Percent());
        return true;
    }
    if (std::strcmp(name, "window_next") == 0) {
        return NextWindow(why, size);
    }
    if (std::strcmp(name, "message_next") == 0) {
        return NextMessage(why, size);
    }
    if (std::strcmp(name, "message_list") == 0) {
        zeus::message_list::LogState(); // the list's counts, for a run that fills it (message_list_full)
        return true;
    }
    // The game's message box as the game opens it, in its own loop (the script goes on when it is answered or left).
    // box_ok_esc, box_early_esc: answered by Esc from a timer the box's own loop runs; the first Esc of box_early_esc is due
    // before the box opens, so it comes before the box is drawn, and a second one follows.
    if (std::strcmp(name, "box_ok_esc") == 0 || std::strcmp(name, "box_early_esc") == 0) {
        const bool early = std::strcmp(name, "box_early_esc") == 0;
        SetTimer(nullptr, 0, 1500, &EscTimer);
        if (early) {
            SetTimer(nullptr, 0, USER_TIMER_MINIMUM, &EscTimer);
            Sleep(100);
        }
    }
    if (std::strcmp(name, "box_ok") == 0 || std::strcmp(name, "box_yes_no") == 0 ||
        std::strcmp(name, "box_ok_esc") == 0 || std::strcmp(name, "box_early_esc") == 0) {
        const int buttons = std::strncmp(name, "box_ok", 6) == 0 ? 0 : 4;
        const int answer = reinterpret_cast<int(__cdecl *)(const char *, const char *, int)>(0x5a0980 + g_imageShift)(
            "A message box", "Opened by the smoke test.", buttons);
        core_log("zeus: smoke: %s: answer %d", name, answer);
        return true;
    }
    // The File menu's Load / Save / Delete, as the menu calls them: our save window (or the game's dialog).
    if (std::strcmp(name, "save_load") == 0) {
        zeus::save_window::MenuLoad();
        return true;
    }
    if (std::strcmp(name, "save_save") == 0) {
        zeus::save_window::MenuSave();
        return true;
    }
    if (std::strcmp(name, "save_delete") == 0) {
        zeus::save_window::MenuDelete();
        return true;
    }
    // Replay episode as the game's own code calls it (0x421730: no arguments, ret), without a question; replay_menu:
    // the File menu's item, which looks first and then asks (a box that nobody closes: only to take its picture).
    if (std::strcmp(name, "replay") == 0) {
        reinterpret_cast<void(__cdecl *)()>(0x421730 + g_imageShift)();
        return true;
    }
    if (std::strcmp(name, "replay_menu") == 0) {
        zeus::game_menu::MenuReplay();
        return true;
    }
    // The city saved now as .svx, exported, and saved by the game's own writer: the two compared (the log says).
    if (std::strcmp(name, "save_export_check") == 0) {
        if (*kGameScreen != kCityScreen) {
            std::snprintf(why, size, "save_export_check: not on the city screen (screen 0x%02x)", *kGameScreen);
            return false;
        }
        return zeus::save_svx::ExportCheckRun(&core::options::save_host::ExportFile, why, size);
    }
    // The next language (core/lang/setting.h), as chosen in the options window; the windows open now stay open.
    if (std::strcmp(name, "language_next") == 0) {
        if (!core::lang::setting::NextForRun()) {
            std::snprintf(why, size, "language_next: no language in the languages folder");
            return false;
        }
        return true;
    }
    // Our windows one after another (core/options/options_host.h NextForRun), and the pause menu.
    if (std::strcmp(name, "options_next") == 0 || std::strcmp(name, "pause_menu") == 0) {
        const bool pause = name[0] == 'p';
        if (!(pause ? zeus::game_menu::OpenPauseForRun() : core::options::options_host::NextForRun())) {
            std::snprintf(why, size, "%s: not available", name);
            return false;
        }
        return true;
    }
    // The Display options dialog, which play reaches only when the options window cannot open.
    if (std::strcmp(name, "display_options") == 0) {
        if (!zeus::display_options::OpenForTest()) {
            std::snprintf(why, size, "our Display options dialog is not installed");
            return false;
        }
        return true;
    }
    if (std::strcmp(name, "win") == 0) {
        return Win(why, size);
    }
    if (std::strcmp(name, "lose") == 0) {
        return Lose(why, size);
    }
    if (std::strcmp(name, "menu_logos") == 0) {
        return MenuLogos(why, size);
    }
    std::snprintf(why, size, "no such action");
    return false;
}

void DialogOffset(int *x, int *y)
{
    *x = *kDialogX;
    *y = *kDialogY;
}

namespace {
// The message window (screen 0x05). Its input 0x4f4cf0: a right click closes it (help_close 0x4f51e0) only when the
// word 0xef8cba, the message's choice buttons, is 0. Otherwise the buttons are one of three tables chosen by its low
// byte (& 7: 0x63b228, else & 0x38: 0x63b280, else 0x63b2d8), each 3 records of 28 bytes whose four shorts at +0 are
// x1, y1, x2, y2 relative to (0xef8c94, 0xef8c80), hit-tested all three (0x4321e0) whether drawn or not; the drawing
// 0x4f28c0 shows record 0, 1, 2 of each table for the flags 4/2/1, 0x10/8/0x20, 0x40/0x80/0x100. 0x4f2790 lays the
// three out again from left to right across the window's width on every layout, so the rightmost button is the
// highest record whose flag is set, read now. Without choices the close button, an image button of the table
// 0x5ef820 (40-byte records: x, y, width, height at +0, 0x4319c0), is at (0xef8c88 - 0x26 + 0xef8c94,
// 0xef8c84 - 0x24 + 0xef8c90), or (0xef8c94 + 0x1b4, 0xef8c90 + 0x19a) when 0xef8cb4 is set; the choice buttons are
// taken only when the message template's +0 (0xf13cb0 + 0x50 * 0xef8c4c) is 2, or 0xef8cb4 is set. Zeus.exe
// 2.1.4.0, SHA256 382bcd28...0a57.
const Var<unsigned short> kMessageChoices{0xef8cba};
const Var<int> kMessageX{0xef8c94}, kMessageY{0xef8c90}, kMessageWidth{0xef8c88}, kMessageHeight{0xef8c84};
const Var<int> kMessageRowY{0xef8c80}, kMessageMovie{0xef8cb4}, kMessageTemplate{0xef8c4c};
constexpr std::uintptr_t kMessageTemplates = 0xf13cb0; // 0x50 bytes each, the type a short at +0
constexpr std::uintptr_t kCloseButton = 0x5ef820;
struct ChoiceTable {
    std::uintptr_t address;
    unsigned short flags[3]; // record 0, 1, 2
};
constexpr ChoiceTable kChoiceTables[3] = {
    {0x63b228, {4, 2, 1}}, {0x63b280, {0x10, 8, 0x20}}, {0x63b2d8, {0x40, 0x80, 0x100}}};
bool g_noButtonLogged = false;
int g_buttonLogged = 0;
} // namespace

bool MessageClick(long *x, long *y)
{
    if (*kGameScreen != 0x05) {
        return false;
    }
    const unsigned choices = *kMessageChoices;
    const int index = *kMessageTemplate;
    const short type = index >= 0 && index < 1000
                           ? *At<short>(kMessageTemplates + static_cast<std::uintptr_t>(index) * 0x50)
                           : -1;
    const char *what = nullptr;
    if (choices == 0) {
        const short *b = At<short>(kCloseButton); // x, y, width, height
        long bx = 0, by = 0;
        if (*kMessageMovie != 0) {
            bx = *kMessageX + 0x1b4;
            by = *kMessageY + 0x19a;
        }
        else {
            bx = *kMessageWidth - 0x26 + *kMessageX;
            by = *kMessageHeight - 0x24 + *kMessageY;
        }
        *x = bx + b[0] + b[2] / 2;
        *y = by + b[1] + b[3] / 2;
        what = "close button";
    }
    else if ((type == 2 || *kMessageMovie != 0) && (choices & 0x1ff) != 0) {
        const ChoiceTable &t = (choices & 7) != 0 ? kChoiceTables[0]
                               : (choices & 0x38) != 0 ? kChoiceTables[1]
                                                       : kChoiceTables[2];
        int pick = -1;
        for (int i = 0; i < 3; ++i) {
            if ((choices & t.flags[i]) != 0) {
                pick = i;
            }
        }
        if (pick >= 0) {
            const short *r = At<short>(t.address + static_cast<std::uintptr_t>(pick) * 28); // x1, y1, x2, y2
            *x = *kMessageX + (r[0] + r[2]) / 2;
            *y = *kMessageRowY + (r[1] + r[3]) / 2;
            what = "choice";
        }
    }
    if (!what) {
        if (!g_noButtonLogged) {
            g_noButtonLogged = true;
            core_log("zeus: smoke: a message with no button to click (choices 0x%x, template %d, type %d, movie %d)",
                     choices, index, type, *kMessageMovie);
        }
        return false;
    }
    if (g_buttonLogged < 5) {
        ++g_buttonLogged;
        core_log("zeus: smoke: the message's rightmost button (%s) at (%ld, %ld) (choices 0x%x, template %d, type %d, "
                 "movie %d, window at (%d, %d), row at y %d)",
                 what, *x, *y, choices, index, type, *kMessageMovie, *kMessageX, *kMessageY, *kMessageRowY);
    }
    return true;
}

void Describe(char *out, int size)
{
    std::snprintf(out, size, "screen 0x%02x, game mouse (%d,%d) buttons %d released L%d R%d, edge scrolling %d, dialog "
                             "offset (%d,%d), app_active %d, gfx_suspended %d (frames %s)",
                  *kGameScreen, *kMouseX, *kMouseY, *kMouseButtons, *kLeftReleased, *kRightReleased, *kEdgeScrolling,
                  *kDialogX, *kDialogY, *kAppActive, *kGfxSuspended,
                  *kAppActive != 0 && *kGfxSuspended == 0 ? "run" : "stopped by these two flags");
}

} // namespace zeus::smoke
