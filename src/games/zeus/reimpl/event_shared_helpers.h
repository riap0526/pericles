// Small helpers of Zeus.exe 2.1.4.0 that the event loop and several other parts of the simulation reach, our own
// implementation (core/reimpl): a counter of soldiers, a figure's cycle kind and slot, a point inside the map with a
// margin, a tile's height step, two image tables, a footprint's tiles, a foreign city's test, the population's
// removal, a chain of linked buildings, the goods a building holds or takes, the figures and terrain around a tile,
// four category lookups and three route floods. Without the environment variables core/reimpl reads, none of this
// runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4e3420 (figure, flag): for the figure types the table at 0x4e3494 sends there, 0xfeb084 or 0xfeb0c8 one down
// (flag 0) or up, and back to 0 when below 0.
int __cdecl SideSoldierCountAdjust(int figure, int flag);
// 0x4dd0b0 (figure): the figure's cycle kind (0x4e34f0), and a slot of that kind (0x4dd040) unless its type is 0xa,
// 0xe or 6 or the kind is below 0.
int __cdecl FigureAssignCycleSlot(int figure);
// 0x56f0d0 (a, mode): one of seven small rules by mode (0 .. 6), a rule of its own above.
int __cdecl ModeValue56f0d0(int a, int mode);
// 0x496080 (x, y, margin): inside the map (0x496010) and far enough from its edge by the margin; al.
int __cdecl MapPointInsideMargin(int x, int y, int margin);
// 0x53e650 (building), this in ecx not read: whether the figure at the building's +0x5c is still there, its own,
// and of type 0x3a in state 7 or 8; else +0x5c is set to 0 (unless it was 0). al.
int __thiscall BuildingCheckLinkedFigure(void *self, int building);
// 0x45fa20 (tile): the tile's height at 0x8e01fa stepped by the mode at 0xda23f8, or kept within 2 of its
// neighbours' highest and lowest.
int __cdecl TerrainHeightStep(int tile);
// 0x482360 (k, j) and 0x4825c0 (k, j, m): image numbers from tables the original builds on its stack.
int __cdecl ImageForKindA(int k, int j);
int __cdecl ImageForKindB(int k, int j, int m);
// 0x4a4840 (x, y, size): 0 when a tile of the size's list (0x5f079e, 0x5f07f2, 0x78ad6c) fails 0x4a4e70 and has
// none of the terrain bits 1 and 0x300002; else 1. The tile of (x, y) goes into 0xda2418.
int __cdecl FootprintTilesClear(int x, int y, int size);
// 0x5b9410 (value): a test of a foreign city through 0x5b9350, 0x5b95c0 and 0x5b93a0; al.
int __cdecl ForeignCityCheck(int value);
// 0x5675b0 (n): 0xfe9154 = n, then the population raised by n (0x567650).
int __cdecl PopulationAddNoting(int n);
// 0x5675d0 (n): the population lowered by n (0x567620).
int __cdecl PopulationRemoveCall(int n);
// 0x567620 (n): the population at 0xfe6a7c lowered by n (0 when below 0), then 0x566930.
int __cdecl PopulationRemove(int n);
// 0x5b23a0 (building): the sum of +0x3c of the next 8 or 15 buildings linked through +0x3a whose +0x12 is not 0;
// 0 when the chain breaks.
int __cdecl BuildingChainSum(int building);
// 0x5b4670 (building, good): whether the chain of the building needs work; al.
int __cdecl BuildingChainNeedsWork(int building, int good);
// 0x4a85f0 (tile, direction): from the direction after the one given, the first of the eight neighbour tiles that is
// passable, has no building and lies as high as the tile; else -1.
int __cdecl NeighbourNextSameHeight(int tile, int direction);
// 0x4a8650 (tile, type): whether a figure of the type in state 8 that stands on a neighbour tile names this tile; al.
int __cdecl NeighbourHasFigureHere(int tile, int type);
// 0x541610 (figure, building): whether the figure is of type 0x3a, belongs to the building and is in state 7 or 8;
// al.
int __cdecl FigureAtBuildingState78(int figure, int building);
// 0x569d90 (terrain, mode): whether the terrain bits allow it under the limits at 0x641f74 or 0x641fa4; al.
int __cdecl TerrainAllows(int terrain, int mode);
// 0x566d20 (no arguments): the two sums 0xfe6a8c and 0xfe6a90 set to 0; 0.
int __cdecl ClearTwoCounters();
int __cdecl TileTwoBitField(int i, int tile); // 0x4a30e0: two bits of the tile's dword at 0xb1e8f8, at 2i
// 0x40cc10 (building, k): the building's word for good k (1 .. 22, through the table at 0x40cca0).
int __cdecl BuildingGoodsByKind(int building, int k);
// 0x48a880 (building, k): whether the building takes more of good k (two tables of the original); al.
int __cdecl BuildingCanAccept(int building, int k);
// 0x4e34f0 (figure): the figure's cycle kind.
int __cdecl FigureCycleKind(int figure);
// 0x403f00 (type): a category of the type (the table at 0x403fb8), -1 for the others.
int __cdecl TypeCategory(int type);
// 0x4ff8d0 and 0x4ffa60 (building): two measures of a house of type 0xc .. 0xe from the level table (0x433d80).
int __cdecl HouseLevelGapA(int building);
int __cdecl HouseLevelGapB(int building);
// 0x4ea330 (building): 1, 2 or 3 by 0x4e8d20's answer, else 0.
int __cdecl BuildingClass3Level(int building);
// 0x503a60, 0x588920, 0x58d320 (x1, y1, x2, y2): a flood of distances from (x1, y1) over the tiles one of three
// rules lets through (the distance table 0x1079460 cleared first); whether (x2, y2) was reached. 0x58bc40 passes its
// four arguments to 0x503a60.
int __cdecl RouteFloodReachesA(int x1, int y1, int x2, int y2);
int __cdecl RouteFloodCall(int x1, int y1, int x2, int y2);
int __cdecl RouteFloodReachesB(int x1, int y1, int x2, int y2);
int __cdecl RouteFloodReachesC(int x1, int y1, int x2, int y2);

