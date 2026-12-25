// Offline test of games/zeus/reimpl/city/labor_available (0x4865a0), against what the disassembly of Zeus.exe 2.1.4.0
// says it does, on a copy of the game's address range with fake callees (no game, no DLL). The test places its data at
// addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: all of eax, all of the copy's memory, the
// callees' calls in order (with the people left at each), only declared bytes written, every branch mark reached; some
// of the states also with the tables at another place (figure/test_moved_tables.h). This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/city/labor_available.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitWageFn = 0x569610, kLitRecount = 0x4de210, kLitRoadFn = 0x4a3b40, kLitCostFn = 0x433d50;
constexpr u32 kLitAvailable = 0xfe9580, kLitSoldiers = 0xfeb458, kLitDifficulty = 0xf2a988, kLitPopularity = 0xfe6a70;
constexpr u32 kLitHouseCount = 0x91ec7c, kLitCity = 0xfe91e8, kLitMapFirst = 0xda2f80, kLitLabels = 0xc4f288;

int g_wage = 0;     // what 0x569610 answers
u32 g_soldiers = 0; // what the recount finds
int g_cost = 0;     // the workers of a building: of the type 0x88, twice as many of the type 0x84

int __cdecl FakeWage()
{
    Record(kLitWageFn, 0);
    return g_wage;
}
int __cdecl FakeRecount()
{
    Record(kLitRecount, 0, Rd<u32>(kLitAvailable));
    Wr<u32>(kLitSoldiers, g_soldiers);
    return static_cast<int>(Hash(3, 4));
}
int __cdecl FakeRoad(int x, int y, int size)
{
    Record(kLitRoadFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size));
    const u32 h = Hash(static_cast<u32>(x), static_cast<u32>(y));
    if (h % 3 == 0) {
        return 0;
    }
    Wr<u32>(0xf13940, h);
    Wr<u32>(0xf13944, h + 1);
    return h % 3 == 1 ? 1 : 0x100;
}
int __cdecl FakeCost(int type, int kind)
{
    Record(kLitCostFn, 0, static_cast<u32>(type), static_cast<u32>(kind), Rd<u32>(kLitAvailable));
    return type == 0x88 ? g_cost : g_cost * 2;
}

// --- the model, from what the disassembly means

int Model()
{
    const s32 popularity = Rd<s32>(kLitPopularity);
    int step = 0;
    for (const s32 from : {20, 35, 65, 80}) {
        step += popularity >= from ? 1 : 0;
    }
    const s32 percent = Rd<s32>(0x6335c4 + 4 * Rd<u32>(kLitDifficulty)) +
                        Rd<s32>(0x6335d8 + 4 * static_cast<u32>(FakeWage())) +
                        Rd<s32>(0x6335f0 + 4 * static_cast<u32>(step));
    const s32 houses = Rd<s32>(kLitHouseCount);
    Wr<s32>(0x91ec80, std::max(houses, 0));
    s64 people = 0;
    for (s32 k = 0; k < houses; ++k) {
        const u32 b = static_cast<u32>(static_cast<s32>(Rd<s16>(kLitHouses + 2 * static_cast<u32>(k))));
        const s16 type = Rd<s16>(Building(b, 0x10));
        if (type < 9 || type > 14) {
            people += std::max<s16>(Rd<s16>(Building(b, 0x1c)), 0);
        }
    }
    const s32 share = static_cast<s32>(static_cast<u32>(people * percent)); // the product's low half
    s32 left = share < 0 ? -static_cast<s32>(-static_cast<s64>(share) / 100) : share / 100;
    Wr<s32>(kLitAvailable, left);
    FakeRecount();
    left -= 6 * Rd<s32>(kLitSoldiers);
    Wr<s32>(kLitAvailable, left);
    const s32 highest = Rd<s32>(kLitHighest);
    const auto tile = [](u32 b) {
        return Rd<u8>(kLitLabels + Rd<u32>(kLitMapFirst) +
                      static_cast<u32>(Rd<s16>(Building(b, 0x26)) + 228 * Rd<s16>(Building(b, 0x28))));
    };
    for (s32 i = 1; i <= highest; ++i) {
        const u32 b = static_cast<u32>(i);
        const u16 type = Rd<u16>(Building(b, 0x10));
        if (Rd<u8>(Building(b, 0)) != 1 || (type != 0x84 && type != 0x88)) {
            continue;
        }
        Wr<u16>(Building(b, 0x40), 0);
        if (type == 0x88) {
            if (Rd<u8>(Building(b, 0xc4)) % 2 == 1 ||
                !FakeRoad(Rd<s16>(Building(b, 6)), Rd<s16>(Building(b, 8)), Rd<u8>(Building(b, 3)))) {
                continue;
            }
        }
        else if (Rd<u32>(0xfeaf24) == 0 || (Rd<u16>(0xfeaede) == 0 && Rd<s32>(0xfeaea0) < 4) ||
                 tile(Rd<u32>(kLitCity)) != tile(b)) {
            continue;
        }
        const bool free = Rd<u8>(Building(b, 0xda)) != 0;
        const s32 needs = free ? 0 : FakeCost(type, 5);
        if (left < needs) {
            Wr<u16>(Building(b, 0x40), static_cast<u16>(left));
            left = 0;
        }
        else {
            if (!free) { // asked twice more
                FakeCost(type, 5);
                FakeCost(type, 5);
            }
            Wr<u16>(Building(b, 0x40), static_cast<u16>(needs));
            left -= needs;
        }
        Wr<s32>(kLitAvailable, left);
    }
    Wr<s32>(kLitAvailable, std::max(left, 0));
    return highest;
}

