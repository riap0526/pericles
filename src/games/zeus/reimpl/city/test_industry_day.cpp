// Offline test of games/zeus/reimpl/city/industry_day (0x491820, 0x4a96b0, 0x4aa4f0, 0x4aa5a0, 0x4aa5d0, 0x4e1250 with
// its jump table 0x4e1314 and byte table 0x4e131c), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a
// copy of the game's address range with fake callees (no game, no DLL). The test places its data at addresses it writes
// as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments (the farm's also the building's fields and the counts as
// they are at that moment), answer with bits above al set where only al is looked at, with a whole random eax where it
// is handed on, and write the tile number the real ones write. Hand-written cases with literals: each of the 24
// workplaces with its two counters, every type of the goods' jump table and the types beside it, and the oddities of
// the original (a house of the type 0x3c takes a place in the list of ten without being put there; a flock loses
// a second day where 0x4a96b0 says it stands on fertile ground, which in the game it only says of farms; a building in
// another state than 1 keeps the goods of the month before; a square wider than the table of offsets goes on in the
// next row). Random cities against a second model: eax, all of the memory, the calls, only declared bytes written,
// every branch mark reached. Half of the random cases have the buildings and the figures at another place, their old
// places filled with rubbish, and half of those with more records. This checks our code against our reading of the
// original; that it is the same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/city/industry_day.h"

#include "core/hook/limit_table.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitBuildingsEnd = kLitBuildings + 4000 * kLitSize;
constexpr u32 kLitFigures = 0xdbd788, kLitFigureSize = 0x184, kLitFiguresEnd = kLitFigures + 2000 * kLitFigureSize;
constexpr u32 kPlace = 0xa40000, kFigurePlace = 0xb60000; // where they go in the moved cases
constexpr s32 kMoreBuildings = 4200, kMoreFigures = 2100;
constexpr u32 kLitHighest = 0x91ebf8;
constexpr u32 kLitKindActive = 0x91eac8, kLitKindTotal = 0x91eb58, kLitActive = 0x782888, kLitTotal = 0x782bfc;
constexpr u32 kLitTen = 0xfeaeb8, kLitDays = 0xfeaed2, kLitPair = 0xfeaee0, kLitTenLength = 0x782cec;
constexpr u32 kLitStart = 0xda2f80, kLitTile = 0xda2418;
constexpr u32 kLitOffsets = 0x5f1560, kLitObjects = 0x666930, kLitTerrain = 0xcce128;
constexpr u32 kObjects = 0x650000; // sixteen small objects, 0x40 bytes each: from the ninth on a 0 at +0x18
constexpr u32 kFieldsThis = 0xdb68aa;
constexpr u32 kFarmFn = 0x4a96b0, kIsFarmFn = 0x4a9680, kGroundFn = 0x4aa5d0, kFertileFn = 0x4aa5a0,
              kTerrainFn = 0x4aa4f0;

// The workplaces with counters of their own: the type, all of them, the ones with workers.
struct Kind {
    s32 type;
    u32 total, active;
};
constexpr Kind kKinds[24] = {
    {0x1f, 0x91eb74, 0x91eae4}, {0x20, 0x91eb70, 0x91eae0}, {0x21, 0x91eb6c, 0x91eadc}, {0x2e, 0x91eb64, 0x91ead4},
    {0x23, 0x91eb88, 0x91eaf8}, {0x35, 0x91ebac, 0x91eb1c}, {0x24, 0x91eb8c, 0x91eafc}, {0xd9, 0x91eb78, 0x91eae8},
    {0x29, 0x91eb90, 0x91eb00}, {0x2a, 0x91eb68, 0x91ead8}, {0x33, 0x91eb7c, 0x91eaec}, {0x31, 0x91eb84, 0x91eaf4},
    {0xd5, 0x91eb98, 0x91eb08}, {0x32, 0x91eb80, 0x91eaf0}, {0xd3, 0x91eb9c, 0x91eb0c}, {0x87, 0x91eba0, 0x91eb10},
    {0x36, 0x91eba8, 0x91eb18}, {0x37, 0x91eba4, 0x91eb14}, {0xd4, 0x91ebb0, 0x91eb20}, {0xd8, 0x91ebb8, 0x91eb28},
    {0x85, 0x91eb94, 0x91eb04}, {0x30, 0x91ebb4, 0x91eb24}, {0x2c, 0x91eb60, 0x91ead0}, {0x2d, 0x91eb5c, 0x91eacc}};

// --- the tables' places: 0 the game's own, 1 moved, 2 moved and with more records

int g_layout = 0;
s32 g_buildings = 4000, g_figures = 2000;
u32 Bld(s32 n, u32 field)
{
    return (g_layout ? kPlace : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
}
u32 Fig(s32 n, u32 field)
{
    return (g_layout ? kFigurePlace : kLitFigures) + static_cast<u32>(n) * kLitFigureSize + field;
}

const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitBuildingsEnd, kPlace - kLitBuildings},
                                         {kLitFigures, kLitFiguresEnd, kFigurePlace - kLitFigures}};
const core::site::EnlargedTable kEnlarged[] = {{kLitBuildings, kMoreBuildings}, {kLitFigures, kMoreFigures}};
void Layout(int layout)
{
    const bool there = layout != 0;
    if (there != (g_layout != 0)) {
        for (const core::site::MovedRange &m : kMoved) {
            const u32 to = m.from + m.shift, size = m.to - m.from;
            std::memcpy(Mem(there ? to : m.from), Mem(there ? m.from : to), size);
            std::memset(Mem(there ? m.from : to), 0x3e, size);
        }
    }
    g_layout = layout;
    g_buildings = layout == 2 ? kMoreBuildings : 4000;
    g_figures = layout == 2 ? kMoreFigures : 2000;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 2 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitFiguresEnd : 0;
    core::site::g_enlarged = layout == 2 ? kEnlarged : nullptr;
    core::site::g_enlargedCount = layout == 2 ? 2 : 0;
}
// A field of every building where the table is now.
ri::Region Field(u32 field, u32 size)
{
    return {Bld(0, field), size, kLitSize, static_cast<DWORD>(g_buildings)};
}

