// Offline test of games/zeus/reimpl/figure_moves: eight helpers many kinds of figure share when they move (the
// movement tick, the heights after entering a tile, the corpse's countdown, the company's member put back to action 3,
// whether a figure is in an active company, whether the current figure is healthy at its post, whether a class is in a
// fixed set, the cart's image group) against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the
// game's address range (core::site::g_imageShift) with a fake callee (no game, no DLL). The test places its data at
// addresses it writes as literals (not the implementation's constants), the exe's table of the next tile in each
// direction included (its values as read from the exe).
//
// The callee science_names 0x4200f0 (still the original's) is a fake at its address: it records the call and its
// argument and answers from the two values the original tests, with bits above al set (so that a return that passes
// the callee's whole eax on is seen). Hand-written cases with the whole eax and the memory as literals; random states
// against a model written a second way (by what each function means, not instruction by instruction) that calls the
// same fake: the result, the calls and the memory must be the same, and every byte that changed must be one the
// registration declares. Every branch mark reached, and every entry of the jump tables tried. This checks our code
// against our reading of the original; that it is the same as the original is shown by the comparison with the exe's
// own code and in the game.
#include "games/zeus/reimpl/figure_moves.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "core/diag/autorun.h"
#include "core/hook/site.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <random>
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
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr DWORD kLitFigures = 0xdbd788, kLitFigureSize = 0x184, kLitFigureCount = 2000;
constexpr DWORD kLitFormations = 0xdb7b40, kLitFormationSize = 0x9c;
constexpr DWORD kLitTerrain = 0xcce128, kLitAnim = 0xcb4b08, kLitBuildingGrid = 0xd26e98, kLitHeights = 0x8e01fa;
constexpr DWORD kLitRoutes = 0xe7aec8, kLitRouteSize = 500, kLitDelta = 0x5d9330;
constexpr DWORD kLitMapStart = 0xda2f80, kLitCurrent = 0xef57ec;
constexpr DWORD kLitScience = 0x4200f0, kLitScienceMode = 0x6aa4e0, kLitScienceWord = 0x902bb0;

// The exe's table at 0x5d9330 (read from Zeus.exe 2.1.4.0): the grid offset of the next tile in each direction.
constexpr s32 kDelta[8] = {-228, -227, 1, 229, 228, 227, -1, -229};

// The part of the grids and arrays the random states use (a small corner, so that saving the state is quick).
constexpr int kTiles = 4096, kFigures = 300, kBuildingsUsed = 200, kPaths = 20, kCompanies = 104;

// The copy of the game's range: from the image's base to past the current figure.
constexpr DWORD kLow = 0x400000, kHigh = 0xef6000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::exit(1);
    }
    return g_memory + (address - kLow);
}
template <typename T> T Rd(DWORD address)
{
    T v;
    std::memcpy(&v, Mem(address), sizeof(T));
    return v;
}
template <typename T> void Wr(DWORD address, T v)
{
    std::memcpy(Mem(address), &v, sizeof(T));
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD CA(int company, DWORD field)
{
    return kLitFormations + static_cast<u32>(company) * kLitFormationSize + field;
}
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}

// --- the callee

struct Call {
    int arg;
    bool operator==(const Call &o) const
    {
        return arg == o.arg;
    }
};
std::vector<Call> g_calls;

// science_names: al 1 when [0x6aa4e0] is 1 and (the argument's low byte is not 0, or the word [0x902bb0] is 1); the
// bits above al are set here (the original leaves 0 there) so that the whole eax is seen to pass through.
int __cdecl FakeScience(int flag)
{
    g_calls.push_back({flag});
    const bool yes = Rd<s32>(kLitScienceMode) == 1 && ((flag & 0xff) != 0 || Rd<u16>(kLitScienceWord) == 1);
    return static_cast<int>(0x5a5a5a00u | (yes ? 1u : 0u));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {kLitFigures - 2 * kLitFigureSize, kLitFigures + (kFigures + 2) * kLitFigureSize},
    {kLitFigures + (kLitFigureCount - 2) * kLitFigureSize, kLitFigures + (kLitFigureCount + 1) * kLitFigureSize},
    {kLitFormations, kLitFormations + kCompanies * kLitFormationSize},
    {kLitBuildings, kLitBuildings + kBuildingsUsed * kLitBuildingSize},
    {kLitTerrain, kLitTerrain + 4 * kTiles},
    {kLitAnim, kLitAnim + kTiles},
    {kLitBuildingGrid, kLitBuildingGrid + 2 * kTiles},
    {kLitHeights, kLitHeights + kTiles},
    {kLitRoutes, kLitRoutes + kPaths * kLitRouteSize},
    {kLitDelta, kLitDelta + 32},
    {kLitScienceMode, kLitScienceMode + 4},
    {kLitScienceWord, kLitScienceWord + 2},
    {kLitMapStart, kLitMapStart + 4},
    {kLitCurrent, kLitCurrent + 4},
};

void ClearData()
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    for (DWORD k = 0; k < 8; ++k) {
        Wr<s32>(kLitDelta + 4 * k, kDelta[k]);
    }
}
std::vector<u8> Save()
{
    std::vector<u8> v;
    for (const Part &p : kParts) {
        v.insert(v.end(), Mem(p.low), Mem(p.low) + (p.high - p.low));
    }
    return v;
}
void Load(const std::vector<u8> &v)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        std::memcpy(Mem(p.low), v.data() + at, p.high - p.low);
        at += p.high - p.low;
    }
}
bool Declared(DWORD a, const ri::Replaced &reg)
{
    for (int r = 0; r < reg.impl.writeCount; ++r) {
        const ri::Region &w = reg.impl.writes[r];
        if (a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size) {
            return true;
        }
    }
    return false;
}
// The first byte that differs between a and b (only those outside the declared memory with reg), or 0.
DWORD Differs(const std::vector<u8> &a, const std::vector<u8> &b, const ri::Replaced *reg)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD x = p.low; x < p.high; ++x, ++at) {
            if (a[at] != b[at] && (!reg || !Declared(x, *reg))) {
                return x;
            }
        }
    }
    return 0;
}

// --- the functions

enum class Fn { kTick, kHeights, kCorpse, kReset, kActive, kHealthy, kClass, kCart };
constexpr int kFns = 8;

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kTick: return zr::kFigureAdvanceTick;
    case Fn::kHeights: return zr::kFigureTileHeightUpdate;
    case Fn::kCorpse: return zr::kFigureCorpseCountdown;
    case Fn::kReset: return zr::kFormationResetAction;
    case Fn::kActive: return zr::kFigureInActiveFormation;
    case Fn::kHealthy: return zr::kCurrentHealthyAtPost;
    case Fn::kClass: return zr::kMovementClassInSet;
    default: return zr::kCartImageGroup;
    }
}
int Ours(Fn f, int a)
{
    switch (f) {
    case Fn::kTick: return zr::FigureAdvanceTick(a);
    case Fn::kHeights: return zr::FigureTileHeightUpdate(a);
    case Fn::kCorpse: return zr::FigureCorpseCountdown(a);
    case Fn::kReset: return zr::FormationResetAction(a);
    case Fn::kActive: return zr::FigureInActiveFormation(a);
    case Fn::kHealthy: return zr::CurrentHealthyAtPost();
    case Fn::kClass: return zr::MovementClassInSet(a);
    default: return zr::CartImageGroup(a);
    }
}

