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
//   the helpers many kinds of figure share: moves  the figure given 0 .. 1999 (all four that write, write only
//                             through it); the others write nothing
//   the helpers many kinds of figure share: targets  the tower sentry: its own figure 0 .. 1999 and company
//                             0 .. 99; the two searches and the sentry: every figure of kind 0x44 names company
//                             0 .. 99 (figure_stat writes its byte); can_launch_missile writes figure 0 and fixed
//                             dwords; the three cross-country steps: the figure 0 .. 1999; the others write nothing
//   the goods and the house's image group  adding goods: a building 0 or less (nothing written) or 0 .. 3999;
//                             the delivery mark: the figure's +0x5e building 0 .. 3999 (and so its main
//                             building); the two image groups write nothing
//   the first living figure of a company  writes nothing
//   the event loop's helpers  a building 0 .. 3999 (taking from the pool also a good 1 .. 8 it checks; returning to
//                             it a good whose word lies inside the array), a figure 0 .. 1999, a kind 0 .. 366 (its
//                             counter's block); the others write fixed addresses or nothing
//   the queries of events, cities, the adventure and others (offline_query_inputs.cpp)  every input: they write
//                             nothing, or one fixed dword through a callee
//   the goods checks          the agora's two flags and the orchard flag: their building 0 .. 3999 (they write
//                             its +0xae or +0xb7); the others write nothing
//   the houses and the population  the two house cursors -1 or above (0xfe9170 a dword, 0xfe9174 a word: the walk
//                             starts at the cursor + 1 with no lower check); the mark a building 0 .. 3999; the
//                             others write fixed addresses or every building's same field, or nothing
// Pointer-like arguments of the functions that write are kept near their arrays: a far one could write into this
// program's own memory (the reserved ranges catch only what is below it).
#include "games/zeus/reimpl/offline_inputs.h"

#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_goods.h"
#include "games/zeus/reimpl/figure_moves.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/population_houses.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/offline_periodic_inputs.h"
#include "games/zeus/reimpl/offline_buffer_inputs.h"
#include "games/zeus/reimpl/offline_lookup_inputs.h"
#include "games/zeus/reimpl/offline_army_inputs.h"
#include "games/zeus/reimpl/offline_model_inputs.h"
#include "games/zeus/reimpl/offline_pointer_inputs.h"
#include "games/zeus/reimpl/offline_query_inputs.h"
#include "games/zeus/reimpl/offline/offline_agora_inputs.h"
#include "games/zeus/reimpl/offline/offline_army_inputs.h"
#include "games/zeus/reimpl/offline/offline_enemy_inputs.h"
#include "games/zeus/reimpl/offline/offline_route_mask_inputs.h"
#include "games/zeus/reimpl/offline/offline_market_inputs.h"
#include "games/zeus/reimpl/offline/offline_receiver_inputs.h"
#include "games/zeus/reimpl/offline/offline_industry_inputs.h"
#include "games/zeus/reimpl/offline/offline_monument_inputs.h"
#include "games/zeus/reimpl/offline/offline_random_inputs.h"
#include "games/zeus/reimpl/offline/offline_company_inputs.h"
#include "games/zeus/reimpl/offline/offline_priest_inputs.h"
#include "games/zeus/reimpl/offline/offline_missile_inputs.h"
#include "games/zeus/reimpl/offline/offline_herd_inputs.h"
#include "games/zeus/reimpl/offline/offline_school_inputs.h"
#include "games/zeus/reimpl/offline/offline_cart_sender_inputs.h"
#include "games/zeus/reimpl/offline/offline_vendor_inputs.h"
#include "games/zeus/reimpl/offline/offline_immigrant_inputs.h"
#include "games/zeus/reimpl/offline/offline_message_inputs.h"
#include "games/zeus/reimpl/offline/offline_order_inputs.h"
#include "games/zeus/reimpl/offline/offline_city_inputs.h"
#include "games/zeus/reimpl/offline/offline_event_inputs.h"
#include "games/zeus/reimpl/offline/offline_site_inputs.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/tile_search.h"
#include "games/zeus/reimpl/trade_helpers.h"
#include "games/zeus/reimpl/warning_checks.h"

#include <algorithm>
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

// The larger layout only: building 4000, past the original's table and not one of the numbers the renumbering moves
// (1 .. 3999 and as many from the shift up), so its number and its record stay as a generator writes them. Its address
// is counted from the table's new start: as an address of the game's own layout it would be the next table's.
constexpr int kBuildingPast = static_cast<int>(kBuildingCount);
DWORD BuildingPastAt()
{
    return Feed::Place(kBuildings) + static_cast<DWORD>(kBuildingPast) * kBuildingSize;
}
// The word the original finds at an address of a table that stays, or of a moved table's old place (never mapped).
s16 WordInPlace(DWORD address)
{
    s16 v;
    std::memcpy(&v, reinterpret_cast<const void *>(static_cast<std::uintptr_t>(address)), sizeof v);
    return v;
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
    s32 ever = f.Rnd(0, 4100);
    // In the larger layout the renumbering moves 1 .. 3999 past the game's count and leaves 4000 and above where they
    // are, below every renumbered number in use: there the highest number ever is 3999 at most, so that it is still
    // the highest in use or above now and then, as above 3999 here (the same random numbers either way).
    if (Feed::Place(kBuildings) != kBuildings && ever > 3999) {
        ever = 3999;
    }
    *f.At<s32>(kBuildingHighestIdEver) = ever;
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
    // In the larger layout also storage records 200 .. 255, which the table does not have: the original reads the table
    // where it always is, so past its end the building table's old place, never its new one.
    if (Feed::Place(kBuildings) != kBuildings) {
        for (int i = 0; i < static_cast<int>(kBuildingCount); i += 5) {
            Building(f, i)[kBuildingStorageRecord] = static_cast<u8>(i % 10 ? 200 + i / 5 % 56 : 200);
        }
        // A read of record 200 that followed the building table would find building 0, which keeps its number: there
        // the bytes in the place of the good's states say that the good is taken.
        std::memset(Building(f, 0) + kStorageGoodState, 0, 6);
        std::memset(Building(f, 0) + kStorageGoodStateWide, 5, 8);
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
// Putting in loads of 601 .. 1001 and then of 1002 .. 2047, each after the inputs before it (which stay as they
// were): the game gives loads up to 1200 (its reports' argument ranges), more than the 600 above; the record of the calls a comparison makes now holds
// 65,536 by default, so a load of 2047 (about six calls a load) fits.
Input LargeLoad(Feed &f, bool real)
{
    Input in = StorageInput(f, 0, real);
    in.args[2] = f.Rnd(0, 9) ? f.Rnd(601, 1001) : Pick(f, {1000, 1001, 601});
    return in;
}
void LargerLoads(Feed &f, bool real)
{
    for (int i = 0; i < 100 * f.Scale(); ++i) {
        Input in = StorageInput(f, 0, real);
        in.args[2] = f.Rnd(0, 9) ? f.Rnd(1002, 2047) : Pick(f, {1002, 1200, 1201, 2047});
        if (!f.Compare(in)) {
            return;
        }
    }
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
    LargerLoads(f, false);
}
void AddReal(Feed &f)
{
    StorageRealInputs(f, 0);
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        if (!f.Compare(LargeLoad(f, true))) {
            return;
        }
    }
    LargerLoads(f, true);
}
void RefusesSynthetic(Feed &f)
{
    StorageSynthetic(f, 1);
    if (Feed::Place(kBuildings) == kBuildings) {
        return;
    }
    // The larger layout: the last storage record with goods whose state byte is still in that record (0, which takes
    // the good) and whose limit lies past the table, in the building table's old place.
    RandomStorages(f, false);
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        Building(f, i)[kBuildingStorageRecord] = 199;
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    for (int i = 0; i < 1000 * f.Scale(); ++i) {
        Input in = StorageInput(f, 1, false);
        in.args[1] = Pick(f, {in.args[1], 0, f.Rnd(-3, -1)});
        in.args[2] = f.Rnd(123, 185);
        if (!f.Compare(in)) {
            return;
        }
    }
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

// Where the second table after the buildings starts (the first one is 27 dwords).
constexpr DWORD kAfterBuildings = 0xa3fdc4;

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
        // Each field by its own address: past the last building the image goes on with other tables, which lie somewhere
        // else in the larger layout, and one of these records crosses from one into the next.
        const DWORD rec = kBuildings + static_cast<DWORD>(i) * kBuildingSize;
        *f.At<u8>(rec + kBuildingState) = static_cast<u8>(f.Rnd(0, 3) ? 1 : f.Rnd(0, 255));
        *f.At<u8>(rec + kBuildingByte3) = static_cast<u8>(Pick(f, {0, 1, 1, 2, 3, f.Rnd(0, 255)}));
        *f.At<u8>(rec + kBuildingByte5) = static_cast<u8>(f.Rnd(0, 4) ? 1 : (f.Rnd(0, 1) ? 0 : f.Rnd(0, 255)));
        *f.At<s16>(rec + kBuildingType) =
            static_cast<s16>(f.Rnd(0, 2) ? Pick(f, {0, 5, 8, 9, 0xa, 0xc, 0xe, 0xf, 0x10, 0x7c, 0x7d, 0x7e, 0x79})
                                              : (f.Rnd(0, 9) ? f.Rnd(0, 0x90) : f.Rnd(-32768, 32767)));
        *f.At<s16>(rec + kBuildingResource) =
            static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 20) : Pick(f, {6, 0xc, 5, 0xb, 0xd, -1, 40}));
        *f.At<s16>(rec + kBuildingPeople) =
                 static_cast<s16>(Pick(f, {0, 0, 1, 2, 3, 7, f.Rnd(1, 80), f.Rnd(1, 300), -1, f.Rnd(-40, -2), 32767}));
        *f.At<s16>(rec + kBuildingPrevPart) =
            static_cast<s16>(f.Rnd(0, 4) ? 0 : (wild && f.Rnd(0, 9) == 0 ? f.Rnd(-3, top) : f.Rnd(0, 3999)));
        *f.At<s16>(rec + kBuildingRisk46) =
                 static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 60), 999, 1000, 1001, f.Rnd(900, 1300), -5, 32767, -32768}));
        *f.At<s16>(rec + kBuildingRisk48) =
            static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 60), 999, 1000, 1001, f.Rnd(900, 1300), -5, 32767, -32768}));
        *f.At<u8>(rec + kBuildingTaxCoverage) = static_cast<u8>(f.Rnd(0, 60));
        // The stock words from +0x52 (the word before the house's first) to +0x7c (slot 19 of the market's).
        for (DWORD at = 0x52; at <= 0x7c; at += 2) {
            *f.At<s16>(rec + at) =
            static_cast<s16>(Pick(f, {0, 0, 1, 2, f.Rnd(0, 30), f.Rnd(0, 400), f.Rnd(100, 3000), -1, f.Rnd(-50, -1), 32767, -32768}));
        }
        *f.At<u8>(rec + kBuildingByte84) = static_cast<u8>(f.Rnd(0, 255));
        for (DWORD at = kBuildingWords9e; at < kBuildingWords9e + 12; at += 2) {
            *f.At<s16>(rec + at) = static_cast<s16>(f.Rnd(0, 30));
        }
        *f.At<s32>(rec + kBuildingValueF4) =
            Pick(f, {0, f.Rnd(0, 100), 100, 101, f.Rnd(90, 130), f.Rnd(-30, 30), 0x7fffffff,
                                                static_cast<int>(0x80000000u), f.Rnd(-100000, 100000)});
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    if (wild) { // the ones past the last building lie in the two tables after it
        const DWORD past = static_cast<DWORD>(top + 1) * kBuildingSize + kBuildings;
        f.Commit(kBuildings + kBuildingCount * kBuildingSize, kAfterBuildings - (kBuildings + kBuildingCount * kBuildingSize));
        f.Commit(kAfterBuildings, past - kAfterBuildings);
    }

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
        if (Feed::Place(kBuildings) != kBuildings && i % 9 == 4) { // records the table does not have, as in RandomStorages
            b[kBuildingStorageRecord] = static_cast<u8>(200 + i / 9 % 56);
        }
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

// The building list (4000 words), a table that moves; the foreign cities 256 .. 268 would lie in its old place.
constexpr DWORD kBuildingList = 0x91f5b8, kBuildingListSize = 4000 * 2;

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
// and trader records 0 .. 99 only; once the tables are larger, some buildings name a storage record 200 .. 255, which
// the table does not have.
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
        if (Feed::Place(kBuildings) != kBuildings && i % 9 == 4) { // records the table does not have, as in RandomStorages
            b[kBuildingStorageRecord] = static_cast<u8>(200 + i / 9 % 56);
        }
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
        const DWORD record = Building(f, main)[kBuildingStorageRecord];
        if (record >= kStorageCount) { // not a record of the table (the larger layout): its bytes are other memory
            continue;
        }
        u8 *rec = f.At<u8>(kStorages + record * kStorageSize);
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
        if ((which == kTradeBuyOne || which == kTradeSellOne) && Feed::Place(kBuildings) != kBuildings) {
            // These two write to the storage record: only records the table has (the others lie where the buildings
            // were, which nobody may write once they have moved).
            for (int b = 0; b < static_cast<int>(kBuildingCount); ++b) {
                Building(f, b)[kBuildingStorageRecord] %= kStorageCount;
            }
            f.Commit(kBuildings, kBuildingCount * kBuildingSize);
        }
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
// The larger layout: buildings whose storage number is 200, a record the table does not have. The game does not check
// the number, so its limits and states of the goods are read where the building table was (0 there). Building 0's record
// (its number is the same in both layouts) holds other values at those places: a limit no trader reaches and the state
// given, so reading them there gives another answer. The three functions only read.
void TradeRecord200(Feed &f, int which, u8 state)
{
    if (Feed::Place(kBuildings) == kBuildings) {
        return;
    }
    static_assert(kStorages + 200 * kStorageSize == kBuildings);
    for (int e = 0; e < 2 * f.Scale(); ++e) {
        RandomTradeState(f);
        for (int b = 1; b < static_cast<int>(kBuildingCount); ++b) {
            if (f.Rnd(0, 1)) {
                Building(f, b)[kBuildingStorageRecord] = 200;
            }
        }
        for (DWORD g = 0; g <= 22; ++g) {
            if (kStorageGoodLimit + 2 * g != kBuildingNextPart) { // (0: a walk over a building's parts ends there)
                Set<s16>(Building(f, 0), kStorageGoodLimit + 2 * g, 32000);
            }
            Building(f, 0)[kStorageGoodStateWide + g] = state;
        }
        f.Commit(kBuildings, kBuildingCount * kBuildingSize);
        for (int i = 0; i < 3000; ++i) {
            if (!f.Compare(TradeInput(f, which))) {
                return;
            }
        }
    }
}
void TradeQuotaSynthetic(Feed &f)
{
    TradeSynthetic(f, kTradeQuota, 4, 4000);
    TradeRecord200(f, kTradeQuota, 0);
}
void TradeQuotaReal(Feed &f) { TradeReal(f, kTradeQuota, 1500); }
void TradeSellToSynthetic(Feed &f)
{
    TradeSynthetic(f, kTradeSellTo, 4, 4000);
    TradeRecord200(f, kTradeSellTo, 6);
    if (Feed::Place(kBuildingList) == kBuildingList) {
        return;
    }
    // The larger layout: the cities 256 .. 268, which the table does not have. city_can_import_goods does not check the
    // number (0x5b994f .. 0x5b9979): their three bytes a good lie in the building list's old place, where they are all
    // the same, so nothing is imported. The list's new place holds -1 in every entry: a quota read there would be 255.
    static_assert(kEmpireCities + 256 * kEmpireCitySize >= kBuildingList);
    static_assert(kEmpireCities + 268 * kEmpireCitySize + kEmpireCityTraded + 23 <= kBuildingList + kBuildingListSize);
    for (int e = 0; e < f.Scale(); ++e) {
        RandomTradeState(f);
        *f.At<s32>(kTreasury) = 5000;
        f.Commit(kTreasury, 4);
        std::memset(f.At<u8>(kBuildingList), 0xff, kBuildingListSize);
        f.Commit(kBuildingList, kBuildingListSize);
        for (int i = 0; i < 2000; ++i) {
            Input in = TradeInput(f, kTradeSellTo);
            in.args[3] = f.Rnd(256, 268);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
void TradeSellToReal(Feed &f) { TradeReal(f, kTradeSellTo, 1500); }
void TradeImportSynthetic(Feed &f) { TradeSynthetic(f, kTradeImport, 8, 1500); }
void TradeImportReal(Feed &f) { TradeReal(f, kTradeImport, 1500); }
void TradeBuyFromSynthetic(Feed &f)
{
    TradeSynthetic(f, kTradeBuyFrom, 8, 3000);
    TradeRecord200(f, kTradeBuyFrom, 8);
}
void TradeBuyFromReal(Feed &f) { TradeReal(f, kTradeBuyFrom, 1500); }
void TradeBuyOneSynthetic(Feed &f) { TradeSynthetic(f, kTradeBuyOne, 8, 3000); }
void TradeBuyOneReal(Feed &f) { TradeReal(f, kTradeBuyOne, 1500); }
void TradeSellIntoSynthetic(Feed &f) { TradeSynthetic(f, kTradeSellInto, 8, 3000); }
void TradeSellIntoReal(Feed &f) { TradeReal(f, kTradeSellInto, 1500); }
void TradeSellOneSynthetic(Feed &f)
{
    TradeSynthetic(f, kTradeSellOne, 16, 3000);
    if (Feed::Place(kBuildings) == kBuildings) {
        return;
    }
    // The larger layout: the last storage record, whose good to begin with is 232 .. 254. The game reads that good's
    // state without checking the number: past the table, where the buildings were (0 there, so the good is passed over
    // and the count starts again at 1). Building 0's record holds the state that buys at those places.
    constexpr int kLow = 232, kHigh = 254;
    constexpr DWORD kPast = kStorageGoodStateWide + kLow - kStorageSize;
    static_assert(kStorages + 200 * kStorageSize == kBuildings && kPast + kHigh - kLow < kBuildingSize);
    for (int e = 0; e < f.Scale(); ++e) {
        RandomTradeState(f);
        for (int b = 0; b < static_cast<int>(kBuildingCount); ++b) {
            Building(f, b)[kBuildingStorageRecord] = 199;
        }
        std::memset(Building(f, 0) + kPast, 5, kHigh - kLow + 1);
        f.Commit(kBuildings, kBuildingCount * kBuildingSize);
        for (int i = 0; i < 1000; ++i) {
            if (i % 50 == 0) {
                f.At<u8>(kStorages + 199 * kStorageSize)[kStorageImportGood] = static_cast<u8>(f.Rnd(kLow, kHigh));
                f.Commit(kStorages + 199 * kStorageSize, kStorageSize);
            }
            if (!f.Compare(TradeInput(f, kTradeSellOne))) {
                return;
            }
        }
    }
}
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
                const int past = static_cast<int>(::zeus::kFigureTable.Count()); // just past the table as it is now
                current = Pick(f, {-1, past, past + 1});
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
    *f.At<s32>(kFigureCurrent) =
        wild && f.Rnd(0, 9) == 0 ? Pick(f, {-1, static_cast<int>(::zeus::kFigureTable.Count())}) : f.Rnd(0, 1999);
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

// --- the helpers many kinds of figure share: moves (figure_moves.cpp)

enum MoveHelper {
    kMoveTick, kMoveHeights, kMoveCorpse, kMoveReset, kMoveActive, kMoveHealthy, kMoveClass, kMoveCart
};

constexpr int kMoveTiles = static_cast<int>(kTileGridSize);
constexpr DWORD kMoveRouteBytes = kRoutePathCount * kRoutePathSize;

// Random state for the eight on the exe's own data. The values are drawn from what the functions test, not evenly:
// kinds around the ones the height update clears and the company tests (0x14 .. 0x40, 0xb .. 0xd, 0x27, 0x39,
// 0x43 .. 0x45), directions 0 .. 7 and 8 or more, the height countdown often 0, the heights near each other and both
// ways of the route's step against its length; every tile's terrain one of the bit combinations the height update
// tests (road 0x40 with 8 or 4, 0x400 with 0x800000, 0x10000000, 0x8000), its animation 0, 1 .. 12 or 15 .. 20, its
// building often of type 0xc7, its height -3 .. 3; the companies' two fields; the route paths; the two values
// science_names (0x4200f0) tests; the map's start and the current figure. Every grid offset a figure holds stays two
// tiles from the grid's ends, every route path 0 .. 999 and every position on it 0 .. 499, or -1 now and then, as the
// tile before and the tile's building (words the original sign-extends), so that every read is in the image.
void RandomMoveState(Feed &f)
{
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        g[kFigureRecType] = static_cast<u8>(Pick(f, {0x14, 0x19, 0x23, 0x2c, 0x39, 0x3f, 0x40, 0x27, 0x27, 0xb, 0xc, 0xd,
                                                     0x43, 0x44, 0x45, f.Rnd(0x10, 0x46), f.Rnd(0, 255)}));
        g[kFigureRecState] = static_cast<u8>(f.Rnd(0, 3));
        g[kFigureRecByte11] = static_cast<u8>(Pick(f, {f.Rnd(0, 7), f.Rnd(0, 7), f.Rnd(8, 12), 0xff, f.Rnd(0, 255)}));
        g[kFigureRecByte12] = static_cast<u8>(Pick(f, {f.Rnd(0, 7), f.Rnd(8, 12), 0xfe, f.Rnd(0, 255)}));
        const int x = f.Rnd(0, 225), y = f.Rnd(0, 225);
        Set<s16>(g, kFigureRecTileX, static_cast<s16>(x));
        Set<s16>(g, kFigureRecTileY, static_cast<s16>(y));
        Set<s16>(g, kFigureRecPostX, static_cast<s16>(f.Rnd(0, 1) ? x : f.Rnd(0, 0xffff)));
        Set<s16>(g, kFigureRecPostY, static_cast<s16>(f.Rnd(0, 2) ? y : f.Rnd(0, 0xffff)));
        Set<s16>(g, kFigureRecPrevTileX, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 225) : -1));
        Set<s16>(g, kFigureRecPrevTileY, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 225) : -1));
        g[kFigureRecByte1d] = static_cast<u8>(f.Rnd(0, 255));
        Set<u32>(g, kFigureRecGridOffset, static_cast<u32>(f.Rnd(2 * 230, kMoveTiles - 2 * 230)));
        Set<s16>(g, kFigureRecWait, static_cast<s16>(Pick(f, {f.Rnd(-5, 0), f.Rnd(0x70, 0x7f), 0x7f, 0x7fff,
                                                              f.Rnd(-32768, 32767)})));
        g[kFigureRecAction] = static_cast<u8>(Pick(f, {3, 6, 4, f.Rnd(0, 30)}));
        Set<s16>(g, kFigureRecRoutePath, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 999) : -1));
        Set<s16>(g, kFigureRecRouteStep, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 499) : -1));
        Set<s16>(g, kFigureRecRouteLength, static_cast<s16>(f.Rnd(0, 9) ? f.Rnd(0, 499) : f.Rnd(-2, 0)));
        g[kFigureRecByte40] = static_cast<u8>(f.Rnd(0, 255));
        g[kFigureRecOnRoad] = static_cast<u8>(f.Rnd(0, 255));
        Set<s16>(g, kFigureRecHealthFull, static_cast<s16>(Pick(f, {f.Rnd(0, 200), f.Rnd(-20, 20), f.Rnd(-32768, 32767)})));
        Set<s16>(g, kFigureRecHealth, static_cast<s16>(Pick(f, {f.Rnd(0, 120), f.Rnd(-20, 20), f.Rnd(-32768, 32767)})));
        Set<u16>(g, kFigureRecCrossX, static_cast<u16>(f.Rnd(0, 0xffff)));
        Set<u16>(g, kFigureRecCrossY, static_cast<u16>(Pick(f, {f.Rnd(0, 0xffff), 0, 0xffff})));
        int company = Pick(f, {0, f.Rnd(1, 99), f.Rnd(1, 99)});
        if (f.Rnd(0, 29) == 0) {
            company = Pick(f, {-1, f.Rnd(100, 103)}); // read only: the company's record stays in the image
        }
        Set<s16>(g, kFigureRecFormation, static_cast<s16>(company));
        g[kFigureRecByte65] = static_cast<u8>(f.Rnd(0, 255));
        g[kFigureRecByte77] = static_cast<u8>(Pick(f, {0, 0, 1, 2, f.Rnd(0, 255)}));
        g[kFigureRecByte78] = static_cast<u8>(Pick(f, {0, f.Rnd(0, 0x2c), f.Rnd(0, 0x2c), 0xff, f.Rnd(0, 255)}));
        g[kFigureRecByte79] = static_cast<u8>(Pick(f, {0, f.Rnd(0, 0x2c), f.Rnd(0, 0x2c), 0xff, f.Rnd(0, 255)}));
        Set<s16>(g, kFigureRecWord132, static_cast<s16>(Pick(f, {f.Rnd(-32768, 32767), 0, -1, 1})));
    }
    for (int c = 0; c < static_cast<int>(kFormationCount) + 4; ++c) {
        // Each field placed by its own address (the records past the table reach into the next one).
        const DWORD at = kFormations + static_cast<DWORD>(c) * kFormationSize;
        *f.At<s16>(at + kFormationWord82) = static_cast<s16>(f.Rnd(-3, 3));
        *f.At<u8>(at + kFormationByte93) = static_cast<u8>(f.Rnd(0, 2) ? 0 : 1);
    }
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        Set<u16>(Building(f, i), kBuildingType, static_cast<u16>(Pick(f, {0xc7, 0xc7, 0x1c7, f.Rnd(0, 0x100)})));
    }
    for (int t = 0; t < kMoveTiles; ++t) {
        *f.At<u32>(kTerrainGrid + 4 * static_cast<DWORD>(t)) = static_cast<u32>(
            Pick(f, {0, 0x40, 0x48, 0x44, 0x4c, 0x40, 0x400, 0x800400, 0x800400, 0x800000, 0x10000000, 0x400,
                     0x8000, 0x8040, 0x800448, static_cast<int>(f.Bits())}));
        *f.At<u8>(kTileAnimGrid + static_cast<DWORD>(t)) =
            static_cast<u8>(Pick(f, {0, f.Rnd(1, 12), f.Rnd(1, 12), f.Rnd(15, 20), f.Rnd(15, 20), f.Rnd(0, 255)}));
        *f.At<s16>(kBuildingGrid + 2 * static_cast<DWORD>(t)) = static_cast<s16>(f.Rnd(0, 15) ? f.Rnd(0, 3999) : -1);
        *f.At<std::int8_t>(kTileHeightGrid + static_cast<DWORD>(t)) = static_cast<std::int8_t>(f.Rnd(-3, 3));
    }
    for (DWORD k = 0; k < kMoveRouteBytes; ++k) {
        *f.At<u8>(kRoutePaths + k) = static_cast<u8>(f.Rnd(0, 255));
    }
    *f.At<s32>(kScienceMode) = Pick(f, {1, 1, 0, 2});
    *f.At<u16>(kScienceWord) = static_cast<u16>(Pick(f, {1, 1, 0}));
    *f.At<u32>(kMapStartOffset) = static_cast<u32>(Pick(f, {static_cast<int>(kMapStart), 0, f.Rnd(0, 228)}));
    *f.At<s32>(kFigureCurrent) = f.Rnd(0, 1999);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kFormations, (kFormationCount + 4) * kFormationSize);
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kTerrainGrid, 4 * kTileGridSize);
    f.Commit(kTileAnimGrid, kTileGridSize);
    f.Commit(kBuildingGrid, 2 * kTileGridSize);
    f.Commit(kTileHeightGrid, kTileGridSize);
    f.Commit(kRoutePaths, kMoveRouteBytes);
    f.Commit(kScienceMode, 4);
    f.Commit(kScienceWord, 2);
    f.Commit(kMapStartOffset, 4);
    f.Commit(kFigureCurrent, 4);
}

// On a snapshot (the game's own state), whether what the height update reads through the figure stays in the image:
// its grid offset on the grid, its route path and step near the paths, the tile it came from on the map or one off it
// and the tile's building in the array (a figure not in use has zeros there).
bool MoveFigureSane(Feed &f, int i)
{
    const u8 *p = VendorFigure(f, i);
    const s32 grid = ErrandGet32(p, kFigureRecGridOffset);
    const s16 path = ErrandGet16(p, kFigureRecRoutePath);
    const s16 step = ErrandGet16(p, kFigureRecRouteStep);
    const s16 px = ErrandGet16(p, kFigureRecPrevTileX), py = ErrandGet16(p, kFigureRecPrevTileY);
    if (grid < 0 || grid >= kMoveTiles || px < -1 || px > 228 || py < -1 || py > 228) {
        return false;
    }
    const s16 building = *f.At<s16>(kBuildingGrid + 2 * static_cast<DWORD>(grid));
    return building >= -1 && building < static_cast<s16>(kBuildingCount) && path >= -1 && path <= 1000 &&
           step >= -500 && step <= 1000;
}

// A number 0 .. top - 1 whose size is drawn first (below 2, 4, 8, ...), so that the small numbers, which the game gives
// too, come up as often as the large ones.
int BySize(Feed &f, int top)
{
    int below = 2;
    while (below < top && f.Rnd(0, 9) != 0) {
        below *= 2;
    }
    return f.Rnd(below / 4, (below < top ? below : top) - 1);
}

// A value from lo (a power of two) to top, each power-of-two bucket (lo .. 2 lo - 1, 2 lo .. 4 lo - 1, ...) as likely
// as the others: the small ones the game gives get as many calls as the large ones.
int EvenBySize(Feed &f, int lo, int top)
{
    int buckets = 0;
    for (int b = lo; b <= top; b *= 2) {
        ++buckets;
    }
    const int from = lo << f.Rnd(0, buckets - 1);
    return f.Rnd(from, from * 2 - 1 < top ? from * 2 - 1 : top);
}

// One input; false when none fits.
bool MoveInput(Feed &f, int which, Input *in)
{
    switch (which) {
    case kMoveHealthy:
        return true; // no arguments: the current figure (set by the state)
    case kMoveClass:
    case kMoveCart:
        in->args[0] = Pick(f, {f.Rnd(-5, 40), f.Rnd(0, 22), f.Rnd(0, 22), Wide(f)});
        return true;
    case kMoveActive:
        // Pure: any figure whose record is in the image; mostly the array's.
        in->args[0] = f.Rnd(0, 4) == 0 ? BySize(f, 2000) : f.Rnd(0, 9) ? f.Rnd(0, 1999) : f.Rnd(-100, 2100);
        return true;
    default:
        break;
    }
    // The four that write: only through the figure given, which is in the array.
    int g = f.Rnd(0, 7) == 0 ? (f.Rnd(0, 1) ? f.Rnd(0, 15) : f.Rnd(1984, 1999)) : f.Rnd(0, 1999);
    if (f.Snapshot() && which == kMoveHeights) {
        int tries = 0;
        while (!MoveFigureSane(f, g) && ++tries < 100) {
            g = f.Rnd(0, 1999);
        }
        if (!MoveFigureSane(f, g)) {
            return false;
        }
    }
    in->args[0] = g;
    in->inDomain = true;
    return true;
}

void MoveSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomMoveState(f);
        for (int i = 0; i < perEpoch; ++i) {
            if (which == kMoveHealthy && i % 4 == 0) {
                *f.At<s32>(kFigureCurrent) = f.Rnd(0, 1999);
                f.Commit(kFigureCurrent, 4);
            }
            if (which == kMoveHeights && i % 50 == 0) { // science_names' answer, both ways within an epoch
                *f.At<s32>(kScienceMode) = Pick(f, {1, 1, 0, 2});
                *f.At<u16>(kScienceWord) = static_cast<u16>(Pick(f, {1, 1, 0}));
                f.Commit(kScienceMode, 4);
                f.Commit(kScienceWord, 2);
            }
            Input in;
            if (MoveInput(f, which, &in) && !f.Compare(in)) {
                return;
            }
        }
    }
}
void MoveReal(Feed &f, int which, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        Input in;
        if (MoveInput(f, which, &in) && !f.Compare(in)) {
            return;
        }
    }
}
void MoveTickSynthetic(Feed &f) { MoveSynthetic(f, kMoveTick, 4, 2000); }
void MoveTickReal(Feed &f) { MoveReal(f, kMoveTick, 300); }
// Every pair of animations (the figure's tile, the next one) on a road tile with bit 8 (a building of type 0xc7) and
// with bit 4: the jump tables of the height update, entry by entry.
void MoveHeightsPairs(Feed &f)
{
    RandomMoveState(f);
    const DWORD tile = 5000;
    u8 *g = VendorFigure(f, 2);
    g[kFigureRecType] = 0x12;
    g[kFigureRecByte11] = 2; // the next tile is tile + 1
    Set<u32>(g, kFigureRecGridOffset, tile);
    Set<s16>(g, kFigureRecRouteStep, 1);
    Set<s16>(g, kFigureRecRouteLength, 0);
    f.Commit(kFigureRecords + 2 * kFigureSize, kFigureSize);
    *f.At<s32>(kScienceMode) = 1;
    *f.At<u16>(kScienceWord) = 1;
    f.Commit(kScienceMode, 4);
    f.Commit(kScienceWord, 2);
    *f.At<s16>(kBuildingGrid + 2 * tile) = 5;
    f.Commit(kBuildingGrid + 2 * tile, 2);
    Set<u16>(Building(f, 5), kBuildingType, 0xc7);
    f.Commit(kBuildings + 5 * kBuildingSize, kBuildingSize);
    for (const u32 bits : {0x48u, 0x44u}) {
        *f.At<u32>(kTerrainGrid + 4 * tile) = bits;
        f.Commit(kTerrainGrid + 4 * tile, 4);
        for (int at = 1; at <= 22; ++at) {
            for (int next = 0; next <= 22; ++next) {
                *f.At<u8>(kTileAnimGrid + tile) = static_cast<u8>(at);
                *f.At<u8>(kTileAnimGrid + tile + 1) = static_cast<u8>(next);
                f.Commit(kTileAnimGrid + tile, 2);
                Input in;
                in.args[0] = 2;
                if (!f.Compare(in)) {
                    return;
                }
            }
        }
    }
}
void MoveHeightsSynthetic(Feed &f)
{
    MoveHeightsPairs(f);
    MoveSynthetic(f, kMoveHeights, 8, 3000);
}
void MoveHeightsReal(Feed &f) { MoveReal(f, kMoveHeights, 300); }
void MoveCorpseSynthetic(Feed &f) { MoveSynthetic(f, kMoveCorpse, 2, 1000); }
void MoveCorpseReal(Feed &f) { MoveReal(f, kMoveCorpse, 300); }
void MoveResetSynthetic(Feed &f) { MoveSynthetic(f, kMoveReset, 2, 1000); }
void MoveResetReal(Feed &f) { MoveReal(f, kMoveReset, 300); }
void MoveActiveSynthetic(Feed &f) { MoveSynthetic(f, kMoveActive, 2, 2000); }
void MoveActiveReal(Feed &f) { MoveReal(f, kMoveActive, 300); }
void MoveHealthySynthetic(Feed &f) { MoveSynthetic(f, kMoveHealthy, 2, 2000); }
void MoveHealthyReal(Feed &f) { MoveReal(f, kMoveHealthy, 3); }
void MoveClassSynthetic(Feed &f) { MoveSynthetic(f, kMoveClass, 1, 2000); }
void MoveClassReal(Feed &f) { MoveReal(f, kMoveClass, 200); }
void MoveCartSynthetic(Feed &f) { MoveSynthetic(f, kMoveCart, 1, 2000); }
void MoveCartReal(Feed &f) { MoveReal(f, kMoveCart, 200); }

// --- the helpers many kinds of figure share: targets (figure_targets.cpp)

enum TargetHelper {
    kTargetSentry, kTargetPriority, kTargetNearest, kTargetLaunch, kTargetDelta, kTargetAdvanceY, kTargetAdvanceX,
    kTargetBusy, kTargetPoseidon, kTargetGod, kTargetFind, kTargetNext, kTargetAt, kTargetNear, kTargetFace,
    kTargetNear35
};

