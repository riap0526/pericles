// Offline test of games/zeus/reimpl/population_houses: people moving into houses (0x486ef0), the yearly mood change
// (0x566d40) and average (0x566e30) of the population, people leaving (0x567600), a worker bonus (0x48caf0), a mark
// (0x4e9750), workers full (0x4e9770), a building's walker (0x4f7030) and a value's tier (0x4f7770), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with
// fake callees (no game, no DLL). The test places its data at addresses it writes as literals, not the
// implementation's constants.
//
// The callees are recorded (which, their arguments and this, in order): house_model_value 0x433d80 and building_cost
// 0x433d50 (values by their arguments, with upper bits), the sanctuary test 0x4e9440 (a value the case sets, al 0 with
// upper bits too), population_add 0x567650, population_remove 0x567620 and 0x566930 as the original does them, the
// houses' taking 0x486ef0 (reached through the game's address, as a replaced callee is) and giving up 0x487020
// (answers by their arguments, and a word written at 0xfe9174 by the latter). Hand-written cases with the answer and
// the memory as literals; random states against a model written from the disassembly: the answer (all of eax), all
// the memory, the callees' calls, and every byte that changed one the registration declares. Every branch mark
// reached. This checks our code against our reading of the original; that it is the same as the original is shown by
// the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/population_houses.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/event_shared_helpers.h"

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
using s64 = std::int64_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitFigures = 0xdbd788, kLitFigureSize = 0x184;
constexpr DWORD kLitNoBonus = 0xef60b0, kLitMoodGod = 0xef6048, kLitBonusGod = 0xef607c;
constexpr DWORD kLitMoodA = 0xfe6a70, kLitMoodB = 0xfe6a6c, kLitPopulation = 0xfe6a7c, kLitTop = 0xfeb0ec;
constexpr DWORD kLitLeft = 0xfe9150, kLitAverage = 0xfe9158, kLitSum = 0xfe915c, kLitYears = 0xfe9168;
constexpr DWORD kLitPending = 0xfe916c, kLitTakeCursor = 0xfe9170, kLitRemoveCursor = 0xfe9174;
constexpr DWORD kLitGoodToGet = 0x91ea0c;
constexpr DWORD kLitValueFn = 0x433d80, kLitCostFn = 0x433d50, kLitSanctFn = 0x4e9440, kLitAddFn = 0x567650;
constexpr DWORD kLitRemoveFn = 0x567620, kLitTopFn = 0x566930, kLitTakeFn = 0x486ef0, kLitGiveUpFn = 0x487020;

// From 0x430000 to 0x1a20000: the callees' entries and every figure a word of +0x2a can name (up to 32767).
constexpr DWORD kLow = 0x430000, kHigh = 0x1a20000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;
char g_debug[200] = "";

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::printf("     in the call (function, arguments): %s\n", g_debug);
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
DWORD Bld(u32 n, DWORD field)
{
    return kLitBuildings + n * kLitBuildingSize + field;
}

std::mt19937 g_rng(20261218u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the callees

struct Call {
    char who;
    int a, b;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b;
    }
};
std::vector<Call> g_calls;
u32 g_salt = 0;
u32 g_sanctuary[2] = {0, 0}; // what 0x4e9440 answers for the mood's god and the bonus's

u32 Hash(u32 a, u32 b)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    return h ^ (h >> 12);
}

// house_model_value (level, column): a capacity 0 .. 120 mostly, now and then any value.
int __cdecl FakeValue(int level, int column)
{
    g_calls.push_back({'v', level, column});
    const u32 h = Hash(static_cast<u32>(level), static_cast<u32>(column));
    return h % 13u == 0 ? static_cast<int>(h) : static_cast<int>(h % 121u);
}
// building_cost (type, kind): a cost with upper bits.
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind});
    const u32 h = Hash(static_cast<u32>(type) + 77u, static_cast<u32>(kind));
    return h % 4u == 0 ? static_cast<int>(h % 300u) : static_cast<int>(h % 3u == 0 ? h : (h & 0xff00u) | (h % 200u));
}
int __thiscall FakeSanctuary(void *self)
{
    const DWORD at = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(self));
    g_calls.push_back({'s', static_cast<int>(at), 0});
    return static_cast<int>(at == kLitMoodGod ? g_sanctuary[0] : (at == kLitBonusGod ? g_sanctuary[1] : 0xdeadu));
}
int __cdecl FakeTop()
{
    g_calls.push_back({'h', 0, 0});
    const s32 p = Rd<s32>(kLitPopulation);
    if (p > Rd<s32>(kLitTop)) {
        Wr<s32>(kLitTop, p);
    }
    return p;
}
int __cdecl FakeAdd(int n)
{
    g_calls.push_back({'a', n, 0});
    const u32 v = Rd<u32>(kLitPopulation) + static_cast<u32>(n);
    Wr<u32>(kLitPopulation, static_cast<s32>(v) < 0 ? 0u : v);
    return FakeTop();
}
int __cdecl FakeRemove(int n)
{
    g_calls.push_back({'r', n, 0});
    const u32 v = Rd<u32>(kLitPopulation) - static_cast<u32>(n);
    Wr<u32>(kLitPopulation, static_cast<s32>(v) < 0 ? 0u : v);
    return FakeTop();
}
// 0x486ef0, reached through the game's address: what it is given; an answer by it (it writes its cursor).
int __cdecl FakeTake(int people, int flag)
{
    g_calls.push_back({'t', people, flag});
    Wr<s32>(kLitTakeCursor, people & 0x7ff);
    return static_cast<int>(Hash(static_cast<u32>(people), 1u) % 1000u);
}
// 0x487020: likewise, its cursor a word.
int __cdecl FakeGiveUp(int people, int flag)
{
    g_calls.push_back({'g', people, flag});
    Wr<u16>(kLitRemoveCursor, static_cast<u16>(people & 0x7ff));
    return static_cast<int>(Hash(static_cast<u32>(people), 2u) % 1000u);
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {0x91ea00, 0x91ea20},
    {kLitBuildings, kLitBuildings + 4000 * kLitBuildingSize},
    {0xeee000, 0xefe200}, // the no-bonus table at any signed type, and the god records
    {0xfe6a00, 0xfeb200},
};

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
        for (DWORD n = 0; n < w.count; ++n) {
            const DWORD lo = w.address + n * w.stride;
            if (a >= lo && a < lo + w.size) {
                return true;
            }
        }
    }
    return false;
}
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

