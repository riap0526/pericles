// Offline test of games/zeus/reimpl/map/resource_tiles (0x49f120, 0x4a85b0, 0x4a86e0, 0x48cdb0), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no
// DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record their arguments (a flood also what is in the list it gets), answer with bits above
// al set where only al is looked at, and write what the real ones may write; the floods choose an entry and its
// distance by the case, so that a batch may find nothing, something farther, or something nearer. Hand-written cases
// with literals (among them the two oddities of the original: nothing found when the last tile put in the list fills a
// batch exactly, and an ore's list that goes past a full batch); random maps, small ones and ones with several
// batches, against a second model: eax, all of the memory, the calls, only declared bytes written, every branch mark
// reached. Half of the random cases have the two lists and the figures at another place, their old places filled with
// rubbish.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/map/resource_tiles.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitStands = 0xb16bb4, kLitTargets = 0xb1aa34, kLitListsEnd = 0xb1e8b4;
constexpr u32 kLitFigures = 0xdbd788, kLitFigureSize = 0x184, kLitFiguresEnd = kLitFigures + 2000 * kLitFigureSize;
constexpr u32 kListPlace = 0x820000, kFigurePlace = 0x830000; // where they go in the moved cases
constexpr u32 kLitTerrain = 0xcce128, kLitFigureGrid = 0xd0d878, kLitGrowth = 0xc1c648;
constexpr u32 kLitFirsts = 0xda2bd0, kLitEnds = 0xda2840, kLitStarts = 0xda24b0;
constexpr u32 kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitStart = 0xda2f80;
constexpr u32 kLitAround = 0xda2470, kLitY = 0xf13940, kLitX = 0xf13944, kLitLeft = 0xb1e8f0, kLitGone = 0xb1e8f2;
constexpr u32 kLitDistance = 0x1079460, kLitOffsets = 0x5d9240;
constexpr u32 kWorkedFn = 0x4a8650, kNextFn = 0x4a85f0, kGrowthFn = 0x49f120, kCountFn = 0x4a6ca0;
constexpr u32 kFirstFn = 0x588b20, kLastFn = 0x58a4d0, kFindFn = 0x4a85b0, kFindInFn = 0x4a86e0;
constexpr u32 kOutX = 0x650100, kOutY = 0x650104;
constexpr s32 kAround[8] = {-228, -227, 1, 229, 228, 227, -1, -229};

bool g_there = false;
u32 Stands()
{
    return g_there ? kListPlace : kLitStands;
}
u32 Fig(s32 n, u32 field)
{
    return (g_there ? kFigurePlace : kLitFigures) + static_cast<u32>(n) * kLitFigureSize + field;
}

const core::site::MovedRange kMoved[] = {{kLitStands, kLitListsEnd, kListPlace - kLitStands},
                                         {kLitFigures, kLitFiguresEnd, kFigurePlace - kLitFigures}};
void MoveTables(bool there)
{
    if (there == g_there) {
        return;
    }
    for (const core::site::MovedRange &m : kMoved) {
        const u32 to = m.from + m.shift, size = m.to - m.from;
        std::memcpy(Mem(there ? to : m.from), Mem(there ? m.from : to), size);
        std::memset(Mem(there ? m.from : to), 0x3e, size);
    }
    g_there = there;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 2 : 0;
    core::site::g_movedLow = there ? kLitStands : 0;
    core::site::g_movedHigh = there ? kLitFiguresEnd : 0;
}

// --- the callees

u32 g_worked = 3;   // one in so many tiles is worked on already (0: none)
bool g_one = false; // every tile has exactly one neighbour to stand on
u32 g_missed = 4;   // one in so many floods reaches nothing (0: none)
u32 g_far = 12000;  // the distances are below this

