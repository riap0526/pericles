// Two route walks of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): from the destination back along the
// routing distance grid to the start, one direction a step, then the directions copied in walking order into one of
// the figures' route paths. One for routes on land, one for routes on water. Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The game's addresses these two functions read and write (the image is at 0x400000, no relocations).
constexpr DWORD kRoutingDistanceGrid = 0x1079460;   // dword a tile, signed: steps from the start of the search; not saved
constexpr DWORD kTerrainGrid = 0xcce128;            // dword a tile
constexpr DWORD kRandomGrid = 0xca7ff8;             // byte a tile
constexpr DWORD kRandomValue = 0xf137d4;            // dword: a value the game's random generator leaves; not saved
constexpr DWORD kMapStartOffset = 0xda2f80;         // dword: the grid offset of the map's first tile
constexpr DWORD kDirectionOffsets = 0x64324c;       // 8 dwords: the grid offset of the next tile in each direction
constexpr DWORD kRoutingDestOffset = 0x102d1f4;     // dword: the grid offset the last walk started from; not saved
constexpr DWORD kRoutingDirectionPath = 0x10df0c8;  // 500 bytes: the directions as walked back; not saved
constexpr DWORD kRoutePaths = 0xe7aec8;             // 1000 paths of 500 bytes
constexpr DWORD kRoutePathSize = 500;
constexpr DWORD kRoutePathCount = 1000;
constexpr DWORD kGridRow = 228;

// 0x58bc80 (directions, path, start x, start y, destination x, destination y): directions 8 looks at every
// direction, any other value at every second one. eax: the number of steps written into the path, or 0 (no route,
// the destination is the start or next to it, or 500 steps).
int __cdecl MapRoutingGetPath(int directions, int path, int start_x, int start_y, int dest_x, int dest_y);
// 0x58dce0 (path, start x, start y, destination x, destination y, flotsam): every direction; between two tiles as near
// it leaves a tile with terrain bit 16 for one without, else it goes by a random value (flotsam 1: the random grid's
// byte of the tile). eax as above.
int __cdecl MapRoutingGetPathOnWater(int path, int start_x, int start_y, int dest_x, int dest_y, int flotsam);

extern const core::reimpl::Replaced kMapRoutingGetPath;
extern const core::reimpl::Replaced kMapRoutingGetPathOnWater;

} // namespace zeus::reimpl
