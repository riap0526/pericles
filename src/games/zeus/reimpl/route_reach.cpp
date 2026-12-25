// The nine checks of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// whether one tile can be reached from another, written from its disassembly.
//
// The nine are one search written out nine times: they differ in the test a neighbour has to pass, and otherwise only
// in which registers hold what. Seven of them (0x5894f0 and the ones after it) are the same bytes but for the mask.
// So there is one search here that takes the rule, and every conditional jump of the original has a branch mark on
// each of its sides; the comment at a mark gives the address in 0x587fb0 (roads), and for the marks only the walls'
// rule has, the address in 0x58b7d0. The search always looks at its start first: no jump skips its loop, so the loop
// has no mark for "not entered".
//
// Every game variable is reached through At, with the game's addresses, the grids by an unchecked tile at the address
// itself (core/hook/site.h AtFixed), and the tile arithmetic is kept in 32 bits. No tile is checked against the
// table's ends, as in the original: the words the seven masks test end where the distances begin, and the distances
// where the queue begins, so a tile outside the table reads and writes those. The order of the reads and writes is
// the original's for that reason. eax is returned as the original leaves it (1 or 0, all 32 bits); ecx, edx and the
// flags are not reproduced (no call site reads them).
#include "games/zeus/reimpl/route_reach.h"

#include "core/hook/site.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

