// Small helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that the
// event loop and several other parts of the simulation reach, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here, and each distinct target of a jump table one mark; the comment at each mark gives the
// original's address. A loop whose count is fixed and whose test is at its bottom has no marks of its own for "not
// entered" and "entered": the original has no jump that skips it. A side the original's own code cannot reach has no
// mark; the comment there says why.
//
// Every game variable is reached through At, with the game's addresses, and the original's arithmetic on record and
// tile numbers is kept in 32 bits. A record of the buildings, the figures or the companies is counted from where its
// table is now (games/zeus/limit_tables.h: the tables can move and get more records, core/hook/relocate.h), as the
// original's rewritten code counts it, whatever the number. Each write has
// the original's width and order. eax is returned as the original leaves it, all 32 bits; ecx, edx and the flags are
// not reproduced. The functions of the game that are still the original's, and those of ours, are called through
// their addresses.
#include "games/zeus/reimpl/event_shared_helpers.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_services.h"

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
using u64 = std::uint64_t;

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
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
s32 FixedSignedByte(u32 address)
{
    return static_cast<s8>(*AtFixed<volatile u8>(address));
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
void SetFixedByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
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
// The low byte of eax replaced, as the original leaves it.
constexpr u32 WithAl(u32 eax, u32 al)
{
    return (eax & 0xffffff00u) | (al & 0xffu);
}
// The high half of a signed 32 x 32 multiplication.
s32 MulHigh(s32 a, s32 b)
{
    return static_cast<s32>(static_cast<u32>(static_cast<u64>(static_cast<s64>(a) * static_cast<s64>(b)) >> 32));
}
// The original's division by 100: the high half of the product with 0x51eb851f, shifted right by 5 (arithmetically),
// plus its own sign bit.
s32 DivideBy100(s32 dividend)
{
    const s32 high = MulHigh(0x51eb851f, dividend) >> 5;
    return S(U(high) + (U(high) >> 31));
}
// A signed remainder in 32 bits, as the original's: 0x80000000 divided by -1 faults there, and here too.
s32 Remainder(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division (no folding of the overflowing case)
    return dividend % d;
}
s32 Quotient(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor;
    return dividend / d;
}

// building * 0x118 and figure * 0x184 as the original computes them, in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 0x118u;
}
constexpr u32 FigureRec(u32 figure)
{
    return figure * 0x184u;
}

// The buildings' fields (building * 0x118 plus these, from the building table's start, taken where they are used so
// that it is where the table is now). Besides these: the type kBuildingType (+0x10), +0x12 kBuildingResource, the
// tile +0x0c kBuildingMapOffset, +0x1c kBuildingPeople, the link +0x3a kBuildingNextPart, +0x3c kBuildingLoads and
// the goods slots +0x56 kBuildingStock56 (a word a slot).
constexpr DWORD kOffset5c = 0x5c;  // dword: the linked figure
constexpr DWORD kOffset6a = 0x6a;  // word
constexpr DWORD kOffset72 = 0x72;  // word
constexpr DWORD kOffsetDc = 0xdc;  // word
constexpr DWORD kOffsetDe = 0xde;  // word
constexpr DWORD kOffsetF0 = 0xf0;  // word
constexpr DWORD kOffsetF2 = 0xf2;  // word
constexpr DWORD kOffset114 = 0x114; // word
constexpr DWORD kOffset116 = 0x116; // word

// The figures' fields (figure * 0x184 plus these, from the figure table's start, taken where they are used). Besides
// these: the building +0x5a kFigureRecHome.
constexpr DWORD kFigNextOffset = 0x08;   // word: the next figure on the tile
constexpr DWORD kFigTypeOffset = 0x0a;   // byte
constexpr DWORD kFigByte6Offset = 0x0e;  // byte
constexpr DWORD kFig28Offset = 0x28;     // dword
constexpr DWORD kFigStateOffset = 0x38;  // byte
constexpr DWORD kFigXOffset = 0x5c;      // word
constexpr DWORD kFigHomeOffset = 0x5e;   // word
constexpr DWORD kFigRecordOffset = 0x60; // word
constexpr DWORD kFigFlagsOffset = 0x10c; // dword
constexpr DWORD kFigYOffset = 0x120;     // word

// The map and its grids.
constexpr DWORD kMapFirst = 0xda2f80;      // dword: the grid offset of the map's first tile
constexpr DWORD kMapEdgeA = 0xda2f90;
constexpr DWORD kMapEdgeB = 0xda2f98;
constexpr DWORD kMapEdgeC = 0xda2f9c;
constexpr DWORD kMapEdgeX = 0xda2fa0;
constexpr DWORD kMapEdgeY = 0xda2fa4;
constexpr DWORD kCurrentTile = 0xda2418;   // dword
constexpr DWORD kTerrain = 0xcce128;       // dword a tile
constexpr DWORD kHeights = 0x8e01fa;       // byte a tile, signed
constexpr DWORD kHeightMode = 0xda23f8;    // dword
constexpr DWORD kHeightChanged = 0x8f9824; // byte
constexpr DWORD kHeightFlag = 0x8f9825;    // byte
constexpr DWORD kHeightRule = 0x665dcc;    // dword
constexpr DWORD kHeightNeighbours = 0x5d91a8; // eight dword offsets
constexpr DWORD kNeighbours = 0x5d9240;    // eight dword offsets
constexpr DWORD kFigureGrid = 0xd0d878;    // word a tile: the first figure on it
constexpr DWORD kFootprintCounts = 0x5f079e; // word by size
constexpr DWORD kFootprintFirst = 0x5f07f2;  // word by size: an index into kFootprintOffsets
constexpr DWORD kFootprintOffsets = 0x78ad6c; // word tile offsets

// The city's numbers.
constexpr DWORD kSoldiersA = 0xfeb084;
constexpr DWORD kSoldiersB = 0xfeb0c8;
constexpr DWORD kPopulation = 0xfe6a7c;
constexpr DWORD kPopulationNoted = 0xfe9154;
constexpr DWORD kForeignCityOn = 0x902d44; // word

// The tables of the original these read.
constexpr DWORD kKindDefault = 0x63a290;   // dword
constexpr DWORD kKindByRecord = 0x63a2c8;  // dword by a record's byte
constexpr DWORD kKindByType = 0x6396b0;    // dword every 0x28 bytes, by figure type
constexpr DWORD kRecordByteOffset = 0x6a;  // byte of a company record (kArmyTable, 0x9c bytes)
constexpr DWORD kTerrainLimitA = 0x641f74;
constexpr DWORD kTerrainLimitB = 0x641fa4;
constexpr DWORD kTerrainRule = 0x665e2c;

// The route floods.
constexpr DWORD kDistances = 0x1079460;   // dword a tile; 0xcb10 of them are cleared
constexpr DWORD kQueue = 0x10ac0a0;       // dword: 0xcb10 tile offsets
constexpr DWORD kRouteSearches = 0x102d1c4;
constexpr DWORD kRouteStart = 0x102d1f4;
constexpr DWORD kQueueTail = 0x102d1f8;
constexpr DWORD kQueueHead = 0x102d1fc;
constexpr DWORD kRouteFlag = 0x10df2c0;
constexpr DWORD kRoomSums = 0xfe6a8c;     // two dwords: the room in the houses and what is left of it (0x4860a0)
constexpr DWORD kTrailBits = 0xb1e8f8;    // dword a tile: two bits each of 16 kinds (0x4a30e0)
constexpr DWORD kPassableA = 0x1046820;   // byte a tile: below 0 is not passable (0x503a60)
constexpr DWORD kPassableB = 0x105fe40;   // word a tile: passable with a bit of 0x11d (0x588920)
constexpr DWORD kPassableC = 0x1053330;   // byte a tile: passable when 0xfb (0x58d320)
constexpr u32 kTiles = 0xcb10;
constexpr s32 kQueueLast = 0xcb0f;

using ValueFn = int(__cdecl *)(int level, int column);
using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using FourFn = int(__cdecl *)(int a, int b, int c, int d);
using FiveFn = int(__cdecl *)(int a, int b, int c, int d, int e);
using NoneFn = int(__cdecl *)();

} // namespace

extern const core::reimpl::Replaced kFigureCycleKind;
extern const core::reimpl::Replaced kPopulationRemove;
extern const core::reimpl::Replaced kBuildingChainSum;
extern const core::reimpl::Replaced kRouteFloodReachesA;

// 0x4e3420.
int __cdecl SideSoldierCountAdjust(int figure, int flag)
{
    if (figure <= 0) { // 0x4e3428
        Branch(0);
        return figure;
    }
    Branch(1);
    const u32 index =
        static_cast<u32>(Byte(FigureRec(U(figure)) + kFigureTable + kFigTypeOffset)) - 0xbu; // 0x4e342a .. 0x4e343b
    if (index > 0x35u) { // 0x4e3441 (unsigned)
        Branch(2);
        return S(index);
    }
    Branch(3);
    const bool up = static_cast<u8>(flag) != 0; // the flag's low byte (0x4e3452 / 0x4e3473)
    switch (index) { // 0x4e344b: the table at 0x4e3494 through the bytes at 0x4e34a0
    case 29:
    case 30:
    case 31:
    case 52:
    case 53: {
        Branch(4); // 0x4e3452
        u32 v = Dword(kSoldiersA); // 0x4e3458
        if (!up) {                 // 0x4e345d
            Branch(7);
            --v;
        }
        else {
            Branch(8);
            ++v;
        }
        SetDword(kSoldiersA, v); // 0x4e3465
        if (S(v) >= 0) {         // 0x4e346a
            Branch(9);
            return S(v);
        }
        Branch(10);
        SetDword(kSoldiersA, 0); // 0x4e346c
        return S(v);
    }
    case 0:
    case 1:
    case 2:
    case 46: {
        Branch(5); // 0x4e3473
        u32 v = Dword(kSoldiersB); // 0x4e3479
        if (!up) {                 // 0x4e347e
            Branch(11);
            --v;
        }
        else {
            Branch(12);
            ++v;
        }
        SetDword(kSoldiersB, v); // 0x4e3486
        if (S(v) >= 0) {         // 0x4e348b
            Branch(13);
            return S(v);
        }
        Branch(14);
        SetDword(kSoldiersB, 0); // 0x4e348d
        return S(v);
    }
    default:
        Branch(6); // 0x4e3493
        return S(index);
    }
}

