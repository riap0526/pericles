// Nine small functions of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// around the houses and the population, written from its disassembly.
//
// Every game variable is reached through At with the game's addresses (the table of the types without a bonus, which
// does not move, through AtFixed: core/hook/site.h); a building's or a figure's fields through the table's current
// place (it may have moved), and the walk over the houses ends at the table's current count. The arithmetic is kept
// in 32 bits as the original's (a number below 0 is used where the original uses it). Writes are made in the width,
// order and number the original makes them. eax is returned whole, as the original leaves it: the four functions
// that set only al keep in the rest what the original's own arithmetic or callee left there; ecx, edx and the flags
// are not reproduced. Each conditional jump of the original has a mark on either side: the even mark where the jump
// is taken, the odd one where it falls through.
#include "games/zeus/reimpl/population_houses.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/storage_goods.h"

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
using s64 = std::int64_t;
using u64 = std::uint64_t;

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
constexpr s32 SignedWord(u16 v)
{
    return static_cast<s16>(v);
}

// The city's numbers (the saved game's block of city data).
constexpr DWORD kPopulationNow = 0xfe6a7c;     // dword: the population
constexpr DWORD kPopulationTop = 0xfeb0ec;     // dword: the highest population (0x566930 writes it)
constexpr DWORD kMoodValueA = 0xfe6a70;        // dword, signed: the value the level is read from
constexpr DWORD kMoodValueB = 0xfe6a6c;        // dword, signed: the second one (above 30: level -1)
constexpr DWORD kPeopleLeft = 0xfe9150;        // dword: people who left the city
constexpr DWORD kYearsAverage = 0xfe9158;      // dword: the years' average population
constexpr DWORD kYearsSum = 0xfe915c;          // dword: the years' population, added up
constexpr DWORD kYearsCount = 0xfe9168;        // dword: how many years were added
constexpr DWORD kYearsPending = 0xfe916c;      // dword: cleared when a year was added
constexpr DWORD kHousesTakeCursor = 0xfe9170;  // dword: the house people last moved into
constexpr DWORD kHousesRemoveCursor = 0xfe9174; // word: the house people last moved out of (0x487020)

// A byte a building type: not 0 for the types that get no worker bonus.
constexpr DWORD kNoBonusTypes = 0xef60b0;
// The two god records whose sanctuary 0x4e9440 is asked about (a record is 52 bytes from 0xef5dd8: the 12th and
// 13th).
constexpr DWORD kMoodGod = 0xef6048;
constexpr DWORD kBonusGod = 0xef607c;

// The building's fields.
constexpr DWORD kState = 0x00;       // byte: 1 in use
constexpr DWORD kHouseSize = 0x05;   // byte: not 0 for a house
constexpr DWORD kType = 0x10;        // word, signed
constexpr DWORD kLevel = 0x12;       // word, signed: the house's level
constexpr DWORD kPeople = 0x1c;      // word, signed
constexpr DWORD kRoom = 0x1e;        // word: the room left
constexpr DWORD kEntry = 0x20;       // word, signed: above 0 for a house people can reach
constexpr DWORD kWalker = 0x2a;      // word, signed: the building's figure
constexpr DWORD kMark = 0x32;        // byte
constexpr DWORD kStaffNeed = 0x3c;   // word, signed
constexpr DWORD kWorkers = 0x40;     // word, signed
constexpr DWORD kBeingBuilt = 0xda;  // byte: not 0 while being built
// The figure's fields.
constexpr DWORD kFigureKind = 0x0a;  // byte
constexpr DWORD kFigureInUse = 0x0e; // byte
constexpr DWORD kFigureHome = 0x5a;  // word, signed: its building

constexpr DWORD kCapacityColumn = 0x11; // the column of house_model_value with a house level's capacity
constexpr DWORD kCostKind = 5;          // building_cost's second argument here

using TwoFn = int(__cdecl *)(int a, int b);
using OneFn = int(__cdecl *)(int a);
using NoneFn = int(__cdecl *)();
using SanctuaryFn = int(__thiscall *)(void *god);

