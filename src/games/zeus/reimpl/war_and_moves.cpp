// Small searches and moves of soldiers, companies, monsters and other figures in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Every conditional jump of the original has a branch mark on each of its sides here, and each distinct target of a
// jump table one mark; the comment at each mark gives the original's address. The loops over the figures (1 .. 1999)
// and the buildings (1 .. 3999), and those over a fixed few, have their test at the bottom and a fixed count (the
// table's room): their bottom jump has its two marks (taken in the loop's step, after the count is moved on), and
// none for "never entered", which the original has no way to. Every game variable is reached through At; the
// buildings, figures, companies and routes where their tables are now (they may have moved); a table that stays, read
// by a number that is not checked, and a pointer handed in are taken at the address itself (core/hook/site.h
// AtFixed). The original's arithmetic is kept in 32 bits. The distances each search writes for every figure or
// building it measures (0xf1395c, 0xf13958) are written in the same order. eax is returned as the original leaves it,
// all 32 bits; ecx, edx and the flags are not reproduced (no caller reads them).
// The functions of the game that are still the original's, and those of ours, are called through their addresses.
#include "games/zeus/reimpl/war_and_moves.h"

#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_carriers.h"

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
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
// The low byte of eax replaced, as the original leaves it; the byte goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may otherwise turn a write of
// only the low byte into a movzx that loses the high bytes).
u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
// The low word of eax replaced, as the original leaves it (the same barrier).
u32 WithAx(u32 eax, u32 ax)
{
    u32 low = ax & 0xffffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffff0000u) | low;
}
u32 Address(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}

// The figures' fields.
constexpr u32 kFigKind = 0x0a;      // byte
constexpr u32 kFigState = 0x0e;     // byte
constexpr u32 kFigFacing = 0x12;    // byte
constexpr u32 kFigX = 0x14;         // word
constexpr u32 kFigY = 0x16;         // word
constexpr u32 kFigDestX = 0x24;     // word
constexpr u32 kFigDestY = 0x26;     // word
constexpr u32 kFigTimer = 0x36;     // word
constexpr u32 kFigAction = 0x38;    // byte
constexpr u32 kFigRoute = 0x3a;     // word
constexpr u32 kFigPlace = 0x3c;     // word
constexpr u32 kFigLength = 0x3e;    // word
constexpr u32 kFigBusy = 0x65;      // byte
constexpr u32 kFigFight = 0x68;     // word
constexpr u32 kFigMode = 0x6e;      // byte
constexpr u32 kFigStrong = 0x130;   // byte
// The buildings' fields.
constexpr u32 kBldState = 0x00;     // byte
constexpr u32 kBldX = 0x06;         // word
constexpr u32 kBldY = 0x08;         // word
constexpr u32 kBldTile = 0x0c;      // dword
constexpr u32 kBldType = 0x10;      // word
// The companies' fields.
constexpr u32 kArmyX = 0x2e;        // word
constexpr u32 kArmyY = 0x30;        // word
constexpr u32 kArmyFoundX = 0x3a;   // word
constexpr u32 kArmyFoundY = 0x3c;   // word
constexpr u32 kArmyFound = 0x3e;    // word
constexpr u32 kArmyByte6a = 0x6a;   // byte (figure_stat writes it)

constexpr u32 kMeasuredX = 0xf1395c, kMeasuredY = 0xf13958; // the last |dx|, |dy| a search measured
constexpr u32 kFoundY = 0xf13940, kFoundX = 0xf13944;       // the tile a search found
constexpr u32 kBestDistance = 0xdbb834;
constexpr u32 kCurrentFigure = 0xef57ec;
constexpr u32 kTargetX = 0xfeaff0, kTargetY = 0xfeaff4;
constexpr u32 kMapOffset = 0xda2f80;     // dword added to a tile number
constexpr u32 kFloodDistances = 0x1079460; // dword a tile
constexpr u32 kPointsX = 0x902bc4, kPointsY = 0x902bd4; // eight words each

using StatFn = int(__cdecl *)(int figure, int item);
using Find2Fn = int(__cdecl *)(int figure, int limit);
using At3Fn = int(__cdecl *)(int x, int y, int limit);
using Dir4Fn = int(__cdecl *)(int x1, int y1, int x2, int y2);
using Flood2Fn = int(__cdecl *)(int x, int y);
using Bit2Fn = int(__cdecl *)(int i, int tile);

constexpr u32 kFigTile = 0x20;        // dword: the figure's tile
constexpr u32 kFigNextOnTile = 0x08;  // word: the next figure on the same tile
constexpr u32 kTerrainGrid = 0xcce128;  // dword a tile
constexpr u32 kSides = 0xda2470;      // eight dwords: the sides a roaming figure may take
constexpr u32 kKindBits = 0x6396a4;   // dword a figure kind (40 bytes apart): which two bits tile_two_bit_field reads
constexpr u32 kSideSteps = 0x637fd4;  // dword every 8 bytes: the tile offsets of the four sides

u32 FigureAt(s32 figure)
{
    return U(figure) * kFigureTable.size + kFigureTable;
}
u32 BuildingAt(s32 building)
{
    return U(building) * kBuildingTable.size + kBuildingTable;
}
u32 ArmyAt(s32 company)
{
    return U(company) * kArmyTable.size + kArmyTable;
}

} // namespace

// 0x4e1410.
int __cdecl FigureFindTargetNear(int figure, int limit)
{
    const u32 f = FigureAt(figure);
    const s32 y = SignedWord(f + kFigY); // 0x4e1424
    const s32 x = SignedWord(f + kFigX); // 0x4e142b
    return core::reimpl::Function<At3Fn>(kFigureFindTargetAt)(x, y, limit); // 0x4e1434
}

