// Offline test of games/zeus/reimpl/figure/priest_errands (0x4e97d0, 0x4e99f0), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the callees'
// calls in order, only declared bytes written, every branch mark reached; some of the states also with the tables at
// another place (test_moved_tables.h). In the random states the fakes change what the functions read again after a
// call, and the search for the altar's road tile now and then says no, which the original's never does: the code
// behind that has no mark, but it is there. This checks our code against our reading of the original; that it is the
// same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure/priest_errands.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitCreate = 0x4d9fd0, kLitAltar = 0x4ea390, kLitEntrance = 0x4ea3f0, kLitClass = 0x4ea330;
constexpr u32 kLitWorkers = 0x4e9770, kLitTile = 0x4ea450, kLitRemove = 0x4d8990, kLitTake = 0x4e9e50;
constexpr u32 kLitDay = 0x91ec0c;
constexpr u32 kLitHead = 0xdbb840, kLitRingCount = 0xdbb848, kLitRing = 0xdbb84c;

enum Fn { kSpawn, kCollect };

// What the fakes answer and touch; the same for ours and for the model. g_salt is 0 in the hand-written cases.
struct Answers {
    u32 main, altar, entrance; // buildings
    int most, workers;
    u32 priest, store;
    int takes, good, tile;
};
Answers g_say{};
bool g_isAddress = false; // the model's answer is made from the address of a record

constexpr int I(u32 v)
{
    return static_cast<int>(v);
}
constexpr u32 U(int v)
{
    return static_cast<u32>(v);
}

int __cdecl FakeAltar(int building)
{
    Record(kLitAltar, 0, U(building));
    return I(g_say.altar);
}
int __cdecl FakeEntrance(int building)
{
    Record(kLitEntrance, 0, U(building));
    if (g_salt != 0 && Hash(1, 2) % 8 == 0) {
        BuildingNow<u16>(g_say.altar, 0x50) = static_cast<u16>(Hash(1, 3) % 3 * 0x80);
    }
    return I(g_say.entrance);
}
int __cdecl FakeClass(int building)
{
    Record(kLitClass, 0, U(building));
    if (g_salt != 0 && Hash(2, 2) % 6 == 0) {
        BuildingNow<u8>(g_say.main, 0x9e) = static_cast<u8>(Hash(2, 3) % 4);
    }
    return g_say.most;
}
int __cdecl FakeWorkers(int building)
{
    Record(kLitWorkers, 0, U(building));
    if (g_salt != 0) { // the square is read after this
        BuildingNow<u16>(g_say.entrance, 0x26) = static_cast<u16>(Hash(3, 2));
        BuildingNow<u16>(g_say.entrance, 0x28) = static_cast<u16>(Hash(3, 3));
        BuildingNow<u8>(g_say.main, 1) = static_cast<u8>(Hash(3, 4));
    }
    return I(AlIn(Hash(3, 1), U(g_say.workers)));
}
// The ring's next number, or 0; its record holds nothing that is 0.
int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, U(owner | (kind << 8) | (direction << 16) | (onMap << 24)), U(x), U(y));
    if (g_salt != 0 && Hash(4, 1) % 4 == 0) {
        BuildingNow<u8>(g_say.main, 0x9e) = static_cast<u8>(Hash(4, 2) % 4);
    }
    const s32 count = Rd<s32>(kLitRingCount), head = Rd<s32>(kLitHead);
    if (count == 0) {
        return 0;
    }
    const s32 number = Rd<s32>(kLitRing + U(head) * 4);
    Wr<s32>(kLitHead, head + 1 >= 1999 ? 0 : head + 1);
    Wr<s32>(kLitRingCount, count - 1);
    if (number <= 0) {
        return 0;
    }
    for (u32 i = 0; i < kLitFigureSize; ++i) {
        FigureNow<u8>(U(number), i) = static_cast<u8>(Hash(U(number), i) | 1u);
    }
    return number;
}
int __cdecl FakeRemove(int figure, int unread)
{
    Record(kLitRemove, 0, U(figure), U(unread), FigureNow<u32>(U(figure), 0x24));
    FigureNow<u16>(U(figure), 0x3a) = 0;
    if (g_salt == 0) {
        return figure;
    }
    if (Hash(5, U(figure)) % 2 == 0) { // both are read again after it
        FigureNow<u8>(U(figure), 0x12) = static_cast<u8>(Hash(5, 2));
        FigureNow<u16>(U(figure), 0x82) = static_cast<u16>(Hash(5, 3));
    }
    return I(Hash(5, 1));
}
int __cdecl FakeTile(int building, int *x, int *y, int unread)
{
    Record(kLitTile, 0, U(building), U(unread));
    *x = g_salt == 0 ? 12 : I(Hash(6, 1));
    *y = g_salt == 0 ? 34 : I(Hash(6, 2));
    if (g_salt != 0 && Hash(6, 4) % 2 == 0) {
        FigureNow<u8>(U(unread), 0x12) = static_cast<u8>(Hash(6, 5));
    }
    return I(AlIn(Hash(6, 3), U(g_say.tile)));
}
int __cdecl FakeTake(int building, int *good)
{
    Record(kLitTake, 0, U(building), U(*good));
    if (g_salt != 0) { // read after it: where the figure is made and whose it is
        FigureNow<u16>(g_say.priest, 0x14) = static_cast<u16>(Hash(7, 2));
        FigureNow<u16>(g_say.priest, 0x16) = static_cast<u16>(Hash(7, 3));
        BuildingNow<u8>(g_say.store, 1) = static_cast<u8>(Hash(7, 4));
    }
    *good = g_say.good;
    return I(AlIn(Hash(7, 1), U(g_say.takes)));
}

