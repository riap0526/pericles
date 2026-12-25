// Our save window in Pericles: see save_window.h.
//
// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57): the File menu's functions, the dialog's variables, its confirm
// function and the player's city read from the decompilation; calling conventions checked by disassembly.
#include "games/zeus/save_window.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "core/options/save_host.h"
#include "core/ui/notice.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/keys.h"
#include "games/zeus/notice.h"
#include "games/zeus/options_window.h"
#include "games/zeus/save_svx.h"
#include "games/zeus/site.h"

#include <cstring>
#include <string>
#include <utility>

namespace zeus::save_window {
namespace {

namespace co = core::options;
namespace sh = core::options::save_host;

// The File menu's Load / Save / Delete (__cdecl, no arguments): each lists the saves folder, sets game_screen 0x0d
// (the file dialog) and its mode. Hooked: our window opens instead.
const Site kLoad{"file_menu_load", 0x4014d0, {0x81, 0xec, 0x04, 0x01, 0x00, 0x00, 0x55, 0x56}};
const Site kSave{"file_menu_save", 0x401680, {0x81, 0xec, 0x04, 0x01, 0x00, 0x00, 0x53, 0x56}};
const Site kDelete{"file_menu_delete", 0x401770, {0x81, 0xec, 0x04, 0x01, 0x00, 0x00, 0x53, 0x56}};
// file_dialog_confirm (__cdecl, no arguments, ret; ecx is not read: its first call sets it): the dialog's OK with
// button_param 1, as Emperor's: the path in a 100-byte buffer from save_dir_path, file_dialog_name and ".sav"; by
// file_dialog_mode it reads (after checking that the file is there) or saves (asking first with the game's own box when
// the file is there; No returns at once) and goes back to the city; only these finished paths copy the name into
// current_save_name. The replay of a mission (0x421730) calls it the same way, outside the dialog's screen.
const Site kConfirm{"file_dialog_confirm", 0x401860, {0x83, 0xec, 0x64, 0x53, 0x55, 0x56, 0x57, 0xe8}};
// save_dir_path (__cdecl, no arguments, ret; the "reads ecx" of a linear walk is its strlen's "or ecx, -1"):
// "save\<player>\".
const Site kSaveDir{"save_dir_path", 0x586410, {0x56, 0x57, 0xbf, 0x1c, 0xb9, 0x63, 0x00, 0x83}};
// player_city_index (__cdecl, no arguments, ret): the player's city among the 22 cities 0x8fbac0 (0x23c bytes each),
// or -1. A city's +3 is its name's number in text group 21, or 0xff for its own name at +0x1f9.
const Site kPlayerCity{"player_city_index", 0x4621e0, {0xa1, 0x28, 0x31, 0x90, 0x00, 0x8d, 0x0c, 0xc0}};

// "Resume Adventure" on the adventure's screen 0x30 (__cdecl, no arguments, ret, ecx and edx not read; called only
// through the screen's button table, 0x63b860): when there is a last saved game (0xf0e5ca) it reads it (0x4fe0e6) and
// goes to the city whatever the read returned.
const Site kResume{"resume_adventure", 0x4fe0c0, {0x6a, 0x00, 0xb9, 0xa0, 0xbe, 0xf9, 0x00, 0xe8}};

using Void_fn = void(__cdecl *)();
using Text_fn = const char *(__cdecl *)();
using Int_fn = int(__cdecl *)();

Void_fn o_Load = nullptr, o_Save = nullptr, o_Delete = nullptr, o_Resume = nullptr;

constexpr DWORD kFileName = 0xf2a368; // file_dialog_name (65 bytes)
constexpr DWORD kLastName = 0xf2a324; // current_save_name (68 bytes, up to file_dialog_name)
const Var<char> kMode{0xf13620};      // file_dialog_mode: 0 save, 1 load, 2 delete
const Var<int> kButton{0xf135f8};     // button_param
const Var<int> kBuildTool{0x665dcc};  // the building tool (0: none): file_menu_load lets it go before its dialog
// What the game's code sets after a read without looking at whether it read anything (0x4019bb..0x401afa,
// 0x4fe0eb..0x4fe12b): the screen, the sidebar's open dialog, the tutorial's group, number and kind.
const Var<unsigned char> kScreen{0xf2a6dd};
const Var<char> kSidebarDialog{0xfa0428};
const Var<char> kRedraw{0xf2a6ce};
const Var<int> kTutorialGroup{0x65e68c}, kTutorialNumber{0x1609e2c}, kAdventureKind{0x6aa4cc};
const Var<int> kFrames{0xf2aac0}; // frame_count: one more at the start of every game_frame
constexpr unsigned char kMainMenu = 0x00;
constexpr DWORD kCities = 0x8fbac0;
constexpr int kCitySize = 0x23c, kCityCount = 22, kCityNameNumber = 3, kCityOwnName = 0x1f9, kOwnNameSize = 32;
constexpr size_t kNameBuffer = 65;

// The letters the game's text box takes beyond ASCII in the western code page (text_input_char 0x508140; its
// central european letters are left out: the names would be other letters under a western code page).
const unsigned char kLetters[] = {0x8c, 0x9c, 0xa1, 0xbf, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9,
                                  0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd8, 0xd9,
                                  0xda, 0xdb, 0xdc, 0xdf, 0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9,
                                  0xea, 0xeb, 0xec, 0xed, 0xee, 0xef, 0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf9,
                                  0xfa, 0xfb, 0xfc, 0};

std::string Folder()
{
    const char *dir = Function<Text_fn>(kSaveDir)();
    return dir ? dir : "";
}

std::string CityName()
{
    const int i = Function<Int_fn>(kPlayerCity)();
    if (i < 0 || i >= kCityCount) {
        return "";
    }
    const unsigned char *city = At<unsigned char>(kCities + static_cast<DWORD>(i) * kCitySize);
    if (city[kCityNameNumber] == 0xff) {
        const char *own = reinterpret_cast<const char *>(city + kCityOwnName);
        return std::string(own, strnlen(own, kOwnNameSize));
    }
    const char *name = zeus::keys::GameText(21, city[kCityNameNumber]);
    return name ? name : "";
}

std::string LastName()
{
    return std::string(At<char>(kLastName), strnlen(At<char>(kLastName), kNameBuffer));
}

// The game's own titles: text group 43 by mode (0 save, 1 load; 6 delete) and 2 "File does not exist".
void Texts(co::SaveTexts *t)
{
    auto text = [](int i) {
        const char *s = zeus::keys::GameText(43, i);
        return std::string(s ? s : "");
    };
    t->title[0] = text(0);
    t->title[1] = text(1);
    t->title[2] = text(6);
    t->missing = text(2);
}

// The game before a read, put back when our reader refused the file: the game goes on to the city as if it had read it.
struct Before {
    unsigned char screen = *kScreen;
    char sidebarDialog = *kSidebarDialog;
    int group = *kTutorialGroup, number = *kTutorialNumber, kind = *kAdventureKind;