// At an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
s32 FixedSignedByte(u32 address)
{
    return static_cast<std::int8_t>(*AtFixed<volatile u8>(address));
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

constexpr u32 kRouteTiles = 0xcb10; // 228 rows of 228 tiles; also the places of the queue
constexpr s32 kRouteLast = 0xcb0f;
constexpr u32 kRouteRow = 0xe4;

// What a neighbour has to pass: the terrain of a road, any bit of a mask in the route bits, or a wall's byte.
struct Rule {
    enum Kind { kRoad, kBits, kWalls } kind;
    u32 mask; // kBits only
};

// What became of one neighbour, for the caller's marks.
enum class Step {
    kSeen,     // its distance was not 0
    kBlocked,  // the rule's test failed (the walls' first: the byte below 0)
    kAboveTwo, // the walls' byte above 2
    kQueued,   // in, and the queue's tail one further
    kWrapped,  // in, and the tail back at 0
};

// One neighbour of the tile looked at: in when its distance is still 0 and the rule lets it through; then its
// distance, then its place at the tail (read from memory after the distance is written). tail is eax, which the
// original keeps from the last neighbour that went in and compares with the head at the end of the round.
Step Neighbour(const Rule &rule, u32 tile, u32 distance, u32 &tail)
{
    if (FixedDword(tile * 4u + kRoutingDistanceGrid) != 0) {
        return Step::kSeen;
    }
    if (rule.kind == Rule::kRoad) {
        if ((FixedDword(tile * 4u + kTerrainGrid) & 0x1d7fdc0fu) != 0x800u) {
            return Step::kBlocked;
        }
    }
    else if (rule.kind == Rule::kBits) {
        if ((FixedWord(tile * 2u + kRoutingBits) & rule.mask) == 0) {
            return Step::kBlocked;
        }
    }
    else {
        const s32 wall = FixedSignedByte(tile + kRoutingWalls);
        if (wall < 0) {
            return Step::kBlocked;
        }
        if (wall > 2) {
            return Step::kAboveTwo;
        }
    }
    SetFixedDword(tile * 4u + kRoutingDistanceGrid, distance);
    tail = Dword(kRoutingTail);
    SetFixedDword(tail * 4u + kRoutingQueue, tile);
    ++tail;
    SetDword(kRoutingTail, tail);
    if (S(tail) <= kRouteLast) {
        return Step::kQueued;
    }
    tail = 0;
    SetDword(kRoutingTail, 0);
    return Step::kWrapped;
}

// The search. Marks 0 .. 33 for every rule; 34 .. 41 only with the walls' rule (its upper limit).
int Reach(const Rule &rule, int x1, int y1, int x2, int y2)
{
    const bool walls = rule.kind == Rule::kWalls;
    for (u32 i = 0; i < kRouteTiles; ++i) { // 0x587fbf: all of it cleared
        SetFixedDword(kRoutingDistanceGrid + i * 4u, 0);
    }
    SetDword(kRoutingFlag, 1);                                             // 0x587fc9
    const u32 start = Dword(kMapStartOffset) + U(y1) * kRouteRow + U(x1);  // 0x587fd3 .. 0x587fea
    const u32 searches = Dword(kRoutingSearchCount);                       // 0x587fe4
    SetDword(kRoutingDestOffset, start);                                        // 0x587fed
    SetDword(kRoutingSearchCount, searches + 1u);                          // 0x587ff2
    SetFixedDword(start * 4u + kRoutingDistanceGrid, 1);                        // 0x587ff8
    SetDword(kRoutingQueue, Dword(kRoutingDestOffset));                         // 0x588003, 0x588009
    SetDword(kRoutingHead, 0);                                             // 0x58801d
    SetDword(kRoutingTail, 1);                                             // 0x588023
    const u32 target = Dword(kMapStartOffset) + U(y2) * kRouteRow + U(x2); // 0x58802b .. 0x58803b
    u32 tail = 1;
    for (;;) {
        const u32 at = FixedDword(Dword(kRoutingHead) * 4u + kRoutingQueue); // 0x58803d
        if (at == target) {                                             // 0x588046
            Branch(0);
            break;
        }
        Branch(1);
        const u32 distance = FixedDword(at * 4u + kRoutingDistanceGrid) + 1u; // 0x58804c, 0x588059
        // North: the distance 0x588063, the rule 0x588078 (walls 0x58b88d, 0x58b892), the tail 0x588098.
        switch (Neighbour(rule, at - kRouteRow, distance, tail)) {
        case Step::kSeen:
            Branch(2);
            break;
        case Step::kBlocked:
            Branch(3);
            Branch(4);
            break;
        case Step::kAboveTwo:
            Branch(3);
            Branch(34);
            Branch(35);
            break;
        case Step::kQueued:
            Branch(3);
            if (walls) {
                Branch(34);
            }
            Branch(5);
            Branch(6);
            break;
        case Step::kWrapped:
            Branch(3);
            if (walls) {
                Branch(34);
            }
            Branch(5);
            Branch(7);
            break;
        }
        // East: 0x5880ad, 0x5880c2 (walls 0x58b8d1, 0x58b8d6), 0x5880e2.
        switch (Neighbour(rule, at + 1u, distance, tail)) {
        case Step::kSeen:
            Branch(8);
            break;
        case Step::kBlocked:
            Branch(9);
            Branch(10);
            break;
        case Step::kAboveTwo:
            Branch(9);
            Branch(36);
            Branch(37);
            break;
        case Step::kQueued:
            Branch(9);
            if (walls) {
                Branch(36);
            }
            Branch(11);
            Branch(12);
            break;
        case Step::kWrapped:
            Branch(9);
            if (walls) {
                Branch(36);
            }
            Branch(11);
            Branch(13);
            break;
        }
        // South: 0x5880fa, 0x58810f (walls 0x58b918, 0x58b91d), 0x58812f.
        switch (Neighbour(rule, at + kRouteRow, distance, tail)) {
        case Step::kSeen:
            Branch(14);
            break;
        case Step::kBlocked:
            Branch(15);
            Branch(16);
            break;
        case Step::kAboveTwo:
            Branch(15);
            Branch(38);
            Branch(39);
            break;
        case Step::kQueued:
            Branch(15);
            if (walls) {
                Branch(38);
            }
            Branch(17);
            Branch(18);
            break;
        case Step::kWrapped:
            Branch(15);
            if (walls) {
                Branch(38);
            }
            Branch(17);
            Branch(19);
            break;
        }
        // West: 0x588141, 0x588156 (walls 0x58b959, 0x58b95e), 0x588177.
        switch (Neighbour(rule, at - 1u, distance, tail)) {
        case Step::kSeen:
            Branch(20);
            break;
        case Step::kBlocked:
            Branch(21);
            Branch(22);
            break;
        case Step::kAboveTwo:
            Branch(21);
            Branch(40);
            Branch(41);
            break;
        case Step::kQueued:
            Branch(21);
            if (walls) {
                Branch(40);
            }
            Branch(23);
            Branch(24);
            break;
        case Step::kWrapped:
            Branch(21);
            if (walls) {
                Branch(40);
            }
            Branch(23);
            Branch(25);
            break;
        }
        u32 head = Dword(kRoutingHead) + 1u; // 0x588180
        SetDword(kRoutingHead, head);        // 0x58818d
        if (S(head) <= kRouteLast) {         // 0x588193
            Branch(26);
        }
        else {
            Branch(27);
            head = 0;
            SetDword(kRoutingHead, 0); // 0x588197
        }
        if (head != tail) { // 0x58819f
            Branch(28);
            continue;
        }
        Branch(29);
        break;
    }
    if (S(target) < 0) { // 0x5881a7
        Branch(30);
        return 0;
    }
    Branch(31);
    if (FixedDword(target * 4u + kRoutingDistanceGrid) == 0) { // 0x5881b2
        Branch(32);
        return 0;
    }
    Branch(33);
    return 1;
}

} // namespace

