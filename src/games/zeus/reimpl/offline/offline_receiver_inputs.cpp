// The offline comparison's inputs for who takes a good in the city (offline_receiver_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states have a storage or two with their spaces and a few buildings that may take what is in them, in
// otherwise empty tables, the first and the last record among them. First every kind and every good of the functions'
// tables, one at a time, where nothing else can stop the answer; then states in which each condition fails now and
// then. A record's other bytes are at random, never 0. On a snapshot the same records are laid over the game's state
// and put back after each comparison.
//
// 0x489230 follows a storage's spaces (+0x3a) until there is none, without a limit: every chain made here goes from one
// record made for it to the next and ends, so none comes back to itself, also not one of the game's that runs into it.
#include "games/zeus/reimpl/offline/offline_receiver_inputs.h"

#include "games/zeus/limit_tables.h"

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
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kHighest = 0x91ebf8;
constexpr int kLastBuilding = 3999, kRow = 228;
constexpr DWORD kStorages = 0x9214f8, kStorageSize = 0x10c, kStorageHighest = 0x91ebf0;
constexpr int kLastStorage = 199, kGoodsAll = 36;
constexpr DWORD kMapWidth = 0xda2f78, kMapHeight = 0xda2f7c, kMapFirst = 0xda2f80, kAreas = 0xc4f288;
constexpr DWORD kStopped = 0xfe94e0;                         // dword a good: it stands still
constexpr DWORD kCosts = 0x782f70;                           // 0x433d50: [(which + kind * 10) * 4 + here]
constexpr DWORD kScienceMode = 0x6aa4e0, kScienceWord = 0x902bb0; // both 1: 0x4200f0 says yes
constexpr DWORD kWanted = 0xfe930e;                          // word a class of goods (+0x43): 0x4873f0 tests them
constexpr DWORD kKind84Wanted = 0xfeaf24;                    // dword: the kind 0x84's
constexpr DWORD kCities = 0x8fbac0, kCitySize = 0x23c, kRegions = 0x8febe8, kPlayerCity = 0x903128;
constexpr int kCitiesAll = 22;
constexpr DWORD kGodA = 0xef5f78, kGodB = 0xef5fe0;          // the two gods 0x5ba890 asks for the goods 0xc and 0xd

constexpr int kTakers[] = {0x35, 0x36, 0x37, 0x85, 0x87, 0x88, 0xd4, 0x84}; // the kinds that work with goods
constexpr int kTakersAll = static_cast<int>(sizeof kTakers / sizeof kTakers[0]);
constexpr int kFirstKind = 0x34, kKindsAll = 0xd6 - kFirstKind; // the tables' kinds, one more on each side
constexpr int kFirstGood = 6, kGoodsKnown = 0x15 - kFirstGood;  // and their goods

// What 0x48a880 is asked for a good; -1 for one the tables do not know.
int AskedAs(int good)
{
    switch (good) {
    case 7: return 1;
    case 9: return 2;
    case 0xa: return 3;
    case 0xc: return 4;
    case 0xd: return 5;
    case 0xe: return 6;
    case 0x12: return 7;
    case 0xb: return 8;
    case 0x13: return 9;
    default: return -1;
    }
}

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
    void Block(DWORD address, const u8 *bytes, DWORD n)
    {
        if (keep_) {
            at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}});
        }
        std::memcpy(f_.At<u8>(address), bytes, n);
        f_.Commit(address, n);
    }
    template <typename V> void Set(DWORD address, V v)
    {
        u8 bytes[sizeof v];
        std::memcpy(bytes, &v, sizeof v);
        Block(address, bytes, sizeof v);
    }
    void Byte(DWORD address, int v) { Set<u8>(address, static_cast<u8>(v)); }
    void Word(DWORD address, int v) { Set<s16>(address, static_cast<s16>(v)); }
    void Long(DWORD address, s32 v) { Set<s32>(address, v); }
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

