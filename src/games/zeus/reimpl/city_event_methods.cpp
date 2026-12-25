// Eight small methods of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) on
// the foreign cities, the queued records, the trade routes and the events, written from its disassembly.
//
// this is the object the caller gives in ecx: at every call site one at a fixed address (a foreign city's record of
// the 22 from 0x8fbac0, the queue at 0x7796d0, the routes at 0x9034f8, the events at 0x9173f0); none of these tables
// moves. Writes are made in the order and with the width the original makes them; eax is returned whole, as the
// original leaves it; ecx, edx and the flags are not reproduced (no caller reads them).
#include "games/zeus/reimpl/city_event_methods.h"

#include "core/hook/site.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
// Everything here lies in memory that stays where it is (the events, the cities, their lists), at an address the game
// computed from a number it did not check, or handed over as a pointer: used as it is, never moved (core/hook/site.h
// AtFixed).
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *AtFixed<volatile u16>(address);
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

constexpr u32 kCityFavor = 0x164, kCityValue1e8 = 0x1e8, kCityValue1f0 = 0x1f0;

constexpr u32 kQueueFull = 0x7d0, kQueueRecord = 0x10;

constexpr u32 kRouteSize = 0x144, kRouteLast = 0xe7; // routes 1 .. 231
constexpr u32 kRouteCityA = 0x13c, kRouteCityB = 0x13e, kRouteState = 0x141, kRouteOpen = 0x142;

constexpr u32 kEventSize = 0x7c, kEventNumber = 4; // from the object: the count at +0, the events from +4 (the kind at their +2)
constexpr u32 kInvasionScan = 0x91bcb4, kInvasionFound = 0x632708;
constexpr u32 kEventFallback = 0x8c;

// The address of event i in the object (its +0 word).
u32 EventAt(u32 self, u32 i)
{
    return self + kEventNumber + i * kEventSize;
}

} // namespace

// 0x42ced0. Marks: 0, 1 the sum not below 0 (0x42cee4: the sign of the add); 2, 3 above 100 (0x42cef6).
int __thiscall CityAddFavor(void *city, int amount)
{
    const u32 self = Address(city);
    const u32 sum = Dword(self + kCityFavor) + static_cast<u32>(amount); // 0x42ced4, 0x42ceda
    SetDword(self + kCityFavor, sum);                                    // 0x42cedc
    if (S(sum) < 0) {                                                    // 0x42cee4
        Branch(0);
        SetDword(self + kCityFavor, 0); // 0x42cee6
        return S(sum);
    }
    Branch(1);
    if (S(sum) <= 100) { // 0x42cef3
        Branch(2);
        return S(sum);
    }
    Branch(3);
    SetDword(self + kCityFavor, 100); // 0x42cef8
    return S(sum);
}

// 0x42d850. Marks: 0, 1 50 or below (0x42d859); 2, 3 50 itself (0x42d863).
int __thiscall CityFavorDrift(void *city)
{
    const u32 self = Address(city);
    u32 v = Dword(self + kCityFavor); // 0x42d850
    if (S(v) > 50) {                  // 0x42d856
        Branch(1);
        --v;
        SetDword(self + kCityFavor, v); // 0x42d85c
        return S(v);
    }
    Branch(0);
    if (S(v) >= 50) { // 0x42d863
        Branch(2);
        return S(v);
    }
    Branch(3);
    ++v;
    SetDword(self + kCityFavor, v); // 0x42d866
    return S(v);
}

// 0x42da80. No branches.
int __thiscall CityValueSub(void *city, int amount)
{
    const u32 self = Address(city);
    SetDword(self + kCityValue1f0, Dword(self + kCityValue1f0) - static_cast<u32>(amount)); // 0x42da84 .. 0x42da8c
    return amount;
}

// 0x42daa0. No branches.
int __thiscall CityValueMove(void *city, int amount)
{
    const u32 self = Address(city);
    SetDword(self + kCityValue1f0, Dword(self + kCityValue1f0) - static_cast<u32>(amount)); // 0x42daa4 .. 0x42daac
    SetDword(self + kCityValue1e8, Dword(self + kCityValue1e8) + static_cast<u32>(amount)); // 0x42dab2 .. 0x42daba
    return amount;
}

