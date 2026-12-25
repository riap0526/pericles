// Offline test of games/zeus/reimpl/map/road_regions (0x491fe0), event/city_favor (0x477270, 0x56fc60),
// figure/army_morale (0x4ddf20) and city/coverage_refresh (0x491eb0), against what the disassembly of Zeus.exe 2.1.4.0
// says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test places its data at
// addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments, answer with bits everywhere in eax, and write what the
// real ones may write. Hand-written cases with literals; random states against a second model: eax (three of the
// functions leave the caller's on some path), all of the copy's memory, the calls, only declared bytes written, every
// branch mark reached. This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/city/coverage_refresh.h"
#include "games/zeus/reimpl/event/city_favor.h"
#include "games/zeus/reimpl/figure/army_morale.h"
#include "games/zeus/reimpl/map/road_regions.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitCities = 0x8fbac0, kLitCitySize = 0x23c, kLitRing = 0xff80d0, kLitParts = 0x782f18;
constexpr u32 kLitRows = 0x6429e8, kLitArmies = 0xdb7b40, kLitArmySize = 0x9c;
constexpr u32 kLitTerrain = 0xcce128, kLitLabels = 0xc4f288, kLitSubLabels = 0xc42778, kLitTen = 0xfeb0fc;
constexpr u32 kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitStart = 0xda2f80, kLitSkip = 0xda2f84;
constexpr u32 kLitTile = 0xda2418, kLitRegion = 0x91d880, kLitRun = 0x91d884, kLitSub = 0x91d888;
constexpr u32 kLitDriftFn = 0x42d850, kLitStateFn = 0x42cf10, kLitFavorFn = 0x42ced0, kLitLabelFn = 0x492120;
constexpr u32 kLitWithFn = 0x4de0e0, kLitWithoutFn = 0x4de120, kLitSharesAFn = 0x566a90, kLitSharesBFn = 0x5669f0;

u32 City(u32 n, u32 field)
{
    return kLitCities + n * kLitCitySize + field;
}
u32 Army(u32 n, u32 field)
{
    return kLitArmies + n * kLitArmySize + field;
}

// --- the callees

int __thiscall FakeDrift(void *self)
{
    Record(kLitDriftFn, Where(self));
    const u32 v = Hash(Rd<u32>(Where(self) + 0x164), Where(self));
    Wr<u32>(Where(self) + 0x164, v);
    return static_cast<int>(v);
}
// The state is a dword of the city the test sets (+0x20, which nothing here reads).
int __thiscall FakeState(void *self)
{
    Record(kLitStateFn, Where(self));
    Wr<u32>(Where(self) + 0xd4, Hash(Where(self), 3));
    return Rd<int>(Where(self) + 0x20);
}
int __thiscall FakeFavor(void *self, int amount)
{
    Record(kLitFavorFn, Where(self), static_cast<u32>(amount));
    const u32 v = Rd<u32>(Where(self) + 0x164) + static_cast<u32>(amount);
    Wr<u32>(Where(self) + 0x164, v);
    return static_cast<int>(Hash(v, 4));
}

bool g_moveTile = false;   // 0x492120 leaves another tile in 0xda2418, so that a caller that does not read it shows
int g_regionSizes = 0;     // 0: every region one size; else sizes 1 .. this, now and then below 0
int __cdecl FakeLabel(int tile, int label)
{
    Record(kLitLabelFn, Rd<u32>(kLitRegion), static_cast<u32>(tile), static_cast<u32>(label), Rd<u32>(kLitSub),
           Rd<u32>(kLitTile));
    const u32 h = Hash(static_cast<u32>(tile), static_cast<u32>(label));
    for (u32 i = 0; i <= h % 3; ++i) { // the tile and up to two after it
        Wr<u8>(kLitLabels + static_cast<u32>(tile) + i, static_cast<u8>(label));
        Wr<u8>(kLitSubLabels + static_cast<u32>(tile) + i, static_cast<u8>(Rd<u32>(kLitSub)));
    }
    Wr<u32>(kLitRun, Rd<u32>(kLitRun) + 1);
    Wr<u32>(kLitSub, Rd<u32>(kLitSub) + (h & 1));
    s32 size = 5;
    if (g_regionSizes) {
        size = static_cast<s32>((h >> 4) % static_cast<u32>(g_regionSizes)) + 1;
        size = (h >> 20) % 29 == 0 ? -size : size;
    }
    Wr<s32>(kLitRegion, size);
    if (g_moveTile) {
        Wr<u32>(kLitTile, Rd<u32>(kLitTile) + 1);
    }
    return static_cast<int>(h);
}

