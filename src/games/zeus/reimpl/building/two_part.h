// Three functions of Zeus.exe 2.1.4.0 for the building of type 0x50, which stands in several parts, our own
// implementation (core/reimpl): the tiles it covers, where it reaches a road, and whether it does. Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x5b02e0 (building, x0, y0, x1, y1): the first and the last tile of its main part's rectangle in the direction
// (+0xac) it was built in, written through the caller's four pointers. eax is y1 (the pointer).
int __cdecl Building50TileSpan(int building, int *x0, int *y0, int *x1, int *y1);
// 0x5b04f0 (building): when a road is found for it (0x5b0600, with the direction of the main part or of the part
// before it), +0x20 is 0 and +0x26, +0x28 the road's tile. eax is the search's answer.
int __cdecl Building50RoadRefresh(int building);
// 0x5b0590 (building): +0x18 is 100 for a main part whose tile (+0x26, +0x28) is a road, else 0. eax: 100, or +0x26
// without a road there, or the main part's number for another part.
int __cdecl Building50RoadFlag(int building);

extern const core::reimpl::Replaced kBuilding50TileSpan;
extern const core::reimpl::Replaced kBuilding50RoadRefresh;
extern const core::reimpl::Replaced kBuilding50RoadFlag;

} // namespace zeus::reimpl