// 0x4dd0b0.
int __cdecl FigureAssignCycleSlot(int figure)
{
    const u32 kind = U(core::reimpl::Function<OneFn>(kFigureCycleKind)(figure)); // 0x4dd0b6
    const u8 type = Byte(FigureRec(U(figure)) + kFigureTable + kFigTypeOffset); // 0x4dd0bb .. 0x4dd0c6
    if (type == 0xa) { // 0x4dd0d0
        Branch(0);
        return S(kind);
    }
    Branch(1);
    if (type == 0xe) { // 0x4dd0d5
        Branch(2);
        return S(kind);
    }
    Branch(3);
    if (type == 6) { // 0x4dd0da
        Branch(4);
        return S(kind);
    }
    Branch(5);
    if (S(kind) <= -1) { // 0x4dd0df
        Branch(6);
        return S(kind);
    }
    Branch(7);
    return core::reimpl::Function<TwoFn>(kFigureTakeCycleSlot)(figure, S(kind)); // 0x4dd0e3
}

// 0x56f0d0. Each of the seven targets of the table at 0x56f15c has a mark; above 6 the rule at 0x56f14d.
int __cdecl ModeValue56f0d0(int a, int mode)
{
    if (U(mode) > 6u) { // 0x56f0d7 (unsigned)
        Branch(0);
        return a != 0 ? 4 : 2; // 0x56f14d: no jump
    }
    Branch(1);
    switch (mode) { // 0x56f0d9
    case 0:
        Branch(2); // 0x56f0e0
        if (a != -1) { // 0x56f0e7
            Branch(9);
            return a;
        }
        Branch(10);
        return 2;
    case 4:
        Branch(3); // 0x56f0ef
        if (a != -1) { // 0x56f0f6
            Branch(11);
            return a;
        }
        Branch(12);
        return 6;
    case 2:
        Branch(4); // 0x56f0fe
        if (a != -1) { // 0x56f105
            Branch(13);
            return a;
        }
        Branch(14);
        return 4;
    case 6:
        Branch(5);                    // 0x56f10d: no jump
        return a != -1 ? a : 0;
    case 1:
        Branch(6);                    // 0x56f11b: no jump
        return a != 2 ? 6 : 4;
    case 3:
        Branch(7);                    // 0x56f12d: no jump
        return a != 4 ? 0 : 6;
    default:
        Branch(8);                    // 0x56f13e (mode 5): no jump
        return a != 6 ? 2 : 0;
    }
}

// 0x496080. eax keeps the original's last value: map_point_inside's, or the edge arithmetic's with al set.
int __cdecl MapPointInsideMargin(int x, int y, int margin)
{
    const u32 inside = U(core::reimpl::Function<TwoFn>(kMapPointInside)(x, y)); // 0x49608c
    if ((inside & 0xffu) == 0) { // 0x496096
        Branch(0);
        return S(inside);
    }
    Branch(1);
    const u32 ux = U(x), uy = U(y), um = U(margin);
    const u32 edgeX = Dword(kMapEdgeX); // 0x49609b
    if (x > S(edgeX)) {                 // 0x4960a2
        Branch(2);
        const u32 edgeY = Dword(kMapEdgeY); // 0x4960dd
        if (y > S(edgeY)) {                 // 0x4960e4
            Branch(6);
            const u32 sum = ux + uy + um;                 // 0x4960fe .. 0x496104
            const u32 limit = Dword(kMapEdgeB) + edgeY + 1u; // 0x496106, 0x49610d
            return S(WithAl(limit, S(sum) > S(limit) ? 1u : 0u)); // 0x496114
        }
        Branch(7);
        const u32 limit = Dword(kMapEdgeB) - edgeY;        // 0x4960e6, 0x4960f2
        const u32 d = ux - uy + um;                        // 0x4960ec, 0x4960f4
        return S(WithAl(edgeY, S(d) > S(limit) ? 1u : 0u)); // 0x4960fa
    }
    Branch(3);
    const u32 edgeY = Dword(kMapEdgeY); // 0x4960a4
    if (y > S(edgeY)) {                 // 0x4960ac
        Branch(4);
        const u32 eax = edgeX - Dword(kMapEdgeC);             // 0x4960c5, 0x4960d1
        const u32 d = ux - uy - um;                           // 0x4960cb, 0x4960d3
        return S(WithAl(eax, S(d) < S(eax) ? 1u : 0u));       // 0x4960d9
    }
    Branch(5);
    const u32 d = ux - um + uy;                         // 0x4960b2, 0x4960b9
    const u32 eax = Dword(kMapEdgeA) + edgeY;           // 0x4960b4, 0x4960bb
    return S(WithAl(eax, S(d) < S(eax) ? 1u : 0u));     // 0x4960c0
}

// 0x53e650. The building's figure word is a dword at +0x5c; eax is the building * 7, or the figure's record offset.
int __thiscall BuildingCheckLinkedFigure(void *self, int building)
{
    static_cast<void>(self);
    const u32 b = U(building);
    const u32 slot = Rec(b) + kBuildingTable + kOffset5c;
    const u32 figure = Dword(slot); // 0x53e661
    if (figure == 0) {              // 0x53e66a
        Branch(0);
        return S(WithAl(b * 7u, 0)); // 0x53e66c: eax is the building * 7 (0x53e655 .. 0x53e65c)
    }
    Branch(1);
    const u32 f = FigureRec(figure); // 0x53e672 .. 0x53e67a
    if (Byte(f + kFigureTable + kFigByte6Offset) == 0) { // 0x53e685
        Branch(2);
        SetDword(slot, 0); // 0x53e687
        return S(WithAl(f, 0));
    }
    Branch(3);
    if (U(SignedWord(f + kFigureTable + kFigHomeOffset)) != b) { // 0x53e6a1
        Branch(4);
        SetDword(slot, 0); // 0x53e6a3
        return S(WithAl(f, 0));
    }
    Branch(5);
    const u8 state = Byte(f + kFigureTable + kFigStateOffset);   // 0x53e6bd
    if (Byte(f + kFigureTable + kFigTypeOffset) != 0x3a) {       // 0x53e6c3
        Branch(6);
        SetDword(slot, 0); // 0x53e6cf
        return S(WithAl(f, 0));
    }
    Branch(7);
    if (state == 7) { // 0x53e6c8
        Branch(8);
        return S(WithAl(f, 1));
    }
    Branch(9);
    if (state == 8) { // 0x53e6cd
        Branch(10);
        return S(WithAl(f, 1));
    }
    Branch(11);
    SetDword(slot, 0); // 0x53e6cf
    return S(WithAl(f, 0));
}

// 0x45fa20. eax is the tile's height sign-extended, its low byte changed as the original changes al.
int __cdecl TerrainHeightStep(int tile)
{
    const u32 t = U(tile);
    const u32 mode = Dword(kHeightMode);              // 0x45fa20
    u32 eax = U(FixedSignedByte(t + kHeights));            // 0x45fa2f
    if (mode == 1) {                                  // 0x45fa3e
        Branch(0);
        eax = WithAl(eax, eax + 1u);                  // 0x45fa40: al alone
        SetFixedByte(t + kHeights, static_cast<u8>(eax));  // 0x45fa43
        SetByte(kHeightChanged, static_cast<u8>(mode)); // 0x45fa4a: cl
        return S(eax);
    }
    Branch(1);
    if (mode == 2) { // 0x45fa55
        Branch(2);
        eax = WithAl(eax, eax + mode);               // 0x45fa57: al alone
        SetFixedByte(t + kHeights, static_cast<u8>(eax)); // 0x45fa5a
        SetByte(kHeightChanged, 1);                  // 0x45fa61
        return S(eax);
    }
    Branch(3);
    s32 highest = 0;  // esi
    s32 lowest = 0x10; // edi
    for (u32 at = kHeightNeighbours;;) {
        const s32 h = FixedSignedByte(Dword(at) + t + kHeights); // 0x45fa6f, 0x45fa71
        if (highest > h) { // 0x45fa7b
            Branch(4);
        }
        else {
            Branch(5);
            highest = h;
        }
        if (lowest < h) { // 0x45fa81
            Branch(6);
        }
        else {
            Branch(7);
            lowest = h;
        }
        at += 4;
        if (at < kHeightNeighbours + 0x20) { // 0x45fa8e
            Branch(8);
            continue;
        }
        Branch(9);
        break;
    }
    const u32 rule = Dword(kHeightRule); // 0x45fa90
    bool lowFirst;                       // which bound is applied first
    if (rule != 0xb1) {                  // 0x45fa9c
        Branch(10);
        if (rule != 0xb2) { // 0x45fac7
            Branch(16);
            if (Byte(kHeightFlag) == 0) { // 0x45fada
                Branch(18);
                lowFirst = false;
            }
            else {
                Branch(19);
                lowFirst = true;
            }
        }
        else {
            Branch(17);
            SetByte(kHeightFlag, 1); // 0x45fac9
            lowFirst = true;
        }
    }
    else {
        Branch(11);
        SetByte(kHeightFlag, 0); // 0x45fa9e
        lowFirst = false;
    }
    if (!lowFirst) {
        // 0x45faa5: at most lowest + 2, then at least highest - 2.
        if (S(eax) < lowest + 2) { // 0x45faaa
            Branch(12);
        }
        else {
            Branch(13);
            eax = U(lowest + 2);
        }
        if (S(eax) > highest - 2) { // 0x45fab3
            Branch(14);
        }
        else {
            Branch(15);
            eax = U(highest - 2);
        }
    }
    else {
        // 0x45fadc: at least highest - 2, then at most lowest + 2.
        if (S(eax) > highest - 2) { // 0x45fae1
            Branch(20);
        }
        else {
            Branch(21);
            eax = U(highest - 2);
        }
        if (S(eax) < lowest + 2) { // 0x45faea
            Branch(22);
        }
        else {
            Branch(23);
            eax = U(lowest + 2);
        }
    }
    SetFixedByte(t + kHeights, static_cast<u8>(eax)); // 0x45fab8 / 0x45faef
    return S(eax);
}

