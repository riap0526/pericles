// The terrain picture chooser of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The table is one of eleven context tables of the game's data, each given with a constant count by every call site
// (0x11 and more); the only field of it written is a record's +0xe. Writes are made in the order and with the width
// the original makes them; eax is returned whole, as the original leaves it; ecx, edx and the flags are not
// reproduced (no caller reads them).
#include "games/zeus/reimpl/terrain_context.h"

#include "core/hook/site.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

// Through the caller's table, and the game's tables that stay: not mapped (core/hook/site.h AtFixed).
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u32 Dword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}

// A signed remainder in 32 bits, as the original's: a divisor of 0 faults there and here too (no call site's
// table has a record with +0xd at 0 that the search can reach with a value of 0 or more). Through a volatile so that
// the division is done before the store that follows it.
s32 Remainder(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division (no folding of the faulting case)
    volatile s32 r = dividend % d;
    return r;
}

constexpr u32 kViewDirection = 0xda2f88;
constexpr u32 kNeighbours = 0xda2470; // 8 dwords
constexpr u32 kVariant = 0xda23f0, kAqueduct = 0xda23f4, kPicture = 0xda23f8;
constexpr u32 kRecord = 0x14;
constexpr u32 kPictures = 0x08, kExtra = 0x0c, kVariants = 0x0d, kCurrent = 0x0e, kMask = 0x10;

} // namespace

// 0x4a6920. The search's count is a constant of 0x11 or more at every call site, so the two "count 0 or below" jumps
// (0x4a6972, 0x4a69e8) are never taken (no marks; a count of 0 or below still returns 0 here). The mask's loop runs 8
// times, tested at its end (no marks for not entering it). Marks: 0, 1 a neighbour flag 0 (0x4a693f); 2, 3 more
// neighbours (0x4a6960); 4, 5 searching forwards (0x4a6968); backwards: 6, 7 the record matches (0x4a6987), 8, 9 more
// records (0x4a698f), 10, 11 the value below 0 (0x4a69c3); forwards: 12, 13 the record matches (0x4a69f9), 14, 15
// more records (0x4a6a01), 16, 17 the value below 0 (0x4a6a32); 18, 19 the counted variant below +0xd (0x4a6a5a).
int __cdecl TerrainImageContextGet(void *table, int count, int variant, int backwards)
{
    const u32 base = static_cast<u32>(reinterpret_cast<std::uintptr_t>(table));
    const s32 view = static_cast<s32>(Dword(kViewDirection)) / 2; // 0x4a6921 .. 0x4a692b
    u32 mask = 0;
    for (u32 i = 0;; ++i) {
        u32 shift;
        if (Dword(kNeighbours + i * 4) == 0) { // 0x4a693c
            Branch(0);
            shift = i + 8;
        }
        else {
            Branch(1);
            shift = i;
        }
        mask += 1u << shift; // 0x4a6952, 0x4a6957
        if (i < 7) {         // 0x4a695a
            Branch(2);
            continue;
        }
        Branch(3);
        break;
    }
    u32 record;
    s32 place;
    if (static_cast<u8>(backwards) != 0) { // 0x4a6962
        Branch(5);
        if (count <= 0) { // 0x4a6970
            return 0;
        }
        for (place = 0;;) {
            const u32 want = Dword(base + static_cast<u32>(count - 1 - place) * kRecord + kMask); // 0x4a697f
            if ((want & mask) == want) {                                                       // 0x4a6985
                Branch(6);
                break;
            }
            Branch(7);
            ++place; // 0x4a6989
            if (place < count) { // 0x4a698d
                Branch(8);
                continue;
            }
            Branch(9);
            return 0;
        }
        record = base + static_cast<u32>(count - place - 1) * kRecord; // 0x4a6999 .. 0x4a69a1
        SetDword(kPicture, Byte(record + static_cast<u32>(view) + kPictures)); // 0x4a69a8, 0x4a69b0
        SetDword(kAqueduct, Byte(record + kExtra));                           // 0x4a69b8, 0x4a69bd
        if (variant < 0) {                                                    // 0x4a69bb
            Branch(10);
        }
        else {
            Branch(11);
            const s32 r = Remainder(variant, Byte(record + kVariants)); // 0x4a69cc, 0x4a69d0
            SetDword(kVariant, static_cast<u32>(r));                    // 0x4a69d8
            return place + 1;
        }
    }
    else {
        Branch(4);
        if (count <= 0) { // 0x4a69e6
            return 0;
        }
        for (place = 0;;) {
            const u32 want = Dword(base + static_cast<u32>(place) * kRecord + kMask); // 0x4a69f1
            if ((want & mask) == want) {                                          // 0x4a69f5
                Branch(12);
                break;
            }
            Branch(13);
            ++place; // 0x4a69fb
            if (place < count) { // 0x4a69ff
                Branch(14);
                continue;
            }
            Branch(15);
            return 0;
        }
        record = base + static_cast<u32>(place) * kRecord; // 0x4a6a0f, 0x4a6a14
        SetDword(kPicture, Byte(record + static_cast<u32>(view) + kPictures)); // 0x4a6a17, 0x4a6a1f
        SetDword(kAqueduct, Byte(record + kExtra));                           // 0x4a6a27, 0x4a6a2c
        if (variant < 0) {                                                    // 0x4a6a2a
            Branch(16);
        }
        else {
            Branch(17);
            const s32 r = Remainder(variant, Byte(record + kVariants)); // 0x4a6a37, 0x4a6a3b
            SetDword(kVariant, static_cast<u32>(r));                    // 0x4a6a43
            return place + 1;
        }
    }
    const u8 next = static_cast<u8>(Byte(record + kCurrent) + 1); // 0x4a6a4b, 0x4a6a4e
    SetByte(record + kCurrent, next);                              // 0x4a6a50
    if (next < Byte(record + kVariants)) {                         // 0x4a6a53 .. 0x4a6a58
        Branch(18);
    }
    else {
        Branch(19);
        SetByte(record + kCurrent, 0); // 0x4a6a5c
    }
    SetDword(kVariant, Byte(record + kCurrent)); // 0x4a6a63, 0x4a6a66
    return place + 1;
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

// The three results, and +0xe of the records of the eleven context tables up to the largest count any call site
// gives with that table.
const Region kContextWrites[] = {
    {kVariant, 12},
    {0x5e92b8 + kCurrent, 1, kRecord, 0x2f},
    {0x636d38 + kCurrent, 1, kRecord, 0x1a},
    {0x636be0 + kCurrent, 1, kRecord, 0x11},
    {0x635740 + kCurrent, 1, kRecord, 0x18},
    {0x634c00 + kCurrent, 1, kRecord, 0x30},
    {0x6375b0 + kCurrent, 1, kRecord, 0x20},
    {0x637830 + kCurrent, 1, kRecord, 0x30},
    {0x636820 + kCurrent, 1, kRecord, 0x30},
    {0x6371f0 + kCurrent, 1, kRecord, 0x30},
    {0x637098 + kCurrent, 1, kRecord, 0x11},
    {0x634fc0 + kCurrent, 1, kRecord, 0x30},
};

} // namespace

const Replaced kTerrainImageContextGet{"terrain_img_ctx", 0x4a6920, {0x51, 0xa1, 0x88, 0x2f, 0xda, 0x00, 0x53, 0x99},
                                       Cdecl(4), Stateful(&TerrainImageContextGet, kContextWrites), Branches(20)};

} // namespace zeus::reimpl
