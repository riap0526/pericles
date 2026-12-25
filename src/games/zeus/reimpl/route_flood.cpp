// Six flood fills of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57),
// written from its disassembly.
//
// Five of them are the search of route_reach.cpp with another end: a target (0x5883e0, the same bytes as 0x5894f0 but
// for the mask), the first tile of a list by marks (0x588b20), a tile of a list compared from its end or its start
// (0x58a4d0, 0x58a8c0), or none (0x58b3c0). They share the four neighbours here; each of them has its own start and
// end, written out read by read and write by write as the original does them (where they keep the queue's head in a
// register rather than reading it again, where they put the start into the queue from), so that a start outside the
// table, whose writes land on the search's own numbers, comes out the same. The four neighbours are the original's
// four blocks, one after the other, so there is no loop with a "not entered" side; the search always takes its start
// first, and nothing jumps past its loop either.
//
// The sixth (0x492120) labels a region with a ring of 1000 tiles that is not checked for overflow: past 1000 waiting
// tiles the tail runs over the head, as in the original.
//
// Every game variable is reached through At with the game's addresses, the grids by an unchecked tile at the address
// itself (core/hook/site.h AtFixed); the tile arithmetic is kept in 32 bits and no tile is checked against the
// table's ends, as in the original. A list argument is the caller's pointer (its stack or the game's data) and is
// read as one, an entry at a time from where the original reads it. eax is returned as the original leaves it, all 32
// bits; ecx, edx and the flags are not reproduced (no call site reads them).
#include "games/zeus/reimpl/route_flood.h"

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
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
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
void SetFixedByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
// An entry of the caller's list, at the place the original computes (32 bits, wrapping).
u32 ListEntry(u32 address)
{
    return *reinterpret_cast<const volatile u32 *>(static_cast<std::uintptr_t>(address));
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

constexpr u32 kTiles = 0xcb10; // 228 rows of 228 tiles; also the places of the queue
constexpr s32 kLast = 0xcb0f;
constexpr u32 kRow = 0xe4;

// All of it set to 0, from the first tile up.
void ClearTable(u32 base)
{
    for (u32 i = 0; i < kTiles; ++i) {
        SetDword(base + i * 4u, 0);
    }
}

u32 Tile(int x, int y)
{
    return Dword(kMapStartOffset) + U(y) * kRow + U(x);
}

enum class Step { kSeen, kBlocked, kQueued, kWrapped };

// One neighbour: in when its distance is still 0 and one of the mask's bits is in its word; then its distance, then
// its place at the tail (read from memory after the distance is written). tail is eax, which the original keeps from
// the last neighbour that went in and compares with the head at the end of the round.
Step Neighbour(u32 tile, u32 mask, u32 distance, u32 &tail)
{
    if (FixedDword(tile * 4u + kRoutingDistanceGrid) != 0) {
        return Step::kSeen;
    }
    if ((FixedWord(tile * 2u + kRoutingBits) & mask) == 0) {
        return Step::kBlocked;
    }
    SetFixedDword(tile * 4u + kRoutingDistanceGrid, distance);
    tail = Dword(kRoutingTail);
    SetFixedDword(tail * 4u + kRoutingQueue, tile);
    ++tail;
    SetDword(kRoutingTail, tail);
    if (S(tail) <= kLast) {
        return Step::kQueued;
    }
    tail = 0;
    SetDword(kRoutingTail, 0);
    return Step::kWrapped;
}

// The four neighbours of the tile taken, in the original's order. Marks 0 .. 23, the same in all five; the addresses
// are 0x5883e0's (the others have the same three jumps a neighbour at their own places).
void Spread(u32 at, u32 mask, u32 &tail)
{
    const u32 distance = FixedDword(at * 4u + kRoutingDistanceGrid) + 1u; // 0x588489, 0x588496
    // North: 0x58849f, 0x5884a9, 0x5884c9.
    switch (Neighbour(at - kRow, mask, distance, tail)) {
    case Step::kSeen: Branch(0); break;
    case Step::kBlocked:
        Branch(1);
        Branch(2);
        break;
    case Step::kQueued:
        Branch(1);
        Branch(3);
        Branch(4);
        break;
    case Step::kWrapped:
        Branch(1);
        Branch(3);
        Branch(5);
        break;
    }
    // East: 0x5884dd, 0x5884e7, 0x588507.
    switch (Neighbour(at + 1u, mask, distance, tail)) {
    case Step::kSeen: Branch(6); break;
    case Step::kBlocked:
        Branch(7);
        Branch(8);
        break;
    case Step::kQueued:
        Branch(7);
        Branch(9);
        Branch(10);
        break;
    case Step::kWrapped:
        Branch(7);
        Branch(9);
        Branch(11);
        break;
    }
    // South: 0x58851e, 0x588528, 0x588548.
    switch (Neighbour(at + kRow, mask, distance, tail)) {
    case Step::kSeen: Branch(12); break;
    case Step::kBlocked:
        Branch(13);
        Branch(14);
        break;
    case Step::kQueued:
        Branch(13);
        Branch(15);
        Branch(16);
        break;
    case Step::kWrapped:
        Branch(13);
        Branch(15);
        Branch(17);
        break;
    }
    // West: 0x58855a, 0x588564, 0x588585.
    switch (Neighbour(at - 1u, mask, distance, tail)) {
    case Step::kSeen: Branch(18); break;
    case Step::kBlocked:
        Branch(19);
        Branch(20);
        break;
    case Step::kQueued:
        Branch(19);
        Branch(21);
        Branch(22);
        break;
    case Step::kWrapped:
        Branch(19);
        Branch(21);
        Branch(23);
        break;
    }
}

// The start of 0x5883e0, 0x58a4d0 and 0x58a8c0 (0x588b20 the same after its list): the start's offset written, one
// search more, its distance 1, the queue's first place read back from the start's offset, head 0, tail 1.
void Begin(int x, int y)
{
    const u32 start = Tile(x, y);
    const u32 searches = Dword(kRoutingSearchCount);
    SetDword(kRoutingDestOffset, start);
    SetDword(kRoutingSearchCount, searches + 1u);
    SetFixedDword(start * 4u + kRoutingDistanceGrid, 1);
    SetDword(kRoutingQueue, Dword(kRoutingDestOffset));
    SetDword(kRoutingHead, 0);
    SetDword(kRoutingTail, 1);
}

// The head one further, back to 0 past the last place (marks 24, 25), read again from memory by the three that keep
// it there.
u32 NextHead()
{
    const u32 head = Dword(kRoutingHead) + 1u;
    SetDword(kRoutingHead, head);
    if (S(head) <= kLast) {
        Branch(24);
        return head;
    }
    Branch(25);
    SetDword(kRoutingHead, 0);
    return 0;
}

} // namespace

