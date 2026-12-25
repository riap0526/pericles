// Offline test of games/zeus/reimpl/city/income_and_tax: the month's tax (0x488250), the trade's income (0x518e40),
// the city's income (0x518ff0) and its two ratios (0x5194d0, 0x519550, 0x519590), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with fake callees
// (no game, no DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// Every callee is recorded (which, this, its arguments, in order) and answers by its arguments: the answers that are
// tested in al only have upper bits, 0x4e5ef0 gives other numbers than the game's 25 (0 too, where the original
// checks), 0x4f7b20 writes two different numbers through its pointers, and 0x518ff0 answers by the table as it finds
// it. In some states the callees also change what the original reads again after the call. Hand-written cases with
// the answer and the memory as literals; random states against a model written from the disassembly (its divisions
// with the original's magic numbers): the answer (all of eax), all the memory, the callees' calls, and every byte that
// changed one the registration declares. Every branch mark reached. This checks our code against our reading of the
// original; that it is the same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/city/income_and_tax.h"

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
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingMax = 0x91ebf8;
constexpr DWORD kLitStorages = 0x9214f8, kLitStorageSize = 0x10c, kLitStorageMax = 0x91ebf0;
constexpr DWORD kLitCities = 0x8fbac0, kLitCitySize = 0x23c;
constexpr DWORD kLitRate = 0xfe6a60, kLitTreasury = 0xfe6a64, kLitDifficulty = 0xf2a988, kLitPercent = 0x5f7f1c;
constexpr DWORD kLitTiles = 0xc9b4e8, kLitLevels = 0xfe90e4, kLitTable = 0xf9fa58, kLitCrops = 0xfe930e;
constexpr DWORD kLitCity = 0xfe6a58;

constexpr DWORD kLow = 0x430000, kHigh = 0x1000000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;
char g_debug[200] = "";

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::printf("     in the call (function, argument): %s\n", g_debug);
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
void Add(DWORD address, u32 v)
{
    Wr<u32>(address, Rd<u32>(address) + v);
}
DWORD Bld(s32 n, DWORD field)
{
    return kLitBuildings + static_cast<u32>(n) * kLitBuildingSize + field;
}
DWORD Sto(s32 n, DWORD field)
{
    return kLitStorages + static_cast<u32>(n) * kLitStorageSize + field;
}

std::mt19937 g_rng(488250u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Any()
{
    return static_cast<int>(g_rng());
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
    DWORD who;
    u32 self;
    int a, b;
    bool operator==(const Call &o) const
    {
        return who == o.who && self == o.self && a == o.a && b == o.b;
    }
};
std::vector<Call> g_calls;
u32 g_salt = 0;
bool g_meddle = false; // the callees also change what is read again after them
s32 g_const = 25;      // 0x4e5ef0's answer
s32 g_people = 25;     // 0x519520's answer
bool g_plain = false;  // small answers, for the cases written by hand

u32 Hash(u32 a, u32 b)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    return h ^ (h >> 12);
}
u32 Raw(void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}

