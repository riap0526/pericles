// Offline test of games/zeus/reimpl/figure/cart_senders (0x4f70b0, 0x495b20), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the callees'
// calls in order, only declared bytes written, every branch mark reached; some of the states also with the tables at
// another place (test_moved_tables.h). The fake of 0x40ead0 notes what the two places it is handed hold, and fills
// them; the others answer with junk in the bytes of eax nobody should look at. This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/figure/cart_senders.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitRoad = 0x4a3b40, kLitCost = 0x433d50, kLitCreate = 0x4d9fd0, kLitSupply = 0x40ead0;
constexpr u32 kLitTotal = 0x40f890, kLitAssign = 0x4dd0b0, kLitPair = 0x4a3c90;
constexpr u32 kLitY = 0xf13940, kLitX = 0xf13944, kLitYear = 0xfe97b4, kLitFour = 0xfeb51c;

enum Fn { kCart, kBuyer };

// What the fakes answer in the present case.
u32 g_building = 1;
u32 g_road = 0, g_pair = 0;
s32 g_cost = 0, g_found = 0, g_total = 0;
int g_make = 0;
// What the fakes change of what is read again after them (0, -1: nothing): added to counts and places, the good the
// building has once the cart is made, and whether the second look for a road finds none.
u16 g_moved = 0;
int g_goodAfter = -1;
bool g_onlyOneRoad = false;
int g_list[5] = {0, 0, 0, 0, 0};

int __cdecl FakeRoad(int x, int y, int size)
{
    Record(kLitRoad, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size),
           BuildingNow<u8>(g_building, 0x32));
    if (g_onlyOneRoad && g_made.size() > 1) {
        return 0;
    }
    if (g_road != 0) {
        Wr<s32>(kLitY, y + 1);
        Wr<s32>(kLitX, x - 1);
    }
    return static_cast<int>(g_road);
}
int __cdecl FakeCost(int type, int column)
{
    Record(kLitCost, 0, static_cast<u32>(type), static_cast<u32>(column));
    return g_cost;
}
int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, 0, static_cast<u32>(owner), static_cast<u32>(kind), static_cast<u32>(x), static_cast<u32>(y));
    Record(kLitCreate, 1, static_cast<u32>(direction), static_cast<u32>(onMap), BuildingNow<u8>(g_building, 0xdb),
           Rd<u32>(kLitFour));
    if (kind == 4) { // the corral's
        BuildingNow<u16>(g_building, 0x3c) = static_cast<u16>(BuildingNow<u16>(g_building, 0x3c) + g_moved);
    }
    if (kind == 4 && g_goodAfter >= 0) {
        BuildingNow<u8>(g_building, 0x43) = static_cast<u8>(g_goodAfter);
        Wr<u32>(kLitYear + static_cast<u32>(g_goodAfter) * 4, g_moved * 3u);
    }
    if (g_make != 0) {
        FigureNow<u8>(static_cast<u32>(g_make), 0x0a) = static_cast<u8>(kind);
        FigureNow<u8>(static_cast<u32>(g_make), 0x0e) = 1;
        FigureNow<u16>(static_cast<u32>(g_make), 0x5a) = 0;
    }
    return g_make;
}
int __cdecl FakeSupply(int shop, int mode, int *list, unsigned char *flooded, int slot)
{
    Record(kLitSupply, 0, static_cast<u32>(shop), static_cast<u32>(mode), static_cast<u32>(slot), *flooded);
    Record(kLitSupply, 1, static_cast<u32>(list[0]), static_cast<u32>(list[1]), static_cast<u32>(list[2]),
           static_cast<u32>(list[3]));
    Record(kLitSupply, 2, static_cast<u32>(list[4]), BuildingNow<u16>(g_building, 0x2c));
    std::memcpy(list, g_list, sizeof g_list);
    *flooded = 1;
    Wr<s32>(kLitY, Rd<s32>(kLitY) + 1000);
    Wr<s32>(kLitX, Rd<s32>(kLitX) + g_moved);
    BuildingNow<u8>(g_building, 0x01) = static_cast<u8>(BuildingNow<u8>(g_building, 0x01) + g_moved);
    return g_found;
}
int __cdecl FakeTotal(int good)
{
    Record(kLitTotal, 0, static_cast<u32>(good));
    return g_total;
}
int __cdecl FakeAssign(int figure) // with what the figure knows by then
{
    const u32 f = static_cast<u32>(figure);
    Record(kLitAssign, 0, f, FigureNow<u16>(f, 0x5a), FigureNow<u8>(f, 0x38), BuildingNow<u16>(g_building, 0x2c));
    FigureNow<u16>(f, 0x70) = 0x4321;
    return static_cast<int>(Hash(f, 3));
}
int __cdecl FakePair(int x, int y, int direction)
{
    Record(kLitPair, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(direction));
    if ((g_pair & 1u) != 0) {
        Wr<s32>(kLitY, 0x50000 + y + 2);
        Wr<s32>(kLitX, 0x60000 + x + 1);
    }
    return static_cast<int>(g_pair);
}

