// Offline test of games/zeus/reimpl/year_month_counters and the matched month and year jobs (matched/) of Zeus.exe
// 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): our functions against what the
// disassembly says they do, on a copy of the game's address range (core::site::g_imageShift) whose callees are jumps
// to fakes (no game, no DLL). The test places its data at addresses it writes as literals (not the implementation's
// constants). Hand-written cases with the whole eax and the memory as literals; random states against a model
// written a second way (by what each function means, not instruction by instruction), with the callees' calls, their
// arguments and their order; after every call, every byte that changed in the watched ranges must be one the
// registration declares (none for a pure one); every branch mark reached. The ten matched functions are in this test
// only when that folder is (not in the public repository): the same cases and model, without branch marks.
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/year_month_counters.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

// --- the game's addresses as the disassembly has them, written here again on purpose

// month_stats_roll 0x462110: the five moved (from, to) and the five copied (from, to).
constexpr u32 kLitB1bc = 0xfeb1bc, kLitB1c0 = 0xfeb1c0, kLitB1c4 = 0xfeb1c4, kLitB1c8 = 0xfeb1c8;
constexpr u32 kLitB1cc = 0xfeb1cc, kLitB1d0 = 0xfeb1d0, kLitB508 = 0xfeb508, kLitB50c = 0xfeb50c;
constexpr u32 kLitB510 = 0xfeb510, kLitB514 = 0xfeb514, kLitB518 = 0xfeb518, kLitB51c = 0xfeb51c;
constexpr u32 kLitB52c = 0xfeb52c, kLitB530 = 0xfeb530, kLitB534 = 0xfeb534;
constexpr u32 kLitEacc = 0x91eacc, kLitEad0 = 0x91ead0, kLitEad4 = 0x91ead4, kLitEad8 = 0x91ead8;
constexpr u32 kLitCount85 = 0x782a9c;
// rating_overall 0x432810 and what its two callees write.
constexpr u32 kLitLowestValue = 0x5f00c8, kLitLowestIndex = 0x7818a8, kLitBelow = 0x7818a4, kLitRating = 0xfead2c;
constexpr u32 kLitRatingLowest = 0x432850, kLitRatingBelow = 0x4328d0;
// houses_pop_sum 0x487110 and pop_req_yearly 0x566d30.
constexpr u32 kLitHighest = 0x91ebf8, kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingCount = 4000;
constexpr u32 kLitRequest = 0xfe916c, kLitHousesSum = 0x487110;
// The matched ones.
constexpr u32 kLitMoney = 0xfe6a64, kLitPopulation = 0xfe6a7c, kLitHistory = 0xfe6a94, kLitHistoryIndex = 0xfe9014;
constexpr u32 kLitHistoryMonths = 0xfe9018, kLitWorkers = 0xfe964c, kLitWageRate = 0xfe9660;
constexpr u32 kLitWagesPaid = 0xfe966c, kLitWagesLast = 0xfe9674;
constexpr u32 kLit9688 = 0xfe9688, kLit968c = 0xfe968c, kLit96a8 = 0xfe96a8, kLit96bc = 0xfe96bc, kLit96c0 = 0xfe96c0;
constexpr u32 kLit96c4 = 0xfe96c4, kLit96c8 = 0xfe96c8, kLit96e0 = 0xfe96e0, kLit96e4 = 0xfe96e4;
constexpr u32 kLitIncomeLast = 0xfe9704, kLitExpenseLast = 0xfe970c, kLitMoneyLast = 0xfe971c;
constexpr u32 kLitAeac = 0xfeaeac, kLitAeb0 = 0xfeaeb0, kLitAef0 = 0xfeaef0, kLitAef4 = 0xfeaef4;
constexpr u32 kLitGovernOn = 0xfeaf28, kLitGovernMonths = 0xfeaf2c, kLitAf38 = 0xfeaf38, kLitAf3c = 0xfeaf3c;
constexpr u32 kLitB1a4 = 0xfeb1a4, kLitB1a8 = 0xfeb1a8, kLitB1fc = 0xfeb1fc, kLitB200 = 0xfeb200;
constexpr u32 kLitB500 = 0xfeb500, kLitB504 = 0xfeb504;
// tick_cycles 0x509dc0: the counters from 0xf13890 down to 0xf1386c and their periods, in the order it moves them.
constexpr u32 kLitCycles[10] = {0xf13890, 0xf1388c, 0xf13888, 0xf13884, 0xf13880,
                                0xf1387c, 0xf13878, 0xf13874, 0xf13870, 0xf1386c};
constexpr s32 kLitPeriods[10] = {4, 8, 16, 24, 32, 64, 128, 256, 384, 768};