int __cdecl FakeValue(int level, int column)
{
    g_calls.push_back({0x433d80, 0, level, column});
    if (g_plain) {
        return level + 1;
    }
    if (g_meddle) {
        Add(kLitRate, 1);
        if (Hash(static_cast<u32>(level), 5) % 40u == 0) {
            Add(kLitBuildingMax, ~0u);
        }
        // The levels, which are read before and after it (0 .. 19 still), and the people, read after it. It is not told
        // which house it is asked for, so it changes the first 60.
        for (s32 n = 1; n <= 60; ++n) {
            Wr<s16>(Bld(n, 0x12), static_cast<s16>((Rd<s16>(Bld(n, 0x12)) + 7) % 20));
            Wr<s16>(Bld(n, 0x1c), static_cast<s16>(Rd<s16>(Bld(n, 0x1c)) ^ 1));
        }
    }
    const u32 h = Hash(static_cast<u32>(level), static_cast<u32>(column));
    return static_cast<int>(h % 9u == 0 ? h : h % 400u);
}
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({0x433d50, 0, type, kind});
    if (g_meddle) { // the workers were read before
        for (s32 n = 0; n < 8; ++n) {
            Add(Bld(n, 0x40), 0x7000);
        }
    }
    return static_cast<int>(Hash(static_cast<u32>(type), static_cast<u32>(kind)));
}
int __cdecl FakeTrade(int table)
{
    g_calls.push_back({0x518e40, 0, table, 0});
    if (table != 0) {
        for (u32 good = 1; good <= 8; ++good) {
            Add(static_cast<u32>(table) + good * 20 + 0x10, g_plain ? good : Hash(good, 77) % 5000u);
        }
    }
    if (g_meddle) { // the counts, their averages' sums and the buildings in use are read after it
        for (const DWORD a : {0x91eacc, 0x91ead0, 0x91ead4, 0x91ead8, 0x91eb28, 0x91eb78, 0x782be0, 0xfeb1c0, 0xfeb1cc,
                              0xfeb50c, 0x91ebf8}) {
            Add(a, 1);
        }
    }
    return g_plain ? 1000 : static_cast<int>(Hash(1, 2) % 100000u);
}
int __thiscall FakeCount(void *self, int kind, int sub, int outHundred, int outCount)
{
    g_calls.push_back({0x4f7b20, Raw(self), kind, sub});
    const u32 h = Hash(static_cast<u32>(kind), static_cast<u32>(sub));
    auto *hundred = reinterpret_cast<u32 *>(static_cast<std::uintptr_t>(static_cast<u32>(outHundred)));
    auto *count = reinterpret_cast<u32 *>(static_cast<std::uintptr_t>(static_cast<u32>(outCount)));
    *hundred = 0x5a5a0000u + h % 99u;
    *count = g_plain ? 6u : (h % 7u == 0 ? h : h % 30u);
    if (g_meddle) {
        Add(0x91eb28, 2);
        Add(0x91ead8, 3);
        Add(0xfe91ac, 1);
    }
    return static_cast<int>(h);
}
int __thiscall FakeFarm(void *self, int building)
{
    g_calls.push_back({0x4a9680, Raw(self), building, 0});
    const s32 type = Rd<s16>(Bld(building, 0x10));
    const bool farm = (type >= 0x1f && type <= 0x21) || type == 0x23 || type == 0x24 || type == 0xd9;
    return static_cast<int>((Hash(static_cast<u32>(building), 3) & 0xffffff00u) | (farm ? 1u : 0u));
}
int __thiscall FakeField(void *self, int building)
{
    g_calls.push_back({0x4ab100, Raw(self), building, 0});
    const s32 type = Rd<s16>(Bld(building, 0x10));
    const bool field = type >= 0x1f && type <= 0x21;
    return static_cast<int>((Hash(static_cast<u32>(building), 4) & 0xffffff00u) | (field ? 1u : 0u));
}
int __thiscall FakeYield(void *self, int building, int whole)
{
    g_calls.push_back({0x4a9720, Raw(self), building, whole});
    if (g_plain) {
        return 5;
    }
    if (g_meddle) { // the crop was read before
        Wr<u8>(Bld(building, 0x43), static_cast<u8>(Rd<u8>(Bld(building, 0x43)) + 5));
        if (Hash(static_cast<u32>(building), 9) % 60u == 0) {
            Add(kLitBuildingMax, ~0u);
        }
    }
    const u32 h = Hash(static_cast<u32>(building), 6);
    return static_cast<int>(h % 5u == 0 ? h : h % 40u);
}
int __cdecl FakeConst()
{
    g_calls.push_back({0x4e5ef0, 0, 0, 0});
    if (g_meddle) { // the dwords multiplied are read after it
        for (u32 good = 1; good <= 8; ++good) {
            Add(kLitTable + good * 20 + 4, 11);
            Add(kLitTable + good * 20 + 0x10, 13);
        }
        Add(kLitTable + 0x1e4, 17);
    }
    return g_const;
}
int __cdecl FakePeopleQuarter()
{
    g_calls.push_back({0x519520, 0, 0, 0});
    return g_people;
}
int __cdecl FakeBuildingCost()
{
    g_calls.push_back({0x518fa0, 0, 0, 0});
    return g_plain ? 40 : static_cast<int>(Hash(8, 8) % 60000u);
}
int __cdecl FakeCity(int table)
{
    g_calls.push_back({0x518ff0, 0, table, 0});
    u32 found = 0; // the table as it is now: cleared first, or not
    for (u32 i = 0; i < 181; ++i) {
        found = found * 31u + Rd<u32>(kLitTable + i * 4);
    }
    if (table != 0) {
        Wr<u32>(static_cast<u32>(table) + 0x18, 1234);
    }
    return g_plain ? 540 : static_cast<int>(Hash(found, static_cast<u32>(table)) % 900000u);
}
int __cdecl FakeFull()
{
    g_calls.push_back({0x5194d0, 0, 0, 0});
    return static_cast<int>(Hash(Rd<u32>(kLitCity + 0x2c90), Rd<u32>(kLitCity + 0x2c94)));
}
int __cdecl FakePeople() // answers by the first ratio, already put away
{
    g_calls.push_back({0x519550, 0, 0, 0});
    return static_cast<int>(Hash(Rd<u32>(kLitCity + 0x2c90), 12));
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {0x5f7f00, 0x5f7f60},                                   // the difficulties' percents
    {0x782be0, 0x782be4},
    {0x8fbac0 - 5 * kLitCitySize, 0x8fbac0 + 40 * kLitCitySize},
    {0x91ea00, 0x91ec00},
    {kLitStorages, kLitBuildings + 4000 * kLitBuildingSize}, // the storage records and the buildings after them
    {kLitTiles, kLitTiles + 52000},
    {0xf2a988, 0xf2a98c},
    {0xf9fa00, 0xfa1000},
    {0xfe6a00, 0xfeb600},
};

std::vector<u8> Save()
{
    std::vector<u8> v;
    v.reserve(1600000);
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
    if (a == b) {
        return 0;
    }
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

enum Fn { kTax, kTrade, kIncome, kFull, kPeople, kBoth, kFns };
const ri::Replaced *Reg(int f)
{
    switch (f) {
    case kTax: return &zr::kHouseTaxMonth;
    case kTrade: return &zr::kTradeIncomeEstimate;
    case kIncome: return &zr::kCityIncomeEstimate;
    case kFull: return &zr::kIncomeRatioFull;
    case kPeople: return &zr::kIncomeRatioPeople;
    default: return &zr::kIncomeRatiosRefresh;
    }
}
const char *const kNames[kFns] = {"house_tax_month", "trade_income", "city_income", "income_ratio_full",
                                  "income_ratio_ppl", "income_ratios"};
void *CityObject()
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(kLitCity));
}

int Ours(int f, int table)
{
    switch (f) {
    case kTax: return zr::HouseTaxMonth();
    case kTrade: return zr::TradeIncomeEstimate(table);
    case kIncome: return zr::CityIncomeEstimate(table);
    case kFull: return zr::IncomeRatioFull();
    case kPeople: return zr::IncomeRatioPeople();
    default: return zr::IncomeRatiosRefresh(CityObject());
    }
}

// --- the models, from the disassembly

// The high half of the product with the magic number, shifted with its sign; the sign bit added.
u32 Magic(u32 magic, int shift, u32 v)
{
    const s64 product = static_cast<s64>(static_cast<s32>(magic)) * static_cast<s32>(v);
    const s32 high = static_cast<s32>(product >> 32) >> shift;
    return static_cast<u32>(high) + (static_cast<u32>(high) >> 31);
}
u32 By100(u32 v)
{
    return Magic(0x51eb851fu, 5, v);
}
u32 By10(u32 v)
{
    return Magic(0x66666667u, 2, v);
}
u32 By12(u32 v)
{
    return Magic(0x2aaaaaabu, 1, v);
}

