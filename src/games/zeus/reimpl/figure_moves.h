// Helpers of Zeus.exe 2.1.4.0 that many kinds of figure share when they move, our own implementation (core/reimpl):
// one movement tick, the heights after entering a tile, the corpse's countdown, putting a company's member back to
// its action 3, whether a figure is in an active company, whether the current figure is healthy at its post, whether
// a class is in a fixed set, and a cart's image group for a good. Without the environment variables core/reimpl reads,
// none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/routing_path.h"

namespace zeus::reimpl {

// The fields of a figure record these functions read or write (from kFigureRecords; the others are in
// agora_vendor.h, trade_helpers.h, figure_errands.h and figure_carriers.h).
constexpr DWORD kFigureRecPrevTileX = 0x18;  // word, signed: the tile the figure came from (set by its callers)
constexpr DWORD kFigureRecPrevTileY = 0x1a;  // word, signed
constexpr DWORD kFigureRecByte1d = 0x1d;     // byte: cleared with the heights
constexpr DWORD kFigureRecRoutePath = 0x3a;  // word, signed: the figure's route path (not checked)
constexpr DWORD kFigureRecRouteStep = 0x3c;  // word, signed: the step along it
constexpr DWORD kFigureRecRouteLength = 0x3e; // word, signed: the path's length
constexpr DWORD kFigureRecByte40 = 0x40;     // byte: set to 0x18 for a figure of kind 0x27 facing bit 0x8000
constexpr DWORD kFigureRecOnRoad = 0x41;     // byte: 1 when the figure's tile has the road bit 0x40
constexpr DWORD kFigureRecHealthFull = 0x42; // word, signed
constexpr DWORD kFigureRecHealth = 0x44;     // word, signed
constexpr DWORD kFigureRecCrossX = 0x4a;     // word: the cross-country position
constexpr DWORD kFigureRecCrossY = 0x4c;     // word
constexpr DWORD kFigureRecWord132 = 0x132;   // word, signed: not below 0 for a kind 0x39 in an active company
constexpr DWORD kFigureRecPostX = 0x14c;     // word: the tile the figure keeps as its post
constexpr DWORD kFigureRecPostY = 0x14e;     // word

// The fields of a company record (kFormations, kFormationSize in figure_carriers.h).
constexpr DWORD kFormationWord82 = 0x82; // word, signed: below 0 for a company that is not active
constexpr DWORD kFormationByte93 = 0x93; // byte: not 0 while the company's members keep their action

// The map's byte grids of each tile's animation and height (by the tile's grid offset), and the exe's table of the
// grid offset of the next tile in each of the 8 directions (dwords, in .rdata).
constexpr DWORD kTileAnimGrid = 0xcb4b08;
constexpr DWORD kTileHeightGrid = 0x8e01fa;
constexpr DWORD kGridDirectionDelta = 0x5d9330;

// 0x4d94f0 (figure): one movement tick: the cross-country position moved one step by the direction +0x11 (0 .. 7);
// the height countdown +0x77 and the height +0x78 moved toward +0x79 (twice on tiles with bit 0x10000400). eax is
// figure * 0x184.
int __cdecl FigureAdvanceTick(int figure);
// 0x4d7580 (figure): after the figure entered a tile: whether it is on a road (+0x41) and its height animation
// (+0x77 .. +0x79; +0x1d, +0x40 and +0x65 on some paths), by the tile's terrain, animation and heights. eax is what the
// original leaves on each path.
int __cdecl FigureTileHeightUpdate(int figure);
// 0x4d60b0 (figure): the corpse's countdown +0x36: below 0 set to 0, raised by 1; at 0x80 held at 0x7f and the
// figure's state +0xe set to 2. eax is figure * 0x184.
int __cdecl FigureCorpseCountdown(int figure);
// 0x4b17f0 (figure): a company's member whose action is not 3 or 6, of a company whose byte +0x93 is 0, is set to
// action 3. eax is figure * 0x184.
int __cdecl FormationResetAction(int figure);
// 0x4e17a0 (figure): whether the figure is in an active company (al 1 or 0; the rest of eax is what the original
// leaves).
int __cdecl FigureInActiveFormation(int figure);
// 0x4cde80 (): whether the current figure (0xef57ec) has at least half its health and stands on its post; never for a
// god, a monster or a hero (kinds 0x43 .. 0x45) (al 1 or 0; the rest of eax is what the original leaves).
int __cdecl CurrentHealthyAtPost();
// 0x4cc5a0 (class): whether the class is 2, 6, 7, 8, 10, 12, 13 or 17 (al 1 or 0; above 18 the rest of eax is the
// argument's).
int __cdecl MovementClassInSet(int value);
// 0x4ad670 (good): the image group of a cart carrying the good (1 .. 21), 0x6698 for any other.
int __cdecl CartImageGroup(int good);

extern const core::reimpl::Replaced kFigureAdvanceTick;
extern const core::reimpl::Replaced kFigureTileHeightUpdate;
extern const core::reimpl::Replaced kFigureCorpseCountdown;
extern const core::reimpl::Replaced kFormationResetAction;
extern const core::reimpl::Replaced kFigureInActiveFormation;
extern const core::reimpl::Replaced kCurrentHealthyAtPost;
extern const core::reimpl::Replaced kMovementClassInSet;
extern const core::reimpl::Replaced kCartImageGroup;

} // namespace zeus::reimpl