u32 BA(u32 building, u32 field)
{
    return kLitBuildings + building * kLitBuildingSize + field;
}

// --- the callees: each records the call (with what it reads that tells the order) and answers from its own model

u32 g_lowestValue = 0, g_lowestIndex = 0, g_below = 0, g_housesAnswer = 0;

// rating_lowest 0x432850, __cdecl, no arguments: the lowest value and its index.
int __cdecl FakeRatingLowest()
{
    g_calls.push_back({kLitRatingLowest, 0, 0, 0});
    Wr<u32>(kLitLowestValue, g_lowestValue);
    Wr<u32>(kLitLowestIndex, g_lowestIndex);
    return static_cast<int>(0xdead0000u | g_lowestIndex);
}
// rating_count_below 0x4328d0, __cdecl, no arguments: reads the lowest value (recorded: it must be called second).
int __cdecl FakeRatingBelow()
{
    g_calls.push_back({kLitRatingBelow, 0, Rd<s32>(kLitLowestValue), 0});
    Wr<u32>(kLitBelow, g_below);
    return static_cast<int>(0xbeef0000u);
}
// houses_pop_sum 0x487110 (replaced), __cdecl, no arguments: records the request flag it finds.
int __cdecl FakeHousesSum()
{
    g_calls.push_back({kLitHousesSum, 0, Rd<s32>(kLitRequest), 0});
    return static_cast<int>(g_housesAnswer);
}

// --- the functions

enum Fn {
    kMonth,
    kRating,
    kHouses,
    kRequest,
    kPay,
    kYearWages,
    kYearPair,
    kYearE4,
    kYearB1a8,
    kYearAef4,
    kYearTotals,
    kPopRecord,
    kGovern,
    kTick,
    kFnAll,
};
#if defined(ZEUS_MATCHED_TESTS)
constexpr int kFnCount = kFnAll;
#else
constexpr int kFnCount = kPay; // the matched ones come last
#endif

int Ours(int f, int a)
{
    switch (f) {
    case kMonth: return zr::MonthStatsRollover();
    case kRating: return zr::RatingOverallUpdate(a);
    case kHouses: return zr::HousesPopulationSum();
    case kRequest: return zr::PopulationRequestYearly();
#if defined(ZEUS_MATCHED_TESTS)
    case kPay: return zr::matched::pay_wages();
    case kYearWages: return zr::matched::year_wages_roll();
    case kYearPair: return zr::matched::year_roll_pair();
    case kYearE4: return zr::matched::year_roll_e4();
    case kYearB1a8: return zr::matched::year_roll_b1a8();
    case kYearAef4: return zr::matched::year_roll_aef4();
    case kYearTotals: return zr::matched::year_totals();
    case kPopRecord: return zr::matched::pop_record_month();
    case kGovern: return zr::matched::govern_months();
    case kTick: return zr::matched::tick_cycles();
#endif
    default: return 0;
    }
}

// --- the model, written a second way

