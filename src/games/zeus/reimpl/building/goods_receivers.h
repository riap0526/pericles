// Who takes a good in the city of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the good a storage building
// can send to a building that works with it, whether any building or storage takes a good, and how much of a good the
// city's storages still have room for. Without the environment variables core/reimpl reads, none of this runs.
//
// None of the five writes anything itself.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/storage_goods.h"

namespace zeus::reimpl {

// 0x48aac0 (building): the good in one of this storage's spaces that some building in its area takes, or -1. The
// first building in the table's order that takes anything decides, then the first of the spaces.
int __cdecl StorageFindGoodToSend(int building);

// 0x5b4440 (good, amount, area, building): al is 1 when a building that works with the good, or a storage, in the area
// takes it; the last argument's building is left out.
int __cdecl GoodsReceiverExists(int good, int amount, int area, int building);
// 0x5b4480 (good, area, building): al is 1 when a building that works with the good takes it.
int __cdecl WorkshopReceiverExists(int good, int area, int building);

// 0x5b54d0 (building, good): the good when this storage has some of it and 400 of it are taken elsewhere, else -1.
int __cdecl StorageCanSendGood(int building, int good);

// 0x488a60 (good): how many loads of the good all storages together still have room for, at most 1,000,000.
int __cdecl StoragesRoomForGood(int good);

// Still the original's (called through its address).
// 0x489230 (good, loads, flag, flag), __cdecl: puts the loads into the city's storages, one after the other, and
// answers how many. The third not 0 (its low byte): the ones set to fetch the good first, then all of them. The fourth
// not 0 (its low byte): only counts, and writes nothing.
extern const core::site::Site kStoragesAddGoodsSite;

// What 0x489230 writes when it really adds the goods, through the two functions it adds them with: a storage's spaces
// (0x4895b0: the good and the loads of the building records they are), the city's ledgers and the image cache of their
// tiles; and the pool and the goods 1 .. 8 of a storage of the kind 0x39 (0x48b680).
inline constexpr core::reimpl::Region kStoragesAddGoodsWrites[] = {
    core::reimpl::Region(kBuildingTable.address + kBuildingResource, 2, kBuildingTable.size, kBuildingTable.count),
    core::reimpl::Region(kBuildingTable.address + kBuildingLoads, 2, kBuildingTable.size, kBuildingTable.count),
    core::reimpl::Region(kBuildingTable.address + 0x56, 0x12, kBuildingTable.size, kBuildingTable.count),
    core::reimpl::Region(kCityStockOther, kCityStockGoods * 4),
    core::reimpl::Region(kCityStockStorehouse, 2 * kCityStockGoods * 4),
    core::reimpl::Region(kTileImageCache, kTileImageCacheSize),
};

// kStoragesRoomForGood only counts. It declares the one dword 0x91ea0c (4 bytes), which nothing here writes, because a
// stateful registration has to name some memory; a registration that calls it has to declare that dword too.
extern const core::reimpl::Replaced kStorageFindGoodToSend, kGoodsReceiverExists, kWorkshopReceiverExists,
    kStorageCanSendGood, kStoragesRoomForGood;

} // namespace zeus::reimpl
