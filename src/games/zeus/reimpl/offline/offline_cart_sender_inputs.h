// The offline comparison's inputs for the two buildings that send somebody out for goods or with them
// (figure/cart_senders; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x4f70b0: a building; its good, its blessing, the good's totals, the free numbers.
void CorralCartSynthetic(core::reimpl::offline::Feed &f);
void CorralCartReal(core::reimpl::offline::Feed &f);
// 0x495b20: a building; its workers, its count of days, its buyer, its stock, the buildings that have the good and the
// ways to them, the city's stock of it, the free numbers.
void ChariotBuyerSynthetic(core::reimpl::offline::Feed &f);
void ChariotBuyerReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
