// Offline test of games/zeus/reimpl/building/model_queries and event/god_sanctuary: our lookups in the buildings'
// models' manager, the methods of a model object, the farm-like type test and the god's sanctuary type against what
// the disassembly of Zeus.exe 2.1.4.0 says they do (test_query_harness.h). The test writes the game's addresses as
// literals of its own. This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/model_queries.h"
#include "games/zeus/reimpl/event/god_sanctuary.h"

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;
using s8 = std::int8_t;

constexpr u32 kLitModels = 0xfe5100, kLitObjects = 0xfe4638, kLitHeights = 0x8e01fa, kLitGods = 0xef5dd8;
constexpr u32 kLitFarm = 0x4a95c0;
// Where the test puts the layouts: one 0x1000-byte block for each type 0 .. 0x7f (the game's are on its heap).
constexpr u32 kLitLayouts = 0x1000000;
u32 B(u32 building, u32 field) { return 0x92e658 + building * 0x118 + field; }
u32 Obj(int k) { return kLitObjects + static_cast<u32>(k) * 16; }
u32 God(int k) { return kLitGods + static_cast<u32>(k) * 52; }

// --- the callees that stay the original's, and the lookup the methods call

bool SanctuaryLike(int type) { return (type >= 0x54 && type <= 0x62) || type == 0x75; }
int MSanct(u32, int type, int) { return static_cast<int>(AlIn(static_cast<u32>(type), SanctuaryLike(type) ? 1 : 0)); }
int __thiscall FSanct(void *s, int type)
{
    g_calls.push_back({0x5344a0, Where(s), type, 0});
    return MSanct(0, type, 0);
}
int g_science = 0;
int __cdecl FScience(int flag)
{
    g_calls.push_back({0x4200f0, 0, flag, 0});
    return static_cast<int>(AlIn(0x5a5a5a00u, static_cast<u32>(g_science)));
}
// The model of the lookup at +0x270, without the call of the sanctuary test (the fake below stands for all of it).
// A type past the tables or below 0 gets a layout too, so that the methods' own comparison of the type's word (16 bits,
// signed when handed on) shows: the game's lookup gives none there.
u32 LayoutModel(u32 self, int type)
{
    if (type < 0 || type >= 0x80) {
        return kLitLayouts + 0x200;
    }
    return SanctuaryLike(type) || (type >= 0x64 && type <= 0x72) ? Rd<u32>(self + static_cast<u32>(type) * 4 + 0x270)
                                                                 : 0;
}
int __thiscall FLayout(void *s, int type)
{
    g_calls.push_back({0x53c2c0, Where(s), type, 0});
    return static_cast<int>(LayoutModel(Where(s), type));
}

// --- the models (the second way)

template <u32 Off> int MTable(u32 self, int type, int)
{
    const u32 is = static_cast<u32>(FSanct(Self(self), type));
    const bool hit = (is & 0xff) != 0 || (type >= 0x64 && type <= 0x72);
    return hit ? Rd<s32>(self + static_cast<u32>(type) * 4 + Off) : 0;
}

u32 Building(u32 self) { return Rd<u32>(self + 4); }
s32 TypeOf(u32 b) { return Rd<s16>(B(b, 0x10)); }
u32 LayoutEntry(u32 layout, u32 b) { return layout + static_cast<u32>(static_cast<s32>(Rd<s16>(B(b, 0x12)))) * 0x48; }
s32 Half(s32 v) { return v < 0 ? -(-(v / 2)) : v / 2; } // toward 0, as C's division

// The common start of the three methods that test the sanctuary: the layout, and whether to go on to the computation
// (the second when not: the sanctuary test's eax).
struct Start {
    u32 layout;
    bool compute;
    u32 is;
};
Start MethodStart(u32 self)
{
    const u32 b = Building(self);
    const u32 layout = static_cast<u32>(FLayout(Self(kLitModels), TypeOf(b)));
    const s32 type = TypeOf(b);
    if (type == 0x62 && Rd<u32>(LayoutEntry(layout, b) + 8) == 0x7a) {
        return {layout, true, 0};
    }
    const u32 is = static_cast<u32>(FSanct(Self(kLitModels), type));
    return {layout, (is & 0xff) == 0, is};
}

