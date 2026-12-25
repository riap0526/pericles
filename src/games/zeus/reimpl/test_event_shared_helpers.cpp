// Offline test of games/zeus/reimpl/event_shared_helpers (and, with the matched functions built, four of
// games/zeus/reimpl/matched/): our helpers against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy
// of the game's address range (core::site::g_imageShift) with fake callees (no game, no DLL). The test places its data
// at addresses it writes as literals (not the implementation's constants). Hand-written cases with the whole eax as a
// literal; random states against a model written a second way (by what each function means), with the callees'
// calls, their arguments and their order; after every call, every byte that changed in the watched ranges must be
// one the registration declares; every branch mark reached. This checks our code against our reading of the
// original; that it is the same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/event_shared_helpers.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "core/diag/autorun.h"
#include "core/hook/site.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

// The parts of the DLL core/reimpl links to that this test does not use.
namespace core::output { // core/platform/exe_identity
void SetNoticeFromFirstFrame(const char *, unsigned) {}
} // namespace core::output
namespace core::diag::autorun { // the script's side of the parameter scan
void SetScanHooks(const ScanHooks &) {}
} // namespace core::diag::autorun
extern "C" const wchar_t *core_files_folder(void) // core/platform/files (only the real Attach uses it)
{
    return L".\\";
}

namespace {

namespace ri = core::reimpl;
namespace zr = zeus::reimpl;
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr DWORD kLitFigures = 0xdbd790, kLitFigureSize = 0x184; // figure * 0x184 + this is the figure's +0
constexpr DWORD kLitMapFirst = 0xda2f80, kLitTile = 0xda2418, kLitTerrain = 0xcce128, kLitHeights = 0x8e01fa;
constexpr DWORD kLitFigureGrid = 0xd0d878, kLitBuildingGrid = 0xd26e98;
constexpr DWORD kLitPopulation = 0xfe6a7c, kLitHighest = 0xfeb0ec, kLitNoted = 0xfe9154;
constexpr DWORD kLitSoldiersA = 0xfeb084, kLitSoldiersB = 0xfeb0c8;
constexpr DWORD kLitDistances = 0x1079460, kLitQueue = 0x10ac0a0;
// The callees (their code in the copy is a jump to the fakes below).
constexpr DWORD kLitFootTest = 0x4a4e70, kLitCityIndex = 0x5b9350, kLitCityFlag = 0x5b93a0, kLitPopAdd = 0x567650;
constexpr DWORD kLitPopHighest = 0x566930, kLitClassRaw = 0x4e8d20, kLitScience = 0x4200f0, kLitValue = 0x433d80;
constexpr DWORD kLitInside = 0x496010, kLitCycleSlot = 0x4dd040, kLitFind = 0x5b95c0, kLitAmount = 0x48afa0;
constexpr DWORD kLitCycleKind = 0x4e34f0, kLitPopRemove = 0x567620, kLitChainSum = 0x5b23a0, kLitFloodA = 0x503a60;

// The copy of the game's range: from the image's base to past the route floods' tables.
constexpr DWORD kLow = 0x400000, kHigh = 0x1100000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::exit(1);
    }
    return g_memory + (address - kLow);
}
template <typename T> T Rd(DWORD address)
{
    T v;
    std::memcpy(&v, Mem(address), sizeof(T));
    return v;
}
template <typename T> void Wr(DWORD address, T v)
{
    std::memcpy(Mem(address), &v, sizeof(T));
}
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
u32 WithAl(u32 eax, u32 al)
{
    return (eax & 0xffffff00u) | (al & 0xffu);
}

// --- the callees

struct Call {
    char who;
    int a, b, c, d, e;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && c == o.c && d == o.d && e == o.e;
    }
};
std::vector<Call> g_calls;

int g_science = 0;           // what science_names answers (its al)
int g_classFor[16] = {};     // 0x4e8d20's answer by building % 16
int g_kindFor[16] = {};      // the cycle kind by figure % 16 (fig_cycle_kind's fake)
int g_amountFor[16] = {};    // building_storage_amount's answer by building % 16

