// When a god's missile attack gets its attack sound (games/zeus/god_attack_sound): the rule alone, without the game.
//
// Two of the god's attacks play the attack sound (figure_attack_sound 0x4d9d20 -> figure_sound_attack(figure, 1),
// sounds 3 and 4 of the god) only while the attack animation is at frame 0, and set the frame back to 0 themselves
// when a round ends: action 0x52 (god_attack_action 0x4eb5f0, all gods) and action 0x11 (a case of
// figure_god_action 0x4c5d40, five rounds). The frame moves on at the end of that same call of figure_god_action, so
// when the god's animation moves one step every tick, frame 0 is never seen at the next call and the sound never
// plays (the missile still flies).
//
// The rule looks at the god before and after one call of figure_god_action. "The next shot is confirmed" when the
// god is (still) in action 0x52 or 0x11 with its round counter (+0x92) not 0, and the call changed the action or the
// counter:
//   - 0x52: entered from another action, or entered again after a round (god_attack_enter 0x4eb4a0 sets the counter
//     from 0 to 1 only while the target is still there). The call that ends a round (1 -> 0) does not count.
//   - 0x11: entered (counter 5), or a round ended and the counter, one less, is still above 0.
// Then, by the frame after the call (it has moved on already; the next call sees the same value):
//   - 0: the game plays the sound itself at the next call (frame 0 with the counter set): nothing of ours.
//   - 1 .. the launch frame: the frame does not come back to 0 in this round, a missile will follow: we play it.
//   - past the launch frame: no missile in this round (it goes straight to its end): nothing; the next round's
//     confirmation plays it.
// So each missile gets one sound, from the game or from us; the first one too, and none after the target is gone.
// No state is kept between calls.
#pragma once

#include <cstdint>

namespace zeus::god_attack {

constexpr std::uint8_t kAttackAction = 0x52; // god_attack_action
constexpr std::uint8_t kVolleyAction = 0x11; // five rounds, in figure_god_action

struct GodState {
    bool god = false;         // a figure of kind 67 in use
    std::uint8_t action = 0;  // +0x38
    std::uint8_t counter = 0; // +0x92
    std::uint8_t frame = 0;   // +0x1
};

enum class Shot {
    None,      // no shot confirmed by this call
    Game,      // confirmed; the game plays the sound itself at the next call
    Ours,      // confirmed; we play it now
    NoMissile, // confirmed, but no missile in this round
};

// launchFrame: the god's frame that launches the missile (the game's table 0x63a8c4 by the god's object), or < 0
// when it is not known (then a confirmed shot with a frame past 0 is played).
Shot Decide(const GodState &before, const GodState &after, int launchFrame);

} // namespace zeus::god_attack
