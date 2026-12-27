// The offline comparison's inputs for the events' questions, the messages' picture, the goods' trade states and the
// gods' goods (offline_message_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Each input makes a small state of its own, and all of it is put back after the comparison (in the synthetic states
// the last one stays, for the end values fed afterwards): a few storages with their spaces, the first and the last
// building among them, one event or god, or the foreign cities. A record's other bytes are at random, never 0, and what
// a function writes holds something else before the call. On a snapshot every other input leaves the game's storages as
// they are.
//
// 0x489230 follows a storage's spaces (+0x3a) without a limit and checks no number it reads: every chain here ends,
// every number given is one of its table's, and the goods are 0 .. 35.
#include "games/zeus/reimpl/offline/offline_message_inputs.h"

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
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kEvents = 0x9173f4, kEventSize = 0x7c;
constexpr DWORD kGods = 0xef5dd8, kGodSize = 0x34;
constexpr DWORD kCities = 0x8fbac0, kCitySize = 0x23c;
constexpr DWORD kGoodRecords = 0x1607e68, kGoodRecordSize = 0x60, kGoodState = 0x5c;
constexpr DWORD kGoodsListCount = 0x10dfe3c, kGoodsList = 0x10dfe40;
constexpr DWORD kHighest = 0x91ebf8, kBuildingSize = 0x118;
constexpr DWORD kStorages = 0x9214f8, kStorageSize = 0x10c;
constexpr int kEventCount = 150, kGodCount = 14, kCityCount = 22, kGoodCount = 36, kListRoom = 22;
constexpr int kLastBuilding = 3999, kLastStorage = 199, kTiles = 228 * 228;
constexpr int kStore = 0x3a, kPool = 0x39, kSpace = 0x3c; // the kinds of building that hold goods, and a store's space
constexpr int kPooledGoods = 8;                         // a pool takes the goods 1 .. 8

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
bool OneIn(Feed &f, int n) { return f.Rnd(1, n) == 1; }
// 0 .. most, each size (0, 1, 2 .. 3, 4 .. 7, ...) as likely: the game's ranges are checked size by size.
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
int Index(Feed &f, int n) { return OneIn(f, 2) ? f.Rnd(0, n - 1) : Spread(f, n - 1); }

template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}

// The state's changes: committed as they are made, and what was there put back by Back().
class State {
public:
    explicit State(Feed &f) : f_(f) {}
    template <typename V> void Set(DWORD address, V v)
    {
        Keep(address, sizeof v);
        std::memcpy(f_.At<u8>(address), &v, sizeof v);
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
    void Keep(DWORD address, DWORD n) { at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}}); }
    Feed &f_;
    std::vector<Part> at_;
};

// A building's field, counted from where the table is now: right in the larger layout too.
DWORD Building(int b, DWORD field)
{
    return Feed::Place(::zeus::kBuildingTable.address) + static_cast<DWORD>(b) * kBuildingSize + field;
}
DWORD Storage(int r, DWORD field) { return kStorages + static_cast<DWORD>(r) * kStorageSize + field; }
DWORD StorageLimit(int r, int good) { return Storage(r, 0x34 + 2 * static_cast<DWORD>(good)); }
DWORD EventAt(int i) { return kEvents + static_cast<DWORD>(i) * kEventSize; }
DWORD GodAt(int i) { return kGods + static_cast<DWORD>(i) * kGodSize; }

// What a storage's space shows once goods go into it is an image number, read through two pointers to memory the game
// allocates (0x15479bc, 0x12e2cfc; outside the exe's data and every snapshot): two small tables stand in for it, the
// same for both sides.
void ImageTables(Feed &f)
{
    constexpr struct {
        DWORD pointer, size, first;
    } kTables[] = {{0x15479bc, 0x120, 0x01000000}, {0x12e2cfc, 0x400, 0x02000000}};
    for (const auto &t : kTables) {
        const DWORD at = f.Scratch(t.size);
        if (!at) {
            f.Note("gods' goods: no scratch memory for the image tables (the image paths fault in both sides)");
            return;
        }
        for (DWORD i = 0; i < t.size; i += 4) {
            *f.At<u32>(at + i) = t.first + i * 0x10u;
        }
        f.Commit(at, t.size);
        *f.At<u32>(t.pointer) = at;
        f.Commit(t.pointer, 4);
    }
}

