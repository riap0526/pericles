// Six flood fills of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): five fill the table of distances from a
// start over the tiles a mask of the route bits lets through (until a target, a tile of a list or nothing is left),
// and one gives the tiles joined to a tile a region's label. Without the environment variables core/reimpl reads,
// none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"

namespace zeus::reimpl {

// The marks of the first tile of a list a fill reaches (0x588b20 only): dword a tile, not saved.
constexpr DWORD kFloodListMarks = 0xffa580;

// The region labels (0x492120); none of them is in the saved game.
constexpr DWORD kRegionSize = 0x91d880;     // dword: one more for every tile labelled
constexpr DWORD kRegionRun = 0x91d884;      // dword: tiles taken next in a row; past 30 the sub-label goes up
constexpr DWORD kRegionSubLabel = 0x91d888; // dword: the sub-label, whose low byte goes into kRegionSubTable
constexpr DWORD kRegionTail = 0x91d88c;     // dword: where the next tile goes in the queue
constexpr DWORD kRegionHead = 0x91d890;     // dword: the next tile taken from the queue
constexpr DWORD kRegionQueue = 0x91d894;    // 1000 dwords: tile offsets, a ring
constexpr DWORD kRegionQueueSize = 1000;
constexpr DWORD kRegionSubTable = 0xc42778; // byte a tile: the sub-label (right before kRegionLabels)
constexpr DWORD kRegionLabels = 0xc4f288;   // byte a tile: the region's label, 0 for none
constexpr DWORD kRegionOffsets = 0x5f2318;  // 4 dwords in the exe's data: north, east, south, west (-228, 1, 228, -1)

// (x1, y1, x2, y2): any of the bits 0x17d. 1 when the target (x2, y2) came out of the queue and has a distance, else
// 0. The distances, the queue and the numbers stay behind as the fill left them.
int __cdecl FloodReach17d(int x1, int y1, int x2, int y2); // 0x5883e0
// (x, y, list, n): the bits 0x11d. The list's tiles marked with their place + 1 (the smallest place of a tile wins);
// the place + 1 of the first marked tile out of the queue, else 0.
int __cdecl FloodFirstListed(int x, int y, const int *list, int n); // 0x588b20
// (x, y, list, n): the bits 0x19c. Every tile out of the queue compared with the list from its end: the place + 1 of
// the last entry that is the tile, else 0.
int __cdecl FloodFindLast(int x, int y, const int *list, int n); // 0x58a4d0
// The same with the bits 0x10c, the list compared from its start (no entry when n is 0 or below).
int __cdecl FloodFindFirst(int x, int y, const int *list, int n); // 0x58a8c0
// (x, y): the bits 0x10c until the queue is empty. eax is what the original leaves: the queue's last tail.
int __cdecl FloodAll(int x, int y); // 0x58b3c0
// (tile offset, label): the tile and every tile joined to it that the route bits 0x10c let through (with the bit 8,
// only where the terrain has 0x400) and that has no label yet get the label's low byte and the sub-label's. eax is
// what the original leaves there (no caller reads it).
int __cdecl RegionLabel(int tile, int label); // 0x492120

extern const core::reimpl::Replaced kFloodReach17d;
extern const core::reimpl::Replaced kFloodFirstListed;
extern const core::reimpl::Replaced kFloodFindLast;
extern const core::reimpl::Replaced kFloodFindFirst;
extern const core::reimpl::Replaced kFloodAll;
extern const core::reimpl::Replaced kRegionLabel;

} // namespace zeus::reimpl
