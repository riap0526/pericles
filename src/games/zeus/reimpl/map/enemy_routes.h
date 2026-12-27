// The way of an enemy army over the map, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the grid that says
// how an enemy gets over each tile, and the search over it. Without the environment variables core/reimpl reads, none
// of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x502ee0 (x1, y1, x2, y2, building, limit): the distances from (x1, y1), 1 when (x2, y2) has one. With the building
// 0 the cheapest tile is taken next, limit tiles at the most; with a building the tiles are taken in turn, its own
// among them, and the limit is not looked at. When the last search was this one and its distances are still there, 1
// at once: neither the map, the building nor the limit is part of that test.
int __cdecl EnemyRouteFlood(int x1, int y1, int x2, int y2, int through, int limit);

// 0x58bbe0: the same with the same six.
int __cdecl EnemyRouteFloodCall(int x1, int y1, int x2, int y2, int through, int limit);
// 0x502ba0 (x1, y1, x2, y2): the grid of the ways anew for a rectangle, kept inside the map.
int __cdecl EnemyRouteGridUpdate(int x1, int y1, int x2, int y2);
// 0x502eb0: the whole grid, every tile outside the map closed; and 0x587b80, one jump to it.
int __cdecl EnemyRouteGridRebuild();
int __cdecl EnemyRouteGridRebuildJump();

extern const core::reimpl::Replaced kEnemyRouteFlood, kEnemyRouteFloodCall, kEnemyRouteGridUpdate,
    kEnemyRouteGridRebuild, kEnemyRouteGridRebuildJump;

// 0x546530 and 0x5463b0 (building), __thiscall on the models' object 0xfe5100: al is what the method at +0x9c, +0x8c of
// the building's model says, 0 without one.
extern const core::site::Site kModelSays9cSite, kModelSays8cSite;

} // namespace zeus::reimpl
