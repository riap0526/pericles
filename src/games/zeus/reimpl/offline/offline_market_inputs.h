// The offline comparison's inputs for where an agora's buyers go (building/market_supply; offline_inputs.cpp has the
// table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x40ead0: a shop, its agora, the storages and the makers of armament around it, the ways and the distances.
void MarketSupplySynthetic(core::reimpl::offline::Feed &f);
void MarketSupplyReal(core::reimpl::offline::Feed &f);
// 0x40ace0: a building and the chain up to its first part.
void AgoraMainSynthetic(core::reimpl::offline::Feed &f);
void AgoraMainReal(core::reimpl::offline::Feed &f);

// The caller's byte (0x40ead0's fourth argument): mostly 0, as every caller hands it in, else the distances are there.
void MarketFloodedFill(core::reimpl::offline::Feed &f, DWORD address, DWORD size);

} // namespace zeus::reimpl::offline
