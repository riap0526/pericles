// Offline test of games/zeus/reimpl/figure/monster_fight (0x532290, 0x4d4960) and figure/attack_target (0x4cdc50,
// 0x4c8eb0, 0x4c3660), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address
// range with fake callees (no game, no DLL). The test places its data at addresses it writes as literals, not the
// implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax (0x4d4960 leaves the caller's, or part of
// it, on several paths) and for 0x532290 edx, all of the copy's memory, the callees' calls in order, only declared
// bytes and the callers' own written, every branch mark reached; some of the states also with the tables at another
// place (test_moved_tables.h). This checks our code against our reading of the original; that it is the same as the
// original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure/attack_target.h"
#include "games/zeus/reimpl/figure/monster_fight.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitModelFn = 0x433d80, kLitCrossFn = 0x4d9980, kLitLeaderFn = 0x4c3600;
constexpr u32 kLitLast = 0xfeb0e8, kLitCity = 0xfe91e8;
constexpr u32 kLitStats = 0xfe43b0, kLitRows = 0xfe42f0;
constexpr u32 kLitOut = 0x10f0000; // where the callers' variables are: x, y and the building's number, 16 bytes apart

enum Fn { kRelease, kHouse, kAttack, kLeader, kStats };

int LevelValue(int level, int column)
{
    const u32 h = Hash(static_cast<u32>(level), static_cast<u32>(column));
    return h % 3 == 0 ? 0 : static_cast<int>(h & 0xffff0000u); // never in the low half alone
}
int __cdecl FakeModel(int level, int column)
{
    Record(kLitModelFn, 0, static_cast<u32>(level), static_cast<u32>(column), Rd<u32>(kLitLast));
    return LevelValue(level, column);
}
int __cdecl FakeCross(int figure, int x1, int y1, int x2, int y2, int flag)
{
    const u32 f = static_cast<u32>(figure);
    Record(kLitCrossFn, f, static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    // The figure as it is when it is called.
    Record(kLitCrossFn, static_cast<u32>(flag), FigureNow<u32>(f, 0x10c), FigureNow<u32>(f, 0x24),
           FigureNow<u8>(f, 0x38), FigureNow<u16>(f, 0x44));
    const u32 h = Hash(f, static_cast<u32>(x2));
    FigureNow<u8>(f, 0x11) = static_cast<u8>(h);
    for (u32 at = 0x4e; at <= 0x56; at += 2) {
        FigureNow<u16>(f, at) = static_cast<u16>(h + at);
    }
    FigureNow<u8>(f, 0x58) = static_cast<u8>(h >> 8);
    return static_cast<int>(h);
}
int __cdecl FakeLeader(int figure, int *steps)
{
    Record(kLitLeaderFn, 0, static_cast<u32>(figure));
    // An address of the game's: the test's own stack lies where the shift takes it.
    int *const slot = reinterpret_cast<int *>(reinterpret_cast<DWORD>(steps) + core::site::g_imageShift);
    *slot = 9;
    return static_cast<int>(Hash(static_cast<u32>(figure), 5));
}

// --- the models, from what the disassembly means

void SetLow(u32 &eax, u16 v)
{
    eax = (eax & 0xffff0000u) | Opaque(v);
}
// One of the two as the monster. True with the answer when it settles it.
bool MonsterSide(u32 &eax, int monster, int other, bool second)
{
    const u32 m = static_cast<u32>(monster);
    if (Rd<u8>(Figure(m, 0x0a)) != 0x44) {
        return false;
    }
    if (Rd<u8>(Figure(m, 0x38)) != 5) {
        if (!second) {
            return false;
        }
        eax = static_cast<u32>(static_cast<s32>(Rd<s16>(Figure(m, 0x82))));
        return Rd<u8>(Figure(eax, 0x0a)) == 0x45;
    }
    const s16 opponent = Rd<s16>(Figure(m, 0x90));
    SetLow(eax, static_cast<u16>(opponent));
    if (opponent == 0) {
        return false;
    }
    eax = static_cast<u32>(static_cast<s32>(opponent));
    if (Rd<u8>(Figure(eax, 0x0a)) != 0x45) {
        return false;
    }
    eax = static_cast<u32>(FakeStat(other, 0));
    if (eax > 1) {
        return false;
    }
    for (const u32 place : {0x8cu, 0x8eu}) {
        const s16 fighter = Rd<s16>(Figure(m, place));
        SetLow(eax, static_cast<u16>(fighter));
        if (fighter == 0 || fighter == Rd<s16>(Figure(m, 0x90))) {
            continue;
        }
        eax = static_cast<u32>(FakeStat(fighter, 0));
        if (eax <= 1) {
            const u32 n = static_cast<u32>(static_cast<s32>(fighter));
            Wr<u8>(Figure(n, 0x38), Rd<u8>(Figure(n, 0x10)));
            Wr<u16>(Figure(m, place), 0);
            eax = n * 388;
        }
    }
    return true;
}
int ModelRelease(u32 eax, int a, int b)
{
    const bool yes = a != b && (MonsterSide(eax, b, a, true) || MonsterSide(eax, a, b, false));
    return static_cast<int>(AlIn(eax, yes ? 1 : 0));
}

bool Suits(u32 b, u8 kind)
{
    if (kind == 0x0b) {
        return FakeModel(Rd<s16>(Building(b, 0x12)), 5) != 0;
    }
    const s16 type = Rd<s16>(Building(b, 0x10)), p = Rd<s16>(Building(b, 0x72)), q = Rd<s16>(Building(b, 0x6a));
    if (kind == 0x0d) {
        return type == 14 && p > 0 && q > 0;
    }
    return type >= 12 && q > 0 && !(type == 14 && (p >= 2 || (p == 1 && q == 1)));
}
int ModelHouse(int figure, u32 x, u32 y, u32 number)
{
    const u8 kind = Rd<u8>(Figure(static_cast<u32>(figure), 0x0a));
    s32 i = Rd<s32>(kLitLast);
    bool found = false; // the building 0 too, when 0xfeb0e8 was below 0
    u32 b = 0;
    const s32 count = static_cast<s32>(g_buildings);
    for (s32 seen = 1; seen < count && !found; ++seen) {
        i = i + 1 >= count ? 1 : i + 1;
        b = static_cast<u32>(i);
        const s16 type = Rd<s16>(Building(b, 0x10));
        const bool rich = type >= 9 && type <= 14;
        if (Rd<u8>(Building(b, 0)) == 1 && Rd<u8>(Building(b, 5)) && Rd<s16>(Building(b, 0x20)) > 0 &&
            Rd<s16>(Building(b, 0x1c)) > 0 && rich == (kind != 0x0b)) {
            Wr<s32>(kLitLast, i);
            found = Suits(b, kind);
        }
    }
    b = found ? b : Rd<u32>(kLitCity);
    const bool some = found || b != 0;
    Wr<s32>(x, some ? Rd<s16>(Building(b, 0x26)) : -1);
    Wr<s32>(y, some ? Rd<s16>(Building(b, 0x28)) : -1);
    Wr<u32>(number, some ? b : 0xffffffffu);
    return found ? Rd<s32>(y) : static_cast<int>(number);
}
int ModelAttack(int figure, int building)
{
    const u32 f = static_cast<u32>(figure), b = static_cast<u32>(building);
    Wr<u8>(Figure(f, 0x10c), Rd<u8>(Figure(f, 0x10c)) & 0xef);
    Wr<u8>(Figure(f, 0x38), 7);
    Wr<u32>(Figure(f, 0x24), Rd<u32>(Building(b, 0x26))); // both words
    const int eax = FakeCross(figure, Rd<s16>(Figure(f, 0x4a)), Rd<s16>(Figure(f, 0x4c)),
                              15 * Rd<s16>(Building(b, 0x26)), 15 * Rd<s16>(Building(b, 0x28)), 0);
    Wr<u16>(Figure(f, 0x44), 0);
    return eax;
}
int ModelStats(u32 self, int figure, u32 row)
{
    const u32 f = static_cast<u32>(figure);
    const int level = Rd<u8>(Figure(f, 0x7b));
    s32 low = 10000, range = 10000;
    if (level != 0) {
        const u32 pair = row + 2 * static_cast<u32>(std::min(level, 3) - 1);
        low = Rd<u8>(pair);
        range = Rd<u8>(pair + 1) - low;
    }
    const s32 values[7] = {Rd<u8>(row + 8),           low, range, Rd<u8>(row + 6), Rd<u8>(Figure(f, 0x115)),
                           Rd<u8>(Figure(f, 0x116)), Rd<u8>(Figure(f, 0x117))};
    std::memcpy(Mem(self + 4), values, sizeof values);
    return figure * 388;
}

// --- a case

long g_wrongEdx = 0;

void Case(Fn f, int a, int b = 0, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    std::function<int()> ours;
    std::function<int(u32)> model;
    std::vector<ri::Region> buffers;
    const u32 x = kLitOut, y = kLitOut + 16, number = kLitOut + 32;
    switch (f) {
    case kRelease:
        ours = [a, b] { return zr::MonsterReleaseFighters(a, b); };
        model = [a, b](u32 eax) { return ModelRelease(eax, a, b); };
        break;
    case kHouse:
        for (const u32 at : {x, y, number}) {
            Wr<u32>(at, 0x5a5a5a5a);
            buffers.push_back({at, 4});
        }
        ours = [=] {
            return zr::SoldierNextHouse(a, static_cast<int>(x), static_cast<int>(y), static_cast<int>(number));
        };
        model = [=](u32) { return ModelHouse(a, x, y, number); };
        break;
    case kAttack:
        ours = [a, b] { return zr::FigureStartAttackBuilding(a, b); };
        model = [a, b](u32) { return ModelAttack(a, b); };
        break;
    case kLeader:
        ours = [a] { return zr::FigureChainLeaderOf(a); };
        model = [a](u32) {
            Record(kLitLeaderFn, 0, static_cast<u32>(a));
            return static_cast<int>(Hash(static_cast<u32>(a), 5));
        };
        break;
    case kStats:
        ours = [a, b] {
            const std::uint64_t r = zr::MonsterStatsLoad(Self(kLitStats), a, b);
            g_wrongEdx += (r >> 32) != 3 ? 1 : 0;
            return static_cast<int>(static_cast<u32>(r));
        };
        model = [a, b](u32) { return ModelStats(kLitStats, a, static_cast<u32>(b)); };
        break;
    }
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want, buffers);
}

