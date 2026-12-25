// Four tile searches of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57),
// written from its disassembly.
//
// 0x4a4560 and 0x4a37d0 look at tiles around a place and keep the one whose region's label comes first in a list of
// preferred labels; a tile with a building of type 0x76 or 0x7e is looked at one step away, where the original's
// method 0x418b00 (still the original, run on both sides when compared) moves it. 0x4a3fb0 and 0x5b0600 only call the
// original's road access function 0x4a3b40.
//
// Every game variable is reached through At with the game's addresses; the building's type is read through the
// building table's current place (it may have moved), the grids by an unchecked tile at the address itself
// (core/hook/site.h AtFixed). The tile arithmetic is kept in 32 bits and no tile is checked against the grids' ends,
// as in the original (a tile below 0 is read where the original reads it). The three dwords the searches leave in
// memory are written when and in the order the original writes them. eax is returned whole, as the original leaves
// it; ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/tile_search.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/route_flood.h"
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

// At an address that is never moved: a table that stays, indexed by a number that is not checked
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
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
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

constexpr u32 kRow = 228;
constexpr u32 kOffsetsPerKind = 24;
constexpr u32 kPreferredStride = 8;
constexpr s32 kNoPreference = 11; // a tile whose label is not in the list
constexpr s32 kNothingYet = 12;   // the best so far before any tile qualified

using EdgeStepFn = int(__thiscall *)(void *self, int tile);
using RoadFn = int(__cdecl *)(int x, int y, int size);

// The building type on a tile's building number (0x4a45d8, 0x4a38b0: number * 0x118 + 0x92e668), the table where it
// is now.
u16 BuildingTypeOf(s32 id)
{
    return Word(U(id) * kBuildingTable.size + kBuildingTable + kBuildingType);
}

void *EdgeStepObject()
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(kEdgeStepObject));
}

} // namespace

const core::site::Site kEdgeStepSite{"edge_step_418b00", 0x418b00, {0x8b, 0x44, 0x24, 0x04, 0xf6, 0x04, 0x85, 0x28}};

