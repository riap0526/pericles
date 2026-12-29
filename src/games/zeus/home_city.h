// A won city that could not be saved for the missions after it: the game does not look at that, and a colony's start
// clears it from memory. On the next mission's briefing it is still there, so before the mission begins it is written
// once more. When that fails too and a colony is next, the mission does not begin: the game's box says what to do, and
// the player stays at the briefing. Any other mission begins; the box only says when nothing can be saved in this run.
// Without the hook or the box the mission begins as in the game, and a notice in the colony says that the home city
// cannot be read (games/zeus/save_svx). Game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::home_city {

// After game_menu (its box) and save_svx.
void Attach();

const Detour *Detours(int *count);

} // namespace zeus::home_city