int __cdecl FakeWorked(int tile, int type)
{
    Record(kWorkedFn, 0, static_cast<u32>(tile), static_cast<u32>(type));
    const u32 h = Hash(static_cast<u32>(tile), 21);
    return static_cast<int>(AlIn(h, g_worked && h % g_worked == 0 ? 1 : 0));
}
int __cdecl FakeNext(int tile, int direction)
{
    Record(kNextFn, 0, static_cast<u32>(tile), static_cast<u32>(direction));
    const u32 h = Hash(static_cast<u32>(tile), 22);
    const u32 open = g_one ? 1u << (h & 7) : h >> 8;
    for (int d = direction + 1; d < 8; ++d) {
        if (open >> d & 1) {
            return d;
        }
    }
    return -1;
}
int __cdecl FakeGrowth(int tile, int threshold)
{
    Record(kGrowthFn, 0, static_cast<u32>(tile), static_cast<u32>(threshold));
    const u32 h = Hash(static_cast<u32>(tile), 23);
    for (u32 i = 0; i < 8; ++i) {
        Wr<u32>(kLitAround + 4 * i, h & 1 ? 1 : h >> (i + 1) & 1);
    }
    return static_cast<int>(h);
}
int __cdecl FakeCount()
{
    Record(kCountFn, 0);
    int n = 0;
    for (u32 i = 0; i < 8; ++i) {
        n += Rd<u32>(kLitAround + 4 * i) != 0;
    }
    return n;
}
int Flood(u32 who, int x, int y, const int *list, int n)
{
    const u32 at = Where(list) - core::site::g_imageShift;
    u32 inside = 0;
    for (int i = 0; i < n; ++i) {
        inside = inside * 31u + Rd<u32>(at + 4u * static_cast<u32>(i));
    }
    Record(who, at, Hash(static_cast<u32>(x), static_cast<u32>(y)), static_cast<u32>(n), inside);
    const u32 h = Hash(inside, static_cast<u32>(n));
    if (n == 0 || (g_missed && h % g_missed == 0)) {
        return 0;
    }
    const u32 chosen = (h >> 4) % static_cast<u32>(n);
    Wr<u32>(kLitDistance + 4 * Rd<u32>(at + 4 * chosen), Hash(inside, 24) % g_far);
    return static_cast<int>(chosen + 1);
}
int __cdecl FakeFirst(int x, int y, const int *list, int n)
{
    return Flood(kFirstFn, x, y, list, n);
}
int __cdecl FakeLast(int x, int y, const int *list, int n)
{
    return Flood(kLastFn, x, y, list, n);
}
int g_answers = 0; // the bits of the rounds that find something
int g_round = 0;
int __cdecl FakeFind(int x, int y, int growth, int kind, int *outX, int *outY, int flag)
{
    Record(kFindFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(growth), static_cast<u32>(kind));
    Record(kFindFn, 1, static_cast<u32>(flag));
    // The caller's own places: two different ones.
    if (outX == outY || !outX || !outY) {
        Check(false, "two places to write to");
        return 0;
    }
    *outX = 0x7777;
    *outY = 0x8888;
    Wr<u32>(kLitX, Hash(static_cast<u32>(x), 25));
    Wr<u32>(kLitY, Hash(static_cast<u32>(y), 26));
    return g_answers >> g_round++ & 1 ? 0x100 : 0; // al is not the answer
}
int __cdecl FakeFindIn(int x, int y, int growth, int kind, int x0, int y0, int x1, int y1, int *outX, int *outY,
                       int flag)
{
    Record(kFindInFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(growth), static_cast<u32>(kind));
    Record(kFindInFn, 1, static_cast<u32>(x0), static_cast<u32>(y0), static_cast<u32>(x1), static_cast<u32>(y1));
    Record(kFindInFn, 2, Where(outX), Where(outY), static_cast<u32>(flag));
    return static_cast<int>(Hash(static_cast<u32>(x), 27));
}

// --- the models

struct Search {
    int x, y, growth;
    u32 kind;
    int x0, y0, x1, y1, flag;
};

s32 Row(s32 offset) // toward 0
{
    return offset < 0 ? -(-offset / 228) : offset / 228;
}
bool Beside(u32 kind)
{
    return kind == 0x100002 || kind == 0x200002 || kind == 0x300000;
}
void Report(u32 kind, u32 stand, u32 target)
{
    const s32 start = Rd<s32>(kLitStart);
    const s32 s = static_cast<s32>(stand) - start, t = Beside(kind) ? static_cast<s32>(target) - start : s;
    Wr<s32>(kLitX, s - 228 * Row(s));
    Wr<s32>(kLitY, Row(s));
    Wr<s32>(kOutX, t - 228 * Row(t));
    Wr<s32>(kOutY, Row(t));
}

