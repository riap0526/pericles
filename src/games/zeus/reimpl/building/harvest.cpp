// The months of the harvests of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly: the crops harvested
// this month (0x4a9aa0) and the mark on their fields (0x4a9b00).
//
// The code follows the original's instructions: every conditional jump has a mark on each side that can be reached
// (the sides without one are named at each function), reads and writes have the original's width, order and number,
// and eax is returned whole as the original leaves it. A building's record is counted from where the building table is
// now. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/building/harvest.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/goods_checks.h"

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
using s16 = std::int16_t;
using s32 = std::int32_t;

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
void SetFixedByte(u32 address, u8 v) // through the caller's pointer: not mapped (core/hook/site.h AtFixed)
{
    *AtFixed<volatile u8>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
u32 Address(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}

using SelfOneFn = int(__thiscall *)(void *self, int a);

// The building's fields.
constexpr u32 kState = 0x00; // byte: 1 in use
constexpr u32 kType = 0x10;  // word, signed
constexpr u32 kFlags = 0xb7; // byte: 0x80 the harvest

constexpr DWORD kHarvestObject = 0xdb68aa;
constexpr u32 kCrops = 6;
constexpr DWORD kCropMonths = 0x5d9288;      // four dwords a crop, in the exe's read-only data
constexpr u32 kMonthsPerCrop = 4;
constexpr DWORD kMonth = 0x91ec08;           // dword
constexpr DWORD kDay = 0x91ec0c;             // dword
constexpr DWORD kHighestBuilding = 0x91ebf8; // dword, signed

} // namespace

// 0x4a9aa0. The month and the day are read anew for each entry. Every row of the game's read-only table is one month
// and three -1, so the loop over a row's four entries always ends at the -1: the side of 0x4a9ae3 that goes on past
// the fourth has no mark. Marks: 0, 1 the row's end (0x4a9abd); 2, 3 not this month (0x4a9ac5); 4, 5 not the day 0
// (0x4a9ad2); 6 the row's next entry (0x4a9ae3); 7, 8 more crops (0x4a9af7).
int __thiscall HarvestMonthsRefresh(void *self)
{
    const u32 object = Address(self);
    u32 eax = 0;
    u32 crop = 0; // esi
    for (;;) {
        SetFixedByte(object + crop, 0); // 0x4a9ab2
        for (u32 i = 0;;) {
            eax = Dword(kCropMonths + (crop * kMonthsPerCrop + i) * 4); // 0x4a9ab8
            if (eax == 0xffffffffu) {                                  // 0x4a9abd
                Branch(0);
                break;
            }
            Branch(1);
            if (eax != Dword(kMonth)) { // 0x4a9ac5
                Branch(2);
            }
            else {
                Branch(3);
                SetFixedByte(object + crop, 1); // 0x4a9ac7
                eax = Dword(kDay);              // 0x4a9acb
                if (eax != 0) {                 // 0x4a9ad2
                    Branch(4);
                }
                else {
                    Branch(5);
                    eax = U(Function<SelfOneFn>(kHarvestMarkFarms)(self, S(crop))); // 0x4a9ad7
                }
            }
            ++i;
            if (i >= kMonthsPerCrop) { // 0x4a9ae3
                break;
            }
            Branch(6);
        }
        ++crop;
        if (crop < kCrops) { // 0x4a9af7 (the original compares the row's address with the table's end)
            Branch(7);
            continue;
        }
        Branch(8);
        return S(eax);
    }
}

