// Eight small methods of Zeus.exe 2.1.4.0 on the foreign cities, the queued records, the trade routes and the events,
// our own implementation (core/reimpl). Each object is one the game keeps at a fixed address (a foreign city's
// record, the queue at 0x7796d0, the routes at 0x9034f8, the events at 0x9173f0). Without the environment variables
// core/reimpl reads, none of this runs.
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x42ced0: the city's +0x164 plus the amount, kept in 0 .. 100; eax is the sum before it is kept in range.
int __thiscall CityAddFavor(void *city, int amount);
// 0x42d850: the city's +0x164 one step towards 50; eax is the value written (50 when nothing is written).
int __thiscall CityFavorDrift(void *city);
// 0x42da80: the city's +0x1f0 less the amount; eax is the amount.
int __thiscall CityValueSub(void *city, int amount);
// 0x42daa0: the amount moved from the city's +0x1f0 to its +0x1e8; eax is the amount.
int __thiscall CityValueMove(void *city, int amount);
// 0x42eec0: the 16 bytes given added at the end of the queue (count at +0, records from +4); with 2,000 already, the
// record with the lowest +0xd (then the lowest +0 * 12 + +4) lower than the one given is dropped first and the
// records after it moved down. eax: the new count, or the loop's end when none is dropped.
int __thiscall QueuedRecordsAdd(void *queue, const void *record);
// 0x462910: the route (1 .. 231, 0x144 bytes from 0x9034f8) whose two cities are the two given, in either order, among
// those with +0x142 not 0 (it is first set to 0 where +0x141 is 1 or below); eax is its address, or 0.
int __thiscall RouteFind(void *routes, int city_a, int city_b);
// 0x46d3e0: from the event after the one given (or the first), the first with +2 = 4; its +0 set to its number and
// its address returned, or 0.
int __thiscall EventNextKind4(void *events, const void *after);
// 0x46d520: from the event after the one given (or the first), the first with +2 = 2, writing every event's +0 on the
// way; 0x91bcb4 set to 1 and 0x632708 to the number found (or 0x8c, or -1). With none and the flag given, from before
// 0x8c, event 0x8c's +0 is set to 0x8c and its address returned; else 0.
int __thiscall InvasionEventNext(void *events, const void *after, int flag);

extern const core::reimpl::Replaced kCityAddFavor;
extern const core::reimpl::Replaced kCityFavorDrift;
extern const core::reimpl::Replaced kCityValueSub;
extern const core::reimpl::Replaced kCityValueMove;
extern const core::reimpl::Replaced kQueuedRecordsAdd;
extern const core::reimpl::Replaced kRouteFind;
extern const core::reimpl::Replaced kEventNextKind4;
extern const core::reimpl::Replaced kInvasionEventNext;

} // namespace zeus::reimpl
