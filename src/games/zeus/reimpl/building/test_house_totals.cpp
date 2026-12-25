// Offline test of games/zeus/reimpl/building/house_totals: the houses' mood (0x566f20), room (0x4860a0) and culture
// points (0x484de0) and one step of a building's counter (0x4e8d80), against what the disassembly of Zeus.exe 2.1.4.0
// says they do, on a copy of the game's address range (core::site::g_imageShift) with fake callees (no game, no DLL).
// The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are recorded: which, their arguments and this, in order, and what the memory the functions write looks
// like when each is called. Hand-written cases with the answers as literals; random states against a second model:
// the answer (all of eax), all the memory, the callees' calls, and that every byte that changed is one the
// registration declares. Every random state runs a second time with the building table and the list of houses at
// another place, their old places filled with rubbish. Every type of the counter's jump table; every branch mark
// reached. This checks our code against our reading of the original; that it is the same as the original is shown by
// the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/house_totals.h"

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
constexpr DWORD kLitList = 0x91f5b8, kLitListEnd = 0x9214f8;
constexpr DWORD kLitHighest = 0x91ebf8, kLitCount = 0x91ec7c, kLitCursor = 0x91ec80;
constexpr DWORD kLitMoodBase = 0xfe6a68, kLitPopulation = 0xfe6a7c, kLitHold = 0xfe6a8c, kLitRoom = 0xfe6a90;
constexpr DWORD kLitAlways = 0xfeb0db, kLitTop = 0xfeb0ec, kLitExtraA = 0xfeaed0, kLitExtraB = 0xfeaed2;
constexpr DWORD kLitGod = 0xef5fe0;
constexpr DWORD kLitScienceFn = 0x4200f0, kLitValueFn = 0x433d80, kLitFillFn = 0x486050, kLitSanctFn = 0x4e9440;
constexpr DWORD kLitClearFn = 0x566d20, kLitAddFn = 0x567650;

// From 0x420000 (below the lowest callee) to 0x1300000 (above the moved tables).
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

std::mt19937 g_rng(20270103u);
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
    int a, b;
    u32 memory; // what the functions write, as it stood then
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && memory == o.memory;
    }
};
std::vector<Call> g_calls;
u32 g_salt = 0;
u32 g_sanctuary = 0, g_science = 0; // what 0x4e9440 and 0x4200f0 answer

u32 WrittenNow()
{
    u32 h = 17;
    for (int n = 0; n < 130; ++n) {
        for (DWORD f : {0x1cu, 0x20u, 0x80u, 0xccu, 0xd8u, 0xf4u}) {
            h = h * 31u + Rd<u32>(Bld(n, f));
        }
    }
    for (DWORD a : {kLitCount, kLitCursor, kLitHold, kLitRoom, kLitPopulation, kLitTop}) {
        h = h * 31u + Rd<u32>(a);
    }
    return h;
}
void Record(char who, int a, int b)
{
    g_calls.push_back({who, a, b, WrittenNow()});
}
int ValueOf(int level, int column)
{
    u32 h = static_cast<u32>(level) * 0x9e3779b1u ^ (static_cast<u32>(column) + 0x7f4a7c15u) * 0x85ebca6bu ^
            g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return h % 13u == 0 ? static_cast<int>(h) : static_cast<int>(h % 160u) - 30;
}
int __cdecl FakeValue(int level, int column)
{
    Record('v', level, column);
    return ValueOf(level, column);
}
int __thiscall FakeSanctuary(void *self)
{
    Record('s', static_cast<int>(reinterpret_cast<std::uintptr_t>(self)), 0);
    return static_cast<int>(g_sanctuary);
}
int __cdecl FakeScience(int flag)
{
    Record('n', flag, 0);
    return static_cast<int>(g_science);
}
int __cdecl FakeAdd(int n) // 0x567650 and its end 0x566930
{
    Record('a', n, 0);
    const s32 v = static_cast<s32>(Rd<u32>(kLitPopulation) + static_cast<u32>(n));
    Wr<s32>(kLitPopulation, v < 0 ? 0 : v);
    if (Rd<s32>(kLitPopulation) > Rd<s32>(kLitTop)) {
        Wr<s32>(kLitTop, Rd<s32>(kLitPopulation));
    }
    return Rd<s32>(kLitPopulation);
}
int __cdecl FakeClear()
{
    Record('c', 0, 0);
    Wr<u32>(kLitHold, 0);
    Wr<u32>(kLitRoom, 0);
    return 0;
}
int __cdecl FakeFill()
{
    Record('f', 0, 0);
    s32 houses = 0;
    for (s32 n = 1; n <= Rd<s32>(kLitHighest); ++n) {
        if (Rd<u8>(Bld(n, 0)) == 1 && Rd<u8>(Bld(n, 5)) != 0) {
            Wr<u16>(kLitList + g_tables + static_cast<u32>(houses++) * 2, static_cast<u16>(n));
        }
    }
    Wr<s32>(kLitCount, houses);
    return 0x7777;
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {0x91eb00, kLitListEnd}, {kLitBuildings, kLitBuildingsEnd}, {0xfe6a00, 0xfe6b00}, {0xfeae00, 0xfeb200}};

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

