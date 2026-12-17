// Offline test of games/zeus/reimpl/event_god_queries: our queries of events, gods, building types and figures against
// what the disassembly of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// says they do (test_query_harness.h). The test writes the game's addresses, and the index and jump tables of the
// original's switches, as literals of its own. This checks our code against our reading of the original; that it is
// the same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/event_god_queries.h"

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitEvents = 0x9173f4, kLitBuildings = 0x92e658, kLitFigures = 0xdbd788, kLitRoutes = 0xe7aec8;
constexpr u32 kGods = 0x700000; // a god's record wherever the caller keeps it: only +0x14 is read
u32 Event(int i) { return kLitEvents + static_cast<u32>(i) * 124; }
u32 Building(int i) { return kLitBuildings + static_cast<u32>(i) * 280; }
u32 Figure(int i) { return kLitFigures + static_cast<u32>(i) * 388; }
u32 Route(int i) { return kLitRoutes + static_cast<u32>(i) * 500; }
u32 God(int i) { return kGods + static_cast<u32>(i) * 0x40; }

constexpr u32 kJunk = 0x5a5a5a00;

// --- the fakes of the two callees (both ours, reached through their addresses); each answers from its own model and
// leaves junk above al, which a caller that looked at it would carry into its result.

// 0x477d20: al = whether the kind (+2) is 1 or 0x1e.
int __thiscall FIsKind1(void *s)
{
    g_calls.push_back({0x477d20, Where(s), 0, 0});
    const u32 kind = Rd<u8>(Where(s) + 2);
    return static_cast<int>(kJunk | static_cast<u32>(kind == 1 || kind == 0x1e));
}
// 0x47f630: a small model of its own: al is the event's byte +0x34, as it is.
int __thiscall FProgress(void *s)
{
    g_calls.push_back({0x47f630, Where(s), 0, 0});
    return static_cast<int>(AlIn(kJunk, Rd<u8>(Where(s) + 0x34)));
}

// --- the models (the second way: the original's index and jump tables as data)

