// Zeus's objects outside the image for the offline comparison (offline_heap_objects.h). The game allocates them while
// it runs, so neither the exe's own data nor a snapshot holds them; the tool makes them here, with contents of its own
// (made up, the same for a seed), and points the image's pointers at them. The rows (where the pointers and
// counts are) are heap_rows.h's, which the trace also keeps with every snapshot. Zeus.exe 2.1.4.0, SHA-256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Every field a function reads gets values that differ from one element to the next and from the neighbouring field,
// with 0, 1, -1 and large values among them: a reader that takes the wrong offset or the wrong stride then reads
// another value, and the comparison shows it.
#include "games/zeus/reimpl/offline_heap_objects.h"

#include "games/zeus/heap_rows.h"

#include <cstdint>
#include <cstring>

namespace zeus::reimpl::offline {

namespace {

using core::reimpl::offline::HeapObjects;
using core::reimpl::offline::HeapUse;
using namespace zeus::heap;

// The slots loaded in every city looked at and in some of them, and the counts of those that are the same in every
// one (the rest are made up, inside the limits).
bool PackLoaded(int slot)
{
    switch (slot) {
    case 22: case 27: case 28: case 29: case 30: case 35: case 38: case 44: case 50: case 51: case 52: case 53:
    case 63: case 65: case 66:
        return true;
    default: return slot >= 0 && slot <= 17;
    }
}
struct PackCount {
    int slot;
    DWORD groups, items;
};
constexpr PackCount kPackCounts[] = {{0, 17, 2612}, {1, 240, 1617}, {4, 153, 1266}, {5, 221, 1496},
                                     {51, 245, 12432}, {52, 112, 1002}, {53, 140, 8538}};
const PackCount *KnownPack(int slot)
{
    for (const PackCount &p : kPackCounts) {
        if (p.slot == slot) {
            return &p;
        }
    }
    return nullptr;
}

// A value for a field of an element: mostly one of the whole range, often one near 0 (0, 1, -1 and small ones), and
// now and then one of the ends.
std::uint32_t Varied(std::mt19937 &rng)
{
    const std::uint32_t r = rng();
    switch (r % 8) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0xffffffffu;
    case 3: return (r >> 8) % 64;
    case 4: return 0x7fffffffu - (r >> 28);
    case 5: return 0x80000000u + (r >> 28);
    default: return rng();
    }
}
void FillVaried(std::mt19937 &rng, unsigned char *at, DWORD bytes)
{
    for (DWORD k = 0; k + 4 <= bytes; k += 4) {
        const std::uint32_t v = Varied(rng);
        std::memcpy(at + k, &v, 4);
    }
}
void PutWord(unsigned char *at, std::uint16_t v)
{
    std::memcpy(at, &v, 2);
}
void PutDword(unsigned char *at, std::uint32_t v)
{
    std::memcpy(at, &v, 4);
}

DWORD PackItemsLayout(std::mt19937 &rng, int slot)
{
    if (!PackLoaded(slot)) {
        return 0;
    }
    const PackCount *k = KnownPack(slot);
    return k ? k->items : 1 + rng() % 2000;
}
DWORD PackGroupsLayout(std::mt19937 &rng, int slot)
{
    if (!PackLoaded(slot)) {
        return 0;
    }
    const PackCount *k = KnownPack(slot);
    return k ? k->groups : slot >= 27 && slot <= 30 ? 5 : 1 + rng() % 250;
}
// Items: every field varied; the two words the readers take (+0x1e and +0x20, frame counts and offsets) small numbers
// mostly, differing from each other in every item.
void PackItemsFill(std::mt19937 &rng, int, unsigned char *at, DWORD count, DWORD each)
{
    FillVaried(rng, at, count * each);
    for (DWORD i = 0; i < count; ++i) {
        unsigned char *e = at + i * each;
        const std::uint32_t r = rng();
        const std::uint16_t a = static_cast<std::uint16_t>(r % 5 == 0 ? Varied(rng) : r % 40);
        std::uint16_t b = static_cast<std::uint16_t>((r >> 8) % 5 == 0 ? Varied(rng) : (r >> 12) % 40);
        if (b == a) {
            b = static_cast<std::uint16_t>(a + 1 + (r >> 20) % 7);
        }
        PutWord(e + 0x1e, a);
        PutWord(e + 0x20, b);
    }
}
// Groups: +4 an index into the same pack's items (read from its count, already in place), now and then one past the
// end or a varied value; +0 varied.
void PackGroupsFill(std::mt19937 &rng, int slot, unsigned char *at, DWORD count, DWORD each)
{
    FillVaried(rng, at, count * each);
    DWORD items = 0;
    std::memcpy(&items, reinterpret_cast<const void *>(static_cast<std::uintptr_t>(kPacks + kPackStride * slot +
                                                                                    kPackItems)),
                4);
    for (DWORD i = 0; i < count; ++i) {
        const std::uint32_t r = rng();
        const std::uint32_t first = r % 16 == 0 ? Varied(rng) : r % 16 == 1 ? items : items ? (r >> 4) % items : 0;
        PutDword(at + i * each + 4, first);
    }
}

// Tile objects (heap_rows.h): about one tile in 8 has one.
DWORD TileLayout(std::mt19937 &rng, int)
{
    return rng() % 8 == 0 ? 1 : 0;
}
void TileFill(std::mt19937 &rng, int tile, unsigned char *at, DWORD, DWORD each)
{
    FillVaried(rng, at, each);
    at[0x18] = static_cast<unsigned char>(rng() % 4 == 0 ? Varied(rng) : static_cast<std::uint32_t>(tile) * 7u + rng() % 5);
}

// Monument layouts (heap_rows.h).
DWORD LayoutLayout(std::mt19937 &rng, int type)
{
    return type >= 0x54 && type <= 0x75 && type != 0x63 && type != 0x73 && type != 0x74 ? 9 + rng() % 189 : 0;
}
void LayoutFill(std::mt19937 &rng, int, unsigned char *at, DWORD count, DWORD each)
{
    FillVaried(rng, at, count * each);
    for (DWORD i = 0; i < count; ++i) {
        const std::uint32_t r = rng();
        PutDword(at + i * each + 8, r % 4 == 0 ? Varied(rng) : i * 3 + r % 3);
    }
}

// Sound channels (heap_rows.h).
DWORD ChannelLayout(std::mt19937 &, int)
{
    return 16;
}
void ChannelFill(std::mt19937 &rng, int, unsigned char *at, DWORD count, DWORD each)
{
    FillVaried(rng, at, count * each);
    for (DWORD i = 0; i < count; ++i) {
        const std::uint32_t r = rng();
        PutDword(at + i * each, r % 4 == 0 ? Varied(rng) : r % 32);
        PutDword(at + i * each + 4, r % 3 == 0 ? 0 : Varied(rng));
    }
}

// The rows of heap_rows.h (the same the trace keeps with every snapshot), each with its layout and fill.
constexpr HeapObjects Row(int i, core::reimpl::offline::HeapLayout layout, core::reimpl::offline::HeapFill fill)
{
    const core::diag::trace::HeapRow &r = kRows[i];
    return {r.kind, r.cell, r.cellStride, static_cast<int>(r.cells), r.countAt, r.countStride, r.each, r.maxCount,
            i == 2, layout, fill};
}

} // namespace