// A field of a building, counted from where the table is now: right for every number in the larger layout too.
DWORD Building(int b, DWORD field) { return Feed::Place(kBuildings) + static_cast<DWORD>(b) * kBuildingSize + field; }
DWORD Storage(int r, DWORD field) { return kStorages + static_cast<DWORD>(r) * kStorageSize + field; }
bool Larger() { return Feed::Place(kBuildings) != kBuildings; }

// Everything a state is made with.
struct World {
    Feed &f;
    State s;
    std::vector<int> made, records, tiles; // the buildings, storage records and tiles set: emptied for the next state
    int area = 1;
    int first = 0, width = 0, height = 0;

    explicit World(Feed &feed) : f(feed), s(feed) {}

    void Empty()
    {
        if (!f.Snapshot()) {
            const std::vector<u8> none(kBuildingSize, 0);
            for (int b : made) {
                s.Block(Building(b, 0), none.data(), kBuildingSize);
            }
            for (int r : records) {
                s.Block(Storage(r, 0), none.data(), kStorageSize);
            }
            for (int t : tiles) {
                s.Byte(kAreas + static_cast<DWORD>(t), 0);
            }
        }
        made.clear();
        records.clear();
        tiles.clear();
    }

    int Highest() const { return made.empty() ? 0 : *std::max_element(made.begin(), made.end()); }

    // A record not used yet in this state: the last one, the first, of any size of number.
    int New()
    {
        for (;;) {
            const int b = OneIn(f, 12)  ? kLastBuilding
                          : OneIn(f, 12) ? 1
                          : OneIn(f, 2)  ? f.Rnd(1, 120)
                                         : 1 + Spread(f, kLastBuilding - 1);
            if (std::find(made.begin(), made.end(), b) == made.end()) {
                return b;
            }
        }
    }

    // A building in use, on a road, with workers, wanting nothing, with no spaces.
    int Make(int b, int kind)
    {
        if (!f.Snapshot()) {
            u8 noise[kBuildingSize];
            for (u8 &v : noise) {
                v = static_cast<u8>(f.Rnd(1, 255));
            }
            s.Block(Building(b, 0), noise, kBuildingSize);
        }
        made.push_back(b);
        s.Byte(Building(b, 0), 1);
        s.Word(Building(b, 0x10), kind);
        s.Word(Building(b, 0x12), 0);
        s.Byte(Building(b, 0x14), area);
        s.Word(Building(b, 0x20), f.Rnd(1, 300));
        Tile(b);
        s.Word(Building(b, 0x38), 0);
        s.Word(Building(b, 0x3a), 0);
        s.Word(Building(b, 0x3c), 0);
        s.Word(Building(b, 0x40), f.Rnd(20, 60));
        s.Byte(Building(b, 0x43), 0);
        s.Byte(Building(b, 0x44), f.Rnd(1, 255));
        s.Word(Building(b, 0x56), f.Rnd(1, 600));
        s.Word(Building(b, 0xb8), f.Rnd(1, 9));
        s.Byte(Building(b, 0xc4), Choose(f, {0, 0x80, 0x1e, 0x9e, 0x9f})); // not 0x60, which stops the good 0x11
        s.Byte(Building(b, 0xd1), 0);
        s.Byte(Building(b, 0xda), 0);
        s.Word(Building(b, 0xf0), 0);
        s.Word(Building(b, 0x114), 0);
        return b;
    }

    // Its tile, and the area there.
    void Tile(int b)
    {
        const int x = f.Rnd(0, width - 1), y = f.Rnd(0, height - 1), t = first + x + y * kRow;
        s.Word(Building(b, 0x26), x);
        s.Word(Building(b, 0x28), y);
        s.Byte(kAreas + static_cast<DWORD>(t), area);
        tiles.push_back(t);
    }

    void Needs(int kind, int workers) { s.Long(kCosts + (static_cast<DWORD>(kind) * 10 + 5) * 4, workers); }

    // A building that works with this good and has room for it.
    int Taker(int kind, int good)
    {
        const int b = Make(New(), kind), k = AskedAs(good);
        s.Word(Building(b, 0x12), k);
        s.Word(Building(b, 0x3c), f.Rnd(0, 100));
        s.Word(Building(b, 0xde), k); // the kind 0x88 keeps the good 0x12 (asked for as 7) in these
        s.Word(Building(b, 0xdc), f.Rnd(0, 100));
        return b;
    }