// 0x4e1440. Kinds less 0x28 go through the bytes at 0x4e1650 and the table at 0x4e1640: 0x28 .. 0x2a weigh 15 within
// figure_stat(current figure, 6), 0x3f 25 or 10 (by +0x130) unless +0x6e is 8, 0x40 17. A figure is taken when its
// weight less its distance is above the best's less the best distance (0xdbb834, the limit at first). Marks: 0, 1
// state not 1 (0x4e1488); 2, 3 +0x38 is 4 (0x4e1491); 4, 5 +0x65 set (0x4e149c); 6, 7 the kind above the table
// (0x4e14ad); 8 .. 11 the table's four targets (0x4e14bb); 12, 13 +0x6e is 8 (0x4e14c6); 14 .. 23 the distance of
// 0x3f; 24 .. 33 that of 0x28 .. 0x2a, 34, 35 beyond figure_stat's (0x4e156f); 36 .. 45 that of 0x40; 46, 47 taken
// (0x4e15d1); 48, 49 none found (0x4e1606); 50, 51 more figures (0x4e15fe). The original also reuses an argument
// slot on the stack for a value of its own; its one caller (0x4e1434) pops it at once, so it is not reproduced.
int __cdecl FigureFindTargetAt(int x, int y, int limit)
{
    SetDword(kBestDistance, U(limit)); // 0x4e145a
    const s32 range =
        core::site::Function<StatFn>(kFigureStatSite)(S(Dword(kCurrentFigure)), 6); // 0x4e1443, 0x4e1463
    s32 best = 0, bestWeight = 0;
    const s32 count = S(kFigureTable.Count());
    for (s32 i = 1; i < count; ++i, (i < count ? Branch(50) : Branch(51))) { // 0x4e15fe
        const u32 f = FigureAt(i);
        if (Byte(f + kFigState) != 1) { // 0x4e1488
            Branch(0);
            continue;
        }
        Branch(1);
        if (Byte(f + kFigAction) == 4) { // 0x4e1491
            Branch(2);
            continue;
        }
        Branch(3);
        if (Byte(f + kFigBusy) != 0) { // 0x4e149c
            Branch(4);
            continue;
        }
        Branch(5);
        const u32 k = static_cast<u32>(Byte(f + kFigKind)) - 0x28u; // 0x4e14a4, 0x4e14a7
        if (k > 0x18u) {                                            // 0x4e14ad
            Branch(6);
            continue;
        }
        Branch(7);
        s32 weight, d;
        if (k <= 2u) { // 0x4e1529
            Branch(8);
            const s32 fx = SignedWord(f + kFigX), fy = SignedWord(f + kFigY); // 0x4e1529, 0x4e152d
            s32 dx, dy;
            if (x > fx) { // 0x4e1533
                Branch(24);
                dx = S(U(x) - U(fx));
            }
            else {
                Branch(25);
                if (x < fx) { // 0x4e153b
                    Branch(26);
                    dx = S(U(fx) - U(x));
                }
                else {
                    Branch(27);
                    dx = 0;
                }
            }
            SetDword(kMeasuredX, U(dx)); // 0x4e1547
            if (y > fy) {                // 0x4e154d
                Branch(28);
                dy = S(U(y) - U(fy));
            }
            else {
                Branch(29);
                if (y < fy) { // 0x4e1555
                    Branch(30);
                    dy = S(U(fy) - U(y));
                }
                else {
                    Branch(31);
                    dy = 0;
                }
            }
            SetDword(kMeasuredY, U(dy)); // 0x4e1561
            if (dx < dy) {               // 0x4e1567
                Branch(32);
                d = dy;
            }
            else {
                Branch(33);
                d = dx;
            }
            if (d > range) { // 0x4e156f
                Branch(34);
                continue;
            }
            Branch(35);
            weight = 0xf;
        }
        else if (k == 0x17u) { // 0x4e14c2
            Branch(9);
            if (Byte(f + kFigMode) == 8) { // 0x4e14c6
                Branch(12);
                continue;
            }
            Branch(13);
            weight = Byte(f + kFigStrong) != 0 ? 0x19 : 0xa; // 0x4e14cc .. 0x4e14d9
            const s32 fy = SignedWord(f + kFigY), fx = SignedWord(f + kFigX); // 0x4e14dc, 0x4e14e2
            s32 dx, dy;
            if (x > fx) { // 0x4e14e8
                Branch(14);
                dx = S(U(x) - U(fx));
            }
            else {
                Branch(15);
                if (x < fx) { // 0x4e14f0
                    Branch(16);
                    dx = S(U(fx) - U(x));
                }
                else {
                    Branch(17);
                    dx = 0;
                }
            }
            SetDword(kMeasuredX, U(dx)); // 0x4e14fc
            if (y > fy) {                // 0x4e1502
                Branch(18);
                dy = S(U(y) - U(fy));
            }
            else {
                Branch(19);
                if (y < fy) { // 0x4e150a
                    Branch(20);
                    dy = S(U(fy) - U(y));
                }
                else {
                    Branch(21);
                    dy = 0;
                }
            }
            SetDword(kMeasuredY, U(dy)); // 0x4e1516
            if (dx < dy) {               // 0x4e151c
                Branch(22);
                d = dy;
            }
            else {
                Branch(23);
                d = dx;
            }
        }
        else if (k == 0x18u) { // 0x4e1578
            Branch(10);
            const s32 fx = SignedWord(f + kFigX), fy = SignedWord(f + kFigY); // 0x4e1578, 0x4e157c
            s32 dx, dy;
            if (x > fx) { // 0x4e1582
                Branch(36);
                dx = S(U(x) - U(fx));
            }
            else {
                Branch(37);
                if (x < fx) { // 0x4e158a
                    Branch(38);
                    dx = S(U(fx) - U(x));
                }
                else {
                    Branch(39);
                    dx = 0;
                }
            }
            SetDword(kMeasuredX, U(dx)); // 0x4e1596
            if (y > fy) {                // 0x4e159c
                Branch(40);
                dy = S(U(y) - U(fy));
            }
            else {
                Branch(41);
                if (y < fy) { // 0x4e15a4
                    Branch(42);
                    dy = S(U(fy) - U(y));
                }
                else {
                    Branch(43);
                    dy = 0;
                }
            }
            SetDword(kMeasuredY, U(dy)); // 0x4e15b0
            if (dx < dy) {               // 0x4e15b6
                Branch(44);
                d = dy;
            }
            else {
                Branch(45);
                d = dx;
            }
            weight = 0x11;
        }
        else { // 0x4e15e9: the other kinds 0x2b .. 0x3e
            Branch(11);
            continue;
        }
        // 0x4e15bf .. 0x4e15d1
        if (S(U(weight) - U(d)) > S(U(bestWeight) - Dword(kBestDistance))) {
            Branch(46);
            SetDword(kBestDistance, U(d)); // 0x4e15d3
            best = i;
            bestWeight = weight;
        }
        else {
            Branch(47);
        }
    }
    if (best == 0) { // 0x4e1606
        Branch(48);
        return 0;
    }
    Branch(49);
    const u32 b = FigureAt(best);
    const s32 bx = SignedWord(b + kFigX); // 0x4e161e
    SetDword(kFoundY, U(SignedWord(b + kFigY))); // 0x4e1625, 0x4e162c
    SetDword(kFoundX, U(bx));                    // 0x4e1635
    return best;
}

// 0x4d2690. On the early way eax is the figure's number; else what calc_missile_shooter_direction leaves. Marks: 0, 1
// the count below 20 (0x4d26af).
int __cdecl FigureFaceTargetTick(int figure)
{
    const u32 f = FigureAt(figure);
    SetWord(f + kFigTimer, static_cast<u16>(Word(f + kFigTimer) + 1u)); // 0x4d26a0
    if (static_cast<s16>(Word(f + kFigTimer)) < 0x14) {                 // 0x4d26a7, 0x4d26af
        Branch(0);
        return figure;
    }
    Branch(1);
    SetWord(f + kFigTimer, 0);                                                   // 0x4d26b4
    const s32 target = core::site::Function<Find2Fn>(kFigureFindTargetSite)(figure, 5); // 0x4d26bd
    const u32 t = FigureAt(target);
    const s32 ty = SignedWord(t + kFigY), tx = SignedWord(t + kFigX);   // 0x4d26d4, 0x4d26db
    const s32 sy = SignedWord(f + kFigY), sx = SignedWord(f + kFigX);   // 0x4d26ca, 0x4d26e4
    const int eax = core::reimpl::Function<Dir4Fn>(kCalcMissileShooterDirection)(sx, sy, tx, ty); // 0x4d26ed
    SetByte(f + kFigFacing, static_cast<u8>(eax)); // 0x4d26f5
    return eax;
}

