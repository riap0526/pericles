// The offline comparison's inputs for the way of an enemy army over the map (offline_enemy_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The searches check no tile: the start always lies in the map (or, as the game can give it, one tile before it, which
// is still in the grid), and every tile outside the map is closed but in the states that say so. Those open the tiles
// of the row before the grid as well, whose distances lie in the memory the search is declared to write: only with more
// tiles than the queue has places can its tail go round and on while its head has not.
#include "games/zeus/reimpl/offline/offline_enemy_inputs.h"

#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr int kRow = 228;
constexpr DWORD kTiles = 228 * 228;
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapBorder = 0xda2f84;
constexpr DWORD kEnemyGrid = 0x1046820;         // signed byte a tile
constexpr DWORD kEnemyBuildingGrid = 0xd26e98; // word a tile, signed
constexpr DWORD kEnemyFloodCount = 0x102d1c8, kEnemyAnyTarget = 0x10df2c4, kEnemyNoReuse = 0x10df2d8;
constexpr DWORD kEnemyLastX1 = 0x10df2c8, kEnemyLastY1 = 0x10df2cc, kEnemyLastX2 = 0x10df2d0, kEnemyLastY2 = 0x10df2d4;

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
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}

// The state's changes: committed as they are made; on a snapshot what was there is put back by Back().
class State {
public:
    explicit State(Feed &f) : f_(f), keep_(f.Snapshot()) {}
    template <typename V> void Set(DWORD address, V v)
    {
        if (keep_) {
            at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + sizeof v}});
        }
        std::memcpy(f_.At<u8>(address), &v, sizeof v);
        f_.Commit(address, sizeof v);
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

struct MapSize {
    int w = 0, h = 0, first = 0;
    int Tile(int x, int y) const { return first + x + y * kRow; }
};

Input Flood(int x1, int y1, int x2, int y2, int through, int limit)
{
    Input in;
    const int args[] = {x1, y1, x2, y2, through, limit};
    std::copy(std::begin(args), std::end(args), in.args);
    return in;
}

// What the last search left: its numbers (this search's own among them, each of the tests before the search on both
// sides) and the distances at the start and at the target.
void LastSearch(Feed &f, State &s, const MapSize &m, const Input &in)
{
    const bool almost = !OneIn(f, 4); // all the tests pass but for one, at the most
    const int odd = almost ? f.Rnd(0, 9) : -1;
    const auto off = [&](int which) { return almost ? odd == which : OneIn(f, 3); };
    s.Set<u32>(kRoutingFlag, off(0) ? static_cast<u32>(Choose(f, {1, 1, 2, 0x100})) : 0u);
    s.Set<u32>(kEnemyAnyTarget, static_cast<u32>(OneIn(f, 3) ? 1 : Choose(f, {0, 0, 0, 2, 0x101})));
    constexpr DWORD kPlaces[] = {kEnemyLastX1, kEnemyLastY1, kEnemyLastX2, kEnemyLastY2};
    for (int k = 0; k < 4; ++k) {
        s.Set<s32>(kPlaces[k], off(1 + k) ? in.args[k] + Choose(f, {-1, 1, 0x100, 0x10000, -0x10000}) : in.args[k]);
    }
    s.Set<u8>(kEnemyNoReuse, static_cast<u8>(off(5) ? Choose(f, {1, 0x80, 0x10}) : 0));
    const int start = m.Tile(in.args[0], in.args[1]), target = m.Tile(in.args[2], in.args[3]);
    const auto distance = [&](int tile, bool none) {
        if (tile >= -kRow && tile < static_cast<int>(kTiles)) {
            s.Set<u32>(kRoutingDistanceGrid + static_cast<DWORD>(tile) * 4,
                       none ? 0u : static_cast<u32>(Choose(f, {1, 2, 0x100, 0x10000, -1})));
        }
    };
    distance(start, off(6));
    if (target != start) {
        distance(target, off(7));
    }
    s.Set<u32>(kRoutingSearchCount, f.Bits());
    s.Set<u32>(kEnemyFloodCount, f.Bits());
    s.Set<u32>(kRoutingDestOffset, f.Bits());
    s.Set<u32>(kRoutingTail, f.Bits() & 0xffff);
    s.Set<u32>(kRoutingHead, f.Bits() & 0xffff);
}