// --- the models, from what the disassembly means

u32 ModelCart(u32 n)
{
    const u32 b = Building(n, 0);
    const bool blessed = Rd<u8>(b + 0xdb) != 0;
    const u32 load = blessed ? 400 : 100;
    if (blessed) {
        Wr<u8>(b + 0xdb, 0);
    }
    const u32 good = Rd<u8>(b + 0x43);
    if (good == 4) {
        Wr<u32>(kLitFour, Rd<u32>(kLitFour) + load);
    }
    const u32 f = static_cast<u32>(FakeCreate(Rd<u8>(b + 1), 4, Rd<s16>(b + 0x26), Rd<s16>(b + 0x28), 4, 1));
    if (f == 0) {
        return 0;
    }
    Wr<u16>(b + 0x2a, static_cast<u16>(f));
    Wr<u16>(b + 0x3c, static_cast<u16>(Rd<u16>(b + 0x3c) - 100));
    const u32 after = Rd<u8>(b + 0x43); // read again: 0x4f711b, 0x4f7135
    Wr<u32>(kLitYear + after * 4, Rd<u32>(kLitYear + after * 4) + load);
    Wr<u8>(Figure(f, 0x38), 6);
    Wr<u8>(Figure(f, 0x0b), static_cast<u8>(after));
    Wr<u16>(Figure(f, 0x74), static_cast<u16>(load));
    Wr<u16>(Figure(f, 0x5a), static_cast<u16>(n));
    Wr<u16>(Figure(f, 0x36), 30);
    return after;
}

u32 ModelBuyer(u32 n)
{
    const u32 b = Building(n, 0);
    const auto road = [b] { return static_cast<u32>(FakeRoad(Rd<s16>(b + 6), Rd<s16>(b + 8), Rd<u8>(b + 3))); };
    if (Rd<s16>(b + 0x18) <= 0) {
        Wr<u8>(b + 0xd3, 2);
    }
    u32 eax = road();
    if (eax == 0) {
        return 0;
    }
    if (Rd<u8>(b + 0xda) != 0) {
        return AlIn(eax, Rd<u8>(b + 0xda));
    }
    const s32 cost = FakeCost(Rd<s16>(b + 0x10), 5);
    if (cost <= 0) {
        return static_cast<u32>(cost);
    }
    const s32 percent = Rd<s16>(b + 0x40) * 100 / cost;
    if (percent < 1) {
        return static_cast<u32>(percent);
    }
    const int wait = percent >= 100 ? 2 : percent >= 25 ? 6 - percent / 25 : 10;
    const u8 days = static_cast<u8>(Rd<u8>(b + 0x32) + 1);
    Wr<u8>(b + 0x32, days);
    if (days <= wait) {
        return days;
    }
    const s16 noted = Rd<s16>(b + 0x2c);
    eax = static_cast<u16>(noted);
    if (noted > 0) {
        const u32 man = static_cast<u32>(noted);
        eax = man * 388;
        const u8 kind = Rd<u8>(Figure(man, 0x0a));
        if (Rd<u8>(Figure(man, 0x0e)) != 0 && (kind == 0 || kind == 0x25) &&
            Rd<s16>(Figure(man, 0x5a)) == static_cast<s32>(n)) {
            return eax;
        }
        Wr<u16>(b + 0x2c, 0);
    }
    if (Rd<s16>(b + 0x74) >= 201) {
        return eax;
    }
    Wr<u8>(b + 0x32, 0);
    road();
    int list[5];
    std::fill(list, list + 5, -1);
    unsigned char flooded = 0;
    const s32 found = FakeSupply(static_cast<int>(n), 2, list, &flooded, 15);
    if (found <= 0) {
        const s32 total = FakeTotal(15);
        if (total != 0) {
            Wr<u32>(b + 0xe0, 2);
        }
        return static_cast<u32>(total);
    }
    const u32 f = static_cast<u32>(FakeCreate(Rd<u8>(b + 1), 0x25, Rd<s32>(kLitX), Rd<s32>(kLitY), 0, 1));
    Wr<u32>(b + 0xe0, 0);
    if (f == 0) {
        return 0;
    }
    Wr<u8>(Figure(f, 0x38), 6);
    Wr<u16>(b + 0x2c, static_cast<u16>(f));
    Wr<u16>(Figure(f, 0x5a), static_cast<u16>(n));
    FakeAssign(static_cast<int>(f));
    Wr<u16>(Figure(f, 0x5e), static_cast<u16>(found));
    std::memcpy(Mem(Figure(f, 0x9c)), list, 20);
    std::memset(Mem(Figure(f, 0xb0)), 0, 40);
    const u32 s = Building(static_cast<u32>(found), 0);
    const u32 pair = static_cast<u32>(FakePair(Rd<s16>(s + 6), Rd<s16>(s + 8), Rd<u8>(s + 0xac)));
    Wr<u16>(Figure(f, 0x24), Rd<u16>(kLitX));
    Wr<u16>(Figure(f, 0x26), Rd<u16>(kLitY));
    return (pair & 0xffff0000u) | Opaque(Rd<u16>(kLitX));
}

