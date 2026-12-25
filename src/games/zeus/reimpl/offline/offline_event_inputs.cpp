// The offline comparison's inputs for the events' methods and the adventure's monuments (offline_event_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states are built for what each function tells apart: the one event that qualifies as the last in use,
// a journey found only as the last route or only the other way round, every kind of event with every state of its city.
// On a snapshot half of the inputs leave the game's state as it is; for the others a few records are filled the same
// way and put back after the comparison.
#include "games/zeus/reimpl/offline/offline_event_inputs.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kList = 0x9173f0, kEvents = 0x9173f4, kEventSize = 0x7c;
constexpr DWORD kCities = 0x8fbac0, kCitySize = 0x23c, kPlayerCache = 0x903128;
constexpr DWORD kRoutes = 0x9034f8, kRouteSize = 0x144;
constexpr DWORD kStartYear = 0x902928, kYear = 0x91ec04, kMonth = 0x91ec08;
constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kHighest = 0x91ebf8;
constexpr DWORD kAdventure = 0xffa450, kSlots = 0xffa534, kSlotSize = 12, kLengths = 0xfe5a58;
constexpr DWORD kFound = 0xfe428c, kNotFound = 0xfe32ec;
constexpr int kEventsAll = 150, kCitiesAll = 22, kRoutesAll = 232, kSlotsAll = 6, kLastBuilding = 3999;
constexpr int kFirstMonument = 0x64, kLastMonument = 0x72;

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
// Any number, each size as likely, either sign.
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
}
// 0 .. n - 1: even, or by size (the game's range is checked size by size).
int Index(Feed &f, int n)
{
    if (f.Rnd(0, 1) == 0) {
        return f.Rnd(0, n - 1);
    }
    int bits = 0;
    while ((1 << bits) < n) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    const int v = k == 0 ? 0 : f.Rnd(1 << (k - 1), (1 << k) - 1);
    return v < n ? v : n - 1;
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}
template <typename V> void Set(Feed &f, DWORD address, V v) // written and committed
{
    Put<V>(f, address, v);
    f.Commit(address, sizeof v);
}
void Byte(Feed &f, DWORD address, int v) { Put<u8>(f, address, static_cast<u8>(v)); }
void Word(Feed &f, DWORD address, int v) { Put<s16>(f, address, static_cast<s16>(v)); }
void Noise(Feed &f, DWORD address, DWORD size)
{
    u8 *p = f.At<u8>(address);
    for (DWORD i = 0; i < size; ++i) {
        p[i] = static_cast<u8>(f.Bits());
    }
}
DWORD EventAt(int i) { return kEvents + static_cast<DWORD>(i) * kEventSize; }
DWORD CityAt(int i) { return kCities + static_cast<DWORD>(i) * kCitySize; }
DWORD RouteAt(int i) { return kRoutes + static_cast<DWORD>(i) * kRouteSize; }
DWORD BuildingAt(int i) { return kBuildings + static_cast<DWORD>(i) * kBuildingSize; }
DWORD SlotAt(int i) { return kSlots + static_cast<DWORD>(i) * kSlotSize; }

// Bytes of the state as they were, to put back after a comparison on a snapshot.
class Kept {
public:
    explicit Kept(Feed &f) : f_(f) {}
    void Keep(DWORD address, DWORD n) { at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}}); }
    void Back()
    {
        for (auto i = at_.rbegin(); i != at_.rend(); ++i) {
            std::memcpy(f_.At<u8>(i->address), i->bytes.data(), i->bytes.size());
            f_.Commit(i->address, static_cast<DWORD>(i->bytes.size()));
        }
        at_.clear();
    }

private:
    struct Part {
        DWORD address;
        std::vector<u8> bytes;
    };
    Feed &f_;
    std::vector<Part> at_;
};

// --- the search for the next request (0x46d480)

