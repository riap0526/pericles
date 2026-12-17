// Offline test of games/zeus/reimpl/tile_search: the best tile among a kind's offsets (0x4a4560), the best tile of an
// area (0x4a37d0), the two road access wrappers (0x4a3fb0, 0x5b0600) and, with the matched functions, the area's first
// tile off the walls (0x4a3a70, matched/ring_free_tile.inc), against what the disassembly of Zeus.exe 2.1.4.0 says they
// do, on a copy of the game's address range (core::site::g_imageShift) with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are recorded (which, their arguments and this, in order): the tile step 0x418b00 (__thiscall, done here
// as the original does it) and the road access 0x4a3b40 (an answer by its arguments; like the original it writes its
// two dwords only when it answers 1). Hand-written cases with the answer and the memory as literals; random maps
// against a model written from the disassembly: the answer (all of eax), all the memory, the callees' calls, and
// every byte that changed one the registration declares. Every branch mark reached. This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code
// and in the game.
#include "games/zeus/reimpl/tile_search.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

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
constexpr DWORD kLitOffsets = 0x5f1680, kLitRoadStep = 0x5f6d68, kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr DWORD kLitLabels = 0xc4f288, kLitTerrain = 0xcce128, kLitGrid = 0xd26e98, kLitEdge = 0xd404b8;
constexpr DWORD kLitOffset = 0xda2418, kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitStart = 0xda2f80;
constexpr DWORD kLitY = 0xf13940, kLitX = 0xf13944, kLitPreferred = 0xfeb0fc, kLitWalls = 0x1039d10;
constexpr DWORD kLitDistances = 0x1079460, kLitStepFn = 0x418b00, kLitRoadFn = 0x4a3b40, kLitObject = 0x69d980;
constexpr u32 kLitTiles = 228 * 228;

// From 0x60000 to 0x1200000: a tile past the grid reads its building number from the edge grid after it (-32768 ..
// 32767), and the type at that number * 0x118 + 0x92e668 lies in 0x6e668 .. 0x11f2600.
constexpr DWORD kLow = 0x60000, kHigh = 0x1200000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;
char g_debug[200] = ""; // the call Against runs, for the message below

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::printf("     in the call (function, arguments): %s\n", g_debug);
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

std::mt19937 g_rng(20261217u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the callees

struct Call {
    char who;
    int a, b, c;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && c == o.c;
    }
};
std::vector<Call> g_calls;

// 0x418b00 as the original does it: a tile whose terrain has no 0x40 moves by its edge byte (low 3 bits 1: +1, other
// non-zero: -1; 0: +228 when the bits 0x38 are 8, else -228). The this it was given is recorded (1 for the object
// the callers set).
int __thiscall FakeEdgeStep(void *self, int tile)
{
    g_calls.push_back({'e', tile, reinterpret_cast<std::uintptr_t>(self) == kLitObject ? 1 : 0, 0});
    const u32 t = static_cast<u32>(tile);
    if ((Rd<u8>(kLitTerrain + t * 4) & 0x40) != 0) {
        return tile;
    }
    const u8 e = Rd<u8>(kLitEdge + t);
    if ((e & 7) != 0) {
        return (e & 7) == 1 ? tile + 1 : tile - 1;
    }
    return (e & 0x38) == 8 ? tile + 228 : tile - 228;
}

