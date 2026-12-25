// Helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) for the goods
// figures bring to buildings and for a house's image group, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump table has one mark for each
// of its distinct targets, besides the two of the range check before it. building_add_input_goods works out the
// capacity three times through three tables with the same index bytes; the building type it indexes them with is one
// of the seven its first table lets through (unchanged since), so the range checks before them are never taken and
// four of the seven targets of each are never reached: those edges have no marks, the code behind them is kept.
//
// Every game variable is reached through At or, where the original indexes a table that never moves with a number it
// does not check, AtFixed (core/hook/site.h). A record of a table that can move is counted from where the table is now
// (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits (a number outside an
// array reads or writes what the original reads or writes there; no range check is added). Each write has the
// original's width and order. eax is returned as the original leaves it, all 32 bits; ecx, edx and the flags are not
// reproduced (no call site reads them). The function of the game that is still the original's is called through its
// address, the replaced ones through the addresses of their registrations.
#include "games/zeus/reimpl/figure_goods.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/day_slot_helpers.h"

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
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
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

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// figure * 0x184 as the original computes it, in 32 bits.
constexpr u32 FigureRec(u32 figure)
{
    return figure * 97u * 4u;
}
// building * 35 as the original computes it (* 8, - the number, * 5); the record is that times 8.
constexpr u32 Building35(u32 building)
{
    return (building * 8u - building) * 5u;
}

// The capacity tables' groups (the targets of the dword tables at 0x48c79c, 0x48c868 and 0x48c934, in their order),
// by the type less 0x29 (0 .. 0xaf; the index bytes at 0x48c7b8, 0x48c884 and 0x48c950 are the same).
enum CapGroup { kCap500, kCap300, kCap800, kCap400, kCap100000, kCap600, kCap200 };
CapGroup CapGroupOf(u32 index)
{
    switch (index) {
    case 0x00: case 0x01: case 0x09: case 0xaa: return kCap500;                                // 41, 42, 50, 211
    case 0x07: case 0x0c: case 0x0d: case 0x28: case 0x5e: case 0x5f: return kCap300;         // 48, 53, 54, 81, 135, 136
    case 0x08: case 0x5c: case 0xac: return kCap800;                                          // 49, 133, 213
    case 0x0e: case 0xab: return kCap400;                                                     // 55, 212
    case 0x51: return kCap100000;                                                             // 122
    case 0xaf: return kCap600;                                                                // 216
    default: return kCap200;
    }
}
s32 CapOf(CapGroup g)
{
    switch (g) {
    case kCap500: return 500;
    case kCap300: return 300;
    case kCap800: return 800;
    case kCap400: return 400;
    case kCap100000: return 100000;
    case kCap600: return 600;
    default: return 200;
    }
}

using MainFn = int(__cdecl *)(int building);
using ScienceFn = int(__cdecl *)(int flag);
using LevelFn = int(__cdecl *)(int level);

} // namespace