enum Fn { kTake, kMood, kYear, kLeave, kBonus, kMark, kFull, kWalker, kTier, kFns };
const ri::Replaced *Reg(int f)
{
    switch (f) {
    case kTake: return &zr::kHousesTake;
    case kMood: return &zr::kPopulationMoodChange;
    case kYear: return &zr::kPopulationYearAverage;
    case kLeave: return &zr::kPopulationLeave;
    case kBonus: return &zr::kBuildingWorkerBonus;
    case kMark: return &zr::kBuildingMark16;
    case kFull: return &zr::kBuildingWorkersFull;
    case kWalker: return &zr::kBuildingWalkerValid;
    default: return &zr::kValueTier;
    }
}
const char *const kNames[kFns] = {"houses_take", "pop_mood_change", "pop_year_avg", "pop_leave", "worker_bonus",
                                  "bld_mark_16", "workers_full", "walker_valid", "value_tier"};

struct Args {
    int a, b;
    void *self;
};

int Ours(int f, const Args &x)
{
    switch (f) {
    case kTake: return zr::HousesTake(x.a, x.b);
    case kMood: return zr::PopulationMoodChange();
    case kYear: return zr::PopulationYearAverage();
    case kLeave: return zr::PopulationLeave(x.a);
    case kBonus: return zr::BuildingWorkerBonus(x.a);
    case kMark: return zr::BuildingMark16(x.a);
    case kFull: return zr::BuildingWorkersFull(x.a);
    case kWalker: return zr::BuildingWalkerValid(x.self, x.a);
    default: return zr::ValueTier(x.self, x.a);
    }
}

// --- the models, from the disassembly

int ModelTake(int people, int flag)
{
    s32 cursor = Rd<s32>(kLitTakeCursor);
    u32 left = static_cast<u32>(people), total = 0;
    for (int i = 1; i < 4000; ++i) {
        if (left == 0) {
            break;
        }
        if (++cursor >= 4000) {
            cursor = 1;
        }
        const u32 n = static_cast<u32>(cursor);
        if (Rd<u8>(Bld(n, 0)) != 1 || Rd<u8>(Bld(n, 5)) == 0 || Rd<s16>(Bld(n, 0x20)) <= 0 ||
            Rd<s16>(Bld(n, 0x1c)) <= 0) {
            continue;
        }
        const s32 type = Rd<s16>(Bld(n, 0x10));
        const bool elite = type >= 9 && type <= 14;
        if (((flag & 0xff) != 0) != elite) {
            continue;
        }
        Wr<s32>(kLitTakeCursor, cursor);
        const u32 capacity = static_cast<u32>(FakeValue(Rd<s16>(Bld(n, 0x12)), 0x11));
        const s16 had = Rd<s16>(Bld(n, 0x1c));
        const u32 room = capacity - static_cast<u32>(static_cast<s32>(had));
        const u32 put = static_cast<s32>(room) > static_cast<s32>(left) ? left : room;
        Wr<u16>(Bld(n, 0x1c), static_cast<u16>(static_cast<u16>(had) + put));
        total += put;
        left -= put;
        Wr<u16>(Bld(n, 0x1e), static_cast<u16>(capacity - Rd<u16>(Bld(n, 0x1c))));
    }
    return static_cast<int>(total);
}

// The quotient of a signed product, rounded toward 0 (what the magic numbers compute).
s32 Quotient(s32 v, s32 by)
{
    return static_cast<s32>(static_cast<s64>(v) / by);
}

