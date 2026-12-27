// The offline comparison's inputs for where an agora's buyers go (offline_market_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states have a shop, the agora it is a part of, a few storages and a few makers of armament in otherwise
// empty tables, the first and the last record of each and the one after the highest among them, so that an end moved
// by one shows; two have as many candidates as a row has room for. The places are around a small piece of ground with
// ways, or the distances are given as they are, on both sides of every number the function compares with. A record's
// other bytes are at random, never 0, and what the function writes holds something else before the call. On a snapshot
// the state is the game's but for a few fields, put back after each comparison.
//
// The function checks no number it reads: every building's number given here is one of the table's, every place beside
// a road is on the map, and the slot is one of the 27 rows'.
#include "games/zeus/reimpl/offline/offline_market_inputs.h"

#include "games/zeus/limit_tables.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <numeric>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kHighest = 0x91ebf8;
constexpr int kLastBuilding = 3999, kRow = 228;
constexpr DWORD kTiles = 228 * 228;
constexpr DWORD kStorages = 0x9214f8, kStorageSize = 0x10c, kLastStorage = 0x91ebf0;
constexpr int kStorageCount = 200;
constexpr DWORD kChosen = 0xa3fd58, kTileMatrix = 0xa3fdc4, kBuildingMatrix = 0xaa9544, kCounts = 0xb12cc4;
constexpr DWORD kMatrixRow = 16000; // bytes, in the game's own layout
constexpr int kRows = 27;
constexpr DWORD kForbidden = 0xfe94e0, kGoodKind = 0x1607ec4, kGoodKindSize = 0x60, kFreeFood = 0x902c0c;
constexpr DWORD kFoodCount = 0x10dfda8, kFoods = 0x10dfdac; // the city's goods in play, which 0x40d840 looks through
constexpr int kFoodPlaces = 36, kLastGood = 35;
constexpr DWORD kScienceMode = 0x6aa4e0, kScienceWord = 0x902bb0; // what 0x4200f0 answers from
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80;
constexpr DWORD kWays = 0x105fe40;       // word a tile: the search goes where one of the bits 0x10c is
constexpr DWORD kDistances = 0x1079460;  // dword a tile
constexpr DWORD kSearches = 0x102d1c4, kLastDistance = 0xf13958;
constexpr DWORD kStock = 0x56;           // of a building: words

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
bool OneIn(Feed &f, int n) { return f.Rnd(1, n) == 1; }
// 1 .. most, each size (1, 2 .. 3, 4 .. 7, ...) as likely.
int Spread(Feed &f, int most)
{
    int bits = 0;
    while (bits < 31 && (most >> bits) != 0) {
        ++bits;
    }
    const int k = f.Rnd(1, bits);
    const int v = static_cast<int>((1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1)));
    return v < most ? v : most;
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

// A field of a building, counted from where the table is now: right in the larger layout too.
DWORD Building(int b, DWORD field) { return Feed::Place(kBuildings) + static_cast<DWORD>(b) * kBuildingSize + field; }
DWORD Stock(int b, int slot) { return Building(b, kStock + static_cast<DWORD>(slot * 2)); }
DWORD Storage(int n, DWORD field) { return kStorages + static_cast<DWORD>(n) * kStorageSize + field; }
// A cell of a matrix: each row lies where the larger layout put it.
DWORD Cell(DWORD matrix, int row, int index)
{
    return Feed::Place(matrix + static_cast<DWORD>(row) * kMatrixRow) + static_cast<DWORD>(index) * 4;
}
DWORD Good(DWORD table, int good, DWORD size) { return table + static_cast<DWORD>(good) * size; }

struct Spot {
    int x, y;
};

// Everything a synthetic state is made with.
struct World {
    Feed &f;
    State s;
    int w = 0, first = 0, cx = 0, cy = 0; // the map, and the middle of its piece of ground
    std::vector<Spot> spots;              // places beside a road, a few that no way leads to
    std::vector<int> spaces;              // the storages' spaces, in chains of 15: they stay for the world's scenes
    std::vector<int> made, records;       // the buildings and storage records of the scene: emptied before the next

    explicit World(Feed &feed) : f(feed), s(feed) {}

