// The way of an enemy army over the map, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x502ba0, 0x502eb0,
// 0x502ee0, 0x587b80, 0x58bbe0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken; the odd one after 0x502dc0 and 0x5030a2, which never jump and have one mark), reads and writes have
// the original's width, order and number, and eax is returned whole. The grids are not checked, as in the original: a
// tile outside them reads and writes what lies next to them, so they are reached at the address itself
// (core/hook/site.h AtFixed) and the order of the reads and writes is the original's. ecx, edx and the flags are not
// reproduced.
#include "games/zeus/reimpl/map/enemy_routes.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building/model_queries.h"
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
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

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

// Signed byte a tile: how an enemy gets over it. 0 to 5 can be walked on (0 and 2 at the plain cost, 5, 1, 3 and 4
// dearer), -1 and -2 cannot; every tile outside the map is -1.
constexpr DWORD kEnemyGrid = 0x1046820;
constexpr DWORD kEnemyBuildingGrid = 0xd26e98; // word a tile, signed: the building on it
constexpr DWORD kEnemySouthOffset = 0x5d9414;  // dword in the exe's data, 228: the tile below, as the search by cost adds it
constexpr DWORD kEnemyFloodCount = 0x102d1c8;  // dword: one more at each search of this kind; in the saved game
constexpr DWORD kEnemyAnyTarget = 0x10df2c4;   // dword: 1 while the last search holds whatever the target is
constexpr DWORD kEnemyLastX1 = 0x10df2c8;      // four dwords: the last search's start and target
constexpr DWORD kEnemyLastY1 = 0x10df2cc;
constexpr DWORD kEnemyLastX2 = 0x10df2d0;
constexpr DWORD kEnemyLastY2 = 0x10df2d4;
constexpr DWORD kEnemyNoReuse = 0x10df2d8;     // byte: not 0, the last search is never used again (nothing clears it)

constexpr DWORD kMapWide = 0xda2f78, kMapHigh = 0xda2f7c; // dwords
constexpr DWORD kMapBorder = 0xda2f84;                    // dword: the tiles of a row outside the map
constexpr DWORD kTerrainStage = 0xcb4b08;                 // byte a tile
constexpr u32 kBldType = 0x10;                            // word, signed
constexpr u32 kModels = 0xfe5100;                         // the object of the three methods

using NoneFn = int(__cdecl *)();
using FourFn = int(__cdecl *)(int a, int b, int c, int d);
using SixFn = int(__cdecl *)(int a, int b, int c, int d, int e, int f);
using SelfOneFn = int(__thiscall *)(void *self, int a);
void *Object(u32 address) // an object of the game as a method's this
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

constexpr u32 kTiles = 0xcb10; // 228 rows of 228 tiles; also the places of the queue
constexpr s32 kLast = 0xcb0f;
constexpr u32 kRow = 0xe4;

// At an address that is never moved.
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
void SetFixedByte(u32 address, u32 v)
{
    *AtFixed<volatile u8>(address) = static_cast<u8>(v);
}
s32 FixedSignedByte(u32 address)
{
    return *AtFixed<volatile s8>(address);
}
s32 FixedSignedWord(u32 address)
{
    return *AtFixed<volatile s16>(address);
}

// The grids and the queue by a tile or a place nobody has checked.
u32 Distance(u32 tile)
{
    return FixedDword(tile * 4u + kRoutingDistanceGrid);
}
void SetDistance(u32 tile, u32 v)
{
    SetFixedDword(tile * 4u + kRoutingDistanceGrid, v);
}
u32 Queued(u32 place)
{
    return FixedDword(place * 4u + kRoutingQueue);
}
void SetQueued(u32 place, u32 tile)
{
    SetFixedDword(place * 4u + kRoutingQueue, tile);
}
// How an enemy gets over the tile, and the building on it: both signed.
s32 WayAt(u32 tile)
{
    return FixedSignedByte(tile + kEnemyGrid);
}
s32 BuildingOn(u32 tile)
{
    return FixedSignedWord(tile * 2u + kEnemyBuildingGrid);
}

// What became of one neighbour, for the caller's marks.
struct Step {
    bool seen;    // its distance was not 0
    s32 way;      // the tile's byte in the enemies' grid
    bool queued;  // in
    bool wrapped; // and the queue's tail back at 0
};

// The tile at the queue's tail, which goes one further, back to 0 after the last place. True when it went back.
bool Push(u32 tile, u32 &tail)
{
    tail = Dword(kRoutingTail);
    SetQueued(tail, tile);
    ++tail;
    SetDword(kRoutingTail, tail);
    if (S(tail) <= kLast) {
        return false;
    }
    tail = 0;
    SetDword(kRoutingTail, 0);
    return true;
}

