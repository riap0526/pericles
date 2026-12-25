// Eleven of the day's, the month's and the year's jobs of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Every game variable is reached through At with the game's addresses; the buildings are read and written where the
// building table is now (it may have moved); a table that stays, read by a number that is not checked, and a pointer
// handed in are taken at the address itself (core/hook/site.h AtFixed). Writes are made in the order and with the
// width the original makes them; eax is returned whole where the original leaves a value of its own in it; ecx, edx
// and the flags are not reproduced (no caller reads them). A division is made as the original makes it (32 bits,
// signed), so that a divisor of -1 under the smallest number faults as the original's would.
#include "games/zeus/reimpl/season_and_city.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/storage_goods.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// The same at an address the game hands over: it is where the thing is now, never moved again (core/hook/site.h
// AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
// The low byte of eax replaced, as the original leaves it; the byte goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may otherwise turn a write of
// only the low byte into a movzx that loses the high bytes).
u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
constexpr bool Al(int eax)
{
    return (static_cast<u32>(eax) & 0xffu) != 0;
}
u32 Address(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}

constexpr u32 kHighestBuilding = 0x91ebf8; // dword: buildings 1 .. this
constexpr u32 kMonth = 0x91ec08, kYear = 0x91ec04;
constexpr u32 kFieldState = 0x00;    // byte
constexpr u32 kFieldHouse = 0x05;    // byte
constexpr u32 kFieldType = 0x10;     // word
constexpr u32 kFieldHarvest = 0x54;  // word
constexpr u32 kFieldAge = 0xb6;      // word: bit 15 the harvest flag, the low byte the age
constexpr u32 kFieldUnrest = 0xf4;   // dword

constexpr u32 kGodRecords = 0xef5dd8, kGodRecordsEnd = 0xef60b0, kGodRecordSize = 0x34;
constexpr u32 kCount85 = 0x782a9c, kShareBase = 0xfeb52c, kShareA = 0xfeb530, kShareB = 0xfeb534;
constexpr u32 kUnrestA = 0xfeb520, kUnrestB = 0xfeb544;
constexpr u32 kCycleBc = 0x7829bc, kCycleC0 = 0x7829c0, kCycleC4 = 0x7829c4, kCycleC8 = 0x7829c8;
constexpr u32 kTierValue = 0x782f18, kTierRows = 0x6429e8, kTierRowSize = 20;
constexpr u32 kIncomeSum = 0xfe968c, kMoney = 0xfe6a64, kPopularity = 0xfe6a68;

using SelfFn = int(__thiscall *)(void *self);
using SelfOneFn = int(__thiscall *)(void *self, int a);
using CostFn = int(__cdecl *)(int type, int kind);

u32 BuildingAt(s32 building)
{
    return U(building) * kBuildingTable.size + kBuildingTable;
}

// The level of [0x782f18] (4 .. 11 -> 0, .. 23 -> 1, .. 35 -> 2, .. 59 -> 3, .. 99 -> 4, .. 199 -> 5, else 6), for
// 0x56fd30 (first mark first) and 0x56fdc0 (first + 0): marks first + 0 .. first + 9.
u32 TierOf(s32 p, int first)
{
    if (p < 12) { // 0x56fd44 / 0x56fdd4
        Branch(first + 0);
        return 0;
    }
    Branch(first + 1);
    if (p < 24) { // 0x56fd4d / 0x56fddd
        Branch(first + 2);
        return 1;
    }
    Branch(first + 3);
    if (p < 36) { // 0x56fd59 / 0x56fde9
        Branch(first + 4);
        return 2;
    }
    Branch(first + 5);
    if (p < 60) { // 0x56fd65 / 0x56fdf5
        Branch(first + 6);
        return 3;
    }
    Branch(first + 7);
    if (p < 100) { // 0x56fd71 / 0x56fe01
        Branch(first + 8);
        return 4;
    }
    Branch(first + 9);
    return p >= 200 ? 6u : 5u; // no jump
}

} // namespace