void *Object(DWORD address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

// The high dword of a signed 32 x 32 product.
s32 MulHigh(s32 a, s32 b)
{
    return static_cast<s32>(static_cast<u32>(static_cast<u64>(static_cast<s64>(a) * b) >> 32));
}
// The original's signed division by a constant: the high half of the product with the magic number, shifted by 5
// with its sign, plus its sign bit (0x566dd7 .. 0x566deb with 0x51eb851f: by 100; 0x566e06 .. 0x566e1a with 0xae147ae1:
// by -100).
s32 MagicDivide(s32 magic, s32 dividend)
{
    const s32 high = MulHigh(magic, dividend) >> 5;
    return S(U(high) + (U(high) >> 31));
}
constexpr s32 kMagic100 = 0x51eb851f;
constexpr s32 kMagicMinus100 = static_cast<s32>(0xae147ae1u);

// A signed division in 32 bits, as the original's: a divisor of 0, and 0x80000000 divided by -1, fault there
// and here too. The quotient goes through a volatile so that the division is done before the stores that follow it
// (a fault must leave memory as the original's does: only what was written before its division).
s32 Divide(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division (no folding of the faulting cases)
    volatile s32 q = dividend / d;
    return q;
}

} // namespace

const core::site::Site kHousesRemoveSite{"houses_remove_people", 0x487020,
                                         {0x51, 0x53, 0x55, 0x0f, 0xbf, 0x2d, 0x74, 0x91}};

// 0x486ef0. The cursor has no lower check (a value below -1 reaches before the table, as in the original). The
// walk's count (0x486ffb) and the cursor's end (0x486f1a) are the table's count. Marks: 0, 1 no people left
// (0x486f13); 2, 3 the cursor before the end (0x486f20); 4, 5 not in use (0x486f3d); 6, 7 no size (0x486f4b); 8, 9
// +0x20 0 or below (0x486f59); 10, 11 no people (0x486f67); 12, 13 the flag 0 (0x486f7a); 14, 15 with the flag, a
// type below 9 (0x486f7f); 16, 17 with the flag, 14 or below (0x486f84); 18, 19 without it, below 9 (0x486f8b); 20,
// 21 without it, 14 or below (0x486f90); 22, 23 the room not above the people left (0x486fba); 24, 25 more houses
// (0x487004).
int __cdecl HousesTake(int people, int flag)
{
    const u32 count = kBuildingTable.Count();
    const u32 table = kBuildingTable;
    const TwoFn value = core::site::Function<TwoFn>(kHouseModelValueSite);
    const bool flagged = (U(flag) & 0xffu) != 0; // only its low byte is read (0x486f6d)
    s32 cursor = S(Dword(kHousesTakeCursor));    // ebp
    s32 left = people;                           // edi
    u32 total = 0;                               // [esp + 0x10]
    s32 n = 1;                                   // [esp + 0x14]
    for (;;) {
        if (left == 0) { // 0x486f13
            Branch(0);
            break;
        }
        Branch(1);
        ++cursor;
        if (cursor < S(count)) { // 0x486f20
            Branch(2);
        }
        else {
            Branch(3);
            cursor = 1;
        }
        const u32 at = U(cursor) * kBuildingTable.size + table;
        do {
            if (Byte(at + kState) != 1) { // 0x486f3d
                Branch(4);
                break;
            }
            Branch(5);
            if (Byte(at + kHouseSize) == 0) { // 0x486f4b
                Branch(6);
                break;
            }
            Branch(7);
            if (SignedWord(Word(at + kEntry)) <= 0) { // 0x486f59
                Branch(8);
                break;
            }
            Branch(9);
            if (SignedWord(Word(at + kPeople)) <= 0) { // 0x486f67
                Branch(10);
                break;
            }
            Branch(11);
            const s32 type = SignedWord(Word(at + kType)); // 0x486f73
            if (!flagged) {                               // 0x486f7a
                Branch(12);
                if (type < 9) { // 0x486f8b
                    Branch(18);
                }
                else {
                    Branch(19);
                    if (type <= 14) { // 0x486f90
                        Branch(20);
                        break;
                    }
                    Branch(21);
                }
            }
            else {
                Branch(13);
                if (type < 9) { // 0x486f7f
                    Branch(14);
                    break;
                }
                Branch(15);
                if (type <= 14) { // 0x486f84
                    Branch(16);
                }
                else {
                    Branch(17);
                    break;
                }
            }
            const s32 level = SignedWord(Word(at + kLevel)); // 0x486f92
            SetDword(kHousesTakeCursor, U(cursor));          // 0x486f9c
            const u32 capacity = U(value(level, S(kCapacityColumn))); // 0x486fa2
            const u16 had = Word(at + kPeople);                       // 0x486fa7
            const s32 room = S(capacity - U(SignedWord(had)));        // 0x486fb3
            if (room <= left) {                                       // 0x486fba
                Branch(22);
                SetWord(at + kPeople, static_cast<u16>(had + static_cast<u16>(room))); // 0x486fdb
                total += U(room);
                left = S(U(left) - U(room));
            }
            else {
                Branch(23);
                SetWord(at + kPeople, static_cast<u16>(had + static_cast<u16>(left))); // 0x486fc4
                total += U(left);
                left = 0;
            }
            SetWord(at + kRoom, static_cast<u16>(static_cast<u16>(capacity) - Word(at + kPeople))); // 0x486fe8
        } while (false);
        ++n;
        if (n < S(count)) { // 0x487004
            Branch(24);
            continue;
        }
        Branch(25);
        break;
    }
    return S(total);
}

