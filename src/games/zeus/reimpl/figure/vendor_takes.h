// What an agora's vendor (the figure of kind 37) takes at the building it was sent to, in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), our own implementation (core/reimpl): for one of
// its five slots, how many loads, the carriers that bring them (vendor_carriers.h) and what it then has. Without the
// environment variables core/reimpl reads, none of this runs.
//
// A vendor has five dwords from +0x9c on, the stock slot (0 .. 0x13, or -1) each of its slots buys for, and five from
// +0xc4 on, how much of it it has. home is the building it buys for, source the one it stands at.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// The four the vendor's arrival calls, one for each kind of goods: (vendor, home, source, slot of the vendor). All
// answer 1 when something was taken, else 0; 0x4ce1d0 answers the vendor's number when it has all it can carry.

// 0x4ce1d0: food, while it has less than 800. All food is counted in the first of its five dwords, whatever the slot.
int __cdecl VendorTakeFoodSlot(int vendor, int home, int source, int which);
// 0x4ce590, 0x4ce5e0: goods, armament. The slot and the amount are those of the figure whose turn it is ([0xef57ec]),
// but what is taken is added to the vendor's: the same figure in a game.
int __cdecl VendorTakeGoodsSlot(int vendor, int home, int source, int which);
int __cdecl VendorTakeArmamentSlot(int vendor, int home, int source, int which);
// 0x4ce850: arms.
int __cdecl VendorTakeArms(int vendor, int home, int source, int which);

// 0x4cf950 (vendor, home, source, stock slot, the address of the amount the vendor has, not read): food, out of a
// granary or a storage.
int __cdecl VendorTakeFood(int vendor, int home, int source, int stockSlot, int amountAt, int which);
// 0x4cfac0, 0x4cfc20 (vendor, home, source, stock slot, the amount the vendor has, slot of the vendor).
int __cdecl VendorTakeGoods(int vendor, int home, int source, int stockSlot, int amount, int which);
int __cdecl VendorTakeArmament(int vendor, int home, int source, int stockSlot, int amount, int which);

// Still the original's (called through their addresses).
// 0x4ce740 (figure): the figure's number. It never comes back when the figure follows another (+0x68 is not 0).
extern const core::site::Site kVendorChainEndSite;
// 0x4ceb40 (not read, not read, home, source, amount, stock slot): 0 .. 4 loads of armament; it counts the source's
// carriers into its +0xa8. For a racetrack of fewer than four parts it reads the address 0x10.
extern const core::site::Site kVendorLoadsOfArmamentSite;
// 0x4ced40 (not read, good, home, source, amount, stock slot): 0 .. 8 loads of food out of a storage.
extern const core::site::Site kVendorLoadsFromFoodStorageSite;

extern const core::reimpl::Replaced kVendorTakeFoodSlot;
extern const core::reimpl::Replaced kVendorTakeGoodsSlot;
extern const core::reimpl::Replaced kVendorTakeArmamentSlot;
extern const core::reimpl::Replaced kVendorTakeArms;
extern const core::reimpl::Replaced kVendorTakeFood;
extern const core::reimpl::Replaced kVendorTakeGoods;
extern const core::reimpl::Replaced kVendorTakeArmament;

} // namespace zeus::reimpl
