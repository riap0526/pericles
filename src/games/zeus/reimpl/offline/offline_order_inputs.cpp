// The offline comparison's inputs for the figures' routes, errands and targets (offline_order_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states have a few figures, buildings and companies in otherwise empty tables, the first and the last
// record of each among them, so that an end moved by one shows. A record's other bytes are at random, never 0, and what
// a function writes holds something else before the call. On a snapshot the state is the game's; the same records are
// laid over it (its own bytes kept but for the fields set here) and put back after each comparison.
//
// The functions check no number they read from a record, and follow the figures on a tile (+8) and the ones after a god
// (+0x5c) without a limit: every number given here is one of its table's, and no chain comes back to itself.
#include "games/zeus/reimpl/offline/offline_order_inputs.h"

#include "games/zeus/limit_tables.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using core::reimpl::offline::kNoThis;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kHighest = 0x91ebf8;
constexpr DWORD kFigures = 0xdbd788, kFigureSize = 0x184, kCurrent = 0xef57ec;
constexpr DWORD kArmies = 0xdb7b40, kArmySize = 0x9c;
constexpr DWORD kRoutes = 0xe7aec8, kRouteSize = 500, kOwners = 0xef4fe8;
constexpr int kLastBuilding = 3999, kLastFigure = 1999, kLastArmy = 99, kLastRoute = 999, kRow = 228;
constexpr DWORD kTiles = 228 * 228;

constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kTurn = 0xda2f88;
constexpr DWORD kMapEdges = 0xda2f90; // the first column and row, the last column and row, counted in the grid
constexpr DWORD kRowTile = 0xda24b0, kRowEnd = 0xda2840, kRowBegin = 0xda2bd0;
constexpr DWORD kGrid = 0xd0d878;     // word a tile: the first figure on it
constexpr DWORD kFree = 0x1053330;    // byte a tile: below 0 nobody can stand there
constexpr DWORD kWays = 0x105fe40;    // word a tile: the bits the searches for a way test
constexpr DWORD kTerrain = 0xcce128, kTerrainKind = 0xcb4b08, kTileBuilding = 0xd26e98, kStandCheck = 0x7cbdc8;
constexpr DWORD kTurnedTile = 0x5d855c; // dword a direction: what a figure of the kind 6 adds to its tile (0x411870)

constexpr DWORD kStats = 0x786068, kCompanyStats = 0x7851f8;
constexpr DWORD kMonsters = 0xfe43f0, kMonsterSize = 0x20, kGods = 0xef5dd8, kGodSize = 0x34, kAdventure = 0xffa450;
constexpr int kMonsterKinds = 18, kGodKinds = 14;
constexpr DWORD kStorages = 0x9214f8, kStorageSize = 0x10c, kGoodSkip = 0xfe94e0;
constexpr DWORD kTypeFlags = 0xef60b0, kModels = 0xfe5100, kModelObjects = 0xfe4638;
constexpr DWORD kPartBytes = 0x48; // a part of a model's layout: +8 which model it is
constexpr int kMostParts = 40;

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
int OneOf(Feed &f, const std::vector<int> &v)
{
    return v[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(v.size()) - 1))];
}
bool OneIn(Feed &f, int n) { return f.Rnd(1, n) == 1; }
// 0 .. most, each size (0, 1, 2 .. 3, 4 .. 7, ...) as likely.
int Spread(Feed &f, int most)
{
    int bits = 0;
    while (bits < 31 && (most >> bits) != 0) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    const int v = k == 0 ? 0 : static_cast<int>((1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1)));
    return v < most ? v : most;
}
s32 AnySize(Feed &f)
{
    const s32 v = Spread(f, 0x7fffffff);
    return OneIn(f, 2) ? v : -v;
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}

// The state's changes: committed as they are made; on a snapshot what was there is put back by Back().
class State {
public:
    explicit State(Feed &f) : f_(f), keep_(f.Snapshot()) {}
    void Keep(DWORD address, DWORD n)
    {
        if (keep_) {
            at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}});
        }
    }
    template <typename V> void Set(DWORD address, V v)
    {
        Keep(address, sizeof v);
        Put<V>(f_, address, v);
        f_.Commit(address, sizeof v);
    }
    // The same, put back by Back() in the synthetic states too.
    void Lend(DWORD address, s32 v)
    {
        at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + sizeof v}});
        Put<s32>(f_, address, v);
        f_.Commit(address, sizeof v);
    }
    void Byte(DWORD address, int v) { Set<u8>(address, static_cast<u8>(v)); }
    void Word(DWORD address, int v) { Set<s16>(address, static_cast<s16>(v)); }
    void Long(DWORD address, s32 v) { Set<s32>(address, v); }
    // Bytes at random, none of them 0.
    void Noise(DWORD address, DWORD n)
    {
        Keep(address, n);
        for (DWORD i = 0; i < n; ++i) {
            *f_.At<u8>(address + i) = static_cast<u8>(f_.Rnd(1, 255));
        }
        f_.Commit(address, n);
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
    bool keep_;
    std::vector<Part> at_;
};

// A field of a record, counted from where its table is now: a number past the game's own count is then right in the
// larger layout too.
DWORD Building(int b, DWORD field) { return Feed::Place(kBuildings) + static_cast<DWORD>(b) * kBuildingSize + field; }
DWORD Figure(int n, DWORD field) { return Feed::Place(kFigures) + static_cast<DWORD>(n) * kFigureSize + field; }
DWORD Army(int a, DWORD field) { return Feed::Place(kArmies) + static_cast<DWORD>(a) * kArmySize + field; }
DWORD Route(int r, DWORD place) { return Feed::Place(kRoutes) + static_cast<DWORD>(r) * kRouteSize + place; }
DWORD Owner(int r) { return Feed::Place(kOwners) + static_cast<DWORD>(r) * 2; }

// The number after the last figure's, in the layout the tables are in: the record behind the figures is the first
// route's.
int AfterLast() { return static_cast<int>(::zeus::kFigureTable.Count()); }

// A figure's number for a place the larger layout's renumbering leaves alone (a monster's +0x120, a follower's +0x5c,
// the record behind the figures, and fields that hold a figure's number only in some kinds): the number the record will
// have, the shift as limit_shift::Widest takes it (a multiple of 16). In the game's own layout the number itself. Not
// for the present figure 0xef57ec: the comparison renumbers that one itself.
int Renumbered(int n)
{
    const int count = static_cast<int>(::zeus::kFigureTable.Count());
    const int shift = (count - (kLastFigure + 1)) / 16 * 16;
    return n >= 1 && n <= kLastFigure ? n + shift : n;
}

// Everything a state is made with.
struct World {
    Feed &f;
    State s;
    std::vector<int> figures, buildings, companies, routes, tiles; // the records made: emptied before the next state
    int w = 0, h = 0, first = 0, cx = 0, cy = 0; // the map, and the place the state is around
    DWORD layout = 0;                            // memory for a model's layout

    explicit World(Feed &feed) : f(feed), s(feed) {}

    void Empty()
    {
        const auto wipe = [this](DWORD at, DWORD n) {
            std::memset(f.At<u8>(at), 0, n);
            f.Commit(at, n);
        };
        if (!f.Snapshot()) {
            for (int n : figures) {
                wipe(Figure(n, 0), kFigureSize);
            }
            for (int b : buildings) {
                wipe(Building(b, 0), kBuildingSize);
            }
            for (int a : companies) {
                wipe(Army(a, 0), kArmySize);
            }
            for (int r : routes) {
                wipe(Owner(r), 2);
            }
            for (int t : tiles) {
                wipe(kGrid + static_cast<DWORD>(t) * 2, 2);
            }
        }
        figures.clear();
        buildings.clear();
        companies.clear();
        routes.clear();
        tiles.clear();
    }

