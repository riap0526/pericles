// A player's name out of the game's own list of names (text group 197), shown in the language in use (core/lang/player_names.h):
// in every sentence with [player_name], in the head of a message, in the roster and in the box of a new player. The player's
// name in memory, the files and the saves keep the English one, and in the editors, which type other names in the same
// place, everything is as it is.
#pragma once

#include "games/zeus/site.h"

namespace zeus::player_names {

// After language::Attach. Nothing without a language to choose.
void Attach();

// The offline tests: the detour, and the two calls (5 bytes each at `at`) made ours, which call the function called before.
const Detour *Detours(int *count);
bool TakeRosterCall(BYTE *at);
bool TakeBoxCall(BYTE *at);
void PrepareForTest(); // Attach without the hooks

} // namespace zeus::player_names
