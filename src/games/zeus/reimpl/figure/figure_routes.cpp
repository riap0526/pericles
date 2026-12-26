// A figure's route and its place on the map, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4d8990, 0x4d8b10,
// 0x4d9750, 0x4e3220, 0x4cc850, 0x4d1ef0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. A number read from a record is used as it is, counted from where the
// table is now. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/figure_routes.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/figure_targets.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;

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
void SetByte(u32 address, u32 v)
{
    *At<volatile u8>(address) = static_cast<u8>(v);
}
void SetWord(u32 address, u32 v)
{
    *At<volatile u16>(address) = static_cast<u16>(v);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
// Tables that do not move, indexed by a number nobody checked.
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedWord(u32 address, u32 v)
{
    *AtFixed<volatile u16>(address) = static_cast<u16>(v);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
constexpr s32 Signed(u16 v)
{
    return static_cast<s16>(v);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return Signed(Word(address));
}
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}
// A signed word divided by 15 as the original does it: the high half of the product with 0x88888889, plus the number,
// shifted right by 3 (arithmetically), plus its own sign bit.
u32 DividedBy15(s32 v)
{
    const u64 product = static_cast<u64>(static_cast<s64>(S(0x88888889u)) * static_cast<s64>(v));
    const u32 high = static_cast<u32>(product >> 32) + U(v);
    const u32 shifted = U(S(high) >> 3);
    return shifted + (shifted >> 31);
}

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using FourFn = int(__cdecl *)(int a, int b, int c, int d);

// The figure's fields.
constexpr u32 kFigNextOnTile = 0x08;  // word: the next figure on its tile
constexpr u32 kFigState = 0x0e;       // byte: 0 not there
constexpr u32 kFigDirection = 0x11;   // byte
constexpr u32 kFigX = 0x14;           // word, signed
constexpr u32 kFigY = 0x16;           // word, signed
constexpr u32 kFigCount = 0x1c;       // byte: one less at each step along a line
constexpr u32 kFigTile = 0x20;        // dword
constexpr u32 kFigToX = 0x24;         // word, signed
constexpr u32 kFigToY = 0x26;         // word, signed
constexpr u32 kFigFromX = 0x2c;       // word
constexpr u32 kFigFromY = 0x2e;       // word
constexpr u32 kFigRoute = 0x3a;       // word, signed: 0 none
constexpr u32 kFigRoutePlace = 0x3c;  // word, signed
constexpr u32 kFigRouteLength = 0x3e; // word, signed
constexpr u32 kFigByte40 = 0x40;      // byte
constexpr u32 kFigCrossX = 0x4a;      // word, signed: fifteenths of a tile
constexpr u32 kFigCrossY = 0x4c;      // word, signed
constexpr u32 kFigLeftX = 0x52;       // word, signed: how far it still has to go
constexpr u32 kFigLeftY = 0x54;       // word, signed
constexpr u32 kFigError = 0x56;       // word, signed
constexpr u32 kFigMajor = 0x58;       // byte: 2 when y is the major direction
constexpr u32 kFigGoalX = 0x14c;      // word
constexpr u32 kFigGoalY = 0x14e;      // word

constexpr u32 kWidthAt = 0xda2f78, kHeightAt = 0xda2f7c; // dwords
constexpr u32 kMapOffset = 0xda2f80;                       // dword added to a tile number
constexpr u32 kRowTile = 0xda24b0;                         // dword a row: the offset of its first tile in the map
constexpr u32 kRowEnd = 0xda2840, kRowStart = 0xda2bd0;    // dword a row: the last (not in it) and first x in the map
constexpr u32 kTileFigures = 0xd0d878;                     // word a tile: the first figure on it

} // namespace

const core::site::Site kFigureTileRemoveSite{"figure_tile_remove", 0x4dca70,
    {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8d}};
const core::site::Site kFigureTileAddSite{"figure_tile_add", 0x4dc860,
    {0xa0, 0xc8, 0xbd, 0x7c, 0x00, 0x83, 0xec, 0x10}};
