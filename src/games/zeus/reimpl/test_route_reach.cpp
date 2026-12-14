// Offline test of games/zeus/reimpl/route_reach: the nine checks whether one tile can be reached from another (roads,
// seven masks over the route bits, walls) against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of
// the game's address range (core::site::g_imageShift; no game, no DLL). The test places its data at addresses it
// writes as literals, not the implementation's constants.
//
// Hand-written cases with the answer, the distances and the queue as literals; random maps and maps open everywhere
// (the queue goes round) against a model written a second way, a plain breadth-first search: the answer and all the
// memory must be the same, and every byte that changed must be one the registration declares. Every branch mark
// reached. This checks our code against our reading of the original; that it is the same as the original is shown by
// the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/route_reach.h"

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
using s8 = std::int8_t;
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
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
constexpr DWORD kLitTerrain = 0xcce128, kLitWalls = 0x1039d10, kLitBits = 0x105fe40;
constexpr DWORD kLitDistances = 0x1079460, kLitQueue = 0x10ac0a0, kLitMapFirst = 0xda2f80;
constexpr DWORD kLitCount = 0x102d1c4, kLitStart = 0x102d1f4, kLitTail = 0x102d1f8, kLitHead = 0x102d1fc;
constexpr DWORD kLitFlag = 0x10df2c0;
constexpr int kLitTiles = 228 * 228;

constexpr DWORD kLow = 0x400000, kHigh = 0x10e1000, kSize = kHigh - kLow;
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

