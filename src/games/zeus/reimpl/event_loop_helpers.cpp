// Small helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that the
// event loop reaches, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A loop whose count is fixed and
// whose test is at its bottom has no marks of its own for "not entered" and "entered": the original has no jump that
// skips it (both sides of its bottom test are marked).
//
// Every game variable is reached through At, with the game's addresses, and the original's arithmetic on record
// numbers is kept in 32 bits. The storage records do not move: they are read where they always are, whatever the
// record number (core/hook/site.h AtFixed). A record of the buildings or the figures is counted from where its table is now
// (games/zeus/limit_tables.h: the tables can move and get more records, core/hook/relocate.h), as the original's
// rewritten code counts it, whatever the number. Each write has the
// original's width and order. eax is returned as the original leaves it, all 32 bits; ecx, edx and the flags are not
// reproduced. The functions of the game that are still the original's, and those of ours, are called through their
// addresses.
#include "games/zeus/reimpl/event_loop_helpers.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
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
// The original's division by a constant: the high half of the product with the magic number, shifted right
// (arithmetically), plus its own sign bit.
s32 MagicDivide(s32 dividend, s32 magic, int shift)
{
    const s32 high = MulHigh(magic, dividend) >> shift;
    return S(U(high) + (U(high) >> 31));
}
constexpr s32 kMagic100 = 0x51eb851f; // with a shift of 5: / 100
constexpr s32 kMagic10 = 0x66666667;  // with a shift of 2: / 10
constexpr s32 kMagic12 = 0x2aaaaaab;  // with a shift of 1: / 12
// A signed division in 32 bits, as the original's: 0x80000000 divided by -1 faults there, and here too.
s32 Remainder(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division (no folding of the overflowing case)
    return dividend % d;
}

// building * 0x118 as the original computes it, in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 0x118u;
}
// figure * 0x184 (* 3, << 5, + itself, * 4), in 32 bits.
constexpr u32 FigureRec(u32 figure)
{
    return figure * 97u * 4u;
}

// The map.
constexpr DWORD kCurrentTile = 0xda2418;   // dword: the tile the neighbour functions look around
constexpr DWORD kNeighborAnswers = 0xda2470; // eight dwords: north, north-east, east, south-east, south, south-west, west, north-west
constexpr DWORD kTerrain = 0xcce128;       // dword a tile: the terrain's bits
constexpr DWORD kDesirability = 0xc9b4e8;  // byte a tile, signed
constexpr DWORD kMapFirst = 0xda2f80;      // dword: the grid offset of the map's first tile
constexpr DWORD kMapEdgeA = 0xda2f90;      // five dwords the map's diamond is tested against
constexpr DWORD kMapEdgeB = 0xda2f98;
constexpr DWORD kMapEdgeC = 0xda2f9c;
constexpr DWORD kMapEdgeX = 0xda2fa0;
constexpr DWORD kMapEdgeY = 0xda2fa4;
constexpr DWORD kFootprints = 0x5f1680;    // 24 tile offsets a size (0 ends the list)
constexpr DWORD kFootprintXY = 0x5f1b38;   // a dword pair (x, y) for each of them
constexpr DWORD kFoundX = 0xf13944;        // the tile found (kWalkX, kWalkY in figure_services.h)
constexpr DWORD kFoundY = 0xf13940;
// The eight neighbours: their offsets in the terrain's grid, as the addresses the original reads (the tile * 4 added).
constexpr DWORD kTerrainN = 0xccdd98;  // -228
constexpr DWORD kTerrainNE = 0xccdd9c; // -227
constexpr DWORD kTerrainE = 0xcce12c;  // +1
constexpr DWORD kTerrainSE = 0xcce4bc; // +229
constexpr DWORD kTerrainS = 0xcce4b8;  // +228
constexpr DWORD kTerrainSW = 0xcce4b4; // +227
constexpr DWORD kTerrainW = 0xcce124;  // -1
constexpr DWORD kTerrainNW = 0xccdd94; // -229
// The building grid (kBuildingGrid, a word a tile) at the north, east, south and west neighbours.
constexpr DWORD kGridN = 0xd26cd0;
constexpr DWORD kGridE = 0xd26e9a;
constexpr DWORD kGridS = 0xd27060;
constexpr DWORD kGridW = 0xd26e96;

// The buildings' fields, from a record's start (the building table's start is taken where they are used, so that it
// is where the table is now). The pool is a word at kBuildingStock56, and a word a good after it.
constexpr DWORD kTypeOffset = 0x10;          // word
constexpr DWORD kOffset12 = 0x12;            // word (the tax estimate walks from here: +5 is 0xd before it, the
                                             // people +0x1c is 0xa after it, +0x4e is 0x3c after it)
constexpr DWORD kStorageRecordOffset = 0xd1; // byte
constexpr DWORD kSettings = 0x921502;    // byte: a storage record's setting of a good (good + record * 0x10c)
constexpr DWORD kWanted = 0x92152c;      // word: a storage record's limit of a good
constexpr DWORD kCityStock = 0xfeb088;   // dword a good

// The figures' fields: figure * 0x184 plus these, from the figure table's start (taken where they are used).
constexpr DWORD kFigureTypeOffset = 0x0a;    // byte
constexpr DWORD kFigureHeroOffset = 0x0b;    // byte
constexpr DWORD kFigureByte6Offset = 0x0e;   // byte
constexpr DWORD kFigureStateOffset = 0x38;   // byte
constexpr DWORD kFigureRecordOffset = 0x60;  // word
constexpr DWORD kFigureCycleOffset = 0x70;   // word
constexpr DWORD kFigureScratchOffset = 0x7f; // byte
constexpr DWORD kFigureTargetOffset = 0x82;  // word
constexpr DWORD kFigureFlagsOffset = 0x10c;  // dword
constexpr DWORD kRecordFlagOffset = 0x93; // byte: the flag of a company record (kArmyTable, 0x9c bytes)
constexpr DWORD kCycleDivisor = 0xf27f34; // dword every 8 bytes, by kind
constexpr DWORD kCycleCounter = 0xef5800; // dword by kind
constexpr DWORD kScratchNext = 0x8f9858;  // dword
constexpr DWORD kScratch = 0x8f9860;      // 100 records of 0x58 bytes
constexpr DWORD kHeroes = 0xf0e4e8;       // 0x1c bytes a hero: + 0 the figure
constexpr DWORD kCities = 0x8fbac0;       // 22 records of 0x23c bytes: + 0 in use, + 4 a key