    int Tile(const Spot &p) const { return first + p.x + p.y * kRow; }
    static bool Has(const std::vector<int> &v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); }
    void Wipe(DWORD at, DWORD n)
    {
        std::memset(f.At<u8>(at), 0, n);
        f.Commit(at, n);
    }
    void EmptyScene()
    {
        for (int b : made) {
            Wipe(Building(b, 0), kBuildingSize);
        }
        for (int n : records) {
            Wipe(Storage(n, 0), kStorageSize);
        }
        made.clear();
        records.clear();
    }
    // A number no record was made for yet, 1 .. most, each size as likely.
    int New(int most)
    {
        for (int tries = 0; tries < 200; ++tries) {
            const int b = OneIn(f, 12) ? most : Spread(f, most);
            if (!Has(made, b) && !Has(spaces, b)) {
                return b;
            }
        }
        for (int b = kLastBuilding;; --b) {
            if (!Has(made, b) && !Has(spaces, b)) {
                return b;
            }
        }
    }
    // A building that nothing speaks against: in use, a road, a way in, on its own.
    void Make(int b, int type)
    {
        s.Noise(Building(b, 0), kBuildingSize);
        s.Byte(Building(b, 0), 1);
        s.Word(Building(b, 0x10), type);
        s.Word(Building(b, 0x20), Choose(f, {1, 1, 12, 0x100, 32767}));
        const Spot &p = spots[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(spots.size()) - 1))];
        s.Word(Building(b, 0x26), p.x);
        s.Word(Building(b, 0x28), p.y);
        s.Word(Building(b, 0x38), Choose(f, {0, 0, 0, -1, -300}));
        s.Word(Building(b, 0x3a), 0);
        made.push_back(b);
    }
};

// One of the six sizes a map has; a piece of ground around a place in it, with holes, and nothing else to go on. The
// spots: in the ground, two of them side by side with the first, and some in a corner no way leads to.
void Ground(World &m)
{
    Feed &f = m.f;
    m.w = Choose(f, {74, 110, 146, 174, 202, 226});
    const int edge = (kRow - m.w) / 2;
    m.first = edge * kRow + edge;
    m.s.Long(kMapWidth, m.w);
    m.s.Long(kMapHeight, m.w);
    m.s.Long(kMapFirst, m.first);
    m.cx = f.Rnd(26, m.w - 27);
    m.cy = f.Rnd(26, m.w - 27);
    std::memset(f.At<u8>(kWays), 0, kTiles * 2);
    const int holes = Choose(f, {0, 5, 20, 40});
    for (int y = m.cy - 20; y <= m.cy + 20; ++y) {
        for (int x = m.cx - 20; x <= m.cx + 20; ++x) {
            const int bits = f.Rnd(1, 100) <= holes ? Choose(f, {0, 2, 0x20, 0xfef3}) : Choose(f, {4, 8, 0x100, 0x10c});
            Put<u16>(f, kWays + static_cast<DWORD>(m.Tile({x, y})) * 2, static_cast<u16>(bits));
        }
    }
    f.Commit(kWays, kTiles * 2);
    m.spots.clear();
    for (int k = 0; k < 6; ++k) {
        m.spots.push_back({m.cx + f.Rnd(-19, 19), m.cy + f.Rnd(-19, 19)});
    }
    m.spots.push_back({m.spots[0].x + 1, m.spots[0].y});
    m.spots.push_back({m.spots[0].x, m.spots[0].y + 1});
    m.spots.push_back({f.Rnd(1, 3), f.Rnd(1, 3)});
    m.spots.push_back({m.w - f.Rnd(2, 4), f.Rnd(1, 3)});
}

// What the function clears and writes holds something before the call: some cells of every row, the first and the last
// it has room for among them, the counts, the choices, the last distance.
void Dirt(World &m)
{
    Feed &f = m.f;
    const int last = static_cast<int>(::zeus::kBuildingTable.Count()) - 1;
    for (int r = 0; r < kRows; ++r) {
        for (DWORD matrix : {kTileMatrix, kBuildingMatrix}) {
            for (int index : {0, 1, f.Rnd(2, last - 1), last}) {
                m.s.Long(Cell(matrix, r, index), f.Rnd(1, kLastBuilding));
            }
        }
        m.s.Long(kCounts + static_cast<DWORD>(r) * 4, f.Rnd(1, 9));
        m.s.Long(kChosen + static_cast<DWORD>(r) * 4, f.Rnd(1, kLastBuilding));
    }
    m.s.Long(kLastDistance, f.Rnd(300, 900));
    m.s.Long(kLastDistance + 4, f.Rnd(300, 900));
    m.s.Long(kSearches, static_cast<s32>(f.Bits()));
}