    int X(int spread) { return std::clamp(cx + f.Rnd(-spread, spread), 0, w - 1); }
    int Y(int spread) { return std::clamp(cy + f.Rnd(-spread, spread), 0, h - 1); }
    int Tile(int x, int y) const { return first + x + y * kRow; }

    bool Has(const std::vector<int> &v, int n) const { return std::find(v.begin(), v.end(), n) != v.end(); }
    // A number no record was made for yet: the last one, the first or any.
    int NewFigure()
    {
        for (;;) {
            const int n = OneIn(f, 12) ? kLastFigure : OneIn(f, 12) ? 1 : 1 + Spread(f, kLastFigure - 1);
            if (!Has(figures, n)) {
                return n;
            }
        }
    }
    int NewBuilding(int most)
    {
        for (int tries = 0; tries < 100; ++tries) {
            const int b = f.Rnd(1, most);
            if (!Has(buildings, b)) {
                return b;
            }
        }
        return most;
    }

    // A building with a road beside it, near the place the state is around.
    int House(int b, int type)
    {
        if (!f.Snapshot()) {
            s.Noise(Building(b, 0), kBuildingSize);
        }
        s.Byte(Building(b, 0), Choose(f, {1, 1, 1, 1, 1, 1, 0, 2}));
        s.Word(Building(b, 6), X(20));
        s.Word(Building(b, 8), Y(20));
        s.Word(Building(b, 0x10), type);
        s.Word(Building(b, 0x12), 0);
        s.Word(Building(b, 0x26), X(20));
        s.Word(Building(b, 0x28), Y(20));
        s.Word(Building(b, 0x2a), 0);
        s.Word(Building(b, 0x30), 0);
        s.Word(Building(b, 0x38), 0);
        s.Word(Building(b, 0x3a), 0);
        s.Word(Building(b, 0x4a), Choose(f, {0, 0, 0, 1, 0x100}));
        buildings.push_back(b);
        return b;
    }

    // A route for a figure: none (0 or below it), its own, or one that is another's by now.
    void GiveRoute(int n)
    {
        const int r = Choose(f, {0, 0, -1, -f.Rnd(1, 900), 1, kLastRoute, f.Rnd(1, kLastRoute), f.Rnd(1, kLastRoute),
                                 f.Rnd(1, kLastRoute), 1 + Spread(f, kLastRoute - 1)});
        s.Word(Figure(n, 0x3a), r);
        if (r > 0) {
            s.Word(Owner(r), Choose(f, {n, n, n, n, 0, f.Rnd(1, kLastFigure)}));
            routes.push_back(r);
        }
        if (r == 0 && OneIn(f, 3)) {
            s.Word(Owner(0), n); // no route has the number 0, whoever its place names
        }
    }

    // A figure near the place, alive mostly, with a home; no number in it names a record that is none.
    int Person(int n, int kind)
    {
        if (!f.Snapshot()) {
            s.Noise(Figure(n, 0), kFigureSize);
            s.Word(Figure(n, 8), 0);
            s.Word(Figure(n, 0x5c), 0);
        }
        const int x = X(20), y = Y(20);
        s.Byte(Figure(n, 0xa), kind);
        s.Byte(Figure(n, 0xb), f.Rnd(0, 15));
        s.Byte(Figure(n, 0xe), Choose(f, {1, 1, 1, 1, 1, 1, 1, 1, 0, 2}));
        s.Byte(Figure(n, 0x38), Choose(f, {f.Rnd(0, 30), f.Rnd(0, 30), 1, 1, 1, 4, 5, 0xa}));
        s.Byte(Figure(n, 0x65), OneIn(f, 8) ? f.Rnd(1, 255) : 0);
        if (!f.Snapshot()) {
            At(n, x, y);
        }
        else {
            s.Word(Figure(n, 0x14), x); // its tile stays the one it is listed on
            s.Word(Figure(n, 0x16), y);
        }
        s.Word(Figure(n, 0x5a), buildings.empty() ? 0 : OneOf(f, buildings));
        s.Word(Figure(n, 0x5e), buildings.empty() ? 0 : OneOf(f, buildings));
        s.Word(Figure(n, 0x60), 0);
        s.Word(Figure(n, 0x68), 0);
        s.Word(Figure(n, 0x82), 0);
        s.Word(Figure(n, 0x84), 0);
        s.Word(Figure(n, 0x120), 0);
        s.Long(Figure(n, 0x10c), Choose(f, {0, 0, 2, 0x80, static_cast<int>(f.Bits() & ~0x10u)}));
        s.Long(Figure(n, 0x128), 0);
        s.Long(Figure(n, 0x138), 0);
        GiveRoute(n);
        figures.push_back(n);
        return n;
    }
    void At(int n, int x, int y)
    {
        s.Word(Figure(n, 0x14), x);
        s.Word(Figure(n, 0x16), y);
        s.Long(Figure(n, 0x20), Tile(x, y));
    }
    void Alive(int n)
    {
        s.Byte(Figure(n, 0xe), 1);
        s.Byte(Figure(n, 0x38), Choose(f, {1, 2, 8, 9, 0x14}));
        s.Byte(Figure(n, 0x65), 0);
    }
};

// One of the six sizes a map has, in the middle of the grid; the state is around a place in it.
void Map(World &m)
{
    Feed &f = m.f;
    if (f.Snapshot()) {
        m.w = Get<s32>(f, kMapWidth);
        m.h = Get<s32>(f, kMapHeight);
        m.first = Get<s32>(f, kMapFirst);
        for (int tries = 0; tries < 200; ++tries) { // where a figure of the game's is
            const int n = f.Rnd(1, kLastFigure);
            m.cx = Get<s16>(f, Figure(n, 0x14));
            m.cy = Get<s16>(f, Figure(n, 0x16));
            if (Get<u8>(f, Figure(n, 0xe)) == 1 && m.cx > 0 && m.cy > 0 && m.cx < m.w && m.cy < m.h) {
                return;
            }
        }
        m.cx = m.w / 2;
        m.cy = m.h / 2;
        return;
    }
    m.w = m.h = Choose(f, {74, 110, 146, 174, 202, 226});
    const int edge = (kRow - m.w) / 2;
    m.first = edge * kRow + edge;
    m.s.Long(kMapWidth, m.w);
    m.s.Long(kMapHeight, m.h);
    m.s.Long(kMapFirst, m.first);
    m.s.Long(kMapFirst + 4, kRow - m.w);
    m.s.Long(kTurn, 2 * f.Rnd(0, 3));
    for (int k = 0; k < 4; ++k) {
        m.s.Long(kMapEdges + static_cast<DWORD>(k) * 4, k < 2 ? edge : edge + m.w - 1);
    }
    m.cx = f.Rnd(8, m.w - 9);
    m.cy = f.Rnd(8, m.h - 9);
}

// The ways: a piece of ground around the place, land on one side and water on the other, with holes in it. The bits
// are the ones the searches of these functions test (0x11d; 0x3c, or 2 on some terrain without a building).
void Ways(World &m)
{
    Feed &f = m.f;
    if (f.Snapshot()) {
        return;
    }
    std::memset(f.At<u8>(kWays), 0, kTiles * 2);
    const int holes = Choose(f, {0, 5, 20, 40}), shore = m.cx + f.Rnd(-12, 25);
    for (int y = std::max(0, m.cy - 22); y <= std::min(m.h - 1, m.cy + 22); ++y) {
        for (int x = std::max(0, m.cx - 22); x <= std::min(m.w - 1, m.cx + 22); ++x) {
            const DWORD t = static_cast<DWORD>(m.Tile(x, y));
            const int bits = f.Rnd(1, 100) <= holes ? Choose(f, {0, 0, 2, 0x40})
                             : x < shore            ? Choose(f, {1, 4, 0x100, 0x10, 0x11})
                             : x == shore           ? Choose(f, {4, 8})
                                                    : Choose(f, {0x20, 0x20, 2, 0x22});
            Put<u16>(f, kWays + t * 2, static_cast<u16>(bits));
            Put<u32>(f, kTerrain + t * 4, static_cast<u32>(Choose(f, {4, 0x10000, 0, 0x40, 0x10004})));
            Put<u16>(f, kTileBuilding + t * 2, static_cast<u16>(OneIn(f, 8) ? f.Rnd(1, 90) : 0));
        }
    }
    f.Commit(kWays, kTiles * 2);
    f.Commit(kTerrain, kTiles * 4);
    f.Commit(kTileBuilding, kTiles * 2);
}