int MIsKind1(u32 e, int, int)
{
    const u8 kind = Rd<u8>(e + 2);
    return kind == 0x01 || kind == 0x1e;
}
// 0x4714f0: the bytes at 0x471548 index the targets at 0x47153c: 0x471524 (ask 0x47f630), 0x471532 (1), 0x471536 (0).
int MKind1On(u32 e, int, int)
{
    if ((FIsKind1(Self(e)) & 0xff) == 0 || Rd<u8>(e + 0x32) == 0 || (Rd<u32>(e + 0x28) & 0x40000u) != 0) {
        return 0;
    }
    static const u8 kIndex[11] = {0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2};
    const u32 stage = static_cast<u32>(static_cast<s32>(Rd<s16>(e + 0x30)));
    if (stage >= 11) {
        return 0;
    }
    if (kIndex[stage] == 0) {
        return (FProgress(Self(e)) & 0xff) != 0;
    }
    return kIndex[stage] == 1;
}
int MField2e(u32 e, int, int) { return Rd<s16>(e + 0x2e); }
// 0x471560: the bytes at 0x4715a8 index the targets at 0x471598: 0x471585 (ask), 0x471593 (0), 0x471590 (1), 0x471593.
int MKind4On(u32 e, int, int)
{
    if (Rd<u8>(e + 2) != 4 || Rd<u8>(e + 0x32) == 0) {
        return 0;
    }
    static const u8 kIndex[12] = {0, 3, 3, 1, 3, 3, 1, 1, 3, 3, 1, 2};
    const u32 stage = static_cast<u32>(static_cast<s32>(Rd<s16>(e + 0x30)));
    if (stage >= 12) {
        return 0;
    }
    if (kIndex[stage] == 0) {
        return (FProgress(Self(e)) & 0xff) != 0;
    }
    return kIndex[stage] == 2;
}
// 0x4e6040: the targets at 0x4e6070 by number, each target's value.
int MGodBase(u32 g, int, int)
{
    // 0: 0x4e604f (0x1a), 1: 0x4e6055 (0x7a), 2: 0x4e605b (0x20), 3: 0x4e6061 (0x14), 4: 0x4e6067 (0xe)
    static const u8 kTarget[14] = {0, 4, 4, 4, 4, 1, 3, 2, 3, 2, 0, 3, 3, 4};
    static const int kValue[5] = {0x1a, 0x7a, 0x20, 0x14, 0xe};
    const u32 n = Rd<u32>(g + 0x14);
    return n < 14 ? kValue[kTarget[n]] : 0xe;
}
// 0x4e60b0: the targets at 0x4e611c; each gives one of two values by the flag's low byte.
int MGodFlag(u32 g, int flag, int)
{
    // 0: 0x4e60bf, 1: 0x4e60d0, 2: 0x4e60e1, 3: 0x4e60f2, 4: 0x4e6103
    static const u8 kTarget[14] = {0, 1, 1, 1, 1, 2, 4, 3, 4, 3, 0, 4, 4, 1};
    static const u32 kAnd[5] = {0xc, 6, 0x3c, 0xf, 9}, kBase[5] = {0x18, 0xc, 0x78, 0x1e, 0x12};
    const u32 n = Rd<u32>(g + 0x14);
    if (n >= 14) {
        return 0xc;
    }
    const u32 borrow = (static_cast<u32>(flag) & 0xffu) != 0 ? 0xffffffffu : 0u;
    return static_cast<int>((borrow & kAnd[kTarget[n]]) + kBase[kTarget[n]]);
}
s32 TypeOf(int b) { return Rd<s16>(Building(b) + 0x10); }
int M2c2d85(u32, int b, int)
{
    const s32 t = TypeOf(b);
    return static_cast<int>(AlIn(static_cast<u32>(t), t == 0x2c || t == 0x2d || t == 0x85));
}
int ModelType29or36(u32, int b, int)
{
    const s32 t = TypeOf(b);
    return static_cast<int>(AlIn(static_cast<u32>(t), t == 0x29 || t == 0x36));
}
// 0x4e9000: the bytes at 0x4e9040 (0 for 0x4e9031, which gives 1; 1 for 0x4e9034, 0), 0x81 of them.
int MSet4f(u32, int b, int)
{
    const u32 k = static_cast<u32>(TypeOf(b) - 0x4f);
    bool in = false;
    for (u32 t : {0x4fu, 0x50u, 0x51u, 0x52u, 0xcau, 0xcbu, 0xcdu, 0xcfu}) {
        in = in || k == t - 0x4fu;
    }
    return static_cast<int>(AlIn(k, in));
}
int MLived(u32, int b, int)
{
    const u32 at = Building(b);
    const s32 t = TypeOf(b);
    return static_cast<int>(AlIn(at, t >= 2 && t <= 14 && Rd<u16>(at + 0x1c) != 0 && Rd<u8>(at + 0x85) == 0));
}
// 0x4e2800: the directions 0 .. 7 move the tile as the targets at 0x4e28b0 do; the map is 228 tiles wide.
int MAhead(u32, int f, int steps)
{
    static const s32 kMove[8] = {-228, -227, 1, 229, 228, 227, -1, -229};
    const u32 at = Figure(f);
    const s32 route = Rd<s16>(at + 0x3a), place = Rd<s16>(at + 0x3c), length = Rd<s16>(at + 0x3e);
    if (route == 0 || place >= length) {
        return 0;
    }
    const s32 want = static_cast<s32>(static_cast<u32>(place) + static_cast<u32>(steps));
    const s32 end = want < length - 1 ? want : length - 1;
    u32 tile = Rd<u32>(at + 0x20);
    for (s32 i = place; i < end; ++i) {
        const u8 d = Rd<u8>(Route(route) + static_cast<u32>(i));
        tile += d < 8 ? static_cast<u32>(kMove[d]) : 0u;
    }
    return static_cast<int>(tile);
}
// 0x4e9290: the targets at 0x4e92cc by kind: 0x4e92b1 10, 0x4e92b7 25, 0x4e92bd 33, 0x4e92c3 50, 0x4e92c9 0.
int MPercent(u32, int f, int)
{
    static const int kValue[14] = {10, 25, 33, 50, 50, 0, 10, 0, 50, 25, 25, 33, 33, 33};
    const u32 kind = Rd<u8>(Figure(f) + 0xb);
    return kind < 14 ? kValue[kind] : 0;
}

