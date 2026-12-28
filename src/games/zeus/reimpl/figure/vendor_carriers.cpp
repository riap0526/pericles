// The carriers that walk behind an agora's vendor in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from the disassembly (0x4ce630, 0x4cf020,
// 0x4cf300, 0x4cf570).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), a jump table one for each of its different targets, reads and writes have the original's width, order
// and number, and eax is returned whole. ecx, edx and the flags are not reproduced.
//
// The stock slot a good is kept in comes from the tables at 0x4cf218, 0x4cf518 and 0x4cf8f8 (22 entries each, from the
// good 1 on, the same in the three): each has 15 targets.
#include "games/zeus/reimpl/figure/vendor_carriers.h"

#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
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

namespace {

using namespace records;

using RemoveFn = int(__cdecl *)(int building, int good, int loads);
using ReleaseFn = int(__cdecl *)(int building);

constexpr int kCarrier = 0x2f;
constexpr s32 kGranary = 0x39;

// A carrier where the vendor stands now: its two words are read again for each.
s32 MakeRowFirst(u32 vendor, int direction)
{
    const s32 y = SignedWord(vendor + 0x16);
    const s32 x = SignedWord(vendor + 0x14);
    return Function<FigureCreateFn>(kFigureCreateSite)(1, kCarrier, x, y, direction, 1);
}
s32 MakeColumnFirst(u32 vendor, int direction)
{
    const s32 x = SignedWord(vendor + 0x14);
    const s32 y = SignedWord(vendor + 0x16);
    return Function<FigureCreateFn>(kFigureCreateSite)(1, kCarrier, x, y, direction, 1);
}

// What each new carrier gets, in this order: the figure it follows, the slot it shows, the vendor's building.
void Put(s32 made, s32 follows, s32 slot, u32 vendor)
{
    const u32 at = FigureAt(made);
    SetWord(at + 0x68, U(follows));
    SetByte(at + 0x7a, U(slot));
    SetWord(at + 0x5a, Word(vendor + 0x5a));
}

} // namespace

// 0x4ce630. The number of loads is doubled and halved again in 32 bits. Marks: 0, 1 no load (0x4ce647); 2, 3 the
// first of a pair not made (0x4ce69b); 4, 5 the second not made (0x4ce6e8); 6, 7 another load, the last (0x4ce725).
int __cdecl VendorCreateArmsCarriers(int, int loads, int vendor, int, int source, int before)
{
    const u32 twice = U(loads) + U(loads); // 0x4ce63d
    if (S(twice) <= 0) {                   // 0x4ce647
        Branch(0);
        return 1;
    }
    Branch(1);
    const u32 at = FigureAt(vendor);
    const u32 from = BuildingAt(source);
    s32 last = before;
    for (u32 left = (twice + 1u) >> 1;;) { // 0x4ce669, 0x4ce675
        const s32 first = MakeColumnFirst(at, 8); // 0x4ce691
        if (first == 0) {                         // 0x4ce69b
            Branch(2);
        }
        else {
            Branch(3);
            Put(first, last, 0xf, at); // 0x4ce6a8 .. 0x4ce6bd
        }
        last = first;                              // 0x4ce6cb
        const s32 second = MakeColumnFirst(at, 8); // 0x4ce6de
        if (second == 0) {                         // 0x4ce6e8
            Branch(4);
        }
        else {
            Branch(5);
            Put(second, last, 0x13, at); // 0x4ce6f5 .. 0x4ce70a
        }
        last = second;                                 // 0x4ce67e
        SetWord(from + 0xdc, Word(from + 0xdc) - 100u); // 0x4ce716
        SetWord(from + 0x74, Word(from + 0x74) - 100u); // 0x4ce71d
        --left;
        if (left != 0) { // 0x4ce725
            Branch(6);
            continue;
        }
        Branch(7);
        return 1;
    }
}

