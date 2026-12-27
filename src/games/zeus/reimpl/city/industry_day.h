// The day's count of the workplaces and the farms on fertile ground, and the month's count of the goods on their way to
// each building, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x491820: counts the buildings anew, once a day: the workplaces of 24 kinds (all, and the ones with workers), every
// other type (the same two numbers), the first ten buildings of the type 0x3c. A building's figure (+0x2e) that is gone
// or goes elsewhere by now is forgotten, the flocks have a day less left, and on a farm on fertile ground so does each
// of its three days (+0xa9 .. +0xab; +0xa8 how many of them still ran).
int __cdecl IndustryDayCount();

// 0x4a96b0 (building): 1 for a farm on fertile ground, else 0. this is not read.
int __thiscall FarmOnFertileGround(void *self, int building);

// 0x4aa4f0 (x, y, width, height, mask): in al, whether a tile of the square has one of the mask's terrain bits; with
// 0x10000 in the mask (fertile ground) also a tile whose small object has a 0 at +0x18.
int __cdecl FootprintHasTerrain(int x, int y, int width, int height, int mask);
// 0x4aa5a0 (x, y, width, height): the same for fertile ground. this is not read.
int __thiscall FootprintIsFertile(void *self, int x, int y, int width, int height);
// 0x4aa5d0 (building): the same for the 3 by 3 tiles from the building's. this is not read.
int __thiscall BuildingOnFertileGround(void *self, int building);

// 0x4e1250: counts anew, once a month, the figures that carry something to a building and how much they carry together
// (+0x114, +0x116; for the sub-kind 0x12 to a building of the type 0x88 +0xf0, +0xf2).
int __cdecl IncomingGoodsCount();

extern const core::reimpl::Replaced kIndustryDayCount, kFarmOnFertileGround, kFootprintHasTerrain, kFootprintIsFertile,
    kBuildingOnFertileGround, kIncomingGoodsCount;

} // namespace zeus::reimpl
