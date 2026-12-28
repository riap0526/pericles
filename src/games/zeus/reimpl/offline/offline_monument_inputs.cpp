// The offline comparison's inputs for the monuments' parts and the soldiers the houses raise
// (offline_monument_inputs.h). Zeus.exe 2.1.4.0, SHA-256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// A monument is one building a part, one after another, and its type's layout says which model each part is. The tool's
// made-up layouts hold any number as a model, while 0x534d60 asks every part's model without looking whether there is
// one, takes a place on its stack from the part's height, and the walk over the monuments never ends on a type with 0
// parts. So the monuments made here have a layout of the generator's own (in the tool's scratch memory: the models and
// heights that function can take, a number of parts from 1 on). On a snapshot the state is the game's; its own
// monuments are used as they are when their layouts are there, and with a layout of ours when not.
//
// Whatever a state changes is put back after its comparisons, the pointers to the layouts among it.
#include "games/zeus/reimpl/offline/offline_monument_inputs.h"

#include "games/zeus/limit_tables.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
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

constexpr DWORD kHighest = 0x91ebf8;
constexpr int kLastBuilding = static_cast<int>(::zeus::kBuildingTable.count) - 1;
constexpr DWORD kBuildingSize = ::zeus::kBuildingTable.size;

// The models: the manager, its pointers to the layouts and their numbers of parts by type (the types to 0x7f have
// a place there), the models' objects.
constexpr DWORD kModels = 0xfe5100, kLayouts = kModels + 0x270, kPartCounts = kModels + 0x958;
constexpr DWORD kModelObjects = 0xfe4638;
constexpr DWORD kPartBytes = 0x48;
constexpr int kPartsRoom = 0x100; // of a layout of our own
constexpr int kMostParts = 40;    // of a monument made here

constexpr DWORD kCity = 0xfe6a58;
constexpr DWORD kLevels = 0x78b24c; // the level table 0x433d80 reads: [(column + level * 21) * 4 + here]
constexpr int kLevelCount = 21;
constexpr DWORD kHouseCount = 0x91ec7c, kHouseNext = 0x91ec80, kPalaceFirst = 0xfe91e8, kRoadTile = 0xf13940;

constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kMapEdges = 0xda2f90;
constexpr DWORD kTerrain = 0xcce128, kRegions = 0xc4f288, kLargestRegions = 0xfeb0fc;
constexpr int kRow = 228;

