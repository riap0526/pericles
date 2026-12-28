// Offline test of games/zeus/reimpl/city/houses_and_people (0x487160, 0x4871b0, 0x5bfde0), against what the disassembly
// of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the callees'
// calls in order (with the random numbers' state then), only declared bytes written, every branch mark reached; some of
// the states also with the tables at another place (test_moved_tables.h). A fake that makes a figure fills its record
// with numbers that are not 0, so that every field written shows; the fakes change what the functions read again after
// the call (a house's people and wealth, the list's cursor and count, the highest building, the rows' limits, the
// random numbers). This checks our code against our reading of the original; that it is the same as the original is
// shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/city/houses_and_people.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitHomeless = 0x487160, kLitCreate = 0x4d9fd0, kLitLeave = 0x567600, kLitWalker = 0x5bff90;
constexpr u32 kLitCount = 0x91ec7c, kLitCursor = 0x91ec80;
constexpr u32 kLitLeft = 0xfe9150;
constexpr u32 kLitRows = 0x65e898; // four times a limit and a kind
constexpr u32 kLitHead = 0xdbb840, kLitRingCount = 0xdbb848, kLitRing = 0xdbb84c;
constexpr u32 kLitPlace = 0xf13624, kLitList = 0xf13628, kLitA = 0xf137e4, kLitB = 0xf137e0;
constexpr u32 kLit15 = 0xf137d0, kLit7 = 0xf137d4, kLit3 = 0xf137d8;
constexpr u32 kLitSecond15 = 0xf137c4, kLitSecond7 = 0xf137c8, kLitSecond3 = 0xf137cc;
constexpr u32 kLitCity = 0x160a9c0; // what the game's one call has as this

enum Fn { kHomeless, kEvict, kWalkers };

constexpr int kListPlaces = 12; // the places of the list the random cases fill; the fake never counts more
constexpr int kMostHouses = 8;  // the buildings the random cases make; the fake never names a higher one

// What the fakes write that the functions do not: the count, the highest building, the rows, a building's +0xf4.
const std::vector<ri::Region> kFakeWrites = {
    {kLitCount, 4}, {kLitHighest, 4}, {kLitRows, 32}, {kLitBuildings + 0xf4, 4, kLitBuildingSize, 4000}};

// The random numbers' state in one value, for the record of a call.
u32 Numbers()
{
    return Rd<u32>(kLit15) ^ (Rd<u32>(kLitPlace) << 16) ^ (Rd<u32>(kLitB) << 1);
}

