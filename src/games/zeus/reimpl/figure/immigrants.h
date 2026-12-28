// The people who move to the city of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x412dc0 (x, y, flag, value): the ox cart behind a family of immigrants (the effect 0x12), its +0x178 1 when the
// flag's low byte is 0 (the caller leaves other bits in the rest), its +0x17a the value's low word. The address of the
// cart's record, where it is now, or 0.
int __cdecl ImmigrantCartCreate(int x, int y, int flag, int value);
// 0x486c50 (building, people): a family (a figure of the kind 1) at the city's entry point on its way to the house,
// with its cart. people: only its low byte. What the cart's function gave, or 0 without a family.
int __cdecl ImmigrantFamilyCreate(int building, int people);
// 0x486860 (people): sends them to the houses of the list, in three rounds: the empty ones, those with room for eight
// or more (both at most four a house) and those with any room (as many as there is room for). eax: the people sent
// since the total (0xfe9178) was last cleared.
int __cdecl HousesSendImmigrants(int people);

extern const core::reimpl::Replaced kImmigrantCartCreate;
extern const core::reimpl::Replaced kImmigrantFamilyCreate;
extern const core::reimpl::Replaced kHousesSendImmigrants;

} // namespace zeus::reimpl
