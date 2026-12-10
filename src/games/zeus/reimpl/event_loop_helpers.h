// Small helpers of Zeus.exe 2.1.4.0 that the event loop reaches, our own implementation (core/reimpl): the flags of
// the eight tiles around the current tile, a tile with flagged neighbours inside a building's footprint, a point
// inside the map, a tile's desirability class; moving goods between a storage building's unsorted pool and a good;
// a few fields of a figure; the monthly finance and rating sums; a few small tests. Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4a1ff0 (mask): for each of the eight tiles around [0xda2418] (north, north-east, east, south-east, south,
// south-west, west, north-west), 1 when its terrain has any bit of the mask, else 0, into 0xda2470 .. 0xda248c.
// eax is the north-west answer.
int __cdecl TileNeighborsHaveFlags(int mask);
// 0x4a20b0 (mask, value): the same, 1 when the terrain's bits of the mask equal the value. eax is the north-west
// tile's terrain and the mask.
int __cdecl TileNeighborsMatchFlags(int mask, int value);
// 0x4a3570: for the four tiles north, east, south and west of the current tile: terrain bit 0x8000 and a building
// of type 0x83 whose +0x12 is 1 (north, south) or 2 (east, west) set that tile's answer to 1; the others are left.
int __cdecl TileNeighborsMarkBuilding83();
// 0x4a6ca0: how many of the eight answers are not 0.
int __cdecl TileNeighborsCount();
// 0x4a3fd0 (x, y, size): a tile of the building's footprint with terrain bit 4, without bit 8, whose eight
// neighbours all have bit 4: its offsets added to x and y into 0xf13944 and 0xf13940, and 1; else 0.
int __cdecl FootprintTileWithFlaggedNeighbors(int x, int y, int size);
// 0x496010 (x, y): al = whether the point lies inside the map's diamond; the rest of eax is the arithmetic's.
int __cdecl MapPointInside(int x, int y);
// 0x4a0450 (tile): 0, 1, 2 or 3 by the tile's desirability (below 0, below 16, below 30, the rest).
int __cdecl DesirabilityClass(int tile);
// 0x48b680 (building, good, unused, amount): moves loads of a storage building of type 0x39 from its unsorted pool
// (+0x56) to the good's word, as far as the storage settings allow; the loads moved (1 for a building of 0 or less).
// The callers push a third argument (0 or 1) the function never reads.
int __cdecl StorageTakeFromPool(int building, int good, int unused, int amount);
// 0x48b830 (building, good, amount): moves loads of the good back to the pool and takes them off the city's stock;
// what is left of the amount.
int __cdecl StorageReturnToPool(int building, int good, int amount);
// 0x5b95c0 (value): the first building of state 1 or 3 and type 0x3e or 0x3c whose +0x12 is the value; else 0.
int __cdecl BuildingFind3c3eByLink(int value);
// 0x4dd040 (figure, kind): the figure's +0x68 is the kind's counter modulo the kind's divisor (0 without one); the
// counter goes up by one.
int __cdecl FigureTakeCycleSlot(int figure, int kind);
// 0x4dd0f0 (figure): al = 0 for state 3, else whether the flag of the figure's record (+0x58) is set.
int __cdecl FigureRecordFlag(int figure);
// 0x4e3280 (figure, other): the figure's +0x7a is the other one; the other one's +0x104 is or-ed with 2 (0x4e32b6).
int __cdecl FigureLinkTarget(int figure, int other);
// 0x4ee270 (figure): al = 0 for bits 0x2010 of +0x104 or six states, else 1.
int __cdecl FigureIsTargetable(int figure);
// 0x4fa4a0 (hero): al = 1 when the hero's figure is a hero (type 0x45) of this number and its +6 is 1.
int __cdecl HeroIsPresent(int hero);
// 0x5b9df0 (figure): the figure's +0x77 is the next scratch record, which is cleared; the next one wraps at 100.
int __cdecl FigureTakeScratchRecord(int figure);
// 0x4614f0 (value): the first city in use whose +4 byte is the value; else 0.
int __cdecl CityFindByKey(int value);
// 0x4885b0: the houses' tax estimate (two sums by level), the year's projection.
int __cdecl FinanceTaxEstimate();
// 0x488900: the year's estimate of one more value.
int __cdecl FinanceYearEstimate();
// 0x488960: the sums of the income and the expenses and their difference.
int __cdecl FinanceTotals();
// 0x567680: a value copied, 7 at most.
int __cdecl FinanceCapAt7();
// 0x432850: the lowest of seven ratings and its number. 0x4328d0: five for each rating whose value plus 30 is below
// that lowest one.
// 0x432950: both.
int __cdecl RatingLowest();
int __cdecl RatingCountBelow();
int __cdecl RatingUpdate();
// 0x410490: two counters up by one.
int __cdecl CountersBumpPair();
// 0x4e5ef0: 25. 0x519520: a quarter of the city's population.
int __cdecl Const25();
int __cdecl Percent25OfPopulation();
// 0x569990 (type): al = 1 for 0x33. The original sets al alone and leaves the rest of eax as the caller had it; both
// callers hand on eax as the argument just before the call and read al alone, so the upper bits here are the argument's
// and only al is compared.
int __cdecl TypeIs33(int type);
// 0x5699a0 (type): al = 1 for 0x33 and 0x3b. 0x58cc70 (unused, k): four image groups mapped to others, else k.
int __cdecl TypeIs33Or3b(int type);
int __cdecl ImageGroupRemap(int unused, int k);

extern const core::reimpl::Replaced kTileNeighborsHaveFlags;
extern const core::reimpl::Replaced kTileNeighborsMatchFlags;
extern const core::reimpl::Replaced kTileNeighborsMarkBuilding83;
extern const core::reimpl::Replaced kTileNeighborsCount;
extern const core::reimpl::Replaced kFootprintTileWithFlaggedNeighbors;
extern const core::reimpl::Replaced kMapPointInside;
extern const core::reimpl::Replaced kDesirabilityClass;
extern const core::reimpl::Replaced kStorageTakeFromPool;
extern const core::reimpl::Replaced kStorageReturnToPool;
extern const core::reimpl::Replaced kBuildingFind3c3eByLink;
extern const core::reimpl::Replaced kFigureTakeCycleSlot;
extern const core::reimpl::Replaced kFigureRecordFlag;
extern const core::reimpl::Replaced kFigureLinkTarget;
extern const core::reimpl::Replaced kFigureIsTargetable;
extern const core::reimpl::Replaced kHeroIsPresent;
extern const core::reimpl::Replaced kFigureTakeScratchRecord;
extern const core::reimpl::Replaced kCityFindByKey;
extern const core::reimpl::Replaced kFinanceTaxEstimate;
extern const core::reimpl::Replaced kFinanceYearEstimate;
extern const core::reimpl::Replaced kFinanceTotals;
extern const core::reimpl::Replaced kFinanceCapAt7;
extern const core::reimpl::Replaced kRatingLowest;
extern const core::reimpl::Replaced kRatingCountBelow;
extern const core::reimpl::Replaced kRatingUpdate;
extern const core::reimpl::Replaced kCountersBumpPair;
extern const core::reimpl::Replaced kConst25;
extern const core::reimpl::Replaced kPercent25OfPopulation;
extern const core::reimpl::Replaced kTypeIs33;
extern const core::reimpl::Replaced kTypeIs33Or3b;
extern const core::reimpl::Replaced kImageGroupRemap;

} // namespace zeus::reimpl
