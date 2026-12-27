// The offline comparison's inputs for who can walk on each tile of the map (offline_route_mask_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// What decides is the state of each tile, not the arguments: mostly small rectangles with every tile made anew, and a
// few whole maps. The function keeps the rectangle inside the map itself; the map is one of the game's sizes and the
// buildings on the tiles are numbers of the table. The pointers to what the game allocates lead to objects of the
// run's own (offline_heap_objects.cpp) and, for what those hold too seldom, to small ones made here; each generator
// puts the pointers back at its end.
#include "games/zeus/reimpl/offline/offline_route_mask_inputs.h"

#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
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

constexpr int kRow = 228;
constexpr DWORD kTiles = 228 * 228;
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c;

// A byte, a word or a dword a tile.
constexpr DWORD kBuildingGrid = 0xd26e98, kGrowthGrid = 0xc1c648, kEdgeGrid = 0xd404b8, kFlagsGrid = 0xd00d68;
constexpr DWORD kImageGrid = 0xd4cfc8, kObjectGrid = 0x666930;
constexpr DWORD kRepairs = 0x10df2dc;

constexpr DWORD kGroupList = 0x12ef940, kGroupCount = 0x12fc574; // image pack 5: its groups, 8 bytes each
constexpr u32 kPackImages = 0x14000;                             // its first image's number
constexpr int kGroups = 24;                                      // of the table made here

constexpr DWORD kBuildings = 0x92e658, kBuildingBytes = 0x118;
constexpr DWORD kBuildingTile = 0xc, kBuildingKind = 0x10, kBuildingPart = 0x12, kBuildingStage = 0x58;
constexpr int kLastBuilding = 3999;
constexpr DWORD kTrackTiles = 0x642388; // by the part of a building of the kind 0xc7: eight offsets from its tile

constexpr DWORD kModelPointers = 0x640e08, kModelObjects = 0xfe4638, kLayouts = 0xfe5100;
constexpr DWORD kPartBytes = 0x48; // a part of a monument's layout: +8 the number of its model, +0x10 its height
constexpr int kParts = 24;
constexpr DWORD kLayoutKinds = 0x76;

