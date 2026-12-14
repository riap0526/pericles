// Offline test of games/zeus/reimpl/figure_targets: fourteen helpers many kinds of figure share when they look for
// something to attack (the tower sentry's choice, the missile target by priority, the soldier's nearest enemy,
// whether a missile can fly between two tiles and the three steps of the cross-country movement, three tests of a
// figure, a figure of kind 0x3b near a figure, the next figure of a kind a figure owns, which gods, heroes and
// monsters may fight) against what the disassembly
// of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with fake
// callees (no game, no DLL). The test places its data at addresses it writes as literals (not the implementation's
// constants), the exe's ring starts included (as read from the exe).
//
// The callees are fakes at their addresses that record the call and its arguments: figure_stat 0x4e1b20 and
// cross_country_init 0x4d9980 (still the original's) as the disassembly reads them, and the replaced ones a function
// here calls through its registration (missile_target_by_priority 0x501940, can_launch_missile 0x4d9b80 and the three
// steps) as the model below. Hand-written cases with the whole eax and the memory as literals; random states against
// a model written a second way (by what each function means, not instruction by instruction) that calls the same
// fakes: the result, the calls and the memory must be the same, and every byte that changed must be one the
// registration declares. Every branch mark reached, and every entry of the kind table tried. This checks our code
// against our reading of the original; that it is the same as the original is shown by the comparison with the exe's
// own code and in the game.
#include "games/zeus/reimpl/figure_targets.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"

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
constexpr DWORD kLitFigures = 0xdbd788, kLitFigureSize = 0x184, kLitFigureCount = 2000;
constexpr DWORD kLitFormations = 0xdb7b40, kLitFormationSize = 0x9c;
constexpr DWORD kLitTerrain = 0xcce128, kLitBitfields = 0xd00d68, kLitFigureGrid = 0xd0d878, kLitMapStart = 0xda2f80;
constexpr DWORD kLitEnemies = 0xef57d4, kLitBest = 0xdbb834, kLitGods = 0xef5dd8;
constexpr DWORD kLitTileY = 0xf13940, kLitTileX = 0xf13944, kLitDy = 0xf13958, kLitDx = 0xf1395c;
constexpr DWORD kLitRingStarts = 0x5f07f4, kLitRingOffsets = 0x78ad6c;
constexpr DWORD kLitStat = 0x4e1b20, kLitInit = 0x4d9980, kLitDelta = 0x4d98e0, kLitAdvY = 0x4d9b00,
                kLitAdvX = 0x4d9b40, kLitLaunch = 0x4d9b80, kLitPriority = 0x501940;
constexpr DWORD kLitSanctuary = 0x4e8bf0, kLitWorks = 0x4e9440, kLitGodsFight = 0x4ee5b0, kLitHero = 0x4fcd60;

// The exe's ring starts at 0x5f07f4 (read from Zeus.exe 2.1.4.0), 16 words.
constexpr s16 kRingStarts[16] = {0, 8, 24, 48, 80, 120, 168, 224, 288, 360, 440, 528, 0, 12, 32, 60};

// The part of the arrays the random states use (a small corner, so that saving the state is quick): the figures past
// kFigures stay 0 (not alive: every search passes them by).
constexpr int kFigures = 300, kCompanies = 104, kTileRows = 44, kTiles = 228 * kTileRows;

// The copy of the game's range: from the image's base to past the distances' dwords.
constexpr DWORD kLow = 0x400000, kHigh = 0xf14000, kSize = kHigh - kLow;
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
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD CA(int company, DWORD field)
{
    return kLitFormations + static_cast<u32>(company) * kLitFormationSize + field;
}

std::mt19937 g_rng(20261211u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

// --- the callees

struct Call {
    char which;
    int a[6];
    bool operator==(const Call &o) const
    {
        return which == o.which && std::memcmp(a, o.a, sizeof a) == 0;
    }
};
std::vector<Call> g_calls;
void Record(char which, std::initializer_list<int> args)
{
    Call c{which, {}};
    int k = 0;
    for (int v : args) {
        c.a[k++] = v;
    }
    g_calls.push_back(c);
}

u32 g_salt = 0;
u32 Mix(u32 a, u32 b)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}

// figure_stat: the company's byte as the original's start writes it (a company with +0x69 0 and +0x6a 11 or more
// gets 10), then for item 6 3 .. 20 and for item 0 7 .. 10 by the figure.
int __cdecl FakeStat(int figure, int item)
{
    Record('s', {figure, item});
    const int company = Rd<s16>(FA(figure, 0x60));
    if (company != 0 && Rd<u8>(CA(company, 0x69)) == 0 && Rd<u8>(CA(company, 0x6a)) >= 11) {
        Wr<u8>(CA(company, 0x6a), 10);
    }
    const u32 h = Mix(static_cast<u32>(figure), static_cast<u32>(item));
    return item == 6 ? 3 + static_cast<int>(h % 18u) : 7 + static_cast<int>(h % 4u);
}

// cross_country_init: the line's end, the distances left, the error term, a direction and the major direction.
int __cdecl FakeInit(int figure, int x1, int y1, int x2, int y2, int flag)
{
    Record('i', {figure, x1, y1, x2, y2, flag});
    const int dx = x1 > x2 ? x1 - x2 : x2 - x1, dy = y1 > y2 ? y1 - y2 : y2 - y1;
    Wr<u16>(FA(figure, 0x4e), static_cast<u16>(x2));
    Wr<u16>(FA(figure, 0x50), static_cast<u16>(y2));
    Wr<u16>(FA(figure, 0x52), static_cast<u16>(dx));
    Wr<u16>(FA(figure, 0x54), static_cast<u16>(dy));
    const int lo = dx < dy ? dx : dy, hi = dx < dy ? dy : dx;
    Wr<u16>(FA(figure, 0x56), static_cast<u16>(dx == dy ? 0 : 2 * lo - hi));
    Wr<u8>(FA(figure, 0x11), static_cast<u8>(Mix(static_cast<u32>(dx), static_cast<u32>(dy)) % 8u));
    Wr<u8>(FA(figure, 0x58), static_cast<u8>(Rd<s16>(FA(figure, 0x54)) > Rd<s16>(FA(figure, 0x52)) ? 2 : 1));
    return 0;
}

int ModelDelta(int g);
int ModelAdvance(int g, DWORD at, DWORD to);
int ModelLaunch(int x1, int y1, int x2, int y2);
int ModelPriority(int s, int distance);

int __cdecl FakeDelta(int g)
{
    Record('d', {g});
    return ModelDelta(g);
}
int __cdecl FakeAdvY(int g)
{
    Record('y', {g});
    return ModelAdvance(g, 0x4c, 0x50);
}
int __cdecl FakeAdvX(int g)
{
    Record('x', {g});
    return ModelAdvance(g, 0x4a, 0x4e);
}
int __cdecl FakeLaunch(int x1, int y1, int x2, int y2)
{
    Record('l', {x1, y1, x2, y2});
    return ModelLaunch(x1, y1, x2, y2);
}
int __cdecl FakePriority(int s, int distance)
{
    Record('p', {s, distance});
    return ModelPriority(s, distance);
}

