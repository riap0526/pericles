// The armies counted again from their figures, and their morale, of Zeus.exe 2.1.4.0, our own implementation
// (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4de210, no arguments: every army's figures (+0x28), their values added up (+0x4a, +0x4c) and their places (+8 ..),
// from the figures in use; the city's soldiers by kind and the armies of each side; the soldiers its better houses have
// given (building +0xe4); an invading army without figures is cleared, and its event's +0x32 when no other
// invading army has that event (the city's own do not count). eax is what the last loops leave there.
int __cdecl ArmiesRecount();

// 0x4ddff0 (army): the armies counted again, then a loss of morale that is larger the fewer figures the army has left
// (-30 with up to 3 .. -5 with 8 or more). Army 0: nothing, and eax is the caller's.
int __cdecl ArmyMoraleLossOnDeath(int army);

// 0x4de080 (army, amount): the amount added to the army's morale (+0x2c), kept in 0 .. 100, unless its +0x94 is not 0.
// eax is 156 times the army; army 0: nothing, and eax is the caller's.
int __cdecl ArmyMoraleAdd(int army, int amount);

extern const core::reimpl::Replaced kArmiesRecount, kArmyMoraleLossOnDeath, kArmyMoraleAdd;

// Still the original's (number): it returns 0 and does nothing else.
extern const core::site::Site kSoundStubSite; // 0x5a3d00

} // namespace zeus::reimpl
