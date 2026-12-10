// Helpers of Zeus.exe 2.1.4.0 that single kinds of figure use, our own implementation (core/reimpl): the nearest
// burning ruin and the nearest idle figure of kind 8, the wall sentry's patrol point, the priest's searches for an
// animal and for a storage building, the homeless' search for a house with room and the count of homeless people,
// two counters of the ambient figures, and the action of figure kind 10. Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/trade_helpers.h"

namespace zeus::reimpl {

// The fields of a figure record these functions read or write (from kFigureRecords; the others are in
// agora_vendor.h and trade_helpers.h).
constexpr DWORD kFigureRecByte0b = 0x0b;   // byte: compared with a building type (kind 10), a sub-kind (priest)
constexpr DWORD kFigureRecByte0c = 0x0c;   // byte: set to 1 by the action of kind 10
constexpr DWORD kFigureRecTileX = 0x14;    // word, signed: the tile the figure is on
constexpr DWORD kFigureRecTileY = 0x16;    // word, signed
constexpr DWORD kFigureRecHome = 0x5a;     // word, signed: the building the wall sentry belongs to
constexpr DWORD kFigureRecClaim = 0x138;   // dword: the figure that has claimed this one (0: none)

// The figure the figure actions are run for (dword).
constexpr DWORD kFigureCurrent = 0xef57ec;

// The fields of a building record these functions read or write (besides those in building_queries.h,
// figure_services.h, storage_goods.h, trade_helpers.h and building_day.h).
constexpr DWORD kBuildingWord1e = 0x1e;     // word, signed: above 0 for a house the homeless may go to
constexpr DWORD kBuildingWord2e = 0x2e;     // word: 0 for a house the homeless may go to
constexpr DWORD kBuildingFigure30 = 0x30;   // word, signed: the figure that deals with the ruin (0: none)
constexpr DWORD kBuildingPatrolDir = 0x34;  // byte: the wall sentry's next direction (0, 2, 4, 6)
constexpr DWORD kBuildingByteCd = 0xcd;     // byte: 0 for a ruin the search looks at

// The word of a storage record (kStorages) that names its building.
constexpr DWORD kStorageBuilding = 0x04;

// The two distances the nearest-tile searches leave in memory (dwords, not in the saved game): the column's, then the
// row's (written in that order).
constexpr DWORD kDistanceX = 0xf1395c;
constexpr DWORD kDistanceY = 0xf13958;

// The burning ruins: their count, a copy of it and the distance of the nearest one, and the list of their building
// numbers (words).
constexpr DWORD kRuinDistance = 0x91ec38; // dword
constexpr DWORD kRuinCount = 0x91ec3c;    // dword, signed
constexpr DWORD kRuinCountCopy = 0x91ec40; // dword
constexpr DWORD kRuinList = 0x91f1d0;

// The goods the priest's storage search leaves out: a dword per good from good 0, not 0 for a good left out.
constexpr DWORD kPriestGoodSkip = 0xfe94e0;

// The two counters of the ambient figures (dwords, not in the saved game): the ones there are, the ones gone.
constexpr DWORD kAmbientLive = 0x666808;
constexpr DWORD kAmbientGone = 0x666810;

// The city's homeless people and the highest population it has had (dwords; kCityPopulation is in warning_checks.h).
constexpr DWORD kCityHomeless = 0xfe9150;
constexpr DWORD kCityPopulationHighest = 0xfeb0ec;

// 0x493510 (x, y): the nearest burning ruin (by the larger of the two distances) that nobody deals with; the distance
// goes to 0x91ec38. A ruin whose figure (+0x30) is not one of kind 8 busy with a fire has it cleared. With none, the
// nearest one that somebody deals with if it is within 2 tiles, else 0. 0x91ec38 then stays 10000, unless building 0
// is in the list as a ruin nobody deals with: the free ruin found is 0, taken as none (0x493683), and its distance is
// left in 0x91ec38 (0x493660).
int __cdecl ClosestBurningRuin(int x, int y);
// 0x4cd370 (x, y): the nearest figure of kind 8 in use and not busy with a fire (figures 1 .. 1999), or 0.
int __cdecl ClosestIdleSuperintendent(int x, int y);
// 0x4cfd80 (figure): the wall sentry's next patrol point: 8 tiles from its building in the building's direction,
// else four tries 3 tiles from it turning the direction each time, by the original's 0x4a3a20 (which leaves the
// tile at 0xf13940). 1 when one is found, else 0.
int __cdecl SentryPickPatrol(int figure);
// 0x4e9d90 (): the first animal a priest may take (kinds 0x31, 0x32, or 0x4c of sub-kind 2; else 0x4c of sub-kind 3)
// that no figure of kind 0x41 has claimed, or 0.
int __cdecl PriestFindAnimal();
// 0x4ea060 (): the building of the first storage record (1 .. 199) that holds 400 or more of the goods the priest
// counts, or 0.
int __cdecl PriestFindStorage();
// 0x486b80 (x, y): the nearest house with room for the homeless (buildings 1 .. the highest in use), or 0.
int __cdecl ClosestHouseWithRoom(int x, int y);
// 0x5675e0 (people): the homeless count lowered by the number, then the population raised by it (the original's
// 0x567650, whose eax is returned).
int __cdecl PopulationAddHomeless(int people);
// 0x4104b0 (): one ambient figure fewer, one more gone; eax is the new count of those gone.
int __cdecl AmbientCountsShift();
// 0x4b0880 (): the action of figure kind 10 for the current figure: +0xc set to 1, and the figure let go (+0xe 2)
// when its building is gone, of another type or in state 4. eax is the figure's number times 0x184.
int __cdecl FireFigureAction();

// Still the original's (called through their addresses).
extern const core::site::Site kRoadTileNearSite;  // 0x4a3a20 (x, y, size, radius): 1 when a tile is found
extern const core::site::Site kPopulationAddSite; // 0x567650 (people): the population raised, eax the new one

extern const core::reimpl::Replaced kClosestBurningRuin;
extern const core::reimpl::Replaced kClosestIdleSuperintendent;
extern const core::reimpl::Replaced kSentryPickPatrol;
extern const core::reimpl::Replaced kPriestFindAnimal;
extern const core::reimpl::Replaced kPriestFindStorage;
extern const core::reimpl::Replaced kClosestHouseWithRoom;
extern const core::reimpl::Replaced kPopulationAddHomeless;
extern const core::reimpl::Replaced kAmbientCountsShift;
extern const core::reimpl::Replaced kFireFigureAction;

} // namespace zeus::reimpl
