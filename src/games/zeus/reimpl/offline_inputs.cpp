// The inputs of the offline comparison for Zeus.exe 2.1.4.0 (offline_inputs.h).
//
// The domain of each registration (where its declared memory must hold; outside it the two sides are still
// compared, only the declared-memory check is not made):
//   the nine pure functions   every input: their code has no store but the pushes of the registers they keep, so they
//                             write nothing whatever they are given
//   building_update_highest_id  every state: it writes three fixed dwords
//   house_decay_tax_coverage  the highest building in use 0 .. 3999 (the tax byte of buildings 1 .. that number is
//                             written; above 3999 the original writes past the array)
//   desirability_add_rect     the map's start offset 229 and a rectangle from x, y >= -4 to x, y <= 231 (a building's
//                             tile 0 .. 225 with the callers' offsets -4 .. +6): every ring then lies in the declared
//                             bytes
//   the two route walks       a path 1 .. 999 (the numbers the game hands out)
//   storage_refuses_goods     every input: it writes nothing
//   the storage goods         a good 0 .. 35 (the ledgers' 36 entries) and, for putting in and taking out, records
//                             whose chains stay in buildings 0 .. 3999 with tile offsets on the map
//   the figures' walks        a map that fits the grid, with building numbers 0 .. 3999 on its tiles and as every
//                             part's main building; the market's own number 0 .. 3999; a mark's index a tile of the
//                             grid (0 .. 51983); the food total writes nothing
//   the agora vendor's helpers  sending the vendor off: a figure 0 .. 1999; letting a carrier go: the figure it lets
//                             go 0 .. 1999 (read from the state); the four others write nothing
//   the trade helpers         the storage record a storage building names 0 .. 199 (the building that buys, sells,
//                             is asked "can sell into", or the caravan's, or the ship's dock's storage building), the
//                             trader record a figure names 0 .. 99 and the good 0 .. 35 (the trader's record); the
//                             others write nothing or fixed dwords
//   the helpers of single kinds of figure  the burning ruins' list: every number it walks a building 0 .. 3999; the
//                             sentry: its home building 0 .. 3999; the action of kind 10: the current figure
//                             0 .. 1999; the others write nothing or fixed dwords
//   more helpers of single kinds of figure  the building a write goes to 0 .. 3999 (given, or the figure's +0x5e);
//                             the current figure, the herder's animal 0 .. 1999; the company of every figure of
//                             kind 0x43 or 0x44 on the tile 0 .. 99 (figure_stat writes its byte); the others
//                             write nothing
//   the event loop's helpers  a building 0 .. 3999 (taking from the pool also a good 1 .. 8 it checks; returning to
//                             it a good whose word lies inside the array), a figure 0 .. 1999, a kind 0 .. 366 (its
//                             counter's block); the others write fixed addresses or nothing
// Pointer-like arguments of the functions that write are kept near their arrays: a far one could write into this
// program's own memory (the reserved ranges catch only what is below it).
#include "games/zeus/reimpl/offline_inputs.h"

#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/trade_helpers.h"
#include "games/zeus/reimpl/warning_checks.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline {

namespace {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kMapStart = 229; // the map's start offset in every saved game of the corpus (226 x 226 tiles)

// a + b in 32 bits, wrapping as the game's own arithmetic does.
int Add(int a, int b)
{
    return static_cast<int>(static_cast<u32>(a) + static_cast<u32>(b));
}

int Wide(Feed &f)
{
    switch (f.Rnd(0, 9)) {
    case 0: return static_cast<int>(f.Bits());
    case 1: return f.Rnd(0, 1) ? 0x7fffffff : static_cast<int>(0x80000000u);
    case 2: return f.Rnd(-3, 3);
    case 3: return f.Rnd(0, 1) ? f.Rnd(0x7ffffff0, 0x7fffffff) : f.Rnd(-0x7fffffff - 1, -0x7ffffff0);
    case 4: return f.Rnd(-4000, 4000); // the size of what the game gives (a tile times 16 and more)
    default: return f.Rnd(-260, 260);
    }
}

// --- the three direction functions: arguments only

void Directions(Feed &f, int n)
{
    for (int i = 0; i < n; ++i) {
        Input in;
        for (int a = 0; a < 4; ++a) {
            in.args[a] = Wide(f);
        }
        switch (i % 7) {
        case 0: in.args[2] = Add(in.args[0], f.Rnd(-2, 2)); break; // x near or equal
        case 1: in.args[3] = Add(in.args[1], f.Rnd(-2, 2)); break; // y near or equal
        case 2:
            in.args[2] = Add(in.args[0], f.Rnd(-40, 40));
            in.args[3] = Add(in.args[1], f.Rnd(-40, 40));
            break;
        case 3: { // a point on or near a diagonal or the bands the missile functions tell apart
            const int d = f.Rnd(-300, 300);
            in.args[2] = Add(in.args[0], d);
            in.args[3] = Add(in.args[1], d * f.Rnd(-3, 3) / f.Rnd(1, 3) + f.Rnd(-1, 1));
            break;
        }
        case 5: {
            // The slope exactly at, one under and one over each value the two missile functions tell directions
            // apart by (they compare 100 * the larger distance / the smaller, signed by which is larger, with 200,
            // 400 and 500): the smaller distance a multiple of 100 makes the quotient exact.
            static const int kSlopes[] = {199, 200, 201, 399, 400, 401, 499, 500, 501};
            const int k = f.Rnd(1, 3), small = 100 * k, large = kSlopes[f.Rnd(0, 8)] * k;
            const bool wide = f.Rnd(0, 1) != 0;
            in.args[2] = Add(in.args[0], (f.Rnd(0, 1) ? 1 : -1) * (wide ? large : small));
            in.args[3] = Add(in.args[1], (f.Rnd(0, 1) ? 1 : -1) * (wide ? small : large));
            break;
        }
        case 6: { // as far in x as in y, near or far: 100 * the distance wraps around in 32 bits from about 2^24
            const int d = f.Rnd(0, 1) ? static_cast<int>(f.Bits()) : f.Rnd(-0x2000000, 0x2000000);
            in.args[2] = Add(in.args[0], d);
            in.args[3] = Add(in.args[1], f.Rnd(0, 1) ? d : static_cast<int>(0u - static_cast<u32>(d)));
            break;
        }
        default: break;
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}
// A value in a bucket picked at random: the 64 buckets that double in size (0; 1; 2 .. 3; ... 2^30 .. 2^31 - 1, and
// the same below 0) each as likely, and a value anywhere in it.
int Banded(Feed &f)
{
    const int b = f.Rnd(0, 63);
    if (b == 32) {
        return 0;
    }
    const int k = b > 32 ? b - 33 : 31 - b;
    const u32 low = 1u << k, room = k == 31 ? 0u : low - 1u;
    const u32 v = low + (room ? f.Bits() % (room + 1u) : 0u);
    return b > 32 ? static_cast<int>(v) : static_cast<int>(0u - v);
}

// Every argument in a bucket of its own picked at random (after the inputs above, which stay as they are): the
// arguments the game gives are checked against the compared ones bucket by bucket.
void DirectionsBanded(Feed &f, int n)
{
    for (int i = 0; i < n; ++i) {
        Input in;
        for (int a = 0; a < 4; ++a) {
            in.args[a] = Banded(f);
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}
void DirectionsSynthetic(Feed &f)
{
    Directions(f, 40000 * f.Scale());
    DirectionsBanded(f, 4000 * f.Scale());
}
void DirectionsReal(Feed &f)
{
    Directions(f, 1000 * f.Scale());
    DirectionsBanded(f, 100 * f.Scale());
}

// --- the building array

u8 *Building(Feed &f, int i)
{
    return f.At<u8>(kBuildings + static_cast<DWORD>(i) * kBuildingSize);
}
template <typename T> void Set(u8 *p, DWORD at, T v)
{
    std::memcpy(p + at, &v, sizeof(T));
}

int g_chainStart = 1, g_chainSteps = 0; // the chain of parts RandomBuildings made last

// Random records: states, types around the ones the queries tell apart, chains of parts and of storage spaces (some
// ending early, some as long as the original follows, some in a loop).
void RandomBuildings(Feed &f)
{
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        const int kind = f.Rnd(0, 9);
        b[kBuildingState] = static_cast<u8>(kind < 5 ? 1 : (kind < 8 ? 0 : f.Rnd(0, 255)));
        b[kBuildingTaxCoverage] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 60) : (f.Rnd(0, 1) ? 0 : 1));
        static const s16 kTypes[] = {0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x53, 0x54, 0x5b, 0x62, 0x63, 0};
        const s16 type = f.Rnd(0, 3) ? kTypes[f.Rnd(0, 13)]
                                     : static_cast<s16>(f.Rnd(0, 20) ? f.Rnd(0, 0x80) : f.Rnd(-32768, 32767));
        Set<s16>(b, kBuildingType, type);
        Set<u16>(b, kBuildingResource, static_cast<u16>(f.Rnd(0, 3) ? f.Rnd(0, 6) : (f.Rnd(0, 9) ? f.Rnd(0, 20)
                                                                                                  : f.Rnd(0, 65535))));
        Set<s16>(b, kBuildingPrevPart,
                 static_cast<s16>(f.Rnd(0, 2) ? 0 : (f.Rnd(0, 40) ? f.Rnd(-2, 3999) : f.Rnd(-32768, 32767))));
        Set<s16>(b, kBuildingNextPart,
                 static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(1, 3999) : (f.Rnd(0, 3) ? f.Rnd(-3, 0) : f.Rnd(-32768, 32767))));
        Set<s16>(b, kBuildingLoads, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(-2, 40) : f.Rnd(-32768, 32767)));
    }
    // A loop of parts (the 500-step limit), a chain of parts that ends after 498 .. 501 steps (the limit's
    // boundary), and a long chain of storage spaces holding one good.
    const int a = f.Rnd(1, 3990), b = a + 1;
    Set<s16>(Building(f, a), kBuildingPrevPart, static_cast<s16>(b));
    Set<s16>(Building(f, b), kBuildingPrevPart, static_cast<s16>(a));
    g_chainSteps = f.Rnd(498, 501);
    g_chainStart = f.Rnd(1, 3990 - g_chainSteps);
    for (int k = 0; k < g_chainSteps; ++k) {
        Set<s16>(Building(f, g_chainStart + k), kBuildingPrevPart, static_cast<s16>(g_chainStart + k + 1));
    }
    Set<s16>(Building(f, g_chainStart + g_chainSteps), kBuildingPrevPart, static_cast<s16>(f.Rnd(-3, 0)));
    const int s = f.Rnd(1, 3980);
    for (int k = 0; k < 16; ++k) {
        Set<s16>(Building(f, s + k), kBuildingNextPart, static_cast<s16>(s + k + 1));
        Set<u16>(Building(f, s + k + 1), kBuildingResource, static_cast<u16>(k % 3 ? 4 : 0));
    }
    u8 *st = f.At<u8>(kStorages);
    for (int i = 0; i < static_cast<int>(kStorageCount); ++i) {
        st[i * kStorageSize + kStorageInUse] = static_cast<u8>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 255));
    }
    // Mostly a number the game can have; one in eight around the ends (past 3999 the original writes past the array,
    // outside the domain).
    *f.At<s32>(kBuildingHighestIdInUse) =
        f.Rnd(0, 7) ? f.Rnd(0, 3999) : (f.Rnd(0, 1) ? f.Rnd(-5, 2) : f.Rnd(3990, 4100));
    *f.At<s32>(kBuildingHighestIdEver) = f.Rnd(0, 4100);
    *f.At<s32>(kStorageHighestIdInUse) = f.Rnd(0, 250);
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kStorages, kStorageCount * kStorageSize);
    f.Commit(kStorageHighestIdInUse, 12);
}

// The exe's image (base 0x400000, SizeOfImage 0x1211000).
constexpr u32 kImageLow = 0x400000, kImageEnd = 0x1611000;

// A building number far out of range whose record address (number * 0x118 + the array, in 32 bits) wraps around to
// somewhere in the image: the original's lack of a range check is exercised, and what is read is the same in every
// run. (A number whose record lies outside the image would read this program's own memory or the system's, which is
// not the same from one run to the next.) 0x118 = 8 * 35: the record address is reached by number * 35 = offset / 8
// modulo 2^29, any multiple of 2^29 added.
int FarBuilding(Feed &f)
{
    u32 inverse = 35; // of 35 modulo 2^32 (Newton's iteration)
    for (int i = 0; i < 5; ++i) {
        inverse *= 2u - 35u * inverse;
    }
    const u32 target = (kImageLow + f.Bits() % (kImageEnd - kImageLow - 0x200)) & ~7u;
    const u32 offset = target - kBuildings; // a multiple of 8: so is the array's address
    return static_cast<int>((offset / 8u) * inverse + (f.Bits() << 29));
}

int BuildingNumber(Feed &f, bool snapshot)
{
    if (f.Rnd(0, 200) || snapshot) {
        return f.Rnd(0, 3999);
    }
    if (f.Far() && f.Rnd(0, 1)) {
        // Any number: its record may lie anywhere, also outside the image (memory that is not the same from one run
        // to the next; only in a run that need not repeat to the letter).
        return static_cast<int>(f.Bits());
    }
    return f.Rnd(0, 3) ? f.Rnd(-20, 4100) : FarBuilding(f);
}

// A query of the building array: kind 0 (building), 1 (building, good), 2 (type).
void Queries(Feed &f, int kind, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs; ++e) {
        if (!f.Snapshot()) {
            RandomBuildings(f);
        }
        for (int i = 0; i < perEpoch; ++i) {
            Input in;
            if (kind == 2) {
                in.args[0] = f.Rnd(0, 9) ? f.Rnd(0x30, 0x50) : Wide(f);
            }
            else {
                in.args[0] = BuildingNumber(f, f.Snapshot());
                if (!f.Snapshot() && f.Rnd(0, 49) == 0) {
                    in.args[0] = g_chainStart + f.Rnd(0, 2); // the long chain, from its start or one or two in
                }
                in.args[1] = f.Rnd(0, 20) ? f.Rnd(0, 6) : Wide(f);
            }
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
// The small numbers of each argument, which the inputs above seldom give (after them, which stay as they are; on a
// fresh set of records when the state is the generator's): the arguments the game gives are checked against the
// compared ones bucket by bucket, and the buckets of 0, 1, 2 .. 3 hold few numbers.
void SmallQueries(Feed &f, int kind, int n)
{
    if (!f.Snapshot()) {
        RandomBuildings(f);
    }
    for (int i = 0; i < n; ++i) {
        Input in;
        if (kind == 2) {
            in.args[0] = f.Rnd(0, 1) ? f.Rnd(0, 63) : f.Rnd(0, 255);
        }
        else {
            in.args[0] = f.Rnd(0, 1) ? f.Rnd(0, 15) : f.Rnd(0, 3999);
            in.args[1] = f.Rnd(0, 31);
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}
void BuildingSynthetic(Feed &f)
{
    Queries(f, 0, 8 * f.Scale(), 4000);
    SmallQueries(f, 0, 2000 * f.Scale());
}
void BuildingReal(Feed &f)
{
    Queries(f, 0, 1, 1500 * f.Scale());
    SmallQueries(f, 0, 100 * f.Scale());
}
void StorageSynthetic(Feed &f)
{
    Queries(f, 1, 8 * f.Scale(), 4000);
    SmallQueries(f, 1, 2000 * f.Scale());
}
void StorageReal(Feed &f)
{
    Queries(f, 1, 1, 1500 * f.Scale());
    SmallQueries(f, 1, 100 * f.Scale());
}
void TypeSynthetic(Feed &f)
{
    Queries(f, 2, 1, 20000 * f.Scale());
    SmallQueries(f, 2, 2000 * f.Scale());
}
void TypeReal(Feed &f)
{
    Queries(f, 2, 1, 500 * f.Scale());
    SmallQueries(f, 2, 100 * f.Scale());
}

// --- the two daily steps (no arguments)

void Daily(Feed &f, int n, bool decay)
{
    for (int i = 0; i < n; ++i) {
        if (!f.Snapshot()) {
            RandomBuildings(f);
        }
        Input in;
        const s32 highest = *f.At<s32>(kBuildingHighestIdInUse);
        in.inDomain = !decay || (highest >= 0 && highest <= 3999);
        if (!f.Compare(in)) {
            return;
        }
    }
}
void HighestSynthetic(Feed &f)
{
    Daily(f, 200 * f.Scale(), false);
}
void HighestReal(Feed &f)
{
    Daily(f, 3, false);
}
void DecaySynthetic(Feed &f)
{
    Daily(f, 200 * f.Scale(), true);
}
void DecayReal(Feed &f)
{
    Daily(f, 3, true);
}

// --- the desirability rectangle

void Rectangles(Feed &f, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs; ++e) {
        if (!f.Snapshot()) {
            u8 *g = f.At<u8>(kDesirabilityGrid);
            for (int i = 0; i < 228 * 228; ++i) {
                g[i] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 20) : f.Rnd(0, 255));
            }
            f.Commit(kDesirabilityGrid, 228 * 228);
            *f.At<s32>(kMapStartOffset) = kMapStart;
            f.Commit(kMapStartOffset, 4);
        }
        const bool start229 = *f.At<s32>(kMapStartOffset) == static_cast<s32>(kMapStart);
        for (int i = 0; i < perEpoch; ++i) {
            Input in;
            const int x0 = f.Rnd(-8, 235), y0 = f.Rnd(-8, 235);
            const int x1 = x0 + f.Rnd(0, 6), y1 = y0 + f.Rnd(0, 6);
            in.args[0] = x0;
            in.args[1] = y0;
            in.args[2] = x1;
            in.args[3] = y1;
            in.args[4] = f.Rnd(0, 9) ? f.Rnd(-30, 30) : f.Rnd(-200, 200);
            in.args[5] = f.Rnd(-1, 4);
            in.args[6] = f.Rnd(-6, 6);
            in.args[7] = f.Rnd(0, 9) ? f.Rnd(-1, 7) : f.Rnd(-100, 100);
            in.inDomain = start229 && x0 >= -4 && y0 >= -4 && x1 <= 231 && y1 <= 231;
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
void RectSynthetic(Feed &f)
{
    Rectangles(f, 10 * f.Scale(), 2000);
}
void RectReal(Feed &f)
{
    Rectangles(f, 1, 1000 * f.Scale());
}

// --- the two route walks

constexpr int kRow = static_cast<int>(kGridRow);

s32 *Distances(Feed &f)
{
    return f.At<s32>(kRoutingDistanceGrid);
}

// One of four kinds of routing grids around a random start: steps from the start with some noise; the same with a
// plateau of equal distances (a walk that goes round until the 500-step limit); random values; and a tile with no
// neighbour. Terrain bit 16 and the random grid vary for the water walk's preferences.
int g_plateauX = 0, g_plateauY = 0;
void RandomRouting(Feed &f)
{
    s32 *d = Distances(f);
    const int sx = f.Rnd(2, 225), sy = f.Rnd(2, 225);
    const int kind = f.Rnd(0, 3);
    for (int i = 0; i < kRow * kRow; ++i) {
        const int x = i % kRow, y = i / kRow;
        const int c = std::abs(x - sx) > std::abs(y - sy) ? std::abs(x - sx) : std::abs(y - sy);
        const int r = f.Rnd(0, 15);
        if (kind == 2) {
            d[i] = r < 3 ? 0 : f.Rnd(-2, 40);
        }
        else {
            d[i] = r == 0 ? 0 : (r == 1 ? f.Rnd(-2, 600) : c + 1);
        }
    }
    g_plateauX = f.Rnd(20, 200);
    g_plateauY = f.Rnd(20, 200);
    if (kind == 1) {
        for (int y = g_plateauY - 6; y <= g_plateauY + 6; ++y) {
            for (int x = g_plateauX - 6; x <= g_plateauX + 6; ++x) {
                d[y * kRow + x] = 5;
            }
        }
    }
    if (kind == 3) { // an island: one tile, its eight neighbours 0
        for (int y = g_plateauY - 1; y <= g_plateauY + 1; ++y) {
            for (int x = g_plateauX - 1; x <= g_plateauX + 1; ++x) {
                d[y * kRow + x] = 0;
            }
        }
        d[g_plateauY * kRow + g_plateauX] = 7;
    }
    u32 *terrain = f.At<u32>(kTerrainGrid);
    u8 *rnd = f.At<u8>(kRandomGrid);
    for (int i = 0; i < kRow * kRow; ++i) {
        terrain[i] = f.Rnd(0, 2) ? 0 : (f.Rnd(0, 1) ? 0x10000u : f.Bits());
        rnd[i] = static_cast<u8>(f.Bits());
    }
    *f.At<u32>(kRandomValue) = f.Bits();
    *f.At<s32>(kMapStartOffset) = f.Rnd(0, 5) ? static_cast<s32>(kMapStart) : f.Rnd(0, 4);
    f.Commit(kRoutingDistanceGrid, kRow * kRow * 4);
    f.Commit(kTerrainGrid, kRow * kRow * 4);
    f.Commit(kRandomGrid, kRow * kRow);
    f.Commit(kRandomValue, 4);
    f.Commit(kMapStartOffset, 4);
}

int PathNumber(Feed &f)
{
    switch (f.Rnd(0, 29)) {
    case 0: return f.Rnd(-2000, 0);
    case 1: return f.Rnd(1000, 3000);
    default: return f.Rnd(1, 999);
    }
}

void Routes(Feed &f, bool water, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs; ++e) {
        if (!f.Snapshot()) {
            RandomRouting(f);
        }
        for (int i = 0; i < perEpoch; ++i) {
            Input in;
            int dx = f.Rnd(0, 227), dy = f.Rnd(0, 227);
            if (!f.Snapshot() && f.Rnd(0, 3) == 0) {
                // On or next to the plateau or the island: with the start offset 229 = 228 + 1, the tile (x, y)
                // of the grid is the coordinates (x - 1, y - 1).
                dx = g_plateauX - 1 + f.Rnd(-1, 1);
                dy = g_plateauY - 1 + f.Rnd(-1, 1);
            }
            const int path = PathNumber(f);
            const int sx = f.Rnd(0, 227), sy = f.Rnd(0, 227);
            if (water) {
                in.args[0] = path;
                in.args[1] = sx;
                in.args[2] = sy;
                in.args[3] = dx;
                in.args[4] = dy;
                in.args[5] = f.Rnd(0, 3) ? f.Rnd(0, 1) : f.Rnd(-1, 3);
            }
            else {
                in.args[0] = f.Rnd(0, 9) ? (f.Rnd(0, 1) ? 8 : 4) : f.Rnd(-1, 9);
                in.args[1] = path;
                in.args[2] = sx;
                in.args[3] = sy;
                in.args[4] = dx;
                in.args[5] = dy;
            }
            in.inDomain = path >= 1 && path <= 999;
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
void LandSynthetic(Feed &f)
{
    Routes(f, false, 24 * f.Scale(), 1000);
}
void LandReal(Feed &f)
{
    Routes(f, false, 1, 1000 * f.Scale());
}
void WaterSynthetic(Feed &f)
{
    Routes(f, true, 24 * f.Scale(), 1000);
}
void WaterReal(Feed &f)
{
    Routes(f, true, 1, 1000 * f.Scale());
}

// --- the storage buildings' goods

// storage_space_image (0x4898c0, still the original's, called by putting in and taking out) reads two tables through
// pointers the game sets to memory it allocates (outside the image, in every snapshot too): 0x15479bc (its entries at
// +0x4 .. +0x113) and 0x12e2cfc (+0x4 .. +0x3ff; image_id 0x40fd10 reads it through 0x12aebe8 + 0x34114 as well).
// Without them both sides fault there and the path that puts or takes a load is never compared. Each generator points
// them at two small tables of its own in the scratch memory (watched and compared as the image is), the same in both
// sides; on a snapshot this is the only change to the game's state, and the tables' contents only decide which image
// number is written into the tile image cache.
constexpr DWORD kImageTablePointer = 0x15479bc, kImageTablePointer2 = 0x12e2cfc;
constexpr DWORD kImageTableSize = 0x120, kImageTableSize2 = 0x400;

void ImageTables(Feed &f)
{
    const DWORD a = f.Scratch(kImageTableSize), b = f.Scratch(kImageTableSize2);
    if (!a || !b) {
        f.Note("storage: no scratch memory for the image tables (the image paths fault in both sides)");
        return;
    }
    for (DWORD i = 0; i < kImageTableSize; i += 4) {
        *f.At<u32>(a + i) = 0x01000000u + i * 0x10u;
    }
    for (DWORD i = 0; i < kImageTableSize2; i += 4) {
        *f.At<u32>(b + i) = 0x02000000u + i * 0x10u;
    }
    f.Commit(a, kImageTableSize);
    f.Commit(b, kImageTableSize2);
    *f.At<u32>(kImageTablePointer) = a;
    *f.At<u32>(kImageTablePointer2) = b;
    f.Commit(kImageTablePointer, 4);
    f.Commit(kImageTablePointer2, 4);
}

struct Storage {
    int main;                 // the storage building (types 0x3a, 0x3d, 0x3e; or another, or a part of type 0x3c)
    std::vector<int> spaces;  // its chain of spaces
    int part;                 // a building whose +0x38 is the main one (its main building), or 0
};
std::vector<Storage> g_storages;
bool g_storagesWild = false; // the last RandomStorages gave values outside the domain

int Pick(Feed &f, std::initializer_list<int> v)
{
    return *(v.begin() + f.Rnd(0, static_cast<int>(v.size()) - 1));
}

// Random records for the storage functions: every building's fields they read, then about 200 storage buildings
// with chains of 8 or 15 spaces (some shorter, some ending in a number of 0 or less, some looping), the spaces' goods
// and loads around 0, 399, 400, 401, the storage records' states and limits, the ledgers. In the domain (wild false)
// every building number is 0 .. 3999, every tile offset 0 .. 51983 and the goods 0 .. 35; wild gives numbers up to
// 4100, goods up to 40 and tile offsets a little off the map (still inside the image).
void RandomStorages(Feed &f, bool wild)
{
    g_storagesWild = wild;
    const int top = wild ? 4100 : 3999;
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        Set<s16>(b, kBuildingType, static_cast<s16>(f.Rnd(0, 3) ? 0 : Pick(f, {0x10, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f})));
        Set<u16>(b, kBuildingResource, static_cast<u16>(f.Rnd(0, 3) ? 0 : f.Rnd(0, wild ? 40 : 35)));
        Set<s16>(b, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 9) ? 0 : f.Rnd(0, 3999)));
        Set<s16>(b, kBuildingNextPart, static_cast<s16>(f.Rnd(0, 5) ? 0 : f.Rnd(wild ? -3 : 0, top)));
        Set<s16>(b, kBuildingLoads, static_cast<s16>(f.Rnd(0, 3) ? 0 : f.Rnd(-2, 420)));
        Set<s16>(b, kBuildingWord40, static_cast<s16>(f.Rnd(0, 5) ? f.Rnd(1, 9) : f.Rnd(-2, 0)));
        Set<u16>(b, kBuildingWord4a, static_cast<u16>(f.Rnd(0, 15) ? 0 : f.Rnd(1, 3)));
        b[kBuildingStorageRecord] = static_cast<u8>(f.Rnd(0, 199));
        Set<s32>(b, kBuildingMapOffset, wild && f.Rnd(0, 20) == 0 ? f.Rnd(-5000, 60000) : f.Rnd(0, 51983));
    }
    g_storages.clear();
    for (int k = 0; k < 200; ++k) {
        Storage s{};
        s.main = f.Rnd(1, 3999);
        u8 *m = Building(f, s.main);
        const s16 type = static_cast<s16>(f.Rnd(0, 7) ? Pick(f, {0x3a, 0x3d, 0x3e}) : Pick(f, {0x3b, 0x3c, 0x3f, 0x10}));
        Set<s16>(m, kBuildingType, type);
        Set<s16>(m, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 4) ? 0 : f.Rnd(0, 3999)));
        Set<u16>(m, kBuildingWord4a, static_cast<u16>(f.Rnd(0, 9) ? 0 : 1));
        int storage = s.main;
        if (type == 0x3c) { // a part whose +0x3a is the storage building
            storage = f.Rnd(1, 3999);
            Set<s16>(m, kBuildingNextPart, static_cast<s16>(storage));
            Set<s16>(Building(f, storage), kBuildingType, static_cast<s16>(Pick(f, {0x3a, 0x3d, 0x3e})));
        }
        const s32 st = static_cast<s16>(Building(f, storage)[kBuildingType] | Building(f, storage)[kBuildingType + 1] << 8);
        const int n = (st > 0x3c && st <= 0x3e ? 15 : 8) + (f.Rnd(0, 5) ? 0 : f.Rnd(-6, 2));
        int prev = storage;
        for (int j = 0; j < n; ++j) {
            const int sp = f.Rnd(1, top);
            s.spaces.push_back(sp);
            Set<s16>(Building(f, prev), kBuildingNextPart, static_cast<s16>(sp));
            prev = sp;
            u8 *c = Building(f, sp);
            Set<s16>(c, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 4) ? storage : 0));
            Set<u16>(c, kBuildingResource, static_cast<u16>(f.Rnd(0, 2) ? (f.Rnd(0, 1) ? f.Rnd(1, 6) : 0) : f.Rnd(0, 40)));
            Set<s16>(c, kBuildingLoads,
                     static_cast<s16>(Pick(f, {0, 1, f.Rnd(2, 398), 399, 400, 401, f.Rnd(-2, 30), f.Rnd(200, 420)})));
            if (f.Rnd(0, 20) == 0) {
                Set<s16>(c, kBuildingType, static_cast<s16>(Pick(f, {0x3c, 0x3f, 0x3a})));
            }
        }
        Set<s16>(Building(f, prev), kBuildingNextPart,
                 static_cast<s16>(Pick(f, {0, 0, wild ? -1 : 0, wild ? -3 : 0, f.Rnd(1, top)})));
        if (f.Rnd(0, 3) == 0) { // a building whose main building is this one
            s.part = f.Rnd(1, 3999);
            if (s.part != s.main && s.part != storage) {
                Set<s16>(Building(f, s.part), kBuildingPrevPart, static_cast<s16>(s.main));
            }
            else {
                s.part = 0;
            }
        }
        g_storages.push_back(s);
    }
    u8 *st = f.At<u8>(kStorages);
    for (DWORD i = 0; i < kStorageCount * kStorageSize; ++i) {
        st[i] = 0;
    }
    for (int r = 0; r < static_cast<int>(kStorageCount); ++r) {
        u8 *rec = st + r * kStorageSize;
        for (int g = 0; g <= 40; ++g) {
            rec[kStorageGoodState + g] = static_cast<u8>(f.Rnd(0, 3) ? Pick(f, {0, 2}) : Pick(f, {1, 3, 2}));
            rec[kStorageGoodStateWide + g] = static_cast<u8>(f.Rnd(0, 3) ? Pick(f, {5, 7}) : Pick(f, {6, 9, 0}));
            Set<s16>(rec, kStorageGoodLimit + 2 * g,
                     static_cast<s16>(Pick(f, {f.Rnd(0, 3200), 3200, 6000, f.Rnd(0, 50), f.Rnd(-5, 5), 32767})));
        }
    }
    for (DWORD a = kCityStockOther - 0x40; a < kCityStockGranary + 0x90 + 0x40; a += 4) {
        *f.At<s32>(a) = f.Rnd(-10, 3000);
    }
    f.Commit(kBuildings, (static_cast<DWORD>(top) + 1) * kBuildingSize); // wild: past the array's end (still the image)
    f.Commit(kStorages, kStorageCount * kStorageSize);
    f.Commit(kCityStockOther - 0x40, kCityStockGranary + 0x90 + 0x80 - kCityStockOther);
}