// What the fakes write that the functions do not: a building's owner and its good.
const std::vector<ri::Region> kFakeWrites = {{kLitBuildings + 1, 1, kLitBuildingSize, 4000},
                                             {kLitBuildings + 0x43, 1, kLitBuildingSize, 4000}};

void Case(Fn f, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const u32 n = g_building;
    const std::function<int()> ours = [f, n] {
        const int building = static_cast<int>(n);
        return f == kCart ? zr::CorralSendCart(Self(kNoSelf), building) : zr::ChariotFactorySendBuyer(building);
    };
    const auto model = [f, n](u32) { return static_cast<int>(f == kCart ? ModelCart(n) : ModelBuyer(n)); };
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want, kFakeWrites);
}

// --- the states

void RandomState(Fn f)
{
    g_salt = static_cast<u32>(g_rng());
    g_building = static_cast<u32>(Pick({1, 2, 3999}));
    const u32 b = Building(g_building, 0);
    for (u32 n : {2u, 7u, 3999u}) {
        Fill(Building(n, 0), 0x118);
    }
    Fill(b, 0x118);
    for (u32 n : {1u, 5u, 1999u}) {
        Fill(Figure(n, 0), 0x184);
    }
    g_make = OneIn(5) ? 0 : Pick({1, 5, 1999});
    g_moved = static_cast<u16>(Pick({0, 1, 300}));
    g_goodAfter = OneIn(2) ? -1 : Rnd(0, 35);
    g_onlyOneRoad = OneIn(3);
    if (f == kCart) {
        Fill(kLitYear, 36 * 4);
        Wr<u32>(kLitFour, static_cast<u32>(g_rng()));
        Wr<u8>(b + 0x43, static_cast<u8>(Pick({4, 4, 3, 5, 0, 35, Rnd(0, 35)})));
        Wr<u8>(b + 0xdb, static_cast<u8>(Pick({0, 0, 1, 0x80})));
        return;
    }
    Wr<s16>(b + 0x18, static_cast<s16>(Pick({1, 0, -1, 32767, -32768})));
    Wr<u8>(b + 0xda, static_cast<u8>(OneIn(14) ? Pick({1, 0x80}) : 0));
    g_cost = OneIn(14) ? Pick({0, -1, -70000}) : Pick({100, 100, 7, 12, 1});
    const int step = Rnd(0, 4);
    constexpr int kShares[] = {100, 75, 50, 25, 1}, kWaits[] = {2, 3, 4, 5, 10};
    const int workers = OneIn(12) ? Pick({0, -1, -32768, 32767})
                                  : g_cost <= 0 ? 5 : (kShares[step] * g_cost + 99) / 100 + Pick({0, 0, 0, -1, 1});
    Wr<s16>(b + 0x40, static_cast<s16>(workers));
    const int wait = kWaits[step];
    Wr<u8>(b + 0x32, static_cast<u8>(Pick({wait, wait, wait, wait - 1, wait + 1, 254, 254, 255, 0})));
    const int man = Pick({0, 0, -1, -32768, 1, 5, 1999});
    Wr<s16>(b + 0x2c, static_cast<s16>(man));
    if (man > 0) {
        const u32 m = static_cast<u32>(man);
        Wr<u8>(Figure(m, 0x0e), static_cast<u8>(Pick({0, 1, 1, 1, 0x80})));
        Wr<u8>(Figure(m, 0x0a), static_cast<u8>(Pick({0x25, 0x25, 0, 0x24, 0x26, 0x80})));
        Wr<s16>(Figure(m, 0x5a), static_cast<s16>(OneIn(3) ? static_cast<int>(g_building) : Pick({0, 9, -1})));
    }
    Wr<s16>(b + 0x74, static_cast<s16>(Pick({0, 199, 200, 200, 201, 300, -1, -32768})));
    g_road = OneIn(14) ? 0 : static_cast<u32>(g_rng()) | 0x100u;
    g_pair = static_cast<u32>(g_rng());
    g_found = OneIn(3) ? Pick({0, 0, -1, -5}) : Pick({2, 7, 3999});
    g_total = OneIn(2) ? 0 : Pick({1, 700, -3, 0x10000});
    for (int &v : g_list) {
        v = Pick({-1, 0xf, static_cast<int>(g_rng())});
    }
}