int __cdecl FakeFootTest(int x, int y, int one, int size, int i)
{
    g_calls.push_back({'t', x, y, one, size, i});
    return ((x + y + i) % 4 == 0) ? 1 : 0;
}
int __cdecl FakeCityIndex(int v)
{
    g_calls.push_back({'x', v, 0, 0, 0, 0});
    Wr<s32>(0x903128, v); // as the original's 0x4621e0 does in its chain
    return v % 5 == 0 ? -1 : v % 7;
}
int __cdecl FakeCityFlag(int k)
{
    g_calls.push_back({'g', k, 0, 0, 0, 0});
    return (k % 2) ? 0x12345601 : 0x12345600;
}
int __cdecl FakeHighest()
{
    g_calls.push_back({'h', 0, 0, 0, 0, 0});
    const s32 p = Rd<s32>(kLitPopulation);
    if (p > Rd<s32>(kLitHighest)) {
        Wr<s32>(kLitHighest, p);
    }
    return p;
}
int __cdecl FakePopAdd(int n)
{
    g_calls.push_back({'p', n, 0, 0, 0, 0});
    Wr<s32>(kLitPopulation, Rd<s32>(kLitPopulation) + n);
    const s32 p = Rd<s32>(kLitPopulation);
    if (p > Rd<s32>(kLitHighest)) {
        Wr<s32>(kLitHighest, p);
    }
    return p;
}
int __cdecl FakeClassRaw(int b)
{
    g_calls.push_back({'z', b, 0, 0, 0, 0});
    return g_classFor[static_cast<u32>(b) % 16u];
}
int __cdecl FakeScience(int flag)
{
    g_calls.push_back({'n', flag, 0, 0, 0, 0});
    return 0x77777700 | g_science;
}
int __cdecl FakeValue(int level, int column)
{
    g_calls.push_back({'v', level, column, 0, 0, 0});
    return (level * 7 + column * 13) % 50 + (column == 0xd ? 5 : 0);
}
// Our own callees, faked by what they mean (so that the caller's marks are its own).
int __cdecl FakeInside(int x, int y)
{
    g_calls.push_back({'i', x, y, 0, 0, 0});
    return ((x + y) % 3 == 0) ? 0x4400 : 0x4401;
}
int __cdecl FakeCycleSlot(int figure, int kind)
{
    g_calls.push_back({'s', figure, kind, 0, 0, 0});
    if (figure >= 0 && figure < 2000 && kind >= 0 && kind <= 366) {
        Wr<u16>(FA(figure, 0x68), static_cast<u16>(kind));
        Wr<s32>(0xef5800 + static_cast<u32>(kind) * 4, Rd<s32>(0xef5800 + static_cast<u32>(kind) * 4) + 1);
    }
    return kind + 100;
}
int __cdecl FakeFind(int k)
{
    g_calls.push_back({'b', k, 0, 0, 0, 0});
    return (k % 3 == 0) ? 0 : 0x500 + k;
}
int __cdecl FakeAmount(int building, int good)
{
    g_calls.push_back({'a', building, good, 0, 0, 0});
    return g_amountFor[static_cast<u32>(building) % 16u];
}
int __cdecl FakeCycleKind(int figure)
{
    g_calls.push_back({'k', figure, 0, 0, 0, 0});
    return g_kindFor[static_cast<u32>(figure) % 16u];
}
int ModelPopRemove(int n);
int __cdecl FakePopRemove(int n)
{
    g_calls.push_back({'r', n, 0, 0, 0, 0});
    return ModelPopRemove(n);
}
int ModelChainSum(int b);
int __cdecl FakeChainSum(int b)
{
    g_calls.push_back({'c', b, 0, 0, 0, 0});
    return ModelChainSum(b);
}
int ModelFlood(int rule, int x1, int y1, int x2, int y2);
int __cdecl FakeFloodA(int x1, int y1, int x2, int y2)
{
    g_calls.push_back({'F', x1, y1, x2, y2, 0});
    return ModelFlood(0, x1, y1, x2, y2);
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the functions

enum Fn {
    kSoldier,
    kAssign,
    kMode,
    kMargin,
    kLinked,
    kHeight,
    kImageA,
    kImageB,
    kFootprint,
    kForeign,
    kNoting,
    kRemoveCall,
    kRemove,
    kChainSum,
    kChainWork,
    kNbrFigure,
    kAtBuilding,
    kAllows,
    kGoods,
    kAccept,
    kCycleKind,
    kCategory,
    kGapA,
    kGapB,
    kClass3,
    kFloodA,
    kFloodCall,
    kFloodB,
    kFloodC,
    kTwoBit,
    kClearTwo,
    kSameHeight,
    kFnCount,
};
const ri::Replaced &Reg(int f)
{
    static const ri::Replaced *const all[kFnCount] = {
        &zr::kSideSoldierCountAdjust, &zr::kFigureAssignCycleSlot,  &zr::kModeValue56f0d0,
        &zr::kMapPointInsideMargin,   &zr::kBuildingCheckLinkedFigure, &zr::kTerrainHeightStep,
        &zr::kImageForKindA,          &zr::kImageForKindB,           &zr::kFootprintTilesClear,
        &zr::kForeignCityCheck,       &zr::kPopulationAddNoting,     &zr::kPopulationRemoveCall,
        &zr::kPopulationRemove,       &zr::kBuildingChainSum,        &zr::kBuildingChainNeedsWork,
        &zr::kNeighbourHasFigureHere, &zr::kFigureAtBuildingState78, &zr::kTerrainAllows,
        &zr::kBuildingGoodsByKind,    &zr::kBuildingCanAccept,       &zr::kFigureCycleKind,
        &zr::kTypeCategory,           &zr::kHouseLevelGapA,          &zr::kHouseLevelGapB,
        &zr::kBuildingClass3Level,    &zr::kRouteFloodReachesA,      &zr::kRouteFloodCall,
        &zr::kRouteFloodReachesB,     &zr::kRouteFloodReachesC,    &zr::kTileTwoBitField,
        &zr::kClearTwoCnt,            &zr::kNbrSameHeight};
    return *all[f];
}
int Ours(int f, int a, int b, int c, int d)
{
    switch (f) {
    case kSoldier: return zr::SideSoldierCountAdjust(a, b);
    case kAssign: return zr::FigureAssignCycleSlot(a);
    case kMode: return zr::ModeValue56f0d0(a, b);
    case kMargin: return zr::MapPointInsideMargin(a, b, c);
    case kLinked: return zr::BuildingCheckLinkedFigure(nullptr, a);
    case kHeight: return zr::TerrainHeightStep(a);
    case kImageA: return zr::ImageForKindA(a, b);
    case kImageB: return zr::ImageForKindB(a, b, c);
    case kFootprint: return zr::FootprintTilesClear(a, b, c);
    case kForeign: return zr::ForeignCityCheck(a);
    case kNoting: return zr::PopulationAddNoting(a);
    case kRemoveCall: return zr::PopulationRemoveCall(a);
    case kRemove: return zr::PopulationRemove(a);
    case kChainSum: return zr::BuildingChainSum(a);
    case kTwoBit: return zr::TileTwoBitField(a, b);
    case kClearTwo: return zr::ClearTwoCounters();
    case kSameHeight: return zr::NeighbourNextSameHeight(a, b);
    case kChainWork: return zr::BuildingChainNeedsWork(a, b);
    case kNbrFigure: return zr::NeighbourHasFigureHere(a, b);
    case kAtBuilding: return zr::FigureAtBuildingState78(a, b);
    case kAllows: return zr::TerrainAllows(a, b);
    case kGoods: return zr::BuildingGoodsByKind(a, b);
    case kAccept: return zr::BuildingCanAccept(a, b);
    case kCycleKind: return zr::FigureCycleKind(a);
    case kCategory: return zr::TypeCategory(a);
    case kGapA: return zr::HouseLevelGapA(a);
    case kGapB: return zr::HouseLevelGapB(a);
    case kClass3: return zr::BuildingClass3Level(a);
    case kFloodA: return zr::RouteFloodReachesA(a, b, c, d);
    case kFloodCall: return zr::RouteFloodCall(a, b, c, d);
    case kFloodB: return zr::RouteFloodReachesB(a, b, c, d);
    default: return zr::RouteFloodReachesC(a, b, c, d);
    }
}

// --- the model: what each function does, written from the disassembly's meaning

int ModelSoldier(int fig, int flag)
{
    if (fig <= 0) {
        return fig;
    }
    const u32 index = Rd<u8>(FA(fig, 2)) - 11u;
    DWORD at = 0;
    if (index == 29 || index == 30 || index == 31 || index == 52 || index == 53) {
        at = kLitSoldiersA;
    }
    else if (index == 0 || index == 1 || index == 2 || index == 46) {
        at = kLitSoldiersB;
    }
    if (at == 0) {
        return static_cast<int>(index);
    }
    const s32 v = static_cast<s32>(static_cast<u32>(Rd<s32>(at)) + ((flag & 0xff) ? 1u : 0xffffffffu));
    Wr<s32>(at, v);
    if (v < 0) {
        Wr<s32>(at, 0);
    }
    return v;
}
int ModelAssign(int fig)
{
    const int kind = FakeCycleKind(fig);
    const u8 type = Rd<u8>(FA(fig, 2));
    if (type == 0xa || type == 0xe || type == 6 || kind < 0) {
        return kind;
    }
    return FakeCycleSlot(fig, kind);
}
int ModelMode(int a, int mode)
{
    switch (mode) {
    case 0: return a == -1 ? 2 : a;
    case 1: return a == 2 ? 4 : 6;
    case 2: return a == -1 ? 4 : a;
    case 3: return a == 4 ? 6 : 0;
    case 4: return a == -1 ? 6 : a;
    case 5: return a == 6 ? 0 : 2;
    case 6: return a == -1 ? 0 : a;
    default: return a == 0 ? 2 : 4;
    }
}
int ModelMargin(int x, int y, int m)
{
    const u32 in = static_cast<u32>(FakeInside(x, y));
    if ((in & 0xff) == 0) {
        return static_cast<int>(in);
    }
    const s32 ex = Rd<s32>(0xda2fa0), ey = Rd<s32>(0xda2fa4);
    const s32 a = Rd<s32>(0xda2f90), b = Rd<s32>(0xda2f98), c = Rd<s32>(0xda2f9c);
    const u32 ux = static_cast<u32>(x), uy = static_cast<u32>(y), um = static_cast<u32>(m);
    if (x <= ex && y <= ey) {
        const u32 lim = static_cast<u32>(a) + static_cast<u32>(ey);
        return static_cast<int>(WithAl(lim, static_cast<s32>(ux + uy - um) < static_cast<s32>(lim)));
    }
    if (x <= ex) {
        const u32 lim = static_cast<u32>(ex) - static_cast<u32>(c);
        return static_cast<int>(WithAl(lim, static_cast<s32>(ux - uy - um) < static_cast<s32>(lim)));
    }
    if (y <= ey) {
        const u32 lim = static_cast<u32>(b) - static_cast<u32>(ey);
        return static_cast<int>(WithAl(static_cast<u32>(ey), static_cast<s32>(ux - uy + um) > static_cast<s32>(lim)));
    }
    const u32 lim = static_cast<u32>(b) + static_cast<u32>(ey) + 1;
    return static_cast<int>(WithAl(lim, static_cast<s32>(ux + uy + um) > static_cast<s32>(lim)));
}
int ModelLinked(int b)
{
    const DWORD slot = BA(b, 0x5c);
    const s32 fig = Rd<s32>(slot);
    if (fig == 0) {
        return static_cast<int>(WithAl(static_cast<u32>(b) * 7u, 0));
    }
    const u32 rec = static_cast<u32>(fig) * 0x184u;
    const bool keep = Rd<u8>(FA(fig, 6)) != 0 && Rd<s16>(FA(fig, 0x56)) == b && Rd<u8>(FA(fig, 2)) == 0x3a &&
                      (Rd<u8>(FA(fig, 0x30)) == 7 || Rd<u8>(FA(fig, 0x30)) == 8);
    if (!keep) {
        Wr<s32>(slot, 0);
    }
    return static_cast<int>(WithAl(rec, keep ? 1 : 0));
}
int ModelHeight(int tile)
{
    const DWORD at = kLitHeights + static_cast<u32>(tile);
    const s32 h = Rd<s8>(at);
    const s32 mode = Rd<s32>(0xda23f8);
    if (mode == 1 || mode == 2) {
        const u32 eax = WithAl(static_cast<u32>(h), static_cast<u32>(h + mode));
        Wr<u8>(at, static_cast<u8>(eax));
        Wr<u8>(0x8f9824, 1);
        return static_cast<int>(eax);
    }
    s32 hi = 0, lo = 0x10;
    for (int k = 0; k < 8; ++k) {
        const s32 n = Rd<s8>(at + static_cast<u32>(Rd<s32>(0x5d91a8 + static_cast<DWORD>(k) * 4)));
        hi = n > hi ? n : hi;
        lo = n < lo ? n : lo;
    }
    const s32 rule = Rd<s32>(0x665dcc);
    bool highFirst;
    if (rule == 0xb1) {
        Wr<u8>(0x8f9825, 0);
        highFirst = false;
    }
    else if (rule == 0xb2) {
        Wr<u8>(0x8f9825, 1);
        highFirst = true;
    }
    else {
        highFirst = Rd<u8>(0x8f9825) != 0;
    }
    s32 v = h;
    if (highFirst) {
        v = v > hi - 2 ? v : hi - 2;
        v = v < lo + 2 ? v : lo + 2;
    }
    else {
        v = v < lo + 2 ? v : lo + 2;
        v = v > hi - 2 ? v : hi - 2;
    }
    Wr<u8>(at, static_cast<u8>(v));
    return v;
}
const int kTableImageA[28] = {0xa42, 0xa4a, 0xa5a, 0xa6a, 0xa72, 0xa7a, 0xa8a, 0xa92, 0xa62, 0xa82,
                         0xa9a, 0xa52, 0xdf5, 0xdfd, 0xe2a, 0xe32, 0xe42, 0xe52, 0xe5a, 0xe62,
                         0xe72, 0xe7a, 0xe4a, 0xe6a, 0xe82, 0xe3a, 0xe8a, 0xe92};
int ModelImageA(int k, int j)
{
    return (k >= 0 && k < 14 && j >= 0 && j < 2) ? kTableImageA[k + 14 * j] : 0xa42;
}
int ModelImageB(int k, int j, int m)
{
    if (k < 0 || k >= 14 || j < 0 || j >= 2 || m < 1 || m > 2) {
        return 0;
    }
    const int i = k + 14 * j;
    if (m == 1) {
        return i < 12 ? 0xa + i : (i < 14 ? 0x22 + (i - 12) : (i < 26 ? 0x26 + (i - 14) : 0x3e + (i - 26)));
    }
    return i < 12 ? 0x16 + i : (i < 14 ? 0x24 + (i - 12) : (i < 26 ? 0x32 + (i - 14) : 0x40 + (i - 26)));
}
int ModelFootprint(int x, int y, int size)
{
    if (size <= 0) {
        return 1;
    }
    const int n = size < 11 ? size : 11;
    const s32 first = Rd<s16>(0x5f07f2 + static_cast<DWORD>(n) * 2);
    const s32 count = Rd<s16>(0x5f079e + static_cast<DWORD>(n) * 2);
    Wr<s32>(kLitTile, static_cast<s32>(static_cast<u32>(Rd<s32>(kLitMapFirst)) + static_cast<u32>(y) * 228u +
                                       static_cast<u32>(x)));
    for (int i = 0; i < count; ++i) {
        if (FakeFootTest(x, y, 1, n, i) != 0) {
            continue;
        }
        const u32 t = static_cast<u32>(Rd<s32>(kLitTile)) +
                      static_cast<u32>(Rd<s16>(0x78ad6c + static_cast<DWORD>(first + i) * 2));
        const u32 terrain = Rd<u32>(kLitTerrain + t * 4);
        if ((terrain & 1) == 0 && (terrain & 0x300002) == 0) {
            return 0;
        }
    }
    return 1;
}
int ModelForeign(int v)
{
    if (Rd<u16>(0x902d44) == 0) {
        return 0;
    }
    const int k = FakeCityIndex(v);
    if (k == -1) {
        return static_cast<int>(0xffffff00u);
    }
    const int found = FakeFind(k);
    if (found != 0) {
        return static_cast<int>(WithAl(static_cast<u32>(found), 0));
    }
    const u32 flag = static_cast<u32>(FakeCityFlag(k));
    return static_cast<int>(WithAl(flag, (flag & 0xff) == 0));
}
int ModelNoting(int n)
{
    Wr<s32>(kLitNoted, n);
    return FakePopAdd(n);
}
int ModelPopRemove(int n)
{
    s32 p = static_cast<s32>(static_cast<u32>(Rd<s32>(kLitPopulation)) - static_cast<u32>(n));
    Wr<s32>(kLitPopulation, p);
    if (p < 0) {
        Wr<s32>(kLitPopulation, 0);
    }
    return FakeHighest();
}
int ChainCount(int type)
{
    return (type != 0x3a && type > 0x3c && type <= 0x3e) ? 15 : 8;
}
int ModelChainSum(int b)
{
    const int n = ChainCount(Rd<s16>(BA(b, 0x10)));
    u32 sum = 0;
    for (int i = 0; i < n; ++i) {
        const int next = Rd<s16>(BA(b, 0x3a));
        if (next <= 0) {
            return 0;
        }
        b = next;
        if (Rd<s16>(BA(b, 0x12)) != 0) {
            sum += static_cast<u32>(static_cast<s32>(Rd<s16>(BA(b, 0x3c))));
        }
    }
    return static_cast<int>(sum);
}
int ModelChainWork(int b, int good)
{
    const u32 sum = static_cast<u32>(FakeChainSum(b));
    const int type = Rd<s16>(BA(b, 0x10));
    const int n = ChainCount(type);
    if (static_cast<u32>(n) * 400u == sum) {
        return static_cast<int>(WithAl(sum, 0));
    }
    int full = 0;
    int at = b;
    for (int i = 0; i < n; ++i) {
        at = Rd<s16>(BA(at, 0x3a));
        if (at > 0 && Rd<s16>(BA(at, 0x3c)) > 0) {
            ++full;
        }
    }
    const int amount = FakeAmount(b, good);
    if (amount % 400 != 0) {
        return static_cast<int>(WithAl(static_cast<u32>(amount / 400), 1));
    }
    return static_cast<int>(WithAl(static_cast<u32>(n), full != n));
}
int ModelNbrFigure(int tile, int type)
{
    const u32 first = static_cast<u32>(Rd<s32>(kLitMapFirst));
    u32 eax = 0;
    for (int k = 0; k < 8; ++k) {
        eax = static_cast<u32>(Rd<s32>(0x5d9240 + static_cast<DWORD>(k) * 4)) + static_cast<u32>(tile);
        for (int f = Rd<s16>(kLitFigureGrid + eax * 2); f != 0; f = Rd<s16>(FA(f, 0))) {
            eax = static_cast<u32>(f) * 0x184u;
            if (Rd<u8>(FA(f, 2)) == static_cast<u32>(type) && Rd<u8>(FA(f, 0x30)) == 8 &&
                first + static_cast<u32>(static_cast<s32>(Rd<s16>(FA(f, 0x54)))) +
                        static_cast<u32>(static_cast<s32>(Rd<s16>(FA(f, 0x118)))) * 228u ==
                    static_cast<u32>(tile)) {
                return static_cast<int>(WithAl(eax, 1));
            }
        }
    }
    return static_cast<int>(WithAl(eax, 0));
}
int ModelAtBuilding(int fig, int b)
{
    const u32 rec = static_cast<u32>(fig) * 0x184u;
    if (Rd<u8>(FA(fig, 2)) != 0x3a) {
        return static_cast<int>(WithAl(rec, 0));
    }
    const u32 own = Rd<u32>(FA(fig, 0x20));
    const u8 state = Rd<u8>(FA(fig, 0x30));
    return static_cast<int>(WithAl(own, own == Rd<u32>(BA(b, 0xc)) && (state == 7 || state == 8)));
}
int ModelAllows(int terrain, int mode)
{
    const u32 limit = Rd<u32>((mode & 0xff) ? 0x641f74 : 0x641fa4);
    const u32 t = static_cast<u32>(terrain);
    if (t & 0x103ad02au) {
        return static_cast<int>(WithAl(t, 0));
    }
    const u32 m = t & 0x5371267u;
    if (limit == 0 && m == 0) {
        return static_cast<int>(WithAl(m, 1));
    }
    if (Rd<s32>(0x665e2c) == 1) {
        return static_cast<int>(WithAl(m, (m & limit) != 0));
    }
    if ((m & 4) && !(limit & 4)) {
        return static_cast<int>(WithAl(m, 0));
    }
    if ((m & 0x40000) && !(limit & 0x40000)) {
        return static_cast<int>(WithAl(m, 0));
    }
    return static_cast<int>(WithAl(m, 1));
}
int GoodSlot(int k) // the slot of good k (1 .. 22) in the building's words from +0x56, -1 for the others
{
    static const int slot[22] = {5, 6, 4, 3, 2, 1, 0, 7, -1, -1, -1, -1, -1, 0xa, 0xf, -1, -1, 0xb, -1, 9, 8, 0x13};
    return k >= 1 && k <= 22 ? slot[k - 1] : -1;
}
int ModelGoods(int b, int k)
{
    return Rd<s16>(BA(b, 0x56) + static_cast<u32>(GoodSlot(k)) * 2u);
}
int ModelAccept(int b, int k)
{
    const int type = Rd<s16>(BA(b, 0x10));
    int cap = 0xc8;
    switch (type - 0x29) {
    case 7: case 12: case 13: case 40: case 94: case 95: cap = 300; break;
    case 0: case 1: case 9: case 170: cap = 500; break;
    case 81: cap = 100000; break;
    case 8: case 92: case 172: cap = 800; break;
    case 14: case 171: cap = 400; break;
    case 175: cap = 600; break;
    default: break;
    }
    static const int field[9] = {7, 9, 0xa, 0xc, 0xd, 0xe, 0x12, 0xb, 0x13};
    const int fld = (k >= 1 && k <= 9) ? field[k - 1] : -1;
    const bool second = type == 0x88 && fld == 0x12;
    const int good = Rd<s16>(BA(b, second ? 0xde : 0x12));
    const int held = Rd<s16>(BA(b, second ? 0xdc : 0x3c));
    const int flag = Rd<s16>(BA(b, second ? 0xf0 : 0x114));
    const int promised = Rd<s16>(BA(b, second ? 0xf2 : 0x116));
    if (good != k || held >= cap) {
        return static_cast<int>(WithAl(static_cast<u32>(cap), 0));
    }
    if (flag <= 0) {
        return static_cast<int>(WithAl(static_cast<u32>(cap), 1));
    }
    const s32 left = static_cast<s32>(static_cast<u32>(cap) - static_cast<u32>(promised) - static_cast<u32>(held));
    return static_cast<int>(WithAl(static_cast<u32>(left), left > 0));
}
int ModelCycleKind(int fig)
{
    if (Rd<u32>(FA(fig, 0x104)) & 0x80000) {
        return Rd<s32>(0x63a290);
    }
    const int type = Rd<u8>(FA(fig, 2));
    const int building = Rd<s16>(FA(fig, 0x52));
    const u32 record = static_cast<u32>(static_cast<s32>(Rd<s16>(FA(fig, 0x58))));
    const int btype = Rd<s16>(BA(building, 0x10));
    switch (type) {
    case 0x2f:
        if (btype == 0x49 || btype == 0xd4 || btype == 0xd7 || btype == 0xc7) {
            return -1;
        }
        break;
    case 0x25:
        switch (btype) {
        case 0xd7: return 0x127;
        case 0x44: return 0x102;
        case 0x47: return 0x10b;
        case 0x49: return (FakeScience(0) & 0xff) ? 0x127 : 0x10c;
        case 0x45: return 0x10a;
        default: return 0xfe;
        }
    case 0xb:
    case 0x27:
    case 0x2e:
        if (FakeScience(0) & 0xff) {
            return 0x16a;
        }
        break;
    case 0x28:
    case 0x29:
    case 0x2a: {
        const u8 r = Rd<u8>(record * 0x9cu + 0xdb7baa);
        if (type == 0x28 && r == 9) {
            return 0x16a;
        }
        return Rd<s32>(0x63a2c8 + static_cast<DWORD>(r) * 4);
    }
    default:
        break;
    }
    return Rd<s32>(0x6396b0 + static_cast<DWORD>(type) * 0x28);
}
int ModelCategory(int type)
{
    switch (type - 0x1a) {
    case 4: return 0xd;
    case 8: return 0xe;
    case 12: return 0xf;
    case 17: return 0x10;
    case 21: return 0x11;
    case 26: return 0x12;
    case 41: return 0x13;
    case 57: return (FakeScience(0) & 0xff) ? 0x26 : 0x14;
    case 73: return 0x15;
    case 131: return 0x16;
    case 1: return 4;
    case 111: return 5;
    case 112: return 6;
    case 0: return 0xb;
    case 115: return 3;
    case 113: return 0xa;
    case 114: return 8;
    case 116: return 7;
    case 117: return 0x17;
    case 174: return 0x23;
    case 182: return 0x24;
    case 183: return 0x25;
    default: return -1;
    }
}
int CeilHundredth(int b, int value)
{
    const s32 p = static_cast<s32>(static_cast<u32>(static_cast<s32>(Rd<s16>(BA(b, 0x1c)))) * static_cast<u32>(value));
    return p / 100 + (p % 100 != 0 ? 1 : 0);
}
int CappedValue(int b, DWORD field, int column)
{
    const int have = Rd<s16>(BA(b, field));
    const int v = FakeValue(Rd<s16>(BA(b, 0x12)), column);
    return have < v ? have : FakeValue(Rd<s16>(BA(b, 0x12)), column);
}
int ModelGapA(int b)
{
    const int type = Rd<s16>(BA(b, 0x10));
    if (type < 0xc || type > 0xe) {
        return 0;
    }
    const int need = CeilHundredth(b, FakeValue(Rd<s16>(BA(b, 0x12)), 5));
    if (type <= 0xd) {
        const int six = CappedValue(b, 0x6a, 0xd);
        return six < need ? six : need;
    }
    const int a = CappedValue(b, 0x72, 6);
    const int c = CappedValue(b, 0x6a, 0xd);
    int m = a < c ? a : c;
    m = need < m ? need : m;
    const int x = static_cast<int>(static_cast<u32>(need) - static_cast<u32>(m));
    const int y = static_cast<int>(static_cast<u32>(c) - static_cast<u32>(m));
    return x < y ? x : y;
}
int ModelGapB(int b)
{
    if (Rd<u16>(BA(b, 0x10)) != 0xe) {
        return 0;
    }
    const int need = CeilHundredth(b, FakeValue(Rd<s16>(BA(b, 0x12)), 5));
    const int a = CappedValue(b, 0x72, 6);
    const int c = CappedValue(b, 0x6a, 0xd);
    const int m = a < c ? a : c;
    return need < m ? need : m;
}
int ModelClass3(int b)
{
    switch (FakeClassRaw(b)) {
    case 0: case 1: case 11: case 12: return 3;
    case 2: case 3: case 4: case 8: case 13: return 2;
    case 5: case 6: case 7: case 9: case 10: return 1;
    default: return 0;
    }
}
// The floods, written as a plain breadth-first search over the original's queue: rule 0 (0x503a60), 1 (0x588920),
// 2 (0x58d320).
bool Passable(int rule, u32 tile)
{
    if (rule == 0) {
        return Rd<s8>(0x1046820 + tile) >= 0;
    }
    if (rule == 1) {
        return (Rd<u16>(0x105fe40 + tile * 2) & 0x11d) != 0;
    }
    return Rd<u8>(0x1053330 + tile) == 0xfb;
}
int ModelFlood(int rule, int x1, int y1, int x2, int y2)
{
    std::memset(Mem(kLitDistances), 0, 0xcb10 * 4);
    const u32 first = static_cast<u32>(Rd<s32>(kLitMapFirst));
    const u32 start = first + static_cast<u32>(y1) * 228u + static_cast<u32>(x1);
    const u32 target = first + static_cast<u32>(y2) * 228u + static_cast<u32>(x2);
    Wr<u32>(0x10df2c0, 1);
    Wr<u32>(0x102d1f4, start);
    if (rule != 2) {
        Wr<u32>(0x102d1c4, Rd<u32>(0x102d1c4) + 1);
    }
    Wr<u32>(kLitDistances + start * 4, 1);
    Wr<u32>(kLitQueue, start);
    u32 head = 0, tail = 1;
    Wr<u32>(0x102d1fc, head);
    Wr<u32>(0x102d1f8, tail);
    for (;;) {
        const u32 at = Rd<u32>(kLitQueue + head * 4);
        if (at == target) {
            break;
        }
        const u32 d = Rd<u32>(kLitDistances + at * 4) + 1;
        const u32 around[4] = {at - 228u, at + 1u, at + 228u, at - 1u};
        for (u32 n : around) {
            if (Rd<u32>(kLitDistances + n * 4) == 0 && Passable(rule, n)) {
                Wr<u32>(kLitDistances + n * 4, d);
                Wr<u32>(kLitQueue + tail * 4, n);
                tail = tail + 1 > 0xcb0f ? 0 : tail + 1;
                Wr<u32>(0x102d1f8, tail);
            }
        }
        head = head + 1 > 0xcb0f ? 0 : head + 1;
        Wr<u32>(0x102d1fc, head);
        if (head == tail) {
            break;
        }
    }
    if (rule != 0 && static_cast<s32>(target) < 0) {
        return 0;
    }
    return Rd<u32>(kLitDistances + target * 4) != 0 ? 1 : 0;
}
int Model(int f, int a, int b, int c, int d)
{
    switch (f) {
    case kSoldier: return ModelSoldier(a, b);
    case kAssign: return ModelAssign(a);
    case kMode: return ModelMode(a, b);
    case kMargin: return ModelMargin(a, b, c);
    case kLinked: return ModelLinked(a);
    case kClearTwo:
        Wr<s32>(0xfe6a8c, 0);
        Wr<s32>(0xfe6a90, 0);
        return 0;
    case kTwoBit: // the shift is the processor's: its count modulo 32
        return a < 0 ? 0 : static_cast<int>((Rd<u32>(0xb1e8f8 + static_cast<DWORD>(b) * 4) >>
                                            ((static_cast<u32>(a) * 2u) & 31u)) & 3u);
    case kHeight: return ModelHeight(a);
    case kImageA: return ModelImageA(a, b);
    case kImageB: return ModelImageB(a, b, c);
    case kFootprint: return ModelFootprint(a, b, c);
    case kForeign: return ModelForeign(a);
    case kNoting: return ModelNoting(a);
    case kRemoveCall: return FakePopRemove(a);
    case kRemove: return ModelPopRemove(a);
    case kChainSum: return ModelChainSum(a);
    case kChainWork: return ModelChainWork(a, b);
    case kNbrFigure: return ModelNbrFigure(a, b);
    case kSameHeight:
        for (int d = b + 1; d < 8; ++d) {
            const int t = Rd<s32>(0x5d9240 + static_cast<DWORD>(d) * 4) + a;
            if ((Rd<u16>(0x105fe40 + static_cast<DWORD>(t) * 2) & 0x1c) &&
                Rd<s16>(kLitBuildingGrid + static_cast<DWORD>(t) * 2) == 0 &&
                Rd<s8>(kLitHeights + static_cast<DWORD>(a)) == Rd<s8>(kLitHeights + static_cast<DWORD>(t))) {
                return d;
            }
        }
        return -1;
    case kAtBuilding: return ModelAtBuilding(a, b);
    case kAllows: return ModelAllows(a, b);
    case kGoods: return ModelGoods(a, b);
    case kAccept: return ModelAccept(a, b);
    case kCycleKind: return ModelCycleKind(a);
    case kCategory: return ModelCategory(a);
    case kGapA: return ModelGapA(a);
    case kGapB: return ModelGapB(a);
    case kClass3: return ModelClass3(a);
    case kFloodA: return ModelFlood(0, a, b, c, d);
    case kFloodCall: return FakeFloodA(a, b, c, d);
    case kFloodB: return ModelFlood(1, a, b, c, d);
    default: return ModelFlood(2, a, b, c, d);
    }
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    DWORD low, size;
};
const Range kWatched[] = {
    {0x8e0000, 0xd000},                       // the heights
    {0x8f9000, 0x1000},                       // the heights' two bytes
    {0x903000, 0x1000},                       // the foreign city's dword
    {0x91e000, 0x1000},                       // the dword the queries declare
    {kLitBuildings, 4000 * kLitBuildingSize}, // the buildings
    {0xda2000, 0x1000},                       // the current tile, the slope, the map's numbers
    {kLitFigures, 2000 * kLitFigureSize},     // the figures
    {0xef5000, 0x1000},                       // the counters by kind
    {0xef8000, 0x1000},                       // the two dwords of copy_clr_ef81
    {0xfe6000, 0x6000},                       // the city's data
    {0x102d000, 0x1000},                      // the floods' numbers
    {0x1078000, 0x68000},                     // the distances and the queue
};
std::vector<u8> Save()
{
    std::vector<u8> s;
    for (const Range &r : kWatched) {
        s.insert(s.end(), Mem(r.low), Mem(r.low) + r.size);
    }
    return s;
}
void Load(const std::vector<u8> &s)
{
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        std::memcpy(Mem(r.low), s.data() + at, r.size);
        at += r.size;
    }
}
long OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &after, const ri::Replaced &reg)
{
    long outside = 0;
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        for (DWORD i = 0; i < r.size; ++i, ++at) {
            if (before[at] == after[at]) {
                continue;
            }
            const DWORD a = r.low + i;
            bool in = false;
            for (int k = 0; k < reg.impl.writeCount && !in; ++k) {
                const ri::Region &w = reg.impl.writes[k];
                if (a >= w.address && a < w.address + w.stride * w.count) {
                    in = (a - w.address) % w.stride < w.size;
                }
            }
            outside += !in;
        }
    }
    return outside;
}

