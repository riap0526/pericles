// The adventure's events of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly: the default values
// (0x467590), the next request (0x46d480), the way from the event's city (0x46d950) and the months until the warning
// (0x46ea80).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), except the sides that cannot be reached, named at each function; reads and writes have the original's
// width, order and number, and eax is returned whole as the original leaves it. ecx, edx and the flags are not
// reproduced. The events, the cities and the routes never move, and every address here comes from a pointer the game
// hands over: used as it is (core/hook/site.h AtFixed).
#include "games/zeus/reimpl/event/event_timing.h"

#include "games/zeus/reimpl/city_event_methods.h"
#include "games/zeus/reimpl/event_god_queries.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/event_queries.h"
#include "games/zeus/reimpl/record_inits.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
s32 SignedWord(u32 address)
{
    return *AtFixed<volatile s16>(address);
}
u32 Dword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *AtFixed<volatile u16>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

using MethodFn = int(__thiscall *)(void *self);
using RouteFindFn = int(__thiscall *)(void *routes, int cityA, int cityB);
using NoArgsFn = int(__cdecl *)();
using KeyFn = int(__cdecl *)(int key);

constexpr u32 kEventSize = 0x7c, kEventCount = 150;
constexpr u32 kEvents = 0x9173f4;
constexpr u32 kEventNumber = 0x00;  // word, the event's own number
constexpr u32 kEventKind = 0x02;    // byte
constexpr u32 kEventCityA = 0x1c;   // word
constexpr u32 kEventShown = 0x32;   // byte
constexpr u32 kEventSubkind = 0x60; // byte
constexpr u32 kEventEarlier = 0x61; // byte, months
constexpr u32 kEventCityB = 0x6f;   // byte, instead of +0x1c for kind 1 with +0x60 of 2

constexpr u32 kRoutes = 0x9034f8; // 232 routes; 0x462910 looks at 1 .. 231
constexpr u32 kRouteSize = 0x144, kRouteState = 0x141, kRouteOpen = 0x142;
constexpr u32 kPlayerCityCache = 0x903128;

} // namespace

// 0x467590. No branches. Every value but the last eight words is a constant of the code; the fields between them
// (+4, +0xc, +0x14, +0x1c, +0x37, +0x39, +0x48, +0x4c .. +0x51, +0x56 .. +0x59, from +0x60 on) are left alone.
int __thiscall EventSetDefaults(void *self)
{
    const u32 event = Address(self);
    SetWord(event + 0x00, 0xffff); // 0x46759b
    SetByte(event + 0x02, 0);      // 0x46759e
    SetByte(event + 0x03, 0);      // 0x4675a1
    SetWord(event + 0x24, 0xffff); // 0x4675a4
    SetWord(event + 0x26, 0xffff); // 0x4675a8
    SetWord(event + 0x52, 0xffff); // 0x4675ac
    SetWord(event + 0x54, 0xffff); // 0x4675b0
    SetDword(event + 0x28, 2);     // 0x4675b4
    SetWord(event + 0x18, 1);      // 0x4675bb
    SetWord(event + 0x1a, 2);      // 0x4675bf
    SetWord(event + 0x16, 0xffff); // 0x4675c5
    SetWord(event + 0x10, 5);      // 0x4675c9
    SetWord(event + 0x12, 0xa);    // 0x4675cf
    SetWord(event + 0x0e, 0xffff); // 0x4675d5
    SetWord(event + 0x5c, 1);      // 0x4675d9
    SetWord(event + 0x5e, 8);      // 0x4675dd
    SetWord(event + 0x5a, 0xffff); // 0x4675e3
    SetWord(event + 0x06, 1);      // 0x4675e7
    SetWord(event + 0x08, 0xffff); // 0x4675eb
    SetWord(event + 0x0a, 0xffff); // 0x4675ef
    SetWord(event + 0x20, 1);      // 0x4675f3
    SetWord(event + 0x22, 8);      // 0x4675f7
    SetWord(event + 0x1e, 0xffff); // 0x4675fd
    SetWord(event + 0x2c, 2);      // 0x467601
    SetWord(event + 0x2e, 0);      // 0x467607
    SetWord(event + 0x30, 0);      // 0x46760b
    SetByte(event + 0x32, 0);      // 0x46760f
    SetByte(event + 0x33, 0);      // 0x467612
    SetWord(event + 0x34, 0xffff); // 0x467615
    SetByte(event + 0x36, 0);      // 0x467619
    SetByte(event + 0x38, 0);      // 0x46761c
    return Function<MethodFn>(kEventClearFields)(self); // 0x46761f
}