    // Each of the conditions for it fails now and then.
    void Doubt(int b, int one)
    {
        if (OneIn(f, one)) {
            s.Byte(Building(b, 0), Choose(f, {0, 2, 3, 0xff}));
        }
        if (OneIn(f, one)) {
            s.Byte(Building(b, 0x14), Choose(f, {area + 1, area - 1, 0, f.Rnd(0, 255)}));
        }
        if (OneIn(f, one)) {
            s.Word(Building(b, 0x20), Choose(f, {0, 0, -1, -32768, 1}));
        }
        if (OneIn(f, one)) {
            s.Word(Building(b, 0x40), Choose(f, {0, 0, 0, -1, 1, 0x100}));
        }
        if (OneIn(f, one)) {
            s.Byte(Building(b, 0x43), f.Rnd(1, 31));
        }
        if (OneIn(f, one)) {
            s.Byte(Building(b, 0xc4), Choose(f, {1, 0x20, 0x40, 0x60, 0x21, 0xff}));
        }
        if (OneIn(f, one)) {
            s.Byte(Building(b, 0x44), 0);
        }
        if (OneIn(f, one)) {
            s.Word(Building(b, 0xb8), Choose(f, {0, 0, 0x100, -1}));
        }
        if (OneIn(f, one)) {
            s.Word(Building(b, 0x12), Choose(f, {-1, 0, f.Rnd(1, 9), f.Rnd(1, 0x14)}));
        }
        if (OneIn(f, one)) {
            const int held = Choose(f, {199, 200, 299, 300, 399, 400, 799, 800, 1000});
            s.Word(Building(b, 0x3c), held);
            s.Word(Building(b, 0xdc), held);
        }
        if (OneIn(f, one)) {
            s.Word(Building(b, 0x114), Choose(f, {1, -1, 5}));
            s.Word(Building(b, 0xf0), Choose(f, {1, -1, 5}));
            s.Word(Building(b, 0x116), f.Rnd(0, 800));
            s.Word(Building(b, 0xf2), f.Rnd(0, 800));
        }
    }

    // A storage's settings: for every good whether it is taken, and how much.
    void Settings(int b)
    {
        int r = 0;
        do {
            r = OneIn(f, 8) ? kLastStorage : OneIn(f, 3) ? f.Rnd(1, kLastStorage) : f.Rnd(1, 9);
        } while (std::find(records.begin(), records.end(), r) != records.end());
        records.push_back(r);
        s.Byte(Building(b, 0xd1), r);
        u8 bytes[kStorageSize];
        for (u8 &v : bytes) {
            v = static_cast<u8>(f.Rnd(1, 255));
        }
        const auto word = [&bytes](DWORD at, int v) {
            const s16 w = static_cast<s16>(v);
            std::memcpy(bytes + at, &w, sizeof w);
        };
        word(4, b);
        bytes[8] = OneIn(f, 8) ? 0 : 1;
        for (DWORD g = 0; g < kGoodsAll; ++g) {
            bytes[0xa + g] = static_cast<u8>(Choose(f, {0, 0, 0, 2, 2, 2, 1, 3}));
            word(0x34 + g * 2, Choose(f, {0, 100, 400, 800, 3200, 3200, 6000, 6000, -5, f.Rnd(0, 6000)}));
            bytes[0xc4 + g] = static_cast<u8>(Choose(f, {7, 7, 7, 5, 6, 9}));
        }
        s.Block(Storage(r, 0), bytes, kStorageSize);
    }

    // Spaces behind a storage, one after the other, and what is in them.
    std::vector<int> Spaces(int b, int many)
    {
        std::vector<int> all;
        int before = b;
        for (int j = 0; j < many; ++j) {
            const int c = Make(New(), Choose(f, {0x3b, 0x3c, 0}));
            s.Byte(Building(c, 0), Choose(f, {1, 1, 0}));
            s.Word(Building(before, 0x3a), c);
            before = c;
            all.push_back(c);
        }
        return all;
    }
    void Put(int space, int good, int loads)
    {
        s.Word(Building(space, 0x12), good);
        s.Word(Building(space, 0x3c), loads);
    }
};