int ModelTax()
{
    // The groups: [high][missed], people and tax.
    const DWORD people[2][2] = {{0xfe9678, 0xfe9680}, {0xfe967c, 0xfe9684}};
    const DWORD taxes[2][2] = {{0xfe96ac, 0xfe96b0}, {0xfe96b4, 0xfe96b8}};
    for (int h = 0; h < 2; ++h) {
        for (int m = 0; m < 2; ++m) {
            Wr<u32>(people[h][m], 0);
            Wr<u32>(taxes[h][m], 0);
        }
    }
    std::memset(Mem(kLitLevels), 0, 80);
    u32 rate = Rd<u32>(kLitRate);
    for (s32 n = 1; n <= Rd<s32>(kLitBuildingMax); ++n) {
        if (Rd<u8>(Bld(n, 0)) != 1 || Rd<u8>(Bld(n, 5)) == 0) {
            continue;
        }
        const s16 level = Rd<s16>(Bld(n, 0x12)); // 0x4882ca: low or high, and the callee's argument
        const int h = level >= 9 ? 1 : 0;
        u32 each = static_cast<u32>(FakeValue(level, 0x12));
        if (Rd<u8>(Bld(n, 0x86)) != 0) {
            each = By100((each + each * 10) * 10);
        }
        const u32 count = static_cast<u32>(static_cast<s32>(Rd<s16>(Bld(n, 0x1c))));
        const s16 again = Rd<s16>(Bld(n, 0x12)); // 0x48830b: the place its people are counted in
        Add(kLitLevels + static_cast<u32>(again) * 4, count);
        rate = Rd<u32>(kLitRate);
        const int missed = Rd<u8>(Bld(n, 0x4e)) == 0 ? 1 : 0;
        Add(people[h][missed], count);
        u32 tax = count * each;
        if (!missed) {
            tax *= 2;
            if (Rd<u8>(Bld(n, 0x84)) != 0) {
                tax *= 4;
                Wr<u8>(Bld(n, 0x84), 0);
            }
            u32 factor = 0;
            if (rate != 0) {
                const s32 d = Rd<s8>(kLitTiles + Rd<u32>(Bld(n, 0xc)));
                const struct {
                    s32 above;
                    u32 more;
                } steps[] = {{80, 30}, {60, 25}, {40, 20}, {20, 15}, {10, 10}, {-129, 0}};
                for (const auto &s : steps) {
                    if (d > s.above) {
                        factor = rate * 10 + s.more;
                        break;
                    }
                }
            }
            Add(Bld(n, 0x88), By10(Rd<u32>(kLitPercent + Rd<u32>(kLitDifficulty) * 4) * factor * tax));
        }
        Add(taxes[h][missed], tax);
    }
    const u32 percent = Rd<u32>(kLitPercent + Rd<u32>(kLitDifficulty) * 4);
    u32 month[2][2];
    for (int h = 0; h < 2; ++h) {
        for (int m = 0; m < 2; ++m) {
            month[h][m] = By100(By100(rate * Rd<u32>(taxes[h][m])) * percent);
        }
    }
    Add(0xfe9698, month[1][0]);
    Add(0xfe9694, month[0][0]);
    Add(0xfe96a0, month[1][1]);
    Add(0xfe969c, month[0][1]);
    Add(kLitTreasury, month[1][0] + month[0][0]);
    const u32 taken = Rd<u32>(0xfe967c) + Rd<u32>(0xfe9678);
    const s32 all = static_cast<s32>(taken + Rd<u32>(0xfe9680) + Rd<u32>(0xfe9684));
    if (all == 0) {
        Wr<u32>(0xfe9690, 0);
        return Rd<s32>(0xfe967c);
    }
    const s32 share = static_cast<s32>(static_cast<s64>(static_cast<s32>(taken * 100)) / all);
    Wr<s32>(0xfe9690, share);
    return share;
}

int ModelTrade(int table)
{
    u32 total = 0;
    for (s32 n = 0; n <= Rd<s32>(kLitStorageMax); ++n) {
        if (Rd<u8>(Sto(n, 8)) == 0) {
            continue;
        }
        const s32 b = Rd<s16>(Sto(n, 4));
        const u8 state = Rd<u8>(Bld(b, 0));
        const s16 type = Rd<s16>(Bld(b, 0x10));
        if ((state != 1 && state != 3) || (type != 0x3e && type != 0x3d)) {
            continue;
        }
        const s32 main = type == 0x3e ? b : Rd<s16>(Bld(b, 0x38));
        const s16 workers = Rd<s16>(Bld(main, 0x40));
        if (type == 0x3d) {
            FakeCost(Rd<s16>(Bld(main, 0x10)), 5);
        }
        if (workers < 1) {
            continue;
        }
        const s32 city = Rd<s16>(Bld(b, 0x12));
        for (u32 good = 1; good < 9; ++good) {
            if (Rd<u8>(Sto(n, 0xc4 + good)) != 5) {
                continue;
            }
            const u32 buys = Rd<u8>(kLitCities + static_cast<u32>(city) * kLitCitySize + 0x60 + good);
            const s32 month = static_cast<s32>(By12(buys * 100));
            const s32 stock = Rd<s16>(Sto(n, 0x34 + good * 2));
            const u32 sold = static_cast<u32>(stock < month ? stock : month);
            total += sold;
            if (table != 0) {
                Add(static_cast<u32>(table) + good * 20 + 0x10, sold);
            }
        }
    }
    return static_cast<int>(total);
}

