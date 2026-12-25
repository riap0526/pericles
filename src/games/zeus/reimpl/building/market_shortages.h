// What an agora is short of in Zeus.exe 2.1.4.0: three lists of goods its buyers may look for and the choice of the
// building to get the armament from, our own implementation (core/reimpl). Without the environment variables core/reimpl
// reads, none of this runs.
//
// All four take the agora's building number (not checked; 0 reads record 0) and its caller's tables by good: how many
// buildings offer the good, and the building chosen for it. The three lists are five dwords of the caller's, filled
// with -1 first.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x40d840 (building, offers, list): the slots of the city's foods and goods in play (the list at 0x10dfdac), the
// first five of them, whatever the agora holds. The original's second pass, meant for stocks below 600, finds every
// one listed already and adds nothing. eax: 5 when the list filled up, -1 without goods in play, else the number of
// entries of that list (0x10dfda8), its empty ones (0) counted too.
int __cdecl MarketMissingFoods(int building, const int *offers, int *list);
// 0x40dae0 (building, offers, list): of the slots 8, 11, 10 and 9, in this order, those on offer with no stock at all,
// then those on offer with a stock below 200 (400 for 11). eax: the offers, or the last answer of 0x40d820.
int __cdecl MarketMissingGoods(int building, const int *offers, int *list);
// 0x40dc50 (building, offers, list): the armament's slot (15; 19 for an agora on the maps where 0x4200f0 says so) when
// it is on offer and the stock is below 300. eax: 140 * building + slot, or the answer of 0x40d820.
int __cdecl MarketMissingArmament(int building, const int *offers, int *list);
// 0x40e210 (building, offers, sources): the building to get that slot's good from, the slot kept in the agora's +0xae;
// 0 (nothing written) when it is not on offer or the stock is 300 or more.
int __cdecl MarketArmamentSource(int building, const int *offers, const int *sources);

extern const core::reimpl::Replaced kMarketMissingFoods;
extern const core::reimpl::Replaced kMarketMissingGoods;
extern const core::reimpl::Replaced kMarketMissingArmament;
extern const core::reimpl::Replaced kMarketArmamentSource;

} // namespace zeus::reimpl