// What figure_stat (0x4e1b20) answers: every figure type's row and the rows of the companies' kinds (14 dwords a row),
// and the dwords the kinds of the monsters of an adventure come from, which decide whether one can be fought.
void Stats(World &m)
{
    Feed &f = m.f;
    if (f.Snapshot()) {
        return;
    }
    for (DWORD at = kCompanyStats; at < kStats + 0x50 * 14 * 4; at += 4) {
        Put<s32>(f, at, Choose(f, {f.Rnd(0, 8), f.Rnd(5, 40), f.Rnd(5, 40), f.Rnd(-3, 90)}));
    }
    f.Commit(kCompanyStats, kStats + 0x50 * 14 * 4 - kCompanyStats);
    for (DWORD k = 0; k < 0x19; ++k) {
        Put<s32>(f, kAdventure + k * 4, f.Rnd(-1, 14));
    }
    f.Commit(kAdventure, 0x19 * 4);
}

// Now and then a company for a monster or a god, whose +0x6a goes back to 10 when somebody looks for them.
void Enlist(World &m, int n)
{
    Feed &f = m.f;
    if (f.Snapshot() || !OneIn(f, 6)) {
        return;
    }
    const int a = f.Rnd(1, kLastArmy);
    m.companies.push_back(a);
    m.s.Word(Figure(n, 0x60), a);
    m.s.Byte(Army(a, 0x69), OneIn(f, 4) ? 1 : 0);
    m.s.Byte(Army(a, 0x6a), Choose(f, {0xb, 0xb, 0xa, 0xc, 0xff}));
}

// The monsters' records and the figures they name: alive and of the record's kind, or not.
std::vector<int> Monsters(World &m, int hero, int spread)
{
    Feed &f = m.f;
    std::vector<int> all;
    const int hunters = f.Rnd(0, 2);
    std::vector<int> heroes;
    for (int k = 0; k < hunters; ++k) {
        heroes.push_back(m.Person(m.NewFigure(), Choose(f, {0x45, 0x45, 0x45, 0x43})));
    }
    const int kinds = Choose(f, {0, 1, 2, 4, 8, kMonsterKinds});
    for (int k = 0; k < kMonsterKinds; ++k) {
        const DWORD at = kMonsters + static_cast<DWORD>(k) * kMonsterSize;
        const int kind = OneIn(f, 6) ? f.Rnd(0, 17) : k;
        const bool some = f.Rnd(1, kMonsterKinds) <= kinds || (kinds != 0 && OneIn(f, 12) && k == kMonsterKinds - 1);
        const int more = OneIn(f, 40) ? std::numeric_limits<int>::max() : Choose(f, {0, 0, 1, 2, 3, 4, 5, -1, -7});
        m.s.Long(at, kind);
        m.s.Long(at + 0xc, more);
        for (int place = 0; place < 5; ++place) {
            const DWORD to = place == 0 ? at + 4 : at + 0xc + static_cast<DWORD>(place) * 4;
            if (!some || (place > 0 && place > more) || OneIn(f, 8)) {
                m.s.Long(to, 0);
                continue;
            }
            const int n = OneIn(f, 10) && !all.empty() ? OneOf(f, all)
                                                       : m.Person(m.NewFigure(), OneIn(f, 15) ? 0x43 : 0x44);
            m.s.Byte(Figure(n, 0xb), OneIn(f, 15) ? f.Rnd(0, 17) : kind);
            m.s.Word(Figure(n, 0x14), m.X(spread));
            m.s.Word(Figure(n, 0x16), m.Y(spread));
            const int one = heroes.empty() ? 0 : heroes.front(), two = heroes.empty() ? 0 : heroes.back();
            const int hunter = Choose(f, {0, 0, hero, one, two});
            m.s.Word(Figure(n, 0x120), Renumbered(hunter));
            Enlist(m, n);
            if (hunter != 0 && hunter != hero && OneIn(f, 2)) {
                m.s.Word(Figure(hunter, 0x82), n);
            }
            m.s.Long(to, n);
            all.push_back(n);
        }
    }
    return all;
}

// The gods' records and the figures they name; the ones in person near the place, on land or water.
void Gods(World &m)
{
    Feed &f = m.f;
    const int many = Choose(f, {0, 1, 2, 5, kGodKinds});
    for (int k = 0; k < kGodKinds; ++k) {
        const DWORD at = kGods + static_cast<DWORD>(k) * kGodSize;
        const bool here = f.Rnd(1, kGodKinds) <= many || (many != 0 && k <= 1 && OneIn(f, 2));
        m.s.Byte(at, here ? Choose(f, {1, 1, 1, 1, 1, 2}) : Choose(f, {0, 0, 1, 2}));
        m.s.Byte(at + 1, Choose(f, {1, 1, 0, 2}));
        m.s.Long(at + 0x14, k);
        m.s.Long(at + 0x24, AnySize(f));
        if (!here || OneIn(f, 8)) {
            m.s.Long(at + 0x18, 0);
            continue;
        }
        const int n = m.Person(m.NewFigure(), OneIn(f, 12) ? 0x45 : 0x43);
        Enlist(m, n);
        const int other = f.Rnd(0, kGodKinds - 1);
        const bool named = OneIn(f, 12); // the record names another god: its own record then says how to fight it
        m.s.Long(at + 0x14, named ? other : k);
        m.s.Byte(Figure(n, 0xb), named && !OneIn(f, 6) ? other : OneIn(f, 12) ? f.Rnd(0, 13) : k);
        if (OneIn(f, 3)) {
            m.s.Byte(Figure(n, 0x38), Choose(f, {4, 0x3d, 0x49, 0x0b, 0x3c, 0x48, 0x0a}));
        }
        const int around = Choose(f, {3, 8, 14, 16, 20});
        m.s.Word(Figure(n, 0x14), m.X(around));
        m.s.Word(Figure(n, 0x16), m.Y(around));
        m.s.Word(Figure(n, 0x24), m.X(20));
        m.s.Word(Figure(n, 0x26), m.Y(20));
        m.s.Long(at + 0x18, n);
    }
}

