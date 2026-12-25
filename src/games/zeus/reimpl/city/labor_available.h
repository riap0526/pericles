// How many people can work, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl). Without the environment
// variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4865a0, no arguments: 0xfe9580, the people who can work: a share of the common houses' people (by the difficulty,
// the wages and the city's popularity) less 6 for each soldier of the kind 0xb in an army whose +3 is 0 (called up);
// then what the buildings of the types 0x88 and 0x84 need is taken off, each getting its own at +0x40. eax is the
// highest building number.
int __cdecl LaborAvailableRecalc();

extern const core::reimpl::Replaced kLaborAvailableRecalc;

// Still the original's, no arguments: the place of the wage nearest to the present one among the wages of 0xfe6928. Its
// caller sets ecx, which it never reads.
extern const core::site::Site kWageLevelNearestSite; // 0x569610

} // namespace zeus::reimpl
