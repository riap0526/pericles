// The offline comparison's inputs for the day's count of the workplaces, the farms on fertile ground and the goods on
// their way to each building (offline_industry_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states have a few buildings and figures in otherwise empty tables, the first and the last record of
// each among them, and something to count in the records before the first and behind the last, so that an end moved by
// one shows. What a function writes holds something else before the call. On a snapshot the state is the game's; the
// same records are laid over it and put back after each comparison.
//
// The functions check neither a building's type (0 .. 220 here) nor the number of a building or a figure they read
// from a record: every one given here is one of its table's, and every square lies on the map. The small objects on the
// map's tiles are not made here (they are the comparison's heap objects, read-only): the squares are put on tiles that
// have one with a 0 at +0x18, with a 1, with another value, or on any.
#include "games/zeus/reimpl/offline/offline_industry_inputs.h"

#include "games/zeus/limit_tables.h"

#include <algorithm>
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
constexpr int kLastBuilding = 3999, kLastFigure = 1999, kRow = 228, kTiles = 228 * 228;

constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kTile = 0xda2418;
constexpr DWORD kTerrain = 0xcce128, kObjects = 0x666930; // a dword a tile each
constexpr DWORD kObjectByte = 0x18;
constexpr int kFertile = 0x10000;

// What 0x491820 sets anew.
constexpr DWORD kIndustryCounts = 0x91eac8, kIndustryCountsEnd = 0x91eb58 + 25 * 4; // and what lies between
constexpr DWORD kTypeCounts = 0x782888, kTypeCountsEnd = 0x782bfc + 221 * 4;
constexpr DWORD kListed = 0xfeaeb8, kListedEnd = 0xfeaee2; // the list of ten, 0xfeaed2 and 0xfeaee0

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
template <typename V> V OneOf(Feed &f, const std::vector<V> &v)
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
    void Bytes(DWORD address, const void *from, DWORD n, bool putBack)
    {
        if (putBack) {
            at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}});
        }
        std::memcpy(f_.At<u8>(address), from, n);
        f_.Commit(address, n);
    }
    void Byte(DWORD address, int v) { Set(address, static_cast<u8>(v), keep_); }
    void Word(DWORD address, int v) { Set(address, static_cast<s16>(v), keep_); }
    void Long(DWORD address, s32 v) { Set(address, v, keep_); }
    // The same, put back by Back() in the synthetic states too.
    void LendByte(DWORD address, int v) { Set(address, static_cast<u8>(v), true); }
    void LendWord(DWORD address, int v) { Set(address, static_cast<s16>(v), true); }
    // Bytes at random, none of them 0.
    void Noise(DWORD address, DWORD n)
    {
        std::vector<u8> v(n);
        for (u8 &b : v) {
            b = static_cast<u8>(f_.Rnd(1, 255));
        }
        Bytes(address, v.data(), n, keep_);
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
    template <typename V> void Set(DWORD address, V v, bool putBack) { Bytes(address, &v, sizeof v, putBack); }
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

// The numbers behind the last records', in the layout the tables are in.
int AfterBuildings() { return static_cast<int>(::zeus::kBuildingTable.Count()); }
int AfterFigures() { return static_cast<int>(::zeus::kFigureTable.Count()); }

// Whether the byte at p can be read: an object's memory is there only for a function given that kind of heap objects.
bool Readable(DWORD p)
{
    static DWORD page = 0;
    static bool there = false;
    if (page != (p & ~0xfffu)) {
        MEMORY_BASIC_INFORMATION mbi{};
        page = p & ~0xfffu;
        there = VirtualQuery(reinterpret_cast<const void *>(static_cast<std::uintptr_t>(p)), &mbi, sizeof mbi) != 0 &&
                mbi.State == MEM_COMMIT && (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) == 0;
    }
    return there;
}

struct World {
    Feed &f;
    State s;
    std::vector<int> figures, buildings;   // the records made: emptied before the next state
    std::vector<int> bare, one, other;     // the tiles with an object, by its byte: 0, 1, anything else
    int w = 0, h = 0, first = 0;           // the map

    explicit World(Feed &feed) : f(feed), s(feed)
    {
        for (int t = 0; t < kTiles; ++t) {
            const DWORD object = Get<u32>(f, kObjects + static_cast<DWORD>(t) * 4);
            if (object == 0 || !Readable(object + kObjectByte)) {
                continue;
            }
            const u8 v = Get<u8>(f, object + kObjectByte);
            (v == 0 ? bare : v == 1 ? one : other).push_back(t);
        }
    }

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
        }
        figures.clear();
        buildings.clear();
    }

    // One of the six sizes a map has, in the middle of the grid.
    void Map()
    {
        if (f.Snapshot()) {
            w = Get<s32>(f, kMapWidth);
            h = Get<s32>(f, kMapHeight);
            first = Get<s32>(f, kMapFirst);
            return;
        }
        w = h = Choose(f, {74, 110, 146, 174, 202, 226});
        const int edge = (kRow - w) / 2;
        first = edge * kRow + edge;
        s.Long(kMapWidth, w);
        s.Long(kMapHeight, h);
        s.Long(kMapFirst, first);
    }

    // A place on the map for a square: over a tile with an object (any of the square's tiles is on it), or anywhere.
    void Place(int width, int height, int *x, int *y)
    {
        const int wide = std::max(width, 1), high = std::max(height, 1);
        const std::vector<int> &from = OneIn(f, 2) ? bare : OneIn(f, 2) ? one : other;
        if (!from.empty() && !OneIn(f, 3)) {
            for (int tries = 0; tries < 60; ++tries) {
                const int t = OneOf(f, from);
                *x = t % kRow - first % kRow - Corner(wide);
                *y = t / kRow - first / kRow - Corner(high);
                if (*x >= 0 && *y >= 0 && *x + wide <= w && *y + high <= h) {
                    return;
                }
            }
        }
        *x = OneIn(f, 2) ? Spread(f, w - wide) : f.Rnd(0, w - wide);
        *y = OneIn(f, 2) ? Spread(f, h - high) : f.Rnd(0, h - high);
    }
    // 0 .. n - 1, the ends more often.
    int Corner(int n) { return OneIn(f, 3) ? 0 : OneIn(f, 2) ? n - 1 : f.Rnd(0, n - 1); }

    // The square's terrain: nothing of the mask on it but on one tile now and then; the tiles around it at random.
    void Ground(int x, int y, int width, int height, u32 mask)
    {
        const int wide = std::max(width, 1), high = std::max(height, 1);
        const bool hit = mask != 0 && OneIn(f, 3);
        const int hitX = x + Corner(wide), hitY = y + Corner(high);
        const bool busy = OneIn(f, 2);
        for (int r = y - 1; r <= y + high; ++r) {
            const int begin = std::max(first + r * kRow + x - 1, 0);
            const int end = std::min(first + r * kRow + x + wide + 1, kTiles);
            if (begin >= end) {
                continue;
            }
            std::vector<u32> row;
            for (int t = begin; t < end; ++t) {
                const int column = t - first - r * kRow;
                const bool inside = r >= y && r < y + height && column >= x && column < x + width;
                u32 v = OneIn(f, 3) ? 0 : f.Bits();
                if (inside) {
                    v &= ~mask;
                }
                else if (!busy) {
                    v = 0;
                }
                if (hit && r == hitY && column == hitX) {
                    int k = f.Rnd(0, 31);
                    while ((mask >> k & 1u) == 0) {
                        k = (k + 1) % 32;
                    }
                    v |= 1u << k;
                }
                row.push_back(v);
            }
            s.Bytes(kTerrain + static_cast<DWORD>(begin) * 4, row.data(), static_cast<DWORD>(row.size() * 4),
                    f.Snapshot());
        }
    }

    bool Has(const std::vector<int> &v, int n) const { return std::find(v.begin(), v.end(), n) != v.end(); }
    // A number no record was made for yet: the last one, the first or any.
    int New(const std::vector<int> &made, int last)
    {
        for (;;) {
            const int n = OneIn(f, 12) ? last : OneIn(f, 12) ? 1 : 1 + Spread(f, last - 1);
            if (!Has(made, n)) {
                return n;
            }
        }
    }

    void Record(int b, int type)
    {
        if (!f.Snapshot()) {
            s.Noise(Building(b, 0), kBuildingSize);
        }
        s.Word(Building(b, 0x10), type);
        buildings.push_back(b);
    }
    // A building's place, with its ground when it matters.
    void Stand(int b, bool ground)
    {
        int x = 0, y = 0;
        Place(3, 3, &x, &y);
        s.Word(Building(b, 6), x);
        s.Word(Building(b, 8), y);
        if (ground && !(f.Snapshot() && OneIn(f, 3))) {
            Ground(x, y, 3, 3, kFertile);
        }
    }
    int Person()
    {
        const int n = New(figures, kLastFigure);
        if (!f.Snapshot()) {
            s.Noise(Figure(n, 0), kFigureSize);
            s.Byte(Figure(n, 0xa), f.Rnd(1, 0x40)); // (in a monster, 0x44, +0x5e may be another number)
        }
        figures.push_back(n);
        return n;
    }
};

