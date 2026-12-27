// The offline comparison's inputs for the way of an enemy army over the map (map/enemy_routes; offline_inputs.cpp has
// the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x502ee0 and 0x58bbe0 (x, y, x2, y2, building, limit): the enemies' grid, the last search's numbers and distances.
void EnemyFloodSynthetic(core::reimpl::offline::Feed &f);
void EnemyFloodReal(core::reimpl::offline::Feed &f);
// 0x502ba0 (x1, y1, x2, y2): the ground, the buildings and the monuments' models.
void EnemyGridSynthetic(core::reimpl::offline::Feed &f);
void EnemyGridReal(core::reimpl::offline::Feed &f);
// 0x502eb0 and 0x587b80: the same for the whole map.
void EnemyGridAllSynthetic(core::reimpl::offline::Feed &f);
void EnemyGridAllReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