// A dword moved to another and set to 0; the value moved.
s32 Roll(u32 from, u32 to)
{
    const s32 v = Rd<s32>(from);
    Wr<s32>(to, v);
    Wr<s32>(from, 0);
    return v;
}
s32 Model(int f)
{
    switch (f) {
    case kMonth: {
        // Five of the month's values become last month's (the one 4 bytes below) and 0.
        for (u32 now : {kLitB1c4, kLitB1d0, kLitB510, kLitB51c, kLitB534}) {
            Roll(now, now - 4);
        }
        // Five copied in from elsewhere.
        const std::pair<u32, u32> copies[] = {
            {kLitEad0, kLitB1c8}, {kLitEacc, kLitB508}, {kLitEad4, kLitB1bc},
            {kLitEad8, kLitB514}, {kLitCount85, kLitB52c}};
        for (const auto &c : copies) {
            Wr<u32>(c.second, Rd<u32>(c.first));
        }
        return 0;
    }
    case kRating: {
        FakeRatingLowest();
        FakeRatingBelow();
        const s32 sum = static_cast<s32>(Rd<u32>(kLitLowestValue) + Rd<u32>(kLitBelow));
        Wr<s32>(kLitRating, std::clamp<s32>(sum, 0, 100));
        return sum;
    }
    case kHouses: {
        u32 sum = 0;
        const s32 highest = Rd<s32>(kLitHighest);
        for (s32 b = 1; b <= highest; ++b) {
            const u8 state = Rd<u8>(BA(static_cast<u32>(b), 0));
            const bool skipped = state == 0 || state == 2 || state == 5 || state == 6;
            if (!skipped && Rd<u8>(BA(static_cast<u32>(b), 5)) != 0) {
                sum += static_cast<u32>(static_cast<s32>(Rd<s16>(BA(static_cast<u32>(b), 0x1c))));
            }
        }
        return static_cast<s32>(sum);
    }
    case kRequest:
        Wr<s32>(kLitRequest, 1);
        return FakeHousesSum();
    case kPay: {
        // The rate times the workers in 32 bits, divided by 120 towards 0 (the two magic multiplications are /10
        // and /12, each towards 0, which is the same).
        const s32 product = static_cast<s32>(Rd<u32>(kLitWorkers) * Rd<u32>(kLitWageRate));
        const s32 month = product / 120;
        Wr<u32>(kLitMoney, Rd<u32>(kLitMoney) - static_cast<u32>(month));
        const u32 paid = Rd<u32>(kLitWagesPaid) + static_cast<u32>(month);
        Wr<u32>(kLitWagesPaid, paid);
        return static_cast<s32>(paid);
    }
    case kYearWages: return Roll(kLitWagesPaid, kLitWagesLast);
    case kYearPair:
        Roll(kLit96bc, kLit96c0);
        Roll(kLit96c4, kLit96c8);
        return 0;
    case kYearE4: return Roll(kLit96e4, kLit96e0);
    case kYearB1a8: return Roll(kLitB1a8, kLitB1a4);
    case kYearAef4: return Roll(kLitAef4, kLitAef0);
    case kYearTotals: {
        const u32 b200 = Rd<u32>(kLitB200), aeb0 = Rd<u32>(kLitAeb0), af38 = Rd<u32>(kLitAf38);
        const u32 n968c = Rd<u32>(kLit968c);
        Roll(kLitB500, kLitB504);
        Roll(kLitAeb0, kLitAeac);
        Roll(kLitB200, kLitB1fc);
        Roll(kLitAf38, kLitAf3c);
        Roll(kLit968c, kLit9688);
        Wr<u32>(kLitIncomeLast, Rd<u32>(kLit96a8) + Rd<u32>(kLit96c0) + n968c + b200 + aeb0);
        Wr<u32>(kLitExpenseLast, Rd<u32>(kLit96e0) + Rd<u32>(kLitWagesLast) + Rd<u32>(kLit96c8) + af38);
        const s32 money = Rd<s32>(kLitMoney);
        Wr<s32>(kLitMoneyLast, money);
        return money;
    }
    case kPopRecord: {
        // The store goes where the index points (it may be the index itself); the index is read again after it.
        Wr<s32>(kLitHistory + Rd<u32>(kLitHistoryIndex) * 4u, Rd<s32>(kLitPopulation));
        const s32 next = static_cast<s32>(Rd<u32>(kLitHistoryIndex) + 1u);
        Wr<s32>(kLitHistoryIndex, next < 2400 ? next : 0);
        Wr<u32>(kLitHistoryMonths, Rd<u32>(kLitHistoryMonths) + 1u);
        return next;
    }
    case kGovern: {
        const s32 on = Rd<s32>(kLitGovernOn);
        if (on != 0) {
            Wr<u32>(kLitGovernMonths, Rd<u32>(kLitGovernMonths) - 1u);
        }
        return on;
    }
    case kTick: {
        s32 last = 0;
        for (int k = 0; k < 10; ++k) {
            last = static_cast<s32>(Rd<u32>(kLitCycles[k]) + 1u);
            Wr<s32>(kLitCycles[k], last >= kLitPeriods[k] ? 0 : last);
        }
        return last;
    }
    default: return 0;
    }
}

// --- the watched ranges: what a call may change is looked for in these (the ratings, the type counts, the city's
// globals, the building array, the tick counters, the saved city block)

struct Range {
    u32 low, size;
};
const Range kWatched[] = {{0x5f0000, 0x1000},  {0x781000, 0x2000},
                          {0x91e000, 0x2000},  {kLitBuildings, kLitBuildingCount * kLitBuildingSize},
                          {0xf13000, 0x1000},  {0xfe6000, 0x6000}};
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
                if (a >= w.address && a < w.address + w.stride * w.count) {
                    in = (a - w.address) % w.stride < w.size;
                }
            }
            outside += !in;
        }
    }
    return outside;
}

std::vector<Entry> g_all;

