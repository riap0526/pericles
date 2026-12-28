// What an agora's vendor takes at the building it was sent to, in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from the disassembly (0x4ce1d0, 0x4ce590,
// 0x4ce5e0, 0x4ce850, 0x4cf950, 0x4cfac0, 0x4cfc20).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), a jump table one for each of its different targets, reads and writes have the original's width, order
// and number (what a vendor has is read again after the carriers were made), and eax is returned whole. ecx, edx and
// the flags are not reproduced. The city's table of the goods it does not move stays where it is and is read at the
// good's own address, -1 included (core/hook/site.h AtFixed); so is what a caller's pointer names.
//
// The good of a stock slot comes from the tables at 0x4ce95c, 0x4cfa6c, 0x4cfbc4 and 0x4cfd24 (20 entries each, the
// same in the four): each has 15 targets.
#include "games/zeus/reimpl/figure/vendor_takes.h"

#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/figure/vendor_carriers.h"
#include "games/zeus/reimpl/storage_goods.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Function;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;
using core::site::Function;

const core::site::Site kVendorChainEndSite{"vendor_chain_end", 0x4ce740,
                                           {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}};
const core::site::Site kVendorLoadsOfArmamentSite{"vendor_loads_of_armament", 0x4ceb40,
                                                  {0x8b, 0x4c, 0x24, 0x0c, 0x8b, 0x54, 0x24, 0x18}};
const core::site::Site kVendorLoadsFromFoodStorageSite{"vendor_loads_from_food_storage", 0x4ced40,
                                                       {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x10}};

namespace {

using namespace records;

using OneFn = int(__cdecl *)(int);
using SixFn = int(__cdecl *)(int, int, int, int, int, int);

constexpr u32 kTurnOf = 0xef57ec;    // dword: the figure whose turn it is
constexpr u32 kGoodStays = 0xfe94e0; // dword a good: not 0 while the city does not move it
constexpr u32 kGranaryKind = 0x39;
constexpr s32 kFoodCarried = 0x320;

bool Stays(s32 good) { return FixedDword(kGoodStays + U(good) * 4u) != 0; }

// The vendor's dword of a slot: what it buys for (+0x9c), what it has (+0xc4).
u32 SlotAt(s32 figure, int which, u32 field) { return FigureAt(figure) + U(which) * 4u + field; }

// What was taken, 100 a load, is added to what the vendor has now.
void Add(u32 at, s32 loads) { SetDword(at, Dword(at) + U(loads) * 100u); }

} // namespace

// 0x4ce1d0. Marks: 0, 1 it has 800 or more (0x4ce1f0).
int __cdecl VendorTakeFoodSlot(int vendor, int home, int source, int which)
{
    const u32 amountAt = FigureAt(vendor) + 0xc4; // 0x4ce1dc: the first one, before the slot is added
    if (S(Dword(amountAt)) >= kFoodCarried) { // 0x4ce1ea
        Branch(0);
        return vendor;
    }
    Branch(1);
    const s32 stockSlot = S(Dword(SlotAt(vendor, which, 0x9c))); // 0x4ce204
    return Function<SixFn>(kVendorTakeFood)(vendor, home, source, stockSlot, S(amountAt), which); // 0x4ce217
}

// 0x4ce590: no branch.
int __cdecl VendorTakeGoodsSlot(int vendor, int home, int source, int which)
{
    const s32 current = S(Dword(kTurnOf));
    const s32 amount = S(Dword(SlotAt(current, which, 0xc4))); // 0x4ce5aa
    const s32 stockSlot = S(Dword(SlotAt(current, which, 0x9c))); // 0x4ce5b0
    return Function<SixFn>(kVendorTakeGoods)(vendor, home, source, stockSlot, amount, which); // 0x4ce5c7
}

// 0x4ce5e0: the same code but for the function it hands on to.
int __cdecl VendorTakeArmamentSlot(int vendor, int home, int source, int which)
{
    const s32 current = S(Dword(kTurnOf));
    const s32 amount = S(Dword(SlotAt(current, which, 0xc4))); // 0x4ce5fa
    const s32 stockSlot = S(Dword(SlotAt(current, which, 0x9c))); // 0x4ce600
    return Function<SixFn>(kVendorTakeArmament)(vendor, home, source, stockSlot, amount, which); // 0x4ce617
}

