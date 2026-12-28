// The turn of the random numbers of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (random_draw.h).
#include "games/zeus/reimpl/city/random_draw.h"

#include "games/zeus/replaced.h"

namespace zeus::reimpl {

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

constexpr Region kDrawWrites[] = {::zeus::replaced::kRandomStateWrites};

} // namespace

// 0x4488c0. Marks: 0 .. 5 those of the turn.
int __cdecl RandomGenerateNext()
{
    return static_cast<int>(RandomDraw(0));
}

const Replaced kRandomGenerateNext{"random_next", 0x4488c0, {0xa1, 0x24, 0x36, 0xf1, 0x00, 0x8b, 0x0d, 0xd4}, Cdecl(0),
                                   Stateful(&RandomGenerateNext, kDrawWrites), Branches(6)};

} // namespace zeus::reimpl