// 0x4a4560. First pass: the kind's offsets until a 0 (at most 24), the best preferred region (a strictly better one
// wins, so the first of equals stays). Second pass, only when the first found none: the smallest distance above 0;
// "found" there is the sign of the tile kept (edx, -1 at the start), so a tile below 0 that wins answers 0 and writes
// nothing. Marks: 0, 1 the offset 0 (0x4a45bb); 2, 3 no building (0x4a45ce); 4, 5 type 0x7b (0x4a45e4); 6, 7 type
// 0x76 (0x4a45ee); 8, 9 not type 0x7e (0x4a45f4); 10, 11 no 0x40 in the terrain (0x4a4612); 12, 13 bit 4 in the
// terrain (0x4a4617); 14, 15 distance 0 or below (0x4a4621); 16, 17 the label at that place of the list (0x4a463a);
// 18, 19 more of the list (0x4a4646); 20, 21 not better (0x4a464e); 22, 23 more offsets (0x4a46a1); 24, 25 none found
// in the first pass (0x4a46aa); 26, 27 the offset 0 (0x4a46f7); 28, 29 distance 0 or below (0x4a4705); 30, 31 not
// smaller (0x4a4709); 32, 33 more offsets (0x4a4754); 34, 35 the tile kept below 0 (0x4a4758).
int __cdecl FindBestTile(int x, int y, int kind)
{
    const EdgeStepFn step = core::site::Function<EdgeStepFn>(kEdgeStepSite);
    const u32 o = Dword(kMapStartOffset) + U(y) * kRow + U(x); // esi (0x4a458a .. 0x4a4591)
    const u32 table = U(kind) * 96u + kTileSearchOffsets;      // 0x4a459f .. 0x4a45a5
    u32 bestY = U(y);    // [esp + 0x14]
    u32 bestX = U(x);    // [esp + 0x18]
    u32 bestD = o;       // [esp + 0x1c]: the offset from o of the tile kept (o itself until one is)
    s32 best = kNothingYet; // ebp
    u32 at = table;
    for (u32 i = 0;;) {
        u32 d = FixedDword(at); // 0x4a45b7
        if (d == 0) {      // 0x4a45bb
            Branch(0);
            break;
        }
        Branch(1);
        bool look = true;
        const u32 t = d + o;                                     // edx
        const s32 id = static_cast<s16>(FixedWord(t * 2u + kBuildingGrid)); // 0x4a45c4
        if (id == 0) {                                           // 0x4a45ce
            Branch(2);
        }
        else {
            Branch(3);
            const u16 type = BuildingTypeOf(id); // 0x4a45d8
            if (type == kTypeSkipped) {          // 0x4a45e4
                Branch(4);
                look = false;
            }
            else {
                Branch(5);
                bool moved = true;
                if (type == kTypeStepA) { // 0x4a45ee
                    Branch(6);
                }
                else {
                    Branch(7);
                    if (type != kTypeStepB) { // 0x4a45f4
                        Branch(8);
                        moved = false;
                    }
                    else {
                        Branch(9);
                    }
                }
                if (moved) {
                    d = U(step(EdgeStepObject(), S(t))) - o; // 0x4a45fc, 0x4a4601
                }
            }
        }
        if (look) {
            const u32 tile = d + o;
            const u32 terrain = FixedDword(tile * 4u + kTerrainGrid); // 0x4a4609
            if ((terrain & 0x40u) == 0) {                        // 0x4a4612
                Branch(10);
            }
            else {
                Branch(11);
                if ((terrain & 4u) != 0) { // 0x4a4617
                    Branch(12);
                }
                else {
                    Branch(13);
                    if (S(FixedDword(tile * 4u + kRoutingDistanceGrid)) <= 0) { // 0x4a4621
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        const u32 label = FixedByte(tile + kRegionLabels); // 0x4a4627
                        s32 place = kNoPreference;
                        for (u32 j = 0;;) {
                            if (Dword(kPreferredRegions + j * kPreferredStride) == label) { // 0x4a463a
                                Branch(16);
                                place = S(j);
                                break;
                            }
                            Branch(17);
                            ++j;
                            if (j < 10) { // 0x4a4646
                                Branch(18);
                                continue;
                            }
                            Branch(19);
                            break;
                        }
                        if (place >= best) { // 0x4a464e
                            Branch(20);
                        }
                        else {
                            Branch(21);
                            const u32 first = Dword(kMapStartOffset); // 0x4a4650
                            bestD = d;
                            best = place;
                            const s32 rel = S(d - first + o);
                            bestX = U(rel % S(kRow)); // 0x4a4669
                            bestY = U(rel / S(kRow)); // 0x4a466b .. 0x4a4682
                        }
                    }
                }
            }
        }
        ++i;
        at += 4u;
        if (i < kOffsetsPerKind) { // 0x4a46a1
            Branch(22);
            continue;
        }
        Branch(23);
        break;
    }
    if (best < kNothingYet) { // 0x4a46aa
        Branch(25);
        SetDword(kWalkY, bestY); // 0x4a46b8
        SetDword(kWalkX, bestX); // 0x4a46c4
        return S(bestD + o + 1u);
    }
    Branch(24);
    u32 kept = 0xffffffffu; // edx
    u32 smallest = 100000;  // ebx
    u32 col = U(x);         // ebp
    u32 row = U(y);         // [esp + 0x14] = ecx, which holds y here
    at = table;
    for (u32 i = 0;;) {
        const u32 d = FixedDword(at); // 0x4a46f3
        if (d == 0) {            // 0x4a46f7
            Branch(26);
            break;
        }
        Branch(27);
        const u32 t = d + o;                                       // edi
        const s32 distance = S(FixedDword(t * 4u + kRoutingDistanceGrid)); // 0x4a46fc
        if (distance <= 0) {                                       // 0x4a4705
            Branch(28);
        }
        else {
            Branch(29);
            if (distance >= S(smallest)) { // 0x4a4709
                Branch(30);
            }
            else {
                Branch(31);
                smallest = U(distance);
                const s32 rel = S(d - Dword(kMapStartOffset) + o); // 0x4a470d .. 0x4a471a
                col = U(rel % S(kRow));
                row = U(rel / S(kRow));
                kept = t;
            }
        }
        ++i;
        at += 4u;
        if (i < kOffsetsPerKind) { // 0x4a4754
            Branch(32);
            continue;
        }
        Branch(33);
        break;
    }
    if (S(kept) < 0) { // 0x4a4758
        Branch(34);
        return 0;
    }
    Branch(35);
    SetDword(kWalkX, col); // 0x4a475f
    SetDword(kWalkY, row); // 0x4a4767
    return S(kept + 1u);
}