const core::site::Site kFreeTileNearSite{"free_tile_near", 0x461c20, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04}};

// 0x4d8990. Marks: 0, 1 no route (0x4d89ae); 2, 3 the route's owner is another (0x4d89bf).
int __cdecl FigureRouteRemove(int figure)
{
    const u32 f = FigureAt(U(figure));
    const s32 route = SignedWord(f + kFigRoute); // 0x4d89a3
    if (route <= 0) {                            // 0x4d89ae
        Branch(0);
        return figure;
    }
    Branch(1);
    const u32 owner = kRouteOwnerTable + U(route) * kRouteOwnerTable.size;
    if (SignedWord(owner) != figure) { // 0x4d89bf
        Branch(2);
    }
    else {
        Branch(3);
        SetWord(owner, 0); // 0x4d89c1
    }
    SetWord(f + kFigRoute, 0); // 0x4d89cb
    return figure;
}

// 0x4d8b10. With steps left eax is the route times 125 (the step goes through dl). Marks: 0, 1 a route (0x4d8b2a); 2,
// 3 at its destination (0x4d8b5c); 4, 5 steps left on the route (0x4d8b75).
int __cdecl FigureRouteNextDirection(int figure)
{
    const u32 f = FigureAt(U(figure));
    const s32 route = SignedWord(f + kFigRoute); // 0x4d8b20
    if (route <= 0) {                            // 0x4d8b2a
        Branch(1);
        const s32 toY = SignedWord(f + kFigToY); // 0x4d8b2c
        const s32 toX = SignedWord(f + kFigToX);
        const s32 y = SignedWord(f + kFigY);
        const s32 x = SignedWord(f + kFigX);
        const int answer = core::reimpl::Function<FourFn>(kCalcGeneralDirection)(x, y, toX, toY); // 0x4d8b4c
        SetByte(f + kFigDirection, U(answer));                                                    // 0x4d8b56
        if ((U(answer) & 0xffu) == 8) {                                                           // 0x4d8b5c
            Branch(2);
            return answer;
        }
        Branch(3);
        SetByte(f + kFigDirection, 0x0a); // 0x4d8b5e
        return answer;
    }
    Branch(0);
    const s32 place = SignedWord(f + kFigRoutePlace);  // 0x4d8b67
    if (place < SignedWord(f + kFigRouteLength)) {     // 0x4d8b75
        Branch(4);
        const u32 step = Byte(kRouteTable + U(route) * kRouteTable.size + U(place)); // 0x4d8b9a
        SetByte(f + kFigDirection, step);                                            // 0x4d8ba1
        return S(U(route) * 125u);
    }
    Branch(5);
    const int answer = core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4d8b7a
    SetByte(f + kFigDirection, 8);                                                   // 0x4d8b82
    return answer;
}