int ModelMood()
{
    const s32 v = Rd<s32>(kLitMoodA);
    s32 level;
    if (v > 90) level = 6;
    else if (v > 80) level = 4;
    else if (v > 70) level = 3;
    else if (v > 60) level = 2;
    else if (v > 50) level = 1;
    else if (v > 40) level = 0;
    else if (Rd<s32>(kLitMoodB) > 30) level = -1;
    else if (v > 20) level = -2;
    else if (v > 10) level = -3;
    else if (v > 0) level = -5;
    else level = 0;
    const u32 s = static_cast<u32>(FakeSanctuary(reinterpret_cast<void *>(static_cast<std::uintptr_t>(kLitMoodGod))));
    if ((s & 0xff) != 0) {
        level += 3;
    }
    const s32 product = static_cast<s32>(Rd<u32>(kLitPopulation) * static_cast<u32>(level));
    if (level > 0) {
        return FakeAdd(FakeTake(Quotient(product, 100), 0));
    }
    if (level < 0) {
        return FakeRemove(FakeGiveUp(Quotient(product, -100), 0));
    }
    return static_cast<int>(s);
}

int ModelYear()
{
    const u32 sum = Rd<u32>(kLitSum) + Rd<u32>(kLitPopulation);
    const s32 years = Rd<s32>(kLitYears) + 1;
    Wr<u32>(kLitSum, sum);
    Wr<s32>(kLitAverage, static_cast<s32>(static_cast<s64>(static_cast<s32>(sum)) / years));
    Wr<s32>(kLitPending, 0);
    Wr<s32>(kLitYears, years);
    return FakeTop();
}

int ModelBonus(int b)
{
    const s32 type = Rd<s16>(Bld(static_cast<u32>(b), 0x10));
    if (Rd<u8>(kLitNoBonus + static_cast<u32>(type)) != 0) {
        return 0;
    }
    const u32 s = static_cast<u32>(FakeSanctuary(reinterpret_cast<void *>(static_cast<std::uintptr_t>(kLitBonusGod))));
    return (s & 0xff) != 0 ? 2 : 1;
}

int ModelFull(int b)
{
    const u32 n = static_cast<u32>(b);
    if (Rd<u8>(Bld(n, 0xda)) != 0) {
        return Rd<s16>(Bld(n, 0x40)) >= 0 ? 1 : 0;
    }
    const u32 cost = static_cast<u32>(FakeCost(Rd<s16>(Bld(n, 0x10)), 5));
    return static_cast<int>((cost & 0xffffff00u) | (Rd<s16>(Bld(n, 0x40)) >= static_cast<s32>(cost) ? 1u : 0u));
}

int ModelWalker(int b)
{
    const u32 n = static_cast<u32>(b);
    u32 eax = n * 7u;
    if (Rd<s16>(Bld(n, 0x3c)) < 100) {
        return static_cast<int>(eax & 0xffffff00u);
    }
    const u16 w = Rd<u16>(Bld(n, 0x2a));
    eax = (eax & 0xffff0000u) | w;
    if (static_cast<s16>(w) <= 0) {
        return static_cast<int>((eax & 0xffffff00u) | 1u);
    }
    const s32 fig = static_cast<s16>(w);
    eax = static_cast<u32>(fig) * kLitFigureSize;
    const DWORD f = kLitFigures + eax;
    bool keep = false;
    if (Rd<u8>(f + 0xe) != 0) {
        const u8 kind = Rd<u8>(f + 0xa);
        if (kind == 4 || kind == 0) {
            eax = static_cast<u32>(static_cast<s32>(Rd<s16>(f + 0x5a)));
            keep = eax == n;
        }
    }
    if (keep) {
        return static_cast<int>(eax & 0xffffff00u);
    }
    Wr<u16>(Bld(n, 0x2a), 0);
    return static_cast<int>((eax & 0xffffff00u) | 1u);
}

int Model(int f, const Args &x)
{
    switch (f) {
    case kTake: return ModelTake(x.a, x.b);
    case kMood: return ModelMood();
    case kYear: return ModelYear();
    case kLeave:
        Wr<u32>(kLitLeft, Rd<u32>(kLitLeft) + static_cast<u32>(x.a));
        return FakeRemove(x.a);
    case kBonus: return ModelBonus(x.a);
    case kMark: Wr<u8>(Bld(static_cast<u32>(x.a), 0x32), 0x16); return static_cast<int>(static_cast<u32>(x.a) * 35u);
    case kFull: return ModelFull(x.a);
    case kWalker: return ModelWalker(x.a);
    default: return x.a >= 100 ? 2 : (x.a >= 50 ? 1 : 0);
    }
}

// --- one call against the model

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

int RunOurs(int f, const Args &x, bool count)
{
    const ri::Replaced &reg = *Reg(f);
    ri::BranchProbe probe(reg.branches.count);
    const int r = Ours(f, x);
    if (count) {
        std::vector<long> &t = g_marks[f];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
    }
    g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    return r;
}

bool Against(int f, const Args &x)
{
    std::snprintf(g_debug, sizeof g_debug, "%d (%d, %d)", f, x.a, x.b);
    const std::vector<u8> before = Save();
    g_calls.clear();
    const int want = Model(f, x);
    const std::vector<u8> wantMemory = Save();
    const std::vector<Call> wantCalls = g_calls;
    Load(before);
    g_calls.clear();
    const int got = RunOurs(f, x, true);
    const std::vector<u8> gotMemory = Save();
    const DWORD differs = Differs(wantMemory, gotMemory, nullptr);
    const DWORD undeclared = Differs(before, gotMemory, Reg(f));
    const bool ok = got == want && differs == 0 && undeclared == 0 && g_calls == wantCalls;
    ++g_compared;
    if (!ok) {
        ++g_wrong;
        if (g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d): ours 0x%x, model 0x%x; memory differs at 0x%lx; undeclared 0x%lx; calls "
                        "%zu / %zu%s\n",
                        kNames[f], x.a, x.b, static_cast<unsigned>(got), static_cast<unsigned>(want),
                        static_cast<unsigned long>(differs), static_cast<unsigned long>(undeclared), g_calls.size(),
                        wantCalls.size(), g_calls == wantCalls ? "" : " (not the same)");
        }
    }
    Load(before);
    return ok;
}

