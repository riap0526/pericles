// Eleven of the daily and yearly jobs of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Every game variable is reached through At with the game's addresses; the buildings and the list of houses are read
// and written where those tables are now (they may have moved), and an address the original keeps in eax is that
// moved address too. The loops over the buildings run to the count in memory ([0x91ebf8]), as the original's do: the
// buildings written are 1 .. that count, which the game keeps within the table. Writes are made in the order and
// with the width the original makes them; eax is returned whole, as the original leaves it, except on the paths
// noted where the original leaves the caller's own eax; ecx, edx and the flags are not reproduced (no caller reads
// them).
#include "games/zeus/reimpl/house_day_jobs.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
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
void SetFixedWord(u32 address, u16 v)
{
    *AtFixed<volatile u16>(address) = v;
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

// A signed division in 32 bits, as the original's: 0x80000000 divided by -1 faults there and here too (the
// divisor is checked for 0 before). The quotient goes through a volatile so that the division is done before the
// store that follows it (a fault must leave memory as the original's does).
s32 Divide(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division (no folding of the faulting case)
    volatile s32 q = dividend / d;
    return q;
}

constexpr u32 kHighestBuilding = 0x91ebf8; // dword: buildings 1 .. this are looked at

// Fields of a building record (0x118 bytes).
constexpr u32 kState = 0x00;       // byte: 1 in use
constexpr u32 kSize = 0x03;        // byte
constexpr u32 kHouse = 0x05;       // byte: not 0 for a house
constexpr u32 kTile = 0x0c;        // dword: the grid offset of its first tile
constexpr u32 kType = 0x10;        // word
constexpr u32 kFigure2a = 0x2a;    // word
constexpr u32 kWater35 = 0x35;     // byte
constexpr u32 kWater3f = 0x3f;     // byte
constexpr u32 kTimerFlag = 0x85;   // byte
constexpr u32 kYearCount = 0x88;   // dword
constexpr u32 kDesirability = 0xce; // byte
constexpr u32 kNearWater = 0xd0;   // byte
constexpr u32 kTimer = 0x100;      // dword
constexpr u32 kWaterSource = 0x77; // byte

// The address of building number n where the building table is now (n as the original computes it, unchecked).
u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

// The seven service countdowns of 0x484d20, in the original's order.
constexpr u32 kServiceBytes[7] = {0x6c, 0x6d, 0x6f, 0x71, 0x70, 0x77, 0x78};

constexpr u32 kWaterCount = 0x91ec30;
constexpr u32 kDesirabilityGrid = 0xc9b4e8;    // signed bytes, one a tile
constexpr u32 kFootprintOffsets = 0x5f1560;    // rows of 6 entries of 8 bytes (the dword offset first)
constexpr u32 kFootprintRow = 0x30, kFootprintEntry = 8;
constexpr u32 kHouseCount = 0x91ec7c;
constexpr u32 kTimerCount = 0xfeb524;

constexpr u32 kGranaryFood = 0x91ec84;   // 9 dwords (the kinds 1 .. 8 are added to)
constexpr u32 kGranaryList = 0x91ed14;   // 50 dwords cleared; words written from here
constexpr u32 kGranaryListEnd = 0x91edd8; // the list's last place: written, not counted
constexpr u32 kGranaryCount = 0x91ede0;
constexpr u32 kStorageCount = 0x91ebf0;
constexpr u32 kStorageFirst = 0x921608; // storage record 1: building word at +0, flag at +4, kinds' bytes from +7
constexpr u32 kStorageSize = 0x10c;

constexpr u32 kCities = 0x8fbac0, kCitySize = 0x23c, kCityCount = 22, kCityYear = 0x85;
constexpr u32 kCitiesLoopEnd = kCities + kCityYear + kCityCount * kCitySize; // 0x8fec6d, the original's eax

constexpr u32 kYear94 = 0xfe9694, kYear98 = 0xfe9698, kYear9c = 0xfe969c, kYearA0 = 0xfe96a0, kYearA8 = 0xfe96a8;

} // namespace

