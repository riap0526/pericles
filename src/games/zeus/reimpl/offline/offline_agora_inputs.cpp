// The offline comparison's inputs for the agora, the monuments' goods and the jobs over the map
// (offline_agora_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states are small maps in an otherwise empty table, so that a call is cheap, built around what each
// function tells apart; a few are large where only a large one gets there (a full batch of 3999 resource tiles, a way
// of 10000 steps, a queue that goes round). What a function writes holds something else before the call. On a snapshot
// the state is the game's but for a few fields, put back after each comparison.
#include "games/zeus/reimpl/offline/offline_agora_inputs.h"

#include "games/zeus/limit_tables.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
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
constexpr DWORD kFigures = 0xdbd788, kFigureSize = 0x184;
constexpr int kLastBuilding = 3999, kRow = 228, kTiles = kRow * kRow;
// The agora: how many buildings have a good (27 counts) and the nearest of them, the city's foods (36 places before
// the next variable), the two values 0x4200f0 answers from.
constexpr DWORD kCounts = 0xb12cc4, kNearest = 0xa3fd58, kFoodCount = 0x10dfda8, kFoods = 0x10dfdac;
constexpr DWORD kScienceMode = 0x6aa4e0, kScienceWord = 0x902bb0, kStock = 0x56, kOrientation = 0x665e44;
constexpr int kGoods = 27, kFoodPlaces = 36;
// The map: its size and first tile, each row's first tile, end and beginning (228 rows each), the grids.
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kMapGap = 0xda2f84;
constexpr DWORD kRowTile = 0xda24b0, kRowEnd = 0xda2840, kRowBegin = 0xda2bd0;
constexpr DWORD kTerrain = 0xcce128, kPass = 0x105fe40, kBuildingGrid = 0xd26e98, kFigureGrid = 0xd0d878;
constexpr DWORD kGrowth = 0xc1c648, kHeights = 0x8e01fa, kLabels = 0xc4f288, kEdges = 0xd404b8, kFlags = 0xd00d68;
constexpr DWORD kDesirability = 0xc9b4e8, kPreferred = 0xfeb0fc, kNeighborAnswers = 0xda2470;
constexpr DWORD kFoundY = 0xf13940, kFoundX = 0xf13944, kGridOffset = 0xda2418;
constexpr DWORD kResourceLeft = 0xb1e8f0, kResourceNone = 0xb1e8f2;
constexpr DWORD kDistances = 0x1079460, kListMarks = 0xffa580, kQueue = 0x10ac0a0, kSearches = 0x102d1c4;
constexpr DWORD kCosts = 0x782f70;
constexpr int kBatch = 3999; // the entries 0x4a86e0 collects before it searches (0x4a89fe)
const int kAround[8] = {-228, -227, 1, 229, 228, 227, -1, -229}; // the neighbors, in the order of 0x5d9240

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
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

// A field of a building or a figure, counted from where the table is now: a number past the game's own count is then
// right in the larger layout too.
DWORD Building(int b, DWORD field) { return Feed::Place(kBuildings) + static_cast<DWORD>(b) * kBuildingSize + field; }
DWORD Figure(int n, DWORD field) { return Feed::Place(kFigures) + static_cast<DWORD>(n) * kFigureSize + field; }

// The game keeps the numbers of buildings and figures in signed words and never checks them. Records -3 .. -1 are the
// memory right before a table, only read through such a number; given only where the game has the tables, since a
// table moved elsewhere has no such memory.
constexpr int kBelow = 3;
bool GameLayout() { return Feed::Place(kBuildings) == kBuildings && Feed::Place(kFigures) == kFigures; }
int FirstNumber() { return GameLayout() ? -kBelow : 0; }
// A number for a grid: least .. most, or one below 0 now and then.
int GridNumber(Feed &f, int least, int most)
{
    return GameLayout() && OneIn(f, 8) ? -f.Rnd(1, kBelow) : f.Rnd(least, most);
}

// A building's number, 0 too, each size as likely. In the larger layout now and then one the renumbering leaves alone
// (it swaps 1 .. 3999 with as many at the end of the table), which is past the game's own table as it is.
int AnyBuilding(Feed &f)
{
    const int count = static_cast<int>(::zeus::kBuildingTable.Count());
    if (count > kLastBuilding + 1 && OneIn(f, 6)) {
        return f.Rnd(kLastBuilding + 1, count - kLastBuilding - 1);
    }
    return OneIn(f, 40) ? kLastBuilding : Spread(f, kLastBuilding);
}
int UsedBuilding(Feed &f)
{
    const int highest = Get<s32>(f, kHighest);
    return f.Rnd(0, highest < 1 ? 1 : highest > kLastBuilding ? kLastBuilding : highest);
}
// A building of one of these types on a snapshot, or any when none of the numbers tried is one.
int BuildingOf(Feed &f, std::initializer_list<int> types)
{
    int b = 0;
    for (int i = 0; i < 400; ++i) {
        b = UsedBuilding(f);
        for (int t : types) {
            if (Get<s16>(f, Building(b, 0x10)) == t && Get<u8>(f, Building(b, 0)) == 1) {
                return b;
            }
        }
    }
    return b;
}

// --- the agora

DWORD StockOf(int b, int good) { return Building(b, kStock + static_cast<DWORD>(good * 2)); }

