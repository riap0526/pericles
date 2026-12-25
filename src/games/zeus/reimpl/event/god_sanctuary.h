// Which building a god's sanctuary is, in Zeus.exe 2.1.4.0, our own implementation (core/reimpl). It writes nothing.
// Without the environment variables core/reimpl reads, none of this runs.
//
// A god's record is 52 bytes (from 0xef5dd8, 14 of them); +0x14 is the god's number.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4e8b40 (god): the building type of the god's sanctuary, 0x54 plus the god's number for gods 0 .. 13 (god 1: 0x62
// on the maps science_names 0x4200f0 answers yes for, else 0x55); -1 for any other number.
int __thiscall GodSanctuaryType(void *self);

extern const core::reimpl::Replaced kGodSanctuaryType;

} // namespace zeus::reimpl
