// Helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that single
// kinds of figure use, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump table has one mark for each
// of its distinct targets. Loops whose count is fixed and tested at the bottom (the vendor's assistant's eight steps,
// the horse's two exits) have no marks of their own besides those of their jumps; the storehouseman's loop of four
// tries is tested at the top with the count just set to 4, so the check before the opening try never leaves it: only
// the marks of that check, whose taken side is reached when the four tries are used up.
//
// Every game variable is reached through At or, where the original indexes a table that never moves with a number it
// does not check, AtFixed (core/hook/site.h). A record of a table that can move is counted from where the table is now
// (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits (a number outside an
// array reads or writes what the original reads or writes there; no range check is added). Each write has the
// original's width and order, reads and writes interleaved as there. eax is returned as the original leaves it, all 32
// bits; ecx, edx and the flags are not reproduced (no call site reads them). The functions of the game that are still
// the original's are called through their addresses.
#include "games/zeus/reimpl/figure_carriers.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/routing_path.h"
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
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;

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
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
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
// Where a game variable is, as a number: what the original leaves in a register when it has computed that address.
u32 AddressOf(u32 address)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(At<volatile u16>(address)));
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// building * 0x118 as the original computes it (* 7, * 5, * 8), in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 35u * 8u;
}
// figure * 0x184 as the original computes it (* 3, * 32, + the number, * 4), in 32 bits.
constexpr u32 FigureRec(u32 figure)
{
    return figure * 97u * 4u;
}

using UnloadFn = int(__thiscall *)(void *self, int building, int figure);
using FigureStatFn = int(__cdecl *)(int figure, int item);
using AttackableFn = int(__cdecl *)(int grid);

} // namespace

const core::site::Site kFigureStatSite{"figure_stat", 0x4e1b20, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x57, 0x8d}};

// 0x4aaf60 (figure, building). The type is that of the figure's +0x5e building (sign-extended, not checked), compared
// as a word; the building that gets the load is the argument. The load is the figure's byte +0x6f, zero-extended.
// The stock word is raised by the load (16 bits), read again and capped at 500 (a signed word compare).
int __thiscall GrowerAddHarvest(void *self, int figure, int building)
{
    static_cast<void>(self);
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    const s32 home = SignedWord(f + kFigureRecBuilding5e);                // 0x4aaf6f
    const u16 type = Word(Rec(U(home)) + kBuildingTable + kBuildingType);     // 0x4aaf82
    const u32 rec = Rec(U(building)) + kBuildingTable;
    if (type == 0x24) { // 0x4aaf8a, 0x4aaf8e
        Branch(0);
        const u8 load = Byte(f + kFigureRecLoad);                          // 0x4aaf94
        const u32 stock = rec + kBuildingStock3c;                  // 0x4aafab .. 0x4aafc2
        SetWord(stock, static_cast<u16>(Word(stock) + load));
        if (static_cast<s16>(Word(stock)) < 0x1f4) {
            Branch(2);
        }
        else {
            Branch(3);
            SetWord(stock, 0x1f4);
        }
        SetDword(kGrowerTotal24, Dword(kGrowerTotal24) + load);           // 0x4aafcc .. 0x4aafd9
        return load;
    }
    Branch(1);
    const u8 load = Byte(f + kFigureRecLoad); // 0x4aafe6
    if (type == 0xd9) {                       // 0x4aafec, 0x4aaff8
        Branch(4);
        const u32 stock = rec + kBuildingStock3c;          // 0x4ab004 .. 0x4ab01b
        SetWord(stock, static_cast<u16>(Word(stock) + load));
        if (static_cast<s16>(Word(stock)) < 0x1f4) {
            Branch(6);
        }
        else {
            Branch(7);
            SetWord(stock, 0x1f4);
        }
        SetDword(kGrowerTotalD9, Dword(kGrowerTotalD9) + load);    // 0x4ab025 .. 0x4ab032
        return load;
    }
    Branch(5);
    const u32 stock = rec + kBuildingCounterDc;              // 0x4ab045 .. 0x4ab05c
    SetWord(stock, static_cast<u16>(Word(stock) + load));
    if (static_cast<s16>(Word(stock)) < 0x1f4) {
        Branch(8);
    }
    else {
        Branch(9);
        SetWord(stock, 0x1f4);
    }
    SetDword(kGrowerTotalOther, Dword(kGrowerTotalOther) + load);    // 0x4ab066 .. 0x4ab073
    return load;
}