// 0x484d20. Marks: 0, 1 no buildings (0x484d29); 2, 3 not in use (0x484d3d); 4, 5 not a house (0x484d46); 6 .. 19 the
// seven bytes, each 1 or below (even) or above (odd) (0x484d4d .. 0x484db7); 20, 21 more buildings (0x484dc9).
// With no buildings the original leaves the caller's eax, which is not had here: 0 is returned.
int __cdecl HouseServiceDecay()
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x484d20
    if (count < 1) {                              // 0x484d29
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = BuildingAt(1);
    for (u32 left = static_cast<u32>(count);;) {
        if (Byte(at + kState) != 1) { // 0x484d39
            Branch(2);
        }
        else {
            Branch(3);
            if (Byte(at + kHouse) == 0) { // 0x484d43
                Branch(4);
            }
            else {
                Branch(5);
                for (int k = 0; k < 7; ++k) {
                    const u32 field = at + kServiceBytes[k];
                    const u8 v = Byte(field);
                    if (v <= 1) { // unsigned
                        switch (k) {
                        case 0: Branch(6); break;
                        case 1: Branch(8); break;
                        case 2: Branch(10); break;
                        case 3: Branch(12); break;
                        case 4: Branch(14); break;
                        case 5: Branch(16); break;
                        default: Branch(18); break;
                        }
                        SetByte(field, 0);
                    }
                    else {
                        switch (k) {
                        case 0: Branch(7); break;
                        case 1: Branch(9); break;
                        case 2: Branch(11); break;
                        case 3: Branch(13); break;
                        case 4: Branch(15); break;
                        case 5: Branch(17); break;
                        default: Branch(19); break;
                        }
                        SetByte(field, static_cast<u8>(v - 1));
                    }
                }
            }
        }
        at += kBuildingTable.size; // 0x484dc3
        --left;
        if (left != 0) { // 0x484dc9
            Branch(20);
            continue;
        }
        Branch(21);
        break;
    }
    return S(at + 0x6c); // the original's pointer is at +0x6c of the record after the last
}

// 0x484ed0. Marks: 0, 1 no buildings (0x484ee6); 2, 3 not in use (0x484ef0); 4, 5 not a house (0x484ef4); 6, 7 +0x77
// is 0 (0x484eff); 8, 9 more buildings (0x484f0a). With no buildings the original leaves the caller's eax: 0 is
// returned.
int __cdecl HouseWaterFlagsReset()
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x484ed0
    SetDword(kWaterCount, 0);                     // 0x484ee0
    if (count < 1) {                              // 0x484ee6
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = BuildingAt(1);
    for (u32 left = static_cast<u32>(count);;) {
        if (Byte(at + kState) != 1) { // 0x484eed
            Branch(2);
        }
        else {
            Branch(3);
            if (Byte(at + kHouse) == 0) { // 0x484ef2
                Branch(4);
            }
            else {
                Branch(5);
                SetByte(at + kWater35, 0);        // 0x484ef6
                SetByte(at + kWater3f, 0);        // 0x484ef9
                if (Byte(at + kWaterSource) == 0) { // 0x484efc
                    Branch(6);
                }
                else {
                    Branch(7);
                    SetByte(at + kWater35, 1); // 0x484f01
                }
            }
        }
        at += kBuildingTable.size; // 0x484f04
        --left;
        if (left != 0) { // 0x484f0a
            Branch(8);
            continue;
        }
        Branch(9);
        break;
    }
    return S(at + kHouse);
}

