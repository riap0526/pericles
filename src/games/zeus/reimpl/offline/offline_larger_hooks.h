// The hooks the larger tables put in front of the game's functions, for the offline comparison in the larger layout
// (core/reimpl/offline, LargerHook), and the inputs that compare each of them with itself (HookProbe).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

const core::reimpl::offline::LargerHook *LargerHooks(int *count);
const core::reimpl::offline::HookProbe *HookProbes(int *count);
// False (and why) when one of them was switched off after a fault.
bool LargerHooksHold(std::string *why);

// The state in which the game has no free number of its own for a figure: the ring of free numbers (0xdbb84c) empty,
// its head at head. The figures past the game's own count are what the caller made of them. For a generator of a
// function that makes figures: with an input given as it is (Input::asItIs), the figure made gets a number past the
// game's count.
void EmptyFigureRing(core::reimpl::offline::Feed &f, int head);

} // namespace zeus::reimpl::offline