// --- the states

void ClearAll()
{
    std::memset(Mem(kLitBuildings), 0, 4200 * kLitBuildingSize);
    std::memset(Mem(kLitArmies), 0, 0xe7c000 - kLitArmies);
    std::memset(Mem(0xfe4000), 0, 0x1000);
    Wr<u32>(kLitLast, 0);
    Wr<u32>(kLitCity, 0);
}

void RandomFighters()
{
    for (u32 n = 0; n < 24; ++n) {
        const u32 f = Figure(n, 0);
        Fill(f, kLitFigureSize);
        Wr<u8>(f + 0x0a, static_cast<u8>(Pick({0x44, 0x44, 0x44, 0x45, 0x45, 0x45, 0x43, 4})));
        Wr<u8>(f + 0x38, static_cast<u8>(Pick({5, 5, 5, 5, 7, 0x85})));
        Wr<s16>(f + 0x60, static_cast<s16>(Rnd(0, 101)));
        for (const u32 place : {0x82u, 0x8cu, 0x8eu, 0x90u}) {
            Wr<s16>(f + place, static_cast<s16>(OneIn(5) ? 0 : Rnd(1, 23)));
        }
        if (OneIn(5)) {
            Wr<s16>(f + static_cast<u32>(Pick({0x8c, 0x8e})), Rd<s16>(f + 0x90));
        }
        if (OneIn(12)) { // a figure's number below 0, read only
            Wr<s16>(f + static_cast<u32>(Pick({0x82, 0x90})), static_cast<s16>(-Rnd(1, 3)));
        }
        Wr<s32>(f + kStatAnswer, Pick({0, 0, 1, 1, 0, 1, 2, -1, 0x100, static_cast<int>(0x80000001u)}));
    }
    for (u32 n = 0; n < 102; ++n) {
        Wr<u8>(Army(n, 0x69), static_cast<u8>(Pick({0, 0, 1})));
        // Past the table's end nothing may be written: the byte there is never above 10.
        Wr<u8>(Army(n, 0x6a), static_cast<u8>(n >= 100 ? 10 : Pick({0, 10, 11, 0xff})));
    }
}

