// The agora vendor's helpers of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump table has one mark for each
// of its distinct targets. The two loops (five and six rounds) test their count at the bottom and have no path that
// skips them, so they have no marks of their own besides those of their jumps.
//
// Every game variable is reached through At (core/hook/site.h). A record of a table that can move is counted from
// where the table is now (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits
// (a number outside an array reads or writes what the original reads or writes there; no range check is added). Each
// write has the original's width and order, reads and writes interleaved as there. eax is returned as the original
// leaves it, all 32 bits; ecx, edx and the flags are not reproduced (no call site reads them). The functions of the
// game that are still the original's are called through their addresses.
#include "games/zeus/reimpl/agora_vendor.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_queries.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// building * 0x118 as the original computes it (* 7, * 5, * 8), in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 35u * 8u;
}
u32 Field(u32 building, DWORD field)
{
    return Rec(building) + kBuildingTable + field;
}
// A word of a building's slots, the way the original addresses it: [(slot + building * 140) * 2 + 0x92e6ae].
u32 SlotWord(u32 building, u32 slot)
{
    return (slot + building * 35u * 4u) * 2u + kBuildingTable + kBuildingStock56;
}
// figure * 0x184 as the original computes it (* 3, * 32, + the number, * 4), in 32 bits.
u32 FigureField(u32 figure, DWORD field)
{
    return figure * 97u * 4u + kFigureTable + field;
}
// A signed division by 100: the original's multiplication by 0x51eb851f with the sign's correction gives C's quotient
// (rounded toward 0) for every 32-bit dividend.
constexpr s32 Hundredths(s32 v)
{
    return v / 100;
}

using RoadFn = int(__cdecl *)(int x, int y, int size);
using AmountFn = int(__cdecl *)(int building, int good);
using TotalFn = int(__cdecl *)(int building);

} // namespace

const core::site::Site kBuildingFoodTotalSite{"building_food_total_a", 0x40cac0,
                                              {0x51, 0x8b, 0x0d, 0xa8, 0xfd, 0x0d, 0x01, 0x53}};

// 0x4ce0e0 (figure, building). The figure's action, its building and +0x11 are written before the first question;
// the building's row and size are read between the second and the third of those writes, its column after.
int __cdecl VendorGoToStorage(int figure, int building)
{
    const RoadFn road = core::site::Function<RoadFn>(kRoadAccessSite);
    const u32 g = U(figure);
    const u32 b = U(building);
    SetByte(FigureField(g, kFigureRecAction), 6);                     // 0x4ce106
    SetWord(FigureField(g, kFigureRecBuilding5e), static_cast<u16>(b)); // 0x4ce10d
    const s32 y = SignedWord(Field(b, kBuildingY));                   // 0x4ce114
    const u32 size = Byte(Field(b, kBuildingByte3));                  // 0x4ce11b
    SetByte(FigureField(g, kFigureRecByte11), 0);                     // 0x4ce121
    const s32 x = SignedWord(Field(b, kBuildingX));                   // 0x4ce128
    if (road(x, y, S(size)) != 0) {                                   // 0x4ce132, 0x4ce13c
        Branch(0);
        const u16 destX = Word(kRoadAccessResult + 4);       // 0x4ce1a5: [0xf13944]
        const u16 destY = Word(kRoadAccessResult);           // 0x4ce1ab: [0xf13940]
        SetWord(FigureField(g, kFigureRecDestX), destX);     // 0x4ce1b2
        SetWord(FigureField(g, kFigureRecDestY), destY);     // 0x4ce1b9
        return 0;                                            // 0x4ce1c1
    }
    Branch(1);
    const s32 y2 = SignedWord(Field(b, kBuildingY)); // 0x4ce13e
    const s32 x2 = SignedWord(Field(b, kBuildingX)); // 0x4ce145
    if (road(x2, y2, 3) != 0) {                      // 0x4ce150, 0x4ce15a
        Branch(2);
        const u16 destX = Word(kRoadAccessResult + 4);   // 0x4ce184
        const u16 destY = Word(kRoadAccessResult);       // 0x4ce18b
        SetWord(FigureField(g, kFigureRecDestX), destX); // 0x4ce192
        SetWord(FigureField(g, kFigureRecDestY), destY); // 0x4ce199
        return 0;                                        // 0x4ce1a1
    }
    Branch(3);
    SetByte(FigureField(g, kFigureRecAction), 7);                              // 0x4ce15c
    SetWord(FigureField(g, kFigureRecDestX), Word(FigureField(g, kFigureRecX))); // 0x4ce163, 0x4ce16a
    SetWord(FigureField(g, kFigureRecDestY), Word(FigureField(g, kFigureRecY))); // 0x4ce171, 0x4ce178
    return 0;                                                                  // 0x4ce180
}

