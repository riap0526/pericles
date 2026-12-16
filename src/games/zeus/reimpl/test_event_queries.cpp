// Offline test of games/zeus/reimpl/event_queries: our queries of events, foreign cities, goals and routes against what
// the disassembly of Zeus.exe 2.1.4.0 says they do (test_query_harness.h). The test writes the game's addresses as
// literals of its own. This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/event_queries.h"

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitList = 0x9173f0, kLitEvents = 0x9173f4, kLitCities = 0x8fbac0;
constexpr u32 kLitObjects = 0x8febe8, kLitGoals = 0xfe2774, kLitRoutes = 0x9034f8, kLitMessages = 0xfd3848;
u32 Event(int i) { return kLitEvents + static_cast<u32>(i) * 124; }
u32 City(int i) { return kLitCities + static_cast<u32>(i) * 572; }
u32 MapObject(int i) { return kLitObjects + static_cast<u32>(i) * 72; }

// --- the models (the second way: by what each means)

u32 FlagOf(u32 kind, u32 which)
{
    return Opaque(Rd<u8>(0x632710 + kind * 20 + which));
}
int MFlagA(u32 e, int, int)
{
    const u32 kind = Rd<u8>(e + 2);
    return static_cast<int>((kind * 5 & 0xff00u) + FlagOf(kind, 0));
}
int MFlagB(u32 e, int, int)
{
    const u32 kind = Rd<u8>(e + 2);
    return static_cast<int>((kind * 5 & 0xff00u) + FlagOf(kind, 1));
}
int __thiscall FFlagA(void *s)
{
    g_calls.push_back({0x468140, Where(s), 0, 0});
    return MFlagA(Where(s), 0, 0);
}
int __thiscall FFlagB(void *s)
{
    g_calls.push_back({0x4681b0, Where(s), 0, 0});
    return MFlagB(Where(s), 0, 0);
}
int MHasCity(u32 e, int, int)
{
    const int a = FFlagA(Self(e));
    if ((a & 0xff) == 0) {
        return a;
    }
    return (FFlagB(Self(e)) & 0xff) == 0;
}
int __thiscall FHasCity(void *s)
{
    g_calls.push_back({0x4681c0, Where(s), 0, 0});
    return MHasCity(Where(s), 0, 0);
}
int MRequest(u32 e, int, int)
{
    const int state = Rd<u8>(e + 0x60);
    return Rd<u8>(e + 2) == 1 && (state == 1 || state == 2 || state == 7);
}
// The record of an event's number on a list: 0x8c's own, or one below the count.
u32 RecordOf(u32 list, s32 number)
{
    if (number == 140) {
        return list + 17364;
    }
    return number >= 0 && number < Rd<s32>(list) ? list + 4 + static_cast<u32>(number) * 124 : 0;
}
int MByNumber(u32, int n, int) { return static_cast<int>(RecordOf(kLitList, n)); }
int __thiscall FByNumber(void *s, int n)
{
    g_calls.push_back({0x46d900, Where(s), n, 0});
    return MByNumber(0, n, 0);
}
int MOtherLive(u32 e, int n, int)
{
    const u32 other = static_cast<u32>(FByNumber(Self(e), n));
    if (!other) {
        return 0;
    }
    if (!(Rd<u32>(other + 0x28) & 1)) {
        return static_cast<int>(AlIn(other, 0));
    }
    const s32 own = Rd<s16>(e);
    return static_cast<int>(AlIn(static_cast<u32>(own), own != n));
}
int MFilter(u32 list, int n, int)
{
    const s32 first = Rd<s32>(0x632708);
    const u32 e = first >= 0 && n >= first ? RecordOf(list, n) : 0;
    if (!e) {
        return 0;
    }
    const bool only = Rd<u8>(0x91bcb4) != 0;
    return (Rd<u8>(e + 2) == 2) == only;
}
int MEventCity(u32 e, int, int)
{
    s32 c = -1;
    if (Rd<u8>(e + 2) == 2) {
        c = Rd<s16>(e + 0x58);
    }
    else if (FHasCity(Self(e)) & 0xff) {
        c = Rd<s16>(e + 0x1c);
    }
    return c >= 0 && c <= 21 ? static_cast<int>(City(c)) : 0;
}
int __thiscall FEventCity(void *s)
{
    g_calls.push_back({0x46e160, Where(s), 0, 0});
    return MEventCity(Where(s), 0, 0);
}
s32 StartOf(u32 e) { return Rd<s16>(e + 0x14) + Rd<s16>(0x902928); }
int MDue(u32 e, int any, int)
{
    const u32 flags = Rd<u32>(e + 0x28);
    if (flags & 0x20000) {
        return static_cast<int>(AlIn(flags, Rd<u8>(0x91bcbb)));
    }
    if ((any & 0xff) == 0 && (flags & 5)) {
        return static_cast<int>(AlIn(flags, 0));
    }
    if (Rd<s32>(0x91ec04) != StartOf(e)) {
        return static_cast<int>(AlIn(static_cast<u32>(StartOf(e)), 0));
    }
    return Rd<s32>(0x91ec08) == Rd<u8>(e + 3);
}
int MNotYet(u32 e, int, int)
{
    const s32 start = StartOf(e), now = Rd<s32>(0x91ec04);
    if (start == now) {
        return Rd<u8>(e + 3) > Rd<s32>(0x91ec08);
    }
    return static_cast<int>(AlIn(static_cast<u32>(start), start > now));
}
int __thiscall FNotYet(void *s)
{
    g_calls.push_back({0x471f60, Where(s), 0, 0});
    return MNotYet(Where(s), 0, 0);
}
// Months since the event's month (below 0: still to come).
s32 MonthsSince(u32 e)
{
    return (Rd<s32>(0x91ec04) - StartOf(e)) * 12 + Rd<s32>(0x91ec08) - Rd<u8>(e + 3);
}
int MUnderWay(u32 e, int, int)
{
    const u32 flags = Rd<u32>(e + 0x28);
    if (flags & 0x20001) {
        return 0;
    }
    if (FNotYet(Self(e)) & 0xff) {
        return 0;
    }
    return !(flags & 4) && MonthsSince(e) <= Rd<s16>(e + 0x2c);
}
int MMonths(u32 e, int, int) { return Rd<s16>(e + 0x2c) - MonthsSince(e); }
int MOfMessage(u32 list, int m, int)
{
    return static_cast<int>(RecordOf(list, Rd<s16>(static_cast<u32>(m) + 0x28)));
}
int MProgress(u32 e, int, int)
{
    const int kind = Rd<u8>(e + 2), state = Rd<s16>(e + 0x30), count = Rd<u8>(e + 0x32);
    switch (kind) {
    case 0: return static_cast<int>(0xffffff00u);
    case 1:
    case 30:
        return count != 0 && ((Rd<u8>(e + 0x28) & 0x40) || Rd<s16>(e + 0x2e) <= Rd<s16>(e + 0x2c) || state == 1);
    case 4: return state == 10 || count != 0;
    case 26: return state != 0;
    default: return 0;
    }
}
int MHelp(u32 e, int, int) { return Rd<u8>(e + 2) == 1 && Rd<u16>(e + 4) == 24 && Rd<u8>(e + 0x60) == 9; }
int MAmount(u32 e, int good, int)
{
    return Rd<s16>(e + 12) * (good == 23 || good == 24 ? 1 : good == 19 ? 400 : 100);
}
int MCompany(u32, int c, int)
{
    if (c == 0) {
        return -1;
    }
    const u32 e = RecordOf(kLitList, Rd<s16>(0xdb7b40 + static_cast<u32>(c) * 0x9c + 0x78));
    if (!e) {
        return -1;
    }
    const u32 city = static_cast<u32>(FEventCity(Self(e)));
    return city ? Rd<u8>(city + 4) : -1;
}