// A count times its average (0xfa without a divisor).
u32 ModelWorkers(DWORD count, DWORD by, DWORD sum, u32 row, u32 at)
{
    const u32 n = Rd<u32>(count);
    if (n == 0) {
        return 0;
    }
    const s32 divisor = Rd<s32>(by);
    const s32 average = divisor == 0 ? 250 : static_cast<s32>(static_cast<s64>(Rd<s32>(sum)) / divisor);
    const u32 v = n * static_cast<u32>(average);
    if (row != 0) {
        Wr<u32>(row + at, n);
        Wr<u32>(row + at + 4, v);
    }
    return v;
}
u32 ModelCapped(u32 year, u32 most, u32 places, u32 row, u32 at)
{
    const u32 v = By12(static_cast<s32>(year) < static_cast<s32>(most) ? year : most);
    if (row != 0) {
        Wr<u32>(row + at, places);
        Wr<u32>(row + at + 4, v);
    }
    return v;
}
u32 ModelCount(int kind, int sub)
{
    u32 hundred = 0, count = 0;
    FakeCount(reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xf0e4c8u)), kind, sub,
              static_cast<int>(Raw(&hundred)), static_cast<int>(Raw(&count)));
    return count;
}
u32 ModelShare(u32 at)
{
    const s32 whole = FakeConst();
    return static_cast<u32>(100 / whole) * Rd<u32>(at);
}

int ModelIncome(int table)
{
    const u32 t = static_cast<u32>(table);
    void *const fields = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xdb68aau));
    u32 total = static_cast<u32>(FakeTrade(table));
    total += ModelWorkers(0x91ead4, 0xfeb1bc, 0xfeb1c0, t, 0x3c);
    if (Rd<u32>(0x91eb28) != 0) {
        const u32 count = ModelCount(0x4c, 3) + Rd<u32>(0xfe91ac);
        const u32 places = Rd<u32>(0x91eb28);
        total += ModelCapped(count * 200, places * 1400, places, t, 0x1e0);
    }
    total += ModelWorkers(0x91ead0, 0xfeb1c8, 0xfeb1cc, t, 0x28);
    total += ModelWorkers(0x91eacc, 0xfeb508, 0xfeb50c, t, 0x14);
    if (Rd<u32>(0x91ead8) != 0) {
        const u32 count = ModelCount(0x32, -1);
        const u32 places = Rd<u32>(0x91ead8);
        total += ModelCapped(count * 100, places * 800, places, t, 0x50);
    }
    if (Rd<u32>(0x91eb78) != 0) {
        const u32 places = Rd<u32>(0x782be0);
        total += ModelCapped(Rd<u32>(0x91eb78) * 100, places * 800, places, t, 0xa0);
    }
    for (s32 n = 1; n <= Rd<s32>(kLitBuildingMax); ++n) {
        if (Rd<u8>(Bld(n, 0)) != 1 || (FakeFarm(fields, n) & 0xff) == 0 || (FakeField(fields, n) & 0xff) == 0) {
            continue;
        }
        const u32 crop = Rd<u8>(Bld(n, 0x43));
        if (Rd<u16>(kLitCrops + crop * 2) != 0) {
            continue;
        }
        const u32 income = By10(static_cast<u32>(FakeYield(fields, n, 0)) * 64);
        total += income;
        if (t != 0) {
            Add(t + crop * 20, 1);
            Add(t + crop * 20 + 4, income);
        }
    }
    for (u32 good = 1; t != 0 && good <= 8; ++good) {
        const u32 row = t + good * 20;
        Wr<u32>(row + 8, ModelShare(row + 4));
        Wr<u32>(row + 12, ModelShare(row + 16));
        if (good == 3) {
            Wr<u32>(t + 0x1e8, ModelShare(t + 0x1e4));
        }
    }
    return static_cast<int>(total);
}

int ModelRatio(u32 income, u32 cost, s32 whole)
{
    return static_cast<int>(static_cast<s64>(static_cast<s32>((income - cost) * 100)) / whole);
}

int Model(int f, int table)
{
    switch (f) {
    case kTax: return ModelTax();
    case kTrade: return ModelTrade(table);
    case kIncome: return ModelIncome(table);
    case kFull: {
        std::memset(Mem(kLitTable), 0, 720);
        const u32 income = static_cast<u32>(FakeCity(static_cast<int>(kLitTable)));
        const s32 whole = FakeConst();
        return whole == 0 ? 0 : ModelRatio(income, static_cast<u32>(FakeBuildingCost()), whole);
    }
    case kPeople: {
        const s32 whole = FakePeopleQuarter();
        const u32 income = static_cast<u32>(FakeCity(0));
        const u32 cost = static_cast<u32>(FakeBuildingCost());
        return whole == 0 ? 0 : ModelRatio(income, cost, whole);
    }
    default:
        Wr<s32>(0xfe96e8, FakeFull());
        Wr<s32>(0xfe96ec, FakePeople());
        return Rd<s32>(0xfe96ec);
    }
}

// --- one call against the model

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

int RunOurs(int f, int table)
{
    const ri::Replaced &reg = *Reg(f);
    ri::BranchProbe probe(reg.branches.count);
    const int r = Ours(f, table);
    std::vector<long> &t = g_marks[f];
    t.resize(static_cast<std::size_t>(reg.branches.count), 0);
    for (int k = 0; k < reg.branches.count; ++k) {
        t[static_cast<std::size_t>(k)] += probe.Count(k);
    }
    g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    return r;
}