// 0x5883e0. Marks: 0 .. 23 the neighbours; 24, 25 the head wrapped (0x5885a1); 26, 27 the queue empty (0x5885b3);
// 28, 29 the target taken (0x588483); 30 .. 33 the target's end tests (0x5885bb, 0x5885c6).
int __cdecl FloodReach17d(int x1, int y1, int x2, int y2)
{
    ClearTable(kRoutingDistanceGrid); // 0x5883ef
    SetDword(kRoutingFlag, 1);        // 0x5883f9
    Begin(x1, y1);                    // 0x588408 .. 0x58845a
    const u32 target = Tile(x2, y2);  // 0x588457 .. 0x588472
    u32 tail = 1;
    for (;;) {
        const u32 at = FixedDword(Dword(kRoutingHead) * 4u + kRoutingQueue); // 0x588474
        if (at == target) {                                             // 0x588483
            Branch(28);
            break;
        }
        Branch(29);
        Spread(at, 0x17d, tail);
        NextHead();
        if (Dword(kRoutingHead) != tail) { // 0x5885ad
            Branch(26);
            continue;
        }
        Branch(27);
        break;
    }
    if (S(target) < 0) { // 0x5885bb
        Branch(30);
        return 0;
    }
    Branch(31);
    if (FixedDword(target * 4u + kRoutingDistanceGrid) == 0) { // 0x5885c6
        Branch(32);
        return 0;
    }
    Branch(33);
    return 1;
}

