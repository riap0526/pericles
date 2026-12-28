// Offline test of games/zeus/reimpl/figure/missiles_and_trains (0x4d9d70, 0x4adf30, 0x4127e0), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no
// DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the callees'
// calls in order, only declared bytes written, every branch mark reached; some of the states also with the tables at
// another place (test_moved_tables.h). A fake that makes a figure fills its record with numbers that are not 0, so that
// every field the functions write shows; in the random states it now and then makes another figure the present one and
// changes the building's owner, as the functions read both again after each call. This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/figure/missiles_and_trains.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitCreate = 0x4d9fd0, kLitCross = 0x4d9980, kLitWay = 0x58d050, kLitShooterWay = 0x58d1f0;
constexpr u32 kLitScience = 0x4200f0, kLitEffect = 0x4104d0;
constexpr u32 kLitPresent = 0xef57ec, kLitFlag = 0x777286;
constexpr u32 kLitHead = 0xdbb840, kLitRingCount = 0xdbb848, kLitRing = 0xdbb84c;
constexpr u32 kPeople = 150; // the figures 0 .. 150 are the cases' own, the ring's have higher numbers

enum Fn { kLaunch, kTrain, kEffect };
using Args = std::array<int, 6>;

// What the fakes answer and touch; the same for ours and for the model. g_salt is 0 in the hand-written cases.
int g_science = 0;
u32 g_home = 0;

constexpr int I(u32 v)
{
    return static_cast<int>(v);
}
constexpr u32 U(int v)
{
    return static_cast<u32>(v);
}

// A figure as the fakes make it: the ring's next number, or 0.
int Take(int x, int y)
{
    const s32 count = Rd<s32>(kLitRingCount), head = Rd<s32>(kLitHead);
    if (count == 0) {
        return 0;
    }
    const s32 number = Rd<s32>(kLitRing + U(head) * 4);
    Wr<s32>(kLitHead, head + 1 >= 1999 ? 0 : head + 1);
    Wr<s32>(kLitRingCount, count - 1);
    if (g_salt != 0 && Hash(U(number), 0x2001) % 5 == 0) {
        Wr<u32>(kLitPresent, Hash(U(number), 0x2002) % (kPeople + 1));
    }
    if (g_salt != 0 && Hash(U(number), 0x2003) % 3 == 0) {
        BuildingNow<u8>(g_home, 1) = static_cast<u8>(Hash(U(number), 0x2004));
    }
    if (number <= 0) {
        return 0;
    }
    const u32 n = U(number);
    for (u32 i = 0; i < kLitFigureSize; ++i) {
        FigureNow<u8>(n, i) = static_cast<u8>(Hash(n, i) | 1u);
    }
    FigureNow<u16>(n, 0x14) = static_cast<u16>(x);
    FigureNow<u16>(n, 0x16) = static_cast<u16>(y);
    if (g_salt == 0) {
        FigureNow<u16>(n, 0x4a) = 155;
        FigureNow<u16>(n, 0x4c) = 305;
    }
    return number;
}

int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, U(owner | (kind << 8) | (direction << 16) | (onMap << 24)), U(x), U(y));
    return Take(x, y);
}
// The address of the record, where it is now.
int __cdecl FakeEffect(int kind, int x, int y, int a, int b, int c, int d, int e, int f, int g)
{
    Record(kLitEffect, 1, U(kind), U(x), U(y), U(a));
    Record(kLitEffect, 2, U(b), U(c), U(d), U(e));
    Record(kLitEffect, 3, U(f), U(g));
    const int n = Take(x, y);
    return n == 0 ? 0 : I(core::site::Map(kLitFigures) + U(n) * kLitFigureSize);
}
int __cdecl FakeCross(int figure, int x1, int y1, int x2, int y2, int flag)
{
    Record(kLitCross, 1, U(figure), U(x1), U(y1), U(x2));
    Record(kLitCross, 2, U(y2), U(flag));
    const u32 n = U(figure);
    FigureNow<u8>(n, 0x11) = 0xee;
    if (g_salt != 0) { // what the callers read afterwards
        for (const u32 field : {0x14u, 0x16u, 0x24u, 0x26u}) {
            FigureNow<u16>(n, field) = static_cast<u16>(Hash(n, 0x3000 + field));
        }
        if (Hash(n, 0x3001) % 4 == 0) {
            Wr<u32>(kLitPresent, Hash(n, 0x3002) % (kPeople + 1));
        }
    }
    return I(Hash(n, 0x3003));
}
template <u32 kWho> int __cdecl FakeWay(int x1, int y1, int x2, int y2)
{
    Record(kWho, 0, U(x1), U(y1), U(x2), U(y2));
    return g_salt == 0 ? 5 : I(Hash(U(x1) + U(y1) * 7, U(x2) + U(y2) * 5));
}
int __cdecl FakeScience(int number)
{
    Record(kLitScience, 0, U(number));
    return I(AlIn(Hash(U(number), 0x4001), U(g_science)));
}