// The types 0x4a9680 takes for a farm.
constexpr int kFarmTypes[] = {0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9};
bool IsFarm(int type)
{
    return std::find(std::begin(kFarmTypes), std::end(kFarmTypes), type) != std::end(kFarmTypes);
}
int FarmType(Feed &f)
{
    return kFarmTypes[f.Rnd(0, 5)];
}

// The types 0x491820 tells apart.
constexpr int kDayTypes[] = {0x4a, 0x4b, 0x1f, 0x20, 0x21, 0x2e, 0x23, 0x35, 0x24, 0xd9, 0x29, 0x2a,
                             0x33, 0x31, 0xd5, 0x32, 0xd3, 0x87, 0x36, 0x37, 0xd4, 0xd8, 0x85, 0x30,
                             0x2c, 0x2d, 0x3c, 0x52, 0x51, 0x50, 0x50, 0xcb, 0xcd, 0xcf, 0xcf};
constexpr int kDayTypeCount = static_cast<int>(sizeof kDayTypes / sizeof kDayTypes[0]);

void DayBuilding(World &m, int b, int type)
{
    Feed &f = m.f;
    State &s = m.s;
    m.Record(b, type);
    s.Byte(Building(b, 0), Choose(f, {1, 1, 1, 1, 1, 1, 3, 3, 0, 2, 4, 0x81}));
    s.Byte(Building(b, 5), OneIn(f, 5) ? Choose(f, {1, 1, 2, 0x80, 0xff}) : 0);
    s.Word(Building(b, 0x1c), Choose(f, {0, 0, 1, -1, 0x100, f.Rnd(1, 90)}));
    s.Word(Building(b, 0x38), Choose(f, {0, 0, 1, 0x100}));
    s.Word(Building(b, 0x40), Choose(f, {0, 0, -1, -0x8000, 1, 1, 0x100, 0x7fff, f.Rnd(1, 40)}));
    for (DWORD k = 0xa9; k <= 0xab; ++k) {
        s.Byte(Building(b, k), Choose(f, {0, 0, 1, 2, 0x80, 0xff, f.Rnd(0, 255)}));
    }
    s.Byte(Building(b, 0xa8), f.Rnd(4, 255));
    m.Stand(b, IsFarm(type));
    if (OneIn(f, 3)) {
        s.Word(Building(b, 0x2e), 0);
        return;
    }
    const int n = m.Person();
    s.Word(Building(b, 0x2e), n);
    s.Byte(Figure(n, 0xe), Choose(f, {1, 1, 1, 1, 1, 0, 2, 0x81}));
    s.Word(Figure(n, 0x5e), Choose(f, {b, b, b, b, 0, b == kLastBuilding ? 1 : b + 1, b - 1, OneOf(f, m.buildings)}));
}

