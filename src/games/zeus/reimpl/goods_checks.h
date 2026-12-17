// Eight small functions of Zeus.exe 2.1.4.0 around goods, the agora, storage and production, our own implementation
// (core/reimpl): whether a value is in a list of five, the agora's restock and stock flags, whether a building's stock
// of a good is below its limit, a building's food and goods added up, a building's production in percent, the orchard
// and field flag of the day, and whether a storage record's building can take a good. Without the environment
// variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// (v, not read, p): 1 when one of the five dwords at p is v, else 0.
int __cdecl List5Has(int v, int unused, const int *p);
// (building, p, q): the goods list (the count at 0x10dfda8, the goods from 0x10dfdac) through three jump tables to a
// stock slot; with a good in the list and p[0] not 0, q[0]. Else the first good whose slot is -1 sets the building's
// byte +0xae to 0xff and gives q[0]; none gives 0. Two loops in between that pick a slot from the building's stock
// words are never reached (p[0] was 0 for every good they look at).
int __cdecl AgoraRestockFlags(int building, const int *p, const int *q);
// (building, p, q): the stock words +0x66 .. +0x6c against p[8 .. 11]: the slot 8 .. 0xb picked is written to the
// building's byte +0xae and q[slot] returned, or 0.
int __cdecl AgoraStockFlags(int building, const int *p, const int *q);
// (building, good, flag): in al, whether the building's food (goods 1 .. 8: 0x40cac0) is below 400 (flag's low byte
// not 0) or 1000, or its stock of the good (building_goods_by_kind) below 300 (goods 0xf, 0x16, 0x12) or 200. The rest
// of eax is the callee's.
int __cdecl BuildingGoodsBelow(int building, int good, int flag);
// (building): its food (0x40cac0) and its stock of the five goods of the table at 0x5e8578 (the fifth from
// 0x5e86b0 when science_names(0) says so) added up.
int __cdecl BuildingGoodsTotal5(int building);
// (building): its word +0x54 * 100 / 1920, signed, rounded toward 0. this is not read.
int __thiscall BuildingProgressPercent(void *self, int building);
// (building): 0. On a day count of 0 and a farm (0x4a9680), the byte of this picked by its type (0 .. 5, or -1 for a
// type the table has not) not 0 sets bit 7 of its byte +0xb7.
int __thiscall OrchardSeasonFlag(void *self, int building);
// (good, amount, value, building left out): in al, whether a storage record in use (1 .. the highest in use at
// 0x91ebf0) is linked to a building that takes the good (by its type 0x39 .. 0x3e). The rest of eax is what the
// original's arithmetic or callee left there.
int __cdecl StorageFindReceiver(int good, int amount, int value, int skip);

extern const core::site::Site kBuildingIsFarmSite; // 0x4a9680 (building): __thiscall, al 1 for a farm's types

extern const core::reimpl::Replaced kList5Has;
extern const core::reimpl::Replaced kAgoraRestockFlags;
extern const core::reimpl::Replaced kAgoraStockFlags;
extern const core::reimpl::Replaced kBuildingGoodsBelow;
extern const core::reimpl::Replaced kBuildingGoodsTotal5;
extern const core::reimpl::Replaced kBuildingProgressPercent;
extern const core::reimpl::Replaced kOrchardSeasonFlag;
extern const core::reimpl::Replaced kStorageFindReceiver;

} // namespace zeus::reimpl
