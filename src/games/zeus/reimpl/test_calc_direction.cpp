// Offline test of games/zeus/reimpl/calc_direction: our three direction functions against what the disassembly of
// Zeus.exe 2.1.4.0 says they return, written here a second way (as tables of results, not as the original's jumps),
// and every branch mark reached (no game, no DLL). This checks our code against our reading of the original; that it
// is the same as the original is shown in the game (the comparison and the parameter scan of core/reimpl).
#include "games/zeus/reimpl/calc_direction.h"

#include "core/diag/autorun.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// The parts of the DLL core/reimpl links to that this test does not use.
namespace core::output { // core/platform/exe_identity
void SetNoticeFromFirstFrame(const char *, unsigned) {}
} // namespace core::output
namespace core::diag::autorun { // the script's side of the parameter scan
void SetScanHooks(const ScanHooks &) {}
} // namespace core::diag::autorun
extern "C" const wchar_t *core_files_folder(void) // core/platform/files (only the real Attach uses it)
{
    return L".\\";
}

namespace {

namespace ri = core::reimpl;
namespace zr = zeus::reimpl;
using u32 = std::uint32_t;
using s32 = std::int32_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// --- the expected results

u32 HighOf(u32 v, u32 low)
{
    return (v & 0xffffff00u) | low;
}

// 0x58cff0: x first, then y; eax's upper 24 bits are y1's.
u32 ExpectGeneral(int x1, int y1, int x2, int y2)
{
    static const u32 kDir[3][3] = {
        // y1 > y2, y1 == y2, y1 < y2
        {7, 6, 5}, // x1 > x2
        {0, 8, 4}, // x1 == x2
        {1, 2, 3}, // x1 < x2
    };
    const int xi = x1 > x2 ? 0 : x1 == x2 ? 1 : 2;
    const int yi = y1 > y2 ? 0 : y1 == y2 ? 1 : 2;
    return HighOf(static_cast<u32>(y1), kDir[xi][yi]);
}

// The percentage of both missile functions (32-bit, wrapping as the original's does).
u32 Percentage(int x1, int y1, int x2, int y2)
{
    const u32 dx = x1 > x2 ? static_cast<u32>(x1) - static_cast<u32>(x2) : static_cast<u32>(x2) - static_cast<u32>(x1);
    const u32 dy = y1 > y2 ? static_cast<u32>(y1) - static_cast<u32>(y2) : static_cast<u32>(y2) - static_cast<u32>(y1);
    if (static_cast<s32>(dx) > static_cast<s32>(dy)) {
        return dy == 0 ? 0u : static_cast<u32>(static_cast<s32>(dx * 100u) / static_cast<s32>(dy));
    }
    if (dx == dy) {
        return 100u;
    }
    return dx == 0 ? 0u : 0u - static_cast<u32>(static_cast<s32>(dy * 100u) / static_cast<s32>(dx));
}

// Which band of the thresholds p falls in: 0 for p >= t[0], 1 for p >= t[1], 2 for p > t[2], 3 for p > t[3], else 4
// (the shooter's two thresholds are given as t[0] = t[1] and t[2] = t[3]).
int Band(s32 p, const s32 (&t)[4])
{
    if (p >= t[0]) {
        return 0;
    }
    if (p >= t[1]) {
        return 1;
    }
    if (p > t[2]) {
        return 2;
    }
    return p > t[3] ? 3 : 4;
}

// 0x58d1f0. The paths that end in a mask leave a clean 0 or 7 in eax, the others the percentage's upper bits.
u32 ExpectShooter(int x1, int y1, int x2, int y2)
{
    const u32 p = Percentage(x1, y1, x2, y2);
    const s32 sp = static_cast<s32>(p);
    const bool ge = sp >= 400, gt = sp > -400;
    if (x1 == x2) {
        return HighOf(p, y1 < y2 ? 4 : 0);
    }
    if (x1 > x2) {
        if (y1 == y2) {
            return HighOf(p, 6);
        }
        if (y1 > y2) {
            return ge ? HighOf(p, 6) : (gt ? 7u : 0u);
        }
        return HighOf(p, ge ? 6 : gt ? 5 : 4);
    }
    if (y1 == y2) {
        return HighOf(p, 2);
    }
    if (y1 > y2) {
        return HighOf(p, ge ? 2 : gt ? 1 : 0);
    }
    return HighOf(p, ge ? 2 : gt ? 3 : 4);
}

// 0x58d050. The path that ends in a mask leaves a clean 0 or 15.
u32 ExpectMissile(int x1, int y1, int x2, int y2)
{
    static const s32 kT[4] = {500, 200, -200, -500};
    const u32 p = Percentage(x1, y1, x2, y2);
    const int b = Band(static_cast<s32>(p), kT);
    if (x1 == x2) {
        return HighOf(p, y1 < y2 ? 8 : 0);
    }
    if (x1 > x2) {
        if (y1 == y2) {
            return HighOf(p, 12);
        }
        if (y1 > y2) {
            static const u32 kDir[5] = {12, 13, 14, 15, 0};
            return b >= 3 ? kDir[b] : HighOf(p, kDir[b]);
        }
        static const u32 kDir[5] = {12, 11, 10, 9, 8};
        return HighOf(p, kDir[b]);
    }
    if (y1 == y2) {
        return HighOf(p, 4);
    }
    static const u32 kUp[5] = {4, 3, 2, 1, 0}, kDown[5] = {4, 5, 6, 7, 8};
    return HighOf(p, y1 > y2 ? kUp[b] : kDown[b]);
}

// --- the checks

struct Fn {
    const char *name;
    int(__cdecl *ours)(int, int, int, int);
    u32 (*expect)(int, int, int, int);
    const ri::Replaced *reg;
};

struct Totals {
    long calls = 0, wrong = 0;
};

void Compare(const Fn &f, int x1, int y1, int x2, int y2, Totals &t)
{
    const u32 got = static_cast<u32>(f.ours(x1, y1, x2, y2));
    const u32 want = f.expect(x1, y1, x2, y2);
    ++t.calls;
    if (got != want) {
        if (++t.wrong <= 10) {
            std::printf("     %s(%d, %d, %d, %d): ours %08x, expected %08x\n", f.name, x1, y1, x2, y2, got, want);
        }
    }
}

// Every combination of the values for the four arguments.
Totals Grid(const Fn &f, const std::vector<int> &v)
{
    Totals t;
    for (int a : v) {
        for (int b : v) {
            for (int c : v) {
                for (int d : v) {
                    Compare(f, a, b, c, d, t);
                }
            }
        }
    }
    return t;
}

// Single cases with the whole eax as a literal: what Zeus.exe's own code of the function returns for these arguments
// (its bytes run on them). Together they take every kind of return: (1) al over y1 (the first function), (2) al
// over the percentage, (3) 1 or 0 in al, then a number added, (4) 1 or 0 in al only, (5) 1 or 0 less 1, masked (clean).
struct Hand {
    int which; // 0 general, 1 shooter, 2 missile
    int x1, y1, x2, y2;
    u32 eax;
    const char *what;
};
const Hand kHand[] = {
    {0, 5, 0x1234, 3, 0x1200, 0x1207u, "general: x1 > x2, y1 > y2 -> 7, eax's upper bits from y1"},
    {0, 5, 0x1234, 3, 0x1234, 0x1206u, "general: x1 > x2, y1 == y2 -> 6"},
    {0, 5, 0x1234, 3, 0x1300, 0x1205u, "general: x1 > x2, y1 < y2 -> 5"},
    {0, 3, 0x1234, 3, 0x1200, 0x1200u, "general: x1 == x2, y1 > y2 -> 0 (xor al, al)"},
    {0, 3, 9, 3, 9, 8u, "general: the same point -> 8"},
    {0, 3, -1, 3, 0, 0xffffff04u, "general: x1 == x2, y1 < y2 -> 4, upper bits of y1 = -1"},
    {0, 1, 0x1234, 3, 0x1200, 0x1201u, "general: x1 < x2, y1 > y2 -> 1"},
    {0, 1, 2, 3, 2, 2u, "general: x1 < x2, y1 == y2 -> 2"},
    {0, 1, 0x1234, 3, 0x1300, 0x1203u, "general: x1 < x2, y1 < y2 -> 3"},
    {1, 40, 10, 10, 5, 0x206u, "shooter: x1 > x2, y1 > y2, p 600 -> 6, upper bits 0x200"},
    {1, 2, 2, 1, 1, 7u, "shooter: x1 > x2, y1 > y2, p 100 -> a clean 7 (setle; dec; and)"},
    {1, 2, 6, 1, 1, 0u, "shooter: x1 > x2, y1 > y2, p -500 -> a clean 0 (setle; dec; and)"},
    {1, 2, 1, 1, 4, 0xfffffe05u, "shooter: x1 > x2, y1 < y2, p -300 -> 5 (setg; add 4)"},
    {1, 1, 4, 2, 1, 0xfffffe01u, "shooter: x1 < x2, y1 > y2, p -300 -> 1 (setg alone)"},
    {1, 1, 1, 2, 4, 0xfffffe03u, "shooter: x1 < x2, y1 < y2, p -300 -> 3 (setle; add 3)"},
    {1, 1, 1, 2, 10, 0xfffffc04u, "shooter: x1 < x2, y1 < y2, p -900 -> 4 (setle; add 3)"},
    {1, 7, 1, 7, 2, 4u, "shooter: x1 == x2, y1 < y2 -> 4"},
    {1, 7, 2, 7, 1, 0u, "shooter: x1 == x2, y1 > y2 -> 0"},
    {2, 2, 4, 1, 1, 15u, "missile: x1 > x2, y1 > y2, p -300 -> a clean 15 (setle; dec; and)"},
    {2, 2, 10, 1, 1, 0u, "missile: x1 > x2, y1 > y2, p -900 -> a clean 0 (setle; dec; and)"},
    {2, 2, 1, 1, 4, 0xfffffe09u, "missile: x1 > x2, y1 < y2, p -300 -> 9 (setg; add 8)"},
    {2, 2, 1, 1, 10, 0xfffffc08u, "missile: x1 > x2, y1 < y2, p -900 -> 8 (setg; add 8)"},
    {2, 1, 4, 2, 1, 0xfffffe01u, "missile: x1 < x2, y1 > y2, p -300 -> 1 (setg alone)"},
    {2, 1, 1, 2, 4, 0xfffffe07u, "missile: x1 < x2, y1 < y2, p -300 -> 7 (setle; add 7)"},
    {2, 1, 1, 4, 2, 0x105u, "missile: x1 < x2, y1 < y2, p 300 -> 5, upper bits 0x100"},
    {2, 7, 1, 7, 2, 8u, "missile: x1 == x2, y1 < y2 -> 8"},
    // dx = 2^31 - 1: 100 dx wraps around to -100, / 5 = -20 -> x1 > x2, y1 < y2, between -200 and 200 -> 10.
    {2, 1073741823, 0, -1073741824, 5, 0xffffff0au, "missile: 100 dx wraps around (dx 2^31 - 1) -> 10"},
};

void HandPicked()
{
    int(__cdecl *const fns[3])(int, int, int, int) = {&zr::CalcGeneralDirection, &zr::CalcMissileShooterDirection,
                                                      &zr::CalcMissileDirection};
    for (const Hand &h : kHand) {
        const u32 got = static_cast<u32>(fns[h.which](h.x1, h.y1, h.x2, h.y2));
        char line[200];
        std::snprintf(line, sizeof line, "%s (eax %08x)", h.what, got);
        Check(got == h.eax, line);
    }
}

} // namespace