// 0x4cf020. A carrier that was not made is the figure 0, which the next one follows.
// Marks: 0, 1 and 16 .. 30 the good's slot (0x4cf02e and its table); the four carriers not made, made: 2, 3
// (0x4cf0e4), 6, 7 (0x4cf13e), 10, 11 (0x4cf193), 14, 15 (0x4cf1e4); no more loads, more: 4, 5 (0x4cf114), 8, 9
// (0x4cf169), 12, 13 (0x4cf1be).
int __cdecl VendorCreateGoodsCarriers(int good, int loads, int vendor, int, int source, int before)
{
    s32 slot;
    if (U(good) - 1u > 0x15u) { // 0x4cf02e: unsigned, so also 0 and below
        Branch(0);
        slot = -1;
    }
    else {
        Branch(1);
        switch (good) { // the table at 0x4cf218
        case 7:
            Branch(16);
            slot = 0;
            break;
        case 6:
            Branch(17);
            slot = 1;
            break;
        case 5:
            Branch(18);
            slot = 2;
            break;
        case 4:
            Branch(19);
            slot = 3;
            break;
        case 3:
            Branch(20);
            slot = 4;
            break;
        case 1:
            Branch(21);
            slot = 5;
            break;
        case 2:
            Branch(22);
            slot = 6;
            break;
        case 8:
            Branch(23);
            slot = 7;
            break;
        case 0x15:
            Branch(24);
            slot = 8;
            break;
        case 0x14:
            Branch(25);
            slot = 9;
            break;
        case 0xe:
            Branch(26);
            slot = 0xa;
            break;
        case 0x12:
            Branch(27);
            slot = 0xb;
            break;
        case 0xf:
            Branch(28);
            slot = 0xf;
            break;
        case 0x16:
            Branch(29);
            slot = 0x13;
            break;
        default: // 9 .. 0xd, 0x10, 0x11, 0x13
            Branch(30);
            slot = -1;
            break;
        }
    }
    Function<RemoveFn>(kStorageRemoveGoods)(source, good, S(U(loads) * 100u)); // 0x4cf0ae
    const u32 at = FigureAt(vendor);
    const s32 first = MakeRowFirst(at, 0); // 0x4cf0da
    if (first == 0) { // 0x4cf0e4
        Branch(2);
    }
    else {
        Branch(3);
        Put(first, before, slot, at);
    }
    if (loads <= 1) { // 0x4cf114
        Branch(4);
        return 1;
    }
    Branch(5);
    const s32 second = MakeColumnFirst(at, 0); // 0x4cf134
    if (second == 0) { // 0x4cf13e
        Branch(6);
    }
    else {
        Branch(7);
        Put(second, first, slot, at);
    }
    if (loads <= 2) { // 0x4cf169
        Branch(8);
        return 1;
    }
    Branch(9);
    const s32 third = MakeColumnFirst(at, 0); // 0x4cf189
    if (third == 0) { // 0x4cf193
        Branch(10);
    }
    else {
        Branch(11);
        Put(third, second, slot, at);
    }
    if (loads <= 3) { // 0x4cf1be
        Branch(12);
        return 1;
    }
    Branch(13);
    const s32 fourth = MakeColumnFirst(at, 0); // 0x4cf1da
    if (fourth == 0) { // 0x4cf1e4
        Branch(14);
    }
    else {
        Branch(15);
        Put(fourth, third, slot, at);
    }
    return 1;
}

// 0x4cf300. The first carrier gets the direction 8, the others 0. Marks: 0, 1 and 16 .. 30 the good's slot (0x4cf30c
// and its table); the four carriers not made, made: 2, 3 (0x4cf3aa), 6, 7 (0x4cf415), 10, 11 (0x4cf47b), 14, 15
// (0x4cf4d9); no more loads, more: 4, 5 (0x4cf3e9), 8, 9 (0x4cf44f), 12, 13 (0x4cf4b5).
int __cdecl VendorCreateArmamentCarriers(int good, int loads, int vendor, int, int source, int before)
{
    s32 slot;
    if (U(good) - 1u > 0x15u) { // 0x4cf30c: unsigned, so also 0 and below
        Branch(0);
        slot = -1;
    }
    else {
        Branch(1);
        switch (good) { // the table at 0x4cf518
        case 7:
            Branch(16);
            slot = 0;
            break;
        case 6:
            Branch(17);
            slot = 1;
            break;
        case 5:
            Branch(18);
            slot = 2;
            break;
        case 4:
            Branch(19);
            slot = 3;
            break;
        case 3:
            Branch(20);
            slot = 4;
            break;
        case 1:
            Branch(21);
            slot = 5;
            break;
        case 2:
            Branch(22);
            slot = 6;
            break;
        case 8:
            Branch(23);
            slot = 7;
            break;
        case 0x15:
            Branch(24);
            slot = 8;
            break;
        case 0x14:
            Branch(25);
            slot = 9;
            break;
        case 0xe:
            Branch(26);
            slot = 0xa;
            break;
        case 0x12:
            Branch(27);
            slot = 0xb;
            break;
        case 0xf:
            Branch(28);
            slot = 0xf;
            break;
        case 0x16:
            Branch(29);
            slot = 0x13;
            break;
        default: // 9 .. 0xd, 0x10, 0x11, 0x13
            Branch(30);
            slot = -1;
            break;
        }
    }
    const u32 at = FigureAt(vendor);
    const s32 first = MakeRowFirst(at, 8); // 0x4cf39e
    if (first == 0) { // 0x4cf3aa
        Branch(2);
    }
    else {
        Branch(3);
        Put(first, before, slot, at);
        Function<ReleaseFn>(kVendorReleaseCarrier)(source); // 0x4cf3dc
    }
    if (loads <= 1) { // 0x4cf3e9
        Branch(4);
        return 1;
    }
    Branch(5);
    const s32 second = MakeRowFirst(at, 0); // 0x4cf409
    if (second == 0) { // 0x4cf415
        Branch(6);
    }
    else {
        Branch(7);
        Put(second, first, slot, at);
        Function<ReleaseFn>(kVendorReleaseCarrier)(source); // 0x4cf442
    }
    if (loads <= 2) { // 0x4cf44f
        Branch(8);
        return 1;
    }
    Branch(9);
    const s32 third = MakeRowFirst(at, 0); // 0x4cf46f
    if (third == 0) { // 0x4cf47b
        Branch(10);
    }
    else {
        Branch(11);
        Put(third, second, slot, at);
        Function<ReleaseFn>(kVendorReleaseCarrier)(source); // 0x4cf4a8
    }
    if (loads <= 3) { // 0x4cf4b5
        Branch(12);
        return 1;
    }
    Branch(13);
    const s32 fourth = MakeRowFirst(at, 0); // 0x4cf4cf
    if (fourth == 0) { // 0x4cf4d9
        Branch(14);
    }
    else {
        Branch(15);
        Put(fourth, third, slot, at);
        Function<ReleaseFn>(kVendorReleaseCarrier)(source); // 0x4cf506
    }
    return 1;
}

