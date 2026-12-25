// The adventure's events of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): an event's default values, the next
// request of the list, how long the way from an event's city takes, and how many months ahead its warning comes.
// Without the environment variables core/reimpl reads, none of this runs.
//
// self is the event in ecx (124 bytes; 150 of them from 0x9173f4), or the list at 0x9173f0 (the number of events, then
// the events).
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x467590 (event): 31 fields set to their default values, then the eight words 0x467630 clears. eax is 0.
int __thiscall EventSetDefaults(void *self);
// 0x46d480 (the list, an event of it or 0): the address of the next event, after the one given (its +0 is its number)
// or from the first, that is of kind 1 or 0x1e and whose +0x32 is not 0; its +0 is set to its number. 0 when there is
// none.
int __thiscall EventNextRequest(void *self, const void *after);
// 0x46d950 (event): the months of the way between the event's city and the player's, at least 2; 0 without a city or
// without an open route between them.
int __thiscall EventTravelMonths(void *self);
// 0x46ea80 (event): the months left of it, less the way (12 when there is none) and its +0x61, plus 6; at least 1.
int __thiscall EventMonthsToWarn(void *self);

extern const core::reimpl::Replaced kEventSetDefaults;
extern const core::reimpl::Replaced kEventNextRequest;
extern const core::reimpl::Replaced kEventTravelMonths;
extern const core::reimpl::Replaced kEventMonthsToWarn;

// 0x4621e0 (): the player's city, 0 .. 21 or -1; keeps it in 0x903128.
extern const core::site::Site kPlayerCityIndexSite;

} // namespace zeus::reimpl