// --- the states

u32 RandomSanctuary()
{
    // al 0 or not, each with upper bits now and then (the original tests al only).
    const u32 high = Rnd(0, 2) ? 0u : (static_cast<u32>(g_rng()) & 0xffffff00u);
    return high | static_cast<u32>(Pick({0, 0, 1, 1, Rnd(2, 255)}));
}

void RandomState()
{
    const int houses = Rnd(0, 3) == 0 ? Rnd(0, 20) : Rnd(20, 100); // in a hundred: how many records are houses in use
    for (u32 i = 0; i < 4000; ++i) {
        const bool house = Rnd(0, 99) < houses;
        Wr<u8>(Bld(i, 0), static_cast<u8>(house ? 1 : Pick({0, 1, 2, 3})));
        Wr<u8>(Bld(i, 5), static_cast<u8>(house ? Pick({1, 2, 3, 4}) : Pick({0, 0, 2})));
        Wr<s16>(Bld(i, 0x10), static_cast<s16>(Pick({Rnd(0, 20), Rnd(0, 20), Rnd(8, 15), Rnd(-32768, 32767), Rnd(0, 220)})));
        Wr<s16>(Bld(i, 0x12), static_cast<s16>(Rnd(0, 6) ? Rnd(0, 20) : Rnd(-30, 30)));
        Wr<s16>(Bld(i, 0x1c), static_cast<s16>(Pick({Rnd(1, 60), Rnd(1, 120), 0, Rnd(-5, 0), Rnd(-32768, 32767)})));
        Wr<u16>(Bld(i, 0x1e), static_cast<u16>(g_rng()));
        Wr<s16>(Bld(i, 0x20), static_cast<s16>(Pick({Rnd(1, 30), Rnd(1, 30), 0, Rnd(-3, 0)})));
        Wr<s16>(Bld(i, 0x2a), static_cast<s16>(Pick({Rnd(1, 1999), Rnd(1, 1999), 0, Rnd(-5, -1), Rnd(1, 32767)})));
        Wr<u8>(Bld(i, 0x32), static_cast<u8>(g_rng()));
        Wr<s16>(Bld(i, 0x3c), static_cast<s16>(Pick({Rnd(95, 105), Rnd(0, 200), Rnd(-32768, 32767)})));
        Wr<s16>(Bld(i, 0x40), static_cast<s16>(Pick({Rnd(-3, 3), Rnd(0, 300), Rnd(-32768, 32767)})));
        Wr<u8>(Bld(i, 0xda), static_cast<u8>(Rnd(0, 2) ? 0 : Rnd(1, 255)));
    }
    for (u32 t = 0xeee000; t < 0xefe200; ++t) {
        Wr<u8>(t, static_cast<u8>(Rnd(0, 2) ? 0 : Rnd(1, 255)));
    }
    // Figures 1 .. 1999 (and a few further ones the words can name): in use or not, kinds 0, 4 or others, their
    // building near.
    for (u32 k = 0; k < 6000; ++k) {
        const u32 fig = k < 2000 ? k : static_cast<u32>(Rnd(1, 32767));
        const DWORD f = kLitFigures + fig * kLitFigureSize;
        Wr<u8>(f + 0xe, static_cast<u8>(Rnd(0, 3) ? 1 : 0));
        Wr<u8>(f + 0xa, static_cast<u8>(Pick({0, 4, 4, Rnd(0, 255)})));
        Wr<s16>(f + 0x5a, static_cast<s16>(Rnd(0, 3999)));
    }
    Wr<s32>(kLitMoodA, Pick({Rnd(-5, 100), Rnd(-5, 100), 90, 91, 80, 81, 70, 71, 60, 61, 50, 51, 40, 41, 20, 21, 10, 11,
                             0, 1, static_cast<int>(g_rng())}));
    Wr<s32>(kLitMoodB, Pick({Rnd(0, 60), 30, 31, static_cast<int>(g_rng())}));
    Wr<s32>(kLitPopulation, Pick({Rnd(0, 20000), Rnd(0, 300), 0, Rnd(-5, -1), static_cast<int>(g_rng())}));
    Wr<s32>(kLitTop, Pick({Rnd(0, 20000), static_cast<int>(g_rng())}));
    Wr<u32>(kLitLeft, static_cast<u32>(g_rng()));
    Wr<u32>(kLitSum, Rnd(0, 3) ? static_cast<u32>(Rnd(0, 3000000)) : static_cast<u32>(g_rng()));
    s32 years = Pick({Rnd(0, 200), 0, Rnd(-200, -3), static_cast<int>(g_rng())});
    if (years == -1 || years == -2) {
        years = 5; // the divisor 0 and 0x80000000 / -1 fault in both (not compared here)
    }
    Wr<s32>(kLitYears, years);
    Wr<u32>(kLitAverage, static_cast<u32>(g_rng()));
    Wr<u32>(kLitPending, static_cast<u32>(g_rng()));
    Wr<s32>(kLitTakeCursor, Pick({Rnd(-1, 3999), Rnd(3990, 4005), -1, 0, 3999}));
    Wr<u16>(kLitRemoveCursor, static_cast<u16>(Rnd(0, 3999)));
    g_sanctuary[0] = RandomSanctuary();
    g_sanctuary[1] = RandomSanctuary();
}

