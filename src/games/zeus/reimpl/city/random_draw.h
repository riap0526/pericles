// One turn of the random numbers of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), our own implementation (core/reimpl). Without the
// environment variables core/reimpl reads, none of this runs.
//
// The original has the turn as a function of its own (0x4488c0) and, in many functions, a copy the compiler put in
// place of the call. A replaced function whose original holds such a copy holds this one: it calls 0x4488c0 no more
// than the original does, so that the calls the two make can be compared. The registration of 0x4488c0 runs the same
// code, which is so compared with the original function directly.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

#include <cstdint>

namespace zeus::reimpl {

// The state (games/zeus/replaced.h kRandomStateWrites): the place in the list, the list of 100 (written, never read),
// what is taken from the two registers after a turn, and the registers.
constexpr std::uint32_t kRandomPlace = 0xf13624, kRandomList = 0xf13628;
constexpr std::uint32_t kRandomSecond15 = 0xf137c4, kRandomSecond7 = 0xf137c8, kRandomSecond3 = 0xf137cc;
constexpr std::uint32_t kRandom15 = 0xf137d0, kRandom7 = 0xf137d4, kRandom3 = 0xf137d8;
constexpr std::uint32_t kRandomRegisterB = 0xf137e0, kRandomRegisterA = 0xf137e4;

// The branch marks one turn has.
constexpr int kRandomDrawMarks = 6;

// One turn. first: the function's own number of the turn's marks, of which there are kRandomDrawMarks: + 0 the place
// came to the list's end, + 1 not (0x4488db); + 2, + 3 the bit that goes into the first register is 0, 1 (0x44891f);
// + 4, + 5 the same for the second (0x448929). The 31 rounds are counted down and tested at the loop's end. The list is
// written at the place as it is (0 .. 99 in a game: every writer keeps it there; it is not checked). Returns what the
// function leaves in eax (0x448954).
inline std::uint32_t RandomDraw(int first)
{
    using core::reimpl::Branch;
    using core::site::At;
    using core::site::AtFixed;
    using u32 = std::uint32_t;
    volatile u32 *const place = At<volatile u32>(kRandomPlace);
    u32 at = *place;                                                              // 0x4488c0
    *AtFixed<volatile u32>(kRandomList + at * 4) = *At<volatile u32>(kRandom7); // 0x4488cb
    ++at;
    *place = at;                                // 0x4488d6
    if (static_cast<std::int32_t>(at) >= 100) { // 0x4488db
        Branch(first + 0);
        *place = 0;
    }
    else {
        Branch(first + 1);
    }
    u32 b = *At<volatile u32>(kRandomRegisterB); // 0x4488e7
    u32 a = *At<volatile u32>(kRandomRegisterA); // 0x4488ef
    for (int round = 31; round != 0; --round) {
        const u32 intoA = ((a >> 4) ^ a) & 1u;
        const u32 intoB = ((b >> 4) ^ b) & 1u;
        a >>= 1;
        b >>= 1;
        if (intoA == 0) { // 0x44891f
            Branch(first + 2);
        }
        else {
            Branch(first + 3);
            a |= 0x40000000u;
        }
        if (intoB == 0) { // 0x448929
            Branch(first + 4);
        }
        else {
            Branch(first + 5);
            b |= 0x40000000u;
        }
    }
    *At<volatile u32>(kRandomRegisterA) = a;
    *At<volatile u32>(kRandom15) = a & 0x7fffu;
    *At<volatile u32>(kRandom7) = a & 0x7fu;
    *At<volatile u32>(kRandomRegisterB) = b;
    *At<volatile u32>(kRandom3) = a & 7u;
    *At<volatile u32>(kRandomSecond15) = b & 0x7fffu;
    *At<volatile u32>(kRandomSecond7) = b & 0x7fu;
    *At<volatile u32>(kRandomSecond3) = b & 7u;
    return b & 0x7fffu;
}

// 0x4488c0: one turn. No caller reads what it leaves in eax.
int __cdecl RandomGenerateNext();

extern const core::reimpl::Replaced kRandomGenerateNext;

} // namespace zeus::reimpl
