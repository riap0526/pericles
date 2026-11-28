// The inputs of the offline comparison for Zeus.exe 2.1.4.0 (core/reimpl/offline): for each registration, the states
// and arguments that reach every branch mark of ours, and which of them lie in the domain its declared memory was
// worked out for.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

extern const core::reimpl::offline::Inputs kInputs[];
extern const int kInputCount;

} // namespace zeus::reimpl::offline