// --- the states

void ClearAll()
{
    std::memset(Mem(0x91e000), 0, 0x3000);
    std::memset(Mem(kLitBuildings), 0, 64 * kLitBuildingSize);
    std::memset(Mem(0xc4f000), 0, 0x4000);
    std::memset(Mem(0xfe9000), 0, 0x1000);
    std::memset(Mem(0xfea000), 0, 0x2000);
    Wr<u32>(kLitMapFirst, 0);
    Wr<u32>(kLitDifficulty, 0);
    Wr<u32>(kLitPopularity, 0);
    const s32 shares[16] = {50, 45, 40, 37, 35, -10, -6, -3, 0, 3, 5, -2, -1, 0, 1, 2}; // as the exe has them
    std::memcpy(Mem(0x6335c4), shares, sizeof shares);
    g_wage = 0;
    g_soldiers = 0;
    g_cost = 0;
}

void RandomState()
{
    g_salt = static_cast<u32>(g_rng());
    Wr<u32>(kLitDifficulty, static_cast<u32>(Rnd(0, 4)));
    Wr<s32>(kLitPopularity, Pick({0, 19, 20, 34, 35, 64, 65, 79, 80, 100, -5}));
    g_wage = Rnd(-1, 5);
    g_soldiers = static_cast<u32>(Pick({0, 0, 1, 5, 40}));
    g_cost = Pick({0, 6, 12, 30, 0x10005, -4});
    const s32 last = Pick({0, -1, 1, 45, 45, Rnd(1, 45)});
    Wr<s32>(kLitHighest, last);
    const s32 houses = Pick({0, -1, 1, Rnd(1, 40), Rnd(1, 40)});
    Wr<s32>(kLitHouseCount, houses);
    Wr<u32>(0x91ec80, 0x55555555);
    for (u32 k = 0; k < 41; ++k) {
        Wr<s16>(kLitHouses + 2 * k, static_cast<s16>(Rnd(-1, 45)));
    }
    const bool huge = OneIn(6); // so many people that the product does not fit
    for (u32 b = 0; b < 47; ++b) {
        const u32 at = Building(b - 1, 0);
        Fill(at, kLitBuildingSize);
        Wr<u8>(at, static_cast<u8>(Pick({1, 1, 1, 1, 0, 2})));
        Wr<s16>(at + 0x10, static_cast<s16>(Pick({3, 8, 9, 14, 15, 0x84, 0x84, 0x88, 0x88, 0x85, -3, 0x188})));
        Wr<s16>(at + 0x1c, static_cast<s16>(OneIn(4) ? Pick({0, -1, -32768}) : huge ? 32767 : Rnd(1, 40)));
        Wr<s16>(at + 0x26, static_cast<s16>(Rnd(0, 20)));
        Wr<s16>(at + 0x28, static_cast<s16>(Rnd(0, 20)));
        Wr<u8>(at + 0xda, static_cast<u8>(Pick({0, 0, 0, 1, 0x80})));
    }
    Wr<u32>(0xfeaf24, static_cast<u32>(Pick({0, 1, 1, 0x10000})));
    Wr<u16>(0xfeaede, static_cast<u16>(Pick({0, 0, 1, 0x8000})));
    Wr<s32>(0xfeaea0, Pick({0, 3, 4, 4, 90, -1}));
    Wr<u32>(kLitCity, static_cast<u32>(Rnd(0, 45)));
    Wr<u32>(kLitMapFirst, static_cast<u32>(Pick({0, 3, 700})));
    for (u32 t = 0; t < 6000; ++t) {
        Wr<u8>(kLitLabels + t, static_cast<u8>(OneIn(3) ? 2 : 1));
    }
    Fill(kLitAvailable, 4);
}

void Case(const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [] { return zr::LaborAvailableRecalc(); };
    Compare(0, moved ? [&ours] { return WithMovedTables(ours); } : ours, [](u32) { return Model(); }, what, want);
}