// The table of methods the game's start gives the object of each model, in the order of the objects.
constexpr DWORD kMethods[] = {
    0x5e42f0, 0x5e41f0, 0x5e40f0, 0x5e3ff0, 0x5e3ef0, 0x5e3df0, 0x5e3cf0, 0x5e3bf0, 0x5e3af0, 0x5e39f0, 0x5e38f0,
    0x5e37f0, 0x5e36f0, 0x5e35f0, 0x5e34f0, 0x5e33f0, 0x5e32f0, 0x5e31f0, 0x5e30e8, 0x5e2fd0, 0x5e2ec0, 0x5e2dc0,
    0x5e2cc0, 0x5e2bc0, 0x5e2ac0, 0x5e29c0, 0x5e28c0, 0x5e27c0, 0x5e26c0, 0x5e25c0, 0x5e24c0, 0x5e23c0, 0x5e22c0,
    0x5e21c0, 0x5e20c0, 0x5e1fc0, 0x5e1ec0, 0x5e1dc0, 0x5e1cc0, 0x5e1bc0, 0x5e1ac0, 0x5e19c0, 0x5e18c0, 0x5e17c0,
    0x5e16c0, 0x5e15c0, 0x5e14c0, 0x5e13c0, 0x5e12c0, 0x5e11c0, 0x5e10c0, 0x5e0fc0, 0x5e0ec0, 0x5e0dc0, 0x5e0cc0,
    0x5e0bc0, 0x5e0ac0, 0x5e09c0, 0x5e08c0, 0x5e07c0, 0x5e06c0, 0x5e05c0, 0x5e04c0, 0x5e03c0, 0x5e02c0, 0x5e01c0,
    0x5e00c0, 0x5dffc0, 0x5dfec0, 0x5dfdc0, 0x5dfcc0, 0x5dfbc0, 0x5dfac0, 0x5df9c0, 0x5df8c0, 0x5df7c0, 0x5df6c0,
    0x5df5c0, 0x5df4c0, 0x5df3c0, 0x5df2c0, 0x5df1c0, 0x5df0c0, 0x5defc0, 0x5deec0, 0x5dedc0, 0x5decc0, 0x5debc0,
    0x5deac0, 0x5de9c0, 0x5de8c0, 0x5de7c0, 0x5de6c0, 0x5de5c0, 0x5de4c0, 0x5de3c0, 0x5de2c0, 0x5de1c0, 0x5de0c0,
    0x5ddfc0, 0x5ddec0, 0x5dddc0, 0x5ddcc0, 0x5ddbc0, 0x5ddac0, 0x5dd9c0, 0x5dd8c0, 0x5dd7c0, 0x5dd6c0, 0x5dd5c0,
    0x5dd4c0, 0x5dd3c0, 0x5dd2c0, 0x5dd1c0, 0x5dd0c0, 0x5dcfc0, 0x5dcec0, 0x5dcdc0, 0x5dccc0, 0x5dcbc0, 0x5dcac0,
    0x5dc9c0, 0x5dc8c0, 0x5dc7c0, 0x5dc6c0, 0x5dc5c0, 0x5dc4c0, 0x5dc3c0, 0x5dc2c0, 0x5dc1c0, 0x5dc0c0, 0x5dbfc0,
    0x5dbec0, 0x5dbdc0, 0x5dbcc0, 0x5dbbc0, 0x5dbac0, 0x5db9c0, 0x5db8c0, 0x5db7c0, 0x5db6c0, 0x5db5c0, 0x5db4c0,
    0x5db3c0, 0x5db2c0, 0x5db1c0, 0x5db0c0, 0x5dafc0, 0x5daec0, 0x5dadc0, 0x5dacc0, 0x5dabc0, 0x5daac0, 0x5da9c0,
    0x5da8c0, 0x5da7c0, 0x5da6c0, 0x5da5c0, 0x5da4c0, 0x5da3c0, 0x5da2c0, 0x5da1c0, 0x5da0c0, 0x5d9fc0, 0x5d9ec0,
    0x5d9dc0, 0x5d9cc0, 0x5d9bc0, 0x5d9ab0, 0x5d99b0,
};
static_assert(std::size(kMethods) == 170, "one for each object");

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

bool Sanctuary(int type) { return (type >= 0x54 && type <= 0x62) || type == 0x75; } // and the palace
bool Pyramid(int type) { return type >= 0x64 && type <= 0x72; }
bool LaidOut(int type) { return Sanctuary(type) || Pyramid(type); }
bool HasModel(s32 model) { return (model >= 0 && model < 0xa4) || (model >= 1000 && model < 1007); }

// A field of a building, counted from where the table is now.
DWORD Building(int b, DWORD field)
{
    return Feed::Place(::zeus::kBuildingTable.address) + static_cast<DWORD>(b) * kBuildingSize + field;
}

// The state a comparison is made in, and what was there before each change.
struct World {
    Feed &f;
    DWORD layout; // the layout of our own
    std::vector<int> types; // the types that have it now

    explicit World(Feed &feed) : f(feed), layout(feed.Scratch(kPartsRoom * kPartBytes)) {}

    void Keep(DWORD address, DWORD n) { at.push_back({address, {f.At<u8>(address), f.At<u8>(address) + n}}); }
    template <typename V> void Set(DWORD address, V v)
    {
        Keep(address, sizeof v);
        Put<V>(f, address, v);
        f.Commit(address, sizeof v);
    }
    void Byte(DWORD address, int v) { Set<u8>(address, static_cast<u8>(v)); }
    void Word(DWORD address, int v) { Set<s16>(address, static_cast<s16>(v)); }
    void Long(DWORD address, s32 v) { Set<s32>(address, v); }
    void Back()
    {
        for (auto i = at.rbegin(); i != at.rend(); ++i) {
            std::memcpy(f.At<u8>(i->address), i->bytes.data(), i->bytes.size());
            f.Commit(i->address, static_cast<DWORD>(i->bytes.size()));
        }
        at.clear();
        types.clear();
    }

