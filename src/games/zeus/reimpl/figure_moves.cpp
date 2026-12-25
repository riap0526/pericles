// Helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that many
// kinds of figure share when they move, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump table has one mark for each
// of its distinct targets, besides the two of the range check before it. The direction a figure faces is worked out
// five times in figure_tile_height_update, as five copies in the original's code: each copy here has marks of its
// own.
//
// Every game variable is reached through At or, where the original indexes a table that never moves with a number it
// does not check, AtFixed (core/hook/site.h). A record of a table that can move is counted from where the table is now
// (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits (a number outside an
// array reads or writes what the original reads or writes there; no range check is added). Each write has the
// original's width and order, reads and writes interleaved as there. eax is returned as the original leaves it, all 32
// bits; ecx, edx and the flags are not reproduced (the call sites that could be followed do not read them). The
// function of the game that is still the original's is called through its address.
#include "games/zeus/reimpl/figure_moves.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"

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
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
s32 SignedByte(u32 address) // sign-extended to 32 bits
{
    return static_cast<s8>(Byte(address));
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

// figure * 0x184 as the original computes it (* 3, * 32, + the number, * 4), in 32 bits.
constexpr u32 FigureRec(u32 figure)
{
    return figure * 97u * 4u;
}
// company * 0x9c as the original computes it (* 5, * 8, - the number, * 4), in 32 bits.
constexpr u32 FormationRec(u32 company)
{
    return company * 39u * 4u;
}
// building * 0x118 as the original computes it (* 7, * 5, * 8), in 32 bits.
constexpr u32 BuildingRec(u32 building)
{
    return building * 35u * 8u;
}

// inc and dec of a word in memory.
void IncWord(u32 address)
{
    SetWord(address, static_cast<u16>(Word(address) + 1u));
}
void DecWord(u32 address)
{
    SetWord(address, static_cast<u16>(Word(address) - 1u));
}

using ScienceFn = int(__cdecl *)(int flag);

} // namespace

// 0x4d94f0 (figure). The direction +0x11 is sign-extended and compared unsigned with 7: any other value moves
// nothing. The height +0x78 is compared unsigned with +0x79 and read again after each change.
int __cdecl FigureAdvanceTick(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4d94f0 .. 0x4d94fc
    const u32 f = rec + kFigureTable;
    const u32 x = f + kFigureRecCrossX, y = f + kFigureRecCrossY;
    const u32 d = U(SignedByte(f + kFigureRecByte11)); // 0x4d94ff
    if (d > 7u) {                                      // 0x4d9506, 0x4d9509
        Branch(0);
    }
    else {
        Branch(1);
        switch (d) { // 0x4d950b
        case 0:
            Branch(2);
            DecWord(y); // 0x4d9512
            break;
        case 1:
            Branch(3);
            DecWord(y); // 0x4d951b
            IncWord(x); // 0x4d9522
            break;
        case 2:
            Branch(4);
            IncWord(x); // 0x4d9532
            break;
        case 3:
            Branch(5);
            IncWord(y); // 0x4d952b
            IncWord(x); // 0x4d9532
            break;
        case 4:
            Branch(6);
            IncWord(y); // 0x4d953b
            break;
        case 5:
            Branch(7);
            IncWord(y); // 0x4d9544
            DecWord(x); // 0x4d9554
            break;
        case 6:
            Branch(8);
            DecWord(x); // 0x4d9554
            break;
        default:
            Branch(9);
            DecWord(y); // 0x4d954d
            DecWord(x); // 0x4d9554
            break;
        }
    }
    const u32 ticks = f + kFigureRecByte77, height = f + kFigureRecByte78, target = f + kFigureRecByte79;
    const u8 t = Byte(ticks); // 0x4d955b
    if (t == 0) {             // 0x4d9563, 0x4d9565
        Branch(10);
        const u8 h = Byte(height); // 0x4d95f6
        if (h == 0) {              // 0x4d95fc, 0x4d95fe
            Branch(24);
        }
        else {
            Branch(25);
            SetByte(height, static_cast<u8>(h - 1u)); // 0x4d9602
        }
        return S(rec);
    }
    Branch(11);
    SetByte(ticks, static_cast<u8>(t - 1u)); // 0x4d956d
    if (static_cast<u8>(t - 1u) == 0) {      // 0x4d9573
        Branch(12);
        SetByte(f + kFigureRecByte65, 0); // 0x4d9575
        SetByte(f + kFigureRecByte1d, 0); // 0x4d957b
        return S(rec);
    }
    Branch(13);
    if (Byte(height) >= Byte(target)) { // 0x4d9582 .. 0x4d9590
        Branch(14);
    }
    else {
        Branch(15);
        SetByte(height, static_cast<u8>(Byte(height) + 1u)); // 0x4d9592, 0x4d9594
    }
    if (Byte(height) <= Byte(target)) { // 0x4d959a .. 0x4d95a8
        Branch(16);
    }
    else {
        Branch(17);
        SetByte(height, static_cast<u8>(Byte(height) - 1u)); // 0x4d95aa, 0x4d95ac
    }
    const u32 grid = Dword(f + kFigureRecGridOffset);                // 0x4d95b2
    if ((FixedDword(kTerrainGrid + grid * 4u) & 0x10000400u) == 0) { // 0x4d95b8, 0x4d95c3
        Branch(18);
        return S(rec);
    }
    Branch(19);
    if (Byte(height) >= Byte(target)) { // 0x4d95c5 .. 0x4d95d3
        Branch(20);
    }
    else {
        Branch(21);
        SetByte(height, static_cast<u8>(Byte(height) + 1u)); // 0x4d95d5, 0x4d95d7
    }
    if (Byte(height) <= Byte(target)) { // 0x4d95dd .. 0x4d95eb
        Branch(22);
        return S(rec);
    }
    Branch(23);
    SetByte(height, static_cast<u8>(Byte(height) - 1u)); // 0x4d95ed, 0x4d95ef
    return S(rec);
}

