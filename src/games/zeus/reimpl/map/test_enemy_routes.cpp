// Offline test of games/zeus/reimpl/map/enemy_routes (0x502ee0, 0x58bbe0, 0x502ba0, 0x502eb0, 0x587b80), against what
// the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game,
// no DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record their arguments, answer with bits above al set where only al is looked at, and
// write what the real ones may write. Hand-written cases with literals: the order of the neighbors, what each kind of
// ground costs, the limit's two sides, the building's own tiles, a search that is not done again although the ground
// has changed, every single bit of the terrain and every building type. Random cases against a second model: eax, all
// of the memory, the calls, only declared bytes written, every branch mark reached.
//
// The marks where the queue's end comes round need a search over the whole grid. A few states are built for that: the
// tiles closed for a dead end are made up for in the row before the grid, so that exactly as many tiles are reached
// as the queue has places, and the dead end's last tile, the farthest of all, is the one that takes the last place;
// it is entered once from each side. Others are open everywhere, with more tiles than places.
// Half of the random grid cases have the buildings at another place, their old place filled with rubbish.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/map/enemy_routes.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;
using s8 = std::int8_t;

constexpr u32 kLitTiles = 51984, kLitRow = 228;
constexpr u32 kLitDistance = 0x1079460, kLitQueue = 0x10ac0a0; // dwords; the queue right after the distances
constexpr u32 kLitWays = 0x1046820, kLitOn = 0xd26e98, kLitTerrain = 0xcce128, kLitStage = 0xcb4b08;
constexpr u32 kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitFirst = 0xda2f80, kLitBorder = 0xda2f84;
constexpr u32 kLitSearches = 0x102d1c4, kLitFloods = 0x102d1c8;
constexpr u32 kLitFrom = 0x102d1f4, kLitTail = 0x102d1f8, kLitHead = 0x102d1fc;
constexpr u32 kLitFlag = 0x10df2c0, kLitAny = 0x10df2c4, kLitLast = 0x10df2c8, kLitNever = 0x10df2d8;
constexpr u32 kLitSouth = 0x5d9414;
constexpr u32 kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingsEnd = kLitBuildings + 4000 * 0x118;
constexpr u32 kBuildingPlace = 0x700000; // where they go in the moved cases
constexpr u32 kLitModels = 0xfe5100, kLitModelBuilding = 0xfe463c;
constexpr u32 kFloodFn = 0x502ee0, kGridFn = 0x502ba0, kAllFn = 0x502eb0, kJumpFn = 0x587b80, kCallFn = 0x58bbe0;
constexpr u32 kSanctuaryFn = 0x5344a0, kFn9c = 0x546530, kFn8c = 0x5463b0;

bool g_there = false;
u32 Building(s32 n, u32 field)
{
    return (g_there ? kBuildingPlace : kLitBuildings) + static_cast<u32>(n) * kLitBuildingSize + field;
}
const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitBuildingsEnd, kBuildingPlace - kLitBuildings}};
void MoveTables(bool there)
{
    if (there == g_there) {
        return;
    }
    const u32 size = kLitBuildingsEnd - kLitBuildings;
    std::memcpy(Mem(there ? kBuildingPlace : kLitBuildings), Mem(there ? kLitBuildings : kBuildingPlace), size);
    std::memset(Mem(there ? kLitBuildings : kBuildingPlace), 0x3a, size);
    g_there = there;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 1 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitBuildingsEnd : 0;
}

// --- the callees

enum class Says { kReal, kNobody, kAnything };
Says g_sanctuary = Says::kReal;
int g_9c = -1, g_8c = -1; // what the two methods say (-1: by the building)

int __thiscall FakeSanctuary(void *self, int type)
{
    Record(kSanctuaryFn, Where(self), static_cast<u32>(type));
    const u32 h = Hash(static_cast<u32>(type), 41);
    const bool real = (type >= 0x54 && type <= 0x62) || type == 0x75;
    return static_cast<int>(
        AlIn(h, g_sanctuary == Says::kReal ? real : (g_sanctuary == Says::kNobody ? 0 : (h & 0x300 ? 0 : 0x80))));
}
int Method(u32 who, u32 self, int building, int says)
{
    Record(who, self, static_cast<u32>(building));
    const u32 h = Hash(static_cast<u32>(building), who);
    Wr<s32>(kLitModelBuilding + 16 * (h % 170), building);
    return static_cast<int>(AlIn(h, says >= 0 ? static_cast<u32>(says) : (h & 0x100 ? 0x40u : 0u)));
}
int __thiscall Fake9c(void *self, int building)
{
    return Method(kFn9c, Where(self), building, g_9c);
}
int __thiscall Fake8c(void *self, int building)
{
    return Method(kFn8c, Where(self), building, g_8c);
}