    // A building's record, every byte at random and none 0, in use, no house.
    void Record(int b, int type, int part)
    {
        Keep(Building(b, 0), kBuildingSize);
        for (DWORD o = 0; o < kBuildingSize; ++o) {
            Put<u8>(f, Building(b, o), static_cast<u8>(f.Rnd(1, 255)));
        }
        Put<u8>(f, Building(b, 0), 1);
        Put<u8>(f, Building(b, 5), 0);
        Put<s16>(f, Building(b, 6), static_cast<s16>(f.Rnd(10, 60)));
        Put<s16>(f, Building(b, 8), static_cast<s16>(f.Rnd(10, 60)));
        Put<s16>(f, Building(b, 0x10), static_cast<s16>(type));
        Put<s16>(f, Building(b, 0x12), static_cast<s16>(part));
        f.Commit(Building(b, 0), kBuildingSize);
    }
    // The type has our layout, with so many parts.
    void Lay(int type, int parts)
    {
        if (!LaidOut(type) || std::find(types.begin(), types.end(), type) != types.end()) {
            return;
        }
        types.push_back(type);
        Long(kLayouts + static_cast<DWORD>(type) * 4, static_cast<s32>(layout));
        Long(kPartCounts + static_cast<DWORD>(type) * 4, parts);
    }
    int Parts(int type) { return LaidOut(type) ? Get<s32>(f, kPartCounts + static_cast<DWORD>(type) * 4) : 0; }

private:
    struct Part {
        DWORD address;
        std::vector<u8> bytes;
    };
    std::vector<Part> at;
};

// Our layout anew: every field any number but the model, the size the search for a road takes (0 .. 6, the ones that
// have a ring of tiles) and the height.
template <typename Model> void FillLayout(World &m, int parts, Model model)
{
    Feed &f = m.f;
    for (int p = 0; p < parts; ++p) {
        const DWORD at = m.layout + static_cast<DWORD>(p) * kPartBytes;
        for (DWORD o = 0; o < kPartBytes; o += 4) {
            Put<s32>(f, at + o, AnySize(f));
        }
        Put<s32>(f, at + 8, model(p));
        Put<s32>(f, at + 0xc, f.Rnd(0, 6));
        Put<s32>(f, at + 0x10, f.Rnd(0, 14));
    }
    f.Commit(m.layout, static_cast<DWORD>(parts) * kPartBytes);
}

// The methods of the models' objects as the game's start sets them, which the exe's own data does not have.
void ModelObjects(Feed &f)
{
    for (DWORD k = 0; k < std::size(kMethods); ++k) {
        Put<u32>(f, kModelObjects + k * 16, kMethods[k]);
        Put<u32>(f, kModelObjects + k * 16 + 4, 0x7777);
    }
    f.Commit(kModelObjects, static_cast<DWORD>(std::size(kMethods)) * 16);
}

int AnyModel(Feed &f)
{
    return Choose(f, {0, 1, 2, 3, 4, 5, 6, f.Rnd(7, 60), 0x37, 0x6e, 0x9e, 0x7b, 0x7d, 0xa3, f.Rnd(0, 0xa3), 1000,
                      1006});
}

// Where buildings that take so many numbers begin: the first, any size of number, or so that the last is the table's.
int Start(Feed &f, int many)
{
    const int most = kLastBuilding + 1 - many;
    return Choose(f, {1, most, 1 + Spread(f, most - 1), 1 + Spread(f, most - 1), 1 + Spread(f, most - 1),
                      f.Rnd(1, most)});
}

// ---- 0x534f60.

int LaidOutType(Feed &f)
{
    return Choose(f, {0x64, 0x72, f.Rnd(0x64, 0x72), f.Rnd(0x64, 0x72), f.Rnd(0x64, 0x72), 0x54, 0x62,
                      f.Rnd(0x54, 0x62), 0x75});
}
int OtherType(Feed &f)
{
    return Choose(f, {0x53, 0x63, 0x73, 0x74, 0x76, 0x0a, f.Rnd(1, 0x53), f.Rnd(0x76, 0xdc), 0, -1, 0x162});
}

// What 0x534d60 changes and tests in a part.
void Lift(World &m, int b, int height)
{
    Feed &f = m.f;
    m.Byte(Building(b, 0xb6), Choose(f, {0, 1, 2, 2, 2, 3, 3, 4, 4, 5, 0xff}));
    m.Byte(Building(b, 0xb7), Choose(f, {0, 1, 2, 0x39, 0x3a, 0x3a, 0x3b, 0xff}));
    m.Long(Building(b, 0xb8), OneIn(f, 4) ? 0 : f.Rnd(1, 1999));
    m.Byte(Building(b, 0xbe), Choose(f, {0, 1, 0x0a, 0x0b, 0x0c, 0xff}));
    m.Byte(Building(b, 0xbf), Choose(f, {0, 1, 1, 2}));
    const int built = height / 2 * 4 + 2; // the stage a lift is finished at (0x541670)
    m.Long(Building(b, 0x58), Choose(f, {built, built, built, built + 1, built - 1, 0, 100}));
}

