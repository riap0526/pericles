// Offline test of games/zeus/reimpl/war_and_moves and undo_countdown: twelve small searches and moves of soldiers,
// companies, monsters and other figures (the nearest target and its weights, a shooter turning to its target, the next
// step of a route, the nearest building of a company, the nearest of eight points, a monster kind's flag, the nearest
// figure of kind 0x35, the nearest reachable soldier, the best of five values, a free water tile, the sides a roaming
// figure may take) and the undo button's countdown, against what the disassembly of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) says they do, on a copy of the game's address range
// (core::site::g_imageShift) with fake callees (no game, no DLL). The test places its data at addresses it writes as
// literals (not the implementation's constants).
//
// The callees are jumps in the copy to fakes that record the call (who, arguments, order) and answer from a small
// model of their own: figure_stat 0x4e1b20, figure_find_target 0x4e1670 and flood_from_tile 0x58d500 (still the
// original's), and the replaced ones these functions call through their registrations (fig_target_at 0x4e1440,
// calc_general_direction 0x58cff0, calc_missile_shooter_direction 0x58d1f0, route_flood_call 0x58bc40,
// route_flood_b 0x588920, tile_2bit 0x4a30e0). The fakes' answers carry junk in the high bytes where only a part is
// used, so that a caller reading more would differ; the two floods write the distances of a few tiles (inside what the
// registrations declare). Hand-written cases with eax and the memory as literals; random states against a model
// written a second way (by what each function means), calling the same fakes: the whole eax, the calls and the memory
// must be the same, and every byte our code changed must be one the registration declares (the copy is watched for
// writes, so a byte changed anywhere in it is seen). Every branch mark reached. This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code.
#include "games/zeus/reimpl/undo_countdown.h"
#include "games/zeus/reimpl/war_and_moves.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_carriers.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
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
using s16 = std::int16_t;
using s32 = std::int32_t;

int g_failed = 0;
void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr u32 kFig = 0xdbd788, kFigSize = 0x184;
constexpr u32 kBld = 0x92e658, kBldSize = 0x118;
constexpr u32 kArmy = 0xdb7b40, kArmySize = 0x9c;
constexpr u32 kRoutes = 0xe7aec8; // 500 bytes a route
constexpr u32 kBest = 0xdbb834, kCurrent = 0xef57ec;
constexpr u32 kFoundY = 0xf13940, kFoundX = 0xf13944, kMeasY = 0xf13958, kMeasX = 0xf1395c;
constexpr u32 kTargetX = 0xfeaff0, kTargetY = 0xfeaff4;
constexpr u32 kMapW = 0xda2f78, kMapH = 0xda2f7c, kMapOff = 0xda2f80;
constexpr u32 kDist = 0x1079460, kPtsX = 0x902bc4, kPtsY = 0x902bd4;
constexpr u32 kTerrain = 0xcce128, kFigGrid = 0xd0d878, kBldGrid = 0xd26e98;
constexpr u32 kSides = 0xda2470, kKindBits = 0x6396a4, kSteps = 0x637fd4;
constexpr u32 kUndoOn = 0xda2374, kUndoReady = 0xda236c, kUndoCount = 0xda2368, kUndoAction = 0xda2370;
constexpr u32 kUndoKept = 0xda22d0, kUndoStop = 0x91bca4, kUndoDirty = 0xf2a6ce;
constexpr u32 kKeptNumbers = 0xd7fc08, kKeptRecords = 0xd7fff0;
constexpr u32 kAtStat = 0x4e1b20, kAtFind = 0x4e1670, kAtFloodFrom = 0x58d500, kAtTargetAt = 0x4e1440,
              kAtGeneral = 0x58cff0, kAtShooter = 0x58d1f0, kAtFloodCall = 0x58bc40, kAtFloodB = 0x588920,
              kAtTile2 = 0x4a30e0;
constexpr u32 kTiles = 0xcb10;

// The copy of the game's range: from the image's base to past the flood's tables.
constexpr u32 kLow = 0x400000, kHigh = 0x1100000, kSize = kHigh - kLow, kPage = 0x1000;
u8 *g_memory = nullptr;
std::vector<u8> g_base; // the copy as the case set it

u8 *Mem(u32 address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08x, outside its copy of the game's range\n",
                    static_cast<unsigned>(address));
        std::exit(1);
    }
    return g_memory + (address - kLow);
}
template <typename T> T Rd(u32 address)
{
    T v;
    std::memcpy(&v, Mem(address), sizeof(T));
    return v;
}
template <typename T> void Wr(u32 address, T v)
{
    std::memcpy(Mem(address), &v, sizeof(T));
}
u8 Byte(u32 a)
{
    return Rd<u8>(a);
}
u16 Word(u32 a)
{
    return Rd<u16>(a);
}
s32 SW(u32 a) // a word sign-extended
{
    return Rd<s16>(a);
}
u32 Dword(u32 a)
{
    return Rd<u32>(a);
}
u32 FA(s32 figure, u32 field)
{
    return kFig + static_cast<u32>(figure) * kFigSize + field;
}
u32 BA(s32 building, u32 field)
{
    return kBld + static_cast<u32>(building) * kBldSize + field;
}
u32 AA(s32 company, u32 field)
{
    return kArmy + static_cast<u32>(company) * kArmySize + field;
}

std::mt19937 g_rng(0x4a31e0u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}
bool OneIn(int n)
{
    return Rnd(1, n) == 1;
}

u32 g_salt = 0;
u32 Mix(u32 a, u32 b, u32 c = 0)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + g_salt) * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}

// --- the callees

struct Call {
    char who;
    u32 a[4];
    bool operator==(const Call &o) const
    {
        return who == o.who && std::memcmp(a, o.a, sizeof a) == 0;
    }
};
std::vector<Call> g_calls;
void Record(char who, u32 a0, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0)
{
    g_calls.push_back(Call{who, {a0, a1, a2, a3}});
}

// An answer a hand case fixes; otherwise the fake's own model.
struct Fixed {
    bool on = false;
    u32 v = 0;
};
Fixed g_fixStat, g_fixAt, g_fixFind, g_fixShooter, g_fixGeneral, g_fixFloodCall, g_fixFloodB;
u32 Answer(const Fixed &f, u32 own)
{
    return f.on ? f.v : own;
}
void Unfix()
{
    g_fixStat = g_fixAt = g_fixFind = g_fixShooter = g_fixGeneral = g_fixFloodCall = g_fixFloodB = Fixed{};
}

// The tiles whose distances the floods write, and (for a hand case) the distances themselves.
std::vector<u32> g_floodTiles;
std::vector<s32> g_floodFixed;
void FloodWrite(u32 x, u32 y)
{
    for (std::size_t k = 0; k < g_floodTiles.size(); ++k) {
        const u32 t = g_floodTiles[k];
        s32 d;
        if (k < g_floodFixed.size()) {
            d = g_floodFixed[k];
        }
        else {
            const u32 h = Mix(t, x, y);
            switch (h % 8u) {
            case 0: d = 0; break;
            case 1: d = -static_cast<s32>(h >> 20 & 7u); break;
            case 2: d = 10000; break;
            case 3: d = 10000 + static_cast<s32>(h >> 24); break;
            default: d = 1 + static_cast<s32>(h >> 16 & 63u); break;
            }
        }
        Wr<s32>(kDist + 4 * t, d);
    }
}