namespace {

// 0x4d75b2: the height countdown, +0x1d and the two heights cleared, in this order; eax is left as it came.
int ClearHeights(u32 f, u32 eax)
{
    SetByte(f + kFigureRecByte77, 0); // 0x4d75b2
    SetByte(f + kFigureRecByte1d, 0); // 0x4d75b9
    SetByte(f + kFigureRecByte78, 0); // 0x4d75c0
    SetByte(f + kFigureRecByte79, 0); // 0x4d75c7
    return S(eax);
}

// What is added to a grid offset for the next tile in direction d (0 .. 7 after the mask): the exe's table.
u32 Delta(u32 d)
{
    return Dword(kGridDirectionDelta + (d & 7u) * 4u);
}

// The route path's step: the byte at path * 500 + step (both sign-extended words, not checked), zero-extended.
u32 RouteDirection(u32 f, u16 step)
{
    const s32 path = SignedWord(f + kFigureRecRoutePath);
    return Byte(kRouteTable + U(path) * kRoutePathSize + U(static_cast<s16>(step)));
}

// 0x4d7616 .. 0x4d771d: a road tile with bit 8 and an animation: only on the maps science_names (0x4200f0) answers
// for, and only on a building of type 0xc7. The current and next tiles' animations (15 .. 20) pick the heights.
int HeightsOnRoadBit8(u32 f, u32 g)
{
    const s32 b = FixedSignedWord(kBuildingGrid + g * 2u);                                // 0x4d7616
    const u32 science = U(core::site::Function<ScienceFn>(kScienceNamesSite)(0)); // 0x4d761e .. 0x4d7625
    if ((science & 0xffu) == 0) {                                                    // 0x4d7628, 0x4d762a
        Branch(12);
        return S(science);
    }
    Branch(13);
    if (Word(BuildingRec(U(b)) + kBuildingTable + kBuildingType) != 0xc7) { // 0x4d7630 .. 0x4d7646
        Branch(14);
        return S(U(b) * 7u);
    }
    Branch(15);
    u32 d;
    const u16 step = Word(f + kFigureRecRouteStep);                                   // 0x4d764c
    if (static_cast<s16>(step) < static_cast<s16>(Word(f + kFigureRecRouteLength))) { // 0x4d7653, 0x4d765a
        Branch(16);
        d = RouteDirection(f, step); // 0x4d7678 .. 0x4d7694
    }
    else {
        Branch(17);
        d = U(SignedByte(f + kFigureRecByte11)); // 0x4d765c
        if (S(d) < 8) {                          // 0x4d7663, 0x4d7666
            Branch(18);
        }
        else {
            Branch(19);
            d = U(SignedByte(f + kFigureRecByte12)); // 0x4d7668
            if (S(d) < 8) {                          // 0x4d766f, 0x4d7672
                Branch(20);
            }
            else {
                Branch(21);
                d = 0; // 0x4d7674
            }
        }
    }
    const u32 g2 = Dword(f + kFigureRecGridOffset);      // 0x4d7696
    SetByte(f + kFigureRecByte77, 0x1e);                 // 0x4d76a1
    const u32 next = FixedByte(kTileAnimGrid + Delta(d) + g2); // 0x4d76a8, 0x4d76af
    const u32 cur = FixedByte(kTileAnimGrid + g);              // 0x4d76b8
    bool dl = false, cl = false;
    if (cur - 0xfu > 5u) { // 0x4d76c0 .. 0x4d76ca
        Branch(22);
    }
    else {
        Branch(23);
        switch (cur - 0xfu) { // 0x4d76cc
        case 1:
        case 4:
            Branch(25);
            cl = true; // 0x4d76d7
            break;
        default:
            Branch(24);
            dl = true; // 0x4d76d3
            break;
        }
    }
    const u32 eax = next - 0xfu; // 0x4d76d9
    if (eax > 5u) {              // 0x4d76dc, 0x4d76df
        Branch(26);
        return S(eax);
    }
    Branch(27);
    switch (eax) { // 0x4d76e5
    case 1:
    case 4:
        Branch(29);
        if (!dl) { // 0x4d7707, 0x4d7709
            Branch(32);
            return S(eax);
        }
        Branch(33);
        SetByte(f + kFigureRecByte79, 0x23); // 0x4d770f
        SetByte(f + kFigureRecByte78, 5);    // 0x4d7716
        return S(eax);
    default:
        Branch(28);
        if (!cl) { // 0x4d76ec, 0x4d76ee
            Branch(30);
            return S(eax);
        }
        Branch(31);
        SetByte(f + kFigureRecByte79, 0);    // 0x4d76f4
        SetByte(f + kFigureRecByte78, 0x23); // 0x4d76fb
        return S(eax);
    }
}

// 0x4d7850 .. 0x4d7afb: a tile off the road, or a road tile the two road cases above did not take: the heights by
// the tile's height against the previous tile's and the one ahead (two tiles on with bits 0x400 and 0x800000, the
// next tile with bit 0x10000400), else the figure of kind 0x27 facing bit 0x8000. eax is what came in (0 or 0x40) on
// the last path.
int HeightsOffRoad(u32 f, u32 t, u32 eax)
{
    bool slopes = false;
    if ((t & 0x400u) == 0) { // 0x4d7850, 0x4d7853
        Branch(65);
    }
    else {
        Branch(66);
        if ((t & 0x800000u) == 0) { // 0x4d7859, 0x4d785f
            Branch(67);
        }
        else {
            Branch(68);
            slopes = true;
        }
    }
    if (slopes) {
        const s32 y = SignedWord(f + kFigureRecPrevTileY);             // 0x4d7865
        const u32 start = Dword(kMapStartOffset);                      // 0x4d786c
        const u32 g = Dword(f + kFigureRecGridOffset);                 // 0x4d7872
        const s32 here = FixedSignedByte(kTileHeightGrid + g);              // 0x4d787b
        const s32 x = SignedWord(f + kFigureRecPrevTileX);             // 0x4d7885
        const u32 previous = start + U(x) + U(y) * 228u;               // 0x4d788c .. 0x4d789f
        u32 d;
        const u16 step = Word(f + kFigureRecRouteStep);                                   // 0x4d788e
        if (static_cast<s16>(step) < static_cast<s16>(Word(f + kFigureRecRouteLength))) { // 0x4d7895, 0x4d78a2
            Branch(69);
            d = RouteDirection(f, step); // 0x4d78c0 .. 0x4d78d5
        }
        else {
            Branch(70);
            d = U(SignedByte(f + kFigureRecByte11)); // 0x4d78a4
            if (S(d) < 8) {                          // 0x4d78ab, 0x4d78ae
                Branch(71);
            }
            else {
                Branch(72);
                d = U(SignedByte(f + kFigureRecByte12)); // 0x4d78b0
                if (S(d) < 8) {                          // 0x4d78b7, 0x4d78ba
                    Branch(73);
                }
                else {
                    Branch(74);
                    d = 0; // 0x4d78bc
                }
            }
        }
        const s32 prev = FixedSignedByte(kTileHeightGrid + previous);            // 0x4d78df
        const u32 delta = Delta(d);                                         // 0x4d78e6
        const s32 ahead = FixedSignedByte(kTileHeightGrid + g + delta * 2u);     // 0x4d78ed: two tiles on
        if (Byte(f + kFigureRecByte77) != 0) {                              // 0x4d78f5 .. 0x4d78fd
            Branch(75);
            return ahead;
        }
        Branch(76);
        SetByte(f + kFigureRecByte77, 0x1e); // 0x4d7905
        if (prev <= here) {                  // 0x4d7903, 0x4d790c
            Branch(77);
        }
        else {
            Branch(78);
            SetByte(f + kFigureRecByte79, 0);    // 0x4d790e
            SetByte(f + kFigureRecByte78, 0x23); // 0x4d7915
            return ahead;
        }
        if (ahead <= here) { // 0x4d7921, 0x4d7923
            Branch(79);
        }
        else {
            Branch(80);
            SetByte(f + kFigureRecByte79, 0x23); // 0x4d7925
            SetByte(f + kFigureRecByte78, 0);    // 0x4d792c
            return ahead;
        }
        if (prev >= here) { // 0x4d7938, 0x4d793a
            Branch(81);
        }
        else {
            Branch(82);
            SetByte(f + kFigureRecByte79, 0);    // 0x4d793c
            SetByte(f + kFigureRecByte78, 0x23); // 0x4d7943
            return ahead;
        }
        if (ahead >= here) { // 0x4d794f, 0x4d7951
            Branch(83);
            return ahead;
        }
        Branch(84);
        SetByte(f + kFigureRecByte79, 0x23); // 0x4d7957
        SetByte(f + kFigureRecByte78, 0);    // 0x4d795e
        return ahead;
    }
    if ((t & 0x10000400u) != 0) { // 0x4d796a, 0x4d7970
        Branch(86);
        const s32 y = SignedWord(f + kFigureRecPrevTileY);  // 0x4d7976
        const u32 start = Dword(kMapStartOffset);           // 0x4d797d
        const u32 g = Dword(f + kFigureRecGridOffset);      // 0x4d7983
        const s32 here = FixedSignedByte(kTileHeightGrid + g);   // 0x4d798c
        const s32 x = SignedWord(f + kFigureRecPrevTileX);  // 0x4d7996
        const u32 previous = start + U(x) + U(y) * 228u;    // 0x4d799d .. 0x4d79b0
        u32 d;
        const u16 step = Word(f + kFigureRecRouteStep);                                   // 0x4d799f
        if (static_cast<s16>(step) < static_cast<s16>(Word(f + kFigureRecRouteLength))) { // 0x4d79a6, 0x4d79b3
            Branch(87);
            d = RouteDirection(f, step); // 0x4d79d1 .. 0x4d79e6
        }
        else {
            Branch(88);
            d = U(SignedByte(f + kFigureRecByte11)); // 0x4d79b5
            if (S(d) < 8) {                          // 0x4d79bc, 0x4d79bf
                Branch(89);
            }
            else {
                Branch(90);
                d = U(SignedByte(f + kFigureRecByte12)); // 0x4d79c1
                if (S(d) < 8) {                          // 0x4d79c8, 0x4d79cb
                    Branch(91);
                }
                else {
                    Branch(92);
                    d = 0; // 0x4d79cd
                }
            }
        }
        const s32 prev = FixedSignedByte(kTileHeightGrid + previous);    // 0x4d79ed
        const s32 ahead = FixedSignedByte(kTileHeightGrid + Delta(d) + g); // 0x4d79f9, 0x4d7a00: the next tile
        if (prev <= here) {                                         // 0x4d79f7, 0x4d7a08
            Branch(93);
        }
        else {
            Branch(94);
            SetByte(f + kFigureRecByte77, 0xf);  // 0x4d7a0a
            SetByte(f + kFigureRecByte79, 0);    // 0x4d7a11
            SetByte(f + kFigureRecByte78, 0x1e); // 0x4d7a18
            return ahead;
        }
        if (ahead <= here) { // 0x4d7a24, 0x4d7a26
            Branch(95);
        }
        else {
            Branch(96);
            SetByte(f + kFigureRecByte77, 0xf);  // 0x4d7a28
            SetByte(f + kFigureRecByte79, 0x1e); // 0x4d7a2f
            SetByte(f + kFigureRecByte78, 0);    // 0x4d7a36
            return ahead;
        }
        // 0x4d7a42, 0x4d7a44: both sides write the same three bytes (0x4d7a46 .. 0x4d7a54, 0x4d7a60 .. 0x4d7a70).
        if (prev >= here) {
            Branch(97);
        }
        else {
            Branch(98);
        }
        SetByte(f + kFigureRecByte77, 0);
        SetByte(f + kFigureRecByte79, 0);
        SetByte(f + kFigureRecByte78, 0);
        return ahead;
    }
    Branch(85);
    if (Byte(f + kFigureRecType) != 0x27) { // 0x4d7a7c, 0x4d7a83
        Branch(99);
        SetByte(f + kFigureRecByte78, 0); // 0x4d7afb
        return S(eax);
    }
    Branch(100);
    u32 d;
    const u16 step = Word(f + kFigureRecRouteStep);                                   // 0x4d7a85
    if (static_cast<s16>(step) < static_cast<s16>(Word(f + kFigureRecRouteLength))) { // 0x4d7a8c, 0x4d7a93
        Branch(101);
        d = RouteDirection(f, step); // 0x4d7ab1 .. 0x4d7acd
    }
    else {
        Branch(102);
        d = U(SignedByte(f + kFigureRecByte11)); // 0x4d7a95
        if (S(d) < 8) {                          // 0x4d7a9c, 0x4d7a9f
            Branch(103);
        }
        else {
            Branch(104);
            d = U(SignedByte(f + kFigureRecByte12)); // 0x4d7aa1
            if (S(d) < 8) {                          // 0x4d7aa8, 0x4d7aab
                Branch(105);
            }
            else {
                Branch(106);
                d = 0; // 0x4d7aad
            }
        }
    }
    const u32 g = Dword(f + kFigureRecGridOffset);              // 0x4d7acf
    const u32 tile = Delta(d) + g;                              // 0x4d7ad8, 0x4d7adf
    if ((FixedDword(kTerrainGrid + tile * 4u) & 0x8000u) == 0) { // 0x4d7ae1 .. 0x4d7aeb
        Branch(107);
    }
    else {
        Branch(108);
        SetByte(f + kFigureRecByte40, 0x18); // 0x4d7aed
        SetByte(f + kFigureRecByte65, 1);    // 0x4d7af4
    }
    SetByte(f + kFigureRecByte78, 0); // 0x4d7afb
    return S(tile);
}

} // namespace

