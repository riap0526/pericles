// The offline comparison's inputs for the month's, the year's and the tick's jobs (offline_periodic_inputs.h).
//
// The synthetic states fill what these functions read with values around the ones they tell apart (a counter one
// below its period, an index at the end of the history, sums that wrap), and large values of either sign, drawn by
// size. On a snapshot the state is the game's and only the arguments are chosen.
#include "games/zeus/reimpl/offline_periodic_inputs.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
// Any number, each size as likely, either sign.
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
}
// A number 0 .. most, as often in each range 2^b .. 2^(b+1) - 1 (0 .. 1 the first) as in any other, so that every
// range of numbers a game run gives (the reports count them by power of two) is compared often enough.
s32 Spread(Feed &f, s32 most)
{
    int top = 0;
    while (top < 30 && (2 << top) - 1 < most) {
        ++top;
    }
    const int b = f.Rnd(0, top);
    const s32 v = f.Rnd(b == 0 ? 0 : 1 << b, (2 << b) - 1);
    return v < most ? v : most;
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}
// A city value: small most of the time, else any size.
s32 Value(Feed &f)
{
    return f.Rnd(0, 2) ? f.Rnd(-50, 5000) : BySize(f);
}
void Values(Feed &f, DWORD from, DWORD to) // the dwords from .. to - 4
{
    for (DWORD a = from; a < to; a += 4) {
        Put<s32>(f, a, Value(f));
    }
    f.Commit(from, to - from);
}

// The city's month and year values and their sources (0x91eacc .. 0x91eadb outside the saved game, 0x782a9c the
// count of type 0x85), the wages, the population history's index and months, "continue governing", the ten tick
// counters (each around its period).
constexpr DWORD kCityMoney = 0xfe6a64, kCityPopulation = 0xfe6a7c;
constexpr DWORD kHistoryIndex = 0xfe9014, kHistoryMonths = 0xfe9018;
constexpr DWORD kGovernOn = 0xfeaf28, kGovernMonths = 0xfeaf2c;
constexpr DWORD kCycles = 0xf1386c; // ten dwords, the period of each from the last down
constexpr int kPeriods[10] = {768, 384, 256, 128, 64, 32, 24, 16, 8, 4};

void RandomCity(Feed &f)
{
    Values(f, 0xfe964c, 0xfe9720);
    Values(f, 0xfeaea8, 0xfeaf40);
    Values(f, 0xfeb1a0, 0xfeb208);
    Values(f, 0xfeb500, 0xfeb538);
    Values(f, 0x91eacc, 0x91eadc);
    Put<s32>(f, 0x782a9c, Choose(f, {0, 1, 7, Value(f)}));
    f.Commit(0x782a9c, 4);
    Put<s32>(f, kCityMoney, Value(f));
    Put<s32>(f, kCityPopulation, Value(f));
    f.Commit(kCityMoney, 4);
    f.Commit(kCityPopulation, 4);
    // The index stays in 0 .. 2399: the original writes the history there without a check, and only there is the
    // write inside the history (the domain the declared memory was worked out for).
    Put<s32>(f, kHistoryIndex, Choose(f, {0, 2398, 2399, f.Rnd(0, 2399)}));
    Put<s32>(f, kHistoryMonths, Choose(f, {0, f.Rnd(0, 30000), BySize(f)}));
    f.Commit(kHistoryIndex, 8);
    Put<s32>(f, kGovernOn, Choose(f, {0, 0, 1, BySize(f)}));
    Put<s32>(f, kGovernMonths, Value(f));
    f.Commit(kGovernOn, 8);
    for (int i = 0; i < 10; ++i) {
        const int p = kPeriods[i];
        Put<s32>(f, kCycles + static_cast<DWORD>(i) * 4, Choose(f, {0, p - 1, p - 2, f.Rnd(0, p - 1), BySize(f)}));
    }
    f.Commit(kCycles, 40);
}