// 0x4cf570. Marks: 0, 1 and 34 .. 48 the good's slot (0x4cf57e and its table); 2, 3 the source is no granary
// (0x4cf60c); the eight carriers not made, made: 4, 5 (0x4cf65a), 8, 9 (0x4cf6b8), 12, 13 (0x4cf711), 16, 17
// (0x4cf76a), 20, 21 (0x4cf7c3), 24, 25 (0x4cf81c), 28, 29 (0x4cf875), 32, 33 (0x4cf8c6); no more loads, more: 6, 7
// (0x4cf68e), 10, 11 (0x4cf6e7), 14, 15 (0x4cf740), 18, 19 (0x4cf799), 22, 23 (0x4cf7f2), 26, 27 (0x4cf84b), 30, 31
// (0x4cf8a0).
int __cdecl VendorCreateFoodCarriers(int good, int loads, int vendor, int, int source, int before)
{
    s32 slot;
    if (U(good) - 1u > 0x15u) { // 0x4cf57e: unsigned, so also 0 and below
        Branch(0);
        slot = -1;
    }
    else {
        Branch(1);
        switch (good) { // the table at 0x4cf8f8
        case 7:
            Branch(34);
            slot = 0;
            break;
        case 6:
            Branch(35);
            slot = 1;
            break;
        case 5:
            Branch(36);
            slot = 2;
            break;
        case 4:
            Branch(37);
            slot = 3;
            break;
        case 3:
            Branch(38);
            slot = 4;
            break;
        case 1:
            Branch(39);
            slot = 5;
            break;
        case 2:
            Branch(40);
            slot = 6;
            break;
        case 8:
            Branch(41);
            slot = 7;
            break;
        case 0x15:
            Branch(42);
            slot = 8;
            break;
        case 0x14:
            Branch(43);
            slot = 9;
            break;
        case 0xe:
            Branch(44);
            slot = 0xa;
            break;
        case 0x12:
            Branch(45);
            slot = 0xb;
            break;
        case 0xf:
            Branch(46);
            slot = 0xf;
            break;
        case 0x16:
            Branch(47);
            slot = 0x13;
            break;
        default: // 9 .. 0xd, 0x10, 0x11, 0x13
            Branch(48);
            slot = -1;
            break;
        }
    }
    const s32 amount = S(U(loads) * 100u);
    if (Word(BuildingAt(source) + 0x10) != kGranary) { // 0x4cf5fd
        Branch(2);
        Function<RemoveFn>(kStorageRemoveGoods)(source, good, amount); // 0x4cf621
    }
    else {
        Branch(3);
        Function<RemoveFn>(kStorageReturnToPool)(source, good, amount); // 0x4cf614
    }
    const u32 at = FigureAt(vendor);
    const s32 first = MakeRowFirst(at, 0); // 0x4cf650
    if (first == 0) { // 0x4cf65a
        Branch(4);
        return 1;
    }
    Branch(5);
    Put(first, before, slot, at);
    if (loads <= 1) { // 0x4cf68e
        Branch(6);
        return 1;
    }
    Branch(7);
    const s32 second = MakeColumnFirst(at, 0); // 0x4cf6ae
    if (second == 0) { // 0x4cf6b8
        Branch(8);
        return 1;
    }
    Branch(9);
    Put(second, first, slot, at);
    if (loads <= 2) { // 0x4cf6e7
        Branch(10);
        return 1;
    }
    Branch(11);
    const s32 third = MakeColumnFirst(at, 0); // 0x4cf707
    if (third == 0) { // 0x4cf711
        Branch(12);
        return 1;
    }
    Branch(13);
    Put(third, second, slot, at);
    if (loads <= 3) { // 0x4cf740
        Branch(14);
        return 1;
    }
    Branch(15);
    const s32 fourth = MakeColumnFirst(at, 0); // 0x4cf760
    if (fourth == 0) { // 0x4cf76a
        Branch(16);
        return 1;
    }
    Branch(17);
    Put(fourth, third, slot, at);
    if (loads <= 4) { // 0x4cf799
        Branch(18);
        return 1;
    }
    Branch(19);
    const s32 fifth = MakeColumnFirst(at, 0); // 0x4cf7b9
    if (fifth == 0) { // 0x4cf7c3
        Branch(20);
        return 1;
    }
    Branch(21);
    Put(fifth, fourth, slot, at);
    if (loads <= 5) { // 0x4cf7f2
        Branch(22);
        return 1;
    }
    Branch(23);
    const s32 sixth = MakeColumnFirst(at, 0); // 0x4cf812
    if (sixth == 0) { // 0x4cf81c
        Branch(24);
        return 1;
    }
    Branch(25);
    Put(sixth, fifth, slot, at);
    if (loads <= 6) { // 0x4cf84b
        Branch(26);
        return 1;
    }
    Branch(27);
    const s32 seventh = MakeColumnFirst(at, 0); // 0x4cf86b
    if (seventh == 0) { // 0x4cf875
        Branch(28);
        return 1;
    }
    Branch(29);
    Put(seventh, sixth, slot, at);
    if (loads <= 7) { // 0x4cf8a0
        Branch(30);
        return 1;
    }
    Branch(31);
    const s32 eighth = MakeColumnFirst(at, 0); // 0x4cf8bc
    if (eighth == 0) { // 0x4cf8c6
        Branch(32);
        return 1;
    }
    Branch(33);
    Put(eighth, seventh, slot, at);
    return 1;
}

