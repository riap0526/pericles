// The goods on their way to a monument in Zeus.exe 2.1.4.0, our own implementation (core/reimpl): a bit a good in the
// monument's record. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x543c30 (this, only passed on; building, good, on): for a part of a monument (a type 0x5344a0 accepts, or 0x64 ..
// 0x72) the bit of the good in +0x64 of its first part (the building's number less its +0x12), set when the low byte
// of the last argument is not 0, else cleared: 1 for the good 9, 2 for 11, 8 for 16, 0x10 for 17, 4 for 19; no other
// good has one. eax: the caller's own for building 0; the answer of 0x5344a0 for another type; good - 9 without a bit;
// else the bit, or its complement when it was cleared.
int __thiscall MonumentGoodsFlag(void *self, int building, int good, int on);

extern const core::reimpl::Replaced kMonumentGoodsFlag;

} // namespace zeus::reimpl