// 0x4aa640. Marks: 0, 1 no buildings (0x4aa650); 2, 3 not state 1 (0x4aa65b); 4, 5 not an orchard tree (0x4aa667);
// 6, 7 more buildings (0x4aa67f).
int __thiscall OrchardsAgeTick(void *self)
{
    u32 count = Dword(kHighestBuilding); // 0x4aa640
    s32 i = 1;
    if (S(count) < i) { // 0x4aa650
        Branch(0);
        return S(count);
    }
    Branch(1);
    for (;;) {
        if (Byte(BuildingAt(i) + kFieldState) != 1) { // 0x4aa65b
            Branch(2);
        }
        else {
            Branch(3);
            if (!Al(core::reimpl::Function<SelfOneFn>(kBuildingIsOrchardTree)(self, i))) { // 0x4aa660, 0x4aa667
                Branch(4);
            }
            else {
                Branch(5);
                core::reimpl::Function<SelfOneFn>(kOrchardAgeDecrement)(self, i); // 0x4aa66c
            }
        }
        count = Dword(kHighestBuilding); // 0x4aa671
        ++i;
        if (i <= S(count)) { // 0x4aa67f
            Branch(6);
            continue;
        }
        Branch(7);
        return S(count);
    }
}

// 0x4aa690. Marks: 0, 1 the age was 0 (0x4aa6b0).
int __thiscall OrchardAgeDecrement(void *, int building)
{
    const u32 at = BuildingAt(building) + kFieldAge;
    const u32 w = Word(at);         // 0x4aa6a0
    s32 age = S(w & 0xffu) - 1;     // 0x4aa6aa, 0x4aa6af
    if (age < 0) {                  // 0x4aa6b0
        Branch(0);
        age = 0;
    }
    else {
        Branch(1);
    }
    const u32 low = U(age) & 0xffu;
    SetWord(at, static_cast<u16>((w & 0x8000u) | low)); // 0x4aa6c1
    return S(low);
}

// 0x4aa6d0. The month is read once before the loop and again after each reset. Marks: 0, 1 no buildings (0x4aa6e0);
// 2, 3 not state 1 (0x4aa6f2); 4, 5 not type 0x24 (0x4aa6fb); 6, 7 month 2 (0x4aa700); 8, 9 not type 0xd9 (0x4aa706);
// 10, 11 month 0 (0x4aa70a); 12, 13 not type 0x23 (0x4aa710); 14, 15 not month 11 (0x4aa715); 16, 17 more buildings
// (0x4aa733).
int __thiscall OrchardsSeasonReset(void *self)
{
    u32 count = Dword(kHighestBuilding); // 0x4aa6d0
    s32 i = 1;
    if (S(count) < i) { // 0x4aa6e0
        Branch(0);
        return S(count);
    }
    Branch(1);
    s32 month = S(Dword(kMonth)); // 0x4aa6e2
    for (;;) {
        const u32 b = BuildingAt(i);
        if (Byte(b + kFieldState) != 1) { // 0x4aa6f2
            Branch(2);
        }
        else {
            Branch(3);
            const u16 type = Word(b + kFieldType); // 0x4aa6f4
            bool reset = false;
            bool next = true;
            if (type != 0x24) { // 0x4aa6fb
                Branch(4);
            }
            else {
                Branch(5);
                if (month == 2) { // 0x4aa700
                    Branch(6);
                    reset = true;
                    next = false;
                }
                else {
                    Branch(7);
                }
            }
            if (next) {
                if (type != 0xd9) { // 0x4aa706
                    Branch(8);
                }
                else {
                    Branch(9);
                    if (month == 0) { // 0x4aa70a
                        Branch(10);
                        reset = true;
                        next = false;
                    }
                    else {
                        Branch(11);
                    }
                }
            }
            if (next) {
                if (type != 0x23) { // 0x4aa710
                    Branch(12);
                }
                else {
                    Branch(13);
                    if (month != 11) { // 0x4aa715
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        reset = true;
                    }
                }
            }
            if (reset) {
                core::reimpl::Function<SelfOneFn>(kOrchardHarvestReset)(self, i); // 0x4aa71a
                month = S(Dword(kMonth));                                          // 0x4aa71f
            }
        }
        count = Dword(kHighestBuilding); // 0x4aa725
        ++i;
        if (i <= S(count)) { // 0x4aa733
            Branch(16);
            continue;
        }
        Branch(17);
        return S(count);
    }
}

