// The road regions of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57),
// written from its disassembly (0x491fe0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number (the two cleared tables are written a
// dword at a time from their start), and eax is returned as the original leaves it. The grids do not move and are
// indexed by the map's numbers, so they are read at their own place (core/hook/site.h AtFixed). ecx, edx and the flags
// are not reproduced.
#include "games/zeus/reimpl/map/road_regions.h"

#include "core/hook/site.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/route_flood.h"
#include "games/zeus/reimpl/routing_path.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

using TwoFn = int(__cdecl *)(int a, int b);

constexpr u32 kTiles = kGridRow * kGridRow; // bytes of each label table
constexpr DWORD kLargest = 0xfeb0fc;        // ten entries of two dwords: the label, then the region's size (signed)
constexpr u32 kLargestCount = 10;
constexpr u32 kEntrySize = 8;

void ClearLabels(u32 table) // all of it set to 0
{
    for (u32 i = 0; i < kTiles; i += 4) {
        *AtFixed<volatile u32>(table + i) = 0;
    }
}

} // namespace

// 0x491fe0. The width is read again only after a region was labelled; the height, the tiles between two rows and
// 0xda2418 where the original reads them. Marks: 0, 1 more entries to clear (0x491ffc); 2, 3 no rows (0x49203a); 4, 5
// no columns (0x492050); 6, 7 not a road (0x492063); 8, 9 labelled already (0x49206d); 10, 11 larger than the entry
// (0x492092); 12, 13 more entries to compare (0x49209d); 14, 15 it goes into the last entry (0x4920a4); 16, 17 more
// entries to move down (0x4920c1); 18, 19 more columns (0x4920e6); 20, 21 more rows (0x49210a).
int __cdecl RoadRegionsRebuild()
{
    u32 label = 1; // ebp
    for (u32 entry = kLargest;;) {
        SetDword(entry, 0);     // 0x491fef
        SetDword(entry + 4, 0); // 0x491ff2
        entry += kEntrySize;
        if (entry < kLargest + kLargestCount * kEntrySize) { // 0x491ffc
            Branch(0);
            continue;
        }
        Branch(1);
        break;
    }
    SetDword(kRegionSubLabel, label); // 0x49200a
    ClearLabels(kRegionLabels);       // 0x492010
    ClearLabels(kRegionSubTable);     // 0x49201c
    const s32 height = S(Dword(kMapHeight)); // 0x49201e
    u32 tile = Dword(kMapFirstTile);         // 0x492024: eax
    SetDword(kRegionRun, 0);                 // 0x49202b
    SetDword(kWalkOffset, tile);             // 0x492031
    if (height <= 0) {                       // 0x49203a
        Branch(2);
        return S(tile);
    }
    Branch(3);
    s32 width = S(Dword(kMapWidth)); // 0x492040: ecx
    for (u32 row = 0;;) {
        if (width <= 0) { // 0x492050
            Branch(4);
        }
        else {
            Branch(5);
            for (s32 column = 0;;) {
                if ((*AtFixed<volatile u32>(kTerrainGrid + tile * 4) & 0x44u) != 0x40u) { // 0x492056 .. 0x492063
                    Branch(6);
                }
                else {
                    Branch(7);
                    if (*AtFixed<volatile u8>(kRegionLabels + tile) != 0) { // 0x492065 .. 0x49206d
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        SetDword(kRegionSize, 1);                              // 0x492071
                        Function<TwoFn>(kRegionLabel)(S(tile), S(label));      // 0x49207b
                        const u32 size = Dword(kRegionSize);                   // 0x492080
                        u32 place = 0;                                         // ecx
                        bool goesIn = false;
                        for (;;) {
                            if (S(size) > S(Dword(kLargest + place * kEntrySize + 4))) { // 0x492090, 0x492092
                                Branch(10);
                                goesIn = true;
                                break;
                            }
                            Branch(11);
                            ++place;
                            if (place < kLargestCount) { // 0x49209d
                                Branch(12);
                                continue;
                            }
                            Branch(13);
                            break;
                        }
                        if (goesIn) {
                            if (place >= kLargestCount - 1) { // 0x4920a4
                                Branch(14);
                            }
                            else {
                                Branch(15);
                                u32 left = kLargestCount - 1 - place;                            // edx
                                for (u32 to = kLargest + (kLargestCount - 1) * kEntrySize;;) {
                                    SetDword(to, Dword(to - 8));     // 0x4920b2, 0x4920b5
                                    SetDword(to + 4, Dword(to - 4)); // 0x4920b7, 0x4920ba
                                    to -= kEntrySize;
                                    if (--left != 0) { // 0x4920c1
                                        Branch(16);
                                        continue;
                                    }
                                    Branch(17);
                                    break;
                                }
                            }
                            SetDword(kLargest + place * kEntrySize, label);    // 0x4920c3
                            SetDword(kLargest + place * kEntrySize + 4, size); // 0x4920ca
                        }
                        tile = Dword(kWalkOffset);  // 0x4920d1
                        width = S(Dword(kMapWidth)); // 0x4920d6
                        ++label;
                    }
                }
                ++column;
                ++tile;
                SetDword(kWalkOffset, tile); // 0x4920e1
                if (column < width) {        // 0x4920e6
                    Branch(18);
                    continue;
                }
                Branch(19);
                break;
            }
        }
        const u32 skip = Dword(kMapRowSkip);      // 0x4920f0
        const s32 rows = S(Dword(kMapHeight));    // 0x4920f6
        ++row;
        tile += skip;
        SetDword(kWalkOffset, tile); // 0x492105
        if (S(row) < rows) {         // 0x49210a
            Branch(20);
            continue;
        }
        Branch(21);
        return S(tile);
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

// What the labelling (0x492120) declares: its numbers and queue, and the two byte tables with a row of 228 bytes
// before and after them. Then the walk's tile and the ten largest regions.
const Region kRebuildWrites[] = {
    {kRegionSize, kRegionQueue + kRegionQueueSize * 4 - kRegionSize},
    {kRegionSubTable - kGridRow, 2 * kTiles + 2 * kGridRow},
    {kWalkOffset, 4},
    {kLargest, kLargestCount *kEntrySize},
};
static_assert(kRegionLabels == kRegionSubTable + kTiles, "the two byte tables are one right after the other");
static_assert(kTiles == 0x32c4 * 4, "the original clears 0x32c4 dwords of each table");

const Callee kRebuildCallees[] = {Ours(kRegionLabel)};

} // namespace

const Replaced kRoadRegionsRebuild{"road_regions", 0x491fe0, {0x51, 0x55, 0x57, 0xbd, 0x01, 0x00, 0x00, 0x00}, Cdecl(0),
                                   Stateful(&RoadRegionsRebuild, kRebuildWrites), Calls(kRebuildCallees),
                                   Branches(22)};

} // namespace zeus::reimpl