void HandCases()
{
    ClearAll();
    // 400 people in a common house, 100 in a better one (type 9): half of the 400 work; less 6 for each of 2 soldiers.
    // The building 3 needs 100 and 4 needs 200, but only 88 are left.
    Wr<s32>(kLitDifficulty, 0);
    g_wage = 3;
    Wr<s32>(kLitPopularity, 50);
    g_soldiers = 2;
    Wr<s32>(kLitHouseCount, 2);
    Wr<s16>(kLitHouses, 1);
    Wr<s16>(kLitHouses + 2, 2);
    Wr<s16>(Building(1, 0x10), 3);
    Wr<s16>(Building(1, 0x1c), 400);
    Wr<s16>(Building(2, 0x10), 9);
    Wr<s16>(Building(2, 0x1c), 100);
    g_cost = 100;
    Wr<u8>(Building(3, 0), 1);
    Wr<s16>(Building(3, 0x10), 0x88);
    for (g_salt = 0; Hash(0, 0) % 3 == 0; ++g_salt) {
    }
    Wr<u8>(Building(4, 0), 1);
    Wr<s16>(Building(4, 0x10), 0x84);
    Wr<u32>(0xfeaf24, 1);
    Wr<u16>(0xfeaede, 1);
    Wr<u32>(kLitCity, 4);
    Wr<s32>(kLitHighest, 4);
    const u32 four = 4;
    Case("labor_recalc: 200 less 12, then 100 and the 88 left", &four);
    Check(Rd<s32>(kLitAvailable) == 0 && Rd<u16>(Building(3, 0x40)) == 100 && Rd<u16>(Building(4, 0x40)) == 88 &&
              Rd<u32>(0x91ec80) == 2,
          "labor_recalc: nobody left");
    Check(g_made.size() == 7 && g_made[0].who == kLitWageFn && g_made[1].who == kLitRecount &&
              g_made[1].args[0] == 200 && g_made[2].who == kLitRoadFn && g_made[3].args[2] == 188 &&
              g_made[5].who == kLitCostFn && g_made[6].args[2] == 88,
          "labor_recalc: the recount at 200, a cost asked for three times, or once when too few are left");
    // More soldiers than people: the first building gets a number below 0.
    g_soldiers = 40;
    Case("labor_recalc: fewer than nobody", &four);
    Check(Rd<s16>(Building(3, 0x40)) == -40 && Rd<s32>(kLitAvailable) == 0 && Rd<s16>(Building(4, 0x40)) == 0,
          "labor_recalc: -40 for the first building");
}

} // namespace

int main()
{
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    g_functions = {
        {&zr::kLaborAvailableRecalc,
         "labor_recalc",
         0x4865a0,
         {0xa1, 0x88, 0xa9, 0xf2, 0x00, 0x53, 0x55, 0x56},
         ri::Conv::kCdecl,
         0,
         48,
         {{0x91ec80, 4},
          {kLitAvailable, 4},
          {kLitBuildings + 0x40, 2, 0x118, 4000},
          {0xf13940, 8},
          {kLitArmies, 0x9c, 0x9c, 100},
          {kLitFigures + 0x62, 1, 0x184, 2000},
          {kLitBuildings + 0xe4, 4, 0x118, 4000},
          {0x9173f4 + 0x32, 1, 124, 150},
          {0xdb69c0, 99},
          {0xdb6a24, 396},
          {0xef57c8, 16},
          {0xfe91d2, 4},
          {0xfeb0b6, 1},
          {0xfeb0bb, 3},
          {0xfeb0bf, 1},
          {0xfeb430, 12},
          {0xfeb458, 12},
          {0x91ea0c, 4}},
         {{W, kLitWageFn}, {O, kLitRecount}, {W, kLitRoadFn}, {W, kLitCostFn}}},
    };
    CheckRegistrations();
    Begin(g_functions.size());
    g_parts = {{0x91e000, 0x921000}, {0x92e000, 0x932000}, {0xc4f000, 0xc52000}, {0xf13000, 0xf14000},
               {0xfe9000, 0xfec000}};
    WriteJump(kLitWageFn, reinterpret_cast<const void *>(&FakeWage));
    WriteJump(kLitRecount, reinterpret_cast<const void *>(&FakeRecount));
    WriteJump(kLitRoadFn, reinterpret_cast<const void *>(&FakeRoad));
    WriteJump(kLitCostFn, reinterpret_cast<const void *>(&FakeCost));
    HandCases();
    ClearAll();
    for (int e = 0; e < 4000; ++e) {
        RandomState();
        Case(nullptr, nullptr, e % 40 == 0);
    }
    Check(g_movedRuns == 100, "some of the calls with the tables at another place");
    return Finish();
}
