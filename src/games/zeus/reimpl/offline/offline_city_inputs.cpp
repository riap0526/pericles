// The offline comparison's inputs for the city's totals (offline_city_inputs.h). Zeus.exe 2.1.4.0, SHA-256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states set what the functions read, with the values each jump tells apart and the ones beside them.
// The loops run to the highest building in use (0x91ebf8): a few dozen mostly, now and then all 3,999, and at times
// none. The record before the first and the ones after the last hold live values too, so a loop that starts or ends
// one off shows. On a snapshot the state is the game's, a few fields changed for one comparison and put back.
#include "games/zeus/reimpl/offline/offline_city_inputs.h"

#include "games/zeus/limit_tables.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <utility>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using core::reimpl::offline::kNoThis;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
bool OneIn(Feed &f, int n)
{
    return f.Rnd(0, n - 1) == 0;
}
// Any number, each size as likely, either sign (never the smallest one, which a division by -1 faults on).
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
}
// A number 0 .. most, as often in each range 2^b .. 2^(b+1) - 1 as in any other (the game's range of an argument is
// checked by those ranges).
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
s32 Value(Feed &f)
{
    return f.Rnd(0, 2) ? f.Rnd(-50, 5000) : BySize(f);
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}
// A value in the state from now on.
template <typename V> void Set(Feed &f, DWORD address, V v)
{
    Put(f, address, v);
    f.Commit(address, sizeof v);
}

constexpr DWORD kBuildingAt = 0x92e658, kBuildingSize = 0x118;
constexpr int kBuildingsAll = 4000;
constexpr DWORD kHighestBuilding = 0x91ebf8;
constexpr DWORD kStorageAt = 0x9214f8, kStorageSize = 0x10c, kStorageHighest = 0x91ebf0;
constexpr int kStoragesAll = 200;
constexpr DWORD kFigureAt = 0xdbd788, kFigureSize = 0x184;
constexpr DWORD kCityAt = 0x8fbac0, kCitySize = 0x23c;
constexpr int kCitiesAll = 22;
constexpr DWORD kPopulation = 0xfe6a7c, kDifficulty = 0xf2a988;
constexpr DWORD kCost = 0x782f70;   // 0x433d50: [(kind + type * 10) * 4 + here]
constexpr DWORD kModel = 0x78b24c;  // 0x433d80: [(column + level * 21) * 4 + here]
constexpr int kCostTypes = 0xdd, kModelLevels = 21;
constexpr DWORD kScienceA = 0x6aa4e0, kScienceB = 0x902bb0;
constexpr DWORD kGodAt = 0xef5dd8, kGodSize = 0x34;
constexpr DWORD kIncomeTable = 0xf9fa58; // the only table 0x518ff0 is given besides 0 (0x5194de and its other callers)
// The bytes of the income table that a crop of any byte value stays in: 255 rows of 20 on, and the row's first two
// dwords (0x519273, 0x519281).
constexpr s32 kIncomeTableBytes = 255 * 20 + 8;

constexpr DWORD kMapStart = 0xda2f80, kTerrain = 0xcce128, kBuildingGrid = 0xd26e98, kEdges = 0xd404b8;
constexpr DWORD kRegions = 0xc4f288, kRegionsLargest = 0xfeb0fc, kRing = 0x5f1680, kAttractive = 0xc9b4e8;
constexpr int kTiles = 51984, kMapWidth = 228;

DWORD Field(int b, DWORD field) { return kBuildingAt + static_cast<DWORD>(b) * kBuildingSize + field; }
DWORD Record(int r, DWORD field) { return kStorageAt + static_cast<DWORD>(r) * kStorageSize + field; }
DWORD Figure(int i, DWORD field) { return kFigureAt + static_cast<DWORD>(i) * kFigureSize + field; }
DWORD City(int c, DWORD field) { return kCityAt + static_cast<DWORD>(c) * kCitySize + field; }

// A building's fields all random (each function then sets the ones it reads): a field read in another's place shows.
void Noise(Feed &f, int b)
{
    for (DWORD o = 0; o < kBuildingSize; o += 4) {
        Put<u32>(f, Field(b, o), f.Bits());
    }
}
void CommitBuilding(Feed &f, int b)
{
    f.Commit(Field(b, 0), kBuildingSize);
}

// The highest building in use for the i-th state, set: a few, a few dozen, every 40th state (nearly) all, every 16th
// none. The answer: the last building to fill, a little past it.
int Highest(Feed &f, int i)
{
    const s32 h = i % 40 == 39  ? Choose(f, {kBuildingsAll - 1, f.Rnd(400, kBuildingsAll - 1)})
                  : i % 16 == 7 ? f.Rnd(-1, 0)
                  : f.Rnd(0, 2) ? f.Rnd(1, 60)
                                : f.Rnd(1, 6);
    Set<s32>(f, kHighestBuilding, h);
    const int last = (h < 0 ? 0 : h) + 2;
    return last < kBuildingsAll ? last : kBuildingsAll - 1;
}

u8 InUse(Feed &f)
{
    return static_cast<u8>(Choose(f, {1, 1, 1, 1, 1, 1, 0, 2, 3, f.Rnd(0, 255)}));
}
u8 Flag(Feed &f, int oneIn) // not 0 one time in so many
{
    return static_cast<u8>(OneIn(f, oneIn) ? Choose(f, {1, 1, 100, 0x80, 0xff}) : 0);
}

// The level table 0x433d80 reads, and the god whose sanctuary (0xef5f10) lowers its columns 0 and 1 (not read here).
void Models(Feed &f, int column, std::initializer_list<int> from)
{
    for (int level = 0; level < kModelLevels; ++level) {
        const DWORD at = kModel + static_cast<DWORD>(column + level * 21) * 4;
        Put<s32>(f, at, from.begin()[f.Rnd(0, static_cast<int>(from.size()) - 1)]);
        f.Commit(at, 4);
    }
}
void Costs(Feed &f)
{
    for (int t = 0; t < kCostTypes; ++t) {
        for (int kind : {5, 8}) {
            Put<s32>(f, kCost + static_cast<DWORD>(kind + t * 10) * 4,
                     Choose(f, {f.Rnd(1, 2000), f.Rnd(1, 60), 0, -3, 1, BySize(f)}));
        }
    }
    f.Commit(kCost, kCostTypes * 40);
}

// The god whose sanctuary's word 0x566f20 asks for (0xef5fe0, number 10): its building stands (the type 0x4e8b40
// gives, the state and +0x32 not 0) or fails one of the tests. The building is one past those the loops look at.
void MoodGod(Feed &f)
{
    constexpr DWORD god = kGodAt + 10 * kGodSize;
    const int b = kBuildingsAll - 1;
    const int how = f.Rnd(0, 7);
    Set<s32>(f, god + 8, how == 0 ? 0 : b);
    Set<s32>(f, god + 0x14, how == 1 ? 9 : 10);
    Set<s16>(f, Field(b, 0x10), 0x5e);
    Set<u8>(f, Field(b, 0), how == 2 ? 0 : 1);
    Set<u8>(f, Field(b, 0x32), how >= 3 && how <= 5 ? 0 : 1);
}

// ---- The taxes (0x488250).

