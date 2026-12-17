// Twelve small queries of Zeus.exe 2.1.4.0 about events, gods, buildings and figures, our own implementation
// (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x477d20 (event): al = whether the kind (+2) is 1 or 0x1e. Only al is compared (the rest of eax is the caller's).
int __thiscall EventIsType1Or1e(void *self);
// 0x4714f0 (event): al = 0 unless the kind is 1 or 0x1e (0x477d20), +0x32 is set and +0x28 has no 0x40000; then by
// +0x30: 0 asks 0x47f630, 1 gives 1, the rest 0. Only al is compared.
int __thiscall EventType1Active(void *self);
// 0x46d940 (event): +0x2e, sign-extended.
int __thiscall EventField2e(void *self);
// 0x471560 (event): al = 0 unless the kind is 4 and +0x32 is set; then by +0x30: 0 asks 0x47f630, 11 gives 1, the
// rest 0. Only al is compared.
int __thiscall EventType4Active(void *self);
// 0x4e6040 (god): a value by the god's number (+0x14): 0x1a, 0x7a, 0x20, 0x14, or 0xe (above 13 too).
int __thiscall GodBaseValue(void *self);
// 0x4e60b0 (god; flag, its low byte): one of two values by the god's number and whether the flag is 0; 0xc above 13.
int __thiscall GodValueByFlag(void *self, int flag);
// 0x4e8f20 (building): al = whether the type (+0x10) is 0x2c, 0x2d or 0x85; the rest of eax is the type's.
int __cdecl BuildingIsType2c2d85(int building);
// 0x4e8fb0 (building): al = whether the type is 0x29 or 0x36; the rest of eax is the type's.
int __cdecl BuildingIsType2936(int building);
// 0x4e9000 (building): al = whether the type is 0x4f .. 0x52, 0xca, 0xcb, 0xcd or 0xcf; the rest of eax is the type
// less 0x4f.
int __cdecl BuildingIsTypeSet4f(int building);
// 0x4e9100 (building): al = whether the type is 2 .. 14, +0x1c is not 0 and +0x85 is 0; the rest of eax is the
// building's address.
int __cdecl BuildingIsLivedHouse(int building);
// 0x4e2800 (figure, n): 0 without a route (+0x3a) or with its place (+0x3c) at or after its length (+0x3e); else the
// tile (+0x20) moved along the route's directions from the place up to min(place + n, length - 1).
int __cdecl FigureRouteTileAhead(int figure, int steps);
// 0x4e9290 (figure): a percentage by +0xb (0 .. 13); 0 above.
int __cdecl FigureKindPercent(int figure);

extern const core::reimpl::Replaced kEventIsType1Or1e, kEventType1Active, kEventField2e, kEventType4Active,
    kGodBaseValue, kGodValueByFlag, kBuildingIsType2c2d85, kBuildingIsType2936, kBuildingIsTypeSet4f,
    kBuildingIsLivedHouse, kFigureRouteTileAhead, kFigureKindPercent;

} // namespace zeus::reimpl