// 0x4ce850. Marks: 0, 1 and 6 .. 20 the slot's good (0x4ce87b and its table); 2, 3 the city moves the good (0x4ce8f2);
// 4, 5 there is a load to take (0x4ce915).
int __cdecl VendorTakeArms(int vendor, int home, int source, int which)
{
    const u32 stockSlot = Dword(SlotAt(vendor, which, 0x9c)); // 0x4ce86c
    const u32 amount = Dword(SlotAt(vendor, which, 0xc4)); // 0x4ce872
    s32 good;
    if (stockSlot > 0x13u) { // 0x4ce87b: unsigned, so also below 0
        Branch(0);
        good = -1;
    }
    else {
        Branch(1);
        switch (stockSlot) { // the table at 0x4ce95c
        case 0:
            Branch(6);
            good = 7;
            break;
        case 1:
            Branch(7);
            good = 6;
            break;
        case 2:
            Branch(8);
            good = 5;
            break;
        case 3:
            Branch(9);
            good = 4;
            break;
        case 4:
            Branch(10);
            good = 3;
            break;
        case 5:
            Branch(11);
            good = 1;
            break;
        case 6:
            Branch(12);
            good = 2;
            break;
        case 7:
            Branch(13);
            good = 8;
            break;
        case 8:
            Branch(14);
            good = 0x15;
            break;
        case 9:
            Branch(15);
            good = 0x14;
            break;
        case 0xa:
            Branch(16);
            good = 0xe;
            break;
        case 0xb:
            Branch(17);
            good = 0x12;
            break;
        case 0xf:
            Branch(18);
            good = 0xf;
            break;
        case 0x13:
            Branch(19);
            good = 0x16;
            break;
        default: // 0xc .. 0xe, 0x10 .. 0x12
            Branch(20);
            good = -1;
            break;
        }
    }
    if (Stays(good)) { // 0x4ce8e9
        Branch(3);
        return 0;
    }
    Branch(2);
    const s32 loads =
        Function<SixFn>(kVendorLoadsFromCounters)(good, vendor, home, source, S(amount), S(stockSlot)); // 0x4ce909
    if (loads <= 0) { // 0x4ce913
        Branch(5);
        return 0;
    }
    Branch(4);
    const s32 before = Function<OneFn>(kVendorChainEndSite)(vendor); // 0x4ce91f
    Function<SixFn>(kVendorCreateArmsCarriers)(good, loads, vendor, home, source, before); // 0x4ce932
    Add(SlotAt(vendor, which, 0xc4), loads); // 0x4ce940, 0x4ce94d
    return 1;
}

// 0x4cf950. Marks: 0, 1 and 8 .. 22 the slot's good (0x4cf95b and its table); 2, 3 the city moves the good (0x4cf9d2);
// 4, 5 the source is no granary (0x4cf9f9); 6, 7 there is a load to take (0x4cfa2c).
int __cdecl VendorTakeFood(int vendor, int home, int source, int stockSlot, int amountAt, int)
{
    s32 good;
    if (U(stockSlot) > 0x13u) { // 0x4cf95b: unsigned, so also below 0
        Branch(0);
        good = -1;
    }
    else {
        Branch(1);
        switch (stockSlot) { // the table at 0x4cfa6c
        case 0:
            Branch(8);
            good = 7;
            break;
        case 1:
            Branch(9);
            good = 6;
            break;
        case 2:
            Branch(10);
            good = 5;
            break;
        case 3:
            Branch(11);
            good = 4;
            break;
        case 4:
            Branch(12);
            good = 3;
            break;
        case 5:
            Branch(13);
            good = 1;
            break;
        case 6:
            Branch(14);
            good = 2;
            break;
        case 7:
            Branch(15);
            good = 8;
            break;
        case 8:
            Branch(16);
            good = 0x15;
            break;
        case 9:
            Branch(17);
            good = 0x14;
            break;
        case 0xa:
            Branch(18);
            good = 0xe;
            break;
        case 0xb:
            Branch(19);
            good = 0x12;
            break;
        case 0xf:
            Branch(20);
            good = 0xf;
            break;
        case 0x13:
            Branch(21);
            good = 0x16;
            break;
        default: // 0xc .. 0xe, 0x10 .. 0x12
            Branch(22);
            good = -1;
            break;
        }
    }
    if (Stays(good)) { // 0x4cf9c9
        Branch(3);
        return 0;
    }
    Branch(2);
    s32 loads;
    if (Word(BuildingAt(source) + 0x10) != kGranaryKind) { // 0x4cf9f0
        Branch(4);
        const s32 amount = S(FixedDword(U(amountAt))); // 0x4cfa11
        loads = Function<SixFn>(kVendorLoadsFromFoodStorageSite)(vendor, good, home, source, amount,
                                                                 stockSlot); // 0x4cfa20
    }
    else {
        Branch(5);
        const s32 amount = S(FixedDword(U(amountAt))); // 0x4cf9fb
        loads = Function<SixFn>(kVendorLoadsFromGranary)(vendor, good, home, source, amount, stockSlot); // 0x4cfa0a
    }
    if (loads <= 0) { // 0x4cfa2a
        Branch(7);
        return 0;
    }
    Branch(6);
    const s32 before = Function<OneFn>(kVendorChainEndSite)(vendor); // 0x4cfa36
    Function<SixFn>(kVendorCreateFoodCarriers)(good, loads, vendor, home, source, before); // 0x4cfa49
    SetFixedDword(U(amountAt), FixedDword(U(amountAt)) + U(loads) * 100u); // 0x4cfa57, 0x4cfa60
    return 1;
}