// 0x46d480. The number of events is read again for every event after the check before the loop. Marks: 0, 1 an event
// given (0x46d48b); 2, 3 nothing left to look at (0x46d497); 4, 5 not a kind it looks for (0x46d4ae); 6, 7 its +0x32
// not 0 (0x46d4b3); 8, 9 more events (0x46d4bd).
int __thiscall EventNextRequest(void *self, const void *after)
{
    const u32 list = Address(self);
    s32 i;
    if (after != nullptr) { // 0x46d48b
        Branch(0);
        i = SignedWord(Address(after) + kEventNumber) + 1; // 0x46d491
    }
    else {
        Branch(1);
        i = 0;
    }
    if (i >= S(Dword(list))) { // 0x46d497
        Branch(2);
        return 0;
    }
    Branch(3);
    for (;;) {
        const u32 event = list + 4 + U(i) * kEventSize;
        const u32 kind = U(Function<MethodFn>(kEventIsType1Or1e)(Object(event))); // 0x46d4a7
        if ((kind & 0xffu) == 0) {                                                // 0x46d4ae
            Branch(4);
        }
        else {
            Branch(5);
            if (Byte(event + kEventShown) != 0) { // 0x46d4b3
                Branch(6);
                SetWord(event + kEventNumber, static_cast<u16>(i)); // 0x46d4d3
                return S(event);
            }
            Branch(7);
        }
        const s32 count = S(Dword(list)); // 0x46d4b5
        ++i;
        if (i < count) { // 0x46d4bd
            Branch(8);
            continue;
        }
        Branch(9);
        return 0;
    }
}

// 0x46d950. 0x462910 answers only with a route whose +0x141 is above 1 (it clears +0x142 of every other) and whose
// +0x142 is not 0, so two sides are never reached and have no mark: 0x46d979 not taken (it clears +0x142) and 0x46d98a
// taken. They still do what the original does. The answer of 0x4614f0 is not used. Marks: 0, 1 not kind 2 (0x46d957);
// 2, 3 no route for kind 2 (0x46d970); 4 its +0x141 above 1 (0x46d979); 5 its +0x142 not 0 (0x46d98a); 6, 7 a kind
// without a city (0x46d99e); 8, 9 not kind 1 (0x46d9aa); 10, 11 +0x60 not 2 (0x46d9b0); 12, 13 no route (0x46d9d8).
int __thiscall EventTravelMonths(void *self)
{
    const u32 event = Address(self);
    if (Byte(event + kEventKind) == 2) { // 0x46d957
        Branch(1);
        const s32 city = SignedWord(event + kEventCityA);                                      // 0x46d959
        const int player = core::site::Function<NoArgsFn>(kPlayerCityIndexSite)();             // 0x46d95d
        const u32 route = U(Function<RouteFindFn>(kRouteFind)(Object(kRoutes), city, player)); // 0x46d969
        if (route == 0) {                                                                      // 0x46d970
            Branch(2);
            return 0;
        }
        Branch(3);
        if (Byte(route + kRouteState) > 1) { // 0x46d979 (unsigned)
            Branch(4);
        }
        else {
            SetByte(route + kRouteOpen, 0); // 0x46d97b
        }
        if (Byte(route + kRouteOpen) == 0) { // 0x46d98a
            return 0;
        }
        Branch(5);
        return Function<MethodFn>(kRouteTravelTime)(Object(route)); // 0x46d98e
    }
    Branch(0);
    if ((U(Function<MethodFn>(kEventKindHasCity)(self)) & 0xffu) == 0) { // 0x46d99e
        Branch(6);
        return 0;
    }
    Branch(7);
    const u32 kind = Byte(event + kEventKind);  // 0x46d9a0
    s32 city = SignedWord(event + kEventCityA); // 0x46d9a4
    if (kind != 1) {                            // 0x46d9aa
        Branch(8);
    }
    else {
        Branch(9);
        if (Byte(event + kEventSubkind) != 2) { // 0x46d9b0
            Branch(10);
        }
        else {
            Branch(11);
            city = Byte(event + kEventCityB); // 0x46d9b4
        }
    }
    const int player = core::site::Function<NoArgsFn>(kPlayerCityIndexSite)();             // 0x46d9b9
    const u32 route = U(Function<RouteFindFn>(kRouteFind)(Object(kRoutes), city, player)); // 0x46d9c5
    Function<KeyFn>(kCityFindByKey)(city);                                                 // 0x46d9cd
    if (route == 0) {                                                                      // 0x46d9d8
        Branch(12);
        return 0;
    }
    Branch(13);
    return Function<MethodFn>(kRouteTravelTime)(Object(route)); // 0x46d9dc
}