// 0x4ce260 (figure). eax counts the dwords looked at; only al is set at the end, and the count (0 .. 4 when found,
// 5 when not) has nothing above al.
int __cdecl VendorCarriesAnything(int figure)
{
    u32 at = FigureField(U(figure), kFigureRecCarried); // 0x4ce26e
    u32 eax = 0;                                         // 0x4ce264
    for (;;) {
        if (Dword(at) != 0) { // 0x4ce275, 0x4ce278
            Branch(0);
            return S((eax & ~0xffu) | 1u); // 0x4ce286
        }
        Branch(1);
        ++eax;               // 0x4ce27a
        at += 4u;            // 0x4ce27b
        if (S(eax) < 5) {    // 0x4ce281
            Branch(2);
            continue;
        }
        Branch(3);
        return S(eax & ~0xffu); // 0x4ce283
    }
}

// 0x4ce760 (unused, unused, building, other, carried, slot). The original's last step for a stock below 1 is
// "stock > 0", which is never true there (0x4ce831 gives 0); it is kept as written.
int __cdecl VendorLoadsFromCounters(int unused1, int unused2, int building, int other, int carried, int slot)
{
    (void)unused1;
    (void)unused2;
    const u32 stock = U(SignedWord(SlotWord(U(building), U(slot)))); // 0x4ce77c
    const u32 room = 400u - stock - U(carried);                      // 0x4ce777 .. 0x4ce78a
    if (S(room) <= 0) {                                              // 0x4ce78e
        Branch(0);
        return 0; // 0x4ce790
    }
    Branch(1);
    const s32 q = Hundredths(S(room)); // 0x4ce793 .. 0x4ce7a8
    s32 cap = 1;                       // 0x4ce7a0
    if (q < 1) {                       // 0x4ce7ad
        Branch(2);
    }
    else {
        Branch(3);
        cap = q; // 0x4ce7af
    }
    const u32 o = U(other);
    s32 s = Hundredths(SignedWord(Field(o, kBuildingCounterDc)));       // 0x4ce7ca .. 0x4ce7e9
    const s32 s74 = Hundredths(SignedWord(Field(o, kBuildingCounter74))); // 0x4ce7d3 .. 0x4ce7f5
    if (s < s74) {                                                      // 0x4ce7f9
        Branch(4);
    }
    else {
        Branch(5);
        s = s74; // 0x4ce7fb
    }
    s32 r;
    if (s >= 4) { // 0x4ce800
        Branch(7);
        r = 4; // 0x4ce802
    }
    else {
        Branch(6);
        if (s >= 3) { // 0x4ce80c
            Branch(9);
            r = 3; // 0x4ce80e
        }
        else {
            Branch(8);
            if (s >= 2) { // 0x4ce818
                Branch(11);
                r = 2; // 0x4ce81a
            }
            else {
                Branch(10);
                if (s >= 1) { // 0x4ce824
                    Branch(13);
                    r = 1; // 0x4ce826
                }
                else {
                    Branch(12);
                    r = s > 0 ? 1 : 0; // 0x4ce82d .. 0x4ce831
                }
            }
        }
    }
    if (r <= cap) { // 0x4ce837
        Branch(14);
    }
    else {
        Branch(15);
        r = cap; // 0x4ce839
    }
    return r <= 0 ? 0 : r; // 0x4ce83b .. 0x4ce844
}

// 0x4cec80 (good, unused, building, storage, carried, slot). The stock is building_storage_amount (storage, good),
// called after the room's cap is worked out; here a stock of 1 .. 99 gives 1 load.
int __cdecl VendorLoadsFromStorage(int good, int unused, int building, int storage, int carried, int slot)
{
    (void)unused;
    const u32 stock = U(SignedWord(SlotWord(U(building), U(slot)))); // 0x4cec9c
    const u32 room = 400u - stock - U(carried);                      // 0x4cec97 .. 0x4cecaa
    if (S(room) <= 0) {                                              // 0x4cecae
        Branch(0);
        return 0; // 0x4cecb0
    }
    Branch(1);
    const s32 q = Hundredths(S(room)); // 0x4cecb3 .. 0x4cecc8
    s32 cap = 1;                       // 0x4cecc0
    if (q < 1) {                       // 0x4ceccd
        Branch(2);
    }
    else {
        Branch(3);
        cap = q; // 0x4ceccf
    }
    const AmountFn amount = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
    const s32 n = amount(storage, good); // 0x4cecdb
    s32 r;
    if (n >= 400) { // 0x4cece8
        Branch(5);
        r = 4; // 0x4cecea
    }
    else {
        Branch(4);
        if (n >= 300) { // 0x4cecf6
            Branch(7);
            r = 3; // 0x4cecf8
        }
        else {
            Branch(6);
            if (n >= 200) { // 0x4ced04
                Branch(9);
                r = 2; // 0x4ced06
            }
            else {
                Branch(8);
                if (n >= 100) { // 0x4ced10
                    Branch(11);
                    r = 1; // 0x4ced12
                }
                else {
                    Branch(10);
                    r = n > 0 ? 1 : 0; // 0x4ced19 .. 0x4ced20
                }
            }
        }
    }
    if (r <= cap) { // 0x4ced24
        Branch(12);
    }
    else {
        Branch(13);
        r = cap; // 0x4ced26
    }
    return r <= 0 ? 0 : r; // 0x4ced28 .. 0x4ced31
}