// What both do to the armies (0x4de080): an amount on the morale, kept in 0 .. 100.
void MoveMorale(u32 n, int amount)
{
    const s32 v = static_cast<s16>(static_cast<u16>(Rd<u16>(Army(n, 0x2c)) + static_cast<u32>(amount)));
    Wr<s16>(Army(n, 0x2c), static_cast<s16>(std::clamp<s32>(v, 0, 100)));
}
int __cdecl FakeWith(int amount)
{
    Record(kLitWithFn, 0, static_cast<u32>(amount));
    for (u32 n = 1; n < 100; ++n) {
        if (Rd<u8>(Army(n, 0)) == 1 && !Rd<u8>(Army(n, 0x69)) && Rd<u8>(Army(n, 0x42)) && !Rd<u32>(Army(n, 0x94))) {
            MoveMorale(n, amount);
        }
    }
    return static_cast<int>(Hash(static_cast<u32>(amount), 1));
}
int __cdecl FakeWithout(int amount)
{
    Record(kLitWithoutFn, 0, static_cast<u32>(amount));
    for (u32 n = 1; n < 100; ++n) {
        if (Rd<u8>(Army(n, 0)) == 1 && !Rd<u8>(Army(n, 0x69)) && !Rd<u8>(Army(n, 0x42)) && !Rd<u32>(Army(n, 0x94))) {
            MoveMorale(n, amount);
        }
    }
    return static_cast<int>(Hash(static_cast<u32>(amount), Rd<u16>(Army(1, 0x2c))));
}

int Shares(u32 who, int *a, int *b, int *c, int *d)
{
    Record(who, 0, Where(a), Where(b), Where(c), Where(d));
    u32 k = 0;
    for (int *const p : {a, b, c, d}) {
        Wr<u32>(Where(p), Hash(who, ++k));
    }
    return static_cast<int>(Hash(who, 9));
}
int __cdecl FakeSharesA(int *a, int *b, int *c, int *d)
{
    return Shares(kLitSharesAFn, a, b, c, d);
}
int __cdecl FakeSharesB(int *a, int *b, int *c, int *d)
{
    return Shares(kLitSharesBFn, a, b, c, d);
}

// --- the models

int ModelDrift(u32 eax)
{
    for (u32 n = 0; n < 22; ++n) {
        if (Rd<u8>(City(n, 0))) {
            eax = static_cast<u32>(FakeDrift(Self(City(n, 0))));
        }
    }
    return static_cast<int>(eax);
}

int ModelTier(u32 eax)
{
    if (!Rd<u8>(kLitRing + 5)) {
        return static_cast<int>(eax & ~0xffu);
    }
    const s32 size = Rd<s32>(kLitParts);
    s32 tier = -1;
    for (const s32 from : {4, 0xc, 0x18, 0x24, 0x3c, 0x64, 0xc8}) {
        tier += size >= from ? 1 : 0;
    }
    eax = static_cast<u32>(tier < 0 ? size : tier);
    int amount = 0;
    for (u32 n = 0; n < 22; ++n) {
        if (!Rd<u8>(City(n, 0))) {
            continue;
        }
        const int state = FakeState(Self(City(n, 0)));
        if (tier >= 0 && (state == 0 || state == 1 || state == 2 || state == 4)) {
            amount = Rd<int>(kLitRows + 20u * static_cast<u32>(tier) + (state == 2 ? 4 : 0));
        }
        eax = static_cast<u32>(FakeFavor(Self(City(n, 0)), amount));
    }
    return static_cast<int>(eax);
}

