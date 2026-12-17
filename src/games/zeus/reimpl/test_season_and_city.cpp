// Offline test of games/zeus/reimpl/season_and_city: eleven of the day's, the month's and the year's jobs (the
// orchards' age and harvest season, the four sanctuaries test, a share of a cost, the city's unrest, a year's cycle
// test, a ratio test and the two values that go by a level) against what the disassembly of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) says they do, on a copy of the game's address
// range (core::site::g_imageShift) with fake callees (no game, no DLL). The test places its data at addresses it
// writes as literals (not the implementation's constants).
//
// The callees are fakes at their addresses that record the call (who, this, arguments, order): god_sanctuary_get
// 0x4e8bf0 and building_cost 0x433d50 (still the original's), and the replaced ones these functions call through
// their registrations (the orchard tree test 0x4a96e0, the age decrement 0x4aa690 and the harvest reset 0x4aa740),
// each answering from a small model of its own. Hand-written cases with eax and the memory as literals; random
// states against a model written a second way (by what each function means, not instruction by instruction) that
// calls the same fakes: the result, the calls and the memory must be the same, and every byte that changed must be
// one the registration declares (none for the pure ones). Every branch mark reached. This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/season_and_city.h"

#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/test_query_harness.h"

#include <optional>

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr u32 kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingCount = 4000;
constexpr u32 kLitHighest = 0x91ebf8, kLitYear = 0x91ec04, kLitMonth = 0x91ec08, kLitGoodToGet = 0x91ea0c;
constexpr u32 kLitGods = 0xef5dd8, kLitGodSize = 0x34, kLitGodCount = 14;
constexpr u32 kLitCount85 = 0x782a9c, kLitShareBase = 0xfeb52c, kLitShareA = 0xfeb530, kLitShareB = 0xfeb534;
constexpr u32 kLitUnrestA = 0xfeb520, kLitUnrestB = 0xfeb544;
constexpr u32 kLitBc = 0x7829bc, kLitC0 = 0x7829c0, kLitC4 = 0x7829c4, kLitC8 = 0x7829c8;
constexpr u32 kLitTier = 0x782f18, kLitRows = 0x6429e8, kLitRowSize = 20;
constexpr u32 kLitIncome = 0xfe968c, kLitMoney = 0xfe6a64, kLitPopularity = 0xfe6a68;
constexpr u32 kLitCycleThis = 0xfe6908, kLitCityThis = 0xfe6a58, kLitTierThis = 0xff80d0;
// The callees (their code in the copy is a jump to the fakes below).
constexpr u32 kLitIsOrchard = 0x4a96e0, kLitAgeDec = 0x4aa690, kLitHarvestReset = 0x4aa740;
constexpr u32 kLitSanctuary = 0x4e8bf0, kLitCost = 0x433d50;

// The buildings the random states use: 0 .. kBuildings + 1 (the rest stay 0).
constexpr int kBuildings = 240;

u32 BA(int building, u32 field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}

// --- the callees

u32 g_salt = 0;
u32 Mix(u32 a, u32 b)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}

int g_orchardForce = -1;        // the tree test's al for every building (-1: by the hash)
bool g_changeCount = false;     // the decrement and the reset write [0x91ebf8] (the re-read after each building)
s32 g_countAfter = 0;
bool g_changeMonth = false;     // the reset writes [0x91ec08] (the re-read after each reset)
s32 g_monthAfter = 0;
s32 g_sanctuary[kLitGodCount] = {};
s32 g_cost = 0;

int ModelAgeDec(int building);
int ModelHarvestReset(int building);

// The orchard tree test: al from the hash (or forced), junk above it (the caller tests only al).
int __thiscall FakeIsOrchard(void *self, int building)
{
    g_calls.push_back({kLitIsOrchard, Where(self), building, 0});
    const u32 h = Mix(static_cast<u32>(building), 1);
    const u32 al = g_orchardForce >= 0 ? static_cast<u32>(g_orchardForce) : (h >> 9) & 1u;
    return static_cast<int>(AlIn(h | 0x100u, al));
}
int __thiscall FakeAgeDec(void *self, int building)
{
    g_calls.push_back({kLitAgeDec, Where(self), building, 0});
    if (g_changeCount) {
        Wr<s32>(kLitHighest, g_countAfter);
    }
    return ModelAgeDec(building);
}
int __thiscall FakeHarvestReset(void *self, int building)
{
    g_calls.push_back({kLitHarvestReset, Where(self), building, 0});
    if (g_changeMonth) {
        Wr<s32>(kLitMonth, g_monthAfter);
    }
    if (g_changeCount) {
        Wr<s32>(kLitHighest, g_countAfter);
    }
    return ModelHarvestReset(building);
}
// god_sanctuary_get: this is the god's record; the answer is the test's table entry for it.
int __thiscall FakeSanctuary(void *god)
{
    const u32 at = Where(god);
    g_calls.push_back({kLitSanctuary, at, 0, 0});
    const u32 k = (at - kLitGods) / kLitGodSize;
    return k < kLitGodCount && (at - kLitGods) % kLitGodSize == 0 ? g_sanctuary[k] : 0x7777;
}
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({kLitCost, 0, type, kind});
    return g_cost;
}

// --- the functions

enum Fn { kTick, kDec, kSeason, kReset, kGods, kCost, kUnrest, kYear, kRatio, kIncome, kPopularity, kFnCount };
const ri::Replaced *const kRegs[kFnCount] = {
    &zr::kOrchardsAgeTick,     &zr::kOrchardAgeDecrement, &zr::kOrchardsSeasonReset, &zr::kOrchardHarvestReset,
    &zr::kGodsFourSanctuaries, &zr::kBuilding85CostShare, &zr::kCityUnrestLevel,     &zr::kYearCycleCheck,
    &zr::kCityRatioBelowHalf,  &zr::kTierMonthlyIncome,   &zr::kTierPopularityAdjust};

int Ours(int f, u32 self, int a)
{
    switch (f) {
    case kTick: return zr::OrchardsAgeTick(Self(self));
    case kDec: return zr::OrchardAgeDecrement(Self(self), a);
    case kSeason: return zr::OrchardsSeasonReset(Self(self));
    case kReset: return zr::OrchardHarvestReset(Self(self), a);
    case kGods: return zr::GodsFourSanctuaries();
    case kCost: return zr::Building85CostShare();
    case kUnrest: return zr::CityUnrestLevel(Self(self));
    case kYear: return zr::YearCycleCheck(Self(self));
    case kRatio: return zr::CityRatioBelowHalf(Self(self));
    case kIncome: return zr::TierMonthlyIncome(Self(self));
    default: return zr::TierPopularityAdjust(Self(self));
    }
}