constexpr DWORD kObjectBytes = 0x1c, kObjectByte = 0x18; // a tile's small object, and the byte of it that is read
constexpr int kZeroObjects = 3, kObjects = 8;            // the ones made here, the first with 0 there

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
DWORD BuildingAt(int n, DWORD field) { return kBuildings + static_cast<DWORD>(n) * kBuildingBytes + field; }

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
    // A value of a tile: on the exe's own data the grids are committed by whole rows (CommitTiles).
    template <typename V> void SetTile(DWORD grid, DWORD tile, V v)
    {
        const DWORD address = grid + tile * static_cast<DWORD>(sizeof v);
        if (keep_) {
            Set(address, v);
        }
        else {
            std::memcpy(f_.At<u8>(address), &v, sizeof v);
        }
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
void CommitTiles(Feed &f, DWORD first, DWORD n)
{
    for (const DWORD grid : {kTerrainGrid, kImageGrid, kObjectGrid}) {
        f.Commit(grid + first * 4, n * 4);
    }
    for (const DWORD grid : {kBuildingGrid, kRoutingBits}) {
        f.Commit(grid + first * 2, n * 2);
    }
    for (const DWORD grid : {kRandomGrid, kGrowthGrid, kEdgeGrid, kFlagsGrid}) {
        f.Commit(grid + first, n);
    }
}

// The pointers to the run's own heap objects, and their counts: put back at the end.
class PointersBack {
public:
    explicit PointersBack(Feed &f) : f_(f)
    {
        for (const Range &r : kRanges) {
            was_.insert(was_.end(), f.At<u8>(r.address), f.At<u8>(r.address) + r.size);
        }
    }
    ~PointersBack()
    {
        const u8 *from = was_.data();
        for (const Range &r : kRanges) {
            std::memcpy(f_.At<u8>(r.address), from, r.size);
            f_.Commit(r.address, r.size);
            from += r.size;
        }
    }
    PointersBack(const PointersBack &) = delete;
    PointersBack &operator=(const PointersBack &) = delete;
    // What the dword held before (of the first four ranges).
    u32 Was(DWORD address) const
    {
        const u8 *from = was_.data();
        for (const Range &r : kRanges) {
            if (address >= r.address && address - r.address < r.size) {
                u32 v;
                std::memcpy(&v, from + (address - r.address), 4);
                return v;
            }
            from += r.size;
        }
        return 0;
    }

private:
    struct Range {
        DWORD address, size;
    };
    static constexpr Range kRanges[] = {{kLayouts + 0x270, kLayoutKinds * 4},
                                        {kLayouts + 0x958, kLayoutKinds * 4},
                                        {kGroupList, 4},
                                        {kGroupCount, 4},
                                        {kObjectGrid, kTiles * 4}};
    Feed &f_;
    std::vector<u8> was_;
};

struct MapSize {
    int w = 0, h = 0, first = 0;
    int Tile(int x, int y) const { return first + x + y * kRow; }
};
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
MapSize GameMap(Feed &f)
{
    MapSize m;
    m.w = Get<s32>(f, kMapWidth);
    m.h = Get<s32>(f, kMapHeight);
    m.first = Get<s32>(f, kMapStartOffset);
    return m;
}

// The tile's bits: one that decides alone, or two that do together, now and then with any others.
u32 Terrain(Feed &f)
{
    static constexpr u32 kSome[] = {
        0,          0,          0x80000, 0x10004,           // the two that end it first
        0x440,      0x440,      0x800440, 0x448,            // a road of the kind that sets the word
        0x40,       0x48,       0x48,    0x48,     0x48,    0x8040, 0x8048, 0x800448, // the others, on a building too
        0x400,      0x20,       0x200,   0x20000,  0x20000, // the rules before the buildings'
        0x10000000, 0x10000008,                             // 0x10000000 is asked for before them
        8,          8,          8,       8,        8,       8,      8,      8,        // the buildings
        8,          8,          8,       8,        0x8000,  0x8000, 0x8008,
        0x10000,    4,          1,       0x1000,   0x40000, 5,      0x1004, 0x40004, 0x20004, // the last ones
        2,          0x100000,   0x4000,  0x800000, 0x20000000, 0x400000, 0x1000000,
        0x10,       0x80,       0x100,   0x800,    0x2000,  0x2000000, 0x40000000, 0x80000000}; // none looks at these
    const auto one = [&f] { return kSome[f.Rnd(0, static_cast<int>(std::size(kSome)) - 1)]; };
    u32 v = one();
    if (OneIn(f, 5)) {
        v |= one();
    }
    if (OneIn(f, 14)) {
        v |= f.Bits() & f.Bits() & f.Bits();
    }
    if (OneIn(f, 6)) {
        v |= f.Bits() & 0xd2002990u; // no rule looks at them: the answer is the same with them
    }
    return v;
}
// The kind of a building: each the rules ask for, one off it (also in the high byte: it is a word), the monuments'
// and any other.
int Kind(Feed &f)
{
    return Choose(f, {0x7b, 0xa4, 0x24, 0x23, 0xd9, 0x76, 0x7e, 0x86, 0xc7, 0xc7, 0xc7, 0xc7, 0xc7, 0xc7,
                      0x7a, 0x7c, 0xa3, 0xa5, 0x22, 0x25, 0xd8, 0xda, 0x75, 0x77, 0x7d, 0x7f, 0x85, 0x87, 0xc6, 0xc8,
                      0x17b, 0x1a4, 0x186, 0x1c7, 0x54, 0x62, 0x53, 0x63, 0x64, 0x72, 0x73, 0x75,
                      f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62), f.Rnd(0x64, 0x72), f.Rnd(0x64, 0x72),
                      f.Rnd(0x64, 0x72), f.Rnd(1, 0xe0), f.Rnd(1, 0xe0)});
}