// 0x566d40. Marks 0 .. 19: the steps of the level, each 2k where the value is not above the step (the jump taken),
// 2k + 1 where it is (0x566d4b, d57, d63, d6f, d7b, d87 on the first value at 90, 80, 70, 60, 50, 40; 0x566d94 the
// second at 30; 0x566d9e, daa, db5 the first at 20, 10, 0); 20, 21 no sanctuary (0x566dc8); 22, 23 the level 0 or
// below (0x566dcf); 24, 25 the level 0 (0x566dfe).
int __cdecl PopulationMoodChange()
{
    const s32 v = S(Dword(kMoodValueA)); // 0x566d40
    s32 level = 0;
    if (v > 90) { // 0x566d4b
        Branch(1);
        level = 6;
    }
    else if (Branch(0), v > 80) { // 0x566d57
        Branch(3);
        level = 4;
    }
    else if (Branch(2), v > 70) { // 0x566d63
        Branch(5);
        level = 3;
    }
    else if (Branch(4), v > 60) { // 0x566d6f
        Branch(7);
        level = 2;
    }
    else if (Branch(6), v > 50) { // 0x566d7b
        Branch(9);
        level = 1;
    }
    else if (Branch(8), v > 40) { // 0x566d87
        Branch(11);
        level = 0;
    }
    else if (Branch(10), S(Dword(kMoodValueB)) > 30) { // 0x566d94
        Branch(13);
        level = -1;
    }
    else if (Branch(12), v > 20) { // 0x566d9e
        Branch(15);
        level = -2;
    }
    else if (Branch(14), v > 10) { // 0x566daa
        Branch(17);
        level = -3;
    }
    else if (Branch(16), v > 0) { // 0x566db5
        Branch(19);
        level = -5;
    }
    else {
        Branch(18);
    }
    const u32 sanctuary = U(core::site::Function<SanctuaryFn>(kGodSanctuaryActiveSite)(Object(kMoodGod))); // 0x566dc1
    if ((sanctuary & 0xffu) == 0) { // 0x566dc8: only al is tested
        Branch(20);
    }
    else {
        Branch(21);
        level += 3;
    }
    if (level <= 0) { // 0x566dcf
        Branch(22);
        if (level >= 0) { // 0x566dfe: level 0, eax as the sanctuary test left it
            Branch(24);
            return S(sanctuary);
        }
        Branch(25);
        const s32 out = MagicDivide(kMagicMinus100, S(Dword(kPopulationNow) * U(level))); // 0x566e00 .. 0x566e1a
        const s32 taken = core::site::Function<TwoFn>(kHousesRemoveSite)(out, 0);      // 0x566e1d
        return core::reimpl::Function<OneFn>(kPopulationRemove)(taken);                 // 0x566e23
    }
    Branch(23);
    const s32 in = MagicDivide(kMagic100, S(Dword(kPopulationNow) * U(level))); // 0x566dd1 .. 0x566deb
    const s32 placed = core::reimpl::Function<TwoFn>(kHousesTake)(in, 0);      // 0x566dee
    return core::site::Function<OneFn>(kPopulationAddSite)(placed);            // 0x566df4
}