namespace {

const Region kArmsWrites[] = {ZEUS_VENDOR_ARMS_WRITES};
const Region kGoodsWrites[] = {ZEUS_VENDOR_GOODS_WRITES};
const Region kArmamentWrites[] = {ZEUS_VENDOR_ARMAMENT_WRITES};
const Region kFoodWrites[] = {ZEUS_VENDOR_FOOD_WRITES};

const Callee kArmsCallees[] = {Twice(kFigureCreateSite)};
const Callee kGoodsCallees[] = {Ours(kStorageRemoveGoods), Twice(kFigureCreateSite)};
const Callee kArmamentCallees[] = {Twice(kFigureCreateSite), Ours(kVendorReleaseCarrier)};
const Callee kFoodCallees[] = {Ours(kStorageReturnToPool), Ours(kStorageRemoveGoods), Twice(kFigureCreateSite)};

} // namespace

const Replaced kVendorCreateArmsCarriers{"vendor_arms_make", 0x4ce630, {0x8b, 0x54, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04},
                                         Cdecl(6), Stateful(&VendorCreateArmsCarriers, kArmsWrites),
                                         Calls(kArmsCallees), Branches(8)};
const Replaced kVendorCreateGoodsCarriers{"vendor_goods_make", 0x4cf020,
                                          {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, Cdecl(6),
                                          Stateful(&VendorCreateGoodsCarriers, kGoodsWrites), Calls(kGoodsCallees),
                                          Branches(31)};
const Replaced kVendorCreateArmamentCarriers{"vendor_arm_make", 0x4cf300,
                                             {0x8b, 0x44, 0x24, 0x04, 0x53, 0x48, 0x55, 0x56}, Cdecl(6),
                                             Stateful(&VendorCreateArmamentCarriers, kArmamentWrites),
                                             Calls(kArmamentCallees), Branches(31)};
const Replaced kVendorCreateFoodCarriers{"vendor_food_make", 0x4cf570,
                                         {0x8b, 0x54, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, Cdecl(6),
                                         Stateful(&VendorCreateFoodCarriers, kFoodWrites), Calls(kFoodCallees),
                                         Branches(49)};

} // namespace zeus::reimpl
