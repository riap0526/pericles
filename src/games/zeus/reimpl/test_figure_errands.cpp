// Offline test of games/zeus/reimpl/figure_errands: nine helpers of single kinds of figure (the nearest burning ruin
// and idle figure of kind 8, the wall sentry's patrol point, the priest's two searches, the homeless' house and count,
// the ambient counters, the action of kind 10) against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a
// copy of the game's address range (core::site::g_imageShift) with fake callees (no game, no DLL). The test places
// its data at addresses it writes as literals (not the implementation's constants).
//
// The callees are recorded (which, and their arguments, in order): the tile search 0x4a3a20 and the population
// update 0x567650 (still the original's) and building_storage_amount 0x48afa0 (replaced; here a fake as well, so that
// the test chooses the amounts) answer from their arguments; the tile search writes the three dwords the original
// writes, the population update the two dwords it updates. Hand-written cases with the whole eax and the memory as
// literals; random states against a model written a second way (by what each function means, not instruction by
// instruction) that calls the same fakes: the result, the calls and the memory must be the same, and every byte that
// changed must be one the registration declares. Every branch mark reached, and every entry of the two jump tables
// tried. This checks our code against our reading of the original; that it is the same as the original is shown by
// the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure_errands.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/building_queries.h"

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
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingCount = 4000;
constexpr DWORD kLitFigures = 0xdbd788, kLitFigureSize = 0x184, kLitFigureCount = 2000;
constexpr DWORD kLitStorages = 0x9214f8, kLitStorageSize = 0x10c;
constexpr DWORD kLitDistX = 0xf1395c, kLitDistY = 0xf13958;
constexpr DWORD kLitRuinDist = 0x91ec38, kLitRuinCount = 0x91ec3c, kLitRuinCopy = 0x91ec40, kLitRuinList = 0x91f1d0;
constexpr DWORD kLitHighest = 0x91ebf8, kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c;
constexpr DWORD kLitTileY = 0xf13940, kLitTileX = 0xf13944, kLitTileOffset = 0xda2418;
constexpr DWORD kLitGoodSkip = 0xfe94e0, kLitLive = 0x666808, kLitGone = 0x666810, kLitCurrent = 0xef57ec;
constexpr DWORD kLitHomeless = 0xfe9150, kLitPopulation = 0xfe6a7c, kLitHighestPop = 0xfeb0ec;
constexpr DWORD kLitNear = 0x4a3a20, kLitAddPop = 0x567650, kLitAmount = 0x48afa0;

// The copy of the game's range: from the image's base to past the highest population.
constexpr DWORD kLow = 0x400000, kHigh = 0xfec000, kSize = kHigh - kLow;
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
// A building's, a figure's and a storage record's field (the number in 32 bits, as the game computes it).
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD SA(int record, DWORD field)
{
    return kLitStorages + static_cast<u32>(record) * kLitStorageSize + field;
}

// --- the callees

struct Call {
    char who;
    int a, b, c, d;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && c == o.c && d == o.d;
    }
};
std::vector<Call> g_calls;

u32 g_salt = 0;
u32 Mix(u32 a, u32 b, u32 c)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + g_salt) * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}

// The tile search: yes for about one argument set in g_nearRate (by g_nearMode: 0 by the arguments, 1 never, 2
// always). Like the original it writes its three dwords whether it finds a tile or not.
int g_nearMode = 0;
u32 g_nearRate = 3;
int __cdecl FakeNear(int x, int y, int size, int radius)
{
    g_calls.push_back({'n', x, y, size, radius});
    const u32 h = Mix(static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size));
    Wr<u32>(kLitTileY, static_cast<u32>(y) + (h & 0x3u));
    Wr<u32>(kLitTileX, static_cast<u32>(x) + (h >> 2 & 0x3u));
    Wr<u32>(kLitTileOffset, h);
    bool yes = h % g_nearRate == 0;
    if (g_nearMode == 1) {
        yes = false;
    }
    else if (g_nearMode == 2) {
        yes = true;
    }
    return yes ? 1 : 0;
}
// The population update as the original's 0x567650 and 0x566930 do it.
int __cdecl FakeAddPopulation(int people)
{
    g_calls.push_back({'p', people, 0, 0, 0});
    s32 pop = static_cast<s32>(Rd<u32>(kLitPopulation) + static_cast<u32>(people));
    if (pop < 0) {
        pop = 0;
    }
    Wr<s32>(kLitPopulation, pop);
    if (pop > Rd<s32>(kLitHighestPop)) {
        Wr<s32>(kLitHighestPop, pop);
    }
    return pop;
}
// building_storage_amount: 0 .. 499 mostly, sometimes far out.
int __cdecl FakeAmount(int building, int good)
{
    g_calls.push_back({'a', building, good, 0, 0});
    const u32 h = Mix(static_cast<u32>(building), static_cast<u32>(good), 11u);
    switch (h % 8u) {
    case 0: return 0;
    case 1: return static_cast<int>((h >> 8) % 5u) * 100;
    case 2: return static_cast<int>(h >> 3);
    default: return static_cast<int>((h >> 8) % 500u) - 20;
    }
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
    {kLitBuildings - 3 * kLitBuildingSize, kLitBuildings + (kLitBuildingCount + 4) * kLitBuildingSize},
    {kLitFigures - 3 * kLitFigureSize, kLitFigures + (kLitFigureCount + 4) * kLitFigureSize},
    {kLitStorages, kLitStorages + 200 * kLitStorageSize},
    {0x91ebe0, 0x91f600},
    {0xf13900, 0xf13980},
    {0xda2400, 0xda2fa0},
    {0x666800, 0x666820},
    {0xef57e0, 0xef5800},
    {0xfe6a60, 0xfe6a80},
    {0xfe9140, 0xfe9160},
    {0xfe94d0, 0xfe9510},
    {0xfeb0e0, 0xfeb100},
};

void ClearData()
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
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
// The first byte that differs between a and b (only those outside the declared memory with reg), or 0. Blocks of 64
// bytes that are the same are skipped whole.
DWORD Differs(const std::vector<u8> &a, const std::vector<u8> &b, const ri::Replaced *reg)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD x = p.low; x < p.high; x += 64, at += 64) {
            const DWORD n = p.high - x < 64 ? p.high - x : 64;
            if (std::memcmp(a.data() + at, b.data() + at, n) == 0) {
                if (n < 64) {
                    at -= 64 - n;
                }
                continue;
            }
            for (DWORD k = 0; k < n; ++k) {
                if (a[at + k] != b[at + k] && (!reg || !Declared(x + k, *reg))) {
                    return x + k;
                }
            }
            if (n < 64) {
                at -= 64 - n;
            }
        }
    }
    return 0;
}

// --- the functions

enum class Fn { kRuin, kIdle, kSentry, kAnimal, kStorage, kHouse, kHomeless, kAmbient, kFire };
constexpr int kFns = 9;

struct Args {
    int a[2];
};

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kRuin: return zr::kClosestBurningRuin;
    case Fn::kIdle: return zr::kClosestIdleSuperintendent;
    case Fn::kSentry: return zr::kSentryPickPatrol;
    case Fn::kAnimal: return zr::kPriestFindAnimal;
    case Fn::kStorage: return zr::kPriestFindStorage;
    case Fn::kHouse: return zr::kClosestHouseWithRoom;
    case Fn::kHomeless: return zr::kPopulationAddHomeless;
    case Fn::kAmbient: return zr::kAmbientCountsShift;
    default: return zr::kFireFigureAction;
    }
}
int Ours(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kRuin: return zr::ClosestBurningRuin(x.a[0], x.a[1]);
    case Fn::kIdle: return zr::ClosestIdleSuperintendent(x.a[0], x.a[1]);
    case Fn::kSentry: return zr::SentryPickPatrol(x.a[0]);
    case Fn::kAnimal: return zr::PriestFindAnimal();
    case Fn::kStorage: return zr::PriestFindStorage();
    case Fn::kHouse: return zr::ClosestHouseWithRoom(x.a[0], x.a[1]);
    case Fn::kHomeless: return zr::PopulationAddHomeless(x.a[0]);
    case Fn::kAmbient: return zr::AmbientCountsShift();
    default: return zr::FireFigureAction();
    }
}

