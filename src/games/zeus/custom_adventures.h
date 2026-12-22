// Custom adventures (three faults of the original game): one whose folder has another name than its .pak is missing from
// the list or opens as an empty black map; with many installed the list loses some; a file that is gone or damaged
// is started all the same. Here the files are found in any folder (games/zeus/adventure_files), the list is made whole,
// and Begin Adventure says what is wrong. Not in the adventure editor, which makes and writes folders by the name.
#pragma once

#include "games/zeus/site.h"

namespace zeus::custom_adventures {

// All its hooks, or none (logged). After game_menu, whose message box it uses.
void Attach();

const Detour *Detours(int *count);

} // namespace zeus::custom_adventures