// A house's level: the game's 0 .. 12 mostly (9 on is the other class, 0x4882d2), at times 13 .. 19.
int HouseLevel(Feed &f)
{
    return Choose(f, {f.Rnd(0, 12), f.Rnd(0, 12), 8, 9, f.Rnd(13, 19)});
}
s8 Attractiveness(Feed &f)
{
    return static_cast<s8>(Choose(f, {0x50, 0x51, 0x3c, 0x3d, 0x28, 0x29, 0x14, 0x15, 0xa, 0xb, 0, -1, f.Rnd(-128, 127),
                                      f.Rnd(-20, 100)}));
}
void TaxRate(Feed &f)
{
    Set<s32>(f, 0xfe6a60, Choose(f, {0, 0, 1, 9, f.Rnd(1, 25), f.Rnd(1, 25), f.Rnd(1, 25), BySize(f)}));
    Set<s32>(f, kDifficulty, f.Rnd(0, 4));
}
void TaxState(Feed &f, int i, bool outside)
{
    const int last = Highest(f, i);
    const int nobody = OneIn(f, 8), visited = f.Rnd(0, 3);
    for (int b = 0; b <= last; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), InUse(f));
        Put<u8>(f, Field(b, 5), static_cast<u8>(OneIn(f, 5) ? 0 : 1));
        // An empty house that burned down is of type 0xa9 and keeps +5 and its level: the function asks +5 only.
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(OneIn(f, 8) ? 0xa9 : f.Rnd(2, 14)));
        Put<s16>(f, Field(b, 0x12), static_cast<s16>(HouseLevel(f)));
        Put<s16>(f, Field(b, 0x1c), static_cast<s16>(nobody ? 0 : Choose(f, {0, f.Rnd(1, 60), f.Rnd(1, 300), -1, f.Rnd(-300, 32767)})));
        const s32 tile = f.Rnd(0, kTiles - 1);
        Put<s32>(f, Field(b, 0xc), tile);
        Set<s8>(f, kAttractive + static_cast<DWORD>(tile), Attractiveness(f));
        Put<u8>(f, Field(b, 0x4e), static_cast<u8>(f.Rnd(0, 3) < visited ? Choose(f, {1, 50, 0x80, 255}) : 0));
        Put<u8>(f, Field(b, 0x84), Flag(f, 3));
        Put<u8>(f, Field(b, 0x86), Flag(f, 3));
        Put<s32>(f, Field(b, 0x88), Value(f));
        CommitBuilding(f, b);
    }
    if (outside && last > 0) {
        // Outside the domain: a level past the 20 counts the function clears, or before them. A lived-in house in use.
        const s32 h = Get<s32>(f, kHighestBuilding);
        if (h > 0) {
            const int b = f.Rnd(1, h);
            Set<u8>(f, Field(b, 0), 1);
            Set<u8>(f, Field(b, 5), 1);
            Set<s16>(f, Field(b, 0x12), static_cast<s16>(Choose(f, {20, 21, f.Rnd(20, 30), -1, -3})));
        }
    }
    Models(f, 0x12, {f.Rnd(0, 12), f.Rnd(1, 40), f.Rnd(1, 600), 1, 0, 9, 10, 13});
    TaxRate(f);
    // The year's sums and the money, added to; the month's own, cleared first.
    for (DWORD a : {0xfe9678u, 0xfe967cu, 0xfe9680u, 0xfe9684u, 0xfe9690u, 0xfe9694u, 0xfe9698u, 0xfe969cu, 0xfe96a0u,
                    0xfe96acu, 0xfe96b0u, 0xfe96b4u, 0xfe96b8u, 0xfe6a64u}) {
        Set<s32>(f, a, Value(f));
    }
    for (DWORD k = 0; k < 22; ++k) {
        Put<s32>(f, 0xfe90e4 + k * 4, Value(f));
    }
    f.Commit(0xfe90e4, 22 * 4);
}

// ---- The trade's estimate (0x518e40) and the income's (0x518ff0).

// The stock 0x518f1d .. 0x518f4f compares: the city's yearly number of a good times 100 / 12.
s32 MonthlyHundreds(u8 yearly)
{
    return static_cast<s32>(yearly) * 100 / 12;
}

// The storage records 0 .. a little past the highest (the loop starts at 0), their buildings (numbers from .. from +
// 79), the cities' numbers of the goods 0 .. 9.
void TradeState(Feed &f, int from)
{
    constexpr int kHere = 80;
    for (int c = 0; c < kCitiesAll; ++c) {
        for (DWORD g = 0; g < 10; ++g) {
            Put<u8>(f, City(c, 0x60 + g), static_cast<u8>(Choose(f, {0, 1, 12, 24, f.Rnd(1, 60), f.Rnd(0, 255)})));
        }
        f.Commit(City(c, 0x60), 10);
    }
    for (int b = from; b < from + kHere; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), static_cast<u8>(Choose(f, {1, 1, 1, 3, 3, 0, 2, 4})));
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(Choose(f, {0x3e, 0x3e, 0x3d, 0x3d, 0x3d, 0x3c, 0x3f, 0x3a})));
        Put<s16>(f, Field(b, 0x12), static_cast<s16>(f.Rnd(0, kCitiesAll - 1)));
        Put<s16>(f, Field(b, 0x38), static_cast<s16>(OneIn(f, 6) ? 0 : f.Rnd(from, from + kHere - 1)));
        Put<s16>(f, Field(b, 0x40), static_cast<s16>(Choose(f, {1, f.Rnd(1, 100), f.Rnd(1, 100), 0, -1, f.Rnd(-32768, 32767)})));
        CommitBuilding(f, b);
    }
    // Building 0, the one a +0x38 of 0 leads to.
    Set<s16>(f, Field(0, 0x10), static_cast<s16>(f.Rnd(0, 0xdc)));
    Set<s16>(f, Field(0, 0x40), static_cast<s16>(f.Rnd(-1, 2)));
    const s32 highest = Choose(f, {f.Rnd(0, 12), f.Rnd(0, 12), f.Rnd(0, 12), 0, -1, kStoragesAll - 1});
    Set<s32>(f, kStorageHighest, highest);
    const int last = highest + 2 < kStoragesAll ? highest + 2 : kStoragesAll - 1;
    for (int r = 0; r <= last; ++r) {
        const int b = f.Rnd(from, from + kHere - 1);
        Put<s16>(f, Record(r, 4), static_cast<s16>(b));
        Put<u8>(f, Record(r, 8), static_cast<u8>(OneIn(f, 6) ? 0 : 1));
        const int city = Get<s16>(f, Field(b, 0x12));
        for (DWORD g = 0; g < 10; ++g) {
            Put<u8>(f, Record(r, 0xc4 + g), static_cast<u8>(Choose(f, {5, 5, 5, 4, 6, 0, f.Rnd(0, 255)})));
            const s32 most = MonthlyHundreds(Get<u8>(f, City(city, 0x60 + g)));
            Put<s16>(f, Record(r, 0x34 + g * 2), static_cast<s16>(Choose(f, {most, most - 1, most + 1, 0, f.Rnd(0, 3200), -1})));
        }
        f.Commit(Record(r, 0), kStorageSize);
    }
}

// A divisor: 0, or any but -1 (with the smallest number the two sides would only fault).
s32 Divisor(Feed &f)
{
    const s32 v = Choose(f, {0, 1, 3, f.Rnd(1, 1000), f.Rnd(1, 1000), BySize(f)});
    return v == -1 ? -2 : v;
}

// A farm's crop (+0x43, a byte): the goods' 0 .. 35 mostly, at times any.
u8 Crop(Feed &f)
{
    return static_cast<u8>(Choose(f, {f.Rnd(0, 35), f.Rnd(0, 35), 6, 7, 3, f.Rnd(36, 255), 255}));
}

// A count and the number of buildings it is held against, unit : each to each, around where the two are equal.
s32 Against(Feed &f, s32 count, s32 each)
{
    return Choose(f, {count / each, count / each, count / each + 1, f.Rnd(1, 9), 0});
}

