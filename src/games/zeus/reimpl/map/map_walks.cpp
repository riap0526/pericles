// Three walks over the map's tiles of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. The map's
// grids and its rows' numbers do not move and are indexed without a check: they are read and written at their own
// place (core/hook/site.h AtFixed). The buildings are counted from where their table is now. ecx, edx and the flags
// are not reproduced.
#include "games/zeus/reimpl/map/map_walks.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/tile_search.h"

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

u16 Word(u32 address)
{
    return *At<volatile u16>(address);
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
void SetFixedByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(FixedWord(address));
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

using TwoFn = int(__cdecl *)(int a, int b);
using FourFn = int(__cdecl *)(int a, int b, int c, int d);
using AddFn = int(__cdecl *)(int x, int y, int size, int value, int every, int step, int rings);
using SelfOneFn = int(__thiscall *)(void *self, int a);

constexpr DWORD kRowStarts = 0xda24b0; // dword a row: the grid offset of its first tile
constexpr DWORD kRowEnds = 0xda2840;   // dword a row, signed: the column after its last tile
constexpr DWORD kRowFirsts = 0xda2bd0; // dword a row, signed: the column of its first tile
constexpr u32 kTiles = 0xcb10;         // 228 rows of 228 tiles; also the places of the queue
constexpr s32 kLast = 0xcb0f;
constexpr u32 kRow = 0xe4;
constexpr u32 kType = 0x10;            // word of a building

// The four values of a type, then the rings around the tile.
void AddType(s32 x, s32 y, s32 type)
{
    const TwoFn value = core::site::Function<TwoFn>(kBuildingCostSite);
    const s32 first = value(type, 1);
    const s32 every = value(type, 2);
    const s32 step = value(type, 3);
    const s32 rings = value(type, 4);
    core::site::Function<AddFn>(kDesirabilityAddBySizeSite)(x, y, 1, first, every, step, rings);
}

// What the original did with one neighbour of the flood; each jump's side is marked where the neighbour is.
struct Step {
    bool seen = false;    // it has a distance
    bool blocked = false; // none of the mask's bits
    bool open = false;    // no terrain bit 0x10000000: nothing asked
    bool refused = false; // the building there is no orchard's tree
    bool inside = false;  // the queue's tail did not wrap
};

// tail is eax, which the original keeps from the last neighbour that went in or was refused.
Step Neighbour(u32 tile, u32 distance, u32 &tail)
{
    Step s;
    if (FixedDword(tile * 4u + kRoutingDistanceGrid) != 0) {
        s.seen = true;
        return s;
    }
    if ((FixedWord(tile * 2u + kRoutingBits) & 0x13du) == 0) {
        s.blocked = true;
        return s;
    }
    if ((FixedDword(tile * 4u + kTerrainGrid) & 0x10000000u) == 0) {
        s.open = true;
    }
    else {
        const s32 building = FixedSignedWord(tile * 2u + kBuildingGrid);
        // The object the callers hand on is not read.
        void *const object = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xdb68aau));
        if ((U(core::reimpl::Function<SelfOneFn>(kBuildingIsOrchardTree)(object, building)) & 0xffu) == 0) {
            s.refused = true;
            tail = Dword(kRoutingTail);
            return s;
        }
    }
    SetFixedDword(tile * 4u + kRoutingDistanceGrid, distance);
    tail = Dword(kRoutingTail);
    SetFixedDword(tail * 4u + kRoutingQueue, tile);
    ++tail;
    SetDword(kRoutingTail, tail);
    if (S(tail) <= kLast) {
        s.inside = true;
        return s;
    }
    tail = 0;
    SetDword(kRoutingTail, 0);
    return s;
}

} // namespace

const core::site::Site kDesirabilityAddBySizeSite{"desirability_add_by_size", 0x4a4bf0,
                                                  {0x8b, 0x44, 0x24, 0x0c, 0x56, 0x85, 0xc0, 0x57}};