// 0x482360.
int __cdecl ImageForKindA(int k, int j)
{
    static constexpr int kTable[28] = {0xa42, 0xa4a, 0xa5a, 0xa6a, 0xa72, 0xa7a, 0xa8a, 0xa92, 0xa62, 0xa82,
                                       0xa9a, 0xa52, 0xdf5, 0xdfd, 0xe2a, 0xe32, 0xe42, 0xe52, 0xe5a, 0xe62,
                                       0xe72, 0xe7a, 0xe4a, 0xe6a, 0xe82, 0xe3a, 0xe8a, 0xe92};
    if (k < 0) { // 0x482369
        Branch(0);
        return 0xa42;
    }
    Branch(1);
    if (k >= 0xe) { // 0x482372
        Branch(2);
        return 0xa42;
    }
    Branch(3);
    if (j < 0) { // 0x48237e
        Branch(4);
        return 0xa42;
    }
    Branch(5);
    if (j >= 2) { // 0x482387
        Branch(6);
        return 0xa42;
    }
    Branch(7);
    return kTable[k + j * 14]; // 0x482479
}

// 0x4825c0. m is 2 at 0x482711 (0 .. 2, not 0, not 1): the original's jump from there to 0x48280e cannot be taken
// and has no mark.
int __cdecl ImageForKindB(int k, int j, int m)
{
    static constexpr int kTable1[28] = {0xa,  0xb,  0xc,  0xd,  0xe,  0xf,  0x10, 0x11, 0x12, 0x13,
                                        0x14, 0x15, 0x22, 0x23, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b,
                                        0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x3e, 0x3f};
    static constexpr int kTable2[28] = {0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f,
                                        0x20, 0x21, 0x24, 0x25, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,
                                        0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x40, 0x41};
    if (k < 0) { // 0x4825cc
        Branch(0);
        return 0;
    }
    Branch(1);
    if (k >= 0xe) { // 0x4825d5
        Branch(2);
        return 0;
    }
    Branch(3);
    if (j < 0) { // 0x4825e1
        Branch(4);
        return 0;
    }
    Branch(5);
    if (j >= 2) { // 0x4825ea
        Branch(6);
        return 0;
    }
    Branch(7);
    if (m < 0) { // 0x4825f9
        Branch(8);
        return 0;
    }
    Branch(9);
    if (m >= 3) { // 0x482602
        Branch(10);
        return 0;
    }
    Branch(11);
    if (m == 0) { // 0x48260a
        Branch(12);
        return 0;
    }
    Branch(13);
    if (m == 1) { // 0x482613
        Branch(14);
        return kTable1[k + j * 14]; // 0x482705
    }
    Branch(15);
    return kTable2[k + j * 14]; // 0x482803
}

// 0x4a4840.
int __cdecl FootprintTilesClear(int x, int y, int size)
{
    const FiveFn test = core::site::Function<FiveFn>(kFootprintTileTestSite);
    s32 n = size;
    if (n <= 0) { // 0x4a484a
        Branch(0);
        return 1;
    }
    Branch(1);
    if (n < 0xb) { // 0x4a4853
        Branch(2);
    }
    else {
        Branch(3);
        n = 0xb;
    }
    const s32 first = FixedSignedWord(kFootprintFirst + U(n) * 2u);  // 0x4a485a
    const s32 count = FixedSignedWord(kFootprintCounts + U(n) * 2u); // 0x4a4868
    u32 at = kFootprintOffsets + U(first) * 2u;                 // 0x4a4873
    SetDword(kCurrentTile, Dword(kMapFirst) + U(y) * 228u + U(x)); // 0x4a4870 .. 0x4a4891
    if (count <= 0) { // 0x4a4896
        Branch(4);
        return 1;
    }
    Branch(5);
    for (s32 i = 0;;) {
        if (test(x, y, 1, n, i) != 0) { // 0x4a48a6, 0x4a48b0
            Branch(6);
        }
        else {
            Branch(7);
            const u32 tile = Dword(kCurrentTile) + U(SignedWord(at)); // 0x4a48b6 .. 0x4a48bf
            const u32 terrain = FixedDword(tile * 4u + kTerrain);           // 0x4a48c1
            if ((terrain & 1u) != 0) {                                 // 0x4a48ca
                Branch(8);
            }
            else {
                Branch(9);
                if ((terrain & 0x300002u) == 0) { // 0x4a48d1
                    Branch(10);
                    return 0;
                }
                Branch(11);
            }
        }
        ++i;     // 0x4a48d7
        at += 2; // 0x4a48d8
        if (i < count) { // 0x4a48e1
            Branch(12);
            continue;
        }
        Branch(13);
        return 1;
    }
}