// The foods the city wants: values of the 22 the jump tables tell apart, the ones beside them, and 0 (passed over);
// how many of them are 0 decides whether five are found (the first loop then returns) or the second loop is reached.
void FoodList(Feed &f, State &s, int b)
{
    const int zeros = Choose(f, {0, 0, 30, 60, 90});
    for (int i = 0; i < kFoodPlaces; ++i) {
        const int v = f.Rnd(1, 100) <= zeros
                          ? 0
                          : Choose(f, {f.Rnd(1, 0x16), f.Rnd(1, 0x16), f.Rnd(1, 0x16), f.Rnd(1, 8), 0x17, 0x18, -1, 0x16, 1});
        s.Long(kFoods + static_cast<DWORD>(i) * 4, OneIn(f, 60) ? AnySize(f) : v);
    }
    s.Long(kFoodCount, Choose(f, {0, -1, 1, 2, 3, 4, 4, 5, 6, 8, kFoodPlaces, f.Rnd(0, kFoodPlaces)}));
    s.Long(kCounts, Choose(f, {0, 1, 1, 7, -1, AnySize(f)}));
    // From the place before good 0 (what the good -1 reads) to the last good.
    for (int k = -1; k <= 0x13; ++k) {
        s.Word(StockOf(b, k), Choose(f, {0x257, 0x258, 0x259, 0, -1, 0x157, f.Rnd(-32768, 32767)}));
    }
}
void OtherGoods(Feed &f, State &s, int b)
{
    for (int k = 8; k <= 0xb; ++k) {
        s.Word(StockOf(b, k), Choose(f, {0, 0, 0, 1, -1, 0xc7, 0xc8, 0xc9, 0x18f, 0x190, 0x191, -32768, 32767}));
        s.Long(kCounts + static_cast<DWORD>(k) * 4, Choose(f, {0, 1, 2, 1, -1, 0x100}));
    }
}
// The armament: which of the two kinds (the agora's type, then 0x4200f0), its stock around 0 and 300, its count.
void Armament(Feed &f, State &s, int b)
{
    s.Word(Building(b, 0x10), Choose(f, {0x3f, 0x40, 0x3f, 0x40, 0x3f, 0x3e, 0x41, 0, -0xc1}));
    s.Long(kScienceMode, Choose(f, {1, 1, 1, 1, 0, 2, 0x101}));
    s.Word(kScienceWord, Choose(f, {1, 1, 1, 0, 2, 0x101}));
    for (int k : {0xf, 0x13}) {
        s.Word(StockOf(b, k), Choose(f, {0, 0, 1, -1, 299, 300, 301, 299, 300, 32767, -32768}));
        s.Long(kCounts + static_cast<DWORD>(k) * 4, Choose(f, {0, 1, 1, 3, -1, 0x100}));
    }
    s.Byte(Building(b, 0xae), Choose(f, {0, 1, 0x55, 0xff}));
}
Input Agora(Feed &f, State &s, AgoraInput which, bool change)
{
    Input in;
    const int b = f.Snapshot() ? BuildingOf(f, {0x3f, 0x40}) : AnyBuilding(f);
    if (!f.Snapshot()) {
        s.Noise(Building(b, 0), kBuildingSize);
        for (int k = 0; k < kGoods; ++k) {
            s.Long(kCounts + static_cast<DWORD>(k) * 4, f.Rnd(0, 2));
            s.Long(kNearest + static_cast<DWORD>(k) * 4, f.Rnd(1, kLastBuilding));
        }
    }
    if (change) {
        switch (which) {
        case kAgoraFoods: FoodList(f, s, b); break;
        case kAgoraGoods: OtherGoods(f, s, b); break;
        default: Armament(f, s, b); break;
        }
    }
    f.Buffers(in); // the caller's five goods; 0x40e210 has none
    in.args[0] = b;
    in.args[1] = static_cast<s32>(Feed::Place(kCounts));
    if (which == kAgoraArmsSource) {
        in.args[2] = static_cast<s32>(Feed::Place(kNearest));
    }
    return in;
}

// --- a monument's goods

// A part and the building its +0x12 leads back to: a signed word, so at times one after the part. The types around
// 0x54 .. 0x62, 0x64 .. 0x72 and 0x75, the goods around the 11 of the table (9 .. 0x13).
Input Monument(Feed &f, State &s, bool change)
{
    Input in;
    in.self = kNoThis;
    const int b = f.Snapshot() ? UsedBuilding(f) : AnyBuilding(f);
    if (change) {
        const int most = b < 40 ? b : 40;
        const int back = OneIn(f, 5) && b < kLastBuilding - 40 ? -f.Rnd(1, 40) : f.Rnd(0, most);
        if (!f.Snapshot()) {
            s.Noise(Building(b - back, 0), kBuildingSize);
            s.Noise(Building(b, 0), kBuildingSize);
        }
        s.Word(Building(b, 0x10), Choose(f, {f.Rnd(0x54, 0x62), f.Rnd(0x64, 0x72), f.Rnd(0x64, 0x72), 0x53, 0x54, 0x62, 0x63,
                                             0x64, 0x72, 0x73, 0x74, 0x75, 0x75, 0x76, -0xa0, f.Rnd(-32768, 32767)}));
        s.Word(Building(b, 0x12), back);
        s.Long(Building(b - back, 0x64), static_cast<s32>(f.Bits()));
    }
    const int good = OneIn(f, 8) ? Spread(f, 0x1f) : Choose(f, {9, 0xb, 0x10, 0x11, 0x13, 0xa, 0xf, 0x12, 8, 0x14,
                                                                f.Rnd(9, 0x13), f.Rnd(9, 0x13), f.Rnd(9, 0x13), -1});
    in.args[0] = OneIn(f, 12) ? 0 : b;
    in.args[1] = OneIn(f, 40) ? AnySize(f) : good;
    in.args[2] = Choose(f, {0, 0, 1, 1, 0xff, 0x100, 0x101, static_cast<int>(f.Bits())});
    return in;
}

// --- the targets' constructors

// The flag 1 takes the place given and the orientation (which 0x40d7e0 cuts to its lowest bit after that), any other
// low byte the building's.
Input Target(Feed &f, State &s, bool change)
{
    Input in;
    f.Buffers(in);
    const int b = f.Snapshot() ? UsedBuilding(f) : AnyBuilding(f);
    if (change) {
        if (!f.Snapshot()) {
            s.Noise(Building(b, 0), kBuildingSize);
            s.Word(Building(b, 6), Choose(f, {f.Rnd(0, 227), f.Rnd(0, 227), -1, f.Rnd(-32768, 32767)}));
            s.Word(Building(b, 8), Choose(f, {f.Rnd(0, 227), f.Rnd(0, 227), -1, f.Rnd(-32768, 32767)}));
        }
        s.Byte(Building(b, 0xac), f.Rnd(0, 255));
        s.Long(kOrientation, Choose(f, {0, 1, 2, 3, -1, -2, static_cast<int>(f.Bits())}));
    }
    in.args[0] = b;
    in.args[1] = Choose(f, {0, 0, 0, 1, 1, 1, 2, 0x100, 0x101, 0xff, static_cast<int>(f.Bits())});
    for (int a : {2, 3}) {
        in.args[a] = Choose(f, {0, Spread(f, 255), Spread(f, 255), AnySize(f)});
    }
    return in;
}

// --- the tiles beside a quarry

