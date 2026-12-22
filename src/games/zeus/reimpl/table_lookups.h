// Three lookups of Zeus.exe 2.1.4.0 that write their results into their callers' variables, our own implementation
// (core/reimpl): three flags of a trade from two percentages, a record of a table copied, a building's slot position.
// Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x48ca00: two flags (bytes) and a number (dword) of the caller set to 0, 1 or 2 from two percentages and a mode.
int __cdecl TradeFlagsPct(int pct_a, int pct_b, int mode, void *flag_a, void *flag_b, void *level);
// 0x4faa40: the 24-byte record of the table at 0x63b3d0 for slot (5 * the object's +8 + index) copied to dest.
int __thiscall SlotRecordCopy(void *self, void *dest, int index);
// 0x56f940: the tile of a building's slot as x and y, with two more values of the slot's record.
int __thiscall BldSlotTile(void *unused, void *xy, int unused1, int building, void *out_dword, void *out_byte,
                           int unused5, int index);

extern const core::reimpl::Replaced kTradeFlagsPct;
extern const core::reimpl::Replaced kSlotRecordCopy;
extern const core::reimpl::Replaced kBldSlotTile;

} // namespace zeus::reimpl