bool Against(int f, int table)
{
    std::snprintf(g_debug, sizeof g_debug, "%s (0x%x)", kNames[f], static_cast<unsigned>(table));
    const std::vector<u8> before = Save();
    g_calls.clear();
    const int want = Model(f, table);
    const std::vector<u8> wantMemory = Save();
    const std::vector<Call> wantCalls = g_calls;
    Load(before);
    g_calls.clear();
    const int got = RunOurs(f, table);
    const std::vector<u8> gotMemory = Save();
    const DWORD differs = Differs(wantMemory, gotMemory, nullptr);
    // What meddling callees write is not declared.
    const DWORD undeclared = g_meddle ? 0 : Differs(before, gotMemory, Reg(f));
    const bool ok = got == want && differs == 0 && undeclared == 0 && g_calls == wantCalls;
    ++g_compared;
    if (!ok) {
        ++g_wrong;
        if (g_wrong <= 10) {
            std::printf("FAIL %s: ours 0x%x, model 0x%x; memory differs at 0x%lx; undeclared 0x%lx; "
                        "calls %zu / %zu%s\n",
                        g_debug, static_cast<unsigned>(got), static_cast<unsigned>(want),
                        static_cast<unsigned long>(differs), static_cast<unsigned long>(undeclared), g_calls.size(),
                        wantCalls.size(), g_calls == wantCalls ? "" : " (not the same)");
        }
    }
    Load(before);
    return ok;
}

// --- the states

int Divisor() // no -1: 0x80000000 / -1 faults in both
{
    const int v = Pick({0, Rnd(1, 40), Rnd(1, 3000), Rnd(-50, -2), Any()});
    return v == -1 ? 1 : v;
}

void RandomState()
{
    const bool wild = Rnd(0, 3) == 0;
    for (s32 i = 0; i < 4000; ++i) {
        const int kind = Rnd(0, 9);
        Wr<u8>(Bld(i, 0), static_cast<u8>(Rnd(0, 6) ? 1 : Pick({0, 2, 3, 3, 255})));
        // Houses, burnt ones that keep +5 and the level, fields, trade posts and piers, anything.
        int type = Rnd(0, 220);
        int size = Rnd(0, 5) ? 0 : 1;
        if (kind < 4) {
            type = Rnd(2, 14);
            size = Rnd(0, 7) ? Rnd(1, 4) : 0;
        }
        else if (kind == 4) {
            type = 0xa9;
            size = 1;
        }
        else if (kind < 7) {
            type = Pick({0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9});
        }
        else if (kind < 9) {
            type = Pick({0x3d, 0x3e});
        }
        Wr<u8>(Bld(i, 5), static_cast<u8>(size));
        Wr<s16>(Bld(i, 0x10), static_cast<s16>(type));
        Wr<s16>(Bld(i, 0x12), static_cast<s16>(Rnd(0, 19)));
        Wr<u32>(Bld(i, 0xc), static_cast<u32>(Rnd(0, 51983)));
        Wr<s16>(Bld(i, 0x1c), static_cast<s16>(wild ? Rnd(-32768, 32767) : Rnd(0, 120)));
        Wr<s16>(Bld(i, 0x38), static_cast<s16>(Rnd(0, 3) ? Rnd(0, 200) : Rnd(0, 7)));
        Wr<s16>(Bld(i, 0x40), static_cast<s16>(Pick({0, Rnd(1, 30), Rnd(1, 30), Rnd(-32768, -1), 1})));
        Wr<u8>(Bld(i, 0x43), static_cast<u8>(Rnd(0, 1) ? Rnd(0, 12) : Rnd(0, 255)));
        Wr<u8>(Bld(i, 0x4e), static_cast<u8>(Rnd(0, 2) ? Rnd(1, 255) : 0));
        Wr<u8>(Bld(i, 0x84), static_cast<u8>(Rnd(0, 2) ? 0 : Rnd(1, 255)));
        Wr<u8>(Bld(i, 0x86), static_cast<u8>(Rnd(0, 1) ? 0 : Rnd(1, 255)));
        Wr<u32>(Bld(i, 0x88), static_cast<u32>(Any()));
    }
    for (u32 k = 0; k < 52000; ++k) {
        Wr<s8>(kLitTiles + k, static_cast<s8>(Rnd(0, 2) ? Rnd(-20, 100) : Pick({10, 11, 20, 21, 40, 41, 60, 61, 80, 81,
                                                                               -128, 127, 0})));
    }
    for (s32 i = 0; i < 199; ++i) { // the records before the buildings
        Wr<u8>(Sto(i, 8), static_cast<u8>(Rnd(0, 4) ? Pick({1, 1, 255}) : 0));
        Wr<s16>(Sto(i, 4), static_cast<s16>(Rnd(0, 3999)));
        for (u32 good = 0; good < 12; ++good) {
            Wr<u8>(Sto(i, 0xc4 + good), static_cast<u8>(Rnd(0, 1) ? 5 : Rnd(0, 7)));
            Wr<s16>(Sto(i, 0x34 + good * 2), static_cast<s16>(wild ? Rnd(-32768, 32767) : Rnd(0, 1500)));
        }
    }
    for (DWORD a = kLitCities - 5 * kLitCitySize; a < kLitCities + 40 * kLitCitySize; ++a) {
        Wr<u8>(a, static_cast<u8>(Rnd(0, 255)));
    }
    for (DWORD a = 0xf9fa00; a < 0xfa1000; a += 4) {
        Wr<u32>(a, static_cast<u32>(Any()));
    }
    for (DWORD a = 0xfe6a00; a < 0xfeb600; a += 4) {
        Wr<u32>(a, static_cast<u32>(Any()));
    }
    for (u32 crop = 0; crop < 256; ++crop) {
        Wr<u16>(kLitCrops + crop * 2, static_cast<u16>(Rnd(0, 2) ? 0 : Pick({1, 0x100, 0xffff})));
    }
    for (u32 i = 0; i < 8; ++i) {
        Wr<u32>(kLitPercent + i * 4, static_cast<u32>(wild ? Any() : Rnd(20, 200)));
    }
    Wr<u32>(kLitDifficulty, static_cast<u32>(Rnd(0, 4)));
    Wr<u32>(kLitRate, static_cast<u32>(Pick({0, Rnd(1, 25), Rnd(1, 25), wild ? Any() : 9})));
    Wr<s32>(kLitBuildingMax, Pick({0, -3, 1, Rnd(1, 60), Rnd(1, 60), Rnd(1, 400), Rnd(1, 400), 3999}));
    Wr<s32>(kLitStorageMax, Pick({-1, -2, 0, Rnd(1, 40), Rnd(1, 40), 198}));
    for (const DWORD a : {0x91eacc, 0x91ead0, 0x91ead4, 0x91ead8, 0x91eb28, 0x91eb78, 0x782be0}) {
        Wr<s32>(a, Pick({0, Rnd(1, 9), Rnd(1, 9), Rnd(1, 60), wild ? Any() : 3}));
    }
    Wr<s32>(0xfe91ac, Pick({0, Rnd(0, 20), wild ? Any() : 2}));
    for (const DWORD a : {0xfeb1bc, 0xfeb1c8, 0xfeb508}) {
        Wr<s32>(a, Divisor());
        Wr<s32>(a + 4, Pick({Rnd(0, 9000), Any()}));
    }
}