// 0x4ab080 (building, figure). The quotient is the original's multiply by 0x88888889 (a signed division by 1920 that
// rounds toward 0); the figure gets its low byte.
int __thiscall GrowerUnload(void *self, int building, int figure)
{
    static_cast<void>(self);
    const u32 rec = Rec(U(building)) + kBuildingTable;
    const u16 flags = Word(rec + kBuildingFieldFlags); // 0x4ab093
    if ((flags & 0x8000u) == 0) {                      // 0x4ab09a, 0x4ab09d
        Branch(0);
        return S((U(building) * 7u & 0xffff0000u) | flags); // eax: building * 7 with ax the word read
    }
    Branch(1);
    SetWord(rec + kBuildingFieldFlags, static_cast<u16>(flags & 0x7fffu)); // 0x4ab0a5
    const s32 scaled = S(U(SignedWord(rec + kBuildingProgress)) * 100u);  // 0x4ab0ac .. 0x4ab0be
    const s32 high = static_cast<s32>((static_cast<s64>(static_cast<s32>(0x88888889u)) * scaled) >> 32); // 0x4ab0c1
    s32 q = S(U(high) + U(scaled)) >> 10;                                   // 0x4ab0c3, 0x4ab0c5
    q = S(U(q) + (U(q) >> 31));                                             // 0x4ab0c8 .. 0x4ab0cd
    SetWord(rec + kBuildingProgress, 0);                                    // 0x4ab0dd
    SetWord(rec + kBuildingWord2a, 0);                                      // 0x4ab0e4
    SetByte(FigureRec(U(figure)) + kFigureTable + kFigureRecLoad, static_cast<u8>(q)); // 0x4ab0eb
    return 0;
}

// 0x4ab6f0 (figure). The countdown lowered is the current figure's (0xef57ec), the rest is the argument's. While it is
// above 0, eax is the address of that countdown in the figure table with its low half the new count.
int __thiscall GrowerFinishWork(void *self, int figure)
{
    static_cast<void>(self);
    const u32 waitAt = FigureRec(Dword(kFigureCurrent)) + kFigureTable + kFigureRecWait; // 0x4ab6f0 .. 0x4ab6fb
    SetWord(waitAt, static_cast<u16>(Word(waitAt) - 1u));                                 // 0x4ab6fd
    const u16 left = Word(waitAt);                                                         // 0x4ab70c
    if (static_cast<s16>(left) > 0) {                                                      // 0x4ab714, 0x4ab717
        Branch(0);
        return S((AddressOf(waitAt) & 0xffff0000u) | left);
    }
    Branch(1);
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    const s32 home = SignedWord(f + kFigureRecBuilding5e); // 0x4ab728
    SetByte(f + kFigureRecAction, 6);                      // 0x4ab72f
    const u32 rec = Rec(U(home)) + kBuildingTable;
    const u16 flags = Word(rec + kBuildingFieldFlags);                                   // 0x4ab745
    SetWord(rec + kBuildingFieldFlags, static_cast<u16>((flags & 0x80a0u) | 0xa0u));     // 0x4ab74c .. 0x4ab755
    SetWord(rec + kBuildingWord2a, 0);                                                   // 0x4ab75c
    return S(f - kFigureTable); // eax: figure * 0x184
}

// 0x4ab830 (figure). The same countdown; while it is above 0, eax is the address of that countdown in the figure
// table. The original's ecx (self) is handed on to grower_unload unchanged.
int __thiscall GrowerReturnHome(void *self, int figure)
{
    const u32 waitAt = FigureRec(Dword(kFigureCurrent)) + kFigureTable + kFigureRecWait; // 0x4ab830 .. 0x4ab83b
    SetWord(waitAt, static_cast<u16>(Word(waitAt) - 1u));                                 // 0x4ab83d
    if (static_cast<s16>(Word(waitAt)) > 0) {                                              // 0x4ab845, 0x4ab855
        Branch(0);
        return S(AddressOf(waitAt));
    }
    Branch(1);
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    const s32 home = SignedWord(f + kFigureRecBuilding5e);                                     // 0x4ab868
    core::reimpl::Function<UnloadFn>(kGrowerUnload)(self, home, figure);                       // 0x4ab870
    const s32 building = SignedWord(f + kFigureRecHome);                                       // 0x4ab875
    const u32 rec = Rec(U(building)) + kBuildingTable;
    const u16 x = Word(rec + kBuildingRoadX); // 0x4ab88b
    const u16 y = Word(rec + kBuildingRoadY); // 0x4ab892
    SetWord(f + kFigureRecDestX, x);          // 0x4ab899
    SetWord(f + kFigureRecDestY, y);          // 0x4ab8a0
    SetByte(f + kFigureRecAction, 0xd);       // 0x4ab8a7
    return S(Rec(U(building)));               // eax: building * 0x118
}

// 0x4f7f60 (figure). The animal's number (+0x82, sign-extended, not checked) is read again before each of its four
// writes, as the original does; the herder's own three writes come first.
int __thiscall HerderReachedAnimal(void *self, int figure)
{
    static_cast<void>(self);
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    SetByte(f + kFigureRecAction, 0xd); // 0x4f7f72
    SetWord(f + kFigureRecWait, 0x14);  // 0x4f7f79
    SetByte(f + kFigureRecLoad, 0x64);  // 0x4f7f82
    // 0x4f7f89 .. 0x4f7f98
    SetByte(FigureRec(U(SignedWord(f + kFigureRecTarget))) + kFigureTable + kFigureRecByte92, 0);
    // 0x4f7f9f .. 0x4f7fae
    SetDword(FigureRec(U(SignedWord(f + kFigureRecTarget))) + kFigureTable + kFigureRecDword168, 0);
    const u32 g = FigureRec(U(SignedWord(f + kFigureRecTarget))) + kFigureTable;                      // 0x4f7fb6
    SetByte(g + kFigureRecSavedAction, Byte(g + kFigureRecAction));                                     // 0x4f7fc8, 0x4f7fce
    const s32 animal = SignedWord(f + kFigureRecTarget);                                                // 0x4f7fd4
    SetByte(FigureRec(U(animal)) + kFigureTable + kFigureRecAction, 9);                               // 0x4f7fe3
    return animal;
}