// --- the model: a second reading of the disassembly, by what each function means

// The age is the low byte of +0xb6; it goes down by one but not below 0, bit 15 (the harvest flag) stays and bits 8 ..
// 14 are dropped; eax is the new age.
int ModelAgeDec(int building)
{
    const u32 at = BA(building, 0xb6);
    const u16 w = Rd<u16>(at);
    const u32 age = w & 0xffu;
    const u32 next = age == 0 ? 0 : age - 1;
    Wr<u16>(at, static_cast<u16>((w & 0x8000u) | next));
    return static_cast<int>(next);
}
// A building with the harvest flag loses it and its +0x54; eax is the building's offset in the table.
int ModelHarvestReset(int building)
{
    const u16 w = Rd<u16>(BA(building, 0xb6));
    if (w & 0x8000u) {
        Wr<u16>(BA(building, 0x54), 0);
        Wr<u16>(BA(building, 0xb6), static_cast<u16>(w & 0x7fffu));
    }
    return static_cast<int>(static_cast<u32>(building) * kLitBuildingSize);
}
// Every building in use (state 1) up to the highest number, read again after each, that is an orchard tree ages.
int ModelTick(u32 self)
{
    s32 highest = Rd<s32>(kLitHighest);
    for (s32 b = 1; b <= highest; ++b) {
        if (Rd<u8>(BA(b, 0)) == 1 && (FakeIsOrchard(Self(self), b) & 0xff) != 0) {
            FakeAgeDec(Self(self), b);
        }
        highest = Rd<s32>(kLitHighest);
    }
    return highest;
}
// The orchards whose season it is (type 0x24 in month 2, 0xd9 in month 0, 0x23 in month 11) lose their harvest; the
// month is read again after each reset.
int ModelSeason(u32 self)
{
    s32 highest = Rd<s32>(kLitHighest);
    s32 month = Rd<s32>(kLitMonth);
    for (s32 b = 1; b <= highest; ++b) {
        if (Rd<u8>(BA(b, 0)) == 1) {
            const u16 type = Rd<u16>(BA(b, 0x10));
            if ((type == 0x24 && month == 2) || (type == 0xd9 && month == 0) || (type == 0x23 && month == 11)) {
                FakeHarvestReset(Self(self), b);
                month = Rd<s32>(kLitMonth);
            }
        }
        highest = Rd<s32>(kLitHighest);
    }
    return highest;
}
// al: four or more of the 14 gods answer above 0; the rest of eax is the last answer.
int ModelGods()
{
    u32 last = 0;
    int above = 0;
    for (u32 k = 0; k < kLitGodCount; ++k) {
        last = static_cast<u32>(FakeSanctuary(Self(kLitGods + k * kLitGodSize)));
        above += static_cast<s32>(last) > 0 ? 1 : 0;
    }
    return static_cast<int>(AlIn(last, above >= 4 ? 1u : 0u));
}
// The cost times one share over the base, or times the other share over the count; 0 with no buildings of the type.
// The product in 32 bits, the quotient toward 0.
int ModelCost()
{
    const s32 cost = FakeCost(0x85, 8);
    const s32 count = Rd<s32>(kLitCount85);
    if (count == 0) {
        return 0;
    }
    const s32 base = Rd<s32>(kLitShareBase);
    const s32 share = Rd<s32>(base != 0 ? kLitShareA : kLitShareB);
    const s32 product = static_cast<s32>(static_cast<u32>(share) * static_cast<u32>(cost));
    return static_cast<int>(static_cast<s64>(product) / (base != 0 ? base : count));
}
// The houses in use counted by unrest (above 80, above 70, above 50); the shares of the first two in percent pick two
// levels, the same way both times.
int ModelUnrest()
{
    const s32 highest = Rd<s32>(kLitHighest);
    int houses = 0, over80 = 0, over70 = 0, over50 = 0;
    for (s32 b = 1; b <= highest; ++b) {
        if (Rd<u8>(BA(b, 0)) != 1 || Rd<u8>(BA(b, 5)) == 0) {
            continue;
        }
        ++houses;
        const s32 v = Rd<s32>(BA(b, 0xf4));
        over80 += v > 80;
        over70 += v > 70 && v <= 80;
        over50 += v > 50 && v <= 70;
    }
    u32 first = 0x17, second = 0x8f;
    if (over80 + over70 + over50 > 0) {
        const int midShare = over70 * 100 / houses, highShare = over80 * 100 / houses;
        if (midShare > 50) {
            first = 0x12;
            second = 0x8a;
        }
        else if (highShare > 25) {
            first = 0x13;
            second = 0x8b;
        }
        else if (highShare > 10) {
            first = 0x15;
            second = 0x8c;
        }
        else {
            first = 0x16;
            second = 0x8e;
        }
    }
    Wr<u32>(kLitUnrestA, first);
    Wr<u32>(kLitUnrestB, second);
    return static_cast<int>(second);
}
// The year (the next one from month 8 on) modulo 4: place 0 with this's byte set answers whether 0x7829c8 is not 0
// (al; the rest of eax its value); else each place tests its own sum above 0 (eax 0 or 1).
int ModelYear(u32 self)
{
    const u32 year = Rd<u32>(kLitYear);
    const s32 month = Rd<s32>(kLitMonth);
    const u32 place = (month >= 8 ? year + 1u : year) % 4u;
    if (place == 0 && Rd<u8>(self) != 0) {
        const u32 v = Rd<u32>(kLitC8);
        return static_cast<int>(AlIn(v, v != 0 ? 1u : 0u));
    }
    const u32 bc = Rd<u32>(kLitBc), c0 = Rd<u32>(kLitC0), c4 = Rd<u32>(kLitC4), c8 = Rd<u32>(kLitC8);
    const u32 sums[4] = {bc + c0 + c4 + c8, bc, c4 + c8, c0};
    return static_cast<s32>(sums[place]) > 0 ? 1 : 0;
}
// al 1 when this+0x2b18 is 0 or less, 0 when the divisor this+0x45a4 is 0, else whether this+0x296c in percent of it
// is below 50 (only al is compared: the registration's mask).
int ModelRatio(u32 self)
{
    if (Rd<s32>(self + 0x2b18) <= 0) {
        return 1;
    }
    const s32 divisor = Rd<s32>(self + 0x45a4);
    if (divisor == 0) {
        return 0;
    }
    const s32 hundredfold = static_cast<s32>(Rd<u32>(self + 0x296c) * 100u);
    return static_cast<s64>(hundredfold) / divisor < 50 ? 1 : 0;
}
// The row of the level table for a value of 4 or more: one level for each of 12, 24, 36, 60, 100 and 200 reached.
u32 TierRow(s32 value)
{
    static const s32 kSteps[] = {12, 24, 36, 60, 100, 200};
    u32 level = 0;
    for (const s32 step : kSteps) {
        level += value >= step ? 1u : 0u;
    }
    return kLitRows + level * kLitRowSize;
}
// With this+5 set and a value of 4 or more, the row's +0xc is added to the income and to the money (eax the row's
// address); below 4 eax is the value. With this+5 at 0 nothing is done and the original leaves the caller's eax (al
// the byte read), which no test can know: *compared false.
int ModelIncome(u32 self, bool *compared)
{
    *compared = Rd<u8>(self + 5) != 0;
    if (!*compared) {
        return 0;
    }
    const s32 value = Rd<s32>(kLitTier);
    if (value < 4) {
        return value;
    }
    const u32 row = TierRow(value);
    const u32 add = Rd<u32>(row + 0xc);
    Wr<u32>(kLitIncome, Rd<u32>(kLitIncome) + add);
    Wr<u32>(kLitMoney, Rd<u32>(kLitMoney) + add);
    return static_cast<int>(row);
}
// The same levels; the row's +8 added to the popularity, eax that +8.
int ModelPopularity(u32 self, bool *compared)
{
    *compared = Rd<u8>(self + 5) != 0;
    if (!*compared) {
        return 0;
    }
    const s32 value = Rd<s32>(kLitTier);
    if (value < 4) {
        return value;
    }
    const u32 add = Rd<u32>(TierRow(value) + 8);
    Wr<u32>(kLitPopularity, Rd<u32>(kLitPopularity) + add);
    return static_cast<int>(add);
}
int Model(int f, u32 self, int a, bool *compared)
{
    *compared = true;
    switch (f) {
    case kTick: return ModelTick(self);
    case kDec: return ModelAgeDec(a);
    case kSeason: return ModelSeason(self);
    case kReset: return ModelHarvestReset(a);
    case kGods: return ModelGods();
    case kCost: return ModelCost();
    case kUnrest: return ModelUnrest();
    case kYear: return ModelYear(self);
    case kRatio: return ModelRatio(self);
    case kIncome: return ModelIncome(self, compared);
    default: return ModelPopularity(self, compared);
    }
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    u32 low, size;
};
const Range kWatched[] = {{kLitRows, 0x100},
                          {0x782900, 0x700},
                          {0x91ea00, 0x300},
                          {kLitBuildings, (kBuildings + 2) * kLitBuildingSize},
                          {kLitGods, kLitGodCount * kLitGodSize},
                          {0xfe6900, 0x4d00},
                          {kLitTierThis, 0x10}};
