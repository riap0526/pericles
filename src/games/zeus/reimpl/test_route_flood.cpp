// Offline test of games/zeus/reimpl/route_flood: five fills of the distances (to a target, to the first tile of a list
// by marks, to a tile of a list from its end or its start, to nowhere) and the region labels, against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift; no
// game, no DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with the answer and the memory as literals; random maps and maps open everywhere (the queues go
// round) against a model written from the disassembly: the answer (all of eax), all the memory, and every byte that
// changed one the registration declares (but for the cases that write outside it on purpose, which say so). Every
// branch mark reached. This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/route_flood.h"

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
constexpr DWORD kLitTerrain = 0xcce128, kLitBits = 0x105fe40, kLitDistances = 0x1079460, kLitQueue = 0x10ac0a0;
constexpr DWORD kLitMapFirst = 0xda2f80, kLitCount = 0x102d1c4, kLitStart = 0x102d1f4, kLitTail = 0x102d1f8;
constexpr DWORD kLitHead = 0x102d1fc, kLitFlag = 0x10df2c0, kLitMarks = 0xffa580;
constexpr DWORD kLitRegion = 0x91d880, kLitRegionQueue = 0x91d894, kLitSubTable = 0xc42778, kLitLabels = 0xc4f288;
constexpr DWORD kLitOffsets = 0x5f2318;
constexpr DWORD kLitList = 0x900000; // where this test puts the lists it hands in (memory of nobody's in the range)
constexpr u32 kLitTiles = 228 * 228;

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

std::mt19937 g_rng(20261216u);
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
    {0x5f2300, 0x5f2340},                     // the four offsets of the region labels
    {kLitList - 0x100, kLitList + 0x10000},   // the lists
    {0x91d000, 0x91f000},                     // the region's numbers and queue
    {kLitSubTable - 0x400, kLitLabels + kLitTiles + 0x400},
    {kLitTerrain - 0x400, kLitTerrain + kLitTiles * 4 + 0x400},
    {0xda2f00, 0xda3000},
    {kLitMarks - 0x400, 0x102e000}, // the list's marks, the search's numbers
    {kLitBits - 0x400, 0x10e0000},  // the bits, the distances, the queue, the flag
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

enum Fn { kReach, kListed, kLast, kFirst, kAll, kRegion, kFns };
const ri::Replaced *const kRegs[kFns] = {&zr::kFloodReach17d, &zr::kFloodFirstListed, &zr::kFloodFindLast,
                                         &zr::kFloodFindFirst, &zr::kFloodAll,        &zr::kRegionLabel};
constexpr u32 kMasks[kAll + 1] = {0x17d, 0x11d, 0x19c, 0x10c, 0x10c};

// One call: (x, y, x2, y2) for the target, (x, y, list, n) for the lists, (x, y) for the last fill, (tile, label) as
// x, y for the region labels. list is the game address in this copy; the function gets the pointer into the copy.
struct Call {
    int x, y, x2, y2;
    DWORD list;
    int n;
};

const int *ListPointer(DWORD list)
{
    return reinterpret_cast<const int *>(Mem(list));
}

int Ours(int f, const Call &c)
{
    switch (f) {
    case kReach: return zr::FloodReach17d(c.x, c.y, c.x2, c.y2);
    case kListed: return zr::FloodFirstListed(c.x, c.y, ListPointer(c.list), c.n);
    case kLast: return zr::FloodFindLast(c.x, c.y, ListPointer(c.list), c.n);
    case kFirst: return zr::FloodFindFirst(c.x, c.y, ListPointer(c.list), c.n);
    case kAll: return zr::FloodAll(c.x, c.y);
    default: return zr::RegionLabel(c.x, c.y);
    }
}

// --- the models, from the disassembly

