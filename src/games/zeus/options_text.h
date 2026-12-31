// Pericles's own texts for players in the options window: its game's files and folders, the world map, the nature
// sounds as Zeus has them and the debug panel's note on Zeus's own keys. The ones both games
// share are in core/options/option_text and core/options/menu_text.
#pragma once

#include "core/lang/strings.h"

namespace zeus::options_text {

// Gives the core Pericles's own table (before the options window is built).
void Register();

extern const core::lang::Str kOptionsTitle;
extern const core::lang::Str kProductName;

// Replay map when the episode cannot be started again: the box's title, and its line when the city it starts with is missing.
extern const core::lang::Str kReplayCant, kReplayMissingCity;

// The message box when a custom adventure cannot be started: its title and the two texts ({0}: the adventure's name).
extern const core::lang::Str kAdventureCantStart, kAdventureMissing;

// The message box when a won city could not be saved and the colony after it would clear it from memory
// (games/zeus/home_city); its title is one of the first two. The game's box has one line and does not wrap: the first
// time, and each time after it. NeedsRestart: nothing can be saved in this run (also before another mission of that city).
extern const core::lang::Str kEpisodeCant, kHomeCityNotKeptTitle, kHomeCityNotSaved, kHomeCityStillNotSaved,
    kHomeCityNeedsRestart;

// One sentence for the window of Ares's sanctuary while ares_defends is on (games/zeus/ares_sanctuary_text). It stands
// between the game's own sentences about him, so it is written as they are.
extern const core::lang::Str kAresFightsInvaders;

// The debug panel's note for a key Zeus itself uses, chosen for one of our key settings (core::ui::SetGameKeyNote;
// registered by games/zeus/keys); nullptr when the game does not use it.
const char *GameKeyNote(unsigned vk, unsigned mods);

} // namespace zeus::options_text