// The city's numbers.
constexpr DWORD kTaxLow = 0xfe96ac;
constexpr DWORD kTaxHigh = 0xfe96b4;
constexpr DWORD kTaxBase = 0xfe96a4;
constexpr DWORD kTaxYear = 0xfeb03c;
constexpr DWORD kIncomeA = 0xfe9694;
constexpr DWORD kIncomeB = 0xfe9698;
constexpr DWORD kTaxRate = 0xfe6a60;
constexpr DWORD kDifficulty = 0xf2a988;
constexpr DWORD kDifficultyTable = 0x5f7f1c;
constexpr DWORD kMonth = 0x91ec08;
constexpr DWORD kYearA = 0xfe9660;
constexpr DWORD kYearB = 0xfe964c;
constexpr DWORD kYearSoFar = 0xfe966c;
constexpr DWORD kYearCopy = 0xfe9670;
constexpr DWORD kYearEstimate = 0xfeb0f0;
constexpr DWORD kIncomeTotal = 0xfe9708;
constexpr DWORD kExpenseTotal = 0xfe9710;
constexpr DWORD kDifferenceA = 0xfe9714;
constexpr DWORD kNet = 0xfe9718;
constexpr DWORD kNetRunning = 0xfe9720;
constexpr DWORD kCapSource = 0xfeaf90;
constexpr DWORD kCapped = 0xfeae68;
constexpr DWORD kPopulation = 0xfe6a7c;
// The ratings: seven records of 0x38 bytes.
constexpr DWORD kRatings = 0x5f00f0;        // the lowest's loop starts here (its thresholds)
constexpr DWORD kRatingsEnd = 0x5f0278;
constexpr DWORD kRatingsB = 0x5f00d4;       // the other loop starts here (its values)
constexpr DWORD kRatingsBEnd = 0x5f025c;
constexpr DWORD kRatingValues = 0x91ea70;   // dword by index
constexpr DWORD kRatingLowestValue = 0x5f00c8;
constexpr DWORD kRatingLowestIndex = 0x7818a8;
constexpr DWORD kRatingBelowCount = 0x7818a4;
constexpr DWORD kCounterA = 0x666808;
constexpr DWORD kCounterB = 0x66680c;

using ValueFn = int(__cdecl *)(int level, int column);
using MaskFn = int(__cdecl *)(int mask);
using VoidFn = int(__cdecl *)();

} // namespace

// 0x4a1ff0. No jumps: each answer is 1 when the terrain has any bit of the mask, else 0.
int __cdecl TileNeighborsHaveFlags(int mask)
{
    const u32 tile4 = Dword(kCurrentTile) * 4u; // 0x4a1ff0
    const u32 m = U(mask);
    SetDword(kNeighborAnswers, (FixedDword(tile4 + kTerrainN) & m) != 0 ? 1u : 0u);        // 0x4a2008
    SetDword(kNeighborAnswers + 4, (FixedDword(tile4 + kTerrainNE) & m) != 0 ? 1u : 0u);   // 0x4a201d
    SetDword(kNeighborAnswers + 8, (FixedDword(tile4 + kTerrainE) & m) != 0 ? 1u : 0u);    // 0x4a2032
    SetDword(kNeighborAnswers + 0xc, (FixedDword(tile4 + kTerrainSE) & m) != 0 ? 1u : 0u); // 0x4a2047
    SetDword(kNeighborAnswers + 0x10, (FixedDword(tile4 + kTerrainS) & m) != 0 ? 1u : 0u); // 0x4a205c
    SetDword(kNeighborAnswers + 0x14, (FixedDword(tile4 + kTerrainSW) & m) != 0 ? 1u : 0u); // 0x4a2071
    const u32 w = (FixedDword(tile4 + kTerrainW) & m) != 0 ? 1u : 0u;  // 0x4a2077, 0x4a2085
    const u32 nw = (FixedDword(tile4 + kTerrainNW) & m) != 0 ? 1u : 0u; // 0x4a207e, 0x4a208b
    SetDword(kNeighborAnswers + 0x18, w);  // 0x4a2093
    SetDword(kNeighborAnswers + 0x1c, nw); // 0x4a209b
    return S(nw);
}

// 0x4a20b0. No jumps: each answer is 1 or 0.
int __cdecl TileNeighborsMatchFlags(int mask, int value)
{
    const u32 tile4 = Dword(kCurrentTile) * 4u; // 0x4a20b0
    const u32 m = U(mask);
    const u32 v = U(value);
    // Each tile's terrain is read before the answer of the tile before it is written (and the west and north-west
    // ones before the south-west answer), as the original interleaves them: a tile far off the map whose terrain
    // lies on an answer reads it as the original does.
    u32 terrain = FixedDword(tile4 + kTerrainN);  // 0x4a20bb
    u32 next = FixedDword(tile4 + kTerrainNE);    // 0x4a20cc
    SetDword(kNeighborAnswers, (terrain & m) == v ? 1u : 0u); // 0x4a20d6
    terrain = next;
    next = FixedDword(tile4 + kTerrainE);         // 0x4a20e2
    SetDword(kNeighborAnswers + 4, (terrain & m) == v ? 1u : 0u); // 0x4a20ec
    terrain = next;
    next = FixedDword(tile4 + kTerrainSE);        // 0x4a20f8
    SetDword(kNeighborAnswers + 8, (terrain & m) == v ? 1u : 0u); // 0x4a2102
    terrain = next;
    next = FixedDword(tile4 + kTerrainS);         // 0x4a210e
    SetDword(kNeighborAnswers + 0xc, (terrain & m) == v ? 1u : 0u); // 0x4a2118
    terrain = next;
    next = FixedDword(tile4 + kTerrainSW);        // 0x4a2124
    SetDword(kNeighborAnswers + 0x10, (terrain & m) == v ? 1u : 0u); // 0x4a212e
    const u32 west = FixedDword(tile4 + kTerrainW);                       // 0x4a213a
    const u32 eax = FixedDword(tile4 + kTerrainNW) & m;                   // 0x4a2141, 0x4a215a
    SetDword(kNeighborAnswers + 0x14, (next & m) == v ? 1u : 0u);    // 0x4a214b
    SetDword(kNeighborAnswers + 0x18, (west & m) == v ? 1u : 0u);    // 0x4a2160
    SetDword(kNeighborAnswers + 0x1c, eax == v ? 1u : 0u);           // 0x4a216a
    return S(eax);
}

// 0x4a3570. eax is the current tile, or the record offset of the west neighbour's building once its terrain bit is
// set (0x4a3643 .. 0x4a364f).
int __cdecl TileNeighborsMarkBuilding83()
{
    const u32 tile = Dword(kCurrentTile); // 0x4a3570
    u32 eax = tile;
    // North: the building's +0x12 must be 1.
    if ((FixedDword(tile * 4u + kTerrainN) & 0x8000u) == 0) { // 0x4a3590
        Branch(0);
    }
    else {
        Branch(1);
        const u32 rec = Rec(U(FixedSignedWord(tile * 2u + kGridN))); // 0x4a3592 .. 0x4a35a6
        if (Word(rec + kBuildingTable + kTypeOffset) != 0x83) {                         // 0x4a35b0
            Branch(2);
        }
        else {
            Branch(3);
            if (Word(rec + kBuildingTable + kOffset12) != 1) { // 0x4a35b9
                Branch(4);
            }
            else {
                Branch(5);
                SetDword(kNeighborAnswers, 1); // 0x4a35bb
            }
        }
    }
    // East: +0x12 must be 2.
    if ((FixedDword(tile * 4u + kTerrainE) & 0x8000u) == 0) { // 0x4a35c8
        Branch(6);
    }
    else {
        Branch(7);
        const u32 rec = Rec(U(FixedSignedWord(tile * 2u + kGridE))); // 0x4a35ca .. 0x4a35de
        if (Word(rec + kBuildingTable + kTypeOffset) != 0x83) {                         // 0x4a35e8
            Branch(8);
        }
        else {
            Branch(9);
            if (Word(rec + kBuildingTable + kOffset12) != 2) { // 0x4a35f2
                Branch(10);
            }
            else {
                Branch(11);
                SetDword(kNeighborAnswers + 8, 1); // 0x4a35f4
            }
        }
    }
    // South: 1.
    if ((FixedDword(tile * 4u + kTerrainS) & 0x8000u) == 0) { // 0x4a3601
        Branch(12);
    }
    else {
        Branch(13);
        const u32 rec = Rec(U(FixedSignedWord(tile * 2u + kGridS))); // 0x4a3603 .. 0x4a3617
        if (Word(rec + kBuildingTable + kTypeOffset) != 0x83) {                         // 0x4a3621
            Branch(14);
        }
        else {
            Branch(15);
            if (Word(rec + kBuildingTable + kOffset12) != 1) { // 0x4a362a
                Branch(16);
            }
            else {
                Branch(17);
                SetDword(kNeighborAnswers + 0x10, 1); // 0x4a362c
            }
        }
    }
    // West: 2.
    if ((FixedDword(tile * 4u + kTerrainW) & 0x8000u) == 0) { // 0x4a3639
        Branch(18);
    }
    else {
        Branch(19);
        eax = Rec(U(FixedSignedWord(tile * 2u + kGridW))); // 0x4a363b .. 0x4a364f
        if (Word(eax + kBuildingTable + kTypeOffset) != 0x83) {              // 0x4a3659
            Branch(20);
        }
        else {
            Branch(21);
            if (Word(eax + kBuildingTable + kOffset12) != 2) { // 0x4a3663
                Branch(22);
            }
            else {
                Branch(23);
                SetDword(kNeighborAnswers + 0x18, 1); // 0x4a3665
            }
        }
    }
    return S(eax);
}