// 0x42eec0. The search runs over all 2,000 records, tested at its end (no marks for not entering it). Marks: 0, 1 not
// full (0x42eecb); 2, 3 a record's +0xd lower than the lowest so far (0x42ef05); 4, 5 not the same (0x42ef07); 6, 7
// its key not lower (0x42ef0d); 8, 9 more records (0x42ef21); 10, 11 none dropped (0x42ef26); 12, 13 the last record
// dropped (0x42ef36); 14, 15 more to move down (0x42ef62).
int __thiscall QueuedRecordsAdd(void *queue, const void *record)
{
    const u32 self = Address(queue);
    const u32 given = Address(record);
    if (Dword(self) != kQueueFull) { // 0x42eec5
        Branch(0);
    }
    else {
        Branch(1);
        s32 drop = -1;                                       // 0x42eed5
        s32 lowest = static_cast<s8>(Byte(given + 0xd));     // 0x42eedb
        u32 key = static_cast<u32>(static_cast<s32>(static_cast<s8>(Byte(given + 4)))) + Dword(given) * 12; // 0x42eedf ..
        u32 at = self + 8;                                   // 0x42eeeb: record 0's +4
        for (s32 i = 0;;) {
            const u32 k = static_cast<u32>(static_cast<s32>(static_cast<s8>(Byte(at)))) + Dword(at - 4) * 12; // 0x42eef2 ..
            const s32 v = static_cast<s8>(Byte(at + 9)); // 0x42eeff
            bool take;
            if (lowest > v) { // 0x42ef03
                Branch(2);
                take = true;
            }
            else {
                Branch(3);
                if (lowest != v) { // 0x42ef07
                    Branch(4);
                    take = false;
                }
                else {
                    Branch(5);
                    take = S(key) > S(k); // 0x42ef09
                    if (take) {
                        Branch(7);
                    }
                    else {
                        Branch(6);
                    }
                }
            }
            if (take) {
                drop = i; // 0x42ef0f
                lowest = v;
                key = k;
            }
            ++i;          // 0x42ef17
            at += kQueueRecord;
            if (i < S(kQueueFull)) { // 0x42ef1b
                Branch(8);
                continue;
            }
            Branch(9);
            break;
        }
        if (drop < 0) { // 0x42ef23
            Branch(10);
            return S(at);
        }
        Branch(11);
        SetDword(self, kQueueFull - 1); // 0x42ef2e
        if (drop >= S(kQueueFull - 1)) { // 0x42ef28
            Branch(12);
        }
        else {
            Branch(13);
            u32 to = self + 4 + static_cast<u32>(drop) * kQueueRecord; // 0x42ef3b
            for (s32 n = drop;;) {
                const u32 from = to + kQueueRecord; // 0x42ef3f
                ++n;
                SetDword(to, Dword(from));             // 0x42ef48
                SetDword(to + 4, Dword(from + 4));     // 0x42ef4c
                SetDword(to + 8, Dword(from + 8));     // 0x42ef52
                SetDword(to + 0xc, Dword(from + 0xc)); // 0x42ef58
                to = from;
                if (n < S(Dword(self))) { // 0x42ef5e
                    Branch(14);
                    continue;
                }
                Branch(15);
                break;
            }
        }
    }
    const u32 count = Dword(self);                              // 0x42ef64
    const u32 to = self + 4 + count * kQueueRecord;             // 0x42ef69
    SetDword(to, Dword(given));                                 // 0x42ef71
    SetDword(to + 4, Dword(given + 4));                         // 0x42ef75
    SetDword(to + 8, Dword(given + 8));                         // 0x42ef7b
    SetDword(to + 0xc, Dword(given + 0xc));                     // 0x42ef81
    const u32 added = Dword(self) + 1;                          // 0x42ef87
    SetDword(self, added);                                      // 0x42ef8a
    return S(added);
}