// A grid of ways that is closed everywhere, and what lies around it: before it no distance is 0 and no way open, after
// it the ways are closed.
void Closed(Feed &f)
{
    std::memset(f.At<u8>(kEnemyGrid - 2 * kRow), 0xff, kTiles + 4 * kRow);
    f.Commit(kEnemyGrid - 2 * kRow, kTiles + 4 * kRow);
    for (DWORD i = 1; i <= 2 * kRow; ++i) {
        *f.At<u32>(kRoutingDistanceGrid - i * 4) = 7;
    }
    f.Commit(kRoutingDistanceGrid - 2 * kRow * 4, 2 * kRow * 4);
}
void SetWay(Feed &f, int tile, int way)
{
    *f.At<s8>(kEnemyGrid + static_cast<DWORD>(tile)) = static_cast<s8>(way);
}

// Ground of every kind around a place, with holes in it; the tiles outside the map stay closed.
void Ground(Feed &f, const MapSize &m, int cx, int cy, int reach, int through)
{
    Closed(f);
    const int holes = Choose(f, {0, 10, 25, 40}), dear = Choose(f, {0, 20, 60, 100}), walls = OneIn(f, 3) ? 15 : 0;
    for (int y = std::max(0, cy - reach); y <= std::min(m.h - 1, cy + reach); ++y) {
        for (int x = std::max(0, cx - reach); x <= std::min(m.w - 1, cx + reach); ++x) {
            const int t = m.Tile(x, y);
            int way = 0;
            if (f.Rnd(0, 99) < holes) {
                way = Choose(f, {-1, -2, 6, 7, 127, -128});
            }
            else if (f.Rnd(0, 99) < dear) {
                way = Choose(f, {1, 2, 3, 4, 5});
            }
            else if (f.Rnd(0, 99) < walls) {
                way = 1;
            }
            SetWay(f, t, way);
            *f.At<s16>(kEnemyBuildingGrid + static_cast<DWORD>(t) * 2) =
                static_cast<s16>(OneIn(f, 3) ? Choose(f, {0, through + 1, through - 1, through ^ 0x100}) : through);
        }
    }
    f.Commit(kEnemyGrid, kTiles);
    f.Commit(kEnemyBuildingGrid, kTiles * 2);
}

MapSize SetMap(Feed &f)
{
    MapSize m;
    m.w = m.h = Choose(f, {74, 110, 146, 174, 202, 226, 226});
    const int edge = (kRow - m.w) / 2;
    m.first = edge * kRow + edge;
    *f.At<s32>(kMapWidth) = m.w;
    *f.At<s32>(kMapHeight) = m.h;
    *f.At<s32>(kMapStartOffset) = m.first;
    f.Commit(kMapWidth, 12);
    return m;
}

int Building(Feed &f) { return Choose(f, {0, 0, 0, 1, 2, 3999, 1 + Spread(f, 3998), 1 + Spread(f, 3998)}); }

// The start is a place in the map, the target near it, anywhere in the map or, as two of the callers give it, before
// the map's first tile; the limit is one of the callers' two or small.
Input FloodArgs(Feed &f, const MapSize &m, int cx, int cy, int through)
{
    const auto in = [](int v, int most) { return std::clamp(v, 0, most - 1); };
    const int x = in(cx + f.Rnd(-8, 8), m.w), y = in(cy + f.Rnd(-8, 8), m.h);
    int x2, y2;
    switch (f.Rnd(0, 7)) {
    case 0: x2 = y2 = -1; break;
    case 1: x2 = y2 = -2; break;
    case 2: x2 = f.Rnd(0, m.w - 1), y2 = f.Rnd(0, m.h - 1); break;
    case 3: x2 = x, y2 = y; break;
    default: x2 = in(cx + f.Rnd(-12, 12), m.w), y2 = in(cy + f.Rnd(-12, 12), m.h); break;
    }
    const int limit = OneIn(f, 3) ? Choose(f, {-1, 0, 1, 2, f.Rnd(3, 60), f.Rnd(3, 600)}) : Choose(f, {600, 100000, 100000});
    return Flood(x, y, x2, y2, through, limit);
}