// The kinds 1 and 0x1e with +0x32 not 0 qualify (0x477d20, 0x46d4b0). Often the only one is the last event in use, or
// the first one past it, which must not be found. An event's own number is written when it is found (0x46d4d3), so
// many hold another one before; none is below -1, where the search would begin before the table (its callers give only
// 0 or an event it has just numbered).
void Requests(Feed &f)
{
    const int count = Choose(f, {150, 150, 0, 1, 2, -1, -150, 140, 141, f.Rnd(1, 150), f.Rnd(1, 20)});
    const int mode = f.Rnd(0, 5); // 0: none, 1: the last in use, 2: the one after it, 3 .. 5: some
    for (int i = 0; i < kEventsAll; ++i) {
        const DWORD e = EventAt(i);
        Noise(f, e, kEventSize);
        Word(f, e, Choose(f, {i, i, -1, f.Rnd(-1, 149)}));
        const bool good = mode == 1 ? i == count - 1 : mode == 2 ? i == count : mode >= 3 && f.Rnd(0, 7 * (mode - 2)) == 0;
        if (good) {
            Byte(f, e + 2, f.Rnd(0, 1) ? 1 : 0x1e);
            Byte(f, e + 0x32, Choose(f, {1, 1, 0x80, 255}));
        }
        else if (f.Rnd(0, 1)) { // the kind is one of the two, the byte is 0 (the ones beside it are not)
            Byte(f, e + 2, f.Rnd(0, 1) ? 1 : 0x1e);
            Byte(f, e + 0x31, f.Rnd(1, 255));
            Byte(f, e + 0x32, 0);
            Byte(f, e + 0x33, f.Rnd(1, 255));
        }
        else {
            Byte(f, e + 2, Choose(f, {0, 2, 3, 0x1d, 0x1f, 0x81, 0x9e, 4}));
            Byte(f, e + 0x32, Choose(f, {1, 255}));
        }
    }
    Put<s32>(f, kList, count);
    f.Commit(kList, 4 + kEventSize * kEventsAll);
}
s32 RequestBefore(Feed &f)
{
    if (f.Rnd(0, 3) == 0) {
        return 0;
    }
    const DWORD e = EventAt(Index(f, kEventsAll));
    return Get<s16>(f, e) < -1 ? 0 : static_cast<s32>(e);
}

// --- the event's city (0x46e160) and its state (0x42cf10)

// The city's kind (+2) and +0xd4 for which 0x42cf10 gives want, 0 .. 7. For 2 there are three ways; in the last the
// function stores 1 in +0xd4 (0x42cf32), which held another value.
void CityState(Feed &f, int city, int want)
{
    const DWORD c = CityAt(city);
    int kind = 0;
    s32 state = Choose(f, {0, 1, 2, 3, -1, BySize(f)});
    switch (want) {
    case 0: kind = 2; state = 0; break;
    case 1: kind = 2; state = 2; break;
    case 2:
        kind = f.Rnd(1, 2);
        state = 1;
        if (kind == 2 && f.Rnd(0, 1)) {
            state = Choose(f, {3, 4, -1, 0x100, 0x102, 0x10000, static_cast<int>(f.Bits() | 0x80000000u)});
        }
        break;
    case 3: kind = 3; break;
    case 4: kind = 1; state = Choose(f, {0, 2, 3, -1, 0x101, BySize(f)}); state = state == 1 ? 0 : state; break;
    case 5: kind = 0; break;
    case 6: kind = 4; break;
    default: kind = Choose(f, {5, 6, 7, 0x82, 255}); break;
    }
    Byte(f, c + 2, kind);
    f.Commit(c + 2, 1);
    Set<s32>(f, c + 0xd4, state);
}
int NoCity(Feed &f) { return Choose(f, {-1, 22, 23, 0x105, -32768, 32767, -22}); }

// The event's city with the state want (8: no city). The event of kind 2 names it at +0x58, the others at +0x1c; the
// other of the two names another one, with a state of its own.
void EventCity(Feed &f, DWORD e, int want)
{
    const int city = Choose(f, {0, 21, f.Rnd(0, 21), f.Rnd(0, 21), f.Rnd(0, 21)});
    const int other = f.Rnd(0, 3) ? (city + f.Rnd(1, 21)) % kCitiesAll : NoCity(f);
    if (other >= 0 && other < kCitiesAll) {
        CityState(f, other, f.Rnd(0, 7));
    }
    if (want < 8) {
        CityState(f, city, want);
    }
    const int named = want < 8 ? city : NoCity(f);
    const bool second = Get<u8>(f, e + 2) == 2;
    Word(f, e + (second ? 0x58 : 0x1c), named);
    Word(f, e + (second ? 0x1c : 0x58), other);
}

// The kinds of an event the callees tell apart: 2 on its own; with a city by the table at 0x632710 (+0 not 0 and +1 0:
// 1, 4, 0x13, 0x1f ...) and without (0, 3, 5, 0xf, 0x18; what follows the table's 0x27 too).
int AnyKind(Feed &f)
{
    return Choose(f, {1, 1, 1, 2, 2, 0x13, 0x1f, 0x1e, 4, 0, 3, 5, 0xf, 0x18, f.Rnd(0, 0x27), f.Rnd(0, 255)});
}

