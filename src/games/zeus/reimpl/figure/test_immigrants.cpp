// Offline test of games/zeus/reimpl/figure/immigrants (0x412dc0, 0x486c50, 0x486860), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the callees'
// calls in order (with the random numbers' state then), only declared bytes written, every branch mark reached; some of
// the states also with the tables at another place (test_moved_tables.h). A fake that makes a figure fills its record
// with numbers that are not 0, so that every field the functions write shows; the fakes now and then change what the
// functions read again after the call (the entry point, the list's cursor and its count of houses). This checks our
// code against our reading of the original; that it is the same as the original is shown by the comparison with the
// exe's own code and in the game.
#include "games/zeus/reimpl/figure/immigrants.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitCart = 0x412dc0, kLitFamily = 0x486c50, kLitCreate = 0x4d9fd0, kLitEffect = 0x4104d0;
constexpr u32 kLitValue = 0x433d80;
constexpr u32 kLitEntryX = 0x902cb4, kLitEntryY = 0x902cb6, kLitTerrain = 0xcce128;
constexpr u32 kLitCount = 0x91ec7c, kLitCursor = 0x91ec80;
constexpr u32 kLitSent = 0xfe9178, kLitNotSent = 0xfe9180, kLitSentTotal = 0xfe9194;
constexpr u32 kLitElite = 0x78b548; // what the fake level table answers
constexpr u32 kLitHead = 0xdbb840, kLitRingCount = 0xdbb848, kLitRing = 0xdbb84c;
constexpr u32 kLitPlace = 0xf13624, kLitList = 0xf13628, kLitA = 0xf137e4, kLitB = 0xf137e0;
constexpr u32 kLit15 = 0xf137d0, kLit7 = 0xf137d4, kLit3 = 0xf137d8;
constexpr u32 kLitSecond15 = 0xf137c4, kLitSecond7 = 0xf137c8, kLitSecond3 = 0xf137cc;

enum Fn { kCart, kFamily, kSend };

constexpr int kListPlaces = 12; // the places of the list the random cases fill; the fakes never count more

// What the fakes write that the functions do not.
const std::vector<ri::Region> kFakeWrites = {{kLitEntryX, 4}, {kLitCount, 4}};

// The random numbers' state in one value, for the record of a call.
u32 Numbers()
{
    return Rd<u32>(kLit15) ^ (Rd<u32>(kLitPlace) << 16) ^ (Rd<u32>(kLitB) << 1);
}

// A figure as the fakes make it: the ring's next number, or 0; its record and (but in the hand-written cases, g_salt 0)
// the random numbers changed.
int Take(int x, int y)
{
    const s32 count = Rd<s32>(kLitRingCount), head = Rd<s32>(kLitHead);
    if (count == 0) {
        return 0;
    }
    const s32 number = Rd<s32>(kLitRing + static_cast<u32>(head) * 4);
    Wr<s32>(kLitHead, head + 1 >= 1999 ? 0 : head + 1);
    Wr<s32>(kLitRingCount, count - 1);
    if (number <= 0) {
        return 0;
    }
    const u32 n = static_cast<u32>(number);
    for (u32 i = 0; i < kLitFigureSize; ++i) {
        FigureNow<u8>(n, i) = static_cast<u8>(Hash(n, i) | 1u);
    }
    FigureNow<u32>(n, 0x20) = static_cast<u32>(y * 228 + x);
    if (g_salt != 0) {
        Wr<u32>(kLitA, Hash(n, 0x1001) & 0x7fffffffu);
        Wr<u32>(kLitB, Hash(n, 0x1002) & 0x7fffffffu);
        Wr<u32>(kLit7, Hash(n, 0x1003) & 0x7fu);
    }
    return number;
}
int Address(int number) // of a record, where it is now
{
    return number == 0 ? 0
                       : static_cast<int>(core::site::Map(kLitFigures) + static_cast<u32>(number) * kLitFigureSize);
}