void Ready()
{
    std::memset(Mem(kLitBuildings), 0, 10 * 0x118);
    std::memset(Mem(kLitFigures), 0, 10 * 0x184);
    std::memset(Mem(kLitYear), 0, 36 * 4);
    Wr<u32>(kLitFour, 0);
    g_building = 3;
    g_make = 5;
    g_moved = 0;
    g_goodAfter = -1;
    g_onlyOneRoad = false;
    g_road = 0x55667701;
    g_cost = 100;
}

void HandCases()
{
    const u32 b = 0x92e658 + 3 * 0x118;
    const auto called = [](std::size_t k, u32 who, u32 self, u32 a0, u32 a1, u32 a2, u32 a3) {
        return k < g_made.size() && g_made[k] == Made{who, self, {a0, a1, a2, a3}};
    };

    const auto corral = [](u8 good, u8 blessed) {
        Ready();
        Wr<u8>(b + 1, 2);
        Wr<s16>(b + 0x26, 12);
        Wr<s16>(b + 0x28, 34);
        Wr<s16>(b + 0x3c, 250);
        Wr<u8>(b + 0x43, good);
        Wr<u8>(b + 0xdb, blessed);
        Wr<u32>(kLitYear + good * 4u, 1000);
        Wr<u32>(kLitFour, 7);
    };
    corral(4, 1);
    u32 want = 4;
    Case(kCart, "corral_cart: blessed, the good 4", &want);
    Check(g_made.size() == 2 && called(0, 0x4d9fd0, 0, 2, 4, 12, 34) && called(1, 0x4d9fd0, 1, 4, 1, 0, 407),
          "corral_cart: the blessing taken and the good 4 counted before the figure is made");
    Check(Rd<u16>(Figure(5, 0x74)) == 400 && Rd<u8>(Figure(5, 0x0b)) == 4 && Rd<u8>(Figure(5, 0x38)) == 6 &&
              Rd<u16>(Figure(5, 0x5a)) == 3 && Rd<u16>(Figure(5, 0x36)) == 0x1e && Rd<u16>(b + 0x2a) == 5 &&
              Rd<u16>(b + 0x3c) == 150 && Rd<u32>(kLitYear + 16) == 1400,
          "corral_cart: 400 on the cart, 100 off the building");
    corral(4, 0);
    g_make = 0;
    want = 0;
    Case(kCart, "corral_cart: no figure", &want);
    Check(Rd<u32>(kLitFour) == 107 && Rd<u32>(kLitYear + 16) == 1000 && Rd<u16>(b + 0x3c) == 250,
          "corral_cart: counted in the total of the good 4 all the same");
    corral(6, 0);
    want = 6;
    Case(kCart, "corral_cart: another good", &want);
    Check(Rd<u32>(kLitFour) == 7 && Rd<u32>(kLitYear + 24) == 1100, "corral_cart: 100 in its own total only");

    const auto factory = [](u8 days) {
        Ready();
        Wr<u8>(b + 1, 2);
        Wr<u8>(b + 3, 4);
        Wr<s16>(b + 6, 10);
        Wr<s16>(b + 8, 20);
        Wr<s16>(b + 0x10, 0xd4);
        Wr<s16>(b + 0x18, 1);
        Wr<u8>(b + 0x32, days);
        Wr<s16>(b + 0x40, 100);
        Wr<u32>(b + 0xe0, 9);
        const u32 ranch = 0x92e658 + 7 * 0x118;
        Wr<s16>(ranch + 6, 30);
        Wr<s16>(ranch + 8, 40);
        Wr<u8>(ranch + 0xac, 2);
        g_found = 7;
        g_total = 0;
        g_pair = 0x77770001;
        const int list[5] = {0xf, -1, -1, -1, -1};
        std::memcpy(g_list, list, sizeof list);
    };
    factory(2);
    want = 0x7777001f;
    Case(kBuyer, "chariot_buyer: the third day with all the workers", &want);
    Check(g_made.size() == 10 && called(0, 0x4a3b40, 0, 10, 20, 4, 2) && called(1, 0x433d50, 0, 0xd4, 5, 0, 0) &&
              called(2, 0x4a3b40, 0, 10, 20, 4, 0) && called(3, 0x40ead0, 0, 3, 2, 15, 0) &&
              called(4, 0x40ead0, 1, 0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff) &&
              called(5, 0x40ead0, 2, 0xffffffff, 0, 0, 0),
          "chariot_buyer: the road asked for twice, then the search with five times -1 and 0");
    Check(called(6, 0x4d9fd0, 0, 2, 0x25, 9, 1021) && called(8, 0x4dd0b0, 0, 5, 3, 6, 5) &&
              called(9, 0x4a3c90, 0, 30, 40, 2, 0),
          "chariot_buyer: the square read after the search; his number asked for when he knows his building");
    Check(Rd<u16>(b + 0x2c) == 5 && Rd<u8>(b + 0x32) == 0 && Rd<u32>(b + 0xe0) == 0 && Rd<u16>(Figure(5, 0x5e)) == 7 &&
              Rd<u32>(Figure(5, 0x9c)) == 0xf && Rd<u32>(Figure(5, 0xac)) == 0xffffffff &&
              Rd<u32>(Figure(5, 0xb0)) == 0 && Rd<u16>(Figure(5, 0x24)) == 31 && Rd<u16>(Figure(5, 0x26)) == 42,
          "chariot_buyer: what he is told");
    factory(2);
    g_pair = 0;
    want = 9;
    Case(kBuyer, "chariot_buyer: no road beside the other building", &want);
    Check(Rd<u16>(Figure(5, 0x24)) == 9 && Rd<u16>(Figure(5, 0x26)) == 1021, "chariot_buyer: he is sent where he is");
    factory(2);
    g_make = 0;
    want = 0;
    Case(kBuyer, "chariot_buyer: no figure", &want);
    Check(Rd<u32>(b + 0xe0) == 0 && Rd<u16>(b + 0x2c) == 0, "chariot_buyer: +0xe0 is 0 even so");
    factory(2);
    g_found = 0;
    g_total = 300;
    want = 300;
    Case(kBuyer, "chariot_buyer: the city has the good, but no way to it", &want);
    Check(Rd<u32>(b + 0xe0) == 2, "chariot_buyer: +0xe0 is 2");
    factory(2);
    g_found = 0;
    want = 0;
    Case(kBuyer, "chariot_buyer: the city has none", &want);
    Check(Rd<u32>(b + 0xe0) == 9, "chariot_buyer: +0xe0 as it was");
    factory(2);
    Wr<u16>(b + 0x2c, 6);
    Wr<u8>(Figure(6, 0x0e), 1);
    Wr<u8>(Figure(6, 0x0a), 0x25);
    Wr<u16>(Figure(6, 0x5a), 3);
    want = 0x918; // 6 * 0x184
    Case(kBuyer, "chariot_buyer: his man is under way", &want);
    Check(Rd<u8>(b + 0x32) == 3 && Rd<u16>(b + 0x2c) == 6, "chariot_buyer: the count runs on");
    factory(2);
    Wr<u16>(b + 0x2c, 0xfffe);
    Wr<u16>(b + 0x74, 201);
    want = 0xfffe;
    Case(kBuyer, "chariot_buyer: enough in stock", &want);
    Check(g_made.size() == 2 && Rd<u8>(b + 0x32) == 3, "chariot_buyer: the count runs on there too");
}

