// Four of the month's and the year's jobs of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Every game variable is reached through At with the game's addresses; the buildings are read where the building
// table is now (it may have moved). Writes are made in the order and with the width the original makes them; eax is
// returned whole, as the original leaves it; ecx, edx and the flags are not reproduced (no caller reads them).
#include "games/zeus/reimpl/year_month_counters.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_loop_helpers.h"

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
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

// The month's city values (the saved game's city block) and their copies.
constexpr u32 kLastMonthB1bc = 0xfeb1bc, kLastMonthB1c0 = 0xfeb1c0, kMonthB1c4 = 0xfeb1c4, kLastMonthB1c8 = 0xfeb1c8;
constexpr u32 kLastMonthB1cc = 0xfeb1cc, kMonthB1d0 = 0xfeb1d0;
constexpr u32 kLastMonthB508 = 0xfeb508, kLastMonthB50c = 0xfeb50c, kMonthB510 = 0xfeb510;
constexpr u32 kLastMonthB514 = 0xfeb514, kLastMonthB518 = 0xfeb518, kMonthB51c = 0xfeb51c;
constexpr u32 kCountB52c = 0xfeb52c, kLastMonthB530 = 0xfeb530, kMonthB534 = 0xfeb534;
// Four values outside the saved game (0x91eacc .. 0x91ead8) and the count of buildings of type 0x85 (0x782a9c).
constexpr u32 kSourceEacc = 0x91eacc, kSourceEad0 = 0x91ead0, kSourceEad4 = 0x91ead4, kSourceEad8 = 0x91ead8;
constexpr u32 kBuildingCount85 = 0x782a9c;

// The overall rating and the two values it adds (written by 0x432850 and 0x4328d0).
constexpr u32 kRatingOverall = 0xfead2c;
constexpr u32 kRatingLowestValueAt = 0x5f00c8;
constexpr u32 kRatingBelowCountAt = 0x7818a4;

constexpr u32 kHighestBuilding = 0x91ebf8; // dword: buildings 1 .. this are looked at
constexpr u32 kBuildingState = 0x00;       // byte
constexpr u32 kBuildingHouse = 0x05;       // byte: not 0 for a house
constexpr u32 kBuildingPeople = 0x1c;      // word, signed

constexpr u32 kPopulationRequest = 0xfe916c;

using VoidFn = int(__cdecl *)();

} // namespace

// 0x462110. No branches.
int __cdecl MonthStatsRollover()
{
    const u32 b1c4 = Dword(kMonthB1c4);  // 0x462110
    const u32 ead0 = Dword(kSourceEad0); // 0x462116
    const u32 ead4 = Dword(kSourceEad4); // 0x46211c
    SetDword(kLastMonthB1c0, b1c4);      // 0x462121
    const u32 b1d0 = Dword(kMonthB1d0);  // 0x462127
    SetDword(kLastMonthB1c8, ead0);      // 0x46212d
    const u32 eacc = Dword(kSourceEacc); // 0x462133
    SetDword(kLastMonthB1cc, b1d0);      // 0x462139
    const u32 b510 = Dword(kMonthB510);  // 0x46213f
    SetDword(kLastMonthB508, eacc);      // 0x462145
    const u32 ead8 = Dword(kSourceEad8); // 0x46214b
    SetDword(kLastMonthB50c, b510);      // 0x462151
    const u32 b51c = Dword(kMonthB51c);  // 0x462157
    SetDword(kLastMonthB1bc, ead4);      // 0x46215d
    SetDword(kLastMonthB514, ead8);      // 0x462162
    const u32 count85 = Dword(kBuildingCount85); // 0x462168
    SetDword(kLastMonthB518, b51c);              // 0x46216e
    const u32 b534 = Dword(kMonthB534);          // 0x462174
    SetDword(kCountB52c, count85);               // 0x46217c
    SetDword(kMonthB1c4, 0);                     // 0x462182
    SetDword(kMonthB1d0, 0);                     // 0x462187
    SetDword(kMonthB510, 0);                     // 0x46218c
    SetDword(kMonthB51c, 0);                     // 0x462191
    SetDword(kLastMonthB530, b534);              // 0x462196
    SetDword(kMonthB534, 0);                     // 0x46219c
    return 0;
}

