// The offline comparison's inputs for the parts of the monuments (building/monument_parts) and the soldiers the houses
// raise (city/soldiers_count); offline_inputs.cpp has the table that names them.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum MonumentInput {
    kMonumentTick,     // 0x534f60: this the models' manager; the monuments and the lifts of the ones that have them
    kMonumentModel,    // 0x542610: a building, this not read; its type's layout
    kMonumentEntrance, // 0x4ea3f0: a building; the same
    kMonumentAltar,    // 0x4ea450: a building and two buffers; the same, and the building 0
    kMonumentSoldiers, // 0x567910: this the city; the houses, the level table and the palace
};

void MonumentSynthetic(core::reimpl::offline::Feed &f, MonumentInput which);
void MonumentReal(core::reimpl::offline::Feed &f, MonumentInput which);
template <MonumentInput W> void MonumentSyntheticOf(core::reimpl::offline::Feed &f)
{
    MonumentSynthetic(f, W);
}
template <MonumentInput W> void MonumentRealOf(core::reimpl::offline::Feed &f)
{
    MonumentReal(f, W);
}

} // namespace zeus::reimpl::offline