u32 g_salt = 0;
int g_roadMode = 0; // 0 by the arguments, 1 never, 2 always
int __cdecl FakeRoad(int x, int y, int size)
{
    g_calls.push_back({'r', x, y, size});
    u32 h = static_cast<u32>(x) * 0x9e3779b1u ^ (static_cast<u32>(y) + 0x7f4a7c15u) * 0x85ebca6bu ^
            (static_cast<u32>(size) + g_salt) * 0xc2b2ae35u;
    h ^= h >> 15;
    bool yes = h % 3u == 0;
    if (g_roadMode == 1) {
        yes = false;
    }
    else if (g_roadMode == 2) {
        yes = true;
    }
    if (yes) {
        Wr<u32>(kLitY, static_cast<u32>(y) + (h >> 4 & 3u));
        Wr<u32>(kLitX, static_cast<u32>(x) + (h >> 6 & 3u));
    }
    return yes ? 1 : 0;
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {kLitOffsets, 0x5f7700}, // the kinds' offsets and the road access size
    {kLitBuildings, kLitBuildings + 4000 * kLitBuildingSize},
    {kLitLabels - 0x100, kLitLabels + kLitTiles + 0x100},
    {kLitTerrain - 0x400, kLitTerrain + kLitTiles * 4 + 0x400},
    {kLitGrid - 0x200, kLitEdge + kLitTiles + 0x100}, // the building grid and the edge grid
    {0xda2400, 0xda3000},
    {0xf13900, 0xf13a00},
    {0xfeb000, 0xfeb200},
    {kLitWalls - 0x100, kLitWalls + kLitTiles + 0x100},
    {kLitDistances - 0x400, kLitDistances + kLitTiles * 4 + 0x400},
};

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
        if (a >= w.address && a < w.address + w.size) { // each of these regions is one piece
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

enum Fn { kBest, kRing, kRoad4, kRoadTwo, kFree, kFns };
const ri::Replaced *Reg(int f)
{
    switch (f) {
    case kBest: return &zr::kFindBestTile;
    case kRing: return &zr::kRingBestTile;
    case kRoad4: return &zr::kRoadAccess4;
    case kRoadTwo: return &zr::kRoadAccessTwo;
#if defined(ZEUS_MATCHED_TESTS)
    case kFree: return &zr::kRingFreeTile;
#endif
    default: return nullptr;
    }
}
const char *const kNames[kFns] = {"find_best_tile", "ring_best_tile", "road_access_4", "road_access_two",
                                  "ring_free_tile"};

struct Args {
    int a, b, c, d;
};

int Ours(int f, const Args &x)
{
    switch (f) {
    case kBest: return zr::FindBestTile(x.a, x.b, x.c);
    case kRing: return zr::RingBestTile(x.a, x.b, x.c, x.d);
    case kRoad4: return zr::RoadAccess4(x.a, x.b);
    case kRoadTwo: return zr::RoadAccessTwo(x.a, x.b, x.c);
#if defined(ZEUS_MATCHED_TESTS)
    case kFree: return zr::matched::ring_free_tile(x.a, x.b, x.c, x.d);
#endif
    default: return 0;
    }
}

// --- the models, from the disassembly

void *Object()
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(kLitObject));
}

// Which of the ten (or five) preferred labels the tile's label is (11: none).
s32 PreferredPlace(u32 tile, u32 count)
{
    const u32 label = Rd<u8>(kLitLabels + tile);
    for (u32 j = 0; j < count; ++j) {
        if (Rd<u32>(kLitPreferred + j * 8) == label) {
            return static_cast<s32>(j);
        }
    }
    return 11;
}

int ModelBest(int x, int y, int kind)
{
    const u32 start = Rd<u32>(kLitStart);
    const u32 o = start + static_cast<u32>(y) * 228u + static_cast<u32>(x);
    const DWORD table = kLitOffsets + static_cast<u32>(kind) * 96u;
    s32 best = 12;
    u32 bestTile = 0, bestX = 0, bestY = 0;
    for (u32 i = 0; i < 24; ++i) {
        const u32 d = Rd<u32>(table + i * 4);
        if (d == 0) {
            break;
        }
        u32 t = d + o;
        const s16 id = Rd<s16>(kLitGrid + t * 2);
        if (id != 0) {
            const u16 type = Rd<u16>(kLitBuildings + static_cast<u32>(id) * kLitBuildingSize + 0x10);
            if (type == 0x7b) {
                continue;
            }
            if (type == 0x76 || type == 0x7e) {
                t = static_cast<u32>(FakeEdgeStep(Object(), static_cast<int>(t)));
            }
        }
        const u32 terrain = Rd<u32>(kLitTerrain + t * 4);
        if ((terrain & 0x40) == 0 || (terrain & 4) != 0 || Rd<s32>(kLitDistances + t * 4) <= 0) {
            continue;
        }
        const s32 place = PreferredPlace(t, 10);
        if (place < best) {
            best = place;
            bestTile = t;
            const s32 rel = static_cast<s32>(t - Rd<u32>(kLitStart));
            bestX = static_cast<u32>(rel % 228);
            bestY = static_cast<u32>(rel / 228);
        }
    }
    if (best < 12) {
        Wr<u32>(kLitY, bestY);
        Wr<u32>(kLitX, bestX);
        return static_cast<int>(bestTile + 1);
    }
    s32 smallest = 100000;
    s32 kept = -1;
    u32 col = 0, row = 0;
    for (u32 i = 0; i < 24; ++i) {
        const u32 d = Rd<u32>(table + i * 4);
        if (d == 0) {
            break;
        }
        const u32 t = d + o;
        const s32 dist = Rd<s32>(kLitDistances + t * 4);
        if (dist > 0 && dist < smallest) {
            smallest = dist;
            kept = static_cast<s32>(t);
            const s32 rel = static_cast<s32>(t - Rd<u32>(kLitStart));
            col = static_cast<u32>(rel % 228);
            row = static_cast<u32>(rel / 228);
        }
    }
    if (kept < 0) {
        return 0;
    }
    Wr<u32>(kLitX, col);
    Wr<u32>(kLitY, row);
    return kept + 1;
}

