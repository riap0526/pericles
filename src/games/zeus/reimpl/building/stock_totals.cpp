// The city's stocks of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57):
// the storage buildings' ledgers and the food, written from its disassembly.
//
// Every conditional jump of the original has a branch mark on each of its sides here, and each distinct target of a
// jump table one mark; a side the original's own code can never take has none, with the reason at the function. The
// comment at each mark gives the original's address. Reads and writes have the original's width, order and number; the
// arithmetic is kept in 32 bits. A building's fields are counted from where the building table is now. The storage
// records lie right before that table and do not move: they are read at their address as it is, whatever the record's
// number (core/hook/site.h AtFixed). eax is returned whole, as the original leaves it; ecx, edx and the flags are not
// reproduced.
#include "games/zeus/reimpl/building/stock_totals.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/tile_search.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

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
s32 SignedWord(u32 address) // sign-extended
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

using NoneFn = int(__cdecl *)();
using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using ThreeFn = int(__cdecl *)(int a, int b, int c);

constexpr DWORD kLastStorage = 0x91ebf0;     // dword, signed: the last storage record's number
constexpr DWORD kHighestBuilding = 0x91ebf8; // dword, signed: the last building's number
// The storage records: 0x10c bytes each from 0x9214f8 (it does not move).
constexpr DWORD kStorageRecords = 0x9214f8, kStorageRecordSize = 0x10c;
constexpr DWORD kRecordBuilding = 4; // word, signed: its building
constexpr DWORD kRecordInUse = 8;     // byte
constexpr u32 kClearedGoods = 23;     // of each ledger (0x488c4a)

constexpr DWORD kFreeFood = 0x902c0c;  // dword: not 0 when food never runs out
constexpr DWORD kFoodTable = 0xfeb088; // 9 dwords: the first is only cleared, then the eight foods
constexpr u32 kFoods = 8;
constexpr DWORD kFoodSum = 0xfe93c4;    // dword
constexpr DWORD kFoodMonths = 0xfe9570; // dword
constexpr DWORD kFoodEaters = 0xfeaffc; // dword

// The building's fields.
constexpr DWORD kState = 0x00;     // byte: 1 in use
constexpr DWORD kSize = 0x03;      // byte: how many tiles wide
constexpr DWORD kHouseSize = 0x05; // byte: not 0 for a house
constexpr DWORD kTileX = 0x06;     // word, signed
constexpr DWORD kTileY = 0x08;     // word, signed
constexpr DWORD kType = 0x10;      // word, signed
constexpr DWORD kGood = 0x12;      // word, signed: a space's good
constexpr DWORD kMainRoad = 0x18;  // word: not 0 on the main building of a type 0x3d with a road
constexpr DWORD kPeople = 0x1c;    // word
constexpr DWORD kNext = 0x3a;      // word, signed: the next space
constexpr DWORD kLoads = 0x3c;     // word, signed: a space's loads
constexpr DWORD kRoad = 0x44;      // byte
constexpr DWORD kHouseStock = 0x54; // words, signed: a house's stocks
constexpr DWORD kStallFood = 0x56;  // word: a food stall's stock (types 0x3f and 0x40)
constexpr DWORD kGranaryStock = 0x58; // eight words, signed: a granary's foods

} // namespace