std::vector<long> g_marks[kFnCount];
bool g_marksOutOfRange = false;

struct Outcome {
    int result;
    std::vector<Call> calls;
    std::vector<u8> after;
};
Outcome RunOurs(int f, int a, int b, int c, int d)
{
    const ri::Replaced &reg = Reg(f);
    Outcome o{};
    g_calls.clear();
    {
        ri::BranchProbe probe(reg.branches.count);
        o.result = Ours(f, a, b, c, d);
        g_marks[f].resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            g_marks[f][static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    o.calls = g_calls;
    o.after = Save();
    return o;
}
bool Against(int f, int a, int b, int c, int d, bool inDomain, const char *what)
{
    const std::vector<u8> before = Save();
    const Outcome o = RunOurs(f, a, b, c, d);
    Load(before);
    g_calls.clear();
    const int want = Model(f, a, b, c, d);
    const bool sameCalls = o.calls == g_calls;
    const bool sameMemory = o.after == Save();
    Load(before);
    const long outside = OutsideDeclared(before, o.after, Reg(f));
    const u32 mask = Reg(f).compare.mask;
    const bool ok = (static_cast<u32>(o.result) & mask) == (static_cast<u32>(want) & mask) && sameCalls && sameMemory &&
                    (outside == 0 || !inDomain);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line, "%s: %s(%d, %d, %d, %d) = 0x%08x (model 0x%08x); calls %s; memory %s; %ld "
                      "byte(s) outside the declared", what ? what : "random", Reg(f).name, a, b, c, d,
                      static_cast<unsigned>(o.result), static_cast<unsigned>(want),
                      sameCalls ? "as the model" : "not the model's", sameMemory ? "as the model" : "not the model's",
                      outside);
        Check(ok, line);
    }
    return ok;
}
void Case(int f, int a, int b, int c, int d, u32 eax, const char *what)
{
    const std::vector<u8> before = Save();
    const Outcome o = RunOurs(f, a, b, c, d);
    Load(before);
    char line[300];
    std::snprintf(line, sizeof line, "%s: %s(%d, %d, %d, %d) = 0x%08x, expected 0x%08x", what, Reg(f).name, a, b, c, d,
                  static_cast<unsigned>(o.result), static_cast<unsigned>(eax));
    Check(static_cast<u32>(o.result) == eax, line);
    Against(f, a, b, c, d, true, what);
}