void RandomHouses()
{
    g_salt = static_cast<u32>(g_rng());
    static std::vector<u32> used;
    for (const u32 b : used) {
        Wr<u8>(Building(b, 0), 0);
    }
    used.clear();
    const int houses = Pick({0, 1, 2, 5, 40});
    for (int i = 0; i < houses; ++i) {
        const u32 b = OneIn(8) ? 3999 : OneIn(8) ? static_cast<u32>(Rnd(0, 1)) : static_cast<u32>(Rnd(1, 3999));
        used.push_back(b);
        Wr<u8>(Building(b, 0), static_cast<u8>(OneIn(8) ? 2 : 1));
        Wr<u8>(Building(b, 5), static_cast<u8>(OneIn(8) ? 0 : Rnd(1, 255)));
        Wr<s16>(Building(b, 0x20), static_cast<s16>(OneIn(6) ? Pick({0, -1, -32768}) : Rnd(1, 32767)));
        Wr<s16>(Building(b, 0x1c), static_cast<s16>(OneIn(6) ? Pick({0, -1, -32768}) : Rnd(1, 32767)));
        Wr<s16>(Building(b, 0x10), static_cast<s16>(Pick({3, 8, 9, 11, 12, 13, 14, 14, 14, 14, 15, -2, 0x010e})));
        Wr<s16>(Building(b, 0x12), static_cast<s16>(Rnd(-3, 20)));
        Wr<s16>(Building(b, 0x6a), static_cast<s16>(Pick({-32768, -1, 0, 1, 1, 2, 2, 3, 32767})));
        Wr<s16>(Building(b, 0x72), static_cast<s16>(Pick({-32768, -1, 0, 1, 1, 2, 2, 3, 32767})));
        Wr<u32>(Building(b, 0x26), static_cast<u32>(g_rng()));
    }
    Wr<s32>(kLitLast, Pick({0, 1, 3998, 3999, 4000, -3, Rnd(0, 3999)}));
    Wr<u32>(kLitCity, static_cast<u32>(OneIn(3) ? 0 : Rnd(1, 3999)));
}