std::mt19937 g_rng(20261213u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {kLitTerrain - 0x400, kLitTerrain + kLitTiles * 4 + 0x400},
    {0xda2f00, 0xda3000},
    {0x102d000, 0x102e000}, // the search's numbers
    {kLitWalls - 0x400, kLitWalls + kLitTiles + 0x400},
    {kLitBits - 0x400, 0x10e0000}, // the bits, the distances, the queue, the flag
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

constexpr int kFns = 9;
constexpr int kRoad = 0, kWall = 8;
constexpr int kMasks[kFns] = {0, 0x11c, 0x15c, 0x200, 0x13c, 0x12c, 0x19c, 0x10c, 0};
const ri::Replaced *const kRegs[kFns] = {
    &zr::kRouteReachRoad,    &zr::kRouteReachMask11c, &zr::kRouteReachMask15c,
    &zr::kRouteReachMask200, &zr::kRouteReachMask13c, &zr::kRouteReachMask12c,
    &zr::kRouteReachMask19c, &zr::kRouteReachMask10c, &zr::kRouteReachWalls,
};
using FourFn = int(__cdecl *)(int, int, int, int);
constexpr FourFn kOurs[kFns] = {
    zr::RouteReachRoad,    zr::RouteReachMask11c, zr::RouteReachMask15c, zr::RouteReachMask200, zr::RouteReachMask13c,
    zr::RouteReachMask12c, zr::RouteReachMask19c, zr::RouteReachMask10c, zr::RouteReachWalls,
};

struct Args {
    int x1, y1, x2, y2;
};

// --- the model

bool Open(int f, u32 tile)
{
    if (f == kRoad) {
        return (Rd<u32>(kLitTerrain + tile * 4) & 0x1d7fdc0f) == 0x800;
    }
    if (f == kWall) {
        const s8 w = Rd<s8>(kLitWalls + tile);
        return w == 0 || w == 1 || w == 2;
    }
    return (Rd<u16>(kLitBits + tile * 2) & kMasks[f]) != 0;
}
int Model(int f, const Args &a)
{
    std::memset(Mem(kLitDistances), 0, kLitTiles * 4);
    const u32 first = Rd<u32>(kLitMapFirst);
    const u32 start = first + static_cast<u32>(a.y1) * 228u + static_cast<u32>(a.x1);
    const u32 target = first + static_cast<u32>(a.y2) * 228u + static_cast<u32>(a.x2);
    Wr<u32>(kLitFlag, 1);
    Wr<u32>(kLitStart, start);
    Wr<u32>(kLitCount, Rd<u32>(kLitCount) + 1);
    Wr<u32>(kLitDistances + start * 4, 1);
    Wr<u32>(kLitQueue, start);
    u32 head = 0, tail = 1;
    do {
        const u32 at = Rd<u32>(kLitQueue + head * 4);
        if (at == target) {
            break;
        }
        const u32 d = Rd<u32>(kLitDistances + at * 4) + 1;
        for (const u32 n : {at - 228u, at + 1u, at + 228u, at - 1u}) {
            if (Rd<u32>(kLitDistances + n * 4) == 0 && Open(f, n)) {
                Wr<u32>(kLitDistances + n * 4, d);
                Wr<u32>(kLitQueue + tail * 4, n);
                tail = (tail + 1) % static_cast<u32>(kLitTiles);
            }
        }
        head = (head + 1) % static_cast<u32>(kLitTiles);
    } while (head != tail);
    Wr<u32>(kLitHead, head);
    Wr<u32>(kLitTail, tail);
    return static_cast<s32>(target) >= 0 && Rd<u32>(kLitDistances + target * 4) != 0 ? 1 : 0;
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

bool Against(int f, const Args &x)
{
    const ri::Replaced &reg = *kRegs[f];
    const std::vector<u8> before = Save();
    int got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = kOurs[f](x.x1, x.y1, x.x2, x.y2);
        std::vector<long> &t = g_marks[f];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<u8> after = Save();
    Load(before);
    const int want = Model(f, x);
    const std::vector<u8> wantMem = Save();
    Load(before);
    const DWORD diff = Differs(after, wantMem, nullptr);
    const DWORD outside = Differs(before, after, &reg);
    const bool ok = got == want && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d, %d): result %d (model %d), first difference 0x%lx, first byte outside the "
                        "declared 0x%lx\n",
                        reg.name, x.x1, x.y1, x.x2, x.y2, got, want, static_cast<unsigned long>(diff),
                        static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the maps

void SetTile(int f, int tile, bool open)
{
    const DWORD t = static_cast<DWORD>(tile);
    if (f == kRoad) {
        const u32 ignored = static_cast<u32>(g_rng()) & ~0x1d7fdc0fu;
        const u32 other = 1u << static_cast<u32>(Pick({0, 10, 16, 28}));
        Wr<u32>(kLitTerrain + t * 4,
                ignored | (open ? 0x800u : static_cast<u32>(Pick({0, static_cast<int>(0x800u | other)}))));
    }
    else if (f == kWall) {
        Wr<s8>(kLitWalls + t, static_cast<s8>(open ? Rnd(0, 2) : Pick({-1, 3, 127, -128})));
    }
    else {
        const int other = static_cast<int>(g_rng() & 0xffffu) & ~kMasks[f];
        // 0x2000 is in none of the masks: a closed word is not 0 (the last ones are read as distances too).
        Wr<u16>(kLitBits + t * 2, static_cast<u16>(open ? other | (kMasks[f] & -kMasks[f]) : other | 0x2000));
    }
}
// Every tile closed, the words past both ends of the distances not 0 (there the search reads them as distances).
void ClosedMap(int f)
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    Wr<u32>(kLitMapFirst, 229);
    std::memset(Mem(kLitWalls - 0x400), 0xff, kLitTiles + 0x800); // a byte of 0 is a wall: closed outside too
    for (int t = 0; t < kLitTiles; ++t) {
        Wr<u16>(kLitBits + static_cast<DWORD>(t) * 2, 0x2000);
        SetTile(f, t, false);
    }
    for (DWORD k = 0; k < 0x200; ++k) {
        Wr<u32>(kLitQueue + k * 4, 7);
    }
    Wr<u32>(kLitCount, 41);
}
void FillMap(int f, int openOf100)
{
    ClosedMap(f);
    for (int t = 0; t < kLitTiles; ++t) {
        SetTile(f, t, Rnd(1, 100) <= openOf100);
    }
}
int TileOf(int x, int y)
{
    return 229 + 228 * y + x;
}

// --- the hand-written cases

void HandCases(int f)
{
    const ri::Replaced &reg = *kRegs[f];
    char line[200];
    // A path (10, 5) (11, 5) (12, 5) (12, 6), and a side tile (10, 4).
    ClosedMap(f);
    for (const int t : {TileOf(10, 5), TileOf(11, 5), TileOf(12, 5), TileOf(12, 6), TileOf(10, 4)}) {
        SetTile(f, t, true);
    }
    int r = kOurs[f](10, 5, 12, 6);
    const auto dist = [](int x, int y) { return Rd<u32>(kLitDistances + static_cast<DWORD>(TileOf(x, y)) * 4); };
    const auto queue = [](DWORD k) { return Rd<s32>(kLitQueue + k * 4); };
    std::snprintf(line, sizeof line, "%s: a path of four tiles: 1, the distances 1 .. 4, the queue north before east", reg.name);
    Check(r == 1 && dist(10, 5) == 1 && dist(10, 4) == 2 && dist(11, 5) == 2 && dist(12, 5) == 3 && dist(12, 6) == 4 &&
              queue(0) == TileOf(10, 5) && queue(1) == TileOf(10, 4) && queue(2) == TileOf(11, 5) &&
              queue(3) == TileOf(12, 5) && queue(4) == TileOf(12, 6) && queue(5) == 7,
          line);
    std::snprintf(line, sizeof line, "%s: the numbers: head 4, tail 5, the start, one search more, the flag 1", reg.name);
    Check(Rd<u32>(kLitHead) == 4 && Rd<u32>(kLitTail) == 5 && Rd<s32>(kLitStart) == TileOf(10, 5) &&
              Rd<u32>(kLitCount) == 42 && Rd<u32>(kLitFlag) == 1,
          line);
    r = kOurs[f](10, 5, 30, 30);
    std::snprintf(line, sizeof line, "%s: a target off the path: 0, head and tail 5", reg.name);
    Check(r == 0 && Rd<u32>(kLitHead) == 5 && Rd<u32>(kLitTail) == 5 && Rd<u32>(kLitCount) == 43, line);
    r = kOurs[f](40, 40, 40, 40);
    std::snprintf(line, sizeof line, "%s: the start is the target, on a closed tile: 1 at once", reg.name);
    Check(r == 1 && Rd<u32>(kLitHead) == 0 && Rd<u32>(kLitTail) == 1 && dist(40, 40) == 1 && dist(10, 5) == 0, line);
    r = kOurs[f](10, 5, 300, -300);
    std::snprintf(line, sizeof line, "%s: a target below 0: 0", reg.name);
    Check(r == 0, line);
    // Tile 0 is a tile like the others; tile -1 is not, whatever is read as its distance (two words 0x2000 here).
    ClosedMap(f);
    SetTile(f, 0, true);
    r = kOurs[f](0, -1, -1, -1);
    const int before = kOurs[f](0, -1, -2, -1);
    std::snprintf(line, sizeof line, "%s: the target tile 0 reached: 1; tile -1: 0, though its distance reads not 0",
                  reg.name);
    Check(r == 1 && Rd<u32>(kLitDistances) == 2 && before == 0 && Rd<u32>(kLitDistances - 4) != 0, line);
}

// Neighbours outside the table that the rule lets through: the row before it (its distance is where the route bits
// end), and the second place after it (its distance is the queue's second word, which the same step then writes).
void OutsideCases(int f)
{
    const ri::Replaced &reg = *kRegs[f];
    char line[200];
    ClosedMap(f);
    SetTile(f, 200 - 228, true);
    Wr<u32>(kLitDistances - 28 * 4, 0);
    const Args north{199, -1, 300, -300};
    Against(f, north);
    kOurs[f](north.x1, north.y1, north.x2, north.y2);
    std::snprintf(line, sizeof line, "%s: from tile 200 north to tile -28: its distance 2 before the table, queued",
                  reg.name);
    Check(Rd<u32>(kLitDistances - 28 * 4) == 2 && Rd<s32>(kLitQueue + 4) == -28, line);
    if (f != kRoad && f != kWall) {
        return; // a mask reads the first tiles' distances there: never let through this early
    }
    ClosedMap(f);
    SetTile(f, 51985, true);
    Wr<u32>(kLitQueue + 4, 0);
    const Args south{0, 226, 300, -300};
    Against(f, south);
    kOurs[f](south.x1, south.y1, south.x2, south.y2);
    std::snprintf(line, sizeof line, "%s: from tile 51757 south to tile 51985: the queue's second word its distance, "
                  "then its place", reg.name);
    Check(Rd<s32>(kLitQueue + 4) == 51985 && Rd<u32>(kLitTail) == 2, line);
}

// Each rule's own test, bit by bit: whether a neighbour with the value is let through.
void RuleCases()
{
    bool ok = true;
    for (int k = 0; k < 32; ++k) { // the road's bit alone, and with each other bit
        ClosedMap(kRoad);
        const u32 bit = 1u << k;
        Wr<u32>(kLitTerrain + static_cast<DWORD>(TileOf(21, 20)) * 4, 0x800u | bit);
        ok = ok && kOurs[kRoad](20, 20, 21, 20) == ((bit & 0x1d7fdc0fu) == 0 || bit == 0x800u ? 1 : 0);
        Wr<u32>(kLitTerrain + static_cast<DWORD>(TileOf(21, 20)) * 4, bit);
        ok = ok && kOurs[kRoad](20, 20, 21, 20) == (bit == 0x800u ? 1 : 0);
    }
    Check(ok, "route_reach_road: a tile with the bit 0x800 and any other bit of 0x1d7fdc0f, or without it, is not a road");
    ok = true;
    for (int f = 1; f < kWall; ++f) {
        ClosedMap(f);
        for (int k = 0; k < 16; ++k) {
            Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(21, 20)) * 2, static_cast<u16>(1 << k));
            ok = ok && kOurs[f](20, 20, 21, 20) == ((kMasks[f] >> k) & 1);
        }
    }
    Check(ok, "route_reach_mask_*: each of the 16 bits alone lets through exactly when it is in the mask");
    ok = true;
    ClosedMap(kWall);
    for (int v = -128; v < 128; ++v) {
        Wr<s8>(kLitWalls + static_cast<DWORD>(TileOf(21, 20)), static_cast<s8>(v));
        ok = ok && kOurs[kWall](20, 20, 21, 20) == (v >= 0 && v <= 2 ? 1 : 0);
    }
    Check(ok, "route_reach_walls: the bytes 0, 1 and 2 of all 256 let through");
}