// --- states

std::mt19937 g_rng(0x12e5u);
int Rnd(int lo, int hi)
{
    return static_cast<int>(lo + static_cast<int>(g_rng() % static_cast<u32>(hi - lo + 1)));
}
int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}

// The small map the states use: tiles of rows 1 .. 12, columns 1 .. 12 (offset 229 + row * 228 + column).
constexpr int kMapFirst = 229;
int TileAt(int x, int y)
{
    return kMapFirst + y * 228 + x;
}

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
    std::memset(Mem(kLitTerrain), 0, 228 * 30 * 4);
    std::memset(Mem(kLitFigureGrid), 0, 228 * 30 * 2);
    std::memset(Mem(kLitBuildingGrid), 0, 228 * 30 * 2);
    std::memset(Mem(0x105fe40), 0, 228 * 30 * 2);
    std::memset(Mem(0x1046820), 0xff, 228 * 30);
    std::memset(Mem(0x1053330), 0, 228 * 30);
    std::memset(Mem(0xb1e8f8), 0, 228 * 30 * 4);
    std::memset(Mem(0xd00d68), 0, 228 * 30);
    std::memset(Mem(0xd404b8), 0, 228 * 30);
    std::memset(Mem(0xdb7000), 0, 0x6000);
    std::memset(Mem(0x902c00), 0, 0x200);
    Wr<s32>(kLitMapFirst, kMapFirst);
    // The tables of the original the functions read (their contents chosen here).
    static const int kAround8[8] = {-228, -227, 1, 229, 228, 227, -1, -229};
    for (int k = 0; k < 8; ++k) {
        Wr<s32>(0x5d91a8 + static_cast<DWORD>(k) * 4, kAround8[k]);
        Wr<s32>(0x5d9240 + static_cast<DWORD>(k) * 4, kAround8[(k + 3) % 8]);
    }
    for (int n = 0; n <= 11; ++n) {
        Wr<s16>(0x5f079e + static_cast<DWORD>(n) * 2, static_cast<s16>(n < 4 ? n + 1 : 3));
        Wr<s16>(0x5f07f2 + static_cast<DWORD>(n) * 2, static_cast<s16>(n * 4));
    }
    for (int i = 0; i < 48; ++i) {
        Wr<s16>(0x78ad6c + static_cast<DWORD>(i) * 2, static_cast<s16>((i % 4) + (i % 3) * 228));
    }
    Wr<s32>(0x63a290, 0x111);
    for (int r = 0; r < 256; ++r) {
        Wr<s32>(0x63a2c8 + static_cast<DWORD>(r) * 4, 0x200 + r);
    }
    for (int t = 0; t < 256; ++t) {
        Wr<s32>(0x6396b0 + static_cast<DWORD>(t) * 0x28, 0x300 + t);
    }
    Wr<u32>(0x641f74, 0x40004);
    Wr<u32>(0x641fa4, 0);
    Wr<s32>(0x665e2c, 0);
}