// Figures on a few tiles, each tile's one after another. Answers one of them, or one that is on no tile's list. The
// kind 6 is listed on the tile its direction adds (0x411870), unless its +0x16c is 0x12 or 0xd.
int Crowd(World &m)
{
    Feed &f = m.f;
    const DWORD turn = static_cast<DWORD>(Get<s32>(f, kTurn) / 2);
    const int turned = Get<s32>(f, kTurnedTile + turn * 4);
    const auto stands = [&](int n, int x, int y) { // at the tile (x, y) as it is listed
        m.At(n, x, y);
        if (Get<u8>(f, Figure(n, 0xa)) == 6) {
            const int event = Choose(f, {0x12, 0xd, 0xb, 0x11, 0});
            m.s.Byte(Figure(n, 0x16c), event);
            if (event != 0x12 && event != 0xd) {
                m.s.Long(Figure(n, 0x20), m.Tile(x, y) - turned);
            }
        }
    };
    std::vector<int> all;
    const int places = f.Rnd(1, 4);
    for (int p = 0; p < places; ++p) {
        const int x = p == 0 ? m.cx : m.X(3), y = p == 0 ? m.cy : m.Y(3), t = m.Tile(x, y);
        if (m.Has(m.tiles, t)) {
            continue;
        }
        int before = 0;
        for (int left = Choose(f, {0, 1, 2, 3, 5}); left > 0; --left) {
            const int n = m.Person(m.NewFigure(), Choose(f, {f.Rnd(1, 0x50), f.Rnd(6, 0x45), 6, 1}));
            stands(n, x, y);
            if (before == 0) {
                m.s.Word(kGrid + static_cast<DWORD>(t) * 2, n);
            }
            else {
                m.s.Word(Figure(before, 8), n);
            }
            before = n;
            all.push_back(n);
        }
        m.tiles.push_back(t);
    }
    if (all.empty() || OneIn(f, 6)) {
        const int n = m.Person(m.NewFigure(), Choose(f, {f.Rnd(1, 0x50), 6, 1}));
        stands(n, m.X(4), m.Y(4));
        if (OneIn(f, 3)) {
            m.s.Long(Figure(n, 0x20), -f.Rnd(1, 300)); // nowhere yet
        }
        return n;
    }
    return OneOf(f, all);
}

// Which tiles around the place a figure can stand on, when that is asked (0x4dc874 .. 0x4dc8c8).
void Standing(World &m)
{
    Feed &f = m.f;
    m.s.Byte(kStandCheck, Choose(f, {0, 0, 1, 1, 0x80}));
    for (int y = std::max(0, m.cy - 5); y <= std::min(m.h - 1, m.cy + 5); ++y) {
        for (int x = std::max(0, m.cx - 5); x <= std::min(m.w - 1, m.cx + 5); ++x) {
            const DWORD t = static_cast<DWORD>(m.Tile(x, y));
            m.s.Long(kTerrain + t * 4, Choose(f, {0, 4, 4, 0x1000000, 0x1000004, 0x40}));
            m.s.Byte(kTerrainKind + t, Choose(f, {0, 0, 1, 0x80}));
        }
    }
}

// A live figure of the game's, for the inputs on a snapshot as it is; 0 when there is none.
int Living(Feed &f)
{
    for (int tries = 0; tries < 3000; ++tries) {
        const int n = f.Rnd(1, kLastFigure);
        if (Get<u8>(f, Figure(n, 0xe)) == 1) {
            return n;
        }
    }
    return 0;
}

// A sanctuary (or another building laid out in parts, or one with no parts at all): its parts one after another, with
// a layout of the generator's own that has an altar (the model 2) or none.
int Sanctuary(World &m)
{
    Feed &f = m.f;
    const int type = Choose(f, {f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62), 0x75, f.Rnd(0x64, 0x72),
                                Choose(f, {8, 0x53, 0x63, 0x73, 0x76})});
    const int parts = Choose(f, {1, 2, 5, f.Rnd(3, kMostParts), f.Rnd(3, kMostParts)});
    const int main = Choose(f, {1, f.Rnd(1, 300), f.Rnd(1, kLastBuilding + 1 - parts), kLastBuilding + 1 - parts});
    const int altar = OneIn(f, 8) ? -1 : Choose(f, {f.Rnd(0, parts - 1), 0, parts - 1});
    for (int p = 0; p < kMostParts; ++p) {
        const DWORD at = m.layout + static_cast<DWORD>(p) * kPartBytes;
        for (DWORD o = 0; o < kPartBytes; o += 4) {
            Put<s32>(f, at + o, AnySize(f));
        }
        Put<s32>(f, at + 8, p == altar || (p > altar && altar >= 0 && OneIn(f, 6)) ? 2
                            : Choose(f, {0, 1, 3, 3, f.Rnd(3, 0xa3), 0xa4, -1, 1000, 1006, 1007}));
    }
    f.Commit(m.layout, kMostParts * kPartBytes);
    if (type >= 0x54 && type <= 0x75) {
        m.s.Lend(kModels + 0x270 + static_cast<DWORD>(type) * 4, static_cast<s32>(m.layout));
        m.s.Lend(kModels + 0x958 + static_cast<DWORD>(type) * 4, parts);
    }
    for (int p = 0; p < parts; ++p) {
        const int b = m.House(main + p, type);
        m.s.Word(Building(b, 0x12), p);
        m.s.Word(Building(b, 0x50), Choose(f, {0, 0, 1, 0x100}));
        m.s.Byte(Building(b, 0x9e), f.Rnd(0, 5));
        m.s.Byte(Building(b, 0x9f), Choose(f, {0, 0, 1, 2, 3}));
        m.s.Byte(Building(b, 0xa1), Choose(f, {0, 0, 0, 1, 2, -1, -2, 5, 127, -128}));
    }
    return main + f.Rnd(0, parts - 1);
}
// The table of methods of every model's object, as the game's start sets it: of the methods asked for (+0xac) the
// altar's (the model 2) says yes, the others' no.
void ModelObjects(Feed &f)
{
    for (DWORD k = 0; k < 170; ++k) {
        const DWORD at = kModelObjects + k * 16;
        Put<u32>(f, at, at == 0xfe5098 ? 0x5d9cc0 : 0x5d9ab0);
        Put<u32>(f, at + 4, 0x7777);
    }
    f.Commit(kModelObjects, 170 * 16);
}

// The number after the last figure's as the figure whose route is removed: the present figure 0xef57ec has it once every
// figure had its turn (0x4ded01). Its record's +0x3a is in the path of the route 0, which no figure ever has: 0 in the
// game, so nothing is written. A route's number there (a write behind the figures) is outside the domain.
int Behind(World &m, Input *in)
{
    Feed &f = m.f;
    const DWORD at = Figure(AfterLast(), 0x3a);
    const int r = OneIn(f, 8) ? f.Rnd(1, kLastRoute) : Choose(f, {0, 0, -1, -f.Rnd(1, 900)});
    m.s.Lend(at, static_cast<s32>((Get<u32>(f, at) & 0xffff0000u) | static_cast<u16>(r)));
    if (r > 0) {
        m.s.Word(Owner(r), OneIn(f, 2) ? AfterLast() : f.Rnd(1, kLastFigure));
        m.routes.push_back(r);
        in->inDomain = false;
    }
    return AfterLast();
}

// An animal for a hunter or a priest: which kind, ready or not, claimed by somebody or not.
int Animal(World &m, int owner)
{
    Feed &f = m.f;
    const int n = m.Person(m.NewFigure(), Choose(f, {0x31, 0x32, 0x31, 0x32, 0x4c, 0x4c, 0x30, 0x33}));
    m.s.Byte(Figure(n, 0xb), Choose(f, {2, 2, 3, 3, 1, 0}));
    m.s.Byte(Figure(n, 0x92), Choose(f, {0x63, 0x64, 0x65, 0xff, 0, 0x80}));
    m.s.Long(Figure(n, 0x138), Choose(f, {owner, owner, owner, 0, m.figures.front(), OneOf(f, m.figures)}));
    return n;
}

// Idle ones of the kind 8 (the actions 8 and 9, and any that is not 4 to 0xd), which another is sent instead of.
void Idle(World &m)
{
    Feed &f = m.f;
    for (int k = Choose(f, {0, 0, 1, 2, 4}); k > 0; --k) {
        const int n = m.Person(m.NewFigure(), OneIn(f, 6) ? 7 : 8);
        m.s.Byte(Figure(n, 0x38), Choose(f, {8, 9, 0xe, 3, 5, 0xa, 0xd, 0x14}));
    }
}