// Ours against the model on the current state; the state is left as ours made it. want, when given, is the whole eax.
bool Compare(int f, int a, const char *what, const u32 *want = nullptr)
{
    const Entry &e = g_all[static_cast<std::size_t>(f)];
    const ri::Replaced &reg = *e.reg;
    const std::vector<u8> before = Save();
    g_calls.clear();
    u32 got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = static_cast<u32>(Ours(f, a));
        g_marks[static_cast<std::size_t>(f)].resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            g_marks[static_cast<std::size_t>(f)][static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    const std::vector<u8> after = Save();
    Load(before);
    g_calls.clear();
    const u32 model = static_cast<u32>(Model(f));
    const bool sameCalls = calls == g_calls;
    const bool sameMemory = after == Save();
    Load(after);
    const long outside = OutsideDeclared(before, after, reg);
    const bool ok = got == model && sameCalls && sameMemory && outside == 0 && (!want || got == *want);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line,
                      "%s: %s(%d) = 0x%08x (model 0x%08x%s); calls %s; memory %s; %ld byte(s) outside the declared",
                      what ? what : "random", reg.name, a, static_cast<unsigned>(got), static_cast<unsigned>(model),
                      want && got != *want ? ", not the expected literal" : "",
                      sameCalls ? "as the model's" : "not the model's",
                      sameMemory ? "as the model's" : "not the model's",
                      outside);
        Check(ok, line);
    }
    return ok;
}
bool Present(int f)
{
    return f < kFnCount;
}
// A hand-written case: the whole eax as a literal and the model agreeing; the memory checked by the caller.
void Case(int f, int a, u32 eax, const char *what)
{
    if (Present(f)) {
        Compare(f, a, what, &eax);
    }
}
void Mem32(u32 address, u32 want, const char *what)
{
    char line[200];
    std::snprintf(line, sizeof line, "%s: [0x%x] = 0x%08x, expected 0x%08x", what, static_cast<unsigned>(address),
                  static_cast<unsigned>(Rd<u32>(address)), static_cast<unsigned>(want));
    Check(Rd<u32>(address) == want, line);
}

// --- states

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
    g_lowestValue = g_lowestIndex = g_below = g_housesAnswer = 0;
}
void Building(u32 b, u8 state, u8 house, s16 people)
{
    Wr<u8>(BA(b, 0), state);
    Wr<u8>(BA(b, 5), house);
    Wr<s16>(BA(b, 0x1c), people);
}
u32 RandomValue()
{
    switch (Rnd(0, 4)) {
    case 0: return 0;
    case 1: return static_cast<u32>(Rnd(-200, 200));
    case 2: return static_cast<u32>(Pick({0x7fffffff, static_cast<int>(0x80000000u), -1, 1, 100, 99}));
    default: return g_rng();
    }
}
void RandomState()
{
    Clear();
    Fill(0x91e000, 0x2000);
    Fill(0xfe6000, 0x6000);
    Fill(0x781000, 0x2000);
    Fill(0x5f0000, 0x1000);
    Fill(0xf13000, 0x1000);
    for (u32 a : {kLitB1c4, kLitB1d0, kLitB510, kLitB51c, kLitB534, kLitEacc, kLitEad0, kLitEad4, kLitEad8,
                  kLitCount85, kLitMoney, kLitWorkers, kLitWageRate, kLitWagesPaid, kLit968c, kLit96a8, kLit96bc,
                  kLit96c0, kLit96c4, kLit96c8, kLit96e0, kLit96e4, kLitAeb0, kLitAef4, kLitAf38, kLitB1a8, kLitB200,
                  kLitB500, kLitWagesLast, kLitPopulation, kLitHistoryMonths, kLitGovernMonths}) {
        Wr<u32>(a, RandomValue());
    }
    Wr<s32>(kLitWorkers, OneIn(4) ? static_cast<s32>(g_rng()) : Rnd(-500, 5000));
    Wr<s32>(kLitWageRate, OneIn(4) ? static_cast<s32>(g_rng()) : Rnd(-5, 60));
    Wr<s32>(kLitGovernOn, Pick({0, 0, 1, 2, -1, static_cast<int>(0x80000000u)}));
    // The history's index: in the history, or the index or the months themselves (the original does not check it).
    Wr<s32>(kLitHistoryIndex, OneIn(6) ? Pick({2398, 2399, 2400, 2401}) : Rnd(0, 2399));
    if (Rd<s32>(kLitHistoryIndex) == 2400) {
        Wr<s32>(kLitPopulation, Pick({0, 5, 2398, 2399, 2400, 70000})); // the population is the next index
    }
    for (int k = 0; k < 10; ++k) {
        Wr<s32>(kLitCycles[k], OneIn(5) ? static_cast<s32>(RandomValue()) : Rnd(-1, kLitPeriods[k] + 1));
    }
    // The buildings: their count (none, a few, every one), their states and houses.
    const s32 highest = OneIn(8) ? Pick({0, -1, -100, static_cast<int>(0x80000000u)})
                                 : (OneIn(10) ? Rnd(3990, 3999) : Rnd(1, 120));
    Wr<s32>(kLitHighest, highest);
    for (s32 b = 0; b <= std::min(highest + 1, 3999); ++b) {
        Building(static_cast<u32>(b), static_cast<u8>(Pick({0, 1, 2, 3, 4, 5, 6, 7, 0x80, 0xff})),
                 static_cast<u8>(OneIn(3) ? 0 : Rnd(1, 255)),
                 static_cast<s16>(OneIn(5) ? Rnd(-32768, 32767) : Rnd(0, 300)));
    }
    // The callees' answers.
    g_lowestValue = RandomValue();
    g_lowestIndex = static_cast<u32>(Rnd(0, 6));
    g_below = OneIn(3) ? RandomValue() : static_cast<u32>(Rnd(0, 7) * 5);
    if (OneIn(3)) {
        g_lowestValue = static_cast<u32>(Rnd(-20, 120));
    }
    g_housesAnswer = RandomValue();
}

