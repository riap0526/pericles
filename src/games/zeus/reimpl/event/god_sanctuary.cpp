// Which building a god's sanctuary is, in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions: the jump past the table has a branch mark on each side, and each of
// the jump table's 14 distinct targets one mark; the comment at each mark gives the original's address. self is the
// address the game gives in ecx, read as it is (AtFixed). eax is returned as the original leaves it, all 32 bits;
// ecx, edx and the flags are not reproduced. science_names (0x4200f0) is still the original's and is called through
// its address.
#include "games/zeus/reimpl/event/god_sanctuary.h"

#include "core/hook/site.h"
#include "games/zeus/reimpl/figure_services.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::AtFixed;

namespace {

using u32 = std::uint32_t;
using s32 = std::int32_t;

using OneFn = int(__cdecl *)(int a);

constexpr u32 kGodNumber = 0x14; // dword of a god's record

} // namespace

// 0x4e8b40. Marks: 0 the number past 0xd (0x4e8b46, unsigned), 1 inside it; 2 .. 15 the table's targets for the
// numbers 0 .. 13 (0x4e8b48, table 0x4e8bb8). For god 1 science_names(0) picks the type without a jump: 0x62
// when the answer's low byte is not 0, else 0x55.
int __thiscall GodSanctuaryType(void *self)
{
    const u32 number = *AtFixed<volatile u32>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(self)) + kGodNumber);
    if (number > 0xdu) { // 0x4e8b43, 0x4e8b46
        Branch(0);
        return -1; // 0x4e8bb2
    }
    Branch(1);
    switch (number) { // 0x4e8b48
    case 0:
        Branch(2);
        return 0x54; // 0x4e8b4f
    case 1: {
        Branch(3);
        const u32 al = static_cast<u32>(core::site::Function<OneFn>(kScienceNamesSite)(0)) & 0xffu; // 0x4e8b57
        return al != 0 ? 0x62 : 0x55; // 0x4e8b5f .. 0x4e8b66
    }
    case 2: Branch(4); return 0x56;   // 0x4e8b6a
    case 3: Branch(5); return 0x57;   // 0x4e8b70
    case 4: Branch(6); return 0x58;   // 0x4e8b76
    case 5: Branch(7); return 0x59;   // 0x4e8b7c
    case 6: Branch(8); return 0x5a;   // 0x4e8b82
    case 7: Branch(9); return 0x5b;   // 0x4e8b88
    case 8: Branch(10); return 0x5c;  // 0x4e8b8e
    case 9: Branch(11); return 0x5d;  // 0x4e8b94
    case 10: Branch(12); return 0x5e; // 0x4e8b9a
    case 11: Branch(13); return 0x5f; // 0x4e8ba0
    case 12: Branch(14); return 0x60; // 0x4e8ba6
    default: Branch(15); return 0x61; // 0x4e8bac (number 13)
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// It writes nothing, and science_names (0x4200f0) only reads. Registered as stateful all the same, because
// core/reimpl lets a pure registration call only pure replaced functions, not an original run in both sides. A
// stateful registration needs a region: a dword outside the saved game that only 0x48a580 writes (neither this nor
// its callee reaches it), so declaring it changes nothing in what the comparison sees.
const Region kNoWrites[] = {{0x91ea0c, 4}};
const Callee kScienceCallees[] = {Twice(kScienceNamesSite)};

} // namespace

const Replaced kGodSanctuaryType{"god_sanct_type", 0x4e8b40, {0x8b, 0x41, 0x14, 0x83, 0xf8, 0x0d, 0x77, 0x6a},
                                 Thiscall(0), Stateful(&GodSanctuaryType, kNoWrites), Calls(kScienceCallees),
                                 Branches(16)};

} // namespace zeus::reimpl
