// The offline comparison's inputs for the jobs of the building sites and the map (offline_site_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states are built for what each function tells apart: a circuit that closes, or is broken in one place,
// with the step limit just enough or one short; roads around one of the two places looked at; as many regions as the
// list of the ten largest holds and more, equal ones among them. On a snapshot the state is the game's but for a few
// fields, put back after each comparison.
#include "games/zeus/reimpl/offline/offline_site_inputs.h"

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
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kHighest = 0x91ebf8;
constexpr int kLastBuilding = 3999;
constexpr DWORD kMonth = 0x91ec08, kDay = 0x91ec0c;
constexpr DWORD kTierThis = 0xff80d0, kHarvestThis = 0xdb68aa, kSize = 0x782f18, kTiers = 0x6429e8;
constexpr DWORD kCircuitStart = 0xfe93c8, kCircuitLevel = 0xfe6a5c;
constexpr DWORD kGrid = 0xd26e98, kTerrain = 0xcce128, kEdges = 0xd404b8, kPass = 0x105fe40;
constexpr DWORD kLabels = 0xc4f288, kSubLabels = 0xc42778, kLargest = 0xfeb0fc, kRegionNumbers = 0x91d880;
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kMapGap = 0xda2f84;
constexpr DWORD kFoundY = 0xf13940, kFoundX = 0xf13944, kRingOffsets = 0x5f1680, kPartSize = 0x5f6d68;
constexpr DWORD kCities = 0x8fbac0, kCitySize = 0x23c, kArmies = 0xdb7b40, kArmySize = 0x9c;
constexpr int kCitiesAll = 22, kLastArmy = 99, kRow = 228, kTiles = kRow * kRow;
constexpr int kCircuitType = 0xc7;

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
template <typename V> void Set(Feed &f, DWORD address, V v) // written and committed
{
    Put<V>(f, address, v);
    f.Commit(address, sizeof v);
}
DWORD Field(int b, DWORD field) { return kBuildings + static_cast<DWORD>(b) * kBuildingSize + field; }
void Byte(Feed &f, DWORD address, int v) { Put<u8>(f, address, static_cast<u8>(v)); }
void Word(Feed &f, DWORD address, int v) { Put<s16>(f, address, static_cast<s16>(v)); }