// The kind and +0x60 for the two message lookups: every entry of their tables (0x475f6c, 0x476008, 0x4760a8, 0x476104;
// 0x4765a0, 0x47663c) and the numbers past each table's end.
void MessageKind(Feed &f, DWORD e, bool title)
{
    int kind = 1, sub = f.Rnd(0, 10);
    const int part = f.Rnd(0, 19);
    if (part < 10) {
        sub = f.Rnd(0, 19) ? sub : Choose(f, {0x80, 255, 11});
    }
    else if (part < 14 && title) {
        kind = 0x13;
        sub = Choose(f, {f.Rnd(0, 0x17), f.Rnd(0, 0x17), f.Rnd(0, 0x17), 0xd, 0x16, 0x17, 255});
    }
    else if (part < 16 && title) {
        kind = 0x1f;
        sub = Choose(f, {f.Rnd(0, 9), f.Rnd(0, 9), f.Rnd(0, 9), f.Rnd(0, 9), 9, 10, 255});
    }
    else if (part < 17 && title) {
        kind = 0x14;
        sub = Choose(f, {0, 0, 1, 255});
    }
    else if (part < 17) {
        kind = Choose(f, {2, 0x17, 0x1d, 0x1e});
    }
    else {
        kind = f.Rnd(0, 4) ? f.Rnd(0, 0x28) : Choose(f, {0x27, 0x28, 0, 255});
        sub = f.Rnd(0, 255);
    }
    Byte(f, e + 2, kind);
    Byte(f, e + 0x60, sub);
    Byte(f, e + 0x36, Choose(f, {f.Rnd(0, 0xd), f.Rnd(0, 0xd), f.Rnd(0, 0xf), 0x80, 255}));
}

// An event for the attitude and the message lookups, its record committed.
void AttitudeEvent(Feed &f, DWORD e, EventInput which)
{
    Noise(f, e, kEventSize);
    if (which == kEventAttitude) {
        Byte(f, e + 2, AnyKind(f));
    }
    else {
        MessageKind(f, e, which == kEventMessageTitle);
    }
    EventCity(f, e, f.Rnd(0, 8));
    f.Commit(e, kEventSize);
}

// --- the date

// Years from the scenario's first one on; the years are a signed word and a dword, the month a dword (0x472000).
void Date(Feed &f)
{
    const int start = Choose(f, {-1200, -700, 0, 100});
    Set<s16>(f, kStartYear, static_cast<s16>(start));
    Put<s32>(f, kYear, start + f.Rnd(0, 9));
    Put<s32>(f, kMonth, Choose(f, {f.Rnd(0, 11), f.Rnd(0, 11), f.Rnd(0, 11), -2, 0x105}));
    f.Commit(kYear, 8);
}

// --- the journey (0x46d950)

// The player's city as 0x4621e0 finds it: the remembered one when it is in use (+0) and the player's (+2 is 0), else
// the first such, else -1. (It only reads.)
int PlayerNow(Feed &f)
{
    const auto player = [&f](int c) { return Get<u8>(f, CityAt(c)) != 0 && Get<u8>(f, CityAt(c) + 2) == 0; };
    const s32 cached = Get<s32>(f, kPlayerCache);
    if (cached >= 0 && cached < kCitiesAll && player(cached)) {
        return cached;
    }
    for (int c = 0; c < kCitiesAll; ++c) {
        if (player(c)) {
            return c;
        }
    }
    return -1;
}
// The cities with the player's remembered, to be found (the first, the last, one of two), or missing. The remembered
// number is always 0 .. 21: only 0x4621e0 writes it, and it does not check it.
void Player(Feed &f)
{
    for (int c = 0; c < kCitiesAll; ++c) {
        const bool closed = f.Rnd(0, 3) == 0; // not in use, but otherwise the player's
        Byte(f, CityAt(c), closed ? 0 : Choose(f, {1, 1, 0x80, f.Rnd(1, 255)}));
        Byte(f, CityAt(c) + 2, closed ? 0 : Choose(f, {1, 2, 3, 4, 0x80}));
        Byte(f, CityAt(c) + 4, f.Rnd(0, 21));
    }
    const auto open = [&f](int c) {
        Byte(f, CityAt(c), Choose(f, {1, 1, 0x80}));
        Byte(f, CityAt(c) + 2, 0);
    };
    s32 cached = f.Rnd(0, 21);
    const int at = Choose(f, {0, 21, f.Rnd(0, 21), f.Rnd(0, 21)});
    switch (f.Rnd(0, 5)) {
    case 0: open(cached); break;
    case 1: // two of them: the remembered one counts, though another comes first
        cached = f.Rnd(1, 21);
        open(cached);
        open(f.Rnd(0, cached - 1));
        break;
    case 2:
    case 3: open(at); break;
    case 4:
        open(at);
        open(f.Rnd(at, 21));
        break;
    default: break; // none
    }
    f.Commit(kCities, kCitySize * kCitiesAll);
    Set<s32>(f, kPlayerCache, cached);
}

