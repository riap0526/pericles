// The herds of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): the wild ones that grow back, with the step over
// all companies that ends in it, and the pastures' animals, our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4df570: the companies 1 .. 99 that are herds (+0x69: 1 wolves, any other number boars) and have fewer animals than
// their most: every 27th call one more near the herd's place, when a free place is found in 16 tries. eax is what the
// last step left, 1 in the editor.
int __cdecl FormationHerdSpawn();
// 0x4ddd30 (half): one of the two steps a day over all companies, 0 the first and 1 the second. eax: 0x4df570's.
int __cdecl FormationUpdateAll(int half);
// 0x4f8e30: the sheep, the goats and the cattle, each kind on its own: one more in 1 of 100 calls while there are two
// or more and fewer than eight a building, one sent away when there are more than that. ecx is set by the caller and
// never read. eax is what the last step left.
int __thiscall HerdAnimalsBreedAndCull(void *unused);

extern const core::reimpl::Replaced kFormationHerdSpawn;
extern const core::reimpl::Replaced kFormationUpdateAll;
extern const core::reimpl::Replaced kHerdAnimalsBreedAndCull;

} // namespace zeus::reimpl