// 0x488c30. The building's type is only read again after the first road question (0x488d33), which writes nothing but
// 0xf13940 and 0xf13944, so there it is 0x3a or 0x3e: 0x488d42 is never taken and 0x488d4c always is (no marks on the
// other sides). Marks: 0, 1 more goods to clear (0x488c4f); 2, 3 no storage records (0x488c62); 4, 5 the record not in
// use (0x488c73); 6, 7 no building (0x488c7f); 8, 9 the building not in use (0x488c9b); 10, 11 type 0x3a (0x488cac);
// 12, 13 type 0x3e (0x488cb2); 14, 15 not type 0x3d (0x488cb8); 16, 17 its main building's +0x18 is 0 (0x488ce9); 18,
// 19 no road at its size (0x488d28); 20, 21 type 0x3a (0x488d3d); 22 above 0x3c (0x488d42); 23 up to 0x3e (0x488d4c);
// 24, 25 no road at 3 or 4 tiles either (0x488d6e); 26, 27 +0x44 is 0 (0x488d7d); 28, 29 no spaces (0x488d88); 30, 31
// the space not in use (0x488da0); 32, 33 not of type 0x3b (0x488daa); 34, 35 it holds no good (0x488dcf); 36, 37 one
// more space (0x488def); 38, 39 more records (0x488e08).
int __cdecl StoragesAccessTotals()
{
    const ThreeFn road = core::site::Function<ThreeFn>(kRoadAccessSite);
    for (u32 good = 0;;) { // 0x488c39
        SetDword(kCityStockGranary + good * 4, 0);
        SetDword(kCityStockStorehouse + good * 4, 0);
        SetDword(kCityStockOther + good * 4, 0);
        ++good;
        if (good < kClearedGoods) { // 0x488c4f
            Branch(0);
            continue;
        }
        Branch(1);
        break;
    }
    s32 n = 1;                       // [esp + 0x10]
    if (S(Dword(kLastStorage)) < n) { // 0x488c62
        Branch(2);
        return n;
    }
    Branch(3);
    const u32 table = kBuildingTable;
    u32 record = kStorageRecords + kStorageRecordSize; // ebp less 4
    for (;;) {
        do {
            if (*AtFixed<volatile u8>(record + kRecordInUse) == 0) { // 0x488c73
                Branch(4);
                break;
            }
            Branch(5);
            const s32 building = static_cast<s16>(*AtFixed<volatile u16>(record + kRecordBuilding)); // edi: 0x488c79
            if (building == 0) {                                                                      // 0x488c7f
                Branch(6);
                break;
            }
            Branch(7);
            const u32 at = table + U(building) * kBuildingTable.size;
            if (Byte(at + kState) != 1) { // 0x488c9b
                Branch(8);
                break;
            }
            Branch(9);
            const u16 type = Word(at + kType); // 0x488ca1
            bool own = true;                   // the road question is about the building itself
            if (type == 0x3a) {                // 0x488cac
                Branch(10);
            }
            else {
                Branch(11);
                if (type == 0x3e) { // 0x488cb2
                    Branch(12);
                }
                else {
                    Branch(13);
                    if (type != 0x3d) { // 0x488cb8
                        Branch(14);
                        break;
                    }
                    Branch(15);
                    own = false;
                }
            }
            if (!own) {
                const s32 mainBuilding = core::reimpl::Function<OneFn>(kBuildingMain)(building); // 0x488cbf
                const u32 mainAt = table + U(mainBuilding) * kBuildingTable.size;
                SetByte(mainAt + kRoad, 0);          // 0x488cd6
                SetByte(at + kRoad, 0);              // 0x488cdc
                if (Word(mainAt + kMainRoad) == 0) { // 0x488ce9
                    Branch(16);
                }
                else {
                    Branch(17);
                    SetByte(mainAt + kRoad, 1); // 0x488cef
                    SetByte(at + kRoad, 1);     // 0x488cf6
                }
            }
            else {
                SetByte(at + kRoad, 0);                // 0x488cff
                const s32 y = SignedWord(at + kTileY); // 0x488d07
                const s32 size = Byte(at + kSize);     // 0x488d0e
                const s32 x = SignedWord(at + kTileX); // 0x488d14
                if (road(x, y, size) != 0) {           // 0x488d28
                    Branch(19);
                    SetByte(at + kRoad, 1); // 0x488d2a
                }
                else {
                    Branch(18);
                    const s32 again = SignedWord(at + kType); // 0x488d33
                    s32 tiles = 3;                            // 0x488d4e
                    if (again == 0x3a) {                      // 0x488d3d
                        Branch(20);
                    }
                    else {
                        Branch(21);
                        if (again > 0x3c) { // 0x488d42: always (see above)
                            Branch(22);
                            if (again <= 0x3e) { // 0x488d4c: always
                                Branch(23);
                                tiles = 4;
                            }
                        }
                    }
                    const s32 x2 = SignedWord(at + kTileX); // 0x488d53
                    const s32 y2 = SignedWord(at + kTileY); // 0x488d5b
                    if (road(x2, y2, tiles) == 0) {         // 0x488d6e
                        Branch(24);
                    }
                    else {
                        Branch(25);
                        SetByte(at + kRoad, 2); // 0x488d70
                    }
                }
            }
            if (Byte(at + kRoad) == 0) { // 0x488d7d
                Branch(26);
                break;
            }
            Branch(27);
            s32 space = SignedWord(at + kNext); // 0x488d7f
            if (space <= 0) {                   // 0x488d88
                Branch(28);
                break;
            }
            Branch(29);
            for (;;) {
                const u32 spaceAt = table + U(space) * kBuildingTable.size;
                if (Byte(spaceAt + kState) != 1) { // 0x488da0
                    Branch(30);
                }
                else {
                    Branch(31);
                    if (Word(spaceAt + kType) != 0x3b) { // 0x488daa
                        Branch(32);
                    }
                    else {
                        Branch(33);
                        SetByte(spaceAt + kRoad, Byte(at + kRoad)); // 0x488db8, 0x488dbf
                        const s32 good = SignedWord(spaceAt + kGood); // 0x488dc5
                        if (good == 0) {                              // 0x488dcf
                            Branch(34);
                        }
                        else {
                            Branch(35);
                            const s32 loads = SignedWord(spaceAt + kLoads);                         // 0x488dd1
                            core::reimpl::Function<ThreeFn>(kCityStockAdd)(good, loads, building); // 0x488dde
                        }
                    }
                }
                space = SignedWord(spaceAt + kNext); // 0x488de6
                if (space > 0) {                     // 0x488def
                    Branch(36);
                    continue;
                }
                Branch(37);
                break;
            }
        } while (false);
        const s32 count = S(Dword(kLastStorage)); // 0x488df5
        ++n;
        record += kStorageRecordSize;
        if (n <= count) { // 0x488e08
            Branch(38);
            continue;
        }
        Branch(39);
        return n;
    }
}

