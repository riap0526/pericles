// The city's stocks of Zeus.exe 2.1.4.0: the three ledgers of the storage buildings and the city's food, our own
// implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x488c30: clears 23 goods of the three ledgers, then for every storage building finds whether a road is by it
// (+0x44: 0 none, 1 at its size, 2 at the size of 3 or 4 tiles), hands that on to each of its spaces (the chain at
// +0x3a) and adds the spaces' goods through city_stock_add. The chain is followed until a number is 0 or below: a
// chain that comes back on itself never ends, as in the original. eax: the storage records' number the walk stopped at.
int __cdecl StoragesAccessTotals();
// 0x48b0d0: the city's eight foods in its granaries with a road (0xfeb08c), their sum (0xfe93c4), the people who need
// food (0xfeaffc) and how many months it lasts (0xfe9570). eax: the dword at 0x902c0c.
int __cdecl FoodTotalsRefresh();

extern const core::reimpl::Replaced kStoragesAccessTotals;
extern const core::reimpl::Replaced kFoodTotalsRefresh;

} // namespace zeus::reimpl
