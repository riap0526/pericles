// The three direction functions of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): from a start and an end
// point, which way to face or move. Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// (x1, y1, x2, y2) -> 0..7, 8 for the same point (0x58cff0).
int __cdecl CalcGeneralDirection(int x1, int y1, int x2, int y2);
// (x1, y1, x2, y2) -> 0..7, the way a shooter faces (0x58d1f0).
int __cdecl CalcMissileShooterDirection(int x1, int y1, int x2, int y2);
// (x1, y1, x2, y2) -> 0..15, the way a missile flies (0x58d050).
int __cdecl CalcMissileDirection(int x1, int y1, int x2, int y2);

extern const core::reimpl::Replaced kCalcGeneralDirection;
extern const core::reimpl::Replaced kCalcMissileShooterDirection;
extern const core::reimpl::Replaced kCalcMissileDirection;

} // namespace zeus::reimpl