// --- the model: a second reading of the disassembly, by what each function means

// |a - b| as the original computes it: the difference in 32 bits, the smaller from the larger (signed).
s32 Apart(s32 a, s32 b)
{
    return static_cast<s32>(a > b ? static_cast<u32>(a) - static_cast<u32>(b) : static_cast<u32>(b) - static_cast<u32>(a));
}
// The larger distance, both stored (the column's first).
s32 Chebyshev(s32 x, s32 y, s32 tx, s32 ty)
{
    const s32 dx = Apart(x, tx), dy = Apart(y, ty);
    Wr<s32>(kLitDistX, dx);
    Wr<s32>(kLitDistY, dy);
    return dx > dy ? dx : dy;
}

int ModelRuin(int x, int y)
{
    Wr<s32>(kLitRuinDist, 10000);
    const s32 count = Rd<s32>(kLitRuinCount);
    Wr<s32>(kLitRuinCopy, 0);
    if (count <= 0) {
        return 0;
    }
    Wr<s32>(kLitRuinCopy, count);
    s32 occupiedDist = 10000, occupied = 0, free = 0;
    for (s32 k = 0; k < count; ++k) {
        const int b = Rd<s16>(kLitRuinList + 2 * static_cast<u32>(k));
        if (Rd<u8>(BA(b, 0)) != 1 || Rd<u16>(BA(b, 0x38)) != 0 || Rd<u16>(BA(b, 0x4a)) == 0 || Rd<u8>(BA(b, 0xcd)) != 0 ||
            Rd<u16>(BA(b, 0x20)) == 0) {
            continue;
        }
        const s32 d = Chebyshev(x, y, Rd<s16>(BA(b, 6)), Rd<s16>(BA(b, 8)));
        const int g = Rd<s16>(BA(b, 0x30));
        if (g != 0) {
            const bool busy = Rd<u8>(FA(g, 0xa)) == 8 && (Rd<u8>(FA(g, 0x38)) == 10 || Rd<u8>(FA(g, 0x38)) == 11);
            if (!busy) {
                Wr<s16>(BA(b, 0x30), 0);
            }
        }
        if (Rd<s16>(BA(b, 0x30)) == 0) {
            if (d < Rd<s32>(kLitRuinDist)) {
                Wr<s32>(kLitRuinDist, d);
                free = b;
            }
        }
        else if (d < occupiedDist) {
            occupiedDist = d;
            occupied = b;
        }
    }
    if (free != 0) {
        return free;
    }
    return occupiedDist <= 2 ? occupied : 0;
}
int ModelIdle(int x, int y)
{
    s32 best = 10000, id = 0;
    for (int g = 1; g < 2000; ++g) {
        if (Rd<u8>(FA(g, 0xe)) != 1 || Rd<u8>(FA(g, 0xa)) != 8) {
            continue;
        }
        const int action = Rd<u8>(FA(g, 0x38));
        if ((action >= 4 && action <= 7) || (action >= 10 && action <= 13)) {
            continue;
        }
        const s32 d = Chebyshev(Rd<s16>(FA(g, 0x14)), Rd<s16>(FA(g, 0x16)), x, y);
        if (d < best) {
            best = d;
            id = g;
        }
    }
    return id;
}
void SentryMove(int direction, int step, s32 &x, s32 &y)
{
    const u32 s = static_cast<u32>(step);
    switch (direction) {
    case 0: y = static_cast<s32>(static_cast<u32>(y) - s); break;
    case 2: x = static_cast<s32>(static_cast<u32>(x) + s); break;
    case 4: y = static_cast<s32>(static_cast<u32>(y) + s); break;
    case 6: x = static_cast<s32>(static_cast<u32>(x) - s); break;
    default: break;
    }
    x = x < 0 ? 0 : x;
    y = y < 0 ? 0 : y;
    const s32 w = Rd<s32>(kLitWidth), h = Rd<s32>(kLitHeight);
    x = x < w ? x : static_cast<s32>(static_cast<u32>(w) - 1u);
    y = y < h ? y : static_cast<s32>(static_cast<u32>(h) - 1u);
}
u8 Turned(u8 d)
{
    const u8 t = static_cast<u8>(d + 2);
    return t > 6 ? 0 : t;
}
int ModelSentry(int g)
{
    const int b = Rd<s16>(FA(g, 0x5a));
    const DWORD dir = BA(b, 0x34);
    s32 x = Rd<s16>(BA(b, 6)), y = Rd<s16>(BA(b, 8));
    SentryMove(Rd<u8>(dir), 8, x, y);
    if (FakeNear(x, y, 1, 6) != 0) {
        Wr<u8>(dir, Turned(Rd<u8>(dir)));
        return 1;
    }
    for (int k = 0; k < 4; ++k) {
        const u8 old = Rd<u8>(dir);
        Wr<u8>(dir, Turned(old));
        x = Rd<s16>(BA(b, 6));
        y = Rd<s16>(BA(b, 8));
        SentryMove(old, 3, x, y);
        if (FakeNear(x, y, 2, 6) != 0) {
            return 1;
        }
    }
    return 0;
}
bool AnimalFree(int g)
{
    const s32 claim = Rd<s32>(FA(g, 0x138));
    return claim == 0 || Rd<u8>(FA(claim, 0xa)) != 0x41;
}
int ModelAnimal()
{
    for (int g = 1; g < 2000; ++g) {
        if (Rd<u8>(FA(g, 0xe)) != 1 || Rd<u8>(FA(g, 0x38)) == 4) {
            continue;
        }
        const u8 kind = Rd<u8>(FA(g, 0xa));
        if ((kind == 0x31 || kind == 0x32 || (kind == 0x4c && Rd<u8>(FA(g, 0xb)) == 2)) && AnimalFree(g)) {
            return g;
        }
    }
    for (int g = 1; g < 2000; ++g) {
        if (Rd<u8>(FA(g, 0xe)) == 1 && Rd<u8>(FA(g, 0x38)) != 4 && Rd<u8>(FA(g, 0xa)) == 0x4c &&
            Rd<u8>(FA(g, 0xb)) == 3 && AnimalFree(g)) {
            return g;
        }
    }
    return 0;
}
int ModelStorage()
{
    for (int r = 1; r < 200; ++r) {
        const int b = Rd<s16>(SA(r, 4));
        const int type = Rd<s16>(BA(b, 0x10));
        s32 sum;
        if (type == 0x39) {
            sum = static_cast<s32>(0xc80u - static_cast<u32>(static_cast<s32>(Rd<s16>(BA(b, 0x56)))));
        }
        else if (type == 0x3a || type == 0x3d || type == 0x3e) {
            u32 total = 0;
            for (int good = 1; good <= 8; ++good) {
                if (Rd<u32>(kLitGoodSkip + 4 * static_cast<u32>(good)) == 0) {
                    total += static_cast<u32>(FakeAmount(b, good));
                }
            }
            sum = static_cast<s32>(total);
        }
        else {
            continue;
        }
        if (sum >= 400 && b != 0) {
            return b;
        }
    }
    return 0;
}
int ModelHouse(int x, int y)
{
    s32 best = 1000, id = 0;
    for (int b = 1; b <= Rd<s32>(kLitHighest); ++b) {
        if (Rd<u8>(BA(b, 0)) != 1 || Rd<u8>(BA(b, 5)) == 0 || Rd<s16>(BA(b, 0x20)) <= 0 || Rd<s16>(BA(b, 0x1e)) <= 0 ||
            Rd<u16>(BA(b, 0x2e)) != 0) {
            continue;
        }
        const s32 d = Chebyshev(x, y, Rd<s16>(BA(b, 6)), Rd<s16>(BA(b, 8)));
        if (d < best) {
            best = d;
            id = b;
        }
    }
    return id;
}
int ModelHomeless(int n)
{
    Wr<u32>(kLitHomeless, Rd<u32>(kLitHomeless) - static_cast<u32>(n));
    return FakeAddPopulation(n);
}
int ModelAmbient()
{
    Wr<u32>(kLitLive, Rd<u32>(kLitLive) - 1u);
    Wr<u32>(kLitGone, Rd<u32>(kLitGone) + 1u);
    return static_cast<int>(Rd<u32>(kLitGone));
}
int ModelFire()
{
    const int g = Rd<s32>(kLitCurrent);
    Wr<u8>(FA(g, 0xc), 1);
    const int b = Rd<s16>(FA(g, 0x5e));
    const bool gone = Rd<u16>(BA(b, 0x4a)) == 0 || Rd<u16>(BA(b, 0x10)) != Rd<u8>(FA(g, 0xb)) || Rd<u8>(BA(b, 0)) == 4;
    if (gone) {
        Wr<u8>(FA(g, 0xe), 2);
    }
    return static_cast<int>(static_cast<u32>(g) * kLitFigureSize);
}
int Model(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kRuin: return ModelRuin(x.a[0], x.a[1]);
    case Fn::kIdle: return ModelIdle(x.a[0], x.a[1]);
    case Fn::kSentry: return ModelSentry(x.a[0]);
    case Fn::kAnimal: return ModelAnimal();
    case Fn::kStorage: return ModelStorage();
    case Fn::kHouse: return ModelHouse(x.a[0], x.a[1]);
    case Fn::kHomeless: return ModelHomeless(x.a[0]);
    case Fn::kAmbient: return ModelAmbient();
    default: return ModelFire();
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

// Ours against the model from the same state; the state is put back. Prints only what is wrong.
bool Against(Fn f, const Args &x, bool inDomain = true)
{
    const ri::Replaced &reg = Reg(f);
    const std::vector<u8> before = Save();
    g_calls.clear();
    int got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = Ours(f, x);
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
    const int want = Model(f, x);
    const std::vector<Call> wantCalls = g_calls;
    const std::vector<u8> wantMem = Save();
    Load(before);
    const DWORD diff = Differs(after, wantMem, nullptr);
    const DWORD outside = inDomain ? Differs(before, after, &reg) : 0;
    const bool ok = got == want && calls == wantCalls && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d): result %d (model %d), calls %zu (model %zu), first difference 0x%lx, first "
                        "byte outside the declared 0x%lx\n",
                        reg.name, x.a[0], x.a[1], got, want, calls.size(), wantCalls.size(),
                        static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

// A ruin the search looks at: in use, +0x38 0, +0x4a and +0x20 not 0, +0xcd 0; at (x, y).
void Ruin(int b, int x, int y, int figure)
{
    Wr<u8>(BA(b, 0), 1);
    Wr<u16>(BA(b, 0x4a), 1);
    Wr<u16>(BA(b, 0x20), 1);
    Wr<s16>(BA(b, 6), static_cast<s16>(x));
    Wr<s16>(BA(b, 8), static_cast<s16>(y));
    Wr<s16>(BA(b, 0x30), static_cast<s16>(figure));
}
void RuinList(std::initializer_list<int> ids)
{
    Wr<s32>(kLitRuinCount, static_cast<s32>(ids.size()));
    DWORD at = kLitRuinList;
    for (int id : ids) {
        Wr<s16>(at, static_cast<s16>(id));
        at += 2;
    }
}

void RuinCases()
{
    ClearData();
    Wr<s32>(kLitRuinCopy, 77);
    Wr<s32>(kLitRuinCount, 0);
    Check(zr::ClosestBurningRuin(10, 10) == 0 && Rd<s32>(kLitRuinDist) == 10000 && Rd<s32>(kLitRuinCopy) == 0,
          "burning_ruin, no ruins: 0; 0x91ec38 10000, 0x91ec40 0");
    // Ruins 5 (free, 4 away), 6 (free, 2 away), 7 (dealt with by figure 30 of kind 8 in action 10, 1 away), 8 (named
    // by figure 31 of kind 8 in action 3: cleared, then free, 3 away).
    Ruin(5, 14, 10, 0);
    Ruin(6, 10, 12, 0);
    Ruin(7, 9, 10, 30);
    Ruin(8, 7, 11, 31);
    Wr<u8>(FA(30, 0xa), 8);
    Wr<u8>(FA(30, 0x38), 10);
    Wr<u8>(FA(31, 0xa), 8);
    Wr<u8>(FA(31, 0x38), 3);
    RuinList({5, 6, 7, 8});
    int r = zr::ClosestBurningRuin(10, 10);
    Check(r == 6 && Rd<s32>(kLitRuinDist) == 2 && Rd<s32>(kLitRuinCopy) == 4 && Rd<s16>(BA(7, 0x30)) == 30 &&
              Rd<s16>(BA(8, 0x30)) == 0 && Rd<s32>(kLitDistX) == 3 && Rd<s32>(kLitDistY) == 1,
          "burning_ruin: the nearest free one (6, 2 tiles); 7 kept its busy figure, 8's figure cleared; the distances "
          "left are the last ruin's (3, 1)");
    // Only ruin 7 (dealt with, 1 away): the fallback, 0x91ec38 stays 10000; 3 away: 0.
    ClearData();
    Ruin(7, 9, 10, 30);
    Wr<u8>(FA(30, 0xa), 8);
    Wr<u8>(FA(30, 0x38), 11);
    RuinList({7});
    Check(zr::ClosestBurningRuin(10, 10) == 7 && Rd<s32>(kLitRuinDist) == 10000,
          "burning_ruin, only one dealt with 1 tile away: it (7), the distance not set");
    Check(zr::ClosestBurningRuin(12, 10) == 0, "burning_ruin, only one dealt with 3 tiles away: 0");
    Check(zr::ClosestBurningRuin(11, 10) == 7 && Rd<s32>(kLitRuinDist) == 10000,
          "burning_ruin, only one dealt with exactly 2 tiles away: it (7; 0x49368a jg takes only above 2)");
    // Building 0 in the list as a ruin nobody deals with: the free ruin found is 0, which 0x493683 takes as none, so
    // the fallback to the one dealt with runs; 0x91ec38 keeps building 0's distance (0x493660).
    ClearData();
    Ruin(0, 10, 12, 0);
    Ruin(7, 9, 10, 30);
    Wr<u8>(FA(30, 0xa), 8);
    Wr<u8>(FA(30, 0x38), 10);
    RuinList({0, 7});
    int r0 = zr::ClosestBurningRuin(10, 10);
    Check(r0 == 7 && Rd<s32>(kLitRuinDist) == 2 && Rd<s32>(kLitDistX) == 1 && Rd<s32>(kLitDistY) == 0,
          "burning_ruin, building 0 free 2 tiles away and 7 dealt with 1 away: 7 (the fallback); 0x91ec38 2");
    r0 = zr::ClosestBurningRuin(12, 10);
    Check(r0 == 0 && Rd<s32>(kLitRuinDist) == 2,
          "burning_ruin, the same from (12, 10): building 0 free 2 tiles away, 7 dealt with 3 away: 0; 0x91ec38 2");
    // A ruin that fails each test is passed by.
    ClearData();
    const DWORD fields[] = {0, 0x38, 0x4a, 0xcd, 0x20};
    bool passed = true;
    for (DWORD fld : fields) {
        Ruin(9, 10, 10, 0);
        if (fld == 0) {
            Wr<u8>(BA(9, 0), 2);
        }
        else if (fld == 0x4a || fld == 0x20) {
            Wr<u16>(BA(9, fld), 0);
        }
        else if (fld == 0xcd) {
            Wr<u8>(BA(9, fld), 1);
        }
        else {
            Wr<u16>(BA(9, fld), 5);
        }
        RuinList({9});
        passed = passed && zr::ClosestBurningRuin(10, 10) == 0;
        ClearData();
    }
    Check(passed, "burning_ruin: a ruin not in use, with +0x38, without +0x4a, with +0xcd or without +0x20: passed by");
}

void IdleCases()
{
    ClearData();
    // Figures 3 (kind 8, action 8, 5 away), 4 (kind 8, action 0, 2 away), 5 (kind 8, action 10: busy), 6 (kind 7).
    const int setup[][4] = {{3, 8, 8, 15}, {4, 8, 0, 12}, {5, 8, 10, 10}, {6, 7, 0, 10}};
    for (const auto &s : setup) {
        Wr<u8>(FA(s[0], 0xe), 1);
        Wr<u8>(FA(s[0], 0xa), static_cast<u8>(s[1]));
        Wr<u8>(FA(s[0], 0x38), static_cast<u8>(s[2]));
        Wr<s16>(FA(s[0], 0x14), static_cast<s16>(s[3]));
        Wr<s16>(FA(s[0], 0x16), 10);
    }
    Check(zr::ClosestIdleSuperintendent(10, 10) == 4 && Rd<s32>(kLitDistX) == 2 && Rd<s32>(kLitDistY) == 0,
          "idle_superintendent: the nearest idle one (4); the distances of the last looked at (4: 2, 0)");
    // Every entry of the table: actions 0 .. 20 for a lone figure of kind 8.
    ClearData();
    Wr<u8>(FA(9, 0xe), 1);
    Wr<u8>(FA(9, 0xa), 8);
    bool table = true;
    for (int action = 0; action <= 20; ++action) {
        Wr<u8>(FA(9, 0x38), static_cast<u8>(action));
        const bool busy = (action >= 4 && action <= 7) || (action >= 10 && action <= 13);
        table = table && zr::ClosestIdleSuperintendent(0, 0) == (busy ? 0 : 9);
    }
    Check(table, "idle_superintendent: actions 4 .. 7 and 10 .. 13 pass the figure by, 0 .. 3, 8, 9, 14 .. 20 do not");
}

void SentryCases()
{
    ClearData();
    Wr<s32>(kLitWidth, 100);
    Wr<s32>(kLitHeight, 90);
    Wr<s16>(FA(12, 0x5a), 40);
    Wr<s16>(BA(40, 6), 50);
    Wr<s16>(BA(40, 8), 60);
    Wr<u8>(BA(40, 0x34), 2);
    g_nearMode = 2;
    g_calls.clear();
    int r = zr::SentryPickPatrol(12);
    Check(r == 1 && g_calls.size() == 1 && g_calls[0] == Call{'n', 58, 60, 1, 6} && Rd<u8>(BA(40, 0x34)) == 4,
          "sentry_pick_patrol, direction 2: 8 tiles east (58, 60), found: direction 4; 1");
    Wr<u8>(BA(40, 0x34), 6);
    Wr<s16>(BA(40, 6), 3);
    g_calls.clear();
    r = zr::SentryPickPatrol(12);
    Check(r == 1 && g_calls[0] == Call{'n', 0, 60, 1, 6} && Rd<u8>(BA(40, 0x34)) == 0,
          "sentry_pick_patrol, direction 6 from column 3: column 0 (bounded); found: direction 8 wraps to 0");
    g_nearMode = 1;
    Wr<u8>(BA(40, 0x34), 0);
    Wr<s16>(BA(40, 6), 99);
    Wr<s16>(BA(40, 8), 2);
    g_calls.clear();
    r = zr::SentryPickPatrol(12);
    Check(r == 0 && g_calls.size() == 5 && g_calls[0] == Call{'n', 99, 0, 1, 6} && g_calls[1] == Call{'n', 99, 0, 2, 6} &&
              g_calls[2] == Call{'n', 99, 2, 2, 6} && g_calls[3] == Call{'n', 99, 5, 2, 6} &&
              g_calls[4] == Call{'n', 96, 2, 2, 6} && Rd<u8>(BA(40, 0x34)) == 0,
          "sentry_pick_patrol, nothing found: north to row 0, then the four tries north, east (column 102 bounded to "
          "99), south, west, each turning the direction (2, 4, 6, then 8 wraps to 0); 0");
    Wr<u8>(BA(40, 0x34), 0xfe);
    g_calls.clear();
    r = zr::SentryPickPatrol(12);
    Check(r == 0 && g_calls[0] == Call{'n', 99, 2, 1, 6} && Rd<u8>(BA(40, 0x34)) == 6,
          "sentry_pick_patrol, direction 0xfe: no move, the turns 0xfe + 2 = 0, 2, 4, 6");
    // A width or height of 0 or less: no column or row is below it, so the tile becomes width - 1, height - 1
    // (0x4cfdf5, 0x4cfe01), in 32 bits.
    g_nearMode = 2;
    Wr<s32>(kLitWidth, 0);
    Wr<s32>(kLitHeight, -5);
    Wr<s16>(BA(40, 6), 50);
    Wr<s16>(BA(40, 8), 60);
    Wr<u8>(BA(40, 0x34), 2);
    g_calls.clear();
    r = zr::SentryPickPatrol(12);
    Check(r == 1 && g_calls.size() == 1 && g_calls[0] == Call{'n', -1, -6, 1, 6},
          "sentry_pick_patrol, width 0 and height -5: the tile (58, 60) becomes (-1, -6)");
    Wr<s32>(kLitWidth, static_cast<s32>(0x80000000u));
    Wr<s32>(kLitHeight, 1);
    g_calls.clear();
    r = zr::SentryPickPatrol(12);
    Check(r == 1 && g_calls.size() == 1 && g_calls[0] == Call{'n', 0x7fffffff, 0, 1, 6},
          "sentry_pick_patrol, width 0x80000000 and height 1: the tile becomes (0x7fffffff, 0)");
    g_nearMode = 1;
    Wr<s32>(kLitWidth, -1);
    Wr<s32>(kLitHeight, 0);
    Wr<u8>(BA(40, 0x34), 0);
    g_calls.clear();
    r = zr::SentryPickPatrol(12);
    bool bounded = r == 0 && g_calls.size() == 5;
    for (const Call &c : g_calls) {
        bounded = bounded && c.a == -2 && c.b == -1;
    }
    Check(bounded, "sentry_pick_patrol, width -1 and height 0, nothing found: every one of the five tiles is (-2, -1)");
    g_nearMode = 0;
}

void AnimalCases()
{
    ClearData();
    Check(zr::PriestFindAnimal() == 0, "priest_find_animal, no figures: 0");
    // Figure 10: kind 0x4c of sub-kind 3 (second pass); 20: kind 0x32 claimed by figure 21 of kind 0x41; 30: kind
    // 0x31 in action 4; 40: kind 0x4c of sub-kind 2 claimed by figure 41 of kind 0x40.
    const int setup[][5] = {{10, 0x4c, 3, 0, 1}, {20, 0x32, 0, 21, 1}, {30, 0x31, 0, 0, 1}, {40, 0x4c, 2, 41, 1}};
    for (const auto &s : setup) {
        Wr<u8>(FA(s[0], 0xe), static_cast<u8>(s[4]));
        Wr<u8>(FA(s[0], 0xa), static_cast<u8>(s[1]));
        Wr<u8>(FA(s[0], 0xb), static_cast<u8>(s[2]));
        Wr<s32>(FA(s[0], 0x138), s[3]);
    }
    Wr<u8>(FA(21, 0xa), 0x41);
    Wr<u8>(FA(41, 0xa), 0x40);
    Wr<u8>(FA(30, 0x38), 4);
    Check(zr::PriestFindAnimal() == 40, "priest_find_animal: 20 claimed by kind 0x41, 30 in action 4; 40 (claimed by "
                                        "kind 0x40) taken before 10 of the second pass");
    Wr<u8>(FA(41, 0xa), 0x41);
    Check(zr::PriestFindAnimal() == 10, "priest_find_animal: no first-pass animal left: 10 of the second pass");
}

int g_amountAnswer = 0;
int __cdecl FixedAmount(int building, int good)
{
    g_calls.push_back({'a', building, good, 0, 0});
    return g_amountAnswer;
}

void StorageCases()
{
    ClearData();
    Check(zr::PriestFindStorage() == 0, "priest_find_storage, no records: 0");
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FixedAmount));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    // Every entry of the table (types 0x39 + 1 .. 5; 0x39 itself is taken apart before) and types around it.
    Wr<s16>(SA(3, 4), 50);
    g_amountAnswer = 60;
    bool table = true;
    for (int type = 0x37; type <= 0x40; ++type) {
        if (type == 0x39) {
            continue;
        }
        Wr<s16>(BA(50, 0x10), static_cast<s16>(type));
        g_calls.clear();
        const int r = zr::PriestFindStorage();
        const bool sums = type == 0x3a || type == 0x3d || type == 0x3e;
        table = table && r == (sums ? 50 : 0) && g_calls.size() == (sums ? 8u : 0u) &&
                (!sums || (g_calls[0] == Call{'a', 50, 1, 0, 0} && g_calls[7] == Call{'a', 50, 8, 0, 0}));
    }
    Check(table, "priest_find_storage: types 0x3a, 0x3d, 0x3e sum goods 1 .. 8 (8 x 60 = 480: found), 0x3b, 0x3c and "
                 "the others go on");
    Wr<s16>(BA(50, 0x10), 0x3a);
    Wr<u32>(kLitGoodSkip + 4, 1);
    Wr<u32>(kLitGoodSkip + 32, 1);
    g_calls.clear();
    Check(zr::PriestFindStorage() == 0 && g_calls.size() == 6,
          "priest_find_storage: goods 1 and 8 left out: 6 x 60 = 360, below 400: 0");
    Wr<s16>(BA(50, 0x10), 0x39);
    Wr<s16>(BA(50, 0x56), 2800);
    Wr<s16>(SA(1, 4), 0); // building 0 of type 0x39 with 0: found, but the result 0 goes on
    Wr<s16>(BA(0, 0x10), 0x39);
    g_calls.clear();
    Check(zr::PriestFindStorage() == 50 && g_calls.empty(),
          "priest_find_storage, type 0x39: 0xc80 - 2800 = 400 is enough (building 0 before it found, but 0 goes on)");
    Wr<s16>(BA(50, 0x56), 2801);
    Check(zr::PriestFindStorage() == 0, "priest_find_storage, type 0x39: 0xc80 - 2801 = 399: 0");
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
}