// --- the functions

template <int(__thiscall *F)(void *)> int Method(u32 s, int, int) { return F(Self(s)); }
template <int(__thiscall *F)(void *, int)> int MethodOne(u32 s, int a, int) { return F(Self(s), a); }
template <int(__cdecl *F)(int)> int FunctionOne(u32, int a, int) { return F(a); }
template <int(__cdecl *F)(int, int)> int FunctionTwo(u32, int a, int b) { return F(a, b); }

constexpr ri::Conv T = ri::Conv::kThiscall, C = ri::Conv::kCdecl;
constexpr ri::Kind P = ri::Kind::kPure;
enum Fn {
    kIsKind1, kKind1On, kField2e, kKind4On, kGodBase, kGodFlag, k2c2d85, k2936, kSet4f, kLived, kAhead, kPercent,
};
const std::vector<Entry> kAll = {
    {&zr::kEventIsType1Or1e, Method<zr::EventIsType1Or1e>, MIsKind1, "event_is_kind1", 0x477d20, T, 0, P, 0xff, 4},
    {&zr::kEventType1Active, Method<zr::EventType1Active>, MKind1On, "event_kind1_on", 0x4714f0, T, 0, P, 0xff, 11},
    {&zr::kEventField2e, Method<zr::EventField2e>, MField2e, "event_field_2e", 0x46d940, T, 0, P, ~0u, 0},
    {&zr::kEventType4Active, Method<zr::EventType4Active>, MKind4On, "event_kind4_on", 0x471560, T, 0, P, 0xff, 9},
    {&zr::kGodBaseValue, Method<zr::GodBaseValue>, MGodBase, "god_base_value", 0x4e6040, T, 0, P, ~0u, 7},
    {&zr::kGodValueByFlag, MethodOne<zr::GodValueByFlag>, MGodFlag, "god_value_flag", 0x4e60b0, T, 1, P, ~0u, 7},
    {&zr::kBuildingIsType2c2d85, FunctionOne<zr::BuildingIsType2c2d85>, M2c2d85, "bld_type_2c_85", 0x4e8f20, C, 1, P,
     ~0u, 6},
    {&zr::kBuildingIsType2936, FunctionOne<zr::BuildingIsType2936>, ModelType29or36, "bld_type_29_36", 0x4e8fb0, C, 1, P, ~0u, 4},
    {&zr::kBuildingIsTypeSet4f, FunctionOne<zr::BuildingIsTypeSet4f>, MSet4f, "bld_type_set_4f", 0x4e9000, C, 1, P, ~0u,
     4},
    {&zr::kBuildingIsLivedHouse, FunctionOne<zr::BuildingIsLivedHouse>, MLived, "bld_house_lived", 0x4e9100, C, 1, P,
     ~0u, 8},
    {&zr::kFigureRouteTileAhead, FunctionTwo<zr::FigureRouteTileAhead>, MAhead, "fig_route_ahead", 0x4e2800, C, 2, P,
     ~0u, 20},
    {&zr::kFigureKindPercent, FunctionOne<zr::FigureKindPercent>, MPercent, "fig_kind_pct", 0x4e9290, C, 1, P, ~0u, 7},
};

// As the disassembly gives them: the first eight bytes, the functions called, the memory declared (none: all pure).
const std::vector<Literal> kLiterals = {
    {0x477d20, {0x8a, 0x41, 0x02, 0x3c, 0x01, 0x74, 0x07, 0x3c}, {}, {}},
    {0x4714f0, {0x56, 0x8b, 0xf1, 0xe8, 0x28, 0x68, 0x00, 0x00}, {0x477d20, 0x47f630}, {}},
    {0x46d940, {0x0f, 0xbf, 0x41, 0x2e, 0xc3, 0x90, 0x90, 0x90}, {}, {}},
    {0x471560, {0x80, 0x79, 0x02, 0x04, 0x75, 0x2d, 0x8a, 0x41}, {0x47f630}, {}},
    {0x4e6040, {0x8b, 0x41, 0x14, 0x83, 0xf8, 0x0d, 0x77, 0x1f}, {}, {}},
    {0x4e60b0, {0x8b, 0x41, 0x14, 0x83, 0xf8, 0x0d, 0x77, 0x5c}, {}, {}},
    {0x4e8f20, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, {}, {}},
    {0x4e8fb0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, {}, {}},
    {0x4e9000, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, {}, {}},
    {0x4e9100, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, {}, {}},
    {0x4e2800, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04}, {}, {}},
    {0x4e9290, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, {}, {}},
};