// 0x4d8a80. Marks: 0, 1 a route (0x4d8a99, a signed word above 0); 2, 3 the direction is 8 (0x4d8acb); 4, 5 the place
// before the length (0x4d8ae1, signed words).
int __cdecl FigureNextRouteDirection(int figure)
{
    const u32 f = FigureAt(figure);
    const s32 route = SignedWord(f + kFigRoute); // 0x4d8a8f
    if (route <= 0) {                            // 0x4d8a99
        Branch(0);
        const s32 dy = SignedWord(f + kFigDestY), dx = SignedWord(f + kFigDestX); // 0x4d8a9b, 0x4d8aa2
        const s32 y = SignedWord(f + kFigY), x = SignedWord(f + kFigX);           // 0x4d8aab, 0x4d8ab2
        const u32 d = U(core::reimpl::Function<Dir4Fn>(kCalcGeneralDirection)(x, y, dx, dy)) & 0xffu; // 0x4d8abb
        if (d == 8) { // 0x4d8acb
            Branch(2);
            return 8;
        }
        Branch(3);
        return 0xa;
    }
    Branch(1);
    const s32 place = SignedWord(f + kFigPlace); // 0x4d8ad3
    if (place >= SignedWord(f + kFigLength)) {   // 0x4d8ada, 0x4d8ae1
        Branch(4);
        return 8;
    }
    Branch(5);
    return Byte(U(route) * kRouteTable.size + kRouteTable + U(place)); // 0x4d8ae9 .. 0x4d8afa
}

// 0x5026b0. eax follows the original: route_flood_call's, then by each building looked at the type in its low word,
// the flood's distance or the distance taken; the found building's number times 0x118 at the end. Marks: 0, 1 state
// not 1 (0x502701); 2 .. 9 type 0x3a, 0x3e, 0x3d, 0x85 (0x50270a .. 0x50271c); 10, 11 the flood's distance 0 or less
// (0x50272a); 12 .. 21 the distance; 22, 23 nearer (0x502774); 24, 25 none found (0x50279b); 26, 27 more buildings
// (0x502793). The original also reuses its argument slot on the stack for a value of its own; its two callers
// (0x500943, 0x5009cb) pop it at once, so it is not reproduced.
int __cdecl FormationNearestBuilding(int company)
{
    const u32 a = ArmyAt(company);
    const s32 ay = SignedWord(a + kArmyY), ax = SignedWord(a + kArmyX); // 0x5026c8, 0x5026cf
    u32 eax = U(core::reimpl::Function<Dir4Fn>(kRouteFloodCall)(ax, ay, -2, -2)); // 0x5026d8
    const s32 tx = S(Dword(kTargetX)); // 0x5026dd
    s32 found = 0, best = 0x2710;
    const s32 count = S(kBuildingTable.Count());
    for (s32 i = 1; i < count; ++i, (i < count ? Branch(26) : Branch(27))) { // 0x502793
        const u32 b = BuildingAt(i);
        if (Byte(b + kBldState) != 1) { // 0x502701
            Branch(0);
            continue;
        }
        Branch(1);
        const u32 type = Word(b + kBldType); // 0x502703
        eax = WithAx(eax, type);
        if (type == 0x3a) { // 0x50270a
            Branch(2);
            continue;
        }
        Branch(3);
        if (type == 0x3e) { // 0x502710
            Branch(4);
            continue;
        }
        Branch(5);
        if (type == 0x3d) { // 0x502716
            Branch(6);
            continue;
        }
        Branch(7);
        if (type == 0x85) { // 0x50271c
            Branch(8);
            continue;
        }
        Branch(9);
        eax = FixedDword(Dword(b + kBldTile) * 4u + kFloodDistances); // 0x50271e, 0x502721
        if (S(eax) <= 0) {                                       // 0x50272a
            Branch(10);
            continue;
        }
        Branch(11);
        const s32 bx = SignedWord(b + kBldX), by = SignedWord(b + kBldY); // 0x50272c, 0x502730
        s32 dx, dy;
        if (tx > bx) { // 0x502736
            Branch(12);
            dx = S(U(tx) - U(bx));
        }
        else {
            Branch(13);
            if (tx < bx) { // 0x50273e
                Branch(14);
                dx = S(U(bx) - U(tx));
            }
            else {
                Branch(15);
                dx = 0;
            }
        }
        const s32 ty = S(Dword(kTargetY)); // 0x502748
        SetDword(kMeasuredX, U(dx));       // 0x50274d
        if (ty > by) {                     // 0x502755
            Branch(16);
            dy = S(U(ty) - U(by));
        }
        else {
            Branch(17);
            if (ty < by) { // 0x50275b
                Branch(18);
                dy = S(U(by) - U(ty));
            }
            else {
                Branch(19);
                dy = 0;
            }
        }
        SetDword(kMeasuredY, U(dy)); // 0x502767
        s32 d;
        if (dx < dy) { // 0x50276c
            Branch(20);
            d = dy;
        }
        else {
            Branch(21);
            d = dx;
        }
        eax = U(d);
        if (d >= best) { // 0x502774
            Branch(22);
            continue;
        }
        Branch(23);
        found = i;
        best = d;
    }
    if (found <= 0) { // 0x50279b
        Branch(24);
        return S(eax);
    }
    Branch(25);
    const u32 b = BuildingAt(found);
    const u16 bx = Word(b + kBldX), by = Word(b + kBldY); // 0x5027ac, 0x5027b3
    SetWord(a + kArmyFoundX, bx);                         // 0x5027ba
    SetWord(a + kArmyFoundY, by);                         // 0x5027c1
    SetWord(a + kArmyFound, static_cast<u16>(found));     // 0x5027c8
    return S(U(found) * 0x118u);                          // 0x50279d .. 0x5027a9
}