// --- the models, from what the disassembly means

int ModelSpawn(int building)
{
    const u32 b = U(building);
    const u32 had = Rd<u8>(Building(b, 0x9e)) != 0 ? 1 : 0;
    const u32 day = Rd<u32>(kLitDay);
    if (day == 0) {
        Wr<u8>(Building(b, 0x32), static_cast<u8>(Rd<u8>(Building(b, 0x32)) + 255));
    }
    if (Rd<u8>(Building(b, 0x32)) > 19) {
        return I(AlIn(day, had));
    }
    const u32 altar = U(FakeAltar(building)), entrance = U(FakeEntrance(building));
    if (altar == 0 || Rd<u16>(Building(altar, 0x50)) != 0) {
        g_isAddress = true;
        return I(AlIn(Building(entrance, 0), had));
    }
    const int most = FakeClass(building);
    if (Rd<u8>(Building(b, 0x9e)) >= most) {
        return I(AlIn(U(most), had));
    }
    const u32 workers = U(FakeWorkers(building));
    if (static_cast<u8>(workers) == 0) {
        return I(AlIn(workers, had));
    }
    const int made = FakeCreate(Rd<u8>(Building(b, 1)), 65, Rd<s16>(Building(entrance, 0x26)),
                                Rd<s16>(Building(entrance, 0x28)), 0, 1);
    if (made == 0) {
        return I(had);
    }
    const u32 f = U(made);
    const u8 before = Rd<u8>(Building(b, 0x9e));
    Wr<u8>(Figure(f, 0x38), 6);
    Wr<u16>(Figure(f, 0x5a), static_cast<u16>(b));
    Wr<u16>(Figure(f, 0x36), 10);
    Wr<u32>(Figure(f, 0x15c), before);
    Wr<u8>(Building(b, 0x9e), static_cast<u8>(before + 1));
    Wr<u8>(Building(altar, 0xa1), static_cast<u8>(Rd<u8>(Building(altar, 0xa1)) + 1));
    if (static_cast<u8>(before + 1) == most) {
        Wr<u8>(Building(altar, 0x9f), 0);
    }
    g_isAddress = true;
    return I(AlIn(Figure(f, 0), 1));
}

int ModelIdle(u32 p, u32 eax)
{
    Wr<u8>(Figure(p, 0x38), 6);
    for (const u32 field : {0x36u, 0x5eu, 0x82u}) {
        Wr<u16>(Figure(p, field), 0);
    }
    return I(AlIn(eax, 0));
}
void ModelGoTo(u32 p, int x, int y)
{
    Wr<u16>(Figure(p, 0x24), static_cast<u16>(x));
    Wr<u16>(Figure(p, 0x26), static_cast<u16>(y));
}