// figure_stat (0x4e1b20, still the original's) answers most items of most kinds from this table (14 dwords a kind),
// which the game fills when it starts (zeros on the exe's own data); the tower sentry's search distance is item 6.
constexpr DWORD kTargetStatTable = 0x786068;
constexpr DWORD kTargetStatTableSize = 256 * 14 * 4;
constexpr DWORD kTargetGodThis = 0xef5dc8;  // the ecx the callers of god_hostile_in_person set
constexpr DWORD kTargetOwnerThis = 0xf0e4c8; // the ecx the callers of the other two __thiscall ones set
constexpr int kTargetTiles = static_cast<int>(kTileGridSize);
constexpr int kTargetRings = 15;              // the rings of the ring offsets the state fills (960 words)
constexpr int kTargetEdge = 16 * 229;         // a figure's tile stays this far from the grid's ends

bool g_targetWild = false;
bool g_targetCompaniesOk = true; // every figure of kind 0x44 names company 0 .. 99 (figure_stat writes its byte)
int g_targetLive = 30;           // one figure in this many is alive
int g_targetBlock = 6;           // one tile in this many blocks a missile (0: none)
int g_targetX = 100, g_targetY = 100, g_targetSpread = 10; // where the figures stand

// The ring offsets as the game fills them (the same words on every snapshot of the corpus): for each distance r from
// 1 up, the tiles at that distance row by row (y, then x), each as y * 228 + x.
void TargetRingOffsets(Feed &f)
{
    int j = 0;
    for (int r = 1; r <= kTargetRings; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (dx == -r || dx == r || dy == -r || dy == r) {
                    *f.At<s16>(kRingOffsets + 2 * static_cast<DWORD>(j++)) = static_cast<s16>(dy * 228 + dx);
                }
            }
        }
    }
    f.Commit(kRingOffsets, 2 * static_cast<DWORD>(j));
}

int TargetCoordinate(Feed &f, int at)
{
    const int v = at + f.Rnd(-g_targetSpread, g_targetSpread);
    return v < 0 ? 0 : v > 227 ? 227 : v;
}

// Random state for the twelve on the exe's own data. Per state, a few figures are alive (one in 6 .. 60) and stand
// near one point (spread 3 .. 60 tiles), so that the two searches find candidates at distances around the ones they
// test and call can_launch_missile a bounded number of times; the kinds, actions and flags are drawn around the ones
// the functions test; the chains of figures on a tile go up in number (so that they end); the terrain blocks a missile
// on one tile in 0 .. 12; the companies' target and two bytes; figure_stat's table (item 6 3 .. 20, the sentry's
// distance); the gods' two bytes (all 256 a byte can name); the ring offsets; the count of enemy companies. In the
// domain (wild false) every company a figure names is 0 .. 99; wild gives a few 100 .. 103 (inside the image). clear:
// no tile blocks a missile (so that a long flight runs its 1000 rounds).
void RandomTargetState(Feed &f, bool wild, bool clear)
{
    g_targetWild = wild;
    g_targetCompaniesOk = true;
    g_targetBlock = clear ? 0 : Pick(f, {0, 3, 6, 12});
    g_targetX = f.Rnd(20, 200);
    g_targetY = f.Rnd(20, 200);
    g_targetLive = Pick(f, {6, 15, 30, 60});
    g_targetSpread = Pick(f, {3, 8, 15, 60});
    if (g_targetSpread >= 15) { // fewer candidates far apart: each costs can_launch_missile a long flight
        g_targetLive = 60;
    }
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        const bool live = f.Rnd(0, g_targetLive - 1) == 0;
        g[kFigureRecState] = static_cast<u8>(live ? 1 : Pick(f, {0, 0, 2}));
        const int kind = Pick(f, {0x28, 0x29, 0x2a, 0x3b, 0x3b, 0x3f, 0x40, 0x44, 0x43, 0xb, 0xc, 0xd, 0x31, 0x32,
                                  0x4c, f.Rnd(0x26, 0x46), f.Rnd(0, 255)});
        g[kFigureRecType] = static_cast<u8>(kind);
        g[kFigureRecByte0b] = static_cast<u8>(Pick(f, {0, 1, 1, 3, f.Rnd(0, 15), f.Rnd(0, 255)}));
        g[kFigureRecAction] = static_cast<u8>(Pick(f, {4, 5, 0xb, 0x11, 0xe, 0x10, 8, f.Rnd(0, 30), f.Rnd(0, 30)}));
        g[kFigureRecByte40] = static_cast<u8>(f.Rnd(0, 3) ? 0 : f.Rnd(1, 255));
        g[kFigureRecByte65] = static_cast<u8>(f.Rnd(0, 5) ? 0 : f.Rnd(1, 255));
        g[kFigureRecByte6e] = static_cast<u8>(Pick(f, {8, f.Rnd(0, 10), f.Rnd(0, 10)}));
        g[kFigureRecSentryWait] = static_cast<u8>(Pick(f, {0x27, 0x27, 0x28, 0x26, f.Rnd(0, 255)}));
        Set<u16>(g, kFigureRecTargetedBy, static_cast<u16>(Pick(f, {0, 0, 1, f.Rnd(0, 0xffff)})));
        Set<u32>(g, kFigureRecFlags10c, static_cast<u32>(Pick(f, {0, 0, 2, 0x10, 0x80, 0x12, static_cast<int>(f.Bits())})));
        g[kFigureRecByte130] = static_cast<u8>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 255));
        Set<u32>(g, kFigureRecClaim, static_cast<u32>(Pick(f, {f.Rnd(0, 7), f.Rnd(0, 7), f.Rnd(0, 1999)})));
        Set<s32>(g, kFigureRecCursor, Pick(f, {-1, f.Rnd(0, 60), f.Rnd(0, 1999), 1998, 1999, 2000, f.Rnd(-5, 2005)}));
        if (::zeus::kFigureTable.Count() != ::zeus::kFigureTable.count && i % 7 == 3) { // the larger table's own end
            Set<s32>(g, kFigureRecCursor, static_cast<s32>(::zeus::kFigureTable.Count()) - 2 + i % 5);
        }
        Set<s16>(g, kFigureRecTileX, static_cast<s16>(TargetCoordinate(f, g_targetX)));
        Set<s16>(g, kFigureRecTileY, static_cast<s16>(TargetCoordinate(f, g_targetY)));
        int company = Pick(f, {0, 0, f.Rnd(1, 99), f.Rnd(1, 4)}); // 1 .. 4 often: the companies a search may be held to
        if (wild && f.Rnd(0, 29) == 0) {
            company = f.Rnd(100, 103);
        }
        if (kind == 0x44 && (company < 0 || company > 99)) {
            g_targetCompaniesOk = false;
        }
        Set<s16>(g, kFigureRecFormation, static_cast<s16>(company));
        Set<u32>(g, kFigureRecGridOffset, static_cast<u32>(f.Rnd(kTargetEdge, kTargetTiles - kTargetEdge)));
        int next = 0;
        if (i + 1 < static_cast<int>(kFigureCount) && f.Rnd(0, 2) == 0) {
            next = f.Rnd(i + 1, i + 40 < 1999 ? i + 40 : 1999);
        }
        Set<s16>(g, kFigureRecNextOnTile, static_cast<s16>(next));
        Set<u16>(g, kFigureRecCrossX, static_cast<u16>(Pick(f, {f.Rnd(0, 3400), f.Rnd(0, 0xffff)})));
        Set<u16>(g, kFigureRecCrossY, static_cast<u16>(Pick(f, {f.Rnd(0, 3400), f.Rnd(0, 0xffff)})));
        Set<u16>(g, kFigureRecCrossDestX, static_cast<u16>(Pick(f, {f.Rnd(0, 3400), f.Rnd(0, 0xffff)})));
        Set<u16>(g, kFigureRecCrossDestY, static_cast<u16>(Pick(f, {f.Rnd(0, 3400), f.Rnd(0, 0xffff)})));
        if (f.Rnd(0, 3) == 0) { // there already, on one axis or both
            const int axes = f.Rnd(1, 3);
            if (axes & 1) {
                Set<u16>(g, kFigureRecCrossDestX, static_cast<u16>(ErrandGet16(g, kFigureRecCrossX)));
            }
            if (axes & 2) {
                Set<u16>(g, kFigureRecCrossDestY, static_cast<u16>(ErrandGet16(g, kFigureRecCrossY)));
            }
        }
        Set<u16>(g, kFigureRecCrossLeftX, static_cast<u16>(Pick(f, {f.Rnd(0, 300), f.Rnd(0, 0xffff)})));
        Set<u16>(g, kFigureRecCrossLeftY, static_cast<u16>(Pick(f, {f.Rnd(0, 300), f.Rnd(0, 0xffff)})));
        Set<u16>(g, kFigureRecCrossError, static_cast<u16>(Pick(f, {f.Rnd(-300, 300), f.Rnd(0, 0xffff)})));
        g[kFigureRecCrossMajor] = static_cast<u8>(Pick(f, {1, 2, 1, 2, 0, f.Rnd(0, 255)}));
    }
    for (int c = 0; c < static_cast<int>(kFormationCount) + 4; ++c) {
        // Each field placed by its own address: the records past the table (100 ..) start between the companies and
        // the next table and reach into it, which can lie elsewhere (the larger layout).
        const DWORD at = kFormations + static_cast<DWORD>(c) * kFormationSize;
        *f.At<s32>(at + kFormationTarget) = Pick(f, {0, 0, 0, -1, f.Rnd(1, 4), f.Rnd(1, 99)});
        *f.At<u8>(at + 0x69) = static_cast<u8>(f.Rnd(0, 1) ? 0 : 1);
        *f.At<u8>(at + kFormationByte6a) = static_cast<u8>(f.Rnd(0, 20));
    }
    for (int t = 0; t < kTargetTiles; ++t) {
        *f.At<s16>(kFigureGrid + 2 * static_cast<DWORD>(t)) = static_cast<s16>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 1999));
        u32 terrain = 0;
        if (g_targetBlock != 0 && f.Rnd(0, g_targetBlock - 1) == 0) {
            terrain = static_cast<u32>(Pick(f, {1, 0x4000, 0x8000, 8, 8, 8, 0xc000, 0x48}));
        }
        else if (f.Rnd(0, 7) == 0) {
            // bits it does not stop on; the building bit 8 (stopped by low bitfield bits) only in a state that blocks
            terrain = static_cast<u32>(g_targetBlock != 0 ? Pick(f, {8, 0x40, 0x400}) : Pick(f, {0x40, 0x400}));
        }
        *f.At<u32>(kTerrainGrid + 4 * static_cast<DWORD>(t)) = terrain;
        *f.At<u8>(kBitfieldsGrid + static_cast<DWORD>(t)) = static_cast<u8>(f.Rnd(0, 1) ? 0 : f.Rnd(0, 255));
    }
    for (DWORD k = 0; k < kTargetStatTableSize; k += 4) {
        *f.At<s32>(kTargetStatTable + k) = (k / 4) % 14 == 6 ? f.Rnd(3, 20) : f.Rnd(0, 20);
    }
    for (DWORD k = 0; k < 256 * kGodSize; k += kGodSize) {
        *f.At<u8>(kGods + k) = static_cast<u8>(Pick(f, {1, 1, 0, 2}));
        *f.At<u8>(kGods + k + 1) = static_cast<u8>(Pick(f, {1, 1, 0, 2}));
    }
    *f.At<s32>(kEnemyFormations) = Pick(f, {1, 1, 3, 0, -1});
    *f.At<u32>(kMapStartOffset) = kMapStart;
    *f.At<s32>(kFigureCurrent) = f.Rnd(0, 1999); // the figure fig_target_at asks figure_stat about
    f.Commit(kFigureCurrent, 4);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kFormations, (kFormationCount + 4) * kFormationSize);
    f.Commit(kFigureGrid, 2 * kTileGridSize);
    f.Commit(kTerrainGrid, 4 * kTileGridSize);
    f.Commit(kBitfieldsGrid, kTileGridSize);
    f.Commit(kTargetStatTable, kTargetStatTableSize);
    f.Commit(kGods, 256 * kGodSize);
    f.Commit(kEnemyFormations, 4);
    f.Commit(kMapStartOffset, 4);
    TargetRingOffsets(f);
}

// Every figure of kind 0x44 names company 0 .. 99 (on a snapshot looked at each time: the game's state).
bool TargetCompaniesOk(Feed &f)
{
    if (!f.Snapshot()) {
        return g_targetCompaniesOk;
    }
    for (int i = 1; i < static_cast<int>(kFigureCount); ++i) {
        const u8 *p = VendorFigure(f, i);
        const s16 company = ErrandGet16(p, kFigureRecFormation);
        if (p[kFigureRecType] == 0x44 && (company < 0 || company >= static_cast<s16>(kFormationCount))) {
            return false;
        }
    }
    return true;
}

// The chain of figures on a tile ends within 2000 steps through figures 1 .. 1999 only.
bool TargetChainOk(Feed &f, u32 tile)
{
    if (tile >= static_cast<u32>(kTargetTiles)) {
        return false;
    }
    int g = *f.At<s16>(kFigureGrid + 2 * tile);
    for (int steps = 0; g != 0; ++steps) {
        if (g < 1 || g >= static_cast<int>(kFigureCount) || steps > 2000) {
            return false;
        }
        g = ErrandGet16(VendorFigure(f, g), kFigureRecNextOnTile);
    }
    return true;
}

// find_kind3b_near reads only chains that end and tiles of the grid: the figure's tile and those of every ring it
// may look at (rings up to 15 read offsets the state fills).
bool TargetFindSane(Feed &f, int figure, int rings)
{
    if (figure < 0 || figure >= static_cast<int>(kFigureCount) || rings > kTargetRings) {
        return false;
    }
    const u32 tile = static_cast<u32>(ErrandGet32(VendorFigure(f, figure), kFigureRecGridOffset));
    if (!TargetChainOk(f, tile)) {
        return false;
    }
    for (int r = 0; r < rings; ++r) {
        const s16 end = *f.At<s16>(kRingStarts + 2 * static_cast<DWORD>(r) + 2);
        for (s16 j = *f.At<s16>(kRingStarts + 2 * static_cast<DWORD>(r)); j < end; ++j) {
            const u32 at = static_cast<u32>(*f.At<s16>(kRingOffsets + 2 * static_cast<DWORD>(j))) + tile;
            if (!TargetChainOk(f, at)) {
                return false;
            }
        }
    }
    return true;
}

int TargetFigure(Feed &f)
{
    if (f.Rnd(0, 3) == 0) {
        return BySize(f, 2000);
    }
    return f.Rnd(0, 7) == 0 ? (f.Rnd(0, 1) ? f.Rnd(0, 15) : f.Rnd(1984, 1999)) : f.Rnd(0, 1999);
}

// One input; false when none fits.
bool TargetInput(Feed &f, int which, Input *in)
{
    switch (which) {
    case kTargetSentry: {
        const int g = TargetFigure(f);
        in->args[0] = g;
        const s16 company = ErrandGet16(VendorFigure(f, g), kFigureRecFormation);
        in->inDomain = TargetCompaniesOk(f) && company >= 0 && company < static_cast<s16>(kFormationCount);
        return true;
    }
    case kTargetPriority: {
        in->args[0] = TargetFigure(f);
        in->args[1] = Pick(f, {f.Rnd(3, 15), f.Rnd(3, 15), 5, f.Rnd(0, 40), f.Rnd(-2, 2), f.Snapshot() ? 20 : 10000});
        in->inDomain = TargetCompaniesOk(f);
        return true;
    }
    case kTargetNearest: {
        const int g = TargetFigure(f);
        const u8 *p = VendorFigure(f, g);
        const bool own = f.Rnd(0, 3) != 0;
        in->args[0] = own ? ErrandGet16(p, kFigureRecTileX) : f.Rnd(-2, 229);
        in->args[1] = own ? ErrandGet16(p, kFigureRecTileY) : f.Rnd(-2, 229);
        in->args[2] = Pick(f, {6, 3, f.Rnd(0, 30), f.Rnd(-2, 2), f.Snapshot() ? 20 : 10000});
        in->args[3] = g;
        in->inDomain = TargetCompaniesOk(f);
        return true;
    }
    case kTargetLaunch: {
        int x1, y1, x2, y2;
        switch (f.Rnd(0, 5)) {
        case 0: // a long line along a row: past 1000 rounds of 8 steps when nothing stops it
            y1 = f.Rnd(1, 6);
            y2 = y1 + f.Rnd(-1, 1);
            x1 = f.Rnd(0, 20);
            x2 = x1 + f.Rnd(540, 700);
            if (f.Rnd(0, 1)) {
                const int t = x1;
                x1 = x2;
                x2 = t;
            }
            break;
        case 1: // anywhere on the map
            x1 = f.Rnd(-2, 229);
            y1 = f.Rnd(-2, 229);
            x2 = f.Rnd(-2, 229);
            y2 = f.Rnd(-2, 229);
            break;
        default: // two figures' tiles, as the searches give them
            x1 = TargetCoordinate(f, g_targetX);
            y1 = TargetCoordinate(f, g_targetY);
            x2 = f.Rnd(0, 3) ? TargetCoordinate(f, g_targetX) : x1;
            y2 = f.Rnd(0, 3) ? TargetCoordinate(f, g_targetY) : y1;
            break;
        }
        in->args[0] = x1;
        in->args[1] = y1;
        in->args[2] = x2;
        in->args[3] = y2;
        return true;
    }
    case kTargetDelta:
    case kTargetAdvanceY:
    case kTargetAdvanceX:
        in->args[0] = TargetFigure(f);
        return true;
    case kTargetBusy:
    case kTargetPoseidon:
        in->args[0] = f.Rnd(0, 9) ? f.Rnd(0, 1999) : f.Rnd(-100, 2100);
        return true;
    case kTargetGod:
        in->self = kTargetGodThis;
        in->args[0] = f.Rnd(0, 9) ? f.Rnd(0, 1999) : f.Rnd(-100, 2100);
        return true;
    case kTargetFind: {
        in->self = kTargetOwnerThis;
        for (int tries = 0; tries < 60; ++tries) {
            const int g = TargetFigure(f);
            const int rings = Pick(f, {5, 5, 5, 0, -1, 1, 2, f.Rnd(0, 15), 12, 13});
            if (TargetFindSane(f, g, rings)) {
                in->args[0] = g;
                in->args[1] = rings;
                return true;
            }
        }
        return false;
    }
    case kTargetAt: { // (x, y, limit): often a figure's own tile
        const int g = f.Rnd(0, 1999);
        const u8 *p = VendorFigure(f, g);
        const bool own = f.Rnd(0, 3) != 0;
        in->args[0] = own ? ErrandGet16(p, kFigureRecTileX) : f.Rnd(-2, 229);
        in->args[1] = own ? ErrandGet16(p, kFigureRecTileY) : f.Rnd(-2, 229);
        in->args[2] = Pick(f, {f.Rnd(3, 15), 5, f.Rnd(0, 40), f.Rnd(-2, 2), 10000});
        in->inDomain = TargetCompaniesOk(f);
        return true;
    }
    case kTargetNear: // (figure, limit)
        in->args[0] = f.Rnd(0, 1999);
        in->args[1] = Pick(f, {f.Rnd(3, 15), 5, f.Rnd(0, 40), f.Rnd(-2, 2), 10000});
        in->inDomain = TargetCompaniesOk(f);
        return true;
    case kTargetFace: { // (figure): its count (+0x36) around 20
        const int g = f.Rnd(0, 1999);
        const DWORD at = kFigureRecords + static_cast<DWORD>(g) * kFigureSize + 0x36;
        *f.At<s16>(at) = static_cast<s16>(Pick(f, {19, 19, 18, 20, 0, f.Rnd(-3, 40)}));
        f.Commit(at, 2);
        in->args[0] = g;
        in->inDomain = TargetCompaniesOk(f);
        return true;
    }
    case kTargetNear35: { // (figure, limit): a few figures of kind 0x35 with +0x68 0 or not
        for (int k = 0; k < 4; ++k) {
            const int h = f.Rnd(1, 1999);
            const DWORD at = kFigureRecords + static_cast<DWORD>(h) * kFigureSize;
            *f.At<u8>(at + kFigureRecType) = 0x35;
            *f.At<u16>(at + 0x68) = static_cast<u16>(Pick(f, {0, 0, 0, 1, f.Rnd(0, 0xffff)}));
            f.Commit(at, kFigureSize);
        }
        // Every fourth number or so from the low end of the table, which an even spread over all of it hardly tries.
        in->args[0] = f.Rnd(0, 3) ? f.Rnd(0, 1999) : f.Rnd(0, (1 << f.Rnd(1, 10)) - 1);
        in->args[1] = Pick(f, {f.Rnd(0, 40), f.Rnd(0, 300), 0x2710, 0x2711, f.Rnd(-2, 2)});
        return true;
    }
    default: { // kTargetNext
        in->self = kTargetOwnerThis;
        const int g = Pick(f, {f.Rnd(0, 7), f.Rnd(0, 7), f.Rnd(0, 1999), f.Rnd(-50, 2050), BySize(f, 2000)});
        in->args[0] = g;
        const u8 kind = VendorFigure(f, f.Rnd(1, 1999))[kFigureRecType];
        in->args[1] = Pick(f, {0x31, 0x32, 0x4c, kind, kind, f.Rnd(-1, 300)});
        return true;
    }
    }
}

void TargetSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        // Every fourth state blocks nothing (the long flights end); another fourth has companies past the table, never the
        // last one, on which the game's end values are tried.
        RandomTargetState(f, e % 4 == 2, e % 4 == 0);
        if (which == kTargetFind && e % 4 == 1) {
            // No living figure of kind 0x3b to find: the search goes through all its rings, and from the twelfth on
            // the exe's ring starts (0x5f07f4: 528, then 0, 12, ...) give one ring that is empty.
            for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
                u8 *g = VendorFigure(f, i);
                if (g[kFigureRecType] == 0x3b && g[kFigureRecAction] != 4) {
                    g[kFigureRecState] = 0;
                }
            }
            f.Commit(kFigureRecords, kFigureCount * kFigureSize);
        }
        for (int i = 0; i < perEpoch; ++i) {
            if (i % 64 == 63) { // the count of enemy companies, both ways within a state
                *f.At<s32>(kEnemyFormations) = Pick(f, {1, 1, 3, 0, -1});
                f.Commit(kEnemyFormations, 4);
            }
            Input in;
            if (TargetInput(f, which, &in) && !f.Compare(in)) {
                return;
            }
        }
    }
}
void TargetReal(Feed &f, int which, int n)
{
    g_targetWild = false;
    for (int i = 0; i < n * f.Scale(); ++i) {
        Input in;
        if (TargetInput(f, which, &in) && !f.Compare(in)) {
            return;
        }
    }
}
void TargetSentrySynthetic(Feed &f) { TargetSynthetic(f, kTargetSentry, 8, 400); }
void TargetSentryReal(Feed &f) { TargetReal(f, kTargetSentry, 200); }
void TargetPrioritySynthetic(Feed &f) { TargetSynthetic(f, kTargetPriority, 8, 150); }
void TargetPriorityReal(Feed &f) { TargetReal(f, kTargetPriority, 60); }
void TargetNearestSynthetic(Feed &f) { TargetSynthetic(f, kTargetNearest, 8, 150); }
void TargetNearestReal(Feed &f) { TargetReal(f, kTargetNearest, 60); }
void TargetLaunchSynthetic(Feed &f) { TargetSynthetic(f, kTargetLaunch, 8, 400); }
void TargetLaunchReal(Feed &f) { TargetReal(f, kTargetLaunch, 100); }
void TargetDeltaSynthetic(Feed &f) { TargetSynthetic(f, kTargetDelta, 2, 1000); }
void TargetDeltaReal(Feed &f) { TargetReal(f, kTargetDelta, 300); }
void TargetAdvanceYSynthetic(Feed &f) { TargetSynthetic(f, kTargetAdvanceY, 2, 1000); }
void TargetAdvanceYReal(Feed &f) { TargetReal(f, kTargetAdvanceY, 300); }
void TargetAdvanceXSynthetic(Feed &f) { TargetSynthetic(f, kTargetAdvanceX, 2, 1000); }
void TargetAdvanceXReal(Feed &f) { TargetReal(f, kTargetAdvanceX, 300); }
void TargetBusySynthetic(Feed &f) { TargetSynthetic(f, kTargetBusy, 2, 2000); }
void TargetBusyReal(Feed &f) { TargetReal(f, kTargetBusy, 300); }
void TargetPoseidonSynthetic(Feed &f) { TargetSynthetic(f, kTargetPoseidon, 2, 2000); }
void TargetPoseidonReal(Feed &f) { TargetReal(f, kTargetPoseidon, 300); }
void TargetGodSynthetic(Feed &f) { TargetSynthetic(f, kTargetGod, 2, 2000); }
void TargetGodReal(Feed &f) { TargetReal(f, kTargetGod, 300); }
void TargetFindSynthetic(Feed &f) { TargetSynthetic(f, kTargetFind, 4, 1000); }
void TargetFindReal(Feed &f) { TargetReal(f, kTargetFind, 300); }
void TargetNextSynthetic(Feed &f) { TargetSynthetic(f, kTargetNext, 4, 1000); }
void TargetNextReal(Feed &f) { TargetReal(f, kTargetNext, 300); }
void TargetAtSynthetic(Feed &f) { TargetSynthetic(f, kTargetAt, 8, 150); }
void TargetAtReal(Feed &f) { TargetReal(f, kTargetAt, 60); }
void TargetNearSynthetic(Feed &f) { TargetSynthetic(f, kTargetNear, 8, 150); }
void TargetNearReal(Feed &f) { TargetReal(f, kTargetNear, 60); }
void TargetFaceSynthetic(Feed &f) { TargetSynthetic(f, kTargetFace, 8, 150); }
void TargetFaceReal(Feed &f) { TargetReal(f, kTargetFace, 60); }
void TargetNear35Synthetic(Feed &f) { TargetSynthetic(f, kTargetNear35, 8, 150); }
void TargetNear35Real(Feed &f) { TargetReal(f, kTargetNear35, 60); }

// The gods, heroes and monsters: figures of those kinds with the kinds that go with them (FightState); the gods'
// records (+0: 1 makes figure_stat's item 0 of the god 10, else 9; +8 the sanctuary's building; +0x14 the god's
// number), the sanctuaries (the type that goes with the god, or another; standing; its byte +0x32) and the values
// science_names tests (FightGods).
void FightState(Feed &f)
{
    RandomTargetState(f, false, true);
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        g[kFigureRecType] = static_cast<u8>(Pick(f, {0x43, 0x43, 0x44, 0x44, 0x45, 0xb, 0xc, 0xd, 0x3d, 0x27, 0x28, 0x29,
                                                     0x2a, 0x2b, f.Rnd(0, 255)}));
        g[kFigureRecByte0b] = static_cast<u8>(Pick(f, {3, 3, 6, 12, 0, 5, 9, 7, 10, f.Rnd(0, 15), f.Rnd(0, 15)}));
        if (g[kFigureRecType] == 0x44 && ErrandGet16(g, kFigureRecFormation) > 99) {
            Set<s16>(g, kFigureRecFormation, 0);
        }
    }
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
}
void FightGods(Feed &f)
{
    const int types[14] = {0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61};
    for (int k = 0; k < 14; ++k) {
        u8 *god = f.At<u8>(kGods + static_cast<DWORD>(k) * kGodSize);
        const int building = f.Rnd(0, 6) ? 1 + k * 280 + f.Rnd(0, 200) : 0; // one of its own
        Set<s32>(god, 8, building);
        Set<s32>(god, 0x14, f.Rnd(0, 9) ? k : f.Rnd(-1, 15));
        god[0] = static_cast<u8>(Pick(f, {1, 0, 0, 2}));
        u8 *b = Building(f, building);
        Set<s16>(b, 0x10, static_cast<s16>(f.Rnd(0, 5) ? types[k] : f.Rnd(0x50, 0x62)));
        b[0] = static_cast<u8>(f.Rnd(0, 5) ? 1 : 0);
        b[0x32] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(1, 255) : 0);
        f.Commit(kBuildings + static_cast<DWORD>(building) * kBuildingSize, kBuildingSize);
    }
    f.Commit(kGods, 14 * kGodSize);
    *f.At<s32>(kScienceMode) = f.Rnd(0, 1);
    *f.At<u16>(kScienceWord) = static_cast<u16>(f.Rnd(0, 1));
    f.Commit(kScienceMode, 4);
    f.Commit(kScienceWord, 2);
}
void FightCompare(Feed &f, int n)
{
    for (int i = 0; i < n; ++i) {
        Input in;
        if (i % 20 == 0) {
            FightGods(f);
        }
        in.args[0] = TargetFigure(f);
        in.args[1] = TargetFigure(f);
        // A pair the two ask about: Apollo, whose friendship and sanctuary are the question; or an attacker of each
        // kind that counts against a god, a hero or a monster.
        if (const int plant = f.Rnd(0, 2); plant != 0) {
            u8 *g = VendorFigure(f, in.args[0]);
            u8 *t = VendorFigure(f, in.args[1]);
            g[kFigureRecType] = plant == 1 ? 0x43 : static_cast<u8>(Pick(f, {0x43, 0x44, 0x44, 0x45, 0xb, 0xc, 0xd, 0x3d,
                                                                             0x27, 0x28, 0x29, 0x2a, 0x2b}));
            g[kFigureRecByte0b] = plant == 1 ? 3 : static_cast<u8>(f.Rnd(0, 15));
            t[kFigureRecType] = static_cast<u8>(Pick(f, {0x43, 0x44, 0x44, 0x45}));
            t[kFigureRecByte0b] = static_cast<u8>(f.Rnd(0, 15));
            f.Commit(kFigureRecords + static_cast<DWORD>(in.args[0]) * kFigureSize, kFigureSize);
            f.Commit(kFigureRecords + static_cast<DWORD>(in.args[1]) * kFigureSize, kFigureSize);
        }
        in.inDomain = TargetCompaniesOk(f);
        if (!f.Compare(in)) {
            return;
        }
    }
}
void FightSynthetic(Feed &f)
{
    for (int e = 0; e < 8 * f.Scale(); ++e) {
        FightState(f);
        FightCompare(f, 500);
    }
}
void FightReal(Feed &f)
{
    // The snapshots' living figures that are gods, heroes or monsters, against each other and others.
    std::vector<int> some;
    for (int i = 1; i < static_cast<int>(kFigureCount); ++i) {
        const u8 *g = VendorFigure(f, i);
        if (g[kFigureRecState] != 0 && g[kFigureRecType] >= 0x43 && g[kFigureRecType] <= 0x45) {
            some.push_back(i);
        }
    }
    for (int i = 0; i < 200 * f.Scale(); ++i) {
        Input in;
        for (int k = 0; k < 2; ++k) {
            in.args[k] = !some.empty() && f.Rnd(0, 2) ? some[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(some.size()) - 1))]
                                                     : TargetFigure(f);
        }
        in.inDomain = TargetCompaniesOk(f);
        if (!f.Compare(in)) {
            return;
        }
    }
}

// --- the goods figures bring and the house's image group (figure_goods.cpp)

enum GoodsHelper { kGoodsInput, kGoodsDelivery, kGoodsLevel, kGoodsHouse };

constexpr DWORD kGoodsScienceMode = 0x6aa4e0, kGoodsScienceWord = 0x902bb0; // what science_names reads

// Random state for the four on the exe's own data: every building's type (mostly the seven industry types and 0x88),
// its +0x12 (the good it wants or a house's level: -1 .. 10 mostly), stocks +0x3c and +0xdc around the caps 300, 400
// and 800, +0xde (7 or not), +0xa9, the count +0xab around 4 and its main building chain (+0x38, never above the
// building's own number, so that building_main ends); every figure's kind (15 .. 19, 73 .. 75 and others) and the
// building it delivers to (0 .. 3999); science_names' two values.
void RandomGoodsState(Feed &f)
{
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        Set<u16>(b, kBuildingType, static_cast<u16>(Pick(f, {53, 54, 55, 133, 135, 136, 136, 212, f.Rnd(40, 220),
                                                              f.Rnd(0, 0xffff)})));
        Set<s16>(b, kBuildingWord12, static_cast<s16>(Pick(f, {f.Rnd(1, 9), f.Rnd(1, 9), -1, f.Rnd(-2, 12),
                                                               f.Rnd(-32768, 32767)})));
        Set<s16>(b, kBuildingStock3c, static_cast<s16>(Pick(f, {f.Rnd(0, 820), f.Rnd(280, 320), f.Rnd(380, 420),
                                                                f.Rnd(780, 820), f.Rnd(-40, 0), f.Rnd(0x7f00, 0x7fff)})));
        Set<s16>(b, kBuildingCounterDc, static_cast<s16>(Pick(f, {f.Rnd(0, 320), f.Rnd(280, 320), f.Rnd(-40, 0),
                                                                  f.Rnd(0x7f00, 0x7fff)})));
        Set<u16>(b, kBuildingWordDe, static_cast<u16>(Pick(f, {7, 7, f.Rnd(0, 10), 0x107})));
        b[kBuildingByteA9] = static_cast<u8>(f.Rnd(0, 255));
        b[kBuildingByteAb] = static_cast<u8>(Pick(f, {f.Rnd(0, 5), 4, 0xff, f.Rnd(0, 255)}));
        const int back = Pick(f, {0, 0, 0, f.Rnd(1, 3)});
        Set<s16>(b, kBuildingPrevPart, static_cast<s16>(back > i ? 0 : (back == 0 ? 0 : i - back)));
    }
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        g[kFigureRecType] = static_cast<u8>(Pick(f, {15, 16, 17, 18, 19, 73, 74, 75, 76, 14, f.Rnd(0, 255)}));
        Set<s16>(g, kFigureRecBuilding5e, static_cast<s16>(f.Rnd(0, 3999)));
    }
    *f.At<s32>(kGoodsScienceMode) = Pick(f, {1, 1, 0, 2});
    *f.At<u16>(kGoodsScienceWord) = static_cast<u16>(Pick(f, {1, 1, 0}));
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kGoodsScienceMode, 4);
    f.Commit(kGoodsScienceWord, 2);
}

bool GoodsBuildingOk(int b)
{
    return b >= 0 && b < static_cast<int>(kBuildingCount);
}

// One input; false when none fits.
bool GoodsInput(Feed &f, int which, Input *in)
{
    switch (which) {
    case kGoodsInput: {
        // The building given (the callers give a figure's +0x5e): 0 .. 3999 mostly, a few 0 or less (rejected).
        const int b = f.Rnd(0, 19) ? f.Rnd(1, 3999) : Pick(f, {0, -1, f.Rnd(-30000, -1)});
        in->args[0] = b;
        in->args[1] = Pick(f, {f.Rnd(1, 100), f.Rnd(1, 400), f.Rnd(-50, 50), Wide(f)});
        in->args[2] = Pick(f, {f.Rnd(7, 19), f.Rnd(7, 19), 18, f.Rnd(0, 25), Wide(f)});
        if (f.Snapshot() && f.Rnd(0, 1)) { // a building the good fits, now and then
            const s16 want = ErrandGet16(Building(f, b > 0 ? b : 1), kBuildingWord12);
            static const int kGood[10] = {-1, 7, 9, 10, 12, 13, 14, 18, 11, 19};
            if (want >= 1 && want <= 9) {
                in->args[2] = kGood[want];
            }
        }
        in->inDomain = b <= 0 || GoodsBuildingOk(b);
        return true;
    }
    case kGoodsDelivery: {
        const int g = f.Rnd(0, 7) == 0 ? (f.Rnd(0, 1) ? f.Rnd(0, 15) : f.Rnd(1984, 1999)) : f.Rnd(0, 1999);
        const s16 b = ErrandGet16(VendorFigure(f, g), kFigureRecBuilding5e);
        if (f.Snapshot() && !GoodsBuildingOk(b)) {
            return false;
        }
        in->args[0] = g;
        in->inDomain = GoodsBuildingOk(b);
        return true;
    }
    case kGoodsLevel:
        in->args[0] = Pick(f, {f.Rnd(0, 6), f.Rnd(0, 6), f.Rnd(0, 19), f.Rnd(-5, 25), f.Rnd(-1000, 1000)});
        return true;
    default: // kGoodsHouse
        in->args[0] = f.Rnd(0, 2) == 0 ? BySize(f, 4000) : f.Rnd(0, 9) ? f.Rnd(0, 3999) : f.Rnd(-100, 4100);
        return true;
    }
}

void GoodsSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomGoodsState(f);
        for (int i = 0; i < perEpoch; ++i) {
            if (i % 50 == 49) { // science_names' answer, both ways within a state
                *f.At<s32>(kGoodsScienceMode) = Pick(f, {1, 1, 0, 2});
                *f.At<u16>(kGoodsScienceWord) = static_cast<u16>(Pick(f, {1, 1, 0}));
                f.Commit(kGoodsScienceMode, 4);
                f.Commit(kGoodsScienceWord, 2);
            }
            Input in;
            if (GoodsInput(f, which, &in) && !f.Compare(in)) {
                return;
            }
        }
    }
}
void GoodsReal(Feed &f, int which, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        Input in;
        if (GoodsInput(f, which, &in) && !f.Compare(in)) {
            return;
        }
    }
}
void GoodsInputSynthetic(Feed &f) { GoodsSynthetic(f, kGoodsInput, 4, 3000); }
void GoodsInputReal(Feed &f) { GoodsReal(f, kGoodsInput, 300); }
void GoodsDeliverySynthetic(Feed &f) { GoodsSynthetic(f, kGoodsDelivery, 2, 2000); }
void GoodsDeliveryReal(Feed &f) { GoodsReal(f, kGoodsDelivery, 300); }
void GoodsLevelSynthetic(Feed &f) { GoodsSynthetic(f, kGoodsLevel, 2, 1000); }
void GoodsLevelReal(Feed &f) { GoodsReal(f, kGoodsLevel, 200); }
void GoodsHouseSynthetic(Feed &f) { GoodsSynthetic(f, kGoodsHouse, 2, 1000); }
void GoodsHouseReal(Feed &f) { GoodsReal(f, kGoodsHouse, 200); }

// --- the first living figure of a figure's company (matched/formation_first_living.inc)

constexpr DWORD kFirstLivingMembers = 0x8;  // the company's eight places (words, signed: a figure, 0 or less: none)
constexpr DWORD kFirstLivingFlag = 0x69;    // byte: not 0, the figure answers for itself

// Random state: every figure's company (0 .. 99, often 0) and action (4 often); every company's flag and its eight
// places (empty, 0 or less, or a figure 1 .. 1999, so that every read stays in the image), with companies whose
// places are all empty or all dying now and then.
void RandomFirstLivingState(Feed &f)
{
    for (int i = 0; i < static_cast<int>(kFigureCount); ++i) {
        u8 *g = VendorFigure(f, i);
        Set<s16>(g, kFigureRecFormation,
                 static_cast<s16>(f.Rnd(0, 19) ? Pick(f, {0, f.Rnd(1, 99), f.Rnd(1, 99)}) : -1));
        g[kFigureRecAction] = static_cast<u8>(Pick(f, {4, 4, f.Rnd(0, 30)}));
    }
    for (int c = -1; c < static_cast<int>(kFormationCount); ++c) { // -1: the record before the first (read only)
        u8 *p = f.At<u8>(kFormations + static_cast<DWORD>(c) * kFormationSize);
        p[kFirstLivingFlag] = static_cast<u8>(f.Rnd(0, 3) ? 0 : f.Rnd(1, 255));
        const int style = f.Rnd(0, 5); // 0: all empty, 1: all dying, else mixed
        for (DWORD k = 0; k < 8; ++k) {
            int m = Pick(f, {0, -1, f.Rnd(1, 1999), f.Rnd(1, 1999)});
            if (style == 0) {
                m = Pick(f, {0, -1, f.Rnd(-30000, 0)});
            }
            else if (style == 1 && m > 0) {
                VendorFigure(f, m)[kFigureRecAction] = 4;
            }
            Set<s16>(p, kFirstLivingMembers + 2 * k, static_cast<s16>(m));
        }
    }
    f.Commit(kFigureRecords, kFigureCount * kFigureSize);
    f.Commit(kFormations - kFormationSize, (kFormationCount + 1) * kFormationSize);
}

// On a snapshot: the figure's company and, when its places are looked at, every place stay in the image.
bool FirstLivingSane(Feed &f, int g)
{
    const s16 c = ErrandGet16(VendorFigure(f, g), kFigureRecFormation);
    if (c == 0) {
        return true;
    }
    if (c < 0 || c >= static_cast<s16>(kFormationCount)) {
        return false;
    }
    const u8 *p = f.At<u8>(kFormations + static_cast<DWORD>(c) * kFormationSize);
    for (DWORD k = 0; k < 8; ++k) {
        if (ErrandGet16(p, kFirstLivingMembers + 2 * k) >= static_cast<s16>(kFigureCount)) {
            return false;
        }
    }
    return true;
}

void FirstLivingSynthetic(Feed &f)
{
    for (int e = 0; e < 4 * f.Scale(); ++e) {
        RandomFirstLivingState(f);
        for (int i = 0; i < 2000; ++i) {
            Input in;
            in.args[0] = f.Rnd(0, 1999);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
void FirstLivingReal(Feed &f)
{
    for (int i = 0; i < 300 * f.Scale(); ++i) {
        const int g = f.Rnd(0, 1999);
        if (!FirstLivingSane(f, g)) {
            continue;
        }
        Input in;
        in.args[0] = g;
        if (!f.Compare(in)) {
            return;
        }
    }
}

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
        if (Feed::Place(kBuildings) != kBuildings && i % 16 == 7) { // company records far past the table's end, as in SharedPlant
            Set<s16>(p, 0x58, static_cast<s16>(5126 + i % 800));
        }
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
// The overall rating (0x432810) adds the lowest rating's value and the count below it and tells 100 or more and
// below 0 apart. The values both are picked from are the exe's own tables (seven records of 0x38 bytes from
// 0x5f00d0: a rating's index, seven values, six thresholds; 0 .. 100), which keep the sum in 0 .. 200: the event
// loop's state, and two times in three the values and thresholds of any size or around 100 (the comparison does not
// need the exe's tables, and only so is a sum below 0 reached). The indexes are left as they are.
void RatingOverallSynthetic(Feed &f)
{
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        if (i % 4 == 0) {
            f.Reset();
            RandomLoopState(f, false);
            const int kind = std::min(f.Rnd(0, 5), 3); // 0, 1: the exe's tables; 2: any size; 3 .. 5: around 100
            if (kind >= 2) {
                for (DWORD a = 0x5f00d4; a < 0x5f0278; a += 4) {
                    if ((a - 0x5f00d0) % 0x38 == 0) {
                        continue; // a rating's index
                    }
                    const int size = f.Rnd(0, 31);
                    const u32 v = size == 0 ? 0 : (1u << (size - 1)) + (f.Bits() & ((1u << (size - 1)) - 1));
                    *f.At<s32>(a) = kind == 3 ? f.Rnd(90, 130)
                                              : (f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v));
                }
                f.Commit(0x5f00d4, 0x5f0278 - 0x5f00d4);
            }
        }
        Input in;
        in.args[0] = f.Rnd(0, 1); // pushed by the callers (0 or 1 in the game), not read
        if (!f.Compare(in)) {
            return;
        }
    }
}
void LoopNoArgumentsSynthetic(Feed &f) { LoopNoArguments(f, kLoopNoArguments, 200); }
void LoopNoArgumentsReal(Feed &f) { LoopNoArguments(f, kLoopNoArguments, 3); }
void Type33Synthetic(Feed &f) { LoopSynthetic(f, kLoopType33, 1, 5000); }
void RemapSynthetic(Feed &f) { LoopSynthetic(f, kLoopRemap, 1, 5000); }

// --- the helpers the event loop and other parts of the simulation share

constexpr DWORD kSharedHeights = 0x8e01fa, kSharedFigureGrid = 0xd0d878, kSharedTrail = 0xb1e8f8;
constexpr DWORD kSharedPassA = 0x1046820, kSharedPassB = 0x105fe40, kSharedPassC = 0x1053330;
constexpr DWORD kSharedSlopeKind = 0xd00d68, kSharedSlopeSides = 0xd404b8, kSharedSlots = 0x902c10;
constexpr DWORD kSharedRandom = 0xf137d4, kSharedCopySource = 0xf9c0f4, kSharedRecords = 0xdb7baa;
constexpr DWORD kSharedForeignOn = 0x902d44;

// Random state for them, on top of the event loop's (the fields that one gives the callees they share: the storage
// records, the map's edges, the cities): the buildings' fields they read (types around the ones the tables tell
// apart, chains of links, the goods' words, the figure each one keeps), the figures' (types, states, a home, a
// building, a tile; the next figure on a tile always a higher number, so that a tile's list ends), the grids
// (heights, figures on tiles, the three floods' passable tables, the trail bits, the two slope tables), the counters
// and the population, the rules the height step and the terrain test read, the house levels' values of the three
// columns asked for, and the two values science_names tests.
void RandomSharedState(Feed &f)
{
    RandomLoopState(f, false);
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        Set<s16>(b, 0x10, static_cast<s16>(f.Rnd(0, 2) ? Pick(f, {0x3a, 0x3c, 0x3d, 0x3e, 0x3f, 0xc, 0xd, 0xe, 0x88,
                                                                  0x30, 0xd8, 0x49, 0x44, 0x45, 0x47, 0xd4, 0xd7,
                                                                  0xc7, 0x2a, 0x30, 0x48, 0x35})
                                                    : f.Rnd(0, 0x110)));
        Set<s16>(b, 0x12, static_cast<s16>(Pick(f, {0, 1, f.Rnd(0, 20), f.Rnd(1, 9), 7})));
        Set<s16>(b, 0x1c, static_cast<s16>(Pick(f, {0, f.Rnd(1, 300), f.Rnd(-50, 50), 100})));
        Set<s16>(b, 0x3a, static_cast<s16>(Pick(f, {0, f.Rnd(1, 3999), f.Rnd(1, 3999), f.Rnd(1, 3999), -1})));
        Set<s16>(b, 0x3c, static_cast<s16>(Pick(f, {0, f.Rnd(-5, 400), 400, f.Rnd(0, 800)})));
        for (int s = -1; s < 20; ++s) {
            Set<s16>(b, static_cast<DWORD>(0x56 + s * 2), static_cast<s16>(f.Rnd(-100, 3000)));
        }
        Set<u32>(b, 0x5c, static_cast<u32>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 1999)));
        Set<u32>(b, 0xc, static_cast<u32>(f.Rnd(0, 5)));
        Set<s16>(b, 0x6a, static_cast<s16>(f.Rnd(-5, 60)));
        Set<s16>(b, 0x72, static_cast<s16>(f.Rnd(-5, 60)));
        Set<s16>(b, 0xdc, static_cast<s16>(Pick(f, {f.Rnd(0, 900), 1000, 100})));
        Set<s16>(b, 0xde, static_cast<s16>(f.Rnd(0, 10)));
        Set<s16>(b, 0xf0, static_cast<s16>(f.Rnd(-2, 3)));
        Set<s16>(b, 0xf2, static_cast<s16>(f.Rnd(0, 900)));
        Set<s16>(b, 0x114, static_cast<s16>(f.Rnd(-2, 3)));
        Set<s16>(b, 0x116, static_cast<s16>(f.Rnd(0, 900)));
    }
    for (int i = 0; i < 2000; ++i) {
        u8 *p = LoopFigure(f, i);
        Set<s16>(p, 0, static_cast<s16>(f.Rnd(0, 3) || i >= 1990 ? 0 : i + f.Rnd(1, 9)));
        p[2] = static_cast<u8>(Pick(f, {0x3a, 0x2f, 0x25, 0xb, 0x27, 0x2e, 0x28, 0x29, 0x2a, 0xa, 0xe, 6, 0x33, 0x34,
                                        11, 12, 13, 57, 63, 64, f.Rnd(0, 255)}));
        p[6] = static_cast<u8>(f.Rnd(0, 2));
        Set<u32>(p, 0x20, static_cast<u32>(f.Rnd(0, 5)));
        p[0x30] = static_cast<u8>(Pick(f, {7, 8, 3, f.Rnd(0, 10)}));
        Set<s16>(p, 0x52, static_cast<s16>(f.Rnd(0, 3999)));
        Set<s16>(p, 0x54, static_cast<s16>(f.Rnd(0, 225)));
        Set<s16>(p, 0x56, static_cast<s16>(f.Rnd(0, 3) ? f.Rnd(0, 3999) : f.Rnd(0, 40)));
        Set<s16>(p, 0x58, static_cast<s16>(f.Rnd(0, 40)));
        Set<u32>(p, 0x104, f.Rnd(0, 2) ? 0u : 0x80000u);
        Set<s16>(p, 0x118, static_cast<s16>(f.Rnd(0, 225)));
    }
    for (int r = 0; r < 41; ++r) {
        *f.At<u8>(kSharedRecords + static_cast<DWORD>(r) * 0x9c) = static_cast<u8>(Pick(f, {9, f.Rnd(0, 20)}));
    }
    // The 22 foreign cities' records (0x8fbac0, 0x23c bytes each): foreign_city_flag (0x5b93a0) answers 0 when one of
    // the eight bytes at +0xbc .. +0xbf and +0xc4 .. +0xc7 names an entry of the bytes at +0x60 that is above 0.
    // foreign_city_index (0x5b9350) counts a city whose byte +0 is not 0 and that 0x42c9c0 takes: +2 not 0, 5 or 6,
    // the dword +0x170 not 0, bit 4 of +0x174 clear, the dword +0xd4 not 1.
    for (int c = 0; c < 22; ++c) {
        u8 *city = f.At<u8>(kLoopCities + static_cast<DWORD>(c) * 0x23c);
        city[2] = static_cast<u8>(Pick(f, {1, 2, 3, 4, 0, 5, 6, f.Rnd(0, 255)}));
        Set<u32>(city, 0x170, static_cast<u32>(f.Rnd(0, 3) ? f.Rnd(1, 1000) : 0));
        city[0x174] = static_cast<u8>(f.Rnd(0, 3) ? 0 : Pick(f, {4, 1, 0xff}));
        Set<u32>(city, 0xd4, static_cast<u32>(Pick(f, {0, 2, 1, f.Rnd(0, 5)})));
        for (int k = 0; k < 4; ++k) {
            city[0xbc + k] = static_cast<u8>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 31));
            city[0xc4 + k] = static_cast<u8>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 31));
        }
        for (int k = 0; k < 32; ++k) {
            city[0x60 + k] = static_cast<u8>(f.Rnd(0, 3) ? 0 : f.Rnd(1, 255));
        }
    }
    f.Commit(kLoopCities, 22 * 0x23c);
    for (DWORD t = 0; t < kLoopGridTiles; ++t) {
        *f.At<u32>(kLoopTerrain + t * 4) =
            static_cast<u32>(Pick(f, {0, 1, 2, 0x100000, 0x200000, f.Rnd(0, 0xffff), static_cast<int>(f.Bits())}));
        *f.At<std::int8_t>(kSharedHeights + t) = static_cast<std::int8_t>(f.Rnd(0, 3) ? f.Rnd(-3, 12) : f.Rnd(4, 6));
        *f.At<s16>(kSharedFigureGrid + t * 2) = static_cast<s16>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 1999));
        *f.At<s16>(kLoopGrid + t * 2) = static_cast<s16>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 3999));
        *f.At<u16>(kSharedPassB + t * 2) = static_cast<u16>(f.Rnd(0, 4) ? Pick(f, {0x11d, 0x1c, 4, 0x100, 1})
                                                                        : Pick(f, {0, 0x2000, 0x40}));
        *f.At<std::int8_t>(kSharedPassA + t) = static_cast<std::int8_t>(f.Rnd(0, 4) ? f.Rnd(0, 20) : -1);
        *f.At<u8>(kSharedPassC + t) = static_cast<u8>(f.Rnd(0, 4) ? 0xfb : f.Rnd(0, 255));
        *f.At<u32>(kSharedTrail + t * 4) = f.Bits();
        *f.At<u8>(kSharedSlopeKind + t) = static_cast<u8>(f.Rnd(0, 255));
        *f.At<u8>(kSharedSlopeSides + t) = static_cast<u8>(f.Rnd(0, 2) ? f.Rnd(0, 255) : 0);
    }
    // The 228 dwords just before the distances are flood B's last 456 words, two a dword. A dword of 0 there reads as
    // a tile before the table not yet visited: a flood that reaches it walks on past the 228 dwords declared around
    // the table (the game's map never reaches those rows; its edge is never passable). The upper word of a pair that
    // is 0 becomes 0x2000: not 0, and still not passable for flood B.
    for (DWORD t = kLoopGridTiles - 455; t < kLoopGridTiles; t += 2) {
        u16 *w = f.At<u16>(kSharedPassB) + t;
        if (w[-1] == 0 && w[0] == 0) {
            w[0] = 0x2000;
        }
    }
    for (int s = 0; s < 16; ++s) {
        f.At<s16>(kSharedSlots)[s] = static_cast<s16>(f.Rnd(0, 2) ? -1 : f.Rnd(0, 50));
    }
    // The map's width and height (footprint_tile_test, 0x4a4e70, answers 1 past them).
    *f.At<s32>(0xda2f78) = f.Rnd(0, 3) ? 226 : f.Rnd(5, 226);
    *f.At<s32>(0xda2f7c) = f.Rnd(0, 3) ? 226 : f.Rnd(5, 226);
    f.Commit(0xda2f78, 8);
    *f.At<s32>(kSharedRandom) = static_cast<s32>(f.Bits());
    *f.At<s32>(kSharedCopySource) = static_cast<s32>(f.Bits());
    *f.At<s32>(0xda23f8) = Pick(f, {1, 2, 0, 3});                    // the height step's mode
    *f.At<s32>(0x665dcc) = Pick(f, {0xb1, 0xb2, 0});                  // its rule
    *f.At<u8>(0x8f9825) = static_cast<u8>(f.Rnd(0, 1));               // its flag
    *f.At<u16>(kSharedForeignOn) = static_cast<u16>(Pick(f, {0, 1, 1}));
    *f.At<s32>(0xfe6a7c) = f.Rnd(-10, 5000);                          // the population
    *f.At<s32>(0xfeb0ec) = f.Rnd(0, 5000);                            // the highest population
    *f.At<s32>(0xfe6a8c) = 1234;                                      // the two sums 0x566d20 sets to 0
    *f.At<s32>(0xfe6a90) = -5;
    *f.At<s32>(0xfeb084) = f.Rnd(-3, 5);                              // the two counts of soldiers
    *f.At<s32>(0xfeb0c8) = f.Rnd(-3, 5);
    *f.At<u32>(0x641f74) = static_cast<u32>(Pick(f, {0, 4, 0x40000, 0x40004, 1, static_cast<int>(f.Bits())}));
    *f.At<u32>(0x641fa4) = static_cast<u32>(Pick(f, {0, 4, 0x40000, static_cast<int>(f.Bits())}));
    *f.At<s32>(0x665e2c) = Pick(f, {0, 1, 2});
    s32 *levels = f.At<s32>(kLevelTable);
    for (int l = 0; l <= 20; ++l) {
        for (int c : {5, 6, 13}) {
            levels[l * static_cast<int>(kLevelColumns) + c] = Pick(f, {f.Rnd(0, 60), f.Rnd(0, 20), 0, 100});
        }
    }
    *f.At<s32>(kScienceMode) = f.Rnd(0, 1);
    *f.At<u16>(kScienceWord) = static_cast<u16>(f.Rnd(0, 1));
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    f.Commit(kLoopFigures, 2000 * kLoopFigureSize);
    f.Commit(kSharedRecords, 41 * 0x9c);
    f.Commit(kLoopTerrain, kLoopGridTiles * 4);
    f.Commit(kSharedHeights, kLoopGridTiles);
    f.Commit(kSharedFigureGrid, kLoopGridTiles * 2);
    f.Commit(kLoopGrid, kLoopGridTiles * 2);
    f.Commit(kSharedPassA, kLoopGridTiles);
    f.Commit(kSharedPassB, kLoopGridTiles * 2);
    f.Commit(kSharedPassC, kLoopGridTiles);
    f.Commit(kSharedTrail, kLoopGridTiles * 4);
    f.Commit(kSharedSlopeKind, kLoopGridTiles);
    f.Commit(kSharedSlopeSides, kLoopGridTiles);
    f.Commit(kSharedSlots, 32);
    f.Commit(kSharedRandom, 4);
    f.Commit(kSharedCopySource, 4);
    f.Commit(0xda23f8, 4);
    f.Commit(0x665dcc, 4);
    f.Commit(0x8f9825, 1);
    f.Commit(kSharedForeignOn, 2);
    f.Commit(0xfe6a7c, 4);
    f.Commit(0xfeb0ec, 4);
    f.Commit(0xfe6a8c, 8);
    f.Commit(0xfeb084, 4);
    f.Commit(0xfeb0c8, 4);
    f.Commit(0x641f74, 4);
    f.Commit(0x641fa4, 4);
    f.Commit(0x665e2c, 4);
    f.Commit(kLevelTable, 21 * kLevelColumns * 4);
    f.Commit(kScienceMode, 4);
    f.Commit(kScienceWord, 2);
}

// Which helper: the order of the entries in kInputs.
enum SharedHelper {
    kShSoldier,
    kShAssign,
    kShMode,
    kShMargin,
    kShLinked,
    kShHeight,
    kShImageA,
    kShImageB,
    kShFootprint,
    kShForeign,
    kShPopulation,
    kShChain,
    kShChainWork,
    kShNbrFigure,
    kShAtBuilding,
    kShAllows,
    kShGoods,
    kShAccept,
    kShFigure,
    kShCategory,
    kShBuilding,
    kShFlood,
    kShNone,
    kShTwoBit,
    kShSameHeight,
    kShSlot,
    kShSlope,
};

// Whether fig_assign_slot's figure has a cycle kind whose counter is in fig_cycle_slot's block (-1 .. 366): the kind
// as fig_cycle_kind reads it from the exe's tables (by the figure's type, 0x6396b0; by its record's byte, 0x63a2c8).
// Many types' entries there are not kinds (types the game never gives a slot); science_names' answer is not read
// here, so a type whose answer may send it to the type table needs that entry in the block too.
bool SharedKindInBlock(Feed &f, int figure)
{
    const u8 *p = LoopFigure(f, figure);
    u32 flags;
    std::memcpy(&flags, p + 0x104, 4);
    if ((flags & 0x80000u) != 0) {
        return true;
    }
    const u32 type = p[2];
    const auto inBlock = [](s32 k) { return k >= -1 && k <= 366; };
    const auto byType = [&] { return inBlock(*f.At<s32>(0x6396b0 + type * 0x28)); };
    s16 record, building;
    std::memcpy(&record, p + 0x58, 2);
    std::memcpy(&building, p + 0x52, 2);
    const auto byRecord = [&](bool nineIsFixed) {
        const u32 b = *f.At<u8>(static_cast<DWORD>(static_cast<u32>(record) * 0x9cu + kSharedRecords));
        return (nineIsFixed && b == 9) || inBlock(*f.At<s32>(0x63a2c8 + b * 4));
    };
    switch (type - 0xbu) {
    case 36: {
        s16 btype;
        std::memcpy(&btype, Building(f, building) + 0x10, 2);
        return btype == 0x49 || btype == 0xd4 || btype == 0xd7 || btype == 0xc7 || byType();
    }
    case 26:
        return true;
    case 29:
        return byRecord(true);
    case 30:
    case 31:
        return byRecord(false);
    default:
        return byType();
    }
}

int SharedMapTile(Feed &f)
{
    return static_cast<int>(kMapStart) + f.Rnd(1, 224) * 228 + f.Rnd(1, 224);
}
int SharedBuilding(Feed &f)
{
    return f.Rnd(0, 20) ? f.Rnd(1, 3999) : f.Rnd(0, 15);
}
int SharedFigure(Feed &f)
{
    return f.Rnd(0, 20) ? f.Rnd(1, 1999) : f.Rnd(0, 15);
}

// One input: buildings 0 .. 3999, figures 0 .. 1999, tiles of the map (their neighbours inside the grids), the
// arguments of the others around the values their tests tell apart.
Input SharedInput(Feed &f, int which)
{
    Input in;
    switch (which) {
    case kShSoldier:
        in.args[0] = Pick(f, {0, -2, SharedFigure(f), SharedFigure(f)});
        in.args[1] = Pick(f, {0, 1, 0x100, 0x101});
        break;
    case kShAssign:
        in.args[0] = SharedFigure(f);
        in.inDomain = SharedKindInBlock(f, in.args[0]);
        return in;
    case kShFigure:
        in.args[0] = SharedFigure(f);
        break;
    case kShMode:
        in.args[0] = Pick(f, {-1, 0, 2, 4, 6, f.Rnd(-3, 9), Wide(f)});
        in.args[1] = Pick(f, {f.Rnd(-2, 9), f.Rnd(0, 6), Wide(f)});
        break;
    case kShMargin:
        in.args[0] = Pick(f, {f.Rnd(-10, 240), f.Rnd(50, 200), Wide(f)});
        in.args[1] = Pick(f, {f.Rnd(-10, 240), f.Rnd(50, 200), Wide(f)});
        in.args[2] = Pick(f, {f.Rnd(0, 6), f.Rnd(-3, 20)});
        break;
    case kShLinked:
        in.self = f.Bits();
        in.args[0] = SharedBuilding(f);
        break;
    case kShHeight:
        // A tile whose eight neighbours are in the grid: the game gives them from its map's first row (341 .. 51642).
        in.args[0] = Pick(f, {SharedMapTile(f), f.Rnd(229, 51754), f.Rnd(229, 700), f.Rnd(51300, 51754)});
        break;
    case kShNbrFigure:
        in.args[0] = SharedMapTile(f);
        in.args[1] = Pick(f, {0x3a, 0x25, 12, f.Rnd(0, 255)});
        break;
    case kShImageA:
        in.args[0] = Pick(f, {f.Rnd(-2, 15), f.Rnd(0, 13), Wide(f)});
        in.args[1] = Pick(f, {f.Rnd(-2, 3), f.Rnd(0, 1), Wide(f)});
        break;
    case kShImageB:
        in.args[0] = Pick(f, {f.Rnd(-2, 15), f.Rnd(0, 13), Wide(f)});
        in.args[1] = Pick(f, {f.Rnd(-2, 3), f.Rnd(0, 1), Wide(f)});
        in.args[2] = Pick(f, {f.Rnd(-2, 4), f.Rnd(0, 2), Wide(f)});
        break;
    case kShFootprint:
        // x and y as the game gives them: 0 .. 222.
        in.args[0] = Pick(f, {f.Rnd(0, 225), f.Rnd(0, 3), f.Rnd(200, 225)});
        in.args[1] = Pick(f, {f.Rnd(0, 225), f.Rnd(0, 3), f.Rnd(200, 225)});
        in.args[2] = Pick(f, {f.Rnd(-1, 13), f.Rnd(1, 5)});
        break;
    case kShForeign:
        in.args[0] = Pick(f, {f.Rnd(-5, 40), f.Rnd(0, 30), Wide(f)});
        break;
    case kShPopulation:
        in.args[0] = Pick(f, {f.Rnd(-200, 6000), f.Rnd(0, 100), Wide(f)});
        break;
    case kShChain:
    case kShBuilding:
        in.args[0] = SharedBuilding(f);
        break;
    case kShChainWork:
        // The good: the game gives 10 .. 21 too.
        in.args[0] = SharedBuilding(f);
        in.args[1] = Pick(f, {f.Rnd(0, 8), f.Rnd(0, 24), f.Rnd(10, 22)});
        break;
    case kShAtBuilding:
        in.args[0] = SharedFigure(f);
        in.args[1] = SharedBuilding(f);
        break;
    case kShAllows:
        // Terrains of every size (each power-of-two range of the game's) besides the bits the tests tell apart.
        in.args[0] = Pick(f, {0, 4, 0x40000, 0x40004, 2, 1, 0x100, static_cast<int>(f.Bits()), f.Rnd(0, 0xffff),
                              LoopAnySize(f, false), LoopAnySize(f, false), LoopAnySize(f, false)});
        in.args[1] = Pick(f, {0, 1, 0x100, static_cast<int>(f.Bits())});
        break;
    case kShGoods:
        in.args[0] = SharedBuilding(f);
        in.args[1] = Pick(f, {f.Rnd(-1, 24), f.Rnd(1, 22), Wide(f)});
        break;
    case kShAccept:
        in.args[0] = SharedBuilding(f);
        in.args[1] = Pick(f, {f.Rnd(-1, 11), f.Rnd(1, 9), 7, Wide(f)});
        break;
    case kShCategory:
        in.args[0] = Pick(f, {f.Rnd(0x10, 0xe0), f.Rnd(0x1a, 0xd0), Wide(f), f.Rnd(-2, 15), LoopAnySize(f, false)});
        break;
    case kShFlood:
        // The start from -1 (the game's smallest, tile 0 with the first tile 229), many near the map's corner as the
        // game gives them; the target anywhere, off the map too.
        in.args[0] = Pick(f, {f.Rnd(1, 224), f.Rnd(-1, 63), f.Rnd(-1, 3)});
        in.args[1] = Pick(f, {f.Rnd(1, 224), f.Rnd(-1, 63), f.Rnd(-1, 3)});
        in.args[2] = Pick(f, {f.Rnd(1, 224), in.args[0] + f.Rnd(-3, 3), 300, f.Rnd(-3, 200), f.Rnd(-3, 3), f.Rnd(4, 15)});
        in.args[3] = Pick(f, {f.Rnd(1, 224), in.args[1] + f.Rnd(-3, 3), -300, f.Rnd(-3, 120), f.Rnd(-3, 3), f.Rnd(4, 15)});
        break;
    case kShTwoBit:
        // The shift is twice the first argument: -1 .. 11 from the callers (the figure type table's +0xc, or 7); 16
        // and more too, where the processor takes the count modulo 32 (289 is what lies after the table's last type).
        in.args[0] = Pick(f, {f.Rnd(-1, 11), 7, -5, f.Rnd(12, 40), 289, Wide(f)});
        in.args[1] = f.Rnd(0, static_cast<int>(kLoopGridTiles) - 1);
        break;
    case kShSameHeight:
        in.args[0] = SharedMapTile(f);
        in.args[1] = f.Rnd(-1, 7);
        break;
    case kShSlot:
        in.args[0] = Pick(f, {f.Rnd(1, 8), 8, f.Rnd(9, 16), f.Rnd(0, 17)});
        in.args[1] = Pick(f, {0, 1, 0x100, 0x101});
        break;
    case kShSlope:
        in.args[0] = f.Rnd(8, 220);
        in.args[1] = f.Rnd(8, 220);
        break;
    default:
        break;
    }
    return in;
}

// Now and then before an input (a generator's own state only), what a rarer side needs: the numbers a few of them
// read without an argument drawn again; the building's figure living there, of type 0x3a; a figure of the type asked
// for standing on the tile, on one of its neighbours; a building of type 0x88 asked for good 7 (its second set of
// fields); the tile and its eight neighbours at one height.
void SharedPlant(Feed &f, int which, Input &in)
{
    if (f.Snapshot() || f.Rnd(0, 2) != 0) {
        return;
    }
    const auto commit = [&](DWORD at, DWORD size) { f.Commit(at, size); };
    switch (which) {
    case kShSoldier:
        *f.At<s32>(0xfeb084) = f.Rnd(-2, 2);
        *f.At<s32>(0xfeb0c8) = f.Rnd(-2, 2);
        commit(0xfeb084, 4);
        commit(0xfeb0c8, 4);
        break;
    case kShAllows:
        *f.At<u32>(0x641f74) = static_cast<u32>(Pick(f, {0, 4, 0x40000, 0x40004, 1, static_cast<int>(f.Bits())}));
        *f.At<u32>(0x641fa4) = static_cast<u32>(Pick(f, {0, 4, 0x40000, static_cast<int>(f.Bits())}));
        *f.At<s32>(0x665e2c) = Pick(f, {0, 1, 2});
        commit(0x641f74, 4);
        commit(0x641fa4, 4);
        commit(0x665e2c, 4);
        break;
    case kShForeign:
        *f.At<u16>(kSharedForeignOn) = static_cast<u16>(Pick(f, {0, 1, 1}));
        commit(kSharedForeignOn, 2);
        break;
    case kShChainWork: {
        // A chain holding exactly its limit: type 0x30 or 0x3a (8 parts, 3200) or 0x3d (15 parts, 6000), each part
        // counted (+0x12 not 0) with 400.
        const int type = Pick(f, {0x30, 0x3a, 0x3d});
        const int parts = type == 0x3d ? 15 : 8;
        int at = in.args[0];
        Set<s16>(Building(f, at), 0x10, static_cast<s16>(type));
        for (int i = 0; i < parts; ++i) {
            const int next = f.Rnd(1, 3999);
            Set<s16>(Building(f, at), 0x3a, static_cast<s16>(next));
            commit(kBuildings + static_cast<DWORD>(at) * kBuildingSize, kBuildingSize);
            at = next;
            Set<s16>(Building(f, at), 0x12, 1);
            Set<s16>(Building(f, at), 0x3c, 400);
            commit(kBuildings + static_cast<DWORD>(at) * kBuildingSize, kBuildingSize);
        }
        break;
    }
    case kShAssign:
    case kShFigure:
    case kShCategory:
        // science_names (0x4200f0) answers 1 for [0x6aa4e0] 1 and the word [0x902bb0] 1.
        *f.At<s32>(kScienceMode) = f.Rnd(0, 1);
        *f.At<u16>(kScienceWord) = static_cast<u16>(f.Rnd(0, 1));
        commit(kScienceMode, 4);
        commit(kScienceWord, 2);
        // In the larger layout also company records the table does not have, below 0 and so far past its end that the
        // address would be a route's in the game's own layout: the original counts them from the table's new start.
        if (which == kShFigure && Feed::Place(kBuildings) != kBuildings && f.Rnd(0, 7) == 0) {
            u8 *p = LoopFigure(f, in.args[0]);
            p[2] = static_cast<u8>(f.Rnd(0x28, 0x2a));
            Set<s16>(p, 0x58, static_cast<s16>(f.Rnd(0, 2) ? f.Rnd(5126, 6000) : f.Rnd(-40, -1)));
            Set<u32>(p, 0x104, 0);
            commit(kLoopFigures + static_cast<DWORD>(in.args[0]) * kLoopFigureSize, kLoopFigureSize);
        }
        break;
    case kShPopulation:
        *f.At<s32>(0xfe6a7c) = f.Rnd(-10, 5000);
        *f.At<s32>(0xfeb0ec) = f.Rnd(0, 5000);
        commit(0xfe6a7c, 4);
        commit(0xfeb0ec, 4);
        break;
    case kShHeight: {
        *f.At<s32>(0xda23f8) = Pick(f, {1, 2, 0, 3});
        *f.At<s32>(0x665dcc) = Pick(f, {0xb1, 0xb2, 0});
        *f.At<u8>(0x8f9825) = static_cast<u8>(f.Rnd(0, 1));
        commit(0xda23f8, 4);
        commit(0x665dcc, 4);
        commit(0x8f9825, 1);
        if (f.Rnd(0, 1)) {
            const std::int8_t h = static_cast<std::int8_t>(f.Rnd(-2, 10));
            for (int k = -1; k < 8; ++k) {
                const DWORD at = kSharedHeights + static_cast<DWORD>(in.args[0] + (k < 0 ? 0 : *f.At<s32>(0x5d91a8 + static_cast<DWORD>(k) * 4)));
                *f.At<std::int8_t>(at) = static_cast<std::int8_t>(h + (k < 0 ? f.Rnd(-3, 3) : f.Rnd(0, 1)));
                commit(at, 1);
            }
        }
        break;
    }
    case kShLinked: {
        const int fig = f.Rnd(1, 1999);
        u8 *b = Building(f, in.args[0]);
        Set<u32>(b, 0x5c, static_cast<u32>(fig));
        commit(kBuildings + static_cast<DWORD>(in.args[0]) * kBuildingSize + 0x5c, 4);
        // The game keeps a figure's number at +0x5c in buildings of type 0x5d (the shift test renumbers it there): most
        // inputs say so, or the larger layout's renumbering leaves the number pointing at an empty record.
        if (f.Rnd(0, 3)) {
            Set<s16>(b, 0x10, 0x5d);
            commit(kBuildings + static_cast<DWORD>(in.args[0]) * kBuildingSize + 0x10, 2);
        }
        u8 *p = LoopFigure(f, fig);
        p[2] = static_cast<u8>(f.Rnd(0, 4) ? 0x3a : f.Rnd(0, 255));
        p[6] = static_cast<u8>(f.Rnd(0, 4) ? 1 : 0);
        p[0x30] = static_cast<u8>(Pick(f, {7, 8, 3, f.Rnd(0, 10)}));
        Set<s16>(p, 0x56, static_cast<s16>(f.Rnd(0, 4) ? in.args[0] : f.Rnd(0, 3999)));
        commit(kLoopFigures + static_cast<DWORD>(fig) * kLoopFigureSize, 0x58);
        break;
    }
    case kShNbrFigure: {
        const int fig = f.Rnd(1, 1999);
        const int k = f.Rnd(0, 7);
        const DWORD at = kSharedFigureGrid + static_cast<DWORD>(in.args[0] + *f.At<s32>(0x5d9240 + static_cast<DWORD>(k) * 4)) * 2;
        *f.At<s16>(at) = static_cast<s16>(fig);
        commit(at, 2);
        in.args[1] = f.Rnd(0, 255);
        u8 *p = LoopFigure(f, fig);
        Set<s16>(p, 0, 0);
        p[2] = static_cast<u8>(f.Rnd(0, 4) ? in.args[1] : f.Rnd(0, 255));
        p[0x30] = static_cast<u8>(f.Rnd(0, 4) ? 8 : f.Rnd(0, 10));
        const int tile = in.args[0] - static_cast<int>(kMapStart);
        Set<s16>(p, 0x54, static_cast<s16>(tile % 228 + (f.Rnd(0, 4) ? 0 : 1)));
        Set<s16>(p, 0x118, static_cast<s16>(tile / 228));
        commit(kLoopFigures + static_cast<DWORD>(fig) * kLoopFigureSize, kLoopFigureSize);
        break;
    }
    case kShAccept: {
        u8 *b = Building(f, in.args[0]);
        Set<s16>(b, 0x10, 0x88);
        Set<s16>(b, 0xde, static_cast<s16>(f.Rnd(0, 4) ? 7 : f.Rnd(0, 10)));
        Set<s16>(b, 0xdc, static_cast<s16>(f.Rnd(0, 400)));
        Set<s16>(b, 0xf0, static_cast<s16>(f.Rnd(-1, 2)));
        Set<s16>(b, 0xf2, static_cast<s16>(f.Rnd(0, 400)));
        commit(kBuildings + static_cast<DWORD>(in.args[0]) * kBuildingSize, kBuildingSize);
        in.args[1] = f.Rnd(0, 4) ? 7 : f.Rnd(1, 9);
        break;
    }
    default:
        break;
    }
}

