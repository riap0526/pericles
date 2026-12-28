// The people who leave the houses of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): those without a place to live and those out for a
// walk, our own implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x487160 (x, y, people): people without a home (a figure of the kind 3) leave the city from there; the figure takes
// the number's low byte, the population loses all of it. eax: what 0x567600 left, or 0 when no figure could be made
// (the population then keeps them).
int __cdecl HomelessCreate(int x, int y, int people);
// 0x4871b0 (): out of every house of the list with room below 0 go as many as are too many. eax: the cursor.
int __cdecl HousesEvictOvercrowded();
// 0x5bfde0 (this only handed on): of the houses people live in, those well enough off (+0xf4) send one of four kinds of
// citizens for a walk now and then: one turn of the random numbers for each limit reached, 164 in 32,768 of them.
// eax: the number after the last building's; with the highest number (0x91ebf8) below 1, that number itself.
int __thiscall HousesSpawnRandomWalkers(void *self);

// 0x5bff90 (__thiscall, but this is not read; building, kind): a citizen of that kind on the road beside the house,
// starting to roam; none when the house has one (+0x2a).
extern const core::site::Site kHouseWalkerCreateSite;

extern const core::reimpl::Replaced kHomelessCreate;
extern const core::reimpl::Replaced kHousesEvictOvercrowded;
extern const core::reimpl::Replaced kHousesSpawnRandomWalkers;

} // namespace zeus::reimpl