int ModelAnimal(u32 p)
{
    const s32 target = Rd<s16>(Figure(p, 0x82));
    const u32 t = U(target);
    const int kind = Rd<u8>(Figure(t, 0x0a));
    const bool big = kind == 0x4c;
    if (Rd<u8>(Figure(t, 0x0e)) != 1 || (!big && kind != 0x31 && kind != 0x32) || Rd<u32>(Figure(t, 0x138)) != p) {
        return ModelIdle(p, t);
    }
    const bool there = Rd<u16>(Figure(p, 0x24)) == Rd<u16>(Figure(t, 0x14)) &&
                       Rd<u16>(Figure(p, 0x26)) == Rd<u16>(Figure(t, 0x16));
    if (!there && (Rd<u8>(Figure(p, 0x39)) == 0 || Rd<std::int8_t>(Figure(p, 0x11)) > 7)) {
        ModelGoTo(p, Rd<s16>(Figure(t, 0x14)), Rd<s16>(Figure(t, 0x16)));
        FakeRemove(I(p), 1);
    }
    const u32 tile = Rd<u32>(Figure(p, 0x20)), its = Rd<u32>(Figure(t, 0x20));
    if (tile != its) {
        return I(AlIn(big ? its : tile, 0));
    }
    u32 eax = tile;
    if (big) {
        const bool two = Rd<u8>(Figure(t, 0x0b)) == 2;
        Wr<u16>(Figure(t, 0x68), static_cast<u16>(p));
        Wr<u32>(Figure(t, 0x138), p);
        Wr<u8>(Figure(t, 0x38), two ? 0x15 : 0x14);
        if (two) {
            Wr<u16>(Figure(t, 0x36), 0);
            Wr<u8>(Figure(p, 0x38), 14);
        }
        int x = 0, y = 0;
        eax = U(FakeTile(Rd<s16>(Figure(p, 0x5a)), &x, &y, I(p)));
        const bool found = static_cast<u8>(eax) != 0;
        if (!found && !two) {
            return I(AlIn(eax, 0));
        }
        if (found) {
            ModelGoTo(p, x, y);
            eax = U(FakeRemove(I(p), 1));
        }
        if (found && two) {
            Wr<u16>(Figure(p, 0x3e), 1);
        }
        if (!two) {
            Wr<u8>(Figure(p, 0x38), 10);
        }
        const u16 link = Rd<u16>(Figure(p, 0x82));
        Wr<u16>(Figure(p, 0x5c), link);
        eax = (eax & 0xffff0000u) + link;
    }
    else {
        Wr<u8>(Figure(p, 0x38), 9);
        Wr<u8>(Figure(t, 0x0e), 2);
        Wr<u16>(Figure(p, 0x82), 0);
    }
    Wr<u8>(Figure(p, 1), 0);
    Wr<u8>(Figure(p, 0x11), Rd<u8>(Figure(p, 0x12)));
    Wr<u32>(Figure(p, 0x164), U(kind));
    return I(AlIn(eax, 0));
}

int ModelStorage(u32 p)
{
    const u32 store = U(Rd<s16>(Figure(p, 0x5e)));
    const int kind = Rd<s16>(Building(store, 0x10));
    if (kind != 0x39 && kind != 0x3a && kind != 0x3d && kind != 0x3e) {
        return ModelIdle(p, U(kind - 0x39));
    }
    if (Rd<u8>(Figure(p, 0x11)) != 8) {
        return I(AlIn(U(kind - 0x39), 0));
    }
    int good = 7;
    const u32 taken = U(FakeTake(I(store), &good));
    if (static_cast<u8>(taken) == 0) {
        return ModelIdle(p, taken);
    }
    const int made =
        FakeCreate(Rd<u8>(Building(store, 1)), 4, Rd<s16>(Figure(p, 0x14)), Rd<s16>(Figure(p, 0x16)), 4, 1);
    if (made == 0) {
        return 0;
    }
    const u32 c = U(made);
    Wr<u8>(Figure(c, 0x38), 18);
    Wr<u16>(Figure(c, 0x74), 400);
    Wr<u16>(Figure(c, 0x68), static_cast<u16>(p));
    Wr<u8>(Figure(c, 0x0b), static_cast<u8>(good));
    Wr<u32>(Figure(p, 0x128), c);
    Wr<u8>(Figure(p, 0x11), Rd<u8>(Figure(p, 0x12)));
    Wr<u8>(Figure(p, 0x38), 11);
    Wr<u8>(Figure(p, 1), 0);
    int x = 0, y = 0;
    const bool found = static_cast<u8>(FakeTile(Rd<s16>(Figure(p, 0x5a)), &x, &y, I(p))) != 0;
    ModelGoTo(p, found ? x : 0, found ? y : 0);
    Wr<u16>(Figure(p, 0x5e), 0);
    return I(AlIn(U(FakeRemove(I(p), 1)), 0));
}

int ModelCollect(u32 p)
{
    const int state = Rd<u8>(Figure(p, 0x38));
    return state == 7 ? ModelAnimal(p) : state == 8 ? ModelStorage(p) : ModelIdle(p, p * 97);
}

// --- the cases