void SharedSynthetic(Feed &f, int which, int epochs, int perEpoch)
{
    for (int e = 0; e < epochs * f.Scale(); ++e) {
        RandomSharedState(f);
        for (int i = 0; i < perEpoch; ++i) {
            Input in = SharedInput(f, which);
            SharedPlant(f, which, in);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
void SharedReal(Feed &f, int which, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(SharedInput(f, which))) {
            return;
        }
    }
}

// A flood over a map open everywhere, from (x, y) with the target off the map (the flood runs out): the queue's tail
// and head go round. The three floods' tables lie end to end with the distances (A's ends where C's begins, B's where
// the distances begin, the distances where the queue begins), so each flood's own table is opened, and only it. B's
// words are opened for all three: the dwords before the distances read as distances are then not 0, and the queue's
// first entries past the table are 7 (both are tiles outside the table that the flood must see as visited). Then
// The map's first tile stays the game's (229, kMapStart): the game's own arguments (x and y from -1) are given on
// these states too, and with a first tile of 0 they would start the flood before the table. A setup's tile
// 228 * y + x is then reached as x - 1, y - 1. `extra` of the dwords before the distances set to 0 (as many tiles before the table become open to floods A and C,
// so the queue takes more than the table's count), and the tiles `blocked` closed.
bool FloodOpen(Feed &f, int rule, int x, int y, int extra, std::initializer_list<int> blocked)
{
    RandomSharedState(f);
    for (DWORD i = 0; i < kLoopGridTiles + 0x200; ++i) {
        f.At<u16>(kSharedPassB - 0x400)[i] = 0x11d;
    }
    f.Commit(kSharedPassB - 0x400, (kLoopGridTiles + 0x200) * 2);
    if (rule == 0) {
        std::memset(f.At<u8>(kSharedPassA - 0x400), 0, kLoopGridTiles + 0x400);
        f.Commit(kSharedPassA - 0x400, kLoopGridTiles + 0x400);
    }
    else if (rule == 2) {
        std::memset(f.At<u8>(kSharedPassC - 0x400), 0xfb, kLoopGridTiles + 0x800);
        f.Commit(kSharedPassC - 0x400, kLoopGridTiles + 0x800);
    }
    for (DWORD i = 0; i < 0x200; ++i) {
        *f.At<u32>(0x1079460 + (kLoopGridTiles + i) * 4) = 7;
    }
    f.Commit(0x1079460 + kLoopGridTiles * 4, 0x800);
    if (extra > 0) {
        std::memset(f.At<u8>(0x1079460 - static_cast<DWORD>(extra) * 4), 0, static_cast<size_t>(extra) * 4);
        f.Commit(0x1079460 - static_cast<DWORD>(extra) * 4, static_cast<DWORD>(extra) * 4);
    }
    for (int b : blocked) {
        const DWORD tile = static_cast<DWORD>(b);
        if (rule == 0) {
            *f.At<std::int8_t>(kSharedPassA + tile) = -1;
            f.Commit(kSharedPassA + tile, 1);
        }
        else if (rule == 1) {
            f.At<u16>(kSharedPassB)[tile] = 0;
            f.Commit(kSharedPassB + tile * 2, 2);
        }
        else {
            *f.At<u8>(kSharedPassC + tile) = 0;
            f.Commit(kSharedPassC + tile, 1);
        }
    }
    Input in;
    in.args[0] = x;
    in.args[1] = y;
    in.args[2] = 300;
    in.args[3] = -300;
    return f.Compare(in);
}
// Which neighbour is the one queued at the tail's wrap, from a simulation of the floods' order on this layout (tiles
// as 228 * y + x of the table, given as x - 1, y - 1 below): from (113, 0) the south one; from (0, 0) the west one;
// from (113, 227) with four or five tiles before the table open (floods A and C) the east one; from (60, 200) with the
// tiles 173 and 175 of the first row closed and two before the table open (A and C) the north one.
void FloodSynthetic(Feed &f, int rule)
{
    SharedSynthetic(f, kShFlood, 20, 60);
    if (!FloodOpen(f, rule, 112, -1, 0, {}) || !FloodOpen(f, rule, -1, -1, 0, {}) ||
        !FloodOpen(f, rule, 112, 226, 4, {}) || !FloodOpen(f, rule, 112, 226, 5, {}) ||
        !FloodOpen(f, rule, 59, 199, 2, {173, 175}) || !FloodOpen(f, rule, -1, -1, 0, {})) {
        return;
    }
    for (int i = 0; i < 8 * f.Scale(); ++i) {
        if (!FloodOpen(f, rule, f.Rnd(-1, 226), f.Rnd(-1, 226), f.Rnd(0, 2) ? 0 : f.Rnd(1, 228), {})) {
            return;
        }
    }
}
void FloodASynthetic(Feed &f) { FloodSynthetic(f, 0); }
void FloodBSynthetic(Feed &f) { FloodSynthetic(f, 1); }
void FloodCSynthetic(Feed &f) { FloodSynthetic(f, 2); }
void FloodReal(Feed &f) { SharedReal(f, kShFlood, 10); }

// The searches that run a flood first (war_and_moves.cpp): the shared state, then what they read besides: the eight
// points (0x902bc4, x above 0 or not, and their y), the target the companies go for (0xfeaff0, 0xfeaff4), the
// companies' tile (+0x2e, +0x30), and soldiers (kinds 0x28 .. 0x2a) among the figures, standing or not.
// which: 0 a company (form_near_bld), 1 a figure (fig_nearest_of8), 2 a tile (fig_near_reach), 3 a figure
// (fig_free_water), 4 a tile inside the map's border and a figure (roam_adj_roads). For the last two also kinds 0x18
// and 6 (which leave a water tile free) and the kinds roaming tells apart, and buildings of the types it tests.
// fig_free_water: the figure somewhere on the map, near its edges at times, standing alone on its tile at times; a
// map smaller than the figure's place at times; water (terrain bit 2) around it, with figures on some water tiles:
// kinds 0x18 and 6 (which leave it free) and others, one or a chain of two.
void FreeWaterAround(Feed &f, int figure)
{
    u8 *g = VendorFigure(f, figure);
    const int x = Pick(f, {f.Rnd(0, 227), f.Rnd(0, 4), f.Rnd(223, 227), f.Rnd(0, 227)});
    const int y = Pick(f, {f.Rnd(0, 227), f.Rnd(0, 4), f.Rnd(223, 227), f.Rnd(0, 227)});
    *reinterpret_cast<s16 *>(g + 0x14) = static_cast<s16>(x);
    *reinterpret_cast<s16 *>(g + 0x16) = static_cast<s16>(y);
    const int offset = *f.At<s32>(0xda2f80);
    const int tile = Pick(f, {offset + y * 228 + x, offset + y * 228 + x, f.Rnd(0, 51983)});
    *reinterpret_cast<s32 *>(g + 0x20) = tile;
    f.Commit(kFigureRecords + static_cast<DWORD>(figure) * kFigureSize, kFigureSize);
    if (tile >= 0 && tile < 51984) {
        *f.At<s16>(0xd0d878 + static_cast<DWORD>(tile) * 2) =
            static_cast<s16>(Pick(f, {figure, figure, 0, f.Rnd(1, 1999)}));
        f.Commit(0xd0d878 + static_cast<DWORD>(tile) * 2, 2);
    }
    if (f.Rnd(0, 5) == 0) {
        *f.At<s32>(0xda2f78) = Pick(f, {f.Rnd(1, 228), x, x + 1});
        *f.At<s32>(0xda2f7c) = Pick(f, {f.Rnd(1, 228), y, y + 1});
        f.Commit(0xda2f78, 8);
    }
    const bool dry = f.Rnd(0, 4) == 0;
    for (int dy = -5; dy <= 5; ++dy) {
        for (int dx = -5; dx <= 5; ++dx) {
            const int t = offset + (y + dy) * 228 + (x + dx);
            if (t < 0 || t >= 51984) {
                continue;
            }
            u8 *terrain = f.At<u8>(0xcce128 + static_cast<DWORD>(t) * 4);
            *terrain = static_cast<u8>(dry ? (*terrain & ~4u) : (f.Rnd(0, 2) ? (*terrain | 4u) : (*terrain & ~4u)));
            f.Commit(0xcce128 + static_cast<DWORD>(t) * 4, 1);
            int on = Pick(f, {0, 0, f.Rnd(1, 1999), f.Rnd(1, 1999)});
            if (dx == 0 && dy == 0) {
                continue;
            }
            *f.At<s16>(0xd0d878 + static_cast<DWORD>(t) * 2) = static_cast<s16>(on);
            f.Commit(0xd0d878 + static_cast<DWORD>(t) * 2, 2);
            for (int k = 0; on > 0 && k < 2; ++k) {
                u8 *h = VendorFigure(f, on);
                h[0x0a] = static_cast<u8>(Pick(f, {0x18, 0x18, 6, 6, f.Rnd(0, 0x50)}));
                const int next = k == 0 ? Pick(f, {0, 0, f.Rnd(1, 1999)}) : 0;
                *reinterpret_cast<s16 *>(h + 0x08) = static_cast<s16>(next);
                f.Commit(kFigureRecords + static_cast<DWORD>(on) * kFigureSize, kFigureSize);
                on = next;
            }
        }
    }
}

// roam_adj_roads: the figure of a kind it tells apart (or one whose kind has two bits at 0x6396a4), the tile's own
// bit 28 at times; each of the eight tiles around: what the figure may walk on, a building (bit 3) of a type it tests,
// and the two-bit fields at 0xb1e8f8.
void RoamAround(Feed &f, int tile, int figure)
{
    u8 *g = VendorFigure(f, figure);
    g[0x0a] = static_cast<u8>(Pick(f, {0x42, 0x43, 0x43, 0x45, 0x45, 0x16, 0x1b, 7, 8, 0x0f, 0x10, 0x1a, 0x1d, 0x20,
                                        0x26, 0x3c, 0x41, 0x48, f.Rnd(0, 0x4d)}));
    f.Commit(kFigureRecords + static_cast<DWORD>(figure) * kFigureSize, kFigureSize);
    u32 *own = f.At<u32>(0xcce128 + static_cast<DWORD>(tile) * 4);
    *own = f.Rnd(0, 1) ? (*own | 0x10000000u) : (*own & ~0x10000000u);
    f.Commit(0xcce128 + static_cast<DWORD>(tile) * 4, 4);
    for (const int step : {-229, -228, -227, -1, 1, 227, 228, 229}) {
        const DWORD t = static_cast<DWORD>(tile + step);
        u32 terrain = 0;
        for (const u32 bit : {0x40u, 0x40u, 8u, 8u, 0x400u, 0x10000000u}) {
            if (f.Rnd(0, 2) == 0) {
                terrain |= bit;
            }
        }
        *f.At<u32>(0xcce128 + t * 4) = Pick(f, {static_cast<int>(terrain), static_cast<int>(terrain), f.Rnd(0, 0x7fff)});
        f.Commit(0xcce128 + t * 4, 4);
        const int b = f.Rnd(1, 3999);
        *f.At<s16>(0xd26e98 + t * 2) = static_cast<s16>(b);
        f.Commit(0xd26e98 + t * 2, 2);
        *f.At<s16>(0x92e658 + static_cast<DWORD>(b) * 0x118 + 0x10) =
            static_cast<s16>(Pick(f, {0x63, 0x64, 0x6a, 0x72, 0x73, 0x83, 0x83, 0x7b, 0xa4, 0xa4, f.Rnd(0, 0x110)}));
        f.Commit(0x92e658 + static_cast<DWORD>(b) * 0x118 + 0x10, 2);
        *f.At<s32>(0xb1e8f8 + t * 4) = f.Rnd(0, 3) ? f.Rnd(0, 0x7fff) * 0x10001 : Pick(f, {0, -1, 0x55555555});
        f.Commit(0xb1e8f8 + t * 4, 4);
    }
}

Input WarFloodInput(Feed &f, int which)
{
    Input in;
    if (which == 0) {
        in.args[0] = f.Rnd(0, 1) ? 0 : f.Rnd(0, 99); // the game's runs gave only the first company
        // the target: anywhere, or at a corner, so that buildings lie on both sides of it and level with it
        *f.At<s32>(0xfeaff0) = Pick(f, {f.Rnd(-2, 229), 0, f.Rnd(0, 20), f.Rnd(200, 229)});
        *f.At<s32>(0xfeaff4) = Pick(f, {f.Rnd(-2, 229), 0, f.Rnd(0, 20), f.Rnd(200, 229)});
        f.Commit(0xfeaff0, 8);
        if (f.Rnd(0, 3) == 0) { // the company's tile closed in (its eight neighbours -1 in flood A's grid): the flood
                                // stays on it, so no building is reached
            const u32 c = 0xdb7b40 + static_cast<DWORD>(in.args[0]) * 0x9c;
            const int tile = *f.At<s32>(0xda2f80) + *f.At<s16>(c + 0x2e) + *f.At<s16>(c + 0x30) * 228;
            for (int d : {-229, -228, -227, -1, 1, 227, 228, 229}) {
                if (tile + d >= 0 && tile + d < 228 * 228) {
                    *f.At<std::int8_t>(kSharedPassA + static_cast<DWORD>(tile + d)) = -1;
                    f.Commit(kSharedPassA + static_cast<DWORD>(tile + d), 1);
                }
            }
        }
    }
    else if (which == 1) {
        in.args[0] = f.Rnd(0, 1999);
        in.args[1] = f.Rnd(-2, 2); // pushed by the callers, not read
        if (f.Rnd(0, 3) == 0) { // the figure's own tile 0xff at 0x1053330: the flood (0x58d540) ends at once, every
                                // distance 0, so no point is reached
            const u8 *g = VendorFigure(f, in.args[0]);
            const int x = *reinterpret_cast<const s16 *>(g + 0x14), y = *reinterpret_cast<const s16 *>(g + 0x16);
            const int tile = *f.At<s32>(0xda2f80) + x + y * 228;
            if (tile >= 0 && tile < 228 * 228) {
                *f.At<u8>(0x1053330 + static_cast<DWORD>(tile)) = 0xff;
                f.Commit(0x1053330 + static_cast<DWORD>(tile), 1);
            }
        }
    }
    else if (which == 2) { // often a soldier's own row or column, or its tile; on the map, whose first tile is (-1, -1)
        const u8 *g = VendorFigure(f, f.Rnd(1, 1999));
        const int gx = *reinterpret_cast<const s16 *>(g + 0x14), gy = *reinterpret_cast<const s16 *>(g + 0x16);
        const int how = f.Rnd(0, 5);
        in.args[0] = std::clamp(how == 0 || how == 2 ? gx : (how == 1 ? gx + f.Rnd(-4, 4) : f.Rnd(-1, 226)), -1, 226);
        in.args[1] = std::clamp(how == 1 || how == 2 ? gy : (how == 0 ? gy + f.Rnd(-4, 4) : f.Rnd(-1, 226)), -1, 226);
    }
    else if (which == 3) {
        in.args[0] = f.Rnd(0, 1999);
        FreeWaterAround(f, in.args[0]);
    }
    else {
        in.args[0] = f.Rnd(1, 226) * 228 + f.Rnd(1, 226);
        // the figure: as often in each range 2^b .. 2^(b+1) - 1 as in another, three times in four
        const int b = f.Rnd(0, 10);
        in.args[1] = f.Rnd(0, 3) == 0 ? f.Rnd(0, 1999) : std::min(f.Rnd(b == 0 ? 0 : 1 << b, (2 << b) - 1), 1999);
        RoamAround(f, in.args[0], in.args[1]);
    }
    return in;
}
void WarFloodState(Feed &f)
{
    RandomSharedState(f);
    const bool none = f.Rnd(0, 5) == 0; // one state in six without a point (every x 0 or less)
    for (DWORD k = 0; k < 8; ++k) {
        *f.At<s16>(0x902bc4 + 2 * k) =
            static_cast<s16>(none ? Pick(f, {0, -1, f.Rnd(-300, 0)})
                                  : Pick(f, {f.Rnd(1, 227), f.Rnd(1, 227), 0, -1, f.Rnd(-300, 300)}));
        *f.At<s16>(0x902bd4 + 2 * k) = static_cast<s16>(f.Rnd(0, 227));
    }
    f.Commit(0x902bc4, 32);
    *f.At<s32>(0xfeaff0) = f.Rnd(-2, 229);
    *f.At<s32>(0xfeaff4) = f.Rnd(-2, 229);
    f.Commit(0xfeaff0, 8);
    for (DWORD c = 0; c < 100; ++c) {
        *f.At<s16>(0xdb7b40 + c * 0x9c + 0x2e) = static_cast<s16>(f.Rnd(0, 227));
        *f.At<s16>(0xdb7b40 + c * 0x9c + 0x30) = static_cast<s16>(f.Rnd(0, 227));
    }
    f.Commit(0xdb7b40, 100 * 0x9c);
    for (int i = 1; i < 2000; ++i) {
        u8 *g = VendorFigure(f, i);
        if (f.Rnd(0, 3) == 0) {
            g[kFigureRecType] = static_cast<u8>(Pick(f, {0x28, 0x29, 0x2a, 0x2b, 0x27, 0x18, 6, 0x42, 0x43, 0x45, 0x16,
                                                         0x1b, f.Rnd(0, 0x50)}));
            g[kFigureRecState] = static_cast<u8>(Pick(f, {1, 1, 1, 0, 2}));
            g[kFigureRecAction] = static_cast<u8>(Pick(f, {4, f.Rnd(0, 30), f.Rnd(0, 30)}));
            g[0x65] = static_cast<u8>(f.Rnd(0, 3) ? 0 : 1);
        }
    }
    f.Commit(kFigureRecords, 2000 * kFigureSize);
    for (int b = 1; b < 4000; ++b) {
        if (f.Rnd(0, 2) == 0) {
            *f.At<s16>(0x92e658 + static_cast<DWORD>(b) * 0x118 + 0x10) =
                static_cast<s16>(Pick(f, {0x63, 0x64, 0x6a, 0x72, 0x73, 0x83, 0x7b, 0xa4, f.Rnd(0, 0x110)}));
        }
        // its x and y (form_near_bld measures them against the target)
        *f.At<s16>(0x92e658 + static_cast<DWORD>(b) * 0x118 + 6) = static_cast<s16>(f.Rnd(0, 227));
        *f.At<s16>(0x92e658 + static_cast<DWORD>(b) * 0x118 + 8) = static_cast<s16>(f.Rnd(0, 227));
    }
    f.Commit(0x92e658, 4000 * 0x118);
}
void WarFloodSynthetic(Feed &f, int which)
{
    for (int e = 0; e < 12 * f.Scale(); ++e) {
        WarFloodState(f);
        if (e % 2 == 0) { // flood B open everywhere (as FloodOpen does), so that many soldiers are reached
            for (DWORD i = 0; i < kLoopGridTiles + 0x200; ++i) {
                f.At<u16>(kSharedPassB - 0x400)[i] = 0x11d;
            }
            f.Commit(kSharedPassB - 0x400, (kLoopGridTiles + 0x200) * 2);
            for (DWORD i = 0; i < 0x200; ++i) {
                *f.At<u32>(0x1079460 + (kLoopGridTiles + i) * 4) = 7;
            }
            f.Commit(0x1079460 + kLoopGridTiles * 4, 0x800);
        }
        if (e % 6 == 4) { // no point at all (fig_nearest_of8 gives -1 at once)
            for (DWORD k = 0; k < 8; ++k) {
                *f.At<s16>(0x902bc4 + 2 * k) = static_cast<s16>(-static_cast<int>(k));
            }
            f.Commit(0x902bc4, 16);
        }
        for (int i = 0; i < (which == 0 ? 20 : 30); ++i) {
            if (!f.Compare(WarFloodInput(f, which))) {
                return;
            }
        }
    }
}
void WarFloodReal(Feed &f, int which)
{
    for (int i = 0; i < (which == 0 ? 6 : 20) * f.Scale(); ++i) {
        if (!f.Compare(WarFloodInput(f, which))) {
            return;
        }
    }
}
void FormationNearSynthetic(Feed &f) { WarFloodSynthetic(f, 0); }
void FormationNearReal(Feed &f) { WarFloodReal(f, 0); }
void PointsSynthetic(Feed &f) { WarFloodSynthetic(f, 1); }
void PointsReal(Feed &f) { WarFloodReal(f, 1); }
void WarReachSynthetic(Feed &f) { WarFloodSynthetic(f, 2); }
void WarReachReal(Feed &f) { WarFloodReal(f, 2); }
void FreeWaterSynthetic(Feed &f) { WarFloodSynthetic(f, 3); }
void FreeWaterReal(Feed &f) { WarFloodReal(f, 3); }
void RoamSidesSynthetic(Feed &f) { WarFloodSynthetic(f, 4); }
void RoamSidesReal(Feed &f) { WarFloodReal(f, 4); }

void SharedNone(Feed &f, int n)
{
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Snapshot() && i % 8 == 0) {
            RandomSharedState(f);
        }
        Input in;
        if (!f.Compare(in)) {
            return;
        }
    }
}

void ShSoldierSynthetic(Feed &f) { SharedSynthetic(f, kShSoldier, 4, 1500); }
void ShSoldierReal(Feed &f) { SharedReal(f, kShSoldier, 1000); }
void ShAssignSynthetic(Feed &f) { SharedSynthetic(f, kShAssign, 4, 1500); }
void ShAssignReal(Feed &f) { SharedReal(f, kShAssign, 1000); }
void ShModeSynthetic(Feed &f) { SharedSynthetic(f, kShMode, 1, 5000); }
void ShMarginSynthetic(Feed &f) { SharedSynthetic(f, kShMargin, 4, 1500); }
void ShMarginReal(Feed &f) { SharedReal(f, kShMargin, 1000); }
void ShLinkedSynthetic(Feed &f) { SharedSynthetic(f, kShLinked, 4, 1500); }
void ShLinkedReal(Feed &f) { SharedReal(f, kShLinked, 1000); }
void ShHeightSynthetic(Feed &f) { SharedSynthetic(f, kShHeight, 4, 1500); }
void ShHeightReal(Feed &f) { SharedReal(f, kShHeight, 1000); }
void ShImageASynthetic(Feed &f) { SharedSynthetic(f, kShImageA, 1, 3000); }
void ShImageBSynthetic(Feed &f) { SharedSynthetic(f, kShImageB, 1, 3000); }
// Also each size with a count of tiles of 0 in the exe's table (0x5f079e; every size has tiles there): the original
// returns 1 at once.
void ShFootprintSynthetic(Feed &f)
{
    SharedSynthetic(f, kShFootprint, 4, 1500);
    RandomSharedState(f);
    for (int n = 1; n <= 11 && f.Writable(0x5f079e + static_cast<DWORD>(n) * 2); ++n) {
        s16 *count = f.At<s16>(0x5f079e + static_cast<DWORD>(n) * 2);
        const s16 kept = *count;
        *count = 0;
        f.Commit(0x5f079e + static_cast<DWORD>(n) * 2, 2);
        Input in;
        in.args[0] = f.Rnd(1, 220);
        in.args[1] = f.Rnd(1, 220);
        in.args[2] = n;
        const bool ok = f.Compare(in);
        *count = kept;
        f.Commit(0x5f079e + static_cast<DWORD>(n) * 2, 2);
        if (!ok) {
            return;
        }
    }
}
void ShFootprintReal(Feed &f) { SharedReal(f, kShFootprint, 1000); }
void ShForeignSynthetic(Feed &f) { SharedSynthetic(f, kShForeign, 6, 500); }
void ShForeignReal(Feed &f) { SharedReal(f, kShForeign, 500); }
void ShPopulationSynthetic(Feed &f) { SharedSynthetic(f, kShPopulation, 4, 1000); }
void ShPopulationReal(Feed &f) { SharedReal(f, kShPopulation, 500); }
void ShChainSynthetic(Feed &f) { SharedSynthetic(f, kShChain, 4, 1500); }
void ShChainReal(Feed &f) { SharedReal(f, kShChain, 1000); }
void ShChainWorkSynthetic(Feed &f) { SharedSynthetic(f, kShChainWork, 4, 1500); }
void ShChainWorkReal(Feed &f) { SharedReal(f, kShChainWork, 1000); }
void ShNbrFigureSynthetic(Feed &f) { SharedSynthetic(f, kShNbrFigure, 4, 1500); }
void ShNbrFigureReal(Feed &f) { SharedReal(f, kShNbrFigure, 1000); }
void ShAtBuildingSynthetic(Feed &f) { SharedSynthetic(f, kShAtBuilding, 4, 1500); }
void ShAtBuildingReal(Feed &f) { SharedReal(f, kShAtBuilding, 1000); }
void ShAllowsSynthetic(Feed &f) { SharedSynthetic(f, kShAllows, 4, 1500); }
void ShAllowsReal(Feed &f) { SharedReal(f, kShAllows, 1000); }
void ShGoodsSynthetic(Feed &f) { SharedSynthetic(f, kShGoods, 4, 1500); }
void ShGoodsReal(Feed &f) { SharedReal(f, kShGoods, 1000); }
void ShAcceptSynthetic(Feed &f) { SharedSynthetic(f, kShAccept, 4, 1500); }
void ShAcceptReal(Feed &f) { SharedReal(f, kShAccept, 1000); }
void ShFigureSynthetic(Feed &f) { SharedSynthetic(f, kShFigure, 4, 1500); }
void ShFigureReal(Feed &f) { SharedReal(f, kShFigure, 1000); }
void ShCategorySynthetic(Feed &f) { SharedSynthetic(f, kShCategory, 4, 1000); }
void ShCategoryReal(Feed &f) { SharedReal(f, kShCategory, 500); }
void ShBuildingSynthetic(Feed &f) { SharedSynthetic(f, kShBuilding, 4, 1500); }
void ShBuildingReal(Feed &f) { SharedReal(f, kShBuilding, 1000); }
void ShNoneSynthetic(Feed &f) { SharedNone(f, 200); }
void ShNoneReal(Feed &f) { SharedNone(f, 3); }
void ShTwoBitSynthetic(Feed &f) { SharedSynthetic(f, kShTwoBit, 4, 1500); }
void ShTwoBitReal(Feed &f) { SharedReal(f, kShTwoBit, 1000); }
void ShSameHeightSynthetic(Feed &f) { SharedSynthetic(f, kShSameHeight, 4, 1500); }
void ShSameHeightReal(Feed &f) { SharedReal(f, kShSameHeight, 1000); }
void ShSlotSynthetic(Feed &f) { SharedSynthetic(f, kShSlot, 4, 1500); }
void ShSlotReal(Feed &f) { SharedReal(f, kShSlot, 1000); }
void ShSlopeSynthetic(Feed &f) { SharedSynthetic(f, kShSlope, 4, 1500); }
void ShSlopeReal(Feed &f) { SharedReal(f, kShSlope, 1000); }

// --- whether a tile can be reached from another (route_reach.cpp)
//
// The nine searches differ in what lets a tile through: the terrain (0xcce128), a mask over the route bits (0x105fe40)
// or the walls' byte (0x1039d10). The state: those three tables at random, about four tiles in five open for the one
// asked for, with each way the others can fail; the queue's first words not 0, since they are read as the distances of
// the tiles past the table's end, and the words before the distances (the route bits' last 456) not 0 in pairs for
// the same reason: a search that left both ends of the table would walk on through memory that is not the search's.
// The neighbours outside the table that are let through (the original writes there; a start on the row above the
// map does it on the game's own saves) have their own inputs, ReachOutside.

constexpr int kReachRoadRule = 0, kReachWallRule = -1; // any other rule is the mask
constexpr DWORD kReachTiles = kLoopGridTiles;

void ReachState(Feed &f, int rule, bool open)
{
    RandomLoopState(f, false);
    const u32 ignored = ~0x1d7fdc0fu; // the terrain bits the roads' rule does not look at
    for (DWORD t = 0; t < kReachTiles; ++t) {
        const bool in = open || f.Rnd(0, 4) != 0;
        u32 terrain = static_cast<u32>(f.Bits());
        if (rule == kReachRoadRule && in) {
            terrain = 0x800u | (terrain & ignored);
        }
        else if (rule == kReachRoadRule) { // the road's bit missing, or another one with it
            const u32 other = 1u << static_cast<u32>(Pick(f, {0, 3, 10, 12, 14, 16, 22, 24, 28}));
            terrain = (terrain & ignored) | static_cast<u32>(Pick(f, {0, 0x800 | static_cast<int>(other), static_cast<int>(other)}));
        }
        *f.At<u32>(kTerrainGrid + t * 4) = terrain;
        u16 bits = static_cast<u16>(f.Bits());
        if (rule > 0) {
            const u16 mask = static_cast<u16>(rule);
            bits = static_cast<u16>(bits & ~mask);
            if (in) { // one bit of the mask, or all of them
                u16 one = mask;
                for (int k = f.Rnd(0, 12); k > 0 && (one & (one - 1)) != 0; --k) {
                    one = static_cast<u16>(f.Rnd(0, 1) ? one & (one - 1) : one & -one);
                }
                bits = static_cast<u16>(bits | one);
            }
        }
        *f.At<u16>(kRoutingBits + t * 2) = bits;
        *f.At<std::int8_t>(kRoutingWalls + t) =
            static_cast<std::int8_t>(in ? f.Rnd(0, 2) : Pick(f, {-1, -1, 3, 127, -128}));
    }
    for (DWORD t = kReachTiles - 455; t < kReachTiles; t += 2) { // the upper word of each pair
        u16 *w = f.At<u16>(kRoutingBits) + t;
        if (w[-1] == 0 && w[0] == 0) {
            w[0] = 0x2000; // not 0, and in none of the masks
        }
    }
    for (DWORD i = 0; i < 0x200; ++i) {
        *f.At<u32>(kRoutingQueue + i * 4) = 7;
    }
    // Past the walls' bytes: no wall there, so that a search that takes tile 0 (the queue's first word is then 0, the
    // distance of the first tile past the table) does not go on there.
    std::memset(f.At<u8>(kRoutingWalls + kReachTiles), 0xff, 0x400);
    f.Commit(kRoutingWalls + kReachTiles, 0x400);
    *f.At<u32>(kRoutingSearchCount) = static_cast<u32>(f.Bits());
    f.Commit(kTerrainGrid, kReachTiles * 4);
    f.Commit(kRoutingBits, kReachTiles * 2);
    f.Commit(kRoutingWalls, kReachTiles);
    f.Commit(kRoutingQueue, 0x800);
    f.Commit(kRoutingSearchCount, 4);
}

Input ReachInput(int x1, int y1, int x2, int y2)
{
    Input in;
    in.args[0] = x1;
    in.args[1] = y1;
    in.args[2] = x2;
    in.args[3] = y2;
    return in;
}

// The start from -1 (the smallest the game gives: tile 0, the map's first tile being 229); the target near the start,
// anywhere, (0, 0) as 0x4f8448 gives it, or before the table (below 0: the search runs out and the answer is 0).
Input ReachRandom(Feed &f)
{
    const int x = Pick(f, {f.Rnd(1, 224), f.Rnd(-1, 63), f.Rnd(-1, 3)});
    const int y = Pick(f, {f.Rnd(1, 224), f.Rnd(-1, 63), f.Rnd(-1, 3)});
    switch (f.Rnd(0, 7)) {
    case 7: // a target just before the table, as the game gives (-2, -2)
        return ReachInput(x, y, Pick(f, {-2, -2, -1, -3}), Pick(f, {-2, -2, -1, -3}));
    case 5:
    case 6: // coordinates of every size, the small ones too
        return ReachInput(f.Rnd(0, 1) ? BySize(f, 225) : x, f.Rnd(0, 1) ? BySize(f, 225) : y, BySize(f, 225),
                          BySize(f, 225));
    case 0: return ReachInput(x, y, f.Rnd(0, 224), f.Rnd(0, 224));
    case 1: return ReachInput(x, y, 0, 0);
    case 2: return ReachInput(x, y, 300, -300);
    default: return ReachInput(x, y, x + f.Rnd(-6, 6), y + f.Rnd(-6, 6));
    }
}

// Every tile open and a target before the table: the search takes every tile, so the queue's tail and its head go
// round. Which neighbour is the one queued at the tail's last place, from a simulation of the search on this layout
// (the map's first tile 229): from tile 113 (112, -1) the south one, from tile 0 (-1, -1) the west one, from the
// place right after the table (-1, 227) the east one, and from there with tile 115 closed the north one. A start
// after the table is one tile more than the table has; its distance is the queue's first word, inside the declared
// memory.
bool ReachOpen(Feed &f, int rule, int x, int y, int closed)
{
    ReachState(f, rule, true);
    if (closed >= 0) {
        const DWORD t = static_cast<DWORD>(closed);
        *f.At<u32>(kTerrainGrid + t * 4) = 0;
        *f.At<u16>(kRoutingBits + t * 2) = 0;
        *f.At<std::int8_t>(kRoutingWalls + t) = -1;
        f.Commit(kTerrainGrid + t * 4, 4);
        f.Commit(kRoutingBits + t * 2, 2);
        f.Commit(kRoutingWalls + t, 1);
    }
    return f.Compare(ReachInput(x, y, 300, -300));
}

// One tile and one neighbour outside the table, everything else closed: from tile 200 (199, -1) north to tile -28, whose
// distance is a dword of the route bits' end; from tile 51757 (0, 226) south to tile 51985, whose distance is the
// queue's second word, the place the same step then writes (the masks read the first tiles' distances there, so only
// the roads and the walls let it through); and the targets around 0: tile 0 reached, tile -1 (its distance not 0).
bool ReachOutside(Feed &f, int rule)
{
    const auto set = [&](DWORD t, bool in) {
        *f.At<u32>(kTerrainGrid + t * 4) = in ? 0x800u : 0u;
        *f.At<u16>(kRoutingBits + t * 2) = static_cast<u16>(in && rule > 0 ? rule : 0x2000);
        *f.At<std::int8_t>(kRoutingWalls + t) = static_cast<std::int8_t>(in ? 1 : -1);
        f.Commit(kTerrainGrid + t * 4, 4);
        f.Commit(kRoutingBits + t * 2, 2);
        f.Commit(kRoutingWalls + t, 1);
    };
    const auto closed = [&] {
        ReachState(f, rule, false);
        for (DWORD t = 0; t < kReachTiles; ++t) {
            *f.At<u32>(kTerrainGrid + t * 4) = 0;
            *f.At<u16>(kRoutingBits + t * 2) = 0x2000;
            *f.At<std::int8_t>(kRoutingWalls + t) = -1;
        }
        f.Commit(kTerrainGrid, kReachTiles * 4);
        f.Commit(kRoutingBits, kReachTiles * 2);
        f.Commit(kRoutingWalls, kReachTiles);
    };
    closed();
    set(static_cast<DWORD>(200 - 228), true);
    *f.At<u32>(kRoutingDistanceGrid - 28 * 4) = 0;
    f.Commit(kRoutingDistanceGrid - 28 * 4, 4);
    if (!f.Compare(ReachInput(199, -1, 300, -300))) {
        return false;
    }
    set(static_cast<DWORD>(200 - 228), false);
    closed();
    if (rule <= 0) {
        const DWORD t = 51985;
        const u32 terrain = *f.At<u32>(kTerrainGrid + t * 4);
        const std::int8_t wall = *f.At<std::int8_t>(kRoutingWalls + t);
        *f.At<u32>(kTerrainGrid + t * 4) = 0x800;
        *f.At<std::int8_t>(kRoutingWalls + t) = 1;
        *f.At<u32>(kRoutingQueue + 4) = 0;
        f.Commit(kTerrainGrid + t * 4, 4);
        f.Commit(kRoutingWalls + t, 1);
        f.Commit(kRoutingQueue + 4, 4);
        if (!f.Compare(ReachInput(0, 226, 300, -300))) {
            return false;
        }
        *f.At<u32>(kTerrainGrid + t * 4) = terrain;
        *f.At<std::int8_t>(kRoutingWalls + t) = wall;
        f.Commit(kTerrainGrid + t * 4, 4);
        f.Commit(kRoutingWalls + t, 1);
    }
    set(0, true);
    return f.Compare(ReachInput(0, -1, -1, -1)) && f.Compare(ReachInput(0, -1, -2, -1));
}