// 0x4cfac0. Marks: 0, 1 and 6 .. 20 the slot's good (0x4cfacb and its table); 2, 3 the city moves the good (0x4cfb42);
// 4, 5 there is a load to take (0x4cfb6d).
int __cdecl VendorTakeGoods(int vendor, int home, int source, int stockSlot, int amount, int which)
{
    s32 good;
    if (U(stockSlot) > 0x13u) { // 0x4cfacb: unsigned, so also below 0
        Branch(0);
        good = -1;
    }
    else {
        Branch(1);
        switch (stockSlot) { // the table at 0x4cfbc4
        case 0:
            Branch(6);
            good = 7;
            break;
        case 1:
            Branch(7);
            good = 6;
            break;
        case 2:
            Branch(8);
            good = 5;
            break;
        case 3:
            Branch(9);
            good = 4;
            break;
        case 4:
            Branch(10);
            good = 3;
            break;
        case 5:
            Branch(11);
            good = 1;
            break;
        case 6:
            Branch(12);
            good = 2;
            break;
        case 7:
            Branch(13);
            good = 8;
            break;
        case 8:
            Branch(14);
            good = 0x15;
            break;
        case 9:
            Branch(15);
            good = 0x14;
            break;
        case 0xa:
            Branch(16);
            good = 0xe;
            break;
        case 0xb:
            Branch(17);
            good = 0x12;
            break;
        case 0xf:
            Branch(18);
            good = 0xf;
            break;
        case 0x13:
            Branch(19);
            good = 0x16;
            break;
        default: // 0xc .. 0xe, 0x10 .. 0x12
            Branch(20);
            good = -1;
            break;
        }
    }
    if (Stays(good)) { // 0x4cfb39
        Branch(3);
        return 0;
    }
    Branch(2);
    const s32 loads =
        Function<SixFn>(kVendorLoadsFromStorage)(good, vendor, home, source, amount, stockSlot); // 0x4cfb61
    if (loads <= 0) { // 0x4cfb6b
        Branch(5);
        return 0;
    }
    Branch(4);
    const s32 before = Function<OneFn>(kVendorChainEndSite)(vendor); // 0x4cfb77
    Function<SixFn>(kVendorCreateGoodsCarriers)(good, loads, vendor, home, source, before); // 0x4cfb86
    Add(SlotAt(vendor, which, 0xc4), loads); // 0x4cfba2, 0x4cfbb7
    return 1;
}

// 0x4cfc20: the same code but for two of the functions it calls. Marks: 0, 1 and 6 .. 20 the slot's good (0x4cfc2b and
// its table); 2, 3 the city moves the good (0x4cfca2); 4, 5 there is a load to take (0x4cfccd).
int __cdecl VendorTakeArmament(int vendor, int home, int source, int stockSlot, int amount, int which)
{
    s32 good;
    if (U(stockSlot) > 0x13u) { // 0x4cfc2b: unsigned, so also below 0
        Branch(0);
        good = -1;
    }
    else {
        Branch(1);
        switch (stockSlot) { // the table at 0x4cfd24
        case 0:
            Branch(6);
            good = 7;
            break;
        case 1:
            Branch(7);
            good = 6;
            break;
        case 2:
            Branch(8);
            good = 5;
            break;
        case 3:
            Branch(9);
            good = 4;
            break;
        case 4:
            Branch(10);
            good = 3;
            break;
        case 5:
            Branch(11);
            good = 1;
            break;
        case 6:
            Branch(12);
            good = 2;
            break;
        case 7:
            Branch(13);
            good = 8;
            break;
        case 8:
            Branch(14);
            good = 0x15;
            break;
        case 9:
            Branch(15);
            good = 0x14;
            break;
        case 0xa:
            Branch(16);
            good = 0xe;
            break;
        case 0xb:
            Branch(17);
            good = 0x12;
            break;
        case 0xf:
            Branch(18);
            good = 0xf;
            break;
        case 0x13:
            Branch(19);
            good = 0x16;
            break;
        default: // 0xc .. 0xe, 0x10 .. 0x12
            Branch(20);
            good = -1;
            break;
        }
    }
    if (Stays(good)) { // 0x4cfc99
        Branch(3);
        return 0;
    }
    Branch(2);
    const s32 loads =
        Function<SixFn>(kVendorLoadsOfArmamentSite)(good, vendor, home, source, amount, stockSlot); // 0x4cfcc1
    if (loads <= 0) { // 0x4cfccb
        Branch(5);
        return 0;
    }
    Branch(4);
    const s32 before = Function<OneFn>(kVendorChainEndSite)(vendor); // 0x4cfcd7
    Function<SixFn>(kVendorCreateArmamentCarriers)(good, loads, vendor, home, source, before); // 0x4cfce6
    Add(SlotAt(vendor, which, 0xc4), loads); // 0x4cfd02, 0x4cfd17
    return 1;
}