// --- the callees

int g_farm = -1, g_isFarm = -1, g_ground = -1; // the answer in al; below 0: by the case
bool g_farmChanges = false; // asked about the building 1, 0x4a96b0 changes what is read after it
u32 AlAnswer(u32 h, int fixed)
{
    static constexpr u32 kAl[4] = {0, 1, 0, 0x80};
    return AlIn(h, fixed >= 0 ? static_cast<u32>(fixed) : kAl[h >> 9 & 3]);
}
int __thiscall FakeFarm(void *self, int n)
{
    // What the original has written by then: the figure forgotten, the days, the counts.
    u32 counts = 0;
    for (u32 k = 0; k < 25; ++k) {
        counts = counts * 31 + Rd<u32>(kLitKindTotal + 4 * k) * 7 + Rd<u32>(kLitKindActive + 4 * k);
    }
    for (u32 k = 0; k < 221; ++k) {
        counts = counts * 31 + Rd<u32>(kLitTotal + 4 * k) * 7 + Rd<u32>(kLitActive + 4 * k);
    }
    Record(kFarmFn, Where(self), static_cast<u32>(n), Rd<u16>(Bld(n, 0x2e)), Rd<u32>(Bld(n, 0xa8)), counts);
    const u32 h = Hash(static_cast<u32>(n), 31);
    Wr<u32>(kLitTile, h ^ 0x55);
    if (g_farmChanges && n == 1) {
        Wr<u8>(Bld(1, 0xa9), 9);
        Wr<u8>(Bld(1, 0xaa), 0);
        Wr<u8>(Bld(1, 0xab), 1);
        Wr<s32>(kLitHighest, 3);
    }
    return static_cast<int>(AlAnswer(h, g_farm));
}
int __thiscall FakeIsFarm(void *self, int n)
{
    Record(kIsFarmFn, Where(self), static_cast<u32>(n));
    return static_cast<int>(AlAnswer(Hash(static_cast<u32>(n), 32), g_isFarm));
}
int __thiscall FakeGround(void *self, int n)
{
    Record(kGroundFn, Where(self), static_cast<u32>(n));
    const u32 h = Hash(static_cast<u32>(n), 33);
    Wr<u32>(kLitTile, h ^ 0x66);
    return static_cast<int>(AlAnswer(h, g_ground));
}
int __thiscall FakeFertile(void *self, int x, int y, int width, int height)
{
    Record(kFertileFn, Where(self), static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(width),
           static_cast<u32>(height));
    const u32 h = Hash(static_cast<u32>(x), static_cast<u32>(y));
    Wr<u32>(kLitTile, h ^ 0x77);
    return static_cast<int>(h);
}
int __cdecl FakeTerrain(int x, int y, int width, int height, int mask)
{
    Record(kTerrainFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(width), static_cast<u32>(height));
    Record(kTerrainFn, 1, static_cast<u32>(mask));
    const u32 h = Hash(static_cast<u32>(x), static_cast<u32>(y));
    Wr<u32>(kLitTile, h ^ 0x88);
    return static_cast<int>(h);
}

// --- the models

void Add(u32 counter)
{
    Wr<u32>(counter, Rd<u32>(counter) + 1);
}
bool Flock(s32 type)
{
    return (type >= 0x50 && type <= 0x52) || type == 0xcb || type == 0xcd || type == 0xcf;
}
void ModelDayOf(s32 n)
{
    const int state = Rd<u8>(Bld(n, 0));
    if (state != 1 && state != 3) {
        return;
    }
    const s32 type = Rd<s16>(Bld(n, 0x10));
    const u32 total = kLitTotal + 4 * static_cast<u32>(type), active = kLitActive + 4 * static_cast<u32>(type);
    if (Rd<u8>(Bld(n, 5)) != 0) { // a house: nothing but its type
        Add(total);
        if (Rd<u16>(Bld(n, 0x1c)) != 0) {
            Add(active);
        }
        return;
    }
    const bool workers = Rd<s16>(Bld(n, 0x40)) > 0;
    const Kind *kind = std::find_if(std::begin(kKinds), std::end(kKinds), [=](const Kind &k) { return k.type == type; });
    if (kind != std::end(kKinds)) {
        Add(kind->total);
        if (workers) {
            Add(kind->active);
            if (type == 0x2c || type == 0x2d) {
                Wr<u16>(kLitPair, static_cast<u16>(Rd<u16>(kLitPair) + 1));
            }
        }
    }
    else if (type == 0x3c) {
        const s32 length = Rd<s32>(kLitTenLength);
        if (length < 10) {
            Wr<u16>(kLitTen + 2 * static_cast<u32>(length), static_cast<u16>(n));
            Wr<s32>(kLitTenLength, length + 1);
        }
    }
    else {
        Add(total);
        if (Flock(type)) {
            const u8 days = Rd<u8>(Bld(n, 0xa9)), left = static_cast<u8>(days ? days - 1 : 0);
            Wr<u8>(Bld(n, 0xa9), left);
            if (type == 0xcf || (type == 0x50 && Rd<u16>(Bld(n, 0x38)) == 0)) {
                Wr<u16>(kLitDays, left);
            }
        }
        if (workers) {
            Add(active);
        }
    }
    const s32 figure = Rd<s16>(Bld(n, 0x2e));
    if (figure != 0 && !(Rd<u8>(Fig(figure, 0x0e)) == 1 && Rd<s16>(Fig(figure, 0x5e)) == n)) {
        Wr<u16>(Bld(n, 0x2e), 0);
    }
    if (FakeFarm(Self(kFieldsThis), n) & 0xff) {
        int ran = 0;
        for (const u32 field : {0xa9u, 0xaau, 0xabu}) {
            const u8 days = Rd<u8>(Bld(n, field));
            if (days) {
                Wr<u8>(Bld(n, field), static_cast<u8>(days - 1));
                ++ran;
            }
        }
        Wr<u8>(Bld(n, 0xa8), static_cast<u8>(ran));
    }
}
int ModelDay()
{
    std::memset(Mem(kLitKindActive), 0, 25 * 4);
    std::memset(Mem(kLitKindTotal), 0, 25 * 4);
    std::memset(Mem(kLitActive), 0, 0xdd * 4);
    std::memset(Mem(kLitTotal), 0, 0xdd * 4);
    std::memset(Mem(kLitTen), 0, 20);
    Wr<u16>(kLitPair, 0);
    for (s32 n = 1; n <= Rd<s32>(kLitHighest); ++n) {
        ModelDayOf(n);
    }
    return Rd<s32>(kLitHighest);
}