// 0x566e30. The sum is written before the division, which faults where the original's does (the years -1, or
// the years -2 with a sum of 0x80000000). Its end is a jump to 0x566930, which returns to our caller: its eax is
// returned.
int __cdecl PopulationYearAverage()
{
    const u32 sum = Dword(kYearsSum) + Dword(kPopulationNow); // 0x566e30 .. 0x566e3b
    const u32 years = Dword(kYearsCount) + 1u;                // 0x566e3d, 0x566e48
    SetDword(kYearsSum, sum);                                 // 0x566e43
    const s32 average = Divide(S(sum), S(years));             // 0x566e4a
    SetDword(kYearsPending, 0);                               // 0x566e4c
    SetDword(kYearsCount, years);                             // 0x566e56
    SetDword(kYearsAverage, U(average));                      // 0x566e5c
    return core::site::Function<NoneFn>(kPopulationHighestSite)(); // 0x566e61
}

// 0x567600.
int __cdecl PopulationLeave(int n)
{
    SetDword(kPeopleLeft, Dword(kPeopleLeft) + U(n));                // 0x567604 .. 0x56760d
    return core::reimpl::Function<OneFn>(kPopulationRemove)(n);      // 0x567613
}

// 0x48caf0. The type is a signed index into the byte table (not checked). Marks: 0, 1 the type's byte 0 (0x48cb10,
// the jump is taken on 0).
int __cdecl BuildingWorkerBonus(int building)
{
    const u32 at = U(building) * kBuildingTable.size + kBuildingTable;
    const s32 type = SignedWord(Word(at + kType)); // 0x48cb00
    // A table that is not moved: read where the game's code reads it, whatever the type (core/hook/site.h AtFixed).
    if (*core::site::AtFixed<volatile u8>(kNoBonusTypes + U(type)) != 0) { // 0x48cb08 .. 0x48cb10
        Branch(1);
        return 0;
    }
    Branch(0);
    const u32 sanctuary = U(core::site::Function<SanctuaryFn>(kGodSanctuaryActiveSite)(Object(kBonusGod))); // 0x48cb1a
    return (sanctuary & 0xffu) != 0 ? 2 : 1; // 0x48cb1f .. 0x48cb25: the answer's low byte alone; no jump
}

// 0x4e9750. No check of the number. eax: building * 35 (0x4e9754 .. 0x4e975d; the store scales it by 8).
int __cdecl BuildingMark16(int building)
{
    SetByte(U(building) * kBuildingTable.size + kBuildingTable + kMark, 0x16); // 0x4e9760
    return S(U(building) * 35u);
}

// 0x4e9770. Marks: 0, 1 not being built (0x4e978c).
int __cdecl BuildingWorkersFull(int building)
{
    const u32 at = U(building) * kBuildingTable.size + kBuildingTable;
    if (Byte(at + kBeingBuilt) != 0) { // 0x4e978c
        Branch(1);
        return SignedWord(Word(at + kWorkers)) >= 0 ? 1 : 0; // 0x4e978e .. 0x4e979f: no jump
    }
    Branch(0);
    const u32 cost = U(core::site::Function<TwoFn>(kBuildingCostSite)(SignedWord(Word(at + kType)), S(kCostKind))); // 0x4e97ac
    const s32 workers = SignedWord(Word(at + kWorkers)); // 0x4e97b1
    return S((cost & ~0xffu) | (workers >= S(cost) ? 1u : 0u)); // 0x4e97bf, 0x4e97c2: only al set
}

