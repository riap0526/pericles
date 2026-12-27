// [gameplay] ares_defends: while enemy soldiers are on land in the city, its own Ares goes and fights them when he is
// out walking, as Hera does in the original, but on foot; the Dragon that follows him attacks them too. Off (the
// default): every hook here calls the game's function and nothing else.
//
// Nothing new is saved: Ares uses the game's own action for fighting (0x51), the Dragon its own (0xf), so a city saved in
// the middle of it goes on in the original game, by the original's rules.
//
// Threads: the game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::ares_defends {

void RegisterSettings();

// Checks the places it relies on and hooks four of them; as in the original (logged) when one does not match. After
// god_attack_sound's Attach: god_appear_sound hooks the fifth, god_engage_enter.
void Attach();

// The setting is on and nothing switched it off: he does go after them (games/zeus/ares_sanctuary_text says so).
bool Active();

// Around the game's god_engage_enter 0x4eaf90 (a god starts to fight or picks another enemy), called by
// games/zeus/god_appear_sound, which hooks it: inside what that does for the sound, so a teleport taken back here is
// none for the sound either.
struct Entering {
    int figure = 0;
    bool ares = false;          // this is about the city's own Ares, with the setting on
    bool stays = false;         // walks on: the game's function is left out
    unsigned char appear = 0;   // the game's flag for the sound of appearing before the call
};
// True: this enemy-less moment was dealt with here (he walks on instead of disappearing) and the game's function is not
// to be called.
bool BeforeEnter(Entering &e, int figure);
void AfterEnter(Entering &e);

// For the offline test: the hooks, whether Attach put them in, and the setting without the settings file, as if it had.
const Detour *Detours(int *count);
bool Attached();
void SetForTest(bool on);

} // namespace zeus::ares_defends