void Case(Fn fn, int a, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [&] {
        const int r = fn == kSpawn ? zr::SanctuarySpawnPriest(a) : zr::PriestCollectOffering(a);
        // An address is counted from the game's own place (every table is as far from it; the last byte is the answer).
        return g_isAddress ? I(U(r) - (core::site::Map(kLitFigures) - kLitFigures)) : r;
    };
    const auto model = [&](u32) { // (runs first)
        g_isAddress = false;
        return fn == kSpawn ? ModelSpawn(a) : ModelCollect(U(a));
    };
    std::vector<ri::Region> more; // the records a larger table has past the declared ones
    if (g_figures > 2000) {
        more.push_back({Figure(2000, 0), (g_figures - 2000) * kLitFigureSize});
    }
    if (g_salt != 0) { // what the fakes change, which the original's callees do not
        more.push_back({Building(g_say.main, 1), 1});
        more.push_back({Building(g_say.main, 0x9e), 1});
        more.push_back({Building(g_say.altar, 0x50), 2});
        more.push_back({Building(g_say.entrance, 0x26), 4});
        more.push_back({Building(g_say.store, 1), 1});
    }
    const std::function<int()> elsewhere = [&ours] { return WithMovedTables(ours); };
    Compare(fn, moved ? elsewhere : ours, model, what, want, more);
}

void Ring(const std::vector<int> &numbers)
{
    Wr<s32>(kLitHead, 1998);
    Wr<s32>(kLitRingCount, I(static_cast<u32>(numbers.size())));
    for (std::size_t k = 0; k < numbers.size(); ++k) {
        Wr<s32>(kLitRing + ((1998 + static_cast<u32>(k)) % 1999) * 4, numbers[k]);
    }
}
void AnyRing()
{
    const int n = Rnd(200, 290);
    switch (Rnd(0, 7)) {
    case 0: Ring({}); break;
    case 1: Ring({-Rnd(0, 2), n}); break;
    default: Ring({n, n + 1}); break;
    }
}

void RandomSpawn(int e)
{
    const u32 b = U(Rnd(1, 240));
    g_say.main = b;
    g_say.altar = OneIn(10) ? 0 : b + U(Rnd(0, 9));
    g_say.entrance = OneIn(10) ? 0 : b + U(Rnd(0, 9));
    g_say.most = OneIn(12) ? 0 : Rnd(1, 3);
    g_say.workers = OneIn(8) ? 0 : Pick({1, 0x80});
    Wr<u8>(Building(b, 1), static_cast<u8>(Rnd(0, 9)));
    Wr<u8>(Building(b, 0x32), static_cast<u8>(Pick({0, 1, 19, 20, 21, 255, Rnd(1, 19), Rnd(1, 19), Rnd(1, 19)})));
    Wr<u8>(Building(b, 0x9e), static_cast<u8>(Pick({0, 0, 1, 1, 2, 3, 255})));
    Wr<u16>(Building(g_say.altar, 0x50), static_cast<u16>(OneIn(8) ? Pick({1, 0x100}) : 0));
    Wr<u8>(Building(g_say.altar, 0x9f), static_cast<u8>(Rnd(1, 255)));
    Wr<u8>(Building(g_say.altar, 0xa1), static_cast<u8>(Rnd(0, 255)));
    Wr<u32>(kLitDay, static_cast<u32>(Pick({0, 0, 1, 15, 0x12345})));
    AnyRing();
    Case(kSpawn, I(b), nullptr, nullptr, e % 40 == 0);
}

void RandomCollect(int e)
{
    const u32 p = U(Rnd(1, 150)), t = OneIn(20) ? 0 : p % 150 + 1; // never itself
    g_say.main = U(Rnd(0, 250));
    g_say.priest = p;
    g_say.store = U(Rnd(0, 250));
    g_say.takes = OneIn(6) ? 0 : Pick({1, 0x80});
    g_say.good = Rnd(1, 8);
    g_say.tile = OneIn(12) ? 0 : Pick({1, 1, 0x80});
    Fill(Figure(p, 0), kLitFigureSize);
    Fill(Figure(t, 0), kLitFigureSize);
    Wr<u8>(Figure(p, 0x38), static_cast<u8>(OneIn(15) ? Pick({6, 9, 0, 255}) : Pick({7, 7, 8})));
    Wr<u8>(Figure(p, 0x39), static_cast<u8>(Pick({0, 1, 0x80})));
    Wr<u8>(Figure(p, 0x11), static_cast<u8>(Pick({8, 8, 8, 0, 7, 9, 0x7f, 0x80})));
    Wr<s16>(Figure(p, 0x5a), static_cast<s16>(Rnd(0, 250)));
    Wr<s16>(Figure(p, 0x5e), static_cast<s16>(g_say.store));
    Wr<s16>(Figure(p, 0x82), static_cast<s16>(t));
    Wr<u8>(Figure(t, 0x0e), static_cast<u8>(OneIn(8) ? Pick({0, 2}) : 1));
    const int kind = OneIn(8) ? Pick({0x30, 0x33, 0x4b, 0x4d}) : Pick({0x4c, 0x4c, 0x31, 0x32});
    Wr<u8>(Figure(t, 0x0a), static_cast<u8>(kind));
    Wr<u8>(Figure(t, 0x0b), static_cast<u8>(Pick({2, 2, 1, 3, 0x82})));
    Wr<u32>(Figure(t, 0x138), OneIn(8) ? static_cast<u32>(Pick({0, I(p) + 0x10000})) : p);
    const int x = Rnd(0, 200), y = Rnd(0, 200), tile = Rnd(0, 0x12345);
    Wr<s16>(Figure(t, 0x14), static_cast<s16>(x));
    Wr<s16>(Figure(t, 0x16), static_cast<s16>(y));
    Wr<s16>(Figure(p, 0x24), static_cast<s16>(OneIn(3) ? x + Pick({1, 0x100}) : x));
    Wr<s16>(Figure(p, 0x26), static_cast<s16>(OneIn(3) ? y + Pick({1, 0x100}) : y));
    Wr<s32>(Figure(t, 0x20), tile);
    Wr<s32>(Figure(p, 0x20), OneIn(4) ? tile + Pick({1, 0x10000}) : tile);
    Wr<s16>(Building(g_say.store, 0x10), static_cast<s16>(OneIn(8) ? Pick({0x38, 0x3f, -1, 0x139}) : Rnd(0x39, 0x3e)));
    AnyRing();
    Case(kCollect, I(p), nullptr, nullptr, e % 40 == 0);
}