// 0x4a40e0. The caller pushes two arguments; the second is not read. Both loops go over the eight points with their
// test at the bottom. Marks: 0, 1 a point's x above 0 (0x4a4113); 2, 3 none (0x4a4122); 4, 5 x 0 or less (0x4a414a); 6,
// 7 the flood's distance 0 (0x4a416c); 8, 9 not nearer (0x4a4170); 10, 11 none reached (0x4a4195); 12, 13 more points
// in the first loop (0x4a411e); 14, 15 in the second (0x4a418a).
int __cdecl FigureNearestOf8Points(int figure)
{
    const u32 f = FigureAt(figure);
    const s32 y = SignedWord(f + kFigY), x = SignedWord(f + kFigX); // 0x4a40f2, 0x4a40f9
    core::site::Function<Flood2Fn>(kFloodFromTileSite)(x, y);       // 0x4a4102
    s32 points = 0;
    for (u32 k = 0; k < 8; ++k, (k < 8 ? Branch(12) : Branch(13))) { // 0x4a411e
        if (FixedSignedWord(kPointsX + 2 * k) > 0) { // 0x4a410f, 0x4a4113
            Branch(1);
            ++points;
        }
        else {
            Branch(0);
        }
    }
    if (points <= 0) { // 0x4a4122
        Branch(2);
        return -1;
    }
    Branch(3);
    const u32 offset = Dword(kMapOffset); // 0x4a412b
    s32 best = 0;
    u32 nearest = 0x2710;
    for (u32 k = 0; k < 8; ++k, (k < 8 ? Branch(14) : Branch(15))) { // 0x4a418a
        const s32 px = FixedSignedWord(kPointsX + 2 * k); // 0x4a4144
        if (px <= 0) {                                           // 0x4a414a
            Branch(4);
            continue;
        }
        Branch(5);
        const s32 py = FixedSignedWord(kPointsY + 2 * k); // 0x4a414c
        const u32 d = FixedDword((offset + U(px) + U(py) * 228u) * 4u + kFloodDistances); // 0x4a4150 .. 0x4a4163
        if (d == 0) { // 0x4a416c
            Branch(6);
            continue;
        }
        Branch(7);
        if (S(d) >= S(nearest)) { // 0x4a4170
            Branch(8);
            continue;
        }
        Branch(9);
        nearest = d;
        best = S(k);
    }
    if (S(nearest) >= 0x2710) { // 0x4a4195
        Branch(10);
        return -1;
    }
    Branch(11);
    const u32 px = FixedByte(U(best) * 2u + kPointsX); // 0x4a41a0
    const u32 py = FixedByte(U(best) * 2u + kPointsY); // 0x4a41a7
    SetDword(kFoundX, px);                        // 0x4a41ae
    SetDword(kFoundY, py);                        // 0x4a41b4
    return best;
}

// 0x52f150. Kinds 0 .. 0x11 go through the bytes at 0x52f178 and the table at 0x52f16c. The rest of eax is the kind.
// Marks: 0, 1 above 0x11 (0x52f155); 2, 3 the table's two targets (0x52f15f).
int __thiscall MonsterKindFlag(void *self)
{
    const u32 kind = FixedDword(Address(self)); // 0x52f150
    if (kind > 0x11u) {                    // 0x52f155
        Branch(0);
        return S(WithAl(kind, 1));
    }
    Branch(1);
    switch (kind) { // 0x52f15f
    case 1:
    case 10:
    case 16:
        Branch(3); // 0x52f169
        return S(WithAl(kind, 1));
    default:
        Branch(2); // 0x52f166
        return S(WithAl(kind, 0));
    }
}

// 0x56b740. __stdcall (ret 8). Marks: 0, 1 state not 1 (0x56b769); 2, 3 kind not 0x35 (0x56b76e); 4, 5 +0x38 is 4
// (0x56b774); 6, 7 +0x68 set (0x56b77b); 8 .. 17 the distance; 18, 19 not nearer (0x56b7d9); 20, 21 the nearest at
// the limit or beyond (0x56b804); 22, 23 none found (0x56b80c); 24, 25 more figures (0x56b7f0).
int __stdcall FigureNearestType35(int figure, int limit)
{
    s32 best = 0, nearest = 0x2710;
    const s32 count = S(kFigureTable.Count());
    for (s32 i = 1; i < count; ++i, (i < count ? Branch(24) : Branch(25))) { // 0x56b7f0
        const u32 f = FigureAt(i);
        if (Byte(f + kFigState) != 1) { // 0x56b769
            Branch(0);
            continue;
        }
        Branch(1);
        if (Byte(f + kFigKind) != 0x35) { // 0x56b76e
            Branch(2);
            continue;
        }
        Branch(3);
        if (Byte(f + kFigAction) == 4) { // 0x56b774
            Branch(4);
            continue;
        }
        Branch(5);
        if (Word(f + kFigFight) != 0) { // 0x56b77b
            Branch(6);
            continue;
        }
        Branch(7);
        const u32 s = FigureAt(figure);
        const s32 fx = SignedWord(f + kFigX), fy = SignedWord(f + kFigY); // 0x56b781, 0x56b78d
        const s32 sy = SignedWord(s + kFigY), sx = SignedWord(s + kFigX); // 0x56b791, 0x56b798
        s32 dx, dy;
        if (sx > fx) { // 0x56b7a1
            Branch(8);
            dx = S(U(sx) - U(fx));
        }
        else {
            Branch(9);
            if (sx < fx) { // 0x56b7a7
                Branch(10);
                dx = S(U(fx) - U(sx));
            }
            else {
                Branch(11);
                dx = 0;
            }
        }
        SetDword(kMeasuredX, U(dx)); // 0x56b7b3
        if (sy > fy) {               // 0x56b7b9
            Branch(12);
            dy = S(U(sy) - U(fy));
        }
        else {
            Branch(13);
            if (sy < fy) { // 0x56b7c1
                Branch(14);
                dy = S(U(fy) - U(sy));
            }
            else {
                Branch(15);
                dy = 0;
            }
        }
        SetDword(kMeasuredY, U(dy)); // 0x56b7cb
        s32 d;
        if (dx < dy) { // 0x56b7d1
            Branch(16);
            d = dy;
        }
        else {
            Branch(17);
            d = dx;
        }
        if (d >= nearest) { // 0x56b7d9
            Branch(18);
            continue;
        }
        Branch(19);
        best = i;
        nearest = d;
    }
    if (nearest >= limit) { // 0x56b804
        Branch(20);
        return 0;
    }
    Branch(21);
    if (best == 0) { // 0x56b80c
        Branch(22);
        return 0;
    }
    Branch(23);
    return best;
}

