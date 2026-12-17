// Small searches and moves of soldiers, companies, monsters and other figures in Zeus.exe 2.1.4.0, our own
// implementation (core/reimpl): the nearest target, a shooter turning to its target, the next step of a route, the
// nearest building of a company, the nearest of eight points, a monster kind's flag, the nearest figure of a kind,
// the nearest reachable soldier and the best of five values. Without the environment variables core/reimpl reads, none
// of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4e1410 (figure, limit): 0x4e1440 on the figure's tile.
int __cdecl FigureFindTargetNear(int figure, int limit);
// 0x4e1440 (x, y, limit): the figure 1 .. 1999 of kind 0x28 .. 0x2a (within figure_stat's range of the current
// figure), 0x3f or 0x40 with the best weight less distance; its tile into 0xf13944 and 0xf13940. 0 when none.
int __cdecl FigureFindTargetAt(int x, int y, int limit);
// 0x4d2690 (figure): +0x36 counts to 20; then it is cleared and +0x12 turned towards the target 0x4e1670 gives.
int __cdecl FigureFaceTargetTick(int figure);
// 0x4d8a80 (figure): the direction of the route's next step (8 at its end), or without a route 8 or 10 by the
// direction to the destination.
int __cdecl FigureNextRouteDirection(int figure);
// 0x5026b0 (company): the nearest building to 0xfeaff0, 0xfeaff4 the flood from the company's tile reaches; its tile
// and number into the company's +0x3a .. +0x3f.
int __cdecl FormationNearestBuilding(int company);
// 0x4a40e0 (figure): which of the eight points at 0x902bc4 the flood from the figure reaches first; -1 when none.
int __cdecl FigureNearestOf8Points(int figure);
// 0x52f150 (a monster kind's record): al = whether its kind (the dword at this) is 1, 10, 16 or above 17.
int __thiscall MonsterKindFlag(void *self);
// 0x56b740 (figure, limit): the nearest figure of kind 0x35 that is not fighting; 0 when none is nearer than limit.
int __stdcall FigureNearestType35(int figure, int limit);
// 0x4fc790 (x, y): the nearest soldier (kinds 0x28 .. 0x2a) the flood reaches from (x, y); 0 when none.
int __cdecl FigureNearestReachable28(int x, int y);
// 0x4ce290 (five ints): the first of the largest of their hundreds when above 0; -1 when none is.
int __cdecl BestOf5Hundreds(const int *values);
// 0x4a41c0 (figure): 1 when the figure stands alone on its tile or no tile within five rings has water (terrain bit
// 2) free of figures but kinds 0x18 and 6; else 0.
int __cdecl FigureFindFreeWaterTile(int figure);
// 0x4a31e0 (tile, figure): which of the four sides of the tile a roaming figure may take, into the eight dwords at
// 0xda2470; their count.
int __cdecl RoamAdjacentRoads(int tile, int figure);

extern const core::reimpl::Replaced kFigureFindTargetNear, kFigureFindTargetAt, kFigureFaceTargetTick,
    kFigureNextRouteDirection, kFormationNearestBuilding, kFigureNearestOf8Points, kMonsterKindFlag,
    kFigureNearestType35, kFigureNearestReachable28, kBestOf5Hundreds, kFigureFindFreeWaterTile, kRoamAdjacentRoads;

extern const core::site::Site kFigureFindTargetSite; // 0x4e1670 (figure, limit)
extern const core::site::Site kFloodFromTileSite;    // 0x58d500 (x, y)

} // namespace zeus::reimpl