// 0x4a6ca0. Eight answers, a fixed count tested at the bottom.
int __cdecl TileNeighborsCount()
{
    u32 count = 0;
    u32 at = kNeighborAnswers; // 0x4a6ca2
    for (;;) {
        if (Dword(at) == 0) { // 0x4a6caa
            Branch(0);
        }
        else {
            Branch(1);
            ++count; // 0x4a6cac
        }
        at += 4;
        if (at < kNeighborAnswers + 0x20) { // 0x4a6cb6
            Branch(2);
            continue;
        }
        Branch(3);
        break;
    }
    return S(count);
}

// 0x4a3fd0.
int __cdecl FootprintTileWithFlaggedNeighbors(int x, int y, int size)
{
    const MaskFn haveFlags = core::reimpl::Function<MaskFn>(kTileNeighborsHaveFlags);
    const VoidFn count = core::reimpl::Function<VoidFn>(kTileNeighborsCount);
    const u32 first = Dword(kMapFirst) + U(y) * 228u + U(x); // 0x4a3fd6 .. 0x4a3ffc
    u32 list = U(size) * 96u + kFootprints;                  // 0x4a3fe6 .. 0x4a3ffe
    u32 i = 0;
    for (;;) {
        const u32 offset = FixedDword(list); // 0x4a4004
        if (offset == 0) {              // 0x4a4008
            Branch(0);
            return 0; // 0x4a403f
        }
        Branch(1);
        const u32 tile = offset + first;         // 0x4a400a
        const u32 terrain = FixedDword(tile * 4u + kTerrain); // 0x4a400c
        if ((terrain & 4u) == 0) { // 0x4a4016
            Branch(2);
        }
        else {
            Branch(3);
            if ((terrain & 8u) != 0) { // 0x4a401b
                Branch(4);
            }
            else {
                Branch(5);
                SetDword(kCurrentTile, tile); // 0x4a401f
                haveFlags(4);                 // 0x4a4024
                if (count() >= 8) {           // 0x4a402c, 0x4a4034 (signed)
                    Branch(6);
                    const u32 at = (U(size) * 24u + i) * 8u; // 0x4a4046 .. 0x4a4056
                    const u32 fx = FixedDword(at + kFootprintXY) + U(x);     // 0x4a4059, 0x4a405f
                    const u32 fy = FixedDword(at + kFootprintXY + 4) + U(y); // 0x4a4061, 0x4a4067
                    SetDword(kFoundX, fx); // 0x4a406a
                    SetDword(kFoundY, fy); // 0x4a4070
                    return 1;
                }
                Branch(7);
            }
        }
        ++i;       // 0x4a4036
        list += 4; // 0x4a4037
        if (S(i) < 0x18) { // 0x4a403d
            Branch(8);
            continue;
        }
        Branch(9);
        return 0;
    }
}

// 0x496010. Only al is set by the comparison; the rest of eax is the sum or difference computed for it.
int __cdecl MapPointInside(int x, int y)
{
    const s32 edgeX = S(Dword(kMapEdgeX)); // 0x496014
    if (x > edgeX) { // 0x49601d
        Branch(0);
        const s32 edgeY = S(Dword(kMapEdgeY)); // 0x496053
        const s32 b = S(Dword(kMapEdgeB));     // 0x496059
        if (y > edgeY) { // 0x496061
            Branch(2);
            const u32 sum = U(x) + U(y);                   // 0x496072
            const s32 limit = S(U(b) + U(edgeY) + 1u);     // 0x49606e
            return S(WithAl(sum, S(sum) <= limit ? 1u : 0u)); // 0x496077
        }
        Branch(3);
        const s32 limit = S(U(b) - U(edgeY));      // 0x496063
        const u32 diff = U(x) - U(y);              // 0x496065
        return S(WithAl(diff, S(diff) <= limit ? 1u : 0u)); // 0x49606a
    }
    Branch(1);
    const s32 edgeY = S(Dword(kMapEdgeY)); // 0x496023
    if (y > edgeY) { // 0x49602b
        Branch(4);
        const s32 limit = S(U(edgeX) - Dword(kMapEdgeC)); // 0x49603e, 0x496046
        const u32 diff = U(x) - U(y);                     // 0x496044
        return S(WithAl(diff, S(diff) >= limit ? 1u : 0u)); // 0x49604b
    }
    Branch(5);
    const s32 limit = S(Dword(kMapEdgeA) + U(edgeY)); // 0x49602d, 0x496035
    const u32 sum = U(x) + U(y);                      // 0x496033
    return S(WithAl(sum, S(sum) >= limit ? 1u : 0u)); // 0x49603a
}

// 0x4a0450. The byte replaces al alone, but every path then sets the whole eax.
int __cdecl DesirabilityClass(int tile)
{
    const s8 d = static_cast<s8>(FixedByte(U(tile) + kDesirability)); // 0x4a0454
    if (d < 0) { // 0x4a045c
        Branch(0);
        return 0;
    }
    Branch(1);
    if (d < 0x10) { // 0x4a0463
        Branch(2);
        return 1;
    }
    Branch(3);
    return d >= 0x1e ? 3 : 2; // 0x4a046d .. 0x4a0472
}