void HouseCases()
{
    ClearData();
    Wr<s32>(kLitHighest, 0);
    Check(zr::ClosestHouseWithRoom(1, 1) == 0, "house_with_room, no buildings in use: 0");
    const int setup[][3] = {{2, 20, 20}, {3, 12, 10}, {4, 11, 11}, {5, 10, 30}};
    for (const auto &s : setup) {
        Wr<u8>(BA(s[0], 0), 1);
        Wr<u8>(BA(s[0], 5), 1);
        Wr<s16>(BA(s[0], 0x20), 1);
        Wr<s16>(BA(s[0], 0x1e), 1);
        Wr<s16>(BA(s[0], 6), static_cast<s16>(s[1]));
        Wr<s16>(BA(s[0], 8), static_cast<s16>(s[2]));
    }
    Wr<s32>(kLitHighest, 5);
    Check(zr::ClosestHouseWithRoom(10, 10) == 4 && Rd<s32>(kLitDistX) == 0 && Rd<s32>(kLitDistY) == 20,
          "house_with_room: the nearest (4, 1 tile), the first of equals; the distances left are the last house's "
          "(5: 0, 20)");
    Wr<s16>(BA(4, 0x2e), 1);
    Check(zr::ClosestHouseWithRoom(10, 10) == 3, "house_with_room: house 4 with +0x2e passed by: 3");
    Wr<s32>(kLitHighest, 2);
    Check(zr::ClosestHouseWithRoom(10, 10) == 2, "house_with_room: only buildings 1 .. 2 looked at: 2");
}