// 0x46ea80. Marks: 0, 1 there is a way (0x46ea94); 2, 3 a month or more (0x46eaae).
int __thiscall EventMonthsToWarn(void *self)
{
    const u32 left = U(Function<MethodFn>(kEventMonthsLeft)(self)); // 0x46ea84
    s32 way = Function<MethodFn>(kEventTravelMonths)(self);         // 0x46ea8d
    if (way > 0) {                                                  // 0x46ea94
        Branch(0);
    }
    else {
        Branch(1);
        way = 0xc;
    }
    const s32 months = S(left - Byte(Address(self) + kEventEarlier) - U(way) + 6u); // 0x46ea9d .. 0x46eaa5
    if (months >= 1) {                                                              // 0x46eaae
        Branch(2);
        return months;
    }
    Branch(3);
    return 1;
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

const core::site::Site kPlayerCityIndexSite{"player_city_index", 0x4621e0,
                                            {0xa1, 0x28, 0x31, 0x90, 0x00, 0x8d, 0x0c, 0xc0}};

namespace {

// The fields from +0 to +0x5f of an event: one of the events' table, or of the two arrays of 1,500 and 600 events built
// at start-up (the memory 0x467630 declares lies inside). An event in a container on a caller's stack is not declared:
// core/reimpl has no such memory.
constexpr u32 kDefaultsSize = 0x60;
const Region kDefaultsWrites[] = {{kEvents, kDefaultsSize, kEventSize, kEventCount},
                                  {0x6aa750 + 0x9c00, kDefaultsSize, kEventSize, 1500},
                                  {0x6aa750 + 0x37290, kDefaultsSize, kEventSize, 600}};
const Region kNextWrites[] = {{kEvents + kEventNumber, 2, kEventSize, kEventCount}};
// What 0x462910 and 0x4621e0 write.
const Region kTravelWrites[] = {{kRoutes + kRouteSize + kRouteOpen, 1, kRouteSize, 231}, {kPlayerCityCache, 4}};

const Callee kDefaultsCallees[] = {Ours(kEventClearFields)};
const Callee kNextCallees[] = {Ours(kEventIsType1Or1e)};
const Callee kTravelCallees[] = {Twice(kPlayerCityIndexSite), Ours(kRouteFind), Ours(kRouteTravelTime),
                                 Ours(kEventKindHasCity), Ours(kCityFindByKey)};
const Callee kWarnCallees[] = {Ours(kEventMonthsLeft), Ours(kEventTravelMonths)};

} // namespace

const Replaced kEventSetDefaults{"event_defaults", 0x467590, {0x56, 0x83, 0xc8, 0xff, 0x33, 0xd2, 0xbe, 0x01},
                                 Thiscall(0), Stateful(&EventSetDefaults, kDefaultsWrites), Calls(kDefaultsCallees),
                                 Branches(0)};
const Replaced kEventNextRequest{"event_next_req", 0x46d480, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x56, 0x57, 0x85},
                                 Thiscall(1), Stateful(&EventNextRequest, kNextWrites), Calls(kNextCallees),
                                 Branches(10)};
const Replaced kEventTravelMonths{"event_travel", 0x46d950, {0x56, 0x8b, 0xf1, 0x80, 0x7e, 0x02, 0x02, 0x75},
                                  Thiscall(0), Stateful(&EventTravelMonths, kTravelWrites), Calls(kTravelCallees),
                                  Branches(14)};
const Replaced kEventMonthsToWarn{"event_warn", 0x46ea80, {0x56, 0x57, 0x8b, 0xf9, 0xe8, 0x77, 0x35, 0x00},
                                  Thiscall(0), Stateful(&EventMonthsToWarn, kTravelWrites), Calls(kWarnCallees),
                                  Branches(4)};

} // namespace zeus::reimpl