void RandomState()
{
    Clear();
    for (int i = 0; i < 64; ++i) {
        g_classFor[i % 16] = Rnd(-2, 15);
        g_kindFor[i % 16] = Pick({-1, Rnd(0, 20), Rnd(0, 400), -5});
        g_amountFor[i % 16] = Pick({0, 400, 800, Rnd(0, 2000)});
    }
    g_science = Rnd(0, 1);
    for (int b = 0; b < 64; ++b) {
        Wr<s16>(BA(b, 0x10), static_cast<s16>(Pick({0x3a, 0x3c, 0x3d, 0x3e, 0x3f, 0xc, 0xd, 0xe, 0x88, 0x30, 0x7a,
                                                    0x2a, 0x2b, 0xd3, 0xd4, 0xd6, Rnd(0, 0x110)})));
        Wr<s16>(BA(b, 0x12), static_cast<s16>(Pick({0, 1, Rnd(0, 20), Rnd(1, 9)})));
        Wr<s16>(BA(b, 0x1c), static_cast<s16>(Pick({0, Rnd(1, 300), Rnd(-50, 50)})));
        Wr<s16>(BA(b, 0x3a), static_cast<s16>(Pick({0, Rnd(1, 63), Rnd(1, 63), Rnd(1, 63), -1})));
        Wr<s16>(BA(b, 0x3c), static_cast<s16>(Pick({0, Rnd(-5, 400), 400})));
        for (int s = -1; s < 20; ++s) {
            Wr<s16>(BA(b, 0x56) + static_cast<u32>(s) * 2u, static_cast<s16>(Rnd(-100, 3000)));
        }
        Wr<s32>(BA(b, 0x5c), Pick({0, Rnd(1, 40)}));
        Wr<s16>(BA(b, 0x6a), static_cast<s16>(Rnd(-5, 60)));
        Wr<s16>(BA(b, 0x72), static_cast<s16>(Rnd(-5, 60)));
        Wr<s16>(BA(b, 0xdc), static_cast<s16>(Pick({Rnd(0, 900), 1000})));
        Wr<s16>(BA(b, 0xde), static_cast<s16>(Rnd(0, 10)));
        Wr<s16>(BA(b, 0xf0), static_cast<s16>(Rnd(-2, 3)));
        Wr<s16>(BA(b, 0xf2), static_cast<s16>(Rnd(0, 900)));
        Wr<s16>(BA(b, 0x114), static_cast<s16>(Rnd(-2, 3)));
        Wr<s16>(BA(b, 0x116), static_cast<s16>(Rnd(0, 900)));
        Wr<u32>(BA(b, 0xc), static_cast<u32>(Rnd(0, 5)));
    }
    for (int f = 0; f < 48; ++f) {
        Wr<u8>(FA(f, 2), static_cast<u8>(Pick({0x3a, 0x2f, 0x25, 0xb, 0x27, 0x2e, 0x28, 0x29, 0x2a, 0xa, 0xe, 6,
                                               0x28 + 11, 0x29 + 11, 11, 12, 13, 57, 63, 64, Rnd(0, 255)})));
        Wr<u8>(FA(f, 6), static_cast<u8>(Rnd(0, 2)));
        Wr<u32>(FA(f, 0x20), static_cast<u32>(Rnd(0, 5)));
        Wr<u8>(FA(f, 0x30), static_cast<u8>(Pick({7, 8, 3, Rnd(0, 10)})));
        Wr<s16>(FA(f, 0x52), static_cast<s16>(Rnd(0, 63)));
        Wr<s16>(FA(f, 0x54), static_cast<s16>(Rnd(0, 12)));
        Wr<s16>(FA(f, 0x56), static_cast<s16>(Rnd(0, 63)));
        Wr<s16>(FA(f, 0x58), static_cast<s16>(Rnd(0, 30)));
        Wr<u32>(FA(f, 0x104), Pick({0, 0, 0x80000}) == 0 ? 0u : 0x80000u);
        Wr<s16>(FA(f, 0x118), static_cast<s16>(Rnd(0, 12)));
        // The next figure on the tile: always a higher number, so that a tile's list ends (the original, and ours,
        // follow it until 0).
        Wr<s16>(FA(f, 0), static_cast<s16>(f < 47 ? Pick({0, 0, Rnd(f + 1, 47)}) : 0));
    }
    for (int r = 0; r < 32; ++r) {
        Wr<u8>(static_cast<DWORD>(r) * 0x9c + 0xdb7baa, static_cast<u8>(Pick({9, Rnd(0, 20)})));
    }
    for (int y = 0; y < 14; ++y) {
        for (int x = 0; x < 14; ++x) {
            const u32 t = static_cast<u32>(TileAt(x, y));
            Wr<u32>(kLitTerrain + t * 4, static_cast<u32>(Pick({0, 1, 2, 0x100000, 0x200000, Rnd(0, 0xffff)})));
            Wr<s8>(kLitHeights + t, static_cast<s8>(Rnd(-3, 12)));
            Wr<s16>(kLitFigureGrid + t * 2, static_cast<s16>(Pick({0, 0, Rnd(1, 47)})));
            Wr<s16>(kLitBuildingGrid + t * 2, static_cast<s16>(Pick({0, 0, 3})));
            Wr<u16>(0x105fe40 + t * 2, static_cast<u16>(Pick({0, 0x1c, 4, 0x11d, 0x100})));
            Wr<s8>(0x1046820 + t, static_cast<s8>(Pick({0, -1, 5})));
            Wr<u8>(0x1053330 + t, static_cast<u8>(Pick({0xfb, 0, 0xfb})));
            Wr<u32>(0xb1e8f8 + t * 4, static_cast<u32>(g_rng()));
        }
    }
    Wr<s32>(0xda23f8, Pick({1, 2, 0, 3}));
    Wr<s32>(0xfe6a8c, Rnd(-5, 5000));
    Wr<s32>(0xfe6a90, Rnd(-5, 5000));
    Wr<s32>(0x665dcc, Pick({0xb1, 0xb2, 0}));
    Wr<u8>(0x8f9825, static_cast<u8>(Rnd(0, 1)));
    Wr<u16>(0x902d44, static_cast<u16>(Pick({0, 1, 1})));
    Wr<s32>(kLitPopulation, Rnd(-10, 5000));
    Wr<s32>(kLitHighest, Rnd(0, 5000));
    Wr<s32>(kLitSoldiersA, Rnd(-3, 5));
    Wr<s32>(kLitSoldiersB, Rnd(-3, 5));
    Wr<s32>(0xda2f90, Rnd(5, 30));
    Wr<s32>(0xda2f98, Rnd(5, 30));
    Wr<s32>(0xda2f9c, Rnd(5, 30));
    Wr<s32>(0xda2fa0, Rnd(3, 9));
    Wr<s32>(0xda2fa4, Rnd(3, 9));
    Wr<u32>(0x641f74, static_cast<u32>(Pick({0, 4, 0x40000, 0x40004, 1})));
    Wr<u32>(0x641fa4, static_cast<u32>(Pick({0, 4, 0x40000})));
    Wr<s32>(0x665e2c, Pick({0, 1}));
}

// Arguments for one call; the floods also get their map (the small one).
void RandomArguments(int f, int *a, int *b, int *c, int *d)
{
    *a = *b = *c = *d = 0;
    switch (f) {
    case kSoldier: *a = Pick({0, -2, Rnd(1, 47)}); *b = Pick({0, 1, 0x100, 0x101}); break;
    case kAssign: case kCycleKind: *a = Rnd(1, 47); break;
    case kMode: *a = Pick({-1, 0, 2, 4, 6, Rnd(-3, 9)}); *b = Rnd(-2, 9); break;
    case kMargin: *a = Rnd(-2, 14); *b = Rnd(-2, 14); *c = Rnd(0, 6); break;
    case kLinked: case kChainSum: case kGapA: case kGapB: case kClass3: *a = Rnd(0, 63); break;
    case kHeight: *a = TileAt(Rnd(1, 12), Rnd(1, 12)); break;
    case kImageA: *a = Rnd(-2, 15); *b = Rnd(-2, 3); break;
    case kImageB: *a = Rnd(-2, 15); *b = Rnd(-2, 3); *c = Rnd(-2, 4); break;
    case kFootprint: *a = Rnd(1, 10); *b = Rnd(1, 10); *c = Rnd(-1, 13); break;
    case kForeign: *a = Rnd(-5, 40); break;
    case kNoting: case kRemoveCall: case kRemove: *a = Rnd(-200, 6000); break;
    case kChainWork: *a = Rnd(0, 63); *b = Rnd(0, 9); break;
    case kSameHeight: *a = TileAt(Rnd(1, 12), Rnd(1, 12)); *b = Rnd(-2, 8); break;
    case kNbrFigure: *a = TileAt(Rnd(1, 12), Rnd(1, 12)); *b = Pick({0x3a, 0x25, 12, Rnd(0, 255)}); break;
    case kAtBuilding: *a = Rnd(0, 47); *b = Rnd(0, 63); break;
    case kAllows:
        *a = Pick({0, 4, 0x40000, 0x40004, 2, 1, 0x100, static_cast<int>(g_rng())});
        *b = Pick({0, 1, 0x100});
        break;
    case kGoods: *a = Rnd(0, 63); *b = Rnd(-1, 24); break;
    case kAccept: *a = Rnd(0, 63); *b = Rnd(-1, 11); break;
    case kCategory: *a = Rnd(0x10, 0xe0); break;
    case kTwoBit: *a = Pick({Rnd(-3, 15), Rnd(16, 40), -1, 7}); *b = TileAt(Rnd(1, 12), Rnd(1, 12)); break;
    default: // the floods
        *a = Rnd(1, 12);
        *b = Rnd(1, 12);
        *c = Pick({Rnd(1, 12), 50});
        *d = Pick({Rnd(1, 12), -5});
        break;
    }
}

// A map open everywhere: the flood visits every tile of the table and its queue goes round (the tail and the head
// wrap), from a start in one of the four corners so that each of the four neighbours is the one at the wrap.
void OpenMap(int rule)
{
    Wr<s32>(kLitMapFirst, 0);
    if (rule == 0) {
        std::memset(Mem(0x1046820 - 0x400), 0, 0xcb10 + 0x800);
    }
    else if (rule == 1) {
        for (u32 t = 0; t < 0xcb10 + 0x400; ++t) {
            Wr<u16>(0x105fe40 - 0x400 + t * 2, 0x11d);
        }
    }
    else {
        std::memset(Mem(0x1053330 - 0x400), 0xfb, 0xcb10 + 0x800);
    }
    // The words past both ends of the table are read as distances there: kept not 0, so the flood stays inside. Before
    // the table lies flood B's own passable table (its last tiles), so the value is two words 0x11d there.
    for (u32 t = 0; t < 0x200; ++t) {
        Wr<u32>(kLitDistances + (0xcb10 + t) * 4, 7);
        Wr<u32>(kLitDistances - (t + 1) * 4, 0x011d011du);
    }
}

