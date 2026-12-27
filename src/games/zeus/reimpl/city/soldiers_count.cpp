// The companies of soldiers the houses can raise in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x567910).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken) and each distinct target of the jump table one, reads and writes have the original's width, order and
// number, and eax is returned whole. The city object is read and written at the address the game hands over, the
// houses' records and their list where those tables are now. Sums and products are kept in 32 bits. ecx, edx and the
// flags are not reproduced.
#include "games/zeus/reimpl/city/soldiers_count.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/house_day_jobs.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(*At<volatile u16>(address));
}
// The city object's fields: at the address itself, which the game hands over.
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

using NoneFn = int(__cdecl *)();
using TwoFn = int(__cdecl *)(int a, int b);

constexpr u32 kHouseCount = 0x91ec7c; // how many the list has
constexpr u32 kHouseNext = 0x91ec80;  // the place in the list
constexpr u32 kRoadY = 0xf13940;      // the tile 0x4a3d40 finds, +4 its x

// The house's fields, words, signed.
constexpr u32 kBldType = 0x10;
constexpr u32 kBldLevel = 0x12;
constexpr u32 kBldPeople = 0x1c;
constexpr u32 kBldArms = 0x6a;
constexpr u32 kBldGood72 = 0x72;

// The level table's columns.
constexpr int kSoldiersPercent = 5;
constexpr int kMostGood72 = 6;
constexpr int kMostArms = 0xd;

// The city object's fields.
constexpr u32 kNoPalaceTimes = 0x4448; // dword: how often there was no palace here; only ever counted up
constexpr u32 kPalace = 0x4486;        // word
constexpr u32 kMen = 0x49cc;           // three dwords
constexpr u32 kRoom = 0x49e4;          // dword
constexpr u32 kCompanies = 0x49f4;     // three dwords

int LevelValue(u32 b, int column)
{
    return core::site::Function<TwoFn>(kHouseModelValueSite)(SignedWord(b + kBldLevel), column);
}
// The share of the house's people a percentage of its level's gives, in hundredths; the part of one is the caller's.
s32 MenHundredths(u32 b)
{
    const int percent = LevelValue(b, kSoldiersPercent);
    return S(U(SignedWord(b + kBldPeople)) * U(percent));
}

} // namespace

const core::site::Site kPalaceRoadTileSite{"palace_road_tile", 0x4a3d40,
                                           {0x83, 0xec, 0x08, 0xb9, 0x00, 0x51, 0xfe, 0x00}};

