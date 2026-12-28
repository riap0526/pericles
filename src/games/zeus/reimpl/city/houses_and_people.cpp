// The people who leave the houses of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from the disassembly (0x487160, 0x4871b0,
// 0x5bfde0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), writes have the original's width, order and number, and eax is returned whole. ecx, edx and the flags
// are not reproduced.
//
// Not so for the turn of the random numbers in 0x5bfde0 (random_draw.h). The mark of the list's index that wraps is
// even where the jump (0x5bfe76) is not taken. The eight values drawn are written in another order (as many, with the
// same widths and values), and the registers are read from memory at each turn, where the original holds them from the
// function's start and reads them again after 0x5bff90. The memory is the same at each call and return.
//
// Kept as the original has it: when no figure can be made for the people who are too many, the house loses them and the
// population does not.
#include "games/zeus/reimpl/city/houses_and_people.h"

#include "games/zeus/reimpl/city/random_draw.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/population_houses.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Function;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;
using core::site::Function;

const core::site::Site kHouseWalkerCreateSite{"house_walker_create", 0x5bff90,
                                              {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x57, 0x8d, 0x04}};

namespace {

using namespace records;

using OneFn = int(__cdecl *)(int);
using HomelessFn = int(__cdecl *)(int x, int y, int people);
using WalkerFn = int(__thiscall *)(void *self, int building, int kind);

constexpr u32 kHighestBuilding = 0x91ebf8; // dword
constexpr u32 kHouseCount = 0x91ec7c;      // dword: how many houses the list has
constexpr u32 kHouseCursor = 0x91ec80;     // dword: the place after the one looked at

// The building's fields.
constexpr u32 kState = 0x00;     // byte: 1 in use
constexpr u32 kHouseSize = 0x05; // byte: not 0 for a house
constexpr u32 kX = 0x06, kY = 0x08; // words, signed
constexpr u32 kType = 0x10;      // word, signed
constexpr u32 kPeople = 0x1c;    // word, signed
constexpr u32 kRoom = 0x1e;      // word, signed: below 0 when too many live there
constexpr u32 kWalker = 0x2a;    // word: the citizen out for a walk
constexpr u32 kDirection = 0x34; // byte
constexpr u32 kWealth = 0xf4;    // dword, signed

constexpr int kHomelessKind = 3;

// Four rows of two dwords, the last one looked at first: the least +0xf4 and the kind of citizen.
constexpr u32 kWalkerRows = 0x65e898, kWalkerRowSize = 8;
constexpr int kWalkerRowCount = 4;
constexpr s32 kChanceOf = 200, kChanceHit = 0x7f;

} // namespace

