#include "games/zeus/game_menu.h"
#include "games/zeus/options_text.h"

#include "core/diag/guard.h"
#include "core/display/virtual_display.h"
#include "core/lang/convert.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "core/options/menu_text.h"
#include "core/options/options_host.h"
#include "core/options/pause_menu.h"
#include "core/options/save_host.h"
#include "core/ui/map_right_click.h"
#include "games/zeus/options_window.h"
#include "games/zeus/painter.h"
#include "games/zeus/save_window.h"
#include "games/zeus/site.h"

#include <string>
#include <vector>

// Evidence: Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57.
// The game's menus, dialogs and every screen's right click read from the
// decompilation; calling conventions checked by disassembly.
namespace zeus::game_menu {
namespace {

namespace pm = core::options::pause_menu;
namespace mt = core::options::menu_text;
using core::lang::ForGame;
using core::lang::Tr;

// modal_dialog_run 0x5a0980: __cdecl (title, text, buttons), plain ret; buttons 4: Yes / No, returns 6 for Yes; runs
// its own message loop (game_screen 0x54 meanwhile).
const Site kModalDialog{"modal_dialog_run", 0x5a0980, {0x83, 0xec, 0x20, 0x53, 0x33, 0xc0, 0xa0, 0xdd}};
using ModalDialog_fn = int(__cdecl *)(const char *title, const char *text, int buttons);
constexpr int kOk = 0, kYesNo = 4, kYes = 6; // 0: one button, the game's text (18, 3)
// The game's File menu (0x5efcc0): New adventure (to the game choice 0x30, as Yongle's Exit to main menu goes back to
// the menus), Replay episode (Load / Save / Delete adventure: games/zeus/save_window). __cdecl, no arguments (the menu
// calls them with button_param 0xf135f8 = 0, the items' +0xc).
const Site kNewAdventure{"file_menu_new_adventure", 0x401170, {0x53, 0xe8, 0x3a, 0xee, 0x00, 0x00, 0xe8, 0x55}};
const Site kReplay{"file_menu_replay_episode", 0x421730, {0x83, 0xec, 0x64, 0x53, 0x56, 0x57, 0x68, 0x92}};
// What a right click on the city calls (screen_handle_input): drops the building tool, back to game_screen 1;
// __cdecl, no arguments, returns al.
const Site kCityCancel{"city_cancel_tool", 0x404c70, {0x53, 0x8a, 0x1d, 0xdd, 0xa6, 0xf2, 0x00, 0xba}};
// The world map's "back to the city": __cdecl, no arguments.
const Site kMapToCity{"world_map_to_city", 0x408bb0, {0x83, 0x3d, 0x2c, 0x5e, 0x66, 0x00, 0x01, 0x75}};
// input_update_mouse 0x50b470: __cdecl, no arguments; the buttons' edges of this pass. A pending right click of ours
// is added after it (mouse_right_released 0xf2a6fc).
const Site kInputMouse{"input_update_mouse", 0x50b470, {0x83, 0xec, 0x0c, 0x8d, 0x44, 0x24, 0x04, 0x53}};
// ui_sound(n) 0x5a4c00: __cdecl, 1 argument, plain ret; input_update_mouse plays sound 0 at each left press.
const Site kUiSound{"ui_sound", 0x5a4c00, {0xa1, 0x30, 0x42, 0x0e, 0x01, 0x85, 0xc0, 0x74}};

// The editors' File menus (pe_dump.py: city map 0x5efdd0, world map 0x5efe20, adventure editor 0x5effa0); __cdecl, no
// arguments; called with button_param = the item's +0xc (1 for Create Adventure, 0 for the others).
const Site kNewMap{"editor_menu_new_map", 0x4081f0, {0xb9, 0x08, 0xa8, 0x60, 0x01, 0xe8, 0xd6, 0x6c}};
const Site kRevertMap{"editor_menu_revert_map", 0x408250, {0xc7, 0x05, 0xf8, 0x35, 0xf1, 0x00, 0x01, 0x00}};
const Site kSaveMap{"editor_menu_save_map", 0x408600, {0xa0, 0xdd, 0xa6, 0xf2, 0x00, 0xc6, 0x05, 0x3d}};
const Site kImportCity{"editor_menu_import_map", 0x51ebe0, {0x56, 0x57, 0x6a, 0x01, 0x6a, 0x00, 0xc6, 0x05}};
const Site kImportWorld{"editor_menu_import_world", 0x51ec50, {0x56, 0x57, 0x6a, 0x01, 0x6a, 0x00, 0xe8, 0xf5}};
const Site kEditorReturn{"editor_menu_main_menu", 0x401cd0, {0xa0, 0xdd, 0xa6, 0xf2, 0x00, 0x53, 0x3c, 0x01}};
const Site kNewAdv{"editor_menu_new_adventure", 0x425120, {0xe8, 0xeb, 0x1a, 0x00, 0x00, 0x83, 0xf8, 0x02}};
const Site kLoadAdv{"editor_menu_load_adventure", 0x427100, {0xb9, 0x50, 0xa7, 0x6a, 0x00, 0xe8, 0x16, 0xfb}};
const Site kSaveSettings{"editor_menu_save_settings", 0x427140, {0x6a, 0x01, 0xb9, 0x50, 0xa7, 0x6a, 0x00, 0xe8}};
const Site kSaveAs{"editor_menu_save_as", 0x425190, {0x56, 0x57, 0xb9, 0x41, 0x00, 0x00, 0x00, 0x33}};
const Site kCreateAdv{"editor_menu_create_adventure", 0x42a8e0, {0xb9, 0x50, 0xa7, 0x6a, 0x00, 0xe9, 0x06, 0x00}};

using Void_fn = void(__cdecl *)();
using Bool_fn = bool(__cdecl *)();
using UiSound_fn = void(__cdecl *)(int);
Void_fn o_InputMouse = nullptr;

// lang_get_string 0x507bf0 (__cdecl(group, index); hooked by games/zeus/keys for the pause banner, which passes every
// other text on unchanged).
const DWORD kLangString = 0x507bf0;
using Lang_fn = const char *(__cdecl *)(int group, int index);

const Var<unsigned char> kGameScreen{0xf2a6dd};
const Var<char> kRightUp{0xf2a6fc};        // mouse_right_released: the dialogs close
const Var<int> kMapSelected{0x903120};     // the world map's selection (0: none); its right click clears it
const Var<int> kMapSelected2{0x5fb7d0};    // ... its second one (-1: none)
const Var<char> kQuit{0xf1389d};           // quit_request
const Var<char> kRedraw{0xf2a6ce};         // screen_redraw
const Var<char> kMouseButtons{0xf2a70b};   // cleared after each confirmation, as the game's own Esc does
const Var<char> kModalDone{0x10df2e8};     // modal_dialog_done
const Var<int> kModalChoice{0x10df2ec};    // modal_dialog_choice
const Var<int> kModalButtons{0x10df2f0};   // modal_dialog_buttons
const Var<int> kBuildType{0x665dcc};       // the building tool (0: none)
const Var<int> kBuilding{0x665dc8};        // a building being placed
const Var<int> kEditor{0x665e2c};          // editor_mode: 1 in the editors
const Var<char> kEditorTool{0xf135ec};     // the city map editor's placing flag: its right click drops the tool (0x51e3b0)
const Var<int> kButtonParam{0xf135f8};     // button_param
const Var<int> kDialogX{0xf2a6ac}, kDialogY{0xf2a6a8}; // dialog_offset: the game's 640 x 480 dialogs
const Var<int> kModeWidth{0xf2a6b4}; // mode_width: modal_dialog_draw puts the box in its middle
// The list pop-up (screen 0x0f; object 0x160a808, set up by 0x5beed0 / 0x5befe0, drawn by 0x5bf1e0): its screen x, y
// (+0xc, +0x10), rows per column (+8), item count (+0x14), column width (+0x1a0), columns (+0x1a4). The editor's New map
// puts it at 50, 50 (0x4081f0: under the File menu).
const Var<int> kListX{0x160a814}, kListY{0x160a818}, kListPerColumn{0x160a810}, kListCount{0x160a81c};
const Var<int> kListColumnW{0x160a9a8}, kListColumns{0x160a9ac};
constexpr int kListFromFileMenu = 50;

const Var<void *> kDrawBuffer{0xf9c100};   // draw_buffer: 0 while the game makes its surfaces again
// screen_present's call in the window procedure's WM_PAINT: nothing of ours is drawn on that frame.
constexpr DWORD kPresentFromPaint = 0x5c4ccd;

core::diag::Feature g_feature{"Esc and the pause menu (games/zeus/game_menu)"};
bool g_attached = false;
bool g_rightClick = false; // a right click for the next input pass
// ButtonsFirstScreen: the input passes left with the mouse off the screen; the right click comes in the last of them,
// if the screen is still the one Esc was pressed on.
int g_awayPasses = 0;
int g_awayScreen = -1;
// The game's mouse (mouse_x / mouse_y in game pixels): input_update_mouse writes both at every pass (0x50b5de,
// 0x50b5e4), so a position set after it lasts for that pass only. Far outside every button, without overflowing the
// hit tests' sums.
const Var<int> kMouseX{0xf2a738}, kMouseY{0xf2a734};
// The world map's right click (core/ui/map_right_click). input_update_mouse clears both of the right button's edges at
// every pass and sets one when the button's state changed (0x50b5fc, 0x50b602, 0x50b6c8, 0x50b6d7). The map (screen
// 0x14 only; the campaign map is 0x34, the editor's 0x15) reads the press (0x515df4: its selection let go); the city
// reads the release (0x5152a4: the tool dropped, else the information window).
const Var<char> kRightDown{0xf2a6fb};
const Var<int> kSidebarX{0x10dff34}, kDdHeight{0xf2a69c};
constexpr unsigned char kWorldMap = 0x14;
constexpr int kTopBarH = 30;
constexpr int kMouseAway = -10000;
// Two passes for the button's count (2) to run out, the right click in the third.
constexpr int kAwayPasses = 3;

const char *Lang(int group, int index)
{
    const char *t = reinterpret_cast<Lang_fn>(kLangString + g_imageShift)(group, index);
    return t ? t : "";
}

// The same as UTF-8, to go with our texts.
std::string Words(int group, int index)
{
    return core::lang::FromGameFile(Lang(group, index));
}

// Screens that close with a right click: the dialogs and pop-ups. The dialogs' code does
// not look at editor_mode, so the editors use this list too.
bool RightClickScreen(int s)
{
    switch (s) {
    case 0x03: case 0x05: case 0x06: case 0x07: case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d:
    case 0x0e: case 0x0f: case 0x10: case 0x11: case 0x1a: case 0x1d: case 0x21: case 0x22: case 0x3b: case 0x3f:
    case 0x45:
        return true;
    default:
        return false;
    }
}

// The dialogs whose input lets the buttons under the mouse take a right click before the dialog closes with it
// (screen_handle_input 0x514c10): the sidebar's dialogs 0x07 (the sidebar's buttons first: a right click on one opens
// its help, 0x516a00 / 0x516a10), the message list 0x11 (0x5229c0) and the message box 0x3f (0x4323f0). Each closes
// with a right click wherever the mouse is when no button takes it, so Esc's right click comes with the mouse off the
// screen: it closes the dialog and opens no help. buttons_update 0x4319c0 keeps a button under the mouse for one more
// call after the mouse leaves it (+0x1a: set to 2 while the mouse is on it, one less at each call, the button's
// actions while it is not 0), so the mouse is off the screen for kAwayPasses passes before the right click.
bool ButtonsFirstScreen(int s)
{
    return s == 0x07 || s == 0x11 || s == 0x3f;
}

// The menu screens that go back a step with a right click: tutorials 0x02, choose an adventure 0x1f, the
// family 0x2f, choose a game 0x30, the name entry 0x36, mission choice 0x3d, 0x51, 0x53. The mission intro 0x35 does
// not read a right click: listed as Yongle lists it, so Esc does nothing there.
bool MenuBackScreen(int s)
{
    switch (s) {
    case 0x02: case 0x1f: case 0x2f: case 0x30: case 0x35: case 0x36: case 0x3d: case 0x51: case 0x53:
        return true;
    default:
        return false;
    }
}

// The screens where Esc does nothing (not the game's "Exit Game?", not back either, as the mission
// intro): the timed full-screen picture 0x04, the final ratings 0x33, the demo and end screens 0x37-0x39, the
// scoreboard 0x3a, the victory screens 0x42 / 0x43. Their right click moves on or ends the game,
// so no right click is added either. The videos (0x4a) are the game's: Esc skips them.
bool NoEscScreen(int s)
{
    switch (s) {
    case 0x04: case 0x33: case 0x37: case 0x38: case 0x39: case 0x3a: case 0x42: case 0x43:
        return true;
    default:
        return false;
    }
}

// The editors' pages that go back with a right click (0.6): event editing 0x18, the adventure editor's pages 0x1b,
// 0x1c, 0x27, 0x29, 0x2b, 0x2c, 0x2e, 0x46; and the world map editor's name box 0x2d (a city's or leader's name), whose
// drawing 0x5c30d0 cancels it on a right click (0x5c2d00 -> 0x5c2fb0: the old name kept, back to 0x15).
bool EditorBackScreen(int s)
{
    switch (s) {
    case 0x18: case 0x1b: case 0x1c: case 0x27: case 0x29: case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x46:
        return true;
    default:
        return false;
    }
}

// The editor screens with a pause menu: the city map 0x01, the world map 0x15, the adventure
// editor 0x57. Not 0x58 (its Return to Main Menu does not ask to save).
bool EditorPauseScreen(int s)
{
    return s == 0x01 || s == 0x15 || s == 0x57;
}

// modal_dialog_draw 0x5a04f0: the title centred in the box's width from x + 16 (sized by group 6, drawn in group 7),
// the text in the width - 10 from x + 5 (core/options/pause_menu LayOutConfirm puts both in the panel's middle).
const pm::ConfirmBox &Box()
{
    static const pm::ConfirmBox box(16, 5, &zeus::painter::ConfirmTitleWidth, &zeus::painter::ConfirmTitleDrawWidth,
                                    &zeus::painter::ConfirmTextWidth);
    return box;
}

// minWidth: the box at least this wide (the text's measure; 0: as its texts make it).
bool Confirm(std::string title, std::string text, int minWidth = 0)
{
    pm::LayOutConfirm(Box(), &title, &text, minWidth);
    const int r = Function<ModalDialog_fn>(kModalDialog)(ForGame(title.c_str()).Get(), ForGame(text.c_str()).Get(),
                                                         kYesNo);
    *kMouseButtons = 0;
    return r == kYes;
}

// ---------------------------------------------------------------------------------------------------------------
// The pause menus' items

enum class Act { Continue, Replay, Load, Save, Delete, Options, MainMenu, Exit, Call };

struct Item {
    Act act;
    const char *english; // for the log
    int group, index;    // the game's text, unless it is one of ours (Label)
    const Site *call;   // Act::Call: the editor File menu's function
    int param;          // ... and its button_param
};

// The game: Continue, Replay map, Load / Save / Delete adventure, Options, Exit to main menu, Exit game (Yongle's
// order; the game's texts for Load (1, 3), Save (1, 4), Delete (1, 6), Exit game (1, 5): Zeus's 5 and 6 are Emperor's
// 6 and 5).
const Item kGameItems[] = {
    {Act::Continue, "Continue", 0, 0, nullptr, 0},       {Act::Replay, "Replay map", 0, 0, nullptr, 0},
    {Act::Load, "Load adventure", 1, 3, nullptr, 0},           {Act::Save, "Save adventure", 1, 4, nullptr, 0},
    {Act::Delete, "Delete adventure", 1, 6, nullptr, 0},         {Act::Options, "Options", 0, 0, nullptr, 0},
    {Act::MainMenu, "Exit to main menu", 0, 0, nullptr, 0},       {Act::Exit, "Exit game", 1, 5, nullptr, 0},
};
// The editors: Continue and that screen's File menu, the same order and the game's texts, with Options before the
// item that leaves (as in the game's menu); no Exit game (leaving an editor goes through Return to Main Menu / Exit
// Editor, which ask to save).
const Item kCityMapItems[] = {
    {Act::Continue, "Continue", 0, 0, nullptr, 0},       {Act::Call, "New map", 7, 1, &kNewMap, 0},
    {Act::Call, "Revert map", 7, 2, &kRevertMap, 0},       {Act::Call, "Save map", 7, 3, &kSaveMap, 0},
    {Act::Call, "Import map", 7, 4, &kImportCity, 0},      {Act::Options, "Options", 0, 0, nullptr, 0},
    {Act::Call, "Return to Main Menu", 7, 5, &kEditorReturn, 0},
};
const Item kWorldMapItems[] = {
    {Act::Continue, "Continue", 0, 0, nullptr, 0},       {Act::Call, "Revert Map", 7, 6, &kRevertMap, 0},
    {Act::Call, "Save map", 7, 3, &kSaveMap, 0},         {Act::Call, "Import map", 7, 4, &kImportWorld, 0},
    {Act::Options, "Options", 0, 0, nullptr, 0},        {Act::Call, "Return to Main Menu", 7, 5, &kEditorReturn, 0},
};
const Item kAdventureItems[] = {
    {Act::Continue, "Continue", 0, 0, nullptr, 0},       {Act::Call, "New Adventure", 93, 1, &kNewAdv, 0},
    {Act::Call, "Load Adventure", 93, 2, &kLoadAdv, 0},        {Act::Call, "Save Settings", 93, 3, &kSaveSettings, 0},
    {Act::Call, "Save As...", 93, 4, &kSaveAs, 0},         {Act::Call, "Create Adventure", 93, 5, &kCreateAdv, 1},
    {Act::Options, "Options", 0, 0, nullptr, 0},        {Act::Call, "Exit Editor", 93, 6, &kEditorReturn, 0},
};

const Item *g_items = kGameItems; // the open menu's items
int g_count = 0;
const Item *g_pending = nullptr;  // the item to carry out at the next loop (set with pause_menu's Request)

std::string Label(const Item &it) // UTF-8
{
    switch (it.act) {
    case Act::Continue: return Tr(mt::kPauseContinue);
    case Act::Replay: return Tr(mt::kMenuReplayMap);
    case Act::Options: return Tr(mt::kPauseOptions);
    case Act::MainMenu: return Tr(mt::kMenuExitToMainMenu);
    default: return Words(it.group, it.index);
    }
}

std::vector<std::string> Labels(const Item *items, int count)
{
    std::vector<std::string> labels;
    for (int i = 0; i < count; ++i) {
        labels.emplace_back(Label(items[i]));
    }
    return labels;
}

bool OpenMenu(const Item *items, int count)
{
    std::vector<std::string> labels = Labels(items, count);
    if (pm::IsOpen()) {
        return true;
    }
    g_items = items;
    g_count = count;
    return pm::Open(Tr(mt::kPauseTitle), std::move(labels));
}

template <size_t N>
bool OpenMenu(const Item (&items)[N])
{
    return OpenMenu(items, static_cast<int>(N));
}

void PauseAct(int i)
{
    if (i < 0 || i >= g_count) {
        return;
    }
    const Item &it = g_items[i];
    if (it.act == Act::Continue) {
        pm::Close("Continue");
        return;
    }
    if (it.act == Act::Options) { // over the pause menu; closing it shows the pause menu again
        zeus::options_window::Open(zeus::options_window::kPageGeneral, 0);
        return;
    }
    pm::Close(it.english);
    g_pending = &it;
    pm::Request(i);
}

void Redraw()
{
    *kRedraw = 1;
}

void ClickSound()
{
    Function<UiSound_fn>(kUiSound)(0);
}

bool CanDraw(unsigned long caller)
{
    return caller != kPresentFromPaint && *kDrawBuffer != nullptr;
}

const pm::PauseGame &PauseGame()
{
    static const pm::PauseGame game("zeus", zeus::painter::Get(), zeus::painter::MenuLook(), &zeus::painter::DialogOrigin,
                                    &zeus::painter::BeginDraw, &Redraw, &ClickSound, &CanDraw, &PauseAct,
                                    &core::options::options_host::PauseOptionsKey);
    return game;
}

void ReplayNow()
{
    Function<Void_fn>(kReplay)();
}

void LeaveNow()
{
    Function<Void_fn>(kNewAdventure)();
}

void QuitNow()
{
    *kQuit = 1;
    *kRedraw = 1;
}

core::options::replay::ReplayGame::Check_fn g_replayCheck = nullptr;

// Replay map / Exit to main menu ask first: our text (Zeus's texts have no "leave the
// current game"), the button's name as the title; answered No from the pause menu, the pause menu again. Replay map
// first looks whether the mission can be replayed, and says so when it cannot.
void Replay(bool fromPause)
{
    core::options::replay::Ask(
        core::options::replay::ReplayGame("game menu", options_text::kReplayCant, g_replayCheck, &OkBox,
                                          [] { return Confirm(Tr(mt::kMenuReplayMap), Tr(mt::kLeaveGame)); }, &ReplayNow),
        fromPause);
}

void MainMenu(bool fromPause)
{
    pm::AfterConfirm(Confirm(Tr(mt::kMenuExitToMainMenu), Tr(mt::kLeaveGame)), fromPause, &LeaveNow, "game menu",
                     "back to the game choice");
}

// Title "Quit", text "Exit Game?" (Yongle's way round; the game's own box has them the other way). The short title
// would make the box small, so it is at least as wide as the game's own box ("Exit Game?" in the title's font).
void Exit(bool fromPause)
{
    const bool yes = Confirm(Words(5, 0), Words(5, 1), zeus::painter::ConfirmTitleWidth(Words(5, 1).c_str()));
    pm::AfterConfirm(yes, fromPause, &QuitNow, "game menu", "exit");
}

// The editor's New map opens its list pop-up under the File menu (50, 50): from our pause menu it goes in the middle
// of the dialogs' area instead. Its size as 0x5bf1e0 draws it (whole 16 px tiles); its buttons are relative to x, y.
void CentreListPopUp()
{
    if (*kGameScreen != 0x0f || *kListX != kListFromFileMenu || *kListY != kListFromFileMenu) {
        return;
    }
    const int perColumn = *kListPerColumn, count = *kListCount, columnW = (*kListColumnW + 15) / 16;
    int w = 0, h = 0;
    if (perColumn < count) {
        h = (perColumn * 20 + 24) / 16 * 16;
        w = columnW * *kListColumns * 16;
    }
    else {
        h = (count * 21 + 24) / 16 * 16;
        w = columnW * 16;
    }
    *kListX = *kDialogX + (640 - w) / 2;
    *kListY = *kDialogY + (480 - h) / 2;
    core_log("game menu: the list pop-up (%d x %d) in the middle at %d, %d", w, h, *kListX, *kListY);
}

void RunPending(void *p)
{
    const Item &it = *static_cast<const Item *>(p);
    switch (it.act) {
    case Act::Replay: Replay(true); break;
    case Act::MainMenu: MainMenu(true); break;
    case Act::Exit: Exit(true); break;
    // Our save window (or the game's dialog); closed, it brings the pause menu back.
    case Act::Load: *kButtonParam = 0; core::options::save_host::FromPauseMenu(); zeus::save_window::MenuLoad(); break;
    case Act::Save: *kButtonParam = 0; core::options::save_host::FromPauseMenu(); zeus::save_window::MenuSave(); break;
    case Act::Delete:
        *kButtonParam = 0;
        core::options::save_host::FromPauseMenu();
        zeus::save_window::MenuDelete();
        break;
    case Act::Call: // as the File menu calls it (0x431fce): button_param = the item's +0xc
        core_log("game menu: editor %s", it.call->name);
        *kButtonParam = it.param;
        Function<Void_fn>(*it.call)();
        CentreListPopUp();
        break;
    default: break;
    }
    // The item's screen draws only itself over the last frame (the list pop-up): the screen under it again, so the
    // pause menu just closed does not stay behind it.
    *kRedraw = 1;
}

// ---------------------------------------------------------------------------------------------------------------
// Esc

struct EscCall {
    LPARAM lparam;
    bool handled;
};

// The editors (editor_mode 1): Esc as a right click where the game closes or goes back with one; the pause menu on
// the three editor screens (the city map only when no tool is held: its right click drops the tool first); the
// game's own Esc elsewhere.
void EditorEscape(int s, EscCall &c)
{
    const bool held = (c.lparam & (1 << 30)) != 0;
    const bool ours = RightClickScreen(s) || EditorBackScreen(s) || MenuBackScreen(s) || EditorPauseScreen(s);
    if (held) {
        c.handled = ours; // repeats do nothing more
        return;
    }
    // The city map editor holding a brush: build_tool is set (28 for a brush; 0 after the right click, seen in a
    // test log): the right click drops it first.
    const bool holding = s == 0x01 && (*kBuildType != 0 || *kEditorTool != 0);
    if (RightClickScreen(s) || EditorBackScreen(s) || MenuBackScreen(s) || holding) {
        g_rightClick = true;
        c.handled = true;
        return;
    }
    if (s == 0x01) {
        c.handled = OpenMenu(kCityMapItems);
    }
    else if (s == 0x15) {
        c.handled = OpenMenu(kWorldMapItems);
    }
    else if (s == 0x57) {
        c.handled = OpenMenu(kAdventureItems);
    }
}

void EscapeNow(void *p)
{
    EscCall &c = *static_cast<EscCall *>(p);
    const int s = *kGameScreen;
    if (s == 0x54) { // a confirmation: its last button (No / Cancel)
        const int n = *kModalButtons;
        if (n > 0 && (c.lparam & (1 << 30)) == 0) {
            *kModalChoice = n - 1;
            *kModalDone = 1;
        }
        c.handled = true;
        return;
    }
    if (c.lparam == 0) {
        return; // posted by the game (File > Exit game, Alt+X): the game's own Esc
    }
    if (*kEditor == 1) {
        EditorEscape(s, c);
        return;
    }
    const bool city = s == 0x01 || s == 0x20 || s == 0x48;
    if ((c.lparam & (1 << 30)) != 0) { // held: repeats do nothing more
        c.handled = s == 0 || city || s == 0x14 || RightClickScreen(s) || MenuBackScreen(s) || NoEscScreen(s);
        return;
    }
    if (NoEscScreen(s)) {
        c.handled = true; // nothing at all
        return;
    }
    if (s == 0) { // the main menu: the game quits at once; ours asks first (as Yongle), the same box as Exit game
        c.handled = true;
        Exit(false);
        return;
    }
    if (MenuBackScreen(s)) {
        g_rightClick = true;
        c.handled = true;
        return;
    }
    if (s == 0x14) { // the world map: its selection let go as its right click does, else back to the city
        if (*kMapSelected != 0 || *kMapSelected2 != -1) {
            *kMapSelected = 0;
            *kMapSelected2 = -1;
            *kRedraw = 1;
        }
        else {
            Function<Void_fn>(kMapToCity)();
        }
        c.handled = true;
        return;
    }
    if (city) {
        if (s == 0x01 && (*kBuildType != 0 || *kBuilding != 0)) {
            Function<Bool_fn>(kCityCancel)(); // as a right click: the tool dropped
            c.handled = true;
            return;
        }
        if (s != 0x01) { // a selected company 0x48 or ship 0x20: let go by the game's own right click
            g_rightClick = true;
            c.handled = true;
            return;
        }
        c.handled = OpenMenu(kGameItems);
        return;
    }
    if (RightClickScreen(s)) {
        if (ButtonsFirstScreen(s)) {
            g_awayPasses = kAwayPasses;
            g_awayScreen = s;
        }
        else {
            g_rightClick = true;
        }
        c.handled = true;
    }
}

const core::ui::map_right_click::Game &MapGame()
{
    static const core::ui::map_right_click::Game game(
        "zeus", kGameScreen, kWorldMap, kEditor, kRightDown, kRightUp, kMapSelected, kMapSelected2, kMouseX, kMouseY,
        kSidebarX, kDdHeight, kTopBarH, [] { Function<Void_fn>(kMapToCity)(); });
    return game;
}

void __cdecl InputMouse_detour()
{
    Original(o_InputMouse, kInputMouse)();
    core::ui::map_right_click::AfterMouse(); // before Esc's own right click below: that one is never the map's
    if (g_awayPasses > 0) {
        if (*kGameScreen != g_awayScreen) { // the dialog went away meanwhile: no right click on another screen
            g_awayPasses = 0;
            return;
        }
        *kMouseX = kMouseAway;
        *kMouseY = kMouseAway;
        if (--g_awayPasses == 0) {
            *kRightUp = 1;
        }
        return;
    }
    if (g_rightClick) {
        g_rightClick = false;
        *kRightUp = 1;
    }
}

} // namespace

bool Attach(bool painter, bool presentHooked)
{
    if (!painter || !presentHooked) {
        core_log("game menu: %s; Esc and the File menu stay the game's",
                 !painter ? "the painter's sites do not match" : "screen_present is not hooked (the menu is drawn there)");
        return false;
    }
    // The options window, the pause menu under it and their input: they need only the painter and screen_present,
    // so a site of Esc's below that does not match leaves the options window and its ways in (as Yongle's, which
    // checks its own sites).
    zeus::options_window::Attach(PauseGame());
    const Site *sites[] = {&kModalDialog, &kNewAdventure, &kReplay, &kCityCancel,
                           &kMapToCity, &kInputMouse, &kUiSound};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core_log("game menu: %s at 0x%lx does not match; Esc and the pause menu stay the game's", s->name,
                     s->address);
            return false;
        }
    }
    if (!zeus::save_window::FileMenuMatches()) { // the pause menu's Load / Save / Delete call them
        core_log("game menu: the File menu's Load / Save / Delete do not match; Esc and the pause menu stay the game's");
        return false;
    }
    // The editors' items: one that does not match leaves the whole of Esc and the pause menu the game's (as the other
    // sites; the game's own menus work either way).
    const Site *editor[] = {&kNewMap, &kRevertMap, &kSaveMap, &kImportCity, &kImportWorld, &kEditorReturn,
                            &kNewAdv, &kLoadAdv, &kSaveSettings, &kSaveAs, &kCreateAdv};
    for (const Site *s : editor) {
        if (!Matches(*s)) {
            core_log("game menu: %s at 0x%lx does not match; Esc and the pause menu stay the game's", s->name,
                     s->address);
            return false;
        }
    }
    if (!Install(kInputMouse, &InputMouse_detour, o_InputMouse)) {
        core_log("game menu: input_update_mouse could not be hooked; Esc and the pause menu stay the game's");
        return false;
    }
    g_attached = true;
    core::ui::map_right_click::Attach(MapGame());
    core_log("game menu: Esc closes windows (as a right click), goes back on the menu screens (as a right click), "
             "asks before quitting on the main menu and opens the pause menu on the city screen and in the editors; "
             "confirmations take Esc as No");
    return true;
}