// Four chains of 15 spaces with a few goods; one of them ends too soon, for the 8 spaces or for the 15.
void Spaces(World &m)
{
    Feed &f = m.f;
    for (int b : m.spaces) {
        m.Wipe(Building(b, 0), kBuildingSize);
    }
    m.spaces.clear();
    std::vector<int> v;
    while (v.size() < 60) { // the small numbers are left for the storages
        const int b = f.Rnd(100, kLastBuilding - 1);
        if (!World::Has(v, b) && !World::Has(m.made, b)) {
            v.push_back(b);
        }
    }
    m.spaces = v;
    for (int k = 0; k < 60; ++k) {
        const int b = v[static_cast<std::size_t>(k)];
        m.s.Noise(Building(b, 0), kBuildingSize);
        m.s.Word(Building(b, 0x10), 0x3b);
        m.s.Word(Building(b, 0x26), m.spots[0].x);
        m.s.Word(Building(b, 0x28), m.spots[0].y);
        m.s.Word(Building(b, 0x38), 0);
        m.s.Word(Building(b, 0x3a), k % 15 == 14 ? 0 : v[static_cast<std::size_t>(k) + 1]);
    }
    m.s.Word(Building(v[static_cast<std::size_t>(45 + Choose(f, {6, 7, 13}))], 0x3a), Choose(f, {0, -1}));
}
// The good a slot is for, as the table at 0x40f5e0 has it.
int GoodOf(int slot)
{
    static constexpr int kGoodOf[] = {7,    6,    5,   4,    3,  1,  2,  8,   0x15, 0x14,
                                      0xe, 0x12, -1, -1, -1, 0xf, -1, -1, -1, 0x16};
    return slot >= 0 && slot < 0x14 ? kGoodOf[slot] : -1;
}
void FillSpaces(World &m, int slot)
{
    Feed &f = m.f;
    const int wanted = GoodOf(slot);
    for (int b : m.spaces) {
        m.s.Word(Building(b, 0x12), Choose(f, {f.Rnd(1, 8), f.Rnd(1, 8), f.Rnd(1, 8), f.Rnd(1, 8), 0, wanted, wanted,
                                               f.Rnd(9, 0x17), -1}));
        m.s.Word(Building(b, 0x3c), Choose(f, {100, 400, 1, 1, 0, -1, 100}));
    }
}

// A building's stocks: the numbers the function and what it calls compare with, and as often one that is just enough
// or just not, with hardly anything else.
void Stocks(World &m, int b, int slot)
{
    Feed &f = m.f;
    const bool cap = OneIn(f, 2);
    for (int k = -1; k <= 0x13; ++k) {
        m.s.Word(Stock(b, k), cap ? Choose(f, {0, 0, 1})
                                  : Choose(f, {0, 0, 1, 99, 199, 200, 299, 300, 399, 400, 599, 600, -1,
                                               f.Rnd(0, 700)}));
    }
    if (cap) {
        m.s.Word(Stock(b, f.Rnd(0, 7)), Choose(f, {19999, 19999, 20000, 20001, 19998, 32767}));
    }
    for (int k : {slot, 0xf, 0x13}) {
        if (OneIn(f, 3)) {
            m.s.Word(Stock(b, k), Choose(f, {19999, 20000, 19999, 20000, 32767, -32768}));
        }
    }
}

int Near(Feed &f)
{
    return Choose(f, {0, 0, 0, 0, 1, -1, f.Rnd(-38, 38), f.Rnd(-38, 38), f.Rnd(-38, 38), f.Rnd(-38, 38), 39, -39, 39,
                      -39, 40, -40, f.Rnd(-300, 300)});
}

// A storage record: what to do with each good, from the place before the good 0 on.
void Settings(World &m, int n)
{
    Feed &f = m.f;
    m.s.Noise(Storage(n, 0), kStorageSize);
    m.s.Word(Storage(n, 4), 0);
    for (int g = -1; g <= kLastGood; ++g) {
        m.s.Byte(Storage(n, 0xa) + static_cast<DWORD>(g), Choose(f, {0, 1, 2, 3, 8, 7, 9, 9, 0x89, 10}));
        m.s.Byte(Storage(n, 0xc4) + static_cast<DWORD>(g), Choose(f, {0, 1, 2, 3, 8, 9, 7, 7, 0x87, 6}));
    }
    m.records.push_back(n);
}