// --- the model: a second reading of the disassembly, by what each function means

int Residue(int figure)
{
    return static_cast<int>(static_cast<u32>(figure) * kLitFigureSize);
}
int Low(u32 upper, bool al)
{
    return static_cast<int>((upper & ~0xffu) | (al ? 1u : 0u));
}

// The height moved one step toward the target.
void HeightStep(int g)
{
    const u8 h = Rd<u8>(FA(g, 0x78)), t = Rd<u8>(FA(g, 0x79));
    if (h < t) {
        Wr<u8>(FA(g, 0x78), static_cast<u8>(h + 1));
    }
    else if (h > t) {
        Wr<u8>(FA(g, 0x78), static_cast<u8>(h - 1));
    }
}
int ModelTick(int g)
{
    static const int dx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    const int d = Rd<s8>(FA(g, 0x11));
    if (d >= 0 && d <= 7) {
        Wr<u16>(FA(g, 0x4c), static_cast<u16>(Rd<u16>(FA(g, 0x4c)) + dy[d]));
        Wr<u16>(FA(g, 0x4a), static_cast<u16>(Rd<u16>(FA(g, 0x4a)) + dx[d]));
    }
    const u8 t = Rd<u8>(FA(g, 0x77));
    if (t == 0) {
        if (Rd<u8>(FA(g, 0x78)) != 0) {
            Wr<u8>(FA(g, 0x78), static_cast<u8>(Rd<u8>(FA(g, 0x78)) - 1));
        }
    }
    else {
        Wr<u8>(FA(g, 0x77), static_cast<u8>(t - 1));
        if (t == 1) {
            Wr<u8>(FA(g, 0x65), 0);
            Wr<u8>(FA(g, 0x1d), 0);
        }
        else {
            HeightStep(g);
            if (Rd<u32>(kLitTerrain + 4 * Rd<u32>(FA(g, 0x20))) & 0x10000400u) {
                HeightStep(g);
            }
        }
    }
    return Residue(g);
}