void Day(World &m, bool lay)
{
    Feed &f = m.f;
    State &s = m.s;
    if (!f.Snapshot() || lay) {
        s.Noise(kIndustryCounts, kIndustryCountsEnd - kIndustryCounts);
        s.Noise(kTypeCounts, kTypeCountsEnd - kTypeCounts);
        s.Noise(kListed, kListedEnd - kListed);
    }
    if (!lay) {
        return;
    }
    const int count = Choose(f, {0, 1, 2, 6, 14, 14, 25, 40});
    int listed = OneIn(f, 3) ? f.Rnd(9, 13) : 0; // of the type 0x3c, whose list has ten places
    const bool inRow = OneIn(f, 3);
    int most = 0;
    for (int k = 0; k < std::max(count, listed); ++k) {
        const int b = inRow ? k + 1 : m.New(m.buildings, kLastBuilding);
        const int type = k < listed        ? 0x3c
                         : OneIn(f, 4)     ? f.Rnd(0, 220)
                         : OneIn(f, 5)     ? FarmType(f)
                                           : kDayTypes[f.Rnd(0, kDayTypeCount - 1)];
        DayBuilding(m, b, type);
        if (k < listed) {
            s.Byte(Building(b, 0), OneIn(f, 2) ? 1 : 3);
            s.Byte(Building(b, 5), OneIn(f, 20) ? 1 : 0);
        }
        most = std::max(most, b);
    }
    if (f.Snapshot()) {
        const int highest = Get<s32>(f, kHighest);
        s.Long(kHighest, OneIn(f, 10) ? Choose(f, {0, -1, 1}) : std::max(highest, most));
        return;
    }
    if (OneIn(f, 2)) { // the building 0, which is not counted
        DayBuilding(m, 0, kDayTypes[f.Rnd(0, kDayTypeCount - 1)]);
        s.Byte(Building(0, 0), 1);
    }
    s.Long(kHighest, OneIn(f, 5)    ? std::max(most - 1, 0) // the last one is not counted
                     : OneIn(f, 12) ? Choose(f, {0, -1, -0x7fffffff - 1, 1})
                     : OneIn(f, 12) ? kLastBuilding
                                    : most);
}