// 0x5b9410. The first side returns al 0 with the rest of eax as the caller left it: the registration compares al
// only.
int __cdecl ForeignCityCheck(int value)
{
    if (Word(kForeignCityOn) == 0) { // 0x5b9419
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 index = U(core::site::Function<OneFn>(kForeignCityIndexSite)(value)); // 0x5b9424
    if (index == 0xffffffffu) {                                                     // 0x5b9431
        Branch(2);
        return S(WithAl(index, 0));
    }
    Branch(3);
    const u32 found = U(core::reimpl::Function<OneFn>(kBuildingFind3c3eByLink)(S(index))); // 0x5b9438
    if (found != 0) {                                                                     // 0x5b9442
        Branch(4);
        return S(WithAl(found, 0));
    }
    Branch(5);
    const u32 flag = U(core::site::Function<OneFn>(kForeignCityFlagSite)(S(index))); // 0x5b9449
    return S(WithAl(flag, (flag & 0xffu) == 0 ? 1u : 0u));                            // 0x5b9451, 0x5b9453
}

// 0x5675b0.
int __cdecl PopulationAddNoting(int n)
{
    SetDword(kPopulationNoted, U(n));                                 // 0x5675b5
    return core::site::Function<OneFn>(kPopulationAddSite)(n);        // 0x5675ba
}

// 0x5675d0.
int __cdecl PopulationRemoveCall(int n)
{
    return core::reimpl::Function<OneFn>(kPopulationRemove)(n); // 0x5675d5
}

// 0x567620. Its end is a jump to 0x566930, which returns to our caller: its eax is returned.
int __cdecl PopulationRemove(int n)
{
    const u32 v = Dword(kPopulation) - U(n); // 0x567624, 0x56762a
    SetDword(kPopulation, v);                // 0x56762c
    if (S(v) >= 0) {                         // 0x567632 (the sign alone)
        Branch(0);
    }
    else {
        Branch(1);
        SetDword(kPopulation, 0); // 0x567634
    }
    return core::site::Function<NoneFn>(kPopulationHighestSite)(); // 0x56763e
}

// 0x5b23a0. The count is 8 or 15, so the original's test of it before the loop (0x5b23d9) never skips the loop
// and has no mark.
int __cdecl BuildingChainSum(int building)
{
    u32 at = Rec(U(building));
    const s32 type = SignedWord(at + kBuildingTable + kBuildingType); // 0x5b23b5
    s32 n;
    if (type == 0x3a) { // 0x5b23bf
        Branch(0);
        n = 8;
    }
    else {
        Branch(1);
        if (type <= 0x3c) { // 0x5b23c4
            Branch(2);
            n = 8;
        }
        else {
            Branch(3);
            if (type <= 0x3e) { // 0x5b23ce
                Branch(4);
                n = 15;
            }
            else {
                Branch(5);
                n = 8;
            }
        }
    }
    u32 sum = 0;
    for (s32 i = 0;;) {
        const s32 next = SignedWord(at + kBuildingTable + kBuildingNextPart); // 0x5b23dd
        if (next <= 0) {                         // 0x5b23e6
            Branch(6);
            return 0;
        }
        Branch(7);
        at = Rec(U(next)); // 0x5b23e8 .. 0x5b23f4
        if (Word(at + kBuildingTable + kBuildingResource) == 0) { // 0x5b23ff
            Branch(8);
        }
        else {
            Branch(9);
            sum += U(SignedWord(at + kBuildingTable + kBuildingLoads)); // 0x5b2401, 0x5b2408
        }
        ++i;
        if (i < n) { // 0x5b240d
            Branch(10);
            continue;
        }
        Branch(11);
        return S(sum);
    }
}

// 0x5b4670. The count of the chain is 8 or 15, so the original's test of it before the loop (0x5b46f0) never skips
// the loop and has no mark.
int __cdecl BuildingChainNeedsWork(int building, int good)
{
    const u32 sum = U(core::reimpl::Function<OneFn>(kBuildingChainSum)(building)); // 0x5b4678
    const u32 rec = Rec(U(building));
    const s32 type = SignedWord(rec + kBuildingTable + kBuildingType); // 0x5b468c
    u32 limit;
    if (type == 0x3a) { // 0x5b4697
        Branch(0);
        limit = 8u * 400u; // 0x5b46bb, 0x5b46c0 .. 0x5b46c6
    }
    else {
        Branch(1);
        if (type <= 0x3c) { // 0x5b469c
            Branch(2);
            limit = 0xc80; // 0x5b46a3
        }
        else {
            Branch(3);
            if (type <= 0x3e) { // 0x5b46a1
                Branch(4);
                limit = 15u * 400u; // 0x5b46aa .. 0x5b46c6 (the comparison there always gives 0)
            }
            else {
                Branch(5);
                limit = 0xc80; // 0x5b46a3
            }
        }
    }
    if (limit - sum == 0) { // 0x5b46c9, 0x5b46cb
        Branch(6);
        return S(WithAl(sum, 0));
    }
    Branch(7);
    s32 n;
    if (type == 0x3a) { // 0x5b46da
        Branch(8);
        n = 8;
    }
    else {
        Branch(9);
        if (type <= 0x3c) { // 0x5b46df
            Branch(10);
            n = 8;
        }
        else {
            Branch(11);
            if (type <= 0x3e) { // 0x5b46e9
                Branch(12);
                n = 15;
            }
            else {
                Branch(13);
                n = 8;
            }
        }
    }
    u32 full = 0;            // ebx
    u32 at = U(building);    // eax: the building, then each link in turn
    for (s32 left = n;;) {
        const s32 next = SignedWord(Rec(at) + kBuildingTable + kBuildingNextPart); // 0x5b46f6 .. 0x5b4702
        at = U(next);
        if (next <= 0) { // 0x5b470c
            Branch(14);
        }
        else {
            Branch(15);
            if (SignedWord(Rec(at) + kBuildingTable + kBuildingLoads) <= 0) { // 0x5b4723
                Branch(16);
            }
            else {
                Branch(17);
                ++full; // 0x5b4725
            }
        }
        --left;
        if (left != 0) { // 0x5b4727
            Branch(18);
            continue;
        }
        Branch(19);
        break;
    }
    const s32 amount = core::reimpl::Function<TwoFn>(kBuildingStorageAmount)(building, good); // 0x5b472f
    const s32 quotient = Quotient(amount, 400);                                              // 0x5b473d
    if (Remainder(amount, 400) != 0) {                                                       // 0x5b4741
        Branch(20);
        return S(WithAl(U(quotient), 1));
    }
    Branch(21);
    u32 eax;
    if (type == 0x3a) { // 0x5b474e
        Branch(22);
        eax = 8;
    }
    else {
        Branch(23);
        if (type <= 0x3c) { // 0x5b4753
            Branch(24);
            eax = 8;
        }
        else {
            Branch(25);
            if (type <= 0x3e) { // 0x5b475d
                Branch(26);
                eax = 15;
            }
            else {
                Branch(27);
                eax = 8;
            }
        }
    }
    if (full != eax) { // 0x5b4766
        Branch(28);
        return S(WithAl(eax, 1));
    }
    Branch(29);
    return S(WithAl(eax, 0));
}

// 0x4a85f0. The end of the walk is told from the address of the neighbour's offset, compared signed; the direction
// goes along with it.
int __cdecl NeighbourNextSameHeight(int tile, int direction)
{
    const u32 t = U(tile);
    u32 d = U(direction) + 1u; // 0x4a85f7
    if (S(d) >= 8) {           // 0x4a85fb
        Branch(0);
        return -1; // 0x4a8646
    }
    Branch(1);
    for (u32 at = d * 4u + kNeighbours;;) {
        const u32 n = FixedDword(at) + t;                       // 0x4a860a, 0x4a860c
        if ((FixedByte(n * 2u + kPassableB) & 0x1cu) == 0) { // 0x4a8615
            Branch(2);
        }
        else {
            Branch(3);
            if (FixedWord(n * 2u + kBuildingGrid) != 0) { // 0x4a8620
                Branch(4);
            }
            else {
                Branch(5);
                const u8 here = FixedByte(t + kHeights);   // 0x4a8622
                if (here == FixedByte(n + kHeights)) { // 0x4a862e
                    Branch(6);
                    return S(d); // 0x4a863e
                }
                Branch(7);
            }
        }
        at += 4;
        ++d;
        if (S(at) >= S(kNeighbours + 8 * 4)) { // 0x4a863a
            Branch(8);
            return -1; // 0x4a8646
        }
        Branch(9);
    }
}

// 0x4a8650. eax is the last neighbour tile or figure record offset looked at, its low byte the answer.
int __cdecl NeighbourHasFigureHere(int tile, int type)
{
    const u32 t = U(tile);
    const u32 first = Dword(kMapFirst); // 0x4a8657
    u32 eax = 0;
    for (u32 at = kNeighbours;;) {
        eax = Dword(at) + t;                          // 0x4a8663, 0x4a8665
        s32 figure = FixedSignedWord(eax * 2u + kFigureGrid); // 0x4a8667
        if (figure == 0) {                            // 0x4a8671
            Branch(0);
        }
        else {
            Branch(1);
            for (;;) {
                eax = FigureRec(U(figure)); // 0x4a8673 .. 0x4a8681
                if (static_cast<u32>(Byte(eax + kFigureTable + kFigTypeOffset)) != U(type)) { // 0x4a868c
                    Branch(2);
                }
                else {
                    Branch(3);
                    if (Byte(eax + kFigureTable + kFigStateOffset) != 8) { // 0x4a8695
                        Branch(4);
                    }
                    else {
                        Branch(5);
                        const u32 at2 = first + U(SignedWord(eax + kFigureTable + kFigXOffset)) +
                                        U(SignedWord(eax + kFigureTable + kFigYOffset)) * 228u; // 0x4a8697 .. 0x4a86b2
                        if (at2 == t) { // 0x4a86b8
                            Branch(6);
                            return S(WithAl(eax, 1));
                        }
                        Branch(7);
                    }
                }
                figure = SignedWord(eax + kFigureTable + kFigNextOffset); // 0x4a86ba
                if (figure != 0) {                      // 0x4a86c3
                    Branch(8);
                    continue;
                }
                Branch(9);
                break;
            }
        }
        at += 4;
        if (at < kNeighbours + 0x20) { // 0x4a86ce
            Branch(10);
            continue;
        }
        Branch(11);
        return S(WithAl(eax, 0));
    }
}

// 0x541610.
int __cdecl FigureAtBuildingState78(int figure, int building)
{
    const u32 f = FigureRec(U(figure));
    const u8 state = Byte(f + kFigureTable + kFigStateOffset); // 0x541622
    if (Byte(f + kFigureTable + kFigTypeOffset) != 0x3a) {     // 0x541633
        Branch(0);
        return S(WithAl(f, 0));
    }
    Branch(1);
    const u32 own = Dword(f + kFigureTable + kFig28Offset);           // 0x54163d
    if (own != Dword(Rec(U(building)) + kBuildingTable + kBuildingMapOffset)) { // 0x541656
        Branch(2);
        return S(WithAl(own, 0));
    }
    Branch(3);
    if (state == 7) { // 0x54165f
        Branch(4);
        return S(WithAl(own, 1));
    }
    Branch(5);
    if (state == 8) { // 0x541664
        Branch(6);
        return S(WithAl(own, 1));
    }
    Branch(7);
    return S(WithAl(own, 0));
}

// 0x569d90. eax is the terrain, then its bits of 0x5371267, with the answer in al.
int __cdecl TerrainAllows(int terrain, int mode)
{
    u32 limit = Dword(kTerrainLimitA);     // 0x569d94
    if (static_cast<u8>(mode) == 0) {       // 0x569d9c
        Branch(0);
        limit = Dword(kTerrainLimitB); // 0x569d9e
    }
    else {
        Branch(1);
    }
    u32 eax = U(terrain); // 0x569da4
    if ((eax & 0x103ad02au) != 0) { // 0x569dad
        Branch(2);
        return S(WithAl(eax, 0));
    }
    Branch(3);
    eax &= 0x5371267u; // 0x569db2
    if (limit != 0) {  // 0x569db9
        Branch(4);
    }
    else {
        Branch(5);
        if (eax == 0) { // 0x569dbd
            Branch(6);
            return S(WithAl(eax, 1));
        }
        Branch(7);
    }
    if (Dword(kTerrainRule) != 1) { // 0x569dc6
        Branch(8);
        if ((eax & 4u) == 0) { // 0x569dd0
            Branch(10);
        }
        else {
            Branch(11);
            if ((limit & 4u) != 0) { // 0x569dd5
                Branch(12);
            }
            else {
                Branch(13);
                return S(WithAl(eax, 0));
            }
        }
        if ((eax & 0x40000u) == 0) { // 0x569ddf
            Branch(14);
            return S(WithAl(eax, 1));
        }
        Branch(15);
        if ((limit & 0x40000u) != 0) { // 0x569de7
            Branch(16);
            return S(WithAl(eax, 1));
        }
        Branch(17);
        return S(WithAl(eax, 0));
    }
    Branch(9);
    return S(WithAl(eax, (eax & limit) != 0 ? 1u : 0u)); // 0x569dca
}

// 0x566d20 (no arguments): the two sums of the houses' room set to 0, the first one first; eax is the 0 it wrote.
int __cdecl ClearTwoCounters()
{
    *At<volatile u32>(kRoomSums) = 0;     // 0x566d22
    *At<volatile u32>(kRoomSums + 4) = 0; // 0x566d27
    return 0;                             // 0x566d20
}

// 0x4a30e0 (i, tile): the two bits at 2i of the tile's dword at 0xb1e8f8; 0 for i below 0. The shift is the
// processor's: it takes the count's low five bits, so a count of 32 or more shifts by the count modulo 32.
int __cdecl TileTwoBitField(int i, int tile)
{
    if (i < 0) { // 0x4a30e6
        Branch(0);
        return 0; // 0x4a30e8
    }
    Branch(1);
    const u32 count = (U(i) * 2u) & 31u;                    // 0x4a30eb
    return S((FixedDword(U(tile) * 4u + kTrailBits) >> count) & 3u); // 0x4a30ee .. 0x4a30fb
}

// 0x40cc10. Each distinct target of the table at 0x40cca0 has a mark; a good the table does not know reads slot -1
// (+0x54).
int __cdecl BuildingGoodsByKind(int building, int k)
{
    const u32 index = U(k) - 1u; // 0x40cc14
    u32 slot;
    if (index > 0x15u) { // 0x40cc18 (unsigned)
        Branch(0);
        slot = 0xffffffffu; // 0x40cc80
    }
    else {
        Branch(1);
        switch (index) { // 0x40cc1a
        case 6:
            Branch(2);
            slot = 0; // 0x40cc21
            break;
        case 5:
            Branch(3);
            slot = 1; // 0x40cc25
            break;
        case 4:
            Branch(4);
            slot = 2; // 0x40cc2c
            break;
        case 3:
            Branch(5);
            slot = 3; // 0x40cc33
            break;
        case 2:
            Branch(6);
            slot = 4; // 0x40cc3a
            break;
        case 0:
            Branch(7);
            slot = 5; // 0x40cc41
            break;
        case 1:
            Branch(8);
            slot = 6; // 0x40cc48
            break;
        case 7:
            Branch(9);
            slot = 7; // 0x40cc4f
            break;
        case 20:
            Branch(10);
            slot = 8; // 0x40cc56
            break;
        case 19:
            Branch(11);
            slot = 9; // 0x40cc5d
            break;
        case 13:
            Branch(12);
            slot = 0xa; // 0x40cc64
            break;
        case 17:
            Branch(13);
            slot = 0xb; // 0x40cc6b
            break;
        case 14:
            Branch(14);
            slot = 0xf; // 0x40cc72
            break;
        case 21:
            Branch(15);
            slot = 0x13; // 0x40cc79
            break;
        default: // 8 .. 12, 15, 16, 18
            Branch(16);
            slot = 0xffffffffu; // 0x40cc80
            break;
        }
    }
    return SignedWord(Rec(U(building)) + kBuildingTable + kBuildingStock56 + slot * 2u); // 0x40cc83 .. 0x40cc96
}

// 0x48a880. Two tables: the building type's capacity (0x48a9c8 through the bytes at 0x48a9e4) and the good's field
// (0x48aa94). Each distinct target has a mark. eax is the capacity (less what is held and promised on the last
// test) with the answer in al.
int __cdecl BuildingCanAccept(int building, int k)
{
    const u32 rec = Rec(U(building));
    const s32 type = SignedWord(rec + kBuildingTable + kBuildingType); // 0x48a895
    const u32 typeIndex = U(type) - 0x29u;    // 0x48a89c
    u32 capacity;
    if (typeIndex > 0xafu) { // 0x48a8a4 (unsigned)
        Branch(0);
        capacity = 0xc8; // 0x48a8df
    }
    else {
        Branch(1);
        switch (typeIndex) { // 0x48a8ae
        case 7:
        case 12:
        case 13:
        case 40:
        case 94:
        case 95:
            Branch(2);
            capacity = 0x12c; // 0x48a8b5
            break;
        case 0:
        case 1:
        case 9:
        case 170:
            Branch(3);
            capacity = 0x1f4; // 0x48a8bc
            break;
        case 81:
            Branch(4);
            capacity = 0x186a0; // 0x48a8c3
            break;
        case 8:
        case 92:
        case 172:
            Branch(5);
            capacity = 0x320; // 0x48a8ca
            break;
        case 14:
        case 171:
            Branch(6);
            capacity = 0x190; // 0x48a8d1
            break;
        case 175:
            Branch(7);
            capacity = 0x258; // 0x48a8d8
            break;
        default:
            Branch(8);
            capacity = 0xc8; // 0x48a8df
            break;
        }
    }
    const u32 goodIndex = U(k) - 1u; // 0x48a8e8
    u32 field;
    if (goodIndex > 8u) { // 0x48a8ee (unsigned)
        Branch(9);
        field = 0xffffffffu; // 0x48a936
    }
    else {
        Branch(10);
        switch (goodIndex) { // 0x48a8f0
        case 0:
            Branch(11);
            field = 7; // 0x48a8f7
            break;
        case 2:
            Branch(12);
            field = 0xa; // 0x48a8fe
            break;
        case 3:
            Branch(13);
            field = 0xc; // 0x48a905
            break;
        case 4:
            Branch(14);
            field = 0xd; // 0x48a90c
            break;
        case 5:
            Branch(15);
            field = 0xe; // 0x48a913
            break;
        case 6:
            Branch(16);
            field = 0x12; // 0x48a91a
            break;
        case 7:
            Branch(17);
            field = 0xb; // 0x48a921
            break;
        case 8:
            Branch(18);
            field = 0x13; // 0x48a928
            break;
        default: // 1
            Branch(19);
            field = 9; // 0x48a92f
            break;
        }
    }
    u32 eax = capacity;
    bool second = false; // the fields +0xde, +0xdc, +0xf0, +0xf2 (type 0x88, field 0x12)
    if (type != 0x88) {  // 0x48a93f
        Branch(20);
    }
    else {
        Branch(21);
        if (field != 0x12) { // 0x48a944
            Branch(22);
        }
        else {
            Branch(23);
            second = true;
        }
    }
    if (second) {
        if (SignedWord(rec + kBuildingTable + kOffsetDe) != k) { // 0x48a94f
            Branch(24);
            return S(WithAl(eax, 0));
        }
        Branch(25);
        const s32 held = SignedWord(rec + kBuildingTable + kOffsetDc); // 0x48a956
        if (held >= S(eax)) {                        // 0x48a95f
            Branch(26);
            return S(WithAl(eax, 0));
        }
        Branch(27);
        if (static_cast<s16>(Word(rec + kBuildingTable + kOffsetF0)) <= 0) { // 0x48a96e
            Branch(28);
            return S(WithAl(eax, 1));
        }
        Branch(29);
        eax = eax - U(SignedWord(rec + kBuildingTable + kOffsetF2)) - U(held); // 0x48a970 .. 0x48a979
        if (S(eax) > 0) {                                  // 0x48a97d
            Branch(30);
            return S(WithAl(eax, 1));
        }
        Branch(31);
        return S(WithAl(eax, 0));
    }
    if (SignedWord(rec + kBuildingTable + kBuildingResource) != k) { // 0x48a98d
        Branch(32);
        return S(WithAl(eax, 0));
    }
    Branch(33);
    const s32 held = SignedWord(rec + kBuildingTable + kBuildingLoads); // 0x48a994
    if (held >= S(eax)) {                        // 0x48a99d
        Branch(34);
        return S(WithAl(eax, 0));
    }
    Branch(35);
    if (static_cast<s16>(Word(rec + kBuildingTable + kOffset114)) <= 0) { // 0x48a9ac
        Branch(36);
        return S(WithAl(eax, 1));
    }
    Branch(37);
    eax = eax - U(SignedWord(rec + kBuildingTable + kOffset116)) - U(held); // 0x48a9ae .. 0x48a9b7
    if (S(eax) > 0) {                                   // 0x48a9bb
        Branch(38);
        return S(WithAl(eax, 1));
    }
    Branch(39);
    return S(WithAl(eax, 0));
}

// 0x4e34f0. Two tables: the figure type (less 0xb, 0x4e365c through the bytes at 0x4e3674) and, for type 0x25, the
// building's type (less 0x44, 0x4e369c through the bytes at 0x4e36b4); each distinct target has a mark.
int __cdecl FigureCycleKind(int figure)
{
    const OneFn science = core::site::Function<OneFn>(kScienceNamesSite);
    const u32 f = FigureRec(U(figure));
    const u32 record = U(SignedWord(f + kFigureTable + kFigRecordOffset)); // 0x4e3507
    const u32 building = U(SignedWord(f + kFigureTable + kFigureRecHome)); // 0x4e350e
    if ((Dword(f + kFigureTable + kFigFlagsOffset) & 0x80000u) != 0) { // 0x4e351b
        Branch(0);
        return S(Dword(kKindDefault)); // 0x4e351d
    }
    Branch(1);
    const u32 index = static_cast<u32>(Byte(f + kFigureTable + kFigTypeOffset)) - 0xbu; // 0x4e3527, 0x4e352d
    bool byType = false;
    if (index > 0x24u) { // 0x4e3533 (unsigned)
        Branch(2);
        byType = true;
    }
    else {
        Branch(3);
        switch (index) { // 0x4e3541
        case 36: {
            Branch(4); // 0x4e3548
            const s16 btype = static_cast<s16>(Word(Rec(building) + kBuildingTable + kBuildingType)); // 0x4e3554
            if (btype == 0x49) { // 0x4e3560
                Branch(10);
                return -1;
            }
            Branch(11);
            if (btype == 0xd4) { // 0x4e3566
                Branch(12);
                return -1;
            }
            Branch(13);
            if (btype == 0xd7) { // 0x4e356c
                Branch(14);
                return -1;
            }
            Branch(15);
            if (btype != 0xc7) { // 0x4e3572
                Branch(16);
                byType = true;
                break;
            }
            Branch(17);
            return -1;
        }
        case 26: {
            Branch(5); // 0x4e357e
            const u32 inner = U(SignedWord(Rec(building) + kBuildingTable + kBuildingType)) - 0x44u; // 0x4e358a, 0x4e3592
            if (inner > 0x93u) { // 0x4e359a (unsigned)
                Branch(18);
                return 0xfe; // 0x4e35e4
            }
            Branch(19);
            switch (inner) { // 0x4e35a4
            case 147:
                Branch(20);
                return 0x127; // 0x4e35ab
            case 0:
                Branch(21);
                return 0x102; // 0x4e35b3
            case 3:
                Branch(22);
                return 0x10b; // 0x4e35bb
            case 5: {
                Branch(23); // 0x4e35c3
                const u32 al = U(science(0)) & 0xffu;
                return al != 0 ? 0x127 : 0x10c; // 0x4e35cd .. 0x4e35d6: no jump
            }
            case 1:
                Branch(24);
                return 0x10a; // 0x4e35dc
            default:
                Branch(25);
                return 0xfe; // 0x4e35e4
            }
        }
        case 0:
        case 28:
        case 35:
            Branch(6); // 0x4e35ec
            if ((U(science(0)) & 0xffu) == 0) { // 0x4e35f8
                Branch(26);
                byType = true;
                break;
            }
            Branch(27);
            return 0x16a;
        case 29: {
            Branch(7); // 0x4e3602
            const u8 b = Byte(record * 0x9cu + kArmyTable + kRecordByteOffset); // 0x4e3602 .. 0x4e360a
            if (b == 9) {                                    // 0x4e3613
                Branch(28);
                return 0x16a;
            }
            Branch(29);
            return S(Dword(static_cast<u32>(b) * 4u + kKindByRecord)); // 0x4e361d, 0x4e3624
        }
        case 30:
        case 31: {
            Branch(8); // 0x4e362c
            const u8 b = Byte(record * 0x9cu + kArmyTable + kRecordByteOffset); // 0x4e3638
            return S(Dword(static_cast<u32>(b) * 4u + kKindByRecord)); // 0x4e363f
        }
        default:
            Branch(9); // 0x4e3647
            byType = true;
            break;
        }
    }
    static_cast<void>(byType);
    // 0x4e3647: by the figure's type.
    const u32 type = Byte(f + kFigureTable + kFigTypeOffset);         // 0x4e364a
    return S(Dword(type * 0x28u + kKindByType));    // 0x4e3654
}

// 0x403f00. Each distinct target of the table at 0x403fb8 (through the bytes at 0x404014) has a mark.
int __cdecl TypeCategory(int type)
{
    const u32 index = U(type) - 0x1au; // 0x403f04
    if (index > 0xb7u) {               // 0x403f0c (unsigned)
        Branch(0);
        return -1; // 0x403fb4
    }
    Branch(1);
    switch (index) { // 0x403f1a
    case 4:
        Branch(2);
        return 0xd; // 0x403f21
    case 8:
        Branch(3);
        return 0xe; // 0x403f27
    case 12:
        Branch(4);
        return 0xf; // 0x403f2d
    case 17:
        Branch(5);
        return 0x10; // 0x403f33
    case 21:
        Branch(6);
        return 0x11; // 0x403f39
    case 26:
        Branch(7);
        return 0x12; // 0x403f3f
    case 41:
        Branch(8);
        return 0x13; // 0x403f45
    case 57: {
        Branch(9); // 0x403f4b
        const u32 al = U(core::site::Function<OneFn>(kScienceNamesSite)(0)) & 0xffu;
        return al != 0 ? 0x26 : 0x14; // 0x403f55 .. 0x403f5c: no jump
    }
    case 73:
        Branch(10);
        return 0x15; // 0x403f60
    case 131:
        Branch(11);
        return 0x16; // 0x403f66
    case 1:
        Branch(12);
        return 4; // 0x403f6c
    case 111:
        Branch(13);
        return 5; // 0x403f72
    case 112:
        Branch(14);
        return 6; // 0x403f78
    case 0:
        Branch(15);
        return 0xb; // 0x403f7e
    case 115:
        Branch(16);
        return 3; // 0x403f84
    case 113:
        Branch(17);
        return 0xa; // 0x403f8a
    case 114:
        Branch(18);
        return 8; // 0x403f90
    case 116:
        Branch(19);
        return 7; // 0x403f96
    case 117:
        Branch(20);
        return 0x17; // 0x403f9c
    case 174:
        Branch(21);
        return 0x23; // 0x403fa2
    case 182:
        Branch(22);
        return 0x24; // 0x403fa8
    case 183:
        Branch(23);
        return 0x25; // 0x403fae
    default:
        Branch(24);
        return -1; // 0x403fb4
    }
}

namespace {

// A hundredth of the house's people times a level value, as 0x4ff917 .. 0x4ff93f (and 0x4ff9eb .. 0x4ffa13,
// 0x4ffa94 .. 0x4ffabc) compute it; the caller adds one when the remainder is not 0 (its own marks).
struct Hundredth {
    s32 quotient;
    bool exact;
};
Hundredth HundredthOf(u32 rec, s32 value)
{
    const s32 product = S(U(SignedWord(rec + kBuildingTable + kBuildingPeople)) * U(value)); // in 32 bits
    return {DivideBy100(product), Remainder(product, 100) == 0};
}

} // namespace

// 0x4ff8d0. house_model_value is called again (not reused) where the original calls it again.
int __cdecl HouseLevelGapA(int building)
{
    const ValueFn value = core::site::Function<ValueFn>(kHouseModelValueSite);
    const u32 rec = Rec(U(building));
    const s32 type = SignedWord(rec + kBuildingTable + kBuildingType); // 0x4ff8e6
    if (type < 0xc) {                         // 0x4ff8f0
        Branch(0);
        return 0;
    }
    Branch(1);
    if (type <= 0xd) { // 0x4ff8f9
        Branch(2);
        // 0x4ff9dc
        const Hundredth h =
            HundredthOf(rec, value(SignedWord(rec + kBuildingTable + kBuildingResource), 5)); // 0x4ff9e6 .. 0x4ffa13
        s32 need = h.quotient;
        if (h.exact) { // 0x4ffa17
            Branch(20);
        }
        else {
            Branch(21);
            ++need;
        }
        const s32 have = SignedWord(rec + kBuildingTable + kOffset6a);                                       // 0x4ffa21
        s32 eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 0xd); // 0x4ffa2b
        if (have >= eax) {                                                                 // 0x4ffa35
            Branch(22);
            eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 0xd); // 0x4ffa45
        }
        else {
            Branch(23);
            eax = have;
        }
        if (eax < need) { // 0x4ffa4f
            Branch(24);
            return eax;
        }
        Branch(25);
        return need;
    }
    Branch(3);
    if (type != 0xe) { // 0x4ff902
        Branch(4);
        return 0;
    }
    Branch(5);
    const Hundredth h =
        HundredthOf(rec, value(SignedWord(rec + kBuildingTable + kBuildingResource), 5)); // 0x4ff912 .. 0x4ff93f
    s32 ebx = h.quotient;
    if (h.exact) { // 0x4ff943
        Branch(6);
    }
    else {
        Branch(7);
        ++ebx;
    }
    s32 ebp;
    const s32 have72 = SignedWord(rec + kBuildingTable + kOffset72); // 0x4ff94d
    s32 eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 6); // 0x4ff958
    if (have72 >= eax) {                            // 0x4ff962
        Branch(8);
        ebp = value(SignedWord(rec + kBuildingTable + kBuildingResource), 6); // 0x4ff972
    }
    else {
        Branch(9);
        ebp = have72;
    }
    const s32 have6a = SignedWord(rec + kBuildingTable + kOffset6a); // 0x4ff983
    eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 0xd);  // 0x4ff98d
    if (have6a >= eax) {                           // 0x4ff997
        Branch(10);
        eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 0xd); // 0x4ff9a7
    }
    else {
        Branch(11);
        eax = have6a;
    }
    s32 ecx = ebp;
    if (ebp < eax) { // 0x4ff9b3
        Branch(12);
    }
    else {
        Branch(13);
        ecx = eax;
    }
    if (ebx >= ecx) { // 0x4ff9b9
        Branch(14);
        ecx = ebp;
        if (ebp < eax) { // 0x4ff9c3
            Branch(16);
        }
        else {
            Branch(17);
            ecx = eax;
        }
    }
    else {
        Branch(15);
        ecx = ebx;
    }
    ebx = S(U(ebx) - U(ecx)); // 0x4ff9c7
    eax = S(U(eax) - U(ecx)); // 0x4ff9c9
    if (ebx >= eax) {         // 0x4ff9d0
        Branch(18);
        return eax;
    }
    Branch(19);
    return ebx;
}