namespace {

// The case the herder's two tables (0x4f817c and 0x4f8248, the same bytes) give a building type less 0x29
// (0 .. 0xaf): 0 cap 500, 1 cap 300, 2 cap 800, 3 cap 400, 4 cap 100000, 5 cap 600, 6 cap 200.
int HerderCapCase(u32 index)
{
    switch (index) {
    case 0x00: case 0x01: case 0x09: case 0xaa: return 0;                         // types 41, 42, 50, 211
    case 0x07: case 0x0c: case 0x0d: case 0x28: case 0x5e: case 0x5f: return 1;  // 48, 53, 54, 81, 135, 136
    case 0x08: case 0x5c: case 0xac: return 2;                                    // 49, 133, 213
    case 0x0e: case 0xab: return 3;                                               // 55, 212
    case 0x51: return 4;                                                          // 122
    case 0xaf: return 5;                                                          // 216
    default: return 6;
    }
}

} // namespace

// 0x4f8050 (figure, building). The 16-bit add may carry the word past 0x7fff to a negative number, which is then
// never above the cap: kept. The first table (0x4f8160) picks the cap, the second (0x4f822c) stores it when the word,
// sign-extended, is above it. The second table's target 0x4f8114 (cap 100000, type 122 only) is never reached: the
// first table gave that type the same cap, and a sign-extended word is never above 100000, so 0x4f80dd has returned
// before; it has no mark (its store, of the cap's low 16 bits, is kept as the original has it).
int __thiscall HerderDepositGoods(void *self, int figure, int building)
{
    static_cast<void>(self);
    const u32 rec = Rec(U(building)) + kBuildingTable;
    const u16 load = Byte(FigureRec(U(figure)) + kFigureTable + kFigureRecLoad);         // 0x4f8070
    SetWord(rec + kBuildingStock3c, static_cast<u16>(Word(rec + kBuildingStock3c) + load)); // 0x4f8079
    const s32 stock = SignedWord(rec + kBuildingStock3c);                                   // 0x4f8080, 0x4f80d7
    const u32 index = U(SignedWord(rec + kBuildingType)) - 0x29u;                           // 0x4f8087, 0x4f808e
    s32 cap = 0;
    if (index > 0xafu) { // 0x4f8091, 0x4f8097
        Branch(0);
        cap = 0xc8; // 0x4f80d2
    }
    else {
        Branch(1);
        switch (HerderCapCase(index)) { // 0x4f80a1
        case 0: Branch(2); cap = 0x1f4; break;   // 0x4f80af
        case 1: Branch(3); cap = 0x12c; break;   // 0x4f80a8
        case 2: Branch(4); cap = 0x320; break;   // 0x4f80bd
        case 3: Branch(5); cap = 0x190; break;   // 0x4f80c4
        case 4: Branch(6); cap = 0x186a0; break; // 0x4f80b6
        case 5: Branch(7); cap = 0x258; break;   // 0x4f80cb
        default: Branch(8); cap = 0xc8; break;   // 0x4f80d2
        }
    }
    const u32 result = Rec(U(building)); // eax on every path: building * 0x118
    if (stock <= cap) {                  // 0x4f80da, 0x4f80dd
        Branch(9);
        return S(result);
    }
    Branch(10);
    const u32 at = rec + kBuildingStock3c;
    if (index > 0xafu) { // 0x4f80df, 0x4f80e5
        Branch(11);
        SetWord(at, 0xc8); // 0x4f8155
        return S(result);
    }
    Branch(12);
    switch (HerderCapCase(index)) { // 0x4f80ef
    case 0: Branch(13); SetWord(at, 0x1f4); break;   // 0x4f810a
    case 1: Branch(14); SetWord(at, 0x12c); break;   // 0x4f80fb
    case 2: Branch(15); SetWord(at, 0x320); break;   // 0x4f8128
    case 3: Branch(16); SetWord(at, 0x190); break;   // 0x4f8137
    case 4: SetWord(at, static_cast<u16>(0x186a0u)); break; // 0x4f8119: never reached (see above)
    case 5: Branch(17); SetWord(at, 0x258); break;   // 0x4f8146
    default: Branch(18); SetWord(at, 0xc8); break;   // 0x4f8155
    }
    return S(result);
}

// 0x4ae100 (figure). The main building is the figure's +0x5e building less its word +0x12 (both sign-extended, not
// checked). eax is the argument when the action is not 0x13, else main * 35.
int __cdecl CartCheckArrival(int figure)
{
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    if (Byte(f + kFigureRecAction) != 0x13) { // 0x4ae10f, 0x4ae116
        Branch(0);
        return figure;
    }
    Branch(1);
    const s32 building = SignedWord(f + kFigureRecBuilding5e);                         // 0x4ae118
    // 0x4ae12b, 0x4ae133
    const u32 main = U(building) - U(SignedWord(Rec(U(building)) + kBuildingTable + kBuildingWord12));
    const u32 result = main * 35u;
    if (Byte(Rec(main) + kBuildingTable + kBuildingByteDb) == 0) { // 0x4ae141 .. 0x4ae14a
        Branch(2);
        return S(result);
    }
    Branch(3);
    SetByte(f + kFigureRecAction, 0x17); // 0x4ae14c
    return S(result);
}