// 0x48b680.
int __cdecl StorageTakeFromPool(int building, int good, int unused, int amount)
{
    static_cast<void>(unused); // [esp + 0x1c] after the four pushes is never read; the amount is [esp + 0x20]
    const u32 rec = Rec(U(building));          // 0x48b687 .. 0x48b696
    const u32 record = Byte(rec + kBuildingTable + kStorageRecordOffset); // 0x48b69b
    if (building <= 0) { // 0x48b6a1
        Branch(0);
        return 1;
    }
    Branch(1);
    if (Word(rec + kBuildingTable + kTypeOffset) != 0x39) { // 0x48b6b5
        Branch(2);
        return 0;
    }
    Branch(3);
    if (good <= 0) { // 0x48b6c4
        Branch(4);
        return 0;
    }
    Branch(5);
    if (good > 8) { // 0x48b6c9
        Branch(6);
        return 0;
    }
    Branch(7);
    const u16 pool = Word(rec + kBuildingTable + kBuildingStock56); // 0x48b6d2
    if (static_cast<s16>(pool) <= 0) {  // 0x48b6dc
        Branch(8);
        return 0;
    }
    Branch(9);
    const u32 g = U(good);
    // The storage table is not moved: its setting and limit are read where the game's code reads them, whatever the
    // record number (core/hook/site.h AtFixed).
    const u8 setting = *core::site::AtFixed<volatile u8>(g + record * 0x10cu + kSettings); // 0x48b6e5 .. 0x48b6f1
    const u32 goodAt = (g + U(building) * 140u) * 2u + kBuildingTable + kBuildingStock56; // the good's word of this building
    const u32 wantedAt = (g + record * 134u) * 2u + kWanted;  // the record's limit of the good
    const auto wanted = [wantedAt] { return static_cast<s16>(*core::site::AtFixed<volatile u16>(wantedAt)); };
    bool full = false;
    if (setting == 0) { // 0x48b6fd
        Branch(10);
        full = true;
    }
    else {
        Branch(11);
        if (setting == 1) { // 0x48b700
            Branch(12);
            return 0; // 0x48b733
        }
        Branch(13);
        if (setting != 2) { // 0x48b703
            Branch(14);
        }
        else {
            Branch(15);
            full = true;
        }
    }
    if (full) {
        // 0x48b705 .. 0x48b731: the limit against the good's word, both as signed words.
        if (wanted() <= static_cast<s16>(Word(goodAt))) { // 0x48b731
            Branch(16);
            return 0;
        }
        Branch(17);
    }
    const u16 current = Word(goodAt);                                // 0x48b750
    const s32 space = wanted() - static_cast<s16>(current); // 0x48b761 .. 0x48b76c
    const s32 poolNow = static_cast<s16>(pool);                       // 0x48b769
    u32 moved;
    if (poolNow > amount) { // 0x48b774 (not taken)
        Branch(19);
        if (space >= amount) { // 0x48b778
            Branch(20);
            moved = U(amount);
        }
        else {
            Branch(21);
            SetWord(goodAt, static_cast<u16>(current + U(space)));       // 0x48b77d
            SetWord(rec + kBuildingTable + kBuildingStock56,
                    static_cast<u16>(Word(rec + kBuildingTable + kBuildingStock56) - U(space))); // 0x48b785
            return space;
        }
    }
    else {
        Branch(18);
        if (space < poolNow) { // 0x48b796
            Branch(22);
            moved = U(space);
        }
        else {
            Branch(23);
            moved = U(poolNow);
        }
    }
    SetWord(goodAt, static_cast<u16>(current + moved));                 // 0x48b79d
    SetWord(rec + kBuildingTable + kBuildingStock56,
            static_cast<u16>(Word(rec + kBuildingTable + kBuildingStock56) - moved)); // 0x48b7a5
    return S(moved);
}