constexpr u32 kJunk = 0x5a5a5a00;
int MGoods(u32 c, int good, int)
{
    return static_cast<int>(AlIn(static_cast<u32>(good), Rd<u8>(c + 0x60 + static_cast<u32>(good)) != 0));
}
bool Cancelled(u32 c) { return (Rd<u32>(c + 0x174) >> 2) & 1; }
int MOpen(u32 c, int, int)
{
    const int kind = Rd<u8>(c + 2);
    return kind != 0 && kind != 5 && kind != 6 && Rd<s32>(c + 0x170) != 0 && !Cancelled(c) && Rd<s32>(c + 0xd4) != 1;
}
int __thiscall FOpen(void *s)
{
    g_calls.push_back({0x42c9c0, Where(s), 0, 0});
    return static_cast<int>(kJunk) | MOpen(Where(s), 0, 0);
}
int MActive(u32 c, int, int) { return (FOpen(Self(c)) & 0xff) && Rd<u8>(c + 5) != 0; }
int __thiscall FActive(void *s)
{
    g_calls.push_back({0x42c9f0, Where(s), 0, 0});
    return static_cast<int>(kJunk) | MActive(Where(s), 0, 0);
}
int MVisible(u32 c, int, int)
{
    const int kind = Rd<u8>(c + 2);
    return !(kind >= 4 && kind <= 6) && Rd<s32>(c + 0x170) != 0 && !Cancelled(c);
}
int __thiscall FVisible(void *s)
{
    g_calls.push_back({0x42cae0, Where(s), 0, 0});
    return static_cast<int>(kJunk) | MVisible(Where(s), 0, 0);
}
int MEither(u32 c, int, int) { return (FVisible(Self(c)) & 0xff) || (FActive(Self(c)) & 0xff); }
int MStrength(u32 c, int, int) { return Rd<s32>(c + 0x1e8); }
int MThreeFifths(u32 c, int, int)
{
    return static_cast<s32>(Rd<u32>(c + 0x1e8) * 3u) / 5;
}
int MThreeSum(u32 c, int, int)
{
    return static_cast<int>(Rd<u32>(c + 0x1ec) + Rd<u32>(c + 0x1f0) + Rd<u32>(c + 0x1f4));
}
bool AmongBytes(u32 at, int n, int v)
{
    bool found = false;
    for (int i = 0; i < n; ++i) {
        found = found || Rd<u8>(at + static_cast<u32>(i)) == v;
    }
    return found;
}
int MBc(u32 c, int good, int) { return AmongBytes(c + 0xbc, 4, good); }
int MC4(u32 c, int good, int) { return AmongBytes(c + 0xc4, 4, good); }
int __thiscall FBc(void *s, int good)
{
    g_calls.push_back({0x42e270, Where(s), good, 0});
    return static_cast<int>(kJunk) | MBc(Where(s), good, 0);
}
int __thiscall FC4(void *s, int good)
{
    g_calls.push_back({0x42e2a0, Where(s), good, 0});
    return static_cast<int>(kJunk) | MC4(Where(s), good, 0);
}
int MMapCity(u32 o, int, int)
{
    const int c = Rd<u8>(o + 0x18);
    return Rd<u8>(o) == 1 && c <= 21 ? static_cast<int>(City(c)) : 0;
}
int __thiscall FMapCity(void *s)
{
    g_calls.push_back({0x4621b0, Where(s), 0, 0});
    return MMapCity(Where(s), 0, 0);
}
int MMapA8(u32, int object, int v)
{
    const u32 c = static_cast<u32>(FMapCity(Self(MapObject(object))));
    return c != 0 && AmongBytes(c + 0xa8, 14, v);
}
int MMapBc(u32, int object, int good)
{
    const u32 c = static_cast<u32>(FMapCity(Self(MapObject(object))));
    return c ? (FBc(Self(c), good) & 0xff) : 0;
}
int MMapC4(u32, int object, int good)
{
    const u32 c = static_cast<u32>(FMapCity(Self(MapObject(object))));
    return c ? (FC4(Self(c), good) & 0xff) : 0;
}
int MGoalEvent(u32 g, int, int)
{
    const s32 n = Rd<s32>(g);
    if (n != 140 && (n < 0 || n >= Rd<s32>(kLitList))) {
        return static_cast<int>(AlIn(static_cast<u32>(n), 0));
    }
    const u32 e = RecordOf(kLitList, n);
    return e ? static_cast<int>(AlIn(e, Rd<s16>(e + 0x30) == 10)) : 0;
}
int MGoalCity(u32 g, int, int)
{
    const s32 n = Rd<s32>(g);
    if (n < 0 || n > 21) {
        return static_cast<int>(AlIn(static_cast<u32>(n), 1));
    }
    return static_cast<int>(AlIn(City(n), Rd<s32>(City(n) + 0xd4) == 2));
}
int MRoute(u32 r, int, int)
{
    const s32 t = static_cast<s32>(Rd<u32>(r + 0x134) * Rd<u8>(r)) / 200;
    return t > 2 ? t : 2;
}

// --- the functions

template <int(__thiscall *F)(void *)> int Method(u32 s, int, int) { return F(Self(s)); }
template <int(__thiscall *F)(void *, int)> int MethodOne(u32 s, int a, int) { return F(Self(s), a); }
template <int(__cdecl *F)(int)> int FunctionOne(u32, int a, int) { return F(a); }
template <int(__cdecl *F)(int, int)> int FunctionTwo(u32, int a, int b) { return F(a, b); }