int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, static_cast<u32>(owner | (kind << 8) | (direction << 16) | (onMap << 24)), static_cast<u32>(x),
           static_cast<u32>(y), Numbers());
    const u32 h = Hash(static_cast<u32>(x), static_cast<u32>(y));
    if (g_salt != 0 && h % 3 == 0) { // people come in elsewhere from now on
        Wr<s16>(kLitEntryX, static_cast<s16>((h >> 4) % 160));
        Wr<s16>(kLitEntryY, static_cast<s16>((h >> 12) % 160));
    }
    return Take(x, y);
}
int __cdecl FakeEffect(int kind, int x, int y, int a, int b, int c, int d, int e, int f, int g)
{
    Record(kLitEffect, 0, static_cast<u32>(kind), static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(a));
    Record(kLitEffect, static_cast<u32>(g), static_cast<u32>(b), static_cast<u32>(c | d), static_cast<u32>(e),
           static_cast<u32>(f));
    return Address(Take(1, 1));
}
int __cdecl FakeCart(int x, int y, int flag, int value)
{
    Record(kLitCart, Numbers(), static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(flag),
           static_cast<u32>(value));
    return Address(Take(1, 1));
}
int __cdecl FakeValue(int level, int column)
{
    Record(kLitValue, 0, static_cast<u32>(level), static_cast<u32>(column));
    return Rd<s32>(kLitElite);
}
int __cdecl FakeFamily(int house, int people)
{
    Record(kLitFamily, 0, static_cast<u32>(house), static_cast<u32>(people), Rd<u32>(kLitCursor));
    const u32 h = Hash(static_cast<u32>(house), static_cast<u32>(people));
    if (g_salt == 0) {
        BuildingNow<u16>(static_cast<u32>(house), 0x2e) = 0x123;
    }
    else if (h % 4 != 0) { // else no family could be made
        BuildingNow<u16>(static_cast<u32>(house), 0x2e) = static_cast<u16>(1 + (h >> 8) % 90);
    }
    if (g_salt != 0 && (h >> 4) % 11 == 0) {
        Wr<u32>(kLitCursor, Rd<u32>(kLitCursor) + 1);
    }
    const s32 count = Rd<s32>(kLitCount);
    if (g_salt != 0 && (h >> 16) % 7 == 0 && count < kListPlaces) {
        Wr<s32>(kLitCount, count + 1);
    }
    else if (g_salt != 0 && (h >> 16) % 7 == 1) {
        Wr<s32>(kLitCount, count - 1);
    }
    return static_cast<int>(h);
}

// --- the models, from what the disassembly means

// A register after 31 rounds: the bits that come in are the places 31 .. 61 of a row whose places 0 .. 30 it is.
u32 Model31(u32 r)
{
    u8 row[31 + 32] = {};
    for (int i = 0; i < 32; ++i) {
        row[i] = static_cast<u8>((r >> i) & 1u);
    }
    for (int i = 0; i < 31; ++i) {
        row[i + 31] = static_cast<u8>(row[i + 31] | (row[i] ^ row[i + 4]));
    }
    u32 v = 0;
    for (int i = 0; i < 32; ++i) {
        v |= static_cast<u32>(row[i + 31]) << i;
    }
    return v;
}
void ModelTurn()
{
    const s32 place = Rd<s32>(kLitPlace);
    Wr<u32>(kLitList + static_cast<u32>(place) * 4, Rd<u32>(kLit7));
    Wr<s32>(kLitPlace, (place + 1) % 100);
    const u32 a = Model31(Rd<u32>(kLitA)), b = Model31(Rd<u32>(kLitB));
    Wr<u32>(kLitA, a);
    Wr<u32>(kLitB, b);
    Wr<u32>(kLit15, a % 0x8000u);
    Wr<u32>(kLit7, a % 0x80u);
    Wr<u32>(kLit3, a % 8u);
    Wr<u32>(kLitSecond15, b % 0x8000u);
    Wr<u32>(kLitSecond7, b % 0x80u);
    Wr<u32>(kLitSecond3, b % 8u);
}

