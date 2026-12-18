// Autosaves in Zeus: the hooks on sim_after_tick and on the save's block writer, and Zeus's addresses for the core's
// rules (core/save/autosave.h).
#pragma once

#include "games/zeus/site.h"

namespace zeus::autosave {

void RegisterSettings(); // [gameplay] autosave_interval, autosave_count (the core's)
// After zeus::timing::Attach: it checks sim_after_tick's first bytes, which our hook changes.
void Attach();

const Detour *Detours(int *count);

} // namespace zeus::autosave