// Bytes of the state as they were, to put back after a comparison on a snapshot.
class Kept {
public:
    explicit Kept(Feed &f) : f_(f) {}
    void Keep(DWORD address, DWORD n) { at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}}); }
    template <typename V> void Change(DWORD address, V v)
    {
        Keep(address, sizeof v);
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

// A building's number 0 .. 3999, as often in each range 2^b .. 2^(b+1) - 1 as in any other.
int AnyBuilding(Feed &f)
{
    const int b = f.Rnd(0, 11);
    const int v = f.Rnd(b == 0 ? 0 : 1 << b, (2 << b) - 1);
    return v < kLastBuilding ? v : kLastBuilding;
}

// The highest building number in use: a few tens mostly; none, below 0 and all of the table at times.
int Highest(Feed &f)
{
    if (f.Rnd(0, 59) == 0) {
        return f.Rnd(0, 1) ? kLastBuilding : f.Rnd(100, kLastBuilding);
    }
    return Choose(f, {f.Rnd(1, 60), f.Rnd(1, 60), f.Rnd(1, 60), f.Rnd(1, 8), f.Rnd(1, 8), Choose(f, {0, 1, 2, -1, -1000})});
}

// --- the circuit

// The level's value: both sides of every step of the tiers (0x56f277 .. 0x56f301); at times a little below 0, which
// has no row because the comparisons are signed (0x56f27c, 0x56fc76): as an unsigned number it would have the last.
int TierSize(Feed &f)
{
    if (f.Rnd(0, 11) == 0) {
        return -f.Rnd(1, 3);
    }
    return Choose(f, {f.Rnd(0, 3), Choose(f, {3, 4, 5}), Choose(f, {11, 12, 13}), Choose(f, {23, 24, 25}),
                      Choose(f, {35, 36, 37}), Choose(f, {59, 60, 61}), Choose(f, {99, 100, 101}),
                      Choose(f, {199, 200, 201}), BySize(f)});
}
// The tier's row of the table (-1: none, below 4).
int TierRow(int size)
{
    return size < 4 ? -1 : size < 0xc ? 0 : size < 0x18 ? 1 : size < 0x24 ? 2 : size < 0x3c ? 3 : size < 0x64 ? 4
                                                                                             : size < 0xc8     ? 5
                                                                                                               : 6;
}

struct Block {
    int tile, mode;
};
// The blocks (each four tiles across) of a rectangle's edge, clockwise from its top left: the modes of 0x56f0d0 that
// lead round it either way (0 and 4 along a row, 2 and 6 along a column, 1, 3 and 5 at three corners, any other
// at the top left one).
std::vector<Block> Rectangle(Feed &f, int w, int h)
{
    const int x0 = f.Rnd(0, kRow - 1 - 4 * (w - 1)), y0 = f.Rnd(0, kRow - 1 - 4 * (h - 1));
    std::vector<Block> v;
    const auto add = [&](int i, int j, int mode) { v.push_back({x0 + 4 * i + kRow * (y0 + 4 * j), mode}); };
    add(0, 0, Choose(f, {7, 7, 8, -1, 0x100}));
    for (int i = 1; i < w - 1; ++i) {
        add(i, 0, f.Rnd(0, 1) * 4);
    }
    add(w - 1, 0, 1);
    for (int j = 1; j < h - 1; ++j) {
        add(w - 1, j, 2 + f.Rnd(0, 1) * 4);
    }
    add(w - 1, h - 1, 3);
    for (int i = w - 2; i > 0; --i) {
        add(i, h - 1, f.Rnd(0, 1) * 4);
    }
    add(0, h - 1, 5);
    for (int j = h - 2; j > 0; --j) {
        add(0, j, 2 + f.Rnd(0, 1) * 4);
    }
    return v;
}

// The tile a building names with +0x26 (x) and +0x28 (y): first + x + 228 * y. Both are signed words that nothing
// checks (0x56f346, 0x56f353, 0x5b05b9, 0x5b05cc); now and then one or both are below 0, with a first tile far enough
// on that the tile named is still one of the map (0 .. 51983): the inputs write the terrain there.
struct NamedTile {
    int x, y, first;
    DWORD Tile() const { return static_cast<DWORD>(first + x + kRow * y); }
};
NamedTile Named(Feed &f)
{
    NamedTile t{};
    if (f.Rnd(0, 5)) {
        t.x = f.Rnd(0, 226);
        t.y = f.Rnd(0, 226);
        t.first = Choose(f, {229, 229, 0});
        return t;
    }
    const int which = f.Rnd(1, 3); // 1: x, 2: y, 3: both
    t.x = (which & 1) ? -f.Rnd(1, 200) : f.Rnd(0, 226);
    t.y = (which & 2) ? -f.Rnd(1, 8) : f.Rnd(0, 200);
    t.first = kRow * 10;
    return t;
}

// The two conditions of 0x56f270 after the walk, for the start: a road at the tile its +0x26, +0x28 name, and +0x74 (in
// hundredths) at least the tier's +0x10; the level's byte around that number.
void CircuitStart(Feed &f, int start, int size, bool good)
{
    const int row = TierRow(size);
    const int need = row < 0 ? 0 : Get<s32>(f, kTiers + static_cast<DWORD>(row) * 20 + 0x10);
    const NamedTile at = Named(f);
    Set<s32>(f, kMapFirst, at.first);
    Word(f, Field(start, 0x26), at.x);
    Word(f, Field(start, 0x28), at.y);
    Word(f, Field(start, 0x74), good ? Choose(f, {need * 100, need * 100 + 1, need * 100 + 99, 32767})
                                     : Choose(f, {need * 100 - 1, need * 100 - 1, need * 100, 0, -1, -100, -32768}));
    f.Commit(Field(start, 0), kBuildingSize);
    const u32 other = f.Bits() & ~0x40u;
    Set<u32>(f, kTerrain + at.Tile() * 4, good || f.Rnd(0, 1) ? other | 0x40u : other);
    Byte(f, kCircuitLevel, Choose(f, {need - 1, need, need + 1, 0, -1, 127, -128, f.Rnd(0, 255)}));
    f.Commit(kCircuitLevel, 1);
    Put<u32>(f, kTierThis + 4, f.Bits());
    f.Commit(kTierThis + 4, 4);
}

// The record "building" -k, k 1 .. kInFront: what lies right before the building table, wherever that is now. The
// original reads the grid as signed words (0x56f1ed) and does not check them, so a number below 0 takes it there. Only
// these few: the 53,600 bytes before the table hold them (the storage records; with the larger tables a gap as
// long). Below -19403 the record would lie before the image (0x400000), where the original itself faults.
constexpr int kInFront = 28;
DWORD InFront(int k) { return Feed::Place(kBuildings) - static_cast<DWORD>(k) * kBuildingSize; }

// A circuit, the one before it taken off the map (used: the tiles it lay on).
void Circuit(Feed &f, std::vector<int> &used)
{
    for (int k = 1; k <= kInFront; ++k) {
        Set<s16>(f, InFront(k) + 0x10, 0);
    }
    for (int t : used) {
        Set<s16>(f, kGrid + static_cast<DWORD>(t) * 2, 0);
    }
    used.clear();
    // As many blocks as the steps of the tiers and the numbers beside them (an edge has an even number, 4 at least).
    const int n = f.Rnd(0, 2) == 0 ? 2 * f.Rnd(2, 12)
                                   : Choose(f, {4, 6, 10, 12, 14, 22, 24, 34, 36, 58, 60, 62, 98, 100, 198, 200, 202});
    const int sides = n / 2 + 2; // the width and the height together
    const int least = sides - 56 > 2 ? sides - 56 : 2;
    const int w = f.Rnd(least, sides - least);
    std::vector<Block> v = Rectangle(f, w, sides - w);
    std::vector<int> ids(v.size());
    const int from = f.Rnd(0, 1) ? 1 : f.Rnd(1, kLastBuilding - n);
    for (int i = 0; i < n; ++i) {
        ids[static_cast<std::size_t>(i)] = from + i;
    }
    for (int i = n - 1; i > 0; --i) {
        std::swap(ids[static_cast<std::size_t>(i)], ids[static_cast<std::size_t>(f.Rnd(0, i))]);
    }
    const int broken = f.Rnd(0, 2) ? -1 : f.Rnd(0, n - 1); // the block something is wrong with
    const int how = f.Rnd(0, 4);
    const int before = f.Rnd(1, kInFront);
    for (int i = 0; i < n; ++i) {
        const int b = ids[static_cast<std::size_t>(i)];
        const Block &k = v[static_cast<std::size_t>(i)];
        const bool bad = i == broken;
        Word(f, Field(b, 0x10), bad && how == 0 ? Choose(f, {0xc6, 0xc8, 0, -0x39}) : kCircuitType);
        Word(f, Field(b, 0x12), bad && how == 1 ? f.Rnd(-1, 8) : k.mode);
        Put<s32>(f, Field(b, 0xc), k.tile + (bad && how == 2 ? Choose(f, {1, -1, 4, kRow}) : 0));
        f.Commit(Field(b, 0), kBuildingSize);
        Set<s16>(f, kGrid + static_cast<DWORD>(k.tile) * 2,
                 static_cast<s16>(bad && how == 3 ? 0 : bad && how == 4 ? -before : b));
        if (bad && how == 4 && f.Rnd(0, 3)) { // mostly the record there is a block like the others: the walk goes on
            Put<s32>(f, InFront(before) + 0xc, k.tile);
            Word(f, InFront(before) + 0x10, kCircuitType);
            Word(f, InFront(before) + 0x12, k.mode);
            f.Commit(InFront(before) + 0xc, 8);
        }
        used.push_back(k.tile);
    }
    // The walk gives up after [0x91ebf8] + 1 steps and a closed circuit takes n: n - 1 is just enough, n - 2 is not.
    Set<s32>(f, kHighest, Choose(f, {n - 1, n - 1, n - 2, n, from + n - 1, from + n - 1, from + n - 1, f.Rnd(-1, n),
                                     f.Rnd(0, 9) ? n + 3 : kLastBuilding}));
    // The number of parts asked for, below 0 at times (TierSize); the ring itself stays one of n.
    const int size = f.Rnd(0, 11) == 0 ? -f.Rnd(1, 3)
                     : f.Rnd(0, 4)     ? n
                                       : Choose(f, {n - 1, n + 1, 0, 3, TierSize(f)});
    Set<s32>(f, kSize, size);
    const int start = ids[static_cast<std::size_t>(f.Rnd(0, n - 1))];
    Set<s32>(f, kCircuitStart, start);
    CircuitStart(f, start, size, f.Rnd(0, 1) == 0);
}

// --- the harvest

// Farms (types 0x1f .. 0x21) among other types, those beside them and the others the two type tables tell apart
// (0x4a9bc8, 0x4ab148) among them, a few past the highest number too.
void Farms(Feed &f)
{
    const int highest = Highest(f);
    const int last = highest + 4 > kLastBuilding ? kLastBuilding : highest < 0 ? 4 : highest + 4;
    for (int b = 0; b <= last; ++b) {
        Byte(f, Field(b, 0), Choose(f, {1, 1, 1, 1, 0, 2, 0x81}));
        Word(f, Field(b, 0x10), Choose(f, {f.Rnd(0x1f, 0x21), f.Rnd(0x1f, 0x21), f.Rnd(0x1f, 0x21), 0x1e, f.Rnd(0x22, 0x24),
                                           0xd9, 0xda, 0x11f, f.Rnd(0, 0x110), -1}));
        Byte(f, Field(b, 0xb7), Choose(f, {0, 0, 1, 0x80, f.Rnd(0, 255)}));
    }
    f.Commit(kBuildings, static_cast<DWORD>(last + 1) * kBuildingSize);
    Set<s32>(f, kHighest, highest);
}
// The months of the table 0x5d9288 (9, 0, 6, 3, 3, 10) and the others; the first day or not.
s32 HarvestMonth(Feed &f) { return Choose(f, {0, 3, 6, 9, 10, f.Rnd(0, 11), f.Rnd(0, 11), -1, 12}); }
s32 HarvestDay(Feed &f) { return Choose(f, {0, 0, 0, 1, 15, -1, BySize(f)}); }
int Crop(Feed &f) { return Choose(f, {0, 1, 2, 3, 4, 5, 2, 3, 4, f.Rnd(-1, 6)}); }

// --- the two-part building

// The building b steps of +0x38 away from its first part (0 or less there ends the chain; 0x49b920 gives up, with 0,
// after 500), each with a place and a direction of its own. The next building (the first step), or b.
int Parts(Feed &f, int b, int steps)
{
    const int stride = Choose(f, {1, 7, kLastBuilding - 1}); // no building twice within 500 steps
    int at = b, next = b;
    for (int i = 0; i <= steps; ++i) {
        const int to = (at + stride - 1) % kLastBuilding + 1;
        Word(f, Field(at, 0x38), i == steps ? Choose(f, {0, 0, 0, -1, -32768}) : to);
        Word(f, Field(at, 6), f.Rnd(8, 200));
        Word(f, Field(at, 8), f.Rnd(8, 200));
        Byte(f, Field(at, 0xac), f.Rnd(0, 1));
        f.Commit(Field(at, 0), kBuildingSize);
        if (i == 0 && steps > 0) {
            next = to;
        }
        at = to;
    }
    return next;
}
int Steps(Feed &f)
{
    if (f.Rnd(0, 49) == 0) {
        return Choose(f, {499, 500});
    }
    return Choose(f, {0, 0, 0, 1, 1, 1, 2, f.Rnd(2, 9)});
}

Input Span(Feed &f)
{
    Input in;
    f.Buffers(in);
    const int b = AnyBuilding(f);
    in.args[0] = b;
    int at = b;
    Parts(f, b, Steps(f));
    for (int i = 0; i < 500 && Get<s16>(f, Field(at, 0x38)) > 0; ++i) {
        at = Get<s16>(f, Field(at, 0x38));
    }
    // The first part's place, the ends of a word at times; its direction 0 or 1 (the table has two rows, 0x5e4958), now
    // and then any byte (what lies after the table is read then, in the image still).
    if (f.Rnd(0, 3) == 0) {
        Word(f, Field(at, 6), Choose(f, {0, -1, 32767, -32768}));
        Word(f, Field(at, 8), Choose(f, {0, -1, 32767, -32768}));
    }
    if (f.Rnd(0, 15) == 0) {
        Byte(f, Field(at, 0xac), f.Rnd(0, 255));
    }
    f.Commit(Field(at, 0), kBuildingSize);
    return in;
}

// The ring of tiles 0x4a3b40 looks at around a part placed at a tile: one of them, by the offsets of its size.
int RingTile(Feed &f, int tile)
{
    const DWORD offsets = kRingOffsets + Get<u32>(f, kPartSize) * 96;
    int n = 0;
    while (n < 24 && Get<s32>(f, offsets + static_cast<DWORD>(n) * 4) != 0) {
        ++n;
    }
    return n ? tile + Get<s32>(f, offsets + static_cast<DWORD>(f.Rnd(0, n - 1)) * 4) : tile;
}

// A building whose own direction counts (its own first part) or the next one's, and around its place no road, a road
// at the first of the two places, at the second of the direction that counts, or at that of the other direction.
Input Road(Feed &f)
{
    Input in;
    const int b = AnyBuilding(f);
    in.args[0] = b;
    const int steps = Steps(f), next = Parts(f, b, steps);
    const int x = f.Rnd(8, 200), y = f.Rnd(8, 200), first = Choose(f, {229, 229, 229, 0});
    const int direction = Choose(f, {0, 0, 1, 1, 0, 1, 2, 255});
    const int size = Get<s32>(f, kPartSize);
    Word(f, Field(b, 6), x);
    Word(f, Field(b, 8), y);
    Word(f, Field(b, 0x20), f.Rnd(-3, 300));
    Word(f, Field(b, 0x26), f.Rnd(0, 227));
    Word(f, Field(b, 0x28), f.Rnd(0, 227));
    Byte(f, Field(next, 0xac), direction);
    if (next != b) {
        Byte(f, Field(b, 0xac), f.Rnd(0, 2));
    }
    f.Commit(Field(b, 0), kBuildingSize);
    f.Commit(Field(next, 0), kBuildingSize);
    Set<s32>(f, kMapFirst, first);
    Set<s32>(f, kFoundY, f.Rnd(-5, 300));
    Set<s32>(f, kFoundX, f.Rnd(-5, 300));
    for (int i = 0; i < 10; ++i) { // the ten largest regions: a label and its tiles
        Put<s32>(f, kLargest + static_cast<DWORD>(i) * 8, f.Rnd(0, 14));
        Put<s32>(f, kLargest + static_cast<DWORD>(i) * 8 + 4, f.Rnd(0, 500));
    }
    f.Commit(kLargest, 80);
    // The rows around both places, cleared but for water, blocked roads and buildings of the types stepped over.
    const int from = first + kRow * (y - 8), tiles = kRow * 28;
    const bool plain = f.Rnd(0, 1) == 0;
    for (int t = from; t < from + tiles && t < kTiles; ++t) {
        const int column = (t - first) % kRow;
        const bool around = column > x - 8 && column < x + 20;
        u32 terrain = 0;
        int building = 0;
        if (around && !plain && f.Rnd(0, 7) == 0) {
            terrain = static_cast<u32>(Choose(f, {1, 4, 0x44, 8, 8, 0x48}));
            if (terrain == 8) {
                building = f.Rnd(3000, 3009);
            }
        }
        Put<u32>(f, kTerrain + static_cast<DWORD>(t) * 4, terrain);
        Word(f, kGrid + static_cast<DWORD>(t) * 2, building);
        if (around) {
            Byte(f, kLabels + static_cast<DWORD>(t), f.Rnd(0, 14));
            Byte(f, kEdges + static_cast<DWORD>(t), f.Rnd(0, 255));
        }
    }
    const DWORD at = static_cast<DWORD>(from);
    const DWORD n = static_cast<DWORD>(from + tiles < kTiles ? tiles : kTiles - from);
    for (int k = 0; k < 10; ++k) {
        Set<s16>(f, Field(3000 + k, 0x10), static_cast<s16>(Choose(f, {0x76, 0x7e, 0x7b, 0x7b, 0x50})));
    }
    const auto road = [&](int px, int py) {
        for (int k = f.Rnd(1, 3); k > 0; --k) {
            const int t = RingTile(f, first + px + kRow * py);
            Put<u32>(f, kTerrain + static_cast<DWORD>(t) * 4, 0x40u | (f.Bits() & ~4u & ~8u));
        }
    };
    switch (f.Rnd(0, 5)) {
    case 0: road(x, y); break;
    case 1:
    case 2: road(x, y + size); break;
    case 3:
    case 4: road(x + size, y); break;
    default: break;
    }
    f.Commit(kTerrain + at * 4, n * 4);
    f.Commit(kGrid + at * 2, n * 2);
    f.Commit(kLabels + at, n);
    f.Commit(kEdges + at, n);
    return in;
}

Input RoadFlag(Feed &f)
{
    Input in;
    const int b = AnyBuilding(f);
    in.args[0] = b;
    Parts(f, b, Steps(f));
    const NamedTile at = Named(f);
    Word(f, Field(b, 0x26), at.x);
    Word(f, Field(b, 0x28), at.y);
    Word(f, Field(b, 0x18), Choose(f, {0, 100, 50, -1}));
    f.Commit(Field(b, 0), kBuildingSize);
    Set<s32>(f, kMapFirst, at.first);
    const u32 other = Choose(f, {0, 1}) ? f.Bits() : 0xffffffffu;
    Set<u32>(f, kTerrain + at.Tile() * 4, f.Rnd(0, 2) ? other | 0x40u : other & ~0x40u);
    return in;
}

// --- the road regions

void MapSize(Feed &f, int width, int height, int first, int gap)
{
    Put<s32>(f, kMapWidth, width);
    Put<s32>(f, kMapHeight, height);
    Put<s32>(f, kMapFirst, first);
    Put<s32>(f, kMapGap, gap);
    f.Commit(kMapWidth, 16);
}
// A tile and the word the regions spread by (0x10c: open; its bit 8 alone needs the terrain's 0x400, 0x492177).
void RegionTile(Feed &f, int t, u32 terrain, bool open)
{
    int pass = 0;
    if (open) {
        pass = Choose(f, {4, 0x100, 8, 0x10c});
        terrain |= (pass & 8) ? 0x400u : 0u;
    }
    else if (f.Rnd(0, 7) == 0) {
        pass = static_cast<int>(f.Bits() & 0xfef3u);
    }
    Put<u32>(f, kTerrain + static_cast<DWORD>(t) * 4, terrain);
    Put<u16>(f, kPass + static_cast<DWORD>(t) * 2, static_cast<u16>(pass));
}

// what: 0 a map of a few hundred tiles at random, 1 a row of road for each region, 2 the whole map with streets.
void Regions(Feed &f, int what)
{
    const int rows = what == 2 ? kRow : 72;
    for (int t = 0; t < kRow * rows; ++t) {
        RegionTile(f, t, 0, false);
    }
    const auto anyRoad = [&] { return 0x40u | (f.Bits() & ~0x44u); };
    if (what == 0) {
        // The roads go on past the map's edges, and a blocked road (0x44) begins no region.
        const int width = Choose(f, {f.Rnd(1, 24), f.Rnd(8, 24), 0, 1, -1}), height = Choose(f, {f.Rnd(1, 24), f.Rnd(8, 24), 0, 1, -1});
        const int roads = Choose(f, {10, 30, 50, 90, 100}), open = Choose(f, {0, 50, 90, 100});
        for (int y = 1; y < 28; ++y) {
            for (int x = 1; x < 28; ++x) {
                const bool road = f.Rnd(1, 100) <= roads;
                const u32 terrain = road ? anyRoad() : static_cast<u32>(Choose(f, {0, 0, 4, 0x44, 0x44, 0x404}));
                RegionTile(f, x + kRow * y, terrain, f.Rnd(1, 100) <= open);
            }
        }
        MapSize(f, width, height, kRow + 1, f.Rnd(0, 9) ? kRow - width : f.Rnd(0, 300));
    }
    else if (what == 1) {
        const int n = Choose(f, {0, 1, 2, 9, 10, 11, 12, f.Rnd(3, 30), f.Rnd(3, 30), 30});
        const int order = f.Rnd(0, 4), equal = f.Rnd(1, 28);
        for (int i = 0; i < n; ++i) {
            const int length = order == 0 ? 1 + i * 27 / 30 : order == 1 ? 28 - i * 27 / 30 : order == 2 ? equal
                               : order == 3 ? f.Rnd(1, 28) : f.Rnd(3, 6);
            const int t = kRow * (1 + 2 * (i / 2)) + 1 + 32 * (i % 2);
            for (int k = 0; k < length; ++k) {
                RegionTile(f, t + k, anyRoad(), true);
            }
        }
        MapSize(f, 64, 2 * ((n + 1) / 2) + 1, kRow + 1, kRow - 64);
    }
    else {
        const int every = f.Rnd(6, 12);
        for (int y = 1; y < 227; ++y) {
            for (int x = 1; x < 227; ++x) {
                if ((x % every == 0 || y % every == 0) && f.Rnd(0, 49) != 0) {
                    RegionTile(f, x + kRow * y, anyRoad(), true);
                }
            }
        }
        MapSize(f, 226, 226, kRow + 1, 2);
    }
    f.Commit(kTerrain, static_cast<DWORD>(kRow * rows) * 4);
    f.Commit(kPass, static_cast<DWORD>(kRow * rows) * 2);
    // What the function clears first, not clear.
    if (f.Rnd(0, 7) == 0) {
        for (DWORD t = 0; t < static_cast<DWORD>(kTiles); t += 4) {
            Put<u32>(f, kLabels + t, f.Bits());
            Put<u32>(f, kSubLabels + t, f.Bits());
        }
        f.Commit(kLabels, static_cast<DWORD>(kTiles));
        f.Commit(kSubLabels, static_cast<DWORD>(kTiles));
    }
    for (DWORD i = 0; i < 20; ++i) {
        Put<s32>(f, kLargest + i * 4, f.Rnd(0, 60));
    }
    f.Commit(kLargest, 80);
    for (DWORD i = 0; i < 3; ++i) {
        Put<s32>(f, kRegionNumbers + i * 4, f.Rnd(0, 60));
    }
    f.Commit(kRegionNumbers, 12);
}

// --- the foreign cities

// Each in use or not (+0), its kind and state (+2, +0xd4: 0x42cf10 gives 0 .. 7 from them), its favor (+0x164) around
// 50 and near the ends; the first few of the kind that keeps the change of the city before it (3), at times.
void Cities(Feed &f)
{
    const int used = Choose(f, {0, 100, 70, 70, 20}), keeps = f.Rnd(0, 3) ? 0 : f.Rnd(1, 3);
    for (int c = 0; c < kCitiesAll; ++c) {
        const DWORD at = kCities + static_cast<DWORD>(c) * kCitySize;
        Byte(f, at, f.Rnd(1, 100) <= used ? Choose(f, {1, 1, 0x80, 255}) : 0);
        Byte(f, at + 2, c < keeps ? 3 : Choose(f, {1, 1, 2, 2, 2, 2, 3, f.Rnd(0, 7), 6, 7, f.Rnd(0, 255)}));
        Put<s32>(f, at + 0xd4, Choose(f, {0, 0, 1, 1, 2, 2, 3, -1, BySize(f)}));
        Put<s32>(f, at + 0x164, Choose(f, {49, 50, 51, 0, 1, 99, 100, f.Rnd(0, 100), f.Rnd(0, 100), f.Rnd(-10, 110), BySize(f)}));
    }
    f.Commit(kCities, kCitySize * kCitiesAll);
}

// --- the armies

// The state (+0), +0x69, +0x94 mostly letting an army be looked at; whose it is (+0x42), its morale (+0x2c) around 0xa
// and 0x14 and near the ends, counted already or not (+0x66, +0x73), +3 and +0x82 for the other side.
void Army(Feed &f, int a, int used)
{
    const DWORD at = kArmies + static_cast<DWORD>(a) * kArmySize;
    Byte(f, at, f.Rnd(1, 100) <= used ? 1 : Choose(f, {0, 2, 255}));
    Byte(f, at + 3, Choose(f, {0, 0, 0, 1}));
    Word(f, at + 0x2c, Choose(f, {9, 0xa, 0xb, 0x13, 0x14, 0x15, 0x16, 0x17, 0, 1, 2, 98, 100, f.Rnd(0, 100), f.Rnd(0, 100),
                                  f.Rnd(-32768, 32767)}));
    Byte(f, at + 0x42, Choose(f, {0, 0, 1, 1, 0x80}));
    Byte(f, at + 0x66, Choose(f, {0, 0, 0, 0, 1, 255}));
    Byte(f, at + 0x69, Choose(f, {0, 0, 0, 0, 0, 1}));
    Byte(f, at + 0x73, Choose(f, {0, 0, 0, 0, 1, 255}));
    Word(f, at + 0x82, Choose(f, {-1, -1, -1, -32768, 0, 1}));
    Put<s32>(f, at + 0x94, Choose(f, {0, 0, 0, 0, 0, 1, 0x100, -1}));
}
void Armies(Feed &f)
{
    const int used = Choose(f, {0, 3, 10, 10, 50, 100});
    for (int a = 0; a <= kLastArmy; ++a) {
        Army(f, a, used);
    }
    f.Commit(kArmies, kArmySize * (kLastArmy + 1));
}

// --- the coverage

// The houses 0x566a90 and 0x5669f0 count: in use (+0 is 1, +5 not 0), their people (+0x1c), the five services.
void Houses(Feed &f)
{
    const int highest = Highest(f), last = highest + 4 > kLastBuilding ? kLastBuilding : highest < 0 ? 4 : highest + 4;
    const int people = Choose(f, {0, 1, 1, 1, 2}), served = Choose(f, {0, 50, 50, 90, 100});
    for (int b = 0; b <= last; ++b) {
        Byte(f, Field(b, 0), Choose(f, {1, 1, 1, 0, 2}));
        Byte(f, Field(b, 5), Choose(f, {1, 1, 1, 0, 0x80}));
        Word(f, Field(b, 0x1c), people == 0 ? 0 : people == 1 ? Choose(f, {0, f.Rnd(1, 60)}) : f.Rnd(-32768, 32767));
        for (DWORD service : {0x6cu, 0x6du, 0x6fu, 0x71u, 0x78u}) {
            Byte(f, Field(b, service), f.Rnd(1, 100) <= served ? f.Rnd(1, 255) : 0);
        }
    }
    f.Commit(kBuildings, static_cast<DWORD>(last + 1) * kBuildingSize);
    Set<s32>(f, kHighest, highest);
    for (DWORD a = 0x91ea70; a <= 0x91ea98; a += 4) {
        Set<s32>(f, a, f.Rnd(-3, 120));
    }
}

DWORD ThisOf(SiteInput which)
{
    switch (which) {
    case kSiteCircuit:
    case kSiteCityTier: return kTierThis;
    case kSiteHarvest:
    case kSiteHarvestMark: return kHarvestThis;
    default: return kNoThis;
    }
}

} // namespace