// 0x4ffa60.
int __cdecl HouseLevelGapB(int building)
{
    const ValueFn value = core::site::Function<ValueFn>(kHouseModelValueSite);
    const u32 rec = Rec(U(building));
    if (Word(rec + kBuildingTable + kBuildingType) != 0xe) { // 0x4ffa7c
        Branch(0);
        return 0;
    }
    Branch(1);
    const Hundredth h =
        HundredthOf(rec, value(SignedWord(rec + kBuildingTable + kBuildingResource), 5)); // 0x4ffa8f .. 0x4ffabc
    s32 ebp = h.quotient;
    if (h.exact) { // 0x4ffac0
        Branch(2);
    }
    else {
        Branch(3);
        ++ebp;
    }
    s32 ebx;
    const s32 have72 = SignedWord(rec + kBuildingTable + kOffset72); // 0x4ffaca
    s32 eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 6); // 0x4ffad4
    if (have72 >= eax) {                            // 0x4ffade
        Branch(4);
        ebx = value(SignedWord(rec + kBuildingTable + kBuildingResource), 6); // 0x4ffaee
    }
    else {
        Branch(5);
        ebx = have72;
    }
    const s32 have6a = SignedWord(rec + kBuildingTable + kOffset6a); // 0x4ffaff
    eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 0xd);  // 0x4ffb09
    if (have6a >= eax) {                           // 0x4ffb13
        Branch(6);
        eax = value(SignedWord(rec + kBuildingTable + kBuildingResource), 0xd); // 0x4ffb23
    }
    else {
        Branch(7);
        eax = have6a;
    }
    s32 ecx = ebx;
    if (ebx < eax) { // 0x4ffb2f
        Branch(8);
    }
    else {
        Branch(9);
        ecx = eax;
    }
    if (ebp < ecx) { // 0x4ffb35
        Branch(11);
        return ebp;
    }
    Branch(10);
    if (ebx >= eax) { // 0x4ffb40
        Branch(12);
        return eax;
    }
    Branch(13);
    return ebx;
}