// Every model's object with a table of methods as the game's start sets it, one of each sort the question (+0x9c) tells
// apart: no, yes, or by the building's stage.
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
// The monuments' layouts: mostly one made here for all of them (the model of each part and its height), now and then
// none or the run's own.
void Layout(Feed &f, const PointersBack &was, DWORD layout)
{
    for (int p = 0; p < kParts; ++p) {
        const DWORD at = layout + static_cast<DWORD>(p) * kPartBytes;
        for (DWORD o = 0; o < kPartBytes; o += 4) {
            *f.At<s32>(at + o) = f.Rnd(-3, 300);
        }
        *f.At<s32>(at + 8) = Choose(f, {3, 55, 55, 7, 109, 0, 7, 109, -1, 164, 1007, 122});
        *f.At<s32>(at + 0x10) = f.Rnd(0, 8);
    }
    f.Commit(layout, kParts * kPartBytes);
    for (DWORD kind = 0x54; kind < kLayoutKinds; ++kind) {
        if (kind == 0x63 || kind == 0x73 || kind == 0x74) {
            continue;
        }
        const DWORD pointer = kLayouts + 0x270 + kind * 4, count = kLayouts + 0x958 + kind * 4;
        const int which = f.Rnd(0, 11);
        *f.At<u32>(pointer) = which == 0 ? 0u : which < 3 ? was.Was(pointer) : layout;
        *f.At<u32>(count) = which < 3 ? was.Was(count) : static_cast<u32>(Choose(f, {kParts, kParts, kParts, 10, 1}));
    }
    f.Commit(kLayouts + 0x270, kLayoutKinds * 4);
    f.Commit(kLayouts + 0x958, kLayoutKinds * 4);
}
// The small objects made here: with 0 where it is read and something else beside it, or the other way round.
void Objects(Feed &f, DWORD objects)
{
    for (int k = 0; k < kObjects; ++k) {
        const DWORD at = objects + static_cast<DWORD>(k) * kObjectBytes;
        const bool zero = k < kZeroObjects;
        std::memset(f.At<u8>(at), zero ? 0x5a : 0, kObjectBytes);
        *f.At<u8>(at + kObjectByte) = zero ? 0 : static_cast<u8>(Choose(f, {1, 2, 7, 0x10, 0x80, 0xff}));
    }
    f.Commit(objects, kObjects * kObjectBytes);
}
// The groups of the image pack: the run's own or a table made here, and how many there are said to be, about the two
// numbers asked for (9 and 17). Every entry that can be read is there, however many are said.
void Groups(Feed &f, State &s, const PointersBack &was, DWORD table)
{
    for (int k = 0; k < kGroups; ++k) {
        *f.At<u32>(table + static_cast<DWORD>(k) * 8) = f.Bits();
        *f.At<u32>(table + static_cast<DWORD>(k) * 8 + 4) = OneIn(f, 8) ? f.Bits() : f.Bits() & 0x3fff;
    }
    f.Commit(table, kGroups * 8);
    s.Set<u32>(kGroupList, OneIn(f, 3) ? was.Was(kGroupList) : table);
    s.Set<s32>(kGroupCount, Choose(f, {221, 221, 24, 8, 9, 10, 16, 17, 18, 1, 0, -1}));
}
// The number the images of the tiles with a small object are counted from.
u32 ObjectImages(Feed &f)
{
    const u32 list = Get<u32>(f, kGroupList);
    return list == 0 ? 0 : Get<u32>(f, list + (Get<s32>(f, kGroupCount) >= 17 ? 0x88 : 0) + 4) + kPackImages;
}
// The buildings the tiles stand under: the first, the last and some between.
std::vector<int> Buildings(Feed &f)
{
    std::vector<int> v = {1, 2, kLastBuilding};
    while (v.size() < 60) {
        v.push_back(1 + Spread(f, kLastBuilding - 1));
    }
    for (const int n : v) {
        const int kind = Kind(f);
        *f.At<s32>(BuildingAt(n, kBuildingTile)) = f.Rnd(0, static_cast<int>(kTiles) - 1);
        *f.At<s16>(BuildingAt(n, kBuildingKind)) = static_cast<s16>(kind);
        *f.At<s16>(BuildingAt(n, kBuildingPart)) = static_cast<s16>(
            kind == 0xc7 ? f.Rnd(0, 7) : OneIn(f, 12) ? Choose(f, {-1, kParts, 300}) : f.Rnd(0, kParts - 1));
        *f.At<s32>(BuildingAt(n, kBuildingStage)) = Choose(f, {0, 0, 1, 3, 4, 7, 8, 12, 15, 16, 40, -1});
        f.Commit(BuildingAt(n, 0), kBuildingBytes);
    }
    return v;
}
// One tile: everything the rules read there, and in what they write something else than they write.
void SetTile(Feed &f, State &s, DWORD t, const std::vector<int> &buildings, DWORD objects, u32 images)
{
    s.SetTile<u32>(kTerrainGrid, t, Terrain(f));
    const int building = OneIn(f, 5) ? 0 : buildings[f.Rnd(0, static_cast<int>(buildings.size()) - 1)];
    s.SetTile<s16>(kBuildingGrid, t, static_cast<s16>(building));
    if (building != 0 && Get<s16>(f, BuildingAt(building, kBuildingKind)) == 0xc7 && OneIn(f, 2)) {
        // Where the tile is one the building lists, one beside it, or the building's own.
        const DWORD part = static_cast<DWORD>(Get<s16>(f, BuildingAt(building, kBuildingPart)) & 7);
        const int listed = Get<s32>(f, kTrackTiles + part * 32 + static_cast<DWORD>(f.Rnd(0, 7)) * 4);
        s.Set<s32>(BuildingAt(building, kBuildingTile),
                   static_cast<s32>(t) - (OneIn(f, 5) ? 0 : listed + (OneIn(f, 4) ? Choose(f, {-1, 1, 4}) : 0)));
    }
    constexpr u16 kLeft[] = {0, 0, 0, 0xffff, 0x1400};
    const int left = f.Rnd(0, 7);
    s.SetTile<u16>(kRoutingBits, t, static_cast<u16>(left < 5 ? kLeft[left] : f.Bits() & f.Bits()));
    s.SetTile<u8>(kEdgeGrid, t, static_cast<u8>(f.Bits() | 1));
    s.SetTile<u8>(kFlagsGrid, t, static_cast<u8>(f.Bits() | (1u << f.Rnd(0, 3))));
    s.SetTile<u8>(kRandomGrid, t, static_cast<u8>(f.Bits()));
    s.SetTile<u8>(kGrowthGrid, t, static_cast<u8>(Choose(f, {0xff, 0xff, 0xff, 0, 1, 0xfe, 0x7f})));
    const int object = f.Rnd(0, 7);
    if (object != 0) { // 0: what the run has there
        const int which = object < 4 ? f.Rnd(0, kZeroObjects - 1) : f.Rnd(kZeroObjects, kObjects - 1);
        s.SetTile<u32>(kObjectGrid, t, object < 6 ? objects + static_cast<DWORD>(which) * kObjectBytes : 0u);
    }
    constexpr u32 kFar[] = {0x7fffffffu, 0x80000000u, 0x80000006u};
    const u32 place = OneIn(f, 10) ? kFar[f.Rnd(0, 2)]
                      : OneIn(f, 12) ? f.Bits()
                                     : static_cast<u32>(f.Rnd(-2, 14));
    s.SetTile<u32>(kImageGrid, t, images + place);
}
void SetTiles(Feed &f, State &s, const MapSize &m, const std::vector<int> &buildings, DWORD objects, int x1, int y1,
              int x2, int y2)
{
    const u32 images = ObjectImages(f);
    const int from = std::max(0, x1), to = std::min(m.w - 1, x2);
    if (from > to) {
        return;
    }
    for (int y = std::max(0, y1); y <= std::min(m.h - 1, y2); ++y) {
        const DWORD first = static_cast<DWORD>(m.Tile(from, y)), n = static_cast<DWORD>(to - from + 1);
        for (DWORD t = first; t < first + n; ++t) {
            SetTile(f, s, t, buildings, objects, images);
        }
        CommitTiles(f, first, n);
    }
}
void SetRepairs(Feed &f, State &s)
{
    s.Set<s32>(kRepairs, OneIn(f, 3) ? static_cast<s32>(f.Bits()) : Choose(f, {0, 1, -1, 0x7fffffff, 0xff, 0xffff}));
}