namespace {

// Whether the storehouseman's two tables (0x4adb7c and 0x4adb90, the same bytes) take a key less 9 (0 .. 10): keys 9,
// 11, 16 and 19 go to 0x4adaf3, the others to 0x4adaf7.
bool StoremanKeyTaken(u32 index)
{
    return index == 0 || index == 2 || index == 7 || index == 10;
}

} // namespace

// 0x4adaa0 (figure). The key is the figure's byte +0xb, or +0x7a when that is 0. The direction byte +0x11 is
// sign-extended; 8 and above start from 0. Each try looks at the tile north, east, south or west of the figure's
// grid offset (by the direction / 2: -228, +1, +228, -1) for terrain bit 0x40, then turns by 2. The original keeps
// those four steps in a local array that it fills on every try, and keeps the direction it started from in its own
// argument's stack slot (its two callers drop that slot right after the call; not written here). A direction byte of
// -2 or below (the game's are 0 .. 10) makes the original take the step from below that array, from its saved
// registers or the free stack; that cannot be reproduced, and here such a step is 0. eax is, when no key matches, the
// key less 9 with its low byte 0, else the last tile looked at.
int __cdecl StoremanFacing(int figure)
{
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    u32 key = Byte(f + kFigureRecByte0b); // 0x4adab5
    bool taken = false;
    if (key == 0) { // 0x4adabb, 0x4adabd
        Branch(0);
        key = Byte(f + kFigureRecKey7a); // 0x4adabf
        const u32 index = key - 9u;
        if (index > 10u) { // 0x4adac8, 0x4adacb
            Branch(2);
        }
        else {
            Branch(3);
            if (StoremanKeyTaken(index)) { // 0x4adad5
                Branch(4);
                taken = true; // 0x4adaf3
            }
            else {
                Branch(5); // 0x4adaf7
            }
        }
    }
    else {
        Branch(1);
        const u32 index = key - 9u;
        if (index > 10u) { // 0x4adadf, 0x4adae2
            Branch(6);
        }
        else {
            Branch(7);
            if (StoremanKeyTaken(index)) { // 0x4adaec
                Branch(8);
                taken = true; // 0x4adaf3
            }
            else {
                Branch(9); // 0x4adaf7
            }
        }
    }
    if (!taken) { // 0x4adaf9, 0x4adafb
        Branch(10);
        return S((key - 9u) & 0xffffff00u);
    }
    Branch(11);
    const s32 start = static_cast<s8>(Byte(f + kFigureRecByte11)); // 0x4adafd
    s32 c = start;
    if (start < 8) { // 0x4adb04, 0x4adb0b
        Branch(12);
    }
    else {
        Branch(13);
        c = 0; // 0x4adb0d
    }
    const u32 base = Dword(f + kFigureRecGridOffset); // 0x4adb11
    constexpr s32 kSteps[4] = {-228, 1, 228, -1};     // 0x4adb22 .. 0x4adb3f
    u32 tile = 0;
    for (int left = 4;;) { // 0x4adb17
        if (left == 0) {   // 0x4adb1c, 0x4adb1e
            Branch(14);
            SetByte(f + kFigureRecByte11, static_cast<u8>(start)); // 0x4adb60, 0x4adb65
            return S(tile);
        }
        Branch(15);
        const s32 half = c / 2; // 0x4adb2a .. 0x4adb35: rounds toward 0
        const s32 step = half >= 0 && half < 4 ? kSteps[half] : 0;
        tile = U(step) + base;                                   // 0x4adb47, 0x4adb4b
        if ((FixedByte(kTerrainGrid + tile * 4u) & 0x40u) != 0) {     // 0x4adb4d, 0x4adb55
            Branch(16);
            SetByte(f + kFigureRecByte11, static_cast<u8>(c));   // 0x4adb65
            return S(tile);
        }
        Branch(17);
        c = S((U(c) + 2u) & 7u); // 0x4adb57, 0x4adb5a
        --left;                  // 0x4adb5d
    }
}

// 0x4cde40 (figure). The leader's number is sign-extended, not checked.
int __cdecl DonkeyCaravanOf(int figure)
{
    const s32 leader = SignedWord(FigureRec(U(figure)) + kFigureTable + kFigureRecLeader); // 0x4cde4c
    const u32 g = FigureRec(U(leader)) + kFigureTable;
    const u8 kind = Byte(g + kFigureRecType); // 0x4cde5f
    if (kind == 0x13) {                       // 0x4cde65, 0x4cde68
        Branch(0);
        return leader;
    }
    Branch(1);
    if (kind != 0x15) { // 0x4cde6a, 0x4cde6d
        Branch(2);
        return 0;
    }
    Branch(3);
    return SignedWord(g + kFigureRecLeader); // 0x4cde6f
}