void HandCases()
{
    Clear();
    // side_soldier_cnt: figure type 0xb + 29 (group A) and 0xb + 0 (group B).
    Wr<u8>(FA(3, 2), 0xb + 29);
    Wr<s32>(kLitSoldiersA, 0);
    Case(kSoldier, 3, 1, 0, 0, 1, "a soldier comes");
    Case(kSoldier, 3, 0, 0, 0, 0xffffffffu, "one leaves when there were none: -1 in eax, 0 kept");
    Case(kSoldier, -1, 0, 0, 0, 0xffffffffu, "figure -1");
    Wr<u8>(FA(4, 2), 0xb);
    Wr<s32>(kLitSoldiersB, 5);
    Case(kSoldier, 4, 0, 0, 0, 4, "group B down");
    Wr<u8>(FA(5, 2), 0x60);
    Case(kSoldier, 5, 1, 0, 0, 0x55, "a type above the table");
    Wr<u8>(FA(5, 2), 0xb + 3);
    Case(kSoldier, 5, 1, 0, 0, 3, "a type the table leaves");
    // mode_val_56f0.
    Case(kMode, -1, 0, 0, 0, 2, "mode 0, -1");
    Case(kMode, 9, 0, 0, 0, 9, "mode 0, 9");
    Case(kMode, 2, 1, 0, 0, 4, "mode 1, 2");
    Case(kMode, 4, 3, 0, 0, 6, "mode 3, 4");
    Case(kMode, 6, 5, 0, 0, 0, "mode 5, 6");
    Case(kMode, -1, 6, 0, 0, 0, "mode 6, -1");
    Case(kMode, 0, 7, 0, 0, 2, "mode 7, 0");
    Case(kMode, 3, 9, 0, 0, 4, "mode 9, 3");
    // image tables.
    Case(kImageA, 2, 1, 0, 0, 0xe42, "image A (2, 1)");
    Case(kImageA, 14, 0, 0, 0, 0xa42, "image A k 14");
    Case(kImageB, 13, 1, 2, 0, 0x41, "image B (13, 1, 2)");
    Case(kImageB, 0, 0, 1, 0, 0xa, "image B (0, 0, 1)");
    Case(kImageB, 0, 0, 0, 0, 0, "image B m 0");
    // category.
    Case(kCategory, 0x1a + 115, 0, 0, 0, 3, "category 3");
    Case(kCategory, 0x1a + 184, 0, 0, 0, 0xffffffffu, "category past the table");
    g_science = 1;
    Case(kCategory, 0x1a + 57, 0, 0, 0, 0x26, "category with science_names 1");
    g_science = 0;
    Case(kCategory, 0x1a + 57, 0, 0, 0, 0x14, "category with science_names 0");
    // goods by kind: building 2, good 1 -> slot 5 (+0x60), good 9 -> slot -1 (+0x54).
    Wr<s16>(BA(2, 0x60), 77);
    Wr<s16>(BA(2, 0x54), -9);
    Case(kGoods, 2, 1, 0, 0, 77, "good 1");
    Case(kGoods, 2, 9, 0, 0, 0xfffffff7u, "good 9: slot -1");
    Case(kGoods, 2, 0, 0, 0, 0xfffffff7u, "good 0");
    // population.
    Wr<s32>(kLitPopulation, 100);
    Wr<s32>(kLitHighest, 150);
    Case(kRemove, 30, 0, 0, 0, 70, "population 100 less 30");
    Case(kRemove, 300, 0, 0, 0, 0, "population below 0");
    Case(kNoting, 80, 0, 0, 0, 180, "population raised by 80");
    // class 3.
    g_classFor[5] = 12;
    Case(kClass3, 5, 0, 0, 0, 3, "class 12");
    g_classFor[6] = 20;
    Case(kClass3, 6, 0, 0, 0, 0, "class 20");
    // terrain allows.
    Wr<u32>(0x641f74, 0);
    Wr<u32>(0x641fa4, 0);
    Case(kAllows, 2, 1, 0, 0, 0, "a bit of 0x103ad02a: al 0 over the terrain");
    Case(kAllows, 0x100, 1, 0, 0, 1, "no bits, no limit: al 1 over the masked 0");
    Wr<u32>(0x641f74, 4);
    Case(kAllows, 4, 1, 0, 0, 1, "bit 4 allowed: al 1 over 4");
    Wr<s32>(0x665e2c, 1);
    Case(kAllows, 0x40000, 1, 0, 0, 0x40000, "rule 1: no common bit");
    // tile_2bit: the bits at 2i; i below 0 gives 0; a count of 32 or more shifts by the count modulo 32.
    Wr<u32>(0xb1e8f8 + static_cast<DWORD>(TileAt(4, 4)) * 4, 0xe4000039u);
    Case(kTwoBit, 0, TileAt(4, 4), 0, 0, 1, "two bits at 0");
    Case(kTwoBit, 2, TileAt(4, 4), 0, 0, 3, "two bits at 4");
    Case(kTwoBit, 15, TileAt(4, 4), 0, 0, 3, "two bits at 30");
    Case(kTwoBit, 16, TileAt(4, 4), 0, 0, 1, "i 16: the shift 32 is 0");
    Case(kTwoBit, 18, TileAt(4, 4), 0, 0, 3, "i 18: the shift 36 is 4");
    Case(kTwoBit, -1, TileAt(4, 4), 0, 0, 0, "i below 0");
    // clear_two_cnt: both dwords set, 0 returned (Case compares the memory with the model's).
    Wr<s32>(0xfe6a8c, 7);
    Wr<s32>(0xfe6a90, -1);
    Case(kClearTwo, 0, 0, 0, 0, 0, "the two sums to 0");

    // bld_linked_fig: building 10's figure 5 (its record at 5 * 0x184), alive, home 10, type 0x3a.
    Clear();
    Wr<u32>(BA(10, 0x5c), 5);
    Wr<u8>(FA(5, 6), 1);
    Wr<s16>(FA(5, 0x56), 10);
    Wr<u8>(FA(5, 2), 0x3a);
    Wr<u8>(FA(5, 0x30), 7);
    Case(kLinked, 10, 0, 0, 0, 0x701, "linked figure in state 7");
    Wr<u8>(FA(5, 0x30), 8);
    Case(kLinked, 10, 0, 0, 0, 0x701, "linked figure in state 8");
    Wr<u8>(FA(5, 0x30), 3);
    Case(kLinked, 10, 0, 0, 0, 0x700, "linked figure in state 3: the link cleared");
    Wr<u32>(BA(10, 0x5c), 5);
    Wr<u8>(FA(5, 2), 0x3b);
    Case(kLinked, 10, 0, 0, 0, 0x700, "linked figure of another type: the link cleared");

    // terrain_ht_step: the tile and its eight neighbours all at height 5, so both bounds leave it.
    Clear();
    for (int k = -1; k < 8; ++k) {
        const int t = TileAt(5, 5) + (k < 0 ? 0 : Rd<s32>(0x5d91a8 + static_cast<DWORD>(k) * 4));
        Wr<s8>(kLitHeights + static_cast<DWORD>(t), 5);
    }
    Wr<s32>(0xda23f8, 0);
    Wr<s32>(0x665dcc, 0);
    Wr<u8>(0x8f9825, 0);
    Case(kHeight, TileAt(5, 5), 0, 0, 0, 5, "a flat tile, the upper bound first");
    Wr<s32>(0x665dcc, 0xb2);
    Case(kHeight, TileAt(5, 5), 0, 0, 0, 5, "a flat tile, the lower bound first");
    Wr<s32>(0x665dcc, 0);
    Wr<u8>(0x8f9825, 1);
    Case(kHeight, TileAt(5, 5), 0, 0, 0, 5, "a flat tile, no rule and the flag on: the lower bound first");
    Wr<s32>(0xda23f8, 2);
    Case(kHeight, TileAt(5, 5), 0, 0, 0, 7, "mode 2: two higher");
    Wr<s32>(0xda23f8, 1);
    Wr<s8>(kLitHeights + static_cast<DWORD>(TileAt(5, 5)), -1);
    Case(kHeight, TileAt(5, 5), 0, 0, 0, 0xffffff00u, "mode 1: one higher, in al alone");

    // footprint_clear: a size whose count of tiles is 0.
    Clear();
    Wr<s16>(0x5f079e + 5 * 2, 0);
    Case(kFootprint, 3, 3, 5, 0, 1, "a footprint of no tiles");

    // bld_chain_work: building 20 (type 0x30, so 8 links and a limit of 3200) with a chain of eight holding 400 each.
    Clear();
    Wr<s16>(BA(20, 0x10), 0x30);
    Wr<s16>(BA(20, 0x3a), 21);
    for (int b = 21; b <= 28; ++b) {
        Wr<s16>(BA(b, 0x3a), static_cast<s16>(b + 1));
        Wr<s16>(BA(b, 0x12), 1);
        Wr<s16>(BA(b, 0x3c), 400);
    }
    Case(kChainWork, 20, 3, 0, 0, 0xc00, "a chain at its limit");

    // nbr_figure_here: figure 7 on the first neighbour of tile (5, 5), type 0x25, state 8, standing at (5, 5).
    Clear();
    Wr<s16>(kLitFigureGrid + static_cast<DWORD>(TileAt(5, 5) + Rd<s32>(0x5d9240)) * 2, 7);
    Wr<u8>(FA(7, 2), 0x25);
    Wr<u8>(FA(7, 0x30), 8);
    Wr<s16>(FA(7, 0x54), 5);
    Wr<s16>(FA(7, 0x118), 5);
    Case(kNbrFigure, TileAt(5, 5), 0x25, 0, 0, 0xa01, "a neighbour's figure on the tile itself");

    // nbr_same_height: from tile (5, 5) at height -2, neighbour 2 closed, 4 with a building, 5 at height 0xfd, 7 the
    // one; passable takes a bit of 0x1c in the low byte.
    Clear();
    {
        const DWORD at = static_cast<DWORD>(TileAt(5, 5));
        const auto nbr = [&](int k) { return at + static_cast<DWORD>(Rd<s32>(0x5d9240 + static_cast<DWORD>(k) * 4)); };
        for (int k = 0; k < 8; ++k) {
            Wr<u16>(0x105fe40 + nbr(k) * 2, 0xffe3);
            Wr<s8>(kLitHeights + nbr(k), -2);
        }
        Wr<s8>(kLitHeights + at, -2);
        Case(kSameHeight, TileAt(5, 5), -1, 0, 0, 0xffffffffu, "no bit of 0x1c around");
        for (int k : {4, 5, 7}) {
            Wr<u16>(0x105fe40 + nbr(k) * 2, 0x10);
        }
        Wr<s16>(kLitBuildingGrid + nbr(4) * 2, -1);
        Wr<s8>(kLitHeights + nbr(5), -3);
        Case(kSameHeight, TileAt(5, 5), -1, 0, 0, 7, "closed, a building, another height, then the last");
        Case(kSameHeight, TileAt(5, 5), 6, 0, 0, 7, "from the direction after 6");
        Case(kSameHeight, TileAt(5, 5), 7, 0, 0, 0xffffffffu, "nothing after 7");
        Wr<s16>(kLitBuildingGrid + nbr(4) * 2, 0);
        Case(kSameHeight, TileAt(5, 5), 0, 0, 0, 4, "the building gone");
    }

    // fig_at_bld_78: figure 8 of type 0x3a, its +0x20 the building's +0x0c, state 7.
    Clear();
    Wr<u8>(FA(8, 2), 0x3a);
    Wr<u32>(FA(8, 0x20), 3);
    Wr<u32>(BA(9, 0xc), 3);
    Wr<u8>(FA(8, 0x30), 7);
    Case(kAtBuilding, 8, 9, 0, 0, 1, "state 7 at its building");
    Wr<u8>(FA(8, 0x30), 8);
    Case(kAtBuilding, 8, 9, 0, 0, 1, "state 8 at its building");

    // bld_can_accept: type 0xd8 (capacity 0x258); type 0x88 with good 7 (the second set of fields).
    Clear();
    Wr<s16>(BA(11, 0x10), 0xd8);
    Case(kAccept, 11, 1, 0, 0, 0x200, "type 0xd8, another good");
    Wr<s16>(BA(12, 0x10), 0x88);
    Wr<s16>(BA(12, 0xde), 7);
    Wr<s16>(BA(12, 0xdc), 400);
    Case(kAccept, 12, 7, 0, 0, 0x100, "type 0x88, good 7, full");
    Wr<s16>(BA(12, 0xdc), 100);
    Wr<s16>(BA(12, 0xf0), 0);
    Case(kAccept, 12, 7, 0, 0, 0x101, "type 0x88, good 7, no limit");
    Wr<s16>(BA(12, 0xf0), 1);
    Wr<s16>(BA(12, 0xf2), 50);
    Case(kAccept, 12, 7, 0, 0, 0x01, "type 0x88, good 7, room under the limit");
    Wr<s16>(BA(12, 0xf2), 250);
    Case(kAccept, 12, 7, 0, 0, 0xffffff00u, "type 0x88, good 7, over the limit");

    // fig_cycle_kind: figure 9 of type 0x2f and 0x25 at building 12, the building types the tables tell apart.
    Clear();
    Wr<s16>(FA(9, 0x52), 12);
    Wr<u8>(FA(9, 2), 0x2f);
    const struct {
        int figureType, buildingType, science;
        u32 kind;
        const char *what;
    } kinds[] = {
        {0x2f, 0x49, 0, 0xffffffffu, "type 0x2f at building type 0x49"},
        {0x2f, 0xd4, 0, 0xffffffffu, "type 0x2f at building type 0xd4"},
        {0x2f, 0xd7, 0, 0xffffffffu, "type 0x2f at building type 0xd7"},
        {0x2f, 0xc7, 0, 0xffffffffu, "type 0x2f at building type 0xc7"},
        {0x25, 0xd7, 0, 0x127, "type 0x25 at building type 0xd7"},
        {0x25, 0x44, 0, 0x102, "type 0x25 at building type 0x44"},
        {0x25, 0x47, 0, 0x10b, "type 0x25 at building type 0x47"},
        {0x25, 0x49, 1, 0x127, "type 0x25 at building type 0x49, science_names 1"},
        {0x25, 0x49, 0, 0x10c, "type 0x25 at building type 0x49, science_names 0"},
        {0x25, 0x45, 0, 0x10a, "type 0x25 at building type 0x45"},
    };
    for (const auto &k : kinds) {
        Wr<u8>(FA(9, 2), static_cast<u8>(k.figureType));
        Wr<s16>(BA(12, 0x10), static_cast<s16>(k.buildingType));
        g_science = k.science;
        Case(kCycleKind, 9, 0, 0, 0, k.kind, k.what);
    }
    g_science = 0;

    // house_gap_a: type 0xe, level 0 (the fake's values 15, 28 and 24), 100 people, +0x72 10, +0x6a 30.
    Clear();
    Wr<s16>(BA(13, 0x10), 0xe);
    Wr<s16>(BA(13, 0x12), 0);
    Wr<s16>(BA(13, 0x1c), 100);
    Wr<s16>(BA(13, 0x72), 10);
    Wr<s16>(BA(13, 0x6a), 30);
    Case(kGapA, 13, 0, 0, 0, 5, "the smaller of the two levels below the need");
    Wr<s16>(BA(13, 0x10), 0xb);
    Case(kGapA, 13, 0, 0, 0, 0, "a type below 0xc");
}