// The direction the figure faces: the route's step while it is before the path's end, else +0x11 or +0x12 below 8,
// else 0.
u32 Direction(int g)
{
    const s16 step = Rd<s16>(FA(g, 0x3c));
    if (step < Rd<s16>(FA(g, 0x3e))) {
        return Rd<u8>(kLitRoutes + static_cast<u32>(Rd<s16>(FA(g, 0x3a))) * kLitRouteSize + static_cast<u32>(step));
    }
    for (DWORD field : {0x11u, 0x12u}) {
        const int d = Rd<s8>(FA(g, field));
        if (d < 8) {
            return static_cast<u32>(d);
        }
    }
    return 0;
}
u32 Delta(u32 d)
{
    return static_cast<u32>(kDelta[d & 7]);
}
void Clear4(int g)
{
    for (DWORD field : {0x77u, 0x1du, 0x78u, 0x79u}) {
        Wr<u8>(FA(g, field), 0);
    }
}
void Heights(int g, u8 ticks, u8 target, u8 height)
{
    Wr<u8>(FA(g, 0x77), ticks);
    Wr<u8>(FA(g, 0x79), target);
    Wr<u8>(FA(g, 0x78), height);
}
// The class of a road animation (1 .. 12): 1 for 1, 6, 7, 12; 2 for 2, 5, 8, 11; 3 for 3, 4, 9, 10; else 0.
int AnimClass(u32 v)
{
    switch (v) {
    case 1: case 6: case 7: case 12: return 1;
    case 2: case 5: case 8: case 11: return 2;
    case 3: case 4: case 9: case 10: return 3;
    default: return 0;
    }
}
int ModelHeights(int g)
{
    const u32 kind = Rd<u8>(FA(g, 0xa));
    if (kind == 20 || kind == 25 || kind == 35 || kind == 44 || kind == 57 || kind == 63 || kind == 64) {
        Clear4(g);
        return static_cast<int>(kind - 20);
    }
    const u32 tile = Rd<u32>(FA(g, 0x20));
    const u32 t = Rd<u32>(kLitTerrain + 4 * tile);
    const bool road = (t & 0x40) != 0;
    Wr<u8>(FA(g, 0x41), road ? 1 : 0);
    const u32 anim = Rd<u8>(kLitAnim + tile);
    if (road && (t & 8) && anim) {
        const u32 s = static_cast<u32>(FakeScience(0));
        if ((s & 0xff) == 0) {
            return static_cast<int>(s);
        }
        const int b = Rd<s16>(kLitBuildingGrid + 2 * tile);
        if (Rd<u16>(BA(b, 0x10)) != 0xc7) {
            return static_cast<int>(static_cast<u32>(b) * 7u);
        }
        const u32 d = Direction(g);
        Wr<u8>(FA(g, 0x77), 0x1e);
        const u32 next = Rd<u8>(kLitAnim + tile + Delta(d));
        const bool curA = anim == 15 || anim == 17 || anim == 18 || anim == 20, curB = anim == 16 || anim == 19;
        if ((next == 15 || next == 17 || next == 18 || next == 20) && curB) {
            Wr<u8>(FA(g, 0x79), 0);
            Wr<u8>(FA(g, 0x78), 0x23);
        }
        else if ((next == 16 || next == 19) && curA) {
            Wr<u8>(FA(g, 0x79), 0x23);
            Wr<u8>(FA(g, 0x78), 5);
        }
        return static_cast<int>(next - 15);
    }
    if (road && (t & 4) && anim) {
        const u32 s = static_cast<u32>(FakeScience(0));
        if ((s & 0xff) == 0) {
            Clear4(g);
            return static_cast<int>(s);
        }
        const u32 d = Direction(g);
        Wr<u8>(FA(g, 0x77), 0x1e);
        const u32 next = Rd<u8>(kLitAnim + tile + Delta(d));
        const int cn = AnimClass(next), cc = AnimClass(anim);
        if (cn == 1 && cc == 2) {
            Wr<u8>(FA(g, 0x79), 0);
            Wr<u8>(FA(g, 0x78), 0x2c);
        }
        else if (cn == 2 && cc == 1) {
            Wr<u8>(FA(g, 0x79), 0x2c);
            Wr<u8>(FA(g, 0x78), 5);
        }
        else if (cn == 3 && cc == 3) {
            Wr<u8>(FA(g, 0x78), 0x2c);
            Wr<u8>(FA(g, 0x79), 0x2c);
        }
        else if (cn == 3 && cc == 2) {
            Wr<u8>(FA(g, 0x79), 0x2c);
        }
        return static_cast<int>(next - 1);
    }
    const u32 eax = road && !((t & 4) && anim == 0) ? 0x40u : 0u;
    const u32 previous = Rd<u32>(kLitMapStart) + static_cast<u32>(Rd<s16>(FA(g, 0x18))) +
                         static_cast<u32>(Rd<s16>(FA(g, 0x1a))) * 228u;
    const int here = Rd<s8>(kLitHeights + tile), prev = Rd<s8>(kLitHeights + previous);
    if ((t & 0x400) && (t & 0x800000)) {
        const int ahead = Rd<s8>(kLitHeights + tile + 2 * Delta(Direction(g)));
        if (Rd<u8>(FA(g, 0x77)) != 0) {
            return ahead;
        }
        Wr<u8>(FA(g, 0x77), 0x1e);
        if (prev > here || (ahead <= here && prev < here)) {
            Heights(g, 0x1e, 0, 0x23);
        }
        else if (ahead > here || ahead < here) {
            Heights(g, 0x1e, 0x23, 0);
        }
        return ahead;
    }
    if (t & 0x10000400) {
        const int ahead = Rd<s8>(kLitHeights + tile + Delta(Direction(g)));
        if (prev > here) {
            Heights(g, 0xf, 0, 0x1e);
        }
        else if (ahead > here) {
            Heights(g, 0xf, 0x1e, 0);
        }
        else {
            Heights(g, 0, 0, 0);
        }
        return ahead;
    }
    u32 r = eax;
    if (kind == 0x27) {
        r = tile + Delta(Direction(g));
        if (Rd<u32>(kLitTerrain + 4 * r) & 0x8000) {
            Wr<u8>(FA(g, 0x40), 0x18);
            Wr<u8>(FA(g, 0x65), 1);
        }
    }
    Wr<u8>(FA(g, 0x78), 0);
    return static_cast<int>(r);
}
int ModelCorpse(int g)
{
    s16 w = Rd<s16>(FA(g, 0x36));
    if (w < 0) {
        w = 0;
    }
    w = static_cast<s16>(static_cast<u16>(w) + 1);
    if (w >= 0x80) {
        w = 0x7f;
        Wr<u8>(FA(g, 0xe), 2);
    }
    Wr<s16>(FA(g, 0x36), w);
    return Residue(g);
}
int ModelReset(int g)
{
    const u8 action = Rd<u8>(FA(g, 0x38));
    if (action != 3 && action != 6 && Rd<u8>(CA(Rd<s16>(FA(g, 0x60)), 0x93)) == 0) {
        Wr<u8>(FA(g, 0x38), 3);
    }
    return Residue(g);
}
int ModelActive(int g)
{
    const u8 kind = Rd<u8>(FA(g, 0xa));
    if (kind >= 0xb && kind <= 0xd) {
        const int c = Rd<s16>(FA(g, 0x60));
        return Low(static_cast<u32>(c), Rd<s16>(CA(c, 0x82)) >= 0);
    }
    return Low(static_cast<u32>(Residue(g)), kind == 0x39 && Rd<s16>(FA(g, 0x132)) >= 0);
}
int ModelHealthy()
{
    const s32 c = Rd<s32>(kLitCurrent);
    const u8 kind = Rd<u8>(FA(c, 0xa));
    if (kind >= 0x43 && kind <= 0x45) {
        return Low(static_cast<u32>(c), false);
    }
    const int half = Rd<s16>(FA(c, 0x42)) / 2;
    if (Rd<s16>(FA(c, 0x44)) < half) {
        return Low(static_cast<u32>(half), false);
    }
    const u32 upper = (static_cast<u32>(half) & 0xffff0000u) | Rd<u16>(FA(c, 0x14));
    return Low(upper, Rd<u16>(FA(c, 0x14)) == Rd<u16>(FA(c, 0x14c)) && Rd<u16>(FA(c, 0x16)) == Rd<u16>(FA(c, 0x14e)));
}
int ModelClass(int x)
{
    const u32 v = static_cast<u32>(x);
    if (v > 18) {
        return Low(v, false);
    }
    return (v == 2 || v == 6 || v == 7 || v == 8 || v == 10 || v == 12 || v == 13 || v == 17) ? 1 : 0;
}
int ModelCart(int good)
{
    static const int kGroups[22] = {0x6698, 0x6699, 0x669a, 0x669b, 0x669c, 0x669d, 0x669e, 0x669f,
                                    0x6a17, 0x6633, 0x66a0, 0x6634, 0x66a1, 0x66a2, 0x66a3, 0x6698,
                                    0x6a12, 0x6a18, 0x66a4, 0x6635, 0x66a5, 0x66a6};
    return good >= 1 && good <= 21 ? kGroups[good] : 0x6698;
}
int Model(Fn f, int a)
{
    switch (f) {
    case Fn::kTick: return ModelTick(a);
    case Fn::kHeights: return ModelHeights(a);
    case Fn::kCorpse: return ModelCorpse(a);
    case Fn::kReset: return ModelReset(a);
    case Fn::kActive: return ModelActive(a);
    case Fn::kHealthy: return ModelHealthy();
    case Fn::kClass: return ModelClass(a);
    default: return ModelCart(a);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

// Ours against the model from the same state; the state is put back. Prints only what is wrong.
bool Against(Fn f, int a)
{
    const ri::Replaced &reg = Reg(f);
    const std::vector<u8> before = Save();
    g_calls.clear();
    int got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = Ours(f, a);
        std::vector<long> &t = g_marks[static_cast<int>(f)];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    const std::vector<u8> after = Save();
    Load(before);
    g_calls.clear();
    const int want = Model(f, a);
    const std::vector<Call> wantCalls = g_calls;
    const std::vector<u8> wantMem = Save();
    Load(before);
    const DWORD diff = Differs(after, wantMem, nullptr);
    const DWORD outside = Differs(before, after, &reg);
    const bool ok = got == want && calls == wantCalls && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d): result 0x%x (model 0x%x), calls %zu (model %zu), first difference 0x%lx, first "
                        "byte outside the declared 0x%lx\n",
                        reg.name, a, static_cast<unsigned>(got), static_cast<unsigned>(want), calls.size(),
                        wantCalls.size(), static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

void TickCases()
{
    ClearData();
    // Figure 7, direction 3 (y and x up), countdown 5, height 2 toward 4 on a tile with bit 0x400: two steps.
    Wr<u8>(FA(7, 0x11), 3);
    Wr<u16>(FA(7, 0x4a), 0xffff);
    Wr<u16>(FA(7, 0x4c), 10);
    Wr<u8>(FA(7, 0x77), 5);
    Wr<u8>(FA(7, 0x78), 2);
    Wr<u8>(FA(7, 0x79), 4);
    Wr<u32>(FA(7, 0x20), 600);
    Wr<u32>(kLitTerrain + 4 * 600, 0x400);
    int r = zr::FigureAdvanceTick(7);
    Check(r == 7 * 0x184 && Rd<u16>(FA(7, 0x4a)) == 0 && Rd<u16>(FA(7, 0x4c)) == 11 && Rd<u8>(FA(7, 0x77)) == 4 &&
              Rd<u8>(FA(7, 0x78)) == 4,
          "figure_advance_tick, direction 3, countdown 5, height 2 toward 4 on bit 0x400: x wraps to 0, y 11, "
          "countdown 4, two steps to 4; eax figure * 0x184");
    // Direction -1 (0xff): nothing moves; countdown 1: +0x65 and +0x1d cleared, the height not moved.
    Wr<u8>(FA(7, 0x11), 0xff);
    Wr<u8>(FA(7, 0x77), 1);
    Wr<u8>(FA(7, 0x65), 9);
    Wr<u8>(FA(7, 0x1d), 9);
    Wr<u8>(FA(7, 0x78), 9);
    r = zr::FigureAdvanceTick(7);
    Check(r == 7 * 0x184 && Rd<u16>(FA(7, 0x4a)) == 0 && Rd<u16>(FA(7, 0x4c)) == 11 && Rd<u8>(FA(7, 0x77)) == 0 &&
              Rd<u8>(FA(7, 0x65)) == 0 && Rd<u8>(FA(7, 0x1d)) == 0 && Rd<u8>(FA(7, 0x78)) == 9,
          "figure_advance_tick, direction 0xff: no move; countdown 1: +0x65 and +0x1d cleared, height kept");
    // Countdown 0: the height lowered by 1.
    r = zr::FigureAdvanceTick(7);
    Check(r == 7 * 0x184 && Rd<u8>(FA(7, 0x78)) == 8, "figure_advance_tick, countdown 0: height 9 lowered to 8");
}

void HeightCases()
{
    ClearData();
    // Kind 0x39 (cleared by the table): the four bytes 0; eax the kind less 0x14.
    Wr<u8>(FA(3, 0xa), 0x39);
    for (DWORD field : {0x77u, 0x1du, 0x78u, 0x79u, 0x41u}) {
        Wr<u8>(FA(3, field), 7);
    }
    int r = zr::FigureTileHeightUpdate(3);
    Check(r == 0x39 - 0x14 && Rd<u8>(FA(3, 0x77)) == 0 && Rd<u8>(FA(3, 0x1d)) == 0 && Rd<u8>(FA(3, 0x78)) == 0 &&
              Rd<u8>(FA(3, 0x79)) == 0 && Rd<u8>(FA(3, 0x41)) == 7 && g_calls.empty(),
          "figure_tile_height_update, kind 0x39: +0x77, +0x1d, +0x78, +0x79 cleared, +0x41 kept; eax 0x25");
    // Kind 0x12 on a road tile with bit 8 and an animation, science_names no: eax its whole answer.
    ClearData();
    Wr<u8>(FA(3, 0xa), 0x12);
    Wr<u32>(FA(3, 0x20), 1000);
    Wr<u32>(kLitTerrain + 4 * 1000, 0x48);
    Wr<u8>(kLitAnim + 1000, 15);
    g_calls.clear();
    r = zr::FigureTileHeightUpdate(3);
    Check(static_cast<u32>(r) == 0x5a5a5a00u && Rd<u8>(FA(3, 0x41)) == 1 && g_calls.size() == 1 &&
              g_calls[0].arg == 0 && Rd<u8>(FA(3, 0x77)) == 0,
          "figure_tile_height_update, road with bit 8, science_names al 0: one call with 0, +0x41 1, eax the "
          "callee's whole eax (0x5a5a5a00)");
    // The same with science_names yes and building 5 of type 0xc7; direction 2 (+1), the next tile's animation 16,
    // the current 15: +0x79 0x23, +0x78 5; eax 16 - 15.
    Wr<s32>(kLitScienceMode, 1);
    Wr<u16>(kLitScienceWord, 1);
    Wr<s16>(kLitBuildingGrid + 2 * 1000, 5);
    Wr<u16>(BA(5, 0x10), 0xc7);
    Wr<u8>(FA(3, 0x11), 2);
    Wr<u8>(kLitAnim + 1001, 16);
    g_calls.clear();
    r = zr::FigureTileHeightUpdate(3);
    Check(r == 1 && Rd<u8>(FA(3, 0x77)) == 0x1e && Rd<u8>(FA(3, 0x79)) == 0x23 && Rd<u8>(FA(3, 0x78)) == 5,
          "figure_tile_height_update, road with bit 8 on a building of type 0xc7, animations 15 then 16: +0x77 0x1e, "
          "+0x79 0x23, +0x78 5; eax 1");
    // The road tile with bit 4 instead, science_names no: the four bytes cleared, eax the callee's whole answer.
    ClearData();
    Wr<u8>(FA(3, 0xa), 0x12);
    Wr<u32>(FA(3, 0x20), 1000);
    Wr<u32>(kLitTerrain + 4 * 1000, 0x44);
    Wr<u8>(kLitAnim + 1000, 2);
    for (DWORD field : {0x77u, 0x1du, 0x78u, 0x79u}) {
        Wr<u8>(FA(3, field), 7);
    }
    g_calls.clear();
    r = zr::FigureTileHeightUpdate(3);
    Check(static_cast<u32>(r) == 0x5a5a5a00u && Rd<u8>(FA(3, 0x41)) == 1 && g_calls.size() == 1 &&
              Rd<u8>(FA(3, 0x77)) == 0 && Rd<u8>(FA(3, 0x1d)) == 0 && Rd<u8>(FA(3, 0x78)) == 0 &&
              Rd<u8>(FA(3, 0x79)) == 0,
          "figure_tile_height_update, road with bit 4, science_names al 0: the four bytes cleared");
    // The same with science_names yes, direction 2, animations 2 then 1: +0x79 0, +0x78 0x2c; eax 1 - 1.
    Wr<s32>(kLitScienceMode, 1);
    Wr<u16>(kLitScienceWord, 1);
    Wr<u8>(FA(3, 0x11), 2);
    Wr<u8>(FA(3, 0x79), 7);
    Wr<u8>(kLitAnim + 1001, 1);
    r = zr::FigureTileHeightUpdate(3);
    Check(r == 0 && Rd<u8>(FA(3, 0x77)) == 0x1e && Rd<u8>(FA(3, 0x79)) == 0 && Rd<u8>(FA(3, 0x78)) == 0x2c,
          "figure_tile_height_update, road with bit 4, animations 2 then 1: +0x77 0x1e, +0x79 0, +0x78 0x2c; eax 0");
    // Off the road with bit 0x400 alone: the next tile (one on) higher, then the one before higher, then neither.
    ClearData();
    Wr<u8>(FA(3, 0xa), 0x12);
    Wr<u32>(FA(3, 0x20), 1000);
    Wr<u32>(kLitTerrain + 4 * 1000, 0x400);
    Wr<u32>(kLitMapStart, 229);
    Wr<u8>(FA(3, 0x11), 2);
    Wr<s8>(kLitHeights + 1001, 4);
    r = zr::FigureTileHeightUpdate(3);
    bool slope = r == 4 && Rd<u8>(FA(3, 0x77)) == 0xf && Rd<u8>(FA(3, 0x79)) == 0x1e && Rd<u8>(FA(3, 0x78)) == 0;
    Wr<s8>(kLitHeights + 229, 2);
    r = zr::FigureTileHeightUpdate(3);
    slope = slope && r == 4 && Rd<u8>(FA(3, 0x77)) == 0xf && Rd<u8>(FA(3, 0x79)) == 0 && Rd<u8>(FA(3, 0x78)) == 0x1e;
    Wr<s8>(kLitHeights + 229, 0);
    Wr<s8>(kLitHeights + 1001, -1);
    r = zr::FigureTileHeightUpdate(3);
    slope = slope && r == -1 && Rd<u8>(FA(3, 0x77)) == 0 && Rd<u8>(FA(3, 0x79)) == 0 && Rd<u8>(FA(3, 0x78)) == 0;
    Check(slope, "figure_tile_height_update, bit 0x400 alone: the next tile higher 0xf, 0x1e, 0; the one before higher "
                 "0xf, 0, 0x1e; neither 0, 0, 0; eax the next tile's height");
    // Off the road, bits 0x400 and 0x800000: the previous tile higher.
    ClearData();
    Wr<u8>(FA(3, 0xa), 0x12);
    Wr<u32>(FA(3, 0x20), 1000);
    Wr<u32>(kLitTerrain + 4 * 1000, 0x800400);
    Wr<u32>(kLitMapStart, 229);
    Wr<s16>(FA(3, 0x18), 2);
    Wr<s16>(FA(3, 0x1a), 1); // 229 + 2 + 228 = 459
    Wr<s8>(kLitHeights + 459, 3);
    Wr<u8>(FA(3, 0x11), 4); // +228, two tiles on: 1456
    Wr<s8>(kLitHeights + 1456, -2);
    r = zr::FigureTileHeightUpdate(3);
    Check(r == -2 && Rd<u8>(FA(3, 0x41)) == 0 && Rd<u8>(FA(3, 0x77)) == 0x1e && Rd<u8>(FA(3, 0x79)) == 0 &&
              Rd<u8>(FA(3, 0x78)) == 0x23,
          "figure_tile_height_update, off the road with bits 0x400 and 0x800000, the previous tile higher: +0x77 "
          "0x1e, +0x79 0, +0x78 0x23; eax the height two tiles on (-2)");
    // Kind 0x27 off the road, the next tile (route path 2 at its first of 1 positions: direction 6, -1) with bit 0x8000.
    ClearData();
    Wr<u8>(FA(3, 0xa), 0x27);
    Wr<u32>(FA(3, 0x20), 1000);
    Wr<s16>(FA(3, 0x3a), 2);
    Wr<s16>(FA(3, 0x3e), 1);
    Wr<u8>(kLitRoutes + 2 * kLitRouteSize, 0x0e); // & 7: 6
    Wr<u32>(kLitTerrain + 4 * 999, 0x8000);
    Wr<u8>(FA(3, 0x78), 9);
    r = zr::FigureTileHeightUpdate(3);
    Check(r == 999 && Rd<u8>(FA(3, 0x40)) == 0x18 && Rd<u8>(FA(3, 0x65)) == 1 && Rd<u8>(FA(3, 0x78)) == 0,
          "figure_tile_height_update, kind 0x27, the route's next tile with bit 0x8000: +0x40 0x18, +0x65 1, +0x78 0; "
          "eax the next tile");
    // Route path -1: the 500 bytes before the first path.
    Wr<s16>(FA(3, 0x3a), -1);
    Wr<u8>(kLitRoutes - kLitRouteSize, 2); // +1
    Wr<u32>(kLitTerrain + 4 * 1001, 0x8000);
    Wr<u8>(FA(3, 0x40), 0);
    r = zr::FigureTileHeightUpdate(3);
    Wr<u8>(kLitRoutes - kLitRouteSize, 0);
    Check(r == 1001 && Rd<u8>(FA(3, 0x40)) == 0x18,
          "figure_tile_height_update, route path -1: the bytes before the first path give the direction");
}

void SmallCases()
{
    ClearData();
    Wr<s16>(FA(4, 0x36), -5);
    int r = zr::FigureCorpseCountdown(4);
    Check(r == 4 * 0x184 && Rd<s16>(FA(4, 0x36)) == 1 && Rd<u8>(FA(4, 0xe)) == 0,
          "figure_corpse_countdown, -5: set to 0 and raised to 1");
    Wr<s16>(FA(4, 0x36), 0x7f);
    r = zr::FigureCorpseCountdown(4);
    Check(Rd<s16>(FA(4, 0x36)) == 0x7f && Rd<u8>(FA(4, 0xe)) == 2, "figure_corpse_countdown, 0x7f: held, state 2");
    Wr<s16>(FA(4, 0x36), 0x7fff);
    r = zr::FigureCorpseCountdown(4);
    Check(Rd<s16>(FA(4, 0x36)) == -32768, "figure_corpse_countdown, 0x7fff: wraps below 0 (no death)");
    Wr<u8>(FA(4, 0x38), 5);
    Wr<s16>(FA(4, 0x60), 9);
    r = zr::FormationResetAction(4);
    Check(r == 4 * 0x184 && Rd<u8>(FA(4, 0x38)) == 3, "formation_reset_action, action 5, company 9's +0x93 0: action 3");
    Wr<u8>(FA(4, 0x38), 5);
    Wr<u8>(CA(9, 0x93), 1);
    zr::FormationResetAction(4);
    Check(Rd<u8>(FA(4, 0x38)) == 5, "formation_reset_action, company's +0x93 1: kept");
    Wr<u8>(FA(4, 0xa), 0xc);
    Wr<s16>(FA(4, 0x60), -3);
    Wr<s16>(CA(-3, 0x82), 0);
    r = zr::FigureInActiveFormation(4);
    Check(static_cast<u32>(r) == 0xffffff01u, "figure_in_active_formation, kind 0xc of company -3 (+0x82 0): eax 0xffffff01");
    Wr<u8>(FA(4, 0xa), 0x39);
    Wr<s16>(FA(4, 0x132), -1);
    r = zr::FigureInActiveFormation(4);
    Check(static_cast<u32>(r) == (4u * 0x184u & ~0xffu), "figure_in_active_formation, kind 0x39, +0x132 -1: al 0");
    Wr<s32>(kLitCurrent, 4);
    Wr<u8>(FA(4, 0xa), 0x10);
    Wr<s16>(FA(4, 0x42), -7);
    Wr<s16>(FA(4, 0x44), -3);
    Wr<u16>(FA(4, 0x14), 0x1234);
    Wr<u16>(FA(4, 0x14c), 0x1234);
    Wr<u16>(FA(4, 0x16), 5);
    Wr<u16>(FA(4, 0x14e), 5);
    r = zr::CurrentHealthyAtPost();
    Check(static_cast<u32>(r) == 0xffff1201u,
          "current_healthy_at_post, health -3 of -7 (half -3), at its post: al 1, ah 0x12, upper half 0xffff");
    for (int x = -5; x <= 40; ++x) {
        Against(Fn::kClass, x);
        Against(Fn::kCart, x);
    }
    Check(zr::MovementClassInSet(0x1234) == 0x1200 && zr::MovementClassInSet(7) == 1 &&
              zr::MovementClassInSet(9) == 0 && zr::CartImageGroup(9) == 0x6633 && zr::CartImageGroup(15) == 0x6698 &&
              zr::CartImageGroup(0) == 0x6698 && zr::CartImageGroup(21) == 0x66a6,
          "movement_class_in_set 0x1234: 0x1200, 7: 1, 9: 0; cart_image_group 9: 0x6633, 15 and 0: 0x6698, 21: 0x66a6");
}

#if defined(ZEUS_MATCHED_TESTS)
// 0x4e24a0, whose body is compiled from matched/formation_first_living.inc: the first member of the figure's company
// not dying, or the figure itself.
void MatchedCases()
{
    const auto first = [](int g) { return zr::matched::formation_first_living(g); };
    ClearData();
    Check(first(6) == 6, "formation_first_living: no company: the figure itself");
    Wr<s16>(FA(6, 0x60), 9);
    Check(first(6) == 0, "formation_first_living: eight empty places: 0");
    const s16 places[8] = {0, -5, 20, 21, 22, 0, 23, 24};
    for (DWORD k = 0; k < 8; ++k) {
        Wr<s16>(CA(9, 8 + 2 * k), places[k]);
    }
    Wr<u8>(FA(20, 0x38), 4);
    Wr<u8>(FA(21, 0x38), 4);
    Check(first(6) == 22, "formation_first_living: empty places and dying figures passed over: the fifth place's");
    for (const int g : {22, 23, 24}) {
        Wr<u8>(FA(g, 0x38), 4);
    }
    Check(first(6) == 0, "formation_first_living: all dying: 0");
    Wr<u8>(FA(24, 0x38), 5);
    Check(first(6) == 24, "formation_first_living: the last place's");
    Wr<u8>(CA(9, 0x69), 1);
    Check(first(6) == 6, "formation_first_living: the company's +0x69 set: the figure itself");
    Wr<s16>(FA(6, 0x60), -1);
    Wr<s16>(CA(-1, 8), 25);
    Check(first(6) == 25, "formation_first_living: company -1: the record before the table");
    Wr<s16>(CA(-1, 8), 0);
    const ri::Replaced &r = zr::kFormationFirstLiving;
    Check(std::strcmp(r.name, "formation_first_living") == 0 && r.address == 0x4e24a0 &&
              r.convention.conv == ri::Conv::kCdecl && r.convention.args == 1 && r.impl.kind == ri::Kind::kPure &&
              r.branches.count == 0 && r.calls.count == 0 && r.compare.mask == 0xffffffffu,
          "registration: formation_first_living 0x4e24a0, __cdecl 1, pure, the whole eax");
}
#endif

// --- random states

std::mt19937 g_rng(0x5eed4321u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}

void RandomState()
{
    ClearData();
    for (int g = 0; g < kFigures; ++g) {
        Wr<u8>(FA(g, 0xa), static_cast<u8>(Pick({0x14, 0x19, 0x23, 0x2c, 0x39, 0x3f, 0x40, 0x27, 0x27, 0xb, 0xc, 0xd,
                                                 0x43, 0x44, 0x45, Rnd(0x10, 0x46), Rnd(0, 255)})));
        Wr<u8>(FA(g, 0xe), static_cast<u8>(Rnd(0, 3)));
        Wr<u8>(FA(g, 0x11), static_cast<u8>(Pick({Rnd(0, 7), Rnd(0, 7), Rnd(8, 12), 0xff, Rnd(0, 255)})));
        Wr<u8>(FA(g, 0x12), static_cast<u8>(Pick({Rnd(0, 7), Rnd(8, 12), 0xfe, Rnd(0, 255)})));
        const int x = Rnd(0, 20), y = Rnd(0, 14);
        Wr<s16>(FA(g, 0x14), static_cast<s16>(x));
        Wr<s16>(FA(g, 0x16), static_cast<s16>(y));
        Wr<s16>(FA(g, 0x14c), static_cast<s16>(Rnd(0, 1) ? x : Rnd(0, 0xffff)));
        Wr<s16>(FA(g, 0x14e), static_cast<s16>(Rnd(0, 2) ? y : Rnd(0, 0xffff)));
        Wr<s16>(FA(g, 0x18), static_cast<s16>(Rnd(0, 9) ? Rnd(0, 20) : -1));
        Wr<s16>(FA(g, 0x1a), static_cast<s16>(Rnd(0, 9) ? Rnd(0, 14) : -1));
        Wr<u8>(FA(g, 0x1d), static_cast<u8>(Rnd(0, 255)));
        Wr<u32>(FA(g, 0x20), static_cast<u32>(Rnd(460, kTiles - 460)));
        Wr<s16>(FA(g, 0x36), static_cast<s16>(Pick({Rnd(-5, 0), Rnd(0x70, 0x7f), 0x7f, 0x7fff, Rnd(-32768, 32767)})));
        Wr<u8>(FA(g, 0x38), static_cast<u8>(Pick({3, 6, 4, Rnd(0, 30)})));
        Wr<s16>(FA(g, 0x3a), static_cast<s16>(Rnd(0, 9) ? Rnd(0, kPaths - 1) : -1));
        Wr<s16>(FA(g, 0x3c), static_cast<s16>(Rnd(0, 9) ? Rnd(0, 499) : -1));
        Wr<s16>(FA(g, 0x3e), static_cast<s16>(Rnd(0, 9) ? Rnd(0, 499) : Rnd(-2, 0)));
        Wr<u8>(FA(g, 0x40), static_cast<u8>(Rnd(0, 255)));
        Wr<u8>(FA(g, 0x41), static_cast<u8>(Rnd(0, 255)));
        Wr<s16>(FA(g, 0x42), static_cast<s16>(Pick({Rnd(0, 200), Rnd(-20, 20), Rnd(-32768, 32767)})));
        Wr<s16>(FA(g, 0x44), static_cast<s16>(Pick({Rnd(0, 120), Rnd(-20, 20), Rnd(-32768, 32767)})));
        Wr<u16>(FA(g, 0x4a), static_cast<u16>(Pick({Rnd(0, 0xffff), 0, 0xffff})));
        Wr<u16>(FA(g, 0x4c), static_cast<u16>(Pick({Rnd(0, 0xffff), 0, 0xffff})));
        Wr<s16>(FA(g, 0x60), static_cast<s16>(Pick({0, Rnd(1, 99), Rnd(1, 99), -1, Rnd(100, 103)})));
        Wr<u8>(FA(g, 0x65), static_cast<u8>(Rnd(0, 255)));
        Wr<u8>(FA(g, 0x77), static_cast<u8>(Pick({0, 0, 1, 2, Rnd(0, 255)})));
        Wr<u8>(FA(g, 0x78), static_cast<u8>(Pick({0, Rnd(0, 0x2c), Rnd(0, 0x2c), 0xff, Rnd(0, 255)})));
        Wr<u8>(FA(g, 0x79), static_cast<u8>(Pick({0, Rnd(0, 0x2c), Rnd(0, 0x2c), 0xff, Rnd(0, 255)})));
        Wr<s16>(FA(g, 0x132), static_cast<s16>(Pick({Rnd(-32768, 32767), 0, -1, 1})));
    }
    for (int c = 0; c < kCompanies; ++c) {
        Wr<s16>(CA(c, 0x82), static_cast<s16>(Rnd(-3, 3)));
        Wr<u8>(CA(c, 0x93), static_cast<u8>(Rnd(0, 2) ? 0 : 1));
    }
    for (int b = 0; b < kBuildingsUsed; ++b) {
        Wr<u16>(BA(b, 0x10), static_cast<u16>(Pick({0xc7, 0xc7, 0x1c7, Rnd(0, 0x100)})));
    }
    for (int t = 0; t < kTiles; ++t) {
        Wr<u32>(kLitTerrain + 4 * static_cast<DWORD>(t),
                static_cast<u32>(Pick({0, 0x40, 0x48, 0x44, 0x4c, 0x40, 0x400, 0x800400, 0x800400, 0x800000,
                                       0x10000000, 0x400, 0x8000, 0x8040, 0x800448, static_cast<int>(g_rng())})));
        Wr<u8>(kLitAnim + static_cast<DWORD>(t),
               static_cast<u8>(Pick({0, Rnd(1, 12), Rnd(1, 12), Rnd(15, 20), Rnd(15, 20), Rnd(0, 255)})));
        Wr<s16>(kLitBuildingGrid + 2 * static_cast<DWORD>(t), static_cast<s16>(Rnd(0, 15) ? Rnd(0, kBuildingsUsed - 1) : -1));
        Wr<s8>(kLitHeights + static_cast<DWORD>(t), static_cast<s8>(Rnd(-3, 3)));
    }
    for (DWORD k = 0; k < kPaths * kLitRouteSize; ++k) {
        Wr<u8>(kLitRoutes + k, static_cast<u8>(Rnd(0, 255)));
    }
    Wr<s32>(kLitScienceMode, Pick({1, 1, 0, 2}));
    Wr<u16>(kLitScienceWord, static_cast<u16>(Pick({1, 1, 0})));
    Wr<u32>(kLitMapStart, static_cast<u32>(Pick({229, 0, Rnd(0, 228)})));
    Wr<s32>(kLitCurrent, Rnd(0, kFigures - 1));
}

void RandomCases()
{
    for (int epoch = 0; epoch < 12; ++epoch) {
        RandomState();
        for (int i = 0; i < 400; ++i) {
            const int g = Rnd(0, kFigures - 1);
            Against(Fn::kTick, g);
            Against(Fn::kHeights, g);
            Against(Fn::kHeights, Rnd(0, kFigures - 1));
            Against(Fn::kHeights, Rnd(0, kFigures - 1));
            Against(Fn::kCorpse, g);
            Against(Fn::kReset, g);
            Against(Fn::kActive, Pick({g, Rnd(-2, kFigures + 2)}));
            Wr<s32>(kLitCurrent, Rnd(0, kFigures - 1));
            Against(Fn::kHealthy, 0);
            Against(Fn::kClass, Pick({Rnd(-5, 40), static_cast<int>(g_rng())}));
            Against(Fn::kCart, Pick({Rnd(-5, 40), static_cast<int>(g_rng())}));
        }
    }
    // Every entry of the tables: every direction for the tick, every kind and every pair of animations for the
    // height update.
    RandomState();
    for (int d = -3; d <= 12; ++d) {
        Wr<u8>(FA(1, 0x11), static_cast<u8>(d));
        Against(Fn::kTick, 1);
    }
    for (int kind = 0; kind < 256; ++kind) {
        Wr<u8>(FA(2, 0xa), static_cast<u8>(kind));
        Against(Fn::kHeights, 2);
    }
    // Each way the five copies of the direction go (the route's step; +0x11; +0x12; neither) on each kind of tile.
    for (DWORD bits : {0x48u, 0x44u, 0x800400u, 0x400u, 0u}) {
        Wr<u8>(FA(2, 0xa), bits == 0 ? 0x27 : 0x12);
        Wr<u32>(FA(2, 0x20), 1000);
        Wr<u32>(kLitTerrain + 4 * 1000, bits);
        Wr<u8>(kLitAnim + 1000, 15);
        Wr<s16>(FA(2, 0x3a), 3);
        Wr<s16>(FA(2, 0x3c), 4);
        Wr<s32>(kLitScienceMode, 1);
        Wr<u16>(kLitScienceWord, 1);
        Wr<s16>(kLitBuildingGrid + 2 * 1000, 5);
        Wr<u16>(BA(5, 0x10), 0xc7);
        for (const int end : {5, 4}) {
            for (const int a : {3, 9}) {
                for (const int b : {6, 8}) {
                    Wr<s16>(FA(2, 0x3e), static_cast<s16>(end));
                    Wr<u8>(FA(2, 0x11), static_cast<u8>(a));
                    Wr<u8>(FA(2, 0x12), static_cast<u8>(b));
                    Wr<u8>(FA(2, 0x77), 0);
                    Against(Fn::kHeights, 2);
                }
            }
        }
    }
    for (DWORD bits : {0x48u, 0x44u}) {
        Wr<u8>(FA(2, 0xa), 0x12);
        Wr<u32>(FA(2, 0x20), 1000);
        Wr<u8>(FA(2, 0x11), 2);
        Wr<s16>(FA(2, 0x3c), 1);
        Wr<s16>(FA(2, 0x3e), 0);
        Wr<u32>(kLitTerrain + 4 * 1000, bits);
        Wr<s32>(kLitScienceMode, 1);
        Wr<u16>(kLitScienceWord, 1);
        Wr<s16>(kLitBuildingGrid + 2 * 1000, 5);
        Wr<u16>(BA(5, 0x10), 0xc7);
        for (int cur = 0; cur <= 22; ++cur) {
            for (int next = 0; next <= 22; ++next) {
                Wr<u8>(kLitAnim + 1000, static_cast<u8>(cur == 0 ? 1 : cur));
                Wr<u8>(kLitAnim + 1001, static_cast<u8>(next));
                Against(Fn::kHeights, 2);
            }
        }
    }
}

std::string Unreached(const std::vector<long> &t, int n, bool *none)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (k >= static_cast<int>(t.size()) || t[static_cast<std::size_t>(k)] == 0) {
            s += " " + std::to_string(k);
        }
    }
    *none = s.empty();
    return s.empty() ? " none" : s;
}

} // namespace

