// Offline test of games/zeus/reimpl/map/map_walks (0x493c80, 0x588d30, 0x4a39d0), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments, answer with bits above al set where only al is looked at,
// and write what the real ones may write. Hand-written cases with literals; random states against a second model: eax,
// all of the memory, the calls, only declared bytes written, every branch mark reached. The desirability's walk runs
// with the building table at another place too, its old place filled with rubbish; the flood also over the whole grid,
// where the queue comes round to its start. This checks our code against our reading of the original; that it is the
// same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/map/map_walks.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitEnd = kLitBuildings + 4000 * kLitSize;
constexpr u32 kPlace = 0x700000; // where the building table goes in the moved cases
constexpr u32 kLitFirsts = 0xda2bd0, kLitEnds = 0xda2840, kLitStarts = 0xda24b0;
constexpr u32 kLitHeight = 0xda2f7c, kLitStart = 0xda2f80, kLitTile = 0xda2418;
constexpr u32 kLitGrid = 0xd26e98, kLitTerrain = 0xcce128, kLitBits = 0xd00d68, kLitDesirability = 0xc9b4e8;
constexpr u32 kLitWalk = 0x105fe40, kLitDistance = 0x1079460, kLitQueue = 0x10ac0a0;
constexpr u32 kLitSearches = 0x102d1c4, kLitFrom = 0x102d1f4, kLitTail = 0x102d1f8, kLitHead = 0x102d1fc;
constexpr u32 kLitFlag = 0x10df2c0, kLitY = 0xf13940, kLitX = 0xf13944;
constexpr u32 kCostFn = 0x433d50, kAddFn = 0x4a4bf0, kTreeFn = 0x4a96e0, kRingFn = 0x4a37d0;
constexpr u32 kTiles = 228 * 228;

bool g_there = false;
u32 Bld(int n, u32 field)
{
    return (g_there ? kPlace : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
}
const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitEnd, kPlace - kLitBuildings}};
void MoveTable(bool there)
{
    if (there == g_there) {
        return;
    }
    const u32 size = kLitEnd - kLitBuildings;
    std::memcpy(Mem(there ? kPlace : kLitBuildings), Mem(there ? kLitBuildings : kPlace), size);
    std::memset(Mem(there ? kLitBuildings : kPlace), 0x01, size);
    g_there = there;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 1 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitEnd : 0;
}

// --- the callees

int __cdecl FakeCost(int type, int kind)
{
    Record(kCostFn, 0, static_cast<u32>(type), static_cast<u32>(kind));
    return static_cast<int>(Hash(static_cast<u32>(type), static_cast<u32>(kind)));
}
int __cdecl FakeAdd(int x, int y, int size, int value, int every, int step, int rings)
{
    Record(kAddFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size), static_cast<u32>(value));
    Record(kAddFn, 1, static_cast<u32>(every), static_cast<u32>(step), static_cast<u32>(rings));
    const u32 tile = static_cast<u32>(Rd<s32>(kLitStart) + 228 * y + x);
    Wr<u32>(kLitTile, tile);
    Wr<u8>(kLitDesirability + tile, static_cast<u8>(Rd<u8>(kLitDesirability + tile) + value));
    return static_cast<int>(Hash(tile, 31));
}
int __thiscall FakeTree(void *self, int building)
{
    Record(kTreeFn, Where(self), static_cast<u32>(building));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(building), 32), building % 2 != 0));
}
int g_foundAt = 0; // the ring with a tile
int __cdecl FakeRing(int x, int y, int size, int ring)
{
    Record(kRingFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size), static_cast<u32>(ring));
    Wr<u32>(kLitX, Hash(static_cast<u32>(x), static_cast<u32>(ring)));
    Wr<u32>(kLitY, Hash(static_cast<u32>(y), static_cast<u32>(ring)));
    Wr<u32>(kLitTile, static_cast<u32>(ring));
    return ring == g_foundAt ? 0x100 : 0; // the whole of eax counts
}