// 0x4aa740. Marks: 0, 1 bit 15 clear (0x4aa75d).
int __thiscall OrchardHarvestReset(void *, int building)
{
    const u32 offset = U(building) * kBuildingTable.size; // 0x4aa744 .. 0x4aa750
    const u32 b = offset + kBuildingTable;
    const u32 w = Word(b + kFieldAge); // 0x4aa753
    if ((w & 0x8000u) == 0) {          // 0x4aa75d
        Branch(0);
        return S(offset);
    }
    Branch(1);
    SetWord(b + kFieldAge, static_cast<u16>(w & 0x7fffu)); // 0x4aa765
    SetWord(b + kFieldHarvest, 0);                          // 0x4aa76c
    return S(offset);
}

// 0x4e5f30. The 14 gods are always looked at (the loop's test is at its end). Marks: 0, 1 the answer 0 or less
// (0x4e5f42); 2, 3 more gods (0x4e5f4e).
int __cdecl GodsFourSanctuaries()
{
    const SelfFn sanctuary = core::site::Function<SelfFn>(kGodSanctuaryGetSite);
    s32 n = 0;
    u32 last = 0;
    for (u32 god = kGodRecords;;) {
        last = U(sanctuary(reinterpret_cast<void *>(static_cast<std::uintptr_t>(god)))); // 0x4e5f3b
        if (S(last) <= 0) { // 0x4e5f42
            Branch(0);
        }
        else {
            Branch(1);
            ++n;
        }
        god += kGodRecordSize;
        if (god < kGodRecordsEnd) { // 0x4e5f4e
            Branch(2);
            continue;
        }
        Branch(3);
        break;
    }
    return S(WithAl(last, n >= 4 ? 1u : 0u)); // 0x4e5f54
}

// 0x518fa0. Marks: 0, 1 no buildings of type 0x85 (0x518fbb); 2, 3 [0xfeb52c] is 0 (0x518fc5).
int __cdecl Building85CostShare()
{
    const s32 cost = core::site::Function<CostFn>(kBuildingCostSite)(0x85, 8); // 0x518fa9
    const s32 count = S(Dword(kCount85));                                      // 0x518fae
    if (count == 0) {                                                          // 0x518fbb
        Branch(0);
        return 0;
    }
    Branch(1);
    const s32 base = S(Dword(kShareBase)); // 0x518fbd
    if (base != 0) {                       // 0x518fc5
        Branch(3);
        return S(Dword(kShareA) * U(cost)) / base; // 0x518fc7 .. 0x518fd1
    }
    Branch(2);
    return S(Dword(kShareB) * U(cost)) / count; // 0x518fd5 .. 0x518fde
}