int ModelFarm(u32 self, int n)
{
    if (!(FakeIsFarm(Self(self), n) & 0xff)) {
        return 0;
    }
    return FakeGround(Self(self), n) & 0xff ? 1 : 0;
}

int ModelTerrain(int x, int y, int width, int height, int mask)
{
    const u32 first = Rd<u32>(kLitStart) + static_cast<u32>(x) + 228u * static_cast<u32>(y);
    Wr<u32>(kLitTile, first);
    for (s32 row = 0; row < height; ++row) {
        for (s32 column = 0; column < width; ++column) {
            const u32 tile = first + Rd<u32>(kLitOffsets + 8 * static_cast<u32>(6 * row + column));
            const u32 object = mask & 0x10000 ? Rd<u32>(kLitObjects + 4 * tile) : 0;
            if ((object != 0 && Rd<u8>(object + 0x18) == 0) ||
                (Rd<u32>(kLitTerrain + 4 * tile) & static_cast<u32>(mask)) != 0) {
                return static_cast<int>((tile & ~0xffu) | 1u);
            }
        }
    }
    return height & ~0xff; // the rows it went through, or a height of 0 or less as it came
}

bool TakesGoods(s32 type)
{
    return (type >= 0x35 && type <= 0x37) || type == 0x39 || type == 0x85 || type == 0x87 || type == 0x88 ||
           type == 0xd4;
}
void AddWord(u32 at, u32 v)
{
    Wr<u16>(at, static_cast<u16>(Rd<u16>(at) + v));
}
int ModelIncoming()
{
    for (s32 n = 1; n < g_buildings; ++n) {
        if (Rd<u8>(Bld(n, 0)) == 1) {
            Wr<u32>(Bld(n, 0x114), 0);
            Wr<u32>(Bld(n, 0xf0), 0);
        }
    }
    u32 eax = Bld(g_buildings, 0x114) + core::site::g_imageShift; // where the first loop stopped
    for (s32 f = 1; f < g_figures; ++f) {
        const u32 state = Rd<u8>(Fig(f, 0x0e));
        eax = AlIn(eax, state);
        const u32 amount = Rd<u16>(Fig(f, 0x74));
        if (state == 0 || amount == 0) {
            continue;
        }
        const s32 to = Rd<s16>(Fig(f, 0x5e));
        eax = static_cast<u32>(to * 0x118);
        const s32 type = Rd<s16>(Bld(to, 0x10));
        const bool gate = type == 0x88 && Rd<u8>(Fig(f, 0x0b)) == 0x12;
        if (gate || TakesGoods(type)) {
            AddWord(Bld(to, gate ? 0xf0 : 0x114), 1);
            AddWord(Bld(to, gate ? 0xf2 : 0x116), amount);
        }
    }
    return static_cast<int>(eax);
}

// --- one call each

enum { kDay, kFarm, kTerrain, kFertile, kGround, kIncoming };

bool Day(const char *what = nullptr, const u32 *want = nullptr, const std::vector<ri::Region> &more = {})
{
    std::vector<ri::Region> fields = {Field(0x2e, 2), Field(0xa8, 4)};
    fields.insert(fields.end(), more.begin(), more.end());
    return Compare(kDay, [] { return zr::IndustryDayCount(); }, [](u32) { return ModelDay(); }, what, want, fields);
}
bool Farm(u32 self, int n, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFarm, [=] { return zr::FarmOnFertileGround(Self(self), n); },
                   [=](u32) { return ModelFarm(self, n); }, what, want);
}
bool Terrain(int x, int y, int width, int height, int mask, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kTerrain, [=] { return zr::FootprintHasTerrain(x, y, width, height, mask); },
                   [=](u32) { return ModelTerrain(x, y, width, height, mask); }, what, want);
}
bool Fertile(u32 self, int x, int y, int width, int height, const char *what = nullptr)
{
    return Compare(kFertile, [=] { return zr::FootprintIsFertile(Self(self), x, y, width, height); },
                   [=](u32) { return FakeTerrain(x, y, width, height, 0x10000); }, what);
}
bool Ground(u32 self, int n, const char *what = nullptr)
{
    return Compare(kGround, [=] { return zr::BuildingOnFertileGround(Self(self), n); },
                   [=](u32) {
                       return FakeFertile(Self(self), Rd<s16>(Bld(n, 6)), Rd<s16>(Bld(n, 8)), 3, 3);
                   },
                   what);
}
bool Incoming(const char *what = nullptr, const u32 *want = nullptr)
{
    // The record before the first is written to as well when a figure goes to the building -1.
    return Compare(kIncoming, [] { return zr::IncomingGoodsCount(); }, [](u32) { return ModelIncoming(); }, what, want,
                   {Field(0xf0, 4), Field(0x114, 4), {Bld(-1, 0xf0), 4}, {Bld(-1, 0x114), 4}});
}

// --- the cases