// Every entry of the seven jump tables (side_soldier_cnt 0x4e3494, mode_val_56f0 0x56f15c, bld_goods_kind 0x40cca0,
// bld_can_accept 0x48a9c8 and 0x48aa94, fig_cycle_kind 0x4e365c and 0x4e369c, type_category 0x403fb8, bld_class_3
// 0x4ea368), each against the model: the marks are one a distinct target, so the entries sharing a target are
// tested here one by one.
long TableCases()
{
    long wrong = 0;
    Clear();
    for (int type = 0; type <= 0x45; ++type) { // side_soldier_cnt: the figure type less 0xb, 0 .. 0x35 and past it
        Wr<u8>(FA(3, 2), static_cast<u8>(type));
        for (int flag : {0, 1}) {
            Wr<s32>(kLitSoldiersA, 2);
            Wr<s32>(kLitSoldiersB, 0);
            wrong += !Against(kSoldier, 3, flag, 0, 0, true, nullptr);
        }
    }
    for (int mode = -1; mode <= 8; ++mode) { // mode_val_56f0: 0 .. 6 and past it
        for (int a : {-1, 0, 2, 3, 4, 6, 7}) {
            wrong += !Against(kMode, a, mode, 0, 0, true, nullptr);
        }
    }
    for (int s = -1; s < 20; ++s) {
        Wr<s16>(BA(2, 0x56) + static_cast<u32>(s) * 2u, static_cast<s16>(100 + s));
    }
    for (int k = -1; k <= 24; ++k) { // bld_goods_kind: k less 1, 0 .. 0x15 and past it
        wrong += !Against(kGoods, 2, k, 0, 0, true, nullptr);
    }
    for (int type = 0x27; type <= 0xdb; ++type) { // bld_can_accept: the type less 0x29, 0 .. 0xaf and past it
        Wr<s16>(BA(11, 0x10), static_cast<s16>(type));
        Wr<s16>(BA(11, 0x12), 3);
        Wr<s16>(BA(11, 0x3c), 50);
        Wr<s16>(BA(11, 0x114), 1);
        Wr<s16>(BA(11, 0x116), 20);
        for (int k = -1; k <= 11; ++k) { // and the good less 1, 0 .. 8 and past it
            wrong += !Against(kAccept, 11, k, 0, 0, true, nullptr);
        }
    }
    Wr<s16>(FA(9, 0x52), 12);
    Wr<s16>(FA(9, 0x58), 3);
    for (int type = 0; type <= 0x35; ++type) { // fig_cycle_kind: the figure type less 0xb, 0 .. 0x24 and past it
        Wr<u8>(FA(9, 2), static_cast<u8>(type));
        for (int btype : {0x30, 0x49, 0xd4, 0xd7, 0xc7}) {
            Wr<s16>(BA(12, 0x10), static_cast<s16>(btype));
            for (int science : {0, 1}) {
                g_science = science;
                wrong += !Against(kCycleKind, 9, 0, 0, 0, true, nullptr);
            }
        }
    }
    Wr<u8>(FA(9, 2), 0x25);
    for (int btype = 0x42; btype <= 0xda; ++btype) { // and for type 0x25 the building type less 0x44, 0 .. 0x93
        Wr<s16>(BA(12, 0x10), static_cast<s16>(btype));
        for (int science : {0, 1}) {
            g_science = science;
            wrong += !Against(kCycleKind, 9, 0, 0, 0, true, nullptr);
        }
    }
    g_science = 0;
    for (int type = 0x17; type <= 0xd4; ++type) { // type_category: the type less 0x1a, 0 .. 0xb7 and past it
        for (int science : {0, 1}) {
            g_science = science;
            wrong += !Against(kCategory, type, 0, 0, 0, true, nullptr);
        }
    }
    g_science = 0;
    for (int k = -2; k <= 16; ++k) { // bld_class_3: 0x4e8d20's class, 0 .. 0xd and past it
        g_classFor[7] = k;
        wrong += !Against(kClass3, 7, 0, 0, 0, true, nullptr);
    }
    char line[160];
    std::snprintf(line, sizeof line, "jump tables: every entry of the seven against the model, %ld wrong", wrong);
    Check(wrong == 0, line);
    return wrong;
}

#if defined(ZEUS_MATCHED_TESTS)
// The matched functions (matched/): no branch marks (the offline comparison reaches every run of the original's code);
// here against the same reading of the disassembly, result and the bytes written.
int MatchedModel(int which, int a, int b)
{
    switch (which) {
    case 0: { // copy_clr_ef81
        const s32 v = Rd<s32>(0xf9c0f4);
        Wr<s32>(0xef8194, 0);
        Wr<s32>(0xef8178, v);
        return v;
    }
    case 1: { // slot_pick_used (a = k, b = flag)
        auto used = [](int i) { return Rd<s16>(0x902c10 + static_cast<DWORD>(i) * 2) != -1; };
        int count = 0;
        if ((b & 0xff) == 0) {
            for (int j = 0; j < 8; ++j) {
                count += used(j);
            }
        }
        int i;
        if (a == 8 && (b & 0xff) == 0) {
            i = Rd<s32>(0xf137d4) & (count <= 2 ? 1 : count <= 4 ? 3 : 7);
        }
        else {
            i = a - 1;
            if (b & 0xff) {
                for (int j = 0; j < 8; ++j) {
                    if (used(i)) {
                        return i;
                    }
                    i = i + 1 >= 16 ? 8 : i + 1;
                }
                return i;
            }
        }
        for (int j = 0; j < 8; ++j) {
            if (used(i)) {
                return i;
            }
            i = i + 1 >= 8 ? 0 : i + 1;
        }
        return i;
    }
    default: { // tile_slope_ext (a = x, b = y)
        int t = Rd<s32>(kLitMapFirst) + b * 228 + a;
        const int v = Rd<u8>(0xd00d68 + static_cast<DWORD>(t)) & 0xf;
        const int n = v >= 1 && v <= 5 ? v + 1 : 1;
        Wr<s32>(0xda23ec, n);
        Wr<s32>(0xda23e8, n);
        for (int i = 0; i < n && (Rd<u8>(0xd404b8 + static_cast<DWORD>(t)) & 7); ++i) {
            --t;
        }
        for (int i = 0; i < n && (Rd<u8>(0xd404b8 + static_cast<DWORD>(t)) & 0x38); ++i) {
            t -= 228;
        }
        return t;
    }
    }
}
int MatchedOurs(int which, int a, int b)
{
    switch (which) {
    case 0: return zr::matched::copy_clr_ef81();
    case 1:
        // As the game calls it (0x483e7a .. 0x483e7d): the flag a whole dword whose upper 24 bits
        // are whatever ecx held; the function reads its low byte.
        return reinterpret_cast<int(__cdecl *)(int, int)>(&zr::matched::slot_pick_used)(a, b);
    default: return zr::matched::tile_slope_ext(a, b);
    }
}
void MatchedCases()
{
    static const char *const names[3] = {"copy_clr_ef81", "slot_pick_used", "tile_slope_ext"};
    long compared = 0, wrong = 0;
    for (int state = 0; state < 20; ++state) {
        RandomState();
        Wr<s32>(0xf9c0f4, Rnd(-100, 100000));
        Wr<s32>(0xf137d4, static_cast<s32>(g_rng()));
        for (int i = 0; i < 16; ++i) {
            Wr<s16>(0x902c10 + static_cast<DWORD>(i) * 2, static_cast<s16>(Pick({-1, -1, Rnd(0, 50)})));
        }
        for (int y = 0; y < 14; ++y) {
            for (int x = 0; x < 14; ++x) {
                const DWORD t = static_cast<DWORD>(TileAt(x, y));
                Wr<u8>(0xd00d68 + t, static_cast<u8>(Rnd(0, 255)));
                Wr<u8>(0xd404b8 + t, static_cast<u8>(Pick({0, 7, 0x38, 0x3f, Rnd(0, 255)})));
            }
        }
        for (int which = 0; which < 3; ++which) {
            for (int i = 0; i < 80; ++i) {
                int a = 0, b = 0;
                switch (which) {
                case 1:
                    a = Pick({8, 8, Rnd(1, 16)});
                    b = Pick({0, 1, 0x100, static_cast<int>(g_rng() & 0xffffff00u) | Rnd(0, 1)});
                    break;
                case 2: a = Rnd(7, 12); b = Rnd(7, 12); break;
                default: break;
                }
                const std::vector<u8> before = Save();
                const int ours = MatchedOurs(which, a, b);
                const std::vector<u8> afterOurs = Save();
                Load(before);
                const int want = MatchedModel(which, a, b);
                const bool ok = ours == want && afterOurs == Save();
                Load(before);
                ++compared;
                if (!ok) {
                    ++wrong;
                    char line[200];
                    std::snprintf(line, sizeof line, "matched %s(%d, %d) = %d, model %d", names[which], a, b, ours, want);
                    Check(false, line);
                }
            }
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "matched functions: %ld calls against the model (result and memory), %ld wrong",
                  compared, wrong);
    Check(wrong == 0, line);
}
#endif

} // namespace

