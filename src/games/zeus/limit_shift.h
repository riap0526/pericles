// A test of the larger tables with numbers past the original's: the shift test. Only in a traced run with the larger
// counts, and only when the run asks (IMPRESSIONS_LIMIT_SHIFT=on; "off" or anything else: nothing, as without it).
//
// Before the first recorded tick the loaded city is renumbered: every building, figure and route gets its number plus
// its kind's shift (Widest(): as far up as the larger tables allow), and every field that holds such a number is
// changed with it. The order of the records stays the same and the low numbers are left empty, so the game, walking its
// tables from the low numbers up and skipping empty records, does the same things in the same order, only with larger
// numbers. New numbers are handed out
// from the shifted start (buildings and routes from the shift plus 1: two hooks); figures get theirs from the game's
// own ring of free numbers, which is renumbered with the rest, and the numbers past 1,999 the larger tables hand out
// (games/zeus/people_room) are not used.
//
// The renumbering is an involution: numbers 1 .. n-1 of a table and the same numbers plus the shift change places
// (records, and values in fields); everything else (0, the special negative values, the numbers the game's loops stop
// at) stays. Done twice it gives back what was there. At every recorded tick's start and end the trace hashes a copy:
// the exe's .data and the larger tables copied, then renumbered back (core/diag/trace View). A shifted run is then
// compared with a run of the same build and save without the shift: any field that holds a number and is missing from
// the list below (or one listed that holds something else) makes the two differ, as soon as the game reads it or the two
// runs hold different numbers there. A field that keeps the same old number in both and is never read again does not.
//
// IMPRESSIONS_LIMIT_SHIFT=loaded: the same, for a city read from a larger city's save that a shifted run wrote (it is
// shifted already): nothing is renumbered, only the figures' free ring, which the game rebuilt from the low numbers
// after loading, is rebuilt by the same rule on the shifted numbers. Such a run continued from the save is compared with
// a run that continued from the game's own save of the unshifted city at the same tick.
//
// What it cannot prove: the figure numbers past 1,999 as the larger tables hand them out (not used here), and anything
// that depends on a number in another way than its order. The one such place known, a monster's random building (a random
// number divided by the highest number in use), picks here what the city with its own numbers would pick
// (PickAsUnshifted): in a renumbered city it would nearly always find the first building, the numbers below being empty.
// That the game's own code picks rightly past the original's counts is therefore shown by an offline test, not by a run.
#pragma once

#include "core/diag/trace.h"
#include "core/hook/limit_table.h"

#include <cstddef>

namespace zeus::limit_shift {

// The shifts: buildings, figures, routes. Each kind's shifted numbers must stay inside its larger table: with buildings
// counted to 8,000 the buildings' shift is 4,000 (1 .. 3,999 and 4,001 .. 7,999), figures 1,999 .. 4,000, routes
// 999 .. 2,000. The defaults are those (the offline tests use them); a run uses Widest().
struct Shift {
    int buildings = 4000, figures = 4000, routes = 2000;
};

// The widest shifts the larger tables allow: each kind's numbers 1 .. n-1 moved up to the top of its table, the shift
// a multiple of 16 (so code that takes a number modulo a power of two up to 16 sees the same remainder). With the counts
// 8,000, 6,000 and 3,000 these are the defaults; with 16,000, 8,000 and 4,000 they are 12,000, 6,000 and 2,992.
Shift Widest();

// The run asked for the shift and the tables have the larger counts (read once, at the first call; logged).
bool On();

// From the frame hook, before the first recorded tick's Entry (and harmlessly before every later one): renumbers the city
// once and installs its hooks. False: it could not (logged); the run is not a shift test then and the trace must stop.
bool BeforeEntry();

// The copy the trace hashes (nullptr when the shift test is off).
const core::diag::trace::View *View();

// Record 0 of a larger table in the renumbered copy made for the last recorded Entry or Exit (the check of the extra
// records after a tick reads the city as the original would have it); the table itself when the shift test is off.
const unsigned char *Records(const core::site::LimitTable &t);

// Memory the renumbering works on: record 0 of a larger table, and a game address of .data outside them.
struct Memory {
    unsigned char *(*table)(const core::site::LimitTable &t);
    unsigned char *(*data)(unsigned long gameAddress);
};

// The renumbering itself (an involution), on any memory: for the offline tests.
void Renumber(const Memory &m, const Shift &s);

// One value renumbered: 1 .. count-1 and shift+1 .. shift+count-1 change places, anything else stays.
inline int Swap(int v, int count, int shift)
{
    if (v >= 1 && v < count) {
        return v + shift;
    }
    if (v > shift && v < shift + count) {
        return v - shift;
    }
    return v;
}

// The game's random building of a monster (0x532d80): __thiscall (ecx = the monsters), 3 arguments (the building, in and
// out; its x and y, out), ret 0xc; returns al.
using RandomBuildingFn = char(__fastcall *)(void *monsters, void *edx, int *building, int *x, int *y);
// The building `pick` (the game's own code) would pick in the city before its buildings were renumbered by `shift`, as a
// shifted number; the random numbers are stepped once, by `pick` itself.
char PickAsUnshifted(RandomBuildingFn pick, int shift, void *monsters, void *edx, int *building, int *x, int *y);

// The offline tests: the two hooks' code, where each goes on, and the values they use.
extern "C" void zeus_shift_building_first(void);
extern "C" void zeus_shift_route_first(void);
void SetHooksForTest(void *buildingBack, void *routeBack, int buildingFirst, void *buildingRecord, int routeFirst);
// What installs the two hooks (the image of the offline tests is not where the game's code is).
void SetInstallForTest(bool (*install)());

} // namespace zeus::limit_shift
