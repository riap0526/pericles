// Who can walk on each tile of the map, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the word of a tile
// whose bits the searches for a way test (0x105fe40). Without the environment variables core/reimpl reads, none of this
// runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x5876f0 (x1, y1, x2, y2, a number nothing reads): the bits of the tiles of a rectangle, kept inside the map, from
// the terrain, the building, the small object and the image of each. Bits are only added to what the tile has (but for
// one kind of road, whose word is set): a tile that changed keeps its old bits until all of them are made anew. A tile
// that says it has a building, with none on it, is repaired: its terrain, its image and two bytes of it are written.
int __cdecl RouteMaskUpdate(int x1, int y1, int x2, int y2, int unused);
// 0x587b30: every tile's bits cleared, then the whole map.
int __cdecl RouteMaskRebuild();

extern const core::reimpl::Replaced kRouteMaskUpdate, kRouteMaskRebuild;

} // namespace zeus::reimpl