// A route that is not one of the event's: mostly between numbers no event here names, at times between two cities.
void OtherRoute(Feed &f, int r)
{
    const DWORD at = RouteAt(r);
    const bool cities = f.Rnd(0, 7) == 0;
    Noise(f, at, kRouteSize);
    Word(f, at + 0x13c, cities ? f.Rnd(0, 21) : f.Rnd(1000, 30000));
    Word(f, at + 0x13e, cities ? f.Rnd(0, 21) : Choose(f, {f.Rnd(1000, 30000), f.Rnd(0, 21)}));
    Byte(f, at + 0x141, Choose(f, {0, 1, 2, 3, 255, f.Rnd(0, 255)}));
    Byte(f, at + 0x142, Choose(f, {0, 1, 0x80, f.Rnd(0, 255)}));
}
// A route between the two, either way round. Its time is the byte +0 times +0x134, divided by 200, at least 2: both
// sides of a whole month and of 2 months, below 0, and products that do not fit.
void RouteBetween(Feed &f, int r, int a, int b, bool usable)
{
    const DWORD at = RouteAt(r);
    const bool turned = f.Rnd(0, 1) != 0;
    Noise(f, at, kRouteSize);
    int factor = f.Rnd(1, 255);
    s32 length = Choose(f, {f.Rnd(3, 60), f.Rnd(3, 60), f.Rnd(-60, 60), BySize(f)});
    if (f.Rnd(0, 2)) {
        factor = Choose(f, {100, 200, 1, 199, 255});
        length = factor == 1 ? Choose(f, {399, 400, 599, 600, 601, 2000}) : f.Rnd(2, 40);
    }
    Byte(f, at, factor);
    Put<s32>(f, at + 0x134, length);
    Word(f, at + 0x13c, turned ? b : a);
    Word(f, at + 0x13e, turned ? a : b);
    Byte(f, at + 0x141, usable ? Choose(f, {2, 2, 3, 0x80, 255}) : Choose(f, {0, 1, 1}));
    Byte(f, at + 0x142, Choose(f, {1, 1, 0x80, f.Rnd(1, 255)}));
    if (usable && f.Rnd(0, 15) == 0) {
        Byte(f, at + 0x142, 0);
    }
}
// The journey's length as the state gives it: which route 0x462910 finds and 0x4625a0 of it. Only for the date, so
// that the months left fall around 1; the comparison does not look at it.
s32 JourneyNow(Feed &f, DWORD e)
{
    const int kind = Get<u8>(f, e + 2);
    const DWORD row = 0x632710 + static_cast<DWORD>(kind) * 20;
    if (kind != 2 && (Get<u8>(f, row) == 0 || Get<u8>(f, row + 1) != 0)) {
        return 0;
    }
    const int city = kind == 1 && Get<u8>(f, e + 0x60) == 2 ? Get<u8>(f, e + 0x6f) : Get<s16>(f, e + 0x1c);
    const int player = PlayerNow(f);
    for (int r = 1; r < kRoutesAll; ++r) {
        const DWORD at = RouteAt(r);
        const int a = Get<s16>(f, at + 0x13c), b = Get<s16>(f, at + 0x13e);
        if (Get<u8>(f, at + 0x141) > 1 && Get<u8>(f, at + 0x142) != 0 &&
            ((a == city && b == player) || (b == city && a == player))) {
            const s32 time = static_cast<s32>(Get<u32>(f, at + 0x134) * Get<u8>(f, at)) / 200;
            return time < 2 ? 2 : time;
        }
    }
    return 0;
}