// Something wrong with a candidate now and then: not in use, no road, no way in, another road network.
void Faults(World &m, int b, int network)
{
    Feed &f = m.f;
    if (OneIn(f, 10)) {
        m.s.Byte(Building(b, 0), Choose(f, {0, 2, 0xff}));
    }
    if (OneIn(f, 10)) {
        m.s.Byte(Building(b, 0x44), 0);
    }
    if (OneIn(f, 8)) {
        m.s.Word(Building(b, 0x20), Choose(f, {0, 0, -1, -32768}));
    }
    m.s.Byte(Building(b, 0x14), OneIn(f, 8) ? network ^ Choose(f, {1, 0x80}) : network);
}
// Its first part, a building of another kind: of the type 0x3c, in whose place its +0x3a counts, or not.
void Parent(World &m, int b)
{
    Feed &f = m.f;
    if (!OneIn(f, 3)) {
        return;
    }
    const int p = m.New(kLastBuilding);
    m.Make(p, Choose(f, {0x3c, 0x3c, 0x3c, 0x3b, 0x3d, 0x13c}));
    m.s.Word(Building(p, 0x3a), Choose(f, {f.Rnd(1, kLastBuilding), f.Rnd(1, kLastBuilding), 0, -1}));
    m.s.Word(Building(b, 0x38), p);
}

// The tables of the goods and the switches.
void Goods(World &m)
{
    Feed &f = m.f;
    const int wrong = Choose(f, {0, 0, 0, 1, 2, 5});
    for (int g = -1; g <= kLastGood; ++g) {
        m.s.Long(Good(kForbidden, g, 4), f.Rnd(1, 10) <= wrong ? Choose(f, {1, -1, 0x100, 0x10000}) : 0);
    }
    for (int g = 0; g <= kLastGood; ++g) {
        m.s.Long(Good(kGoodKind, g, kGoodKindSize), OneIn(f, 5) ? Choose(f, {0, 4, 6, 0x105}) : 5);
    }
    m.s.Long(kFreeFood, OneIn(f, 10) ? Choose(f, {1, 0x100, -1}) : 0);
    m.s.Long(kScienceMode, Choose(f, {1, 1, 1, 0, 2}));
    m.s.Word(kScienceWord, Choose(f, {1, 1, 1, 0, 0x101}));
    const int zeros = Choose(f, {0, 0, 30, 70});
    for (int i = 0; i < kFoodPlaces; ++i) {
        m.s.Long(kFoods + static_cast<DWORD>(i) * 4,
                 f.Rnd(1, 100) <= zeros ? 0 : Choose(f, {f.Rnd(1, 8), f.Rnd(1, 8), f.Rnd(1, 0x16), 0x17}));
    }
    m.s.Long(kFoodCount, Choose(f, {0, 1, 2, 3, 4, 5, 8, kFoodPlaces}));
}

struct Call {
    int mode, slot;
};
// The six rows the call sites give, the other slots of the mode 1 (12 .. 14, 16 .. 18 and 20 .. 26 have no good), the
// modes past 2; the bits above the mode's byte are not looked at.
Call CallOf(Feed &f)
{
    static constexpr Call kGame[] = {{0, 0}, {1, 8}, {1, 9}, {1, 0xa}, {1, 0xb}, {2, 0xf}};
    Call c;
    switch (f.Rnd(0, 9)) {
    case 0:
    case 1:
    case 2: c = kGame[f.Rnd(0, 5)]; break;
    case 3: c = kGame[0]; break;
    case 4:
    case 5: c = kGame[5]; break;
    case 6:
    case 7: c = {1, f.Rnd(0, 0x13)}; break;
    case 8: c = {1, f.Rnd(0, kRows - 1)}; break;
    default: c = {Choose(f, {0, 2, 3, 4, 0x80, 0xff}), f.Rnd(0, kRows - 1)}; break;
    }
    if (OneIn(f, 6)) {
        c.mode |= static_cast<int>(f.Bits() & 0xffffff00u);
    }
    return c;
}

Input Arguments(World &m, int shop, const Call &c, int flooded)
{
    Input in;
    m.f.Buffers(in);
    in.args[0] = shop;
    in.args[1] = c.mode;
    in.args[4] = c.slot;
    const DWORD flag = static_cast<DWORD>(in.args[3]);
    if (flag) {
        *m.f.At<u8>(flag) = static_cast<u8>(flooded);
        m.f.Commit(flag, 1);
    }
    return in;
}