int ModelFlood(int f, const Call &c)
{
    std::memset(Mem(kLitDistances), 0, kLitTiles * 4);
    if (f == kListed) {
        std::memset(Mem(kLitMarks), 0, kLitTiles * 4);
    }
    Wr<u32>(kLitFlag, 1);
    if (f == kListed && c.n != 0) { // from the last entry down; a tile listed twice keeps its first place
        for (u32 i = static_cast<u32>(c.n) - 1;; --i) {
            const s32 t = Rd<s32>(c.list + i * 4);
            if (t >= 0 && t < static_cast<s32>(kLitTiles)) {
                Wr<u32>(kLitMarks + static_cast<u32>(t) * 4, i + 1);
            }
            if (i == 0) {
                break;
            }
        }
    }
    const u32 first = Rd<u32>(kLitMapFirst);
    const u32 start = first + static_cast<u32>(c.y) * 228u + static_cast<u32>(c.x);
    const u32 count = Rd<u32>(kLitCount);
    Wr<u32>(kLitStart, start);
    Wr<u32>(kLitCount, count + 1);
    Wr<u32>(kLitDistances + start * 4, 1);
    Wr<u32>(kLitQueue, f == kAll ? start : Rd<u32>(kLitStart));
    Wr<u32>(kLitHead, 0);
    Wr<u32>(kLitTail, 1);
    const u32 target = Rd<u32>(kLitMapFirst) + static_cast<u32>(c.y2) * 228u + static_cast<u32>(c.x2);
    u32 tail = 1;
    for (;;) {
        const u32 at = Rd<u32>(kLitQueue + Rd<u32>(kLitHead) * 4);
        if (f == kReach && at == target) {
            break;
        }
        if (f == kListed) {
            const u32 m = Rd<u32>(kLitMarks + at * 4);
            if (m != 0) {
                return static_cast<s32>(m - 1) < 0 ? 0 : static_cast<s32>(m);
            }
        }
        if (f == kLast && c.n != 0) {
            for (u32 i = static_cast<u32>(c.n) - 1;; --i) {
                if (Rd<u32>(c.list + i * 4) == at) {
                    return static_cast<s32>(i) < 0 ? 0 : static_cast<s32>(i) + 1;
                }
                if (i == 0) {
                    break;
                }
            }
        }
        if (f == kFirst) {
            for (int i = 0; i < c.n; ++i) {
                if (Rd<u32>(c.list + static_cast<u32>(i) * 4) == at) {
                    return i + 1;
                }
            }
        }
        const u32 d = Rd<u32>(kLitDistances + at * 4) + 1;
        for (const u32 n : {at - 228u, at + 1u, at + 228u, at - 1u}) {
            if (Rd<u32>(kLitDistances + n * 4) == 0 && (Rd<u16>(kLitBits + n * 2) & kMasks[f]) != 0) {
                Wr<u32>(kLitDistances + n * 4, d);
                u32 t = Rd<u32>(kLitTail);
                Wr<u32>(kLitQueue + t * 4, n);
                t = t + 1 > 0xcb0f ? 0 : t + 1;
                Wr<u32>(kLitTail, t);
                tail = t;
            }
        }
        u32 h = Rd<u32>(kLitHead) + 1;
        h = static_cast<s32>(h) > 0xcb0f ? 0 : h;
        Wr<u32>(kLitHead, h);
        if (h == tail) {
            break;
        }
    }
    if (f == kReach) {
        return static_cast<s32>(target) >= 0 && Rd<u32>(kLitDistances + target * 4) != 0 ? 1 : 0;
    }
    return f == kAll ? static_cast<s32>(tail) : 0;
}