// The event of a journey: of kind 1 with +0x60 2 its city is the byte +0x6f, of any other the word +0x1c, and the two
// have routes of their own, so that taking the wrong one shows. The numbers are only compared with the routes': some
// are no city (a byte above 0x7f, a word below 0).
struct Journey {
    int word, byte;
};
Journey JourneyEvent(Feed &f, DWORD e)
{
    Noise(f, e, kEventSize);
    Byte(f, e + 2, Choose(f, {1, 1, 1, 1, 2, 2, 2, AnyKind(f)}));
    Byte(f, e + 0x60, Choose(f, {2, 2, 2, 0, 1, 3, 0x82, f.Rnd(0, 255)}));
    const Journey j{Choose(f, {f.Rnd(0, 21), f.Rnd(0, 21), f.Rnd(0, 21), 0, 200, 0x103, -1, -300}),
                    Choose(f, {f.Rnd(0, 21), f.Rnd(0, 21), 0, f.Rnd(0x80, 0xff)})};
    Word(f, e + 0x1c, j.word);
    Byte(f, e + 0x6f, j.byte);
    f.Commit(e, kEventSize);
    return j;
}
void Routes(Feed &f)
{
    for (int r = 0; r < kRoutesAll; ++r) {
        OtherRoute(f, r);
    }
    f.Commit(kRoutes, kRouteSize * kRoutesAll);
}
// The two routes of the event, at places from the first the search looks at (1) to the last (231), at times at 0,
// which it does not look at; often a closed one between the same two before it, whose +0x142 the search clears.
void EventRoutes(Feed &f, const Journey &j, std::vector<int> &used)
{
    const auto done = [&f, &used](int r) {
        f.Commit(RouteAt(r), kRouteSize);
        used.push_back(r);
    };
    for (int r : used) {
        OtherRoute(f, r);
        f.Commit(RouteAt(r), kRouteSize);
    }
    used.clear();
    const int player = PlayerNow(f);
    for (int city : {j.word, j.byte}) {
        if (f.Rnd(0, 7) == 0) {
            continue; // no journey
        }
        const int r = Choose(f, {1, 231, 231, f.Rnd(1, 231), f.Rnd(1, 231), f.Rnd(1, 231), f.Rnd(1, 231), 0});
        if (r > 1 && f.Rnd(0, 2) == 0) {
            const int closed = f.Rnd(1, r - 1);
            RouteBetween(f, closed, city, player, false);
            done(closed);
        }
        RouteBetween(f, r, city, player, true);
        done(r);
    }
}

// The event's date so that the months to the warning (0x46ea9b .. 0x46eab0) come out around 1, at times far from it:
// months left - the byte +0x61 - the journey (12 without one) + 6.
void WarnDate(Feed &f, DWORD e)
{
    const int year = Get<s32>(f, kYear) - Get<s16>(f, kStartYear);
    const int in = f.Rnd(0, 7) ? year + f.Rnd(-3, 9) : f.Rnd(-600, 600);
    Word(f, e + 0x14, in);
    const int day = Get<u8>(f, e + 3), before = Choose(f, {0, 1, 6, f.Rnd(0, 24), f.Rnd(0x80, 0xff)});
    Byte(f, e + 0x61, before);
    const s32 journey = JourneyNow(f, e);
    const std::int64_t want = Choose(f, {1, 1, 0, 0, 2, 2, 3, -1, f.Rnd(-40, 40), f.Rnd(3, 90)});
    const std::int64_t months =
        want - 6 + (journey > 0 ? journey : 12) + before - ((static_cast<std::int64_t>(in) - year) * 12 + day - Get<s32>(f, kMonth));
    const bool fits = months >= -32768 && months <= 32767;
    Word(f, e + 0x2c, fits ? static_cast<int>(months) : f.Rnd(-600, 600));
    f.Commit(e, kEventSize);
}

// --- the message (0x474500)

// The event's other event (+0x34): the special number 0x8c, the ones around the count of events, below 0. The bytes the
// message takes from the event differ from one another, so that a wrong one shows.
void MessageEvent(Feed &f, DWORD e, bool synthetic)
{
    Noise(f, e, kEventSize);
    s32 count = Get<s32>(f, kList);
    if (synthetic) {
        count = Choose(f, {150, 150, 140, 139, 141, 1, 0, -1, f.Rnd(1, 150)});
        Set<s32>(f, kList, count);
    }
    Byte(f, e + 2, AnyKind(f));
    Byte(f, e + 0x60, Choose(f, {7, 7, 6, 8, 0, 0x87, f.Rnd(0, 255)}));
    if (f.Rnd(0, 3) == 0) { // the kind of request with a good of its own (0x469420)
        Byte(f, e + 2, 1);
        Byte(f, e + 0x60, 7);
    }
    EventCity(f, e, f.Rnd(0, 8));
    Word(f, e + 0x14, f.Rnd(0, 3) ? f.Rnd(-3, 9) : static_cast<int>(f.Bits()));
    Word(f, e + 0x2c, f.Rnd(0, 3) ? f.Rnd(-2, 40) : static_cast<int>(f.Bits()));
    Word(f, e + 0x34, Choose(f, {0x8c, 0x8c, count - 1, count - 1, count, 0, 0, -1, -32768, 0x8b, 0x8d, f.Rnd(0, 149)}));
    Byte(f, e + 0x63, Choose(f, {0, 0, 1, 0x80, f.Rnd(1, 255)}));
    Word(f, e + 0x64, Choose(f, {0, 0, 1, -1, -1, -32768, 32767, 0x80, f.Rnd(-32768, 32767)}));
    f.Commit(e, kEventSize);
}