// 0x4842a0. Marks: 0, 1 no buildings (0x4842ab); 2, 3 not in use (0x4842c9); 4, 5 size 1 (0x4842de); 6, 7 size 0
// (0x4842ef); 8, 9 a tile not above the highest so far (0x48430b); 10, 11 more tiles in the row (0x484313); 12, 13
// more rows (0x484321); 14, 15 +0xd0 is 0 (0x48432e); 16, 17 more buildings (0x484349). eax: the count with no
// buildings, else the loop's count, 0 at the end.
int __cdecl BuildingDesirabilityUpdate()
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x4842a0
    if (count < 1) {                              // 0x4842ab
        Branch(0);
        return count;
    }
    Branch(1);
    u32 at = BuildingAt(1);
    for (u32 left = static_cast<u32>(count);;) {
        if (Byte(at + kState) != 1) { // 0x4842c2
            Branch(2);
        }
        else {
            Branch(3);
            const u32 tile = Dword(at + kTile);  // 0x4842cb
            const u32 size = Byte(at + kSize);   // 0x4842d3
            u32 best;
            if (size == 1) { // 0x4842db
                Branch(4);
                best = FixedByte(kDesirabilityGrid + tile); // 0x4842e0
            }
            else {
                Branch(5);
                best = 0xffffd8f1u;  // -9999
                if (S(size) <= 0) { // 0x4842e8
                    Branch(6);
                }
                else {
                    Branch(7);
                    u32 row = kFootprintOffsets;
                    for (u32 rows = size;;) {
                        u32 entry = row;
                        for (u32 cols = size;;) {
                            const s32 v = static_cast<s8>(FixedByte(kDesirabilityGrid + (FixedDword(entry) + tile))); // 0x4842fe
                            if (v <= S(best)) { // 0x484309
                                Branch(8);
                            }
                            else {
                                Branch(9);
                                best = static_cast<u32>(v);
                            }
                            entry += kFootprintEntry; // 0x48430f
                            --cols;
                            if (cols != 0) { // 0x484313
                                Branch(10);
                                continue;
                            }
                            Branch(11);
                            break;
                        }
                        row += kFootprintRow; // 0x484319
                        --rows;
                        if (rows != 0) { // 0x484321
                            Branch(12);
                            continue;
                        }
                        Branch(13);
                        break;
                    }
                }
            }
            SetByte(at + kDesirability, static_cast<u8>(best)); // 0x484327
            if (Byte(at + kNearWater) == 0) {                   // 0x484329
                Branch(14);
            }
            else {
                Branch(15);
                SetByte(at + kDesirability, static_cast<u8>(best + 10)); // 0x484330
            }
        }
        at += kBuildingTable.size; // 0x48433a
        --left;
        if (left != 0) { // 0x484349
            Branch(16);
            continue;
        }
        Branch(17);
        break;
    }
    return 0;
}

// 0x486050. Marks: 0, 1 no buildings (0x486067); 2, 3 not in use (0x486077); 4, 5 not a house (0x48607c); 6, 7 more
// buildings (0x48608e). eax: 1 with no buildings, else the count plus 1.
int __cdecl HouseListFill()
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x486052
    u32 houses = 0;
    s32 n = 1;
    SetDword(kHouseCount, 0); // 0x486061
    if (count < n) {          // 0x486067
        Branch(0);
        return n;
    }
    Branch(1);
    u32 list = kBuildingListTable;
    u32 at = BuildingAt(1);
    for (;;) {
        if (Byte(at + kState) != 1) { // 0x486073
            Branch(2);
        }
        else {
            Branch(3);
            if (Byte(at + kHouse) == 0) { // 0x486079
                Branch(4);
            }
            else {
                Branch(5);
                SetWord(list, static_cast<u16>(n)); // 0x48607e
                ++houses;
                list += kBuildingListTable.size;
            }
        }
        ++n;                       // 0x486085
        at += kBuildingTable.size; // 0x486086
        if (n <= count) {          // 0x48608c
            Branch(6);
            continue;
        }
        Branch(7);
        break;
    }
    SetDword(kHouseCount, houses); // 0x486090
    return n;
}

// 0x4483f0. Marks: 0, 1 no buildings (0x448401); 2, 3 not in use (0x448412); 4, 5 not a house (0x44841c); 6, 7 +0x85
// is 0 (0x448423); 8, 9 +0x100 is 0 (0x448429); 10, 11 not 0 after the step (0x448431); 12, 13 more buildings
// (0x44843c). With no buildings the original leaves the caller's eax: 0 is returned.
int __cdecl BuildingTimerTick()
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x4483f0
    u32 stepped = 0;
    SetDword(kTimerCount, 0); // 0x4483fb
    if (count < 1) {          // 0x448401
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = BuildingAt(1);
    for (u32 left = static_cast<u32>(count);;) {
        if (Byte(at + kState) != 1) { // 0x44840b
            Branch(2);
        }
        else {
            Branch(3);
            if (Byte(at + kHouse) == 0) { // 0x448414
                Branch(4);
            }
            else {
                Branch(5);
                if (Byte(at + kTimerFlag) == 0) { // 0x44841e
                    Branch(6);
                }
                else {
                    Branch(7);
                    u32 v = Dword(at + kTimer); // 0x448425
                    if (v == 0) {               // 0x448427
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        --v;
                        ++stepped;
                        SetDword(at + kTimer, v); // 0x44842f
                        if (v != 0) {             // 0x44842d
                            Branch(11);
                        }
                        else {
                            Branch(10);
                            SetByte(at + kTimerFlag, 0); // 0x448433
                        }
                    }
                }
            }
        }
        at += kBuildingTable.size; // 0x448436
        --left;
        if (left != 0) { // 0x44843c
            Branch(12);
            continue;
        }
        Branch(13);
        break;
    }
    SetDword(kTimerCount, stepped); // 0x44843e
    return S(at + kTimer);
}

