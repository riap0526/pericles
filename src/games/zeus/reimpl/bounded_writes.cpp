// Three small writers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// whose writes stay inside fixed memory, written from its disassembly.
//
// Every conditional jump of the original has a branch mark on each of its sides here (a jump table: one mark per
// distinct target); the comment at each function lists them with the original's addresses. Writes are made in the
// order and with the width the original makes them; eax is returned whole, as the original leaves it; ecx, edx and the
// flags are not reproduced (no caller reads them).
#include "games/zeus/reimpl/bounded_writes.h"

#include "core/hook/site.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

// Everything here lies at an address the game hands over: used as it is, never moved (core/hook/site.h AtFixed).
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u32 Dword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}

u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}

// A foreign city: its kind byte and the dword the kind-2 case reads and may set.
constexpr u32 kCityKind = 2, kCityState = 0xd4;

// The pools: the used count at +0x9c50, then 2,000 nodes of 20 bytes from +0x10 (the node's byte at +0x20 is its
// flag: a node with it not 0 is the one taken).
constexpr u32 kPoolCount = 0x9c50, kPoolNodes = 0x10, kPoolNodeSize = 20, kPoolCapacity = 2000;

} // namespace

// 0x42cf10. The kind (byte +2) goes through a jump table of 7 entries (0 .. 6) behind an unsigned bounds check:
//   kind 0 -> 0x42cf63 (5), 1 -> 0x42cf51 (2 or 4 from +0xd4), 2 -> 0x42cf21 (reads +0xd4), 3 -> 0x42cf4b (3),
//   4 -> 0x42cf69 (6), 5 and 6 -> 0x42cf6f (7); a kind above 6 also returns 7 (the bounds check's own side).
// Marks: 0, 1 kind above 6 / not (0x42cf18); the table: 2 kind 0, 3 kind 1, 4 kind 2, 5 kind 3, 6 kind 4, 7 kind 5 or 6;
// 8, 9 +0xd4 is 0 / not (0x42cf2a); 10, 11 it is 1 / not (0x42cf2d); 12, 13 it is 2 / not (0x42cf30). The write of +0xd4
// (a dword) is only on the last not-taken side. Kind 1 only reads +0xd4: the original has no jump there.
int __thiscall CityRelation(void *self)
{
    const u32 city = Address(self);
    const u32 kind = Byte(city + kCityKind); // 0x42cf12
    if (kind > 6) {                          // 0x42cf18
        Branch(0);
        return 7; // 0x42cf6f
    }
    Branch(1);
    switch (kind) { // 0x42cf1a
    case 0:
        Branch(2);
        return 5; // 0x42cf63
    case 1: {
        Branch(3);
        const u32 state = Dword(city + kCityState); // 0x42cf51
        return (state - 1u) != 0 ? 4 : 2;           // 0x42cf57 .. 0x42cf5f
    }
    case 2: {
        Branch(4);
        const u32 state = Dword(city + kCityState); // 0x42cf21
        if (state == 0) {                           // 0x42cf2a
            Branch(8);
            return 0; // 0x42cf48
        }
        Branch(9);
        if (state == 1) { // 0x42cf2d
            Branch(10);
            return 2; // 0x42cf3c
        }
        Branch(11);
        if (state == 2) { // 0x42cf30
            Branch(12);
            return 1; // 0x42cf42
        }
        Branch(13);
        SetDword(city + kCityState, 1); // 0x42cf32
        return 2;                       // 0x42cf3c
    }
    case 3:
        Branch(5);
        return 3; // 0x42cf4b
    case 4:
        Branch(6);
        return 6; // 0x42cf69
    default:
        Branch(7);
        return 7; // 0x42cf6f
    }
}

