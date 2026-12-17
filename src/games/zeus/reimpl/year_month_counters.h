// Four of the month's and the year's jobs of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the month's
// city values moved to last month's, the overall rating, and the population of the houses (counted, or counted at
// the year's request). The other month and year moves (the wages, the year's sums, the population history, the
// months left to govern) are matched functions: matched/. Without the environment variables core/reimpl reads, none
// of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x462110: five of the month's city values moved to last month's and set to 0, five more copied from elsewhere
// (0x91eacc .. 0x91ead8 and 0x782a9c). eax is 0.
int __cdecl MonthStatsRollover();
// 0x432810 (unused): the lowest rating and the count below it (0x432850, 0x4328d0, both replaced functions of this
// build), their sum kept in 0xfead2c clamped to 0 .. 100. eax is the sum before the clamp. Its one argument (the
// year's end or not) is never read.
int __cdecl RatingOverallUpdate(int unused);
// 0x487110: the people (+0x1c) of every building 1 .. [0x91ebf8] whose state is not 0, 2, 5 or 6 and whose +5 is not
// 0, added up (32 bits, wrapping).
int __cdecl HousesPopulationSum();
// 0x566d30: 0xfe916c set to 1, then the sum above (the original jumps to it).
int __cdecl PopulationRequestYearly();

extern const core::reimpl::Replaced kMonthStatsRollover;
extern const core::reimpl::Replaced kRatingOverallUpdate;
extern const core::reimpl::Replaced kHousesPopulationSum;
extern const core::reimpl::Replaced kPopulationRequestYearly;

} // namespace zeus::reimpl