// 0x48b570. The inner loop's other check (0x48b610) is always taken: its index is 1 or more there, so 0x48b614 ..
// 0x48b61a is never reached (no marks). Marks: 0, 1 no storage records (0x48b59e); 2, 3 the record's flag 0
// (0x48b5bf); 4, 5 no building (0x48b5ca); 6, 7 the building not in use (0x48b5e6); 8, 9 not of type 0x39
// (0x48b5f0); 10, 11 its +0x44 is 0 (0x48b5fa); 12, 13 its +0x20 is 0 or below (0x48b604); 14, 15 the kinds done
// (0x48b60e); 16, 17 the kind's byte is 2 (0x48b620); 18, 19 100 or less in all (0x48b647); 20, 21 the list's last
// place reached (0x48b653); 22, 23 more records (0x48b673). eax: the count with no records, else 0.
int __cdecl GranaryStocksCalculate()
{
    for (u32 i = 0; i < 0x32; ++i) { // 0x48b57e: the list cleared
        SetFixedDword(kGranaryList + i * 4, 0);
    }
    for (u32 i = 0; i < 0x24; ++i) { // 0x48b58a: the sums cleared
        SetFixedDword(kGranaryFood + i * 4, 0);
    }
    const s32 count = S(Dword(kStorageCount)); // 0x48b58c
    SetDword(kGranaryCount, 0);                // 0x48b591
    if (count < 1) {                           // 0x48b59e
        Branch(0);
        return count;
    }
    Branch(1);
    u32 place = kGranaryList;
    u32 record = kStorageFirst;
    for (u32 left = static_cast<u32>(count);;) {
        if (FixedByte(record + 4) == 0) { // 0x48b5ba
            Branch(2);
        }
        else {
            Branch(3);
            const s32 building = static_cast<s16>(FixedWord(record)); // 0x48b5c5
            if (building == 0) {                                 // 0x48b5c8
                Branch(4);
            }
            else {
                Branch(5);
                const u32 b = BuildingAt(static_cast<u32>(building)); // 0x48b5d0
                if (Byte(b + kState) != 1) {                          // 0x48b5df
                    Branch(6);
                }
                else if (Branch(7), Word(b + kType) != 0x39) { // 0x48b5e8
                    Branch(8);
                }
                else if (Branch(9), Byte(b + 0x44) == 0) { // 0x48b5f2
                    Branch(10);
                }
                else if (Branch(11), static_cast<s16>(Word(b + 0x20)) <= 0) { // 0x48b5fc
                    Branch(12);
                }
                else {
                    Branch(13);
                    u32 total = 0;
                    for (u32 kind = 1;; ++kind) { // 0x48b60a
                        if (S(kind) > 8) {        // 0x48b60b
                            Branch(14);
                            break;
                        }
                        Branch(15);
                        if (FixedByte(record + kind + 6) == 2) { // 0x48b61c
                            Branch(16);
                            continue;
                        }
                        Branch(17);
                        const u32 v = static_cast<u32>(static_cast<s32>(static_cast<s16>(Word(b + 0x56 + kind * 2))));
                        total += v;                                                         // 0x48b639
                        SetFixedDword(kGranaryFood + kind * 4, FixedDword(kGranaryFood + kind * 4) + v); // 0x48b63b
                    }
                    if (S(total) <= 100) { // 0x48b644
                        Branch(18);
                    }
                    else {
                        Branch(19);
                        const bool last = S(place) >= S(kGranaryListEnd); // 0x48b649
                        SetFixedWord(place, static_cast<u16>(building)); // 0x48b64f
                        if (last) {                                      // 0x48b653
                            Branch(20);
                        }
                        else {
                            Branch(21);
                            SetDword(kGranaryCount, Dword(kGranaryCount) + 1); // 0x48b655
                            place += 2;
                        }
                    }
                }
            }
        }
        record += kStorageSize; // 0x48b668
        --left;
        if (left != 0) { // 0x48b673
            Branch(22);
            continue;
        }
        Branch(23);
        break;
    }
    return 0;
}