// 0x462910. The routes 1 .. 231 are looked at, tested at the loop's end (no marks for not entering it). Marks: 0, 1
// +0x141 above 1 (0x46292d); 2, 3 +0x142 is 0 (0x462935); 4, 5 +0x13c not the first city (0x46293d); 6, 7 +0x13e the
// second (0x462945); 8, 9 +0x13e not the first city (0x46294d); 10, 11 +0x13c the second (0x462951); 12, 13 more
// routes (0x46295f).
int __thiscall RouteFind(void *routes, int city_a, int city_b)
{
    const u32 self = Address(routes);
    u32 at = self + kRouteSize; // route 1
    for (u32 i = 1;;) {
        if (Byte(at + kRouteState) > 1) { // 0x462929
            Branch(0);
        }
        else {
            Branch(1);
            SetByte(at + kRouteOpen, 0); // 0x46292f
        }
        if (Byte(at + kRouteOpen) == 0) { // 0x462932
            Branch(2);
        }
        else {
            Branch(3);
            const s32 a = static_cast<s16>(Word(at + kRouteCityA)); // 0x462937
            bool found = false;
            if (a != city_a) { // 0x46293b
                Branch(4);
            }
            else {
                Branch(5);
                if (static_cast<s16>(Word(at + kRouteCityB)) == city_b) { // 0x46293f
                    Branch(7);
                    found = true;
                }
                else {
                    Branch(6);
                }
            }
            if (!found) {
                if (static_cast<s16>(Word(at + kRouteCityB)) != city_a) { // 0x462947
                    Branch(8);
                }
                else {
                    Branch(9);
                    if (a == city_b) { // 0x46294f
                        Branch(11);
                        found = true;
                    }
                    else {
                        Branch(10);
                    }
                }
            }
            if (found) {
                return S(self + i * kRouteSize); // 0x46296a
            }
        }
        ++i; // 0x462953
        at += kRouteSize;
        if (i <= kRouteLast) { // 0x462959
            Branch(12);
            continue;
        }
        Branch(13);
        return 0;
    }
}

// 0x46d3e0. The count is read once. Marks: 0, 1 no event given (0x46d3e6); 2, 3 nothing left to look at (0x46d3f5);
// 4, 5 an event of kind 4 (0x46d405); 6, 7 more events (0x46d40d).
int __thiscall EventNextKind4(void *events, const void *after)
{
    const u32 self = Address(events);
    s32 i;
    if (after == nullptr) { // 0x46d3e4
        Branch(0);
        i = 0;
    }
    else {
        Branch(1);
        i = static_cast<s16>(Word(Address(after))) + 1; // 0x46d3ec
    }
    const s32 count = S(Dword(self)); // 0x46d3f1
    if (i >= count) {                 // 0x46d3f3
        Branch(2);
        return 0;
    }
    Branch(3);
    for (;;) {
        if (Byte(EventAt(self, static_cast<u32>(i)) + 2) == 4) { // 0x46d402
            Branch(4);
            const u32 at = EventAt(self, static_cast<u32>(i));
            SetWord(at, static_cast<u16>(i)); // 0x46d421
            return S(at);
        }
        Branch(5);
        ++i; // 0x46d407
        if (i < count) { // 0x46d40b
            Branch(6);
            continue;
        }
        Branch(7);
        return 0;
    }
}

// 0x46d520. The count is read again for every event after the check before the loop. Marks: 0, 1 no event given (0x46d528); 2,
// 3 the next number not negative (0x46d52e); 4, 5 nothing left to look at (0x46d53f); 6, 7 an invasion (kind 2)
// (0x46d555); 8, 9 more events (0x46d55f); 10, 11 the flag 0 (0x46d567); 12, 13 from 0x8c on (0x46d56f).
int __thiscall InvasionEventNext(void *events, const void *after, int flag)
{
    const u32 self = Address(events);
    s32 start;
    if (after == nullptr) { // 0x46d525
        Branch(0);
        start = 0;
    }
    else {
        Branch(1);
        start = static_cast<s32>(static_cast<u32>(static_cast<s16>(Word(Address(after)))) + 1u); // 0x46d52a
        if (start < 0) { // 0x46d52e
            Branch(2);
            start = 0;
        }
        else {
            Branch(3);
        }
    }
    SetByte(kInvasionScan, 1); // 0x46d532
    s32 i = start;
    if (i >= S(Dword(self))) { // 0x46d539 .. 0x46d53f
        Branch(4);
    }
    else {
        Branch(5);
        for (;;) {
            const u32 at = EventAt(self, static_cast<u32>(i));
            SetWord(at, static_cast<u16>(i)); // 0x46d54c
            if (Byte(at + 2) == 2) {          // 0x46d550
                Branch(6);
                SetDword(kInvasionFound, static_cast<u32>(i)); // 0x46d58d
                return S(at);
            }
            Branch(7);
            ++i; // 0x46d559
            if (i < S(Dword(self))) { // 0x46d557, 0x46d55d
                Branch(8);
                continue;
            }
            Branch(9);
            break;
        }
    }
    if (static_cast<u8>(flag) == 0) { // 0x46d561
        Branch(10);
    }
    else {
        Branch(11);
        if (start >= S(kEventFallback)) { // 0x46d569
            Branch(12);
        }
        else {
            Branch(13);
            const u32 at = EventAt(self, kEventFallback);
            SetWord(at, static_cast<u16>(kEventFallback)); // 0x46d579
            SetDword(kInvasionFound, kEventFallback);      // 0x46d57e
            return S(at);
        }
    }
    SetDword(kInvasionFound, 0xffffffffu); // 0x46d5a1
    return 0;
}