// --- the hand-written cases (each result read from the disassembly)

void HandCases()
{
    // month_stats_roll: every source a different value; eax is 0, set at 0x46217a.
    Clear();
    {
        u32 v = 0x1000;
        for (u32 a : {kLitB1c4, kLitB1d0, kLitB510, kLitB51c, kLitB534, kLitEacc, kLitEad0, kLitEad4, kLitEad8,
                      kLitCount85}) {
            Wr<u32>(a, v++);
        }
        Wr<u32>(kLitB1c0, 0xaaaa);
        Case(kMonth, 0, 0, "month: ten values moved");
        const std::pair<u32, u32> want[] = {
            {kLitB1c0, 0x1000}, {kLitB1cc, 0x1001}, {kLitB50c, 0x1002}, {kLitB518, 0x1003}, {kLitB530, 0x1004},
            {kLitB508, 0x1005}, {kLitB1c8, 0x1006}, {kLitB1bc, 0x1007}, {kLitB514, 0x1008}, {kLitB52c, 0x1009},
            {kLitB1c4, 0},      {kLitB1d0, 0},      {kLitB510, 0},      {kLitB51c, 0},      {kLitB534, 0}};
        for (const auto &w : want) {
            Mem32(w.first, w.second, "month: after");
        }
    }

    // rating_overall: the sum of the two values the callees write, clamped to 0 .. 100 when stored; eax the sum.
    struct RatingCase {
        s32 lowest, below;
        u32 eax, stored;
        const char *what;
    };
    const RatingCase ratings[] = {
        {60, 50, 110, 100, "rating: 60 + 50, at 100 or above (0x43282a taken)"},
        {50, 50, 100, 100, "rating: 50 + 50, exactly 100"},
        {49, 50, 99, 99, "rating: 49 + 50, 99 stored as it is"},
        {0, 0, 0, 0, "rating: 0 + 0, not below 0 (0x43282e taken)"},
        {30, -40, 0xfffffff6u, 0, "rating: 30 - 40, below 0: 0 stored, eax -10"},
        {0x7fffffff, 1, 0x80000000u, 0, "rating: the sum wraps to the lowest int: below 0"},
    };
    for (const RatingCase &r : ratings) {
        Clear();
        g_lowestValue = static_cast<u32>(r.lowest);
        g_lowestIndex = 3;
        g_below = static_cast<u32>(r.below);
        Wr<u32>(kLitRating, 0x55);
        Case(kRating, 0x1234, r.eax, r.what);
        Mem32(kLitRating, r.stored, r.what);
    }

    // houses_pop_sum.
    Clear();
    Wr<s32>(kLitHighest, 0);
    Building(1, 1, 1, 77);
    Case(kHouses, 0, 0, "houses: no buildings (0x48711b taken)");
    Wr<s32>(kLitHighest, -5);
    Case(kHouses, 0, 0, "houses: a negative count, no buildings");
    Clear();
    Wr<s32>(kLitHighest, 9);
    Building(0, 1, 1, 1000); // building 0 is not looked at
    Building(1, 1, 1, 10);
    Building(2, 0, 1, 20);  // state 0
    Building(3, 5, 1, 40);  // state 5
    Building(4, 2, 1, 80);  // state 2
    Building(5, 6, 1, 160); // state 6
    Building(6, 3, 0, 320); // +5 is 0
    Building(7, 7, 9, -3);  // counted, negative
    Building(8, 0xff, 1, 500);
    Building(9, 4, 1, static_cast<s16>(0x8000));
    Building(10, 1, 1, 2000); // past the count
    Case(kHouses, 0, static_cast<u32>(10 - 3 + 500 - 32768), "houses: nine buildings, four counted");

    // pop_req_yearly: the flag set to 1 before the jump to houses_pop_sum, whose eax is returned whole.
    Clear();
    g_housesAnswer = 0x12345678;
    Case(kRequest, 0, 0x12345678, "request: the sum's eax");
    Mem32(kLitRequest, 1, "request: the flag");

    // pay_wages: 1000 * 30 / 10 / 12 = 250.
    Clear();
    Wr<s32>(kLitWorkers, 1000);
    Wr<s32>(kLitWageRate, 30);
    Wr<s32>(kLitMoney, 5000);
    Wr<s32>(kLitWagesPaid, 100);
    Case(kPay, 0, 350, "wages: 250 this month");
    Mem32(kLitMoney, 4750, "wages: the money");
    Mem32(kLitWagesPaid, 350, "wages: paid");
    // -1300 / 10 = -130, / 12 = -10 (towards 0).
    Wr<s32>(kLitWorkers, -1300);
    Wr<s32>(kLitWageRate, 1);
    Wr<s32>(kLitMoney, 0);
    Wr<s32>(kLitWagesPaid, 0);
    Case(kPay, 0, 0xfffffff6u, "wages: a negative product, towards 0");
    Mem32(kLitMoney, 10, "wages: the money");
    // 0x10000 * 0x10000 wraps to 0.
    Wr<s32>(kLitWorkers, 0x10000);
    Wr<s32>(kLitWageRate, 0x10000);
    Wr<s32>(kLitMoney, 7);
    Wr<s32>(kLitWagesPaid, 9);
    Case(kPay, 0, 9, "wages: the product wraps to 0");
    Mem32(kLitMoney, 7, "wages: the money");

    // The year's rolls.
    Clear();
    Wr<s32>(kLitWagesPaid, 777);
    Case(kYearWages, 0, 777, "year wages: 777 moved");
    Mem32(kLitWagesLast, 777, "year wages: last year's");
    Mem32(kLitWagesPaid, 0, "year wages: this year's");
    Wr<s32>(kLit96bc, 11);
    Wr<s32>(kLit96c4, -12);
    Case(kYearPair, 0, 0, "year pair: eax 0");
    Mem32(kLit96c0, 11, "year pair");
    Mem32(kLit96c8, 0xfffffff4u, "year pair");
    Mem32(kLit96bc, 0, "year pair");
    Mem32(kLit96c4, 0, "year pair");
    Wr<s32>(kLit96e4, 0x13579);
    Case(kYearE4, 0, 0x13579, "year e4: moved");
    Mem32(kLit96e0, 0x13579, "year e4");
    Mem32(kLit96e4, 0, "year e4");
    Wr<u32>(kLitB1a8, 0x80000001u);
    Case(kYearB1a8, 0, 0x80000001u, "year b1a8: moved");
    Mem32(kLitB1a4, 0x80000001u, "year b1a8");
    Mem32(kLitB1a8, 0, "year b1a8");
    Wr<s32>(kLitAef4, -1);
    Case(kYearAef4, 0, 0xffffffffu, "year aef4: moved");
    Mem32(kLitAef0, 0xffffffffu, "year aef4");
    Mem32(kLitAef4, 0, "year aef4");

    // year_totals: after the other moves (96c0 = 1, 96c8 = 2, 96e0 = 4, 9674 = 8 are last year's already).
    Clear();
    Wr<s32>(kLit96c0, 1);
    Wr<s32>(kLit96c8, 2);
    Wr<s32>(kLit96e0, 4);
    Wr<s32>(kLitWagesLast, 8);
    Wr<s32>(kLit96a8, 0x10);
    Wr<s32>(kLit968c, 0x100);
    Wr<s32>(kLitB200, 0x1000);
    Wr<s32>(kLitAeb0, 0x10000);
    Wr<s32>(kLitAf38, 0x100000);
    Wr<s32>(kLitB500, 0x1000000);
    Wr<s32>(kLitMoney, -42);
    Case(kYearTotals, 0, 0xffffffd6u, "year totals: eax the money");
    Mem32(kLitIncomeLast, 0x11111, "year totals: income");
    Mem32(kLitExpenseLast, 0x10000e, "year totals: expense");
    Mem32(kLitMoneyLast, 0xffffffd6u, "year totals: money");
    Mem32(kLit9688, 0x100, "year totals");
    Mem32(kLitB1fc, 0x1000, "year totals");
    Mem32(kLitAeac, 0x10000, "year totals");
    Mem32(kLitAf3c, 0x100000, "year totals");
    Mem32(kLitB504, 0x1000000, "year totals");
    for (u32 a : {kLit968c, kLitB200, kLitAeb0, kLitAf38, kLitB500}) {
        Mem32(a, 0, "year totals: this year's");
    }

    // pop_record_month.
    Clear();
    Wr<s32>(kLitPopulation, 1234);
    Wr<s32>(kLitHistoryIndex, 5);
    Wr<s32>(kLitHistoryMonths, 7);
    Case(kPopRecord, 0, 6, "history: index 5");
    Mem32(kLitHistory + 20, 1234, "history: the month");
    Mem32(kLitHistoryIndex, 6, "history: the index");
    Mem32(kLitHistoryMonths, 8, "history: the months");
    Wr<s32>(kLitHistoryIndex, 2399);
    Case(kPopRecord, 0, 2400, "history: the last month, back to 0 (0x5676f2 not taken)");
    Mem32(kLitHistoryIndex, 0, "history: the index");
    // Index 2400 is the index itself: the population becomes the index, read again.
    Wr<s32>(kLitHistoryIndex, 2400);
    Wr<s32>(kLitPopulation, 5000);
    Case(kPopRecord, 0, 5001, "history: index 2400 writes the index");
    Mem32(kLitHistoryIndex, 0, "history: the index");
    Wr<s32>(kLitHistoryIndex, 2400);
    Wr<s32>(kLitPopulation, 30);
    Case(kPopRecord, 0, 31, "history: index 2400, the population 30 becomes the index");
    Mem32(kLitHistoryIndex, 31, "history: the index");

    // govern_months.
    Clear();
    Wr<s32>(kLitGovernOn, 1);
    Wr<s32>(kLitGovernMonths, 3);
    Case(kGovern, 0, 1, "govern: on");
    Mem32(kLitGovernMonths, 2, "govern: one month less");
    Wr<s32>(kLitGovernOn, 0);
    Case(kGovern, 0, 0, "govern: off (0x567817 taken)");
    Mem32(kLitGovernMonths, 2, "govern: unchanged");
    Wr<u32>(kLitGovernOn, 0x80000000u);
    Wr<s32>(kLitGovernMonths, 0);
    Case(kGovern, 0, 0x80000000u, "govern: any value not 0 is on");
    Mem32(kLitGovernMonths, 0xffffffffu, "govern: below 0");

    // tick_cycles: eax is the last counter plus 1, before it goes back to 0.
    Clear();
    Case(kTick, 0, 1, "ticks: all from 0");
    for (int k = 0; k < 10; ++k) {
        Mem32(kLitCycles[k], 1, "ticks: up by 1");
    }
    for (int k = 0; k < 10; ++k) {
        Wr<s32>(kLitCycles[k], kLitPeriods[k] - 1);
    }
    Case(kTick, 0, 768, "ticks: all at their period");
    for (int k = 0; k < 10; ++k) {
        Mem32(kLitCycles[k], 0, "ticks: back to 0");
    }
    Wr<s32>(kLitCycles[9], 1000);
    Wr<s32>(kLitCycles[0], -5);
    Case(kTick, 0, 1001, "ticks: past the period");
    Mem32(kLitCycles[9], 0, "ticks: back to 0");
    Mem32(kLitCycles[0], 0xfffffffcu, "ticks: below 0 kept");
}

} // namespace