// The storage buildings of a snapshot (types 0x3a, 0x3d, 0x3e), with their chains as the game left them.
void SnapshotStorages(Feed &f)
{
    g_storages.clear();
    g_storagesWild = false;
    for (int i = 1; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        s16 type;
        std::memcpy(&type, b + kBuildingType, 2);
        if (type != 0x3a && type != 0x3d && type != 0x3e) {
            continue;
        }
        Storage s{};
        s.main = i;
        s16 next;
        std::memcpy(&next, b + kBuildingNextPart, 2);
        for (int j = 0; j < 15 && next > 0 && next < static_cast<int>(kBuildingCount); ++j) {
            s.spaces.push_back(next);
            std::memcpy(&next, Building(f, next) + kBuildingNextPart, 2);
        }
        g_storages.push_back(s);
    }
}

// One input of a storage function: which 0 putting in, 1 the query, 2 and 3 the ledgers, 4 taking out.
Input StorageInput(Feed &f, int which, bool snapshot)
{
    Input in;
    int building = f.Rnd(0, 3999);
    int good = f.Rnd(0, 9) ? f.Rnd(0, 6) : f.Rnd(0, 35);
    if (!g_storages.empty() && f.Rnd(0, 9)) {
        const Storage &s = g_storages[static_cast<size_t>(f.Rnd(0, static_cast<int>(g_storages.size()) - 1))];
        const int k = f.Rnd(0, 9);
        building = k < 7 || s.spaces.empty() ? s.main
                   : (k < 9 || !s.part) ? s.spaces[static_cast<size_t>(f.Rnd(0, static_cast<int>(s.spaces.size()) - 1))]
                                        : s.part;
        if (!s.spaces.empty() && f.Rnd(0, 2)) { // a good one of its spaces holds
            const int sp = s.spaces[static_cast<size_t>(f.Rnd(0, static_cast<int>(s.spaces.size()) - 1))];
            u16 held;
            std::memcpy(&held, Building(f, sp) + kBuildingResource, 2);
            if (held <= 35 || g_storagesWild) {
                good = held;
            }
        }
    }
    if (f.Rnd(0, 30) == 0) {
        good = Pick(f, {0x13, 36, 40, -1}); // the good only full spaces give, past the ledgers, below 0
    }
    // Putting in makes about six calls a load, and the tool records at most 4,096 calls a comparison: its loads stay
    // at most 600 (more than a cart brings; the others may ask for any number).
    // (21 .. 1000: the game gives the query loads up to 1000; each doubling bucket of that range needs compared calls.)
    const int amount = which == 0 ? Pick(f, {f.Rnd(1, 20), f.Rnd(-2, 2), 400, f.Rnd(100, 600), f.Rnd(1, 3), f.Rnd(21, 600)})
                                  : Pick(f, {f.Rnd(1, 20), f.Rnd(-2, 2), 400, f.Rnd(100, 3300), 6000, f.Rnd(1, 3),
                                             f.Rnd(21, 1000)});
    switch (which) {
    case 0:
    case 4:
        in.args[0] = building;
        in.args[1] = good;
        in.args[2] = amount;
        break;
    case 1:
        in.args[0] = building;
        in.args[1] = amount;
        in.args[2] = good;
        break;
    default:
        in.args[0] = good;
        in.args[1] = amount;
        in.args[2] = building;
        break;
    }
    // The declared memory holds for goods 0 .. 35 and buildings, spaces and tiles in the map (the query writes
    // nothing: every input is in its domain).
    in.inDomain = which == 1 || (good >= 0 && good <= 35 && !g_storagesWild);
    (void)snapshot;
    return in;
}

void StorageSynthetic(Feed &f, int which)
{
    ImageTables(f);
    for (int e = 0; e < 10 * f.Scale(); ++e) {
        RandomStorages(f, e % 5 == 4);
        for (int i = 0; i < 2500; ++i) {
            if (!f.Compare(StorageInput(f, which, false))) {
                return;
            }
        }
    }
}
void StorageRealInputs(Feed &f, int which)
{
    ImageTables(f);
    SnapshotStorages(f);
    for (int i = 0; i < 1500 * f.Scale(); ++i) {
        if (!f.Compare(StorageInput(f, which, true))) {
            return;
        }
    }
}
// Putting in loads of 601 .. 1001, after the inputs above (which stay as they were): the game gives loads up to 1000
// (its reports' argument ranges), more than the 600 above; the record of the calls a comparison makes now holds
// 65,536 by default, so a load of 1000 (about six calls a load) fits.
Input LargeLoad(Feed &f, bool real)
{
    Input in = StorageInput(f, 0, real);
    in.args[2] = f.Rnd(0, 9) ? f.Rnd(601, 1001) : Pick(f, {1000, 1001, 601});
    return in;
}
void AddSynthetic(Feed &f)
{
    StorageSynthetic(f, 0);
    ImageTables(f);
    RandomStorages(f, false);
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        if (!f.Compare(LargeLoad(f, false))) {
            return;
        }
    }
}
void AddReal(Feed &f)
{
    StorageRealInputs(f, 0);
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        if (!f.Compare(LargeLoad(f, true))) {
            return;
        }
    }
}
void RefusesSynthetic(Feed &f)
{
    StorageSynthetic(f, 1);
}
void RefusesReal(Feed &f)
{
    StorageRealInputs(f, 1);
}
void StockAddSynthetic(Feed &f)
{
    StorageSynthetic(f, 2);
}
void StockAddReal(Feed &f)
{
    StorageRealInputs(f, 2);
}
void StockRemoveSynthetic(Feed &f)
{
    StorageSynthetic(f, 3);
}
void StockRemoveReal(Feed &f)
{
    StorageRealInputs(f, 3);
}
void RemoveSynthetic(Feed &f)
{
    StorageSynthetic(f, 4);
}
void RemoveReal(Feed &f)
{
    StorageRealInputs(f, 4);
}


// --- what a walking figure gives the buildings around it

// The tables the callees that are still the original's read: the level table of house_model_value (0x433d80: 21
// dwords a level from 0x78b24c; the columns these functions ask for are plain lookups), the cost building_cost gives
// for (0x79, 9) (0x433d50: [(kind + type * 10) * 4 + 0x782f70]), and the two values science_names (0x4200f0) tests.
constexpr DWORD kLevelTable = 0x78b24c, kLevelColumns = 21;
constexpr DWORD kCostTable = 0x782f70;
constexpr DWORD kScienceMode = 0x6aa4e0, kScienceWord = 0x902bb0;

bool g_townWild = false; // the last RandomTown gave values outside the domain
int g_townWidth = 226, g_townHeight = 226;

// A random town: the map's size (mostly the corpus's 226 x 226, sometimes a few tiles, none, or a little over the
// grid's row), a building number on about a third of the tiles, every building's fields these functions read, the
// damage and terrain of every tile, the figures' marks, the goods in play and the callees' tables. In the domain (wild
// false) every building number on the grid and every part's main building is 0 .. 3999 and the map fits the grid;
// wild gives numbers from -3 to 4100 and a map a little larger (what is then read and written is still inside the
// image).
void RandomTown(Feed &f, bool wild)
{
    g_townWild = wild;
    const int sizeKind = f.Rnd(0, 9);
    g_townWidth = sizeKind < 6 ? 226 : (sizeKind < 9 ? f.Rnd(1, 9) : (wild ? Pick(f, {0, -1, 230, 240}) : Pick(f, {0, -1, 2, 226})));
    g_townHeight = f.Rnd(0, 5) ? (sizeKind < 6 ? 226 : f.Rnd(1, 9)) : (wild ? Pick(f, {0, -4, 232, 3}) : Pick(f, {0, -4, 226, 3}));
    *f.At<s32>(kMapWidth) = g_townWidth;
    *f.At<s32>(kMapHeight) = g_townHeight;
    *f.At<s32>(kMapStartOffset) = static_cast<s32>(kMapStart);
    f.Commit(kMapWidth, 8);
    f.Commit(kMapStartOffset, 4);

    const int top = wild ? 4100 : 3999;
    for (int i = 0; i <= top; ++i) {
        u8 *b = Building(f, i);
        b[kBuildingState] = static_cast<u8>(f.Rnd(0, 3) ? 1 : f.Rnd(0, 255));
        b[kBuildingByte3] = static_cast<u8>(Pick(f, {0, 1, 1, 2, 3, f.Rnd(0, 255)}));
        b[kBuildingByte5] = static_cast<u8>(f.Rnd(0, 4) ? 1 : (f.Rnd(0, 1) ? 0 : f.Rnd(0, 255)));
        Set<s16>(b, kBuildingType,
                 static_cast<s16>(f.Rnd(0, 2) ? Pick(f, {0, 5, 8, 9, 0xa, 0xc, 0xe, 0xf, 0x10, 0x7c, 0x7d, 0x7e, 0x79})
                                              : (f.Rnd(0, 9) ? f.Rnd(0, 0x90) : f.Rnd(-32768, 32767))));
        Set<s16>(b, kBuildingResource, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 20) : Pick(f, {6, 0xc, 5, 0xb, 0xd, -1, 40})));
        Set<s16>(b, kBuildingPeople,
                 static_cast<s16>(Pick(f, {0, 0, 1, 2, 3, 7, f.Rnd(1, 80), f.Rnd(1, 300), -1, f.Rnd(-40, -2), 32767})));
        Set<s16>(b, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 4) ? 0 : (wild && f.Rnd(0, 9) == 0 ? f.Rnd(-3, top) : f.Rnd(0, 3999))));
        Set<s16>(b, kBuildingRisk46, static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 60), 999, 1000, 1001, f.Rnd(900, 1300), -5, 32767, -32768})));
        Set<s16>(b, kBuildingRisk48, static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 60), 999, 1000, 1001, f.Rnd(900, 1300), -5, 32767, -32768})));
        b[kBuildingTaxCoverage] = static_cast<u8>(f.Rnd(0, 60));
        // The stock words from +0x52 (the word before the house's first) to +0x7c (slot 19 of the market's).
        for (DWORD at = 0x52; at <= 0x7c; at += 2) {
            Set<s16>(b, at, static_cast<s16>(Pick(f, {0, 0, 1, 2, f.Rnd(0, 30), f.Rnd(0, 400), f.Rnd(100, 3000), -1, f.Rnd(-50, -1), 32767, -32768})));
        }
        b[kBuildingByte84] = static_cast<u8>(f.Rnd(0, 255));
        for (DWORD at = kBuildingWords9e; at < kBuildingWords9e + 12; at += 2) {
            Set<s16>(b, at, static_cast<s16>(f.Rnd(0, 30)));
        }
        Set<s32>(b, kBuildingValueF4, Pick(f, {0, f.Rnd(0, 100), 100, 101, f.Rnd(90, 130), f.Rnd(-30, 30), 0x7fffffff,
                                                static_cast<int>(0x80000000u), f.Rnd(-100000, 100000)}));
    }
    f.Commit(kBuildings, (static_cast<DWORD>(top) + 1) * kBuildingSize);

    // The grids: the rows the map's tiles lie in and a margin around them (a map a little over the grid's row).
    const DWORD tiles = kTileGridSize + (wild ? 12 * 228 : 0);
    s16 *grid = f.At<s16>(kBuildingGrid);
    s16 *damage = f.At<s16>(kDamageGrid);
    u32 *terrain = f.At<u32>(kTerrainGrid);
    u32 *marks = f.At<u32>(kTrailMarks);
    const int dense = f.Rnd(1, 4);
    for (DWORD t = 0; t < tiles; ++t) {
        int id = 0;
        if (f.Rnd(0, 9) < dense * 2) {
            id = wild && f.Rnd(0, 30) == 0 ? f.Rnd(-3, 4100) : f.Rnd(1, 3999);
        }
        grid[t] = static_cast<s16>(id);
        damage[t] = static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 50), 999, 1000, 1001, f.Rnd(900, 1300), -7, 32767}));
        terrain[t] = f.Bits() & (f.Rnd(0, 1) ? 0xffffffffu : ~0x4000u);
        if (t < kTileGridSize) {
            marks[t] = f.Rnd(0, 3) ? f.Bits() : (f.Rnd(0, 1) ? 0u : 0xffffffffu);
        }
    }
    f.Commit(kBuildingGrid, tiles * 2);
    f.Commit(kDamageGrid, tiles * 2);
    f.Commit(kTerrainGrid, tiles * 4);
    f.Commit(kTrailMarks, kTileGridSize * 4);

    // The goods in play: mostly the numbers the jump tables know (1 .. 22), some 0, below 0 or past the table.
    const int goods = f.Rnd(0, 4) ? f.Rnd(1, f.Rnd(0, 1) ? 12 : 30) : Pick(f, {0, -1, 1, 22, 32});
    *f.At<s32>(kGoodsCount) = goods;
    for (int i = 0; i < 32; ++i) {
        *f.At<s32>(kGoodsList + static_cast<DWORD>(i) * 4) =
            f.Rnd(0, 5) ? (f.Rnd(0, 2) ? f.Rnd(1, 22) : f.Rnd(1, 8)) : Pick(f, {0, -1, -7, 23, 24, 100, static_cast<int>(0x80000000u), 9});
    }
    f.Commit(kGoodsCount, 4 + 32 * 4);

    for (int level = 0; level < 42; ++level) {
        for (DWORD c = 0; c < kLevelColumns; ++c) {
            *f.At<s32>(kLevelTable + (static_cast<DWORD>(level * static_cast<int>(kLevelColumns)) + c) * 4) =
                Pick(f, {0, 0, 1, 2, f.Rnd(0, 12), f.Rnd(0, 120), f.Rnd(50, 400), -1, f.Rnd(-20, 0), 100000});
        }
    }
    f.Commit(kLevelTable, 42 * kLevelColumns * 4);
    *f.At<s32>(kCostTable + (9 + 0x79 * 10) * 4) = Pick(f, {0, 1, 2, 5, f.Rnd(0, 40), f.Rnd(0, 1200), -3, 70000, 65536});
    f.Commit(kCostTable + (9 + 0x79 * 10) * 4, 4);
    *f.At<s32>(kScienceMode) = f.Rnd(0, 2) ? 1 : f.Rnd(0, 2);
    *f.At<u16>(kScienceWord) = static_cast<u16>(f.Rnd(0, 2) ? 1 : f.Rnd(0, 2));
    f.Commit(kScienceMode, 4);
    f.Commit(kScienceWord, 2);
}

// A tile for a walk: mostly on or near the map (its edges and the two tiles outside them), sometimes anywhere.
int TileX(Feed &f, bool snapshot)
{
    const int w = snapshot ? 226 : g_townWidth;
    switch (f.Rnd(0, 19)) {
    case 0: return Wide(f);
    case 1: return Pick(f, {0x7fffffff, 0x7ffffffe, 0x7ffffffd, static_cast<int>(0x80000000u), static_cast<int>(0x80000001u)});
    case 2:
    case 3: return f.Rnd(-4, 3);
    case 4:
    case 5: return w + f.Rnd(-4, 3);
    default: return w > 0 ? f.Rnd(0, w - 1) : f.Rnd(-3, 3);
    }
}
int TileY(Feed &f, bool snapshot)
{
    const int h = snapshot ? 226 : g_townHeight;
    switch (f.Rnd(0, 19)) {
    case 0: return Wide(f);
    case 1: return Pick(f, {0x7fffffff, 0x7ffffffe, 0x7ffffffd, static_cast<int>(0x80000000u), static_cast<int>(0x80000001u)});
    case 2:
    case 3: return f.Rnd(-4, 3);
    case 4:
    case 5: return h + f.Rnd(-4, 3);
    default: return h > 0 ? f.Rnd(0, h - 1) : f.Rnd(-3, 3);
    }
}

// A number in one of the doubling buckets 0, 1, 2 .. 3, ... up to 2^(bits - 1) .. 2^bits - 1, each as likely.
int SmallBucket(Feed &f, int bits)
{
    const int b = f.Rnd(0, bits);
    return b == 0 ? 0 : f.Rnd(1 << (b - 1), (1 << b) - 1);
}

// One input of a figure function: which 0 the walks of (x, y), 1 (x, y, flag), 2 (x, y, amount), 3 the market's
// (market, x, y), 4 the food total (building), 5 the mark (group, index).
Input FigureInput(Feed &f, int which, bool snapshot)
{
    Input in;
    const bool wild = !snapshot && g_townWild;
    const int x = TileX(f, snapshot), y = TileY(f, snapshot);
    in.inDomain = !wild;
    switch (which) {
    case 0:
        in.args[0] = x;
        in.args[1] = y;
        break;
    case 1:
        in.args[0] = x;
        in.args[1] = y;
        // The flag (only its low byte is read): the game gives 0 .. 1792; every doubling bucket of that and more.
        in.args[2] = f.Rnd(0, 2) ? Pick(f, {0, 1, 0x100, 0xff, static_cast<int>(f.Bits())}) : SmallBucket(f, 12);
        break;
    case 2:
        in.args[0] = x;
        in.args[1] = y;
        in.args[2] = Pick(f, {0, 1, 2, f.Rnd(0, 20), f.Rnd(-20, 200), Wide(f)});
        break;
    case 3: {
        const int market = wild && f.Rnd(0, 20) == 0 ? f.Rnd(-3, 4100) : f.Rnd(0, 3999);
        in.args[0] = market;
        in.args[1] = x;
        in.args[2] = y;
        in.inDomain = !wild && market >= 0 && market <= 3999;
        break;
    }
    case 4:
        // The small numbers too (the doubling buckets of 0 .. 15 hold few of the 4,000 numbers).
        in.args[0] = f.Rnd(0, 4) ? BuildingNumber(f, snapshot) : SmallBucket(f, 4);
        in.inDomain = true; // it writes nothing
        break;
    default: {
        const int group = f.Rnd(0, 9) ? f.Rnd(0, 7) : Pick(f, {-1, f.Rnd(8, 15), 16, 31, 32, static_cast<int>(0x80000000u), Wide(f)});
        const int index = wild && f.Rnd(0, 20) == 0 ? f.Rnd(-40, 52100) : f.Rnd(0, 51983);
        in.args[0] = group;
        in.args[1] = index;
        in.inDomain = index >= 0 && index <= 51983;
        break;
    }
    }
    return in;
}

void FigureSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomTown(f, e % 5 == 4);
        for (int i = 0; i < perEpoch; ++i) {
            if (!f.Compare(FigureInput(f, which, false))) {
                return;
            }
        }
    }
}
void FigureRealInputs(Feed &f, int which, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(FigureInput(f, which, true))) {
            return;
        }
    }
}
void WalkSynthetic(Feed &f)
{
    FigureSynthetic(f, 0, 10, 2500);
}
void WalkReal(Feed &f)
{
    FigureRealInputs(f, 0, 1500);
}
void WalkFlagSynthetic(Feed &f)
{
    FigureSynthetic(f, 1, 10, 2500);
}
void WalkFlagReal(Feed &f)
{
    FigureRealInputs(f, 1, 1500);
}
void WalkAmountSynthetic(Feed &f)
{
    FigureSynthetic(f, 2, 10, 2500);
}
void WalkAmountReal(Feed &f)
{
    FigureRealInputs(f, 2, 1500);
}
void MarketSynthetic(Feed &f)
{
    FigureSynthetic(f, 3, 40, 600);
}
void MarketReal(Feed &f)
{
    FigureRealInputs(f, 3, 1500);
}
void GoodsTotalSynthetic(Feed &f)
{
    FigureSynthetic(f, 4, 50, 500);
}
void GoodsTotalReal(Feed &f)
{
    FigureRealInputs(f, 4, 1500);
}
void TrailSynthetic(Feed &f)
{
    FigureSynthetic(f, 5, 5, 5000);
}
void TrailReal(Feed &f)
{
    FigureRealInputs(f, 5, 1500);
}

// --- the helpers of the daily jobs

// The building types the original's stall tables hold (0x5e8578: six records of 52 bytes, the type at +4; 0x5e86b0
// the record that stands in for the last one), read from the exe's own data.
int StallType(Feed &f)
{
    const int i = f.Rnd(0, 6);
    const DWORD at = i == 6 ? 0x5e86b0 : 0x5e8578 + static_cast<DWORD>(i) * 52;
    s32 type;
    std::memcpy(&type, f.LoadedImage() + (at + 4 - f.ImageBase()), 4);
    return type;
}

u8 *Figure(Feed &f, int i)
{
    return f.At<u8>(kFigures + static_cast<DWORD>(i) * kFigureSize);
}

std::vector<int> g_dayStorages, g_dayAgoras, g_dayHouses; // the buildings RandomDayState made last
bool g_dayWild = false;

constexpr DWORD kDayAgoraGoodCount = 0x10dfe3c, kDayAgoraGoods = 0x10dfe40;
constexpr DWORD kDayGridTiles = 228 * 228;
constexpr DWORD kDayCostTable = 0x782f70, kDayModelTable = 0x78b24c, kDayTerrain = 0xcce128;
constexpr DWORD kDayScienceFlag = 0x6aa4e0, kDayScienceWord = 0x902bb0;
int g_dayOddAgoras[2] = {0, 0}; // two agoras with a link that is not a building number
int g_dayOddLeft = 0;