int ModelRegions()
{
    std::memset(Mem(kLitTen), 0, 80);
    std::memset(Mem(kLitSubLabels), 0, 228 * 228);
    std::memset(Mem(kLitLabels), 0, 228 * 228);
    Wr<u32>(kLitSub, 1);
    Wr<u32>(kLitRun, 0);
    Wr<u32>(kLitTile, Rd<u32>(kLitStart));
    std::vector<std::pair<u32, s32>> ten(10, {0, 0}); // label, size
    u32 label = 1;
    for (s32 y = 0; y < Rd<s32>(kLitHeight); ++y) {
        for (s32 x = 0; x < Rd<s32>(kLitWidth); ++x) {
            const u32 at = Rd<u32>(kLitTile);
            const u32 terrain = Rd<u32>(kLitTerrain + 4 * at);
            if ((terrain & 0x40) && !(terrain & 4) && !Rd<u8>(kLitLabels + at)) {
                Wr<u32>(kLitRegion, 1);
                FakeLabel(static_cast<int>(at), static_cast<int>(label));
                const s32 size = Rd<s32>(kLitRegion);
                const auto place =
                    std::find_if(ten.begin(), ten.end(), [size](const auto &e) { return size > e.second; });
                if (place != ten.end()) {
                    ten.insert(place, {label, size});
                    ten.pop_back();
                }
                ++label;
            }
            Wr<u32>(kLitTile, Rd<u32>(kLitTile) + 1);
        }
        Wr<u32>(kLitTile, Rd<u32>(kLitTile) + Rd<u32>(kLitSkip));
    }
    for (u32 k = 0; k < 10; ++k) {
        Wr<u32>(kLitTen + 8 * k, ten[k].first);
        Wr<s32>(kLitTen + 8 * k + 4, ten[k].second);
    }
    return Rd<int>(kLitTile);
}

int ModelMorale(u32 eax)
{
    for (u32 n = 1; n < 100; ++n) {
        if (Rd<u8>(Army(n, 0)) != 1) {
            continue;
        }
        if (const u8 v = Rd<u8>(Army(n, 0x69))) {
            eax = AlIn(eax, v);
            continue;
        }
        eax = Rd<u32>(Army(n, 0x94));
        if (eax) {
            continue;
        }
        const u8 side = Rd<u8>(Army(n, 0x42));
        if (side) {
            eax = Rd<u8>(Army(n, 3));
            if (eax || Rd<s16>(Army(n, 0x82)) >= 0) {
                continue;
            }
        }
        if (Rd<s16>(Army(n, 0x2c)) <= 20) {
            eax = Rd<u8>(Army(n, 0x66));
            if (!eax && !Rd<u8>(Army(n, 0x73))) {
                FakeWith(side ? -3 : 3);
                eax = static_cast<u32>(FakeWithout(side ? 3 : -3));
            }
        }
        const s16 morale = Rd<s16>(Army(n, 0x2c));
        eax = (eax & 0xffff0000u) + static_cast<u16>(morale);
        if (morale <= 20) {
            const u32 days = Army(n, morale <= 10 ? 0x73 : 0x66);
            Wr<u8>(days, static_cast<u8>(Rd<u8>(days) + 1));
        }
    }
    return static_cast<int>(eax);
}

int ModelShares()
{
    const auto at = [](u32 a) { return static_cast<int *>(Self(a)); };
    FakeSharesA(at(0x91ea74), at(0x91ea78), at(0x91ea7c), at(0x91ea70));
    return FakeSharesB(at(0x91ea90), at(0x91ea98), at(0x91ea94), at(0x91ea8c));
}

// --- one call each

enum { kDrift, kTier, kRegions, kMorale, kShares };

bool Drift(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kDrift, [] { return zr::CitiesFavorDrift(); }, ModelDrift, what, want);
}
bool Tier(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kTier, [] { return zr::TierCityFavor(Self(kLitRing)); }, ModelTier, what, want);
}
bool Regions(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kRegions, [] { return zr::RoadRegionsRebuild(); }, [](u32) { return ModelRegions(); }, what, want);
}
bool Morale(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kMorale, [] { return zr::ArmiesMoraleDay(); }, ModelMorale, what, want);
}
bool SharesAgain(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kShares, [] { return zr::CityCoverageRefresh(); }, [](u32) { return ModelShares(); }, what, want);
}

// --- the states

void RandomCities()
{
    Fill(City(0, 0), 23 * kLitCitySize); // one more than there are
    const int used = Pick({0, 50, 90, 100});
    for (u32 n = 0; n < 23; ++n) {
        Wr<u8>(City(n, 0), static_cast<u8>(Rnd(1, 100) <= used ? Pick({1, 2, 0xff}) : 0));
        Wr<int>(City(n, 0x20), Pick({0, 1, 2, 3, 3, 4, 5, 6, 7, -1, 0x103}));
    }
    Wr<u8>(kLitRing + 5, static_cast<u8>(Pick({0, 1, 1, 1, 0x80})));
    Wr<s32>(kLitParts,
            Pick({3, 4, 0xb, 0xc, 0x17, 0x18, 0x23, 0x24, 0x3b, 0x3c, 0x63, 0x64, 0xc7, 0xc8, -1, Rnd(0, 250)}));
    for (u32 a = kLitRows; a < kLitRows + 7 * 20; a += 4) {
        Wr<s32>(a, Rnd(-50, 50));
    }
}