void IncomeState(Feed &f, int i)
{
    const int last = Highest(f, i);
    for (int b = 0; b <= last; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), InUse(f));
        // The farms (0x4a9680: 0x1f .. 0x21, 0x23, 0x24, 0xd9), of which the fields (0x4ab100) are the first three.
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(Choose(f, {f.Rnd(0x1f, 0x21), f.Rnd(0x1f, 0x21), f.Rnd(0x1f, 0x21), 0x22,
                                                                0x23, 0x24, 0xd9, 0x1e, f.Rnd(2, 0xdc)})));
        Put<u8>(f, Field(b, 0x43), Crop(f));
        Put<s16>(f, Field(b, 0x40), static_cast<s16>(Choose(f, {0, f.Rnd(1, 40), f.Rnd(1, 40), f.Rnd(-32768, 32767)})));
        Put<u8>(f, Field(b, 0xab), Flag(f, 2));
        CommitBuilding(f, b);
    }
    TradeState(f, last < 100 ? 101 : f.Rnd(1, kBuildingsAll - 200));
    Costs(f);
    for (DWORD g = 0; g < 256; ++g) { // the goods that are not to be had (0x519234)
        Put<s16>(f, 0xfe930e + g * 2, static_cast<s16>(OneIn(f, 4) ? Choose(f, {1, -1, 0x100}) : 0));
    }
    f.Commit(0xfe930e, 512);
    // The three kinds of workers: how many buildings, the average's two parts.
    const std::pair<DWORD, DWORD> kinds[] = {{0x91ead4, 0xfeb1bc}, {0x91ead0, 0xfeb1c8}, {0x91eacc, 0xfeb508}};
    for (const auto &[count, average] : kinds) {
        Set<s32>(f, count, Choose(f, {0, 1, f.Rnd(1, 30), f.Rnd(1, 30), BySize(f)}));
        Set<s32>(f, average, Divisor(f));
        Set<s32>(f, average + 4, Value(f));
    }
    // The figures of kinds 0x4c (only with +0xb 3) and 0x32 (any), counted from figure 1; decoys that fail one test
    // each after them, and figure 0, which is not looked at.
    const int miners = f.Rnd(0, 28), others = f.Rnd(0, 28);
    for (int k = 0; k < 66; ++k) {
        const bool first = k <= miners, second = !first && k <= miners + others;
        u8 use = 1, kind = first ? 0x4c : 0x32, sub = first ? 3 : static_cast<u8>(f.Rnd(0, 255)), state = 0;
        if (!first && !second) {
            switch (f.Rnd(0, 3)) {
            case 0: use = static_cast<u8>(Choose(f, {0, 2})); break;
            case 1: state = 4; break;
            case 2: kind = static_cast<u8>(Choose(f, {0x4b, 0x4d, 0x31, 0x33})); break;
            default: kind = 0x4c; sub = static_cast<u8>(Choose(f, {2, 4, 0, 255})); break;
            }
        }
        Put<u8>(f, Figure(k, 0xa), kind);
        Put<u8>(f, Figure(k, 0xb), sub);
        Put<u8>(f, Figure(k, 0xe), use);
        Put<u8>(f, Figure(k, 0x38), state);
        Put<u8>(f, Figure(k, 0x92), static_cast<u8>(Choose(f, {100, 99, 0})));
        f.Commit(Figure(k, 0), kFigureSize);
    }
    const s32 more = Choose(f, {0, f.Rnd(0, 14), f.Rnd(0, 14)});
    Set<s32>(f, 0xfe91ac, more);
    Set<s32>(f, 0x91eb28, Against(f, miners + more, 7));
    Set<s32>(f, 0x91ead8, Against(f, others, 8));
    const s32 third = Choose(f, {0, f.Rnd(1, 60), f.Rnd(1, 60), 8, BySize(f)});
    Set<s32>(f, 0x91eb78, third);
    Set<s32>(f, 0x782be0, OneIn(f, 6) ? BySize(f) : Against(f, third, 8));
    // Building 0x85's cost and the population.
    Set<s32>(f, 0x782a9c, Divisor(f));
    Set<s32>(f, 0xfeb52c, Divisor(f));
    Set<s32>(f, 0xfeb530, Value(f));
    Set<s32>(f, 0xfeb534, Value(f));
    Set<s32>(f, kPopulation, Choose(f, {0, 3, 4, f.Rnd(4, 5000), f.Rnd(4, 5000), f.Rnd(4, 5000), -40, BySize(f)}));
    for (DWORD a = 0; a < 0x2d0; a += 4) {
        Put<s32>(f, kIncomeTable + a, Value(f));
    }
    f.Commit(kIncomeTable, 0x2d0);
}

// ---- The houses' mood (0x566f20), room (0x4860a0), culture points (0x484de0) and the counter's step (0x4e8d80).

void MoodState(Feed &f, int i)
{
    const int last = Highest(f, i);
    const int content = Choose(f, {0, 0, 0, 1, 2, 3, 6}); // how many of six have what +0x7f counts
    for (int b = 0; b <= last; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), InUse(f));
        Put<u8>(f, Field(b, 5), static_cast<u8>(OneIn(f, 6) ? 0 : Choose(f, {1, 1, 255})));
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(Choose(f, {f.Rnd(2, 8), f.Rnd(2, 8), 8, 9, 0xe, 0xf, f.Rnd(9, 0xe), 0xa9, -1})));
        Put<s16>(f, Field(b, 0x12), static_cast<s16>(HouseLevel(f)));
        Put<s16>(f, Field(b, 0x1c), static_cast<s16>(OneIn(f, 6) ? 0 : Choose(f, {f.Rnd(1, 60), 1, -1, 0x100})));
        Put<u8>(f, Field(b, 0x7f), static_cast<u8>(f.Rnd(0, 5) < content ? Choose(f, {1, 2, 0x80, 255}) : 0));
        Put<u8>(f, Field(b, 0xcc), static_cast<u8>(Choose(f, {0, 0, 1, 1, 2, 3, 4, 254, 255})));
        Put<s32>(f, Field(b, 0xf4), Choose(f, {f.Rnd(0, 100), f.Rnd(0, 100), f.Rnd(90, 110), 100, 101, 0, f.Rnd(-30, 20), BySize(f)}));
        CommitBuilding(f, b);
    }
    // After the houses: at 3,999 the god's building is one of those looked at.
    MoodGod(f);
    Models(f, 0xe, {f.Rnd(-10, 10), f.Rnd(-10, 10), 0, 3});
    Models(f, 0xf, {f.Rnd(0, 60), f.Rnd(0, 100), 100, 101, 120, 0});
    Set<s32>(f, 0xfe6a68, Choose(f, {f.Rnd(0, 80), f.Rnd(0, 80), 39, 40, 41, 42, BySize(f)}));
    Set<s32>(f, kPopulation, Choose(f, {0x15d, 0x15e, 0x15f, f.Rnd(0, 349), f.Rnd(350, 5000), -1}));
    Set<u8>(f, 0xfeb0db, Flag(f, 2));
}

void RoomState(Feed &f, int i)
{
    const int last = Highest(f, i);
    Models(f, 0x11, {f.Rnd(0, 60), f.Rnd(1, 200), 8, 0});
    for (int b = 0; b <= last; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), InUse(f));
        Put<u8>(f, Field(b, 5), static_cast<u8>(OneIn(f, 5) ? 0 : Choose(f, {1, 1, 255})));
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(Choose(f, {8, 9, 9, 10, f.Rnd(2, 14)})));
        Put<s16>(f, Field(b, 0x12), static_cast<s16>(f.Rnd(0, 19)));
        const int people = Choose(f, {0, f.Rnd(1, 60), f.Rnd(1, 200), f.Rnd(-32768, 32767)});
        Put<s16>(f, Field(b, 0x1c), static_cast<s16>(people));
        Put<s16>(f, Field(b, 0x20), static_cast<s16>(Choose(f, {1, 1, f.Rnd(1, 100), f.Rnd(1, 100), 0, -1})));
        Put<s16>(f, Field(b, 0x22), static_cast<s16>(Choose(f, {people, people - 1, people + 1, f.Rnd(0, 200)})));
        Put<u8>(f, Field(b, 0x85), Flag(f, 3));
        CommitBuilding(f, b);
    }
    // What the function sets itself, not what it leaves there.
    Set<s32>(f, 0xfe6a8c, Value(f));
    Set<s32>(f, 0xfe6a90, Value(f));
    Set<s32>(f, 0x91ec7c, f.Rnd(0, 60));
    Set<s32>(f, 0x91ec80, f.Rnd(0, 60));
}