constexpr ri::Conv T = ri::Conv::kThiscall, C = ri::Conv::kCdecl;
constexpr ri::Kind P = ri::Kind::kPure;
enum Fn {
    kFlagA, kFlagB, kHasCity, kRequest, kOtherLive, kByNumber, kFilter, kEventCity, kDue, kNotYet, kUnderWay, kMonths,
    kOfMessage, kProgress, kHelp, kAmount, kCompany, kGoods, kOpen, kActive, kVisible, kEither, kStrength,
    kThreeFifths, kThreeSum, kBc, kC4, kMapA8, kMapBc, kMapC4, kMapCity, kGoalEvent, kGoalCity, kRoute,
};
const std::vector<Entry> kAll = {
    {&zr::kEventKindFlagA, Method<zr::EventKindFlagA>, MFlagA, "event_flag_a", 0x468140, T, 0, P, ~0u, 0},
    {&zr::kEventKindFlagB, Method<zr::EventKindFlagB>, MFlagB, "event_flag_b", 0x4681b0, T, 0, P, ~0u, 0},
    {&zr::kEventKindHasCity, Method<zr::EventKindHasCity>, MHasCity, "event_has_city", 0x4681c0, T, 0, P, ~0u, 2},
    {&zr::kEventRequestOpen, Method<zr::EventRequestOpen>, MRequest, "event_request", 0x469440, T, 0, P, 0xff, 8},
    {&zr::kEventIsOtherLive, MethodOne<zr::EventIsOtherLive>, MOtherLive, "event_other_live", 0x4694a0, T, 1, P, ~0u, 4},
    {&zr::kEventByNumber, MethodOne<zr::EventByNumber>, MByNumber, "event_by_number", 0x46d900, T, 1, P, ~0u, 6},
    {&zr::kEventPassesFilter, MethodOne<zr::EventPassesFilter>, MFilter, "event_filter", 0x46dd90, T, 1, P, 0xff, 13},
    {&zr::kEventCity, Method<zr::EventCity>, MEventCity, "event_city", 0x46e160, T, 0, P, ~0u, 8},
    {&zr::kEventDueThisMonth, MethodOne<zr::EventDueThisMonth>, MDue, "event_due", 0x471f00, T, 1, P, ~0u, 8},
    {&zr::kEventNotYetDue, Method<zr::EventNotYetDue>, MNotYet, "event_not_yet", 0x471f60, T, 0, P, ~0u, 4},
    {&zr::kEventUnderWay, Method<zr::EventUnderWay>, MUnderWay, "event_under_way", 0x471f90, T, 0, P, 0xff, 6},
    {&zr::kEventMonthsLeft, Method<zr::EventMonthsLeft>, MMonths, "event_months", 0x472000, T, 0, P, ~0u, 0},
    {&zr::kEventOfMessage, MethodOne<zr::EventOfMessage>, MOfMessage, "event_of_message", 0x4757b0, T, 1, P, ~0u, 6},
    {&zr::kEventHasProgress, Method<zr::EventHasProgress>, MProgress, "event_progress", 0x47f630, T, 0, P, ~0u, 16},
    {&zr::kEventIsHelpRequest, Method<zr::EventIsHelpRequest>, MHelp, "event_help_req", 0x47f910, T, 0, P, 0xff, 6},
    {&zr::kEventAmount, MethodOne<zr::EventAmount>, MAmount, "event_amount", 0x466e30, T, 1, P, ~0u, 6},
    {&zr::kCompanyEventCity, FunctionOne<zr::CompanyEventCity>, MCompany, "company_city", 0x4e2a60, C, 1, P, ~0u, 11},
    {&zr::kCityGoodsFlag, MethodOne<zr::CityGoodsFlag>, MGoods, "city_goods_flag", 0x42c9b0, T, 1, P, ~0u, 0},
    {&zr::kCityRecordOpen, Method<zr::CityRecordOpen>, MOpen, "city_record_open", 0x42c9c0, T, 0, P, 0xff, 10},
    {&zr::kCityRecordIsActive, Method<zr::CityRecordIsActive>, MActive, "city_active", 0x42c9f0, T, 0, P, 0xff, 2},
    {&zr::kCityRecordVisible, Method<zr::CityRecordVisible>, MVisible, "city_visible", 0x42cae0, T, 0, P, 0xff, 8},
    {&zr::kCityVisibleOrActive, Method<zr::CityVisibleOrActive>, MEither, "city_vis_or_act", 0x42cb10, T, 0, P, 0xff, 4},
    {&zr::kCityStrength, Method<zr::CityStrength>, MStrength, "city_strength", 0x42d9c0, T, 0, P, ~0u, 0},
    {&zr::kCityStrengthThreeFifths, Method<zr::CityStrengthThreeFifths>, MThreeFifths, "city_strength_35", 0x42d9d0, T, 0,
     P, ~0u, 0},
    {&zr::kCityThreeSum, Method<zr::CityThreeSum>, MThreeSum, "city_three_sum", 0x42da10, T, 0, P, ~0u, 0},
    {&zr::kCityListBcHas, MethodOne<zr::CityListBcHas>, MBc, "city_bc_has", 0x42e270, T, 1, P, ~0u, 4},
    {&zr::kCityListC4Has, MethodOne<zr::CityListC4Has>, MC4, "city_c4_has", 0x42e2a0, T, 1, P, ~0u, 4},
    {&zr::kMapCityListA8Has, FunctionTwo<zr::MapCityListA8Has>, MMapA8, "map_city_a8_has", 0x460b40, C, 2, P, ~0u, 6},
    {&zr::kMapCityListBcHas, FunctionTwo<zr::MapCityListBcHas>, MMapBc, "map_city_bc_has", 0x460b80, C, 2, P, ~0u, 2},
    {&zr::kMapCityListC4Has, FunctionTwo<zr::MapCityListC4Has>, MMapC4, "map_city_c4_has", 0x460bb0, C, 2, P, ~0u, 2},
    {&zr::kMapObjectCity, Method<zr::MapObjectCity>, MMapCity, "map_object_city", 0x4621b0, T, 0, P, ~0u, 4},
    {&zr::kGoalEventStateIs10, Method<zr::GoalEventStateIs10>, MGoalEvent, "goal_event_10", 0x526e50, T, 0, P, ~0u, 8},
    {&zr::kGoalCityStateIs2, Method<zr::GoalCityStateIs2>, MGoalCity, "goal_city_2", 0x526ed0, T, 0, P, ~0u, 5},
    {&zr::kRouteTravelTime, Method<zr::RouteTravelTime>, MRoute, "route_time", 0x4625a0, T, 0, P, ~0u, 2},
};

// As the disassembly gives them: the first eight bytes, the functions called, the memory declared.
const std::vector<Literal> kLiterals = {
    {0x468140, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x8d, 0x04, 0x80}, {}, {}},
    {0x4681b0, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x8d, 0x04, 0x80}, {}, {}},
    {0x4681c0, {0x56, 0x8b, 0xf1, 0xe8, 0x78, 0xff, 0xff, 0xff}, {0x468140, 0x4681b0}, {}},
    {0x469440, {0x80, 0x79, 0x02, 0x01, 0x75, 0x12, 0x8a, 0x41}, {}, {}},
    {0x4694a0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1}, {0x46d900}, {}},
    {0x46d900, {0x8b, 0x44, 0x24, 0x04, 0x3d, 0x8c, 0x00, 0x00}, {}, {}},
    {0x46dd90, {0x8b, 0x15, 0x08, 0x27, 0x63, 0x00, 0x85, 0xd2}, {}, {}},
    {0x46e160, {0x56, 0x8b, 0xf1, 0x80, 0x7e, 0x02, 0x02, 0x75}, {0x4681c0}, {}},
    {0x471f00, {0x8b, 0x41, 0x28, 0x8b, 0xd0, 0xc1, 0xea, 0x11}, {}, {}},
    {0x471f60, {0x0f, 0xbf, 0x41, 0x14, 0x0f, 0xbf, 0x15, 0x28}, {}, {}},
    {0x471f90, {0x56, 0x8b, 0xf1, 0xf7, 0x46, 0x28, 0x01, 0x00}, {0x471f60}, {}},
    {0x472000, {0x0f, 0xbf, 0x41, 0x14, 0x0f, 0xbf, 0x15, 0x28}, {}, {}},
    {0x4757b0, {0x8b, 0x44, 0x24, 0x04, 0x0f, 0xbf, 0x40, 0x28}, {}, {}},
    {0x47f630, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x48, 0x83, 0xf8}, {}, {}},
    {0x47f910, {0x8a, 0x51, 0x02, 0xb0, 0x01, 0x3a, 0xd0, 0x75}, {}, {}},
    {0x466e30, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x17, 0x74}, {}, {}},
    {0x4e2a60, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x74, 0x4d}, {0x46e160}, {}},
    {0x42c9b0, {0x8b, 0x44, 0x24, 0x04, 0x8a, 0x54, 0x08, 0x60}, {}, {}},
    {0x42c9c0, {0x8a, 0x41, 0x02, 0x3c, 0x05, 0x74, 0x26, 0x3c}, {}, {}},
    {0x42c9f0, {0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xff, 0xff, 0xff}, {0x42c9c0}, {}},
    {0x42cae0, {0x8a, 0x41, 0x02, 0x3c, 0x04, 0x74, 0x20, 0x3c}, {}, {}},
    {0x42cb10, {0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xff, 0xff, 0xff}, {0x42c9f0, 0x42cae0}, {}},
    {0x42d9c0, {0x8b, 0x81, 0xe8, 0x01, 0x00, 0x00, 0xc3, 0x90}, {}, {}},
    {0x42d9d0, {0x8b, 0x81, 0xe8, 0x01, 0x00, 0x00, 0x8d, 0x0c}, {}, {}},
    {0x42da10, {0x8b, 0x81, 0xf4, 0x01, 0x00, 0x00, 0x8b, 0x91}, {}, {}},
    {0x42e270, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x33, 0xc0, 0x33}, {}, {}},
    {0x42e2a0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x33, 0xc0, 0x33}, {}, {}},
    {0x460b40, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xc0}, {0x4621b0}, {}},
    {0x460b80, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x04, 0xc0, 0x8d}, {0x42e270, 0x4621b0}, {}},
    {0x460bb0, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x04, 0xc0, 0x8d}, {0x42e2a0, 0x4621b0}, {}},
    {0x4621b0, {0x80, 0x39, 0x01, 0x75, 0x1c, 0x8a, 0x41, 0x18}, {}, {}},
    {0x526e50, {0x8b, 0x01, 0x3d, 0x8c, 0x00, 0x00, 0x00, 0x75}, {}, {}},
    {0x526ed0, {0x8b, 0x01, 0x85, 0xc0, 0x7c, 0x18, 0x83, 0xf8}, {}, {}},
    {0x4625a0, {0x33, 0xc0, 0x8a, 0x01, 0x8b, 0x89, 0x34, 0x01}, {}, {}},
};

