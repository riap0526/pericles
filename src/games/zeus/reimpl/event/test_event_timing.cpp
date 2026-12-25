// Offline test of games/zeus/reimpl/event/event_timing (0x467590, 0x46d480, 0x46d950, 0x46ea80), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no
// DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments, answer with junk above al where only al counts, and write
// what the real ones may write. Hand-written cases with literals; random states against a second model: eax, all of the
// copy's memory, the calls, only declared bytes written, every branch mark reached. This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/event/event_timing.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitList = 0x9173f0, kLitEvents = 0x9173f4, kLitEventSize = 0x7c;
constexpr u32 kLitArray1 = 0x6b4350, kLitArray2 = 0x6e19e0; // 0x6aa750 + 0x9c00 and + 0x37290
constexpr u32 kLitRoutes = 0x9034f8, kLitRouteSize = 0x144, kLitCache = 0x903128;
constexpr u32 kLitClearFn = 0x467630, kLitKindFn = 0x477d20, kLitPlayerFn = 0x4621e0, kLitRouteFn = 0x462910;
constexpr u32 kLitTimeFn = 0x4625a0, kLitHasCityFn = 0x4681c0, kLitCityKeyFn = 0x4614f0, kLitMonthsFn = 0x472000;
constexpr u32 kLitTravelFn = 0x46d950;

u32 Event(u32 n, u32 field)
{
    return kLitEvents + n * kLitEventSize + field;
}
u32 Route(u32 n, u32 field)
{
    return kLitRoutes + n * kLitRouteSize + field;
}

// --- the callees; what they answer

int g_player = 0, g_months = 0, g_way = 0;
u32 g_route = 0;           // the route 0x462910 gives; 0: none
bool g_hasCity = false;
bool g_shrink = false;     // the kind test takes an event off the list, so that a count read only once shows

int __thiscall FakeClear(void *self)
{
    Record(kLitClearFn, Where(self), Rd<u16>(Where(self)), Rd<u8>(Where(self) + 0x38));
    for (const u32 f : {0x3a, 0x3c, 0x3e, 0x40, 0x42, 0x44, 0x46, 0x4a}) {
        Wr<u16>(Where(self) + f, static_cast<u16>(Hash(Where(self), f)));
    }
    return static_cast<int>(Hash(Where(self), 1));
}
int __thiscall FakeKind(void *self)
{
    Record(kLitKindFn, Where(self));
    if (g_shrink) {
        Wr<s32>(kLitList, Rd<s32>(kLitList) - 1);
    }
    const u8 kind = Rd<u8>(Where(self) + 2);
    return static_cast<int>(AlIn(Hash(Where(self), 2) | 0x100u, kind == 1 || kind == 0x1e ? 1 : 0));
}
int __cdecl FakePlayer()
{
    Record(kLitPlayerFn, 0);
    Wr<u32>(kLitCache, Hash(static_cast<u32>(g_player), 3));
    return g_player;
}
int __thiscall FakeRoute(void *self, int a, int b)
{
    Record(kLitRouteFn, Where(self), static_cast<u32>(a), static_cast<u32>(b));
    Wr<u8>(Route(1, 0x142), static_cast<u8>(Hash(1, 4)));
    Wr<u8>(Route(231, 0x142), static_cast<u8>(Hash(2, 4)));
    return static_cast<int>(g_route);
}
int __thiscall FakeTime(void *self)
{
    Record(kLitTimeFn, Where(self), Rd<u8>(Where(self) + 0x142));
    return static_cast<int>(Hash(Where(self), 5));
}
int __thiscall FakeHasCity(void *self)
{
    Record(kLitHasCityFn, Where(self));
    return static_cast<int>(AlIn(Hash(Where(self), 6) | 0x100u, g_hasCity ? 1 : 0));
}
int __cdecl FakeCityKey(int key)
{
    Record(kLitCityKeyFn, 0, static_cast<u32>(key));
    return static_cast<int>(Hash(static_cast<u32>(key), 7));
}
int __thiscall FakeMonths(void *self)
{
    Record(kLitMonthsFn, Where(self));
    return g_months;
}
int __thiscall FakeTravel(void *self)
{
    Record(kLitTravelFn, Where(self));
    Wr<u32>(kLitCache, Hash(Where(self), 8));
    return g_way;
}

// --- the models

