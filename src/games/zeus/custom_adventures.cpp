// See custom_adventures.h. Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57, disassembled.
//
// The adventure's name is 0xf2a992 (260 bytes); the functions below build Adventures\<name>\<name> + an ending into a
// buffer of their own and return it. An error in here switches the feature off: the game's own way from then on.
#include "games/zeus/custom_adventures.h"

#include "core/diag/guard.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "core/options/menu_text.h"
#include "core/options/named_text.h"
#include "games/zeus/adventure_files.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/options_text.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace zeus::custom_adventures {
namespace {

namespace af = zeus::adventure_files;

// (name, in a folder of its own): <name>.pak or <name>\<name>.pak; __cdecl, 2 arguments, ret.
const Site kPakPath{"adventure_pak_path", 0x426b10, {0x53, 0x56, 0x57, 0xbf, 0xbc, 0x86, 0x5d, 0x00}};
// (name, 0: the current adventure's): .set / .txt; __cdecl, ret.
const Site kSetPath{"adventure_set_path", 0x4263b0, {0x53, 0x56, 0x57, 0xbf, 0xbc, 0x86, 0x5d, 0x00}};
const Site kTxtPath{"adventure_txt_path", 0x4264b0, {0x53, 0x56, 0x57, 0xbf, 0xbc, 0x86, 0x5d, 0x00}};
// The speech of an episode (episode, won, name) and of the adventure's start (name); 0: the current adventure's.
// __thiscall, this not used; ret 0xc and ret 4.
const Site kEpisodeVoice{"adventure_episode_voice_path", 0x5a8240, {0x81, 0xec, 0x0c, 0x01, 0x00, 0x00, 0x83, 0xc9}};
const Site kStartVoice{"adventure_start_voice_path", 0x5a84a0, {0x53, 0x56, 0x57, 0xbf, 0x00, 0x49, 0x5e, 0x00}};
// Makes the list of custom adventures (the object 0x6a9ff8); no arguments, ret; one caller (the list's screen).
const Site kList{"custom_adventures_list", 0x423d80, {0x6a, 0xff, 0x68, 0xfb, 0x6c, 0x5d, 0x00, 0x64}};
// (name, only the kind): the kind of an adventure, the last one's when no file opens; __cdecl, 2 arguments, ret.
const Site kKind{"adventure_kind", 0x42b8e0, {0x8a, 0x44, 0x24, 0x08, 0x84, 0xc0, 0x74, 0x1a}};
// (name): reads a whole adventure into this, al 1 when read; __thiscall, ret 4. Reads the .set when there is one.
const Site kRead{"adventure_read_file", 0x426700, {0xa1, 0x2c, 0x5e, 0x66, 0x00, 0x53, 0x56, 0x57}};
// Begin Adventure on the list's screen; no arguments, ret.
const Site kBegin{"adventure_begin", 0x4235d0, {0xa0, 0x92, 0xa9, 0xf2, 0x00, 0x84, 0xc0, 0x75}};
// The game's operator new and delete: __cdecl, 1 argument. The list's memory is the game's: it frees it.
const Site kNew{"operator_new", 0x5cbcb5, {0x6a, 0x01, 0xff, 0x74, 0x24, 0x08, 0xe8, 0x12}};
const Site kDelete{"operator_delete", 0x5cbcaa, {0xff, 0x74, 0x24, 0x04, 0xe8, 0xbf, 0x0b, 0x00}};

using PakPath_fn = char *(__cdecl *)(const char *, int);
using NamePath_fn = char *(__cdecl *)(const char *);
using EpisodeVoice_fn = char *(__fastcall *)(void *, void *, int, int, const char *);
using StartVoice_fn = char *(__fastcall *)(void *, void *, const char *);
using Void_fn = void(__cdecl *)();
using Kind_fn = unsigned(__cdecl *)(const char *, int);
using Read_fn = char(__fastcall *)(void *, void *, const char *);
using New_fn = void *(__cdecl *)(unsigned);
using Delete_fn = void(__cdecl *)(void *);

PakPath_fn o_PakPath = nullptr;
NamePath_fn o_SetPath = nullptr, o_TxtPath = nullptr;
EpisodeVoice_fn o_EpisodeVoice = nullptr;
StartVoice_fn o_StartVoice = nullptr;
Void_fn o_List = nullptr, o_Begin = nullptr;
Kind_fn o_Kind = nullptr;
Read_fn o_Read = nullptr;

constexpr DWORD kName = 0xf2a992;      // the current adventure's name
constexpr std::size_t kPathRoom = 260; // the smallest of the path functions' buffers
const Var<int> kEditorMode{0x665e2c};  // 1 in the editors
const Var<int> kListKind{0x6aa4cc};    // the kind the list's screen shows: 1 custom, 4 custom of Poseidon
const Var<unsigned char> kLastKind{0x6f3c80};
const Var<unsigned char> kGameScreen{0xf2a6dd};
constexpr DWORD kKindFromList = 0x423cc6; // adventure_kind's return address in the list's count of the kinds

// The list object: the names' offsets in one block of text.
const Var<int *> kIndex{0x6a9ffc};
const Var<int> kCount{0x6aa000}, kIndexRoom{0x6aa004};
const Var<char *> kText{0x6aa008};
const Var<int> kTextRoom{0x6aa00c}, kTextUsed{0x6aa010};

core::diag::Feature g_feature{"custom adventures (games/zeus/custom_adventures)"};

bool Working()
{
    return *kEditorMode != 1 && core::diag::Enabled(g_feature);
}

const char *Name(const char *name)
{
    return name ? name : At<char>(kName);
}

struct PathCall {
    const char *name;
    char *path;
};

void MovePath(void *p)
{
    const PathCall &c = *static_cast<const PathCall *>(p);
    const std::string there = af::Redirect(af::kBase, c.name, c.path);
    if (!there.empty() && there.size() < kPathRoom) {
        std::memcpy(c.path, there.c_str(), there.size() + 1);
    }
}

char *Moved(const char *name, char *path)
{
    if (Working()) {
        PathCall c{Name(name), path};
        core::diag::Guarded(g_feature, &MovePath, &c);
    }
    return path;
}

char *__cdecl PakPath_detour(const char *name, int ownFolder)
{
    return Moved(name, Original(o_PakPath, kPakPath)(name, ownFolder)); // <name>.pak itself is never moved (Redirect)
}

char *__cdecl SetPath_detour(const char *name)
{
    return Moved(name, Original(o_SetPath, kSetPath)(name));
}

char *__cdecl TxtPath_detour(const char *name)
{
    return Moved(name, Original(o_TxtPath, kTxtPath)(name));
}

char *__fastcall EpisodeVoice_detour(void *self, void *edx, int episode, int won, const char *name)
{
    return Moved(name, Original(o_EpisodeVoice, kEpisodeVoice)(self, edx, episode, won, name));
}

char *__fastcall StartVoice_detour(void *self, void *edx, const char *name)
{
    return Moved(name, Original(o_StartVoice, kStartVoice)(self, edx, name));
}

// The list as the game keeps it, in new memory of the game's with room for every name.
void MakeList(void *p)
{
    std::vector<std::string> notes;
    const std::vector<std::string> names = af::List(af::kBase, &notes);
    std::size_t bytes = 0;
    for (const std::string &n : names) {
        bytes += n.size() + 1;
    }
    const int count = static_cast<int>(names.size());
    const New_fn make = Function<New_fn>(kNew);
    const Delete_fn drop = Function<Delete_fn>(kDelete);
    char *text = static_cast<char *>(make(static_cast<unsigned>(bytes + 1)));
    int *index = static_cast<int *>(make(static_cast<unsigned>((names.size() + 1) * sizeof(int))));
    if (!text || !index) {
        if (text) {
            drop(text);
        }
        if (index) {
            drop(index);
        }
        return; // the game's own list
    }
    int at = 0;
    for (int i = 0; i < count; ++i) {
        const std::string &n = names[static_cast<std::size_t>(i)];
        index[i] = at;
        std::memcpy(text + at, n.c_str(), n.size() + 1);
        at += static_cast<int>(n.size()) + 1;
    }
    char *oldText = *kText;
    int *oldIndex = *kIndex;
    *kText = text;
    *kTextRoom = static_cast<int>(bytes + 1);
    *kTextUsed = at;
    *kIndex = index;
    *kIndexRoom = count + 1;
    *kCount = count;
    *static_cast<bool *>(p) = true;
    if (oldText) {
        drop(oldText);
    }
    if (oldIndex) {
        drop(oldIndex);
    }
    core_log("custom adventures: %d in the folders of Adventures", count);
    for (const std::string &n : notes) {
        core_log("custom adventures: %s", n.c_str());
    }
}

void __cdecl List_detour()
{
    bool made = false;
    if (Working()) {
        core::diag::Guarded(g_feature, &MakeList, &made);
    }
    if (!made) {
        Original(o_List, kList)();
    }
}

struct CheckCall {
    const char *name;
    af::State state = af::State::Ok;
    bool set = false; // it has a .set, which the game reads instead
};

void CheckNow(void *p)
{
    CheckCall &c = *static_cast<CheckCall *>(p);
    c.state = af::Check(af::kBase, c.name);
}

af::State Check(const char *name)
{
    CheckCall c{name};
    return Working() && core::diag::Guarded(g_feature, &CheckNow, &c) ? c.state : af::State::Ok;
}

// A damaged file stays on the list that is shown (its own kind cannot be read), so that starting it says why not.
unsigned __cdecl Kind_detour(const char *name, int kindOnly)
{
    const bool fromList = GameAddress(__builtin_return_address(0)) == kKindFromList;
    const unsigned kind = Original(o_Kind, kKind)(name, kindOnly);
    if (fromList && Working()) {
        const int shown = *kListKind;
        if ((shown == 1 || shown == 4) && Check(name) == af::State::Damaged) {
            *kLastKind = static_cast<unsigned char>(shown);
            return static_cast<unsigned>(shown);
        }
    }
    return kind;
}

// Selecting an adventure reads all of it: a damaged one is not read (the counts in it lead the game's loops).
char __fastcall Read_detour(void *self, void *edx, const char *name)
{
    if (Check(name) == af::State::Damaged) {
        return 0;
    }
    return Original(o_Read, kRead)(self, edx, name);
}

struct BeginCall {
    const char *name;
    af::State state;
    bool shown = false;
};

void SayWhy(void *p)
{
    BeginCall &c = *static_cast<BeginCall *>(p);
    const core::lang::Str &sentence =
        c.state == af::State::Missing ? options_text::kAdventureMissing : core::options::menu_text::kCampaignDamaged;
    c.shown = game_menu::ShowMessage(core::lang::Tr(options_text::kAdventureCantStart),
                                     core::options::NamedText(sentence, c.name));
}

void __cdecl Begin_detour()
{
    BeginCall c{At<char>(kName), af::State::Ok};
    if (*c.name && Working()) {
        c.state = Check(c.name);
    }
    if (c.state != af::State::Ok) {
        core_log("custom adventures: \"%s.pak\" %s: not started", c.name,
                 c.state == af::State::Missing ? "is not in the Adventures folder" : "is damaged");
        core::diag::Restore undo;
        undo.Save(kGameScreen.ptr()); // the box runs on a screen of its own
        if (core::diag::Guarded(g_feature, &SayWhy, &c, &undo) && c.shown) {
            return;
        }
    }
    Original(o_Begin, kBegin)();
}

} // namespace