int MStage(u32 self, int, int)
{
    const u32 b = Building(self);
    if (b == 0) {
        return 0;
    }
    const u32 layout = static_cast<u32>(FLayout(Self(kLitModels), TypeOf(b)));
    const s32 type = TypeOf(b);
    bool top = false;
    if (type == 0x62 && Rd<u32>(LayoutEntry(layout, b) + 8) == 0x7a) {
        top = true;
    }
    else if ((static_cast<u32>(FSanct(Self(kLitModels), type)) & 0xff) != 0) {
        return 0;
    }
    s32 v = Rd<s32>(LayoutEntry(layout, b) + 0x10);
    v = static_cast<s32>(static_cast<u32>(v) - (top ? 1u : 0u));
    return static_cast<s32>(static_cast<u32>(Half(v)) * 4u);
}
int MTop(u32 self, int, int)
{
    const Start st = MethodStart(self);
    if (!st.compute) {
        return static_cast<int>(AlIn(st.is, 1));
    }
    const u32 b = Building(self);
    const u32 need = Rd<u32>(LayoutEntry(st.layout, b) + 0x10) + Rd<u8>(B(b, 0x6c));
    const s32 h = Rd<s8>(kLitHeights + Rd<u32>(B(b, 0x0c)));
    return static_cast<int>(AlIn(static_cast<u32>(h), h >= static_cast<s32>(need) ? 1 : 0));
}
int MWorkers(u32 self, int n, int)
{
    const Start st = MethodStart(self);
    if (!st.compute) {
        return 0;
    }
    const s32 stage = Rd<s32>(LayoutEntry(st.layout, Building(self)) + 0x10);
    const s32 most = static_cast<s32>(static_cast<u32>(n / 4) * 2u); // C's division is toward 0, as the original's
    return stage < most ? stage : most;
}
int LayerBit(u32 layout, u32 b)
{
    const s32 s = Half(Rd<s32>(LayoutEntry(layout, b) + 0x10));
    const u32 bit = 1u << (static_cast<u32>(s) & 31u);
    return static_cast<int>(AlIn(bit, (Rd<u8>(B(b, 0xb5)) & (bit & 0xff)) ? 1 : 0));
}
int MLayerA(u32 self, int, int)
{
    const u32 b = Building(self);
    return LayerBit(static_cast<u32>(FLayout(Self(kLitModels), TypeOf(b))), b);
}
int MLayerB(u32 self, int, int)
{
    const u32 b = Building(self);
    if (Rd<u16>(B(b, 0x10)) == 0x62) {
        return static_cast<int>((b * 35u) & 0xffff0000u);
    }
    return LayerBit(static_cast<u32>(FLayout(Self(kLitModels), TypeOf(b))), b);
}
bool FarmType(int type) { return type == 0x1f || type == 0x20 || type == 0x21 || type == 0x23 || type == 0x24 || type == 0xd9; }
int MFarm(u32, int type, int)
{
    return static_cast<int>(AlIn(static_cast<u32>(type) - 0x1fu, FarmType(type) ? 1 : 0));
}
int MGodType(u32 self, int, int)
{
    const u32 n = Rd<u32>(self + 0x14);
    if (n > 13) {
        return -1;
    }
    if (n == 1) {
        return (FScience(0) & 0xff) ? 0x62 : 0x55;
    }
    return static_cast<int>(0x54 + n);
}

// --- the functions

template <int(__thiscall *F)(void *)> int Method(u32 s, int, int) { return F(Self(s)); }
template <int(__thiscall *F)(void *, int)> int MethodOne(u32 s, int a, int) { return F(Self(s), a); }