int ModelRegion(int tile, int label)
{
    u32 sub = Rd<u32>(kLitRegion + 8);
    std::memset(Mem(kLitRegionQueue), 0, 1000 * 4);
    Wr<u32>(kLitRegion + 0x10, 0);
    Wr<u32>(kLitRegion + 0xc, 0);
    const u8 l = static_cast<u8>(label);
    u32 eax = 0, at = static_cast<u32>(tile), q = 0, count = 1;
    for (;;) {
        eax = (eax & ~0xffu) | l;
        Wr<u8>(kLitSubTable + at, static_cast<u8>(sub));
        Wr<u8>(kLitLabels + at, l);
        u32 next = 0xffffffffu;
        for (u32 k = 0; k < 4; ++k) {
            const u32 n = Rd<u32>(kLitOffsets + k * 4) + at;
            eax = n;
            const u16 w = Rd<u16>(kLitBits + n * 2);
            const bool through = (w & 0x10c) != 0 && ((w & 8) == 0 || (Rd<u32>(kLitTerrain + n * 4) & 0x400) != 0) &&
                                 Rd<u8>(kLitLabels + n) == 0;
            if (!through) {
                continue;
            }
            Wr<u8>(kLitSubTable + n, static_cast<u8>(sub));
            Wr<u8>(kLitLabels + n, l);
            Wr<u32>(kLitRegion, Rd<u32>(kLitRegion) + 1);
            if (next == 0xffffffffu) {
                next = n;
                eax = Rd<u32>(kLitRegion + 4) + 1;
                Wr<u32>(kLitRegion + 4, eax);
            }
            else {
                Wr<u32>(kLitRegionQueue + q * 4, n);
                q = q + 1 < 1000 ? q + 1 : 0;
            }
        }
        if (next == 0xffffffffu) {
            eax = Rd<u32>(kLitRegion + 0x10);
            if (eax == q) {
                break;
            }
            next = Rd<u32>(kLitRegionQueue + eax * 4);
            ++eax;
            Wr<u32>(kLitRegion + 0x10, static_cast<s32>(eax) < 1000 ? eax : 0);
        }
        if (Rd<s32>(kLitRegion + 4) > 30) {
            ++sub;
            Wr<u32>(kLitRegion + 4, 0);
        }
        at = next;
        if (static_cast<s32>(next) < 0) {
            break;
        }
        const u32 was = count;
        eax = ++count;
        if (static_cast<s32>(was) >= 0xcb10) {
            break;
        }
    }
    Wr<u32>(kLitRegion + 0xc, q);
    Wr<u32>(kLitRegion + 8, sub);
    return static_cast<s32>(eax);
}

int Model(int f, const Call &c)
{
    return f == kRegion ? ModelRegion(c.x, c.y) : ModelFlood(f, c);
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;
int g_lastResult = 0;

// One call of ours and of the model on the same memory: the same eax, the same memory after, and (unless declared is
// false: a case that writes outside the declared memory on purpose) nothing changed outside the declared memory.
// The memory is left as ours left it.
bool Against(int f, const Call &c, bool declared = true)
{
    const ri::Replaced &reg = *kRegs[f];
    const std::vector<u8> before = Save();
    int got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = Ours(f, c);
        std::vector<long> &t = g_marks[f];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<u8> after = Save();
    Load(before);
    const int want = Model(f, c);
    const std::vector<u8> wantMem = Save();
    Load(after);
    const DWORD diff = Differs(after, wantMem, nullptr);
    const DWORD outside = declared ? Differs(before, after, &reg) : 0;
    const bool ok = got == want && diff == 0 && outside == 0;
    g_lastResult = got;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d, %d, n %d): result %d (model %d), first difference 0x%lx, first byte "
                        "outside the declared 0x%lx\n",
                        reg.name, c.x, c.y, c.x2, c.y2, c.n, got, want, static_cast<unsigned long>(diff),
                        static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the maps

int TileOf(int x, int y)
{
    return 229 + 228 * y + x;
}
void SetOpen(int f, u32 tile, bool open)
{
    const u32 mask = f == kRegion ? 0x10cu : kMasks[f];
    const u32 other = static_cast<u32>(g_rng() & 0xffffu) & ~mask;
    // 0x2000 is in none of the masks: a closed word is not 0 (the last ones are read as distances too).
    Wr<u16>(kLitBits + tile * 2, static_cast<u16>(open ? other | (mask & (0u - mask)) : other | 0x2000u));
}
// Everything zero, every tile closed, the queue's first words 7 (they are read as the distances past the table), the
// four offsets of the region labels in the exe's data.
void ClosedMap(int f)
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    Wr<u32>(kLitMapFirst, 229);
    for (u32 t = 0; t < kLitTiles; ++t) {
        SetOpen(f == kRegion ? kAll : f, t, false);
    }
    if (f == kRegion) {
        for (u32 t = 0; t < kLitTiles; ++t) {
            Wr<u16>(kLitBits + t * 2, 0);
        }
    }
    for (DWORD k = 0; k < 0x200; ++k) {
        Wr<u32>(kLitQueue + k * 4, 7);
    }
    Wr<u32>(kLitCount, 41);
    const s32 offsets[4] = {-228, 1, 228, -1};
    std::memcpy(Mem(kLitOffsets), offsets, sizeof offsets);
}
void FillMap(int f, int openOf100)
{
    ClosedMap(f);
    for (u32 t = 0; t < kLitTiles; ++t) {
        SetOpen(f, t, Rnd(1, 100) <= openOf100);
    }
}
void SetList(std::initializer_list<int> v)
{
    DWORD a = kLitList;
    for (const int x : v) {
        Wr<s32>(a, x);
        a += 4;
    }
}

