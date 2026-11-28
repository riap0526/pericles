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
// Pointer-like arguments of the functions that write are kept near their arrays: a far one could write into this
// program's own memory (the reserved ranges catch only what is below it).
#include "games/zeus/reimpl/offline_inputs.h"

#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/routing_path.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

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
};
const int kInputCount = static_cast<int>(sizeof kInputs / sizeof kInputs[0]);

// desirability_add_ring (0x493700): __cdecl, five arguments (x0, y0, x1, y1, value); its one caller takes 0x14 bytes
// off the stack after it (0x493804).
const core::reimpl::offline::CalleeArgs kCalleeArgs[] = {
    {"desirability_add_ring", 5},
};
const int kCalleeArgCount = static_cast<int>(sizeof kCalleeArgs / sizeof kCalleeArgs[0]);

} // namespace zeus::reimpl::offline