// 0x588b20. Marks: 0 .. 27 as above (0x588d00, 0x588d0c); 28, 29 an empty list (0x588b51); 30 .. 33 an entry below 0
// or past the table (0x588b5e, 0x588b65); 34, 35 the list's loop (0x588b79); 36, 37 a marked tile taken (0x588bdf);
// 38, 39 its mark less 1 below 0 (0x588d20: a tile outside the table reads another number there).
int __cdecl FloodFirstListed(int x, int y, const int *list, int n)
{
    ClearTable(kRoutingDistanceGrid); // 0x588b2f
    ClearTable(kFloodListMarks);      // 0x588b3b
    SetDword(kRoutingFlag, 1);        // 0x588b48
    if (n == 0) {                     // 0x588b51
        Branch(28);
    }
    else {
        Branch(29);
        u32 i = U(n) - 1u;
        u32 entry = static_cast<u32>(reinterpret_cast<std::uintptr_t>(list)) + i * 4u; // 0x588b57
        for (;;) {
            const s32 t = S(ListEntry(entry)); // 0x588b5a
            if (t < 0) {                       // 0x588b5e
                Branch(30);
            }
            else {
                Branch(31);
                if (t >= S(kTiles)) { // 0x588b65
                    Branch(32);
                }
                else {
                    Branch(33);
                    SetFixedDword(U(t) * 4u + kFloodListMarks, i + 1u); // 0x588b6a
                }
            }
            const u32 was = i;
            --i;
            entry -= 4u;
            if (was != 0) { // 0x588b79
                Branch(34);
                continue;
            }
            Branch(35);
            break;
        }
    }
    Begin(x, y); // 0x588b7b .. 0x588bca
    u32 head = 0, tail = 1;
    for (;;) {
        const u32 at = FixedDword(head * 4u + kRoutingQueue);         // 0x588bcf
        if (FixedDword(at * 4u + kFloodListMarks) != 0) {             // 0x588bdf
            Branch(36);
            const u32 less = FixedDword(at * 4u + kFloodListMarks) - 1u; // 0x588d18, 0x588d1f
            if (S(less) < 0) {                                       // 0x588d20
                Branch(38);
                return 0;
            }
            Branch(39);
            return S(less + 1u);
        }
        Branch(37);
        Spread(at, 0x11d, tail);
        head = NextHead();
        if (head != tail) { // 0x588d0c
            Branch(26);
            continue;
        }
        Branch(27);
        return 0;
    }
}

// 0x58a4d0. Marks: 0 .. 27 as above (0x58a692, 0x58a6a4); 28, 29 an empty list (0x58a55a); 30, 31 the entry is the
// tile (0x58a565); 32, 33 the list's loop (0x58a573); 34, 35 the place found below 0 (0x58a6b3: n below 0).
int __cdecl FloodFindLast(int x, int y, const int *list, int n)
{
    ClearTable(kRoutingDistanceGrid); // 0x58a4e4
    SetDword(kRoutingFlag, 1);        // 0x58a4fb
    Begin(x, y);                      // 0x58a504 .. 0x58a544
    u32 tail = 1;
    for (;;) {
        const u32 at = FixedDword(Dword(kRoutingHead) * 4u + kRoutingQueue); // 0x58a551
        if (n == 0) {                                                  // 0x58a55a
            Branch(28);
        }
        else {
            Branch(29);
            s32 i = S(U(n) - 1u);
            u32 entry = static_cast<u32>(reinterpret_cast<std::uintptr_t>(list)) + U(i) * 4u; // 0x58a560
            for (;;) {
                if (ListEntry(entry) == at) { // 0x58a565
                    Branch(30);
                    if (i < 0) { // 0x58a6b3
                        Branch(34);
                        return 0;
                    }
                    Branch(35);
                    return i + 1;
                }
                Branch(31);
                const s32 was = i;
                i = S(U(i) - 1u);
                entry -= 4u;
                if (was != 0) { // 0x58a573
                    Branch(32);
                    continue;
                }
                Branch(33);
                break;
            }
        }
        Spread(at, 0x19c, tail);
        NextHead();
        if (Dword(kRoutingHead) != tail) { // 0x58a69e
            Branch(26);
            continue;
        }
        Branch(27);
        return 0;
    }
}