Input Neighbors(Feed &f, State &s, bool change)
{
    Input in;
    const int limit = Choose(f, {0, 0, 0x64, 0x64, 1, 0x7f, 0x80, 0xff, f.Rnd(0, 255), Spread(f, 255)});
    int tile = Spread(f, kTiles - 1);
    tile = tile < 229 ? 229 + f.Rnd(0, 26) : tile > kTiles - 230 ? kTiles - 230 : tile;
    if (change) {
        for (int k = 0; k < 9; ++k) {
            s.Byte(kGrowth + static_cast<DWORD>(tile + (k < 8 ? kAround[k] : 0)),
                   Choose(f, {limit, limit - 1, limit + 1, limit, f.Rnd(0, 255), limit ^ 0x80}));
        }
        for (DWORD k = 0; k < 8; ++k) {
            s.Long(kNeighborAnswers + k * 4, Choose(f, {2, 7, -1, 0x100, f.Rnd(2, 1000)}));
        }
    }
    in.args[0] = tile;
    in.args[1] = OneIn(f, 4) ? static_cast<s32>((f.Bits() & ~0xffu) | static_cast<u32>(limit)) : limit;
    return in;
}

// --- maps

struct Map {
    int w = 0, h = 0, first = 229;
    int Tile(int x, int y) const { return first + x + kRow * y; }
};

// The map's size, first tile and rows. ragged: some rows begin later, end earlier or are empty, as a map that is not a
// full square has them. Without a size, or for the rows past the last: all 0.
void MapRows(Feed &f, State &s, const Map &m, bool ragged)
{
    s.Keep(kRowTile, 3 * kRow * 4);
    for (int y = 0; y < kRow; ++y) {
        int begin = 0, end = y < m.h ? m.w : 0;
        if (ragged && y < m.h && f.Rnd(0, 2)) {
            begin = f.Rnd(0, m.w / 2);
            end = OneIn(f, 6) ? begin - f.Rnd(0, 1) : f.Rnd(m.w / 2, m.w);
        }
        const DWORD at = static_cast<DWORD>(y) * 4;
        Put<s32>(f, kRowBegin + at, begin);
        Put<s32>(f, kRowEnd + at, end);
        Put<s32>(f, kRowTile + at, y < m.h ? m.Tile(begin, y) : 0);
    }
    f.Commit(kRowTile, 3 * kRow * 4);
    s.Long(kMapWidth, m.w);
    s.Long(kMapHeight, m.h);
    s.Long(kMapFirst, m.first);
    s.Long(kMapGap, kRow - m.w);
}

// The grids' rows a state wrote (from the table's start), emptied before the next one.
class Grids {
public:
    explicit Grids(Feed &f) : f_(f) {}
    void Empty(const Map &next)
    {
        const int needed = next.h + 4 < kRow ? next.h + 4 : kRow;
        const DWORD n = static_cast<DWORD>((needed > rows_ ? needed : rows_) * kRow);
        for (const Grid &g : kAll) {
            std::memset(f_.At<u8>(g.at), 0, n * g.each);
        }
        rows_ = needed;
        filled_ = n;
    }
    void Commit()
    {
        for (const Grid &g : kAll) {
            f_.Commit(g.at, filled_ * g.each);
        }
    }

private:
    struct Grid {
        DWORD at, each;
    };
    static constexpr Grid kAll[] = {{kTerrain, 4}, {kPass, 2},   {kBuildingGrid, 2}, {kFigureGrid, 2}, {kGrowth, 1},
                                    {kHeights, 1}, {kLabels, 1}, {kEdges, 1},        {kFlags, 1}};
    Feed &f_;
    int rows_ = 0;
    DWORD filled_ = 0;
};

struct Spot {
    int terrain, pass, growth, height, building, figure;
};
void PutSpot(Feed &f, int tile, const Spot &t)
{
    const DWORD at = static_cast<DWORD>(tile);
    Put<u32>(f, kTerrain + at * 4, static_cast<u32>(t.terrain));
    Put<u16>(f, kPass + at * 2, static_cast<u16>(t.pass));
    Put<u8>(f, kGrowth + at, static_cast<u8>(t.growth));
    Put<u8>(f, kHeights + at, static_cast<u8>(t.height));
    Put<s16>(f, kBuildingGrid + at * 2, static_cast<s16>(t.building));
    Put<s16>(f, kFigureGrid + at * 2, static_cast<s16>(t.figure));
}

// --- the nearest resource

// What the search tells apart in the kind asked for: trees (0x20000, 0x120000), veins worked from a tile beside them
// (0x100002, 0x200002, 0x300000), any other bits (the game gives 1).
constexpr int kKinds[] = {0x20000, 0x120000, 0x100002, 0x200002, 0x300000, 1};
// One of them, trees half the time: they have the most to tell apart.
int AnyKind(Feed &f) { return kKinds[f.Rnd(0, OneIn(f, 3) ? 1 : 5)]; }
bool IsTree(int kind) { return kind == 0x20000 || kind == 0x120000; }
bool IsVein(int kind) { return kind == 0x100002 || kind == 0x200002 || kind == 0x300000; }
int MaskOf(int kind) { return IsTree(kind) ? 0x120000 : IsVein(kind) ? 0x300002 : kind; }
constexpr int kOpen = 0x11d | 0x19c; // what the two searches (0x588b20, 0x58a4d0) walk on, together
constexpr int kResourceFigures = 60;

// The figures on the map: those that take a tile (0x3e or 0x37, the action 8 and the place they work at) or not, each
// followed only by a higher number, so that every chain ends. Number 0 as well: the search reads its type for a tile
// without a figure (0x4a88c2).
void ResourceFigures(Feed &f, State &s, const Map &m, const std::vector<int> &where)
{
    for (int n = 0; n <= kResourceFigures; ++n) {
        s.Noise(Figure(n, 0), kFigureSize);
        s.Byte(Figure(n, 0xa), Choose(f, {0x3e, 0x37, 0x3e, 0x37, 0x3d, 0x3f, 0x38, f.Rnd(0, 255)}));
        s.Word(Figure(n, 8), n > 0 && n < kResourceFigures && OneIn(f, 2) ? f.Rnd(n + 1, kResourceFigures) : 0);
        s.Byte(Figure(n, 0x38), Choose(f, {8, 8, 8, 7, 9}));
        const int tile = n < static_cast<int>(where.size()) ? where[static_cast<std::size_t>(n)] : m.first;
        const int x = (tile - m.first) % kRow + f.Rnd(-1, 1), y = (tile - m.first) / kRow + f.Rnd(-1, 1);
        s.Word(Figure(n, 0x5c), x);
        s.Word(Figure(n, 0x120), y);
        if (GameLayout() && n > 0 && OneIn(f, 10)) {
            s.Word(Figure(n, 8), -f.Rnd(1, kBelow));
        }
    }
    for (int n = FirstNumber(); n < 0; ++n) { // each followed by the next of them, the last by none
        const int tile = where[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(where.size()) - 1))];
        s.Byte(Figure(n, 0xa), Choose(f, {0x3e, 0x37, 0x3e, 0x37, 0x3d}));
        s.Word(Figure(n, 8), OneIn(f, 2) ? n + 1 : 0);
        s.Byte(Figure(n, 0x38), Choose(f, {8, 8, 7}));
        s.Word(Figure(n, 0x5c), (tile - m.first) % kRow + f.Rnd(-1, 1));
        s.Word(Figure(n, 0x120), (tile - m.first) / kRow + f.Rnd(-1, 1));
    }
}