void Building(s32 n, int state, s32 type, int workers = 0)
{
    std::memset(Mem(Bld(n, 0)), 0, kLitSize);
    Wr<u8>(Bld(n, 0), static_cast<u8>(state));
    Wr<s16>(Bld(n, 0x10), static_cast<s16>(type));
    Wr<s16>(Bld(n, 0x40), static_cast<s16>(workers));
}
void Carrier(s32 f, int state, int subKind, int to, int amount)
{
    Wr<u8>(Fig(f, 0x0e), static_cast<u8>(state));
    Wr<u8>(Fig(f, 0x0b), static_cast<u8>(subKind));
    Wr<s16>(Fig(f, 0x5e), static_cast<s16>(to));
    Wr<s16>(Fig(f, 0x74), static_cast<s16>(amount));
}
void Around(int with) // the counters and what is around them
{
    std::memset(Mem(0x782880), with, 0x700);
    std::memset(Mem(0x91eac0), with, 0x100);
    std::memset(Mem(0xfeaeb0), with, 0x40);
}
void TrueOffsets()
{
    for (u32 row = 0; row < 8; ++row) {
        for (u32 column = 0; column < 6; ++column) {
            Wr<u32>(kLitOffsets + 0x30 * row + 8 * column, 228 * row + column);
            Wr<u32>(kLitOffsets + 0x30 * row + 8 * column + 4, 8 * row + column);
        }
    }
}

void HandDay()
{
    u32 want = 0;
    g_farm = 0;
    Around(0x11);
    Wr<s32>(kLitHighest, 0);
    Building(1, 1, 0x1f, 5);
    Day("no buildings", &want);
    Check(g_made.empty() && Rd<u32>(0x91eac4) == 0x11111111 && Rd<u32>(0x91eac8) == 0 && Rd<u32>(0x91eb28) == 0 &&
              Rd<u32>(0x91eb2c) == 0x11111111 && Rd<u32>(0x91eb54) == 0x11111111 && Rd<u32>(0x91eb58) == 0 &&
              Rd<u32>(0x91ebb8) == 0 && Rd<u32>(0x91ebbc) == 0x11111111 && Rd<u32>(0x782884) == 0x11111111 &&
              Rd<u32>(0x782888) == 0 && Rd<u32>(0x782f6c) == 0 && Rd<u32>(0x782f70) == 0x11111111 &&
              Rd<u32>(0xfeaeb4) == 0x11111111 && Rd<u32>(0xfeaeb8) == 0 && Rd<u32>(0xfeaec8) == 0 &&
              Rd<u32>(0xfeaecc) == 0x11111111 && Rd<u16>(0xfeaed2) == 0x1111 && Rd<u16>(0xfeaede) == 0x1111 &&
              Rd<u16>(0xfeaee0) == 0 && Rd<u16>(0xfeaee2) == 0x1111,
          "every counter 0, the first and the last, and nothing beside them");
    Wr<s32>(kLitHighest, -3);
    want = 0xfffffffd;
    Day("the highest number below 0", &want);

    // Four of each workplace: workers 1, 0, below 0, and one in the state 3 with 0x7fff.
    s32 n = 0;
    for (const Kind &k : kKinds) {
        Building(++n, 1, k.type, 1);
        Building(++n, 1, k.type, 0);
        Building(++n, 1, k.type, -0x8000);
        Building(++n, 3, k.type, 0x7fff);
    }
    Building(++n, 1, 0x4a, 1);
    Building(++n, 1, 0x4a, -1);
    Building(++n, 1, 0x4b, 1);
    Building(++n, 2, 0x4b, 1); // not in one of the two states
    Wr<s32>(kLitHighest, n);
    want = 100;
    Day("the 24 workplaces", &want);
    bool right = true;
    for (const Kind &k : kKinds) {
        right = right && Rd<u32>(k.total) == 4 && Rd<u32>(k.active) == 2 &&
                Rd<u32>(0x782bfc + 4 * static_cast<u32>(k.type)) == 0;
    }
    Check(right, "4 of each, 2 with workers, none in the counts by type");
    Check(Rd<u16>(0xfeaee0) == 4 && Rd<u32>(0x91eb58) == 0 && Rd<u32>(0x91eac8) == 0,
          "4 of the types 0x2c and 0x2d together, the first counter of each table not used");
    Check(Rd<u32>(0x782d24) == 2 && Rd<u32>(0x7829b0) == 1 && Rd<u32>(0x782d28) == 1 && Rd<u32>(0x7829b4) == 1,
          "0x4a and 0x4b by type");

    // Two houses of the type 0x3c first, then twelve of the type that are none, then a house again.
    for (n = 1; n <= 15; ++n) {
        Building(n, 1, 0x3c, 1);
    }
    for (const s32 house : {1, 2, 15}) {
        Wr<u8>(Bld(house, 5), 0x80);
        Wr<u16>(Bld(house, 0x1c), static_cast<u16>(house == 2 ? 0 : 0x8000));
    }
    Wr<s32>(kLitHighest, 15);
    want = 15;
    Day("the list of ten", &want);
    Check(Rd<u16>(0xfeaeb8) == 0 && Rd<u16>(0xfeaeba) == 0 && Rd<u16>(0xfeaebc) == 3 && Rd<u16>(0xfeaeca) == 10 &&
              Rd<u16>(0xfeaecc) == 0x1111 && Rd<u32>(0x782cec) == 11 && Rd<u32>(0x782978) == 2,
          "two places taken by the houses and left empty, eight filled, 11 with the last house");
    Check(g_made.size() == 12, "a house is not asked for fertile ground");

    // The flocks.
    n = 0;
    for (const s32 type : {0x51, 0x52, 0xcb, 0xcd, 0xcf, 0x50, 0x50, 0x4f}) {
        Building(++n, 1, type, 1);
        Wr<u8>(Bld(n, 0xa9), static_cast<u8>(20 + n));
        Wr<u8>(Bld(n, 0xaa), 1);
    }
    Wr<u8>(Bld(6, 0xa9), 0);
    Wr<u16>(Bld(7, 0x38), 0x100); // belongs to another
    Wr<s32>(kLitHighest, 5);
    want = 5;
    Day("flocks, the last of the type 0xcf", &want);
    Check(Rd<u8>(Bld(1, 0xa9)) == 20 && Rd<u8>(Bld(5, 0xa9)) == 24 && Rd<u8>(Bld(1, 0xaa)) == 1 &&
              Rd<u16>(0xfeaed2) == 24 && Rd<u32>(0x782d40) == 1 && Rd<u32>(0x7829cc) == 1,
          "a day less each, 24 left of the last one");
    g_farm = 1;
    Wr<s32>(kLitHighest, 8);
    want = 8;
    Day("flocks on fertile ground", &want);
    Check(Rd<u8>(Bld(1, 0xa9)) == 18 && Rd<u8>(Bld(1, 0xaa)) == 0 && Rd<u8>(Bld(1, 0xa8)) == 2 &&
              Rd<u8>(Bld(5, 0xa9)) == 22 && Rd<u16>(0xfeaed2) == 0 && Rd<u8>(Bld(6, 0xa8)) == 1 &&
              Rd<u8>(Bld(7, 0xa9)) == 25 && Rd<u8>(Bld(8, 0xa9)) == 27,
          "two days less at once, the number kept from before the second; the one of 0x50 that belongs to another not");

    // The figures.
    g_farm = 0;
    for (n = 1; n <= 6; ++n) {
        Building(n, 1, 0, 0);
        Wr<s16>(Bld(n, 0x2e), static_cast<s16>(n == 6 ? 1999 : n));
        Carrier(n == 6 ? 1999 : n, 1, 0, n, 0);
    }
    Wr<u8>(Fig(2, 0x0e), 2);
    Wr<s16>(Fig(3, 0x5e), 4);
    Wr<u8>(Bld(5, 5), 1);
    Wr<u8>(Fig(5, 0x0e), 0);
    Wr<s32>(kLitHighest, 6);
    want = 6;
    Day("the buildings' figures", &want);
    Check(Rd<u16>(Bld(1, 0x2e)) == 1 && Rd<u16>(Bld(2, 0x2e)) == 0 && Rd<u16>(Bld(3, 0x2e)) == 0 &&
              Rd<u16>(Bld(4, 0x2e)) == 4 && Rd<u16>(Bld(5, 0x2e)) == 5 && Rd<u16>(Bld(6, 0x2e)) == 1999,
          "one in another state and one that goes elsewhere forgotten, the house's kept");
    Check(g_made.size() == 5 && g_made[0].self == 0xdb68aa && g_made[4].args[0] == 6, "this is 0xdb68aa");

    // What is read again after 0x4a96b0: the three counts of days and the highest number.
    g_farm = 1;
    g_farmChanges = true;
    for (n = 1; n <= 4; ++n) {
        Building(n, 1, 0x4a, 1);
    }
    Wr<u8>(Bld(1, 0xaa), 7);
    Wr<s32>(kLitHighest, 2);
    want = 3;
    Day("0x4a96b0 changes the days and the highest number", &want, {{kLitHighest, 4}});
    Check(Rd<u8>(Bld(1, 0xa9)) == 8 && Rd<u8>(Bld(1, 0xaa)) == 0 && Rd<u8>(Bld(1, 0xab)) == 0 &&
              Rd<u8>(Bld(1, 0xa8)) == 2 && g_made.size() == 3,
          "the days as they are after it, one building more");
    g_farmChanges = false;

    // A type is a word: 0x12c is no 0x2c and 0x13c no 0x3c. (Their two counters lie past the tables.)
    g_farm = 0;
    Building(1, 1, 0x12c, 1);
    Building(2, 1, 0x13c, 1);
    Wr<s32>(kLitTenLength, 0);
    Wr<u32>(0x7830ac, 40);
    Wr<u32>(0x7830ec, 50);
    Wr<s32>(kLitHighest, 2);
    want = 2;
    Day("types with a high byte", &want, {{0x7830ac, 4}, {0x7830ec, 4}});
    Check(Rd<u32>(0x7830ac) == 41 && Rd<u32>(0x7830ec) == 51 && Rd<u32>(0x782d38) == 1 && Rd<u32>(0x782d78) == 1 &&
              Rd<s32>(kLitTenLength) == 0,
          "each in its own counters, neither a workplace nor in the list of ten");
    g_farm = -1;
}