// 0x4fc790. Marks: 0, 1 state not 1 (0x4fc7bd); 2, 3 +0x38 is 4 (0x4fc7c7); 4, 5 +0x65 set (0x4fc7ce); 6 .. 11 kind
// 0x28, 0x2a, not 0x29 (0x4fc7d4 .. 0x4fc7dc); 12, 13 not reached (0x4fc7f4); 14 .. 23 the distance; 24, 25 nearer
// (0x4fc83d); 26, 27 more figures (0x4fc855).
int __cdecl FigureNearestReachable28(int x, int y)
{
    s32 best = 0;
    SetDword(kBestDistance, 0x2710); // 0x4fc7a5
    const s32 count = S(kFigureTable.Count());
    for (s32 i = 1; i < count; ++i, (i < count ? Branch(26) : Branch(27))) { // 0x4fc855
        const u32 f = FigureAt(i);
        if (Byte(f + kFigState) != 1) { // 0x4fc7bd
            Branch(0);
            continue;
        }
        Branch(1);
        if (Byte(f + kFigAction) == 4) { // 0x4fc7c7
            Branch(2);
            continue;
        }
        Branch(3);
        if (Byte(f + kFigBusy) != 0) { // 0x4fc7ce
            Branch(4);
            continue;
        }
        Branch(5);
        const u32 kind = Byte(f + kFigKind); // 0x4fc7d0
        if (kind == 0x28) {                  // 0x4fc7d4
            Branch(6);
        }
        else {
            Branch(7);
            if (kind == 0x2a) { // 0x4fc7d8
                Branch(8);
            }
            else {
                Branch(9);
                if (kind != 0x29) { // 0x4fc7dc
                    Branch(10);
                    continue;
                }
                Branch(11);
            }
        }
        const s32 fy = SignedWord(f + kFigY), fx = SignedWord(f + kFigX); // 0x4fc7de, 0x4fc7e2
        if (core::reimpl::Function<Dir4Fn>(kRouteFloodReachesB)(x, y, fx, fy) == 0) { // 0x4fc7ea, 0x4fc7f4
            Branch(12);
            continue;
        }
        Branch(13);
        const s32 gx = SignedWord(f + kFigX), gy = SignedWord(f + kFigY); // 0x4fc7f6, 0x4fc7fa
        s32 dx, dy;
        if (x > gx) { // 0x4fc800
            Branch(14);
            dx = S(U(x) - U(gx));
        }
        else {
            Branch(15);
            if (x < gx) { // 0x4fc808
                Branch(16);
                dx = S(U(gx) - U(x));
            }
            else {
                Branch(17);
                dx = 0;
            }
        }
        SetDword(kMeasuredX, U(dx)); // 0x4fc814
        if (y > gy) {                // 0x4fc81a
            Branch(18);
            dy = S(U(y) - U(gy));
        }
        else {
            Branch(19);
            if (y < gy) { // 0x4fc822
                Branch(20);
                dy = S(U(gy) - U(y));
            }
            else {
                Branch(21);
                dy = 0;
            }
        }
        SetDword(kMeasuredY, U(dy)); // 0x4fc82e
        s32 d;
        if (dx < dy) { // 0x4fc833
            Branch(22);
            d = dy;
        }
        else {
            Branch(23);
            d = dx;
        }
        if (d >= S(Dword(kBestDistance))) { // 0x4fc83d
            Branch(24);
            continue;
        }
        Branch(25);
        SetDword(kBestDistance, U(d)); // 0x4fc83f
        best = i;
    }
    return best;
}

// 0x4ce290. The loop goes over the five with its test at the bottom; v / 100 rounds towards 0 (the original's
// multiplication by 0x51eb851f gives the same for every int). Marks: 0, 1 not above the best (0x4ce2b4); 2, 3 more
// values (0x4ce2c1).
int __cdecl BestOf5Hundreds(const int *values)
{
    const u32 p = Address(values);
    s32 best = 0, index = -1;
    for (s32 i = 0; i < 5; ++i, (i < 5 ? Branch(2) : Branch(3))) { // 0x4ce2c1
        const s32 v = S(FixedDword(p + U(i) * 4u)) / 100; // 0x4ce29f .. 0x4ce2b0
        if (v <= best) {                             // 0x4ce2b4
            Branch(0);
            continue;
        }
        Branch(1);
        best = v;
        index = i;
    }
    return index;
}

// 0x4a41c0. Rings 1 .. 5 around the figure's tile, clipped to the map ([0xda2f78] by [0xda2f7c]); the row and column
// being looked at go into 0xf13940 and 0xf13944 as the original keeps them there. A tile is free when its terrain has
// bit 2 and no figure stands on it but ones of kind 0x18 or 6. The test of the figure's number for 0 after it was
// found not 0 (0x4a42b2) can only fall through, so it has no marks. Marks: 0, 1 the figure itself on its tile
// (0x4a41e6); 2 .. 9 the four clips (0x4a4227, 0x4a4237, 0x4a4243, 0x4a4250); 10, 11 no rows (0x4a4282); 12, 13 no
// columns (0x4a4290); 14, 15 no bit 2 (0x4a42a3); 16, 17 nobody on the tile (0x4a42ab); 18 .. 21 kind 0x18, not 6
// (0x4a42c8, 0x4a42cd); 22, 23 the last of the tile's chain (0x4a42d8); 24, 25 more columns (0x4a42ec); 26, 27 more
// rows (0x4a430d); 28, 29 the last ring (0x4a431b). The original also reuses its argument slot on the stack for a
// value of its own; its one caller (0x4b60eb) pops it at once, so it is not reproduced.
int __cdecl FigureFindFreeWaterTile(int figure)
{
    const u32 f = FigureAt(figure);
    const u32 tile = Dword(f + kFigTile); // 0x4a41d6
    if (FixedSignedWord(tile * 2u + kFigureGrid) == figure) { // 0x4a41dc, 0x4a41e6
        Branch(0);
        return 1;
    }
    Branch(1);
    const s32 x0 = SignedWord(f + kFigX), y0 = SignedWord(f + kFigY); // 0x4a41ec, 0x4a41f3
    for (s32 r = 1;; ++r) {
        s32 xmax = S(U(x0) + U(r)), ymax = S(U(y0) + U(r));   // 0x4a4213, 0x4a4216
        s32 xmin = S(U(x0) - U(r)), ymin = S(U(y0) - U(r));   // 0x4a4219, 0x4a421b
        if (xmin >= 0) { // 0x4a4227
            Branch(3);
        }
        else {
            Branch(2);
            xmin = 0;
        }
        if (ymin >= 0) { // 0x4a4237
            Branch(5);
        }
        else {
            Branch(4);
            ymin = 0;
        }
        const s32 width = S(Dword(kMapWidth)); // 0x4a423b
        if (xmax < width) {                    // 0x4a4243
            Branch(7);
        }
        else {
            Branch(6);
            xmax = S(U(width) - 1u);
        }
        const s32 height = S(Dword(kMapHeight)); // 0x4a4248
        if (ymax < height) {                     // 0x4a4250
            Branch(9);
        }
        else {
            Branch(8);
            ymax = S(U(height) - 1u);
        }
        SetDword(kFoundY, U(ymin)); // 0x4a425c
        u32 at = Dword(kMapOffset) + U(ymin) * 228u + U(xmin); // 0x4a4259 .. 0x4a4274
        const u32 skip = U(xmin) - U(xmax) + 0xe3u;           // 0x4a4270 .. 0x4a4276
        if (ymin > ymax) {                                    // 0x4a4282
            Branch(10);
        }
        else {
            Branch(11);
            for (;;) {
                s32 x = xmin;
                SetDword(kFoundX, U(x)); // 0x4a428a
                if (x > xmax) {          // 0x4a4290
                    Branch(12);
                }
                else {
                    Branch(13);
                    for (;;) {
                        if ((FixedByte(at * 4u + kTerrainGrid) & 4u) == 0) { // 0x4a42a0, 0x4a42a3
                            Branch(14);
                        }
                        else {
                            Branch(15);
                            u32 g = FixedWord(at * 2u + kFigureGrid); // 0x4a42a5
                            if (g == 0) {                        // 0x4a42ab
                                Branch(16);
                                return 0;
                            }
                            Branch(17);
                            for (;;) {
                                const u32 h = FigureAt(static_cast<s16>(g)); // 0x4a42ad .. 0x4a42bc
                                const u32 kind = Byte(h + kFigKind);         // 0x4a42bf
                                if (kind == 0x18) {                          // 0x4a42c8
                                    Branch(18);
                                }
                                else {
                                    Branch(19);
                                    if (kind != 6) { // 0x4a42cd
                                        Branch(20);

                                        break;
                                    }
                                    Branch(21);
                                }
                                g = Word(h + kFigNextOnTile); // 0x4a42cf
                                if (g == 0) {                 // 0x4a42d8
                                    Branch(22);
                                    return 0;
                                }
                                Branch(23);
                            }
                        }
                        ++x;  // 0x4a42dc
                        ++at; // 0x4a42dd
                        SetDword(kFoundX, U(x)); // 0x4a42e6
                        if (x > xmax) {          // 0x4a42ec
                            Branch(24);
                            break;
                        }
                        Branch(25);
                    }
                }
                const u32 row = Dword(kFoundY) + 1u; // 0x4a42fa, 0x4a4303
                at += skip;                          // 0x4a4304
                SetDword(kFoundY, row);              // 0x4a4308
                if (S(row) > ymax) {                 // 0x4a430d
                    Branch(26);
                    break;
                }
                Branch(27);
            }
        }
        if (r + 1 > 5) { // 0x4a4313 .. 0x4a431b
            Branch(28);
            return 1;
        }
        Branch(29);
    }
}