void *RandomThis()
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(Pick({0x5e3d70, 0x4321, static_cast<int>(g_rng())})));
}

void RandomCases()
{
    for (int e = 0; e < 12; ++e) {
        RandomState();
        g_salt = static_cast<u32>(e);
        for (int i = 0; i < 60; ++i) {
            const int people = Pick({0, Rnd(1, 50), Rnd(1, 3000), Rnd(-50, -1), Rnd(100000, 2000000)});
            const int flag = Pick({0, 0, 0, 1, Rnd(1, 255), 0x100, static_cast<int>(g_rng())});
            Against(kTake, Args{people, flag, nullptr});
            if (i == 0) { // more people than room: the walk ends at its count
                Against(kTake, Args{0x7fffffff, Rnd(0, 1), nullptr});
            }
            if (i % 4 == 0) {
                Wr<s32>(kLitMoodA, Pick({Rnd(-5, 100), 90, 91, 80, 81, 70, 71, 60, 61, 50, 51, 40, 41, 20, 21, 10, 11, 0,
                                         1, static_cast<int>(g_rng())}));
                Wr<s32>(kLitMoodB, Pick({Rnd(0, 60), 30, 31}));
                g_sanctuary[0] = RandomSanctuary();
            }
            Against(kMood, Args{0, 0, nullptr});
            Against(kYear, Args{0, 0, nullptr});
            Against(kLeave, Args{Pick({Rnd(0, 100), Rnd(-100, 100), static_cast<int>(g_rng())}), 0, nullptr});
            const int b = Rnd(0, 3999);
            Against(kBonus, Args{b, 0, nullptr});
            Against(kMark, Args{b, 0, nullptr});
            Against(kFull, Args{Rnd(0, 3999), 0, nullptr});
            const int w = Rnd(0, 3999);
            const s16 fig = Rd<s16>(Bld(static_cast<u32>(w), 0x2a));
            if (fig > 0 && Rnd(0, 1)) { // its figure names it back
                Wr<s16>(kLitFigures + static_cast<u32>(fig) * kLitFigureSize + 0x5a, static_cast<s16>(w));
            }
            Against(kWalker, Args{w, 0, RandomThis()});
            Against(kTier, Args{Pick({Rnd(-10, 300), 49, 50, 74, 75, 99, 100, 0x7fffffff, static_cast<int>(0x80000000u),
                                      static_cast<int>(g_rng())}),
                                0, RandomThis()});
        }
    }
}

// --- hand-written cases

std::vector<u8> g_clean;

void House(u32 n, s16 type, s16 level, s16 people)
{
    Wr<u8>(Bld(n, 0), 1);
    Wr<u8>(Bld(n, 5), 2);
    Wr<s16>(Bld(n, 0x10), type);
    Wr<s16>(Bld(n, 0x12), level);
    Wr<s16>(Bld(n, 0x1c), people);
    Wr<s16>(Bld(n, 0x20), 3);
}