// 0x4d9750. Each step moves along the line's longer side, and when the error is not below 0 one along the other too.
// Marks: 0, 1 no steps (0x4d976e); 2, 3 +0x1c is 0 (0x4d9787); 4, 5 nothing left to go (0x4d97ac); 6, 7 x is the longer
// side (0x4d97c0); 8, 9 the error below 0 with y the longer side (0x4d97d2) and 10, 11 with x (0x4d97f3); 12, 13 more
// steps (0x4d9808); 14, 15 x inside the map (0x4d9873); 16, 17 y (0x4d988b).
int __cdecl CrossCountryMove(int figure, int steps)
{
    const OneFn delta = core::reimpl::Function<OneFn>(kCrossCountryDelta);
    const OneFn stepY = core::reimpl::Function<OneFn>(kCrossCountryAdvanceY);
    const OneFn stepX = core::reimpl::Function<OneFn>(kCrossCountryAdvanceX);
    int arrived = 0;
    core::site::Function<OneFn>(kFigureTileRemoveSite)(figure); // 0x4d9760
    const u32 f = FigureAt(U(figure));
    if (steps <= 0) { // 0x4d976e
        Branch(0);
    }
    else {
        Branch(1);
        for (s32 step = 0;;) {
            const u8 count = Byte(f + kFigCount); // 0x4d977f
            if (count == 0) {                     // 0x4d9787
                Branch(2);
                SetByte(f + kFigCount, 0); // 0x4d9793
            }
            else {
                Branch(3);
                SetByte(f + kFigCount, count - 1u); // 0x4d978b
            }
            const s32 leftY = SignedWord(f + kFigLeftY); // 0x4d979a
            if (leftY + SignedWord(f + kFigLeftX) <= 0) { // 0x4d97ac
                Branch(4);
                arrived = 1; // 0x4d9810
                break;
            }
            Branch(5);
            delta(figure);                      // 0x4d97af
            if (Byte(f + kFigMajor) != 2) {     // 0x4d97c0
                Branch(6);
                stepX(figure);                             // 0x4d97e3
                if (SignedWord(f + kFigError) < 0) {       // 0x4d97f3
                    Branch(10);
                }
                else {
                    Branch(11);
                    SetWord(f + kFigLeftY, Word(f + kFigLeftY) - 1u); // 0x4d97f5
                    stepY(figure);                                    // 0x4d97fd
                }
            }
            else {
                Branch(7);
                stepY(figure);                             // 0x4d97c2
                if (SignedWord(f + kFigError) < 0) {       // 0x4d97d2
                    Branch(8);
                }
                else {
                    Branch(9);
                    SetWord(f + kFigLeftX, Word(f + kFigLeftX) - 1u); // 0x4d97d4
                    stepX(figure);                                    // 0x4d97dc
                }
            }
            ++step;
            if (step < steps) { // 0x4d9808
                Branch(12);
                continue;
            }
            Branch(13);
            break;
        }
    }
    SetWord(f + kFigX, DividedBy15(SignedWord(f + kFigCrossX))); // 0x4d9828 .. 0x4d9842
    const u32 tileY = DividedBy15(SignedWord(f + kFigCrossY));   // 0x4d9849 .. 0x4d985c
    const u32 width = Dword(kWidthAt);                          // 0x4d985e
    SetWord(f + kFigY, tileY);                                   // 0x4d9863
    if (SignedWord(f + kFigX) < S(width)) {                      // 0x4d9873
        Branch(14);
    }
    else {
        Branch(15);
        SetWord(f + kFigX, width - 1u); // 0x4d9876
    }
    const s32 y = SignedWord(f + kFigY);  // 0x4d987d
    const u32 height = Dword(kHeightAt); // 0x4d9884
    if (y < S(height)) {                  // 0x4d988b
        Branch(16);
    }
    else {
        Branch(17);
        SetWord(f + kFigY, height - 1u); // 0x4d988e
    }
    const u32 row = U(SignedWord(f + kFigY));                                 // 0x4d9895
    const u32 offset = Dword(kMapOffset);                                     // 0x4d989c
    SetDword(f + kFigTile, offset + U(SignedWord(f + kFigX)) + row * 228u);   // 0x4d98b8
    SetByte(f + kFigByte40, 0);                                               // 0x4d98be
    core::site::Function<OneFn>(kFigureTileAddSite)(figure);                  // 0x4d98c5
    return arrived;
}

// 0x4e3220. No jump. eax is what the last callee leaves.
int __cdecl FigurePlaceAt(int figure, int x, int y)
{
    core::site::Function<OneFn>(kFigureTileRemoveSite)(figure); // 0x4e3227
    const u32 f = FigureAt(U(figure));
    const u32 offset = Dword(kMapOffset); // 0x4e3239
    SetWord(f + kFigX, U(x));             // 0x4e3243
    SetWord(f + kFigY, U(y));             // 0x4e324e
    const u32 row = U(Signed(static_cast<u16>(y)));
    SetDword(f + kFigTile, offset + U(SignedWord(f + kFigX)) + row * 228u); // 0x4e325e, 0x4e326d
    return core::site::Function<OneFn>(kFigureTileAddSite)(figure);         // 0x4e3273
}