struct Area {
    s32 x0, y0, x1, y1;
};
Area AreaOf(int x, int y, int size, int r)
{
    Area a{static_cast<s32>(static_cast<u32>(x) - static_cast<u32>(r)),
           static_cast<s32>(static_cast<u32>(y) - static_cast<u32>(r)),
           static_cast<s32>(static_cast<u32>(x) + static_cast<u32>(size) + static_cast<u32>(r) - 1u),
           static_cast<s32>(static_cast<u32>(y) + static_cast<u32>(size) + static_cast<u32>(r) - 1u)};
    a.x0 = a.x0 < 0 ? 0 : a.x0;
    a.y0 = a.y0 < 0 ? 0 : a.y0;
    const s32 w = Rd<s32>(kLitWidth), h = Rd<s32>(kLitHeight);
    a.x1 = a.x1 >= w ? w - 1 : a.x1;
    a.y1 = a.y1 >= h ? h - 1 : a.y1;
    return a;
}

int ModelRing(int x, int y, int size, int r)
{
    const Area a = AreaOf(x, y, size, r);
    const u32 rowStart = Rd<u32>(kLitStart) + static_cast<u32>(a.y0) * 228u + static_cast<u32>(a.x0);
    Wr<s32>(kLitY, a.y0);
    Wr<u32>(kLitOffset, rowStart);
    if (a.y0 > a.y1) {
        return 0;
    }
    s32 best = 12;
    u32 bestTile = 0, bestX = 0, bestY = 0;
    u32 tile = rowStart;
    for (s32 row = a.y0; row <= a.y1; ++row) {
        Wr<s32>(kLitX, a.x0);
        for (s32 col = a.x0; col <= a.x1; ++col) {
            u32 t = tile;
            const s16 id = Rd<s16>(kLitGrid + t * 2);
            if (id != 0) {
                const u16 type = Rd<u16>(kLitBuildings + static_cast<u32>(id) * kLitBuildingSize + 0x10);
                if (type == 0x76 || type == 0x7e) {
                    t = static_cast<u32>(FakeEdgeStep(Object(), static_cast<int>(t)));
                }
            }
            if ((Rd<u32>(kLitTerrain + t * 4) & 0x44) == 0x40) {
                const s32 place = PreferredPlace(t, 5);
                if (place < best) {
                    best = place;
                    bestTile = t;
                    const s32 rel = static_cast<s32>(t - Rd<u32>(kLitStart));
                    bestX = static_cast<u32>(rel % 228);
                    bestY = static_cast<u32>(rel / 228);
                }
            }
            ++tile;
            Wr<s32>(kLitY, row);
            Wr<u32>(kLitOffset, tile);
            Wr<s32>(kLitX, col + 1);
        }
        tile += static_cast<u32>(a.x0 - a.x1 + 227);
        Wr<s32>(kLitY, row + 1);
        Wr<u32>(kLitOffset, tile);
    }
    if (best >= 12) {
        return 0;
    }
    Wr<u32>(kLitY, bestY);
    Wr<u32>(kLitX, bestX);
    Wr<u32>(kLitOffset, bestTile);
    return 1;
}

int ModelFree(int x, int y, int size, int r)
{
    const Area a = AreaOf(x, y, size, r);
    u32 tile = Rd<u32>(kLitStart) + static_cast<u32>(a.y0) * 228u + static_cast<u32>(a.x0);
    Wr<s32>(kLitY, a.y0);
    Wr<u32>(kLitOffset, tile);
    for (s32 row = a.y0; row <= a.y1; ++row) {
        Wr<s32>(kLitX, a.x0);
        for (s32 col = a.x0; col <= a.x1; ++col) {
            if (Rd<u8>(kLitWalls + tile) == 0) {
                return 1;
            }
            ++tile;
            Wr<s32>(kLitX, col + 1);
            Wr<u32>(kLitOffset, tile);
        }
        tile += static_cast<u32>(227 - (a.x1 - a.x0));
        Wr<s32>(kLitY, row + 1);
        Wr<u32>(kLitOffset, tile);
    }
    return 0;
}