// The shop and the agora it belongs to: some steps up to a first part that is an agora's, or is not (the record 0 then
// stands in for it, whose stocks are set too).
int Shop(World &m, const Call &c)
{
    Feed &f = m.f;
    const int mode = c.mode & 0xff;
    const int type = mode == 2 && !OneIn(f, 8) ? Choose(f, {0x49, 0x49, 0x49, 0xc7, 0xc7, 0x48, 0x4a})
                                               : Choose(f, {0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0xc7, 0x3f});
    const int shop = m.New(kLastBuilding);
    m.Make(shop, type);
    m.s.Word(Building(shop, 6), Choose(f, {m.cx, m.cx, m.cx, 0, -20}));
    m.s.Word(Building(shop, 8), Choose(f, {m.cy, m.cy, m.cy, 0, -20}));
    Stocks(m, shop, c.slot);
    int b = shop;
    for (int k = Choose(f, {0, 1, 1, 1, 2, 3}); k > 0; --k) {
        const int part = m.New(kLastBuilding);
        m.Make(part, k == 1 ? Choose(f, {0x3f, 0x40, 0x3f, 0x40, 0x3f, 0x40, 0x3e, 0x41}) : 0x45);
        Stocks(m, part, c.slot);
        m.s.Word(Building(b, 0x38), part);
        b = part;
    }
    const int record = OneIn(f, 5) ? Choose(f, {0, 1, kStorageCount - 1}) : f.Rnd(1, kStorageCount - 1);
    Settings(m, record);
    m.s.Byte(Storage(record, 0x19), Choose(f, {0, 0, 0, 2, 1}));
    m.s.Byte(Storage(record, 0x20), Choose(f, {0, 0, 0, 2, 1}));
    m.s.Byte(Building(shop, 0xd1), record);
    return shop;
}

// The storages: the records 0 (which is not looked at) to the highest in use and the one after it.
void StoragesOf(World &m, int shop)
{
    Feed &f = m.f;
    const int network = Get<u8>(f, Building(shop, 0x14));
    const int x = Get<s16>(f, Building(shop, 6)), y = Get<s16>(f, Building(shop, 8));
    const int last = Choose(f, {0, -1, 1, 2, 3, 4, 5, 6, 6, 6, 199, 199});
    m.s.Long(kLastStorage, last);
    std::vector<int> numbers = {0};
    if (last == kStorageCount - 1) {
        numbers.insert(numbers.end(), {1, f.Rnd(2, 40), f.Rnd(41, 120), f.Rnd(121, 197), 198, 199});
    }
    else {
        for (int n = 1; n <= last + 1; ++n) {
            numbers.push_back(n);
        }
        if (last <= 0) {
            numbers.push_back(1);
        }
    }
    for (int n : numbers) {
        if (!World::Has(m.records, n)) {
            Settings(m, n);
        }
        const int b = OneIn(f, 12) && !World::Has(m.made, 1) ? 1 : m.New(kLastBuilding);
        const int type =
            Choose(f, {0x39, 0x39, 0x39, 0x3a, 0x3a, 0x3d, 0x3e, 0x3d, 0x3e, 0x3b, 0x3c, 0x38, 0x3f, -1, 0x139});
        m.Make(b, type);
        m.s.Byte(Storage(n, 8), OneIn(f, 10) ? 0 : Choose(f, {1, 1, 0x80}));
        m.s.Word(Storage(n, 4), OneIn(f, 12) ? 0 : b);
        m.s.Word(Building(b, 6), x + Near(f));
        m.s.Word(Building(b, 8), y + Near(f));
        m.s.Word(Building(b, 0x3a), m.spaces[static_cast<std::size_t>(f.Rnd(0, 3) * 15)]);
        Faults(m, b, network);
        if (type == 0x39) {
            for (int g = 0; g <= 9; ++g) {
                m.s.Word(Stock(b, g), Choose(f, {0, 0, 1, 400, -1, 0x100}));
            }
        }
        Parent(m, b);
    }
}

