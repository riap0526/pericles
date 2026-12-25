// The daily look at the armies' morale of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4ddf20, no arguments: for each army 1 .. 99 in use with +0x69 and +0x94 0 (one with +0x42 not 0 only when its byte
// +3 is 0 and its word +0x82 below 0): a morale (+0x2c) of 20 or less for the first time (+0x66 and +0x73 both 0) moves
// the morale of its own side by -3 and of the other by 3 (0x4de0e0, 0x4de120); then, with the morale read again, +0x73
// goes up by 1 at 10 or less, +0x66 at 20 or less. eax is what the last army left there; without an army in use, the
// caller's.
int __cdecl ArmiesMoraleDay();

extern const core::reimpl::Replaced kArmiesMoraleDay;

// Still the original's, both (amount): the morale of every army in use with +0x69 and +0x94 0 and +0x42 not 0
// (0x4de0e0) or 0 (0x4de120), moved by the amount and kept in 0 .. 100 (through 0x4de080).
extern const core::site::Site kArmiesMoraleAddWithSite;
extern const core::site::Site kArmiesMoraleAddWithoutSite;

} // namespace zeus::reimpl