// 0x4d7580 (figure). The kind (+0xa) less 0x14, checked unsigned against 0x2c, goes through a table: kinds 0x14,
// 0x19, 0x23, 0x2c, 0x39, 0x3f and 0x40 have their heights cleared. Then the road byte +0x41 from bit 0x40 of the
// figure's tile, and the heights by the tile's other bits.
int __cdecl FigureTileHeightUpdate(int figure)
{
    const u32 f = FigureRec(U(figure)) + kFigureTable; // 0x4d7580 .. 0x4d7592
    const u32 kind = static_cast<u32>(Byte(f + kFigureRecType)) - 0x14u; // 0x4d7595, 0x4d759b
    if (kind > 0x2cu) {                                                  // 0x4d759e, 0x4d75a1
        Branch(0);
    }
    else {
        Branch(1);
        switch (kind) { // 0x4d75ab
        case 0x00:
        case 0x05:
        case 0x0f:
        case 0x18:
        case 0x25:
        case 0x2b:
        case 0x2c:
            Branch(2);
            return ClearHeights(f, kind); // 0x4d75b2
        default:
            Branch(3);
            break;
        }
    }
    const u32 g = Dword(f + kFigureRecGridOffset); // 0x4d75d3
    const u32 t = FixedDword(kTerrainGrid + g * 4u);    // 0x4d75d9
    u32 eax = t & 0x40u;                           // 0x4d75e0, 0x4d75e2
    if (eax == 0) {                                // 0x4d75e5
        Branch(4);
        SetByte(f + kFigureRecOnRoad, 0); // 0x4d75f0
    }
    else {
        Branch(5);
        SetByte(f + kFigureRecOnRoad, 1); // 0x4d75e7
    }
    if (eax == 0) { // 0x4d75f7, 0x4d75f9
        Branch(6);
        return HeightsOffRoad(f, t, eax);
    }
    Branch(7);
    if ((t & 8u) == 0) { // 0x4d75ff, 0x4d7602
        Branch(8);
    }
    else {
        Branch(9);
        if (FixedByte(kTileAnimGrid + g) == 0) { // 0x4d7608 .. 0x4d7610
            Branch(10);
        }
        else {
            Branch(11);
            return HeightsOnRoadBit8(f, g);
        }
    }
    // 0x4d7722, 0x4d7724: eax is still t & 0x40, which was not 0 at 0x4d75f9 (nothing between writes eax), so the jump
    // is never taken (no mark on that side; its code is kept as the original's).
    if (eax == 0) {
        return HeightsOffRoad(f, t, eax);
    }
    Branch(34);
    if ((t & 4u) == 0) { // 0x4d772a, 0x4d772d
        Branch(35);
        return HeightsOffRoad(f, t, eax);
    }
    Branch(36);
    eax = FixedByte(kTileAnimGrid + g); // 0x4d7733: al over 0x40, so eax is the byte
    if (eax == 0) {                // 0x4d7739, 0x4d773b
        Branch(37);
        return HeightsOffRoad(f, t, eax);
    }
    Branch(38);
    const u32 science = U(core::site::Function<ScienceFn>(kScienceNamesSite)(0)); // 0x4d7741 .. 0x4d7748
    if ((science & 0xffu) == 0) {                                                    // 0x4d774b, 0x4d774d
        Branch(39);
        return ClearHeights(f, science);
    }
    Branch(40);
    u32 d;
    const u16 step = Word(f + kFigureRecRouteStep);                                   // 0x4d7753
    if (static_cast<s16>(step) < static_cast<s16>(Word(f + kFigureRecRouteLength))) { // 0x4d775a, 0x4d7761
        Branch(41);
        d = RouteDirection(f, step); // 0x4d777f .. 0x4d779b
    }
    else {
        Branch(42);
        d = U(SignedByte(f + kFigureRecByte11)); // 0x4d7763
        if (S(d) < 8) {                          // 0x4d776a, 0x4d776d
            Branch(43);
        }
        else {
            Branch(44);
            d = U(SignedByte(f + kFigureRecByte12)); // 0x4d776f
            if (S(d) < 8) {                          // 0x4d7776, 0x4d7779
                Branch(45);
            }
            else {
                Branch(46);
                d = 0; // 0x4d777b
            }
        }
    }
    const u32 g2 = Dword(f + kFigureRecGridOffset);      // 0x4d779d
    const u32 delta = Delta(d);                          // 0x4d77aa
    SetByte(f + kFigureRecByte77, 0x1e);                 // 0x4d77b1
    const u32 next = FixedByte(kTileAnimGrid + delta + g2);   // 0x4d77b8
    const u32 cur = FixedByte(kTileAnimGrid + g);             // 0x4d77c1
    bool bl = false, cl = false, dl = false;
    if (cur - 1u > 0xbu) { // 0x4d77cd .. 0x4d77d1
        Branch(47);
    }
    else {
        Branch(48);
        switch (cur - 1u) { // 0x4d77d3
        case 0:
        case 5:
        case 6:
        case 11:
            Branch(49);
            bl = true; // 0x4d77da
            break;
        case 1:
        case 4:
        case 7:
        case 10:
            Branch(50);
            cl = true; // 0x4d77de
            break;
        default:
            Branch(51);
            dl = true; // 0x4d77e2
            break;
        }
    }
    eax = next - 1u; // 0x4d77e4
    if (eax > 0xbu) { // 0x4d77e7, 0x4d77ea
        Branch(52);
        return S(eax);
    }
    Branch(53);
    bool z; // what the jump at 0x4d7814 tests: bl when coming from 0x4d7812, cl when coming from 0x4d783b
    switch (eax) { // 0x4d77f0
    case 0:
    case 5:
    case 6:
    case 11:
        Branch(54);
        if (!cl) { // 0x4d77f7, 0x4d77f9
            Branch(57);
            return S(eax);
        }
        Branch(58);
        SetByte(f + kFigureRecByte79, 0);    // 0x4d77ff
        SetByte(f + kFigureRecByte78, 0x2c); // 0x4d7806
        return S(eax);
    case 1:
    case 4:
    case 7:
    case 10:
        Branch(55);
        z = !bl; // 0x4d7812
        break;
    default:
        Branch(56);
        if (dl) { // 0x4d7835, 0x4d7837
            Branch(63);
            SetByte(f + kFigureRecByte78, 0x2c); // 0x4d783d
            SetByte(f + kFigureRecByte79, 0x2c); // 0x4d7844
            return S(eax);
        }
        Branch(64);
        z = !cl; // 0x4d7839
        break;
    }
    if (z) { // 0x4d7814
        Branch(59);
        return S(eax);
    }
    Branch(60);
    SetByte(f + kFigureRecByte79, 0x2c); // 0x4d781c
    if (cl) {                            // 0x4d781a, 0x4d7823
        Branch(61);
        return S(eax);
    }
    Branch(62);
    SetByte(f + kFigureRecByte78, 5); // 0x4d7829
    return S(eax);
}