void Attach()
{
    const Site *sites[] = {&kPakPath, &kSetPath, &kTxtPath, &kEpisodeVoice, &kStartVoice, &kList,
                           &kKind,    &kRead,    &kBegin,   &kNew,          &kDelete};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core::diag::Disable(g_feature, "a function of the game does not match");
            core_log("custom adventures: %s does not match the known Zeus.exe: the game's own list and files", s->name);
            return;
        }
    }
    // A hook that fails switches the feature off: the ones before it then only call the game's function.
    if (!Install(kPakPath, &PakPath_detour, o_PakPath) || !Install(kSetPath, &SetPath_detour, o_SetPath) ||
        !Install(kTxtPath, &TxtPath_detour, o_TxtPath) || !Install(kEpisodeVoice, &EpisodeVoice_detour, o_EpisodeVoice) ||
        !Install(kStartVoice, &StartVoice_detour, o_StartVoice) || !Install(kList, &List_detour, o_List) ||
        !Install(kKind, &Kind_detour, o_Kind) || !Install(kRead, &Read_detour, o_Read) ||
        !Install(kBegin, &Begin_detour, o_Begin)) {
        core::diag::Disable(g_feature, "a hook could not be installed");
        return;
    }
    core_log("custom adventures: found in any folder of Adventures; the list holds all of them; a missing or damaged "
             "file is named when it is started");
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kPakPath, reinterpret_cast<void *>(&PakPath_detour)},
        {&kSetPath, reinterpret_cast<void *>(&SetPath_detour)},
        {&kTxtPath, reinterpret_cast<void *>(&TxtPath_detour)},
        {&kEpisodeVoice, reinterpret_cast<void *>(&EpisodeVoice_detour)},
        {&kStartVoice, reinterpret_cast<void *>(&StartVoice_detour)},
        {&kList, reinterpret_cast<void *>(&List_detour)},
        {&kKind, reinterpret_cast<void *>(&Kind_detour)},
        {&kRead, reinterpret_cast<void *>(&Read_detour)},
        {&kBegin, reinterpret_cast<void *>(&Begin_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::custom_adventures