// 0x587fb0. Marks: 0, 1 the target reached; 2 .. 25 the four neighbours; 26, 27 the head wrapped; 28, 29 the queue
// empty; 30 .. 33 the target's end tests.
int __cdecl RouteReachRoad(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kRoad, 0}, x1, y1, x2, y2);
}

// 0x5894f0, the mask at 0x589513; the marks as RouteReachRoad's, here and in the six after it.
int __cdecl RouteReachMask11c(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x11c}, x1, y1, x2, y2);
}

// 0x5896f0, the mask at 0x589713.
int __cdecl RouteReachMask15c(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x15c}, x1, y1, x2, y2);
}

// 0x589ae0, the mask at 0x589b03.
int __cdecl RouteReachMask200(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x200}, x1, y1, x2, y2);
}

// 0x589ed0, the mask at 0x589ef3.
int __cdecl RouteReachMask13c(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x13c}, x1, y1, x2, y2);
}

// 0x58a0d0, the mask at 0x58a0f3.
int __cdecl RouteReachMask12c(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x12c}, x1, y1, x2, y2);
}

// 0x58a2d0, the mask at 0x58a2f3.
int __cdecl RouteReachMask19c(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x19c}, x1, y1, x2, y2);
}

// 0x58a6c0, the mask at 0x58a6e3.
int __cdecl RouteReachMask10c(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kBits, 0x10c}, x1, y1, x2, y2);
}

// 0x58b7d0. The marks of RouteReachRoad, with 4, 10, 16 and 22 for a byte below 0, and 34 .. 41 its upper
// limit (north, east, south, west: the byte not below 0; above 2).
int __cdecl RouteReachWalls(int x1, int y1, int x2, int y2)
{
    return Reach({Rule::kWalls, 0}, x1, y1, x2, y2);
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

// The distances (with a row of 228 dwords either side: the original writes there for a neighbour of a tile on the
// table's first or last row that its rule lets through), the queue, and the search's numbers.
const Region kReachWrites[] = {{kRoutingDistanceGrid - kRouteRow * 4, (kRouteTiles + 2 * kRouteRow) * 4},
                               {kRoutingQueue, kRouteTiles * 4},
                               {kRoutingSearchCount, 4},
                               {kRoutingDestOffset, 12},
                               {kRoutingFlag, 4}};

} // namespace

const Replaced kRouteReachRoad{"route_reach_road", 0x587fb0, {0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, Cdecl(4),
                               Stateful(&RouteReachRoad, kReachWrites), Branches(34)};
const Replaced kRouteReachMask11c{"route_reach_mask_11c", 0x5894f0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask11c, kReachWrites), Branches(34)};
const Replaced kRouteReachMask15c{"route_reach_mask_15c", 0x5896f0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask15c, kReachWrites), Branches(34)};
const Replaced kRouteReachMask200{"route_reach_mask_200", 0x589ae0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask200, kReachWrites), Branches(34)};
const Replaced kRouteReachMask13c{"route_reach_mask_13c", 0x589ed0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask13c, kReachWrites), Branches(34)};
const Replaced kRouteReachMask12c{"route_reach_mask_12c", 0x58a0d0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask12c, kReachWrites), Branches(34)};
const Replaced kRouteReachMask19c{"route_reach_mask_19c", 0x58a2d0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask19c, kReachWrites), Branches(34)};
const Replaced kRouteReachMask10c{"route_reach_mask_10c", 0x58a6c0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                  Cdecl(4), Stateful(&RouteReachMask10c, kReachWrites), Branches(34)};
const Replaced kRouteReachWalls{"route_reach_walls", 0x58b7d0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, Cdecl(4),
                                Stateful(&RouteReachWalls, kReachWrites), Branches(42)};

} // namespace zeus::reimpl