// The map: one of the sizes the game has, in the middle of the grid.
void Map(World &m)
{
    Feed &f = m.f;
    if (f.Snapshot()) {
        m.width = Get<s32>(f, kMapWidth);
        m.height = Get<s32>(f, kMapHeight);
        m.first = Get<s32>(f, kMapFirst);
        return;
    }
    m.width = m.height = Choose(f, {74, 110, 146, 174, 202, 226});
    const int edge = (kRow - m.width) / 2;
    m.first = edge * kRow + edge;
    m.s.Long(kMapFirst, m.first);
}

// Nothing in the city stands in the way: no good stands still, every one is wanted.
void Calm(World &m)
{
    u8 none[kGoodsAll * 4] = {};
    m.s.Block(kStopped, none, sizeof none);
    m.s.Block(kWanted, none, 64);
    m.s.Long(kKind84Wanted, 1);
    m.s.Long(kScienceMode, 1);
    m.s.Word(kScienceWord, 1);
}
// Some of it does.
void Trouble(World &m)
{
    Feed &f = m.f;
    s32 stopped[kGoodsAll];
    for (s32 &v : stopped) {
        v = OneIn(f, 8) ? Choose(f, {1, 0x100, -1}) : 0;
    }
    m.s.Block(kStopped, reinterpret_cast<const u8 *>(stopped), sizeof stopped);
    s16 wanted[32];
    for (s16 &v : wanted) {
        v = static_cast<s16>(OneIn(f, 3) ? Choose(f, {1, 0x100}) : 0);
    }
    wanted[0] = 0;
    m.s.Block(kWanted, reinterpret_cast<const u8 *>(wanted), sizeof wanted);
    m.s.Long(kKind84Wanted, OneIn(f, 2) ? 1 : 0);
    m.s.Long(kScienceMode, Choose(f, {1, 1, 1, 1, 0, 2}));
    m.s.Word(kScienceWord, Choose(f, {1, 1, 1, 1, 0, 0x101}));
}

// A building of the kind 0x25, for which 0x4873f0 looks up the player's city (and notes it when the one it had noted is
// none any more), what is traded there and the two gods' sanctuaries.
void PlayerCity(World &m)
{
    Feed &f = m.f;
    State &s = m.s;
    m.Make(m.New(), 0x25);
    s.Word(kWanted + 0x18, OneIn(f, 4) ? 1 : 0); // of the goods 0xc and 0xd
    s.Word(kWanted + 0x1a, OneIn(f, 4) ? 1 : 0);
    s.Long(kPlayerCity, f.Rnd(0, kCitiesAll - 1));
    if (f.Snapshot()) {
        return;
    }
    const int player = Choose(f, {0, kCitiesAll - 1, f.Rnd(0, kCitiesAll - 1), -1});
    for (int c = 0; c < kCitiesAll; ++c) {
        const DWORD at = kCities + static_cast<DWORD>(c) * kCitySize;
        s.Byte(at, c == player || OneIn(f, 2) ? 1 : 0);
        s.Byte(at + 2, c == player ? 0 : f.Rnd(1, 6));
        s.Word(at + 0xe, f.Rnd(0, 7));
        for (DWORD k = 0; k < 14; ++k) {
            s.Byte(at + 0xa8 + k, OneIn(f, 20) ? Choose(f, {0xc, 0xd}) : f.Rnd(0, 0xb));
        }
    }
    for (DWORD r = 0; r < 8; ++r) {
        s.Byte(kRegions + r * 72, Choose(f, {1, 1, 1, 0}));
        s.Byte(kRegions + r * 72 + 0x18, Choose(f, {f.Rnd(0, 0x15), f.Rnd(0, 0x15), 0x16}));
    }
    for (DWORD g : {kGodA, kGodB}) {
        s.Long(g + 0x14, static_cast<s32>((g - 0xef5dd8) / 0x34));
        if (OneIn(f, 2)) {
            s.Long(g + 8, 0);
            continue;
        }
        const int b = m.Make(m.New(), 0x54 + static_cast<int>((g - 0xef5dd8) / 0x34));
        s.Byte(Building(b, 0xda), OneIn(f, 2) ? 1 : 0);
        s.Long(g + 8, b);
    }
}

