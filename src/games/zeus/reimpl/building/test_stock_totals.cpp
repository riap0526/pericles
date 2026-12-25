// Offline test of games/zeus/reimpl/building/stock_totals: the storage buildings' ledgers (0x488c30) and the city's
// food (0x48b0d0), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range
// (core::site::g_imageShift) with fake callees (no game, no DLL). The test places its data at addresses it writes as
// literals, not the implementation's constants.
//
// The callees are recorded: which, their arguments, in order, and what the memory the functions write looks like when
// each is called. Hand-written cases with the answers as literals (which stock of a house belongs to which food is seen
// by the branch marks alone: the original only skips adding 0 by it); random states against a second model: the answer
// (all of eax), all the memory, the callees' calls, and that every byte that changed is one the registration declares.
// The chains of spaces have records not in use, buildings of other types and other storage buildings in them; none
// comes back on itself (the original never ends there). Every random state runs a second time with the building table
// at another place, its old place filled with rubbish; one case reads a storage record that lies in that old place.
// Every branch mark reached. This checks our code against our reading of the original; that it is the same as the
// original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/stock_totals.h"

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
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingsEnd = kLitBuildings + 4000 * 0x118;
constexpr DWORD kLitRecords = 0x9214f8, kLitRecordSize = 0x10c;
constexpr DWORD kLitRecordCount = 0x91ebf0, kLitHighest = 0x91ebf8, kLitFreeFood = 0x902c0c;
constexpr DWORD kLitOther = 0xfe9844, kLitStore = 0xfeb2ac, kLitGranary = 0xfeb33c;
constexpr DWORD kLitFood = 0xfeb08c, kLitFoodFirst = 0xfeb088, kLitSum = 0xfe93c4, kLitMonths = 0xfe9570;
constexpr DWORD kLitEaters = 0xfeaffc, kLitRoadY = 0xf13940, kLitRoadX = 0xf13944;
constexpr DWORD kLitStockFn = 0x488a80, kLitMainFn = 0x49b920, kLitRoadFn = 0x4a3b40, kLitRoad4Fn = 0x4a3fb0;
constexpr DWORD kLitPercentFn = 0x519520;

// From 0x420000 (below the lowest callee) to 0x1300000 (above the moved table).
constexpr DWORD kLow = 0x420000, kHigh = 0x1300000, kSize = kHigh - kLow;
constexpr DWORD kMove = 0x800000; // how far the tables go in the moved runs
u8 *g_memory = nullptr;
DWORD g_tables = 0; // kMove while the tables lie at the other place
char g_debug[100] = "";

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range (%s)\n",
                    static_cast<unsigned long>(address), g_debug);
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
DWORD Bld(s32 n, DWORD field)
{
    return kLitBuildings + g_tables + static_cast<u32>(n) * kLitBuildingSize + field;
}

std::mt19937 g_rng(20270104u);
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
    const DWORD rel = reinterpret_cast<DWORD>(to) - (reinterpret_cast<DWORD>(p) + 5);
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the callees

struct Call {
    char who;
    int a, b, c;
    u32 memory; // what the functions write, as it stood then
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && c == o.c && memory == o.memory;
    }
};
std::vector<Call> g_calls;
u32 g_salt = 0;
s32 g_eaters = 0; // what 0x519520 answers