void HandGround()
{
    u32 want = 1;
    g_isFarm = 0x80;
    g_ground = 2;
    Farm(0x1234, 7, "a farm on fertile ground", &want);
    Check(g_made.size() == 2 && g_made[0].self == 0x1234 && g_made[1].self == 0x1234, "the same this for both");
    want = 0;
    g_ground = 0;
    Farm(0x1234, 7, "a farm on other ground", &want);
    g_isFarm = 0;
    Farm(0x1234, 7, "no farm", &want);
    Check(g_made.size() == 1, "its ground not asked for");
    g_isFarm = g_ground = -1;

    TrueOffsets();
    std::memset(Mem(kLitObjects), 0, 228 * 228 * 4);
    std::memset(Mem(kLitTerrain), 0, 228 * 228 * 4);
    Wr<s32>(kLitStart, 1000);
    // The square from (3, 2), tile 1,459: its middle tile is 1,688.
    want = 0;
    Terrain(3, 2, 3, 3, -1, "nothing on the square", &want);
    Check(Rd<u32>(0xda2418) == 1459, "its first tile kept");
    Wr<u32>(kLitTerrain + 4 * 1688, 0x40);
    want = 0x601;
    Terrain(3, 2, 3, 3, 0x40, "the bit in the middle", &want);
    want = 0;
    Terrain(3, 2, 3, 3, 0x10000, "another bit", &want);
    Terrain(3, 2, 1, 6, 0x40, "one column wide", &want);
    Terrain(3, 2, 6, 1, 0x40, "one row high", &want);
    Wr<u32>(kLitObjects + 4 * 1688, kObjects);
    Wr<u8>(kObjects + 0x18, 1);
    Terrain(3, 2, 3, 3, 0x10000, "an object with a 1", &want);
    Wr<u8>(kObjects + 0x18, 0);
    want = 0x601;
    Terrain(3, 2, 3, 3, 0x10000, "an object with a 0", &want);
    want = 0;
    Terrain(3, 2, 3, 3, 0x20000, "an object with a 0, not asked for", &want);
    // Eight columns: the seventh and eighth of the first row are the first two of the second.
    Wr<u32>(kLitTerrain + 4 * 1688, 0);
    Wr<u32>(kLitTerrain + 4 * 1687, 8);
    want = 0x601;
    Terrain(3, 2, 8, 1, 8, "eight columns", &want);
    want = 0;
    Terrain(3, 2, 6, 1, 8, "six columns", &want);
    Terrain(3, 2, 3, 0, -1, "no rows", &want);
    Terrain(3, 2, 0, 3, -1, "no columns", &want);
    want = 0x100;
    Terrain(3, 2, 0, 0x1ff, -1, "no columns, 0x1ff rows: the rows above al", &want);
    Terrain(3, 2, -1, 0x100, -1, "-1 columns", &want);
    want = 0xffffff00;
    Terrain(3, 2, 3, -1, -1, "-1 rows", &want);
    want = 0x80000000;
    Terrain(3, 2, 3, static_cast<int>(0x80000007u), -1, "the height as it came, without al", &want);

    Wr<s16>(Bld(3999, 6), -1);
    Wr<s16>(Bld(3999, 8), 0x7fff);
    Ground(0x4321, 3999, "the last building");
    Check(g_made.size() == 1 && g_made[0] == Made{0x4aa5a0, 0x4321, {0xffffffff, 0x7fff, 3, 3}},
          "3 by 3 tiles from its own, this handed on");
    Fertile(0x4321, 5, 6, 7, 8, "the square's ground");
    Check(g_made.size() == 2 && g_made[0] == Made{0x4aa4f0, 0, {5, 6, 7, 8}} && g_made[1].args[0] == 0x10000,
          "the five arguments");
}