// 0x4d1530 (figure, value). The value is compared unsigned; the table at 0x4d164c (18 entries) sends 0 .. 6 to
// 0x4d1544, 7 to 0x4d154a, 8 to 0x4d1565, 9 to 0x4d1580, 0xa to 0x4d159c, 0xb and 0xd to 0x4d15bd, 0xc to 0x4d15b7,
// 0xe to 0x4d15d8, 0xf to 0x4d15f5, 0x10 to 0x4d1610 and 0x11 to 0x4d162b. The byte +0x160 is read only by the cases
// that use it.
int __cdecl DonkeyLoadLevel(int figure, int value)
{
    if (U(value) > 0x11u) { // 0x4d1534, 0x4d1537
        Branch(0);
        return 3; // 0x4d1646
    }
    Branch(1);
    const u32 at = FigureRec(U(figure)) + kFigureTable + kFigureRecPace;
    switch (value) { // 0x4d153d
    case 7: Branch(3); return Byte(at) > 2 ? 2 : 1;    // 0x4d154a
    case 8: Branch(4); return Byte(at) > 1 ? 2 : 1;    // 0x4d1565
    case 9: Branch(5); return Byte(at) != 0 ? 2 : 1;   // 0x4d1580
    case 0xa: Branch(6); return Byte(at) > 1 ? 1 : 2;  // 0x4d159c
    case 0xb:
    case 0xd: Branch(7); return Byte(at) > 2 ? 1 : 2;  // 0x4d15bd
    case 0xc: Branch(8); return 2;                     // 0x4d15b7
    case 0xe: Branch(9); return Byte(at) > 1 ? 3 : 2;  // 0x4d15d8
    case 0xf: Branch(10); return Byte(at) != 0 ? 2 : 3; // 0x4d15f5
    case 0x10: Branch(11); return Byte(at) > 1 ? 2 : 3; // 0x4d1610
    case 0x11: Branch(12); return Byte(at) > 2 ? 2 : 3; // 0x4d162b
    default: Branch(2); return 1;                      // 0 .. 6: 0x4d1544
    }
}

// 0x4ada60 (figure). The bytes +0x79 and +0x78 are compared unsigned.
int __cdecl AssistantImage(int figure)
{
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    if (Byte(f + kFigureRecByte77) == 0) { // 0x4ada73 .. 0x4ada7c
        Branch(0);
        return 0x6a79;
    }
    Branch(1);
    const u8 a = Byte(f + kFigureRecByte79); // 0x4ada7e
    const u8 b = Byte(f + kFigureRecByte78); // 0x4ada81
    if (a < b) {                             // 0x4ada84, 0x4ada86
        Branch(3);
        return 0x6a7b;
    }
    Branch(2);
    if (a > b) { // 0x4ada93
        Branch(4);
        return 0x6a7a;
    }
    Branch(5);
    return 0x6a79;
}

// 0x4d05b0 (figure). Each leader's number is sign-extended, not checked; eight figures are looked at, at most.
int __cdecl AssistantVendorOf(int figure)
{
    s32 x = SignedWord(FigureRec(U(figure)) + kFigureTable + kFigureRecLeader); // 0x4d05be
    for (s32 k = 0;;) {
        const u32 g = FigureRec(U(x)) + kFigureTable;
        if (Byte(g + kFigureRecType) == 0x25) { // 0x4d05d1, 0x4d05d8
            Branch(0);
            return x;
        }
        Branch(1);
        x = SignedWord(g + kFigureRecLeader); // 0x4d05da
        ++k;                                  // 0x4d05e1
        if (k < 8) {                          // 0x4d05e2, 0x4d05e5
            Branch(2);
            continue;
        }
        Branch(3);
        return 0; // 0x4d05e7
    }
}

