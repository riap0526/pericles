// Two route walks of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57),
// written from its disassembly.
//
// Both start at the destination's tile, write its grid offset to 0x102d1f4, and while the routing distance there is
// above 1, step to the neighbour with the smallest non-zero distance (never straight back), writing each direction
// reversed into the 500-byte buffer at 0x10df0c8; at the end the buffer is copied backwards into the path's 500 bytes
// of the route paths. Each calls the general direction function (0x58cff0, a replaced function of this build) once
// every step, through its address in the game: the land walk prefers its answer between two neighbours as near, the
// water walk calls it with the same arguments every step and never reads the answer.
//
// The code follows the original one by one: every conditional jump, and every byte it sets from a comparison without a
// jump, has a branch mark on each of its sides here; the comment at each mark gives the original's address. The last
// test of the direction chain (direction 7 or not) has a mark only on its "7" side: the direction is a table index
// 0 .. 7 there, so the other side cannot be reached (it would leave the tile and the pointers as they were, as here).
// Every address is computed in 32 bits as the original's are (grid offset * 4 plus the grid's base, path * 500 plus
// the start of the path table where it is now), with no check, and read or written with the original's width, the
// grids and the writes to the buffer at the address itself (core/hook/site.h AtFixed), the rest through At; the
// distances are signed dwords and compared signed, as the original's jumps are. The writes are volatile and in the
// original's order, and on every early return what the original has written by then is written here too (0x102d1f4
// always; the buffer up to the last step when no neighbour is found or after 500 steps). The original keeps the
// current tile of the land walk (and the best distance) in its own argument slots; the caller drops them right after
// the call, and the core gives this function its own copy of the arguments, so plain locals do the same here. eax is
// the whole return value: 0 or the number of steps. ecx, edx and the flags are not reproduced: no call site reads
// them after the call.
#include "games/zeus/reimpl/routing_path.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/calc_direction.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(int v)
{
    return static_cast<u32>(v);
}

u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetFixedByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}

// map start + y * 228 + x, as the original computes it (y * 9, * 19, * 57, then * 4).
u32 GridOffset(u32 x, u32 y)
{
    return Dword(kMapStartOffset) + y * 57u * 4u + x;
}
u32 DistanceAt(u32 offset) // the address of the tile's distance
{
    return offset * 4u + kRoutingDistanceGrid;
}

using DirectionFn = int(__cdecl *)(int x1, int y1, int x2, int y2);

DirectionFn Direction()
{
    return core::reimpl::Function<DirectionFn>(kCalcGeneralDirection);
}

// The copy at the end: route path [path] byte i = buffer byte (steps - 1 - i). One copy for each walk, so that each
// branch mark is a literal of its own function.
void CopyLandPath(u32 path, u32 steps)
{
    u32 eax = 0;         // 0x58bebf
    if (S(steps) <= 0) { // 0x58bec3: the copy is not entered
        Branch(43);
        return;
    }
    Branch(44);
    u32 ecx = steps + (kRoutingDirectionPath - 1); // 0x58bec9
    const u32 esi = path * 125u;                   // 0x58becf .. 0x58bed5
    for (;;) {
        SetByte(eax + esi * 4u + kRouteTable, Byte(ecx)); // 0x58bed8 .. 0x58beda
        ++eax;                                            // 0x58bee1
        --ecx;                                            // 0x58bee2
        if (S(eax) < S(steps)) { // 0x58bee5
            Branch(45);
            continue;
        }
        Branch(46);
        return;
    }
}
void CopyWaterPath(u32 path, u32 steps)
{
    u32 eax = 0;         // 0x58df06
    if (S(steps) <= 0) { // 0x58df0a: the copy is not entered
        Branch(45);
        return;
    }
    Branch(46);
    u32 ecx = steps + (kRoutingDirectionPath - 1); // 0x58df10
    const u32 esi = path * 125u;                   // 0x58df16 .. 0x58df1c
    for (;;) {
        SetByte(eax + esi * 4u + kRouteTable, Byte(ecx)); // 0x58df1f .. 0x58df21
        ++eax;                                            // 0x58df28
        --ecx;                                            // 0x58df29
        if (S(eax) < S(steps)) { // 0x58df2c
            Branch(47);
            continue;
        }
        Branch(48);
        return;
    }
}

} // namespace