namespace {

// What the vendor has lies in the figures' records, which every one of these declares whole.
const Region kArmsWrites[] = {ZEUS_VENDOR_ARMS_WRITES};
const Region kGoodsWrites[] = {ZEUS_VENDOR_GOODS_WRITES};
const Region kArmamentWrites[] = {ZEUS_VENDOR_ARMAMENT_WRITES};
// The dword at kStorageGoodToGet is written by none of these: it stands in the registration of 0x4ceeb0, which needs
// to declare something.
const Region kFoodWrites[] = {ZEUS_VENDOR_FOOD_WRITES, {kStorageGoodToGet, 4}};

const Callee kFoodSlotCallees[] = {Ours(kVendorTakeFood)};
const Callee kGoodsSlotCallees[] = {Ours(kVendorTakeGoods)};
const Callee kArmamentSlotCallees[] = {Ours(kVendorTakeArmament)};
const Callee kArmsCallees[] = {Ours(kVendorLoadsFromCounters), Twice(kVendorChainEndSite),
                               Ours(kVendorCreateArmsCarriers)};
const Callee kFoodCallees[] = {Twice(kVendorLoadsFromFoodStorageSite), Ours(kVendorLoadsFromGranary),
                               Twice(kVendorChainEndSite), Ours(kVendorCreateFoodCarriers)};
const Callee kGoodsCallees[] = {Ours(kVendorLoadsFromStorage), Twice(kVendorChainEndSite),
                                Ours(kVendorCreateGoodsCarriers)};
const Callee kArmamentCallees[] = {Twice(kVendorLoadsOfArmamentSite), Twice(kVendorChainEndSite),
                                   Ours(kVendorCreateArmamentCarriers)};

} // namespace

const Replaced kVendorTakeFoodSlot{"vendor_food_slot", 0x4ce1d0, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                   Cdecl(4), Stateful(&VendorTakeFoodSlot, kFoodWrites), Calls(kFoodSlotCallees),
                                   Branches(2)};
const Replaced kVendorTakeGoodsSlot{"vendor_goods_slot", 0x4ce590, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8b, 0x4c, 0x24},
                                    Cdecl(4), Stateful(&VendorTakeGoodsSlot, kGoodsWrites), Calls(kGoodsSlotCallees),
                                    Branches(0)};
const Replaced kVendorTakeArmamentSlot{"vendor_arm_slot", 0x4ce5e0, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8b, 0x4c, 0x24},
                                       Cdecl(4), Stateful(&VendorTakeArmamentSlot, kArmamentWrites),
                                       Calls(kArmamentSlotCallees), Branches(0)};
const Replaced kVendorTakeArms{"vendor_arms_take", 0x4ce850, {0x8b, 0x4c, 0x24, 0x10, 0x53, 0x55, 0x8b, 0x6c},
                               Cdecl(4), Stateful(&VendorTakeArms, kArmsWrites), Calls(kArmsCallees), Branches(21)};
const Replaced kVendorTakeFood{"vendor_food_take", 0x4cf950, {0x8b, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x83},
                               Cdecl(6), Stateful(&VendorTakeFood, kFoodWrites), Calls(kFoodCallees), Branches(23)};
const Replaced kVendorTakeGoods{"vendor_goods_take", 0x4cfac0, {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x83},
                                Cdecl(6), Stateful(&VendorTakeGoods, kGoodsWrites), Calls(kGoodsCallees), Branches(21)};
const Replaced kVendorTakeArmament{"vendor_arm_take", 0x4cfc20, {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x83},
                                   Cdecl(6), Stateful(&VendorTakeArmament, kArmamentWrites), Calls(kArmamentCallees),
                                   Branches(21)};

} // namespace zeus::reimpl