// 0x58a8c0. Marks: 0 .. 27 as above (0x58aa77, 0x58aa89); 28, 29 n 0 or below (0x58a94b); 30, 31 the entry is the
// tile (0x58a951); 32, 33 the list's loop (0x58a95d). The place found is never below 0 (it counts up from 0 while
// below n, a signed number): the jump at 0x58aa98 cannot be taken and has no mark.
int __cdecl FloodFindFirst(int x, int y, const int *list, int n)
{
    ClearTable(kRoutingDistanceGrid); // 0x58a8d4
    SetDword(kRoutingFlag, 1);        // 0x58a8ea
    Begin(x, y);                      // 0x58a8f5 .. 0x58a935
    u32 tail = 1;
    for (;;) {
        const u32 at = FixedDword(Dword(kRoutingHead) * 4u + kRoutingQueue); // 0x58a940
        if (n <= 0) {                                                  // 0x58a94b
            Branch(28);
        }
        else {
            Branch(29);
            s32 i = 0;
            u32 entry = static_cast<u32>(reinterpret_cast<std::uintptr_t>(list));
            for (;;) {
                if (ListEntry(entry) == at) { // 0x58a951
                    Branch(30);
                    return i + 1;
                }
                Branch(31);
                ++i;
                entry += 4u;
                if (i < n) { // 0x58a95d
                    Branch(32);
                    continue;
                }
                Branch(33);
                break;
            }
        }
        Spread(at, 0x10c, tail);
        NextHead();
        if (Dword(kRoutingHead) != tail) { // 0x58aa83
            Branch(26);
            continue;
        }
        Branch(27);
        return 0;
    }
}

// 0x58b3c0. Marks: 0 .. 27 as above (0x58b54b, 0x58b557). The start goes into the queue from the register, not read
// back; the head stays in a register.
int __cdecl FloodAll(int x, int y)
{
    ClearTable(kRoutingDistanceGrid); // 0x58b3d2
    SetDword(kRoutingFlag, 1);        // 0x58b3dd
    const u32 start = Tile(x, y);     // 0x58b3e8 .. 0x58b400
    const u32 searches = Dword(kRoutingSearchCount);
    SetDword(kRoutingDestOffset, start);          // 0x58b403
    SetDword(kRoutingSearchCount, searches + 1u); // 0x58b408
    SetFixedDword(start * 4u + kRoutingDistanceGrid, 1); // 0x58b40e
    SetDword(kRoutingQueue, start);               // 0x58b415
    SetDword(kRoutingHead, 0);                    // 0x58b41e
    SetDword(kRoutingTail, 1);                    // 0x58b424
    u32 head = 0, tail = 1;
    for (;;) {
        const u32 at = FixedDword(head * 4u + kRoutingQueue); // 0x58b429
        Spread(at, 0x10c, tail);
        head = NextHead();
        if (head != tail) { // 0x58b555
            Branch(26);
            continue;
        }
        Branch(27);
        return S(tail);
    }
}