void NoGoods()
{
    for (s32 n = -1; n <= g_buildings; ++n) {
        Building(n, 0, 0);
    }
    for (s32 f = -1; f <= g_figures; ++f) {
        Carrier(f, 0, 0, 0, 0);
    }
}
void HandIncoming()
{
    NoGoods();
    // Past the last record of each table, and before the first: never looked at.
    Building(4000, 1, 0x39);
    Wr<u32>(Bld(4000, 0x114), 0x00070007);
    Building(0, 1, 0x39);
    Wr<u32>(Bld(0, 0x114), 0x00070007);
    Building(1, 1, 0x39);
    Wr<u32>(Bld(1, 0x114), 0x00070007);
    Building(3999, 1, 0x39);
    Wr<u32>(Bld(3999, 0xf0), 0x00070007);
    Carrier(2000, 1, 0, 1, 5);
    Carrier(0, 1, 0, 1, 5);
    Carrier(1999, 0xab, 0, 1, 0); // alive, with nothing
    u32 want = ((0xa3fe6cu + core::site::g_imageShift) & ~0xffu) | 0xab;
    Incoming("nobody carries anything", &want);
    Check(Rd<u32>(Bld(4000, 0x114)) == 0x00070007 && Rd<u32>(Bld(0, 0x114)) == 0x00070007 &&
              Rd<u32>(Bld(1, 0x114)) == 0 && Rd<u32>(Bld(3999, 0xf0)) == 0,
          "the first and the last building set back, not the ones beside them");

    // One figure to a building of every type from 0x30 to 0xd9, and two to one of the type 0x88.
    NoGoods();
    for (s32 type = 0x30; type <= 0xd9; ++type) {
        Building(type, 1, type);
        Carrier(type, 1, 0x12, type, 100 + type);
    }
    Carrier(1998, 1, 0x11, 0x88, 9);
    Carrier(1999, 1, 0x12, 0x88, -3);
    want = 0x88 * 0x118;
    Incoming("a figure to every type", &want);
    bool right = true;
    for (s32 type = 0x30; type <= 0xd9; ++type) {
        const bool takes = type == 0x35 || type == 0x36 || type == 0x37 || type == 0x39 || type == 0x85 ||
                           type == 0x87 || type == 0xd4;
        if (type != 0x88) {
            right = right && Rd<u16>(Bld(type, 0x114)) == (takes ? 1 : 0) &&
                    Rd<u16>(Bld(type, 0x116)) == (takes ? 100 + type : 0) && Rd<u32>(Bld(type, 0xf0)) == 0;
        }
    }
    Check(right, "seven types take goods from any figure");
    Check(Rd<u16>(Bld(0x88, 0xf0)) == 2 && Rd<u16>(Bld(0x88, 0xf2)) == 100 + 0x88 - 3 &&
              Rd<u16>(Bld(0x88, 0x114)) == 1 && Rd<u16>(Bld(0x88, 0x116)) == 9,
          "the type 0x88: the sub-kind 0x12 apart");

    // A building in another state keeps growing.
    NoGoods();
    Building(5, 3, 0x35);
    Wr<u32>(Bld(5, 0x114), 0xfffeffff);
    Carrier(1, 1, 0, 5, 4);
    want = 0x500; // 5 * 0x118 with the last figure's state in al
    Incoming("a building in the state 3", &want);
    Check(Rd<u32>(Bld(5, 0x114)) == 0x00020000, "one more, four more, each in its word");
    want = 0x500; // 5 * 0x118 with the last figure's state in al
    Incoming("the same again", &want);
    Check(Rd<u32>(Bld(5, 0x114)) == 0x00060001, "not set back");
}

