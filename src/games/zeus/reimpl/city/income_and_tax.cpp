// The city's monthly tax and its yearly income estimate in Zeus.exe 2.1.4.0
// (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Reads and writes are made in the original's order, width and number. The arithmetic is kept in 32 bits and wraps as
// the original's. Its signed divisions by 10, 12 and 100 are products with a magic number, which give C's quotient
// (toward 0) for every 32-bit value; the others are divisions there and here (a divisor of 0 faults in both). A
// building's fields are reached through the building table's current place; the tables that never move and are indexed
// by a value of the game's state are read where they are (AtFixed), as the original's unchanged instructions do. eax
// is returned whole, as the original leaves it; ecx, edx and the flags are not reproduced. Each conditional jump of
// the original has a mark on either side: the even one where the jump is taken, the odd one where it falls through,
// unless the comment at the function says otherwise.
#include "games/zeus/reimpl/city/income_and_tax.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/figure_army_counts.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/goods_checks.h"
#include "games/zeus/reimpl/season_and_city.h"
#include "games/zeus/reimpl/storage_goods.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// A building's fields and the game's variables.
u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
s32 SignedWord(u32 address) // sign-extended
{
    return static_cast<s16>(*At<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
void AddDword(u32 address, u32 v)
{
    SetDword(address, Dword(address) + v);
}

// Tables that never move, indexed by a value of the game's state, and what a pointer from the caller names.
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}

void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

// A signed division. The quotient goes through a volatile so that the division is done before the stores that
// follow it, and the divisor too, so that it stays a run-time division.
s32 Divide(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor;
    const volatile s32 q = dividend / d;
    return q;
}

// A building's record: where the building table is now, plus building * 0x118 in 32 bits.
u32 Rec(u32 building)
{
    return building * kBuildingTable.size + kBuildingTable;
}
constexpr DWORD kState = 0x00;     // byte: 1 in use
constexpr DWORD kHouseSize = 0x05; // byte: not 0 for a house with people (kept when an empty house has burnt down)
constexpr DWORD kTile = 0x0c;      // dword
constexpr DWORD kType = 0x10;      // word
constexpr DWORD kLevel = 0x12;     // word: a house's level; the foreign city of a trade post
constexpr DWORD kPeople = 0x1c;    // word
constexpr DWORD kMain = 0x38;      // word: the main building of a part
constexpr DWORD kWorkers = 0x40;   // word
constexpr DWORD kCrop = 0x43;      // byte: the good a field grows
constexpr DWORD kTaxed = 0x4e;     // byte: not 0 while the tax collector's visit counts
constexpr DWORD kTimesFour = 0x84; // byte: the next tax is 4 times as high; cleared then
constexpr DWORD kTenMore = 0x86;   // byte: 10 percent more
constexpr DWORD kTaxOwed = 0x88;   // dword

constexpr DWORD kBuildingsInUse = 0x91ebf8; // dword: the highest number in use
constexpr DWORD kStoragesInUse = 0x91ebf0;  // dword: the highest storage record in use

// The storage records.
constexpr DWORD kStorageRecords = 0x9214f8, kStorageRecordSize = 0x10c;
constexpr DWORD kStorageBuilding = 0x04; // word
constexpr DWORD kStorageUsed = 0x08;     // byte
constexpr DWORD kStorageStock = 0x34;    // word a good
constexpr DWORD kStorageOrder = 0xc4;    // byte a good: 5 sells it

constexpr DWORD kCities = 0x8fbac0, kCitySize = 0x23c;
constexpr DWORD kCityBuys = 0x60; // byte a good: the loads a year, in hundreds

// The tax.
constexpr DWORD kPeopleByLevel = 0xfe90e4; // 20 dwords
constexpr u32 kLevels = 20;
constexpr DWORD kTaxRate = 0xfe6a60;    // dword
constexpr DWORD kTreasury = 0xfe6a64;   // dword
constexpr DWORD kDifficulty = 0xf2a988; // dword: 0 ..
constexpr DWORD kDifficultyTax = 0x5f7f1c;  // dword a difficulty, percent
constexpr DWORD kDesirability = 0xc9b4e8;   // signed byte a tile
// The people and the tax, "low" for the levels below 9 and "high" from 9 on.
constexpr DWORD kTaxedLow = 0xfe9678, kTaxedHigh = 0xfe967c, kMissedLow = 0xfe9680, kMissedHigh = 0xfe9684;
constexpr DWORD kTakenShare = 0xfe9690; // dword, percent
constexpr DWORD kYearTakenLow = 0xfe9694, kYearTakenHigh = 0xfe9698;
constexpr DWORD kYearMissedLow = 0xfe969c, kYearMissedHigh = 0xfe96a0;
constexpr DWORD kTaxLow = 0xfe96ac, kMissedTaxLow = 0xfe96b0, kTaxHigh = 0xfe96b4, kMissedTaxHigh = 0xfe96b8;
constexpr s32 kTaxColumn = 0x12; // the column of house_model_value with a level's tax

// The income.
constexpr DWORD kIncomeTable = 0xf9fa58;
constexpr u32 kRow = 20;            // bytes a good
constexpr u32 kIncomeDwords = 0xb4; // cleared: 36 rows
constexpr u32 kRowCount = 0, kRowIncome = 4, kRowShare = 8, kRowTradeShare = 0xc, kRowTrade = 0x10;
constexpr DWORD kFigures = 0xf0e4c8;       // this of 0x4f7b20, which does not read it
constexpr DWORD kFields = 0xdb68aa;        // this of the fields' methods, which do not read it
constexpr DWORD kCropClosed = 0xfe930e;    // word a good
constexpr s32 kDefaultAverage = 0xfa;      // where a source has no average yet

using TwoFn = int(__cdecl *)(int a, int b);
using OneFn = int(__cdecl *)(int a);
using NoneFn = int(__cdecl *)();
using SelfOneFn = int(__thiscall *)(void *self, int a);
using SelfTwoFn = int(__thiscall *)(void *self, int a, int b);
using CountFn = int(__thiscall *)(void *self, int kind, int sub, int outHundred, int outCount);

// 0x4f7b20 with two of our locals, as the original hands over a local and its own argument's place. It clears both
// before it adds to them; only the count of all is read.
u32 CountFigures(s32 kind, s32 sub)
{
    volatile u32 hundred = 0, count = 0;
    Function<CountFn>(kFigureCountType)(Object(kFigures), kind, sub,
                                        static_cast<int>(reinterpret_cast<std::uintptr_t>(&hundred)),
                                        static_cast<int>(reinterpret_cast<std::uintptr_t>(&count)));
    return count;
}

// 100 / 0x4e5ef0's answer, times the dword at the address (read after the division).
u32 Share(u32 address)
{
    const s32 whole = Function<NoneFn>(kConst25)();
    const u32 each = U(Divide(100, whole));
    return each * FixedDword(address);
}

} // namespace