// The tables at another place, as core/hook/relocate leaves them; the old places filled with rubbish.
const core::site::MovedRange kMoved[] = {{kLitList, kLitListEnd, kMove}, {kLitBuildings, kLitBuildingsEnd, kMove}};
void MoveTables(bool there)
{
    for (const core::site::MovedRange &m : kMoved) {
        const DWORD size = m.to - m.from;
        std::memcpy(Mem(there ? m.from + kMove : m.from), Mem(there ? m.from : m.from + kMove), size);
        std::memset(Mem(there ? m.from : m.from + kMove), 0x01, size);
    }
    g_tables = there ? kMove : 0;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 2 : 0;
    core::site::g_movedLow = there ? kLitList : 0;
    core::site::g_movedHigh = there ? kLitBuildingsEnd : 0;
}

// --- the functions

enum Fn { kMood, kRoom, kCulture, kStep, kFns };
const ri::Replaced *Reg(int f)
{
    switch (f) {
    case kMood: return &zr::kHousesMoodChange;
    case kRoom: return &zr::kHousesRoomRefresh;
    case kCulture: return &zr::kHousesCulturePoints;
    default: return &zr::kBuildingDbCounterStep;
    }
}
const char *const kNames[kFns] = {"houses_mood", "houses_room", "houses_culture", "bld_db_step"};

int Ours(int f, int building)
{
    switch (f) {
    case kMood: return zr::HousesMoodChange();
    case kRoom: return zr::HousesRoomRefresh();
    case kCulture: return zr::HousesCulturePoints();
    default: return zr::BuildingDbCounterStep(building);
    }
}

// --- the models, from the disassembly

bool SmallCity()
{
    return Rd<s32>(kLitPopulation) < 350 && Rd<u8>(kLitAlways) == 0;
}