u32 WrittenNow()
{
    u32 h = 17;
    for (int n = 0; n < 130; ++n) {
        h = h * 31u + Rd<u32>(Bld(n, 0x44));
        h = h * 31u + Rd<u32>(Bld(n, 0x54));
    }
    for (DWORD g = 0; g < 36; ++g) {
        h = h * 31u + Rd<u32>(kLitOther + g * 4);
        h = h * 31u + Rd<u32>(kLitStore + g * 4);
        h = h * 31u + Rd<u32>(kLitGranary + g * 4);
    }
    for (DWORD g = 0; g < 9; ++g) {
        h = h * 31u + Rd<u32>(kLitFoodFirst + g * 4);
    }
    for (DWORD a : {kLitSum, kLitMonths, kLitEaters}) {
        h = h * 31u + Rd<u32>(a);
    }
    return h;
}
void Record(char who, int a, int b, int c)
{
    g_calls.push_back({who, a, b, c, WrittenNow()});
}
int __cdecl FakeMain(int building) // the +0x38 chain
{
    Record('m', building, 0, 0);
    for (int step = 0; step < 500; ++step) {
        const s16 previous = Rd<s16>(Bld(building, 0x38));
        if (previous <= 0) {
            return building;
        }
        building = previous;
    }
    return 0;
}
int RoadOf(int x, int y, int size)
{
    u32 h = static_cast<u32>(x) * 0x9e3779b1u ^ static_cast<u32>(y) * 0x85ebca6bu ^
            static_cast<u32>(size) * 0x27d4eb2fu ^ g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    const int answers[4] = {0, 0, 1, 0x100};
    return answers[h & 3u];
}
int Road(int x, int y, int size)
{
    const int answer = RoadOf(x, y, size);
    if (answer != 0) {
        Wr<s32>(kLitRoadX, x + 1);
        Wr<s32>(kLitRoadY, y + 1);
    }
    return answer;
}
int __cdecl FakeRoad(int x, int y, int size)
{
    Record('r', x, y, size);
    return Road(x, y, size);
}
int __cdecl FakeRoad4(int x, int y)
{
    Record('4', x, y, 0);
    return Road(x, y, 4);
}
int __cdecl FakePercent()
{
    Record('p', 0, 0, 0);
    return g_eaters;
}
int __cdecl FakeStockAdd(int good, int loads, int building)
{
    Record('s', good, loads, building);
    const DWORD counted = Rd<u16>(Bld(building, 0x10)) == 0x3a ? kLitGranary : kLitStore;
    const DWORD ledger = building % 3 == 0 ? kLitOther : counted;
    const DWORD at = ledger + static_cast<u32>(good) * 4;
    Wr<u32>(at, Rd<u32>(at) + static_cast<u32>(loads));
    return Rd<s32>(at);
}
// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {{0x902c00, 0x902c20},
                           {0x91eb00, 0x91ec00},
                           {kLitRecords, kLitBuildingsEnd},
                           {0xf13900, 0xf13980},
                           {0xfe9300, 0xfe9a00},
                           {0xfeae00, 0xfeb500}};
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
        if (a >= w.address && (a - w.address) / w.stride < w.count && (a - w.address) % w.stride < w.size) {
            return true;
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

// The building table at another place, as core/hook/relocate leaves it; the old place filled with rubbish. The storage
// records right before it stay.
const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitBuildingsEnd, kMove}};
void MoveTables(bool there)
{
    const DWORD size = kLitBuildingsEnd - kLitBuildings;
    std::memcpy(Mem(there ? kLitBuildings + kMove : kLitBuildings), Mem(there ? kLitBuildings : kLitBuildings + kMove),
                size);
    std::memset(Mem(there ? kLitBuildings : kLitBuildings + kMove), 0x01, size);
    g_tables = there ? kMove : 0;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 1 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitBuildingsEnd : 0;
}
// --- the functions

enum Fn { kStorages, kFood, kFns };
const ri::Replaced *Reg(int f)
{
    return f == kStorages ? &zr::kStoragesAccessTotals : &zr::kFoodTotalsRefresh;
}
const char *const kNames[kFns] = {"storages_totals", "food_totals"};

int Ours(int f)
{
    return f == kStorages ? zr::StoragesAccessTotals() : zr::FoodTotalsRefresh();
}

// --- the models, from the disassembly