int main()
{
    const Fn fns[] = {
        {"calc_general_direction", &zr::CalcGeneralDirection, &ExpectGeneral, &zr::kCalcGeneralDirection},
        {"calc_missile_shooter_direction", &zr::CalcMissileShooterDirection, &ExpectShooter,
         &zr::kCalcMissileShooterDirection},
        {"calc_missile_direction", &zr::CalcMissileDirection, &ExpectMissile, &zr::kCalcMissileDirection},
    };

    // The registrations (the fields the game's code is checked against when they are installed).
    Check(zr::kCalcGeneralDirection.address == 0x58cff0 && zr::kCalcGeneralDirection.branches.count == 19 &&
              zr::kCalcMissileShooterDirection.address == 0x58d1f0 &&
              zr::kCalcMissileShooterDirection.branches.count == 46 &&
              zr::kCalcMissileDirection.address == 0x58d050 && zr::kCalcMissileDirection.branches.count == 62,
          "registrations: addresses and branch counts");
    bool regs = true;
    for (const Fn &f : fns) {
        regs = regs && f.reg->convention.conv == ri::Conv::kCdecl && f.reg->convention.args == 4 &&
               f.reg->impl.kind == ri::Kind::kPure && f.reg->compare.mask == 0xffffffffu &&
               f.reg->impl.fn == reinterpret_cast<const void *>(f.ours);
    }
    Check(regs, "registrations: __cdecl with 4 arguments, pure, our function, the whole eax compared");

    HandPicked();

    std::vector<int> small;
    for (int v = 0; v < 24; ++v) {
        small.push_back(v);
    }
    // Out of the map's range. No two are more than 2^31 - 1 apart, so a difference never wraps around (100 times one
    // does); the original's division faults only for a difference of 2^32 - 1 with a dividend of 0x80000000.
    const std::vector<int> extreme = {-1073741824, -32768, -3421, -229, -1, 0, 1, 227, 228, 3420, 32767, 1073741823};

    char line[200];
    for (const Fn &f : fns) {
        ri::BranchProbe probe(f.reg->branches.count);
        const Totals a = Grid(f, small);
        std::snprintf(line, sizeof line, "%s: 0..23, every combination (%ld calls): %ld different from the table",
                      f.name, a.calls, a.wrong);
        Check(a.wrong == 0, line);
        const Totals b = Grid(f, extreme);
        std::snprintf(line, sizeof line, "%s: the out-of-range values, every combination (%ld calls): %ld different",
                      f.name, b.calls, b.wrong);
        Check(b.wrong == 0, line);
        const std::vector<int> unreached = probe.Unreached();
        std::string list;
        for (int k : unreached) {
            list += ' ' + std::to_string(k);
        }
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s), none out of range",
                      f.name, f.reg->branches.count, list.empty() ? " none" : list.c_str());
        Check(unreached.empty() && probe.OutOfRange() == 0, line);
    }

    // The fine coordinates some callers pass (1/15 of a tile, up to about 3420): the end at the four corners.
    for (const Fn &f : fns) {
        Totals t;
        for (int a = 0; a <= 3420; a += 7) {
            for (int b = 0; b <= 3420; b += 11) {
                for (int c : {0, 3420}) {
                    for (int d : {0, 3420}) {
                        Compare(f, a, b, c, d, t);
                        Compare(f, c, d, a, b, t);
                    }
                }
            }
        }
        std::snprintf(line, sizeof line, "%s: fine coordinates against the corners (%ld calls): %ld different", f.name,
                      t.calls, t.wrong);
        Check(t.wrong == 0, line);
    }

    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