void SiteSynthetic(Feed &f, SiteInput which)
{
    const int count = which == kSiteRegions || which == kSiteRoad ? 500 : 1000;
    std::vector<int> used;
    for (int i = 0; i < count * f.Scale(); ++i) {
        Input in;
        switch (which) {
        case kSiteCircuit: Circuit(f, used); break;
        case kSiteHarvest:
            if (i % 4 == 0) {
                Farms(f);
            }
            Set<s32>(f, kMonth, HarvestMonth(f));
            Set<s32>(f, kDay, HarvestDay(f));
            Put<u32>(f, kHarvestThis, f.Bits());
            Put<u32>(f, kHarvestThis + 4, f.Bits());
            f.Commit(kHarvestThis, 8);
            break;
        case kSiteHarvestMark:
            if (i % 4 == 0) {
                Farms(f);
            }
            in.args[0] = Crop(f);
            break;
        case kSiteSpan: in = Span(f); break;
        case kSiteRoad: in = Road(f); break;
        case kSiteRoadFlag: in = RoadFlag(f); break;
        case kSiteRegions: Regions(f, i % 50 == 49 ? 2 : i % 2); break;
        case kSiteCityTier:
            Set<s32>(f, kSize, TierSize(f));
            Set<u8>(f, kTierThis + 5, static_cast<u8>(Choose(f, {1, 1, 1, 1, 0x80, 0})));
            Cities(f);
            break;
        case kSiteCities: Cities(f); break;
        case kSiteArmies: Armies(f); break;
        case kSiteCoverage: Houses(f); break;
        }
        in.self = ThisOf(which);
        if (!f.Compare(in)) {
            return;
        }
    }
}

