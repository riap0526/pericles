// How many people can work, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4865a0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. The
// buildings and the list of houses are counted from where their tables are now; the tables of percentages and the map
// do not move (core/hook/site.h AtFixed). ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/city/labor_available.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/figure/army_recount.h"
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
void SetWord(u32 address, u32 v)
{
    *At<volatile u16>(address) = static_cast<u16>(v);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}

using NoneFn = int(__cdecl *)();
using TwoFn = int(__cdecl *)(int a, int b);
using ThreeFn = int(__cdecl *)(int a, int b, int c);

// The building's fields.
constexpr u32 kInUse = 0x00;   // byte: 1
constexpr u32 kSize = 0x03;    // byte
constexpr u32 kX = 0x06;       // word, signed
constexpr u32 kY = 0x08;       // word, signed
constexpr u32 kType = 0x10;    // word, signed
constexpr u32 kPeople = 0x1c;  // word, signed
constexpr u32 kRoadX = 0x26;   // word, signed
constexpr u32 kRoadY = 0x28;   // word, signed
constexpr u32 kWorkers = 0x40; // word
constexpr u32 kFlags = 0xc4;   // byte: bit 0
constexpr u32 kNoCost = 0xda;  // byte

constexpr u32 kDifficulty = 0xf2a988, kPopularity = 0xfe6a70;
constexpr u32 kDifficultyShare = 0x6335c4, kWageShare = 0x6335d8, kPopularityShare = 0x6335f0; // dwords: percentages
constexpr u32 kHouseCount = 0x91ec7c, kHousesListed = 0x91ec80, kBuildingHighest = 0x91ebf8;
constexpr u32 kAvailable = 0xfe9580;
constexpr u32 kCalledUp = 0xfeb458;
constexpr u32 kSwitch = 0xfeaf24, kWordAede = 0xfeaede, kDwordAea0 = 0xfeaea0;
constexpr u32 kCityBuilding = 0xfe91e8;
constexpr u32 kMapFirst = 0xda2f80;    // dword: the map's first tile
constexpr u32 kRoadLabels = 0xc4f288;  // byte a tile
constexpr s32 kMapRow = 228;
constexpr s32 kWorkerCost = 5;

u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

} // namespace

const core::site::Site kWageLevelNearestSite{"wage_level_nearest", 0x569610,
                                             {0xa1, 0x34, 0x69, 0xfe, 0x00, 0x53, 0x55, 0x56}};