// --- the fills: hand-written cases

void FloodHandCases(int f)
{
    const ri::Replaced &reg = *kRegs[f];
    char line[240];
    // A path (10, 5) (11, 5) (12, 5) (12, 6), and a side tile (10, 4).
    ClosedMap(f);
    for (const int t : {TileOf(10, 5), TileOf(11, 5), TileOf(12, 5), TileOf(12, 6), TileOf(10, 4)}) {
        SetOpen(f, static_cast<u32>(t), true);
    }
    const std::vector<u8> map = Save();
    const auto dist = [](int x, int y) { return Rd<u32>(kLitDistances + static_cast<DWORD>(TileOf(x, y)) * 4); };
    const auto queue = [](DWORD k) { return Rd<s32>(kLitQueue + k * 4); };
    Call c{10, 5, 12, 6, kLitList, 0};
    int r = Ours(f, c);
    if (f == kReach) {
        std::snprintf(line, sizeof line, "%s: a path of four tiles to the target: 1, the distances 1 .. 4", reg.name);
        Check(r == 1 && dist(12, 6) == 4 && Rd<u32>(kLitHead) == 4 && Rd<u32>(kLitTail) == 5, line);
    }
    else {
        std::snprintf(line, sizeof line, "%s: no list (n 0) or no end: the path filled, the queue run out (%d)", reg.name, r);
        Check(r == (f == kAll ? 5 : 0) && dist(12, 6) == 4 && dist(10, 4) == 2 && queue(0) == TileOf(10, 5) &&
                  queue(1) == TileOf(10, 4) && queue(2) == TileOf(11, 5) && Rd<u32>(kLitHead) == 5 &&
                  Rd<u32>(kLitTail) == 5 && Rd<u32>(kLitCount) == 42 && Rd<u32>(kLitFlag) == 1 &&
                  Rd<s32>(kLitStart) == TileOf(10, 5),
              line);
    }
    if (f == kListed || f == kLast || f == kFirst) {
        // The list (12, 6), (11, 5), junk, (11, 5) again, (10, 4): taken in the order (10, 5) (10, 4) (11, 5) ...
        Load(map);
        SetList({TileOf(12, 6), TileOf(11, 5), -5, TileOf(11, 5), TileOf(10, 4)});
        c.n = 5;
        r = Ours(f, c);
        std::snprintf(line, sizeof line, "%s: a list of five: (10, 4) is taken first, at place 5 (%d)", reg.name, r);
        Check(r == 5, line);
        Load(map);
        SetList({TileOf(12, 6), TileOf(11, 5), 0x7fffffff, TileOf(11, 5), TileOf(40, 40)});
        r = Ours(f, c);
        std::snprintf(line, sizeof line, "%s: (11, 5) listed twice: place %d (%s)", reg.name, r,
                      f == kLast ? "the last" : "the first");
        Check(r == (f == kLast ? 4 : 2), line);
        if (f == kListed) {
            Check(Rd<u32>(kLitMarks + static_cast<DWORD>(TileOf(11, 5)) * 4) == 2 &&
                      Rd<u32>(kLitMarks + static_cast<DWORD>(TileOf(40, 40)) * 4) == 5,
                  "flood_first_listed: the marks are the places + 1, the smaller one for a tile listed twice");
        }
        Load(map);
        SetList({TileOf(10, 5)});
        c.n = 1;
        r = Ours(f, c);
        std::snprintf(line, sizeof line, "%s: the start listed: 1 at once, nothing queued", reg.name);
        Check(r == 1 && Rd<u32>(kLitTail) == 1 && Rd<u32>(kLitHead) == 0, line);
    }
    if (f == kFirst) {
        Load(map);
        SetList({TileOf(10, 5)});
        c.n = -3;
        r = Ours(f, c);
        Check(r == 0, "flood_find_first: n below 0 compares nothing");
    }
}