std::vector<u8> Save()
{
    std::vector<u8> s;
    for (const Range &r : kWatched) {
        s.insert(s.end(), Mem(r.low), Mem(r.low) + r.size);
    }
    return s;
}
void Load(const std::vector<u8> &s)
{
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        std::memcpy(Mem(r.low), s.data() + at, r.size);
        at += r.size;
    }
}
// How many bytes that changed lie outside the registration's regions.
long OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &after, const ri::Replaced &reg)
{
    long outside = 0;
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        for (u32 i = 0; i < r.size; ++i, ++at) {
            if (before[at] == after[at]) {
                continue;
            }
            const u32 a = r.low + i;
            bool in = false;
            for (int k = 0; k < reg.impl.writeCount && !in; ++k) {
                const ri::Region &w = reg.impl.writes[k];
                in = a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size;
            }
            outside += !in;
        }
    }
    return outside;
}

std::vector<long> g_counts[kFnCount];
bool g_outOfRange = false;
long g_compared = 0, g_wrong = 0;

struct Outcome {
    u32 eax;
    std::vector<Call> calls;
};
// Ours against the model on the current state; the state is left as ours made it. declared: every changed byte must
// lie in the registration's regions (off only where a fake callee itself writes elsewhere on purpose).
bool Against(int f, u32 self, int a, const char *what, Outcome *out = nullptr, bool declared = true)
{
    const ri::Replaced &reg = *kRegs[f];
    const std::vector<u8> before = Save();
    g_calls.clear();
    u32 got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = static_cast<u32>(Ours(f, self, a));
        g_counts[f].resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            g_counts[f][static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_outOfRange = g_outOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    const std::vector<u8> after = Save();
    Load(before);
    g_calls.clear();
    bool compared = true;
    const u32 want = static_cast<u32>(Model(f, self, a, &compared));
    const bool sameCalls = calls == g_calls;
    const bool sameMemory = after == Save();
    Load(after);
    const long outside = declared ? OutsideDeclared(before, after, reg) : 0;
    const bool sameResult = !compared || ((got ^ want) & reg.compare.mask) == 0;
    const bool ok = sameResult && sameCalls && sameMemory && outside == 0;
    ++g_compared;
    if (!ok) {
        ++g_wrong;
    }
    if (what || (!ok && g_wrong <= 10)) {
        char line[400];
        std::snprintf(line, sizeof line, "%s: %s(this 0x%x, %d) = 0x%08x (model 0x%08x%s); calls %s; memory %s; %ld "
                      "byte(s) outside the declared", what ? what : "random", reg.name, static_cast<unsigned>(self), a,
                      static_cast<unsigned>(got), static_cast<unsigned>(want), compared ? "" : ", not compared",
                      sameCalls ? "as the model's" : "not the model's",
                      sameMemory ? "as the model's" : "not the model's", outside);
        Check(ok, line);
    }
    if (out) {
        out->eax = got;
        out->calls = calls;
    }
    return ok;
}
// One hand-written case: ours against the model, eax (as far as the mask goes; not at all when no value is given) and
// the calls as literals. The state is left as ours made it, for the memory's literals.
void Case(int f, u32 self, int a, std::optional<u32> eax, const std::vector<Call> &calls, const char *what,
          bool declared = true)
{
    Outcome o;
    const bool ok = Against(f, self, a, what, &o, declared);
    const u32 mask = kRegs[f]->compare.mask;
    char line[300];
    std::snprintf(line, sizeof line, "%s: eax 0x%08x, expected %s0x%08x (mask 0x%08x); %zu call(s), expected %zu", what,
                  static_cast<unsigned>(o.eax), eax ? "" : "(not compared) ", static_cast<unsigned>(eax.value_or(0)),
                  static_cast<unsigned>(mask), o.calls.size(), calls.size());
    Check(ok && (!eax || ((o.eax ^ *eax) & mask) == 0) && o.calls == calls, line);
}

// --- states

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
    g_orchardForce = -1;
    g_changeCount = g_changeMonth = false;
    g_cost = 0;
    for (s32 &s : g_sanctuary) {
        s = 0;
    }
}