// 0x4a31e0 (tile, figure). The eight dwords at 0xda2470 get the four sides' terrain (north, east, south, west at 0,
// 2, 4, 6) masked by what the figure may walk on (0x40; for kind 0x43 0x440, or 0x10000440 when its own tile has bit
// 28), the four corners 0. A side with a building (terrain bit 3) is closed by the building's type: 0x64 .. 0x72 for
// kinds 0x43 and 0x45, 0x83 for the others, 0x7b and 0xa4 for kinds other than 0x42, 0x43, 0x45, 0x16, 0x1b. With 3 or
// 4 sides open, each open side's tile_two_bit_field (by the kind's dword at 0x6396a4) is taken, and the sides above
// the least are closed. The original also writes the kind, the south side's terrain and the count into its two
// arguments' slots on the stack; its one caller (0x4d6aa5) pops them at once, so they are not reproduced. Both loops
// go over the four sides with their test at the bottom. The marks of the four sides' tests are 14 .. 35 (north,
// 0x4a32ac .. 0x4a331f), 36 .. 57 (east, 0x4a3332 ..), 58 .. 79 (south, 0x4a33b0 ..), 80 .. 101 (west, 0x4a3428 ..),
// each in the order of the jumps; the rest at their places below.
int __cdecl RoamAdjacentRoads(int tile, int figure)
{
    const u32 kind = Byte(FigureAt(figure) + kFigKind); // 0x4a31f5
    bool free = false;
    if (kind == 0x42) { // 0x4a3203
        Branch(0);
        free = true;
    }
    else {
        Branch(1);
        if (kind == 0x43) { // 0x4a3208
            Branch(2);
            free = true;
        }
        else {
            Branch(3);
            if (kind == 0x45) { // 0x4a320d
                Branch(4);
                free = true;
            }
            else {
                Branch(5);
                if (kind == 0x16) { // 0x4a3212
                    Branch(6);
                    free = true;
                }
                else {
                    Branch(7);
                    if (kind != 0x1b) { // 0x4a3217
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        free = true;
                    }
                }
            }
        }
    }
    const u32 t = U(tile);
    u32 mask = 0x40;
    if (kind != 0x43) { // 0x4a322e
        Branch(10);
    }
    else {
        Branch(11);
        mask = 0x440;
        if ((FixedDword(t * 4u + kTerrainGrid) & 0x10000000u) == 0) { // 0x4a323c, 0x4a3242
            Branch(12);
        }
        else {
            Branch(13);
            mask = 0x10000440;
        }
    }
    const u32 east = FixedDword(t * 4u + kTerrainGrid + 4u);   // 0x4a3249
    const u32 west = FixedDword(t * 4u + kTerrainGrid - 4u);   // 0x4a3250
    SetDword(kSides + 0x1c, 0);                           // 0x4a3259
    SetDword(kSides + 0x14, 0);                           // 0x4a3261
    SetDword(kSides + 0x0c, 0);                           // 0x4a3267
    SetDword(kSides + 0x04, 0);                           // 0x4a326d
    const u32 north = FixedDword(t * 4u + kTerrainGrid - 912u); // 0x4a3273
    SetDword(kSides + 0x08, east & mask);                  // 0x4a327a
    const u32 south = FixedDword(t * 4u + kTerrainGrid + 912u); // 0x4a3280
    u32 n = north & mask, s = south & mask;
    SetDword(kSides + 0x00, n);           // 0x4a3297
    SetDword(kSides + 0x10, s);           // 0x4a32a0
    SetDword(kSides + 0x18, west & mask); // 0x4a32a6
    // North (0x4a32ac).
    if ((north & 8u) == 0) {
        Branch(14);
    }
    else {
        Branch(15);
        const u32 type = Word(BuildingAt(FixedSignedWord(t * 2u + kBuildingGrid - 456u)) + kBldType); // 0x4a32ae .. 0x4a32c2
        const s32 v = static_cast<s16>(type);
        if (v < 0x64) { // 0x4a32d0
            Branch(16);
        }
        else {
            Branch(17);
            if (v > 0x72) { // 0x4a32d5
                Branch(18);
            }
            else {
                Branch(19);
                if (kind == 0x43) { // 0x4a32de
                    Branch(20);
                    n = 0;
                    SetDword(kSides + 0x00, 0);
                }
                else {
                    Branch(21);
                    if (kind != 0x45) { // 0x4a32e3
                        Branch(22);
                    }
                    else {
                        Branch(23);
                        n = 0;
                        SetDword(kSides + 0x00, 0); // 0x4a32e7
                    }
                }
            }
        }
        if (type != 0x83) { // 0x4a32f8
            Branch(24);
        }
        else {
            Branch(25);
            if (kind == 0x43) { // 0x4a32fd
                Branch(26);
            }
            else {
                Branch(27);
                if (kind == 0x45) { // 0x4a3302
                    Branch(28);
                }
                else {
                    Branch(29);
                    n = 0;
                    SetDword(kSides + 0x00, 0); // 0x4a3306
                }
            }
        }
        if (type == 0x7b) { // 0x4a3310
            Branch(30);
        }
        else {
            Branch(31);
            if (type != 0xa4) { // 0x4a3317
                Branch(32);
                goto east;
            }
            Branch(33);
        }
        if (free) { // 0x4a331f
            Branch(34);
        }
        else {
            Branch(35);
            n = 0;
            SetDword(kSides + 0x00, 0); // 0x4a3323
        }
    }
east:
    if ((east & 8u) == 0) { // 0x4a3332
        Branch(36);
    }
    else {
        Branch(37);
        const u32 type = Word(BuildingAt(FixedSignedWord(t * 2u + kBuildingGrid + 2u)) + kBldType); // 0x4a3334 .. 0x4a3348
        const s32 v = static_cast<s16>(type);
        if (v < 0x64) { // 0x4a3356
            Branch(38);
        }
        else {
            Branch(39);
            if (v > 0x72) { // 0x4a335b
                Branch(40);
            }
            else {
                Branch(41);
                if (kind == 0x43) { // 0x4a3360
                    Branch(42);
                    SetDword(kSides + 0x08, 0);
                }
                else {
                    Branch(43);
                    if (kind != 0x45) { // 0x4a3365
                        Branch(44);
                    }
                    else {
                        Branch(45);
                        SetDword(kSides + 0x08, 0); // 0x4a3367
                    }
                }
            }
        }
        if (type != 0x83) { // 0x4a3376
            Branch(46);
        }
        else {
            Branch(47);
            if (kind == 0x43) { // 0x4a337b
                Branch(48);
            }
            else {
                Branch(49);
                if (kind == 0x45) { // 0x4a3380
                    Branch(50);
                }
                else {
                    Branch(51);
                    SetDword(kSides + 0x08, 0); // 0x4a3382
                }
            }
        }
        if (type == 0x7b) { // 0x4a3390
            Branch(52);
        }
        else {
            Branch(53);
            if (type != 0xa4) { // 0x4a3397
                Branch(54);
                goto south;
            }
            Branch(55);
        }
        if (free) { // 0x4a339f
            Branch(56);
        }
        else {
            Branch(57);
            SetDword(kSides + 0x08, 0); // 0x4a33a1
        }
    }
south:
    if ((south & 8u) == 0) { // 0x4a33b0
        Branch(58);
    }
    else {
        Branch(59);
        const u32 type = Word(BuildingAt(FixedSignedWord(t * 2u + kBuildingGrid + 456u)) + kBldType); // 0x4a33b2 .. 0x4a33c6
        const s32 v = static_cast<s16>(type);
        if (v < 0x64) { // 0x4a33d4
            Branch(60);
        }
        else {
            Branch(61);
            if (v > 0x72) { // 0x4a33d9
                Branch(62);
            }
            else {
                Branch(63);
                if (kind == 0x43) { // 0x4a33de
                    Branch(64);
                    s = 0;
                    SetDword(kSides + 0x10, 0);
                }
                else {
                    Branch(65);
                    if (kind != 0x45) { // 0x4a33e3
                        Branch(66);
                    }
                    else {
                        Branch(67);
                        s = 0;
                        SetDword(kSides + 0x10, 0); // 0x4a33e7
                    }
                }
            }
        }
        if (type != 0x83) { // 0x4a33f2
            Branch(68);
        }
        else {
            Branch(69);
            if (kind == 0x43) { // 0x4a33f7
                Branch(70);
            }
            else {
                Branch(71);
                if (kind == 0x45) { // 0x4a33fc
                    Branch(72);
                }
                else {
                    Branch(73);
                    s = 0;
                    SetDword(kSides + 0x10, 0); // 0x4a3400
                }
            }
        }
        if (type == 0x7b) { // 0x4a340a
            Branch(74);
        }
        else {
            Branch(75);
            if (type != 0xa4) { // 0x4a3411
                Branch(76);
                goto west;
            }
            Branch(77);
        }
        if (free) { // 0x4a3419
            Branch(78);
        }
        else {
            Branch(79);
            s = 0;
            SetDword(kSides + 0x10, 0); // 0x4a341d
        }
    }
west:
    if ((west & 8u) == 0) { // 0x4a3428
        Branch(80);
    }
    else {
        Branch(81);
        const u32 type = Word(BuildingAt(FixedSignedWord(t * 2u + kBuildingGrid - 2u)) + kBldType); // 0x4a342a .. 0x4a343e
        const s32 v = static_cast<s16>(type);
        if (v < 0x64) { // 0x4a344c
            Branch(82);
        }
        else {
            Branch(83);
            if (v > 0x72) { // 0x4a3451
                Branch(84);
            }
            else {
                Branch(85);
                if (kind == 0x43) { // 0x4a3456
                    Branch(86);
                    SetDword(kSides + 0x18, 0);
                }
                else {
                    Branch(87);
                    if (kind != 0x45) { // 0x4a345b
                        Branch(88);
                    }
                    else {
                        Branch(89);
                        SetDword(kSides + 0x18, 0); // 0x4a345d
                    }
                }
            }
        }
        if (type != 0x83) { // 0x4a346c
            Branch(90);
        }
        else {
            Branch(91);
            if (kind == 0x43) { // 0x4a3471
                Branch(92);
            }
            else {
                Branch(93);
                if (kind == 0x45) { // 0x4a3476
                    Branch(94);
                }
                else {
                    Branch(95);
                    SetDword(kSides + 0x18, 0); // 0x4a3478
                }
            }
        }
        if (type == 0x7b) { // 0x4a3486
            Branch(96);
        }
        else {
            Branch(97);
            if (type != 0xa4) { // 0x4a348d
                Branch(98);
                goto count;
            }
            Branch(99);
        }
        if (free) { // 0x4a3495
            Branch(100);
        }
        else {
            Branch(101);
            SetDword(kSides + 0x18, 0); // 0x4a3497
        }
    }
count:
    s32 open = 0;
    if (n == 0) { // 0x4a34a9
        Branch(102);
    }
    else {
        Branch(103);
        open = 1;
    }
    if (Dword(kSides + 0x08) == 0) { // 0x4a34be
        Branch(104);
    }
    else {
        Branch(105);
        ++open;
    }
    if (s == 0) { // 0x4a34c7
        Branch(106);
    }
    else {
        Branch(107);
        ++open;
    }
    if (Dword(kSides + 0x18) == 0) { // 0x4a34d5
        Branch(108);
    }
    else {
        Branch(109);
        ++open;
    }
    if (open < 3) { // 0x4a34df
        Branch(110);
        return open;
    }
    Branch(111);
    const s32 bits = S(Dword(kind * 40u + kKindBits)); // 0x4a34e1 .. 0x4a34f7
    s32 least = 3, most = 0;
    s32 value[4] = {};
    for (u32 side = 0; side < 4; ++side, (side < 4 ? Branch(122) : Branch(123))) { // 0x4a3538
        if (Dword(kSides + side * 8u) == 0) { // 0x4a34fe, 0x4a3506
            Branch(112);
            continue;
        }
        Branch(113);
        const s32 at = S(Dword(kSideSteps + side * 8u) + t); // 0x4a3508, 0x4a350e
        const s32 v = core::reimpl::Function<Bit2Fn>(kTileTwoBitField)(bits, at); // 0x4a3512
        value[side] = v;
        if (least < v) { // 0x4a3520
            Branch(114);
        }
        else {
            Branch(115);
            least = v;
        }
        if (most > v) { // 0x4a3528
            Branch(116);
        }
        else {
            Branch(117);
            most = v;
        }
    }
    for (u32 side = 0; side < 4; ++side, (side < 4 ? Branch(124) : Branch(125))) { // 0x4a3559
        if (Dword(kSides + side * 8u) == 0) { // 0x4a3544
            Branch(118);
            continue;
        }
        Branch(119);
        if (value[side] <= least) { // 0x4a354a
            Branch(120);
            continue;
        }
        Branch(121);
        SetDword(kSides + side * 8u, 0); // 0x4a354c
        --open;
    }
    return open;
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
using core::reimpl::Stdcall;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

const core::site::Site kFigureFindTargetSite{"figure_find_target", 0x4e1670,
                                             {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}};
const core::site::Site kFloodFromTileSite{"flood_from_tile", 0x58d500, {0x53, 0x55, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}};

namespace {

constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}
constexpr Region ArmyField(DWORD field, DWORD size)
{
    return Region(kArmyTable.address + field, size, kArmyTable.size, kArmyTable.count);
}

// The flood's tables (route_flood_call and route_flood_reaches_b declare these; 0x58d500 writes the same and its
// byte a tile at 0x102d200): the distances with 228 dwords either side, the queue, the flood's numbers.
constexpr DWORD kTiles = 0xcb10;
#define ZEUS_FLOOD_WRITES                                                                                              \
    {kFloodDistances - 228 * 4, (kTiles + 2 * 228) * 4}, {0x10ac0a0, kTiles * 4}, {0x102d1c4, 4}, {0x102d1f4, 12},      \
        {0x10df2c0, 4}

// The best distance, the tile found and the distances measured; the companies' +0x6a (figure_stat).
const Region kTargetWrites[] = {{kBestDistance, 4}, {kFoundY, 8}, {kMeasuredY, 8}, ArmyField(kArmyByte6a, 1)};
// Its own: +0x12 and +0x36. What 0x4e1670 writes and the steps it calls (some replaced) declare: the search's
// numbers, the figures' +0x11, +0x4a .. +0x58, figure 0's +0x14 .. +0x17.
const Region kFaceWrites[] = {{kBestDistance, 4},
                              {kFoundY, 8},
                              {kMeasuredY, 8},
                              FigureField(0x11, 2),
                              {kFigureTable.address + kFigX, 4},
                              FigureField(kFigTimer, 2),
                              FigureField(0x4a, 15)};
const Region kFormationWrites[] = {ZEUS_FLOOD_WRITES, {kMeasuredY, 8}, ArmyField(kArmyFoundX, 6)};
const Region kPointsWrites[] = {ZEUS_FLOOD_WRITES, {0x102d200, kTiles}, {kFoundY, 8}};
const Region kNearestWrites[] = {{kMeasuredY, 8}};
const Region kWaterWrites[] = {{kFoundY, 8}};
const Region kSidesWrites[] = {{kSides, 32}};
const Region kReachableWrites[] = {ZEUS_FLOOD_WRITES, {kBestDistance, 4}, {kMeasuredY, 8}};

#undef ZEUS_FLOOD_WRITES

const Callee kNearCallees[] = {Ours(kFigureFindTargetAt)};
const Callee kAtCallees[] = {Twice(kFigureStatSite)};
const Callee kFaceCallees[] = {Twice(kFigureFindTargetSite), Ours(kCalcMissileShooterDirection)};
const Callee kRouteCallees[] = {Ours(kCalcGeneralDirection)};
const Callee kFormationCallees[] = {Ours(kRouteFloodCall)};
const Callee kPointsCallees[] = {Twice(kFloodFromTileSite)};
const Callee kReachableCallees[] = {Ours(kRouteFloodReachesB)};
const Callee kSidesCallees[] = {Ours(kTileTwoBitField)};

} // namespace

