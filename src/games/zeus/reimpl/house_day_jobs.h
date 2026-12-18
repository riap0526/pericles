// Eleven of the daily and yearly jobs of Zeus.exe 2.1.4.0 over the buildings and the city, our own implementation
// (core/reimpl): the houses' service countdowns and water flags, each building's desirability, the list of the
// houses, a countdown of every building, the granaries' stocks, a figure's mark taken off the buildings, the foreign
// cities' and the city's yearly counters, and two sets of coverage figures. Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x484d20: for every building 1 .. [0x91ebf8] in use (+0 is 1) and a house (+5 not 0), seven service bytes (+0x6c,
// +0x6d, +0x6f, +0x71, +0x70, +0x77, +0x78 in this order) lowered by 1, or set to 0 when 1 or below.
int __cdecl HouseServiceDecay();
// 0x484ed0: 0x91ec30 set to 0; for the same buildings, +0x35 and +0x3f set to 0, and +0x35 to 1 when +0x77 is not 0.
int __cdecl HouseWaterFlagsReset();
// 0x4842a0: for every building in use, +0xce set to the highest desirability (the grid at 0xc9b4e8) over its tiles
// (one tile for size 1; the offsets of 0x5f1560 for larger ones, from -9999), plus 10 (in a byte) when +0xd0 is not 0.
int __cdecl BuildingDesirabilityUpdate();
// 0x486050: the numbers of the houses (in use, +5 not 0) written in order to the building list (0x91f5b8) and their
// count to 0x91ec7c.
int __cdecl HouseListFill();
// 0x4483f0: for every house whose +0x85 is not 0, the dword +0x100 counted down (and +0x85 set to 0 when it reaches
// 0); 0xfeb524 is the number counted down.
int __cdecl BuildingTimerTick();
// 0x48b570: the granaries' food (0x91ec84, eight kinds) and the list of granaries holding more than 100 (0x91ed14,
// count at 0x91ede0), from the storage records 1 .. [0x91ebf0].
int __cdecl GranaryStocksCalculate();
// 0x4ab8c0: +0x2a set to 0 on every building in use of type 0x23, 0x24 or 0xd9 whose +0x2a is the figure given.
// ecx is set by its caller and never read.
int __thiscall BuildingUnlinkFigure(void *unused, int figure);
// 0x461460: the year's counters of the 22 foreign cities in use (0x16 bytes from +0x85) set to 0.
int __cdecl CitiesYearClear();
// 0x4886e0: 0xfe96a8 set to [0xfe9694] + [0xfe9698], those and the next two dwords set to 0, and +0x88 of every house
// set to 0.
int __cdecl YearResetCounters();
// 0x566a90, 0x5669f0: the share (times 100) of the houses' people with each of four services, written through the
// four pointers given (one call site: fixed addresses).
int __cdecl CityCoverageStatsA(int *a, int *b, int *c, int *d);
int __cdecl CityCoverageStatsB(int *a, int *b, int *c, int *d);

extern const core::reimpl::Replaced kHouseServiceDecay;
extern const core::reimpl::Replaced kHouseWaterFlagsReset;
extern const core::reimpl::Replaced kBuildingDesirabilityUpdate;
extern const core::reimpl::Replaced kHouseListFill;
extern const core::reimpl::Replaced kBuildingTimerTick;
extern const core::reimpl::Replaced kGranaryStocksCalculate;
extern const core::reimpl::Replaced kBuildingUnlinkFigure;
extern const core::reimpl::Replaced kCitiesYearClear;
extern const core::reimpl::Replaced kYearResetCounters;
extern const core::reimpl::Replaced kCityCoverageStatsA;
extern const core::reimpl::Replaced kCityCoverageStatsB;

} // namespace zeus::reimpl