int ModelDefaults(u32 event)
{
    // field, width, value
    static const u32 fields[][3] = {
        {0x00, 2, 0xffff}, {0x02, 1, 0},      {0x03, 1, 0},      {0x06, 2, 1},      {0x08, 2, 0xffff},
        {0x0a, 2, 0xffff}, {0x0e, 2, 0xffff}, {0x10, 2, 5},      {0x12, 2, 10},     {0x16, 2, 0xffff},
        {0x18, 2, 1},      {0x1a, 2, 2},      {0x1e, 2, 0xffff}, {0x20, 2, 1},      {0x22, 2, 8},
        {0x24, 2, 0xffff}, {0x26, 2, 0xffff}, {0x28, 4, 2},      {0x2c, 2, 2},      {0x2e, 2, 0},
        {0x30, 2, 0},      {0x32, 1, 0},      {0x33, 1, 0},      {0x34, 2, 0xffff}, {0x36, 1, 0},
        {0x38, 1, 0},      {0x52, 2, 0xffff}, {0x54, 2, 0xffff}, {0x5a, 2, 0xffff}, {0x5c, 2, 1},
        {0x5e, 2, 8}};
    static_assert(sizeof fields / sizeof fields[0] == 31);
    for (const auto &f : fields) {
        std::memcpy(Mem(event + f[0]), &f[2], f[1]);
    }
    return FakeClear(Self(event));
}

int ModelNext(u32 after)
{
    s32 i = after ? Rd<s16>(after) + 1 : 0;
    for (; i < Rd<s32>(kLitList); ++i) {
        const u32 event = Event(static_cast<u32>(i), 0);
        if ((FakeKind(Self(event)) & 0xff) && Rd<u8>(event + 0x32)) {
            Wr<s16>(event, static_cast<s16>(i));
            return static_cast<int>(event);
        }
    }
    return 0;
}

int ModelTravel(u32 event)
{
    const u8 kind = Rd<u8>(event + 2);
    int city = Rd<s16>(event + 0x1c);
    if (kind == 2) {
        const u32 r = static_cast<u32>(FakeRoute(Self(kLitRoutes), city, FakePlayer()));
        if (r && Rd<u8>(r + 0x141) <= 1) {
            Wr<u8>(r + 0x142, 0);
        }
        return r && Rd<u8>(r + 0x142) ? FakeTime(Self(r)) : 0;
    }
    if (!(FakeHasCity(Self(event)) & 0xff)) {
        return 0;
    }
    if (kind == 1 && Rd<u8>(event + 0x60) == 2) {
        city = Rd<u8>(event + 0x6f);
    }
    const u32 r = static_cast<u32>(FakeRoute(Self(kLitRoutes), city, FakePlayer()));
    FakeCityKey(city);
    return r ? FakeTime(Self(r)) : 0;
}

int ModelWarn(u32 event)
{
    const int left = FakeMonths(Self(event)), way = FakeTravel(Self(event));
    return std::max(1, left + 6 - Rd<u8>(event + 0x61) - (way > 0 ? way : 12));
}

// --- one call each

enum { kDefaults, kNext, kTravel, kWarn };

bool Defaults(u32 event, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kDefaults, [=] { return zr::EventSetDefaults(Self(event)); },
                   [=](u32) { return ModelDefaults(event); }, what, want);
}
bool Next(u32 after, const char *what = nullptr, const u32 *want = nullptr)
{
    // The count is the fake's to change.
    return Compare(kNext, [=] { return zr::EventNextRequest(Self(kLitList), after ? Self(after) : nullptr); },
                   [=](u32) { return ModelNext(after); }, what, want, {{kLitList, 4}});
}
bool Travel(u32 event, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kTravel, [=] { return zr::EventTravelMonths(Self(event)); },
                   [=](u32) { return ModelTravel(event); }, what, want);
}
bool Warn(u32 event, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kWarn, [=] { return zr::EventMonthsToWarn(Self(event)); }, [=](u32) { return ModelWarn(event); },
                   what, want);
}

// --- the cases

