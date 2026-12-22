// Which god plays the sound of appearing (games/zeus/god_appear_sound): the rule alone, without the game.
//
// The game keeps one flag for "a god appears" (0xef618d), without saying which god. figure_god_action 0x4c5d40 plays
// the sound of appearing at its end (0x4c851c) for the god whose turn it is, when the flag is set, and clears it.
//   - A god that teleports during a fight in its own turn (0x4eb39c, 0x4eb908, most times 0x4eb068) sets the flag
//     there, and the same turn plays it: the right god.
//   - Entering action 0x51 with the target far away also begins a teleport (god_engage_enter 0x4eaf90, 0x4eb068), and
//     god_set_action is called from outside the god's turn too: then the next god that takes a turn plays it.
//   - A god put on the map (0x482d55, 0x4c5797, 0x4e63b2, 0x4e6549, 0x4e96a1) or told to appear by other code
//     (god_set_action with action 0x0a, 0x4aba61) is flagged between the turns. In action 0x0a the first nine turns
//     return before the end (0x4c62af..0x4c62be: the figure's +0x36 counts to 10), so with another god in the city
//     that one always takes the flag: its own voice, and only when it is on the screen itself. A god alone in the
//     city plays its own sound, at its tenth turn.
//
// The rule: the sound is kept for the god that began to appear (action 0x0a, not so at the end of its last turn) or
// to teleport until one of its own turns plays it. Before each god's turn the flag is set when the sound is this god's, cleared
// when not; after it, a flag still set was not played and is kept for this god, not left to the next one. So each god
// that appears plays its own sound once, when it would if it were alone, and two that appear at once both play.
//
// A game saved while a god is appearing and loaded again: that god may play its sound once more.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zeus::god_appear {

constexpr std::uint8_t kAppearAction = 0x0a;

class Turns {
public:
    // The god began a teleport outside its own turn: its next turn plays the sound.
    void Teleports(std::size_t figure);

    // Before the god's turn: what the game's flag is to be.
    bool Before(std::size_t figure, std::uint8_t action);

    // After the turn: used, a god still in use there; its action; the game's flag. The flag is then to be cleared.
    void After(std::size_t figure, bool used, std::uint8_t action, bool flag);

private:
    struct One {
        bool appearing = false; // in action 0x0a at the end of its last turn
        bool owed = false;      // its sound has not been played yet
        bool teleports = false; // the sound of a teleport has not been played yet
    };
    One &At(std::size_t figure);
    std::vector<One> m_gods; // by figure
};

} // namespace zeus::god_appear