// 0x567910. The part of a man or a company that is left over counts as one, below 0 too: -1 / 8 gives 1. +0x4448 is
// never set back here, so without a palace every count from the fifth on is 0.
// Marks: 0, 1 no houses (0x567963); 2, 3 a type below 2 or above 0xe (0x567993); the jump table (0x5679a1): 4 the types
// 2, 3 and 9 .. 0xb (0x567b61), 5 4 .. 8 (0x567b20), 6 0xc and 0xd (0x567a9b), 7 0xe (0x5679a8).
// The type 0xe: 8, 9 nothing left over (0x5679e3); 10, 11 +0x72 at its most (0x567a01); 12, 13 the arms at their most
// (0x567a36); 14, 15 fewer of +0x72 than arms (0x567a52); 16, 17 not fewer men (0x567a58); 18, 19 as 14, 15
// (0x567a62); 20, 21 not fewer men left than arms (0x567a6c).
// The types 0xc and 0xd: 22, 23 nothing left over (0x567ad6); 24, 25 the arms at their most (0x567af4); 26, 27 fewer
// arms than men (0x567b0e). The others: 28, 29 nothing left over (0x567b5b). 30, 31 more houses (0x567b6e).
// 32, 33 no sixths left over (0x567b97). The three companies: 34, 35 not below 0 (0x567bb8); 36, 37 no eighths left
// over (0x567bbf); 38, 39 more of the three (0x567bc8, a fixed count tested at the bottom).
// 40, 41 +0x49e4 is below 20 (0x567bd7); 42, 43 there is room (0x567be8); 44, 45 more of the three (0x567bf6, the
// same). 46, 47 a palace (0x567c00); 48, 49 not the fifth time yet (0x567c14); 50, 51 a road (0x567c1f).
int __thiscall CitySoldiersCount(void *self)
{
    const u32 city = static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
    core::reimpl::Function<NoneFn>(kHouseListFill)(); // 0x56791d
    SetDword(kHouseNext, 0);                          // 0x56792c
    SetFixedDword(city + kMen, 0);                    // 0x56793e
    SetFixedDword(city + kMen + 4, 0);                // 0x567948
    SetFixedDword(city + kMen + 8, 0);                // 0x56794b
    SetFixedDword(city + kCompanies, 0);              // 0x567950
    SetFixedDword(city + kCompanies + 4, 0);          // 0x567952
    SetFixedDword(city + kCompanies + 8, 0);          // 0x567955

    u32 at = Dword(kHouseNext);             // 0x567958
    if (S(at) >= S(Dword(kHouseCount))) {   // 0x567963
        Branch(0);
    }
    else {
        Branch(1);
        for (;;) {
            const s32 house = SignedWord(kBuildingListTable + at * kBuildingListTable.size); // 0x567969
            SetDword(kHouseNext, at + 1u);                                                   // 0x567972
            const u32 b = BuildingAt(U(house));
            const u32 kind = U(SignedWord(b + kBldType)) - 2u; // 0x567986
            bool others = false;
            if (kind > 0xcu) { // 0x567993
                Branch(2);
                others = true;
            }
            else {
                Branch(3);
                switch (kind) { // 0x5679a1
                case 0:
                case 1:
                case 7:
                case 8:
                case 9: Branch(4); break;
                case 0xa:
                case 0xb: {
                    Branch(6);
                    const s32 hundredths = MenHundredths(b); // 0x567aa5, 0x567aaa
                    s32 men = hundredths / 100;              // 0x567abc
                    if (hundredths % 100 == 0) {             // 0x567ad6
                        Branch(22);
                    }
                    else {
                        Branch(23);
                        ++men;
                    }
                    const s32 level = SignedWord(b + kBldLevel); // 0x567ad9
                    s32 arms = SignedWord(b + kBldArms);         // 0x567ae0
                    if (arms >= core::site::Function<TwoFn>(kHouseModelValueSite)(level, kMostArms)) { // 0x567af4
                        Branch(24);
                        arms = LevelValue(b, kMostArms); // 0x567b04
                    }
                    else {
                        Branch(25);
                    }
                    if (arms < men) { // 0x567b0e
                        Branch(26);
                    }
                    else {
                        Branch(27);
                        arms = men;
                    }
                    SetFixedDword(city + kMen + 4, FixedDword(city + kMen + 4) + U(arms)); // 0x567b18
                    break;
                }
                case 0xc: {
                    Branch(7);
                    const s32 hundredths = MenHundredths(b); // 0x5679b2, 0x5679b7
                    s32 men = hundredths / 100;              // 0x5679c9
                    if (hundredths % 100 == 0) {             // 0x5679e3
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        ++men;
                    }
                    s32 level = SignedWord(b + kBldLevel); // 0x5679e6
                    s32 goods = SignedWord(b + kBldGood72); // 0x5679ed
                    if (goods >= core::site::Function<TwoFn>(kHouseModelValueSite)(level, kMostGood72)) { // 0x567a01
                        Branch(10);
                        goods = LevelValue(b, kMostGood72); // 0x567a11
                    }
                    else {
                        Branch(11);
                    }
                    level = SignedWord(b + kBldLevel);   // 0x567a1b
                    s32 arms = SignedWord(b + kBldArms); // 0x567a22
                    if (arms >= core::site::Function<TwoFn>(kHouseModelValueSite)(level, kMostArms)) { // 0x567a36
                        Branch(12);
                        arms = LevelValue(b, kMostArms); // 0x567a46
                    }
                    else {
                        Branch(13);
                    }
                    s32 both = goods;
                    if (goods < arms) { // 0x567a52
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        both = arms;
                    }
                    if (men >= both) { // 0x567a58
                        Branch(16);
                        both = goods;
                        if (goods < arms) { // 0x567a62
                            Branch(18);
                        }
                        else {
                            Branch(19);
                            both = arms;
                        }
                    }
                    else {
                        Branch(17);
                        both = men;
                    }
                    const s32 menLeft = S(U(men) - U(both)); // 0x567a66
                    s32 armed = S(U(arms) - U(both));        // 0x567a68
                    if (menLeft >= armed) {                  // 0x567a6c
                        Branch(20);
                    }
                    else {
                        Branch(21);
                        armed = menLeft;
                    }
                    const u32 second = FixedDword(city + kMen + 4) + U(armed); // 0x567a7a
                    const u32 third = FixedDword(city + kMen + 8) + U(both);   // 0x567a82
                    SetFixedDword(city + kMen + 4, second);                    // 0x567a8a
                    SetFixedDword(city + kMen + 8, third);                     // 0x567a90
                    break;
                }
                default: // 2 .. 6
                    Branch(5);
                    others = true;
                    break;
                }
            }
            if (others) {
                const s32 hundredths = MenHundredths(b); // 0x567b2a, 0x567b2f
                s32 men = hundredths / 100;              // 0x567b41
                if (hundredths % 100 == 0) {             // 0x567b5b
                    Branch(28);
                }
                else {
                    Branch(29);
                    ++men;
                }
                SetFixedDword(city + kMen, FixedDword(city + kMen) + U(men)); // 0x567b5e
            }
            at = Dword(kHouseNext);              // 0x567b61
            if (S(at) < S(Dword(kHouseCount))) { // 0x567b6e
                Branch(30);
                continue;
            }
            Branch(31);
            break;
        }
    }

    const s32 all = S(FixedDword(city + kMen)); // 0x567b78
    s32 sixths = all / 6;                       // 0x567b80
    if (all % 6 == 0) {                         // 0x567b97
        Branch(32);
    }
    else {
        Branch(33);
        ++sixths;
    }
    SetFixedDword(city + kMen, U(sixths)); // 0x567b9c

    for (u32 k = 0;;) {
        const s32 men = S(FixedDword(city + kMen + k * 4)); // 0x567ba4
        s32 companies = men / 8;                            // 0x567ba9 .. 0x567baf
        if (men >= 0) {                                     // 0x567bb8
            Branch(34);
        }
        else {
            Branch(35);
        }
        if (men % 8 == 0) { // 0x567bbf
            Branch(36);
        }
        else {
            Branch(37);
            ++companies;
        }
        SetFixedDword(city + kCompanies + k * 4, U(companies)); // 0x567bc2
        ++k;
        if (k != 3) { // 0x567bc8
            Branch(38);
            continue;
        }
        Branch(39);
        break;
    }

    s32 room = 20;
    if (S(FixedDword(city + kRoom)) < room) { // 0x567bd7
        Branch(40);
    }
    else {
        Branch(41);
        for (u32 k = 3;;) {
            const u32 field = city + kCompanies + (k - 1) * 4; // the last one first
            const s32 companies = S(FixedDword(field));        // 0x567be4
            if (room >= companies) {                           // 0x567be8
                Branch(42);
                room = S(U(room) - U(companies)); // 0x567bf0
            }
            else {
                Branch(43);
                SetFixedDword(field, U(room)); // 0x567bea
                room = 0;
            }
            --k;
            if (k != 0) { // 0x567bf6
                Branch(44);
                continue;
            }
            Branch(45);
            break;
        }
    }

    if (FixedWord(city + kPalace) != 0) { // 0x567c00
        Branch(46);
        if (core::site::Function<NoneFn>(kPalaceRoadTileSite)() != 0) { // 0x567c1f
            Branch(50);
            return 0;
        }
        Branch(51);
    }
    else {
        Branch(47);
        const s32 times = S(FixedDword(city + kNoPalaceTimes) + 1u); // 0x567c02
        SetFixedDword(city + kNoPalaceTimes, U(times));              // 0x567c0b
        if (times <= 4) {                                            // 0x567c14
            Branch(48);
            return 0;
        }
        Branch(49);
    }
    SetFixedDword(city + kMen, 0);           // 0x567c27
    SetFixedDword(city + kMen + 4, 0);       // 0x567c2c
    SetFixedDword(city + kMen + 8, 0);       // 0x567c2f
    SetFixedDword(city + kCompanies, 0);     // 0x567c32
    SetFixedDword(city + kCompanies + 4, 0); // 0x567c34
    SetFixedDword(city + kCompanies + 8, 0); // 0x567c37
    return 0;                                // 0x567c3d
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

constexpr DWORD kCity = 0xfe6a58; // the one object this is called for (0x4838d3)

// The city's six numbers and its count; the list of houses with its count and the place in it (0x486050); the tile
// 0x4a3d40 finds, and the building it notes in the object of each model it asks (0x53c200: +4 of 16 bytes, 170).
const Region kSoldiersWrites[] = {{kCity + kNoPalaceTimes, 4},
                                  {kCity + kMen, 12},
                                  {kCity + kCompanies, 12},
                                  {kHouseCount, 4},
                                  {kHouseNext, 4},
                                  {kBuildingListTable.address, kBuildingListTable.count * kBuildingListTable.size},
                                  {kRoadY, 8},
                                  {0xfe4638 + 4, 4, 16, 170}};

const Callee kSoldiersCallees[] = {Ours(kHouseListFill), Twice(kHouseModelValueSite), Twice(kPalaceRoadTileSite)};

} // namespace

const Replaced kCitySoldiersCount{"soldiers_count", 0x567910, {0x83, 0xec, 0x0c, 0x53, 0x55, 0x56, 0x8b, 0xd9},
                                  Thiscall(0), Stateful(&CitySoldiersCount, kSoldiersWrites), Calls(kSoldiersCallees),
                                  Branches(52)};

} // namespace zeus::reimpl