// A map with the kind's bits on most tiles. The growth is one value nearly everywhere (then all eight tiles around one
// agree, or one of them does not) or any of the values the search tells apart.
void ResourceTiles(Feed &f, State &s, Grids &g, const Map &m, int kind)
{
    static constexpr int kPassable[] = {1, 4, 8, 0x10, 0x100, 0x80, 0x1c, 0x11d, 0x19c, kOpen};
    const int mask = MaskOf(kind);
    const bool even = f.Rnd(0, 2) != 0;
    const int usual = Choose(f, {0, 0x64, 0xff, 0, 0x64, 0xff, 5, 0x63, 0xfe});
    // Trees at 0x64, each beside a tile at 0xff that is none: only a search with the flag set takes them.
    const bool uneven = IsTree(kind) && OneIn(f, 6);
    const int rare = Choose(f, {12, 40, 150}), blocked = Choose(f, {0, 5, 20, 45});
    std::vector<int> where(1, m.first);
    g.Empty(m);
    for (int y = 0; y < m.h; ++y) {
        for (int x = 0; x < m.w; ++x) {
            const int noise = static_cast<int>(f.Bits() & ~0x80000u);
            Spot t{};
            t.terrain = f.Rnd(0, even ? rare : 3) ? (noise & ~mask) | kind : noise;
            t.terrain |= OneIn(f, even ? rare : 12) ? 0x80000 : 0;
            t.pass = static_cast<int>(f.Bits() & 0xffffu & ~static_cast<u32>(kOpen));
            t.pass |= f.Rnd(1, 100) > blocked ? kPassable[f.Rnd(0, 9)] : 0;
            t.growth = even && f.Rnd(0, rare) ? usual : Choose(f, {0, 0x64, 0xff, 1, 0x63, 0x65, 0xfe, f.Rnd(0, 255)});
            t.height = Choose(f, {3, 3, 3, 4, 0x83});
            t.building = OneIn(f, 7) ? f.Rnd(-1, 40) : 0;
            if (OneIn(f, m.w * m.h > 400 ? 400 : 8) && static_cast<int>(where.size()) <= kResourceFigures) {
                t.figure = static_cast<int>(where.size());
                where.push_back(m.Tile(x, y));
            }
            else if (GameLayout() && OneIn(f, m.w * m.h > 400 ? 2000 : 40)) {
                t.figure = -f.Rnd(1, kBelow);
            }
            if (uneven) {
                t.terrain = (noise & ~mask) | (x % 2 == 0 ? kind : 0);
                t.growth = x % 2 == 0 ? 0x64 : 0xff;
            }
            PutSpot(f, m.Tile(x, y), t);
        }
    }
    g.Commit();
    ResourceFigures(f, s, m, where);
    MapRows(f, s, m, f.Rnd(0, 2) != 0);
}

// Batches: more than 3999 tiles to take, or exactly as many. Trees and the other kind: every tile a resource, up to a
// number of them (in the order the search takes them). Veins: rows of three, one that can be walked on, one of vein
// tiles, one of nothing; the heights let each vein tile have the one tile right above it, so the list grows by one
// and never steps over 3999. Which part of the map can be walked on decides which batches find something, and where
// the search starts which is nearer.
struct Batches {
    Map m;
    int kind = 0, startX = 0, startY = 0;
};
Batches BatchTiles(Feed &f, State &s, Grids &g)
{
    Batches b;
    b.kind = kKinds[f.Rnd(0, 5)];
    const bool vein = IsVein(b.kind);
    b.m.w = vein ? 200 : 100;
    b.m.h = vein ? 135 : 100;
    // Half of them open everywhere, with two full batches and more: both find something, and the start decides which
    // of the two is nearer.
    const bool plain = OneIn(f, 3);
    const bool ends = !plain && OneIn(f, 3); // the first batch finds something, the rest at the end nothing
    const int most = plain ? 1000000 : ends ? 6000 : Choose(f, {kBatch - 1, kBatch, kBatch + 1, 2 * kBatch, 2 * kBatch - 1, 6000, 1000000});
    const int openFrom = plain || ends ? 0 : Choose(f, {0, 0, 0, b.m.h / 4, b.m.h / 2});
    const int openTo = plain ? b.m.h : ends ? b.m.h / 3 : Choose(f, {b.m.h, b.m.h, b.m.h / 2, b.m.h / 3});
    const int top = plain || ends ? 4 : Choose(f, {4, 1, 0x80}), bottom = plain ? 4 : Choose(f, {4, 1, 0x80}); // 1: one search only, 0x80: the other
    const bool from = openFrom < openTo;
    int taken = 0;
    g.Empty(b.m);
    for (int y = 0; y < b.m.h; ++y) {
        const bool open = from ? y >= openFrom && y < openTo : true;
        for (int x = 0; x < b.m.w; ++x) {
            Spot t{};
            if (vein) {
                const int kindOfRow = y % 3;
                t.height = x == 0 ? 100 : x % 3;
                t.pass = x == 0 || (kindOfRow == 0 && open) ? 4 : 0;
                if (x > 0 && kindOfRow == 0 && !open) {
                    t.pass = 0x14; // counts as a tile to stand on (& 0x1c), closed off below
                }
                if (x > 0 && kindOfRow == 1 && taken < most) {
                    t.terrain = b.kind;
                    ++taken;
                }
            }
            else {
                t.pass = open ? (y < b.m.h / 2 ? top : bottom) : 0;
                t.growth = 5;
                if (taken < most) {
                    t.terrain = b.kind;
                    ++taken;
                }
            }
            PutSpot(f, b.m.Tile(x, y), t);
        }
    }
    if (vein && from) { // column 0 closed where the rows are: they can be stood on but not reached
        for (int y = 0; y < b.m.h; ++y) {
            if (y < openFrom || y >= openTo) {
                Put<u16>(f, kPass + static_cast<DWORD>(b.m.Tile(0, y)) * 2, 0);
            }
        }
    }
    g.Commit();
    s.Noise(Figure(0, 0), kFigureSize);
    s.Byte(Figure(0, 0xa), 0);
    MapRows(f, s, b.m, false);
    const int low = from ? openFrom : 0, high = from ? openTo : b.m.h;
    b.startX = vein ? 0 : f.Rnd(0, b.m.w - 1);
    b.startY = Choose(f, {low, high - 1, f.Rnd(low, high - 1)});
    return b;
}