// 0x4ab9a0. The search starts after the used count (not at 0), wraps from 2,000 to 0 and stops where it began; it
// returns 0 with nothing written when the pool is full or no node has its flag set. The node taken is written in
// this order: its flag byte (+0x20) to 0, +0x18 and +0x1c, +0x10 and +0x14; then the used count (read again) raised
// by 1. The address returned is the node's +0x10 (pool + 0x10 + index * 20).
// Marks: 0, 1 the used count is 2,000 / not (0x4ab9ae); 2, 3 the next index reaches 2,000 (wraps to 0) / not
// (0x4ab9b8); 4, 5 the flag is not 0 (taken) / 0 (0x4ab9c9); 6, 7 the index reaches 2,000 / not (0x4ab9d1); 8, 9 the
// index is not the count again (next round) / is (0x4ab9d7). No marks for 0x4ab9be (the next index is the count: never,
// see below); the loop is therefore always entered and is tested at its bottom.
int __thiscall NodePoolAlloc(void *self, int first, int second, int third, int fourth)
{
    const u32 pool = Address(self);
    const u32 count = Dword(pool + kPoolCount); // 0x4ab9a0
    if (count == kPoolCapacity) {               // 0x4ab9a7
        Branch(0);
        return 0; // 0x4ab9d9
    }
    Branch(1);
    u32 index = count + 1; // 0x4ab9b0
    if (index == kPoolCapacity) { // 0x4ab9b3
        Branch(2);
        index = 0; // 0x4ab9ba
    } else {
        Branch(3);
    }
    // 0x4ab9bc: the original returns 0 here when the first slot to look at is the count's own; that never happens
    // (count + 1 is not count, and the wrap to 0 comes only from count 1999), so this side has no marks.
    if (index == count) { // 0x4ab9be
        return 0;
    }
    for (;;) {
        const u8 flag = Byte(pool + index * kPoolNodeSize + 0x20); // 0x4ab9c0 .. 0x4ab9c3
        if (flag != 0) {                                           // 0x4ab9c9
            Branch(4);
            break;
        }
        Branch(5);
        index += 1;                   // 0x4ab9cb
        if (index == kPoolCapacity) { // 0x4ab9cc
            Branch(6);
            index = 0; // 0x4ab9d3
        } else {
            Branch(7);
        }
        if (index != count) { // 0x4ab9d5
            Branch(8);
            continue;
        }
        Branch(9);
        return 0; // 0x4ab9d9
    }
    const u32 node = pool + index * kPoolNodeSize;
    SetByte(node + 0x20, 0);                                // 0x4ab9ec
    SetDword(node + 0x18, static_cast<u32>(fourth));        // 0x4ab9f0
    SetDword(node + 0x1c, static_cast<u32>(third));         // 0x4ab9f7
    SetDword(node + kPoolNodes, static_cast<u32>(first));   // 0x4aba01
    SetDword(node + kPoolNodes + 4, static_cast<u32>(second)); // 0x4aba07
    SetDword(pool + kPoolCount, Dword(pool + kPoolCount) + 1); // 0x4aba0a .. 0x4aba11
    return static_cast<s32>(node + kPoolNodes);
}

// 0x507d30. Every byte up to the first 0 is written back, a .. z (unsigned compare) lowered by 0x20; nothing is
// written when the first byte is 0. Marks: 0, 1 the first byte is 0 / not (0x507d38; also the loop's never entered /
// entered); 2, 3 the byte is below 'a' / not (0x507d3c); 4, 5 above 'z' / not (0x507d40); 6, 7 the next byte is not 0
// (next round) / is 0 (0x507d4c).
// eax: the original sets only al (the last byte read, 0) and leaves the caller's other bits, which C cannot give back;
// the registration has NoReturn(). Neither caller reads eax: both (0x50a52e and 0x50a985) load eax with a constant
// right after the call.
int __cdecl TextUpper(int text)
{
    u32 at = static_cast<u32>(text);
    u8 c = Byte(at); // 0x507d34
    if (c == 0) {    // 0x507d38
        Branch(0);
        return 0; // 0x507d4e
    }
    Branch(1);
    for (;;) {
        if (c < 0x61) { // 0x507d3c
            Branch(2);
        } else {
            Branch(3);
            if (c > 0x7a) { // 0x507d40
                Branch(4);
            } else {
                Branch(5);
                c = static_cast<u8>(c + 0xe0); // 0x507d42
            }
        }
        SetByte(at, c);       // 0x507d44
        c = Byte(at + 1);     // 0x507d46
        at += 1;              // 0x507d49
        if (c != 0) {         // 0x507d4c
            Branch(6);
            continue;
        }
        Branch(7);
        return 0; // 0x507d4e
    }
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::NoReturn;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

// The dword +0xd4 of each of the 22 foreign cities (0x23c bytes from 0x8fbac0).
constexpr u32 kCities = 0x8fbac0, kCitySize = 0x23c, kCityCount = 22;
const Region kCityRelationWrites[] = {{kCities + kCityState, 4, kCitySize, kCityCount}};

// Each pool's nodes (+0x10 .. +0x9c4f: the node flag byte of the last one is at +0x9c4c) and its used count (a dword).
constexpr u32 kPoolA = 0xda2ff8, kPoolB = 0xdacc50, kPoolNodesSize = kPoolCapacity * kPoolNodeSize;
const Region kNodePoolWrites[] = {{kPoolA + kPoolNodes, kPoolNodesSize},
                                  {kPoolA + kPoolCount, 4},
                                  {kPoolB + kPoolNodes, kPoolNodesSize},
                                  {kPoolB + kPoolCount, 4}};

// The three bytes of the file name's extension the callers keep at 0xf2a3f0 (a 0 follows at 0xf2a3f3).
const Region kTextUpperWrites[] = {{0xf2a3f0, 3}};

} // namespace

const Replaced kCityRelation{"city_relation", 0x42cf10, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x83, 0xf8, 0x06},
                             Thiscall(0), Stateful(&CityRelation, kCityRelationWrites), Branches(14)};
const Replaced kNodePoolAlloc{"node_pool_alloc", 0x4ab9a0, {0x8b, 0x91, 0x50, 0x9c, 0x00, 0x00, 0x53, 0x81},
                              Thiscall(4), Stateful(&NodePoolAlloc, kNodePoolWrites), Branches(10)};
const Replaced kTextUpper{"text_upper", 0x507d30, {0x8b, 0x4c, 0x24, 0x04, 0x8a, 0x01, 0x84, 0xc0},
                          Cdecl(1), Stateful(&TextUpper, kTextUpperWrites), NoReturn(), Branches(8)};

} // namespace zeus::reimpl