extern const core::reimpl::Replaced kSideSoldierCountAdjust;
extern const core::reimpl::Replaced kFigureAssignCycleSlot;
extern const core::reimpl::Replaced kModeValue56f0d0;
extern const core::reimpl::Replaced kMapPointInsideMargin;
extern const core::reimpl::Replaced kBuildingCheckLinkedFigure;
extern const core::reimpl::Replaced kTerrainHeightStep;
extern const core::reimpl::Replaced kImageForKindA;
extern const core::reimpl::Replaced kImageForKindB;
extern const core::reimpl::Replaced kFootprintTilesClear;
extern const core::reimpl::Replaced kForeignCityCheck;
extern const core::reimpl::Replaced kPopulationAddNoting;
extern const core::reimpl::Replaced kPopulationRemoveCall;
extern const core::reimpl::Replaced kPopulationRemove;
extern const core::reimpl::Replaced kBuildingChainSum;
extern const core::reimpl::Replaced kBuildingChainNeedsWork;
extern const core::reimpl::Replaced kNbrSameHeight;
extern const core::reimpl::Replaced kNeighbourHasFigureHere;
extern const core::reimpl::Replaced kFigureAtBuildingState78;
extern const core::reimpl::Replaced kTerrainAllows;
extern const core::reimpl::Replaced kTileTwoBitField;
extern const core::reimpl::Replaced kClearTwoCnt;
extern const core::reimpl::Replaced kBuildingGoodsByKind;
extern const core::reimpl::Replaced kBuildingCanAccept;
extern const core::reimpl::Replaced kFigureCycleKind;
extern const core::reimpl::Replaced kTypeCategory;
extern const core::reimpl::Replaced kHouseLevelGapA;
extern const core::reimpl::Replaced kHouseLevelGapB;
extern const core::reimpl::Replaced kBuildingClass3Level;
extern const core::reimpl::Replaced kRouteFloodReachesA;
extern const core::reimpl::Replaced kRouteFloodCall;
extern const core::reimpl::Replaced kRouteFloodReachesB;
extern const core::reimpl::Replaced kRouteFloodReachesC;

// The originals these call that stay the original (each runs in both sides when compared).
extern const core::site::Site kFootprintTileTestSite;  // 0x4a4e70 (x, y, 1, size, i)
extern const core::site::Site kForeignCityIndexSite;   // 0x5b9350 (value): an index or -1
extern const core::site::Site kForeignCityFlagSite;    // 0x5b93a0 (index): al
extern const core::site::Site kPopulationHighestSite;  // 0x566930: the highest population kept
extern const core::site::Site kBuildingClassRawSite;   // 0x4e8d20 (building): a class number

} // namespace zeus::reimpl