void RandomCases()
{
    for (int e = 0; e < 160; ++e) {
        RandomState();
        g_salt = static_cast<u32>(e) + 1000u;
        g_meddle = e % 4 == 3;
        for (int i = 0; i < 2; ++i) {
            Against(kTax, 0);
            Wr<s32>(kLitBuildingMax, Pick({Rnd(1, 60), Rnd(1, 400)}));
            Wr<s32>(kLitRate, Pick({0, Rnd(1, 25), Rnd(1, 25)}));
        }
        for (const int table : {0, static_cast<int>(kLitTable)}) {
            Against(kTrade, table);
            Wr<s32>(kLitBuildingMax, Pick({0, -2, Rnd(1, 60), Rnd(1, 60), Rnd(1, 400)}));
            g_const = Pick({25, 7, -3, 1000, 1, -100, 33});
            Against(kIncome, table);
        }
        g_const = Pick({25, 25, 0, 7, -3, 100});
        g_people = Pick({25, 0, Rnd(1, 5000), Rnd(-5000, -2)});
        Against(kFull, 0);
        Against(kPeople, 0);
        Against(kBoth, 0);
        ++g_salt;
    }
    g_meddle = false;
}

// --- hand-written cases

std::vector<u8> g_clean;

void House(s32 n, s16 type, s16 level, s16 people, u8 visited)
{
    Wr<u8>(Bld(n, 0), 1);
    Wr<u8>(Bld(n, 5), 1);
    Wr<s16>(Bld(n, 0x10), type);
    Wr<s16>(Bld(n, 0x12), level);
    Wr<s16>(Bld(n, 0x1c), people);
    Wr<u8>(Bld(n, 0x4e), visited);
    Wr<u32>(Bld(n, 0xc), static_cast<u32>(n));
}

