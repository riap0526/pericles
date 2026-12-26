// Whom a hero, a soldier or a citizen in danger looks for: the nearest monster or god in person, of Zeus.exe 2.1.4.0,
// our own implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
//
// The searches measure in tiles along the longer side, and leave |dx| in 0xf1395c and |dy| in 0xf13958. The kinds are
// the figure's byte +0xb.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4e32c0 (figure): when the figure is marked as somebody's target (+0x10c, bit 1), the mark goes and every figure
// that had it as its target (+0x82) has none. Also called with the number after the last figure's.
int __cdecl FigureDropTargetLinks(int figure);

// 0x4d2260 (figure): without a target yet, the best one 0x4e1410 finds for its range (a weight less the distance, more
// than 0 less the range) is taken, and it goes there (action 0x16).
int __cdecl FigureAttackNearTarget(int figure);

// 0x4f1a60 (figure), 0x4f1b50 (x, y): the nearest first monster of the eighteen kinds, or 0.
int __cdecl MonsterNearestFigure(int figure);
int __cdecl MonsterNearestTile(int x, int y);

// 0x4fc5f0 (figure, farthest): the nearest god in person that can be fought and reached, or 0.
int __cdecl HeroNearestGod(int figure, int farthest);

// 0x4fc870 (figure, a, b, c): the nearest monster of another kind than these within 15 tiles that no other hero is
// after, or 0. 0x4fca60: the nearest of these kinds, at any distance.
int __cdecl HeroNearestMonsterExcept(int figure, int a, int b, int c);
int __cdecl HeroNearestMonsterOf(int figure, int a, int b, int c);

// 0x4fca00 (figure, a, b, c): a monster of another kind, a god within 15 tiles, or 0x4fc790's figure.
int __cdecl HeroFindOtherTarget(int figure, int a, int b, int c);

// 0x4fcca0 (figure): one hero's choice: the kinds 5 and 1 first, then the others.
int __cdecl HeroTargetKinds5And1(int figure);

extern const core::reimpl::Replaced kFigureDropTargetLinks, kFigureAttackNearTarget, kMonsterNearestFigure,
    kMonsterNearestTile, kHeroNearestGod, kHeroNearestMonsterExcept, kHeroNearestMonsterOf, kHeroFindOtherTarget,
    kHeroTargetKinds5And1;

// Functions of the game these call.
extern const core::site::Site kMonsterFigureAtSite; // 0x52f1d0 (this: the monster's record; place): a figure or 0
extern const core::site::Site kGodFigureSite;       // 0x4ea490 (this: the god's record): its figure or 0
extern const core::site::Site kRouteReachesWaterSite; // 0x58b560 (x1, y1, x2, y2): not 0 when there is a way

} // namespace zeus::reimpl