// 0x4a37d0. The scan's row, column and tile are written after each tile is looked at (the next tile from the tile
// before any step 0x418b00 made); a row ends with the tile + x0 - x1 + 227 from where the row's last tile left it (from
// the row's first tile when the area has no column). Marks: 0, 1 x0 below 0 (0x4a3806); 2, 3 y0 below 0 (0x4a3812);
// 4, 5 x1 inside the width (0x4a381d); 6, 7 y1 inside the height (0x4a382b); 8, 9 no row (0x4a3882); 10, 11 no
// column (0x4a3890); 12, 13 no building (0x4a38a6); 14, 15 type 0x7e (0x4a38bc); 16, 17 not type 0x76 (0x4a38c2);
// 18, 19 not 0x40 alone of 0x44 in the terrain (0x4a38dc); 20, 21 the label at that place of the list (0x4a38f4);
// 22, 23 more of the list (0x4a3900); 24, 25 not better (0x4a390a); 26, 27 more columns (0x4a3964); 28, 29 more
// rows (0x4a3986); 30, 31 none found (0x4a3991).
int __cdecl RingBestTile(int x, int y, int size, int r)
{
    const EdgeStepFn step = core::site::Function<EdgeStepFn>(kEdgeStepSite);
    u32 x0 = U(x) - U(r);                   // 0x4a37e6
    u32 x1 = U(x) + U(size) + U(r) - 1u;    // 0x4a37e3, 0x4a37ec
    u32 y0 = U(y) - U(r);                   // 0x4a37f6
    u32 y1 = U(y) + U(size) + U(r) - 1u;    // 0x4a37f4, 0x4a37fa
    if (S(x0) >= 0) { // 0x4a3806
        Branch(0);
    }
    else {
        Branch(1);
        x0 = 0;
    }
    if (S(y0) >= 0) { // 0x4a3812
        Branch(2);
    }
    else {
        Branch(3);
        y0 = 0;
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x4a381d
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u;
    }
    const u32 height = Dword(kMapHeight);
    if (S(y1) < S(height)) { // 0x4a382b
        Branch(6);
    }
    else {
        Branch(7);
        y1 = height - 1u;
    }
    s32 best = kNothingYet; // [esp + 0x2c]
    u32 bestY = y0;         // [esp + 0x14]
    u32 row = y0;           // esi
    SetDword(kWalkY, row);  // 0x4a384e
    u32 tile = Dword(kMapStartOffset) + y0 * kRow + x0; // 0x4a3857 .. 0x4a3865
    SetDword(kWalkOffset, tile);                       // 0x4a3869
    const u32 rowStep = x0 - x1 + 0xe3u;               // 0x4a3867, 0x4a386e
    u32 bestX = x0;                                    // [esp + 0x10]
    u32 bestTile = tile;                               // [esp + 0x18]
    if (S(row) > S(y1)) { // 0x4a3882
        Branch(8);
        return 0;
    }
    Branch(9);
    for (;;) {
        u32 col = x0;          // edx
        SetDword(kWalkX, col); // 0x4a388a
        if (S(col) > S(x1)) {  // 0x4a3890
            Branch(10);
        }
        else {
            Branch(11);
            for (;;) {
                const u32 cell = tile; // ebp
                u32 t = tile;          // eax
                const s32 id = static_cast<s16>(FixedWord(t * 2u + kBuildingGrid)); // 0x4a3896
                if (id == 0) {                                                 // 0x4a38a6
                    Branch(12);
                }
                else {
                    Branch(13);
                    const u16 type = BuildingTypeOf(id); // 0x4a38b0
                    if (type == kTypeStepB) {            // 0x4a38bc
                        Branch(14);
                        t = U(step(EdgeStepObject(), S(t))); // 0x4a38ca
                    }
                    else {
                        Branch(15);
                        if (type != kTypeStepA) { // 0x4a38c2
                            Branch(16);
                        }
                        else {
                            Branch(17);
                            t = U(step(EdgeStepObject(), S(t))); // 0x4a38ca
                        }
                    }
                }
                if ((FixedDword(t * 4u + kTerrainGrid) & 0x44u) != 0x40u) { // 0x4a38cf .. 0x4a38dc
                    Branch(18);
                }
                else {
                    Branch(19);
                    const u32 label = FixedByte(t + kRegionLabels); // 0x4a38e5
                    s32 place = kNoPreference;
                    for (u32 j = 0;;) {
                        if (Dword(kPreferredRegions + j * kPreferredStride) == label) { // 0x4a38f4
                            Branch(20);
                            place = S(j);
                            break;
                        }
                        Branch(21);
                        ++j;
                        if (j < 5) { // 0x4a3900
                            Branch(22);
                            continue;
                        }
                        Branch(23);
                        break;
                    }
                    if (place >= best) { // 0x4a390a
                        Branch(24);
                    }
                    else {
                        Branch(25);
                        best = place;
                        bestTile = t;
                        const s32 rel = S(t - Dword(kMapStartOffset)); // 0x4a3910 .. 0x4a391c
                        bestX = U(rel % S(kRow));
                        bestY = U(rel / S(kRow));
                    }
                }
                tile = cell + 1u;           // 0x4a394b
                SetDword(kWalkY, row);      // 0x4a394e
                ++col;                      // 0x4a3954
                SetDword(kWalkOffset, tile); // 0x4a3957
                SetDword(kWalkX, col);      // 0x4a395e
                if (S(col) <= S(x1)) {      // 0x4a3964
                    Branch(26);
                    continue;
                }
                Branch(27);
                break;
            }
        }
        ++row;                       // 0x4a3976
        tile += rowStep;             // 0x4a3977
        SetDword(kWalkY, row);       // 0x4a397b
        SetDword(kWalkOffset, tile); // 0x4a3981
        if (S(row) <= S(y1)) {       // 0x4a3986
            Branch(28);
            continue;
        }
        Branch(29);
        break;
    }
    if (best >= kNothingYet) { // 0x4a3991
        Branch(30);
        return 0;
    }
    Branch(31);
    SetDword(kWalkY, bestY);        // 0x4a39a1
    SetDword(kWalkX, bestX);        // 0x4a39a7
    SetDword(kWalkOffset, bestTile); // 0x4a39ad
    return 1;
}