// Random state for the helpers of the daily jobs: every building's fields they read; storage buildings with chains
// of 8 or 15 spaces and their records' settings; agoras with chains of stalls; houses on a small map, some with a
// tile that does not match and some not on the map at all; the figures; the agora's list of goods. Wild also gives
// figure numbers past the array and links of 0 or less in the chains.
void RandomDayState(Feed &f, bool wild)
{
    g_dayWild = wild;
    g_dayStorages.clear();
    g_dayAgoras.clear();
    g_dayHouses.clear();
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        b[kBuildingState] = static_cast<u8>(f.Rnd(0, 5) ? 1 : f.Rnd(0, 4));
        static const s16 kTypes[] = {0x37, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x44, 0x13, 2, 8, 14, 0x39, 0x3f, 0x40};
        const int k = f.Rnd(0, 9);
        const s16 type = k < 5   ? kTypes[f.Rnd(0, 13)]
                         : k < 8 ? static_cast<s16>(StallType(f))
                                 : static_cast<s16>(f.Rnd(0, 20) ? f.Rnd(0, 0x90) : f.Rnd(-32768, 32767));
        Set<s16>(b, kBuildingX, static_cast<s16>(f.Rnd(0, 225)));
        Set<s16>(b, kBuildingY, static_cast<s16>(f.Rnd(0, 225)));
        Set<s32>(b, kBuildingMapOffset, f.Rnd(0, static_cast<int>(kDayGridTiles) - 1));
        Set<s16>(b, kBuildingType, type);
        Set<u16>(b, kBuildingResource, static_cast<u16>(f.Rnd(0, 3) ? f.Rnd(0, 22) : (f.Rnd(0, 2) ? 0 : 0x13)));
        Set<u16>(b, kBuildingWord1c, static_cast<u16>(f.Rnd(0, 3) ? f.Rnd(1, 50) : 0));
        Set<s16>(b, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 3999)));
        Set<s16>(b, kBuildingNextPart, 0);
        Set<s16>(b, kBuildingLoads,
                 static_cast<s16>(Pick(f, {f.Rnd(-2, 40), 99, 100, 101, 399, 400, 401, f.Rnd(0, 800), 0})));
        Set<s16>(b, kBuildingWord40, static_cast<s16>(Pick(f, {f.Rnd(0, 3000), f.Rnd(-50, 50), 0, f.Rnd(0, 32767)})));
        Set<s16>(b, kBuildingProgress,
                 static_cast<s16>(Pick(f, {f.Rnd(0, 400), 0x9f, 0xa0, 0xa1, 0x13f, 0x140, 0x141, f.Rnd(-300, -1)})));
        for (DWORD at = kBuildingGoodCount; at < 0x6a; at += 2) {
            Set<s16>(b, at, static_cast<s16>(f.Rnd(0, 2) ? 0 : (f.Rnd(0, 9) ? f.Rnd(1, 500) : f.Rnd(-32768, 32767))));
        }
        b[kBuildingByte7e] = static_cast<u8>(f.Rnd(0, 255));
        Set<s16>(b, kBuildingFigure,
                 static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(1, 1999)
                                              : (wild && f.Rnd(0, 3) == 0 ? f.Rnd(2000, 22000) : f.Rnd(-1, 0))));
        b[kBuildingStorageRecord] = static_cast<u8>(f.Rnd(0, 199));
        b[kBuildingByteDa] = static_cast<u8>(f.Rnd(0, 5) ? 0 : f.Rnd(1, 255));
    }
    // The figures: many of the few types the callers ask for, in the buildings 1 .. 60 and in the one each building
    // names.
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = Figure(f, i);
        g[kFigureType] = static_cast<u8>(Pick(f, {0x39, 5, 0x37, 0x39, f.Rnd(0, 255)}));
        g[kFigureState] = static_cast<u8>(f.Rnd(0, 3) ? 1 : Pick(f, {0, 2, f.Rnd(0, 255)}));
        g[kFigureByte5] = static_cast<u8>(f.Rnd(0, 2) ? 1 : f.Rnd(0, 3));
        Set<s16>(g, kFigureBuilding, static_cast<s16>(f.Rnd(0, 1) ? f.Rnd(0, 60) : f.Rnd(-1, 3999)));
        Set<s16>(g, kFigureWord128, static_cast<s16>(f.Rnd(-3, 3)));
    }
    for (int i = 1; i < static_cast<int>(kBuildingCount); i += f.Rnd(1, 3)) {
        s16 figure;
        std::memcpy(&figure, Building(f, i) + kBuildingFigure, 2);
        if (figure > 0 && figure < static_cast<int>(kFigureCount) && f.Rnd(0, 2)) {
            Set<s16>(Figure(f, figure), kFigureBuilding, static_cast<s16>(i));
        }
    }
    // The storage records' settings (0 .. 3 a good) and the stock they want.
    u8 *st = f.At<u8>(kStorages);
    for (int r = 0; r < static_cast<int>(kStorageCount); ++r) {
        for (int g = 0; g < 42; ++g) {
            st[r * kStorageSize + kStorageGoodSetting + g] = static_cast<u8>(f.Rnd(0, 2) ? f.Rnd(0, 1) : f.Rnd(2, 3));
            Set<s16>(st + r * kStorageSize, kStorageGoodWanted + static_cast<DWORD>(g) * 2,
                     static_cast<s16>(Pick(f, {f.Rnd(0, 3000), f.Rnd(-5, 5), 400, 32767})));
        }
    }
    // Storage buildings 1000 .. 2999: a main one and 8 or 15 spaces behind it (now and then a chain that ends early).
    int next = 1000;
    while (next < 2980) {
        const int main = next++;
        u8 *m = Building(f, main);
        const s16 type = static_cast<s16>(Pick(f, {0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3e, 0x3a}));
        Set<s16>(m, kBuildingType, type);
        m[kBuildingByteDa] = static_cast<u8>(f.Rnd(0, 9) ? 0 : 1);
        Set<s16>(m, kBuildingWord40, static_cast<s16>(Pick(f, {f.Rnd(0, 3000), 3000, f.Rnd(0, 60), 0})));
        Set<s16>(m, kBuildingPrevPart, static_cast<s16>(f.Rnd(1000, 2999)));
        const int spaces = (type == 0x3d || type == 0x3e) ? 15 : 8;
        const int length = f.Rnd(0, 9) ? spaces : f.Rnd(0, spaces);
        int at = main;
        for (int s = 0; s < length; ++s) {
            Set<s16>(Building(f, at), kBuildingNextPart, static_cast<s16>(next));
            at = next++;
            u8 *b = Building(f, at);
            Set<u16>(b, kBuildingResource, static_cast<u16>(Pick(f, {f.Rnd(0, 22), f.Rnd(1, 8), 0x13, 0})));
            Set<s16>(b, kBuildingLoads, static_cast<s16>(Pick(f, {f.Rnd(1, 400), 400, 399, 0, -1, f.Rnd(1, 30)})));
        }
        Set<s16>(Building(f, at), kBuildingNextPart, static_cast<s16>(wild ? f.Rnd(-2, 0) : 0));
        g_dayStorages.push_back(main);
    }
    // Agoras 3000 .. 3899: a main one and 0 .. 6 stalls behind it, of the types the original's tables hold, of type
    // 0x44, or of another type.
    next = 3000;
    while (next < 3890) {
        const int main = next++;
        const int length = f.Rnd(0, 6);
        int at = main;
        for (int s = 0; s < length; ++s) {
            Set<s16>(Building(f, at), kBuildingNextPart, static_cast<s16>(next));
            at = next++;
            u8 *b = Building(f, at);
            Set<s16>(b, kBuildingType,
                     static_cast<s16>(f.Rnd(0, 4) ? StallType(f) : Pick(f, {0x44, 0x3a, f.Rnd(0, 0x90)})));
            Set<s16>(b, kBuildingWord40, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 800) : f.Rnd(-32768, 32767)));
        }
        Set<s16>(Building(f, at), kBuildingNextPart, 0);
        g_dayAgoras.push_back(main);
    }
    // The map: a small one most of the time (the search walks all of it), its first tile at 229 and rows of 228.
    const int width = f.Rnd(0, 5) ? f.Rnd(3, 30) : Pick(f, {226, 0, -1, 1});
    const int height = f.Rnd(0, 3) ? f.Rnd(3, 30) : Pick(f, {226, 0, -1, 0});
    *f.At<s32>(kMapWidth) = width;
    *f.At<s32>(kMapHeight) = height;
    *f.At<s32>(kMapFirstTile) = static_cast<s32>(kMapStart);
    *f.At<s32>(kMapRowSkip) = 228 - width;
    s16 *grid = f.At<s16>(kBuildingGrid);
    for (DWORD t = 0; t < kDayGridTiles; ++t) {
        grid[t] = static_cast<s16>(f.Rnd(0, 40) ? 0 : f.Rnd(3900, 3999));
    }
    // Houses 1 .. 400: on the map with the right tile; with a tile or coordinates that do not match (the search finds
    // them); another building on their tile; not on the map.
    for (int i = 1; i <= 400; ++i) {
        u8 *b = Building(f, i);
        const int x = f.Rnd(0, width > 2 ? (width < 226 ? width - 1 : 225) : 2);
        const int y = f.Rnd(0, height > 2 ? (height < 226 ? height - 1 : 225) : 2);
        const int tile = static_cast<int>(kMapStart) + x + y * 228;
        const int kind = f.Rnd(0, 9);
        Set<s16>(b, kBuildingX, static_cast<s16>(x));
        Set<s16>(b, kBuildingY, static_cast<s16>(y));
        Set<s32>(b, kBuildingMapOffset, tile);
        if (kind < 8) {
            grid[tile] = static_cast<s16>(i);
        }
        if (kind == 5) {
            Set<s32>(b, kBuildingMapOffset, tile + f.Rnd(1, 3));
        }
        else if (kind == 6) {
            Set<s16>(b, kBuildingX, static_cast<s16>(x + 1));
        }
        else if (kind == 7) {
            Set<s16>(b, kBuildingY, static_cast<s16>(f.Rnd(0, 225)));
        }
        Set<s16>(b, kBuildingType, static_cast<s16>(f.Rnd(2, 14)));
        Set<u16>(b, kBuildingResource, static_cast<u16>(f.Rnd(0, 20)));
        g_dayHouses.push_back(i);
    }
    *f.At<s32>(kDayAgoraGoodCount) = f.Rnd(0, 3) ? f.Rnd(1, 6) : f.Rnd(-1, 0);
    const bool noFood = f.Rnd(0, 2) == 0; // a list without a good 1 .. 8: the search runs to its end
    for (int i = 0; i < 8; ++i) {
        f.At<s32>(kDayAgoraGoods)[i] = (noFood || f.Rnd(0, 2)) ? f.Rnd(9, 20) : f.Rnd(0, 9);
    }
    // What the callees that are still the original read. building_cost (0x433d50): a dword at
    // (kind + type * 10) * 4 + 0x782f70, here kind 5 of the types 0 .. 0x90. house_model_value (0x433d80): a dword
    // at (value + level * 21) * 4 + 0x78b24c, here the values 9 .. 11 of the levels 0 .. 20. science_names
    // (0x4200f0): [0x6aa4e0] == 1 and word [0x902bb0] == 1. The road access (0x4a3b40): the terrain grid's bits
    // 0x40 (a road) and 4.
    s32 *cost = f.At<s32>(kDayCostTable);
    for (int t = 0; t <= 0x90; ++t) {
        cost[t * 10 + 5] = Pick(f, {f.Rnd(1, 2000), f.Rnd(1, 60), 0, -3, f.Rnd(1, 2000), f.Rnd(1, 300)});
    }
    s32 *model = f.At<s32>(kDayModelTable);
    for (int level = 0; level <= 20; ++level) {
        for (int v = 9; v <= 11; ++v) {
            model[v + level * 21] = Pick(f, {f.Rnd(1, 40), 0, -1, f.Rnd(1, 600), f.Rnd(1, 5)});
        }
    }
    // A third of the houses hold exactly what their level consumes of each good (the "just enough" sides).
    for (int i : g_dayHouses) {
        if (f.Rnd(0, 2) == 0) {
            u8 *b = Building(f, i);
            u16 level;
            std::memcpy(&level, b + kBuildingResource, 2);
            const DWORD fields[3] = {kBuildingHouseGoodA, kBuildingHouseGoodB, kBuildingHouseGoodC};
            for (int v = 9; v <= 11; ++v) {
                Set<u16>(b, fields[v - 9], static_cast<u16>(model[v + level * 21]));
            }
        }
    }
    // What the daily resets clear, not 0 (a reset that does not happen then shows).
    for (DWORD at : {kHouseDayCounterA, kHouseDayCounterB, kCityPair, kCityPair + 4, kDayScratch, kDayScratch + 4,
                     kDayScratch + 0x14, kDayScratch + 0x18}) {
        *f.At<s32>(at) = f.Rnd(0, 3) ? f.Rnd(1, 1000) : 0;
    }
    *f.At<u16>(kCityFigureCount57) = static_cast<u16>(f.Rnd(0, 65535));
    f.Commit(kHouseDayCounterA, 4);
    f.Commit(kHouseDayCounterB, 4);
    f.Commit(kCityPair, 8);
    f.Commit(kDayScratch, 8);
    f.Commit(kDayScratch + 0x14, 8);
    f.Commit(kCityFigureCount57, 2);
    *f.At<s32>(kDayScienceFlag) = f.Rnd(0, 2) ? 0 : 1;
    *f.At<s16>(kDayScienceWord) = static_cast<s16>(f.Rnd(0, 1));
    u32 *terrain = f.At<u32>(kDayTerrain);
    for (DWORD t = 0; t < kDayGridTiles; ++t) {
        terrain[t] = f.Rnd(0, 7) == 0 ? 0x40u : (f.Rnd(0, 30) == 0 ? static_cast<u32>(Pick(f, {0x44, 0x48, 8, 0x4c})) : 0u);
    }
    f.Commit(kDayCostTable, 0x91 * 10 * 4);
    f.Commit(kDayModelTable, 21 * 21 * 4);
    f.Commit(kDayScienceFlag, 4);
    f.Commit(kDayScienceWord, 2);
    f.Commit(kDayTerrain, kDayGridTiles * 4);
    // In a wild state, two agoras with a stall whose link is past the last building (4000 .. 4050: the record read
    // there is the memory behind the array, which nothing here fills, so the chain ends). A chain that never ends
    // (a stall naming itself) is not among the inputs: the original does not return from it, and an input the
    // original is stuck on is set aside, not compared.
    g_dayOddAgoras[0] = g_dayOddAgoras[1] = 0;
    g_dayOddLeft = 0;
    if (wild) {
        for (int k = 0; k < 2; ++k) {
            const int main = 3900 + k * 10;
            Set<s16>(Building(f, main), kBuildingNextPart, static_cast<s16>(main + 1));
            Set<s16>(Building(f, main + 1), kBuildingType, static_cast<s16>(StallType(f)));
            Set<s16>(Building(f, main + 1), kBuildingNextPart, static_cast<s16>(f.Rnd(4000, 4050)));
            g_dayOddAgoras[k] = main;
        }
        g_dayOddLeft = 2;
    }
    *f.At<s32>(kCityPairGuard) = f.Rnd(-2, 2);
    *f.At<s32>(kHouseTileGone) = f.Rnd(0, 5) ? f.Rnd(0, 100) : static_cast<s32>(f.Bits());
    *f.At<s32>(kHouseTileMoved) = f.Rnd(0, 5) ? f.Rnd(0, 100) : static_cast<s32>(f.Bits());
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kFigures, kFigureCount * kFigureSize);
    f.Commit(kStorages, kStorageCount * kStorageSize);
    f.Commit(kMapWidth, 16);
    f.Commit(kBuildingGrid, kDayGridTiles * 2);
    f.Commit(kDayAgoraGoodCount, 4 + 8 * 4);
    f.Commit(kCityPairGuard, 4);
    f.Commit(kHouseTileGone, 8);
}

int DayPick(Feed &f, const std::vector<int> &from)
{
    return from.empty() ? f.Rnd(0, 3999) : from[static_cast<size_t>(f.Rnd(0, static_cast<int>(from.size()) - 1))];
}

// Which helper: the order of the registrations in day_slot_helpers.cpp.
enum DayHelper {
    kDayRoadTile,
    kDayRoadHas,
    kDayProgress,
    kDayNextBatch,
    kDayMaterial,
    kDayFigureCount,
    kDayCheckFigure,
    kDayNonzero,
    kDayGet,
    kDayEmpty,
    kDaySetting,
    kDayStock,
    kDayCostSum,
    kDayConsume,
    kDayTile,
    kDayNoArguments,
};

// One input. The functions that write building fields are in their domain for a building 0 .. 3999 (another number
// writes outside the declared fields); so is everything else (fixed addresses, or nothing written).
Input DayInput(Feed &f, int which)
{
    Input in;
    const bool snapshot = f.Snapshot();
    int building = BuildingNumber(f, snapshot);
    switch (which) {
    case kDayRoadTile:
    case kDayRoadHas:
        in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 225) : f.Rnd(-3, 230);
        in.args[1] = f.Rnd(0, 20) ? f.Rnd(0, 225) : f.Rnd(-3, 230);
        in.args[2] = f.Rnd(0, 30) ? f.Rnd(0, 7) : f.Rnd(-2, 9);
        return in;
    case kDayFigureCount:
        in.args[0] = f.Rnd(0, 2) ? f.Rnd(0, 60) : building;
        in.args[1] = Pick(f, {0x39, 5, 0x37, f.Rnd(0, 255), f.Rnd(0, 20) ? 0x39 : Wide(f)});
        return in;
    case kDayCheckFigure:
        in.args[0] = building;
        in.args[1] = Pick(f, {0x39, 5, 0x37, f.Rnd(0, 255)});
        in.args[2] = Pick(f, {0x39, 5, 0x37, f.Rnd(0, 255), 0});
        break;
    case kDayNonzero:
        in.args[0] = Pick(f, {0, 0, 1, f.Rnd(-2, 2), Wide(f)});
        in.args[1] = Pick(f, {0, 0, 1, f.Rnd(-2, 2), Wide(f)});
        return in;
    case kDayGet:
    case kDayEmpty:
        if (!snapshot && f.Rnd(0, 9)) {
            building = DayPick(f, g_dayStorages);
        }
        in.args[0] = building;
        in.args[1] = Pick(f, {0, 1, 1, f.Rnd(-2, 2), Wide(f)});
        return in;
    case kDaySetting:
        in.args[0] = building;
        in.args[1] = f.Rnd(0, 20) ? f.Rnd(-1, 22) : f.Rnd(-3, 40);
        return in;
    case kDayStock:
    case kDayCostSum:
        if (snapshot) {
            building = f.Rnd(0, 3999); // a number out of range may start a chain that never ends
        }
        else if (g_dayWild) {
            // The storage chains of a wild state end in links below 0, which lead anywhere: only the agoras, and
            // once each the two odd ones.
            building = g_dayOddLeft > 0 ? g_dayOddAgoras[--g_dayOddLeft] : DayPick(f, g_dayAgoras);
        }
        else {
            building = f.Rnd(0, 9) ? DayPick(f, g_dayAgoras) : f.Rnd(0, 3999);
        }
        in.args[0] = building;
        in.args[1] = Pick(f, {-1, f.Rnd(0, 12), f.Rnd(1, 8), f.Rnd(9, 22), 0, f.Rnd(-3, 40)});
        return in;
    case kDayConsume:
    case kDayTile:
        if (!snapshot && f.Rnd(0, 9)) {
            building = DayPick(f, g_dayHouses);
        }
        // The game gives houses from 1 up: the smallest numbers' buckets (1; 2 .. 3) need compared calls of their own.
        if (f.Rnd(0, 9) == 0) {
            building = f.Rnd(1, 3);
        }
        in.args[0] = building;
        break;
    default:
        in.args[0] = building;
        break;
    }
    in.inDomain = building >= 0 && building <= 3999 && !g_dayWild;
    return in;
}

void DaySynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomDayState(f, e % 4 == 3);
        if (which == kDayTile && e == 1) {
            // A map without rows (the tile search's "no row" side), every time whatever the random picks gave.
            *f.At<s32>(kMapHeight) = 0;
            f.Commit(kMapHeight, 4);
        }
        for (int i = 0; i < perEpoch; ++i) {
            if (!f.Compare(DayInput(f, which))) {
                return;
            }
        }
    }
}
void DayRealInputs(Feed &f, int which, int n)
{
    g_dayStorages.clear();
    g_dayAgoras.clear();
    g_dayHouses.clear();
    g_dayWild = false;
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(DayInput(f, which))) {
            return;
        }
    }
}
// The functions without arguments: a fresh state for every call.
void DayNoArguments(Feed &f, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Snapshot()) {
            RandomDayState(f, false);
        }
        Input in;
        if (!f.Compare(in)) {
            return;
        }
    }
}

void RoadTileSynthetic(Feed &f) { DaySynthetic(f, kDayRoadTile, 4, 1500); }
void RoadTileReal(Feed &f) { DayRealInputs(f, kDayRoadTile, 1500); }
void RoadHasSynthetic(Feed &f) { DaySynthetic(f, kDayRoadHas, 4, 1500); }
void RoadHasReal(Feed &f) { DayRealInputs(f, kDayRoadHas, 1500); }
void ProgressSynthetic(Feed &f) { DaySynthetic(f, kDayProgress, 4, 2500); }
void ProgressReal(Feed &f) { DayRealInputs(f, kDayProgress, 1500); }
void NextBatchSynthetic(Feed &f) { DaySynthetic(f, kDayNextBatch, 4, 2500); }
void NextBatchReal(Feed &f) { DayRealInputs(f, kDayNextBatch, 1500); }
void MaterialSynthetic(Feed &f) { DaySynthetic(f, kDayMaterial, 4, 2500); }
void MaterialReal(Feed &f) { DayRealInputs(f, kDayMaterial, 1500); }
void FigureCountSynthetic(Feed &f) { DaySynthetic(f, kDayFigureCount, 4, 600); }
void FigureCountReal(Feed &f) { DayRealInputs(f, kDayFigureCount, 600); }
void CheckFigureSynthetic(Feed &f) { DaySynthetic(f, kDayCheckFigure, 4, 2500); }
void CheckFigureReal(Feed &f) { DayRealInputs(f, kDayCheckFigure, 1500); }
void NonzeroSynthetic(Feed &f) { DayRealInputs(f, kDayNonzero, 2000); }
void GetSynthetic(Feed &f) { DaySynthetic(f, kDayGet, 8, 2500); }
void GetReal(Feed &f) { DayRealInputs(f, kDayGet, 1500); }
void EmptySynthetic(Feed &f) { DaySynthetic(f, kDayEmpty, 8, 2500); }
void EmptyReal(Feed &f) { DayRealInputs(f, kDayEmpty, 1500); }
void SettingSynthetic(Feed &f) { DaySynthetic(f, kDaySetting, 8, 2000); }
void SettingReal(Feed &f) { DayRealInputs(f, kDaySetting, 1500); }
// A chain of stalls as long as the array allows: buildings 1 .. 3999 each naming the next, the last naming 0, the
// stalls of the original's types and some of other types. A chain that never ends cannot be compared (the original
// does not return, and an input the original is stuck on is set aside); this one ends after 3,998 links, the longest
// that does, and is walked from its start, its middle and its end.
void LongChains(Feed &f, int which)
{
    for (int e = 0; e < 2 * f.Scale(); ++e) {
        RandomDayState(f, false);
        for (int i = 1; i < static_cast<int>(kBuildingCount); ++i) {
            u8 *b = Building(f, i);
            Set<s16>(b, kBuildingNextPart, static_cast<s16>(i + 1 < static_cast<int>(kBuildingCount) ? i + 1 : 0));
            Set<s16>(b, kBuildingType, static_cast<s16>(f.Rnd(0, 5) ? StallType(f) : Pick(f, {0x44, 0x3a, f.Rnd(0, 0x90)})));
            Set<s16>(b, kBuildingWord40, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 800) : f.Rnd(-32768, 32767)));
        }
        f.Commit(kBuildings, kBuildingCount * kBuildingSize);
        for (int start : {0, 1, 2000, 3998, 3999}) {
            for (int good : {-1, 3, 12, 0}) {
                Input in;
                in.args[0] = start;
                in.args[1] = good;
                if (!f.Compare(in)) {
                    return;
                }
                if (which == kDayCostSum) {
                    break;
                }
            }
        }
    }
}
void StockSynthetic(Feed &f)
{
    DaySynthetic(f, kDayStock, 8, 2000);
    LongChains(f, kDayStock);
}
void StockReal(Feed &f) { DayRealInputs(f, kDayStock, 1500); }
void CostSumSynthetic(Feed &f)
{
    DaySynthetic(f, kDayCostSum, 8, 1500);
    LongChains(f, kDayCostSum);
}
void CostSumReal(Feed &f) { DayRealInputs(f, kDayCostSum, 1500); }
void ConsumeSynthetic(Feed &f) { DaySynthetic(f, kDayConsume, 6, 2500); }
void ConsumeReal(Feed &f) { DayRealInputs(f, kDayConsume, 1500); }
void TileSynthetic(Feed &f) { DaySynthetic(f, kDayTile, 12, 400); }
void TileReal(Feed &f) { DayRealInputs(f, kDayTile, 300); }
void NoArgumentsSynthetic(Feed &f) { DayNoArguments(f, 40); }
void NoArgumentsReal(Feed &f) { DayNoArguments(f, 3); }

// --- the five warning checks (warning_checks.cpp)
//
// Each posts through the original's city_warning_show (0x5231e0), which reads the game's text file and font: memory
// the game allocates when it starts, so neither the exe's own data nor a snapshot has it, and a call that posts
// faults there in both sides (it is then not compared). The synthetic state below gives the posting function what it
// reads, so that it runs to its end: a text table (the buffer's pointer 0xf29f64 and the two groups' offsets in the
// index at 0xf27f30) in which string i is 1 + i % 6 spaces, and a font record of zeros (0x12afbec). A string of
// spaces passes the function's own steps without anything else: the substitution of [names] copies it, its width is
// a fixed number a space, its length is counted and it is copied into the slot. So a posted warning writes a slot's
// words and i-dependent text, and another warning number writes other bytes.
constexpr DWORD kWarnTextBuffer = 0xf29f64, kWarnTextIndex = 0xf27f30, kWarnFont = 0x12afbec;
constexpr DWORD kWarnOn = 0xf2a7c9, kWarnScreen = 0xf2a6dd, kWarnSlots = 0xfd343e, kWarnSlotSize = 0x78;
constexpr int kWarnStrings = 4096;
DWORD g_warnText = 0, g_warnFont = 0, g_warnPointers = 0;

void Put32(Feed &f, DWORD address, s32 v)
{
    *f.At<s32>(address) = v;
    f.Commit(address, 4);
}
void Put8(Feed &f, DWORD address, u8 v)
{
    *f.At<u8>(address) = v;
    f.Commit(address, 1);
}

// The state every warning check's synthetic inputs start from. False when there is no room for the text.
bool WarningState(Feed &f)
{
    f.Reset();
    const DWORD textSize = 1 + kWarnStrings * 7;
    g_warnText = f.Scratch(textSize);
    g_warnFont = f.Scratch(0x80);
    g_warnPointers = f.Scratch(0x40);
    if (!g_warnText || !g_warnFont || !g_warnPointers) {
        f.Note("the warning checks: no room for the text table, the posting function will fault");
        return false;
    }
    u8 *t = f.At<u8>(g_warnText);
    std::memset(t, 0, textSize);
    DWORD at = 1; // the byte before the first string is 0, as after a string
    for (int i = 0; i < kWarnStrings; ++i) {
        const int spaces = 1 + i % 6;
        std::memset(t + at, ' ', static_cast<std::size_t>(spaces));
        at += static_cast<DWORD>(spaces) + 1;
    }
    f.Commit(g_warnText, textSize);
    std::memset(f.At<u8>(g_warnFont), 0, 0x80);
    f.Commit(g_warnFont, 0x80);
    std::memset(f.At<u8>(g_warnPointers), 0, 0x40);
    f.Commit(g_warnPointers, 0x40);
    Put32(f, kWarnTextBuffer, static_cast<s32>(g_warnText));
    Put32(f, kWarnTextIndex + 8 * 0x13, 1);  // the warnings' group
    Put32(f, kWarnTextIndex + 8 * 0x14c, 1); // the group of warning 0x3e9
    Put32(f, kWarnFont, static_cast<s32>(g_warnFont));
    return true;
}

// What the posting function looks at before it posts: the Warnings switch, the screen, the five slots (mostly on,
// in the city, free; sometimes off, another screen, some or all slots taken).
void WarningSwitches(Feed &f)
{
    Put8(f, kWarnOn, f.Rnd(0, 15) ? 1 : 0);
    Put8(f, kWarnScreen, f.Rnd(0, 15) ? 1 : 0);
    const int taken = f.Rnd(0, 7) ? 0 : f.Rnd(1, 5);
    for (int s = 0; s < 5; ++s) {
        *f.At<u16>(kWarnSlots + static_cast<DWORD>(s) * kWarnSlotSize) = s < taken ? 1 : 0;
        f.Commit(kWarnSlots + static_cast<DWORD>(s) * kWarnSlotSize, 2);
    }
    Put32(f, kEditorMode, f.Rnd(0, 11) ? 0 : 1);
}

int Population(Feed &f, int edge)
{
    return Pick(f, {edge - 1, edge, edge + 1, f.Rnd(0, 5000), f.Rnd(edge + 1, 5000), f.Rnd(edge + 1, 5000), Wide(f)});
}

enum WarningCheck { kWarnFood, kWarnUnrest, kWarnHygiene, kWarnPopularity, kWarnEncounter };

// The figures the encounter check is given in the synthetic state: 1 .. 12.
constexpr int kWarnFigures = 12;

