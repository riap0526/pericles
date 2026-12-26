// A figure's route and its place on the map, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4d8990 (figure): the figure's route given back when it is still its owner, and forgotten. The callers push a
// second argument that nothing reads. eax is the figure's number.
int __cdecl FigureRouteRemove(int figure);

// 0x4d8b10 (figure): the direction of its next step (+0x11): the next byte of its route; 8 at the route's end, which
// gives the route back; without a route 8 at its destination and 10 elsewhere.
int __cdecl FigureRouteNextDirection(int figure);

// 0x4d9750 (figure, steps): that many steps along its straight line, fifteen to a tile. eax is 1 when it had arrived.
int __cdecl CrossCountryMove(int figure, int steps);

// 0x4e3220 (figure, x, y): taken off its tile and put on another.
int __cdecl FigurePlaceAt(int figure, int x, int y);

// 0x4cc850: every tile of the map whose first figure is no longer there gets the one that stood behind it.
int __cdecl TileHeadsDropDead();

// 0x4d1ef0 (figure, x, y): off to a free tile near (x, y), with its present place kept as the one it came from.
int __cdecl FigureDestNearTile(int figure, int x, int y);

extern const core::reimpl::Replaced kFigureRouteRemove, kFigureRouteNextDirection, kCrossCountryMove, kFigurePlaceAt,
    kTileHeadsDropDead, kFigureDestNearTile;

// Functions of the game these call.
extern const core::site::Site kFigureTileRemoveSite; // 0x4dca70 (figure): off its tile's list
extern const core::site::Site kFigureTileAddSite;    // 0x4dc860 (figure): onto its tile's list
extern const core::site::Site kFreeTileNearSite;     // 0x461c20 (addresses of x and y): a free tile near them

} // namespace zeus::reimpl
