// The city's monthly tax and its yearly income estimate in Zeus.exe 2.1.4.0: six functions, our own implementation
// (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
//
// The income table (0xf9fa58) has a row of 20 bytes for each good: +0 a count, +4 the income, +8 the income times
// (100 / 0x4e5ef0), +0xc the trade income times the same, +0x10 the trade income. 0x5194d0 clears its first 36 rows.
// The income of a field is added to the row its crop byte names, so the memory declared ends with the
// first two dwords of row 255.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x488250: counts the people of each house level, adds each visited house's tax to its record, and the month's tax,
// taken and missed, to the year's totals; the taken one to the treasury. eax: the share of the people whose tax was
// taken, in percent, or the count of taxed people of the levels from 9 on when the four counts add up to 0.
int __cdecl HouseTaxMonth();
// 0x518e40 (table, or 0): what the goods 1 .. 8 sold at the trade posts and piers bring in; also added to the table.
int __cdecl TradeIncomeEstimate(int table);
// 0x518ff0 (table, or 0): the city's income from every source, the trade included; each one also put in the table.
int __cdecl CityIncomeEstimate(int table);
// 0x5194d0: clears the income table and fills it; the income less 0x518fa0's cost, in percent of 0x4e5ef0.
int __cdecl IncomeRatioFull();
// 0x519550: the same without a table, in percent of 0x519520 (a quarter of the population).
int __cdecl IncomeRatioPeople();
// 0x519590 (the city object 0xfe6a58): both ratios put at +0x2c90 and +0x2c94. eax: the second one.
int __thiscall IncomeRatiosRefresh(void *self);

extern const core::reimpl::Replaced kHouseTaxMonth;
extern const core::reimpl::Replaced kTradeIncomeEstimate;
extern const core::reimpl::Replaced kCityIncomeEstimate;
extern const core::reimpl::Replaced kIncomeRatioFull;
extern const core::reimpl::Replaced kIncomeRatioPeople;
extern const core::reimpl::Replaced kIncomeRatiosRefresh;

} // namespace zeus::reimpl