// The marks the generic maps do not reach: the start outside the table (0x588d20), n below 0 found (0x58a6b3), list
// entries outside the table, a target the fill takes.
void FloodEdgeCases()
{
    char line[240];
    // Start (0, 227) = tile 0xcb11: its mark is read where the count of searches is.
    for (const u32 count : {0x90000000u, 0x7ffffffeu, 0x41u, 0xffffffffu}) {
        ClosedMap(kListed);
        Wr<u32>(kLitCount, count);
        Against(kListed, {0, 227, 0, 0, kLitList, 0});
        std::snprintf(line, sizeof line, "flood_first_listed: start on tile 0xcb11, the count 0x%lx: its mark is the "
                      "count + 1, %d", static_cast<unsigned long>(count), g_lastResult);
        const u32 m = count + 1;
        Check(g_lastResult == (static_cast<s32>(m - 1) < 0 ? 0 : static_cast<s32>(m)), line);
    }
    // n below 0 whose first place (n - 1) wraps into the list: 1 - 0x40000000 + 2 reads the list's third entry first.
    ClosedMap(kLast);
    SetOpen(kLast, static_cast<u32>(TileOf(20, 20)), true);
    SetList({7, 8, TileOf(20, 20), 9});
    Against(kLast, {20, 20, 0, 0, kLitList, 3 - 0x40000000});
    Check(g_lastResult == 0, "flood_find_last: n below 0, the start found at a place below 0: 0");
    ClosedMap(kLast);
    SetList({TileOf(20, 20)});
    Against(kLast, {20, 20, 0, 0, kLitList, 1});
    Check(g_lastResult == 1, "flood_find_last: n 1, the start found: 1");
    // Entries below 0 and past the table are not marked.
    ClosedMap(kListed);
    SetOpen(kListed, static_cast<u32>(TileOf(21, 20)), true);
    SetList({-1, static_cast<int>(kLitTiles), static_cast<int>(kLitTiles) - 1, 0, TileOf(21, 20)});
    Against(kListed, {20, 20, 0, 0, kLitList, 5});
    Check(g_lastResult == 5 && Rd<u32>(kLitMarks + (kLitTiles - 1) * 4) == 3 && Rd<u32>(kLitMarks) == 4,
          "flood_first_listed: -1 and 0xcb10 not marked, 0xcb0f and 0 marked");
    // A target off the map's start and below 0.
    ClosedMap(kReach);
    Against(kReach, {40, 40, 40, 40, 0, 0});
    Check(g_lastResult == 1, "flood_reach_17d: the start is the target, on a closed tile: 1");
    Against(kReach, {40, 40, -2, -2, 0, 0});
    Check(g_lastResult == 0, "flood_reach_17d: the target (-2, -2) as every caller gives it: 0");
    Against(kReach, {40, 40, 41, 40, 0, 0});
    Check(g_lastResult == 0, "flood_reach_17d: a target not reached: 0");
}

// Each mask bit by bit: whether a neighbour with only that bit is let through.
void MaskCases()
{
    bool ok = true;
    for (int f = kReach; f <= kAll; ++f) {
        for (int k = 0; k < 16; ++k) {
            ClosedMap(f);
            Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(21, 20)) * 2, static_cast<u16>(1 << k));
            const int got = Ours(f, {20, 20, 21, 20, kLitList, 0});
            const bool in = Rd<u32>(kLitDistances + static_cast<DWORD>(TileOf(21, 20)) * 4) == 2;
            ok = ok && in == (((kMasks[f] >> k) & 1) != 0) && (f != kReach || got == (in ? 1 : 0));
        }
    }
    Check(ok, "every fill: each of the 16 bits alone lets through exactly when it is in the mask");
}

// --- the region labels