void Case(Fn f, u32 self, int a, int b, u32 eax, const char *what)
{
    ReadOnly(true);
    Against(kAll, static_cast<std::size_t>(f), self, a, b, what, &eax);
    ReadOnly(false);
}
// The calls the callees got in the last Against of ours: checked against the model's there; here against a literal.
void CaseCalls(Fn f, u32 self, u32 eax, std::initializer_list<u32> who, const char *what)
{
    ReadOnly(true);
    g_calls.clear();
    const u32 got = static_cast<u32>(kAll[static_cast<std::size_t>(f)].ours(self, 0, 0));
    std::vector<Call> calls = g_calls;
    ReadOnly(false);
    bool ok = ((got ^ eax) & kAll[static_cast<std::size_t>(f)].reg->compare.mask) == 0 && calls.size() == who.size();
    std::size_t k = 0;
    for (u32 w : who) {
        ok = ok && calls[k].who == w && calls[k].self == self;
        ++k;
    }
    char line[240];
    std::snprintf(line, sizeof line, "%s: %s = 0x%08x, the callees called in order", what,
                  kAll[static_cast<std::size_t>(f)].name, static_cast<unsigned>(got));
    Check(ok, line);
    Case(f, self, 0, 0, eax, what);
}

void Clear()
{
    const struct {
        u32 low, size;
    } parts[] = {{kLitEvents - 124, 124 * 152}, {kGods, 0x40 * 40}, {kLitBuildings - 280, 280 * 202},
                 {kLitFigures - 388, 388 * 202}, {kLitRoutes - 500 - 0x8000, 500 * 64 + 0x10000}};
    for (const auto &p : parts) {
        std::memset(Mem(p.low), 0, p.size);
    }
}