void RandomCases()
{
    for (u32 b = 0; b <= 250; ++b) {
        Fill(Building(b, 0), kLitBuildingSize);
    }
    for (int e = 0; e < 1500; ++e) {
        g_salt = static_cast<u32>(g_rng()) | 1u;
        RandomSpawn(e);
        g_salt = static_cast<u32>(g_rng()) | 1u;
        RandomCollect(e);
        g_salt = static_cast<u32>(g_rng()) | 1u;
        RandomCollect(e + 1);
    }
}

// The sanctuary 100 of the owner 3, its altar 101, its entrance 102 at (12, 34): one priest of two.
void Sanctuary()
{
    g_say = {100, 101, 102, 2, 1, 7, 50, 1, 3, 1};
    Wr<u32>(kLitDay, 0);
    Wr<u8>(Building(100, 1), 3);
    Wr<u8>(Building(100, 0x32), 1);
    Wr<u8>(Building(100, 0x9e), 1);
    Wr<u16>(Building(101, 0x50), 0);
    Wr<u8>(Building(101, 0x9f), 9);
    Wr<u8>(Building(101, 0xa1), 5);
    Wr<s16>(Building(102, 0x26), 12);
    Wr<s16>(Building(102, 0x28), 34);
    Ring({41});
}

void SpawnHandCases()
{
    Sanctuary();
    u32 want = 0xdc1501; // the record 41 is at 0xdc15ac; al 1
    Case(kSpawn, 100, "the second priest of two", &want);
    Check(Rd<u8>(Building(100, 0x32)) == 0 && Rd<u8>(Building(100, 0x9e)) == 2 && Rd<u8>(Building(101, 0xa1)) == 6 &&
              Rd<u8>(Building(101, 0x9f)) == 0,
          "priest_spawn: the countdown, two priests, the altar's queue and its +0x9f");
    Check(Rd<u8>(Figure(41, 0x38)) == 6 && Rd<u16>(Figure(41, 0x5a)) == 100 && Rd<u16>(Figure(41, 0x36)) == 10 &&
              Rd<u32>(Figure(41, 0x15c)) == 1,
          "priest_spawn: the priest's fields");
    Check(g_made.size() == 5 && g_made[0].who == kLitAltar && g_made[1].who == kLitEntrance &&
              g_made[2].who == kLitClass && g_made[3].who == kLitWorkers &&
              g_made[4] == Made{0x4d9fd0, 0x01004103, {12, 34, 0, 0}},
          "priest_spawn: what it asks, then a figure of the kind 0x41 at the entrance");
    Sanctuary();
    g_say.most = 3;
    Case(kSpawn, 100, "the second of three", &want);
    Check(Rd<u8>(Building(101, 0x9f)) == 9, "priest_spawn: the altar's +0x9f stays");

    Sanctuary();
    Wr<u8>(Building(100, 0x32), 0);
    Wr<u8>(Building(100, 0x9e), 0);
    want = 0;
    Case(kSpawn, 100, "the countdown at 0 on the first day", &want);
    Check(Rd<u8>(Building(100, 0x32)) == 255 && g_made.empty(), "priest_spawn: 0 less 1 is 255, too much");
    Sanctuary();
    Wr<u32>(kLitDay, 0x12345);
    Wr<u8>(Building(100, 0x32), 20);
    want = 0x12301;
    Case(kSpawn, 100, "the countdown at 20 on another day", &want);
    Check(Rd<u8>(Building(100, 0x32)) == 20 && g_made.empty(), "priest_spawn: the countdown stays");

    Sanctuary();
    g_say.altar = g_say.entrance = 0;
    want = 0x92e601; // the building 0 is at 0x92e658
    Case(kSpawn, 100, "no altar", &want);
    Check(g_made.size() == 2, "priest_spawn: the entrance is looked for all the same");
    Sanctuary();
    Wr<u16>(Building(101, 0x50), 0x100);
    want = 0x935501; // the building 102 is at 0x9355e8
    Case(kSpawn, 100, "the altar in use", &want);
    Sanctuary();
    Wr<u8>(Building(100, 0x9e), 2);
    want = 1;
    Case(kSpawn, 100, "as many priests as there may be", &want);
    Check(g_made.size() == 3, "priest_spawn: the workers are not asked about");
    Sanctuary();
    g_say.workers = 0;
    want = AlIn(Hash(3, 1), 1);
    Case(kSpawn, 100, "workers missing", &want);
    Sanctuary();
    Ring({0, 41});
    want = 1;
    Case(kSpawn, 100, "no figure", &want);
    Check(Rd<u8>(Building(100, 0x9e)) == 1 && Rd<u8>(Building(101, 0xa1)) == 5, "priest_spawn: nothing is counted");
}