// 0x493c80. Marks: 0, 1 no rows (0x493c8d); 2, 3 no tile in the row (0x493cb1); 4, 5 no building (0x493cdc); 6, 7 type
// 0x7e (0x493cf6); 8, 9 not 0x76 (0x493cfc); 10, 11 the bit 0x80 not set (0x493d4c); 12, 13 no terrain bit 2
// (0x493d51); 14, 15 no terrain bit 0x20 (0x493d9f); 16, 17 no terrain bit 0x1000 (0x493df2); 18, 19 more tiles
// (0x493e2e); 20, 21 more rows (0x493e3c).
int __cdecl DesirabilityUpdateTerrain()
{
    s32 height = S(Dword(kMapHeight)); // 0x493c80
    if (height <= 0) {                 // 0x493c8d
        Branch(0);
        return height;
    }
    Branch(1);
    const u32 table = kBuildingTable;
    for (s32 y = 0;;) {
        s32 x = S(FixedDword(kRowFirsts + U(y) * 4));       // 0x493c96
        const s32 end = S(FixedDword(kRowEnds + U(y) * 4)); // 0x493c9d
        u32 tile = FixedDword(kRowStarts + U(y) * 4);       // 0x493ca4
        if (x >= end) {                                           // 0x493cb1
            Branch(2);
        }
        else {
            Branch(3);
            for (;;) {
                const s32 building = FixedSignedWord(kBuildingGrid + tile * 2); // 0x493cd7
                bool own = false;
                s32 type = 0;
                if (building == 0) { // 0x493cdc
                    Branch(4);
                }
                else {
                    Branch(5);
                    type = static_cast<s16>(Word(table + U(building) * kBuildingTable.size + kType)); // 0x493cea
                    if (type == 0x7e) {                                                               // 0x493cf6
                        Branch(6);
                        own = true;
                    }
                    else {
                        Branch(7);
                        if (type != 0x76) { // 0x493cfc
                            Branch(8);
                        }
                        else {
                            Branch(9);
                            own = true;
                        }
                    }
                }
                if (own) {
                    AddType(x, y, type); // 0x493cfe .. 0x493d43
                }
                else {
                    const u8 bits = FixedByte(kBitfieldsGrid + tile); // 0x493d48
                    if ((bits & 0x80u) == 0) {                        // 0x493d4c
                        Branch(10);
                        const u32 terrain = FixedDword(kTerrainGrid + tile * 4); // 0x493d9b
                        if ((terrain & 0x20u) == 0) {                            // 0x493d9f
                            Branch(14);
                            if ((terrain & 0x1000u) == 0) { // 0x493df2
                                Branch(16);
                            }
                            else {
                                Branch(17);
                                core::site::Function<AddFn>(kDesirabilityAddBySizeSite)(x, y, 1, -2, 1, 1, 2); // 0x493e00
                            }
                        }
                        else {
                            Branch(15);
                            AddType(x, y, 0x80); // 0x493da1 .. 0x493ded
                        }
                    }
                    else {
                        Branch(11);
                        if ((FixedByte(kTerrainGrid + tile * 4) & 2u) == 0) { // 0x493d51
                            Branch(12);
                            SetFixedByte(kBitfieldsGrid + tile, static_cast<u8>(bits & 0x7fu)); // 0x493d97
                        }
                        else {
                            Branch(13);
                            AddType(x, y, 2); // 0x493d53 .. 0x493d93
                        }
                    }
                }
                ++x;
                ++tile;
                if (x < end) { // 0x493e2e
                    Branch(18);
                    continue;
                }
                Branch(19);
                break;
            }
        }
        height = S(Dword(kMapHeight)); // 0x493e34
        ++y;
        if (y < height) { // 0x493e3c
            Branch(20);
            continue;
        }
        Branch(21);
        return height;
    }
}

