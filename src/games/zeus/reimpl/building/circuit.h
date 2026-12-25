// The ring of buildings of type 0xc7 of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the walk round it and
// the check of whether it can be used. Without the environment variables core/reimpl reads, none of this runs.
//
// Both are methods of one object of the game (0xff80d0): its byte +4 is 1 when the walk came back with a number of
// parts other than the one asked for, +5 is 1 when the ring can be used, +6 what the walk answered.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x56f180 (this): from the building [0xfe93c8], part by part over the building grid in the direction 0x56f0d0 gives,
// at most [0x91ebf8] + 1 steps. al 1 when it came back to the first one (+4: the parts are not [0x782f18]), else al 0
// (+4: 0). The rest of eax is the number of parts, or the last direction.
int __thiscall CircuitWalk(void *self);
// 0x56f270 (this): al 1 when the walk came back with the right number of parts, the first part has a road and its
// +0x74 divided by 100 reaches the number of the size's row (+0x10); +5 says the same. The signed byte 0xfe6a5c is
// kept between 0 and that number.
int __thiscall CircuitCheck(void *self);

extern const core::reimpl::Replaced kCircuitWalk;
extern const core::reimpl::Replaced kCircuitCheck;

} // namespace zeus::reimpl
