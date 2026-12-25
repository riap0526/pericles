// The offline comparison's inputs for the jobs that write through pointers into the game's tables
// (offline_pointer_inputs.h).
//
// The synthetic states fill what these functions read with values around the ones they tell apart and, at times, any
// value; the counts that bound their writes (the highest building, the queue's and the events' counts) stay inside the
// tables, the domain their declared memory was worked out for (the game keeps them there). The image is the exe's own
// layout: the tables are where the exe has them. On a snapshot the state is the game's and only the arguments are
// chosen.
#include "games/zeus/reimpl/offline_pointer_inputs.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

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
u8 SmallByte(Feed &f)
{
    return static_cast<u8>(Choose(f, {0, 0, 1, 1, 2, 3, f.Rnd(0, 255)}));
}

// The buildings (the exe's own layout: 4000 of 0x118 from 0x92e658) and the highest number looked at.
constexpr DWORD kBuildingAt = 0x92e658, kBuildingSize = 0x118;
constexpr int kBuildingsAll = 4000;
constexpr DWORD kHighestBuilding = 0x91ebf8;
DWORD Building(int b, DWORD field)
{
    return kBuildingAt + static_cast<DWORD>(b) * kBuildingSize + field;
}
// The desirability grid (signed bytes, 228 x 228) and the tile offsets of the larger footprints.
constexpr DWORD kDesirabilityGrid = 0xc9b4e8, kGridTiles = 228 * 228;

// The highest building: within the table (the game keeps it there), now and then 0 or below.
void HighestBuilding(Feed &f)
{
    Put<s32>(f, kHighestBuilding, Choose(f, {f.Rnd(1, 40), f.Rnd(1, 40), f.Rnd(1, 3999), 3999, 1, 0, -1}));
    f.Commit(kHighestBuilding, 4);
}