// Up to 80 buildings, monuments and others, none of a type in without: from the number from on, or (0) so that the last
// is the table's. The answer: the last one's number.
int Row(World &m, int from, const std::vector<int> &without)
{
    Feed &f = m.f;
    FillLayout(m, kMostParts, [&f](int) { return OneIn(f, 3) ? 0x7c : AnyModel(f); });
    const bool pyramids = !OneIn(f, 5); // without them any building of a monument can be out of use
    std::vector<int> row;               // the types
    int all = 0;
    for (int k = f.Rnd(1, 6); k > 0; --k) {
        int type = OneIn(f, 4) ? OtherType(f) : LaidOutType(f);
        if (std::find(without.begin(), without.end(), type) != without.end() || (Pyramid(type) && !pyramids)) {
            type = 0x0a;
        }
        if (LaidOut(type)) {
            m.Lay(type, Choose(f, {1, 1, 2, 3, f.Rnd(2, 12), f.Rnd(2, 12), f.Rnd(12, kMostParts)}));
        }
        const int parts = LaidOut(type) ? m.Parts(type) : 1;
        if (all + parts > 80) {
            break;
        }
        all += parts;
        row.push_back(type);
    }
    int next = from != 0 ? from : kLastBuilding + 1 - all;
    for (int type : row) {
        const int parts = LaidOut(type) ? m.Parts(type) : 1;
        const int state = OneIn(f, 5) ? Choose(f, {0, 2, 3, 0x81}) : 1;
        for (int p = 0; p < parts; ++p, ++next) {
            m.Record(next, type, p);
            m.Byte(Building(next, 0), pyramids || !OneIn(f, 6) ? state : Choose(f, {0, 1, 2}));
            Lift(m, next, Get<s32>(f, m.layout + static_cast<DWORD>(p) * kPartBytes + 0x10));
        }
    }
    return next - 1;
}

void TickState(World &m)
{
    Feed &f = m.f;
    const int last = Row(m, Choose(f, {1, 1, 1, 0, Start(f, 80), Start(f, 80)}), {});
    m.Long(kHighest, OneIn(f, 25)  ? f.Rnd(-1, 1)
                     : OneIn(f, 6) ? f.Rnd(1, last)
                     : OneIn(f, 4) ? std::min(last + f.Rnd(1, 3), kLastBuilding)
                                   : last);
}

// The same on a snapshot: the city's own pyramids, and in two of three a few buildings more after its last one.
void TickRealState(World &m)
{
    Feed &f = m.f;
    const int highest = Get<s32>(f, kHighest);
    std::vector<int> present, lifts;
    bool sound = true; // every pyramid's layout is there, with the models and heights 0x534d60 can take
    for (int b = 1; b <= highest && b <= kLastBuilding; ++b) {
        const int type = Get<s16>(f, Building(b, 0x10));
        if (!LaidOut(type) || Get<u8>(f, Building(b, 0)) != 1) {
            continue;
        }
        if (Pyramid(type)) {
            lifts.push_back(b);
        }
        if (std::find(present.begin(), present.end(), type) != present.end()) {
            continue;
        }
        present.push_back(type);
        const u32 at = Get<u32>(f, kLayouts + static_cast<DWORD>(type) * 4);
        const int parts = m.Parts(type);
        if (parts < 1 || parts > kPartsRoom) {
            sound = false;
            continue;
        }
        for (int p = 0; Pyramid(type) && at != 0 && p < parts; ++p) {
            const DWORD part = at + static_cast<DWORD>(p) * kPartBytes;
            const s32 height = Get<s32>(f, part + 0x10);
            sound = sound && HasModel(Get<s32>(f, part + 8)) && height >= 0 && height < 0x100;
        }
        sound = sound && at != 0;
    }
    if (!sound || OneIn(f, 3)) {
        FillLayout(m, kPartsRoom, [&f](int) { return OneIn(f, 3) ? 0x7c : AnyModel(f); });
        for (int type : present) {
            m.Lay(type, std::clamp(m.Parts(type), 1, kPartsRoom));
        }
    }
    for (int b : lifts) {
        const u32 at = Get<u32>(f, kLayouts + static_cast<DWORD>(Get<s16>(f, Building(b, 0x10))) * 4);
        const int part = Get<s16>(f, Building(b, 0x12));
        if (part >= 0 && part < kPartsRoom && OneIn(f, 2)) {
            Lift(m, b, Get<s32>(f, at + static_cast<DWORD>(part) * kPartBytes + 0x10));
        }
    }
    // (Row fills our layout again: only when no monument of the city has it.)
    if (m.types.empty() && highest >= 0 && highest + 80 <= kLastBuilding && !OneIn(f, 3)) {
        m.Long(kHighest, std::max(Row(m, highest + 1, present), highest));
    }
}