// 0x4ea330.
int __cdecl BuildingClass3Level(int building)
{
    const u32 k = U(core::site::Function<OneFn>(kBuildingClassRawSite)(building)); // 0x4ea335
    if (k > 0xdu) {                                                                 // 0x4ea340 (unsigned)
        Branch(0);
        return 0; // 0x4ea363
    }
    Branch(1);
    switch (k) { // 0x4ea34a: the table at 0x4ea368 through the bytes at 0x4ea374
    case 0:
    case 1:
    case 11:
    case 12:
        Branch(2);
        return 3; // 0x4ea351
    case 2:
    case 3:
    case 4:
    case 8:
    case 13:
        Branch(3);
        return 2; // 0x4ea357
    default: // 5, 6, 7, 9, 10
        Branch(4);
        return 1; // 0x4ea35d
    }
}

namespace {

// The rule of a route flood: which neighbours it lets through and whether it counts its searches.
enum class Flood { kA, kB, kC };

// One neighbour of the tile at the head of the queue: through when its distance is still 0 and the flood's rule lets
// it, then its distance and its place at the queue's tail (which goes back to 0 after 0xcb0f). What happened, for
// the caller's marks: its distance was not 0, the rule failed, it went in and the tail was kept, or wrapped. tail is
// eax as the original keeps it.
enum class Step { kSeen, kBlocked, kQueued, kQueuedWrapped };
Step FloodNeighbour(Flood rule, u32 next, u32 passAt, u32 distance, u32 &tail)
{
    if (FixedDword(next * 4u + kDistances) != 0) {
        return Step::kSeen;
    }
    bool through;
    switch (rule) {
    case Flood::kA:
        through = FixedSignedByte(passAt + kPassableA) >= 0; // the sign alone
        break;
    case Flood::kB:
        through = (FixedWord(passAt * 2u + kPassableB) & 0x11du) != 0; // any of these bits
        break;
    default:
        through = FixedByte(passAt + kPassableC) == 0xfb; // this value alone
        break;
    }
    if (!through) {
        return Step::kBlocked;
    }
    SetFixedDword(next * 4u + kDistances, distance);
    tail = Dword(kQueueTail);
    SetFixedDword(tail * 4u + kQueue, next);
    ++tail;
    SetDword(kQueueTail, tail);
    if (S(tail) <= kQueueLast) {
        return Step::kQueued;
    }
    tail = 0;
    SetDword(kQueueTail, 0);
    return Step::kQueuedWrapped;
}

// The three floods: 0x503a60 (A), 0x588920 (B), 0x58d320 (C). They differ in the passable test, in whether the
// search counter at 0x102d1c4 goes up (A, B), in the order of the first writes, and in the end: B and C answer 0 for
// a target tile below 0 before reading its distance.
int Flood3(Flood rule, int x1, int y1, int x2, int y2)
{
    for (u32 i = 0; i < kTiles; ++i) { // all of it set to 0
        SetFixedDword(kDistances + i * 4u, 0);
    }
    const u32 start = Dword(kMapFirst) + U(y1) * 228u + U(x1);
    if (rule == Flood::kA) {
        const u32 searches = Dword(kRouteSearches); // 0x503a79
        SetDword(kRouteFlag, 1);                    // 0x503a87
        SetDword(kRouteStart, start);               // 0x503aa3
        SetDword(kRouteSearches, searches + 1u);    // 0x503aa8
    }
    else if (rule == Flood::kB) {
        SetDword(kRouteFlag, 1);                          // 0x588939
        const u32 searches = Dword(kRouteSearches) + 1u;  // 0x588959, 0x588961
        SetDword(kRouteStart, start);                     // 0x588962
        SetDword(kRouteSearches, searches);               // 0x588967
    }
    else {
        SetDword(kRouteFlag, 1);      // 0x58d335
        SetDword(kRouteStart, start); // 0x58d358
    }
    SetFixedDword(start * 4u + kDistances, 1); // 0x503aae / 0x58896d / 0x58d35d
    SetDword(kQueue, Dword(kRouteStart)); // 0x503aba / 0x58897e / 0x58d36e
    SetDword(kQueueHead, 0);              // 0x503ac6 / 0x58898d / 0x58d37d
    SetDword(kQueueTail, 1);              // 0x503acc / 0x58899a / 0x58d38a
    u32 tail = 1;                         // eax
    const u32 target = Dword(kMapFirst) + U(y2) * 228u + U(x2);
    for (;;) {
        const u32 at = FixedDword(Dword(kQueueHead) * 4u + kQueue);
        if (at == target) {
            Branch(0);
            break;
        }
        Branch(1);
        const u32 distance = FixedDword(at * 4u + kDistances) + 1u;
        // North, east, south, west; the rule's table read at the neighbour's own tile. For each: the distance test
        // (two marks), the rule (two), the tail's wrap (two).
        switch (FloodNeighbour(rule, at - 0xe4u, at - 0xe4u, distance, tail)) {
        case Step::kSeen:
            Branch(2);
            break;
        case Step::kBlocked:
            Branch(3);
            Branch(4);
            break;
        case Step::kQueued:
            Branch(3);
            Branch(5);
            Branch(6);
            break;
        case Step::kQueuedWrapped:
            Branch(3);
            Branch(5);
            Branch(7);
            break;
        }
        switch (FloodNeighbour(rule, at + 1u, at + 1u, distance, tail)) {
        case Step::kSeen:
            Branch(8);
            break;
        case Step::kBlocked:
            Branch(9);
            Branch(10);
            break;
        case Step::kQueued:
            Branch(9);
            Branch(11);
            Branch(12);
            break;
        case Step::kQueuedWrapped:
            Branch(9);
            Branch(11);
            Branch(13);
            break;
        }
        switch (FloodNeighbour(rule, at + 0xe4u, at + 0xe4u, distance, tail)) {
        case Step::kSeen:
            Branch(14);
            break;
        case Step::kBlocked:
            Branch(15);
            Branch(16);
            break;
        case Step::kQueued:
            Branch(15);
            Branch(17);
            Branch(18);
            break;
        case Step::kQueuedWrapped:
            Branch(15);
            Branch(17);
            Branch(19);
            break;
        }
        switch (FloodNeighbour(rule, at - 1u, at - 1u, distance, tail)) {
        case Step::kSeen:
            Branch(20);
            break;
        case Step::kBlocked:
            Branch(21);
            Branch(22);
            break;
        case Step::kQueued:
            Branch(21);
            Branch(23);
            Branch(24);
            break;
        case Step::kQueuedWrapped:
            Branch(21);
            Branch(23);
            Branch(25);
            break;
        }
        u32 head = Dword(kQueueHead) + 1u;
        SetDword(kQueueHead, head);
        if (S(head) <= kQueueLast) {
            Branch(26);
        }
        else {
            Branch(27);
            head = 0;
            SetDword(kQueueHead, 0);
        }
        if (head != tail) {
            Branch(28);
            continue;
        }
        Branch(29);
        break;
    }
    if (rule != Flood::kA) {
        if (S(target) < 0) { // 0x588afb / 0x58d4e3
            Branch(30);
            return 0;
        }
        Branch(31);
        if (FixedDword(target * 4u + kDistances) == 0) { // 0x588b06 / 0x58d4ee
            Branch(32);
            return 0;
        }
        Branch(33);
        return 1;
    }
    return FixedDword(target * 4u + kDistances) != 0 ? 1 : 0; // 0x503c22 .. 0x503c2f: no jump
}

} // namespace

