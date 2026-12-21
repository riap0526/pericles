// Zeus's objects outside the exe's .data that functions reach through pointers kept in .data, as rows (pointers,
// counts, element sizes; core/diag/trace.h HeapRow): the trace keeps their bytes with every snapshot, and the offline
// comparison's heap objects (reimpl/offline_heap_objects.cpp) are made of the same rows, so the two cannot drift
// apart. Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
#pragma once

#include "core/diag/trace.h"

namespace zeus::heap {

// The loaded image packs: one slot of 0xcc44 bytes per pack (an sg3 file) from 0x12afbe8; +0 points to the items
// (0x48 bytes each), +4 to the groups (8 bytes each: +4 the group's first image, as an index into the pack's items);
// +0xcc34 the item count, +0xcc38 the group count (the loader 0x5ac7c0 fills them). An image id is the pack's slot
// shifted left by 14 and the item's index, so a pack has at most 0x4000 items; a group id is the slot shifted left by
// 9 and the group's number from 1, so at most 0x1ff groups.
constexpr unsigned long kPacks = 0x12afbe8, kPackStride = 0xcc44;
constexpr long kPackSlots = 67; // up to the end of the image's data
constexpr unsigned long kPackItems = 0xcc34, kPackGroups = 0xcc38;

// The objects on the map's tiles: a pointer per tile of the 228 x 228 grid at 0x666930, 0 on most; each object 0x1c
// bytes (operator new in 0x417570), the byte at +0x18 the one the readers take.
constexpr unsigned long kTileObjects = 0x666930;
constexpr long kTiles = 228 * 228;

// The monuments' layouts (0x53e2e0 reads them from the Model files): a pointer per building type at 0xfe5100 + 0x270,
// the count of parts at 0xfe5100 + 0x958, each part 0x48 bytes (+8 its model). The types 0x54 .. 0x75 have one.
constexpr unsigned long kLayouts = 0xfe5100 + 0x270, kLayoutCounts = 0xfe5100 + 0x958;
constexpr long kLayoutTypes = 0x80;

// The sound manager's channels (the manager at 0xf9bea0): +0xe0 points to 12-byte entries (+0 a sound's id, +4 its
// sample, 0 when free), +0x3c their count.
constexpr unsigned long kChannels = 0xf9bea0 + 0xe0, kChannelCount = 0xf9bea0 + 0x3c;

// (The items before the groups: the offline tool's fill of a group reads its pack's item count.)
inline constexpr core::diag::trace::HeapRow kRows[] = {
    {"image_packs", kPacks, kPackStride, kPackSlots, kPacks + kPackItems, kPackStride, 0x48, 0x4000},
    {"image_packs", kPacks + 4, kPackStride, kPackSlots, kPacks + kPackGroups, kPackStride, 8, 0x1ff},
    {"tile_objects", kTileObjects, 4, kTiles, 0, 0, 0x1c, 1},
    {"monument_layouts", kLayouts, 4, kLayoutTypes, kLayoutCounts, 4, 0x48, 0x400},
    {"sound_channels", kChannels, 0, 1, kChannelCount, 0, 12, 0x100},
};
constexpr int kRowCount = static_cast<int>(sizeof kRows / sizeof kRows[0]);

} // namespace zeus::heap
