// See home_city.h. Zeus.exe 2.1.4.0, SHA256 382bcd28...0a57, disassembled.
#include "games/zeus/home_city.h"

#include "core/diag/autorun.h"
#include "core/diag/guard.h"
#include "core/lang/strings.h"
#include "core/log.h"
#include "core/options/named_text.h"
#include "games/zeus/game_menu.h"
#include "games/zeus/options_text.h"
#include "games/zeus/save_svx.h"

#include <cstring>

namespace zeus::home_city {
namespace {

// The OK of several screens, by game_screen: no arguments, ret, and nobody looks at a result (calls at 0x424eaa,
// 0x51650b and 0x5c30c0; the briefing's button has it in its table, 0x5e9ed0). On a mission's briefing it begins the
// mission (0x420390) and then sets the city's screen. The beginning reads the home city's file and, for a colony, clears
// the city in memory (0x420a7b).
const Site kConfirm{"screen_ok", 0x4214f0, {0xa0, 0xdd, 0xa6, 0xf2, 0x00, 0x53, 0x33, 0xdb}};
constexpr unsigned char kBriefing = 0x35;
const Var<unsigned char> kScreen{0xf2a6dd};
const Var<char> kRedraw{0xf2a6ce};

using Void_fn = void(__cdecl *)();
Void_fn o_Confirm = nullptr;

core::diag::Feature g_feature{"a home city that was not saved is saved before the next mission (games/zeus/home_city)"};

struct Message {
    const core::lang::Str *title, *text;
};

void SayNow(void *p)
{
    const Message &m = *static_cast<const Message *>(p);
    game_menu::ShowMessage(core::lang::Tr(*m.title), *m.text);
}

// An automatic run has nobody to close the box: only the log, unless it asks for the box (to take its picture).
bool BoxAllowed()
{
    char v[8] = "";
    return !core::diag::autorun::Requested() ||
           (GetEnvironmentVariableA("IMPRESSIONS_HOME_CITY_BOX", v, sizeof(v)) != 0 && std::strcmp(v, "show") == 0);
}

// False: the player cannot be told, so the mission is not held back either.
bool Tell(Message m)
{
    if (!game_menu::Available() || !core::diag::Enabled(g_feature)) {
        return false;
    }
    if (!BoxAllowed()) {
        return true;
    }
    core::diag::Restore undo;
    undo.Save(kScreen.ptr()); // the box runs on a screen of its own
    if (!core::diag::Guarded(g_feature, &SayNow, &m, &undo)) {
        *kRedraw = 1;
        return false;
    }
    return true;
}

int g_held = 0; // how often this mission did not begin

// Whether the mission must not begin now.
bool Held()
{
    const save_svx::HomeCity home = save_svx::SaveHomeAgain();
    if (home == save_svx::HomeCity::Safe) {
        return false;
    }
    const bool restart = home == save_svx::HomeCity::NeedsRestart;
    if (!save_svx::ColonyIsNext()) { // it goes on with the city in memory, or does not need it
        if (restart) {
            Tell({&options_text::kHomeCityNotKeptTitle, &options_text::kHomeCityNeedsRestart});
        }
        return false;
    }
    if (!Tell({&options_text::kEpisodeCant, restart      ? &options_text::kHomeCityNeedsRestart
                                            : g_held > 0 ? &options_text::kHomeCityStillNotSaved
                                                         : &options_text::kHomeCityNotSaved})) {
        core_log("home city: not saved, and the player cannot be told before the colony begins");
        return false;
    }
    core_log("home city: not saved: the colony does not begin, the city stays in memory");
    ++g_held;
    *kRedraw = 1;
    return true;
}

void __cdecl Confirm_detour()
{
    const bool begins = *kScreen == kBriefing;
    if (begins && Held()) {
        return;
    }
    Original(o_Confirm, kConfirm)();
    if (begins) {
        save_svx::ForgetHome(); // from here on another city may be in memory
        g_held = 0;
    }
}

} // namespace

void Attach()
{
    if (!Matches(kConfirm) || !Install(kConfirm, &Confirm_detour, o_Confirm)) {
        core::diag::Disable(g_feature, "its place in the game does not match, or could not be hooked");
        return;
    }
    core_log("home city: one that was not saved is saved again before the next mission begins");
}

const Detour *Detours(int *count)
{
    static const Detour kDetours[] = {{&kConfirm, reinterpret_cast<void *>(&Confirm_detour)}};
    *count = 1;
    return kDetours;
}

} // namespace zeus::home_city