void Incoming(World &m, bool lay)
{
    Feed &f = m.f;
    State &s = m.s;
    if (!lay) {
        return;
    }
    const auto type = [&f] {
        return OneIn(f, 2)   ? Choose(f, {0x35, 0x36, 0x37, 0x39, 0x85, 0x87, 0x88, 0x88, 0x88, 0xd4})
               : OneIn(f, 8) ? Choose(f, {0, 0x34, 0xd5, 0x135, 0x188, -0x78, -1, 0x7fff, -0x8000})
                             : f.Rnd(0x30, 0xd9);
    };
    const auto counts = [&](int b) {
        for (DWORD field : {0xf0u, 0xf2u, 0x114u, 0x116u}) {
            s.Word(Building(b, field), Choose(f, {-1, 0x7fff, f.Rnd(1, 0x7ffe), f.Rnd(1, 0x7ffe), 0xff}));
        }
    };
    for (int k = f.Rnd(2, 14); k > 0; --k) {
        const int b = m.New(m.buildings, kLastBuilding);
        m.Record(b, type());
        s.Byte(Building(b, 0), Choose(f, {1, 1, 1, 0, 2, 3, 0x81}));
        counts(b);
    }
    if (!f.Snapshot() && OneIn(f, 2)) { // the building 0, which is not set to 0 but counted for
        m.Record(0, type());
        s.Byte(Building(0, 0), 1);
        counts(0);
    }
    for (int k = Choose(f, {0, 1, 3, 8, 20}); k > 0; --k) {
        const int n = m.Person();
        s.Byte(Figure(n, 0xb), Choose(f, {0x12, 0x12, 0x12, 0, 0x11, 0x13, 0x92}));
        s.Byte(Figure(n, 0xe), Choose(f, {1, 1, 1, 1, 2, 0x80, 0xff, 0}));
        s.Word(Figure(n, 0x5e), OneIn(f, 10) ? f.Rnd(0, kLastBuilding) : OneOf(f, m.buildings));
        s.Word(Figure(n, 0x74), Choose(f, {0, 1, 4, 100, 400, -1, 0x100, 0x7fff, -0x8000}));
    }
    // What must not be counted: the figure 0, and the records behind the two tables.
    const auto carrier = [&](int n) {
        s.LendByte(Figure(n, 0xb), Choose(f, {0x12, 0}));
        s.LendByte(Figure(n, 0xe), 1);
        s.LendWord(Figure(n, 0x5e), OneOf(f, m.buildings));
        s.LendWord(Figure(n, 0x74), f.Rnd(1, 100));
    };
    carrier(0);
    carrier(AfterFigures());
    s.LendByte(Building(AfterBuildings(), 0), 1);
    for (DWORD field : {0xf0u, 0xf2u, 0x114u, 0x116u}) {
        s.LendWord(Building(AfterBuildings(), field), f.Rnd(1, 0x7fff));
    }
}

