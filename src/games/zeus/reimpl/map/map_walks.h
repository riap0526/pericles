// Three walks over the map's tiles of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): what some terrain and two
// kinds of buildings add to the desirability, a flood that may pass through orchards, and the nearest ring of tiles
// with one to take. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x493c80, no arguments: for every tile of the map, the desirability of what is on it added around it (0x4a4bf0, size
// 1): a building of type 0x76 or 0x7e with its own four values (0x433d50); else, with the bit 0x80 of the tile's byte
// at 0xd00d68, the values of type 2 where the terrain has bit 2 (where it has not, the bit is cleared); else those of
// type 0x80 for terrain bit 0x20, or -2, 1, 1, 2 for bit 0x1000. eax: the map's height.
int __cdecl DesirabilityUpdateTerrain();
// 0x588d30 (x1, y1, x2, y2): the flood of 0x5883e0 (route_flood.h) with the bits 0x13d, and a tile whose terrain has
// bit 0x10000000 let through only when the building on it is an orchard's tree (0x4a96e0). 1 when (x2, y2) was
// reached, else 0. No coordinate is checked.
int __cdecl FloodReach13d(int x1, int y1, int x2, int y2);
// 0x4a39d0 (x, y, size, rings): 1 as soon as 0x4a37d0 finds a tile in the ring 0, 1, .. rings; else 0.
int __cdecl NearestRingTile(int x, int y, int size, int rings);

// 0x4a4bf0 (x, y, size, value, every, step, rings), still the original's: the value added to the desirability of the
// rings around the square, changed by step every so many rings. It writes the grid at 0xc9b4e8 and 0xda2418.
extern const core::site::Site kDesirabilityAddBySizeSite;

extern const core::reimpl::Replaced kDesirabilityUpdateTerrain;
extern const core::reimpl::Replaced kFloodReach13d;
extern const core::reimpl::Replaced kNearestRingTile;

} // namespace zeus::reimpl