void SmallCases()
{
    ClearData();
    Wr<s32>(kLitHomeless, 50);
    Wr<s32>(kLitPopulation, 1000);
    Wr<s32>(kLitHighestPop, 1003);
    g_calls.clear();
    int r = zr::PopulationAddHomeless(7);
    Check(r == 1007 && Rd<s32>(kLitHomeless) == 43 && Rd<s32>(kLitHighestPop) == 1007 && g_calls.size() == 1 &&
              g_calls[0] == Call{'p', 7, 0, 0, 0},
          "population_add_homeless(7): homeless 50 - 7, the population update called with 7, its eax (1007)");
    Wr<s32>(kLitLive, 0);
    Wr<s32>(kLitGone, 9);
    r = zr::AmbientCountsShift();
    Check(r == 10 && Rd<s32>(kLitLive) == -1 && Rd<s32>(kLitGone) == 10, "ambient_counts_shift: 0 - 1, 9 + 1; eax 10");
    // The action of kind 10.
    ClearData();
    Wr<s32>(kLitCurrent, 33);
    Wr<s16>(FA(33, 0x5e), 70);
    Wr<u8>(FA(33, 0xb), 0x51);
    Wr<u8>(FA(33, 0xe), 1);
    Wr<u16>(BA(70, 0x4a), 1);
    Wr<u16>(BA(70, 0x10), 0x51);
    Wr<u8>(BA(70, 0), 1);
    r = zr::FireFigureAction();
    Check(r == 33 * 0x184 && Rd<u8>(FA(33, 0xc)) == 1 && Rd<u8>(FA(33, 0xe)) == 1,
          "fire_figure_action: building 70 there, of the figure's type, in state 1: +0xc 1, kept; eax 33 * 0x184");
    Wr<u16>(BA(70, 0x10), 0x151);
    zr::FireFigureAction();
    Check(Rd<u8>(FA(33, 0xe)) == 2, "fire_figure_action: type word 0x151 against byte 0x51 (16 bits): let go");
    Wr<u8>(FA(33, 0xe), 1);
    Wr<u16>(BA(70, 0x10), 0x51);
    Wr<u8>(BA(70, 0), 4);
    zr::FireFigureAction();
    Check(Rd<u8>(FA(33, 0xe)) == 2, "fire_figure_action: building in state 4: let go");
}

