// Zeus's objects outside the image for the offline comparison (core/reimpl/offline, HeapObjects): the kinds of memory
// the game allocates while it runs that a function reaches through a pointer kept in the image, and which
// registrations are given them (none yet: a trial names a kind with --trial-objects).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

extern const core::reimpl::offline::HeapObjects kHeapObjects[];
extern const int kHeapObjectCount;
extern const core::reimpl::offline::HeapUse *const kHeapUses;
extern const int kHeapUseCount;

} // namespace zeus::reimpl::offline