// 0x4d60b0 (figure). The countdown is a signed word; at 0x7fff the increment wraps below 0 (no death on that call).
int __cdecl FigureCorpseCountdown(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4d60b0 .. 0x4d60bc
    const u32 wait = rec + kFigureTable + kFigureRecWait;
    if (static_cast<s16>(Word(wait)) >= 0) { // 0x4d60bf, 0x4d60c7
        Branch(0);
    }
    else {
        Branch(1);
        SetWord(wait, 0); // 0x4d60c9
    }
    IncWord(wait);                           // 0x4d60d2
    if (static_cast<s16>(Word(wait)) < 0x80) { // 0x4d60d9, 0x4d60e2
        Branch(2);
        return S(rec);
    }
    Branch(3);
    SetWord(wait, 0x7f);                                     // 0x4d60e4
    SetByte(rec + kFigureTable + kFigureRecState, 2);      // 0x4d60ed
    return S(rec);
}

// 0x4b17f0 (figure). The company (+0x60, sign-extended) is not checked.
int __cdecl FormationResetAction(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4b17f0 .. 0x4b17fc
    const u32 f = rec + kFigureTable;
    const u8 action = Byte(f + kFigureRecAction);         // 0x4b17ff
    const s32 company = SignedWord(f + kFigureRecFormation); // 0x4b1805
    if (action == 3) {                                      // 0x4b180c, 0x4b180f
        Branch(0);
        return S(rec);
    }
    Branch(1);
    if (action == 6) { // 0x4b1811, 0x4b1814
        Branch(2);
        return S(rec);
    }
    Branch(3);
    if (Byte(FormationRec(U(company)) + kArmyTable + kFormationByte93) != 0) { // 0x4b1816 .. 0x4b1829
        Branch(4);
        return S(rec);
    }
    Branch(5);
    SetByte(f + kFigureRecAction, 3); // 0x4b182b
    return S(rec);
}

