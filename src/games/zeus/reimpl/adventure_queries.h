// Small queries of Zeus.exe 2.1.4.0 about the gods, monsters and heroes of the adventure, the heroes' halls and the
// sanctuaries, orchards and a few other things, our own implementation (core/reimpl). None writes anything itself.
// Most are methods in the original: self is the record in ecx, an address of the game (or an object the function does
// not look at). Without the environment variables core/reimpl reads, none of this runs.
//
// The records: the adventure's settings (0xffa450: 24 gods, a dword each, then a monster at +0x60), a hero (0xf0e4e8,
// 28 bytes each, 8 of them), a monster (0xfe43f0, 32 bytes, 18), a god (0xef5dd8, 52 bytes, 14).
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x586b30 (settings, i): the god in place i.
int __thiscall AdventureGodAt(void *self, int i);
// 0x586b40 (settings, place 0 .. 8): the monster there: of the two hostile gods, the adventure's own, of the six
// friendly gods; -1 for the other places.
int __thiscall AdventureMonsterAt(void *self, int place);
// 0x586c40 (settings, place 0 .. 2): the hero who deals with the monster there; -1 for the other places.
int __thiscall AdventureHeroAt(void *self, int place);
// 0x586c90, 0x586d50 (god), this not read: the monster a hostile god, a friendly god sends, -1 for none.
int __thiscall GodHostileMonster(void *self, int god);
int __thiscall GodFriendlyMonster(void *self, int god);
// 0x586db0 (monster), this not read: the hero who deals with it, -1 for none.
int __thiscall MonsterHero(void *self, int monster);
// 0x586e50 (settings, god): the god's place, -1 when not there.
int __thiscall AdventureGodSlot(void *self, int god);
// 0x586e70 (settings, monster), 0x586ea0 (settings, hero): the first place with it, -1 when not there.
int __thiscall AdventureMonsterSlot(void *self, int monster);
int __thiscall AdventureHeroSlot(void *self, int hero);
// 0x587020 (settings, monster): its place is one of the friendly gods'; al.
int __thiscall AdventureMonsterFriendly(void *self, int monster);
// 0x587080 (a god's place), this not read: 1, 0, or 2 for no place of the 24.
int __thiscall AdventureSlotSide(void *self, int place);

// 0x4fa5d0 (hero): the number of the hero's hall in use, 0 for none.
int __thiscall HeroHall(void *self);
// 0x4fa620 (hero): the hero's hall may be built; al.
int __thiscall HeroCanBuildHall(void *self);
// 0x403d40 (category): the building menu's category (a row of 0x5f27d8) has something to build.
int __cdecl BuildMenuHasItem(int category);

// 0x4ac7c0 (which), this not read: enemies of two groups are in the city, or (which is 0) others are; al.
int __thiscall EnemiesPresent(void *self, int which);
// 0x56f3b0 (tile, building), this not read: the tile is one of the building's list at 0x642388; al.
int __thiscall TrackTileListed(void *self, int tile, int building);
// 0x546db0 (building type), this not read: the god of the sanctuary type, -1 for the others.
int __thiscall BuildingTypeGod(void *self, int type);
// 0x52f190 (monster): not a monster of kind 1 or 0xa; al.
int __thiscall MonsterWalksOnLand(void *self);

// 0x4a96e0 (building), this not read: a tree of an orchard (types 0x23, 0x24, 0xd9); al.
int __thiscall BuildingIsOrchardTree(void *self, int building);
// 0x4a9720 (building, whole), this not read: what the building yields, in hundredths.
int __thiscall OrchardYieldPercent(void *self, int building, int whole);
// 0x4aa780 (building, whole), this not read: what a tree yields.
int __thiscall OrchardTreeYield(void *self, int building, int whole);
// 0x4aa7d0 (figure, first), this not read: the first building from that number on that the figure works at.
int __thiscall BuildingFindForFigure(void *self, int figure, int first);
// 0x4ab100 (building), this not read: a field (types 0x1f .. 0x21); al.
int __thiscall BuildingIsField(void *self, int building);

// 0x4e6010 (god): the god's sanctuary may be built: none stands yet, and three of the god's flags allow it; al.
int __thiscall GodCanBuildSanctuary(void *self);
// 0x565d40 (which), this not read: one of three estimates (1 .. 3), their average with a surcharge (0), or 0.
int __thiscall ClassCostEstimate(void *self, int which);
// 0x5ba890 (good): the sanctuary of the god the good belongs to stands and its byte + 0xda is 0; al.
int __cdecl GoodsGodWaiting(int good);

extern const core::reimpl::Replaced kAdventureGodAt;
extern const core::reimpl::Replaced kAdventureMonsterAt;
extern const core::reimpl::Replaced kAdventureHeroAt;
extern const core::reimpl::Replaced kGodHostileMonster;
extern const core::reimpl::Replaced kGodFriendlyMonster;
extern const core::reimpl::Replaced kMonsterHero;
extern const core::reimpl::Replaced kAdventureGodSlot;
extern const core::reimpl::Replaced kAdventureMonsterSlot;
extern const core::reimpl::Replaced kAdventureHeroSlot;
extern const core::reimpl::Replaced kAdventureMonsterFriendly;
extern const core::reimpl::Replaced kAdventureSlotSide;
extern const core::reimpl::Replaced kHeroHall;
extern const core::reimpl::Replaced kHeroCanBuildHall;
extern const core::reimpl::Replaced kBuildMenuHasItem;
extern const core::reimpl::Replaced kEnemiesPresent;
extern const core::reimpl::Replaced kTrackTileListed;
extern const core::reimpl::Replaced kBuildingTypeGod;
extern const core::reimpl::Replaced kMonsterWalksOnLand;
extern const core::reimpl::Replaced kBuildingIsOrchardTree;
extern const core::reimpl::Replaced kOrchardYieldPercent;
extern const core::reimpl::Replaced kOrchardTreeYield;
extern const core::reimpl::Replaced kBuildingFindForFigure;
extern const core::reimpl::Replaced kBuildingIsField;
extern const core::reimpl::Replaced kGodCanBuildSanctuary;
extern const core::reimpl::Replaced kClassCostEstimate;
extern const core::reimpl::Replaced kGoodsGodWaiting;

} // namespace zeus::reimpl
