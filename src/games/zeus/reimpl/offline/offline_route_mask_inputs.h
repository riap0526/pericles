// The offline comparison's inputs for who can walk on each tile of the map (map/route_mask; offline_inputs.cpp has the
// table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x5876f0 (x1, y1, x2, y2, a number nothing reads): the ground, the buildings, the monuments' models, the tiles'
// small objects and the images' groups.
void RouteMaskSynthetic(core::reimpl::offline::Feed &f);
void RouteMaskReal(core::reimpl::offline::Feed &f);
// 0x587b30: the same for the whole map.
void RouteMaskAllSynthetic(core::reimpl::offline::Feed &f);
void RouteMaskAllReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
