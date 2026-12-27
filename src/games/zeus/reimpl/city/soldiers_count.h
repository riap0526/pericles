// How many companies of soldiers the houses of a city of Zeus.exe 2.1.4.0 can raise, our own implementation
// (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x567910 (this the city object 0xfe6a58): the men the houses can send, a share of each one's people by its level, in
// three groups (+0x49cc .. +0x49d4): from the types 4 .. 8 (and any past 0xe or below 2), from 0xc and 0xd as far as
// their arms (+0x6a) go, and from 0xe also as far as +0x72 goes (the rest of its men join the second group). The first
// group is then counted in sixths. The companies are the eighths of each, a part of one as a whole one (+0x49f4 ..
// +0x49fc), 20 in all once +0x49e4 is 20 or more, the last group first. All six are 0 when the city has no palace
// (+0x4486 is 0), from the fifth time on, or when 0x4a3d40 finds none of its parts. eax: 0.
int __thiscall CitySoldiersCount(void *self);

extern const core::reimpl::Replaced kCitySoldiersCount;

// 0x4a3d40: the first of the palace's parts (0xfe91e8 on) that will do, its tile left in 0xf13944 and 0xf13940; not 0
// when there is one. A road beside it is asked for only of some models of part.
extern const core::site::Site kPalaceRoadTileSite;

} // namespace zeus::reimpl