// 0x48b830.
int __cdecl StorageReturnToPool(int building, int good, int amount)
{
    if (amount <= 0) { // 0x48b836
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 g = U(good);
    const u32 stockAt = g * 4u + kCityStock;                 // 0x48b850
    const u32 goodAt = (g + U(building) * 140u) * 2u + kBuildingTable + kBuildingStock56; // 0x48b85a, 0x48b85d
    const u32 poolAt = Rec(U(building)) + kBuildingTable + kBuildingStock56;
    const u32 stock = FixedDword(stockAt); // 0x48b850
    const u16 current = Word(goodAt); // 0x48b85d
    const s32 c = static_cast<s16>(current);
    if (c <= amount) { // 0x48b86a (not taken)
        Branch(2);
        SetFixedDword(stockAt, stock - U(c));                                       // 0x48b870
        SetWord(poolAt, static_cast<u16>(Word(poolAt) + current));             // 0x48b886
        SetWord(goodAt, 0);                                                    // 0x48b88e
        return S(U(amount) - U(c));
    }
    Branch(3);
    SetWord(goodAt, static_cast<u16>(current - U(amount)));        // 0x48b89e
    SetFixedDword(stockAt, stock - U(amount));                          // 0x48b8af
    SetWord(poolAt, static_cast<u16>(Word(poolAt) + U(amount)));   // 0x48b8bd
    return 0;
}

// 0x5b95c0.
int __cdecl BuildingFind3c3eByLink(int value)
{
    const s32 highest = S(Dword(kBuildingHighestIdInUse)); // 0x5b95c1
    s32 i = 1;
    if (highest < i) { // 0x5b95cf
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = kBuildingTable + kTypeOffset + kBuildingSize; // 0x5b95d5: building 1's type
    for (;;) {
        const u8 state = Byte(at - 0x10); // 0x5b95da
        bool look = false;
        if (state == 1) { // 0x5b95e0
            Branch(3);
            look = true;
        }
        else {
            Branch(2);
            if (state != 3) { // 0x5b95e5
                Branch(4);
            }
            else {
                Branch(5);
                look = true;
            }
        }
        if (look) {
            const u16 type = Word(at); // 0x5b95e7
            bool kind = false;
            if (type == 0x3e) { // 0x5b95ee
                Branch(7);
                kind = true;
            }
            else {
                Branch(6);
                if (type != 0x3c) { // 0x5b95f4
                    Branch(8);
                }
                else {
                    Branch(9);
                    kind = true;
                }
            }
            if (kind) {
                if (SignedWord(at + 2) == value) { // 0x5b95fc
                    Branch(11);
                    return i;
                }
                Branch(10);
            }
        }
        ++i;                   // 0x5b95fe
        at += kBuildingSize;   // 0x5b95ff
        if (i <= highest) {    // 0x5b9607
            Branch(12);
            continue;
        }
        Branch(13);
        return 0;
    }
}

// 0x4dd040. eax is the kind's counter after it went up.
int __cdecl FigureTakeCycleSlot(int figure, int kind)
{
    const u32 k = U(kind);
    const s32 divisor = S(FixedDword(k * 8u + kCycleDivisor)); // 0x4dd045
    const u32 counterAt = k * 4u + kCycleCounter;
    const u32 cycleAt = FigureRec(U(figure)) + kFigureTable + kFigureCycleOffset;
    if (divisor != 0) { // 0x4dd04e
        Branch(0);
        const s32 rest = Remainder(S(FixedDword(counterAt)), divisor); // 0x4dd050 .. 0x4dd058
        const u32 next = FixedDword(counterAt) + 1u;                     // 0x4dd066, 0x4dd06d
        SetFixedDword(counterAt, next);                                  // 0x4dd06e
        SetWord(cycleAt, static_cast<u16>(U(rest)));                // 0x4dd075
        return S(next);
    }
    Branch(1);
    const u32 next = FixedDword(counterAt) + 1u; // 0x4dd08c, 0x4dd093
    SetWord(cycleAt, 0);                    // 0x4dd094
    SetFixedDword(counterAt, next);              // 0x4dd09e
    return S(next);
}

// 0x4dd0f0. al alone is set; the rest of eax is the record offset, or the record number sign-extended.
int __cdecl FigureRecordFlag(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4dd0f4 .. 0x4dd0fc
    if (Byte(rec + kFigureTable + kFigureStateOffset) == 3) {  // 0x4dd106
        Branch(0);
        return S(WithAl(rec, 0)); // 0x4dd108
    }
    Branch(1);
    const u32 record = U(SignedWord(rec + kFigureTable + kFigureRecordOffset));        // 0x4dd10b
    // From the table's start, as the original's moved operand: a record number outside 0 .. 99 stays beside it.
    const u8 flag = Byte(record * 39u * 4u + kArmyTable + kRecordFlagOffset); // 0x4dd112 .. 0x4dd11a
    return S(WithAl(record, flag != 0 ? 1u : 0u));                // 0x4dd123
}

// 0x4e3280. eax: the figure (0 or less), the other one (0), or the address of the other one's flags.
int __cdecl FigureLinkTarget(int figure, int other)
{
    if (figure <= 0) { // 0x4e3286
        Branch(0);
        return figure;
    }
    Branch(1);
    SetWord(FigureRec(U(figure)) + kFigureTable + kFigureTargetOffset, static_cast<u16>(U(other))); // 0x4e3296
    if (other == 0) { // 0x4e329e
        Branch(2);
        return other;
    }
    Branch(3);
    const u32 at = FigureRec(U(other)) + kFigureTable + kFigureFlagsOffset; // 0x4e32a0 .. 0x4e32af
    SetDword(at, Dword(at) | 2u);                       // 0x4e32a8, 0x4e32b9
    return S(at); // eax is the address in the figure table, counted from where the table is now
}

// 0x4ee270. al alone; the rest of eax is the figure's record offset.
int __cdecl FigureIsTargetable(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4ee274 .. 0x4ee27c
    if ((Dword(rec + kFigureTable + kFigureFlagsOffset) & 0x2010u) != 0) { // 0x4ee289
        Branch(1);
        return S(WithAl(rec, 0));
    }
    Branch(0);
    const u8 state = Byte(rec + kFigureTable + kFigureStateOffset); // 0x4ee28b
    if (state == 0x3c) { // 0x4ee293
        Branch(3);
        return S(WithAl(rec, 0));
    }
    Branch(2);
    if (state == 0x3d) { // 0x4ee297
        Branch(5);
        return S(WithAl(rec, 0));
    }
    Branch(4);
    if (state == 0x3e) { // 0x4ee29b
        Branch(7);
        return S(WithAl(rec, 0));
    }
    Branch(6);
    if (state == 0xa) { // 0x4ee29f
        Branch(9);
        return S(WithAl(rec, 0));
    }
    Branch(8);
    if (state == 0xb) { // 0x4ee2a3
        Branch(11);
        return S(WithAl(rec, 0));
    }
    Branch(10);
    if (state == 0x49) { // 0x4ee2a7
        Branch(13);
        return S(WithAl(rec, 0));
    }
    Branch(12);
    return S(WithAl(rec, 1)); // 0x4ee2a9
}

// 0x4fa4a0. al alone; the rest of eax is the hero's index times 7, then the figure's record offset.
int __cdecl HeroIsPresent(int hero)
{
    const u32 h7 = U(hero) * 7u;               // 0x4fa4a4, 0x4fa4ab
    const u32 figure = FixedDword(h7 * 4u + kHeroes); // 0x4fa4ad
    if (figure == 0) { // 0x4fa4b6
        Branch(0);
        return S(WithAl(h7, 0));
    }
    Branch(1);
    const u32 rec = FigureRec(figure); // 0x4fa4bb .. 0x4fa4c3
    if (Byte(rec + kFigureTable + kFigureTypeOffset) != 0x45) { // 0x4fa4cd
        Branch(2);
        return S(WithAl(rec, 0));
    }
    Branch(3);
    if (static_cast<u32>(Byte(rec + kFigureTable + kFigureHeroOffset)) != U(hero)) { // 0x4fa4dc
        Branch(4);
        return S(WithAl(rec, 0));
    }
    Branch(5);
    return S(WithAl(rec, Byte(rec + kFigureTable + kFigureByte6Offset) == 1 ? 1u : 0u)); // 0x4fa4e1, 0x4fa4e8
}

// 0x5b9df0. eax is 0 (the value the record was cleared with).
int __cdecl FigureTakeScratchRecord(int figure)
{
    const u32 next = Dword(kScratchNext); // 0x5b9df4
    SetByte(FigureRec(U(figure)) + kFigureTable + kFigureScratchOffset, static_cast<u8>(next)); // 0x5b9e0c
    const u32 record = next * 88u + kScratch;                             // 0x5b9dff, 0x5b9e07, 0x5b9e18
    for (u32 i = 0; i < 0x16; ++i) {                                      // 0x5b9e20: the whole record, 22 dwords
        SetFixedDword(record + i * 4u, 0);
    }
    const u32 after = next + 1u; // 0x5b9e1f
    SetDword(kScratchNext, after); // 0x5b9e26
    if (S(after) < 0x64) { // 0x5b9e2d
        Branch(0);
        return 0;
    }
    Branch(1);
    SetDword(kScratchNext, 0); // 0x5b9e2f
    return 0;
}

// 0x4614f0. 22 records, a fixed count tested at the bottom.
int __cdecl CityFindByKey(int value)
{
    u32 index = 0;
    u32 at = kCities + 4; // 0x4614f7
    for (;;) {
        if (Byte(at - 4) == 0) { // 0x461501
            Branch(0);
        }
        else {
            Branch(1);
            if (static_cast<u32>(Byte(at)) == U(value)) { // 0x461509
                Branch(3);
                return S(index);
            }
            Branch(2);
        }
        at += 0x23c; // 0x46150b
        ++index;     // 0x461511
        if (at < kCities + 4 + 22u * 0x23c) { // 0x461518
            Branch(4);
            continue;
        }
        Branch(5);
        return 0;
    }
}

// 0x4885b0.
int __cdecl FinanceTaxEstimate()
{
    const ValueFn value = core::site::Function<ValueFn>(kHouseModelValueSite);
    SetDword(kTaxLow, 0);  // 0x4885b3
    SetDword(kTaxHigh, 0); // 0x4885b8
    s32 i = 1;
    if (S(Dword(kBuildingHighestIdInUse)) < 1) { // 0x4885bd, 0x4885ce
        Branch(0);
    }
    else {
        Branch(1);
        u32 at = kBuildingTable + kOffset12 + kBuildingSize; // 0x4885d0: building 1's +0x12
        for (;;) {
            if (Byte(at - 0x12) != 1) { // 0x4885d8
                Branch(2);
            }
            else {
                Branch(3);
                if (Byte(at - 0x12 + 5) == 0) { // 0x4885df
                    Branch(4);
                }
                else {
                    Branch(5);
                    const s16 level = static_cast<s16>(Word(at)); // 0x4885e1
                    const bool high = level >= 9;                 // 0x4885e9, 0x4885ef
                    const u32 v = U(value(level, 0x12));          // 0x4885f5
                    if (Byte(at + 0x3c) == 0) { // 0x4885fa, 0x488602: building + 0x4e
                        Branch(6);
                    }
                    else {
                        Branch(7);
                        const u32 people = U(SignedWord(at + 0xa)); // building + 0x1c
                        if (!high) { // 0x488606
                            Branch(8);
                            SetDword(kTaxLow, Dword(kTaxLow) + people * v); // 0x488617 .. 0x48861e
                        }
                        else {
                            Branch(9);
                            SetDword(kTaxHigh, Dword(kTaxHigh) + people * v); // 0x488608 .. 0x48860f
                        }
                    }
                }
            }
            ++i;                    // 0x488629
            at += kBuildingSize;    // 0x48862a
            if (i <= S(Dword(kBuildingHighestIdInUse))) { // 0x488624, 0x488632
                Branch(10);
                continue;
            }
            Branch(11);
            break;
        }
    }
    const u32 base = Dword(kIncomeA) + Dword(kIncomeB);              // 0x488634 .. 0x48864b
    const s32 rate = S(Dword(kTaxRate));                             // 0x48863f
    const s32 diff = S(FixedDword(Dword(kDifficulty) * 4u + kDifficultyTable)); // 0x488645, 0x48865e
    const s32 high = S(U(rate) * Dword(kTaxHigh));                   // 0x488650
    const s32 low = S(U(rate) * Dword(kTaxLow));                     // 0x488657
    const s32 t1 = MagicDivide(high, kMagic100, 5);                  // 0x488665 .. 0x48867a
    SetDword(kTaxBase, base);                                        // 0x488671
    const s32 h = MagicDivide(S(U(t1) * U(diff)), kMagic100, 5);     // 0x488681 .. 0x488695
    const s32 t2 = MagicDivide(low, kMagic100, 5);                   // 0x488697 .. 0x4886a1
    const s32 l = MagicDivide(S(U(t2) * U(diff)), kMagic100, 5);     // 0x4886a8 .. 0x4886b7
    const u32 months = 12u - Dword(kMonth);                          // 0x4886b9 .. 0x4886c5
    const u32 year = (U(l) + U(h)) * months + base;                  // 0x4886c8, 0x4886cb
    SetDword(kTaxYear, year);                                        // 0x4886ce
    return S(year);
}

// 0x488900. No jumps; eax is 12 less the month.
int __cdecl FinanceYearEstimate()
{
    const s32 product = S(Dword(kYearA) * Dword(kYearB));             // 0x488900, 0x48890b
    const s32 tenth = MagicDivide(product, kMagic10, 2);              // 0x488906 .. 0x48891d
    const s32 twelfth = MagicDivide(tenth, kMagic12, 1);              // 0x48891f .. 0x488932
    const u32 months = 12u - Dword(kMonth);                           // 0x488934 .. 0x48893a
    const u32 soFar = Dword(kYearSoFar);                              // 0x48893c
    SetDword(kYearCopy, soFar);                                       // 0x488947
    SetDword(kYearEstimate, U(twelfth) * months + soFar);             // 0x488942, 0x488945, 0x48894d
    return S(months);
}

// 0x488960. No jumps; eax is the income less the expenses.
int __cdecl FinanceTotals()
{
    const u32 income = Dword(0xfeb500) + Dword(0xfe968c) + Dword(0xfeb200) + Dword(0xfeaeb0) + Dword(0xfe96a4) +
                       Dword(0xfe96bc); // 0x488960 .. 0x488998
    SetDword(kIncomeTotal, income);     // 0x4889a8
    const u32 expenses = Dword(0xfeaf38) + Dword(0xfeb1a8) + Dword(0xfe96e4) + Dword(kYearCopy) + Dword(0xfe96c4); // .. 0x4889bd
    SetDword(kExpenseTotal, expenses);  // 0x4889c5
    const u32 net = income - expenses;  // 0x4889cb
    const u32 running = Dword(0xfe971c) + net;          // 0x4889cd, 0x4889d5
    SetDword(kDifferenceA, Dword(0xfe9704) - Dword(0xfe970c)); // 0x4889bf, 0x4889b7, 0x4889d3, 0x4889d7
    SetDword(kNet, net);                                // 0x4889dd
    SetDword(kNetRunning, running);                     // 0x4889e2
    return S(net);
}

// 0x567680. eax is the value read.
int __cdecl FinanceCapAt7()
{
    const u32 v = Dword(kCapSource); // 0x567680
    SetDword(kCapped, v);            // 0x567688
    if (S(v) <= 6) { // 0x56768d
        Branch(0);
        return S(v);
    }
    Branch(1);
    SetDword(kCapped, 7); // 0x56768f
    return S(v);
}

// 0x432850. Seven records; for each, one of its seven values, picked by the band its rating's value falls in. eax is
// the loop's end.
int __cdecl RatingLowest()
{
    s32 lowest = 100; // 0x432852
    u32 index = 0;    // 0x432857
    u32 at = kRatings; // 0x432859
    for (;;) {
        const s32 v = S(FixedDword(Dword(at - 0x20) * 4u + kRatingValues)); // 0x43285e, 0x432863
        s32 pick;
        if (v <= S(Dword(at))) { // 0x43286c
            Branch(0);
            pick = S(Dword(at - 0x1c));
        }
        else {
            Branch(1);
            if (v < S(Dword(at + 4))) { // 0x432876
                Branch(2);
                pick = S(Dword(at - 0x18));
            }
            else {
                Branch(3);
                if (v < S(Dword(at + 8))) { // 0x432880
                    Branch(4);
                    pick = S(Dword(at - 0x14));
                }
                else {
                    Branch(5);
                    if (v < S(Dword(at + 0xc))) { // 0x43288a
                        Branch(6);
                        pick = S(Dword(at - 0x10));
                    }
                    else {
                        Branch(7);
                        if (v < S(Dword(at + 0x10))) { // 0x432894
                            Branch(8);
                            pick = S(Dword(at - 0xc));
                        }
                        else {
                            Branch(9);
                            if (v < S(Dword(at + 0x14))) { // 0x43289e
                                Branch(10);
                                pick = S(Dword(at - 8));
                            }
                            else {
                                Branch(11);
                                pick = S(Dword(at - 4));
                            }
                        }
                    }
                }
            }
        }
        if (pick < lowest) { // 0x4328aa
            Branch(12);
            SetDword(kRatingLowestIndex, index); // 0x4328ac
            lowest = pick;
        }
        else {
            Branch(13);
        }
        at += 0x38; // 0x4328b4
        ++index;    // 0x4328b7
        if (at < kRatingsEnd) { // 0x4328bd
            Branch(14);
            continue;
        }
        Branch(15);
        break;
    }
    SetDword(kRatingLowestValue, U(lowest)); // 0x4328bf
    return S(at);
}

// 0x4328d0. eax is the last record's value plus 30.
int __cdecl RatingCountBelow()
{
    const s32 lowest = S(Dword(kRatingLowestValue)); // 0x4328d0
    u32 count = 0;
    u32 at = kRatingsB; // 0x4328d9
    u32 eax;
    for (;;) {
        const s32 v = S(FixedDword(Dword(at - 4) * 4u + kRatingValues)); // 0x4328de, 0x4328e1
        u32 pick;
        if (v <= 0) { // 0x4328ea
            Branch(0);
            pick = Dword(at);
        }
        else {
            Branch(1);
            if (v < 0x14) { // 0x4328f3
                Branch(2);
                pick = Dword(at + 4);
            }
            else {
                Branch(3);
                if (v < 0x28) { // 0x4328fd
                    Branch(4);
                    pick = Dword(at + 8);
                }
                else {
                    Branch(5);
                    if (v < 0x3c) { // 0x432907
                        Branch(6);
                        pick = Dword(at + 0xc);
                    }
                    else {
                        Branch(7);
                        if (v < 0x50) { // 0x432911
                            Branch(8);
                            pick = Dword(at + 0x10);
                        }
                        else {
                            Branch(9);
                            if (v < 0x64) { // 0x43291b
                                Branch(10);
                                pick = Dword(at + 0x14);
                            }
                            else {
                                Branch(11);
                                pick = Dword(at + 0x18);
                            }
                        }
                    }
                }
            }
        }
        eax = pick + 0x1e; // 0x432925
        if (S(eax) < lowest) { // 0x43292a
            Branch(12);
            count += 5; // 0x43292c
        }
        else {
            Branch(13);
        }
        at += 0x38; // 0x43292f
        if (at < kRatingsBEnd) { // 0x432938
            Branch(14);
            continue;
        }
        Branch(15);
        break;
    }
    SetDword(kRatingBelowCount, count); // 0x43293a
    return S(eax);
}

// 0x432950: the lowest, then a jump to the count (its eax is returned).
int __cdecl RatingUpdate()
{
    core::reimpl::Function<VoidFn>(kRatingLowest)();           // 0x432950
    return core::reimpl::Function<VoidFn>(kRatingCountBelow)(); // 0x432955
}

// 0x410490. eax is the second counter's new value.
int __cdecl CountersBumpPair()
{
    SetDword(kCounterA, Dword(kCounterA) + 1u);  // 0x410490 .. 0x410496
    const u32 b = Dword(kCounterB) + 1u;         // 0x41049b, 0x4104a0
    SetDword(kCounterB, b);                      // 0x4104a1
    return S(b);
}

// 0x4e5ef0.
int __cdecl Const25()
{
    return 0x19;
}

// 0x519520.
int __cdecl Percent25OfPopulation()
{
    const u32 part = U(core::reimpl::Function<VoidFn>(kConst25)()); // 0x519520
    return MagicDivide(S(Dword(kPopulation) * part), kMagic100, 5);  // 0x519525 .. 0x51953f
}

// 0x569990. No jump. The rest of eax is the caller's own eax in the original, which
// is the argument at both call sites (0x4d0631, 0x4de314 pass eax right before the call); the registration compares al
// alone.
int __cdecl TypeIs33(int type)
{
    return S(WithAl(U(type), type == 0x33 ? 1u : 0u));
}

// 0x5699a0. al alone; the rest of eax is the argument's.
int __cdecl TypeIs33Or3b(int type)
{
    const u32 eax = U(type); // 0x5699a0
    if (type == 0x33) { // 0x5699a7
        Branch(1);
        return S(WithAl(eax, 1));
    }
    Branch(0);
    if (type == 0x3b) { // 0x5699ac
        Branch(3);
        return S(WithAl(eax, 1));
    }
    Branch(2);
    return S(WithAl(eax, 0)); // 0x5699ae
}

// 0x58cc70. The first argument is not read.
int __cdecl ImageGroupRemap(int unused, int k)
{
    static_cast<void>(unused);
    if (k == 0xa) { // 0x58cc77
        Branch(0);
        return 0x2c;
    }
    Branch(1);
    if (k == 6) { // 0x58cc82
        Branch(2);
        return 0x2a;
    }
    Branch(3);
    if (k == 0xc) { // 0x58cc8d
        Branch(4);
        return 0x2d;
    }
    Branch(5);
    if (k == 8) { // 0x58cc98
        Branch(6);
        return 0x2b;
    }
    Branch(7);
    return k;
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::ReturnMask;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

const Region kAnswerWrites[] = {{kNeighborAnswers, 0x20}};
const Region kFootprintWrites[] = {{kCurrentTile, 4}, {kNeighborAnswers, 0x20}, {kFoundY, 8}};
// +0x56 .. +0x67 of every building: the pool and the goods 1 .. 8.
const Region kTakeWrites[] = {
    {kBuildingTable.address + kBuildingStock56, 0x12, kBuildingTable.size, kBuildingTable.count}};
// The good's number is not limited: the whole building array, and the city's stock of goods 0 .. 255.
const Region kReturnWrites[] = {{kBuildingTable.address, kBuildingTable.size * kBuildingTable.count},
                                {kCityStock, 0x400}};
const Region kCycleWrites[] = {
    {kFigureTable.address + kFigureCycleOffset, 2, kFigureTable.size, kFigureTable.count},
    {kCycleCounter, 0x5bc}};
const Region kLinkWrites[] = {
    {kFigureTable.address + kFigureTargetOffset, 2, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + kFigureFlagsOffset, 4, kFigureTable.size, kFigureTable.count}};
const Region kScratchWrites[] = {
    {kFigureTable.address + kFigureScratchOffset, 1, kFigureTable.size, kFigureTable.count},
    {kScratchNext, 4},
    {kScratch, 100 * 0x58}};
const Region kTaxWrites[] = {{kTaxBase, 4}, {kTaxLow, 4}, {kTaxHigh, 4}, {kTaxYear, 4}};
const Region kYearWrites[] = {{kYearCopy, 4}, {kYearEstimate, 4}};
const Region kTotalWrites[] = {{kIncomeTotal, 4}, {kExpenseTotal, 12}, {kNetRunning, 4}};
const Region kCapWrites[] = {{kCapped, 4}};
const Region kLowestWrites[] = {{kRatingLowestIndex, 4}, {kRatingLowestValue, 4}};
const Region kBelowWrites[] = {{kRatingBelowCount, 4}};
const Region kRatingWrites[] = {{kRatingBelowCount, 8}, {kRatingLowestValue, 4}};
const Region kCounterWrites[] = {{kCounterA, 8}};

const Callee kFootprintCallees[] = {Ours(kTileNeighborsHaveFlags), Ours(kTileNeighborsCount)};
const Callee kTaxCallees[] = {Twice(kHouseModelValueSite)};
const Callee kRatingCallees[] = {Ours(kRatingLowest), Ours(kRatingCountBelow)};
const Callee kPercentCallees[] = {Ours(kConst25)};

} // namespace

const Replaced kTileNeighborsHaveFlags{"tile_nbr_any", 0x4a1ff0, {0xa1, 0x18, 0x24, 0xda, 0x00, 0x8b, 0x4c, 0x24},
                                       Cdecl(1), Stateful(&TileNeighborsHaveFlags, kAnswerWrites), Branches(0)};
const Replaced kTileNeighborsMatchFlags{"tile_nbr_match", 0x4a20b0, {0xa1, 0x18, 0x24, 0xda, 0x00, 0x8b, 0x4c, 0x24},
                                        Cdecl(2), Stateful(&TileNeighborsMatchFlags, kAnswerWrites), Branches(0)};
const Replaced kTileNeighborsMarkBuilding83{"tile_nbr_b83", 0x4a3570, {0xa1, 0x18, 0x24, 0xda, 0x00, 0x55, 0x56, 0x57},
                                            Cdecl(0), Stateful(&TileNeighborsMarkBuilding83, kAnswerWrites),
                                            Branches(24)};
const Replaced kTileNeighborsCount{"tile_nbr_count", 0x4a6ca0, {0x33, 0xc0, 0xb9, 0x70, 0x24, 0xda, 0x00, 0x83},
                                   Cdecl(0), Pure(&TileNeighborsCount), Branches(4)};
const Replaced kFootprintTileWithFlaggedNeighbors{"footprint_nbr_tile", 0x4a3fd0,
                                                  {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10, 0x8b, 0x15}, Cdecl(3),
                                                  Stateful(&FootprintTileWithFlaggedNeighbors, kFootprintWrites),
                                                  Calls(kFootprintCallees), Branches(10)};
const Replaced kMapPointInside{"map_inside", 0x496010, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0d, 0xa0, 0x2f}, Cdecl(2),
                               Pure(&MapPointInside), Branches(6)};
const Replaced kDesirabilityClass{"desir_class", 0x4a0450, {0x8b, 0x44, 0x24, 0x04, 0x8a, 0x80, 0xe8, 0xb4}, Cdecl(1),
                                  Pure(&DesirabilityClass), Branches(4)};
const Replaced kStorageTakeFromPool{"store_take_pool", 0x48b680, {0x8b, 0x54, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
                                    Cdecl(4), Stateful(&StorageTakeFromPool, kTakeWrites), Branches(24)};
const Replaced kStorageReturnToPool{"store_return_pool", 0x48b830, {0x8b, 0x44, 0x24, 0x0c, 0x85, 0xc0, 0x7f, 0x03},
                                    Cdecl(3), Stateful(&StorageReturnToPool, kReturnWrites), Branches(4)};
const Replaced kBuildingFind3c3eByLink{"bld_find_3c3e", 0x5b95c0, {0x56, 0x8b, 0x35, 0xf8, 0xeb, 0x91, 0x00, 0xb8},
                                       Cdecl(1), Pure(&BuildingFind3c3eByLink), Branches(14)};
const Replaced kFigureTakeCycleSlot{"fig_cycle_slot", 0x4dd040, {0x8b, 0x4c, 0x24, 0x08, 0x56, 0x8b, 0x34, 0xcd},
                                    Cdecl(2), Stateful(&FigureTakeCycleSlot, kCycleWrites), Branches(2)};
const Replaced kFigureRecordFlag{"fig_record_flag", 0x4dd0f0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                 Cdecl(1), Pure(&FigureRecordFlag), Branches(2)};
const Replaced kFigureLinkTarget{"fig_link_target", 0x4e3280, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e, 0x33},
                                 Cdecl(2), Stateful(&FigureLinkTarget, kLinkWrites), Branches(4)};
const Replaced kFigureIsTargetable{"fig_targetable", 0x4ee270, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                   Cdecl(1), Pure(&FigureIsTargetable), Branches(14)};
const Replaced kHeroIsPresent{"hero_present", 0x4fa4a0, {0x8b, 0x54, 0x24, 0x04, 0x8d, 0x04, 0xd5, 0x00}, Cdecl(1),
                              Pure(&HeroIsPresent), Branches(6)};
const Replaced kFigureTakeScratchRecord{"fig_scratch_rec", 0x5b9df0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x58, 0x98},
                                        Cdecl(1), Stateful(&FigureTakeScratchRecord, kScratchWrites), Branches(2)};