void ReachSynthetic(Feed &f, int rule)
{
    if (!ReachOutside(f, rule)) {
        return;
    }
    for (int e = 0; e < 12 * f.Scale(); ++e) {
        ReachState(f, rule, false);
        for (int i = 0; i < 100; ++i) {
            if (!f.Compare(ReachRandom(f))) {
                return;
            }
        }
    }
    if (!ReachOpen(f, rule, 112, -1, -1) || !ReachOpen(f, rule, -1, -1, -1) || !ReachOpen(f, rule, -1, 227, -1) ||
        !ReachOpen(f, rule, -1, 227, 115)) {
        return;
    }
    for (int i = 0; i < 6 * f.Scale(); ++i) {
        if (!ReachOpen(f, rule, f.Rnd(-1, 226), f.Rnd(-1, 226), f.Rnd(0, 1) ? -1 : f.Rnd(0, 51983))) {
            return;
        }
    }
}
template <int Rule> void ReachBy(Feed &f) { ReachSynthetic(f, Rule); }
void ReachReal(Feed &f)
{
    for (int i = 0; i < 12 * f.Scale(); ++i) {
        if (!f.Compare(ReachRandom(f))) {
            return;
        }
    }
}

// --- the five fills and the region labels (route_flood.cpp)
//
// The fills are the search above with other ends, on the same states (ReachState with the fill's mask). 0x5883e0 has a
// target and takes ReachInput; 0x58b3c0 none (the two extra arguments are not its own). Each queue-wrap setup makes one
// of the four neighbours the one at the tail's last place; with the bit 1 in the mask (0x17d, 0x11d) the tiles past
// the table are let through where their words, the distances, are odd, which moves it: (113, -1) gives the west one
// there.
//
// The three with a list (0x588b20, 0x58a4d0, 0x58a8c0) get it as a caller buffer (kBufferArgs): room for 4000
// entries (the longest list a caller hands in is 0xb16bb4's, 3999 places, 0x4a89fe), filled with tiles of the map and
// a few that are not; an input of their own then writes tiles near its start at the front. n from 0 to the buffer's
// length; below 0 only where it is safe: 0x58a8c0 compares nothing then, 0x58a4d0 reads its first entry at
// list + (n - 1) * 4 and stops at the first one that is the tile (n = 1 - 0x40000000 + k reads the k-th entry first,
// set to the start: found at a place below 0, the answer 0), and 0x588b20 marks from n - 1 down to 0 with no stop (n
// below 0 would run through 2^32 entries: never given).

constexpr DWORD kSpreadListBytes = 4000 * 4;
enum SpreadKind { kSpreadListed, kSpreadLast, kSpreadFirst };

void SpreadListFill(Feed &f, DWORD address, DWORD size)
{
    const u32 first = *f.At<u32>(kMapStartOffset);
    for (DWORD o = 0; o + 4 <= size; o += 4) {
        *f.At<s32>(address + o) = f.Rnd(0, 9) ? static_cast<s32>(first + static_cast<u32>(f.Rnd(0, 225)) * 228u +
                                                                  static_cast<u32>(f.Rnd(0, 225)))
                                              : Pick(f, {-1, -229, 0, 0xcb10, 0xcb0f, f.Rnd(-100000, 100000)});
    }
}

// An input of a list fill: the buffer from Feed::Buffers, its first entries tiles near (x, y) (some the start itself)
// or none of them; n as given.
Input SpreadListInput(Feed &f, int x, int y, int n, int nearCount)
{
    Input in;
    in.args[0] = x;
    in.args[1] = y;
    in.args[3] = n;
    f.Buffers(in);
    if (in.bufferCount > 0 && nearCount > 0) {
        const DWORD list = in.buffers[0].address;
        const u32 start = *f.At<u32>(kMapStartOffset) + static_cast<u32>(y) * 228u + static_cast<u32>(x);
        for (int k = 0; k < nearCount && k < 4000; ++k) {
            const int dx = f.Rnd(-6, 6), dy = f.Rnd(-6, 6);
            *f.At<u32>(list + static_cast<DWORD>(k) * 4) =
                f.Rnd(0, 7) ? start + static_cast<u32>(dy) * 228u + static_cast<u32>(dx) : start;
        }
        f.Commit(list, static_cast<DWORD>(nearCount < 4000 ? nearCount : 4000) * 4);
    }
    return in;
}

Input SpreadListRandom(Feed &f, int kind)
{
    const int x = Pick(f, {f.Rnd(1, 224), f.Rnd(-1, 63), f.Rnd(-1, 3)});
    const int y = Pick(f, {f.Rnd(1, 224), f.Rnd(-1, 63), f.Rnd(-1, 3)});
    const int even = EvenBySize(f, 16, 4000); // (the game's lists of 16 .. 1194 entries, each bucket enough calls)
    int n = Pick(f, {0, 1, 2, f.Rnd(3, 12), f.Rnd(13, 200), f.Rnd(1, 4000), even, even, even, even});
    if (kind == kSpreadFirst && f.Rnd(0, 9) == 0) {
        n = Pick(f, {-1, -2, f.Rnd(-4000, -3), static_cast<int>(0x80000000u)});
    }
    if (kind == kSpreadLast && f.Rnd(0, 9) == 0) { // the k-th entry read first, at a place below 0
        const int k = f.Rnd(0, 3999);
        Input in = SpreadListInput(f, x, y, 1 - 0x40000000 + k, 0);
        if (in.bufferCount > 0) {
            *f.At<u32>(in.buffers[0].address + static_cast<DWORD>(k) * 4) =
                *f.At<u32>(kMapStartOffset) + static_cast<u32>(y) * 228u + static_cast<u32>(x);
            f.Commit(in.buffers[0].address + static_cast<DWORD>(k) * 4, 4);
        }
        return in;
    }
    const int nearCount = Pick(f, {0, f.Rnd(1, 4), f.Rnd(1, 40)});
    return SpreadListInput(f, x, y, n, n > 0 ? (nearCount < n ? nearCount : n) : 0);
}

// The marks the random states do not reach: for 0x588b20 the start on tile 0xcb11, whose mark is read where
// the count of searches is (that count + 1 below 0 and not), and list entries below 0 and past the table (the fill
// writes those); for all three a list of the start alone, and n 0.
bool SpreadListEdges(Feed &f, int kind, int mask)
{
    ReachState(f, mask, false);
    if (kind == kSpreadListed) {
        const int past = 0xcb11 - *f.At<s32>(kMapStartOffset); // (past, 0) is tile 0xcb11
        for (const u32 count : {0x90000000u, 0x7ffffffeu, 0x41u}) {
            *f.At<u32>(kRoutingSearchCount) = count;
            f.Commit(kRoutingSearchCount, 4);
            if (!f.Compare(SpreadListInput(f, past, 0, 0, 0))) {
                return false;
            }
        }
        Input in = SpreadListInput(f, 30, 30, 5, 0);
        if (in.bufferCount > 0) {
            const s32 entries[5] = {-1, 0xcb10, 0xcb0f, 0, -229};
            std::memcpy(f.At<s32>(in.buffers[0].address), entries, sizeof entries);
            f.Commit(in.buffers[0].address, sizeof entries);
        }
        if (!f.Compare(in)) {
            return false;
        }
    }
    return f.Compare(SpreadListInput(f, 40, 40, 1, 1)) && f.Compare(SpreadListInput(f, 40, 40, 0, 0));
}

// Every tile open, the row before the table closed (the words before the route bits are its tiles'; what the exe's
// data holds there would decide which neighbour is the one at the tail's last place), one tile closed if asked.
void SpreadOpenState(Feed &f, int mask, int closed)
{
    ReachState(f, mask, true);
    std::memset(f.At<u8>(kRoutingBits - 228 * 2), 0, 228 * 2);
    f.Commit(kRoutingBits - 228 * 2, 228 * 2);
    if (closed >= 0) {
        *f.At<u16>(kRoutingBits + static_cast<DWORD>(closed) * 2) = 0;
        f.Commit(kRoutingBits + static_cast<DWORD>(closed) * 2, 2);
    }
}

bool SpreadListOpen(Feed &f, int kind, int mask, int x, int y, int closed)
{
    SpreadOpenState(f, mask, closed);
    // One entry no tile ever is (the list is looked at on every tile taken).
    Input in = SpreadListInput(f, x, y, kind == kSpreadLast ? 0 : 1, 0);
    if (in.bufferCount > 0) {
        *f.At<s32>(in.buffers[0].address) = -9;
        f.Commit(in.buffers[0].address, 4);
    }
    return f.Compare(in);
}

template <int Kind, int Mask> void SpreadListSynthetic(Feed &f)
{
    if (!SpreadListEdges(f, Kind, Mask)) {
        return;
    }
    for (int e = 0; e < 12 * f.Scale(); ++e) {
        ReachState(f, Mask, false);
        for (int i = 0; i < 60; ++i) {
            if (!f.Compare(SpreadListRandom(f, Kind))) {
                return;
            }
        }
    }
    if (!SpreadListOpen(f, Kind, Mask, 112, -1, -1) || !SpreadListOpen(f, Kind, Mask, -1, -1, -1) ||
        !SpreadListOpen(f, Kind, Mask, -1, 227, -1) || !SpreadListOpen(f, Kind, Mask, -1, 227, 115) ||
        !SpreadListOpen(f, Kind, Mask, 113, -1, -1)) {
        return;
    }
    for (int i = 0; i < 4 * f.Scale(); ++i) {
        if (!SpreadListOpen(f, Kind, Mask, f.Rnd(-1, 226), f.Rnd(-1, 226), f.Rnd(0, 1) ? -1 : f.Rnd(0, 51983))) {
            return;
        }
    }
}
template <int Kind> void SpreadListReal(Feed &f)
{
    for (int i = 0; i < 12 * f.Scale(); ++i) {
        if (!f.Compare(SpreadListRandom(f, Kind))) {
            return;
        }
    }
}

// 0x5883e0 and 0x58b3c0: the search's own inputs with their mask, and the fifth wrap setup.
template <int Mask> void SpreadReachSynthetic(Feed &f)
{
    const struct {
        int x, y, closed;
    } setups[] = {{112, -1, -1}, {-1, -1, -1}, {-1, 227, -1}, {-1, 227, 115}, {113, -1, -1}};
    for (const auto &s : setups) {
        SpreadOpenState(f, Mask, s.closed);
        if (!f.Compare(ReachInput(s.x, s.y, 300, -300))) {
            return;
        }
    }
    ReachSynthetic(f, Mask);
}

// The region labels (0x492120): tile offsets (not x, y) and a label whose low byte is written. The state: the route
// bits with one of 0x4, 0x100, 0x10c, 0xc or 8 alone on most tiles (8 lets through only where the terrain has 0x400,
// at random), none of 0x10c on the table's outer ring (the map's own edge: nothing leaves the table), about one tile
// in seven labelled already, the numbers at 0x91d880 .. 0x91d888 at random (the run past 30 or not, the sub-label).
// Its own inputs besides: a label with the low byte 0 (no tile is ever done: two open tiles take turns until the count
// of 0xcb10, eax 0xcb11), an open square of 80 x 80 from its middle (the head of the ring of 1000 goes round), one of
// 200 x 200 (the tail runs over the head), and the next tile below 0 (a tile of the first row whose north neighbour
// before the table is open: it is labelled before the tables, outside the declared memory, so that input is not in
// the domain).
constexpr DWORD kRegionNumbers = 0x91d880;

void RegionState(Feed &f, int openOf100)
{
    u16 *bits = f.At<u16>(kRoutingBits);
    u32 *terrain = f.At<u32>(kTerrainGrid);
    u8 *labels = f.At<u8>(0xc4f288), *sub = f.At<u8>(0xc42778);
    for (DWORD t = 0; t < kLoopGridTiles; ++t) {
        const DWORD x = t % 228, y = t / 228;
        const bool edge = x == 0 || y == 0 || x == 227 || y == 227;
        u16 w = static_cast<u16>(f.Bits() & 0xfef3u); // none of 0x10c
        if (!edge && f.Rnd(1, 100) <= openOf100) {
            w = static_cast<u16>(w | static_cast<u16>(Pick(f, {4, 0x100, 0x10c, 8, 8, 0xc})));
        }
        bits[t] = w;
        terrain[t] = f.Bits() & (f.Rnd(0, 1) ? 0xffffffffu : ~0x400u);
        labels[t] = static_cast<u8>(f.Rnd(0, 6) ? 0 : f.Rnd(1, 255));
        sub[t] = static_cast<u8>(f.Bits());
    }
    *f.At<u32>(kRegionNumbers) = static_cast<u32>(f.Rnd(0, 50));
    *f.At<s32>(kRegionNumbers + 4) = Pick(f, {0, 0, 29, 31, -5});
    *f.At<u32>(kRegionNumbers + 8) = static_cast<u32>(f.Rnd(0, 300));
    f.Commit(kRoutingBits, kLoopGridTiles * 2);
    f.Commit(kTerrainGrid, kLoopGridTiles * 4);
    f.Commit(0xc4f288, kLoopGridTiles);
    f.Commit(0xc42778, kLoopGridTiles);
    f.Commit(kRegionNumbers, 12);
}

Input RegionInput(int tile, int label, bool inDomain = true)
{
    Input in;
    in.args[0] = tile;
    in.args[1] = label;
    in.inDomain = inDomain;
    return in;
}

// A tile of the table's columns and rows 1 .. 226, and a label.
Input RegionRandom(Feed &f)
{
    const int tile = 228 * f.Rnd(1, 226) + f.Rnd(1, 226);
    const int small = EvenBySize(f, 1, 31); // (the game's labels 1 .. 19, each bucket enough calls)
    return RegionInput(tile, Pick(f, {f.Rnd(1, 255), small, small, f.Rnd(0x100, 0x7fffffff), 0}));
}

// Every tile of the square [x0, x0 + size) x [y0, y0 + size) of the table open (0x104), the rest closed and unlabelled.
void RegionSquare(Feed &f, int x0, int y0, int size)
{
    RegionState(f, 0);
    u16 *bits = f.At<u16>(kRoutingBits);
    u8 *labels = f.At<u8>(0xc4f288);
    for (DWORD t = 0; t < kLoopGridTiles; ++t) {
        const int x = static_cast<int>(t % 228), y = static_cast<int>(t / 228);
        const bool in = x >= x0 && x < x0 + size && y >= y0 && y < y0 + size;
        bits[t] = static_cast<u16>(in ? 0x104 : bits[t] & 0xfef3u);
        labels[t] = 0;
    }
    f.Commit(kRoutingBits, kLoopGridTiles * 2);
    f.Commit(0xc4f288, kLoopGridTiles);
}

void RegionSynthetic(Feed &f)
{
    RegionSquare(f, 70, 70, 2);
    if (!f.Compare(RegionInput(228 * 70 + 70, 0x100))) {
        return;
    }
    RegionSquare(f, 10, 10, 80);
    if (!f.Compare(RegionInput(228 * 50 + 50, 77))) {
        return;
    }
    RegionSquare(f, 10, 10, 200);
    if (!f.Compare(RegionInput(228 * 110 + 110, 78)) || !f.Compare(RegionInput(228 * 110 + 110, 0))) {
        return;
    }
    // Tile 5 and its north neighbour -223 (the word before the route bits) open, that neighbour not labelled (its
    // label is the sub-labels' byte 0xcb10 - 223).
    RegionSquare(f, 5, 0, 1);
    const DWORD before = kRoutingBits - 223 * 2, label = 0xc4f288 - 223;
    const u16 old = *f.At<u16>(before);
    const u8 oldLabel = *f.At<u8>(label);
    *f.At<u16>(before) = 0x100;
    *f.At<u8>(label) = 0;
    f.Commit(before, 2);
    f.Commit(label, 1);
    if (!f.Compare(RegionInput(5, 3))) { // (the row before the tables is declared)
        return;
    }
    *f.At<u16>(before) = old;
    *f.At<u8>(label) = oldLabel;
    f.Commit(before, 2);
    f.Commit(label, 1);
    // A tile of the last row and its south neighbour past the table (its route bits in the word after the table, its
    // label in the byte after the labels) open and not labelled: written in the row declared after the tables.
    {
        const int last = 228 * 227 + 5;
        RegionSquare(f, 5, 227, 1);
        const DWORD after = kRoutingBits + static_cast<DWORD>(last + 228) * 2,
                    past = 0xc4f288 + static_cast<DWORD>(last + 228);
        const u16 oldAfter = *f.At<u16>(after);
        const u8 oldPast = *f.At<u8>(past);
        *f.At<u16>(after) = 0x100;
        *f.At<u8>(past) = 0;
        f.Commit(after, 2);
        f.Commit(past, 1);
        if (!f.Compare(RegionInput(last, 3))) {
            return;
        }
        *f.At<u16>(after) = oldAfter;
        *f.At<u8>(past) = oldPast;
        f.Commit(after, 2);
        f.Commit(past, 1);
    }
    for (int e = 0; e < 12 * f.Scale(); ++e) {
        RegionState(f, Pick(f, {55, 70, 85, 95}));
        for (int i = 0; i < 25; ++i) {
            if (!f.Compare(RegionRandom(f))) {
                return;
            }
        }
    }
}
void RegionReal(Feed &f)
{
    for (int i = 0; i < 12 * f.Scale(); ++i) {
        if (!f.Compare(RegionRandom(f))) {
            return;
        }
    }
}

// --- the tile searches (tile_search.cpp) and the matched search for a tile off the walls (ring_free_tile)
//
// The state: a map of 20 .. 226 tiles a side at a start offset of 229 (sometimes another), the building grid with a
// building on about one tile in five (some numbers 0 or below), the buildings' types often 0x76, 0x7e (looked at one
// step away by 0x418b00, still the original) or 0x7b (passed over), the terrain's bits 0x40 and 4 mixed, the edge
// grid 0x418b00 reads at random, the distances (0 or below on many tiles), the region labels 0 .. 12 and the ten
// preferred labels from the same few values, the walls' route table mostly not 0. The offsets of the kinds are the
// exe's own (kind 0 is empty); kinds 200 and 201 are rewritten with 24 offsets and none 0 (the loop runs its 24).
// Everything these functions write is at fixed addresses, so every input is in the domain. Their own inputs besides:
// a tile kept below 0 in the second pass of 0x4a4560 (start 0, (0, 0), an offset of -1 whose distance, the dword
// before the table, is above 0), areas with no row or no column, areas wider than the map.
constexpr DWORD kSearchEdgeGrid = 0xd404b8, kSearchWalls = 0x1039d10, kSearchLabels = 0xc4f288;
constexpr DWORD kSearchFullKind = 200;

void SearchState(Feed &f)
{
    const int width = f.Rnd(0, 3) ? 226 : f.Rnd(20, 226);
    const int height = f.Rnd(0, 3) ? 226 : f.Rnd(20, 226);
    *f.At<s32>(kMapWidth) = width;
    *f.At<s32>(kMapHeight) = height;
    *f.At<s32>(kMapStartOffset) = f.Rnd(0, 5) ? static_cast<s32>(kMapStart) : f.Rnd(0, 700);
    f.Commit(kMapWidth, 12);
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        Set<s16>(Building(f, i), kBuildingType,
                 static_cast<s16>(Pick(f, {0x76, 0x7e, 0x7b, f.Rnd(0, 0x90), f.Rnd(0, 0x90), f.Rnd(-32768, 32767)})));
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    s16 *grid = f.At<s16>(kBuildingGrid);
    u32 *terrain = f.At<u32>(kTerrainGrid);
    s32 *distance = f.At<s32>(kRoutingDistanceGrid);
    u8 *edge = f.At<u8>(kSearchEdgeGrid), *labels = f.At<u8>(kSearchLabels), *walls = f.At<u8>(kSearchWalls);
    const int roads = f.Rnd(1, 8); // in eight: how many tiles have the bit 0x40
    for (DWORD t = 0; t < kDayGridTiles; ++t) {
        grid[t] = static_cast<s16>(f.Rnd(0, 4) ? 0 : (f.Rnd(0, 9) ? f.Rnd(1, 3999) : f.Rnd(-3, 0)));
        u32 bits = f.Bits() & ~0x44u;
        if (f.Rnd(1, 8) <= roads) {
            bits |= 0x40u;
        }
        if (f.Rnd(0, 4) == 0) {
            bits |= 4u;
        }
        terrain[t] = bits;
        edge[t] = static_cast<u8>(f.Bits());
        distance[t] = f.Rnd(0, 2) ? 0 : Pick(f, {f.Rnd(1, 40), f.Rnd(1, 40), f.Rnd(-5, 0), f.Rnd(1, 200000)});
        labels[t] = static_cast<u8>(f.Rnd(0, 3) ? f.Rnd(0, 12) : f.Rnd(0, 255));
        walls[t] = static_cast<u8>(f.Rnd(0, 9) ? f.Rnd(1, 255) : 0);
    }
    for (DWORD k = 0; k < 10; ++k) {
        *f.At<s32>(kPreferredRegions + k * 8) = f.Rnd(0, 4) ? f.Rnd(0, 12) : static_cast<s32>(f.Bits());
    }
    for (DWORD kind = kSearchFullKind; kind < kSearchFullKind + 2; ++kind) {
        for (DWORD i = 0; i < 24; ++i) {
            s32 d = f.Rnd(-3, 3) * 228 + f.Rnd(-3, 3);
            *f.At<s32>(kTileSearchOffsets + kind * 96 + i * 4) = d != 0 ? d : 1;
        }
    }
    f.Commit(kBuildingGrid, kDayGridTiles * 2);
    f.Commit(kTerrainGrid, kDayGridTiles * 4);
    f.Commit(kRoutingDistanceGrid, kDayGridTiles * 4);
    f.Commit(kSearchEdgeGrid, kDayGridTiles);
    f.Commit(kSearchLabels, kDayGridTiles);
    f.Commit(kSearchWalls, kDayGridTiles);
    f.Commit(kPreferredRegions, 80);
    f.Commit(kTileSearchOffsets + kSearchFullKind * 96, 2 * 96);
}

// A place: inside the map mostly, now and then past its sides.
int SearchCoordinate(Feed &f)
{
    return f.Rnd(0, 12) ? f.Rnd(0, 225) : f.Rnd(-8, 235);
}

// On the last rows a tile past the grid's end reads its building number from the edge grid after it (any number,
// whose type may lie past the building table), as the original does.
Input BestTileInput(Feed &f)
{
    Input in;
    in.args[0] = SearchCoordinate(f);
    in.args[1] = SearchCoordinate(f);
    in.args[2] = Pick(f, {f.Rnd(0, 255), f.Rnd(1, 30), f.Rnd(1, 30), static_cast<int>(kSearchFullKind),
                          static_cast<int>(kSearchFullKind) + 1, 0});
    return in;
}

// (x, y, size, r) of the two area searches: the sizes and rings their callers give (sizes 1 .. 6 mostly, up to 20 seen
// in the game; rings from 0 or 1 up), now and then a ring past the map, a size of 0 or below, or a place past the
// map's sides (no row, no column).
Input AreaInput(Feed &f)
{
    Input in;
    in.args[0] = SearchCoordinate(f);
    in.args[1] = SearchCoordinate(f);
    in.args[2] = f.Rnd(0, 15) ? (f.Rnd(0, 3) ? f.Rnd(1, 6) : f.Rnd(7, 31)) : f.Rnd(-3, 0);
    in.args[3] = f.Rnd(0, 15) ? f.Rnd(0, 8) : f.Rnd(9, 120);
    if (f.Rnd(0, 20) == 0) {
        const int side = f.Rnd(0, 1);
        in.args[side] = (side == 0 ? *f.At<s32>(kMapWidth) : *f.At<s32>(kMapHeight)) + f.Rnd(0, 4) + in.args[3];
    }
    return in;
}

// The tile kept below 0 (start 0, place (0, 0), kind 201): its offsets 229, -5 and then tiles with distance 0, none of
// them with the terrain's 0x40 (the first pass finds none). The second pass keeps 229 (distance 9), then -5 (the dword
// 20 bytes before the distances, 3): answer 0, nothing written. With 229's distance 0 the tile below 0 wins alone.
bool BestTileBelowZero(Feed &f)
{
    SearchState(f);
    *f.At<s32>(kMapStartOffset) = 0;
    f.Commit(kMapStartOffset, 4);
    const DWORD kind = kSearchFullKind + 1;
    for (DWORD i = 0; i < 24; ++i) {
        const s32 d = i == 0 ? 229 : (i == 1 ? -5 : static_cast<s32>(i) * 228 + 1);
        *f.At<s32>(kTileSearchOffsets + kind * 96 + i * 4) = d;
        *f.At<s32>(kRoutingDistanceGrid + static_cast<DWORD>(d) * 4) = i == 0 ? 9 : (i == 1 ? 3 : 0);
        *f.At<u32>(kTerrainGrid + static_cast<DWORD>(d) * 4) = 0;
        *f.At<s16>(kBuildingGrid + static_cast<DWORD>(d) * 2) = 0;
        f.Commit(kRoutingDistanceGrid + static_cast<DWORD>(d) * 4, 4);
        f.Commit(kTerrainGrid + static_cast<DWORD>(d) * 4, 4);
        f.Commit(kBuildingGrid + static_cast<DWORD>(d) * 2, 2);
    }
    f.Commit(kTileSearchOffsets + kind * 96, 96);
    Input in;
    in.args[2] = static_cast<int>(kind);
    if (!f.Compare(in)) {
        return false;
    }
    *f.At<s32>(kRoutingDistanceGrid + 229 * 4) = 0;
    f.Commit(kRoutingDistanceGrid + 229 * 4, 4);
    return f.Compare(in);
}

template <int Which> void SearchSynthetic(Feed &f)
{
    if (Which == 0 && !BestTileBelowZero(f)) {
        return;
    }
    for (int e = 0; e < 6 * f.Scale(); ++e) {
        SearchState(f);
        for (int i = 0; i < 400; ++i) {
            if (!f.Compare(Which == 0 ? BestTileInput(f) : AreaInput(f))) {
                return;
            }
        }
    }
}
template <int Which> void SearchReal(Feed &f)
{
    for (int i = 0; i < 400 * f.Scale(); ++i) {
        if (!f.Compare(Which == 0 ? BestTileInput(f) : AreaInput(f))) {
            return;
        }
    }
}

// The two road access wrappers: the daily jobs' state (the terrain's road bits, the buildings), the places their
// callers give and a direction of 0, 1 or another.
Input RoadWrapInput(Feed &f)
{
    Input in;
    in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 225) : f.Rnd(-3, 230);
    in.args[1] = f.Rnd(0, 20) ? f.Rnd(0, 225) : f.Rnd(-3, 230);
    in.args[2] = Pick(f, {0, 1, 0, 1, f.Rnd(2, 7), f.Rnd(-2, -1)});
    return in;
}
void RoadWrapSynthetic(Feed &f)
{
    for (int e = 0; e < 4 * f.Scale(); ++e) {
        RandomDayState(f, false);
        for (int i = 0; i < 1500; ++i) {
            if (!f.Compare(RoadWrapInput(f))) {
                return;
            }
        }
    }
}
void RoadWrapReal(Feed &f)
{
    for (int i = 0; i < 1500 * f.Scale(); ++i) {
        if (!f.Compare(RoadWrapInput(f))) {
            return;
        }
    }
}

// --- the houses and the population (population_houses.cpp)
//
// The state: every building's fields these read (in use, a house's size, its type around 9 .. 14, its level, people,
// room and the +0x20 they need above 0; the walker word +0x2a, +0x3c around 100, the workers +0x40, +0xda), the
// figures 0 .. 1999 (in use, of kind 0, 4 or another, their building), the two god records whose sanctuary 0x4e9440
// is asked about (their sanctuary building of the right type or not, its +0x32 set or not), the table of types with no
// worker bonus, the capacities house_model_value reads (column 0x11) and the costs building_cost reads (kind 5), the
// city's numbers. The two cursors lie in -1 .. 4005 (the word one in -1 .. 3999): below -1 the walk over the houses
// starts before the table (out of the domain). The years' average: the years -1, or -2 with a sum of 0x80000000, fault
// in the division in both sides (not compared); a state in twenty-five is one of these.
constexpr DWORD kHousesFigures = 0xdbd788, kHousesFigureSize = 0x184, kHousesNoBonus = 0xef60b0;
constexpr DWORD kHousesMoodGod = 0xef6048, kHousesBonusGod = 0xef607c, kHousesGodSize = 52;
constexpr DWORD kHousesValues = 0x78b24c, kHousesCapacityColumn = 0x11, kHousesCosts = 0x782f70;
constexpr DWORD kHousesCityLow = 0xfe6a6c, kHousesCityLowSize = 0x14; // 0xfe6a6c .. 0xfe6a7f
constexpr DWORD kHousesYearsLow = 0xfe9150, kHousesYearsSize = 0x26;   // 0xfe9150 .. 0xfe9175
constexpr DWORD kHousesTop = 0xfeb0ec, kHousesTakeCursor = 0xfe9170, kHousesRemoveCursor = 0xfe9174;

// A god record whose sanctuary building has the type 0x4e8b40 gives for its kind (0x54 + kind; kind 1: 0x55 or 0x62)
// now and then, in use, its +0x32 set or not; otherwise another building or none.
void HousesGod(Feed &f, DWORD god)
{
    const int kind = f.Rnd(0, 5) ? f.Rnd(0, 13) : f.Rnd(-2, 20);
    const int building = Pick(f, {0, f.Rnd(1, 3999), f.Rnd(1, 3999), f.Rnd(1, 3999)});
    *f.At<s32>(god + 8) = building;
    *f.At<s32>(god + 0x14) = kind;
    f.Commit(god, kHousesGodSize);
    if (building > 0 && f.Rnd(0, 3)) {
        u8 *b = Building(f, building);
        const int type = kind == 1 ? Pick(f, {0x55, 0x62}) : 0x54 + kind;
        Set<s16>(b, 0x10, static_cast<s16>(f.Rnd(0, 5) ? type : f.Rnd(0x54, 0x62)));
        b[0] = static_cast<u8>(f.Rnd(0, 4) ? 1 : 0);
        b[0x32] = static_cast<u8>(f.Rnd(0, 2) ? f.Rnd(1, 255) : 0);
        f.Commit(kBuildings + static_cast<DWORD>(building) * kBuildingSize, kBuildingSize);
    }
}

void HousesState(Feed &f)
{
    const int houses = f.Rnd(0, 3) == 0 ? f.Rnd(0, 20) : f.Rnd(20, 100); // in a hundred
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        u8 *b = Building(f, i);
        const bool house = f.Rnd(0, 99) < houses;
        b[0] = static_cast<u8>(house ? 1 : Pick(f, {0, 1, 2, 3}));
        b[5] = static_cast<u8>(house ? Pick(f, {1, 2, 3, 4}) : Pick(f, {0, 0, 2}));
        Set<s16>(b, 0x10, static_cast<s16>(Pick(f, {f.Rnd(0, 20), f.Rnd(0, 20), f.Rnd(8, 15), f.Rnd(0, 220),
                                                    f.Rnd(-32768, 32767)})));
        Set<s16>(b, 0x12, static_cast<s16>(f.Rnd(0, 6) ? f.Rnd(0, 20) : f.Rnd(-30, 30)));
        Set<s16>(b, 0x1c, static_cast<s16>(Pick(f, {f.Rnd(1, 60), f.Rnd(1, 120), 0, f.Rnd(-5, 0),
                                                    f.Rnd(-32768, 32767)})));
        Set<u16>(b, 0x1e, static_cast<u16>(f.Bits()));
        Set<s16>(b, 0x20, static_cast<s16>(Pick(f, {f.Rnd(1, 30), f.Rnd(1, 30), 0, f.Rnd(-3, 0)})));
        Set<s16>(b, 0x2a, static_cast<s16>(Pick(f, {f.Rnd(1, 1999), f.Rnd(1, 1999), 0, f.Rnd(-5, -1)})));
        b[0x32] = static_cast<u8>(f.Bits());
        Set<s16>(b, 0x3c, static_cast<s16>(Pick(f, {f.Rnd(95, 105), f.Rnd(0, 200), f.Rnd(-32768, 32767)})));
        Set<s16>(b, 0x40, static_cast<s16>(Pick(f, {f.Rnd(-3, 3), f.Rnd(0, 300), f.Rnd(-32768, 32767)})));
        b[0xda] = static_cast<u8>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 255));
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    for (DWORD i = 0; i < 2000; ++i) {
        u8 *p = f.At<u8>(kHousesFigures + i * kHousesFigureSize);
        p[0xe] = static_cast<u8>(f.Rnd(0, 3) ? 1 : 0);
        p[0xa] = static_cast<u8>(Pick(f, {0, 4, 4, f.Rnd(0, 255)}));
        Set<s16>(p, 0x5a, static_cast<s16>(f.Rnd(0, 3999)));
    }
    f.Commit(kHousesFigures, 2000 * kHousesFigureSize);
    HousesGod(f, kHousesMoodGod);
    HousesGod(f, kHousesBonusGod);
    for (DWORD t = 0; t < 221; ++t) {
        *f.At<u8>(kHousesNoBonus + t) = static_cast<u8>(f.Rnd(0, 2) ? 0 : f.Rnd(1, 255));
    }
    f.Commit(kHousesNoBonus, 221);
    for (DWORD l = 0; l <= 20; ++l) { // house_model_value reads [level * 21 + column] (0x433dfa .. 0x433e0d)
        const DWORD at = kHousesValues + (l * 21 + kHousesCapacityColumn) * 4;
        *f.At<s32>(at) = Pick(f, {f.Rnd(0, 150), f.Rnd(5, 60), 0, f.Rnd(-5, -1)});
        f.Commit(at, 4);
    }
    for (DWORD t = 0; t < 221; ++t) {
        const DWORD at = kHousesCosts + (t * 10 + 5) * 4;
        *f.At<s32>(at) = Pick(f, {f.Rnd(0, 400), f.Rnd(0, 40), 0, static_cast<int>(f.Bits() & 0xffffu)});
        f.Commit(at, 4);
    }
    s32 *city = f.At<s32>(kHousesCityLow);
    city[0] = Pick(f, {f.Rnd(0, 60), 30, 31, static_cast<int>(f.Bits())});              // 0xfe6a6c
    city[1] = Pick(f, {f.Rnd(-5, 100), 90, 91, 80, 81, 70, 71, 60, 61, 50, 51, 40, 41, 20, 21, 10, 11, 0, 1,
                       static_cast<int>(f.Bits())});                                  // 0xfe6a70
    city[4] = Pick(f, {f.Rnd(0, 20000), f.Rnd(0, 300), 0, f.Rnd(-5, -1), static_cast<int>(f.Bits())}); // population
    f.Commit(kHousesCityLow, kHousesCityLowSize);
    *f.At<s32>(kHousesTop) = Pick(f, {f.Rnd(0, 20000), static_cast<int>(f.Bits())});
    f.Commit(kHousesTop, 4);
    *f.At<u32>(kHousesYearsLow) = f.Bits(); // the people who left
    *f.At<u32>(0xfe9158) = f.Bits();        // the average
    *f.At<u32>(0xfe915c) = f.Rnd(0, 3) ? static_cast<u32>(f.Rnd(0, 3000000)) : f.Bits();
    s32 years = Pick(f, {f.Rnd(0, 200), 0, f.Rnd(-200, -3), static_cast<int>(f.Bits())});
    if (f.Rnd(0, 24) == 0) { // a faulting division
        years = f.Rnd(0, 1) ? -1 : -2;
        if (years == -2) {
            *f.At<u32>(0xfe915c) = 0x80000000u - *f.At<u32>(0xfe6a7c);
        }
    }
    else if (years == -1 || years == -2) {
        years = 3;
    }
    *f.At<s32>(0xfe9168) = years;
    *f.At<u32>(0xfe916c) = f.Bits();
    *f.At<s32>(kHousesTakeCursor) = Pick(f, {f.Rnd(-1, 3999), f.Rnd(3990, 4005), -1, 0, 3999});
    *f.At<s16>(kHousesRemoveCursor) = static_cast<s16>(f.Rnd(-1, 3999));
    f.Commit(kHousesYearsLow, kHousesYearsSize);
}