int main()
{
    Begin(static_cast<std::size_t>(kFnCount));
    WriteJump(kLitRatingLowest, reinterpret_cast<const void *>(&FakeRatingLowest));
    WriteJump(kLitRatingBelow, reinterpret_cast<const void *>(&FakeRatingBelow));
    WriteJump(kLitHousesSum, reinterpret_cast<const void *>(&FakeHousesSum));

    // The registrations, as the disassembly gives them (ours and model are not used through Entry here).
    const auto stateful = ri::Kind::kStateful;
    const auto cdecl_ = ri::Conv::kCdecl;
    std::vector<Literal> literals = {
        {0x462110, {0x8b, 0x0d, 0xc4, 0xb1, 0xfe, 0x00, 0x8b, 0x15}, {},
         {{0xfeb1bc, 24}, {0xfeb508, 24}, {0xfeb52c, 12}}},
        {0x432810, {0xe8, 0x3b, 0x00, 0x00, 0x00, 0xe8, 0xb6, 0x00}, {0x432850, 0x4328d0},
         {{0x5f00c8, 4}, {0x7818a4, 8}, {0xfead2c, 4}}},
        {0x487110, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x33, 0xc0}, {}, {}},
        {0x566d30, {0xc7, 0x05, 0x6c, 0x91, 0xfe, 0x00, 0x01, 0x00}, {0x487110}, {{0xfe916c, 4}}},
    };
    g_all = {
        {&zr::kMonthStatsRollover, nullptr, nullptr, "month_stats_roll", 0x462110, cdecl_, 0, stateful, 0xffffffffu, 0},
        {&zr::kRatingOverallUpdate, nullptr, nullptr, "rating_overall", 0x432810, cdecl_, 1, stateful, 0xffffffffu, 4},
        {&zr::kHousesPopulationSum, nullptr, nullptr, "houses_pop_sum", 0x487110, cdecl_, 0, ri::Kind::kPure,
         0xffffffffu, 14},
        {&zr::kPopulationRequestYearly, nullptr, nullptr, "pop_req_yearly", 0x566d30, cdecl_, 0, stateful, 0xffffffffu,
         0},
    };
