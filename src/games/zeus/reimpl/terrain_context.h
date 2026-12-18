// The terrain picture chooser of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): from the eight neighbour
// flags, the first record of a context table whose mask they match. Its two helpers on the neighbour flags and the
// message delays of the day are matched functions: matched/. Without the environment variables core/reimpl reads,
// none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4a6920: in the table given (records of 0x14 bytes, the count given), from the first record onwards (or from the
// last backwards when the direction's low byte is not 0), the first whose mask (+0x10) the neighbour flags at
// 0xda2470 hold. Found: 0xda23f8 is its picture offset for the view (+8 + view / 2), 0xda23f4 its +0xc, and 0xda23f0
// the variant: the value given modulo +0xd, or with a value below 0 its +0xe counted up (back to 0 at +0xd). eax is
// the place found in the order looked (from 1), or 0.
int __cdecl TerrainImageContextGet(void *table, int count, int variant, int backwards);

extern const core::reimpl::Replaced kTerrainImageContextGet;

} // namespace zeus::reimpl