// --- the models, from what the disassembly means

int ModelLaunch(const Args &a)
{
    const u32 shooter = U(a[0]);
    const int made = FakeCreate(1, a[5], a[1], a[2], 0, 1);
    if (made == 0) {
        return 0;
    }
    const u32 m = U(made);
    const int fineX = Rd<s16>(Figure(m, 0x4a)), fineY = Rd<s16>(Figure(m, 0x4c));
    Wr<u8>(Figure(m, 0x1c), 10);
    Wr<u16>(Figure(m, 0x5a), static_cast<u16>(shooter));
    Wr<u16>(Figure(m, 0x24), static_cast<u16>(a[3]));
    Wr<u16>(Figure(m, 0x26), static_cast<u16>(a[4]));
    FakeCross(made, fineX, fineY, a[3] * 15, a[4] * 15, 1);
    Wr<u8>(Figure(m, 0x11), static_cast<u8>(FakeWay<kLitWay>(a[1], a[2], a[3], a[4]) * 2));
    Wr<u8>(Figure(m, 0x78), static_cast<u8>(Rd<u8>(Figure(shooter, 0x78)) + 18));
    const u32 present = Rd<u32>(kLitPresent);
    const int kind = Rd<u8>(Figure(present, 0x0a));
    if ((kind == 39 || kind == 46 || kind == 67) && Rd<u8>(kLitFlag) != 0) {
        Wr<u8>(Figure(present, 0x92), 0);
    }
    return made;
}

int ModelTrainFailed()
{
    const u32 present = Rd<u32>(kLitPresent);
    Wr<u8>(Figure(present, 0x0e), 2);
    return I(present);
}
void ModelCart(u32 n, u8 state, u32 before)
{
    Wr<u8>(Figure(n, 0x38), state);
    Wr<u16>(Figure(n, 0x68), static_cast<u16>(before));
    for (const u32 field : {0x5au, 0x36u, 0x44u}) {
        Wr<u16>(Figure(n, field), 0);
    }
}
int ModelTrain(int state)
{
    const u32 carrier = Rd<u32>(kLitPresent);
    const int hundreds = Rd<s16>(Figure(carrier, 0x74)) / 100;
    const u32 home = U(Rd<s16>(Figure(carrier, 0x5a)));
    int carts = std::max(hundreds, 1);
    if (hundreds >= 4) {
        carts = Rd<u8>(Figure(carrier, 0x0b)) == 11 ? 1 : 4;
    }
    const auto make = [home](u32 at) {
        return FakeCreate(Rd<u8>(Building(home, 1)), 28, Rd<s16>(Figure(at, 0x14)), Rd<s16>(Figure(at, 0x16)), 0, 1);
    };
    const int first = make(carrier);
    if (first == 0) {
        return ModelTrainFailed();
    }
    if (static_cast<u8>(FakeScience(0)) != 0) {
        carts = 1;
    }
    u32 before = carrier;
    for (; carts > 0; --carts) {
        const int next = make(Rd<u32>(kLitPresent));
        if (next == 0) {
            return ModelTrainFailed();
        }
        ModelCart(U(next), 6, before);
        before = U(next);
    }
    const u32 last = Rd<u32>(kLitPresent);
    ModelCart(U(first), 7, before);
    Wr<u8>(Figure(U(first), 0x0b), Rd<u8>(Figure(last, 0x7a)));
    Wr<u16>(Figure(last, 0x36), 30);
    Wr<u8>(Figure(last, 0x38), static_cast<u8>(state));
    return I(AlIn(U(first) * 388, U(state)));
}