// ---- 0x542610, 0x4ea3f0, 0x4ea450.

int ModelFor(Feed &f, MonumentInput which)
{
    switch (which) {
    case kMonumentModel:
        return Choose(f, {5, 5, 5, 0x6d, 0x6d, 0x6d, 0x6c, 0x6e, 4, 6, 0, 0x105, 0x16d, 0x10005, 0x1006d, -1,
                          AnyModel(f), AnySize(f)});
    case kMonumentAltar: return Choose(f, {0, 1, 3, 3, f.Rnd(3, 0xa3), 0xa4, -1, 1000, 1006, 1007});
    default: return Choose(f, {1, 2, 3, 0x6d, 0x6f, 0x9d, 0x9f, f.Rnd(1, 0x6d), 0xa4, -1, 999, 1000, 1006, 1007});
    }
}
int Wanted(Feed &f, MonumentInput which) // a model whose method says yes
{
    return which == kMonumentAltar ? 2 : Choose(f, {0, 0x6e, 0x9e});
}

// Two monuments of one type one after the other (the second shows a search that runs on), a building before them.
// The answer: a building of the first, mostly.
int PartState(World &m, MonumentInput which)
{
    Feed &f = m.f;
    const int type = Choose(f, {f.Rnd(0x54, 0x62), f.Rnd(0x54, 0x62), 0x54, 0x62, 0x64, 0x72, f.Rnd(0x64, 0x72), 0x75,
                                Choose(f, {0x53, 0x63, 0x73, 0x74, 0x76, f.Rnd(0, 0xdc), 0x162, -1})});
    const int parts = Choose(f, {1, 2, 3, f.Rnd(2, 12), f.Rnd(3, kMostParts)});
    const int wanted = OneIn(f, 5) ? -1 : Choose(f, {f.Rnd(0, parts - 1), f.Rnd(0, parts - 1), 0, parts - 1});
    FillLayout(m, kMostParts, [&](int p) {
        return which == kMonumentModel                                 ? ModelFor(f, which)
               : p == wanted || (wanted >= 0 && p > wanted && OneIn(f, 6)) ? Wanted(f, which)
               : p >= parts                                            ? Wanted(f, which) // no part of it any more
                                                                       : ModelFor(f, which);
    });
    m.Lay(type, parts);
    const int first = Start(f, parts * 2);
    for (int k = 0; k < 2; ++k) {
        for (int p = 0; p < parts; ++p) {
            m.Record(first + k * parts + p, type, p);
        }
    }
    if (first > 1) {
        m.Record(first - 1, type, 0);
    }
    m.Record(0, Choose(f, {0, 0, type}), 0); // whose tile is taken when there is no altar
    return first + f.Rnd(0, OneIn(f, 6) ? parts * 2 - 1 : parts - 1);
}

// ---- 0x567910.

// One of the six sizes a map has, in the middle of the grid (0x4d3400 looks for a road inside its edges).
void Map(World &m)
{
    Feed &f = m.f;
    const int size = Choose(f, {74, 110, 146, 174, 202, 226}), edge = (kRow - size) / 2;
    m.Long(kMapWidth, size);
    m.Long(kMapHeight, size);
    m.Long(kMapFirst, edge * kRow + edge);
    m.Long(kMapFirst + 4, kRow - size);
    for (int k = 0; k < 4; ++k) {
        m.Long(kMapEdges + static_cast<DWORD>(k) * 4, k < 2 ? edge : edge + size - 1);
    }
    for (int k = 0; k < 10; ++k) {
        m.Long(kLargestRegions + static_cast<DWORD>(k) * 8, 1 + k);
    }
}