// --- the adventure's monuments (0x525ef0, 0x5875a0)

// The six: a kind and a level, the third dword not read. Only the kinds 0x6b .. 0x6d go by the level too (0x587660,
// 0x587606); the others by the kind alone. Kinds come twice (the first one that fits counts), some are not a
// word's value or lie below 0, some levels are more than a byte.
void Slots(Feed &f)
{
    for (int j = 0; j < kSlotsAll; ++j) {
        const s32 before = j ? Get<s32>(f, SlotAt(f.Rnd(0, j - 1))) : kFirstMonument;
        Put<s32>(f, SlotAt(j), Choose(f, {f.Rnd(kFirstMonument, kLastMonument), f.Rnd(kFirstMonument, kLastMonument),
                                          f.Rnd(kFirstMonument, kLastMonument), f.Rnd(0x6a, 0x6e), f.Rnd(0x6a, 0x6e),
                                          before, before, Choose(f, {-1, -5, 0, 0x10064, 0x1006b, 0x63, 0x73, 300})}));
        Put<s32>(f, SlotAt(j) + 4, Choose(f, {0, 1, 2, 3, f.Rnd(0, 4), f.Rnd(0x80, 0xff), -1, 0x101, BySize(f)}));
        Put<u32>(f, SlotAt(j) + 8, f.Bits());
    }
    f.Commit(kSlots, kSlotSize * kSlotsAll);
}
// A building of one of the six kinds, mostly with its level, or of a kind around the range 0x64 .. 0x72.
void Monument(Feed &f, int b)
{
    const DWORD at = BuildingAt(b), slot = SlotAt(Choose(f, {f.Rnd(0, 5), f.Rnd(0, 5), 5, 0}));
    Byte(f, at, Choose(f, {1, 1, 1, 1, 1, 0, 2, 0x80}));
    Word(f, at + 0x10, f.Rnd(0, 3) ? Get<s32>(f, slot)
                                   : Choose(f, {0x63, 0x64, 0x72, 0x73, f.Rnd(0x64, 0x72), 0x164, -5, f.Rnd(0, 250)}));
    Byte(f, at + 0xb3, f.Rnd(0, 255));
    Byte(f, at + 0xb4, f.Rnd(0, 3) ? Get<s32>(f, slot + 4) : f.Rnd(0, 255));
    Byte(f, at + 0xb5, f.Rnd(0, 255));
}
// What the search clears and stores into, and the dwords beside: none of them 0, so that a clear left out shows.
void ResultNoise(Feed &f)
{
    for (DWORD a : {kNotFound - 4, kNotFound, kNotFound + 4}) {
        Set<u32>(f, a, f.Bits() | 0x10000u);
    }
    for (DWORD a = kFound - 4; a <= kFound + 24; a += 4) {
        Set<u32>(f, a, f.Bits() | 0x10000u);
    }
}
// How many places of the building table each kind takes. Never below 1 for the kinds the search asks about: with 0 it
// stays on the same building for ever (0x525f59), and the game's table has none.
void Lengths(Feed &f)
{
    for (int kind = kFirstMonument - 1; kind <= kLastMonument + 1; ++kind) {
        Set<s32>(f, kLengths + static_cast<DWORD>(kind) * 4, Choose(f, {1, 1, 2, 3, 4, 7}));
    }
}
// The buildings up to the highest in use and a few past it: mostly a few tens, none at all, below 0, now and then the
// whole table. The first (0, where the search begins) and the last are mostly monuments; those between often stand
// where a longer one before makes the search step over them.
void Sites(Feed &f, int i)
{
    Slots(f);
    Lengths(f);
    const int highest = i % 60 == 59 ? kLastBuilding
                                     : Choose(f, {f.Rnd(1, 60), f.Rnd(1, 60), f.Rnd(1, 8), f.Rnd(1, 8), 0, -1, -1000});
    const int last = highest < 0 ? 4 : highest + 4 > kLastBuilding ? kLastBuilding : highest + 4;
    const int one = f.Rnd(0, 3); // 1 in how many is a monument, about
    for (int b = 0; b <= last; ++b) {
        Monument(f, b);
        if (f.Rnd(0, 3 * one) && b != 0 && b != highest) {
            Word(f, BuildingAt(b) + 0x10, Choose(f, {1, 0x63, 0x73, f.Rnd(0, 0x63)}));
        }
    }
    f.Commit(kBuildings, static_cast<DWORD>(last + 1) * kBuildingSize);
    Set<s32>(f, kHighest, highest);
    ResultNoise(f);
}