// 0x488250. A house is told only by +5, not by its type. The level is not checked: it indexes the 20 dwords cleared
// here. Marks: 0, 1 no building in use (0x4882a6); 2, 3 not in use (0x4882bb); 4, 5 no people live there (0x4882c4);
// 6, 7 +0x86 is 0 (0x4882eb); 8, 9 no collector came (0x488327); 10, 11 of a low level, taxed (0x48832f); 12, 13
// +0x84 is 0 (0x48834b); 14, 15 a tax rate (0x488365); 16 .. 25 the desirability at most 80, 60, 40, 20 (0x48836e,
// 0x488379, 0x488387, 0x488392) and above 10 (0x4883a4); 26, 27 low, the tax (0x4883d9); 28, 29 low, missed
// (0x4883ed); 30, 31 more buildings (0x488448); 32, 33 nobody counted (0x48857e).
int __cdecl HouseTaxMonth()
{
    SetDword(kTaxedLow, 0);      // 0x488263
    SetDword(kTaxedHigh, 0);     // 0x488269
    SetDword(kMissedLow, 0);     // 0x48826f
    SetDword(kMissedHigh, 0);    // 0x488275
    SetDword(kMissedTaxLow, 0);  // 0x48827b
    SetDword(kTaxLow, 0);        // 0x488281
    SetDword(kMissedTaxHigh, 0); // 0x488287
    SetDword(kTaxHigh, 0);       // 0x48828d
    for (u32 i = 0; i < kLevels; ++i) { // 0x488293
        SetDword(kPeopleByLevel + i * 4, 0);
    }
    u32 rate;                          // ecx at 0x488456
    if (S(Dword(kBuildingsInUse)) < 1) { // 0x4882a6
        Branch(0);
        rate = Dword(kTaxRate); // 0x488450
    }
    else {
        Branch(1);
        rate = Dword(kTaxRate); // 0x4882ac
        for (s32 n = 1;;) {
            const u32 house = Rec(U(n));
            do {
                if (Byte(house + kState) != 1) { // 0x4882bb
                    Branch(2);
                    break;
                }
                Branch(3);
                if (Byte(house + kHouseSize) == 0) { // 0x4882c4
                    Branch(4);
                    break;
                }
                Branch(5);
                const s32 level = SignedWord(house + kLevel); // 0x4882ca
                const bool high = level >= 9;                 // 0x4882d8
                u32 tax = U(core::site::Function<TwoFn>(kHouseModelValueSite)(level, kTaxColumn)); // 0x4882de
                if (Byte(house + kTenMore) == 0) { // 0x4882eb
                    Branch(6);
                }
                else {
                    Branch(7);
                    tax = U(S(tax * 110u) / 100); // 0x4882ed .. 0x488309
                }
                const u32 at = kPeopleByLevel + U(SignedWord(house + kLevel)) * 4; // 0x48830b: read again
                const u32 people = U(SignedWord(house + kPeople));                 // 0x48830e
                SetFixedDword(at, FixedDword(at) + people);                        // 0x488312 .. 0x48831b
                if (Byte(house + kTaxed) == 0) { // 0x488327
                    Branch(8);
                    if (!high) { // 0x4883ed
                        Branch(28);
                        const u32 missed = Dword(kMissedLow) + people;          // 0x48840e
                        const u32 missedTax = Dword(kMissedTaxLow) + people * tax; // 0x488419
                        SetDword(kMissedLow, missed);                           // 0x48841e
                        SetDword(kMissedTaxLow, missedTax);                     // 0x488426
                    }
                    else {
                        Branch(29);
                        const u32 missed = Dword(kMissedHigh) + people;             // 0x4883ef
                        const u32 missedTax = Dword(kMissedTaxHigh) + people * tax; // 0x4883fa
                        SetDword(kMissedHigh, missed);                              // 0x4883ff
                        SetDword(kMissedTaxHigh, missedTax);                        // 0x488407
                    }
                    rate = Dword(kTaxRate); // 0x48842b
                    break;
                }
                Branch(9);
                if (!high) { // 0x48832f
                    Branch(10);
                    AddDword(kTaxedLow, people); // 0x488339
                }
                else {
                    Branch(11);
                    AddDword(kTaxedHigh, people); // 0x488331
                }
                u32 amount = (people * tax) << 1; // 0x48833f, 0x488345
                if (Byte(house + kTimesFour) == 0) { // 0x48834b
                    Branch(12);
                }
                else {
                    Branch(13);
                    amount <<= 2;
                    SetByte(house + kTimesFour, 0); // 0x488350
                }
                const u32 tile = Dword(house + kTile); // 0x488353
                rate = Dword(kTaxRate);                // 0x488356
                const s32 desirability = static_cast<s8>(FixedByte(kDesirability + tile)); // 0x48835e
                u32 factor;
                if (rate == 0) { // 0x488365
                    Branch(15);
                    factor = 0;
                }
                else {
                    Branch(14);
                    factor = rate * 10u;
                    if (desirability > 80) { // 0x48836e
                        Branch(17);
                        factor += 30;
                    }
                    else if (Branch(16), desirability > 60) { // 0x488379
                        Branch(19);
                        factor += 25;
                    }
                    else if (Branch(18), desirability > 40) { // 0x488387
                        Branch(21);
                        factor += 20;
                    }
                    else if (Branch(20), desirability > 20) { // 0x488392
                        Branch(23);
                        factor += 15;
                    }
                    else if (Branch(22), desirability > 10) { // 0x4883a4
                        Branch(24);
                        factor += 10;
                    }
                    else {
                        Branch(25);
                    }
                }
                const u32 percent = FixedDword(kDifficultyTax + Dword(kDifficulty) * 4); // 0x4883ab, 0x4883b1
                const u32 owed = U(S(percent * factor * amount) / 10);                 // 0x4883b8 .. 0x4883cd
                SetDword(house + kTaxOwed, Dword(house + kTaxOwed) + owed);            // 0x4883cf .. 0x4883d6
                if (!high) { // 0x4883d9
                    Branch(26);
                    AddDword(kTaxLow, amount); // 0x4883e3
                }
                else {
                    Branch(27);
                    AddDword(kTaxHigh, amount); // 0x4883db
                }
            } while (false);
            const s32 last = S(Dword(kBuildingsInUse)); // 0x488435
            ++n;
            if (n <= last) { // 0x488448
                Branch(30);
                continue;
            }
            Branch(31);
            break;
        }
    }
    const u32 difficulty = Dword(kDifficulty);                         // 0x488456
    const u32 yearTakenHigh = Dword(kYearTakenHigh);                   // 0x488461
    const u32 percent = FixedDword(kDifficultyTax + difficulty * 4);   // 0x488467
    const auto month = [percent](u32 product) {                        // two divisions by 100, each toward 0
        return U(S(U(S(product) / 100) * percent) / 100);
    };
    const u32 takenHigh = month(rate * Dword(kTaxHigh));               // 0x488470 .. 0x488495
    SetDword(kYearTakenHigh, yearTakenHigh + takenHigh);               // 0x4884a2
    const u32 takenLow = month(rate * Dword(kTaxLow));                 // 0x4884a8 .. 0x4884cd
    SetDword(kYearTakenLow, Dword(kYearTakenLow) + takenLow);          // 0x4884d6 .. 0x4884e0
    const u32 missedHighProduct = rate * Dword(kMissedTaxHigh);        // 0x4884e8
    const u32 missedLowProduct = rate * Dword(kMissedTaxLow);          // 0x4884ef
    SetDword(kYearMissedHigh, Dword(kYearMissedHigh) + month(missedHighProduct)); // 0x488516 .. 0x48851d
    const u32 yearMissedLow = Dword(kYearMissedLow);                   // 0x488538
    const u32 treasury = Dword(kTreasury);                             // 0x48854d
    const u32 missedLow = Dword(kMissedLow);                           // 0x488554
    SetDword(kYearMissedLow, yearMissedLow + month(missedLowProduct)); // 0x48855c
    const u32 missedHigh = Dword(kMissedHigh);                         // 0x488562
    SetDword(kTreasury, treasury + takenHigh + takenLow);              // 0x488568
    const u32 taxedHigh = Dword(kTaxedHigh);                           // 0x48856d
    const u32 taxedLow = Dword(kTaxedLow);                             // 0x488574
    const u32 all = missedHigh + missedLow + taxedHigh + taxedLow;     // 0x488572 .. 0x48857c
    if (all == 0) {                                                    // 0x48857e
        Branch(32);
        SetDword(kTakenShare, 0); // 0x48859b
        return S(taxedHigh);
    }
    Branch(33);
    const s32 share = Divide(S((taxedHigh + taxedLow) * 100u), S(all)); // 0x488580 .. 0x488590
    SetDword(kTakenShare, U(share));                                   // 0x488592
    return share;
}

