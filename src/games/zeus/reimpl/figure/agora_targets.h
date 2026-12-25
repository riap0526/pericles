// Two kinds of a figure's target in Zeus.exe 2.1.4.0, a common and a grand agora (building types 0x3f and 0x40), our own
// implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
//
// Both construct a 0x18-byte object on their caller's stack: what 0x40bc20 (record_inits.h) writes, then their own
// table of methods. eax is the object.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x40d7b0 (object; building, kind, x, y): the methods at 0x5d839c.
int __thiscall CommonAgoraTargetCtor(void *self, int building, int kind, int x, int y);
// 0x40d7e0 (object; building, kind, x, y): the methods at 0x5d83b4; then only the lowest bit of the dword at 0x665e44
// is kept (after 0x40bc20, which may have copied it into the object).
int __thiscall GrandAgoraTargetCtor(void *self, int building, int kind, int x, int y);

extern const core::reimpl::Replaced kCommonAgoraTargetCtor;
extern const core::reimpl::Replaced kGrandAgoraTargetCtor;

} // namespace zeus::reimpl