// The building table (it does not move in the comparison: the image is the exe's own layout).
constexpr DWORD kBuildingAt = 0x92e658, kBuildingSize = 0x118;
constexpr int kBuildingsAll = 4000;
constexpr DWORD kHighestBuilding = 0x91ebf8, kMonth = 0x91ec08, kYear = 0x91ec04;
DWORD BuildingField(int b, DWORD field) { return kBuildingAt + static_cast<DWORD>(b) * kBuildingSize + field; }

// The buildings these jobs look at: the state (mostly 1), the type around the orchards' trees (0x23, 0x24, 0xd9)
// and the type 0x85, +5, the people (+0x1c), the harvest (+0x54), the age and its flag (+0xb6), the unrest (+0xf4);
// how many are looked at (sometimes 0 or below, sometimes all); the month (0 .. 11, at times beyond).
void RandomBuildings(Feed &f)
{
    for (int b = 0; b < kBuildingsAll; ++b) {
        Put<unsigned char>(f, BuildingField(b, 0), static_cast<unsigned char>(Choose(f, {1, 1, 1, 0, 2, 5, 6, f.Rnd(0, 255)})));
        Put<unsigned char>(f, BuildingField(b, 5), static_cast<unsigned char>(Choose(f, {0, 1, 1, f.Rnd(0, 255)})));
        Put<std::uint16_t>(f, BuildingField(b, 0x10), static_cast<std::uint16_t>(Choose(f, {0x23, 0x24, 0xd9, 0x85, 0x22,
                                                                                         f.Rnd(0, 0x110), f.Rnd(0, 0xffff)})));
        Put<std::int16_t>(f, BuildingField(b, 0x1c), static_cast<std::int16_t>(Choose(f, {0, f.Rnd(1, 300), f.Rnd(-32768, 32767)})));
        Put<std::uint16_t>(f, BuildingField(b, 0x54), static_cast<std::uint16_t>(f.Rnd(0, 0xffff)));
        Put<std::uint16_t>(f, BuildingField(b, 0xb6), static_cast<std::uint16_t>(Choose(f, {0, 1, 0x8000, 0x8001, f.Rnd(0, 0xffff)})));
        Put<s32>(f, BuildingField(b, 0xf4), Choose(f, {f.Rnd(0, 100), 50, 51, 70, 71, 80, 81, BySize(f)}));
    }
    f.Commit(kBuildingAt, kBuildingSize * kBuildingsAll);
    Put<s32>(f, kHighestBuilding, Choose(f, {f.Rnd(1, 40), f.Rnd(1, 3999), 3999, 1, 0, -1}));
    Put<s32>(f, kMonth, Choose(f, {0, 2, 11, f.Rnd(0, 11), f.Rnd(0, 11), BySize(f)}));
    Put<s32>(f, kYear, Choose(f, {f.Rnd(-3000, 3000), BySize(f)}));
    f.Commit(kHighestBuilding, 4);
    f.Commit(kYear, 8);
}

// The gods' records (14 of 0x34 from 0xef5dd8): random bytes, most of them 0, and the sanctuary's counts around 0.
void RandomGods(Feed &f)
{
    for (DWORD a = 0xef5dd8; a < 0xef60b0; ++a) {
        Put<unsigned char>(f, a, static_cast<unsigned char>(f.Rnd(0, 2) ? 0 : f.Rnd(0, 255)));
    }
    for (DWORD g = 0; g < 14; ++g) {
        Put<s32>(f, 0xef5dd8 + g * 0x34 + 8, Choose(f, {0, 0, 1, 2, -1, f.Rnd(0, 3999)}));
    }
    f.Commit(0xef5dd8, 0xef60b0 - 0xef5dd8);
    // Half of the gods with a sanctuary that stands (0x4e8bf0 gives its building): the god's number at +0x14, the
    // building at +8 of the type 0x4e8b40 gives for it (0x54 plus the number) and its first byte set.
    for (DWORD g = 0; g < 14; ++g) {
        if (f.Rnd(0, 1)) {
            const DWORD b = static_cast<DWORD>(f.Rnd(1, 3999));
            Put<s32>(f, 0xef5dd8 + g * 0x34 + 8, static_cast<s32>(b));
            Put<s32>(f, 0xef5dd8 + g * 0x34 + 0x14, static_cast<s32>(g));
            Put<std::int16_t>(f, 0x92e658 + b * 0x118 + 0x10, static_cast<std::int16_t>(0x54 + g));
            Put<unsigned char>(f, 0x92e658 + b * 0x118, 1);
            f.Commit(0x92e658 + b * 0x118, 0x12);
        }
    }
    f.Commit(0xef5dd8, 0xef60b0 - 0xef5dd8);
}