// What a way of 0 .. 5 costs on top of the step itself.
u32 Extra(s32 way)
{
    switch (way) {
    case 3: return 0x28;
    case 4: return 0x3c;
    case 1: return 0x0a;
    case 5: return 2;
    default: return 0;
    }
}

// One neighbour in the search by cost.
Step Weighted(u32 tile, u32 distance, u32 &tail)
{
    if (Distance(tile) != 0) {
        return {true, 0, false, false};
    }
    const s32 way = WayAt(tile);
    if (way < 0 || way >= 6) {
        return {false, way, false, false};
    }
    SetDistance(tile, Extra(way) + distance);
    return {false, way, true, Push(tile, tail)};
}
// The one below: its offset is read from memory, once more after the distance is written.
Step WeightedSouth(u32 at, u32 distance, u32 &tail)
{
    const u32 tile = Dword(kEnemySouthOffset) + at; // 0x5031f9
    if (Distance(tile) != 0) {
        return {true, 0, false, false};
    }
    const s32 way = WayAt(tile);
    if (way < 0 || way >= 6) {
        return {false, way, false, false};
    }
    SetDistance(tile, Extra(way) + distance);
    const u32 again = Dword(kEnemySouthOffset) + at; // 0x503254
    return {false, way, true, Push(again, tail)};
}
// One neighbour in the search through a building.
Step Through(u32 tile, u32 distance, s32 through, u32 &tail)
{
    if (Distance(tile) != 0) {
        return {true, 0, false, false};
    }
    const s32 way = WayAt(tile);
    if (way != 0 && way != 2) {
        if (way != 1) {
            return {false, way, false, false};
        }
        if (BuildingOn(tile) != through) {
            return {false, way, false, false};
        }
    }
    SetDistance(tile, distance);
    return {false, way, true, Push(tile, tail)};
}