// 0x4e17a0 (figure). The kind is compared unsigned: 0xb .. 0xd ask the company (+0x60, sign-extended, not checked),
// 0x39 the figure's word +0x132. Only al is set: the rest of eax is figure * 0x184, or the company on its path.
int __cdecl FigureInActiveFormation(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4e17a0 .. 0x4e17ac
    const u32 f = rec + kFigureTable;
    const u8 kind = Byte(f + kFigureRecType); // 0x4e17af
    if (kind < 0xb) {                         // 0x4e17b5, 0x4e17b8
        Branch(0);
        return S(rec & ~0xffu);
    }
    Branch(1);
    if (kind <= 0xd) { // 0x4e17ba, 0x4e17bd
        Branch(2);
        const u32 company = U(SignedWord(f + kFigureRecFormation)); // 0x4e17d1
        if (static_cast<s16>(Word(FormationRec(company) + kArmyTable + kFormationWord82)) < 0) { // 0x4e17d8 .. 0x4e17e9
            Branch(6);
            return S(company & ~0xffu);
        }
        Branch(7);
        return S((company & ~0xffu) | 1u);
    }
    Branch(3);
    if (kind != 0x39) { // 0x4e17bf, 0x4e17c2
        Branch(4);
        return S(rec & ~0xffu);
    }
    Branch(5);
    if (static_cast<s16>(Word(f + kFigureRecWord132)) < 0) { // 0x4e17c4, 0x4e17cc
        Branch(8);
        return S(rec & ~0xffu);
    }
    Branch(9);
    return S((rec & ~0xffu) | 1u);
}