// A region map: the tiles open (one of the bits 0x10c; with the bit 8 the terrain decides), the rest without them;
// the outer ring of the table closed, so that nothing leaves it.
void RegionMap(int openOf100)
{
    ClosedMap(kRegion);
    for (u32 t = 0; t < kLitTiles; ++t) {
        const u32 x = t % 228, y = t / 228;
        const bool edge = x == 0 || y == 0 || x == 227 || y == 227;
        u16 w = static_cast<u16>(g_rng() & 0xfef3u); // none of the bits 0x10c
        if (!edge && Rnd(1, 100) <= openOf100) {
            w = static_cast<u16>(w | static_cast<u16>(Pick({4, 0x100, 0x10c, 8, 8, 0xc})));
        }
        Wr<u16>(kLitBits + t * 2, w);
        Wr<u32>(kLitTerrain + t * 4, static_cast<u32>(g_rng()) & (Rnd(0, 1) ? 0xffffffffu : ~0x400u));
        Wr<u8>(kLitLabels + t, static_cast<u8>(Rnd(0, 6) ? 0 : Rnd(1, 255)));
        Wr<u8>(kLitSubTable + t, static_cast<u8>(g_rng()));
    }
    Wr<u32>(kLitRegion, static_cast<u32>(Rnd(0, 50)));
    Wr<u32>(kLitRegion + 4, static_cast<u32>(Pick({0, 0, 29, 31, -5})));
    Wr<u32>(kLitRegion + 8, static_cast<u32>(Rnd(0, 300)));
}
int Interior()
{
    return TileOf(Rnd(0, 225), Rnd(0, 225)); // the table's columns and rows 1 .. 226
}