void Science(Feed &f)
{
    Set<s32>(f, kScienceA, Choose(f, {1, 1, 1, 0, 2}));
    Set<s16>(f, kScienceB, static_cast<s16>(Choose(f, {1, 1, 1, 0, 2, 0x101})));
}

void CultureState(Feed &f, int i)
{
    const int last = Highest(f, i);
    for (int b = 0; b <= last; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), InUse(f));
        Put<u8>(f, Field(b, 5), Flag(f, 2));
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(Choose(f, {0x7d, 0x7d, f.Rnd(2, 14), 0x7c, 0x7e})));
        for (DWORD at : {0x6cu, 0x6du, 0x6eu, 0x6fu, 0x70u, 0x71u, 0x78u}) {
            Put<u8>(f, Field(b, at), Flag(f, 2));
        }
        CommitBuilding(f, b);
    }
    Science(f);
    Set<s16>(f, 0xfeaed0, static_cast<s16>(Choose(f, {0, 1, -1, 0x100})));
    Set<s16>(f, 0xfeaed2, static_cast<s16>(Choose(f, {0, 1, -1, 5, 0x100})));
}

// One building for 0x4e8d80: a type of each of the jump table's four targets (0x4e8e38) and past its two ends, the
// counter around 0x10 and 0x22, the free room around the five people who move in at most.
void CounterFields(Feed &f, int b)
{
    Put<s16>(f, Field(b, 0x10),
             static_cast<s16>(Choose(f, {f.Rnd(2, 14), f.Rnd(2, 14), f.Rnd(2, 14), 2, 14, 15, 1, 0, -1, 0x85, 0x85, 0x85,
                                         f.Rnd(0x3f, 0x52), f.Rnd(0x3f, 0x52), 0x7a, f.Rnd(0xca, 0xcf), 0xcf, 0xd0,
                                         f.Rnd(2, 0xd2)})));
    Put<u8>(f, Field(b, 0xdb), static_cast<u8>(Choose(f, {0, 1, 0xe, 0xf, 0xf, 0xf, 0x10, 0x20, 0x21, 0x21, 0x22, 0xff, f.Rnd(0, 255)})));
    const int level = HouseLevel(f);
    Put<s16>(f, Field(b, 0x12), static_cast<s16>(level));
    const s32 room = Get<s32>(f, kModel + static_cast<DWORD>(0x11 + level * 21) * 4);
    Put<s16>(f, Field(b, 0x1c), static_cast<s16>(Choose(f, {room, room - 4, room - 5, room - 6, room + 3, 0, f.Rnd(0, 200),
                                                             f.Rnd(-32768, 32767)})));
}
void CounterCity(Feed &f)
{
    const s32 people = Choose(f, {0, 3, f.Rnd(1, 5000), f.Rnd(1, 5000), BySize(f)});
    Set<s32>(f, kPopulation, people);
    Set<s32>(f, 0xfeb0ec, Choose(f, {people, people + 5, people - 1, 0, f.Rnd(1, 5000)})); // the highest it was
}

// ---- The roads the original's 0x4a3b40 looks for (x, y, size): the tiles around a square of that size, as the
// table at 0x5f1680 lists them (24 offsets a size, 0 after the last).

s32 Tile(Feed &f, int x, int y)
{
    return Get<s32>(f, kMapStart) + y * kMapWidth + x;
}
DWORD RingCell(int size, int k)
{
    return kRing + static_cast<DWORD>(size) * 96 + static_cast<DWORD>(k) * 4;
}

// The tiles the last state set, cleared for the next one, so that the map does not fill with roads.
class Roads {
public:
    explicit Roads(Feed &f) : f_(f) {}
    void Clear()
    {
        for (s32 t : set_) {
            Set<u32>(f_, kTerrain + static_cast<DWORD>(t) * 4, 0);
        }
        set_.clear();
        Set<s32>(f_, kMapStart, Choose(f_, {0, 0, 229, f_.Rnd(0, 1000)}));
        for (DWORD k = 0; k < 10; ++k) { // the largest regions' labels
            Put<s32>(f_, kRegionsLargest + k * 8, f_.Rnd(0, 12));
        }
        f_.Commit(kRegionsLargest, 80);
    }
    // One or two tiles beside the square at (x, y): a road mostly, or one of the tiles that look like one.
    void Beside(int x, int y, int size)
    {
        int count = 0;
        while (count < 24 && Get<s32>(f_, RingCell(size, count)) != 0) {
            ++count;
        }
        for (int n = count == 0 ? 0 : f_.Rnd(1, 2); n > 0; --n) {
            const s32 tile = Tile(f_, x, y) + Get<s32>(f_, RingCell(size, f_.Rnd(0, count - 1)));
            if (tile < kMapWidth || tile >= kTiles - kMapWidth) {
                continue;
            }
            Terrain(tile, static_cast<u32>(Choose(f_, {0x40, 0x40, 0x40, 0x40, 0x44, 0x48, 8, 8, 0})));
            Set<u8>(f_, kRegions + static_cast<DWORD>(tile), static_cast<u8>(f_.Rnd(0, 12)));
            if (Get<u32>(f_, kTerrain + static_cast<DWORD>(tile) * 4) & 8u) {
                // A building there: the types 0x7b, 0x7e and 0x76 are told apart, the last two lead one tile on.
                const int b = kBuildingsAll - f_.Rnd(1, 4);
                Set<s16>(f_, Field(b, 0x10), static_cast<s16>(Choose(f_, {0x7b, 0x7e, 0x76, 0x76, 0x20})));
                Set<s16>(f_, kBuildingGrid + static_cast<DWORD>(tile) * 2, static_cast<s16>(b));
                const int way = f_.Rnd(0, 3);
                Set<u8>(f_, kEdges + static_cast<DWORD>(tile), static_cast<u8>(way == 0 ? 8 : way == 1 ? 0 : way == 2 ? 1 : 2));
                const s32 step = way == 0 ? kMapWidth : way == 1 ? -kMapWidth : way == 2 ? 1 : -1;
                Terrain(tile + step, f_.Rnd(0, 1) ? 0x40u : 0u);
            }
        }
    }

private:
    void Terrain(s32 tile, u32 v)
    {
        Set<u32>(f_, kTerrain + static_cast<DWORD>(tile) * 4, v);
        set_.push_back(tile);
    }
    Feed &f_;
    std::vector<s32> set_;
};