// The cost share: the count of type 0x85 (0x782a9c), the base and the two values (0xfeb52c .. 0xfeb537). The two
// divisions are by a value checked not to be 0; -1 under the smallest number would fault in both, so neither is -1
// then.
void RandomCost(Feed &f)
{
    Put<s32>(f, 0x782a9c, Choose(f, {0, 1, 5, f.Rnd(1, 100), BySize(f)}));
    Put<s32>(f, 0xfeb52c, Choose(f, {0, 3, f.Rnd(1, 1000), BySize(f)}));
    Put<s32>(f, 0xfeb530, Value(f));
    Put<s32>(f, 0xfeb534, Value(f));
    f.Commit(0x782a9c, 4);
    f.Commit(0xfeb52c, 12);
}

// The objects 0x565a80, 0x569310, 0x56fd30 and 0x56fdc0 read (this: 0xfe6908, 0xfe6a58, 0xff80d0), the cycle's sums,
// the level's value; the year and the month.
void RandomCityObjects(Feed &f)
{
    Put<unsigned char>(f, 0xfe6908, static_cast<unsigned char>(Choose(f, {0, 1, f.Rnd(0, 255)})));
    f.Commit(0xfe6908, 1);
    for (DWORD a : {0x7829bcu, 0x7829c0u, 0x7829c4u, 0x7829c8u}) {
        Put<s32>(f, a, Choose(f, {0, 1, -1, f.Rnd(-5, 5), BySize(f)}));
    }
    f.Commit(0x7829bc, 16);
    Put<s32>(f, 0xfe6a58 + 0x2b18, Choose(f, {0, 1, -1, f.Rnd(1, 3000), BySize(f)}));
    Put<s32>(f, 0xfe6a58 + 0x45a4, Choose(f, {0, 1, -1, f.Rnd(1, 3000), BySize(f)}));
    Put<s32>(f, 0xfe6a58 + 0x296c, Choose(f, {0, 1, f.Rnd(0, 3000), BySize(f)}));
    f.Commit(0xfe6a58 + 0x2b18, 4);
    f.Commit(0xfe6a58 + 0x45a4, 4);
    f.Commit(0xfe6a58 + 0x296c, 4);
    Put<unsigned char>(f, 0xff80d0 + 5, static_cast<unsigned char>(Choose(f, {0, 1, f.Rnd(0, 255)})));
    f.Commit(0xff80d0 + 5, 1);
    Put<s32>(f, 0x782f18, Choose(f, {3, 4, 11, 12, 23, 24, 35, 36, 59, 60, 99, 100, 199, 200, f.Rnd(-10, 300), BySize(f)}));
    f.Commit(0x782f18, 4);
    Put<s32>(f, kMonth, Choose(f, {7, 8, f.Rnd(0, 11), BySize(f)}));
    Put<s32>(f, kYear, Choose(f, {f.Rnd(-10, 10), BySize(f)}));
    f.Commit(kYear, 8);
}