int ModelCart(int x, int y, int flag, int value)
{
    const u32 cart = static_cast<u32>(FakeEffect(0x12, x, y, 8, 8, 0, 0, 0, 0, 0));
    if (cart != 0) {
        Wr<u16>(cart + 0x178, flag % 256 == 0 ? 1 : 0);
        Wr<u16>(cart + 0x17a, static_cast<u16>(value));
    }
    return static_cast<int>(cart);
}

int ModelFamily(int building, int people)
{
    const int x = Rd<s16>(kLitEntryX), y = Rd<s16>(kLitEntryY);
    const int family = FakeCreate(1, 1, x, y, 0, 1);
    if (family == 0) {
        return 0;
    }
    const u32 f = static_cast<u32>(family), b = static_cast<u32>(building);
    Wr<u16>(Building(b, 0x2e), static_cast<u16>(f));
    Wr<u8>(Figure(f, 0x38), 6);
    Wr<u8>(Figure(f, 0x64), static_cast<u8>(people));
    Wr<u16>(Figure(f, 0x5c), static_cast<u16>(building));
    Wr<u16>(Figure(f, 0x36), static_cast<u16>(Rd<u8>(Building(b, 0x4d)) % 128 + 10));
    Wr<u8>(Figure(f, 0x41), (Rd<u32>(kLitTerrain + Rd<u32>(Figure(f, 0x20)) * 4) & 0x40) != 0 ? 1 : 0);
    ModelTurn();
    ModelTurn();
    const u32 k = Rd<u32>(kLit15);
    const int nowX = Rd<s16>(kLitEntryX), nowY = Rd<s16>(kLitEntryY);
    const u32 cart =
        static_cast<u32>(FakeCart(nowX, nowY, static_cast<int>((k / 256) * 256 + k % 2), static_cast<int>(k % 2)));
    if (cart != 0) {
        Wr<u16>(cart + 0x68, static_cast<u16>(f));
    }
    return static_cast<int>(cart);
}

// The places of the list from the first on, as long as somebody is left; look gets a house and says how many it takes.
template <typename L> void ModelRound(s32 &left, L look)
{
    s32 i = 0;
    while (left > 0 && i < Rd<s32>(kLitCount)) {
        const u32 house = static_cast<u32>(static_cast<s32>(Rd<s16>(kLitHouses + static_cast<u32>(i) * 2)));
        Wr<s32>(kLitCursor, i + 1);
        const s32 takes = Rd<s16>(Building(house, 0x20)) > 0 ? look(house) : 0;
        if (takes > 0) {
            const s32 now = std::min(takes, left);
            FakeFamily(static_cast<int>(house), now);
            left -= now;
        }
        i = Rd<s32>(kLitCursor);
    }
}