// The palace whose parts 0x4a3d40 goes through: parts that lead to a road, none, or no palace there at all.
void Palace(World &m, int first)
{
    Feed &f = m.f;
    const int how = f.Rnd(0, 5), parts = Choose(f, {1, 2, f.Rnd(2, 24)});
    const int road = OneIn(f, 3) ? -1 : f.Rnd(0, parts - 1);
    FillLayout(m, kMostParts, [&](int p) {
        return how <= 1    ? p == road ? Choose(f, {0, 1, 0x6e}) : 4 // the parts of the model 4 are passed over
               : how <= 3 ? Choose(f, {3, 5, 6, 4})                 // the parts a road has to touch
                           : Choose(f, {4, 4, 4, AnyModel(f)});
    });
    m.Lay(0x75, how == 5 ? 0 : parts);
    m.Long(kPalaceFirst, first);
    for (int p = 0; p < parts; ++p) {
        m.Record(first + p, how == 4 && OneIn(f, 2) ? Choose(f, {0, 0x0a}) : 0x75, p);
        if (OneIn(f, 3)) { // a road beside it, in a region that is one of the largest ten or not
            const int x = Get<s16>(f, Building(first + p, 6)), y = Get<s16>(f, Building(first + p, 8));
            const DWORD t = static_cast<DWORD>(Get<s32>(f, kMapFirst) + (y - 1) * kRow + x);
            m.Long(kTerrain + t * 4, 0x40);
            m.Byte(kRegions + t, Choose(f, {1, 2, 9, 10, 11, 0}));
        }
    }
    m.Long(kRoadTile, AnySize(f));
    m.Long(kRoadTile + 4, AnySize(f));
}
// Whether the palace that is there can be gone through: its parts' layouts there, a size with a ring of tiles.
bool PalaceSound(World &m)
{
    Feed &f = m.f;
    const int first = Get<s32>(f, kPalaceFirst), parts = m.Parts(0x75);
    if (first < 0 || parts < 0 || parts > 0x400 || first + parts > kLastBuilding) {
        return false;
    }
    for (int p = 0; p < parts; ++p) {
        const int type = Get<s16>(f, Building(first + p, 0x10)), part = Get<s16>(f, Building(first + p, 0x12));
        if (!LaidOut(type)) {
            continue;
        }
        const u32 at = Get<u32>(f, kLayouts + static_cast<DWORD>(type) * 4);
        if (at == 0 || part < 0 || part >= m.Parts(type)) {
            return false;
        }
        const s32 model = Get<s32>(f, at + static_cast<DWORD>(part) * kPartBytes + 8);
        const s32 size = Get<s32>(f, at + static_cast<DWORD>(part) * kPartBytes + 0xc);
        if ((model == 3 || model == 5 || model == 6) && (size < 0 || size > 6)) {
            return false;
        }
    }
    return true;
}

// The three columns of the level table: a percentage, and how much of two goods a house of the level holds at most.
// They stay until they are made anew.
void Levels(Feed &f)
{
    for (int level = 0; level < kLevelCount; ++level) {
        const DWORD at = kLevels + static_cast<DWORD>(level * 21) * 4;
        Put<s32>(f, at + 5 * 4,
                  Choose(f, {f.Rnd(1, 60), f.Rnd(1, 60), 10, 25, 50, 100, 0, -10, OneIn(f, 8) ? AnySize(f) : 7}));
        Put<s32>(f, at + 6 * 4, Choose(f, {f.Rnd(1, 12), f.Rnd(1, 40), 4, 8, 0, OneIn(f, 6) ? -3 : 6}));
        Put<s32>(f, at + 0xd * 4, Choose(f, {f.Rnd(1, 12), f.Rnd(1, 40), 4, 8, 0, OneIn(f, 6) ? -3 : 6}));
    }
    f.Commit(kLevels, kLevelCount * 21 * 4);
}