// The makers of armament: the record 0 at times, the highest building and the one after it.
void MakersOf(World &m, int shop)
{
    Feed &f = m.f;
    const int x = Get<s16>(f, Building(shop, 6)), y = Get<s16>(f, Building(shop, 8));
    const int top = Choose(f, {0, -1, 1, f.Rnd(2, 12), f.Rnd(12, 60), f.Rnd(12, 60), f.Rnd(60, 600), f.Rnd(60, 600),
                               kLastBuilding, 300});
    const bool ask = Get<s16>(f, Building(shop, 0x10)) == 0x49 && Get<s32>(f, kScienceMode) == 1 &&
                     Get<s16>(f, kScienceWord) == 1;
    m.s.Long(kHighest, top);
    std::vector<int> numbers;
    if (OneIn(f, 3)) {
        numbers.push_back(0);
    }
    for (int k = Choose(f, {0, 1, 3, 5, 5, 7}); k > 0 && top >= 1; --k) {
        numbers.push_back(f.Rnd(1, top));
    }
    if (top >= 1) {
        numbers.push_back(top);
    }
    if (top + 1 >= 1 && top < kLastBuilding) {
        numbers.push_back(top + 1);
    }
    for (int b : numbers) {
        if (World::Has(m.made, b) || World::Has(m.spaces, b)) {
            continue;
        }
        const int type = OneIn(f, 4) ? Choose(f, {0x85, 0xd4, 0x86, 0xd3, 0x185}) : ask ? 0xd4 : 0x85;
        m.Make(b, type);
        m.s.Word(Building(b, 6), x + Near(f));
        m.s.Word(Building(b, 8), y + Near(f));
        Faults(m, b, f.Rnd(0, 255));
        const int kinds = Choose(f, {0, 0, 1, 2, 36});
        for (int k = 0; k < 36; ++k) { // +0x56 .. +0x9c
            m.s.Word(Stock(b, k), k < kinds ? Choose(f, {1, 100, -1, 0x100}) : 0);
        }
        if (kinds == 1 && OneIn(f, 2)) { // the last of them alone, or the word after them
            m.s.Word(Stock(b, 0), 0);
            m.s.Word(Stock(b, 35 + f.Rnd(0, 1)), 1);
        }
        if (type == 0xd4) {
            m.s.Word(Building(b, 0x74), Choose(f, {1, 1, 100, 400, 0, -1}));
            m.s.Word(Building(b, 0xdc), Choose(f, {1, 1, 100, 400, 0, -1}));
            Parent(m, b);
        }
    }
}

// The distances as they are before the call: what counts when the caller's byte is not 0, else what is to be cleared.
void DistancesAtSpots(World &m)
{
    Feed &f = m.f;
    const int same = f.Rnd(1, 60);
    for (const Spot &p : m.spots) {
        m.s.Long(kDistances + static_cast<DWORD>(m.Tile(p)) * 4,
                 Choose(f, {same, same, same + 1, 1, f.Rnd(1, 300), 0, 0, -1, 9998, 9999, 10000, 0x7fffffff}));
    }
}

bool Scene(World &m)
{
    Feed &f = m.f;
    m.EmptyScene();
    const Call c = CallOf(f);
    const int shop = Shop(m, c);
    if (OneIn(f, 2)) { // the record 0, which stands in for the agora of a shop that has none
        m.Make(0, Choose(f, {0, 0x3f, 0x45, 0x85, 0xd4, 0x39, 0x39}));
        m.s.Word(Building(0, 0x38), 0);
        Stocks(m, 0, c.slot);
        // where the shop is, so that a storage's record with the number 0 is one to take from
        m.s.Word(Building(0, 6), Get<s16>(f, Building(shop, 6)));
        m.s.Word(Building(0, 8), Get<s16>(f, Building(shop, 8)));
        m.s.Byte(Building(0, 0x14), Get<u8>(f, Building(shop, 0x14)));
    }
    Goods(m);
    FillSpaces(m, c.slot);
    StoragesOf(m, shop);
    MakersOf(m, shop);
    DistancesAtSpots(m);
    const int flooded = OneIn(f, 4) ? Choose(f, {1, 1, 2, 0x80, 0xff}) : 0;
    return f.Compare(Arguments(m, shop, c, flooded));
}

