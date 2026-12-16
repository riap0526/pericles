// Small queries of Zeus.exe 2.1.4.0 about the adventure's events, the foreign cities, the goals and the routes of the
// world map, our own implementation (core/reimpl). None writes anything. Most are methods in the original: self is
// the record in ecx, an address of the game. Without the environment variables core/reimpl reads, none of this runs.
//
// The records: an event (0x9173f4, 124 bytes each, 150 of them; the number of them in use is the dword before the
// first, 0x9173f0), a foreign city (0x8fbac0, 572 bytes, 22), an object of the world map (0x8febe8, 72 bytes, 200), a
// goal (0xfe2774, 76 bytes, 6), a route (0x9034f8, 324 bytes, 232).
#pragma once

#include "core/reimpl/reimpl.h"

namespace zeus::reimpl {

// 0x468140, 0x4681b0 (event): the two flags of the event's kind (+2) in the table at 0x632710, 20 bytes a kind; al.
int __thiscall EventKindFlagA(void *self);
int __thiscall EventKindFlagB(void *self);
// 0x4681c0 (event): whether the event names a city at +0x1c: flag A set, flag B clear.
int __thiscall EventKindHasCity(void *self);
// 0x469440 (event): a request (kind 1) whose +0x60 is 1, 2 or 7; al.
int __thiscall EventRequestOpen(void *self);
// 0x4694a0 (event, number): the event of that number is in use and is not this one; al.
int __thiscall EventIsOtherLive(void *self, int number);
// 0x46d900 (number), this not read: the event's address (0x8c's whatever the count); 0 for a number not in use.
int __thiscall EventByNumber(void *self, int number);
// 0x46dd90 (the list at 0x9173f0, number): the event of that number passes the filter at 0x632708 and 0x91bcb4; al.
int __thiscall EventPassesFilter(void *self, int number);
// 0x46e160 (event): the address of the event's city (+0x58 of kind 2, +0x1c of a kind with a city), 0 for none.
int __thiscall EventCity(void *self);
// 0x471f00 (event, whatever its state): the event falls in this month; al.
int __thiscall EventDueThisMonth(void *self, int anyState);
// 0x471f60 (event): its month is still to come; al.
int __thiscall EventNotYetDue(void *self);
// 0x471f90 (event): its month has come and its +0x2c months are not over; al.
int __thiscall EventUnderWay(void *self);
// 0x472000 (event): the months left of it.
int __thiscall EventMonthsLeft(void *self);
// 0x4757b0 (the list at 0x9173f0, a message's address): the address of the event the message's +0x28 names, else 0.
int __thiscall EventOfMessage(void *self, int message);
// 0x47f630 (event): four small rules by the event's kind.
int __thiscall EventHasProgress(void *self);
// 0x47f910 (event): kind 1, good 0x18, +0x60 is 9; al.
int __thiscall EventIsHelpRequest(void *self);
// 0x466e30 (event, good): the event's amount (+0xc) in the good's own units.
int __thiscall EventAmount(void *self, int good);
// 0x4e2a60 (company): +4 of the city of the event the company's +0x78 names, -1 for none.
int __cdecl CompanyEventCity(int company);

// 0x42c9b0 (city, good): the city's byte of the good at +0x60 is not 0; al.
int __thiscall CityGoodsFlag(void *self, int good);
// 0x42c9c0 (city): a city in use that is not of kind 0, 5 or 6, its flag 4 at +0x174 clear, its +0xd4 not 1; al.
int __thiscall CityRecordOpen(void *self);
// 0x42c9f0 (city): that, and its +5 is not 0; al.
int __thiscall CityRecordIsActive(void *self);
// 0x42cae0 (city): a city in use that is not of kind 4, 5 or 6, its flag 4 at +0x174 clear; al.
int __thiscall CityRecordVisible(void *self);
// 0x42cb10 (city): either of the two above; al.
int __thiscall CityVisibleOrActive(void *self);
// 0x42d9c0 (city): +0x1e8. 0x42d9d0: three fifths of it. 0x42da10: the sum of the three dwords after it.
int __thiscall CityStrength(void *self);
int __thiscall CityStrengthThreeFifths(void *self);
int __thiscall CityThreeSum(void *self);
// 0x42e270, 0x42e2a0 (city, good): the good is one of the four bytes at +0xbc, at +0xc4; al.
int __thiscall CityListBcHas(void *self, int good);
int __thiscall CityListC4Has(void *self, int good);
// 0x460b40 (object, value): the value is one of the 14 bytes at +0xa8 of the city the map's object stands for.
int __cdecl MapCityListA8Has(int object, int value);
// 0x460b80, 0x460bb0 (object, good): 0x42e270, 0x42e2a0 of that city.
int __cdecl MapCityListBcHas(int object, int good);
int __cdecl MapCityListC4Has(int object, int good);
// 0x4621b0 (object): the address of the city the map's object stands for, 0 when it stands for none.
int __thiscall MapObjectCity(void *self);

// 0x526e50 (goal): the event the goal names (+0) is in state 10 (+0x30); al.
int __thiscall GoalEventStateIs10(void *self);
// 0x526ed0 (goal): +0xd4 of the city the goal names (+0) is 2; 1 for a number that is no city; al.
int __thiscall GoalCityStateIs2(void *self);
// 0x4625a0 (route): how long the way takes: +0 (a byte) times +0x134 by 200, at least 2.
int __thiscall RouteTravelTime(void *self);

extern const core::reimpl::Replaced kEventKindFlagA;
extern const core::reimpl::Replaced kEventKindFlagB;
extern const core::reimpl::Replaced kEventKindHasCity;
extern const core::reimpl::Replaced kEventRequestOpen;
extern const core::reimpl::Replaced kEventIsOtherLive;
extern const core::reimpl::Replaced kEventByNumber;
extern const core::reimpl::Replaced kEventPassesFilter;
extern const core::reimpl::Replaced kEventCity;
extern const core::reimpl::Replaced kEventDueThisMonth;
extern const core::reimpl::Replaced kEventNotYetDue;
extern const core::reimpl::Replaced kEventUnderWay;
extern const core::reimpl::Replaced kEventMonthsLeft;
extern const core::reimpl::Replaced kEventOfMessage;
extern const core::reimpl::Replaced kEventHasProgress;
extern const core::reimpl::Replaced kEventIsHelpRequest;
extern const core::reimpl::Replaced kEventAmount;
extern const core::reimpl::Replaced kCompanyEventCity;
extern const core::reimpl::Replaced kCityGoodsFlag;
extern const core::reimpl::Replaced kCityRecordOpen;
extern const core::reimpl::Replaced kCityRecordIsActive;
extern const core::reimpl::Replaced kCityRecordVisible;
extern const core::reimpl::Replaced kCityVisibleOrActive;
extern const core::reimpl::Replaced kCityStrength;
extern const core::reimpl::Replaced kCityStrengthThreeFifths;
extern const core::reimpl::Replaced kCityThreeSum;
extern const core::reimpl::Replaced kCityListBcHas;
extern const core::reimpl::Replaced kCityListC4Has;
extern const core::reimpl::Replaced kMapCityListA8Has;
extern const core::reimpl::Replaced kMapCityListBcHas;
extern const core::reimpl::Replaced kMapCityListC4Has;
extern const core::reimpl::Replaced kMapObjectCity;
extern const core::reimpl::Replaced kGoalEventStateIs10;
extern const core::reimpl::Replaced kGoalCityStateIs2;
extern const core::reimpl::Replaced kRouteTravelTime;

} // namespace zeus::reimpl