Input WarningInput(Feed &f, int which, bool snapshot)
{
    Input in;
    switch (which) {
    case kWarnFood:
        in.args[0] = Pick(f, {0, 0, 2, 2, 1, 3, -1, Wide(f)});
        if (!snapshot) {
            const int need = Pick(f, {f.Rnd(0, 4000), f.Rnd(0, 4000), f.Rnd(-9, 9), Wide(f)});
            Put32(f, kFoodNeeded, need);
            Put32(f, kFoodStock, Pick(f, {need / 2, Add(need / 2, 1), Add(need / 2, -1), f.Rnd(0, 4000), Wide(f)}));
            Put32(f, kCityPopulation, Population(f, 300));
        }
        break;
    case kWarnUnrest:
        if (!snapshot) {
            Put32(f, kUnrestLevel, f.Rnd(0, 9) ? f.Rnd(0x89, 0x90) : Wide(f));
        }
        {
            // Besides the levels, every size of number up to them alike (the game gives 0 .. 143).
            const int size = 1 << f.Rnd(0, 7);
            in.args[0] = Pick(f, {0x8e, 0x8f, 0x8f, 0, f.Rnd(0x88, 0x91), size + f.Rnd(0, size - 1), Wide(f)});
        }
        break;
    case kWarnHygiene: {
        int now = snapshot ? *f.At<s32>(kHygiene) : Pick(f, {f.Rnd(0, 110), f.Rnd(0, 110), f.Rnd(0, 30), 0, 9, 10, 19, 20,
                                                             f.Rnd(-30, 0), Wide(f)});
        if (!snapshot) {
            Put32(f, kHygiene, now);
            Put32(f, kCityPopulation, Population(f, 300));
        }
        in.args[0] = Pick(f, {now, Add(now, 1), Add(now, -1), Add(now, 10), Add(now, -10), f.Rnd(0, 110), Wide(f)});
        in.args[1] = Pick(f, {0, 0, 1, 1, 0x100, 0xff, 0x7fffff00, Wide(f)});
        break;
    }
    case kWarnPopularity:
        if (!snapshot) {
            const int now = Pick(f, {f.Rnd(-20, 120), f.Rnd(0, 49), f.Rnd(0, 49), f.Rnd(50, 110), 0, 49, 50, Wide(f)});
            Put32(f, kPopularity, now);
            Put32(f, kPopularityBefore, Pick(f, {now, Add(now, 10), Add(now, 10), Add(now, -10), Add(now, 25), f.Rnd(-20, 120),
                                                 Wide(f)}));
            if (!f.Rnd(0, 39)) {
                // The one way to warning number 0 (no warning is posted, the byte is still set): rising to -99 tens.
                Put32(f, kPopularity, f.Rnd(-999, -990));
                Put32(f, kPopularityBefore, f.Rnd(-1200, -1000));
            }
            Put32(f, kCityPopulation, Population(f, 0x15e));
            Put32(f, kPopularityReason, f.Rnd(0, 11) ? f.Rnd(0, 7) : Wide(f));
            // What the six reason checks read, each to answer either way.
            Put32(f, 0xfe96e8, Pick(f, {0, 100000, f.Rnd(0, 5000)}));            // reason 1: against the population
            Put32(f, 0xfe9654, Pick(f, {0, 4, 5, 10, 11, 17, 18, 25, 26, 40}));  // reason 2
            Put8(f, 0xfeb0db, f.Rnd(0, 5) ? 0 : 1);
            Put32(f, 0xfe6924, static_cast<s32>(g_warnPointers));                // reason 3: a list of no entries
            Put32(f, 0xfe691c, 0);
            Put32(f, 0xfe9690, 0);
            Put32(f, 0xf2a988, 0);
            Put32(f, 0xfe695c, Pick(f, {-3, -1, 0, 5}));
            Put32(f, 0xfe6934, static_cast<s32>(g_warnPointers + 0x10));         // reason 4: six entries 0 .. 5
            Put32(f, 0xfe6928, static_cast<s32>(g_warnPointers + 0x20));
            Put32(f, 0xfe692c, 6);
            for (int i = 0; i < 6; ++i) {
                *f.At<s32>(g_warnPointers + 0x20 + 4u * static_cast<DWORD>(i)) = i;
            }
            *f.At<s32>(g_warnPointers + 0x10) = f.Rnd(0, 5);
            f.Commit(g_warnPointers, 0x40);
            Put32(f, 0xfeb280, Pick(f, {0, 0, 1, 2, 3}));                        // reason 5
            Put32(f, 0xfe6a64, Pick(f, {0, 0, -1, 5}));
            const int crowded = f.Rnd(0, 1);                                     // reason 6
            Put32(f, 0xfe9578, crowded ? 2 : 0);
            Put32(f, 0xfe957c, 2);
            Put32(f, 0xfeb084, 0);
            Put32(f, 0xfeb3ec, 0);
            Put32(f, 0xfeb440, Pick(f, {0, 1, 3, 6, 9, 14}));
            Put32(f, 0xfeb444, 0);
            Put32(f, 0xfeb448, 0);
        }
        break;
    default: // kWarnEncounter
        if (snapshot) {
            // (A large number would read outside the image, where this program's own memory is: not the same in every
            // run. One of 0 or less reads nothing.)
            in.args[0] = f.Rnd(0, 20) ? f.Rnd(-1, 1999) : static_cast<int>(f.Bits() | 0x80000000u);
            in.args[1] = f.Rnd(0, 1999);
        }
        else {
            for (int i = 1; i <= kWarnFigures; ++i) {
                const DWORD record = static_cast<DWORD>(i) * kEncounterRecord;
                Put8(f, kEncounterType + record, static_cast<u8>(Pick(f, {0x43, 0x43, 0x44, 0x45, 0x45, 0x42, 0x46, 0})));
                Put8(f, kEncounterSubtype + record, static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 12) : f.Rnd(0, 255)));
            }
            in.args[0] = Pick(f, {f.Rnd(1, kWarnFigures), f.Rnd(1, kWarnFigures), f.Rnd(1, kWarnFigures), 0, -1,
                                  f.Rnd(-3, kWarnFigures + 3)});
            in.args[1] = Pick(f, {f.Rnd(1, kWarnFigures), f.Rnd(1, kWarnFigures), f.Rnd(0, kWarnFigures + 3)});
        }
        break;
    }
    return in;
}

void WarningSynthetic(Feed &f, int which, int n)
{
    if (!WarningState(f)) {
        return;
    }
    n *= f.Scale();
    for (int i = 0; i < n; ++i) {
        WarningSwitches(f);
        if (!f.Compare(WarningInput(f, which, false))) {
            return;
        }
    }
}

void WarningReal(Feed &f, int which, int n)
{
    for (int i = 0; i < n; ++i) {
        if (!f.Compare(WarningInput(f, which, true))) {
            return;
        }
    }
}

void WarnFoodSynthetic(Feed &f) { WarningSynthetic(f, kWarnFood, 6000); }
void WarnFoodReal(Feed &f) { WarningReal(f, kWarnFood, 40); }
void WarnUnrestSynthetic(Feed &f) { WarningSynthetic(f, kWarnUnrest, 6000); }
void WarnUnrestReal(Feed &f) { WarningReal(f, kWarnUnrest, 40); }
void WarnHygieneSynthetic(Feed &f) { WarningSynthetic(f, kWarnHygiene, 12000); }
void WarnHygieneReal(Feed &f) { WarningReal(f, kWarnHygiene, 200); }
void WarnPopularitySynthetic(Feed &f) { WarningSynthetic(f, kWarnPopularity, 30000); }
void WarnPopularityReal(Feed &f) { WarningReal(f, kWarnPopularity, 3); }
void WarnEncounterSynthetic(Feed &f) { WarningSynthetic(f, kWarnEncounter, 12000); }
void WarnEncounterReal(Feed &f) { WarningReal(f, kWarnEncounter, 2000); }

// --- the agora vendor's helpers (agora_vendor.cpp)

u8 *VendorFigure(Feed &f, int i) // from the record's start (kFigureRecords), not kFigures
{
    return f.At<u8>(kFigureRecords + static_cast<DWORD>(i) * kFigureSize);
}

std::vector<int> g_vendorStorages; // the storage buildings RandomVendorState made last
bool g_vendorWild = false;
constexpr int kVendorCarrierLow = 2000, kVendorCarrierHigh = 2999; // the buildings whose six slots name figures

// A slot word: a stock around the steps of 100 the counts compare with (every number is also a figure number of the
// array or just before it, for the release of a carrier, so that what it reads stays in the image).
s16 VendorStock(Feed &f)
{
    return static_cast<s16>(Pick(f, {0, 0, 1, 99, 100, 101, 199, 200, 300, 399, 400, 500, 600, 700, 799, 800, 1100,
                                     f.Rnd(0, 900), f.Rnd(-3, 1999), -1}));
}

// Random state for the vendor's helpers: every building's tile, size and slot words, the two counters; storage
// buildings 3000 .. 3999 with chains of 8 or 15 spaces (building_storage_amount); buildings 2000 .. 2999 whose six
// slots name figures (0 .. 1999; wild: -3 .. -1 and 2000 .. 2003 too); every figure's fields; the terrain grid's road
// bit 0x40 at one of four densities (none: no road for any size); the goods list the food total walks.
void RandomVendorState(Feed &f, bool wild)
{
    g_vendorWild = wild;
    g_vendorStorages.clear();
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        b[kBuildingByte3] = static_cast<u8>(f.Rnd(0, 2) ? f.Rnd(0, 6) : 0);
        Set<s16>(b, kBuildingX, static_cast<s16>(f.Rnd(3, 222)));
        Set<s16>(b, kBuildingY, static_cast<s16>(f.Rnd(3, 222)));
        Set<s16>(b, kBuildingType, static_cast<s16>(f.Rnd(0, 0x90)));
        Set<s16>(b, kBuildingNextPart, 0);
        for (DWORD at = 0x50; at <= 0x84; at += 2) {
            Set<s16>(b, at, VendorStock(f));
        }
        Set<s16>(b, kBuildingCounter74, static_cast<s16>(Pick(f, {0, 99, 100, 250, 399, 400, 800, f.Rnd(-500, 3000), 32767, -32768})));
        Set<s16>(b, kBuildingCounterDc, static_cast<s16>(Pick(f, {0, 99, 100, 250, 399, 400, 800, f.Rnd(-500, 3000), 32767, -32768})));
        b[kBuildingCarrierCount] = static_cast<u8>(f.Rnd(0, 255));
    }
    for (int i = kVendorCarrierLow; i <= kVendorCarrierHigh; ++i) {
        for (DWORD k = 0; k < 6; ++k) {
            int id = f.Rnd(0, 2) ? f.Rnd(1, 1999) : 0;
            if (wild && f.Rnd(0, 20) == 0) {
                id = f.Rnd(0, 1) ? f.Rnd(-3, -1) : f.Rnd(2000, 2003);
            }
            Set<s16>(Building(f, i), kBuildingStock56 + 2 * k, static_cast<s16>(id));
        }
    }
    // Storage buildings: a main one and its spaces, each holding one good (1 .. 8 or none) and a number of loads.
    int next = 3000;
    while (next < 3980) {
        const int main = next++;
        const s16 type = static_cast<s16>(Pick(f, {0x3a, 0x3b, 0x3d, 0x3e, 0x3a, 0x10}));
        Set<s16>(Building(f, main), kBuildingType, type);
        const int spaces = (type == 0x3d || type == 0x3e) ? 15 : 8;
        const int length = f.Rnd(0, 9) ? spaces : f.Rnd(0, spaces);
        int at = main;
        for (int s = 0; s < length; ++s) {
            Set<s16>(Building(f, at), kBuildingNextPart, static_cast<s16>(next));
            at = next++;
            u8 *b = Building(f, at);
            Set<u16>(b, kBuildingResource, static_cast<u16>(f.Rnd(0, 3) ? f.Rnd(1, 4) : f.Rnd(0, 8)));
            Set<s16>(b, kBuildingLoads, static_cast<s16>(Pick(f, {0, 50, 99, 100, 200, 300, 400, f.Rnd(0, 400)})));
        }
        Set<s16>(Building(f, at), kBuildingNextPart, 0);
        g_vendorStorages.push_back(main);
    }
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        g[kFigureRecState] = static_cast<u8>(Pick(f, {1, 1, 2, 2, 0, f.Rnd(0, 255)}));
        g[kFigureRecByte11] = static_cast<u8>(f.Rnd(0, 255));
        Set<s16>(g, kFigureRecX, static_cast<s16>(f.Rnd(-5, 230)));
        Set<s16>(g, kFigureRecY, static_cast<s16>(f.Rnd(-5, 230)));
        Set<s16>(g, kFigureRecDestX, static_cast<s16>(f.Rnd(-5, 230)));
        Set<s16>(g, kFigureRecDestY, static_cast<s16>(f.Rnd(-5, 230)));
        g[kFigureRecAction] = static_cast<u8>(f.Rnd(0, 20));
        Set<s16>(g, kFigureRecBuilding5e, static_cast<s16>(f.Rnd(0, 3999)));
        const int carried = f.Rnd(0, 5); // 5: nothing carried
        for (DWORD k = 0; k < 5; ++k) {
            const bool some = static_cast<int>(k) == carried || (carried < 5 && f.Rnd(0, 3) == 0);
            Set<s32>(g, kFigureRecCarried + 4 * k, some ? Pick(f, {1, 100, -1, f.Rnd(1, 1000)}) : 0);
        }
    }
    // The terrain: the road bit 0x40 on none, few, some or half of the tiles; now and then bit 4 with it (not a road
    // then). The road access function reads only these two bits when bit 8 is clear.
    const int density = Pick(f, {0, 0, 50, 8, 2});
    u32 *terrain = f.At<u32>(kTerrainGrid);
    for (DWORD t = 0; t < kTileGridSize; ++t) {
        terrain[t] = density != 0 && f.Rnd(0, density - 1) == 0 ? (f.Rnd(0, 9) ? 0x40u : 0x44u) : 0u;
    }
    *f.At<s32>(kMapStartOffset) = static_cast<s32>(kMapStart);
    // The goods the food total 0x40cac0 walks (good 0 and those past the table read slot -1).
    const int goods = f.Rnd(0, 4) ? f.Rnd(1, 12) : Pick(f, {0, -1, 22});
    *f.At<s32>(kGoodsCount) = goods;
    for (DWORD k = 0; k < 32; ++k) {
        *f.At<s32>(kGoodsList + k * 4) = f.Rnd(0, 3) ? f.Rnd(1, 8) : Pick(f, {0, 9, 22, 23, -1, f.Rnd(1, 22)});
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kTerrainGrid, kTileGridSize * 4);
    f.Commit(kMapStartOffset, 4);
    f.Commit(kGoodsCount, 4 + 32 * 4);
}

enum VendorHelper { kVendorGoTo, kVendorCarries, kVendorCounters, kVendorStorage, kVendorGranary, kVendorRelease };

// Whether vendor_release_carrier writes only declared bytes for this building on the state as it is: the figure it
// would let go is 0 .. 1999 (or there is none).
bool VendorReleaseInDomain(Feed &f, int building)
{
    for (DWORD k = 0; k < 6; ++k) {
        s16 id;
        std::memcpy(&id, Building(f, building) + kBuildingStock56 + 2 * k, 2);
        if (id == 0) {
            continue;
        }
        const DWORD state = kFigureRecords + static_cast<DWORD>(static_cast<s32>(id)) * kFigureSize + kFigureRecState;
        if (state < f.ImageBase() || state >= f.ImageBase() + f.ImageSize()) {
            return false; // read outside the image: the original faults, and so does ours
        }
        if (*f.At<u8>(state) != 2) {
            return id >= 0 && id < static_cast<int>(kFigureCount);
        }
    }
    return true;
}

// A building for the road access on a snapshot: its size one the original's table has (0 .. 6) and its tile on the
// grid, so that the tiles read stay in the image.
int VendorRoadBuilding(Feed &f)
{
    for (int tries = 0; tries < 40; ++tries) {
        const int b = f.Rnd(0, 3999);
        const u8 *p = Building(f, b);
        s16 x, y;
        std::memcpy(&x, p + kBuildingX, 2);
        std::memcpy(&y, p + kBuildingY, 2);
        if (p[kBuildingByte3] <= 6 && x >= 0 && x <= 227 && y >= 0 && y <= 227) {
            return b;
        }
    }
    return 0;
}

int VendorCarried(Feed &f)
{
    return Pick(f, {0, 0, 50, 100, 250, 399, 400, f.Rnd(-100, 1500), f.Rnd(0, 900), f.Rnd(1, 99), 0x7fffffff,
                    static_cast<int>(0x80000000u), SmallBucket(f, 11)});
}

Input VendorInput(Feed &f, int which)
{
    Input in;
    const bool snapshot = f.Snapshot();
    const int building = f.Rnd(0, 3) ? f.Rnd(0, 3999) : SmallBucket(f, 11) % 4000;
    switch (which) {
    case kVendorGoTo: {
        int figure = f.Rnd(0, 1999);
        if (!snapshot && g_vendorWild && f.Rnd(0, 20) == 0) {
            figure = f.Rnd(0, 1) ? f.Rnd(-3, -1) : f.Rnd(2000, 2003); // writes outside the declared fields
        }
        else if (f.Rnd(0, 9) == 0) {
            figure = SmallBucket(f, 10);
        }
        in.args[0] = figure;
        in.args[1] = snapshot ? VendorRoadBuilding(f) : building;
        in.inDomain = figure >= 0 && figure < static_cast<int>(kFigureCount);
        return in;
    }
    case kVendorCarries:
        in.args[0] = f.Rnd(0, 9) ? f.Rnd(0, 1999) : Pick(f, {SmallBucket(f, 10), f.Rnd(-3, 2003)});
        return in;
    case kVendorCounters:
    case kVendorStorage:
    case kVendorGranary: {
        // The arguments the original does not read get any number; the slot mostly one of the 20 the callers give.
        const int other = which == kVendorStorage && !snapshot && f.Rnd(0, 4)
                              ? g_vendorStorages[static_cast<size_t>(f.Rnd(0, static_cast<int>(g_vendorStorages.size()) - 1))]
                              : f.Rnd(0, 3999);
        const int good = f.Rnd(0, 9) ? f.Rnd(-1, 22) : Pick(f, {-1, 0, 23, 40});
        const int slot = f.Rnd(0, 4) ? f.Rnd(0, 19) : Pick(f, {-1, -2, 20, 21, 22, f.Rnd(-3, 25)});
        // The arguments these do not read: any 32 bits, or (half the time) a small number, as the game gives them
        // (every bucket of the game's ranges, up to 4095, gets its calls).
        const auto unread = [&f] { return f.Rnd(0, 1) ? static_cast<int>(f.Bits()) : SmallBucket(f, 12); };
        in.args[0] = which == kVendorStorage ? good : unread();
        in.args[1] = which == kVendorGranary ? good : unread();
        in.args[2] = building;
        in.args[3] = other;
        in.args[4] = VendorCarried(f);
        in.args[5] = slot;
        return in;
    }
    default: {
        const int b = !snapshot && f.Rnd(0, 3) ? f.Rnd(kVendorCarrierLow, kVendorCarrierHigh) : building;
        in.args[0] = b;
        in.inDomain = VendorReleaseInDomain(f, b);
        return in;
    }
    }
}

void VendorSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomVendorState(f, e % 4 == 3);
        for (int i = 0; i < perEpoch; ++i) {
            if (!f.Compare(VendorInput(f, which))) {
                return;
            }
        }
    }
}
void VendorReal(Feed &f, int which, int n)
{
    g_vendorWild = false;
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(VendorInput(f, which))) {
            return;
        }
    }
}
void VendorGoToSynthetic(Feed &f) { VendorSynthetic(f, kVendorGoTo, 8, 1500); }
void VendorGoToReal(Feed &f) { VendorReal(f, kVendorGoTo, 1500); }
void VendorCarriesSynthetic(Feed &f) { VendorSynthetic(f, kVendorCarries, 4, 2500); }
void VendorCarriesReal(Feed &f) { VendorReal(f, kVendorCarries, 1500); }
void VendorCountersSynthetic(Feed &f) { VendorSynthetic(f, kVendorCounters, 4, 5000); }
void VendorCountersReal(Feed &f) { VendorReal(f, kVendorCounters, 1500); }
void VendorStorageSynthetic(Feed &f) { VendorSynthetic(f, kVendorStorage, 4, 5000); }
void VendorStorageReal(Feed &f) { VendorReal(f, kVendorStorage, 1500); }
void VendorGranarySynthetic(Feed &f) { VendorSynthetic(f, kVendorGranary, 4, 5000); }
void VendorGranaryReal(Feed &f) { VendorReal(f, kVendorGranary, 1500); }
void VendorReleaseSynthetic(Feed &f) { VendorSynthetic(f, kVendorRelease, 8, 2500); }
void VendorReleaseReal(Feed &f) { VendorReal(f, kVendorRelease, 1500); }

// --- the trade caravan's and ship's helpers (trade_helpers.cpp)

// city_can_export_goods (0x5b92e0, still the original's) reads a dword per good there (0: the good may be exported).
constexpr DWORD kTradeExportBlocked = 0xfe94e0;
constexpr DWORD kTradeCityOpen = 0x02, kTradeCityFlag5 = 0x05, kTradeCity170 = 0x170, kTradeCity174 = 0x174,
                kTradeCityD4 = 0xd4, kTradeCityBuys = 0x18; // what it and its callees 0x42c9f0, 0x42c9c0 read
constexpr int kTradeStoreLow = 3000, kTradeDockLow = 2000, kTradeDockHigh = 2199, kTradePartLow = 2200,
              kTradePartHigh = 2299;

std::vector<int> g_tradeStores;  // the storage buildings (types 0x3d, 0x3e, sometimes others) of the last state
std::vector<int> g_tradeSpaces;  // their spaces
std::vector<int> g_tradeFigures; // the traders: figures of type 0x13 (caravan) or 0x14 (ship)

u8 *TradeFigure(Feed &f, int i)
{
    return f.At<u8>(kFigureRecords + static_cast<DWORD>(i) * kFigureSize);
}
template <typename T> T TradeGet(const u8 *p, DWORD at)
{
    T v;
    std::memcpy(&v, p + at, sizeof(T));
    return v;
}