// 0x58bc80.
int __cdecl MapRoutingGetPath(int directions, int path, int start_x, int start_y, int dest_x, int dest_y)
{
    u32 x = U(dest_x), y = U(dest_y);  // the current tile (the original's argument slots 5 and 6)
    u32 edi = GridOffset(x, y);        // 0x58bc90 .. 0x58bcab
    SetDword(kRoutingDestOffset, edi); // 0x58bcad
    u32 esi = DistanceAt(edi);         // 0x58bcb9
    const s32 first = S(FixedDword(esi));   // 0x58bcb2
    if (first <= 0) {                  // 0x58bcc2 (signed; not taken)
        Branch(0);
        return 0; // 0x58bcc7
    }
    Branch(1);
    u32 step;
    if (U(directions) == 8) { // 0x58bcdf: dl = 0, set without a jump
        Branch(2);
        step = 1;
    }
    else {
        Branch(3);
        step = 2;
    }
    u32 last = 0xffffffffu; // 0x58bcd7
    u32 ebp = 0;            // 0x58bce3
    u32 count = 0;          // 0x58bcec
    if (first <= 1) {       // 0x58bcf0 (signed): no step
        Branch(4);
        CopyLandPath(U(path), ebp);
        return S(ebp); // 0x58bee8
    }
    Branch(5);
    for (;;) {
        ebp = FixedDword(esi); // 0x58bd04: the best distance so far starts at the current tile's
        // 0x58bcf8 .. 0x58bd15: (current x, current y, start x, start y); only the low byte is kept.
        const u32 general = U(Direction()(S(x), S(y), start_x, start_y)) & 0xffu; // 0x58bd1a
        u32 ebx = 0xffffffffu;                                                    // 0x58bd12
        u32 dir = 0;                                                              // 0x58bd26
        u32 table = kDirectionOffsets;                                            // 0x58bd28
        for (;;) {
            if (dir == last) { // 0x58bd31
                Branch(6);
            }
            else {
                Branch(7);
                const u32 c = FixedDword(DistanceAt(Dword(table) + edi)); // 0x58bd33 .. 0x58bd37
                if (c == 0) { // 0x58bd40
                    Branch(8);
                }
                else {
                    Branch(9);
                    if (S(c) < S(ebp)) { // 0x58bd44 (not taken)
                        Branch(10);
                        ebp = c; // 0x58bd46 .. 0x58bd4a
                        ebx = dir;
                    }
                    else {
                        Branch(11);
                        if (c != ebp) { // 0x58bd50
                            Branch(12);
                        }
                        else {
                            Branch(13);
                            if (dir == general) { // 0x58bd56 (not taken)
                                Branch(14);
                                ebp = c; // 0x58bd58 .. 0x58bd5c
                                ebx = dir;
                            }
                            else {
                                Branch(15);
                                if (ebx == 0xffffffffu) { // 0x58bd65 (not taken)
                                    Branch(16);
                                    ebp = c; // 0x58bd67 .. 0x58bd6b
                                    ebx = dir;
                                }
                                else {
                                    Branch(17); // 0x58bd71: the best distance read back, unchanged
                                }
                            }
                        }
                    }
                }
            }
            dir += step;         // 0x58bd75 .. 0x58bd79
            table += step * 4u;  // 0x58bd7b .. 0x58bd7e
            if (S(table) < S(kDirectionOffsets + 8u * 4u)) { // 0x58bd86
                Branch(18);
                continue;
            }
            Branch(19);
            break;
        }
        if (ebx == 0xffffffffu) { // 0x58bd8b: no neighbour
            Branch(20);
            return 0; // 0x58bcc7
        }
        Branch(21);
        if (ebx == 0) { // 0x58bd93 (not taken)
            Branch(22);
            --y;
            edi -= 0xe4;
            esi -= 0x390;
        }
        else {
            Branch(23);
            if (ebx == 1) { // 0x58bdb2 (not taken)
                Branch(24);
                --y;
                ++x;
                edi -= 0xe3;
                esi -= 0x38c;
            }
            else {
                Branch(25);
                if (ebx == 2) { // 0x58bdda (not taken)
                    Branch(26);
                    ++x;
                    ++edi;
                    esi += 4;
                }
                else {
                    Branch(27);
                    if (ebx == 3) { // 0x58bdf1 (not taken)
                        Branch(28);
                        ++x;
                        ++y;
                        edi += 0xe5;
                        esi += 0x394;
                    }
                    else {
                        Branch(29);
                        if (ebx == 4) { // 0x58be16 (not taken)
                            Branch(30);
                            ++y;
                            edi += 0xe4;
                            esi += 0x390;
                        }
                        else {
                            Branch(31);
                            if (ebx == 5) { // 0x58be32 (not taken)
                                Branch(32);
                                ++y;
                                --x;
                                edi += 0xe3;
                                esi += 0x38c;
                            }
                            else {
                                Branch(33);
                                if (ebx == 6) { // 0x58be57 (not taken)
                                    Branch(34);
                                    --x;
                                    --edi;
                                    esi -= 4;
                                }
                                else {
                                    Branch(35);
                                    if (ebx == 7) { // 0x58be6b (not taken; the other side cannot be reached)
                                        Branch(36);
                                        --x;
                                        --y;
                                        edi -= 0xe5;
                                        esi -= 0x394;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        ebx += 4;           // 0x58be8b
        if (S(ebx) < 8) {   // 0x58be91
            Branch(37);
        }
        else {
            Branch(38);
            ebx -= 8; // 0x58be93
        }
        last = ebx;                                                  // 0x58be9a
        SetFixedByte(count + kRoutingDirectionPath, static_cast<u8>(ebx)); // 0x58be9e
        ++count;                                                     // 0x58bea4
        if (S(count) >= 500) { // 0x58beae
            Branch(39);
            return 0; // 0x58bcc7
        }
        Branch(40);
        if (S(ebp) > 1) { // 0x58beb7
            Branch(41);
            continue;
        }
        Branch(42);
        ebp = count; // 0x58bebd
        break;
    }
    CopyLandPath(U(path), ebp);
    return S(ebp); // 0x58bee8
}

// 0x58dce0.
int __cdecl MapRoutingGetPathOnWater(int path, int start_x, int start_y, int dest_x, int dest_y, int flotsam)
{
    const u32 random = Dword(kRandomValue) & 3u;    // 0x58dcf1 .. 0x58dcfe
    u32 ebp = GridOffset(U(dest_x), U(dest_y));     // 0x58dced .. 0x58dd0f
    SetDword(kRoutingDestOffset, ebp);              // 0x58dd11
    const s32 first = S(FixedDword(DistanceAt(ebp)));    // 0x58dd16
    if (first <= 0) {                               // 0x58dd26 (signed; not taken)
        Branch(0);
        return 0; // 0x58dd2b
    }
    Branch(1);
    u32 count = 0;          // 0x58dd37
    u32 last = 0xffffffffu; // 0x58dd3b
    u32 steps = 0;          // 0x58dd32
    if (first <= 1) {       // 0x58dd43 (signed): no step
        Branch(2);
        CopyWaterPath(U(path), steps);
        return S(steps); // 0x58df2e
    }
    Branch(3);
    u32 distance = DistanceAt(ebp);              // 0x58dd1d, 0x58dd50
    u32 terrain = ebp * 4u + kTerrainGrid;       // 0x58dd49 .. 0x58dd54
    for (;;) {
        u32 best = FixedDword(distance);                           // 0x58dd62 .. 0x58dd6c
        u8 bestBit = static_cast<u8>((FixedDword(terrain) >> 16) & 1u); // 0x58dd68 .. 0x58dd77
        u32 prefer;
        if (U(flotsam) == 1) { // 0x58dd82 (not taken)
            Branch(4);
            prefer = FixedByte(ebp + kRandomGrid) & 3u; // 0x58dd84 .. 0x58dd8d
        }
        else {
            Branch(5);
            prefer = random; // 0x58dd93
        }
        // 0x58dd97 .. 0x58ddaa: (destination x, destination y, start x, start y), the same every step; the answer is
        // not read (0x58ddb2 on overwrites eax before reading it).
        Direction()(dest_x, dest_y, start_x, start_y);
        u32 ebx = 0xffffffffu;        // 0x58dda7
        u32 dir = 0;                  // 0x58ddb2
        u32 table = kDirectionOffsets; // 0x58ddb4
        for (;;) {
            if (dir == last) { // 0x58ddbd
                Branch(6);
            }
            else {
                Branch(7);
                const u32 n = Dword(table) + ebp;                           // 0x58ddbf .. 0x58ddc1
                const u32 c = FixedDword(DistanceAt(n));                         // 0x58ddc3
                const u8 bit = static_cast<u8>((FixedDword(n * 4u + kTerrainGrid) >> 16) & 1u); // 0x58ddca .. 0x58ddd4
                bool take = false;
                if (c == 0) { // 0x58ddd8
                    Branch(8);
                }
                else {
                    Branch(9);
                    if (S(c) < S(best)) { // 0x58dde0
                        Branch(10);
                        take = true; // 0x58de06
                    }
                    else {
                        Branch(11);
                        if (c != best) { // 0x58dde2
                            Branch(12);
                        }
                        else {
                            Branch(13);
                            bool byRandom = true;
                            if (bestBit == 0) { // 0x58ddea
                                Branch(14);
                            }
                            else {
                                Branch(15);
                                if (bit != 0) { // 0x58ddee
                                    Branch(16);
                                }
                                else {
                                    Branch(17);
                                    byRandom = false;
                                    take = true; // 0x58ddf0 .. 0x58ddf6
                                }
                            }
                            if (byRandom) {
                                if (random != prefer) { // 0x58de04
                                    Branch(18);
                                }
                                else {
                                    Branch(19);
                                    take = true; // 0x58de06
                                }
                            }
                        }
                    }
                }
                if (take) {
                    best = c; // 0x58de06 / 0x58ddf0
                    ebx = dir;
                    bestBit = bit;
                }
            }
            table += 4; // 0x58de10
            ++dir;      // 0x58de13
            if (S(table) < S(kDirectionOffsets + 8u * 4u)) { // 0x58de1a
                Branch(20);
                continue;
            }
            Branch(21);
            break;
        }
        if (ebx == 0xffffffffu) { // 0x58de1f: no neighbour
            Branch(22);
            return 0; // 0x58dd2b
        }
        Branch(23);
        if (ebx == 0) { // 0x58de27 (not taken)
            Branch(24);
            ebp -= 0xe4;
            distance -= 0x390;
            terrain -= 0x390;
        }
        else {
            Branch(25);
            if (ebx == 1) { // 0x58de3c (not taken)
                Branch(26);
                ebp -= 0xe3;
                distance -= 0x38c;
                terrain -= 0x38c;
            }
            else {
                Branch(27);
                if (ebx == 2) { // 0x58de4e (not taken)
                    Branch(28);
                    ++ebp;
                    distance += 4;
                    terrain += 4;
                }
                else {
                    Branch(29);
                    if (ebx == 3) { // 0x58de5b (not taken)
                        Branch(30);
                        ebp += 0xe5;
                        distance += 0x394;
                        terrain += 0x394;
                    }
                    else {
                        Branch(31);
                        if (ebx == 4) { // 0x58de71 (not taken)
                            Branch(32);
                            ebp += 0xe4;
                            distance += 0x390;
                            terrain += 0x390;
                        }
                        else {
                            Branch(33);
                            if (ebx == 5) { // 0x58de83 (not taken)
                                Branch(34);
                                ebp += 0xe3;
                                distance += 0x38c;
                                terrain += 0x38c;
                            }
                            else {
                                Branch(35);
                                if (ebx == 6) { // 0x58dea5 (not taken)
                                    Branch(36);
                                    --ebp;
                                    distance -= 4;
                                    terrain -= 4;
                                }
                                else {
                                    Branch(37);
                                    if (ebx == 7) { // 0x58dead (not taken; the other side cannot be reached)
                                        Branch(38);
                                        ebp -= 0xe5;
                                        distance -= 0x394;
                                        terrain -= 0x394;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        ebx += 4;         // 0x58dece
        if (S(ebx) < 8) { // 0x58ded4
            Branch(39);
        }
        else {
            Branch(40);
            ebx -= 8; // 0x58ded6
        }
        last = ebx;                                                  // 0x58dedd
        SetFixedByte(count + kRoutingDirectionPath, static_cast<u8>(ebx)); // 0x58dee1
        ++count;                                                     // 0x58dee7
        if (S(count) >= 500) { // 0x58def1
            Branch(41);
            return 0; // 0x58dd2b
        }
        Branch(42);
        if (S(best) > 1) { // 0x58defc
            Branch(43);
            continue;
        }
        Branch(44);
        steps = count; // 0x58df02
        break;
    }
    CopyWaterPath(U(path), steps);
    return S(steps); // 0x58df2e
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

// The walk's own start offset, the buffer (bytes 0 .. 499: a byte is written before the count is checked against
// 500) and every route path: which one is written depends on the argument (the game hands out paths from 1 up), and
// a region cannot depend on it, so the whole table is declared (with more paths, core/reimpl declares them all).
const Region kRouteWrites[] = {
    {kRoutingDestOffset, 4},
    {kRoutingDirectionPath, 500},
    {kRouteTable.address, kRouteTable.size * kRouteTable.count},
};

const Callee kRouteCallees[] = {Ours(kCalcGeneralDirection)};
const Callee kRouteOnWaterCallees[] = {Ours(kCalcGeneralDirection)};

} // namespace

const Replaced kMapRoutingGetPath{"map_routing_get_path", 0x58bc80, {0x83, 0xec, 0x10, 0x8b, 0x44, 0x24, 0x28, 0x8b},
                                  Cdecl(6), Stateful(&MapRoutingGetPath, kRouteWrites), Calls(kRouteCallees),
                                  Branches(47)};
const Replaced kMapRoutingGetPathOnWater{"map_routing_get_path_on_water", 0x58dce0,
                                         {0x83, 0xec, 0x20, 0x8b, 0x54, 0x24, 0x34, 0x53}, Cdecl(6),
                                         Stateful(&MapRoutingGetPathOnWater, kRouteWrites),
                                         Calls(kRouteOnWaterCallees), Branches(49)};

} // namespace zeus::reimpl