using core::reimpl::Branches;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

// The 22 foreign cities (0x23c bytes from 0x8fbac0): the field each method writes, of whichever city it is given.
constexpr u32 kCities = 0x8fbac0, kCitySize = 0x23c, kCityCount = 22;
const Region kFavorWrites[] = {{kCities + kCityFavor, 4, kCitySize, kCityCount}};
const Region kValueSubWrites[] = {{kCities + kCityValue1f0, 4, kCitySize, kCityCount}};
const Region kValueMoveWrites[] = {{kCities + kCityValue1e8, 4, kCitySize, kCityCount},
                                   {kCities + kCityValue1f0, 4, kCitySize, kCityCount}};
// The queue: its count and its 2,000 records (0x7796d0 .. 0x7813d3). A count above 2,000, which the game never
// writes, would write past it, as the original would.
constexpr u32 kQueue = 0x7796d0;
const Region kQueueWrites[] = {{kQueue, 4 + kQueueFull * kQueueRecord}};
// +0x142 of the routes 1 .. 231.
constexpr u32 kRoutes = 0x9034f8;
const Region kRouteWrites[] = {{kRoutes + kRouteSize + kRouteOpen, 1, kRouteSize, kRouteLast}};
// +0 of the 150 events (from 0x9173f4; the count at 0x9173f0, which the game keeps at 150 or below), and the two
// values of the invasions' scan.
constexpr u32 kEvents = 0x9173f0, kEventCount = 150;
const Region kKind4Writes[] = {{kEvents + kEventNumber, 2, kEventSize, kEventCount}};
const Region kInvasionWrites[] = {
    {kEvents + kEventNumber, 2, kEventSize, kEventCount}, {kInvasionScan, 1}, {kInvasionFound, 4}};

} // namespace

const Replaced kCityAddFavor{"city_add_favor", 0x42ced0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x91, 0x64, 0x01},
                             Thiscall(1), Stateful(&CityAddFavor, kFavorWrites), Branches(4)};
const Replaced kCityFavorDrift{"city_favor_drift", 0x42d850, {0x8b, 0x81, 0x64, 0x01, 0x00, 0x00, 0x83, 0xf8},
                               Thiscall(0), Stateful(&CityFavorDrift, kFavorWrites), Branches(4)};
const Replaced kCityValueSub{"city_value_sub", 0x42da80, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x91, 0xf0, 0x01},
                             Thiscall(1), Stateful(&CityValueSub, kValueSubWrites), Branches(0)};
const Replaced kCityValueMove{"city_value_move", 0x42daa0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x91, 0xf0, 0x01},
                              Thiscall(1), Stateful(&CityValueMove, kValueMoveWrites), Branches(0)};
const Replaced kQueuedRecordsAdd{"queued_add", 0x42eec0, {0x51, 0x8b, 0x01, 0x53, 0x56, 0x3d, 0xd0, 0x07},
                                 Thiscall(1), Stateful(&QueuedRecordsAdd, kQueueWrites), Branches(16)};
const Replaced kRouteFind{"route_find", 0x462910, {0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x8b, 0xe9}, Thiscall(2),
                          Stateful(&RouteFind, kRouteWrites), Branches(14)};
const Replaced kEventNextKind4{"event_next_kind4", 0x46d3e0, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x75, 0x04},
                               Thiscall(1), Stateful(&EventNextKind4, kKind4Writes), Branches(8)};
const Replaced kInvasionEventNext{"invasion_next", 0x46d520, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x85, 0xc0, 0x56},
                                  Thiscall(2), Stateful(&InvasionEventNext, kInvasionWrites), Branches(14)};

} // namespace zeus::reimpl