// A storage with the workers it needs, or not. Answers its number.
int Store(World &m, int b, int kind, bool sure)
{
    Feed &f = m.f;
    State &s = m.s;
    m.Make(b, kind);
    m.Settings(b);
    const int need = sure ? f.Rnd(1, 40) : Choose(f, {12, 1, f.Rnd(1, 40), f.Rnd(1, 40), 100, 0, -1, 400});
    if (kind != 0x3d) {
        // The share is the workers, times 100, over what is needed: 0 once that is more than 100 times as many.
        const int few = !sure && OneIn(f, 6) ? f.Rnd(1, 40) : 0;
        m.Needs(kind, few != 0 ? few * 100 + f.Rnd(-1, 1) : need);
        s.Word(Building(b, 0x40), few != 0 ? few : sure ? need : Choose(f, {need, need, need, 0, 1, 2, 3, 5, -need}));
        s.Byte(Building(b, 0xda), !sure && OneIn(f, 10) ? f.Rnd(1, 255) : 0);
        return b;
    }
    // The share is what is needed, times 100, over the workers of its main building: 0 above 100 times as many.
    const bool none = !sure && OneIn(f, 10);
    const int mainKind = f.Rnd(1, 0xdc), main = none ? 0 : m.Make(m.New(), mainKind);
    s.Word(Building(b, 0x38), main);
    s.Byte(Building(b, 0xda), OneIn(f, 2) ? 1 : 0); // not looked at for this kind
    s.Word(Building(b, 0x40), Choose(f, {0, 5}));   // nor its own workers
    if (!none) {
        m.Needs(mainKind, need);
        const int most = std::clamp(need * 100, -30000, 30000);
        s.Word(Building(main, 0x40), sure ? need : Choose(f, {need, need, most, most + 1, most - 1, 0, 1, -need}));
    }
    return b;
}
int SpacesOf(int kind) { return kind == 0x3d || kind == 0x3e ? 15 : 8; }

int StoreKind(Feed &f) { return Choose(f, {0x3a, 0x3a, 0x3d, 0x3d, 0x3e, 0x3e, 0x39, 0x3b, 0x3c, 0x3f, 0x10}); }
int AnyGood(Feed &f)
{
    return Choose(f, {7, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0x12, 0x12, 0x13, 0x11, 0x11, 8, 0xf, 6, 0x14, f.Rnd(1, 31)});
}
int TakerKind(Feed &f)
{
    const int kind = kTakers[f.Rnd(0, kTakersAll - 1)];
    return OneIn(f, 10) ? f.Rnd(0, 0xdc) : OneIn(f, 3) ? Choose(f, {0x84, 0x88}) : kind;
}
int LastNumber(World &m)
{
    Feed &f = m.f;
    const int most = m.Highest();
    return OneIn(f, 40)  ? Choose(f, {0, -1, 1})
           : OneIn(f, 8) ? most - 1
           : OneIn(f, 8) ? kLastBuilding
                         : most;
}

// Which area: every size of number, 0 (what the map has elsewhere) seldom.
int AnyArea(Feed &f) { return OneIn(f, 20) ? 0 : std::max(1, Spread(f, 255)); }