// 0x4a9b00. The last building's number is read again after each building. A building that is a field (0x4ab100 reads
// the same type word) is of type 0x1f, 0x20 or 0x21, for which 0x4a9680 always answers 1; so these sides have no mark:
// 0x4a9b3f taken, 0x4a9b50 taken, and the jump table's targets for the types 0x23 (0x4a9b61), 0x24 (0x4a9b65), 0xd9
// (0x4a9b6c) and any other (0x4a9b86). Marks: 0, 1 no buildings (0x4a9b10); 2, 3 not in use (0x4a9b24); 4, 5 not a
// field (0x4a9b30); 6 a farm (0x4a9b3f); 7 a type within the table (0x4a9b50); 8, 9, 10 the types 0x1f, 0x20, 0x21
// (0x4a9b5a); 11, 12 another crop (0x4a9b8a); 13, 14 more buildings (0x4a9b9e).
int __thiscall HarvestMarkFarms(void *self, int crop)
{
    u32 highest = Dword(kHighestBuilding); // 0x4a9b00: eax
    if (S(highest) < 1) {                  // 0x4a9b10
        Branch(0);
        return S(highest);
    }
    Branch(1);
    s32 building = 1; // ebp
    u32 at = kBuildingTable + kBuildingTable.size;
    for (;;) {
        if (Byte(at + kState) != 1) { // 0x4a9b24
            Branch(2);
        }
        else {
            Branch(3);
            const u32 field = U(Function<SelfOneFn>(kBuildingIsField)(self, building)); // 0x4a9b29
            if ((field & 0xffu) == 0) {                                                 // 0x4a9b30
                Branch(4);
            }
            else {
                Branch(5);
                s32 its = -1;                                                                         // esi
                const u32 farm = U(core::site::Function<SelfOneFn>(kBuildingIsFarmSite)(self, building)); // 0x4a9b38
                if ((farm & 0xffu) != 0) { // 0x4a9b3f
                    Branch(6);
                    const u32 index = U(SignedWord(at + kType)) - 0x1fu; // 0x4a9b41, 0x4a9b48
                    if (index <= 0xbau) {                               // 0x4a9b50, unsigned
                        Branch(7);
                        switch (index) { // 0x4a9b54, 0x4a9b5a
                        case 0x00:       // 0x4a9b73
                            Branch(8);
                            its = 2;
                            break;
                        case 0x01: // 0x4a9b7a
                            Branch(9);
                            its = 3;
                            break;
                        case 0x02: // 0x4a9b81
                            Branch(10);
                            its = 4;
                            break;
                        case 0x04: // 0x4a9b61
                            its = 0;
                            break;
                        case 0x05: // 0x4a9b65
                            its = 1;
                            break;
                        case 0xba: // 0x4a9b6c
                            its = 5;
                            break;
                        default: // 0x4a9b86
                            break;
                        }
                    }
                }
                if (its != crop) { // 0x4a9b8a
                    Branch(11);
                }
                else {
                    Branch(12);
                    SetByte(at + kFlags, static_cast<u8>(Byte(at + kFlags) | 0x80u)); // 0x4a9b8c
                }
            }
        }
        highest = Dword(kHighestBuilding); // 0x4a9b90
        ++building;
        at += kBuildingTable.size;    // 0x4a9b96
        if (building <= S(highest)) { // 0x4a9b9e
            Branch(13);
            continue;
        }
        Branch(14);
        return S(highest);
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// The mark on every building (the game's own table address and count: core/reimpl maps them).
const Region kMarkWrites[] = {{kBuildingTable.address + kFlags, 1, kBuildingTable.size, kBuildingTable.count}};
const Region kMonthsWrites[] = {{kHarvestObject, kCrops},
                                {kBuildingTable.address + kFlags, 1, kBuildingTable.size, kBuildingTable.count}};

const Callee kMonthsCallees[] = {Ours(kHarvestMarkFarms)};
const Callee kMarkCallees[] = {Ours(kBuildingIsField), Twice(kBuildingIsFarmSite)};

} // namespace

const Replaced kHarvestMonthsRefresh{"harvest_months", 0x4a9aa0, {0x51, 0x53, 0x55, 0x56, 0xbb, 0x88, 0x92, 0x5d},
                                     Thiscall(0), Stateful(&HarvestMonthsRefresh, kMonthsWrites),
                                     Calls(kMonthsCallees), Branches(9)};
const Replaced kHarvestMarkFarms{"harvest_mark", 0x4a9b00, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x55, 0xbd},
                                 Thiscall(1), Stateful(&HarvestMarkFarms, kMarkWrites), Calls(kMarkCallees),
                                 Branches(15)};

} // namespace zeus::reimpl