    void PutBack() const
    {
        *kScreen = screen;
        *kSidebarDialog = sidebarDialog;
        *kTutorialGroup = group;
        *kTutorialNumber = number;
        *kAdventureKind = kind;
        *kRedraw = 1;
    }
};

std::string g_why; // the reason of a load refused at a menu, for the window opened again ("": none)

// The name to the game's dialog code, as its OK would (see kConfirm). current_save_name, emptied first, says whether
// the game finished; when it did not (No to saving over a file), it is put back. A load our reader refused is not done
// either, though the game went on as if it was: all as before; in the city the reason is a notice, elsewhere (the
// adventure's screen: no notices there) the window opens again with it.
bool Confirm(co::SaveMode mode, const char *name)
{
    const Before before;
    const bool load = mode == co::SaveMode::Load;
    g_why.clear();
    if (load) {
        *kBuildTool = 0; // as file_menu_load before its dialog (the confirm function stops the sounds itself)
        zeus::save_svx::HoldRefusal();
    }
    const std::string last = LastName();
    std::memset(At<char>(kFileName), 0, kNameBuffer);
    std::strncpy(At<char>(kFileName), name, kNameBuffer - 1);
    *kMode = static_cast<char>(mode);
    *kButton = 1;
    At<char>(kLastName)[0] = '\0';
    Function<Void_fn>(kConfirm)();
    zeus::save_svx::RefusedSave r;
    const bool refused = load && zeus::save_svx::TakeRefusal(&r);
    if (refused) {
        before.PutBack();
        if (zeus::notice::ShownOn(before.screen)) {
            core::ui::notice::Post(r.text, true);
        }
        else {
            g_why = r.text;
        }
    }
    const bool done = !refused && At<char>(kLastName)[0] != '\0';
    if (!done) {
        std::strncpy(At<char>(kLastName), last.c_str(), kNameBuffer - 1);
    }
    return done;
}

bool Refused(std::string *why)
{
    *why = std::exchange(g_why, std::string());
    return !why->empty();
}

core::diag::Feature g_boxFeature{"the box that says why a save was not read (games/zeus/save_window)"};

// The titles, texts of the game's group 293: the buttons' "Resume Adventure" and "Load Saved Adventure".
constexpr int kResumeTitle = 0, kLoadTitle = 3;

struct Reason {
    int title;
    const char *text;
};

void TellNow(void *p)
{
    const Reason &r = *static_cast<const Reason *>(p);
    const char *title = zeus::keys::GameText(293, r.title);
    zeus::game_menu::OkBox(title ? title : "", r.text);
}

bool CanTell()
{
    return zeus::game_menu::Available() && core::diag::Enabled(g_boxFeature);
}

// False: an error in the box. It has a screen of its own (0x54), so the caller puts its screen back again.
bool Tell(Reason r)
{
    return core::diag::Guarded(g_boxFeature, &TellNow, &r);
}

// Resume Adventure: a last saved game that is refused leaves the player at the adventure's screen, with the reason in
// the game's own box (its title the button's text). Without the box (the game menu off, or an error in the box before)
// the game goes on as before, to the city, where the notice shows.
void __cdecl Resume_detour()
{
    if (!CanTell()) {
        Original(o_Resume, kResume)();
        return;
    }
    const Before before;
    zeus::save_svx::HoldRefusal();
    Original(o_Resume, kResume)();
    zeus::save_svx::RefusedSave r;
    if (!zeus::save_svx::TakeRefusal(&r)) {
        return;
    }
    before.PutBack(); // before the box: it puts the screen it found back when it closes
    core_log("save window: Resume Adventure: \"%s\" not read; still at screen 0x%02x", r.path.c_str(), before.screen);
    if (!Tell(Reason{kResumeTitle, r.text})) {
        before.PutBack();
        core_log("save window: Resume Adventure: the reason could not be shown; the player stays at the screen");
    }
}

// The save the game was started with refused: game_frame has set the city's screen after it, over a city that was never
// read, which the first tick would save as the player's autosave. Before the next pass, so before any tick, the main
// menu, where a start without a save is. The reason in the game's box once the menu has been drawn under it.
constexpr int kFramesBeforeBox = 3;
const char *g_startWhy = nullptr;
int g_startFrame = 0;

void AfterStart()
{
    zeus::save_svx::RefusedSave r;
    if (zeus::save_svx::TakeStartRefusal(&r)) {
        *kScreen = kMainMenu;
        *kRedraw = 1;
        g_startWhy = CanTell() ? r.text : nullptr;
        g_startFrame = *kFrames;
        core_log("save window: the command line's \"%s\" not read: the main menu%s", r.path.c_str(),
                 g_startWhy ? ", with the reason in the game's box" : "");
        return;
    }
    if (g_startWhy && *kFrames - g_startFrame >= kFramesBeforeBox) {
        const unsigned char screen = *kScreen;
        if (!Tell(Reason{kLoadTitle, std::exchange(g_startWhy, nullptr)})) {
            *kScreen = screen;
            *kRedraw = 1;
            core_log("save window: the reason could not be shown; the player is at the menu");
        }
    }
}

bool Frame(core::options::options_host::GameFrame *out)
{
    return zeus::options_window::Frame(out);
}

void __cdecl Load_detour()
{
    if (!sh::Open(co::SaveMode::Load)) {
        Original(o_Load, kLoad)();
    }
}

void __cdecl Save_detour()
{
    if (!sh::Open(co::SaveMode::Save)) {
        Original(o_Save, kSave)();
    }
}

void __cdecl Delete_detour()
{
    if (!sh::Open(co::SaveMode::Delete)) {
        Original(o_Delete, kDelete)();
    }
}

int g_fileMenu = -1; // FileMenuMatches: -1 not checked yet (checked before the hooks change the first bytes)

} // namespace

bool FileMenuMatches()
{
    if (g_fileMenu < 0) {
        g_fileMenu = Matches(kLoad) && Matches(kSave) && Matches(kDelete) ? 1 : 0;
    }
    return g_fileMenu == 1;
}

bool Attach()
{
    FileMenuMatches(); // checked once, before our hooks change their first bytes
    const Site *sites[] = {&kLoad, &kSave, &kDelete, &kConfirm, &kSaveDir, &kPlayerCity};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core_log("save window: %s at 0x%lx does not match; the game's own file dialog stays", s->name, s->address);
            return false;
        }
    }
    if (!zeus::game_menu::Available()) {
        core_log("save window: the game menu (its painter and input) is not available; the game's own file dialog stays");
        return false;
    }
    static const sh::ExportGame kExport(&zeus::save_svx::ExportCheck, &zeus::save_svx::ExportBytes,
                                        &zeus::game_menu::AskSaveOver);
    static const sh::SaveGame kGame(zeus::game_menu::Pause(), &Folder, &CityName, &LastName, &Texts, &Confirm,
                                    co::save_files::ExtraLetters{kLetters, 1252}, co::Font::Title, &Frame, ".svx",
                                    &zeus::save_svx::Classify, &zeus::save_svx::ChooseFile, &kExport, &Refused);
    sh::Attach(kGame);
    if (!Install(kLoad, &Load_detour, o_Load) || !Install(kSave, &Save_detour, o_Save) ||
        !Install(kDelete, &Delete_detour, o_Delete)) {
        core_log("save window: the File menu's functions could not be hooked; the game's own file dialog stays");
        return false;
    }
    if (!Matches(kResume) || !Install(kResume, &Resume_detour, o_Resume)) {
        core_log("save window: Resume Adventure is not hooked; one that cannot be read goes to the city, as in the game");
    }
    return true;
}

void MenuLoad()
{
    Function<Void_fn>(kLoad)();
}

void MenuSave()
{
    Function<Void_fn>(kSave)();
}

void MenuDelete()
{
    Function<Void_fn>(kDelete)();
}

bool ConfirmForTest(co::SaveMode mode, const char *name)
{
    return Confirm(mode, name);
}

bool RefusedForTest(std::string *why)
{
    return Refused(why);
}

void ResumeForTest()
{
    Resume_detour();
}

void OnLoop()
{
    AfterStart();
    sh::RunPending();
}

} // namespace zeus::save_window