// Numbers outside the arrays, which the original takes as they are (sign-extended words or dwords, multiplied in 32
// bits, not checked): they read and write the records just before or after the array (the copy keeps 3 before and 4
// after).
void OutsideArrayCases()
{
    ClearData();
    Ruin(-1, 10, 11, 0);
    RuinList({-1});
    Check(zr::ClosestBurningRuin(10, 10) == -1 && Rd<s32>(kLitRuinDist) == 1,
          "burning_ruin, list entry -1 (0xffff): building -1, free, 1 tile away: -1; 0x91ec38 1");
    ClearData();
    Ruin(5, 14, 10, 2001); // figure 2001 of kind 8 in action 10: busy, kept
    Ruin(6, 10, 12, -2);   // figure -2 of kind 7: cleared
    Ruin(4002, 9, 10, 0);  // building 4002, free, 1 away
    Wr<u8>(FA(2001, 0xa), 8);
    Wr<u8>(FA(2001, 0x38), 10);
    Wr<u8>(FA(-2, 0xa), 7);
    RuinList({5, 6, 4002});
    Check(zr::ClosestBurningRuin(10, 10) == 4002 && Rd<s16>(BA(5, 0x30)) == 2001 && Rd<s16>(BA(6, 0x30)) == 0 &&
              Rd<s32>(kLitRuinDist) == 1,
          "burning_ruin: ruin 5's figure 2001 busy (kept), ruin 6's figure -2 of kind 7 (cleared), building 4002 the "
          "nearest free: 4002");
    ClearData();
    Wr<s32>(kLitWidth, 100);
    Wr<s32>(kLitHeight, 100);
    Wr<s16>(FA(-1, 0x5a), 4002);
    Wr<s16>(BA(4002, 6), 50);
    Wr<s16>(BA(4002, 8), 60);
    Wr<u8>(BA(4002, 0x34), 4);
    g_nearMode = 2;
    g_calls.clear();
    int r = zr::SentryPickPatrol(-1);
    Check(r == 1 && g_calls.size() == 1 && g_calls[0] == Call{'n', 50, 68, 1, 6} && Rd<u8>(BA(4002, 0x34)) == 6,
          "sentry_pick_patrol, figure -1 whose +0x5a names building 4002 (direction 4): (50, 68); direction 6");
    Wr<s16>(FA(2003, 0x5a), -3);
    Wr<s16>(BA(-3, 6), 20);
    Wr<s16>(BA(-3, 8), 30);
    Wr<u8>(BA(-3, 0x34), 6);
    g_calls.clear();
    r = zr::SentryPickPatrol(2003);
    Check(r == 1 && g_calls.size() == 1 && g_calls[0] == Call{'n', 12, 30, 1, 6} && Rd<u8>(BA(-3, 0x34)) == 0,
          "sentry_pick_patrol, figure 2003 whose +0x5a names building -3 (direction 6): (12, 30); direction 0");
    g_nearMode = 0;
    ClearData();
    // Animals: 10 of kind 0x31 claimed by figure -2 of kind 0x41 (passed by); 20 of kind 0x32 claimed by figure 2002
    // of kind 0x40 (taken).
    Wr<u8>(FA(10, 0xe), 1);
    Wr<u8>(FA(10, 0xa), 0x31);
    Wr<s32>(FA(10, 0x138), -2);
    Wr<u8>(FA(-2, 0xa), 0x41);
    Wr<u8>(FA(20, 0xe), 1);
    Wr<u8>(FA(20, 0xa), 0x32);
    Wr<s32>(FA(20, 0x138), 2002);
    Wr<u8>(FA(2002, 0xa), 0x40);
    Check(zr::PriestFindAnimal() == 20,
          "priest_find_animal: 10 claimed by figure -2 of kind 0x41 passed by, 20 claimed by figure 2002 of kind 0x40: 20");
    ClearData();
    Wr<s16>(SA(1, 4), 4001);
    Wr<s16>(BA(4001, 0x10), 0x39);
    Wr<s16>(BA(4001, 0x56), 2800);
    Check(zr::PriestFindStorage() == 4001,
          "priest_find_storage: record 1 names building 4001, of type 0x39 with 0xc80 - 2800 = 400: 4001");
    Wr<s16>(SA(1, 4), -1);
    Wr<s16>(BA(-1, 0x10), 0x39);
    Wr<s16>(BA(-1, 0x56), 0);
    Check(zr::PriestFindStorage() == -1, "priest_find_storage: record 1 names building -1, of type 0x39 with 0: -1");
    ClearData();
    Wr<u8>(BA(4001, 0), 1);
    Wr<u8>(BA(4001, 5), 1);
    Wr<s16>(BA(4001, 0x20), 1);
    Wr<s16>(BA(4001, 0x1e), 1);
    Wr<s16>(BA(4001, 6), 30);
    Wr<s16>(BA(4001, 8), 30);
    Wr<s32>(kLitHighest, 4001);
    Check(zr::ClosestHouseWithRoom(10, 10) == 4001 && Rd<s32>(kLitDistX) == 20 && Rd<s32>(kLitDistY) == 20,
          "house_with_room: 0x91ebf8 4001, building 4001 the only house: 4001");
    Wr<s32>(kLitHighest, 4000);
    Check(zr::ClosestHouseWithRoom(10, 10) == 0, "house_with_room: 0x91ebf8 4000: building 4001 not looked at: 0");
    ClearData();
    Wr<s32>(kLitCurrent, -1);
    Wr<s16>(FA(-1, 0x5e), 4003);
    Wr<u8>(FA(-1, 0xb), 0x51);
    Wr<u8>(FA(-1, 0xe), 1);
    Wr<u16>(BA(4003, 0x4a), 1);
    Wr<u16>(BA(4003, 0x10), 0x51);
    Wr<u8>(BA(4003, 0), 1);
    r = zr::FireFigureAction();
    Check(r == static_cast<int>(0xfffffe7cu) && Rd<u8>(FA(-1, 0xc)) == 1 && Rd<u8>(FA(-1, 0xe)) == 1,
          "fire_figure_action, current figure -1 whose +0x5e names building 4003 (there, its type, state 1): +0xc 1, "
          "kept; eax -1 * 0x184 = 0xfffffe7c");
    Wr<s16>(FA(-1, 0x5e), -3);
    zr::FireFigureAction();
    Check(Rd<u8>(FA(-1, 0xe)) == 2, "fire_figure_action: +0x5e names building -3, whose +0x4a is 0: let go");
}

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
bool OneIn(int n)
{
    return Rnd(0, n - 1) == 0;
}
int Coordinate()
{
    return Pick({Rnd(0, 99), Rnd(0, 99), Rnd(0, 8), Rnd(91, 99), Rnd(-3, -1), Rnd(100, 103)});
}