Input Rectangle(Feed &f, int x1, int y1, int x2, int y2)
{
    Input in;
    const int unused = OneIn(f, 8) ? static_cast<int>(f.Bits()) : Choose(f, {1, 1, 1, 0, 0, 2, -1});
    const int args[] = {x1, y1, x2, y2, unused};
    std::copy(std::begin(args), std::end(args), in.args);
    return in;
}
// The whole map as its caller gives it, or a little more.
Input WholeMap(Feed &f, const MapSize &m)
{
    return OneIn(f, 2) ? Rectangle(f, 0, 0, m.w - 1, m.h - 1)
                       : Rectangle(f, Choose(f, {-1, 0, -2}), Choose(f, {-1, 0, -2}), m.w - 1 + f.Rnd(0, 3),
                                   m.h - 1 + f.Rnd(0, 3));
}
// A small rectangle: anywhere (small numbers as often as large ones), at the map's sides, over them, or with no tile.
Input SomeRectangle(Feed &f, const MapSize &m)
{
    int x1 = OneIn(f, 2) ? Spread(f, m.w - 1) : f.Rnd(0, m.w - 1);
    int y1 = OneIn(f, 2) ? Spread(f, m.h - 1) : f.Rnd(0, m.h - 1);
    if (OneIn(f, 6)) {
        x1 = Choose(f, {-1, -1, 0, 1, -2, -3, -5});
    }
    if (OneIn(f, 6)) {
        y1 = Choose(f, {-1, -1, 0, 1, -2, -3, -5});
    }
    if (OneIn(f, 8)) {
        x1 = m.w - 1 - f.Rnd(0, 6);
    }
    if (OneIn(f, 8)) {
        y1 = m.h - 1 - f.Rnd(0, 6);
    }
    int x2 = x1 + f.Rnd(0, 7), y2 = y1 + f.Rnd(0, 7);
    if (OneIn(f, 14)) {
        x2 = x1 - f.Rnd(1, 3);
    }
    if (OneIn(f, 14)) {
        y2 = y1 - f.Rnd(1, 3);
    }
    if (OneIn(f, 8)) {
        x2 = Choose(f, {m.w - 1, m.w, m.w + 1, m.w + 3, 1000});
        x1 = std::max(x1, m.w - f.Rnd(-1, 8));
    }
    if (OneIn(f, 8)) {
        y2 = Choose(f, {m.h - 1, m.h, m.h + 1, m.h + 3, 1000});
        y1 = std::max(y1, m.h - f.Rnd(-1, 8));
    }
    return Rectangle(f, x1, y1, x2, y2);
}