// One input for the function. On a snapshot, change false: the state as it is.
Input Make(World &m, OrderInput which, bool change)
{
    Feed &f = m.f;
    State &s = m.s;
    Input in;
    in.self = kNoThis;
    m.Empty();
    if (f.Snapshot() && !change) {
        switch (which) {
        case kOrderHeads:
        case kOrderCompanies: return in;
        case kOrderMonsterTile:
            in.args[0] = f.Rnd(0, Get<s32>(f, kMapWidth) - 1);
            in.args[1] = f.Rnd(0, Get<s32>(f, kMapHeight) - 1);
            return in;
        case kOrderRoute:
        case kOrderDirection:
        case kOrderMonster:
        case kOrderVendor:
        case kOrderTurnBack:
        case kOrderHome:
        case kOrderNibble:
        case kOrderMove:
        case kOrderAttack:
        case kOrderErrand:
            in.args[0] = Living(f);
            if (which == kOrderMove) {
                in.args[1] = f.Rnd(0, 6);
            }
            if (which == kOrderHome) {
                in.args[1] = f.Rnd(0, 20);
            }
            if (which == kOrderNibble) {
                in.args[1] = f.Rnd(0, 7);
                in.args[2] = f.Rnd(-15, 15);
            }
            return in;
        default: break;
        }
    }
    Map(m);

    // A few buildings, the last one among them at times; the highest number in use covers them.
    const bool last = OneIn(f, 10);
    const int highest = last ? kLastBuilding : f.Rnd(6, 60);
    if (!f.Snapshot()) {
        s.Long(kHighest, highest);
    }
    const auto houses = [&](int count, std::initializer_list<int> types) {
        for (int k = 0; k < count; ++k) {
            m.House(k == 0 && OneIn(f, 3) ? highest : m.NewBuilding(std::min(highest, 60)), Choose(f, types));
        }
    };
    if (which != kOrderAltar && which != kOrderAltarPart && which != kOrderCarrier && which != kOrderFire &&
        which != kOrderFree33 && which != kOrderErrand && which != kOrderAccepts) {
        houses(2, {0x23, 9, 0x2e, 0x39});
    }

    switch (which) {
    case kOrderRoute:
    case kOrderVendor:
    case kOrderTurnBack:
    case kOrderHome:
    case kOrderNibble: {
        if (which == kOrderRoute && OneIn(f, 10)) {
            in.args[0] = Behind(m, &in);
            return in;
        }
        const int n = m.Person(OneIn(f, 40) ? 0 : m.NewFigure(), f.Rnd(1, 0x2c));
        in.args[0] = n;
        const bool empty = OneIn(f, 2);
        for (DWORD k = 0; k < 5 && which == kOrderVendor; ++k) {
            s.Long(Figure(n, 0xc4 + k * 4), empty || !OneIn(f, 3) ? 0 : Choose(f, {1, 0x100, 0x10000, -1}));
        }
        if (which == kOrderTurnBack) {
            s.Word(0xfe9312, Choose(f, {0, 1, 0x100, -1}));
        }
        if (which == kOrderHome) {
            in.args[1] = Choose(f, {9, 0xe, f.Rnd(0, 255), AnySize(f)});
        }
        if (which == kOrderNibble) {
            s.Word(Figure(n, 0x5c), Choose(f, {static_cast<int>(f.Bits()), 0, -1, f.Rnd(0, 0xffff)}));
            in.args[1] = Choose(f, {f.Rnd(0, 3), f.Rnd(0, 3), f.Rnd(0, 3), f.Rnd(4, 9), f.Rnd(-3, 40)});
            in.args[2] = Choose(f, {f.Rnd(-16, 16), f.Rnd(-16, 16), 1, -1, AnySize(f)});
        }
        return in;
    }
    case kOrderDirection: {
        const int n = m.Person(m.NewFigure(), f.Rnd(1, 0x50));
        const int length = f.Rnd(0, kRouteSize - 1), r = Get<s16>(f, Figure(n, 0x3a));
        s.Word(Figure(n, 0x3e), length);
        const int place = Choose(f, {length, length - 1, length + 1, f.Rnd(0, length), 0}) & 0x1ff;
        s.Word(Figure(n, 0x3c), OneIn(f, 12) ? -1 : place); // below 0: the route before's last byte
        if (r > 0) {
            s.Noise(Route(r, 0), kRouteSize);
        }
        s.Word(Figure(n, 0x24), OneIn(f, 3) ? Get<s16>(f, Figure(n, 0x14)) : m.X(20));
        s.Word(Figure(n, 0x26), OneIn(f, 3) ? Get<s16>(f, Figure(n, 0x16)) : m.Y(20));
        in.args[0] = n;
        return in;
    }
    case kOrderMove:
    case kOrderPlace: {
        if (f.Snapshot()) { // the lists of the tiles are the game's
            in.args[0] = Living(f);
        }
        else {
            in.args[0] = Crowd(m);
            Standing(m);
        }
        const int n = in.args[0];
        if (which == kOrderPlace) {
            in.args[1] = m.X(3);
            in.args[2] = m.Y(3);
            if (OneIn(f, 8)) { // the low words are what counts
                in.args[1] |= f.Rnd(1, 9) << 16;
                in.args[2] |= f.Rnd(1, 9) << 16;
            }
            return in;
        }
        in.args[1] = Choose(f, {0, 1, 2, 5, f.Rnd(3, 30), -1});
        // The kind 6 is listed on a tile up to 229 before its own (0x411870): never at the map's first ones.
        const int least = Get<u8>(f, Figure(n, 0xa)) == 6 ? 6 : 0;
        int x = Choose(f, {m.X(3), m.X(3), m.w - 1, m.w, m.w + 1, least}) * 15 + f.Rnd(0, 14);
        int y = Choose(f, {m.Y(3), m.Y(3), m.h - 1, m.h, m.h + 1, least}) * 15 + f.Rnd(0, 14);
        if (least == 0 && OneIn(f, 8)) { // just below 0 is still the tile 0
            (OneIn(f, 2) ? x : y) = -f.Rnd(1, 14);
        }
        const int left = Choose(f, {0, 0, 1, 3, f.Rnd(2, 60)}), other = Choose(f, {0, 1, 2, f.Rnd(2, 60)});
        s.Byte(Figure(n, 0x1c), Choose(f, {0, 1, 2, 0xff, f.Rnd(0, 40)}));
        s.Word(Figure(n, 0x4a), x);
        s.Word(Figure(n, 0x4c), y);
        s.Word(Figure(n, 0x4e), std::max(0, x + f.Rnd(-60, 60)));
        s.Word(Figure(n, 0x50), std::max(0, y + f.Rnd(-60, 60)));
        s.Word(Figure(n, 0x52), OneIn(f, 12) ? -left : left);
        s.Word(Figure(n, 0x54), other);
        s.Word(Figure(n, 0x56), Choose(f, {0, -1, f.Rnd(-100, 100), f.Rnd(-100, 100)}));
        s.Byte(Figure(n, 0x58), Choose(f, {1, 2, 1, 2, 0, 3}));
        return in;
    }
    case kOrderHeads: {
        if (!f.Snapshot()) {
            // The rows of the map's diamond, or of made-up ends: rows with nothing in them too.
            const int half = m.w / 2;
            for (int y = 0; y < kRow; ++y) {
                const int in_ = std::abs(y - half), odd = OneIn(f, 20) ? f.Rnd(-3, 60) : 0;
                const int from = std::min(in_, m.w - 1), to = std::min(m.w - in_ + odd, m.w);
                s.Long(kRowBegin + static_cast<DWORD>(y) * 4, from);
                s.Long(kRowEnd + static_cast<DWORD>(y) * 4, to);
                s.Long(kRowTile + static_cast<DWORD>(y) * 4, m.Tile(from, std::min(y, m.h - 1)));
            }
            s.Long(kMapHeight, Choose(f, {m.h, m.h, m.h, m.cy + 1, m.cy, 1, 0, -1}));
            m.cx = std::clamp(m.cx, half - 6, half + 6);
        }
        if (!f.Snapshot()) {
            Crowd(m);
        }
        for (int n : m.figures) {
            if (OneIn(f, 2)) {
                s.Byte(Figure(n, 0xe), 0);
            }
        }
        for (int k = f.Snapshot() ? f.Rnd(1, 12) : 0; k > 0; --k) { // some of the game's own are gone
            const int n = Living(f);
            if (n != 0) {
                s.Byte(Figure(n, 0xe), 0);
            }
        }
        return in;
    }
    case kOrderNearTile: {
        const int n = m.Person(m.NewFigure(), f.Rnd(1, 0x50));
        in.args[0] = n;
        in.args[1] = OneIn(f, 6) ? Choose(f, {0, m.w - 1}) : m.X(2);
        in.args[2] = OneIn(f, 6) ? Choose(f, {0, m.h - 1}) : m.Y(2);
        if (!f.Snapshot()) {
            const int taken = Choose(f, {0, 50, 95, 100});
            for (int y = std::max(0, m.cy - 6); y <= std::min(m.h - 1, m.cy + 6); ++y) {
                for (int x = std::max(0, m.cx - 6); x <= std::min(m.w - 1, m.cx + 6); ++x) {
                    const int t = m.Tile(x, y);
                    const bool no = f.Rnd(1, 100) <= taken;
                    s.Byte(kFree + static_cast<DWORD>(t), no && OneIn(f, 2) ? -f.Rnd(1, 9) : f.Rnd(0, 5));
                    if (no && Get<u8>(f, kFree + static_cast<DWORD>(t)) < 0x80) {
                        s.Word(kGrid + static_cast<DWORD>(t) * 2, f.Rnd(1, kLastFigure));
                        m.tiles.push_back(t);
                    }
                }
            }
        }
        return in;
    }
    case kOrderUnlink: {
        const int n = Choose(f, {m.NewFigure(), m.NewFigure(), m.NewFigure(), m.NewFigure(), AfterLast(), 0});
        const int marked = Choose(f, {2, 2, 2, static_cast<int>(f.Bits() | 2u), static_cast<int>(f.Bits() & ~2u)});
        if (n >= 1 && n <= kLastFigure) {
            m.Person(n, f.Rnd(1, 0x50));
            s.Long(Figure(n, 0x10c), marked);
        }
        if (n == AfterLast()) {
            s.Long(Figure(n, 0x10c), marked);
        }
        for (int k = f.Rnd(0, 6); k > 0; --k) {
            const int p = m.Person(m.NewFigure(), f.Rnd(1, 0x50));
            s.Word(Figure(p, 0x82), Choose(f, {n, n, n, 0, 1, kLastFigure}));
        }
        if (OneIn(f, 4)) { // the record 0 and the one behind the figures are not looked at
            s.Word(Figure(0, 0x82), n);
            s.Word(Figure(AfterLast(), 0x82), Renumbered(n));
        }
        in.args[0] = n;
        return in;
    }
    case kOrderAttack: {
        const int n = m.Person(m.NewFigure(), Choose(f, {f.Rnd(0xb, 0xd), f.Rnd(1, 0x40), 0x33}));
        s.Word(Figure(n, 0x60), f.Rnd(0, kLastArmy));
        const int around = Choose(f, {2, 6, 20});
        for (int k = f.Rnd(0, 8); k > 0; --k) {
            const int t = m.Person(m.NewFigure(), Choose(f, {0x28, 0x29, 0x2a, 0x3f, 0x40, 0x3f, 0x27, 0x3e}));
            s.Word(Figure(t, 0x60), f.Rnd(0, 6));
            s.Word(Figure(t, 0x14), m.X(around));
            s.Word(Figure(t, 0x16), m.Y(around));
        }
        s.Word(Figure(n, 0x82), OneIn(f, 6) ? OneOf(f, m.figures) : 0);
        s.Long(kCurrent, OneIn(f, 2) ? n : OneOf(f, m.figures));
        in.args[0] = n;
        return in;
    }
    case kOrderMonster:
    case kOrderMonsterTile: {
        const int n = m.Person(m.NewFigure(), f.Rnd(1, 0x40));
        Monsters(m, n, Choose(f, {2, 8, 40}));
        in.args[0] = which == kOrderMonster ? n : m.X(20);
        in.args[1] = which == kOrderMonster ? 0 : m.Y(20);
        if (which == kOrderMonsterTile && OneIn(f, 25)) {
            const int away = std::numeric_limits<int>::min() + f.Rnd(0, 60); // the difference goes round
            in.args[f.Rnd(0, 1)] = OneIn(f, 2) ? away : AnySize(f);
        }
        return in;
    }
    case kOrderGod:
    case kOrderHero:
    case kOrderHeroOther:
    case kOrderHeroKinds: {
        const int n = m.Person(m.NewFigure(), 0x45);
        in.args[0] = n;
        s.Word(Figure(n, 0x14), m.X(2));
        s.Word(Figure(n, 0x16), m.Y(2));
        if (which == kOrderGod) {
            Gods(m);
            in.args[1] = Choose(f, {0xf, 0xf, 0xf, f.Rnd(0, 30), 0, -1});
            return in;
        }
        // The kinds its callers ask for: two of a hero's own and -1.
        static constexpr int kKinds[8][2] = {{0xb, 9}, {2, 0}, {7, 8},     {3, 0xa},
                                             {5, 1},   {4, 6}, {0xc, 0xe}, {0xd, 0xf}};
        const int hero = f.Rnd(0, 7);
        if (which != kOrderHeroKinds) {
            in.args[1] = kKinds[hero][0];
            in.args[2] = kKinds[hero][1];
            in.args[3] = OneIn(f, 4) ? f.Rnd(0, 17) : -1;
        }
        Monsters(m, n, Choose(f, {4, 13, 17, 40}));
        if (which != kOrderHero) {
            Gods(m);
            for (int k = f.Rnd(0, 3); k > 0; --k) {
                m.Person(m.NewFigure(), Choose(f, {0x28, 0x29, 0x2a}));
            }
        }
        return in;
    }
    case kOrderErrand: {
        const int n = m.Person(m.NewFigure(), 0x41);
        for (int k = f.Rnd(0, 2); k > 0; --k) { // herders, another priest: some of the animals are theirs
            m.Person(m.NewFigure(), Choose(f, {0x1e, 0x1f, 0x4c, 0x41}));
        }
        for (int k = Choose(f, {0, 0, 1, 2, 5}); k > 0; --k) {
            Animal(m, 0);
        }
        const bool storages = !OneIn(f, 3);
        for (int r = 1; r < 200 && !f.Snapshot(); ++r) {
            const DWORD at = kStorages + static_cast<DWORD>(r) * kStorageSize + 4;
            if (Get<s16>(f, at) != 0) {
                s.Word(at, 0);
            }
        }
        for (int k = 0; k < 4 && storages; ++k) {
            const int b = m.House(m.NewBuilding(60), Choose(f, {0x39, 0x39, 0x39, 0x3b, 9}));
            s.Word(Building(b, 0x56), Choose(f, {0xc80, 0xc80 - 0x18f, 0xc80 - 0x190, 0, f.Rnd(0, 0xc80)}));
            s.Word(kStorages + static_cast<DWORD>(Choose(f, {1, 199, f.Rnd(1, 199)})) * kStorageSize + 4, b);
        }
        in.args[0] = n;
        return in;
    }
    case kOrderAltar:
    case kOrderAltarPart: {
        const int home = Sanctuary(m);
        if (which == kOrderAltarPart) {
            in.args[0] = home;
            return in;
        }
        m.House(0, 0); // whose fields are changed when there is no altar
        const int n = m.Person(m.NewFigure(), 0x41);
        const int other = m.Person(m.NewFigure(), Choose(f, {0x4c, 0x4c, 0x31, 0x32}));
        s.Word(Figure(n, 0x5a), home);
        s.Byte(Figure(n, 0x38), Choose(f, {0xc, 0xb, 7, 8}));
        s.Long(Figure(n, 0x128), OneIn(f, 3) ? other : 0);
        s.Word(Figure(n, 0x82), OneIn(f, 3) ? 0 : other);
        in.args[0] = n;
        return in;
    }
    case kOrderCarrier: {
        for (DWORD t = 0; t < 0x100 && !f.Snapshot(); ++t) {
            Put<u8>(f, kTypeFlags + t, static_cast<u8>(OneIn(f, 12) ? f.Rnd(1, 255) : 0));
        }
        f.Commit(kTypeFlags, f.Snapshot() ? 0 : 0x100);
        for (DWORD at : {0xfe931eu, 0xfe9326u, 0xfe9328u}) {
            s.Word(at, OneIn(f, 6) ? Choose(f, {1, 0x100}) : 0);
        }
        houses(f.Rnd(1, 8), {0x23, 0x24, 0xd9, 0x23, 0x24, 0xd9, 0x22, 0xd6});
        const int n = m.Person(m.NewFigure(), Choose(f, {3, 0x25, 0x10}));
        for (int b : m.buildings) {
            s.Word(Building(b, 0x2a), OneIn(f, 3) ? Choose(f, {0, 1, kLastFigure}) : n);
        }
        const int home = m.NewBuilding(60);
        m.House(home, Choose(f, {0xd6, 0x39, 0x39}));
        s.Word(Figure(n, 0x5a), home);
        in.args[0] = n;
        return in;
    }
    case kOrderFire: {
        const int n = m.Person(m.NewFigure(), 8);
        s.Byte(Figure(n, 0x38), OneIn(f, 3) ? f.Rnd(3, 0xe) : Choose(f, {8, 9, 3, 0xe}));
        s.Byte(Figure(n, 0x6b), Choose(f, {0x12, 0x13, 0x14, 0x13, 0x13, 0xff, 0, 0x7f}));
        s.Byte(Figure(n, 0x80), f.Rnd(1, 9));
        s.Long(0x91ec44, Choose(f, {1, 1, 1, 1, 3, 0, -1}));
        Idle(m);
        const int around = Choose(f, {5, 24, 27, 60});
        const int count = Choose(f, {0, 1, 1, 2, 5});
        s.Long(0x91ec3c, count);
        s.Long(0x91ec38, AnySize(f));
        s.Long(0x91ec40, AnySize(f));
        for (int k = 0; k < count; ++k) {
            const int b = m.House(OneIn(f, 8) ? highest : m.NewBuilding(60), 5);
            s.Word(Building(b, 6), m.X(around));
            s.Word(Building(b, 8), m.Y(around));
            s.Word(Building(b, 0x20), OneIn(f, 10) ? 0 : 1);
            s.Word(Building(b, 0x4a), OneIn(f, 10) ? 0 : 1);
            s.Byte(Building(b, 0xcd), OneIn(f, 10) ? 1 : 0);
            s.Word(Building(b, 0x30), OneIn(f, 3) ? OneOf(f, m.figures) : 0);
            s.Word(0x91f1d0 + static_cast<DWORD>(k) * 2, b);
        }
        in.args[0] = n;
        return in;
    }
    case kOrderIntruder: {
        const int n = m.Person(m.NewFigure(), 8);
        s.Byte(Figure(n, 0x38), OneIn(f, 3) ? f.Rnd(3, 0xe) : Choose(f, {8, 9, 3, 0xe}));
        s.Byte(Figure(n, 0x80), Choose(f, {8, 9, 0xa, 9, 9, 0xff, 0, 0x7f}));
        s.Byte(Figure(n, 0x6b), f.Rnd(1, 9));
        s.Long(0xef57d4, Choose(f, {1, 1, 1, 1, 3, 0, -1}));
        Idle(m);
        for (int k = f.Rnd(0, 5); k > 0; --k) {
            const int t = m.Person(m.NewFigure(), Choose(f, {0x28, 0x29, 0x2a, 0x3b, 0x27}));
            s.Word(Figure(t, 0x84), OneIn(f, 6) ? n : 0);
        }
        in.args[0] = n;
        return in;
    }
    case kOrderFree33: {
        houses(4, {0x2e, 0x2e, 0x2e, 9});
        const int present =
            OneIn(f, 4) ? Behind(m, &in) : m.Person(m.NewFigure(), OneIn(f, 8) ? 0x33 : f.Rnd(1, 0x30));
        if (present == AfterLast()) { // whose home is read there too
            const DWORD home = Figure(present, 0x5a);
            s.Lend(home, static_cast<s32>((Get<u32>(f, home) & 0xffff0000u) |
                                          static_cast<u16>(OneIn(f, 2) ? 0 : OneOf(f, m.buildings))));
        }
        const int kind = Choose(f, {-1, -1, -1, 0, 0, 1, 1, 2, 2, 0x100, 0x101, -2, 0xfe});
        s.Long(kCurrent, present);
        const bool full = OneIn(f, 40) && kind >= -1 && kind <= 2;
        for (int k = full ? f.Rnd(299, 312) : Choose(f, {0, 1, 2, 5, 9}); k > 0; --k) {
            const int n = m.Person(m.NewFigure(), !full && OneIn(f, 10) ? 0x32 : 0x33);
            s.Byte(Figure(n, 0xb), OneIn(f, 6) ? 0xfe : kind >= 0 && !OneIn(f, 4) ? kind : f.Rnd(0, 2));
            if (full) {
                m.Alive(n);
                s.Byte(Figure(n, 0xb), std::max(kind, 0));
                continue;
            }
            s.Long(Figure(n, 0x138), Choose(f, {0, 0, Get<s16>(f, Figure(present, 0x5a)), OneOf(f, m.buildings),
                                                OneOf(f, m.buildings), OneOf(f, m.buildings)}));
            if (OneIn(f, 2)) { // somebody who goes for it
                const int p = m.Person(m.NewFigure(), OneIn(f, 4) ? 0x34 : 0x35);
                s.Word(Figure(p, 0x82), n);
            }
        }
        // The record behind the figures: 0x4e32c0 is called with its number.
        s.Long(Figure(AfterLast(), 0x10c), Choose(f, {0, 2, 3, static_cast<int>(f.Bits())}));
        for (int n : m.figures) {
            if (OneIn(f, 8)) {
                s.Word(Figure(n, 0x82), AfterLast());
            }
        }
        in.args[0] = m.X(6);
        in.args[1] = m.Y(6);
        in.args[2] = Choose(f, {1000, 60, f.Rnd(0, 40), f.Rnd(0, 12), 0, -1});
        in.args[3] = kind;
        in.args[4] = Choose(f, {0, 1, 1, 0x100, 0x101});
        return in;
    }
    case kOrderAccepts: {
        static constexpr int kTypes[] = {2, 0xe, 0xf, 0x1f, 0x21, 0x22, 0x29, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x32, 0x33,
                                         0x35, 0x36, 0x37, 0x4f, 0x50, 0x7a, 0x85, 0x87, 0xd3, 0xd6, 0xd8};
        constexpr int kTypeCount = static_cast<int>(sizeof kTypes / sizeof kTypes[0]);
        const int type = OneIn(f, 3) ? f.Rnd(0, 0xdc) : kTypes[f.Rnd(0, kTypeCount - 1)];
        const int b = m.House(OneIn(f, 8)    ? kLastBuilding
                              : OneIn(f, 25) ? 1
                                             : m.NewBuilding(OneIn(f, 2) ? 300 : kLastBuilding),
                              type);
        const int n = m.Person(m.NewFigure(), f.Rnd(1, 0x50));
        s.Byte(Building(b, 0x85), OneIn(f, 4) ? 1 : 0);
        s.Word(Building(b, 0x1c), OneIn(f, 4) ? 0 : f.Rnd(1, 90));
        s.Byte(Figure(n, 0xb), Choose(f, {f.Rnd(0, 13), f.Rnd(0, 13), f.Rnd(0, 13), 14, 0xff}));
        s.Byte(kTypeFlags + static_cast<DWORD>(type), OneIn(f, 6) ? Choose(f, {1, 0x80}) : 0);
        in.args[0] = n;
        in.args[1] = b;
        return in;
    }
    case kOrderOwned:
    case kOrderReady: {
        const int n = m.Person(m.NewFigure(), Choose(f, {0x1e, 0x1e, 0x1f, 0x4c, 0x2f}));
        std::vector<int> animals;
        for (int k = Choose(f, {0, 1, 2, 5, 9}); k > 0; --k) {
            animals.push_back(Animal(m, n));
        }
        if (which == kOrderOwned) {
            const int kind = Get<u8>(f, Figure(n, 0xa));
            const int from = animals.empty() || OneIn(f, 4)
                                 ? Choose(f, {0, kLastFigure, kLastFigure - 1, -1, f.Rnd(1, kLastFigure)})
                                 : OneOf(f, animals) - f.Rnd(0, 1);
            s.Long(Figure(n, 0x164), kind == 0x1e || kind == 0x1f ? from : Renumbered(from));
            if (OneIn(f, 12)) {
                s.Long(Figure(n, 0x164), AfterLast() - f.Rnd(0, 1));
            }
        }
        in.args[0] = n;
        return in;
    }
    case kOrderCompanies: {
        for (int k = 0; k < 10; ++k) {
            m.Person(m.NewFigure(), Choose(f, {0xb, 0xc, 0xd}));
            s.Byte(Figure(m.figures.back(), 0x38), Choose(f, {3, 4, 5, 0xc, 1, 8}));
            s.Byte(Figure(m.figures.back(), 0x63), Choose(f, {0, 0, 1}));
        }
        if (!f.Snapshot()) {
            for (int a = 0; a <= 22; ++a) {
                s.Byte(Army(a, 0), 0);
            }
        }
        s.Byte(Figure(0, 0x38), OneIn(f, 4) ? 5 : 0); // a place without a man is the figure 0, which is looked at too
        s.Long(0xfeb084, Choose(f, {1, 1, 1, 0, -1, 0x100}));
        s.Long(0xef57d4, Choose(f, {1, 0, 0, -1, 7}));
        for (int k = Choose(f, {0, 1, 1, 2, 5, 12}); k > 0; --k) {
            const int a = Choose(f, {1, 20, 21, 0, f.Rnd(1, 20), f.Rnd(1, 20), f.Rnd(1, 20)});
            if (!f.Snapshot()) {
                s.Noise(Army(a, 0), kArmySize);
                m.companies.push_back(a);
            }
            s.Byte(Army(a, 0), Choose(f, {1, 1, 1, 1, 1, 2}));
            for (DWORD p = 0; p < 8; ++p) {
                s.Word(Army(a, 8 + p * 2), OneIn(f, 3) ? 0 : OneOf(f, m.figures));
            }
            s.Word(Army(a, 0x2a), Choose(f, {4, 4, 4, 3, 0x104}));
            for (DWORD o : {0x50u, 0x5cu, 0x5eu, 0x64u}) {
                s.Word(Army(a, o), Choose(f, {0, 1, 2, 0x100, -1}));
            }
            s.Byte(Army(a, 0x66), OneIn(f, 4) ? 1 : 0);
            s.Byte(Army(a, 0x73), OneIn(f, 4) ? 1 : 0);
            s.Byte(Army(a, 0x93), OneIn(f, 3) ? 0 : 1);
        }
        return in;
    }
    case kOrderSoldiers: {
        const int n = m.Person(m.NewFigure(), 0x43);
        const int god = Choose(f, {4, 5, 4, 5, 6, 0xa, 0, 7});
        s.Byte(Figure(n, 0xb), god);
        s.Byte(kGods + static_cast<DWORD>(god) * kGodSize, OneIn(f, 8) ? Choose(f, {0, 2}) : 1);
        s.Byte(kGods + static_cast<DWORD>(god) * kGodSize + 1, OneIn(f, 8) ? Choose(f, {0, 2}) : 1);
        s.Long(Figure(n, 0x10c), OneIn(f, 4) ? 0xef : 0x10);
        int before = n;
        s.Word(Figure(n, 0x5c), 0);
        for (int k = Choose(f, {0, 1, 2, 4}); k > 0; --k) { // the ones that follow it, one after another
            const int p = m.Person(m.NewFigure(), f.Rnd(0x3f, 0x4c));
            s.Byte(Figure(p, 0xb), Choose(f, {0x44, 3, 0x43}));
            s.Word(Figure(p, 0x68), n);
            s.Word(Figure(p, 0x5c), 0);
            s.Word(Figure(before, 0x5c), Renumbered(p));
            before = p;
        }
        for (int k = Choose(f, {0, 1, 3, 8}); k > 0; --k) {
            const int a = OneIn(f, 5) ? 0 : Choose(f, {1, kLastArmy, f.Rnd(1, kLastArmy)});
            const int p = m.Person(m.NewFigure(), OneIn(f, 6) ? 0x28 : 0x29);
            s.Word(Figure(p, 0x60), a);
            if (!f.Snapshot()) {
                m.companies.push_back(a);
            }
            s.Byte(Army(a, 0x6a), Choose(f, {4, 0xa, 4, 0xa, 5}));
            s.Word(Army(a, 0x54), f.Rnd(1, 99) + (OneIn(f, 2) ? 0x300 : 0));
            s.Word(Army(a, 0x56), f.Rnd(1, 99) + (OneIn(f, 2) ? 0x300 : 0));
            s.Byte(Army(a, 0x66), 0);
            if (!f.Snapshot()) { // beside the two bytes
                s.Byte(Army(a, 0x67), f.Rnd(0, 0xff));
                s.Byte(Army(a, 0x6b), f.Rnd(0, 0xff));
            }
        }
        in.args[0] = n;
        return in;
    }
    }
    return in;
}