// The cases by hand: eax is the original's, worked out from the instructions.
void HandCases()
{
    Clear();
    const u32 e = Event(3);
    Wr<u8>(e + 3, 0x77); // the byte after the kind
    for (int kind : {0, 1, 2, 4, 0x1d, 0x1e, 0x1f, 0x81, 0x9e, 0xff}) {
        Wr<u8>(e + 2, static_cast<u8>(kind));
        Case(kIsKind1, e, 0, 0, kind == 1 || kind == 0x1e, "the kind's byte");
    }

    // 0x4714f0
    Wr<u8>(e + 2, 2);
    Wr<u8>(e + 0x32, 1);
    Wr<s16>(e + 0x30, 1);
    CaseCalls(kKind1On, e, 0, {0x477d20}, "kind 2");
    Wr<u8>(e + 2, 1);
    Wr<u8>(e + 0x32, 0);
    CaseCalls(kKind1On, e, 0, {0x477d20}, "+0x32 is 0");
    Wr<u8>(e + 0x32, 0x80);
    Wr<u32>(e + 0x28, 0x40000);
    CaseCalls(kKind1On, e, 0, {0x477d20}, "flag 0x40000");
    Wr<u32>(e + 0x28, 0xfffbffff);
    CaseCalls(kKind1On, e, 1, {0x477d20}, "every flag but 0x40000, stage 1");
    Wr<u8>(e + 2, 0x1e);
    CaseCalls(kKind1On, e, 1, {0x477d20}, "kind 0x1e, stage 1");
    Wr<s16>(e + 0x30, 0);
    Wr<u8>(e + 0x34, 0);
    CaseCalls(kKind1On, e, 0, {0x477d20, 0x47f630}, "stage 0: 0x47f630 says no (junk above al)");
    Wr<u8>(e + 0x34, 0x80);
    CaseCalls(kKind1On, e, 1, {0x477d20, 0x47f630}, "stage 0: 0x47f630 says yes");
    for (int stage : {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, -1, 0x100, 0x101, -0x8000}) { // every entry of 0x471548 but 0, 1
        Wr<s16>(e + 0x30, static_cast<s16>(stage));
        CaseCalls(kKind1On, e, 0, {0x477d20}, "another stage");
    }

    // 0x46d940
    Wr<s16>(e + 0x2e, static_cast<s16>(0x8001));
    Case(kField2e, e, 0, 0, 0xffff8001, "+0x2e has a sign");
    Wr<s16>(e + 0x2e, 0x7fff);
    Case(kField2e, e, 0, 0, 0x7fff, "+0x2e, the largest");

    // 0x471560
    Wr<u8>(e + 2, 1);
    Wr<u8>(e + 0x32, 1);
    Wr<s16>(e + 0x30, 11);
    CaseCalls(kKind4On, e, 0, {}, "kind 1");
    Wr<u8>(e + 2, 0x84);
    CaseCalls(kKind4On, e, 0, {}, "kind 0x84");
    Wr<u8>(e + 2, 4);
    Wr<u8>(e + 0x32, 0);
    CaseCalls(kKind4On, e, 0, {}, "kind 4, +0x32 is 0");
    Wr<u8>(e + 0x32, 2);
    Wr<u32>(e + 0x28, 0x40000); // not read here
    CaseCalls(kKind4On, e, 1, {}, "kind 4, stage 11");
    for (int stage = 1; stage <= 10; ++stage) {
        Wr<s16>(e + 0x30, static_cast<s16>(stage));
        CaseCalls(kKind4On, e, 0, {}, "kind 4, a stage 1 .. 10");
    }
    for (int stage : {12, -1, 0x10b, 0x100}) {
        Wr<s16>(e + 0x30, static_cast<s16>(stage));
        CaseCalls(kKind4On, e, 0, {}, "kind 4, a stage past the table");
    }
    Wr<s16>(e + 0x30, 0);
    Wr<u8>(e + 0x34, 0);
    CaseCalls(kKind4On, e, 0, {0x47f630}, "stage 0: 0x47f630 says no");
    Wr<u8>(e + 0x34, 1);
    CaseCalls(kKind4On, e, 1, {0x47f630}, "stage 0: 0x47f630 says yes");

    // 0x4e6040 and 0x4e60b0, every number
    const int base[14] = {0x1a, 0xe, 0xe, 0xe, 0xe, 0x7a, 0x14, 0x20, 0x14, 0x20, 0x1a, 0x14, 0x14, 0xe};
    const int off[14] = {0x18, 0xc, 0xc, 0xc, 0xc, 0x78, 0x12, 0x1e, 0x12, 0x1e, 0x18, 0x12, 0x12, 0xc};
    const int on[14] = {0x24, 0x12, 0x12, 0x12, 0x12, 0xb4, 0x1b, 0x2d, 0x1b, 0x2d, 0x24, 0x1b, 0x1b, 0x12};
    for (int n = 0; n < 14; ++n) {
        Wr<u32>(God(1) + 0x14, static_cast<u32>(n));
        Case(kGodBase, God(1), 0, 0, static_cast<u32>(base[n]), "a god's number");
        Case(kGodFlag, God(1), 0, 0, static_cast<u32>(off[n]), "a god's number, the flag 0");
        Case(kGodFlag, God(1), 1, 0, static_cast<u32>(on[n]), "a god's number, the flag 1");
        Case(kGodFlag, God(1), 0x100, 0, static_cast<u32>(off[n]), "a god's number, the flag 0x100 (its low byte 0)");
        Case(kGodFlag, God(1), static_cast<int>(0xffffff80u), 0, static_cast<u32>(on[n]), "the flag's low byte 0x80");
    }
    for (u32 n : {14u, 15u, 0x100u, 0x80000000u, 0xffffffffu}) {
        Wr<u32>(God(1) + 0x14, n);
        Case(kGodBase, God(1), 0, 0, 0xe, "a number past 13, unsigned");
        Case(kGodFlag, God(1), 1, 0, 0xc, "a number past 13, unsigned");
    }

    // 0x4e8f20, 0x4e8fb0, 0x4e9000
    const struct {
        s16 type;
        u32 a2c, a29, a4f;
    } types[] = {
        {0, 0, 0, 0xffffff00},           {0x2b, 0, 0, 0xffffff00},        {0x2c, 1, 0, 0xffffff00},
        {0x2d, 1, 0, 0xffffff00},        {0x2e, 0, 0, 0xffffff00},        {0x85, 1, 0, 0},
        {0x185, 0x100, 0x100, 0x100},    {0x12c, 0x100, 0x100, 0},        {0x29, 0, 1, 0xffffff00},
        {0x36, 0, 1, 0xffffff00},        {0x129, 0x100, 0x100, 0},        {0x4e, 0, 0, 0xffffff00},
        {0x4f, 0, 0, 1},                 {0x52, 0, 0, 1},                 {0x53, 0, 0, 0},
        {0xc9, 0, 0, 0},                 {0xca, 0, 0, 1},                 {0xcb, 0, 0, 1},
        {0xcc, 0, 0, 0},                 {0xcd, 0, 0, 1},                 {0xce, 0, 0, 0},
        {0xcf, 0, 0, 1},                 {0xd0, 0, 0, 0},                 {0x14f, 0x100, 0x100, 0x100},
        {-1, 0xffffff00, 0xffffff00, 0xffffff00}, {-0x8000, 0xffff8000, 0xffff8000, 0xffff7f00},
    };
    for (const auto &t : types) {
        Wr<s16>(Building(7) + 0x10, t.type);
        Case(k2c2d85, 0, 7, 0, t.a2c, "a type: eax is the type, al the answer");
        Case(k2936, 0, 7, 0, t.a29, "a type: eax is the type, al the answer");
        Case(kSet4f, 0, 7, 0, t.a4f, "a type: eax is the type less 0x4f, al the answer");
    }
    // 0x4e9000, every entry of the table (the 0x81 index bytes at 0x4e9040, read from the exe): types 0x4f .. 0x52,
    // 0xca, 0xcb, 0xcd, 0xcf go to 0x4e9031 (al 1), the others to 0x4e9034 (al 0); eax above al is the type less 0x4f
    // (0 here).
    for (s16 type = 0x4f; type <= 0xcf; ++type) {
        Wr<s16>(Building(7) + 0x10, type);
        const bool in = (type >= 0x4f && type <= 0x52) || type == 0xca || type == 0xcb || type == 0xcd || type == 0xcf;
        Case(kSet4f, 0, 7, 0, in ? 1u : 0u, "0x4e9000: every entry of the table");
    }
    Wr<s16>(Building(-1) + 0x10, 0x2c);
    Case(k2c2d85, 0, -1, 0, 1, "a building before the first");

    // 0x4e9100: eax is the building's address, 0x92e658 + 280 * 9 = 0x92f030
    const u32 h = Building(9);
    Wr<s16>(h + 0x10, 2);
    Wr<u16>(h + 0x1c, 0x100);
    Case(kLived, 0, 9, 0, 0x92f001, "a house with people (+0x1c a word)");
    Wr<s16>(h + 0x10, 14);
    Case(kLived, 0, 9, 0, 0x92f001, "the last house type");
    Wr<u8>(h + 0x85, 0x80);
    Case(kLived, 0, 9, 0, 0x92f000, "+0x85 set");
    Wr<u8>(h + 0x85, 0);
    Wr<u16>(h + 0x1c, 0);
    Case(kLived, 0, 9, 0, 0x92f000, "no people");
    Wr<u16>(h + 0x1c, 1);
    for (int type : {1, 15, -1, 0x102, 0}) {
        Wr<s16>(h + 0x10, static_cast<s16>(type));
        Case(kLived, 0, 9, 0, 0x92f000, "not a house type");
    }

    // 0x4e2800: figure 3 (0xdbd788 + 388 * 3), route 2 (0xe7aec8 + 1000)
    const u32 f = Figure(3), r = Route(2);
    Wr<s16>(f + 0x3a, 2);
    Wr<s16>(f + 0x3c, 1);
    Wr<s16>(f + 0x3e, 5);
    Wr<u32>(f + 0x20, 0x1000);
    const u8 dirs[5] = {6, 2, 4, 9, 0};
    for (u32 i = 0; i < 5; ++i) {
        Wr<u8>(r + i, dirs[i]);
    }
    Case(kAhead, 0, 3, 2, 0x10e5, "two steps: east, then south (+1, +0xe4)");
    Case(kAhead, 0, 3, 10, 0x10e5, "past the end: up to the last but one, direction 9 skipped");
    Case(kAhead, 0, 3, 0, 0x1000, "no step: the tile");
    Case(kAhead, 0, 3, -1, 0x1000, "steps below 0: the tile");
    Case(kAhead, 0, 3, 0x7fffffff, 0x1000, "the sum wraps below 0: the tile");
    Wr<s16>(f + 0x3e, 6);
    Case(kAhead, 0, 3, 10, 0x1001, "one more step: north (-0xe4)");
    Wr<s16>(f + 0x3c, 6);
    Case(kAhead, 0, 3, 1, 0, "the place at the length: 0");
    Wr<s16>(f + 0x3c, 7);
    Case(kAhead, 0, 3, 1, 0, "the place past the length: 0");
    Wr<s16>(f + 0x3c, 1);
    Wr<s16>(f + 0x3e, static_cast<s16>(0x8000));
    Case(kAhead, 0, 3, 1, 0, "a length below 0 (signed words): 0");
    Wr<s16>(f + 0x3e, 5);
    Wr<s16>(f + 0x3a, 0);
    Case(kAhead, 0, 3, 1, 0, "no route: 0");
    const u32 delta[8] = {0xffffff1c, 0xffffff1d, 1, 0xe5, 0xe4, 0xe3, 0xffffffff, 0xffffff1b};
    Wr<s16>(f + 0x3a, 3);
    Wr<s16>(f + 0x3e, 20);
    for (u32 d = 0; d < 8; ++d) {
        Wr<u8>(Route(3) + d, static_cast<u8>(d));
        Wr<s16>(f + 0x3c, static_cast<s16>(d));
        Case(kAhead, 0, 3, 1, 0x1000 + delta[d], "each direction (0x4e2876 .. 0x4e289f)");
    }
    Wr<u8>(Route(3) + 8, 8);
    Wr<s16>(f + 0x3c, 8);
    Case(kAhead, 0, 3, 1, 0x1000, "direction 8: no move");
    Wr<u8>(Route(3) + 8, 0xff);
    Case(kAhead, 0, 3, 1, 0x1000, "direction 0xff (a byte without sign): no move");
    // A route below 0 and a place below 0 read before the table.
    Wr<s16>(f + 0x3a, -1);
    Wr<s16>(f + 0x3c, -2);
    Wr<s16>(f + 0x3e, 3);
    Wr<u8>(Route(-1) - 2, 2);
    Wr<u8>(Route(-1) - 1, 2);
    Case(kAhead, 0, 3, 2, 0x1002, "route -1, place -2");

    // 0x4e9290
    const int pct[16] = {10, 25, 33, 50, 50, 0, 10, 0, 50, 25, 25, 33, 33, 33, 0, 0};
    for (int kind = 0; kind < 16; ++kind) {
        Wr<u8>(Figure(5) + 0xb, static_cast<u8>(kind));
        Case(kPercent, 0, 5, 0, static_cast<u32>(pct[kind]), "a figure's kind");
    }
    Wr<u8>(Figure(5) + 0xb, 0x80);
    Wr<u8>(Figure(5) + 0xa, 1);
    Wr<u8>(Figure(5) + 0xc, 1);
    Case(kPercent, 0, 5, 0, 0, "kind 0x80 (a byte without sign)");
}