void RandomMap()
{
    const s32 width = Pick({0, -3, 1, 40, Rnd(1, 120), Rnd(1, 60)}), height = Pick({0, -2, 1, Rnd(1, 60), Rnd(1, 60)});
    Wr<s32>(kLitWidth, width);
    Wr<s32>(kLitHeight, height);
    Wr<s32>(kLitStart, Rnd(0, 228 * 100));
    Wr<s32>(kLitSkip, 228 - width);
    const int roads = Pick({0, 1, 10, 60, 100});
    for (u32 t = 0; t < 228 * 228; ++t) {
        const u32 v = static_cast<u32>(g_rng()) & ~0x44u;
        Wr<u32>(kLitTerrain + 4 * t, v | (Rnd(1, 100) <= roads ? 0x40u : 0) | (OneIn(5) ? 4u : 0));
    }
    for (u32 a = kLitSubLabels; a < kLitLabels + 228 * 228; a += 4) { // left from before: cleared first
        Wr<u32>(a, static_cast<u32>(g_rng()));
    }
    Fill(kLitTen, 80);
    g_regionSizes = Pick({0, 3, 12, 400});
    g_moveTile = OneIn(5);
}

void RandomArmies()
{
    Fill(Army(0, 0), 100 * kLitArmySize);
    const int used = Pick({0, 10, 60, 100});
    for (u32 n = 0; n < 100; ++n) {
        Wr<u8>(Army(n, 0), static_cast<u8>(Rnd(1, 100) <= used ? 1 : Pick({0, 2, 0x81})));
        Wr<u8>(Army(n, 3), static_cast<u8>(OneIn(5) ? Rnd(1, 255) : 0));
        Wr<s16>(Army(n, 0x2c),
                static_cast<s16>(Pick({9, 10, 11, 13, 19, 20, 21, 24, Rnd(0, 100), -1, Rnd(-32768, 32767)})));
        Wr<u8>(Army(n, 0x42), static_cast<u8>(Pick({0, 0, 1, 0x80})));
        Wr<u8>(Army(n, 0x66), static_cast<u8>(Pick({0, 0, 0, 1, 255})));
        Wr<u8>(Army(n, 0x69), static_cast<u8>(OneIn(6) ? Rnd(1, 255) : 0));
        Wr<u8>(Army(n, 0x73), static_cast<u8>(Pick({0, 0, 0, 1, 255})));
        Wr<s16>(Army(n, 0x82), static_cast<s16>(Pick({-1, -1, -300, 0, 5})));
        Wr<u32>(Army(n, 0x94), OneIn(6) ? static_cast<u32>(g_rng()) : 0);
    }
}

void RandomCases()
{
    for (int i = 0; i < 250; ++i) {
        g_salt = static_cast<u32>(i);
        RandomCities();
        Drift();
        Tier();
        RandomArmies();
        Morale();
        if (i % 2 == 0) {
            RandomMap();
            Regions();
        }
        if (i % 20 == 0) {
            SharesAgain();
        }
    }
}

// --- hand-written cases