// 0x4dcd30 (grid offset). The chain of figures on the tile (+0x8, sign-extended) is followed while the number is
// above 0, without a guard against a chain that comes back. The kind less 0x28 (unsigned, 0 .. 0x1c) goes through the
// bytes at 0x4dcdd8 and the table at 0x4dcdc4: 0, 1, 2, 0x13 and 0x18 to 0x4dcdbc (this figure), 0x17 to 0x4dcd7f,
// 0x1b to 0x4dcd8a, 0x1c to 0x4dcd9c, the others to 0x4dcdac (the next figure). figure_stat (still the original's)
// is asked item 0 for kinds 0x43 and 0x44.
int __cdecl FigureAttackableAt(int grid)
{
    const FigureStatFn stat = core::site::Function<FigureStatFn>(kFigureStatSite);
    s32 g = FixedSignedWord(kFigureGrid + U(grid) * 2u); // 0x4dcd36
    if (g <= 0) {                                   // 0x4dcd3e, 0x4dcd40
        Branch(0);
        return 0; // 0x4dcdb8
    }
    Branch(1);
    for (;;) {
        const u32 rec = FigureRec(U(g)) + kFigureTable;
        bool found = false;
        if (Byte(rec + kFigureRecAction) == 4) { // 0x4dcd4d, 0x4dcd54
            Branch(2);
        }
        else {
            Branch(3);
            if (Byte(rec + kFigureRecByte65) != 0) { // 0x4dcd56 .. 0x4dcd5e
                Branch(4);
            }
            else {
                Branch(5);
                const u32 index = static_cast<u32>(Byte(rec + kFigureRecType)) - 0x28u; // 0x4dcd62, 0x4dcd68
                if (index > 0x1cu) {                                                  // 0x4dcd6b, 0x4dcd6e
                    Branch(6);
                }
                else {
                    Branch(7);
                    switch (index) { // 0x4dcd78
                    case 0x00:
                    case 0x01:
                    case 0x02:
                    case 0x13:
                    case 0x18:
                        Branch(8); // 0x4dcdbc
                        found = true;
                        break;
                    case 0x17:
                        Branch(9);                                   // 0x4dcd7f
                        if (Byte(rec + kFigureRecByte6e) != 8) {     // 0x4dcd86
                            Branch(10);
                            found = true;
                        }
                        else {
                            Branch(11);
                        }
                        break;
                    case 0x1b:
                        Branch(12);         // 0x4dcd8a
                        if (stat(g, 0) == 10) { // 0x4dcd8d, 0x4dcd98
                            Branch(13);
                            found = true;
                        }
                        else {
                            Branch(14);
                        }
                        break;
                    case 0x1c:
                        Branch(15);        // 0x4dcd9c
                        if (stat(g, 0) == 8) { // 0x4dcd9f, 0x4dcdaa
                            Branch(16);
                            found = true;
                        }
                        else {
                            Branch(17);
                        }
                        break;
                    default:
                        Branch(18); // 0x4dcdac
                        break;
                    }
                }
            }
        }
        if (found) {
            return g; // 0x4dcdbc
        }
        g = SignedWord(rec + kFigureRecNextOnTile); // 0x4dcdac
        if (g > 0) {                                // 0x4dcdb3, 0x4dcdb5
            Branch(19);
            continue;
        }
        Branch(20);
        return 0; // 0x4dcdb8
    }
}

// 0x4dce00 (figure): figure_attackable_at (replaced; called at its address) of the figure's grid offset +0x20.
int __cdecl MissileTargetHere(int figure)
{
    const u32 grid = Dword(FigureRec(U(figure)) + kFigureTable + kFigureRecGridOffset); // 0x4dce0c
    return core::reimpl::Function<AttackableFn>(kFigureAttackableAt)(S(grid));          // 0x4dce14
}

// 0x56f8e0 (building, grid offset). The piece is the building's word +0x12, sign-extended, not checked (a piece outside
// 0 .. 7 reads past the tables, as the original does). Only al is set: the rest of eax is the building's grid offset
// (+0xc), read before.
int __cdecl HorseTileIsExit(int building, int grid)
{
    const u32 rec = Rec(U(building)) + kBuildingTable;
    const u32 p8 = U(SignedWord(rec + kBuildingWord12)) * 8u; // 0x56f8fc, 0x56f909
    const u32 base = Dword(rec + kBuildingMapOffset);         // 0x56f903
    u32 at = p8 + kHorseExitPieces;                           // 0x56f910
    for (s32 k = 0;;) {
        const u32 step = FixedDword(kHorseExitSteps + (Dword(at) + p8) * 4u); // 0x56f916 .. 0x56f91a
        if (step + base == U(grid)) {                                    // 0x56f921 .. 0x56f925
            Branch(0);
            return S((base & 0xffffff00u) | 1u); // 0x56f938
        }
        Branch(1);
        ++k;       // 0x56f927
        at += 4u;  // 0x56f928
        if (k < 2) { // 0x56f92b, 0x56f92e
            Branch(2);
            continue;
        }
        Branch(3);
        return S(base & 0xffffff00u); // 0x56f932
    }
}

namespace {

// One of the horse's two turn tables at (column + r * 4), as a signed dword.
s32 HorseTurn(u32 table, u32 column, s32 r)
{
    return S(FixedDword(table + (column + U(r) * 4u) * 4u));
}

} // namespace