void RandomState()
{
    Clear();
    for (int i = -1; i < 151; ++i) {
        const u32 e = Event(i);
        Fill(e, 124);
        Wr<u8>(e + 2, static_cast<u8>(Pick({0, 1, 1, 0x1e, 0x1e, 4, 4, 4, 2, Rnd(0, 255)})));
        Wr<u8>(e + 0x32, static_cast<u8>(Pick({0, 1, 1, 0x80})));
        const int allBut = static_cast<int>(0xfffbffffu);
        Wr<u32>(e + 0x28, static_cast<u32>(Pick({0, 0, 0x40000, 0x40040, allBut, Rnd(0, 0x7fffffff)})));
        Wr<s16>(e + 0x30, static_cast<s16>(OneIn(5) ? Pick({-1, 0x100, 0x10b, -0x8000, Rnd(-600, 600)}) : Rnd(0, 12)));
        Wr<s16>(e + 0x2e, static_cast<s16>(Rnd(-0x8000, 0x7fff)));
        Wr<u8>(e + 0x34, static_cast<u8>(Pick({0, 0, 1, 0x80, Rnd(0, 255)})));
    }
    for (int i = 0; i < 40; ++i) {
        Fill(God(i), 0x40);
        Wr<u32>(God(i) + 0x14, OneIn(5) ? static_cast<u32>(Pick({14, 15, 0x100, -1, Rnd(-100000, 100000)}))
                                        : static_cast<u32>(Rnd(0, 13)));
    }
    for (int i = -1; i < 201; ++i) {
        const u32 b = Building(i);
        Fill(b, 280);
        const int t = Pick({Rnd(0, 16), Rnd(0x28, 0x2f), Rnd(0x34, 0x37), Rnd(0x4d, 0x54), Rnd(0xc8, 0xd1), 0x85,
                            0x86, 0x84, 0x12c, 0x129, 0x14f, -1, Rnd(-0x8000, 0x7fff)});
        Wr<s16>(b + 0x10, static_cast<s16>(t));
        Wr<u16>(b + 0x1c, static_cast<u16>(Pick({0, 1, 0x100, Rnd(0, 0xffff)})));
        Wr<u8>(b + 0x85, static_cast<u8>(Pick({0, 0, 1, 0x80})));
    }
    // Routes -1 .. 60, and the bytes before them that places below 0 reach.
    for (u32 a = Route(-1) - 0x8000; a < Route(61); ++a) {
        Wr<u8>(a, static_cast<u8>(OneIn(10) ? Rnd(8, 255) : Rnd(0, 7)));
    }
    for (int i = -1; i < 201; ++i) {
        const u32 f = Figure(i);
        Fill(f, 388);
        Wr<u8>(f + 0xb, static_cast<u8>(OneIn(6) ? Rnd(14, 255) : Rnd(0, 13)));
        Wr<s16>(f + 0x3a, static_cast<s16>(Pick({0, -1, Rnd(1, 60), Rnd(1, 60)})));
        const int length = Pick({0, 1, 2, Rnd(0, 40), Rnd(0, 400), -3, 0x7fff});
        Wr<s16>(f + 0x3e, static_cast<s16>(length));
        Wr<s16>(f + 0x3c, static_cast<s16>(Pick({0, Rnd(0, 40), Rnd(-5, length + 2), length, -0x8000})));
        Wr<u32>(f + 0x20, g_rng());
    }
}

} // namespace