// The three that are our own: at the game's addresses the callers reach these.
int __cdecl FakeFlood(int x1, int y1, int x2, int y2, int through, int limit)
{
    Record(kFloodFn, 0, static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    Record(kFloodFn, 1, static_cast<u32>(through), static_cast<u32>(limit));
    const u32 h = Hash(static_cast<u32>(x1), static_cast<u32>(limit));
    Wr<u32>(kLitDistance + 4 * (h % kLitTiles), h);
    Wr<u32>(kLitQueue + 4 * (h % kLitTiles), h + 1);
    Wr<u32>(kLitSearches, h + 2);
    Wr<u32>(kLitFloods, h + 3);
    Wr<u32>(kLitFrom, h + 4);
    Wr<u32>(kLitTail, h + 5);
    Wr<u32>(kLitHead, h + 6);
    Wr<u32>(kLitFlag, 0);
    Wr<u32>(kLitLast + 4 * (h & 3), h);
    return static_cast<int>(h);
}
u32 WaysNow() // what the caller has left in the grid
{
    u32 h = 0;
    for (u32 t = 0; t < kLitTiles; t += 4) {
        h = h * 31u + Rd<u32>(kLitWays + t);
    }
    return h;
}
int __cdecl FakeGrid(int x1, int y1, int x2, int y2)
{
    Record(kGridFn, 0, static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    Record(kGridFn, 1, WaysNow());
    const u32 h = Hash(static_cast<u32>(x2), static_cast<u32>(y2));
    Wr<u8>(kLitWays + h % kLitTiles, 3);
    Wr<u32>(kLitModelBuilding + 16 * (h % 170), h);
    return static_cast<int>(h);
}
int __cdecl FakeAll()
{
    Record(kAllFn, 0);
    const u32 h = Hash(g_salt, 43);
    Wr<u8>(kLitWays + h % kLitTiles, 4);
    Wr<u32>(kLitModelBuilding + 16 * (h % 170), h);
    return static_cast<int>(h);
}

// --- the models

u32 DistanceAt(u32 tile)
{
    return kLitDistance + 4 * tile;
}
u32 PlaceAt(u32 place)
{
    return kLitQueue + 4 * place;
}
u32 TileOf(int x, int y)
{
    return Rd<u32>(kLitFirst) + static_cast<u32>(y) * kLitRow + static_cast<u32>(x);
}

// Which place of the queue is taken next. The head as long as it costs no more than the tile taken before it; else
// the first of the cheapest, but the first that costs no more than that one ends the look, except in the part of a
// queue that has gone round which lies before the head.
u32 Cheapest(s32 &last)
{
    const auto cost = [](u32 place) { return Rd<s32>(DistanceAt(Rd<u32>(PlaceAt(place)))); };
    const u32 head = Rd<u32>(kLitHead);
    const s32 tail = Rd<s32>(kLitTail);
    u32 best = head;
    s32 lowest = cost(head);
    if (lowest <= last) {
        return head;
    }
    const bool round = tail <= static_cast<s32>(head);
    bool ended = false;
    for (u32 p = head + 1; !ended && p < (round ? kLitTiles : static_cast<u32>(tail)); ++p) {
        if (cost(p) < lowest) {
            best = p;
            lowest = cost(p);
            ended = lowest <= last;
        }
    }
    if (round && !ended) {
        for (s32 p = 0; p < tail; ++p) {
            if (cost(static_cast<u32>(p)) < lowest) {
                best = static_cast<u32>(p);
                lowest = cost(best);
            }
        }
    }
    last = lowest;
    return best;
}

int ModelFlood(int x1, int y1, int x2, int y2, int through, int limit)
{
    const u32 start = TileOf(x1, y1), target = TileOf(x2, y2);
    Wr<u32>(kLitFrom, start);
    const s32 asked[4] = {x1, y1, x2, y2};
    if (Rd<u32>(kLitFlag) == 0 && Rd<u32>(DistanceAt(start)) != 0) {
        bool same = Rd<u8>(kLitNever) == 0 && Rd<u32>(DistanceAt(target)) != 0;
        for (u32 k = 0; k < 4; ++k) {
            same = same && Rd<s32>(kLitLast + 4 * k) == asked[k];
        }
        if (same || Rd<u32>(kLitAny) == 1) {
            return 1;
        }
    }
    for (u32 k = 0; k < 4; ++k) {
        Wr<s32>(kLitLast + 4 * k, asked[k]);
    }
    Wr<u32>(kLitFlag, 0);
    Wr<u32>(kLitSearches, Rd<u32>(kLitSearches) + 1);
    Wr<u32>(kLitFloods, Rd<u32>(kLitFloods) + 1);
    std::memset(Mem(kLitDistance), 0, 4 * kLitTiles);
    Wr<u32>(DistanceAt(start), 1);
    Wr<u32>(PlaceAt(0), start);
    Wr<u32>(kLitHead, 0);
    Wr<u32>(kLitTail, 1);

    static constexpr u32 kCosts[6] = {1, 11, 1, 41, 61, 3};
    s32 last = 0;
    int taken = 0;
    do {
        const u32 head = Rd<u32>(kLitHead), place = through ? head : Cheapest(last);
        const u32 tile = Rd<u32>(PlaceAt(place));
        if (place != head) {
            Wr<u32>(PlaceAt(place), Rd<u32>(PlaceAt(head)));
        }
        if (tile == target || (!through && ++taken > limit)) {
            break;
        }
        const u32 here = Rd<u32>(DistanceAt(tile));
        for (int side = 0; side < 4; ++side) {
            const u32 south = through ? kLitRow : Rd<u32>(kLitSouth);
            const u32 next = tile + (side == 0 ? 0u - kLitRow : (side == 1 ? 1u : (side == 2 ? south : 0u - 1u)));
            if (Rd<u32>(DistanceAt(next)) != 0) {
                continue;
            }
            const s32 way = Rd<s8>(kLitWays + next);
            const bool open = through ? way == 0 || way == 2 || (way == 1 && Rd<s16>(kLitOn + 2 * next) == through)
                                      : way >= 0 && way <= 5;
            if (!open) {
                continue;
            }
            Wr<u32>(DistanceAt(next), here + (through ? 1 : kCosts[way]));
            const u32 end = Rd<u32>(kLitTail);
            Wr<u32>(PlaceAt(end), next);
            Wr<u32>(kLitTail, end == kLitTiles - 1 ? 0 : end + 1);
        }
        const u32 after = Rd<u32>(kLitHead) + 1;
        Wr<u32>(kLitHead, after == kLitTiles ? 0 : after);
    } while (Rd<u32>(kLitHead) != Rd<u32>(kLitTail));
    return Rd<u32>(DistanceAt(target)) != 0;
}

// The way over a building, by what it is.
int ModelBuildingWay(int building)
{
    const s32 type = Rd<s16>(Building(building, 0x10));
    switch (type) {
    case 0x3a: case 0x3d: case 0x3e: case 0x75: return 1;
    case 0x83: return 4;
    case 0xa9: return -1;
    case 0x23: case 0x24: case 0x76: case 0x7e: case 0xd9: return 0;
    default: break;
    }
    const bool part = type >= 0x64 && type <= 0x72;
    if ((FakeSanctuary(Self(kLitModels), type) & 0xff) == 0) {
        return type == 0xa4 ? -1 : 1;
    }
    if (part) {
        return 1;
    }
    if (Fake9c(Self(kLitModels), building) & 0xff) {
        return 0;
    }
    return Fake8c(Self(kLitModels), building) & 0xff ? 1 : -1;
}
int ModelWay(u32 tile)
{
    const u32 all = Rd<u32>(kLitTerrain + 4 * tile);
    const auto has = [all](u32 bits) { return (all & bits) != 0; };
    if (has(0x80000) || (has(4) && has(0x10000))) {
        return -1;
    }
    if (has(0x8000)) {
        return 4;
    }
    if (has(4) && has(0x40) && Rd<u8>(kLitStage + tile) != 0) {
        return 5;
    }
    if (has(4)) {
        return -2;
    }
    if (has(0x40)) {
        return 0;
    }
    if (has(0x400)) {
        return 2;
    }
    if (has(0x200)) {
        return -1;
    }
    if (has(8)) {
        return ModelBuildingWay(Rd<s16>(kLitOn + 2 * tile));
    }
    if (has(0x4000)) {
        return 3;
    }
    // Bit 0x10000000 is asked for as well, after the bits that do not matter, itself among them, have been taken away.
    if (has(0x60001 | 0x1000 | 0x20)) {
        return 0;
    }
    return has(0x2df80002) ? -1 : 0; // of the bits kept, those not asked for above
}
int ModelGrid(int x1, int y1, int x2, int y2)
{
    const s32 width = Rd<s32>(kLitWidth), height = Rd<s32>(kLitHeight);
    x1 = std::max(x1, 0);
    y1 = std::max(y1, 0);
    x2 = x2 < width ? x2 : width - 1;
    y2 = y2 < height ? y2 : height - 1;
    if (y1 > y2) {
        return y1;
    }
    const s32 step = width + Rd<s32>(kLitBorder); // from row to row, 228 when the border is right
    for (s32 y = y1; y <= y2; ++y) {
        // A row with no tile in it goes on by its width less the tiles it would have had, that is by more.
        const s32 row = Rd<s32>(kLitFirst) + 228 * y1 + x1 +
                        (y - y1) * (x1 > x2 ? width - x2 + x1 - 1 + Rd<s32>(kLitBorder) : step);
        for (s32 x = x1; x <= x2; ++x) {
            const u32 tile = static_cast<u32>(row + x - x1);
            Wr<s8>(kLitWays + tile, static_cast<s8>(ModelWay(tile)));
        }
    }
    return 0;
}
int ModelAll()
{
    std::memset(Mem(kLitWays), 0xff, kLitTiles);
    return FakeGrid(0, 0, Rd<s32>(kLitWidth) - 1, Rd<s32>(kLitHeight) - 1);
}

// --- one call each

enum { kFlood, kFloodCall, kGrid, kAll, kJump };

struct Ask {
    int x1, y1, x2, y2, through, limit;
};
bool Flood(const Ask &a, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFlood, [&a] { return zr::EnemyRouteFlood(a.x1, a.y1, a.x2, a.y2, a.through, a.limit); },
                   [&a](u32) { return ModelFlood(a.x1, a.y1, a.x2, a.y2, a.through, a.limit); }, what, want);
}
bool FloodCall(const Ask &a, const char *what = nullptr)
{
    return Compare(kFloodCall, [&a] { return zr::EnemyRouteFloodCall(a.x1, a.y1, a.x2, a.y2, a.through, a.limit); },
                   [&a](u32) { return FakeFlood(a.x1, a.y1, a.x2, a.y2, a.through, a.limit); }, what);
}
bool Grid(int x1, int y1, int x2, int y2, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kGrid, [=] { return zr::EnemyRouteGridUpdate(x1, y1, x2, y2); },
                   [=](u32) { return ModelGrid(x1, y1, x2, y2); }, what, want);
}
bool All(const char *what = nullptr)
{
    return Compare(kAll, [] { return zr::EnemyRouteGridRebuild(); }, [](u32) { return ModelAll(); }, what);
}
bool Jump(const char *what = nullptr)
{
    return Compare(kJump, [] { return zr::EnemyRouteGridRebuildJump(); }, [](u32) { return FakeAll(); }, what);
}

