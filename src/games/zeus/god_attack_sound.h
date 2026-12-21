// The gods' attack sound with each missile (god_attack_sound.cpp; the rule is god_attack_rule.h).
//
// With the gods' animations one step per tick (games/zeus/timing), the two missile attacks that play the attack sound
// only at frame 0 never get to play it. figure_god_action is wrapped: after each call, when the god's next shot is
// confirmed and the game will not play the sound itself, the game's own figure_sound_attack(figure, 1) is called (it
// picks sound 3 or 4, and plays it only as it plays any figure sound: on the screen, with sounds on, not twice at
// once). The C runtime's rand, which that function draws from and the simulation uses too, is put back as it was,
// so the simulation goes on exactly as without the sound. Nothing is written to the god or to the save.
#pragma once

namespace zeus::god_attack_sound {

// From zeus_attach (before game_main runs), after games/zeus/timing: checks the sites and hooks figure_god_action;
// left out (logged) when a site does not match: no attack sound with the missiles, as before.
void Attach();

} // namespace zeus::god_attack_sound
