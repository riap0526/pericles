// The offline comparison's inputs for a sanctuary's priests sent out and arriving (figure/priest_errands;
// offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x4e97d0: a building; the sanctuary's parts, how many priests, workers and days, the free numbers.
void PriestSpawnSynthetic(core::reimpl::offline::Feed &f);
void PriestSpawnReal(core::reimpl::offline::Feed &f);
// 0x4e99f0: a figure; in the state 7 the animal it follows, in the state 8 the storage it is at.
void PriestCollectSynthetic(core::reimpl::offline::Feed &f);
void PriestCollectReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