// 0x4cc850. The three numbers of a row are read before they are compared; the word of a figure replaces the low half of
// eax alone. Marks: 0, 1 no rows (0x4cc85c); 2, 3 nothing of the row in the map (0x4cc876); 4, 5 nobody on the tile
// (0x4cc888); 6, 7 the figure is there (0x4cc89d); 8, 9 more tiles (0x4cc8ad); 10, 11 more rows (0x4cc8b2).
int __cdecl TileHeadsDropDead()
{
    const s32 rows = S(Dword(kHeightAt)); // 0x4cc851
    if (rows <= 0) {                       // 0x4cc85c
        Branch(0);
        return S(core::reimpl::EntryRegisters().eax);
    }
    Branch(1);
    u32 eax = 0;
    for (s32 row = 0;;) {
        const u32 start = FixedDword(U(row) * 4u + kRowStart); // 0x4cc85f
        eax = FixedDword(U(row) * 4u + kRowEnd);
        const u32 tile = FixedDword(U(row) * 4u + kRowTile);
        if (S(start) >= S(eax)) { // 0x4cc876
            Branch(2);
        }
        else {
            Branch(3);
            eax -= start; // 0x4cc878
            u32 head = tile * 2u + kTileFigures;
            for (u32 left = eax;;) {
                const s32 figure = Signed(FixedWord(head)); // 0x4cc883
                if (figure == 0) {                          // 0x4cc888
                    Branch(4);
                }
                else {
                    Branch(5);
                    eax = U(figure) * kFigureTable.size; // 0x4cc88a .. 0x4cc892
                    const u32 f = FigureAt(U(figure));
                    if (Byte(f + kFigState) != 0) { // 0x4cc89d
                        Branch(6);
                    }
                    else {
                        Branch(7);
                        const u16 next = Word(f + kFigNextOnTile); // 0x4cc89f
                        eax = (eax & 0xffff0000u) | next;
                        SetFixedWord(head, next); // 0x4cc8a6
                    }
                }
                head += 2;
                if (--left != 0) { // 0x4cc8ad
                    Branch(8);
                    continue;
                }
                Branch(9);
                break;
            }
        }
        ++row;
        if (row < rows) { // 0x4cc8b2
            Branch(10);
            continue;
        }
        Branch(11);
        return S(eax);
    }
}

// 0x4d1ef0. No jump. The tile found goes into the original's own argument slots, whose addresses the callee gets; the
// two words of the destination are read back for the goal.
int __cdecl FigureDestNearTile(int figure, int x, int y)
{
    volatile u32 slotX = U(x), slotY = U(y);
    const u32 atX = static_cast<u32>(reinterpret_cast<std::uintptr_t>(&slotX)) - core::site::g_imageShift;
    const u32 atY = static_cast<u32>(reinterpret_cast<std::uintptr_t>(&slotY)) - core::site::g_imageShift;
    core::site::Function<TwoFn>(kFreeTileNearSite)(S(atX), S(atY)); // 0x4d1efa
    const u32 f = FigureAt(U(figure));
    SetWord(f + kFigFromX, Word(f + kFigX));  // 0x4d1f18
    SetWord(f + kFigFromY, Word(f + kFigY));  // 0x4d1f26
    SetWord(f + kFigToX, slotX);              // 0x4d1f32
    SetWord(f + kFigToY, slotY);              // 0x4d1f3e
    SetWord(f + kFigGoalX, Word(f + kFigToX)); // 0x4d1f4c
    SetWord(f + kFigGoalY, Word(f + kFigToY)); // 0x4d1f5a
    return core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4d1f61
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

// Memory of the game: every record of a table, at the game's own address and count (core/reimpl maps them).
constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}
constexpr Region kRouteOwners{kRouteOwnerTable.address, 2, kRouteOwnerTable.size, kRouteOwnerTable.count};
// The first figure of every tile: 228 rows of 228.
constexpr Region kTileFigureGrid{kTileFigures, 228 * 228 * 2};

