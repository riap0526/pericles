// The offline comparison's inputs for who takes a good in the city (building/goods_receivers; offline_inputs.cpp has
// the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given; the state it looks at is made with it.
enum TakerInput {
    kTakerFind,     // 0x48aac0: a storage; its spaces, its workers, the buildings that work with goods
    kTakerAny,      // 0x5b4440: a good, an amount, an area and a building; those buildings and the storages
    kTakerWorkshop, // 0x5b4480: the same without the amount
    kTakerCanSend,  // 0x5b54d0: a storage and a good; all of it
    kTakerRoom,     // 0x488a60: a good; the storages, their settings and spaces
};

void TakerSynthetic(core::reimpl::offline::Feed &f, TakerInput which);
void TakerReal(core::reimpl::offline::Feed &f, TakerInput which);
template <TakerInput W> void TakerSyntheticOf(core::reimpl::offline::Feed &f)
{
    TakerSynthetic(f, W);
}
template <TakerInput W> void TakerRealOf(core::reimpl::offline::Feed &f)
{
    TakerReal(f, W);
}

} // namespace zeus::reimpl::offline