const Replaced kCityFindByKey{"city_find_key", 0x4614f0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x33, 0xc0, 0xb9}, Cdecl(1),
                              Pure(&CityFindByKey), Branches(6)};
const Replaced kFinanceTaxEstimate{"fin_tax_estimate", 0x4885b0, {0x33, 0xc0, 0x53, 0xa3, 0xac, 0x96, 0xfe, 0x00},
                                   Cdecl(0), Stateful(&FinanceTaxEstimate, kTaxWrites), Calls(kTaxCallees),
                                   Branches(12)};
const Replaced kFinanceYearEstimate{"fin_year_estimate", 0x488900, {0x8b, 0x0d, 0x60, 0x96, 0xfe, 0x00, 0xb8, 0x67},
                                    Cdecl(0), Stateful(&FinanceYearEstimate, kYearWrites), Branches(0)};
const Replaced kFinanceTotals{"fin_totals", 0x488960, {0xa1, 0x00, 0xb5, 0xfe, 0x00, 0x8b, 0x0d, 0x8c}, Cdecl(0),
                              Stateful(&FinanceTotals, kTotalWrites), Branches(0)};
const Replaced kFinanceCapAt7{"fin_cap7", 0x567680, {0xa1, 0x90, 0xaf, 0xfe, 0x00, 0x83, 0xf8, 0x06}, Cdecl(0),
                              Stateful(&FinanceCapAt7, kCapWrites), Branches(2)};