int ModelStorages()
{
    for (DWORD ledger : {kLitOther, kLitStore, kLitGranary}) {
        std::memset(Mem(ledger), 0, 23 * 4);
    }
    const s32 last = Rd<s32>(kLitRecordCount);
    for (s32 n = 1; n <= last; ++n) {
        const DWORD record = kLitRecords + static_cast<u32>(n) * kLitRecordSize;
        const s16 b = Rd<s16>(record + 4);
        if (Rd<u8>(record + 8) == 0 || b == 0 || Rd<u8>(Bld(b, 0)) != 1) {
            continue;
        }
        const s16 type = Rd<s16>(Bld(b, 0x10));
        if (type == 0x3d) {
            const int whole = FakeMain(b);
            const u8 road = Rd<u16>(Bld(whole, 0x18)) != 0 ? 1 : 0;
            Wr<u8>(Bld(whole, 0x44), road);
            Wr<u8>(Bld(b, 0x44), road);
        }
        else if (type == 0x3a || type == 0x3e) {
            const s16 x = Rd<s16>(Bld(b, 6)), y = Rd<s16>(Bld(b, 8));
            Wr<u8>(Bld(b, 0x44), 0);
            if (FakeRoad(x, y, Rd<u8>(Bld(b, 3))) != 0) {
                Wr<u8>(Bld(b, 0x44), 1);
            }
            else if (FakeRoad(x, y, type == 0x3a ? 3 : 4) != 0) {
                Wr<u8>(Bld(b, 0x44), 2);
            }
        }
        else {
            continue;
        }
        const u8 road = Rd<u8>(Bld(b, 0x44));
        for (s16 space = road ? Rd<s16>(Bld(b, 0x3a)) : s16{0}; space > 0; space = Rd<s16>(Bld(space, 0x3a))) {
            if (Rd<u8>(Bld(space, 0)) == 1 && Rd<s16>(Bld(space, 0x10)) == 0x3b) {
                Wr<u8>(Bld(space, 0x44), road);
                if (Rd<s16>(Bld(space, 0x12)) != 0) {
                    FakeStockAdd(Rd<s16>(Bld(space, 0x12)), Rd<s16>(Bld(space, 0x3c)), b);
                }
            }
        }
    }
    return last < 1 ? 1 : last + 1;
}

int ModelFood()
{
    const s32 highest = Rd<s32>(kLitHighest);
    const bool freeFood = Rd<u32>(kLitFreeFood) != 0;
    std::memset(Mem(kLitFoodFirst), 0, 36);
    // The granaries see the stalls' new stock only in the houses' part, which has no effect on the memory.
    for (s32 n = 1; n <= highest; ++n) {
        const s16 type = Rd<s16>(Bld(n, 0x10));
        if (Rd<u8>(Bld(n, 0)) == 1 && freeFood && (type == 0x3f || type == 0x40)) {
            Wr<u16>(Bld(n, 0x56), 200);
        }
    }
    Wr<u32>(kLitSum, 0);
    Wr<u32>(kLitMonths, 0);
    for (s32 n = 1; n <= highest; ++n) {
        if (Rd<u8>(Bld(n, 0)) != 1 || Rd<s16>(Bld(n, 0x10)) != 0x39) {
            continue;
        }
        Wr<u8>(Bld(n, 0x44), 0);
        if (FakeRoad4(Rd<s16>(Bld(n, 6)), Rd<s16>(Bld(n, 8))) != 0) {
            Wr<u8>(Bld(n, 0x44), 1);
            for (DWORD k = 0; k < 8; ++k) {
                Wr<u32>(kLitFood + k * 4, Rd<u32>(kLitFood + k * 4) + static_cast<u32>(Rd<s16>(Bld(n, 0x58 + k * 2))));
            }
        }
    }
    u32 all = 0;
    for (DWORD k = 0; k < 8; ++k) {
        all += Rd<u32>(kLitFood + k * 4);
    }
    Wr<u32>(kLitSum, all);
    const s32 eaters = FakePercent();
    const s32 sum = static_cast<s32>(all);
    s32 months = eaters > 0 ? sum / eaters : (sum > 0 ? 1 : 0);
    if (freeFood) {
        months = 12;
    }
    Wr<s32>(kLitEaters, eaters);
    Wr<s32>(kLitMonths, months);
    return Rd<s32>(kLitFreeFood);
}

int Model(int f)
{
    return f == kStorages ? ModelStorages() : ModelFood();
}
// --- one call against the model

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

int RunOurs(int f)
{
    const ri::Replaced &reg = *Reg(f);
    ri::BranchProbe probe(reg.branches.count);
    const int r = Ours(f);
    std::vector<long> &t = g_marks[f];
    t.resize(static_cast<std::size_t>(reg.branches.count), 0);
    for (int k = 0; k < reg.branches.count; ++k) {
        t[static_cast<std::size_t>(k)] += probe.Count(k);
    }
    g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    return r;
}