// The four callees of the gods, heroes and monsters: this recorded as the call's first value; results with bits
// above al, so that a test of the whole eax (or of al) shows.
int g_sanctuary = 0; // god_sanctuary_get's answer
int __thiscall FakeSanctuary(void *god)
{
    Record('g', {static_cast<int>(reinterpret_cast<std::uintptr_t>(god))});
    return g_sanctuary;
}
int __thiscall FakeWorks(void *god)
{
    Record('w', {static_cast<int>(reinterpret_cast<std::uintptr_t>(god))});
    return static_cast<int>(0x00123400u | (Mix(g_salt, 5) & 0x100u) | (g_sanctuary & 1 ? 1u : 0u));
}
int __thiscall FakeGodsFight(void *gods, int first, int second)
{
    Record('f', {static_cast<int>(reinterpret_cast<std::uintptr_t>(gods)), first, second});
    const u32 h = Mix(static_cast<u32>(first), static_cast<u32>(second));
    return static_cast<int>((h & ~0xffu) | (h & 1u ? 1u + (h & 0x7eu) : 0u));
}
int __cdecl FakeHero(int hero, int monster)
{
    Record('h', {hero, monster});
    const u32 h = Mix(static_cast<u32>(hero) + 77u, static_cast<u32>(monster));
    return static_cast<int>((h & ~0xffu) | (h & 1u));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {kLitFigures, kLitFigures + (kFigures + 2) * kLitFigureSize},
    {kLitFormations, kLitFormations + kCompanies * kLitFormationSize},
    {kLitBest, kLitBest + 4},
    {kLitEnemies, kLitEnemies + 4},
    {kLitTileY, kLitTileY + 8},
    {kLitDy, kLitDy + 8},
};
// Read only (cleared, not saved).
constexpr Part kReadParts[] = {
    {kLitTerrain, kLitTerrain + 4 * kTiles},
    {kLitBitfields, kLitBitfields + kTiles},
    {kLitFigureGrid, kLitFigureGrid + 2 * kTiles},
    {kLitGods, kLitGods + 256 * 0x34},
    {kLitRingOffsets, kLitRingOffsets + 2 * 960},
    {kLitMapStart, kLitMapStart + 4},
};

void ClearData()
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    for (const Part &p : kReadParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    Wr<u32>(kLitMapStart, 229);
    for (DWORD k = 0; k < 16; ++k) {
        Wr<s16>(kLitRingStarts + 2 * k, kRingStarts[k]);
    }
    int j = 0;
    for (int r = 1; r <= 15; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (dx == -r || dx == r || dy == -r || dy == r) {
                    Wr<s16>(kLitRingOffsets + 2 * static_cast<DWORD>(j++), static_cast<s16>(dy * 228 + dx));
                }
            }
        }
    }
}
std::vector<u8> Save()
{
    std::vector<u8> v;
    for (const Part &p : kParts) {
        v.insert(v.end(), Mem(p.low), Mem(p.low) + (p.high - p.low));
    }
    return v;
}
void Load(const std::vector<u8> &v)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        std::memcpy(Mem(p.low), v.data() + at, p.high - p.low);
        at += p.high - p.low;
    }
}
bool Declared(DWORD a, const ri::Replaced &reg)
{
    for (int r = 0; r < reg.impl.writeCount; ++r) {
        const ri::Region &w = reg.impl.writes[r];
        if (a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size) {
            return true;
        }
    }
    return false;
}
DWORD Differs(const std::vector<u8> &a, const std::vector<u8> &b, const ri::Replaced *reg)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD x = p.low; x < p.high; ++x, ++at) {
            if (a[at] != b[at] && (!reg || !Declared(x, *reg))) {
                return x;
            }
        }
    }
    return 0;
}

// --- the functions

enum class Fn { kSentry, kPriority, kNearest, kLaunch, kDelta, kAdvY, kAdvX, kBusy, kPoseidon, kGod, kFind, kNext, kApollo,
                kMythic };
constexpr int kFns = 14;

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kSentry: return zr::kTowerSentryPickTarget;
    case Fn::kPriority: return zr::kMissileTargetByPriority;
    case Fn::kNearest: return zr::kSoldierNearestEnemy;
    case Fn::kLaunch: return zr::kCanLaunchMissile;
    case Fn::kDelta: return zr::kCrossCountryDelta;
    case Fn::kAdvY: return zr::kCrossCountryAdvanceY;
    case Fn::kAdvX: return zr::kCrossCountryAdvanceX;
    case Fn::kBusy: return zr::kFigureBusyOrFlag10;
    case Fn::kPoseidon: return zr::kFigureIsPoseidon;
    case Fn::kGod: return zr::kGodHostileInPerson;
    case Fn::kFind: return zr::kFindKind3bNear;
    case Fn::kApollo: return zr::kApolloCanFightMonster;
    case Fn::kMythic: return zr::kFigureMayAttackMythic;
    default: return zr::kNextOwnedOfKind;
    }
}
struct Args {
    int a[4];
};
void *const kGodThis = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xef5dc8));
void *const kOwnerThis = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xf0e4c8));
int Ours(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kSentry: return zr::TowerSentryPickTarget(x.a[0]);
    case Fn::kPriority: return zr::MissileTargetByPriority(x.a[0], x.a[1]);
    case Fn::kNearest: return zr::SoldierNearestEnemy(x.a[0], x.a[1], x.a[2], x.a[3]);
    case Fn::kLaunch: return zr::CanLaunchMissile(x.a[0], x.a[1], x.a[2], x.a[3]);
    case Fn::kDelta: return zr::CrossCountryDelta(x.a[0]);
    case Fn::kAdvY: return zr::CrossCountryAdvanceY(x.a[0]);
    case Fn::kAdvX: return zr::CrossCountryAdvanceX(x.a[0]);
    case Fn::kBusy: return zr::FigureBusyOrFlag10(x.a[0]);
    case Fn::kPoseidon: return zr::FigureIsPoseidon(x.a[0]);
    case Fn::kGod: return zr::GodHostileInPerson(kGodThis, x.a[0]);
    case Fn::kFind: return zr::FindKind3bNear(kOwnerThis, x.a[0], x.a[1]);
    case Fn::kApollo: return zr::ApolloCanFightMonster(x.a[0], x.a[1]);
    case Fn::kMythic: return zr::FigureMayAttackMythic(x.a[0], x.a[1]);
    default: return zr::NextOwnedOfKind(kOwnerThis, x.a[0], x.a[1]);
    }
}

// --- the model: a second reading of the disassembly, by what each function means

u32 Rec(int g)
{
    return static_cast<u32>(g) * kLitFigureSize;
}
int Low(u32 upper, bool al)
{
    return static_cast<int>((upper & ~0xffu) | (al ? 1u : 0u));
}
int Dist(int a, int b) // the difference in 32 bits, as the original's: a far coordinate can make it negative
{
    return static_cast<int>(a > b ? static_cast<u32>(a) - static_cast<u32>(b) : static_cast<u32>(b) - static_cast<u32>(a));
}

