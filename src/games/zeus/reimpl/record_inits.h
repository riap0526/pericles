// Three initializers of Zeus.exe 2.1.4.0 for records its callers hand in, our own implementation (core/reimpl): a
// target object's base, a queued record, an event's eight cleared fields. Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x42ee10: a queued record (16 bytes at this) set to the current year and month and its empty values.
int __thiscall QueuedRecordInit(void *record);

extern const core::reimpl::Replaced kQueuedRecordInit;

// 0x40bc20: the base of a target object (0x18 bytes at this): a vtable, a building number and a kind, then two values
// given or the building's fields.
int __thiscall GotoTargetCtor(void *self, int building, int kind, int x, int y);

extern const core::reimpl::Replaced kGotoTargetCtor;
// 0x467630: eight words of an event (+0x3a .. +0x4b, not +0x48) cleared.
int __thiscall EventClearFields(void *event);

extern const core::reimpl::Replaced kEventClearFields;

} // namespace zeus::reimpl