// Whether the comparison's division in 0x569310 would fault in both (the smallest number by -1): not compared.
bool RatioFaults(Feed &f)
{
    s32 d, n;
    std::memcpy(&d, f.At<u8>(0xfe6a58 + 0x45a4), 4);
    std::memcpy(&n, f.At<u8>(0xfe6a58 + 0x296c), 4);
    return d == -1 && static_cast<u32>(n) * 100u == 0x80000000u;
}


// The events (150 of 124 bytes from 0x9173f4): random bytes, then the kind around 1, 0x1e and 4, the flags with and
// without 0x40000, the stage around 0 .. 11 and the on byte (what 0x47f630 reads stays random besides).
constexpr DWORD kEventAt = 0x9173f4, kEventSize = 124;
constexpr int kEventsAll = 150;
void RandomEvents(Feed &f)
{
    for (int i = 0; i < kEventsAll; ++i) {
        const DWORD e = kEventAt + static_cast<DWORD>(i) * kEventSize;
        for (DWORD a = 0; a < kEventSize; a += 4) {
            Put<u32>(f, e + a, f.Rnd(0, 1) ? 0u : f.Bits());
        }
        Put<u8>(f, e + 2, static_cast<u8>(Choose(f, {0, 1, 1, 4, 4, 0x1e, 0x1e, 2, 3, 5, 0x1d, 0x1f, f.Rnd(0, 255)})));
        Put<u32>(f, e + 0x28, static_cast<u32>(Choose(f, {0, 0, 0x40000, 0x40, 0x40040, 0x3ffff, static_cast<int>(f.Bits())})));
        Put<std::int16_t>(f, e + 0x2c, static_cast<std::int16_t>(f.Rnd(-2, 40)));
        Put<std::int16_t>(f, e + 0x2e, static_cast<std::int16_t>(Choose(f, {f.Rnd(-2, 40), f.Rnd(-32768, 32767)})));
        Put<std::int16_t>(f, e + 0x30, static_cast<std::int16_t>(Choose(f, {f.Rnd(0, 12), f.Rnd(0, 12), f.Rnd(0, 12), 0, 0, 11,
                                                                          11, -1, 0x100, 0x10b, f.Rnd(-32768, 32767)})));
        Put<u8>(f, e + 0x32, static_cast<u8>(Choose(f, {0, 1, 1, 9, 0x80})));
    }
    f.Commit(kEventAt, kEventSize * kEventsAll);
}

// The gods' numbers (+0x14 of each of 14 records): their own most of the time, else any.
constexpr DWORD kGodAt = 0xef5dd8, kGodSize = 0x34;
void RandomGodNumbers(Feed &f)
{
    for (int g = 0; g < 14; ++g) {
        Put<s32>(f, kGodAt + static_cast<DWORD>(g) * kGodSize + 0x14,
                 Choose(f, {g, f.Rnd(0, 13), f.Rnd(0, 13), 14, -1, BySize(f)}));
    }
    f.Commit(kGodAt, kGodSize * 14);
}

// The buildings' type (around the sets the four type tests tell apart), people (+0x1c) and closed byte (+0x85).
void RandomBuildingTypes(Feed &f)
{
    for (int b = 0; b < kBuildingsAll; ++b) {
        Put<std::int16_t>(f, BuildingField(b, 0x10),
                          static_cast<std::int16_t>(Choose(f, {0x2b, 0x2c, 0x2d, 0x2e, 0x84, 0x85, 0x86, 0x28, 0x29, 0x2a, 0x36, 0x37,
                                                               0x4e, 0x4f, 0x50, 0x52, 0x53, 0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf,
                                                               0xd0, 1, 2, f.Rnd(2, 14), 14, 15, f.Rnd(0, 0x110),
                                                               f.Rnd(-32768, 32767)})));
        Put<std::int16_t>(f, BuildingField(b, 0x1c), static_cast<std::int16_t>(Choose(f, {0, f.Rnd(1, 300), f.Rnd(-32768, 32767)})));
        Put<u8>(f, BuildingField(b, 0x85), static_cast<u8>(Choose(f, {0, 0, 1, 0x80})));
    }
    f.Commit(kBuildingAt, kBuildingSize * kBuildingsAll);
}