// --- the models

void AddOf(int x, int y, int type)
{
    int v[4];
    for (int k = 0; k < 4; ++k) {
        v[k] = FakeCost(type, k + 1);
    }
    FakeAdd(x, y, 1, v[0], v[1], v[2], v[3]);
}
int ModelTerrain()
{
    const s32 height = Rd<s32>(kLitHeight);
    for (s32 y = 0; y < height; ++y) {
        const u32 r = 4 * static_cast<u32>(y);
        const s32 first = Rd<s32>(kLitFirsts + r);
        for (s32 x = first; x < Rd<s32>(kLitEnds + r); ++x) {
            const u32 tile = static_cast<u32>(Rd<s32>(kLitStarts + r) + x - first);
            const s32 b = Rd<s16>(kLitGrid + 2 * tile);
            const u16 type = b ? Rd<u16>(Bld(b, 0x10)) : 0;
            const u32 terrain = Rd<u32>(kLitTerrain + 4 * tile);
            const u8 bits = Rd<u8>(kLitBits + tile);
            if (type == 0x76 || type == 0x7e) {
                AddOf(x, y, type);
            }
            else if (bits >= 0x80) {
                if (terrain & 2) {
                    AddOf(x, y, 2);
                }
                else {
                    Wr<u8>(kLitBits + tile, static_cast<u8>(bits - 0x80));
                }
            }
            else if (terrain & 0x20) {
                AddOf(x, y, 0x80);
            }
            else if (terrain & 0x1000) {
                FakeAdd(x, y, 1, -2, 1, 1, 2);
            }
        }
    }
    return height;
}

// Entry by entry, as the queue in the game's memory: a tile outside the grid reads and writes its other tables.
int ModelReach(int x1, int y1, int x2, int y2)
{
    std::memset(Mem(kLitDistance), 0, kTiles * 4);
    Wr<u32>(kLitFlag, 1);
    const s32 start = Rd<s32>(kLitStart);
    const s32 from = start + 228 * y1 + x1, to = start + 228 * y2 + x2;
    Wr<s32>(kLitFrom, from);
    Wr<u32>(kLitSearches, Rd<u32>(kLitSearches) + 1);
    Wr<u32>(kLitDistance + 4 * static_cast<u32>(from), 1);
    Wr<u32>(kLitQueue, Rd<u32>(kLitFrom));
    Wr<u32>(kLitHead, 0);
    Wr<u32>(kLitTail, 1);
    do {
        const s32 at = Rd<s32>(kLitQueue + 4 * Rd<u32>(kLitHead));
        if (at == to) {
            break;
        }
        const u32 next = Rd<u32>(kLitDistance + 4 * static_cast<u32>(at)) + 1;
        for (const s32 step : {-228, 1, 228, -1}) {
            const u32 a = static_cast<u32>(at + step);
            if (Rd<u32>(kLitDistance + 4 * a) != 0 || !(Rd<u16>(kLitWalk + 2 * a) & 0x13d)) {
                continue;
            }
            if (Rd<u32>(kLitTerrain + 4 * a) >> 28 & 1 &&
                !(FakeTree(Self(0xdb68aa), Rd<s16>(kLitGrid + 2 * a)) & 0xff)) {
                continue;
            }
            Wr<u32>(kLitDistance + 4 * a, next);
            const u32 tail = Rd<u32>(kLitTail);
            Wr<u32>(kLitQueue + 4 * tail, a);
            Wr<u32>(kLitTail, tail == kTiles - 1 ? 0 : tail + 1);
        }
        const u32 head = Rd<u32>(kLitHead);
        Wr<u32>(kLitHead, head == kTiles - 1 ? 0 : head + 1);
    } while (Rd<u32>(kLitHead) != Rd<u32>(kLitTail));
    return to >= 0 && Rd<u32>(kLitDistance + 4 * static_cast<u32>(to)) != 0;
}