// As many candidates as there can be: every storage record with the eight foods, and every building a maker (then the
// row is full in the game's own layout).
bool FullRows(World &m)
{
    Feed &f = m.f;
    const auto nothingWrong = [&] {
        for (int g = -1; g <= kLastGood; ++g) {
            m.s.Long(Good(kForbidden, g, 4), 0);
        }
        m.s.Long(kFreeFood, 0);
        m.s.Long(kScienceMode, 1);
        m.s.Word(kScienceWord, 1);
    };
    m.EmptyScene();
    int shop = Shop(m, {0, 0});
    Goods(m);
    nothingWrong();
    m.s.Long(kLastStorage, kStorageCount - 1);
    m.s.Long(kHighest, 60);
    for (int k = -1; k <= 0x13; ++k) {
        m.s.Word(Stock(shop, k), 1);
        m.s.Word(Stock(0, k), 1);
    }
    for (int n = 1; n < kStorageCount; ++n) {
        if (!World::Has(m.records, n)) {
            Settings(m, n);
        }
        const int b = m.New(kLastBuilding);
        m.Make(b, 0x39);
        m.s.Byte(Storage(n, 8), 1);
        m.s.Word(Storage(n, 4), b);
        m.s.Word(Building(b, 6), Get<s16>(f, Building(shop, 6)));
        m.s.Word(Building(b, 8), Get<s16>(f, Building(shop, 8)));
        m.s.Byte(Building(b, 0x14), Get<u8>(f, Building(shop, 0x14)));
    }
    DistancesAtSpots(m);
    if (!f.Compare(Arguments(m, shop, {0, 0}, 0)) || !f.Compare(Arguments(m, shop, {0, 0}, 1))) {
        return false;
    }
    for (int type : {0x85, 0xd4}) {
        m.EmptyScene();
        shop = Shop(m, {2, 0xf});
        nothingWrong();
        m.s.Word(Building(shop, 0x10), type == 0x85 ? 0xc7 : 0x49);
        m.s.Word(Stock(shop, 0xf), 0);
        m.s.Word(Stock(shop, 0x13), 0);
        m.s.Byte(Storage(Get<u8>(f, Building(shop, 0xd1)), 0x20), 0);
        m.s.Byte(Storage(Get<u8>(f, Building(shop, 0xd1)), 0x19), 0);
        m.s.Long(kLastStorage, 0);
        m.s.Long(kHighest, kLastBuilding);
        for (int b = 0; b <= kLastBuilding; ++b) {
            if (!World::Has(m.made, b) && !World::Has(m.spaces, b)) {
                m.Make(b, type);
                m.s.Word(Building(b, 6), Get<s16>(f, Building(shop, 6)));
                m.s.Word(Building(b, 8), Get<s16>(f, Building(shop, 8)));
                m.s.Word(Building(b, 0x38), 0);
                m.s.Word(Building(b, 0x74), 1);
                m.s.Word(Building(b, 0xdc), 1);
            }
        }
        DistancesAtSpots(m);
        const bool on = f.Compare(Arguments(m, shop, {2, 0xf}, 0)) && f.Compare(Arguments(m, shop, {2, 0xf}, 1));
        m.EmptyScene();
        if (!on) {
            return false;
        }
    }
    return true;
}

// The building in use of one of these types on a snapshot, or any when none of the numbers tried is one.
int BuildingOf(Feed &f, std::initializer_list<int> types)
{
    const int highest = std::clamp(static_cast<int>(Get<s32>(f, kHighest)), 1, kLastBuilding);
    int b = 1;
    for (int i = 0; i < 2000; ++i) {
        b = f.Rnd(1, highest);
        for (int t : types) {
            if (Get<s16>(f, Building(b, 0x10)) == t && Get<u8>(f, Building(b, 0)) == 1) {
                return b;
            }
        }
    }
    return b;
}
// Up to its first part, as 0x49b920 goes.
int FirstPart(Feed &f, int b)
{
    for (int k = 0; k < 500; ++k) {
        const int up = Get<s16>(f, Building(b, 0x38));
        if (up <= 0) {
            return b;
        }
        b = up;
    }
    return 0;
}

} // namespace

void MarketFloodedFill(Feed &f, DWORD address, DWORD size)
{
    for (DWORD i = 0; i < size; ++i) {
        *f.At<u8>(address + i) = static_cast<u8>(f.Rnd(0, 7) ? 0 : f.Rnd(1, 255));
    }
}

void MarketSupplySynthetic(Feed &f)
{
    World m(f);
    for (int e = 0; e < 50 * f.Scale(); ++e) {
        m.EmptyScene();
        Ground(m);
        Spaces(m);
        Dirt(m);
        if (e == 0 && !FullRows(m)) {
            return;
        }
        for (int i = 0; i < 44; ++i) {
            if (!Scene(m)) {
                return;
            }
        }
    }
    m.EmptyScene(); // the game's end values are tried on a state without half a scene
}