// One way of more than 10000 steps, back and forth over the map, and one resource on it whose distance is around 10000,
// the distance the search starts its comparison from (0x4a8764): at 10000 and more it says yes and writes no place.
Batches SnakeTiles(Feed &f, State &s, Grids &g)
{
    Batches b;
    b.kind = Choose(f, {0x20000, 0x120000, 1});
    b.m.w = b.m.h = 226;
    const int at = 10000 - 1 + f.Rnd(-2, 2); // the start has the distance 1
    int step = 0;
    g.Empty(b.m);
    for (int y = 0; y < b.m.h; ++y) {
        for (int i = 0; i < b.m.w; ++i) {
            const bool forward = y / 2 % 2 == 0;
            if (y % 2 == 1 && i != 0) {
                break; // one tile leads to the next row of the way: at the end the last one was left at
            }
            const int x = y % 2 == 1 ? (forward ? b.m.w - 1 : 0) : forward ? i : b.m.w - 1 - i;
            Spot t{};
            t.pass = 4;
            t.growth = 5;
            t.terrain = step == at ? b.kind : 0;
            PutSpot(f, b.m.Tile(x, y), t);
            ++step;
        }
    }
    g.Commit();
    MapRows(f, s, b.m, false);
    return b;
}

Input ResourceInput(Feed &f, State &s, AgoraInput which, const Map &m, int kind, int x, int y, bool wholeMap, int least,
                    int flag)
{
    Input in;
    // The two marks "nothing left" and the place found last, each something the search does not leave.
    s.Byte(kResourceLeft, Choose(f, {1, 1, 1, 0xff, 0x80, 0}));
    s.Byte(kResourceNone, Choose(f, {0, 0x55, 0xff}));
    s.Long(kFoundY, static_cast<s32>(f.Bits()));
    s.Long(kFoundX, static_cast<s32>(f.Bits()));
    if (which == kAgoraExists) {
        in.args[0] = kind;
        in.args[1] = x;
        in.args[2] = y;
        return in;
    }
    f.Buffers(in);
    in.args[0] = x;
    in.args[1] = y;
    in.args[2] = least;
    in.args[3] = kind;
    if (which == kAgoraFind) {
        in.args[6] = flag;
        return in;
    }
    in.args[6] = m.w;
    in.args[7] = m.h;
    if (!wholeMap) { // a part of the map: it begins before and after the row does, and ends so
        in.args[4] = f.Rnd(-1, m.w);
        in.args[5] = f.Rnd(0, m.h);
        in.args[6] = f.Rnd(0, m.w + 1);
        in.args[7] = f.Rnd(0, m.h);
    }
    in.args[10] = flag;
    return in;
}
int LeastGrowth(Feed &f) { return Choose(f, {0, 0, 0, 1, 0x63, 0x64, 0xfe, 0xff, 0x100, -1, Spread(f, 255), Spread(f, 255)}); }
int Flag(Feed &f) { return Choose(f, {0, 0, 0, 1, 1, 0x100, 0x101}); }

void ResourceSynthetic(Feed &f, State &s, AgoraInput which)
{
    Grids g(f);
    const auto call = [&](const Map &m, int kind, int x, int y, bool wholeMap, int least, int flag) {
        return f.Compare(ResourceInput(f, s, which, m, kind, x, y, wholeMap, least, flag));
    };
    // The searches clear these two first: they are not clear before.
    for (DWORD at : {kDistances, kListMarks}) {
        for (DWORD t = 0; t < static_cast<DWORD>(kTiles); ++t) {
            Put<u32>(f, at + t * 4, f.Bits() | 1u);
        }
        f.Commit(at, static_cast<DWORD>(kTiles) * 4);
    }
    // A map without a size (a city opened without its adventure has one): no row is looked at.
    Map none;
    none.first = 0;
    MapRows(f, s, none, false);
    for (int i = 0; i < 40 * f.Scale(); ++i) {
        if (!call(none, kKinds[i % 6], Spread(f, 225), Spread(f, 225), true, LeastGrowth(f), Flag(f))) {
            return;
        }
    }
    for (int i = 0; i < 200 * f.Scale(); ++i) {
        const Batches b = BatchTiles(f, s, g);
        const int least = Choose(f, {0, 0, 5, 6});
        for (int k = 0; k < 2; ++k) {
            if (!call(b.m, b.kind, k ? f.Rnd(0, b.m.w - 1) : b.startX, b.startY, true, IsTree(b.kind) ? least : 0, Flag(f))) {
                return;
            }
        }
    }
    for (int i = 0; i < 60 * f.Scale(); ++i) {
        const Batches b = SnakeTiles(f, s, g);
        if (!call(b.m, b.kind, 0, 0, true, 0, 0)) {
            return;
        }
    }
    // Large maps with places of every size, then small ones.
    for (int i = 0; i < 8 * f.Scale(); ++i) {
        Map m;
        const int kind = kKinds[f.Rnd(0, 5)];
        m.w = Choose(f, {226, 226, 160, 100});
        m.h = Choose(f, {m.w, 226});
        // Most tiles are ruled out (0x80000): the few hundred left never make the list step over a batch.
        ResourceTiles(f, s, g, m, kind);
        const int end = m.Tile(0, m.h);
        for (int t = 0; t < end; ++t) {
            if (f.Rnd(0, 99) != 0) {
                *f.At<u32>(kTerrain + static_cast<DWORD>(t) * 4) |= 0x80000u;
            }
        }
        f.Commit(kTerrain, static_cast<DWORD>(end) * 4);
        for (int k = 0; k < 40; ++k) {
            if (!call(m, kind, Spread(f, m.w - 1), Spread(f, m.h - 1), f.Rnd(0, 2) != 0, LeastGrowth(f), Flag(f))) {
                return;
            }
        }
    }
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        Map m;
        const int kind = AnyKind(f);
        m.w = f.Rnd(3, 13);
        m.h = f.Rnd(3, 13);
        m.first = Choose(f, {229, 229, 229 + f.Rnd(0, 200)});
        ResourceTiles(f, s, g, m, kind);
        for (int k = 0; k < 10; ++k) {
            // Now and then another of the kinds, or a number of any size (one of its bits kept off every tile). The last
            // two: numbers of 1 .. 22 bits in turn, so that each size is asked for often enough whatever was drawn.
            const int top = 1 << ((i * 2 + k) % 22);
            const int asked = k >= 8 ? top | f.Rnd(0, top - 1) : f.Rnd(0, 5) ? kind
                : f.Rnd(0, 2) ? Spread(f, 0x3fffff) : Choose(f, {
                kKinds[f.Rnd(0, 5)], 0x20001, 0x120001, 0x1fffff, 0x200003, 0x300001, 0x10000001, -0x7ffffffe, 0});
            if (!call(m, asked, f.Rnd(0, m.w - 1), f.Rnd(0, m.h - 1), f.Rnd(0, 2) != 0, LeastGrowth(f), Flag(f))) {
                return;
            }
        }
    }
}