int ModelRings(int x, int y, int size, int rings)
{
    int found = 0;
    for (int ring = 0; ring <= rings && !found; ++ring) {
        found = FakeRing(x, y, size, ring) != 0;
    }
    return found;
}

// --- one call each

enum { kTerrain, kReach, kRings };

bool Terrain(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kTerrain, [] { return zr::DesirabilityUpdateTerrain(); }, [](u32) { return ModelTerrain(); }, what,
                   want);
}
bool Reach(int x1, int y1, int x2, int y2, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kReach, [=] { return zr::FloodReach13d(x1, y1, x2, y2); },
                   [=](u32) { return ModelReach(x1, y1, x2, y2); }, what, want);
}
bool Rings(int x, int y, int size, int rings, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kRings, [=] { return zr::NearestRingTile(x, y, size, rings); },
                   [=](u32) { return ModelRings(x, y, size, rings); }, what, want);
}

// --- the cases

void Plain(int width, int height)
{
    Wr<s32>(kLitHeight, height);
    Wr<s32>(kLitStart, 229);
    for (int y = 0; y < height; ++y) {
        const u32 r = 4 * static_cast<u32>(y);
        Wr<s32>(kLitFirsts + r, 0);
        Wr<s32>(kLitEnds + r, width);
        Wr<s32>(kLitStarts + r, 229 + 228 * y);
    }
}
u32 Tile(int x, int y)
{
    return static_cast<u32>(229 + 228 * y + x);
}