void Case(Fn f, u32 self, int a, int b, u32 eax, const char *what)
{
    ReadOnly(true);
    Against(kAll, static_cast<std::size_t>(f), self, a, b, what, &eax);
    ReadOnly(false);
}

void Clear()
{
    const struct {
        u32 low, size;
    } parts[] = {{0x632700, 0x1600}, {kLitCities, 572 * 22}, {kLitObjects, 72 * 200}, {0x902900, 0x100},
                 {kLitRoutes, 324 * 232}, {kLitList, 4 + 124 * 150}, {0x91bc00, 0x200}, {0x91ec00, 0x10},
                 {0xdb7b40, 0x9c * 101}, {kLitMessages, 60 * 8}, {kLitGoals, 76 * 6}};
    for (const auto &p : parts) {
        std::memset(Mem(p.low), 0, p.size);
    }
}

// The cases by hand: eax is the original's, worked out from the instructions.
void HandCases()
{
    Clear();
    Wr<s32>(kLitList, 5);
    Wr<u8>(0x632710 + 60 * 20, 7);
    Wr<u8>(0x632711 + 60 * 20, 0);
    Wr<u8>(0x632710 + 2 * 20, 1);
    Wr<u8>(0x632711 + 2 * 20, 1);
    Wr<u8>(0x632710 + 1 * 20, 1);
    Wr<u8>(Event(0) + 2, 60); // a kind whose row number, 300, leaves 1 above al
    Wr<u8>(Event(1) + 2, 1);
    Wr<u8>(Event(2) + 2, 2);
    Wr<u8>(Event(3) + 2, 61);
    Case(kFlagA, Event(0), 0, 0, 0x107, "the kind's flag in al, five times the kind above it");
    Case(kFlagB, Event(0), 0, 0, 0x100, "the second flag");
    Case(kHasCity, Event(0), 0, 0, 1, "flag A, not flag B");
    Case(kHasCity, Event(2), 0, 0, 0, "both flags");
    Case(kHasCity, Event(3), 0, 0, 0x100, "no flag A: eax as 0x468140 left it, al 0");
    for (int state : {0, 1, 2, 3, 6, 7, 8, 255}) {
        Wr<u8>(Event(1) + 0x60, static_cast<u8>(state));
        Case(kRequest, Event(1), 0, 0, state == 1 || state == 2 || state == 7, "a request's +0x60");
    }
    Case(kByNumber, kNoSelf, 4, 0, 0x9175e4, "the last event in use");
    Case(kByNumber, kNoSelf, 5, 0, 0, "the number after it");
    Case(kByNumber, kNoSelf, -1, 0, 0, "a number below 0");
    Case(kByNumber, kNoSelf, 140, 0, 0x91b7c4, "0x8c");
    Wr<u32>(Event(4) + 0x28, 1);
    Wr<s16>(Event(1), -3);
    Wr<s16>(Event(4), 4);
    Case(kOtherLive, Event(1), 4, 0, 0xffffff01, "another event in use; eax is this event's number");
    Case(kOtherLive, Event(4), 4, 0, 0, "itself");
    Case(kOtherLive, Event(1), 3, 0, 0x917500, "an event without flag 1: eax is its address, al 0");
    Case(kOtherLive, Event(1), 99, 0, 0, "no such event");
    Wr<s32>(0x632708, 1);
    Case(kFilter, kLitList, 2, 0, 0, "kind 2, the filter off");
    Case(kFilter, kLitList, 1, 0, 1, "another kind, the filter off");
    Case(kFilter, kLitList, 0, 0, 0, "below the filter's first");
    Case(kFilter, kLitList, 5, 0, 0, "past the count");
    Case(kFilter, kLitList, 140, 0, 1, "0x8c");
    Wr<u8>(0x91bcb4, 9);
    Case(kFilter, kLitList, 2, 0, 1, "kind 2, the filter on");
    Case(kFilter, kLitList, 1, 0, 0, "another kind, the filter on");
    Wr<s32>(0x632708, -1);
    Case(kFilter, kLitList, 2, 0, 0, "the filter's first below 0");
    // A number whose record's address wraps around to 0: 0x9173f4 + 124 * n = 0 in 32 bits.
    int wraps = 0;
    for (u32 n = 1; n < 0x40000000u && !wraps; ++n) {
        if (n * 124u + kLitEvents == 0) {
            wraps = static_cast<int>(n);
        }
    }
    Check(wraps != 0, "a number whose record's address is 0 exists");
    Wr<s32>(kLitList, 0x7fffffff);
    Wr<s32>(0x632708, 0);
    Case(kFilter, kLitList, wraps, 0, 0, "a record's address of 0");
    Wr<s32>(kLitGoals, wraps);
    Case(kGoalEvent, kLitGoals, 0, 0, 0, "a goal's record's address of 0");
    Wr<s32>(kLitList, 5);

    Wr<s16>(Event(2) + 0x58, 21);
    Wr<s16>(Event(2) + 0x1c, 3);
    Case(kEventCity, Event(2), 0, 0, 0x8fe9ac, "kind 2: the city at +0x58");
    Wr<s16>(Event(2) + 0x58, 22);
    Case(kEventCity, Event(2), 0, 0, 0, "no city 22");
    Wr<s16>(Event(2) + 0x58, -1);
    Case(kEventCity, Event(2), 0, 0, 0, "city -1");
    Wr<s16>(Event(0) + 0x1c, 2);
    Case(kEventCity, Event(0), 0, 0, 0x8fbf38, "a kind with a city: +0x1c");
    Case(kEventCity, Event(3), 0, 0, 0, "a kind without");

    Wr<s16>(0x902928, -1200);
    Wr<s32>(0x91ec04, -1190);
    Wr<s32>(0x91ec08, 6);
    Wr<u8>(0x91bcbb, 0x44);
    Wr<s16>(Event(1) + 0x14, 10);
    Wr<u8>(Event(1) + 3, 6);
    Wr<s16>(Event(1) + 0x2c, 3);
    Case(kDue, Event(1), 0, 0, 1, "this month");
    Case(kNotYet, Event(1), 0, 0, 0, "this month is not to come");
    Case(kUnderWay, Event(1), 0, 0, 1, "its first month");
    Case(kMonths, Event(1), 0, 0, 3, "three months left");
    Wr<u8>(Event(1) + 3, 7);
    Case(kDue, Event(1), 0, 0, 0, "next month");
    Case(kNotYet, Event(1), 0, 0, 1, "next month is to come");
    Case(kUnderWay, Event(1), 0, 0, 0, "not begun");
    Case(kMonths, Event(1), 0, 0, 4, "four months left");
    Wr<u8>(Event(1) + 3, 3);
    Case(kUnderWay, Event(1), 0, 0, 1, "the last month");
    Wr<u8>(Event(1) + 3, 2);
    Case(kUnderWay, Event(1), 0, 0, 0, "over");
    Wr<s16>(Event(1) + 0x14, 11);
    Case(kDue, Event(1), 0, 0, 0xfffffb00, "another year: eax is that year, al 0");
    Case(kNotYet, Event(1), 0, 0, 0xfffffb01, "a year to come");
    Wr<s16>(Event(1) + 0x14, 9);
    Case(kNotYet, Event(1), 0, 0, 0xfffffb00, "a year gone");
    Wr<u32>(Event(1) + 0x28, 0x12345604);
    Case(kDue, Event(1), 0, 0, 0x12345600, "flag 4");
    Case(kDue, Event(1), 0x100, 0, 0x12345600, "the argument's low byte counts");
    Case(kDue, Event(1), 1, 0, 0xfffffb00, "flag 4, whatever the state");
    Case(kUnderWay, Event(1), 0, 0, 0, "flag 4: not under way");
    Wr<u32>(Event(1) + 0x28, 0x00020000);
    Case(kDue, Event(1), 0, 0, 0x00020044, "flag 0x20000: the answer kept at 0x91bcbb");
    Case(kUnderWay, Event(1), 0, 0, 0, "flag 0x20000");
    Wr<u32>(Event(1) + 0x28, 0);

    Wr<s16>(kLitMessages + 0x28, 3);
    Wr<s16>(kLitMessages + 60 + 0x28, 140);
    Wr<s16>(kLitMessages + 120 + 0x28, -1);
    Wr<s16>(kLitMessages + 180 + 0x28, 5);
    Case(kOfMessage, kLitList, static_cast<int>(kLitMessages), 0, 0x917568, "a message's event");
    Case(kOfMessage, kLitList, static_cast<int>(kLitMessages + 60), 0, 0x91b7c4, "0x8c");
    Case(kOfMessage, kLitList, static_cast<int>(kLitMessages + 120), 0, 0, "a message without one");
    Case(kOfMessage, kLitList, static_cast<int>(kLitMessages + 180), 0, 0, "past the count");

    Wr<u8>(Event(3) + 2, 0);
    Case(kProgress, Event(3), 0, 0, 0xffffff00, "kind 0: eax is -1, al 0");
    for (int kind : {1, 30}) {
        Wr<u8>(Event(3) + 2, static_cast<u8>(kind));
        Wr<u8>(Event(3) + 0x32, 0);
        Case(kProgress, Event(3), 0, 0, 0, "a request, +0x32 is 0");
        Wr<u8>(Event(3) + 0x32, 2);
        Wr<s16>(Event(3) + 0x2e, 1);
        Case(kProgress, Event(3), 0, 0, 0, "a request, neither way");
        Wr<s16>(Event(3) + 0x30, 1);
        Case(kProgress, Event(3), 0, 0, 1, "a request in state 1");
        Wr<s16>(Event(3) + 0x30, 2);
        Wr<s16>(Event(3) + 0x2e, -1);
        Case(kProgress, Event(3), 0, 0, 1, "+0x2e not above +0x2c");
        Wr<s16>(Event(3) + 0x2e, 1);
        Wr<u32>(Event(3) + 0x28, 0x40);
        Case(kProgress, Event(3), 0, 0, 1, "flag 0x40");
        Wr<u32>(Event(3) + 0x28, 0);
    }
    Wr<u8>(Event(3) + 2, 4);
    Case(kProgress, Event(3), 0, 0, 1, "kind 4 with a count");
    Wr<u8>(Event(3) + 0x32, 0);
    Case(kProgress, Event(3), 0, 0, 0, "kind 4 without");
    Wr<s16>(Event(3) + 0x30, 10);
    Case(kProgress, Event(3), 0, 0, 1, "kind 4 in state 10");
    Wr<u8>(Event(3) + 2, 26);
    Case(kProgress, Event(3), 0, 0, 1, "kind 26 in a state");
    Wr<s16>(Event(3) + 0x30, 0);
    Case(kProgress, Event(3), 0, 0, 0, "kind 26 in none");
    for (int kind = 2; kind < 256; ++kind) { // every other entry of the table, and the kinds past it
        if (kind != 4 && kind != 26 && kind != 30) {
            Wr<u8>(Event(3) + 2, static_cast<u8>(kind));
            Wr<u8>(Event(3) + 0x32, 1);
            Wr<s16>(Event(3) + 0x30, 10);
            const u32 zero = 0;
            if (!Against(kAll, kProgress, Event(3), 0, 0, nullptr, &zero)) {
                Check(false, "a kind without a rule");
            }
        }
    }
    Wr<u8>(Event(1) + 0x60, 9);
    Wr<u16>(Event(1) + 4, 0x18);
    Case(kHelp, Event(1), 0, 0, 1, "a request for help");
    Wr<u16>(Event(1) + 4, 0x118);
    Case(kHelp, Event(1), 0, 0, 0, "another good (the whole word)");
    Wr<u16>(Event(1) + 4, 0x18);
    Wr<u8>(Event(1) + 0x60, 8);
    Case(kHelp, Event(1), 0, 0, 0, "another state");
    Case(kHelp, Event(2), 0, 0, 0, "another kind");
    Wr<s16>(Event(1) + 12, -7);
    Case(kAmount, Event(1), 23, 0, static_cast<u32>(-7), "good 0x17");
    Case(kAmount, Event(1), 24, 0, static_cast<u32>(-7), "good 0x18");
    Case(kAmount, Event(1), 19, 0, static_cast<u32>(-2800), "good 0x13");
    Case(kAmount, Event(1), 1, 0, static_cast<u32>(-700), "another good");
    Wr<u8>(City(2) + 4, 0xc8);
    Wr<s16>(0xdb7b40 + 0x9c * 7 + 0x78, 0);
    Case(kCompany, 0, 7, 0, 0xc8, "the company's event's city's +4");
    Case(kCompany, 0, 0, 0, 0xffffffff, "company 0");
    Wr<s16>(0xdb7b40 + 0x9c * 7 + 0x78, 3);
    Case(kCompany, 0, 7, 0, 0xffffffff, "an event without a city");
    Wr<s16>(0xdb7b40 + 0x9c * 7 + 0x78, 140);
    Case(kCompany, 0, 7, 0, 0xffffffff, "0x8c without a city");
    Wr<s16>(0xdb7b40 + 0x9c * 7 + 0x78, 5);
    Case(kCompany, 0, 7, 0, 0xffffffff, "past the count");
    Wr<s16>(0xdb7b40 + 0x9c * 7 + 0x78, -1);
    Case(kCompany, 0, 7, 0, 0xffffffff, "no event");

    const u32 c = City(3);
    Wr<u8>(c + 0x60 + 5, 0x80);
    Case(kGoods, c, 5, 0, 1, "the good's byte");
    Case(kGoods, c, 6, 0, 0, "another good's");
    Case(kGoods, c, -2, 0, 0xffffff00, "eax is the good, al the answer");
    Wr<s32>(c + 0x170, 1);
    Wr<u8>(c + 5, 1);
    for (int kind = 0; kind < 9; ++kind) {
        Wr<u8>(c + 2, static_cast<u8>(kind));
        Case(kOpen, c, 0, 0, kind != 0 && kind != 5 && kind != 6, "the city's kind");
        Case(kVisible, c, 0, 0, kind < 4 || kind > 6, "the city's kind");
        Case(kActive, c, 0, 0, kind != 0 && kind != 5 && kind != 6, "the city's kind");
        Case(kEither, c, 0, 0, kind != 5 && kind != 6, "the city's kind");
    }
    Wr<u8>(c + 0x174, 4);
    Case(kOpen, c, 0, 0, 0, "flag 4");
    Case(kVisible, c, 0, 0, 0, "flag 4");
    Wr<u8>(c + 0x174, 0xfb);
    Case(kOpen, c, 0, 0, 1, "every flag but 4");
    Case(kVisible, c, 0, 0, 1, "every flag but 4");
    Wr<s32>(c + 0xd4, 1);
    Case(kOpen, c, 0, 0, 0, "+0xd4 is 1");
    Wr<s32>(c + 0x170, 0);
    Case(kOpen, c, 0, 0, 0, "not in use");
    Case(kVisible, c, 0, 0, 0, "not in use");
    Wr<s32>(c + 0x1e8, -7);
    Wr<s32>(c + 0x1ec, 1);
    Wr<s32>(c + 0x1f0, 20);
    Wr<s32>(c + 0x1f4, 300);
    Case(kStrength, c, 0, 0, static_cast<u32>(-7), "+0x1e8");
    Case(kThreeFifths, c, 0, 0, static_cast<u32>(-4), "three fifths, towards 0");
    Case(kThreeSum, c, 0, 0, 321, "the three after it");
    Wr<u32>(c + 0x1e8, 0x7fffffff);
    Case(kThreeFifths, c, 0, 0, 0x19999999, "three times it wraps around");
    for (u32 i = 0; i < 4; ++i) {
        Wr<u8>(c + 0xbc + i, static_cast<u8>(10 + i));
        Wr<u8>(c + 0xc4 + i, static_cast<u8>(20 + i));
    }
    for (int good : {9, 10, 11, 12, 13, 14, 19, 20, 23, 24, 266, -1}) {
        Case(kBc, c, good, 0, good >= 10 && good <= 13, "the four bytes at +0xbc");
        Case(kC4, c, good, 0, good >= 20 && good <= 23, "the four bytes at +0xc4");
    }
    Wr<u8>(MapObject(9), 1);
    Wr<u8>(MapObject(9) + 0x18, 3);
    Case(kMapCity, MapObject(9), 0, 0, c, "the object's city");
    Case(kMapBc, 0, 9, 13, 1, "a good its city has");
    Case(kMapBc, 0, 9, 14, 0, "a good it has not");
    Case(kMapC4, 0, 9, 20, 1, "a good its city has");
    Case(kMapC4, 0, 9, 24, 0, "a good it has not");
    Wr<u8>(c + 0xa8 + 13, 77);
    Case(kMapA8, 0, 9, 77, 1, "the last of the fourteen bytes");
    Case(kMapA8, 0, 9, 10, 0, "a value past them"); // +0xbc is past the fourteen
    Wr<u8>(MapObject(9) + 0x18, 22);
    Case(kMapCity, MapObject(9), 0, 0, 0, "no city 22");
    Wr<u8>(MapObject(9) + 0x18, 3);
    Wr<u8>(MapObject(9), 2);
    Case(kMapCity, MapObject(9), 0, 0, 0, "an object that is no city");
    Case(kMapA8, 0, 9, 77, 0, "an object that is no city");
    Case(kMapBc, 0, 9, 13, 0, "an object that is no city");
    Case(kMapC4, 0, 9, 20, 0, "an object that is no city");

    const u32 g = kLitGoals + 76;
    Wr<s32>(g, 4);
    Case(kGoalEvent, g, 0, 0, 0x917500, "a goal's event in another state: eax its address");
    Wr<s16>(Event(4) + 0x30, 10);
    Case(kGoalEvent, g, 0, 0, 0x917501, "in state 10");
    Wr<s32>(g, 5);
    Case(kGoalEvent, g, 0, 0, 0, "past the count");
    Wr<s32>(g, -2);
    Case(kGoalEvent, g, 0, 0, 0xffffff00, "below 0: eax is the number, al 0");
    Wr<s32>(g, 140);
    Case(kGoalEvent, g, 0, 0, 0x91b700, "0x8c");
    Wr<s32>(g, 21);
    Case(kGoalCity, g, 0, 0, 0x8fe900, "a goal's city: eax its address");
    Wr<s32>(City(21) + 0xd4, 2);
    Case(kGoalCity, g, 0, 0, 0x8fe901, "its +0xd4 is 2");
    Wr<s32>(g, 22);
    Case(kGoalCity, g, 0, 0, 1, "no city");
    Wr<s32>(g, -2);
    Case(kGoalCity, g, 0, 0, 0xffffff01, "no city: eax is the number, al 1");

    const u32 r = kLitRoutes + 324 * 5;
    Wr<u8>(r, 200);
    Wr<s32>(r + 0x134, 7);
    Case(kRoute, r, 0, 0, 7, "a route's time");
    Wr<s32>(r + 0x134, 1);
    Case(kRoute, r, 0, 0, 2, "at least 2");
    Wr<s32>(r + 0x134, -900);
    Case(kRoute, r, 0, 0, 2, "below 0");

    // Values that only the right width and sign tell apart.
    Clear();
    Wr<s32>(kLitList, 5);
    Wr<u8>(Event(2) + 2, 2);
    Wr<s16>(Event(2) + 0x58, 0x100);
    Case(kEventCity, Event(2), 0, 0, 0, "city 0x100, not 0");
    Wr<s16>(Event(2) + 0x58, -300);
    Case(kEventCity, Event(2), 0, 0, 0, "city -300");
    Wr<u8>(0x632710 + 3 * 20, 1);
    Wr<u8>(Event(3) + 2, 3);
    Wr<s16>(Event(3) + 0x1c, 0x115);
    Case(kEventCity, Event(3), 0, 0, 0, "+0x1c is 0x115, not 0x15");

    Wr<s16>(0x902928, -1200);
    Wr<s16>(Event(1) + 0x14, 0x102);
    Wr<s32>(0x91ec04, -1200 + 0x102);
    Wr<s32>(0x91ec08, 5);
    Wr<u8>(Event(1) + 3, 5);
    Wr<s16>(Event(1) + 0x2c, 0x100);
    Case(kDue, Event(1), 0, 0, 1, "the year's word");
    Case(kNotYet, Event(1), 0, 0, 0, "the year's word");
    Wr<s32>(0x91ec08, 6);
    Case(kUnderWay, Event(1), 0, 0, 1, "+0x2c is a word");
    Wr<s32>(0x91ec08, 5);
    Case(kMonths, Event(1), 0, 0, 0x100, "+0x2c is a word");
    Wr<s16>(Event(1) + 0x2c, -1);
    Case(kUnderWay, Event(1), 0, 0, 0, "+0x2c below 0: over");
    Case(kMonths, Event(1), 0, 0, 0xffffffff, "+0x2c below 0");
    Wr<u8>(Event(1) + 3, 0x85);
    Case(kDue, Event(1), 0, 0, 0, "the month's byte has no sign");
    Case(kNotYet, Event(1), 0, 0, 1, "the month's byte has no sign");
    Case(kMonths, Event(1), 0, 0, 0x7f, "the month's byte has no sign");
    Wr<s32>(0x91ec08, 0x185);
    Case(kDue, Event(1), 0, 0, 0, "the month now is a dword");
    Case(kNotYet, Event(1), 0, 0, 0, "the month now is a dword");
    Wr<s32>(0x91ec08, -2);
    Case(kNotYet, Event(1), 0, 0, 1, "the month now has a sign");
    Wr<s16>(Event(1) + 0x14, -3);
    Wr<s32>(0x91ec04, -1203);
    Wr<s32>(0x91ec08, 0x85);
    Case(kDue, Event(1), 0, 0, 1, "years below 0");
    Wr<s32>(0x91ec04, 4);
    Case(kNotYet, Event(1), 0, 0, 0xfffffb00, "the event's year below 0, now above");
    Wr<s32>(0x91ec04, static_cast<s32>(0x80000000u));
    Case(kNotYet, Event(1), 0, 0, 0xfffffb01, "now far below");
    Case(kMonths, Event(1), 0, 0, 0xffffc79b, "twelve times the years wraps around");

    Wr<u8>(Event(3) + 2, 1);
    Wr<u8>(Event(3) + 0x32, 1);
    Wr<s16>(Event(3) + 0x2c, 5);
    Wr<s16>(Event(3) + 0x2e, 0x104);
    Wr<s16>(Event(3) + 0x30, 0x101);
    Case(kProgress, Event(3), 0, 0, 0, "+0x2e and +0x30 are words");
    Wr<s16>(Event(3) + 0x2c, 0x105);
    Case(kProgress, Event(3), 0, 0, 1, "+0x2c is a word");
    Wr<u8>(Event(3) + 2, 4);
    Wr<u8>(Event(3) + 0x32, 0);
    Wr<s16>(Event(3) + 0x30, 0x10a);
    Case(kProgress, Event(3), 0, 0, 0, "state 0x10a is not 10");
    Wr<u8>(Event(3) + 2, 26);
    Wr<s16>(Event(3) + 0x30, 0x100);
    Case(kProgress, Event(3), 0, 0, 1, "state 0x100 is not 0");
    Wr<s16>(Event(4) + 0x30, 0x10a);
    Wr<s32>(kLitGoals, 4);
    Case(kGoalEvent, kLitGoals, 0, 0, 0x917500, "state 0x10a is not 10");
    Wr<s16>(Event(1) + 12, 1);
    Case(kAmount, Event(1), 0x117, 0, 100, "good 0x117 is not 0x17");
    Case(kAmount, Event(1), 0x118, 0, 100, "good 0x118 is not 0x18");
    Case(kAmount, Event(1), 0x113, 0, 100, "good 0x113 is not 0x13");

    Wr<s32>(kLitList, -1);
    Case(kByNumber, kNoSelf, 3, 0, 0, "a count below 0");
    Case(kByNumber, kNoSelf, 0x7fffffff, 0, 0, "the largest number");
    Case(kByNumber, kNoSelf, static_cast<int>(0x80000000u), 0, 0, "the smallest number");
    Case(kFilter, kLitList, 3, 0, 0, "a count below 0");
    Wr<s16>(kLitMessages + 0x28, 3);
    Case(kOfMessage, kLitList, static_cast<int>(kLitMessages), 0, 0, "a count below 0");
    Wr<s16>(0xdb7b40 + 0x9c * 7 + 0x78, 3);
    Case(kCompany, 0, 7, 0, 0xffffffff, "a count below 0");
    Case(kGoalEvent, kLitGoals, 0, 0, 0, "a count below 0");
    Wr<s32>(0x632708, 141);
    Case(kFilter, kLitList, 140, 0, 0, "0x8c below the filter's first");
    // The list is this, wherever it is: the count and the events are read from it.
    const u32 other = 0x700000;
    Wr<s32>(0x632708, 0);
    Wr<s32>(other, 4);
    Wr<u8>(other + 4 + 3 * 124 + 2, 2);
    Wr<u8>(other + 4 + 140 * 124 + 2, 2);
    Case(kFilter, other, 3, 0, 0, "another list's event of kind 2");
    Case(kFilter, other, 140, 0, 0, "another list's 0x8c");
    Case(kFilter, other, 2, 0, 1, "another list's event of another kind");
    Case(kOfMessage, other, static_cast<int>(kLitMessages), 0, other + 4 + 3 * 124, "another list's event");
    std::memset(Mem(other), 0, 4 + 124 * 141);

    const u32 fourth = City(4);
    Wr<s32>(fourth + 0x170, 0x100);
    for (int kind : {9, 0x80, 0x84, 0x85, 0x86, 255}) {
        Wr<u8>(fourth + 2, static_cast<u8>(kind));
        Case(kOpen, fourth, 0, 0, 1, "a kind past the known ones; +0x170 is a dword");
        Case(kVisible, fourth, 0, 0, 1, "a kind past the known ones; +0x170 is a dword");
    }
    Wr<s32>(fourth + 0xd4, 0x101);
    Case(kOpen, fourth, 0, 0, 1, "+0xd4 is 0x101, not 1");
    Wr<s32>(kLitGoals, 4);
    Wr<s32>(fourth + 0xd4, 0x102);
    Case(kGoalCity, kLitGoals, 0, 0, City(4) & ~0xffu, "+0xd4 is 0x102, not 2");
    Wr<u8>(fourth + 0xbc, 0xff);
    Wr<u8>(fourth + 0xc4 + 3, 0xff);
    Wr<u8>(fourth + 0xa8, 0xff);
    Wr<u8>(MapObject(9), 1);
    Wr<u8>(MapObject(9) + 0x18, 4);
    for (int v : {255, -1}) {
        Case(kBc, fourth, v, 0, v == 255, "a byte of the list has no sign");
        Case(kC4, fourth, v, 0, v == 255, "a byte of the list has no sign");
        Case(kMapA8, 0, 9, v, v == 255, "a byte of the list has no sign");
    }
    // Numbers outside the arrays read what lies there.
    Wr<u8>(MapObject(-1), 1);
    Wr<u8>(MapObject(-1) + 0x18, 4);
    Case(kMapA8, 0, -1, 255, 1, "an object before the first");
    Case(kMapBc, 0, -1, 255, 1, "an object before the first");
    Case(kMapC4, 0, -1, 255, 1, "an object before the first");
    Wr<u8>(MapObject(-1), 0);
    Wr<s32>(kLitList, 5);
    Wr<s16>(0xdb7b40 - 0x9c + 0x78, 2);
    Wr<s16>(Event(2) + 0x58, 4);
    Wr<u8>(fourth + 4, 33);
    Case(kCompany, 0, -1, 0, 33, "a company before the first");
    Wr<s16>(0xdb7b40 - 0x9c + 0x78, 0);
}