// 0x518e40. For type 0x3d the original asks 0x433d50 for a cost and does not use it. Two tests cannot go both ways:
// 0x518eb0, which asks for type 0x3e where only 0x3d comes, always jumps, and 0x518f13, which asks whether a good just
// counted up from 0 is above 0, too; the jump 0x518f19 after the latter is never reached. Marks: 0, 1 no storage record
// (0x518e55); 2, 3 not in use (0x518e6b); 4, 5 its building in state 1 (0x518e8b); 6, 7 nor in state 3 (0x518e8f);
// 8, 9 type 0x3e (0x518ea0); 10, 11 nor 0x3d (0x518ea6); 12 type 0x3d (0x518eb0, always); 13, 14 no workers there
// (0x518eba); 15, 16 none in its main building (0x518ef3); 17, 18 after good 8 (0x518f0f); 19 the good above 0
// (0x518f13, always); 20, 21 not sold (0x518f25); 22, 23 less in stock than a month's sale (0x518f4d); 24, 25 no table
// (0x518f61); 26, 27 more records (0x518f89).
int __cdecl TradeIncomeEstimate(int table)
{
    const u32 rows = U(table);
    u32 total = 0;
    if (S(Dword(kStoragesInUse)) < 0) { // 0x518e55
        Branch(0);
        return 0;
    }
    Branch(1);
    for (s32 n = 0;;) {
        const u32 storage = kStorageRecords + U(n) * kStorageRecordSize;
        do {
            if (FixedByte(storage + kStorageUsed) == 0) { // 0x518e6b
                Branch(2);
                break;
            }
            Branch(3);
            const u32 building = Rec(U(FixedSignedWord(storage + kStorageBuilding))); // 0x518e71
            const u8 state = Byte(building + kState);                                // 0x518e83
            if (state == 1) {                                                        // 0x518e8b
                Branch(4);
            }
            else {
                Branch(5);
                if (state != 3) { // 0x518e8f
                    Branch(6);
                    break;
                }
                Branch(7);
            }
            const s32 type = SignedWord(building + kType); // 0x518e95
            if (type == 0x3e) {                            // 0x518ea0
                Branch(8);
                if (SignedWord(building + kWorkers) <= 0) { // 0x518eba
                    Branch(13);
                    break;
                }
                Branch(14);
            }
            else {
                Branch(9);
                if (type != 0x3d) { // 0x518ea6
                    Branch(10);
                    break;
                }
                Branch(11);
                Branch(12);                                                      // 0x518eb0
                const u32 main = Rec(U(SignedWord(building + kMain)));           // 0x518ec2
                const s32 workers = SignedWord(main + kWorkers);                 // 0x518eda
                core::site::Function<TwoFn>(kBuildingCostSite)(SignedWord(main + kType), 5); // 0x518ee1, 0x518ee9
                if (workers <= 0) { // 0x518ef3
                    Branch(15);
                    break;
                }
                Branch(16);
            }
            const u32 city = kCities + U(SignedWord(building + kLevel)) * kCitySize; // 0x518ef5
            for (u32 good = 0;;) {
                ++good;
                if (good > 8) { // 0x518f0f
                    Branch(17);
                    break;
                }
                Branch(18);
                Branch(19);                                         // 0x518f13
                if (FixedByte(storage + kStorageOrder + good) != 5) { // 0x518f25
                    Branch(20);
                    continue;
                }
                Branch(21);
                const s32 month = S(U(FixedByte(city + kCityBuys + good)) * 100u) / 12;  // 0x518f29 .. 0x518f44
                s32 sold = FixedSignedWord(storage + kStorageStock + good * 2);          // 0x518f46
                if (sold < month) {                                                      // 0x518f4d
                    Branch(22);
                }
                else {
                    Branch(23);
                    sold = month;
                }
                total += U(sold);
                if (rows == 0) { // 0x518f61
                    Branch(24);
                    continue;
                }
                Branch(25);
                const u32 at = rows + good * kRow + kRowTrade; // 0x518f6a
                SetFixedDword(at, FixedDword(at) + U(sold));   // 0x518f6e
            }
        } while (false);
        ++n;
        if (n <= S(Dword(kStoragesInUse))) { // 0x518f89
            Branch(26);
            continue;
        }
        Branch(27);
        break;
    }
    return S(total);
}