// One kind or one good of the tables with everything else as it must be: what the tables say decides alone.
Input Plain(World &m, TakerInput which, int kind, int good)
{
    Feed &f = m.f;
    State &s = m.s;
    Calm(m);
    if (AskedAs(good) < 0 && good == 0x11) {
        s.Long(kScienceMode, OneIn(f, 2) ? 1 : 0);
    }
    const int taker = m.Taker(kind, good);
    if (OneIn(f, 2) && AskedAs(good) < 0) {
        s.Word(Building(taker, 0x12), f.Rnd(1, 9)); // whatever is asked for instead
    }
    if (good == 0x11) { // the kinds 0x84 and 0x88 answer for it by these, 0x88 by all three
        if (OneIn(f, 4)) {
            s.Byte(Building(taker, 0xc4), Choose(f, {0x20, 0x40, 0x60, 0xbf, 0xdf}));
        }
        if (OneIn(f, 4)) {
            s.Byte(Building(taker, 0x44), 0);
        }
        if (OneIn(f, 3)) {
            s.Word(Building(taker, 0xb8), Choose(f, {0, 0, 0x100, -1}));
        }
    }
    Input in;
    if (which == kTakerFind) {
        const int b = Store(m, m.New(), 0x3a, true);
        const std::vector<int> spaces = m.Spaces(b, 8);
        m.Put(OneOf(f, spaces), good, f.Rnd(1, 400));
        in.args[0] = b;
    }
    else {
        in.args[0] = good;
        in.args[1] = m.area;
        in.args[2] = OneIn(f, 2) ? 0 : 1 + Spread(f, kLastBuilding - 1);
    }
    s.Long(kHighest, m.Highest());
    return in;
}

