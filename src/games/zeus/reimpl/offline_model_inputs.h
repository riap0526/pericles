// The offline comparison's inputs for games/zeus/reimpl/building/model_queries and event/god_sanctuary (offline_inputs.cpp
// has the table that names them). None of these functions writes anything, so every input is in the domain.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum ModelInput {
    kModelLookup,  // this the models' manager, a building type
    kModelMethod,  // this a model object, whose building the generator sets up (with its part and layout)
    kModelWorkers, // the same, and a number
    kModelFarm,    // a building type, this not read
    kModelGod,     // this a god's record
};

void ModelSynthetic(core::reimpl::offline::Feed &f, ModelInput which);
void ModelReal(core::reimpl::offline::Feed &f, ModelInput which);
template <ModelInput W> void ModelSyntheticOf(core::reimpl::offline::Feed &f)
{
    ModelSynthetic(f, W);
}
template <ModelInput W> void ModelRealOf(core::reimpl::offline::Feed &f)
{
    ModelReal(f, W);
}

} // namespace zeus::reimpl::offline