// 0x503013 .. 0x503317: the cheapest tile of the queue next (the first of those that cost the same), until it is the
// target, limit tiles have been taken or none is left.
void SearchByCost(u32 target, s32 limit)
{
    u32 tail = 1; // eax: the queue's tail, from the last tile put in
    s32 last = 0; // what the tile taken last cost
    s32 taken = 0;
    for (;;) {
        u32 head = Dword(kRoutingHead); // 0x503013
        u32 best = head;
        s32 cost = S(Distance(Queued(best))); // 0x50301f, 0x503026
        if (cost <= last) {                   // 0x50302f
            Branch(22);
        }
        else {
            Branch(23);
            u32 place = head + 1u;
            if (S(tail) > S(head)) { // 0x50303a
                Branch(25);
                if (S(place) >= S(tail)) { // 0x50303e
                    Branch(26);
                }
                else {
                    Branch(27);
                    for (;;) {
                        const s32 other = S(Distance(Queued(place))); // 0x50304b
                        if (other >= cost) {                          // 0x503056
                            Branch(28);
                        }
                        else {
                            Branch(29);
                            best = place;
                            cost = other;
                            if (other <= last) { // 0x503060
                                Branch(30);
                                break;
                            }
                            Branch(31);
                        }
                        ++place;
                        if (S(place) < S(tail)) { // 0x503068
                            Branch(32);
                            continue;
                        }
                        Branch(33);
                        break;
                    }
                }
            }
            else {
                Branch(24);
                bool found = false;
                if (S(place) > kLast) { // 0x503072
                    Branch(34);
                }
                else {
                    Branch(35);
                    for (;;) {
                        const s32 other = S(Distance(Queued(place))); // 0x50307b
                        if (other >= cost) {                          // 0x503086
                            Branch(36);
                        }
                        else {
                            Branch(37);
                            best = place;
                            cost = other;
                            if (other <= last) { // 0x503090
                                Branch(38);
                                found = true;
                                break;
                            }
                            Branch(39);
                        }
                        ++place;
                        if (S(place) <= kLast) { // 0x50309c, by the address of the place
                            Branch(40);
                            continue;
                        }
                        Branch(41);
                        break;
                    }
                }
                // 0x5030a2 never jumps: only a tile that costs more than the last one gets here (0x50302f), and one
                // found that does not has left at 0x503090.
                if (!found && cost > last) {
                    Branch(42);
                    if (S(tail) <= 0) { // 0x5030a8
                        Branch(43);
                    }
                    else {
                        Branch(44);
                        u32 from = 0;
                        for (;;) {
                            const s32 other = S(Distance(Queued(from))); // 0x5030af
                            if (other >= cost) {                         // 0x5030ba
                                Branch(45);
                            }
                            else {
                                Branch(46);
                                best = from;
                                cost = other;
                            }
                            ++from;
                            if (S(from) < S(tail)) { // 0x5030c6
                                Branch(47);
                                continue;
                            }
                            Branch(48);
                            break;
                        }
                    }
                }
            }
            head = Dword(kRoutingHead); // 0x5030c8
            last = cost;
        }
        const u32 at = Queued(best); // 0x5030d2
        if (best == head) {          // 0x5030db
            Branch(49);
        }
        else {
            Branch(50);
            SetQueued(best, Queued(head)); // 0x5030dd
        }
        if (at == target) { // 0x5030ef
            Branch(51);
            return;
        }
        Branch(52);
        ++taken;
        if (taken > limit) { // 0x5030fc
            Branch(53);
            return;
        }
        Branch(54);
        const u32 distance = Distance(at) + 1u; // 0x503102, 0x50310f
        // North: its distance 0x503119, the way there 0x503123, 0x503128, its kind 0x50312d, 0x503139,
        // 0x503145, the tail 0x50317a.
        {
            const Step s = Weighted(at - kRow, distance, tail);
            if (s.seen) {
                Branch(55);
            }
            else {
                Branch(56);
                if (s.way < 0) {
                    Branch(57);
                }
                else {
                    Branch(58);
                    if (s.way >= 6) {
                        Branch(59);
                    }
                    else {
                        Branch(60);
                        if (s.way == 3) {
                            Branch(62);
                        }
                        else {
                            Branch(61);
                            if (s.way == 4) {
                                Branch(64);
                            }
                            else {
                                Branch(63);
                                if (s.way == 1) {
                                    Branch(66);
                                }
                                else {
                                    Branch(65);
                                }
                            }
                        }
                        if (s.wrapped) {
                            Branch(68);
                        }
                        else {
                            Branch(67);
                        }
                    }
                }
            }
        }
        // East: its distance 0x50318f, the way there 0x503199, 0x50319e, its kind 0x5031a3, 0x5031af,
        // 0x5031bb, the tail 0x5031f0.
        {
            const Step s = Weighted(at + 1u, distance, tail);
            if (s.seen) {
                Branch(69);
            }
            else {
                Branch(70);
                if (s.way < 0) {
                    Branch(71);
                }
                else {
                    Branch(72);
                    if (s.way >= 6) {
                        Branch(73);
                    }
                    else {
                        Branch(74);
                        if (s.way == 3) {
                            Branch(76);
                        }
                        else {
                            Branch(75);
                            if (s.way == 4) {
                                Branch(78);
                            }
                            else {
                                Branch(77);
                                if (s.way == 1) {
                                    Branch(80);
                                }
                                else {
                                    Branch(79);
                                }
                            }
                        }
                        if (s.wrapped) {
                            Branch(82);
                        }
                        else {
                            Branch(81);
                        }
                    }
                }
            }
        }
        // South: its distance 0x50320a, the way there 0x503214, 0x503219, its kind 0x50321e, 0x50322a,
        // 0x503236, the tail 0x503273.
        {
            const Step s = WeightedSouth(at, distance, tail);
            if (s.seen) {
                Branch(83);
            }
            else {
                Branch(84);
                if (s.way < 0) {
                    Branch(85);
                }
                else {
                    Branch(86);
                    if (s.way >= 6) {
                        Branch(87);
                    }
                    else {
                        Branch(88);
                        if (s.way == 3) {
                            Branch(90);
                        }
                        else {
                            Branch(89);
                            if (s.way == 4) {
                                Branch(92);
                            }
                            else {
                                Branch(91);
                                if (s.way == 1) {
                                    Branch(94);
                                }
                                else {
                                    Branch(93);
                                }
                            }
                        }
                        if (s.wrapped) {
                            Branch(96);
                        }
                        else {
                            Branch(95);
                        }
                    }
                }
            }
        }
        // West: its distance 0x503288, the way there 0x503292, 0x503297, its kind 0x50329c, 0x5032a8,
        // 0x5032b4, the tail 0x5032e9.
        {
            const Step s = Weighted(at - 1u, distance, tail);
            if (s.seen) {
                Branch(97);
            }
            else {
                Branch(98);
                if (s.way < 0) {
                    Branch(99);
                }
                else {
                    Branch(100);
                    if (s.way >= 6) {
                        Branch(101);
                    }
                    else {
                        Branch(102);
                        if (s.way == 3) {
                            Branch(104);
                        }
                        else {
                            Branch(103);
                            if (s.way == 4) {
                                Branch(106);
                            }
                            else {
                                Branch(105);
                                if (s.way == 1) {
                                    Branch(108);
                                }
                                else {
                                    Branch(107);
                                }
                            }
                        }
                        if (s.wrapped) {
                            Branch(110);
                        }
                        else {
                            Branch(109);
                        }
                    }
                }
            }
        }
        head = Dword(kRoutingHead) + 1u; // 0x5032f2
        SetDword(kRoutingHead, head);    // 0x5032ff
        if (S(head) <= kLast) {          // 0x503305
            Branch(111);
        }
        else {
            Branch(112);
            head = 0;
            SetDword(kRoutingHead, 0); // 0x503309
        }
        if (head != tail) { // 0x503311
            Branch(113);
            continue;
        }
        Branch(114);
        return;
    }
}

