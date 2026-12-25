// The search for the nearest tile a gatherer can work on in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. The map's
// grids and its rows' numbers do not move and are indexed without a check: they are read at their own place
// (core/hook/site.h AtFixed). The figures are counted from where their table is now, the two lists from where they are
// now: an entry past the first list's end lands in the second one, as in the original. ecx, edx and the flags are not
// reproduced.
#include "games/zeus/reimpl/map/resource_tiles.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/route_flood.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"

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
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
s32 SignedWord(u32 address)
{
    return static_cast<s16>(*At<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
// At an address that is never moved.
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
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
u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
bool Al(int eax)
{
    return (U(eax) & 0xffu) != 0;
}
// The low byte of eax replaced, as the original leaves it. The value goes through a register the compiler
// knows nothing about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write
// of only the low byte into a movzx that loses the rest).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

using NoneFn = int(__cdecl *)();
using TwoFn = int(__cdecl *)(int a, int b);
using FloodFn = int(__cdecl *)(int x, int y, const int *list, int n);
using FindFn = int(__cdecl *)(int x, int y, int growth, int kind, int *outX, int *outY, int flag);
using FindInFn = int(__cdecl *)(int x, int y, int growth, int kind, int x0, int y0, int x1, int y1, int *outX,
                                int *outY, int flag);

constexpr DWORD kGrowthGrid = 0xc1c648;       // byte a tile
constexpr DWORD kNeighbourResults = 0xda2470; // 8 dwords
constexpr DWORD kRowStarts = 0xda24b0;        // dword a row: the grid offset of its first tile
constexpr DWORD kRowEnds = 0xda2840;          // dword a row, signed: the column after its last tile
constexpr DWORD kRowFirsts = 0xda2bd0;        // dword a row, signed: the column of its first tile
constexpr DWORD kNeighbourOffsets = 0x5d9240; // 8 dwords in the exe's data: the grid offsets of the neighbours
constexpr DWORD kKindLeft = 0xb1e8f0;         // byte: 0 when there is no tile of the kind 1 any more
constexpr DWORD kBesideGone = 0xb1e8f2;       // byte: 1 after a search for a kind worked on from beside failed
constexpr u32 kRow = 228;

// The figure's fields.
constexpr u32 kNextOnTile = 0x08; // word, signed: the next one on the tile
constexpr u32 kFigureKind = 0x0a; // byte

constexpr u32 kTreeLow = 0x20000, kTreeHigh = 0x120000;
constexpr u32 kBesideA = 0x100002, kBesideB = 0x200002, kBesideC = 0x300000;
constexpr u32 kBatch = 0xf9f;
constexpr u32 kFarthest = 0x2710;

// One neighbour of 0x49f120.
u32 GrowthAtMost(u32 tile, u32 threshold, u32 offset, u32 k)
{
    const u32 is = threshold >= FixedByte(kGrowthGrid + tile + offset) ? 1u : 0u; // unsigned; no jump
    SetDword(kNeighbourResults + k * 4, is);
    return is;
}

u32 TreeBits(u32 tile)
{
    return FixedDword(kTerrainGrid + tile * 4) & kTreeHigh;
}

// 0x4a8926 .. 0x4a89b5: whether all eight tiles around are trees of the same kind, marks 58 .. 73.
bool AllAroundAre(u32 tile, u32 kind)
{
    if (TreeBits(tile - kRow) != kind) { // 0x4a8931
        Branch(58);
        return false;
    }
    Branch(59);
    if (TreeBits(tile - kRow + 1) != kind) { // 0x4a8940
        Branch(60);
        return false;
    }
    Branch(61);
    if (TreeBits(tile + 1) != kind) { // 0x4a8954
        Branch(62);
        return false;
    }
    Branch(63);
    if (TreeBits(tile + kRow + 1) != kind) { // 0x4a8968
        Branch(64);
        return false;
    }
    Branch(65);
    if (TreeBits(tile + kRow) != kind) { // 0x4a897b
        Branch(66);
        return false;
    }
    Branch(67);
    if (TreeBits(tile + kRow - 1) != kind) { // 0x4a898f
        Branch(68);
        return false;
    }
    Branch(69);
    if (TreeBits(tile - 1) != kind) { // 0x4a89a3
        Branch(70);
        return false;
    }
    Branch(71);
    if (TreeBits(tile - kRow - 1) == kind) { // 0x4a89b3
        Branch(72);
        return true;
    }
    Branch(73);
    return false;
}

} // namespace

// 0x49f120. No conditional jump.
int __cdecl TileNeighborsGrowthAtMost(int tile, int threshold)
{
    const u32 t = U(tile), most = U(threshold) & 0xffu;
    GrowthAtMost(t, most, 0u - kRow, 0);        // 0x49f128
    GrowthAtMost(t, most, 1u - kRow, 1);        // 0x49f137
    GrowthAtMost(t, most, 1u, 2);               // 0x49f148
    GrowthAtMost(t, most, kRow + 1u, 3);        // 0x49f159
    GrowthAtMost(t, most, kRow, 4);             // 0x49f16a
    GrowthAtMost(t, most, kRow - 1u, 5);        // 0x49f17b
    GrowthAtMost(t, most, 0u - 1u, 6);          // 0x49f18c
    return S(GrowthAtMost(t, most, 0u - kRow - 1u, 7)); // 0x49f19d
}

// 0x4a85b0. No conditional jump.
int __cdecl ResourceTileFindNearest(int x, int y, int growth, int kind, int *outX, int *outY, int flag)
{
    const s32 height = S(Dword(kMapHeight)); // 0x4a85bd
    const s32 width = S(Dword(kMapWidth));   // 0x4a85c3
    return core::reimpl::Function<FindInFn>(kResourceTileFindNearestIn)(x, y, growth, kind, 0, 0, width, height, outX,
                                                                        outY, flag); // 0x4a85e4
}

// 0x4a86e0. Marks:
//   the kind: 0, 1 above 0x120000 (0x4a86f7); 2, 3 it is (0x4a86f9); 4, 5 0x20000 (0x4a8701); 6, 7 0x100002
//   (0x4a8709); 8, 9 0x200002 (0x4a8725); 10, 11 0x300000 (0x4a872d); 12, 13 another, none left (0x4a8736);
//   the rows: 14, 15 none (0x4a8770); 16, 17 the row starts at x0 (0x4a879d); 18, 19 it ends before x1 (0x4a87bf); 20,
//   21 no tile (0x4a87c7);
//   a tile: 22, 23 terrain bit 0x80000 (0x4a87f4); 24, 25 not of the kind (0x4a8805); 26, 27 no figure (0x4a8814); 28,
//   29 a figure of the type (0x4a882f); 30, 31 more figures (0x4a883e); 32, 33 not grown enough (0x4a8854); 34 .. 43
//   which kind (0x4a8860, 0x4a886c, 0x4a8878, 0x4a8880, 0x4a8888: the last taken for another);
//   from beside: 44, 45 somebody works on it (0x4a889e); 46, 47 no tile to stand on (0x4a88b2); 48, 49 a figure of the
//   type stands there (0x4a88e1: figure 0's type is read for an empty tile); 50, 51 one more (0x4a88ff);
//   a tree: 52, 53 a growth of 0 (0x4a8910); 54, 55 of 0x64 (0x4a8918); 56, 57 not 0xff (0x4a8920); 58 .. 73 the
//   neighbours; 74, 75 the flag is set (0x4a89c0); 76, 77 (0x4a89d5) and 78, 79 (0x4a89f0) not all eight neighbours;
//   a full batch: 80, 81 not full (0x4a8a04); 82, 83 none reached (0x4a8a26); 84, 85 not nearer (0x4a8a40); 86 .. 91 a
//   kind from beside (0x4a8a8a, 0x4a8a91, 0x4a8a98); 92, 93 more tiles (0x4a8afa); 94, 95 more rows (0x4a8b21);
//   the last batch: 96, 97 empty (0x4a8b29); 98 .. 101 trees (0x4a8b35, 0x4a8b3d); 102, 103 none reached (0x4a8b72);
//   104, 105 not nearer (0x4a8b8a); 106 .. 111 a kind from beside (0x4a8bc9, 0x4a8bd1, 0x4a8bd9); 112, 113 no batch
//   before found one (0x4a8c39);
//   none: 114 .. 119 a kind from beside (0x4a8c4e, 0x4a8c56, 0x4a8c5e); 120, 121 not the kind 1 (0x4a8c63).
int __cdecl ResourceTileFindNearestIn(int x, int y, int growth, int kind, int x0, int y0, int x1, int y1, int *outX,
                                      int *outY, int flag)
{
    const TwoFn growthAtMost = core::reimpl::Function<TwoFn>(kTileNeighborsGrowthAtMost);
    const NoneFn neighbours = core::reimpl::Function<NoneFn>(kTileNeighborsCount);
    const TwoFn worked = core::reimpl::Function<TwoFn>(kNeighbourHasFigureHere);
    const TwoFn nextBeside = core::reimpl::Function<TwoFn>(kNbrSameHeight);
    const FloodFn firstListed = core::reimpl::Function<FloodFn>(kFloodFirstListed);
    const u32 k = U(kind);
    const u32 stands = core::site::Map(kCandidateTiles), targets = core::site::Map(kCandidateTargets);
    const u32 figures = kFigureTable;
    u32 type, mask; // [esp + 0x10], [esp + 0x14]
    enum { kTrees, kBeside, kOther } group;
    if (k > kTreeHigh) { // 0x4a86f7
        Branch(0);
        if (k == kBesideB) { // 0x4a8725
            Branch(8);
            group = kBeside;
        }
        else {
            Branch(9);
            if (k == kBesideC) { // 0x4a872d
                Branch(10);
                group = kBeside;
            }
            else {
                Branch(11);
                group = kOther;
            }
        }
    }
    else {
        Branch(1);
        if (k == kTreeHigh) { // 0x4a86f9
            Branch(2);
            group = kTrees;
        }
        else {
            Branch(3);
            if (k == kTreeLow) { // 0x4a8701
                Branch(4);
                group = kTrees;
            }
            else {
                Branch(5);
                if (k == kBesideA) { // 0x4a8709
                    Branch(6);
                    group = kBeside;
                }
                else {
                    Branch(7);
                    group = kOther;
                }
            }
        }
    }
    if (group == kTrees) { // 0x4a870d
        type = 0x3e;
        mask = 0x120000;
    }
    else if (group == kBeside) { // 0x4a8746
        type = 0x3e;
        mask = 0x300002;
    }
    else {
        if (Byte(kKindLeft) == 0) { // 0x4a8736
            Branch(12);
            return 0;
        }
        Branch(13);
        type = 0x37;
        mask = k;
    }
    u32 last = 0;               // [esp + 0x2c]
    s32 nearest = S(kFarthest); // [esp + 0x24]
    u32 n = 0;                  // ebp
    if (y0 >= y1) {             // 0x4a8770
        Branch(14);
    }
    else {
        Branch(15);
        for (s32 row = y0;;) {
            u32 tile;                                                // ebx
            s32 from = S(FixedDword(kRowFirsts + U(row) * 4)); // 0x4a8794
            if (from <= x0) {                                        // 0x4a879d
                Branch(16);
                tile = Dword(kMapStartOffset) + U(row) * kRow + U(x0); // 0x4a87a8
                from = x0;
            }
            else {
                Branch(17);
                tile = FixedDword(kRowStarts + U(row) * 4); // 0x4a879f
            }
            s32 to = S(FixedDword(kRowEnds + U(row) * 4)); // 0x4a87b4
            if (to < x1) {                                       // 0x4a87bf
                Branch(18);
            }
            else {
                Branch(19);
                to = x1;
            }
            if (from >= to) { // 0x4a87c7
                Branch(20);
            }
            else {
                Branch(21);
                for (u32 left = U(to) - U(from);;) {
                    bool closed = false; // passes the batch's test by (0x4a8ade), else goes through it (0x4a89fe)
                    do {
                        const u32 terrain = FixedDword(kTerrainGrid + tile * 4); // 0x4a87e9
                        if ((terrain & 0x80000u) != 0) {                         // 0x4a87f4
                            Branch(22);
                            closed = true;
                            break;
                        }
                        Branch(23);
                        if ((terrain & mask & 0xefffffffu) != k) { // 0x4a8805
                            Branch(24);
                            break;
                        }
                        Branch(25);
                        s32 figure = FixedSignedWord(kFigureGrid + tile * 2); // 0x4a880f
                        if (figure == 0) {                                    // 0x4a8814
                            Branch(26);
                        }
                        else {
                            Branch(27);
                            for (;;) {
                                const u32 rec = figures + U(figure) * kFigureTable.size;
                                if (Byte(rec + kFigureKind) == type) { // 0x4a882f
                                    Branch(28);
                                    closed = true;
                                    break;
                                }
                                Branch(29);
                                figure = SignedWord(rec + kNextOnTile); // 0x4a8835
                                if (figure != 0) {                      // 0x4a883e
                                    Branch(30);
                                    continue;
                                }
                                Branch(31);
                                break;
                            }
                            if (closed) {
                                break;
                            }
                        }
                        const u32 grown = FixedByte(kGrowthGrid + tile); // 0x4a8840
                        if (S(grown) < growth) {                         // 0x4a8854
                            Branch(32);
                            break;
                        }
                        Branch(33);
                        bool tree = true, beside = true;
                        if (k == kTreeLow) { // 0x4a8860
                            Branch(34);
                        }
                        else {
                            Branch(35);
                            if (k == kTreeHigh) { // 0x4a886c
                                Branch(36);
                            }
                            else {
                                Branch(37);
                                tree = false;
                                if (k == kBesideA) { // 0x4a8878
                                    Branch(38);
                                }
                                else {
                                    Branch(39);
                                    if (k == kBesideB) { // 0x4a8880
                                        Branch(40);
                                    }
                                    else {
                                        Branch(41);
                                        if (k != kBesideC) { // 0x4a8888
                                            Branch(42);
                                            beside = false;
                                        }
                                        else {
                                            Branch(43);
                                        }
                                    }
                                }
                            }
                        }
                        if (tree) {
                            if (grown == 0) { // 0x4a8910
                                Branch(52);
                                growthAtMost(S(tile), 0); // 0x4a89e0
                                if (neighbours() < 8) {   // 0x4a89f0
                                    Branch(78);
                                    closed = true;
                                    break;
                                }
                                Branch(79);
                            }
                            else {
                                Branch(53);
                                if (grown == 0x64) { // 0x4a8918
                                    Branch(54);
                                    if ((U(flag) & 0xffu) != 0) { // 0x4a89c0
                                        Branch(74);
                                    }
                                    else {
                                        Branch(75);
                                        growthAtMost(S(tile), 0x64); // 0x4a89c5
                                        if (neighbours() < 8) {      // 0x4a89d5
                                            Branch(76);
                                            closed = true;
                                            break;
                                        }
                                        Branch(77);
                                    }
                                }
                                else {
                                    Branch(55);
                                    if (grown != 0xff) { // 0x4a8920
                                        Branch(56);
                                    }
                                    else {
                                        Branch(57);
                                        if (!AllAroundAre(tile, k)) {
                                            closed = true;
                                            break;
                                        }
                                    }
                                }
                            }
                        }
                        else if (beside) {
                            if (Al(worked(S(tile), S(type)))) { // 0x4a889e
                                Branch(44);
                                closed = true;
                                break;
                            }
                            Branch(45);
                            s32 direction = nextBeside(S(tile), -1); // 0x4a88a7
                            if (direction == -1) {                   // 0x4a88b2
                                Branch(46);
                                break;
                            }
                            Branch(47);
                            for (;;) {
                                const u32 stand = tile + FixedDword(kNeighbourOffsets + U(direction) * 4); // 0x4a88b8
                                const s32 there = FixedSignedWord(kFigureGrid + stand * 2);                // 0x4a88c2
                                if (Byte(figures + U(there) * kFigureTable.size + kFigureKind) == type) {  // 0x4a88e1
                                    Branch(48);
                                }
                                else {
                                    Branch(49);
                                    SetDword(stands + n * 4, stand); // 0x4a88e3
                                    SetDword(targets + n * 4, tile); // 0x4a88ea
                                    ++n;
                                }
                                direction = nextBeside(S(tile), direction); // 0x4a88f4
                                if (direction != -1) {                      // 0x4a88ff
                                    Branch(50);
                                    continue;
                                }
                                Branch(51);
                                break;
                            }
                            break;
                        }
                        SetDword(stands + n * 4, tile); // 0x4a89f6
                        ++n;
                    } while (false);
                    if (!closed) {
                        if (n != kBatch) { // 0x4a8a04
                            Branch(80);
                        }
                        else {
                            Branch(81);
                            const u32 at = U(firstListed(x, y, At<const int>(stands), S(n))); // 0x4a8a1a
                            if (at == 0) {                                                    // 0x4a8a26
                                Branch(82);
                            }
                            else {
                                Branch(83);
                                const u32 stand = Dword(stands - 4 + at * 4);                          // 0x4a8a2c
                                const s32 distance = S(FixedDword(kRoutingDistanceGrid + stand * 4)); // 0x4a8a37
                                if (distance >= nearest) {                                             // 0x4a8a40
                                    Branch(84);
                                }
                                else {
                                    Branch(85);
                                    const u32 start = Dword(kMapStartOffset); // 0x4a8a46
                                    last = stand;
                                    nearest = distance;
                                    const s32 offset = S(stand - start);
                                    SetDword(kWalkX, U(offset % S(kRow))); // 0x4a8a6b
                                    SetDword(kWalkY, U(offset / S(kRow))); // 0x4a8a84
                                    bool own = false;
                                    if (k == kBesideA) { // 0x4a8a8a
                                        Branch(86);
                                    }
                                    else {
                                        Branch(87);
                                        if (k == kBesideB) { // 0x4a8a91
                                            Branch(88);
                                        }
                                        else {
                                            Branch(89);
                                            if (k == kBesideC) { // 0x4a8a98
                                                Branch(90);
                                            }
                                            else {
                                                Branch(91);
                                                own = true;
                                            }
                                        }
                                    }
                                    s32 target = offset;
                                    if (!own) {
                                        target = S(Dword(targets - 4 + at * 4) - start); // 0x4a8aa2
                                    }
                                    SetFixedDword(Address(outX), U(target % S(kRow))); // 0x4a8a9e, 0x4a8ab9
                                    SetFixedDword(Address(outY), U(target / S(kRow))); // 0x4a8ada
                                }
                            }
                            n = 0; // 0x4a8adc
                        }
                    }
                    ++tile;
                    --left;
                    if (left != 0) { // 0x4a8afa
                        Branch(92);
                        continue;
                    }
                    Branch(93);
                    break;
                }
            }
            ++row;
            if (row < y1) { // 0x4a8b21
                Branch(94);
                continue;
            }
            Branch(95);
            break;
        }
        if (n == 0) { // 0x4a8b29
            Branch(96);
        }
        else {
            Branch(97);
            bool tree = true;
            if (k == kTreeLow) { // 0x4a8b35
                Branch(98);
            }
            else {
                Branch(99);
                if (k == kTreeHigh) { // 0x4a8b3d
                    Branch(100);
                }
                else {
                    Branch(101);
                    tree = false;
                }
            }
            const int *const list = At<const int>(stands);
            const u32 at = U(tree ? core::reimpl::Function<FloodFn>(kFloodFindLast)(x, y, list, S(n)) // 0x4a8b66
                                  : firstListed(x, y, list, S(n)));                                      // 0x4a8b4f
            if (at != 0) { // 0x4a8b72
                Branch(103);
                const u32 stand = Dword(stands - 4 + at * 4);                       // 0x4a8b78
                if (S(FixedDword(kRoutingDistanceGrid + stand * 4)) >= nearest) { // 0x4a8b8a
                    Branch(104);
                    return 1;
                }
                Branch(105);
                const u32 start = Dword(kMapStartOffset); // 0x4a8b90
                const s32 offset = S(stand - start);
                SetDword(kWalkX, U(offset % S(kRow))); // 0x4a8bad
                SetDword(kWalkY, U(offset / S(kRow))); // 0x4a8bc3
                bool own = false;
                if (k == kBesideA) { // 0x4a8bc9
                    Branch(106);
                }
                else {
                    Branch(107);
                    if (k == kBesideB) { // 0x4a8bd1
                        Branch(108);
                    }
                    else {
                        Branch(109);
                        if (k == kBesideC) { // 0x4a8bd9
                            Branch(110);
                        }
                        else {
                            Branch(111);
                            own = true;
                        }
                    }
                }
                s32 target = offset;
                if (!own) {
                    target = S(Dword(targets - 4 + at * 4) - start); // 0x4a8bf4
                }
                SetFixedDword(Address(outX), U(target % S(kRow))); // 0x4a8be4, 0x4a8c0b
                SetFixedDword(Address(outY), U(target / S(kRow))); // 0x4a8be7, 0x4a8c24
                return 1;
            }
            Branch(102);
            if (last != 0) { // 0x4a8c39
                Branch(113);
                return 1;
            }
            Branch(112);
        }
    }
    bool beside = true;
    if (k == kBesideA) { // 0x4a8c4e
        Branch(114);
    }
    else {
        Branch(115);
        if (k == kBesideB) { // 0x4a8c56
            Branch(116);
        }
        else {
            Branch(117);
            if (k == kBesideC) { // 0x4a8c5e
                Branch(118);
            }
            else {
                Branch(119);
                beside = false;
            }
        }
    }
    if (beside) {
        SetByte(kBesideGone, 1); // 0x4a8c76
        return 0;
    }
    if (k != 1) { // 0x4a8c63
        Branch(120);
        return 0;
    }
    Branch(121);
    SetByte(kKindLeft, 0); // 0x4a8c68
    return 0;
}

// 0x48cdb0. The original hands its own argument slots to 0x4a85b0 as the two places to write to, after it read them;
// ours are two locals that hold the same to begin with. Marks: 0, 1 the kind 0x20000 (0x48cdcf); 2, 3 0x120000 (0x48cdd7); 4, 5 found (0x48cdfc); a
// tree found: 6, 7 fully grown (0x48ce3c), 8, 9 at least 0x63 (0x48ce58), 10, 11 any (0x48ce74), 12, 13 at least 0x63
// with the flag (0x48ce91).
int __cdecl ResourceTileExists(int kind, int x, int y)
{
    const FindFn find = core::reimpl::Function<FindFn>(kResourceTileFindNearest);
    int outX = x, outY = y;
    const u32 keptX = Dword(kWalkX); // 0x48cdb3
    const u32 keptY = Dword(kWalkY); // 0x48cdbf
    if (U(kind) == kTreeLow) {       // 0x48cdcf
        Branch(0);
    }
    else {
        Branch(1);
        if (U(kind) == kTreeHigh) { // 0x48cdd7
            Branch(2);
        }
        else {
            Branch(3);
            const u32 found = U(find(x, y, 0, kind, &outX, &outY, 0)); // 0x48cdf2
            if (found != 0) {                                          // 0x48cdfc
                Branch(4);
                SetDword(kWalkY, keptY); // 0x48ceae
                SetDword(kWalkX, keptX); // 0x48ceb5
                return S(WithAl(found, 1));
            }
            Branch(5);
            SetDword(kWalkY, keptY); // 0x48ce02
            SetDword(kWalkX, keptX); // 0x48ce09
            return 0;
        }
    }
    u32 found = U(find(x, y, 0xfe, kind, &outX, &outY, 0)); // 0x48ce32
    do {
        if (found != 0) { // 0x48ce3c
            Branch(6);
            break;
        }
        Branch(7);
        found = U(find(x, y, 0x63, kind, &outX, &outY, 0)); // 0x48ce4e
        if (found != 0) {                                   // 0x48ce58
            Branch(8);
            break;
        }
        Branch(9);
        found = U(find(x, y, 0, kind, &outX, &outY, 0)); // 0x48ce6a
        if (found != 0) {                                // 0x48ce74
            Branch(10);
            break;
        }
        Branch(11);
        found = U(find(x, y, 0x63, kind, &outX, &outY, 1)); // 0x48ce87
        if (found != 0) {                                   // 0x48ce91
            Branch(12);
            break;
        }
        Branch(13);
        SetDword(kWalkX, keptX);    // 0x48ce98
        SetDword(kWalkY, keptY);    // 0x48ce9f
        return S(WithAl(keptY, 0)); // 0x48ce93, 0x48cea5
    } while (false);
    SetDword(kWalkY, keptY); // 0x48ceae
    SetDword(kWalkX, keptX); // 0x48ceb5
    return S(WithAl(found, 1));
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

static_assert(kCandidateTiles + 4000 * 4 == kCandidateTargets, "the two lists are one right after the other");

const Region kGrowthWrites[] = {{kNeighbourResults, 32}};
// What the search writes itself (the two lists, 0xf13940 and 0xf13944, the two bytes), the neighbours' results, and
// what the two floods declare: their marks, the distances with a row of 228 either side, the queue, the search's
// numbers.
constexpr DWORD kTiles = 0xcb10;
const Region kSearchWrites[] = {{kCandidateTiles, 4000 * 4},
                                {kCandidateTargets, 4000 * 4},
                                {kKindLeft, 1},
                                {kBesideGone, 1},
                                {kNeighbourResults, 32},
                                {kWalkY, 8},
                                {kFloodListMarks, kTiles * 4},
                                {kRoutingDistanceGrid - kRow * 4, (kTiles + 2 * kRow) * 4},
                                {kRoutingQueue, kTiles * 4},
                                {kRoutingSearchCount, 4},
                                {kRoutingDestOffset, 12},
                                {kRoutingFlag, 4}};
static_assert(kWalkX == kWalkY + 4);

const Callee kFindInCallees[] = {Ours(kNeighbourHasFigureHere), Ours(kNbrSameHeight),    Ours(kTileNeighborsGrowthAtMost),
                                 Ours(kTileNeighborsCount),     Ours(kFloodFirstListed), Ours(kFloodFindLast)};
const Callee kFindCallees[] = {Ours(kResourceTileFindNearestIn)};
const Callee kExistsCallees[] = {Ours(kResourceTileFindNearest)};

} // namespace

const Replaced kTileNeighborsGrowthAtMost{"nb_quarry_le", 0x49f120, {0x8b, 0x44, 0x24, 0x04, 0x8a, 0x4c, 0x24, 0x08},
                                          Cdecl(2), Stateful(&TileNeighborsGrowthAtMost, kGrowthWrites), Branches(0)};
const Replaced kResourceTileFindNearest{"res_find", 0x4a85b0, {0x8b, 0x44, 0x24, 0x1c, 0x8b, 0x4c, 0x24, 0x18}, Cdecl(7),
                                        Stateful(&ResourceTileFindNearest, kSearchWrites), Calls(kFindCallees),
                                        Branches(0)};
const Replaced kResourceTileFindNearestIn{"res_find_in", 0x4a86e0, {0x83, 0xec, 0x20, 0x53, 0x55, 0x56, 0x57, 0x8b},
                                          Cdecl(11), Stateful(&ResourceTileFindNearestIn, kSearchWrites),
                                          Calls(kFindInCallees), Branches(122)};
const Replaced kResourceTileExists{"res_exists", 0x48cdb0, {0x51, 0x53, 0x55, 0x8b, 0x2d, 0x44, 0x39, 0xf1}, Cdecl(3),
                                   Stateful(&ResourceTileExists, kSearchWrites), Calls(kExistsCallees), Branches(14)};

} // namespace zeus::reimpl