// Random state for the trade helpers on the exe's own data: every building's fields they and their callees read
// (storage_refuses_goods, storage_add_goods and storage_remove_goods, building_main, building_storage_amount run as
// themselves); storage buildings 3000 .. 3979 with their chains of 8 or 15 spaces (sometimes shorter), each space
// holding a good and loads and naming its storage building (or, now and then, a part of type 0x3c in 2200 .. 2299 that
// leads to it) as its main one; docks 2000 .. 2199 leading to a storage building; the storage records (states, limits,
// the rotating bytes, now and then every good refused but 22); the trader records; the 22 foreign cities (the bytes
// the import and export questions read); the export blocks; the prices, the money, the ship's two dwords; the costs of
// kind 5; the figures (traders mostly); the terrain's road bit for the road access function. Storage records 0 .. 199
// and trader records 0 .. 99 only.
void RandomTradeState(Feed &f)
{
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        b[kBuildingState] = static_cast<u8>(Pick(f, {1, 1, 1, 0, 2}));
        Set<s16>(b, kBuildingX, static_cast<s16>(f.Rnd(3, 222)));
        Set<s16>(b, kBuildingY, static_cast<s16>(f.Rnd(3, 222)));
        Set<s32>(b, kBuildingMapOffset, f.Rnd(0, 51983));
        Set<s16>(b, kBuildingType, static_cast<s16>(Pick(f, {0, 0, 0x10, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f})));
        Set<u16>(b, kBuildingResource, static_cast<u16>(Pick(f, {0, f.Rnd(1, 22), f.Rnd(1, 8), 0x13})));
        Set<s16>(b, kBuildingWord20, static_cast<s16>(Pick(f, {1, 5, 0, -1})));
        Set<s16>(b, kBuildingRoadX, static_cast<s16>(f.Rnd(3, 222)));
        Set<s16>(b, kBuildingRoadY, static_cast<s16>(f.Rnd(3, 222)));
        Set<s16>(b, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 3) ? 0 : f.Rnd(1, 3999)));
        Set<s16>(b, kBuildingNextPart, 0);
        Set<s16>(b, kBuildingLoads, static_cast<s16>(Pick(f, {0, 0, 100, 200, 399, 400, f.Rnd(1, 400)})));
        Set<s16>(b, kBuildingWord40, static_cast<s16>(Pick(f, {0, 10, 20, f.Rnd(-5, 60), f.Rnd(1, 30)})));
        Set<u16>(b, kBuildingWord4a, static_cast<u16>(f.Rnd(0, 15) ? 0 : 1));
        b[kBuildingHasRoad] = static_cast<u8>(Pick(f, {1, 1, 0, 2}));
        b[kBuildingFacing] = static_cast<u8>(f.Rnd(0, 4));
        b[kBuildingStorageRecord] = static_cast<u8>(f.Rnd(0, 199));
        b[kBuildingByteDa] = static_cast<u8>(Pick(f, {0, 0, 0, 1}));
    }
    g_tradeStores.clear();
    g_tradeSpaces.clear();
    int next = kTradeStoreLow;
    while (next < 3980) {
        const int main = next++;
        u8 *m = Building(f, main);
        const s16 type = static_cast<s16>(Pick(f, {0x3d, 0x3e, 0x3d, 0x3e, 0x3a, 0x10}));
        Set<s16>(m, kBuildingType, type);
        Set<s16>(m, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 3) ? 0 : f.Rnd(1, 3999)));
        m[kBuildingState] = static_cast<u8>(f.Rnd(0, 5) ? 1 : 0);
        const int spaces = (type == 0x3d || type == 0x3e) ? 15 : 8;
        const int length = f.Rnd(0, 5) ? spaces : f.Rnd(0, spaces);
        int at = main;
        for (int s = 0; s < length && next < 4000; ++s) {
            Set<s16>(Building(f, at), kBuildingNextPart, static_cast<s16>(next));
            at = next++;
            u8 *c = Building(f, at);
            Set<s16>(c, kBuildingPrevPart, static_cast<s16>(f.Rnd(0, 7) ? main : f.Rnd(kTradePartLow, kTradePartHigh)));
            Set<s16>(c, kBuildingType, 0);
            g_tradeSpaces.push_back(at);
        }
        Set<s16>(Building(f, at), kBuildingNextPart, 0); // (the walks then read building 0, whose +0x3a is 0)
        g_tradeStores.push_back(main);
    }
    const auto anyStore = [&f] {
        return g_tradeStores[static_cast<size_t>(f.Rnd(0, static_cast<int>(g_tradeStores.size()) - 1))];
    };
    for (int i = kTradeDockLow; i <= kTradeDockHigh; ++i) {
        Set<s16>(Building(f, i), kBuildingNextPart, static_cast<s16>(anyStore()));
    }
    for (int i = kTradePartLow; i <= kTradePartHigh; ++i) {
        Set<s16>(Building(f, i), kBuildingType, 0x3c);
        Set<s16>(Building(f, i), kBuildingPrevPart, 0);
        Set<s16>(Building(f, i), kBuildingNextPart, static_cast<s16>(anyStore()));
    }
    Set<s16>(Building(f, 0), kBuildingNextPart, 0);
    for (int r = 0; r < static_cast<int>(kStorageCount); ++r) {
        u8 *rec = f.At<u8>(kStorages + static_cast<DWORD>(r) * kStorageSize);
        const bool only22 = f.Rnd(0, 7) == 0; // every good refused but 22
        for (DWORD g = 0; g <= 35; ++g) {
            rec[kStorageGoodState + g] = static_cast<u8>(Pick(f, {0, 2, 1, 3}));
        }
        for (DWORD g = 0; g <= 40; ++g) {
            Set<s16>(rec, kStorageGoodLimit + 2 * g, static_cast<s16>(Pick(f, {0, 100, 300, 800, 3200, 6000, f.Rnd(-5, 2000)})));
            rec[kStorageGoodStateWide + g] = static_cast<u8>(only22 && g != 22 ? 6 : Pick(f, {5, 7, 6, 8, 0, 5, 7}));
        }
        rec[kStorageEmptyAll] = static_cast<u8>(Pick(f, {0, 0, 0, 1}));
        rec[kStorageImportGood] = static_cast<u8>(Pick(f, {f.Rnd(1, 22), f.Rnd(0, 255), 22, 0xff, 0, 0x13}));
        rec[kStorageImportGood2] = static_cast<u8>(Pick(f, {f.Rnd(1, 22), f.Rnd(0, 255), 22, 0xff, 0, 0x12, 0x12}));
        rec[kStorageExportGood] = static_cast<u8>(Pick(f, {f.Rnd(1, 22), f.Rnd(0, 255), 22, 0xff, 0}));
    }
    // Now and then a storage building whose record's byte +0x30 is 0xff (moved on to good 0), good 0 sold (state 7)
    // and loads in an empty space: buying a load then asks about good 0 (building_storage_amount counts no space for
    // good 0, so that good is never bought).
    for (const int main : g_tradeStores) {
        if (f.Rnd(0, 7) != 0) {
            continue;
        }
        u8 *rec = f.At<u8>(kStorages + static_cast<DWORD>(Building(f, main)[kBuildingStorageRecord]) * kStorageSize);
        rec[kStorageExportGood] = 0xff;
        rec[kStorageGoodStateWide] = 7;
        const s16 space = TradeGet<s16>(Building(f, main), kBuildingNextPart);
        if (space > 0) {
            Set<u16>(Building(f, space), kBuildingResource, 0);
            Set<s16>(Building(f, space), kBuildingLoads, static_cast<s16>(Pick(f, {100, 200, 400})));
        }
    }
    u8 *traders = f.At<u8>(kTraders);
    for (DWORD i = 0; i < kTraderCount * kTraderSize; ++i) {
        traders[i] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 4) : f.Rnd(0, 255));
    }
    for (DWORD c = 0; c < kEmpireCityCount; ++c) {
        u8 *rec = f.At<u8>(kEmpireCities + c * kEmpireCitySize);
        rec[kTradeCityOpen] = static_cast<u8>(Pick(f, {1, 2, 3, 4, 1, 2, 0, 5, 6}));
        rec[kTradeCityFlag5] = static_cast<u8>(Pick(f, {1, 1, 1, 0}));
        Set<s32>(rec, kTradeCity170, Pick(f, {1, 1, 1, 0}));
        rec[kTradeCity174] = static_cast<u8>(Pick(f, {0, 0, 0, 4, 3}));
        Set<s32>(rec, kTradeCityD4, Pick(f, {0, 2, 2, 1}));
        for (DWORD g = 0; g < 23; ++g) {
            rec[kTradeCityBuys + g] = static_cast<u8>(Pick(f, {0, 1, 1}));
            rec[kEmpireCityImports + g] = static_cast<u8>(Pick(f, {0, 1, 1}));
            rec[kEmpireCityQuota + g] = static_cast<u8>(Pick(f, {0, 5, 10, 255, f.Rnd(0, 255)}));
            rec[kEmpireCityTraded + g] = static_cast<u8>(Pick(f, {0, 5, 9, 10, 255, f.Rnd(0, 255)}));
        }
    }
    for (DWORD g = 0; g < 23; ++g) {
        *f.At<s32>(kTradeExportBlocked + 4 * g) = f.Rnd(0, 4) ? 0 : 1;
    }
    for (DWORD g = 0; g < 36; ++g) {
        *f.At<s32>(kGoodsPrice + 4 * g) = Pick(f, {0, 20, 100, f.Rnd(-50, 500)});
    }
    *f.At<s32>(kTreasury) = Pick(f, {-2001, -2000, -1999, 0, 5000, -3000, f.Rnd(-5000, 5000)});
    *f.At<s32>(kExportIncome) = f.Rnd(-100, 100);
    *f.At<s32>(kImportExpense) = f.Rnd(-100, 100);
    *f.At<s32>(kShipTradeOn) = Pick(f, {1, 1, 1, 0, -1, 7});
    *f.At<s32>(kShipImportGood) = Pick(f, {f.Rnd(1, 22), 22, 0, -5, 30});
    for (DWORD t = 0; t <= 0x90; ++t) { // building_cost (type, 5): the table's entry of kind 5
        *f.At<s32>(kCostTable + (5 + t * 10) * 4) = Pick(f, {0, -3, 20, 50, f.Rnd(1, 300), f.Rnd(1, 40)});
    }
    for (DWORD k = 0; k < 2 * kTradeGoods; ++k) {
        *f.At<u32>(kImportable + 4 * k) = f.Bits(); // the two arrays are next to each other
    }
    g_tradeFigures.clear();
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = TradeFigure(f, i);
        const int kind = f.Rnd(0, 5) ? Pick(f, {0x13, 0x14}) : f.Rnd(0, 0x40);
        g[kFigureRecType] = static_cast<u8>(kind);
        const int building = kind == 0x14 && f.Rnd(0, 5) ? f.Rnd(kTradeDockLow, kTradeDockHigh)
                             : f.Rnd(0, 5)              ? anyStore()
                                                        : f.Rnd(0, 3999);
        Set<s16>(g, kFigureRecBuilding5e, static_cast<s16>(building));
        g[kFigureRecCity] = static_cast<u8>(Pick(f, {0, 1, 2, f.Rnd(0, 21)}));
        g[kFigureRecBought] = static_cast<u8>(Pick(f, {0, 7, 8, 11, 12, 13, f.Rnd(0, 255)}));
        Set<s16>(g, kFigureRecSold, static_cast<s16>(Pick(f, {0, 7, 8, 11, 12, -1, f.Rnd(-30, 30)})));
        g[kFigureRecTrader] = static_cast<u8>(f.Rnd(0, static_cast<int>(kTraderCount) - 1));
        if (kind == 0x13 || kind == 0x14) {
            g_tradeFigures.push_back(i);
        }
    }
    // The road bit 0x40 on none, few, some or half of the tiles (as for the vendor's helpers).
    const int density = Pick(f, {0, 0, 50, 8, 2});
    u32 *terrain = f.At<u32>(kTerrainGrid);
    for (DWORD t = 0; t < kTileGridSize; ++t) {
        terrain[t] = density != 0 && f.Rnd(0, density - 1) == 0 ? (f.Rnd(0, 9) ? 0x40u : 0x44u) : 0u;
    }
    *f.At<s32>(kMapStartOffset) = static_cast<s32>(kMapStart);
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kStorages, kStorageCount * kStorageSize);
    f.Commit(kTraders, kTraderCount * kTraderSize);
    f.Commit(kEmpireCities, kEmpireCityCount * kEmpireCitySize);
    f.Commit(kTradeExportBlocked, 23 * 4);
    f.Commit(kGoodsPrice, 36 * 4);
    f.Commit(kTreasury, 4);
    f.Commit(kExportIncome, 4);
    f.Commit(kImportExpense, 4);
    f.Commit(kShipTradeOn, 4);
    f.Commit(kShipImportGood, 4);
    f.Commit(kCostTable, (5 + 0x90 * 10 + 1) * 4);
    f.Commit(kImportable, 2 * kTradeGoods * 4);
    f.Commit(kTerrainGrid, kTileGridSize * 4);
    f.Commit(kMapStartOffset, 4);
}

// The traders and storage buildings of a snapshot, as the game left them.
void SnapshotTrade(Feed &f)
{
    g_tradeStores.clear();
    g_tradeSpaces.clear();
    g_tradeFigures.clear();
    for (int i = 1; i < static_cast<int>(kBuildingCount); ++i) {
        const s16 type = TradeGet<s16>(Building(f, i), kBuildingType);
        if (type != 0x3d && type != 0x3e) {
            continue;
        }
        g_tradeStores.push_back(i);
        s16 at = TradeGet<s16>(Building(f, i), kBuildingNextPart);
        for (int j = 0; j < 15 && at > 0 && at < static_cast<int>(kBuildingCount); ++j) {
            g_tradeSpaces.push_back(at);
            at = TradeGet<s16>(Building(f, at), kBuildingNextPart);
        }
    }
    for (int i = 1; i < static_cast<int>(kFigureCount); ++i) {
        const u8 kind = TradeFigure(f, i)[kFigureRecType];
        if (kind == 0x13 || kind == 0x14) {
            g_tradeFigures.push_back(i);
        }
    }
}

enum TradeHelper {
    kTradeQuota, kTradeSellTo, kTradeImport, kTradeBuyFrom, kTradeBuyOne, kTradeSellInto, kTradeSellOne, kTradePay,
    kTradeSold, kTradeBought, kTradeCaravan, kTradeShip
};

int TradeFrom(Feed &f, const std::vector<int> &v, int lo, int hi)
{
    return !v.empty() && f.Rnd(0, 4) ? v[static_cast<size_t>(f.Rnd(0, static_cast<int>(v.size()) - 1))] : f.Rnd(lo, hi);
}
// A storage building whose record number is one of the 200 records (the declared memory holds then).
bool TradeStorageOk(Feed &f, int b)
{
    return b >= 0 && b < static_cast<int>(kBuildingCount) && Building(f, b)[kBuildingStorageRecord] < kStorageCount;
}

Input TradeInput(Feed &f, int which)
{
    Input in;
    // For the two whose game ranges start low, one in sixteen a small figure number (0 .. 15), so that the low buckets
    // get their calls; the others' inputs stay as they were (no random number taken for it).
    const bool lowFigures = which == kTradeQuota || which == kTradeBought;
    const int figure = lowFigures && f.Rnd(0, 15) == 0 ? SmallBucket(f, 4) : TradeFrom(f, g_tradeFigures, 0, 1999);
    const int store = TradeFrom(f, g_tradeStores, 0, 3999);
    const int own = TradeFigure(f, figure)[kFigureRecCity];
    const int city = Pick(f, {own, own, 0, 1, f.Rnd(0, 21)});
    const int good = Pick(f, {f.Rnd(1, 22), f.Rnd(1, 22), 0x13, 0, 22, f.Rnd(0, 22)});
    switch (which) {
    case kTradeQuota:
        in.args[0] = f.Rnd(0, 2) ? TradeFrom(f, g_tradeSpaces, 0, 3999) : store;
        in.args[1] = figure;
        in.args[2] = good;
        in.args[3] = Pick(f, {7, 5});
        in.args[4] = f.Rnd(0, 3) ? 0 : static_cast<int>(f.Bits());
        return in;
    case kTradeSellTo:
        in.args[0] = figure;
        in.args[1] = f.Rnd(0, 2) ? store : TradeFrom(f, g_tradeSpaces, 0, 3999);
        in.args[2] = good;
        in.args[3] = city;
        return in;
    case kTradeImport:
        in.args[0] = f.Rnd(0, 9) ? f.Rnd(0, 21) : f.Rnd(22, 40);
        in.args[1] = f.Rnd(0, 5) ? f.Rnd(0, 22) : Pick(f, {-1, 23, 40, -5});
        return in;
    case kTradeBuyFrom:
    case kTradeSellInto:
        in.args[0] = figure;
        in.args[1] = store;
        in.args[2] = city;
        in.inDomain = which == kTradeBuyFrom || TradeStorageOk(f, store);
        return in;
    case kTradeBuyOne:
    case kTradeSellOne:
        in.args[0] = store;
        in.args[1] = city;
        in.inDomain = TradeStorageOk(f, store);
        return in;
    case kTradePay:
        // Any 32 bits, or (half the time) an amount as the game gives them, up to 4095 (every bucket gets its calls).
        in.args[0] = f.Rnd(0, 1) ? static_cast<int>(f.Bits()) : SmallBucket(f, 12);
        in.args[1] = f.Rnd(0, 35);
        return in;
    case kTradeSold:
    case kTradeBought:
        in.args[0] = figure;
        in.args[1] = f.Rnd(0, 35);
        in.inDomain = TradeFigure(f, figure)[kFigureRecTrader] < kTraderCount;
        return in;
    default: {
        // The callers pass two words of the figure (the original reads neither) and its own city byte; the city
        // argument is sometimes another here.
        in.args[0] = figure;
        // Unread, so now and then a small number instead (the game's tile words: every bucket up to 255 gets calls).
        in.args[1] = f.Rnd(0, 3) ? TradeGet<s16>(TradeFigure(f, figure), kFigureRecX) : SmallBucket(f, 8);
        in.args[2] = f.Rnd(0, 3) ? TradeGet<s16>(TradeFigure(f, figure), kFigureRecY) : SmallBucket(f, 8);
        in.args[3] = f.Rnd(0, 4) ? own : city;
        in.args[4] = f.Rnd(0, 5) ? 0 : static_cast<int>(f.Bits());
        const int b = TradeGet<s16>(TradeFigure(f, figure), kFigureRecBuilding5e);
        if (which == kTradeCaravan) {
            in.inDomain = TradeStorageOk(f, b);
        }
        else {
            in.inDomain = b >= 0 && b < static_cast<int>(kBuildingCount) &&
                          TradeStorageOk(f, TradeGet<s16>(Building(f, b), kBuildingNextPart));
        }
        return in;
    }
    }
}

void TradeSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    ImageTables(f);
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomTradeState(f);
        for (int i = 0; i < perEpoch; ++i) {
            if (!f.Compare(TradeInput(f, which))) {
                return;
            }
        }
    }
}
void TradeReal(Feed &f, int which, int n)
{
    ImageTables(f);
    SnapshotTrade(f);
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(TradeInput(f, which))) {
            return;
        }
    }
}
void TradeQuotaSynthetic(Feed &f) { TradeSynthetic(f, kTradeQuota, 4, 4000); }
void TradeQuotaReal(Feed &f) { TradeReal(f, kTradeQuota, 1500); }
void TradeSellToSynthetic(Feed &f) { TradeSynthetic(f, kTradeSellTo, 4, 4000); }
void TradeSellToReal(Feed &f) { TradeReal(f, kTradeSellTo, 1500); }
void TradeImportSynthetic(Feed &f) { TradeSynthetic(f, kTradeImport, 8, 1500); }
void TradeImportReal(Feed &f) { TradeReal(f, kTradeImport, 1500); }
void TradeBuyFromSynthetic(Feed &f) { TradeSynthetic(f, kTradeBuyFrom, 8, 3000); }
void TradeBuyFromReal(Feed &f) { TradeReal(f, kTradeBuyFrom, 1500); }
void TradeBuyOneSynthetic(Feed &f) { TradeSynthetic(f, kTradeBuyOne, 8, 3000); }
void TradeBuyOneReal(Feed &f) { TradeReal(f, kTradeBuyOne, 1500); }
void TradeSellIntoSynthetic(Feed &f) { TradeSynthetic(f, kTradeSellInto, 8, 3000); }
void TradeSellIntoReal(Feed &f) { TradeReal(f, kTradeSellInto, 1500); }
void TradeSellOneSynthetic(Feed &f) { TradeSynthetic(f, kTradeSellOne, 16, 3000); }
void TradeSellOneReal(Feed &f) { TradeReal(f, kTradeSellOne, 1500); }
void TradePaySynthetic(Feed &f) { TradeSynthetic(f, kTradePay, 2, 1500); }
void TradePayReal(Feed &f) { TradeReal(f, kTradePay, 500); }
void TradeSoldSynthetic(Feed &f) { TradeSynthetic(f, kTradeSold, 2, 1500); }
void TradeSoldReal(Feed &f) { TradeReal(f, kTradeSold, 500); }
void TradeBoughtSynthetic(Feed &f) { TradeSynthetic(f, kTradeBought, 2, 1500); }
void TradeBoughtReal(Feed &f) { TradeReal(f, kTradeBought, 500); }
void TradeCaravanSynthetic(Feed &f) { TradeSynthetic(f, kTradeCaravan, 8, 3000); }
void TradeCaravanReal(Feed &f) { TradeReal(f, kTradeCaravan, 1500); }
// The ship's own states: those of the others, then half of the docks led to a storage building whose chain of spaces
// ends before the 15th (so that the walk ends on building 0 and the test of the last space walked to fails), and
// ship trade on in three epochs of four. The other trade functions keep their states as they are.
void ShipShortChains(Feed &f)
{
    std::vector<int> shortStores;
    for (const int main : g_tradeStores) {
        const s16 type = TradeGet<s16>(Building(f, main), kBuildingType);
        if (type != 0x3d && type != 0x3e) {
            continue;
        }
        int length = 0;
        for (s16 at = TradeGet<s16>(Building(f, main), kBuildingNextPart);
             at > 0 && at < static_cast<s16>(kBuildingCount) && length < 15;
             at = TradeGet<s16>(Building(f, at), kBuildingNextPart)) {
            ++length;
        }
        if (length < 15) {
            shortStores.push_back(main);
        }
    }
    if (!shortStores.empty()) {
        for (int i = kTradeDockLow; i <= kTradeDockHigh; ++i) {
            if (f.Rnd(0, 1) == 0) {
                const int s = shortStores[static_cast<size_t>(f.Rnd(0, static_cast<int>(shortStores.size()) - 1))];
                Set<s16>(Building(f, i), kBuildingNextPart, static_cast<s16>(s));
            }
        }
    }
    if (f.Rnd(0, 3) != 0) {
        *f.At<s32>(kShipTradeOn) = 1;
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kShipTradeOn, 4);
}
void TradeShipSynthetic(Feed &f)
{
    ImageTables(f);
    for (int e = 0; e < 8 * f.Scale(); ++e) {
        RandomTradeState(f);
        ShipShortChains(f);
        for (int i = 0; i < 3000; ++i) {
            if (!f.Compare(TradeInput(f, kTradeShip))) {
                return;
            }
        }
    }
    // Ship trade off (0 and below: the function's first side, 0x5ba3ae), every time whatever the random states gave
    // (the quick run has too few states to be sure of one); then a state with it on again for what runs after.
    for (const s32 off : {0, -1}) {
        RandomTradeState(f);
        ShipShortChains(f);
        *f.At<s32>(kShipTradeOn) = off;
        f.Commit(kShipTradeOn, 4);
        for (int i = 0; i < 20; ++i) {
            if (!f.Compare(TradeInput(f, kTradeShip))) {
                return;
            }
        }
    }
    RandomTradeState(f);
    ShipShortChains(f);
    *f.At<s32>(kShipTradeOn) = 1;
    f.Commit(kShipTradeOn, 4);
}
void TradeShipReal(Feed &f) { TradeReal(f, kTradeShip, 1500); }

// --- helpers of single kinds of figure (figure_errands.cpp)

// The byte grid that 0x4a3a70 (under the sentry's 0x4a3a20) looks for a 0 in, by a tile's grid offset.
constexpr DWORD kErrandWallGrid = 0x1039d10;
constexpr int kErrandMap = 226; // the corpus's maps: 226 x 226 tiles from offset 229
constexpr int kErrandRuinListMax = 400;
constexpr int kErrandStoreLow = 3000, kErrandFlatLow = 2000, kErrandFlatHigh = 2099; // storage, type-0x39 buildings

enum ErrandHelper {
    kErrandRuin, kErrandIdle, kErrandSentry, kErrandAnimal, kErrandStorage, kErrandHouse, kErrandHomeless,
    kErrandAmbient, kErrandFire
};

std::vector<int> g_errandBusy;  // figures of kind 8 busy with a fire (action 10 or 11) in the last state
std::vector<int> g_errandMains; // the storage buildings of the last state
bool g_errandWild = false;

s16 ErrandGet16(const u8 *p, DWORD at)
{
    s16 v;
    std::memcpy(&v, p + at, 2);
    return v;
}
s32 ErrandGet32(const u8 *p, DWORD at)
{
    s32 v;
    std::memcpy(&v, p + at, 4);
    return v;
}
// A coordinate of a building: mostly on the map, often at its edges, sometimes just off it.
int ErrandCoordinate(Feed &f)
{
    return Pick(f, {f.Rnd(0, kErrandMap - 1), f.Rnd(0, kErrandMap - 1), f.Rnd(0, 8), f.Rnd(kErrandMap - 9, kErrandMap - 1),
                    f.Rnd(-3, -1), f.Rnd(kErrandMap, kErrandMap + 3)});
}
// One in `rate` is true.
bool ErrandOneIn(Feed &f, int rate)
{
    return f.Rnd(0, rate - 1) == 0;
}

// Whether figure i is an animal the priest's first pass (or, with second, its second pass) takes, read as the
// original reads it (its claimer's kind included).
bool ErrandAnimal(Feed &f, int i, bool second)
{
    const u8 *g = VendorFigure(f, i);
    if (g[kFigureRecState] != 1 || g[kFigureRecAction] == 4) {
        return false;
    }
    const u8 kind = g[kFigureRecType];
    const bool kindOk = second ? (kind == 0x4c && g[kFigureRecByte0b] == 3)
                               : (kind == 0x31 || kind == 0x32 || (kind == 0x4c && g[kFigureRecByte0b] == 2));
    if (!kindOk) {
        return false;
    }
    const s32 claim = ErrandGet32(g, kFigureRecClaim);
    return claim == 0 || VendorFigure(f, claim)[kFigureRecType] != 0x41;
}