constexpr ri::Conv T = ri::Conv::kThiscall;
constexpr ri::Kind P = ri::Kind::kPure, St = ri::Kind::kStateful;
enum Fn { kLayout, k5e4, kParts, kCcc, kStage, kTop, kWorkers, kLayerA, kLayerB, kFarm, kGodType };
const std::vector<Entry> kAll = {
    {&zr::kModelLayoutTable, MethodOne<zr::ModelLayoutTable>, MTable<0x270>, "model_layout", 0x53c2c0, T, 1, St, ~0u, 6},
    {&zr::kModelTable5e4, MethodOne<zr::ModelTable5e4>, MTable<0x5e4>, "model_table_5e4", 0x53c330, T, 1, St, ~0u, 6},
    {&zr::kBuildingPartCount, MethodOne<zr::BuildingPartCount>, MTable<0x958>, "model_part_count", 0x540020, T, 1, St, ~0u, 6},
    {&zr::kModelTableCcc, MethodOne<zr::ModelTableCcc>, MTable<0xccc>, "model_table_ccc", 0x540090, T, 1, St, ~0u, 6},
    {&zr::kModelStageIndex, Method<zr::ModelStageIndex>, MStage, "model_stage", 0x5358e0, T, 0, St, ~0u, 10},
    {&zr::kModelIsTopPart, Method<zr::ModelIsTopPart>, MTop, "model_top_part", 0x535600, T, 0, St, ~0u, 6},
    {&zr::kModelWorkersCap, MethodOne<zr::ModelWorkersCap>, MWorkers, "model_workers", 0x5356b0, T, 1, St, ~0u, 8},
    {&zr::kModelLayerShownA, Method<zr::ModelLayerShownA>, MLayerA, "model_layer_a", 0x53a3d0, T, 0, St, ~0u, 0},
    {&zr::kModelLayerShownB, Method<zr::ModelLayerShownB>, MLayerB, "model_layer_b", 0x55bf30, T, 0, St, ~0u, 2},
    {&zr::kBuildingTypeFarmlike, MethodOne<zr::BuildingTypeFarmlike>, MFarm, "type_farmlike", 0x4a9590, T, 1, P, ~0u, 4},
    {&zr::kGodSanctuaryType, Method<zr::GodSanctuaryType>, MGodType, "god_sanct_type", 0x4e8b40, T, 0, St, ~0u, 16},
};

// As the disassembly gives them: the first eight bytes, the functions called, the memory declared.
const std::vector<Literal> kLiterals = {
    {0x53c2c0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9}, {0x5344a0}, {{0x91ea0c, 4}}},
    {0x53c330, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9}, {0x5344a0}, {{0x91ea0c, 4}}},
    {0x540020, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9}, {0x5344a0}, {{0x91ea0c, 4}}},
    {0x540090, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9}, {0x5344a0}, {{0x91ea0c, 4}}},
    {0x5358e0, {0x53, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x4e, 0x04}, {0x5344a0, 0x53c2c0}, {{0x91ea0c, 4}}},
    {0x535600, {0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x4e, 0x04, 0x8d}, {0x5344a0, 0x53c2c0}, {{0x91ea0c, 4}}},
    {0x5356b0, {0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x4e, 0x04, 0x8d}, {0x5344a0, 0x53c2c0}, {{0x91ea0c, 4}}},
    {0x53a3d0, {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0x8d, 0x04}, {0x53c2c0}, {{0x91ea0c, 4}}},
    {0x55bf30, {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0x8d, 0x04}, {0x53c2c0}, {{0x91ea0c, 4}}},
    {0x4a9590, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xe1, 0x3d}, {}, {}},
    {0x4e8b40, {0x8b, 0x41, 0x14, 0x83, 0xf8, 0x0d, 0x77, 0x6a}, {0x4200f0}, {{0x91ea0c, 4}}},
};

void Case(Fn f, u32 self, int a, u32 eax, const char *what)
{
    ReadOnly(true);
    Against(kAll, static_cast<std::size_t>(f), self, a, 0, what, &eax);
    ReadOnly(false);
}

// The types whose lookup gives a layout (the methods are called only for these in the game).
int LaidOutType()
{
    return Pick({Rnd(0x54, 0x62), 0x62, 0x62, Rnd(0x64, 0x72), Rnd(0x64, 0x72), 0x75, 0x162, Rnd(-0x8000, -1)});
}

constexpr int kBuildings = 4000; // (times 35 past 16 bits for more than half of them)

void Clear()
{
    std::memset(Mem(kLitModels), 0, 0xccc + 0x400 * 4);
    std::memset(Mem(kLitObjects), 0, 170 * 16);
    std::memset(Mem(0x92e658), 0, kBuildings * 0x118);
    std::memset(Mem(kLitGods), 0, 14 * 52);
    std::memset(Mem(kLitLayouts), 0, 0x80 * 0x1000);
    for (int t = 0; t < 0x80; ++t) {
        Wr<u32>(kLitModels + 0x270 + static_cast<u32>(t) * 4, kLitLayouts + static_cast<u32>(t) * 0x1000 + 0x200);
    }
}

// One building of a model object, and its layout's entry for the part.
void SetBuilding(int obj, u32 b, int type, int part, u32 kind, s32 stage)
{
    Wr<u32>(Obj(obj) + 4, b);
    Wr<s16>(B(b, 0x10), static_cast<s16>(type));
    Wr<s16>(B(b, 0x12), static_cast<s16>(part));
    const u32 layout = LayoutModel(kLitModels, type);
    const u32 e = layout + static_cast<u32>(part) * 0x48;
    Wr<u32>(e + 8, kind);
    Wr<s32>(e + 0x10, stage);
}

