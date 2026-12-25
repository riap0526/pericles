// Autosaves in Zeus: the hooks on sim_after_tick and on the save's block writer, and Zeus's addresses for the core's
// rules (core/save/autosave.h).
#pragma once

#include "games/zeus/site.h"

namespace zeus::autosave {

void RegisterSettings(); // [gameplay] autosave_interval, autosave_count (the core's)
// After zeus::timing::Attach: it checks sim_after_tick's first bytes, which our hook changes.
void Attach();

// Called after the game has saved the start of an adventure's mission (autosave_replay), on the game thread.
using MissionSaved_fn = void (*)();
void OnMissionSaved(MissionSaved_fn fn);

const Detour *Detours(int *count);

} // namespace zeus::autosave
