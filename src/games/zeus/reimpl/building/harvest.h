// The months of the harvests of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): which of the six crops is
// harvested this month, and the mark the fields of such a crop get on the month's first day. Without the environment
// variables core/reimpl reads, none of this runs.
//
// Both are methods of one object of the game (0xdb68aa), six bytes: a crop each, 1 in its month.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4a9aa0 (this): this[k] for the crops 0 .. 5 is 1 when the month [0x91ec08] is one of the crop's (0x5d9288: up to
// four, ended by -1), else 0; on the day 0 ([0x91ec0c]) the fields of such a crop are marked (0x4a9b00). eax: -1 with
// the game's table, whose rows all end that way.
int __thiscall HarvestMonthsRefresh(void *self);
// 0x4a9b00 (this, only passed on; crop): the bit 0x80 of +0xb7 set on every building 1 .. [0x91ebf8] in use that is a
// field (0x4ab100) of the crop: 2, 3, 4 for the types 0x1f, 0x20, 0x21. eax is [0x91ebf8].
int __thiscall HarvestMarkFarms(void *self, int crop);

extern const core::reimpl::Replaced kHarvestMonthsRefresh;
extern const core::reimpl::Replaced kHarvestMarkFarms;

} // namespace zeus::reimpl