// 0x4cde80 (). The current figure (0xef57ec) is not checked. Half the full health rounds toward 0.
// Only al is set: the rest of eax is what the original computed last (the figure's number, half the health, and on
// the last two tests the high byte of the tile's x in ah).
int __cdecl CurrentHealthyAtPost()
{
    const u32 current = Dword(kFigureCurrent); // 0x4cde80
    const u32 f = FigureRec(current) + kFigureTable;
    const u8 kind = Byte(f + kFigureRecType); // 0x4cde90
    if (kind < 0x43) {                        // 0x4cde96, 0x4cde98
        Branch(0);
    }
    else {
        Branch(1);
        if (kind <= 0x45) { // 0x4cde9a, 0x4cde9c
            Branch(2);
            return S(current & ~0xffu);
        }
        Branch(3);
    }
    const s32 full = SignedWord(f + kFigureRecHealthFull); // 0x4cde9e
    const s32 half = S(U(full) - U(full >> 31)) >> 1;      // 0x4cdea5 .. 0x4cdeaf
    if (SignedWord(f + kFigureRecHealth) < half) {         // 0x4cdea8, 0x4cdeb1, 0x4cdeb3
        Branch(4);
        return S(U(half) & ~0xffu);
    }
    Branch(5);
    const u16 x = Word(f + kFigureRecTileX); // 0x4cdeb5
    const u32 eax = (U(half) & 0xffff0000u) | x;
    if (x != Word(f + kFigureRecPostX)) { // 0x4cdebc, 0x4cdec3
        Branch(6);
        return S(eax & ~0xffu);
    }
    Branch(7);
    if (Word(f + kFigureRecTileY) != Word(f + kFigureRecPostY)) { // 0x4cdec5 .. 0x4cded3
        Branch(8);
        return S(eax & ~0xffu);
    }
    Branch(9);
    return S((eax & ~0xffu) | 1u);
}