const Region kRemoveWrites[] = {FigureField(kFigRoute, 2), kRouteOwners};
const Region kDirectionWrites[] = {FigureField(kFigDirection, 1), FigureField(kFigRoute, 2), kRouteOwners};
// Its own +0x14 .. +0x17, +0x1c, +0x20, +0x40, +0x52 .. +0x55; the steps' +0x4a .. +0x4d and +0x52 .. +0x57; what
// 0x4dca70 and 0x4dc860 write: +8, +0xe and the tiles' first figures.
const Region kMoveWrites[] = {FigureField(kFigNextOnTile, 2), FigureField(kFigState, 1),  FigureField(kFigX, 4),
                              FigureField(kFigCount, 1),      FigureField(kFigTile, 4),   FigureField(kFigByte40, 1),
                              FigureField(kFigCrossX, 4),     FigureField(kFigLeftX, 6),  kTileFigureGrid};
const Region kPlaceWrites[] = {FigureField(kFigNextOnTile, 2), FigureField(kFigState, 1), FigureField(kFigX, 4),
                               FigureField(kFigTile, 4), kTileFigureGrid};
const Region kHeadsWrites[] = {kTileFigureGrid};
const Region kDestWrites[] = {FigureField(kFigToX, 4), FigureField(kFigFromX, 4), FigureField(kFigRoute, 2),
                              FigureField(kFigGoalX, 4), kRouteOwners};

const Callee kDirectionCallees[] = {Ours(kCalcGeneralDirection), Ours(kFigureRouteRemove)};
const Callee kMoveCallees[] = {Twice(kFigureTileRemoveSite), Ours(kCrossCountryDelta), Ours(kCrossCountryAdvanceY),
                               Ours(kCrossCountryAdvanceX), Twice(kFigureTileAddSite)};
const Callee kPlaceCallees[] = {Twice(kFigureTileRemoveSite), Twice(kFigureTileAddSite)};
const Callee kDestCallees[] = {Twice(kFreeTileNearSite), Ours(kFigureRouteRemove)};

} // namespace

// One argument is read; the callers push two and take both off again.
const Replaced kFigureRouteRemove{"route_remove", 0x4d8990, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                  Cdecl(1), Stateful(&FigureRouteRemove, kRemoveWrites), Branches(4)};
const Replaced kFigureRouteNextDirection{"route_next_dir", 0x4d8b10, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x34, 0x40},
                                         Cdecl(1), Stateful(&FigureRouteNextDirection, kDirectionWrites),
                                         Calls(kDirectionCallees), Branches(6)};
const Replaced kCrossCountryMove{"cross_move", 0x4d9750, {0x51, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24}, Cdecl(2),
                                 Stateful(&CrossCountryMove, kMoveWrites), Calls(kMoveCallees), Branches(18)};
const Replaced kFigurePlaceAt{"place_at", 0x4e3220, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x56, 0xe8}, Cdecl(3),
                              Stateful(&FigurePlaceAt, kPlaceWrites), Calls(kPlaceCallees), Branches(0)};
const Replaced kTileHeadsDropDead{"tile_heads", 0x4cc850, {0x53, 0x8b, 0x1d, 0x7c, 0x2f, 0xda, 0x00, 0x56},
                                  Cdecl(0), Stateful(&TileHeadsDropDead, kHeadsWrites), Branches(12)};
const Replaced kFigureDestNearTile{"dest_near_tile", 0x4d1ef0, {0x8d, 0x44, 0x24, 0x0c, 0x8d, 0x4c, 0x24, 0x08},
                                   Cdecl(3), Stateful(&FigureDestNearTile, kDestWrites), Calls(kDestCallees),
                                   Branches(0)};

} // namespace zeus::reimpl
