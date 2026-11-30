// The goods of the storage buildings of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): putting loads into a
// storage building's spaces, whether it takes more of a good, the city's three stock ledgers, and taking loads out.
// Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/building_queries.h"

namespace zeus::reimpl {

// The fields of a building record these functions read or write (besides those in building_queries.h).
constexpr DWORD kBuildingMapOffset = 0x0c;     // dword: the tile's offset in the map's grids
constexpr DWORD kBuildingWord40 = 0x40;        // word, signed: a storage building takes nothing while it is 0 or less
constexpr DWORD kBuildingWord4a = 0x4a;        // word: a storage building takes nothing while it is not 0
constexpr DWORD kBuildingStorageRecord = 0xd1; // byte: the storage record (its settings) of a storage building

// The fields of a storage record (kStorages, kStorageSize in building_day.h).
constexpr DWORD kStorageGoodState = 0x0a;     // byte per good: 0 and 2 take the good (building types other than 0x3d, 0x3e)
constexpr DWORD kStorageGoodStateWide = 0xc4; // byte per good: 5 and 7 take the good (types 0x3d and 0x3e)
constexpr DWORD kStorageGoodLimit = 0x34;     // word per good, signed: how many loads are taken while a state allows

// The city's three stock ledgers, a dword per good; which one a storage building counts in is said by the original's
// storage_counts_in_stock (0x488bc0) and its type.
constexpr DWORD kCityStockOther = 0xfe9844;      // a storage building that does not count in stock
constexpr DWORD kCityStockStorehouse = 0xfeb2ac; // every other one
constexpr DWORD kCityStockGranary = 0xfeb33c;    // type 0x3a
constexpr DWORD kCityStockGoods = 36;            // the ledgers are 0x90 bytes apart

// The tile image cache: a dword a tile of the 228 x 228 grid (the original's storage_space_image writes it).
constexpr DWORD kTileImageCache = 0xd4cfc8;
constexpr DWORD kTileImageCacheSize = 228 * 228 * 4;

// 0x4895b0 (building, good, loads): how many loads were put in, one by one into the space of the good (or an empty
// one) below 400 loads that holds the most; 0 when the building takes nothing, or when no space is found midway (the
// loads put so far stay where they are).
int __cdecl StorageAddGoods(int building, int resource, int amount);
// 0x4894e0 (building, loads, good): al = 1 when the building does not take that many more of the good (its state does
// not allow it, or the stock plus the loads is over the limit; with 0 loads, the stock at or over the limit).
int __cdecl StorageRefusesGoods(int building, int amount, int resource);
// 0x488a80 (good, loads, building): adds the loads to the ledger the building counts in.
int __cdecl CityStockAdd(int resource, int amount, int building);
// 0x488b20 (good, loads, building): takes the loads off that ledger.
int __cdecl CityStockRemove(int resource, int amount, int building);
// 0x489cc0 (building, good, loads): takes loads out of the spaces holding the good, the space with the fewest first;
// returns how many could not be taken.
int __cdecl StorageRemoveGoods(int building, int resource, int amount);

// Still the original's (called through their addresses).
extern const core::site::Site kBuildingCostSite;          // 0x433d50 (type, kind): a cost; its answer is not used here
extern const core::site::Site kStorageSpaceImage;         // 0x4898c0 (space, tile offset, write): sets a space's image
extern const core::site::Site kStorageCountsInStock;      // 0x488bc0 (building, good): al = 1 when it counts in stock

extern const core::reimpl::Replaced kStorageAddGoods;
extern const core::reimpl::Replaced kStorageRefusesGoods;
extern const core::reimpl::Replaced kCityStockAdd;
extern const core::reimpl::Replaced kCityStockRemove;
extern const core::reimpl::Replaced kStorageRemoveGoods;

} // namespace zeus::reimpl