int ModelSend(int people)
{
    s32 left = people;
    for (s32 i = 0; people > 0 && i < Rd<s32>(kLitCount); ++i) {
        const u32 house = static_cast<u32>(static_cast<s32>(Rd<s16>(kLitHouses + static_cast<u32>(i) * 2)));
        const s32 walker = Rd<s16>(Building(house, 0x2e));
        if (walker != 0 && Rd<u8>(Figure(static_cast<u32>(walker), 0x0e)) != 1) {
            Wr<u16>(Building(house, 0x2e), 0);
        }
    }
    const auto alone = [](u32 house) { return Rd<u16>(Building(house, 0x2e)) == 0; };
    ModelRound(left, [&](u32 house) {
        if (Rd<u16>(Building(house, 0x1c)) != 0 || Rd<u16>(Building(house, 0x1e)) == 0 || !alone(house)) {
            return 0;
        }
        const u16 type = Rd<u16>(Building(house, 0x10));
        if (type == 9 || type == 10) {
            const s32 has = static_cast<std::int8_t>(Rd<u8>(Building(house, 0x80)));
            return has >= FakeValue(9, 2) ? 4 : 0;
        }
        return 4;
    });
    ModelRound(left, [&](u32 house) { return Rd<s16>(Building(house, 0x1e)) > 7 && alone(house) ? 4 : 0; });
    Wr<s32>(kLitCursor, 0);
    ModelRound(left, [&](u32 house) { return alone(house) ? static_cast<int>(Rd<s16>(Building(house, 0x1e))) : 0; });
    const u32 sent = Rd<u32>(kLitSent) + static_cast<u32>(people) - static_cast<u32>(left);
    Wr<u32>(kLitSent, sent);
    Wr<u32>(kLitSentTotal, Rd<u32>(kLitSentTotal) + sent);
    if (left == people) { // 0 of 0 adds nothing
        Wr<u32>(kLitNotSent, Rd<u32>(kLitNotSent) + static_cast<u32>(left));
    }
    return static_cast<int>(sent);
}

// --- the states

void Case(Fn fn, const std::array<int, 4> &a, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [fn, a] {
        return fn == kCart     ? zr::ImmigrantCartCreate(a[0], a[1], a[2], a[3])
               : fn == kFamily ? zr::ImmigrantFamilyCreate(a[0], a[1])
                               : zr::HousesSendImmigrants(a[0]);
    };
    // The address of a record that has moved, as the model has it.
    const std::function<int()> back = [fn, &ours] {
        const int answer = ours();
        return answer == 0 || fn == kSend
                   ? answer
                   : static_cast<int>(static_cast<u32>(answer) - (core::site::Map(kLitFigures) - kLitFigures));
    };
    Compare(fn, moved ? [&back] { return WithMovedTables(back); } : ours,
            [fn, a](u32) {
                return fn == kCart     ? ModelCart(a[0], a[1], a[2], a[3])
                       : fn == kFamily ? ModelFamily(a[0], a[1])
                                       : ModelSend(a[0]);
            },
            what, want, kFakeWrites);
}

void Turns(int place, u32 a, u32 b)
{
    for (u32 at = kLitPlace; at <= kLitA; at += 4) {
        Wr<u32>(at, static_cast<u32>(g_rng()));
    }
    Wr<s32>(kLitPlace, place);
    Wr<u32>(kLitA, a);
    Wr<u32>(kLitB, b);
}

void Ring(std::initializer_list<int> numbers)
{
    const int head = OneIn(3) ? 1998 : Rnd(0, 1998);
    int at = head;
    for (const int n : numbers) {
        Wr<s32>(kLitRing + static_cast<u32>(at) * 4, n);
        at = at + 1 >= 1999 ? 0 : at + 1;
    }
    Wr<s32>(kLitHead, head);
    Wr<s32>(kLitRingCount, static_cast<s32>(numbers.size()));
}
void AnyRing()
{
    const int a = Rnd(100, 190), b = Rnd(191, 299);
    switch (Rnd(0, 7)) {
    case 0: Ring({}); break;
    case 1: Ring({a}); break;
    case 2: Ring({0, a}); break;
    case 3: Ring({a, -2}); break;
    default: Ring({a, b}); break;
    }
}

