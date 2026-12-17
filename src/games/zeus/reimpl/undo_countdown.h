// The undo button's countdown of Zeus.exe 2.1.4.0, run every tick, our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4a7a50: while undo is possible, its countdown (0xda2368) goes down; at its end, or when 0x91bca4 is set, undo is
// turned off and the two blocks it kept are cleared. For some kinds of the last action nothing more is looked at;
// else undo is turned off when no building was kept, or a kept building changed (state 2, 4 or 5, another tile or
// type; for action 2, a kept building with people). eax is what the original leaves (no caller reads it).
int __cdecl UndoReduceTimeAvailable();

extern const core::reimpl::Replaced kUndoReduceTimeAvailable;

} // namespace zeus::reimpl
