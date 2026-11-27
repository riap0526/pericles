// Offline test of games/zeus/reimpl/desirability_rect and routing_path: the rectangle desirability spread and the two
// route walks against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range
// (core::site::g_imageShift) with fake original callees (no game, no DLL).
//
// The copy is one block of executable memory from below the ring function (0x493700) to past the route buffer, so that
// our code's calls through the game's addresses reach a jump the test writes there: 0x493700 jumps to a fake ring
// function (it records every call and adds the value to the ring as the disassembly says), 0x58cff0 to a fake general
// direction function (it records every call and returns the real one's answer with other bits above the low byte, or
// an answer the case forces). The test places its data at addresses it writes as literals (not the implementation's
// constants). The rectangle: the ring calls (count, order, every argument) against a model written a second way (the
// value of ring k from a closed form); the rectangles at the corners the callers can give stay inside the declared
// bytes, one tile further does not. The walks: hand-written cases with the result, the buffer, the path and every
// direction call as literals; random grids (from a breadth-first search, and noise with ties, zeros, negative
// distances and terrain bits) against a model written a second way (in tile coordinates); the whole memory after each
// call compared with what the model says, and every byte that changed must be one the registration declares; the water
// walk's result must not depend on the direction function's answer. Every branch mark reached. This checks our code
// against our reading of the original; that it is the same as the original is shown in the game (the comparison and
// the range audit of core/reimpl).
#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/desirability_rect.h"
#include "games/zeus/reimpl/routing_path.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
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
using u32 = std::uint32_t;
using s32 = std::int32_t;
using s8 = std::int8_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them (0x4937b0, 0x493700, 0x58bc80, 0x58dce0), written here again on
// purpose.
constexpr DWORD kLitRing = 0x493700, kLitDirection = 0x58cff0;
constexpr DWORD kLitDesirability = 0xc9b4e8, kLitMapStart = 0xda2f80, kLitTable = 0x64324c;
constexpr DWORD kLitDistance = 0x1079460, kLitTerrain = 0xcce128, kLitRandomGrid = 0xca7ff8, kLitRandom = 0xf137d4;
constexpr DWORD kLitDest = 0x102d1f4, kLitBuffer = 0x10df0c8, kLitPaths = 0xe7aec8;
constexpr s32 kStart = 229; // the map's start offset in the game's saved games (226 x 226 tiles, border 2)
constexpr s32 kTable[8] = {-228, -227, 1, 229, 228, 227, -1, -229}; // the exe's table at 0x64324c
constexpr int kDx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr int kDy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// The copy of the game's range.
constexpr DWORD kLow = 0x493000;
constexpr DWORD kHigh = 0x10e0000;
constexpr std::size_t kSize = kHigh - kLow;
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
s32 &Dword(DWORD address)
{
    return *reinterpret_cast<s32 *>(Mem(address));
}

// --- the fakes of the original callees

struct RingCall {
    int x0, y0, x1, y1, value;
    bool operator==(const RingCall &o) const
    {
        return x0 == o.x0 && y0 == o.y0 && x1 == o.x1 && y1 == o.y1 && value == o.value;
    }
};
std::vector<RingCall> g_ringCalls;

// 0x493700 as its disassembly reads: rows y0 - 1 .. y1 + 1, columns x0 - 1 .. x1 + 1, the tiles on the border; each
// byte (signed) plus the value, above 100 stored as 100, below -100 as -100. No map edge check.
void RingModel(int x0, int y0, int x1, int y1, int value)
{
    const s32 start = Dword(kLitMapStart);
    for (s32 row = y0 - 1; row <= y1 + 1; ++row) {
        for (s32 col = x0 - 1; col <= x1 + 1; ++col) {
            if (row != y0 - 1 && row != y1 + 1 && col != x0 - 1 && col != x1 + 1) {
                continue;
            }
            u8 &b = *Mem(kLitDesirability + static_cast<u32>(start + row * 228 + col));
            // added in 32 bits, then the signed comparisons
            const s32 v = static_cast<s32>(static_cast<u32>(static_cast<s32>(static_cast<s8>(b))) + static_cast<u32>(value));
            b = static_cast<u8>(v > 100 ? 100 : v < -100 ? -100 : v);
        }
    }
}

int __cdecl FakeRing(int x0, int y0, int x1, int y1, int value)
{
    g_ringCalls.push_back({x0, y0, x1, y1, value});
    RingModel(x0, y0, x1, y1, value);
    return 0x13572468;
}

struct DirCall {
    int x1, y1, x2, y2;
    bool operator==(const DirCall &o) const
    {
        return x1 == o.x1 && y1 == o.y1 && x2 == o.x2 && y2 == o.y2;
    }
};
std::vector<DirCall> g_dirCalls;
int g_forceDirection = -1; // 0 .. 8: the low byte every call returns; -1: the real answer
u32 g_directionHigh = 0x5a5a5a00u;

// What the fake returns for these arguments (the model asks the same).
int DirectionAnswer(int x1, int y1, int x2, int y2)
{
    ri::BranchCounters *saved = ri::t_branches; // the real function's marks are not the walk's
    ri::t_branches = nullptr;
    const int real = zr::CalcGeneralDirection(x1, y1, x2, y2);
    ri::t_branches = saved;
    const u32 low = g_forceDirection >= 0 ? static_cast<u32>(g_forceDirection) : (static_cast<u32>(real) & 0xffu);
    return static_cast<int>(((g_directionHigh ^ (static_cast<u32>(x1 * 7 + y2) << 8)) & 0xffffff00u) | low);
}