// The figures (2,000 of 0x184 from 0xdbd788): the kind (+0xb), the tile (+0x20), the route (+0x3a, 0 .. 999 so that
// its row is in the table), the place and the length on it (+0x3c, +0x3e, signed words: a place a little below 0 reads
// the row before, which is in the table too); the routes' directions (1,000 rows of 500 from 0xe7aec8), most of them
// 0 .. 7.
constexpr DWORD kFigureAt = 0xdbd788, kFigureSize = 0x184, kRouteAt = 0xe7aec8, kRouteSize = 500;
constexpr int kFiguresAll = 2000, kRoutesAll = 1000;
void RandomFigures(Feed &f)
{
    for (int i = 0; i < kFiguresAll; ++i) {
        const DWORD p = kFigureAt + static_cast<DWORD>(i) * kFigureSize;
        Put<u8>(f, p + 0xb, static_cast<u8>(Choose(f, {f.Rnd(0, 13), f.Rnd(0, 13), 14, 255, f.Rnd(0, 255)})));
        Put<s32>(f, p + 0x20, Choose(f, {f.Rnd(0, 51983), f.Rnd(0, 51983), BySize(f)}));
        for (DWORD c = 0x14; c <= 0x26; c += (c == 0x16 ? 0xe : 2)) { // x, y, then the destination's x, y
            Put<std::int16_t>(f, p + c, static_cast<std::int16_t>(Choose(f, {f.Rnd(0, 227), f.Rnd(0, 227), f.Rnd(-3, 300)})));
        }
        if (f.Rnd(0, 3) == 0) { // there already
            Put<std::int16_t>(f, p + 0x24, static_cast<std::int16_t>(*f.At<std::int16_t>(p + 0x14)));
            Put<std::int16_t>(f, p + 0x26, static_cast<std::int16_t>(*f.At<std::int16_t>(p + 0x16)));
        }
        const int length = Choose(f, {0, 1, f.Rnd(0, 40), f.Rnd(0, 500), 500});
        Put<std::int16_t>(f, p + 0x3a, static_cast<std::int16_t>(Choose(f, {0, f.Rnd(1, kRoutesAll - 1), f.Rnd(1, kRoutesAll - 1)})));
        Put<std::int16_t>(f, p + 0x3c, static_cast<std::int16_t>(Choose(f, {0, length - 1, length, f.Rnd(0, length),
                                                                          f.Rnd(-5, length), f.Rnd(-5, 600)})));
        Put<std::int16_t>(f, p + 0x3e, static_cast<std::int16_t>(length));
    }
    f.Commit(kFigureAt, kFigureSize * kFiguresAll);
    for (DWORD a = 0; a < kRouteSize * kRoutesAll; ++a) {
        Put<u8>(f, kRouteAt + a, static_cast<u8>(f.Rnd(0, 15) ? f.Rnd(0, 7) : f.Rnd(0, 255)));
    }
    f.Commit(kRouteAt, kRouteSize * kRoutesAll);
}

// The monster kinds' records (256 of 32 bytes from 0xfe43f0; the function reads the dword at +0): the kinds it tells
// apart and the ones beside them, at times any.
constexpr DWORD kMonsterAt = 0xfe43f0, kMonsterSize = 32;
constexpr int kMonstersAll = 256;
void RandomMonsters(Feed &f)
{
    for (int i = 0; i < kMonstersAll; ++i) {
        Put<s32>(f, kMonsterAt + static_cast<DWORD>(i) * kMonsterSize,
                 Choose(f, {f.Rnd(0, 0x12), f.Rnd(0, 0x12), 1, 10, 16, 17, 0x11, 0x12, -1, BySize(f)}));
    }
    f.Commit(kMonsterAt, kMonsterSize * kMonstersAll);
}

