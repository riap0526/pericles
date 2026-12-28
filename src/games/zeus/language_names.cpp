// See language_names.h. Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57, disassembled.
//
// A city's own name goes through city_name_get (core/lang/text_cut has its hook); the other three are here. The editors ask
// the same functions and copy what they get back into their boxes, which is then stored: nothing is changed there.
#include "games/zeus/language_names.h"

#include "core/diag/guard.h"
#include "core/lang/convert.h"
#include "core/lang/game_texts.h"
#include "core/lang/pack.h"
#include "core/lang/setting.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "games/zeus/save_preview.h"

#include <cstring>
#include <string_view>

namespace zeus::language_names {
namespace {

using core::lang::names::Kind;

// (this: a city; no arguments, ret): the leader's name; with 0xff at +0xd0 the city's own at +0x219, itself and not a copy.
const Site kLeader{"leader_name_get", 0x42e3a0, {0x8b, 0x81, 0xd0, 0x00, 0x00, 0x00, 0x3d, 0xff}};
// (path of the text file, field, where the pointer to its text goes); __cdecl, 3 arguments, ret. Frees the text that is there
// and allocates the new one; a file or a field that is not there gives text 1 of group 96.
const Site kField{"adventure_text_field", 0x428a30, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x57, 0x6a}};
// The only place where the game draws an adventure's name: a row of the list, standard and custom. The call of 0x509420
// (text, a rectangle, font, color, dx, dy, flag), __cdecl: draws with text_draw 0x508800.
const Site kRowCall{"the call that draws an adventure's name in the list", 0x4246c5, {0xe8, 0x56, 0x4d, 0x0e, 0x00, 0x8b, 0x15, 0xcc}};
// "Yes" or "No" in the side panel, by the calls of lang_text_draw 0x508d90 (group, text, x, y, font, color), __cdecl: group 18,
// text 1 or 0. It selects the text (0x508060) and draws it with text_draw 0x508800 (text, x, y, font, color, 0), then sets
// 0xf13964 to 0. The other calls with these two texts are in the editors.
const Site kExhibits{"the call that draws whether there are exhibits", 0x519f85, {0xe8, 0x06, 0xee, 0xfe, 0xff, 0x83, 0xc4, 0x18}};
const Site kCompetitions{"the call that draws whether there are competitions", 0x51a3c8, {0xe8, 0xc3, 0xe9, 0xfe, 0xff, 0x83, 0xc4, 0x18}};
const Site kNew{"operator_new", 0x5cbcb5, {0x6a, 0x01, 0xff, 0x74, 0x24, 0x08, 0xe8, 0x12}};
const Site kDelete{"operator_delete", 0x5cbcaa, {0xff, 0x74, 0x24, 0x04, 0xe8, 0xbf, 0x0b, 0x00}};

using Leader_fn = const char *(__fastcall *)(void *city, void *);
using Field_fn = void(__cdecl *)(const char *path, const char *field, char **text);
using New_fn = void *(__cdecl *)(unsigned);
using Delete_fn = void(__cdecl *)(void *);

using LangDraw_fn = int(__cdecl *)(int group, int text, int x, int y, int font, int color);
using Draw_fn = int(__cdecl *)(const char *text, int x, int y, int font, int color, int flag);

constexpr int kAnswers = 18;
constexpr core::lang::Str kThereIs{"side_panel.there_is", "Yes"}, kThereIsNone{"side_panel.there_is_none", "No"};
constexpr DWORD kDrawText = 0x508800;
const Var<int> kDrawnSpace{0xf13964};

constexpr DWORD kLeaderKind = 0xd0, kLeaderName = 0x219; // in a city
constexpr size_t kNameSize = 32;
const Var<int> kEditorMode{0x665e2c}; // 1 in the editors
// The first character of a standard adventure's file name says how hard it is; the game's fonts have no image for it.
constexpr const char *kMarks = "#&@[]^{}";

core::diag::Feature g_feature{"adventures in the language (games/zeus/language_names)"};
Leader_fn o_leader = nullptr;
Field_fn o_field = nullptr;
DrawRow_fn g_row = nullptr;
LangDraw_fn g_answer = nullptr;

bool Playing()
{
    return *kEditorMode != 1;
}

bool Marked(std::string_view name)
{
    return !name.empty() && std::strchr(kMarks, name[0]) != nullptr;
}

const char *Adventure(std::string_view name)
{
    return core::lang::names::Shown(Kind::Adventure, Marked(name) ? name.substr(1) : name);
}

const char *__fastcall Leader_detour(void *city, void *edx)
{
    const BYTE *c = static_cast<const BYTE *>(city);
    DWORD kind = 0;
    std::memcpy(&kind, c + kLeaderKind, sizeof(kind));
    if (kind == 0xff && Playing()) {
        const char *name = reinterpret_cast<const char *>(c + kLeaderName);
        if (const char *shown = core::lang::names::Shown(Kind::Leader, std::string_view(name, strnlen(name, kNameSize)))) {
            return shown;
        }
    }
    return Original(o_leader, kLeader)(city, edx);
}

struct FieldCall {
    const char *path, *field;
    char **text;
};

// The game's text replaced by ours, in memory of the game's: it frees it.
void FieldNow(void *p)
{
    const FieldCall &c = *static_cast<FieldCall *>(p);
    if (!c.path || !c.field || !*c.text) {
        return;
    }
    std::string_view name = c.path;
    const size_t slash = name.find_last_of("\\/");
    name.remove_prefix(slash == std::string_view::npos ? 0 : slash + 1);
    name = name.substr(0, name.find_last_of('.'));
    const char *shown = core::lang::names::AdventureText(name, c.field, *c.text);
    std::string right; // the game's English without its mistakes
    if (!shown && core::lang::game_texts::RightAdventure(name, c.field, *c.text, &right)) {
        shown = right.c_str();
    }
    if (!shown) {
        return;
    }
    const size_t size = std::strlen(shown) + 1;
    char *made = static_cast<char *>(Function<New_fn>(kNew)(static_cast<unsigned>(size)));
    if (!made) {
        return;
    }
    std::memcpy(made, shown, size);
    char *old = *c.text;
    *c.text = made;
    Function<Delete_fn>(kDelete)(old);
}

void __cdecl Field_detour(const char *path, const char *field, char **text)
{
    Original(o_field, kField)(path, field, text);
    if (Playing() && (!core::lang::Current().empty() || core::lang::game_texts::PutsRight()) && core::diag::Enabled(g_feature)) {
        FieldCall c{path, field, text};
        core::diag::Guarded(g_feature, &FieldNow, &c);
    }
}

void __cdecl Row(const char *text, const void *at, int font, int color, int dx, int dy, int flag)
{
    const char *shown = text && Playing() ? Adventure(text) : nullptr;
    if (!shown) {
        g_row(text, at, font, color, dx, dy, flag);
        return;
    }
    // The mark is drawn as a blank: every row starts at the same place.
    const std::string row = (Marked(text) ? " " : "") + std::string(shown);
    g_row(row.c_str(), at, font, color, dx, dy, flag);
}

int __cdecl Answer(int group, int text, int x, int y, int font, int color)
{
    if (group == kAnswers && (text == 0 || text == 1)) {
        const core::lang::Str &s = text ? kThereIs : kThereIsNone;
        const char *shown = core::lang::Tr(s);
        if (shown != s.english) {
            const int r = reinterpret_cast<Draw_fn>(At<BYTE>(kDrawText))(core::lang::KeptForGame(shown), x, y, font, color, 0);
            *kDrawnSpace = 0;
            return r;
        }
    }
    return g_answer(group, text, x, y, font, color);
}

template <typename F> bool TakeCall(BYTE *at, F ours, F &theirs)
{
    int32_t to = 0;
    std::memcpy(&to, at + 1, sizeof(to));
    theirs = reinterpret_cast<F>(at + 5 + to);
    BYTE code[5] = {0xe8};
    const DWORD away = reinterpret_cast<DWORD>(ours) - reinterpret_cast<DWORD>(at + 5);
    std::memcpy(code + 1, &away, sizeof(away));
    return core::site::PatchCode(reinterpret_cast<DWORD>(at), code, sizeof(code));
}

} // namespace