int __cdecl FakeDirection(int x1, int y1, int x2, int y2)
{
    g_dirCalls.push_back({x1, y1, x2, y2});
    return DirectionAnswer(x1, y1, x2, y2);
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory

void ClearData()
{
    // Everything from the desirability grid's declared start to the end, the jumps (below) kept.
    std::memset(Mem(kLitDesirability - 0x10000), 0, kHigh - (kLitDesirability - 0x10000));
    Dword(kLitMapStart) = kStart;
    for (int d = 0; d < 8; ++d) {
        Dword(kLitTable + 4u * d) = kTable[d];
    }
}

std::vector<u8> Snapshot()
{
    return std::vector<u8>(g_memory, g_memory + kSize);
}

// Every byte that changed between before and now lies in one of the registration's regions.
bool OnlyDeclared(const std::vector<u8> &before, const ri::Replaced &reg, long *outside)
{
    *outside = 0;
    for (std::size_t i = 0; i < kSize; ++i) {
        if (i % 4096 == 0 && std::memcmp(&before[i], g_memory + i, 4096) == 0) {
            i += 4095; // a page with no change
            continue;
        }
        if (before[i] == g_memory[i]) {
            continue;
        }
        const DWORD a = kLow + static_cast<DWORD>(i);
        bool in = false;
        for (int r = 0; r < reg.impl.writeCount && !in; ++r) {
            const ri::Region &w = reg.impl.writes[r];
            if (a >= w.address && a < w.address + w.stride * w.count) {
                in = (a - w.address) % w.stride < w.size;
            }
        }
        if (!in) {
            ++*outside;
        }
    }
    return *outside == 0;
}

std::string Unreached(const std::vector<long> &total, int n, bool *none)
{
    std::string s;
    *none = true;
    for (int k = 0; k < n; ++k) {
        if (k >= static_cast<int>(total.size()) || total[k] == 0) {
            s += " " + std::to_string(k);
            *none = false;
        }
    }
    return s.empty() ? " none" : s;
}

void AddMarks(const ri::BranchProbe &probe, int n, std::vector<long> &total, bool *outOfRange)
{
    total.resize(static_cast<std::size_t>(n), 0);
    for (int k = 0; k < n; ++k) {
        total[k] += probe.Count(k);
    }
    *outOfRange = *outOfRange || probe.OutOfRange() != 0;
}

// --- the rectangle

// The ring calls 0x4937b0 makes, written a second way: ring k gets the value plus step times the number of changes
// before it, which is k when every is 1 or less (the counter, starting at 1, reaches it after every ring), else
// (k + 1) / every (the first change after ring every - 2, then one every every rings).
std::vector<RingCall> ExpectRect(int x0, int y0, int x1, int y1, int value, int every, int step, int range)
{
    std::vector<RingCall> v;
    const int n = range > 6 ? 6 : range;
    for (int k = 0; k < n; ++k) {
        const u32 changes = every <= 1 ? static_cast<u32>(k) : static_cast<u32>((k + 1) / every);
        const u32 val = static_cast<u32>(value) + static_cast<u32>(step) * changes;
        v.push_back({x0 - k, y0 - k, x1 + k, y1 + k, static_cast<int>(val)});
    }
    return v;
}

struct RectCase {
    const char *what;
    int x0, y0, x1, y1, value, every, step, range;
};

const RectCase kRect[] = {
    {"range 0: no ring", 50, 50, 52, 52, 20, 1, -2, 0},
    {"range -3: no ring", 50, 50, 52, 52, 20, 1, -2, -3},
    {"range 0x80000000: no ring (signed)", 50, 50, 52, 52, 20, 1, -2, static_cast<int>(0x80000000u)},
    {"range 1, every 1", 80, 90, 80, 90, 12, 1, -3, 1},
    {"range 4, every 1: every ring changes the value", 80, 90, 83, 92, 12, 1, -3, 4},
    {"range 6, every 2: changes after rings 0, 2, 4 (the counter starts at 1)", 100, 100, 103, 103, 20, 2, -4, 6},
    {"range 6, every 3: changes after rings 1 and 4", 100, 100, 101, 101, 20, 3, -5, 6},
    {"range 6, every 4: one change, after ring 2", 100, 100, 101, 101, 20, 4, -5, 6},
    {"range 6, every 0: every ring changes", 60, 60, 60, 60, 8, 0, -1, 6},
    {"range 6, every -5: every ring changes (signed)", 60, 60, 60, 60, 8, -5, 2, 6},
    {"range 5, every 100: never changes", 60, 60, 60, 60, -8, 100, 2, 5},
    {"range 7 is 6", 120, 30, 125, 32, 6, 2, -1, 7},
    {"range 1000 is 6", 120, 30, 125, 32, 6, 2, -1, 1000},
    {"values past 100 and -100 clamp in the ring", 140, 140, 141, 141, 90, 1, -70, 6},
    {"step 0x7fffffff wraps the value", 30, 30, 31, 31, 5, 1, 0x7fffffff, 3},
    {"the top-left corner the callers can give: -4 .. +6 of tile (0, 0), range 6", -4, -4, 2, 2, 10, 1, -1, 6},
    {"the bottom-right corner: tile (225, 225) + 6, range 6", 221, 221, 231, 231, 10, 1, -1, 6},
    {"x1 < x0 (an empty rectangle): the rings still run", 70, 70, 60, 60, 3, 1, 0, 3},
};

void RectCases(std::vector<long> &total, bool *outOfRange)
{
    const ri::Replaced &reg = zr::kDesirabilityAddRect;
    char line[400];
    for (const RectCase &c : kRect) {
        ClearData();
        const std::vector<u8> before = Snapshot();
        g_ringCalls.clear();
        {
            ri::BranchProbe probe(reg.branches.count);
            zr::DesirabilityAddRect(c.x0, c.y0, c.x1, c.y1, c.value, c.every, c.step, c.range);
            AddMarks(probe, reg.branches.count, total, outOfRange);
        }
        const std::vector<RingCall> want = ExpectRect(c.x0, c.y0, c.x1, c.y1, c.value, c.every, c.step, c.range);
        long outside = 0;
        const bool declared = OnlyDeclared(before, reg, &outside);
        std::string got;
        for (const RingCall &r : g_ringCalls) {
            got += " (" + std::to_string(r.x0) + "," + std::to_string(r.y0) + "," + std::to_string(r.x1) + "," +
                   std::to_string(r.y1) + "," + std::to_string(r.value) + ")";
        }
        std::snprintf(line, sizeof line, "rectangle: %s: %d ring call(s)%s; %ld byte(s) outside", c.what,
                      static_cast<int>(g_ringCalls.size()), got.c_str(), outside);
        Check(g_ringCalls == want && declared, line);
    }

    // Hand-written values for two cases (not from the model).
    ClearData();
    g_ringCalls.clear();
    zr::DesirabilityAddRect(100, 100, 103, 103, 20, 2, -4, 6);
    const std::vector<RingCall> every2 = {{100, 100, 103, 103, 20}, {99, 99, 104, 104, 16}, {98, 98, 105, 105, 16},
                                          {97, 97, 106, 106, 12}, {96, 96, 107, 107, 12}, {95, 95, 108, 108, 8}};
    Check(g_ringCalls == every2, "rectangle: every 2 by hand: values 20, 16, 16, 12, 12, 8");
    const s8 *grid = reinterpret_cast<const s8 *>(Mem(kLitDesirability));
    // Tile (101, 101) is inside the rectangle: no ring reaches it; (99, 100) is on ring 0 only; (95, 95) on ring 4.
    Check(grid[kStart + 101 * 228 + 101] == 0 && grid[kStart + 100 * 228 + 99] == 20 &&
              grid[kStart + 95 * 228 + 95] == 12 && grid[kStart + 94 * 228 + 94] == 8 &&
              grid[kStart + 93 * 228 + 93] == 0,
          "rectangle: the grid by hand: ring 0 (20), ring 4 (12), ring 5 (8), nothing past it");

    // One tile further than the callers can give: the ring writes before the declared bytes (the original does not
    // check the map's edges; this shows the check above would see it).
    ClearData();
    {
        const std::vector<u8> before = Snapshot();
        zr::DesirabilityAddRect(-5, -5, 2, 2, 10, 1, -1, 6);
        long outside = 0;
        const bool declared = OnlyDeclared(before, reg, &outside);
        std::snprintf(line, sizeof line, "rectangle: one tile past the top-left corner writes %ld byte(s) outside",
                      outside);
        Check(!declared && outside > 0, line);
    }
}

// --- the walks: a model in tile coordinates

struct Walk {
    int ret = 0;
    u32 dest = 0;
    std::vector<u8> buffer;  // the bytes written into 0x10df0c8 from 0
    bool copied = false;     // the path was written (ret > 0)
    std::vector<DirCall> calls;
};

s32 Offset(int x, int y)
{
    return Dword(kLitMapStart) + y * 228 + x; // the map's start offset as the case set it
}
s32 Distance(s32 offset)
{
    return Dword(kLitDistance + static_cast<u32>(offset) * 4u);
}
bool TerrainBit(s32 offset)
{
    return (static_cast<u32>(Dword(kLitTerrain + static_cast<u32>(offset) * 4u)) >> 16) & 1u;
}

Walk ModelLand(int directions, int sx, int sy, int ex, int ey)
{
    Walk w;
    int x = ex, y = ey;
    w.dest = static_cast<u32>(Offset(x, y));
    const s32 first = Distance(Offset(x, y));
    if (first <= 0 || first == 1) {
        return w;
    }
    const int every = directions == 8 ? 1 : 2;
    int last = -1;
    for (;;) {
        s32 best = Distance(Offset(x, y));
        w.calls.push_back({x, y, sx, sy});
        const int general = DirectionAnswer(x, y, sx, sy) & 0xff;
        int chosen = -1;
        for (int d = 0; d < 8; d += every) {
            if (d == last) {
                continue;
            }
            const s32 c = Distance(Offset(x + kDx[d], y + kDy[d]));
            if (c == 0) {
                continue;
            }
            if (c < best || (c == best && (d == general || chosen == -1))) {
                best = c;
                chosen = d;
            }
        }
        if (chosen < 0) {
            w.ret = 0;
            return w;
        }
        x += kDx[chosen];
        y += kDy[chosen];
        last = (chosen + 4) % 8;
        w.buffer.push_back(static_cast<u8>(last));
        if (w.buffer.size() >= 500) {
            return w;
        }
        if (best <= 1) {
            break;
        }
    }
    w.ret = static_cast<int>(w.buffer.size());
    w.copied = true;
    return w;
}

Walk ModelWater(int sx, int sy, int ex, int ey, int flotsam)
{
    Walk w;
    const u32 random = static_cast<u32>(Dword(kLitRandom)) & 3u;
    s32 at = Offset(ex, ey);
    w.dest = static_cast<u32>(at);
    const s32 first = Distance(at);
    if (first <= 0 || first == 1) {
        return w;
    }
    int last = -1;
    for (;;) {
        s32 best = Distance(at);
        bool bestBit = TerrainBit(at);
        const u32 prefer = flotsam == 1 ? (*Mem(kLitRandomGrid + static_cast<u32>(at)) & 3u) : random;
        w.calls.push_back({ex, ey, sx, sy});
        int chosen = -1;
        for (int d = 0; d < 8; ++d) {
            if (d == last) {
                continue;
            }
            const s32 n = at + kDy[d] * 228 + kDx[d];
            const s32 c = Distance(n);
            const bool bit = TerrainBit(n);
            if (c == 0) {
                continue;
            }
            if (c < best || (c == best && ((bestBit && !bit) || random == prefer))) {
                best = c;
                chosen = d;
                bestBit = bit;
            }
        }
        if (chosen < 0) {
            return w;
        }
        at += kDy[chosen] * 228 + kDx[chosen];
        last = (chosen + 4) % 8;
        w.buffer.push_back(static_cast<u8>(last));
        if (w.buffer.size() >= 500) {
            return w;
        }
        if (best <= 1) {
            break;
        }
    }
    w.ret = static_cast<int>(w.buffer.size());
    w.copied = true;
    return w;
}

// The memory after the walk, as the model says: from before, the start offset, the buffer and the path.
std::vector<u8> Apply(const std::vector<u8> &before, const Walk &w, int path)
{
    std::vector<u8> m = before;
    std::memcpy(&m[kLitDest - kLow], &w.dest, 4);
    for (std::size_t i = 0; i < w.buffer.size(); ++i) {
        m[kLitBuffer - kLow + i] = w.buffer[i];
    }
    if (w.copied) {
        for (std::size_t i = 0; i < w.buffer.size(); ++i) {
            m[kLitPaths + static_cast<u32>(path) * 500u + i - kLow] = w.buffer[w.buffer.size() - 1 - i];
        }
    }
    return m;
}

// One call of a walk, against the model: the result, the whole memory, the declared bytes and the direction calls.
bool RunWalk(bool water, int a1, int path, int sx, int sy, int ex, int ey, std::vector<long> &total, bool *outOfRange,
             std::string *why, Walk *model = nullptr)
{
    const ri::Replaced &reg = water ? zr::kMapRoutingGetPathOnWater : zr::kMapRoutingGetPath;
    const Walk w = water ? ModelWater(sx, sy, ex, ey, a1) : ModelLand(a1, sx, sy, ex, ey);
    if (model) {
        *model = w;
    }
    const std::vector<u8> before = Snapshot();
    const std::vector<u8> want = Apply(before, w, path);
    g_dirCalls.clear();
    int ret;
    {
        ri::BranchProbe probe(reg.branches.count);
        ret = water ? zr::MapRoutingGetPathOnWater(path, sx, sy, ex, ey, a1)
                    : zr::MapRoutingGetPath(a1, path, sx, sy, ex, ey);
        AddMarks(probe, reg.branches.count, total, outOfRange);
    }
    long outside = 0;
    const bool declared = OnlyDeclared(before, reg, &outside);
    const bool memory = std::memcmp(want.data(), g_memory, kSize) == 0;
    const bool calls = g_dirCalls == w.calls;
    char line[300];
    std::snprintf(line, sizeof line, "ret %d (model %d), %d step(s), memory %s, %ld byte(s) outside, %d call(s) (model %d)",
                  ret, w.ret, static_cast<int>(w.buffer.size()), memory ? "same" : "DIFFERENT", outside,
                  static_cast<int>(g_dirCalls.size()), static_cast<int>(w.calls.size()));
    *why = line;
    return ret == w.ret && memory && declared && calls;
}

void SetDistance(int x, int y, s32 v)
{
    Dword(kLitDistance + static_cast<u32>(Offset(x, y)) * 4u) = v;
}
void SetTerrainBit(int x, int y)
{
    Dword(kLitTerrain + static_cast<u32>(Offset(x, y)) * 4u) |= 0x10000;
}

// --- the walks: hand-written cases

void WalkHandCases(std::vector<long> &land, std::vector<long> &water, bool *outOfRange)
{
    char line[500];
    std::string why;
    const s32 destOffset = Offset(50, 50);

    // A straight line west: (50, 50) 5, then 4, 3, 2, 1. Each step is direction 6 (x - 1), recorded reversed (2).
    for (int pass = 0; pass < 4; ++pass) {
        const bool onWater = pass >= 2;
        ClearData();
        for (int i = 0; i <= 4; ++i) {
            SetDistance(50 - i, 50, 5 - i);
        }
        const int a1 = onWater ? 0 : (pass == 0 ? 8 : 4);
        g_dirCalls.clear();
        const int ret = onWater ? zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, a1)
                                : zr::MapRoutingGetPath(a1, 7, 46, 50, 50, 50);
        const u8 *buf = Mem(kLitBuffer);
        const u8 *p = Mem(kLitPaths + 7 * 500);
        bool callsOk = g_dirCalls.size() == 4;
        for (int i = 0; callsOk && i < 4; ++i) {
            const DirCall want = onWater ? DirCall{50, 50, 46, 50} : DirCall{50 - i, 50, 46, 50};
            callsOk = g_dirCalls[i] == want;
        }
        std::snprintf(line, sizeof line, "%s: a straight line of 4 steps west (%s): ret %d, start offset %d",
                      onWater ? "water" : "land", pass == 0 ? "8 directions" : pass == 1 ? "4 directions" : "on water",
                      ret, Dword(kLitDest));
        Check(ret == 4 && Dword(kLitDest) == destOffset && buf[0] == 2 && buf[3] == 2 && buf[4] == 0 && p[0] == 2 &&
                  p[3] == 2 && p[4] == 0 && p[-1] == 0 && callsOk,
              line);
    }

    // The destination's distance 0, -1 and 1: no step, only the start offset written; no direction call.
    for (const s32 d : {0, -1, 1}) {
        for (int onWater = 0; onWater < 2; ++onWater) {
            ClearData();
            SetDistance(50, 50, d);
            SetDistance(49, 50, d - 1);
            Dword(kLitDest) = 12345;
            g_dirCalls.clear();
            const int ret = onWater ? zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, 0)
                                    : zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
            std::snprintf(line, sizeof line, "%s: destination distance %d: ret %d, start offset written, no call",
                          onWater ? "water" : "land", d, ret);
            Check(ret == 0 && Dword(kLitDest) == destOffset && g_dirCalls.empty() && *Mem(kLitBuffer) == 0, line);
        }
    }

    // No neighbour with a distance: ret 0 after one direction call; nothing in the buffer.
    for (int onWater = 0; onWater < 2; ++onWater) {
        ClearData();
        SetDistance(50, 50, 3);
        *Mem(kLitBuffer) = 0x77;
        g_dirCalls.clear();
        const int ret = onWater ? zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, 0)
                                : zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
        std::snprintf(line, sizeof line, "%s: no neighbour: ret %d, one call, buffer untouched", onWater ? "water" : "land",
                      ret);
        Check(ret == 0 && g_dirCalls.size() == 1 && *Mem(kLitBuffer) == 0x77, line);
    }

    // A dead end after two steps: the buffer keeps the two steps, the path is not written.
    for (int onWater = 0; onWater < 2; ++onWater) {
        ClearData();
        SetDistance(50, 50, 9);
        SetDistance(50, 49, 8); // direction 0
        SetDistance(50, 48, 7); // direction 0
        const int ret = onWater ? zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, 0)
                                : zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
        const u8 *buf = Mem(kLitBuffer);
        std::snprintf(line, sizeof line, "%s: a dead end after two steps: ret %d, buffer %d %d, path untouched",
                      onWater ? "water" : "land", ret, buf[0], buf[1]);
        Check(ret == 0 && buf[0] == 4 && buf[1] == 4 && *Mem(kLitPaths + 7 * 500) == 0, line);
    }

    // Land, two neighbours as near (north, direction 0, and east, direction 2): the general direction decides;
    // otherwise the first one found.
    for (const int general : {2, 0, 8, 5}) {
        ClearData();
        SetDistance(50, 50, 5);
        SetDistance(50, 49, 1);
        SetDistance(51, 50, 1);
        g_forceDirection = general;
        const int ret = zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
        g_forceDirection = -1;
        const int want = general == 2 ? (2 + 4) : (0 + 4);
        std::snprintf(line, sizeof line, "land: a tie between north and east, the general direction %d: ret %d, step %d",
                      general, ret, *Mem(kLitBuffer));
        Check(ret == 1 && *Mem(kLitBuffer) == want, line);
    }
    // A tie with the current tile's own distance counts (the best distance starts at the current tile's).
    {
        ClearData();
        SetDistance(50, 50, 3);
        SetDistance(51, 50, 3); // east, as far as the current tile
        SetDistance(52, 50, 1);
        g_forceDirection = 8;
        const int ret = zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
        g_forceDirection = -1;
        std::snprintf(line, sizeof line, "land: a neighbour as far as the current tile is taken: ret %d, steps %d %d",
                      ret, Mem(kLitBuffer)[0], Mem(kLitBuffer)[1]);
        Check(ret == 2 && Mem(kLitBuffer)[0] == 6 && Mem(kLitBuffer)[1] == 6, line);
    }
    // A negative distance is smaller than any (only 0 is skipped).
    {
        ClearData();
        SetDistance(50, 50, 3);
        SetDistance(50, 49, 2);
        SetDistance(49, 50, -4);
        const int ret = zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
        std::snprintf(line, sizeof line, "land: a negative distance is taken: ret %d, step %d", ret, *Mem(kLitBuffer));
        Check(ret == 1 && *Mem(kLitBuffer) == 2, line);
    }
    // 4 directions: a nearer diagonal is not looked at.
    {
        ClearData();
        SetDistance(50, 50, 5);
        SetDistance(51, 49, 1); // direction 1
        SetDistance(49, 50, 4); // direction 6
        SetDistance(48, 50, 1);
        const int ret = zr::MapRoutingGetPath(4, 7, 46, 50, 50, 50);
        std::snprintf(line, sizeof line, "land, 4 directions: the diagonal is skipped: ret %d, step %d", ret,
                      *Mem(kLitBuffer));
        Check(ret == 2 && *Mem(kLitBuffer) == 2, line);
    }

    // Water ties: north (0) is found first; east (2) is as near.
    struct WaterTie {
        const char *what;
        bool northBit, eastBit;
        int flotsam;
        u8 randomByte; // the random grid's byte of the destination tile
        u32 random;    // 0xf137d4
        int want;      // the direction taken
    };
    const WaterTie ties[] = {
        {"north has terrain bit 16, east not: east", true, false, 0, 0, 1, 2},
        {"both have the bit: east (the random value is its own preference)", true, true, 0, 0, 1, 2},
        {"neither has the bit: east", false, false, 0, 0, 1, 2},
        {"flotsam, the random grid's byte differs: north", false, false, 1, 2, 1, 0},
        {"flotsam, the random grid's byte (6, & 3 = 2) is the random value's (0x12, & 3 = 2): east", false, false, 1,
         6, 0x12, 2},
        {"flotsam 2 is not flotsam: east", false, false, 2, 3, 1, 2},
        {"flotsam, bytes differ, but north has the bit and east not: east", true, false, 1, 2, 1, 2},
    };
    for (const WaterTie &t : ties) {
        ClearData();
        SetDistance(50, 50, 5);
        SetDistance(50, 49, 1);
        SetDistance(51, 50, 1);
        if (t.northBit) {
            SetTerrainBit(50, 49);
        }
        if (t.eastBit) {
            SetTerrainBit(51, 50);
        }
        *Mem(kLitRandomGrid + static_cast<u32>(destOffset)) = t.randomByte;
        Dword(kLitRandom) = static_cast<s32>(t.random);
        const int ret = zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, t.flotsam);
        std::snprintf(line, sizeof line, "water: a tie, %s: ret %d, step %d", t.what, ret, *Mem(kLitBuffer));
        Check(ret == 1 && *Mem(kLitBuffer) == t.want + 4, line);
    }

    // Water: the current tile's terrain bit is the first best's (a neighbour as far as the current tile, without the
    // bit, is taken even when the random value does not prefer it).
    {
        ClearData();
        SetDistance(50, 50, 5);
        SetTerrainBit(50, 50);
        SetDistance(50, 49, 5);
        SetDistance(50, 48, 1);
        *Mem(kLitRandomGrid + static_cast<u32>(destOffset)) = 2;
        Dword(kLitRandom) = 1;
        const int ret = zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, 1);
        std::snprintf(line, sizeof line, "water: the current tile's terrain bit counts as the best's: ret %d, steps %d %d",
                      ret, Mem(kLitBuffer)[0], Mem(kLitBuffer)[1]);
        Check(ret == 2 && Mem(kLitBuffer)[0] == 4 && Mem(kLitBuffer)[1] == 4, line);
    }
    // Water, flotsam: each step's preference is the random grid's byte of the tile it is on, not the destination's.
    {
        ClearData();
        SetDistance(50, 50, 5);
        SetDistance(50, 49, 4);
        SetDistance(50, 48, 1);
        SetDistance(51, 48, 1); // from (50, 49), direction 1: as near as (50, 48)
        *Mem(kLitRandomGrid + static_cast<u32>(destOffset)) = 1;    // as the random value: would take direction 1
        *Mem(kLitRandomGrid + static_cast<u32>(Offset(50, 49))) = 2; // differs: the first found (direction 0) stays
        Dword(kLitRandom) = 1;
        const int ret = zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, 1);
        std::snprintf(line, sizeof line, "water, flotsam: the second step's preference is its own tile's: ret %d, steps %d %d",
                      ret, Mem(kLitBuffer)[0], Mem(kLitBuffer)[1]);
        Check(ret == 2 && Mem(kLitBuffer)[0] == 4 && Mem(kLitBuffer)[1] == 4, line);
    }
    // A terrain dword with every bit but 16 set: no bit (bit 16 alone counts), so the tie goes by the random value.
    {
        ClearData();
        SetDistance(50, 50, 5);
        SetDistance(50, 49, 1);
        SetDistance(51, 50, 1);
        Dword(kLitTerrain + static_cast<u32>(Offset(50, 49)) * 4u) = static_cast<s32>(0xfffeffffu);
        *Mem(kLitRandomGrid + static_cast<u32>(destOffset)) = 2;
        Dword(kLitRandom) = 1;
        const int ret = zr::MapRoutingGetPathOnWater(7, 46, 50, 50, 50, 1);
        std::snprintf(line, sizeof line, "water: terrain bits other than 16 do not count: ret %d, step %d", ret,
                      *Mem(kLitBuffer));
        Check(ret == 1 && *Mem(kLitBuffer) == 4, line);
    }
    // The map's start offset is read: 230 moves the destination's tile one byte on.
    {
        ClearData();
        Dword(kLitMapStart) = 230;
        for (int i = 0; i <= 4; ++i) {
            SetDistance(50 - i, 50, 5 - i);
        }
        const int ret = zr::MapRoutingGetPath(8, 7, 46, 50, 50, 50);
        std::snprintf(line, sizeof line, "land: map start offset 230: ret %d, start offset %d", ret, Dword(kLitDest));
        Check(ret == 4 && Dword(kLitDest) == 230 + 50 * 228 + 50, line);
    }

    // 500 steps: a path that winds through rows 10, 12, 14 ... (the rows between them empty but for the turns).
    for (int onWater = 0; onWater < 2; ++onWater) {
        ClearData();
        std::vector<std::pair<int, int>> tiles; // from the start
        for (int row = 0; tiles.size() < 700; ++row) {
            const int y = 10 + 2 * row;
            for (int i = 0; i <= 200; ++i) {
                tiles.push_back({(row % 2 == 0) ? 10 + i : 210 - i, y});
            }
            tiles.push_back({(row % 2 == 0) ? 210 : 10, y + 1});
        }
        for (std::size_t i = 0; i < tiles.size(); ++i) {
            SetDistance(tiles[i].first, tiles[i].second, static_cast<s32>(i + 1));
        }
        Walk m;
        const std::pair<int, int> dest = tiles[650];
        const bool ok = RunWalk(onWater != 0, onWater ? 0 : 8, 3, 10, 10, dest.first, dest.second,
                                onWater ? water : land, outOfRange, &why, &m);
        std::snprintf(line, sizeof line, "%s: a winding path of distance 651 stops at 500 steps (ret 0, the path "
                      "untouched): %s", onWater ? "water" : "land", why.c_str());
        Check(ok && m.ret == 0 && m.buffer.size() == 500 && !m.copied, line);
        // Distance 500 (a few steps saved at the turns): written.
        const std::pair<int, int> dest2 = tiles[499];
        const bool ok2 = RunWalk(onWater != 0, onWater ? 0 : 8, 3, 10, 10, dest2.first, dest2.second,
                                 onWater ? water : land, outOfRange, &why, &m);
        std::snprintf(line, sizeof line, "%s: a winding path of distance 500 is written: %s",
                      onWater ? "water" : "land", why.c_str());
        Check(ok2 && m.ret > 490 && m.ret < 500 && m.copied, line);
    }

    // Path 999: the last bytes the declared paths cover.
    ClearData();
    for (int i = 0; i <= 4; ++i) {
        SetDistance(50 - i, 50, 5 - i);
    }
    Check(RunWalk(false, 8, 999, 46, 50, 50, 50, land, outOfRange, &why), ("land: path 999: " + why).c_str());
}