// The undo button's state: on and ready mostly, the countdown around 0, the stop byte at times, the last action among
// the kinds that end at once, 2 and others; up to a few kept buildings (500 at times), their numbers 0 or a building,
// the kept copies of their tile and type mostly the building's own, the buildings' state and people.
void RandomUndo(Feed &f)
{
    Put<s32>(f, 0xda2374, Choose(f, {1, 1, 1, 1, 1, 1, 1, 0, 2}));
    Put<s32>(f, 0xda236c, Choose(f, {1, 1, 1, 1, 1, 1, 0}));
    Put<s32>(f, 0xda2368, Choose(f, {f.Rnd(1, 20), f.Rnd(1, 20), f.Rnd(1, 20), f.Rnd(1, 20), 0, 1, -1, BySize(f)}));
    Put<s32>(f, 0xda2370, Choose(f, {2, 2, 2, 2, f.Rnd(0, 0xd0), f.Rnd(0, 0xd0), f.Rnd(0, 0xd0), f.Rnd(0, 0xd0), 0x1d, 0x1c, 0x82, 0x78, 0xc9, 0x7e, 0x80, 0x76, 1, 3}));
    Put<u8>(f, 0x91bca4, static_cast<u8>(f.Rnd(0, 7) == 0 ? f.Rnd(1, 255) : 0));
    const int kept = Choose(f, {0, 1, f.Rnd(1, 4), f.Rnd(1, 12), 500});
    Put<s32>(f, 0xda22d0, kept);
    f.Commit(0xda22d0, 0xa8);
    f.Commit(0x91bca4, 1);
    for (int i = 0; i < 500; ++i) {
        const int b = Choose(f, {0, f.Rnd(1, kBuildingsAll - 1), f.Rnd(1, kBuildingsAll - 1), f.Rnd(1, kBuildingsAll - 1)});
        Put<std::int16_t>(f, 0xd7fc08 + static_cast<DWORD>(i) * 2, static_cast<std::int16_t>(b));
        const DWORD at = kBuildingAt + static_cast<DWORD>(b) * kBuildingSize;
        const DWORD copy = 0xd7fff0 + static_cast<DWORD>(i) * 0x118;
        Put<u8>(f, at, static_cast<u8>(Choose(f, {1, 1, 1, 1, 1, 2, 4, 5, 0, 3})));
        Put<std::int16_t>(f, at + 0x1c, static_cast<std::int16_t>(f.Rnd(0, 3) ? 0 : f.Rnd(1, 30)));
        Put<s32>(f, at + 0xc, f.Rnd(0, 51983));
        Put<std::int16_t>(f, at + 0x10, static_cast<std::int16_t>(f.Rnd(0, 0xb0)));
        const bool same = f.Rnd(0, 7) != 0;
        Put<s32>(f, copy + 0xc, same || f.Rnd(0, 1) ? *f.At<s32>(at + 0xc) : f.Rnd(0, 51983));
        Put<std::int16_t>(f, copy + 0x10, same || f.Rnd(0, 1) ? *f.At<std::int16_t>(at + 0x10)
                                                             : static_cast<std::int16_t>(f.Rnd(0, 0xb0)));
    }
    f.Commit(0xd7fc08, 1000);
    f.Commit(0xd7fff0, 500 * 0x118);
    f.Commit(kBuildingAt, kBuildingSize * kBuildingsAll);
}