// A square and, for 0x4aa4f0, a mask.
void Square(World &m, Input *in, bool lay, bool masked)
{
    Feed &f = m.f;
    const bool usual = OneIn(f, 3);
    const int width = usual ? 3 : f.Rnd(0, 6), height = usual ? 3 : f.Rnd(0, 6);
    int x = 0, y = 0;
    m.Place(width, height, &x, &y);
    u32 mask = kFertile;
    if (masked) {
        switch (f.Rnd(0, 5)) {
        case 0:
        case 1: break;
        case 2: mask = 4; break;
        case 3:
        case 4: mask = static_cast<u32>(Spread(f, 0x1ffff)); break;
        default:
            mask = OneIn(f, 3) ? f.Bits() : 1u << f.Rnd(0, 31) | (OneIn(f, 2) ? static_cast<u32>(kFertile) : 0u);
            break;
        }
    }
    if (lay) {
        m.Ground(x, y, width, height, mask);
    }
    in->args[0] = x;
    in->args[1] = y;
    in->args[2] = width;
    in->args[3] = height;
    if (masked) {
        in->args[4] = static_cast<s32>(mask);
    }
}

Input Make(World &m, IndustryInput which, bool lay)
{
    Feed &f = m.f;
    State &s = m.s;
    Input in;
    in.self = kNoThis;
    m.Empty();
    if (which == kIndustryIncoming) {
        Incoming(m, lay);
        return in;
    }
    m.Map();
    s.Long(kTile, static_cast<s32>(f.Bits()));
    switch (which) {
    case kIndustryDay: Day(m, lay); break;
    case kIndustryFarm:
    case kIndustryGround: {
        const int b = OneIn(f, 12) ? kLastBuilding : OneIn(f, 12) ? 1 : Spread(f, kLastBuilding);
        if (lay) {
            m.Record(b, !OneIn(f, 3) ? FarmType(f) : OneIn(f, 2) ? Choose(f, {0x1e, 0x22, 0x25, 0xd8, 0xda, 0x4a})
                                                                 : f.Rnd(0, 220));
            m.Stand(b, true);
        }
        in.args[0] = b;
        break;
    }
    case kIndustryFertile: Square(m, &in, lay, false); break;
    case kIndustryTerrain: Square(m, &in, lay, true); break;
    case kIndustryIncoming: break;
    }
    return in;
}

void Run(Feed &f, IndustryInput which, int count, int asItIs)
{
    World m(f);
    for (int i = 0; i < count; ++i) {
        const Input in = Make(m, which, asItIs == 0 || i % asItIs != 0);
        const bool ok = f.Compare(in);
        m.s.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace

void IndustrySynthetic(Feed &f, IndustryInput which)
{
    const int count = which == kIndustryDay ? 1500 : which == kIndustryIncoming ? 2000 : 3000;
    Run(f, which, count * f.Scale(), 0);
}

// On a snapshot: every third input on the state as it is, the others with records and terrain laid over it.
void IndustryReal(Feed &f, IndustryInput which)
{
    const int count = which == kIndustryDay || which == kIndustryIncoming ? 100 : 200;
    Run(f, which, count * f.Scale(), 3);
}

} // namespace zeus::reimpl::offline