// --- the cases

void Map(int width, int height, int first)
{
    Wr<s32>(kLitWidth, width);
    Wr<s32>(kLitHeight, height);
    Wr<s32>(kLitFirst, first);
    Wr<s32>(kLitBorder, 228 - width);
}
s8 WayOf(int x, int y)
{
    return Rd<s8>(kLitWays + TileOf(x, y));
}
u32 DistanceOf(int x, int y)
{
    return Rd<u32>(DistanceAt(TileOf(x, y)));
}
void Open(int x, int y, int way)
{
    Wr<s8>(kLitWays + TileOf(x, y), static_cast<s8>(way));
}
// Every way closed, some rows around the grid as well, and the two rows before it with distances: nothing gets there.
void Close()
{
    std::memset(Mem(kLitWays - 2 * kLitRow), 0xff, kLitTiles + 8 * kLitRow);
    for (u32 k = 1; k <= 2 * kLitRow; ++k) {
        Wr<u32>(DistanceAt(0u - k), 7);
    }
}
void Forget() // the last search is not used again
{
    Wr<u32>(kLitFlag, 1);
}

void HandFlood()
{
    u32 want = 1;
    Close();
    Map(110, 110, 59 * 228 + 59);
    // A cross: north, east, south, west go into the queue in this order, at the cost of what they are.
    Open(5, 4, 4);
    Open(6, 5, 1);
    Open(5, 6, 3);
    Open(4, 5, 5);
    Open(5, 5, 0);
    Wr<u32>(kLitSearches, 0xffffffff);
    Wr<u32>(kLitFloods, 6);
    Forget();
    Flood({5, 5, 4, 5, 0, 1}, "one tile taken, its four neighbors put in", &want);
    Check(DistanceOf(5, 5) == 1 && DistanceOf(5, 4) == 62 && DistanceOf(6, 5) == 12 && DistanceOf(5, 6) == 42 &&
              DistanceOf(4, 5) == 4,
          "the distances 1, 62, 12, 42, 4");
    Check(Rd<u32>(kLitTail) == 5 && Rd<u32>(kLitHead) == 1 && Rd<u32>(kLitSearches) == 0 && Rd<u32>(kLitFloods) == 7 &&
              Rd<u32>(kLitFlag) == 0 && Rd<u32>(kLitFrom) == TileOf(5, 5) && Rd<u32>(kLitLast) == 5 &&
              Rd<u32>(kLitLast + 4) == 5 && Rd<u32>(kLitLast + 8) == 4 && Rd<u32>(kLitLast + 12) == 5,
          "the queue's ends, the two counts, the start, the four numbers");
    // The west tile, the cheapest, is taken at place 4: the head's tile, the north one, goes there.
    Check(Rd<u32>(PlaceAt(0)) == TileOf(5, 5) && Rd<u32>(PlaceAt(1)) == TileOf(5, 4) &&
              Rd<u32>(PlaceAt(2)) == TileOf(6, 5) && Rd<u32>(PlaceAt(3)) == TileOf(5, 6) &&
              Rd<u32>(PlaceAt(4)) == TileOf(5, 4),
          "the queue: the one before the limit has been taken out of it");
    // The same once more: nothing is done, though the ground is closed now, the limit is another and a building named.
    Close();
    Wr<u32>(kLitFrom, 0);
    Flood({5, 5, 4, 5, 9, -1}, "the same start and target again, other ground", &want);
    Check(Rd<u32>(kLitFloods) == 7 && Rd<u32>(kLitFrom) == TileOf(5, 5), "no search; the start is noted");
    Wr<u8>(kLitNever, 1);
    want = 0;
    Flood({5, 5, 4, 5, 0, 100}, "the same with the byte set", &want);
    Check(Rd<u32>(kLitFloods) == 8 && Rd<u32>(kLitHead) == 1 && Rd<u32>(kLitTail) == 1, "a search, one tile long");
    Wr<u8>(kLitNever, 0);
    Wr<u32>(kLitAny, 1);
    want = 1;
    Flood({5, 5, 90, 90, 0, 100}, "any target counts, even one no way leads to", &want);
    Check(Rd<u32>(kLitFloods) == 8 && Rd<u32>(kLitLast + 8) == 4, "no search, the numbers left");
    Wr<u32>(kLitAny, 0);

    // A way of five tiles: the target has its distance once the fourth has been taken.
    for (int x = 10; x <= 14; ++x) {
        Open(x, 8, x == 12 ? 1 : 0);
        Wr<s16>(kLitOn + 2 * TileOf(x, 8), 77);
    }
    want = 0;
    Forget();
    Flood({10, 8, 14, 8, 0, 0}, "a limit of 0", &want);
    Check(Rd<u32>(kLitHead) == 0 && Rd<u32>(kLitTail) == 1, "nothing put in");
    Forget();
    Flood({10, 8, 14, 8, 0, 3}, "a limit of 3 for a target four steps off", &want);
    want = 1;
    Forget();
    Flood({10, 8, 14, 8, 0, 4}, "a limit of 4", &want);
    Check(DistanceOf(12, 8) == 13 && DistanceOf(14, 8) == 15, "10 more over the building in between");
    Forget();
    Flood({10, 8, 14, 8, 77, 0}, "through the building 77: no limit", &want);
    Check(DistanceOf(12, 8) == 3 && DistanceOf(14, 8) == 5, "its tile costs no more");
    want = 0;
    Forget();
    Flood({10, 8, 14, 8, 78, 100000}, "through another building", &want);
    Check(DistanceOf(11, 8) == 2 && DistanceOf(12, 8) == 0, "before the building's tile it ends");
    Forget();
    Flood({10, 8, 14, 8, 0x1004d, 100000}, "through 0x1004d, whose low word is 77", &want);
    Wr<s16>(kLitOn + 2 * TileOf(12, 8), -2);
    want = 1;
    Forget();
    Flood({10, 8, 14, 8, -2, 100000}, "the building -2: the grid's word is signed", &want);
    Open(12, 8, 3);
    want = 0;
    Forget();
    Flood({10, 8, 14, 8, -2, 100000}, "a kind of ground only the search by cost gets over", &want);
    want = 1;
    Forget();
    Flood({10, 8, 14, 8, 0, 100000}, "the search by cost over it", &want);
    Check(DistanceOf(14, 8) == 45, "40 more");

    // The offset of the tile below is read from the exe's data in the search by cost only.
    Wr<u32>(kLitSouth, 1);
    Close();
    Open(20, 20, 0);
    Open(20, 21, 0);
    want = 0;
    Forget();
    Flood({20, 20, 20, 21, 0, 100}, "the number 228 changed: the tile below is not found", &want);
    want = 1;
    Forget();
    Flood({20, 20, 20, 21, 1, 100}, "through a building it is", &want);
    Wr<u32>(kLitSouth, 228);

    // A target far before the grid: its distance would lie in the place the buildings had before they moved, and that
    // is where it is read.
    const int before = (0x930000 - 0x1079460) / 4 - Rd<s32>(kLitFirst);
    std::memset(Mem(kLitBuildings), 0, kLitBuildingsEnd - kLitBuildings);
    want = 0;
    Forget();
    Flood({20, 20, before, 0, 1, 100}, "a target whose distance would be a building's field", &want);
    MoveTables(true);
    want = 1;
    Forget();
    Flood({20, 20, before, 0, 1, 100}, "the same with the buildings moved", &want);
    MoveTables(false);

    FloodCall({1, -2, 3, -4, 5, -6}, "the six arguments handed on");
    Check(g_made.size() == 2 && g_made[0].args == std::array<u32, 4>{1, 0xfffffffe, 3, 0xfffffffc} &&
              g_made[1].args == std::array<u32, 4>{5, 0xfffffffa, 0, 0},
          "in their order");
}