// What a house's men are counted from: around the most its level holds, and few enough that the sums of a few houses
// are near 20 companies.
void House(World &m, int b, int type)
{
    Feed &f = m.f;
    const int level = Choose(f, {f.Rnd(0, 12), f.Rnd(0, 12), f.Rnd(0, kLevelCount - 1), 0, kLevelCount - 1});
    const DWORD row = kLevels + static_cast<DWORD>(level * 21) * 4;
    const auto about = [&f](s32 most) {
        return Choose(f, {static_cast<int>(most), static_cast<int>(most) - 1, static_cast<int>(most) + 1, f.Rnd(0, 12),
                          f.Rnd(0, 12), f.Rnd(0, 40), 0, OneIn(f, 6) ? -2 : 3});
    };
    m.Word(Building(b, 0x10), type);
    m.Word(Building(b, 0x12), level);
    m.Word(Building(b, 0x1c), Choose(f, {f.Rnd(1, 60), f.Rnd(1, 60), f.Rnd(1, 300), 100, 200, 0, 1, 99, 101,
                                         OneIn(f, 6) ? -f.Rnd(1, 300) : 50, OneIn(f, 10) ? f.Rnd(-32768, 32767) : 20}));
    m.Word(Building(b, 0x6a), about(Get<s32>(f, row + 0xd * 4)));
    m.Word(Building(b, 0x72), about(Get<s32>(f, row + 6 * 4)));
}
int HouseType(Feed &f)
{
    return Choose(f, {f.Rnd(2, 0xe), f.Rnd(2, 0xe), f.Rnd(4, 8), 0xc, 0xd, 0xe, 0xe, 0xe, OneIn(f, 3) ? 1 : 0xc,
                      OneIn(f, 3) ? 0xf : 0xe, OneIn(f, 4) ? Choose(f, {0, -1, 0xa9, 0x102}) : 0xd});
}

// The city's own numbers: what the count starts from is something else than it leaves.
void CityNumbers(World &m)
{
    Feed &f = m.f;
    for (DWORD k = 0; k < 3; ++k) {
        m.Long(kCity + 0x49cc + k * 4, AnySize(f));
        m.Long(kCity + 0x49f4 + k * 4, AnySize(f));
    }
    m.Long(kCity + 0x49e4, Choose(f, {20, 20, 21, 19, 19, 0, AnySize(f)}));
    m.Word(kCity + 0x4486, Choose(f, {0, 0, 0, 1, 1, 0x100, -1}));
    m.Long(kCity + 0x4448, Choose(f, {0, 1, 2, 3, 3, 4, 5, -1, -2, AnySize(f)}));
    m.Long(kHouseCount, f.Rnd(1, 4000));
    m.Long(kHouseNext, f.Rnd(1, 4000));
}

void SoldiersState(World &m)
{
    Feed &f = m.f;
    const int houses = OneIn(f, 60) ? f.Rnd(200, 1500) : OneIn(f, 3) ? f.Rnd(0, 5) : f.Rnd(3, 90);
    const int from = Start(f, houses + 60);
    for (int b = from; b < from + houses; ++b) {
        m.Record(b, 0, 0);
        m.Byte(Building(b, 0), OneIn(f, 10) ? Choose(f, {0, 2}) : 1);
        m.Byte(Building(b, 5), OneIn(f, 10) ? 0 : Choose(f, {1, 1, 0x80}));
        House(m, b, HouseType(f));
    }
    m.Long(Feed::Place(::zeus::kBuildingListTable.address), AnySize(f)); // the list's first two places
    m.Long(kHighest, OneIn(f, 30) ? 0 : std::max(from + houses - 1 + (OneIn(f, 4) ? 30 : 0), 1));
    CityNumbers(m);
    Map(m);
    Palace(m, from + houses);
}

void SoldiersRealState(World &m)
{
    Feed &f = m.f;
    const int highest = Get<s32>(f, kHighest);
    if (!OneIn(f, 4)) {
        for (int k = f.Rnd(1, 60); k > 0; --k) {
            const int b = f.Rnd(1, std::clamp(highest, 1, kLastBuilding));
            if (Get<u8>(f, Building(b, 0)) == 1 && Get<u8>(f, Building(b, 5)) != 0) {
                House(m, b, HouseType(f));
            }
        }
        CityNumbers(m);
    }
    if (Get<s16>(f, kCity + 0x4486) != 0 && (!PalaceSound(m) || OneIn(f, 3)) && highest >= 0 &&
        highest + 60 <= kLastBuilding) {
        Palace(m, highest + 1);
    }
}

// ---- One state and its comparisons.