// How many inputs share one ground and one set of numbers (0: neither is needed).
bool NeedsWays(OrderInput which)
{
    return which == kOrderGod || which == kOrderHeroOther || which == kOrderHeroKinds || which == kOrderIntruder ||
           which == kOrderFree33;
}

} // namespace

void OrderSynthetic(Feed &f, OrderInput which)
{
    World m(f);
    m.layout = which == kOrderAltar || which == kOrderAltarPart ? f.Scratch(kMostParts * kPartBytes) : 0;
    if (m.layout != 0) {
        ModelObjects(f);
    }
    if (which == kOrderErrand) {
        for (DWORD g = 0; g < 9; ++g) {
            Put<s32>(f, kGoodSkip + g * 4, OneIn(f, 2) ? 1 : 0);
        }
        f.Commit(kGoodSkip, 36);
    }
    Stats(m);
    const int count = (NeedsWays(which) ? 2500 : 4000) * f.Scale();
    for (int i = 0; i < count; ++i) {
        const Input in = Make(m, which, true);
        if (i % 20 == 0) {
            Stats(m);
        }
        if (NeedsWays(which)) {
            Ways(m);
        }
        const bool ok = f.Compare(in);
        m.s.Back();
        if (!ok) {
            return;
        }
    }
}

// On a snapshot: the inputs on the state as it is first, then with records laid over it.
void OrderReal(Feed &f, OrderInput which)
{
    World m(f);
    m.layout = which == kOrderAltar || which == kOrderAltarPart ? f.Scratch(kMostParts * kPartBytes) : 0;
    const int count = (NeedsWays(which) ? 150 : 300) * f.Scale();
    for (int i = 0; i < count; ++i) {
        const Input in = Make(m, which, i % 3 != 0);
        const bool ok = f.Compare(in);
        m.s.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
