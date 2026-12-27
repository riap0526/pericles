// Offline test of games/zeus/reimpl/map/route_mask (0x5876f0, 0x587b30), against what the disassembly of Zeus.exe
// 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test places its
// data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments, answer with bits above al set where only al is looked
// at, and write what the real ones may write. In a third of the random cases they also change what lies on the map, the
// buildings' types, the image pack's count and the map's size, so that a value read too early, too late or twice shows.
// Hand-written cases with literals: each bit of the terrain alone and which rule goes first, the repair of a tile whose
// building is not there (it asks for the group 9 when there are 9), the images of the small objects (the group 17 when
// there are 17), every building type and types with a high byte, the rectangle's sides, the last argument, which
// nothing reads. They run a second time with the building table at another place and with more records, its old place
// filled with rubbish. Random maps against a second model, half of them with the table moved: eax, all of the memory,
// the calls, only declared bytes written, every branch mark reached.
//
// One jump has no case because nothing gets there with it taken: 0x587ac2 asks for the bit 4 of a tile that has the bit
// 0x10000, and a tile with both has left at 0x5877dc.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "core/hook/limit_table.h"
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/map/route_mask.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitTiles = 51984, kLitRow = 228;
constexpr u32 kLitMasks = 0x105fe40, kLitTerrain = 0xcce128, kLitImages = 0xd4cfc8, kLitObjects = 0x666930;
constexpr u32 kLitOn = 0xd26e98, kLitGrowth = 0xc1c648, kLitRandom = 0xca7ff8;
constexpr u32 kLitEdges = 0xd404b8, kLitFlags = 0xd00d68, kLitRepairs = 0x10df2dc;
constexpr u32 kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitFirst = 0xda2f80;
constexpr u32 kLitGroups = 0x12ef940, kLitGroupCount = 0x12fc574;
constexpr u32 kLitModels = 0xfe5100, kLitTracks = 0xff80d0, kLitNote = 0xfe463c;
constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitCount = 4000;
constexpr u32 kLitEnd = kLitBuildings + kLitCount * kLitSize;
constexpr u32 kPlace = 0x700000, kMoreCount = 6000; // where the building table goes, and how many it has there
constexpr u32 kUpdateFn = 0x5876f0, kListedFn = 0x56f3b0, kSanctuaryFn = 0x5344a0, k9cFn = 0x546530;

// Small objects of 0x20 bytes, the first three with 0 at +0x18, and the image pack's groups of 8 bytes.
constexpr u32 kObjectsAt = 0x650000, kGroupsAt = 0x651000;
constexpr u32 kObjectStep = 0x20, kGroupsMade = 24;
constexpr int kEmptyObjects = 3, kObjectsMade = 8;
constexpr s32 kFew = 45; // the buildings with a type of their own in the random cases; with them the last five