// The state and the input of one function. ready: as it is (a snapshot's), only the numbers are chosen.
Input Make(World &m, TakerInput which, bool ready, const std::vector<int> &stores)
{
    Feed &f = m.f;
    State &s = m.s;
    Input in;
    if (ready) {
        const int b = stores.empty() || OneIn(f, 5) ? 1 + Spread(f, kLastBuilding - 1) : OneOf(f, stores);
        const int good = OneIn(f, 4) ? AnyGood(f) : f.Rnd(1, 22), area = Get<u8>(f, Building(b, 0x14));
        const int other = OneIn(f, 2) ? b : 1 + Spread(f, kLastBuilding - 1);
        switch (which) {
        case kTakerFind: in.args[0] = b; break;
        case kTakerAny:
            in.args[0] = good;
            in.args[1] = OneIn(f, 2) ? 400 : Spread(f, 4095);
            in.args[2] = area;
            in.args[3] = other;
            break;
        case kTakerWorkshop:
            in.args[0] = good;
            in.args[1] = area;
            in.args[2] = other;
            break;
        case kTakerCanSend:
            in.args[0] = b;
            in.args[1] = good;
            break;
        case kTakerRoom: in.args[0] = OneIn(f, 4) ? f.Rnd(0, kGoodsAll - 1) : f.Rnd(1, 22); break;
        }
        return in;
    }

    m.area = AnyArea(f);
    Map(m);
    if (which == kTakerFind && OneIn(f, 8)) {
        return Plain(m, which, Choose(f, {0x88, 0x88, 0x84}), 0x11);
    }
    Trouble(m);
    const int good = AnyGood(f);
    if (which == kTakerRoom) { // the storages, each of the four conditions for one failing now and then
        const int wanted = Choose(f, {f.Rnd(1, 8), f.Rnd(1, 8), f.Rnd(1, 22), f.Rnd(9, 31), 0, 9, -1, f.Rnd(0, 35)});
        for (int k = Choose(f, {0, 1, 1, 2, 3, 5}); k > 0; --k) {
            const int kind = Choose(f, {0x3a, 0x3a, 0x3a, 0x39, 0x39, 0x3d, 0x38}), b = m.New();
            m.Make(b, kind);
            m.Settings(b);
            if (OneIn(f, 10)) {
                s.Byte(Building(b, 0), Choose(f, {0, 2}));
            }
            if (OneIn(f, 10)) {
                s.Byte(Building(b, 0x44), 0);
            }
            if (OneIn(f, 10)) {
                s.Word(Building(b, 0x20), Choose(f, {0, -1}));
            }
            if (OneIn(f, 10)) {
                s.Word(Building(b, 0x40), Choose(f, {0, -1}));
            }
            s.Word(Building(b, 0x56), Choose(f, {0, -1, 100, f.Rnd(1, 3000), 3200}));
            for (DWORD g = 1; g <= 8; ++g) {
                s.Word(Building(b, 0x56 + g * 2), Choose(f, {0, 100, f.Rnd(0, 3000), 3200, 6000}));
            }
            for (int c : m.Spaces(b, OneIn(f, 3) ? f.Rnd(0, 9) : 8)) {
                const int held = Choose(f, {0, 0, wanted, wanted, f.Rnd(1, 22)});
                m.Put(c, held, held == 0 ? 0 : Choose(f, {400, 100, f.Rnd(0, 400), 399, 401}));
            }
        }
        s.Long(kHighest, LastNumber(m));
        in.args[0] = wanted;
        return in;
    }

    std::vector<int> goods = {good};
    int from = 0; // the storage that asks
    if (which == kTakerFind || which == kTakerCanSend) {
        const int kind = StoreKind(f), many = SpacesOf(kind);
        const bool nought = which == kTakerCanSend && OneIn(f, 12); // the building 0 is looked at before it is refused
        from = Store(m, nought ? 0 : m.New(), kind, !OneIn(f, 3));
        const std::vector<int> spaces =
            m.Spaces(from, OneIn(f, 4) ? Choose(f, {0, 1, many - 1, many + 1, f.Rnd(2, 16)}) : many);
        const int one = Choose(f, {0, 0, 0, 0, 1, 7, 8, 9, 14, 15}); // the only one with the good; 0: some have it
        for (std::size_t j = 0; j < spaces.size(); ++j) {
            const bool here = one != 0 ? static_cast<int>(j) == one - 1 : OneIn(f, 3);
            const int held = here ? good : one != 0 ? 0 : AnyGood(f);
            m.Put(spaces[j], held, OneIn(f, 6) ? Choose(f, {0, -1, 1}) : f.Rnd(1, 400));
            goods.push_back(held);
        }
        if (which == kTakerFind && !nought && OneIn(f, 6)) {
            // After the last space the walk goes on from the record 0.
            const int after = m.Make(m.New(), 0x3b);
            m.Put(after, good, 100);
            m.Make(0, 0);
            s.Word(Building(0, 0x3a), after);
        }
        if (which == kTakerFind && !f.Snapshot() && !Larger() && !spaces.empty() && OneIn(f, 12) &&
            std::find(m.records.begin(), m.records.end(), kLastStorage) == m.records.end()) {
            // A space below the first building, in the last storage record's place, with the good.
            static_assert(kStorages + (kLastStorage + 1) * kStorageSize == kBuildings);
            m.records.push_back(kLastStorage);
            s.Word(Building(spaces.back(), 0x3a), -1);
            m.Put(-1, good, 100);
        }
        if (which == kTakerFind && Larger() && !f.Snapshot() && OneIn(f, 25)) {
            // A tile so far off that its area is read from the buildings' old place, which the table that does not move
            // still leads to.
            const s32 off = static_cast<s32>(kBuildings + 0x1000u - kAreas) - m.first;
            s.Word(Building(from, 0x28), off / kRow - 1);
            s.Word(Building(from, 0x26), kRow + off % kRow);
            u8 there = 0; // the takers below are of the area read there
            std::memcpy(&there, reinterpret_cast<const void *>(static_cast<std::uintptr_t>(kBuildings + 0x1000u)), 1);
            m.area = there;
        }
    }

    for (int k = Choose(f, {0, 1, 1, 2, 3, 4}); k > 0; --k) {
        const int b = m.Taker(TakerKind(f), OneIn(f, 6) ? AnyGood(f) : OneOf(f, goods));
        m.Doubt(b, Choose(f, {4, 12, 12, 40}));
    }
    if (which != kTakerFind) {
        if (OneIn(f, 6)) {
            PlayerCity(m);
        }
        // Storages that may take it (0x5b4780).
        for (int k = Choose(f, {0, 0, 1, 1, 2, 3}); k > 0; --k) {
            const int kind = Choose(f, {0x39, 0x3a, 0x3d, 0x3e, 0x3e, 0x3c}), b = Store(m, m.New(), kind, !OneIn(f, 4));
            for (int c : m.Spaces(b, SpacesOf(kind))) {
                const int held = Choose(f, {0, 0, good, f.Rnd(1, 22)});
                m.Put(c, held, held == 0 ? 0 : Choose(f, {400, 100, f.Rnd(0, 400)}));
            }
            for (DWORD g = 1; g <= 8; ++g) {
                s.Word(Building(b, 0x56 + g * 2), f.Rnd(0, 600));
            }
        }
        const int most = m.records.empty() ? 0 : *std::max_element(m.records.begin(), m.records.end());
        s.Long(kStorageHighest, OneIn(f, 10) ? most - 1 : most);
    }
    s.Long(kHighest, LastNumber(m));

    const int other = m.made.empty() || OneIn(f, 3) ? 1 + Spread(f, kLastBuilding - 1)
                      : OneIn(f, 3)                 ? 0
                                                    : OneOf(f, m.made);
    const int area = OneIn(f, 12) ? Choose(f, {m.area + 0x100, -1, m.area + 1, 0}) : m.area;
    const int asked = OneIn(f, 8) ? Choose(f, {0, -1, 0x7fffffff, 1, 2, 3, f.Rnd(4, 6)}) : good;
    switch (which) {
    case kTakerFind: in.args[0] = from; break;
    case kTakerAny:
        in.args[0] = OneIn(f, 8) ? Choose(f, {0, 1, 2, 3, f.Rnd(1, 8)}) : good;
        in.args[1] = OneIn(f, 2) ? 400 : OneIn(f, 10) ? -f.Rnd(1, 9) : Spread(f, 4095);
        in.args[2] = area;
        in.args[3] = other;
        break;
    case kTakerWorkshop:
        in.args[0] = asked;
        in.args[1] = area;
        in.args[2] = other;
        break;
    case kTakerCanSend:
        in.args[0] = from;
        in.args[1] = OneIn(f, 8) ? Choose(f, {1, 2, 3, f.Rnd(1, 22)}) : good;
        break;
    case kTakerRoom: break; // made above
    }
    return in;
}

} // namespace