#if defined(ZEUS_MATCHED_TESTS)
    const std::vector<Literal> matchedLiterals = {
        {0x488740, {0x8b, 0x0d, 0x60, 0x96, 0xfe, 0x00, 0xb8, 0x67}, {}, {{0xfe6a64, 4}, {0xfe966c, 4}}},
        {0x488790, {0xa1, 0x6c, 0x96, 0xfe, 0x00, 0xc7, 0x05, 0x6c}, {}, {{0xfe966c, 4}, {0xfe9674, 4}}},
        {0x4887b0, {0xa1, 0xbc, 0x96, 0xfe, 0x00, 0x8b, 0x0d, 0xc4}, {}, {{0xfe96bc, 16}}},
        {0x4887e0, {0xa1, 0xe4, 0x96, 0xfe, 0x00, 0xc7, 0x05, 0xe4}, {}, {{0xfe96e0, 8}}},
        {0x488800, {0xa1, 0xa8, 0xb1, 0xfe, 0x00, 0xc7, 0x05, 0xa8}, {}, {{0xfeb1a4, 8}}},
        {0x488820, {0xa1, 0xf4, 0xae, 0xfe, 0x00, 0xc7, 0x05, 0xf4}, {}, {{0xfeaef0, 8}}},
        {0x488840, {0xa1, 0x00, 0xb5, 0xfe, 0x00, 0x8b, 0x0d, 0xb0}, {},
         {{0xfe9688, 8}, {0xfe9704, 4}, {0xfe970c, 4}, {0xfe971c, 4}, {0xfeaeac, 8}, {0xfeaf38, 8}, {0xfeb1fc, 8},
          {0xfeb500, 8}}},
        // The history (2,400 dwords from 0xfe6a94), the index after it and the months.
        {0x5676d0, {0xa1, 0x14, 0x90, 0xfe, 0x00, 0x8b, 0x0d, 0x7c}, {}, {{0xfe6a94, 2400 * 4 + 8}}},
        {0x567810, {0xa1, 0x28, 0xaf, 0xfe, 0x00, 0x85, 0xc0, 0x74}, {}, {{0xfeaf2c, 4}}},
        {0x509dc0, {0xa1, 0x90, 0x38, 0xf1, 0x00, 0x33, 0xc9, 0x40}, {}, {{0xf1386c, 40}}},
    };
    literals.insert(literals.end(), matchedLiterals.begin(), matchedLiterals.end());
    const std::pair<const ri::Replaced *, std::pair<const char *, DWORD>> matchedRegs[] = {
        {&zr::kPayWages, {"pay_wages", 0x488740}},          {&zr::kYearWagesRoll, {"year_wages_roll", 0x488790}},
        {&zr::kYearRollPair, {"year_roll_pair", 0x4887b0}}, {&zr::kYearRollE4, {"year_roll_e4", 0x4887e0}},
        {&zr::kYearRollB1a8, {"year_roll_b1a8", 0x488800}}, {&zr::kYearRollAef4, {"year_roll_aef4", 0x488820}},
        {&zr::kYearTotals, {"year_totals", 0x488840}},      {&zr::kPopRecordMonth, {"pop_record_month", 0x5676d0}},
        {&zr::kGovernMonths, {"govern_months", 0x567810}},  {&zr::kTickCycles, {"tick_cycles", 0x509dc0}},
    };
    for (const auto &m : matchedRegs) {
        g_all.push_back(
            {m.first, nullptr, nullptr, m.second.first, m.second.second, cdecl_, 0, stateful, 0xffffffffu, 0});
    }
#endif
    Registrations(g_all, literals);
    Check(zr::kRatingLowest.address == kLitRatingLowest && zr::kRatingCountBelow.address == kLitRatingBelow,
          "callees: rating_lowest 0x432850, rating_count_below 0x4328d0 (both replaced)");

    HandCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 80; ++state) {
        RandomState();
        for (int f = 0; f < kFnCount; ++f) {
            for (int i = 0; i < 3; ++i) {
                ++compared;
                wrong += !Compare(f, static_cast<int>(g_rng()), nullptr);
            }
        }
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "random states: %ld calls against the model (result, callees' calls, memory, only the declared "
                  "bytes written), %ld wrong",
                  compared, wrong);
    Check(wrong == 0, line);
    return End(g_all);
}
