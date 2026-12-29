// See player_names.h. Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57, disassembled.
//
// What reads the player's name to draw it: the function below, the roster and the box. The final score 0x422270 puts the name
// of the one who holds the record in its place, has a sentence made with the function, and puts it back; its own copies (32
// bytes) only ever hold what is in memory.
#include "games/zeus/player_names.h"

#include "core/diag/guard.h"
#include "core/lang/player_names.h"
#include "core/lang/setting.h"
#include "core/log.h"

#include <cstring>
#include <iterator>
#include <string>
#include <string_view>

namespace zeus::player_names {
namespace {

// No arguments, ret: the text for [player_name]: the name itself, or with a title (0x902f68: a text of group 152) "%s %s" of
// both at 0x916d70. Called for the tag (0x5fba3c) and to draw whom a message is to (0x4f39d4, 0x4f3a5e, 0x4f470c).
const Site kTag{"player_name_text", 0x465b40, {0xa1, 0x68, 0x2f, 0x90, 0x00, 0x85, 0xc0, 0x74}};
// A row of the roster: the call of 0x509420 (text, a rectangle, font, color, dx, dy, flag), __cdecl; the text is the name of
// the player's file.
const Site kRosterCall{"the call that draws a player in the roster", 0x5861eb, {0xe8, 0x30, 0x32, 0xf8, 0xff, 0x83, 0xc4, 0x1c}};
// The box of a new player: the call of text_draw 0x508800 (text, x, y, font, color, flag), __cdecl. text_draw notes where it
// draws the byte with the cursor's number, for the cursor drawn next, and where it ends when it comes to none.
const Site kBoxCall{"the call that draws a new player's name", 0x590355, {0xe8, 0xa6, 0x84, 0xf7, 0xff, 0xa1, 0xa8, 0xa6}};
const Site kLangGetString{"lang_get_string", 0x507bf0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x64, 0x9f}};

constexpr DWORD kPlayerName = 0xf2a77c;
constexpr size_t kNameSize = 32;
constexpr DWORD kCursor = 0xf13ae8, kLength = 0xf13b9c; // of the game's text box 1, the player's name
const Var<int> kEditorMode{0x665e2c};                   // 1 in the editors

// The men's and the women's; texts 0 and 21 are the titles of the lists.
constexpr core::lang::player_names::List kLists[] = {{197, 1, 20}, {197, 22, 41}};

using Tag_fn = const char *(__cdecl *)();
using Row_fn = void(__cdecl *)(const char *text, const void *at, int font, int color, int dx, int dy, int flag);
using Draw_fn = int(__cdecl *)(const char *text, int x, int y, int font, int color, int flag);
using Lang_fn = const char *(__cdecl *)(int group, int index);

core::diag::Feature g_feature{"the player's name in the language (games/zeus/player_names)"};
Tag_fn o_tag = nullptr;
Row_fn g_row = nullptr;
Draw_fn g_draw = nullptr;

const char *Loaded(int group, int index)
{
    return Function<Lang_fn>(kLangGetString)(group, index); // hooked by games/zeus/keys, which passes this group on
}

bool Shown(std::string_view name, std::string *shown)
{
    return *kEditorMode != 1 && core::lang::player_names::Shown(name, shown);
}

// The name in the game's text replaced; the title after it stays.
void TagNow(void *p)
{
    const char *&text = *static_cast<const char **>(p);
    const char *const player = At<char>(kPlayerName);
    const std::string_view name(player, strnlen(player, kNameSize));
    static std::string s_text; // the game uses what it gets at once
    std::string shown;
    if (std::string_view(text).starts_with(name) && Shown(name, &shown)) {
        s_text = shown + (text + name.size());
        text = s_text.c_str();
    }
}

const char *__cdecl Tag_detour()
{
    const char *text = Original(o_tag, kTag)();
    if (core::diag::Enabled(g_feature)) {
        const char *ours = text;
        if (core::diag::Guarded(g_feature, &TagNow, &ours)) {
            return ours;
        }
    }
    return text;
}

void __cdecl RosterRow(const char *text, const void *at, int font, int color, int dx, int dy, int flag)
{
    std::string shown;
    g_row(text && Shown(text, &shown) ? shown.c_str() : text, at, font, color, dx, dy, flag);
}

struct BoxJob {
    std::string shown = {};
    bool ours = false;
};

void BoxNow(void *p)
{
    BoxJob &job = *static_cast<BoxJob *>(p);
    const core::lang::player_names::Box box{At<char>(kPlayerName), kNameSize, At<int>(kCursor), At<int>(kLength)};
    job.ours = *kEditorMode != 1 && core::lang::player_names::InBox(box, &job.shown);
}

int __cdecl BoxText(const char *text, int x, int y, int font, int color, int flag)
{
    BoxJob job;
    if (!core::diag::Guarded(g_feature, &BoxNow, &job) || !job.ours) {
        return g_draw(text, x, y, font, color, flag);
    }
    int *const cursor = At<int>(kCursor);
    const int at = *cursor;
    *cursor = static_cast<int>(job.shown.size()); // after the last byte, as it is in the English name
    const int r = g_draw(job.shown.c_str(), x, y, font, color, flag);
    *cursor = at;
    return r;
}

const core::lang::player_names::Game kGame{kLists, static_cast<int>(std::size(kLists)), &Loaded};

void Told(const Site &site, bool ok, const char *what)
{
    if (!ok) {
        core_log("language: %s at 0x%lx could not be changed; %s in English", site.name, static_cast<unsigned long>(site.address), what);
    }
}

// Where the site is in this process: the address itself in the game, in an offline test its copy.
auto Here(Site site)
{
    site.address += g_imageShift;
    return site;
}

} // namespace

void PrepareForTest()
{
    core::lang::player_names::Attach(kGame);
}

bool TakeRosterCall(BYTE *at)
{
    return core::site::TakeCall(at, &RosterRow, g_row);
}

bool TakeBoxCall(BYTE *at)
{
    return core::site::TakeCall(at, &BoxText, g_draw);
}

void Attach()
{
    if (core::lang::setting::Offered().empty()) {
        return;
    }
    core::lang::player_names::Attach(kGame);
    Told(kTag, Matches(Here(kTag)) && core::site::Install(Here(kTag), &Tag_detour, o_tag), "a player's name in the messages stays");
    Told(kRosterCall, Matches(Here(kRosterCall)) && TakeRosterCall(At<BYTE>(kRosterCall.address)), "the players in the roster stay");
    Told(kBoxCall, Matches(Here(kBoxCall)) && TakeBoxCall(At<BYTE>(kBoxCall.address)), "a name taken from the list is");
}

const Detour *Detours(int *count)
{
    static const Detour detours[] = {{&kTag, reinterpret_cast<void *>(&Tag_detour)}};
    *count = 1;
    return detours;
}

} // namespace zeus::player_names