int ModelRoadTwo(int x, int y, int direction)
{
    if (FakeRoad(x, y, Rd<s32>(kLitRoadStep)) != 0) {
        return 1;
    }
    const s32 s = Rd<s32>(kLitRoadStep);
    int second;
    if (direction == 0) {
        second = FakeRoad(x, static_cast<int>(static_cast<u32>(y) + static_cast<u32>(s)), s);
    }
    else if (direction == 1) {
        second = FakeRoad(static_cast<int>(static_cast<u32>(x) + static_cast<u32>(s)), y, s);
    }
    else {
        return 0;
    }
    return second != 0 ? 1 : 0;
}

int Model(int f, const Args &x)
{
    switch (f) {
    case kBest: return ModelBest(x.a, x.b, x.c);
    case kRing: return ModelRing(x.a, x.b, x.c, x.d);
    case kRoad4: return FakeRoad(x.a, x.b, 4);
    case kRoadTwo: return ModelRoadTwo(x.a, x.b, x.c);
    default: return ModelFree(x.a, x.b, x.c, x.d);
    }
}

// --- one call against the model

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

// Ours on the current memory; the answer, and the marks counted when asked.
int RunOurs(int f, const Args &x, bool count)
{
    const ri::Replaced &reg = *Reg(f);
    ri::BranchProbe probe(reg.branches.count);
    const int r = Ours(f, x);
    if (count) {
        std::vector<long> &t = g_marks[f];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
    }
    g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    return r;
}

// Model and ours from the same memory: the answers, the memory after and the callees' calls must be the same, and
// ours must change only declared bytes.
bool Against(int f, const Args &x, bool quiet = false)
{
    std::snprintf(g_debug, sizeof g_debug, "%d (%d, %d, %d, %d)", f, x.a, x.b, x.c, x.d);
    const std::vector<u8> before = Save();
    g_calls.clear();
    const int want = Model(f, x);
    const std::vector<u8> wantMemory = Save();
    const std::vector<Call> wantCalls = g_calls;
    Load(before);
    g_calls.clear();
    const int got = RunOurs(f, x, true);
    const std::vector<u8> gotMemory = Save();
    const DWORD differs = Differs(wantMemory, gotMemory, nullptr);
    const DWORD undeclared = Differs(before, gotMemory, Reg(f));
    const bool ok = got == want && differs == 0 && undeclared == 0 && g_calls == wantCalls;
    ++g_compared;
    if (!ok) {
        ++g_wrong;
        if (!quiet && g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d, %d): ours %d, model %d; memory differs at 0x%lx; undeclared 0x%lx; calls "
                        "%zu / %zu%s\n",
                        kNames[f], x.a, x.b, x.c, x.d, got, want, static_cast<unsigned long>(differs),
                        static_cast<unsigned long>(undeclared), g_calls.size(), wantCalls.size(),
                        g_calls == wantCalls ? "" : " (not the same)");
        }
    }
    Load(before);
    return ok;
}

// --- the states

constexpr u32 kFullKind = 200; // rewritten with 24 offsets, none 0

void RandomState(int width, int height, u32 start)
{
    Wr<s32>(kLitWidth, width);
    Wr<s32>(kLitHeight, height);
    Wr<u32>(kLitStart, start);
    Wr<s32>(kLitRoadStep, 5);
    for (u32 i = 0; i < 4000; ++i) {
        Wr<s16>(kLitBuildings + i * kLitBuildingSize + 0x10,
                static_cast<s16>(Pick({0x76, 0x7e, 0x7b, Rnd(0, 0x90), Rnd(0, 0x90), Rnd(-32768, 32767)})));
    }
    const int roads = Rnd(1, 8);
    for (u32 t = 0; t < kLitTiles; ++t) {
        Wr<s16>(kLitGrid + t * 2, static_cast<s16>(Rnd(0, 4) ? 0 : (Rnd(0, 9) ? Rnd(1, 3999) : Rnd(-3, 0))));
        u32 bits = static_cast<u32>(g_rng()) & ~0x44u;
        if (Rnd(1, 8) <= roads) {
            bits |= 0x40u;
        }
        if (Rnd(0, 4) == 0) {
            bits |= 4u;
        }
        Wr<u32>(kLitTerrain + t * 4, bits);
        Wr<u8>(kLitEdge + t, static_cast<u8>(g_rng()));
        Wr<s32>(kLitDistances + t * 4, Rnd(0, 2) ? 0 : Pick({Rnd(1, 40), Rnd(1, 40), Rnd(-5, 0), Rnd(1, 200000)}));
        Wr<u8>(kLitLabels + t, static_cast<u8>(Rnd(0, 3) ? Rnd(0, 12) : Rnd(0, 255)));
        Wr<u8>(kLitWalls + t, static_cast<u8>(Rnd(0, 9) ? Rnd(1, 255) : 0));
    }
    for (u32 k = 0; k < 10; ++k) {
        Wr<s32>(kLitPreferred + k * 8, Rnd(0, 4) ? Rnd(0, 12) : static_cast<s32>(g_rng()));
    }
    // The kinds 0 .. 40: up to 24 small offsets, a 0 somewhere (kind 0 empty); kind kFullKind with no 0.
    for (u32 kind = 0; kind <= kFullKind; ++kind) {
        const int n = kind == 0 ? 0 : (kind == kFullKind ? 24 : Rnd(1, 23));
        for (int i = 0; i < 24; ++i) {
            s32 d = Rnd(-3, 3) * 228 + Rnd(-3, 3);
            if (d == 0) {
                d = 1;
            }
            Wr<s32>(kLitOffsets + kind * 96 + static_cast<u32>(i) * 4, i < n ? d : 0);
        }
    }
    Wr<u32>(kLitY, g_rng());
    Wr<u32>(kLitX, g_rng());
    Wr<u32>(kLitOffset, g_rng());
}