// 0x56fe40 (figure). The direction is the byte +0x11 when it is below 8 (signed), else the byte +0x12, less the view's
// direction (+8 when below 0); twice that is the default. On a corner piece (1, 3, 5, 7: the building on the figure's
// tile, its word +0x12 compared as 16 bits) with a column (+0x62), the turn (+0x164 less the view, +8 when below 0,
// halved toward 0) and the piece's two turn values of +0x164 pick table A (0x642a74) or B (0x642ab4); a value read
// below 0 gives the default. The index into the table is not checked.
int __cdecl HorseImageDirection(int figure)
{
    const u32 f = FigureRec(U(figure)) + kFigureTable;
    const u32 grid = Dword(f + kFigureRecGridOffset);              // 0x56fe53
    const s32 building = FixedSignedWord(kBuildingGrid + grid * 2u);    // 0x56fe59
    const s32 first = static_cast<s8>(Byte(f + kFigureRecByte11)); // 0x56fe61
    s32 direction = first;
    if (first < 8) { // 0x56fe67, 0x56fe6d
        Branch(0);
    }
    else {
        Branch(1);
        direction = static_cast<s8>(Byte(f + kFigureRecByte12)); // 0x56fe6f
    }
    const u32 view = Dword(kViewDirection);  // 0x56fe76
    s32 d = S(U(direction) - view);          // 0x56fe7c
    if (d >= 0) {                            // 0x56fe7e, 0x56fe80
        Branch(2);
    }
    else {
        Branch(3);
        d = S(U(d) + 8u); // 0x56fe82
    }
    const s32 fallback = S(U(d) * 2u);                                   // 0x56fe85
    const u16 piece = Word(Rec(U(building)) + kBuildingTable + kBuildingWord12); // 0x56fe94
    if (piece == 0) { // 0x56fe9c, 0x56fe9f
        Branch(4);
        return fallback;
    }
    Branch(5);
    if (piece == 4) { // 0x56fea5, 0x56fea9
        Branch(6);
        return fallback;
    }
    Branch(7);
    if (piece == 2) { // 0x56feaf, 0x56feb3
        Branch(8);
        return fallback;
    }
    Branch(9);
    if (piece == 6) { // 0x56feb9, 0x56febd
        Branch(10);
        return fallback;
    }
    Branch(11);
    const u32 column = Byte(f + kFigureRecByte62); // 0x56fec3
    if (column == 0) {                             // 0x56fec9, 0x56fecb
        Branch(12);
        return fallback;
    }
    Branch(13);
    const u32 turn = Dword(f + kFigureRecTurn); // 0x56fed1
    s32 t = S(turn - view);                     // 0x56fed7, 0x56fed9
    if (t >= 0) {                               // 0x56fedb
        Branch(14);
    }
    else {
        Branch(15);
        t = S(U(t) + 8u); // 0x56fedd
    }
    const s32 r = t / 2; // 0x56fee0 .. 0x56fee3: rounds toward 0
    u32 table = 0;       // 0: the default
    if (piece != 1) {    // 0x56fee5, 0x56fee9
        Branch(16);
        if (piece != 7) { // 0x56ff08, 0x56ff0c
            Branch(22);
            if (piece != 5) { // 0x56ff2b, 0x56ff2f
                Branch(28);
                if (piece != 3) { // 0x56ff4f, 0x56ff53
                    Branch(34);
                }
                else {
                    Branch(35);
                    if (turn == 2) { // 0x56ff55, 0x56ff58
                        Branch(36);
                        table = kHorseTurnA;
                    }
                    else {
                        Branch(37);
                        if (turn != 4) { // 0x56ff5a, 0x56ff5d
                            Branch(38);
                        }
                        else {
                            Branch(39);
                            table = kHorseTurnB;
                        }
                    }
                }
            }
            else {
                Branch(29);
                if (turn != 4) { // 0x56ff31, 0x56ff34
                    Branch(30);
                    if (turn != 6) { // 0x56ff48, 0x56ff4b
                        Branch(32);
                    }
                    else {
                        Branch(33);
                        table = kHorseTurnB;
                    }
                }
                else {
                    Branch(31);
                    table = kHorseTurnA;
                }
            }
        }
        else {
            Branch(23);
            if (turn != 0) { // 0x56ff0e, 0x56ff10
                Branch(24);
                if (turn != 6) { // 0x56ff24, 0x56ff27
                    Branch(26);
                }
                else {
                    Branch(27);
                    table = kHorseTurnA;
                }
            }
            else {
                Branch(25);
                table = kHorseTurnB;
            }
        }
    }
    else {
        Branch(17);
        if (turn != 0) { // 0x56feeb, 0x56feed
            Branch(18);
            if (turn != 2) { // 0x56ff01, 0x56ff04
                Branch(20);
            }
            else {
                Branch(21);
                table = kHorseTurnB;
            }
        }
        else {
            Branch(19);
            table = kHorseTurnA;
        }
    }
    if (table == 0) {
        return fallback; // 0x56ff73
    }
    const s32 v = HorseTurn(table, column, r); // 0x56feef .. 0x56ff68
    if (v >= 0) {                              // 0x56ff6f, 0x56ff71
        Branch(40);
        return v;
    }
    Branch(41);
    return fallback; // 0x56ff73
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

// A word or byte of every building or every figure.
constexpr Region BuildingField(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}
constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}

// The buildings' +0x3c and +0xdc; the three harvest totals (0xfe97d4, then 0xfe97e4 and 0xfe97e8).
const Region kHarvestWrites[] = {BuildingField(kBuildingStock3c, 2), BuildingField(kBuildingCounterDc, 2),
                                 {kGrowerTotalD9, 4}, {kGrowerTotalOther, 8}};
// The buildings' +0x2a, +0x54 and +0xb6; the figures' +0x6f.
const Region kUnloadWrites[] = {BuildingField(kBuildingWord2a, 2), BuildingField(kBuildingProgress, 2),
                                BuildingField(kBuildingFieldFlags, 2), FigureField(kFigureRecLoad, 1)};
// The figures' +0x36 and +0x38; the buildings' +0xb6 and +0x2a.
const Region kFinishWrites[] = {FigureField(kFigureRecWait, 2), FigureField(kFigureRecAction, 1),
                                BuildingField(kBuildingFieldFlags, 2), BuildingField(kBuildingWord2a, 2)};
