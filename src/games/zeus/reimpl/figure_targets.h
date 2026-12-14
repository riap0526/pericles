// Helpers of Zeus.exe 2.1.4.0 that many kinds of figure share when they look for something to attack, our own
// implementation (core/reimpl): the tower sentry's choice of a target, the missile target by priority, the soldier's
// nearest enemy, whether a missile can fly from one tile to another (with the three steps of the cross-country
// movement it uses), three small tests of a figure (busy, Poseidon, a hostile god in person), a figure of kind 0x3b
// near a figure, the next figure of a kind a figure owns, and which gods, heroes and monsters may fight each other. Without the environment variables core/reimpl reads,
// none of this runs.
//
// Three of them are member functions of the original (__thiscall): their callers set ecx to a fixed object, and none
// of them reads it (the first instruction that touches ecx overwrites it). They take it as self and leave it unused.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/figure_moves.h"

namespace zeus::reimpl {

// The fields of a figure record these functions read or write (from kFigureRecords; the others are in
// agora_vendor.h, trade_helpers.h, figure_errands.h, figure_carriers.h and figure_moves.h).
constexpr DWORD kFigureRecCrossDestX = 0x4e;  // word: where the cross-country movement goes
constexpr DWORD kFigureRecCrossDestY = 0x50;  // word
constexpr DWORD kFigureRecCrossLeftX = 0x52;  // word, signed: how far it still has to go in x
constexpr DWORD kFigureRecCrossLeftY = 0x54;  // word, signed
constexpr DWORD kFigureRecCrossError = 0x56;  // word, signed: the error term of the line
constexpr DWORD kFigureRecCrossMajor = 0x58;  // byte: 1 when x is the major direction (2: y)
constexpr DWORD kFigureRecSentryWait = 0x80;  // byte: the tower sentry's count to its next search
constexpr DWORD kFigureRecTargetedBy = 0x84;  // word: not 0 while another figure has this one as its target
constexpr DWORD kFigureRecFlags10c = 0x10c;   // dword: bit 2 spares a soldier's target, bit 0x10 makes it busy
constexpr DWORD kFigureRecByte130 = 0x130;    // byte: not 0 raises the priority of a target of kind 0x3f
constexpr DWORD kFigureRecCursor = 0x164;     // dword, signed: where the search for the next owned figure stands

// The field of a company record (kFormations, kFormationSize) the searches read: above 0, the only company whose
// figures may be targets.
constexpr DWORD kFormationTarget = 0x8c; // dword, signed

// The number of enemy companies on the map (dword; 0 or less: the tower sentry does not look).
constexpr DWORD kEnemyFormations = 0xef57d4;
// The distance of the target the searches found (dword, signed; not in the saved game).
constexpr DWORD kTargetDistance = 0xdbb834;
// The gods' records (0x34 bytes each, by a figure's byte +0xb): +0 is 1 for a hostile god, +1 is 1 for one that
// comes in person.
constexpr DWORD kGods = 0xef5dd8;
constexpr DWORD kGodSize = 0x34;
// The objects three callees still the original's take as this: all the gods (the records are 0x10 bytes into it), and
// the record of Apollo (number 3).
constexpr DWORD kGodsObject = 0xef5dc8;
constexpr DWORD kApolloObject = 0xef5e74;
// The map's byte grid of each tile's building bits (by the tile's grid offset): the low four bits not 0 stop a missile
// on a building tile.
constexpr DWORD kBitfieldsGrid = 0xd00d68;
// The exe's table of where each ring of tiles starts in the ring offsets (words), and the ring offsets (the grid
// offsets of the tiles at each distance, words; filled by the game when it starts).
constexpr DWORD kRingStarts = 0x5f07f4;
constexpr DWORD kRingOffsets = 0x78ad6c;

// 0x4d0080 (figure): the tower sentry's count +0x80 raised; at 40 it is cleared and a target is looked for
// (missile_target_by_priority with figure_stat's item 6 as the distance); for one 10 tiles away or less the sentry's
// action becomes 8 and its own tile (+0x14, +0x16) its destination (+0x24, +0x26). eax 1 then, else 0.
int __cdecl TowerSentryPickTarget(int figure);
// 0x501940 (figure, distance): of the figures that may be targets, the one of the highest priority (kinds 0x28 .. 0x2a
// and a monster 50, 0x3f 20 or 40, 0x40 30, 0x3b 10) that is nearer than the distance and that a missile can reach,
// taken only when it is both of a higher priority and nearer than the one before; its tile in 0xf13944 and 0xf13940.
// eax the figure, or 0.
int __cdecl MissileTargetByPriority(int figure, int distance);
// 0x5017a0 (x, y, distance, figure): the nearest enemy (kinds 0x28 .. 0x2a, 0x3b, a monster) within the distance
// (doubled for one that is already a target); a figure of kind 0xb also needs a missile to reach it. eax the enemy,
// or 0.
int __cdecl SoldierNearestEnemy(int x, int y, int distance, int figure);
// 0x4d9b80 (x1, y1, x2, y2): whether a missile flies from the first tile to the second, moving figure 0 along the
// line as a scratch figure (its +0x11, +0x14, +0x16 and +0x4a .. +0x58 are left as the flight leaves them). eax 1 or 0.
int __cdecl CanLaunchMissile(int x1, int y1, int x2, int y2);
// 0x4d98e0 (figure): the cross-country movement's error term +0x56 and the distance left in the major direction
// (+0x52 or +0x54) updated for one step. eax figure * 0x184.
int __cdecl CrossCountryDelta(int figure);
// 0x4d9b00 (figure): the cross-country y +0x4c moved one step toward +0x50. eax figure * 0x184.
int __cdecl CrossCountryAdvanceY(int figure);
// 0x4d9b40 (figure): the cross-country x +0x4a moved one step toward +0x4e. eax figure * 0x184.
int __cdecl CrossCountryAdvanceX(int figure);
// 0x4fdb70 (figure): whether the figure's action is 0xe or 0x10 or its +0x10c has bit 0x10 (al 1 or 0; the rest of
// eax is figure * 0x184).
int __cdecl FigureBusyOrFlag10(int figure);
// 0x4f1720 (figure): whether the figure is the god Poseidon (kind 0x43, +0xb 1) (al 1 or 0; the rest of eax is
// figure * 0x184).
int __cdecl FigureIsPoseidon(int figure);
// 0x4ede40 (figure): whether the figure's god (+0xb) is hostile and comes in person. eax 1 or 0.
int __thiscall GodHostileInPerson(void *self, int figure);
// 0x4f7e70 (figure, rings): the first figure of kind 0x3b with a state other than 0 (one being removed too) and not
// dying on the figure's tile, else on the tiles of the rings around it, nearest ring first. eax the figure, or 0.
int __thiscall FindKind3bNear(void *self, int figure, int rings);
// 0x4f8370 (figure, kind): the next living figure of the kind, not dying, that the figure owns (+0x138), after the
// figure's cursor +0x164. eax the figure, or 0.
int __thiscall NextOwnedOfKind(void *self, int figure, int kind);
// 0x4d4910 (god, monster): whether the god is Apollo (+0xb 3), a friend (figure_stat's item 0 is 9) and has a working
// sanctuary. The monster is not read. al 1 or 0; the rest of eax is what the last step left there.
int __cdecl ApolloCanFightMonster(int god, int monster);
// 0x4d53d0 (attacker, target): whether the attacker may attack the target when one of them is a god (kind 0x43), a
// hero (0x45) or a monster (0x44); true for a target of any other kind. al 1 or 0; the rest of eax is the attacker's
// number or what a callee left there.
int __cdecl FigureMayAttackMythic(int attacker, int target);

// Still the original's (called through their addresses).
extern const core::site::Site kCrossCountryInitSite; // 0x4d9980 (figure, x1, y1, x2, y2, flag): a line's start
// 0x4e8bf0, 0x4e9440 (__thiscall, a god's record, no arguments): the god's sanctuary (a building, or 0), and whether
// it works (al). 0x4ee5b0 (__thiscall, the gods' object; two gods): whether the first may fight the second (al).
// 0x4fcd60 (hero, monster): whether the hero is one the monster fights (al). None of them writes.
extern const core::site::Site kGodSanctuaryGetSite;
extern const core::site::Site kGodSanctuaryActiveSite;
extern const core::site::Site kGodsMayFightSite;
extern const core::site::Site kHeroMonsterCheckSite;

extern const core::reimpl::Replaced kTowerSentryPickTarget;
extern const core::reimpl::Replaced kMissileTargetByPriority;
extern const core::reimpl::Replaced kSoldierNearestEnemy;
extern const core::reimpl::Replaced kCanLaunchMissile;
extern const core::reimpl::Replaced kCrossCountryDelta;
extern const core::reimpl::Replaced kCrossCountryAdvanceY;
extern const core::reimpl::Replaced kCrossCountryAdvanceX;
extern const core::reimpl::Replaced kFigureBusyOrFlag10;
extern const core::reimpl::Replaced kFigureIsPoseidon;
extern const core::reimpl::Replaced kGodHostileInPerson;
extern const core::reimpl::Replaced kFindKind3bNear;
extern const core::reimpl::Replaced kNextOwnedOfKind;
extern const core::reimpl::Replaced kApolloCanFightMonster;
extern const core::reimpl::Replaced kFigureMayAttackMythic;

} // namespace zeus::reimpl