// --- the inputs

void Base(Feed &f) // the records the synthetic states then change in part
{
    Noise(f, kList, 4 + kEventSize * kEventsAll);
    Put<s32>(f, kList, kEventsAll);
    for (int i = 0; i < kEventsAll; ++i) {
        Word(f, EventAt(i), i); // a number of its own, as the end values fed afterwards may start a search from it
    }
    f.Commit(kList, 4 + kEventSize * kEventsAll);
    Noise(f, kCities, kCitySize * kCitiesAll);
    f.Commit(kCities, kCitySize * kCitiesAll);
    for (int c = 0; c < kCitiesAll; ++c) {
        CityState(f, c, f.Rnd(0, 7));
    }
}
int AnyMonumentKind(Feed &f)
{
    return Choose(f, {0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6b, 0x6c, 0x6d, f.Rnd(0x60, 0x74), 0, -1, 0x16b, 0x1006c,
                      static_cast<int>(0xffffff6cu), BySize(f)});
}

int Calls(EventInput which)
{
    switch (which) {
    case kEventDefaults: return 200;
    case kEventMessageTitle: return 12000; // its tables have over a hundred entries between them
    case kEventMessageFirst: return 5000;
    case kEventMonuments: return 1200;
    default: return 3000;
    }
}

} // namespace

void EventBytesFill(Feed &f, DWORD address, DWORD size)
{
    for (DWORD o = 0; o < size; ++o) {
        Byte(f, address + o, f.Rnd(0x11, 0xfe)); // not one of the defaults: 0, 1, 2, 5, 8, 10 and 0xff
    }
}

void MonumentRecordFill(Feed &f, DWORD address, DWORD size)
{
    Noise(f, address, size);
    Put<s32>(f, address, AnyMonumentKind(f));
}