// Whether the tile is to be looked at no further, taken, or left with nothing added.
std::vector<std::pair<u32, bool>> Taken(const Search &q, u32 type, u32 tile) // (tile to stand on, with a target)
{
    std::vector<std::pair<u32, bool>> v;
    const u32 terrain = Rd<u32>(kLitTerrain + 4 * tile);
    const bool tree = q.kind == 0x20000 || q.kind == 0x120000;
    const u32 mask = tree ? 0x120000 : (Beside(q.kind) ? 0x300002 : q.kind);
    if (terrain & 0x80000 || (terrain & mask & ~0x10000000u) != q.kind) {
        return v;
    }
    for (s32 f = Rd<s16>(kLitFigureGrid + 2 * tile); f != 0; f = Rd<s16>(Fig(f, 8))) {
        if (Rd<u8>(Fig(f, 10)) == type) {
            return v;
        }
    }
    const int grown = Rd<u8>(kLitGrowth + tile);
    if (grown < q.growth) {
        return v;
    }
    if (Beside(q.kind)) {
        if (!(FakeWorked(static_cast<int>(tile), static_cast<int>(type)) & 0xff)) {
            for (int d = -1; (d = FakeNext(static_cast<int>(tile), d)) != -1;) {
                const u32 stand = tile + static_cast<u32>(Rd<s32>(kLitOffsets + 4 * static_cast<u32>(d)));
                if (Rd<u8>(Fig(Rd<s16>(kLitFigureGrid + 2 * stand), 10)) != type) {
                    v.push_back({stand, true});
                }
            }
        }
        return v;
    }
    bool take = true;
    if (tree) {
        if (grown == 0 || (grown == 100 && !(q.flag & 0xff))) {
            FakeGrowth(static_cast<int>(tile), grown);
            take = FakeCount() >= 8;
        }
        else if (grown == 255) {
            for (const s32 d : kAround) {
                take = take && (Rd<u32>(kLitTerrain + 4 * (tile + static_cast<u32>(d))) & 0x120000) == q.kind;
            }
        }
    }
    if (take) {
        v.push_back({tile, false});
    }
    return v;
}

int ModelFindIn(const Search &q)
{
    const bool tree = q.kind == 0x20000 || q.kind == 0x120000;
    if (!tree && !Beside(q.kind) && Rd<u8>(kLitLeft) == 0) {
        return 0;
    }
    const u32 type = tree || Beside(q.kind) ? 0x3e : 0x37;
    const u32 stands = Stands(), targets = stands + 16000;
    u32 n = 0;
    s32 nearest = 10000;
    u32 found = 0;
    bool done = false;
    const auto at = [&](int k) { return static_cast<const int *>(static_cast<void *>(Mem(stands))) + k; };
    for (s32 y = q.y0; y < q.y1; ++y) {
        const u32 r = 4 * static_cast<u32>(y);
        const s32 first = Rd<s32>(kLitFirsts + r), end = std::min(Rd<s32>(kLitEnds + r), q.x1);
        u32 tile = first > q.x0 ? Rd<u32>(kLitStarts + r)
                                : static_cast<u32>(Rd<s32>(kLitStart) + 228 * y + q.x0);
        for (s32 x = std::max(first, q.x0); x < end; ++x, ++tile) {
            for (const auto &[stand, beside] : Taken(q, type, tile)) {
                Wr<u32>(stands + 4 * n, stand);
                if (beside) {
                    Wr<u32>(targets + 4 * n, tile);
                }
                ++n;
            }
            if (n == 3999) {
                if (const int k = FakeFirst(q.x, q.y, at(0), 3999)) {
                    const u32 stand = Rd<u32>(stands + 4 * static_cast<u32>(k - 1));
                    const s32 distance = Rd<s32>(kLitDistance + 4 * stand);
                    if (distance < nearest) {
                        nearest = distance;
                        found = stand;
                        Report(q.kind, stand, Rd<u32>(targets + 4 * static_cast<u32>(k - 1)));
                    }
                }
                n = 0;
            }
        }
    }
    if (n != 0) {
        const int k = tree ? FakeLast(q.x, q.y, at(0), static_cast<int>(n))
                           : FakeFirst(q.x, q.y, at(0), static_cast<int>(n));
        if (k) {
            const u32 stand = Rd<u32>(stands + 4 * static_cast<u32>(k - 1));
            if (Rd<s32>(kLitDistance + 4 * stand) < nearest) {
                Report(q.kind, stand, Rd<u32>(targets + 4 * static_cast<u32>(k - 1)));
            }
            done = true;
        }
        done = done || found != 0;
    }
    if (!done) {
        if (Beside(q.kind)) {
            Wr<u8>(kLitGone, 1);
        }
        else if (q.kind == 1) {
            Wr<u8>(kLitLeft, 0);
        }
    }
    return done;
}