s32 ABuildingType()
{
    switch (Rnd(1, 10)) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5: return kKinds[Rnd(0, 23)].type;
    case 6:
    case 7:
    case 8: return Pick({0x4a, 0x4b, 0x3c, 0x50, 0x50, 0x51, 0x52, 0xcb, 0xcd, 0xcf});
    default: return Rnd(0, 220);
    }
}
void RandomBuilding(s32 n, s32 favorite)
{
    if (OneIn(6)) {
        Fill(Bld(n, 0), kLitSize);
    }
    Wr<u8>(Bld(n, 0), static_cast<u8>(Pick({1, 1, 1, 1, 1, 3, 3, 0, 2, 4, 0x81})));
    Wr<u8>(Bld(n, 5), static_cast<u8>(OneIn(7) ? Pick({1, 0x80, 0xff}) : 0));
    Wr<s16>(Bld(n, 0x10), static_cast<s16>(favorite >= 0 && !OneIn(4) ? favorite : ABuildingType()));
    Wr<u16>(Bld(n, 0x1c), static_cast<u16>(Pick({0, 0, 1, 0x100, 0x8000, 0xffff})));
    Wr<u16>(Bld(n, 0x40), static_cast<u16>(Pick({0, 1, 12, 0x100, 0x7fff, 0x8000, 0xffff})));
    Wr<u16>(Bld(n, 0x38), static_cast<u16>(Pick({0, 0, 1, 0x100, 0xffff})));
    for (u32 k = 0; k < 4; ++k) {
        Wr<u8>(Bld(n, 0xa8 + k), static_cast<u8>(Pick({0, 0, 1, 2, 0x80, 0xff, Rnd(0, 255)})));
    }
    const s32 figure = OneIn(3) ? 0 : Pick({-1, Rnd(1, 40), Rnd(1, 40), Rnd(1, 40), g_figures - 1, Rnd(1, 1999)});
    Wr<s16>(Bld(n, 0x2e), static_cast<s16>(figure));
    if (figure != 0) {
        Wr<u8>(Fig(figure, 0x0e), static_cast<u8>(Pick({1, 1, 1, 1, 0, 2, 0x81})));
        Wr<s16>(Fig(figure, 0x5e), static_cast<s16>(OneIn(4) ? n + Pick({-1, 1, 0x100}) : n));
    }
}

void RandomSquare()
{
    if (OneIn(2)) {
        TrueOffsets();
    }
    else {
        for (u32 k = 0; k < 48; ++k) {
            Wr<s32>(kLitOffsets + 8 * k, Rnd(-300, 300));
            Wr<s32>(kLitOffsets + 8 * k + 4, Rnd(-300, 300));
        }
    }
    const s32 start = Rnd(2000, 2500), x = Rnd(-20, 60), y = Rnd(-3, 40);
    const u32 mask = static_cast<u32>(Pick({0x10000, 0x10000, 0x10000, 0x20000, 0x10040, 0x80000, 0,
                                            static_cast<int>(g_rng())}));
    Wr<s32>(kLitStart, start);
    const int bits = Pick({1, 8, 40, 100000}), bare = Pick({1, 8, 40, 100000});
    for (u32 k = 0; k < 48; ++k) {
        const u32 tile = static_cast<u32>(start + x + 228 * y + Rd<s32>(kLitOffsets + 8 * k));
        const u32 some = static_cast<u32>(g_rng());
        Wr<u32>(kLitTerrain + 4 * tile, OneIn(bits) ? some : some & ~mask);
        Wr<u32>(kLitObjects + 4 * tile,
                OneIn(3) ? 0 : kObjects + 0x40 * static_cast<u32>(OneIn(bare) ? Rnd(8, 15) : Rnd(0, 7)));
    }
    int width = Pick({3, 3, 1, 2, 6, 7, 8, Rnd(0, 8), 0, -1, static_cast<int>(0x80000000u)});
    int height = Pick({3, 3, 1, 2, 6, 7, Rnd(0, 7), 0, -1, static_cast<int>(0x80000000u), -Rnd(1, 0x7000)});
    if (width <= 0 && OneIn(2)) {
        height = Rnd(1, 0x300);
    }
    if (height == 7 && width > 6) {
        width = 6;
    }
    Terrain(x, y, width, height, static_cast<int>(mask));
}

using Parts = std::vector<std::pair<u32, u32>>;
void Pages(Parts &p, u32 from, u32 to)
{
    p.push_back({from & ~0xfffu, (to + 0xfff) & ~0xfffu});
}
Parts DayParts(s32 highest) // what the day's count may write
{
    Parts p{{0x782000, 0x783000}, {0x91e000, 0x91f000}, {0xda2000, 0xda3000}, {0xfea000, 0xfeb000}};
    Pages(p, Bld(-1, 0), Bld(std::max(highest, 0) + 2, 0));
    return p;
}

void RandomDay(s32 highest)
{
    const s32 favorite = OneIn(3) ? Pick({0x3c, 0x3c, 0x2c, 0x50, 0xcf, ABuildingType()}) : -1;
    for (s32 n = 0; n <= highest + 1; ++n) {
        RandomBuilding(n, favorite);
    }
    Fill(0x782880, 0x700);
    Fill(0x91eac0, 0x100);
    Fill(0xfeaeb0, 0x40);
    Wr<s32>(kLitHighest, highest);
    g_parts = DayParts(highest);
    Day();
}

void Random()
{
    Fill(kObjects, 0x400);
    for (u32 k = 0; k < 16; ++k) { // the bytes beside +0x18 say the opposite
        Wr<u32>(kObjects + 0x40 * k + 0x17, k < 8 ? 0x00000100u << (g_rng() & 7) : 0x01010001u);
    }
    for (int round = 0; round < 500; ++round) {
        static constexpr int kLayouts[4] = {0, 1, 0, 2};
        Layout(kLayouts[round / 25 % 4]);
        g_salt = static_cast<u32>(g_rng());
        RandomDay(Pick({0, -1, 1, 2, Rnd(1, 40), Rnd(1, 40), Rnd(1, 40), Rnd(20, 60), Rnd(20, 60)}));

        g_parts = {{0xda2000, 0xda3000}, {0x650000, 0x651000}};
        RandomSquare();
        RandomSquare();
        const u32 self = static_cast<u32>(g_rng());
        const s32 n = Pick({Rnd(0, 60), Rnd(0, g_buildings - 1), g_buildings - 1, -1});
        Farm(self, n);
        Wr<u16>(Bld(n, 6), static_cast<u16>(g_rng()));
        Wr<u16>(Bld(n, 8), static_cast<u16>(g_rng()));
        Ground(self, n);
        Fertile(self, static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(g_rng()),
                static_cast<int>(g_rng()));
    }
    // Every building there is room for.
    for (const int layout : {0, 1, 2, 2}) {
        Layout(layout);
        g_salt = static_cast<u32>(g_rng());
        RandomDay(g_buildings - 1);
    }
}