// How much of a good the storages say they have room for, as 0x488a60 counts it (a million at most): only so that the
// amounts asked for fall around it; the comparison does not look at it.
s32 Room(Feed &f, int good)
{
    s32 total = 0, left = 1000000;
    const s32 highest = std::min(Get<s32>(f, kHighest), kLastBuilding);
    for (int b = 1; b <= highest; ++b) {
        const auto word = [&f](int n, DWORD field) { return static_cast<s32>(Get<s16>(f, Building(n, field))); };
        const int kind = word(b, 0x10);
        if ((kind != kStore && kind != kPool) || Get<u8>(f, Building(b, 0)) != 1 ||
            Get<u8>(f, Building(b, 0x44)) == 0 || word(b, 0x20) <= 0 || word(b, 0x40) <= 0) {
            continue;
        }
        const int r = Get<u8>(f, Building(b, 0xd1));
        const int state = Get<u8>(f, Storage(r, 0xa + static_cast<DWORD>(good)));
        const s32 limit = Get<s16>(f, StorageLimit(r, good));
        if (state != 0 && state != 2) {
            continue;
        }
        s32 n = 0;
        if (kind == kStore) {
            s32 space = 0, held = 0;
            int spaces = 0;
            for (s32 c = word(b, 0x3a); c > 0 && spaces < 100; c = word(c, 0x3a), ++spaces) {
                const s32 has = word(c, 0x12), loads = word(c, 0x3c);
                space += has == 0 ? 400 : has == good ? 400 - loads : 0;
                held += has != 0 && has == good && spaces < 8 ? loads : 0;
            }
            held = spaces < 8 ? 0 : held;
            n = std::min({space, limit - held, limit, left});
        }
        else {
            if (good < 1 || good > kPooledGoods) {
                continue;
            }
            n = std::min(limit - word(b, 0x56 + 2 * static_cast<DWORD>(good)), word(b, 0x56));
            if (n <= 0) {
                continue;
            }
            n = std::min(n, left);
        }
        total += n;
        left -= n;
        if (left <= 0) {
            break;
        }
    }
    return total;
}

// Everything a state is made with.
struct World {
    Feed &f;
    State s;
    std::vector<int> made; // the buildings made in this state, each once

    explicit World(Feed &feed) : f(feed), s(feed) {}