int ModelGrowth(int tile, int threshold)
{
    u32 is = 0;
    for (u32 i = 0; i < 8; ++i) {
        is = Rd<u8>(kLitGrowth + static_cast<u32>(tile + kAround[i])) <= (threshold & 0xff);
        Wr<u32>(kLitAround + 4 * i, is);
    }
    return static_cast<int>(is);
}

int ModelExists(int kind, int x, int y)
{
    const u32 keptX = Rd<u32>(kLitX), keptY = Rd<u32>(kLitY);
    const bool tree = kind == 0x20000 || kind == 0x120000;
    int a = 0, b = 0;
    u32 eax = 0;
    if (tree) {
        static constexpr int kRounds[4][2] = {{0xfe, 0}, {0x63, 0}, {0, 0}, {0x63, 1}};
        for (int i = 0; i < 4 && eax == 0; ++i) {
            eax = static_cast<u32>(FakeFind(x, y, kRounds[i][0], kind, &a, &b, kRounds[i][1]));
        }
    }
    else {
        eax = static_cast<u32>(FakeFind(x, y, 0, kind, &a, &b, 0));
    }
    Wr<u32>(kLitX, keptX);
    Wr<u32>(kLitY, keptY);
    if (eax != 0) {
        return static_cast<int>(eax | 1);
    }
    return tree ? static_cast<int>(keptY & ~0xffu) : 0;
}

// --- one call each

enum { kGrowth, kFind, kFindIn, kExists };

int *Out(u32 a)
{
    return static_cast<int *>(Self(a));
}
bool Growth(int tile, int threshold, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kGrowth, [=] { return zr::TileNeighborsGrowthAtMost(tile, threshold); },
                   [=](u32) { return ModelGrowth(tile, threshold); }, what, want);
}
bool Find(int x, int y, int growth, int kind, int flag, const char *what = nullptr)
{
    return Compare(
        kFind, [=] { return zr::ResourceTileFindNearest(x, y, growth, kind, Out(kOutX), Out(kOutY), flag); },
        [=](u32) {
            return FakeFindIn(x, y, growth, kind, 0, 0, Rd<s32>(kLitWidth), Rd<s32>(kLitHeight), Out(kOutX), Out(kOutY),
                              flag);
        },
        what);
}
// past: bytes after the second list that an overfull one of the original's runs into.
bool FindIn(const Search &q, const char *what = nullptr, const u32 *want = nullptr, u32 past = 0)
{
    return Compare(
        kFindIn,
        [&q] {
            return zr::ResourceTileFindNearestIn(q.x, q.y, q.growth, static_cast<int>(q.kind), q.x0, q.y0, q.x1, q.y1,
                                                 Out(kOutX), Out(kOutY), q.flag);
        },
        [&q](u32) { return ModelFindIn(q); }, what, want,
        {{kOutX, 8}, {Stands(), 32000 + past}});
}
bool Exists(int kind, int x, int y, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kExists,
                   [=] {
                       g_round = 0;
                       return zr::ResourceTileExists(kind, x, y);
                   },
                   [=](u32) {
                       g_round = 0;
                       return ModelExists(kind, x, y);
                   },
                   what, want);
}

// --- the cases

