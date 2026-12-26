// What a company's men are told: the companies' countdowns, the soldiers a god turns back, and a small number of a
// figure, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the environment variables core/reimpl
// reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4df410: the companies 1 to 20: their countdowns, and the new action of the eight men each has.
int __cdecl CompaniesTimersUpdate();

// 0x4ef770 (figure): a god in person: some have their own followers let go (0x4ef0f0); for two others the living
// soldiers of the companies of one kind turn back. this is not read; the callees get it.
int __thiscall GodTurnSoldiersBack(void *self, int figure);

// 0x569e10 (figure, place, amount): one of the four 4-bit numbers of the figure's +0x5c raised or lowered, kept
// between 0 and 15. this is not read.
int __thiscall FigureNibbleAdd(void *self, int figure, int place, int amount);

extern const core::reimpl::Replaced kCompaniesTimersUpdate, kGodTurnSoldiersBack, kFigureNibbleAdd;

// 0x4ef0f0 (figure), __thiscall, this not read: the followers of a figure (+0x5c, one after the other) let go.
extern const core::site::Site kGodFollowersReleaseSite;

} // namespace zeus::reimpl