// On a snapshot: the first input the state as it is; then a few fields around the values the function tells apart.
void SiteReal(Feed &f, SiteInput which)
{
    const int highest = Get<s32>(f, kHighest);
    const int last = highest < 1 ? 1 : highest > kLastBuilding ? kLastBuilding : highest;
    const int count = which == kSiteRegions || which == kSiteCoverage ? 3 : 200;
    Kept kept(f);
    for (int i = 0; i < count * f.Scale(); ++i) {
        Input in;
        const bool change = i > 0;
        switch (which) {
        case kSiteCircuit: {
            const int start = Get<s32>(f, kCircuitStart);
            if (change && start >= 0 && start <= kLastBuilding) {
                const int size = f.Rnd(0, 1) ? Get<s32>(f, kSize) : TierSize(f), row = TierRow(size);
                const int need = row < 0 ? 0 : Get<s32>(f, kTiers + static_cast<DWORD>(row) * 20 + 0x10);
                kept.Change<s32>(kSize, size);
                kept.Change<s16>(Field(start, 0x74), static_cast<s16>(need * 100 + Choose(f, {-1, 0, 1, 500})));
                kept.Change<u8>(kCircuitLevel, static_cast<u8>(Choose(f, {need - 1, need, need + 1, 0, -1})));
                if (f.Rnd(0, 3) == 0) {
                    kept.Change<s32>(kHighest, f.Rnd(0, last));
                }
            }
            break;
        }
        case kSiteHarvest:
            if (change) {
                kept.Change<s32>(kMonth, HarvestMonth(f));
                kept.Change<s32>(kDay, HarvestDay(f));
            }
            break;
        case kSiteHarvestMark: in.args[0] = Crop(f); break;
        case kSiteSpan:
            f.Buffers(in);
            in.args[0] = f.Rnd(1, last);
            break;
        case kSiteRoad:
        case kSiteRoadFlag: in.args[0] = f.Rnd(1, last); break;
        case kSiteCityTier:
            if (change) {
                kept.Change<s32>(kSize, TierSize(f));
                kept.Change<u8>(kTierThis + 5, static_cast<u8>(Choose(f, {1, 1, 1, 0})));
            }
            [[fallthrough]];
        case kSiteCities:
            if (change) {
                const DWORD at = kCities + static_cast<DWORD>(f.Rnd(0, kCitiesAll - 1)) * kCitySize;
                kept.Change<s32>(at + 0x164, Choose(f, {0, 1, 49, 50, 51, 99, 100}));
            }
            break;
        case kSiteArmies:
            if (change) {
                kept.Keep(kArmies, kArmySize * (kLastArmy + 1));
                for (int k = f.Rnd(1, 4); k > 0; --k) {
                    Army(f, f.Rnd(1, kLastArmy), 90);
                }
                f.Commit(kArmies, kArmySize * (kLastArmy + 1));
            }
            break;
        case kSiteRegions:
        case kSiteCoverage: break;
        }
        in.self = ThisOf(which);
        const bool ok = f.Compare(in);
        kept.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