// 0x4ab8c0. Marks: 0, 1 no buildings (0x4ab8c9); 2, 3 not in use (0x4ab8db); 4, 5 type 0x23 (0x4ab8e4); 6, 7 type
// 0x24 (0x4ab8ea); 8, 9 not type 0xd9 (0x4ab8f1); 10, 11 +0x2a not the figure (0x4ab8f9); 12, 13 more buildings
// (0x4ab907). With no buildings the original leaves the caller's eax: 0 is returned.
int __thiscall BuildingUnlinkFigure(void *, int figure)
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x4ab8c0
    if (count < 1) {                              // 0x4ab8c9
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = BuildingAt(1);
    for (u32 left = static_cast<u32>(count);;) {
        if (Byte(at + kState) != 1) { // 0x4ab8d7
            Branch(2);
        }
        else {
            Branch(3);
            const u16 type = Word(at + kType); // 0x4ab8dd
            bool match;
            if (type == 0x23) { // 0x4ab8e0
                Branch(4);
                match = true;
            }
            else {
                Branch(5);
                if (type == 0x24) { // 0x4ab8e6
                    Branch(6);
                    match = true;
                }
                else {
                    Branch(7);
                    match = type == 0xd9; // 0x4ab8ec
                    if (match) {
                        Branch(9);
                    }
                    else {
                        Branch(8);
                    }
                }
            }
            if (match) {
                if (static_cast<s16>(Word(at + kFigure2a)) != figure) { // 0x4ab8f3
                    Branch(10);
                }
                else {
                    Branch(11);
                    SetWord(at + kFigure2a, 0); // 0x4ab8fb
                }
            }
        }
        at += kBuildingTable.size; // 0x4ab901
        --left;
        if (left != 0) { // 0x4ab907
            Branch(12);
            continue;
        }
        Branch(13);
        break;
    }
    return S(at + kType);
}

// 0x461460. The loop runs 22 times, tested at its end (no marks for not entering it). Marks: 0, 1 the city not in use
// (0x46146d); 2, 3 more cities (0x46148f). eax is the loop's end, 0x8fec6d.
int __cdecl CitiesYearClear()
{
    for (u32 at = kCities + kCityYear;;) {
        if (Byte(at - kCityYear) == 0) { // 0x461465
            Branch(0);
        }
        else {
            Branch(1);
            SetDword(at, 0);       // 0x461473
            SetDword(at + 4, 0);   // 0x461475
            SetDword(at + 8, 0);   // 0x461478
            SetDword(at + 0xc, 0); // 0x46147b
            SetDword(at + 0x10, 0); // 0x46147e
            SetWord(at + 0x14, 0);  // 0x461481
        }
        at += kCitySize;                  // 0x461485
        if (S(at) < S(kCitiesLoopEnd)) { // 0x46148a
            Branch(2);
            continue;
        }
        Branch(3);
        return S(at);
    }
}