int ModelEffect(u32 figure, u32 building)
{
    const u32 r = U(FakeEffect(11, Rd<s16>(Figure(figure, 0x14)), Rd<s16>(Figure(figure, 0x16)), 0, 0, 0, 0, 0, 0, 0));
    if (r == 0) {
        return 0;
    }
    const int x = Rd<s16>(Building(building, 6)), y = Rd<s16>(Building(building, 8));
    Wr<s16>(r + 0x24, static_cast<s16>(x));
    Wr<s16>(r + 0x26, static_cast<s16>(y));
    Wr<u8>(r + 0x59, 2);
    FakeCross(I((r - kLitFigures) / 388), Rd<s16>(r + 0x4a), Rd<s16>(r + 0x4c), x * 15, y * 15, 1);
    const int way =
        FakeWay<kLitShooterWay>(Rd<s16>(r + 0x14), Rd<s16>(r + 0x16), Rd<s16>(r + 0x24), Rd<s16>(r + 0x26));
    Wr<u8>(r + 0x11, static_cast<u8>(way));
    Wr<u16>(r + 0x178, static_cast<u16>(building));
    return I(r);
}

// --- the cases

void Case(Fn fn, const Args &a, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [&] {
        if (fn == kLaunch) {
            return zr::FigureLaunchMissile(a[0], a[1], a[2], a[3], a[4], a[5]);
        }
        if (fn == kTrain) {
            return zr::CartTrainCreate(a[0]);
        }
        const int r = zr::EffectShootAtBuilding(a[0], a[1]); // an address: counted from the game's own place
        return r == 0 ? 0 : I(U(r) - (core::site::Map(kLitFigures) - kLitFigures));
    };
    const auto model = [&](u32) {
        return fn == kLaunch ? ModelLaunch(a) : fn == kTrain ? ModelTrain(a[0]) : ModelEffect(U(a[0]), U(a[1]));
    };
    std::vector<ri::Region> more; // the records a larger table has past the declared ones
    if (g_figures > 2000) {
        more.push_back({Figure(2000, 0), (g_figures - 2000) * kLitFigureSize});
    }
    if (g_salt != 0) { // what the fakes change, which the original's callees do not
        more.push_back({kLitPresent, 4});
        more.push_back({Building(g_home, 1), 1});
    }
    const std::function<int()> elsewhere = [&ours] { return WithMovedTables(ours); };
    Compare(fn, moved ? elsewhere : ours, model, what, want, more);
}

void Ring(const std::vector<int> &numbers, int head = 1997) // its places run over the end
{
    Wr<s32>(kLitHead, head);
    Wr<s32>(kLitRingCount, I(static_cast<u32>(numbers.size())));
    for (std::size_t k = 0; k < numbers.size(); ++k) {
        Wr<s32>(kLitRing + ((U(head) + static_cast<u32>(k)) % 1999) * 4, numbers[k]);
    }
}
// Enough numbers, or too few, or one that is none.
void AnyRing(int most)
{
    std::vector<int> numbers;
    for (int k = 0; k < most; ++k) {
        numbers.push_back(200 + k * 10 + Rnd(0, 9));
    }
    if (OneIn(3)) {
        const std::size_t at = static_cast<std::size_t>(Rnd(0, most - 1));
        if (OneIn(2)) {
            numbers.resize(at);
        }
        else {
            numbers[at] = -Rnd(0, 2);
        }
    }
    Ring(numbers, OneIn(2) ? Rnd(1990, 1998) : Rnd(0, 1998));
}

int AnyKind()
{
    return Pick({0x27, 0x2e, 0x43, 0x26, 0x28, 0x2d, 0x2f, 0x42, 0x44, 0});
}

// Every figure that may be the present one gets the fields the functions read.
void People()
{
    for (u32 n = 0; n <= kPeople; ++n) {
        Fill(Figure(n, 0), kLitFigureSize);
        Wr<u8>(Figure(n, 0x0a), static_cast<u8>(AnyKind()));
        Wr<s16>(Figure(n, 0x14), static_cast<s16>(Rnd(-2, 230)));
        Wr<s16>(Figure(n, 0x16), static_cast<s16>(Rnd(-2, 230)));
        Wr<s16>(Figure(n, 0x5a), static_cast<s16>(Rnd(0, 250)));
    }
}