void RandomState()
{
    Clear();
    for (int kind = 0; kind < 256; ++kind) {
        Wr<u8>(0x632710 + static_cast<u32>(kind) * 20, static_cast<u8>(Pick({0, 1, 1, 200})));
        Wr<u8>(0x632711 + static_cast<u32>(kind) * 20, static_cast<u8>(Pick({0, 0, 1, 3})));
    }
    const int count = Pick({0, 1, 20, 60, 139, 150, -1});
    Wr<s32>(kLitList, count);
    Wr<s32>(0x632708, Pick({-1, 0, 3, 50, 140}));
    Wr<u8>(0x91bcb4, static_cast<u8>(Pick({0, 1, 8})));
    Wr<u8>(0x91bcbb, static_cast<u8>(Rnd(0, 255)));
    Wr<s16>(0x902928, static_cast<s16>(Pick({-1200, -800, 5})));
    Wr<s32>(0x91ec04, Rd<s16>(0x902928) + Rnd(0, 8));
    Wr<s32>(0x91ec08, Pick({Rnd(0, 11), Rnd(0, 11), -2, 0x105}));
    for (int i = 0; i < 150; ++i) {
        const u32 e = Event(i);
        Fill(e, 124);
        Wr<s16>(e, static_cast<s16>(OneIn(5) ? -1 : i));
        Wr<u8>(e + 2, static_cast<u8>(Pick({0, 1, 1, 1, 2, 2, 4, 26, 30, Rnd(0, 255)})));
        Wr<u8>(e + 3, static_cast<u8>(OneIn(8) ? Rnd(0, 255) : Rnd(0, 12)));
        Wr<u16>(e + 4, static_cast<u16>(Pick({0x18, 0x18, 3, 0x118})));
        Wr<s16>(e + 0x14, static_cast<s16>(OneIn(8) ? Rnd(-600, 600) : Rnd(0, 8)));
        Wr<s16>(e + 0x1c, static_cast<s16>(OneIn(8) ? Rnd(-600, 600) : Rnd(-2, 24)));
        Wr<u32>(e + 0x28, static_cast<u32>(Pick({0, 0, 1, 4, 5, 0x40, 0x20000, 0x20001, 0x100})));
        Wr<s16>(e + 0x2c, static_cast<s16>(OneIn(8) ? Rnd(-600, 600) : Rnd(-1, 30)));
        Wr<s16>(e + 0x2e, static_cast<s16>(OneIn(8) ? Rnd(-600, 600) : Rnd(-1, 30)));
        Wr<s16>(e + 0x30, static_cast<s16>(Pick({0, 1, 2, 10, 0x100, 0x101, 0x10a})));
        Wr<u8>(e + 0x32, static_cast<u8>(Pick({0, 1, 7})));
        Wr<s16>(e + 0x58, static_cast<s16>(OneIn(8) ? Rnd(-600, 600) : Rnd(-2, 24)));
        Wr<u8>(e + 0x60, static_cast<u8>(Pick({0, 1, 2, 3, 7, 8, 9, 9})));
    }
    for (int i = 0; i < 22; ++i) {
        const u32 c = City(i);
        Fill(c, 572);
        Wr<u8>(c + 2, static_cast<u8>(Pick({0, 1, 2, 3, 4, 5, 6, 7, 8, Rnd(9, 255)})));
        Wr<s32>(c + 0x170, Pick({0, 1, 1, 1, -5, 0x100}));
        Wr<s32>(c + 0xd4, Pick({0, 1, 2, 0x101, 0x102}));
        for (u32 k = 0; k < 32; ++k) {
            Wr<u8>(c + 0xa8 + k, static_cast<u8>(OneIn(8) ? Rnd(128, 255) : Rnd(0, 30)));
        }
    }
    for (int i = 0; i < 200; ++i) {
        Fill(MapObject(i), 72);
        Wr<u8>(MapObject(i), static_cast<u8>(Pick({0, 1, 1, 1, 2})));
        Wr<u8>(MapObject(i) + 0x18, static_cast<u8>(Pick({Rnd(0, 21), Rnd(0, 21), 22, 255})));
    }
    Fill(kLitRoutes, 324 * 232);
    for (u32 i = 0; i < 101; ++i) {
        Wr<s16>(0xdb7b40 + i * 0x9c + 0x78, static_cast<s16>(Pick({-1, 140, Rnd(0, 149), Rnd(0, 149), 300})));
    }
    for (u32 i = 0; i < 8; ++i) {
        Wr<s16>(kLitMessages + i * 60 + 0x28, static_cast<s16>(Pick({-1, 140, Rnd(0, 149), Rnd(0, 149), 300})));
    }
    for (u32 i = 0; i < 6; ++i) {
        Wr<s32>(kLitGoals + i * 76, Pick({-1, 140, Rnd(0, 21), Rnd(0, 21), Rnd(0, 149), 300}));
    }
}

} // namespace