// 0x432810. The sum is clamped only when it is written; eax is the sum itself on every path. Marks: 0, 1 the sum at
// 100 or above (0x43282a); 2, 3 the sum not below 0 (0x43282e). The jump at 0x432843 has no marks: it is reached only
// with a sum below 100 (0x43282a fell through), so it is always taken.
int __cdecl RatingOverallUpdate(int)
{
    core::reimpl::Function<VoidFn>(kRatingLowest)();     // 0x432810
    core::reimpl::Function<VoidFn>(kRatingCountBelow)(); // 0x432815
    const u32 sum = Dword(kRatingLowestValueAt) + Dword(kRatingBelowCountAt); // 0x43281a .. 0x432825
    if (S(sum) >= 100) { // 0x43282a
        Branch(0);
        SetDword(kRatingOverall, 100); // 0x432845
        return S(sum);
    }
    Branch(1);
    if (S(sum) < 0) { // 0x43282e
        Branch(3);
        SetDword(kRatingOverall, 0); // 0x432830
        return S(sum);
    }
    Branch(2);
    SetDword(kRatingOverall, sum); // 0x43283e
    return S(sum);
}

// 0x487110. Marks: 0, 1 no buildings (0x48711b); 2, 3 state 0 (0x487129); 4, 5 state 5 (0x48712e); 6, 7 state 2
// (0x487133); 8, 9 state 6 (0x487138); 10, 11 +5 is 0 (0x48713f); 12, 13 more buildings (0x48714e).
int __cdecl HousesPopulationSum()
{
    const s32 count = S(Dword(kHighestBuilding)); // 0x487110
    u32 sum = 0;
    if (count < 1) { // 0x48711b
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = kBuildingTable + kBuildingTable.size; // building 1 (0x48711e: 0x92e770)
    for (u32 left = static_cast<u32>(count);;) {
        const u8 state = Byte(at + kBuildingState); // 0x487125
        bool counted = false;
        if (state == 0) { // 0x487129
            Branch(2);
        }
        else {
            Branch(3);
            if (state == 5) { // 0x48712e
                Branch(4);
            }
            else {
                Branch(5);
                if (state == 2) { // 0x487133
                    Branch(6);
                }
                else {
                    Branch(7);
                    if (state == 6) { // 0x487138
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        if (Byte(at + kBuildingHouse) == 0) { // 0x48713f
                            Branch(10);
                        }
                        else {
                            Branch(11);
                            counted = true;
                        }
                    }
                }
            }
        }
        if (counted) {
            sum += static_cast<u32>(static_cast<s32>(static_cast<s16>(Word(at + kBuildingPeople)))); // 0x487141
        }
        at += kBuildingTable.size; // 0x487147
        --left;
        if (left != 0) { // 0x48714e
            Branch(12);
            continue;
        }
        Branch(13);
        break;
    }
    return S(sum);
}

// 0x566d30. No branches.
int __cdecl PopulationRequestYearly()
{
    SetDword(kPopulationRequest, 1);                              // 0x566d30
    return core::reimpl::Function<VoidFn>(kHousesPopulationSum)(); // 0x566d3a (a jump)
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

namespace {

const Region kMonthWrites[] = {{kLastMonthB1bc, 24}, {kLastMonthB508, 24}, {kCountB52c, 12}};
// The overall rating, and what the two rating functions it calls write (the lowest value and its index, the count
// below it: 0x5f00c8, 0x7818a4 .. 0x7818ab).
const Region kRatingWrites[] = {{kRatingLowestValueAt, 4}, {kRatingBelowCountAt, 8}, {kRatingOverall, 4}};
const Region kRequestWrites[] = {{kPopulationRequest, 4}};

const Callee kRatingCallees[] = {Ours(kRatingLowest), Ours(kRatingCountBelow)};
const Callee kRequestCallees[] = {Ours(kHousesPopulationSum)};

} // namespace

const Replaced kMonthStatsRollover{"month_stats_roll", 0x462110, {0x8b, 0x0d, 0xc4, 0xb1, 0xfe, 0x00, 0x8b, 0x15},
                                   Cdecl(0), Stateful(&MonthStatsRollover, kMonthWrites), Branches(0)};
const Replaced kRatingOverallUpdate{"rating_overall", 0x432810, {0xe8, 0x3b, 0x00, 0x00, 0x00, 0xe8, 0xb6, 0x00},
                                    Cdecl(1), Stateful(&RatingOverallUpdate, kRatingWrites), Calls(kRatingCallees),
                                    Branches(4)};
const Replaced kHousesPopulationSum{"houses_pop_sum", 0x487110, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x33, 0xc0},
                                    Cdecl(0), Pure(&HousesPopulationSum), Branches(14)};
const Replaced kPopulationRequestYearly{"pop_req_yearly", 0x566d30, {0xc7, 0x05, 0x6c, 0x91, 0xfe, 0x00, 0x01, 0x00},
                                        Cdecl(0), Stateful(&PopulationRequestYearly, kRequestWrites),
                                        Calls(kRequestCallees), Branches(0)};

} // namespace zeus::reimpl