// What 0x4a3b40 answers, read from the same memory (0x4a3b86 .. 0x4a3c3a; the step 0x418b00).
bool RoadBeside(Feed &f, int x, int y, int size)
{
    const s32 at = Tile(f, x, y);
    for (int k = 0; k < 24; ++k) {
        const s32 offset = Get<s32>(f, RingCell(size, k));
        if (offset == 0) {
            return false;
        }
        s32 tile = at + offset;
        if (tile < kMapWidth || tile >= kTiles - kMapWidth) {
            continue; // (not on the map: the game's buildings lie inside it)
        }
        const u32 here = Get<u32>(f, kTerrain + static_cast<DWORD>(tile) * 4);
        if (here & 8u) {
            const s16 b = Get<s16>(f, kBuildingGrid + static_cast<DWORD>(tile) * 2);
            const s16 type = b >= 0 && b < static_cast<int>(kBuildingTable.Count()) ? Get<s16>(f, Field(b, 0x10)) : s16{0};
            if (type == 0x7b) {
                continue;
            }
            if ((type == 0x7e || type == 0x76) && !(here & 0x40u)) {
                const u8 edge = Get<u8>(f, kEdges + static_cast<DWORD>(tile));
                tile += (edge & 7) == 0 ? ((edge & 0x38) == 8 ? kMapWidth : -kMapWidth) : (edge & 7) == 1 ? 1 : -1;
            }
        }
        const u32 there = Get<u32>(f, kTerrain + static_cast<DWORD>(tile) * 4);
        if ((there & 0x40u) && !(there & 4u)) {
            return true;
        }
    }
    return false;
}

// ---- The storages' totals (0x488c30).

// The state: storages of the three types with a chain of spaces each (8, 15 and other lengths, and none), the numbers
// drawn from one shuffled list. A chain only ever leads on to a number later in the list, so none has a ring: the
// original has no limit of steps (0x488d8a) and would not return from one.
class StorageMaker {
public:
    StorageMaker(Feed &f, Roads &roads) : f_(f), roads_(roads)
    {
        for (int b = 1; b < kBuildingsAll - 4; ++b) { // (the last four are the map's, Roads::Beside)
            order_.push_back(b);
        }
    }
    void State(bool outside)
    {
        spaces_.clear();
        // The list shuffled as far as it can be used.
        for (std::size_t k = 0; k + 1 < order_.size(); ++k) {
            std::swap(order_[k], order_[static_cast<std::size_t>(f_.Rnd(static_cast<int>(k), static_cast<int>(order_.size()) - 1))]);
        }
        next_ = 0;
        roads_.Clear();
        const s32 highest = OneIn(f_, 30) ? kStoragesAll - 1 : Choose(f_, {f_.Rnd(1, 4), f_.Rnd(1, 12), f_.Rnd(1, 12), 1, 0, -1});
        Set<s32>(f_, kStorageHighest, highest);
        // Building 0 is live too: a record or a link of 0 must not reach it.
        Fresh(0);
        Finish(0);
        int openEnd = 0; // a storage's last space, whose link may lead into the next storage
        const int last = highest + 1 < kStoragesAll ? highest + 1 : kStoragesAll - 1;
        for (int r = 0; r <= last; ++r) {
            openEnd = Storage(r, openEnd);
        }
        if (outside) {
            // Outside the domain: a space with a good past the 36 counts kept of each of the three sums, or below 0.
            for (int b : spaces_) {
                Set<s16>(f_, Field(b, 0x12), static_cast<s16>(Choose(f_, {36, f_.Rnd(36, 60), -1})));
                if (f_.Rnd(0, 1)) {
                    break;
                }
            }
        }
        // The three sums: 23 of each cleared first, the rest kept.
        for (DWORD at : {0xfeb2acu, 0xfeb33cu, 0xfe9844u}) {
            for (DWORD k = 0; k < 36; ++k) {
                Put<s32>(f_, at + k * 4, Value(f_));
            }
            f_.Commit(at, 144);
        }
    }

private:
    int Take()
    {
        return next_ < order_.size() ? order_[next_++] : 0;
    }
    void Fresh(int b)
    {
        Noise(f_, b);
        Put<u8>(f_, Field(b, 0), 1);
        Put<u8>(f_, Field(b, 3), static_cast<u8>(Choose(f_, {1, 2, 3, 3, 4, 4, 5})));
        Put<s16>(f_, Field(b, 6), static_cast<s16>(f_.Rnd(4, 200)));
        Put<s16>(f_, Field(b, 8), static_cast<s16>(f_.Rnd(4, 200)));
        Put<s16>(f_, Field(b, 0x10), 0x3a);
        Put<s16>(f_, Field(b, 0x18), static_cast<s16>(Choose(f_, {0, 1, 100, -1})));
        Put<s16>(f_, Field(b, 0x38), 0);
        Put<s16>(f_, Field(b, 0x3a), 0);
    }
    void Finish(int b)
    {
        CommitBuilding(f_, b);
    }
    // Record r and its building, the building's parent at times, the spaces. The answer: the last space.
    int Storage(int r, int openEnd)
    {
        const int type = Choose(f_, {0x3a, 0x3a, 0x3e, 0x3e, 0x3d, 0x3d, 0x3d, 0x3b, 0x3c, 0x3f});
        // The parent (+0x38) comes first in the list: for 0x3d mostly a 0x3c whose +0x3a leads back to it, as the
        // game has it.
        int parent = 0;
        if (type == 0x3d ? !OneIn(f_, 5) : OneIn(f_, 6)) {
            parent = Take();
        }
        const int b = Take();
        if (b == 0) {
            Set<u8>(f_, Record(r, 8), 0);
            return 0;
        }
        const int number = Choose(f_, {r, r, r, f_.Rnd(0, kStoragesAll - 1)}); // the building's record (+0xd1)
        if (parent != 0) {
            Fresh(parent);
            Put<s16>(f_, Field(parent, 0x10), static_cast<s16>(OneIn(f_, 5) ? 0x3e : 0x3c));
            Put<s16>(f_, Field(parent, 0x3a), static_cast<s16>(b));
            Put<u8>(f_, Field(parent, 0xd1), static_cast<u8>(number));
            Finish(parent);
        }
        Fresh(b);
        Put<u8>(f_, Field(b, 0), static_cast<u8>(OneIn(f_, 8) ? Choose(f_, {0, 2, 3}) : 1));
        Put<s16>(f_, Field(b, 0x10), static_cast<s16>(type));
        Put<s16>(f_, Field(b, 0x38), static_cast<s16>(parent));
        Put<u8>(f_, Field(b, 0xd1), static_cast<u8>(number));
        Finish(b);
        // No road, one beside the building's own size (+3), or one beside the size asked for second (0x488d33: 3 for
        // the type 0x3a, 4 for 0x3e).
        const int road = f_.Rnd(0, 4);
        if (road != 0) {
            roads_.Beside(Get<s16>(f_, Field(b, 6)), Get<s16>(f_, Field(b, 8)),
                          road <= 2 ? Get<u8>(f_, Field(b, 3)) : type == 0x3a ? 3 : 4);
        }
        // The record: its building (0 at times: none), the flag, the orders by good (7 and 9 are told apart).
        Put<s16>(f_, Record(r, 4), static_cast<s16>(OneIn(f_, 10) ? 0 : b));
        Put<u8>(f_, Record(r, 8), static_cast<u8>(OneIn(f_, 10) ? 0 : Choose(f_, {1, 1, 255})));
        for (DWORD g = 0; g < 0x40; ++g) {
            Put<u8>(f_, Record(r, 0xc4 + g), static_cast<u8>(Choose(f_, {7, 9, 7, 9, 8, 6, 10, 0, 5})));
        }
        f_.Commit(Record(r, 0), kStorageSize);
        // At times the storage before leads on into this one.
        if (openEnd != 0 && OneIn(f_, 5)) {
            Set<s16>(f_, Field(openEnd, 0x3a), static_cast<s16>(b));
        }
        int before = b;
        for (int n = Choose(f_, {0, 8, 8, 15, 15, 1, f_.Rnd(1, 8)}); n > 0; --n) {
            const int s = Take();
            if (s == 0) {
                break;
            }
            Fresh(s);
            // Mostly a space (0x3b) in use; one that was pulled down, or another building, is passed over.
            Put<u8>(f_, Field(s, 0), static_cast<u8>(OneIn(f_, 8) ? Choose(f_, {0, 2, 3}) : 1));
            Put<s16>(f_, Field(s, 0x10), static_cast<s16>(OneIn(f_, 8) ? Choose(f_, {0x3a, 0x3c, 0x20, 0}) : 0x3b));
            Put<s16>(f_, Field(s, 0x12), static_cast<s16>(Choose(f_, {0, f_.Rnd(1, 22), f_.Rnd(1, 22), 22, 23, f_.Rnd(1, 35), 35})));
            Put<s16>(f_, Field(s, 0x3c), static_cast<s16>(Choose(f_, {f_.Rnd(0, 32), 400, f_.Rnd(-32768, 32767)})));
            Put<s16>(f_, Field(s, 0x38), static_cast<s16>(before));
            Finish(s);
            Set<s16>(f_, Field(before, 0x3a), static_cast<s16>(s));
            before = s;
            spaces_.push_back(s);
            if (spaces_.size() > 40) {
                spaces_.erase(spaces_.begin());
            }
        }
        if (before != b && OneIn(f_, 6)) {
            Set<s16>(f_, Field(before, 0x3a), -1); // below 0 ends a chain as 0 does (0x488d88, 0x488def)
        }
        return before;
    }