int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, static_cast<u32>(owner | (kind << 8) | (direction << 16) | (onMap << 24)), static_cast<u32>(x),
           static_cast<u32>(y));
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
    for (u32 i = 0; i < kLitFigureSize; ++i) {
        FigureNow<u8>(static_cast<u32>(number), i) = static_cast<u8>(Hash(static_cast<u32>(number), i) | 1u);
    }
    return number;
}
int __cdecl FakeLeave(int people)
{
    Record(kLitLeave, 0, static_cast<u32>(people));
    Wr<u32>(kLitLeft, Rd<u32>(kLitLeft) + static_cast<u32>(people));
    return static_cast<int>(Hash(static_cast<u32>(people), 3));
}
int __cdecl FakeHomeless(int x, int y, int people)
{
    const u32 cursor = Rd<u32>(kLitCursor);
    Record(kLitHomeless, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(people), cursor);
    const u32 h = Hash(static_cast<u32>(people), cursor);
    if (g_salt != 0 && h % 5 == 0) { // the house has other people afterwards
        const s32 house = static_cast<s16>(Now<u16>(kLitHouses, (cursor - 1) * 2));
        BuildingNow<u16>(static_cast<u32>(house), 0x1c) = static_cast<u16>(people + static_cast<int>((h >> 8) % 5) - 2);
    }
    if (g_salt != 0 && (h >> 4) % 11 == 0) {
        Wr<u32>(kLitCursor, cursor + 1);
    }
    const s32 count = Rd<s32>(kLitCount);
    if (g_salt != 0 && (h >> 12) % 7 == 0 && count < kListPlaces) {
        Wr<s32>(kLitCount, count + 1);
    }
    else if (g_salt != 0 && (h >> 12) % 7 == 1) {
        Wr<s32>(kLitCount, count - 1);
    }
    return static_cast<int>(h);
}
int __thiscall FakeWalker(void *self, int building, int kind)
{
    Record(kLitWalker, Where(self), static_cast<u32>(building), static_cast<u32>(kind), Numbers());
    const u32 h = Hash(static_cast<u32>(building), Numbers());
    if (g_salt != 0 && h % 2 == 0) { // somebody came out: the numbers turned
        Wr<u32>(kLitA, h & 0x7fffffffu);
        Wr<u32>(kLitB, Hash(h, 1) & 0x7fffffffu);
        Wr<u32>(kLit7, Hash(h, 2) & 0x7fu);
        Wr<u32>(kLitPlace, Hash(h, 3) % 100);
        BuildingNow<u16>(static_cast<u32>(building), 0x2a) = 7;
    }
    const s32 highest = Rd<s32>(kLitHighest) + ((h >> 6) % 2 == 0 ? 1 : -1);
    if (g_salt != 0 && (h >> 8) % 3 == 0 && highest <= kMostHouses) {
        Wr<s32>(kLitHighest, highest);
    }
    if (g_salt != 0 && (h >> 12) % 3 == 0) {
        constexpr s32 wealth[] = {69, 70, 80, 90, 100, 1000};
        BuildingNow<s32>(static_cast<u32>(building), 0xf4) = wealth[(h >> 14) % 6];
    }
    if (g_salt != 0 && (h >> 17) % 3 == 0) {
        Wr<s32>(kLitRows + ((h >> 20) % 4) * 8, static_cast<s32>(60 + (h >> 22) % 51));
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

int ModelHomeless(int x, int y, int people)
{
    const u32 f = static_cast<u32>(FakeCreate(1, 3, x, y, 0, 1));
    if (f == 0) {
        return 0;
    }
    Wr<u16>(Figure(f, 0x36), 0);
    Wr<u8>(Figure(f, 0x38), 6);
    Wr<u8>(Figure(f, 0x64), static_cast<u8>(people));
    return FakeLeave(people);
}

int ModelEvict()
{
    Wr<s32>(kLitCursor, 0);
    s32 i = 0;
    while (i < Rd<s32>(kLitCount)) {
        const u32 house = static_cast<u32>(static_cast<s32>(Rd<s16>(kLitHouses + static_cast<u32>(i) * 2)));
        Wr<s32>(kLitCursor, i + 1);
        const s32 room = Rd<s16>(Building(house, 0x1e));
        if (room < 0) {
            FakeHomeless(Rd<s16>(Building(house, 6)), Rd<s16>(Building(house, 8)), -room);
            const s32 stay = Rd<s16>(Building(house, 0x1c)) + room;
            Wr<s16>(Building(house, 0x1c), static_cast<s16>(std::max(stay, 0)));
        }
        i = Rd<s32>(kLitCursor);
    }
    return i;
}

int ModelWalkers()
{
    const s32 highest = Rd<s32>(kLitHighest);
    if (highest < 1) {
        return highest;
    }
    s32 i = 1;
    do { // the highest number is read again after each building
        const u32 b = static_cast<u32>(i);
        const s16 type = Rd<s16>(Building(b, 0x10));
        if (Rd<u8>(Building(b, 0)) != 1 || Rd<u8>(Building(b, 5)) == 0 || (type >= 9 && type <= 14) ||
            Rd<u16>(Building(b, 0x1c)) == 0) {
            continue;
        }
        for (const u32 row : {kLitRows + 24, kLitRows + 16, kLitRows + 8, kLitRows}) {
            if (Rd<s32>(Building(b, 0xf4)) >= Rd<s32>(row)) {
                ModelTurn();
                if (Rd<u32>(kLit15) % 200 == 127) {
                    FakeWalker(Self(kLitCity), i, Rd<s32>(row + 4));
                }
            }
        }
    } while (++i <= Rd<s32>(kLitHighest));
    return i;
}

// --- the states

void Case(Fn fn, const std::array<int, 3> &a, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [fn, a] {
        return fn == kHomeless ? zr::HomelessCreate(a[0], a[1], a[2])
               : fn == kEvict  ? zr::HousesEvictOvercrowded()
                               : zr::HousesSpawnRandomWalkers(Self(kLitCity));
    };
    Compare(fn, moved ? [&ours] { return WithMovedTables(ours); } : ours,
            [fn, a](u32) {
                return fn == kHomeless ? ModelHomeless(a[0], a[1], a[2]) : fn == kEvict ? ModelEvict() : ModelWalkers();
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

// The rows as the exe has them.
void Rows()
{
    const s32 rows[] = {70, 0x16, 80, 0x1b, 90, 0x17, 100, 0x1d};
    for (u32 k = 0; k < 8; ++k) {
        Wr<s32>(kLitRows + k * 4, rows[k]);
    }
}

void House(u32 b, s16 type, s16 people, s32 wealth)
{
    Wr<u8>(Building(b, 0), 1);
    Wr<u8>(Building(b, 5), 1);
    Wr<s16>(Building(b, 0x10), type);
    Wr<s16>(Building(b, 0x1c), people);
    Wr<s32>(Building(b, 0xf4), wealth);
}

// A first register whose turn-th turn gives the remainder 127 of 200.
u32 Hit(int turn)
{
    while (true) {
        const u32 a = static_cast<u32>(g_rng()) & 0x7fffffffu;
        u32 r = a;
        for (int i = 0; i < turn; ++i) {
            r = Model31(r);
        }
        if (r % 0x8000u % 200 == 127) {
            return a;
        }
    }
}

void RandomCases()
{
    for (int e = 0; e < 1500; ++e) {
        g_salt = static_cast<u32>(g_rng()) | 1u;
        const bool moved = e % 40 == 0;
        const int a = Rnd(100, 299);
        switch (Rnd(0, 4)) {
        case 0: Ring({}); break;
        case 1: Ring({Pick({0, -3}), a}); break;
        default: Ring({a}); break;
        }
        Wr<u32>(kLitLeft, static_cast<u32>(g_rng()));
        Case(kHomeless, {Rnd(-2, 200), Rnd(-2, 200), Pick({1, 5, 255, 256, -1, Rnd(0, 40000)})}, nullptr, nullptr,
             moved);

        const int count = OneIn(12) ? Pick({0, -1}) : Rnd(1, 9);
        Wr<s32>(kLitCount, count);
        Wr<u32>(kLitCursor, static_cast<u32>(g_rng()));
        for (int k = 0; k < kListPlaces; ++k) { // those past the count too: it may grow
            const u32 b = static_cast<u32>(Rnd(1, 250));
            const int room = Pick({-32768, -300, -5, -5, -1, 0, 1, 32767});
            Wr<s16>(kLitHouses + static_cast<u32>(k) * 2, static_cast<s16>(b));
            Wr<s16>(Building(b, 6), static_cast<s16>(Rnd(-3, 200)));
            Wr<s16>(Building(b, 8), static_cast<s16>(Rnd(-3, 200)));
            Wr<s16>(Building(b, 0x1c), static_cast<s16>(Pick({-room - 1, -room, -room + 1, 0, 32767, -4})));
            Wr<s16>(Building(b, 0x1e), static_cast<s16>(room));
        }
        Case(kEvict, {0, 0, 0}, nullptr, nullptr, moved);

        const int highest = OneIn(12) ? Pick({0, -1, -2147483647}) : Rnd(1, 6);
        Wr<s32>(kLitHighest, highest);
        for (int b = 1; b <= kMostHouses; ++b) { // those past the highest too: it may grow
            const u32 n = static_cast<u32>(b);
            House(n, static_cast<s16>(Pick({1, 8, 8, 9, 14, 15, 15, -1})), static_cast<s16>(Pick({5, 5, 5, -1, 0})),
                  Pick({69, 70, 79, 80, 89, 90, 99, 100, 100, 1000, -1}));
            Wr<u8>(Building(n, 0), static_cast<u8>(Pick({1, 1, 1, 1, 0, 2})));
            Wr<u8>(Building(n, 5), static_cast<u8>(Pick({1, 1, 1, 0xff, 0})));
            Wr<u16>(Building(n, 0x2a), 0);
        }
        Rows();
        if (OneIn(6)) {
            for (u32 k = 0; k < 4; ++k) {
                Wr<s32>(kLitRows + k * 8, Rnd(60, 110));
                Wr<s32>(kLitRows + k * 8 + 4, static_cast<s32>(g_rng()));
            }
        }
        Turns(OneIn(2) ? Rnd(95, 99) : Rnd(0, 99), OneIn(4) ? static_cast<u32>(g_rng()) & 0x7fffffffu : Hit(Rnd(1, 6)),
              static_cast<u32>(g_rng()) & 0x7fffffffu);
        Case(kWalkers, {0, 0, 0}, nullptr, nullptr, moved);
    }
}

void HandCases()
{
    g_salt = 0;
    Ring({40});
    Wr<u32>(kLitLeft, 11);
    Case(kHomeless, {5, 6, 300}, "three hundred people");
    Check(Rd<u8>(Figure(40, 0x38)) == 6 && Rd<u16>(Figure(40, 0x36)) == 0 && Rd<u8>(Figure(40, 0x64)) == 44 &&
              Rd<u32>(kLitLeft) == 311,
          "homeless_create: the figure has the low byte, 44, the population loses 300");
    Check(g_made.size() == 2 && g_made[0].self == 0x01000301 && g_made[0].args[0] == 5 && g_made[0].args[1] == 6 &&
              g_made[1].who == kLitLeave && g_made[1].args[0] == 300,
          "homeless_create: a figure of the kind 3 on the map, then the population");
    Ring({0, 40});
    u32 want = 0;
    Case(kHomeless, {5, 6, 300}, "no figure", &want);
    Check(g_made.size() == 1 && Rd<u32>(kLitLeft) == 311, "homeless_create: the population keeps them");

    // Three houses: 5 too many of 12, 5 too many of 5, room for 2.
    Wr<s32>(kLitCount, 3);
    for (u32 k = 0; k < 3; ++k) {
        Wr<s16>(kLitHouses + k * 2, static_cast<s16>(20 + k));
        Wr<s16>(Building(20 + k, 6), static_cast<s16>(30 + k));
        Wr<s16>(Building(20 + k, 8), static_cast<s16>(50 + k));
        Wr<s16>(Building(20 + k, 0x1c), k == 0 ? 12 : 5);
        Wr<s16>(Building(20 + k, 0x1e), k == 2 ? 2 : -5);
    }
    want = 3;
    Case(kEvict, {0, 0, 0}, "three houses", &want);
    Check(Rd<s16>(Building(20, 0x1c)) == 7 && Rd<s16>(Building(21, 0x1c)) == 0 && Rd<s16>(Building(22, 0x1c)) == 5 &&
              Rd<s16>(Building(20, 0x1e)) == -5 && Rd<s32>(kLitCursor) == 3,
          "houses_evict: 7 stay, 0 stay, 5 stay; the room is not touched");
    Check(g_made.size() == 2 && g_made[0].args == std::array<u32, 4>{30, 50, 5, 1} &&
              g_made[1].args == std::array<u32, 4>{31, 51, 5, 2},
          "houses_evict: 5 people from each of the first two houses' squares");
    Wr<s32>(kLitCount, 0);
    want = 0;
    Case(kEvict, {0, 0, 0}, "no houses", &want);
    Check(Rd<s32>(kLitCursor) == 0, "houses_evict: the cursor is 0 all the same");

    // Four turns for the house 2 (100 and more), the second a hit: the row with the limit 90, the kind 0x17. The house
    // 1 is of a type that sends nobody.
    Rows();
    Wr<s32>(kLitHighest, 2);
    House(1, 0xc, 9, 200);
    House(2, 1, 9, 100);
    Turns(97, 0x1a119344, 0);
    want = 3;
    Case(kWalkers, {0, 0, 0}, "the second of four turns", &want);
    Check(g_made.size() == 1 && g_made[0].who == kLitWalker && g_made[0].self == kLitCity && g_made[0].args[0] == 2 &&
              g_made[0].args[1] == 0x17,
          "house_walkers_random: the house 2 and the kind 0x17, this handed on");
    Check(Rd<u32>(kLitPlace) == 1 && Rd<u32>(kLitA) == 0x5f298955,
          "house_walkers_random: four turns past the list's end");
    Wr<s32>(Building(2, 0xf4), 99);
    Turns(10, 0x1a119344, 0);
    Case(kWalkers, {0, 0, 0}, "one below the first limit", &want);
    Check(g_made.size() == 1 && g_made[0].args[1] == 0x1b && Rd<u32>(kLitPlace) == 13,
          "house_walkers_random: three turns, the second is the row 80's, the kind 0x1b");
    Wr<s32>(Building(2, 0xf4), 69);
    Case(kWalkers, {0, 0, 0}, "below every limit", &want);
    Check(g_made.empty() && Rd<u32>(kLitPlace) == 13, "house_walkers_random: no turn");
    Wr<s32>(kLitHighest, 0);
    want = 0;
    Case(kWalkers, {0, 0, 0}, "no buildings", &want);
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
    const auto with = [](std::vector<ri::Region> all, std::initializer_list<ri::Region> more) {
        all.insert(all.end(), more.begin(), more.end());
        return all;
    };
    const std::vector<ri::Region> homeless = with(create, {{0xfe6a7c, 4}, {0xfe9150, 4}, {0xfeb0ec, 4}});
    g_functions = {
        {&zr::kHomelessCreate,
         "homeless_create",
         kLitHomeless,
         {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04},
         C,
         3,
         2,
         homeless,
         {{W, kLitCreate}, {O, kLitLeave}}},
        {&zr::kHousesEvictOvercrowded,
         "houses_evict",
         0x4871b0,
         {0x8b, 0x0d, 0x7c, 0xec, 0x91, 0x00, 0x33, 0xc0},
         C,
         0,
         8,
         with(homeless, {{0x92e674, 2, 0x118, 4000}, {0x91ec80, 4}}),
         {{O, kLitHomeless}}},
        {&zr::kHousesSpawnRandomWalkers,
         "house_walkers_random",
         0x5bfde0,
         {0x83, 0xec, 0x0c, 0xa1, 0xf8, 0xeb, 0x91, 0x00},
         ri::Conv::kThiscall,
         0,
         24,
         with(create, {{0xda2470, 0x20},
                       {0xf13940, 8},
                       {0x665e44, 4},
                       {0x92e682, 2, 0x118, 4000},
                       {0x92e68c, 1, 0x118, 4000}}),
         {{W, kLitWalker}}},
    };
    Begin(g_functions.size());
    // The buildings and figures of the random cases have numbers below 300.
    g_parts = {{0x65e000, 0x65f000}, {0x91e000, 0x920000}, {0x92e000, 0x944000},
               {0xdbb000, 0xddb000}, {0xf13000, 0xf14000},
               {0xfe6000, 0xfea000}};
    WriteJump(kLitHomeless, reinterpret_cast<const void *>(&FakeHomeless));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitLeave, reinterpret_cast<const void *>(&FakeLeave));
    WriteJump(kLitWalker, reinterpret_cast<const void *>(&FakeWalker));
    CheckRegistrations();
    HandCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
