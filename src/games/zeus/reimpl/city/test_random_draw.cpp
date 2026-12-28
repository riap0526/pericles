// Offline test of games/zeus/reimpl/city/random_draw (0x4488c0), against what the disassembly of Zeus.exe 2.1.4.0 says
// it does, on a copy of the game's address range (no game, no DLL). The test places its data at addresses it writes as
// literals, not the implementation's constants.
//
// Hand-written cases with literals: registers of 0 (nothing goes in, the list's place moves), a register with one bit
// (worked out by hand), the list's last place (the value goes there, the place starts again). Random states against a
// second model, which works on the row of bits a register is instead of the rounds: eax, all of the memory, only
// declared bytes written, every branch mark reached; and a hundred turns one after the other fill the list once.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/city/random_draw.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitPlace = 0xf13624, kLitList = 0xf13628, kLitSecond15 = 0xf137c4, kLitSecond7 = 0xf137c8, kLitSecond3 = 0xf137cc;
constexpr u32 kLit15 = 0xf137d0, kLit7 = 0xf137d4, kLit3 = 0xf137d8, kLitFree = 0xf137dc;
constexpr u32 kLitB = 0xf137e0, kLitA = 0xf137e4;

// The register after 31 rounds. The bits that come in are bits 31 .. 61 of one long row whose bits 0 .. 30 are the
// register's: each is the exclusive or of the ones 31 and 27 places before it. What was in bit 31 of the register
// before the call comes down with the others, so it is part of the row where it stands (an or with what comes in).
u32 Model31(u32 r)
{
    u8 row[31 + 32] = {};
    for (int i = 0; i < 32; ++i) {
        row[i] = static_cast<u8>((r >> i) & 1u);
    }
    for (int i = 0; i < 31; ++i) {
        row[i + 31] = static_cast<u8>(row[i + 31] | (row[i] ^ row[i + 4]));
    }
    u32 v = 0;
    for (int i = 0; i < 32; ++i) {
        v |= static_cast<u32>(row[i + 31]) << i;
    }
    return v;
}

int Model(u32)
{
    const s32 place = Rd<s32>(kLitPlace);
    Wr<u32>(kLitList + static_cast<u32>(place) * 4, Rd<u32>(kLit7));
    Wr<s32>(kLitPlace, place + 1 >= 100 ? 0 : place + 1);
    const u32 a = Model31(Rd<u32>(kLitA)), b = Model31(Rd<u32>(kLitB));
    Wr<u32>(kLitA, a);
    Wr<u32>(kLitB, b);
    Wr<u32>(kLit15, a % 0x8000u);
    Wr<u32>(kLit7, a % 0x80u);
    Wr<u32>(kLit3, a % 8u);
    Wr<u32>(kLitSecond15, b % 0x8000u);
    Wr<u32>(kLitSecond7, b % 0x80u);
    Wr<u32>(kLitSecond3, b % 8u);
    return static_cast<int>(b % 0x8000u);
}

bool Turn(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(0, [] { return zr::RandomGenerateNext(); }, &Model, what, want);
}

void State(int place, u32 a, u32 b)
{
    for (u32 at = kLitPlace; at <= kLitA; at += 4) {
        Wr<u32>(at, static_cast<u32>(g_rng()));
    }
    Wr<s32>(kLitPlace, place);
    Wr<u32>(kLitA, a);
    Wr<u32>(kLitB, b);
}

void Hand()
{
    State(7, 0, 0);
    Wr<u32>(kLit7, 0x55);
    const u32 free = Rd<u32>(kLitFree), next = Rd<u32>(kLitList + 8 * 4);
    u32 want = 0;
    Turn("registers of 0", &want);
    Check(Rd<u32>(kLitList + 7 * 4) == 0x55 && Rd<s32>(kLitPlace) == 8 && Rd<u32>(kLitA) == 0 && Rd<u32>(kLitB) == 0 &&
              Rd<u32>(kLit15) == 0 && Rd<u32>(kLit7) == 0 && Rd<u32>(kLitSecond3) == 0 && Rd<u32>(kLitFree) == free &&
              Rd<u32>(kLitList + 8 * 4) == next,
          "registers of 0: the old value goes in the list, the place moves, the unused dword stays");
    // The first register's bit 4 alone. In the row of bits it is the bit 4; the ones that come in: 31 (from 0 and 4),
    // 35 (from 4 and 8), 58 (from 27 and 31), 62 .. are past the 31 rounds; 31 + 27 = 58 and 35 + 27 = 62. So the bits
    // 31, 35 and 58 of the row: 0, 4 and 27 of the register. The second register's bit 0 alone: 31 (from 0), 58 (from
    // 31): 0 and 27.
    State(99, 0x10, 1);
    Wr<u32>(kLit7, 0x7f);
    want = 1;
    Turn("one bit in each register, the list's last place", &want);
    Check(Rd<u32>(kLitA) == 0x08000011u && Rd<u32>(kLitB) == 0x08000001u && Rd<u32>(kLit15) == 0x11 &&
              Rd<u32>(kLit7) == 0x11 && Rd<u32>(kLit3) == 1 && Rd<u32>(kLitSecond15) == 1 && Rd<u32>(kLitSecond7) == 1 &&
              Rd<u32>(kLitSecond3) == 1,
          "one bit in each register: the registers and the six values");
    Check(Rd<u32>(kLitList + 99 * 4) == 0x7f && Rd<s32>(kLitPlace) == 0, "the list's last place: then the first again");
    State(98, 0x12345678u, 0x2bcdef01u);
    Turn("the place before the last");
    Check(Rd<s32>(kLitPlace) == 99, "the place before the last: the last is next");
    // A hundred turns from the first place: the list holds what each turn found in the seven bits.
    State(0, 0x54657307u, 0x72641663u);
    bool all = true;
    std::vector<u32> found;
    for (int i = 0; i < 100; ++i) {
        found.push_back(Rd<u32>(kLit7));
        all = Turn() && all;
    }
    for (u32 i = 0; i < 100; ++i) {
        all = all && Rd<u32>(kLitList + i * 4) == found[i];
    }
    Check(all && Rd<s32>(kLitPlace) == 0, "a hundred turns: the list filled in order, the place the first again");
}

void Random()
{
    g_parts = {{0xf13000, 0xf14000}};
    for (int i = 0; i < 5000; ++i) {
        const u32 top = OneIn(8) ? 0xffffffffu : 0x7fffffffu;
        State(OneIn(4) ? 99 : Rnd(0, 99), static_cast<u32>(g_rng()) & top, static_cast<u32>(g_rng()) & top);
        Turn();
    }
}

} // namespace

int main()
{
    Begin(1);
    g_functions = {{&zr::kRandomGenerateNext,
                    "random_next",
                    0x4488c0,
                    {0xa1, 0x24, 0x36, 0xf1, 0x00, 0x8b, 0x0d, 0xd4},
                    ri::Conv::kCdecl,
                    0,
                    6,
                    {{0xf13624, 0x1c4}},
                    {}}};
    CheckRegistrations();
    Hand();
    Random();
    return Finish();
}