void HandCases()
{
    Clear();
    const u32 m = kLitModels;
    for (int t = 0; t < 0x80; ++t) {
        Wr<u32>(m + 0x5e4 + static_cast<u32>(t) * 4, 0x1000u + static_cast<u32>(t));
        Wr<u32>(m + 0x958 + static_cast<u32>(t) * 4, 0x2000u + static_cast<u32>(t));
        Wr<u32>(m + 0xccc + static_cast<u32>(t) * 4, 0x3000u + static_cast<u32>(t));
    }
    // The four lookups: a sanctuary-like type, one below 0x64 (0x63, not sanctuary-like), 0x64 and 0x72, past 0x72,
    // and 0x75 (sanctuary-like past it).
    Case(kLayout, m, 0x54, kLitLayouts + 0x54 * 0x1000 + 0x200, "the layout of a sanctuary-like type");
    Case(kLayout, m, 0x63, 0, "no layout for 0x63");
    Case(kLayout, m, 0x64, kLitLayouts + 0x64 * 0x1000 + 0x200, "the layout of 0x64");
    Case(k5e4, m, 0x72, 0x1072, "the +0x5e4 entry of 0x72");
    Case(k5e4, m, 0x73, 0, "none past 0x72");
    Case(kParts, m, 0x75, 0x2075, "the part count of 0x75");
    Case(kParts, m, 0x10, 0, "none for a small type");
    Case(kCcc, m, 0x62, 0x3062, "the +0xccc entry of 0x62");
    Case(kCcc, m, -1, 0, "none for -1");

    // The model object's methods.
    const u32 o = Obj(3);
    Wr<u32>(o + 4, 0);
    Case(kStage, o, 0, 0, "no building: 0");
    SetBuilding(3, 7, 0x62, 2, 0x7a, 9); // the 0x7a part of 0x62: (9 - 1) / 2 * 4
    Case(kStage, o, 0, 16, "the 0x7a part of 0x62: one less");
    SetBuilding(3, 7, 0x62, 2, 0x7a, -6); // (-6 - 1) / 2 toward 0 is -3, times 4
    Case(kStage, o, 0, static_cast<u32>(-12), "a negative stage, halved toward 0");
    SetBuilding(3, 7, 0x62, 2, 0x79, 9); // not the 0x7a part: sanctuary-like
    Case(kStage, o, 0, 0, "0x62 but another part: sanctuary-like, 0");
    SetBuilding(3, 8, 0x66, 4, 0x7a, 11); // 11 / 2 * 4
    Case(kStage, o, 0, 20, "a type with a layout, not sanctuary-like");
    SetBuilding(3, 8, 0x58, 4, 0x7a, 11);
    Case(kStage, o, 0, 0, "a sanctuary: 0");

    SetBuilding(5, 9, 0x62, 1, 0x7a, 3);
    Wr<u32>(B(9, 0x0c), 1234);
    Wr<u8>(B(9, 0x6c), 2);
    Wr<s8>(kLitHeights + 1234, 5);
    Case(kTop, Obj(5), 0, 1, "high enough: 5 >= 3 + 2");
    Wr<s8>(kLitHeights + 1234, 4);
    Case(kTop, Obj(5), 0, 0, "not high enough: 4 < 3 + 2");
    Wr<s8>(kLitHeights + 1234, -1);
    Case(kTop, Obj(5), 0, 0xffffff00u, "a height below 0: eax its sign extension, al 0");
    SetBuilding(5, 9, 0x5a, 1, 0x7a, 3);
    Case(kTop, Obj(5), 0, 0x0001u, "a sanctuary: al 1 over the test's eax (the type, its high bytes 0)");
    SetBuilding(5, 9, 0x62, 1, 0x1, 3);
    Case(kTop, Obj(5), 0, 0x0001u, "0x62, another part: al 1 over the test's eax");
    SetBuilding(5, 9, 0x70, 1, 0x7a, 100);
    Wr<s8>(kLitHeights + 1234, 101);
    Case(kTop, Obj(5), 0, 0, "+0x6c added: 101 < 100 + 2");

    SetBuilding(6, 10, 0x68, 0, 0x7a, 7);
    Case(kWorkers, Obj(6), 13, 6, "n 13: 13 / 4 * 2 = 6, below the stage 7");
    Case(kWorkers, Obj(6), 20, 7, "n 20: 10, the stage 7 is smaller");
    Case(kWorkers, Obj(6), -13, static_cast<u32>(-6), "n -13: -3 * 2, toward 0");
    SetBuilding(6, 10, 0x55, 0, 0x7a, 7);
    Case(kWorkers, Obj(6), 20, 0, "a sanctuary: 0");
    SetBuilding(6, 10, 0x62, 0, 0x7a, 7);
    Case(kWorkers, Obj(6), 20, 7, "the 0x7a part of 0x62: computed");
    SetBuilding(6, 10, 0x68, 0, 0x7a, 0x7fffffff);
    Case(kWorkers, Obj(6), 0x7fffffff, 0x3ffffffeu, "the largest n");
    SetBuilding(6, 10, 0x68, 0, 0x7a, 7);
    Case(kWorkers, Obj(6), static_cast<int>(0x80000000u), 0xc0000000u, "the smallest n");
    SetBuilding(6, 10, 0x162, 0, 0x7a, 7);
    Case(kWorkers, Obj(6), 20, 7, "type 0x162: computed");
    SetBuilding(3, 8, 0x162, 4, 0x7a, 10);
    Case(kStage, o, 0, 20, "type 0x162: nothing taken off (10 / 2 * 4)");
    SetBuilding(3, 8, -1, 4, 0x7a, 10);
    Case(kStage, o, 0, 20, "type 0xffff: handed on as -1");

    SetBuilding(7, 11, 0x6a, 3, 0, 4); // bit 2
    Wr<u8>(B(11, 0xb5), 0x04);
    Case(kLayerA, Obj(7), 0, 0x00000001u, "bit 2 of +0xb5 set");
    Wr<u8>(B(11, 0xb5), 0xfb);
    Case(kLayerA, Obj(7), 0, 0x00000000u, "bit 2 of +0xb5 clear");
    SetBuilding(7, 11, 0x6a, 3, 0, 18); // bit 9: past the low byte, never set
    Wr<u8>(B(11, 0xb5), 0xff);
    Case(kLayerA, Obj(7), 0, 0x00000200u, "a bit past the low byte: al 0, eax the bit");
    SetBuilding(7, 11, 0x6a, 3, 0, 70); // 35 & 31 = 3
    Case(kLayerA, Obj(7), 0, 0x00000001u, "the shift taken by its low 5 bits");
    SetBuilding(7, 11, 0x5e, 3, 0, 2); // a sanctuary is not tested here
    Wr<u8>(B(11, 0xb5), 0x02);
    Case(kLayerA, Obj(7), 0, 0x00000001u, "a sanctuary-like type is computed too");
    Case(kLayerB, Obj(7), 0, 0x00000001u, "the same in the other one");
    SetBuilding(7, 11, 0x162, 3, 0, 2);
    Case(kLayerB, Obj(7), 0, 0x00000001u, "type 0x162 is not 0x62: computed");
    SetBuilding(7, 0x1234, 0x62, 3, 0, 2);
    Case(kLayerB, Obj(7), 0, 0x00020000u, "type 0x62: 0, the rest of eax the high bytes of the building * 35");

    // The farm-like types, and around the table.
    for (int t = 0x1e; t <= 0xda; ++t) {
        Case(kFarm, kNoSelf, t, ((static_cast<u32>(t) - 0x1fu) & 0xffffff00u) | (FarmType(t) ? 1u : 0u), "a type");
    }
    Case(kFarm, kNoSelf, 0xd9, 0x00000001u, "0xd9: the table's last entry");
    Case(kFarm, kNoSelf, 0xda, 0x00000000u, "past the table");
    Case(kFarm, kNoSelf, 0x1e, 0xffffff00u, "before the table (unsigned: past it)");
    Case(kFarm, kNoSelf, 0x7fffffff, 0x7fffff00u, "the largest type");
    Case(kFarm, kNoSelf, static_cast<int>(0x80000000u), 0x7fffff00u, "the smallest type");

    // The gods' sanctuary types.
    for (int n = 0; n < 14; ++n) {
        Wr<u32>(God(0) + 0x14, static_cast<u32>(n));
        g_science = 0;
        Case(kGodType, God(0), 0, n == 1 ? 0x55u : 0x54u + static_cast<u32>(n), "a god's sanctuary");
    }
    Wr<u32>(God(2) + 0x14, 1);
    g_science = 1;
    Case(kGodType, God(2), 0, 0x62, "god 1 where science_names says yes");
    g_science = 0;
    Wr<u32>(God(2) + 0x14, 14);
    Case(kGodType, God(2), 0, 0xffffffffu, "past 13");
    Wr<u32>(God(2) + 0x14, 0xffffffffu);
    Case(kGodType, God(2), 0, 0xffffffffu, "-1 (unsigned: past 13)");
}