void Against(int f)
{
    std::snprintf(g_debug, sizeof g_debug, "%s", kNames[f]);
    const std::vector<u8> before = Save();
    g_calls.clear();
    const int want = Model(f);
    const std::vector<u8> wantMemory = Save();
    const std::vector<Call> wantCalls = g_calls;
    for (const bool moved : {false, true}) {
        Load(before);
        if (moved) {
            MoveTables(true);
        }
        g_calls.clear();
        const int got = RunOurs(f);
        if (moved) {
            MoveTables(false);
        }
        const std::vector<u8> gotMemory = Save();
        const DWORD differs = Differs(wantMemory, gotMemory, nullptr);
        const DWORD undeclared = Differs(before, gotMemory, Reg(f));
        ++g_compared;
        if (got != want || differs != 0 || undeclared != 0 || !(g_calls == wantCalls)) {
            ++g_wrong;
            if (g_wrong <= 10) {
                std::printf("FAIL %s%s: ours 0x%x, model 0x%x; memory differs at 0x%lx; undeclared 0x%lx; calls %zu / "
                            "%zu%s\n",
                            g_debug, moved ? " (tables moved)" : "", static_cast<unsigned>(got),
                            static_cast<unsigned>(want), static_cast<unsigned long>(differs),
                            static_cast<unsigned long>(undeclared), g_calls.size(), wantCalls.size(),
                            g_calls == wantCalls ? "" : " (not the same)");
            }
        }
    }
    Load(before);
}

// --- the states

s16 SpaceAfter(s32 i) // the next one of a chain: always a higher number, or its end
{
    return static_cast<s16>(i >= 129 || Rnd(0, 7) == 0 ? Pick({0, -1, -32768}) : Rnd(i + 1, i + 9 < 129 ? i + 9 : 129));
}

void RandomState()
{
    g_salt = static_cast<u32>(g_rng());
    const bool foods = Rnd(0, 3) != 0; // some states have no food at all
    for (s32 i = 0; i < 130; ++i) {
        for (DWORD x = 0; x < kLitBuildingSize; x += 4) {
            Wr<u32>(Bld(i, x), static_cast<u32>(g_rng()));
        }
        Wr<u8>(Bld(i, 0), static_cast<u8>(Pick({1, 1, 1, 1, 0, 2, 255})));
        Wr<u8>(Bld(i, 5), static_cast<u8>(Rnd(0, 1) ? 0 : Rnd(1, 255)));
        Wr<s16>(Bld(i, 0x10), static_cast<s16>(Pick({0x3b, 0x3b, 0x3b, 0x3a, 0x3e, 0x3d, 0x39, 0x39, 0x3f, 0x40, 0x3c,
                                                     3, 0x41, Rnd(-32768, 32767)})));
        Wr<s16>(Bld(i, 0x12), static_cast<s16>(Pick({0, Rnd(1, 22), Rnd(1, 35)})));
        Wr<u16>(Bld(i, 0x18), static_cast<u16>(Pick({0, 1, 0x100})));
        Wr<u16>(Bld(i, 0x1c), static_cast<u16>(Pick({0, 1, 0x100, 0x8000})));
        Wr<s16>(Bld(i, 0x38), static_cast<s16>(i > 1 && Rnd(0, 1) ? Rnd(1, i - 1) : Pick({0, -1})));
        Wr<s16>(Bld(i, 0x3a), SpaceAfter(i));
        Wr<s16>(Bld(i, 0x3c), static_cast<s16>(Pick({Rnd(0, 4), Rnd(-32768, 32767)})));
        for (DWORD k = 0; k < 10; ++k) {
            Wr<s16>(Bld(i, 0x54 + k * 2),
                    static_cast<s16>(foods && Rnd(0, 2) ? Pick({Rnd(0, 900), Rnd(-32768, 32767)}) : 0));
        }
    }
    const int records = Pick({0, -1, 1, 2, 40, Rnd(1, 40)});
    Wr<s32>(kLitRecordCount, records);
    for (int n = 0; n <= 41; ++n) {
        const DWORD record = kLitRecords + static_cast<u32>(n) * kLitRecordSize;
        Wr<s16>(record + 4, static_cast<s16>(Rnd(0, 9) ? Rnd(1, 129) : 0));
        Wr<u8>(record + 8, static_cast<u8>(Pick({0, 1, 1, 1, 255})));
    }
    Wr<s32>(kLitHighest, Pick({0, -1, 1, 2, 5, 129, Rnd(1, 129)}));
    Wr<u32>(kLitFreeFood, static_cast<u32>(Pick({0, 0, 1, 0x100, static_cast<int>(g_rng())})));
    for (DWORD g = 0; g < 36; ++g) {
        for (DWORD ledger : {kLitOther, kLitStore, kLitGranary}) {
            Wr<u32>(ledger + g * 4, static_cast<u32>(g_rng()));
        }
    }
    for (DWORD g = 0; g < 9; ++g) {
        Wr<u32>(kLitFoodFirst + g * 4, static_cast<u32>(g_rng()));
    }
    g_eaters = Pick({Rnd(1, 400), Rnd(1, 400), 1, 0, -1, static_cast<int>(g_rng())});
}