// 0x487160. Marks: 0, 1 no figure made (0x48717c).
int __cdecl HomelessCreate(int x, int y, int people)
{
    const s32 made = Function<FigureCreateFn>(kFigureCreateSite)(1, kHomelessKind, x, y, 0, 1); // 0x487172
    if (made == 0) {                                                                            // 0x48717a
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 figure = FigureAt(made);
    SetByte(figure + 0x38, 6); // 0x48718e
    SetWord(figure + 0x36, 0);
    SetByte(figure + 0x64, U(people));
    return Function<OneFn>(kPopulationLeave)(people); // 0x4871a4
}

// 0x4871b0. Marks: 0, 1 no houses (0x4871bf); 2, 3 the house has not too many people (0x4871ea); 4, 5 some stay
// (0x487216); 6, 7 another house (0x487239).
int __cdecl HousesEvictOvercrowded()
{
    const s32 houses = S(Dword(kHouseCount)); // 0x4871b0
    SetDword(kHouseCursor, 0);                // 0x4871ba
    if (houses <= 0) {
        Branch(0);
        return 0;
    }
    Branch(1);
    s32 place = 0;
    while (true) {
        const s32 number = SignedWord(::zeus::kBuildingListTable.Start() +
                                      U(place) * ::zeus::kBuildingListTable.size); // 0x4871c3
        SetDword(kHouseCursor, U(place) + 1u);                                     // 0x4871cc
        const u32 house = BuildingAt(number);
        const s32 room = SignedWord(house + kRoom); // 0x4871e0
        if (room >= 0) {
            Branch(2);
        }
        else {
            Branch(3);
            const s32 x = SignedWord(house + kX); // 0x4871ec
            const s32 y = SignedWord(house + kY);
            const s32 tooMany = -room;
            Function<HomelessFn>(kHomelessCreate)(x, y, tooMany); // 0x487202
            const s32 people = SignedWord(house + kPeople);       // 0x487207: read after the call
            if (tooMany < people) {                               // 0x487214
                Branch(4);
                SetWord(house + kPeople, U(people) - U(tooMany)); // 0x487225
            }
            else {
                Branch(5);
                SetWord(house + kPeople, 0); // 0x487218
            }
        }
        place = S(Dword(kHouseCursor)); // 0x48722c
        if (place < S(Dword(kHouseCount))) {
            Branch(6);
        }
        else {
            Branch(7);
            return place;
        }
    }
}

namespace {

// Whether anybody may come out of the building: a house in use, of no type 9 .. 0xe, with people.
bool SendsWalkers(u32 building)
{
    if (Byte(building + kState) != 1) { // 0x5bfe1f
        Branch(2);
        return false;
    }
    Branch(3);
    if (Byte(building + kHouseSize) == 0) { // 0x5bfe28
        Branch(4);
        return false;
    }
    Branch(5);
    const s32 type = SignedWord(building + kType); // 0x5bfe2e
    if (type < 9) {                                // 0x5bfe35
        Branch(6);
    }
    else {
        Branch(7);
        if (type <= 0xe) { // 0x5bfe3a
            Branch(8);
            return false;
        }
        Branch(9);
    }
    if (Word(building + kPeople) == 0) { // 0x5bfe45
        Branch(10);
        return false;
    }
    Branch(11);
    return true;
}

} // namespace

// 0x5bfde0. The four rows are counted down and tested at the loop's end (no marks). Marks: 0, 1 no buildings
// (0x5bfdf8); 2 .. 11 SendsWalkers; 12, 13 below the row's limit (0x5bfe5b); 14 .. 19 the turn of the random numbers
// (0x5bfe76, 0x5bfeab, 0x5bfeb5); 20, 21 nobody comes out (0x5bff1d); 22, 23 another building (0x5bff76).
int __thiscall HousesSpawnRandomWalkers(void *self)
{
    const s32 highest = S(Dword(kHighestBuilding)); // 0x5bfde3
    if (highest < 1) {
        Branch(0);
        return highest;
    }
    Branch(1);
    s32 number = 1;
    while (true) {
        const u32 building = BuildingAt(number);
        if (SendsWalkers(building)) {
            for (int k = kWalkerRowCount - 1; k >= 0; --k) {
                const u32 row = kWalkerRows + static_cast<u32>(k) * kWalkerRowSize;
                const s32 wealth = S(Dword(building + kWealth)); // 0x5bfe50: again for each row
                if (wealth < S(Dword(row))) {                    // 0x5bfe59
                    Branch(12);
                    continue;
                }
                Branch(13);
                RandomDraw(14);                                   // 0x5bfe61
                if (S(Dword(kRandom15)) % kChanceOf != kChanceHit) { // 0x5bff1a
                    Branch(20);
                    continue;
                }
                Branch(21);
                const s32 kind = S(Dword(row + 4));                                  // 0x5bff1f
                Function<WalkerFn>(kHouseWalkerCreateSite)(self, number, kind); // 0x5bff2c
            }
        }
        const s32 last = S(Dword(kHighestBuilding)); // 0x5bff5f: again for each building
        ++number;
        if (number <= last) { // 0x5bff6c
            Branch(22);
        }
        else {
            Branch(23);
            return number;
        }
    }
}

namespace {

// What 0x567600 (kPopulationLeave) writes: the population, the people who left, the highest population.
#define POPULATION_WRITES {0xfe6a7c, 4}, {0xfe9150, 4}, {0xfeb0ec, 4}

const Region kHomelessWrites[] = {ZEUS_FIGURE_CREATE_WRITES, POPULATION_WRITES};
const Callee kHomelessCallees[] = {Twice(kFigureCreateSite), Ours(kPopulationLeave)};

const Region kEvictWrites[] = {ZEUS_FIGURE_CREATE_WRITES, POPULATION_WRITES, BuildingField(kPeople, 2),
                               {kHouseCursor, 4}};
const Callee kEvictCallees[] = {Ours(kHomelessCreate)};

#undef POPULATION_WRITES

const Region kWalkersWrites[] = {ZEUS_FIGURE_CREATE_WRITES, kRoamingScratchWrites, kFoundTileWrites, kAgoraPairWrites,
                                 BuildingField(kWalker, 2), BuildingField(kDirection, 1)};
const Callee kWalkersCallees[] = {Twice(kHouseWalkerCreateSite)};

} // namespace

const Replaced kHomelessCreate{"homeless_create", 0x487160, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04}, Cdecl(3),
                               Stateful(&HomelessCreate, kHomelessWrites), Calls(kHomelessCallees), Branches(2)};
const Replaced kHousesEvictOvercrowded{"houses_evict", 0x4871b0, {0x8b, 0x0d, 0x7c, 0xec, 0x91, 0x00, 0x33, 0xc0},
                                       Cdecl(0), Stateful(&HousesEvictOvercrowded, kEvictWrites),
                                       Calls(kEvictCallees), Branches(8)};
const Replaced kHousesSpawnRandomWalkers{"house_walkers_random", 0x5bfde0,
                                         {0x83, 0xec, 0x0c, 0xa1, 0xf8, 0xeb, 0x91, 0x00}, Thiscall(0),
                                         Stateful(&HousesSpawnRandomWalkers, kWalkersWrites), Calls(kWalkersCallees),
                                         Branches(24)};

} // namespace zeus::reimpl