void RandomCases()
{
    for (int e = 0; e < 1200; ++e) {
        g_salt = static_cast<u32>(g_rng()) | 1u;
        Turns(OneIn(2) ? Rnd(96, 99) : Rnd(0, 99), static_cast<u32>(g_rng()) & 0x7fffffffu,
              static_cast<u32>(g_rng()) & 0x7fffffffu);
        Wr<s16>(kLitEntryX, static_cast<s16>(Rnd(0, 159)));
        Wr<s16>(kLitEntryY, static_cast<s16>(Rnd(0, 159)));
        AnyRing();
        const bool moved = e % 30 == 0;
        Case(kCart,
             {Rnd(-1, 200), Rnd(-1, 200), Pick({0, 1, 0x7f00, 0x7f01, 0x100, static_cast<int>(g_rng())}),
              Pick({0, 1, 0x10001, -1})},
             nullptr, nullptr, moved);
        AnyRing();
        const int building = Rnd(0, 250);
        Wr<u8>(Building(static_cast<u32>(building), 0x4d), static_cast<u8>(Rnd(0, 255)));
        Case(kFamily, {building, Pick({1, 4, 7, 256, -1, Rnd(0, 255)}), 0, 0}, nullptr, nullptr, moved);
    }
    for (int e = 0; e < 2000; ++e) {
        g_salt = static_cast<u32>(g_rng()) | 1u;
        const int count = OneIn(12) ? Pick({0, -1}) : Rnd(1, 9), least = Rnd(-3, 12);
        Wr<s32>(kLitCount, count);
        Wr<u32>(kLitCursor, static_cast<u32>(g_rng()));
        Wr<s32>(kLitElite, least);
        for (u32 n = 1; n < 100; ++n) {
            Wr<u8>(Figure(n, 0x0e), static_cast<u8>(Pick({1, 1, 0, 2})));
        }
        for (int k = 0; k < kListPlaces; ++k) { // those past the count too: it may grow
            const u32 b = static_cast<u32>(Rnd(1, 250));
            Wr<s16>(kLitHouses + static_cast<u32>(k) * 2, static_cast<s16>(b));
            Wr<s16>(Building(b, 0x10), static_cast<s16>(Pick({1, 8, 9, 9, 10, 10, 11})));
            Wr<s16>(Building(b, 0x1c), static_cast<s16>(Pick({0, 0, 0, 3, -1})));
            Wr<s16>(Building(b, 0x1e), static_cast<s16>(Pick({0, -2, 1, 3, 4, 5, 7, 8, 9, 40, 300})));
            Wr<s16>(Building(b, 0x20), static_cast<s16>(Pick({0, -1, 1, 1, 1, 2, 9})));
            Wr<s16>(Building(b, 0x2e), static_cast<s16>(OneIn(2) ? 0 : Rnd(1, 99)));
            Wr<u8>(Building(b, 0x80), static_cast<u8>(least + Rnd(-1, 1)));
        }
        for (const u32 at : {kLitSent, kLitNotSent, kLitSentTotal}) {
            Wr<u32>(at, static_cast<u32>(g_rng()));
        }
        Case(kSend, {Pick({0, -1, 1, 4, 5, 8, 9, 12, Rnd(1, 40), 1000}), 0, 0, 0}, nullptr, nullptr, e % 40 == 0);
    }
}

void PutHouse(int place, u32 b, s16 people, s16 room, s16 reached)
{
    Wr<s16>(kLitHouses + static_cast<u32>(place) * 2, static_cast<s16>(b));
    Wr<s16>(Building(b, 0x10), 1);
    Wr<s16>(Building(b, 0x1c), people);
    Wr<s16>(Building(b, 0x1e), room);
    Wr<s16>(Building(b, 0x20), reached);
    Wr<s16>(Building(b, 0x2e), 0);
}