int main()
{
    Begin(kAll.size());
    const struct {
        DWORD at;
        const void *to;
    } jumps[] = {
        {0x468140, reinterpret_cast<const void *>(&FFlagA)},   {0x4681b0, reinterpret_cast<const void *>(&FFlagB)},
        {0x4681c0, reinterpret_cast<const void *>(&FHasCity)}, {0x46d900, reinterpret_cast<const void *>(&FByNumber)},
        {0x46e160, reinterpret_cast<const void *>(&FEventCity)}, {0x471f60, reinterpret_cast<const void *>(&FNotYet)},
        {0x42c9c0, reinterpret_cast<const void *>(&FOpen)},    {0x42c9f0, reinterpret_cast<const void *>(&FActive)},
        {0x42cae0, reinterpret_cast<const void *>(&FVisible)}, {0x42e270, reinterpret_cast<const void *>(&FBc)},
        {0x42e2a0, reinterpret_cast<const void *>(&FC4)},      {0x4621b0, reinterpret_cast<const void *>(&FMapCity)},
    };
    for (const auto &j : jumps) {
        WriteJump(j.at, j.to);
    }
    Registrations(kAll, kLiterals);
    HandCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 60; ++state) {
        RandomState();
        ReadOnly(true);
        for (std::size_t f = 0; f < kAll.size(); ++f) {
            for (int i = 0; i < 150; ++i) {
                u32 self = kNoSelf;
                int a = 0, b = 0;
                switch (static_cast<Fn>(f)) {
                case kByNumber: a = Pick({Rnd(-2, 160), Rnd(0, 149), 140}); break;
                case kFilter: self = kLitList; a = Pick({Rnd(-2, 160), Rnd(0, 149), 140}); break;
                case kOfMessage: self = kLitList; a = static_cast<int>(kLitMessages) + Rnd(0, 7) * 60; break;
                case kCompany: a = Rnd(-1, 101); break;
                case kOtherLive: self = Event(Rnd(0, 149)); a = Pick({Rnd(-2, 160), Rnd(0, 149), Rd<s16>(self)}); break;
                case kDue: self = Event(Rnd(0, 149)); a = Pick({0, 0, 1, 0x100}); break;
                case kAmount: self = Event(Rnd(0, 149)); a = Pick({Rnd(0, 30), 19, 23, 24}); break;
                case kGoods: case kOpen: case kActive: case kVisible: case kEither: case kStrength: case kThreeFifths:
                case kThreeSum: case kBc: case kC4: self = City(Rnd(0, 21)); a = OneIn(4) ? Rnd(-130, 255) : Rnd(-1, 35); break;
                case kMapA8: case kMapBc: case kMapC4: a = Rnd(-2, 201); b = OneIn(4) ? Rnd(-130, 255) : Rnd(-1, 35); break;
                case kMapCity: self = MapObject(Rnd(0, 199)); break;
                case kGoalEvent: case kGoalCity: self = kLitGoals + static_cast<u32>(Rnd(0, 5)) * 76; break;
                case kRoute: self = kLitRoutes + static_cast<u32>(Rnd(0, 231)) * 324; break;
                default: self = Event(Rnd(0, 149)); break;
                }
                ++compared;
                wrong += !Against(kAll, f, self, a, b, nullptr);
            }
        }
        ReadOnly(false);
    }
    char line[160];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model (result, callees' calls; nothing "
                  "written), %ld wrong", compared, wrong);
    Check(wrong == 0, line);
    return End(kAll);
}