namespace {

// 0x4cef3b .. 0x4cefb3: the loads of a granary's stock word, compared as a signed 16-bit number.
s32 GranaryLoads(s16 s)
{
    if (s >= 800) { // 0x4cef47
        Branch(9);
        return 8;
    }
    Branch(8);
    if (s >= 700) { // 0x4cef54
        Branch(11);
        return 7;
    }
    Branch(10);
    if (s >= 600) { // 0x4cef61
        Branch(13);
        return 6;
    }
    Branch(12);
    if (s >= 500) { // 0x4cef6e
        Branch(15);
        return 5;
    }
    Branch(14);
    if (s >= 400) { // 0x4cef7b
        Branch(17);
        return 4;
    }
    Branch(16);
    if (s >= 300) { // 0x4cef88
        Branch(19);
        return 3;
    }
    Branch(18);
    if (s >= 200) { // 0x4cef95
        Branch(21);
        return 2;
    }
    Branch(20);
    if (s >= 100) { // 0x4cefa2
        Branch(23);
        return 1;
    }
    Branch(22);
    return s > 0 ? 1 : 0; // 0x4cefab .. 0x4cefb3
}

} // namespace

// 0x4ceeb0 (unused, good, building, granary, carried, slot). The slot picks the room's formula through the table at
// 0x4cefc8 (20 entries: 0 .. 7 to 0x4ceec0, 8 .. 19 to 0x4ceeda); a slot past 19 (unsigned, so also below 0) goes to
// 0x4ceeda as well. The word the loads come from is read with the upper half of eax left from the address
// computation, but every outcome then sets all of eax.
int __cdecl VendorLoadsFromGranary(int unused, int good, int building, int granary, int carried, int slot)
{
    (void)unused;
    const u32 index = U(slot);
    bool food = false;
    if (index > 0x13u) { // 0x4ceeb7 (unsigned)
        Branch(0);
    }
    else {
        Branch(1);
        switch (index) { // 0x4ceeb9: the table at 0x4cefc8
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
            Branch(2);
            food = true; // 0x4ceec0
            break;
        default: // 8 .. 19
            Branch(3);
            break; // 0x4ceeda
        }
    }
    u32 room;
    if (food) {
        const TotalFn total = core::site::Function<TotalFn>(kBuildingFoodTotalSite);
        const u32 sum = U(total(building)); // 0x4ceec5
        room = 1100u - U(carried) - sum;    // 0x4ceeca .. 0x4cef00
    }
    else {
        const u32 stock = U(SignedWord(SlotWord(U(building), index))); // 0x4ceef2
        room = 800u - stock - U(carried);                              // 0x4ceeed .. 0x4cef00
    }
    if (S(room) <= 0) { // 0x4cef04
        Branch(4);
        return 0; // 0x4cef06
    }
    Branch(5);
    s32 cap = Hundredths(S(room)); // 0x4cef09 .. 0x4cef18
    if (cap >= 1) {                // 0x4cef1d
        Branch(6);
    }
    else {
        Branch(7);
        cap = 1; // 0x4cef1f
    }
    s32 r = GranaryLoads(static_cast<s16>(Word(SlotWord(U(granary), U(good))))); // 0x4cef24 .. 0x4cef3b
    if (r <= cap) {                                                                // 0x4cefb7
        Branch(24);
    }
    else {
        Branch(25);
        r = cap; // 0x4cefb9
    }
    return r <= 0 ? 0 : r; // 0x4cefbb .. 0x4cefc3
}

