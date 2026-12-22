// Three small writers of Zeus.exe 2.1.4.0 whose writes stay inside fixed memory, our own implementation
// (core/reimpl): a foreign city's relation state, a node taken from one of two pools, and a name made upper case.
// Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x42cf10: the state 0 .. 7 of a foreign city (this) from its kind (+2); kind 2 with +0xd4 not 0, 1 or 2 sets +0xd4
// to 1 first.
int __thiscall CityRelation(void *self);
// 0x4ab9a0: a free node of the pool (this) found after its used count, filled in, the count raised; the node's address
// returned, or 0 when the pool holds 2,000.
int __thiscall NodePoolAlloc(void *self, int first, int second, int third, int fourth);
// 0x507d30: the bytes of the text given, up to its first 0, made upper case (a .. z) and written back.
int __cdecl TextUpper(int text);

extern const core::reimpl::Replaced kCityRelation;
extern const core::reimpl::Replaced kNodePoolAlloc;
extern const core::reimpl::Replaced kTextUpper;

} // namespace zeus::reimpl