int ModelMood()
{
    const s32 base = static_cast<s32>(40u - Rd<u32>(kLitMoodBase)) / 2;
    s32 total = 0, counted = 0;
    for (s32 n = 1; n <= Rd<s32>(kLitHighest); ++n) {
        if (Rd<u8>(Bld(n, 0)) != 1 || Rd<u8>(Bld(n, 5)) == 0) {
            continue;
        }
        u32 mood = Rd<u32>(Bld(n, 0xf4));
        if (Rd<u16>(Bld(n, 0x1c)) == 0) {
            Wr<u32>(Bld(n, 0xf4), 0);
            continue;
        }
        const s16 type = Rd<s16>(Bld(n, 0x10)), level = Rd<s16>(Bld(n, 0x12));
        if (type < 9 || type > 14) {
            if (!SmallCity()) {
                if ((FakeSanctuary(reinterpret_cast<void *>(static_cast<std::uintptr_t>(kLitGod))) & 0xff) != 0) {
                    mood -= 20;
                }
                else {
                    mood += static_cast<u32>(FakeValue(level, 14)) + static_cast<u32>(base);
                }
                Wr<u32>(Bld(n, 0xf4), mood);
            }
            if (static_cast<s32>(mood) < FakeValue(level, 15)) {
                mood = static_cast<u32>(FakeValue(level, 15));
            }
            if (static_cast<s32>(mood) > 100) {
                mood = 100;
            }
            Wr<u32>(Bld(n, 0xf4), mood);
        }
        u8 bad = Rd<u8>(Bld(n, 0xcc));
        if (Rd<u8>(Bld(n, 0x7f)) != 0) {
            bad = 0;
            total += 2;
        }
        else {
            bad = static_cast<u8>(bad + 1);
            if (bad > 3) {
                bad = 3;
            }
            const s32 scores[4] = {-1, -1, -2, -3}; // 0: a count of 255 that went round
            total += scores[bad];
        }
        Wr<u8>(Bld(n, 0xcc), bad);
        ++counted;
    }
    if (counted == 0) {
        return 0;
    }
    const s32 rest = std::abs(total % counted);
    s32 average = total / counted;
    if (rest > counted / 2) {
        average += total < 0 ? -1 : 1;
    }
    return average < 0 && SmallCity() ? 0 : average;
}

int ModelRoom()
{
    FakeClear();
    FakeFill();
    std::vector<s32> houses;
    for (s32 k = 0; k < Rd<s32>(kLitCount); ++k) {
        houses.push_back(Rd<s16>(kLitList + g_tables + static_cast<u32>(k) * 2));
    }
    Wr<u32>(kLitCursor, 0);
    for (s32 n : houses) {
        Wr<u32>(kLitCursor, Rd<u32>(kLitCursor) + 1);
        Wr<u16>(Bld(n, 0x1e), 0);
        if (Rd<s16>(Bld(n, 0x20)) <= 0) {
            continue;
        }
        s32 hold = FakeValue(Rd<s16>(Bld(n, 0x12)) + (Rd<u16>(Bld(n, 0x10)) == 9 ? 1 : 0), 17);
        const s16 people = Rd<s16>(Bld(n, 0x1c));
        if (Rd<u8>(Bld(n, 0x85)) != 0) {
            hold = people;
        }
        const u32 room = static_cast<u32>(hold) - static_cast<u32>(static_cast<s32>(people));
        Wr<u32>(kLitHold, Rd<u32>(kLitHold) + static_cast<u32>(hold));
        Wr<u32>(kLitRoom, Rd<u32>(kLitRoom) + room);
        Wr<u16>(Bld(n, 0x1e), static_cast<u16>(room));
        if (people > Rd<s16>(Bld(n, 0x22))) {
            Wr<s16>(Bld(n, 0x22), people);
        }
    }
    return static_cast<int>(houses.size());
}

int ModelCulture()
{
    for (s32 n = 1; n <= Rd<s32>(kLitHighest); ++n) {
        if (Rd<u8>(Bld(n, 0)) != 1 || (Rd<u8>(Bld(n, 5)) == 0 && Rd<u16>(Bld(n, 0x10)) != 0x7d)) {
            continue;
        }
        Wr<u8>(Bld(n, 0x80), 0);
        const bool science = (FakeScience(0) & 0xff) != 0;
        const DWORD visits[4] = {0x6c, 0x6d, 0x6f, 0x71};
        const int plain[4] = {20, 15, 20, 25}, other[4] = {20, 20, 15, 25};
        int points = 0;
        for (int k = 0; k < 4; ++k) {
            points += Rd<u8>(Bld(n, visits[k])) != 0 ? (science ? other[k] : plain[k]) : 0;
        }
        if (Rd<u16>(kLitExtraA) != 0 && Rd<s16>(kLitExtraB) > 0) {
            points += 10;
        }
        Wr<u8>(Bld(n, 0x80), static_cast<u8>(points));
        Wr<u8>(Bld(n, 0x81), Rd<u8>(Bld(n, 0x78)) != 0 ? 1 : 0);
    }
    return Rd<s32>(kLitHighest);
}