// A place 4 .. 220 tiles in mostly (the kinds' offsets reach 3 tiles and a step one more, inside this copy), now and
// then on the map's side.
int Coordinate()
{
    return Rnd(0, 9) ? Rnd(4, 220) : Pick({0, 1, 225, 226, Rnd(0, 3)});
}

Args AreaArgs(int width, int height)
{
    Args x{Coordinate(), Coordinate(), Rnd(0, 15) ? Rnd(1, 6) : Rnd(-3, 0), Rnd(0, 15) ? Rnd(0, 8) : Rnd(9, 120)};
    if (Rnd(0, 15) == 0) { // past the map's side: no column, or no row
        if (Rnd(0, 1)) {
            x.a = width + Rnd(0, 4) + x.d;
        }
        else {
            x.b = height + Rnd(0, 4) + x.d;
        }
    }
    return x;
}

void RandomCases()
{
    for (int e = 0; e < 8; ++e) {
        const int width = Pick({226, 226, Rnd(20, 226)}), height = Pick({226, 226, Rnd(20, 226)});
        RandomState(width, height, Pick({229, 229, 229, Rnd(0, 700)}));
        g_salt = static_cast<u32>(e);
        for (int i = 0; i < 150; ++i) {
            const int x = Coordinate(), y = Coordinate();
            const int kind = Pick({Rnd(0, 40), Rnd(1, 40), static_cast<int>(kFullKind), 0});
            Against(kBest, Args{x, y, kind, 0});
            Against(kRing, AreaArgs(width, height));
            g_roadMode = Pick({0, 0, 0, 1, 2});
            Against(kRoad4, Args{Rnd(-3, 230), Rnd(-3, 230), 0, 0});
            Against(kRoadTwo, Args{Rnd(-3, 230), Rnd(-3, 230), Pick({0, 1, 0, 1, Rnd(2, 7), Rnd(-2, -1)}), 0});
            g_roadMode = 0;
#if defined(ZEUS_MATCHED_TESTS)
            Against(kFree, AreaArgs(width, height));
#endif
        }
    }
}

// --- hand-written cases

std::vector<u8> g_clean;

// An empty map of 226 x 226 at start 229: no buildings, no terrain bits, no distances, no labels, walls everywhere,
// the preferred labels 1 .. 10, the three dwords at 0x77.
void EmptyState()
{
    Load(g_clean);
    Wr<s32>(kLitWidth, 226);
    Wr<s32>(kLitHeight, 226);
    Wr<u32>(kLitStart, 229);
    Wr<s32>(kLitRoadStep, 5);
    for (u32 t = 0; t < kLitTiles; ++t) {
        Wr<u8>(kLitWalls + t, 1);
    }
    for (u32 k = 0; k < 10; ++k) {
        Wr<s32>(kLitPreferred + k * 8, static_cast<s32>(k + 1));
    }
    Wr<u32>(kLitY, 0x77);
    Wr<u32>(kLitX, 0x77);
    Wr<u32>(kLitOffset, 0x77);
}