int main()
{
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    WriteJump(kLitFootTest, reinterpret_cast<const void *>(&FakeFootTest));
    WriteJump(kLitCityIndex, reinterpret_cast<const void *>(&FakeCityIndex));
    WriteJump(kLitCityFlag, reinterpret_cast<const void *>(&FakeCityFlag));
    WriteJump(kLitPopAdd, reinterpret_cast<const void *>(&FakePopAdd));
    WriteJump(kLitPopHighest, reinterpret_cast<const void *>(&FakeHighest));
    WriteJump(kLitClassRaw, reinterpret_cast<const void *>(&FakeClassRaw));
    WriteJump(kLitScience, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kLitValue, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(kLitInside, reinterpret_cast<const void *>(&FakeInside));
    WriteJump(kLitCycleSlot, reinterpret_cast<const void *>(&FakeCycleSlot));
    WriteJump(kLitFind, reinterpret_cast<const void *>(&FakeFind));
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    WriteJump(kLitCycleKind, reinterpret_cast<const void *>(&FakeCycleKind));
    WriteJump(kLitPopRemove, reinterpret_cast<const void *>(&FakePopRemove));
    WriteJump(kLitChainSum, reinterpret_cast<const void *>(&FakeChainSum));
    WriteJump(kLitFloodA, reinterpret_cast<const void *>(&FakeFloodA));

    // The registrations, as the disassembly gives them.
    struct R {
        const char *name;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args;
        ri::Kind kind;
        u32 mask;
        int marks;
    };
    constexpr ri::Conv C = ri::Conv::kCdecl;
    constexpr ri::Kind P = ri::Kind::kPure, S = ri::Kind::kStateful;
    const R regs[kFnCount] = {
        {"side_soldier_cnt", 0x4e3420, {0x8b, 0x44, 0x24, 0x04, 0x33, 0xc9, 0x3b, 0xc1}, C, 2, S, ~0u, 15},
        {"fig_assign_slot", 0x4dd0b0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x56, 0xe8, 0x35}, C, 1, S, ~0u, 8},
        {"mode_val_56f0", 0x56f0d0, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x06, 0x77}, C, 2, P, ~0u, 15},
        {"map_inside_mgn", 0x496080, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0x7c}, C, 3, P, ~0u, 8},
        {"bld_linked_fig", 0x53e650, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x8d, 0x04, 0xf5}, ri::Conv::kThiscall, 1, S, ~0u,
         12},
        {"terrain_ht_step", 0x45fa20, {0x8b, 0x0d, 0xf8, 0x23, 0xda, 0x00, 0x55, 0x8b}, C, 1, S, ~0u, 24},
        {"image_kind_a", 0x482360, {0x8b, 0x4c, 0x24, 0x04, 0x83, 0xec, 0x70, 0x85}, C, 2, P, ~0u, 8},
        {"image_kind_b", 0x4825c0, {0x83, 0xec, 0x70, 0x33, 0xc0, 0x56, 0x8b, 0x74}, C, 3, P, ~0u, 16},
        {"footprint_clear", 0x4a4840, {0x53, 0x8b, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x85}, C, 3, S, ~0u, 14},
        {"foreign_city_chk", 0x5b9410, {0x66, 0x83, 0x3d, 0x44, 0x2d, 0x90, 0x00, 0x00}, C, 1, S, 0xffu, 6},
        {"pop_add_note", 0x5675b0, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xa3, 0x54, 0x91}, C, 1, S, ~0u, 0},
        {"pop_remove_call", 0x5675d0, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x46, 0x00}, C, 1, S, ~0u, 0},
        {"pop_remove", 0x567620, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0d, 0x7c, 0x6a}, C, 1, S, ~0u, 2},
        {"bld_chain_sum", 0x5b23a0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04}, C, 1, P, ~0u, 12},
        {"bld_chain_work", 0x5b4670, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x56}, C, 2, P, ~0u, 30},
        {"nbr_figure_here", 0x4a8650, {0x8b, 0x54, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8b}, C, 2, P, ~0u, 12},
        {"fig_at_bld_78", 0x541610, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0x49}, C, 2, P, ~0u, 8},
        {"terrain_allows", 0x569d90, {0x8a, 0x44, 0x24, 0x08, 0x8b, 0x0d, 0x74, 0x1f}, C, 2, P, ~0u, 18},
        {"bld_goods_kind", 0x40cc10, {0x8b, 0x44, 0x24, 0x08, 0x48, 0x83, 0xf8, 0x15}, C, 2, P, ~0u, 17},
        {"bld_can_accept", 0x48a880, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04}, C, 2, P, ~0u, 40},
        {"fig_cycle_kind", 0x4e34f0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x34}, C, 1, S, ~0u, 30},
        {"type_category", 0x403f00, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xe6, 0x3d}, C, 1, S, ~0u, 25},
        {"house_gap_a", 0x4ff8d0, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8d}, C, 1, S, ~0u, 26},
        {"house_gap_b", 0x4ffa60, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xcd}, C, 1, S, ~0u, 14},
        {"bld_class_3", 0x4ea330, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xe6, 0xe9}, C, 1, S, ~0u, 5},
        {"route_flood_a", 0x503a60, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, C, 4, S, ~0u, 30},
        {"route_flood_call", 0x58bc40, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c}, C, 4, S, ~0u, 0},
        {"route_flood_b", 0x588920, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, C, 4, S, ~0u, 34},
        {"route_flood_c", 0x58d320, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, C, 4, S, ~0u, 34},
        {"tile_2bit", 0x4a30e0, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7d, 0x03}, C, 2, P, ~0u, 2},
        {"clear_two_cnt", 0x566d20, {0x33, 0xc0, 0xa3, 0x8c, 0x6a, 0xfe, 0x00, 0xa3}, C, 0, S, ~0u, 0},
        {"nbr_same_height", 0x4a85f0, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14, 0x47}, C, 2, P, ~0u, 10},
    };
    for (int f = 0; f < kFnCount; ++f) {
        const R &x = regs[f];
        const ri::Replaced &r = Reg(f);
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %d arguments, %s, mask 0x%x, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.kind == P ? "pure" : "stateful",
                      static_cast<unsigned>(x.mask), x.marks);
        Check(std::strcmp(r.name, x.name) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == x.mask && r.branches.count == x.marks,
              line);
    }
    {
        bool ok = true;
        for (int f = 0; f < kFnCount; ++f) {
            const ri::Replaced &r = Reg(f);
            for (int k = 0; k < r.calls.count; ++k) {
                ok = ok && !(r.calls.list[k].kind == ri::CalleeKind::kTwice && r.impl.kind == ri::Kind::kPure);
            }
        }
        Check(ok, "registrations: no pure one calls an original twice");
    }

    HandCases();
    TableCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 12; ++state) {
        RandomState();
        for (int f = 0; f < kFnCount; ++f) {
            const int n = f >= kFloodA ? 4 : 30;
            for (int i = 0; i < n; ++i) {
                int a, b, c, d;
                RandomArguments(f, &a, &b, &c, &d);
                ++compared;
                wrong += !Against(f, a, b, c, d, true, nullptr);
            }
        }
    }
    // The floods over a map open everywhere: the queue goes round; four starts, so that each neighbour is the one at
    // the wrap; the target off the map (the flood runs out) or a tile of it.
    for (int rule = 0; rule < 3; ++rule) {
        const int f = rule == 0 ? kFloodA : rule == 1 ? kFloodB : kFloodC;
        const int starts[6][2] = {{0, 0}, {227, 0}, {0, 227}, {227, 227}, {113, 113}, {10, 200}};
        for (const auto &s : starts) {
            RandomState();
            OpenMap(rule);
            ++compared;
            wrong += !Against(f, s[0], s[1], 300, -300, true, "a flood over the whole table");
            OpenMap(rule);
            ++compared;
            wrong += !Against(f, s[0], s[1], 100, 100, true, "a flood over the whole table to a tile");
        }
        // Which neighbour is the one queued at the tail's wrap, from a simulation of the floods' order on this layout:
        // from (113, 0) the south one; from (0, 0) the west one; from (113, 227) with four or five tiles before the
        // table open (the dwords before the distances 0; floods A and C) the east one; from (60, 200) with the tiles
        // 173 and 175 of the first row closed and two before the table open (A and C) the north one. Flood B cannot
        // have more tiles than the table this way (the dwords before the distances are its own last words), so its
        // north and east wraps are not reached here.
        const struct {
            int x, y, extra, blocked[2];
        } setups[] = {{113, 0, 0, {-1, -1}}, {0, 0, 0, {-1, -1}}, {113, 227, 4, {-1, -1}}, {113, 227, 5, {-1, -1}},
                      {60, 200, 2, {173, 175}}};
        for (const auto &s : setups) {
            RandomState();
            OpenMap(rule);
            for (int j = 1; j <= s.extra; ++j) {
                Wr<u32>(kLitDistances - static_cast<DWORD>(j) * 4, 0);
            }
            for (int b : s.blocked) {
                if (b >= 0) {
                    const DWORD tile = static_cast<DWORD>(b);
                    if (rule == 0) {
                        Wr<s8>(0x1046820 + tile, -1);
                    }
                    else if (rule == 1) {
                        Wr<u16>(0x105fe40 + tile * 2, 0);
                    }
                    else {
                        Wr<u8>(0x1053330 + tile, 0);
                    }
                }
            }
            ++compared;
            wrong += !Against(f, s.x, s.y, 300, -300, true, nullptr);
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model (result, callees' calls, memory, only "
                  "the declared bytes written), %ld wrong", compared, wrong);
    Check(wrong == 0, line);

#if defined(ZEUS_MATCHED_TESTS)
    MatchedCases();
#endif

    // The marks approved as not reachable (the same two the offline comparison's list has, with the reason there):
    // flood B's queue wrapping at the north and the east neighbour. Each must still be unreached here.
    const struct {
        int f, mark;
    } approved[] = {{kFloodB, 7}, {kFloodB, 13}};
    const auto isApproved = [&](int f, int k) {
        for (const auto &a : approved) {
            if (a.f == f && a.mark == k) {
                return true;
            }
        }
        return false;
    };
    for (int f = 0; f < kFnCount; ++f) {
        const ri::Replaced &r = Reg(f);
        std::string unreached, listedReached;
        for (int k = 0; k < r.branches.count; ++k) {
            const bool reached =
                g_marks[f].size() > static_cast<std::size_t>(k) && g_marks[f][static_cast<std::size_t>(k)] != 0;
            if (!reached && !isApproved(f, k)) {
                unreached += " " + std::to_string(k);
            }
            if (reached && isApproved(f, k)) {
                listedReached += " " + std::to_string(k);
            }
        }
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached but the approved ones "
                      "(unreached:%s)", r.name, r.branches.count, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty(), line);
        if (!listedReached.empty()) {
            std::snprintf(line, sizeof line, "%s: marks approved as not reachable that were reached:%s", r.name,
                          listedReached.c_str());
            Check(false, line);
        }
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
