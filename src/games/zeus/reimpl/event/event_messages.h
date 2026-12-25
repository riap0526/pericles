// The messages of the adventure's events of Zeus.exe 2.1.4.0, our own implementation (core/reimpl): how the event's
// city stands to the player, the values of an event put into a message, and the numbers of the messages of an event by
// its kind. Without the environment variables core/reimpl reads, none of this runs.
//
// self is the event in ecx (124 bytes; 150 of them from 0x9173f4).
#pragma once

#include "core/hook/site.h"
#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x46fba0 (event): the state 0 .. 7 of the event's city (0x42cf10); 2 without a city.
int __thiscall EventCityAttitude(void *self);
// 0x46fbc0 (event): that state as one of four: 0 for 0, 6 and 7; 1 for 2; 2 for 1 and 4; 3 for 3 and 5.
int __thiscall EventCityAttitudeClass(void *self);
// 0x474500 (event, message): the event's city, good, amount, months and number written into the caller's message (from
// +4 to +0x29; +0x10 only when another event is named and the amount for it is not negative). eax: the months left,
// with the byte +0x36 of the event in al.
int __thiscall EventFillMessage(void *self, void *message);
// 0x475bf0 (event): the number of a message for the event by its kind (+2), its +0x60 and the city's attitude; -1 for
// none.
int __thiscall EventMessageTitle(void *self);
// 0x476400 (event): the number of another message of it, the same way; -1 for none (as for most kinds).
int __thiscall EventMessageFirst(void *self);

extern const core::reimpl::Replaced kEventCityAttitude;
extern const core::reimpl::Replaced kEventCityAttitudeClass;
extern const core::reimpl::Replaced kEventFillMessage;
extern const core::reimpl::Replaced kEventMessageTitle;
extern const core::reimpl::Replaced kEventMessageFirst;

extern const core::site::Site kEventIsRequestKind7Site; // 0x469420 (event): al = 1 for kind 1 with +0x60 of 7
extern const core::site::Site kEventMessageBase3Site;   // 0x4735c0 (number): 0x4734b0's message number, plus 3
extern const core::site::Site kEventMessageBase15Site;  // 0x4735e0 (number): the same, plus 0xf

} // namespace zeus::reimpl