void RandomCases()
{
    ClearAll();
    for (int e = 0; e < 3000; ++e) {
        if (e % 4 == 0) {
            RandomFighters();
        }
        const int a = Rnd(0, 23);
        Case(kRelease, a, OneIn(12) ? a : Rnd(0, 23), nullptr, nullptr, e % 100 == 0);
    }
    for (int e = 0; e < 1500; ++e) {
        RandomHouses();
        const int figure = Pick({0, 1, 1999, Rnd(0, 1999)});
        Wr<u8>(Figure(static_cast<u32>(figure), 0x0a), static_cast<u8>(Pick({0x0b, 0x0b, 0x0c, 0x0c, 0x0d, 0x28})));
        Case(kHouse, figure, 0, nullptr, nullptr, e % 50 == 0);
    }
    for (int e = 0; e < 500; ++e) {
        const int figure = Pick({0, 1, 1999, Rnd(0, 1999)}), building = Pick({0, 1, 3999, Rnd(0, 3999)});
        Fill(Figure(static_cast<u32>(figure), 0), kLitFigureSize);
        Wr<u32>(Building(static_cast<u32>(building), 0x26), static_cast<u32>(g_rng()));
        Case(kAttack, figure, building, nullptr, nullptr, e % 100 == 0);
        Case(kLeader, Pick({0, 1999, -1, Rnd(0, 1999)}));
        Fill(kLitRows, 0xc0);
        Fill(kLitStats, 0x20);
        Wr<u8>(Figure(static_cast<u32>(figure), 0x7b), static_cast<u8>(Pick({0, 1, 2, 3, 4, 255})));
        Case(kStats, figure, static_cast<int>(kLitRows) + 12 * Rnd(0, 15), nullptr, nullptr, e % 100 == 0);
    }
}

