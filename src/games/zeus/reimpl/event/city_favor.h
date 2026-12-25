// The favor of the foreign cities of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the yearly step toward the
// middle, and what a ring of buildings of a given size adds or takes. Without the environment variables core/reimpl
// reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x477270, no arguments: each of the 22 foreign cities in use has its favor moved one step toward 50 (0x42d850). eax
// is the last one's; without a city in use, the caller's.
int __cdecl CitiesFavorDrift();
// 0x56fc60 (this: the ring's object, 0xff80d0): nothing when its byte +5 is 0. Else each foreign city in use gets the
// amount its state (0x42cf10) names in the row of the ring's size: +0 for the states 0, 1, 4, +4 for 2; for any other
// state, and without a row, the amount of the city before it (0 at first). eax is the last city's; without a city in
// use the size's number; with +5 of 0 the caller's with al 0.
int __thiscall TierCityFavor(void *self);

extern const core::reimpl::Replaced kCitiesFavorDrift;
extern const core::reimpl::Replaced kTierCityFavor;

} // namespace zeus::reimpl