void HandCases()
{
    g_salt = 0;
    Ring({41});
    u32 want = 0xdbd788 + 41 * 0x184;
    Case(kCart, {5, 6, 0x7f00, 0x12345}, "a flag whose low byte is 0", &want);
    Check(Rd<u16>(Figure(41, 0x178)) == 1 && Rd<u16>(Figure(41, 0x17a)) == 0x2345,
          "immigrant_cart: +0x178 is 1, +0x17a the value's low word");
    Check(g_made.size() == 2 && g_made[0].args == std::array<u32, 4>{0x12, 5, 6, 8} &&
              g_made[1].args == std::array<u32, 4>{8, 0, 0, 0} && g_made[1].self == 0,
          "immigrant_cart: the effect 0x12 at the square, 8, 8, then zeros");
    Ring({41});
    Case(kCart, {5, 6, 0x0080, 0}, "a flag that is not 0", &want);
    Check(Rd<u16>(Figure(41, 0x178)) == 0 && Rd<u16>(Figure(41, 0x17a)) == 0, "immigrant_cart: +0x178 is 0");
    Ring({});
    want = 0;
    Case(kCart, {5, 6, 0, 1}, "no cart", &want);

    // The two turns begin at the list's last place but one, so the second comes to its end. The number they end with is
    // 0x7a0b: odd, and the bits 1 .. 7 are taken out of the cart's third argument.
    Turns(98, 0x6f47bdb6, 0);
    Wr<u32>(kLit7, 0x55);
    Wr<s16>(kLitEntryX, 3);
    Wr<s16>(kLitEntryY, 2);
    Wr<u32>(kLitTerrain + 459 * 4, 0x40);
    Wr<u8>(Building(7, 0x4d), 0x85);
    Ring({40, 41});
    want = 0xdbd788 + 41 * 0x184;
    Case(kFamily, {7, 0x104, 0, 0}, "with its cart", &want);
    Check(Rd<u8>(Figure(40, 0x38)) == 6 && Rd<u16>(Figure(40, 0x5c)) == 7 && Rd<u16>(Figure(40, 0x36)) == 15 &&
              Rd<u8>(Figure(40, 0x64)) == 4 && Rd<u8>(Figure(40, 0x41)) == 1 && Rd<u16>(Building(7, 0x2e)) == 40 &&
              Rd<u16>(Figure(41, 0x68)) == 40,
          "immigrant_family: the fields of the family, the house and the cart");
    Check(g_made.size() == 2 && g_made[0].self == 0x01000101 && g_made[0].args[0] == 3 && g_made[0].args[1] == 2 &&
              g_made[1].args == std::array<u32, 4>{3, 2, 0x7a01, 1},
          "immigrant_family: a figure of the kind 1 on the map, then the cart with 0x7a01 and 1");
    Check(Rd<u32>(kLitPlace) == 0 && Rd<u32>(kLitList + 98 * 4) == 0x55 && Rd<u32>(kLit15) == 0x7a0b,
          "immigrant_family: two turns, the place at the start again");
    Turns(97, 1, 1);
    Ring({40, 0});
    want = 0;
    Case(kFamily, {7, 4, 0, 0}, "no number left for the cart", &want);
    Check(Rd<u16>(Building(7, 0x2e)) == 40 && Rd<u32>(kLitPlace) == 99, "immigrant_family: the family stays");
    Ring({0, 41});
    Case(kFamily, {7, 4, 0, 0}, "no family", &want);
    Check(Rd<u32>(kLitPlace) == 99 && g_made.size() == 1, "immigrant_family: no turn, no cart");

    // Twenty people: an empty house takes 4, one with room for eight 4, and the last round gives 6 to a house with room
    // for 6 (not 4) and 3 to one with room for 3. Three are left.
    Wr<s32>(kLitCount, 5);
    PutHouse(0, 5, 0, 8, 1);
    PutHouse(1, 6, 3, 8, 1);
    PutHouse(2, 9, 0, 8, 0); // nobody can reach it
    PutHouse(3, 7, 2, 6, 1);
    PutHouse(4, 8, 1, 3, 1);
    Wr<u32>(kLitSent, 100);
    Wr<u32>(kLitNotSent, 7);
    Wr<u32>(kLitSentTotal, 1000);
    want = 117;
    Case(kSend, {20, 0, 0, 0}, "the three rounds", &want);
    Check(g_made.size() == 4 && g_made[0].args == std::array<u32, 4>{5, 4, 1, 0} &&
              g_made[1].args == std::array<u32, 4>{6, 4, 2, 0} && g_made[2].args == std::array<u32, 4>{7, 6, 4, 0} &&
              g_made[3].args == std::array<u32, 4>{8, 3, 5, 0},
          "immigrants_send: 4 to the house 5, 4 to 6, 6 to 7, 3 to 8, the cursor at each");
    Check(Rd<u32>(kLitSent) == 117 && Rd<u32>(kLitSentTotal) == 1117 && Rd<u32>(kLitNotSent) == 7 &&
              Rd<u32>(kLitCursor) == 5,
          "immigrants_send: the whole of the first total goes into the second");
    Wr<s32>(kLitCount, 1);
    PutHouse(0, 9, 0, 8, 0);
    Wr<u16>(Building(9, 0x2e), 20);
    Wr<u8>(Figure(20, 0x0e), 2);
    Case(kSend, {9, 0, 0, 0}, "nobody can be sent", &want);
    Check(Rd<u32>(kLitNotSent) == 16 && Rd<u16>(Building(9, 0x2e)) == 0 && g_made.empty(),
          "immigrants_send: the nine are counted, the walker that is gone forgotten");
    Wr<s32>(kLitCount, 0);
    Wr<u32>(kLitCursor, 77);
    Case(kSend, {9, 0, 0, 0}, "no houses", &want);
    Check(Rd<u32>(kLitCursor) == 0, "immigrants_send: the cursor is 0 all the same");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const std::vector<ri::Region> cart = {{0xdbd788, 0x184, 0x184, 2000}, {0xdbb838, 0x14}, {0xdbb84c, 7996},
                                          {0xef57f0, 4},                  {0xef5800, 0x5bc}, {0xd0d878, 103968},
                                          {0x8f9858, 8808},               {0xfeb084, 4},     {0xfeb0c8, 4},
                                          {0xf13624, 0x1c4},              {0x666808, 8}};
    std::vector<ri::Region> family = cart;
    family.push_back({0x92e686, 2, 0x118, 4000});
    std::vector<ri::Region> send = family;
    for (const u32 at : {kLitCursor, kLitSent, kLitNotSent, kLitSentTotal}) {
        send.push_back({at, 4});
    }
    g_functions = {
        {&zr::kImmigrantCartCreate,
         "immigrant_cart",
         kLitCart,
         {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04},
         C,
         4,
         2,
         cart,
         {{W, kLitEffect}}},
        {&zr::kImmigrantFamilyCreate,
         "immigrant_family",
         kLitFamily,
         {0x0f, 0xbf, 0x05, 0xb6, 0x2c, 0x90, 0x00, 0x0f},
         C,
         2,
         16,
         family,
         {{W, kLitCreate}, {O, kLitCart}}},
        {&zr::kHousesSendImmigrants,
         "immigrants_send",
         0x486860,
         {0x8b, 0x0d, 0x7c, 0xec, 0x91, 0x00, 0x53, 0x55},
         C,
         1,
         64,
         send,
         {{W, kLitValue}, {O, kLitFamily}}},
    };
    Begin(g_functions.size());
    // The buildings and figures of the random cases have numbers below 300.
    g_parts = {{0x902000, 0x903000}, {0x91e000, 0x920000}, {0x92e000, 0x944000}, {0xdbb000, 0xddb000},
               {0xf13000, 0xf14000}, {0xfe9000, 0xfea000}};
    WriteJump(kLitCart, reinterpret_cast<const void *>(&FakeCart));
    WriteJump(kLitFamily, reinterpret_cast<const void *>(&FakeFamily));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitEffect, reinterpret_cast<const void *>(&FakeEffect));
    WriteJump(kLitValue, reinterpret_cast<const void *>(&FakeValue));
    for (u32 tile = 0; tile < 228 * 228; ++tile) {
        Wr<u32>(kLitTerrain + tile * 4, static_cast<u32>(g_rng()));
    }
    CheckRegistrations();
    HandCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