int ModelDelta(int g)
{
    const bool xMajor = Rd<u8>(FA(g, 0x58)) == 1;
    const DWORD major = xMajor ? 0x52 : 0x54, minor = xMajor ? 0x54 : 0x52;
    const s16 e = Rd<s16>(FA(g, 0x56));
    const u16 m = Rd<u16>(FA(g, minor)), M = Rd<u16>(FA(g, major));
    Wr<u16>(FA(g, 0x56), static_cast<u16>(e < 0 ? e + 2 * m : e + 2 * (m - M)));
    Wr<u16>(FA(g, major), static_cast<u16>(M - 1));
    return static_cast<int>(Rec(g));
}
int ModelAdvance(int g, DWORD at, DWORD to)
{
    const s16 c = Rd<s16>(FA(g, at)), t = Rd<s16>(FA(g, to));
    if (c != t) {
        Wr<s16>(FA(g, at), static_cast<s16>(c < t ? c + 1 : c - 1));
    }
    return static_cast<int>(Rec(g));
}
u32 Tile(int x, int y)
{
    return Rd<u32>(kLitMapStart) + static_cast<u32>(x) + static_cast<u32>(y) * 228u;
}
int ModelLaunch(int x1, int y1, int x2, int y2)
{
    Wr<u16>(FA(0, 0x4a), static_cast<u16>(x1 * 15));
    Wr<u16>(FA(0, 0x4c), static_cast<u16>(y1 * 15));
    int wait = (Rd<u32>(kLitTerrain + 4 * Tile(x1, y1)) & 0xc000u) ? 6 : 0;
    FakeInit(0, x1 * 15, y1 * 15, x2 * 15, y2 * 15, 0);
    for (int round = 0; round < 1000; ++round) {
        for (int step = 0; step < 8; ++step) {
            if (Rd<s16>(FA(0, 0x52)) + Rd<s16>(FA(0, 0x54)) <= 0) {
                return 1;
            }
            FakeDelta(0);
            const bool yMajor = Rd<u8>(FA(0, 0x58)) == 2;
            yMajor ? FakeAdvY(0) : FakeAdvX(0);
            if (Rd<s16>(FA(0, 0x56)) >= 0) {
                const DWORD minor = yMajor ? 0x52 : 0x54;
                Wr<u16>(FA(0, minor), static_cast<u16>(Rd<u16>(FA(0, minor)) - 1));
                yMajor ? FakeAdvX(0) : FakeAdvY(0);
            }
        }
        const s16 tx = static_cast<s16>(Rd<s16>(FA(0, 0x4a)) / 15), ty = static_cast<s16>(Rd<s16>(FA(0, 0x4c)) / 15);
        Wr<s16>(FA(0, 0x14), tx);
        Wr<s16>(FA(0, 0x16), ty);
        if (wait > 0) {
            --wait;
            continue;
        }
        const u32 t = Tile(tx, ty);
        const u32 terrain = Rd<u32>(kLitTerrain + 4 * t);
        if ((terrain & 0xc001u) || ((terrain & 8u) && (Rd<u8>(kLitBitfields + t) & 0xfu))) {
            return 0;
        }
    }
    return 0;
}
// A figure that may be a target at all (alive, not dying, not spared).
bool Candidate(int i)
{
    return Rd<u8>(FA(i, 0xe)) == 1 && Rd<u8>(FA(i, 0x38)) != 4 && Rd<u8>(FA(i, 0x65)) == 0;
}
// The searcher's company holds it to the company its +0x8c names (when above 0).
bool CompanyOk(int s, int i)
{
    const s32 only = Rd<s32>(CA(Rd<s16>(FA(s, 0x60)), 0x8c));
    return only <= 0 || Rd<s16>(FA(i, 0x60)) == only;
}
int ModelPriority(int s, int distance)
{
    Wr<s32>(kLitBest, distance);
    const int x = Rd<s16>(FA(s, 0x14)), y = Rd<s16>(FA(s, 0x16));
    int best = 0, bestP = 0;
    for (int i = 1; i < static_cast<int>(kLitFigureCount); ++i) {
        if (!Candidate(i)) {
            continue;
        }
        const int kind = Rd<u8>(FA(i, 0xa));
        if (kind != 0x3f && !CompanyOk(s, i)) {
            continue;
        }
        int p;
        if (kind >= 0x28 && kind <= 0x2a) {
            p = 50;
        }
        else if (kind == 0x44) {
            if (FakeStat(i, 0) != 8) {
                continue;
            }
            p = 50;
        }
        else if (kind == 0x3f) {
            if (Rd<u8>(FA(i, 0x6e)) == 8) {
                continue;
            }
            p = Rd<u8>(FA(i, 0x130)) ? 40 : 20;
        }
        else if (kind == 0x40) {
            p = 30;
        }
        else if (kind == 0x3b) {
            p = 10;
        }
        else {
            continue;
        }
        const int fx = Rd<s16>(FA(i, 0x14)), fy = Rd<s16>(FA(i, 0x16));
        const int dx = Dist(x, fx), dy = Dist(y, fy), d = dx > dy ? dx : dy;
        Wr<s32>(kLitDx, dx);
        Wr<s32>(kLitDy, dy);
        if (p > bestP && d < Rd<s32>(kLitBest) && FakeLaunch(x, y, fx, fy)) {
            Wr<s32>(kLitBest, d);
            best = i;
            bestP = p;
        }
    }
    if (best) {
        Wr<s32>(kLitTileY, Rd<s16>(FA(best, 0x16)));
        Wr<s32>(kLitTileX, Rd<s16>(FA(best, 0x14)));
    }
    return best;
}
int ModelNearest(int x, int y, int distance, int s)
{
    Wr<s32>(kLitBest, 10000);
    int best = 0;
    for (int i = 1; i < static_cast<int>(kLitFigureCount); ++i) {
        if (!Candidate(i)) {
            continue;
        }
        const int kind = Rd<u8>(FA(i, 0xa));
        if (kind == 0x28 || kind == 0x29 || kind == 0x2a || kind == 0x3b) {
            const int sk = Rd<u8>(FA(s, 0xa)), sa = Rd<u8>(FA(s, 0x38));
            if ((sk == 0xc || sk == 0xd) && (sa == 0x11 || sa == 0xb) && (Rd<u8>(FA(i, 0x10c)) & 2)) {
                continue;
            }
        }
        else if (kind != 0x44 || FakeStat(i, 0) != 8) {
            continue;
        }
        const int fx = Rd<s16>(FA(i, 0x14)), fy = Rd<s16>(FA(i, 0x16));
        const int dx = Dist(x, fx), dy = Dist(y, fy);
        int d = dx > dy ? dx : dy;
        Wr<s32>(kLitDx, dx);
        Wr<s32>(kLitDy, dy);
        if (!CompanyOk(s, i) || d > distance) {
            continue;
        }
        if (Rd<u16>(FA(i, 0x84))) {
            d = static_cast<int>(static_cast<u32>(d) * 2u);
        }
        if (d >= Rd<s32>(kLitBest)) {
            continue;
        }
        if (Rd<u8>(FA(s, 0xa)) == 0xb && !FakeLaunch(x, y, fx, fy)) {
            continue;
        }
        Wr<s32>(kLitBest, d);
        best = i;
    }
    return best;
}
int ModelSentry(int s)
{
    if (Rd<s32>(kLitEnemies) <= 0) {
        return 0;
    }
    const u8 action = Rd<u8>(FA(s, 0x38));
    if (action == 5 || action == 4 || Rd<u8>(FA(s, 0x40))) {
        return 0;
    }
    const u8 wait = static_cast<u8>(Rd<u8>(FA(s, 0x80)) + 1);
    Wr<u8>(FA(s, 0x80), wait);
    if (wait < 40) {
        return 0;
    }
    Wr<u8>(FA(s, 0x80), 0);
    const int range = FakeStat(s, 6);
    if (FakePriority(s, range) <= 0 || Rd<s32>(kLitBest) > 10) {
        return 0;
    }
    Wr<u8>(FA(s, 0x38), 8);
    Wr<u16>(FA(s, 0x24), Rd<u16>(FA(s, 0x14)));
    Wr<u16>(FA(s, 0x26), Rd<u16>(FA(s, 0x16)));
    return 1;
}
int ModelBusy(int g)
{
    const u8 a = Rd<u8>(FA(g, 0x38));
    return Low(Rec(g), a == 0xe || a == 0x10 || (Rd<u8>(FA(g, 0x10c)) & 0x10));
}
int ModelPoseidon(int g)
{
    return Low(Rec(g), Rd<u8>(FA(g, 0xa)) == 0x43 && Rd<u8>(FA(g, 0xb)) == 1);
}
int ModelGod(int g)
{
    const DWORD god = kLitGods + Rd<u8>(FA(g, 0xb)) * 0x34u;
    return Rd<u8>(god) == 1 && Rd<u8>(god + 1) == 1 ? 1 : 0;
}
// The first living figure of kind 0x3b not dying on the tile, or 0.
int On(u32 tile)
{
    for (int e = Rd<s16>(kLitFigureGrid + 2 * tile); e != 0; e = Rd<s16>(FA(e, 0x8))) {
        if (Rd<u8>(FA(e, 0xe)) && Rd<u8>(FA(e, 0xa)) == 0x3b && Rd<u8>(FA(e, 0x38)) != 4) {
            return e;
        }
    }
    return 0;
}
int ModelFind(int g, int rings)
{
    const u32 tile = Rd<u32>(FA(g, 0x20));
    if (const int e = On(tile)) {
        return e;
    }
    for (int r = 0; r < rings; ++r) {
        for (int j = kRingStarts[r]; j < kRingStarts[r + 1]; ++j) {
            if (const int e = On(tile + static_cast<u32>(Rd<s16>(kLitRingOffsets + 2 * static_cast<DWORD>(j))))) {
                return e;
            }
        }
    }
    return 0;
}
int ModelNext(int g, int kind)
{
    const s32 c = Rd<s32>(FA(g, 0x164));
    if (c < 0 || c >= 1999) {
        return 0;
    }
    for (int i = c + 1; i < 2000; ++i) {
        if (Rd<u8>(FA(i, 0xe)) == 1 && Rd<u8>(FA(i, 0x38)) != 4 && Rd<u8>(FA(i, 0xa)) == kind &&
            Rd<s32>(FA(i, 0x138)) == g) {
            return i;
        }
    }
    return 0;
}
// Apollo (+0xb 3), a friend (item 0 is 9), with a sanctuary that works.
int ModelApollo(int god)
{
    const u32 stat = static_cast<u32>(FakeStat(god, 0));
    if (stat != 9) {
        return Low(stat, false);
    }
    if (Rd<u8>(FA(god, 0xb)) != 3) {
        return Low(static_cast<u32>(god) * 97u, false);
    }
    void *const apollo = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xef5e74));
    const int building = FakeSanctuary(apollo);
    if (building <= 0) {
        return Low(static_cast<u32>(building), false);
    }
    const u32 works = static_cast<u32>(FakeWorks(apollo));
    return Low(works, (works & 0xffu) != 0);
}
// Who attacks whom, by the target: a god is attacked by gods that may fight it only; a hero by gods and by the
// monsters that are not its own; a monster by gods, heroes, monsters, and by soldiers of one group when it is
// hostile (item 0 is 8) or of the other when not; anything else by anyone.
int ModelMythic(int attacker, int target)
{
    const int of = Rd<u8>(FA(target, 0xa)), by = Rd<u8>(FA(attacker, 0xa));
    const u32 number = static_cast<u32>(attacker);
    if (of == 0x43) {
        if (by != 0x43) {
            return Low(number, false);
        }
        const u32 r = static_cast<u32>(FakeGodsFight(kGodThis, attacker, target));
        return Low(r, (r & 0xffu) != 0);
    }
    if (of == 0x45) {
        if (by != 0x44) {
            return Low(number, by == 0x43);
        }
        const u32 r = static_cast<u32>(FakeHero(target, attacker));
        return Low(r, (r & 0xffu) == 0);
    }
    if (of != 0x44 || (by >= 0x43 && by <= 0x45)) {
        return Low(number, true);
    }
    const int stat = FakeStat(target, 0);
    const bool own = by == 0xb || by == 0xc || by == 0xd || by == 0x3d || by == 0x27;
    const bool other = by >= 0x28 && by <= 0x2a;
    return Low(static_cast<u32>(stat), stat == 8 ? own : other);
}
int Model(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kSentry: return ModelSentry(x.a[0]);
    case Fn::kPriority: return ModelPriority(x.a[0], x.a[1]);
    case Fn::kNearest: return ModelNearest(x.a[0], x.a[1], x.a[2], x.a[3]);
    case Fn::kLaunch: return ModelLaunch(x.a[0], x.a[1], x.a[2], x.a[3]);
    case Fn::kDelta: return ModelDelta(x.a[0]);
    case Fn::kAdvY: return ModelAdvance(x.a[0], 0x4c, 0x50);
    case Fn::kAdvX: return ModelAdvance(x.a[0], 0x4a, 0x4e);
    case Fn::kBusy: return ModelBusy(x.a[0]);
    case Fn::kPoseidon: return ModelPoseidon(x.a[0]);
    case Fn::kGod: return ModelGod(x.a[0]);
    case Fn::kFind: return ModelFind(x.a[0], x.a[1]);
    case Fn::kApollo: return ModelApollo(x.a[0]);
    case Fn::kMythic: return ModelMythic(x.a[0], x.a[1]);
    default: return ModelNext(x.a[0], x.a[1]);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

bool Against(Fn f, const Args &x)
{
    const ri::Replaced &reg = Reg(f);
    const std::vector<u8> before = Save();
    g_calls.clear();
    int got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = Ours(f, x);
        std::vector<long> &t = g_marks[static_cast<int>(f)];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    const std::vector<u8> after = Save();
    Load(before);
    g_calls.clear();
    const int want = Model(f, x);
    const std::vector<Call> wantCalls = g_calls;
    const std::vector<u8> wantMem = Save();
    Load(before);
    const DWORD diff = Differs(after, wantMem, nullptr);
    const DWORD outside = Differs(before, after, &reg);
    const bool ok = got == want && calls == wantCalls && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d, %d): result %d (model %d), calls %zu (model %zu), first difference 0x%lx, "
                        "first byte outside the declared 0x%lx\n",
                        reg.name, x.a[0], x.a[1], x.a[2], x.a[3], got, want, calls.size(), wantCalls.size(),
                        static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

void HandCases()
{
    ClearData();
    // Delta, x major (+0x58 1), error -3: +0x56 -3 + 2 * 4 = 5, +0x52 10 - 1; eax figure * 0x184.
    Wr<u8>(FA(7, 0x58), 1);
    Wr<s16>(FA(7, 0x56), -3);
    Wr<u16>(FA(7, 0x52), 10);
    Wr<u16>(FA(7, 0x54), 4);
    int r = zr::CrossCountryDelta(7);
    Check(r == 7 * 0x184 && Rd<s16>(FA(7, 0x56)) == 5 && Rd<u16>(FA(7, 0x52)) == 9 && Rd<u16>(FA(7, 0x54)) == 4,
          "cross_country_delta, x major, error below 0: +0x56 -3 + 2 * 4; +0x52 lowered; eax figure * 0x184");
    // Error 5 (not below 0): 5 + 2 * (4 - 9) = -5, +0x52 8.
    zr::CrossCountryDelta(7);
    Check(Rd<s16>(FA(7, 0x56)) == -5 && Rd<u16>(FA(7, 0x52)) == 8,
          "cross_country_delta, x major, error 5: 5 + 2 * (4 - 9); +0x52 lowered");
    // +0x58 0 counts as y major: +0x54 lowered.
    Wr<u8>(FA(7, 0x58), 0);
    Wr<s16>(FA(7, 0x56), 0);
    zr::CrossCountryDelta(7);
    Check(Rd<s16>(FA(7, 0x56)) == 2 * (8 - 4) && Rd<u16>(FA(7, 0x54)) == 3,
          "cross_country_delta, +0x58 0 is y major: 0 + 2 * (8 - 4); +0x54 lowered");
    // Advance: -2 toward 3 is -1; 3 toward 3 unchanged; eax figure * 0x184.
    Wr<s16>(FA(8, 0x4c), -2);
    Wr<s16>(FA(8, 0x50), 3);
    r = zr::CrossCountryAdvanceY(8);
    Check(r == 8 * 0x184 && Rd<s16>(FA(8, 0x4c)) == -1, "cross_country_advance_y: -2 toward 3 is -1");
    Wr<s16>(FA(8, 0x4a), 3);
    Wr<s16>(FA(8, 0x4e), 3);
    zr::CrossCountryAdvanceX(8);
    Check(Rd<s16>(FA(8, 0x4a)) == 3, "cross_country_advance_x: at the target, nothing written");
    // Busy: action 0x10 gives al 1, the rest figure * 0x184.
    Wr<u8>(FA(9, 0x38), 0x10);
    r = zr::FigureBusyOrFlag10(9);
    Check(static_cast<u32>(r) == ((9u * 0x184u & ~0xffu) | 1u), "figure_busy_or_flag10, action 0x10: al 1");
    // Poseidon: kind 0x43, +0xb 1.
    Wr<u8>(FA(10, 0xa), 0x43);
    Wr<u8>(FA(10, 0xb), 1);
    r = zr::FigureIsPoseidon(10);
    Check(static_cast<u32>(r) == ((10u * 0x184u & ~0xffu) | 1u), "figure_is_poseidon: kind 0x43, +0xb 1: al 1");
    // God 1 hostile and in person: 1; in person only: 0.
    Wr<u8>(kLitGods + 0x34, 1);
    Wr<u8>(kLitGods + 0x35, 1);
    Check(zr::GodHostileInPerson(kGodThis, 10) == 1, "god_hostile_in_person: god 1 hostile and in person: 1");
    Wr<u8>(kLitGods + 0x34, 2);
    Check(zr::GodHostileInPerson(kGodThis, 10) == 0, "god_hostile_in_person: not hostile: 0");
    // Next owned: figure 11's cursor 20; figure 25 of kind 0x31, alive, owned by 11.
    Wr<s32>(FA(11, 0x164), 20);
    Wr<u8>(FA(25, 0xe), 1);
    Wr<u8>(FA(25, 0xa), 0x31);
    Wr<s32>(FA(25, 0x138), 11);
    Check(zr::NextOwnedOfKind(kOwnerThis, 11, 0x31) == 25, "next_owned_of_kind: the first after the cursor");
    Wr<s32>(FA(11, 0x164), 1999);
    Check(zr::NextOwnedOfKind(kOwnerThis, 11, 0x31) == 0, "next_owned_of_kind: cursor 1999: 0");
    // Find: figure 12 on tile 5000; figure 30 of kind 0x3b one ring away.
    Wr<u32>(FA(12, 0x20), 5000);
    Wr<s16>(kLitFigureGrid + 2 * (5000 + 228), 30);
    Wr<u8>(FA(30, 0xe), 1);
    Wr<u8>(FA(30, 0xa), 0x3b);
    Check(zr::FindKind3bNear(kOwnerThis, 12, 5) == 30 && zr::FindKind3bNear(kOwnerThis, 12, 0) == 0,
          "find_kind3b_near: a figure one ring away, found with 5 rings, not with 0");
    // Launch along a clear row from (3, 4) to (9, 4): 1; figure 0's tile ends at (9, 4).
    g_calls.clear();
    r = zr::CanLaunchMissile(3, 4, 9, 4);
    Check(r == 1 && Rd<s16>(FA(0, 0x14)) == 8 && Rd<s16>(FA(0, 0x16)) == 4 && g_calls.size() > 1 &&
              g_calls[0].which == 'i' && g_calls[0].a[1] == 45 && g_calls[0].a[3] == 135,
          "can_launch_missile on a clear row: 1; cross_country_init (0, 45, 60, 135, 60, 0); figure 0 at (8, 4) (the last full round, 133 / 15)");
    // A wall on (6, 4) stops it.
    Wr<u32>(kLitTerrain + 4 * (229 + 6 + 4 * 228), 0x4000);
    Check(zr::CanLaunchMissile(3, 4, 9, 4) == 0, "can_launch_missile: a wall tile on the way: 0");
}
// Every attacker's kind against a god, a hero, a monster and a soldier: who may attack at all, from the disassembly's
// comparisons (the callees' answers taken as they come).
void KindCases()
{
    ClearData();
    g_salt = 1;
    const auto may = [](int by, int of) {
        Wr<u8>(FA(40, 0xa), static_cast<u8>(by));
        Wr<u8>(FA(41, 0xa), static_cast<u8>(of));
        return zr::FigureMayAttackMythic(40, 41);
    };
    Check(may(0xb, 0x43) == 0 && may(0x43, 0xb) == 1 && may(0xb, 0x45) == 0 && may(0x43, 0x45) == 1 &&
              may(0x45, 0x44) == 1 && may(0x43, 0x44) == 1 && may(0x44, 0x44) == 1 && may(0xb, 0xc) == 1,
          "figure_may_attack_mythic: the pairs no callee is asked about (eax 40 with al replaced)");
    bool ok = true;
    for (int by = 0; by < 256; ++by) {
        for (const int of : {0x43, 0x44, 0x45, 0xb, 0}) {
            Wr<u8>(FA(40, 0xa), static_cast<u8>(by));
            Wr<u8>(FA(41, 0xa), static_cast<u8>(of));
            for (g_salt = 1; g_salt < 5; ++g_salt) {
                ok = Against(Fn::kMythic, {{40, 41}}) && ok;
            }
        }
    }
    Check(ok, "figure_may_attack_mythic: every attacker's kind against five kinds of target");
    // Apollo, friend, sanctuary 35 that works: al 1 and the callee's other bits; the calls with 0xef5e74.
    Wr<u8>(FA(42, 0xb), 3);
    for (g_salt = 0; (Mix(42, 0) % 4u) != 2u; ++g_salt) {
    }
    g_sanctuary = 35;
    g_calls.clear();
    const int r = zr::ApolloCanFightMonster(42, 41);
    Check((r & ~0x100) == 0x00123401 && g_calls.size() == 3 && g_calls[0].which == 's' && g_calls[0].a[0] == 42 &&
              g_calls[0].a[1] == 0 && g_calls[1].which == 'g' && g_calls[1].a[0] == 0xef5e74 &&
              g_calls[2].which == 'w' && g_calls[2].a[0] == 0xef5e74,
          "apollo_can_fight_monster: a friend with a working sanctuary: al 1; the callees' this 0xef5e74");
    g_sanctuary = -256;
    Check(zr::ApolloCanFightMonster(42, 41) == -256, "apollo_can_fight_monster: a sanctuary of 0 or less: al 0");
}

// --- the random states

void RandomState()
{
    ClearData();
    g_salt = static_cast<u32>(g_rng());
    const int live = Pick({3, 6, 15});
    const int cx = Rnd(16, 200), cy = Rnd(16, 26), spread = Pick({2, 5, 12});
    const int block = Pick({0, 3, 8});
    for (int i = 0; i < kFigures + 2; ++i) {
        Wr<u8>(FA(i, 0xe), static_cast<u8>(Rnd(0, live - 1) == 0 ? 1 : Pick({0, 2})));
        Wr<u8>(FA(i, 0xa), static_cast<u8>(Pick({0x28, 0x29, 0x2a, 0x3b, 0x3f, 0x40, 0x44, 0x43, 0xb, 0xc, 0xd, 0x31,
                                                 Rnd(0x26, 0x46), Rnd(0, 255)})));
        Wr<u8>(FA(i, 0xb), static_cast<u8>(Pick({0, 1, 1, Rnd(0, 255)})));
        Wr<u8>(FA(i, 0x38), static_cast<u8>(Pick({4, 5, 0xb, 0x11, 0xe, 0x10, Rnd(0, 30)})));
        Wr<u8>(FA(i, 0x40), static_cast<u8>(Rnd(0, 3) ? 0 : 1));
        Wr<u8>(FA(i, 0x65), static_cast<u8>(Rnd(0, 5) ? 0 : 1));
        Wr<u8>(FA(i, 0x6e), static_cast<u8>(Pick({8, Rnd(0, 10)})));
        Wr<u8>(FA(i, 0x80), static_cast<u8>(Pick({0x27, 0x26, Rnd(0, 255)})));
        Wr<u16>(FA(i, 0x84), static_cast<u16>(Pick({0, 0, 1})));
        Wr<u32>(FA(i, 0x10c), static_cast<u32>(Pick({0, 2, 0x10, 0x12, static_cast<int>(g_rng())})));
        Wr<u8>(FA(i, 0x130), static_cast<u8>(Rnd(0, 1)));
        Wr<s32>(FA(i, 0x138), Pick({Rnd(0, 5), Rnd(0, kFigures)}));
        Wr<s32>(FA(i, 0x164), Pick({-1, Rnd(0, 40), Rnd(0, kFigures), 1998, 1999, 2000}));
        Wr<s16>(FA(i, 0x14), static_cast<s16>(cx + Rnd(-spread, spread)));
        Wr<s16>(FA(i, 0x16), static_cast<s16>(cy + Rnd(-spread, spread)));
        Wr<s16>(FA(i, 0x60), static_cast<s16>(Pick({0, Rnd(1, 4), Rnd(1, 99)})));
        Wr<u32>(FA(i, 0x20), static_cast<u32>(Rnd(16 * 229, kTiles - 16 * 229)));
        Wr<s16>(FA(i, 0x8), static_cast<s16>(Rnd(0, 2) || i + 1 > kFigures ? 0 : Rnd(i + 1, kFigures)));
        for (DWORD at : {0x4au, 0x4cu, 0x4eu, 0x50u}) {
            Wr<u16>(FA(i, at), static_cast<u16>(Pick({Rnd(0, 400), Rnd(0, 0xffff)})));
        }
        if (Rnd(0, 3) == 0) { // there already
            Wr<u16>(FA(i, 0x4e), Rd<u16>(FA(i, 0x4a)));
            Wr<u16>(FA(i, 0x50), Rd<u16>(FA(i, 0x4c)));
        }
        Wr<u16>(FA(i, 0x52), static_cast<u16>(Pick({Rnd(0, 40), Rnd(0, 0xffff)})));
        Wr<u16>(FA(i, 0x54), static_cast<u16>(Pick({Rnd(0, 40), Rnd(0, 0xffff)})));
        Wr<s16>(FA(i, 0x56), static_cast<s16>(Rnd(-60, 60)));
        Wr<u8>(FA(i, 0x58), static_cast<u8>(Pick({1, 2, 0, 3})));
    }
    for (int c = 0; c < kCompanies; ++c) {
        Wr<s32>(CA(c, 0x8c), Pick({0, 0, -1, Rnd(1, 4)}));
        Wr<u8>(CA(c, 0x69), static_cast<u8>(Rnd(0, 1)));
        Wr<u8>(CA(c, 0x6a), static_cast<u8>(Rnd(0, 20)));
    }
    for (int t = 0; t < kTiles; ++t) {
        Wr<s16>(kLitFigureGrid + 2 * static_cast<DWORD>(t), static_cast<s16>(Rnd(0, 3) ? 0 : Rnd(1, kFigures)));
        u32 terrain = 0;
        if (block && Rnd(0, block - 1) == 0) {
            terrain = static_cast<u32>(Pick({1, 0x4000, 0x8000, 8, 8, 0xc000}));
        }
        Wr<u32>(kLitTerrain + 4 * static_cast<DWORD>(t), terrain);
        Wr<u8>(kLitBitfields + static_cast<DWORD>(t), static_cast<u8>(Rnd(0, 1) ? 0 : Rnd(0, 255)));
    }
    for (DWORD k = 0; k < 256; ++k) {
        Wr<u8>(kLitGods + k * 0x34, static_cast<u8>(Pick({1, 1, 0, 2})));
        Wr<u8>(kLitGods + k * 0x34 + 1, static_cast<u8>(Pick({1, 1, 0, 2})));
    }
    Wr<s32>(kLitEnemies, Pick({1, 3, 0, -1}));
}

int Figure()
{
    return Rnd(0, kFigures);
}
// A tile of the state's figures, as the searches give them.
int Coordinate(int g, DWORD at)
{
    return Rd<s16>(FA(g, at)) + Rnd(-1, 1);
}

void RandomCases()
{
    for (int epoch = 0; epoch < 24; ++epoch) {
        RandomState();
        for (int i = 0; i < 40; ++i) {
            const int g = Figure();
            Against(Fn::kSentry, {{g}});
            Against(Fn::kPriority, {{g, Pick({Rnd(3, 15), Rnd(0, 30), 10000})}});
            Against(Fn::kNearest, {{Coordinate(g, 0x14), Coordinate(g, 0x16), Pick({6, 3, Rnd(0, 20), 10000}), g}});
            const int h = Figure();
            if (epoch % 3 == 0 && i % 8 == 0) { // a long row: past 1000 rounds where nothing stops it
                Against(Fn::kLaunch, {{Rnd(0, 10), 2, Rnd(560, 600), 2}});
            }
            Against(Fn::kLaunch, {{Coordinate(g, 0x14), Coordinate(g, 0x16), Coordinate(h, 0x14), Coordinate(h, 0x16)}});
            Wr<s32>(kLitEnemies, Pick({1, 3, 0, -1}));
        }
        for (int i = 0; i < 200; ++i) {
            const int g = Figure();
            Against(Fn::kDelta, {{g}});
            Against(Fn::kAdvY, {{g}});
            Against(Fn::kAdvX, {{g}});
            Against(Fn::kBusy, {{g}});
            Against(Fn::kPoseidon, {{g}});
            Against(Fn::kGod, {{g}});
            Against(Fn::kFind, {{g, Pick({5, 5, 0, -1, 1, 2, 12, 13, Rnd(0, 15)})}});
            Against(Fn::kNext, {{Pick({Rnd(0, 5), g}), Pick({0x31, Rnd(0x26, 0x46), Rnd(0, 255)})}});
            g_sanctuary = Pick({0, -300, Rnd(1, 3999), Rnd(1, 3999), 0x100});
            g_salt = static_cast<u32>(g_rng());
            if (Rnd(0, 1)) {
                Wr<u8>(FA(g, 0xb), 3);
            }
            Against(Fn::kApollo, {{g, Figure()}});
            const int h = Figure();
            Wr<u8>(FA(g, 0xa), static_cast<u8>(Pick({0x43, 0x44, 0x45, 0xb, 0xc, 0xd, 0x3d, 0x27, 0x28, 0x29, 0x2a})));
            Wr<u8>(FA(h, 0xa), static_cast<u8>(Pick({0x43, 0x44, 0x44, 0x45, Rnd(0, 255)})));
            Against(Fn::kMythic, {{g, h}});
        }
    }
    // Every entry of the kind table of missile_target_by_priority (kinds 0x28 .. 0x44, and around): one candidate of
    // the kind near the searcher.
    for (int kind = 0x20; kind <= 0x50; ++kind) {
        ClearData();
        Wr<u8>(FA(2, 0xe), 1);
        Wr<u8>(FA(2, 0xa), static_cast<u8>(kind));
        Wr<s16>(FA(2, 0x14), 22);
        Wr<s16>(FA(2, 0x16), 20);
        Wr<s16>(FA(1, 0x14), 20);
        Wr<s16>(FA(1, 0x16), 20);
        Against(Fn::kPriority, {{1, 10}});
        Against(Fn::kNearest, {{20, 20, 10, 1}});
    }
}

// Values the random states do not hold: numbers below 0 in the words the original sign-extends, and coordinates whose
// differences or products leave 32 or 16 bits.
void EdgeCases()
{
    const auto two = [] { // the searcher 1 and the candidates 2 and 3, of kind 0x28
        ClearData();
        for (const int g : {2, 3}) {
            Wr<u8>(FA(g, 0xe), 1);
            Wr<u8>(FA(g, 0xa), 0x28);
        }
    };
    // Tiles below 0.
    two();
    Wr<s16>(FA(1, 0x14), -3);
    Wr<s16>(FA(1, 0x16), 5);
    Wr<s16>(FA(2, 0x14), -6);
    Wr<s16>(FA(2, 0x16), 5);
    Wr<s16>(FA(3, 0x14), 30);
    Wr<s16>(FA(3, 0x16), -7);
    Against(Fn::kPriority, {{1, 10}});
    Against(Fn::kNearest, {{-3, 5, 10, 1}});
    Against(Fn::kNearest, {{28, -5, 10, 1}});
    Check(zr::SoldierNearestEnemy(-3, 5, 10, 1) == 2 && zr::SoldierNearestEnemy(28, -5, 10, 1) == 3,
          "soldier_nearest_enemy: tiles below 0 are read with their sign");
    // The searcher's company -1: the record before the table names company 7, the farther candidate's.
    two();
    Wr<s16>(FA(1, 0x60), -1);
    Wr<s32>(CA(-1, 0x8c), 7);
    Wr<s16>(FA(2, 0x60), 5);
    Wr<s16>(FA(2, 0x14), 1);
    Wr<s16>(FA(3, 0x60), 7);
    Wr<s16>(FA(3, 0x14), 4);
    Against(Fn::kPriority, {{1, 10}});
    Against(Fn::kNearest, {{0, 0, 10, 1}});
    Check(zr::SoldierNearestEnemy(0, 0, 10, 1) == 3 && zr::MissileTargetByPriority(1, 10) == 3,
          "the two searches: company -1 is the record before the table");
    Wr<s32>(CA(-1, 0x8c), 0);
    // A coordinate far off: the difference leaves 32 bits; twice the distance does.
    two();
    Wr<s16>(FA(2, 0x14), -5);
    Against(Fn::kNearest, {{0x7fffffff, 0, 0x7fffffff, 1}});
    Against(Fn::kNearest, {{0, 0x7ffffffe, 0x7fffffff, 1}});
    Wr<u16>(FA(2, 0x84), 1);
    Wr<u16>(FA(3, 0x84), 1);
    Against(Fn::kNearest, {{0x5fffffff, 0, 0x7fffffff, 1}});
    Check(zr::SoldierNearestEnemy(0x5fffffff, 0, 0x7fffffff, 1) == 3,
          "soldier_nearest_enemy: twice 0x60000004 and twice 0x5fffffff are below 0: the lower one");
    // A chain that goes through number -1, the record before the figures.
    ClearData();
    Wr<u32>(FA(12, 0x20), 5000);
    Wr<s16>(kLitFigureGrid + 2 * 5000, -1);
    Wr<u8>(FA(-1, 0xe), 1);
    Wr<u8>(FA(-1, 0xa), 0x3b);
    Against(Fn::kFind, {{12, 2}});
    Check(zr::FindKind3bNear(kOwnerThis, 12, 2) == -1, "find_kind3b_near: a figure number of -1 on the tile");
    Wr<u8>(FA(-1, 0xe), 0);
    Wr<u8>(FA(-1, 0xa), 0);
    // Missiles at coordinates whose 15 times leaves a signed word (2185) and an unsigned one (4370).
    ClearData();
    for (const int x : {2180, 2184, 2185, 2190, 3000, 4365, 4369, 4370, 4400, 5000}) {
        for (const int d : {-9, -1, 0, 3, 12}) {
            Against(Fn::kLaunch, {{x, 3, x + d, 4}});
            Against(Fn::kLaunch, {{x, 3, x + d, 3 + d}});
        }
    }
}

std::string Unreached(const std::vector<long> &t, int n, bool *none)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (k >= static_cast<int>(t.size()) || t[static_cast<std::size_t>(k)] == 0) {
            s += " " + std::to_string(k);
        }
    }
    *none = s.empty();
    return s.empty() ? " none" : s;
}

} // namespace