const Replaced kRatingLowest{"rating_lowest", 0x432850, {0x56, 0x57, 0xbe, 0x64, 0x00, 0x00, 0x00, 0x33}, Cdecl(0),
                             Stateful(&RatingLowest, kLowestWrites), Branches(16)};
const Replaced kRatingCountBelow{"rating_below", 0x4328d0, {0x8b, 0x15, 0xc8, 0x00, 0x5f, 0x00, 0x56, 0x33}, Cdecl(0),
                                 Stateful(&RatingCountBelow, kBelowWrites), Branches(16)};
const Replaced kRatingUpdate{"rating_update", 0x432950, {0xe8, 0xfb, 0xfe, 0xff, 0xff, 0xe9, 0x76, 0xff}, Cdecl(0),
                             Stateful(&RatingUpdate, kRatingWrites), Calls(kRatingCallees), Branches(0)};
const Replaced kCountersBumpPair{"bump_pair", 0x410490, {0xa1, 0x08, 0x68, 0x66, 0x00, 0x40, 0xa3, 0x08}, Cdecl(0),
                                 Stateful(&CountersBumpPair, kCounterWrites), Branches(0)};
const Replaced kConst25{"const_25", 0x4e5ef0, {0xb8, 0x19, 0x00, 0x00, 0x00, 0xc3, 0x90, 0x90}, Cdecl(0),
                        Pure(&Const25), Branches(0)};
const Replaced kPercent25OfPopulation{"pct25_population", 0x519520, {0xe8, 0xcb, 0xc9, 0xfc, 0xff, 0x8b, 0x0d, 0x7c},
                                      Cdecl(0), Pure(&Percent25OfPopulation), Calls(kPercentCallees), Branches(0)};
// The caller's eax above al cannot be had here: al alone is compared (both call sites read al alone).
const Replaced kTypeIs33{"type_is_33", 0x569990, {0x83, 0x7c, 0x24, 0x04, 0x33, 0x0f, 0x94, 0xc0}, Cdecl(1),
                         Pure(&TypeIs33), ReturnMask(0xff), Branches(0)};
const Replaced kTypeIs33Or3b{"type_is_33_3b", 0x5699a0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x33, 0x74}, Cdecl(1),
                             Pure(&TypeIs33Or3b), Branches(4)};
const Replaced kImageGroupRemap{"image_group_remap", 0x58cc70, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x0a, 0x75},
                                Cdecl(2), Pure(&ImageGroupRemap), Branches(8)};

} // namespace zeus::reimpl