void BestCases()
{
    // Kind 3: offsets +1, +228, -1. Place (10, 20): o = 229 + 20 * 228 + 10 = 4799.
    EmptyState();
    Wr<s32>(kLitOffsets + 3 * 96 + 0, 1);
    Wr<s32>(kLitOffsets + 3 * 96 + 4, 228);
    Wr<s32>(kLitOffsets + 3 * 96 + 8, -1);
    // 4800 a road with label 5 (place 4), 5027 a road with label 2 (place 1): the second wins.
    for (u32 t : {4800u, 5027u}) {
        Wr<u32>(kLitTerrain + t * 4, 0x40);
        Wr<s32>(kLitDistances + t * 4, 6);
    }
    Wr<u8>(kLitLabels + 4800, 5);
    Wr<u8>(kLitLabels + 5027, 2);
    g_calls.clear();
    int r = zr::FindBestTile(10, 20, 3);
    // 5027 - 229 = 4798: row 21, column 10.
    Check(r == 5028 && Rd<u32>(kLitY) == 21 && Rd<u32>(kLitX) == 10 && g_calls.empty(),
          "find_best_tile: the better preferred label wins (tile 5027 + 1, row 21, column 10)");
    // The same with a building of type 0x7e on 5027 (no longer a road) whose edge byte steps it +1 (to 5028, terrain 0):
    // 4800 wins.
    Wr<s16>(kLitGrid + 5027 * 2, 9);
    Wr<u16>(kLitBuildings + 9 * kLitBuildingSize + 0x10, 0x7e);
    Wr<u8>(kLitEdge + 5027, 1);
    Wr<u32>(kLitTerrain + 5027 * 4, 0); // no 0x40 there: 0x418b00 steps it (to 5028, nothing)
    g_calls.clear();
    r = zr::FindBestTile(10, 20, 3);
    Check(r == 4801 && Rd<u32>(kLitY) == 20 && Rd<u32>(kLitX) == 11 && g_calls.size() == 1 && g_calls[0].a == 5027 &&
              g_calls[0].b == 1,
          "find_best_tile: a building of type 0x7e is looked at one step away (0x418b00 with this 0x69d980)");
    // No road at all: the smallest distance above 0 of the offsets (4800: 6, 5027: 6, 4798: 2): 4798.
    EmptyState();
    Wr<s32>(kLitOffsets + 3 * 96 + 0, 1);
    Wr<s32>(kLitOffsets + 3 * 96 + 4, 228);
    Wr<s32>(kLitOffsets + 3 * 96 + 8, -1);
    Wr<s32>(kLitDistances + 4800 * 4, 6);
    Wr<s32>(kLitDistances + 5027 * 4, 6);
    Wr<s32>(kLitDistances + 4798 * 4, 2);
    r = zr::FindBestTile(10, 20, 3);
    Check(r == 4799 && Rd<u32>(kLitY) == 20 && Rd<u32>(kLitX) == 9,
          "find_best_tile: no road: the smallest distance above 0 (tile 4798 + 1, row 20, column 9)");
    // Nothing: 0, the two dwords untouched.
    EmptyState();
    r = zr::FindBestTile(10, 20, 3);
    Check(r == 0 && Rd<u32>(kLitY) == 0x77 && Rd<u32>(kLitX) == 0x77, "find_best_tile: nothing: 0, nothing written");
    // The tile kept below 0: start 0, place (0, 0), offsets 229 (distance 9) and -5 (distance 3, the dword 20 bytes
    // before the table): 0 and nothing written, although 229 was kept first.
    EmptyState();
    Wr<u32>(kLitStart, 0);
    Wr<s32>(kLitOffsets + 3 * 96 + 0, 229);
    Wr<s32>(kLitOffsets + 3 * 96 + 4, -5);
    Wr<s32>(kLitDistances + 229 * 4, 9);
    Wr<s32>(kLitDistances - 20, 3);
    r = zr::FindBestTile(0, 0, 3);
    Check(r == 0 && Rd<u32>(kLitY) == 0x77 && Rd<u32>(kLitX) == 0x77,
          "find_best_tile: a winning tile below 0 in the second pass: 0, nothing written");
    Check(Against(kBest, Args{0, 0, 3, 0}), "find_best_tile: the same against the model");
}