// The priest 7 of the sanctuary 100 after the figure 41 of that kind, which is where he is.
void Hunt(u8 kind, u8 sub)
{
    Sanctuary();
    Wr<u8>(Figure(7, 0x01), 5);
    Wr<u8>(Figure(7, 0x38), 7);
    Wr<u8>(Figure(7, 0x39), 1);
    Wr<u8>(Figure(7, 0x11), 8);
    Wr<u8>(Figure(7, 0x12), 6);
    Wr<u16>(Figure(7, 0x3e), 0);
    Wr<u16>(Figure(7, 0x5a), 100);
    Wr<u16>(Figure(7, 0x5e), 50);
    Wr<u16>(Figure(7, 0x82), 41);
    Wr<u32>(Figure(7, 0x20), 0x1234);
    Wr<u16>(Figure(7, 0x24), 60);
    Wr<u16>(Figure(7, 0x26), 70);
    Wr<u8>(Figure(41, 0x0a), kind);
    Wr<u8>(Figure(41, 0x0b), sub);
    Wr<u8>(Figure(41, 0x0e), 1);
    Wr<u16>(Figure(41, 0x14), 60);
    Wr<u16>(Figure(41, 0x16), 70);
    Wr<u32>(Figure(41, 0x20), 0x1234);
    Wr<u32>(Figure(41, 0x138), 7);
}

void AnimalHandCases()
{
    u32 want = 0x1200;
    for (const u8 kind : {u8{0x31}, u8{0x32}}) {
        Hunt(kind, 0);
        Case(kCollect, 7, "a small animal caught", &want);
        Check(Rd<u8>(Figure(7, 0x38)) == 9 && Rd<u8>(Figure(7, 0x01)) == 0 && Rd<u8>(Figure(7, 0x11)) == 6 &&
                  Rd<u32>(Figure(7, 0x164)) == kind && Rd<u16>(Figure(7, 0x82)) == 0 &&
                  Rd<u8>(Figure(41, 0x0e)) == 2 && g_made.empty(),
              "priest_collect: it goes, he carries its kind");
    }
    want = 0; // 0x4d8990 answers 7, the animal's number 41 is below 256
    Hunt(0x4c, 2);
    Case(kCollect, 7, "a bull of the sort 2", &want);
    Check(Rd<u8>(Figure(41, 0x38)) == 0x15 && Rd<u16>(Figure(41, 0x68)) == 7 && Rd<u8>(Figure(7, 0x38)) == 0xe &&
              Rd<u16>(Figure(7, 0x3e)) == 1 && Rd<u16>(Figure(7, 0x24)) == 12 && Rd<u16>(Figure(7, 0x26)) == 34 &&
              Rd<u16>(Figure(7, 0x5c)) == 41 && Rd<u8>(Figure(7, 0x11)) == 6 && Rd<u32>(Figure(7, 0x164)) == 0x4c,
          "priest_collect: it follows him to the altar's tile");
    Check(g_made.size() == 2 && g_made[0] == Made{0x4ea450, 0, {100, 7, 0, 0}} && g_made[1].who == kLitRemove,
          "priest_collect: the altar's tile, then his route away");
    Hunt(0x4c, 1);
    Case(kCollect, 7, "a bull of another sort", &want);
    Check(Rd<u8>(Figure(41, 0x38)) == 0x14 && Rd<u8>(Figure(7, 0x38)) == 0xa && Rd<u16>(Figure(7, 0x3e)) == 0 &&
              Rd<u16>(Figure(7, 0x5c)) == 41,
          "priest_collect: the states 0x14 and 0xa");

    Hunt(0x4c, 2);
    Wr<u32>(Figure(41, 0x138), 8);
    Case(kCollect, 7, "another has claimed it", &want);
    Check(Rd<u8>(Figure(7, 0x38)) == 6 && Rd<u16>(Figure(7, 0x82)) == 0 && Rd<u16>(Figure(7, 0x5e)) == 0 &&
              g_made.empty(),
          "priest_collect: back to the state 6");
    Hunt(0x31, 0);
    Wr<u16>(Figure(41, 0x16), 71);
    Wr<u32>(Figure(41, 0x20), 0x5678);
    want = 0x1200;
    Case(kCollect, 7, "the animal has gone on", &want);
    Check(Rd<u16>(Figure(7, 0x26)) == 71 && Rd<u8>(Figure(7, 0x38)) == 7 && g_made.size() == 1,
          "priest_collect: he goes after it");
    Hunt(0x4c, 0);
    Wr<u16>(Figure(41, 0x14), 61);
    Wr<u32>(Figure(41, 0x20), 0x5678);
    Wr<u8>(Figure(7, 0x11), 7);
    want = 0x5600;
    Case(kCollect, 7, "the bull has gone on, he is between two tiles", &want);
    Check(Rd<u16>(Figure(7, 0x24)) == 60 && g_made.empty(), "priest_collect: not before the next tile");
    Hunt(0x31, 0);
    Wr<u8>(Figure(7, 0x38), 9);
    want = 0x200; // 7 * 97 = 0x2a7
    Case(kCollect, 7, "in another state", &want);
}