// The game's shops with the storages it has; in most calls one thing the function looks at is changed.
void MarketSupplyReal(Feed &f)
{
    World m(f);
    for (int i = 0; i < 120 * f.Scale(); ++i) {
        Call c = CallOf(f);
        int shop = 0;
        switch (c.mode & 0xff) {
        case 0: shop = BuildingOf(f, {0x44}); break;
        case 1: shop = BuildingOf(f, {0x45, 0x46, 0x47, 0x48}); break;
        default: shop = BuildingOf(f, {0x49, 0xc7}); break;
        }
        const int first = FirstPart(f, shop);
        for (int k = f.Rnd(0, 3); k > 0; --k) {
            switch (f.Rnd(0, 7)) {
            case 0: m.s.Word(Stock(shop, OneIn(f, 2) ? c.slot : f.Rnd(0, 7)), Choose(f, {0, 19999, 20000, 100})); break;
            case 1: m.s.Word(Stock(first, OneIn(f, 2) ? c.slot : f.Rnd(0, 7)), Choose(f, {0, 19999, 20000})); break;
            case 2: m.s.Long(Good(kForbidden, f.Rnd(1, 0x16), 4), f.Rnd(0, 1)); break;
            case 3: m.s.Long(kScienceMode, f.Rnd(0, 1)); break;
            case 4: { // 39 or 40 tiles from a storage or a maker
                const int b = BuildingOf(f, {0x39, 0x3a, 0x3d, 0x3e, 0x85, 0xd4});
                m.s.Word(Building(shop, 6), Get<s16>(f, Building(b, 6)) + Choose(f, {0, 39, 40, -39, -40}));
                m.s.Word(Building(shop, 8), Get<s16>(f, Building(b, 8)) + Choose(f, {0, 39, 40, -39, -40}));
                break;
            }
            case 5: m.s.Byte(Building(shop, 0x14), Get<u8>(f, Building(shop, 0x14)) ^ 1); break;
            case 6: m.s.Long(kLastStorage, Get<s32>(f, kLastStorage) - 1); break;
            default: { // what a storage does with the good, or whether the shop wants the armament
                const int n = OneIn(f, 2) ? Get<u8>(f, Building(shop, 0xd1)) : f.Rnd(1, 12);
                const DWORD order = static_cast<DWORD>(Choose(f, {0xa, 0xc4}) + f.Rnd(1, 0x16));
                m.s.Byte(Storage(n < kStorageCount ? n : 0, order), Choose(f, {1, 7, 9, 0}));
                break;
            }
            }
        }
        const bool on = f.Compare(Arguments(m, shop, c, OneIn(f, 8) ? 1 : 0));
        m.s.Back();
        if (!on) {
            return;
        }
    }
}

// One chain of 505 parts through the whole table, so that a first part is 0 .. 504 steps away (500 is one too many),
// and a ring of three; what the first part is changes from call to call. The other buildings are on their own.
void AgoraMainSynthetic(Feed &f)
{
    constexpr int kChain = 505;
    State s(f);
    for (int e = 0; e < 8 * f.Scale(); ++e) {
        std::vector<int> v(static_cast<std::size_t>(kLastBuilding));
        std::iota(v.begin(), v.end(), 1);
        for (std::size_t k = v.size() - 1; k > 0; --k) {
            std::swap(v[k], v[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(k)))]);
        }
        for (int b = 0; b <= kLastBuilding; ++b) {
            Put<s16>(f, Building(b, 0x10), static_cast<s16>(Choose(f, {0x3e, 0x3f, 0x40, 0x41, 0x44, -1, 0x13f})));
            Put<s16>(f, Building(b, 0x38), static_cast<s16>(Choose(f, {0, 0, -1, -32768})));
        }
        const auto up = [&](int from, int to) {
            Put<s16>(f, Building(v[static_cast<std::size_t>(from)], 0x38),
                     static_cast<s16>(v[static_cast<std::size_t>(to)]));
        };
        for (int k = 0; k + 1 < kChain; ++k) {
            up(k, k + 1);
        }
        for (int k = 0; k < 3; ++k) {
            up(kChain + k, kChain + (k + 1) % 3);
        }
        for (int k = kChain + 3; k < 1500; ++k) { // one step up
            up(k, k + 1500);
        }
        f.Commit(Building(0, 0), static_cast<DWORD>(kLastBuilding + 1) * kBuildingSize);
        const int end = v[kChain - 1];
        for (int i = 0; i < 260; ++i) {
            Input in;
            switch (f.Rnd(0, 7)) {
            case 0: in.args[0] = v[static_cast<std::size_t>(f.Rnd(0, 7))]; break; // 504 .. 497 steps
            case 1: in.args[0] = v[static_cast<std::size_t>(f.Rnd(0, kChain + 2))]; break;
            case 2: in.args[0] = Choose(f, {0, 1, kLastBuilding, end}); break;
            default: in.args[0] = Spread(f, kLastBuilding); break;
            }
            s.Word(Building(end, 0x10), Choose(f, {0x3e, 0x3f, 0x40, 0x41, -0xc1, 0x140}));
            s.Word(Building(0, 0x10), Choose(f, {0, 0x3f, 0x40, 0x41})); // the answer of a chain too long
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}

void AgoraMainReal(Feed &f)
{
    for (int i = 0; i < 150 * f.Scale(); ++i) {
        Input in;
        in.args[0] = OneIn(f, 2) ? BuildingOf(f, {0x3f, 0x40, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49})
                                 : Spread(f, kLastBuilding);
        if (!f.Compare(in)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