// 0x4886e0. Marks: 0, 1 no buildings (0x488716); 2, 3 not in use (0x488721); 4, 5 not a house (0x488725); 6, 7 more
// buildings (0x488733). eax: [0xfe9698] as read first with no buildings, else the loop's pointer.
int __cdecl YearResetCounters()
{
    const u32 a = Dword(kYear98);                 // 0x4886e0
    SetDword(kYearA8, Dword(kYear94) + a);        // 0x4886e5 .. 0x4886ef
    const s32 count = S(Dword(kHighestBuilding)); // 0x4886f5
    SetDword(kYear94, 0);                         // 0x4886fe
    SetDword(kYear98, 0);                         // 0x488704
    SetDword(kYear9c, 0);                         // 0x48870a
    SetDword(kYearA0, 0);                         // 0x488710
    if (count < 1) {                              // 0x488716
        Branch(0);
        return S(a);
    }
    Branch(1);
    u32 at = BuildingAt(1);
    for (u32 left = static_cast<u32>(count);;) {
        if (Byte(at + kState) != 1) { // 0x48871d
            Branch(2);
        }
        else {
            Branch(3);
            if (Byte(at + kHouse) == 0) { // 0x488723
                Branch(4);
            }
            else {
                Branch(5);
                SetDword(at + kYearCount, 0); // 0x488727
            }
        }
        at += kBuildingTable.size; // 0x48872d
        --left;
        if (left != 0) { // 0x488733
            Branch(6);
            continue;
        }
        Branch(7);
        break;
    }
    return S(at + kHouse);
}

namespace {

// What the two coverage functions add up: the people (+0x1c, a signed word) of every house in use with people.
struct HouseWalk {
    u32 at;
    u32 left;
};

// One share as the original computes it: the sum times 100 (32 bits, wrapping) divided by the people, or 0 without
// people.
u32 Share(u32 sum, s32 people)
{
    return static_cast<u32>(Divide(S(sum * 100u), people));
}

} // namespace

// 0x566a90. Marks: 0, 1 no buildings (0x566aac); 2, 3 not in use (0x566abb); 4, 5 not a house (0x566ac2); 6, 7 no
// people (0x566aca); 8, 9 +0x6d is 0 (0x566ad6); 10, 11 +0x6f is 0 (0x566adf); 12, 13 +0x71 is 0 (0x566ae8); 14, 15
// +0x6c is 0 (0x566af3); 16, 17 more buildings (0x566aff); 18 .. 25 no people at all, at each of the four shares
// (0x566b05, 0x566b1f, 0x566b39, 0x566b57). eax: the fourth share, or 0 without people.
int __cdecl CityCoverageStatsA(int *a, int *b, int *c, int *d)
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x566a93
    s32 people = 0;
    u32 sum6d = 0, sum6f = 0, sum71 = 0, sum6c = 0;
    if (count < 1) { // 0x566aac
        Branch(0);
    }
    else {
        Branch(1);
        u32 at = BuildingAt(1);
        for (u32 left = static_cast<u32>(count);;) {
            if (Byte(at + kState) != 1) { // 0x566ab7
                Branch(2);
            }
            else if (Branch(3), Byte(at + kHouse) == 0) { // 0x566abd
                Branch(4);
            }
            else {
                Branch(5);
                const u16 n = Word(at + 0x1c); // 0x566ac4
                if (n == 0) {
                    Branch(6);
                }
                else {
                    Branch(7);
                    const u32 v = static_cast<u32>(static_cast<s32>(static_cast<s16>(n)));
                    people = S(static_cast<u32>(people) + v); // 0x566ad2
                    if (Byte(at + 0x6d) == 0) {             // 0x566acc
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        sum6d += v;
                    }
                    if (Byte(at + 0x6f) == 0) { // 0x566ada
                        Branch(10);
                    }
                    else {
                        Branch(11);
                        sum6f += v;
                    }
                    if (Byte(at + 0x71) == 0) { // 0x566ae3
                        Branch(12);
                    }
                    else {
                        Branch(13);
                        sum71 += v;
                    }
                    if (Byte(at + 0x6c) == 0) { // 0x566aee
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        sum6c += v;
                    }
                }
            }
            at += kBuildingTable.size; // 0x566af9
            --left;
            if (left != 0) { // 0x566aff
                Branch(16);
                continue;
            }
            Branch(17);
            break;
        }
    }
    u32 q;
    if (count >= 1 && people == 0) { // 0x566b03 (the no-buildings path joins at 0x566b15)
        Branch(18);
        q = 0;
    }
    else if (count < 1) {
        q = 0;
    }
    else {
        Branch(19);
        q = Share(sum6d, people);
    }
    *a = S(q); // 0x566b1d
    if (people == 0) { // 0x566b1b
        Branch(20);
        q = 0;
    }
    else {
        Branch(21);
        q = Share(sum6f, people);
    }
    *b = S(q); // 0x566b37
    if (people == 0) { // 0x566b35
        Branch(22);
        q = 0;
    }
    else {
        Branch(23);
        q = Share(sum71, people);
    }
    *c = S(q); // 0x566b55
    if (people == 0) { // 0x566b53
        Branch(24);
        *d = 0; // 0x566b7d
        return 0;
    }
    Branch(25);
    q = Share(sum6c, people);
    *d = S(q); // 0x566b6f
    return S(q);
}