void RandomCases()
{
    for (u32 b = 0; b <= 250; ++b) {
        Fill(Building(b, 0), kLitBuildingSize);
    }
    for (int e = 0; e < 1200; ++e) {
        g_salt = static_cast<u32>(g_rng()) | 1u;
        if (e % 20 == 0) {
            People();
        }
        const bool moved = e % 40 == 0;
        g_home = U(Rnd(0, 250));

        const int shooter = Rnd(0, I(kPeople)), present = OneIn(3) ? Rnd(0, I(kPeople)) : shooter;
        Wr<s32>(kLitPresent, present);
        Wr<u8>(Figure(U(present), 0x0a), static_cast<u8>(AnyKind()));
        Wr<u8>(Figure(U(present), 0x92), static_cast<u8>(Rnd(1, 255)));
        Wr<u8>(Figure(U(shooter), 0x78), static_cast<u8>(Rnd(0, 255)));
        Wr<u8>(kLitFlag, static_cast<u8>(Pick({0, 1, 0x80})));
        AnyRing(1);
        const int x = Rnd(0, 227), y = Rnd(0, 227);
        Case(kLaunch,
             {shooter, x, y, Pick({x, x + Rnd(-9, 9), Rnd(0, 227), -1, 70000}), Pick({y, y + Rnd(-9, 9), -70000}),
              Pick({0x2d, 0x34})},
             nullptr, nullptr, moved);

        const u32 carrier = U(Rnd(0, I(kPeople)));
        Wr<u32>(kLitPresent, carrier);
        Wr<s16>(Figure(carrier, 0x74), static_cast<s16>(Pick({0, -1, -100, -101, -32768, 99, 100, 199, 200, 299, 300,
                                                              399, 400, 499, 500, 32767, Rnd(0, 700)})));
        Wr<u8>(Figure(carrier, 0x0b), static_cast<u8>(Pick({0xb, 0xb, 0xa, 0xc, 0})));
        Wr<s16>(Figure(carrier, 0x5a), static_cast<s16>(g_home));
        g_science = OneIn(4) ? Pick({1, 0x80}) : 0;
        AnyRing(5);
        Case(kTrain, {Pick({6, 0x106, -1, 0, I(static_cast<u32>(g_rng()))})}, nullptr, nullptr, moved);

        Wr<u16>(Building(g_home, 6), static_cast<u16>(OneIn(8) ? Rnd(0, 65535) : Rnd(0, 227)));
        Wr<u16>(Building(g_home, 8), static_cast<u16>(OneIn(8) ? Rnd(0, 65535) : Rnd(0, 227)));
        AnyRing(1);
        Case(kEffect, {Rnd(0, I(kPeople)), I(g_home)}, nullptr, nullptr, moved);
    }
}

// The figure 3 as the present one at (10, 20), its home the building 5 of the owner 2.
void Three(u8 kind, s16 load, u8 good)
{
    Wr<u32>(kLitPresent, 3);
    Wr<u8>(Figure(3, 0x0a), kind);
    Wr<u8>(Figure(3, 0x0e), 1);
    Wr<u8>(Figure(3, 0x0b), good);
    Wr<s16>(Figure(3, 0x14), 10);
    Wr<s16>(Figure(3, 0x16), 20);
    Wr<s16>(Figure(3, 0x5a), 5);
    Wr<s16>(Figure(3, 0x74), load);
    Wr<u8>(Figure(3, 0x78), 0xf0);
    Wr<u8>(Figure(3, 0x7a), 9);
    Wr<u8>(Figure(3, 0x92), 7);
    Wr<u8>(Building(5, 1), 2);
}

