// The offline comparison's inputs for the turn of the random numbers (city/random_draw; offline_inputs.cpp has the
// table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x4488c0: nothing; the place in the list and the two registers.
void RandomNextSynthetic(core::reimpl::offline::Feed &f);
void RandomNextReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