const Replaced kFigureFindTargetNear{"fig_target_near", 0x4e1410, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                     Cdecl(2), Stateful(&FigureFindTargetNear, kTargetWrites), Calls(kNearCallees),
                                     Branches(0)};
const Replaced kFigureFindTargetAt{"fig_target_at", 0x4e1440, {0x83, 0xec, 0x0c, 0x8b, 0x0d, 0xec, 0x57, 0xef},
                                   Cdecl(3), Stateful(&FigureFindTargetAt, kTargetWrites), Calls(kAtCallees),
                                   Branches(52)};
const Replaced kFigureFaceTargetTick{"fig_face_target", 0x4d2690, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x34, 0x40},
                                     Cdecl(1), Stateful(&FigureFaceTargetTick, kFaceWrites), Calls(kFaceCallees),
                                     Branches(2)};
const Replaced kFigureNextRouteDirection{"fig_route_dir", 0x4d8a80, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                         Cdecl(1), Pure(&FigureNextRouteDirection), Calls(kRouteCallees),
                                         Branches(6)};
const Replaced kFormationNearestBuilding{"form_near_bld", 0x5026b0, {0x51, 0x8b, 0x44, 0x24, 0x08, 0x53, 0x55, 0x56},
                                         Cdecl(1), Stateful(&FormationNearestBuilding, kFormationWrites),
                                         Calls(kFormationCallees), Branches(28)};