// Nearly every tile of the grid open, also outside the map, and some of the row before it: as many as the queue has
// places or a few more, so that its tail goes round and, with more, on from its start while the head is still near the
// end. dear: how many of a thousand tiles cost more than the others.
bool FloodWhole(Feed &f, int through)
{
    MapSize m;
    m.w = m.h = 226;
    m.first = kRow + 1;
    *f.At<s32>(kMapWidth) = m.w;
    *f.At<s32>(kMapHeight) = m.h;
    *f.At<s32>(kMapStartOffset) = m.first;
    f.Commit(kMapWidth, 12);
    Closed(f);
    const int dear = Choose(f, {0, 2, 20});
    for (DWORD t = 0; t < kTiles; ++t) {
        const bool costs = f.Rnd(0, 999) < dear;
        SetWay(f, static_cast<int>(t), costs ? (through ? Choose(f, {1, 2}) : Choose(f, {1, 2, 3, 4, 5})) : 0);
        *f.At<s16>(kEnemyBuildingGrid + t * 2) = static_cast<s16>(through);
    }
    // The end of the row before the grid; the row before that one stays closed. Every second tile of it can only be gone
    // into from below, which the open ground of the others hardly ever leaves for last.
    const bool second = OneIn(f, 2);
    const int before = second ? 228 : Choose(f, {0, 1, 20, 100, 228});
    for (int k = 1; k <= before; k += second ? 2 : 1) {
        SetWay(f, -k, 0);
        *f.At<u32>(kRoutingDistanceGrid - static_cast<DWORD>(k) * 4) = 0;
        *f.At<s16>(kEnemyBuildingGrid - static_cast<DWORD>(k) * 2) = static_cast<s16>(through);
    }
    for (int k = f.Rnd(0, second ? 114 : before); k > 0; --k) { // not so many closed that the queue has room for all
        SetWay(f, f.Rnd(0, static_cast<int>(kTiles) - 1), -1);
    }
    f.Commit(kEnemyGrid - kRow, kTiles + kRow);
    f.Commit(kRoutingDistanceGrid - kRow * 4, kRow * 4);
    f.Commit(kEnemyBuildingGrid - kRow * 2, (kTiles + kRow) * 2);
    *f.At<u32>(kRoutingFlag) = 1;
    f.Commit(kRoutingFlag, 4);
    // From the bottom the last tiles are gone into from below, from the top from above.
    const int x = f.Rnd(0, 225), y = second ? f.Rnd(215, 225) : Choose(f, {f.Rnd(0, 225), f.Rnd(0, 25)});
    // Usually a target that is never taken (its own way closed), so that the queue runs empty.
    const Input in = OneIn(f, 6) ? Flood(x, y, f.Rnd(0, 225), f.Rnd(0, 225), through, 100000)
                                 : Flood(x, y, -2, -2, through, 100000);
    return f.Compare(in);
}

// ---- The grid of the ways (0x502ba0 and the two that make all of it) ----

constexpr DWORD kBuildings = 0x92e658, kBuildingBytes = 0x118;
constexpr DWORD kBuildingKind = 0x10, kBuildingPart = 0x12, kBuildingStage = 0x58; // word, word, dword
constexpr int kLastBuilding = 3999;
constexpr DWORD kStageGrid = 0xcb4b08; // byte a tile
constexpr DWORD kModelPointers = 0x640e08, kModelObjects = 0xfe4638, kLayouts = 0xfe5100;
constexpr DWORD kPartBytes = 0x48; // a part of a building's layout: +8 the number of its model, +0x10 its height
constexpr int kParts = 24;

DWORD BuildingAt(int n, DWORD field) { return kBuildings + static_cast<DWORD>(n) * kBuildingBytes + field; }

// The tile's bits: one that decides alone, now and then with any others.
u32 Terrain(Feed &f)
{
    constexpr u32 kOne[] = {0,        0,       0x80000, 0x10004,  0x10000, 4,       0x8000,     0x44,     0x44, 0x40,
                            0x400,    0x200,   8,       8,        8,       8,       8,          8,        8,    8,
                            0x4000,   1,       0x20000, 0x40000,  0x10000000, 0x1000, 0x20,     2,        0x100000,
                            0x20000000, 0x400000, 0x80, 0x100,    0x800,   0x2000,  0x2000000,  0xd2012990u};
    u32 v = kOne[f.Rnd(0, static_cast<int>(sizeof kOne / sizeof kOne[0]) - 1)];
    if (OneIn(f, 4)) {
        v |= kOne[f.Rnd(0, static_cast<int>(sizeof kOne / sizeof kOne[0]) - 1)];
    }
    if (OneIn(f, 12)) {
        v |= f.Bits() & f.Bits();
    }
    return v;
}
// The kind of a building: each the grid asks for, one off it, the monuments' and any other; now and then a word whose low
// byte alone would be one of them.
int Kind(Feed &f)
{
    if (OneIn(f, 16)) {
        return Choose(f, {0x13a, 0x13d, 0x183, 0x1a9, 0x175, 0x154, 0x164, 0x1a4, -0xc6});
    }
    return Choose(f, {0x3a, 0x3d, 0x3e, 0x83, 0xa9, 0x75, 0x24, 0x23, 0xd9, 0x76, 0x7e, 0xa4, 0x3b, 0x3c, 0x25, 0x22,
                      0x54, 0x62, 0x53, 0x63, 0x64, 0x72, 0x73, 0x74, 0x77, f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62),
                      f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62), f.Rnd(0x64, 0x72), f.Rnd(1, 0xe0), f.Rnd(1, 0xe0)});
}