void TakerSynthetic(Feed &f, TakerInput which)
{
    World m(f);
    // The larger layout takes ten times as long for each input and asks only where the records are: without the tables.
    const bool tables = !Larger() && (which == kTakerFind || which == kTakerWorkshop);
    const int plain = tables ? 2 * kKindsAll + 8 * kTakersAll * kGoodsKnown : 0;
    const int count = plain + (Larger() ? 1200 : 2400) * f.Scale();
    for (int i = 0; i < count; ++i) {
        m.Empty();
        Input in;
        if (i < plain) {
            m.area = AnyArea(f);
            Map(m);
            if (i < 2 * kKindsAll) { // every kind, for a good the tables know
                in = Plain(m, which, kFirstKind + i % kKindsAll, Choose(f, {7, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0x13}));
            }
            else { // every good, for every kind that works with some
                const int j = i - 2 * kKindsAll;
                in = Plain(m, which, kTakers[j % kTakersAll], kFirstGood + j / kTakersAll % kGoodsKnown);
            }
        }
        else {
            in = Make(m, which, false, {});
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}

// On a snapshot: a third of the inputs on the state as it is, for the others the same records laid over it.
void TakerReal(Feed &f, TakerInput which)
{
    std::vector<int> stores;
    for (int b = 1; b <= kLastBuilding; ++b) {
        const int kind = Get<s16>(f, Building(b, 0x10));
        if (Get<u8>(f, Building(b, 0)) == 1 && kind >= 0x39 && kind <= 0x3e) {
            stores.push_back(b);
        }
    }
    World m(f);
    const int count = 180 * f.Scale();
    for (int i = 0; i < count; ++i) {
        m.Empty();
        const Input in = Make(m, which, i % 3 == 0, stores);
        const bool ok = f.Compare(in);
        m.s.Back();
        if (!ok) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
