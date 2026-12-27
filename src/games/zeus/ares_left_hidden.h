// Ares back in the city when the army he went with came home without a battle.
//
// Zeus.exe: when Ares goes with an army (ares_join_army 0x4e7610) the army's event gets bit 0x1000 at +0x28, and his
// figure the action 0x22, then 0x23, in which he is hidden and does nothing. Only ares_leave_army 0x4c5780 lets him out,
// and only the end of a battle calls it (0x461a5d in battle_resolve 0x461540). An army that comes back without one (too
// late, the city no longer fits, won before the battle, the mission over) leaves him hidden: he does not walk in the
// city any more and every prayer to him is refused. Nothing the player would think of brings him back.
//
// The fix hooks gods_monthly_update (0x4e69a0, no arguments, ret; called only by sim_day, 0x483fe6, once a month) and,
// after the game's own work, calls the game's ares_leave_army when the city's own Ares is in action 0x22 or 0x23 and no
// event says he is with an army on its way. He only joins an army whose event is in state 6 already, his action and the
// event's bit are written in one call, and the event leaves state 6 in the call that lets him out, so between them he is
// never taken for left behind. A saved game in which he was left hidden is put right within a month. Nothing new is
// saved; only values the game itself writes.
//
// When it is on: in a game started by hand, unless IMPRESSIONS_ARES_LEFT=original (a run by hand compared with another
// one). Automatic runs (core/diag/autorun Requested()) run as the original game, because their evidence is compared with
// the original's tick by tick, unless the run asks with IMPRESSIONS_ARES_LEFT=release. Trailing spaces are allowed: a
// test runner pads its variables to one length. Nothing is shown to the player and nothing is in the settings.
//
// Log: "zeus: Ares left hidden: <release|original> (<why>)" once at the start, and a line each time he is let out.
//
// Threads: the game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::ares_left_hidden {

// Checks the two places it relies on and hooks the first; as in the original (logged) when one does not match.
void Attach();

// For the offline test: the hook, whether it lets him out, and the choice with "automatic" given.
const Detour *Detours(int *count);
bool Releases();
bool ChooseForTest(bool automatic);

} // namespace zeus::ares_left_hidden