void RingCases()
{
    // Area of (10, 20), size 1, ring 1: columns 9 .. 11, rows 19 .. 21. One road at (11, 20) with label 3 (place 2).
    EmptyState();
    const u32 t = 229 + 20 * 228 + 11;
    Wr<u32>(kLitTerrain + t * 4, 0x40);
    Wr<u8>(kLitLabels + t, 3);
    int r = zr::RingBestTile(10, 20, 1, 1);
    Check(r == 1 && Rd<u32>(kLitY) == 20 && Rd<u32>(kLitX) == 11 && Rd<u32>(kLitOffset) == t,
          "ring_best_tile: the one road with a preferred label (row 20, column 11, its tile)");
    // None: the three where the scan ended: row 22, column 12 (the last row's), tile after the last row.
    EmptyState();
    r = zr::RingBestTile(10, 20, 1, 1);
    const u32 end = 229 + 21 * 228 + 12 + (9 - 11 + 227);
    Check(r == 0 && Rd<u32>(kLitY) == 22 && Rd<u32>(kLitX) == 12 && Rd<u32>(kLitOffset) == end,
          "ring_best_tile: none: 0, the scan's row 22, column 12 and the tile after the last row");
    // No row (y past the map): 0, the row and the tile written, the column not.
    EmptyState();
    r = zr::RingBestTile(10, 230, 1, 1);
    Check(r == 0 && Rd<u32>(kLitY) == 229 && Rd<u32>(kLitX) == 0x77 && Rd<u32>(kLitOffset) == 229 + 229 * 228 + 9,
          "ring_best_tile: no row: 0, the row and tile written, not the column");
}

void RoadCases()
{
    EmptyState();
    g_roadMode = 2;
    g_calls.clear();
    int r = zr::RoadAccess4(30, 40);
    Check(r == 1 && g_calls.size() == 1 && g_calls[0] == Call{'r', 30, 40, 4},
          "road_access_4: the road access function with (30, 40, 4), its answer");
    g_roadMode = 1;
    g_calls.clear();
    r = zr::RoadAccessTwo(30, 40, 0);
    Check(r == 0 && g_calls.size() == 2 && g_calls[0] == Call{'r', 30, 40, 5} && g_calls[1] == Call{'r', 30, 45, 5},
          "road_access_two: direction 0 asks (30, 40, 5), then (30, 45, 5)");
    g_calls.clear();
    r = zr::RoadAccessTwo(30, 40, 1);
    Check(r == 0 && g_calls.size() == 2 && g_calls[1] == Call{'r', 35, 40, 5},
          "road_access_two: direction 1 asks (35, 40, 5) the second time");
    g_calls.clear();
    r = zr::RoadAccessTwo(30, 40, 2);
    Check(r == 0 && g_calls.size() == 1, "road_access_two: another direction asks once");
    g_roadMode = 2;
    g_calls.clear();
    r = zr::RoadAccessTwo(30, 40, 2);
    Check(r == 1 && g_calls.size() == 1, "road_access_two: the first answer 1: 1");
    g_roadMode = 0;
}

#if defined(ZEUS_MATCHED_TESTS)
void FreeCases()
{
    EmptyState();
    const u32 t = 229 + 21 * 228 + 9;
    Wr<u8>(kLitWalls + t, 0);
    int r = zr::matched::ring_free_tile(10, 20, 1, 1);
    Check(r == 1 && Rd<u32>(kLitY) == 21 && Rd<u32>(kLitX) == 9 && Rd<u32>(kLitOffset) == t,
          "ring_free_tile: the first tile off the walls (row 21, column 9, its tile)");
    EmptyState();
    r = zr::matched::ring_free_tile(10, 230, 1, 1);
    Check(r == 0 && Rd<u32>(kLitY) == 229 && Rd<u32>(kLitX) == 0x77, "ring_free_tile: no row: 0, no column written");
}
#endif

std::string Unreached(const std::vector<long> &t, int n)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (static_cast<std::size_t>(k) >= t.size() || t[static_cast<std::size_t>(k)] == 0) {
            s += " " + std::to_string(k);
        }
    }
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
    WriteJump(kLitStepFn, reinterpret_cast<const void *>(&FakeEdgeStep));
    WriteJump(kLitRoadFn, reinterpret_cast<const void *>(&FakeRoad));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    g_clean = Save();

    // The registrations, as the disassembly gives them.
    struct R {
        int f;
        DWORD address;
        BYTE bytes[8];
        int args;
        int marks;
    };
    const R regs[] = {
        {kBest, 0x4a4560, {0x83, 0xec, 0x14, 0x8b, 0x4c, 0x24, 0x1c, 0x53}, 3, 36},
        {kRing, 0x4a37d0, {0x83, 0xec, 0x14, 0x8b, 0x54, 0x24, 0x20, 0x8b}, 4, 32},
        {kRoad4, 0x4a3fb0, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04}, 2, 0},
        {kRoadTwo, 0x5b0600, {0xa1, 0x68, 0x6d, 0x5f, 0x00, 0x56, 0x8b, 0x74}, 3, 8},
