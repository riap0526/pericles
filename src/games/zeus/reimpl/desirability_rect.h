// The rectangle version of the desirability spread of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): ring
// after ring around a rectangle, each ring added to the desirability grid by the original's ring function. Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The desirability grid: one signed byte a tile, 228 a row, from the map's start offset. The original's ring function
// does not check the map's edges, so a ring past an edge writes before or after the grid; the registration declares
// the bytes a rectangle near the edge can reach.
constexpr DWORD kDesirabilityGrid = 0xc9b4e8;

// 0x4937b0 (x0, y0, x1, y1, value, every, step, range): range above 6 is 6; range 0 or less returns at once. Ring k
// (k = 0 .. range - 1) is the original's ring function on (x0 - k, y0 - k, x1 + k, y1 + k, value); a counter that
// starts at 1 adds step to the value each time it reaches every, then starts again from 0. No call site reads eax.
int __cdecl DesirabilityAddRect(int x0, int y0, int x1, int y1, int value, int every, int step, int range);

// 0x493700 (x0, y0, x1, y1, value), still the original's: adds the value to every tile of the ring one tile outside
// the rectangle, each clamped to -100 .. 100.
extern const core::site::Site kDesirabilityAddRing;

extern const core::reimpl::Replaced kDesirabilityAddRect;

} // namespace zeus::reimpl