void LaunchHandCases()
{
    const Args shot = {3, 10, 20, 12, 18, 0x2d};
    Three(0x43, 0, 0);
    Wr<u8>(kLitFlag, 1);
    Ring({41});
    u32 want = 41;
    Case(kLaunch, shot, "the present figure shoots", &want);
    Check(Rd<u8>(Figure(41, 0x1c)) == 10 && Rd<u16>(Figure(41, 0x5a)) == 3 && Rd<u16>(Figure(41, 0x24)) == 12 &&
              Rd<u16>(Figure(41, 0x26)) == 18 && Rd<u8>(Figure(41, 0x11)) == 10 && Rd<u8>(Figure(41, 0x78)) == 2 &&
              Rd<u8>(Figure(3, 0x92)) == 0,
          "missile_launch: the missile's fields (0xf0 and 0x12 are 2 in a byte), the figure's +0x92 is 0");
    Check(g_made.size() == 4 && g_made[0] == Made{0x4d9fd0, 0x01002d01, {10, 20, 0, 0}} &&
              g_made[1] == Made{0x4d9980, 1, {41, 155, 305, 180}} && g_made[2] == Made{0x4d9980, 2, {270, 1, 0, 0}} &&
              g_made[3] == Made{0x58d050, 0, {10, 20, 12, 18}},
          "missile_launch: the figure for the owner 1, its way in fifteenths of a tile, the direction in tiles");
    for (const int kind : {0x27, 0x2e, 0x26, 0x44}) { // the other two kinds, and two that are none
        Three(static_cast<u8>(kind), 0, 0);
        Ring({41});
        Case(kLaunch, shot, "another kind", &want);
        Check(Rd<u8>(Figure(3, 0x92)) == (kind == 0x27 || kind == 0x2e ? 0 : 7), "missile_launch: +0x92 by the kind");
    }
    Three(0x43, 0, 0);
    Wr<u8>(kLitFlag, 0);
    Ring({41});
    Case(kLaunch, shot, "the byte 0x777286 is 0", &want);
    Check(Rd<u8>(Figure(3, 0x92)) == 7, "missile_launch: +0x92 stays");
    Ring({});
    want = 0;
    Case(kLaunch, shot, "no figure left", &want);
}

void TrainHandCases()
{
    g_science = 0;
    Three(4, 300, 7);
    Ring({40, 41, 42, 43});
    u32 want = 0x3c06; // 40 * 0x184 = 0x3ca0, the state in al
    Case(kTrain, {0x106}, "a load of 300", &want);
    Check(Rd<u16>(Figure(41, 0x68)) == 3 && Rd<u16>(Figure(42, 0x68)) == 41 && Rd<u16>(Figure(43, 0x68)) == 42 &&
              Rd<u16>(Figure(40, 0x68)) == 43,
          "cart_train: 41 follows the carrier, 42 follows 41, 43 follows 42, and 40, made first, comes last");
    Check(Rd<u8>(Figure(40, 0x38)) == 7 && Rd<u8>(Figure(41, 0x38)) == 6 && Rd<u8>(Figure(43, 0x38)) == 6 &&
              Rd<u8>(Figure(40, 0x0b)) == 9 && Rd<u16>(Figure(40, 0x5a)) == 0 && Rd<u16>(Figure(43, 0x5a)) == 0,
          "cart_train: the carts' states, the last one's +0xb from the carrier's +0x7a");
    Check(Rd<u16>(Figure(3, 0x36)) == 30 && Rd<u8>(Figure(3, 0x38)) == 6, "cart_train: the carrier waits 30");
    Check(g_made.size() == 5 && g_made[0] == Made{0x4d9fd0, 0x01001c02, {10, 20, 0, 0}} && g_made[1].who == kLitScience,
          "cart_train: one figure, the science 0, then the others");
    struct Load {
        s16 load;
        u8 good;
        int science;
        std::size_t figures;
    };
    for (const Load &l : {Load{-32768, 7, 0, 2}, Load{0, 7, 0, 2}, Load{199, 7, 0, 2}, Load{200, 7, 0, 3},
                          Load{399, 7, 0, 4}, Load{400, 7, 0, 5}, Load{400, 11, 0, 2}, Load{399, 11, 0, 4},
                          Load{900, 7, 0, 5}, Load{900, 11, 0, 2}, Load{900, 7, 1, 2}}) {
        Three(4, l.load, l.good);
        g_science = l.science;
        Ring({40, 41, 42, 43, 44, 45});
        Case(kTrain, {6}, "how many carts", &want);
        Check(g_made.size() == l.figures + 1, "cart_train: as many figures as the load asks for");
    }
    g_science = 0;
    Three(4, 300, 7);
    Ring({40, 41});
    want = 3;
    Case(kTrain, {6}, "no number left for the third", &want);
    Check(Rd<u8>(Figure(3, 0x0e)) == 2 && Rd<u16>(Figure(41, 0x68)) == 3 && Rd<u8>(Figure(41, 0x38)) == 6,
          "cart_train: the carrier goes, the carts made stay");
    Three(4, 300, 7);
    Ring({0, 41});
    Case(kTrain, {6}, "not even the first", &want);
    Check(g_made.size() == 1 && Rd<u8>(Figure(3, 0x0e)) == 2, "cart_train: nothing else is asked");
}

