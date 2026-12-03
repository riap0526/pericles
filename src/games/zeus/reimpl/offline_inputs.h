// The inputs of the offline comparison for Zeus.exe 2.1.4.0 (core/reimpl/offline): for each registration, the states
// and arguments that reach every branch mark of ours, and which of them lie in the domain its declared memory was
// worked out for.
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

extern const core::reimpl::offline::Inputs kInputs[];
extern const int kInputCount;
// The stack arguments of the callees that are still the original (their Site has no convention), so that the
// arguments each side calls them with are compared too.
extern const core::reimpl::offline::CalleeArgs kCalleeArgs[];
extern const int kCalleeArgCount;
// The dwords in which an Effect callee leaves the address of a local variable of its own, which counts as the same
// local in both sides although the number differs (core/reimpl/offline, StackAddress).
extern const core::reimpl::offline::StackAddress kStackAddresses[];
extern const int kStackAddressCount;

} // namespace zeus::reimpl::offline