// 0x4865a0. The cost of a building's workers is asked for three times (0x4867b5, 0x4867da, 0x48680c), as the original
// does. Marks: the popularity 0, 1 below 0x50 (0x4865ca); 2, 3 below 0x41 (0x4865d6); 4, 5 below 0x23 (0x4865e2); 6, 7
// no houses (0x486611); 8, 9 nobody in it (0x48663f); 10, 11 a type below 9 (0x48664b); 12, 13 up to 0xe (0x486650);
// 14, 15 more houses (0x486658); 16, 17 no buildings (0x4866a3); 18, 19 not in use (0x4866b5); 20, 21 not the type 0x88
// (0x4866c6); 22, 23 its flag set (0x4866d3); 24, 25 no road (0x4866fc); 26, 27 not the type 0x84 (0x48670b); 28, 29
// 0xfeaf24 is 0 (0x48671f); 30, 31 0xfeaede is not (0x48672c); 32, 33 0xfeaea0 below 4 (0x486735); 34, 35 not the road
// network of the building 0xfe91e8 (0x48679a); 36, 37 +0xda is 0 (0x4867a5); 38, 39 too few people left (0x4867c5);
// 40, 41 +0xda is 0 (0x4867ca); 42, 43 again (0x4867ee); 44, 45 more buildings (0x486843); 46, 47 not below 0
// (0x48684f).
int __cdecl LaborAvailableRecalc()
{
    const TwoFn cost = core::site::Function<TwoFn>(kBuildingCostSite);
    const ThreeFn road = core::site::Function<ThreeFn>(kRoadAccessSite);
    const u32 byDifficulty = FixedDword(kDifficultyShare + Dword(kDifficulty) * 4); // 0x4865a8
    const u32 wage = U(core::site::Function<NoneFn>(kWageLevelNearestSite)());      // 0x4865b5
    const s32 popularity = S(Dword(kPopularity));                                   // 0x4865ba
    const u32 byWage = FixedDword(kWageShare + wage * 4);                           // 0x4865c0
    u32 step = 0;
    if (popularity < 0x50) { // 0x4865ca
        Branch(0);
        if (popularity < 0x41) { // 0x4865d6
            Branch(2);
            if (popularity < 0x23) { // 0x4865e2
                Branch(4);
                step = popularity >= 0x14 ? 1u : 0u; // 0x4865f0: no jump
            }
            else {
                Branch(5);
                step = 2;
            }
        }
        else {
            Branch(3);
            step = 3;
        }
    }
    else {
        Branch(1);
        step = 4;
    }
    const u32 percent = FixedDword(kPopularityShare + step * 4) + byWage + byDifficulty; // 0x4865f5
    const s32 houses = S(Dword(kHouseCount));                                            // 0x486600
    u32 people = 0;
    SetDword(kHousesListed, 0); // 0x48660b
    if (houses <= 0) {          // 0x486611
        Branch(6);
    }
    else {
        Branch(7);
        SetDword(kHousesListed, U(houses)); // 0x48661a
        s32 left = houses;
        for (u32 entry = kBuildingListTable;; entry += kBuildingListTable.size) {
            const u32 house = BuildingAt(U(SignedWord(entry))); // 0x486620
            const s32 here = SignedWord(house + kPeople);       // 0x486635
            if (here <= 0) {                                    // 0x48663f
                Branch(8);
            }
            else {
                Branch(9);
                const s32 type = SignedWord(house + kType); // 0x486641
                bool common = true;
                if (type < 9) { // 0x48664b
                    Branch(10);
                }
                else {
                    Branch(11);
                    if (type <= 0x0e) { // 0x486650
                        Branch(12);
                        common = false;
                    }
                    else {
                        Branch(13);
                    }
                }
                if (common) {
                    people += U(here); // 0x486655
                }
            }
            --left;
            if (left != 0) { // 0x486658
                Branch(14);
                continue;
            }
            Branch(15);
            break;
        }
    }
    SetDword(kAvailable, U(S(people * percent) / 100));     // 0x48665a .. 0x48666e
    core::reimpl::Function<NoneFn>(kArmiesRecount)();       // 0x486674
    const u32 soldiers = Dword(kCalledUp);             // 0x486679
    const u32 before = Dword(kAvailable);                   // 0x48668c
    u32 eax = Dword(kBuildingHighest);                      // 0x486696
    SetDword(kAvailable, before - soldiers * 6u);           // 0x48669d
    s32 number = 1;
    if (S(eax) < number) { // 0x4866a3
        Branch(16);
    }
    else {
        Branch(17);
        for (u32 b = BuildingAt(1);; b += kBuildingTable.size) {
            do {
                if (Byte(b + kInUse) != 1) { // 0x4866b5
                    Branch(18);
                    break;
                }
                Branch(19);
                const u16 type = Word(b + kType); // 0x4866bb
                if (type == 0x88) {               // 0x4866c6
                    Branch(21);
                    SetWord(b + kWorkers, 0);         // 0x4866c8
                    if ((Byte(b + kFlags) & 1) != 0) { // 0x4866d3
                        Branch(22);
                        break;
                    }
                    Branch(23);
                    const s32 y = SignedWord(b + kY); // 0x4866d9
                    const s32 x = SignedWord(b + kX);
                    if (road(x, y, Byte(b + kSize)) == 0) { // 0x4866f2, 0x4866fc
                        Branch(24);
                        break;
                    }
                    Branch(25);
                }
                else {
                    Branch(20);
                    if (type != 0x84) { // 0x48670b
                        Branch(26);
                        break;
                    }
                    Branch(27);
                    const u32 on = Dword(kSwitch); // 0x486711
                    SetWord(b + kWorkers, 0);      // 0x486716
                    if (on == 0) {                 // 0x48671f
                        Branch(28);
                        break;
                    }
                    Branch(29);
                    if (Word(kWordAede) != 0) { // 0x48672c
                        Branch(30);
                    }
                    else {
                        Branch(31);
                        if (S(Dword(kDwordAea0)) < 4) { // 0x486735
                            Branch(32);
                            break;
                        }
                        Branch(33);
                    }
                    const u32 city = BuildingAt(Dword(kCityBuilding)); // 0x48673b
                    const s32 cityY = SignedWord(city + kRoadY);       // 0x486750
                    const s32 cityX = SignedWord(city + kRoadX);
                    const u32 mapFirst = Dword(kMapFirst); // 0x486767
                    const s32 ownY = SignedWord(b + kRoadY);
                    const s32 ownX = SignedWord(b + kRoadX);
                    const u8 own = *AtFixed<volatile u8>(kRoadLabels + mapFirst + U(ownX + ownY * kMapRow)); // 0x48678a
                    const u8 theirs =
                        *AtFixed<volatile u8>(kRoadLabels + mapFirst + U(cityX + cityY * kMapRow)); // 0x486791
                    if (own != theirs) { // 0x48679a
                        Branch(34);
                        break;
                    }
                    Branch(35);
                }
                s32 needs = 0;
                if (Byte(b + kNoCost) == 0) { // 0x4867a5
                    Branch(36);
                    needs = cost(SignedWord(b + kType), kWorkerCost); // 0x4867b5
                }
                else {
                    Branch(37);
                }
                const u32 available = Dword(kAvailable); // 0x4867bd
                if (S(available) < needs) {              // 0x4867c5
                    Branch(38);
                    SetWord(b + kWorkers, available); // 0x486824
                    SetDword(kAvailable, 0);
                    break;
                }
                Branch(39);
                needs = 0;
                if (Byte(b + kNoCost) == 0) { // 0x4867ca
                    Branch(40);
                    needs = cost(SignedWord(b + kType), kWorkerCost); // 0x4867da
                }
                else {
                    Branch(41);
                }
                SetWord(b + kWorkers, U(needs)); // 0x4867e2
                if (Byte(b + kNoCost) == 0) {    // 0x4867ee
                    Branch(42);
                    needs = cost(SignedWord(b + kType), kWorkerCost); // 0x48680c
                }
                else {
                    Branch(43);
                    needs = 0;
                }
                SetDword(kAvailable, Dword(kAvailable) - U(needs)); // 0x4867fa, 0x48681c
            } while (false);
            eax = Dword(kBuildingHighest); // 0x486835
            ++number;
            if (number <= S(eax)) { // 0x486843
                Branch(44);
                continue;
            }
            Branch(45);
            break;
        }
    }
    if (S(Dword(kAvailable)) >= 0) { // 0x48684f
        Branch(46);
    }
    else {
        Branch(47);
        SetDword(kAvailable, 0); // 0x486851
    }
    return S(eax);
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

// The records are the game's own address and count (core/reimpl maps them). The first three are this function's, the
// fourth is written by 0x4a3b40, and the rest is what the recount of the armies (0x4de210) declares.
const Region kLaborWrites[] = {
    {kHousesListed, 4},
    {kAvailable, 4},
    {kBuildingTable.address + kWorkers, 2, kBuildingTable.size, kBuildingTable.count},
    {0xf13940, 8},
    {kArmyTable.address, kArmyTable.size, kArmyTable.size, kArmyTable.count},
    {kFigureTable.address + 0x62, 1, kFigureTable.size, kFigureTable.count},
    {kBuildingTable.address + 0xe4, 4, kBuildingTable.size, kBuildingTable.count},
    {0x917426, 1, 0x7c, 150},
    {0xdb69c0, 99},
    {0xdb6a24, 99 * 4},
    {0xef57c8, 16},
    {0xfe91d2, 4},
    {0xfeb0b6, 1},
    {0xfeb0bb, 3},
    {0xfeb0bf, 1},
    {0xfeb430, 12},
    {0xfeb458, 12},
    {0x91ea0c, 4},
};
const Callee kLaborCallees[] = {Twice(kWageLevelNearestSite), Ours(kArmiesRecount), Twice(kRoadAccessSite),
                                Twice(kBuildingCostSite)};

} // namespace

const Replaced kLaborAvailableRecalc{"labor_recalc", 0x4865a0, {0xa1, 0x88, 0xa9, 0xf2, 0x00, 0x53, 0x55, 0x56},
                                     Cdecl(0), Stateful(&LaborAvailableRecalc, kLaborWrites), Calls(kLaborCallees),
                                     Branches(48)};

} // namespace zeus::reimpl