// In some states (g_wild) the numbers the records hold go past their arrays: -3 .. -1 and the 4 after the last
// (buildings 4000 .. 4003, figures 2000 .. 2003), which the copy keeps. The writes through such numbers fall outside
// the declared memory, as the original's do, so those states do not check the declared memory of the functions that
// write through them.
bool g_wild = false;
int Wild(int inside, int last) // a number of the array (inside), or one just before or after it when g_wild
{
    return g_wild && OneIn(4) ? Pick({Rnd(-3, -1), Rnd(last + 1, last + 4)}) : inside;
}

// Buildings -3 .. 4003 and figures -3 .. 2003, with the fields the nine read; the ruin list, the storage records, the
// counters. Every figure a building names and every building a figure names is in the copy.
void RandomState()
{
    ClearData();
    g_salt = static_cast<u32>(g_rng());
    g_wild = OneIn(3);
    g_nearRate = static_cast<u32>(Pick({2, 3, 6, 40}));
    const int fail = Pick({3, 6, 20});
    const int animals = Pick({0, 0, 1, 2}); // 1: no first-pass animal, 2: none at all
    for (int g = -3; g < 2004; ++g) {
        Wr<u8>(FA(g, 0xe), static_cast<u8>(Pick({1, 1, 1, 0, 2})));
        Wr<u8>(FA(g, 0x38), static_cast<u8>(Pick({Rnd(0, 20), Rnd(0, 20), 4, 10, 11, 8, 9, 255})));
        const int roll = Rnd(0, 199);
        int kind = roll < 1 ? 0x31 : roll < 2 ? 0x32 : roll < 6 ? 0x4c : roll < 30 ? 8 : roll < 34 ? 0x41 : Rnd(0, 0x50);
        if (kind == 0x31 || kind == 0x32 || kind == 0x4c) {
            if (animals == 1 && kind != 0x4c) {
                kind = 0x33;
            }
        }
        Wr<u8>(FA(g, 0xa), static_cast<u8>(kind));
        int sub = Pick({2, 3, Rnd(0, 5)});
        if (kind == 0x4c && ((animals == 1 && sub == 2) || (animals == 2 && (sub == 2 || sub == 3)))) {
            sub = 5;
        }
        if (animals == 2 && (kind == 0x31 || kind == 0x32)) {
            Wr<u8>(FA(g, 0x38), 4);
        }
        Wr<u8>(FA(g, 0xb), static_cast<u8>(sub));
        Wr<u8>(FA(g, 0xc), static_cast<u8>(Rnd(0, 255)));
        Wr<s16>(FA(g, 0x14), static_cast<s16>(Coordinate()));
        Wr<s16>(FA(g, 0x16), static_cast<s16>(Coordinate()));
        Wr<s16>(FA(g, 0x5a), static_cast<s16>(Wild(Rnd(0, 3999), 3999)));
        Wr<s16>(FA(g, 0x5e), static_cast<s16>(Wild(Rnd(0, 3999), 3999)));
        Wr<s32>(FA(g, 0x138), Pick({0, 0, 0, Wild(Rnd(1, 1999), 1999), 1999}));
    }
    Wr<u8>(FA(1999, 0xa), 0x41);
    Wr<u8>(FA(1, 0xa), 8);
    Wr<u8>(FA(1, 0x38), 10);
    Wr<u8>(FA(2, 0xa), 8);
    Wr<u8>(FA(2, 0x38), 11);
    const int occupied = Pick({0, 1, 2});
    for (int b = -3; b < 4004; ++b) {
        Wr<u8>(BA(b, 0), static_cast<u8>(OneIn(fail) ? Pick({0, 2, 4}) : 1));
        Wr<u8>(BA(b, 5), static_cast<u8>(OneIn(fail) ? 0 : Rnd(1, 255)));
        Wr<s16>(BA(b, 6), static_cast<s16>(Coordinate()));
        Wr<s16>(BA(b, 8), static_cast<s16>(Coordinate()));
        Wr<s16>(BA(b, 0x10), static_cast<s16>(Pick({0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x38, 0x3f, Rnd(0, 0x90), Rnd(0, 0xffff)})));
        Wr<s16>(BA(b, 0x1e), static_cast<s16>(OneIn(fail) ? Pick({0, -1}) : Rnd(1, 9)));
        Wr<s16>(BA(b, 0x20), static_cast<s16>(OneIn(fail) ? Pick({0, -1}) : Rnd(1, 9)));
        Wr<s16>(BA(b, 0x2e), static_cast<s16>(OneIn(fail) ? Rnd(1, 9) : 0));
        Wr<s16>(BA(b, 0x30),
                static_cast<s16>(occupied == 2 || (occupied == 1 && Rnd(0, 1)) ? Pick({1, 2, Wild(Rnd(1, 1999), 1999)}) : 0));
        Wr<u8>(BA(b, 0x34), static_cast<u8>(Pick({0, 2, 4, 6, 0, 2, 4, 6, 1, 3, 5, 7, 0xfe, 0xff, Rnd(0, 255)})));
        Wr<s16>(BA(b, 0x38), static_cast<s16>(OneIn(fail) ? Rnd(1, 9) : 0));
        Wr<s16>(BA(b, 0x4a), static_cast<s16>(OneIn(fail) ? 0 : Rnd(1, 9)));
        Wr<s16>(BA(b, 0x56), static_cast<s16>(Pick({0, 2800, 2801, Rnd(0, 3200), -100, 32767, -32768})));
        Wr<u8>(BA(b, 0xcd), static_cast<u8>(OneIn(fail) ? Rnd(1, 255) : 0));
    }
    for (int r = 0; r < 200; ++r) {
        Wr<s16>(SA(r, 4), static_cast<s16>(Pick({0, Wild(Rnd(0, 3999), 3999), Rnd(0, 20)})));
    }
    const int goods = Pick({0, 1, 1, 2});
    for (DWORD g = 0; g <= 8; ++g) {
        Wr<u32>(kLitGoodSkip + 4 * g, goods == 0 ? 1u : goods == 2 ? 0u : static_cast<u32>(Rnd(0, 1)));
    }
    if (goods == 0) { // nothing reaches 400: every good left out, every building's +0x56 above 2800
        for (int b = -3; b < 4004; ++b) {
            Wr<s16>(BA(b, 0x56), static_cast<s16>(Rnd(2801, 32767)));
        }
    }
    Wr<s32>(kLitRuinCount, Pick({0, -1, 1, 2, Rnd(1, 10), Rnd(1, 100), Rnd(100, 400)}));
    for (int k = 0; k < 400; ++k) {
        Wr<s16>(kLitRuinList + 2 * static_cast<DWORD>(k), static_cast<s16>(Pick({Wild(Rnd(1, 3999), 3999), Rnd(1, 40), 0})));
    }
    Wr<u32>(kLitRuinDist, g_rng());
    Wr<u32>(kLitRuinCopy, g_rng());
    Wr<s32>(kLitHighest, Pick({Rnd(1, 3999), 3999, 0, -1, 1, Rnd(1, 50), Wild(3999, 3999)}));
    // The map's size is 0 or less now and then: the tile then becomes size - 1 (0x4cfdf5, 0x4cfe01).
    Wr<s32>(kLitWidth, Pick({100, 100, 100, Rnd(1, 100), Rnd(1, 100), 0, Rnd(-100, -1)}));
    Wr<s32>(kLitHeight, Pick({100, 100, 100, Rnd(1, 100), Rnd(1, 100), 0, Rnd(-100, -1)}));
    Wr<u32>(kLitTileY, g_rng());
    Wr<u32>(kLitTileX, g_rng());
    Wr<u32>(kLitTileOffset, g_rng());
    Wr<u32>(kLitDistX, g_rng());
    Wr<u32>(kLitDistY, g_rng());
    Wr<s32>(kLitLive, Pick({0, Rnd(0, 750), static_cast<int>(g_rng())}));
    Wr<s32>(kLitGone, Pick({0, -1, Rnd(0, 750), static_cast<int>(g_rng())}));
    Wr<s32>(kLitHomeless, Pick({0, Rnd(0, 500), static_cast<int>(g_rng())}));
    Wr<s32>(kLitPopulation, Pick({0, Rnd(0, 300), Rnd(0, 20000), static_cast<int>(g_rng())}));
    Wr<s32>(kLitHighestPop, Pick({0, Rnd(0, 20000), static_cast<int>(g_rng())}));
    Wr<s32>(kLitCurrent, Wild(Rnd(0, 1999), 1999));
}
void Near(int b, Args *x)
{
    x->a[0] = Rd<s16>(BA(b, 6)) + Pick({0, 0, Rnd(-3, 3)});
    x->a[1] = Rd<s16>(BA(b, 8)) + Pick({0, 0, Rnd(-3, 3)});
}