// 0x48b0d0. The houses' stocks go into locals that only decide whether a food's total is added to the sum, and the
// total is added there also when it is not 0 whatever they are: what is skipped is adding 0. The houses' loop runs its
// index over 0 .. 7: 0x48b1c5 is never taken and the jump table's entries 8 .. 0x15 are never used (0x48b200, 0x48b207,
// 0x48b20e, 0x48b215, 0x48b21c, 0x48b223, 0x48b22a; no marks). Marks: 0, 1 no buildings (0x48b0e4); 2, 3 not in use
// (0x48b0f9); 4, 5 type 0x3f (0x48b102); 6, 7 not type 0x40 (0x48b108); 8, 9 0x902c0c is 0 (0x48b10c); 10, 11 more
// buildings (0x48b118); 12, 13 no buildings (0x48b147); 14, 15 not in use (0x48b15a); 16, 17 no granary (0x48b164);
// 18, 19 no road by it (0x48b17e); 20, 21 more foods (0x48b19f); 22, 23 no house (0x48b1ab); 24, 25 no people
// (0x48b1b6); 26 within the jump table (0x48b1c5); 27 .. 34 its targets for the indices 0 .. 7 (0x48b1c7); 35, 36 more
// foods (0x48b244); 37, 38 more buildings (0x48b25e); 39, 40 a food's total not 0 (0x48b272); 41, 42 none in the houses
// either (0x48b27a); 43, 44 more foods (0x48b288); 45, 46 people need food (0x48b299); 47, 48 0x902c0c is 0 (0x48b2c3).
int __cdecl FoodTotalsRefresh()
{
    const u32 table = kBuildingTable;
    s32 highest = S(Dword(kHighestBuilding)); // edx
    if (highest < 1) {                        // 0x48b0e4
        Branch(0);
    }
    else {
        Branch(1);
        const u32 freeFood = Dword(kFreeFood); // esi: 0x48b0e6
        u32 at = table + kBuildingTable.size;
        for (s32 left = highest;;) {
            if (Byte(at + kState) != 1) { // 0x48b0f9
                Branch(2);
            }
            else {
                Branch(3);
                const u16 type = Word(at + kType); // 0x48b0fb
                bool stall = true;
                if (type == 0x3f) { // 0x48b102
                    Branch(4);
                }
                else {
                    Branch(5);
                    if (type != 0x40) { // 0x48b108
                        Branch(6);
                        stall = false;
                    }
                    else {
                        Branch(7);
                    }
                }
                if (stall) {
                    if (freeFood == 0) { // 0x48b10c
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        SetWord(at + kStallFood, 0xc8); // 0x48b10e
                    }
                }
            }
            at += kBuildingTable.size;
            --left;
            if (left != 0) { // 0x48b118
                Branch(10);
                continue;
            }
            Branch(11);
            break;
        }
        highest = S(Dword(kHighestBuilding)); // 0x48b11a
    }
    u32 houses[kFoods] = {}; // [esp + 0x14] .. [esp + 0x33]
    for (u32 i = 0; i < 9; ++i) { // 0x48b139: the table cleared
        SetDword(kFoodTable + i * 4, 0);
    }
    SetDword(kFoodSum, 0);    // 0x48b13b
    SetDword(kFoodMonths, 0); // 0x48b140
    if (highest < 1) {        // 0x48b147
        Branch(12);
    }
    else {
        Branch(13);
        u32 at = table + kBuildingTable.size;
        for (s32 n = 1;;) {
            do {
                if (Byte(at + kState) != 1) { // 0x48b15a
                    Branch(14);
                    break;
                }
                Branch(15);
                if (Word(at + kType) == 0x39) { // 0x48b164
                    Branch(17);
                    SetByte(at + kRoad, 0);                                              // 0x48b166
                    const s32 y = SignedWord(at + kTileY);                               // 0x48b16a
                    const s32 x = SignedWord(at + kTileX);                               // 0x48b16e
                    if (core::reimpl::Function<TwoFn>(kRoadAccess4)(x, y) == 0) { // 0x48b17e
                        Branch(18);
                        break;
                    }
                    Branch(19);
                    SetByte(at + kRoad, 1); // 0x48b184
                    for (u32 food = 0;;) {
                        const u32 stock = U(SignedWord(at + kGranaryStock + food * 2));                  // 0x48b18f
                        SetDword(kFoodTable + 4 + food * 4, Dword(kFoodTable + 4 + food * 4) + stock); // 0x48b192
                        ++food;
                        if (food < kFoods) { // 0x48b19f
                            Branch(20);
                            continue;
                        }
                        Branch(21);
                        break;
                    }
                    break;
                }
                Branch(16);
                if (Byte(at + kHouseSize) == 0) { // 0x48b1ab
                    Branch(22);
                    break;
                }
                Branch(23);
                if (Word(at + kPeople) == 0) { // 0x48b1b6
                    Branch(24);
                    break;
                }
                Branch(25);
                for (u32 food = 0;;) {
                    Branch(26);         // 0x48b1c5: never past the table (see above)
                    u32 slot = 0;       // eax
                    switch (food) {     // 0x48b1c7
                    case 0:             // 0x48b1eb
                        Branch(27);
                        slot = 5;
                        break;
                    case 1: // 0x48b1f2
                        Branch(28);
                        slot = 6;
                        break;
                    case 2: // 0x48b1e4
                        Branch(29);
                        slot = 4;
                        break;
                    case 3: // 0x48b1dd
                        Branch(30);
                        slot = 3;
                        break;
                    case 4: // 0x48b1d6
                        Branch(31);
                        slot = 2;
                        break;
                    case 5: // 0x48b1d2
                        Branch(32);
                        slot = 1;
                        break;
                    case 6: // 0x48b1ce
                        Branch(33);
                        slot = 0;
                        break;
                    default: // 7: 0x48b1f9
                        Branch(34);
                        slot = 7;
                        break;
                    }
                    houses[food] += U(SignedWord(at + kHouseStock + slot * 2)); // 0x48b232, 0x48b23a
                    ++food;
                    if (food < kFoods) { // 0x48b244
                        Branch(35);
                        continue;
                    }
                    Branch(36);
                    break;
                }
            } while (false);
            highest = S(Dword(kHighestBuilding)); // 0x48b24a
            ++n;
            at += kBuildingTable.size;
            if (n <= highest) { // 0x48b25e
                Branch(37);
                continue;
            }
            Branch(38);
            break;
        }
    }
    for (u32 food = 0;;) {
        const u32 total = Dword(kFoodTable + 4 + food * 4); // 0x48b26a
        bool add = true;
        if (total != 0) { // 0x48b272
            Branch(39);
        }
        else {
            Branch(40);
            if (houses[food] == 0) { // 0x48b27a
                Branch(41);
                add = false;
            }
            else {
                Branch(42);
            }
        }
        if (add) {
            SetDword(kFoodSum, Dword(kFoodSum) + total); // 0x48b27c
        }
        ++food;
        if (food < kFoods) { // 0x48b288
            Branch(43);
            continue;
        }
        Branch(44);
        break;
    }
    const s32 eaters = core::reimpl::Function<NoneFn>(kPercent25OfPopulation)(); // 0x48b28a
    SetDword(kFoodEaters, U(eaters));                                            // 0x48b293
    const s32 sum = S(Dword(kFoodSum));                                          // 0x48b29b, 0x48b2af
    if (eaters > 0) {                                                            // 0x48b299
        Branch(45);
        SetDword(kFoodMonths, U(sum / eaters)); // 0x48b2b5
    }
    else {
        Branch(46);
        SetDword(kFoodMonths, sum > 0 ? 1u : 0u); // 0x48b2a0 .. 0x48b2a7
    }
    const u32 freeFood = Dword(kFreeFood); // 0x48b2bc
    if (freeFood == 0) {                   // 0x48b2c3
        Branch(47);
    }
    else {
        Branch(48);
        SetDword(kFoodMonths, 0xc); // 0x48b2c5
    }
    return S(freeFood);
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// The game's own addresses and counts (core/reimpl moves them when the tables move).
constexpr DWORD kRecords = kBuildingTable.address, kRecordSize = kBuildingTable.size;
constexpr DWORD kRecordCount = kBuildingTable.count;

// The ledgers as city_stock_add declares them (36 goods each, though only 23 are cleared here: a space's good is not
// checked by either function), the buildings' road byte, and the two dwords of the road question.
static_assert(kCityStockStorehouse + kCityStockGoods * 4 == kCityStockGranary && kClearedGoods <= kCityStockGoods);
const Region kStorageWrites[] = {{kCityStockOther, kCityStockGoods * 4},
                                 {kCityStockStorehouse, 2 * kCityStockGoods * 4},
                                 {kRecords + kRoad, 1, kRecordSize, kRecordCount},
                                 {kRoadAccessResult, 8}};
const Region kFoodWrites[] = {{kFoodTable, 9 * 4},
                              {kFoodSum, 4},
                              {kFoodMonths, 4},
                              {kFoodEaters, 4},
                              {kRecords + kRoad, 1, kRecordSize, kRecordCount},
                              {kRecords + kStallFood, 2, kRecordSize, kRecordCount},
                              {kRoadAccessResult, 8}};

const Callee kStorageCallees[] = {Ours(kBuildingMain), Twice(kRoadAccessSite), Ours(kCityStockAdd)};
const Callee kFoodCallees[] = {Ours(kRoadAccess4), Ours(kPercent25OfPopulation)};

} // namespace

const Replaced kStoragesAccessTotals{"storages_totals", 0x488c30, {0x51, 0x53, 0xb8, 0xac, 0xb2, 0xfe, 0x00, 0x33},
                                     Cdecl(0), Stateful(&StoragesAccessTotals, kStorageWrites), Calls(kStorageCallees),
                                     Branches(40)};
const Replaced kFoodTotalsRefresh{"food_totals", 0x48b0d0, {0x8b, 0x15, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xec}, Cdecl(0),
                                  Stateful(&FoodTotalsRefresh, kFoodWrites), Calls(kFoodCallees), Branches(49)};

} // namespace zeus::reimpl
