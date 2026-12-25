// Three lookups of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that
// write their results into their callers' variables, written from its disassembly.
//
// The variables are on the callers' own stacks, which core/reimpl has no memory to declare. Writes are made in the
// order and with the width the original makes them; eax is returned whole, as the original leaves it (in some paths
// a pointer the original loaded); ecx, edx and the flags are not reproduced (no caller reads them).
#include "games/zeus/reimpl/table_lookups.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
// Every write here goes through a pointer the caller hands in: already the present address, so it is not mapped
// (core/hook/site.h AtFixed).
void SetByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}

constexpr u32 kSlotRecords = 0x63b3d0, kSlotRecordSize = 24;
constexpr u32 kSlotTiles = 0x642888, kSlotTileSize = 36, kSlotCells = 0x642388;
constexpr u32 kViewOrigin = 0xda2f80;
constexpr u32 kBuildingType = 0x12, kBuildingCell = 0x0c;

} // namespace

// 0x48ca00. Marks (the first of each pair is the jump taken): 0, 1 mode is 0 (0x48ca08); 2, 3 mode is 1 (0x48ca0f);
// 4, 5 the first percentage is 100 or less (0x48ca29); 6, 7 the second is 100 or less (0x48ca2e); 8, 9 the first is
// 50 or more (0x48ca3f); 10, 11 the second is 100 or less (0x48ca44); 12, 13 the first is 100 or more (0x48ca56); 14,
// 15 the second is 100 or less (0x48ca5f); 16, 17 the second is 100 or more (0x48ca6d: it uses the flags of the
// compare at 0x48ca5c, which the moves between do not change); 18, 19 the first is 50 or more (0x48ca8b); 20, 21 the
// first is 100 or more (0x48caa3). All compares are signed. flag_a, flag_b are bytes, level a dword. eax is what the
// original loaded last: level (the address) on every path but one; in mode 1 with the first percentage under 50 it
// is that percentage, and from 50 up to 99 it is flag_a (the address).
int __cdecl TradeFlagsPct(int pct_a, int pct_b, int mode, void *flag_a, void *flag_b, void *level)
{
    const u32 a = Address(flag_a), b = Address(flag_b), l = Address(level);
    if (mode == 0) { // 0x48ca08
        Branch(0);
        SetByte(a, 0);  // 0x48cacb
        SetByte(b, 0);  // 0x48cada
        SetDword(l, 0); // 0x48cadd
        return static_cast<s32>(l);
    }
    Branch(1);
    if (mode == 1) { // 0x48ca0f
        Branch(2);
        SetByte(b, 1); // 0x48ca81
        if (pct_a >= 0x32) { // 0x48ca8b
            Branch(18);
        }
        else {
            Branch(19);
            SetByte(a, 1);  // 0x48ca96
            SetDword(l, 2); // 0x48ca99
            return pct_a;
        }
        if (pct_a >= 0x64) { // 0x48caa3
            Branch(20);
        }
        else {
            Branch(21);
            SetByte(a, 0);  // 0x48caae
            SetDword(l, 1); // 0x48cab1
            return static_cast<s32>(a);
        }
        SetByte(a, 0);  // 0x48cac1
        SetDword(l, 0); // 0x48cac4
        return static_cast<s32>(l);
    }
    Branch(3);
    if (pct_a <= 0x64) { // 0x48ca29
        Branch(4);
    }
    else {
        Branch(5);
        if (pct_b <= 0x64) { // 0x48ca2e
            Branch(6);
        }
        else {
            Branch(7);
            SetDword(l, 0); // 0x48ca30
            SetByte(b, 0);  // 0x48ca36
            SetByte(a, 0);  // 0x48ca39
        }
    }
    if (pct_a >= 0x32) { // 0x48ca3f
        Branch(8);
    }
    else {
        Branch(9);
        if (pct_b <= 0x64) { // 0x48ca44
            Branch(10);
        }
        else {
            Branch(11);
            SetDword(l, 2); // 0x48ca46
            SetByte(b, 1);  // 0x48ca4c
            SetByte(a, 1);  // 0x48ca4f
        }
    }
    if (pct_a >= 0x64) { // 0x48ca56
        Branch(12);
        return static_cast<s32>(l);
    }
    Branch(13);
    if (pct_b <= 0x64) { // 0x48ca5f
        Branch(14);
    }
    else {
        Branch(15);
        SetDword(l, 1); // 0x48ca61
        SetByte(b, 1);  // 0x48ca67
        SetByte(a, 0);  // 0x48ca6a
    }
    if (pct_b >= 0x64) { // 0x48ca6d
        Branch(16);
        return static_cast<s32>(l);
    }
    Branch(17);
    SetDword(l, 2); // 0x48ca6f
    SetByte(b, 0);  // 0x48ca75
    SetByte(a, 1);  // 0x48ca78
    return static_cast<s32>(l);
}