void HandGrid()
{
    const int first = 59 * 228 + 59;
    u32 want = 0;
    Map(110, 110, first);
    std::memset(Mem(kLitTerrain), 0, 4 * kLitTiles);
    // Every bit of the terrain alone; bit 3 is a building, here one of the type 0.
    static constexpr s8 kBits[32] = {0,  -1, -2, 1,  0,  0,  0,  0, 0, -1, 2,  0,  0,  0, 3,  4,
                                     0,  0,  0,  -1, -1, -1, -1, -1, -1, 0, -1, -1, 0, -1, 0, 0};
    for (int k = 0; k < 32; ++k) {
        Wr<u32>(kLitTerrain + 4 * TileOf(k, 3), 1u << k);
    }
    std::memset(Mem(kLitWays), 0x55, kLitTiles);
    Grid(0, 3, 31, 3, "every bit alone", &want);
    bool as = true;
    for (int k = 0; k < 32; ++k) {
        as = as && WayOf(k, 3) == kBits[k];
    }
    Check(as && WayOf(32, 3) == 0x55 && WayOf(-1, 3) == 0x55 && WayOf(0, 2) == 0x55 && WayOf(0, 4) == 0x55,
          "32 ways, and none beside them");
    struct Two {
        u32 bits;
        u8 stage;
        s8 way;
    };
    static constexpr Two kTwos[] = {{0x44, 0, -2}, {0x44, 1, 5}, {0x44, 0x80, 5}, {0x8044, 1, 4}, {0x10004, 0, -1},
                                    {0x10044, 1, -1}, {0x10040, 0, 0}, {0x88000, 0, -1}, {0x640, 0, 0}, {0x600, 0, 2},
                                    {0x208, 0, -1}, {0x4001, 0, 3}, {0x3, 0, 0}, {0x1002, 0, 0}, {0x22, 0, 0},
                                    {0x10000002, 0, -1}, {0xd2012990, 1, 0}};
    int n = 0;
    for (const Two &two : kTwos) {
        Wr<u32>(kLitTerrain + 4 * TileOf(n, 5), two.bits);
        Wr<u8>(kLitStage + TileOf(n++, 5), two.stage);
    }
    Grid(0, 5, n - 1, 5, "several bits: the first rule that fits; 0x10000000 is no help to 2", &want);
    as = true;
    n = 0;
    for (const Two &two : kTwos) {
        as = as && WayOf(n++, 5) == two.way;
    }
    Check(as, "their ways");

    // Every type of building, on the tiles of two rows, first without a sanctuary.
    for (int type = 0; type < 220; ++type) {
        Wr<s16>(Building(100 + type, 0x10), static_cast<s16>(type));
        Wr<u32>(kLitTerrain + 4 * TileOf(type % 110, 7 + type / 110), 8);
        Wr<s16>(kLitOn + 2 * TileOf(type % 110, 7 + type / 110), static_cast<s16>(100 + type));
    }
    const auto literal = [](int type) {
        for (const int t : {0x23, 0x24, 0x76, 0x7e, 0xd9}) {
            if (type == t) {
                return 0;
            }
        }
        return type == 0x83 ? 4 : (type == 0xa9 || type == 0xa4 ? -1 : 1);
    };
    g_sanctuary = Says::kNobody;
    Grid(0, 7, 109, 8, "every type, none a sanctuary", &want);
    as = true;
    for (int type = 0; type < 220; ++type) {
        as = as && WayOf(type % 110, 7 + type / 110) == literal(type);
    }
    Check(as && g_made.size() == 220 - 11, "their ways; eleven types are not asked about");
    g_sanctuary = Says::kReal;
    static constexpr int kSays[3][3] = {{1, 0, 0}, {0, 0x40, 1}, {0, 0, -1}}; // +0x9c, +0x8c, the way
    for (const auto &says : kSays) {
        g_9c = says[0];
        g_8c = says[1];
        Grid(0, 7, 109, 8, "every type, the sanctuaries as they are", &want);
        as = true;
        for (int type = 0; type < 220; ++type) {
            as = as && WayOf(type % 110, 7 + type / 110) == (type >= 0x54 && type <= 0x62 ? says[2] : literal(type));
        }
        Check(as && g_made.size() == 209u + (says[0] ? 15u : 30u), "a sanctuary's way by its two answers");
    }
    g_9c = g_8c = -1;

    // The rectangle.
    std::memset(Mem(kLitWays), 0x55, kLitTiles);
    const std::vector<u8> untouched(Mem(kLitWays), Mem(kLitWays) + kLitTiles);
    want = 7;
    Grid(5, 7, 9, 6, "no row: y1", &want);
    want = 0;
    Grid(5, -3, 9, -4, "no row, both above the map: 0", &want);
    Grid(9, 5, 8, 6, "two rows without a tile", &want);
    Check(std::memcmp(untouched.data(), Mem(kLitWays), kLitTiles) == 0, "nothing written");
    Map(3, 2, first);
    Grid(-5, -5, 500, 500, "over every side of a map of 3 by 2", &want);
    const auto written = [] {
        return kLitTiles - static_cast<u32>(std::count(Mem(kLitWays), Mem(kLitWays) + kLitTiles, 0x55));
    };
    Check(written() == 6 && WayOf(0, 0) == 0 && WayOf(2, 1) == 0, "its six tiles");
    std::memset(Mem(kLitWays), 0x55, kLitTiles);
    want = 2;
    Grid(0, 2, 2, 2, "the row after the map's last", &want);
    Check(written() == 0, "nothing written");

    std::memset(Mem(kLitWays - 4), 0x55, kLitTiles + 8);
    All("the whole grid");
    Check(g_made.size() == 2 && g_made[0].who == kGridFn && g_made[0].args == std::array<u32, 4>{0, 0, 2, 1} &&
              Rd<u32>(kLitWays - 4) == 0x55555555 && Rd<u32>(kLitWays + kLitTiles) == 0x55555555 &&
              std::count(Mem(kLitWays), Mem(kLitWays) + kLitTiles, 0xff) == static_cast<int>(kLitTiles) - 1,
          "closed first, no tile more, then the map's rectangle");
    Map(0, 0, first);
    All("a map of size 0");
    Check(g_made[0].args == std::array<u32, 4>{0, 0, 0xffffffff, 0xffffffff}, "to -1, -1");
    Jump("the jump to it");
}