bool Escape(LPARAM lparam)
{
    if (!g_attached || !core::diag::Enabled(g_feature)) {
        return false;
    }
    EscCall c{lparam, false};
    if (!core::diag::Guarded(g_feature, &EscapeNow, &c)) {
        g_rightClick = false;
        g_awayPasses = 0;
        pm::Close("an error in Esc");
        core_log("game menu: off after an error; Esc is the game's own again");
        return false;
    }
    return c.handled;
}

void TextsChanged()
{
    pm::SetTexts(Tr(mt::kPauseTitle), Labels(g_items, g_count));
}

bool IsOpen()
{
    return zeus::options_window::IsOpen(); // the options window or the pause menu
}

bool Available()
{
    return g_attached && core::diag::Enabled(g_feature);
}

void SetReplayCheck(core::options::replay::ReplayGame::Check_fn check)
{
    g_replayCheck = check;
}

bool AskSaveOver()
{
    // As file_dialog_confirm asks before saving over a file (0x401a2a..0x401a54): title text (5, 110), text (5, 111),
    // Yes / No, the texts as they are.
    const int r = Function<ModalDialog_fn>(kModalDialog)(Lang(5, 110), Lang(5, 111), kYesNo);
    *kMouseButtons = 0;
    return r == kYes;
}