int ModelStep(int b)
{
    u32 counter = Rd<u8>(Bld(b, 0xdb));
    const u32 high = static_cast<u32>(b) * 35u & 0xffffff00u;
    if (counter == 0) {
        return static_cast<int>(high);
    }
    counter = (counter + 1) & 0xffu;
    const s32 type = Rd<s16>(Bld(b, 0x10));
    u32 limit = 0x1000; // never
    if (type >= 2 && type <= 14) {
        limit = 0x10;
    }
    for (s32 t : {0x3f, 0x40, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4f, 0x50, 0x51, 0x52, 0x7a, 0xca, 0xcb, 0xcd,
                  0xcf}) {
        limit = type == t ? 0x10 : limit;
    }
    if (type == 0x85) {
        limit = 0x22;
    }
    Wr<u8>(Bld(b, 0xdb), static_cast<u8>(counter >= limit ? 0 : counter));
    if (counter < limit || type > 14) {
        return static_cast<int>(high | counter);
    }
    const u32 hold = static_cast<u32>(FakeValue(Rd<s16>(Bld(b, 0x12)), 17));
    const u32 had = Rd<u16>(Bld(b, 0x1c));
    const s16 room = static_cast<s16>(hold - had);
    const s32 in = room < 5 ? room : 5;
    Wr<u16>(Bld(b, 0x1c), static_cast<u16>(had + static_cast<u32>(in)));
    Wr<u16>(Bld(b, 0x1e), static_cast<u16>(hold - had - static_cast<u32>(in)));
    return FakeAdd(in);
}

int Model(int f, int building)
{
    switch (f) {
    case kMood: return ModelMood();
    case kRoom: return ModelRoom();
    case kCulture: return ModelCulture();
    default: return ModelStep(building);
    }
}

// --- one call against the model

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

int RunOurs(int f, int building)
{
    const ri::Replaced &reg = *Reg(f);
    ri::BranchProbe probe(reg.branches.count);
    const int r = Ours(f, building);
    std::vector<long> &t = g_marks[f];
    t.resize(static_cast<std::size_t>(reg.branches.count), 0);
    for (int k = 0; k < reg.branches.count; ++k) {
        t[static_cast<std::size_t>(k)] += probe.Count(k);
    }
    g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    return r;
}