// 0x503a60. Marks: 0, 1 the target reached; 2 .. 25 the four neighbours (0x503b0c .. 0x503bf4); 26, 27 the head
// wrapped (0x503c10); 28, 29 the queue empty (0x503c1c).
int __cdecl RouteFloodReachesA(int x1, int y1, int x2, int y2)
{
    return Flood3(Flood::kA, x1, y1, x2, y2);
}

// 0x58bc40.
int __cdecl RouteFloodCall(int x1, int y1, int x2, int y2)
{
    return core::reimpl::Function<FourFn>(kRouteFloodReachesA)(x1, y1, x2, y2); // 0x58bc54
}

// 0x588920. Marks as RouteFloodReachesA's, and 30 .. 33 the target's end tests (0x588afb, 0x588b06).
int __cdecl RouteFloodReachesB(int x1, int y1, int x2, int y2)
{
    return Flood3(Flood::kB, x1, y1, x2, y2);
}

// 0x58d320. Marks as RouteFloodReachesB's.
int __cdecl RouteFloodReachesC(int x1, int y1, int x2, int y2)
{
    return Flood3(Flood::kC, x1, y1, x2, y2);
}

const core::site::Site kFootprintTileTestSite{"footprint_tile_test", 0x4a4e70,
                                              {0x8b, 0x44, 0x24, 0x0c, 0x83, 0xf8, 0x01, 0x0f}};
const core::site::Site kForeignCityIndexSite{"foreign_city_index", 0x5b9350,
                                             {0x53, 0x55, 0x56, 0x57, 0xe8, 0x87, 0x8e, 0xea}};
const core::site::Site kForeignCityFlagSite{"foreign_city_flag", 0x5b93a0,
                                            {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0xc0}};
const core::site::Site kPopulationHighestSite{"population_highest_update", 0x566930,
                                              {0xa1, 0x7c, 0x6a, 0xfe, 0x00, 0x8b, 0x0d, 0xec}};