// --- the nearest road around a rectangle

// One road at a ring from the rectangle, one on a farther ring at times, tiles that are no road beside it (0x44), a
// building of the two types whose neighbor is looked at instead; the farthest ring asked for just enough or one short.
Input RingCase(Feed &f, State &s, std::vector<int> &used, bool change)
{
    Map m;
    if (f.Snapshot()) {
        m.w = Get<s32>(f, kMapWidth);
        m.h = Get<s32>(f, kMapHeight);
        m.first = Get<s32>(f, kMapFirst);
    }
    Input in;
    // (The game asks for rectangles of 1 .. 20 tiles.)
    in.args[2] = Choose(f, {1, 2, 3, 4, f.Rnd(1, 7), Spread(f, 7), f.Rnd(8, 15), f.Rnd(16, 22)});
    int ring = Spread(f, 9);
    if (!f.Snapshot() && change) {
        for (int t : used) {
            const DWORD at = static_cast<DWORD>(t);
            s.Long(kTerrain + at * 4, 0);
            s.Word(kBuildingGrid + at * 2, 0);
            s.Byte(kLabels + at, 0);
            s.Byte(kEdges + at, 0);
        }
        used.clear();
        if (OneIn(f, 30)) {
            m.w = m.h = m.first = 0;
        }
        else {
            m.w = Choose(f, {f.Rnd(5, 30), 226, 226, 100});
            m.h = Choose(f, {f.Rnd(5, 30), 226, 226, 100});
        }
        MapRows(f, s, m, false);
        for (DWORD k = 0; k < 10; ++k) { // the preferred labels, every other dword
            s.Long(kPreferred + k * 8, f.Rnd(1, 12));
            s.Long(kPreferred + k * 8 + 4, f.Rnd(1, 12));
        }
        s.Long(kFoundY, static_cast<s32>(f.Bits()));
        s.Long(kFoundX, static_cast<s32>(f.Bits()));
        s.Long(kGridOffset, static_cast<s32>(f.Bits()));
    }
    in.args[0] = m.w > 0 ? Spread(f, m.w - 1) : Spread(f, 225);
    in.args[1] = m.h > 0 ? Spread(f, m.h - 1) : Spread(f, 225);
    if (!f.Snapshot() && change && m.w > 0) {
        const int roads = Choose(f, {0, 1, 1, 1, 2, 3});
        for (int k = 0; k < roads + 2; ++k) {
            const int r = k == 0 ? ring : ring + f.Rnd(0, 3), size = in.args[2];
            const int along = f.Rnd(-r, size + r < 1 ? 0 : size - 1 + r), side = f.Rnd(0, 3);
            const int x = in.args[0] + (side == 0 ? -r : side == 1 ? size - 1 + r : along);
            const int y = in.args[1] + (side == 2 ? -r : side == 3 ? size - 1 + r : along);
            if (x < 0 || y < 0 || x >= m.w || y >= m.h) {
                continue;
            }
            const int tile = m.Tile(x, y);
            const DWORD at = static_cast<DWORD>(tile);
            const u32 noise = f.Bits() & ~0x44u;
            s.Long(kTerrain + at * 4, static_cast<s32>(noise | (k < roads ? 0x40u : OneIn(f, 2) ? 0x44u : 4u)));
            s.Byte(kLabels + at, f.Rnd(1, 14));
            used.push_back(tile);
            if (k >= roads && OneIn(f, 2)) {
                const int b = f.Rnd(1, 30);
                s.Word(Building(b, 0x10), Choose(f, {0x76, 0x7e, 0x75, 0x77, 0x7d}));
                s.Word(kBuildingGrid + at * 2, b);
                s.Byte(kEdges + at, f.Rnd(0, 255));
            }
        }
    }
    const int asked = OneIn(f, 12) ? -1 : ring;
    in.args[3] = Choose(f, {asked, asked, asked - 1, asked + 1, 0, 2, 5, 0x14, OneIn(f, 20) ? -AnySize(f) % 40 : ring});
    return in;
}

// --- the desirability of the terrain