void RandomGoods()
{
    for (int round = 0; round < 160; ++round) {
        static constexpr int kLayouts[4] = {0, 1, 0, 2};
        Layout(kLayouts[round / 20 % 4]);
        const bool all = round % 20 == 0;
        const auto building = [](s32 n) {
            Wr<u8>(Bld(n, 0), static_cast<u8>(Pick({1, 1, 1, 0, 2, 3, 0x81})));
            Wr<s16>(Bld(n, 0x10), static_cast<s16>(Pick({0x35, 0x36, 0x37, 0x39, 0x85, 0x87, 0x88, 0x88, 0x88, 0xd4,
                                                         0x34, 0x38, 0x3a, 0x84, 0x86, 0x89, 0xd3, 0xd5, 0x0c, -1,
                                                         0x188, -0x8000, Rnd(0, 220)})));
            Wr<u32>(Bld(n, 0xec), static_cast<u32>(g_rng()));
            Wr<u32>(Bld(n, 0xf0), static_cast<u32>(g_rng()));
            Wr<u32>(Bld(n, 0xf4), static_cast<u32>(g_rng()));
            Wr<u32>(Bld(n, 0x110), static_cast<u32>(g_rng()));
            Wr<u32>(Bld(n, 0x114), static_cast<u32>(g_rng()));
        };
        const auto figure = [](s32 f) {
            Carrier(f, Pick({0, 0, 1, 1, 2, 0xff}), Pick({0x12, 0x12, 0x11, 0x13, 0, 0x92}),
                    Pick({Rnd(0, 40), Rnd(0, 40), Rnd(0, 40), Rnd(0, g_buildings - 1), g_buildings - 1, -1}),
                    Pick({0, 1, 0x100, 0x7fff, -1, Rnd(-0x8000, 0x7fff)}));
        };
        for (s32 n = all ? -1 : g_buildings; n <= g_buildings; ++n) { // also the one past the last
            building(n);
        }
        for (s32 f = all ? -1 : g_figures; f <= g_figures; ++f) {
            figure(f);
        }
        for (s32 n = -1; n <= 40; ++n) {
            building(n);
            building(Rnd(41, g_buildings - 1));
            figure(Rnd(0, g_figures));
        }
        const int quiet = Pick({0, 0, 1, 2});
        for (s32 f = g_figures - 8; f < g_figures; ++f) {
            figure(f);
        }
        if (quiet == 1) { // nobody carries anything: eax is where the first loop stopped
            for (s32 f = 0; f < g_figures; ++f) {
                Wr<u16>(Fig(f, 0x74), 0);
            }
        }
        Parts p{{0xda2000, 0xda3000}};
        Pages(p, Bld(-1, 0), Bld(g_buildings + 1, 0));
        g_parts = p;
        Incoming();
    }
    Layout(0);
}

} // namespace

int main()
{
    Begin(6);
    WriteJump(kFarmFn, reinterpret_cast<const void *>(&FakeFarm));
    WriteJump(kIsFarmFn, reinterpret_cast<const void *>(&FakeIsFarm));
    WriteJump(kGroundFn, reinterpret_cast<const void *>(&FakeGround));
    WriteJump(kFertileFn, reinterpret_cast<const void *>(&FakeFertile));
    WriteJump(kTerrainFn, reinterpret_cast<const void *>(&FakeTerrain));
    constexpr auto kOurs = ri::CalleeKind::kOurs;
    constexpr auto kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    constexpr auto T = ri::Conv::kThiscall;
    const std::vector<ri::Region> tile = {{0xda2418, 4}};
    g_functions = {
        {&zr::kIndustryDayCount, "industry_day", 0x491820, {0x57, 0xb9, 0x19, 0x00, 0x00, 0x00, 0x33, 0xc0}, C, 0, 154,
         {{0x91eac8, 100},
          {0x91eb58, 100},
          {0x782888, 884},
          {0x782bfc, 884},
          {0xfeaeb8, 20},
          {0xfeaed2, 2},
          {0xfeaee0, 2},
          {0x92e686, 2, 0x118, 4000},
          {0x92e700, 4, 0x118, 4000},
          {0xda2418, 4}},
         {{kOurs, 0x4a96b0}}},
        {&zr::kFarmOnFertileGround, "farm_fertile", 0x4a96b0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1}, T, 1, 4,
         tile, {{kTwice, 0x4a9680}, {kOurs, 0x4aa5d0}}},
        {&zr::kFootprintHasTerrain, "footprint_terrain", 0x4aa4f0, {0x8b, 0x44, 0x24, 0x08, 0x53, 0x55, 0x56, 0x8d}, C,
         5, 16, tile, {}},
        {&zr::kFootprintIsFertile, "footprint_fertile", 0x4aa5a0, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c}, T,
         4, 0, tile, {{kOurs, 0x4aa4f0}}},
        {&zr::kBuildingOnFertileGround, "building_fertile", 0x4aa5d0, {0x8b, 0x54, 0x24, 0x04, 0x6a, 0x03, 0x6a, 0x03},
         T, 1, 0, tile, {{kOurs, 0x4aa5a0}}},
        {&zr::kIncomingGoodsCount, "incoming_goods", 0x4e1250, {0xb8, 0x84, 0xe8, 0x92, 0x00, 0xb1, 0x01, 0x38}, C, 0,
         20, {{0x92e748, 4, 0x118, 4000}, {0x92e76c, 4, 0x118, 4000}}, {}}};
    CheckRegistrations();
    HandDay();
    HandGround();
    HandIncoming();
    Random();
    RandomGoods();
    return Finish();
}
