// Five counts of Zeus.exe 2.1.4.0 over the figures and the companies, our own implementation (core/reimpl): the
// leader at the end of a figure's chain, three counts of the figures by kind, the companies' strength totals and the
// first target near a figure. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4c3600: from figure n follow +0x68 for kinds 4, 9, 0x24, at most 8 steps; writes the number of steps to *out.
int __cdecl FigureChainLeader(int figure, int out);
// 0x4f7b20: counts the living figures of a kind (and sub-kind unless -1) not at action 4 into *outCount, those with
// +0x92 at 100 into *outHundred. ecx is set by some callers and never read.
int __thiscall FigureCountType(void *unused, int kind, int sub, int outHundred, int outCount);
// 0x4f7ba0: counts the living figures of kinds 0x32, 0x31 and 0x4c not at action 4 into three counters, and writes the
// last figure number found of each kind.
int __stdcall FigureCountThree(int outA, int outB, int outC, int lastA, int lastB, int lastC);
// 0x568540: totals of the companies' and the figures' strength weighted into three numbers. ecx is set by its callers
// and never read.
int __thiscall MilitaryTotals(void *unused, int out0, int out1, int out2);
// 0x56a9f0: the first figure of a kind to attack on the figure's tile or the tiles around it (*out1) and the first
// other kind of figure of the ring tiles (*out2). ecx is set by its callers and never read.
int __thiscall FigureRingTarget(void *unused, int figure, int out1, int out2);

extern const core::reimpl::Replaced kFigureChainLeader;
extern const core::reimpl::Replaced kFigureCountType;
extern const core::reimpl::Replaced kFigureCountThree;
extern const core::reimpl::Replaced kMilitaryTotals;
extern const core::reimpl::Replaced kFigureRingTarget;

} // namespace zeus::reimpl