void RandomCases()
{
    for (int round = 0; round < 3000; ++round) {
        g_salt = static_cast<u32>(g_rng());
        g_shrink = OneIn(4);
        if (round % 20 == 0) {
            Fill(kLitEvents, 150 * kLitEventSize);
            Fill(kLitRoutes, 232 * kLitRouteSize);
        }
        const s32 count = Pick({0, -1, 1, 2, 10, 140, 150});
        Wr<s32>(kLitList, count);
        for (u32 n = 0; n < 150; ++n) {
            const int one = OneIn(6) ? 1 : 4, other = OneIn(6) ? 0x1e : 5;
            Wr<u8>(Event(n, 2), static_cast<u8>(Pick({0, 2, 3, 0x1d, 0x1f, 0x81, one, other})));
            Wr<u8>(Event(n, 0x32), static_cast<u8>(Pick({0, 1, 0x80})));
        }
        const u32 event = Event(static_cast<u32>(Rnd(0, 149)), 0);
        const s16 number = static_cast<s16>(Pick({-1, 0, 1, 8, 138, 149, 150, 32767, Rnd(0, 149)}));
        Wr<s16>(event, number);
        Next(OneIn(3) ? 0 : event);

        Wr<u8>(event + 2, static_cast<u8>(Pick({0, 1, 1, 1, 2, 2, 2, 3, 0x82, 0xff})));
        Wr<s16>(event + 0x1c, static_cast<s16>(Pick({-1, 0, 21, -32768, 300})));
        Wr<u8>(event + 0x60, static_cast<u8>(Pick({0, 2, 2, 3, 0x82})));
        Wr<u8>(event + 0x6f, static_cast<u8>(Pick({0, 21, 0x80, 0xff})));
        Wr<u8>(event + 0x61, static_cast<u8>(Pick({0, 1, 6, 0x80, 0xff})));
        g_player = Pick({-1, 0, 5, 21});
        g_hasCity = !OneIn(4);
        g_route = OneIn(3) ? 0 : Route(static_cast<u32>(Rnd(2, 230)), 0);
        if (g_route) { // also the two states 0x462910 never answers with
            Wr<u8>(g_route + 0x141, static_cast<u8>(Pick({0, 1, 2, 3, 0x80, 0xff})));
            Wr<u8>(g_route + 0x142, static_cast<u8>(Pick({0, 1, 1, 0x80})));
        }
        Travel(event);

        g_months = Pick({-5, 0, 7, 8, 9, 13, 100, 300, Rnd(-50, 400)});
        g_way = Pick({0, 0, 1, 2, 3, 40, -1, -2147483647 - 1});
        Warn(event);

        const u32 at = OneIn(3)   ? event
                       : OneIn(2) ? kLitArray1 + static_cast<u32>(Rnd(0, 1499)) * kLitEventSize
                                  : kLitArray2 + static_cast<u32>(Pick({0, 599, Rnd(0, 599)})) * kLitEventSize;
        Fill(at, kLitEventSize);
        Defaults(at);
    }
}

void HandCases()
{
    std::memset(Mem(kLitList), 0, 4 + 150 * kLitEventSize);
    g_salt = 0;
    u32 want = 0;
    Next(0, "an empty list", &want);
    Wr<s32>(kLitList, 5);
    Wr<u8>(Event(1, 2), 1);
    Wr<u8>(Event(3, 2), 0x1e);
    Wr<u8>(Event(3, 0x32), 1);
    Wr<u32>(Event(3, 0), 0x1e7777u);
    want = 0x9173f4 + 3 * 0x7c;
    Next(0, "the fourth event: the second is of the kind, but +0x32 is 0", &want);
    Check(Rd<u32>(Event(3, 0)) == 0x1e0003u && g_made.size() == 4 && g_made[3].self == want,
          "event_next_req: its number written as a word, the kind beside it kept; four events looked at");
    want = 0;
    Next(Event(3, 0), "after it: none", &want);

    Wr<u8>(Event(3, 2), 2);
    Wr<s16>(Event(3, 0x1c), -7);
    g_player = 4;
    g_route = Route(9, 0);
    Wr<u8>(Route(9, 0x141), 2);
    Wr<u8>(Route(9, 0x142), 1);
    Travel(Event(3, 0), "kind 2: the city of +0x1c");
    Check(g_made.size() == 3 && g_made[1] == Made{kLitRouteFn, 0x9034f8, {static_cast<u32>(-7), 4}} &&
              g_made[2] == Made{kLitTimeFn, 0x9034f8 + 9 * 0x144, {1}},
          "event_travel: the route between city -7 and city 4");
    Wr<u8>(Route(9, 0x141), 1);
    want = 0;
    Travel(Event(3, 0), "kind 2, a route 0x462910 never gives: cleared, no way", &want);
    Check(Rd<u8>(Route(9, 0x142)) == 0, "event_travel: its +0x142 cleared");
    Wr<u8>(Event(3, 2), 1);
    Wr<u8>(Event(3, 0x60), 2);
    Wr<u8>(Event(3, 0x6f), 0xfe);
    g_hasCity = true;
    g_route = 0;
    Travel(Event(3, 0), "kind 1 with +0x60 of 2: the city of +0x6f, no route", &want);
    Check(g_made.size() == 4 && g_made[2] == Made{kLitRouteFn, 0x9034f8, {0xfe, 4}} &&
              g_made[3] == Made{kLitCityKeyFn, 0, {0xfe}},
          "event_travel: city 0xfe without a sign; 0x4614f0 called although there is no route");

    Wr<u8>(Event(3, 0x61), 3);
    g_months = 20;
    g_way = 0;
    want = 11; // 20 - 3 - 12 + 6
    Warn(Event(3, 0), "without a way: 12 months", &want);
    g_way = 5;
    want = 18;
    Warn(Event(3, 0), "a way of 5 months", &want);
    g_months = 2;
    want = 1; // 0
    Warn(Event(3, 0), "never below 1", &want);

    std::memset(Mem(Event(149, 0)), 0x55, kLitEventSize);
    Defaults(Event(149, 0), "the last event");
    Check(Rd<u32>(Event(149, 0)) == 0x0000ffffu && Rd<u32>(Event(149, 4)) == 0x00015555u &&
              Rd<u32>(Event(149, 0x28)) == 2 && Rd<u32>(Event(149, 0x36)) == 0x55005500u &&
              Rd<u32>(Event(149, 0x5c)) == 0x00080001u && Rd<u32>(Event(149, 0x60)) == 0x55555555u,
          "event_defaults: the values, and the fields between them left alone");
}

} // namespace