// 0x4f7030. Each way out sets only al; the rest of eax is what the original computed last: building * 7 (0x4f703c),
// with the word at +0x2a in its low half (0x4f704e), the figure's number * 0x184 (0x4f705a .. 0x4f7065), or the
// figure's +0x5a sign-extended (0x4f7081). Marks: 0, 1 +0x3c below 100 (0x4f704c); 2, 3 no figure (0x4f7058); 4, 5 the
// figure not in use (0x4f7070); 6, 7 of kind 4 (0x4f707b); 8, 9 of a kind not 0 (0x4f707f); 10, 11 this building's
// (0x4f708a).
int __thiscall BuildingWalkerValid(void * /*self*/, int building)
{
    const u32 n = U(building);
    const u32 seven = n * 7u;
    const u32 at = n * kBuildingTable.size + kBuildingTable;
    if (SignedWord(Word(at + kStaffNeed)) < 100) { // 0x4f7044, 0x4f704c
        Branch(0);
        return S(seven & ~0xffu); // 0x4f709b
    }
    Branch(1);
    const u16 w = Word(at + kWalker); // 0x4f704e
    if (SignedWord(w) <= 0) {         // 0x4f7058
        Branch(2);
        return S((seven & 0xffff0000u) | (w & 0xff00u) | 1u); // 0x4f7095
    }
    Branch(3);
    const u32 product = U(SignedWord(w)) * kFigureTable.size; // eax (0x4f705a .. 0x4f7065)
    const u32 figure = product + kFigureTable;
    u32 eax = product;
    bool clear = true;
    if (Byte(figure + kFigureInUse) == 0) { // 0x4f7070
        Branch(4);
    }
    else {
        Branch(5);
        const u8 kind = Byte(figure + kFigureKind); // 0x4f7072
        bool ask = false;
        if (kind == 4) { // 0x4f707b
            Branch(6);
            ask = true;
        }
        else {
            Branch(7);
            if (kind != 0) { // 0x4f707f
                Branch(8);
            }
            else {
                Branch(9);
                ask = true;
            }
        }
        if (ask) {
            eax = U(SignedWord(Word(figure + kFigureHome))); // 0x4f7081
            if (eax == n) {                                // 0x4f708a
                Branch(10);
                clear = false;
            }
            else {
                Branch(11);
            }
        }
    }
    if (!clear) {
        return S(eax & ~0xffu); // 0x4f709b
    }
    SetWord(at + kWalker, 0);      // 0x4f708c
    return S((eax & ~0xffu) | 1u); // 0x4f7095
}