// 0x50331c .. 0x5034b4: the queue's next tile next, over open ground, roads and the building's own tiles.
void SearchThrough(u32 target, s32 through)
{
    u32 tail = 1;
    for (;;) {
        const u32 at = Queued(Dword(kRoutingHead)); // 0x503320
        if (at == target) {                         // 0x50332f
            Branch(115);
            return;
        }
        Branch(116);
        const u32 distance = Distance(at) + 1u; // 0x503335, 0x503342
        // North: its distance 0x50334c, the way there 0x503356, 0x50335b, 0x503360, the building 0x50336c,
        // the tail 0x50338c.
        {
            const Step s = Through(at - kRow, distance, through, tail);
            if (s.seen) {
                Branch(117);
            }
            else {
                Branch(118);
                if (s.way == 0) {
                    Branch(119);
                }
                else {
                    Branch(120);
                    if (s.way == 2) {
                        Branch(121);
                    }
                    else {
                        Branch(122);
                        if (s.way != 1) {
                            Branch(123);
                        }
                        else {
                            Branch(124);
                            if (!s.queued) {
                                Branch(125);
                            }
                            else {
                                Branch(126);
                            }
                        }
                    }
                }
                if (s.queued) {
                    if (s.wrapped) {
                        Branch(128);
                    }
                    else {
                        Branch(127);
                    }
                }
            }
        }
        // East: its distance 0x5033a1, the way there 0x5033ab, 0x5033b0, 0x5033b5, the building 0x5033c1,
        // the tail 0x5033e1.
        {
            const Step s = Through(at + 1u, distance, through, tail);
            if (s.seen) {
                Branch(129);
            }
            else {
                Branch(130);
                if (s.way == 0) {
                    Branch(131);
                }
                else {
                    Branch(132);
                    if (s.way == 2) {
                        Branch(133);
                    }
                    else {
                        Branch(134);
                        if (s.way != 1) {
                            Branch(135);
                        }
                        else {
                            Branch(136);
                            if (!s.queued) {
                                Branch(137);
                            }
                            else {
                                Branch(138);
                            }
                        }
                    }
                }
                if (s.queued) {
                    if (s.wrapped) {
                        Branch(140);
                    }
                    else {
                        Branch(139);
                    }
                }
            }
        }
        // South: its distance 0x5033f9, the way there 0x503403, 0x503408, 0x50340d, the building 0x503419,
        // the tail 0x503439.
        {
            const Step s = Through(at + kRow, distance, through, tail);
            if (s.seen) {
                Branch(141);
            }
            else {
                Branch(142);
                if (s.way == 0) {
                    Branch(143);
                }
                else {
                    Branch(144);
                    if (s.way == 2) {
                        Branch(145);
                    }
                    else {
                        Branch(146);
                        if (s.way != 1) {
                            Branch(147);
                        }
                        else {
                            Branch(148);
                            if (!s.queued) {
                                Branch(149);
                            }
                            else {
                                Branch(150);
                            }
                        }
                    }
                }
                if (s.queued) {
                    if (s.wrapped) {
                        Branch(152);
                    }
                    else {
                        Branch(151);
                    }
                }
            }
        }
        // West: its distance 0x50344b, the way there 0x503455, 0x50345a, 0x50345f, the building 0x50346b,
        // the tail 0x50348c.
        {
            const Step s = Through(at - 1u, distance, through, tail);
            if (s.seen) {
                Branch(153);
            }
            else {
                Branch(154);
                if (s.way == 0) {
                    Branch(155);
                }
                else {
                    Branch(156);
                    if (s.way == 2) {
                        Branch(157);
                    }
                    else {
                        Branch(158);
                        if (s.way != 1) {
                            Branch(159);
                        }
                        else {
                            Branch(160);
                            if (!s.queued) {
                                Branch(161);
                            }
                            else {
                                Branch(162);
                            }
                        }
                    }
                }
                if (s.queued) {
                    if (s.wrapped) {
                        Branch(164);
                    }
                    else {
                        Branch(163);
                    }
                }
            }
        }
        u32 head = Dword(kRoutingHead) + 1u; // 0x503495
        SetDword(kRoutingHead, head);        // 0x5034a2
        if (S(head) <= kLast) {              // 0x5034a8
            Branch(165);
        }
        else {
            Branch(166);
            head = 0;
            SetDword(kRoutingHead, 0); // 0x5034ac
        }
        if (head != tail) { // 0x5034b4
            Branch(167);
            continue;
        }
        Branch(168);
        return;
    }
}

} // namespace