// The walk over the houses starts at the cursor + 1: in the table from -1 (0x486f27 has no lower check).
bool HousesCursorsInDomain(Feed &f)
{
    return *f.At<s32>(kHousesTakeCursor) >= -1 && *f.At<s16>(kHousesRemoveCursor) >= -1;
}

enum HousesFn { kHousesTakeFn, kHousesMood, kHousesYear, kHousesLeave, kHousesBonus, kHousesMark, kHousesFull,
                kHousesWalker, kHousesTier };

Input HousesInput(Feed &f, int which)
{
    Input in;
    switch (which) {
    case kHousesTakeFn:
        in.args[0] = Pick(f, {0, f.Rnd(1, 50), f.Rnd(1, 3000), f.Rnd(-50, -1), f.Rnd(100000, 2000000),
                              EvenBySize(f, 1, 511), EvenBySize(f, 1, 511)});
        in.args[1] = Pick(f, {0, 0, 0, 1, f.Rnd(1, 255), 0x100, static_cast<int>(f.Bits())});
        in.inDomain = HousesCursorsInDomain(f);
        break;
    case kHousesMood: in.inDomain = HousesCursorsInDomain(f); break;
    case kHousesLeave: in.args[0] = Pick(f, {f.Rnd(0, 100), f.Rnd(-100, 100), static_cast<int>(f.Bits())}); break;
    case kHousesBonus:
    case kHousesFull: in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 3999) : f.Rnd(-5, 4010); break; // they write nothing
    case kHousesMark:
        in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 3999) : f.Rnd(-3, 4003);
        in.inDomain = in.args[0] >= 0 && in.args[0] <= 3999;
        break;
    case kHousesWalker:
        in.self = f.Bits();
        in.args[0] = f.Rnd(0, 3999);
        break;
    case kHousesTier:
        in.self = f.Bits();
        in.args[0] = Pick(f, {f.Rnd(-10, 300), f.Rnd(-10, 300), 49, 50, 74, 75, 99, 100, 0x7fffffff,
                              static_cast<int>(0x80000000u), Wide(f)});
        break;
    default: break;
    }
    return in;
}

// Before an input (a generator's own state only), what a rarer side needs: the level's value and the mood god's
// sanctuary drawn again; the walker's figure naming its building back.
void HousesPlant(Feed &f, int which, const Input &in)
{
    if (f.Snapshot()) {
        return;
    }
    if (which == kHousesMood && f.Rnd(0, 1)) {
        s32 *city = f.At<s32>(kHousesCityLow);
        city[0] = Pick(f, {f.Rnd(0, 60), 30, 31});
        city[1] = Pick(f, {f.Rnd(-5, 100), 90, 91, 80, 81, 70, 71, 60, 61, 50, 51, 40, 41, 20, 21, 10, 11, 0, 1});
        f.Commit(kHousesCityLow, 8);
        HousesGod(f, kHousesMoodGod);
    }
    if (which == kHousesWalker && f.Rnd(0, 1)) {
        const s16 fig = *f.At<s16>(kBuildings + static_cast<DWORD>(in.args[0]) * kBuildingSize + 0x2a);
        if (fig > 0 && fig < 2000) {
            const DWORD at = kHousesFigures + static_cast<DWORD>(fig) * kHousesFigureSize + 0x5a;
            *f.At<s16>(at) = static_cast<s16>(in.args[0]);
            f.Commit(at, 2);
        }
    }
}

template <int Which> void HousesSynthetic(Feed &f)
{
    const int states = Which == kHousesTakeFn || Which == kHousesMood || Which == kHousesYear ? 40 : 6;
    const int per = Which == kHousesTakeFn ? 60 : (Which == kHousesMood || Which == kHousesYear ? 30 : 600);
    for (int e = 0; e < states * f.Scale(); ++e) {
        HousesState(f);
        for (int i = 0; i < per; ++i) {
            Input in = HousesInput(f, Which);
            HousesPlant(f, Which, in);
            if (Which == kHousesMood) {
                in.inDomain = HousesCursorsInDomain(f);
            }
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}
template <int Which> void HousesReal(Feed &f)
{
    const int n = Which == kHousesMood || Which == kHousesYear ? 3 : (Which == kHousesTakeFn ? 60 : 600);
    for (int i = 0; i < n * f.Scale(); ++i) {
        if (!f.Compare(HousesInput(f, Which))) {
            return;
        }
    }
}

// --- the goods checks (goods_checks.cpp) and the layers of a storage space (matched)
//
// The state: every building's fields these and their callees read (the type around 0x39 .. 0x3e and the six farm
// types, +0x14, +0x20, +0x38 a building 1 .. 3999 or 0 and below, the chain link +0x3a likewise, +0x40, +0x44, the
// progress and stock words +0x54 .. +0x80, +0xae, +0xb7, +0xda, +0x114, +0x116); the storage records (their building
// 1 .. 3999 or 0 and below, in use or not, the state, limit and wanted bytes of the goods 0 .. 31); the highest record
// in use; the scenario flag 0x902c0c; the day count; the seven bytes of this - 1 .. this + 5 of 0x4a98c0; the goods
// list (count -2 .. 30) and the agora's two tables p (0xb12cc4) and q (0xa3fd58); the costs building_cost reads
// (kind 5) and science_names' two values. Only restock_flags, stock_flags (+0xae) and orchard_flag (+0xb7) write:
// their building 0 .. 3999 is the domain.
constexpr DWORD kGcNoMarkets = 0x902c0c, kGcDayCount = 0x91ec0c, kGcThis = 0xdb68aa;
constexpr DWORD kGcListCount = 0x10dfda8, kGcList = 0x10dfdac, kGcP = 0xb12cc4, kGcQ = 0xa3fd58;
constexpr DWORD kGcCosts = 0x782f70, kGcScienceMode = 0x6aa4e0, kGcScienceWord = 0x902bb0;
constexpr DWORD kGcStorageHighest = 0x91ebf0;

int GcBuildingOrNot(Feed &f)
{
    return f.Rnd(0, 7) ? f.Rnd(1, 3999) : f.Rnd(-3, 0);
}

void GcBuilding(Feed &f, int i)
{
    u8 *b = Building(f, i);
    Set<s16>(b, 0x10, static_cast<s16>(Pick(f, {f.Rnd(0x39, 0x3e), f.Rnd(0x39, 0x3e), Pick(f, {0x1f, 0x20, 0x21, 0x23,
                                                                                            0x24, 0xd9}),
                                                f.Rnd(0x1e, 0xda), f.Rnd(0, 230), f.Rnd(-32768, 32767)})));
    b[0x14] = static_cast<u8>(Pick(f, {f.Rnd(0, 5), f.Rnd(0, 255)}));
    Set<s16>(b, 0x20, static_cast<s16>(Pick(f, {f.Rnd(1, 20), f.Rnd(1, 20), 0, f.Rnd(-3, 0)})));
    Set<s16>(b, 0x38, static_cast<s16>(GcBuildingOrNot(f)));
    Set<s16>(b, 0x3a, static_cast<s16>(f.Rnd(0, 2) ? f.Rnd(-1, 0) : f.Rnd(1, 3999)));
    Set<s16>(b, 0x40, static_cast<s16>(Pick(f, {f.Rnd(0, 2000), f.Rnd(0, 50), 0, -1, f.Rnd(-50, 50),
                                                f.Rnd(-32768, 32767)})));
    b[0x44] = static_cast<u8>(f.Rnd(0, 5) ? f.Rnd(1, 255) : 0);
    for (DWORD s = 0; s < 0x16; ++s) { // +0x54 (the progress) .. +0x80
        Set<s16>(b, 0x54 + 2 * s, static_cast<s16>(Pick(f, {0, f.Rnd(1, 600), f.Rnd(0, 450), f.Rnd(-100, 100),
                                                            f.Rnd(-32768, 32767)})));
    }
    b[0xae] = static_cast<u8>(f.Rnd(0, 255));
    b[0xb7] = static_cast<u8>(f.Rnd(0, 255));
    b[0xda] = static_cast<u8>(f.Rnd(0, 5) ? 0 : f.Rnd(1, 255));
    Set<s16>(b, 0x114, static_cast<s16>(Pick(f, {0, f.Rnd(-2, 0), f.Rnd(1, 400), f.Rnd(1, 400)})));
    Set<s16>(b, 0x116, static_cast<s16>(f.Rnd(0, 400)));
}

void GcState(Feed &f)
{
    for (int i = 0; i < static_cast<int>(kBuildingCount); ++i) {
        GcBuilding(f, i);
    }
    f.Commit(kBuildings, kBuildingCount * kBuildingSize);
    for (DWORD r = 0; r < kStorageCount; ++r) {
        u8 *st = f.At<u8>(kStorages + r * kStorageSize);
        Set<s16>(st, 4, static_cast<s16>(GcBuildingOrNot(f)));
        st[8] = static_cast<u8>(f.Rnd(0, 5) ? 1 : 0);
        for (DWORD g = 0; g < 0x20; ++g) {
            st[0xa + g] = static_cast<u8>(Pick(f, {0, 2, 0, 2, 1, 5, f.Rnd(0, 255)}));
            st[0xc4 + g] = static_cast<u8>(Pick(f, {7, 7, 7, 5, f.Rnd(0, 9)}));
            Set<s16>(st, 0x34 + 2 * g, static_cast<s16>(Pick(f, {f.Rnd(-10, 600), f.Rnd(0, 600), f.Rnd(-32768, 32767)})));
        }
    }
    f.Commit(kStorages, kStorageCount * kStorageSize);
    *f.At<s32>(kGcStorageHighest) = Pick(f, {f.Rnd(1, 6), f.Rnd(1, 30), 0, f.Rnd(-3, 0), f.Rnd(150, 199)});
    f.Commit(kGcStorageHighest, 4);
    *f.At<u32>(kGcNoMarkets) = f.Rnd(0, 4) ? 0u : static_cast<u32>(f.Rnd(1, 1000));
    f.Commit(kGcNoMarkets, 4);
    *f.At<u32>(kGcDayCount) = f.Rnd(0, 4) ? 0u : f.Bits();
    f.Commit(kGcDayCount, 4);
    for (DWORD a = kGcThis - 1; a <= kGcThis + 5; ++a) {
        *f.At<u8>(a) = static_cast<u8>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 255));
    }
    f.Commit(kGcThis - 1, 7);
    *f.At<s32>(kGcListCount) = Pick(f, {f.Rnd(1, 8), f.Rnd(1, 30), 0, f.Rnd(-2, 0)});
    for (DWORD i = 0; i < 30; ++i) {
        *f.At<s32>(kGcList + 4 * i) = Pick(f, {0, f.Rnd(1, 22), f.Rnd(1, 22), f.Rnd(1, 30), f.Rnd(-3, -1),
                                               static_cast<int>(f.Bits())});
    }
    f.Commit(kGcListCount, 31 * 4);
    for (DWORD i = 0; i < 27; ++i) {
        *f.At<u32>(kGcP + 4 * i) = f.Rnd(0, 2) ? 0u : f.Bits();
        *f.At<u32>(kGcQ + 4 * i) = f.Bits();
    }
    f.Commit(kGcP, 27 * 4);
    f.Commit(kGcQ, 27 * 4);
    for (DWORD t = 0; t < 221; ++t) { // building_cost (type, 5): [(type * 10 + 5) * 4 + 0x782f70]
        const DWORD at = kGcCosts + (t * 10 + 5) * 4;
        *f.At<s32>(at) = Pick(f, {f.Rnd(1, 300), f.Rnd(1, 300), 0, f.Rnd(-50, -1), f.Rnd(1, 1000000)});
        f.Commit(at, 4);
    }
    *f.At<s32>(kGcScienceMode) = Pick(f, {1, 1, 0, 2});
    *f.At<u16>(kGcScienceWord) = static_cast<u16>(Pick(f, {1, 1, 0}));
    f.Commit(kGcScienceMode, 4);
    f.Commit(kGcScienceWord, 2);
}

enum GcFn { kGcList5, kGcRestock, kGcStock, kGcBelow, kGcTotal, kGcProgress, kGcOrchard, kGcReceiver, kGcLayers };

// The caller's five dwords of list5_has: -1 (what the callers clear them to), small goods, anything now and then.
void List5Fill(Feed &f, DWORD address, DWORD size)
{
    for (DWORD o = 0; o + 4 <= size; o += 4) {
        *f.At<s32>(address + o) = Pick(f, {-1, -1, f.Rnd(0, 30), f.Rnd(0, 30), static_cast<int>(f.Bits())});
    }
}

Input GcInput(Feed &f, int which)
{
    Input in;
    switch (which) {
    case kGcList5:
        in.args[0] = Pick(f, {f.Rnd(-2, 40), f.Rnd(-2, 40), -1, Wide(f)});
        // (not read; the game leaves 0 .. 2871 there: each power-of-two bucket of it as well as anything)
        in.args[1] = f.Rnd(0, 1) ? static_cast<int>(f.Bits()) : (f.Rnd(0, 12) ? EvenBySize(f, 1, 4095) : 0);
        f.Buffers(in);
        if (in.bufferCount > 0 && f.Rnd(0, 1)) { // the value in one of the five
            const DWORD at = in.buffers[0].address + static_cast<DWORD>(f.Rnd(0, 4)) * 4;
            *f.At<s32>(at) = in.args[0];
            f.Commit(at, 4);
        }
        break;
    case kGcRestock:
    case kGcStock:
        in.args[0] = f.Rnd(0, 40) ? f.Rnd(0, 3999) : f.Rnd(-3, 4003);
        // Two lists in moved tables: the callers pass their addresses as immediates, which the move changes.
        in.args[1] = static_cast<int>(Feed::Place(kGcP));
        in.args[2] = static_cast<int>(Feed::Place(kGcQ));
        in.inDomain = in.args[0] >= 0 && in.args[0] <= 3999;
        break;
    case kGcBelow:
        in.args[0] = f.Rnd(0, 3999);
        in.args[1] = Pick(f, {f.Rnd(1, 8), 0xf, 0x16, 0x12, f.Rnd(0, 30), f.Rnd(-3, 0)});
        in.args[2] = Pick(f, {0, 1, 0x100, 0x101, static_cast<int>(f.Bits())});
        break;
    case kGcTotal: in.args[0] = f.Rnd(0, 3999); break;
    case kGcProgress:
        in.self = f.Bits();
        in.args[0] = f.Rnd(0, 20) ? f.Rnd(0, 3999) : f.Rnd(-5, 4010); // it writes nothing
        break;
    case kGcOrchard:
        in.self = f.Objects() > 0 ? f.Object(0) : kGcThis;
        in.args[0] = f.Rnd(0, 40) ? f.Rnd(0, 3999) : f.Rnd(-3, 4003);
        in.inDomain = in.args[0] >= 0 && in.args[0] <= 3999;
        break;
    case kGcReceiver:
        in.args[0] = Pick(f, {f.Rnd(1, 8), f.Rnd(1, 8), 7, 0, f.Rnd(-3, -1), f.Rnd(9, 31)});
        in.args[1] = Pick(f, {0, f.Rnd(1, 400), f.Rnd(-5, 5)});
        in.args[2] = Pick(f, {f.Rnd(0, 3), f.Rnd(0, 255), static_cast<int>(f.Bits())});
        in.args[3] = Pick(f, {0, f.Rnd(1, 3999), f.Rnd(-3, 0)});
        break;
    default:
        in.args[0] = Pick(f, {f.Rnd(-10, 1000), f.Rnd(195, 405), 400, 300, 200, 299, 399, 401, Wide(f),
                              EvenBySize(f, 1, 1023), EvenBySize(f, 1, 1023)});
        break;
    }
    return in;
}

// Before an input (a generator's own state only): what the rarer sides need. The agora's list and p; the four stock
// words and p[8 .. 11]; the day count, a farm type and this's bytes; a few storage records whose buildings mostly pass
// the receiver's checks for this good and value.
void GcPlant(Feed &f, int which, const Input &in)
{
    if (f.Snapshot()) {
        return;
    }
    if (which == kGcRestock && f.Rnd(0, 1)) {
        *f.At<s32>(kGcListCount) = Pick(f, {f.Rnd(1, 8), f.Rnd(1, 4), 0, f.Rnd(-2, 0)});
        for (DWORD j = 0; j < 8; ++j) {
            *f.At<s32>(kGcList + 4 * j) = Pick(f, {0, f.Rnd(1, 22), f.Rnd(1, 22), f.Rnd(1, 30), f.Rnd(-3, -1)});
        }
        *f.At<u32>(kGcP) = f.Rnd(0, 2) ? 0u : static_cast<u32>(f.Rnd(1, 9));
        f.Commit(kGcListCount, 9 * 4);
        f.Commit(kGcP, 4);
    }
    if (which == kGcStock && in.inDomain && f.Rnd(0, 1)) {
        u8 *b = Building(f, in.args[0]);
        for (DWORD s = 0; s < 4; ++s) {
            Set<s16>(b, 0x66 + 2 * s, static_cast<s16>(Pick(f, {0, 0, f.Rnd(1, 600), f.Rnd(-100, 100), f.Rnd(0, 250)})));
            *f.At<u32>(kGcP + 0x20 + 4 * s) = f.Rnd(0, 2) ? 0u : static_cast<u32>(f.Rnd(1, 9));
        }
        f.Commit(kBuildings + static_cast<DWORD>(in.args[0]) * kBuildingSize + 0x66, 8);
        f.Commit(kGcP + 0x20, 16);
    }
    if (which == kGcOrchard && in.inDomain && f.Rnd(0, 1)) {
        *f.At<u32>(kGcDayCount) = f.Rnd(0, 4) ? 0u : 1u;
        f.Commit(kGcDayCount, 4);
        for (DWORD a = kGcThis - 1; a <= kGcThis + 5; ++a) {
            *f.At<u8>(a) = static_cast<u8>(f.Rnd(0, 1) ? 0 : f.Rnd(1, 255));
        }
        f.Commit(kGcThis - 1, 7);
        Set<s16>(Building(f, in.args[0]), 0x10,
                 static_cast<s16>(Pick(f, {0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9, f.Rnd(0x1e, 0xda)})));
        f.Commit(kBuildings + static_cast<DWORD>(in.args[0]) * kBuildingSize + 0x10, 2);
    }
    if (which == kGcReceiver) {
        const int n = Pick(f, {f.Rnd(1, 6), f.Rnd(1, 6), f.Rnd(1, 6), 0, f.Rnd(-2, 0), f.Rnd(7, 12)});
        *f.At<s32>(kGcStorageHighest) = n;
        f.Commit(kGcStorageHighest, 4);
        const DWORD k = static_cast<DWORD>(in.args[0]);
        for (int i = 1; i <= n && i <= 8; ++i) {
            const DWORD rec = kStorages + static_cast<DWORD>(i) * kStorageSize;
            u8 *st = f.At<u8>(rec);
            const int b = f.Rnd(1, 3999), b2 = f.Rnd(1, 3999);
            st[8] = static_cast<u8>(f.Rnd(0, 6) ? 1 : 0);
            Set<s16>(st, 4, static_cast<s16>(f.Rnd(0, 12) ? b : Pick(f, {0, in.args[3]})));
            *f.At<u8>(rec + 0xa + k) = static_cast<u8>(Pick(f, {0, 2, 0, 2, 1, 3}));
            *f.At<s16>(rec + 0x34 + 2 * k) = static_cast<s16>(f.Rnd(0, 600));
            *f.At<u8>(rec + 0xc4 + k) = static_cast<u8>(f.Rnd(0, 6) ? 7 : 6);
            f.Commit(rec, kStorageSize);
            f.Commit(rec + 0xa + k, 1);
            f.Commit(rec + 0x34 + 2 * k, 2);
            f.Commit(rec + 0xc4 + k, 1);
            u8 *p = Building(f, b);
            Set<s16>(p, 0x10, static_cast<s16>(f.Rnd(0, 8) ? f.Rnd(0x39, 0x3e) : f.Rnd(0, 200)));
            p[0x44] = static_cast<u8>(f.Rnd(0, 6) ? 1 : 0);
            Set<s16>(p, 0x20, static_cast<s16>(f.Rnd(0, 6) ? f.Rnd(1, 9) : f.Rnd(-1, 0)));
            p[0x14] = static_cast<u8>(f.Rnd(0, 6) ? in.args[2] & 0xff : f.Rnd(0, 255));
            p[0xda] = static_cast<u8>(f.Rnd(0, 6) ? 0 : 1);
            Set<s16>(p, 0x40, static_cast<s16>(f.Rnd(0, 6) ? f.Rnd(200, 3000) : f.Rnd(0, 30)));
            Set<s16>(p, 0x56, static_cast<s16>(f.Rnd(0, 6) ? f.Rnd(1, 400) : 0));
            Set<s16>(p, 0x38, static_cast<s16>(b2));
            Set<s16>(p, 0x114, static_cast<s16>(Pick(f, {0, f.Rnd(1, 400), f.Rnd(1, 400)})));
            Set<s16>(p, 0x116, static_cast<s16>(f.Rnd(0, 400)));
            f.Commit(kBuildings + static_cast<DWORD>(b) * kBuildingSize, kBuildingSize);
            const DWORD have = kBuildings + static_cast<DWORD>(b) * kBuildingSize + 0x56 + 2 * k;
            *f.At<s16>(have) = static_cast<s16>(f.Rnd(0, 6) ? f.Rnd(0, 300) : f.Rnd(-32768, 32767));
            f.Commit(have, 2);
            const DWORD workers = kBuildings + static_cast<DWORD>(b2) * kBuildingSize + 0x40;
            *f.At<s16>(workers) = static_cast<s16>(Pick(f, {0, -1, f.Rnd(1, 20), f.Rnd(1, 20), f.Rnd(-20, 20)}));
            f.Commit(workers, 2);
            if (f.Rnd(0, 3) == 0) {
                // A full chain: 15 spaces of another good with 400 each, so building_chain_needs_work finds its sum
                // at the limit of the types 0x3d and 0x3e (15 * 400) and answers al 0.
                Set<s16>(p, 0x10, static_cast<s16>(f.Rnd(0x3d, 0x3e)));
                f.Commit(kBuildings + static_cast<DWORD>(b) * kBuildingSize + 0x10, 2);
                const s16 other = static_cast<s16>(k == 1 ? 2 : 1);
                int prev = b;
                for (int c = 0; c < 15; ++c) {
                    const int space = f.Rnd(1, 3999);
                    Set<s16>(Building(f, prev), 0x3a, static_cast<s16>(space));
                    f.Commit(kBuildings + static_cast<DWORD>(prev) * kBuildingSize + 0x3a, 2);
                    u8 *sp = Building(f, space);
                    Set<s16>(sp, 0x12, other);
                    Set<s16>(sp, 0x3c, 400);
                    Set<s16>(sp, 0x3a, 0);
                    f.Commit(kBuildings + static_cast<DWORD>(space) * kBuildingSize + 0x12, 2);
                    f.Commit(kBuildings + static_cast<DWORD>(space) * kBuildingSize + 0x3a, 4);
                    prev = space;
                }
            }
        }
    }
}