std::vector<u8> g_clean;

void RandomCases()
{
    for (int e = 0; e < 1200; ++e) {
        RandomState();
        Against(kStorages);
        Against(kFood);
    }
}

// --- hand-written cases

void Building(s32 n, s16 type, s16 good, s16 next, s16 loads)
{
    Wr<u8>(Bld(n, 0), 1);
    Wr<s16>(Bld(n, 0x10), type);
    Wr<s16>(Bld(n, 0x12), good);
    Wr<s16>(Bld(n, 0x3a), next);
    Wr<s16>(Bld(n, 0x3c), loads);
}
void StorageRecord(u32 n, s16 building)
{
    Wr<s16>(kLitRecords + n * kLitRecordSize + 4, building);
    Wr<u8>(kLitRecords + n * kLitRecordSize + 8, 1);
}

void HandCases()
{
    // A storage building (type 0x3e, its size byte 200) with a road at 4 tiles only; its chain goes over a space
    // no longer in use and a building of another type, and into the space of another storage building.
    Load(g_clean);
    Building(5, 0x3e, 0, 6, 0);
    Wr<u8>(Bld(5, 3), 200);
    Wr<s16>(Bld(5, 6), -7);
    Wr<s16>(Bld(5, 8), 40);
    Building(6, 0x3b, 3, 7, 4);
    Building(7, 0x3b, 4, 8, 4);
    Wr<u8>(Bld(7, 0), 2);
    Building(8, 0x3a, 5, 21, 4);
    Building(21, 0x3b, 35, 22, -2);
    Building(22, 0x3b, 0, 0, 9);
    Wr<s32>(kLitRecordCount, 1);
    StorageRecord(1, 5);
    for (g_salt = 0; RoadOf(-7, 40, 200) != 0 || RoadOf(-7, 40, 4) == 0; ++g_salt) {
    }
    Wr<u32>(kLitStore + 22 * 4, 77);
    Wr<u32>(kLitStore + 23 * 4, 78);
    g_calls.clear();
    int r = zr::StoragesAccessTotals();
    Check(r == 2 && Rd<u8>(Bld(5, 0x44)) == 2 && Rd<u8>(Bld(6, 0x44)) == 2 && Rd<u8>(Bld(7, 0x44)) == 0 &&
              Rd<u8>(Bld(8, 0x44)) == 0 && Rd<u8>(Bld(21, 0x44)) == 2 && Rd<u8>(Bld(22, 0x44)) == 2,
          "storages_totals: a road at 4 tiles: +0x44 is 2, handed to the spaces, not to what else is in the chain");
    Check(g_calls.size() == 4 && g_calls[0].who == 'r' && g_calls[0].a == -7 && g_calls[0].b == 40 &&
              g_calls[0].c == 200 && g_calls[1].a == -7 && g_calls[1].b == 40 && g_calls[1].c == 4 &&
              g_calls[2].who == 's' && g_calls[2].a == 3 && g_calls[2].b == 4 && g_calls[2].c == 5 &&
              g_calls[3].a == 35 && g_calls[3].b == -2 && g_calls[3].c == 5,
          "storages_totals: asked about (x, y, size), then 4; the goods 3 and 35 added for the building 5");
    Check(Rd<u32>(kLitStore + 22 * 4) == 0 && Rd<u32>(kLitStore + 23 * 4) == 78,
          "storages_totals: 23 goods cleared, the 24th left");
    // Type 0x3d: its main building's +0x18.
    Load(g_clean);
    Building(9, 0x3d, 0, 0, 0);
    Wr<s16>(Bld(9, 0x38), 4);
    Wr<u16>(Bld(4, 0x18), 0x100);
    Wr<s32>(kLitRecordCount, 1);
    StorageRecord(1, 9);
    zr::StoragesAccessTotals();
    Check(Rd<u8>(Bld(4, 0x44)) == 1 && Rd<u8>(Bld(9, 0x44)) == 1, "storages_totals: type 0x3d asks its main building");
    // Only the building number 0 is passed over: -1 is used.
    Load(g_clean);
    Building(-1, 0x3a, 0, 0, 0);
    Wr<s32>(kLitRecordCount, 1);
    StorageRecord(1, -1);
    for (g_salt = 0; RoadOf(0, 0, 0) == 0; ++g_salt) {
    }
    zr::StoragesAccessTotals();
    Check(Rd<u8>(Bld(-1, 0x44)) == 1, "storages_totals: a building number below 0 is not passed over");
    // With the building table moved, the storage record 201 is still read right after the others, in the table's old
    // place.
    Load(g_clean);
    Building(5, 0x3a, 0, 0, 0);
    Wr<s32>(kLitRecordCount, 201);
    static_assert(kLitRecords + 201 * kLitRecordSize > kLitBuildings);
    MoveTables(true);
    StorageRecord(201, 5);
    r = zr::StoragesAccessTotals();
    const u8 road = Rd<u8>(Bld(5, 0x44));
    MoveTables(false);
    Check(r == 202 && road == 1, "storages_totals: a record past the 200th is read where the game reads it");

    // The food: 700 in one granary, 300 people who need food: 2 months; 12 when food is free.
    Load(g_clean);
    Building(3, 0x39, 0, 0, 0);
    Wr<s16>(Bld(3, 0x58), 500);
    Wr<s16>(Bld(3, 0x58 + 14), 200);
    Wr<s16>(Bld(3, 6), 2);
    Building(4, 0x40, 0, 0, 0);
    Wr<s32>(kLitHighest, 4);
    for (g_salt = 0; RoadOf(2, 0, 4) == 0; ++g_salt) {
    }
    g_eaters = 300;
    r = zr::FoodTotalsRefresh();
    Check(r == 0 && Rd<s32>(kLitSum) == 700 && Rd<s32>(kLitMonths) == 2 && Rd<s32>(kLitEaters) == 300 &&
              Rd<s32>(kLitFood) == 500 && Rd<s32>(kLitFood + 28) == 200 && Rd<u16>(Bld(4, 0x56)) == 0,
          "food_totals: 700 for 300 people: 2 months");
    g_eaters = 0;
    zr::FoodTotalsRefresh();
    Check(Rd<s32>(kLitMonths) == 1, "food_totals: food and nobody who needs it: 1");
    Wr<u32>(kLitFreeFood, 0x100);
    r = zr::FoodTotalsRefresh();
    Check(r == 0x100 && Rd<s32>(kLitMonths) == 12 && Rd<u16>(Bld(4, 0x56)) == 200,
          "food_totals: free food: 12 months, a stall's stock 200, eax 0x902c0c");

    // Which stock of a house belongs to which food: with a total of every food but one, the way past 0x48b27a tells
    // whether the houses have any of it.
    const int slots[8] = {5, 6, 4, 3, 2, 1, 0, 7};
    bool right = true;
    for (int food = 0; food < 8; ++food) {
        for (int slot = 0; slot < 8; ++slot) {
            Load(g_clean);
            Building(3, 0x39, 0, 0, 0);
            Wr<s16>(Bld(3, 6), 2);
            for (int k = 0; k < 8; ++k) {
                Wr<s16>(Bld(3, 0x58 + static_cast<DWORD>(k) * 2), static_cast<s16>(k == food ? 0 : 10));
            }
            Building(4, 3, 0, 0, 0);
            Wr<u8>(Bld(4, 5), 1);
            Wr<s16>(Bld(4, 0x1c), 6);
            Wr<s16>(Bld(4, 0x54 + static_cast<DWORD>(slot) * 2), 1);
            Wr<s32>(kLitHighest, 4);
            ri::BranchProbe probe(49);
            zr::FoodTotalsRefresh();
            const bool some = slots[food] == slot;
            right = right && probe.Count(39) == 7 && probe.Count(42) == (some ? 1 : 0) &&
                    probe.Count(41) == (some ? 0 : 1);
        }
    }
    Check(right, "food_totals: the houses' stocks 5, 6, 4, 3, 2, 1, 0, 7 for the foods in order");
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

void Registrations()
{
    struct R {
        int f;
        DWORD address;
        BYTE bytes[8];
        int args, marks, writes;
        std::vector<DWORD> twice, ours;
    };
    const R regs[] = {
        {kStorages, 0x488c30, {0x51, 0x53, 0xb8, 0xac, 0xb2, 0xfe, 0x00, 0x33}, 0, 40, 4, {kLitRoadFn},
         {kLitMainFn, kLitStockFn}},
        {kFood, 0x48b0d0, {0x8b, 0x15, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xec}, 0, 49, 7, {}, {kLitRoad4Fn, kLitPercentFn}},
    };
    Check(Declared(kLitOther + 0x8f, zr::kStoragesAccessTotals) &&
              !Declared(kLitOther + 0x90, zr::kStoragesAccessTotals) &&
              Declared(kLitStore + 0x11f, zr::kStoragesAccessTotals) &&
              !Declared(kLitStore + 0x120, zr::kStoragesAccessTotals),
          "storages_totals declares 36 goods of each ledger");
    for (const R &x : regs) {
        const ri::Replaced &r = *Reg(x.f);
        std::vector<DWORD> twice, ours;
        for (int k = 0; k < r.calls.count; ++k) {
            const ri::Callee &c = r.calls.list[k];
            if (c.kind == ri::CalleeKind::kTwice) {
                twice.push_back(c.site->address);
            }
            else {
                ours.push_back(c.replaced->address);
            }
        }
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %d arguments, the whole eax, %d marks, its callees",
                      kNames[x.f], static_cast<unsigned long>(x.address), x.args, x.marks);
        Check(std::strcmp(r.name, kNames[x.f]) == 0 && r.address == x.address &&
                  std::memcmp(r.expect, x.bytes, 8) == 0 && r.convention.conv == ri::Conv::kCdecl &&
                  r.convention.args == x.args && r.impl.kind == ri::Kind::kStateful && r.compare.mask == 0xffffffffu &&
                  r.branches.count == x.marks && r.impl.writeCount == x.writes && twice == x.twice && ours == x.ours,
              line);
    }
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
    WriteJump(kLitStockFn, reinterpret_cast<const void *>(&FakeStockAdd));
    WriteJump(kLitMainFn, reinterpret_cast<const void *>(&FakeMain));
    WriteJump(kLitRoadFn, reinterpret_cast<const void *>(&FakeRoad));
    WriteJump(kLitRoad4Fn, reinterpret_cast<const void *>(&FakeRoad4));
    WriteJump(kLitPercentFn, reinterpret_cast<const void *>(&FakePercent));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    g_clean = Save();

    Registrations();
    HandCases();
    Load(g_clean);
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);
    for (int f = 0; f < kFns; ++f) {
        const int n = Reg(f)->branches.count;
        const std::string unreached = Unreached(g_marks[f], n);
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", kNames[f], n,
                      unreached.c_str());
        Check(unreached == " none", line);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