// 0x588d30. The start, like the target, is not checked: a start outside the map is written where it falls, as in the
// original, and the queue's first place is read back from memory after it. Marks: 0, 1 the target taken (0x588dc1); 2
// .. 11 the neighbour to the north: a distance already (0x588dde), no bit (0x588dea), no orchard bit (0x588df7), no
// orchard's tree (0x588e0e), the tail not wrapped (0x588e2e); 12 .. 21 east (0x588e4a, 0x588e56, 0x588e63, 0x588e7a,
// 0x588e9a); 22 .. 31 south (0x588eb9, 0x588ec5, 0x588ed2, 0x588ee9, 0x588f09); 32 .. 41 west (0x588f22, 0x588f2e,
// 0x588f3b, 0x588f52, 0x588f73); 42, 43 the head not wrapped (0x588f96); 44, 45 more in the queue (0x588fa2); 46, 47
// the target's offset below 0 (0x588faa); 48, 49 not reached (0x588fb5).
int __cdecl FloodReach13d(int x1, int y1, int x2, int y2)
{
    for (u32 i = 0; i < kTiles; ++i) { // 0x588d45
        SetFixedDword(kRoutingDistanceGrid + i * 4u, 0);
    }
    SetDword(kRoutingFlag, 1);                                         // 0x588d4f
    const u32 start = Dword(kMapStartOffset) + U(y1) * kRow + U(x1); // 0x588d5e .. 0x588d6c
    const u32 searches = Dword(kRoutingSearchCount);                   // 0x588d66
    SetDword(kRoutingDestOffset, start);                               // 0x588d6f
    SetDword(kRoutingSearchCount, searches + 1u);                      // 0x588d74
    SetFixedDword(start * 4u + kRoutingDistanceGrid, 1);               // 0x588d7a
    SetDword(kRoutingQueue, Dword(kRoutingDestOffset));                // 0x588d81, 0x588d87
    u32 head = 0, tail = 1;                                            // edx, eax
    SetDword(kRoutingHead, head);                                      // 0x588d98
    SetDword(kRoutingTail, tail);                                      // 0x588d9e
    const u32 target = Dword(kMapStartOffset) + U(y2) * kRow + U(x2); // 0x588da6 .. 0x588db6
    for (;;) {
        const u32 at = FixedDword(head * 4u + kRoutingQueue); // 0x588db8
        if (at == target) {                                   // 0x588dc1
            Branch(0);
            break;
        }
        Branch(1);
        const u32 distance = FixedDword(at * 4u + kRoutingDistanceGrid) + 1u; // 0x588dc7
        const Step north = Neighbour(at - kRow, distance, tail);              // 0x588dce .. 0x588e39
        if (north.seen) {
            Branch(2);
        }
        else {
            Branch(3);
            if (north.blocked) {
                Branch(4);
            }
            else {
                Branch(5);
                if (north.open) {
                    Branch(6);
                }
                else {
                    Branch(7);
                    if (north.refused) {
                        Branch(8);
                    }
                    else {
                        Branch(9);
                    }
                }
                if (!north.refused) {
                    if (north.inside) {
                        Branch(10);
                    }
                    else {
                        Branch(11);
                    }
                }
            }
        }
        const Step east = Neighbour(at + 1u, distance, tail); // 0x588e3e .. 0x588ea5
        if (east.seen) {
            Branch(12);
        }
        else {
            Branch(13);
            if (east.blocked) {
                Branch(14);
            }
            else {
                Branch(15);
                if (east.open) {
                    Branch(16);
                }
                else {
                    Branch(17);
                    if (east.refused) {
                        Branch(18);
                    }
                    else {
                        Branch(19);
                    }
                }
                if (!east.refused) {
                    if (east.inside) {
                        Branch(20);
                    }
                    else {
                        Branch(21);
                    }
                }
            }
        }
        const Step south = Neighbour(at + kRow, distance, tail); // 0x588eaa .. 0x588f14
        if (south.seen) {
            Branch(22);
        }
        else {
            Branch(23);
            if (south.blocked) {
                Branch(24);
            }
            else {
                Branch(25);
                if (south.open) {
                    Branch(26);
                }
                else {
                    Branch(27);
                    if (south.refused) {
                        Branch(28);
                    }
                    else {
                        Branch(29);
                    }
                }
                if (!south.refused) {
                    if (south.inside) {
                        Branch(30);
                    }
                    else {
                        Branch(31);
                    }
                }
            }
        }
        const Step west = Neighbour(at - 1u, distance, tail); // 0x588f19 .. 0x588f7e
        if (west.seen) {
            Branch(32);
        }
        else {
            Branch(33);
            if (west.blocked) {
                Branch(34);
            }
            else {
                Branch(35);
                if (west.open) {
                    Branch(36);
                }
                else {
                    Branch(37);
                    if (west.refused) {
                        Branch(38);
                    }
                    else {
                        Branch(39);
                    }
                }
                if (!west.refused) {
                    if (west.inside) {
                        Branch(40);
                    }
                    else {
                        Branch(41);
                    }
                }
            }
        }
        head = Dword(kRoutingHead) + 1u; // 0x588f83
        SetDword(kRoutingHead, head);    // 0x588f90
        if (S(head) <= kLast) {          // 0x588f96
            Branch(42);
        }
        else {
            Branch(43);
            head = 0;
            SetDword(kRoutingHead, 0); // 0x588f9a
        }
        if (head != tail) { // 0x588fa2
            Branch(44);
            continue;
        }
        Branch(45);
        break;
    }
    if (S(target) < 0) { // 0x588faa
        Branch(46);
        return 0;
    }
    Branch(47);
    if (FixedDword(target * 4u + kRoutingDistanceGrid) == 0) { // 0x588fb5
        Branch(48);
        return 0;
    }
    Branch(49);
    return 1;
}