void RandomState()
{
    Clear();
    for (int t = 0; t < 0x400; ++t) {
        const u32 at = kLitModels + 0x5e4 + static_cast<u32>(t) * 4;
        if (at + 4 <= kLitModels + 0xccc + 0x400 * 4 && (at < kLitModels + 0x270 || at >= kLitModels + 0x270 + 0x80 * 4)) {
            Wr<u32>(at, g_rng());
        }
    }
    Fill(kLitLayouts, 0x80 * 0x1000);
    for (int t = 0; t < 0x80; ++t) {
        for (int p = 0; p < 0x30; ++p) {
            const u32 e = kLitLayouts + static_cast<u32>(t) * 0x1000 + 0x200 + static_cast<u32>(p) * 0x48;
            Wr<u32>(e + 8, OneIn(3) ? 0x7au : static_cast<u32>(Rnd(0x70, 0x80)));
            Wr<s32>(e + 0x10, Pick({Rnd(0, 40), Rnd(-40, 40), Rnd(0, 0x7fffffff), static_cast<int>(0x80000000u), 0x7fffffff, 1, 0}));
        }
    }
    for (int b = 0; b < kBuildings; ++b) {
        Wr<s16>(B(static_cast<u32>(b), 0x10), static_cast<s16>(LaidOutType()));
        Wr<s16>(B(static_cast<u32>(b), 0x12), static_cast<s16>(Pick({Rnd(0, 0x2f), Rnd(-4, 0x2f)})));
        Wr<u32>(B(static_cast<u32>(b), 0x0c), static_cast<u32>(Rnd(0, 0x1ffff)));
        Wr<u8>(B(static_cast<u32>(b), 0x6c), static_cast<u8>(Pick({0, 1, 2, Rnd(0, 255)})));
        Wr<u8>(B(static_cast<u32>(b), 0xb5), static_cast<u8>(Rnd(0, 255)));
    }
    for (int k = 0; k < 170; ++k) {
        Wr<u32>(Obj(k) + 4, static_cast<u32>(OneIn(10) ? 0 : Rnd(1, kBuildings - 1)));
    }
    Fill(kLitHeights, 0x20000);
    for (int g = 0; g < 14; ++g) {
        Wr<u32>(God(g) + 0x14, static_cast<u32>(Pick({Rnd(0, 13), Rnd(-2, 16), static_cast<int>(g_rng())})));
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
        {0x5344a0, reinterpret_cast<const void *>(&FSanct)},
        {0x53c2c0, reinterpret_cast<const void *>(&FLayout)},
        {0x4200f0, reinterpret_cast<const void *>(&FScience)},
    };
    for (const auto &j : jumps) {
        WriteJump(j.at, j.to);
    }
    // The farm-like types' byte table, as the exe has it (the function reads it from the code).
    for (int i = 0; i < 0xbb; ++i) {
        Wr<u8>(kLitFarm + static_cast<u32>(i), FarmType(i + 0x1f) ? 0 : 1);
    }
    Registrations(kAll, kLiterals);
    // The lookup at +0x270 is tested by calling ours directly; at its address is the fake, which the methods call.
    HandCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 60; ++state) {
        RandomState();
        ReadOnly(true);
        for (std::size_t f = 0; f < kAll.size(); ++f) {
            for (int i = 0; i < 200; ++i) {
                u32 self = kNoSelf;
                int a = 0;
                switch (static_cast<Fn>(f)) {
                case kLayout: case k5e4: case kParts: case kCcc:
                    self = kLitModels;
                    a = Pick({Rnd(0x50, 0x80), Rnd(-5, 0x3ff), 0x63, 0x64, 0x72, 0x73, 0x75, 0x53, 0x54, 0x62});
                    break;
                case kStage: case kTop: case kWorkers: case kLayerA: case kLayerB:
                    self = Obj(Rnd(0, 169));
                    a = Pick({Rnd(-100, 100), Rnd(0, 1000), static_cast<int>(g_rng())});
                    break;
                case kFarm: a = Pick({Rnd(0, 0x100), Rnd(0x1e, 0xda), static_cast<int>(g_rng())}); break;
                case kGodType: self = God(Rnd(0, 13)); g_science = Rnd(0, 1); break;
                default: break;
                }
                ++compared;
                wrong += !Against(kAll, f, self, a, 0, nullptr);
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
