// The two agora targets of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Neither has a conditional jump, so there are no branch marks. The object is written at the address its caller gives
// (core/hook/site.h AtFixed). The two tables of methods are the exe's own: only their addresses are written. ecx, edx
// and the flags are not reproduced.
#include "games/zeus/reimpl/figure/agora_targets.h"

#include "core/hook/site.h"
#include "games/zeus/reimpl/record_inits.h"

#include <cstdint>

namespace zeus::reimpl {

using core::site::At;
using core::site::AtFixed;

namespace {

using u32 = std::uint32_t;

using CtorFn = int(__thiscall *)(void *self, int building, int kind, int x, int y);

constexpr u32 kCommonMethods = 0x5d839c;
constexpr u32 kGrandMethods = 0x5d83b4;
constexpr DWORD kPlacement = 0x665e44; // dword, not saved

u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}

} // namespace

// 0x40d7b0.
int __thiscall CommonAgoraTargetCtor(void *self, int building, int kind, int x, int y)
{
    core::reimpl::Function<CtorFn>(kGotoTargetCtor)(self, building, kind, x, y); // 0x40d7c9
    *AtFixed<volatile u32>(Address(self)) = kCommonMethods;                      // 0x40d7ce
    return static_cast<int>(Address(self));
}

// 0x40d7e0.
int __thiscall GrandAgoraTargetCtor(void *self, int building, int kind, int x, int y)
{
    core::reimpl::Function<CtorFn>(kGotoTargetCtor)(self, building, kind, x, y); // 0x40d7f9
    *AtFixed<volatile u32>(Address(self)) = kGrandMethods;                       // 0x40d7fe
    const u32 placement = *At<volatile u32>(kPlacement);                         // 0x40d804
    *At<volatile u32>(kPlacement) = placement & 1u;                              // 0x40d80c
    return static_cast<int>(Address(self));
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::StatefulBuffers;
using core::reimpl::Thiscall;

namespace {

// The object is on the caller's stack (not declared).
const Region kGrandWrites[] = {{kPlacement, 4}};
const Callee kTargetCallees[] = {Ours(kGotoTargetCtor)};

} // namespace

// Both functions start with the same eight bytes.
const Replaced kCommonAgoraTargetCtor{"target_ctor_3f", 0x40d7b0, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x08},
                                      Thiscall(4), StatefulBuffers(&CommonAgoraTargetCtor), Calls(kTargetCallees),
                                      Branches(0)};
const Replaced kGrandAgoraTargetCtor{"target_ctor_40", 0x40d7e0, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x08},
                                     Thiscall(4), Stateful(&GrandAgoraTargetCtor, kGrandWrites), Calls(kTargetCallees),
                                     Branches(0)};

} // namespace zeus::reimpl