void HandCases()
{
    // Houses 10 (type 2) and 12 (type 10, elite), cursor 9. Capacities are FakeValue's: set the salt so they are known.
    Load(g_clean);
    int cap10 = 0, cap12 = 0;
    for (g_salt = 0;; ++g_salt) { // capacities 10 .. 120 for the levels used
        cap10 = FakeValue(3, 0x11);
        cap12 = FakeValue(4, 0x11);
        if (cap10 >= 10 && cap10 <= 120 && cap12 >= 10 && cap12 <= 120) {
            break;
        }
    }
    House(10, 2, 3, 5);
    House(12, 10, 4, 7);
    Wr<s32>(kLitTakeCursor, 9);
    g_calls.clear();
    int r = zr::HousesTake(1000, 0);
    Check(r == cap10 - 5 && Rd<s16>(Bld(10, 0x1c)) == static_cast<s16>(cap10) && Rd<u16>(Bld(10, 0x1e)) == 0 &&
              Rd<s16>(Bld(12, 0x1c)) == 7 && Rd<s32>(kLitTakeCursor) == 10 && g_calls.size() == 1,
          "houses_take: flag 0 fills the plain house only (the elite one passed over), cursor at it");
    g_calls.clear();
    Wr<s32>(kLitTakeCursor, 0);
    r = zr::HousesTake(1, 0x100);
    Check(r == 0 && g_calls.size() == 1 && Rd<s32>(kLitTakeCursor) == 10 && Rd<s16>(Bld(10, 0x1c)) == cap10,
          "houses_take: a flag of 0x100 is 0 (its low byte): the full plain house takes none, the cursor written");
    r = zr::HousesTake(2, 1);
    Check(r == 2 && Rd<s16>(Bld(12, 0x1c)) == 9 && Rd<u16>(Bld(12, 0x1e)) == static_cast<u16>(cap12 - 9) &&
              Rd<s32>(kLitTakeCursor) == 12,
          "houses_take: a flag not 0 takes the elite house; the people left 0 ends the walk");
    // Cursor 3999: the next is 4000, back to 1.
    Load(g_clean);
    House(1, 2, 3, 1);
    Wr<s32>(kLitTakeCursor, 3999);
    r = zr::HousesTake(1, 0);
    Check(r == 1 && Rd<s32>(kLitTakeCursor) == 1, "houses_take: the cursor at 3999 goes round to 1");

    // The mood: value 55 (level 1), no sanctuary: population 1234 * 1 / 100 = 12 move in.
    Load(g_clean);
    Wr<s32>(kLitMoodA, 55);
    Wr<s32>(kLitPopulation, 1234);
    g_sanctuary[0] = 0x1200u;
    g_calls.clear();
    r = zr::PopulationMoodChange();
    Check(g_calls.size() >= 3 && g_calls[0].who == 's' && g_calls[0].a == static_cast<int>(kLitMoodGod) &&
              g_calls[1] == Call{'t', 12, 0} && g_calls[2].who == 'a',
          "pop_mood_change: level 1, al 0 with upper bits: 12 of 1234 move in (0x486ef0, population_add)");
    // Level -3 + 3 = 0: eax the sanctuary test's whole.
    Wr<s32>(kLitMoodA, 15);
    Wr<s32>(kLitMoodB, 0);
    g_sanctuary[0] = 0xabcd0001u;
    g_calls.clear();
    r = zr::PopulationMoodChange();
    Check(static_cast<u32>(r) == 0xabcd0001u && g_calls.size() == 1,
          "pop_mood_change: level -3 with the sanctuary is 0: nothing moves, eax the sanctuary test's");
    // Level -5: 1234 * -5 / -100 = 61 move out.
    Wr<s32>(kLitMoodA, 3);
    Wr<s32>(kLitPopulation, 1234);
    g_sanctuary[0] = 0;
    g_calls.clear();
    zr::PopulationMoodChange();
    Check(g_calls.size() >= 3 && g_calls[1] == Call{'g', 61, 0} && g_calls[2].who == 'r',
          "pop_mood_change: level -5: 61 of 1234 move out (0x487020, population_remove)");

    // The year: sum 900 + population 100, years 4 -> 5, average 200.
    Load(g_clean);
    Wr<s32>(kLitSum, 900);
    Wr<s32>(kLitPopulation, 100);
    Wr<s32>(kLitYears, 4);
    Wr<s32>(kLitPending, 7);
    Wr<s32>(kLitTop, 50);
    r = zr::PopulationYearAverage();
    Check(r == 100 && Rd<s32>(kLitSum) == 1000 && Rd<s32>(kLitYears) == 5 && Rd<s32>(kLitAverage) == 200 &&
              Rd<s32>(kLitPending) == 0 && Rd<s32>(kLitTop) == 100,
          "pop_year_avg: sum 1000 over 5 years: 200; the flag cleared; the highest population 100");

    // Leaving: 3 more left, population 10 - 3.
    Load(g_clean);
    Wr<s32>(kLitLeft, 4);
    Wr<s32>(kLitPopulation, 10);
    r = zr::PopulationLeave(3);
    Check(r == 7 && Rd<s32>(kLitLeft) == 7 && Rd<s32>(kLitPopulation) == 7, "pop_leave: 3 leave: 7 left, 7 people");

    // The bonus.
    Load(g_clean);
    Wr<s16>(Bld(5, 0x10), 0x30);
    Wr<u8>(kLitNoBonus + 0x30, 1);
    Check(zr::BuildingWorkerBonus(5) == 0, "worker_bonus: a type with its byte set: 0");
    Wr<u8>(kLitNoBonus + 0x30, 0);
    g_sanctuary[1] = 0x500u;
    Check(zr::BuildingWorkerBonus(5) == 1, "worker_bonus: no sanctuary (al 0, upper bits set): 1");
    g_sanctuary[1] = 1u;
    Check(zr::BuildingWorkerBonus(5) == 2, "worker_bonus: the sanctuary: 2");

    // The mark.
    r = zr::BuildingMark16(7);
    Check(r == 245 && Rd<u8>(Bld(7, 0x32)) == 0x16, "bld_mark_16: +0x32 = 0x16, eax 7 * 35");

    // Workers full.
    Load(g_clean);
    Wr<u8>(Bld(8, 0xda), 1);
    Wr<s16>(Bld(8, 0x40), -1);
    Check(zr::BuildingWorkersFull(8) == 0, "workers_full: being built, workers -1: 0");
    Wr<u8>(Bld(8, 0xda), 0);
    Wr<s16>(Bld(8, 0x10), 0x21);
    g_salt = 3;
    const u32 cost = static_cast<u32>(FakeCost(0x21, 5));
    Wr<s16>(Bld(8, 0x40), static_cast<s16>(static_cast<s32>(cost) < 32767 ? static_cast<s32>(cost) : 0));
    r = zr::BuildingWorkersFull(8);
    Check((static_cast<u32>(r) & 0xffffff00u) == (cost & 0xffffff00u), "workers_full: the rest of eax is the cost's");

    // The walker.
    Load(g_clean);
    Wr<s16>(Bld(9, 0x3c), 99);
    Check(static_cast<u32>(zr::BuildingWalkerValid(nullptr, 9)) == ((9u * 7u) & 0xffffff00u),
          "walker_valid: +0x3c 99: al 0");
    Wr<s16>(Bld(300, 0x3c), 100);
    Wr<s16>(Bld(300, 0x2a), static_cast<s16>(-0x1234));
    Check(static_cast<u32>(zr::BuildingWalkerValid(nullptr, 300)) ==
              (((300u * 7u) & 0xffff0000u) | (static_cast<u16>(-0x1234) & 0xff00u) | 1u),
          "walker_valid: no figure (a word below 0): al 1, the word's high byte in ah");
    Wr<s16>(Bld(300, 0x2a), 1500);
    const DWORD f = kLitFigures + 1500 * kLitFigureSize;
    Wr<u8>(f + 0xe, 1);
    Wr<u8>(f + 0xa, 4);
    Wr<s16>(f + 0x5a, 300);
    Check(static_cast<u32>(zr::BuildingWalkerValid(nullptr, 300)) == (300u & 0xffffff00u) &&
              Rd<s16>(Bld(300, 0x2a)) == 1500,
          "walker_valid: its own figure: al 0, the word kept");
    Wr<u8>(f + 0xa, 7);
    Check(static_cast<u32>(zr::BuildingWalkerValid(nullptr, 300)) == ((1500u * 0x184u & 0xffffff00u) | 1u) &&
              Rd<s16>(Bld(300, 0x2a)) == 0,
          "walker_valid: a figure of another kind: al 1, the word cleared");

    // The tier.
    Check(zr::ValueTier(nullptr, 100) == 2 && zr::ValueTier(nullptr, 99) == 1 && zr::ValueTier(nullptr, 75) == 1 &&
              zr::ValueTier(nullptr, 74) == 1 && zr::ValueTier(nullptr, 50) == 1 && zr::ValueTier(nullptr, 49) == 0 &&
              zr::ValueTier(nullptr, static_cast<int>(0x80000000u)) == 0,
          "value_tier: 100 -> 2, 50 .. 99 -> 1, below -> 0");
}

