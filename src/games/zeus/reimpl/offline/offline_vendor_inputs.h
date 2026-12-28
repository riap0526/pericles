// The offline comparison's inputs for what an agora's vendor takes at a building and for the carriers that bring it
// (figure/vendor_takes, figure/vendor_carriers; offline_inputs.cpp has the table that names them).
#pragma once

#include "core/reimpl/offline/offline.h"

namespace zeus::reimpl::offline {

// What a function is given.
enum VendorCartInput {
    kVendorCartFoodSlot,     // 0x4ce1d0: a vendor, its home, the source, one of its five slots
    kVendorCartGoodsSlot,    // 0x4ce590: the same; and the figure whose turn it is, often another one
    kVendorCartArmamentSlot, // 0x4ce5e0: the same
    kVendorCartArmsTake,     // 0x4ce850: a vendor, its home, the source, one of its five slots
    kVendorCartFoodTake,     // 0x4cf950: the stock slot and the address of the vendor's amount besides
    kVendorCartGoodsTake,    // 0x4cfac0: the stock slot and an amount besides
    kVendorCartArmamentTake, // 0x4cfc20: the same
    kVendorCartArmsMake,     // 0x4ce630: a good, the loads, a vendor, its home, the source, the figure to follow
    kVendorCartGoodsMake,    // 0x4cf020: the same
    kVendorCartArmamentMake, // 0x4cf300: the same
    kVendorCartFoodMake,     // 0x4cf570: the same
};

void VendorCartSynthetic(core::reimpl::offline::Feed &f, VendorCartInput which);
void VendorCartReal(core::reimpl::offline::Feed &f, VendorCartInput which);
template <VendorCartInput W> void VendorCartSyntheticOf(core::reimpl::offline::Feed &f)
{
    VendorCartSynthetic(f, W);
}
template <VendorCartInput W> void VendorCartRealOf(core::reimpl::offline::Feed &f)
{
    VendorCartReal(f, W);
}

} // namespace zeus::reimpl::offline
