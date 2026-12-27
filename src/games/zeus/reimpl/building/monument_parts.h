// The parts of Zeus.exe 2.1.4.0's monuments, our own implementation (core/reimpl): the walk over them every tick, and
// three questions about a part. Without the environment variables core/reimpl reads, none of this runs.
//
// A monument (a sanctuary, the palace, a pyramid and its like) is one building for each of its parts, one after
// another; a building's +0x12 says how many come before it. Which model a part is comes from the layout of the
// monument's type (building/model_queries.h).
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x534f60 (this the models' manager, only passed on): every tick, for each monument of a type 0x64 .. 0x72 in use the
// lifts on it move on (0x534d60, still the original's). A monument is stepped over as a whole, by its type's number of
// parts: with 0 parts the original never ends. eax: the highest building in use.
int __thiscall MonumentsTick(void *self);

// 0x542610 (building), this not read: the building is a part of a monument, and its model is 5 or 0x6d; al, the rest
// of eax the model's number.
int __thiscall MonumentPartIs5Or6d(void *self, int building);

// 0x4ea3f0 (building): the first part of this building's monument with an entrance (0x546570), or 0.
int __cdecl SanctuaryEntrancePart(int building);

// 0x4ea450 (building, x, y): where the road is at the altar of this sanctuary. al is always 1: without an altar it is
// the building 0's. The callers push a fourth argument that is not read.
int __cdecl SanctuaryAltarRoadTile(int building, int *x, int *y);

extern const core::reimpl::Replaced kMonumentsTick, kMonumentPartIs5Or6d, kSanctuaryEntrancePart,
    kSanctuaryAltarRoadTile;

// 0x534d60 (this the models' manager; the monument's first building), __thiscall: its lifts.
extern const core::site::Site kPyramidLiftsUpdateSite;
// 0x546570 (this the models' manager; building), __thiscall: al is not 0 for a part with an entrance.
extern const core::site::Site kModelIsEntranceSite;

} // namespace zeus::reimpl