void RandomCases()
{
    for (int e = 0; e < 600; ++e) {
        RandomState(kCart);
        Case(kCart, nullptr, nullptr, e % 12 == 0);
    }
    for (int e = 0; e < 2000; ++e) {
        RandomState(kBuyer);
        Case(kBuyer, nullptr, nullptr, e % 25 == 0);
    }
}

} // namespace

int main()
{
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const auto building = [](u32 field, u32 bytes) { return ri::Region{0x92e658 + field, bytes, 0x118, 4000}; };
    const std::vector<ri::Region> create = {{0xdbd788, 0x184, 0x184, 2000},
                                            {0xdbb838, 0x14},
                                            {0xdbb84c, 1999 * 4},
                                            {0xef57f0, 4},
                                            {0xef5800, 0x5bc},
                                            {0xd0d878, 103968},
                                            {0x8f9858, 8808},
                                            {0xfeb084, 4},
                                            {0xfeb0c8, 4},
                                            {0xf13624, 0x1c4}};
    std::vector<ri::Region> cart = create, buyer = create;
    cart.insert(cart.end(), {building(0x2a, 2), building(0x3c, 2), building(0xdb, 1), {0xfeb51c, 4}, {0xfe97b4, 144}});
    // The square found, the building's own fields, the good a storage gets next; then what 0x40ead0 writes.
    buyer.insert(buyer.end(), {{0xf13940, 8},
                               building(0x2c, 2),
                               building(0x32, 1),
                               building(0xd3, 1),
                               building(0xe0, 4),
                               {0x91ea0c, 4},
                               {0xa3fd58, 108}});
    for (const u32 matrix : {0xa3fdc4u, 0xaa9544u}) {
        for (u32 r = 0; r < 27; ++r) {
            buyer.push_back({matrix + r * 0x3e80, 0x3e80});
        }
    }
    buyer.insert(buyer.end(), {{0xb12cc4, 108},
                               {0xf13958, 8},
                               building(0xa8, 1),
                               building(0xae, 1),
                               {0x10790d0, 0xccd8 * 4},
                               {0x10ac0a0, 0xcb10 * 4},
                               {0x102d1c4, 4},
                               {0x102d1f4, 12},
                               {0x10df2c0, 4}});
    g_functions = {
        {&zr::kCorralSendCart,
         "corral_cart",
         0x4f70b0,
         {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0x8d},
         ri::Conv::kThiscall,
         1,
         6,
         cart,
         {{W, kLitCreate}}},
        {&zr::kChariotFactorySendBuyer,
         "chariot_buyer",
         0x495b20,
         {0x83, 0xec, 0x14, 0x83, 0xc8, 0xff, 0x53, 0x8b},
         ri::Conv::kCdecl,
         1,
         38,
         buyer,
         {{W, kLitRoad},
          {W, kLitCost},
          {O, kLitSupply},
          {W, kLitTotal},
          {W, kLitCreate},
          {O, kLitAssign},
          {O, kLitPair}}},
    };
    Begin(g_functions.size());
    // The buildings 1, 2, 7 and 3999, the figures 1, 5 and 1999, the square found, the goods' totals.
    g_parts = {{0x92e000, 0x930000}, {0xa3f000, 0xa41000}, {0xdbd000, 0xdbf000}, {0xe7a000, 0xe7c000},
               {0xf13000, 0xf14000}, {0xfe9000, 0xfea000}, {0xfeb000, 0xfec000}};
    WriteJump(kLitRoad, reinterpret_cast<const void *>(&FakeRoad));
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitSupply, reinterpret_cast<const void *>(&FakeSupply));
    WriteJump(kLitTotal, reinterpret_cast<const void *>(&FakeTotal));
    WriteJump(kLitAssign, reinterpret_cast<const void *>(&FakeAssign));
    WriteJump(kLitPair, reinterpret_cast<const void *>(&FakePair));
    CheckRegistrations();
    HandCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