static_assert(kRowCount == 5, "a layout and a fill for every row");
const HeapObjects kHeapObjects[] = {
    Row(0, &PackItemsLayout, &PackItemsFill), Row(1, &PackGroupsLayout, &PackGroupsFill),
    Row(2, &TileLayout, &TileFill), Row(3, &LayoutLayout, &LayoutFill), Row(4, &ChannelLayout, &ChannelFill),
};
const int kHeapObjectCount = static_cast<int>(sizeof kHeapObjects / sizeof kHeapObjects[0]);
namespace {

// The five methods of a building's model object read the layout of the building's type through 0x53c2c0 (the cell
// at 0xfe5100 + 0x270 + type * 4).
const HeapUse kHeapUseRows[] = {
    {"model_stage", "monument_layouts"},    {"model_top_part", "monument_layouts"},
    {"model_workers", "monument_layouts"},  {"model_layer_a", "monument_layouts"},
    {"model_layer_b", "monument_layouts"},
    // The altar among a sanctuary's parts: 0x546550 takes each part's model from the layout (0x53c200).
    {"altar_part", "monument_layouts"},     {"altar_reserve", "monument_layouts"},
    {"altar_wait", "monument_layouts"},     {"altar_release", "monument_layouts"},
    // The ways over a monument: 0x546530 and 0x5463b0 ask the model of the part.
    {"enemy_grid", "monument_layouts"},     {"enemy_grid_all", "monument_layouts"},
    {"enemy_grid_jump", "monument_layouts"},
    // Who can walk on a tile: the group table of image pack 5, the tile's small object, the monument part's model.
    {"route_mask", "image_packs"},      {"route_mask", "tile_objects"},
    {"route_mask", "monument_layouts"}, {"route_mask_all", "image_packs"},
    {"route_mask_all", "tile_objects"}, {"route_mask_all", "monument_layouts"},
    // The small objects on the map's tiles, read by 0x4aa4f0 for fertile ground.
    {"industry_day", "tile_objects"},      {"farm_fertile", "tile_objects"},
    {"footprint_terrain", "tile_objects"}, {"footprint_fertile", "tile_objects"},
    {"building_fertile", "tile_objects"},
    {"monuments_tick", "monument_layouts"}, {"monument_5_6d", "monument_layouts"},
    {"sanct_entrance", "monument_layouts"}, {"altar_road_tile", "monument_layouts"},
    {"soldiers_count", "monument_layouts"},
    // 0x4a3d40 looks for a road beside the palace's parts.
    {"company_create", "monument_layouts"},
    // A sanctuary's entrance and altar among its parts.
    {"priest_spawn", "monument_layouts"},   {"priest_collect", "monument_layouts"},
    // The ways of an enemy army over a monument's parts (0x502370).
    {"formation_update", "monument_layouts"},
    // What the figure deleted was: a priest's altar among its sanctuary's parts.
    {"company_remove", "monument_layouts"},
};

} // namespace

const HeapUse *const kHeapUses = kHeapUseRows;
const int kHeapUseCount = static_cast<int>(sizeof kHeapUseRows / sizeof kHeapUseRows[0]);

} // namespace zeus::reimpl::offline