// Random state for the nine helpers on the exe's own data: every building's fields they read (state, tile, type, the
// house and ruin tests, the ruin's figure, the sentry's direction, the words +0x38, +0x4a, +0x56), storage buildings
// 3000 .. 3979 with chains of 8 or 15 spaces (building_storage_amount runs as itself), type-0x39 buildings 2000 ..
// 2099; every figure's fields (kinds and actions around the ones tested, claims, homes); the storage records' building
// words and the goods the priest leaves out; the ruin list and its count; the highest building in use; the map's size
// and the sentry's grid at one of four densities of free tiles; the counters. The animals come in three modes: mixed,
// none for the first pass, none at all. In the domain (wild false) every building number is 0 .. 3999 and every figure
// number a building names 0 .. 1999; wild gives a few just outside (still inside the image).
void RandomErrandState(Feed &f, bool wild)
{
    g_errandWild = wild;
    g_errandBusy.clear();
    g_errandMains.clear();
    const int fail = Pick(f, {3, 6, 20}); // one in `fail` fails each test of a house or a ruin
    const int animals = Pick(f, {0, 0, 1, 2});
    // Figures first (the ruins name the busy ones).
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        g[kFigureRecState] = static_cast<u8>(Pick(f, {1, 1, 1, 0, 2}));
        g[kFigureRecAction] = static_cast<u8>(Pick(f, {f.Rnd(0, 20), f.Rnd(0, 20), 4, 10, 11, 8, 9, 255}));
        const int roll = f.Rnd(0, 99);
        int kind = roll < 1 ? 0x31 : roll < 2 ? 0x32 : roll < 5 ? 0x4c : roll < 15 ? 8 : roll < 17 ? 0x41 : f.Rnd(0, 0x50);
        if (animals != 0 && (kind == 0x31 || kind == 0x32)) {
            kind = 0x33;
        }
        g[kFigureRecType] = static_cast<u8>(kind);
        g[kFigureRecByte0b] = static_cast<u8>(Pick(f, {2, 3, 2, 3, f.Rnd(0, 5), f.Rnd(0, 255)}));
        g[kFigureRecByte0c] = static_cast<u8>(f.Rnd(0, 255));
        Set<s16>(g, kFigureRecTileX, static_cast<s16>(Pick(f, {ErrandCoordinate(f), f.Rnd(-5, 230)})));
        Set<s16>(g, kFigureRecTileY, static_cast<s16>(Pick(f, {ErrandCoordinate(f), f.Rnd(-5, 230)})));
        int home = f.Rnd(0, 3999);
        int building = f.Rnd(0, 3999);
        if (wild && ErrandOneIn(f, 30)) {
            home = f.Rnd(-3, -1);
            building = Pick(f, {f.Rnd(-3, -1), f.Rnd(4000, 4003)});
        }
        Set<s16>(g, kFigureRecHome, static_cast<s16>(home));
        Set<s16>(g, kFigureRecBuilding5e, static_cast<s16>(building));
    }
    // A claimer of kind 0x41 and two busy fire figures always exist.
    VendorFigure(f, 1999)[kFigureRecType] = 0x41;
    for (int i = 1; i <= 2; ++i) {
        VendorFigure(f, i)[kFigureRecType] = 8;
        VendorFigure(f, i)[kFigureRecAction] = static_cast<u8>(9 + i);
    }
    std::vector<int> claimers;
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        const u8 *g = VendorFigure(f, i);
        if (g[kFigureRecType] == 0x41) {
            claimers.push_back(i);
        }
        if (g[kFigureRecType] == 8 && (g[kFigureRecAction] == 10 || g[kFigureRecAction] == 11)) {
            g_errandBusy.push_back(i);
        }
    }
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        int claim = Pick(f, {0, 0, 0, claimers[static_cast<size_t>(f.Rnd(0, static_cast<int>(claimers.size()) - 1))],
                             f.Rnd(1, 1999)});
        if (wild && ErrandOneIn(f, 50)) {
            claim = Pick(f, {f.Rnd(-3, -1), f.Rnd(2000, 2003)});
        }
        Set<s32>(VendorFigure(f, i), kFigureRecClaim, claim);
    }
    // Mode 1: no animal for the first pass; mode 2: none for either (each one spoiled by one of the tests).
    if (animals != 0) {
        for (int i = 1; i < static_cast<int>(kFigureCount); ++i) {
            while (ErrandAnimal(f, i, false) || (animals == 2 && ErrandAnimal(f, i, true))) {
                u8 *g = VendorFigure(f, i);
                switch (f.Rnd(0, 3)) {
                case 0: g[kFigureRecState] = 2; break;
                case 1: g[kFigureRecAction] = 4; break;
                case 2: Set<s32>(g, kFigureRecClaim, claimers[0]); break;
                default: g[kFigureRecByte0b] = 5; break;
                }
            }
        }
    }
    // Buildings.
    const int occupied = Pick(f, {0, 1, 2}); // the ruins' figures: none, some, all busy ones
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        b[kBuildingState] = static_cast<u8>(ErrandOneIn(f, fail) ? Pick(f, {0, 2, 4, 4}) : 1);
        b[kBuildingByte5] = static_cast<u8>(ErrandOneIn(f, fail) ? 0 : Pick(f, {1, 2, f.Rnd(1, 255)}));
        Set<s16>(b, kBuildingX, static_cast<s16>(ErrandCoordinate(f)));
        Set<s16>(b, kBuildingY, static_cast<s16>(ErrandCoordinate(f)));
        Set<s16>(b, kBuildingType, static_cast<s16>(Pick(f, {0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x38, 0x3f, 0x40, f.Rnd(0, 0x90),
                                                             f.Rnd(0, 0x90), f.Rnd(0, 0xffff)})));
        Set<s16>(b, kBuildingWord1e, static_cast<s16>(ErrandOneIn(f, fail) ? Pick(f, {0, -1, -32768}) : Pick(f, {1, 5, f.Rnd(1, 32767)})));
        Set<s16>(b, kBuildingWord20, static_cast<s16>(ErrandOneIn(f, fail) ? Pick(f, {0, -1, -32768}) : Pick(f, {1, 5, f.Rnd(1, 32767)})));
        Set<s16>(b, kBuildingWord2e, static_cast<s16>(ErrandOneIn(f, fail) ? Pick(f, {1, -1, f.Rnd(1, 3000)}) : 0));
        int figure = 0;
        if (occupied == 2 || (occupied == 1 && f.Rnd(0, 1))) {
            figure = f.Rnd(0, 3) ? g_errandBusy[static_cast<size_t>(f.Rnd(0, static_cast<int>(g_errandBusy.size()) - 1))]
                                 : (occupied == 2 ? g_errandBusy[0] : f.Rnd(1, 1999));
        }
        if (wild && ErrandOneIn(f, 40)) {
            figure = Pick(f, {f.Rnd(-3, -1), f.Rnd(2000, 2003)});
        }
        Set<s16>(b, kBuildingFigure30, static_cast<s16>(figure));
        b[kBuildingPatrolDir] = static_cast<u8>(Pick(f, {0, 2, 4, 6, 0, 2, 4, 6, 1, 3, 5, 7, 0xfe, 0xff, f.Rnd(0, 255)}));
        Set<s16>(b, kBuildingPrevPart, static_cast<s16>(ErrandOneIn(f, fail) ? f.Rnd(1, 3999) : 0));
        Set<s16>(b, kBuildingWord4a, static_cast<s16>(ErrandOneIn(f, fail) ? 0 : Pick(f, {1, 3, f.Rnd(1, 32767)})));
        Set<s16>(b, kBuildingStock56, static_cast<s16>(Pick(f, {0, 2800, 2801, f.Rnd(0, 3200), 3200, -100, 32767, -32768})));
        b[kBuildingByteCd] = static_cast<u8>(ErrandOneIn(f, fail) ? f.Rnd(1, 255) : 0);
        Set<s16>(b, kBuildingNextPart, 0);
    }
    // Type-0x39 buildings, and in the mode where nothing reaches 400 their word +0x56 above 2800.
    const int goodsMode = Pick(f, {0, 1, 1, 2}); // the left-out goods: all, some, none
    for (int i = kErrandFlatLow; i <= kErrandFlatHigh; ++i) {
        Set<s16>(Building(f, i), kBuildingType, 0x39);
        if (goodsMode == 0) {
            Set<s16>(Building(f, i), kBuildingStock56, static_cast<s16>(f.Rnd(2801, 4000)));
        }
    }
    // Storage buildings: a main one and its spaces, each holding one good (1 .. 8 or another) and a number of loads.
    int next = kErrandStoreLow;
    while (next < 3980) {
        const int main = next++;
        const s16 type = static_cast<s16>(Pick(f, {0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3a, 0x3d, 0x10}));
        Set<s16>(Building(f, main), kBuildingType, type);
        const int spaces = (type == 0x3d || type == 0x3e) ? 15 : 8;
        const int length = f.Rnd(0, 9) ? spaces : f.Rnd(0, spaces);
        int at = main;
        for (int s = 0; s < length; ++s) {
            Set<s16>(Building(f, at), kBuildingNextPart, static_cast<s16>(next));
            at = next++;
            u8 *b = Building(f, at);
            Set<u16>(b, kBuildingResource, static_cast<u16>(f.Rnd(0, 3) ? f.Rnd(1, 8) : f.Rnd(0, 12)));
            Set<s16>(b, kBuildingLoads, static_cast<s16>(Pick(f, {0, 50, 99, 100, 200, 300, 400, f.Rnd(0, 400)})));
        }
        Set<s16>(Building(f, at), kBuildingNextPart, 0);
        g_errandMains.push_back(main);
    }
    // The storage records' buildings and the goods the priest leaves out.
    for (int r = 0; r < static_cast<int>(kStorageCount); ++r) {
        int b = Pick(f, {0, g_errandMains[static_cast<size_t>(f.Rnd(0, static_cast<int>(g_errandMains.size()) - 1))],
                         f.Rnd(kErrandFlatLow, kErrandFlatHigh), f.Rnd(0, 3999)});
        if (wild && ErrandOneIn(f, 30)) {
            b = f.Rnd(-3, -1);
        }
        Set<s16>(f.At<u8>(kStorages + static_cast<DWORD>(r) * kStorageSize), kStorageBuilding, static_cast<s16>(b));
    }
    for (DWORD g = 0; g <= 8; ++g) {
        *f.At<s32>(kPriestGoodSkip + 4 * g) = goodsMode == 0 ? Pick(f, {1, -1, f.Rnd(1, 99)})
                                              : goodsMode == 2 ? 0
                                                               : (f.Rnd(0, 1) ? 0 : Pick(f, {1, -1}));
    }
    // The ruins: the count (sometimes 0 or below) and the list (sometimes repeating a number).
    *f.At<s32>(kRuinCount) = Pick(f, {0, -1, 1, 2, f.Rnd(1, 10), f.Rnd(1, 100), f.Rnd(100, kErrandRuinListMax)});
    for (int k = 0; k < kErrandRuinListMax; ++k) {
        int id = Pick(f, {f.Rnd(1, 3999), f.Rnd(1, 40), f.Rnd(1, 3999), 0});
        if (wild && ErrandOneIn(f, 60)) {
            id = Pick(f, {f.Rnd(-3, -1), f.Rnd(4000, 4003)});
        }
        *f.At<s16>(kRuinList + 2 * static_cast<DWORD>(k)) = static_cast<s16>(id);
    }
    *f.At<s32>(kRuinDistance) = static_cast<s32>(f.Bits());
    *f.At<s32>(kRuinCountCopy) = static_cast<s32>(f.Bits());
    *f.At<s32>(kBuildingHighestIdInUse) = Pick(f, {f.Rnd(1, 3999), 3999, 0, -1, 1, 2, f.Rnd(1, 50)});
    // The map and the sentry's grid: no free tile, all free, one in 300 or one in 30.
    const int size = wild && ErrandOneIn(f, 4) ? f.Rnd(10, kErrandMap) : kErrandMap;
    *f.At<s32>(kMapWidth) = size;
    *f.At<s32>(kMapHeight) = wild && ErrandOneIn(f, 4) ? f.Rnd(10, kErrandMap) : size;
    *f.At<s32>(kMapStartOffset) = static_cast<s32>(kMapStart);
    const int freeRate = Pick(f, {0, 1, 300, 30});
    u8 *grid = f.At<u8>(kErrandWallGrid);
    for (DWORD t = 0; t < kTileGridSize; ++t) {
        grid[t] = freeRate != 0 && ErrandOneIn(f, freeRate) ? 0 : static_cast<u8>(f.Rnd(1, 255));
    }
    // The counters.
    *f.At<s32>(kAmbientLive) = Pick(f, {0, 1, f.Rnd(0, 750), static_cast<int>(f.Bits())});
    *f.At<s32>(kAmbientGone) = Pick(f, {0, -1, f.Rnd(0, 750), static_cast<int>(f.Bits())});
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kStorages, kStorageCount * kStorageSize);
    f.Commit(kPriestGoodSkip, 9 * 4);
    f.Commit(kRuinDistance, 12);
    f.Commit(kRuinList, kErrandRuinListMax * 2);
    f.Commit(kBuildingHighestIdInUse, 4);
    f.Commit(kMapWidth, 8);
    f.Commit(kMapStartOffset, 4);
    f.Commit(kErrandWallGrid, kTileGridSize);
    f.Commit(kAmbientLive, 4);
    f.Commit(kAmbientGone, 4);
}

// Whether closest_burning_ruin writes only declared bytes on the state as it is: every number of the list it walks is
// a building 0 .. 3999.
bool ErrandRuinInDomain(Feed &f)
{
    const s32 count = *f.At<s32>(kRuinCount);
    if (count > 4000) {
        return false;
    }
    for (s32 k = 0; k < count; ++k) {
        const s16 id = *f.At<s16>(kRuinList + 2 * static_cast<DWORD>(k));
        if (id < 0 || id >= static_cast<s16>(kBuildingCount)) {
            return false;
        }
    }
    return true;
}

// A tile near a building's: on it, 1 .. 3 tiles off, or anywhere.
void ErrandNear(Feed &f, int building, int *x, int *y)
{
    const u8 *b = Building(f, building);
    *x = ErrandGet16(b, kBuildingX) + Pick(f, {0, 0, f.Rnd(-3, 3), f.Rnd(-1, 1)});
    *y = ErrandGet16(b, kBuildingY) + Pick(f, {0, 0, f.Rnd(-3, 3), f.Rnd(-1, 1)});
}

Input ErrandInput(Feed &f, int which)
{
    Input in;
    const bool snapshot = f.Snapshot();
    switch (which) {
    case kErrandRuin:
    case kErrandHouse:
    case kErrandIdle: {
        int x = 0, y = 0;
        const s32 count = *f.At<s32>(kRuinCount);
        switch (f.Rnd(0, 5)) {
        case 0:
        case 1:
            if (which == kErrandRuin && count > 0 && count <= kErrandRuinListMax) {
                const s16 id = *f.At<s16>(kRuinList + 2 * static_cast<DWORD>(f.Rnd(0, count - 1)));
                ErrandNear(f, id >= 0 && id < static_cast<s16>(kBuildingCount) ? id : 0, &x, &y);
                break;
            }
            ErrandNear(f, f.Rnd(0, 3999), &x, &y);
            break;
        case 2: {
            const u8 *g = VendorFigure(f, f.Rnd(0, 1999));
            x = ErrandGet16(g, kFigureRecTileX);
            y = ErrandGet16(g, kFigureRecTileY);
            break;
        }
        case 3:
            x = Wide(f);
            y = Wide(f);
            break;
        default:
            x = f.Rnd(-3, kErrandMap + 3);
            y = f.Rnd(-3, kErrandMap + 3);
            break;
        }
        in.args[0] = x;
        in.args[1] = y;
        if (which == kErrandRuin) {
            in.inDomain = ErrandRuinInDomain(f);
        }
        return in;
    }
    case kErrandSentry: {
        // A figure whose home is a building of the array (on a snapshot one is looked for).
        int figure = f.Rnd(0, 1999);
        for (int tries = 0; snapshot && tries < 40; ++tries) {
            const s16 home = ErrandGet16(VendorFigure(f, figure), kFigureRecHome);
            if (home >= 0 && home < static_cast<s16>(kBuildingCount)) {
                break;
            }
            figure = f.Rnd(0, 1999);
        }
        const s16 home = ErrandGet16(VendorFigure(f, figure), kFigureRecHome);
        in.args[0] = figure;
        in.inDomain = home >= 0 && home < static_cast<s16>(kBuildingCount);
        return in;
    }
    case kErrandHomeless:
        if (!snapshot) {
            *f.At<s32>(kCityHomeless) = Pick(f, {0, f.Rnd(0, 500), static_cast<int>(f.Bits())});
            *f.At<s32>(kCityPopulation) = Pick(f, {0, f.Rnd(0, 300), f.Rnd(0, 20000), -5, 0x7fffffff, static_cast<int>(f.Bits())});
            *f.At<s32>(kCityPopulationHighest) = Pick(f, {0, f.Rnd(0, 20000), static_cast<int>(f.Bits())});
            f.Commit(kCityHomeless, 4);
            f.Commit(kCityPopulation, 4);
            f.Commit(kCityPopulationHighest, 4);
        }
        in.args[0] = Pick(f, {f.Rnd(0, 255), f.Rnd(0, 255), 0, 255, Wide(f)});
        return in;
    case kErrandAmbient:
        if (!snapshot) {
            *f.At<s32>(kAmbientLive) = Pick(f, {0, 1, f.Rnd(0, 750), static_cast<int>(f.Bits())});
            *f.At<s32>(kAmbientGone) = Pick(f, {0, -1, f.Rnd(0, 750), static_cast<int>(f.Bits())});
            f.Commit(kAmbientLive, 4);
            f.Commit(kAmbientGone, 4);
        }
        return in;
    case kErrandFire: {
        if (!snapshot) {
            // The current figure and, often, its building made to match one test or another.
            int current = f.Rnd(0, 9) ? f.Rnd(1, 1999) : Pick(f, {0, 1999});
            if (g_errandWild && ErrandOneIn(f, 20)) {
                current = Pick(f, {-1, 2000, 2001});
            }
            *f.At<s32>(kFigureCurrent) = current;
            f.Commit(kFigureCurrent, 4);
            u8 *g = VendorFigure(f, current);
            const int building = ErrandGet16(g, kFigureRecBuilding5e);
            if (current >= 0 && current < static_cast<int>(kFigureCount) && building >= 0 &&
                building < static_cast<int>(kBuildingCount)) {
                u8 *b = Building(f, building);
                if (f.Rnd(0, 1)) {
                    const s16 type = ErrandGet16(b, kBuildingType);
                    g[kFigureRecByte0b] = static_cast<u8>(f.Rnd(0, 2) ? type : f.Rnd(0, 255));
                    f.Commit(kFigureRecords + static_cast<DWORD>(current) * kFigureSize + kFigureRecByte0b, 1);
                }
                if (f.Rnd(0, 1)) {
                    Set<s16>(b, kBuildingType, static_cast<s16>(Pick(f, {f.Rnd(0, 255), f.Rnd(0, 0xffff), g[kFigureRecByte0b]})));
                    Set<s16>(b, kBuildingWord4a, static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 3)})));
                    b[kBuildingState] = static_cast<u8>(Pick(f, {1, 4, 4, 0, 2}));
                    f.Commit(kBuildings + static_cast<DWORD>(building) * kBuildingSize, kBuildingSize);
                }
            }
        }
        const s32 current = *f.At<s32>(kFigureCurrent);
        in.inDomain = current >= 0 && current < static_cast<s32>(kFigureCount);
        return in;
    }
    default: // the priest's two searches: no arguments, a new state each time
        if (!snapshot) {
            RandomErrandState(f, g_errandWild);
        }
        return in;
    }
}

void ErrandSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomErrandState(f, e % 4 == 3);
        for (int i = 0; i < perEpoch; ++i) {
            if (!f.Compare(ErrandInput(f, which))) {
                return;
            }
        }
    }
}
void ErrandReal(Feed &f, int which, int n)
{
    g_errandWild = false;
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(ErrandInput(f, which))) {
            return;
        }
    }
}
void ErrandRuinSynthetic(Feed &f) { ErrandSynthetic(f, kErrandRuin, 16, 1000); }
void ErrandRuinReal(Feed &f) { ErrandReal(f, kErrandRuin, 1500); }
void ErrandIdleSynthetic(Feed &f) { ErrandSynthetic(f, kErrandIdle, 8, 300); }
void ErrandIdleReal(Feed &f) { ErrandReal(f, kErrandIdle, 300); }
void ErrandSentrySynthetic(Feed &f) { ErrandSynthetic(f, kErrandSentry, 16, 1000); }
void ErrandSentryReal(Feed &f) { ErrandReal(f, kErrandSentry, 1500); }
void ErrandAnimalSynthetic(Feed &f) { ErrandSynthetic(f, kErrandAnimal, 4, 300); }
void ErrandAnimalReal(Feed &f) { ErrandReal(f, kErrandAnimal, 3); }
void ErrandStorageSynthetic(Feed &f) { ErrandSynthetic(f, kErrandStorage, 4, 200); }
void ErrandStorageReal(Feed &f) { ErrandReal(f, kErrandStorage, 3); }
void ErrandHouseSynthetic(Feed &f) { ErrandSynthetic(f, kErrandHouse, 8, 300); }
void ErrandHouseReal(Feed &f) { ErrandReal(f, kErrandHouse, 300); }
void ErrandHomelessSynthetic(Feed &f) { ErrandSynthetic(f, kErrandHomeless, 2, 1500); }
void ErrandHomelessReal(Feed &f) { ErrandReal(f, kErrandHomeless, 500); }
void ErrandAmbientSynthetic(Feed &f) { ErrandSynthetic(f, kErrandAmbient, 2, 1000); }
void ErrandAmbientReal(Feed &f) { ErrandReal(f, kErrandAmbient, 3); }
void ErrandFireSynthetic(Feed &f) { ErrandSynthetic(f, kErrandFire, 8, 1000); }
void ErrandFireReal(Feed &f) { ErrandReal(f, kErrandFire, 3); }

// --- more helpers of single kinds of figure (figure_carriers.cpp)

// figure_stat (0x4e1b20, still the original's) answers item 0 for a figure of kind 0x43 from the byte at this table
// (52 bytes a sub-kind, by the figure's +0xb): 10 when it is 1, else 9. For kind 0x44 it asks the object at 0xffa450
// and, for a sub-kind it does not know, looks at bit 7 of the figure's dword +0x10c.
constexpr DWORD kCarrierStatTable = 0xef5dd8;
constexpr DWORD kCarrierStatTableSize = 256 * 52;
constexpr DWORD kCarrierFigure10c = 0x10c;
constexpr DWORD kCarrierGrowerThis = 0xdb68aa; // the ecx the callers of the grower's four set
constexpr DWORD kCarrierHerderThis = 0xf0e4c8; // the ecx the callers of the herder's two set
constexpr int kCarrierTiles = static_cast<int>(kTileGridSize);

enum CarrierHelper {
    kCarrierHarvest, kCarrierUnload, kCarrierFinish, kCarrierReturn, kCarrierReached, kCarrierDeposit, kCarrierCart,
    kCarrierFacing, kCarrierCaravan, kCarrierLevel, kCarrierImage, kCarrierVendor, kCarrierAttackable, kCarrierMissile,
    kCarrierExit, kCarrierHorse
};

bool g_carrierWild = false;

bool CarrierBuildingOk(int b)
{
    return b >= 0 && b < static_cast<int>(kBuildingCount);
}
bool CarrierFigureOk(int g)
{
    return g >= 0 && g < static_cast<int>(kFigureCount);
}

// Random state for the sixteen on the exe's own data: every figure's fields they read (kinds and actions around the
// ones tested, the chains of figures on a tile, which always go up in number so that they end, leaders, the herder's
// animal, the company, the horse's direction, column and turn), every building's (types around the ones tested, the
// part offset and hippodrome piece +0x12 (never above the building's own number), the grid offset, the stock words and
// the field's flags), the companies' two bytes, the three grids (first figure, building, the terrain's road bit at one
// of four densities), figure_stat's table for kind 0x43, the view, the current figure and the harvest totals. In the
// domain (wild false) every figure and building number a write goes through is in its array and every company number
// 0 .. 99; wild gives a few just outside (still inside the image).
void RandomCarrierState(Feed &f, bool wild)
{
    g_carrierWild = wild;
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        int next = Pick(f, {0, 0, -1});
        if (i + 1 < static_cast<int>(kFigureCount) && f.Rnd(0, 2) == 0) {
            next = f.Rnd(i + 1, i + 40 < 1999 ? i + 40 : 1999);
        }
        Set<s16>(g, kFigureRecNextOnTile, static_cast<s16>(next));
        g[kFigureRecType] = static_cast<u8>(Pick(f, {4, 5, 9, 0x13, 0x15, 0x25, 0x28, 0x29, 0x2a, 0x3b, 0x40, 0x3f, 0x43,
                                                     0x44, f.Rnd(0x26, 0x46), f.Rnd(0, 255)}));
        g[kFigureRecByte0b] = static_cast<u8>(Pick(f, {0, 0, 9, 11, 16, 19, f.Rnd(0, 30), f.Rnd(0, 255)}));
        g[kFigureRecByte11] = static_cast<u8>(Pick(f, {f.Rnd(0, 10), f.Rnd(0, 10), f.Rnd(0, 127), 0xff}));
        g[kFigureRecByte12] = static_cast<u8>(f.Rnd(0, 255));
        Set<u32>(g, kFigureRecGridOffset, static_cast<u32>(f.Rnd(static_cast<int>(kMapStart), kCarrierTiles - 230)));
        Set<s16>(g, kFigureRecWait, static_cast<s16>(Pick(f, {1, 1, 2, 0, -1, f.Rnd(-32768, 32767)})));
        g[kFigureRecAction] = static_cast<u8>(Pick(f, {0x13, 0x13, 4, f.Rnd(0, 30)}));
        Set<s16>(g, kFigureRecHome, static_cast<s16>(f.Rnd(0, 3999)));
        Set<s16>(g, kFigureRecBuilding5e, static_cast<s16>(f.Rnd(0, 3999)));
        int company = Pick(f, {0, 0, f.Rnd(1, 99)});
        if (wild && f.Rnd(0, 29) == 0) {
            company = Pick(f, {-1, f.Rnd(100, 103)});
        }
        Set<s16>(g, kFigureRecFormation, static_cast<s16>(company));
        g[kFigureRecByte62] = static_cast<u8>(Pick(f, {0, 1, 2, 3, 18, 34, f.Rnd(0, 255)}));
        g[kFigureRecByte65] = static_cast<u8>(f.Rnd(0, 3) == 0 ? f.Rnd(1, 255) : 0);
        Set<s16>(g, kFigureRecLeader, static_cast<s16>(f.Rnd(0, 1999)));
        g[kFigureRecByte6e] = static_cast<u8>(Pick(f, {8, f.Rnd(0, 10)}));
        g[kFigureRecLoad] = static_cast<u8>(Pick(f, {f.Rnd(0, 255), f.Rnd(0, 30)}));
        g[kFigureRecByte77] = static_cast<u8>(Pick(f, {0, 1, f.Rnd(0, 255)}));
        g[kFigureRecByte78] = static_cast<u8>(Pick(f, {f.Rnd(0, 3), f.Rnd(0, 255)}));
        g[kFigureRecByte79] = static_cast<u8>(Pick(f, {f.Rnd(0, 3), f.Rnd(0, 255)}));
        g[kFigureRecKey7a] = static_cast<u8>(Pick(f, {9, 11, 16, 19, f.Rnd(0, 30), f.Rnd(0, 255)}));
        int animal = f.Rnd(0, 1999);
        if (wild && f.Rnd(0, 29) == 0) {
            animal = Pick(f, {-1, f.Rnd(2000, 2003)});
        }
        Set<s16>(g, kFigureRecTarget, static_cast<s16>(animal));
        Set<u32>(g, kCarrierFigure10c, static_cast<u32>(Pick(f, {0, 0x80, static_cast<int>(f.Bits())})));
        g[kFigureRecPace] = static_cast<u8>(Pick(f, {0, 1, 2, 3, f.Rnd(0, 255)}));
        Set<s32>(g, kFigureRecTurn, Pick(f, {0, 2, 4, 6, f.Rnd(-8, 20)}));
    }
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        Set<u16>(b, kBuildingType, static_cast<u16>(Pick(f, {0x24, 0xd9, 0x124, f.Rnd(0, 0x100), f.Rnd(40, 217), 122,
                                                              Pick(f, {41, 42, 50, 211, 48, 53, 54, 81, 135, 136, 49,
                                                                       133, 213, 55, 212, 216}),
                                                              f.Rnd(0, 0xffff)})));
        int part = Pick(f, {0, 0, 1, 2, f.Rnd(0, 7), f.Rnd(0, 7), f.Rnd(0, 8)});
        Set<s16>(b, kBuildingWord12, static_cast<s16>(part > i ? 0 : part));
        Set<u32>(b, kBuildingMapOffset, static_cast<u32>(Pick(f, {f.Rnd(static_cast<int>(kMapStart), 51000),
                                                                  static_cast<int>(f.Bits())})));
        Set<u16>(b, kBuildingRoadX, static_cast<u16>(f.Rnd(0, 0xffff)));
        Set<u16>(b, kBuildingRoadY, static_cast<u16>(f.Rnd(0, 0xffff)));
        Set<u16>(b, kBuildingWord2a, static_cast<u16>(f.Rnd(0, 0xffff)));
        Set<s16>(b, kBuildingStock3c, static_cast<s16>(Pick(f, {f.Rnd(0, 520), f.Rnd(180, 820), f.Rnd(550, 900),
                                                                f.Rnd(0x7f00, 0x7fff), f.Rnd(-40, 0)})));
        Set<s16>(b, kBuildingProgress, static_cast<s16>(Pick(f, {f.Rnd(0, 2000), f.Rnd(-32768, 32767)})));
        Set<u16>(b, kBuildingFieldFlags, static_cast<u16>(f.Rnd(0, 0xffff)));
        b[kBuildingByteDb] = static_cast<u8>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 255));
        Set<s16>(b, kBuildingCounterDc, static_cast<s16>(Pick(f, {f.Rnd(0, 520), f.Rnd(0x7f00, 0x7fff), f.Rnd(-40, 0)})));
    }
    for (int c = 0; c < static_cast<int>(kFormationCount); ++c) {
        u8 *p = f.At<u8>(kFormations + static_cast<DWORD>(c) * kFormationSize);
        p[0x69] = static_cast<u8>(f.Rnd(0, 1) ? 0 : 1);
        p[kFormationByte6a] = static_cast<u8>(f.Rnd(0, 20));
    }
    const int road = Pick(f, {0, 4, 30, 1}); // one tile in that many has the road bit (0: none)
    for (int t = 0; t < kCarrierTiles; ++t) {
        *f.At<s16>(kFigureGrid + 2 * static_cast<DWORD>(t)) = static_cast<s16>(f.Rnd(0, 1) ? f.Rnd(1, 1999) : Pick(f, {0, -1}));
        *f.At<s16>(kBuildingGrid + 2 * static_cast<DWORD>(t)) = static_cast<s16>(f.Rnd(0, 3999));
        u8 *terrain = f.At<u8>(kTerrainGrid + 4 * static_cast<DWORD>(t));
        *terrain = static_cast<u8>((*terrain & ~0x40u) | (road != 0 && f.Rnd(0, road - 1) == 0 ? 0x40u : 0u));
    }
    for (DWORD k = 0; k < kCarrierStatTableSize; k += 52) {
        *f.At<u8>(kCarrierStatTable + k) = static_cast<u8>(Pick(f, {1, 1, 0, 2}));
    }
    *f.At<s32>(kViewDirection) = f.Rnd(0, 7);
    *f.At<s32>(kFigureCurrent) = wild && f.Rnd(0, 9) == 0 ? Pick(f, {-1, 2000}) : f.Rnd(0, 1999);
    *f.At<u32>(kGrowerTotalD9) = f.Bits();
    *f.At<u32>(kGrowerTotalOther) = f.Bits();
    *f.At<u32>(kGrowerTotal24) = f.Bits();
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kFormations, kFormationCount * kFormationSize);
    f.Commit(kFigureGrid, 2 * kTileGridSize);
    f.Commit(kBuildingGrid, 2 * kTileGridSize);
    f.Commit(kTerrainGrid, 4 * kTileGridSize);
    f.Commit(kCarrierStatTable, kCarrierStatTableSize);
    f.Commit(kViewDirection, 4);
    f.Commit(kFigureCurrent, 4);
    f.Commit(kGrowerTotalD9, 4);
    f.Commit(kGrowerTotalOther, 8);
}

// The figure on a tile that may be attacked: the chain from the tile goes through figures 1 .. 1999 only and ends
// within 2000 steps (sane), and every figure of kind 0x43 or 0x44 on it (figure_stat writes the company's byte) names
// company 0 .. 99 (domain).
void CarrierChain(Feed &f, int grid, bool *sane, bool *domain)
{
    *sane = grid >= 0 && grid < kCarrierTiles;
    *domain = *sane;
    if (!*sane) {
        return;
    }
    int g = *f.At<s16>(kFigureGrid + 2 * static_cast<DWORD>(grid));
    for (int steps = 0; g > 0; ++steps) {
        if (g >= static_cast<int>(kFigureCount) || steps > 2000) {
            *sane = false;
            *domain = false;
            return;
        }
        const u8 *p = VendorFigure(f, g);
        const u8 kind = p[kFigureRecType];
        if (kind == 0x43 || kind == 0x44) {
            const s16 company = ErrandGet16(p, kFigureRecFormation);
            *domain = *domain && company >= 0 && company < static_cast<s16>(kFormationCount);
        }
        g = ErrandGet16(p, kFigureRecNextOnTile);
    }
}