// What the last search left, each of the tests before a search on both sides: usually all of them say it is this one
// but for one at the most.
void LastSearch(const Ask &a)
{
    const int odd = OneIn(4) ? -1 : Rnd(0, 10);
    const auto off = [odd](int which) { return odd < 0 ? OneIn(3) : odd == which; };
    Wr<u32>(kLitFlag, off(0) ? static_cast<u32>(Pick({1, 2, 0x100})) : 0u);
    Wr<u32>(kLitAny, static_cast<u32>(OneIn(4) ? 1 : Pick({0, 0, 0, 2, 0x101})));
    const s32 asked[4] = {a.x1, a.y1, a.x2, a.y2};
    for (int k = 0; k < 4; ++k) {
        Wr<s32>(kLitLast + 4 * static_cast<u32>(k), asked[k] + (off(1 + k) ? Pick({-1, 1, 0x100, 0x10000}) : 0));
    }
    Wr<u8>(kLitNever, static_cast<u8>(off(5) ? Pick({1, 0x80}) : 0));
    Wr<u32>(DistanceAt(TileOf(a.x1, a.y1)), static_cast<u32>(off(6) ? 0 : Pick({1, 0x100, 0x10000, -1})));
    if (TileOf(a.x1, a.y1) != TileOf(a.x2, a.y2)) {
        Wr<u32>(DistanceAt(TileOf(a.x2, a.y2)), static_cast<u32>(off(7) ? 0 : Pick({1, 0x100, 0x10000, -1})));
    }
    for (const u32 at : {kLitSearches, kLitFloods, kLitFrom, kLitTail, kLitHead}) {
        Wr<u32>(at, static_cast<u32>(g_rng()));
    }
}

