// The great buildings the adventure asks for, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): which of the
// adventure's six entries a building is, and the building of each entry. Without the environment variables core/reimpl
// reads, none of this runs.
//
// An entry is 12 bytes, 6 of them from +0xe4 of the adventure's settings (0xffa450): the building type (0x64 .. 0x72),
// for the types 0x6b .. 0x6d the variant (the building's byte +0xb4), and a dword not used here.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x525ef0, no arguments: the six numbers at 0xfe428c cleared, then for every building in use of the types
// 0x64 .. 0x72 its number stored at its entry's place (a later one over an earlier; at 0xfe32ec for a building without
// an entry), each building's other parts skipped by 0x540020's count. eax: the highest building number.
int __cdecl ObjectiveMonumentsLocate();
// 0x5875a0 (this: the adventure's settings; building number): 1000 plus the number of the first entry of the building's
// type, which for the three types with a variant must also have the building's byte +0xb4; 0 for none.
int __thiscall AdventureMonumentSlot(void *self, int building);
// 0x587660 (this: an entry): al = 1 for the types 0x6b .. 0x6d, which come in variants; the rest of eax is the type's.
int __thiscall MonumentKindHasVariant(void *self);

extern const core::reimpl::Replaced kObjectiveMonumentsLocate;
extern const core::reimpl::Replaced kAdventureMonumentSlot;
extern const core::reimpl::Replaced kMonumentKindHasVariant;

} // namespace zeus::reimpl