std::string Unreached(const std::vector<long> &t, int n)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (static_cast<std::size_t>(k) >= t.size() || t[static_cast<std::size_t>(k)] == 0) {
            s += " " + std::to_string(k);
        }
    }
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
    WriteJump(kLitValueFn, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(kLitCostFn, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitSanctFn, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(kLitAddFn, reinterpret_cast<const void *>(&FakeAdd));
    WriteJump(kLitRemoveFn, reinterpret_cast<const void *>(&FakeRemove));
    WriteJump(kLitTopFn, reinterpret_cast<const void *>(&FakeTop));
    WriteJump(kLitTakeFn, reinterpret_cast<const void *>(&FakeTake));
    WriteJump(kLitGiveUpFn, reinterpret_cast<const void *>(&FakeGiveUp));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    g_clean = Save();

    // The registrations, as the disassembly gives them.
    struct R {
        int f;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args;
        ri::Kind kind;
        int marks;
    };
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::Kind S = ri::Kind::kStateful, P = ri::Kind::kPure;
    const R regs[] = {
        {kTake, 0x486ef0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x2d, 0x70}, C, 2, S, 26},
        {kMood, 0x566d40, {0xa1, 0x70, 0x6a, 0xfe, 0x00, 0x56, 0x33, 0xf6}, C, 0, S, 26},
        {kYear, 0x566e30, {0xa1, 0x5c, 0x91, 0xfe, 0x00, 0x8b, 0x0d, 0x7c}, C, 0, S, 0},
        {kLeave, 0x567600, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x50, 0x91}, C, 1, S, 0},
        {kBonus, 0x48caf0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, C, 1, S, 2},
        {kMark, 0x4e9750, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, C, 1, S, 0},
        {kFull, 0x4e9770, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xcd}, C, 1, S, 2},
        {kWalker, 0x4f7030, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8d, 0x04, 0xf5}, T, 1, S, 12},
        {kTier, 0x4f7770, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x64, 0x7c}, T, 1, P, 6},
    };
    for (const R &x : regs) {
        const ri::Replaced &r = *Reg(x.f);
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %d arguments, the whole eax, %d marks", kNames[x.f],
                      static_cast<unsigned long>(x.address), x.args, x.marks);
        Check(std::strcmp(r.name, kNames[x.f]) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == 0xffffffffu && r.branches.count == x.marks,
              line);
    }
    const auto has = [](const ri::Replaced &r, DWORD a, DWORD size, DWORD stride, DWORD count) {
        for (int k = 0; k < r.impl.writeCount; ++k) {
            const ri::Region &w = r.impl.writes[k];
            if (w.address == a && w.size == size && (count <= 1 ? w.count <= 1 : w.stride == stride && w.count == count)) {
                return true;
            }
        }
        return false;
    };
    const DWORD houses = kLitBuildings + 0x1c;
    Check(zr::kHousesTake.impl.writeCount == 2 && has(zr::kHousesTake, houses, 4, kLitBuildingSize, 4000) &&
              has(zr::kHousesTake, kLitTakeCursor, 4, 0, 1),
          "houses_take declares every house's +0x1c .. +0x1f and its cursor");
    Check(zr::kPopulationMoodChange.impl.writeCount == 4 &&
              has(zr::kPopulationMoodChange, houses, 4, kLitBuildingSize, 4000) &&
              has(zr::kPopulationMoodChange, kLitPopulation, 4, 0, 1) &&
              has(zr::kPopulationMoodChange, kLitTakeCursor, 6, 0, 1) && has(zr::kPopulationMoodChange, kLitTop, 4, 0, 1),
          "pop_mood_change declares the houses, both cursors, the population and the highest one");
    Check(zr::kPopulationYearAverage.impl.writeCount == 3 && has(zr::kPopulationYearAverage, kLitAverage, 8, 0, 1) &&
              has(zr::kPopulationYearAverage, kLitYears, 8, 0, 1) && has(zr::kPopulationYearAverage, kLitTop, 4, 0, 1),
          "pop_year_avg declares 0xfe9158 .. 0xfe915f, 0xfe9168 .. 0xfe916f and the highest population");
    Check(zr::kPopulationLeave.impl.writeCount == 3 && has(zr::kPopulationLeave, kLitLeft, 4, 0, 1) &&
              has(zr::kPopulationLeave, kLitPopulation, 4, 0, 1) && has(zr::kPopulationLeave, kLitTop, 4, 0, 1),
          "pop_leave declares the people who left, the population and the highest one");
    Check(zr::kBuildingWorkerBonus.impl.writeCount == 1 && has(zr::kBuildingWorkerBonus, kLitGoodToGet, 4, 0, 1) &&
              zr::kBuildingWorkersFull.impl.writeCount == 1 && has(zr::kBuildingWorkersFull, kLitGoodToGet, 4, 0, 1),
          "worker_bonus and workers_full declare only the dword at 0x91ea0c");
    Check(zr::kBuildingMark16.impl.writeCount == 1 && has(zr::kBuildingMark16, kLitBuildings + 0x32, 1, kLitBuildingSize, 4000) &&
              zr::kBuildingWalkerValid.impl.writeCount == 1 &&
              has(zr::kBuildingWalkerValid, kLitBuildings + 0x2a, 2, kLitBuildingSize, 4000),
          "bld_mark_16 declares every +0x32, walker_valid every +0x2a");
    const auto callee = [](const ri::Replaced &r, int k, ri::CalleeKind kind, DWORD address) {
        if (k >= r.calls.count || r.calls.list[k].kind != kind) {
            return false;
        }
        const ri::Callee &c = r.calls.list[k];
        return kind == ri::CalleeKind::kTwice ? c.site && c.site->address == address
                                              : c.replaced && c.replaced->address == address;
    };
    const ri::CalleeKind tw = ri::CalleeKind::kTwice, ou = ri::CalleeKind::kOurs;
    Check(zr::kHousesTake.calls.count == 1 && callee(zr::kHousesTake, 0, tw, kLitValueFn) &&
              zr::kPopulationMoodChange.calls.count == 5 && callee(zr::kPopulationMoodChange, 0, tw, kLitSanctFn) &&
              callee(zr::kPopulationMoodChange, 1, ou, kLitTakeFn) && callee(zr::kPopulationMoodChange, 2, tw, kLitAddFn) &&
              callee(zr::kPopulationMoodChange, 3, tw, kLitGiveUpFn) &&
              callee(zr::kPopulationMoodChange, 4, ou, kLitRemoveFn) && zr::kPopulationYearAverage.calls.count == 1 &&
              callee(zr::kPopulationYearAverage, 0, tw, kLitTopFn) && zr::kPopulationLeave.calls.count == 1 &&
              callee(zr::kPopulationLeave, 0, ou, kLitRemoveFn) && zr::kBuildingWorkerBonus.calls.count == 1 &&
              callee(zr::kBuildingWorkerBonus, 0, tw, kLitSanctFn) && zr::kBuildingWorkersFull.calls.count == 1 &&
              callee(zr::kBuildingWorkersFull, 0, tw, kLitCostFn) && zr::kBuildingMark16.calls.count == 0 &&
              zr::kBuildingWalkerValid.calls.count == 0 && zr::kValueTier.calls.count == 0,
          "registrations: the callees (run twice: 0x433d80, 0x4e9440, 0x567650, 0x487020, 0x566930, 0x433d50; ours: "
          "0x486ef0, 0x567620)");
    const BYTE giveUp[8] = {0x51, 0x53, 0x55, 0x0f, 0xbf, 0x2d, 0x74, 0x91};
    Check(zr::kHousesRemoveSite.address == kLitGiveUpFn &&
              std::strcmp(zr::kHousesRemoveSite.name, "houses_remove_people") == 0 &&
              std::memcmp(zr::kHousesRemoveSite.expect, giveUp, 8) == 0,
          "site: houses_remove_people 0x487020");

    HandCases();
    for (auto &t : g_marks) { // only the random ones count the marks
        t.clear();
    }
    Load(g_clean);
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced *r = Reg(f);
        char text[400];
        const std::string unreached = Unreached(g_marks[f], r->branches.count);
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r->name,
                      r->branches.count, unreached.c_str());
        Check(unreached == " none", text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