// 0x4a39d0. Marks: 0, 1 rings below 0 (0x4a39dc); 2, 3 found (0x4a39f8); 4, 5 more rings (0x4a3a01).
int __cdecl NearestRingTile(int x, int y, int size, int rings)
{
    if (rings < 0) { // 0x4a39dc
        Branch(0);
        return 0;
    }
    Branch(1);
    for (s32 ring = 0;;) {
        if (core::reimpl::Function<FourFn>(kRingBestTile)(x, y, size, ring) != 0) { // 0x4a39f8
            Branch(2);
            return 1;
        }
        Branch(3);
        ++ring;
        if (ring <= rings) { // 0x4a3a01
            Branch(4);
            continue;
        }
        Branch(5);
        return 0;
    }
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

// The bits of the tiles, and what 0x4a4bf0 writes: the desirability (with a tile left free on every side of the six
// map sizes, the rings end within the grid) and the tile it works on.
const Region kTerrainWrites[] = {{kBitfieldsGrid, kTiles}, {kDesirabilityGrid, kTiles}, {kWalkOffset, 4}};
// As the other floods (route_flood.cpp): the distances with a row of 228 dwords either side, the queue, the numbers.
const Region kReachWrites[] = {{kRoutingDistanceGrid - kRow * 4, (kTiles + 2 * kRow) * 4},
                               {kRoutingQueue, kTiles * 4},
                               {kRoutingSearchCount, 4},
                               {kRoutingDestOffset, 12},
                               {kRoutingFlag, 4}};
// What 0x4a37d0 declares.
const Region kNearestWrites[] = {{kWalkY, 8}, {kWalkOffset, 4}};

const Callee kTerrainCallees[] = {Twice(kBuildingCostSite), Twice(kDesirabilityAddBySizeSite)};
const Callee kReachCallees[] = {Ours(kBuildingIsOrchardTree)};
const Callee kNearestCallees[] = {Ours(kRingBestTile)};

} // namespace

const Replaced kDesirabilityUpdateTerrain{"desir_terrain", 0x493c80, {0xa1, 0x7c, 0x2f, 0xda, 0x00, 0x83, 0xec, 0x18},
                                          Cdecl(0), Stateful(&DesirabilityUpdateTerrain, kTerrainWrites),
                                          Calls(kTerrainCallees), Branches(22)};
const Replaced kFloodReach13d{"reach_13d", 0x588d30, {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}, Cdecl(4),
                              Stateful(&FloodReach13d, kReachWrites), Calls(kReachCallees), Branches(50)};
const Replaced kNearestRingTile{"nearest_ring", 0x4a39d0, {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x33}, Cdecl(4),
                                Stateful(&NearestRingTile, kNearestWrites), Calls(kNearestCallees), Branches(6)};

} // namespace zeus::reimpl
