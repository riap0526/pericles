// Where an agora's buyers go for more goods in Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x40ead0 (shop, mode, list, flooded, slot): the building to fetch a good from for a building that sells or hands out
// goods, or 0. The candidates are less than 40 tiles away, have a road beside them and a way in (+0x20 above 0),
// and hold a good that is not forbidden (for a shop of the type 0xc7 the type 0x85 at any distance): for the modes 0
// (food, all of it in the row of the slot 0) and 1 (the one good of the slot) the storages, for the mode 2 (armament)
// every building of the type 0x85, or 0xd4 for a shop of the type 0x49 where 0x4200f0 says so. Of the candidates for
// each slot the nearest by road counts, and the two functions of the mode choose between the slots.
//   mode: its low byte. list: five dwords of the caller's, filled by the first of the two functions. flooded: a byte
//   of the caller's, not 0 once the distances from the shop are there; set here when this makes them. slot: 0 .. 26,
//   not checked; used in the mode 1 only.
// eax: what the second of the two functions returns, 0 in any other mode.
int __cdecl MarketFindSupply(int shop, int mode, int *list, unsigned char *flooded, int slot);

// 0x40ace0 (building): the first part of the agora it is a part of, or 0 when it is a part of anything else.
int __cdecl AgoraMainOf(int building);

extern const core::reimpl::Replaced kMarketFindSupply, kAgoraMainOf;

// 0x40f630 (building): how many of the 36 words from +0x56 are not 0, also kept in the building's +0xa8 (byte).
extern const core::site::Site kBuildingCountStocksSite;

} // namespace zeus::reimpl
