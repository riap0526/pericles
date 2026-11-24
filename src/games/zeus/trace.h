// Zeus's part of the tick trace (core/diag/trace.h): the save's block table as the game fills it at run time
// (save_game_table 0x63c2d0, 139 descriptors), the exe's .data range, and the C runtime's rand state 0x662e30 that
// trace mode gives the simulation as a sequence of its own (games/zeus/timing: RunTick). Only when the smoke test's
// script asks for a trace.
#pragma once

namespace zeus::trace {

// From games/zeus/timing's Attach, after the smoke test started: checks the places trace mode needs (rand, the
// drawn-frame put-back) and starts the core's trace with the game's callbacks. drawnOk: every city drawing can be put
// back, the random number state included (timing.cpp). True when trace mode is on.
bool Attach(bool drawnOk, long (*ticks)(), int (*screen)(), unsigned (*frame)(), int (*speed)());

// The C runtime's rand state (nullptr when trace mode is off or rand is not the known one).
volatile unsigned long *CrtRandState();

// Offline tests only (test_restore): trace mode on the copy of the game's memory, writing to path, without the site
// checks and the file hashing of Attach.
bool AttachForTest(long ticks, long perFrame, unsigned long seed, const wchar_t *path, long (*gameTicks)(),
                   int (*screen)(), unsigned (*frame)(), int (*speed)());

} // namespace zeus::trace