// 0x518ff0. 0x5192a4, which asks whether a good just counted up from 0 is above 0, always jumps (mark 52 alone), and
// the jump 0x5192aa after it is never reached. Marks: 0, 1 no [0x91ead4] (0x51902e); 2, 3 its average has no divisor
// (0x519038); 4, 5 no table (0x519054); 6, 7 no [0x91eb28] (0x519064); 8, 9 below its most (0x5190ac); 10, 11 no
// table (0x5190c6); 12 .. 17 as 0 .. 5 for [0x91ead0] (0x5190de, 0x5190e8, 0x519104); 18 .. 23 for [0x91eacc]
// (0x519114, 0x51911e, 0x51913a); 24, 25 no [0x91ead8] (0x51914a); 26, 27 below its most (0x519182); 28, 29 no table
// (0x51919c); 30, 31 no [0x91eb78] (0x5191ae); 32, 33 below its most (0x5191ca); 34, 35 no table (0x5191e4); 36, 37
// no building in use (0x519200); 38, 39 not in use (0x51920f); 40, 41 not a farm (0x51921e); 42, 43 not a field
// (0x51922d); 44, 45 its good's word is set (0x51923d); 46, 47 no table (0x51926e); 48, 49 more buildings (0x519292);
// 50, 51 after good 8 (0x5192a0); 52; 53, 54 no table (0x5192b0); 55, 56 not good 3 (0x5192e7).
int __cdecl CityIncomeEstimate(int table)
{
    const u32 rows = U(table);
    u32 figuresA = 0, fromUnits = 0, figuresB = 0, fields = 0, workersA = 0, workersB = 0, workersC = 0;
    const u32 trade = U(Function<OneFn>(kTradeIncomeEstimate)(table)); // 0x51901a

    if (const u32 count = Dword(0x91ead4); count == 0) { // 0x51902e
        Branch(0);
    }
    else {
        Branch(1);
        s32 average;
        if (const s32 by = S(Dword(0xfeb1bc)); by == 0) { // 0x519038
            Branch(2);
            average = kDefaultAverage;
        }
        else {
            Branch(3);
            average = Divide(S(Dword(0xfeb1c0)), by); // 0x519040
        }
        workersC = count * U(average);
        if (rows == 0) { // 0x519054
            Branch(4);
        }
        else {
            Branch(5);
            SetFixedDword(rows + 0x3c, count);   // 0x519058
            SetFixedDword(rows + 0x40, workersC); // 0x51905b
        }
    }

    if (Dword(0x91eb28) == 0) { // 0x519064
        Branch(6);
    }
    else {
        Branch(7);
        u32 figures = CountFigures(0x4c, 3); // 0x519079
        figures += Dword(0xfe91ac);           // 0x519082
        const u32 places = Dword(0x91eb28);   // 0x519087: read again
        s32 year = S(figures * 200u);
        const s32 most = S(places * 1400u);
        if (year < most) { // 0x5190ac
            Branch(8);
        }
        else {
            Branch(9);
            year = most;
        }
        figuresA = U(year / 12); // 0x5190b0 .. 0x5190be
        if (rows == 0) {         // 0x5190c6
            Branch(10);
        }
        else {
            Branch(11);
            SetFixedDword(rows + 0x1e0, places);   // 0x5190ca
            SetFixedDword(rows + 0x1e4, figuresA); // 0x5190d0
        }
    }

    if (const u32 count = Dword(0x91ead0); count == 0) { // 0x5190de
        Branch(12);
    }
    else {
        Branch(13);
        s32 average;
        if (const s32 by = S(Dword(0xfeb1c8)); by == 0) { // 0x5190e8
            Branch(14);
            average = kDefaultAverage;
        }
        else {
            Branch(15);
            average = Divide(S(Dword(0xfeb1cc)), by); // 0x5190f0
        }
        workersB = count * U(average);
        if (rows == 0) { // 0x519104
            Branch(16);
        }
        else {
            Branch(17);
            SetFixedDword(rows + 0x28, count);   // 0x519106
            SetFixedDword(rows + 0x2c, workersB); // 0x519109
        }
    }

    if (const u32 count = Dword(0x91eacc); count == 0) { // 0x519114
        Branch(18);
    }
    else {
        Branch(19);
        s32 average;
        if (const s32 by = S(Dword(0xfeb508)); by == 0) { // 0x51911e
            Branch(20);
            average = kDefaultAverage;
        }
        else {
            Branch(21);
            average = Divide(S(Dword(0xfeb50c)), by); // 0x519126
        }
        workersA = count * U(average);
        if (rows == 0) { // 0x51913a
            Branch(22);
        }
        else {
            Branch(23);
            SetFixedDword(rows + 0x14, count);   // 0x51913e
            SetFixedDword(rows + 0x18, workersA); // 0x519141
        }
    }

    if (Dword(0x91ead8) == 0) { // 0x51914a
        Branch(24);
    }
    else {
        Branch(25);
        const u32 figures = CountFigures(0x32, -1); // 0x51915f
        const u32 places = Dword(0x91ead8);         // 0x519164: read again
        s32 year = S(figures * 100u);
        const s32 most = S(places * 800u);
        if (year < most) { // 0x519182
            Branch(26);
        }
        else {
            Branch(27);
            year = most;
        }
        figuresB = U(year / 12); // 0x519186 .. 0x519194
        if (rows == 0) {         // 0x51919c
            Branch(28);
        }
        else {
            Branch(29);
            SetFixedDword(rows + 0x50, places);   // 0x5191a0
            SetFixedDword(rows + 0x54, figuresB); // 0x5191a3
        }
    }

    if (const u32 units = Dword(0x91eb78); units == 0) { // 0x5191ae
        Branch(30);
    }
    else {
        Branch(31);
        const u32 places = Dword(0x782be0); // 0x5191b0
        s32 year = S(units * 100u);
        const s32 most = S(places * 800u);
        if (year < most) { // 0x5191ca
            Branch(32);
        }
        else {
            Branch(33);
            year = most;
        }
        fromUnits = U(year / 12); // 0x5191ce .. 0x5191dc
        if (rows == 0) {       // 0x5191e4
            Branch(34);
        }
        else {
            Branch(35);
            SetFixedDword(rows + 0xa0, places); // 0x5191e8: the places here too, not the units
            SetFixedDword(rows + 0xa4, fromUnits); // 0x5191ee
        }
    }

    if (S(Dword(kBuildingsInUse)) < 1) { // 0x519200
        Branch(36);
    }
    else {
        Branch(37);
        for (s32 n = 1;;) {
            const u32 building = Rec(U(n));
            do {
                if (Byte(building + kState) != 1) { // 0x51920f
                    Branch(38);
                    break;
                }
                Branch(39);
                // 0x519217
                const u32 farm = U(core::site::Function<SelfOneFn>(kBuildingIsFarmSite)(Object(kFields), n));
                if ((farm & 0xffu) == 0) { // 0x51921e
                    Branch(40);
                    break;
                }
                Branch(41);
                const u32 field = U(Function<SelfOneFn>(kBuildingIsField)(Object(kFields), n)); // 0x519226
                if ((field & 0xffu) == 0) { // 0x51922d
                    Branch(42);
                    break;
                }
                Branch(43);
                const u32 crop = Byte(building + kCrop);           // 0x519231
                if (FixedSignedWord(kCropClosed + crop * 2) != 0) { // 0x51923d
                    Branch(44);
                    break;
                }
                Branch(45);
                const u32 yield = U(Function<SelfTwoFn>(kOrchardYieldPercent)(Object(kFields), n, 0)); // 0x519247
                const u32 income = U(S(yield << 6) / 10); // 0x51924e .. 0x519264
                fields += income;
                if (rows == 0) { // 0x51926e
                    Branch(46);
                    break;
                }
                Branch(47);
                const u32 row = rows + crop * kRow;                                      // 0x519277
                SetFixedDword(row + kRowCount, FixedDword(row + kRowCount) + 1);         // 0x51927a
                SetFixedDword(row + kRowIncome, FixedDword(row + kRowIncome) + income);  // 0x519281
            } while (false);
            const s32 last = S(Dword(kBuildingsInUse)); // 0x519284
            ++n;
            if (n <= last) { // 0x519292
                Branch(48);
                continue;
            }
            Branch(49);
            break;
        }
    }

    for (u32 good = 0;;) {
        ++good;
        if (good > 8) { // 0x5192a0
            Branch(50);
            break;
        }
        Branch(51);
        Branch(52);      // 0x5192a4
        if (rows == 0) { // 0x5192b0
            Branch(53);
            continue;
        }
        Branch(54);
        const u32 row = rows + good * kRow;
        SetFixedDword(row + kRowShare, Share(row + kRowIncome));     // 0x5192b8 .. 0x5192cb
        SetFixedDword(row + kRowTradeShare, Share(row + kRowTrade)); // 0x5192ce .. 0x5192e4
        if (good != 3) { // 0x5192e7
            Branch(55);
            continue;
        }
        Branch(56);
        SetFixedDword(rows + 0x1e8, Share(rows + 0x1e4)); // 0x5192e9 .. 0x5192ff
    }
    return S(figuresA + trade + fromUnits + figuresB + fields + workersA + workersB + workersC); // 0x51931f .. 0x519336
}