void HandCases()
{
    g_plain = true;
    // The tax: a level's rate is the level + 1 here; the tax rate 10, the difficulty 100 percent.
    Load(g_clean);
    Wr<u32>(kLitRate, 10);
    Wr<u32>(kLitDifficulty, 2);
    Wr<u32>(kLitPercent + 8, 100);
    Wr<s32>(kLitBuildingMax, 4);
    Wr<u32>(kLitTreasury, 5000);
    House(1, 4, 2, 50, 7); // 50 * 3 * 2 = 300; desirability 81: 130 * 100 * 300 / 10 = 390000
    Wr<s8>(kLitTiles + 1, 81);
    House(2, 0xa9, 9, 0, 1); // burnt down: nobody, but its level still counted (as of a high level)
    House(3, 12, 10, 20, 0); // missed: 20 * 11 = 220
    House(4, 5, 4, 10, 1);   // 10 * (5 * 110 / 100) * 2 * 4 = 400; desirability 10: 100 * 100 * 400 / 10
    Wr<u8>(Bld(4, 0x84), 1);
    Wr<u8>(Bld(4, 0x86), 1);
    Wr<s8>(kLitTiles + 4, 10);
    g_calls.clear();
    int r = zr::HouseTaxMonth();
    // Low: 700 * 10 / 100 = 70 taken; high missed: 22; 60 of 80 people: 75 percent.
    Check(r == 75 && Rd<s32>(0xfe9690) == 75 && Rd<s32>(kLitTreasury) == 5070 && Rd<s32>(0xfe9694) == 70 &&
              Rd<s32>(0xfe9698) == 0 && Rd<s32>(0xfe96a0) == 22 && Rd<s32>(0xfe969c) == 0,
          "house_tax_month: 70 taken, 22 missed, 60 of 80 people: 75 percent");
    Check(Rd<s32>(0xfe96ac) == 700 && Rd<s32>(0xfe96b8) == 220 && Rd<s32>(0xfe9678) == 60 && Rd<s32>(0xfe9684) == 20 &&
              Rd<s32>(kLitLevels + 8) == 50 && Rd<s32>(kLitLevels + 40) == 20 && Rd<s32>(kLitLevels + 16) == 10,
          "house_tax_month: the month's people and tax, the people of the levels");
    Check(Rd<s32>(Bld(1, 0x88)) == 390000 && Rd<s32>(Bld(4, 0x88)) == 400000 && Rd<u8>(Bld(4, 0x84)) == 0 &&
              Rd<s32>(Bld(3, 0x88)) == 0,
          "house_tax_month: +0x88 of the visited houses; +0x84 cleared");
    Check(g_calls.size() == 4 && g_calls[1] == Call{0x433d80, 0, 9, 0x12},
          "house_tax_month: a burnt house (type 0xa9, +5 still 1) is asked for its level's tax too");
    Load(g_clean);
    Wr<s32>(kLitBuildingMax, 3);
    House(1, 12, 9, 30, 1);
    House(2, 12, 10, 5, 1);
    House(3, 4, 0, -35, 0);
    Wr<s32>(0xfe9690, 9);
    r = zr::HouseTaxMonth();
    Check(r == 35 && Rd<s32>(0xfe9690) == 0,
          "house_tax_month: the four counts add up to 0: the share 0, eax 0xfe967c's 35");
    bool levels = true;
    for (s16 level = 0; level < 20; ++level) {
        Load(g_clean);
        Wr<s32>(kLitBuildingMax, 1);
        House(1, 4, level, 7, 1);
        zr::HouseTaxMonth();
        for (s16 k = 0; k < 20; ++k) {
            levels = levels && Rd<s32>(kLitLevels + static_cast<u32>(k) * 4) == (k == level ? 7 : 0);
        }
        levels = levels && Rd<s32>(0xfe9678) == (level < 9 ? 7 : 0) && Rd<s32>(0xfe967c) == (level < 9 ? 0 : 7);
    }
    Check(levels, "house_tax_month: each level 0 .. 19 counted in its place, low below 9");

    // The trade: a pier (0x3d) whose main building works, city 2 buys 6 (50 a month) of good 1 and 12 (100) of 8.
    Load(g_clean);
    Wr<s32>(kLitStorageMax, 0);
    Wr<u8>(Sto(0, 8), 1);
    Wr<s16>(Sto(0, 4), 30);
    Wr<u8>(Bld(30, 0), 3);
    Wr<s16>(Bld(30, 0x10), 0x3d);
    Wr<s16>(Bld(30, 0x12), 2);
    Wr<s16>(Bld(30, 0x38), 31);
    Wr<s16>(Bld(31, 0x10), 0x44);
    Wr<s16>(Bld(31, 0x40), 1);
    Wr<u8>(Sto(0, 0xc5), 5);
    Wr<u8>(Sto(0, 0xcc), 5);
    Wr<s16>(Sto(0, 0x36), 300);
    Wr<s16>(Sto(0, 0x44), 40);
    Wr<u8>(kLitCities + 2 * kLitCitySize + 0x61, 6);
    Wr<u8>(kLitCities + 2 * kLitCitySize + 0x68, 12);
    g_calls.clear();
    r = zr::TradeIncomeEstimate(static_cast<int>(kLitTable));
    Check(r == 90 && Rd<s32>(kLitTable + 0x24) == 50 && Rd<s32>(kLitTable + 0xb0) == 40 && g_calls.size() == 1 &&
              g_calls[0] == Call{0x433d50, 0, 0x44, 5},
          "trade_income: 50 of good 1 and the 40 in stock of good 8; the main building's cost asked for");
    Wr<s16>(Bld(31, 0x40), 0);
    Check(zr::TradeIncomeEstimate(0) == 0, "trade_income: no workers in the main building: 0");

    // The income, with 25 for 0x4e5ef0: 100 / 25 = 4 times.
    Load(g_clean);
    g_const = 25;
    Wr<s32>(0x91ead4, 3); // 3 * 250
    Wr<s32>(0x91ead0, 2); // 2 * (90 / 4 = 22)
    Wr<s32>(0xfeb1c8, 4);
    Wr<s32>(0xfeb1cc, 90);
    Wr<s32>(0x91eb28, 1); // 6 + 5 figures: 2200, at most 1400: 116
    Wr<s32>(0xfe91ac, 5);
    Wr<s32>(0x91ead8, 9); // 6 figures: 600 / 12 = 50
    Wr<s32>(0x91eb78, 7); // 700, at most 2 * 800: 58
    Wr<s32>(0x782be0, 2);
    Wr<s32>(kLitBuildingMax, 1); // a field: 5 * 64 / 10 = 32
    Wr<u8>(Bld(1, 0), 1);
    Wr<s16>(Bld(1, 0x10), 0x20);
    Wr<u8>(Bld(1, 0x43), 255);
    r = zr::CityIncomeEstimate(static_cast<int>(kLitTable));
    Check(r == 1000 + 750 + 44 + 116 + 50 + 58 + 32, "city_income: every source added up");
    Check(Rd<s32>(kLitTable + 0x3c) == 3 && Rd<s32>(kLitTable + 0x40) == 750 && Rd<s32>(kLitTable + 0x44) == 3000 &&
              Rd<s32>(kLitTable + 0x48) == 12 && Rd<s32>(kLitTable + 0x1e0) == 1 && Rd<s32>(kLitTable + 0x1e4) == 116 &&
              Rd<s32>(kLitTable + 0x1e8) == 464 && Rd<s32>(kLitTable + 0xa0) == 2 && Rd<s32>(kLitTable + 0xa4) == 58 &&
              Rd<s32>(kLitTable + 0x50) == 9 && Rd<s32>(kLitTable + 0x54) == 50 && Rd<s32>(kLitTable + 0x28) == 2 &&
              Rd<s32>(kLitTable + 0x2c) == 44,
          "city_income: the table's rows (at +0xa0 the dword of 0x782be0)");
    Check(Rd<s32>(kLitTable + 255 * 20) == 1 && Rd<s32>(kLitTable + 255 * 20 + 4) == 32,
          "city_income: a field of crop 255: the row the declared memory ends with");

    // The ratios: (540 - 40) * 100 / 25, and the same over a quarter of the people.
    Load(g_clean);
    Wr<s32>(kLitTable + 716, 5);
    Wr<s32>(kLitTable + 720, 6);
    Check(zr::IncomeRatioFull() == 2000 && Rd<s32>(kLitTable + 716) == 0 && Rd<s32>(kLitTable + 720) == 6,
          "income_ratio_full: 500 * 100 / 25; 720 bytes cleared, not the next");
    g_people = 30;
    Check(zr::IncomeRatioPeople() == 1666, "income_ratio_ppl: 500 * 100 / 30");
    g_calls.clear();
    g_const = 0;
    g_people = 0;
    Check(zr::IncomeRatioFull() == 0 && g_calls.size() == 2 && zr::IncomeRatioPeople() == 0 && g_calls.size() == 5,
          "income_ratio_full, income_ratio_ppl: 0 for a divisor of 0; only the second asks for 0x518fa0 first");
    g_plain = false;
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
    WriteJump(0x433d80, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(0x433d50, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(0x518e40, reinterpret_cast<const void *>(&FakeTrade));
    WriteJump(0x4f7b20, reinterpret_cast<const void *>(&FakeCount));
    WriteJump(0x4a9680, reinterpret_cast<const void *>(&FakeFarm));
    WriteJump(0x4ab100, reinterpret_cast<const void *>(&FakeField));
    WriteJump(0x4a9720, reinterpret_cast<const void *>(&FakeYield));
    WriteJump(0x4e5ef0, reinterpret_cast<const void *>(&FakeConst));
    WriteJump(0x519520, reinterpret_cast<const void *>(&FakePeopleQuarter));
    WriteJump(0x518fa0, reinterpret_cast<const void *>(&FakeBuildingCost));
    WriteJump(0x518ff0, reinterpret_cast<const void *>(&FakeCity));
    WriteJump(0x5194d0, reinterpret_cast<const void *>(&FakeFull));
    WriteJump(0x519550, reinterpret_cast<const void *>(&FakePeople));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    g_clean = Save();

    // The registrations, as the disassembly gives them.
    struct Callee {
        ri::CalleeKind kind;
        DWORD address;
    };
    struct R {
        int f;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args, marks;
        std::vector<ri::Region> writes;
        std::vector<Callee> callees;
    };
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind tw = ri::CalleeKind::kTwice, ou = ri::CalleeKind::kOurs;
    const R regs[] = {
        {kTax, 0x488250, {0x51, 0x53, 0x55, 0x56, 0x57, 0x33, 0xdb, 0xb9}, C, 0, 34,
         {{kLitBuildings + 0x84, 1, 0x118, 4000}, {kLitBuildings + 0x88, 4, 0x118, 4000}, {0xfe6a64, 4}, {0xfe90e4, 80},
          {0xfe9678, 16}, {0xfe9690, 20}, {0xfe96ac, 16}},
         {{tw, 0x433d80}}},
        {kTrade, 0x518e40, {0x83, 0xec, 0x08, 0x8b, 0x0d, 0xf0, 0xeb, 0x91}, C, 1, 28, {{0xf9fa7c, 4, 20, 8}},
         {{tw, 0x433d50}}},
        {kIncome, 0x518ff0, {0x83, 0xec, 0x20, 0x53, 0x55, 0x56, 0x8b, 0x74}, C, 1, 57,
         {{0xf9fa58, 0x13f4}, {0x91ea0c, 4}},
         {{ou, 0x518e40}, {ou, 0x4f7b20}, {tw, 0x4a9680}, {ou, 0x4ab100}, {ou, 0x4a9720}, {ou, 0x4e5ef0}}},
        {kFull, 0x5194d0, {0x56, 0x57, 0xb9, 0xb4, 0x00, 0x00, 0x00, 0x33}, C, 0, 2,
         {{0xf9fa58, 0x13f4}, {0x91ea0c, 4}}, {{ou, 0x518ff0}, {ou, 0x4e5ef0}, {ou, 0x518fa0}}},
        {kPeople, 0x519550, {0x56, 0x57, 0xe8, 0xc9, 0xff, 0xff, 0xff, 0x6a}, C, 0, 2,
         {{0xf9fa58, 0x13f4}, {0x91ea0c, 4}}, {{ou, 0x519520}, {ou, 0x518ff0}, {ou, 0x518fa0}}},
        {kBoth, 0x519590, {0x56, 0x8b, 0xf1, 0xe8, 0x38, 0xff, 0xff, 0xff}, T, 0, 0,
         {{0xf9fa58, 0x13f4}, {0x91ea0c, 4}, {0xfe96e8, 8}}, {{ou, 0x5194d0}, {ou, 0x519550}}},
    };
    for (const R &x : regs) {
        const ri::Replaced &r = *Reg(x.f);
        bool ok = std::strcmp(r.name, kNames[x.f]) == 0 && r.address == x.address &&
                  std::memcmp(r.expect, x.bytes, 8) == 0 && r.convention.conv == x.conv &&
                  r.convention.args == x.args && r.impl.kind == ri::Kind::kStateful &&
                  r.compare.mask == 0xffffffffu && r.compare.edxMask == 0 &&
                  r.branches.count == x.marks;
        ok = ok && static_cast<std::size_t>(r.impl.writeCount) == x.writes.size() &&
             static_cast<std::size_t>(r.calls.count) == x.callees.size();
        for (std::size_t k = 0; ok && k < x.writes.size(); ++k) {
            const ri::Region &a = r.impl.writes[k], &b = x.writes[k];
            ok = a.address == b.address && a.size == b.size && a.stride == b.stride && a.count == b.count;
        }
        for (std::size_t k = 0; ok && k < x.callees.size(); ++k) {
            const ri::Callee &c = r.calls.list[k];
            ok = c.kind == x.callees[k].kind &&
                 (c.kind == tw ? c.site->address : c.replaced->address) == x.callees[k].address;
            // What a replaced callee declares lies in one region of its caller's.
            for (int w = 0; ok && c.kind == ou && w < c.replaced->impl.writeCount; ++w) {
                const ri::Region &in = c.replaced->impl.writes[w];
                bool inside = false;
                for (const ri::Region &out : x.writes) {
                    const DWORD end = in.address + (in.count - 1) * in.stride + in.size;
                    inside = inside || (in.address >= out.address && end <= out.address + out.size);
                }
                ok = inside;
            }
        }
        char line[200];
        std::snprintf(line, sizeof line,
                      "registration: %s 0x%lx, %d arguments, the whole eax, %d marks, its memory and callees",
                      kNames[x.f], static_cast<unsigned long>(x.address), x.args, x.marks);
        Check(ok, line);
    }

    HandCases();
    Load(g_clean);
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int f = 0; f < kFns; ++f) { // the random ones' marks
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
