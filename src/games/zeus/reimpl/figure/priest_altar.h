// A priest's errand for a sacrifice, and the wait for the sanctuary's altar, of Zeus.exe 2.1.4.0, our own
// implementation (core/reimpl). Without the environment variables core/reimpl reads, none of this runs.
//
// The altar is one of the buildings a sanctuary is made of. When there is none, the building 0 is used as if it were
// it, as in the original.
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x4e9930 (figure): to the nearest animal for a sacrifice, else to a storage with something for one. al is 1 when it
// has somewhere to go.
int __cdecl PriestChooseErrand(int figure);

// 0x4ea140 (figure): back at the sanctuary it queues for the altar (action 0xc; the altar's +0xa1 one less).
int __cdecl PriestAltarReserve(int figure);
// 0x4ea1a0 (figure): each time it waits; when the altar is free and nobody is at it, what it brought is taken, it goes,
// and the altar's ceremony starts.
int __cdecl PriestAltarWait(int figure);
// 0x4ea2b0 (figure): a priest that is gone gives its place up.
int __cdecl PriestAltarRelease(int figure);

// 0x4ea390 (building): the part of this sanctuary that is its altar, or 0.
int __cdecl BuildingAltarPart(int building);

extern const core::reimpl::Replaced kPriestChooseErrand, kPriestAltarReserve, kPriestAltarWait, kPriestAltarRelease,
    kBuildingAltarPart;

// 0x546550 (building), __thiscall: al is not 0 for the part with the altar.
extern const core::site::Site kModelIsAltarSite;

} // namespace zeus::reimpl