// 0x4a3fb0. The road access function's eax as it is.
int __cdecl RoadAccess4(int x, int y)
{
    return core::site::Function<RoadFn>(kRoadAccessSite)(x, y, 4); // 0x4a3fbc
}

// 0x5b0600. The size is read again before the second call. Marks: 0, 1 the first answer not 0 (0x5b061c); 2, 3 the
// direction not 0 (0x5b0624); 4, 5 the direction not 1 (0x5b0635); 6, 7 the second answer 0 (0x5b064b).
int __cdecl RoadAccessTwo(int x, int y, int direction)
{
    const RoadFn road = core::site::Function<RoadFn>(kRoadAccessSite);
    if (road(x, y, S(Dword(kRoadAccessStep))) != 0) { // 0x5b0600 .. 0x5b061c
        Branch(0);
        return 1;
    }
    Branch(1);
    int second = 0;
    if (direction == 0) { // 0x5b0624
        Branch(2);
        const u32 s = Dword(kRoadAccessStep);           // 0x5b0626
        second = road(x, S(s + U(y)), S(s));            // 0x5b0641
    }
    else {
        Branch(3);
        if (direction != 1) { // 0x5b0635
            Branch(4);
            return 0;
        }
        Branch(5);
        const u32 s = Dword(kRoadAccessStep); // 0x5b0637
        second = road(S(s + U(x)), y, S(s));  // 0x5b0641
    }
    if (second == 0) { // 0x5b064b
        Branch(6);
        return 0;
    }
    Branch(7);
    return 1;
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// The scan's row and column (one after the other), and its tile offset; none of them is in the saved game.
const Region kBestTileWrites[] = {{kWalkY, 8}};
const Region kRingWrites[] = {{kWalkY, 8}, {kWalkOffset, 4}};
// The two dwords the original's road access function writes (only when it finds a road).
const Region kRoadWrites[] = {{kRoadAccessResult, 8}};

const Callee kEdgeStepCallees[] = {Twice(kEdgeStepSite)};
const Callee kRoadCallees[] = {Twice(kRoadAccessSite)};

} // namespace

const Replaced kFindBestTile{"find_best_tile", 0x4a4560, {0x83, 0xec, 0x14, 0x8b, 0x4c, 0x24, 0x1c, 0x53}, Cdecl(3),
                             Stateful(&FindBestTile, kBestTileWrites), Calls(kEdgeStepCallees), Branches(36)};
const Replaced kRingBestTile{"ring_best_tile", 0x4a37d0, {0x83, 0xec, 0x14, 0x8b, 0x54, 0x24, 0x20, 0x8b}, Cdecl(4),
                             Stateful(&RingBestTile, kRingWrites), Calls(kEdgeStepCallees), Branches(32)};
const Replaced kRoadAccess4{"road_access_4", 0x4a3fb0, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04}, Cdecl(2),
                            Stateful(&RoadAccess4, kRoadWrites), Calls(kRoadCallees), Branches(0)};
const Replaced kRoadAccessTwo{"road_access_two", 0x5b0600, {0xa1, 0x68, 0x6d, 0x5f, 0x00, 0x56, 0x8b, 0x74}, Cdecl(3),
                              Stateful(&RoadAccessTwo, kRoadWrites), Calls(kRoadCallees), Branches(8)};

} // namespace zeus::reimpl