// Whether what a figure's helpers read through it stays in the image on a snapshot (the game's own state): the
// buildings it names, its leaders, its tile and the horse's turn.
bool CarrierSane(Feed &f, int which, int g)
{
    const u8 *p = VendorFigure(f, g);
    const int home = ErrandGet16(p, kFigureRecBuilding5e);
    switch (which) {
    case kCarrierHarvest:
    case kCarrierFinish:
    case kCarrierReturn:
        return CarrierBuildingOk(home) && CarrierBuildingOk(ErrandGet16(p, kFigureRecHome));
    case kCarrierReached:
        return CarrierFigureOk(ErrandGet16(p, kFigureRecTarget));
    case kCarrierCart:
        return CarrierBuildingOk(home) &&
               CarrierBuildingOk(home - ErrandGet16(Building(f, home), kBuildingWord12));
    case kCarrierFacing: {
        const s32 tile = ErrandGet32(p, kFigureRecGridOffset);
        return tile >= 0 && tile < kCarrierTiles && static_cast<std::int8_t>(p[kFigureRecByte11]) >= -1;
    }
    case kCarrierCaravan:
        return CarrierFigureOk(ErrandGet16(p, kFigureRecLeader));
    case kCarrierVendor: {
        int x = ErrandGet16(p, kFigureRecLeader);
        for (int k = 0; k < 8; ++k) {
            if (!CarrierFigureOk(x)) {
                return false;
            }
            x = ErrandGet16(VendorFigure(f, x), kFigureRecLeader);
        }
        return true;
    }
    case kCarrierMissile: {
        bool sane = false, domain = false;
        CarrierChain(f, ErrandGet32(p, kFigureRecGridOffset), &sane, &domain);
        return sane;
    }
    case kCarrierHorse: {
        const s32 tile = ErrandGet32(p, kFigureRecGridOffset);
        if (tile < 0 || tile >= kCarrierTiles) {
            return false;
        }
        const s32 turn = ErrandGet32(p, kFigureRecTurn);
        return CarrierBuildingOk(*f.At<s16>(kBuildingGrid + 2 * static_cast<DWORD>(tile))) && turn >= -100 && turn <= 100;
    }
    default:
        return true;
    }
}

// A figure for the helper: on a snapshot one whose reads stay in the image is looked for (with a kind the helper is
// for first: grower 5, herders 30 and 31, cart 4, storehouseman 9 and deliveryman 36, donkey 21, assistant 47,
// missile 45, horse 43); -1 when none is found.
int CarrierFigure(Feed &f, int which)
{
    if (!f.Snapshot()) {
        // One in eight a number at either end (0 .. 15, 1984 .. 1999), so that the low buckets of the game's argument
        // ranges (2 .. 3, 4 .. 7) get their calls and the last figure is given (an even pick over 0 .. 1999 gives
        // 2 .. 3 about 8 in 8,000).
        return f.Rnd(0, 7) == 0 ? (f.Rnd(0, 1) ? f.Rnd(0, 15) : f.Rnd(1984, 1999)) : f.Rnd(0, 1999);
    }
    int kinds[2] = {-1, -1};
    switch (which) {
    case kCarrierHarvest: case kCarrierUnload: case kCarrierFinish: case kCarrierReturn: kinds[0] = 5; break;
    case kCarrierReached: case kCarrierDeposit: kinds[0] = 30; kinds[1] = 31; break;
    case kCarrierCart: kinds[0] = 4; break;
    case kCarrierFacing: kinds[0] = 9; kinds[1] = 36; break;
    case kCarrierCaravan: case kCarrierLevel: kinds[0] = 21; break;
    case kCarrierImage: case kCarrierVendor: kinds[0] = 47; break;
    case kCarrierMissile: kinds[0] = 45; break;
    case kCarrierHorse: kinds[0] = 43; break;
    default: break;
    }
    const int start = f.Rnd(0, 1999);
    if (f.Rnd(0, 1) == 0) {
        for (int k = 0; k < 2000; ++k) {
            const int g = (start + k) % 2000;
            const u8 kind = VendorFigure(f, g)[kFigureRecType];
            if ((kind == kinds[0] || kind == kinds[1]) && CarrierSane(f, which, g)) {
                return g;
            }
        }
    }
    for (int tries = 0; tries < 60; ++tries) {
        const int g = f.Rnd(0, 1999);
        if (CarrierSane(f, which, g)) {
            return g;
        }
    }
    return -1;
}

// A building for the helpers that are given one; wild gives a few just outside the array (still inside the image).
int CarrierBuilding(Feed &f)
{
    if (g_carrierWild && f.Rnd(0, 19) == 0) {
        return Pick(f, {-1, -3, f.Rnd(4000, 4003)});
    }
    return f.Rnd(0, 3999);
}

// One input; false when none fits (a snapshot without a figure whose reads stay in the image).
bool CarrierInput(Feed &f, int which, Input *in)
{
    const bool snapshot = f.Snapshot();
    const int g = CarrierFigure(f, which);
    if (g < 0) {
        return false;
    }
    const u8 *p = VendorFigure(f, g);
    switch (which) {
    case kCarrierHarvest:
    case kCarrierDeposit: {
        // The callers give the figure's +0x5a building; sometimes another here.
        const int b = f.Rnd(0, 2) ? ErrandGet16(p, kFigureRecHome) : CarrierBuilding(f);
        in->self = which == kCarrierHarvest ? kCarrierGrowerThis : kCarrierHerderThis;
        in->args[0] = g;
        in->args[1] = b;
        in->inDomain = CarrierBuildingOk(b);
        if (snapshot && !CarrierBuildingOk(b)) {
            in->args[1] = ErrandGet16(p, kFigureRecHome);
            in->inDomain = CarrierBuildingOk(in->args[1]);
            return in->inDomain;
        }
        return true;
    }
    case kCarrierUnload: {
        const int b = f.Rnd(0, 1) ? ErrandGet16(p, kFigureRecBuilding5e) : CarrierBuilding(f);
        in->self = kCarrierGrowerThis;
        in->args[0] = snapshot && !CarrierBuildingOk(b) ? f.Rnd(0, 3999) : b;
        in->args[1] = g;
        in->inDomain = CarrierBuildingOk(in->args[0]);
        return true;
    }
    case kCarrierFinish:
    case kCarrierReturn: {
        if (!snapshot && f.Rnd(0, 1)) {
            *f.At<s32>(kFigureCurrent) = g; // as the callers do: the current figure is the argument
            f.Commit(kFigureCurrent, 4);
        }
        const s32 current = *f.At<s32>(kFigureCurrent);
        in->self = kCarrierGrowerThis;
        in->args[0] = g;
        in->inDomain = CarrierFigureOk(current) && CarrierBuildingOk(ErrandGet16(p, kFigureRecBuilding5e));
        // A snapshot is taken between ticks, when the current figure may be just past the array (the figure loop's
        // end): still compared then, outside the domain (the countdown it lowers is past the array, in the image).
        return !snapshot || (current >= -8 && current < static_cast<s32>(kFigureCount) + 8);
    }
    case kCarrierReached:
        in->self = kCarrierHerderThis;
        in->args[0] = g;
        in->inDomain = CarrierFigureOk(ErrandGet16(p, kFigureRecTarget));
        return true;
    case kCarrierLevel:
        in->args[0] = g;
        in->args[1] = Pick(f, {f.Rnd(-2, 20), f.Rnd(0, 17), f.Rnd(7, 17)});
        return true;
    case kCarrierAttackable: {
        const int grid = f.Rnd(0, 2) ? ErrandGet32(VendorFigure(f, f.Rnd(0, 1999)), kFigureRecGridOffset)
                                     : f.Rnd(0, kCarrierTiles - 1);
        bool sane = false, domain = false;
        CarrierChain(f, grid, &sane, &domain);
        if (!sane) {
            return false;
        }
        in->args[0] = grid;
        in->inDomain = domain;
        return true;
    }
    case kCarrierMissile: {
        bool sane = false, domain = false;
        CarrierChain(f, ErrandGet32(p, kFigureRecGridOffset), &sane, &domain);
        in->args[0] = g;
        in->inDomain = domain;
        return sane;
    }
    case kCarrierExit: {
        // A building whose piece is 0 .. 7 (on a snapshot looked for); the tile one of its exits, or near it.
        int b = f.Rnd(0, 3999);
        for (int tries = 0; tries < 200; ++tries) {
            const s16 piece = ErrandGet16(Building(f, b), kBuildingWord12);
            if (piece >= 0 && piece < 8) {
                break;
            }
            b = f.Rnd(0, 3999);
        }
        const s16 piece = ErrandGet16(Building(f, b), kBuildingWord12);
        if (piece < 0 || piece >= 8) {
            return false;
        }
        const u32 base = static_cast<u32>(ErrandGet32(Building(f, b), kBuildingMapOffset));
        const u32 entry = *f.At<u32>(kHorseExitPieces + 4 * static_cast<DWORD>(piece * 2 + f.Rnd(0, 1)));
        const u32 step = *f.At<u32>(kHorseExitSteps + 4 * (entry + static_cast<u32>(piece) * 8));
        in->args[0] = b;
        in->args[1] = static_cast<int>(base + (f.Rnd(0, 1) ? step : static_cast<u32>(f.Rnd(0, 0x2b0))));
        return true;
    }
    default: // the cart, the facing, the donkey's caravan, the assistant's two, the horse's image
        in->args[0] = g;
        return true;
    }
}

void CarrierSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomCarrierState(f, e % 4 == 3);
        for (int i = 0; i < perEpoch; ++i) {
            Input in;
            if (CarrierInput(f, which, &in) && !f.Compare(in)) {
                return;
            }
        }
    }
}
void CarrierReal(Feed &f, int which, int n)
{
    g_carrierWild = false;
    for (int i = 0; i < n * f.Scale(); ++i) {
        Input in;
        if (CarrierInput(f, which, &in) && !f.Compare(in)) {
            return;
        }
    }
}
void CarrierHarvestSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierHarvest, 8, 1000); }
void CarrierHarvestReal(Feed &f) { CarrierReal(f, kCarrierHarvest, 300); }
void CarrierUnloadSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierUnload, 8, 1000); }
void CarrierUnloadReal(Feed &f) { CarrierReal(f, kCarrierUnload, 300); }
void CarrierFinishSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierFinish, 8, 1000); }
void CarrierFinishReal(Feed &f) { CarrierReal(f, kCarrierFinish, 300); }
void CarrierReturnSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierReturn, 8, 1000); }
void CarrierReturnReal(Feed &f) { CarrierReal(f, kCarrierReturn, 300); }
void CarrierReachedSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierReached, 8, 1000); }
void CarrierReachedReal(Feed &f) { CarrierReal(f, kCarrierReached, 300); }
void CarrierDepositSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierDeposit, 8, 2000); }
void CarrierDepositReal(Feed &f) { CarrierReal(f, kCarrierDeposit, 300); }
void CarrierCartSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierCart, 8, 1000); }
void CarrierCartReal(Feed &f) { CarrierReal(f, kCarrierCart, 300); }
void CarrierFacingSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierFacing, 8, 2000); }
void CarrierFacingReal(Feed &f) { CarrierReal(f, kCarrierFacing, 300); }
void CarrierCaravanSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierCaravan, 4, 1000); }
void CarrierCaravanReal(Feed &f) { CarrierReal(f, kCarrierCaravan, 300); }
void CarrierLevelSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierLevel, 4, 2000); }
void CarrierLevelReal(Feed &f) { CarrierReal(f, kCarrierLevel, 300); }
void CarrierImageSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierImage, 4, 1000); }
void CarrierImageReal(Feed &f) { CarrierReal(f, kCarrierImage, 300); }
void CarrierVendorSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierVendor, 4, 1000); }
void CarrierVendorReal(Feed &f) { CarrierReal(f, kCarrierVendor, 300); }
void CarrierAttackableSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierAttackable, 8, 2000); }
void CarrierAttackableReal(Feed &f) { CarrierReal(f, kCarrierAttackable, 300); }
void CarrierMissileSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierMissile, 8, 1000); }
void CarrierMissileReal(Feed &f) { CarrierReal(f, kCarrierMissile, 300); }
void CarrierExitSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierExit, 4, 1000); }
void CarrierExitReal(Feed &f) { CarrierReal(f, kCarrierExit, 300); }
void CarrierHorseSynthetic(Feed &f) { CarrierSynthetic(f, kCarrierHorse, 8, 2000); }
void CarrierHorseReal(Feed &f) { CarrierReal(f, kCarrierHorse, 300); }

// --- the helpers the event loop reaches (event_loop_helpers.cpp)

constexpr DWORD kLoopTile = 0xda2418, kLoopAnswers = 0xda2470, kLoopTerrain = 0xcce128, kLoopGrid = 0xd26e98;
constexpr DWORD kLoopDesirability = 0xc9b4e8, kLoopMapFirst = 0xda2f80, kLoopMapEdges = 0xda2f90;
constexpr DWORD kLoopFigures = 0xdbd790, kLoopFigureSize = 0x184, kLoopRecords = 0xdb7bd3;
constexpr DWORD kLoopDivisor = 0xf27f34, kLoopCounter = 0xef5800, kLoopCounterBytes = 0x5bc;
constexpr DWORD kLoopScratchNext = 0x8f9858, kLoopHeroes = 0xf0e4e8, kLoopCities = 0x8fbac0;
constexpr DWORD kLoopStock = 0xfeb088, kLoopCityData = 0xfe6a58, kLoopCityDataEnd = 0xfeb548;
constexpr DWORD kLoopMonth = 0x91ec08, kLoopDifficulty = 0xf2a988, kLoopRatingValues = 0x91ea70;
constexpr DWORD kLoopRatingLowest = 0x5f00c8, kLoopCounters = 0x666808;
constexpr DWORD kLoopGridTiles = 228 * 228;

bool g_loopWild = false;

u8 *LoopFigure(Feed &f, int i)
{
    return f.At<u8>(kLoopFigures + static_cast<DWORD>(i) * kLoopFigureSize);
}

// The tile around which the neighbour functions look: inside the map, now and then on its border or past it (the
// grids are read where the original reads them).
int LoopTile(Feed &f)
{
    if (f.Rnd(0, 3) == 0) {
        // Off the map, a tile one of whose neighbours' terrain lies exactly on one of the answers: the answer's
        // index (0xda2470 - 0xcce128) / 4 = 217298 plus 0 .. 7, less a neighbour's offset. The order in which the
        // original reads a terrain and writes an answer then shows.
        static const int kOffsets[8] = {-228, -227, 1, 229, 228, 227, -1, -229};
        if (f.Rnd(0, 1)) {
            return 217298 + f.Rnd(0, 7) - kOffsets[f.Rnd(0, 7)];
        }
        // Half of them: the terrain the original reads ahead of writing answer j (the next neighbour's, and the last
        // two before answer 5) lies on answer j itself.
        const int j = f.Rnd(0, 5);
        return 217298 + j - kOffsets[j < 5 ? j + 1 : f.Rnd(6, 7)];
    }
    return f.Rnd(0, 20) ? kMapStart + f.Rnd(1, 224) * 228 + f.Rnd(1, 224) : f.Rnd(0, static_cast<int>(kLoopGridTiles) - 1);
}

// Random state for the helpers the event loop reaches: the fields of the buildings, the figures and the storage
// records they read; the terrain, building and desirability grids; the city's numbers; the ratings' values; the
// counters by kind, the heroes, the cities. The exe's own tables (footprints, the house levels' values, the ratings'
// records, the difficulty) stay as loaded. Wild also gives fields outside what the game keeps them in.
void RandomLoopState(Feed &f, bool wild)
{
    g_loopWild = wild;
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        b[kBuildingState] = static_cast<u8>(f.Rnd(0, 5) ? 1 : Pick(f, {0, 3, 2, f.Rnd(0, 255)}));
        b[5] = static_cast<u8>(f.Rnd(0, 4) ? 1 : 0);
        Set<u16>(b, kBuildingType, static_cast<u16>(f.Rnd(0, 2) ? Pick(f, {0x83, 0x39, 0x3c, 0x3e, 0x3a, 0x3d})
                                                                : f.Rnd(0, wild ? 0xffff : 0xa0)));
        Set<s16>(b, kBuildingResource, static_cast<s16>(Pick(f, {1, 2, f.Rnd(0, 20), 9, 8, f.Rnd(0, 4000),
                                                                 wild ? f.Rnd(-32768, 32767) : 0})));
        Set<s16>(b, 0x1c, static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(0, 60) : (wild ? f.Rnd(-32768, 32767) : 0)));
        b[0x4e] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(1, 50) : 0);
        Set<s16>(b, 0x56, static_cast<s16>(Pick(f, {f.Rnd(1, 300), 0, f.Rnd(-5, 5), wild ? f.Rnd(-32768, 32767) : 50})));
        for (DWORD g = 1; g <= 8; ++g) {
            Set<s16>(b, 0x56 + g * 2, static_cast<s16>(Pick(f, {0, f.Rnd(0, 400), f.Rnd(-30, 30),
                                                                wild ? f.Rnd(-32768, 32767) : 100})));
        }
        b[kBuildingStorageRecord] = static_cast<u8>(f.Rnd(0, 20) ? f.Rnd(0, 199) : f.Rnd(200, 255));
    }
    u8 *st = f.At<u8>(kStorages);
    for (int r = 0; r < static_cast<int>(kStorageCount); ++r) {
        for (DWORD g = 0; g <= 8; ++g) {
            st[r * kStorageSize + 0x0a + g] = static_cast<u8>(f.Rnd(0, 4));
            Set<s16>(st + r * kStorageSize, 0x34 + g * 2, static_cast<s16>(Pick(f, {f.Rnd(0, 800), f.Rnd(-5, 5), 400})));
        }
    }
    *f.At<s32>(kBuildingHighestIdInUse) = f.Rnd(0, 7) ? f.Rnd(1, 3999) : f.Rnd(-3, 2);
    for (int i = 0; i < 2000; ++i) {
        u8 *p = LoopFigure(f, i);
        p[2] = static_cast<u8>(f.Rnd(0, 2) ? 0x45 : f.Rnd(0, 255));
        p[3] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 7) : f.Rnd(0, 255));
        p[6] = static_cast<u8>(Pick(f, {1, 1, 0, 2, f.Rnd(0, 255)}));
        p[0x30] = static_cast<u8>(Pick(f, {3, 0x3c, 0x3d, 0x3e, 0xa, 0xb, 0x49, f.Rnd(0, 0x60), f.Rnd(0, 255)}));
        Set<s16>(p, 0x58, static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(0, 40) : (wild ? f.Rnd(-40, 200) : 0)));
        Set<u32>(p, 0x104, static_cast<u32>(Pick(f, {0, 0, 0x10, 0x2000, 2, static_cast<int>(f.Bits())})));
    }
    for (int r = 0; r < 41; ++r) {
        *f.At<u8>(kLoopRecords + static_cast<DWORD>(r) * 0x9c) = static_cast<u8>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 255));
    }
    for (int k = 0; k < static_cast<int>(kLoopCounterBytes / 4); ++k) {
        *f.At<s32>(kLoopDivisor + static_cast<DWORD>(k) * 8) = Pick(f, {0, f.Rnd(1, 9), f.Rnd(1, 100), -3, 7});
        *f.At<s32>(kLoopCounter + static_cast<DWORD>(k) * 4) =
            f.Rnd(0, 3) ? f.Rnd(0, 100000) : (wild ? static_cast<int>(f.Bits()) : f.Rnd(-50, 50));
    }
    *f.At<u32>(kLoopScratchNext) =
        static_cast<u32>(f.Rnd(0, 20) ? Pick(f, {f.Rnd(0, 99), 98, 99, 0}) : Pick(f, {f.Rnd(-5, -1), f.Rnd(100, 120)}));
    for (int h = 0; h < 8; ++h) {
        *f.At<s32>(kLoopHeroes + static_cast<DWORD>(h) * 0x1c) =
            f.Rnd(0, 2) ? (f.Rnd(0, 20) ? f.Rnd(1, 1999) : f.Rnd(2000, 2100)) : 0;
    }
    for (int i = 0; i < 22; ++i) {
        *f.At<u8>(kLoopCities + static_cast<DWORD>(i) * 0x23c) = static_cast<u8>(f.Rnd(0, 3) ? 1 : 0);
        *f.At<u8>(kLoopCities + static_cast<DWORD>(i) * 0x23c + 4) = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 30) : f.Rnd(0, 255));
    }
    for (DWORD t = 0; t < kLoopGridTiles; ++t) {
        u32 bits = static_cast<u32>(f.Rnd(0, 3) ? 4 : 0) | static_cast<u32>(f.Rnd(0, 6) ? 0 : 8) |
                   static_cast<u32>(f.Rnd(0, 2) ? 0 : 0x8000) | (f.Bits() & (wild ? 0xffff7ff3u : 0x0b3f0040u));
        *f.At<u32>(kLoopTerrain + t * 4) = bits;
        *f.At<s16>(kLoopGrid + t * 2) = static_cast<s16>(f.Rnd(0, 3) ? 0 : (f.Rnd(0, 30) ? f.Rnd(1, 3999) : f.Rnd(-300, -1)));
        *f.At<std::int8_t>(kLoopDesirability + t) = static_cast<std::int8_t>(f.Rnd(-128, 127));
    }
    *f.At<s32>(kLoopTile) = LoopTile(f);
    for (DWORD k = 0; k < 8; ++k) {
        *f.At<u32>(kLoopAnswers + k * 4) = static_cast<u32>(f.Rnd(0, 1));
    }
    *f.At<s32>(kLoopMapFirst) = static_cast<s32>(kMapStart);
    // The diamond's edges: 0xda2f90, 0xda2f98, 0xda2f9c, 0xda2fa0, 0xda2fa4 (0xda2f94 is not read).
    *f.At<s32>(kLoopMapEdges) = f.Rnd(100, 300);
    *f.At<s32>(kLoopMapEdges + 8) = f.Rnd(100, 300);
    *f.At<s32>(kLoopMapEdges + 0xc) = f.Rnd(50, 150);
    *f.At<s32>(kLoopMapEdges + 0x10) = f.Rnd(50, 150);
    *f.At<s32>(kLoopMapEdges + 0x14) = f.Rnd(50, 150);
    for (DWORD at = kLoopCityData; at < kLoopCityDataEnd; at += 4) {
        *f.At<s32>(at) = f.Rnd(0, 4) ? f.Rnd(-2000, 20000) : static_cast<s32>(f.Bits());
    }
    *f.At<s32>(0xfe6a60) = Pick(f, {f.Rnd(0, 25), 7, f.Rnd(-10, 300)});
    *f.At<s32>(0xfeaf90) = Pick(f, {f.Rnd(0, 10), 6, 7, f.Rnd(-5, 5)});
    *f.At<s32>(kLoopMonth) = f.Rnd(0, 11);
    *f.At<s32>(kLoopDifficulty) = f.Rnd(0, 4);
    for (DWORD i = 0; i < 16; ++i) {
        *f.At<s32>(kLoopRatingValues + i * 4) = Pick(f, {f.Rnd(-5, 120), 0, 20, 40, 60, 80, 100});
    }
    *f.At<s32>(kLoopRatingLowest) = f.Rnd(0, 120);
    *f.At<u32>(kLoopCounters) = f.Bits();
    *f.At<u32>(kLoopCounters + 4) = f.Rnd(0, 9) ? f.Bits() : 0xffffffffu;
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kStorages, kStorageCount * kStorageSize);
    f.Commit(kBuildingHighestIdInUse, 4);
    f.Commit(kLoopFigures, 2000 * kLoopFigureSize);
    f.Commit(kLoopRecords, 41 * 0x9c);
    f.Commit(kLoopDivisor, kLoopCounterBytes * 2);
    f.Commit(kLoopCounter, kLoopCounterBytes);
    f.Commit(kLoopScratchNext, 4);
    f.Commit(kLoopHeroes, 8 * 0x1c);
    f.Commit(kLoopCities, 22 * 0x23c);
    f.Commit(kLoopTerrain, kLoopGridTiles * 4);
    f.Commit(kLoopGrid, kLoopGridTiles * 2);
    f.Commit(kLoopDesirability, kLoopGridTiles);
    f.Commit(kLoopTile, 4);
    f.Commit(kLoopAnswers, 0x20);
    f.Commit(kLoopMapFirst, 4);
    f.Commit(kLoopMapEdges, 0x18);
    f.Commit(kLoopCityData, kLoopCityDataEnd - kLoopCityData);
    f.Commit(kLoopMonth, 4);
    f.Commit(kLoopDifficulty, 4);
    f.Commit(kLoopRatingValues, 0x40);
    f.Commit(kLoopRatingLowest, 4);
    f.Commit(kLoopCounters, 8);
}

// Which helper: the order of the registrations in event_loop_helpers.cpp.
enum LoopHelper {
    kLoopHaveFlags,
    kLoopMatchFlags,
    kLoopMark83,
    kLoopCount,
    kLoopFootprint,
    kLoopInside,
    kLoopDesir,
    kLoopTake,
    kLoopReturn,
    kLoopFind,
    kLoopCycle,
    kLoopRecordFlag,
    kLoopLink,
    kLoopTargetable,
    kLoopHero,
    kLoopScratch,
    kLoopCity,
    kLoopType33,
    kLoopRemap,
    kLoopNoArguments,
};

// A number of any size: its magnitude in 2^k .. 2^(k+1) - 1 for k 0 .. 30 alike (negative too when signed), so
// that every power-of-two bucket of the arguments the game gives gets compared calls of its own.
int LoopAnySize(Feed &f, bool sign)
{
    const int k = f.Rnd(0, 30);
    const int v = static_cast<int>((1u << k) + (f.Bits() & ((1u << k) - 1u)));
    return sign && f.Rnd(0, 1) ? -v : v;
}

int LoopFigureNumber(Feed &f)
{
    return f.Rnd(0, 30) ? f.Rnd(0, 1999) : (f.Snapshot() ? f.Rnd(0, 15) : f.Rnd(-3, 2003));
}