void RandomBuildings(Feed &f)
{
    for (int b = 0; b < kBuildingsAll; ++b) {
        Put<u8>(f, Building(b, 0), static_cast<u8>(Choose(f, {1, 1, 1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<u8>(f, Building(b, 3), static_cast<u8>(Choose(f, {1, 1, 2, 3, 4, 5, 0, f.Rnd(0, 6)})));
        Put<u8>(f, Building(b, 5), static_cast<u8>(Choose(f, {0, 1, 1, f.Rnd(0, 255)})));
        // The first tile far enough from the grid's ends for a 6 x 6 footprint either way.
        Put<s32>(f, Building(b, 0xc), f.Rnd(6 * 229, kGridTiles - 6 * 229));
        Put<u16>(f, Building(b, 0x10), static_cast<u16>(Choose(f, {0x23, 0x24, 0xd9, 0x39, 0x39, 0x22, f.Rnd(0, 0xffff)})));
        Put<s16>(f, Building(b, 0x1c), static_cast<s16>(Choose(f, {0, f.Rnd(1, 300), f.Rnd(1, 300), f.Rnd(-32768, 32767)})));
        Put<s16>(f, Building(b, 0x20), static_cast<s16>(Choose(f, {0, 1, -1, f.Rnd(1, 900)})));
        Put<s16>(f, Building(b, 0x2a), static_cast<s16>(Choose(f, {0, f.Rnd(1, 20), f.Rnd(-2, 1999), f.Rnd(-32768, 32767)})));
        Put<u8>(f, Building(b, 0x35), SmallByte(f));
        Put<u8>(f, Building(b, 0x3f), SmallByte(f));
        Put<u8>(f, Building(b, 0x44), SmallByte(f));
        for (DWORD k = 1; k <= 8; ++k) {
            Put<s16>(f, Building(b, 0x56 + k * 2), static_cast<s16>(Choose(f, {0, f.Rnd(1, 40), f.Rnd(0, 400), f.Rnd(-32768, 32767)})));
        }
        for (DWORD k = 0x6c; k <= 0x78; ++k) {
            Put<u8>(f, Building(b, k), SmallByte(f));
        }
        Put<u8>(f, Building(b, 0x85), SmallByte(f));
        Put<s32>(f, Building(b, 0x88), BySize(f));
        Put<u8>(f, Building(b, 0xce), SmallByte(f));
        Put<u8>(f, Building(b, 0xd0), SmallByte(f));
        Put<u32>(f, Building(b, 0x100), static_cast<u32>(Choose(f, {0, 1, 2, f.Rnd(3, 100), BySize(f)})));
    }
    f.Commit(kBuildingAt, kBuildingSize * kBuildingsAll);
    for (DWORD t = 0; t < kGridTiles; ++t) {
        Put<u8>(f, kDesirabilityGrid + t, static_cast<u8>(Choose(f, {0, f.Rnd(-20, 20), f.Rnd(-128, 127)})));
    }
    f.Commit(kDesirabilityGrid, kGridTiles);
    HighestBuilding(f);
}

// The yearly counters 0x4886e0 sums and clears, the water count and the timers' count.
void RandomCityCounts(Feed &f)
{
    for (DWORD a = 0xfe9694; a < 0xfe96ac; a += 4) {
        Put<s32>(f, a, f.Rnd(0, 2) ? f.Rnd(-50, 5000) : BySize(f));
    }
    f.Commit(0xfe9694, 0x18);
    for (DWORD a = 0xfe9724; a < 0xfe9844; a += 4) {
        Put<s32>(f, a, f.Rnd(0, 2) ? f.Rnd(-50, 5000) : BySize(f));
    }
    f.Commit(0xfe9724, 0x120);
}

// The storage records (200 of 0x10c from 0x9214f8; the building's word at +4, the flag at +8, the kinds' bytes at
// +0xb .. +0x12) and the highest one looked at.
constexpr DWORD kStorage = 0x9214f8, kStorageSize = 0x10c, kStorageCount = 0x91ebf0;
void RandomStorage(Feed &f)
{
    for (DWORD r = 0; r < 200; ++r) {
        const DWORD at = kStorage + r * kStorageSize;
        Put<s16>(f, at + 4, static_cast<s16>(Choose(f, {0, f.Rnd(1, 40), f.Rnd(1, 40), f.Rnd(1, 3999)})));
        Put<u8>(f, at + 8, SmallByte(f));
        for (DWORD k = 0xb; k <= 0x12; ++k) {
            Put<u8>(f, at + k, static_cast<u8>(Choose(f, {2, 2, 0, 1, 3, f.Rnd(0, 255)})));
        }
    }
    f.Commit(kStorage, 200 * kStorageSize);
    // At times every record's building a granary that counts, with more than 100 in all: the list of granaries then
    // fills up to its last place.
    if (f.Rnd(0, 3) == 0) {
        for (DWORD r = 1; r < 200; ++r) {
            const DWORD at = kStorage + r * kStorageSize;
            Put<u8>(f, at + 8, 1);
            const int b = f.Rnd(1, kBuildingsAll - 1);
            Put<s16>(f, at + 4, static_cast<s16>(b));
            Put<u8>(f, Building(b, 0), 1);
            Put<u16>(f, Building(b, 0x10), 0x39);
            Put<u8>(f, Building(b, 0x44), 1);
            Put<s16>(f, Building(b, 0x20), 1);
            for (DWORD k = 1; k <= 8; ++k) {
                Put<s16>(f, Building(b, 0x56 + k * 2), static_cast<s16>(f.Rnd(20, 400)));
            }
            f.Commit(Building(b, 0), kBuildingSize);
        }
        f.Commit(kStorage, 200 * kStorageSize);
    }
    Put<s32>(f, kStorageCount, Choose(f, {f.Rnd(1, 40), f.Rnd(1, 199), 199, 199, 1, 0, -1}));
    f.Commit(kStorageCount, 4);
}

// The larger layout: 200 .. 255 storage records looked at, more than the table has. The original walks on into the
// building table's old place (record 200 begins where the buildings began), where every record is in use and names the
// same building, below 0, which is no granary (the word there is 0xcdcd, building -12851: its record lies in the zeroed
// memory the comparison keeps between the image and the moved tables). Record 200 looked for in the building table's
// new place would be building 0, whose word +4 names a granary with 100 of each kind here. That one is building 4000,
// past the original's table and not one of the numbers the renumbering moves (1 .. 3999 and as many from the shift up);
// its address is counted from the table's new start.
void GranariesPastTheTable(Feed &f)
{
    static_assert(kStorage + 200 * kStorageSize == kBuildingAt);
    Put<s16>(f, Building(0, 4), static_cast<s16>(kBuildingsAll));
    f.Commit(Building(0, 4), 2);
    const DWORD granary = Feed::Place(kBuildingAt) + static_cast<DWORD>(kBuildingsAll) * kBuildingSize;
    std::memset(f.At<u8>(granary), 0, kBuildingSize);
    Put<u8>(f, granary, 1);
    Put<u16>(f, granary + 0x10, 0x39);
    Put<s16>(f, granary + 0x20, 1);
    Put<u8>(f, granary + 0x44, 1);
    for (DWORD k = 1; k <= 8; ++k) {
        Put<s16>(f, granary + 0x56 + k * 2, 100);
    }
    f.Commit(granary, kBuildingSize);
    Put<s32>(f, kStorageCount, f.Rnd(200, 255));
    f.Commit(kStorageCount, 4);
}

// The 22 foreign cities (0x23c bytes from 0x8fbac0).
constexpr DWORD kCities = 0x8fbac0, kCitySize = 0x23c;
void RandomCities(Feed &f)
{
    for (DWORD c = 0; c < 22; ++c) {
        const DWORD at = kCities + c * kCitySize;
        Put<u8>(f, at, SmallByte(f));
        for (DWORD a = 0x85; a < 0x9b; ++a) {
            Put<u8>(f, at + a, static_cast<u8>(f.Rnd(0, 255)));
        }
        Put<s32>(f, at + 0x164, Choose(f, {0, 50, 49, 51, 100, 101, -1, f.Rnd(0, 100), BySize(f)}));
        Put<s32>(f, at + 0x1e8, f.Rnd(0, 1) ? f.Rnd(-500, 5000) : BySize(f));
        Put<s32>(f, at + 0x1f0, f.Rnd(0, 1) ? f.Rnd(-500, 5000) : BySize(f));
    }
    f.Commit(kCities, 22 * kCitySize);
}

// The queue: its count (at 2,000 and around it, or fewer) and its 2,000 records of 16 bytes.
constexpr DWORD kQueue = 0x7796d0, kQueueFull = 2000;
void QueueRecord(Feed &f, DWORD at)
{
    Put<s32>(f, at, Choose(f, {0, 1, f.Rnd(0, 30), BySize(f)}));
    Put<u8>(f, at + 4, static_cast<u8>(Choose(f, {0, 1, f.Rnd(0, 11), f.Rnd(0, 255)})));
    for (DWORD k = 5; k < 0xd; ++k) {
        Put<u8>(f, at + k, static_cast<u8>(f.Rnd(0, 255)));
    }
    Put<u8>(f, at + 0xd, static_cast<u8>(Choose(f, {0, 1, 2, 3, f.Rnd(0, 255)})));
    Put<u8>(f, at + 0xe, static_cast<u8>(f.Rnd(0, 255)));
    Put<u8>(f, at + 0xf, static_cast<u8>(f.Rnd(0, 255)));
}
void RandomQueue(Feed &f)
{
    for (DWORD r = 0; r < kQueueFull; ++r) {
        QueueRecord(f, kQueue + 4 + r * 16);
    }
    // At times one record (often the last) ranks below all the others: it is the one dropped.
    if (f.Rnd(0, 2) == 0) {
        for (DWORD r = 0; r < kQueueFull; ++r) {
            Put<u8>(f, kQueue + 4 + r * 16 + 0xd, static_cast<u8>(f.Rnd(0, 3)));
        }
        const DWORD low = static_cast<DWORD>(Choose(f, {1999, 1999, 1998, 0, f.Rnd(0, 1999)}));
        Put<u8>(f, kQueue + 4 + low * 16 + 0xd, 0xf0);
    }
    Put<s32>(f, kQueue, Choose(f, {2000, 2000, 2000, 1999, 0, 1, f.Rnd(0, 2000)}));
    f.Commit(kQueue, 4 + kQueueFull * 16);
}

// The routes (232 of 0x144 from 0x9034f8): the two cities, the state and the open flag.
constexpr DWORD kRoutes = 0x9034f8, kRouteSize = 0x144;
void RandomRoutes(Feed &f)
{
    for (DWORD r = 0; r < 232; ++r) {
        const DWORD at = kRoutes + r * kRouteSize;
        Put<s16>(f, at + 0x13c, static_cast<s16>(Choose(f, {0, 1, 2, 3, f.Rnd(0, 10), f.Rnd(-32768, 32767)})));
        Put<s16>(f, at + 0x13e, static_cast<s16>(Choose(f, {0, 1, 2, 3, f.Rnd(0, 10), f.Rnd(-32768, 32767)})));
        Put<u8>(f, at + 0x141, static_cast<u8>(Choose(f, {0, 1, 2, 2, 3, f.Rnd(0, 255)})));
        Put<u8>(f, at + 0x142, SmallByte(f));
    }
    f.Commit(kRoutes, 232 * kRouteSize);
}

// The events (150 of 0x7c from 0x9173f4, the count at 0x9173f0): the number word and the kind byte.
constexpr DWORD kEvents = 0x9173f0, kEventSize = 0x7c;
DWORD Event(int i)
{
    return kEvents + 4 + static_cast<DWORD>(i) * kEventSize;
}
// An event's number of -2 or below is only given to the invasions' finder, which starts from 0 then; the other
// would look before the table (the game never stores one).
void RandomEvents(Feed &f, bool negative)
{
    for (int i = 0; i < 150; ++i) {
        Put<s16>(f, Event(i), static_cast<s16>(Choose(f, {i, i, -1, f.Rnd(-1, 149), negative ? f.Rnd(-32768, -2) : i})));
        Put<u8>(f, Event(i) + 2, static_cast<u8>(Choose(f, {0, 1, 3, 5, 2, 4, f.Rnd(0, 255)})));
    }
    f.Commit(Event(0), 150 * kEventSize);
    Put<s32>(f, kEvents, Choose(f, {150, 0, 1, f.Rnd(1, 150), f.Rnd(100, 150), 140, 141}));
    f.Commit(kEvents, 4);
}

// The companies (100 of 0x9c from 0xdb7b40) and the figures (2000 of 0x184 from 0xdbd788).
constexpr DWORD kArmies = 0xdb7b40, kArmySize = 0x9c;
constexpr DWORD kFigures = 0xdbd788, kFigureSize = 0x184;
void RandomArmies(Feed &f)
{
    for (DWORD n = 0; n < 100; ++n) {
        const DWORD at = kArmies + n * kArmySize;
        Put<u8>(f, at, static_cast<u8>(Choose(f, {1, 1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<s16>(f, at + 4, static_cast<s16>(Choose(f, {11, 12, 13, 10, 14, f.Rnd(0, 40), f.Rnd(-32768, 32767)})));
        const int filled = f.Rnd(0, 8);
        for (DWORD p = 0; p < 8; ++p) {
            Put<s16>(f, at + 8 + p * 2, static_cast<s16>(static_cast<int>(p) < filled ? f.Rnd(1, 1999) : Choose(f, {0, 0, f.Rnd(1, 1999)})));
        }
        Put<u8>(f, at + 0x28, SmallByte(f));
        Put<u8>(f, at + 0x29, SmallByte(f));
        Put<s16>(f, at + 0x2a, static_cast<s16>(Choose(f, {f.Rnd(1, 17), f.Rnd(1, 17), 0, 18, f.Rnd(-32768, 32767)})));
        Put<s16>(f, at + 0x2e, static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(0, 228) : f.Rnd(-32768, 32767)));
        Put<s16>(f, at + 0x30, static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(0, 228) : f.Rnd(-32768, 32767)));
        Put<u8>(f, at + 0x42, SmallByte(f));
        Put<s16>(f, at + 0x5c, static_cast<s16>(Choose(f, {0, 0, 1, f.Rnd(-32768, 32767)})));
        Put<s16>(f, at + 0x5e, static_cast<s16>(Choose(f, {0, 0, 1, -1, f.Rnd(-32768, 32767)})));
        Put<u8>(f, at + 0x69, static_cast<u8>(Choose(f, {0, 0, 0, 1, f.Rnd(0, 255)})));
        Put<u8>(f, at + 0x6b, static_cast<u8>(f.Rnd(0, 255)));
        // The last position: the same as now, one step off, or anywhere.
        const s16 x = Get<s16>(f, at + 0x2e), y = Get<s16>(f, at + 0x30);
        Put<s16>(f, at + 0x6c, static_cast<s16>(Choose(f, {x, x, x - 1, x + 1, x - 3, x + 3, f.Rnd(-32768, 32767)})));
        Put<s16>(f, at + 0x6e, static_cast<s16>(Choose(f, {y, y, y - 1, y + 1, y - 3, y + 3, f.Rnd(-32768, 32767)})));
        Put<u8>(f, at + 0x70, static_cast<u8>(Choose(f, {0, 0, 0, 1, 2, f.Rnd(0, 255)})));
        Put<s16>(f, at + 0x82, static_cast<s16>(Choose(f, {0, 1, -1, f.Rnd(-32768, 32767)})));
        Put<u8>(f, at + 0x90, SmallByte(f));
        // At times all eight places filled with figures that are not alive.
        if (f.Rnd(0, 5) == 0) {
            for (DWORD p = 0; p < 8; ++p) {
                const DWORD fig = static_cast<DWORD>(f.Rnd(1, 1999));
                Put<s16>(f, at + 8 + p * 2, static_cast<s16>(fig));
                Put<u8>(f, kFigures + fig * kFigureSize + 0xe, static_cast<u8>(Choose(f, {0, 2})));
                f.Commit(kFigures + fig * kFigureSize + 0xe, 1);
            }
        }
    }
    f.Commit(kArmies, 100 * kArmySize);
}
void RandomFigures(Feed &f)
{
    for (DWORD n = 0; n < 2000; ++n) {
        const DWORD at = kFigures + n * kFigureSize;
        Put<u8>(f, at + 0xa, static_cast<u8>(Choose(f, {11, 12, 13, 10, 14, 0x1e, 0x4c, 0x31, 0x32, f.Rnd(0, 255)})));
        Put<u8>(f, at + 0xe, static_cast<u8>(Choose(f, {1, 1, 1, 0, 2, f.Rnd(0, 255)})));
        Put<u8>(f, at + 0x11, static_cast<u8>(f.Rnd(0, 255)));
        Put<s16>(f, at + 0x14, static_cast<s16>(f.Rnd(0, 228)));
        Put<s16>(f, at + 0x16, static_cast<s16>(f.Rnd(0, 228)));
        Put<u8>(f, at + 0x38, static_cast<u8>(Choose(f, {6, 6, 5, 7, f.Rnd(0, 255)})));
        Put<u32>(f, at + 0x98, static_cast<u32>(Choose(f, {0, 1, 2, f.Rnd(3, 100), BySize(f)})));
        Put<s32>(f, at + 0x138, Choose(f, {0, f.Rnd(1, 20), f.Rnd(0, 1999), BySize(f)}));
    }
    f.Commit(kFigures, 2000 * kFigureSize);
}

// The figures' scratch table and the two dwords before it.
void RandomScratch(Feed &f)
{
    for (DWORD a = 0xef8218; a < 0xef860c; a += 4) {
        Put<s32>(f, a, f.Rnd(0, 1) ? 0 : BySize(f));
    }
    f.Commit(0xef8218, 0xef860c - 0xef8218);
}

// The neighbour flags and the view.
constexpr DWORD kNeighbours = 0xda2470, kView = 0xda2f88;
void RandomNeighbours(Feed &f)
{
    for (DWORD k = 0; k < 8; ++k) {
        Put<s32>(f, kNeighbours + k * 4, Choose(f, {0, 0, 1, 1, 2, -1, BySize(f)}));
    }
    f.Commit(kNeighbours, 32);
}
void RandomView(Feed &f)
{
    Put<s32>(f, kView, Choose(f, {0, 2, 4, 6, 0, 2, 4, 6, 1, 7, -1}));
    f.Commit(kView, 4);
}

// The context tables as the call sites give them: the table, its count, how the variant is given (-1, a byte of the
// map, or 0) and the direction.
enum Variant { kMinusOne, kAnyByte, kZero };
struct ContextCall {
    DWORD table;
    int count;
    Variant variant;
    int backwards;
};
constexpr ContextCall kContextCalls[] = {
    {0x5e92b8, 0x2f, kMinusOne, 0}, {0x636d38, 0x1a, kMinusOne, 0}, {0x636d38, 0x1a, kAnyByte, 1},
    {0x636be0, 0x11, kMinusOne, 0}, {0x636be0, 0x11, kAnyByte, 0},  {0x635740, 0x18, kZero, 1},
    {0x634c00, 0x30, kAnyByte, 0},  {0x6375b0, 0x20, kAnyByte, 0},  {0x637830, 0x30, kAnyByte, 0},
    {0x636820, 0x30, kMinusOne, 0}, {0x6371f0, 0x30, kMinusOne, 0}, {0x637098, 0x11, kMinusOne, 0},
    {0x634fc0, 0x30, kAnyByte, 0},
};
// The masks the game computes when it starts (0x4a6bf0: condition 1 at neighbour k sets bit k, 0 sets bit k + 8, 2
// none) and the current variants: for every record a call site's count reaches.
void ContextTables(Feed &f)
{
    for (const ContextCall &c : kContextCalls) {
        for (int r = 0; r < c.count; ++r) {
            const DWORD at = c.table + static_cast<DWORD>(r) * 0x14;
            u32 mask = 0;
            for (DWORD k = 0; k < 8; ++k) {
                const u8 cond = Get<u8>(f, at + k);
                mask |= cond == 1 ? 1u << k : cond == 0 ? 1u << (k + 8) : 0u;
            }
            Put<u32>(f, at + 0x10, mask);
            const u8 variants = Get<u8>(f, at + 0xd);
            Put<u8>(f, at + 0xe, static_cast<u8>(Choose(f, {0, variants, variants - 1, f.Rnd(0, variants)})));
        }
        f.Commit(c.table, static_cast<DWORD>(c.count) * 0x14);
    }
}
void ContextArguments(Feed &f, Input &in)
{
    const ContextCall &c = kContextCalls[f.Rnd(0, static_cast<int>(sizeof kContextCalls / sizeof kContextCalls[0]) - 1)];
    in.args[0] = static_cast<s32>(c.table);
    in.args[1] = c.count;
    // A byte of the map: every power-of-two band of 0 .. 255 about as often.
    in.args[2] = c.variant == kMinusOne ? -1
                 : c.variant == kZero   ? 0
                                        : Choose(f, {0, 1, f.Rnd(2, 3), f.Rnd(4, 7), f.Rnd(8, 15), f.Rnd(16, 31),
                                                     f.Rnd(32, 63), f.Rnd(64, 127), f.Rnd(128, 255), 5, 6, 255});
    in.args[3] = c.backwards;
    // Now and then no variant (-1), or the other direction with no variant, on the same table and count: no call site
    // gives these. The direction decides which record is picked, and a record picked only the other way can have 0
    // variants, which a variant of 0 or more divides by (0x4a69d0, 0x4a6a3b); with -1 there is no division.
    if (f.Rnd(0, 5) == 0) {
        in.args[3] = 1 - c.backwards;
        in.args[2] = -1;
    }
    if (f.Rnd(0, 5) == 0) {
        in.args[2] = -1;
    }
}

void RandomMessages(Feed &f)
{
    for (DWORD k = 0; k < 20; ++k) {
        Put<s32>(f, 0xfd3724 + k * 4, Choose(f, {0, 0, 1, 2, -1, f.Rnd(3, 50), BySize(f)}));
    }
    f.Commit(0xfd3724, 80);
}

// The arguments of a function, on the state as it is.
void Arguments(Feed &f, PointerInput which, Input &in)
{
    switch (which) {
    case kPointerCoverage:
        in.args[0] = 0x91ea74;
        in.args[1] = 0x91ea78;
        in.args[2] = 0x91ea7c;
        in.args[3] = 0x91ea70;
        break;
    case kPointerCoverageB:
        in.args[0] = 0x91ea90;
        in.args[1] = 0x91ea98;
        in.args[2] = 0x91ea94;
        in.args[3] = 0x91ea8c;
        break;
    case kPointerUnlink:
    case kPointerUnlinkTarget:
        in.args[0] = Choose(f, {f.Rnd(0, 20), f.Rnd(0, 1999), f.Rnd(1, 1999), f.Rnd(1990, 1999), 1999});
        break;
    case kPointerCity:
        in.self = f.Object(f.Rnd(0, f.Objects() - 1));
        in.args[0] = Choose(f, {0, 1, -1, 5, -5, 100, -100, f.Rnd(2, 3), f.Rnd(4, 15), f.Rnd(-120, 120), BySize(f)});
        break;
    case kPointerQueue:
        in.self = f.Object(0);
        f.Buffers(in);
        break;
    case kPointerRoutes:
        in.self = f.Object(0);
        in.args[0] = Choose(f, {0, 1, 2, 3, f.Rnd(0, 10), f.Rnd(4, 15), f.Rnd(16, 31), BySize(f)});
        in.args[1] = Choose(f, {0, 1, 2, 3, f.Rnd(0, 10), BySize(f)});
        break;
    case kPointerEvents:
    case kPointerInvasion:
        in.self = f.Object(0);
        in.args[0] = f.Rnd(0, 3) == 0 ? 0 : static_cast<s32>(Event(f.Rnd(0, 149)));
        if (which == kPointerInvasion) {
            in.args[1] = Choose(f, {0, 1, 1, 0x100, f.Rnd(0, 255), BySize(f)});
        }
        break;
    case kPointerTerrain: ContextArguments(f, in); break;
    default: break;
    }
}

// How the state is made again (some states are large: not before every call).
void RandomState(Feed &f, PointerInput which, int i)
{
    switch (which) {
    case kPointerHouses:
    case kPointerCoverage:
    case kPointerCoverageB:
    case kPointerUnlink:
        if (i % 8 == 0) {
            RandomBuildings(f);
            RandomCityCounts(f);
        }
        else if (i % 2 == 0) {
            HighestBuilding(f);
        }
        break;
    case kPointerGranaries:
        if (i % 8 == 0) {
            RandomBuildings(f);
        }
        if (i % 2 == 0) {
            RandomStorage(f);
        }
        break;
    case kPointerCitiesYear:
    case kPointerCity: RandomCities(f); break;
    case kPointerYearBlock: RandomCityCounts(f); break;
    case kPointerQueue:
        if (i % 4 == 0) {
            RandomQueue(f);
        }
        break;
    case kPointerRoutes:
        if (i % 4 == 0) {
            RandomRoutes(f);
        }
        break;
    case kPointerEvents:
    case kPointerInvasion:
        if (i % 4 == 0) {
            RandomEvents(f, which == kPointerInvasion);
        }
        break;
    case kPointerArmies:
        if (i % 8 == 0) {
            RandomFigures(f);
        }
        RandomArmies(f);
        break;
    case kPointerFigures:
    case kPointerUnlinkTarget:
        if (i % 4 == 0) {
            RandomFigures(f);
        }
        break;
    case kPointerScratch: RandomScratch(f); break;
    case kPointerTerrain:
        if (i % 32 == 0) {
            ContextTables(f);
        }
        RandomNeighbours(f);
        if (i % 4 == 0) {
            RandomView(f);
        }
        break;
    case kPointerNeighbours: RandomNeighbours(f); break;
    case kPointerMessages: RandomMessages(f); break;
    }
}

} // namespace

void QueueRecordFill(Feed &f, DWORD address, DWORD size)
{
    if (size >= 16) {
        QueueRecord(f, address);
    }
}

void PointerSynthetic(Feed &f, PointerInput which)
{
    // The context tables: more inputs, so that each band of the variant the game gives is compared often enough.
    const int count = which == kPointerTerrain ? 1200 : 300;
    for (int i = 0; i < count * f.Scale(); ++i) {
        RandomState(f, which, i);
        Input in;
        Arguments(f, which, in);
        if (!f.Compare(in)) {
            return;
        }
    }
    if (which == kPointerGranaries && Feed::Place(kBuildingAt) != kBuildingAt) {
        for (int i = 0; i < 60 * f.Scale(); ++i) {
            RandomState(f, which, i);
            GranariesPastTheTable(f);
            Input in;
            Arguments(f, which, in);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}

void PointerReal(Feed &f, PointerInput which)
{
    const bool many = which == kPointerUnlink || which == kPointerUnlinkTarget || which >= kPointerCity;
    for (int i = 0; i < (many ? 300 : 3) * f.Scale(); ++i) {
        Input in;
        Arguments(f, which, in);
        if (!f.Compare(in)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