    // A building not made yet: the first, the last, small ones and any.
    int NewBuilding()
    {
        for (;;) {
            const int b = OneIn(f, 12)  ? kLastBuilding
                          : OneIn(f, 4) ? f.Rnd(1, 31)
                                        : 1 + Spread(f, OneIn(f, 3) ? kLastBuilding - 1 : 250);
            if (std::find(made.begin(), made.end(), b) == made.end()) {
                made.push_back(b);
                return b;
            }
        }
    }
    void Record(int b, int kind)
    {
        if (!f.Snapshot()) {
            s.Noise(Building(b, 0), kBuildingSize);
        }
        s.Word(Building(b, 0x10), kind);
        s.Long(Building(b, 0xc), Choose(f, {0, kTiles - 1, f.Rnd(0, kTiles - 1), f.Rnd(0, kTiles - 1)}));
        s.Word(Building(b, 0x38), 0);
        s.Word(Building(b, 0x3a), 0);
    }
    // One storage that takes goods, now and then with one of what 0x489230 asks for missing.
    void Store(std::initializer_list<int> goods, int most)
    {
        const int kind = Choose(f, {kStore, kStore, kStore, kPool, kPool, Choose(f, {0x38, 0x3b, 0x3d, 0x3e})});
        const int b = NewBuilding();
        const int r = Choose(f, {0, kLastStorage, f.Rnd(0, kLastStorage), f.Rnd(0, kLastStorage)});
        Record(b, kind);
        const int missing = f.Rnd(0, 29); // 0 .. 3: that one
        s.Byte(Building(b, 0), missing == 0 ? Choose(f, {0, 2}) : 1);
        s.Byte(Building(b, 0x44), missing == 1 ? 0 : f.Rnd(1, 255));
        s.Word(Building(b, 0x20), missing == 2 ? Choose(f, {0, -1}) : Choose(f, {1, 0x100, f.Rnd(1, 0x7fff)}));
        s.Word(Building(b, 0x40), missing == 3 ? Choose(f, {0, -1}) : Choose(f, {1, 0x100, f.Rnd(1, 0x7fff)}));
        s.Word(Building(b, 0x4a), OneIn(f, 20) ? 1 : 0);
        s.Byte(Building(b, 0xd1), r);
        for (int g = 0; g < kGoodCount; ++g) {
            s.Byte(Storage(r, 0xa + static_cast<DWORD>(g)), Choose(f, {0, 0, 0, 2, 2, 2, 2, 1, 3}));
            s.Word(StorageLimit(r, g), Choose(f, {99, 100, 101, 199, 200, 201, 399, 400, 401, 800, 1200, f.Rnd(0, most),
                                                  f.Rnd(0, most), most, 0, f.Rnd(-300, -1)}));
        }
        if (kind != kStore) {
            s.Word(Building(b, 0x56), Choose(f, {0, 1, 50, 100, 400, 1200, f.Rnd(0, most), f.Rnd(0, most)}));
            for (int g = 1; g <= kPooledGoods; ++g) {
                s.Word(Building(b, 0x56 + 2 * static_cast<DWORD>(g)), Choose(f, {0, 0, 1, 100, 400, f.Rnd(0, most)}));
            }
            return;
        }
        int before = b;
        for (int left = Choose(f, {8, 8, 8, 8, 8, 8, 7, 9, 1, 0}), empty = f.Rnd(0, 3); left > 0; --left) {
            const int c = NewBuilding();
            Record(c, kSpace);
            s.Byte(Building(c, 0), 1);
            s.Word(Building(c, 0x38), b);
            const int has = f.Rnd(0, 3) < empty ? 0 : OneIn(f, 5) ? f.Rnd(1, 0x16) : Choose(f, goods);
            s.Word(Building(c, 0x12), has);
            s.Word(Building(c, 0x3c), has == 0 ? 0 : Choose(f, {1, 100, 399, 400, 400, f.Rnd(1, 400)}));
            s.Word(Building(before, 0x3a), c);
            before = c;
        }
    }
    // Up to count storages, none at times, the last building in use often the last of them or the one before it.
    void Stores(std::initializer_list<int> goods, int count, int most)
    {
        made.clear();
        int last = 0;
        for (int n = OneIn(f, 12) ? 0 : f.Rnd(1, count); n > 0; --n) {
            Store(goods, most);
        }
        for (int b : made) {
            const int kind = Get<s16>(f, Building(b, 0x10));
            last = kind == kSpace ? last : std::max(last, b);
        }
        const s32 now = Get<s32>(f, kHighest);
        s.Long(kHighest, f.Snapshot() ? std::max(now, last)
                                      : Choose(f, {last, last, last, last, last, last, last, last, last, last - 1, 0,
                                                   std::min(last + 40, kLastBuilding)}));
    }