const core::site::Site kModelSays9cSite{"model_says_9c", 0x546530, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xc6, 0x5c}};
const core::site::Site kModelSays8cSite{"model_says_8c", 0x5463b0, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x46, 0x5e}};

// 0x502ee0. Marks: 0, 1 the distances are another search's (0x502f31); 2, 3 the target counts too (0x502f3a); 4, 5 the
// start has no distance (0x502f45); 6 .. 13 the start's or the target's place is another (0x502f58, 0x502f60, 0x502f68,
// 0x502f70); 14, 15 the byte 0x10df2d8 is set (0x502f7a); 16 .. 19 the start, the target has no distance (0x502f85,
// 0x502f90); 20, 21 through a building (0x50300d); 22 .. 114 the search by cost: 22 .. 48 which place of the queue is
// the cheapest, 49 .. 54 the tile taken, 55 .. 110 its four neighbours, 111 .. 114 the head; 115 .. 168 the search
// through a building in the same order. 0x5030a2 has one mark (it never jumps), so that from there on the odd mark is
// the side where the jump is taken.
int __cdecl EnemyRouteFlood(int x1, int y1, int x2, int y2, int through, int limit)
{
    const u32 flag = Dword(kRoutingFlag);                       // 0x502eef
    const u32 first = Dword(kMapStartOffset);                   // 0x502ef9
    const u32 start = first + U(y1) * kRow + U(x1);
    SetDword(kRoutingDestOffset, start); // 0x502f19
    const u32 target = first + U(y2) * kRow + U(x2);
    bool again = false; // the last search's distances are still the ones asked for
    if (flag != 0) { // 0x502f31
        Branch(0);
    }
    else {
        Branch(1);
        if (Dword(kEnemyAnyTarget) == 1) { // 0x502f3a
            Branch(3);
            if (Distance(start) == 0) { // 0x502f45
                Branch(4);
            }
            else {
                Branch(5);
                return 1;
            }
        }
        else {
            Branch(2);
            if (Dword(kEnemyLastX1) != U(x1)) { // 0x502f58
                Branch(6);
            }
            else {
                Branch(7);
                if (Dword(kEnemyLastY1) != U(y1)) { // 0x502f60
                    Branch(8);
                }
                else {
                    Branch(9);
                    if (Dword(kEnemyLastX2) != U(x2)) { // 0x502f68
                        Branch(10);
                    }
                    else {
                        Branch(11);
                        if (Dword(kEnemyLastY2) != U(y2)) { // 0x502f70
                            Branch(12);
                        }
                        else {
                            Branch(13);
                            if (Byte(kEnemyNoReuse) != 0) { // 0x502f7a
                                Branch(14);
                            }
                            else {
                                Branch(15);
                                if (Distance(start) == 0) { // 0x502f85
                                    Branch(16);
                                }
                                else {
                                    Branch(17);
                                    if (Distance(target) == 0) { // 0x502f90
                                        Branch(18);
                                    }
                                    else {
                                        Branch(19);
                                        again = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    if (again) {
        return 1;
    }
    SetDword(kEnemyLastY1, U(y1)); // 0x502f9d
    SetDword(kEnemyLastY2, U(y2)); // 0x502fa2
    SetDword(kEnemyLastX2, U(x2)); // 0x502fb4
    const u32 floods = Dword(kEnemyFloodCount); // 0x502fba
    for (u32 i = 0; i < kTiles; ++i) {          // 0x502fc2: all of it cleared
        SetDistance(i, 0);
    }
    const u32 searches = Dword(kRoutingSearchCount); // 0x502fc4
    SetDword(kRoutingFlag, 0);                       // 0x502fd1
    SetDword(kEnemyLastX1, U(x1));                   // 0x502fd7
    SetDword(kRoutingSearchCount, searches + 1u);    // 0x502fe1
    SetDword(kEnemyFloodCount, floods + 1u);         // 0x502fe7
    SetDistance(start, 1);                           // 0x502fed
    const u32 from = Dword(kRoutingDestOffset);      // 0x502ff4
    SetDword(kRoutingHead, 0);                       // 0x502ffa
    SetQueued(0, from);                              // 0x503002
    SetDword(kRoutingTail, 1);                       // 0x503008
    if (through != 0) {                              // 0x50300d
        Branch(20);
        SearchThrough(target, through);
    }
    else {
        Branch(21);
        SearchByCost(target, limit);
    }
    return Distance(target) != 0 ? 1 : 0; // 0x5034c2 .. 0x5034cc
}

// 0x58bbe0. No jump.
int __cdecl EnemyRouteFloodCall(int x1, int y1, int x2, int y2, int through, int limit)
{
    return core::reimpl::Function<SixFn>(kEnemyRouteFlood)(x1, y1, x2, y2, through, limit); // 0x58bbfe
}

namespace {

// 0x502c54 .. 0x502e5a: one tile's way, from its terrain and, on a building, from what that is.
void GridTile(u32 tile)
{
    const u32 terrain = FixedDword(tile * 4u + kTerrainGrid); // 0x502c5c
    const auto way = [tile](u32 v) { SetFixedByte(tile + kEnemyGrid, v); };
    if ((terrain & 0x80000u) != 0) { // 0x502c65
        Branch(12);
        way(0xff);
        return;
    }
    Branch(13);
    if ((terrain & 0x10004u) == 0x10004u) { // 0x502c79
        Branch(14);
        way(0xff);
        return;
    }
    Branch(15);
    const u32 kinds = terrain & 0x2dfed66fu; // 0x502c7f
    if ((kinds & 0x8000u) != 0) {            // 0x502c87
        Branch(17);
        way(4);
        return;
    }
    Branch(16);
    if ((terrain & 0x44u) != 0x44u) { // 0x502c9d
        Branch(18);
    }
    else {
        Branch(19);
        if (FixedByte(tile + kTerrainStage) == 0) { // 0x502ca8
            Branch(20);
        }
        else {
            Branch(21);
            way(5);
            return;
        }
    }
    if ((kinds & 4u) != 0) { // 0x502cb8
        Branch(23);
        way(0xfe);
        return;
    }
    Branch(22);
    if ((kinds & 0x40u) != 0) { // 0x502cc8
        Branch(25);
        way(0);
        return;
    }
    Branch(24);
    if ((terrain & 0x400u) != 0) { // 0x502cd9
        Branch(27);
        way(2);
        return;
    }
    Branch(26);
    if ((terrain & 0x200u) != 0) { // 0x502cea
        Branch(28);
        way(0xff);
        return;
    }
    Branch(29);
    if ((kinds & 8u) != 0) { // 0x502cf2
        Branch(31);
        const s32 building = BuildingOn(tile); // 0x502cfc
        const u32 typeAt = kBuildingTable + U(building) * kBuildingTable.size + kBldType;
        const u32 type = Word(typeAt); // 0x502d08
        if (type == 0x3a) {            // 0x502d1b
            Branch(33);
            way(1);
            return;
        }
        Branch(32);
        if (type == 0x3d) { // 0x502d2d
            Branch(35);
            way(1);
            return;
        }
        Branch(34);
        if (type == 0x3e) { // 0x502d3f
            Branch(37);
            way(1);
            return;
        }
        Branch(36);
        if (type == 0x83) { // 0x502d51
            Branch(39);
            way(4);
            return;
        }
        Branch(38);
        if (type == 0xa9) { // 0x502d63
            Branch(40);
            way(0xff);
            return;
        }
        Branch(41);
        if (type == 0x75) { // 0x502d6d
            Branch(43);
            way(1);
            return;
        }
        Branch(42);
        if (type == 0x24) { // 0x502d7f
            Branch(44);
            way(0);
            return;
        }
        Branch(45);
        if (type == 0x23) { // 0x502d85
            Branch(46);
            way(0);
            return;
        }
        Branch(47);
        if (type == 0xd9) { // 0x502d8b
            Branch(48);
            way(0);
            return;
        }
        Branch(49);
        if (type == 0x76) { // 0x502d91
            Branch(50);
            way(0);
            return;
        }
        Branch(51);
        if (type == 0x7e) { // 0x502d97
            Branch(52);
            way(0);
            return;
        }
        Branch(53);
        const s32 kind = static_cast<s16>(type);
        bool monument = true; // a sanctuary's or a pyramid's part
        if ((U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(Object(kModels), kind)) & 0xffu) != 0) { // 0x502da9
            Branch(54);
        }
        else {
            Branch(55);
            if (kind < 0x64) { // 0x502dae
                Branch(56);
                monument = false;
            }
            else {
                Branch(57);
                if (kind > 0x72) { // 0x502db3
                    Branch(58);
                    monument = false;
                }
                else {
                    Branch(59);
                }
            }
        }
        if (monument) {
            const s32 again = static_cast<s16>(Word(typeAt)); // 0x502db5
            if (again < 0x64) {                               // 0x502dbb
                Branch(60);
            }
            else {
                Branch(61);
                // 0x502dc0 never jumps: past 0x72 only 0x75 counts as a sanctuary's part, and that has left above.
                if (again <= 0x72) {
                    Branch(62);
                    way(1);
                    return;
                }
            }
            if ((U(core::site::Function<SelfOneFn>(kModelSays9cSite)(Object(kModels), building)) & 0xffu) != 0) { // 0x502ddb
                Branch(64);
                way(0);
                return;
            }
            Branch(63);
            if ((U(core::site::Function<SelfOneFn>(kModelSays8cSite)(Object(kModels), building)) & 0xffu) != 0) { // 0x502df3
                Branch(66);
                way(1);
                return;
            }
            Branch(65);
            way(0xff);
            return;
        }
        if (Word(typeAt) == 0xa4) { // 0x502e03
            Branch(67);
            way(0xff);
            return;
        }
        Branch(68);
        way(1);
        return;
    }
    Branch(30);
    if ((kinds & 0x4000u) != 0) { // 0x502e11
        Branch(70);
        way(3);
        return;
    }
    Branch(69);
    if ((kinds & 0x10060001u) != 0) { // 0x502e21
        Branch(72);
        way(0);
        return;
    }
    Branch(71);
    if ((kinds & 0x1000u) != 0) { // 0x502e2f
        Branch(74);
        way(0);
        return;
    }
    Branch(73);
    if ((kinds & 0x20u) != 0) { // 0x502e3c
        Branch(76);
        way(0);
        return;
    }
    Branch(75);
    if (kinds != 0) { // 0x502e49
        Branch(77);
        way(0xff);
        return;
    }
    Branch(78);
    way(0);
}

} // namespace

// 0x502ba0. Marks: 0 .. 7 the rectangle's four sides kept in the map (0x502ba9, 0x502bb9, 0x502bc9, 0x502be1; the even
// one where they were in it); 8, 9 no row (0x502c0e); 10, 11 no tile in the row (0x502c1e); 12 .. 78 the tile's rules in
// their order (GridTile), 0x502dc0 with one mark (it never jumps), so that from 63 on the odd mark is the side where
// the jump is taken; 79, 80 more tiles in the row (0x502e7a); 81, 82 more rows (0x502e9f).
int __cdecl EnemyRouteGridUpdate(int x1, int y1, int x2, int y2)
{
    s32 left = x1, top = y1, right = x2, bottom = y2;
    if (left >= 0) { // 0x502ba9
        Branch(0);
    }
    else {
        Branch(1);
        left = 0;
    }
    if (top >= 0) { // 0x502bb9
        Branch(2);
    }
    else {
        Branch(3);
        top = 0;
    }
    const u32 width = Dword(kMapWide); // 0x502bbd
    if (right < S(width)) {            // 0x502bc9
        Branch(4);
    }
    else {
        Branch(5);
        right = S(width - 1u);
    }
    const u32 height = Dword(kMapHigh); // 0x502bd8
    if (bottom < S(height)) {           // 0x502be1
        Branch(6);
    }
    else {
        Branch(7);
        bottom = S(height - 1u);
    }
    u32 tile = Dword(kMapStartOffset) + U(top) * kRow + U(left); // 0x502bf0
    const u32 rest = width - U(right) + U(left) - 1u;            // 0x502bfa: what is left of a row
    if (top > bottom) {                                          // 0x502c0e
        Branch(8);
        return top;
    }
    Branch(9);
    for (u32 rows = U(bottom) - U(top) + 1u;;) {
        if (left > right) { // 0x502c1e
            Branch(10);
        }
        else {
            Branch(11);
            for (u32 tiles = U(right) - U(left) + 1u;;) {
                GridTile(tile);
                ++tile;
                if (--tiles != 0) { // 0x502e7a
                    Branch(79);
                    continue;
                }
                Branch(80);
                break;
            }
        }
        tile += Dword(kMapBorder) + rest; // 0x502e88
        if (--rows != 0) {                // 0x502e9f
            Branch(81);
            continue;
        }
        Branch(82);
        return 0; // the counter's
    }
}

// 0x502eb0. No jump.
int __cdecl EnemyRouteGridRebuild()
{
    for (u32 i = 0; i < kTiles; i += 4) { // 0x502ebe: every byte 0xff
        SetFixedDword(kEnemyGrid + i, 0xffffffffu);
    }
    const u32 height = Dword(kMapHigh); // 0x502ec0
    const u32 width = Dword(kMapWide);  // 0x502ec5
    return core::reimpl::Function<FourFn>(kEnemyRouteGridUpdate)(0, 0, S(width - 1u), S(height - 1u)); // 0x502ed3
}

// 0x587b80: one jump to 0x502eb0, whose return is this one's.
int __cdecl EnemyRouteGridRebuildJump()
{
    return core::reimpl::Function<NoneFn>(kEnemyRouteGridRebuild)();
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

// The distances (with a row of 228 dwords either side: a neighbour of a tile on the grid's first or last row is
// written there when its way is open), the queue, and the search's numbers.
constexpr Region kFloodDistances{kRoutingDistanceGrid - kRow * 4, (kTiles + 2 * kRow) * 4};
constexpr Region kFloodQueue{kRoutingQueue, kTiles * 4};
constexpr Region kFloodCounts{kRoutingSearchCount, 8}; // 0x102d1c4, 0x102d1c8
constexpr Region kFloodEnds{kRoutingDestOffset, 12};   // the start, the tail, the head
constexpr Region kFloodFlag{kRoutingFlag, 4};
constexpr Region kFloodPlaces{kEnemyLastX1, 16};

const Region kEnemyFloodWrites[] = {kFloodDistances, kFloodQueue, kFloodCounts, kFloodEnds, kFloodFlag, kFloodPlaces};

constexpr Region kWays{kEnemyGrid, kTiles};
// The two methods look up the part's model (0x53c200), which notes the building in the model's object, +4 (16 bytes
// each, 170 of them; set anew before every use).
constexpr Region kModelBuilding{0xfe4638 + 4, 4, 16, 170};

const Region kEnemyGridWrites[] = {kWays, kModelBuilding};

const Callee kFloodCallCallees[] = {Ours(kEnemyRouteFlood)};
const Callee kGridUpdateCallees[] = {Twice(kTypeIsSanctuarySite), Twice(kModelSays9cSite), Twice(kModelSays8cSite)};
const Callee kGridRebuildCallees[] = {Ours(kEnemyRouteGridUpdate)};
const Callee kGridJumpCallees[] = {Ours(kEnemyRouteGridRebuild)};

} // namespace

const Replaced kEnemyRouteFlood{"enemy_flood", 0x502ee0, {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x53, 0x55, 0x56}, Cdecl(6),
                                Stateful(&EnemyRouteFlood, kEnemyFloodWrites), Branches(169)};
const Replaced kEnemyRouteFloodCall{"enemy_flood_call", 0x58bbe0, {0x8b, 0x44, 0x24, 0x18, 0x8b, 0x4c, 0x24, 0x14},
                                    Cdecl(6), Stateful(&EnemyRouteFloodCall, kEnemyFloodWrites),
                                    Calls(kFloodCallCallees), Branches(0)};
const Replaced kEnemyRouteGridUpdate{"enemy_grid", 0x502ba0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x10, 0x85}, Cdecl(4),
                                     Stateful(&EnemyRouteGridUpdate, kEnemyGridWrites), Calls(kGridUpdateCallees),
                                     Branches(83)};
const Replaced kEnemyRouteGridRebuild{"enemy_grid_all", 0x502eb0, {0x57, 0xb9, 0xc4, 0x32, 0x00, 0x00, 0x83, 0xc8},
                                      Cdecl(0), Stateful(&EnemyRouteGridRebuild, kEnemyGridWrites),
                                      Calls(kGridRebuildCallees), Branches(0)};
const Replaced kEnemyRouteGridRebuildJump{"enemy_grid_jump", 0x587b80, {0xe9, 0x2b, 0xb3, 0xf7, 0xff, 0x90, 0x90, 0x90},
                                          Cdecl(0), Stateful(&EnemyRouteGridRebuildJump, kEnemyGridWrites),
                                          Calls(kGridJumpCallees), Branches(0)};

} // namespace zeus::reimpl
