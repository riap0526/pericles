// The monsters' strength and what a fight with one lets go, of Zeus.exe 2.1.4.0, our own implementation (core/reimpl).
// Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

#include <cstdint>

namespace zeus::reimpl {

// 0x532290, a method (figure, row): seven dwords of this (+4 .. +0x1c) from the figure's level (+0x7b), its bytes
// +0x115 .. +0x117 and the row of 9 bytes. eax is 0x184 times the figure, edx always 3 (the count of the last loop).
std::uint64_t __thiscall MonsterStatsLoad(void *self, int figure, int row);

// 0x4d4960 (a, b): whether these two are not to fight each other, because one is a monster (kind 0x44) that has a hero
// (0x45) to fight: both callers leave at once then. The other opponents (+0x8c, +0x8e) of a monster that fights a hero
// already go back to their earlier action. The answer is al alone; the rest of eax is what each path
// leaves there, on several the caller's own.
int __cdecl MonsterReleaseFighters(int a, int b);

extern const core::reimpl::Replaced kMonsterStatsLoad, kMonsterReleaseFighters;

} // namespace zeus::reimpl