void HandCases()
{
    u32 want = 0;
    // The favor: cities 1 (state 3), 2 (state 2), 5 (state 7), 21 (state 0); size 0x64: the row 5, 7 and -9.
    for (const u32 n : {1u, 2u, 5u, 21u}) {
        Wr<u8>(City(n, 0), 1);
    }
    Wr<int>(City(1, 0x20), 3);
    Wr<int>(City(2, 0x20), 2);
    Wr<int>(City(5, 0x20), 7);
    Wr<int>(City(21, 0x20), 0);
    Wr<u8>(City(22, 0), 1); // past the last one
    Wr<s32>(kLitParts, 0x64);
    Wr<s32>(kLitRows + 100, 7);
    Wr<s32>(kLitRows + 104, -9);
    Wr<u8>(kLitRing + 5, 1);
    Tier("states 3, 2, 7, 0");
    Check(g_made.size() == 8 && g_made[1] == Made{kLitFavorFn, City(1, 0), {0}} &&
              g_made[3] == Made{kLitFavorFn, City(2, 0), {static_cast<u32>(-9)}} &&
              g_made[5] == Made{kLitFavorFn, City(5, 0), {static_cast<u32>(-9)}} &&
              g_made[7] == Made{kLitFavorFn, City(21, 0), {7}},
          "tier_city_favor: 0 (nothing before it), -9, -9 again (state 7 keeps it), 7");
    Wr<s32>(kLitParts, 3);
    Tier("no row");
    Check(g_made.size() == 8 && g_made[3].args[0] == 0 && g_made[7].args[0] == 0, "tier_city_favor: without a row 0");
    Drift("four cities");
    Check(g_made.size() == 4 && g_made[3] == Made{kLitDriftFn, City(21, 0), {0}},
          "cities_drift: the four, no further one");
    for (u32 n = 0; n < 22; ++n) {
        Wr<u8>(City(n, 0), 0);
    }
    want = 3;
    Tier("no city in use, no row: the size", &want);
    Wr<s32>(kLitParts, 0xc8);
    want = 6;
    Tier("no city in use: the row's number", &want);

    // The regions: a map of 5 by 2 from the tile 1000 with two roads (1000 and 1232), each a region the fake callee
    // gives the size 5; 1003 and 1004 are none (the bit 4 set, the bit 0x40 not).
    Wr<s32>(kLitWidth, 5);
    Wr<s32>(kLitHeight, 2);
    Wr<s32>(kLitStart, 1000);
    Wr<s32>(kLitSkip, 223);
    g_salt = 1;
    Wr<u32>(kLitTerrain + 4 * 1000, 0x40);
    Wr<u32>(kLitTerrain + 4 * 1003, 0x44); // not a road
    Wr<u32>(kLitTerrain + 4 * 1004, 0xffffffbb);
    Wr<u32>(kLitTerrain + 4 * 1232, 0xffffffbbu | 0x40u);
    want = 1456;
    Regions("two regions of one size", &want);
    Check(g_made.size() == 2 && g_made[0] == Made{kLitLabelFn, 1, {1000, 1, 1, 1000}} && g_made[1].args[0] == 1232 &&
              g_made[1].args[1] == 2 && Rd<u32>(kLitTen) == 1 && Rd<u32>(kLitTen + 4) == 5 &&
              Rd<u32>(kLitTen + 8) == 2 && Rd<u32>(kLitTen + 12) == 5 && Rd<u32>(kLitTen + 16) == 0,
          "road_regions: the second, as large, stands after the first");
    Wr<s32>(kLitHeight, 0);
    want = 1000;
    Regions("no rows", &want);

    // The armies: the last one (99) with a morale of 12, and one of the other side with 50.
    Wr<u8>(Army(99, 0), 1);
    Wr<s16>(Army(99, 0x2c), 12);
    Wr<u8>(Army(4, 0), 1);
    Wr<s16>(Army(4, 0x2c), 50);
    Wr<u8>(Army(4, 0x42), 1);
    Morale("a low morale on the side of +0x42 0");
    Check(g_made.size() == 2 && g_made[0] == Made{kLitWithFn, 0, {3}} &&
              g_made[1] == Made{kLitWithoutFn, 0, {static_cast<u32>(-3)}} && Rd<s16>(Army(99, 0x2c)) == 9 &&
              Rd<s16>(Army(4, 0x2c)) == 53 && Rd<u8>(Army(99, 0x73)) == 1 && Rd<u8>(Army(99, 0x66)) == 0,
          "armies_morale: 12 down to 9 and counted as 10 or less; the other side 53");
    Wr<s16>(Army(4, 0x2c), 20);
    Wr<s16>(Army(4, 0x82), -1);
    Morale("the other side's, for the first time");
    Check(g_made.size() == 2 && g_made[0] == Made{kLitWithFn, 0, {static_cast<u32>(-3)}} &&
              g_made[1] == Made{kLitWithoutFn, 0, {3}} && Rd<s16>(Army(4, 0x2c)) == 17 && Rd<u8>(Army(4, 0x66)) == 1 &&
              Rd<s16>(Army(99, 0x2c)) == 12 && Rd<u8>(Army(99, 0x66)) == 1,
          "armies_morale: 20 down to 17; the army 99, seen already, moves nobody");

    SharesAgain("the eight addresses");
    Check(g_made.size() == 2 && g_made[0] == Made{kLitSharesAFn, 0, {0x91ea74, 0x91ea78, 0x91ea7c, 0x91ea70}} &&
              g_made[1] == Made{kLitSharesBFn, 0, {0x91ea90, 0x91ea98, 0x91ea94, 0x91ea8c}},
          "coverage_refresh: the addresses in the original's order");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const ri::Region favor{kLitCities + 0x164, 4, kLitCitySize, 22};
    g_functions = {
        {&zr::kCitiesFavorDrift,
         "cities_drift",
         0x477270,
         {0x56, 0xbe, 0xc0, 0xba, 0x8f, 0x00, 0x80, 0x3e},
         C,
         0,
         4,
         {favor},
         {{O, kLitDriftFn}}},
        {&zr::kTierCityFavor,
         "tier_city_favor",
         0x56fc60,
         {0x8a, 0x41, 0x05, 0x84, 0xc0, 0x0f, 0x84, 0xae},
         T,
         0,
         27,
         {{kLitCities + 0xd4, 4, kLitCitySize, 22}, favor},
         {{O, kLitStateFn}, {O, kLitFavorFn}}},
        {&zr::kRoadRegionsRebuild,
         "road_regions",
         0x491fe0,
         {0x51, 0x55, 0x57, 0xbd, 0x01, 0x00, 0x00, 0x00},
         C,
         0,
         22,
         {{0x91d880, 0xfb4}, {0xc42778 - 228, 2 * 51984 + 2 * 228}, {0xda2418, 4}, {0xfeb0fc, 80}},
         {{O, kLitLabelFn}}},
        {&zr::kArmiesMoraleDay,
         "armies_morale",
         0x4ddf20,
         {0x56, 0x57, 0xbe, 0x4f, 0x7c, 0xdb, 0x00, 0xbf},
         C,
         0,
         34,
         {{kLitArmies + 0x2c, 2, kLitArmySize, 100},
          {kLitArmies + 0x66, 1, kLitArmySize, 100},
          {kLitArmies + 0x73, 1, kLitArmySize, 100}},
         {{W, kLitWithFn}, {W, kLitWithoutFn}}},
        {&zr::kCityCoverageRefresh,
         "coverage_refresh",
         0x491eb0,
         {0x68, 0x70, 0xea, 0x91, 0x00, 0x68, 0x7c, 0xea},
         C,
         0,
         0,
         {{0x91ea70, 16}, {0x91ea8c, 16}},
         {{O, kLitSharesAFn}, {O, kLitSharesBFn}}},
    };
    Begin(g_functions.size());
    g_parts = {{0x642000, 0x643000}, {0x8fb000, 0x8ff000}, {0x91d000, 0x91f000}, {0xc42000, 0xc5c000},
               {0xda2000, 0xda3000}, {0xdb7000, 0xdbc000}, {0xfeb000, 0xfec000}, {0xff8000, 0xff9000}};
    WriteJump(kLitDriftFn, reinterpret_cast<const void *>(&FakeDrift));
    WriteJump(kLitStateFn, reinterpret_cast<const void *>(&FakeState));
    WriteJump(kLitFavorFn, reinterpret_cast<const void *>(&FakeFavor));
    WriteJump(kLitLabelFn, reinterpret_cast<const void *>(&FakeLabel));
    WriteJump(kLitWithFn, reinterpret_cast<const void *>(&FakeWith));
    WriteJump(kLitWithoutFn, reinterpret_cast<const void *>(&FakeWithout));
    WriteJump(kLitSharesAFn, reinterpret_cast<const void *>(&FakeSharesA));
    WriteJump(kLitSharesBFn, reinterpret_cast<const void *>(&FakeSharesB));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    CheckRegistrations();
    const u8 starts[8] = {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0xbf};
    Check(zr::kArmiesMoraleAddWithSite.address == kLitWithFn &&
              zr::kArmiesMoraleAddWithoutSite.address == kLitWithoutFn &&
              std::memcmp(zr::kArmiesMoraleAddWithSite.expect, starts, 8) == 0 &&
              std::memcmp(zr::kArmiesMoraleAddWithoutSite.expect, starts, 8) == 0,
          "sites: 0x4de0e0 and 0x4de120, which start with the same bytes");
    HandCases();
    RandomCases();
    return Finish();
}
