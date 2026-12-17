// Four tile searches of Zeus.exe 2.1.4.0 that figures use before they set out, our own implementation (core/reimpl):
// the best tile among a kind's offsets around a tile, the best tile of an area, and two that ask the original's road
// access function. Without the environment variables core/reimpl reads, none of this runs. (The search of an area
// for a tile off the walls, 0x4a3a70, is a matched function: matched/ring_free_tile.inc.)
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The offsets a kind of figure looks at around a tile: 24 dwords a kind (96 bytes), the list ends at a 0. In the
// exe's data.
constexpr DWORD kTileSearchOffsets = 0x5f1680;
// The labels of the regions a figure prefers, best first: dwords 8 bytes apart, from 0xfeb0fc (the saved game).
constexpr DWORD kPreferredRegions = 0xfeb0fc;
// How far 0x5b0600 moves the place it asks about the second time (a dword of the exe's data; the exe holds 5 there
// and no instruction writes it).
constexpr DWORD kRoadAccessStep = 0x5f6d68;
// The object whose method 0x418b00 is called on (the method does not read it).
constexpr DWORD kEdgeStepObject = 0x69d980;

// The two building types whose tile 0x418b00 moves one step before it is looked at, and the one that is passed over.
constexpr WORD kTypeStepA = 0x76;
constexpr WORD kTypeStepB = 0x7e;
constexpr WORD kTypeSkipped = 0x7b;

// (x, y, kind): among the kind's offsets around (x, y), the tile with the best preferred region (a tile with the bit
// 0x40 and not 4 in the terrain and a distance above 0); without one, the tile with the smallest distance above 0.
// Its offset + 1, its row and column into 0xf13940 and 0xf13944; 0 when there is none (nothing written).
int __cdecl FindBestTile(int x, int y, int kind); // 0x4a4560
// (x, y, size, r): the area from (x - r, y - r) to (x + size + r - 1, y + size + r - 1), clamped to the map, row by
// row: the tile whose terrain has 0x40 and not 4 and whose region comes first among the five preferred ones. 1 with
// its row, column and offset in 0xf13940, 0xf13944, 0xda2418; else 0, those three where the scan ended.
int __cdecl RingBestTile(int x, int y, int size, int r); // 0x4a37d0
// (x, y): the original's road access function 0x4a3b40 with a size of 4; its answer.
int __cdecl RoadAccess4(int x, int y); // 0x4a3fb0
// (x, y, direction): the road access function with the size at 0x5f6d68 at (x, y); when it answers 0 and the
// direction is 0 or 1, once more that far down (0) or to the right (1). 1 or 0.
int __cdecl RoadAccessTwo(int x, int y, int direction); // 0x5b0600

extern const core::site::Site kEdgeStepSite; // 0x418b00 (__thiscall, tile)

extern const core::reimpl::Replaced kFindBestTile;
extern const core::reimpl::Replaced kRingBestTile;
extern const core::reimpl::Replaced kRoadAccess4;
extern const core::reimpl::Replaced kRoadAccessTwo;

} // namespace zeus::reimpl