int main()
{
    const ri::Conv T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const std::vector<ri::Region> travel{{0x90377e, 1, 0x144, 231}, {kLitCache, 4}}; // route 1's +0x142 first
    g_functions = {
        {&zr::kEventSetDefaults, "event_defaults", 0x467590, {0x56, 0x83, 0xc8, 0xff, 0x33, 0xd2, 0xbe, 0x01}, T, 0, 0,
         {{kLitEvents, 0x60, 0x7c, 150}, {kLitArray1, 0x60, 0x7c, 1500}, {kLitArray2, 0x60, 0x7c, 600}},
         {{O, kLitClearFn}}},
        {&zr::kEventNextRequest, "event_next_req", 0x46d480, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x56, 0x57, 0x85}, T, 1, 10,
         {{kLitEvents, 2, 0x7c, 150}}, {{O, kLitKindFn}}},
        {&zr::kEventTravelMonths, "event_travel", 0x46d950, {0x56, 0x8b, 0xf1, 0x80, 0x7e, 0x02, 0x02, 0x75}, T, 0, 14,
         travel, {{W, kLitPlayerFn}, {O, kLitRouteFn}, {O, kLitTimeFn}, {O, kLitHasCityFn}, {O, kLitCityKeyFn}}},
        {&zr::kEventMonthsToWarn, "event_warn", 0x46ea80, {0x56, 0x57, 0x8b, 0xf9, 0xe8, 0x77, 0x35, 0x00}, T, 0, 4,
         travel, {{O, kLitMonthsFn}, {O, kLitTravelFn}}},
    };
    Begin(g_functions.size());
    g_parts = {{0x6b4000, 0x6f4000}, {0x903000, 0x91c000}};
    WriteJump(kLitClearFn, reinterpret_cast<const void *>(&FakeClear));
    WriteJump(kLitKindFn, reinterpret_cast<const void *>(&FakeKind));
    WriteJump(kLitPlayerFn, reinterpret_cast<const void *>(&FakePlayer));
    WriteJump(kLitRouteFn, reinterpret_cast<const void *>(&FakeRoute));
    WriteJump(kLitTimeFn, reinterpret_cast<const void *>(&FakeTime));
    WriteJump(kLitHasCityFn, reinterpret_cast<const void *>(&FakeHasCity));
    WriteJump(kLitCityKeyFn, reinterpret_cast<const void *>(&FakeCityKey));
    WriteJump(kLitMonthsFn, reinterpret_cast<const void *>(&FakeMonths));
    WriteJump(kLitTravelFn, reinterpret_cast<const void *>(&FakeTravel));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    CheckRegistrations();
    HandCases();
    RandomCases();
    return Finish();
}