// The larger layout: the highest storage record 200 .. 255, past the table's 200. The original walks on into the
// building table's old place (record 200 begins where the buildings began): every record there is in use and names the
// same building, which is the one to leave out here, so it passes them all and answers 0. Record 200 looked for in the
// building table's new place would be building 0, whose word +4 names building 4000, a workshop that takes the good:
// the answer would be 1. The table's own records are not in use, so that the walk gets that far.
void ReceiverPastTheTable(Feed &f)
{
    static_assert(kStorages + kStorageCount * kStorageSize == kBuildings);
    constexpr int kGood = 7;           // of the goods 1 .. 8, the one a workshop may take (0x5b4939)
    constexpr DWORD kWorkshop = 0x3a;
    for (int e = 0; e < f.Scale(); ++e) {
        GcState(f);
        for (DWORD r = 0; r < kStorageCount; ++r) {
            *f.At<u8>(kStorages + r * kStorageSize + 8) = 0;
        }
        u8 *st = f.At<u8>(kStorages + kStorageSize); // record 1: the workshop's, which refuses nothing
        st[0xa + kGood] = 0;
        Set<s16>(st, 0x34 + 2 * kGood, 32767);
        f.Commit(kStorages, kStorageCount * kStorageSize);
        Set<s16>(Building(f, 0), 4, static_cast<s16>(kBuildingPast));
        f.Commit(kBuildings, kBuildingSize);
        const DWORD cost = kGcCosts + (kWorkshop * 10 + 5) * 4;
        *f.At<s32>(cost) = 100;
        f.Commit(cost, 4);
        u8 *p = f.At<u8>(BuildingPastAt());
        std::memset(p, 0, kBuildingSize);
        Set<s16>(p, 0x10, static_cast<s16>(kWorkshop));
        Set<s16>(p, 0x20, 1);
        Set<s16>(p, 0x40, 100);
        p[0x44] = 1;
        p[kBuildingStorageRecord] = 1;
        for (int i = 0; i < 200; ++i) {
            Input in;
            in.args[0] = kGood;
            in.args[1] = f.Rnd(0, 400);
            in.args[2] = f.Rnd(0, 255);
            in.args[3] = WordInPlace(kStorages + kStorageCount * kStorageSize + 4);
            p[0x14] = static_cast<u8>(in.args[2]);
            f.Commit(BuildingPastAt(), kBuildingSize);
            *f.At<s32>(kGcStorageHighest) = f.Rnd(200, 255);
            f.Commit(kGcStorageHighest, 4);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
}

template <int Which> void GcSynthetic(Feed &f)
{
    if (Which == kGcLayers) {
        for (int x = -10; x <= 1000; ++x) {
            Input in;
            in.args[0] = x;
            if (!f.Compare(in)) {
                return;
            }
        }
    }
    const int states = Which == kGcReceiver ? 12 : 6;
    const int per = Which == kGcReceiver ? 1000 : 600;
    for (int e = 0; e < states * f.Scale(); ++e) {
        GcState(f);
        for (int i = 0; i < per; ++i) {
            const Input in = GcInput(f, Which);
            GcPlant(f, Which, in);
            if (!f.Compare(in)) {
                return;
            }
        }
    }
    if (Which == kGcReceiver && Feed::Place(kBuildings) != kBuildings) {
        ReceiverPastTheTable(f);
    }
}
template <int Which> void GcReal(Feed &f)
{
    for (int i = 0; i < 600 * f.Scale(); ++i) {
        if (!f.Compare(GcInput(f, Which))) {
            return;
        }
    }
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
    {"side_soldier_cnt", ShSoldierSynthetic, ShSoldierReal},
    {"fig_assign_slot", ShAssignSynthetic, ShAssignReal},
    {"mode_val_56f0", ShModeSynthetic, ShModeSynthetic},
    {"map_inside_mgn", ShMarginSynthetic, ShMarginReal},
    {"bld_linked_fig", ShLinkedSynthetic, ShLinkedReal},
    {"terrain_ht_step", ShHeightSynthetic, ShHeightReal},
    {"image_kind_a", ShImageASynthetic, ShImageASynthetic},
    {"image_kind_b", ShImageBSynthetic, ShImageBSynthetic},
    {"footprint_clear", ShFootprintSynthetic, ShFootprintReal},
    {"foreign_city_chk", ShForeignSynthetic, ShForeignReal},
    {"pop_add_note", ShPopulationSynthetic, ShPopulationReal},
    {"pop_remove_call", ShPopulationSynthetic, ShPopulationReal},
    {"pop_remove", ShPopulationSynthetic, ShPopulationReal},
    {"bld_chain_sum", ShChainSynthetic, ShChainReal},
    {"bld_chain_work", ShChainWorkSynthetic, ShChainWorkReal},
    {"nbr_figure_here", ShNbrFigureSynthetic, ShNbrFigureReal},
    {"fig_at_bld_78", ShAtBuildingSynthetic, ShAtBuildingReal},
    {"terrain_allows", ShAllowsSynthetic, ShAllowsReal},
    {"bld_goods_kind", ShGoodsSynthetic, ShGoodsReal},
    {"bld_can_accept", ShAcceptSynthetic, ShAcceptReal},
    {"fig_cycle_kind", ShFigureSynthetic, ShFigureReal},
    {"type_category", ShCategorySynthetic, ShCategoryReal},
    {"house_gap_a", ShBuildingSynthetic, ShBuildingReal},
    {"house_gap_b", ShBuildingSynthetic, ShBuildingReal},
    {"bld_class_3", ShBuildingSynthetic, ShBuildingReal},
    {"route_flood_a", FloodASynthetic, FloodReal},
    {"route_flood_call", FloodASynthetic, FloodReal},
    {"route_flood_b", FloodBSynthetic, FloodReal},
    {"route_flood_c", FloodCSynthetic, FloodReal},
    {"clear_two_cnt", ShNoneSynthetic, ShNoneReal},
    {"copy_clr_ef81", ShNoneSynthetic, ShNoneReal},
    {"tile_2bit", ShTwoBitSynthetic, ShTwoBitReal},
    {"nbr_same_height", ShSameHeightSynthetic, ShSameHeightReal},
    {"slot_pick_used", ShSlotSynthetic, ShSlotReal},
    {"tile_slope_ext", ShSlopeSynthetic, ShSlopeReal},
    {"figure_advance_tick", MoveTickSynthetic, MoveTickReal},
    {"figure_tile_height_update", MoveHeightsSynthetic, MoveHeightsReal},
    {"figure_corpse_countdown", MoveCorpseSynthetic, MoveCorpseReal},
    {"formation_reset_action", MoveResetSynthetic, MoveResetReal},
    {"figure_in_active_formation", MoveActiveSynthetic, MoveActiveReal},
    {"current_healthy_at_post", MoveHealthySynthetic, MoveHealthyReal},
    {"movement_class_in_set", MoveClassSynthetic, MoveClassReal},
    {"cart_image_group", MoveCartSynthetic, MoveCartReal},
    {"tower_sentry_pick_target", TargetSentrySynthetic, TargetSentryReal},
    {"missile_target_by_priority", TargetPrioritySynthetic, TargetPriorityReal},
    {"soldier_nearest_enemy", TargetNearestSynthetic, TargetNearestReal},
    {"can_launch_missile", TargetLaunchSynthetic, TargetLaunchReal},
    {"cross_country_delta", TargetDeltaSynthetic, TargetDeltaReal},
    {"cross_country_advance_y", TargetAdvanceYSynthetic, TargetAdvanceYReal},
    {"cross_country_advance_x", TargetAdvanceXSynthetic, TargetAdvanceXReal},
    {"figure_busy_or_flag10", TargetBusySynthetic, TargetBusyReal},
    {"figure_is_poseidon", TargetPoseidonSynthetic, TargetPoseidonReal},
    {"god_hostile_in_person", TargetGodSynthetic, TargetGodReal},
    {"find_kind3b_near", TargetFindSynthetic, TargetFindReal},
    {"next_owned_of_kind", TargetNextSynthetic, TargetNextReal},
    {"apollo_can_fight_monster", FightSynthetic, FightReal},
    {"figure_may_attack_mythic", FightSynthetic, FightReal},
    {"building_add_input_goods", GoodsInputSynthetic, GoodsInputReal},
    {"delivery_mark_building", GoodsDeliverySynthetic, GoodsDeliveryReal},
    {"house_image_group_level", GoodsLevelSynthetic, GoodsLevelReal},
    {"house_image_group", GoodsHouseSynthetic, GoodsHouseReal},
    {"route_reach_road", ReachBy<kReachRoadRule>, ReachReal},
    {"route_reach_mask_11c", ReachBy<0x11c>, ReachReal},
    {"route_reach_mask_15c", ReachBy<0x15c>, ReachReal},
    {"route_reach_mask_200", ReachBy<0x200>, ReachReal},
    {"route_reach_mask_13c", ReachBy<0x13c>, ReachReal},
    {"route_reach_mask_12c", ReachBy<0x12c>, ReachReal},
    {"route_reach_mask_19c", ReachBy<0x19c>, ReachReal},
    {"route_reach_mask_10c", ReachBy<0x10c>, ReachReal},
    {"route_reach_walls", ReachBy<kReachWallRule>, ReachReal},
    {"flood_reach_17d", SpreadReachSynthetic<0x17d>, ReachReal},
    {"flood_first_listed", SpreadListSynthetic<kSpreadListed, 0x11d>, SpreadListReal<kSpreadListed>},
    {"flood_find_last", SpreadListSynthetic<kSpreadLast, 0x19c>, SpreadListReal<kSpreadLast>},
    {"flood_find_first", SpreadListSynthetic<kSpreadFirst, 0x10c>, SpreadListReal<kSpreadFirst>},
    {"flood_all", SpreadReachSynthetic<0x10c>, ReachReal},
    {"region_label", RegionSynthetic, RegionReal},
    {"find_best_tile", SearchSynthetic<0>, SearchReal<0>},
    {"ring_best_tile", SearchSynthetic<1>, SearchReal<1>},
    {"ring_free_tile", SearchSynthetic<1>, SearchReal<1>},
    {"road_access_4", RoadWrapSynthetic, RoadWrapReal},
    {"road_access_two", RoadWrapSynthetic, RoadWrapReal},
    {"houses_take", HousesSynthetic<kHousesTakeFn>, HousesReal<kHousesTakeFn>},
    {"pop_mood_change", HousesSynthetic<kHousesMood>, HousesReal<kHousesMood>},
    {"pop_year_avg", HousesSynthetic<kHousesYear>, HousesReal<kHousesYear>},
    {"pop_leave", HousesSynthetic<kHousesLeave>, HousesReal<kHousesLeave>},
    {"worker_bonus", HousesSynthetic<kHousesBonus>, HousesReal<kHousesBonus>},
    {"bld_mark_16", HousesSynthetic<kHousesMark>, HousesReal<kHousesMark>},
    {"workers_full", HousesSynthetic<kHousesFull>, HousesReal<kHousesFull>},
    {"walker_valid", HousesSynthetic<kHousesWalker>, HousesReal<kHousesWalker>},
    {"value_tier", HousesSynthetic<kHousesTier>, HousesReal<kHousesTier>},
    {"list5_has", GcSynthetic<kGcList5>, GcReal<kGcList5>},
    {"restock_flags", GcSynthetic<kGcRestock>, GcReal<kGcRestock>},
    {"stock_flags", GcSynthetic<kGcStock>, GcReal<kGcStock>},
    {"goods_below", GcSynthetic<kGcBelow>, GcReal<kGcBelow>},
    {"goods_total_5", GcSynthetic<kGcTotal>, GcReal<kGcTotal>},
    {"progress_pct", GcSynthetic<kGcProgress>, GcReal<kGcProgress>},
    {"orchard_flag", GcSynthetic<kGcOrchard>, GcReal<kGcOrchard>},
    {"storage_receiver", GcSynthetic<kGcReceiver>, GcReal<kGcReceiver>},
    {"space_layers", GcSynthetic<kGcLayers>, GcReal<kGcLayers>},
    {"formation_first_living", FirstLivingSynthetic, FirstLivingReal},
    {"event_flag_a", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_flag_b", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_has_city", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_request", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_city", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_not_yet", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_under_way", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_months", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_progress", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_help_req", QuerySyntheticOf<kQueryEvent>, QueryRealOf<kQueryEvent>},
    {"event_other_live", QuerySyntheticOf<kQueryEventNumber>, QueryRealOf<kQueryEventNumber>},
    {"event_by_number", QuerySyntheticOf<kQueryNumber>, QueryRealOf<kQueryNumber>},
    {"event_filter", QuerySyntheticOf<kQueryListNumber>, QueryRealOf<kQueryListNumber>},
    {"event_due", QuerySyntheticOf<kQueryEventFlag>, QueryRealOf<kQueryEventFlag>},
    {"event_of_message", QuerySyntheticOf<kQueryListMessage>, QueryRealOf<kQueryListMessage>},
    {"event_amount", QuerySyntheticOf<kQueryEventGood>, QueryRealOf<kQueryEventGood>},
    {"company_city", QuerySyntheticOf<kQueryCompany>, QueryRealOf<kQueryCompany>},
    {"city_record_open", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_active", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_visible", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_vis_or_act", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_strength", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_strength_35", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_three_sum", QuerySyntheticOf<kQueryCity>, QueryRealOf<kQueryCity>},
    {"city_goods_flag", QuerySyntheticOf<kQueryCityGood>, QueryRealOf<kQueryCityGood>},
    {"city_bc_has", QuerySyntheticOf<kQueryCityGood>, QueryRealOf<kQueryCityGood>},
    {"city_c4_has", QuerySyntheticOf<kQueryCityGood>, QueryRealOf<kQueryCityGood>},
    {"map_city_a8_has", QuerySyntheticOf<kQueryMapValue>, QueryRealOf<kQueryMapValue>},
    {"map_city_bc_has", QuerySyntheticOf<kQueryMapValue>, QueryRealOf<kQueryMapValue>},
    {"map_city_c4_has", QuerySyntheticOf<kQueryMapValue>, QueryRealOf<kQueryMapValue>},
    {"map_object_city", QuerySyntheticOf<kQueryMapObject>, QueryRealOf<kQueryMapObject>},
    {"goal_event_10", QuerySyntheticOf<kQueryGoal>, QueryRealOf<kQueryGoal>},
    {"goal_city_2", QuerySyntheticOf<kQueryGoal>, QueryRealOf<kQueryGoal>},
    {"route_time", QuerySyntheticOf<kQueryRoute>, QueryRealOf<kQueryRoute>},
    {"adv_god_at", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"adv_monster_at", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"adv_hero_at", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"adv_god_slot", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"adv_monster_slot", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"adv_hero_slot", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"adv_mon_friendly", QuerySyntheticOf<kQueryAdventure>, QueryRealOf<kQueryAdventure>},
    {"god_hostile_mon", QuerySyntheticOf<kQueryPlain>, QueryRealOf<kQueryPlain>},
    {"god_friendly_mon", QuerySyntheticOf<kQueryPlain>, QueryRealOf<kQueryPlain>},
    {"monster_hero", QuerySyntheticOf<kQueryPlain>, QueryRealOf<kQueryPlain>},
    {"adv_slot_side", QuerySyntheticOf<kQueryPlain>, QueryRealOf<kQueryPlain>},
    {"hero_hall", QuerySyntheticOf<kQueryHero>, QueryRealOf<kQueryHero>},
    {"hero_can_build", QuerySyntheticOf<kQueryHero>, QueryRealOf<kQueryHero>},
    {"menu_has_item", QuerySyntheticOf<kQueryMenu>, QueryRealOf<kQueryMenu>},
    {"enemies_present", QuerySyntheticOf<kQueryFlag>, QueryRealOf<kQueryFlag>},
    {"track_tile", QuerySyntheticOf<kQueryTile>, QueryRealOf<kQueryTile>},
    {"type_god", QuerySyntheticOf<kQueryType>, QueryRealOf<kQueryType>},
    {"monster_on_land", QuerySyntheticOf<kQueryMonster>, QueryRealOf<kQueryMonster>},
    {"bld_is_orchard", QuerySyntheticOf<kQueryBuilding>, QueryRealOf<kQueryBuilding>},
    {"bld_is_field", QuerySyntheticOf<kQueryBuilding>, QueryRealOf<kQueryBuilding>},
    {"orchard_yield", QuerySyntheticOf<kQueryBuildingFlag>, QueryRealOf<kQueryBuildingFlag>},
    {"orchard_tree", QuerySyntheticOf<kQueryBuildingFlag>, QueryRealOf<kQueryBuildingFlag>},
    {"bld_for_figure", QuerySyntheticOf<kQueryFigureFirst>, QueryRealOf<kQueryFigureFirst>},
    {"god_can_build", QuerySyntheticOf<kQueryGod>, QueryRealOf<kQueryGod>},
    {"class_cost", QuerySyntheticOf<kQueryEstimate>, QueryRealOf<kQueryEstimate>},
    {"goods_god_wait", QuerySyntheticOf<kQueryGood>, QueryRealOf<kQueryGood>},
    // The month's, the year's and the tick's jobs (offline_periodic_inputs.cpp; the overall rating and the houses'
    // population on the event loop's state, which fills the ratings and the buildings they read).
    {"month_stats_roll", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"rating_overall", RatingOverallSynthetic, LoopNoArgumentsReal},
    {"houses_pop_sum", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"pop_req_yearly", LoopNoArgumentsSynthetic, LoopNoArgumentsReal},
    {"pay_wages", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"year_wages_roll", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"year_roll_pair", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"year_roll_e4", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"year_roll_b1a8", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"year_roll_aef4", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"year_totals", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"pop_record_month", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"govern_months", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"tick_cycles", PeriodicSyntheticOf<kPeriodicCity>, PeriodicRealOf<kPeriodicCity>},
    {"orchards_tick", PeriodicSyntheticOf<kPeriodicOrchards>, PeriodicRealOf<kPeriodicOrchards>},
    {"orchard_age_dec", PeriodicSyntheticOf<kPeriodicOrchardOne>, PeriodicRealOf<kPeriodicOrchardOne>},
    {"orchards_season", PeriodicSyntheticOf<kPeriodicOrchards>, PeriodicRealOf<kPeriodicOrchards>},
    {"orchard_reset", PeriodicSyntheticOf<kPeriodicOrchardOne>, PeriodicRealOf<kPeriodicOrchardOne>},
    {"gods_four_sanct", PeriodicSyntheticOf<kPeriodicGods>, PeriodicRealOf<kPeriodicGods>},
    {"bld85_cost_share", PeriodicSyntheticOf<kPeriodicCost>, PeriodicRealOf<kPeriodicCost>},
    {"unrest_level", PeriodicSyntheticOf<kPeriodicUnrest>, PeriodicRealOf<kPeriodicUnrest>},
    {"year_cycle_chk", PeriodicSyntheticOf<kPeriodicYearObject>, PeriodicRealOf<kPeriodicYearObject>},
    {"city_ratio_low", PeriodicSyntheticOf<kPeriodicCityRecord>, PeriodicRealOf<kPeriodicCityRecord>},
    {"tier_income", PeriodicSyntheticOf<kPeriodicTierObject>, PeriodicRealOf<kPeriodicTierObject>},
    {"tier_popularity", PeriodicSyntheticOf<kPeriodicTierObject>, PeriodicRealOf<kPeriodicTierObject>},
    {"fig_target_near", TargetNearSynthetic, TargetNearReal},
    {"fig_target_at", TargetAtSynthetic, TargetAtReal},
    {"fig_face_target", TargetFaceSynthetic, TargetFaceReal},
    {"fig_route_dir", PeriodicSyntheticOf<kPeriodicFigure>, PeriodicRealOf<kPeriodicFigure>},
    {"form_near_bld", FormationNearSynthetic, FormationNearReal},
    {"fig_nearest_of8", PointsSynthetic, PointsReal},
    {"monster_kind", PeriodicSyntheticOf<kPeriodicMonster>, PeriodicRealOf<kPeriodicMonster>},
    {"fig_near_kind35", TargetNear35Synthetic, TargetNear35Real},
    {"fig_near_reach", WarReachSynthetic, WarReachReal},
    {"best_of5", PeriodicSyntheticOf<kPeriodicBest5>, PeriodicRealOf<kPeriodicBest5>},
    {"fig_free_water", FreeWaterSynthetic, FreeWaterReal},
    {"roam_adj_roads", RoamSidesSynthetic, RoamSidesReal},
    {"undo_time", PeriodicSyntheticOf<kPeriodicUndo>, PeriodicRealOf<kPeriodicUndo>},
    {"event_is_kind1", PeriodicSyntheticOf<kPeriodicEvent>, PeriodicRealOf<kPeriodicEvent>},
    {"event_kind1_on", PeriodicSyntheticOf<kPeriodicEvent>, PeriodicRealOf<kPeriodicEvent>},
    {"event_field_2e", PeriodicSyntheticOf<kPeriodicEvent>, PeriodicRealOf<kPeriodicEvent>},
    {"event_kind4_on", PeriodicSyntheticOf<kPeriodicEvent>, PeriodicRealOf<kPeriodicEvent>},
    {"god_base_value", PeriodicSyntheticOf<kPeriodicGod>, PeriodicRealOf<kPeriodicGod>},
    {"god_value_flag", PeriodicSyntheticOf<kPeriodicGod>, PeriodicRealOf<kPeriodicGod>},
    {"bld_type_2c_85", PeriodicSyntheticOf<kPeriodicBuildingType>, PeriodicRealOf<kPeriodicBuildingType>},
    {"bld_type_29_36", PeriodicSyntheticOf<kPeriodicBuildingType>, PeriodicRealOf<kPeriodicBuildingType>},
    {"bld_type_set_4f", PeriodicSyntheticOf<kPeriodicBuildingType>, PeriodicRealOf<kPeriodicBuildingType>},
    {"bld_house_lived", PeriodicSyntheticOf<kPeriodicBuildingType>, PeriodicRealOf<kPeriodicBuildingType>},
    {"fig_route_ahead", PeriodicSyntheticOf<kPeriodicFigure>, PeriodicRealOf<kPeriodicFigure>},
    {"fig_kind_pct", PeriodicSyntheticOf<kPeriodicFigure>, PeriodicRealOf<kPeriodicFigure>},
    // The jobs that write through pointers into the game's tables (offline_pointer_inputs.cpp).
    {"house_svc_decay", PointerSyntheticOf<kPointerHouses>, PointerRealOf<kPointerHouses>},
    {"house_water_reset", PointerSyntheticOf<kPointerHouses>, PointerRealOf<kPointerHouses>},
    {"bld_desirability", PointerSyntheticOf<kPointerHouses>, PointerRealOf<kPointerHouses>},
    {"house_list_fill", PointerSyntheticOf<kPointerHouses>, PointerRealOf<kPointerHouses>},
    {"bld_timer_tick", PointerSyntheticOf<kPointerHouses>, PointerRealOf<kPointerHouses>},
    {"year_reset_counters", PointerSyntheticOf<kPointerHouses>, PointerRealOf<kPointerHouses>},
    {"coverage_a", PointerSyntheticOf<kPointerCoverage>, PointerRealOf<kPointerCoverage>},
    {"coverage_b", PointerSyntheticOf<kPointerCoverageB>, PointerRealOf<kPointerCoverageB>},
    {"granary_stocks", PointerSyntheticOf<kPointerGranaries>, PointerRealOf<kPointerGranaries>},
    {"bld_unlink_fig", PointerSyntheticOf<kPointerUnlink>, PointerRealOf<kPointerUnlink>},
    {"cities_year_clear", PointerSyntheticOf<kPointerCitiesYear>, PointerRealOf<kPointerCitiesYear>},
    {"year_roll_block", PointerSyntheticOf<kPointerYearBlock>, PointerRealOf<kPointerYearBlock>},
    {"city_add_favor", PointerSyntheticOf<kPointerCity>, PointerRealOf<kPointerCity>},
    {"city_favor_drift", PointerSyntheticOf<kPointerCity>, PointerRealOf<kPointerCity>},
    {"city_value_sub", PointerSyntheticOf<kPointerCity>, PointerRealOf<kPointerCity>},
    {"city_value_move", PointerSyntheticOf<kPointerCity>, PointerRealOf<kPointerCity>},
    {"queued_add", PointerSyntheticOf<kPointerQueue>, PointerRealOf<kPointerQueue>},
    {"route_find", PointerSyntheticOf<kPointerRoutes>, PointerRealOf<kPointerRoutes>},
    {"event_next_kind4", PointerSyntheticOf<kPointerEvents>, PointerRealOf<kPointerEvents>},
    {"invasion_next", PointerSyntheticOf<kPointerInvasion>, PointerRealOf<kPointerInvasion>},
    {"legion_totals", PointerSyntheticOf<kPointerArmies>, PointerRealOf<kPointerArmies>},
    {"legion_damage_dec", PointerSyntheticOf<kPointerFigures>, PointerRealOf<kPointerFigures>},
    {"legion_max_figs", PointerSyntheticOf<kPointerArmies>, PointerRealOf<kPointerArmies>},
    {"formation_dirs", PointerSyntheticOf<kPointerArmies>, PointerRealOf<kPointerArmies>},
    {"fig_unlink_target", PointerSyntheticOf<kPointerUnlinkTarget>, PointerRealOf<kPointerUnlinkTarget>},
    {"fig_scratch_clear", PointerSyntheticOf<kPointerScratch>, PointerRealOf<kPointerScratch>},
    {"terrain_img_ctx", PointerSyntheticOf<kPointerTerrain>, PointerRealOf<kPointerTerrain>},
    {"tile_nb_invert", PointerSyntheticOf<kPointerNeighbours>, PointerRealOf<kPointerNeighbours>},
    {"tile_nb_normalize", PointerSyntheticOf<kPointerNeighbours>, PointerRealOf<kPointerNeighbours>},
    {"msg_delays_dec", PointerSyntheticOf<kPointerMessages>, PointerRealOf<kPointerMessages>},
    // The functions that write into records or variables their callers hand in, and the bounded writers compared with
    // them (offline_buffer_inputs.cpp).
    {"queued_rec_init", BufferSyntheticOf<kBufferQueuedRecord>, BufferRealOf<kBufferQueuedRecord>},
    {"fig_trail_decay", BufferSyntheticOf<kBufferTrailDecay>, BufferRealOf<kBufferTrailDecay>},
    {"event_clear_fields", BufferSyntheticOf<kBufferEventClear>, BufferRealOf<kBufferEventClear>},
    {"city_relation", BufferSyntheticOf<kBufferCityRelation>, BufferRealOf<kBufferCityRelation>},
    {"node_pool_alloc", BufferSyntheticOf<kBufferNodePool>, BufferRealOf<kBufferNodePool>},
    {"text_upper", BufferSyntheticOf<kBufferTextUpper>, BufferRealOf<kBufferTextUpper>},
    // Lookups and an initializer that write only into their callers' variables (offline_lookup_inputs.cpp).
    {"trade_flags_pct", LookupSyntheticOf<kLookupTradeFlags>, LookupRealOf<kLookupTradeFlags>},
    {"slot_record_copy", LookupSyntheticOf<kLookupSlotCopy>, LookupRealOf<kLookupSlotCopy>},
    {"bld_slot_tile", LookupSyntheticOf<kLookupSlotTile>, LookupRealOf<kLookupSlotTile>},
    {"goto_target_ctor", LookupSyntheticOf<kLookupGotoTarget>, LookupRealOf<kLookupGotoTarget>},
    // Counts over the figures and the companies into their callers' variables (offline_army_inputs.cpp).
    {"fig_chain_leader", ArmySyntheticOf<kArmyChainLeader>, ArmyRealOf<kArmyChainLeader>},
    {"fig_count_type", ArmySyntheticOf<kArmyCountType>, ArmyRealOf<kArmyCountType>},
    {"fig_count_three", ArmySyntheticOf<kArmyCountThree>, ArmyRealOf<kArmyCountThree>},
    {"military_totals", ArmySyntheticOf<kArmyMilitaryTotals>, ArmyRealOf<kArmyMilitaryTotals>},
    {"fig_ring_target", ArmySyntheticOf<kArmyRingTarget>, ArmyRealOf<kArmyRingTarget>},
    {"model_layout", ModelSyntheticOf<kModelLookup>, ModelRealOf<kModelLookup>},
    {"model_table_5e4", ModelSyntheticOf<kModelLookup>, ModelRealOf<kModelLookup>},
    {"model_part_count", ModelSyntheticOf<kModelLookup>, ModelRealOf<kModelLookup>},
    {"model_table_ccc", ModelSyntheticOf<kModelLookup>, ModelRealOf<kModelLookup>},
    {"model_stage", ModelSyntheticOf<kModelMethod>, ModelRealOf<kModelMethod>},
    {"model_top_part", ModelSyntheticOf<kModelMethod>, ModelRealOf<kModelMethod>},
    {"model_workers", ModelSyntheticOf<kModelWorkers>, ModelRealOf<kModelWorkers>},
    {"model_layer_a", ModelSyntheticOf<kModelMethod>, ModelRealOf<kModelMethod>},
    {"model_layer_b", ModelSyntheticOf<kModelMethod>, ModelRealOf<kModelMethod>},
    {"type_farmlike", ModelSyntheticOf<kModelFarm>, ModelRealOf<kModelFarm>},
    {"god_sanct_type", ModelSyntheticOf<kModelGod>, ModelRealOf<kModelGod>},
    // The city's totals (offline/offline_city_inputs.cpp).
    {"house_tax_month", CitySyntheticOf<kCityTax>, CityRealOf<kCityTax>},
    {"trade_income", CitySyntheticOf<kCityTrade>, CityRealOf<kCityTrade>},
    {"city_income", CitySyntheticOf<kCityIncome>, CityRealOf<kCityIncome>},
    {"income_ratio_full", CitySyntheticOf<kCityIncomeRatio>, CityRealOf<kCityIncomeRatio>},
    {"income_ratio_ppl", CitySyntheticOf<kCityIncomeRatio>, CityRealOf<kCityIncomeRatio>},
    {"income_ratios", CitySyntheticOf<kCityIncomeRatios>, CityRealOf<kCityIncomeRatios>},
    {"houses_mood", CitySyntheticOf<kCityMood>, CityRealOf<kCityMood>},
    {"houses_room", CitySyntheticOf<kCityRoom>, CityRealOf<kCityRoom>},
    {"houses_culture", CitySyntheticOf<kCityCulture>, CityRealOf<kCityCulture>},
    {"bld_db_step", CitySyntheticOf<kCityCounterStep>, CityRealOf<kCityCounterStep>},
    {"storages_totals", CitySyntheticOf<kCityStorages>, CityRealOf<kCityStorages>},
    {"food_totals", CitySyntheticOf<kCityFood>, CityRealOf<kCityFood>},
    // The rings, the harvests, the building in several parts, the roads, the cities and the armies
    // (offline/offline_site_inputs.cpp).
    {"circuit_walk", SiteSyntheticOf<kSiteCircuit>, SiteRealOf<kSiteCircuit>},
    {"circuit_check", SiteSyntheticOf<kSiteCircuit>, SiteRealOf<kSiteCircuit>},
    {"harvest_months", SiteSyntheticOf<kSiteHarvest>, SiteRealOf<kSiteHarvest>},
    {"harvest_mark", SiteSyntheticOf<kSiteHarvestMark>, SiteRealOf<kSiteHarvestMark>},
    {"bld50_span", SiteSyntheticOf<kSiteSpan>, SiteRealOf<kSiteSpan>},
    {"bld50_road", SiteSyntheticOf<kSiteRoad>, SiteRealOf<kSiteRoad>},
    {"bld50_road_flag", SiteSyntheticOf<kSiteRoadFlag>, SiteRealOf<kSiteRoadFlag>},
    {"road_regions", SiteSyntheticOf<kSiteRegions>, SiteRealOf<kSiteRegions>},
    {"cities_drift", SiteSyntheticOf<kSiteCities>, SiteRealOf<kSiteCities>},
    {"tier_city_favor", SiteSyntheticOf<kSiteCityTier>, SiteRealOf<kSiteCityTier>},
    {"armies_morale", SiteSyntheticOf<kSiteArmies>, SiteRealOf<kSiteArmies>},
    {"coverage_refresh", SiteSyntheticOf<kSiteCoverage>, SiteRealOf<kSiteCoverage>},
    {"market_foods", AgoraSyntheticOf<kAgoraFoods>, AgoraRealOf<kAgoraFoods>},
    {"market_goods", AgoraSyntheticOf<kAgoraGoods>, AgoraRealOf<kAgoraGoods>},
    {"market_arms", AgoraSyntheticOf<kAgoraArms>, AgoraRealOf<kAgoraArms>},
    {"market_arms_src", AgoraSyntheticOf<kAgoraArmsSource>, AgoraRealOf<kAgoraArmsSource>},
    {"monument_goods", AgoraSyntheticOf<kAgoraMonument>, AgoraRealOf<kAgoraMonument>},
    {"labor_recalc", CompanySyntheticOf<kCompanyLabor>, CompanyRealOf<kCompanyLabor>},
    {"event_attitude", EventSyntheticOf<kEventAttitude>, EventRealOf<kEventAttitude>},
    {"event_att_class", EventSyntheticOf<kEventAttitude>, EventRealOf<kEventAttitude>},
    {"event_fill_msg", EventSyntheticOf<kEventFillMessage>, EventRealOf<kEventFillMessage>},
    {"event_msg_title", EventSyntheticOf<kEventMessageTitle>, EventRealOf<kEventMessageTitle>},
    {"event_msg_first", EventSyntheticOf<kEventMessageFirst>, EventRealOf<kEventMessageFirst>},
    {"event_defaults", EventSyntheticOf<kEventDefaults>, EventRealOf<kEventDefaults>},
    {"event_next_req", EventSyntheticOf<kEventNextRequest>, EventRealOf<kEventNextRequest>},
    {"event_travel", EventSyntheticOf<kEventTravel>, EventRealOf<kEventTravel>},
    {"event_warn", EventSyntheticOf<kEventWarn>, EventRealOf<kEventWarn>},
    {"obj_monuments", EventSyntheticOf<kEventMonuments>, EventRealOf<kEventMonuments>},
    {"adv_monument", EventSyntheticOf<kEventMonumentSlot>, EventRealOf<kEventMonumentSlot>},
    {"monument_variant", EventSyntheticOf<kEventMonumentKind>, EventRealOf<kEventMonumentKind>},
    {"target_ctor_3f", AgoraSyntheticOf<kAgoraTarget>, AgoraRealOf<kAgoraTarget>},
    {"target_ctor_40", AgoraSyntheticOf<kAgoraTarget>, AgoraRealOf<kAgoraTarget>},
    {"companies_count", CompanySyntheticOf<kCompanyRecount>, CompanyRealOf<kCompanyRecount>},
    {"morale_loss", CompanySyntheticOf<kCompanyMoraleLoss>, CompanyRealOf<kCompanyMoraleLoss>},
    {"morale_add", CompanySyntheticOf<kCompanyMoraleAdd>, CompanyRealOf<kCompanyMoraleAdd>},
    {"soldier_next_bld", CompanySyntheticOf<kCompanyNextHouse>, CompanyRealOf<kCompanyNextHouse>},
    {"attack_building", CompanySyntheticOf<kCompanyAttack>, CompanyRealOf<kCompanyAttack>},
    {"chain_leader_of", CompanySyntheticOf<kCompanyLeader>, CompanyRealOf<kCompanyLeader>},
    {"monster_stats", CompanySyntheticOf<kCompanyMonster>, CompanyRealOf<kCompanyMonster>},
    {"monster_release", CompanySyntheticOf<kCompanyRelease>, CompanyRealOf<kCompanyRelease>},
    {"desir_terrain", AgoraSyntheticOf<kAgoraTerrain>, AgoraRealOf<kAgoraTerrain>},
    {"reach_13d", AgoraSyntheticOf<kAgoraReach>, AgoraRealOf<kAgoraReach>},
    {"nearest_ring", AgoraSyntheticOf<kAgoraRing>, AgoraRealOf<kAgoraRing>},
    {"nb_quarry_le", AgoraSyntheticOf<kAgoraNeighbors>, AgoraRealOf<kAgoraNeighbors>},
    {"res_find", AgoraSyntheticOf<kAgoraFind>, AgoraRealOf<kAgoraFind>},
    {"res_find_in", AgoraSyntheticOf<kAgoraFindIn>, AgoraRealOf<kAgoraFindIn>},
    {"res_exists", AgoraSyntheticOf<kAgoraExists>, AgoraRealOf<kAgoraExists>},
    // The figures' routes, errands and targets (offline_order_inputs.cpp).
    {"route_remove", OrderSyntheticOf<kOrderRoute>, OrderRealOf<kOrderRoute>},
    {"route_next_dir", OrderSyntheticOf<kOrderDirection>, OrderRealOf<kOrderDirection>},
    {"cross_move", OrderSyntheticOf<kOrderMove>, OrderRealOf<kOrderMove>},
    {"place_at", OrderSyntheticOf<kOrderPlace>, OrderRealOf<kOrderPlace>},
    {"tile_heads", OrderSyntheticOf<kOrderHeads>, OrderRealOf<kOrderHeads>},
    {"dest_near_tile", OrderSyntheticOf<kOrderNearTile>, OrderRealOf<kOrderNearTile>},
    {"unlink_target", OrderSyntheticOf<kOrderUnlink>, OrderRealOf<kOrderUnlink>},
    {"attack_near", OrderSyntheticOf<kOrderAttack>, OrderRealOf<kOrderAttack>},
    {"monster_near_fig", OrderSyntheticOf<kOrderMonster>, OrderRealOf<kOrderMonster>},
    {"monster_near_tile", OrderSyntheticOf<kOrderMonsterTile>, OrderRealOf<kOrderMonsterTile>},
    {"hero_god", OrderSyntheticOf<kOrderGod>, OrderRealOf<kOrderGod>},
    {"hero_monster_not", OrderSyntheticOf<kOrderHero>, OrderRealOf<kOrderHero>},
    {"hero_monster_of", OrderSyntheticOf<kOrderHero>, OrderRealOf<kOrderHero>},
    {"hero_other", OrderSyntheticOf<kOrderHeroOther>, OrderRealOf<kOrderHeroOther>},
    {"hero_target_4", OrderSyntheticOf<kOrderHeroKinds>, OrderRealOf<kOrderHeroKinds>},
    {"priest_errand", OrderSyntheticOf<kOrderErrand>, OrderRealOf<kOrderErrand>},
    {"altar_reserve", OrderSyntheticOf<kOrderAltar>, OrderRealOf<kOrderAltar>},
    {"altar_wait", OrderSyntheticOf<kOrderAltar>, OrderRealOf<kOrderAltar>},
    {"altar_release", OrderSyntheticOf<kOrderAltar>, OrderRealOf<kOrderAltar>},
    {"altar_part", OrderSyntheticOf<kOrderAltarPart>, OrderRealOf<kOrderAltarPart>},
    {"carrier_next", OrderSyntheticOf<kOrderCarrier>, OrderRealOf<kOrderCarrier>},
    {"carrier_first", OrderSyntheticOf<kOrderCarrier>, OrderRealOf<kOrderCarrier>},
    {"turn_back", OrderSyntheticOf<kOrderTurnBack>, OrderRealOf<kOrderTurnBack>},
    {"seek_fire", OrderSyntheticOf<kOrderFire>, OrderRealOf<kOrderFire>},
    {"seek_intruder", OrderSyntheticOf<kOrderIntruder>, OrderRealOf<kOrderIntruder>},
    {"vendor_home", OrderSyntheticOf<kOrderVendor>, OrderRealOf<kOrderVendor>},
    {"vendor_done", OrderSyntheticOf<kOrderVendor>, OrderRealOf<kOrderVendor>},
    {"vendor_done_b", OrderSyntheticOf<kOrderVendor>, OrderRealOf<kOrderVendor>},
    {"free_kind33", OrderSyntheticOf<kOrderFree33>, OrderRealOf<kOrderFree33>},
    {"walker_accepts", OrderSyntheticOf<kOrderAccepts>, OrderRealOf<kOrderAccepts>},
    {"hunter_owned", OrderSyntheticOf<kOrderOwned>, OrderRealOf<kOrderOwned>},
    {"hunter_ready", OrderSyntheticOf<kOrderReady>, OrderRealOf<kOrderReady>},
    {"go_home_action", OrderSyntheticOf<kOrderHome>, OrderRealOf<kOrderHome>},
    {"company_timers", OrderSyntheticOf<kOrderCompanies>, OrderRealOf<kOrderCompanies>},
    {"god_soldiers", OrderSyntheticOf<kOrderSoldiers>, OrderRealOf<kOrderSoldiers>},
    {"nibble_add", OrderSyntheticOf<kOrderNibble>, OrderRealOf<kOrderNibble>},
    // The way of an enemy army over the map (offline_enemy_inputs.cpp).
    {"enemy_flood", EnemyFloodSynthetic, EnemyFloodReal},
    {"enemy_flood_call", EnemyFloodSynthetic, EnemyFloodReal},
    {"enemy_grid", EnemyGridSynthetic, EnemyGridReal},
    {"enemy_grid_all", EnemyGridAllSynthetic, EnemyGridAllReal},
    {"enemy_grid_jump", EnemyGridAllSynthetic, EnemyGridAllReal},
    // What an event asks of the city, a good nobody trades any more, a god's promised goods (offline_message_inputs.cpp).
    {"event_msg_fill", MessageSyntheticOf<kMessageAsks>, MessageRealOf<kMessageAsks>},
    {"trade_state_drop", MessageSyntheticOf<kMessageTrade>, MessageRealOf<kMessageTrade>},
    {"god_goods", MessageSyntheticOf<kMessageGoods>, MessageRealOf<kMessageGoods>},
    // The monuments' tick, a monument's parts, a sanctuary's entrance and altar, the companies the houses give
    // (offline_monument_inputs.cpp).
    {"monuments_tick", MonumentSyntheticOf<kMonumentTick>, MonumentRealOf<kMonumentTick>},
    {"monument_5_6d", MonumentSyntheticOf<kMonumentModel>, MonumentRealOf<kMonumentModel>},
    {"sanct_entrance", MonumentSyntheticOf<kMonumentEntrance>, MonumentRealOf<kMonumentEntrance>},
    {"altar_road_tile", MonumentSyntheticOf<kMonumentAltar>, MonumentRealOf<kMonumentAltar>},
    {"soldiers_count", MonumentSyntheticOf<kMonumentSoldiers>, MonumentRealOf<kMonumentSoldiers>},
    // The day's count of the workplaces, the farms on fertile ground, the goods on their way to each building
    // (offline_industry_inputs.cpp).
    {"industry_day", IndustrySyntheticOf<kIndustryDay>, IndustryRealOf<kIndustryDay>},
    {"farm_fertile", IndustrySyntheticOf<kIndustryFarm>, IndustryRealOf<kIndustryFarm>},
    {"footprint_terrain", IndustrySyntheticOf<kIndustryTerrain>, IndustryRealOf<kIndustryTerrain>},
    {"footprint_fertile", IndustrySyntheticOf<kIndustryFertile>, IndustryRealOf<kIndustryFertile>},
    {"building_fertile", IndustrySyntheticOf<kIndustryGround>, IndustryRealOf<kIndustryGround>},
    {"incoming_goods", IndustrySyntheticOf<kIndustryIncoming>, IndustryRealOf<kIndustryIncoming>},
    // Who takes a storage's goods, and whether the storages have room (offline_receiver_inputs.cpp).
    {"storage_send_find", TakerSyntheticOf<kTakerFind>, TakerRealOf<kTakerFind>},
    {"goods_receiver", TakerSyntheticOf<kTakerAny>, TakerRealOf<kTakerAny>},
    {"workshop_receiver", TakerSyntheticOf<kTakerWorkshop>, TakerRealOf<kTakerWorkshop>},
    {"storage_can_send", TakerSyntheticOf<kTakerCanSend>, TakerRealOf<kTakerCanSend>},
    {"storages_room", TakerSyntheticOf<kTakerRoom>, TakerRealOf<kTakerRoom>},
    // Where a stall's buyer finds its goods (offline_market_inputs.cpp).
    {"market_supply", MarketSupplySynthetic, MarketSupplyReal},
    {"agora_main", AgoraMainSynthetic, AgoraMainReal},
    // Who can walk on a tile (offline_route_mask_inputs.cpp).
    {"route_mask", RouteMaskSynthetic, RouteMaskReal},
    {"route_mask_all", RouteMaskAllSynthetic, RouteMaskAllReal},
    // A turn of the random numbers (offline_random_inputs.cpp).
    {"random_next", RandomNextSynthetic, RandomNextReal},
    // The companies made and taken away (offline_company_inputs.cpp).
    {"company_create", CompanyCreateSynthetic, CompanyCreateReal},
    {"company_remove", CompanyRemoveSynthetic, CompanyRemoveReal},
    // A sanctuary's priests (offline_priest_inputs.cpp).
    {"priest_spawn", PriestSpawnSynthetic, PriestSpawnReal},
    {"priest_collect", PriestCollectSynthetic, PriestCollectReal},
    // Missiles, carts and what is thrown at a building (offline_missile_inputs.cpp).
    {"missile_launch", MissileLaunchSynthetic, MissileLaunchReal},
    {"cart_train", CartTrainSynthetic, CartTrainReal},
    {"effect_at_building", EffectAtBuildingSynthetic, EffectAtBuildingReal},
    // The herds and the day's round of the companies (offline_herd_inputs.cpp).
    {"herd_spawn", HerdSpawnSynthetic, HerdSpawnReal},
    {"formation_update", FormationUpdateSynthetic, FormationUpdateReal},
    {"herd_animals", HerdAnimalsSynthetic, HerdAnimalsReal},
    // The schools' walkers and the carts of the corrals and the chariot factories (offline_school_inputs.cpp,
    // offline_cart_sender_inputs.cpp).
    {"scholar_send", ScholarSendSynthetic, ScholarSendReal},
    {"astronomer_send", AstronomerSendSynthetic, AstronomerSendReal},
    {"trainees_send", TraineesSendSynthetic, TraineesSendReal},
    {"inventor_send", InventorSendSynthetic, InventorSendReal},
    {"workshop_trainee", WorkshopTraineeSynthetic, WorkshopTraineeReal},
    {"curator_send", CuratorSendSynthetic, CuratorSendReal},
    {"corral_cart", CorralCartSynthetic, CorralCartReal},
    {"chariot_buyer", ChariotBuyerSynthetic, ChariotBuyerReal},
    // The agoras' vendors and the carriers behind them (offline_vendor_inputs.cpp).
    {"vendor_food_slot", VendorCartSyntheticOf<kVendorCartFoodSlot>, VendorCartRealOf<kVendorCartFoodSlot>},
    {"vendor_goods_slot", VendorCartSyntheticOf<kVendorCartGoodsSlot>, VendorCartRealOf<kVendorCartGoodsSlot>},
    {"vendor_arm_slot", VendorCartSyntheticOf<kVendorCartArmamentSlot>, VendorCartRealOf<kVendorCartArmamentSlot>},
    {"vendor_arms_take", VendorCartSyntheticOf<kVendorCartArmsTake>, VendorCartRealOf<kVendorCartArmsTake>},
    {"vendor_food_take", VendorCartSyntheticOf<kVendorCartFoodTake>, VendorCartRealOf<kVendorCartFoodTake>},
    {"vendor_goods_take", VendorCartSyntheticOf<kVendorCartGoodsTake>, VendorCartRealOf<kVendorCartGoodsTake>},
    {"vendor_arm_take", VendorCartSyntheticOf<kVendorCartArmamentTake>, VendorCartRealOf<kVendorCartArmamentTake>},
    {"vendor_arms_make", VendorCartSyntheticOf<kVendorCartArmsMake>, VendorCartRealOf<kVendorCartArmsMake>},
    {"vendor_goods_make", VendorCartSyntheticOf<kVendorCartGoodsMake>, VendorCartRealOf<kVendorCartGoodsMake>},
    {"vendor_arm_make", VendorCartSyntheticOf<kVendorCartArmamentMake>, VendorCartRealOf<kVendorCartArmamentMake>},
    {"vendor_food_make", VendorCartSyntheticOf<kVendorCartFoodMake>, VendorCartRealOf<kVendorCartFoodMake>},
    // The immigrants, the homeless and the houses' walkers (offline_immigrant_inputs.cpp).
    {"immigrant_cart", ImmigrantCartSynthetic, ImmigrantCartReal},
    {"immigrant_family", ImmigrantFamilySynthetic, ImmigrantFamilyReal},
    {"immigrants_send", ImmigrantsSendSynthetic, ImmigrantsSendReal},
    {"homeless_create", HomelessCreateSynthetic, HomelessCreateReal},
    {"houses_evict", HousesEvictSynthetic, HousesEvictReal},
    {"house_walkers_random", HouseWalkersSynthetic, HouseWalkersReal},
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
    {"figure_stat", 2},
    {"figure_find_target", 2},    // 0x4e1670 (figure, limit); 0xc after it (0x4d26f2 takes 0x18 for both calls)
    {"flood_from_tile", 2},       // 0x58d500 (x, y); 8 after it (0x4a4107)           // 0x4e1b20 (figure, item); 8 after it (0x4dcd92)
    {"footprint_tile_test", 5},     // 0x4a4e70 (x, y, 1, size, index)
    {"foreign_city_index", 1},      // 0x5b9350 (value)
    {"foreign_city_flag", 1},       // 0x5b93a0 (index)
    {"population_highest_update", 0}, // 0x566930: no arguments (reached by a jump from 0x567639)
    {"building_class_raw", 1},      // 0x4e8d20 (building)
    {"cross_country_init", 6},    // 0x4d9980 (figure, x1, y1, x2, y2, flag); 0x18 after it (0x4d9bfa)
    // What the figures' routes, errands and targets call: the figures of a tile, the monsters, the gods, the ways.
    // free_tile_near (0x461c20) has no row: it is given the addresses of its caller's own two argument slots.
    {"figure_tile_remove", 1},  // 0x4dca70 (figure); 4 after it (0x4d9765)
    {"figure_tile_add", 1},     // 0x4dc860 (figure); its caller 0x4e3220 takes 4 off after it
    {"closest_intruder", 3},    // 0x4cd710 (x, y, farthest); 0xc after it
    {"service_any", 1},         // 0x4e9160 and the eight below (building); 4 after each (0x4e9310's places)
    {"service_2", 1},
    {"service_4", 1},
    {"service_none", 0}, // 0x469300 reads none
    {"service_9", 1},
    {"service_a", 1},
    {"service_b", 1},
    {"service_c", 1},
    {"service_d", 1},
    {"route_reaches_water", 4}, // 0x58b560 (x, y, x2, y2); 0x10 after it
    {"monster_figure_at", 1, core::reimpl::offline::CalleeThis::kCompared},     // 0x52f1d0 (place): ret 4, reads this
    {"god_figure", 0, core::reimpl::offline::CalleeThis::kCompared},            // 0x4ea490: no arguments, reads this
    {"model_is_altar", 1, core::reimpl::offline::CalleeThis::kCompared},        // 0x546550 (building): ret 4, this
    {"god_followers_release", 1, core::reimpl::offline::CalleeThis::kNotRead},  // 0x4ef0f0 (figure): ret 4
    // The four of the gods, heroes and monsters: the callers set ecx to a fixed object just before each call.
    {"god_sanctuary_get", 0, core::reimpl::offline::CalleeThis::kCompared},    // 0x4e8bf0: no arguments, reads this
    {"god_sanctuary_active", 0, core::reimpl::offline::CalleeThis::kCompared}, // 0x4e9440: no arguments, hands this on
    {"gods_may_fight", 2, core::reimpl::offline::CalleeThis::kCompared},       // 0x4ee5b0 (first, second): ret 8 (0x4ee62b), hands this on
    {"hero_monster_check", 2},    // 0x4fcd60 (hero, monster); 8 after it (0x4d5454)
    // The callers set ecx to a fixed object (0x69d980) that the method does not read.
    {"edge_step_418b00", 1, core::reimpl::offline::CalleeThis::kNotRead}, // 0x418b00 (tile): ret 4 (0x418b21)
    {"houses_remove_people", 2}, // 0x487020 (people, flag); its caller takes 0xc off after the next call (0x566e28)
    // The caller sets ecx to 0xdb68aa (0x48d22a) and hands it on; neither 0x4a9680 nor 0x4a9590 reads it.
    {"building_is_farm_4a9680", 1, core::reimpl::offline::CalleeThis::kNotRead}, // 0x4a9680 (building): ret 4
    // 0x5344a0 (building type): ret 4 (0x5344b5); its first instruction reads the argument, ecx is never read.
    {"building_type_is_sanctuary_or_75", 1, core::reimpl::offline::CalleeThis::kNotRead},
    {"armies_morale_add_with_42", 1},    // 0x4de0e0 (change); 8 off after both calls (0x4ddf73, 0x4ddfb9)
    {"armies_morale_add_without_42", 1}, // 0x4de120 (change); the same
    {"event_is_request_kind7", 0, core::reimpl::offline::CalleeThis::kCompared}, // 0x469420: no arguments, reads this
    {"event_message_base_plus3", 1},  // 0x4735c0 (number); 4 after it (0x475e78)
    {"event_message_base_plus15", 1}, // 0x4735e0 (number); 4 after it (0x475ea9)
    {"player_city_index", 0},         // 0x4621e0: no arguments; ecx is written before it is read (0x4621e5)
    {"desirability_add_by_size", 7},  // 0x4a4bf0; 0x1c after it (0x493e05)
    {"sound_stub", 1},                // 0x5a3d00; 4 after it (0x4de5ca)
    // 0x569610: no arguments; its caller sets ecx to 0xfe6a58 (0x4865b0), written before it is read (0x569622).
    {"wage_level_nearest", 0, core::reimpl::offline::CalleeThis::kNotRead},
    // 0x546530 and 0x5463b0 (building): ret 4; both hand ecx on to 0x53c200, which reads it (0x53c201).
    {"model_says_9c", 1, core::reimpl::offline::CalleeThis::kCompared},
    {"model_says_8c", 1, core::reimpl::offline::CalleeThis::kCompared},
    {"trade_city_any_3c", 2},  // 0x460e30 (good, flag); 8 after it (0x5bad45)
    {"trade_city_any_18", 2},  // 0x460f10 (good, flag); 8 after it (0x5bad64)
    {"storages_add_goods", 4}, // 0x489230 (good, loads, flag, flag); 0x10 after it (0x488a73, 0x4e6829)
    // 0x534d60 (building): ret 4 (0x534f3c); this is read (0x534d6a) and handed on.
    {"pyramid_lifts_update", 1, core::reimpl::offline::CalleeThis::kCompared},
    // 0x546570 (building): ret 4 (0x54658d); ecx is handed on to 0x53c200, which reads it (0x53c201).
    {"model_is_entrance", 1, core::reimpl::offline::CalleeThis::kCompared},
    {"palace_road_tile", 0}, // 0x4a3d40: no arguments; ecx is written before it is read (0x4a3d43)
    {"goods_not_needed", 1}, // 0x4873f0 (building); 4 after it (0x48ac19, 0x5b44d6)
    {"building_count_stocks", 1}, // 0x40f630 (building): cdecl, reads [esp+4] only, ecx is written first
    {"figure_create", 6},        // 0x4d9fd0 (owner, kind, x, y, direction, on the map); 0x18 after it (0x40d772)
    {"figure_delete", 1},        // 0x4da250 (figure); 4 after it (0x4de9d4)
    // storage_take_400_any (0x4e9e50) has no row: its second argument is the address of its caller's own local, which a
    // row can say only of a registration. Its first, the storage, is so not compared either: a wrong one shows in the
    // goods that leave it (its memory is compared), not in a call that finds too few and writes nothing.
    {"invasion_counters_day", 0}, // 0x500910: no arguments (nothing taken off after 0x4ddd66)
    {"figure_start_roaming", 1}, // 0x4d6630 (figure); 4 after it (0x432ae3)
    {"good_total_or_market", 1}, // 0x40f890 (good); 4 after it (0x495dac)
    {"vendor_chain_end", 1},               // 0x4ce740 (figure); one push before each call (0x4cfcd6)
    {"vendor_loads_of_armament", 6},       // 0x4ceb40; 0x18 after it (0x4cfcc8)
    {"vendor_loads_from_food_storage", 6}, // 0x4ced40; 0x18 after it (0x4cfa27)
    {"effect_figure_create", 10}, // 0x4104d0; 0x28 after it (0x412ddf)
    // 0x5bff90 (building, kind): ret 8 (0x5c002b); the one caller sets ecx (0x5bff28)
    {"house_walker_create", 2, core::reimpl::offline::CalleeThis::kCompared},
    {"company_deselect", 1}, // 0x5248d0 (company); 4 after it (0x4de9e7)
};
const int kCalleeArgCount = static_cast<int>(sizeof kCalleeArgs / sizeof kCalleeArgs[0]);

// city_warning_show (0x5231e0) has its text with the [names] filled in put into a buffer on its own stack (0x5232a7 .. 0x5232b7) and stores the
// buffer's address in 0xf13a60 (0x5232be), the text to be drawn next (28 instructions of the exe store there). A dword
// that is not listed here stays DIFFERENT; each entry is approved on its own.
const core::reimpl::offline::StackAddress kStackAddresses[] = {
    {0xf13a60, "city_warning_show"},
};
const int kStackAddressCount = static_cast<int>(sizeof kStackAddresses / sizeof kStackAddresses[0]);

// Where this of the methods that read it points, from the instruction that sets ecx at their call sites: the events
// (0x46d3b1: from 0x9173f4 in steps of 0x7c; 150 of them in the saved game), their list (0x46dfa5, 0x47581c:
// 0x9173f0), the foreign cities (0x5b936b: from 0x8fbac0 in steps of 0x23c up to 0x8febe8), the world map's objects
// (0x460b48: from 0x8febe8 in steps of 72; 200), its routes (0x462972: 324 times a
// number below 232, from 0x9034f8), the goals (0x526a9f: from 0xfe2774 in steps of 0x4c; 6), the adventure's settings
// (0x46b3f5: 0xffa450), the heroes (0x403d89: 28 times a number from 1, from 0xf0e4cc; 8) and the monsters
// (0x4c87cf: 32 times a kind, from 0xfe43f0; 18), and the gods (0x4e5fb8: from 0xef5dd8 in steps of 52; 14).
namespace {

const core::reimpl::offline::ThisObjects kObjectRows[] = {
    {"event_next_req", 0x9173f0, 0, 1}, // the events' list, at its 16 call sites
    {"event_travel", 0x9173f4, 124, 150},
    {"event_warn", 0x9173f4, 124, 150},
    {"event_attitude", 0x9173f4, 124, 150},
    {"event_att_class", 0x9173f4, 124, 150},
    {"event_fill_msg", 0x9173f4, 124, 150},
    {"event_msg_title", 0x9173f4, 124, 150},
    {"event_msg_first", 0x9173f4, 124, 150},
    {"adv_monument", 0xffa450, 0, 1},  // the adventure's settings, at its 8 call sites
    {"monster_stats", 0xfe43b0, 0, 1}, // the fighting monster's numbers
    {"event_flag_a", 0x9173f4, 124, 150},
    {"event_flag_b", 0x9173f4, 124, 150},
    {"event_has_city", 0x9173f4, 124, 150},
    {"event_request", 0x9173f4, 124, 150},
    {"event_city", 0x9173f4, 124, 150},
    {"event_not_yet", 0x9173f4, 124, 150},
    {"event_under_way", 0x9173f4, 124, 150},
    {"event_months", 0x9173f4, 124, 150},
    {"event_progress", 0x9173f4, 124, 150},
    {"event_help_req", 0x9173f4, 124, 150},
    {"event_other_live", 0x9173f4, 124, 150},
    {"event_filter", 0x9173f0, 0, 1},
    {"event_due", 0x9173f4, 124, 150},
    {"event_of_message", 0x9173f0, 0, 1},
    {"event_amount", 0x9173f4, 124, 150},
    {"city_record_open", 0x8fbac0, 572, 22},
    {"city_active", 0x8fbac0, 572, 22},
    {"city_visible", 0x8fbac0, 572, 22},
    {"city_vis_or_act", 0x8fbac0, 572, 22},
    {"city_strength", 0x8fbac0, 572, 22},
    {"city_strength_35", 0x8fbac0, 572, 22},
    {"city_three_sum", 0x8fbac0, 572, 22},
    {"city_goods_flag", 0x8fbac0, 572, 22},
    {"city_bc_has", 0x8fbac0, 572, 22},
    {"city_c4_has", 0x8fbac0, 572, 22},
    {"map_object_city", 0x8febe8, 72, 200},
    {"goal_event_10", 0xfe2774, 76, 6},
    {"goal_city_2", 0xfe2774, 76, 6},
    {"route_time", 0x9034f8, 324, 232},
    {"adv_god_at", 0xffa450, 0, 1},
    {"adv_monster_at", 0xffa450, 0, 1},
    {"adv_hero_at", 0xffa450, 0, 1},
    {"adv_god_slot", 0xffa450, 0, 1},
    {"adv_monster_slot", 0xffa450, 0, 1},
    {"adv_hero_slot", 0xffa450, 0, 1},
    {"adv_mon_friendly", 0xffa450, 0, 1},
    {"hero_hall", 0xf0e4e8, 28, 8},
    // slot_record_copy (0x4faa40): this is a hero, 0xf0e4e8 + 28 * n (its callers set ecx so).
    {"slot_record_copy", 0xf0e4e8, 28, 8},
    {"hero_can_build", 0xf0e4e8, 28, 8},
    {"monster_on_land", 0xfe43f0, 32, 18},
    {"god_can_build", 0xef5dd8, 52, 14},
    // Three fixed objects: the year's (0x565a80's callers set ecx to 0xfe6908), the city's (0xfe6a58) and the
    // tiers' (0xff80d0).
    {"year_cycle_chk", 0xfe6908, 0, 1},
    {"city_ratio_low", 0xfe6a58, 0, 1},
    {"tier_income", 0xff80d0, 0, 1},
    {"tier_popularity", 0xff80d0, 0, 1},
    // A monster kind's record (0x52f150 reads only its first dword): the callers' this is 0xfe43f0 + 32 times a
    // figure's +0xb.
    {"monster_kind", 0xfe43f0, 32, 256},
    {"event_is_kind1", 0x9173f4, 124, 150},
    {"event_kind1_on", 0x9173f4, 124, 150},
    {"event_field_2e", 0x9173f4, 124, 150},
    {"event_kind4_on", 0x9173f4, 124, 150},
    {"god_base_value", 0xef5dd8, 52, 14},
    {"god_value_flag", 0xef5dd8, 52, 14},
    // orchard_flag (0x4a98c0): its one call site sets ecx to 0xdb68aa (0x48d22a), a small table of the day the
    // method reads from this - 1 to this + 5 (the generators set those seven bytes).
    {"orchard_flag", 0xdb68aa, 0, 1},
    // The foreign cities' methods (their callers: a city of the 22 from 0x8fbac0), the queue of records (0x7796d0),
    // the routes (0x9034f8) and the events' list (0x9173f0), as their call sites set ecx.
    {"city_add_favor", 0x8fbac0, 0x23c, 22},
    {"city_favor_drift", 0x8fbac0, 0x23c, 22},
    {"city_value_sub", 0x8fbac0, 0x23c, 22},
    {"city_value_move", 0x8fbac0, 0x23c, 22},
    {"queued_add", 0x7796d0, 0, 1},
    {"route_find", 0x9034f8, 0, 1},
    {"event_next_kind4", 0x9173f0, 0, 1},
    {"invasion_next", 0x9173f0, 0, 1},
    // city_relation (0x42cf10): its 37 call sites set ecx to one of the 22 foreign cities.
    {"city_relation", 0x8fbac0, 0x23c, 22},
    // node_pool_alloc (0x4ab9a0): its 10 call sites set ecx to one of the two pools.
    {"node_pool_alloc", 0xda2ff8, 0, 1},
    {"node_pool_alloc", 0xdacc50, 0, 1},
    // The models' manager (0x53c2c0 and the three like it: 0xfe5100 at 39, 11, 46 and 12 of their call sites, at some
    // as the immediate, at the others the caller's own this followed up through its callers; the rest not followed). The model objects (the five methods are reached only
    // through the objects' tables of methods): 16 bytes each from 0xfe4638, every one of the 170 named by the tables at
    // 0x640e08 (164 entries) and 0x641098 (7 entries, one of them a second time). The gods (0x4e8b40's one caller,
    // 0x4e8bf0, hands on its own this: a god from 0xef5dd8 in steps of 52; 14).
    {"model_layout", 0xfe5100, 0, 1},
    {"model_table_5e4", 0xfe5100, 0, 1},
    {"model_part_count", 0xfe5100, 0, 1},
    {"model_table_ccc", 0xfe5100, 0, 1},
    {"model_stage", 0xfe4638, 16, 170},
    {"model_top_part", 0xfe4638, 16, 170},
    {"model_workers", 0xfe4638, 16, 170},
    {"model_layer_a", 0xfe4638, 16, 170},
    {"model_layer_b", 0xfe4638, 16, 170},
    {"god_sanct_type", 0xef5dd8, 52, 14},
    // The city's income table and the ring's size (each call site sets ecx to the one object).
    {"income_ratios", 0xfe6a58, 0, 1},
    {"circuit_walk", 0xff80d0, 0, 1},
    {"circuit_check", 0xff80d0, 0, 1},
    {"tier_city_favor", 0xff80d0, 0, 1},
    // The harvest's two: the same object as orchard_flag's; the second only hands this on.
    {"harvest_months", 0xdb68aa, 0, 1},
    {"harvest_mark", 0xdb68aa, 0, 1},
    {"event_msg_fill", 0x9173f4, 124, 150}, // an event, as 0x474500's (the same three callers, whose own callers are not all read, and 0x4757b0's result)
    {"god_goods", 0xef5dd8, 52, 14},        // the one call site 0x4e6b53: from 0xef5dd8 to 0xef60b0 in steps of 52
    {"monuments_tick", 0xfe5100, 0, 1}, // the models' manager: its one call site 0x513b25
    {"soldiers_count", 0xfe6a58, 0, 1}, // the city: its one call site 0x4838e2 (set at 0x4838d3)
};
// A message, 60 bytes: 0x47581c and nine more give a record of the messages' list, 0x5219d2 may give one of its
// caller's. Of the message only the word at +0x28 is read.
const core::reimpl::offline::BufferArg kBufferRows[] = {
    {"event_of_message", 0, 60, QueryMessageFill},
    {"best_of5", 0, 20, Best5Fill}, // five ints on the caller's stack
    // The lists of the three list fills (their third argument). The callers hand in a local array of their own stack
    // (0x48a4f0, 0x4d0765, 0x48a4cc), a list of the game's
    // data (0xb16bb4, 0xdb6bb4, from 0xa3fdc4) or one their own caller gave them (0x4d7d10): the generators hand in a
    // buffer of 4000 entries (SpreadListFill), the most a caller gives.
    // The first one's fourth argument is the number of entries: it reads them from the last to the first and no other
    // (0x588b53 .. 0x588b79). 0x4d05f0's list has room for 300 only.
    {"flood_first_listed", 2, kSpreadListBytes, SpreadListFill, false, 3, 4},
    {"flood_find_last", 2, kSpreadListBytes, SpreadListFill},
    {"flood_find_first", 2, kSpreadListBytes, SpreadListFill},
    // list5_has (0x40d820): its callers hand in five dwords of their caller's stack (0x40a6f5, 0x495caa, 0x56f516
    // through 0x40ead0), cleared to -1 and filled with goods.
    {"list5_has", 2, 20, List5Fill},
    // queued_add (0x42eec0): the record to add, 16 bytes its callers build on their own stack.
    {"queued_add", 0, 16, QueueRecordFill},
    // queued_rec_init (0x42ee10): this is the record to set, 16 bytes; 19 of its 22 call sites hand in one on their
    // own stack, 2 an entry of an array on their stack, 1 an entry of the queued records (0x7796d4, declared).
    {"queued_rec_init", -1, 16, BufferBytesFill},
    // event_clear_fields (0x467630): this is an event, 0x7c bytes: one of the events' table, an entry of the two
    // arrays at 0x6aa750 (declared), or one in a container on its caller's stack (0x50c5c0).
    {"event_clear_fields", -1, 0x7c, BufferBytesFill},
    // trade_flags_pct (0x48ca00): two byte variables and a dword of its one caller's frame.
    {"trade_flags_pct", 3, 1, BufferBytesFill},
    {"trade_flags_pct", 4, 1, BufferBytesFill},
    {"trade_flags_pct", 5, 4, BufferBytesFill},
    // slot_record_copy (0x4faa40): the 24-byte local every caller hands in (six dwords copied).
    {"slot_record_copy", 0, 24, BufferBytesFill},
    // bld_slot_tile (0x56f940): x and y (two dwords), a dword and a byte of its callers' frames.
    {"bld_slot_tile", 0, 8, BufferBytesFill},
    {"bld_slot_tile", 3, 4, BufferBytesFill},
    {"bld_slot_tile", 4, 1, BufferBytesFill},
    // goto_target_ctor (0x40bc20): this is a 0x18-byte object on its caller's stack (written +0 .. +0x15).
    {"goto_target_ctor", -1, 0x18, BufferBytesFill},
    // fig_chain_leader (0x4c3600): the step counter, a dword of its callers' frames (0x4c366a, 0x4c3690).
    {"fig_chain_leader", 1, 4, BufferBytesFill},
    // fig_count_type (0x4f7b20): the two counts, dwords of each of its 7 callers' frames. Both are set to 0 (0x4f7b3b,
    // 0x4f7b41) before its first jump (0x4f7b4b) and before anything reads them (0x4f7b69, 0x4f7b75, 0x4f7b83,
    // 0x4f7b85).
    {"fig_count_type", 2, 4, BufferBytesFill, true},
    {"fig_count_type", 3, 4, BufferBytesFill, true},
    // fig_count_three (0x4f7ba0): three counts and three last numbers, six dwords of its one caller's frame, which leaves
    // them as they are: the counts are set to 0 before they are read (0x4f7bb4, 0x4f7bbf, 0x4f7bc5), the numbers only
    // written (0x4f7bec, 0x4f7bfd, 0x4f7c0c).
    {"fig_count_three", 0, 4, BufferBytesFill, true},
    {"fig_count_three", 1, 4, BufferBytesFill, true},
    {"fig_count_three", 2, 4, BufferBytesFill, true},
    {"fig_count_three", 3, 4, BufferBytesFill, true},
    {"fig_count_three", 4, 4, BufferBytesFill, true},
    {"fig_count_three", 5, 4, BufferBytesFill, true},
    // military_totals (0x568540): three dwords of each of its 4 callers' frames.
    {"military_totals", 0, 4, BufferBytesFill},
    {"military_totals", 1, 4, BufferBytesFill},
    {"military_totals", 2, 4, BufferBytesFill},
    // fig_ring_target (0x56a9f0): the target and the first other figure, dwords of its 3 callers' frames.
    {"fig_ring_target", 1, 4, BufferBytesFill},
    {"fig_ring_target", 2, 4, BufferBytesFill},
    // bld50_span (0x5b02e0): four dwords of its one caller's frame, each written before it is read.
    {"bld50_span", 1, 4, BufferBytesFill},
    {"bld50_span", 2, 4, BufferBytesFill},
    {"bld50_span", 3, 4, BufferBytesFill},
    {"bld50_span", 4, 4, BufferBytesFill},
    // event_defaults (0x467590): this is an event, 0x7c bytes, as event_clear_fields' is.
    {"event_defaults", -1, 0x7c, EventBytesFill},
    // event_fill_msg (0x474500): a local message of its callers' frames, at least 0x2c bytes, only written.
    {"event_fill_msg", 0, 0x2c, EventBytesFill},
    // monument_variant (0x587660): a 12-byte copy on its caller's stack (0x5875fb) or a record of a fixed table.
    {"monument_variant", -1, 12, MonumentRecordFill},
    // The market's three lists: five dwords of the caller's frame, each set to -1 before anything is read.
    {"market_foods", 2, 20, BufferBytesFill},
    {"market_goods", 2, 20, BufferBytesFill},
    {"market_arms", 2, 20, BufferBytesFill},
    // The two agoras' targets: a 0x18-byte object on the caller's stack, as goto_target_ctor's.
    {"target_ctor_3f", -1, 0x18, BufferBytesFill},
    {"target_ctor_40", -1, 0x18, BufferBytesFill},
    // The tile found, x and y: two dwords of the caller's frame. The result does not tell whether they were
    // written: 0 may come after a batch that wrote them, 1 without a write when the way is 10,000 steps or more.
    {"res_find", 4, 4, BufferBytesFill},
    {"res_find", 5, 4, BufferBytesFill},
    {"res_find_in", 8, 4, BufferBytesFill},
    {"res_find_in", 9, 4, BufferBytesFill},
    // soldier_next_bld (0x4cdc50): three dwords of its caller's frame, only written.
    {"soldier_next_bld", 1, 4, BufferBytesFill},
    {"soldier_next_bld", 2, 4, BufferBytesFill},
    {"soldier_next_bld", 3, 4, BufferBytesFill},
    // event_msg_fill (0x4745e0): a message content, 42 bytes: a local of three callers' frames, or one in the messages'
    // list (0xfd3848 + 60 * n, declared; not made here); written up to +0x17, and +0x16 read back after it is written.
    {"event_msg_fill", 0, kMessageContentBytes, MessageContentFill},
    // altar_road_tile (0x4ea450): x and y, dwords of its callers' frames, only written (0x4ea47c, 0x4ea486).
    {"altar_road_tile", 1, 4, BufferBytesFill, true},
    {"altar_road_tile", 2, 4, BufferBytesFill, true},
    // market_supply (0x40ead0): the five numbers its callers leave empty, and their byte "the distances are there".
    {"market_supply", 2, 20, BufferBytesFill},
    {"market_supply", 3, 1, MarketFloodedFill},
};

} // namespace

const core::reimpl::offline::ThisObjects *const kObjects = kObjectRows;
const int kObjectCount = static_cast<int>(sizeof kObjectRows / sizeof kObjectRows[0]);
const core::reimpl::offline::BufferArg *const kBufferArgs = kBufferRows;
const int kBufferArgCount = static_cast<int>(sizeof kBufferRows / sizeof kBufferRows[0]);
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
    {"house_tax_month", CityTaxInDomain},
    {"storages_totals", CityStoragesInDomain},
    {"monument_goods", MonumentStateInDomain},
    {"morale_loss", CompanyLossStateInDomain},
    {"morale_add", CompanyStateInDomain},
    {"monster_release", ReleaseStateInDomain},
    {"formation_update", FormationUpdateStateInDomain},
};

} // namespace

const core::reimpl::offline::EndsDomain *const kEndsDomain = kEndsDomainRows;
const int kEndsDomainCount = static_cast<int>(sizeof kEndsDomainRows / sizeof kEndsDomainRows[0]);

// Marks that neither the game nor these generators reach; each entry was approved on its own.
// route_flood_b (0x588920): the queue's tail wrapping (more tiles queued than the 0xcb10 the table holds) at the north
// and at the east neighbour. In the game none of the three floods was seen to wrap (their wrap marks stayed at 0 in
// every call the game made; the map's edge tiles appear never to be passable, so the queue does not fill). Here the
// wrap needs more tiles open than the table has, and flood B's passable words end where the distances begin: each
// dword before the distances set to 0 (a tile before the table opened) closes two of flood B's own tiles, so it never
// has a tile to spare for the north or east wrap (its south and west wraps, and all four of floods A and C, are
// reached; the four neighbours run the same code).
const core::reimpl::offline::UnreachedMark kUnreachedMarks[] = {
    {"route_flood_b", 7},
    {"route_flood_b", 13},
    // orchard_flag (0x4a98c0): the jump past the table (0x4a98ff) and the table's default (0x4a9935). The farm test
    // before them (0x4a9680 through 0x4a9590, still the original) says yes only for six types, each with its own place
    // in the table, and the same type word is read with nothing written in between.
    {"orchard_flag", 13},
    {"orchard_flag", 14},
    // income_ratio_full (0x5194d0): the jump for a divisor of 0 (0x5194f8). The divisor is what 0x4e5ef0 returns,
    // and that function only ever returns 25.
    {"income_ratio_full", 0},
};
const int kUnreachedMarkCount = static_cast<int>(sizeof kUnreachedMarks / sizeof kUnreachedMarks[0]);

namespace {

// terrain_img_ctx (0x4a6920): the table, its count, the variant and the direction come only as the 32 call sites give
// them, 13 rows (pushed as direction, variant, count, table). The variant is -1, 0 (ebx cleared before the call), or a
// byte of the map. The same rows as the generator's (offline_pointer_inputs.cpp, kContextCalls).
constexpr core::reimpl::offline::PairedValue kMinusOneCell{-1, -1}, kZeroCell{0, 0}, kByteCell{0, 255};
constexpr core::reimpl::offline::PairedValue kTerrainContextRows[] = {
    {0x5e92b8, 0x5e92b8}, {0x2f, 0x2f}, kMinusOneCell, {0, 0}, // 0x418d99, 0x418e0d, 0x418ecc, 0x418f43, 0x419446
    {0x636d38, 0x636d38}, {0x1a, 0x1a}, kMinusOneCell, {0, 0}, // 0x49c105, 0x51f8a3
    {0x636d38, 0x636d38}, {0x1a, 0x1a}, kByteCell,     {1, 1}, // 0x49efcc, 0x52104c
    {0x636be0, 0x636be0}, {0x11, 0x11}, kMinusOneCell, {0, 0}, // 0x49e652
    {0x636be0, 0x636be0}, {0x11, 0x11}, kByteCell,     {0, 0}, // 0x5205ce
    {0x635740, 0x635740}, {0x18, 0x18}, kZeroCell,     {1, 1}, // 0x49e9d7, 0x520bd2
    {0x634c00, 0x634c00}, {0x30, 0x30}, kByteCell,     {0, 0}, // 0x49ec24, 0x520cdb, 0x521187
    {0x6375b0, 0x6375b0}, {0x20, 0x20}, kByteCell,     {0, 0}, // 0x49f323, 0x520985
    {0x637830, 0x637830}, {0x30, 0x30}, kByteCell,     {0, 0}, // 0x49f37f, 0x49f41f, 0x49f471, 0x5209e3, 0x520a83, 0x520ad6
    {0x636820, 0x636820}, {0x30, 0x30}, kMinusOneCell, {0, 0}, // 0x49fa9d, 0x49fc7a, 0x49fdf2
    {0x6371f0, 0x6371f0}, {0x30, 0x30}, kMinusOneCell, {0, 0}, // 0x4a02c2, 0x4a025a
    {0x637098, 0x637098}, {0x11, 0x11}, kMinusOneCell, {0, 0}, // 0x4a028e, 0x4a03a6
    {0x634fc0, 0x634fc0}, {0x30, 0x30}, kByteCell,     {0, 0}, // 0x520872
};
// enemy_flood (0x502ee0): the target and the limit come only as the three call sites give them.
constexpr core::reimpl::offline::PairedValue kEnemyFloodRows[] = {
    {-2, -2}, {-2, -2}, {100000, 100000},   // 0x5001c7
    {-1, -1}, {-1, -1}, {600, 600},         // 0x502913
    {0, 225}, {0, 225}, {100000, 100000},   // 0x58bbfe, from 0x4d8430 and 0x4e28f9: taken to be a tile of the map (not checked there)
};
// market_supply (0x40ead0): the goods of one mode only. 0x40a701 takes both from a row of 0x5e8578 (its last row is also
// 0x5e86b0's): the low byte of the mode is the row's +0x18, its upper bytes are the slot's (0x40a6ea .. 0x40a6ff), which
// are 0; 0x495cb3 and 0x56f524 push 2 and 0xf.
constexpr core::reimpl::offline::PairedValue kMarketSupplyRows[] = {
    {0, 0}, {0, 0},     // 0x40a701
    {1, 1}, {8, 0xb},   // 0x40a701: 0xa, 9, 8, 0xb
    {2, 2}, {0xf, 0xf}, // 0x40a701, 0x495cb3, 0x56f524
};
const core::reimpl::offline::PairedArgs kPairedArgRows[] = {
    {"market_supply", {1, 4}, 2, kMarketSupplyRows,
     static_cast<int>(sizeof kMarketSupplyRows / sizeof kMarketSupplyRows[0] / 2)},
    {"terrain_img_ctx", {0, 1, 2, 3}, 4, kTerrainContextRows,
     static_cast<int>(sizeof kTerrainContextRows / sizeof kTerrainContextRows[0] / 4)},
    {"enemy_flood", {2, 3, 5}, 3, kEnemyFloodRows,
     static_cast<int>(sizeof kEnemyFloodRows / sizeof kEnemyFloodRows[0] / 3)},
};

// The event searches (0x46d3e0, 0x46d520, 0x46d480) are called in loops: first with 0, then with the event the previous call
// returned; the first argument is never anything else. The events: 150 of 0x7c from 0x9173f4.
const core::reimpl::offline::ArgEntries kArgEntryRows[] = {
    {"event_next_kind4", 0, 0x9173f4, 0x7c, 150, true},
    {"invasion_next", 0, 0x9173f4, 0x7c, 150, true},
    {"event_next_req", 0, 0x9173f4, 0x7c, 150, true}, // 0x46d480: the same, at its 16 call sites
    // The two estimates' only argument: 0, or the one table the income is broken down in.
    {"trade_income", 0, 0xf9fa58, 0x2d0, 1, true},
    {"city_income", 0, 0xf9fa58, 0x2d0, 1, true},
};

// bld_slot_tile (0x56f940): the index (argument 6) reads the function's own 36-byte copy unchecked; outside 0 .. 3 it
// reads the original's stack (its return address, or below its frame), which ours cannot read the same. The two call
// sites give only 0 .. 3.
const core::reimpl::offline::CallSite kSlotTileIndexSites[] = {
    {0x44e150, "the first push (0x44e138) is edi, cleared at 0x44e10c and unchanged until the call: 0"},
    {0x56f72b, "0x56f702 .. 0x56f715 push ebp mod 4 (signed); ebp is written only by xor ebp, ebp (0x56f46d) and "
               "inc ebp (0x56f8be, while below the count, 0x56f8bf .. 0x56f8c1): never negative, so 0 .. 3"},
};
// res_find_in (0x4a86e0): its one call gives the corner the rectangle begins at (arguments 4 and 5) as 0, 0. Only the
// end values of the game's reports are kept there (the last field): the generator's rectangles that begin elsewhere
// are compared as before.
const core::reimpl::offline::CallSite kFindInCornerSites[] = {
    {0x4a85e4, "push 0 at 0x4a85da (argument 4) and at 0x4a85d8 (argument 5); only the four before them are pushed after"},
};
// footprint_terrain (0x4aa4f0), footprint_fertile (0x4aa5a0): the table of a square's tiles (0x5f1560) has 6 rows of 6;
// a wider or higher square reads past them. Every call gives 3 and 3.
const core::reimpl::offline::CallSite kFootprintTerrainSites[] = {
    {0x4aa5b9, "0x4aa5a0 hands its own width and height on (0x4aa5a4, 0x4aa5a0; pushed at 0x4aa5b6, 0x4aa5b1); its one "
               "call (0x4aa5f7) pushes 3 and 3 (0x4aa5d6, 0x4aa5d4)"},
    {0x4aa629, "push 3 at 0x4aa608 (width) and at 0x4aa606 (height)"},
};
const core::reimpl::offline::CallSite kFootprintFertileSites[] = {
    {0x4aa5f7, "push 3 at 0x4aa5d6 (width) and at 0x4aa5d4 (height)"},
};
const core::reimpl::offline::ArgRange kArgRangeRows[] = {
    {"bld_slot_tile", 6, 0, 3, kSlotTileIndexSites,
     static_cast<int>(sizeof kSlotTileIndexSites / sizeof kSlotTileIndexSites[0])},
    {"res_find_in", 4, 0, 0, kFindInCornerSites,
     static_cast<int>(sizeof kFindInCornerSites / sizeof kFindInCornerSites[0]), true},
    {"res_find_in", 5, 0, 0, kFindInCornerSites,
     static_cast<int>(sizeof kFindInCornerSites / sizeof kFindInCornerSites[0]), true},
    {"footprint_terrain", 2, 0, 6, kFootprintTerrainSites, 2},
    {"footprint_terrain", 3, 0, 6, kFootprintTerrainSites, 2},
    {"footprint_fertile", 2, 0, 6, kFootprintFertileSites, 1},
    {"footprint_fertile", 3, 0, 6, kFootprintFertileSites, 1},
};

} // namespace

const core::reimpl::offline::PairedArgs *const kPairedArgs = kPairedArgRows;
const int kPairedArgCount = static_cast<int>(sizeof kPairedArgRows / sizeof kPairedArgRows[0]);
const core::reimpl::offline::ArgEntries *const kArgEntries = kArgEntryRows;
const int kArgEntryCount = static_cast<int>(sizeof kArgEntryRows / sizeof kArgEntryRows[0]);
const core::reimpl::offline::ArgRange *const kArgRanges = kArgRangeRows;
const int kArgRangeCount = static_cast<int>(sizeof kArgRangeRows / sizeof kArgRangeRows[0]);

} // namespace zeus::reimpl::offline
