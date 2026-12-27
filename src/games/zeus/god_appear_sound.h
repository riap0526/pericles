// Each god that appears plays its own sound (god_appear_sound.cpp; the rule and the game's side are in
// god_appear_rule.h).
//
// In the original, with more than one god in the city, the sound of appearing is another god's: the first one that
// takes a turn. The game's own flag is set and cleared around each god's turn so that the god that appears plays it.
// The game still plays the sound itself (on the screen, with sounds on). Only that flag is written: nothing of the
// god, the simulation or the save.
#pragma once

#include "games/zeus/site.h"

namespace zeus::god_appear_sound {

// Checks the places it relies on; left out (logged) when one does not match: the sounds as in the original.
void Attach();

// Around the game's figure_god_action, called by games/zeus/god_attack_sound, which hooks it. The figure whose turn it
// is comes from the game (0xef57ec).
void BeforeTurn();
void AfterTurn();

// god_engage_enter 0x4eaf90 is hooked here: games/zeus/ares_defends has a part in the same hook.
bool EngageEnterHooked();

// For the offline test of ares_defends: the hook, and this part on as if Attach had put it in, or switched off.
const Detour *Detours(int *count);
void SetForTest(bool on);

} // namespace zeus::god_appear_sound