// What the game's setup fills and 0x4a4c60 reads for a square of one tile: the tiles of the rings 1 .. 6 around it, as
// tile offsets (words, one ring after the other) and as steps (two bytes each, each ring in a place of its own).
void RingTables(State &s)
{
    static constexpr DWORD kOffsets = 0x78ad6c, kSteps[7] = {0, 0x78a3fc, 0x78a3dc, 0x78a3ac, 0x78a36c, 0x78a31c, 0x78a2bc};
    DWORD place = 0;
    for (int r = 1; r <= 6; ++r) {
        DWORD k = 0;
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (dx != -r && dx != r && dy != -r && dy != r) {
                    continue;
                }
                s.Word(kOffsets + place * 2, dx + kRow * dy);
                s.Byte(kSteps[r] + k * 2, dx);
                s.Byte(kSteps[r] + k * 2 + 1, dy);
                ++place;
                ++k;
            }
        }
    }
}
// The four values of the types looked up (0x76, 0x7e, 2, 0x80) and the two beside each: the value, after how many
// rings it changes, by how much, how many rings.
void DesirabilityCosts(Feed &f, State &s)
{
    for (int type : {0x76, 0x7e, 2, 0x80, 1, 0x75, 0x77, 0x7f}) {
        const DWORD at = kCosts + static_cast<DWORD>(type) * 40;
        const int values[6] = {f.Rnd(-9, 9), Choose(f, {f.Rnd(-30, 30), f.Rnd(-30, 30), 0, 120, -120}), Choose(f, {1, 2, 3, 0}),
                               f.Rnd(-6, 6), Choose(f, {0, 1, 2, 3, 6, 7, -1}), f.Rnd(-9, 9)};
        for (DWORD k = 0; k < 6; ++k) {
            s.Long(at + k * 4, values[k]);
        }
    }
}
void TerrainCase(Feed &f, State &s, Grids &g, bool large)
{
    Map m;
    m.w = large ? 226 : f.Rnd(1, 20);
    m.h = large ? 226 : f.Rnd(1, 20);
    if (OneIn(f, 25)) {
        m.w = m.h = m.first = 0;
    }
    else if (OneIn(f, 40)) {
        m.h = -1;
    }
    for (int b = FirstNumber(); b <= 60; ++b) {
        s.Word(Building(b, 0x10), Choose(f, {0x76, 0x7e, 0x76, 0x7e, 0x75, 0x77, 0x7d, 0x7f, 2, f.Rnd(-32768, 32767)}));
    }
    g.Empty(m);
    const int busy = large ? 2 : Choose(f, {5, 30, 60});
    for (int y = 0; y < m.h; ++y) {
        for (int x = 0; x < m.w; ++x) {
            const DWORD at = static_cast<DWORD>(m.Tile(x, y));
            const u32 noise = f.Bits() & ~0x1022u;
            const bool here = f.Rnd(1, 100) <= busy;
            Put<u32>(f, kTerrain + at * 4,
                     noise | (here ? static_cast<u32>(Choose(f, {2, 0x20, 0x1000, 0x22, 0x1002, 0x1020, 0x1022, 0})) : 0u));
            Put<u8>(f, kFlags + at, static_cast<u8>(f.Rnd(0, 0x7f) | (f.Rnd(1, 200) <= busy ? 0x80 : 0)));
            Put<s16>(f, kBuildingGrid + at * 2, static_cast<s16>(f.Rnd(1, 200) <= busy ? GridNumber(f, 1, 60) : 0));
        }
    }
    g.Commit();
    const int rows = m.h + 10 < kRow ? m.h + 10 : kRow;
    for (int t = 0; t < rows * kRow; ++t) {
        *f.At<u8>(kDesirability + static_cast<DWORD>(t)) = static_cast<u8>(Choose(f, {0, f.Rnd(-100, 100), 97, -97}));
    }
    f.Commit(kDesirability, static_cast<DWORD>(rows * kRow));
    s.Long(kGridOffset, static_cast<s32>(f.Bits()));
    DesirabilityCosts(f, s);
    MapRows(f, s, m, OneIn(f, 2));
}

// --- the search with the mask 0x13d

constexpr int kReachMask = 0x13d;
constexpr u32 kTreeBit = 0x10000000;

// The whole table of 228 x 228: about four tiles in five let through, by one bit of the mask or more, some with the
// tree's bit and a building that lets it through (types 0x23, 0x24, 0xd9) or does not. open: every tile, no tree, the
// row before the table closed. The words right before the distances, and those of the queue, are read as distances of
// tiles outside the table: none of them is 0, so that the search does not walk on there.
void ReachTiles(Feed &f, State &s, bool open)
{
    for (int b = FirstNumber(); b <= 60; ++b) {
        s.Word(Building(b, 0x10), Choose(f, {0x23, 0x24, 0xd9, 0x23, 0x22, 0x25, 0xd8, 0xda, 0, -0x27}));
    }
    const int holes = Choose(f, {5, 20, 20, 35});
    for (int t = 0; t < kTiles; ++t) {
        const DWORD at = static_cast<DWORD>(t);
        const bool in = open || f.Rnd(1, 100) > holes;
        const u32 other = f.Bits() & 0xffffu & ~static_cast<u32>(kReachMask);
        const int one = Choose(f, {1, 4, 8, 0x10, 0x20, 0x100, kReachMask, static_cast<int>(f.Bits()) & kReachMask});
        Put<u16>(f, kPass + at * 2, static_cast<u16>(open ? 0xffffu : other | static_cast<u32>(in ? one : 0)));
        const u32 noise = f.Bits() & ~kTreeBit;
        Put<u32>(f, kTerrain + at * 4, noise | (!open && OneIn(f, 4) ? kTreeBit : 0u));
        Put<s16>(f, kBuildingGrid + at * 2, static_cast<s16>(GridNumber(f, 0, 60)));
        Put<u32>(f, kDistances + at * 4, f.Bits() | 1u);
    }
    for (int t = kTiles - 455; t < kTiles; t += 2) {
        u16 *w = f.At<u16>(kPass) + t;
        if (w[-1] == 0 && w[0] == 0) {
            w[0] = 0x2000;
        }
    }
    std::memset(f.At<u8>(kPass - kRow * 2), 0, kRow * 2);
    for (DWORD k = 0; k < 0x200; ++k) {
        Put<u32>(f, kQueue + k * 4, 7);
    }
    f.Commit(kPass - kRow * 2, static_cast<DWORD>(kRow + kTiles) * 2);
    f.Commit(kTerrain, static_cast<DWORD>(kTiles) * 4);
    f.Commit(kBuildingGrid, static_cast<DWORD>(kTiles) * 2);
    f.Commit(kDistances, static_cast<DWORD>(kTiles) * 4);
    f.Commit(kQueue, 0x800);
    s.Long(kSearches, static_cast<s32>(f.Bits()));
    for (DWORD at : {0x102d1f4u, 0x102d1f8u, 0x102d1fcu, 0x10df2c0u}) {
        s.Long(at, static_cast<s32>(f.Bits()));
    }
}
Input ReachArgs(int x1, int y1, int x2, int y2)
{
    Input in;
    in.args[0] = x1;
    in.args[1] = y1;
    in.args[2] = x2;
    in.args[3] = y2;
    return in;
}
// The start on the map; the target near it, anywhere, itself, or before the table ((-2, -2) is what 0x4ab315 gives).
Input ReachCase(Feed &f, int w, int h)
{
    const int x = OneIn(f, 2) ? Spread(f, w - 1) : f.Rnd(0, w - 1), y = OneIn(f, 2) ? Spread(f, h - 1) : f.Rnd(0, h - 1);
    switch (f.Rnd(0, 7)) {
    case 0: return ReachArgs(x, y, f.Rnd(0, w - 1), f.Rnd(0, h - 1));
    case 1: return ReachArgs(x, y, Choose(f, {-2, -2, -1, -3}), Choose(f, {-2, -2, -1, -3}));
    case 2: return ReachArgs(x, y, x, y);
    case 3:
    case 4: return ReachArgs(x, y, Spread(f, w - 1), Spread(f, h - 1));
    default: return ReachArgs(x, y, x + f.Rnd(-6, 6), y + f.Rnd(-6, 6));
    }
}
void ReachSyntheticStates(Feed &f, State &s)
{
    s.Long(kMapFirst, 229);
    for (int e = 0; e < 10 * f.Scale(); ++e) {
        ReachTiles(f, s, false);
        // The last ones with the first tile 0, as a map without a size has it.
        s.Long(kMapFirst, e % 10 == 9 ? 0 : 229);
        for (int i = 0; i < 80; ++i) {
            if (!f.Compare(ReachCase(f, 226, 226))) {
                return;
            }
        }
    }
    s.Long(kMapFirst, 229);
    // Every tile let through and a target that is no tile: the queue's end and its head go round. From x = 112 in
    // the upper half the tile below is the one that takes the last place, from nearly anywhere else the one to the
    // left.
    for (int round = 0; round < 15 * f.Scale(); ++round) {
        ReachTiles(f, s, true);
        for (int x : {112, 112, f.Rnd(0, 111), f.Rnd(113, 225)}) {
            if (!f.Compare(ReachArgs(x, f.Rnd(0, 113), 300, -300))) {
                return;
            }
        }
    }
    // The tile above and the one to the right only from the place right after the table, (-1, 227) with the first tile
    // 229: that start is one tile more than the table has, and with tile 115 closed the one above comes last instead
    // of the one to the right. From tiles 113 and 0, (112, -1) and (-1, -1), it is the tile below and the one to the
    // left. The start's distance is then the queue's first word: every write stays in the distances and the queue.
    const struct {
        int x, y, closed;
    } outside[] = {{112, -1, -1}, {-1, -1, -1}, {-1, 227, -1}, {-1, 227, 115}};
    for (int round = 0; round < 30 * f.Scale(); ++round) {
        for (const auto &o : outside) {
            ReachTiles(f, s, true);
            if (o.closed >= 0) {
                s.Word(kPass + static_cast<DWORD>(o.closed) * 2, 0);
            }
            if (!f.Compare(ReachArgs(o.x, o.y, 300, -300))) {
                return;
            }
        }
    }
    ReachTiles(f, s, false); // what the game's end values run on
}