int main()
{
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    WriteJump(kLitScience, reinterpret_cast<const void *>(&FakeScience));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    // The registrations, as the disassembly gives them.
    struct R {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        int args;
        ri::Kind kind;
        int marks;
    };
    constexpr ri::Kind kS = ri::Kind::kStateful, kP = ri::Kind::kPure;
    const R regs[] = {
        {&zr::kFigureAdvanceTick, "figure_advance_tick", 0x4d94f0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, 1, kS, 26},
        {&zr::kFigureTileHeightUpdate, "figure_tile_height_update", 0x4d7580, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, 1, kS, 109},
        {&zr::kFigureCorpseCountdown, "figure_corpse_countdown", 0x4d60b0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, 1, kS, 4},
        {&zr::kFormationResetAction, "formation_reset_action", 0x4b17f0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, 1, kS, 6},
        {&zr::kFigureInActiveFormation, "figure_in_active_formation", 0x4e17a0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, 1, kP, 10},
        {&zr::kCurrentHealthyAtPost, "current_healthy_at_post", 0x4cde80, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x0c, 0x40}, 0, kP, 10},
        {&zr::kMovementClassInSet, "movement_class_in_set", 0x4cc5a0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x12, 0x77}, 1, kP, 4},
        {&zr::kCartImageGroup, "cart_image_group", 0x4ad670, {0x8b, 0x44, 0x24, 0x04, 0x48, 0x83, 0xf8, 0x14}, 1, kP, 23},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.kind == kP ? "pure" : "stateful", x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == ri::Conv::kCdecl &&
                  x.r->convention.args == x.args && x.r->impl.kind == x.kind && x.r->compare.mask == 0xffffffffu &&
                  x.r->branches.count == x.marks,
              line);
    }
    struct W {
        const ri::Replaced *r;
        std::vector<ri::Region> want;
    };
    const auto F = [](DWORD field, DWORD size) { return ri::Region(kLitFigures + field, size, kLitFigureSize, kLitFigureCount); };
    const W writes[] = {
        {&zr::kFigureAdvanceTick, {F(0x4a, 4), F(0x1d, 1), F(0x65, 1), F(0x77, 2)}},
        {&zr::kFigureTileHeightUpdate, {F(0x1d, 1), F(0x40, 2), F(0x65, 1), F(0x77, 3)}},
        {&zr::kFigureCorpseCountdown, {F(0xe, 1), F(0x36, 2)}},
        {&zr::kFormationResetAction, {F(0x38, 1)}},
        {&zr::kFigureInActiveFormation, {}},
        {&zr::kCurrentHealthyAtPost, {}},
        {&zr::kMovementClassInSet, {}},
        {&zr::kCartImageGroup, {}},
    };
    bool regions = true;
    for (const W &w : writes) {
        regions = regions && w.r->impl.writeCount == static_cast<int>(w.want.size());
        for (std::size_t k = 0; regions && k < w.want.size(); ++k) {
            const ri::Region &a = w.r->impl.writes[k];
            regions = a.address == w.want[k].address && a.size == w.want[k].size && a.stride == w.want[k].stride &&
                      a.count == w.want[k].count;
        }
    }
    Check(regions, "registrations: the declared writes (the tick +0x4a .. +0x4d, +0x1d, +0x65, +0x77, +0x78; the "
                   "height update +0x1d, +0x40 .. +0x41, +0x65, +0x77 .. +0x79; the corpse +0xe, +0x36; the reset "
                   "+0x38, of every figure; four pure)");
    const ri::Replaced &heights = zr::kFigureTileHeightUpdate;
    bool calls = heights.calls.count == 1 && heights.calls.list[0].kind == ri::CalleeKind::kTwice &&
                 heights.calls.list[0].site == &zr::kScienceNamesSite && zr::kScienceNamesSite.address == kLitScience;
    for (const R &x : regs) {
        if (x.r != &heights) {
            calls = calls && x.r->calls.count == 0;
        }
    }
    Check(calls, "registrations: the callee (run twice: science_names 0x4200f0); the seven others call nothing");
    Check(zr::kTileAnimGrid == kLitAnim && zr::kTileHeightGrid == kLitHeights && zr::kGridDirectionDelta == kLitDelta &&
              zr::kFigureRecPrevTileX == 0x18 && zr::kFigureRecPrevTileY == 0x1a && zr::kFigureRecByte1d == 0x1d &&
              zr::kFigureRecRoutePath == 0x3a && zr::kFigureRecRouteStep == 0x3c && zr::kFigureRecRouteLength == 0x3e &&
              zr::kFigureRecByte40 == 0x40 && zr::kFigureRecOnRoad == 0x41 && zr::kFigureRecHealthFull == 0x42 &&
              zr::kFigureRecHealth == 0x44 && zr::kFigureRecCrossX == 0x4a && zr::kFigureRecCrossY == 0x4c &&
              zr::kFigureRecWord132 == 0x132 && zr::kFigureRecPostX == 0x14c && zr::kFigureRecPostY == 0x14e &&
              zr::kFormationWord82 == 0x82 && zr::kFormationByte93 == 0x93 && zr::kTerrainGrid == kLitTerrain &&
              zr::kBuildingGrid == kLitBuildingGrid && zr::kRoutePaths == kLitRoutes &&
              zr::kMapStartOffset == kLitMapStart && zr::kFigureCurrent == kLitCurrent &&
              zr::kFormations == kLitFormations && zr::kFigureRecords == kLitFigures,
          "constants: the implementation's addresses and fields are the disassembly's");

    TickCases();
    HeightCases();
    SmallCases();
#if defined(ZEUS_MATCHED_TESTS)
    MatchedCases();
#endif
    for (auto &t : g_marks) { // only the random ones and the table sweeps count the marks
        t.clear();
    }
    RandomCases();
    for (int x = -5; x <= 40; ++x) {
        Against(Fn::kClass, x);
        Against(Fn::kCart, x);
    }
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int fi = 0; fi < kFns; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char text[600];
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks[fi], r.branches.count, &none).c_str());
        Check(none, text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