void StorageHandCases()
{
    u32 want = 0;
    const auto at = [](s16 kind, u8 direction) {
        Hunt(0x31, 0);
        Wr<u8>(Figure(7, 0x38), 8);
        Wr<u8>(Figure(7, 0x11), direction);
        Wr<s16>(Figure(7, 0x14), 21);
        Wr<s16>(Figure(7, 0x16), 22);
        Wr<s16>(Building(50, 0x10), kind);
        Wr<u8>(Building(50, 1), 4);
        Ring({42});
    };
    // The jump table's six entries, and a kind on each side of them.
    const struct {
        s16 kind;
        u32 answer;
        bool store;
    } kinds[] = {{0x38, 0xffffff00, false}, {0x39, 0, true},  {0x3a, 0, true}, {0x3b, 0, false},
                 {0x3c, 0, false},          {0x3d, 0, true},  {0x3e, 0, true}, {0x3f, 0, false}};
    for (const auto &k : kinds) {
        at(k.kind, 7);
        Case(kCollect, 7, "on the way to a building", &k.answer);
        Check(Rd<u8>(Figure(7, 0x38)) == (k.store ? 8 : 6) && g_made.empty(),
              "priest_collect: only the kinds 0x39, 0x3a, 0x3d and 0x3e keep him in the state 8");
        at(k.kind, 8);
        Case(kCollect, 7, "at a building", &k.answer);
        Check(Rd<u8>(Figure(7, 0x38)) == (k.store ? 0xb : 6), "priest_collect: and give him something");
    }
    at(0x39, 8);
    Case(kCollect, 7, "at a granary", &want);
    Check(Rd<u8>(Figure(42, 0x38)) == 0x12 && Rd<u16>(Figure(42, 0x74)) == 400 && Rd<u16>(Figure(42, 0x68)) == 7 &&
              Rd<u8>(Figure(42, 0x0b)) == 3,
          "priest_collect: the carrier with 400 of the good 3 behind him");
    Check(Rd<u32>(Figure(7, 0x128)) == 42 && Rd<u16>(Figure(7, 0x24)) == 12 && Rd<u16>(Figure(7, 0x26)) == 34 &&
              Rd<u16>(Figure(7, 0x5e)) == 0 && Rd<u8>(Figure(7, 0x11)) == 6 && Rd<u8>(Figure(7, 0x01)) == 0,
          "priest_collect: to the altar's tile");
    Check(g_made.size() == 4 && g_made[0] == Made{0x4e9e50, 0, {50, 7, 0, 0}} &&
              g_made[1] == Made{0x4d9fd0, 0x01040404, {21, 22, 0, 0}} && g_made[2].who == kLitTile &&
              g_made[3].who == kLitRemove,
          "priest_collect: 400 first, then a figure of the kind 4 where he is");
    at(0x39, 8);
    g_say.takes = 0;
    want = AlIn(Hash(7, 1), 0);
    Case(kCollect, 7, "not 400 of anything", &want);
    Check(Rd<u8>(Figure(7, 0x38)) == 6 && g_made.size() == 1, "priest_collect: back to the state 6, nobody made");
    at(0x39, 8);
    Ring({});
    want = 0;
    Case(kCollect, 7, "no figure left", &want);
    Check(Rd<u8>(Figure(7, 0x38)) == 8 && Rd<u16>(Figure(7, 0x5e)) == 50 && g_made.size() == 2,
          "priest_collect: the 400 are gone, he stays as he was");
}