bool TakeRowCall(BYTE *at)
{
    return TakeCall(at, &Row, g_row);
}

bool TakeAnswerCall(BYTE *at)
{
    return TakeCall(at, &Answer, g_answer);
}

namespace {

void Told(const Site &site, bool ok, const char *what)
{
    if (!ok) {
        core_log("language: %s at 0x%lx could not be changed; %s stay as they are", site.name,
                 static_cast<unsigned long>(site.address), what);
    }
}

} // namespace

void Attach()
{
    const bool languages = !core::lang::setting::Offered().empty();
    if (languages || core::lang::game_texts::PutsRight()) {
        Told(kField, Matches(kField) && Matches(kNew) && Matches(kDelete) && core::site::Install(kField, &Field_detour, o_field),
             "the custom adventures' texts");
    }
    if (!languages) {
        return;
    }
    Told(kLeader, Matches(kLeader) && core::site::Install(kLeader, &Leader_detour, o_leader), "the leaders' names");
    Told(kRowCall, Matches(kRowCall) && TakeRowCall(At<BYTE>(kRowCall.address)), "the adventures' names in the list");
    for (const Site *s : {&kExhibits, &kCompetitions}) {
        Told(*s, Matches(*s) && TakeAnswerCall(At<BYTE>(s->address)), "the game's own words for yes and no");
    }
}

const char *City(const char *name)
{
    return Playing() ? core::lang::names::Shown(Kind::City, name) : nullptr;
}

std::string AdventureForUs(const std::string &stored)
{
    const char *shown = Adventure(stored);
    return shown ? core::lang::FromGameFile(shown) : core::lang::FromGame(zeus::save_preview::AdventureName(stored));
}

std::string CityForUs(const std::string &stored)
{
    const char *shown = core::lang::names::Shown(Kind::City, stored);
    return shown ? core::lang::FromGameFile(shown) : core::lang::FromGame(stored);
}

const Detour *Detours(int *count)
{
    static const Detour detours[] = {{&kLeader, reinterpret_cast<void *>(&Leader_detour)},
                                     {&kField, reinterpret_cast<void *>(&Field_detour)}};
    *count = 2;
    return detours;
}

DrawRow_fn RowForTest(DrawRow_fn original)
{
    g_row = original;
    return &Row;
}

} // namespace zeus::language_names