void EffectHandCases()
{
    Three(4, 0, 0);
    Wr<s16>(Building(5, 6), 12);
    Wr<s16>(Building(5, 8), 18);
    Ring({41});
    u32 want = 0xdbd788 + 41 * 0x184;
    Case(kEffect, {3, 5}, "at the building 5", &want);
    Check(Rd<u16>(Figure(41, 0x24)) == 12 && Rd<u16>(Figure(41, 0x26)) == 18 && Rd<u8>(Figure(41, 0x59)) == 2 &&
              Rd<u8>(Figure(41, 0x11)) == 5 && Rd<u16>(Figure(41, 0x178)) == 5,
          "effect_at_building: the effect's fields");
    Check(g_made.size() == 6 && g_made[0] == Made{0x4104d0, 1, {11, 10, 20, 0}} &&
              g_made[3] == Made{0x4d9980, 1, {41, 155, 305, 180}} && g_made[4] == Made{0x4d9980, 2, {270, 1, 0, 0}} &&
              g_made[5] == Made{0x58d1f0, 0, {10, 20, 12, 18}},
          "effect_at_building: the effect 0xb, then its number again from the record's address");
    Ring({});
    want = 0;
    Case(kEffect, {3, 5}, "no effect", &want);
}

// Figures the game has no room for, in tables moved and grown.
void LargerHandCases()
{
    g_figures = 2100;
    Three(0x43, 200, 7);
    g_science = 0;
    Wr<u8>(kLitFlag, 1);
    Ring({2050});
    u32 want = 2050;
    Case(kLaunch, {3, 10, 20, 12, 18, 0x34}, "the figure 2050 of a larger table", &want, true);
    Check(Rd<u16>(Figure(2050, 0x5a)) == 3, "missile_launch: it is the missile");
    Ring({2051, 2052, 2053});
    want = ((2051 * 0x184) & 0xffffff00u) | 6u;
    Case(kTrain, {6}, "the figures 2051 .. 2053 of a larger table", &want, true);
    Check(Rd<u16>(Figure(2051, 0x68)) == 2053, "cart_train: the first follows the last");
    Ring({2054});
    want = 0xdbd788 + 2054 * 0x184;
    Case(kEffect, {3, 5}, "the figure 2054 of a larger table", &want, true);
    Check(Rd<u16>(Figure(2054, 0x178)) == 5, "effect_at_building: it is the effect");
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
    std::vector<ri::Region> effect = create;
    effect.push_back({0x666808, 8});
    g_functions = {
        {&zr::kFigureLaunchMissile,
         "missile_launch",
         0x4d9d70,
         {0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08},
         C,
         6,
         10,
         create,
         {{W, kLitCreate}, {W, kLitCross}, {O, kLitWay}}},
        {&zr::kCartTrainCreate,
         "cart_train",
         0x4adf30,
         {0xa1, 0xec, 0x57, 0xef, 0x00, 0x83, 0xec, 0x08},
         C,
         1,
         18,
         create,
         {{W, kLitCreate}, {W, kLitScience}}},
        {&zr::kEffectShootAtBuilding,
         "effect_at_building",
         0x4127e0,
         {0x8b, 0x44, 0x24, 0x04, 0x53, 0x8b, 0x5c, 0x24},
         C,
         2,
         2,
         effect,
         {{W, kLitEffect}, {W, kLitCross}, {O, kLitShooterWay}}},
    };
    Begin(g_functions.size());
    // The buildings and figures of the random cases have numbers below 260.
    g_parts = {{0x777000, 0x778000}, {0x92e000, 0x941000}, {0xdbb000, 0xddb000}, {0xef5000, 0xef6000}};
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitEffect, reinterpret_cast<const void *>(&FakeEffect));
    WriteJump(kLitCross, reinterpret_cast<const void *>(&FakeCross));
    WriteJump(kLitWay, reinterpret_cast<const void *>(&FakeWay<kLitWay>));
    WriteJump(kLitShooterWay, reinterpret_cast<const void *>(&FakeWay<kLitShooterWay>));
    WriteJump(kLitScience, reinterpret_cast<const void *>(&FakeScience));
    CheckRegistrations();
    LaunchHandCases();
    TrainHandCases();
    EffectHandCases();
    LargerHandCases();
    RandomCases();
    Check(g_movedRuns > 80, "some of the calls with the tables at another place");
    return Finish();
}