std::string Unreached(const std::vector<long> &t, int n)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (k >= static_cast<int>(t.size()) || t[static_cast<std::size_t>(k)] == 0) {
            s += " " + std::to_string(k);
        }
    }
    return s;
}

} // namespace

int main()
{
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;

    const struct {
        const char *name;
        DWORD address;
        BYTE first;
        int marks;
    } regs[kFns] = {
        {"route_reach_road", 0x587fb0, 0x55, 34},     {"route_reach_mask_11c", 0x5894f0, 0x53, 34},
        {"route_reach_mask_15c", 0x5896f0, 0x53, 34}, {"route_reach_mask_200", 0x589ae0, 0x53, 34},
        {"route_reach_mask_13c", 0x589ed0, 0x53, 34}, {"route_reach_mask_12c", 0x58a0d0, 0x53, 34},
        {"route_reach_mask_19c", 0x58a2d0, 0x53, 34}, {"route_reach_mask_10c", 0x58a6c0, 0x53, 34},
        {"route_reach_walls", 0x58b7d0, 0x53, 42},
    };
    const struct {
        DWORD address, size;
    } writes[] = {{0x10790d0, 0x33360}, {0x10ac0a0, 0x32c40}, {0x102d1c4, 4}, {0x102d1f4, 12}, {0x10df2c0, 4}};
    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced &r = *kRegs[f];
        const BYTE bytes[8] = {regs[f].first, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00};
        bool ok = std::strcmp(r.name, regs[f].name) == 0 && r.address == regs[f].address &&
                  std::memcmp(r.expect, bytes, 8) == 0 && r.convention.conv == ri::Conv::kCdecl && r.convention.args == 4 &&
                  r.impl.kind == ri::Kind::kStateful && r.compare.mask == 0xffffffffu &&
                  r.branches.count == regs[f].marks && r.calls.count == 0 && r.impl.writeCount == 5;
        for (int k = 0; ok && k < 5; ++k) {
            ok = r.impl.writes[k].address == writes[k].address && r.impl.writes[k].size == writes[k].size &&
                 r.impl.writes[k].count == 1;
        }
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl 4, stateful (the distances and a row either "
                      "side, the queue, the numbers), the whole eax, no callees, %d marks", regs[f].name,
                      static_cast<unsigned long>(regs[f].address), regs[f].marks);
        Check(ok, line);
    }

    for (int f = 0; f < kFns; ++f) {
        HandCases(f);
        OutsideCases(f);
    }
    RuleCases();

    for (int f = 0; f < kFns; ++f) {
        for (int epoch = 0; epoch < 6; ++epoch) {
            FillMap(f, Pick({80, 65, 90}));
            for (int i = 0; i < 12; ++i) {
                const int x = Rnd(-1, 224), y = Rnd(-1, 224);
                Against(f, Rnd(0, 1) ? Args{x, y, Rnd(0, 224), Rnd(0, 224)} : Args{x, y, x + Rnd(-5, 5), y + Rnd(-5, 5)});
            }
            Against(f, {Rnd(0, 224), Rnd(0, 224), 300, -300});
        }
        // Open everywhere: the queue goes round. Which neighbour is the one at the tail's last place comes from a
        // simulation of the search: the south one from tile 113, the west one from tile 0, the east one from the
        // place right after the table, the north one from there with tile 115 closed.
        const struct {
            int x, y, closed;
        } setups[] = {{112, -1, -1}, {-1, -1, -1}, {-1, 227, -1}, {-1, 227, 115}};
        for (const auto &s : setups) {
            FillMap(f, 100);
            if (s.closed >= 0) {
                SetTile(f, s.closed, false);
            }
            Against(f, {s.x, s.y, 300, -300});
        }
    }
    char line[300];
    std::snprintf(line, sizeof line, "random and open maps: %ld calls against the model (the answer, all the memory, only "
                  "the declared bytes written), %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared == kFns * (6 * 13 + 4) + 9 + 2, line);
    for (int f = 0; f < kFns; ++f) {
        const std::string unreached = Unreached(g_marks[f], kRegs[f]->branches.count);
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", kRegs[f]->name,
                      kRegs[f]->branches.count, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty(), line);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