// Every model's object with a table of methods as the game's start sets it, one of each sort the two questions tell
// apart: +0x9c no, yes, or by the building's stage; +0x8c yes or no.
constexpr int kSorts[][2] = {{3, 0x5d9dc0}, {55, 0x5dd9c0}, {7, 0x5da1c0}, {109, 0x5e17c0}, {0, 0x5d9ab0}};
void Models(Feed &f)
{
    for (DWORD k = 0; k < 170; ++k) {
        *f.At<u32>(kModelObjects + k * 16) = 0x5da1c0;
        *f.At<u32>(kModelObjects + k * 16 + 4) = 0x7777;
    }
    for (const auto &sort : kSorts) {
        *f.At<u32>(Get<u32>(f, kModelPointers + static_cast<DWORD>(sort[0]) * 4)) = static_cast<u32>(sort[1]);
    }
    f.Commit(kModelObjects, 170 * 16);
}
// One layout for all the sanctuaries: the model of each part and its height.
void Layout(Feed &f, DWORD layout)
{
    for (int p = 0; p < kParts; ++p) {
        const DWORD at = layout + static_cast<DWORD>(p) * kPartBytes;
        for (DWORD o = 0; o < kPartBytes; o += 4) {
            *f.At<s32>(at + o) = f.Rnd(-3, 300);
        }
        *f.At<s32>(at + 8) = Choose(f, {3, 55, 7, 109, 0, 7, 109, -1, 164, 1007, 122});
        *f.At<s32>(at + 0x10) = f.Rnd(0, 8);
    }
    f.Commit(layout, kParts * kPartBytes);
    for (DWORD kind = 0x54; kind <= 0x75; ++kind) {
        if (kind <= 0x62 || kind == 0x75) {
            *f.At<u32>(kLayouts + 0x270 + kind * 4) = OneIn(f, 12) ? 0u : layout;
            *f.At<s32>(kLayouts + 0x958 + kind * 4) = Choose(f, {kParts, kParts, kParts, 10, 1});
        }
    }
    f.Commit(kLayouts + 0x270, 0x76 * 4);
    f.Commit(kLayouts + 0x958, 0x76 * 4);
}
// The layouts' pointers and counts are the run's own objects' (offline_heap_objects.cpp): put back at the end.
class LayoutsBack {
public:
    explicit LayoutsBack(Feed &f) : f_(f)
    {
        std::memcpy(was_, f.At<u8>(kLayouts + 0x270), sizeof was_);
        std::memcpy(counts_, f.At<u8>(kLayouts + 0x958), sizeof counts_);
    }
    ~LayoutsBack()
    {
        std::memcpy(f_.At<u8>(kLayouts + 0x270), was_, sizeof was_);
        std::memcpy(f_.At<u8>(kLayouts + 0x958), counts_, sizeof counts_);
        f_.Commit(kLayouts + 0x270, sizeof was_);
        f_.Commit(kLayouts + 0x958, sizeof counts_);
    }

private:
    Feed &f_;
    u8 was_[0x76 * 4], counts_[0x76 * 4];
};
// The buildings the tiles stand under: the empty record 0, the first, the last and some between.
std::vector<int> Buildings(Feed &f)
{
    std::vector<int> v = {0, 1, 2, kLastBuilding};
    while (v.size() < 40) {
        v.push_back(1 + Spread(f, kLastBuilding - 1));
    }
    for (const int n : v) {
        *f.At<s16>(BuildingAt(n, kBuildingKind)) = static_cast<s16>(Kind(f));
        *f.At<s16>(BuildingAt(n, kBuildingPart)) =
            static_cast<s16>(OneIn(f, 12) ? Choose(f, {-1, kParts, 300}) : f.Rnd(0, kParts - 1));
        *f.At<s32>(BuildingAt(n, kBuildingStage)) = Choose(f, {0, 1, 3, 4, 7, 8, 12, 15, 16, 40, -1});
        f.Commit(BuildingAt(n, 0), kBuildingBytes);
    }
    return v;
}
// The ground of the tiles x1 .. x2, y1 .. y2 of the map, and ways there that are none the grid can hold.
void Tiles(Feed &f, const MapSize &m, const std::vector<int> &buildings, int x1, int y1, int x2, int y2)
{
    for (int y = std::max(0, y1); y <= std::min(m.h - 1, y2); ++y) {
        const int from = std::max(0, x1), to = std::min(m.w - 1, x2);
        if (from > to) {
            continue;
        }
        const DWORD first = static_cast<DWORD>(m.Tile(from, y)), n = static_cast<DWORD>(to - from + 1);
        for (DWORD t = first; t < first + n; ++t) {
            *f.At<u32>(kTerrainGrid + t * 4) = Terrain(f);
            *f.At<u8>(kStageGrid + t) = static_cast<u8>(Choose(f, {0, 0, 1, 0x80, 255}));
            *f.At<s16>(kEnemyBuildingGrid + t * 2) =
                static_cast<s16>(buildings[f.Rnd(0, static_cast<int>(buildings.size()) - 1)]);
            SetWay(f, static_cast<int>(t), Choose(f, {0x55, 0x2a, -7}));
        }
        f.Commit(kTerrainGrid + first * 4, n * 4);
        f.Commit(kStageGrid + first, n);
        f.Commit(kEnemyBuildingGrid + first * 2, n * 2);
        f.Commit(kEnemyGrid + first, n);
    }
}
Input Rectangle(int x1, int y1, int x2, int y2)
{
    Input in;
    const int args[] = {x1, y1, x2, y2};
    std::copy(std::begin(args), std::end(args), in.args);
    return in;
}
// A rectangle: small, at the map's sides, over them, or with no tile in it.
Input SomeRectangle(Feed &f, const MapSize &m)
{
    int x1 = f.Rnd(0, m.w - 1), y1 = f.Rnd(0, m.h - 1);
    switch (f.Rnd(0, 7)) {
    case 0: x1 = Choose(f, {-1, 0, 1, -5}); break;
    case 1: y1 = Choose(f, {-1, 0, 1, -5}); break;
    case 2: x1 = m.w - 1 - f.Rnd(0, 6); break;
    case 3: y1 = m.h - 1 - f.Rnd(0, 6); break;
    default: break;
    }
    int x2 = x1 + f.Rnd(0, 7), y2 = y1 + f.Rnd(0, 7);
    if (OneIn(f, 10)) {
        x2 = x1 - f.Rnd(1, 3);
    }
    if (OneIn(f, 10)) {
        y2 = y1 - f.Rnd(1, 3);
    }
    if (OneIn(f, 10)) {
        x2 = Choose(f, {m.w - 1, m.w, m.w + 3});
        x1 = std::max(x1, m.w - 12);
    }
    if (OneIn(f, 10)) {
        y2 = Choose(f, {m.h - 1, m.h, m.h + 3});
        y1 = std::max(y1, m.h - 12);
    }
    return Rectangle(x1, y1, x2, y2);
}
MapSize GameMap(Feed &f)
{
    MapSize m;
    m.w = Get<s32>(f, kMapWidth);
    m.h = Get<s32>(f, kMapHeight);
    m.first = Get<s32>(f, kMapStartOffset);
    return m;
}
void SetBorder(Feed &f, const MapSize &m)
{
    *f.At<s32>(kMapBorder) = kRow - m.w;
    f.Commit(kMapBorder, 4);
}

} // namespace