// The image packs' records lie past the end of the range the harness copies: they get memory here too, but are not part
// of what it compares and puts back.
constexpr u32 kMemoryEnd = 0x1300000;
void BeginLarger(std::size_t functions)
{
    g_memory = static_cast<u8 *>(
        VirtualAlloc(nullptr, kMemoryEnd - kLow, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        std::exit(1);
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    g_marks.assign(functions, {});
}
struct Pack {
    s32 count;
    u32 groups;
    bool operator==(const Pack &) const = default;
};
Pack PackNow()
{
    Pack p{};
    std::memcpy(&p.count, g_memory + (kLitGroupCount - kLow), 4);
    std::memcpy(&p.groups, g_memory + (kLitGroups - kLow), 4);
    return p;
}
void PutPack(const Pack &p)
{
    std::memcpy(g_memory + (kLitGroupCount - kLow), &p.count, 4);
    std::memcpy(g_memory + (kLitGroups - kLow), &p.groups, 4);
}

bool g_there = false;
u32 Bld(s32 n, u32 field)
{
    return (g_there ? kPlace : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
}
s32 LastBuilding()
{
    return static_cast<s32>(g_there ? kMoreCount : kLitCount) - 1;
}
const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitEnd, kPlace - kLitBuildings}};
const core::site::EnlargedTable kMore{kLitBuildings, kMoreCount};
void MoveTable(bool there)
{
    if (there == g_there) {
        return;
    }
    const u32 size = kLitCount * kLitSize;
    if (there) {
        std::memcpy(Mem(kPlace), Mem(kLitBuildings), size);
        std::memset(Mem(kPlace + size), 0, (kMoreCount - kLitCount) * kLitSize);
        std::memset(Mem(kLitBuildings), 0x3a, size);
    }
    else {
        std::memcpy(Mem(kLitBuildings), Mem(kPlace), size);
        std::memset(Mem(kPlace), 0x3a, kMoreCount * kLitSize);
    }
    g_there = there;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 1 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitEnd : 0;
    core::site::g_enlarged = there ? &kMore : nullptr;
    core::site::g_enlargedCount = there ? 1 : 0;
}

// --- the callees

bool g_change = false;        // they change what the caller may read after the call
std::function<void()> g_also; // what they do besides in a hand-written case
int g_9c = -1;                // what 0x546530 has in al (-1: by the building)
int g_listed = -1;            // the one building whose tiles are listed (-1: by the tile, 0: none)
u32 g_answer = 0;             // what the update answers to the rebuild (0: by its arguments)
struct Area {
    u32 first, width, height;
};
Area g_area{0, 1, 1}; // the tiles they change

constexpr u32 kGrounds[] = {
    0,       0,       0,       0,       0,        1,          2,          4,        5,        8,        8,
    8,       8,       8,       0x8000,  0x8000,   0x8008,     0x10,       0x20,     0x40,     0x48,     0x48,
    0x48,    0x8040,  0x8048,  0x200,   0x400,    0x440,      0x800440,   0x800448, 0x800400, 0x1000,   0x1004,
    0x4000,  0x10000, 0x10004, 0x10008, 0x20000,  0x20000,    0x20004,    0x20008,  0x40000,  0x40004,  0x80000,
    0x80440, 0x100000, 0x800000, 0x10040, 0x10000000, 0x10000008, 0x20000000};
constexpr int kGroundCount = static_cast<int>(std::size(kGrounds));

constexpr u16 kTypes[] = {0x7b, 0xa4, 0x24, 0x23, 0xd9,  0x76,  0x7e,  0x86,   0xc7,   0xc7,  0xc7,
                          0xc7, 0x53, 0x54, 0x62, 0x63,  0x64,  0x64,  0x72,   0x72,   0x73,  0x74,
                          0x75, 5,    0,    0x17b, 0x1c7, 0x1a4, 0x164, 0x8064, 0xffff, 0x9c};
constexpr u32 kTypeCount = static_cast<u32>(std::size(kTypes));

void Shake(u32 h)
{
    if (g_also) {
        g_also();
    }
    if (!g_change) {
        return;
    }
    const u32 tile = g_area.first + (h >> 9) % g_area.height * kLitRow + h % g_area.width, v = h >> 12;
    switch ((h >> 5) & 7) {
    case 0: Wr<u32>(kLitTerrain + 4 * tile, kGrounds[v % static_cast<u32>(kGroundCount)]); break;
    case 1: Wr<u16>(kLitMasks + 2 * tile, static_cast<u16>(v)); break;
    case 2: Wr<u16>(kLitOn + 2 * tile, static_cast<u16>(v % static_cast<u32>(kFew))); break;
    case 3: PutPack({static_cast<s32>(8 + v % 10), PackNow().groups}); break;
    case 4: Wr<u32>(kLitImages + 4 * tile, Rd<u32>(kLitImages + 4 * tile) + 1); break;
    case 5:
        Wr<u32>(kLitWidth, v % 9);
        Wr<u32>(kLitHeight, v % 7);
        Wr<u32>(kLitFirst, v % 1000);
        break;
    case 6: Wr<u32>(kLitObjects + 4 * tile, 0); break;
    default: Wr<u8>(kLitGrowth + tile, v & 1 ? 0xff : 0); break;
    }
}

int __thiscall FakeSanctuary(void *self, int type)
{
    Record(kSanctuaryFn, Where(self), static_cast<u32>(type));
    const u32 h = Hash(static_cast<u32>(type), 51);
    bool is = (type >= 0x54 && type <= 0x62) || type == 0x75;
    if (g_change) {
        is = is != (h % 7 == 0);
        for (s32 n = 0; n < kFew; ++n) { // the one asked about is among them
            if ((h >> 8) % 3 == 0 && Rd<s16>(Bld(n, 0x10)) == type) {
                Wr<u16>(Bld(n, 0x10), (h >> 16) & 1 ? static_cast<u16>(0xc7) : kTypes[(h >> 17) % kTypeCount]);
            }
        }
    }
    Shake(h);
    return static_cast<int>(AlIn(h | 0x100, is ? 1 + (h >> 20) % 255 : 0));
}
int __thiscall Fake9c(void *self, int building)
{
    Record(k9cFn, Where(self), static_cast<u32>(building));
    const u32 h = Hash(static_cast<u32>(building), 52);
    Wr<s32>(kLitNote + 16 * (h % 170), building);
    Shake(h);
    return static_cast<int>(AlIn(h | 0x100, g_9c >= 0 ? static_cast<u32>(g_9c) : (h & 0x400 ? 0x40u : 0u)));
}
int __thiscall FakeListed(void *self, int tile, int building)
{
    Record(kListedFn, Where(self), static_cast<u32>(tile), static_cast<u32>(building));
    const u32 h = Hash(static_cast<u32>(tile), static_cast<u32>(building));
    Shake(h);
    const bool is = g_listed < 0 ? (h & 0x800) != 0 : g_listed != 0 && building == g_listed;
    return static_cast<int>(AlIn(h | 0x100, is ? 1 : 0));
}

// The update as the rebuild reaches it, at the game's address: also what is in the mask when it is called.
int __cdecl FakeUpdate(int x1, int y1, int x2, int y2, int last)
{
    Record(kUpdateFn, 0, static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    u32 inside = 0;
    for (u32 at = 0; at < 2 * kLitTiles; at += 4) {
        inside = inside * 31u + Rd<u32>(kLitMasks + at);
    }
    Record(kUpdateFn, 1, static_cast<u32>(last), inside);
    const u32 h = Hash(static_cast<u32>(x2), static_cast<u32>(y2)), tile = h % kLitTiles;
    Wr<u16>(kLitMasks + 2 * tile, static_cast<u16>(h | 1));
    Wr<u32>(kLitTerrain + 4 * tile, h);
    Wr<u32>(kLitImages + 4 * tile, h);
    Wr<u8>(kLitEdges + tile, 0x40);
    Wr<u8>(kLitFlags + tile, static_cast<u8>(h));
    Wr<u32>(kLitRepairs, h);
    Wr<u32>(kLitNote + 16 * (h % 170), h);
    return static_cast<int>(g_answer ? g_answer : h);
}

// --- the models

u32 TileOf(int x, int y)
{
    return Rd<u32>(kLitFirst) + static_cast<u32>(y) * kLitRow + static_cast<u32>(x);
}
void Add(u32 tile, u32 bits)
{
    Wr<u16>(kLitMasks + 2 * tile, static_cast<u16>(Rd<u16>(kLitMasks + 2 * tile) | bits));
}
// The first image of the group last, or of the group 0 when the pack has no more than last - 1 groups.
u32 FirstImage(s32 last)
{
    const Pack p = PackNow();
    return Rd<u32>(p.groups + (p.count >= last ? 8 * static_cast<u32>(last) : 0) + 4) + 0x14000;
}
void ModelRepair(u32 tile, u32 terrain)
{
    Wr<u32>(kLitTerrain + 4 * tile, terrain & 0xfffffff7);
    Wr<u32>(kLitImages + 4 * tile, FirstImage(9) + Rd<u8>(kLitRandom + tile) % 8);
    Wr<u8>(kLitEdges + tile, 0x40);
    Wr<u8>(kLitFlags + tile, static_cast<u8>(Rd<u8>(kLitFlags + tile) / 16 * 16));
    Wr<u32>(kLitRepairs, Rd<u32>(kLitRepairs) + 1);
}
void ModelListed(u32 tile, s32 building)
{
    const int listed = FakeListed(Self(kLitTracks), static_cast<int>(tile), building);
    Add(tile, listed & 0xff ? 0x200 : 2);
}
void ModelBuilding(u32 tile, s32 building)
{
    switch (Rd<u16>(Bld(building, 0x10))) {
    case 0x7b: Add(tile, 4); return;
    case 0x86: Add(tile, 0x40); return;
    case 0xa4: Add(tile, 0x20); return;
    case 0x23: case 0x24: case 0x76: case 0x7e: case 0xd9: Add(tile, 0x10); return;
    default: break;
    }
    const s32 type = Rd<s16>(Bld(building, 0x10));
    if ((FakeSanctuary(Self(kLitModels), type) & 0xff) || (type >= 0x64 && type <= 0x72)) {
        const int says = Fake9c(Self(kLitModels), building);
        Add(tile, says & 0xff ? 0x20 : 2);
    }
    else if (Rd<u16>(Bld(building, 0x10)) == 0xc7) { // read again
        ModelListed(tile, building);
    }
    else {
        Add(tile, 2);
    }
}
void ModelTile(u32 tile)
{
    const u32 all = Rd<u32>(kLitTerrain + 4 * tile);
    const auto has = [all](u32 bits) { return (all & bits) != 0; };
    const s32 building = Rd<s16>(kLitOn + 2 * tile);
    if (has(0x80000) || (has(4) && has(0x10000))) {
        Add(tile, 2);
    }
    else if (has(0x40) && has(0x400) && !has(0x800000)) {
        Wr<u16>(kLitMasks + 2 * tile, 0x100);
    }
    else if (has(0x40)) {
        Add(tile, 4);
        if (has(0x8008) && building == 0) {
            ModelRepair(tile, all);
        }
        else if (has(0x8008) && Rd<u16>(Bld(building, 0x10)) == 0xc7) {
            ModelListed(tile, building);
        }
    }
    else if (has(0x400 | 0x20)) {
        Add(tile, 0x10);
    }
    else if (has(0x200)) {
        Add(tile, 2);
    }
    else if (has(0x20000) && Rd<u8>(kLitGrowth + tile) != 0xff) {
        Add(tile, 0x80);
    }
    else if (has(0x10000000)) {
        Add(tile, 0x20);
    }
    else if (has(0x8008)) {
        if (building == 0) {
            ModelRepair(tile, all);
        }
        else {
            ModelBuilding(tile, building);
        }
    }
    else if (const u32 object = Rd<u32>(kLitObjects + 4 * tile); object != 0 && Rd<u8>(object + 0x18) == 0) {
        const s32 place = static_cast<s32>(Rd<u32>(kLitImages + 4 * tile) - FirstImage(17));
        const bool one = place == 6 || place == 8 || place == 10 || place == 12;
        Add(tile, place >= 0 && place <= 5 ? 0x10 : (one ? 1 : 2));
    }
    else if (has(4)) {
        Add(tile, 2);
    }
    else if (has(0x10000 | 0x60000 | 0x1000 | 1)) {
        Add(tile, 0x10);
    }
    else {
        // Of the bits kept (0x2dffd66f), those not asked for above. The others do not matter.
        Add(tile, has(0x2df04002) ? 2 : 0x10);
    }
}
int ModelUpdate(int x1, int y1, int x2, int y2)
{
    const s32 width = Rd<s32>(kLitWidth), height = Rd<s32>(kLitHeight);
    const u32 first = Rd<u32>(kLitFirst);
    x1 = std::max(x1, 0);
    y1 = std::max(y1, 0);
    x2 = x2 < width ? x2 : width - 1;
    y2 = y2 < height ? y2 : height - 1;
    if (y1 > y2) {
        return y1;
    }
    for (s32 y = y1; y <= y2; ++y) {
        for (s32 x = x1; x <= x2; ++x) {
            ModelTile(first + static_cast<u32>(y) * kLitRow + static_cast<u32>(x));
        }
    }
    return 0;
}
int ModelRebuild()
{
    std::memset(Mem(kLitMasks), 0, 2 * kLitTiles);
    return FakeUpdate(0, 0, Rd<s32>(kLitWidth) - 1, Rd<s32>(kLitHeight) - 1, 1);
}

// --- one call each

enum { kUpdate, kRebuild };

std::string Named(const char *what)
{
    return std::string(what) + (g_there ? " (the building table moved)" : "");
}
void Is(bool ok, const char *what)
{
    Check(ok, Named(what).c_str());
}

// What the callees change besides what the registration names.
std::vector<ri::Region> Extra()
{
    if (!g_change && !g_also) {
        return {};
    }
    return {{Bld(0, 0x10), 2, kLitSize, g_there ? kMoreCount : kLitCount},
            {kLitOn, 2 * kLitTiles},
            {kLitObjects, 4 * kLitTiles},
            {kLitGrowth, kLitTiles},
            {kLitWidth, 12}};
}
bool Update(int x1, int y1, int x2, int y2, int last, const char *what = nullptr, const u32 *want = nullptr,
            const std::vector<ri::Region> &more = {})
{
    const Pack before = PackNow();
    Pack after{};
    std::vector<ri::Region> writes = Extra();
    writes.insert(writes.end(), more.begin(), more.end());
    const std::string name = what ? Named(what) : std::string();
    const bool ok = Compare(
        kUpdate,
        [=] {
            PutPack(before);
            return zr::RouteMaskUpdate(x1, y1, x2, y2, last);
        },
        [=, &after](u32) {
            const int answer = ModelUpdate(x1, y1, x2, y2);
            after = PackNow();
            return answer;
        },
        what ? name.c_str() : nullptr, want, writes);
    const bool same = PackNow() == after;
    if (!same) {
        Is(false, "the image pack's record is left as it is");
    }
    PutPack(before);
    return ok && same;
}
bool Rebuild(const char *what = nullptr, const u32 *want = nullptr)
{
    const std::string name = what ? Named(what) : std::string();
    return Compare(kRebuild, [] { return zr::RouteMaskRebuild(); }, [](u32) { return ModelRebuild(); },
                   what ? name.c_str() : nullptr, want);
}

// --- the cases

void Zero(u32 address, u32 size)
{
    std::memset(Mem(address), 0, size);
}
void Map(int width, int height, u32 first)
{
    Wr<s32>(kLitWidth, width);
    Wr<s32>(kLitHeight, height);
    Wr<u32>(kLitFirst, first);
}
void MakeObjects(u32 at)
{
    static constexpr u8 kFull[] = {1, 2, 0x10, 0x80, 0xff};
    for (int k = 0; k < kObjectsMade; ++k) {
        const u32 object = at + static_cast<u32>(k) * kObjectStep;
        const bool empty = k < kEmptyObjects;
        std::memset(Mem(object), empty ? 0x5a : 0, kObjectStep);
        Wr<u8>(object + 0x18, empty ? static_cast<u8>(0) : kFull[k - kEmptyObjects]);
    }
}
void MakeGroups(u32 at) // the first images 0x100, 0x110, ..; the group 9 has 0x190, the group 17 has 0x210
{
    for (u32 k = 0; k < kGroupsMade; ++k) {
        Wr<u32>(at + 8 * k, 0x7777);
        Wr<u32>(at + 8 * k + 4, 0x100 + 0x10 * k);
    }
}
// An empty map, the callees back to their usual answers.
void Clean(int width, int height, u32 first)
{
    for (const u32 grid : {kLitTerrain, kLitImages, kLitObjects}) {
        Zero(grid, 4 * kLitTiles);
    }
    for (const u32 grid : {kLitMasks, kLitOn}) {
        Zero(grid, 2 * kLitTiles);
    }
    for (const u32 grid : {kLitGrowth, kLitRandom, kLitEdges, kLitFlags}) {
        Zero(grid, kLitTiles);
    }
    Map(width, height, first);
    MakeObjects(kObjectsAt);
    MakeGroups(kGroupsAt);
    PutPack({static_cast<s32>(kGroupsMade), kGroupsAt});
    Wr<u32>(kLitRepairs, 0);
    g_change = false;
    g_also = nullptr;
    g_9c = g_listed = -1;
    g_answer = 0;
}
void Ground(int x, int y, u32 terrain)
{
    Wr<u32>(kLitTerrain + 4 * TileOf(x, y), terrain);
}
void Bits(int x, int y, u32 bits)
{
    Wr<u16>(kLitMasks + 2 * TileOf(x, y), static_cast<u16>(bits));
}
u32 BitsOf(int x, int y)
{
    return Rd<u16>(kLitMasks + 2 * TileOf(x, y));
}
void Type(s32 building, u32 type)
{
    Wr<u16>(Bld(building, 0x10), static_cast<u16>(type));
}
void Put(int x, int y, s32 building, u32 terrain = 8)
{
    Ground(x, y, terrain);
    Wr<s16>(kLitOn + 2 * TileOf(x, y), static_cast<s16>(building));
}
// The bits of a row's tiles from (x, y) on.
void Want(int x, int y, const std::vector<u32> &want, const char *what)
{
    std::string line = what;
    bool ok = true;
    for (std::size_t k = 0; ok && k < want.size(); ++k) {
        const u32 got = BitsOf(x + static_cast<int>(k), y);
        if (got != want[k]) {
            char part[100];
            std::snprintf(part, sizeof part, ": the tile %u has 0x%x, not 0x%x", static_cast<unsigned>(k),
                          static_cast<unsigned>(got), static_cast<unsigned>(want[k]));
            line += part;
            ok = false;
        }
    }
    Is(ok, line.c_str());
}
void Case(const char *what, int x1, int y1, int x2, int y2, u32 want = 0)
{
    Update(x1, y1, x2, y2, 1, what, &want);
}
bool Called(const std::vector<Made> &calls)
{
    return g_made == calls;
}

void HandTerrain()
{
    Clean(60, 40, 3 * 228 + 5);
    for (int k = 0; k < 32; ++k) {
        Ground(k, 2, 1u << k);
        Bits(k, 2, 0x1400);
    }
    Ground(32, 2, 0x80000);
    Bits(32, 2, 0x1400);
    Case("terrain: each of the 32 bits alone", 0, 2, 31, 2);
    Want(0, 2,
         {0x1410, 0x1402, 0x1402, 0x1400, 0x1410, 0x1410, 0x1404, 0x1410, 0x1410, 0x1402, 0x1410,
          0x1410, 0x1410, 0x1410, 0x1402, 0x1400, 0x1410, 0x1480, 0x1410, 0x1402, 0x1402, 0x1402,
          0x1402, 0x1402, 0x1402, 0x1410, 0x1402, 0x1402, 0x1420, 0x1402, 0x1410, 0x1410, 0x1400},
         "terrain: what each bit adds, nothing on the tile after them");
    Is(Rd<u32>(kLitTerrain + 4 * TileOf(3, 2)) == 0 && Rd<u32>(kLitTerrain + 4 * TileOf(15, 2)) == 0x8000 &&
           Rd<u32>(kLitRepairs) == 2,
       "terrain: 8 and 0x8000 without a building are both repaired, only 8 goes");

    // Which rule goes first, with old bits 0x1401.
    struct Rule {
        u32 terrain;
        u8 growth;
        u32 want;
    };
    static constexpr Rule kRules[] = {
        {0x440, 0, 0x100},       {0x800440, 0, 0x1405},   {0x800400, 0, 0x1411},   {0x80440, 0, 0x1403},
        {0x10004, 0, 0x1403},    {0x10044, 0, 0x1403},    {0x10040, 0, 0x1405},    {0x420, 0, 0x1411},
        {0x220, 0, 0x1411},      {0x600, 0, 0x1411},      {0x20200, 0, 0x1403},    {0x10020000, 0, 0x1481},
        {0x10000200, 0, 0x1403}, {5, 0, 0x1403},          {0x1004, 0, 0x1403},     {0x40004, 0, 0x1403},
        {0x10000002, 0, 0x1421}, {3, 0, 0x1411},          {0x10002, 0, 0x1411},    {0x20000, 0xff, 0x1411},
        {0x20004, 0xff, 0x1403}, {0x30000, 0xff, 0x1411}, {0x20000, 0xfe, 0x1481}, {0x10020000, 0xff, 0x1421},
        {0, 0, 0x1411},          {0xc2002990, 0, 0x1411}, {0x10000004, 0, 0x1421}, {0x240, 0, 0x1405}};
    Clean(60, 40, 3 * 228 + 5);
    std::vector<u32> want;
    for (const Rule &r : kRules) {
        const int x = static_cast<int>(want.size());
        Ground(x, 0, r.terrain);
        Bits(x, 0, 0x1401);
        Wr<u8>(kLitGrowth + TileOf(x, 0), r.growth);
        want.push_back(r.want);
    }
    Case("terrain: which rule goes first", 0, 0, static_cast<int>(want.size()) - 1, 0);
    Want(0, 0, want, "terrain: 0x440 sets the word to 0x100, everything else adds to it");
}

void HandRepair()
{
    const auto repair = [](u32 terrain, s32 groups, u32 image, u32 after, u32 bits, const char *what) {
        Clean(60, 40, 7 * 228);
        Put(4, 4, 0, terrain);
        const u32 tile = TileOf(4, 4);
        Bits(4, 4, 0x1400);
        Wr<u8>(kLitRandom + tile, 0xfd);
        Wr<u8>(kLitEdges + tile, 0x11);
        Wr<u8>(kLitFlags + tile, 0xab);
        Wr<u32>(kLitRepairs, 0xffffffff);
        PutPack({groups, kGroupsAt});
        Case(what, 4, 4, 4, 4);
        Is(Rd<u32>(kLitTerrain + 4 * tile) == after && Rd<u32>(kLitImages + 4 * tile) == image &&
               Rd<u8>(kLitEdges + tile) == 0x40 && Rd<u8>(kLitFlags + tile) == 0xa0 && Rd<u32>(kLitRepairs) == 0 &&
               BitsOf(4, 4) == bits && g_made.empty(),
           "repair: the terrain, the image, the two bytes, the count and the bits");
    };
    repair(0x42000948, 8, 0x14105, 0x42000940, 0x1404, "repair: a road, 8 groups: the group 0");
    repair(0x42000948, 9, 0x14195, 0x42000940, 0x1404, "repair: a road, 9 groups: the group 9, one past them");
    repair(0x42000948, -1, 0x14105, 0x42000940, 0x1404, "repair: a road, the count -1");
    repair(0x42000908, 8, 0x14105, 0x42000900, 0x1400, "repair: a building, 8 groups: the group 0");
    repair(0x42000908, 9, 0x14195, 0x42000900, 0x1400, "repair: a building, 9 groups: the group 9, one past them");
    repair(0x42000908, -1, 0x14105, 0x42000900, 0x1400, "repair: a building, the count -1");

    Clean(60, 40, 7 * 228);
    Ground(0, 0, 0x8048);
    Ground(1, 0, 0x8008);
    Case("repair: 0x8000 stays", 0, 0, 1, 0);
    Case("repair: and is repaired again", 0, 0, 1, 0);
    Is(Rd<u32>(kLitTerrain + 4 * TileOf(0, 0)) == 0x8040 && Rd<u32>(kLitTerrain + 4 * TileOf(1, 0)) == 0x8000 &&
           Rd<u32>(kLitRepairs) == 4,
       "repair: two tiles, twice each");
}

void HandObjects()
{
    static constexpr u32 kPlaces[] = {0xffffffff, 0, 1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0x80000000, 0x7fffffff};
    const auto places = [](s32 groups, u32 first, const char *what) {
        Clean(60, 40, 9 * 228 + 30);
        PutPack({groups, kGroupsAt});
        int x = 0;
        for (const u32 place : kPlaces) {
            Wr<u32>(kLitObjects + 4 * TileOf(x, 1), kObjectsAt);
            Wr<u32>(kLitImages + 4 * TileOf(x, 1), first + place);
            ++x;
        }
        Case(what, 0, 1, x - 1, 1);
        Want(0, 1, {2, 0x10, 0x10, 0x10, 1, 2, 1, 2, 1, 2, 1, 2, 2, 2},
             "object: the images -1, 0, 1, 5, 6, 7, 8, 9, 10, 11, 12, 13 and the two ends of the numbers");
    };
    places(16, 0x14100, "object: 16 groups: counted from the group 0");
    places(17, 0x14210, "object: 17 groups: counted from the group 17, one past them");
    places(-1, 0x14100, "object: the count -1");

    // Not looked at: with something at +0x18 or without an object the terrain decides.
    Clean(60, 40, 9 * 228 + 30);
    for (int x = 0; x < 9; ++x) {
        const u32 at = kObjectsAt + kObjectStep * static_cast<u32>(x < 5 ? kEmptyObjects + x : 0);
        Wr<u32>(kLitObjects + 4 * TileOf(x, 0), x == 5 ? 0 : at);
        Wr<u32>(kLitImages + 4 * TileOf(x, 0), 0x14210 + (x == 6 ? 6 : 7));
    }
    Ground(6, 0, 2);
    Ground(7, 0, 0x10);
    Ground(8, 0, 0x20);
    Case("object: one byte of it says whether its image is looked at", 0, 0, 8, 0);
    Want(0, 0, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 1, 2, 0x10},
         "object: five with the byte, none, two without it, one after the bit 0x20");
}

void HandTypes()
{
    // Every type up to 220, each a building of its own.
    for (const bool yes : {true, false}) {
        Clean(226, 40, 229);
        g_9c = yes ? 0x80 : 0;
        g_listed = yes ? 1 + 0xc7 : 0;
        std::vector<u32> want(221, 2u);
        for (u32 k = 0; k < 221; ++k) {
            Type(static_cast<s32>(1 + k), k);
            Put(static_cast<int>(k), 0, static_cast<s32>(1 + k), k & 1 ? 0x8000 : 8);
            if (yes && ((k >= 0x54 && k <= 0x62) || (k >= 0x64 && k <= 0x72) || k == 0x75)) {
                want[k] = 0x20;
            }
        }
        want[0x7b] = 4;
        want[0xa4] = 0x20;
        want[0x23] = want[0x24] = want[0x76] = want[0x7e] = want[0xd9] = 0x10;
        want[0x86] = 0x40;
        want[0xc7] = yes ? 0x200 : 2;
        Case(yes ? "types: 0 to 220, the callees say yes" : "types: 0 to 220, the callees say no", 0, 0, 220, 0);
        Want(0, 0, want, "types: what each adds");
        Is(g_made.size() == 213 + 31 + 1, "types: 213 asked whether a sanctuary's, 31 their part, one its tiles");
    }

    // The comparisons are of the whole word; the methods get it with its sign.
    static constexpr u32 kHighBytes[] = {0x17b, 0x1a4, 0x124, 0x123,  0x1d9,  0x176,  0x17e, 0x186,
                                         0x1c7, 0x154, 0x164, 0x175, 0x8064, 0xff7b, 0xffc7};
    Clean(226, 40, 229);
    g_9c = 0x80;
    int x = 0;
    std::vector<Made> calls;
    for (const u32 type : kHighBytes) {
        Type(300 + x, type);
        Put(x, 0, 300 + x);
        calls.push_back({kSanctuaryFn, 0xfe5100, {type >= 0x8000 ? type | 0xffff0000u : type}});
        ++x;
    }
    Case("types: with a high byte", 0, 0, x - 1, 0);
    Want(0, 0, std::vector<u32>(std::size(kHighBytes), 2u), "types: none of them is the type of its low byte");
    Is(Called(calls), "types: each asked about once, with the word's sign");

    // On a road only 0xc7 matters.
    Clean(60, 40, 229);
    g_listed = 10;
    static constexpr u32 kOnRoad[] = {0xc7, 0xc7, 5, 0x1c7, 0x7b, 0x64};
    x = 0;
    for (const u32 type : kOnRoad) {
        Type(10 + x, type);
        Put(x, 0, 10 + x, x & 1 ? 0x8040 : 0x48);
        ++x;
    }
    Case("road: with a building on it", 0, 0, x - 1, 0);
    Want(0, 0, {0x204, 6, 4, 4, 4, 4}, "road: the type 0xc7, listed and not, and four others");
    Is(Called({{kListedFn, 0xff80d0, {229, 10}}, {kListedFn, 0xff80d0, {230, 11}}}),
       "road: only these two asked about");

    // The number on the tile has a sign; the last record there is.
    Clean(60, 40, 229);
    g_9c = 1;
    const s32 last = LastBuilding();
    Type(-1, 0x7b);
    Type(-2, 0x64);
    Type(last, 0x72);
    Put(0, 0, -1);
    Put(1, 0, -2);
    Put(2, 0, last);
    Case("numbers: -1, -2 and the last building", 0, 0, 2, 0);
    Want(0, 0, {4, 0x20, 0x20}, "numbers: the records before the first and the last one");
    Is(Called({{kSanctuaryFn, 0xfe5100, {0x64}}, {k9cFn, 0xfe5100, {0xfffffffe}}, {kSanctuaryFn, 0xfe5100, {0x72}},
               {k9cFn, 0xfe5100, {static_cast<u32>(last)}}}),
       "numbers: handed on with the sign");
}

// What a callee changes: read again after the call, or not.
void HandChanges()
{
    const auto change = [](u32 type, u32 becomes, u32 bits, std::size_t calls, const char *what) {
        Clean(60, 40, 229);
        g_9c = 1;
        g_listed = 20;
        Type(20, type);
        Put(0, 0, 20);
        g_also = [becomes] { Type(20, becomes); };
        Case(what, 0, 0, 0, 0);
        Is(BitsOf(0, 0) == bits && g_made.size() == calls, "changed: the bits and the number of calls");
    };
    change(5, 0xc7, 0x200, 2, "changed: a type that becomes 0xc7 is asked about its tiles");
    change(0xc7, 5, 2, 1, "changed: 0xc7 that becomes another type is not");
    change(0x64, 5, 0x20, 2, "changed: 0x64 stays a pyramid's part for this tile");
    change(5, 0x64, 2, 1, "changed: a type that becomes 0x64 is none yet");

    // The bits are added to what is there after the call.
    Clean(60, 40, 229);
    g_9c = 1;
    g_listed = 21;
    Type(20, 0x64);
    Type(21, 0xc7);
    Put(0, 0, 20);
    Put(1, 0, 21, 0x48);
    g_also = [] {
        const u32 tile = g_made.back().who == kListedFn ? 230 : 229;
        Wr<u16>(kLitMasks + 2 * tile, 0x1000);
    };
    Case("changed: a callee writes the tile's bits", 0, 0, 1, 0);
    Want(0, 0, {0x1020, 0x1200}, "changed: added to the new ones; a road's 4 came before");

    // The tiles after the present one are read later, the map's size and place only once.
    Clean(60, 40, 229);
    PutPack({8, kGroupsAt});
    Type(20, 5);
    Put(0, 0, 20);
    Put(2, 0, 0);
    Ground(1, 1, 2);
    g_also = [] {
        Wr<u32>(kLitTerrain + 4 * 230, 0x80000);
        PutPack({9, kGroupsAt});
        Map(1, 1, 7);
    };
    Case("changed: a callee writes the next tile, the groups' count and the map's size", 0, 0, 2, 1);
    Map(60, 40, 229);
    Want(0, 0, {2, 2, 0}, "changed: the next tile's new terrain");
    Want(0, 1, {0x10, 2, 0x10, 0}, "changed: the second row is where it was");
    Is(Rd<u32>(kLitImages + 4 * 231) == 0x14190, "changed: the repair two tiles later has the new count");
}

void HandRectangles()
{
    constexpr int kMost = 0x7fffffff, kLeast = -0x7fffffff - 1;
    struct Rectangle {
        int x1, y1, x2, y2;
        u32 answer;
        int tiles;
        const char *what;
    };
    static constexpr Rectangle kRectangles[] = {
        {0, 0, 9, 7, 0, 80, "rectangle: the whole map"},
        {-5, -3, 14, 11, 0, 80, "rectangle: past all four sides"},
        {kLeast, kLeast, kMost, kMost, 0, 80, "rectangle: the largest there is"},
        {3, 2, 3, 2, 0, 1, "rectangle: one tile"},
        {8, 6, 9, 7, 0, 4, "rectangle: the last four tiles"},
        {9, 7, 10, 8, 0, 1, "rectangle: one past the last tile"},
        {5, 2, 4, 3, 0, 0, "rectangle: rows without a tile"},
        {10, 0, 20, 7, 0, 0, "rectangle: right of the map"},
        {-7, 1, -2, 2, 0, 0, "rectangle: left of the map"},
        {0, 7, 5, 3, 7, 0, "rectangle: no row answers its first"},
        {2, 10, 3, 12, 10, 0, "rectangle: below the map"},
        {0, 8, 0, 8, 8, 0, "rectangle: the row after the last"},
        {0, -4, 5, -9, 0, 0, "rectangle: above the map, its first row kept in it"}};
    Clean(10, 8, 5 * 228 + 7);
    for (u32 tile = 0; tile < kLitTiles; ++tile) {
        Wr<u32>(kLitTerrain + 4 * tile, 0x80000);
    }
    for (const Rectangle &r : kRectangles) {
        Zero(kLitMasks, 2 * kLitTiles);
        Case(r.what, r.x1, r.y1, r.x2, r.y2, r.answer);
        int n = 0;
        for (u32 tile = 0; tile < kLitTiles; ++tile) {
            n += Rd<u16>(kLitMasks + 2 * tile) == 2;
        }
        Is(n == r.tiles, "rectangle: as many tiles as it has inside the map");
    }
}

// Pointers are followed and the grids indexed at the address itself, also where the building table was before it moved.
void HandOldPlace()
{
    Clean(60, 40, 229);
    const u32 object = kLitBuildings + 0x3000, groups = kLitBuildings + 0x4000;
    MakeObjects(object);
    MakeGroups(groups);
    if (g_there) { // what is at the same place in the moved table
        Wr<u8>(object - kLitBuildings + kPlace + 0x18, 0x7f);
    }
    PutPack({17, groups});
    Wr<u32>(kLitObjects + 4 * TileOf(0, 0), object);
    Wr<u32>(kLitImages + 4 * TileOf(0, 0), 0x14218);
    Case("old place: an object and the groups there", 0, 0, 0, 0);
    Want(0, 0, {1}, "old place: the object's image 8");

    // A tile so far before the grids that its terrain and its image lie there.
    Clean(60, 40, 0u - 0xe76b4);
    const u32 tile = TileOf(0, 0), terrain = kLitTerrain + 4 * tile, image = kLitImages + 4 * tile;
    Is(terrain == 0x930658 && image == 0x9af4f8, "old place: where the tile's terrain and image are");
    Put(0, 0, 0, 0x48);
    Bits(0, 0, 0);
    Wr<u8>(kLitRandom + tile, 3);
    Wr<u8>(kLitEdges + tile, 0);
    Wr<u8>(kLitFlags + tile, 0xab);
    if (g_there) {
        Wr<u32>(terrain - kLitBuildings + kPlace, 0x80000);
    }
    const u32 want = 0;
    Update(0, 0, 0, 0, 1, "old place: a tile far before the first", &want,
           {{terrain, 4}, {image, 4}, {kLitMasks + 2 * tile, 2}, {kLitEdges + tile, 1}, {kLitFlags + tile, 1}});
    Is(Rd<u32>(terrain) == 0x40 && Rd<u32>(image) == 0x14193 && BitsOf(0, 0) == 4 && Rd<u8>(kLitFlags + tile) == 0xa0,
       "old place: repaired there");
}

void HandRebuild()
{
    Clean(226, 160, 229);
    std::memset(Mem(kLitMasks - 4), 0x5b, 2 * kLitTiles + 8);
    g_answer = 0xdeadbe01;
    u32 want = 0xdeadbe01;
    Rebuild("rebuild: every tile's bits cleared, then the whole map", &want);
    Is(Called({{kUpdateFn, 0, {0, 0, 225, 159}}, {kUpdateFn, 1, {1, 0}}}), "rebuild: (0, 0, 225, 159, 1), all bits 0");
    Is(Rd<u32>(kLitMasks - 4) == 0x5b5b5b5b && Rd<u32>(kLitMasks + 2 * kLitTiles) == 0x5b5b5b5b,
       "rebuild: nothing before and after the grid");
    Map(0, 0, 229);
    want = 0xdeadbe01;
    Rebuild("rebuild: a map of no size", &want);
    Is(g_made.size() == 2 && g_made[0] == Made{kUpdateFn, 0, {0, 0, 0xffffffff, 0xffffffff}}, "rebuild: up to -1");
}

s32 ABuilding()
{
    const s32 last = LastBuilding();
    const s32 few = Rnd(1, kFew - 1);
    return Pick({1, few, few, few, few, -1, last, last - Rnd(1, 4)});
}
void RandomBuildings()
{
    for (s32 n = -1; n < kFew; ++n) {
        Type(n, kTypes[g_rng() % kTypeCount]);
    }
    for (s32 n = LastBuilding() - 4; n <= LastBuilding(); ++n) {
        Type(n, kTypes[g_rng() % kTypeCount]);
    }
}
void RandomGroups(u32 at)
{
    for (u32 k = 0; k < kGroupsMade; ++k) {
        Wr<u32>(at + 8 * k, static_cast<u32>(g_rng()));
        Wr<u32>(at + 8 * k + 4, OneIn(8) ? static_cast<u32>(g_rng()) : static_cast<u32>(Rnd(0, 0x7ff)));
    }
    PutPack({Pick({-1, 0, 1, 8, 9, 10, 16, 17, 18, static_cast<int>(kGroupsMade)}), at});
}
void RandomTile(u32 tile, u32 objects, u32 firstImage)
{
    u32 terrain = kGrounds[Rnd(0, kGroundCount - 1)];
    if (OneIn(2)) {
        terrain |= static_cast<u32>(g_rng()) & 0xc2002990u; // bits that do not matter
    }
    if (OneIn(6)) {
        terrain |= 1u << Rnd(0, 31);
    }
    Wr<u32>(kLitTerrain + 4 * tile, OneIn(40) ? static_cast<u32>(g_rng()) : terrain);
    Wr<s16>(kLitOn + 2 * tile, static_cast<s16>(OneIn(5) ? 0 : ABuilding()));
    const int object = OneIn(2) ? Rnd(0, kEmptyObjects - 1) : Rnd(kEmptyObjects, kObjectsMade - 1);
    Wr<u32>(kLitObjects + 4 * tile, OneIn(3) ? 0 : objects + static_cast<u32>(object) * kObjectStep);
    Wr<u32>(kLitImages + 4 * tile, firstImage + static_cast<u32>(Rnd(-2, 14)));
    const u32 r = static_cast<u32>(g_rng());
    Wr<u8>(kLitGrowth + tile, r & 1 ? 0xff : static_cast<u8>(r >> 1));
    Wr<u8>(kLitRandom + tile, static_cast<u8>(r >> 8));
    Wr<u8>(kLitEdges + tile, static_cast<u8>(r >> 16));
    Wr<u8>(kLitFlags + tile, static_cast<u8>(r >> 24));
    Wr<u16>(kLitMasks + 2 * tile, OneIn(3) ? static_cast<u16>(0) : static_cast<u16>(g_rng()));
}
// Random tiles in a rectangle and around it.
void RandomTiles(int x1, int y1, int x2, int y2, u32 objects)
{
    const int left = std::max(x1, 0), top = std::max(y1, 0);
    const int right = std::min(x2, Rd<s32>(kLitWidth) - 1), bottom = std::min(y2, Rd<s32>(kLitHeight) - 1);
    const u32 firstImage = FirstImage(17);
    for (int y = top - 1; y <= bottom + 1; ++y) {
        for (int x = left - 1; x <= right + 1; ++x) {
            const u32 tile = TileOf(x, y);
            if (tile < kLitTiles) {
                RandomTile(tile, objects, firstImage);
            }
        }
    }
    g_area = {TileOf(left, top), static_cast<u32>(std::max(right - left + 1, 1)),
              static_cast<u32>(std::max(bottom - top + 1, 1))};
}

// Nothing reads the last argument: from the same memory the same memory, whatever it is.
void LastArgument()
{
    Clean(60, 40, 229);
    g_salt = 77;
    RandomBuildings();
    RandomTiles(0, 0, 19, 19, kObjectsAt);
    const std::vector<u8> before(g_memory, g_memory + kSize);
    std::vector<u8> after;
    for (const int last : {1, 0, -1, 2, 0x7fffffff, -0x7fffffff - 1}) {
        std::memcpy(g_memory, before.data(), kSize);
        const u32 want = 0;
        Update(0, 0, 19, 19, last, "last argument: any", &want);
        if (after.empty()) {
            after.assign(g_memory, g_memory + kSize);
        }
        Is(std::memcmp(g_memory, after.data(), kSize) == 0, "last argument: the same memory as with 1");
    }
}

void Hand()
{
    HandTerrain();
    HandRepair();
    HandObjects();
    HandTypes();
    HandChanges();
    HandRectangles();
    HandOldPlace();
    HandRebuild();
    LastArgument();
}

void Random()
{
    Clean(1, 1, 0);
    // Whole pages: the objects and the groups, the small objects' grid, the buildings at both places, the grids, the
    // map's size, the models' notes, the bits, the count of the repairs.
    g_parts = {{0x650000, 0x652000},
               {0x666000, 0x69a000},
               {kPlace - 0x1000, kPlace + 0x4000},
               {kPlace + 0x199000, kPlace + 0x19b000},
               {0x92e000, 0x932000},
               {0xa3f000, 0xa40000},
               {0xc1c000, 0xc2a000},
               {0xcce000, 0xd0e000},
               {0xd26000, 0xd80000},
               {0xda2000, 0xda3000},
               {0xfe4000, 0xfe6000},
               {0x105f000, 0x107a000},
               {0x10df000, 0x10e0000}};
    for (int round = 0; round < 2000; ++round) {
        MoveTable(round / 250 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_change = OneIn(3);
        const bool whole = round % 100 == 99;
        const int width = whole ? Rnd(100, 226) : Rnd(1, 60), height = whole ? Rnd(100, 226) : Rnd(1, 60);
        const int above = Rnd(0, 228 - height), before = Rnd(0, 228 - width);
        Map(width, height, static_cast<u32>(above) * kLitRow + static_cast<u32>(before));
        RandomBuildings();
        // Sometimes where the table was: a pointer there does not follow the table.
        const bool old = g_there && OneIn(4);
        const u32 objects = old ? kLitBuildings + 0x8000 : kObjectsAt;
        MakeObjects(objects);
        RandomGroups(old ? kLitBuildings + 0x9000 : kGroupsAt);
        int x1 = Rnd(-3, width + 1), y1 = Rnd(-3, height + 1);
        int x2 = x1 + Rnd(-2, 13), y2 = y1 + Rnd(-2, 13);
        if (whole) {
            x1 = Rnd(-2, 0);
            y1 = Rnd(-2, 0);
            x2 = width - Rnd(0, 2);
            y2 = height - Rnd(0, 2);
        }
        RandomTiles(x1, y1, x2, y2, objects);
        Wr<u32>(kLitRepairs, static_cast<u32>(g_rng()));
        Update(x1, y1, x2, y2, static_cast<int>(g_rng()));
        if (round % 40 == 0) {
            Rebuild();
        }
    }
    MoveTable(false);
}

} // namespace

int main()
{
    BeginLarger(2);
    WriteJump(kUpdateFn, reinterpret_cast<const void *>(&FakeUpdate));
    WriteJump(kListedFn, reinterpret_cast<const void *>(&FakeListed));
    WriteJump(kSanctuaryFn, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(k9cFn, reinterpret_cast<const void *>(&Fake9c));
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    const std::vector<ri::Region> writes = {{0x105fe40, 0x19620}, {0xcce128, 0x32c40},      {0xd4cfc8, 0x32c40},
                                            {0xd404b8, 0xcb10},   {0xd00d68, 0xcb10},       {0x10df2dc, 4},
                                            {0xfe463c, 4, 16, 170}};
    g_functions = {
        {&zr::kRouteMaskUpdate, "route_mask", 0x5876f0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x10, 0x85}, C, 5, 109,
         writes, {{kOurs, kListedFn}, {kTwice, kSanctuaryFn}, {kTwice, k9cFn}}},
        {&zr::kRouteMaskRebuild, "route_mask_all", 0x587b30, {0x57, 0xb9, 0x88, 0x65, 0x00, 0x00, 0x33, 0xc0}, C, 0, 0,
         writes, {{kOurs, kUpdateFn}}}};
    CheckRegistrations();
    Hand();
    MoveTable(true);
    Hand();
    MoveTable(false);
    Random();
    return Finish();
}