void HandCases()
{
    ClearAll();
    // The monster 5 fights the hero 6; the figures 7 and 8 are its other opponents, and 8 is not one that is let go.
    Wr<u8>(Figure(5, 0x0a), 0x44);
    Wr<u8>(Figure(5, 0x38), 5);
    Wr<s16>(Figure(5, 0x90), 6);
    Wr<s16>(Figure(5, 0x8c), 7);
    Wr<s16>(Figure(5, 0x8e), 8);
    Wr<u8>(Figure(6, 0x0a), 0x45);
    Wr<u8>(Figure(7, 0x10), 33);
    Wr<u8>(Figure(8, 0x10), 34);
    Wr<u32>(Figure(8, kStatAnswer), 0x00000201);
    const u32 answer = 0x00000201; // al 1 on what the last callee left
    Case(kRelease, 9, 5, "monster_release: the second is the monster", &answer);
    Check(Rd<u8>(Figure(7, 0x38)) == 33 && Rd<u16>(Figure(5, 0x8c)) == 0 && Rd<u8>(Figure(8, 0x38)) == 0 &&
              Rd<s16>(Figure(5, 0x8e)) == 8,
          "monster_release: the figure 7 let go, 8 not");
    Wr<u32>(Figure(8, kStatAnswer), 1);
    const u32 letGo = ((8 * 388) & 0xffffff00u) | 1;
    Case(kRelease, 5, 9, "monster_release: the first is the monster", &letGo);
    Check(Rd<u8>(Figure(8, 0x38)) == 34 && Rd<s16>(Figure(5, 0x8e)) == 0, "monster_release: the figure 8 let go");
    // Not fighting: a hero at +0x82 is enough for the second alone.
    Wr<u8>(Figure(5, 0x38), 2);
    Wr<s16>(Figure(5, 0x82), 6);
    const u32 one = 1;
    Case(kRelease, 9, 5, "monster_release: the second goes for a hero", &one);
    Case(kRelease, 5, 9, "monster_release: the first does");
    // A figure in the army 100: its +0x69 and +0x6a are read past the armies' end.
    Wr<u8>(Figure(5, 0x38), 5);
    Wr<s16>(Figure(9, 0x60), 100);
    Wr<u8>(Army(100, 0x69), 1);
    Wr<u8>(Army(100, 0x6a), 0xff);
    Case(kRelease, 9, 5, "monster_release: a figure of the army 100");

    ClearAll();
    // Two houses of the type 0xe: 10 has 2 and 2 (not for the kind 0xc), 20 has 0 and 1.
    for (const u32 b : {10u, 20u}) {
        Wr<u8>(Building(b, 0), 1);
        Wr<u8>(Building(b, 5), 1);
        Wr<s16>(Building(b, 0x20), 1);
        Wr<s16>(Building(b, 0x1c), 1);
        Wr<s16>(Building(b, 0x10), 14);
        Wr<s16>(Building(b, 0x26), static_cast<s16>(b));
        Wr<s16>(Building(b, 0x28), static_cast<s16>(-static_cast<int>(b)));
    }
    Wr<s16>(Building(10, 0x6a), 2);
    Wr<s16>(Building(10, 0x72), 2);
    Wr<s16>(Building(20, 0x6a), 1);
    Wr<u8>(Figure(4, 0x0a), 0x0c);
    Wr<u8>(Figure(5, 0x0a), 0x0d);
    const u32 at20 = static_cast<u32>(-20), at10 = static_cast<u32>(-10), third = kLitOut + 32, none = 0xffffffffu;
    Case(kHouse, 4, 0, "soldier_next_bld: the kind 0xc", &at20);
    Check(Rd<s32>(kLitOut) == 20 && Rd<u32>(kLitOut + 32) == 20 && Rd<u32>(kLitLast) == 20,
          "soldier_next_bld: the house 20");
    Case(kHouse, 5, 0, "soldier_next_bld: the kind 0xd, round from the house 20", &at10);
    Wr<s16>(Building(10, 0x72), 0);
    Wr<u32>(kLitLast, 3999);
    Case(kHouse, 5, 0, "soldier_next_bld: none", &third);
    Check(Rd<u32>(kLitOut) == none && Rd<u32>(kLitOut + 16) == none && Rd<u32>(kLitOut + 32) == none &&
              Rd<u32>(kLitLast) == 20,
          "soldier_next_bld: three times -1, and the last candidate kept");
    Wr<u32>(kLitCity, 10);
    Case(kHouse, 5, 0, "soldier_next_bld: the city's building instead", &third);
    Check(Rd<s32>(kLitOut) == 10 && Rd<s32>(kLitOut + 16) == -10 && Rd<s32>(kLitOut + 32) == 10,
          "soldier_next_bld: the building 10");
    // More buildings than the game has room for, in tables moved and grown.
    std::memcpy(Mem(Building(4150, 0)), Mem(Building(20, 0)), kLitBuildingSize);
    Wr<u8>(Building(20, 0), 0);
    Wr<u32>(kLitLast, 3998);
    g_buildings = 4200;
    Case(kHouse, 4, 0, "soldier_next_bld: the building 4150 of a larger table", &at20, true);
    Check(Rd<u32>(kLitOut + 32) == 4150, "soldier_next_bld: 4150");
    g_buildings = 4000;

    ClearAll();
    Wr<u32>(Figure(3, 0x10c), 0xffffffff);
    Wr<s16>(Figure(3, 0x4a), -5);
    Wr<u16>(Figure(3, 0x44), 77);
    Wr<s16>(Building(0, 0x26), 100);
    Wr<s16>(Building(0, 0x28), -3);
    Case(kAttack, 3, 0, "attack_building: the building 0");
    Check(Rd<u32>(Figure(3, 0x10c)) == 0xffffffef && Rd<u8>(Figure(3, 0x38)) == 7 && Rd<u16>(Figure(3, 0x44)) == 0 &&
              g_made.size() == 2 && g_made[0].args[0] == static_cast<u32>(-5) && g_made[0].args[2] == 1500 &&
              g_made[0].args[3] == static_cast<u32>(-45) && g_made[1].args[3] == 77,
          "attack_building: to 1500, -45; +0x44 cleared after the call");
    Case(kLeader, 77, 0, "chain_leader_of: the callee's answer");

    const u8 row[9] = {10, 25, 40, 30, 50, 90, 7, 8, 9};
    std::memcpy(Mem(kLitRows + 24), row, sizeof row);
    Wr<u8>(Figure(2, 0x7b), 2);
    Wr<u8>(Figure(2, 0x117), 200);
    const u32 at2 = 2 * 388;
    Case(kStats, 2, static_cast<int>(kLitRows) + 24, "monster_stats: the level 2", &at2);
    Check(Rd<s32>(kLitStats + 4) == 9 && Rd<s32>(kLitStats + 8) == 40 && Rd<s32>(kLitStats + 12) == -10 &&
              Rd<s32>(kLitStats + 16) == 7 && Rd<s32>(kLitStats + 28) == 200,
          "monster_stats: 9, 40, -10, 7 and the third byte 200");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const auto figures = [](u32 field, u32 size) { return ri::Region{kLitFigures + field, size, 0x184, 2000}; };
    g_functions = {
        {&zr::kMonsterReleaseFighters,
         "monster_release",
         0x4d4960,
         {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0x8b},
         C,
         2,
         60,
         {figures(0x38, 1), figures(0x8c, 4), {kLitArmies + 0x6a, 1, 0x9c, 100}},
         {{W, kLitStatFn}}},
        {&zr::kSoldierNextHouse,
         "soldier_next_bld",
         0x4cdc50,
         {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
         C,
         4,
         54,
         {{kLitLast, 4}},
         {{W, kLitModelFn}}},
        {&zr::kFigureStartAttackBuilding,
         "attack_building",
         0x4c8eb0,
         {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8b, 0x54, 0x24},
         C,
         2,
         0,
         {figures(0x11, 1), figures(0x24, 4), figures(0x38, 1), figures(0x44, 2), figures(0x4e, 11), figures(0x10c, 4)},
         {{W, kLitCrossFn}}},
        {&zr::kFigureChainLeaderOf,
         "chain_leader_of",
         0x4c3660,
         {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x44, 0x24, 0x04},
         C,
         1,
         0,
         {},
         {{O, kLitLeaderFn}}},
    };
    CheckRegistrations();
    // The one that has edx compared.
    g_functions.push_back({&zr::kMonsterStatsLoad,
                           "monster_stats",
                           0x532290,
                           {0x8b, 0x54, 0x24, 0x04, 0x53, 0x56, 0x8b, 0x74},
                           ri::Conv::kThiscall,
                           2,
                           8,
                           {{kLitStats + 4, 28}},
                           {}});
    const ri::Replaced &stats = zr::kMonsterStatsLoad;
    Check(std::strcmp(stats.name, "monster_stats") == 0 && stats.address == 0x532290 &&
              std::memcmp(stats.expect, g_functions.back().first, 8) == 0 &&
              stats.convention.conv == ri::Conv::kThiscall && stats.convention.args == 2 &&
              stats.impl.kind == ri::Kind::kStateful && stats.impl.writeCount == 1 &&
              stats.impl.writes[0].address == kLitStats + 4 && stats.impl.writes[0].size == 28 &&
              stats.impl.writes[0].count == 1 && stats.compare.mask == 0xffffffffu &&
              stats.compare.edxMask == 0xffffffffu && stats.calls.count == 0 && stats.branches.count == 8,
          "registration: monster_stats 0x532290, a method with 2 arguments, all of eax and edx, 8 marks");
    Begin(g_functions.size());
    g_parts = {{0x92e000, 0xa40000}, {0xdb7000, 0xe7c000}, {0xfe4000, 0xfe5000},
               {0xfe9000, 0xfea000}, {0xfeb000, 0xfec000}, {0x10f0000, 0x10f1000}};
    WriteJump(kLitStatFn, reinterpret_cast<const void *>(&FakeStat));
    WriteJump(kLitModelFn, reinterpret_cast<const void *>(&FakeModel));
    WriteJump(kLitCrossFn, reinterpret_cast<const void *>(&FakeCross));
    WriteJump(kLitLeaderFn, reinterpret_cast<const void *>(&FakeLeader));
    HandCases();
    RandomCases();
    Check(g_wrongEdx == 0, "monster_stats: edx is 3 after every call");
    Check(g_movedRuns >= 70, "some of the calls with the tables at another place");
    return Finish();
}