// 0x4cc5a0 (class). Compared unsigned with 18; the set is the exe's table at 0x4cc5c8 (case 1 of the two targets).
// Above 18 only al is cleared: the rest of eax is the argument's.
int __cdecl MovementClassInSet(int value)
{
    const u32 x = U(value); // 0x4cc5a0
    if (x > 0x12u) { // 0x4cc5a4, 0x4cc5a7
        Branch(0);
        return S(x & ~0xffu);
    }
    Branch(1);
    switch (x) { // 0x4cc5a9 .. 0x4cc5b1
    case 2:
    case 6:
    case 7:
    case 8:
    case 10:
    case 12:
    case 13:
    case 17:
        Branch(3);
        return 1; // 0x4cc5b8
    default:
        Branch(2);
        return 0; // 0x4cc5bb
    }
}

// 0x4ad670 (good). The good less 1, compared unsigned with 20, goes through the table at 0x4ad700 (21 targets; good
// 15's is the same block as the range check's, 0x4ad6f9).
int __cdecl CartImageGroup(int good)
{
    const u32 i = U(good) - 1u; // 0x4ad674
    if (i > 0x14u) {            // 0x4ad675, 0x4ad678
        Branch(0);
        return 0x6698; // 0x4ad6f9
    }
    Branch(1);
    switch (i) { // 0x4ad67a
    case 0: Branch(2); return 0x6699;   // 0x4ad69f
    case 1: Branch(3); return 0x669a;   // 0x4ad6a5
    case 2: Branch(4); return 0x669b;   // 0x4ad699
    case 3: Branch(5); return 0x669c;   // 0x4ad693
    case 4: Branch(6); return 0x669d;   // 0x4ad68d
    case 5: Branch(7); return 0x669e;   // 0x4ad687
    case 6: Branch(8); return 0x669f;   // 0x4ad681
    case 7: Branch(9); return 0x6a17;   // 0x4ad6e7
    case 8: Branch(10); return 0x6633;  // 0x4ad6d5
    case 9: Branch(11); return 0x66a0;  // 0x4ad6ab
    case 10: Branch(12); return 0x6634; // 0x4ad6db
    case 11: Branch(13); return 0x66a1; // 0x4ad6b1
    case 12: Branch(14); return 0x66a2; // 0x4ad6b7
    case 13: Branch(15); return 0x66a3; // 0x4ad6bd
    case 14: Branch(16); return 0x6698; // 0x4ad6f9
    case 15: Branch(17); return 0x6a12; // 0x4ad6f3
    case 16: Branch(18); return 0x6a18; // 0x4ad6ed
    case 17: Branch(19); return 0x66a4; // 0x4ad6c3
    case 18: Branch(20); return 0x6635; // 0x4ad6e1
    case 19: Branch(21); return 0x66a5; // 0x4ad6c9
    default: Branch(22); return 0x66a6; // 0x4ad6cf
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// A field of every figure.
constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}

// The figures' +0x4a .. +0x4d (the two words of the position), +0x1d, +0x65, +0x77 and +0x78.
const Region kTickWrites[] = {FigureField(kFigureRecCrossX, 4), FigureField(kFigureRecByte1d, 1),
                              FigureField(kFigureRecByte65, 1), FigureField(kFigureRecByte77, 2)};
// The figures' +0x1d, +0x40, +0x41, +0x65 and +0x77 .. +0x79 (science_names writes nothing).
const Region kHeightWrites[] = {FigureField(kFigureRecByte1d, 1), FigureField(kFigureRecByte40, 2),
                                FigureField(kFigureRecByte65, 1), FigureField(kFigureRecByte77, 3)};
// The figures' +0xe and +0x36.
const Region kCorpseWrites[] = {FigureField(kFigureRecState, 1), FigureField(kFigureRecWait, 2)};
// The figures' +0x38.
const Region kResetWrites[] = {FigureField(kFigureRecAction, 1)};

const Callee kHeightCallees[] = {Twice(kScienceNamesSite)};

} // namespace

