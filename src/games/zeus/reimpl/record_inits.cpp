// Three initializers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// for records their callers hand in, written from its disassembly.
//
// The records are mostly on the callers' own stacks; some callers hand in a record of a table of the game, which is
// the memory each declares. Writes are made in the order and with the width the original makes them; eax is returned
// whole, as the original leaves it; ecx, edx and the flags are not reproduced (no caller reads them).
#include "games/zeus/reimpl/record_inits.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// Every write here goes through a pointer the caller hands in: already the present address, so it is not mapped
// (core/hook/site.h AtFixed).
void SetByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *AtFixed<volatile u16>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}

// The current year (dword) and month (byte).
constexpr u32 kYear = 0x91ec04, kMonth = 0x91ec08;

// The queued records (block 134 of the save): 2,000 records of 16 bytes from 0x7796d4 (record 0; 0x42edf2 addresses
// it so). The game's setup of the table initializes each record through 0x42ee10.
constexpr u32 kQueuedRecords = 0x7796d4, kQueuedRecordSize = 0x10, kQueuedRecordCount = 2000;

} // namespace

// 0x42ee10. No branches. The original keeps the year in eax and sets al to 0xff for the 0xff bytes;
// +0xe and +0xf are not written.
int __thiscall QueuedRecordInit(void *record)
{
    const u32 at = static_cast<u32>(reinterpret_cast<std::uintptr_t>(record));
    const u32 year = Dword(kYear);   // 0x42ee10
    SetDword(at, year);              // 0x42ee15
    const u8 month = Byte(kMonth);   // 0x42ee17
    const u8 ff = 0xff;              // 0x42ee1d
    SetByte(at + 4, month);          // 0x42ee1f
    SetByte(at + 0xd, 1);            // 0x42ee22
    SetByte(at + 5, ff);             // 0x42ee26
    SetByte(at + 6, 0x91);           // 0x42ee29
    SetByte(at + 7, ff);             // 0x42ee2d
    SetWord(at + 8, 0xffff);         // 0x42ee30
    SetByte(at + 0xa, ff);           // 0x42ee36
    SetByte(at + 0xb, ff);           // 0x42ee39
    SetByte(at + 0xc, ff);           // 0x42ee3c
    return static_cast<s32>(year | 0xffu);
}

using core::reimpl::Branches;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::StatefulBuffers;
using core::reimpl::Thiscall;

namespace {

// The record is on the caller's stack (not declared: core/reimpl has no such memory) or one of the queued records.
const Region kQueuedRecordWrites[] = {{kQueuedRecords, kQueuedRecordCount * kQueuedRecordSize}};

} // namespace

const Replaced kQueuedRecordInit{"queued_rec_init", 0x42ee10, {0xa1, 0x04, 0xec, 0x91, 0x00, 0x89, 0x01, 0x8a},
                                 Thiscall(0), Stateful(&QueuedRecordInit, kQueuedRecordWrites), Branches(0)};

using core::reimpl::Branch;

namespace {

u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}

// The vtable a target object starts with, and the global its kind 1 form copies.
constexpr u32 kTargetVtable = 0x5d8384, kTargetGlobal = 0x665e44;
// The fields of a building this reads: +6 and +8 (words), +0xac (byte).
constexpr u32 kBuildingX = 0x06, kBuildingY = 0x08, kBuildingAc = 0xac;

// The event fields cleared: eight words from +0x3a to +0x4b of an event. The events of the game's event table (150
// events of 0x7c from 0x9173f4; the event at 0x91b7c4 is number 140 of them), and the two global arrays of 1,500 and
// 600 events built at start-up.
constexpr u32 kEventsBase = 0x9173f4, kEventSize = 0x7c, kEventCount = 150;
constexpr u32 kEventArrays = 0x6aa750, kEventArray1 = 0x9c00, kEventArray1Count = 1500, kEventArray2 = 0x37290,
              kEventArray2Count = 600;
constexpr u32 kEventCleared = 0x3a, kEventClearedSize = 0x12;

s32 SignedWord(u32 address)
{
    return static_cast<s32>(static_cast<std::int16_t>(Word(address)));
}

} // namespace

// 0x40bc20. Marks: 0, 1 the kind is 1 / not 1 (0x40bc39). The object is 0x18 bytes on the caller's stack, written
// from +0 to +0x15; kind 1 copies two values given and a global, any other kind reads the building given (its number
// is not checked). eax is the object.
int __thiscall GotoTargetCtor(void *self, int building, int kind, int x, int y)
{
    const u32 at = static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
    const u8 k = static_cast<u8>(kind);
    SetDword(at, kTargetVtable);                  // 0x40bc2d
    SetDword(at + 4, static_cast<u32>(building)); // 0x40bc33
    SetByte(at + 0x15, k);                        // 0x40bc36
    if (k == 1) {                                 // 0x40bc39
        Branch(0);
        SetDword(at + 0x10, Dword(kTargetGlobal)); // 0x40bc45
        SetDword(at + 8, static_cast<u32>(x));     // 0x40bc4c
        SetDword(at + 0xc, static_cast<u32>(y));   // 0x40bc4f
    }
    else {
        Branch(1);
        const u32 rec = kBuildingTable + static_cast<u32>(building) * kBuildingTable.size;
        SetDword(at + 0x10, Byte(rec + kBuildingAc));                      // 0x40bc70
        SetDword(at + 8, static_cast<u32>(SignedWord(rec + kBuildingX)));  // 0x40bc77
        SetDword(at + 0xc, static_cast<u32>(SignedWord(rec + kBuildingY))); // 0x40bc7e
    }
    return static_cast<s32>(at);
}

// 0x467630. No branches. Eight words of the event are cleared, +0x48 is left alone; eax is 0.
int __thiscall EventClearFields(void *event)
{
    const u32 at = static_cast<u32>(reinterpret_cast<std::uintptr_t>(event));
    SetWord(at + 0x3a, 0); // 0x467632
    SetWord(at + 0x3c, 0); // 0x467636
    SetWord(at + 0x3e, 0); // 0x46763a
    SetWord(at + 0x40, 0); // 0x46763e
    SetWord(at + 0x42, 0); // 0x467642
    SetWord(at + 0x44, 0); // 0x467646
    SetWord(at + 0x46, 0); // 0x46764a
    SetWord(at + 0x4a, 0); // 0x46764e
    return 0;
}

namespace {

// The object of the first is on the caller's stack (not declared: core/reimpl has no such memory). The event of the
// second may also sit in a container on a caller's stack (not declared either).
const Region kEventClearWrites[] = {
    {kEventsBase + kEventCleared, kEventClearedSize, kEventSize, kEventCount},
    {kEventArrays + kEventArray1 + kEventCleared, kEventClearedSize, kEventSize, kEventArray1Count},
    {kEventArrays + kEventArray2 + kEventCleared, kEventClearedSize, kEventSize, kEventArray2Count}};

} // namespace

const Replaced kEventClearFields{"event_clear_fields", 0x467630, {0x33, 0xc0, 0x66, 0x89, 0x41, 0x3a, 0x66, 0x89},
                                 Thiscall(0), Stateful(&EventClearFields, kEventClearWrites), Branches(0)};
// The object is on the caller's stack: no fixed memory written.
const Replaced kGotoTargetCtor{"goto_target_ctor", 0x40bc20, {0x8b, 0x54, 0x24, 0x04, 0x8b, 0xc1, 0x8a, 0x4c},
                               Thiscall(4), StatefulBuffers(&GotoTargetCtor), Branches(2)};

} // namespace zeus::reimpl