// 0x5669f0. The three shares of 0 are computed as the original does (0 divided by the people). Marks: 0, 1 no
// buildings (0x5669ff); 2, 3 not in use (0x566a0c); 4, 5 not a house (0x566a13); 6, 7 no people (0x566a1b); 8, 9 +0x78
// is 0 (0x566a26); 10, 11 more buildings (0x566a30); 12 .. 19 no people at all, at each of the four shares (0x566a34,
// 0x566a47, 0x566a61, 0x566a74). Writes: a, b, d, c in this order. eax is 0.
int __cdecl CityCoverageStatsB(int *a, int *b, int *c, int *d)
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x5669f0
    s32 people = 0;
    u32 sum78 = 0;
    if (count < 1) { // 0x5669ff
        Branch(0);
    }
    else {
        Branch(1);
        u32 at = BuildingAt(1);
        for (u32 left = static_cast<u32>(count);;) {
            if (Byte(at + kState) != 1) { // 0x566a08
                Branch(2);
            }
            else if (Branch(3), Byte(at + kHouse) == 0) { // 0x566a0e
                Branch(4);
            }
            else {
                Branch(5);
                const u16 n = Word(at + 0x1c); // 0x566a15
                if (n == 0) {
                    Branch(6);
                }
                else {
                    Branch(7);
                    const u32 v = static_cast<u32>(static_cast<s32>(static_cast<s16>(n)));
                    people = S(static_cast<u32>(people) + v); // 0x566a20
                    if (Byte(at + 0x78) == 0) {             // 0x566a22
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        sum78 += v;
                    }
                }
            }
            at += kBuildingTable.size; // 0x566a2a
            --left;
            if (left != 0) { // 0x566a30
                Branch(10);
                continue;
            }
            Branch(11);
            break;
        }
    }
    s32 q;
    if (count < 1) { // the no-buildings path joins at 0x566a3d
        q = 0;
    }
    else if (people == 0) { // 0x566a32
        Branch(12);
        q = 0;
    }
    else {
        Branch(13);
        q = Divide(0, people);
    }
    *a = q; // 0x566a45
    if (people == 0) { // 0x566a43
        Branch(14);
        q = 0;
    }
    else {
        Branch(15);
        q = S(Share(sum78, people));
    }
    *b = q; // 0x566a5f
    if (people == 0) { // 0x566a5d
        Branch(16);
        q = 0;
    }
    else {
        Branch(17);
        q = Divide(0, people);
    }
    *d = q; // 0x566a72
    if (people == 0) { // 0x566a70
        Branch(18);
        *c = 0; // 0x566a8c
        return 0;
    }
    Branch(19);
    *c = Divide(0, people); // 0x566a81
    return 0;
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::NoReturn;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

// Fields of every building (the game's own table address and count: core/reimpl maps them). Only buildings 1 ..
// [0x91ebf8] are written, which the game keeps within the table.
#define BUILDING_FIELD(offset, bytes) {kBuildingTable.address + (offset), (bytes), kBuildingTable.size, kBuildingTable.count}
const Region kServiceWrites[] = {BUILDING_FIELD(0x6c, 2), BUILDING_FIELD(0x6f, 3), BUILDING_FIELD(0x77, 2)};
const Region kWaterWrites[] = {{kWaterCount, 4}, BUILDING_FIELD(kWater35, 1), BUILDING_FIELD(kWater3f, 1)};
const Region kDesirabilityWrites[] = {BUILDING_FIELD(kDesirability, 1)};
const Region kHouseListWrites[] = {{kHouseCount, 4},
                                   {kBuildingListTable.address, kBuildingListTable.count * kBuildingListTable.size}};