const std::vector<std::pair<u32, u32>> kFloodParts = {{0x102d000, 0x102e000}, {0x1078000, 0x10e0000}};
const std::vector<std::pair<u32, u32>> kGridParts = {{0x1046000, 0x1054000}, {0xfe4000, 0xfe6000}};

int SomeBuilding()
{
    return Pick({0, 0, 1, 77, 3999, -5, Rnd(1, 3999)});
}
// Ground of every kind around a place.
void Ground(int cx, int cy, int reach, int through)
{
    const int width = Rd<s32>(kLitWidth), height = Rd<s32>(kLitHeight);
    const int closed = Pick({0, 10, 25, 35}), dear = Pick({0, 20, 50, 100});
    for (int y = std::max(0, cy - reach); y <= std::min(height - 1, cy + reach); ++y) {
        for (int x = std::max(0, cx - reach); x <= std::min(width - 1, cx + reach); ++x) {
            const int percent = Rnd(0, 99);
            Open(x, y, percent < closed ? Pick({-1, -2, 6, 7, 127, -128}) : (Rnd(0, 99) < dear ? Rnd(1, 5) : 0));
            Wr<s16>(kLitOn + 2 * TileOf(x, y),
                    static_cast<s16>(OneIn(4) ? Pick({0, through + 1, through ^ 0x100}) : through));
        }
    }
}

void RandomFlood()
{
    g_parts = kFloodParts;
    for (int round = 0; round < 80; ++round) {
        const int size = Pick({30, 110, 226, 226}), edge = (228 - size) / 2;
        Close();
        Map(size, size, edge * 228 + edge);
        const int through = SomeBuilding();
        const int cx = Pick({0, size - 1, Rnd(0, size - 1)}), cy = Pick({0, size - 1, Rnd(0, size - 1)});
        Ground(cx, cy, Pick({2, 6, 12, 18}), through);
        Wr<u32>(kLitSouth, static_cast<u32>(OneIn(8) ? Pick({227, 229, 456, 1}) : 228));
        const auto in = [size](int v) { return std::clamp(v, 0, size - 1); };
        for (int i = 0; i < 20; ++i) {
            Ask a{in(cx + Rnd(-6, 6)), in(cy + Rnd(-6, 6)), in(cx + Rnd(-9, 9)), in(cy + Rnd(-9, 9)), through,
                  Pick({-1, 0, 1, 2, Rnd(3, 60), Rnd(3, 400), 600, 100000, 100000, 100000})};
            switch (Rnd(0, 9)) {
            case 0: a.x2 = a.y2 = -Rnd(1, 2); break; // as the game asks for it: a place before the map
            case 1: a.x2 = a.x1, a.y2 = a.y1; break;
            case 2: a.x1 = a.y1 = -(size == 226); break; // the grid's first tile
            case 3: a.through = through ? through + 0x10000 : 0; break;
            default: break;
            }
            LastSearch(a);
            Flood(a);
        }
        FloodCall({static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(g_rng()),
                   static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(g_rng())});
    }
    Wr<u32>(kLitSouth, 228);
    // Open tiles in the row after the grid, whose distances are the first places of the queue: what is written there is
    // taken for a tile later.
    for (int round = 0; round < 100; ++round) {
        Close();
        Map(226, 226, 229);
        const int through = OneIn(2) ? 9 : 0, cx = Rnd(0, 60);
        Ground(cx, 225, 12, through);
        for (int x = -1; x < 227; ++x) {
            Open(x, 226, 0);
            if (OneIn(3)) {
                Open(x, 227, Rnd(0, 2));
            }
            Wr<s16>(kLitOn + 2 * TileOf(x, 227), static_cast<s16>(through));
        }
        for (u32 p = 0; p < 2 * kLitRow; ++p) {
            Wr<u32>(PlaceAt(p), OneIn(4) ? 1 : 0);
        }
        Forget();
        Flood({cx, Rnd(222, 226), Rnd(0, 225), 226, through, Pick({20, 200, 400})});
    }
}