// 0x519910. The same two ratios decide both values. Marks: 0, 1 no buildings (0x519924); 2, 3 not state 1
// (0x519934); 4, 5 +5 is 0 (0x51993e); 6, 7 unrest 80 or less (0x519946); 8, 9 70 or less (0x51994e); 10, 11 50 or
// less (0x519956); 12, 13 more buildings (0x519961); 14, 15 none above 50 (0x519965); 16, 17 the first ratio 50 or
// less (0x519997); 18, 19 the second 25 or less (0x5199a3); 20, 21 none above 50 (0x5199c0); 22, 23 the first ratio
// 50 or less (0x519a02); 24, 25 the second 25 or less (0x519a16). The tests of the count at 0x519970 and 0x5199d3
// have no marks: they are reached only when a building above 50 was counted, so the count is above 0.
int __thiscall CityUnrestLevel(void *)
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x519910
    u32 high = 0, mid = 0, counted = 0;
    bool any = false;
    if (count < 1) { // 0x519924
        Branch(0);
    }
    else {
        Branch(1);
        u32 b = BuildingAt(1);
        for (u32 left = U(count);;) {
            if (Byte(b + kFieldState) != 1) { // 0x519934
                Branch(2);
            }
            else {
                Branch(3);
                if (Byte(b + kFieldHouse) == 0) { // 0x51993e
                    Branch(4);
                }
                else {
                    Branch(5);
                    const s32 v = S(Dword(b + kFieldUnrest)); // 0x519940
                    ++counted;
                    if (v > 80) { // 0x519946
                        Branch(7);
                        ++high;
                        any = true;
                    }
                    else {
                        Branch(6);
                        if (v > 70) { // 0x51994e
                            Branch(9);
                            ++mid;
                            any = true;
                        }
                        else {
                            Branch(8);
                            if (v > 50) { // 0x519956
                                Branch(11);
                                any = true;
                            }
                            else {
                                Branch(10);
                            }
                        }
                    }
                }
            }
            b += kBuildingTable.size;
            --left;
            if (left != 0) { // 0x519961
                Branch(12);
                continue;
            }
            Branch(13);
            break;
        }
    }
    u32 first;
    if (!any) { // 0x519965
        Branch(14);
        first = 0x17;
    }
    else {
        Branch(15);
        const s32 midShare = S(mid * 100u) / S(counted);   // 0x519979 .. 0x519983
        const s32 highShare = S(high * 100u) / S(counted); // 0x519987 .. 0x519992
        if (midShare > 50) {                               // 0x519997
            Branch(17);
            first = 0x12;
        }
        else {
            Branch(16);
            if (highShare > 25) { // 0x5199a3
                Branch(19);
                first = 0x13;
            }
            else {
                Branch(18);
                first = highShare <= 10 ? 0x16u : 0x15u; // 0x5199ae .. 0x5199b4
            }
        }
    }
    SetDword(kUnrestA, first); // 0x5199bb
    u32 second;
    if (!any) { // 0x5199c0
        Branch(20);
        second = 0x8f;
    }
    else {
        Branch(21);
        const s32 midShare = S(mid * 100u) / S(counted);   // 0x5199e4 .. 0x5199ee
        const s32 highShare = S(high * 100u) / S(counted); // 0x5199f2 .. 0x5199fd
        if (midShare > 50) {                               // 0x519a02
            Branch(23);
            second = 0x8a;
        }
        else {
            Branch(22);
            if (highShare > 25) { // 0x519a16
                Branch(25);
                second = 0x8b;
            }
            else {
                Branch(24);
                second = highShare <= 10 ? 0x8eu : 0x8cu; // 0x519a27 .. 0x519a35
            }
        }
    }
    SetDword(kUnrestB, second); // 0x5199ca .. 0x519a3f
    return S(second);
}

// 0x565a80. The year counts from the month after 7 on; its place in a cycle of four picks a test (a jump table of
// four; the test of a place above 3 has no marks, the place being "and 3"). Marks: 0, 1 month 7 or before
// (0x565a95); 2, 3 not place 0 (0x565a9e); 4, 5 this's byte 0 (0x565aa3); 6, 7 month 7 or before (0x565acf); 8 .. 11
// the table's places 0 .. 3 (0x565ae3).
int __thiscall YearCycleCheck(void *self)
{
    const u32 year = Dword(kYear);   // 0x565a80
    const s32 month = S(Dword(kMonth)); // 0x565a87
    u32 place;
    if (month > 7) { // 0x565a95
        Branch(1);
        place = (year + 1u) & 3u;
    }
    else {
        Branch(0);
        place = year & 3u;
    }
    if (place != 0) { // 0x565a9e
        Branch(2);
    }
    else {
        Branch(3);
        if (FixedByte(Address(self)) == 0) { // 0x565aa3
            Branch(4);
        }
        else {
            Branch(5);
            const u32 v = Dword(kCycleC8); // 0x565aa5
            return S(WithAl(v, v != 0 ? 1u : 0u));
        }
    }
    const u32 c8 = Dword(kCycleC8), c4 = Dword(kCycleC4), bc = Dword(kCycleBc), c0 = Dword(kCycleC0); // 0x565ab3 ..
    const u32 sum = c4 + c8; // 0x565aca
    if (month <= 7) {        // 0x565acf
        Branch(6);
        place = year & 3u;
    }
    else {
        Branch(7);
        place = (year + 1u) & 3u;
    }
    switch (place) { // 0x565ae3
    case 0:
        Branch(8);
        return S(c0 + sum + bc) > 0 ? 1 : 0; // 0x565b00
    case 1:
        Branch(9);
        return S(bc) > 0 ? 1 : 0; // 0x565aea
    case 2:
        Branch(10);
        return S(sum) > 0 ? 1 : 0; // 0x565af5
    default:
        Branch(11);
        return S(c0) > 0 ? 1 : 0; // 0x565b04
    }
}

