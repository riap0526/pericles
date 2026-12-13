// Room for people taken forever: the held figure records, freed when a city is loaded.
//
// Zeus.exe keeps 2,000 figure records of 0x184 bytes from 0xdbd788 (number 0 is never used). Some records are left in
// a state the game never clears: +0xe (the state) is 2, "to be removed", and the other 387 bytes are all 0 -- a figure
// deleted as usual (figure_delete clears the whole record) and then given state 2 again through an old number. The
// game's per-tick pass deletes a state-2 figure only when its kind (+0xa) is not 0, and the free list rebuilt after
// loading (0x4d9f40) skips state 2, so such a number is never handed out again. Long-played cities lose a large part of
// their room for people this way.
//
// The fix hooks that rebuild (figure_free_list_rebuild 0x4d9f40, no arguments, ret; called only by city_loaded_setup
// 0x510f6f, for a saved game and a mission start alike) and, before the game's own rebuild runs, writes 0 to +0xe of
// every such record: the record is then all zeros, as figure_delete leaves it, and the game's rebuild puts the number
// in the free list in its own order (from 1,999 down), the same list as for a save that never had those records. It
// also runs the loop figure_delete runs through 0x4e32c0 (0x4e32e6..0x4e3301) for a figure marked as a target (+0x10c
// bit 2; a held record has no mark): every record's +0x82 (a short, the figure it goes after) that names a freed number
// becomes 0, so nobody goes after the new figure that gets the number. Records with anything else in them are never
// touched. The save's format does not change; a game saved after the fix has the records empty, and the original game
// reads it as before.
//
// When it is on: in a game started by hand, unless IMPRESSIONS_PEOPLE_ROOM=original (a play script whose whole run is
// compared with another run sets it, so both are the original game). Automatic runs (core/diag/autorun Requested():
// smoke tests, traces, comparisons) run as the original game, because their evidence is compared with the original's tick by tick, unless
// the run asks with IMPRESSIONS_PEOPLE_ROOM=reclaim (trailing spaces allowed: a test runner pads its variables). The
// state and where it comes from are logged once ("zeus: people room: <reclaim|original> (<why>)"), so a test runner
// can refuse a run that has it on without asking. Each rebuild logs how many records it freed (or, off, found).
//
// A fault while freeing (core/diag Guarded) switches the fix off and the game's rebuild runs as in the original; the
// records freed before the fault stay freed (each is a complete empty record either way). Game thread.
#pragma once

#include "games/zeus/site.h"

namespace zeus::people_room {

struct Freed {
    int records = 0;    // held records freed (or found, when counting only)
    int references = 0; // +0x82 fields set to 0
};

// The held records of a table of count records of stride bytes (record 0 not looked at): with free, their +0xe is
// written 0 and every record's +0x82 naming one of them is written 0; without, only counted.
Freed FreeHeld(unsigned char *table, int count, int stride, bool free);

void Attach();
bool Reclaims(); // the state Attach chose

// The offline tests: Attach's choice (automatic run or not, the variable) without installing the hook.
bool ChooseForTest(bool automatic);

const Detour *Detours(int *count);

} // namespace zeus::people_room
