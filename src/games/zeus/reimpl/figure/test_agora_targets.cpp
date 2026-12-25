// Offline test of games/zeus/reimpl/figure/agora_targets (0x40d7b0, 0x40d7e0), against what the disassembly of Zeus.exe
// 2.1.4.0 says they do, on a copy of the game's address range with a fake 0x40bc20 (no game, no DLL). The test places
// its data at addresses it writes as literals, not the implementation's constants.
//
// The fake records this and its arguments and writes what the real one may: +0 .. +0x13 and +0x15 of the object, with
// the dword at 0x665e44 as it stood then, so that a mask applied too early shows. Cases with literals and random ones
// against a second model: eax, all of the memory, the call, only the object and the declared dword written. Neither
// function has a branch. That ours is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/figure/agora_targets.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitCtorFn = 0x40bc20, kLitGlobal = 0x665e44, kObject = 0x650100;

int __thiscall FakeCtor(void *self, int building, int kind, int x, int y)
{
    Record(kLitCtorFn, Where(self), static_cast<u32>(building), static_cast<u32>(kind), static_cast<u32>(x),
           static_cast<u32>(y));
    const u32 at = Where(self);
    Wr<u32>(at, 0x5d8384);
    Wr<u32>(at + 4, static_cast<u32>(building));
    Wr<u32>(at + 8, static_cast<u32>(x));
    Wr<u32>(at + 0xc, static_cast<u32>(y));
    Wr<u32>(at + 0x10, Rd<u32>(kLitGlobal));
    Wr<u8>(at + 0x15, static_cast<u8>(kind));
    return static_cast<int>(Hash(at, 1)); // not what the two return
}

enum { kCommon, kGrand };

bool Construct(std::size_t f, int building, int kind, int x, int y, const char *what = nullptr,
               const u32 *want = nullptr)
{
    void *const self = Self(kObject);
    return Compare(
        f,
        [=] {
            return f == kCommon ? zr::CommonAgoraTargetCtor(self, building, kind, x, y)
                                : zr::GrandAgoraTargetCtor(self, building, kind, x, y);
        },
        [=](u32) {
            FakeCtor(self, building, kind, x, y);
            Wr<u32>(kObject, f == kCommon ? 0x5d839c : 0x5d83b4);
            if (f == kGrand) {
                Wr<u8>(kLitGlobal, Rd<u8>(kLitGlobal) & 1);
                Wr<u8>(kLitGlobal + 1, 0);
                Wr<u16>(kLitGlobal + 2, 0);
            }
            return static_cast<int>(kObject);
        },
        what, want, {{kObject, 0x14}, {kObject + 0x15, 1}});
}

} // namespace

int main()
{
    Begin(2);
    WriteJump(kLitCtorFn, reinterpret_cast<const void *>(&FakeCtor));
    constexpr auto kOurs = ri::CalleeKind::kOurs;
    constexpr auto T = ri::Conv::kThiscall;
    g_functions = {{&zr::kCommonAgoraTargetCtor, "target_ctor_3f", 0x40d7b0,
                    {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x08}, T, 4, 0, {}, {{kOurs, kLitCtorFn}}},
                   {&zr::kGrandAgoraTargetCtor, "target_ctor_40", 0x40d7e0,
                    {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x54, 0x24, 0x08}, T, 4, 0, {{kLitGlobal, 4}}, {{kOurs, kLitCtorFn}}}};
    CheckRegistrations();
    const u32 want = kObject;
    std::memset(Mem(kObject), 0xcc, 0x20);
    Wr<u32>(kLitGlobal, 0xfffffffe);
    Construct(kCommon, 12, 0x101, -3, 4, "a common agora's target", &want);
    Check(Rd<u32>(kObject) == 0x5d839c && Rd<u32>(kLitGlobal) == 0xfffffffe, "its methods; the global left alone");
    Construct(kGrand, 12, 0x101, -3, 4, "a grand agora's target", &want);
    Check(Rd<u32>(kObject) == 0x5d83b4 && Rd<u32>(kLitGlobal) == 0 && Rd<u32>(kObject + 0x10) == 0xfffffffe,
          "its methods; the global masked after it was copied");
    Check(Rd<u8>(kObject + 0x14) == 0xcc && Rd<u16>(kObject + 0x16) == 0xcccc, "the three bytes nobody writes");
    Wr<u32>(kLitGlobal, 0x80000003);
    Construct(kGrand, 12, 0, 1, 2, "a grand agora's target, an odd global", &want);
    Check(Rd<u32>(kLitGlobal) == 1, "the lowest bit kept");
    g_parts = {{0x650000, 0x651000}, {0x665000, 0x666000}};
    for (int round = 0; round < 2000; ++round) {
        g_salt = static_cast<u32>(g_rng());
        Fill(kObject, 0x20);
        Wr<u32>(kLitGlobal, OneIn(3) ? static_cast<u32>(Rnd(0, 3)) : static_cast<u32>(g_rng()));
        Construct(static_cast<std::size_t>(round % 2), static_cast<int>(g_rng()), static_cast<int>(g_rng()),
                  static_cast<int>(g_rng()), static_cast<int>(g_rng()));
    }
    return Finish();
}