void RandomCases()
{
    for (int epoch = 0; epoch < 40; ++epoch) {
        RandomState();
        for (int i = 0; i < 40; ++i) {
            Args x{};
            const s32 count = Rd<s32>(kLitRuinCount);
            if (count > 0 && Rnd(0, 2)) {
                Near(Rd<s16>(kLitRuinList + 2 * static_cast<DWORD>(Rnd(0, count - 1))), &x);
            }
            else {
                x.a[0] = Pick({Rnd(-3, 103), static_cast<int>(g_rng())});
                x.a[1] = Pick({Rnd(-3, 103), static_cast<int>(g_rng())});
            }
            Against(Fn::kRuin, x, !g_wild);
            x.a[0] = Pick({Rnd(-3, 103), Rd<s16>(FA(Rnd(1, 1999), 0x14)), static_cast<int>(g_rng())});
            x.a[1] = Pick({Rnd(-3, 103), Rd<s16>(FA(Rnd(1, 1999), 0x16)), static_cast<int>(g_rng())});
            Against(Fn::kIdle, x);
            g_nearMode = Pick({0, 0, 0, 1, 2});
            Against(Fn::kSentry, {{Wild(Rnd(0, 1999), 1999), 0}}, !g_wild);
            g_nearMode = 0;
            Near(Rnd(1, 3999), &x);
            Against(Fn::kHouse, x);
            Against(Fn::kHomeless, {{Pick({Rnd(0, 255), 0, 255, static_cast<int>(g_rng())}), 0}});
            Against(Fn::kAmbient, {});
            Wr<s32>(kLitCurrent, Wild(Rnd(0, 1999), 1999));
            if (Rnd(0, 1)) {
                const int g = Rd<s32>(kLitCurrent), b = Rd<s16>(FA(g, 0x5e));
                Wr<u8>(FA(g, 0xb), static_cast<u8>(Rd<u16>(BA(b, 0x10))));
            }
            Against(Fn::kFire, {}, !g_wild);
            if (i % 8 == 0) {
                Against(Fn::kAnimal, {});
                Against(Fn::kStorage, {});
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
    WriteJump(kLitNear, reinterpret_cast<const void *>(&FakeNear));
    WriteJump(kLitAddPop, reinterpret_cast<const void *>(&FakeAddPopulation));
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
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
    const R regs[] = {
        {&zr::kClosestBurningRuin, "closest_burning_ruin", 0x493510, {0x83, 0xec, 0x10, 0xb9, 0x10, 0x27, 0x00, 0x00}, 2, ri::Kind::kStateful, 42},
        {&zr::kClosestIdleSuperintendent, "closest_idle_superintendent", 0x4cd370, {0x83, 0xec, 0x08, 0x53, 0x8b, 0x5c, 0x24, 0x10}, 2, ri::Kind::kStateful, 22},
        {&zr::kSentryPickPatrol, "sentry_pick_patrol", 0x4cfd80, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x0c}, 1, ri::Kind::kStateful, 42},
        {&zr::kPriestFindAnimal, "priest_find_animal", 0x4e9d90, {0x56, 0x57, 0x33, 0xc0, 0xbe, 0x01, 0x00, 0x00}, 0, ri::Kind::kPure, 38},
        {&zr::kPriestFindStorage, "priest_find_storage", 0x4ea060, {0x83, 0xec, 0x08, 0x53, 0x55, 0x33, 0xc0, 0xb9}, 0, ri::Kind::kPure, 16},
        {&zr::kClosestHouseWithRoom, "closest_house_with_room", 0x486b80, {0x83, 0xec, 0x08, 0x8b, 0x0d, 0xf8, 0xeb, 0x91}, 2, ri::Kind::kStateful, 26},
        {&zr::kPopulationAddHomeless, "population_add_homeless", 0x5675e0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x50, 0x91}, 1, ri::Kind::kStateful, 0},
        {&zr::kAmbientCountsShift, "ambient_counts_shift", 0x4104b0, {0xa1, 0x08, 0x68, 0x66, 0x00, 0x48, 0xa3, 0x08}, 0, ri::Kind::kStateful, 0},
        {&zr::kFireFigureAction, "fire_figure_action", 0x4b0880, {0x8b, 0x0d, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x04}, 0, ri::Kind::kStateful, 6},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.kind == ri::Kind::kPure ? "pure" : "stateful", x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == ri::Conv::kCdecl &&
                  x.r->convention.args == x.args && x.r->impl.kind == x.kind && x.r->compare.mask == 0xffffffffu &&
                  x.r->branches.count == x.marks,
              line);
    }
    const auto region = [](const ri::Replaced &r, int k, DWORD a, DWORD size, DWORD stride, DWORD count) {
        return k < r.impl.writeCount && r.impl.writes[k].address == a && r.impl.writes[k].size == size &&
               r.impl.writes[k].stride == stride && r.impl.writes[k].count == count;
    };
    const ri::Replaced &ruin = zr::kClosestBurningRuin, &idle = zr::kClosestIdleSuperintendent,
                       &sentry = zr::kSentryPickPatrol, &house = zr::kClosestHouseWithRoom,
                       &homeless = zr::kPopulationAddHomeless, &ambient = zr::kAmbientCountsShift,
                       &fire = zr::kFireFigureAction;
    const bool regions =
        ruin.impl.writeCount == 4 && region(ruin, 0, kLitRuinDist, 4, 4, 1) && region(ruin, 1, kLitRuinCopy, 4, 4, 1) &&
        region(ruin, 2, kLitDistY, 8, 8, 1) && region(ruin, 3, kLitBuildings + 0x30, 2, kLitBuildingSize, kLitBuildingCount) &&
        idle.impl.writeCount == 1 && region(idle, 0, kLitDistY, 8, 8, 1) && sentry.impl.writeCount == 3 &&
        region(sentry, 0, kLitBuildings + 0x34, 1, kLitBuildingSize, kLitBuildingCount) &&
        region(sentry, 1, kLitTileY, 8, 8, 1) && region(sentry, 2, kLitTileOffset, 4, 4, 1) &&
        house.impl.writeCount == 1 && region(house, 0, kLitDistY, 8, 8, 1) && homeless.impl.writeCount == 3 &&
        region(homeless, 0, kLitHomeless, 4, 4, 1) && region(homeless, 1, kLitPopulation, 4, 4, 1) &&
        region(homeless, 2, kLitHighestPop, 4, 4, 1) && ambient.impl.writeCount == 2 &&
        region(ambient, 0, kLitLive, 4, 4, 1) && region(ambient, 1, kLitGone, 4, 4, 1) && fire.impl.writeCount == 2 &&
        region(fire, 0, kLitFigures + 0xc, 1, kLitFigureSize, kLitFigureCount) &&
        region(fire, 1, kLitFigures + 0xe, 1, kLitFigureSize, kLitFigureCount) &&
        zr::kPriestFindAnimal.impl.writeCount == 0 && zr::kPriestFindStorage.impl.writeCount == 0;
    Check(regions, "registrations: burning_ruin 0x91ec38, 0x91ec40, 0xf13958 + 8 and the buildings' +0x30; the idle "
                   "figure and the house 0xf13958 + 8; the sentry the buildings' +0x34, 0xf13940 + 8 and 0xda2418; the "
                   "homeless 0xfe9150, 0xfe6a7c, 0xfeb0ec; the ambient counters 0x666808, 0x666810; the action of kind "
                   "10 the figures' +0xc and +0xe; the priest's two nothing");
    const bool calls =
        sentry.calls.count == 1 && sentry.calls.list[0].kind == ri::CalleeKind::kTwice &&
        sentry.calls.list[0].site == &zr::kRoadTileNearSite && homeless.calls.count == 1 &&
        homeless.calls.list[0].kind == ri::CalleeKind::kTwice && homeless.calls.list[0].site == &zr::kPopulationAddSite &&
        zr::kPriestFindStorage.calls.count == 1 && zr::kPriestFindStorage.calls.list[0].kind == ri::CalleeKind::kOurs &&
        zr::kPriestFindStorage.calls.list[0].replaced == &zr::kBuildingStorageAmount && ruin.calls.count == 0 &&
        idle.calls.count == 0 && house.calls.count == 0 && ambient.calls.count == 0 && fire.calls.count == 0 &&
        zr::kPriestFindAnimal.calls.count == 0;
    Check(calls, "registrations: the callees (run twice: the tile search, the population update; replaced: "
                 "building_storage_amount); the six others call nothing");
    const BYTE nearBytes[8] = {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0xbe};
    const BYTE popBytes[8] = {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0d, 0x7c, 0x6a};
    Check(zr::kRoadTileNearSite.address == kLitNear && std::strcmp(zr::kRoadTileNearSite.name, "map_road_tile_near") == 0 &&
              std::memcmp(zr::kRoadTileNearSite.expect, nearBytes, 8) == 0 && zr::kPopulationAddSite.address == kLitAddPop &&
              std::strcmp(zr::kPopulationAddSite.name, "population_add") == 0 &&
              std::memcmp(zr::kPopulationAddSite.expect, popBytes, 8) == 0 && zr::kBuildingStorageAmount.address == kLitAmount,
          "sites: map_road_tile_near 0x4a3a20, population_add 0x567650; building_storage_amount 0x48afa0");
    Check(zr::kFigureRecByte0b == 0xb && zr::kFigureRecByte0c == 0xc && zr::kFigureRecTileX == 0x14 &&
              zr::kFigureRecTileY == 0x16 && zr::kFigureRecHome == 0x5a && zr::kFigureRecClaim == 0x138 &&
              zr::kFigureCurrent == kLitCurrent && zr::kBuildingWord1e == 0x1e && zr::kBuildingWord2e == 0x2e &&
              zr::kBuildingFigure30 == 0x30 && zr::kBuildingPatrolDir == 0x34 && zr::kBuildingByteCd == 0xcd &&
              zr::kStorageBuilding == 4 && zr::kDistanceX == kLitDistX && zr::kDistanceY == kLitDistY &&
              zr::kRuinDistance == kLitRuinDist && zr::kRuinCount == kLitRuinCount && zr::kRuinCountCopy == kLitRuinCopy &&
              zr::kRuinList == kLitRuinList && zr::kPriestGoodSkip == kLitGoodSkip && zr::kAmbientLive == kLitLive &&
              zr::kAmbientGone == kLitGone && zr::kCityHomeless == kLitHomeless &&
              zr::kCityPopulationHighest == kLitHighestPop,
          "constants: the implementation's addresses and fields are the disassembly's");

    RuinCases();
    IdleCases();
    SentryCases();
    AnimalCases();
    StorageCases();
    HouseCases();
    SmallCases();
    OutsideArrayCases();
    for (auto &t : g_marks) { // only the random ones count the marks
        t.clear();
    }
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int fi = 0; fi < kFns; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char text[400];
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks[fi], r.branches.count, &none).c_str());
        Check(none, text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