// 0x48c410 (building, amount, good). The building is checked only for 0 or less. The type is sign-extended; the
// good is compared as a whole dword. A good with no place in the table at 0x48c768 (below 7, 8, 15 .. 17, above 19)
// wants -1, which a building whose +0x12 is 0xffff takes. The sums are 32-bit, the stores their low 16 bits.
int __cdecl BuildingAddInputGoods(int building, int amount, int good)
{
    if (building <= 0) { // 0x48c419, 0x48c420
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 b = Building35(U(building)) * 8u + kBuildingTable; // 0x48c426 .. 0x48c432
    const s32 type = SignedWord(b + kBuildingType);          // 0x48c435
    const u32 t = U(type) - 0x35u;                           // 0x48c43c
    if (t > 0x9fu) {                                         // 0x48c43f, 0x48c445
        Branch(2);
        return 0;
    }
    Branch(3);
    switch (t) { // 0x48c44b .. 0x48c453
    case 0x00:
    case 0x01:
    case 0x02:
    case 0x50:
    case 0x52:
    case 0x53:
    case 0x9f:
        Branch(4); // 0x48c45a
        break;
    default:
        Branch(5); // 0x48c6b6
        return 0;
    }
    if (type != 0x88) { // 0x48c45e, 0x48c463
        Branch(6);
    }
    else {
        Branch(7);
        if (good != 0x12) { // 0x48c465, 0x48c468
            Branch(8);
        }
        else {
            Branch(9);
            if (Word(b + kBuildingWordDe) != 7) { // 0x48c46a, 0x48c472
                Branch(10);
                return 0;
            }
            Branch(11);
            const u16 cw = Word(b + kBuildingCounterDc); // 0x48c478
            const s32 c = static_cast<s16>(cw);          // 0x48c47f
            if (c >= 300) {                              // 0x48c482, 0x48c488
                Branch(12);
                return 0;
            }
            Branch(13);
            u32 over = 0;
            if (S(U(c) + U(amount)) < 300) { // 0x48c492 .. 0x48c49b
                Branch(14);
            }
            else {
                Branch(15);
                over = U(c) + U(amount) - 300u; // 0x48c49d
            }
            SetWord(b + kBuildingCounterDc, static_cast<u16>(cw - over + U(amount))); // 0x48c4a4 .. 0x48c4ab
            return S(U(amount) - over);                                             // 0x48c4a9
        }
    }
    const u32 g = U(good) - 7u; // 0x48c4b6
    s32 wanted;
    if (g > 0xcu) { // 0x48c4b9, 0x48c4bc
        Branch(16);
        wanted = -1; // 0x48c504
    }
    else {
        Branch(17);
        switch (g) { // 0x48c4be
        case 0:
            Branch(18);
            wanted = 1; // 0x48c4c5
            break;
        case 2:
            Branch(19);
            wanted = 2; // 0x48c4fd
            break;
        case 3:
            Branch(20);
            wanted = 3; // 0x48c4cc
            break;
        case 4:
            Branch(21);
            wanted = 8; // 0x48c4ef
            break;
        case 5:
            Branch(22);
            wanted = 4; // 0x48c4d3
            break;
        case 6:
            Branch(23);
            wanted = 5; // 0x48c4da
            break;
        case 7:
            Branch(24);
            wanted = 6; // 0x48c4e1
            break;
        case 11:
            Branch(25);
            wanted = 7; // 0x48c4e8
            break;
        case 12:
            Branch(26);
            wanted = 9; // 0x48c4f6
            break;
        default: // 1, 8, 9, 10
            Branch(27);
            wanted = -1; // 0x48c504
            break;
        }
    }
    if (SignedWord(b + kBuildingWord12) != wanted) { // 0x48c507 .. 0x48c510
        Branch(28);
        return 0;
    }
    Branch(29);
    const u32 index = U(type) - 0x29u; // 0x48c516: 12, 13, 14, 92, 94, 95 or 171
    s32 cap = 200;                     // 0x48c55a (index above 0xaf: not reached)
    if (index <= 0xafu) {              // 0x48c519, 0x48c51f
        Branch(30);
        const CapGroup grp = CapGroupOf(index); // 0x48c521 .. 0x48c529
        switch (grp) {
        case kCap300: Branch(31); break; // 0x48c530
        case kCap800: Branch(32); break; // 0x48c545
        case kCap400: Branch(33); break; // 0x48c54c
        default: break;                  // 0x48c537, 0x48c53e, 0x48c553, 0x48c55a: not reached
        }
        cap = CapOf(grp);
    }
    const u16 sw = Word(b + kBuildingStock3c); // 0x48c55f
    const s32 s = static_cast<s16>(sw);        // 0x48c566
    if (s >= cap) {                            // 0x48c569, 0x48c56b
        Branch(34);
        return 0;
    }
    Branch(35);
    s32 cap2 = 200; // 0x48c5b2 (not reached)
    if (index <= 0xafu) { // 0x48c571, 0x48c577
        Branch(36);
        const CapGroup grp = CapGroupOf(index); // 0x48c579 .. 0x48c581
        switch (grp) {
        case kCap300: Branch(37); break; // 0x48c588
        case kCap800: Branch(38); break; // 0x48c59d
        case kCap400: Branch(39); break; // 0x48c5a4
        default: break;                  // 0x48c58f, 0x48c596, 0x48c5ab, 0x48c5b2: not reached
        }
        cap2 = CapOf(grp);
    }
    if (S(U(s) + U(amount)) < cap2) { // 0x48c5b7 .. 0x48c5c2
        Branch(40);
        SetWord(b + kBuildingStock3c, static_cast<u16>(sw - 0u + U(amount))); // 0x48c6a0 .. 0x48c6aa
        return amount;                                                       // 0x48c6a8
    }
    Branch(41);
    s32 cap3 = 200; // 0x48c685 (not reached)
    if (index <= 0xafu) { // 0x48c5c8, 0x48c5ce
        Branch(42);
        const CapGroup grp = CapGroupOf(index); // 0x48c5d4 .. 0x48c5dc
        switch (grp) {
        case kCap300: Branch(43); break; // 0x48c5e3
        case kCap800: Branch(44); break; // 0x48c634
        case kCap400: Branch(45); break; // 0x48c64f
        default: break;                  // 0x48c5fe, 0x48c619, 0x48c66a, 0x48c685: not reached
        }
        cap3 = CapOf(grp);
    }
    const u32 over = U(s) - U(cap3) + U(amount);                             // what does not fit in the store
    SetWord(b + kBuildingStock3c, static_cast<u16>(sw - over + U(amount))); // the store
    return S(U(amount) - over);                                             // what went in
}

// 0x491ef0 (figure). The kind less 15 (unsigned, 0 .. 0x3c) goes through the bytes at 0x491f94 and the table at
// 0x491f88. The building (+0x5e, sign-extended) is not checked; for kind 15 the flag goes to its main building
// (building_main) and the count stays on the building itself. The count is a byte: raised, then cleared when it is
// 5 or more.
int __cdecl DeliveryMarkBuilding(int figure)
{
    const u32 f = FigureRec(U(figure)) + kFigureTable;           // 0x491ef0 .. 0x491eff
    const u32 kind = Byte(f + kFigureRecType);                     // 0x491f02
    const s32 b = SignedWord(f + kFigureRecBuilding5e);            // 0x491f08
    const u32 k = kind - 15u;                                      // 0x491f0f, 0x491f11
    if (k > 0x3cu) {                                               // 0x491f14, 0x491f17
        Branch(0);
    }
    else {
        Branch(1);
        switch (k) { // 0x491f19 .. 0x491f21
        case 0: {
            Branch(2);                                                                 // 0x491f28
            const s32 m = core::reimpl::Function<MainFn>(kBuildingMain)(b);            // 0x491f29
            SetByte(Building35(U(m)) * 8u + kBuildingTable + kBuildingByteA9, 0x20);       // 0x491f2e .. 0x491f3d
            break;
        }
        case 1:
        case 3:
        case 0x3a:
        case 0x3b:
        case 0x3c:
            Branch(3);                                                           // 0x491f47
            SetByte(Building35(U(b)) * 8u + kBuildingTable + kBuildingByteA9, 0x20); // 0x491f53
            break;
        default:
            Branch(4); // 0x491f5b
            break;
        }
    }
    const u32 r = Building35(U(b));                              // 0x491f5b .. 0x491f65
    const u32 count = r * 8u + kBuildingTable + kBuildingByteAb;
    const u8 v = static_cast<u8>(Byte(count) + 1u); // 0x491f68, 0x491f6f
    SetByte(count, v);                              // 0x491f73
    if (v < 5u) {                                   // 0x491f7a, 0x491f7d
        Branch(5);
    }
    else {
        Branch(6);
        SetByte(count, 0); // 0x491f7f
    }
    return S(r);
}

// 0x494e40 (level). science_names (still the original's) is asked with 0; only its al is tested. The level is not
// checked.
int __cdecl HouseImageGroupLevel(int level)
{
    const u32 science = U(core::site::Function<ScienceFn>(kScienceNamesSite)(0)); // 0x494e40 .. 0x494e47
    if ((science & 0xffu) == 0) {                                                  // 0x494e4a, 0x494e4c
        Branch(0);
        return S(FixedDword(kHouseGroups + U(level) * 4u)); // 0x494e5e
    }
    Branch(1);
    return S(FixedDword(kHouseGroupsPoseidon + U(level) * 4u)); // 0x494e52
}

// 0x494e70 (building). The building's +0x12, sign-extended, not checked.
int __cdecl HouseImageGroup(int building)
{
    // 0x494e70 .. 0x494e80
    const s32 level = SignedWord(Building35(U(building)) * 8u + kBuildingTable + kBuildingWord12);
    return core::reimpl::Function<LevelFn>(kHouseImageGroupLevel)(level);                    // 0x494e89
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

// A field of every building.
constexpr Region BuildingField(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}

// The buildings' +0x3c and +0xdc.
const Region kInputWrites[] = {BuildingField(kBuildingStock3c, 2), BuildingField(kBuildingCounterDc, 2)};
// The buildings' +0xa9 and +0xab (building_main writes nothing).
const Region kDeliveryWrites[] = {BuildingField(kBuildingByteA9, 1), BuildingField(kBuildingByteAb, 1)};
// The two house image group functions write nothing themselves and call originals that write nothing (science_names
// only reads). They are registered as stateful all the same, because core/reimpl lets a pure registration call only
// pure replaced functions, not an original run in both sides. A stateful registration needs a region: this one, a
// dword outside the saved game that only 0x48a580 writes (neither of the two, nor their callees, reaches it), so
// declaring it changes nothing in what the comparison sees and costs four bytes to back up.
const Region kHouseWrites[] = {{kStorageGoodToGet, 4}};

const Callee kDeliveryCallees[] = {Ours(kBuildingMain)};
const Callee kLevelCallees[] = {Twice(kScienceNamesSite)};
const Callee kHouseCallees[] = {Ours(kHouseImageGroupLevel)};

} // namespace

const Replaced kBuildingAddInputGoods{"building_add_input_goods", 0x48c410, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x55, 0x56, 0x33},
                                      Cdecl(3), Stateful(&BuildingAddInputGoods, kInputWrites), Branches(46)};
const Replaced kDeliveryMarkBuilding{"delivery_mark_building", 0x491ef0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0x49},
                                     Cdecl(1), Stateful(&DeliveryMarkBuilding, kDeliveryWrites), Calls(kDeliveryCallees),
                                     Branches(7)};
const Replaced kHouseImageGroupLevel{"house_image_group_level", 0x494e40, {0x6a, 0x00, 0xe8, 0xa9, 0xb2, 0xf8, 0xff, 0x83},
                                     Cdecl(1), Stateful(&HouseImageGroupLevel, kHouseWrites), Calls(kLevelCallees),
                                     Branches(2)};
const Replaced kHouseImageGroup{"house_image_group", 0x494e70, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(1),
                                Stateful(&HouseImageGroup, kHouseWrites), Calls(kHouseCallees), Branches(0)};

} // namespace zeus::reimpl