void EnemyGridSynthetic(Feed &f)
{
    const DWORD layout = f.Scratch(kParts * kPartBytes);
    if (layout == 0) {
        return;
    }
    const LayoutsBack back(f);
    Models(f);
    for (int e = 0; e < 60 * f.Scale(); ++e) {
        const MapSize m = SetMap(f);
        SetBorder(f, m);
        Layout(f, layout);
        const std::vector<int> buildings = Buildings(f);
        for (int i = 0; i < 30; ++i) {
            const Input in = SomeRectangle(f, m);
            Tiles(f, m, buildings, in.args[0] - 1, in.args[1] - 1, in.args[2] + 1, in.args[3] + 1);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
void EnemyGridReal(Feed &f)
{
    const MapSize m = GameMap(f);
    State s(f);
    for (int i = 0; i < 150 * f.Scale(); ++i) {
        const Input in = OneIn(f, 40) ? Rectangle(0, 0, m.w - 1, m.h - 1) : SomeRectangle(f, m);
        for (int k = 0; k < 20; ++k) { // ways the grid cannot hold, so that each write shows
            const int x = std::clamp(in.args[0] + f.Rnd(0, 7), 0, m.w - 1);
            const int y = std::clamp(in.args[1] + f.Rnd(0, 7), 0, m.h - 1);
            s.Set<u8>(kEnemyGrid + static_cast<DWORD>(m.Tile(x, y)), 0x55);
        }
        const bool ok = f.Compare(in);
        s.Back();
        if (!ok) {
            return;
        }
    }
}

// The whole grid: nothing given, so each comparison has a map of its own.
void EnemyGridAllSynthetic(Feed &f)
{
    const DWORD layout = f.Scratch(kParts * kPartBytes);
    if (layout == 0) {
        return;
    }
    const LayoutsBack back(f);
    Models(f);
    for (int e = 0; e < 30 * f.Scale(); ++e) {
        const MapSize m = SetMap(f);
        SetBorder(f, m);
        Layout(f, layout);
        std::memset(f.At<u8>(kEnemyGrid), 0x55, kTiles);
        f.Commit(kEnemyGrid, kTiles);
        Tiles(f, m, Buildings(f), 0, 0, m.w - 1, m.h - 1);
        if (!f.Compare(Input{})) {
            return;
        }
    }
}
void EnemyGridAllReal(Feed &f)
{
    State s(f);
    const MapSize m = GameMap(f);
    for (int i = 0; i < 6 * f.Scale(); ++i) {
        for (int k = 0; k < 500; ++k) {
            s.Set<u8>(kEnemyGrid + static_cast<DWORD>(f.Rnd(0, static_cast<int>(kTiles) - 1)), 0x55);
            const DWORD t = static_cast<DWORD>(m.Tile(f.Rnd(0, m.w - 1), f.Rnd(0, m.h - 1)));
            s.Set<u32>(kTerrainGrid + t * 4, Terrain(f) & ~8u); // no building where there is none
        }
        const bool ok = f.Compare(Input{});
        s.Back();
        if (!ok) {
            return;
        }
    }
}

void EnemyFloodSynthetic(Feed &f)
{
    State s(f);
    for (int e = 0; e < 60 * f.Scale(); ++e) {
        const MapSize m = SetMap(f);
        const int through = Building(f);
        const int cx = OneIn(f, 3) ? Spread(f, m.w - 1) : f.Rnd(0, m.w - 1);
        const int cy = OneIn(f, 3) ? Spread(f, m.h - 1) : f.Rnd(0, m.h - 1);
        Ground(f, m, cx, cy, Choose(f, {3, 10, 16, 24}), through);
        for (int i = 0; i < 40; ++i) {
            const Input in = FloodArgs(f, m, cx, cy, through);
            LastSearch(f, s, m, in);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
    // The start one tile before the largest map's first (-1, -1): the grid's first tile.
    for (int i = 0; i < 30 * f.Scale(); ++i) {
        MapSize m;
        do {
            m = SetMap(f);
        } while (m.w != 226);
        Ground(f, m, 0, 0, 12, 0);
        const Input in = Flood(-1, -1, f.Rnd(0, 12), f.Rnd(0, 12), 0, 100000);
        LastSearch(f, s, m, in);
        SetWay(f, 1, Choose(f, {0, 1, 5}));
        SetWay(f, kRow, Choose(f, {0, 3, 4}));
        f.Commit(kEnemyGrid, kRow + 1);
        if (!f.Compare(in)) {
            return;
        }
    }
    for (int i = 0; i < 120 * f.Scale(); ++i) {
        if (!FloodWhole(f, i % 2 == 0 ? Choose(f, {1, 77, 3999}) : 0)) {
            return;
        }
    }
}

// On a snapshot: the game's grid, the start where a figure is or anywhere.
void EnemyFloodReal(Feed &f)
{
    State s(f);
    const MapSize m = GameMap(f);
    for (int i = 0; i < 60 * f.Scale(); ++i) {
        const int cx = f.Rnd(0, m.w - 1), cy = f.Rnd(0, m.h - 1);
        const Input in = FloodArgs(f, m, cx, cy, Building(f));
        LastSearch(f, s, m, in);
        const bool ok = f.Compare(in);
        s.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