// --- searches over the whole grid

// The target of these searches, (-2, -2) on the largest map, is never reached. It is also put behind the queue's last
// place: a head that went on past that place would end the search there.
constexpr u32 kNoTile = 0u - kLitRow - 1;
void AfterTheQueue()
{
    Wr<u32>(PlaceAt(kLitTiles), kNoTile);
}

struct Dead {
    int col, row;
};
// The grid open but for a dead end in its last row, and as many tiles of the row before it as were closed (and more
// of them): the end's last tile is the farthest from the start and is entered by this side (0 .. 3: from the south, the
// west, the north, the east). The rows are 228 long and each goes on in the next, so the way leads both ways round.
Ask DeadEnd(int side, int through, int more)
{
    Close();
    Map(226, 226, 229);
    std::memset(Mem(kLitWays), 0, kLitTiles);
    const int dir = side == 3 ? -1 : 1, from = side == 3 ? 107 : 120;
    std::vector<Dead> way;
    for (int k = 0; k <= 40; ++k) {
        way.push_back({from + dir * k, 227});
    }
    if (side == 0) {
        way.insert(way.end(), {{160, 226}, {160, 225}});
    }
    if (side == 2) {
        way.insert(way.end(), {{160, 226}, {160, 225}, {160, 224}, {161, 224}, {162, 224}, {162, 225}});
    }
    const auto on = [&way](int col, int row) {
        return std::any_of(way.begin(), way.end(), [=](const Dead &d) { return d.col == col && d.row == row; });
    };
    int closed = 0;
    for (const Dead &d : way) {
        const Dead around[4] = {{d.col, d.row - 1}, {d.col + 1, d.row}, {d.col, d.row + 1}, {d.col - 1, d.row}};
        for (const Dead &a : around) {
            const u32 at = kLitWays + static_cast<u32>(a.row * 228 + a.col);
            if (a.row < 228 && !on(a.col, a.row) && !(a.col == from && a.row == 226) && Rd<s8>(at) == 0) {
                Wr<s8>(at, -1);
                ++closed;
            }
        }
    }
    for (int k = 0; k < closed + more; ++k) {
        const u32 tile = static_cast<u32>(30 + k) - kLitRow;
        Wr<s8>(kLitWays + tile, 0);
        Wr<u32>(DistanceAt(tile), 0);
    }
    AfterTheQueue();
    Forget();
    return {(side == 3 ? 207 : 20) - 1, -1, -2, -2, through, 100000};
}
void Whole()
{
    g_parts = kFloodParts;
    static constexpr u32 kEnds[4] = {225 * 228 + 160, 227 * 228 + 160, 225 * 228 + 162, 227 * 228 + 67};
    static constexpr u32 kFar[4] = {370, 368, 374, 368};
    for (int side = 0; side < 4; ++side) {
        for (const int through : {0, 5}) {
            Flood(DeadEnd(side, through, 0));
            Check(Rd<u32>(PlaceAt(kLitTiles - 1)) == kEnds[side] && Rd<u32>(DistanceAt(kEnds[side])) == kFar[side] &&
                      Rd<u32>(kLitTail) == 0 && Rd<u32>(kLitHead) == 0,
                  "a dead end's last tile takes the queue's last place; both of its ends go round");
        }
    }
    // Seven tiles too many: they go to the queue's first places.
    Flood(DeadEnd(1, 0, 7));
    Check(Rd<u32>(kLitTail) == 7 && Rd<u32>(kLitHead) == 7 && Rd<u32>(PlaceAt(6)) == kEnds[1], "and on to place 7");
    // Open everywhere, the row before the grid as well; some tiles dearer, so that a cheaper one lies on either side
    // of the queue's end.
    for (int round = 0; round < 14; ++round) {
        Close();
        Map(226, 226, 229);
        const int through = round % 7 == 6 ? 3999 : 0, dear = Pick({4, 20, 60});
        for (u32 k = 0; k < kLitTiles + kLitRow; ++k) {
            const u32 tile = k - kLitRow;
            const int way = Rnd(0, 999) >= dear ? 0 : (through ? Rnd(1, 2) : Rnd(1, 5));
            Wr<s8>(kLitWays + tile, static_cast<s8>(way));
            Wr<s16>(kLitOn + 2 * tile, static_cast<s16>(through));
        }
        std::memset(Mem(DistanceAt(0u - kLitRow)), 0, 4 * kLitRow);
        AfterTheQueue();
        Forget();
        const bool ends = round == 5;
        Flood({Rnd(0, 225), Pick({-1, Rnd(0, 225)}), ends ? 40 : -2, ends ? 225 : -2, through, 100000});
    }
}

// --- the grid