// --- the walks: random grids

// A breadth-first search from (sx, sy) over a window with walls, 4 or 8 neighbours: distance 1 at the start, as the
// game's search leaves it; walls 0.
void SearchGrid(std::mt19937 &rng, int sx, int sy, int neighbours)
{
    const int x0 = 20, y0 = 20, w = 60, h = 60;
    std::vector<int> wall(w * h);
    for (int &c : wall) {
        c = (rng() % 100) < 25;
    }
    wall[(sy - y0) * w + (sx - x0)] = 0;
    std::vector<s32> dist(w * h, 0);
    std::deque<std::pair<int, int>> q;
    dist[(sy - y0) * w + (sx - x0)] = 1;
    q.push_back({sx, sy});
    while (!q.empty()) {
        const auto [x, y] = q.front();
        q.pop_front();
        for (int d = 0; d < 8; d += 8 / neighbours) {
            const int nx = x + kDx[d], ny = y + kDy[d];
            if (nx < x0 || ny < y0 || nx >= x0 + w || ny >= y0 + h) {
                continue;
            }
            const int i = (ny - y0) * w + (nx - x0);
            if (wall[i] || dist[i]) {
                continue;
            }
            dist[i] = dist[(y - y0) * w + (x - x0)] + 1;
            q.push_back({nx, ny});
        }
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            SetDistance(x0 + x, y0 + y, dist[y * w + x]);
        }
    }
}

