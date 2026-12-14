// The nine checks of Zeus.exe 2.1.4.0 whether one tile can be reached from another, our own implementation
// (core/reimpl): each fills the table of distances from the start until the target comes up, over the tiles its own
// rule lets through (roads, one of seven sets of bits, walls). Without the environment variables core/reimpl reads,
// none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/routing_path.h"

namespace zeus::reimpl {

// The tables and the numbers of a route search (besides the distances, the terrain, the map's first tile and the
// start's tile offset, kRoutingDestOffset, which are in routing_path.h). None but the count of searches is in the
// saved game.
constexpr DWORD kRoutingQueue = 0x10ac0a0;       // dword: 0xcb10 tile offsets, right after the distances
constexpr DWORD kRoutingSearchCount = 0x102d1c4; // dword: one more at each search
constexpr DWORD kRoutingTail = 0x102d1f8;        // dword: where the next tile goes in the queue
constexpr DWORD kRoutingHead = 0x102d1fc;        // dword: the tile looked at
constexpr DWORD kRoutingFlag = 0x10df2c0;        // dword: 1 after any of the nine
constexpr DWORD kRoutingBits = 0x105fe40;        // word a tile: the bits the seven sets test; ends at the distances
constexpr DWORD kRoutingWalls = 0x1039d10;       // signed byte a tile: 0 .. 2 on a wall

// (x1, y1, x2, y2): whether (x2, y2) is reached from (x1, y1), 1 or 0. The distances, the queue and the numbers stay
// behind as the search left them, for the callers that build a route from them. No coordinate is checked.
int __cdecl RouteReachRoad(int x1, int y1, int x2, int y2);    // 0x587fb0: terrain & 0x1d7fdc0f is 0x800
int __cdecl RouteReachMask11c(int x1, int y1, int x2, int y2); // 0x5894f0: any of the bits 0x11c
int __cdecl RouteReachMask15c(int x1, int y1, int x2, int y2); // 0x5896f0: 0x15c
int __cdecl RouteReachMask200(int x1, int y1, int x2, int y2); // 0x589ae0: 0x200
int __cdecl RouteReachMask13c(int x1, int y1, int x2, int y2); // 0x589ed0: 0x13c
int __cdecl RouteReachMask12c(int x1, int y1, int x2, int y2); // 0x58a0d0: 0x12c
int __cdecl RouteReachMask19c(int x1, int y1, int x2, int y2); // 0x58a2d0: 0x19c
int __cdecl RouteReachMask10c(int x1, int y1, int x2, int y2); // 0x58a6c0: 0x10c
int __cdecl RouteReachWalls(int x1, int y1, int x2, int y2);   // 0x58b7d0: the walls' byte is 0 .. 2

extern const core::reimpl::Replaced kRouteReachRoad;
extern const core::reimpl::Replaced kRouteReachMask11c;
extern const core::reimpl::Replaced kRouteReachMask15c;
extern const core::reimpl::Replaced kRouteReachMask200;
extern const core::reimpl::Replaced kRouteReachMask13c;
extern const core::reimpl::Replaced kRouteReachMask12c;
extern const core::reimpl::Replaced kRouteReachMask19c;
extern const core::reimpl::Replaced kRouteReachMask10c;
extern const core::reimpl::Replaced kRouteReachWalls;

} // namespace zeus::reimpl