// Every tile's bits something else, those outside the map too.
void OldBits(Feed &f)
{
    for (DWORD t = 0; t < kTiles; ++t) {
        *f.At<u16>(kRoutingBits + t * 2) = static_cast<u16>(f.Bits() | 1);
    }
    f.Commit(kRoutingBits, kTiles * 2);
}

// What the generators on the exe's own data make once: the memory of their own and the models.
struct World {
    explicit World(Feed &f)
        : layout(f.Scratch(kParts * kPartBytes)), objects(f.Scratch(kObjects * kObjectBytes)),
          groups(f.Scratch(kGroups * 8)), was(f), ok(layout != 0 && objects != 0 && groups != 0)
    {
    }
    DWORD layout, objects, groups;
    PointersBack was;
    bool ok;
};
std::vector<int> NewState(Feed &f, State &s, const World &w)
{
    Layout(f, w.was, w.layout);
    Objects(f, w.objects);
    Groups(f, s, w.was, w.groups);
    return Buildings(f);
}

} // namespace

void RouteMaskSynthetic(Feed &f)
{
    const World w(f);
    if (!w.ok) {
        return;
    }
    State s(f);
    Models(f);
    for (int e = 0; e < 60 * f.Scale(); ++e) {
        const MapSize m = SetMap(f);
        const std::vector<int> buildings = NewState(f, s, w);
        for (int i = 0; i < 30; ++i) {
            const Input in = SomeRectangle(f, m);
            SetTiles(f, s, m, buildings, w.objects, in.args[0] - 1, in.args[1] - 1, std::min(in.args[2], m.w + 1) + 1,
                     std::min(in.args[3], m.h + 1) + 1);
            SetRepairs(f, s);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
    for (int e = 0; e < 30 * f.Scale(); ++e) {
        const MapSize m = SetMap(f);
        const std::vector<int> buildings = NewState(f, s, w);
        SetTiles(f, s, m, buildings, w.objects, 0, 0, m.w - 1, m.h - 1);
        SetRepairs(f, s);
        if (!f.Compare(WholeMap(f, m))) {
            return;
        }
    }
}

// On a snapshot: the game's map and buildings, some tiles of the rectangle made anew.
void RouteMaskReal(Feed &f)
{
    const World w(f);
    if (!w.ok) {
        return;
    }
    State s(f);
    const MapSize m = GameMap(f);
    Objects(f, w.objects);
    for (int i = 0; i < 150 * f.Scale(); ++i) {
        const Input in = i % 40 == 39 ? WholeMap(f, m) : SomeRectangle(f, m);
        std::vector<int> buildings = {1, kLastBuilding};
        while (buildings.size() < 12) {
            buildings.push_back(1 + Spread(f, kLastBuilding - 1));
        }
        if (OneIn(f, 3)) {
            Groups(f, s, w.was, w.groups);
        }
        const u32 images = ObjectImages(f);
        for (int k = f.Rnd(0, 12); k > 0; --k) {
            const int x = std::clamp(in.args[0] + f.Rnd(0, 7), 0, m.w - 1);
            const int y = std::clamp(in.args[1] + f.Rnd(0, 7), 0, m.h - 1);
            SetTile(f, s, static_cast<DWORD>(m.Tile(x, y)), buildings, w.objects, images);
        }
        for (int k = 0; k < 12; ++k) { // elsewhere only old bits, so that each write shows
            const int x = std::clamp(in.args[0] + f.Rnd(0, 7), 0, m.w - 1);
            const int y = std::clamp(in.args[1] + f.Rnd(0, 7), 0, m.h - 1);
            s.Set<u16>(kRoutingBits + static_cast<DWORD>(m.Tile(x, y)) * 2, static_cast<u16>(OneIn(f, 2) ? 0 : 0x1400));
        }
        SetRepairs(f, s);
        const bool ok = f.Compare(in);
        s.Back();
        if (!ok) {
            return;
        }
    }
}

// The whole map: nothing given, so each comparison has a map of its own.
void RouteMaskAllSynthetic(Feed &f)
{
    const World w(f);
    if (!w.ok) {
        return;
    }
    State s(f);
    Models(f);
    for (int e = 0; e < 30 * f.Scale(); ++e) {
        const MapSize m = SetMap(f);
        const std::vector<int> buildings = NewState(f, s, w);
        SetTiles(f, s, m, buildings, w.objects, 0, 0, m.w - 1, m.h - 1);
        OldBits(f);
        SetRepairs(f, s);
        if (!f.Compare(Input{})) {
            return;
        }
    }
}
void RouteMaskAllReal(Feed &f)
{
    const World w(f);
    if (!w.ok) {
        return;
    }
    State s(f);
    const MapSize m = GameMap(f);
    Objects(f, w.objects);
    for (int i = 0; i < 6 * f.Scale(); ++i) {
        std::vector<int> buildings = {1, kLastBuilding};
        while (buildings.size() < 40) {
            buildings.push_back(1 + Spread(f, kLastBuilding - 1));
        }
        if (i % 3 == 2) {
            Groups(f, s, w.was, w.groups);
        }
        const u32 images = ObjectImages(f);
        for (int k = 0; k < (i == 0 ? 0 : 300); ++k) { // the first time the game's own map
            const DWORD t = static_cast<DWORD>(m.Tile(f.Rnd(0, m.w - 1), f.Rnd(0, m.h - 1)));
            SetTile(f, s, t, buildings, w.objects, images);
        }
        for (int k = 0; k < 300; ++k) { // also outside the map
            s.Set<u16>(kRoutingBits + static_cast<DWORD>(f.Rnd(0, static_cast<int>(kTiles) - 1)) * 2, 0x5555);
        }
        SetRepairs(f, s);
        const bool ok = f.Compare(Input{});
        s.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