// 0x5194d0. Marks: 0, 1 0x4e5ef0 answers 0 (0x5194f8).
int __cdecl IncomeRatioFull()
{
    for (u32 i = 0; i < kIncomeDwords; ++i) { // 0x5194e3
        SetDword(kIncomeTable + i * 4, 0);
    }
    const u32 income = U(Function<OneFn>(kCityIncomeEstimate)(static_cast<int>(kIncomeTable))); // 0x5194e5
    const s32 whole = Function<NoneFn>(kConst25)();                                            // 0x5194ef
    if (whole == 0) {                                                                          // 0x5194f8
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 cost = U(Function<NoneFn>(kBuilding85CostShare)()); // 0x5194fa
    return Divide(S((income - cost) * 100u), whole);             // 0x5194ff .. 0x51950b
}

// 0x519550. The cost is asked for also when the population's quarter is 0. Marks: 0, 1 it is 0 (0x51956e).
int __cdecl IncomeRatioPeople()
{
    const s32 people = Function<NoneFn>(kPercent25OfPopulation)();   // 0x519552
    const u32 income = U(Function<OneFn>(kCityIncomeEstimate)(0));   // 0x51955b
    const u32 cost = U(Function<NoneFn>(kBuilding85CostShare)());    // 0x519565
    if (people == 0) {                                               // 0x51956e
        Branch(0);
        return 0;
    }
    Branch(1);
    return Divide(S((income - cost) * 100u), people); // 0x519570 .. 0x51957a
}

// 0x519590. No conditional jump.
int __thiscall IncomeRatiosRefresh(void *self)
{
    const u32 city = static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
    SetFixedDword(city + 0x2c90, U(Function<NoneFn>(kIncomeRatioFull)())); // 0x519593, 0x519598
    const s32 people = Function<NoneFn>(kIncomeRatioPeople)();             // 0x51959e
    SetFixedDword(city + 0x2c94, U(people));                               // 0x5195a3
    return people;
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// The game's own addresses and counts (core/reimpl moves them when the tables move).
constexpr DWORD kBuildingsAt = kBuildingTable.address, kBuildingsSize = kBuildingTable.size;
constexpr DWORD kBuildingsCount = kBuildingTable.count;

const Region kTaxWrites[] = {{kBuildingsAt + kTimesFour, 1, kBuildingsSize, kBuildingsCount},
                             {kBuildingsAt + kTaxOwed, 4, kBuildingsSize, kBuildingsCount},
                             {kTreasury, 4},
                             {kPeopleByLevel, kLevels * 4},
                             {kTaxedLow, 16},
                             {kTakenShare, 20},
                             {kTaxLow, 16}};
// The trade income of the goods 1 .. 8.
const Region kTradeWrites[] = {{kIncomeTable + kRow + kRowTrade, 4, kRow, 8}};
// The table for any crop byte (its last row's count and income), and the dword two of the callees declare without
// writing it (0x91ea0c: core/reimpl gives a stateful registration that writes nothing a region all the same).
constexpr DWORD kIncomeBytes = 255 * kRow + 8;
constexpr DWORD kUnwritten = 0x91ea0c;
const Region kIncomeWrites[] = {{kIncomeTable, kIncomeBytes}, {kUnwritten, 4}};
constexpr DWORD kRatios = 0xfe6a58 + 0x2c90;
const Region kRatiosWrites[] = {{kIncomeTable, kIncomeBytes}, {kUnwritten, 4}, {kRatios, 8}};

const Callee kTaxCallees[] = {Twice(kHouseModelValueSite)};
const Callee kTradeCallees[] = {Twice(kBuildingCostSite)};
const Callee kIncomeCallees[] = {Ours(kTradeIncomeEstimate), Ours(kFigureCountType),     Twice(kBuildingIsFarmSite),
                                 Ours(kBuildingIsField),     Ours(kOrchardYieldPercent), Ours(kConst25)};
const Callee kFullCallees[] = {Ours(kCityIncomeEstimate), Ours(kConst25), Ours(kBuilding85CostShare)};
const Callee kPeopleCallees[] = {Ours(kPercent25OfPopulation), Ours(kCityIncomeEstimate), Ours(kBuilding85CostShare)};
const Callee kRatiosCallees[] = {Ours(kIncomeRatioFull), Ours(kIncomeRatioPeople)};

} // namespace

const Replaced kHouseTaxMonth{"house_tax_month", 0x488250, {0x51, 0x53, 0x55, 0x56, 0x57, 0x33, 0xdb, 0xb9}, Cdecl(0),
                              Stateful(&HouseTaxMonth, kTaxWrites), Calls(kTaxCallees), Branches(34)};
const Replaced kTradeIncomeEstimate{"trade_income", 0x518e40, {0x83, 0xec, 0x08, 0x8b, 0x0d, 0xf0, 0xeb, 0x91},
                                    Cdecl(1), Stateful(&TradeIncomeEstimate, kTradeWrites), Calls(kTradeCallees),
                                    Branches(28)};
const Replaced kCityIncomeEstimate{"city_income", 0x518ff0, {0x83, 0xec, 0x20, 0x53, 0x55, 0x56, 0x8b, 0x74},
                                   Cdecl(1), Stateful(&CityIncomeEstimate, kIncomeWrites), Calls(kIncomeCallees),
                                   Branches(57)};
const Replaced kIncomeRatioFull{"income_ratio_full", 0x5194d0, {0x56, 0x57, 0xb9, 0xb4, 0x00, 0x00, 0x00, 0x33},
                                Cdecl(0), Stateful(&IncomeRatioFull, kIncomeWrites), Calls(kFullCallees),
                                Branches(2)};
const Replaced kIncomeRatioPeople{"income_ratio_ppl", 0x519550, {0x56, 0x57, 0xe8, 0xc9, 0xff, 0xff, 0xff, 0x6a},
                                  Cdecl(0), Stateful(&IncomeRatioPeople, kIncomeWrites), Calls(kPeopleCallees),
                                  Branches(2)};
const Replaced kIncomeRatiosRefresh{"income_ratios", 0x519590, {0x56, 0x8b, 0xf1, 0xe8, 0x38, 0xff, 0xff, 0xff},
                                    Thiscall(0), Stateful(&IncomeRatiosRefresh, kRatiosWrites), Calls(kRatiosCallees),
                                    Branches(0)};

} // namespace zeus::reimpl