const Replaced kFigureAdvanceTick{"figure_advance_tick", 0x4d94f0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                  Cdecl(1), Stateful(&FigureAdvanceTick, kTickWrites), Branches(26)};
const Replaced kFigureTileHeightUpdate{"figure_tile_height_update", 0x4d7580,
                                       {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, Cdecl(1),
                                       Stateful(&FigureTileHeightUpdate, kHeightWrites), Calls(kHeightCallees),
                                       Branches(109)};
const Replaced kFigureCorpseCountdown{"figure_corpse_countdown", 0x4d60b0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                      Cdecl(1), Stateful(&FigureCorpseCountdown, kCorpseWrites), Branches(4)};
const Replaced kFormationResetAction{"formation_reset_action", 0x4b17f0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                     Cdecl(1), Stateful(&FormationResetAction, kResetWrites), Branches(6)};
const Replaced kFigureInActiveFormation{"figure_in_active_formation", 0x4e17a0,
                                        {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, Cdecl(1),
                                        Pure(&FigureInActiveFormation), Branches(10)};
const Replaced kCurrentHealthyAtPost{"current_healthy_at_post", 0x4cde80, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x0c, 0x40},
                                     Cdecl(0), Pure(&CurrentHealthyAtPost), Branches(10)};
const Replaced kMovementClassInSet{"movement_class_in_set", 0x4cc5a0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x12, 0x77},
                                   Cdecl(1), Pure(&MovementClassInSet), Branches(4)};
const Replaced kCartImageGroup{"cart_image_group", 0x4ad670, {0x8b, 0x44, 0x24, 0x04, 0x48, 0x83, 0xf8, 0x14}, Cdecl(1),
                               Pure(&CartImageGroup), Branches(23)};

} // namespace zeus::reimpl