// Figures the game has no room for, in tables moved and grown.
void LargerHandCases()
{
    g_figures = 2100;
    Sanctuary();
    Ring({2050});
    u32 want = ((0xdbd788 + 2050 * 0x184) & 0xffffff00u) | 1u;
    Case(kSpawn, 100, "the figure 2050 of a larger table", &want, true);
    Check(Rd<u16>(Figure(2050, 0x5a)) == 100, "priest_spawn: it is the priest");
    Hunt(0x31, 0);
    Wr<u8>(Figure(7, 0x38), 8);
    Wr<s16>(Building(50, 0x10), 0x3a);
    Ring({2051});
    want = 0;
    Case(kCollect, 7, "the figure 2051 of a larger table", &want, true);
    Check(Rd<u32>(Figure(7, 0x128)) == 2051 && Rd<u16>(Figure(2051, 0x68)) == 7, "priest_collect: it is the carrier");
    g_figures = 2000;
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const std::vector<ri::Region> create = {{0xdbd788, 0x184, 0x184, 2000}, {0xdbb838, 0x14}, {0xdbb84c, 7996},
                                            {0xef57f0, 4},                  {0xef5800, 0x5bc}, {0xd0d878, 103968},
                                            {0x8f9858, 8808},               {0xfeb084, 4},     {0xfeb0c8, 4},
                                            {0xf13624, 0x1c4}};
    std::vector<ri::Region> spawn = create, collect = create;
    for (const ri::Region &r : {ri::Region{0x92e68a, 1, 0x118, 4000}, ri::Region{0x92e6f6, 2, 0x118, 4000},
                                ri::Region{0x92e6f9, 1, 0x118, 4000}, ri::Region{0xfe463c, 4, 16, 170},
                                ri::Region{0x91ea0c, 4}}) {
        spawn.push_back(r);
    }
    for (const ri::Region &r :
         {ri::Region{0xef4fe8, 2, 2, 1000}, ri::Region{0x92e694, 2, 0x118, 4000}, ri::Region{0x92e6ae, 18, 0x118, 4000},
          ri::Region{0xd4cfc8, 207936}, ri::Region{0xfe9844, 144}, ri::Region{0xfeb2ac, 288},
          ri::Region{0xfe463c, 4, 16, 170}, ri::Region{0x91ea0c, 4}}) {
        collect.push_back(r);
    }
    g_functions = {
        {&zr::kSanctuarySpawnPriest,
         "priest_spawn",
         0x4e97d0,
         {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10, 0x56},
         C,
         1,
         18,
         spawn,
         {{O, kLitAltar}, {O, kLitEntrance}, {O, kLitClass}, {O, kLitWorkers}, {W, kLitCreate}}},
        {&zr::kPriestCollectOffering,
         "priest_collect",
         0x4e99f0,
         {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
         C,
         1,
         52,
         collect,
         {{O, kLitRemove}, {O, kLitTile}, {W, kLitTake}, {W, kLitCreate}}},
    };
    Begin(g_functions.size());
    // The buildings and figures of the random cases have numbers below 300.
    g_parts = {{0x91e000, 0x91f000}, {0x92e000, 0x944000}, {0xdbb000, 0xddb000}};
    WriteJump(kLitAltar, reinterpret_cast<const void *>(&FakeAltar));
    WriteJump(kLitEntrance, reinterpret_cast<const void *>(&FakeEntrance));
    WriteJump(kLitClass, reinterpret_cast<const void *>(&FakeClass));
    WriteJump(kLitWorkers, reinterpret_cast<const void *>(&FakeWorkers));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitRemove, reinterpret_cast<const void *>(&FakeRemove));
    WriteJump(kLitTile, reinterpret_cast<const void *>(&FakeTile));
    WriteJump(kLitTake, reinterpret_cast<const void *>(&FakeTake));
    CheckRegistrations();
    SpawnHandCases();
    AnimalHandCases();
    StorageHandCases();
    LargerHandCases();
    RandomCases();
    Check(g_movedRuns > 80, "some of the calls with the tables at another place");
    return Finish();
}