    // An event and what it asks for, the amount around what there is room for and around twice that.
    void Event(DWORD e, bool stores)
    {
        s.Noise(e, kEventSize);
        const int good = Choose(f, {0x13, 0x13, 0x13, 0x17, 0x17, 0x17, 0x18, f.Rnd(1, 8), f.Rnd(1, 8), f.Rnd(1, 8),
                                    f.Rnd(1, 0x16), f.Rnd(1, 0x16), Choose(f, {0, 0x12, 0x14, 0x16, 0x19, 0x23})});
        if (stores) {
            Stores({good, good, good, 7, 0x13}, 4, 3200);
        }
        s.Byte(e + 2, Choose(f, {0x17, 0x17, 0x17, 0x1d, 0x1d, 0x1d, 0x20, 0x20, 0x20, 0x20, 1, 0,
                                 Choose(f, {0x16, 0x18, 0x1c, 0x1e, 0x1f, 0x21, 0x97, 0x9d, 0xa0}), f.Rnd(0, 255)}));
        s.Word(e + 4, good);
        s.Long(e + 0x28, static_cast<s32>(f.Bits()));
        s.Word(e + 0x30, f.Rnd(0, 7) ? f.Rnd(0, 5) : Choose(f, {6, 7, 8, 9, 0xa, 0xb, 9, -1, 0x100, 0x104, -32768}));
        const s32 room = Room(f, good) / (good == 0x13 ? 400 : 100);
        const s32 amount = Choose(f, {room, room, room + 1, room + 1, room - 1, 2 * room - 1, 2 * room, 2 * room,
                                      2 * room + 1, 2 * room + 1, 2 * room + 2, 1, 0, -1, -2, f.Rnd(1, 40),
                                      f.Rnd(-40, 40),
                                      Choose(f, {32767, -32768, f.Rnd(-32768, 32767)})});
        s.Word(e + 0xc, amount);
    }

    // The list of the goods the city has; what stands after its end would count too.
    void List(int kind)
    {
        s.Long(kGoodsListCount, Choose(f, {0, -1, 1, 1, 1, 2, 2, 3, 3, 4, 6, f.Rnd(1, kListRoom), kListRoom}));
        for (int i = 0; i < kListRoom; ++i) {
            const int any = Choose(f, {1, 2, 5, 6, 7, 3, 4, 8, 0x15, f.Rnd(1, kListRoom)});
            s.Long(kGoodsList + static_cast<DWORD>(i) * 4,
                   kind == 1   ? Choose(f, {1, 2, any, any})
                   : kind == 2 ? Choose(f, {5, 6, 7, 7, any, any})
                               : any);
        }
    }
    // A god with something pending, its goods those the storages here have spaces with.
    void God(DWORD g, bool stores)
    {
        s.Noise(g, kGodSize);
        const int kind = Choose(f, {1, 1, 1, 1, 2, 2, 2, 2, 2, 4, 4, 8, 8, 10, 10, f.Rnd(1, 10), f.Rnd(1, 10),
                                    Choose(f, {0, 11, 13, -1, 0x101, static_cast<int>(0x80000001u)})});
        if (stores) {
            switch (kind) {
            case 1: Stores({1, 2}, 3, 2000); break;
            case 2: Stores({7, 5, 6}, 3, 2000); break;
            case 8: Stores({0x14, 0xd}, 3, 2000); break;
            default: Stores({3, 0x15}, 3, 2000); break;
            }
        }
        List(kind);
        s.Long(g + 0x14, kind);
        s.Long(g + 0x28, Choose(f, {0, 0, -1, -f.Rnd(1, 500), 1, f.Rnd(2, 60), f.Rnd(2, 60), 100, f.Rnd(100, 400), 400,
                                    f.Rnd(100, 700), OneIn(f, 4) ? f.Rnd(700, 2000) : 200}));
        s.Long(g + 0x2c, Choose(f, {0, -1, -f.Rnd(1, 500), 1, 1, f.Rnd(2, 60), f.Rnd(100, 700), 400}));
        s.Byte(g + 0x30, OneIn(f, 12) ? 0 : Choose(f, {1, 1, 1, 0x80, 255, f.Rnd(1, 255)}));
    }