// Noise around (cx, cy): small distances with many ties, zeros and negatives; terrain bits; random grid bytes.
void NoiseGrid(std::mt19937 &rng, int cx, int cy)
{
    for (int y = cy - 12; y <= cy + 12; ++y) {
        for (int x = cx - 12; x <= cx + 12; ++x) {
            const int r = static_cast<int>(rng() % 100);
            SetDistance(x, y, r < 25 ? 0 : r < 30 ? -static_cast<s32>(rng() % 3) : static_cast<s32>(rng() % 7));
            // the whole dword random: bit 16 and every other bit
            Dword(kLitTerrain + static_cast<u32>(Offset(x, y)) * 4u) = static_cast<s32>(rng());
            *Mem(kLitRandomGrid + static_cast<u32>(Offset(x, y))) = static_cast<u8>(rng());
        }
    }
}

void WalkRandom(std::vector<long> &land, std::vector<long> &water, bool *outOfRange)
{
    std::mt19937 rng(20261126u);
    int okLand = 0, okWater = 0, nLand = 0, nWater = 0, written = 0, ignored = 0;
    std::string firstBad;
    std::string why;
    for (int i = 0; i < 1200; ++i) {
        ClearData();
        // The map's start offset: the saved games' 229, or another one (the walk must read it, not assume it).
        const s32 starts[] = {229, 230, 457};
        Dword(kLitMapStart) = starts[rng() % 3];
        const bool search = i % 2 == 0;
        const int sx = 40 + static_cast<int>(rng() % 20), sy = 40 + static_cast<int>(rng() % 20);
        int ex, ey;
        const int neighbours = (rng() % 2) ? 8 : 4;
        if (search) {
            SearchGrid(rng, sx, sy, neighbours);
            ex = 20 + static_cast<int>(rng() % 60);
            ey = 20 + static_cast<int>(rng() % 60);
            *Mem(kLitRandomGrid + static_cast<u32>(Offset(ex, ey))) = static_cast<u8>(rng());
            if (rng() % 2) {
                SetTerrainBit(ex + kDx[rng() % 8], ey + kDy[rng() % 8]);
            }
        }
        else {
            ex = 60 + static_cast<int>(rng() % 10);
            ey = 60 + static_cast<int>(rng() % 10);
            NoiseGrid(rng, ex, ey);
            SetDistance(ex, ey, static_cast<s32>(rng() % 8) - 1);
        }
        Dword(kLitRandom) = static_cast<s32>(rng());
        const int path = 1 + static_cast<int>(rng() % 999);
        const bool onWater = (i / 2) % 2 == 1;
        const int a1 = onWater ? static_cast<int>(rng() % 3) : (neighbours == 8 ? 8 : (rng() % 2 ? 4 : 0));
        const std::vector<u8> start = Snapshot();
        Walk m;
        const bool ok = RunWalk(onWater, a1, path, sx, sy, ex, ey, onWater ? water : land, outOfRange, &why, &m);
        (onWater ? okWater : okLand) += ok;
        (onWater ? nWater : nLand) += 1;
        if (!ok && firstBad.empty()) {
            firstBad = std::string(onWater ? "water" : "land") + " case " + std::to_string(i) + ": " + why;
        }
        written += m.copied;
        if (onWater) {
            // The same walk with other answers from the direction function: the same memory.
            const std::vector<u8> after = Snapshot();
            std::memcpy(g_memory, start.data(), kSize);
            g_forceDirection = static_cast<int>(rng() % 9);
            g_directionHigh = rng();
            zr::MapRoutingGetPathOnWater(path, sx, sy, ex, ey, a1);
            g_forceDirection = -1;
            g_directionHigh = 0x5a5a5a00u;
            ignored += std::memcmp(after.data(), g_memory, kSize) == 0;
        }
    }
    char line[600];
    std::snprintf(line, sizeof line, "land: %d of %d random walks as the model says (%d of all walks wrote a path)%s%s",
                  okLand, nLand, written, firstBad.empty() ? "" : "; first: ", firstBad.c_str());
    Check(okLand == nLand, line);
    std::snprintf(line, sizeof line, "water: %d of %d random walks as the model says", okWater, nWater);
    Check(okWater == nWater, line);
    std::snprintf(line, sizeof line, "water: %d of %d walks the same with other answers of the direction function",
                  ignored, nWater);
    Check(ignored == nWater, line);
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
    WriteJump(kLitRing, reinterpret_cast<const void *>(&FakeRing));
    WriteJump(kLitDirection, reinterpret_cast<const void *>(&FakeDirection));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    const ri::Replaced &r = zr::kDesirabilityAddRect;
    const ri::Replaced &l = zr::kMapRoutingGetPath;
    const ri::Replaced &w = zr::kMapRoutingGetPathOnWater;
    const BYTE rectBytes[8] = {0x8b, 0x4c, 0x24, 0x20, 0x53, 0x83, 0xf9, 0x06};
    const BYTE landBytes[8] = {0x83, 0xec, 0x10, 0x8b, 0x44, 0x24, 0x28, 0x8b};
    const BYTE waterBytes[8] = {0x83, 0xec, 0x20, 0x8b, 0x54, 0x24, 0x34, 0x53};
    const BYTE ringBytes[8] = {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24};
    Check(std::strcmp(r.name, "desirability_add_rect") == 0 && r.address == 0x4937b0 &&
              std::memcmp(r.expect, rectBytes, 8) == 0 && r.convention.conv == ri::Conv::kCdecl &&
              r.convention.args == 8 && r.impl.kind == ri::Kind::kStateful &&
              r.impl.fn == reinterpret_cast<const void *>(&zr::DesirabilityAddRect) && r.compare.mask == 0 &&
              r.branches.count == 8,
          "registration: desirability_add_rect 0x4937b0, __cdecl 8, stateful, eax not compared, 8 marks");
    Check(r.impl.writeCount == 1 && r.impl.writes[0].address == 0xc9acdb && r.impl.writes[0].size == 56564 &&
              r.impl.writes[0].count == 1,
          "registration: desirability_add_rect writes 0xc9acdb + 56,564 (the grid, 2,061 before, 2,519 after)");
    Check(r.calls.count == 1 && r.calls.list[0].kind == ri::CalleeKind::kTwice &&
              r.calls.list[0].site == &zr::kDesirabilityAddRing && zr::kDesirabilityAddRing.address == kLitRing &&
              std::memcmp(zr::kDesirabilityAddRing.expect, ringBytes, 8) == 0,
          "registration: desirability_add_rect calls the ring 0x493700 twice");
    bool routes = true;
    for (const ri::Replaced *p : {&l, &w}) {
        routes = routes && p->convention.conv == ri::Conv::kCdecl && p->convention.args == 6 &&
                 p->impl.kind == ri::Kind::kStateful && p->compare.mask == 0xffffffffu && p->impl.writeCount == 3 &&
                 p->impl.writes[0].address == kLitDest && p->impl.writes[0].size == 4 &&
                 p->impl.writes[1].address == kLitBuffer && p->impl.writes[1].size == 500 &&
                 p->impl.writes[2].address == kLitPaths && p->impl.writes[2].size == 500000 &&
                 p->impl.writes[2].count == 1 && p->calls.count == 1 &&
                 p->calls.list[0].kind == ri::CalleeKind::kOurs &&
                 p->calls.list[0].replaced == &zr::kCalcGeneralDirection;
    }
    Check(routes && std::strcmp(l.name, "map_routing_get_path") == 0 && l.address == 0x58bc80 &&
              std::memcmp(l.expect, landBytes, 8) == 0 && l.branches.count == 47 &&
              l.impl.fn == reinterpret_cast<const void *>(&zr::MapRoutingGetPath) &&
              std::strcmp(w.name, "map_routing_get_path_on_water") == 0 && w.address == 0x58dce0 &&
              std::memcmp(w.expect, waterBytes, 8) == 0 && w.branches.count == 49 &&
              w.impl.fn == reinterpret_cast<const void *>(&zr::MapRoutingGetPathOnWater),
          "registrations: the two walks, __cdecl 6, stateful (0x102d1f4 + 4, 0x10df0c8 + 500, 0xe7aec8 + 500,000), the "
          "whole eax, calc_general_direction replaced, 47 and 49 marks");
    Check(zr::kDesirabilityGrid == kLitDesirability && zr::kRoutingDistanceGrid == kLitDistance &&
              zr::kTerrainGrid == kLitTerrain && zr::kRandomGrid == kLitRandomGrid && zr::kRandomValue == kLitRandom &&
              zr::kMapStartOffset == kLitMapStart && zr::kDirectionOffsets == kLitTable &&
              zr::kRoutingDestOffset == kLitDest && zr::kRoutingDirectionPath == kLitBuffer &&
              zr::kRoutePaths == kLitPaths && zr::kRoutePathSize == 500 && zr::kRoutePathCount == 1000,
          "constants: the implementation's addresses and sizes are the disassembly's");

    char line[300];
    bool none = false, outOfRange = false;
    std::vector<long> rect, land, water;
    RectCases(rect, &outOfRange);
    WalkHandCases(land, water, &outOfRange);
    WalkRandom(land, water, &outOfRange);
    std::snprintf(line, sizeof line, "rectangle: every one of the %d branch marks reached (unreached:%s)",
                  r.branches.count, Unreached(rect, r.branches.count, &none).c_str());
    Check(none, line);
    std::snprintf(line, sizeof line, "land walk: every one of the %d branch marks reached (unreached:%s)",
                  l.branches.count, Unreached(land, l.branches.count, &none).c_str());
    Check(none, line);
    std::snprintf(line, sizeof line, "water walk: every one of the %d branch marks reached (unreached:%s)",
                  w.branches.count, Unreached(water, w.branches.count, &none).c_str());
    Check(none, line);
    Check(!outOfRange, "no branch mark out of range");

    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
