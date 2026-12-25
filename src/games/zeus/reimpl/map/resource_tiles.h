// The search for the nearest tile a gatherer can work on in Zeus.exe 2.1.4.0 (trees, ore and one more kind of terrain),
// our own implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
//
// The kinds are terrain bits: 0x20000 and 0x120000 the two kinds of trees; 0x100002, 0x200002 and 0x300000 what is
// worked on from the tile beside it; any other (the callers give 1) is looked for only while the byte at 0xb1e8f0 is
// not 0.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The two lists the search collects its tiles in, 4,000 dwords each, one right after the other (they are the lists of
// buildings by good, borrowed; they move with the building table).
constexpr DWORD kCandidateTiles = 0xb16bb4;  // where the gatherer would stand
constexpr DWORD kCandidateTargets = 0xb1aa34; // what it would work on (only the kinds worked on from beside)

// 0x49f120 (tile, threshold): for each of the eight tiles around the tile (north, north-east, east, south-east, south,
// south-west, west, north-west), 1 when its byte in the growth grid (0xc1c648) is not above the threshold's low byte,
// else 0, into 0xda2470 .. 0xda248c. eax: the last of them.
int __cdecl TileNeighborsGrowthAtMost(int tile, int threshold);
// 0x4a85b0 (x, y, least growth, kind, x out, y out, flag): 0x4a86e0 over the whole map.
int __cdecl ResourceTileFindNearest(int x, int y, int growth, int kind, int *outX, int *outY, int flag);
// 0x4a86e0 (x, y, least growth, kind, x0, y0, x1, y1, x out, y out, flag): the tile of the kind with the shortest way
// from (x, y), of those in x0 <= x < x1, y0 <= y < y1 with at least that growth and no figure of the gatherer's type
// on them. 1 when there is one: where to stand in 0xf13944 and 0xf13940, what to work on through the two pointers.
// 0 when there is none: 0xb1e8f2 is set to 1 for the kinds worked on from beside, 0xb1e8f0 to 0 for the kind 1.
// The tiles are searched in batches of 3,999. Three oddities of the original are kept:
// - The ore's list can grow past that number without the batch being closed (up to eight entries a tile and a test
//   for exactly 3,999).
// - When the last tile put in the list fills a batch exactly (whether or not other tiles follow it), 0 is returned
//   and 0xb1e8f2 or 0xb1e8f0 changed as when there is none, even if a batch found one: the four places are written
//   then.
// - When the nearest one is 10,000 steps away or more, 1 is returned and none of the four places written.
int __cdecl ResourceTileFindNearestIn(int x, int y, int growth, int kind, int x0, int y0, int x1, int y1, int *outX,
                                      int *outY, int flag);
// 0x48cdb0 (kind, x, y): al 1 when 0x4a85b0 finds one (the trees: any of four rounds, fully grown first), 0xf13940 and
// 0xf13944 put back to what they were. The rest of eax is 0, or 0xf13940's when no tree is found.
int __cdecl ResourceTileExists(int kind, int x, int y);

extern const core::reimpl::Replaced kTileNeighborsGrowthAtMost;
extern const core::reimpl::Replaced kResourceTileFindNearest;
extern const core::reimpl::Replaced kResourceTileFindNearestIn;
extern const core::reimpl::Replaced kResourceTileExists;

} // namespace zeus::reimpl