// 0x4f7770. Marks: 0, 1 below 100 (0x4f7777); 2, 3 below 75 (0x4f7784); 4, 5 below 50 (0x4f7791).
int __thiscall ValueTier(void * /*self*/, int x)
{
    if (x >= 100) { // 0x4f7777
        Branch(1);
        return 2;
    }
    Branch(0);
    if (x >= 75) { // 0x4f7784
        Branch(3);
        return 1;
    }
    Branch(2);
    if (x >= 50) { // 0x4f7791
        Branch(5);
        return 1;
    }
    Branch(4);
    return 0;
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
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// The game's own addresses and counts (core/reimpl moves them when the tables move).
constexpr DWORD kBuildingsAt = kBuildingTable.address, kBuildingsSize = kBuildingTable.size;
constexpr DWORD kBuildingsCount = kBuildingTable.count;

// Every house's people and room, and the cursor.
const Region kTakeWrites[] = {{kBuildingsAt + kPeople, 4, kBuildingsSize, kBuildingsCount}, {kHousesTakeCursor, 4}};
// Those, the other cursor (a word, 0x487020), and what population_add and population_remove write (the population,
// and through 0x566930 the highest one). The two cursors lie next to each other: one region of 6 bytes covers both.
static_assert(kHousesRemoveCursor == kHousesTakeCursor + 4, "the region of the two cursors is not where they are");
const Region kMoodWrites[] = {{kBuildingsAt + kPeople, 4, kBuildingsSize, kBuildingsCount},
                              {kPopulationNow, 4},
                              {kHousesTakeCursor, 6},
                              {kPopulationTop, 4}};
const Region kYearWrites[] = {{kYearsAverage, 8}, {kYearsCount, 8}, {kPopulationTop, 4}};
const Region kLeaveWrites[] = {{kPopulationNow, 4}, {kPeopleLeft, 4}, {kPopulationTop, 4}};
// These two write nothing themselves and call originals that write nothing (0x4e9440, building_cost). They are
// registered as stateful all the same, because core/reimpl lets a pure registration call only pure replaced
// functions, not an original run in both sides. A stateful registration needs a region: a dword outside the saved
// game that only 0x48a580 writes (neither of these, nor their callees, reaches it), so declaring it changes nothing in
// what the comparison sees.
const Region kQueryWrites[] = {{kStorageGoodToGet, 4}};
const Region kMarkWrites[] = {{kBuildingsAt + kMark, 1, kBuildingsSize, kBuildingsCount}};
const Region kWalkerWrites[] = {{kBuildingsAt + kWalker, 2, kBuildingsSize, kBuildingsCount}};

const Callee kTakeCallees[] = {Twice(kHouseModelValueSite)};
const Callee kMoodCallees[] = {Twice(kGodSanctuaryActiveSite), Ours(kHousesTake), Twice(kPopulationAddSite),
                               Twice(kHousesRemoveSite), Ours(kPopulationRemove)};
const Callee kYearCallees[] = {Twice(kPopulationHighestSite)};
const Callee kLeaveCallees[] = {Ours(kPopulationRemove)};
const Callee kBonusCallees[] = {Twice(kGodSanctuaryActiveSite)};
const Callee kFullCallees[] = {Twice(kBuildingCostSite)};

} // namespace

const Replaced kHousesTake{"houses_take", 0x486ef0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x2d, 0x70}, Cdecl(2),
                           Stateful(&HousesTake, kTakeWrites), Calls(kTakeCallees), Branches(26)};
const Replaced kPopulationMoodChange{"pop_mood_change", 0x566d40, {0xa1, 0x70, 0x6a, 0xfe, 0x00, 0x56, 0x33, 0xf6},
                                     Cdecl(0), Stateful(&PopulationMoodChange, kMoodWrites), Calls(kMoodCallees),
                                     Branches(26)};
const Replaced kPopulationYearAverage{"pop_year_avg", 0x566e30, {0xa1, 0x5c, 0x91, 0xfe, 0x00, 0x8b, 0x0d, 0x7c},
                                      Cdecl(0), Stateful(&PopulationYearAverage, kYearWrites), Calls(kYearCallees),
                                      Branches(0)};
const Replaced kPopulationLeave{"pop_leave", 0x567600, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x50, 0x91}, Cdecl(1),
                                Stateful(&PopulationLeave, kLeaveWrites), Calls(kLeaveCallees), Branches(0)};
const Replaced kBuildingWorkerBonus{"worker_bonus", 0x48caf0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                    Cdecl(1), Stateful(&BuildingWorkerBonus, kQueryWrites), Calls(kBonusCallees),
                                    Branches(2)};
const Replaced kBuildingMark16{"bld_mark_16", 0x4e9750, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(1),
                               Stateful(&BuildingMark16, kMarkWrites), Branches(0)};
const Replaced kBuildingWorkersFull{"workers_full", 0x4e9770, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xcd},
                                    Cdecl(1), Stateful(&BuildingWorkersFull, kQueryWrites), Calls(kFullCallees),
                                    Branches(2)};
const Replaced kBuildingWalkerValid{"walker_valid", 0x4f7030, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8d, 0x04, 0xf5},
                                    Thiscall(1), Stateful(&BuildingWalkerValid, kWalkerWrites), Branches(12)};
const Replaced kValueTier{"value_tier", 0x4f7770, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x64, 0x7c}, Thiscall(1),
                          Pure(&ValueTier), Branches(6)};

} // namespace zeus::reimpl
