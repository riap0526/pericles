// Small helpers of the daily jobs of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the road access of a
// building of two parts, a workshop's progress and material, the figure a building sent out, which good a storage
// building fetches or empties, an agora's stalls, a house's daily consumption and its tile, and a few daily resets.
// Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/storage_goods.h"

namespace zeus::reimpl {

// The fields of a building record these functions read or write (besides those in building_queries.h and
// storage_goods.h).
constexpr DWORD kBuildingX = 0x06;            // word: the tile's column
constexpr DWORD kBuildingY = 0x08;            // word: the tile's row
constexpr DWORD kBuildingWord1c = 0x1c;       // word: a house consumes nothing while it is 0
constexpr DWORD kBuildingProgress = 0x54;     // word, signed: a workshop's progress
constexpr DWORD kBuildingGoodCount = 0x56;    // word per good (from good 0): what a storage building holds of it
constexpr DWORD kBuildingHouseGoodC = 0x64;   // word: lowered every day by the house's value 11
constexpr DWORD kBuildingHouseGoodB = 0x66;   // word: lowered by the value 10
constexpr DWORD kBuildingHouseGoodA = 0x68;   // word: lowered by the value 9
constexpr DWORD kBuildingByte7e = 0x7e;       // byte: cleared by the house's tile check
constexpr DWORD kBuildingFigure = 0xb8;       // word, signed: the figure the building sent out (0: none)
constexpr DWORD kBuildingByteDa = 0xda;       // byte: a storage building fetches and empties nothing while it is not 0

// The figure array: 2000 records; the loops of these functions walk records 1 .. 1999.
constexpr DWORD kFigures = 0xdbd792;
constexpr DWORD kFigureSize = 0x184;
constexpr DWORD kFigureCount = 2000;
constexpr DWORD kFigureType = 0x00;     // byte
constexpr DWORD kFigureState = 0x04;    // byte: 0 unused, 1 in use
constexpr DWORD kFigureByte5 = 0x05;    // byte
constexpr DWORD kFigureBuilding = 0x50; // word, signed: the building the figure belongs to
constexpr DWORD kFigureWord128 = 0x128; // word, signed

// A storage record's settings these functions read (kStorages in building_day.h): a byte per good, and a word per
// good the stock is compared with.
constexpr DWORD kStorageGoodSetting = 0x0a; // 0x921502: 2 fetches the good, 3 empties it
constexpr DWORD kStorageGoodWanted = 0x34;  // 0x92152c, word, signed

// The map: the building number of each tile and the map's width and height are in figure_services.h; the other
// numbers the tile check reads.
constexpr DWORD kMapFirstTile = 0xda2f80;   // dword: the grid offset of the map's first tile
constexpr DWORD kMapRowSkip = 0xda2f84;     // dword: what is added to the offset at the end of a row

// What the functions write outside the building array.
constexpr DWORD kRoadAccessResult = 0xf13940;     // two dwords the original's road access function writes
constexpr DWORD kStorageGoodToGet = 0x91ea0c;     // dword, not in the saved game
constexpr DWORD kHouseTileGone = 0x91ea40;        // dword: houses not found on the map
constexpr DWORD kHouseTileMoved = 0x91ea44;       // dword: houses whose tile did not match
constexpr DWORD kDayScratch = 0x91ea48;           // 0x91ea48, 0x91ea4c, 0x91ea5c, 0x91ea60, not in the saved game
constexpr DWORD kHouseDayCounterA = 0xfead80;     // dword
constexpr DWORD kHouseDayCounterB = 0xfead8c;     // dword
constexpr DWORD kCityFigureCount57 = 0xfeb0b8;    // byte; 0xfeb0b9 the ones with a negative +0x128
constexpr DWORD kCityPairGuard = 0xfe6a64;        // dword, signed, read only
constexpr DWORD kCityPair = 0xfeb27c;             // two dwords

// 0x4a4780 (x, y, direction): the original's road access function 0x4a3b40 for the first part; when it answers 0, for
// the second part (the offset of the direction added). eax is that function's.
int __cdecl BuildingPairRoadAccessTile(int x, int y, int direction);
// 0x4a3c90 (x, y, direction): the same two questions; eax = 1 when either answers non-zero, else 0.
int __cdecl BuildingPairHasRoadAccess(int x, int y, int direction);
// 0x4855d0 (building): eax = 1 when +0x54 is at least 0xa0 (0x140 when +0x12 is not 0).
int __cdecl WorkshopProgressFull(int building);
// 0x485610 (building): +0x54 = 0; with +0x12 and +0x3c both non-zero, +0x3c is lowered by 100 (400 for type 0x37).
// eax is the record's offset (building * 0x118).
int __cdecl WorkshopStartNextBatch(int building);
// 0x485310 (building): al = 1 when +0x12 is not 0 and +0x3c is below a batch (400 for type 0x37, else 100); the rest
// of eax is the record's offset's.
int __cdecl WorkshopNeedsMaterial(int building);
// 0x48ced0 (building, type): how many figures 1 .. 1999 are in state 1, of that type and belong to the building.
int __cdecl FigureCountOfBuilding(int building, int type);
// 0x48cf10 (building, type a, type b): 1 when the figure in +0xb8 is in use, of one of the two types and belongs to
// the building; else 0, and +0xb8 is cleared unless it was 0 or less already.
int __cdecl BuildingCheckFigure(int building, int typeA, int typeB);
// 0x48a120 (a, b): how many of the two are not 0.
int __cdecl CountNonzeroPair(int a, int b);
// 0x48a580 (building, flag): -1 when the storage building fetches nothing; 0 after writing the good to fetch into
// 0x91ea0c (only with a non-zero flag); else the good of the first space to empty, or -1.
int __cdecl StoragePickGoodToGet(int building, int flag);
// 0x48aeb0 (building, flag): -1, 0 (with a non-zero flag: one of the goods 1 .. 8 is set to 2), or the first good
// 1 .. 8 set to 3 the building holds any of.
int __cdecl StoragePickGoodToEmpty(int building, int flag);
// 0x40cd60 (building, good): the setting of the good in the building's storage record; for a good the original's
// 0x57b190 accepts, of the first good of the list at 0x10dfe40 it accepts.
int __cdecl AgoraGoodSetting(int building, int good);
// 0x40c7d0 (building, good): the sum of +0x40 over the chain of +0x3a, for the stalls holding the good (a good below 0 and not 1 .. 8: any stall).
int __cdecl AgoraStallsStock(int building, int good);
// 0x40c8c0 (building): the sum of building_cost(type, 5) over the same chain.
int __cdecl AgoraStallsCostSum(int building);
// 0x484c50 (building): a house's three goods lowered by the values 9, 10 and 11 of its level.
int __cdecl HouseConsumeGoods(int building);
// 0x494d40 (building): when the house's tile is not the one its coordinates give, or the map does not hold the house
// there, the map is searched for it; a house not found gets state 4.
int __cdecl HouseCheckTile(int building);
// 0x484d10, 0x461520, 0x4936a0, 0x4df3c0, no arguments: the daily resets and the count of the figures of type 0x39.
int __cdecl HouseResetDayCounters();
int __cdecl CityResetPairIfValid();
int __cdecl DayResetScratch();
int __cdecl FigureCountType57();

// Still the original's (called through their addresses).
extern const core::site::Site kRoadAccessSite;       // 0x4a3b40 (x, y, size)
// house_model_value 0x433d80 (level, value) and science_names 0x4200f0 (flag): al, in figure_services.h.
extern const core::site::Site kGoodIsFoodSite;       // 0x57b190 (good): al
extern const core::site::Site kTypeIsStallSite;      // 0x40aa20 (building type): al

extern const core::reimpl::Replaced kBuildingPairRoadAccessTile;
extern const core::reimpl::Replaced kBuildingPairHasRoadAccess;
extern const core::reimpl::Replaced kWorkshopProgressFull;
extern const core::reimpl::Replaced kWorkshopStartNextBatch;
extern const core::reimpl::Replaced kWorkshopNeedsMaterial;
extern const core::reimpl::Replaced kFigureCountOfBuilding;
extern const core::reimpl::Replaced kBuildingCheckFigure;
extern const core::reimpl::Replaced kCountNonzeroPair;
extern const core::reimpl::Replaced kStoragePickGoodToGet;
extern const core::reimpl::Replaced kStoragePickGoodToEmpty;
extern const core::reimpl::Replaced kAgoraGoodSetting;
extern const core::reimpl::Replaced kAgoraStallsStock;
extern const core::reimpl::Replaced kAgoraStallsCostSum;
extern const core::reimpl::Replaced kHouseConsumeGoods;
extern const core::reimpl::Replaced kHouseCheckTile;
extern const core::reimpl::Replaced kHouseResetDayCounters;
extern const core::reimpl::Replaced kCityResetPairIfValid;
extern const core::reimpl::Replaced kDayResetScratch;
extern const core::reimpl::Replaced kFigureCountType57;

} // namespace zeus::reimpl