// 0x4faa40. No branches. The record is slot (5 * the object's +8 + index) of the table, copied dword by dword to dest
// in order. eax is dest.
int __thiscall SlotRecordCopy(void *self, void *dest, int index)
{
    const u32 slot = 5 * FixedDword(Address(self) + 8) + static_cast<u32>(index); // 0x4faa40 .. 0x4faa53
    const u32 from = kSlotRecords + slot * kSlotRecordSize;                  // 0x4faa53 .. 0x4faa56
    const u32 to = Address(dest);                                            // 0x4faa5d
    for (u32 i = 0; i < kSlotRecordSize; i += 4) {                           // 0x4faa63: six dwords, count fixed
        SetDword(to + i, FixedDword(from + i));
    }
    return static_cast<s32>(to);
}

// 0x56f940. No branches. The kind of the building is read twice (the second after the writes); the index is not
// checked (the original reads its own frame with it). eax is xy.
int __thiscall BldSlotTile(void *unused, void *xy, int unused1, int building, void *out_dword, void *out_byte,
                           int unused5, int index)
{
    (void)unused;
    (void)unused1;
    (void)unused5;
    const u32 rec = kBuildingTable + static_cast<u32>(building) * kBuildingTable.size;       // 0x56f94b .. 0x56f95d
    const u32 tile = kSlotTiles + static_cast<u32>(static_cast<s32>(static_cast<s16>(Word(rec + kBuildingType)))) *
                                      kSlotTileSize;                                         // 0x56f960 .. 0x56f96a
    u32 frame[9];
    for (u32 i = 0; i < 9; ++i) { // 0x56f976: nine dwords, count fixed
        frame[i] = Dword(tile + i * 4);
    }
    SetDword(Address(out_dword), frame[4]);                                                  // 0x56f980
    const u8 byte = reinterpret_cast<const u8 *>(frame)[0x14 + 4 * static_cast<u32>(index)]; // 0x56f987
    const u32 k = frame[static_cast<u32>(index)];                                            // 0x56f98b
    SetByte(Address(out_byte), byte);                                                        // 0x56f98f
    const s32 type = static_cast<s16>(Word(rec + kBuildingType));                            // 0x56f996
    const u32 cell = FixedDword(kSlotCells + 4 * (k + static_cast<u32>(type) * 8));               // 0x56f9a0
    const s32 pos = static_cast<s32>(cell + Dword(rec + kBuildingCell) - Dword(kViewOrigin)); // 0x56f9a7 .. 0x56f9b4
    const u32 at = Address(xy);
    SetDword(at, static_cast<u32>(pos % 0xe4));     // 0x56f9d4
    SetDword(at + 4, static_cast<u32>(pos / 0xe4)); // 0x56f9d6
    return static_cast<s32>(at);
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::StatefulBuffers;
using core::reimpl::Replaced;
using core::reimpl::Thiscall;

const Replaced kTradeFlagsPct{"trade_flags_pct", 0x48ca00, {0x8b, 0x44, 0x24, 0x0c, 0x57, 0x83, 0xe8, 0x00},
                              Cdecl(6), StatefulBuffers(&TradeFlagsPct), Branches(22)};
const Replaced kSlotRecordCopy{"slot_record_copy", 0x4faa40, {0x8b, 0x41, 0x08, 0x8b, 0x4c, 0x24, 0x08, 0x56},
                               Thiscall(2), StatefulBuffers(&SlotRecordCopy), Branches(0)};
const Replaced kBldSlotTile{"bld_slot_tile", 0x56f940, {0x8b, 0x4c, 0x24, 0x0c, 0x83, 0xec, 0x24, 0x8b},
                            Thiscall(7), StatefulBuffers(&BldSlotTile), Branches(0)};

} // namespace zeus::reimpl