constexpr u32 kAnySelf = 0x0badc0de; // this for a function that only passes it on

void HandCases()
{
    // orchard_age_dec: 0x8003 -> 0x8002 (eax 2); 0x7f00 -> 0 (bits 8 .. 14 dropped, the age stays 0; eax 0); 0x80ff
    // -> 0x80fe.
    Clear();
    Wr<u16>(BA(5, 0xb6), 0x8003);
    Wr<u16>(BA(6, 0xb6), 0x7f00);
    Wr<u16>(BA(7, 0xb6), 0x80ff);
    Case(kDec, kAnySelf, 5, 2u, {}, "orchard_age_dec: 0x8003");
    Case(kDec, kAnySelf, 6, 0u, {}, "orchard_age_dec: 0x7f00");
    Case(kDec, kAnySelf, 7, 0xfeu, {}, "orchard_age_dec: 0x80ff");
    Check(Rd<u16>(BA(5, 0xb6)) == 0x8002 && Rd<u16>(BA(6, 0xb6)) == 0 && Rd<u16>(BA(7, 0xb6)) == 0x80fe,
          "orchard_age_dec: +0xb6 0x8002, 0x0000, 0x80fe");

    // orchard_reset: building 9 with the flag: +0xb6 0x8005 -> 0x0005, +0x54 0; building 10 without: unchanged; eax the
    // number times 0x118.
    Clear();
    Wr<u16>(BA(9, 0xb6), 0x8005);
    Wr<u16>(BA(9, 0x54), 0x1234);
    Wr<u16>(BA(10, 0xb6), 0x0005);
    Wr<u16>(BA(10, 0x54), 0x1234);
    Case(kReset, kAnySelf, 9, 0x9d8u, {}, "orchard_reset: building 9 with bit 15");
    Case(kReset, kAnySelf, 10, 0xaf0u, {}, "orchard_reset: building 10 without bit 15");
    Check(Rd<u16>(BA(9, 0xb6)) == 0x0005 && Rd<u16>(BA(9, 0x54)) == 0 && Rd<u16>(BA(10, 0xb6)) == 0x0005 &&
              Rd<u16>(BA(10, 0x54)) == 0x1234,
          "orchard_reset: building 9 +0xb6 0x0005 +0x54 0; building 10 unchanged");

    // orchards_tick: three buildings: 1 in use, 2 not, 3 in use; the tree test says yes to every one: test and
    // decrement 1, test and decrement 3; eax 3.
    Clear();
    Wr<s32>(kLitHighest, 3);
    Wr<u8>(BA(1, 0), 1);
    Wr<u8>(BA(2, 0), 2);
    Wr<u8>(BA(3, 0), 1);
    Wr<u16>(BA(1, 0xb6), 0x0004);
    Wr<u16>(BA(3, 0xb6), 0x8000);
    g_orchardForce = 1;
    Case(kTick, kAnySelf, 0, 3u,
         {{kLitIsOrchard, kAnySelf, 1, 0}, {kLitAgeDec, kAnySelf, 1, 0}, {kLitIsOrchard, kAnySelf, 3, 0},
          {kLitAgeDec, kAnySelf, 3, 0}},
         "orchards_tick: three buildings, two in use, both trees");
    Check(Rd<u16>(BA(1, 0xb6)) == 3 && Rd<u16>(BA(3, 0xb6)) == 0x8000, "orchards_tick: ages 4 -> 3 and 0 (flag) kept");
    g_orchardForce = 0;
    Case(kTick, kAnySelf, 0, 3u, {{kLitIsOrchard, kAnySelf, 1, 0}, {kLitIsOrchard, kAnySelf, 3, 0}},
         "orchards_tick: the tree test says no (al 0, the rest not 0)");
    Wr<s32>(kLitHighest, 0);
    Case(kTick, kAnySelf, 0, 0u, {}, "orchards_tick: no buildings");
    Wr<s32>(kLitHighest, -2);
    Case(kTick, kAnySelf, 0, 0xfffffffeu, {}, "orchards_tick: highest -2: eax -2");
    // The highest number read again after each building: the decrement raises it from 1 to 3.
    Wr<s32>(kLitHighest, 1);
    g_orchardForce = 1;
    g_changeCount = true;
    g_countAfter = 3;
    Case(kTick, kAnySelf, 0, 3u,
         {{kLitIsOrchard, kAnySelf, 1, 0}, {kLitAgeDec, kAnySelf, 1, 0}, {kLitIsOrchard, kAnySelf, 3, 0},
          {kLitAgeDec, kAnySelf, 3, 0}},
         "orchards_tick: the highest number read again after each building", false);
    g_changeCount = false;

    // orchards_season: buildings 1 (type 0x24), 2 (0xd9), 3 (0x23) in use, 4 (0x24) not; a type 0x124 (low byte 0x24)
    // in 5 is not 0x24.
    Clear();
    Wr<s32>(kLitHighest, 5);
    const u16 types[] = {0, 0x24, 0xd9, 0x23, 0x24, 0x124};
    for (int b = 1; b <= 5; ++b) {
        Wr<u8>(BA(b, 0), b == 4 ? 0 : 1);
        Wr<u16>(BA(b, 0x10), types[b]);
        Wr<u16>(BA(b, 0xb6), 0x8001);
        Wr<u16>(BA(b, 0x54), 7);
    }
    const auto reset = [](int b) { return Call{kLitHarvestReset, kAnySelf, b, 0}; };
    Wr<s32>(kLitMonth, 2);
    Case(kSeason, kAnySelf, 0, 5u, {reset(1)}, "orchards_season: month 2: type 0x24 only");
    Check(Rd<u16>(BA(1, 0xb6)) == 1 && Rd<u16>(BA(1, 0x54)) == 0 && Rd<u16>(BA(4, 0xb6)) == 0x8001,
          "orchards_season: building 1 reset, building 4 (not in use) not");
    Wr<s32>(kLitMonth, 0);
    Case(kSeason, kAnySelf, 0, 5u, {reset(2)}, "orchards_season: month 0: type 0xd9 only");
    Wr<s32>(kLitMonth, 11);
    Case(kSeason, kAnySelf, 0, 5u, {reset(3)}, "orchards_season: month 11: type 0x23 only");
    Wr<s32>(kLitMonth, 5);
    Case(kSeason, kAnySelf, 0, 5u, {}, "orchards_season: month 5: none");
    // The month read again after a reset: the reset of 1 (month 2) makes it 0, so 2 (0xd9) is reset too.
    Wr<s32>(kLitMonth, 2);
    g_changeMonth = true;
    g_monthAfter = 0;
    Case(kSeason, kAnySelf, 0, 5u, {reset(1), reset(2)}, "orchards_season: the month read again after a reset",
         false);
    g_changeMonth = false;
    Wr<s32>(kLitHighest, -1);
    Case(kSeason, kAnySelf, 0, 0xffffffffu, {}, "orchards_season: highest -1: eax -1");

    // gods_four_sanct: 14 calls with this the god's record; four answers above 0 and the last 0x12300: eax 0x12301.
    Clear();
    std::vector<Call> gods;
    for (u32 k = 0; k < kLitGodCount; ++k) {
        gods.push_back({kLitSanctuary, kLitGods + k * kLitGodSize, 0, 0});
    }
    const s32 four[kLitGodCount] = {0, 5, -1, 0, 7, 0, 0, 1, 0, -300, 0, 0, 0, 0x12300};
    std::memcpy(g_sanctuary, four, sizeof four);
    Case(kGods, 0, 0, 0x00012301u, gods, "gods_four_sanct: four above 0, the last 0x12300");
    const s32 three[kLitGodCount] = {0, 5, -1, 0, 7, 0, 0, 1, 0, -300, 0, 0, 0, -256};
    std::memcpy(g_sanctuary, three, sizeof three);
    Case(kGods, 0, 0, 0xffffff00u, gods, "gods_four_sanct: three above 0, the last -256");

    // bld85_cost_share: building_cost(0x85, 8) once.
    Clear();
    const std::vector<Call> cost = {{kLitCost, 0, 0x85, 8}};
    g_cost = 50;
    Wr<s32>(kLitCount85, 4);
    Wr<s32>(kLitShareB, 6);
    Case(kCost, 0, 0, 75u, cost, "bld85_cost_share: base 0: 6 * 50 / 4");
    Wr<s32>(kLitShareBase, 3);
    Wr<s32>(kLitShareA, 7);
    Case(kCost, 0, 0, 116u, cost, "bld85_cost_share: base 3: 7 * 50 / 3");
    Wr<s32>(kLitCount85, 0);
    Case(kCost, 0, 0, 0u, cost, "bld85_cost_share: count 0");
    Wr<s32>(kLitCount85, 2);
    Wr<s32>(kLitShareBase, 0);
    Wr<s32>(kLitShareB, 5);
    g_cost = -7;
    Case(kCost, 0, 0, 0xffffffefu, cost, "bld85_cost_share: -35 / 2 is -17 (toward 0)");

    // unrest_level.
    const auto houses = [](std::initializer_list<s32> unrest) {
        Clear();
        int b = 0;
        for (const s32 v : unrest) {
            ++b;
            Wr<u8>(BA(b, 0), 1);
            Wr<u8>(BA(b, 5), 1);
            Wr<s32>(BA(b, 0xf4), v);
        }
        Wr<s32>(kLitHighest, b);
    };
    houses({90, 75, 60, 10});
    Case(kUnrest, kAnySelf, 0, 0x8cu, {}, "unrest_level: 25 % above 80, 25 % 71 .. 80");
    Check(Rd<u32>(kLitUnrestA) == 0x15 && Rd<u32>(kLitUnrestB) == 0x8c, "unrest_level: 0x15 and 0x8c written");
    houses({75, 72, 71, 10});
    Case(kUnrest, kAnySelf, 0, 0x8au, {}, "unrest_level: 75 % 71 .. 80");
    Check(Rd<u32>(kLitUnrestA) == 0x12, "unrest_level: 0x12 written");
    houses({81, 10, 10});
    Case(kUnrest, kAnySelf, 0, 0x8bu, {}, "unrest_level: 33 % above 80");
    Check(Rd<u32>(kLitUnrestA) == 0x13, "unrest_level: 0x13 written");
    houses({81, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    Case(kUnrest, kAnySelf, 0, 0x8eu, {}, "unrest_level: 9 % above 80");
    Check(Rd<u32>(kLitUnrestA) == 0x16, "unrest_level: 0x16 written");
    houses({80, 70, 50});
    Case(kUnrest, kAnySelf, 0, 0x8eu, {}, "unrest_level: 80, 70 and 50 (the bounds belong below)");
    Check(Rd<u32>(kLitUnrestA) == 0x16, "unrest_level: 0x16 written");
    houses({50, 0, -5});
    Case(kUnrest, kAnySelf, 0, 0x8fu, {}, "unrest_level: none above 50");
    Check(Rd<u32>(kLitUnrestA) == 0x17 && Rd<u32>(kLitUnrestB) == 0x8f, "unrest_level: 0x17 and 0x8f written");
    houses({90, 90});
    Wr<u8>(BA(1, 5), 0);
    Wr<u8>(BA(2, 0), 2);
    Case(kUnrest, kAnySelf, 0, 0x8fu, {}, "unrest_level: not houses, not in use: none counted");

    // year_cycle_chk (this 0xfe6908).
    Clear();
    Wr<u8>(kLitCycleThis, 1);
    Wr<u32>(kLitYear, 4);
    Wr<s32>(kLitMonth, 3);
    Wr<u32>(kLitC8, 0x1200);
    Case(kYear, kLitCycleThis, 0, 0x1201u, {}, "year_cycle_chk: place 0, this's byte set: 0x7829c8 0x1200, al 1");
    Wr<u32>(kLitC8, 0);
    Case(kYear, kLitCycleThis, 0, 0u, {}, "year_cycle_chk: place 0, this's byte set: 0x7829c8 0");
    Wr<u8>(kLitCycleThis, 0);
    Wr<u32>(kLitC0, 0x7fffffff);
    Wr<u32>(kLitBc, 1);
    Case(kYear, kLitCycleThis, 0, 0u, {}, "year_cycle_chk: place 0: the sum 0x7fffffff + 1 is below 0");
    Wr<u32>(kLitC0, 2);
    Wr<u32>(kLitBc, 0);
    Case(kYear, kLitCycleThis, 0, 1u, {}, "year_cycle_chk: place 0: the sum 2");
    Wr<s32>(kLitMonth, 8); // year 4 from month 8 on is place 1
    Case(kYear, kLitCycleThis, 0, 0u, {}, "year_cycle_chk: month 8 of year 4 is place 1: 0x7829bc 0");
    Wr<u32>(kLitBc, 5);
    Case(kYear, kLitCycleThis, 0, 1u, {}, "year_cycle_chk: place 1: 0x7829bc 5");
    Wr<s32>(kLitMonth, 7);
    Wr<u32>(kLitYear, 6);
    Wr<u32>(kLitC4, 3);
    Wr<u32>(kLitC8, 0xfffffffdu);
    Case(kYear, kLitCycleThis, 0, 0u, {}, "year_cycle_chk: place 2: 3 + -3");
    Wr<u32>(kLitYear, 7);
    Case(kYear, kLitCycleThis, 0, 1u, {}, "year_cycle_chk: place 3: 0x7829c0 2");

    // city_ratio_low (this 0xfe6a58; only al compared).
    Clear();
    Case(kRatio, kLitCityThis, 0, 1u, {}, "city_ratio_low: this+0x2b18 0: al 1");
    Wr<s32>(kLitCityThis + 0x2b18, 5);
    Case(kRatio, kLitCityThis, 0, 0u, {}, "city_ratio_low: the divisor 0: al 0");
    Wr<s32>(kLitCityThis + 0x45a4, 4);
    Wr<s32>(kLitCityThis + 0x296c, 1);
    Case(kRatio, kLitCityThis, 0, 1u, {}, "city_ratio_low: 1 of 4 is 25 %: al 1");
    Wr<s32>(kLitCityThis + 0x296c, 2);
    Case(kRatio, kLitCityThis, 0, 0u, {}, "city_ratio_low: 2 of 4 is 50 %: al 0");
    Wr<s32>(kLitCityThis + 0x45a4, -4);
    Case(kRatio, kLitCityThis, 0, 1u, {}, "city_ratio_low: 2 of -4 is -50 %: al 1");

    // tier_income and tier_popularity (this 0xff80d0). With this+5 at 0 the original returns whatever eax its caller
    // had (only al, the byte it read, is its own), so the registrations compare no eax (mask 0); the literals of the
    // other paths are still written down, and that path is checked for nothing written or called.
    Clear();
    Wr<u8>(kLitTierThis + 5, 1);
    for (u32 level = 0; level < 7; ++level) {
        Wr<u32>(kLitRows + level * kLitRowSize + 8, 0x10 + level);
        Wr<u32>(kLitRows + level * kLitRowSize + 0xc, 100 * (level + 1));
    }
    Wr<u32>(kLitIncome, 1000);
    Wr<u32>(kLitMoney, 200);
    Wr<u32>(kLitPopularity, 10);
    Wr<s32>(kLitTier, 30);
    Case(kIncome, kLitTierThis, 0, 0x642a10u, {}, "tier_income: 30 is level 2: eax the row 0x642a10");
    Check(Rd<u32>(kLitIncome) == 1300 && Rd<u32>(kLitMoney) == 500, "tier_income: 300 added to 0xfe968c and 0xfe6a64");
    Case(kPopularity, kLitTierThis, 0, 0x12u, {}, "tier_popularity: 30 is level 2: eax the row's +8");
    Check(Rd<u32>(kLitPopularity) == 0x1c, "tier_popularity: 0x12 added to 0xfe6a68");
    Wr<s32>(kLitTier, 3);
    Case(kIncome, kLitTierThis, 0, 3u, {}, "tier_income: 3 is below 4: eax 3");
    Case(kPopularity, kLitTierThis, 0, 3u, {}, "tier_popularity: 3 is below 4: eax 3");
    Check(Rd<u32>(kLitIncome) == 1300 && Rd<u32>(kLitMoney) == 500 && Rd<u32>(kLitPopularity) == 0x1c,
          "tier: below 4 nothing written");
    Wr<s32>(kLitTier, 199);
    Case(kIncome, kLitTierThis, 0, 0x642a4cu, {}, "tier_income: 199 is level 5");
    Wr<s32>(kLitTier, 200);
    Case(kIncome, kLitTierThis, 0, 0x642a60u, {}, "tier_income: 200 is level 6");
    Wr<s32>(kLitTier, 12);
    Wr<u32>(kLitRows + kLitRowSize + 8, 0xfffffffdu);
    Case(kPopularity, kLitTierThis, 0, 0xfffffffdu, {}, "tier_popularity: 12 is level 1, its +8 -3");
    Check(Rd<u32>(kLitPopularity) == 0x19, "tier_popularity: -3 added");
    Wr<u8>(kLitTierThis + 5, 0);
    Wr<s32>(kLitTier, 30);
    Case(kIncome, kLitTierThis, 0, std::nullopt, {}, "tier_income: this+5 0 (eax the caller's)");
    Case(kPopularity, kLitTierThis, 0, std::nullopt, {}, "tier_popularity: this+5 0 (eax the caller's)");
    Check(Rd<u32>(kLitIncome) == 1300 + 600 + 700 && Rd<u32>(kLitMoney) == 500 + 600 + 700 &&
              Rd<u32>(kLitPopularity) == 0x19,
          "tier: levels 5 and 6 added 600 and 700; this+5 0: nothing written");
}

// A random state: the buildings, the dates, the sums, the city's object and the level table.
void RandomState()
{
    Clear();
    g_salt = static_cast<u32>(g_rng());
    Wr<s32>(kLitHighest, Pick({0, -1, Rnd(1, 5), Rnd(1, kBuildings), kBuildings, kBuildings}));
    Wr<s32>(kLitMonth, Pick({0, 2, 11, 7, 8, Rnd(0, 11), Rnd(0, 11)}));
    Wr<u32>(kLitYear, static_cast<u32>(Pick({Rnd(0, 20), Rnd(0, 20), -1, 0x7fffffff})));
    // How the houses' unrest is spread: weights for above 80, 71 .. 80, 51 .. 70 and 50 or less.
    const int w80 = Pick({0, 1, 3}), w70 = Pick({0, 1, 6}), w50 = Pick({0, 1, 2}), wLow = Pick({0, 2, 8});
    const int inUse = Pick({1, 2, 4});
    for (int b = 0; b < kBuildings + 2; ++b) {
        Wr<u8>(BA(b, 0), static_cast<u8>(Rnd(0, inUse) ? 1 : Pick({0, 2, 3})));
        Wr<u8>(BA(b, 5), static_cast<u8>(Pick({0, 1, 1, Rnd(0, 255)})));
        Wr<u16>(BA(b, 0x10), static_cast<u16>(Pick({0x24, 0xd9, 0x23, 0x124, 0x1d9, Rnd(0, 0x120)})));
        Wr<u16>(BA(b, 0x54), static_cast<u16>(Rnd(0, 0xffff)));
        Wr<u16>(BA(b, 0xb6), static_cast<u16>(Pick({0x8000 | Rnd(0, 255), Rnd(0, 255), 0, 0x8000, 1, Rnd(0, 0xffff)})));
        const int total = w80 + w70 + w50 + wLow;
        const int r = total ? Rnd(1, total) : 0;
        s32 v;
        if (r == 0) {
            v = Rnd(-10, 100);
        }
        else if (r <= w80) {
            v = Pick({81, Rnd(81, 100), 0x7fffffff});
        }
        else if (r <= w80 + w70) {
            v = Pick({71, 80, Rnd(71, 80)});
        }
        else if (r <= w80 + w70 + w50) {
            v = Pick({51, 70, Rnd(51, 70)});
        }
        else {
            v = Pick({50, 0, -1, Rnd(-100, 50), static_cast<int>(0x80000000u)});
        }
        Wr<s32>(BA(b, 0xf4), v);
    }
    Wr<s32>(kLitCount85, Pick({0, Rnd(1, 30), -3, Rnd(1, 3)}));
    Wr<s32>(kLitShareBase, Pick({0, Rnd(1, 50), -7}));
    Wr<s32>(kLitShareA, Rnd(-100, 1000));
    Wr<s32>(kLitShareB, Rnd(-100, 1000));
    for (const u32 at : {kLitBc, kLitC0, kLitC4, kLitC8}) {
        Wr<s32>(at, Pick({0, 0, Rnd(-5, 5), Rnd(1, 1000), 0x7fffffff, -0x7fffffff - 1, 0x100}));
    }
    Wr<u8>(kLitCycleThis, static_cast<u8>(Pick({0, 1, 0x80})));
    Wr<s32>(kLitCityThis + 0x2b18, Pick({0, -3, Rnd(1, 100)}));
    Wr<s32>(kLitCityThis + 0x45a4, Pick({0, Rnd(1, 200), -Rnd(1, 50)}));
    Wr<s32>(kLitCityThis + 0x296c, Rnd(-50, 200));
    Wr<u8>(kLitTierThis + 5, static_cast<u8>(Pick({0, 1, 1, Rnd(0, 255)})));
    Wr<s32>(kLitTier, Pick({Rnd(-5, 3), 4, 11, 12, 23, 24, 35, 36, 59, 60, 99, 100, 199, 200, Rnd(0, 300)}));
    for (u32 k = 0; k < 7 * kLitRowSize / 4; ++k) {
        Wr<u32>(kLitRows + 4 * k, static_cast<u32>(Pick({Rnd(-50, 500), static_cast<int>(g_rng())})));
    }
    for (const u32 at : {kLitIncome, kLitMoney, kLitPopularity}) {
        Wr<u32>(at, static_cast<u32>(Pick({Rnd(0, 10000), static_cast<int>(g_rng())})));
    }
}

// The callees' answers for one call.
void RandomAnswers()
{
    g_salt = static_cast<u32>(g_rng());
    const int above = Pick({0, 2, 3, 4, 5, 9});
    for (s32 &s : g_sanctuary) {
        s = Rnd(1, 14) <= above ? Pick({1, Rnd(1, 50), 0x12300}) : Pick({0, 0, -1, -300, 0x100 - 0x200});
    }
    g_cost = Pick({Rnd(-100, 500), 0, 1000, 0x7fffffff});
}

void RandomCases()
{
    for (int state = 0; state < 40; ++state) {
        RandomState();
        for (int i = 0; i < 30; ++i) {
            RandomAnswers();
            const u32 self = Pick({static_cast<int>(kAnySelf), 0, static_cast<int>(g_rng())});
            Against(kTick, self, 0, nullptr);
            Against(kDec, self, Rnd(0, kBuildings + 1), nullptr);
            Wr<s32>(kLitMonth, Pick({0, 2, 11, Rnd(0, 11)}));
            Against(kSeason, self, 0, nullptr);
            Against(kReset, self, Rnd(0, kBuildings + 1), nullptr);
            Against(kGods, 0, 0, nullptr);
            // A quotient of the smallest number by -1 faults in the original as in ours: not a state the game has.
            const s32 base = Rd<s32>(kLitShareBase);
            const s32 share = Rd<s32>(base ? kLitShareA : kLitShareB);
            const s32 divisor = base ? base : Rd<s32>(kLitCount85);
            if (!(divisor == -1 && static_cast<u32>(share) * static_cast<u32>(g_cost) == 0x80000000u)) {
                Against(kCost, 0, 0, nullptr);
            }
            Against(kUnrest, self, 0, nullptr);
            Wr<u32>(kLitYear, static_cast<u32>(Rnd(0, 20)));
            Wr<s32>(kLitMonth, Rnd(0, 11));
            Against(kYear, kLitCycleThis, 0, nullptr);
            Against(kRatio, kLitCityThis, 0, nullptr);
            Against(kIncome, kLitTierThis, 0, nullptr);
            Against(kPopularity, kLitTierThis, 0, nullptr);
            Wr<s32>(kLitTier, Pick({Rnd(-5, 3), 4, 11, 12, 23, 24, 35, 36, 59, 60, 99, 100, 199, 200, Rnd(0, 300)}));
            Wr<u8>(kLitTierThis + 5, static_cast<u8>(Pick({0, 1, Rnd(0, 255)})));
            Wr<s32>(kLitCityThis + 0x2b18, Pick({0, -3, Rnd(1, 100)}));
            Wr<s32>(kLitCityThis + 0x45a4, Pick({0, Rnd(1, 200), -Rnd(1, 50)}));
            Wr<s32>(kLitCityThis + 0x296c, Rnd(-50, 200));
            Wr<u8>(kLitCycleThis, static_cast<u8>(Pick({0, 1, 0x80})));
        }
    }
}

// --- the registrations

void Registrations()
{
    struct R {
        int f;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        int args;
        ri::Kind kind;
        u32 mask;
        int marks;
    };
    constexpr ri::Kind kS = ri::Kind::kStateful, kP = ri::Kind::kPure;
    const R regs[kFnCount] = {
        {kTick, "orchards_tick", 0x4aa640, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x56, 0xbe}, 0, kS, 0xffffffffu, 8},
        {kDec, "orchard_age_dec", 0x4aa690, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, kS, 0xffffffffu, 2},
        {kSeason, "orchards_season", 0x4aa6d0, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x55, 0x56, 0xbe}, 0, kS, 0xffffffffu,
         18},
        {kReset, "orchard_reset", 0x4aa740, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, kS, 0xffffffffu, 2},
        {kGods, "gods_four_sanct", 0x4e5f30, {0x56, 0x57, 0x33, 0xff, 0xbe, 0xd8, 0x5d, 0xef}, 0, kS, 0xffffffffu, 4},
        {kCost, "bld85_cost_share", 0x518fa0, {0x56, 0x57, 0x6a, 0x08, 0x68, 0x85, 0x00, 0x00}, 0, kS, 0xffffffffu, 4},
        {kUnrest, "unrest_level", 0x519910, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x55, 0x56}, 0, kS, 0xffffffffu, 26},
        {kYear, "year_cycle_chk", 0x565a80, {0x8b, 0x15, 0x04, 0xec, 0x91, 0x00, 0x53, 0x8b}, 0, kP, 0xffffffffu, 12},
        {kRatio, "city_ratio_low", 0x569310, {0x56, 0x57, 0x8b, 0xb9, 0x18, 0x2b, 0x00, 0x00}, 0, kP, 0xffu, 6},
        {kIncome, "tier_income", 0x56fd30, {0x8a, 0x41, 0x05, 0x84, 0xc0, 0x74, 0x7a, 0xa1}, 0, kS, 0u, 14},
        {kPopularity, "tier_popularity", 0x56fdc0, {0x8a, 0x41, 0x05, 0x84, 0xc0, 0x74, 0x71, 0xa1}, 0, kS, 0u, 14},
    };
    for (const R &x : regs) {
        const ri::Replaced &r = *kRegs[x.f];
        // The two functions with no this (0x4e5f30, 0x518fa0) are __cdecl; the others take this in ecx.
        const ri::Conv conv = x.f == kGods || x.f == kCost ? ri::Conv::kCdecl : ri::Conv::kThiscall;
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, %s, mask 0x%x, %d marks", x.name,
                      static_cast<unsigned long>(x.address), conv == ri::Conv::kCdecl ? "__cdecl" : "__thiscall",
                      x.args, x.kind == kP ? "pure" : "stateful", static_cast<unsigned>(x.mask), x.marks);
        Check(std::strcmp(r.name, x.name) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == conv && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == x.mask && r.branches.count == x.marks,
              line);
    }

    // The declared writes: +0xb6 of every building (and +0x54 for the reset); the dword at 0x91ea0c, which nothing
    // here writes, for the two with a callee still the original's; the two unrest levels; the money and the income;
    // the popularity; none for the two pure ones.
    const ri::Region age(kLitBuildings + 0xb6, 2, kLitBuildingSize, kLitBuildingCount);
    const ri::Region harvest(kLitBuildings + 0x54, 2, kLitBuildingSize, kLitBuildingCount);
    const ri::Region nothing(kLitGoodToGet, 4);
    const std::vector<ri::Region> want[kFnCount] = {
        {age},  {age},  {harvest, age},  {harvest, age}, {nothing}, {nothing}, {{kLitUnrestA, 4}, {kLitUnrestB, 4}},
        {},     {},     {{kLitMoney, 4}, {kLitIncome, 4}}, {{kLitPopularity, 4}}};
    bool regions = true;
    for (int f = 0; f < kFnCount; ++f) {
        const ri::Replaced &r = *kRegs[f];
        regions = regions && r.impl.writeCount == static_cast<int>(want[f].size());
        for (std::size_t k = 0; regions && k < want[f].size(); ++k) {
            const ri::Region &a = r.impl.writes[k];
            regions = a.address == want[f][k].address && a.size == want[f][k].size && a.stride == want[f][k].stride &&
                      a.count == want[f][k].count;
        }
    }
    Check(regions, "registrations: the declared writes (+0xb6 and +0x54 of every building, 0x91ea0c, 0xfeb520, "
                   "0xfeb544, 0xfe6a64, 0xfe968c, 0xfe6a68; none for the two pure ones)");

    const auto calls = [](const ri::Replaced &r, std::initializer_list<std::pair<const void *, bool>> list) {
        if (r.calls.count != static_cast<int>(list.size())) {
            return false;
        }
        int k = 0;
        for (const auto &w : list) {
            const ri::Callee &c = r.calls.list[k++];
            const bool twice = c.kind == ri::CalleeKind::kTwice;
            const void *who = twice ? static_cast<const void *>(c.site) : static_cast<const void *>(c.replaced);
            if (twice != w.second || who != w.first) {
                return false;
            }
        }
        return true;
    };
    bool callees = calls(zr::kOrchardsAgeTick,
                         {{&zr::kBuildingIsOrchardTree, false}, {&zr::kOrchardAgeDecrement, false}}) &&
                   calls(zr::kOrchardsSeasonReset, {{&zr::kOrchardHarvestReset, false}}) &&
                   calls(zr::kGodsFourSanctuaries, {{&zr::kGodSanctuaryGetSite, true}}) &&
                   calls(zr::kBuilding85CostShare, {{&zr::kBuildingCostSite, true}});
    for (int f : {kDec, kReset, kUnrest, kYear, kRatio, kIncome, kPopularity}) {
        callees = callees && kRegs[f]->calls.count == 0;
    }
    // The callees' addresses, and the replaced one's convention the fake above follows (this, one argument).
    callees = callees && zr::kBuildingIsOrchardTree.address == kLitIsOrchard &&
              zr::kBuildingIsOrchardTree.convention.conv == ri::Conv::kThiscall &&
              zr::kBuildingIsOrchardTree.convention.args == 1 && zr::kOrchardAgeDecrement.address == kLitAgeDec &&
              zr::kOrchardHarvestReset.address == kLitHarvestReset &&
              zr::kGodSanctuaryGetSite.address == kLitSanctuary && zr::kBuildingCostSite.address == kLitCost;
    Check(callees, "registrations: the callees (orchards_tick: the tree test 0x4a96e0 and orchard_age_dec ours; "
                   "orchards_season: orchard_reset ours; god_sanctuary_get 0x4e8bf0 and building_cost 0x433d50 run "
                   "twice); the seven others call nothing");
    Check(::zeus::kBuildingTable.address == kLitBuildings && ::zeus::kBuildingTable.size == kLitBuildingSize &&
              ::zeus::kBuildingTable.count == kLitBuildingCount,
          "constants: the building table 0x92e658, 0x118 bytes, 4000");
}

} // namespace

int main()
{
    Begin(0);
    WriteJump(kLitIsOrchard, reinterpret_cast<const void *>(&FakeIsOrchard));
    WriteJump(kLitAgeDec, reinterpret_cast<const void *>(&FakeAgeDec));
    WriteJump(kLitHarvestReset, reinterpret_cast<const void *>(&FakeHarvestReset));
    WriteJump(kLitSanctuary, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    Registrations();
    HandCases();
    const long handCompared = g_compared, handWrong = g_wrong;
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model (result, calls, memory, only the "
                  "declared bytes written), %ld wrong", g_compared - handCompared, g_wrong - handWrong);
    Check(g_wrong == handWrong && g_compared > handCompared, line);

    for (int f = 0; f < kFnCount; ++f) {
        const ri::Replaced &r = *kRegs[f];
        std::string unreached;
        for (int k = 0; k < r.branches.count; ++k) {
            if (g_counts[f].size() <= static_cast<std::size_t>(k) || g_counts[f][static_cast<std::size_t>(k)] == 0) {
                unreached += " " + std::to_string(k);
            }
        }
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty(), line);
    }
    Check(!g_outOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