int main()
{
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    WriteJump(kLitStat, reinterpret_cast<const void *>(&FakeStat));
    WriteJump(kLitInit, reinterpret_cast<const void *>(&FakeInit));
    WriteJump(kLitDelta, reinterpret_cast<const void *>(&FakeDelta));
    WriteJump(kLitAdvY, reinterpret_cast<const void *>(&FakeAdvY));
    WriteJump(kLitAdvX, reinterpret_cast<const void *>(&FakeAdvX));
    WriteJump(kLitLaunch, reinterpret_cast<const void *>(&FakeLaunch));
    WriteJump(kLitPriority, reinterpret_cast<const void *>(&FakePriority));
    WriteJump(kLitSanctuary, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(kLitWorks, reinterpret_cast<const void *>(&FakeWorks));
    WriteJump(kLitGodsFight, reinterpret_cast<const void *>(&FakeGodsFight));
    WriteJump(kLitHero, reinterpret_cast<const void *>(&FakeHero));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    // The registrations, as the disassembly gives them.
    struct R {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args;
        ri::Kind kind;
        int marks;
    };
    constexpr ri::Kind kS = ri::Kind::kStateful, kP = ri::Kind::kPure;
    constexpr ri::Conv kC = ri::Conv::kCdecl, kT = ri::Conv::kThiscall;
    const R regs[] = {
        {&zr::kTowerSentryPickTarget, "tower_sentry_pick_target", 0x4d0080, {0xa1, 0xd4, 0x57, 0xef, 0x00, 0x56, 0x85, 0xc0}, kC, 1, kS, 14},
        {&zr::kMissileTargetByPriority, "missile_target_by_priority", 0x501940, {0x83, 0xec, 0x0c, 0x8b, 0x4c, 0x24, 0x10, 0x8b}, kC, 2, kS, 80},
        {&zr::kSoldierNearestEnemy, "soldier_nearest_enemy", 0x5017a0, {0x83, 0xec, 0x08, 0x8b, 0x44, 0x24, 0x18, 0x53}, kC, 4, kS, 54},
        {&zr::kCanLaunchMissile, "can_launch_missile", 0x4d9b80, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, kC, 4, kS, 22},
        {&zr::kCrossCountryDelta, "cross_country_delta", 0x4d98e0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 1, kS, 6},
        {&zr::kCrossCountryAdvanceY, "cross_country_advance_y", 0x4d9b00, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 1, kS, 4},
        {&zr::kCrossCountryAdvanceX, "cross_country_advance_x", 0x4d9b40, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 1, kS, 4},
        {&zr::kFigureBusyOrFlag10, "figure_busy_or_flag10", 0x4fdb70, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 1, kP, 6},
        {&zr::kFigureIsPoseidon, "figure_is_poseidon", 0x4f1720, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kC, 1, kP, 4},
        {&zr::kGodHostileInPerson, "god_hostile_in_person", 0x4ede40, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, kT, 1, kP, 4},
        {&zr::kFindKind3bNear, "find_kind3b_near", 0x4f7e70, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, kT, 2, kP, 28},
        {&zr::kNextOwnedOfKind, "next_owned_of_kind", 0x4f8370, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d}, kT, 2, kP, 16},
        {&zr::kApolloCanFightMonster, "apollo_can_fight_monster", 0x4d4910, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x6a, 0x00, 0x56}, kC, 2, kS, 8},
        {&zr::kFigureMayAttackMythic, "figure_may_attack_mythic", 0x4d53d0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d, 0x04}, kC, 2, kS, 41},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.conv == kT ? "__thiscall" : "__cdecl", x.args,
                      x.kind == kP ? "pure" : "stateful", x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == x.conv &&
                  x.r->convention.args == x.args && x.r->impl.kind == x.kind && x.r->compare.mask == 0xffffffffu &&
                  x.r->branches.count == x.marks,
              line);
    }
    const auto F = [](DWORD field, DWORD size) { return ri::Region(kLitFigures + field, size, kLitFigureSize, kLitFigureCount); };
    const ri::Region c6a(kLitFormations + 0x6a, 1, kLitFormationSize, 100);
    const ri::Region f11(kLitFigures + 0x11, 1), f14(kLitFigures + 0x14, 4);
    const ri::Region f4a = F(0x4a, 15); // every figure: it holds the Ours steps' fields
    struct W {
        const ri::Replaced *r;
        std::vector<ri::Region> want;
    };
    const W writes[] = {
        {&zr::kTowerSentryPickTarget, {F(0x24, 4), F(0x38, 1), F(0x80, 1), {kLitBest, 4}, {kLitTileY, 8}, {kLitDy, 8}, c6a, f11, f14, f4a}},
        {&zr::kMissileTargetByPriority, {{kLitBest, 4}, {kLitTileY, 8}, {kLitDy, 8}, c6a, f11, f14, f4a}},
        {&zr::kSoldierNearestEnemy, {{kLitBest, 4}, {kLitDy, 8}, c6a, f11, f14, f4a}},
        {&zr::kCanLaunchMissile, {f11, f14, f4a}},
        {&zr::kCrossCountryDelta, {F(0x52, 6)}},
        {&zr::kCrossCountryAdvanceY, {F(0x4c, 2)}},
        {&zr::kCrossCountryAdvanceX, {F(0x4a, 2)}},
        {&zr::kFigureBusyOrFlag10, {}},
        {&zr::kFigureIsPoseidon, {}},
        {&zr::kGodHostileInPerson, {}},
        {&zr::kFindKind3bNear, {}},
        {&zr::kNextOwnedOfKind, {}},
        {&zr::kApolloCanFightMonster, {c6a}},
        {&zr::kFigureMayAttackMythic, {c6a}},
    };
    bool regions = true;
    for (const W &w : writes) {
        regions = regions && w.r->impl.writeCount == static_cast<int>(w.want.size());
        for (std::size_t k = 0; regions && k < w.want.size(); ++k) {
            const ri::Region &a = w.r->impl.writes[k];
            regions = a.address == w.want[k].address && a.size == w.want[k].size && a.stride == w.want[k].stride &&
                      a.count == w.want[k].count;
        }
    }
    Check(regions, "registrations: the declared writes (the sentry's +0x24 .. +0x27, +0x38, +0x80; 0xdbb834; the "
                   "tile found; |dy| and |dx|; the companies' +0x6a; figure 0's +0x11, +0x14 .. +0x17; every "
                   "figure's +0x4a .. +0x58; the steps' words; five pure)");
    const auto calls = [](const ri::Replaced &r, std::initializer_list<std::pair<const void *, bool>> want) {
        if (r.calls.count != static_cast<int>(want.size())) {
            return false;
        }
        int k = 0;
        for (const auto &w : want) {
            const ri::Callee &c = r.calls.list[k++];
            const bool twice = c.kind == ri::CalleeKind::kTwice;
            if (twice != w.second || (twice ? static_cast<const void *>(c.site) : static_cast<const void *>(c.replaced)) != w.first) {
                return false;
            }
        }
        return true;
    };
    bool callees = calls(zr::kTowerSentryPickTarget, {{&zr::kFigureStatSite, true}, {&zr::kMissileTargetByPriority, false}}) &&
                   calls(zr::kMissileTargetByPriority, {{&zr::kFigureStatSite, true}, {&zr::kCanLaunchMissile, false}}) &&
                   calls(zr::kSoldierNearestEnemy, {{&zr::kFigureStatSite, true}, {&zr::kCanLaunchMissile, false}}) &&
                   calls(zr::kCanLaunchMissile, {{&zr::kCrossCountryInitSite, true}, {&zr::kCrossCountryDelta, false},
                                                 {&zr::kCrossCountryAdvanceY, false}, {&zr::kCrossCountryAdvanceX, false}}) &&
                   zr::kFigureStatSite.address == kLitStat && zr::kCrossCountryInitSite.address == kLitInit &&
                   std::strcmp(zr::kCrossCountryInitSite.name, "cross_country_init") == 0 &&
                   calls(zr::kApolloCanFightMonster, {{&zr::kFigureStatSite, true}, {&zr::kGodSanctuaryGetSite, true},
                                                      {&zr::kGodSanctuaryActiveSite, true}}) &&
                   calls(zr::kFigureMayAttackMythic, {{&zr::kGodsMayFightSite, true}, {&zr::kHeroMonsterCheckSite, true},
                                                      {&zr::kFigureStatSite, true}}) &&
                   zr::kGodSanctuaryGetSite.address == kLitSanctuary && zr::kGodSanctuaryActiveSite.address == kLitWorks &&
                   zr::kGodsMayFightSite.address == kLitGodsFight && zr::kHeroMonsterCheckSite.address == kLitHero;
    const BYTE initBytes[8] = {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8b};
    callees = callees && std::memcmp(zr::kCrossCountryInitSite.expect, initBytes, 8) == 0;
    for (const R &x : regs) {
        if (x.r != &zr::kTowerSentryPickTarget && x.r != &zr::kMissileTargetByPriority &&
            x.r != &zr::kSoldierNearestEnemy && x.r != &zr::kCanLaunchMissile &&
            x.r != &zr::kApolloCanFightMonster && x.r != &zr::kFigureMayAttackMythic) {
            callees = callees && x.r->calls.count == 0;
        }
    }
    Check(callees, "registrations: the callees (figure_stat 0x4e1b20 and cross_country_init 0x4d9980 run twice; "
                   "missile_target_by_priority, can_launch_missile and the three steps ours; figure_stat and the "
                   "four of the gods, heroes and monsters run twice); the eight others call nothing");
    Check(zr::kTargetDistance == kLitBest && zr::kEnemyFormations == kLitEnemies && zr::kGods == kLitGods &&
              zr::kGodSize == 0x34 && zr::kGodsObject == 0xef5dc8 &&
              zr::kApolloObject == 0xef5e74 && zr::kBitfieldsGrid == kLitBitfields && zr::kRingStarts == kLitRingStarts &&
              zr::kRingOffsets == kLitRingOffsets && zr::kFigureRecCrossDestX == 0x4e && zr::kFigureRecCrossDestY == 0x50 &&
              zr::kFigureRecCrossLeftX == 0x52 && zr::kFigureRecCrossLeftY == 0x54 && zr::kFigureRecCrossError == 0x56 &&
              zr::kFigureRecCrossMajor == 0x58 && zr::kFigureRecSentryWait == 0x80 && zr::kFigureRecTargetedBy == 0x84 &&
              zr::kFigureRecFlags10c == 0x10c && zr::kFigureRecByte130 == 0x130 && zr::kFigureRecCursor == 0x164 &&
              zr::kFormationTarget == 0x8c && zr::kWalkY == kLitTileY && zr::kWalkX == kLitTileX &&
              zr::kDistanceY == kLitDy && zr::kDistanceX == kLitDx && zr::kFigureGrid == kLitFigureGrid &&
              zr::kTerrainGrid == kLitTerrain && zr::kMapStartOffset == kLitMapStart && zr::kFigureRecords == kLitFigures,
          "constants: the implementation's addresses and fields are the disassembly's");

    HandCases();
    KindCases();
    for (auto &t : g_marks) { // only the random ones and the table sweep count the marks
        t.clear();
    }
    RandomCases();
    EdgeCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int fi = 0; fi < kFns; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char text[600];
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks[fi], r.branches.count, &none).c_str());
        Check(none, text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