// 0x569310. Only al is compared: on the first two paths the rest of eax is the caller's. Marks: 0, 1 the value 0 or
// less (0x56931a); 2, 3 the divisor 0 (0x569329); 4, 5 the ratio below 50 (0x569345). The last comparison is of a value
// already known to be above 0, so it gives 0.
int __thiscall CityRatioBelowHalf(void *self)
{
    const u32 base = Address(self);
    const s32 value = S(FixedDword(base + 0x2b18)); // 0x569312
    if (value <= 0) {                          // 0x56931a
        Branch(0);
        return 1;
    }
    Branch(1);
    const s32 divisor = S(FixedDword(base + 0x45a4)); // 0x569321
    if (divisor == 0) {                          // 0x569329
        Branch(2);
        return 0;
    }
    Branch(3);
    const s32 ratio = S(FixedDword(base + 0x296c) * 100u) / divisor; // 0x569330 .. 0x569340
    if (ratio < 50) {                                            // 0x569345
        Branch(4);
        return S(WithAl(U(ratio), 1));
    }
    Branch(5);
    return S(WithAl(U(ratio), value < 1 ? 1u : 0u)); // 0x56934c .. 0x569350
}

// 0x56fd30. The row's address is never 0, so the test of it at 0x56fd95 has no marks. eax: the caller's with al 0
// when this+5 is 0 (not reproducible: the rest of eax is the caller's), [0x782f18] when below 4, else the row's
// address. Marks: 0, 1 this+5 is 0 (0x56fd35); 2, 3 the value below 4 (0x56fd3f); 4 .. 13 the levels (TierOf).
int __thiscall TierMonthlyIncome(void *self)
{
    if (FixedByte(Address(self) + 5) == 0) { // 0x56fd35
        Branch(0);
        return 0;
    }
    Branch(1);
    const s32 p = S(Dword(kTierValue)); // 0x56fd37
    if (p < 4) {                        // 0x56fd3f
        Branch(2);
        return p;
    }
    Branch(3);
    const u32 row = TierOf(p, 4) * kTierRowSize + kTierRows; // 0x56fd89, 0x56fd8c
    SetDword(kIncomeSum, Dword(kIncomeSum) + Dword(row + 0xc)); // 0x56fd97 .. 0x56fda2
    SetDword(kMoney, Dword(kMoney) + Dword(row + 0xc));         // 0x56fda8, 0x56fdab
    return S(row);
}

// 0x56fdc0. As 0x56fd30 (the test of the row at 0x56fe25 has no marks); eax at the end is the row's +8. Marks: 0, 1
// this+5 is 0 (0x56fdc5); 2, 3 the value below 4 (0x56fdcf); 4 .. 13 the levels (TierOf).
int __thiscall TierPopularityAdjust(void *self)
{
    if (FixedByte(Address(self) + 5) == 0) { // 0x56fdc5
        Branch(0);
        return 0;
    }
    Branch(1);
    const s32 p = S(Dword(kTierValue)); // 0x56fdc7
    if (p < 4) {                        // 0x56fdcf
        Branch(2);
        return p;
    }
    Branch(3);
    const u32 row = TierOf(p, 4) * kTierRowSize + kTierRows; // 0x56fe19, 0x56fe1c
    const u32 v = Dword(row + 8);                            // 0x56fe27
    SetDword(kPopularity, Dword(kPopularity) + v);           // 0x56fe2a .. 0x56fe32
    return S(v);
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::NoReturn;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::ReturnMask;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// The orchards' +0xb6 of every building; +0x54 too for the harvest reset (the game's own table: core/reimpl maps it).
const Region kAgeWrites[] = {{kBuildingTable.address + kFieldAge, 2, kBuildingTable.size, kBuildingTable.count}};
const Region kHarvestWrites[] = {{kBuildingTable.address + kFieldHarvest, 2, kBuildingTable.size, kBuildingTable.count},
                                 {kBuildingTable.address + kFieldAge, 2, kBuildingTable.size, kBuildingTable.count}};
// Read only, with a callee still the original: a dword nothing here writes (0x91ea0c, written only by 0x48a580).
const Region kNothingWrites[] = {{0x91ea0c, 4}};
const Region kUnrestWrites[] = {{kUnrestA, 4}, {kUnrestB, 4}};
const Region kIncomeWrites[] = {{kMoney, 4}, {kIncomeSum, 4}};
const Region kPopularityWrites[] = {{kPopularity, 4}};

const Callee kAgeTickCallees[] = {Ours(kBuildingIsOrchardTree), Ours(kOrchardAgeDecrement)};
const Callee kSeasonCallees[] = {Ours(kOrchardHarvestReset)};
const Callee kSanctuaryCallees[] = {Twice(kGodSanctuaryGetSite)};
const Callee kCostCallees[] = {Twice(kBuildingCostSite)};

} // namespace

