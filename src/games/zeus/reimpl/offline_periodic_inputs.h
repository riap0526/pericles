// The offline comparison's inputs for the month's, the year's and the tick's jobs and the small queries that go with
// them (games/zeus/reimpl/year_month_counters, season_and_city, event_god_queries, war_and_moves, tick_counters and
// their matched functions; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// Which state a function is given.
enum PeriodicInput {
    kPeriodicCity,          // the city's month and year values, the population history, the tick counters
    kPeriodicOrchards,      // the buildings' state, type, age and harvest, the month; this not read
    kPeriodicOrchardOne,    // the same, and a building's number; this not read
    kPeriodicGods,          // the gods' records (what 0x4e8bf0 reads); no arguments
    kPeriodicCost,          // the count of type 0x85 and the shares' values; no arguments
    kPeriodicUnrest,        // the buildings' state, +5 and unrest; this not read
    kPeriodicYearObject,    // the year, the month, the cycle's sums; this 0xfe6908
    kPeriodicCityRecord,    // the city's dwords; this 0xfe6a58
    kPeriodicTierObject,    // the level and the money; this 0xff80d0
    kPeriodicEvent,         // the events' kind, flags, stage; this an event
    kPeriodicGod,           // the gods' numbers; this a god, and a flag
    kPeriodicBuildingType,  // the buildings' type, people and closed byte; a building
    kPeriodicFigure,        // the figures' kind, tile and route, the routes' directions; a figure and a count of steps
    kPeriodicMonster,       // the monster kinds' records (a kind each); this one of 256 records
    kPeriodicBest5,         // five ints in a buffer of the caller's (kBufferArgs)
    kPeriodicUndo,          // the undo button's state and the buildings it kept; no arguments
};

void PeriodicSynthetic(core::reimpl::offline::Feed &f, PeriodicInput which);
void PeriodicReal(core::reimpl::offline::Feed &f, PeriodicInput which);
// What fills best_of5's five ints: around the multiples of 100 it tells apart, of either sign, at times any.
void Best5Fill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);
template <PeriodicInput W> void PeriodicSyntheticOf(core::reimpl::offline::Feed &f)
{
    PeriodicSynthetic(f, W);
}
template <PeriodicInput W> void PeriodicRealOf(core::reimpl::offline::Feed &f)
{
    PeriodicReal(f, W);
}

} // namespace zeus::reimpl::offline
