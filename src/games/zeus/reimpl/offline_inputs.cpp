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
// Pointer-like arguments of the functions that write are kept near their arrays: a far one could write into this
// program's own memory (the reserved ranges catch only what is below it).
#include "games/zeus/reimpl/offline_inputs.h"

#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"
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
};
const int kCalleeArgCount = static_cast<int>(sizeof kCalleeArgs / sizeof kCalleeArgs[0]);

// city_warning_show (0x5231e0) has its text with the [names] filled in put into a buffer on its own stack (0x5232a7 .. 0x5232b7) and stores the
// buffer's address in 0xf13a60 (0x5232be), the text to be drawn next (28 instructions of the exe store there). A dword
// that is not listed here stays DIFFERENT; each entry is approved on its own.
const core::reimpl::offline::StackAddress kStackAddresses[] = {
    {0xf13a60, "city_warning_show"},
};
const int kStackAddressCount = static_cast<int>(sizeof kStackAddresses / sizeof kStackAddresses[0]);

} // namespace zeus::reimpl::offline