void EventSynthetic(Feed &f, EventInput which)
{
    std::vector<int> used; // the routes that are an event's
    const bool events = which != kEventDefaults && which < kEventMonuments;
    for (int i = 0; i < Calls(which) * f.Scale(); ++i) {
        if (events && i % 500 == 0) {
            Base(f);
            used.clear();
        }
        Input in;
        const DWORD e = EventAt(Index(f, kEventsAll));
        in.self = e;
        switch (which) {
        case kEventDefaults: f.Buffers(in); break;
        case kEventNextRequest:
            if (i % 4 == 0) {
                Requests(f);
            }
            in.self = kList;
            in.args[0] = RequestBefore(f);
            break;
        case kEventTravel:
        case kEventWarn: {
            if (i % 100 == 0) {
                Routes(f);
                used.clear();
            }
            Player(f);
            EventRoutes(f, JourneyEvent(f, e), used);
            if (which == kEventWarn) {
                Date(f);
                WarnDate(f, e);
            }
            break;
        }
        case kEventAttitude:
        case kEventMessageTitle:
        case kEventMessageFirst: AttitudeEvent(f, e, which); break;
        case kEventFillMessage:
            Date(f);
            MessageEvent(f, e, true);
            for (int c = 0; c < kCitiesAll; ++c) {
                Set<u8>(f, CityAt(c) + 4, static_cast<u8>(f.Rnd(1, 255)));
            }
            f.Buffers(in);
            break;
        case kEventMonuments:
            Sites(f, i);
            in.self = 0;
            break;
        case kEventMonumentSlot: {
            const int b = Index(f, kLastBuilding + 1);
            Slots(f);
            Monument(f, b);
            f.Commit(BuildingAt(b), kBuildingSize);
            in.self = kAdventure;
            in.args[0] = b;
            break;
        }
        case kEventMonumentKind: f.Buffers(in); break;
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}

// On a snapshot: every other input the state as it is, the others with an event (and what it names) or a building
// changed, all of it put back.
void EventReal(Feed &f, EventInput which)
{
    Kept kept(f);
    const s32 inUse = Get<s32>(f, kList), highest = Get<s32>(f, kHighest);
    const int events = inUse < 1 ? 1 : inUse > kEventsAll ? kEventsAll : inUse;
    const int last = highest < 0 ? 0 : highest > kLastBuilding ? kLastBuilding : highest;
    const int count = which == kEventMonuments ? 60 : 400;
    for (int i = 0; i < count * f.Scale(); ++i) {
        const bool change = i % 2 != 0;
        Input in;
        const int number = f.Rnd(0, 3) ? f.Rnd(0, events - 1) : Index(f, kEventsAll);
        const DWORD e = EventAt(number);
        in.self = e;
        switch (which) {
        case kEventDefaults:
        case kEventMonumentKind: {
            f.Buffers(in);
            if (change) { // one of the game's own records
                const DWORD from = which == kEventDefaults ? e : SlotAt(f.Rnd(0, kSlotsAll - 1));
                const DWORD size = which == kEventDefaults ? kEventSize : kSlotSize;
                std::memcpy(f.At<u8>(in.self), f.At<u8>(from), size);
                f.Commit(in.self, size);
            }
            break;
        }
        case kEventNextRequest:
            if (change) {
                kept.Keep(e, kEventSize);
                Byte(f, e + 2, f.Rnd(0, 1) ? 1 : 0x1e);
                Byte(f, e + 0x32, Choose(f, {0, 1, 0x80}));
                f.Commit(e, kEventSize);
            }
            in.self = kList;
            in.args[0] = RequestBefore(f);
            break;
        case kEventTravel:
        case kEventWarn:
            if (change) { // a city that one of the game's routes leads to
                kept.Keep(e, kEventSize);
                const DWORD route = RouteAt(f.Rnd(1, kRoutesAll - 1));
                const int player = PlayerNow(f), a = Get<s16>(f, route + 0x13c), b = Get<s16>(f, route + 0x13e);
                const int city = Choose(f, {a == player ? b : a, a == player ? b : a, f.Rnd(0, 21)});
                Byte(f, e + 2, Choose(f, {1, 1, 2, AnyKind(f)}));
                Byte(f, e + 0x60, Choose(f, {2, 2, 0, f.Rnd(0, 9)}));
                Word(f, e + 0x1c, f.Rnd(0, 2) ? city : f.Rnd(-1, 22));
                Byte(f, e + 0x6f, f.Rnd(0, 2) ? city : f.Rnd(0, 255));
                f.Commit(e, kEventSize);
                if (which == kEventWarn) {
                    WarnDate(f, e);
                }
            }
            break;
        case kEventAttitude:
        case kEventMessageTitle:
        case kEventMessageFirst:
            if (change) {
                kept.Keep(e, kEventSize);
                kept.Keep(kCities, kCitySize * kCitiesAll);
                AttitudeEvent(f, e, which);
            }
            break;
        case kEventFillMessage:
            if (change) {
                kept.Keep(e, kEventSize);
                kept.Keep(kCities, kCitySize * kCitiesAll);
                MessageEvent(f, e, false);
            }
            f.Buffers(in);
            break;
        case kEventMonuments:
            in.self = 0;
            if (change) {
                const int b = f.Rnd(0, last);
                const DWORD lengths = kLengths + kFirstMonument * 4;
                kept.Keep(kSlots, kSlotSize * kSlotsAll);
                kept.Keep(lengths, (kLastMonument - kFirstMonument + 1) * 4);
                kept.Keep(BuildingAt(b), kBuildingSize);
                kept.Keep(kHighest, 4);
                kept.Keep(kNotFound - 4, 12);
                kept.Keep(kFound - 4, 32);
                Slots(f);
                for (DWORD k = 0; k <= kLastMonument - kFirstMonument; ++k) { // (a length of 0: Lengths)
                    if (Get<s32>(f, lengths + k * 4) < 1) {
                        Set<s32>(f, lengths + k * 4, 1);
                    }
                }
                Monument(f, b);
                f.Commit(BuildingAt(b), kBuildingSize);
                Set<s32>(f, kHighest, Choose(f, {last, b, b, f.Rnd(-1, last)}));
                ResultNoise(f);
            }
            break;
        case kEventMonumentSlot: {
            int b = f.Rnd(0, 2) ? f.Rnd(0, last) : Index(f, kLastBuilding + 1);
            if (change) {
                kept.Keep(kSlots, kSlotSize * kSlotsAll);
                kept.Keep(BuildingAt(b), kBuildingSize);
                if (f.Rnd(0, 1)) {
                    Slots(f);
                }
                Monument(f, b);
                f.Commit(BuildingAt(b), kBuildingSize);
            }
            else { // a monument of the city's, when there is one from there on
                for (int k = b; k <= last; ++k) {
                    const int kind = Get<s16>(f, BuildingAt(k) + 0x10);
                    if (kind >= kFirstMonument && kind <= kLastMonument && Get<u8>(f, BuildingAt(k))) {
                        b = k;
                        break;
                    }
                }
            }
            in.self = kAdventure;
            in.args[0] = b;
            break;
        }
        }
        const bool go = f.Compare(in);
        kept.Back();
        if (!go) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