int main()
{
    Begin(kAll.size());
    WriteJump(0x477d20, reinterpret_cast<const void *>(&FIsKind1));
    WriteJump(0x47f630, reinterpret_cast<const void *>(&FProgress));
    Registrations(kAll, kLiterals);
    HandCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 60; ++state) {
        RandomState();
        ReadOnly(true);
        for (std::size_t fn = 0; fn < kAll.size(); ++fn) {
            for (int i = 0; i < 200; ++i) {
                u32 self = kNoSelf;
                int a = 0, b = 0;
                switch (static_cast<Fn>(fn)) {
                case kIsKind1: case kKind1On: case kField2e: case kKind4On: self = Event(Rnd(-1, 150)); break;
                case kGodBase: self = God(Rnd(0, 39)); break;
                case kGodFlag: self = God(Rnd(0, 39)); a = Pick({0, 1, 0x100, 0x1ff, -1, Rnd(-1000, 1000)}); break;
                case k2c2d85: case k2936: case kSet4f: case kLived: a = Rnd(-1, 200); break;
                case kAhead: a = Rnd(-1, 200); b = Pick({0, 1, 2, Rnd(0, 50), Rnd(-5, 500), 0x7fffffff, -0x7fffffff});
                    break;
                case kPercent: a = Rnd(-1, 200); break;
                }
                ++compared;
                wrong += !Against(kAll, fn, self, a, b, nullptr);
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
