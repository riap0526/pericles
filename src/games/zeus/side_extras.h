// [ui] side_extras in Zeus: the game speed and a pause button in the inset panel below the side panel, Pericles's and the
// game's own (core/ui/side_extras is the rule; here are Zeus's addresses). On every screen with a city's side panel; clicked
// on the city screen only. The campaign map and the editors have the panel without the block. Off: no panel, the sidebar's
// own stone (games/zeus/sidebar_space).
#pragma once

#include "games/zeus/site.h"

namespace zeus::side_extras {

// Start-up, after resolution, side_panel, the painter, keys (its texts) and options_original: resolution, sidePanel (its
// hooks, whatever its setting) and painter: theirs are in.
void Attach(bool resolution, bool sidePanel, bool painter);

// Offline test: attached without looking at the game's bytes.
void AttachForTest();

} // namespace zeus::side_extras