const core::site::Site kBuildingClassRawSite{"building_class_raw", 0x4e8d20,
                                             {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::ReturnMask;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

const Region kRoomSumWrites[] = {{kRoomSums, 8}};
const Region kSoldierWrites[] = {{kSoldiersA, 4}, {kSoldiersB, 4}};
// fig_cycle_slot's (+0x70 of every figure and the counters by kind), and the dword fig_cycle_kind declares.
const Region kAssignWrites[] = {{kFigureTable.address + 0x70, 2, kFigureTable.size, kFigureTable.count}, {0xef5800, 0x5bc}, {kStorageGoodToGet, 4}};
// +0x5c of every building.
const Region kLinkedWrites[] = {{kBuildingTable.address + kOffset5c, 4, kBuildingTable.size, kBuildingTable.count}};
// The heights of the map's tiles (the tile is not checked) and the two bytes after them.
const Region kHeightWrites[] = {{kHeights, 228 * 228}, {kHeightChanged, 2}};
const Region kFootprintWrites[] = {{kCurrentTile, 4}};
// 0x5b9350 writes this dword (through 0x4621e0).
const Region kForeignWrites[] = {{0x903128, 4}};
// population_add writes the population and the highest population; 0x566930 the latter.
const Region kNotingWrites[] = {{kPopulation, 4}, {kPopulationNoted, 4}, {0xfeb0ec, 4}};
const Region kRemoveWrites[] = {{kPopulation, 4}, {0xfeb0ec, 4}};
// Five of these write nothing themselves and call originals that write nothing (science_names, house_model_value,
// 0x4e8d20: their code reads only). They are registered as stateful all the same, because core/reimpl lets a pure
// registration call only pure replaced functions, not an original run in both sides. A stateful registration needs
// a region: a dword outside the saved game that only 0x48a580 writes (none of these, and none of their callees,
// reaches it), so declaring it changes nothing in what the comparison sees.
const Region kQueryWrites[] = {{kStorageGoodToGet, 4}};
// The distances (with 228 dwords either side: a neighbour of a tile on the map's first or last row) and the queue;
// the flood's numbers.
const Region kFloodWrites[] = {{kDistances - 228 * 4, (kTiles + 2 * 228) * 4}, {kQueue, kTiles * 4},
                               {kRouteSearches, 4}, {kRouteStart, 12}, {kRouteFlag, 4}};

const Callee kAssignCallees[] = {Ours(kFigureCycleKind), Ours(kFigureTakeCycleSlot)};
const Callee kMarginCallees[] = {Ours(kMapPointInside)};
const Callee kFootprintCallees[] = {Twice(kFootprintTileTestSite)};
const Callee kForeignCallees[] = {Twice(kForeignCityIndexSite), Ours(kBuildingFind3c3eByLink),
                                  Twice(kForeignCityFlagSite)};
const Callee kNotingCallees[] = {Twice(kPopulationAddSite)};
const Callee kRemoveCallCallees[] = {Ours(kPopulationRemove)};
const Callee kRemoveCallees[] = {Twice(kPopulationHighestSite)};
const Callee kChainWorkCallees[] = {Ours(kBuildingChainSum), Ours(kBuildingStorageAmount)};
const Callee kScienceCallees[] = {Twice(kScienceNamesSite)};
const Callee kHouseCallees[] = {Twice(kHouseModelValueSite)};
const Callee kClassCallees[] = {Twice(kBuildingClassRawSite)};
const Callee kFloodCallCallees[] = {Ours(kRouteFloodReachesA)};

} // namespace

const Replaced kSideSoldierCountAdjust{"side_soldier_cnt", 0x4e3420, {0x8b, 0x44, 0x24, 0x04, 0x33, 0xc9, 0x3b, 0xc1},
                                       Cdecl(2), Stateful(&SideSoldierCountAdjust, kSoldierWrites), Branches(15)};
const Replaced kFigureAssignCycleSlot{"fig_assign_slot", 0x4dd0b0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x56, 0xe8, 0x35},
                                      Cdecl(1), Stateful(&FigureAssignCycleSlot, kAssignWrites), Calls(kAssignCallees),
                                      Branches(8)};
const Replaced kModeValue56f0d0{"mode_val_56f0", 0x56f0d0, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x06, 0x77}, Cdecl(2),
                                Pure(&ModeValue56f0d0), Branches(15)};
const Replaced kMapPointInsideMargin{"map_inside_mgn", 0x496080, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0x7c},
                                     Cdecl(3), Pure(&MapPointInsideMargin), Calls(kMarginCallees), Branches(8)};
const Replaced kBuildingCheckLinkedFigure{"bld_linked_fig", 0x53e650, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8d, 0x04, 0xf5},
                                          Thiscall(1), Stateful(&BuildingCheckLinkedFigure, kLinkedWrites),
                                          Branches(12)};
const Replaced kTerrainHeightStep{"terrain_ht_step", 0x45fa20, {0x8b, 0x0d, 0xf8, 0x23, 0xda, 0x00, 0x55, 0x8b},
                                  Cdecl(1), Stateful(&TerrainHeightStep, kHeightWrites), Branches(24)};
const Replaced kImageForKindA{"image_kind_a", 0x482360, {0x8b, 0x4c, 0x24, 0x04, 0x83, 0xec, 0x70, 0x85}, Cdecl(2),
                              Pure(&ImageForKindA), Branches(8)};
const Replaced kImageForKindB{"image_kind_b", 0x4825c0, {0x83, 0xec, 0x70, 0x33, 0xc0, 0x56, 0x8b, 0x74}, Cdecl(3),
                              Pure(&ImageForKindB), Branches(16)};
const Replaced kFootprintTilesClear{"footprint_clear", 0x4a4840, {0x53, 0x8b, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x85},
                                    Cdecl(3), Stateful(&FootprintTilesClear, kFootprintWrites),
                                    Calls(kFootprintCallees), Branches(14)};
const Replaced kForeignCityCheck{"foreign_city_chk", 0x5b9410, {0x66, 0x83, 0x3d, 0x44, 0x2d, 0x90, 0x00, 0x00},
                                 Cdecl(1), Stateful(&ForeignCityCheck, kForeignWrites), ReturnMask(0xff),
                                 Calls(kForeignCallees), Branches(6)};
const Replaced kPopulationAddNoting{"pop_add_note", 0x5675b0, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xa3, 0x54, 0x91},
                                    Cdecl(1), Stateful(&PopulationAddNoting, kNotingWrites), Calls(kNotingCallees),
                                    Branches(0)};
const Replaced kPopulationRemoveCall{"pop_remove_call", 0x5675d0, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x46, 0x00},
                                     Cdecl(1), Stateful(&PopulationRemoveCall, kRemoveWrites),
                                     Calls(kRemoveCallCallees), Branches(0)};
const Replaced kPopulationRemove{"pop_remove", 0x567620, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0d, 0x7c, 0x6a}, Cdecl(1),
                                 Stateful(&PopulationRemove, kRemoveWrites), Calls(kRemoveCallees), Branches(2)};
const Replaced kBuildingChainSum{"bld_chain_sum", 0x5b23a0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04},
                                 Cdecl(1), Pure(&BuildingChainSum), Branches(12)};
const Replaced kBuildingChainNeedsWork{"bld_chain_work", 0x5b4670, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x56},
                                       Cdecl(2), Pure(&BuildingChainNeedsWork), Calls(kChainWorkCallees),
                                       Branches(30)};
const Replaced kNbrSameHeight{"nbr_same_height", 0x4a85f0, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14, 0x47}, Cdecl(2),
                              Pure(&NeighbourNextSameHeight), Branches(10)};
const Replaced kNeighbourHasFigureHere{"nbr_figure_here", 0x4a8650, {0x8b, 0x54, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8b},
                                       Cdecl(2), Pure(&NeighbourHasFigureHere), Branches(12)};
const Replaced kFigureAtBuildingState78{"fig_at_bld_78", 0x541610, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0x49},
                                        Cdecl(2), Pure(&FigureAtBuildingState78), Branches(8)};
const Replaced kTerrainAllows{"terrain_allows", 0x569d90, {0x8a, 0x44, 0x24, 0x08, 0x8b, 0x0d, 0x74, 0x1f}, Cdecl(2),
                              Pure(&TerrainAllows), Branches(18)};
const Replaced kClearTwoCnt{"clear_two_cnt", 0x566d20, {0x33, 0xc0, 0xa3, 0x8c, 0x6a, 0xfe, 0x00, 0xa3}, Cdecl(0),
                            Stateful(&ClearTwoCounters, kRoomSumWrites), Branches(0)};
const Replaced kTileTwoBitField{"tile_2bit", 0x4a30e0, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7d, 0x03}, Cdecl(2),
                                Pure(&TileTwoBitField), Branches(2)};
const Replaced kBuildingGoodsByKind{"bld_goods_kind", 0x40cc10, {0x8b, 0x44, 0x24, 0x08, 0x48, 0x83, 0xf8, 0x15},
                                    Cdecl(2), Pure(&BuildingGoodsByKind), Branches(17)};
const Replaced kBuildingCanAccept{"bld_can_accept", 0x48a880, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04},
                                  Cdecl(2), Pure(&BuildingCanAccept), Branches(40)};
const Replaced kFigureCycleKind{"fig_cycle_kind", 0x4e34f0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x34},
                                Cdecl(1), Stateful(&FigureCycleKind, kQueryWrites), Calls(kScienceCallees),
                                Branches(30)};
const Replaced kTypeCategory{"type_category", 0x403f00, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xe6, 0x3d}, Cdecl(1),
                             Stateful(&TypeCategory, kQueryWrites), Calls(kScienceCallees), Branches(25)};
const Replaced kHouseLevelGapA{"house_gap_a", 0x4ff8d0, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8d}, Cdecl(1),
                               Stateful(&HouseLevelGapA, kQueryWrites), Calls(kHouseCallees), Branches(26)};
const Replaced kHouseLevelGapB{"house_gap_b", 0x4ffa60, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xcd}, Cdecl(1),
                               Stateful(&HouseLevelGapB, kQueryWrites), Calls(kHouseCallees), Branches(14)};
const Replaced kBuildingClass3Level{"bld_class_3", 0x4ea330, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xe6, 0xe9},
                                    Cdecl(1), Stateful(&BuildingClass3Level, kQueryWrites), Calls(kClassCallees),
                                    Branches(5)};
const Replaced kRouteFloodReachesA{"route_flood_a", 0x503a60, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                   Cdecl(4), Stateful(&RouteFloodReachesA, kFloodWrites), Branches(30)};
const Replaced kRouteFloodCall{"route_flood_call", 0x58bc40, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c},
                               Cdecl(4), Stateful(&RouteFloodCall, kFloodWrites), Calls(kFloodCallCallees),
                               Branches(0)};
const Replaced kRouteFloodReachesB{"route_flood_b", 0x588920, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                   Cdecl(4), Stateful(&RouteFloodReachesB, kFloodWrites), Branches(34)};
const Replaced kRouteFloodReachesC{"route_flood_c", 0x58d320, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                   Cdecl(4), Stateful(&RouteFloodReachesC, kFloodWrites), Branches(34)};

} // namespace zeus::reimpl