    Feed &f_;
    Roads &roads_;
    std::vector<int> order_;
    std::size_t next_ = 0;
    std::vector<int> spaces_; // some of the state's spaces
};

// What a state of the storages is: one whose writes all stay in the declared memory, one with a good outside its
// sums, or one no comparison is made on (a number outside its table, a chain that never ends).
enum class Storages { kInside, kGoodOutside, kNever };

Storages JudgeStorages(Feed &f)
{
    const int count = static_cast<int>(kBuildingTable.Count());
    const s32 highest = Get<s32>(f, kStorageHighest);
    if (highest >= kStoragesAll) {
        return Storages::kNever;
    }
    Storages verdict = Storages::kInside;
    for (int r = 1; r <= highest; ++r) {
        const int b = Get<s16>(f, Record(r, 4));
        if (Get<u8>(f, Record(r, 8)) == 0 || b == 0) {
            continue;
        }
        if (b < 0 || b >= count) {
            return Storages::kNever;
        }
        const s16 type = Get<s16>(f, Field(b, 0x10));
        if (Get<u8>(f, Field(b, 0)) != 1 || (type != 0x3a && type != 0x3d && type != 0x3e)) {
            continue;
        }
        bool open;
        if (type == 0x3d) {
            int main = b; // 0x49b920: up the parents, 500 of them at most, else 0
            for (int n = 0; Get<s16>(f, Field(main, 0x38)) > 0;) {
                main = Get<s16>(f, Field(main, 0x38));
                if (main >= count) {
                    return Storages::kNever;
                }
                if (++n >= 500) {
                    main = 0;
                    break;
                }
            }
            open = Get<s16>(f, Field(main, 0x18)) != 0;
        }
        else {
            const int x = Get<s16>(f, Field(b, 6)), y = Get<s16>(f, Field(b, 8));
            open = RoadBeside(f, x, y, Get<u8>(f, Field(b, 3))) || RoadBeside(f, x, y, type == 0x3a ? 3 : 4);
        }
        if (!open) {
            continue; // its chain is not walked (0x488d7d)
        }
        int steps = 0;
        for (int s = Get<s16>(f, Field(b, 0x3a)); s > 0; s = Get<s16>(f, Field(s, 0x3a))) {
            if (s >= count || ++steps > count) {
                return Storages::kNever;
            }
            const s16 good = Get<s16>(f, Field(s, 0x12));
            if (Get<u8>(f, Field(s, 0)) == 1 && Get<s16>(f, Field(s, 0x10)) == 0x3b && (good < 0 || good > 35)) {
                verdict = Storages::kGoodOutside;
            }
        }
    }
    return verdict;
}

// ---- The foods (0x48b0d0).

void FoodState(Feed &f, int i, Roads &roads)
{
    roads.Clear();
    const int last = Highest(f, i);
    const bool roadless = OneIn(f, 5);
    int missing = f.Rnd(0, 255); // the foods the granaries have none of, a bit each
    if (OneIn(f, 5)) {
        missing = 255;
    }
    for (int b = 0; b <= last; ++b) {
        Noise(f, b);
        Put<u8>(f, Field(b, 0), InUse(f));
        Put<u8>(f, Field(b, 5), Flag(f, 2));
        const int type = Choose(f, {0x39, 0x39, 0x39, 0x3f, 0x40, 0x3e, 0x41, 0x38, f.Rnd(2, 14), f.Rnd(2, 14)});
        Put<s16>(f, Field(b, 0x10), static_cast<s16>(type));
        const int x = f.Rnd(4, 200), y = f.Rnd(4, 200);
        Put<s16>(f, Field(b, 6), static_cast<s16>(x));
        Put<s16>(f, Field(b, 8), static_cast<s16>(y));
        Put<s16>(f, Field(b, 0x1c), static_cast<s16>(Choose(f, {0, 0, f.Rnd(1, 60), -1, 0x100})));
        const bool others = f.Rnd(0, 3) != 0; // what the houses hold is only told from 0
        for (DWORD g = 0; g < 8; ++g) {
            const bool none = type == 0x39 && ((missing >> g) & 1);
            Put<s16>(f, Field(b, 0x58 + g * 2), static_cast<s16>(none ? 0 : Choose(f, {0, f.Rnd(1, 3200), f.Rnd(1, 3200), f.Rnd(-50, 50)})));
            if (type != 0x39 && !others) {
                Put<s16>(f, Field(b, 0x58 + g * 2), 0);
            }
        }
        // The houses' stocks start two words before the granaries'.
        for (DWORD g = 0; g < 2; ++g) {
            Put<s16>(f, Field(b, 0x54 + g * 2), static_cast<s16>(others ? Choose(f, {0, 1, 0x100, -1}) : 0));
        }
        CommitBuilding(f, b);
        if (type == 0x39 && !roadless && f.Rnd(0, 3)) {
            roads.Beside(x, y, 4);
        }
    }
    Set<s32>(f, 0x902c0c, Choose(f, {0, 0, 1, 0x100}));
    // A quarter of the population is what the foods are divided by: 0 up to 3 people, below 0 with fewer than -3.
    Set<s32>(f, kPopulation, Choose(f, {0, 3, 4, 7, 8, f.Rnd(1, 5000), f.Rnd(1, 5000), f.Rnd(1, 5000), -4, -400}));
    for (DWORD a = 0xfeb088; a < 0xfeb0ac; a += 4) {
        Put<s32>(f, a, Value(f));
    }
    f.Commit(0xfeb088, 36);
    for (DWORD a : {0xfe93c4u, 0xfe9570u, 0xfeaffcu}) {
        Set<s32>(f, a, Value(f));
    }
}

// The arguments and this of a kind.
Input Plain(Feed &f, CityInput which)
{
    Input in;
    in.self = which == kCityIncomeRatios ? 0xfe6a58u : kNoThis;
    if (which == kCityTrade || which == kCityIncome) {
        in.args[0] = f.Rnd(0, 1) ? static_cast<s32>(kIncomeTable) : 0;
    }
    return in;
}

// Bytes of a snapshot's state as they were, to put back after a comparison.
class Kept {
public:
    explicit Kept(Feed &f) : f_(f) {}
    template <typename V> void Change(DWORD address, V v)
    {
        at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + sizeof v}});
        Set<V>(f_, address, v);
    }
    void Back()
    {
        for (auto i = at_.rbegin(); i != at_.rend(); ++i) {
            std::memcpy(f_.At<u8>(i->address), i->bytes.data(), i->bytes.size());
            f_.Commit(i->address, static_cast<DWORD>(i->bytes.size()));
        }
        at_.clear();
    }

