// What a walking figure of Zeus.exe 2.1.4.0 gives the buildings around it, our own implementation (core/reimpl):
// the coverage a figure leaves on the houses within two tiles, the two risks it lowers, the food and goods a market's
// figure hands out, a building's food total, and the mark a figure leaves on its tile. Without the environment
// variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/building_queries.h"

namespace zeus::reimpl {

// The map: its size in tiles and the grids these functions walk (a tile's offset in a grid is start + y * 228 + x).
constexpr DWORD kMapWidth = 0xda2f78;     // dword, signed
constexpr DWORD kMapHeight = 0xda2f7c;    // dword, signed
constexpr DWORD kBuildingGrid = 0xd26e98; // word a tile, signed: the building on the tile (0 or less: none)
constexpr DWORD kDamageGrid = 0xc753b8;   // word a tile, signed: lowered on tiles whose terrain has bit 0x4000
constexpr DWORD kTileGridSize = 228 * 228;

// The three values the original keeps in memory while it walks the tiles (not in the saved game).
constexpr DWORD kWalkY = 0xf13940;
constexpr DWORD kWalkX = 0xf13944;
constexpr DWORD kWalkOffset = 0xda2418;

// What the callers of these functions read back (not in the saved game): the highest value met on the way.
constexpr DWORD kHighestF4 = 0xb51538;     // reduce_f4: the highest +0xf4 before it was lowered
constexpr DWORD kHighestRisk46 = 0xb5153c; // reduce_risks: the highest +0x46 (or damage) before it was lowered
constexpr DWORD kHighestRisk48 = 0xb51540; // reduce_risks: the highest +0x48 before it was lowered
constexpr DWORD kHighestTaxValue = 0xb51544; // cover_4e: the highest value of the houses' levels

// The fields of a building record these functions read or write (besides those in building_queries.h and
// building_day.h).
constexpr DWORD kBuildingByte3 = 0x03;      // byte: above 1 the goods a house asks for are four times as many
constexpr DWORD kBuildingByte5 = 0x05;      // byte: 0 for a record these functions pass by
constexpr DWORD kBuildingPeople = 0x1c;     // word, signed: above 0 for a house with people
constexpr DWORD kBuildingRisk46 = 0x46;     // word, signed
constexpr DWORD kBuildingRisk48 = 0x48;     // word, signed
constexpr DWORD kBuildingStock54 = 0x54;    // words: a house's food and goods, by slot
constexpr DWORD kBuildingStock56 = 0x56;    // words: a market's food and goods, by slot (one word further on)
constexpr DWORD kBuildingCover6c = 0x6c;    // bytes: set to 0x60 by the six coverage functions
constexpr DWORD kBuildingCover6d = 0x6d;
constexpr DWORD kBuildingCover6f = 0x6f;
constexpr DWORD kBuildingCover71 = 0x71;
constexpr DWORD kBuildingCover77 = 0x77;
constexpr DWORD kBuildingCover78 = 0x78;
constexpr DWORD kBuildingByte84 = 0x84;     // byte: whether the last figure of cover_4e came with its flag set
constexpr DWORD kBuildingWords9e = 0x9e;    // words: set to 10 in a market's record, by slot
constexpr DWORD kBuildingValueF4 = 0xf4;    // dword, signed

// The goods in play: a count and that many dwords (a good each).
constexpr DWORD kGoodsCount = 0x10dfda8;
constexpr DWORD kGoodsList = 0x10dfdac;

// The table of the five goods a market's figure hands out: records of 0x34 bytes, record 6 in place of record 5 when
// the original's 0x4200f0 says so. Read: +0x10 and +0x1c (slots), +0x2c (a column of the level table).
constexpr DWORD kHandoutTable = 0x5e8578;
constexpr DWORD kHandoutRecord = 0x34;

// The figures' marks: a dword an index, two bits a group.
constexpr DWORD kTrailMarks = 0xb1e8f8;

// 0x4a60e0, 0x4a6210, 0x4a6340, 0x4a6470 (x, y): how many buildings within two tiles had their coverage byte set.
int __cdecl FigureServiceCover6c(int x, int y);
int __cdecl FigureServiceCover6d(int x, int y);
int __cdecl FigureServiceCover6f(int x, int y);
int __cdecl FigureServiceCover71(int x, int y);
// 0x4a65a0, 0x4a66b0 (x, y): the same for houses with people only.
int __cdecl FigureServiceCover77(int x, int y);
int __cdecl FigureServiceCover78(int x, int y);
// 0x4a67c0 (x, y, flag): how many houses with people had +0x4e set to 50 and +0x84 to whether the flag's low byte is
// not 0; the highest level value is left in kHighestTaxValue.
int __cdecl FigureServiceCover4e(int x, int y, int flag);
// 0x4a5d90 (x, y): how many houses with people; both risks of every building's main part are lowered.
int __cdecl FigureServiceReduceRisks(int x, int y);
// 0x4a5f70 (x, y, amount): lowers +0xf4; returns what the original leaves in eax (the row after the last one, or
// the first row when there is none).
int __cdecl FigureServiceReduceF4(int x, int y, int amount);
// 0x40d160 (market, x, y): how many houses were looked at; food and goods move from the market's record to theirs.
int __cdecl FigureMarketDistribute(int market, int x, int y);
// 0x4ff7b0 (building): the sum of the building's stock words of the goods in play.
int __cdecl BuildingGoodsTotal(int building);
// 0x4a3100 (group, index): sets the group's two bits of the index's mark when they are below 3.
int __cdecl FigureTrailMark(int group, int index);

// Still the original's (called through their addresses).
extern const core::site::Site kHouseModelValueSite; // 0x433d80 (level or type, column): a value of the level table
extern const core::site::Site kScienceNamesSite;   // 0x4200f0 (flag): al = 1 on the maps that use record 6

extern const core::reimpl::Replaced kFigureServiceCover6c;
extern const core::reimpl::Replaced kFigureServiceCover6d;
extern const core::reimpl::Replaced kFigureServiceCover6f;
extern const core::reimpl::Replaced kFigureServiceCover71;
extern const core::reimpl::Replaced kFigureServiceCover77;
extern const core::reimpl::Replaced kFigureServiceCover78;
extern const core::reimpl::Replaced kFigureServiceCover4e;
extern const core::reimpl::Replaced kFigureServiceReduceRisks;
extern const core::reimpl::Replaced kFigureServiceReduceF4;
extern const core::reimpl::Replaced kFigureMarketDistribute;
extern const core::reimpl::Replaced kBuildingGoodsTotal;
extern const core::reimpl::Replaced kFigureTrailMark;

} // namespace zeus::reimpl