const Replaced kFigureNearestOf8Points{"fig_nearest_of8", 0x4a40e0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x33, 0xf6, 0x8d},
                                       Cdecl(1), Stateful(&FigureNearestOf8Points, kPointsWrites),
                                       Calls(kPointsCallees), Branches(16)};
const Replaced kMonsterKindFlag{"monster_kind", 0x52f150, {0x8b, 0x01, 0x83, 0xf8, 0x11, 0x77, 0x12, 0x33},
                                Thiscall(0), Pure(&MonsterKindFlag), Branches(4)};
const Replaced kFigureNearestType35{"fig_near_kind35", 0x56b740, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                   Stdcall(2), Stateful(&FigureNearestType35, kNearestWrites), Branches(26)};
const Replaced kFigureNearestReachable28{"fig_near_reach", 0x4fc790, {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x14, 0x56},
                                        Cdecl(2), Stateful(&FigureNearestReachable28, kReachableWrites),
                                        Calls(kReachableCallees), Branches(28)};
const Replaced kBestOf5Hundreds{"best_of5", 0x4ce290, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}, Cdecl(1),
                                Pure(&BestOf5Hundreds), Branches(4)};
const Replaced kFigureFindFreeWaterTile{"fig_free_water", 0x4a41c0, {0x8b, 0x4c, 0x24, 0x04, 0x83, 0xec, 0x14, 0x8d},
                                        Cdecl(1), Stateful(&FigureFindFreeWaterTile, kWaterWrites), Branches(30)};
const Replaced kRoamAdjacentRoads{"roam_adj_roads", 0x4a31e0, {0x83, 0xec, 0x28, 0x8b, 0x44, 0x24, 0x30, 0x33},
                                  Cdecl(2), Stateful(&RoamAdjacentRoads, kSidesWrites), Calls(kSidesCallees),
                                  Branches(126)};

} // namespace zeus::reimpl