    // The foreign cities: mostly none that has the good, or one (the first, the last, any); every other fails in one of
    // the things asked for, or has the good only the other way.
    void Cities(int good)
    {
        const int one = Choose(f, {-1, -1, -1, 0, kCityCount - 1, f.Rnd(0, kCityCount - 1), f.Rnd(0, kCityCount - 1)});
        const DWORD g = static_cast<DWORD>(good);
        const bool sells = OneIn(f, 2);
        for (int i = 0; i < kCityCount; ++i) {
            const DWORD c = kCities + static_cast<DWORD>(i) * kCitySize;
            const int fails = i == one ? -1 : f.Rnd(0, 8);
            s.Noise(c, kCitySize);
            s.Byte(c, fails == 0 ? 0 : f.Rnd(1, 255));
            s.Byte(c + 2, fails == 1 ? Choose(f, {0, 5, 6}) : Choose(f, {1, 2, 3, 4, 7}));
            s.Long(c + 0x170, fails == 2 ? 0 : 1);
            s.Byte(c + 0x174, fails == 3 ? 0xff : 0xfb);
            s.Long(c + 0xd4, fails == 4 ? 1 : Choose(f, {0, 2, -1, 0x101}));
            s.Byte(c + 5, fails == 5 ? 0 : f.Rnd(1, 255));
            s.Byte(c + 0x60 + g, fails == 6 ? 0 : f.Rnd(1, 255));
            s.Byte(c + 0x3c + g, fails >= 7 || (i == one && sells) ? Choose(f, {0, 2, 255}) : 1);
            s.Byte(c + 0x18 + g, fails >= 7 || (i == one && !sells) ? Choose(f, {0, 2, 255}) : 1);
        }
    }
    void Trade(int good)
    {
        s.Noise(kGoodRecords, kGoodRecordSize * kGoodCount);
        s.Long(kGoodRecords + static_cast<DWORD>(good) * kGoodRecordSize + kGoodState,
               Choose(f, {5, 5, 5, 5, 7, 7, 7, 7, 9, 4, 6, 8, 0x105, 0x10007, AnySize(f)}));
        Cities(good);
    }
};

// One input; change: with a state of its own, else the game's (on a snapshot) as far as it can be used.
Input Make(World &m, MessageInput which, bool change)
{
    Feed &f = m.f;
    Input in;
    switch (which) {
    case kMessageAsks: {
        const DWORD e = EventAt(Index(f, kEventCount));
        in.self = e;
        const int good = Get<s16>(f, e + 4); // (in an event that asks for nothing it may be no good at all)
        if (change || good < 0 || good >= kGoodCount || OneIn(f, 2)) {
            m.Event(e, change);
        }
        f.Buffers(in);
        break;
    }
    case kMessageTrade: {
        const int good = Index(f, kGoodCount);
        if (change) {
            m.Trade(good);
        }
        else { // the game's cities, for a good in the state 5, 7 or 9
            m.s.Long(kGoodRecords + static_cast<DWORD>(good) * kGoodRecordSize + kGoodState,
                     Choose(f, {5, 7, 5, 7, 9}));
        }
        in.args[0] = good;
        break;
    }
    case kMessageGoods: {
        const DWORD g = GodAt(Index(f, kGodCount));
        in.self = g;
        if (change || !OneIn(f, 8)) {
            m.God(g, change);
        }
        break;
    }
    }
    return in;
}

} // namespace

void MessageContentFill(Feed &f, DWORD address, DWORD size)
{
    for (DWORD i = 0; i < size; ++i) {
        *f.At<u8>(address + i) = static_cast<u8>(f.Rnd(0x11, 0xfe));
    }
}

void MessageSynthetic(Feed &f, MessageInput which)
{
    World m(f);
    if (which == kMessageGoods) {
        ImageTables(f);
    }
    // In the larger layout a comparison takes a hundred times as long (the whole state is renumbered around it).
    const bool larger = Feed::Place(::zeus::kBuildingTable.address) != ::zeus::kBuildingTable.address;
    const int count =
        (which == kMessageAsks ? 5000 : which == kMessageGoods ? (larger ? 1200 : 3000) : 1500) * f.Scale();
    for (int i = 0; i < count; ++i) {
        m.s.Back();
        if (!f.Compare(Make(m, which, true))) {
            return;
        }
    }
}

void MessageReal(Feed &f, MessageInput which)
{
    World m(f);
    if (which == kMessageGoods) {
        ImageTables(f);
    }
    for (int i = 0; i < 200 * f.Scale(); ++i) {
        const bool more = f.Compare(Make(m, which, i % 2 != 0));
        m.s.Back();
        if (!more) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