private:
    struct Part {
        DWORD address;
        std::vector<u8> bytes;
    };
    Feed &f_;
    std::vector<Part> at_;
};

// The snapshot's buildings of a kind (0 when it has none).
struct Listed {
    std::vector<int> numbers;
    int One(Feed &f) const
    {
        return numbers.empty() ? 0 : numbers[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(numbers.size()) - 1))];
    }
};
template <typename Test> Listed List(Feed &f, Test test)
{
    Listed l;
    const s32 highest = Get<s32>(f, kHighestBuilding);
    for (int b = 1; b <= highest && b < kBuildingsAll; ++b) {
        if (Get<u8>(f, Field(b, 0)) == 1 && test(b, Get<s16>(f, Field(b, 0x10)))) {
            l.numbers.push_back(b);
        }
    }
    return l;
}
struct SnapshotLists {
    Listed houses, farms, spaces, storages, granaries, stepped;
};
SnapshotLists Lists(Feed &f)
{
    SnapshotLists l;
    l.houses = List(f, [&f](int b, int) { return Get<u8>(f, Field(b, 5)) != 0; });
    l.farms = List(f, [](int, int type) { return type >= 0x1f && type <= 0x21; });
    l.spaces = List(f, [](int, int type) { return type == 0x3b; });
    l.storages = List(f, [](int, int type) { return type == 0x3a || type == 0x3d || type == 0x3e; });
    l.granaries = List(f, [](int, int type) { return type == 0x39; });
    l.stepped = List(f, [&f](int b, int) { return Get<u8>(f, Field(b, 0xdb)) != 0; });
    return l;
}

// A few fields of a snapshot's city changed (kept): one thing the function tells apart at a time or two.
void ChangeTax(Feed &f, Kept &kept, const Listed &houses)
{
    if (f.Rnd(0, 1)) {
        kept.Change<s32>(0xfe6a60, Choose(f, {0, f.Rnd(1, 25), f.Rnd(1, 25)}));
        kept.Change<s32>(kDifficulty, f.Rnd(0, 4));
    }
    for (int n = f.Rnd(0, 6); n > 0; --n) {
        const int b = houses.One(f);
        if (b == 0) {
            break;
        }
        kept.Change<u8>(Field(b, 0x4e), Flag(f, 2));
        kept.Change<u8>(Field(b, 0x84), Flag(f, 2));
        kept.Change<u8>(Field(b, 0x86), Flag(f, 2));
        kept.Change<s16>(Field(b, 0x12), static_cast<s16>(HouseLevel(f)));
        const s32 tile = Get<s32>(f, Field(b, 0xc));
        if (tile >= 0 && tile < kTiles) {
            kept.Change<s8>(kAttractive + static_cast<DWORD>(tile), Attractiveness(f));
        }
    }
}

void ChangeIncome(Feed &f, Kept &kept, const SnapshotLists &l)
{
    if (f.Rnd(0, 1)) {
        const s32 highest = Get<s32>(f, kStorageHighest);
        if (highest >= 0 && highest < kStoragesAll) {
            const int r = f.Rnd(0, highest);
            for (DWORD g = 1; g <= 8; ++g) {
                kept.Change<u8>(Record(r, 0xc4 + g), static_cast<u8>(Choose(f, {5, 5, 0})));
            }
        }
    }
    if (const int b = l.storages.One(f); b != 0 && f.Rnd(0, 1)) {
        kept.Change<u8>(Field(b, 0), static_cast<u8>(Choose(f, {1, 3, 2})));
        kept.Change<s16>(Field(b, 0x40), static_cast<s16>(f.Rnd(-1, 2)));
    }
    if (const int b = l.farms.One(f); b != 0 && f.Rnd(0, 1)) {
        kept.Change<u8>(Field(b, 0x43), Crop(f));
    }
    if (f.Rnd(0, 1)) {
        const DWORD at = f.Rnd(0, 2) == 0 ? 0xfeb1bcu : f.Rnd(0, 1) ? 0xfeb1c8u : 0xfeb508u;
        kept.Change<s32>(at, Divisor(f));
    }
    if (f.Rnd(0, 2) == 0) {
        for (DWORD at : {0x91ead4u, 0x91ead0u, 0x91eaccu, 0x91eb28u, 0x91ead8u, 0x91eb78u, 0x782be0u}) {
            kept.Change<s32>(at, f.Rnd(0, 6));
        }
    }
}

void ChangeMood(Feed &f, Kept &kept, const Listed &houses)
{
    if (f.Rnd(0, 1)) {
        kept.Change<s32>(kPopulation, Choose(f, {0x15d, 0x15e, 100}));
        kept.Change<u8>(0xfeb0db, Flag(f, 2));
        kept.Change<s32>(0xfe6a68, f.Rnd(0, 80));
    }
    for (int n = f.Rnd(0, 6); n > 0; --n) {
        const int b = houses.One(f);
        if (b == 0) {
            break;
        }
        kept.Change<u8>(Field(b, 0x7f), Flag(f, 2));
        kept.Change<u8>(Field(b, 0xcc), static_cast<u8>(f.Rnd(0, 3)));
        kept.Change<s32>(Field(b, 0xf4), f.Rnd(-20, 110));
    }
}

void ChangeRoom(Feed &f, Kept &kept, const Listed &houses)
{
    for (int n = f.Rnd(0, 6); n > 0; --n) {
        const int b = houses.One(f);
        if (b == 0) {
            break;
        }
        const s16 people = Get<s16>(f, Field(b, 0x1c));
        kept.Change<s16>(Field(b, 0x20), static_cast<s16>(f.Rnd(-1, 3)));
        kept.Change<s16>(Field(b, 0x22), static_cast<s16>(people + f.Rnd(-1, 1)));
        kept.Change<u8>(Field(b, 0x85), Flag(f, 2));
        if (OneIn(f, 3)) {
            kept.Change<s16>(Field(b, 0x10), 9);
        }
    }
}

void ChangeCulture(Feed &f, Kept &kept, const Listed &houses)
{
    if (f.Rnd(0, 1)) {
        kept.Change<s16>(0xfeaed0, static_cast<s16>(f.Rnd(0, 1)));
        kept.Change<s16>(0xfeaed2, static_cast<s16>(f.Rnd(-1, 1)));
    }
    for (int n = f.Rnd(0, 6); n > 0; --n) {
        const int b = houses.One(f);
        if (b == 0) {
            break;
        }
        for (DWORD at : {0x6cu, 0x6du, 0x6fu, 0x71u, 0x78u}) {
            kept.Change<u8>(Field(b, at), Flag(f, 2));
        }
    }
}

void ChangeStorages(Feed &f, Kept &kept, const SnapshotLists &l)
{
    for (int n = f.Rnd(0, 6); n > 0; --n) {
        const int s = l.spaces.One(f);
        if (s == 0) {
            break;
        }
        kept.Change<s16>(Field(s, 0x12), static_cast<s16>(Choose(f, {0, f.Rnd(1, 22), f.Rnd(1, 35)})));
        kept.Change<s16>(Field(s, 0x3c), static_cast<s16>(f.Rnd(0, 400)));
        if (OneIn(f, 4)) {
            kept.Change<u8>(Field(s, 0), static_cast<u8>(f.Rnd(0, 2)));
        }
    }
    if (const int b = l.storages.One(f); b != 0 && f.Rnd(0, 1)) {
        kept.Change<s16>(Field(b, 0x18), static_cast<s16>(f.Rnd(0, 1)));
        kept.Change<u8>(Field(b, 3), static_cast<u8>(f.Rnd(1, 5)));
        const int r = Get<u8>(f, Field(b, 0xd1));
        if (r < kStoragesAll) {
            kept.Change<u8>(Record(r, 0xc4 + static_cast<DWORD>(f.Rnd(1, 22))), static_cast<u8>(Choose(f, {7, 9, 8})));
        }
    }
}

