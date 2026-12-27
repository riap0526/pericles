#include "games/zeus/god_appear_sound.h"

#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/ares_defends.h"
#include "games/zeus/god_appear_rule.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/site.h"

// Evidence (Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57), read by disassembly:
//   figure_god_action 0x4c5d40, its end: 0x4c851c reads the flag 0xef618d; set: 0x4c852f push 9, push the current
//     figure (0xef57ec), call god_sound 0x4dc180, 0x4c853a clears it. The flag has no other reader; it is set at the
//     nine places in god_appear_rule.h.
//   god_engage_enter 0x4eaf90: __thiscall (this = the gods' object 0xef5dd4), the figure, ret 4; called only by
//     0x4eaf48, the gods' function for entering an action, for action 0x51. With the target more than 5 tiles away it
//     begins a teleport: the flag (0x4eb068) and bit 4 of the figure's +0x10c.
// Figure record (0x184 bytes from 0xdbd788): +0xa kind, +0xe state (0 = free), +0x38 action.
namespace zeus::god_appear_sound {
namespace {

using zeus::Install;
using zeus::Matches;
using zeus::Original;
using zeus::Site;
using zeus::Var;

const Site kPlays{"god_appear_play", 0x4c852f, {0x6a, 0x09, 0x51, 0xe8, 0x49, 0x3c, 0x01, 0x00}};
const Site kEngageEnter{"god_engage_enter", 0x4eaf90, {0x83, 0xec, 0x10, 0x53, 0x8b, 0x5c, 0x24, 0x18}};
const Var<int> kCurrentFigure{0xef57ec};
const Var<unsigned char> kAppearFlag{0xef618d};
constexpr unsigned char kGodKind = 67;
constexpr DWORD kKind = 0xa, kState = 0xe, kAction = 0x38;

using EngageEnter_fn = void(__fastcall *)(void *, void *, int); // __thiscall: ecx, edx unused
EngageEnter_fn o_EngageEnter = nullptr;

core::diag::Feature g_feature{"the gods' own sounds of appearing (games/zeus/god_appear_sound)"};
bool g_on = false;
int g_figure = 0; // whose turn it is; 0: not one of ours
long g_kept = 0;
long g_outside = 0;
god_appear::Turns g_turns;

struct Entering {
    int figure = 0;
    bool was = false, read = false;
};

const unsigned char *Record(int figure)
{
    return At<const unsigned char>(kFigureTable) + static_cast<DWORD>(figure) * kFigureTable.size;
}

bool God(const unsigned char *r)
{
    return r[kKind] == kGodKind && r[kState] != 0;
}

void Before(void *)
{
    const int figure = *kCurrentFigure;
    if (figure <= 0 || static_cast<DWORD>(figure) >= kFigureTable.Count() || !God(Record(figure))) {
        return;
    }
    const bool was = *kAppearFlag != 0;
    const bool own = g_turns.Before(static_cast<std::size_t>(figure), Record(figure)[kAction]);
    *kAppearFlag = own ? 1 : 0;
    g_figure = figure;
    if (was && !own && ++g_kept == 1) {
        core_log("zeus: gods' sounds of appearing: the first one kept from another god (figure %d)", figure);
    }
}

void After(void *)
{
    const unsigned char *r = Record(g_figure);
    g_turns.After(static_cast<std::size_t>(g_figure), God(r), r[kAction], *kAppearFlag != 0);
    *kAppearFlag = 0;
}

void BeforeEnter(void *p)
{
    Entering &e = *static_cast<Entering *>(p);
    if (e.figure <= 0 || static_cast<DWORD>(e.figure) >= kFigureTable.Count() || !God(Record(e.figure))) {
        return;
    }
    e.was = *kAppearFlag != 0;
    *kAppearFlag = 0;
    e.read = true;
}

void AfterEnter(void *p)
{
    const Entering &e = *static_cast<Entering *>(p);
    const bool began = *kAppearFlag != 0;
    if (began && e.figure == g_figure) {
        return; // in its own turn: the game plays it at the end of the turn
    }
    *kAppearFlag = e.was ? 1 : 0;
    if (began) {
        g_turns.Teleports(static_cast<std::size_t>(e.figure));
        if (++g_outside == 1) {
            core_log("zeus: gods' sounds of appearing: the first teleport begun outside the god's turn (figure %d)",
                     e.figure);
        }
    }
}

void __fastcall EngageEnter_detour(void *gods, void *edx, int figure)
{
    Entering e;
    e.figure = figure;
    if (core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &BeforeEnter, &e);
    }
    ares_defends::Entering ares; // inside our own part: a teleport it takes back is none for the sound
    if (!ares_defends::BeforeEnter(ares, figure)) {
        Original(o_EngageEnter, kEngageEnter)(gods, edx, figure);
        ares_defends::AfterEnter(ares);
    }
    if (e.read && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &AfterEnter, &e);
    }
}

} // namespace

void Attach()
{
    for (const Site *s : {&kPlays, &kEngageEnter}) {
        if (!Matches(*s)) {
            core_log("zeus: gods' sounds of appearing: %s does not match: as in the original", s->name);
            core::diag::Disable(g_feature, "a site does not match");
            return;
        }
    }
    if (!Install(kEngageEnter, &EngageEnter_detour, o_EngageEnter)) {
        core_log("zeus: gods' sounds of appearing: god_engage_enter could not be hooked: as in the original");
        core::diag::Disable(g_feature, "god_engage_enter could not be hooked");
        return;
    }
    g_on = true;
    core_log("zeus: gods' sounds of appearing: each god plays its own");
}

bool EngageEnterHooked()
{
    return o_EngageEnter != nullptr;
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {{&kEngageEnter, reinterpret_cast<void *>(&EngageEnter_detour)}};
    *count = 1;
    return kDetours;
}

void SetForTest(bool on)
{
    g_on = on;
    if (!on) {
        core::diag::Disable(g_feature, "the offline test");
    }
}

void BeforeTurn()
{
    g_figure = 0;
    if (g_on && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &Before, nullptr);
    }
}

void AfterTurn()
{
    if (g_figure && core::diag::Enabled(g_feature)) {
        core::diag::Guarded(g_feature, &After, nullptr);
    }
    g_figure = 0;
}

} // namespace zeus::god_appear_sound
