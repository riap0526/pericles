// The rectangle version of the desirability spread of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// It writes no memory itself: each ring goes to the original's ring function (0x493700), called through its address
// in the game, once a ring, in the original's order and with the original's arguments. The code follows the
// original's instructions one by one, so that every conditional jump of the original has a branch mark on each of its
// sides here; the comment at each mark gives the original's address.
//
// The arithmetic is done on 32-bit unsigned values, so it wraps as the original's does; the comparisons are signed, as
// the original's jumps are. The original keeps the rings left, the current value and y1 - x1 in its own argument
// slots; the caller drops them right after the call, and the core gives this function its own copy of the arguments,
// so plain locals do the same here. eax is not reproduced: with a range of 0 or less the original returns whatever
// eax held before the call, and none of its call sites reads eax (the registration compares none of it).
#include "games/zeus/reimpl/desirability_rect.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;

namespace {

using u32 = std::uint32_t;
using s32 = std::int32_t;

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

using RingFn = int(__cdecl *)(int x0, int y0, int x1, int y1, int value);

} // namespace

const core::site::Site kDesirabilityAddRing{"desirability_add_ring", 0x493700,
                                            {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24}};

// 0x4937b0.
int __cdecl DesirabilityAddRect(int x0, int y0, int x1, int y1, int value, int every, int step, int range)
{
    u32 ecx = static_cast<u32>(range); // 0x4937b0
    u32 ebx = 1;                       // 0x4937b8
    if (S(ecx) <= 6) {                 // 0x4937bd
        Branch(0);
    }
    else {
        Branch(1);
        ecx = 6; // 0x4937bf
    }
    if (S(ecx) <= 0) { // 0x4937c6: the loop is not entered
        Branch(2);
        return 0; // 0x49382c: eax as it was (not compared)
    }
    Branch(3);
    u32 left = ecx;                                         // 0x4937db: the rings left, in the range's slot
    const u32 ebp = static_cast<u32>(y0) - static_cast<u32>(x0); // 0x4937df
    const u32 dy = static_cast<u32>(y1) - static_cast<u32>(x1);  // 0x4937e1 .. 0x4937e3: in x1's slot
    u32 esi = static_cast<u32>(x1);                         // 0x4937d2
    u32 edi = static_cast<u32>(x0);                         // 0x4937d7
    u32 val = static_cast<u32>(value);                      // the value's slot
    const RingFn ring = core::site::Function<RingFn>(kDesirabilityAddRing);
    for (;;) {
        const u32 eax = dy + esi;  // 0x4937e9 .. 0x4937f1: y1 + k
        const u32 edx = edi + ebp; // 0x4937f5: y0 - k
        ring(S(edi), S(edx), S(esi), S(eax), S(val)); // 0x4937f3 .. 0x4937fb: (x0 - k, y0 - k, x1 + k, y1 + k, value)
        ++ebx;                                        // 0x493807
        if (S(ebx) < every) {                         // 0x49380a
            Branch(4);
        }
        else {
            Branch(5);
            val += static_cast<u32>(step); // 0x49380c .. 0x493818
            ebx = 0;                       // 0x493816
        }
        ++esi;  // 0x493820
        --edi;  // 0x493821
        --left; // 0x493822 .. 0x493823
        if (left != 0) { // 0x493827
            Branch(6);
            continue;
        }
        Branch(7);
        break;
    }
    return 0; // 0x49382d: eax is the rings left, 0 (not compared)
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::NoReturn;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// What the ring function writes: the grid's byte at map start + row * 228 + column. The rows and columns of a ring are
// within 6 tiles (the clamped range) of the rectangle, and the rectangles its callers give are a building's tile plus
// offsets of -4 .. +6, so with the map's start offset 229 the offset runs from 229 - 10 * 228 - 10 = -2061 to
// 229 + 237 * 228 + 237 = 54502: the whole grid (51,984 bytes), the 2,061 bytes before it and the 2,519 after it,
// 0xc9acdb .. 0xca89ce.
const Region kAddRectWrites[] = {{0xc9acdb, 56564}};
static_assert(0xc9acdb == kDesirabilityGrid - 2061 && 0xc9acdb + 56564 == kDesirabilityGrid + 54502 + 1);

const Callee kAddRectCallees[] = {Twice(kDesirabilityAddRing)};

} // namespace

const Replaced kDesirabilityAddRect{"desirability_add_rect", 0x4937b0, {0x8b, 0x4c, 0x24, 0x20, 0x53, 0x83, 0xf9, 0x06},
                                    Cdecl(8), Stateful(&DesirabilityAddRect, kAddRectWrites), NoReturn(),
                                    Calls(kAddRectCallees), Branches(8)};

} // namespace zeus::reimpl