void RegionCases()
{
    char line[240];
    // One tile alone: labelled, nothing else; eax the head read on the empty queue.
    ClosedMap(kRegion);
    const u32 t0 = static_cast<u32>(TileOf(50, 50));
    Wr<u32>(kLitRegion + 8, 0x1234);
    Against(kRegion, {static_cast<int>(t0), 0x307, 0, 0, 0, 0});
    Check(g_lastResult == 0 && Rd<u8>(kLitLabels + t0) == 7 && Rd<u8>(kLitSubTable + t0) == 0x34 &&
              Rd<u32>(kLitRegion + 8) == 0x1234,
          "region_label: a tile alone: its label's low byte and the sub-label's, eax 0");
    // A row of 40 tiles from the west end: each the next of the one before; past 30 in a row the sub-label goes up.
    ClosedMap(kRegion);
    for (int x = 0; x < 40; ++x) {
        Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(60 + x, 60)) * 2, 0x100);
    }
    Wr<u32>(kLitRegion, 1);
    Against(kRegion, {TileOf(60, 60), 9, 0, 0, 0, 0});
    std::snprintf(line, sizeof line, "region_label: a row of 40: size 40, the sub-label once up (%lu), eax %d",
                  static_cast<unsigned long>(Rd<u32>(kLitRegion + 8)), g_lastResult);
    Check(Rd<u32>(kLitRegion) == 40 && Rd<u32>(kLitRegion + 8) == 1 && Rd<u8>(kLitSubTable + TileOf(99, 60)) == 1 &&
              Rd<u8>(kLitSubTable + TileOf(60, 60)) == 0,
          line);
    // The bit 8: only where the terrain has 0x400.
    ClosedMap(kRegion);
    Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(61, 60)) * 2, 8);
    Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(60, 61)) * 2, 8);
    Wr<u32>(kLitTerrain + static_cast<DWORD>(TileOf(60, 61)) * 4, 0x400);
    Against(kRegion, {TileOf(60, 60), 2, 0, 0, 0, 0});
    Check(Rd<u8>(kLitLabels + TileOf(61, 60)) == 0 && Rd<u8>(kLitLabels + TileOf(60, 61)) == 2,
          "region_label: with the bit 8 a tile goes in only with the terrain's 0x400");
    // A label whose low byte is 0 never marks a tile as done: two tiles pass the turn until the count, eax 0xcb11.
    ClosedMap(kRegion);
    Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(70, 70)) * 2, 4);
    Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(71, 70)) * 2, 4);
    Against(kRegion, {TileOf(70, 70), 0x100, 0, 0, 0, 0});
    std::snprintf(line, sizeof line, "region_label: label 0x100 on two tiles: 0xcb10 rounds, eax 0x%x", g_lastResult);
    Check(g_lastResult == 0xcb11, line);
    // The same on a large open square: the ring of 1000 overflows, head and tail go round.
    ClosedMap(kRegion);
    for (int y = 10; y < 210; ++y) {
        for (int x = 10; x < 210; ++x) {
            Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(x, y)) * 2, 0x104);
        }
    }
    const std::vector<u8> square = Save();
    Against(kRegion, {TileOf(100, 100), 0, 0, 0, 0, 0});
    Load(square);
    Against(kRegion, {TileOf(100, 100), 77, 0, 0, 0, 0});
    std::snprintf(line, sizeof line, "region_label: a square of 200 x 200 labelled 77 from its middle: size %lu "
                  "(at most 39999: the ring overflows and tiles waiting in it are lost)",
                  static_cast<unsigned long>(Rd<u32>(kLitRegion)));
    Check(Rd<u32>(kLitRegion) <= 39999, line);
    // A square of 80 x 80 from its middle: every tile but the start counted, the head goes round once.
    ClosedMap(kRegion);
    for (int y = 10; y < 90; ++y) {
        for (int x = 10; x < 90; ++x) {
            Wr<u16>(kLitBits + static_cast<DWORD>(TileOf(x, y)) * 2, 0x104);
        }
    }
    Against(kRegion, {TileOf(50, 50), 77, 0, 0, 0, 0});
    Check(Rd<u32>(kLitRegion) == 6399 && Rd<u8>(kLitLabels + TileOf(89, 89)) == 77,
          "region_label: a square of 80 x 80 labelled 77 from its middle: size 6399, the far corner labelled");
    // The next tile below 0 (a tile of the first row, its north neighbour open before the table): the fill stops
    // there. That neighbour's two bytes are written before the tables, in the row declared before them.
    ClosedMap(kRegion);
    for (u32 t = 0; t < kLitTiles; ++t) { // the sub-labels at random but the one read as tile -223's label
        Wr<u8>(kLitSubTable + t, static_cast<u8>(Rnd(1, 255)));
    }
    Wr<u8>(kLitLabels - 223, 0);
    Wr<u16>(kLitBits + 5 * 2, 0x100);
    Wr<u16>(kLitBits + static_cast<DWORD>(5 - 228) * 2, 0x100);
    Against(kRegion, {5, 3, 0, 0, 0, 0});
    std::snprintf(line, sizeof line, "region_label: from tile 5 north to tile -223: labelled, the fill stops, eax the "
                  "west neighbour 4 (%d)", g_lastResult);
    Check(Rd<u8>(kLitLabels - 223) == 3 && Rd<u32>(kLitRegion) == 1 && g_lastResult == 4, line);
    // A neighbour at -1 taken next looks like no next tile: the queue is read instead.
    ClosedMap(kRegion);
    Wr<u16>(kLitBits + 0 * 2, 0x100);
    Wr<u16>(kLitBits + static_cast<DWORD>(-1) * 2, 0x100);
    Against(kRegion, {0, 3, 0, 0, 0, 0});
    Check(Rd<u8>(kLitLabels - 1) == 3, "region_label: from tile 0 west to tile -1: labelled, then taken as none");
    // A tile of the last row, its south neighbour open past the table: that neighbour's label is written past the
    // labels, in the row declared after them.
    ClosedMap(kRegion);
    const u32 last = 228 * 227 + 5;
    Wr<u16>(kLitBits + last * 2, 0x100);
    Wr<u16>(kLitBits + (last + 228) * 2, 0x100);
    Against(kRegion, {static_cast<int>(last), 3, 0, 0, 0, 0});
    std::snprintf(line, sizeof line, "region_label: from the last row south past the table: labelled past the labels "
                  "(%u), size 1, the start not counted (%lu)", Rd<u8>(kLitLabels + last + 228),
                  static_cast<unsigned long>(Rd<u32>(kLitRegion)));
    Check(Rd<u8>(kLitLabels + last + 228) == 3 && Rd<u32>(kLitRegion) == 1, line);
    // Random maps.
    for (int e = 0; e < 30; ++e) {
        RegionMap(Pick({55, 70, 85, 95}));
        for (int i = 0; i < 8; ++i) {
            const int tile = Interior();
            const int label = Pick({Rnd(1, 255), Rnd(1, 255), Rnd(0x100, 0x7fffffff), 0});
            Against(kRegion, {tile, label, 0, 0, 0, 0});
        }
    }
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
        BYTE bytes[8];
        int args, marks, writes;
    } regs[kFns] = {
        {"flood_reach_17d", 0x5883e0, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, 4, 34, 5},
        {"flood_first_listed", 0x588b20, {0x53, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00}, 4, 40, 6},
        {"flood_find_last", 0x58a4d0, {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}, 4, 36, 5},
        {"flood_find_first", 0x58a8c0, {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}, 4, 34, 5},
        {"flood_all", 0x58b3c0, {0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00, 0x00, 0x33}, 2, 28, 5},
        {"region_label", 0x492120, {0x51, 0x53, 0x8b, 0x1d, 0x88, 0xd8, 0x91, 0x00}, 2, 26, 2},
    };
    const struct {
        DWORD address, size;
    } floodWrites[] = {{0x10790d0, 0x33360}, {0x10ac0a0, 0x32c40}, {0x102d1c4, 4}, {0x102d1f4, 12}, {0x10df2c0, 4}},
      regionWrites[] = {{0x91d880, 0xfb4}, {0xc42778 - 0xe4, 0xe4 + 2 * 0xcb10 + 0xe4}};
    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced &r = *kRegs[f];
        bool ok = std::strcmp(r.name, regs[f].name) == 0 && r.address == regs[f].address &&
                  std::memcmp(r.expect, regs[f].bytes, 8) == 0 && r.convention.conv == ri::Conv::kCdecl &&
                  r.convention.args == regs[f].args && r.impl.kind == ri::Kind::kStateful &&
                  r.compare.mask == 0xffffffffu && r.branches.count == regs[f].marks && r.calls.count == 0 &&
                  r.impl.writeCount == regs[f].writes;
        const int skip = f == kListed ? 1 : 0; // the list's marks come first
        if (f == kListed) {
            ok = ok && r.impl.writes[0].address == 0xffa580 && r.impl.writes[0].size == 0x32c40;
        }
        for (int k = 0; ok && k + skip < r.impl.writeCount; ++k) {
            const ri::Region &w = r.impl.writes[k + skip];
            ok = f == kRegion ? w.address == regionWrites[k].address && w.size == regionWrites[k].size
                              : w.address == floodWrites[k].address && w.size == floodWrites[k].size;
            ok = ok && w.count == 1;
        }
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, stateful (the declared memory), the "
                      "whole eax, no callees, %d marks", regs[f].name, static_cast<unsigned long>(regs[f].address),
                      regs[f].args, regs[f].marks);
        Check(ok, line);
    }

    for (int f = kReach; f <= kAll; ++f) {
        FloodHandCases(f);
    }
    FloodEdgeCases();
    MaskCases();
    RegionCases();

    // Random maps: starts anywhere near the map, targets and lists near the start, anywhere, or never reached.
    for (int f = kReach; f <= kAll; ++f) {
        for (int epoch = 0; epoch < 6; ++epoch) {
            FillMap(f, Pick({80, 65, 90}));
            for (int i = 0; i < 12; ++i) {
                const int x = Rnd(-1, 224), y = Rnd(-1, 224);
                Call c{x, y, Rnd(0, 1) ? Rnd(0, 224) : x + Rnd(-5, 5), Rnd(0, 1) ? Rnd(0, 224) : y + Rnd(-5, 5),
                       kLitList, Pick({0, 1, 3, 8, 40})};
                for (int k = 0; k < 40; ++k) {
                    const int close = TileOf(x + Rnd(-8, 8), y + Rnd(-8, 8));
                    Wr<s32>(kLitList + static_cast<DWORD>(k) * 4,
                            Pick({close, close, TileOf(Rnd(0, 224), Rnd(0, 224)), -7, 0x10000}));
                }
                Against(f, c);
            }
            Against(f, {Rnd(0, 224), Rnd(0, 224), 300, -300, kLitList, 0});
        }
        // Open everywhere: the queue goes round, with no end on the way. Which neighbour is the one at the tail's last
        // place depends on the start and on the mask (a mask with the bit 1 lets through the tiles past the table,
        // whose words are the odd distances), so there are five setups; together they make each of the four the one
        // for every mask (found by running the fills over the starts on the table's edges).
        const struct {
            int x, y, closed;
        } setups[] = {{112, -1, -1}, {-1, -1, -1}, {-1, 227, -1}, {-1, 227, 115}, {113, -1, -1}};
        for (const auto &s : setups) {
            FillMap(f, 100);
            if (s.closed >= 0) {
                SetOpen(f, static_cast<u32>(s.closed), false);
            }
            Wr<s32>(kLitList, -9);
            Against(f, {s.x, s.y, 300, -300, kLitList, f == kListed || f == kFirst ? 1 : 0});
        }
    }
    char line[300];
    std::snprintf(line, sizeof line, "%ld calls against the model (the answer, all the memory, only the declared bytes "
                  "written unless the case says so), %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0, line);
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