u32 SomeTerrain()
{
    const auto one = [] {
        return OneIn(3) ? 8u
                        : static_cast<u32>(Pick({0, 0, 0x80000, 0x10004, 0x10000, 4, 0x8000, 0x44, 0x44, 0x40, 0x400,
                                                 0x200, 0x4000, 1, 0x20000, 0x40000, 0x10000000, 0x1000, 0x20, 2,
                                                 0x100000, 0x20000000, 0x80, 0x800, 0x2000000}));
    };
    u32 v = one();
    if (OneIn(4)) {
        v |= one();
    }
    return OneIn(12) ? v | (static_cast<u32>(g_rng()) & static_cast<u32>(g_rng())) : v;
}
void RandomTiles(int x1, int y1, int x2, int y2, const std::vector<int> &buildings)
{
    for (int y = y1; y <= y2; ++y) {
        for (int x = x1; x <= x2; ++x) {
            const u32 tile = TileOf(x, y);
            Wr<u32>(kLitTerrain + 4 * tile, SomeTerrain());
            Wr<u8>(kLitStage + tile, static_cast<u8>(Pick({0, 0, 1, 0x80, 0xff})));
            const int which = Rnd(0, static_cast<int>(buildings.size()) - 1);
            Wr<s16>(kLitOn + 2 * tile, static_cast<s16>(buildings[static_cast<std::size_t>(which)]));
            Wr<u8>(kLitWays + tile, 0x55);
        }
    }
}
void RandomGrid()
{
    g_parts = kGridParts;
    for (int round = 0; round < 50; ++round) {
        MoveTables(round / 10 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_sanctuary = OneIn(3) ? Says::kAnything : Says::kReal;
        const int size = Pick({30, 110, 226}), edge = (228 - size) / 2;
        Map(size, size, edge * 228 + edge);
        if (OneIn(4)) {
            Wr<s32>(kLitHeight, size - 9);
            Wr<s32>(kLitBorder, Pick({0, 5, 229 - size}));
        }
        std::vector<int> buildings = {-1, 0, 1, 2, 3999};
        while (buildings.size() < 30) {
            buildings.push_back(Rnd(3, 3998));
        }
        for (const int b : buildings) {
            Wr<s16>(Building(b, 0x10),
                    static_cast<s16>(Pick({0x3a, 0x3d, 0x3e, 0x83, 0xa9, 0x75, 0x24, 0x23, 0xd9, 0x76, 0x7e, 0xa4, 0x3b,
                                           0x53, 0x54, 0x62, 0x63, 0x64, 0x72, 0x73, 0x74, Rnd(0x54, 0x62),
                                           Rnd(0x54, 0x62), Rnd(0x64, 0x72), Rnd(0, 0xe0), Rnd(0, 0xe0), -2, 0x13a})));
        }
        for (int i = 0; i < 16; ++i) {
            int x1 = Pick({-5, -1, 0, 1, size - 1, size, Rnd(0, size - 1), Rnd(0, size - 1)});
            int y1 = Pick({-5, -1, 0, 1, size - 1, size, Rnd(0, size - 1), Rnd(0, size - 1)});
            int x2 = x1 + Rnd(-1, 7), y2 = y1 + Rnd(-1, 7);
            x2 = OneIn(8) && x1 > size - 12 ? Pick({size - 1, size, size + 3}) : x2;
            y2 = OneIn(8) && y1 > size - 12 ? Pick({size - 1, size, size + 3}) : y2;
            RandomTiles(std::max(x1 - 1, 0), std::max(y1 - 1, 0), std::min(x2 + 1, size - 1),
                        std::min(y2 + 1, size - 1), buildings);
            Grid(x1, y1, x2, y2);
        }
        if (round % 10 == 0) {
            RandomTiles(0, 0, size - 1, size - 1, buildings);
            Grid(0, 0, size - 1, size - 1);
        }
        std::memset(Mem(kLitWays), Rnd(0, 255), kLitTiles);
        Wr<s32>(kLitWidth, OneIn(2) ? size : static_cast<s32>(g_rng()));
        All();
        Jump();
    }
    MoveTables(false);
    g_sanctuary = Says::kReal;
}

} // namespace

int main()
{
    Begin(5);
    WriteJump(kFloodFn, reinterpret_cast<const void *>(&FakeFlood));
    WriteJump(kGridFn, reinterpret_cast<const void *>(&FakeGrid));
    WriteJump(kAllFn, reinterpret_cast<const void *>(&FakeAll));
    WriteJump(kSanctuaryFn, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(kFn9c, reinterpret_cast<const void *>(&Fake9c));
    WriteJump(kFn8c, reinterpret_cast<const void *>(&Fake8c));
    Wr<u32>(kLitSouth, 228);
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    // The distances with a row of the grid on either side, the queue, the two counts, the start and the queue's ends,
    // the flag, the four numbers.
    const std::vector<ri::Region> flood = {{0x10790d0, 0xccd8 * 4}, {0x10ac0a0, 0xcb10 * 4}, {0x102d1c4, 8},
                                           {0x102d1f4, 12},         {0x10df2c0, 4},          {0x10df2c8, 16}};
    const std::vector<ri::Region> grid = {{0x1046820, 0xcb10}, {0xfe463c, 4, 16, 170}};
    g_functions = {
        {&zr::kEnemyRouteFlood, "enemy_flood", 0x502ee0, {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x53, 0x55, 0x56}, C, 6, 169,
         flood, {}},
        {&zr::kEnemyRouteFloodCall, "enemy_flood_call", kCallFn, {0x8b, 0x44, 0x24, 0x18, 0x8b, 0x4c, 0x24, 0x14}, C, 6,
         0, flood, {{kOurs, kFloodFn}}},
        {&zr::kEnemyRouteGridUpdate, "enemy_grid", 0x502ba0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x10, 0x85}, C, 4, 83,
         grid, {{kTwice, kSanctuaryFn}, {kTwice, kFn9c}, {kTwice, kFn8c}}},
        {&zr::kEnemyRouteGridRebuild, "enemy_grid_all", 0x502eb0, {0x57, 0xb9, 0xc4, 0x32, 0x00, 0x00, 0x83, 0xc8}, C,
         0, 0, grid, {{kOurs, kGridFn}}},
        {&zr::kEnemyRouteGridRebuildJump, "enemy_grid_jump", kJumpFn, {0xe9, 0x2b, 0xb3, 0xf7, 0xff, 0x90, 0x90, 0x90},
         C, 0, 0, grid, {{kOurs, kAllFn}}}};
    CheckRegistrations();
    HandFlood();
    HandGrid();
    RandomFlood();
    Whole();
    RandomGrid();
    return Finish();
}