bool OneCase(Feed &f, State &s, AgoraInput which, std::vector<int> &used, bool change)
{
    Input in;
    switch (which) {
    case kAgoraMonument: in = Monument(f, s, change); break;
    case kAgoraTarget: in = Target(f, s, change); break;
    case kAgoraNeighbors: in = Neighbors(f, s, change); break;
    case kAgoraRing: in = RingCase(f, s, used, change); break;
    default: in = Agora(f, s, which, change); break;
    }
    return f.Compare(in);
}

} // namespace

void AgoraSynthetic(Feed &f, AgoraInput which)
{
    State s(f);
    std::vector<int> used;
    switch (which) {
    case kAgoraFind:
    case kAgoraFindIn:
    case kAgoraExists: ResourceSynthetic(f, s, which); return;
    case kAgoraReach: ReachSyntheticStates(f, s); return;
    case kAgoraTerrain: {
        Grids g(f);
        RingTables(s);
        for (int i = 0; i < 400 * f.Scale(); ++i) {
            TerrainCase(f, s, g, i % 100 == 50);
            if (!f.Compare(Input{})) {
                return;
            }
        }
        return;
    }
    default: break;
    }
    for (int i = 0; i < 3000 * f.Scale(); ++i) {
        if (!OneCase(f, s, which, used, true)) {
            return;
        }
    }
}

// On a snapshot: the first input on the state as it is, then a few fields around the values the function tells apart.
void AgoraReal(Feed &f, AgoraInput which)
{
    State s(f);
    std::vector<int> used;
    const int w = Get<s32>(f, kMapWidth) > 0 ? Get<s32>(f, kMapWidth) : 1;
    const int h = Get<s32>(f, kMapHeight) > 0 ? Get<s32>(f, kMapHeight) : 1;
    const bool overMap = which == kAgoraFind || which == kAgoraFindIn || which == kAgoraExists || which == kAgoraReach;
    const int count = which == kAgoraTerrain ? 3 : overMap ? 14 : 300;
    for (int i = 0; i < count * f.Scale(); ++i) {
        bool ok = true;
        switch (which) {
        case kAgoraFind:
        case kAgoraFindIn:
        case kAgoraExists: {
            Map m;
            m.w = w;
            m.h = h;
            const int kind = kKinds[i % 6];
            // The least growth only as the game gives it: 0 for the veins, 0 or 0xff for the kind 1 (0x4bf144,
            // 0x4bf14d).
            const int least = IsTree(kind) ? Choose(f, {0, 0x63, 0xfe}) : kind == 1 ? Choose(f, {0, 0xff, 0xff}) : 0;
            ok = f.Compare(ResourceInput(f, s, which, m, kind, f.Rnd(0, w - 1), f.Rnd(0, h - 1), true, least, f.Rnd(0, 1)));
            break;
        }
        case kAgoraReach: ok = f.Compare(ReachCase(f, w, h)); break;
        case kAgoraTerrain:
            for (int k = 0; i > 0 && k < 40; ++k) {
                const DWORD at = static_cast<DWORD>(Get<s32>(f, kMapFirst) + f.Rnd(0, w - 1) + kRow * f.Rnd(0, h - 1));
                s.Byte(kFlags + at, Get<u8>(f, kFlags + at) ^ 0x80);
            }
            ok = f.Compare(Input{});
            break;
        default: ok = OneCase(f, s, which, used, i > 0); break;
        }
        s.Back();
        if (!ok) {
            return;
        }
    }
}

bool MonumentStateInDomain(Feed &f, const Input &in)
{
    const int b = in.args[0], good = in.args[1];
    const int count = static_cast<int>(::zeus::kBuildingTable.Count());
    // Nothing is written for building 0 (0x543c39) or a good without a bit (0x543c7c, the table at 0x543cfc).
    if (b == 0 || (good != 9 && good != 0xb && good != 0x10 && good != 0x11 && good != 0x13)) {
        return true;
    }
    if (b < 0 || b >= count) {
        return false; // (no building: its type is not looked at)
    }
    // Nor for any other type (0x5344a0, then 0x543c5f .. 0x543c67).
    const int type = Get<s16>(f, Building(b, 0x10));
    if (!((type >= 0x54 && type <= 0x62) || type == 0x75 || (type >= 0x64 && type <= 0x72))) {
        return true;
    }
    const int owner = b - Get<s16>(f, Building(b, 0x12));
    return owner >= 0 && owner < count;
}

} // namespace zeus::reimpl::offline
