// The carriers that walk behind an agora's vendor (the figure of kind 37) with what it took, in Zeus.exe 2.1.4.0
// (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), our own implementation (core/reimpl).
// Without the environment variables core/reimpl reads, none of this runs.
//
// Each carrier is a figure of the kind 0x2f made where the vendor stands. Its +0x68 names the figure it follows, its
// +0x7a is the stock slot whose goods it shows, and its +0x5a is the vendor's own building.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// All four: (good, loads, vendor, home, source, before) -> 1. home is not read. before: the figure the first carrier
// follows, only its low word. In all but 0x4cf300 the goods leave the source for all the loads, however many carriers
// could be made.

// 0x4ce630: two carriers a load, one that shows the slot 0xf and one the slot 0x13; the source's counters +0xdc and
// +0x74 go down by 100 a load. The good is not used. It goes on after a figure that could not be made: the next one
// then follows the figure 0.
int __cdecl VendorCreateArmsCarriers(int good, int loads, int vendor, int home, int source, int before);
// 0x4cf020: the goods leave the storage; 1 .. 4 carriers, going on after a failure as above.
int __cdecl VendorCreateGoodsCarriers(int good, int loads, int vendor, int home, int source, int before);
// 0x4cf300: 1 .. 4 carriers, going on after a failure as above; each one made lets go one of the source's own carriers.
int __cdecl VendorCreateArmamentCarriers(int good, int loads, int vendor, int home, int source, int before);
// 0x4cf570: the food leaves the granary or the storage; 1 .. 8 carriers, and none after the first that failed.
int __cdecl VendorCreateFoodCarriers(int good, int loads, int vendor, int home, int source, int before);

extern const core::reimpl::Replaced kVendorCreateArmsCarriers;
extern const core::reimpl::Replaced kVendorCreateGoodsCarriers;
extern const core::reimpl::Replaced kVendorCreateArmamentCarriers;
extern const core::reimpl::Replaced kVendorCreateFoodCarriers;

// What the calls of each of them may write, for the functions that call them (vendor_takes.cpp).

// The source's two counters.
#define ZEUS_VENDOR_ARMS_WRITES                                                                                        \
    ZEUS_FIGURE_CREATE_WRITES, ::zeus::reimpl::records::BuildingField(0x74, 2),                                        \
        ::zeus::reimpl::records::BuildingField(0xdc, 2)
// Taking goods out of a storage (0x489cc0): the good and the loads of its spaces, the city's three ledgers of stocks,
// the images of the spaces' tiles.
#define ZEUS_VENDOR_LEDGER_WRITES                                                                                      \
    {::zeus::reimpl::kCityStockOther, ::zeus::reimpl::kCityStockGoods * 4},                                            \
        {::zeus::reimpl::kCityStockStorehouse, 2 * ::zeus::reimpl::kCityStockGoods * 4},                               \
        {::zeus::reimpl::kTileImageCache, ::zeus::reimpl::kTileImageCacheSize}
#define ZEUS_VENDOR_GOODS_WRITES                                                                                       \
    ZEUS_FIGURE_CREATE_WRITES, ::zeus::reimpl::records::BuildingField(0x12, 2),                                        \
        ::zeus::reimpl::records::BuildingField(0x3c, 2), ZEUS_VENDOR_LEDGER_WRITES
// Letting go a carrier of the source (0x4cf270): one of its six numbers, their count; and a figure's state.
#define ZEUS_VENDOR_ARMAMENT_WRITES                                                                                    \
    ZEUS_FIGURE_CREATE_WRITES, ::zeus::reimpl::records::BuildingField(0x56, 12),                                       \
        ::zeus::reimpl::records::BuildingField(0xa8, 1)
// A granary's food goes back to its pool (0x48b830): a word a good, whose number is not checked there: the whole
// building table, and the granaries' ledger of 256 goods from 0xfeb088.
#define ZEUS_VENDOR_FOOD_WRITES                                                                                        \
    ZEUS_FIGURE_CREATE_WRITES,                                                                                         \
        {::zeus::kBuildingTable.address, ::zeus::kBuildingTable.size * ::zeus::kBuildingTable.count},                  \
        {0xfeb088, 0x400}, ZEUS_VENDOR_LEDGER_WRITES

} // namespace zeus::reimpl
