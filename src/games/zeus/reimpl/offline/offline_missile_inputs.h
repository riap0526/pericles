// The offline comparison's inputs for the missiles, the carts and what is thrown at a building
// (figure/missiles_and_trains; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x4d9d70: a figure, its square, the target's square, the missile's kind; what the present figure is.
void MissileLaunchSynthetic(core::reimpl::offline::Feed &f);
void MissileLaunchReal(core::reimpl::offline::Feed &f);
// 0x4adf30: a state; the present figure's load and kind of load, the science 0, the free numbers.
void CartTrainSynthetic(core::reimpl::offline::Feed &f);
void CartTrainReal(core::reimpl::offline::Feed &f);
// 0x4127e0: a figure, a building; how many effects there are.
void EffectAtBuildingSynthetic(core::reimpl::offline::Feed &f);
void EffectAtBuildingReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
