// The offline comparison's inputs for the jobs that write through pointers into the game's tables (games/zeus/reimpl/
// house_day_jobs, city_event_methods, legion_figure_jobs, terrain_context and their matched functions;
// offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// Which state a function is given.
enum PointerInput {
    kPointerHouses,    // the buildings' state, +5, services, water, desirability and its grid, timers; no arguments
    kPointerCoverage,  // the same buildings and people; the four fixed pointers of 0x566a90 (or of 0x5669f0)
    kPointerCoverageB, //
    kPointerGranaries, // the storage records and the granaries; no arguments
    kPointerUnlink,    // the buildings' type and +0x2a; a figure's number (this not read)
    kPointerCitiesYear, // the 22 foreign cities' flag and yearly counters; no arguments
    kPointerYearBlock, // the year's block of the city (0xfe9724 .. 0xfe9843) and its counts; no arguments
    kPointerCity,      // a foreign city's +0x164, +0x1e8, +0x1f0; this a city, an amount
    kPointerQueue,     // the queue at 0x7796d0 (its count around 2,000); this the queue, a record (kBufferArgs)
    kPointerRoutes,    // the routes' cities and states; this the routes, two cities
    kPointerEvents,    // the events' kind and number, their count; this the events, the one before (or 0)
    kPointerInvasion,  // the same, and a flag
    kPointerArmies,    // the companies and the figures they hold; no arguments
    kPointerFigures,   // the figures' state, type, action, damage and target; no arguments
    kPointerUnlinkTarget, // the same; a figure's number (this not read)
    kPointerScratch,   // the figures' scratch table; no arguments
    kPointerTerrain,   // a context table with its count as a call site gives them, the neighbour flags, the view
    kPointerNeighbours, // the neighbour flags; no arguments
    kPointerMessages,  // the 20 message delays; no arguments
};

void PointerSynthetic(core::reimpl::offline::Feed &f, PointerInput which);
void PointerReal(core::reimpl::offline::Feed &f, PointerInput which);
// What fills the queue's record given (16 bytes): a dword, the byte at +4 and the byte at +0xd that it is ranked by.
void QueueRecordFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);
template <PointerInput W> void PointerSyntheticOf(core::reimpl::offline::Feed &f)
{
    PointerSynthetic(f, W);
}
template <PointerInput W> void PointerRealOf(core::reimpl::offline::Feed &f)
{
    PointerReal(f, W);
}

} // namespace zeus::reimpl::offline