// The larger layout: more kept buildings than the 500 there is room for. The game does not check the count (0x4a7aee):
// entry i's number is then a word of the kept records (0xd7fc08 + 2i, from 500 on in 0xd7fff0's first records), and its
// record 0xd7fff0 + 0x118 i; from 815 to 870 the record's tile (+0xc) and type (+0x10) lie in the old place of the
// company table (0xdb7b40 .. 0xdbb82f). They are only read; what the function writes stays where it was. Here one such
// entry names a building with (mostly) just the tile and type that are there, so that the undo stays on; the company
// table's new place holds 0 instead. The building is number 4000, past the original's table and not one of the numbers
// the renumbering moves (1 .. 3999 and as many from the shift up); its address is counted from the table's new start.
bool UndoPastTheTable(Feed &f)
{
    constexpr DWORD kNumbers = 0xd7fc08, kRecords = 0xd7fff0, kCompanies = 0xdb7b40, kCompaniesEnd = 0xdbb830;
    constexpr int kFirst = 815, kLast = 870;
    static_assert(kNumbers + 500 * 2 == kRecords);
    static_assert(kRecords + kFirst * kBuildingSize + 0xc >= kCompanies);
    static_assert(kRecords + kLast * kBuildingSize + 0x12 <= kCompaniesEnd);
    static_assert(kNumbers + (kLast + 1) * 2 <= kRecords + 3 * kBuildingSize);
    const DWORD building = Feed::Place(kBuildingAt) + static_cast<DWORD>(kBuildingsAll) * kBuildingSize;
    for (int i = 0; i < 60 * f.Scale(); ++i) {
        RandomUndo(f);
        Put<s32>(f, 0xda2374, 1);
        Put<s32>(f, 0xda236c, 1);
        Put<s32>(f, 0xda2368, f.Rnd(1, 20));
        Put<s32>(f, 0xda2370, f.Rnd(2, 3));
        Put<u8>(f, 0x91bca4, 0);
        const int entry = f.Rnd(kFirst, kLast);
        Put<s32>(f, 0xda22d0, f.Rnd(entry + 1, kLast + 1));
        f.Commit(0xda22d0, 0xa8);
        f.Commit(0x91bca4, 1);
        // No other entry names a building.
        std::memset(f.At<u8>(kNumbers), 0, 500 * 2);
        std::memset(f.At<u8>(kRecords), 0, 3 * kBuildingSize);
        Put<std::int16_t>(f, kNumbers + static_cast<DWORD>(entry) * 2, static_cast<std::int16_t>(kBuildingsAll));
        f.Commit(kNumbers, 500 * 2);
        f.Commit(kRecords, 3 * kBuildingSize);
        const DWORD record = kRecords + static_cast<DWORD>(entry) * kBuildingSize;
        Put<s32>(f, record + 0xc, 0); // (a moved table's address: its new place)
        Put<std::int16_t>(f, record + 0x10, 0);
        f.Commit(record + 0xc, 6);
        std::memset(f.At<u8>(building), 0, kBuildingSize);
        Put<u8>(f, building, 1);
        // The tile and type as the original finds them: at the address itself, not mapped.
        const void *there = reinterpret_cast<const void *>(static_cast<std::uintptr_t>(record + 0xc));
        std::memcpy(f.At<u8>(building + 0xc), there, 6);
        if (f.Rnd(0, 7) == 0) {
            Put<u8>(f, building + static_cast<DWORD>(f.Rnd(0xc, 0x11)), 0);
        }
        f.Commit(building, kBuildingSize);
        if (!f.Compare(Input{.self = core::reimpl::offline::kNoThis})) {
            return false;
        }
    }
    return true;
}