// A square map whose first tile is start, every row full.
void Plain(int width, int height, s32 start)
{
    Wr<s32>(kLitWidth, width);
    Wr<s32>(kLitHeight, height);
    Wr<s32>(kLitStart, start);
    for (int y = 0; y < height; ++y) {
        const u32 r = 4 * static_cast<u32>(y);
        Wr<s32>(kLitFirsts + r, 0);
        Wr<s32>(kLitEnds + r, width);
        Wr<s32>(kLitStarts + r, start + 228 * y);
    }
}
void ClearGrids()
{
    std::memset(Mem(kLitTerrain), 0, 228 * 228 * 4);
    std::memset(Mem(kLitFigureGrid), 0, 228 * 228 * 2);
    std::memset(Mem(kLitGrowth), 0, 228 * 228);
}
u32 Tile(int x, int y)
{
    return static_cast<u32>(Rd<s32>(kLitStart) + 228 * y + x);
}
void Terrain(int width, int height, u32 bits)
{
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            Wr<u32>(kLitTerrain + 4 * Tile(x, y), bits);
        }
    }
}

void Hand()
{
    ClearGrids();
    Plain(10, 5, 229);
    g_worked = 0;
    g_missed = 0;
    g_one = true;
    g_far = 100;
    Wr<u8>(kLitLeft, 1);
    Wr<u8>(kLitGone, 0);
    // One tile of the kind 1 at (3, 2).
    Wr<u32>(kLitTerrain + 4 * Tile(3, 2), 1);
    Wr<u32>(kOutX, 0xdead);
    u32 want = 1;
    FindIn({1, 1, 0, 1, 0, 0, 10, 5, 0}, "one tile of the kind 1", &want);
    Check(Rd<s32>(kLitX) == 3 && Rd<s32>(kLitY) == 2 && Rd<s32>(kOutX) == 3 && Rd<s32>(kOutY) == 2, "it is (3, 2)");
    Check(Rd<u32>(Stands()) == 229 + 2 * 228 + 3 && Rd<u8>(kLitLeft) == 1, "its tile in the list, the byte kept");
    want = 0;
    FindIn({1, 1, 0, 1, 4, 0, 10, 5, 0}, "the same, looked for from column 4 on", &want);
    Check(Rd<u8>(kLitLeft) == 0, "none left");
    FindIn({1, 1, 0, 1, 0, 0, 10, 5, 0}, "none left: nothing done", &want);
    Check(g_made.empty(), "no flood");
    Wr<u8>(kLitLeft, 1);
    FindIn({1, 1, 1, 1, 0, 0, 10, 5, 0}, "a growth of 1 asked for", &want);
    // The same tile as ore: from the one free neighbour.
    Wr<u32>(kLitTerrain + 4 * Tile(3, 2), 0x10200002);
    want = 1;
    FindIn({1, 1, 0, 0x200002, 0, 0, 10, 5, 0}, "ore, worked on from beside", &want);
    Check(Rd<s32>(kOutX) == 3 && Rd<s32>(kOutY) == 2 &&
              (Rd<s32>(kLitX) != 3 || Rd<s32>(kLitY) != 2) && Rd<u32>(Stands() + 16000) == Tile(3, 2),
          "the ore through the pointers, the tile beside it in 0xf13944 and 0xf13940");
    // The type of figure 0 is read for a tile without a figure.
    Wr<u8>(Fig(0, 10), 0x3e);
    want = 0;
    FindIn({1, 1, 0, 0x200002, 0, 0, 10, 5, 0}, "the empty tile beside it, with figure 0 of the type", &want);
    Check(Rd<u8>(kLitGone) == 1, "none found from beside");
    Wr<u8>(Fig(0, 10), 0);
    // An empty map.
    Wr<u8>(kLitGone, 0);
    FindIn({1, 1, 0, 0x300000, 0, 0, 0, 0, 0}, "a map of size 0", &want);
    Check(Rd<u8>(kLitGone) == 1, "none found");

    // 3,999 = 93 * 43 tiles: one batch, closed by the last tile. It is found, and 0 comes back.
    ClearGrids();
    Plain(93, 43, 229);
    Terrain(93, 43, 1);
    Wr<u8>(kLitLeft, 1);
    Wr<u32>(kOutX, 0xdead);
    want = 0;
    FindIn({1, 1, 0, 1, 0, 0, 93, 43, 0}, "exactly one full batch", &want);
    Check(g_made.size() == 1 && Rd<u32>(kOutX) < 93 && Rd<u8>(kLitLeft) == 0, "found, written, and still none");
    Wr<u8>(kLitLeft, 1);
    Wr<u32>(kLitTerrain + 4 * Tile(5, 5), 0);
    want = 1;
    FindIn({1, 1, 0, 1, 0, 0, 93, 43, 0}, "one tile less", &want);
    Check(g_made.size() == 1 && g_made[0].args[1] == 3998, "3,998 in the last batch");

    // Ore whose tiles have several free neighbours each: 3,998 entries, then 4,000 or more: the batch is
    // never closed, the first list's entries from number 4,000 on run into the second list, and the second one's past
    // its end (the original writes there too; that memory is not declared).
    ClearGrids();
    Plain(100, 41, 229);
    g_one = false;
    u32 entries = 0;
    for (int y = 0; y < 41; ++y) {
        for (int x = 0; x < 100; ++x) {
            const u32 tile = Tile(x, y);
            u32 free = 0;
            for (int d = -1; (d = FakeNext(static_cast<int>(tile), d)) != -1;) {
                ++free;
            }
            // Fill up to 3,998 exactly, then past it with at least two at once; then only a few more.
            const bool take = entries + free <= 3998 ? entries + free != 3997 : (entries == 3998 && free >= 4);
            if (take) {
                Wr<u32>(kLitTerrain + 4 * tile, 0x300000);
                entries += free;
            }
        }
    }
    g_made.clear();
    want = 1;
    FindIn({1, 1, 0, 0x300000, 0, 0, 100, 41, 0}, "ore past a full batch", &want, 64);
    u32 most = 0;
    for (const Made &m : g_made) {
        most = m.who == kFirstFn ? std::max(most, m.args[1]) : most;
    }
    Check(entries > 3999 && most == entries, "one batch with more than 3,999 entries, given to the flood as it is");

    // The four rounds for trees.
    Wr<u32>(kLitY, 0x12345678);
    Wr<u32>(kLitX, 0x9abcdef0);
    for (int bits = 0; bits < 16; ++bits) {
        g_answers = bits;
        want = bits ? 0x101 : 0x12345600;
        Exists(0x20000, 4, 5, "a tree in four rounds", &want);
        const std::size_t rounds = bits & 1 ? 1 : (bits & 2 ? 2 : (bits & 4 ? 3 : 4));
        Check(g_made.size() == 2 * rounds && Rd<u32>(kLitY) == 0x12345678 && Rd<u32>(kLitX) == 0x9abcdef0,
              "as many rounds as needed, the two numbers put back");
    }
    g_answers = 0;
    want = 0;
    Exists(1, 4, 5, "no tile of the kind 1", &want);
    g_answers = 1;
    want = 0x101;
    Exists(0x100002, 4, 5, "ore", &want);

    for (u32 i = 0; i < 8; ++i) {
        Wr<u8>(kLitGrowth + 5000 + static_cast<u32>(kAround[i]), static_cast<u8>(0x62 + (i & 3)));
    }
    want = 0;
    Growth(5000, 0x164, "0x62 .. 0x65 against 0x64, only the low byte", &want);
    bool as = true;
    for (u32 i = 0; i < 8; ++i) {
        as = as && Rd<u32>(kLitAround + 4 * i) == ((i & 3) != 3 ? 1u : 0u);
    }
    Check(as, "1, 1, 1, 0 twice");
    Wr<s32>(kLitWidth, 114);
    Wr<s32>(kLitHeight, 0);
    Find(-1, 2, 3, 4, 5, "a map of height 0");
}