void TerrainCases()
{
    Plain(6, 1);
    u32 want = 1;
    Wr<s16>(kLitGrid + 2 * Tile(0, 0), 12);
    Wr<s16>(Bld(12, 0x10), 0x7e);
    Wr<u8>(kLitBits + Tile(0, 0), 0x80);
    Wr<u8>(kLitBits + Tile(1, 0), 0xc5);
    Wr<u32>(kLitTerrain + 4 * Tile(1, 0), 0x1020);
    Wr<u8>(kLitBits + Tile(2, 0), 0x81);
    Wr<u32>(kLitTerrain + 4 * Tile(2, 0), 0x1022);
    Wr<u32>(kLitTerrain + 4 * Tile(3, 0), 0x1022);
    Wr<u32>(kLitTerrain + 4 * Tile(4, 0), 0x1002);
    Wr<u32>(kLitTerrain + 4 * Tile(5, 0), 0x10);
    Terrain("a building of type 0x7e, a bit to clear, the types 2 and 0x80, the bit 0x1000, nothing", &want);
    Check(Rd<u8>(kLitBits + Tile(0, 0)) == 0x80 && Rd<u8>(kLitBits + Tile(1, 0)) == 0x45 &&
              Rd<u8>(kLitBits + Tile(2, 0)) == 0x81,
          "one bit cleared, the rest of the byte kept");
    const Made last{kAddFn, 0, {4, 0, 1, 0xfffffffeu}}, lastRest{kAddFn, 1, {1, 1, 2, 0}};
    Check(g_made.size() == 3 * 6 + 2 && g_made[0] == Made{kCostFn, 0, {0x7e, 1, 0, 0}} &&
              g_made[6] == Made{kCostFn, 0, {2, 1, 0, 0}} && g_made[12] == Made{kCostFn, 0, {0x80, 1, 0, 0}} &&
              g_made[18] == last && g_made[19] == lastRest,
          "the types asked about, and -2, 1, 1, 2");
    for (int height : {0, -1}) {
        want = static_cast<u32>(height);
        Wr<s32>(kLitHeight, height);
        Terrain("a map without rows", &want);
        Check(g_made.empty(), "nothing done");
    }
    g_parts = {{0x92e000, 0xa40000}, {kPlace, kPlace + 0x112000}, {0xc9b000, 0xca9000}, {0xd00000, 0xd0e000},
               {0xda2000, 0xda3000}};
    for (int round = 0; round < 1500; ++round) {
        MoveTable(round / 100 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        const int width = Rnd(1, 12), height = Pick({0, 1, 2, 3, 6});
        Plain(width, height);
        for (int b = -1; b < 40; ++b) {
            Wr<u16>(Bld(b, 0x10), static_cast<u16>(Pick({0x76, 0x7e, 0x77, 0x176, 0x7f, Rnd(0, 300)})));
        }
        for (int y = 0; y < height; ++y) {
            const u32 r = 4 * static_cast<u32>(y);
            const int first = Rnd(0, 4);
            Wr<s32>(kLitFirsts + r, first);
            Wr<s32>(kLitStarts + r, 229 + 228 * y + first);
            Wr<s32>(kLitEnds + r, Rnd(0, width));
            for (int x = 0; x < width; ++x) {
                Wr<s16>(kLitGrid + 2 * Tile(x, y), static_cast<s16>(OneIn(2) ? 0 : Rnd(-1, 39)));
                Wr<u8>(kLitBits + Tile(x, y), static_cast<u8>(OneIn(2) ? Rnd(0, 255) : 0));
                Wr<u32>(kLitTerrain + 4 * Tile(x, y),
                        static_cast<u32>(g_rng()) & static_cast<u32>(Pick({-1, 0x1002, 0x22, 0x100000})));
            }
        }
        Terrain();
    }
    MoveTable(false);
}

void ReachCases()
{
    std::memset(Mem(kLitTerrain), 0, kTiles * 4);
    std::memset(Mem(kLitWalk), 0, kTiles * 2);
    Plain(20, 20);
    u32 want = 1;
    for (int x = 1; x <= 5; ++x) {
        Wr<u16>(kLitWalk + 2 * Tile(x, 3), static_cast<u16>(std::initializer_list<int>{1, 4, 8, 0x30, 0x100}.begin()[x - 1]));
    }
    Wr<u32>(kLitSearches, 0xffffffff);
    Reach(1, 3, 5, 3, "a road of five tiles, a bit each", &want);
    Check(Rd<u32>(kLitDistance + 4 * Tile(5, 3)) == 5 && Rd<u32>(kLitSearches) == 0, "four steps; one more search");
    want = 0;
    Wr<u16>(kLitWalk + 2 * Tile(3, 3), 0xfec2);
    Reach(1, 3, 5, 3, "every bit that does not count", &want);
    Wr<u16>(kLitWalk + 2 * Tile(3, 3), 0xff);
    Wr<u32>(kLitTerrain + 4 * Tile(3, 3), 0x10000000);
    Wr<s16>(kLitGrid + 2 * Tile(3, 3), 6);
    Reach(1, 3, 5, 3, "a building that is no orchard's tree", &want);
    Wr<s16>(kLitGrid + 2 * Tile(3, 3), -7);
    want = 1;
    Reach(1, 3, 5, 3, "an orchard's tree", &want);
    want = 0;
    Reach(1, 3, -2, -2, "a target before the map: the whole of it is filled", &want);
    Check(Rd<u32>(kLitDistance + 4 * Tile(5, 3)) == 5, "the far end has its distance");
    want = 1;
    Reach(9, 9, 9, 9, "from a tile to itself, blocked or not", &want);

    g_parts = {{0x102d000, 0x102e000}, {0x105f000, 0x10e0000}};
    for (int round = 0; round < 2500; ++round) {
        g_salt = static_cast<u32>(g_rng());
        const int density = Pick({40, 60, 80});
        const int size = Rnd(3, 16);
        std::memset(Mem(kLitWalk), 0, 228 * 24 * 2);
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                Wr<u16>(kLitWalk + 2 * Tile(x, y),
                        static_cast<u16>(Rnd(1, 100) <= density ? static_cast<int>(g_rng()) : Pick({0, 2, 0x40, 0xfec2})));
                Wr<u32>(kLitTerrain + 4 * Tile(x, y), static_cast<u32>(g_rng()) & (OneIn(3) ? 0xffffffffu : 0xefffffffu));
                Wr<s16>(kLitGrid + 2 * Tile(x, y), static_cast<s16>(Rnd(-99, 99)));
            }
        }
        Wr<u32>(kLitSearches, static_cast<u32>(g_rng()));
        const bool away = OneIn(5);
        Reach(Rnd(0, size - 1), Rnd(0, size - 1), away ? -2 : Rnd(0, size - 1), away ? -2 : Rnd(0, size - 1));
    }
    // The whole grid open: 51,984 tiles, as many as the queue has places.
    std::memset(Mem(kLitTerrain), 0, kTiles * 4);
    std::memset(Mem(kLitWalk), 1, kTiles * 2);
    Wr<s32>(kLitStart, 0);
    for (int round = 0; round < 60; ++round) {
        std::memset(Mem(kLitQueue), 0xff, kTiles * 4 + 228 * 4);
        const int from = std::initializer_list<int>{0, 227, 227 * 228, kTiles - 1, kTiles, 114 * 228 + 114}.begin()[round % 6];
        Reach(round < 6 ? from : Rnd(0, static_cast<int>(kTiles) - 1), 0, -1, 0);
    }
    // From the place after the grid, which leaves one tile to spare: that one is blocked in the first row, where the
    // last tiles are reached (a row's end leads on to the next row), so that the last place is taken going north too.
    for (int round = 0; round < 60; ++round) {
        std::memset(Mem(kLitQueue), 0xff, kTiles * 4 + 228 * 4);
        const u32 blocked = kLitWalk + 2 * static_cast<u32>(Rnd(105, 122));
        Wr<u16>(blocked, 0);
        Reach(static_cast<int>(kTiles) - Pick({0, 0, 1}), 0, -1, 0);
        Wr<u16>(blocked, 0x101);
    }
}