// figure_stat (figure, item): the company's +0x6a as the original's start writes it (a company with +0x69 0 and
// +0x6a 11 or more gets 10); for item 6 the range 3 .. 20.
int __cdecl FakeStat(int figure, int item)
{
    Record('s', static_cast<u32>(figure), static_cast<u32>(item));
    const s32 company = SW(FA(figure, 0x60));
    if (company != 0 && Byte(AA(company, 0x69)) == 0 && Byte(AA(company, 0x6a)) >= 11) {
        Wr<u8>(AA(company, 0x6a), 10);
    }
    return static_cast<int>(Answer(g_fixStat, 3 + Mix(static_cast<u32>(figure), static_cast<u32>(item)) % 18u));
}
// fig_target_at (x, y, limit): junk in every bit.
int __cdecl FakeTargetAt(int x, int y, int limit)
{
    Record('a', static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(limit));
    return static_cast<int>(Answer(g_fixAt, Mix(static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(limit))));
}
// figure_find_target (figure, limit): a figure 0 .. 120.
int __cdecl FakeFind(int figure, int limit)
{
    Record('f', static_cast<u32>(figure), static_cast<u32>(limit));
    return static_cast<int>(Answer(g_fixFind, Mix(static_cast<u32>(figure), static_cast<u32>(limit), 1) % 121u));
}
// calc_missile_shooter_direction (x1, y1, x2, y2): junk in every bit (the caller keeps all of eax).
int __cdecl FakeShooter(int x1, int y1, int x2, int y2)
{
    Record('m', static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    return static_cast<int>(Answer(g_fixShooter, Mix(static_cast<u32>(x1) ^ static_cast<u32>(x2) << 8,
                                                      static_cast<u32>(y1) ^ static_cast<u32>(y2) << 8, 2)));
}
// calc_general_direction (x1, y1, x2, y2): a direction 0 .. 8 in al, junk above (the caller keeps only al).
int __cdecl FakeGeneral(int x1, int y1, int x2, int y2)
{
    Record('g', static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    const u32 h =
        Mix(static_cast<u32>(x1) ^ static_cast<u32>(x2) << 8, static_cast<u32>(y1) ^ static_cast<u32>(y2) << 8, 3);
    return static_cast<int>(Answer(g_fixGeneral, (h & 0xffffff00u) | (h % 3u == 0 ? 8u : h % 9u)));
}
// route_flood_call (x1, y1, x2, y2): writes the distances, junk in eax.
int __cdecl FakeFloodCall(int x1, int y1, int x2, int y2)
{
    Record('c', static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    FloodWrite(static_cast<u32>(x1), static_cast<u32>(y1));
    return static_cast<int>(Answer(g_fixFloodCall, Mix(static_cast<u32>(x1), static_cast<u32>(y1), 4)));
}
// route_flood_b (x1, y1, x2, y2): 0 (not reached) or junk.
int __cdecl FakeFloodB(int x1, int y1, int x2, int y2)
{
    Record('b', static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    const u32 h =
        Mix(static_cast<u32>(x1) ^ static_cast<u32>(x2) << 10, static_cast<u32>(y1) ^ static_cast<u32>(y2) << 10, 5);
    return static_cast<int>(Answer(g_fixFloodB, h % 4u == 0 ? 0u : (h | 0x100u)));
}
// flood_from_tile (x, y): writes the distances, junk in eax.
int __cdecl FakeFloodFrom(int x, int y)
{
    Record('o', static_cast<u32>(x), static_cast<u32>(y));
    FloodWrite(static_cast<u32>(x), static_cast<u32>(y));
    return static_cast<int>(Mix(static_cast<u32>(x), static_cast<u32>(y), 6));
}
// tile_2bit (bits, tile): 0 .. 3.
int __cdecl FakeTile2(int bits, int tile)
{
    Record('t', static_cast<u32>(bits), static_cast<u32>(tile));
    return static_cast<int>(Mix(static_cast<u32>(bits), static_cast<u32>(tile), 7) % 4u);
}

void WriteJump(u32 at, const void *to)
{
    u8 *p = Mem(at);
    const u32 from = static_cast<u32>(reinterpret_cast<std::uintptr_t>(p)) + 5;
    const u32 rel = static_cast<u32>(reinterpret_cast<std::uintptr_t>(to)) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the copy: cleared for every state, watched for writes

void Clear()
{
    std::memset(g_memory, 0, kSize);
    WriteJump(kAtStat, reinterpret_cast<const void *>(&FakeStat));
    WriteJump(kAtTargetAt, reinterpret_cast<const void *>(&FakeTargetAt));
    WriteJump(kAtFind, reinterpret_cast<const void *>(&FakeFind));
    WriteJump(kAtShooter, reinterpret_cast<const void *>(&FakeShooter));
    WriteJump(kAtGeneral, reinterpret_cast<const void *>(&FakeGeneral));
    WriteJump(kAtFloodCall, reinterpret_cast<const void *>(&FakeFloodCall));
    WriteJump(kAtFloodB, reinterpret_cast<const void *>(&FakeFloodB));
    WriteJump(kAtFloodFrom, reinterpret_cast<const void *>(&FakeFloodFrom));
    WriteJump(kAtTile2, reinterpret_cast<const void *>(&FakeTile2));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    g_floodTiles.clear();
    g_floodFixed.clear();
    Unfix();
}
// The state is set: keep it (the pages written since the last time), and watch for writes from here.
void Snap()
{
    static std::vector<void *> pages(kSize / kPage + 1);
    ULONG_PTR n = pages.size();
    DWORD granularity = 0;
    if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, g_memory, kSize, pages.data(), &n, &granularity) != 0) {
        std::printf("FAIL GetWriteWatch\n");
        std::exit(1);
    }
    for (ULONG_PTR k = 0; k < n; ++k) {
        const std::size_t off = static_cast<std::size_t>(static_cast<u8 *>(pages[k]) - g_memory);
        std::memcpy(g_base.data() + off, g_memory + off, std::min<std::size_t>(kPage, kSize - off));
    }
}
struct Change {
    u32 address;
    u8 value;
    bool operator==(const Change &o) const
    {
        return address == o.address && value == o.value;
    }
};
// What changed since Snap (or the last Collect); the copy is put back as it was.
std::vector<Change> Collect()
{
    static std::vector<void *> pages(kSize / kPage + 1);
    ULONG_PTR n = pages.size();
    DWORD granularity = 0;
    if (GetWriteWatch(0, g_memory, kSize, pages.data(), &n, &granularity) != 0) {
        std::printf("FAIL GetWriteWatch\n");
        std::exit(1);
    }
    std::vector<Change> out;
    for (ULONG_PTR k = 0; k < n; ++k) {
        u8 *p = static_cast<u8 *>(pages[k]);
        const std::size_t off = static_cast<std::size_t>(p - g_memory);
        for (std::size_t i = 0; i < kPage && off + i < kSize; ++i) {
            if (p[i] != g_base[off + i]) {
                out.push_back(Change{static_cast<u32>(kLow + off + i), p[i]});
            }
        }
        std::memcpy(p, g_base.data() + off, std::min<std::size_t>(kPage, kSize - off));
    }
    ResetWriteWatch(g_memory, kSize);
    std::sort(out.begin(), out.end(), [](const Change &a, const Change &b) { return a.address < b.address; });
    return out;
}
void Restore()
{
    Collect();
}

// --- the functions

struct Args {
    u32 self;
    int a[3];
};
enum Fn { kNear, kAt, kFace, kRoute, kForm, kPoints, kMonster, kNear35, kReach, kBest5, kWater, kRoam, kUndo, kFns };

const ri::Replaced *const kRegs[kFns] = {
    &zr::kFigureFindTargetNear,     &zr::kFigureFindTargetAt,     &zr::kFigureFaceTargetTick,
    &zr::kFigureNextRouteDirection, &zr::kFormationNearestBuilding, &zr::kFigureNearestOf8Points,
    &zr::kMonsterKindFlag,          &zr::kFigureNearestType35,    &zr::kFigureNearestReachable28,
    &zr::kBestOf5Hundreds,          &zr::kFigureFindFreeWaterTile, &zr::kRoamAdjacentRoads,
    &zr::kUndoReduceTimeAvailable};

void *Ptr(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

int Ours(Fn f, const Args &x)
{
    switch (f) {
    case kNear: return zr::FigureFindTargetNear(x.a[0], x.a[1]);
    case kAt: return zr::FigureFindTargetAt(x.a[0], x.a[1], x.a[2]);
    case kFace: return zr::FigureFaceTargetTick(x.a[0]);
    case kRoute: return zr::FigureNextRouteDirection(x.a[0]);
    case kForm: return zr::FormationNearestBuilding(x.a[0]);
    case kPoints: return zr::FigureNearestOf8Points(x.a[0]);
    case kMonster: return zr::MonsterKindFlag(Ptr(x.self));
    case kNear35: return zr::FigureNearestType35(x.a[0], x.a[1]);
    case kReach: return zr::FigureNearestReachable28(x.a[0], x.a[1]);
    case kBest5: return zr::BestOf5Hundreds(static_cast<const int *>(Ptr(x.self)));
    case kWater: return zr::FigureFindFreeWaterTile(x.a[0]);
    case kRoam: return zr::RoamAdjacentRoads(x.a[0], x.a[1]);
    default: return zr::UndoReduceTimeAvailable();
    }
}

// --- the model: a second reading of the disassembly, by what each function means

// |a - b| as the original measures it: the larger less the smaller, in 32 bits.
s32 Apart(s32 a, s32 b)
{
    const u32 ua = static_cast<u32>(a), ub = static_cast<u32>(b);
    return static_cast<s32>(a > b ? ua - ub : ub - ua);
}
// The two distances go into 0xf1395c and 0xf13958; the larger (signed) is the distance.
s32 Measure(s32 x, s32 y, s32 fx, s32 fy)
{
    const s32 dx = Apart(x, fx);
    Wr<s32>(kMeasX, dx);
    const s32 dy = Apart(y, fy);
    Wr<s32>(kMeasY, dy);
    return dx < dy ? dy : dx;
}
bool Alive(s32 i) // state 1 and not dying (+0x38 4)
{
    return Byte(FA(i, 0xe)) == 1 && Byte(FA(i, 0x38)) != 4;
}

u32 ModelNear(s32 g, s32 limit)
{
    return static_cast<u32>(FakeTargetAt(SW(FA(g, 0x14)), SW(FA(g, 0x16)), limit));
}

u32 ModelAt(s32 x, s32 y, s32 limit)
{
    Wr<s32>(kBest, limit);
    const s32 range = FakeStat(static_cast<int>(Dword(kCurrent)), 6);
    s32 best = 0, bestWeight = 0;
    for (s32 i = 1; i < 2000; ++i) {
        if (!Alive(i) || Byte(FA(i, 0x65)) != 0) {
            continue;
        }
        const u8 kind = Byte(FA(i, 0xa));
        const bool soldier = kind == 0x28 || kind == 0x29 || kind == 0x2a;
        s32 weight;
        if (soldier) {
            weight = 15;
        }
        else if (kind == 0x3f && Byte(FA(i, 0x6e)) != 8) {
            weight = Byte(FA(i, 0x130)) ? 25 : 10;
        }
        else if (kind == 0x40) {
            weight = 17;
        }
        else {
            continue;
        }
        const s32 d = Measure(x, y, SW(FA(i, 0x14)), SW(FA(i, 0x16)));
        if (soldier && d > range) {
            continue;
        }
        const s32 mine = static_cast<s32>(static_cast<u32>(weight) - static_cast<u32>(d));
        const s32 theirs = static_cast<s32>(static_cast<u32>(bestWeight) - Dword(kBest));
        if (mine > theirs) {
            Wr<s32>(kBest, d);
            best = i;
            bestWeight = weight;
        }
    }
    if (best != 0) {
        Wr<s32>(kFoundY, SW(FA(best, 0x16)));
        Wr<s32>(kFoundX, SW(FA(best, 0x14)));
    }
    return static_cast<u32>(best);
}

u32 ModelFace(s32 g)
{
    const u16 timer = static_cast<u16>(Word(FA(g, 0x36)) + 1);
    Wr<u16>(FA(g, 0x36), timer);
    if (static_cast<s16>(timer) < 20) {
        return static_cast<u32>(g);
    }
    Wr<u16>(FA(g, 0x36), 0);
    const s32 t = FakeFind(g, 5);
    const u32 dir = static_cast<u32>(FakeShooter(SW(FA(g, 0x14)), SW(FA(g, 0x16)), SW(FA(t, 0x14)), SW(FA(t, 0x16))));
    Wr<u8>(FA(g, 0x12), static_cast<u8>(dir));
    return dir;
}

u32 ModelRoute(s32 g)
{
    const s32 route = SW(FA(g, 0x3a));
    if (route > 0) {
        const s32 place = SW(FA(g, 0x3c));
        return place < SW(FA(g, 0x3e)) ? Byte(kRoutes + static_cast<u32>(route) * 500u + static_cast<u32>(place)) : 8u;
    }
    const u32 d = static_cast<u32>(FakeGeneral(SW(FA(g, 0x14)), SW(FA(g, 0x16)), SW(FA(g, 0x24)), SW(FA(g, 0x26))));
    return (d & 0xffu) == 8 ? 8u : 10u;
}

u32 ModelForm(s32 c)
{
    u32 eax = static_cast<u32>(FakeFloodCall(SW(AA(c, 0x2e)), SW(AA(c, 0x30)), -2, -2));
    const s32 tx = static_cast<s32>(Dword(kTargetX));
    s32 found = 0, best = 10000;
    for (s32 i = 1; i < 4000; ++i) {
        if (Byte(BA(i, 0)) != 1) {
            continue;
        }
        const u16 type = Word(BA(i, 0x10));
        eax = (eax & 0xffff0000u) | type;
        if (type == 0x3a || type == 0x3d || type == 0x3e || type == 0x85) {
            continue;
        }
        eax = Dword(kDist + 4 * Dword(BA(i, 0xc)));
        if (static_cast<s32>(eax) <= 0) {
            continue;
        }
        const s32 d = Measure(tx, static_cast<s32>(Dword(kTargetY)), SW(BA(i, 6)), SW(BA(i, 8)));
        eax = static_cast<u32>(d);
        if (d < best) {
            best = d;
            found = i;
        }
    }
    if (found == 0) {
        return eax;
    }
    Wr<u16>(AA(c, 0x3a), Word(BA(found, 6)));
    Wr<u16>(AA(c, 0x3c), Word(BA(found, 8)));
    Wr<u16>(AA(c, 0x3e), static_cast<u16>(found));
    return static_cast<u32>(found) * 0x118u;
}

u32 ModelPoints(s32 g)
{
    FakeFloodFrom(SW(FA(g, 0x14)), SW(FA(g, 0x16)));
    std::vector<int> on;
    for (int k = 0; k < 8; ++k) {
        if (SW(kPtsX + 2 * static_cast<u32>(k)) > 0) {
            on.push_back(k);
        }
    }
    if (on.empty()) {
        return 0xffffffffu;
    }
    int best = 0;
    s32 nearest = 10000;
    for (const int k : on) {
        const u32 tile = Dword(kMapOff) + static_cast<u32>(SW(kPtsX + 2 * static_cast<u32>(k))) +
                         static_cast<u32>(SW(kPtsY + 2 * static_cast<u32>(k))) * 228u;
        const s32 d = static_cast<s32>(Dword(kDist + 4 * tile));
        if (d != 0 && d < nearest) {
            nearest = d;
            best = k;
        }
    }
    if (nearest >= 10000) {
        return 0xffffffffu;
    }
    Wr<u32>(kFoundX, Byte(kPtsX + 2 * static_cast<u32>(best)));
    Wr<u32>(kFoundY, Byte(kPtsY + 2 * static_cast<u32>(best)));
    return static_cast<u32>(best);
}

u32 ModelMonster(u32 self)
{
    const u32 kind = Dword(self);
    const bool flag = kind > 0x11 || kind == 1 || kind == 10 || kind == 16;
    return (kind & 0xffffff00u) | (flag ? 1u : 0u);
}

u32 ModelNear35(s32 g, s32 limit)
{
    s32 best = 0, nearest = 10000;
    for (s32 i = 1; i < 2000; ++i) {
        if (!Alive(i) || Byte(FA(i, 0xa)) != 0x35 || Word(FA(i, 0x68)) != 0) {
            continue;
        }
        const s32 d = Measure(SW(FA(g, 0x14)), SW(FA(g, 0x16)), SW(FA(i, 0x14)), SW(FA(i, 0x16)));
        if (d < nearest) {
            nearest = d;
            best = i;
        }
    }
    return nearest < limit ? static_cast<u32>(best) : 0u;
}

u32 ModelReach(s32 x, s32 y)
{
    Wr<s32>(kBest, 10000);
    s32 best = 0;
    for (s32 i = 1; i < 2000; ++i) {
        const u8 kind = Byte(FA(i, 0xa));
        if (!Alive(i) || Byte(FA(i, 0x65)) != 0 || kind < 0x28 || kind > 0x2a) {
            continue;
        }
        if (FakeFloodB(x, y, SW(FA(i, 0x14)), SW(FA(i, 0x16))) == 0) {
            continue;
        }
        const s32 d = Measure(x, y, SW(FA(i, 0x14)), SW(FA(i, 0x16)));
        if (d < static_cast<s32>(Dword(kBest))) {
            Wr<s32>(kBest, d);
            best = i;
        }
    }
    return static_cast<u32>(best);
}

u32 ModelBest5(u32 values)
{
    int index = -1;
    s32 best = 0;
    for (int k = 0; k < 5; ++k) {
        const s32 v = static_cast<s32>(Dword(values + 4 * static_cast<u32>(k)));
        const s32 hundreds = static_cast<s32>(static_cast<long long>(v) / 100); // towards 0
        if (hundreds > best) {
            best = hundreds;
            index = k;
        }
    }
    return static_cast<u32>(index);
}

// A tile is free when nobody stands on it but figures of kinds 0x18 and 6.
bool TileFree(u32 tile)
{
    for (u16 g = Word(kFigGrid + 2 * tile); g != 0; g = Word(FA(static_cast<s16>(g), 8))) {
        const u8 kind = Byte(FA(static_cast<s16>(g), 0xa));
        if (kind != 0x18 && kind != 6) {
            return false;
        }
    }
    return true;
}
u32 ModelWater(s32 g)
{
    if (SW(kFigGrid + 2 * Dword(FA(g, 0x20))) == g) {
        return 1;
    }
    const s32 x0 = SW(FA(g, 0x14)), y0 = SW(FA(g, 0x16));
    const s32 w = static_cast<s32>(Dword(kMapW)), h = static_cast<s32>(Dword(kMapH));
    for (s32 r = 1; r <= 5; ++r) {
        const s32 xmin = std::max(x0 - r, 0), ymin = std::max(y0 - r, 0);
        const s32 xmax = x0 + r < w ? x0 + r : w - 1, ymax = y0 + r < h ? y0 + r : h - 1;
        Wr<s32>(kFoundY, ymin);
        for (s32 y = ymin; y <= ymax; ++y) {
            Wr<s32>(kFoundX, xmin);
            for (s32 x = xmin; x <= xmax; ++x) {
                const u32 tile = Dword(kMapOff) + static_cast<u32>(y) * 228u + static_cast<u32>(x);
                if ((Byte(kTerrain + 4 * tile) & 4) && TileFree(tile)) {
                    return 0;
                }
                Wr<s32>(kFoundX, x + 1);
            }
            Wr<s32>(kFoundY, y + 1);
        }
    }
    return 1;
}

u32 ModelRoam(s32 tile, s32 g)
{
    const u8 kind = Byte(FA(g, 0xa));
    const bool free = kind == 0x42 || kind == 0x43 || kind == 0x45 || kind == 0x16 || kind == 0x1b;
    const bool war = kind == 0x43 || kind == 0x45;
    const u32 t = static_cast<u32>(tile);
    u32 mask = 0x40;
    if (kind == 0x43) {
        mask = (Dword(kTerrain + 4 * t) & 0x10000000u) ? 0x10000440u : 0x440u;
    }
    const s32 step[4] = {-228, 1, 228, -1}; // north, east, south, west
    u32 side[4];
    for (int s = 0; s < 4; ++s) {
        const u32 n = t + static_cast<u32>(step[s]);
        const u32 terrain = Dword(kTerrain + 4 * n);
        side[s] = terrain & mask;
        if (terrain & 8u) {
            const u16 type = Word(BA(SW(kBldGrid + 2 * n), 0x10));
            const s16 st = static_cast<s16>(type);
            if ((st >= 0x64 && st <= 0x72 && war) || (type == 0x83 && !war) ||
                ((type == 0x7b || type == 0xa4) && !free)) {
                side[s] = 0;
            }
        }
    }
    int open = 0;
    for (int s = 0; s < 4; ++s) {
        Wr<u32>(kSides + 8 * static_cast<u32>(s), side[s]);
        Wr<u32>(kSides + 8 * static_cast<u32>(s) + 4, 0);
        open += side[s] != 0;
    }
    if (open < 3) {
        return static_cast<u32>(open);
    }
    const s32 bits = static_cast<s32>(Dword(kKindBits + 40u * kind));
    s32 value[4] = {}, least = 3;
    for (int s = 0; s < 4; ++s) {
        if (side[s] != 0) {
            value[s] = FakeTile2(bits, static_cast<s32>(Dword(kSteps + 8 * static_cast<u32>(s)) + t));
            least = std::min(least, value[s]);
        }
    }
    for (int s = 0; s < 4; ++s) {
        if (side[s] != 0 && value[s] > least) {
            Wr<u32>(kSides + 8 * static_cast<u32>(s), 0);
            --open;
        }
    }
    return static_cast<u32>(open);
}

u32 UndoOff(u32 eax)
{
    Wr<u32>(kUndoOn, 0);
    Wr<u8>(kUndoDirty, 1);
    return eax;
}
u32 ModelUndo()
{
    if (Dword(kUndoOn) != 1 || Dword(kUndoReady) != 1) {
        return 1;
    }
    if (static_cast<s32>(Dword(kUndoCount)) <= 0 || Byte(kUndoStop) != 0) {
        Wr<u32>(kUndoOn, 0);
        std::memset(Mem(kKeptRecords), 0, 0x88b8 * 4);
        Wr<u8>(kUndoDirty, 1);
        std::memset(Mem(kKeptNumbers), 0, 0xfa * 4);
        return 0;
    }
    Wr<u32>(kUndoCount, Dword(kUndoCount) - 1);
    const u32 action = Dword(kUndoAction);
    for (const u32 done : {0x1du, 0x1cu, 0x82u, 0x78u, 0xc9u, 0x7eu, 0x80u, 0x76u}) {
        if (action == done) {
            return action;
        }
    }
    const s32 kept = static_cast<s32>(Dword(kUndoKept));
    if (kept <= 0) {
        return UndoOff(action);
    }
    u32 eax = action;
    if (action == 2) { // a kept building with people ends undo
        for (s32 i = 0; i < kept; ++i) {
            const u16 n = Word(kKeptNumbers + 2 * static_cast<u32>(i));
            eax = (eax & 0xffff0000u) | n;
            if (n != 0) {
                eax = static_cast<u32>(static_cast<s16>(n)) * 35u;
                if (Word(BA(static_cast<s16>(n), 0x1c)) != 0) {
                    return UndoOff(eax);
                }
            }
        }
    }
    for (s32 i = 0; i < kept; ++i) {
        const u16 n = Word(kKeptNumbers + 2 * static_cast<u32>(i));
        eax = (eax & 0xffff0000u) | n;
        if (n == 0) {
            continue;
        }
        const s32 b = static_cast<s16>(n);
        eax = static_cast<u32>(b) * 0x118u;
        const u8 state = Byte(BA(b, 0));
        const u32 kept0 = kKeptRecords + static_cast<u32>(i) * 0x118u;
        if (state == 2 || state == 4 || state == 5 || Dword(BA(b, 0xc)) != Dword(kept0 + 0xc)) {
            return UndoOff(eax);
        }
        const u16 type = Word(BA(b, 0x10));
        eax = (eax & 0xffff0000u) | type;
        if (type != Word(kept0 + 0x10)) {
            return UndoOff(eax);
        }
    }
    return eax;
}

u32 Model(Fn f, const Args &x)
{
    switch (f) {
    case kNear: return ModelNear(x.a[0], x.a[1]);
    case kAt: return ModelAt(x.a[0], x.a[1], x.a[2]);
    case kFace: return ModelFace(x.a[0]);
    case kRoute: return ModelRoute(x.a[0]);
    case kForm: return ModelForm(x.a[0]);
    case kPoints: return ModelPoints(x.a[0]);
    case kMonster: return ModelMonster(x.self);
    case kNear35: return ModelNear35(x.a[0], x.a[1]);
    case kReach: return ModelReach(x.a[0], x.a[1]);
    case kBest5: return ModelBest5(x.self);
    case kWater: return ModelWater(x.a[0]);
    case kRoam: return ModelRoam(x.a[0], x.a[1]);
    default: return ModelUndo();
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared[kFns] = {}, g_wrong = 0;

bool Declared(u32 a, const ri::Replaced &reg)
{
    for (int r = 0; r < reg.impl.writeCount; ++r) {
        const ri::Region &w = reg.impl.writes[r];
        if (a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size) {
            return true;
        }
    }
    return false;
}

// One call of ours and one of the model on the same state; want, when given, is the whole eax as a literal. The
// state is as it was afterwards.
bool Against(Fn f, const Args &x, const u32 *want = nullptr, const char *what = nullptr)
{
    const ri::Replaced &reg = *kRegs[f];
    g_calls.clear();
    u32 got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = static_cast<u32>(Ours(f, x));
        std::vector<long> &t = g_marks[f];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    const std::vector<Change> mine = Collect();
    g_calls.clear();
    const u32 model = Model(f, x);
    const std::vector<Change> theirs = Collect();
    u32 outside = 0;
    for (const Change &c : mine) {
        if (!Declared(c.address, reg)) {
            outside = c.address;
            break;
        }
    }
    const bool same = got == model && calls == g_calls && mine == theirs;
    const bool literal = !want || got == *want;
    const bool ok = same && literal && outside == 0;
    ++g_compared[f];
    if (!ok || what) {
        if (!ok && ++g_wrong > 12 && !what) {
            ++g_failed;
            return false;
        }
        u32 diff = 0;
        for (std::size_t k = 0; k < std::max(mine.size(), theirs.size()); ++k) {
            if (k >= mine.size() || k >= theirs.size() || !(mine[k] == theirs[k])) {
                diff = k < mine.size() ? mine[k].address : theirs[k].address;
                break;
            }
        }
        char line[500];
        std::snprintf(line, sizeof line,
                      "%s: %s(this 0x%x, %d, %d, %d) = 0x%08x (model 0x%08x%s); calls %zu %s; %zu bytes written, "
                      "first different 0x%x, first undeclared 0x%x",
                      what ? what : "random", reg.name, static_cast<unsigned>(x.self), x.a[0], x.a[1], x.a[2],
                      static_cast<unsigned>(got), static_cast<unsigned>(model), literal ? "" : ", not the literal",
                      calls.size(), calls == g_calls ? "as the model's" : "not the model's", mine.size(),
                      static_cast<unsigned>(diff), static_cast<unsigned>(outside));
        Check(ok, line);
    }
    return ok;
}
Args A(int a0 = 0, int a1 = 0, int a2 = 0)
{
    return Args{0, {a0, a1, a2}};
}
Args Self(u32 self)
{
    return Args{self, {0, 0, 0}};
}

void Figure(s32 i, u8 kind, s16 x, s16 y)
{
    Wr<u8>(FA(i, 0xe), 1);
    Wr<u8>(FA(i, 0xa), kind);
    Wr<s16>(FA(i, 0x14), x);
    Wr<s16>(FA(i, 0x16), y);
}
bool CallsAre(std::initializer_list<Call> want)
{
    return g_calls == std::vector<Call>(want);
}

// --- the hand-written cases: eax, the calls and the memory as the disassembly gives them

void HandCases()
{
    u32 w;
    // fig_target_near: figure 5 at (-3, 7) asks fig_target_at (-3, 7, 9); eax is its, whole.
    Clear();
    Figure(5, 0, -3, 7);
    g_fixAt = {true, 0x12345678u};
    Snap();
    w = 0x12345678u;
    Against(kNear, A(5, 9), &w, "fig_target_near: (-3, 7, 9) passed on, eax 0x12345678 kept");
    g_calls.clear();
    zr::FigureFindTargetNear(5, 9);
    Check(CallsAre({{'a', {0xfffffffdu, 7, 9, 0}}}), "fig_target_near: the one call is fig_target_at(-3, 7, 9)");
    Restore();

    // fig_target_at (12, 10, limit 100), range 5: soldier 1 at (10, 10) d 2 weight 15 (15 - 2 > 0 - 100); the
    // strong 0x3f 2 at (12, 13) d 3 weight 25 (22 > 15 - 2); the 0x40 3 at (12, 4) d 6 weight 17 (11 not above
    // 25 - 3); soldier 4 at (20, 10) d 8 beyond the range. Found 2: 0xdbb834 3, its tile (12, 13); measured last
    // figure 4's 8 and 0.
    Clear();
    g_fixStat = {true, 5};
    Wr<u32>(kCurrent, 9);
    Figure(1, 0x28, 10, 10);
    Figure(2, 0x3f, 12, 13);
    Wr<u8>(FA(2, 0x130), 1);
    Figure(3, 0x40, 12, 4);
    Figure(4, 0x2a, 20, 10);
    Snap();
    w = 2;
    Against(kAt, A(12, 10, 100), &w, "fig_target_at: the strong 0x3f is the best, eax 2");
    g_calls.clear();
    zr::FigureFindTargetAt(12, 10, 100);
    Check(Dword(kBest) == 3 && Dword(kFoundY) == 13 && Dword(kFoundX) == 12 && Dword(kMeasX) == 8 &&
              Dword(kMeasY) == 0 &&
              CallsAre({{'s', {9, 6, 0, 0}}}),
          "fig_target_at: 0xdbb834 3, tile (12, 13), measured 8 and 0; figure_stat(9, 6)");
    Restore();
    // None: eax 0, the tile not written; 0xdbb834 the limit.
    Wr<u8>(FA(1, 0x65), 1);
    Wr<u8>(FA(2, 0x6e), 8);
    Wr<u8>(FA(3, 0x38), 4);
    Snap();
    w = 0;
    Against(kAt, A(12, 10, 100), &w, "fig_target_at: none left, eax 0");
    zr::FigureFindTargetAt(12, 10, 100);
    Check(Dword(kBest) == 100 && Dword(kFoundY) == 0 && Dword(kFoundX) == 0,
          "fig_target_at: none found: 0xdbb834 100, the tile untouched");
    Restore();

    // fig_face_target: figure 4's count 19 becomes 20: cleared; figure_find_target(4, 5) gives 7 at (3, 4); the
    // shooter's direction from (1, 1) 0xabcd0005: +0x12 5, eax 0xabcd0005.
    Clear();
    g_fixFind = {true, 7};
    g_fixShooter = {true, 0xabcd0005u};
    Figure(4, 0x28, 1, 1);
    Figure(7, 0x29, 3, 4);
    Wr<u16>(FA(4, 0x36), 19);
    Snap();
    w = 0xabcd0005u;
    Against(kFace, A(4), &w, "fig_face_target: count 20, turned, eax the direction's");
    g_calls.clear();
    zr::FigureFaceTargetTick(4);
    Check(Byte(FA(4, 0x12)) == 5 && Word(FA(4, 0x36)) == 0 && CallsAre({{'f', {4, 5, 0, 0}}, {'m', {1, 1, 3, 4}}}),
          "fig_face_target: +0x12 5, +0x36 0; figure_find_target(4, 5), then (1, 1, 3, 4)");
    Restore();
    Wr<u16>(FA(4, 0x36), 5);
    Snap();
    w = 4;
    Against(kFace, A(4), &w, "fig_face_target: count 6, eax the figure");
    Wr<u16>(FA(4, 0x36), 0x7fff);
    Snap();
    Against(kFace, A(4), &w, "fig_face_target: count 0x7fff becomes -0x8000 (below 20), eax the figure");

    // fig_route_dir: route 2, place 1 of 4: the byte at 0xe7aec8 + 2 * 500 + 1.
    Clear();
    Wr<s16>(FA(3, 0x3a), 2);
    Wr<s16>(FA(3, 0x3c), 1);
    Wr<s16>(FA(3, 0x3e), 4);
    Wr<u8>(kRoutes + 1001, 0x37);
    Snap();
    w = 0x37;
    Against(kRoute, A(3), &w, "fig_route_dir: the route's byte 0x37");
    Wr<s16>(FA(3, 0x3c), 4);
    Snap();
    w = 8;
    Against(kRoute, A(3), &w, "fig_route_dir: at the route's end, 8");
    Wr<s16>(FA(3, 0x3a), -1);
    Snap();
    g_fixGeneral = {true, 0x12345608u};
    Against(kRoute, A(3), &w, "fig_route_dir: no route, direction 8 (al), 8");
    g_fixGeneral = {true, 0x12345603u};
    w = 10;
    Against(kRoute, A(3), &w, "fig_route_dir: no route, direction 3, 10");

    // form_near_bld: company 2 at (5, 6), target (8, 6). Building 1 type 0x10 at (10, 6) tile 100 distance 7:
    // 2 apart; building 2 type 0x3a; building 3 type 0x20 tile 101 distance 0. Found 1: +0x3a 10, +0x3c 6, +0x3e 1;
    // eax 0x118.
    Clear();
    Wr<s16>(AA(2, 0x2e), 5);
    Wr<s16>(AA(2, 0x30), 6);
    Wr<u32>(kTargetX, 8);
    Wr<u32>(kTargetY, 6);
    for (const int b : {1, 2, 3}) {
        Wr<u8>(BA(b, 0), 1);
    }
    Wr<u16>(BA(1, 0x10), 0x10);
    Wr<s16>(BA(1, 6), 10);
    Wr<s16>(BA(1, 8), 6);
    Wr<u32>(BA(1, 0xc), 100);
    Wr<u16>(BA(2, 0x10), 0x3a);
    Wr<u16>(BA(3, 0x10), 0x20);
    Wr<u32>(BA(3, 0xc), 101);
    g_floodTiles = {100, 101};
    g_floodFixed = {7, 0};
    g_fixFloodCall = {true, 0x77770001u};
    Snap();
    w = 0x118;
    Against(kForm, A(2), &w, "form_near_bld: building 1, eax 1 * 0x118");
    g_calls.clear();
    zr::FormationNearestBuilding(2);
    Check(Word(AA(2, 0x3a)) == 10 && Word(AA(2, 0x3c)) == 6 && Word(AA(2, 0x3e)) == 1 && Dword(kMeasX) == 2 &&
              Dword(kMeasY) == 0 && CallsAre({{'c', {5, 6, 0xfffffffeu, 0xfffffffeu}}}),
          "form_near_bld: +0x3a 10, +0x3c 6, +0x3e 1; measured 2 and 0; route_flood_call(5, 6, -2, -2)");
    Restore();
    // Only building 2 (type 0x3a): eax keeps the flood's high word, its low word the type.
    Wr<u8>(BA(1, 0), 0);
    Wr<u8>(BA(3, 0), 0);
    Snap();
    w = 0x7777003au;
    Against(kForm, A(2), &w, "form_near_bld: none, eax 0x7777 then the type 0x3a");

    // fig_nearest_of8: figure 2 at (5, 5); map offset 229; point 0 x 0 (left out), point 1 (10, 2) distance 30,
    // point 2 (0x10b, 3) distance 12, point 3 (4, 1) distance 0. Nearest 2: 0xf13944 the low byte 0x0b, 0xf13940 3.
    Clear();
    Figure(2, 0, 5, 5);
    Wr<u32>(kMapOff, 229);
    Wr<s16>(kPtsX + 2, 10);
    Wr<s16>(kPtsY + 2, 2);
    Wr<s16>(kPtsX + 4, 0x10b);
    Wr<s16>(kPtsY + 4, 3);
    Wr<s16>(kPtsX + 6, 4);
    Wr<s16>(kPtsY + 6, 1);
    g_floodTiles = {229 + 10 + 2 * 228, 229 + 0x10b + 3 * 228, 229 + 4 + 228};
    g_floodFixed = {30, 12, 0};
    Snap();
    w = 2;
    Against(kPoints, A(2), &w, "fig_nearest_of8: point 2, eax 2");
    g_calls.clear();
    zr::FigureNearestOf8Points(2);
    Check(Dword(kFoundX) == 0x0b && Dword(kFoundY) == 3 && CallsAre({{'o', {5, 5, 0, 0}}}),
          "fig_nearest_of8: 0xf13944 0x0b (the word's low byte), 0xf13940 3; flood_from_tile(5, 5)");
    Restore();
    Wr<s16>(kPtsX + 2, -10);
    Wr<s16>(kPtsX + 4, 0);
    Wr<s16>(kPtsX + 6, 0);
    Snap();
    w = 0xffffffffu;
    Against(kPoints, A(2), &w, "fig_nearest_of8: no point, eax -1");

    // monster_kind: eax keeps the kind above al.
    Clear();
    const u32 kRec = 0x1000000;
    const struct {
        u32 kind, eax;
    } kinds[] = {{0x12, 0x01}, {0x1234, 0x1201}, {10, 1}, {16, 1}, {1, 1}, {2, 0}, {0x11, 0}, {0, 0}};
    for (const auto &k : kinds) {
        Wr<u32>(kRec, k.kind);
        Snap();
        char line[80];
        std::snprintf(line, sizeof line, "monster_kind: kind 0x%x, eax 0x%x", static_cast<unsigned>(k.kind),
                      static_cast<unsigned>(k.eax));
        Against(kMonster, Self(kRec), &k.eax, line);
    }
    // every entry of the table (0x52f16c, its 18 index bytes at 0x52f178, read from the exe): 1, 10 and 16 give al 1,
    // the others 0; the kind stays in eax above al.
    for (u32 kind = 0; kind <= 0x11; ++kind) {
        Wr<u32>(kRec, kind);
        Snap();
        const u32 eax = (kind == 1 || kind == 10 || kind == 16) ? 1u : 0u;
        char line[80];
        std::snprintf(line, sizeof line, "monster_kind: the table's entry 0x%x", static_cast<unsigned>(kind));
        Against(kMonster, Self(kRec), &eax, line);
    }

    // fig_near_kind35: figure 9 at (8, 9), kind 0x35 figure 1 at (5, 5): 4 apart; limit 5 gives 1, limit 4 none.
    Clear();
    Figure(9, 0x28, 8, 9);
    Figure(1, 0x35, 5, 5);
    Snap();
    w = 1;
    Against(kNear35, A(9, 5), &w, "fig_near_kind35: 4 below the limit 5, eax 1");
    zr::FigureNearestType35(9, 5);
    Check(Dword(kMeasX) == 3 && Dword(kMeasY) == 4, "fig_near_kind35: measured 3 and 4");
    Restore();
    w = 0;
    Against(kNear35, A(9, 4), &w, "fig_near_kind35: 4 at the limit 4, eax 0");

    // fig_near_reach (10, 10): soldier 0x29 1 at (12, 10) reached: 2 apart; 0xdbb834 2, eax 1.
    Clear();
    Figure(1, 0x29, 12, 10);
    g_fixFloodB = {true, 0x100};
    Snap();
    w = 1;
    Against(kReach, A(10, 10), &w, "fig_near_reach: soldier 1, eax 1");
    g_calls.clear();
    zr::FigureNearestReachable28(10, 10);
    Check(Dword(kBest) == 2 && CallsAre({{'b', {10, 10, 12, 10}}}),
          "fig_near_reach: 0xdbb834 2; route_flood_b(10, 10, 12, 10)");
    Restore();

    // best_of5: hundreds 1, -2, 1, 0, 3 -> 4; 250 and 299 equal -> the first; none above 0 -> -1.
    Clear();
    const u32 kVals = 0x1000000;
    const struct {
        s32 v[5];
        u32 eax;
    } fives[] = {{{150, -250, 199, 99, 300}, 4}, {{250, 299, 0, 0, 0}, 0}, {{-5000, 99, -1, 0, 0}, 0xffffffffu}};
    for (const auto &c : fives) {
        for (u32 k = 0; k < 5; ++k) {
            Wr<s32>(kVals + 4 * k, c.v[k]);
        }
        Snap();
        Against(kBest5, Self(kVals), &c.eax, "best_of5: a literal case");
    }

    // fig_free_water: figure 1 alone on its tile, 1; figure 2 at (10, 10) on a 50 by 50 map, water (bit 2) free at
    // (11, 10): 0, 0xf13940 10, 0xf13944 11.
    Clear();
    Wr<u32>(kMapW, 50);
    Wr<u32>(kMapH, 50);
    Wr<u32>(kMapOff, 229);
    Figure(1, 0x10, 3, 3);
    Wr<u32>(FA(1, 0x20), 500);
    Wr<s16>(kFigGrid + 2 * 500, 1);
    Figure(2, 0x10, 10, 10);
    Wr<u32>(FA(2, 0x20), 229 + 10 + 10 * 228);
    Wr<u8>(kTerrain + 4 * (229 + 11 + 10 * 228), 4);
    Snap();
    w = 1;
    Against(kWater, A(1), &w, "fig_free_water: alone on its tile, eax 1");
    w = 0;
    Against(kWater, A(2), &w, "fig_free_water: free water at (11, 10), eax 0");
    zr::FigureFindFreeWaterTile(2);
    Check(Dword(kFoundY) == 10 && Dword(kFoundX) == 11, "fig_free_water: 0xf13940 10, 0xf13944 11 where it stopped");
    Restore();

    // roam_adj_roads: figure 3 of kind 0x10 at tile 5000: north 0x40, east 0x48 with a building of type 0x83
    // (closed), south 0x40, west 0: two sides, eax 2.
    Clear();
    Wr<u8>(FA(3, 0xa), 0x10);
    Wr<u32>(kTerrain + 4 * (5000 - 228), 0x40);
    Wr<u32>(kTerrain + 4 * 5001, 0x48);
    Wr<s16>(kBldGrid + 2 * 5001, 6);
    Wr<u16>(BA(6, 0x10), 0x83);
    Wr<u32>(kTerrain + 4 * (5000 + 228), 0x41);
    Wr<u32>(kSides + 4, 0x55);
    Snap();
    w = 2;
    Against(kRoam, A(5000, 3), &w, "roam_adj_roads: north and south, eax 2");
    zr::RoamAdjacentRoads(5000, 3);
    Check(Dword(kSides) == 0x40 && Dword(kSides + 4) == 0 && Dword(kSides + 8) == 0 && Dword(kSides + 16) == 0x40 &&
              Dword(kSides + 24) == 0,
          "roam_adj_roads: 0xda2470 0x40, 0 (a corner cleared), 0, 0x40, 0");
    Restore();

    // undo_time: on, ready, countdown 5, action 0x1d: countdown 4, eax 0x1d.
    Clear();
    Wr<u32>(kUndoOn, 1);
    Wr<u32>(kUndoReady, 1);
    Wr<u32>(kUndoCount, 5);
    Wr<u32>(kUndoAction, 0x1d);
    Wr<u16>(kKeptNumbers, 3);
    Wr<u8>(kKeptRecords + 7, 9);
    Snap();
    w = 0x1d;
    Against(kUndo, A(), &w, "undo_time: action 0x1d, eax 0x1d");
    zr::UndoReduceTimeAvailable();
    Check(Dword(kUndoCount) == 4 && Dword(kUndoOn) == 1, "undo_time: countdown 4, still on");
    Restore();
    // Countdown 0: off, both blocks cleared, the button drawn; eax 0.
    Wr<u32>(kUndoCount, 0);
    Snap();
    w = 0;
    Against(kUndo, A(), &w, "undo_time: countdown 0, eax 0");
    zr::UndoReduceTimeAvailable();
    Check(Dword(kUndoOn) == 0 && Byte(kUndoDirty) == 1 && Word(kKeptNumbers) == 0 && Byte(kKeptRecords + 7) == 0 &&
              Dword(kUndoCount) == 0,
          "undo_time: off, the button drawn again, the two blocks cleared");
    Restore();
    // Action 5, one kept building 3 that moved (tile 7 against 8): off, eax 3 * 0x118.
    Wr<u32>(kUndoCount, 5);
    Wr<u32>(kUndoAction, 5);
    Wr<u32>(kUndoKept, 1);
    Wr<u8>(BA(3, 0), 1);
    Wr<u32>(BA(3, 0xc), 7);
    Wr<u32>(kKeptRecords + 0xc, 8);
    Snap();
    w = 3 * 0x118;
    Against(kUndo, A(), &w, "undo_time: a kept building on another tile, eax 3 * 0x118");
    // The same, action 2 and people in it: eax 3 * 35.
    Wr<u32>(kUndoAction, 2);
    Wr<u16>(BA(3, 0x1c), 4);
    Snap();
    w = 3 * 35;
    Against(kUndo, A(), &w, "undo_time: action 2, people in a kept building, eax 3 * 35");
    // Not on: eax 1.
    Wr<u32>(kUndoOn, 0);
    Snap();
    w = 1;
    Against(kUndo, A(), &w, "undo_time: not on, eax 1");
}

// --- the random states

s16 Near(int c, int r)
{
    return static_cast<s16>(c + Rnd(-r, r));
}
// Figures 1 .. n near (cx, cy), of the given kinds.
void RandomFigures(int n, int cx, int cy, int r, std::initializer_list<int> kinds)
{
    for (int i = 1; i <= n; ++i) {
        Wr<u8>(FA(i, 0xe), static_cast<u8>(Pick({1, 1, 1, 1, 0, 2})));
        Wr<u8>(FA(i, 0xa), static_cast<u8>(Pick(kinds)));
        Wr<u8>(FA(i, 0x38), static_cast<u8>(OneIn(6) ? 4 : Rnd(0, 10)));
        Wr<u8>(FA(i, 0x65), static_cast<u8>(OneIn(6) ? Rnd(1, 255) : 0));
        Wr<u8>(FA(i, 0x6e), static_cast<u8>(OneIn(4) ? 8 : Rnd(0, 10)));
        Wr<u8>(FA(i, 0x130), static_cast<u8>(OneIn(2) ? Rnd(1, 255) : 0));
        Wr<u16>(FA(i, 0x68), static_cast<u16>(OneIn(5) ? Rnd(1, 0xffff) : 0));
        Wr<s16>(FA(i, 0x14), Near(cx, r));
        Wr<s16>(FA(i, 0x16), Near(cy, r));
        Wr<s16>(FA(i, 0x60), static_cast<s16>(Rnd(0, 99)));
    }
    for (int c = 0; c < 100; ++c) {
        Wr<u8>(AA(c, 0x69), static_cast<u8>(Rnd(0, 1)));
        Wr<u8>(AA(c, 0x6a), static_cast<u8>(Rnd(0, 20)));
    }
}

void RandomSearches()
{
    for (int epoch = 0; epoch < 40; ++epoch) {
        Clear();
        g_salt = static_cast<u32>(g_rng());
        const int cx = Pick({30, 30, 0, -2000}), cy = Pick({40, 40, 0, 30000});
        const int n = epoch % 10 == 0 ? 0 : Rnd(1, 60);
        RandomFigures(n, cx, cy, Pick({3, 12, 30}),
                      {0x28, 0x29, 0x2a, 0x3f, 0x40, 0x35, 0x35, 0x27, 0x2b, 0x3e, 0x41, 0x10, 0x28, 0x3f});
        Wr<u32>(kCurrent, static_cast<u32>(Rnd(0, 60)));
        Snap();
        for (int k = 0; k < 6; ++k) {
            const int g = Rnd(0, 60);
            const int x = Pick({cx + Rnd(-3, 3), SW(FA(g, 0x14)), 0x7fffffff, cx});
            const int y = Pick({cy + Rnd(-3, 3), SW(FA(g, 0x16)), cy});
            Against(kNear, A(g, Rnd(-5, 100)));
            Against(kAt, A(x, y, Pick({100, 10000, Rnd(-50, 50), 0x7fffffff, -0x7fffffff})));
            Against(kNear35, A(g, Pick({Rnd(0, 30), 10000, 10001, 20000, -1})));
            Against(kReach, A(x, y));
        }
    }
}

void RandomFaceAndRoutes()
{
    for (int epoch = 0; epoch < 20; ++epoch) {
        Clear();
        g_salt = static_cast<u32>(g_rng());
        for (int i = 0; i <= 120; ++i) {
            Wr<s16>(FA(i, 0x14), static_cast<s16>(Rnd(-300, 300)));
            Wr<s16>(FA(i, 0x16), static_cast<s16>(Rnd(-300, 300)));
            Wr<s16>(FA(i, 0x24), static_cast<s16>(Rnd(-300, 300)));
            Wr<s16>(FA(i, 0x26), static_cast<s16>(Rnd(-300, 300)));
            Wr<u16>(FA(i, 0x36), static_cast<u16>(Pick({18, 19, 20, 0x7fff, 0xffff, Rnd(0, 0xffff)})));
            Wr<u8>(FA(i, 0x12), static_cast<u8>(Rnd(0, 255)));
            Wr<s16>(FA(i, 0x3a), static_cast<s16>(Pick({0, -1, -0x8000, Rnd(1, 999), 1000})));
            Wr<s16>(FA(i, 0x3c), static_cast<s16>(Rnd(-400, 499)));
            Wr<s16>(FA(i, 0x3e), static_cast<s16>(Rnd(-400, 499)));
        }
        for (u32 k = 0; k < 1001 * 500; k += 4) {
            Wr<u32>(kRoutes - 500 + k, g_rng());
        }
        Snap();
        for (int k = 0; k < 120; ++k) {
            const int g = Rnd(0, 120);
            Against(kFace, A(g));
            Against(kRoute, A(g));
        }
    }
}

void RandomFormations()
{
    for (int epoch = 0; epoch < 30; ++epoch) {
        Clear();
        g_salt = static_cast<u32>(g_rng());
        const int nb = epoch % 8 == 0 ? Rnd(0, 3) : Rnd(1, 80);
        for (int b = 1; b <= nb; ++b) {
            Wr<u8>(BA(b, 0), static_cast<u8>(Pick({1, 1, 1, 0, 2})));
            Wr<u16>(BA(b, 0x10),
                    static_cast<u16>(Pick({0x3a, 0x3e, 0x3d, 0x85, 0x10, 0x20, 0x8a, 0x3b, Rnd(0, 0xffff)})));
            Wr<s16>(BA(b, 6), Near(40, 15));
            Wr<s16>(BA(b, 8), Near(50, 15));
            const u32 tile = static_cast<u32>(Rnd(0, static_cast<int>(kTiles) - 1));
            Wr<u32>(BA(b, 0xc), tile);
            g_floodTiles.push_back(tile);
        }
        for (int c = 0; c < 100; ++c) {
            Wr<s16>(AA(c, 0x2e), Near(40, 50));
            Wr<s16>(AA(c, 0x30), Near(50, 50));
        }
        Wr<s32>(kTargetX, Pick({40, Rnd(25, 55), -0x7fffffff}));
        Wr<s32>(kTargetY, Pick({50, Rnd(35, 65)}));
        Snap();
        for (int k = 0; k < 8; ++k) {
            Against(kForm, A(Rnd(0, 99)));
        }
    }
}

void RandomPoints()
{
    for (int epoch = 0; epoch < 60; ++epoch) {
        Clear();
        g_salt = static_cast<u32>(g_rng());
        Wr<u32>(kMapOff, static_cast<u32>(Pick({229, 0, 3000})));
        const int mode = epoch % 6;
        for (u32 k = 0; k < 8; ++k) {
            const s16 x = mode == 0 ? static_cast<s16>(Pick({0, -1, -0x8000})) :
                                      static_cast<s16>(Pick({0, -3, Rnd(1, 227), Rnd(1, 227), 0x105}));
            const s16 y = static_cast<s16>(Rnd(-1, 100));
            Wr<s16>(kPtsX + 2 * k, x);
            Wr<s16>(kPtsY + 2 * k, y);
            const u32 tile = Dword(kMapOff) + static_cast<u32>(x) + static_cast<u32>(y) * 228u;
            if (x > 0) {
                g_floodTiles.push_back(tile);
            }
            if (mode == 1 && x > 0) { // none reachable: 0 or at least 10000
                g_floodFixed.push_back(Pick({0, 10000, 10001}));
            }
        }
        for (int i = 0; i <= 20; ++i) {
            Wr<s16>(FA(i, 0x14), static_cast<s16>(Rnd(0, 200)));
            Wr<s16>(FA(i, 0x16), static_cast<s16>(Rnd(0, 200)));
        }
        Snap();
        for (int k = 0; k < 4; ++k) {
            Against(kPoints, A(Rnd(0, 20)));
        }
    }
}

void RandomSmall()
{
    Clear();
    const u32 kRec = 0x1000000;
    for (int k = 0; k < 400; ++k) {
        Wr<u32>(kRec, k < 40 ? static_cast<u32>(k) : static_cast<u32>(Pick({Rnd(0, 0x20), static_cast<int>(g_rng())})));
        Snap();
        Against(kMonster, Self(kRec));
    }
    for (int k = 0; k < 400; ++k) {
        for (u32 j = 0; j < 5; ++j) {
            Wr<s32>(kRec + 4 * j, Pick({Rnd(-300, 600), static_cast<int>(g_rng()), 99, 100, -100, -199, 0x7fffffff,
                                        -0x7fffffff - 1}));
        }
        Snap();
        Against(kBest5, Self(kRec));
    }
}

void RandomWater()
{
    for (int epoch = 0; epoch < 60; ++epoch) {
        Clear();
        g_salt = static_cast<u32>(g_rng());
        const int w = Pick({50, 228, 8}), h = Pick({50, 200, 8});
        Wr<s32>(kMapW, w);
        Wr<s32>(kMapH, h);
        Wr<u32>(kMapOff, 229);
        const int water = Pick({2, 10, 40, 300});
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < 228; ++x) {
                const u32 t = 229 + static_cast<u32>(y) * 228u + static_cast<u32>(x);
                const u32 low = static_cast<u32>(Rnd(0, 3));
                Wr<u32>(kTerrain + 4 * t, Rnd(0, water) == 0 ? 4u | low << 8 : low);
                if (OneIn(3)) {
                    Wr<s16>(kFigGrid + 2 * t, static_cast<s16>(Pick({Rnd(1, 40), Rnd(1, 40), -1})));
                }
            }
        }
        for (int i = -1; i <= 40; ++i) { // chains go to higher numbers only
            Wr<u8>(FA(i, 0xa), static_cast<u8>(Pick({0x18, 0x18, 6, 6, 0x10, 7})));
            Wr<s16>(FA(i, 8), static_cast<s16>(i < 40 && OneIn(2) ? Rnd(std::max(i + 1, 1), 40) : 0));
            Wr<s16>(FA(i, 0x14), static_cast<s16>(Pick({Rnd(0, w - 1), Rnd(-7, 3), w - 1 - Rnd(0, 3), w + Rnd(0, 3)})));
            Wr<s16>(FA(i, 0x16), static_cast<s16>(Pick({Rnd(0, h - 1), Rnd(-7, 3), h - 1 - Rnd(0, 3), h + Rnd(0, 3)})));
            const s32 x = SW(FA(i, 0x14)), y = SW(FA(i, 0x16));
            const u32 tile = 229 + static_cast<u32>(std::max(0, std::min(y, h - 1))) * 228u +
                             static_cast<u32>(std::max(0, std::min(x, 227)));
            Wr<u32>(FA(i, 0x20), tile);
            if (OneIn(5)) {
                Wr<s16>(kFigGrid + 2 * tile, static_cast<s16>(i));
            }
        }
        Snap();
        for (int k = 0; k < 20; ++k) {
            Against(kWater, A(Rnd(1, 40)));
        }
    }
}

void RandomRoam()
{
    for (int epoch = 0; epoch < 40; ++epoch) {
        Clear();
        g_salt = static_cast<u32>(g_rng());
        for (u32 k = 0; k < 4; ++k) {
            Wr<s32>(kSteps + 8 * k, Pick({-228, 1, 228, -1, Rnd(-500, 500)}));
        }
        for (u32 kind = 0; kind < 256; ++kind) {
            Wr<u32>(kKindBits + 40 * kind, g_rng());
        }
        for (int b = -1; b < 40; ++b) {
            Wr<u16>(BA(b, 0x10), static_cast<u16>(Pick({0x10, 0x63, 0x64, 0x6a, 0x72, 0x73, 0x83, 0x83, 0x7b, 0xa4,
                                                         0xa4,
                                                         0x8064, 0xff83, 0x183})));
        }
        for (int i = 0; i < 40; ++i) {
            Wr<u8>(FA(i, 0xa), static_cast<u8>(Pick({0x42, 0x43, 0x43, 0x45, 0x45, 0x16, 0x1b, 0x10, 0x44, 0x15})));
        }
        for (u32 t = 1000; t < 3000; ++t) {
            u32 terrain = 0;
            if (!OneIn(5)) {
                terrain |= 0x40;
            }
            if (OneIn(3)) {
                terrain |= 0x400;
            }
            if (OneIn(2)) {
                terrain |= 8;
            }
            if (OneIn(3)) {
                terrain |= 0x10000000;
            }
            Wr<u32>(kTerrain + 4 * t, terrain | (OneIn(4) ? g_rng() & 0x0fff0bb7u : 0u));
            Wr<s16>(kBldGrid + 2 * t, static_cast<s16>(Rnd(-1, 39)));
        }
        for (u32 k = 0; k < 8; ++k) {
            Wr<u32>(kSides + 4 * k, g_rng());
        }
        Snap();
        for (int k = 0; k < 60; ++k) {
            Against(kRoam, A(Rnd(1300, 2700), Rnd(0, 39)));
        }
    }
}

void RandomUndo()
{
    Clear();
    for (int epoch = 0; epoch < 3000; ++epoch) { // each state written over the last
        Wr<u32>(kUndoOn, static_cast<u32>(Pick({1, 1, 1, 1, 0, 2})));
        Wr<u32>(kUndoReady, static_cast<u32>(Pick({1, 1, 1, 1, 0, 3})));
        Wr<s32>(kUndoCount, Pick({Rnd(1, 100), Rnd(1, 100), 0, -5, 1}));
        Wr<u8>(kUndoStop, static_cast<u8>(OneIn(8) ? Rnd(1, 255) : 0));
        Wr<u32>(kUndoAction, static_cast<u32>(Pick({0x1d, 0x1c, 0x82, 0x78, 0xc9, 0x7e, 0x80, 0x76, 2, 2, 2, 5, 5, 1,
                                                    0x81, 0})));
        const int kept = Pick({0, -1, Rnd(1, 4), Rnd(1, 12), 500, 520});
        Wr<s32>(kUndoKept, kept);
        const bool change = OneIn(2);
        for (int i = 0; i < std::max(kept, 12); ++i) {
            const s16 b = static_cast<s16>(OneIn(4) ? 0 : OneIn(30) ? -1 : i + 1); // each kept once
            Wr<s16>(kKeptNumbers + 2 * static_cast<u32>(i), b);
            const u32 rec = kKeptRecords + static_cast<u32>(i) * 0x118u;
            if (b == 0) {
                continue;
            }
            Wr<u8>(BA(b, 0), static_cast<u8>(change && OneIn(6) ? Pick({2, 4, 5}) : Pick({1, 3, 0})));
            const u32 tile = static_cast<u32>(Rnd(0, 0x10000)), type = static_cast<u32>(Rnd(0, 0x200));
            Wr<u32>(BA(b, 0xc), tile);
            Wr<u16>(BA(b, 0x10), static_cast<u16>(type));
            Wr<u16>(BA(b, 0x1c), static_cast<u16>(change && OneIn(10) ? Rnd(1, 9) : 0));
            Wr<u32>(rec + 0xc, change && OneIn(10) ? tile + 1 : tile);
            Wr<u16>(rec + 0x10, static_cast<u16>(change && OneIn(10) ? type + 0x100 : type));
        }
        Snap();
        Against(kUndo, A());
    }
}

// Every entry of fig_target_at's kind table (0x4e1650 by kind less 0x28, 25 bytes) and around it: one candidate of the
// kind, 2 from the search tile. Soldiers 0x28 .. 0x2a, 0x3f and 0x40 are found; every other kind is passed by.
void KindSweep()
{
    for (int kind = 0x26; kind <= 0x42; ++kind) {
        Clear();
        g_fixStat = {true, 10};
        Figure(1, static_cast<u8>(kind), 12, 10);
        Snap();
        const bool taken = (kind >= 0x28 && kind <= 0x2a) || kind == 0x3f || kind == 0x40;
        const u32 w = taken ? 1u : 0u;
        char line[80];
        std::snprintf(line, sizeof line, "fig_target_at: kind 0x%x %s", static_cast<unsigned>(kind),
                      taken ? "found" : "passed by");
        Against(kAt, A(10, 10, 100), &w, line);
    }
}

// The ends of the loops: record 0 is never looked at, the last one is (the figures' loops end at 0xe7af00 and
// 0xe7aed2, figure 1999; the buildings' at 0xa3fd68, building 3999).
void TableEnds()
{
    u32 w;
    for (const s32 i : {0, 1999}) {
        const bool last = i == 1999;
        char line[120];
        // fig_target_at: a soldier on the search tile.
        Clear();
        g_fixStat = {true, 10};
        Figure(i, 0x28, 10, 10);
        Snap();
        w = static_cast<u32>(last ? i : 0);
        std::snprintf(line, sizeof line, "fig_target_at: figure %d alone, eax %u", static_cast<int>(i),
                      static_cast<unsigned>(w));
        Against(kAt, A(10, 10, 100), &w, line);
        // fig_near_kind35: searcher 5, kind 0x35 1 apart.
        Clear();
        Figure(5, 0x10, 10, 10);
        Figure(i, 0x35, 11, 10);
        Snap();
        std::snprintf(line, sizeof line, "fig_near_kind35: figure %d alone, eax %u", static_cast<int>(i),
                      static_cast<unsigned>(w));
        Against(kNear35, A(5, 100), &w, line);
        // fig_near_reach: a soldier reached, 1 apart.
        Clear();
        g_fixFloodB = {true, 1};
        Figure(i, 0x2a, 11, 10);
        Snap();
        std::snprintf(line, sizeof line, "fig_near_reach: figure %d alone, eax %u", static_cast<int>(i),
                      static_cast<unsigned>(w));
        Against(kReach, A(10, 10), &w, line);
    }
    for (const s32 b : {0, 3999}) {
        // form_near_bld: one building at distance 5 by the flood; found it is b * 0x118, else eax stays the flood's.
        Clear();
        Wr<u8>(BA(b, 0), 1);
        Wr<u16>(BA(b, 0x10), 0x10);
        Wr<u32>(BA(b, 0xc), 100);
        Wr<s16>(BA(b, 6), 9);
        Wr<s16>(BA(b, 8), 7);
        g_floodTiles = {100};
        g_floodFixed = {5};
        g_fixFloodCall = {true, 0x77770001u};
        Snap();
        w = b == 3999 ? 3999u * 0x118u : 0x77770001u;
        char line[120];
        std::snprintf(line, sizeof line, "form_near_bld: building %d alone, eax 0x%x", static_cast<int>(b),
                      static_cast<unsigned>(w));
        Against(kForm, A(1), &w, line);
    }
}

} // namespace

int main()
{
    g_memory = static_cast<u8 *>(
        VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    g_base.resize(kSize);
    core::site::g_imageShift = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(g_memory)) - kLow;

    // The registrations, as the disassembly gives them.
    struct R {
        const char *name;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args;
        ri::Kind kind;
        int marks;
    };
    constexpr ri::Kind kS = ri::Kind::kStateful, kP = ri::Kind::kPure;
    constexpr ri::Conv kC = ri::Conv::kCdecl, kT = ri::Conv::kThiscall, kSt = ri::Conv::kStdcall;
    const R regs[kFns] = {
        {"fig_target_near", 0x4e1410, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 2, kS, 0},
        {"fig_target_at", 0x4e1440, {0x83, 0xec, 0x0c, 0x8b, 0x0d, 0xec, 0x57, 0xef}, kC, 3, kS, 52},
        {"fig_face_target", 0x4d2690, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x34, 0x40}, kC, 1, kS, 2},
        {"fig_route_dir", 0x4d8a80, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 1, kP, 6},
        {"form_near_bld", 0x5026b0, {0x51, 0x8b, 0x44, 0x24, 0x08, 0x53, 0x55, 0x56}, kC, 1, kS, 28},
        {"fig_nearest_of8", 0x4a40e0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x33, 0xf6, 0x8d}, kC, 1, kS, 16},
        {"monster_kind", 0x52f150, {0x8b, 0x01, 0x83, 0xf8, 0x11, 0x77, 0x12, 0x33}, kT, 0, kP, 4},
        {"fig_near_kind35", 0x56b740, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24}, kSt, 2, kS, 26},
        {"fig_near_reach", 0x4fc790, {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x14, 0x56}, kC, 2, kS, 28},
        {"best_of5", 0x4ce290, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}, kC, 1, kP, 4},
        {"fig_free_water", 0x4a41c0, {0x8b, 0x4c, 0x24, 0x04, 0x83, 0xec, 0x14, 0x8d}, kC, 1, kS, 30},
        {"roam_adj_roads", 0x4a31e0, {0x83, 0xec, 0x28, 0x8b, 0x44, 0x24, 0x30, 0x33}, kC, 2, kS, 126},
        {"undo_time", 0x4a7a50, {0x8b, 0x0d, 0x74, 0x23, 0xda, 0x00, 0x53, 0xb8}, kC, 0, kS, 48},
    };
    for (int f = 0; f < kFns; ++f) {
        const R &x = regs[f];
        const ri::Replaced &r = *kRegs[f];
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address),
                      x.conv == kT ? "__thiscall" : x.conv == kSt ? "__stdcall" : "__cdecl", x.args,
                      x.kind == kP ? "pure" : "stateful", x.marks);
        Check(std::strcmp(r.name, x.name) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == 0xffffffffu && r.branches.count == x.marks,
              line);
    }
    // The declared writes.
    const auto F = [](u32 field, u32 size) { return ri::Region(kFig + field, size, kFigSize, 2000); };
    const ri::Region army6a(kArmy + 0x6a, 1, kArmySize, 100);
    const std::vector<ri::Region> flood = {{kDist - 228 * 4, (kTiles + 2 * 228) * 4}, {0x10ac0a0, kTiles * 4},
                                           {0x102d1c4, 4}, {0x102d1f4, 12}, {0x10df2c0, 4}};
    const auto plus = [&flood](std::initializer_list<ri::Region> more) {
        std::vector<ri::Region> v = flood;
        v.insert(v.end(), more);
        return v;
    };
    const std::vector<ri::Region> want[kFns] = {
        {{kBest, 4}, {kFoundY, 8}, {kMeasY, 8}, army6a},
        {{kBest, 4}, {kFoundY, 8}, {kMeasY, 8}, army6a},
        {{kBest, 4}, {kFoundY, 8}, {kMeasY, 8}, F(0x11, 2), {kFig + 0x14, 4}, F(0x36, 2), F(0x4a, 15)},
        {},
        plus({{kMeasY, 8}, ri::Region(kArmy + 0x3a, 6, kArmySize, 100)}),
        plus({{0x102d200, kTiles}, {kFoundY, 8}}),
        {},
        {{kMeasY, 8}},
        plus({{kBest, 4}, {kMeasY, 8}}),
        {},
        {{kFoundY, 8}},
        {{kSides, 32}},
        {{kUndoCount, 4}, {kUndoOn, 4}, {kUndoDirty, 1}, {kKeptNumbers, 0xfa * 4}, {kKeptRecords, 0x88b8 * 4}},
    };
    bool regions = true;
    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced &r = *kRegs[f];
        bool ok = r.impl.writeCount == static_cast<int>(want[f].size());
        for (std::size_t k = 0; ok && k < want[f].size(); ++k) {
            const ri::Region &a = r.impl.writes[k];
            ok = a.address == want[f][k].address && a.size == want[f][k].size && a.stride == want[f][k].stride &&
                 a.count == want[f][k].count;
        }
        if (!ok) {
            std::printf("     (the declared writes of %s differ)\n", r.name);
        }
        regions = regions && ok;
    }
    Check(regions, "registrations: the declared writes (the search's 0xdbb834, tile and distances, the companies' "
                   "+0x6a; the facing's figure fields; the floods' tables; 0xda2470; the undo blocks; three pure)");
    // The callees: kind and address.
    const auto calls = [](const ri::Replaced &r, std::initializer_list<std::pair<bool, DWORD>> list) {
        if (r.calls.count != static_cast<int>(list.size())) {
            return false;
        }
        int k = 0;
        for (const auto &w : list) {
            const ri::Callee &c = r.calls.list[k++];
            const bool twice = c.kind == ri::CalleeKind::kTwice;
            if (twice != w.first || (twice ? c.site->address : c.replaced->address) != w.second) {
                return false;
            }
        }
        return true;
    };
    bool callees = calls(zr::kFigureFindTargetNear, {{false, kAtTargetAt}}) &&
                   calls(zr::kFigureFindTargetAt, {{true, kAtStat}}) &&
                   calls(zr::kFigureFaceTargetTick, {{true, kAtFind}, {false, kAtShooter}}) &&
                   calls(zr::kFigureNextRouteDirection, {{false, kAtGeneral}}) &&
                   calls(zr::kFormationNearestBuilding, {{false, kAtFloodCall}}) &&
                   calls(zr::kFigureNearestOf8Points, {{true, kAtFloodFrom}}) && calls(zr::kMonsterKindFlag, {}) &&
                   calls(zr::kFigureNearestType35, {}) && calls(zr::kFigureNearestReachable28, {{false, kAtFloodB}}) &&
                   calls(zr::kBestOf5Hundreds, {}) && calls(zr::kFigureFindFreeWaterTile, {}) &&
                   calls(zr::kRoamAdjacentRoads, {{false, kAtTile2}}) && calls(zr::kUndoReduceTimeAvailable, {});
    const BYTE findBytes[8] = {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1};
    const BYTE floodBytes[8] = {0x53, 0x55, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00};
    callees = callees && std::memcmp(zr::kFigureFindTargetSite.expect, findBytes, 8) == 0 &&
              std::memcmp(zr::kFloodFromTileSite.expect, floodBytes, 8) == 0 &&
              std::strcmp(zr::kFigureFindTargetSite.name, "figure_find_target") == 0 &&
              std::strcmp(zr::kFloodFromTileSite.name, "flood_from_tile") == 0 &&
              zr::kCalcMissileShooterDirection.convention.args == 4 && zr::kCalcGeneralDirection.convention.args == 4 &&
              zr::kRouteFloodCall.convention.args == 4 && zr::kRouteFloodReachesB.convention.args == 4 &&
              zr::kTileTwoBitField.convention.args == 2;
    Check(callees, "registrations: the callees (figure_stat 0x4e1b20, figure_find_target 0x4e1670 and flood_from_tile "
                   "0x58d500 run twice; fig_target_at, the two directions, the two floods and tile_2bit ours; five "
                   "call nothing) and the sites' first bytes");

    HandCases();
    RandomSearches();
    RandomFaceAndRoutes();
    RandomFormations();
    RandomPoints();
    RandomSmall();
    RandomWater();
    RandomRoam();
    RandomUndo();
    KindSweep();
    TableEnds();

    long total = 0;
    for (int f = 0; f < kFns; ++f) {
        total += g_compared[f];
    }
    char line[200];
    std::snprintf(line, sizeof line, "calls against the model: %ld, %ld wrong", total, g_wrong);
    Check(g_wrong == 0 && total > 0, line);
    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced &r = *kRegs[f];
        std::string unreached;
        for (int k = 0; k < r.branches.count; ++k) {
            if (g_marks[f].size() <= static_cast<std::size_t>(k) || g_marks[f][static_cast<std::size_t>(k)] == 0) {
                unreached += " " + std::to_string(k);
            }
        }
        char text[600];
        std::snprintf(text, sizeof text, "%s: %ld calls; every one of the %d branch marks reached (unreached:%s)",
                      r.name, g_compared[f], r.branches.count, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty() && g_compared[f] > 0, text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