// 0x4cf270 (building). The six words from +0x56 are figure numbers here (sign-extended, not checked). eax holds 2
// through the loop; when a figure is let go it holds building * 35 (0x4cf2d4) before al is set to 1, so its upper 24
// bits are that product's.
int __cdecl VendorReleaseCarrier(int building)
{
    const u32 b = U(building);
    const u32 rec = Rec(b);                        // 0x4cf27f .. 0x4cf28b: edx
    u32 at = rec + kBuildingTable + kBuildingStock56;  // 0x4cf28e: ebx
    u32 slot = 0;                                  // 0x4cf278: esi
    for (;;) {
        const s32 id = SignedWord(at); // 0x4cf294
        if (id != 0) {                 // 0x4cf299
            Branch(1);
            if (Byte(FigureField(U(id), kFigureRecState)) != 2) { // 0x4cf2a3, 0x4cf2aa
                Branch(3);
                SetByte(FigureField(U(id), kFigureRecState), 2);         // 0x4cf2c3
                SetWord(SlotWord(b, slot), 0);                           // 0x4cf2dd
                const u8 count = Byte(rec + kBuildingTable + kBuildingCarrierCount); // 0x4cf2e7
                // 0x4cf2ed, 0x4cf2ef
                SetByte(rec + kBuildingTable + kBuildingCarrierCount, static_cast<u8>(count - 1u));
                return S(((b * 35u) & ~0xffu) | 1u); // 0x4cf2d4, 0x4cf2f5
            }
            Branch(2);
        }
        else {
            Branch(0);
        }
        ++slot;            // 0x4cf2ac
        at += 2u;          // 0x4cf2ad
        if (S(slot) < 6) { // 0x4cf2b2
            Branch(4);
            continue;
        }
        Branch(5);
        return 0; // 0x4cf2b7: 2 with al cleared
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// A field of every figure.
constexpr Region EveryFigure(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}
// A field of every building.
constexpr Region EveryBuilding(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}

// +0x11, +0x24 .. +0x27, +0x38 and +0x5e of every figure; the two dwords the original's road access function 0x4a3b40
// writes. 0xda2418 is declared with them although 0x4a3b40 does not write it (the game's other road access function
// 0x4a3a70 does): a declared byte that stays as it was changes nothing in what is compared.
const Region kGoToWrites[] = {EveryFigure(kFigureRecByte11, 1),
                              EveryFigure(kFigureRecDestX, 4),
                              EveryFigure(kFigureRecAction, 1),
                              EveryFigure(kFigureRecBuilding5e, 2),
                              {kRoadAccessResult, 8},
                              {kWalkOffset, 4}};
// The granary count writes nothing and its callee 0x40cac0 writes only its own stack (it reads the goods list and the
// building's words, and calls 0x57b190, which reads its argument). It is registered as stateful all the same, because
// core/reimpl lets a pure registration call only pure replaced functions, not an original run in both sides. A
// stateful registration needs a region: this dword outside the saved game, which only 0x48a580 writes (none of
// these functions reaches it), so declaring it changes nothing in what the comparison sees.
const Region kGranaryWrites[] = {{kStorageGoodToGet, 4}};
// The state byte of every figure; the six words from +0x56 and the byte +0xa8 of every building.
const Region kReleaseWrites[] = {EveryFigure(kFigureRecState, 1),
                                 EveryBuilding(kBuildingStock56, 12),
                                 EveryBuilding(kBuildingCarrierCount, 1)};

const Callee kGoToCallees[] = {Twice(kRoadAccessSite)};
const Callee kStorageCallees[] = {Ours(kBuildingStorageAmount)};
const Callee kGranaryCallees[] = {Twice(kBuildingFoodTotalSite)};

} // namespace

const Replaced kVendorGoToStorage{"vendor_go_to_storage", 0x4ce0e0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08},
                                  Cdecl(2), Stateful(&VendorGoToStorage, kGoToWrites), Calls(kGoToCallees),
                                  Branches(4)};
const Replaced kVendorCarriesAnything{"vendor_carries_anything", 0x4ce260,
                                      {0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0, 0x8d, 0x14}, Cdecl(1),
                                      Pure(&VendorCarriesAnything), Branches(4)};
const Replaced kVendorLoadsFromCounters{"vendor_loads_from_counters", 0x4ce760,
                                        {0x8b, 0x4c, 0x24, 0x0c, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(6),
                                        Pure(&VendorLoadsFromCounters), Branches(16)};
const Replaced kVendorLoadsFromStorage{"vendor_loads_from_storage", 0x4cec80,
                                       {0x8b, 0x4c, 0x24, 0x0c, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(6),
                                       Pure(&VendorLoadsFromStorage), Calls(kStorageCallees), Branches(14)};
const Replaced kVendorLoadsFromGranary{"vendor_loads_from_granary", 0x4ceeb0,
                                       {0x8b, 0x54, 0x24, 0x18, 0x83, 0xfa, 0x13, 0x77}, Cdecl(6),
                                       Stateful(&VendorLoadsFromGranary, kGranaryWrites), Calls(kGranaryCallees),
                                       Branches(26)};
const Replaced kVendorReleaseCarrier{"vendor_release_carrier", 0x4cf270, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14},
                                     Cdecl(1), Stateful(&VendorReleaseCarrier, kReleaseWrites), Branches(6)};

} // namespace zeus::reimpl