// 0x492120. eax is carried as the original's register is, to the one ret: the head read on an empty queue; the head
// + 1 (or 1000) after a tile taken from the queue, or else what the four neighbours left (the last one's offset, or
// the count of tiles taken next in a row if that one was taken next) when the next tile is below 0; the count + 1
// (0xcb11) after 0xcb10 tiles. "No next tile" is edx -1, a value: a neighbour whose offset is -1 taken next leaves it
// looking like none. Marks: 0, 1 none of the bits 0x10c (0x49217d); 2, 3 without the bit 8 (0x492182); 4, 5 the
// terrain without 0x400 (0x49218e); 6, 7 a label there (0x492198); 8, 9 a next tile already (0x4921ba); 10, 11 the
// tail wrapped (0x4921d9); 12, 13 the four neighbours' loop, a fixed count tested at the bottom (0x4921e6); 14, 15 a
// next tile (0x4921eb); 16, 17 the queue empty (0x4921f4); 18, 19 the head wrapped (0x492208); 20, 21 more than 30 in
// a row (0x49221b); 22, 23 the next tile below 0 (0x49222d); 24, 25 the count (0x492240).
int __cdecl RegionLabel(int tile, int label)
{
    u32 sub = Dword(kRegionSubLabel); // 0x492122 (ebx)
    for (u32 i = 0; i < kRegionQueueSize; ++i) { // 0x492137
        SetFixedDword(kRegionQueue + i * 4u, 0);
    }
    u32 eax = 0;
    u32 at = U(tile); // edi
    u32 tail = 0;     // ebp
    SetDword(kRegionHead, 0);  // 0x49213f
    SetDword(kRegionTail, 0);  // 0x492145
    u32 count = 1;             // 0x49214b
    const u8 mark = static_cast<u8>(U(label));
    for (;;) {
        eax = (eax & ~0xffu) | mark;                    // 0x492153
        SetFixedByte(at + kRegionSubTable, static_cast<u8>(sub)); // 0x492157
        SetFixedByte(at + kRegionLabels, mark);                    // 0x49215d
        u32 next = 0xffffffffu;                               // 0x492163 (edx)
        u32 offset = kRegionOffsets;                          // 0x492166
        for (;;) {
            eax = Dword(offset) + at;                       // 0x49216b, 0x49216d
            const u32 bits = FixedWord(eax * 2u + kRoutingBits); // 0x49216f
            bool through = false;
            if ((bits & 0x10cu) == 0) { // 0x49217d
                Branch(0);
            }
            else {
                Branch(1);
                if ((bits & 8u) == 0) { // 0x492182
                    Branch(2);
                    through = true;
                }
                else {
                    Branch(3);
                    if ((FixedDword(eax * 4u + kTerrainGrid) & 0x400u) == 0) { // 0x49218e
                        Branch(4);
                    }
                    else {
                        Branch(5);
                        through = true;
                    }
                }
            }
            if (through) {
                if (FixedByte(eax + kRegionLabels) != 0) { // 0x492198
                    Branch(6);
                }
                else {
                    Branch(7);
                    SetFixedByte(eax + kRegionSubTable, static_cast<u8>(sub)); // 0x49219e
                    SetFixedByte(eax + kRegionLabels, mark);                   // 0x4921a4
                    SetDword(kRegionSize, Dword(kRegionSize) + 1u);       // 0x4921aa .. 0x4921b4
                    if (next != 0xffffffffu) {                            // 0x4921ba
                        Branch(8);
                        SetFixedDword(kRegionQueue + tail * 4u, eax); // 0x4921cb
                        ++tail;
                        if (S(tail) < S(kRegionQueueSize)) { // 0x4921d9
                            Branch(10);
                        }
                        else {
                            Branch(11);
                            tail = 0;
                        }
                    }
                    else {
                        Branch(9);
                        next = eax;                         // 0x4921bc
                        eax = Dword(kRegionRun) + 1u;       // 0x4921be
                        SetDword(kRegionRun, eax);          // 0x4921c4
                    }
                }
            }
            offset += 4u;
            if (offset < kRegionOffsets + 16u) { // 0x4921e6
                Branch(12);
                continue;
            }
            Branch(13);
            break;
        }
        if (next != 0xffffffffu) { // 0x4921eb
            Branch(14);
        }
        else {
            Branch(15);
            eax = Dword(kRegionHead); // 0x4921ed
            if (eax == tail) {        // 0x4921f4
                Branch(16);
                break;
            }
            Branch(17);
            next = FixedDword(eax * 4u + kRegionQueue); // 0x4921f6
            ++eax;
            SetDword(kRegionHead, eax); // 0x492203
            if (S(eax) < S(kRegionQueueSize)) { // 0x492208
                Branch(18);
            }
            else {
                Branch(19);
                SetDword(kRegionHead, 0); // 0x49220a
            }
        }
        if (S(Dword(kRegionRun)) <= 30) { // 0x49221b
            Branch(20);
        }
        else {
            Branch(21);
            ++sub;                   // 0x49221d
            SetDword(kRegionRun, 0); // 0x49221e
        }
        at = next;          // 0x49222b
        if (S(next) <= -1) { // 0x49222d
            Branch(22);
            break;
        }
        Branch(23);
        const u32 was = count; // 0x49222f
        eax = count + 1u;
        count = eax;
        if (S(was) < S(kTiles)) { // 0x492240
            Branch(24);
            continue;
        }
        Branch(25);
        break;
    }
    SetDword(kRegionTail, tail);   // 0x492247
    SetDword(kRegionSubLabel, sub); // 0x49224e
    return S(eax);
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

// The distances (with a row of 228 dwords either side: the original writes there for a neighbour of a tile on the
// table's first or last row that the mask lets through), the queue, and the search's numbers.
const Region kFloodWrites[] = {{kRoutingDistanceGrid - kRow * 4, (kTiles + 2 * kRow) * 4},
                               {kRoutingQueue, kTiles * 4},
                               {kRoutingSearchCount, 4},
                               {kRoutingDestOffset, 12},
                               {kRoutingFlag, 4}};
// The same and the list's marks (written only inside the table).
const Region kFloodListWrites[] = {{kFloodListMarks, kTiles * 4},
                                   {kRoutingDistanceGrid - kRow * 4, (kTiles + 2 * kRow) * 4},
                                   {kRoutingQueue, kTiles * 4},
                                   {kRoutingSearchCount, 4},
                                   {kRoutingDestOffset, 12},
                                   {kRoutingFlag, 4}};
// The region's numbers and its queue (0x91d880 .. 0x91e833), and the two byte tables, one right after the other, with a
// row of 228 bytes before the first and after the second: the original writes there for a neighbour of a tile on the
// table's first or last row that passes.
const Region kRegionWrites[] = {{kRegionSize, kRegionQueue + kRegionQueueSize * 4 - kRegionSize},
                                {kRegionSubTable - kRow, kRegionLabels + kTiles + kRow - (kRegionSubTable - kRow)}};
static_assert(kRegionLabels == kRegionSubTable + kTiles, "the two byte tables are one right after the other");

} // namespace

const Replaced kFloodReach17d{"flood_reach_17d", 0x5883e0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, Cdecl(4),
                              Stateful(&FloodReach17d, kFloodWrites), Branches(34)};
const Replaced kFloodFirstListed{"flood_first_listed", 0x588b20, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00},
                                 Cdecl(4), Stateful(&FloodFirstListed, kFloodListWrites), Branches(40)};
const Replaced kFloodFindLast{"flood_find_last", 0x58a4d0, {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}, Cdecl(4),
                              Stateful(&FloodFindLast, kFloodWrites), Branches(36)};
const Replaced kFloodFindFirst{"flood_find_first", 0x58a8c0, {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}, Cdecl(4),
                               Stateful(&FloodFindFirst, kFloodWrites), Branches(34)};
const Replaced kFloodAll{"flood_all", 0x58b3c0, {0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00, 0x33}, Cdecl(2),
                         Stateful(&FloodAll, kFloodWrites), Branches(28)};
const Replaced kRegionLabel{"region_label", 0x492120, {0x51, 0x53, 0x8b, 0x1d, 0x88, 0xd8, 0x91, 0x00}, Cdecl(2),
                            Stateful(&RegionLabel, kRegionWrites), Branches(26)};

} // namespace zeus::reimpl