void Against(int f, int building)
{
    std::snprintf(g_debug, sizeof g_debug, "%s(%d)", kNames[f], building);
    const std::vector<u8> before = Save();
    g_calls.clear();
    const int want = Model(f, building);
    const std::vector<u8> wantMemory = Save();
    const std::vector<Call> wantCalls = g_calls;
    for (const bool moved : {false, true}) {
        Load(before);
        if (moved) {
            MoveTables(true);
        }
        g_calls.clear();
        const int got = RunOurs(f, building);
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

u32 RandomAnswer() // al 0 or not, each with upper bits now and then (only al is tested)
{
    const u32 high = Rnd(0, 2) ? 0u : (static_cast<u32>(g_rng()) & 0xffffff00u);
    return high | static_cast<u32>(Pick({0, 0, 1, 1, Rnd(2, 255)}));
}

void RandomState()
{
    g_salt = static_cast<u32>(g_rng());
    const int houses = Pick({0, 10, 60, 90});
    for (s32 i = 0; i < 130; ++i) {
        for (DWORD x = 0; x < kLitBuildingSize; x += 4) {
            Wr<u32>(Bld(i, x), static_cast<u32>(g_rng()));
        }
        const bool house = Rnd(0, 99) < houses;
        Wr<u8>(Bld(i, 0), static_cast<u8>(house ? 1 : Pick({0, 1, 1, 2, 255})));
        Wr<u8>(Bld(i, 5), static_cast<u8>(house ? Rnd(1, 255) : 0));
        Wr<s16>(Bld(i, 0x10), static_cast<s16>(Pick({Rnd(0, 20), 8, 9, 14, 15, 0x7d, Rnd(-32768, 32767)})));
        Wr<s16>(Bld(i, 0x12), static_cast<s16>(Rnd(0, 6) ? Rnd(0, 20) : Rnd(-32768, 32767)));
        Wr<s16>(Bld(i, 0x1c), static_cast<s16>(Pick({Rnd(1, 120), Rnd(1, 120), 0, -3, Rnd(-32768, 32767)})));
        Wr<s16>(Bld(i, 0x20), static_cast<s16>(Pick({Rnd(1, 30), Rnd(1, 30), 0, Rnd(-3, 0)})));
        Wr<s16>(Bld(i, 0x22), static_cast<s16>(Pick({Rnd(1, 120), 0, -4, Rnd(-32768, 32767)})));
        for (DWORD f : {0x6cu, 0x6du, 0x6fu, 0x71u, 0x78u, 0x7fu, 0x85u}) {
            Wr<u8>(Bld(i, f), static_cast<u8>(Rnd(0, 1) ? 0 : Rnd(1, 255)));
        }
        Wr<u8>(Bld(i, 0xcc), static_cast<u8>(Pick({0, 1, 2, 3, 4, 254, 255})));
        Wr<s32>(Bld(i, 0xf4), Pick({Rnd(-60, 130), Rnd(-60, 130), 100, 101, static_cast<int>(g_rng())}));
    }
    for (DWORD a = 0xfe6a00; a < 0xfe6b00; a += 4) {
        Wr<u32>(a, static_cast<u32>(g_rng()));
    }
    Wr<s32>(kLitHighest, Pick({0, -1, 1, 2, 3, Rnd(1, 9), Rnd(1, 9), Rnd(10, 120)}));
    Wr<s32>(kLitMoodBase, Pick({Rnd(0, 100), 40, 41, 39, static_cast<int>(g_rng())}));
    Wr<s32>(kLitPopulation, Pick({Rnd(0, 700), 349, 350, -1, static_cast<int>(g_rng())}));
    Wr<s32>(kLitTop, Pick({Rnd(0, 700), static_cast<int>(g_rng())}));
    Wr<u8>(kLitAlways, static_cast<u8>(Pick({0, 0, 0, 1, 255})));
    Wr<u16>(kLitExtraA, static_cast<u16>(Pick({0, 1, 0x100, 0x8000})));
    Wr<s16>(kLitExtraB, static_cast<s16>(Pick({0, 1, -1, 300, -32768})));
    Wr<u32>(kLitCount, static_cast<u32>(g_rng()));
    Wr<u32>(kLitCursor, static_cast<u32>(g_rng()));
    g_sanctuary = RandomAnswer();
    g_science = RandomAnswer();
}

std::vector<u8> g_clean;

void RandomCases()
{
    for (int e = 0; e < 500; ++e) {
        RandomState();
        for (int f : {kMood, kRoom, kCulture}) {
            Against(f, 0);
        }
        for (int k = 0; k < 4; ++k) {
            const int b = Rnd(0, 120);
            Wr<u8>(Bld(b, 0xdb), static_cast<u8>(Pick({0, 1, 14, 15, 16, 32, 33, 34, 254, 255})));
            Wr<s16>(Bld(b, 0x10), static_cast<s16>(Rnd(0, 0xd2)));
            Against(kStep, b);
        }
    }
    // Every type of the jump table and some past it, at the counters around both ends.
    RandomState();
    for (int type = -3; type <= 0xd4; ++type) {
        for (int counter : {0, 1, 14, 15, 16, 32, 33, 34, 255}) {
            Wr<u8>(Bld(77, 0xdb), static_cast<u8>(counter));
            Wr<s16>(Bld(77, 0x10), static_cast<s16>(type));
            Against(kStep, 77);
        }
    }
    Wr<u8>(Bld(3999, 0xdb), 5);
    Wr<s16>(Bld(3999, 0x10), 3);
    Against(kStep, 3999);
}

// --- hand-written cases

void House(s32 n, s16 type, s16 level, s16 people)
{
    Wr<u8>(Bld(n, 0), 1);
    Wr<u8>(Bld(n, 5), 2);
    Wr<s16>(Bld(n, 0x10), type);
    Wr<s16>(Bld(n, 0x12), level);
    Wr<s16>(Bld(n, 0x1c), people);
}

void HandCases()
{
    // The mood, on types whose mood is kept: scores 2, 2, -1 make 3 / 3 = 1; 2, 2, -3 make 1 / 3 = 0.
    Load(g_clean);
    Wr<s32>(kLitHighest, 3);
    for (s32 n = 1; n <= 3; ++n) {
        House(n, 10, 1, 5);
        Wr<u8>(Bld(n, 0x7f), static_cast<u8>(n < 3 ? 1 : 0));
    }
    Check(zr::HousesMoodChange() == 1 && Rd<u8>(Bld(3, 0xcc)) == 1, "houses_mood: scores 2, 2, -1: 1");
    Wr<u8>(Bld(3, 0xcc), 2);
    Check(zr::HousesMoodChange() == 0 && Rd<u8>(Bld(3, 0xcc)) == 3, "houses_mood: scores 2, 2, -3: 1 / 3 is 0");
    Wr<u8>(Bld(1, 0x7f), 0);
    Wr<u8>(Bld(2, 0x7f), 0);
    Wr<u8>(Bld(1, 0xcc), 0);
    Wr<u8>(Bld(2, 0xcc), 1);
    Wr<u8>(Bld(3, 0xcc), 1);
    Wr<s32>(kLitPopulation, 350);
    Check(zr::HousesMoodChange() == -2, "houses_mood: scores -1, -2, -2: -5 / 3 rounded to -2");
    Wr<s32>(kLitPopulation, 349);
    Check(zr::HousesMoodChange() == 0, "houses_mood: a negative average is 0 below 350 people");
    // A plain house: 30 more from the level's column 0xe and (40 - 21) / 2 = 9 more, at most 100.
    Load(g_clean);
    Wr<s32>(kLitHighest, 1);
    House(1, 3, 1, 5);
    Wr<s32>(kLitPopulation, 1000);
    Wr<s32>(kLitMoodBase, 21);
    for (g_salt = 0; ValueOf(1, 14) != 30 || ValueOf(1, 15) > 40 || ValueOf(1, 15) < 0; ++g_salt) {
    }
    g_sanctuary = 0x100;
    Wr<s32>(Bld(1, 0xf4), 50);
    g_calls.clear();
    zr::HousesMoodChange();
    Check(Rd<s32>(Bld(1, 0xf4)) == 89 && g_calls.size() == 3 && g_calls[0].a == static_cast<int>(kLitGod),
          "houses_mood: 50 + 30 + 9 = 89, asked about the god record 0xef5fe0");
    zr::HousesMoodChange();
    Check(Rd<s32>(Bld(1, 0xf4)) == 100, "houses_mood: at most 100");
    g_sanctuary = 1;
    zr::HousesMoodChange();
    Check(Rd<s32>(Bld(1, 0xf4)) == 80, "houses_mood: 20 less with the sanctuary");

    // The room: a type 9 house asks for the next level.
    Load(g_clean);
    Wr<s32>(kLitHighest, 6);
    House(4, 9, 2, 7);
    Wr<s16>(Bld(4, 0x20), 1);
    House(6, 2, 2, 8);
    Wr<s16>(Bld(6, 0x20), 1);
    Wr<u8>(Bld(6, 0x85), 1);
    for (g_salt = 0; ValueOf(3, 17) != 50; ++g_salt) {
    }
    const int walked = zr::HousesRoomRefresh();
    Check(walked == 2 && Rd<s32>(kLitCursor) == 2 && Rd<s16>(Bld(4, 0x1e)) == 43 && Rd<s16>(Bld(4, 0x22)) == 7 &&
              Rd<s16>(Bld(6, 0x1e)) == 0 && Rd<s16>(Bld(6, 0x22)) == 8 && Rd<s32>(kLitHold) == 58 &&
              Rd<s32>(kLitRoom) == 43,
          "houses_room: type 9 holds the next level's 50 (43 free), +0x85 only the 8 it has");

    // The culture points of the two kinds of map.
    Load(g_clean);
    Wr<s32>(kLitHighest, 2);
    Wr<u8>(Bld(2, 0), 1);
    Wr<s16>(Bld(2, 0x10), 0x7d);
    Wr<u8>(Bld(2, 0x6d), 1);
    Wr<u8>(Bld(2, 0x78), 9);
    g_science = 0;
    int r = zr::HousesCulturePoints();
    Check(r == 2 && Rd<u8>(Bld(2, 0x80)) == 15 && Rd<u8>(Bld(2, 0x81)) == 1,
          "houses_culture: +0x6d gives 15 where science_names answers no");
    g_science = 1;
    Wr<u16>(kLitExtraA, 1);
    Wr<s16>(kLitExtraB, 1);
    zr::HousesCulturePoints();
    Check(Rd<u8>(Bld(2, 0x80)) == 30, "houses_culture: 20 where it answers yes, 10 more with 0xfeaed0 and 0xfeaed2");

    // The counter.
    Load(g_clean);
    House(300, 3, 4, 10);
    Wr<u8>(Bld(300, 0xdb), 4);
    r = zr::BuildingDbCounterStep(300);
    Check(r == static_cast<int>((300u * 35u & 0xffffff00u) | 5u) && Rd<u8>(Bld(300, 0xdb)) == 5,
          "bld_db_step: 4 to 5; eax 300 * 35 with 5 in al");
    Wr<u8>(Bld(300, 0xdb), 15);
    Wr<s32>(kLitPopulation, 100);
    for (g_salt = 0; ValueOf(4, 17) != 32; ++g_salt) {
    }
    r = zr::BuildingDbCounterStep(300);
    Check(r == 105 && Rd<u8>(Bld(300, 0xdb)) == 0 && Rd<s16>(Bld(300, 0x1c)) == 15 && Rd<s16>(Bld(300, 0x1e)) == 17,
          "bld_db_step: 16 in a house of 10 of 32: 5 move in, the counter 0");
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
        {kMood, 0x566f20, {0x51, 0x53, 0x55, 0x57, 0x8b, 0x3d, 0x68, 0x6a}, 0, 42, 2, {kLitSanctFn, kLitValueFn}, {}},
        {kRoom, 0x4860a0, {0xe8, 0x7b, 0x0c, 0x0e, 0x00, 0xe8, 0xa6, 0xff}, 0, 12, 5, {kLitValueFn},
         {kLitClearFn, kLitFillFn}},
        {kCulture, 0x484de0, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x57, 0xbf, 0x01}, 0, 38, 1, {kLitScienceFn}, {}},
        {kStep, 0x4e8d80, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x32, 0xd2}, 1, 16, 4, {kLitValueFn, kLitAddFn}, {}},
    };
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
    WriteJump(kLitValueFn, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(kLitSanctFn, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(kLitScienceFn, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kLitAddFn, reinterpret_cast<const void *>(&FakeAdd));
    WriteJump(kLitClearFn, reinterpret_cast<const void *>(&FakeClear));
    WriteJump(kLitFillFn, reinterpret_cast<const void *>(&FakeFill));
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