// The figures' +0x24 .. +0x27, +0x36 and +0x38; what grower_unload writes (as it declares it).
const Region kReturnWrites[] = {FigureField(kFigureRecDestX, 4), FigureField(kFigureRecWait, 2),
                                FigureField(kFigureRecAction, 1), BuildingField(kBuildingWord2a, 2),
                                BuildingField(kBuildingProgress, 2), BuildingField(kBuildingFieldFlags, 2),
                                FigureField(kFigureRecLoad, 1)};
// The figures' +0x10, +0x36, +0x38, +0x6f, +0x92 and +0x168.
const Region kReachedWrites[] = {FigureField(kFigureRecSavedAction, 1), FigureField(kFigureRecWait, 2),
                                 FigureField(kFigureRecAction, 1),      FigureField(kFigureRecLoad, 1),
                                 FigureField(kFigureRecByte92, 1),      FigureField(kFigureRecDword168, 4)};
// The buildings' +0x3c.
const Region kDepositWrites[] = {BuildingField(kBuildingStock3c, 2)};
// The figures' +0x38.
const Region kCartWrites[] = {FigureField(kFigureRecAction, 1)};
// The figures' +0x11.
const Region kFacingWrites[] = {FigureField(kFigureRecByte11, 1)};
// What the original's figure_stat writes: the byte +0x6a of every company.
const Region kFormationWrites[] = {Region(kArmyTable.address + kFormationByte6a, 1, kArmyTable.size, kArmyTable.count)};

const Callee kReturnCallees[] = {Ours(kGrowerUnload)};
const Callee kAttackableCallees[] = {Twice(kFigureStatSite)};
const Callee kMissileCallees[] = {Ours(kFigureAttackableAt)};

} // namespace

const Replaced kGrowerAddHarvest{"grower_add_harvest", 0x4aaf60, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                 Thiscall(2), Stateful(&GrowerAddHarvest, kHarvestWrites), Branches(10)};
const Replaced kGrowerUnload{"grower_unload", 0x4ab080, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Thiscall(2),
                            Stateful(&GrowerUnload, kUnloadWrites), Branches(2)};
const Replaced kGrowerFinishWork{"grower_finish_work", 0x4ab6f0, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x0c, 0x40},
                                 Thiscall(1), Stateful(&GrowerFinishWork, kFinishWrites), Branches(2)};
const Replaced kGrowerReturnHome{"grower_return_home", 0x4ab830, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x14, 0x40},
                                 Thiscall(1), Stateful(&GrowerReturnHome, kReturnWrites), Calls(kReturnCallees),
                                 Branches(2)};
const Replaced kHerderReachedAnimal{"herder_reached_animal", 0x4f7f60, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x33, 0xd2, 0x8d},
                                    Thiscall(1), Stateful(&HerderReachedAnimal, kReachedWrites), Branches(0)};
const Replaced kHerderDepositGoods{"herder_deposit_goods", 0x4f8050, {0x8b, 0x4c, 0x24, 0x08, 0x56, 0x8d, 0x04, 0xcd},
                                   Thiscall(2), Stateful(&HerderDepositGoods, kDepositWrites), Branches(19)};
const Replaced kCartCheckArrival{"cart_check_arrival", 0x4ae100, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x14, 0x40, 0xc1},
                                 Cdecl(1), Stateful(&CartCheckArrival, kCartWrites), Branches(4)};
const Replaced kStoremanFacing{"storeman_facing", 0x4adaa0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x10, 0x56}, Cdecl(1),
                               Stateful(&StoremanFacing, kFacingWrites), Branches(18)};
const Replaced kDonkeyCaravanOf{"donkey_caravan_of", 0x4cde40, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, Cdecl(1),
                                Pure(&DonkeyCaravanOf), Branches(4)};
const Replaced kDonkeyLoadLevel{"donkey_load_level", 0x4d1530, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x11, 0x0f}, Cdecl(2),
                                Pure(&DonkeyLoadLevel), Branches(13)};
const Replaced kAssistantImage{"assistant_image", 0x4ada60, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, Cdecl(1),
                               Pure(&AssistantImage), Branches(6)};
const Replaced kAssistantVendorOf{"assistant_vendor_of", 0x4d05b0, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                  Cdecl(1), Pure(&AssistantVendorOf), Branches(4)};
const Replaced kFigureAttackableAt{"figure_attackable_at", 0x4dcd30, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x0f, 0xbf},
                                   Cdecl(1), Stateful(&FigureAttackableAt, kFormationWrites), Calls(kAttackableCallees),
                                   Branches(21)};
const Replaced kMissileTargetHere{"missile_target_here", 0x4dce00, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                  Cdecl(1), Stateful(&MissileTargetHere, kFormationWrites), Calls(kMissileCallees),
                                  Branches(0)};
const Replaced kHorseTileIsExit{"horse_tile_is_exit", 0x56f8e0, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8d},
                                Cdecl(2), Pure(&HorseTileIsExit), Branches(4)};
const Replaced kHorseImageDirection{"horse_image_direction", 0x56fe40, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
                                    Cdecl(1), Pure(&HorseImageDirection), Branches(42)};

} // namespace zeus::reimpl
