// Zeus's objects outside the image for the offline comparison (offline_heap_objects.h). The game allocates them while
// it runs, so neither the exe's own data nor a snapshot holds them; the tool makes them here, with contents of its own
// (made up, the same for a seed), and points the image's pointers at them. Zeus.exe 2.1.4.0, SHA-256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Every field a function reads gets values that differ from one element to the next and from the neighbouring field,
// with 0, 1, -1 and large values among them: a reader that takes the wrong offset or the wrong stride then reads
// another value, and the comparison shows it.
#include "games/zeus/reimpl/offline_heap_objects.h"

#include <cstdint>
#include <cstring>

namespace zeus::reimpl::offline {

namespace {

using core::reimpl::offline::HeapObjects;
using core::reimpl::offline::HeapUse;

// The loaded image packs: one slot of 0xcc44 bytes per pack (an sg3 file) from 0x12afbe8; +0 points to the items
// (0x48 bytes each), +4 to the groups (8 bytes each: +4 the group's first image, as an index into the pack's items);
// +0xcc34 the item count, +0xcc38 the group count (the loader 0x5ac7c0 fills them). An image id is the pack's slot
// shifted left by 14 and the item's index, so a pack has at most 0x4000 items; a group id is the slot shifted left by
// 9 and the group's number from 1, so at most 0x1ff groups.
constexpr DWORD kPacks = 0x12afbe8, kPackStride = 0xcc44;
constexpr int kPackSlots = 67; // up to the end of the image's data
constexpr DWORD kPackItems = 0xcc34, kPackGroups = 0xcc38;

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

// The objects on the map's tiles: a pointer per tile of the 228 x 228 grid at 0x666930, 0 on most; each object 0x1c
// bytes (operator new in 0x417570), the byte at +0x18 the one the readers take.
constexpr DWORD kTileObjects = 0x666930;
constexpr int kTiles = 228 * 228;
DWORD TileLayout(std::mt19937 &rng, int)
{
    return rng() % 8 == 0 ? 1 : 0;
}
void TileFill(std::mt19937 &rng, int tile, unsigned char *at, DWORD, DWORD each)
{
    FillVaried(rng, at, each);
    at[0x18] = static_cast<unsigned char>(rng() % 4 == 0 ? Varied(rng) : static_cast<std::uint32_t>(tile) * 7u + rng() % 5);
}

// The monuments' layouts (0x53e2e0 reads them from the Model files): a pointer per building type at 0xfe5100 + 0x270,
// the count of parts at 0xfe5100 + 0x958, each part 0x48 bytes (+8 its model). The types 0x54 .. 0x75 have one.
constexpr DWORD kLayouts = 0xfe5100 + 0x270, kLayoutCounts = 0xfe5100 + 0x958;
constexpr int kLayoutTypes = 0x80;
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

// The sound manager's channels (the manager at 0xf9bea0): +0xe0 points to 12-byte entries (+0 a sound's id, +4 its
// sample, 0 when free), +0x3c their count.
constexpr DWORD kChannels = 0xf9bea0 + 0xe0, kChannelCount = 0xf9bea0 + 0x3c;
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

} // namespace

// (The items before the groups: a group's fill reads its pack's item count.)
const HeapObjects kHeapObjects[] = {
    {"image_packs", kPacks, kPackStride, kPackSlots, kPacks + kPackItems, kPackStride, 0x48, 0x4000, false,
     &PackItemsLayout, &PackItemsFill},
    {"image_packs", kPacks + 4, kPackStride, kPackSlots, kPacks + kPackGroups, kPackStride, 8, 0x1ff, false,
     &PackGroupsLayout, &PackGroupsFill},
    {"tile_objects", kTileObjects, 4, kTiles, 0, 0, 0x1c, 1, true, &TileLayout, &TileFill},
    {"monument_layouts", kLayouts, 4, kLayoutTypes, kLayoutCounts, 4, 0x48, 0x400, false, &LayoutLayout,
     &LayoutFill},
    {"sound_channels", kChannels, 0, 1, kChannelCount, 0, 12, 0x100, false, &ChannelLayout, &ChannelFill},
};
const int kHeapObjectCount = static_cast<int>(sizeof kHeapObjects / sizeof kHeapObjects[0]);
// No registration is given heap objects yet.
const HeapUse *const kHeapUses = nullptr;
const int kHeapUseCount = 0;

} // namespace zeus::reimpl::offline