void RandomFigures()
{
    for (s32 f = -1; f < 60; ++f) {
        Wr<u8>(Fig(f, 10), static_cast<u8>(Pick({0x3e, 0x37, 0, 1, Rnd(0, 255)})));
        Wr<s16>(Fig(f, 8), static_cast<s16>(f <= 1 ? 0 : (OneIn(2) ? 0 : Rnd(-1, f - 1))));
    }
    Wr<u8>(Fig(0, 10), static_cast<u8>(OneIn(6) ? 0x3e : 0));
}

// density: how many of a hundred tiles are of the kind, whole.
void RandomGrids(int width, int height, u32 kind, int density, bool busy)
{
    const u32 all = kind == 0x20000 || kind == 0x120000 ? 0x120000u : 0x300002u;
    for (int y = -1; y <= height; ++y) {
        for (int x = -1; x <= width; ++x) {
            const u32 tile = Tile(x, y);
            u32 bits = kind | (OneIn(4) ? 0x10000000u : 0) | (static_cast<u32>(g_rng()) & 0x40c10u);
            if (Rnd(1, 100) > density) {
                bits = OneIn(3) ? (bits | 0x80000) : (static_cast<u32>(g_rng()) & (all | 1u));
            }
            Wr<u32>(kLitTerrain + 4 * tile, bits);
            Wr<s16>(kLitFigureGrid + 2 * tile, static_cast<s16>(busy && OneIn(3) ? Rnd(-1, 59) : 0));
            Wr<u8>(kLitGrowth + tile, static_cast<u8>(Pick({0, 0x62, 0x63, 0x64, 0x64, 0xfe, 0xff, 0xff, Rnd(0, 255)})));
        }
    }
}