void ChangeFood(Feed &f, Kept &kept, const SnapshotLists &l)
{
    if (f.Rnd(0, 2) == 0) {
        kept.Change<s32>(0x902c0c, f.Rnd(0, 1));
        kept.Change<s32>(kPopulation, Choose(f, {0, 3, 4, f.Rnd(1, 5000)}));
    }
    for (int n = f.Rnd(0, 3); n > 0; --n) {
        const int b = l.granaries.One(f);
        if (b == 0) {
            break;
        }
        kept.Change<s16>(Field(b, 0x58 + static_cast<DWORD>(f.Rnd(0, 7)) * 2), static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(1, 3200) : 0));
        if (OneIn(f, 3)) {
            kept.Change<u8>(Field(b, 0), 2);
        }
    }
}

} // namespace

// 0x488250: the count of the house's level is added to one of 20 dwords (0x488312 .. 0x48831b), for a building in use
// (+0, 0x4882b7) with people allowed in (+5, 0x4882c1); nothing asks for the level's range. The other writes go to the
// buildings themselves, 1 .. the highest.
bool CityTaxInDomain(Feed &f, const Input &)
{
    const s32 highest = Get<s32>(f, kHighestBuilding);
    if (highest >= static_cast<s32>(kBuildingTable.Count())) {
        return false;
    }
    for (int b = 1; b <= highest; ++b) {
        const s16 level = Get<s16>(f, Field(b, 0x12));
        if (Get<u8>(f, Field(b, 0)) == 1 && Get<u8>(f, Field(b, 5)) != 0 && (level < 0 || level >= 20)) {
            return false;
        }
    }
    return true;
}

// 0x518ff0 (and its callers 0x5194d0, 0x519590, whose table it is): a field's crop, a byte (0x519231), picks the row
// of the table that is added to (0x519270 .. 0x519281). The declared memory holds every row a byte can name, so this
// asks for no crop's range; with a smaller kIncomeTableBytes it would.
bool CityIncomeInDomain(Feed &f, const Input &)
{
    const s32 highest = Get<s32>(f, kHighestBuilding);
    for (int b = 1; b <= highest; ++b) {
        if (b >= static_cast<s32>(kBuildingTable.Count())) {
            return false;
        }
        const s16 type = Get<s16>(f, Field(b, 0x10));
        const u8 crop = Get<u8>(f, Field(b, 0x43));
        if (Get<u8>(f, Field(b, 0)) == 1 && type >= 0x1f && type <= 0x21 &&
            Get<s16>(f, 0xfe930e + static_cast<DWORD>(crop) * 2) == 0 && crop * 20 + 8 > kIncomeTableBytes) {
            return false;
        }
    }
    return true;
}

// 0x488c30: the records 1 .. the highest (0x488c51), each record's building (0x488c79), its main one for the type
// 0x3d (0x488cbf) and every building on its chain of +0x3a (0x488d7f .. 0x488def) are in their tables, the chain ends,
// and the goods of the spaces are 0 .. 35 (0x488dc5 hands them to 0x488a80, which adds to [good * 4 + a sum's start]
// without a check). A chain counts only when it is walked: the building has a road, or for 0x3d its main one's +0x18
// is not 0.
bool CityStoragesInDomain(Feed &f, const Input &)
{
    return JudgeStorages(f) == Storages::kInside;
}

void CitySynthetic(Feed &f, CityInput which)
{
    Roads roads(f);
    StorageMaker storages(f, roads);
    if (which == kCityCounterStep) {
        for (int i = 0; i < 3000 * f.Scale(); ++i) {
            if (i % 100 == 0) {
                Models(f, 0x11, {f.Rnd(0, 60), f.Rnd(1, 200), 8, 0, 32});
            }
            const int b = Choose(f, {f.Rnd(1, kBuildingsAll - 1), Spread(f, kBuildingsAll - 1), Spread(f, kBuildingsAll - 1), 0,
                                     1, kBuildingsAll - 1});
            Noise(f, b);
            CounterFields(f, b);
            CommitBuilding(f, b);
            CounterCity(f);
            Input in = Plain(f, which);
            in.args[0] = b;
            if (!f.Compare(in)) {
                return;
            }
        }
        return;
    }
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        const bool outside = i % 25 == 12; // (never the last one: the end values run on the state left there)
        bool inDomain = true;
        switch (which) {
        case kCityTax:
            TaxState(f, i, outside);
            inDomain = CityTaxInDomain(f, Input{});
            break;
        case kCityTrade: TradeState(f, 1); break;
        case kCityIncome:
        case kCityIncomeRatio:
        case kCityIncomeRatios:
            IncomeState(f, i);
            inDomain = CityIncomeInDomain(f, Input{});
            break;
        case kCityMood: MoodState(f, i); break;
        case kCityRoom: RoomState(f, i); break;
        case kCityCulture: CultureState(f, i); break;
        case kCityStorages: {
            storages.State(outside);
            const Storages verdict = JudgeStorages(f);
            if (verdict == Storages::kNever) {
                continue;
            }
            inDomain = verdict == Storages::kInside;
            break;
        }
        case kCityFood: FoodState(f, i, roads); break;
        case kCityCounterStep: break;
        }
        if (which == kCityTrade && i % 8 == 0) {
            Costs(f);
        }
        Input in = Plain(f, which);
        in.inDomain = inDomain;
        if (!f.Compare(in)) {
            return;
        }
        if (which == kCityTrade || which == kCityIncome) { // the same state with the other argument
            in.args[0] = in.args[0] ? 0 : static_cast<s32>(kIncomeTable);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}

void CityReal(Feed &f, CityInput which)
{
    const SnapshotLists l = Lists(f);
    Kept kept(f);
    const int inputs = which == kCityCounterStep ? 600 : 24;
    for (int i = 0; i < inputs * f.Scale(); ++i) {
        Input in = Plain(f, which);
        if (which == kCityCounterStep) {
            int b = Choose(f, {l.stepped.One(f), l.houses.One(f), Spread(f, kBuildingsAll - 1)});
            in.args[0] = b;
            if (f.Rnd(0, 1)) {
                kept.Change<u8>(Field(b, 0xdb), static_cast<u8>(Choose(f, {1, 0xf, 0x21, 0xff})));
            }
        }
        else if (i > 1) { // the first two on the city as it is
            switch (which) {
            case kCityTax: ChangeTax(f, kept, l.houses); break;
            case kCityTrade:
            case kCityIncome:
            case kCityIncomeRatio:
            case kCityIncomeRatios: ChangeIncome(f, kept, l); break;
            case kCityMood: ChangeMood(f, kept, l.houses); break;
            case kCityRoom: ChangeRoom(f, kept, l.houses); break;
            case kCityCulture: ChangeCulture(f, kept, l.houses); break;
            case kCityStorages: ChangeStorages(f, kept, l); break;
            case kCityFood: ChangeFood(f, kept, l); break;
            case kCityCounterStep: break;
            }
        }
        bool run = true;
        if (which == kCityTax) {
            in.inDomain = CityTaxInDomain(f, in);
        }
        if (which == kCityIncome || which == kCityIncomeRatio || which == kCityIncomeRatios) {
            in.inDomain = CityIncomeInDomain(f, in);
        }
        if (which == kCityStorages) {
            const Storages verdict = JudgeStorages(f);
            in.inDomain = verdict == Storages::kInside;
            run = verdict != Storages::kNever;
        }
        const bool ok = !run || f.Compare(in);
        kept.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
