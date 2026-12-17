// Eleven of the day's, the month's and the year's jobs of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): the
// orchards' age and harvest season, the four sanctuaries test, a share of a cost, the city's unrest, a year's cycle
// test, a ratio test and the two values that go by a level. Without the environment variables core/reimpl reads, none
// of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4aa640 (this not read, passed on): for each building 1 .. [0x91ebf8] (read again after each) in state 1 that is an
// orchard tree (0x4a96e0), its age goes down (0x4aa690). eax is [0x91ebf8].
int __thiscall OrchardsAgeTick(void *self);
// 0x4aa690 (this not read; building): +0xb6 = bit 15 kept | max(low byte - 1, 0) (bits 8 .. 14 cleared). eax is the
// new low byte. The number is not checked.
int __thiscall OrchardAgeDecrement(void *self, int building);
// 0x4aa6d0 (this not read, passed on): buildings 1 .. [0x91ebf8] in state 1 of type 0x24 in month 2, 0xd9 in month
// 0 or 0x23 in month 11 have their harvest reset (0x4aa740). eax is [0x91ebf8].
int __thiscall OrchardsSeasonReset(void *self);
// 0x4aa740 (this not read; building): when +0xb6 has bit 15, it is cleared and +0x54 set to 0. eax is the number
// times 0x118.
int __thiscall OrchardHarvestReset(void *self, int building);
// 0x4e5f30: al = whether 4 or more of the 14 gods have a sanctuary above 0 (0x4e8bf0, still the original); the rest
// of eax is the last answer's.
int __cdecl GodsFourSanctuaries();
// 0x518fa0: the cost of building type 0x85 (0x433d50, still the original) times a count over another (0 when
// [0x782a9c] is 0).
int __cdecl Building85CostShare();
// 0x519910 (this not read): the houses' unrest counted (above 80, 71 .. 80, 51 .. 70), two levels written into
// 0xfeb520 and 0xfeb544. eax is the second.
int __thiscall CityUnrestLevel(void *self);
// 0x565a80 (this: 0xfe6908): al by the year's place in a four-year cycle and four sums of 0x7829bc .. 0x7829c8.
int __thiscall YearCycleCheck(void *self);
// 0x569310 (this: 0xfe6a58): al = 1 when a value is 0 or less or a ratio is below 50 %, else 0. Only al is compared
// (the rest of eax is the caller's on two paths).
int __thiscall CityRatioBelowHalf(void *self);
// 0x56fd30 (this: 0xff80d0): with this+5 set and [0x782f18] at 4 or more, the level's value (+0xc of a row of
// 0x6429e8) added to 0xfe968c and to the money.
int __thiscall TierMonthlyIncome(void *self);
// 0x56fdc0 (this: 0xff80d0): the same levels, +8 of the row added to 0xfe6a68.
int __thiscall TierPopularityAdjust(void *self);

extern const core::reimpl::Replaced kOrchardsAgeTick;
extern const core::reimpl::Replaced kOrchardAgeDecrement;
extern const core::reimpl::Replaced kOrchardsSeasonReset;
extern const core::reimpl::Replaced kOrchardHarvestReset;
extern const core::reimpl::Replaced kGodsFourSanctuaries;
extern const core::reimpl::Replaced kBuilding85CostShare;
extern const core::reimpl::Replaced kCityUnrestLevel;
extern const core::reimpl::Replaced kYearCycleCheck;
extern const core::reimpl::Replaced kCityRatioBelowHalf;
extern const core::reimpl::Replaced kTierMonthlyIncome;
extern const core::reimpl::Replaced kTierPopularityAdjust;

} // namespace zeus::reimpl