void RingCases()
{
    u32 want = 0;
    g_foundAt = 3;
    Rings(4, 5, 2, 2, "nothing in the rings 0 .. 2", &want);
    Check(g_made.size() == 3, "three rings");
    want = 1;
    Rings(4, 5, 2, 3, "a tile in the last ring", &want);
    Check(g_made.size() == 4 && g_made[3] == Made{kRingFn, 0, {4, 5, 2, 3}}, "four rings");
    want = 0;
    Rings(4, 5, 2, -1, "no ring", &want);
    Check(g_made.empty(), "nothing done");
    g_parts = {{0xda2000, 0xda3000}, {0xf13000, 0xf14000}};
    for (int round = 0; round < 1000; ++round) {
        g_foundAt = Rnd(-1, 9);
        Rings(static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(g_rng()), Rnd(-2, 8));
    }
}

} // namespace

int main()
{
    Begin(3);
    WriteJump(kCostFn, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kAddFn, reinterpret_cast<const void *>(&FakeAdd));
    WriteJump(kTreeFn, reinterpret_cast<const void *>(&FakeTree));
    WriteJump(kRingFn, reinterpret_cast<const void *>(&FakeRing));
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    g_functions = {
        {&zr::kDesirabilityUpdateTerrain, "desir_terrain", 0x493c80, {0xa1, 0x7c, 0x2f, 0xda, 0x00, 0x83, 0xec, 0x18}, C,
         0, 22, {{kLitBits, kTiles}, {kLitDesirability, kTiles}, {kLitTile, 4}}, {{kTwice, kCostFn}, {kTwice, kAddFn}}},
        {&zr::kFloodReach13d, "reach_13d", 0x588d30, {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}, C, 4, 50,
         {{0x10790d0, 0xccd8 * 4}, {kLitQueue, kTiles * 4}, {kLitSearches, 4}, {kLitFrom, 12}, {kLitFlag, 4}},
         {{kOurs, kTreeFn}}},
        {&zr::kNearestRingTile, "nearest_ring", 0x4a39d0, {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x33}, C, 4, 6,
         {{kLitY, 8}, {kLitTile, 4}}, {{kOurs, kRingFn}}}};
    CheckRegistrations();
    TerrainCases();
    ReachCases();
    RingCases();
    return Finish();
}