void OkBox(const char *title0, const core::options::NamedText &named)
{
    std::string title = title0, text;
    pm::FitText(Box(), &title, named, *kModeWidth, &text);
    Function<ModalDialog_fn>(kModalDialog)(ForGame(title.c_str()).Get(), ForGame(text.c_str()).Get(), kOk);
    *kMouseButtons = 0;
}

bool ShowMessage(const char *title, const core::options::NamedText &text)
{
    if (!Available()) {
        return false;
    }
    OkBox(title, text);
    return true;
}

void __cdecl MenuReplay()
{
    if (!core::diag::Guarded(g_feature, [](void *) { Replay(false); }, nullptr)) {
        core_log("game menu: Replay map failed (an error)");
    }
}

void __cdecl MenuMainMenu()
{
    if (!core::diag::Guarded(g_feature, [](void *) { MainMenu(false); }, nullptr)) {
        core_log("game menu: Exit to main menu failed (an error)");
    }
}

void __cdecl MenuExit()
{
    if (!core::diag::Guarded(g_feature, [](void *) { Exit(false); }, nullptr)) {
        core_log("game menu: Exit game failed (an error)");
    }
}

bool OnLoop()
{
    int index = 0;
    if (!pm::TakePending(&index)) {
        return false;
    }
    const Item *it = g_pending;
    g_pending = nullptr;
    if (it == nullptr || !g_attached || !core::diag::Enabled(g_feature) ||
        !core::diag::Guarded(g_feature, &RunPending, const_cast<Item *>(it))) {
        core_log("game menu: the pause menu's item was not carried out (an error)");
    }
    return true;
}

void OnPresent(unsigned long caller)
{
    zeus::options_window::OnPresent(caller); // the options window, or the pause menu alone
}

bool OpenPauseForRun()
{
    return pm::Available() && OpenMenu(kGameItems);
}

void AttachForTest()
{
    pm::Attach(PauseGame());
    core::ui::map_right_click::AttachForTest(MapGame());
    g_attached = true;
}

void AttachWithWindowForTest()
{
    zeus::options_window::Attach(PauseGame());
    g_attached = true;
}

void InputMouseForTest()
{
    InputMouse_detour();
}

const pm::PauseGame &Pause()
{
    return PauseGame();
}

} // namespace zeus::game_menu
