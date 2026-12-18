// Six jobs of Zeus.exe 2.1.4.0 over the companies and the figures, our own implementation (core/reimpl): the legions'
// counts and positions, the soldiers' damage, the companies' size and facing, a figure's mark taken off the others,
// and a scratch table of the figures cleared. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4ddd70: the companies 1 .. 20 counted by type (11, 12, 13) into the city's block, and each one's position taken
// from its first living member; then the companies 31 .. 34 with +0x82 below 0 added to 0xfe6a74.
int __cdecl FormationLegionTotals();
// 0x4ddee0: +0x98 of every living soldier (type 11 .. 13) at rest (action 6) lowered by 1 when not 0.
int __cdecl LegionDamageDecrease();
// 0x4de770: +0x29 of every company in use with +0x42 not 0 set to 8.
int __cdecl LegionMaxFiguresSet();
// 0x4de830: the facing (+0x6b) of every company in use, from its countdown, its first member or its layout and the
// way it moved; the position kept in +0x6c, +0x6e.
int __cdecl FormationUpdateDirections();
// 0x4f8300: +0x138 of every living figure of the kind that targets the figure given set to 0 where it is that
// figure. ecx is set by its callers and never read.
int __thiscall FigureUnlinkTarget(void *unused, int figure);
// 0x4f52d0: the 50 records of 20 bytes from 0xef8220 and the two dwords before them set to 0.
int __cdecl FigureScratchClear();

extern const core::reimpl::Replaced kFormationLegionTotals;
extern const core::reimpl::Replaced kLegionDamageDecrease;
extern const core::reimpl::Replaced kLegionMaxFiguresSet;
extern const core::reimpl::Replaced kFormationUpdateDirections;
extern const core::reimpl::Replaced kFigureUnlinkTarget;
extern const core::reimpl::Replaced kFigureScratchClear;

} // namespace zeus::reimpl
