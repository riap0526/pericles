// What the game needs besides moved tables when they have more records (games/zeus/relocation.cpp, the larger
// layouts). "Extra" records are those past the counts Zeus.exe 2.1.4.0 was built with: buildings 4000 and up, figures
// 2000 and up, routes 1000 and up.
//
// - Loading a city (save_load 0x50d6e0): the game fills only the records it was built with, so the extra ones are
//   cleared first; they would keep the last city's. Hooked inside the function (0x50d723, after it freed the last
//   city's route data and before the first block is read; the entry is the city zoom's), and only when the whole file
//   is read: with its second argument set the function reads the first 15 blocks only, while the city goes on.
// - Saving a city (save_game_write 0x50e2c0, the only writer): the save file has room for the game's own counts. While
//   a city has an extra record, or ever had one, it is written as a larger city's save (games/zeus/save_svx), never in
//   the game's own format (which would cut it short silently). When the check itself faults, nothing is written, the
//   player is told and the function returns what it returns when it cannot open the file; the file that was there
//   stays.
// - "Ever had one": building_create (0x493e70), figure_create and figure_route_slot (0x4cc650) hand out the numbers,
//   so a number handed out and given back between two looks at the records counts too; so does a city read from a
//   larger city's save. Forgotten when a save of the game's own is loaded or a new city is started (the game clears its
//   records for that at 0x5b0990, without loading anything).
// - Two arrays on the stack have room for 4000 buildings of one kind and no check (0x4c59f9, 0x58aad0): what comes
//   after the 4000th is left out, as if it were not there. Up to 4000 nothing changes.
// - A building of many parts (a temple) needs as many free numbers in a row. building_create looks for them without
//   asking where the table ends (0x493f89): with the last free numbers too few it goes on into what lies behind the
//   table, finds zeros there and accepts them, and the parts are written there. Such a row is refused here: the search
//   goes on and ends as with a full table (the game's own message, nothing is placed, 0x499bca). Only with the larger
//   counts; a row that ends within the table is taken as before, so nothing changes before the 8000th number is near.
//
// The hooks are only installed with the larger layouts. Their places are compared with the known bytes before
// anything is moved; should a hook still fail afterwards, the game's function that saves is made to do nothing: a
// city must never be written without its extra records.
// The figures' numbers past 1999 are handed out in games/zeus/people_room.
#pragma once

#include "games/zeus/site.h"

namespace zeus::larger_tables {

// Every place hooked here has the known bytes (before the tables move). False: the larger layouts are refused.
bool SitesMatch();

// After the tables moved to a larger layout, before the other hooks.
void Attach();

// The extra records in use: a building or figure with a state, a route with an owner.
struct Extra {
    int buildings = 0, figures = 0, routes = 0;
    bool Any() const
    {
        return buildings > 0 || figures > 0 || routes > 0;
    }
};
Extra Count();

// A figure got an extra number (games/zeus/people_room; the buildings are seen here): from then on the city counts as
// larger until the next one is loaded or started, because other records may still name that number after the figure is
// gone.
void ExtraFigureMade();

// Whether the city must not be saved now: Count, or an extra building or figure ever made.
bool TooLargeToSave();

// How a save with this "with the parent city" argument is written: in the game's own format, in the larger cities'
// format (games/zeus/save_svx: the city needs it now or did since it was loaded or started, or it is a colony whose
// parent city's file is in that format), or not at all (the check itself failed).
enum class Fit { Fits, Larger, Unknown };
Fit Decide(int parent);

// The city was read from a larger city's save (games/zeus/save_svx): it is written as one from now on.
void MarkLarger();

// After a recorded tick: whether an extra record is in use, and every hundred ticks whether every byte of the extra
// records is 0. A comparison with the unmoved game means nothing once either is seen: logged at once, and the test
// runner refuses the run. Every 2,500 ticks a line that nothing was.
void TickCheck();

// The offline tests: what stands for the trampolines of the two hooks inside a function, and where the skipped store of
// 0x4c59f9 goes on.
void SetStoreForTest(void *next, void *skip);
void SetLoadForTest(void *next);
void SetRowForTest(void *next, void *refused);
const Detour *Detours(int *count);

} // namespace zeus::larger_tables
