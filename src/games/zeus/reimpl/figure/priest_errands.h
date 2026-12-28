// A sanctuary's priests of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) sent out and arriving where their errand takes
// them, our own implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
//
// What a priest does before (choosing the errand) and after (queuing for the altar) is in figure/priest_altar.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4e97d0 (building, a sanctuary's main part): a priest (a figure of the kind 0x41) comes out at its entrance when the
// countdown +0x32 is below 20, the altar is free, there are fewer priests than the sanctuary may have (1 .. 3) and its
// workers are there. al: 1 when it had a priest already or got one.
int __cdecl SanctuarySpawnPriest(int building);

// 0x4e99f0 (figure, a priest): in the state 7 it follows the animal it has claimed until it stands on its tile, in the
// state 8 it takes 400 of one good from the storage it has reached, which a figure of the kind 4 then carries behind
// it; an errand that has come to nothing puts it back into the state 6. al is always 0.
int __cdecl PriestCollectOffering(int figure);

extern const core::reimpl::Replaced kSanctuarySpawnPriest;
extern const core::reimpl::Replaced kPriestCollectOffering;

// 0x4e9e50 (building, a storage; where the good's number goes): takes 400 of the goods 1 .. 8 out of it. al: whether it
// got all 400 (a part of them may be gone also when not). It never reads what the pointer leads to.
extern const core::site::Site kStorageTake400Site;

} // namespace zeus::reimpl