bool Run(Feed &f, MonumentInput which)
{
    Input in;
    in.self = which == kMonumentTick ? kModels : kCity;
    return f.Compare(in);
}
bool Ask(World &m, MonumentInput which, int building)
{
    Input in;
    in.self = which == kMonumentModel ? kNoThis : 0;
    in.args[0] = building;
    if (which == kMonumentAltar) {
        m.f.Buffers(in);
    }
    return m.f.Compare(in);
}
bool OfBuilding(MonumentInput which)
{
    return which == kMonumentModel || which == kMonumentEntrance || which == kMonumentAltar;
}

// The state the synthetic inputs leave, in which the game's end values are compared: monuments of the types with the
// tool's own layouts one after another up to the table's end (no pyramid for the walk over them: their layouts name
// models that are none), or a few houses.
void Leave(World &m, MonumentInput which)
{
    Feed &f = m.f;
    if (which == kMonumentSoldiers) {
        const DWORD cells[] = {kLayouts + 0x75 * 4, kPartCounts + 0x75 * 4};
        const s32 before[] = {Get<s32>(f, cells[0]), Get<s32>(f, cells[1])};
        SoldiersState(m);
        m.Word(kCity + 0x4486, 0); // the palace is not gone through: its type has the tool's own layout again
        m.Long(kCity + 0x4448, 0);
        m.Long(cells[0], before[0]);
        m.Long(cells[1], before[1]);
        return;
    }
    std::vector<int> types;
    for (int type = 0x54; type <= 0x75; ++type) {
        if (LaidOut(type) && (which != kMonumentTick || !Pyramid(type)) && m.Parts(type) > 0) {
            types.push_back(type);
        }
    }
    int last = 0;
    for (std::size_t k = 0; !types.empty(); ++k) {
        const int type = types[k % types.size()], parts = m.Parts(type);
        if (last + parts > kLastBuilding) {
            break;
        }
        for (int p = 0; p < parts; ++p) {
            m.Record(++last, type, p);
        }
    }
    m.Long(kHighest, last);
}

} // namespace

struct PalaceMaker::Inside {
    World m;
    explicit Inside(Feed &f) : m(f) {}
};
PalaceMaker::PalaceMaker(Feed &f, bool synthetic) : in_(new Inside(f))
{
    static_assert(kParts == kMostParts);
    if (synthetic) {
        ModelObjects(f);
    }
}
PalaceMaker::~PalaceMaker() { delete in_; }
bool PalaceMaker::Room() const { return in_->m.layout != 0; }
void PalaceMaker::Make(int first)
{
    Map(in_->m);
    Palace(in_->m, first);
}
void PalaceMaker::Back() { in_->m.Back(); }

void MonumentSynthetic(Feed &f, MonumentInput which)
{
    World m(f);
    if (m.layout == 0) {
        return;
    }
    ModelObjects(f);
    const int count = (OfBuilding(which) ? 1000 : 2500) * f.Scale();
    for (int i = 0; i < count; ++i) {
        bool ok = true;
        if (OfBuilding(which)) {
            const int b = PartState(m, which);
            ok = Ask(m, which, b) && Ask(m, which, std::min(b + f.Rnd(0, 3), kLastBuilding));
        }
        else {
            if (which == kMonumentTick) {
                TickState(m);
            }
            else {
                if (i % 10 == 0) {
                    Levels(f);
                }
                SoldiersState(m);
            }
            ok = Run(f, which);
        }
        m.Back();
        if (!ok) {
            return;
        }
    }
    Leave(m, which);
}

void MonumentReal(Feed &f, MonumentInput which)
{
    World m(f);
    if (m.layout == 0) {
        return;
    }
    std::vector<int> monuments;
    for (int b = 1; OfBuilding(which) && b <= kLastBuilding; ++b) {
        if (Get<u8>(f, Building(b, 0)) != 0 && LaidOut(Get<s16>(f, Building(b, 0x10)))) {
            monuments.push_back(b);
        }
    }
    const int count = 150 * f.Scale();
    for (int i = 0; i < count; ++i) {
        bool ok = true;
        if (OfBuilding(which)) {
            int b = 0;
            if (i % 3 == 0) {
                b = PartState(m, which);
            }
            else if (i % 3 == 1 && !monuments.empty()) {
                b = monuments[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(monuments.size()) - 1))];
            }
            else {
                b = 1 + Spread(f, kLastBuilding - 1);
            }
            ok = Ask(m, which, b);
        }
        else {
            if (which == kMonumentTick) {
                TickRealState(m);
            }
            else {
                SoldiersRealState(m);
            }
            ok = Run(f, which);
        }
        m.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
