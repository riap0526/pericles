// The game's animations on a computer that has been on for more than about 24.8 days (core/sim/frame_timers.h).
#pragma once

namespace zeus::uptime {

// From the game layer's attach: the hook on the game's animation timers (not installed: the game's own way).
void Attach();

// ---- For the offline tests. ----
void __cdecl TimersDetour();

} // namespace zeus::uptime