const Region kTimerWrites[] = {{kTimerCount, 4}, BUILDING_FIELD(kTimerFlag, 1), BUILDING_FIELD(kTimer, 4)};
const Region kUnlinkWrites[] = {BUILDING_FIELD(kFigure2a, 2)};
const Region kYearResetWrites[] = {{kYear94, 0x10}, {kYearA8, 4}, BUILDING_FIELD(kYearCount, 4)};
#undef BUILDING_FIELD
// The food of the kinds, the list of granaries and its count (0x91ec84 .. 0x91eddb, 0x91ede0).
const Region kGranaryWrites[] = {{kGranaryFood, 0x24 * 4 + 0x32 * 4}, {kGranaryCount, 4}};
const Region kCitiesYearWrites[] = {{kCities + kCityYear, 0x16, kCitySize, kCityCount}};
// The one call site's four pointers (0x491eb0): 0x91ea70 .. 0x91ea7c and 0x91ea8c .. 0x91ea98.
const Region kCoverageAWrites[] = {{0x91ea70, 16}};
const Region kCoverageBWrites[] = {{0x91ea8c, 16}};

} // namespace

// 0x484d20, 0x484ed0, 0x4483f0 and 0x4ab8c0 leave the caller's own eax when there are no buildings, which C cannot
// give back: their eax is not compared (each has one caller, and none of them reads eax after the call).
const Replaced kHouseServiceDecay{"house_svc_decay", 0x484d20, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xf9},
                                  Cdecl(0), Stateful(&HouseServiceDecay, kServiceWrites), NoReturn(), Branches(22)};
const Replaced kHouseWaterFlagsReset{"house_water_reset", 0x484ed0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0xbb},
                                     Cdecl(0), Stateful(&HouseWaterFlagsReset, kWaterWrites), NoReturn(), Branches(10)};
const Replaced kBuildingDesirabilityUpdate{"bld_desirability", 0x4842a0, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xec, 0x0c},
                                           Cdecl(0), Stateful(&BuildingDesirabilityUpdate, kDesirabilityWrites),
                                           Branches(18)};
const Replaced kHouseListFill{"house_list_fill", 0x486050, {0x56, 0x57, 0x8b, 0x3d, 0xf8, 0xeb, 0x91, 0x00}, Cdecl(0),
                              Stateful(&HouseListFill, kHouseListWrites), Branches(8)};
const Replaced kBuildingTimerTick{"bld_timer_tick", 0x4483f0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x33, 0xd2},
                                  Cdecl(0), Stateful(&BuildingTimerTick, kTimerWrites), NoReturn(), Branches(14)};
const Replaced kGranaryStocksCalculate{"granary_stocks", 0x48b570, {0x51, 0x57, 0xb9, 0x32, 0x00, 0x00, 0x00, 0x33},
                                       Cdecl(0), Stateful(&GranaryStocksCalculate, kGranaryWrites), Branches(24)};
const Replaced kBuildingUnlinkFigure{"bld_unlink_fig", 0x4ab8c0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xf9},
                                     Thiscall(1), Stateful(&BuildingUnlinkFigure, kUnlinkWrites), NoReturn(), Branches(14)};
const Replaced kCitiesYearClear{"cities_year_clear", 0x461460, {0xb8, 0x45, 0xbb, 0x8f, 0x00, 0x8a, 0x88, 0x7b},
                                Cdecl(0), Stateful(&CitiesYearClear, kCitiesYearWrites), Branches(4)};
const Replaced kYearResetCounters{"year_reset_counters", 0x4886e0, {0xa1, 0x98, 0x96, 0xfe, 0x00, 0x8b, 0x0d, 0x94},
                                  Cdecl(0), Stateful(&YearResetCounters, kYearResetWrites), Branches(8)};
const Replaced kCityCoverageStatsA{"coverage_a", 0x566a90, {0x83, 0xec, 0x08, 0x8b, 0x0d, 0xf8, 0xeb, 0x91}, Cdecl(4),
                                   Stateful(&CityCoverageStatsA, kCoverageAWrites), Branches(26)};
const Replaced kCityCoverageStatsB{"coverage_b", 0x5669f0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x56, 0x57}, Cdecl(4),
                                   Stateful(&CityCoverageStatsB, kCoverageBWrites), Branches(20)};

} // namespace zeus::reimpl