// One input. The functions that write a building's or a figure's fields are in their domain for a building
// 0 .. 3999 or a figure 0 .. 1999 (another number writes outside the declared fields); store_return_pool also for the
// good's word inside the array; fig_cycle_slot for a kind whose counter is in its block (0 .. 366).
Input LoopInput(Feed &f, int which)
{
    Input in;
    const bool snapshot = f.Snapshot();
    switch (which) {
    case kLoopHaveFlags:
        in.args[0] = Pick(f, {4, 8, 0x8000, 0x10000, 0x2000000, 0x120000, 0x8000040, f.Rnd(0, 0xffff), Wide(f),
                              LoopAnySize(f, false), LoopAnySize(f, false), LoopAnySize(f, false)});
        break;
    case kLoopMatchFlags:
        in.args[0] = Pick(f, {0x120000, 4, 0xc, 0x8004, f.Rnd(0, 0xffff), Wide(f)});
        in.args[1] = Pick(f, {0, 0x20000, 0x100000, 4, 8, in.args[0], f.Rnd(0, 0xffff), Wide(f),
                              LoopAnySize(f, false), LoopAnySize(f, false), LoopAnySize(f, false)});
        if (f.Rnd(0, 2) == 0) {
            // An odd mask and a value 0 or 1: an answer (0 or 1) read as a terrain gives a different answer.
            in.args[0] = Pick(f, {1, 3, 0xffff, -1});
            in.args[1] = f.Rnd(0, 1);
        }
        break;
    case kLoopFootprint:
        in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 225) : f.Rnd(-3, 230);
        in.args[1] = f.Rnd(0, 20) ? f.Rnd(0, 225) : f.Rnd(-3, 230);
        in.args[2] = f.Rnd(0, 20) ? f.Rnd(0, 5) : f.Rnd(0, 11);
        break;
    case kLoopInside:
        in.args[0] = f.Rnd(0, 2) ? (f.Rnd(0, 20) ? f.Rnd(-10, 240) : Wide(f)) : LoopAnySize(f, true);
        in.args[1] = f.Rnd(0, 2) ? (f.Rnd(0, 20) ? f.Rnd(-10, 240) : Wide(f)) : LoopAnySize(f, true);
        break;
    case kLoopDesir:
        in.args[0] = f.Rnd(0, 30) ? f.Rnd(0, static_cast<int>(kLoopGridTiles) - 1) : f.Rnd(-200, 52200);
        break;
    case kLoopTake:
    case kLoopReturn: {
        const int b = f.Rnd(0, 30) ? f.Rnd(0, 3999) : (snapshot ? f.Rnd(0, 15) : f.Rnd(-3, 4002));
        const int g = which == kLoopTake ? (f.Rnd(0, 10) ? f.Rnd(1, 8) : f.Rnd(-2, 10))
                                         : (f.Rnd(0, 10) ? f.Rnd(0, 8) : f.Rnd(0, 255));
        in.args[0] = b;
        in.args[1] = g;
        // store_take_pool: the amount is the fourth argument, the third (0 or 1 from the callers) is never read.
        const int amount = Pick(f, {f.Rnd(1, 400), f.Rnd(-2, 2), f.Rnd(1, 40), f.Rnd(0, 32767)});
        if (which == kLoopTake) {
            in.args[2] = f.Rnd(0, 1);
            in.args[3] = amount;
        }
        else {
            in.args[2] = amount;
        }
        const u32 end = static_cast<u32>(b) * kBuildingSize + 0x56 + static_cast<u32>(g) * 2 + 2;
        in.inDomain = b >= 0 && b <= 3999 && (which == kLoopTake || end <= kBuildingCount * kBuildingSize) &&
                      !g_loopWild;
        return in;
    }
    case kLoopFind:
        in.args[0] = Pick(f, {1, 2, f.Rnd(0, 20), f.Rnd(-3, 3), 9, f.Rnd(0, 4001), Wide(f)});
        break;
    case kLoopCycle: {
        const int fig = LoopFigureNumber(f);
        const int kind = f.Rnd(0, 20) ? f.Rnd(0, 100) : f.Rnd(0, 380);
        in.args[0] = fig;
        in.args[1] = kind;
        in.inDomain = fig >= 0 && fig <= 1999 && kind >= 0 && kind <= 366 && !g_loopWild;
        return in;
    }
    case kLoopRecordFlag:
    case kLoopTargetable:
        in.args[0] = LoopFigureNumber(f);
        break;
    case kLoopLink: {
        const int fig = f.Rnd(0, 10) ? LoopFigureNumber(f) : f.Rnd(-3, 0);
        const int other = f.Rnd(0, 4) ? LoopFigureNumber(f) : 0;
        in.args[0] = fig;
        in.args[1] = other;
        in.inDomain = fig <= 1999 && other >= 0 && other <= 1999 && !g_loopWild;
        return in;
    }
    case kLoopHero:
        in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 7) : f.Rnd(-2, 20);
        break;
    case kLoopScratch: {
        const int fig = LoopFigureNumber(f);
        in.args[0] = fig;
        const s32 next = snapshot ? 0 : *f.At<s32>(kLoopScratchNext);
        in.inDomain = fig >= 0 && fig <= 1999 && next >= 0 && next <= 99 && !g_loopWild;
        return in;
    }
    case kLoopCity:
        in.args[0] = Pick(f, {f.Rnd(0, 30), f.Rnd(-2, 300), Wide(f)});
        break;
    case kLoopType33:
        in.args[0] = Pick(f, {0x33, 0x3b, f.Rnd(0, 0x60), f.Rnd(-2, 300), Wide(f)});
        break;
    case kLoopRemap:
        in.args[0] = f.Rnd(0, 3) ? f.Rnd(0, 3) : LoopAnySize(f, true);
        in.args[1] = Pick(f, {10, 6, 12, 8, f.Rnd(-2, 20), f.Rnd(0, 255), Wide(f), LoopAnySize(f, true),
                              LoopAnySize(f, true)});
        break;
    default:
        break;
    }
    in.inDomain = !g_loopWild;
    return in;
}

// Before an input of a function that reads the current tile, the answers or the city's numbers without taking an
// argument for them, those made again (a generator's own state only; on a snapshot they stay the game's).
void LoopRefresh(Feed &f, int which)
{
    if (f.Snapshot()) {
        return;
    }
    if (which == kLoopHaveFlags || which == kLoopMatchFlags || which == kLoopMark83) {
        *f.At<s32>(kLoopTile) = LoopTile(f);
        f.Commit(kLoopTile, 4);
    }
    if (which == kLoopCount) {
        for (DWORD k = 0; k < 8; ++k) {
            *f.At<u32>(kLoopAnswers + k * 4) = static_cast<u32>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 3));
        }
        f.Commit(kLoopAnswers, 0x20);
    }
    // The highest building number below 1 and the scratch slot at its last places now and then within a state, so
    // that the short runs reach those sides too, not only when a whole state drew them.
    if (which == kLoopFind && f.Rnd(0, 9) == 0) {
        *f.At<s32>(kBuildingHighestIdInUse) = f.Rnd(-3, 0);
        f.Commit(kBuildingHighestIdInUse, 4);
    }
    if (which == kLoopScratch && f.Rnd(0, 9) == 0) {
        *f.At<u32>(kLoopScratchNext) = static_cast<u32>(f.Rnd(97, 99));
        f.Commit(kLoopScratchNext, 4);
    }
}

void LoopSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomLoopState(f, e % 4 == 3);
        for (int i = 0; i < perEpoch; ++i) {
            LoopRefresh(f, which);
            if (!f.Compare(LoopInput(f, which))) {
                return;
            }
        }
    }
}
void LoopRealInputs(Feed &f, int which, int n)
{
    g_loopWild = false;
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(LoopInput(f, which))) {
            return;
        }
    }
}
// The functions without arguments: a fresh state for every few calls.
void LoopNoArguments(Feed &f, int which, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Snapshot() && i % 4 == 0) {
            RandomLoopState(f, false);
        }
        LoopRefresh(f, which);
        Input in;
        if (!f.Compare(in)) {
            return;
        }
    }
}

void TileAnySynthetic(Feed &f) { LoopSynthetic(f, kLoopHaveFlags, 4, 2000); }
void TileAnyReal(Feed &f) { LoopRealInputs(f, kLoopHaveFlags, 500); }
void TileMatchSynthetic(Feed &f) { LoopSynthetic(f, kLoopMatchFlags, 4, 2000); }
void TileMatchReal(Feed &f) { LoopRealInputs(f, kLoopMatchFlags, 500); }
void TileMark83Synthetic(Feed &f) { LoopNoArguments(f, kLoopMark83, 3000); }
void TileMark83Real(Feed &f) { LoopNoArguments(f, kLoopMark83, 3); }
void TileCountSynthetic(Feed &f) { LoopNoArguments(f, kLoopCount, 400); }
void TileCountReal(Feed &f) { LoopNoArguments(f, kLoopCount, 3); }
void FootprintSynthetic(Feed &f) { LoopSynthetic(f, kLoopFootprint, 4, 1500); }
void FootprintReal(Feed &f) { LoopRealInputs(f, kLoopFootprint, 1000); }
void InsideSynthetic(Feed &f) { LoopSynthetic(f, kLoopInside, 4, 3000); }
void InsideReal(Feed &f) { LoopRealInputs(f, kLoopInside, 2000); }
void DesirSynthetic(Feed &f) { LoopSynthetic(f, kLoopDesir, 4, 3000); }
void DesirReal(Feed &f) { LoopRealInputs(f, kLoopDesir, 2000); }
void TakeSynthetic(Feed &f) { LoopSynthetic(f, kLoopTake, 8, 3000); }
void TakeReal(Feed &f) { LoopRealInputs(f, kLoopTake, 1500); }
void ReturnSynthetic(Feed &f) { LoopSynthetic(f, kLoopReturn, 8, 3000); }
void ReturnReal(Feed &f) { LoopRealInputs(f, kLoopReturn, 1500); }
void FindSynthetic(Feed &f) { LoopSynthetic(f, kLoopFind, 6, 300); }
void FindReal(Feed &f) { LoopRealInputs(f, kLoopFind, 300); }
void CycleSynthetic(Feed &f) { LoopSynthetic(f, kLoopCycle, 4, 3000); }
void CycleReal(Feed &f) { LoopRealInputs(f, kLoopCycle, 1500); }
void RecordFlagSynthetic(Feed &f) { LoopSynthetic(f, kLoopRecordFlag, 4, 3000); }
void RecordFlagReal(Feed &f) { LoopRealInputs(f, kLoopRecordFlag, 1500); }
void LinkSynthetic(Feed &f) { LoopSynthetic(f, kLoopLink, 4, 3000); }
void LinkReal(Feed &f) { LoopRealInputs(f, kLoopLink, 1500); }
void TargetableSynthetic(Feed &f) { LoopSynthetic(f, kLoopTargetable, 4, 3000); }
void TargetableReal(Feed &f) { LoopRealInputs(f, kLoopTargetable, 1500); }
void HeroSynthetic(Feed &f) { LoopSynthetic(f, kLoopHero, 6, 1000); }
void HeroReal(Feed &f) { LoopRealInputs(f, kLoopHero, 500); }
void ScratchSynthetic(Feed &f) { LoopSynthetic(f, kLoopScratch, 4, 1500); }
void ScratchReal(Feed &f) { LoopRealInputs(f, kLoopScratch, 500); }
void CitySynthetic(Feed &f) { LoopSynthetic(f, kLoopCity, 6, 1000); }
void CityReal(Feed &f) { LoopRealInputs(f, kLoopCity, 500); }
void LoopNoArgumentsSynthetic(Feed &f) { LoopNoArguments(f, kLoopNoArguments, 200); }
void LoopNoArgumentsReal(Feed &f) { LoopNoArguments(f, kLoopNoArguments, 3); }
void Type33Synthetic(Feed &f) { LoopSynthetic(f, kLoopType33, 1, 5000); }
void RemapSynthetic(Feed &f) { LoopSynthetic(f, kLoopRemap, 1, 5000); }

} // namespace

const core::reimpl::offline::Inputs kInputs[] = {
    {"calc_general_direction", DirectionsSynthetic, DirectionsReal},
    {"calc_missile_shooter_direction", DirectionsSynthetic, DirectionsReal},
    {"calc_missile_direction", DirectionsSynthetic, DirectionsReal},
    {"building_update_highest_id", HighestSynthetic, HighestReal},
    {"house_decay_tax_coverage", DecaySynthetic, DecayReal},
    {"building_main", BuildingSynthetic, BuildingReal},
    {"building_storage_amount", StorageSynthetic, StorageReal},
    {"building_is_sanctuary", BuildingSynthetic, BuildingReal},
    {"building_type_is_agora", TypeSynthetic, TypeReal},
    {"building_is_grand_agora", BuildingSynthetic, BuildingReal},
    {"building_is_common_agora", BuildingSynthetic, BuildingReal},
    {"desirability_add_rect", RectSynthetic, RectReal},
    {"map_routing_get_path_on_water", WaterSynthetic, WaterReal},
    {"map_routing_get_path", LandSynthetic, LandReal},
    {"storage_add_goods", AddSynthetic, AddReal},
    {"storage_refuses_goods", RefusesSynthetic, RefusesReal},
    {"city_stock_add", StockAddSynthetic, StockAddReal},
    {"city_stock_remove", StockRemoveSynthetic, StockRemoveReal},
    {"storage_remove_goods", RemoveSynthetic, RemoveReal},
    {"figure_service_cover_6c", WalkSynthetic, WalkReal},
    {"figure_service_cover_6d", WalkSynthetic, WalkReal},
    {"figure_service_cover_6f", WalkSynthetic, WalkReal},
    {"figure_service_cover_71", WalkSynthetic, WalkReal},
    {"figure_service_cover_77", WalkSynthetic, WalkReal},
    {"figure_service_cover_78", WalkSynthetic, WalkReal},
    {"figure_service_cover_4e", WalkFlagSynthetic, WalkFlagReal},
    {"figure_service_reduce_risks", WalkSynthetic, WalkReal},
    {"figure_service_reduce_f4", WalkAmountSynthetic, WalkAmountReal},
    {"building_goods_total", GoodsTotalSynthetic, GoodsTotalReal},
    {"figure_market_distribute", MarketSynthetic, MarketReal},
    {"figure_trail_mark", TrailSynthetic, TrailReal},
    {"building_pair_road_access_tile", RoadTileSynthetic, RoadTileReal},
    {"building_pair_has_road_access", RoadHasSynthetic, RoadHasReal},
    {"workshop_progress_full", ProgressSynthetic, ProgressReal},
    {"workshop_start_next_batch", NextBatchSynthetic, NextBatchReal},
    {"workshop_needs_material", MaterialSynthetic, MaterialReal},
    {"figure_count_of_building", FigureCountSynthetic, FigureCountReal},
    {"building_check_figure", CheckFigureSynthetic, CheckFigureReal},
    {"count_nonzero_pair", NonzeroSynthetic, NonzeroSynthetic},
    {"storage_pick_good_to_get", GetSynthetic, GetReal},
    {"storage_pick_good_to_empty", EmptySynthetic, EmptyReal},
    {"agora_good_setting", SettingSynthetic, SettingReal},
    {"agora_stalls_stock", StockSynthetic, StockReal},
    {"agora_stalls_cost_sum", CostSumSynthetic, CostSumReal},
    {"house_consume_goods", ConsumeSynthetic, ConsumeReal},
    {"house_check_tile", TileSynthetic, TileReal},
    {"house_reset_day_counters", NoArgumentsSynthetic, NoArgumentsReal},
    {"city_reset_pair_if_valid", NoArgumentsSynthetic, NoArgumentsReal},
    {"day_reset_scratch", NoArgumentsSynthetic, NoArgumentsReal},
    {"figure_count_type_57", NoArgumentsSynthetic, NoArgumentsReal},
    {"city_warning_check_food", WarnFoodSynthetic, WarnFoodReal},
    {"city_warning_check_unrest", WarnUnrestSynthetic, WarnUnrestReal},
    {"city_warning_check_hygiene", WarnHygieneSynthetic, WarnHygieneReal},
    {"city_warning_check_popularity", WarnPopularitySynthetic, WarnPopularityReal},
    {"figure_warning_encounter", WarnEncounterSynthetic, WarnEncounterReal},
    {"vendor_go_to_storage", VendorGoToSynthetic, VendorGoToReal},
    {"vendor_carries_anything", VendorCarriesSynthetic, VendorCarriesReal},
    {"vendor_loads_from_counters", VendorCountersSynthetic, VendorCountersReal},
    {"vendor_loads_from_storage", VendorStorageSynthetic, VendorStorageReal},
    {"vendor_loads_from_granary", VendorGranarySynthetic, VendorGranaryReal},
    {"vendor_release_carrier", VendorReleaseSynthetic, VendorReleaseReal},
    {"trader_quota_reached", TradeQuotaSynthetic, TradeQuotaReal},
    {"trader_can_sell_to", TradeSellToSynthetic, TradeSellToReal},
    {"city_can_import_goods", TradeImportSynthetic, TradeImportReal},
    {"trader_can_buy_from", TradeBuyFromSynthetic, TradeBuyFromReal},
    {"trader_buy_one_load", TradeBuyOneSynthetic, TradeBuyOneReal},
    {"trader_can_sell_into", TradeSellIntoSynthetic, TradeSellIntoReal},
    {"trader_sell_one_load", TradeSellOneSynthetic, TradeSellOneReal},
    {"finance_pay_import", TradePaySynthetic, TradePayReal},
    {"trader_record_sold", TradeSoldSynthetic, TradeSoldReal},
    {"trader_record_bought", TradeBoughtSynthetic, TradeBoughtReal},
    {"caravan_recheck_storage", TradeCaravanSynthetic, TradeCaravanReal},
    {"ship_recheck_storage", TradeShipSynthetic, TradeShipReal},
    {"closest_burning_ruin", ErrandRuinSynthetic, ErrandRuinReal},
    {"closest_idle_superintendent", ErrandIdleSynthetic, ErrandIdleReal},
    {"sentry_pick_patrol", ErrandSentrySynthetic, ErrandSentryReal},
    {"priest_find_animal", ErrandAnimalSynthetic, ErrandAnimalReal},
    {"priest_find_storage", ErrandStorageSynthetic, ErrandStorageReal},
    {"closest_house_with_room", ErrandHouseSynthetic, ErrandHouseReal},
    {"population_add_homeless", ErrandHomelessSynthetic, ErrandHomelessReal},
    {"ambient_counts_shift", ErrandAmbientSynthetic, ErrandAmbientReal},
    {"fire_figure_action", ErrandFireSynthetic, ErrandFireReal},
    {"grower_add_harvest", CarrierHarvestSynthetic, CarrierHarvestReal},
    {"grower_unload", CarrierUnloadSynthetic, CarrierUnloadReal},
    {"grower_finish_work", CarrierFinishSynthetic, CarrierFinishReal},
    {"grower_return_home", CarrierReturnSynthetic, CarrierReturnReal},
    {"herder_reached_animal", CarrierReachedSynthetic, CarrierReachedReal},
    {"herder_deposit_goods", CarrierDepositSynthetic, CarrierDepositReal},
    {"cart_check_arrival", CarrierCartSynthetic, CarrierCartReal},
    {"storeman_facing", CarrierFacingSynthetic, CarrierFacingReal},
    {"donkey_caravan_of", CarrierCaravanSynthetic, CarrierCaravanReal},
    {"donkey_load_level", CarrierLevelSynthetic, CarrierLevelReal},
    {"assistant_image", CarrierImageSynthetic, CarrierImageReal},
    {"assistant_vendor_of", CarrierVendorSynthetic, CarrierVendorReal},
    {"figure_attackable_at", CarrierAttackableSynthetic, CarrierAttackableReal},
    {"missile_target_here", CarrierMissileSynthetic, CarrierMissileReal},
    {"horse_tile_is_exit", CarrierExitSynthetic, CarrierExitReal},
    {"horse_image_direction", CarrierHorseSynthetic, CarrierHorseReal},
    {"tile_nbr_any", TileAnySynthetic, TileAnyReal},
    {"tile_nbr_match", TileMatchSynthetic, TileMatchReal},
    {"tile_nbr_b83", TileMark83Synthetic, TileMark83Real},
    {"tile_nbr_count", TileCountSynthetic, TileCountReal},
    {"footprint_nbr_tile", FootprintSynthetic, FootprintReal},
    {"map_inside", InsideSynthetic, InsideReal},
    {"desir_class", DesirSynthetic, DesirReal},
    {"store_take_pool", TakeSynthetic, TakeReal},
    {"store_return_pool", ReturnSynthetic, ReturnReal},
    {"bld_find_3c3e", FindSynthetic, FindReal},
    {"fig_cycle_slot", CycleSynthetic, CycleReal},
    {"fig_record_flag", RecordFlagSynthetic, RecordFlagReal},
    {"fig_link_target", LinkSynthetic, LinkReal},
    {"fig_targetable", TargetableSynthetic, TargetableReal},
    {"hero_present", HeroSynthetic, HeroReal},
    {"fig_scratch_rec", ScratchSynthetic, ScratchReal},
    {"city_find_key", CitySynthetic, CityReal},
    {"fin_tax_estimate", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"fin_year_estimate", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"fin_totals", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"fin_cap7", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"rating_lowest", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"rating_below", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"rating_update", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"bump_pair", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"const_25", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"pct25_population", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"type_is_33", Type33Synthetic, Type33Synthetic},
    {"type_is_33_3b", Type33Synthetic, Type33Synthetic},
    {"image_group_remap", RemapSynthetic, RemapSynthetic},
};
const int kInputCount = static_cast<int>(sizeof kInputs / sizeof kInputs[0]);

// desirability_add_ring (0x493700): __cdecl, five arguments (x0, y0, x1, y1, value); its one caller takes 0x14 bytes
// off the stack after it (0x493804).
const core::reimpl::offline::CalleeArgs kCalleeArgs[] = {
    {"desirability_add_ring", 5},
    {"building_cost", 2},           // 0x433d50 (type, kind); its caller 0x489640 takes 8 bytes off after it
    {"storage_space_image", 3},     // 0x4898c0 (space, tile offset, write); 0xc after it (0x489e46)
    {"storage_counts_in_stock", 2}, // 0x488bc0 (building, good); 8 after it (0x488abc)
    {"house_model_value", 2},       // 0x433d80 (level, column); 8 after it (0x4a6060)
    {"science_names", 1},           // 0x4200f0 (flag); 4 after it (0x40d3ee)
    {"map_has_road_access", 3},     // 0x4a3b40 (x, y, size); 0xc after it (0x4a4797)
    {"good_is_in_range_1_8", 1},    // 0x57b190 (good); 4 after it (0x40c828)
    {"building_type_is_agora_stall", 1}, // 0x40aa20 (building type); 4 after it (0x40c817)
    {"popularity_reason_check_1", 0},    // 0x518a50 .. 0x518a70: no arguments (nothing taken off after them)
    {"popularity_reason_check_2", 0},
    {"popularity_reason_check_3", 0},
    {"popularity_reason_check_4", 0},
    {"popularity_reason_check_5", 0},
    {"popularity_reason_check_6", 0},
    {"building_food_total_a", 1}, // 0x40cac0 (building); 4 after it (0x4ceed3)
    {"city_can_export_goods", 2}, // 0x5b92e0 (city, good); 8 after it (0x5b977e)
    {"map_road_tile_near", 4},    // 0x4a3a20 (x, y, size, radius); 0x10 after it (0x4cfe0f)
    {"population_add", 1},        // 0x567650 (people); its caller pops the one dword after it (0x5675f8)
    {"figure_stat", 2},           // 0x4e1b20 (figure, item); 8 after it (0x4dcd92)
};
const int kCalleeArgCount = static_cast<int>(sizeof kCalleeArgs / sizeof kCalleeArgs[0]);

// city_warning_show (0x5231e0) has its text with the [names] filled in put into a buffer on its own stack (0x5232a7 .. 0x5232b7) and stores the
// buffer's address in 0xf13a60 (0x5232be), the text to be drawn next (28 instructions of the exe store there). A dword
// that is not listed here stays DIFFERENT; each entry is approved on its own.
const core::reimpl::offline::StackAddress kStackAddresses[] = {
    {0xf13a60, "city_warning_show"},
};
const int kStackAddressCount = static_cast<int>(sizeof kStackAddresses / sizeof kStackAddresses[0]);

// The judgements of the state for the game's end values: whether the state before the call, with these arguments,
// keeps every write inside the declared memory. Each follows the function's own writes: a number held in memory that a
// write on the path taken goes through must be inside its array, and nothing else is asked (a number outside its array
// whose write happens to land in another declared range is left out too; the game gives none). They only read.
namespace {

// The countdown of the current figure (+0x36) the two growers lower first: whether it stays above 0, the only write
// then. The current figure must be in the array (that write goes through it).
bool GrowerStopsAtCountdown(Feed &f)
{
    const u8 *current = VendorFigure(f, *f.At<s32>(kFigureCurrent));
    return static_cast<s16>(static_cast<u16>(ErrandGet16(current, kFigureRecWait) - 1)) > 0;
}

// grower_finish_work (0x4ab6f0): the current figure's countdown; past it the figure (the argument, +0x38) and its +0x5e
// building (+0xb6, +0x2a), always.
bool FinishStateInDomain(Feed &f, const Input &in)
{
    if (!CarrierFigureOk(*f.At<s32>(kFigureCurrent))) {
        return false;
    }
    if (GrowerStopsAtCountdown(f)) {
        return true;
    }
    return CarrierFigureOk(in.args[0]) &&
           CarrierBuildingOk(ErrandGet16(VendorFigure(f, in.args[0]), kFigureRecBuilding5e));
}

// grower_return_home (0x4ab830): the current figure's countdown; past it the figure (the argument: +0x24 .. +0x27,
// +0x38) and grower_unload's writes, which touch the +0x5e building (+0xb6, +0x54, +0x2a) and the figure's +0x6f only
// when that building's +0xb6 has bit 15 (0x4ab09a, 0x4ab09d). A building outside the array whose flags lack the bit is
// in the domain; its flags are read only inside the image (outside it is not the game's state: out of the domain). The
// flags are read as grower_unload reads them, after the countdown's decrement: for a building far past the array they
// can be the current figure's countdown itself (the same word), then their value is the decremented one.
bool ReturnStateInDomain(Feed &f, const Input &in)
{
    if (!CarrierFigureOk(*f.At<s32>(kFigureCurrent))) {
        return false;
    }
    if (GrowerStopsAtCountdown(f)) {
        return true;
    }
    if (!CarrierFigureOk(in.args[0])) {
        return false;
    }
    const s16 building = ErrandGet16(VendorFigure(f, in.args[0]), kFigureRecBuilding5e);
    if (CarrierBuildingOk(building)) {
        return true;
    }
    const DWORD flags = kBuildings + static_cast<DWORD>(static_cast<s32>(building)) * kBuildingSize + kBuildingFieldFlags;
    if (flags < f.ImageBase() || flags - f.ImageBase() + 2 > f.ImageSize()) {
        return false;
    }
    const DWORD countdown =
        kFigureRecords + static_cast<DWORD>(*f.At<s32>(kFigureCurrent)) * kFigureSize + kFigureRecWait;
    const u16 value = flags == countdown ? static_cast<u16>(*f.At<u16>(flags) - 1u) : *f.At<u16>(flags);
    return (value & 0x8000u) == 0;
}

// herder_reached_animal (0x4f7f60): the herder (the argument) and the animal its +0x82 names.
bool ReachedStateInDomain(Feed &f, const Input &in)
{
    return CarrierFigureOk(in.args[0]) && CarrierFigureOk(ErrandGet16(VendorFigure(f, in.args[0]), kFigureRecTarget));
}

// sentry_pick_patrol (0x4cfd80): the building the figure's +0x5a names (its patrol direction, +0x34); the callee's
// writes are at fixed addresses. The figure itself is only read: it is checked so that its +0x5a is read inside the
// array (the game's figure numbers are 0 .. 1999, so this never takes a combination out).
bool PatrolStateInDomain(Feed &f, const Input &in)
{
    if (!CarrierFigureOk(in.args[0])) {
        return false;
    }
    const s16 home = ErrandGet16(VendorFigure(f, in.args[0]), kFigureRecHome);
    return home >= 0 && home < static_cast<s16>(kBuildingCount);
}

const core::reimpl::offline::EndsDomain kEndsDomainRows[] = {
    {"grower_finish_work", FinishStateInDomain},
    {"grower_return_home", ReturnStateInDomain},
    {"herder_reached_animal", ReachedStateInDomain},
    {"sentry_pick_patrol", PatrolStateInDomain},
};

} // namespace

const core::reimpl::offline::EndsDomain *const kEndsDomain = kEndsDomainRows;
const int kEndsDomainCount = static_cast<int>(sizeof kEndsDomainRows / sizeof kEndsDomainRows[0]);

} // namespace zeus::reimpl::offline