const Replaced kOrchardsAgeTick{"orchards_tick", 0x4aa640, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x56, 0xbe},
                                Thiscall(0), Stateful(&OrchardsAgeTick, kAgeWrites), Calls(kAgeTickCallees),
                                Branches(8)};
const Replaced kOrchardAgeDecrement{"orchard_age_dec", 0x4aa690, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                    Thiscall(1), Stateful(&OrchardAgeDecrement, kAgeWrites), Branches(2)};
const Replaced kOrchardsSeasonReset{"orchards_season", 0x4aa6d0, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x55, 0x56, 0xbe},
                                    Thiscall(0), Stateful(&OrchardsSeasonReset, kHarvestWrites),
                                    Calls(kSeasonCallees), Branches(18)};
const Replaced kOrchardHarvestReset{"orchard_reset", 0x4aa740, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                    Thiscall(1), Stateful(&OrchardHarvestReset, kHarvestWrites), Branches(2)};
const Replaced kGodsFourSanctuaries{"gods_four_sanct", 0x4e5f30, {0x56, 0x57, 0x33, 0xff, 0xbe, 0xd8, 0x5d, 0xef},
                                    Cdecl(0), Stateful(&GodsFourSanctuaries, kNothingWrites), Calls(kSanctuaryCallees),
                                    Branches(4)};
const Replaced kBuilding85CostShare{"bld85_cost_share", 0x518fa0, {0x56, 0x57, 0x6a, 0x08, 0x68, 0x85, 0x00, 0x00},
                                    Cdecl(0), Stateful(&Building85CostShare, kNothingWrites), Calls(kCostCallees),
                                    Branches(4)};
const Replaced kCityUnrestLevel{"unrest_level", 0x519910, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x55, 0x56},
                                Thiscall(0), Stateful(&CityUnrestLevel, kUnrestWrites), Branches(26)};
const Replaced kYearCycleCheck{"year_cycle_chk", 0x565a80, {0x8b, 0x15, 0x04, 0xec, 0x91, 0x00, 0x53, 0x8b},
                               Thiscall(0), Pure(&YearCycleCheck), Branches(12)};
const Replaced kCityRatioBelowHalf{"city_ratio_low", 0x569310, {0x56, 0x57, 0x8b, 0xb9, 0x18, 0x2b, 0x00, 0x00},
                                   Thiscall(0), Pure(&CityRatioBelowHalf), ReturnMask(0xff), Branches(6)};
// eax is not compared for these two: with this+5 at 0 the original returns with only al its own (the rest is its
// caller's eax, which no C function can return), and their one caller each does not read the result.
const Replaced kTierMonthlyIncome{"tier_income", 0x56fd30, {0x8a, 0x41, 0x05, 0x84, 0xc0, 0x74, 0x7a, 0xa1},
                                  Thiscall(0), Stateful(&TierMonthlyIncome, kIncomeWrites), NoReturn(),
                                  Branches(14)};
const Replaced kTierPopularityAdjust{"tier_popularity", 0x56fdc0, {0x8a, 0x41, 0x05, 0x84, 0xc0, 0x74, 0x71, 0xa1},
                                     Thiscall(0), Stateful(&TierPopularityAdjust, kPopularityWrites), NoReturn(),
                                     Branches(14)};

} // namespace zeus::reimpl
