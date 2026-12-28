// The offline comparison's inputs for the herds and for the step over all companies (figure/herds; offline_inputs.cpp
// has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// 0x4df570: no argument; the companies that are herds, the ground around them, the two kinds, the free numbers.
void HerdSpawnSynthetic(core::reimpl::offline::Feed &f);
void HerdSpawnReal(core::reimpl::offline::Feed &f);
// 0x4ddd30: which half; companies of every sort with their soldiers, an attacker's event, the herds as above.
void FormationUpdateSynthetic(core::reimpl::offline::Feed &f);
void FormationUpdateReal(core::reimpl::offline::Feed &f);
// Whether a state is one 0x4ddd30 is called in (core/reimpl/offline EndsDomain): the attackers' searches begin on the map.
bool FormationUpdateStateInDomain(core::reimpl::offline::Feed &f, const core::reimpl::offline::Input &in);
// 0x4f8e30: no argument; the animals of the three kinds, their buildings' counts, the free numbers.
void HerdAnimalsSynthetic(core::reimpl::offline::Feed &f);
void HerdAnimalsReal(core::reimpl::offline::Feed &f);

} // namespace zeus::reimpl::offline