u32 AKind()
{
    return static_cast<u32>(Pick({0x20000, 0x120000, 0x100002, 0x200002, 0x300000, 1, 1, 2, 0x200000}));
}

void Random()
{
    g_parts = {{0x650000, 0x651000},   {kListPlace, kListPlace + 0x8000}, {0xb16000, 0xb1f000},
               {0xda2000, 0xda3000}, {0xf13000, 0xf14000},              {0x1079000, 0x10ad000}};
    for (int round = 0; round < 1500; ++round) {
        MoveTables(round / 100 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_worked = static_cast<u32>(Pick({0, 3}));
        g_one = OneIn(4);
        g_missed = static_cast<u32>(Pick({0, 2, 4}));
        g_far = static_cast<u32>(Pick({300, 12000, 40000}));
        const int width = Rnd(1, 9), height = Rnd(1, 7);
        Plain(width, height, 700);
        for (int y = 0; y < height; ++y) { // rows that start later, elsewhere, or are empty
            const u32 r = 4 * static_cast<u32>(y);
            const int first = Rnd(0, 3);
            Wr<s32>(kLitFirsts + r, first);
            Wr<s32>(kLitEnds + r, Rnd(0, width + 1));
            Wr<s32>(kLitStarts + r, 700 + 228 * y + first - (OneIn(5) ? 456 : 0));
        }
        const u32 kind = AKind();
        RandomFigures();
        Wr<s32>(kLitStart, 700 - 456);
        RandomGrids(width + 1, 2, kind, Pick({40, 98}), true);
        Wr<s32>(kLitStart, 700);
        RandomGrids(width + 1, height, kind, Pick({40, 90, 98}), !OneIn(3));
        Wr<u8>(kLitLeft, static_cast<u8>(Pick({0, 1, 1, 1, 0x80})));
        Wr<u8>(kLitGone, static_cast<u8>(Rnd(0, 2)));
        const int x0 = Pick({0, 0, Rnd(0, 4)}), y0 = Pick({0, 0, Rnd(0, 4)});
        FindIn({Rnd(0, 200), Rnd(0, 200), Pick({0, 0, 0x63, 0xfe, -1, 0x100}), kind, x0, y0,
                Pick({width, width, Rnd(0, 9)}), Pick({height, height, Rnd(0, height)}), Pick({0, 1, 0x100, 0x80})});
        Growth(700 + Rnd(0, 900), Pick({0, 0x64, 0x164, 0xff, static_cast<int>(g_rng())}));
        g_answers = Rnd(0, 15);
        Wr<u32>(kLitX, static_cast<u32>(g_rng()));
        Wr<u32>(kLitY, static_cast<u32>(g_rng()));
        Exists(static_cast<int>(kind), static_cast<int>(g_rng()), static_cast<int>(g_rng()));
        Find(static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(kind),
             static_cast<int>(g_rng()));
    }
    // Several batches: every tile that passes adds one entry, so a batch is closed at exactly 3,999.
    for (int round = 0; round < 96; ++round) {
        MoveTables(round / 6 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_worked = 0;
        g_one = true;
        g_missed = static_cast<u32>(Pick({0, 2, 3}));
        g_far = static_cast<u32>(Pick({300, 12000, 40000}));
        const int width = Rnd(80, 110), height = Rnd(80, 110);
        Plain(width, height, 229);
        const u32 kind = static_cast<u32>(std::initializer_list<int>{0x20000, 0x120000, 0x100002, 0x200002, 0x300000,
                                                                     1}.begin()[round % 6]);
        RandomFigures();
        Wr<u8>(Fig(0, 10), 0);
        RandomGrids(width, height, kind, 100, false);
        Wr<u8>(kLitLeft, 1);
        Wr<u8>(kLitGone, 0);
        FindIn({Rnd(0, 200), Rnd(0, 200), 0, kind, 0, 0, width, height, 1});
    }
    MoveTables(false);
}

} // namespace

int main()
{
    Begin(4);
    WriteJump(kWorkedFn, reinterpret_cast<const void *>(&FakeWorked));
    WriteJump(kNextFn, reinterpret_cast<const void *>(&FakeNext));
    WriteJump(kGrowthFn, reinterpret_cast<const void *>(&FakeGrowth));
    WriteJump(kCountFn, reinterpret_cast<const void *>(&FakeCount));
    WriteJump(kFirstFn, reinterpret_cast<const void *>(&FakeFirst));
    WriteJump(kLastFn, reinterpret_cast<const void *>(&FakeLast));
    WriteJump(kFindFn, reinterpret_cast<const void *>(&FakeFind));
    WriteJump(kFindInFn, reinterpret_cast<const void *>(&FakeFindIn));
    for (u32 i = 0; i < 8; ++i) {
        Wr<s32>(kLitOffsets + 4 * i, kAround[i]);
    }
    constexpr auto kOurs = ri::CalleeKind::kOurs;
    constexpr auto C = ri::Conv::kCdecl;
    const std::vector<ri::Region> writes = {{kLitStands, 16000},   {kLitTargets, 16000}, {kLitLeft, 1},
                                            {kLitGone, 1},         {kLitAround, 32},     {kLitY, 8},
                                            {0xffa580, 0xcb10 * 4}, {0x10790d0, 0xccd8 * 4}, {0x10ac0a0, 0xcb10 * 4},
                                            {0x102d1c4, 4},        {0x102d1f4, 12},      {0x10df2c0, 4}};
    g_functions = {
        {&zr::kTileNeighborsGrowthAtMost, "nb_quarry_le", 0x49f120, {0x8b, 0x44, 0x24, 0x04, 0x8a, 0x4c, 0x24, 0x08}, C,
         2, 0, {{kLitAround, 32}}, {}},
        {&zr::kResourceTileFindNearest, "res_find", 0x4a85b0, {0x8b, 0x44, 0x24, 0x1c, 0x8b, 0x4c, 0x24, 0x18}, C, 7, 0,
         writes, {{kOurs, kFindInFn}}},
        {&zr::kResourceTileFindNearestIn, "res_find_in", 0x4a86e0, {0x83, 0xec, 0x20, 0x53, 0x55, 0x56, 0x57, 0x8b}, C,
         11, 122, writes,
         {{kOurs, kWorkedFn}, {kOurs, kNextFn}, {kOurs, kGrowthFn}, {kOurs, kCountFn}, {kOurs, kFirstFn}, {kOurs, kLastFn}}},
        {&zr::kResourceTileExists, "res_exists", 0x48cdb0, {0x51, 0x53, 0x55, 0x8b, 0x2d, 0x44, 0x39, 0xf1}, C, 3, 14,
         writes, {{kOurs, kFindFn}}}};
    CheckRegistrations();
    Hand();
    Random();
    return Finish();
}
