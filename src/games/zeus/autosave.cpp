// Autosaves in Zeus (autosave.h). The rules, the settings and the log are the core's; here are Zeus's addresses.
//
// sim_after_tick 0x5123d0 (Zeus.exe 2.1.4.0; __cdecl, no arguments, ret): game_frame calls it after every tick, the
// start of a mission once more (0x420902). Nothing in the map editor ([0x665e2c] == 1). The request [0xfeb16c]: 1
// returns; 2 returns while autosave_off [0xf2a7f4] is not 0; anything else saves. The name: text group 53, chosen by
// the byte [0x6a9c9c]: 1 (the adventure) gives 0 (autosave_replay.sav) for a request of 0 and 1 (autosave_history.sav)
// otherwise; any other value gives 2 (autosave.sav). The path: save_dir_path() 0x586410 ("save\" + the player, no
// ending '\') + "\" + the name, to save_game_write 0x50e2c0. sim_day sets the request to 2 when the month [0x91ec08]
// has just become 0 or 6 (0x483db4), after it moved the month and, past 11, the year [0x91ec04] (both ints).
//
// save_write_compressed 0x5c5f80 (__cdecl: the file, the data, its length; ret; returns 1, or 0 without writing for a
// block larger than 1,200,000 bytes): the game's writer of each compressed block of a save, from save_game_write
// (0x50e403) and the map editor's saver (0x5118c0). It writes the compressed length and the data, or 0x80000000 and
// the data as it is when the compression does not help, with _write 0x5cfde3 (__cdecl: the file, the bytes, their
// count; the caller pops). The game's reader (0x5c6020) takes both.
#include "games/zeus/autosave.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "core/save/autosave.h"

namespace zeus::autosave {
namespace {

namespace as = core::save::autosave;

const Site kAfterTick{"sim_after_tick", 0x5123d0, {0xa1, 0x2c, 0x5e, 0x66, 0x00, 0x83, 0xec, 0x64}};
const Site kBlockWrite{"save_write_compressed", 0x5c5f80, {0xa1, 0x04, 0xc1, 0xf9, 0x00, 0x56, 0x8b, 0x74}};
const Site kWrite{"_write", 0x5cfde3, {0x55, 0x8b, 0xec, 0x81, 0xec, 0x14, 0x04, 0x00}};
// lang_get_string(group, index): __cdecl, the caller pops; reads the text table only.
const Site kLangGetString{"lang_get_string", 0x507bf0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x64, 0x9f}};
// save_dir_path(): __cdecl, no arguments; builds "save\<player>" in its own buffer (the game builds it again right
// after, for the save itself).
const Site kSaveDir{"save_dir_path", 0x586410, {0x56, 0x57, 0xbf, 0x1c, 0xb9, 0x63, 0x00, 0x83}};
// lang_text_select(group, index): __cdecl, the caller pops; lang_get_string, the result kept at 0xf13a60 and returned.
// sim_after_tick (0x512420) takes its file name from there; no other code asks for group 53. The numbered name is two
// characters longer than the game's: the path is built in a 100-byte buffer (sim_after_tick's frame) and, in an
// adventure, copied to the 65-byte record of the last save (0x6a7e98, cleared at 0x586762), which "Resume" opens
// (0x4fe0d7); the player's name is at most 31 characters (32 bytes at 0xf2a77c), so at most 60 bytes.
const Site kTextSelect{"lang_text_select", 0x508060, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04}};

constexpr int kBlockLimit = 0x124f80; // 1,200,000: the game's largest block

core::diag::Feature g_feature{"autosave (games/zeus/autosave)"};

const char *Text(int group, int index)
{
    return Function<const char *(__cdecl *)(int, int)>(kLangGetString)(group, index);
}

const char *Folder()
{
    return Function<const char *(__cdecl *)()>(kSaveDir)();
}

const as::Layout kLayout{"zeus",
                         &g_feature,
                         0x665e2c, // editor
                         0xfeb16c, // the request
                         0xf2a7f4, // autosave_off
                         0x6a9c9c, // the kind of game (byte)
                         1,        // the adventure: the one with a replay file
                         0x91ec08, // month
                         0x91ec04, // year
                         0,        // no multiplayer
                         0,        // the first month it autosaves in (and 6)
                         53,
                         {0, {1, 1}, {2, 2}},
                         &Text,
                         &Folder,
                         true,
                         0xf13a60}; // the selected text

void(__cdecl *o_AfterTick)() = nullptr;
as::BlockOriginal o_BlockWrite = nullptr;
as::TextSelectOriginal o_TextSelect = nullptr;

MissionSaved_fn g_missionSaved = nullptr;

void __cdecl AfterTick_detour()
{
    // The start of a mission of an adventure: the game writes autosave_replay and sets the request from 0 to 1 (not in
    // the map editor, where the function does nothing).
    const Var<int> request{kLayout.request};
    const Var<unsigned char> kind{kLayout.kind};
    const bool start = *request == 0 && *kind == kLayout.mainKind;
    as::AfterTick(kLayout, Original(o_AfterTick, kAfterTick));
    if (start && *request == 1 && g_missionSaved) {
        g_missionSaved();
    }
}

const char *__cdecl TextSelect_detour(int group, int index)
{
    return as::TextSelect(kLayout, group, index, Original(o_TextSelect, kTextSelect));
}

int __cdecl BlockWrite_detour(int file, const void *data, int size)
{
    return as::Block(kLayout, file, data, size, kBlockLimit, Original(o_BlockWrite, kBlockWrite),
                     Function<as::GameWrite>(kWrite));
}

} // namespace

void RegisterSettings()
{
    as::RegisterSettings();
}

void OnMissionSaved(MissionSaved_fn fn)
{
    g_missionSaved = fn;
}

void Attach()
{
    const Site *sites[] = {&kAfterTick, &kBlockWrite, &kWrite, &kLangGetString, &kSaveDir, &kTextSelect};
    for (const Site *s : sites) {
        if (!Matches(*s)) {
            core::diag::Disable(g_feature, "a site does not match");
            core_log("zeus: autosave: %s at 0x%lx does not match the known Zeus.exe", s->name,
                     static_cast<unsigned long>(s->address));
            as::Attach(kLayout, false, "a site does not match the known Zeus.exe");
            return;
        }
    }
    // The block writer and the text select first: without sim_after_tick's hook they only ever do the game's own.
    if (!Install(kBlockWrite, &BlockWrite_detour, o_BlockWrite) ||
        !Install(kTextSelect, &TextSelect_detour, o_TextSelect) ||
        !Install(kAfterTick, &AfterTick_detour, o_AfterTick)) {
        core::diag::Disable(g_feature, "the hooks could not be installed");
        as::Attach(kLayout, false, "the hooks could not be installed");
        return;
    }
    as::Attach(kLayout, true, nullptr);
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {
        {&kAfterTick, reinterpret_cast<void *>(&AfterTick_detour)},
        {&kBlockWrite, reinterpret_cast<void *>(&BlockWrite_detour)},
        {&kTextSelect, reinterpret_cast<void *>(&TextSelect_detour)},
    };
    *count = static_cast<int>(sizeof(kDetours) / sizeof(kDetours[0]));
    return kDetours;
}

} // namespace zeus::autosave