#if defined(ZEUS_MATCHED_TESTS)
        {kFree, 0x4a3a70, {0x8b, 0x54, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x10}, 4, 0},
#endif
    };
    for (const R &x : regs) {
        const ri::Replaced &r = *Reg(x.f);
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, stateful, the whole eax, %d marks",
                      kNames[x.f], static_cast<unsigned long>(x.address), x.args, x.marks);
        Check(std::strcmp(r.name, kNames[x.f]) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == ri::Conv::kCdecl && r.convention.args == x.args &&
                  r.impl.kind == ri::Kind::kStateful && r.compare.mask == 0xffffffffu && r.branches.count == x.marks,
              line);
    }
    const auto region = [](const ri::Replaced &r, int k, DWORD a, DWORD size) {
        return k < r.impl.writeCount && r.impl.writes[k].address == a && r.impl.writes[k].size == size &&
               r.impl.writes[k].count <= 1;
    };
    bool regions = zr::kFindBestTile.impl.writeCount == 1 && region(zr::kFindBestTile, 0, kLitY, 8) &&
                   zr::kRingBestTile.impl.writeCount == 2 && region(zr::kRingBestTile, 0, kLitY, 8) &&
                   region(zr::kRingBestTile, 1, kLitOffset, 4) && zr::kRoadAccess4.impl.writeCount == 1 &&
                   region(zr::kRoadAccess4, 0, kLitY, 8) && zr::kRoadAccessTwo.impl.writeCount == 1 &&
                   region(zr::kRoadAccessTwo, 0, kLitY, 8);
#if defined(ZEUS_MATCHED_TESTS)
    regions = regions && zr::kRingFreeTile.impl.writeCount == 2 && region(zr::kRingFreeTile, 0, kLitY, 8) &&
              region(zr::kRingFreeTile, 1, kLitOffset, 4) && zr::kRingFreeTile.calls.count == 0;
#endif
    Check(regions, "registrations: 0xf13940 + 8 for all; 0xda2418 for the two area searches");
    const bool calls = zr::kFindBestTile.calls.count == 1 && zr::kFindBestTile.calls.list[0].kind == ri::CalleeKind::kTwice &&
                       zr::kFindBestTile.calls.list[0].site == &zr::kEdgeStepSite &&
                       zr::kRingBestTile.calls.count == 1 && zr::kRingBestTile.calls.list[0].kind == ri::CalleeKind::kTwice &&
                       zr::kRingBestTile.calls.list[0].site == &zr::kEdgeStepSite &&
                       zr::kRoadAccess4.calls.count == 1 && zr::kRoadAccess4.calls.list[0].kind == ri::CalleeKind::kTwice &&
                       zr::kRoadAccess4.calls.list[0].site == &zr::kRoadAccessSite &&
                       zr::kRoadAccessTwo.calls.count == 1 &&
                       zr::kRoadAccessTwo.calls.list[0].kind == ri::CalleeKind::kTwice &&
                       zr::kRoadAccessTwo.calls.list[0].site == &zr::kRoadAccessSite;
    Check(calls, "registrations: the callees run twice (the tile step 0x418b00; the road access 0x4a3b40)");
    const BYTE stepBytes[8] = {0x8b, 0x44, 0x24, 0x04, 0xf6, 0x04, 0x85, 0x28};
    Check(zr::kEdgeStepSite.address == kLitStepFn && std::strcmp(zr::kEdgeStepSite.name, "edge_step_418b00") == 0 &&
              std::memcmp(zr::kEdgeStepSite.expect, stepBytes, 8) == 0 && zr::kRoadAccessSite.address == kLitRoadFn,
          "sites: edge_step_418b00 0x418b00, map_has_road_access 0x4a3b40");
    Check(zr::kTileSearchOffsets == kLitOffsets && zr::kPreferredRegions == kLitPreferred &&
              zr::kRoadAccessStep == kLitRoadStep && zr::kEdgeStepObject == kLitObject && zr::kTypeStepA == 0x76 &&
              zr::kTypeStepB == 0x7e && zr::kTypeSkipped == 0x7b,
          "constants: the implementation's addresses and types are the disassembly's");

    BestCases();
    RingCases();
    RoadCases();
#if defined(ZEUS_MATCHED_TESTS)
    FreeCases();
#endif
    for (auto &t : g_marks) { // only the random ones count the marks
        t.clear();
    }
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced *r = Reg(f);
        if (!r) {
            continue;
        }
        char text[400];
        const std::string unreached = Unreached(g_marks[f], r->branches.count);
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r->name,
                      r->branches.count, unreached.c_str());
        Check(unreached == " none", text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