// The arguments and this of each kind, on whatever state there is.
void Arguments(Feed &f, PeriodicInput which, Input &in)
{
    in.self = core::reimpl::offline::kNoThis;
    switch (which) {
    case kPeriodicCity: in.args[0] = Choose(f, {0, 1, BySize(f)}); break; // read by none of them
    case kPeriodicOrchardOne:
        in.args[0] = Choose(f, {f.Rnd(0, kBuildingsAll - 1), f.Rnd(1, 40), 0, kBuildingsAll - 1});
        break;
    case kPeriodicYearObject: in.self = 0xfe6908; break;
    case kPeriodicCityRecord: in.self = 0xfe6a58; break;
    case kPeriodicTierObject: in.self = 0xff80d0; break;
    case kPeriodicEvent: in.self = kEventAt + static_cast<DWORD>(f.Rnd(0, kEventsAll - 1)) * kEventSize; break;
    case kPeriodicGod:
        in.self = kGodAt + static_cast<DWORD>(f.Rnd(0, 13)) * kGodSize;
        in.args[0] = Choose(f, {0, 0, 1, 255, 0x100, BySize(f)});
        break;
    case kPeriodicBuildingType:
        in.args[0] = Choose(f, {f.Rnd(0, kBuildingsAll - 1), f.Rnd(1, 40), 0, kBuildingsAll - 1, Spread(f, kBuildingsAll - 1),
                                 Spread(f, kBuildingsAll - 1)});
        break;
    case kPeriodicFigure:
        in.args[0] = Choose(f, {f.Rnd(0, kFiguresAll - 1), Spread(f, kFiguresAll - 1), Spread(f, kFiguresAll - 1), 0,
                                 kFiguresAll - 1});
        in.args[1] = Choose(f, {f.Rnd(-2, 30), 0, 1, f.Rnd(0, 600), BySize(f)});
        break;
    case kPeriodicMonster: in.self = kMonsterAt + static_cast<DWORD>(f.Rnd(0, kMonstersAll - 1)) * kMonsterSize; break;
    case kPeriodicBest5: f.Buffers(in); break;
    default: break;
    }
}

} // namespace

void Best5Fill(Feed &f, DWORD address, DWORD size)
{
    for (DWORD a = 0; a + 4 <= size; a += 4) {
        const s32 v = Choose(f, {f.Rnd(-3, 3) * 100 + Choose(f, {0, 99, -99, 1, -1, 50}), f.Rnd(0, 900), f.Rnd(-300, 300),
                                 0, BySize(f)});
        Put<s32>(f, address + a, v);
    }
}

void PeriodicSynthetic(Feed &f, PeriodicInput which)
{
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        switch (which) {
        case kPeriodicCity: RandomCity(f); break;
        case kPeriodicOrchards:
        case kPeriodicUnrest:
            if (i % 4 == 0) {
                RandomBuildings(f);
            }
            break;
        case kPeriodicOrchardOne:
            if (i % 8 == 0) {
                RandomBuildings(f);
            }
            break;
        case kPeriodicGods:
            if (i % 4 == 0) {
                RandomGods(f);
            }
            break;
        case kPeriodicCost: RandomCost(f); break;
        case kPeriodicYearObject:
        case kPeriodicCityRecord:
        case kPeriodicTierObject: RandomCityObjects(f); break;
        case kPeriodicEvent:
            if (i % 8 == 0) {
                RandomEvents(f);
            }
            break;
        case kPeriodicGod:
            if (i % 4 == 0) {
                RandomGods(f);
                RandomGodNumbers(f);
            }
            break;
        case kPeriodicBuildingType:
            if (i % 16 == 0) {
                RandomBuildingTypes(f);
            }
            break;
        case kPeriodicMonster:
            if (i % 8 == 0) {
                RandomMonsters(f);
            }
            break;
        case kPeriodicBest5: break;
        case kPeriodicUndo: RandomUndo(f); break;
        case kPeriodicFigure:
            if (i % 50 == 0) {
                RandomFigures(f);
            }
            break;
        }
        Input in;
        Arguments(f, which, in);
        if (which == kPeriodicCityRecord && RatioFaults(f)) {
            continue;
        }
        if (!f.Compare(in)) {
            return;
        }
    }
    if (which == kPeriodicUndo && Feed::Place(kBuildingAt) != kBuildingAt && !UndoPastTheTable(f)) {
        return;
    }
}

void PeriodicReal(Feed &f, PeriodicInput which)
{
    const bool many = which == kPeriodicOrchardOne || which >= kPeriodicEvent;
    for (int i = 0; i < (many ? 300 : 3) * f.Scale(); ++i) {
        Input in;
        Arguments(f, which, in);
        if (which == kPeriodicCityRecord && RatioFaults(f)) {
            continue;
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
