// Offline test of games/zeus/reimpl/building/market_supply (0x40ead0, 0x40ace0), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record their arguments (the last ones also what the counts and the choices hold when they
// are called), answer with bits above al set where only al is looked at, with numbers below 0, 0 and above it where the
// whole eax is, and write what the real ones may write; the search for the distances fills the whole grid by a hash.
// Hand-written cases with literals: both sides of every limit, every slot's good, the first and the last record of the
// tables, and the oddities of the original (the stocks of the agora's first part, or of the building 0, added up for
// the type 0x39 but the shop's own for the other types; a stock added before the good's kind is looked at; a building
// of the type 0x85 taken whatever its state). Random states against a second model, which first makes the list of the
// candidates and then chooses: eax, all of the memory, the calls, only declared bytes written, every branch mark
// reached. Half of the random states have the building table and the four tables after it at another place, with room
// for more records and so with longer rows, their old places filled with rubbish.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "core/hook/limit_table.h"
#include "games/zeus/reimpl/building/market_supply.h"
#include "games/zeus/reimpl/building/test_state_harness.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

enum { kSupply, kAgora };

// The building table, then the four tables: each row's choice, the two matrices (the tile of the road beside each
// candidate, its building), each row's count.
constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118;
constexpr u32 kLitChosen = 0xa3fd58, kLitTiles = 0xa3fdc4, kLitCandidates = 0xaa9544, kLitCounts = 0xb12cc4;
constexpr u32 kLitEnd = 0xb12d30, kLitRow = 0x3e80, kRows = 27;
constexpr s32 kLitCount = 4000;
// Where they go in the moved cases, each at its own distance, with room for 4,096 buildings.
constexpr u32 kNewBuildings = 0x6f0000, kNewChosen = 0x810000, kNewTiles = 0x811000, kNewCandidates = 0x880000;
constexpr u32 kNewCounts = 0x8f0000, kNewRow = 0x4000;
constexpr s32 kNewCount = 4096;

constexpr u32 kLitStorages = 0x9214f8, kLitStorageSize = 0x10c; // 200 of them, right before the building table
constexpr u32 kLitLastStorage = 0x91ebf0, kLitHighest = 0x91ebf8;
constexpr u32 kLitFree = 0x902c0c, kLitForbidden = 0xfe94e0, kLitStart = 0xda2f80;
constexpr u32 kLitDy = 0xf13958, kLitDx = 0xf1395c;
constexpr u32 kLitDistance = 0x1079460, kLitGrid = 228 * 228;
constexpr u32 kLitKinds = 0x1607ec4, kLitKindSize = 0x60;

constexpr u32 kAgoraFn = 0x40ace0, kAmountFn = 0x48afa0, kScienceFn = 0x4200f0, kStocksFn = 0x40f630;
constexpr u32 kFloodFn = 0x58b3c0, kMainFn = 0x49b920, kIsAgoraFn = 0x40bcf0;
constexpr u32 kFoodsFn = 0x40d840, kFoodsSourceFn = 0x40dd00, kGoodsFn = 0x40dae0, kGoodsSourceFn = 0x40e090;
constexpr u32 kArmsFn = 0x40dc50, kArmsSourceFn = 0x40e210;

constexpr u32 kList = 0x650100, kFlooded = 0x650200; // the caller's
constexpr s32 kFew = 48; // the first records, in use in the random cases; with them the last five

// The goods' kinds lie past the end of the harness's copy: the block goes on up to there, and Supply() looks that
// nothing was written there.
constexpr u32 kFarLow = 0x1607000, kFarHigh = 0x1609000;

u8 *Kind(s32 good)
{
    return g_memory + (kLitKinds + static_cast<u32>(good) * kLitKindSize - kLow);
}
s32 KindOf(s32 good)
{
    s32 v;
    std::memcpy(&v, Kind(good), 4);
    return v;
}
void SetKind(s32 good, s32 v)
{
    std::memcpy(Kind(good), &v, 4);
}
void BeginWithFar(std::size_t functions)
{
    g_memory = static_cast<u8 *>(
        VirtualAlloc(nullptr, kFarHigh - kLow, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        std::exit(1);
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    g_marks.assign(functions, {});
}

// --- where things are now

bool g_there = false;
s32 Records()
{
    return g_there ? kNewCount : kLitCount;
}
u32 Row()
{
    return g_there ? kNewRow : kLitRow;
}
u32 Bld(s32 n, u32 field)
{
    return (g_there ? kNewBuildings : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
}
u32 Chosen(u32 row)
{
    return (g_there ? kNewChosen : kLitChosen) + 4 * row;
}
u32 Counts(u32 row)
{
    return (g_there ? kNewCounts : kLitCounts) + 4 * row;
}
u32 TileCell(u32 row, u32 i)
{
    return (g_there ? kNewTiles : kLitTiles) + row * Row() + 4 * i;
}
u32 CandidateCell(u32 row, u32 i)
{
    return (g_there ? kNewCandidates : kLitCandidates) + row * Row() + 4 * i;
}
u32 Storage(s32 n) // it does not move
{
    return kLitStorages + static_cast<u32>(n) * kLitStorageSize;
}
s32 Field(s32 b, u32 field)
{
    return Rd<s16>(Bld(b, field));
}
void SetField(s32 b, u32 field, s32 v)
{
    Wr<s16>(Bld(b, field), static_cast<s16>(v));
}

void Rubbish(u32 from, u32 to)
{
    u8 *p = Mem(from);
    for (u32 i = 0; i + 4 <= to - from; i += 4) {
        const u32 v = static_cast<u32>(g_rng());
        std::memcpy(p + i, &v, 4);
    }
}

// The larger layout: a range for each table and for each row of the two matrices.
const std::vector<core::site::MovedRange> &Ranges()
{
    static const std::vector<core::site::MovedRange> ranges = [] {
        std::vector<core::site::MovedRange> v = {{kLitBuildings, kLitChosen, kNewBuildings - kLitBuildings},
                                                 {kLitChosen, kLitTiles, kNewChosen - kLitChosen}};
        for (const auto &[from, to] : {std::pair<u32, u32>{kLitTiles, kNewTiles}, {kLitCandidates, kNewCandidates}}) {
            for (u32 r = 0; r < kRows; ++r) {
                const u32 row = from + r * kLitRow;
                v.push_back({row, row + kLitRow, to + r * kNewRow - row});
            }
        }
        v.push_back({kLitCounts, kLitEnd, kNewCounts - kLitCounts});
        return v;
    }();
    return ranges;
}
const core::site::EnlargedTable kMore{kLitBuildings, static_cast<DWORD>(kNewCount)};

void MoveTables(bool there)
{
    if (there == g_there) {
        return;
    }
    const u32 size = static_cast<u32>(kLitCount) * kLitSize;
    if (there) {
        std::memcpy(Mem(kNewBuildings), Mem(kLitBuildings), size);
        std::memset(Mem(kNewBuildings + size), 0, static_cast<u32>(kNewCount - kLitCount) * kLitSize);
        Rubbish(kLitBuildings, kLitEnd);
    }
    else {
        std::memcpy(Mem(kLitBuildings), Mem(kNewBuildings), size);
        Rubbish(kNewBuildings, kNewCounts + 4 * kRows);
    }
    g_there = there;
    core::site::g_moved = there ? Ranges().data() : nullptr;
    core::site::g_movedCount = there ? static_cast<int>(Ranges().size()) : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitEnd : 0;
    core::site::g_enlarged = there ? &kMore : nullptr;
    core::site::g_enlargedCount = there ? 1 : 0;
}
// The caller's two buffers, and in the larger layout what the registration declares as it lies there.
std::vector<ri::Region> Buffers()
{
    std::vector<ri::Region> v = {{kList, 20}, {kFlooded, 1}};
    if (g_there) {
        v.insert(v.end(), {{kNewBuildings + 0xa8, 1, kLitSize, static_cast<DWORD>(kNewCount)},
                           {kNewBuildings + 0xae, 1, kLitSize, static_cast<DWORD>(kNewCount)},
                           {kNewChosen, 4 * kRows},
                           {kNewTiles, kRows * kNewRow},
                           {kNewCandidates, kRows * kNewRow},
                           {kNewCounts, 4 * kRows}});
    }
    return v;
}

// Whole pages, compared at every call (the whole of the copy at every tenth): the caller's two buffers, the two
// distances, what the search for the distances writes, the buildings in use, the four tables.
void SetParts()
{
    g_parts = {{0x650000, 0x651000},   {0xf13000, 0xf14000},   {0x102d000, 0x102e000},
               {0x1079000, 0x10ad000}, {0x10df000, 0x10e0000}};
    if (g_there) {
        g_parts.insert(g_parts.end(), {{0x6f0000, 0x6f5000}, {0x801000, 0x8f1000}});
    }
    else {
        g_parts.insert(g_parts.end(), {{0x92e000, 0x933000}, {0xa3f000, 0xb13000}});
    }
}

// --- the callees

bool g_plain = true;     // the hand-written cases: the answers below; otherwise by a hash of the arguments
int g_agora = 0;         // the agora's first part
int g_part = -1, g_first = 0; // the first part of g_part; any other building is its own
int g_amount = 1, g_stocks = 1;
u32 g_science = 0;       // al
bool g_changing = false; // al differs from one time it is asked to the next
u32 g_asked = 0;
s32 g_elsewhere = 0;                       // the distance of every tile but these
std::vector<std::pair<u32, s32>> g_ways;   // tile, distance
int g_row = -1;          // the last callee answers with this row's choice, as the real ones do (-1: by a hash)

// What a callee changes, for the values the original reads again after it: every call of who puts value there.
struct Change {
    u32 who = 0, address = 0;
    s32 value = 0;
    bool word = false;
} g_then;
void Then(u32 who)
{
    if (g_then.who == who) {
        if (g_then.word) {
            Wr<s16>(g_then.address, static_cast<s16>(g_then.value));
        }
        else {
            Wr<s32>(g_then.address, g_then.value);
        }
    }
}

int ABuilding(u32 h) // one of those in use
{
    return static_cast<int>(h % 5 == 0 ? static_cast<u32>(Records()) - 1 - (h >> 8) % 5 : (h >> 8) % kFew);
}
int AnAmount(u32 h) // every bit of it counts
{
    static constexpr int kAnswers[8] = {0, -1, -0x7fffff00, 0x100, 1, 0x7fffffff, 5, 77};
    return kAnswers[(h >> 5) % 8];
}

int __cdecl FakeAgoraMain(int b)
{
    Record(kAgoraFn, 0, static_cast<u32>(b));
    const u32 h = Hash(static_cast<u32>(b), 41);
    return g_plain ? g_agora : ((h >> 4) % 4 == 0 ? 0 : ABuilding(h));
}
int __cdecl FakeMain(int b)
{
    Record(kMainFn, 0, static_cast<u32>(b));
    const u32 h = Hash(static_cast<u32>(b), 42);
    if (g_plain) {
        return b == g_part ? g_first : b;
    }
    return (h >> 4) % 3 == 0 ? b : ABuilding(h);
}
int __cdecl FakeIsAgora(int type)
{
    Record(kIsAgoraFn, 0, static_cast<u32>(type));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(type), 43) | 0x100u, type == 0x3f || type == 0x40 ? 1 : 0));
}
int __cdecl FakeAmount(int b, int good)
{
    Record(kAmountFn, 0, static_cast<u32>(b), static_cast<u32>(good));
    Then(kAmountFn);
    return g_plain ? g_amount : AnAmount(Hash(static_cast<u32>(b), 44u + static_cast<u32>(good)));
}
int __cdecl FakeScience(int flag)
{
    Record(kScienceFn, 0, static_cast<u32>(flag));
    Then(kScienceFn);
    const u32 h = Hash(g_asked++, 90);
    return static_cast<int>(AlIn(h | 0x100u, g_changing ? (h >> 9 & 1) << 7 : g_science));
}
int __cdecl FakeStocks(int b)
{
    Record(kStocksFn, 0, static_cast<u32>(b));
    Then(kStocksFn);
    const u32 h = Hash(static_cast<u32>(b), 91);
    Wr<u8>(Bld(b, 0xa8), static_cast<u8>(h >> 3));
    return g_plain ? g_stocks : AnAmount(h);
}

s32 ADistance(u32 h)
{
    switch (h & 7) {
    case 0: return 0;
    case 1: return -static_cast<s32>(h >> 8) - 1;
    case 2: return 9998;
    case 3: return 9999;
    case 4: return 10000 + static_cast<s32>(h >> 8);
    default: return 1 + static_cast<s32>((h >> 8) % 40); // few enough that some are equal
    }
}
void FillDistances(u32 salt) // the grid and the 228 dwords either side of it
{
    u8 *p = Mem(kLitDistance - 4 * 228);
    for (u32 i = 0; i < kLitGrid + 2 * 228; ++i) {
        const s32 v = g_plain ? g_elsewhere : ADistance(Hash(i, salt));
        std::memcpy(p + 4 * i, &v, 4);
    }
    for (const auto &[tile, steps] : g_ways) {
        Wr<s32>(kLitDistance + 4 * tile, steps);
    }
}
int __cdecl FakeFlood(int x, int y)
{
    Record(kFloodFn, 0, static_cast<u32>(x), static_cast<u32>(y));
    const u32 h = Hash(static_cast<u32>(x), static_cast<u32>(y) + 1000u);
    FillDistances(h);
    for (u32 i = 0; i < 8; ++i) { // some of its queue
        Wr<u32>(0x10ac0a0 + 4 * i, h + i);
    }
    Wr<u32>(0x102d1c4, h ^ 1);
    for (u32 i = 0; i < 3; ++i) {
        Wr<u32>(0x102d1f4 + 4 * i, h ^ (2 + i));
    }
    Wr<u32>(0x10df2c0, h ^ 5);
    return static_cast<int>(h);
}

u32 Contents() // of the counts and the choices
{
    u32 all = 0;
    for (u32 r = 0; r < kRows; ++r) {
        all = all * 31u + Rd<u32>(Counts(r));
        all = all * 31u + Rd<u32>(Chosen(r));
    }
    return all;
}
u32 GamePlace(const int *p) // a pointer into the copy
{
    return Where(p) - core::site::g_imageShift;
}
int Missing(u32 who, int main, const int *counts, int *list)
{
    Record(who, 0, static_cast<u32>(main), GamePlace(counts), Where(list), Contents());
    for (u32 i = 0; i < 5; ++i) {
        Wr<u32>(Where(list) + 4 * i, Hash(who, 300u + i));
    }
    return static_cast<int>(Hash(who, 310)); // nobody looks at it
}
int Source(u32 who, int main, const int *counts, const int *chosen)
{
    Record(who, 0, static_cast<u32>(main), GamePlace(counts), GamePlace(chosen), Contents());
    Wr<u8>(Bld(main, 0xae), static_cast<u8>(Hash(who, 320)));
    return g_row >= 0 ? Rd<s32>(Chosen(static_cast<u32>(g_row))) : static_cast<int>(Hash(who, 321));
}
int __cdecl FakeFoods(int main, const int *counts, int *list)
{
    return Missing(kFoodsFn, main, counts, list);
}
int __cdecl FakeGoods(int main, const int *counts, int *list)
{
    return Missing(kGoodsFn, main, counts, list);
}
int __cdecl FakeArms(int main, const int *counts, int *list)
{
    return Missing(kArmsFn, main, counts, list);
}
int __cdecl FakeFoodsSource(int main, const int *counts, const int *chosen)
{
    return Source(kFoodsSourceFn, main, counts, chosen);
}
int __cdecl FakeGoodsSource(int main, const int *counts, const int *chosen)
{
    return Source(kGoodsSourceFn, main, counts, chosen);
}
int __cdecl FakeArmsSource(int main, const int *counts, const int *chosen)
{
    return Source(kArmsSourceFn, main, counts, chosen);
}

// --- the models

struct Candidate {
    u32 row;
    s32 building;
};
// As the three jump tables have it (0x40f518 and 0x40f588, 0x40f5e0).
constexpr u32 kSlotOfFood[9] = {0, 5, 6, 4, 3, 2, 1, 0, 7}; // the goods 1 .. 8
constexpr s32 kGoodOfSlot[20] = {7, 6, 5, 4, 3, 1, 2, 8, 0x15, 0x14, 0xe, 0x12, -1, -1, -1, 0xf, -1, -1, -1, 0x16};
constexpr s32 kEnough = 20000;

bool Near(s32 shop, s32 b)
{
    const s32 dx = std::abs(Field(shop, 6) - Field(b, 6)), dy = std::abs(Field(shop, 8) - Field(b, 8));
    Wr<s32>(kLitDx, dx);
    Wr<s32>(kLitDy, dy);
    return std::max(dx, dy) < 40;
}
bool Working(s32 b) // a road beside it, and a way in
{
    return Rd<u8>(Bld(b, 0x44)) != 0 && Field(b, 0x20) > 0;
}
bool Forbidden(s32 good)
{
    return Rd<u32>(kLitForbidden + 4 * static_cast<u32>(good)) != 0;
}
u32 RoadTile(s32 b)
{
    return static_cast<u32>(Rd<s32>(kLitStart) + Field(b, 0x26) + 228 * Field(b, 0x28));
}
s32 Stock(s32 b, u32 slot)
{
    return Field(b, 0x56 + 2 * slot);
}

std::vector<Candidate> InStorages(s32 shop, u32 mode, u32 slot, s32 main)
{
    std::vector<Candidate> v;
    for (s32 n = 1; n <= Rd<s32>(kLitLastStorage); ++n) {
        const u32 record = Storage(n);
        const s32 b = Rd<s16>(record + 4);
        if (Rd<u8>(record + 8) == 0 || b == 0 || Rd<u8>(Bld(b, 0)) != 1) {
            continue;
        }
        const s32 type = Field(b, 0x10);
        s32 sum = 0;
        if (type == 0x39) {
            if (mode != 0 || Rd<u32>(kLitFree) != 0 || !Working(b) || Rd<u8>(Bld(b, 0x14)) != Rd<u8>(Bld(shop, 0x14)) ||
                !Near(shop, b)) {
                continue;
            }
            for (s32 good = 1; good <= 8; ++good) {
                if (!Forbidden(good) && Stock(b, static_cast<u32>(good)) != 0 && sum < kEnough) {
                    v.push_back({0, b});
                    sum += Stock(main, kSlotOfFood[good]);
                }
            }
            continue;
        }
        if ((type != 0x3a && type != 0x3d && type != 0x3e) || mode > 1 || !Working(b) || !Near(shop, b)) {
            continue;
        }
        const auto gives = [&](s32 good) {
            const u32 order = record + static_cast<u32>(good);
            return !Forbidden(good) && FakeAmount(b, good) > 0 && Rd<u8>(order + 0x0a) != 9 &&
                   (type == 0x3a || Rd<u8>(order + 0xc4) != 7);
        };
        if (mode == 1) {
            if (gives(slot < 20 ? kGoodOfSlot[slot] : -1) && Stock(shop, slot) < kEnough) {
                v.push_back({slot, b});
            }
            continue;
        }
        for (s32 good = 1; good <= 8; ++good) {
            if (gives(good) && sum < kEnough) {
                sum += Stock(shop, kSlotOfFood[good]);
                if (KindOf(good) == 5) {
                    v.push_back({0, b});
                }
            }
        }
    }
    return v;
}

std::vector<Candidate> AtMakers(s32 shop)
{
    std::vector<Candidate> v;
    const auto shopType = [=] { return Field(shop, 0x10); }; // read again for every building, and once more for 0xc7
    const u32 settings = Storage(Rd<u8>(Bld(shop, 0xd1)));
    for (s32 n = 0; n <= Rd<s32>(kLitHighest); ++n) {
        const bool other = shopType() == 0x49 && (FakeScience(0) & 0xff) != 0;
        if (Field(n, 0x10) != (other ? 0xd4 : 0x85) || !Working(n)) {
            continue;
        }
        if (other) {
            if (Near(shop, n) && !Forbidden(0x16) && Field(n, 0xdc) > 0 && Field(n, 0x74) > 0 &&
                Rd<u8>(settings + 0x20) != 1 && Stock(shop, 19) < kEnough) {
                v.push_back({19, n});
            }
        }
        else if ((shopType() == 0xc7 || Near(shop, n)) && !Forbidden(0xf) && FakeStocks(n) > 0 &&
                 Rd<u8>(settings + 0x19) != 1 && Stock(shop, 15) < kEnough) {
            v.push_back({15, n});
        }
    }
    return v;
}

const int *Pointer(u32 address)
{
    return static_cast<const int *>(static_cast<const void *>(Mem(address)));
}

int ModelSupply(s32 shop, u32 mode, u32 slot)
{
    std::memset(Mem(Chosen(0)), 0, 4 * kRows);
    std::memset(Mem(TileCell(0, 0)), 0, kRows * Row());
    std::memset(Mem(CandidateCell(0, 0)), 0, kRows * Row());
    std::memset(Mem(Counts(0)), 0, 4 * kRows);
    const s32 main = FakeAgoraMain(shop);
    const std::vector<Candidate> all = mode == 2 ? AtMakers(shop) : InStorages(shop, mode, slot, main);
    for (const Candidate &c : all) {
        const u32 n = Rd<u32>(Counts(c.row));
        Wr<u32>(TileCell(c.row, n), RoadTile(c.building));
        Wr<s32>(CandidateCell(c.row, n), c.building);
        Wr<u32>(Counts(c.row), n + 1);
    }
    if (!all.empty() && Rd<u8>(kFlooded) == 0) {
        FakeFlood(Field(shop, 0x26), Field(shop, 0x28));
        Wr<u8>(kFlooded, 1);
    }
    for (u32 row = 0; row < kRows; ++row) {
        s32 nearest = -1, least = 9999;
        for (const Candidate &c : all) {
            const s32 steps = c.row == row ? Rd<s32>(kLitDistance + 4 * RoadTile(c.building)) : 0;
            if (steps > 0 && steps < least) {
                least = steps;
                nearest = c.building;
            }
        }
        if (nearest < 0) {
            Wr<u32>(Counts(row), 0);
            continue;
        }
        s32 b = Field(nearest, 0x10) == 0x85 ? nearest : FakeMain(nearest);
        if (Field(b, 0x10) == 0x3c) {
            b = Field(b, 0x3a);
        }
        Wr<s32>(Chosen(row), b);
    }
    const int *const counts = Pointer(Counts(0)), *const chosen = Pointer(Chosen(0));
    int *const list = static_cast<int *>(Self(kList));
    switch (mode) {
    case 0:
        FakeFoods(main, counts, list);
        return FakeFoodsSource(main, counts, chosen);
    case 1:
        FakeGoods(main, counts, list);
        return FakeGoodsSource(main, counts, chosen);
    case 2:
        FakeArms(main, counts, list);
        return FakeArmsSource(main, counts, chosen);
    default:
        return 0;
    }
}

int ModelAgora(s32 b)
{
    const s32 main = FakeMain(b);
    return (FakeIsAgora(Field(main, 0x10)) & 0xff) != 0 ? main : 0;
}

// --- one call each

bool Supply(int shop, int mode, int slot, const char *what = nullptr, const u32 *want = nullptr)
{
    const u8 *const kinds = g_memory + (kFarLow - kLow);
    static std::vector<u8> before;
    before.assign(kinds, kinds + (kFarHigh - kFarLow));
    std::vector<ri::Region> buffers = Buffers();
    if (g_then.who != 0) {
        buffers.push_back({g_then.address, 4});
    }
    const bool ok = Compare(
        kSupply,
        [=] {
            g_asked = 0;
            return zr::MarketFindSupply(shop, mode, static_cast<int *>(Self(kList)),
                                        static_cast<unsigned char *>(Self(kFlooded)), slot);
        },
        [=](u32) {
            g_asked = 0;
            return ModelSupply(shop, static_cast<u32>(mode) & 0xff, static_cast<u32>(slot));
        },
        what, want, buffers);
    if (std::memcmp(before.data(), kinds, before.size()) != 0) {
        Check(false, "the goods' kinds are only read");
        return false;
    }
    return ok;
}
bool Agora(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kAgora, [=] { return zr::AgoraMainOf(b); }, [=](u32) { return ModelAgora(b); }, what, want);
}

// --- the hand-written cases

constexpr s32 kShop = 5, kFrom = 10; // the shop, and the one building that has something
constexpr u32 kFromTile = 7860;      // 1000 + 20 + 30 * 228: the road beside it

void Place(s32 b, s32 type, s32 x, s32 y, s32 roadX, s32 roadY)
{
    std::memset(Mem(Bld(b, 0)), 0, kLitSize);
    Wr<u8>(Bld(b, 0), 1);
    SetField(b, 0x06, x);
    SetField(b, 0x08, y);
    SetField(b, 0x10, type);
    Wr<u8>(Bld(b, 0x14), 3);
    SetField(b, 0x20, 1);
    SetField(b, 0x26, roadX);
    SetField(b, 0x28, roadY);
    Wr<u8>(Bld(b, 0x44), 1);
}
void Store(s32 n, s32 b)
{
    Wr<s16>(Storage(n) + 4, static_cast<s16>(b));
    Wr<u8>(Storage(n) + 8, 1);
}
void Blank()
{
    std::memset(Mem(Bld(0, 0)), 0, 60 * kLitSize);
    std::memset(Mem(Bld(kLitCount - 5, 0)), 0, static_cast<u32>(Records() - kLitCount + 5) * kLitSize);
    std::memset(Mem(kLitStorages), 0, 200 * kLitStorageSize);
    std::memset(Mem(kLitForbidden - 4), 0, 30 * 4);
    for (s32 good = 0; good < 36; ++good) {
        SetKind(good, 5);
    }
    Wr<u32>(kLitFree, 0);
    Wr<s32>(kLitLastStorage, 0);
    Wr<s32>(kLitHighest, -1);
    Wr<s32>(kLitStart, 1000);
    Wr<u8>(kFlooded, 0);
    g_plain = true;
    g_agora = 0;
    g_part = -1;
    g_first = 0;
    g_amount = g_stocks = 1;
    g_science = 0;
    g_changing = false;
    g_elsewhere = 0;
    g_row = -1;
    g_then = {};
    g_ways = {{kFromTile, 7}};
}

// The five ways to be a candidate. In each the building 10 is the only one, and gives the good 3 (or 0xf, 0x16).
enum Way { kGranary, kFoods, kOneGood, kFifteen, kNineteen, kWays };
struct Setup {
    int mode, slot, row;
    s32 shopType, type, good;
};
constexpr Setup kSetups[kWays] = {{0, 0, 0, 0x40, 0x39, 3},
                                  {0, 0, 0, 0x40, 0x3d, 3},
                                  {1, 4, 4, 0x40, 0x3d, 3},
                                  {2, 0, 15, 0x41, 0x85, 0xf},
                                  {2, 0, 19, 0x49, 0xd4, 0x16}};
bool IsStorage(int way)
{
    return way <= kOneGood;
}
void Ready(int way)
{
    const Setup &s = kSetups[way];
    Blank();
    Place(kShop, s.shopType, 100, 100, 60, 70);
    Place(kFrom, s.type, 100, 100, 20, 30);
    Wr<u8>(Bld(kShop, 0xd1), 3);
    g_row = s.row;
    if (IsStorage(way)) {
        Store(1, kFrom);
        Wr<s32>(kLitLastStorage, 1);
        g_agora = kShop;
    }
    else {
        Wr<s32>(kLitHighest, kFrom);
        g_science = 0x80;
    }
    if (way == kGranary) {
        SetField(kFrom, 0x5c, 1);
    }
    if (way == kFoods) { // only the good 3
        for (s32 good = 1; good <= 8; ++good) {
            Wr<u32>(kLitForbidden + 4 * static_cast<u32>(good), good == 3 ? 0 : 0x100);
        }
    }
    if (way == kNineteen) {
        SetField(kFrom, 0x74, 1);
        SetField(kFrom, 0xdc, 1);
    }
}
// Whether the building 10 is the answer when it should be, and nothing when it should not.
bool Answers(int way, bool taken)
{
    const u32 want = taken ? kFrom : 0;
    return Supply(kShop, kSetups[way].mode, kSetups[way].slot, nullptr, &want);
}
template <typename F> bool Try(int way, bool taken, F change)
{
    Ready(way);
    change();
    return Answers(way, taken);
}

void Limits()
{
    struct Is {
        s32 value;
        bool taken;
    };
    bool ok = true;
    for (int way = 0; way < kWays; ++way) {
        ok = Try(way, true, [] {}) && ok;
    }
    Check(ok, "each of the five ways to be a candidate");
    ok = true;
    for (int way = 0; way < kWays; ++way) {
        for (const u32 axis : {6u, 8u}) {
            for (const Is &c : {Is{139, true}, Is{140, false}, Is{61, true}, Is{60, false}}) {
                ok = Try(way, c.taken, [&] { SetField(kFrom, axis, c.value); }) && ok;
                ok = ok && Rd<s32>(axis == 6 ? kLitDx : kLitDy) == std::abs(c.value - 100) &&
                     Rd<s32>(axis == 6 ? kLitDy : kLitDx) == 0;
            }
        }
    }
    Check(ok, "39 tiles away is near, 40 is not, on each side of each axis; the two distances kept");
    ok = true;
    for (int way = 0; way < kWays; ++way) {
        for (const Is &c : {Is{1, true}, Is{0, false}, Is{-1, false}, Is{0x7fff, true}}) {
            ok = Try(way, c.taken, [&] { SetField(kFrom, 0x20, c.value); }) && ok;
        }
        for (const Is &c : {Is{0x80, true}, Is{0, false}}) {
            ok = Try(way, c.taken, [&] { Wr<u8>(Bld(kFrom, 0x44), static_cast<u8>(c.value)); }) && ok;
        }
        ok = Try(way, false, [&] {
                 Wr<u32>(kLitForbidden + 4 * static_cast<u32>(kSetups[way].good), 0x100);
             }) && ok;
        for (const Is &c : {Is{1, true}, Is{0, false}, Is{-1, false}, Is{9998, true}, Is{9999, false}}) {
            ok = Try(way, c.taken, [&] { g_ways = {{kFromTile, c.value}}; }) && ok;
        }
        // The state 1 for a storage; for the others it is not looked at.
        for (const s32 state : {0, 2, 0x81}) {
            ok = Try(way, !IsStorage(way), [&] { Wr<u8>(Bld(kFrom, 0), static_cast<u8>(state)); }) && ok;
        }
        // The road network and the food that never runs out: for the type 0x39 alone.
        ok = Try(way, way != kGranary, [] { Wr<u8>(Bld(kFrom, 0x14), 4); }) && ok;
        ok = Try(way, way != kGranary, [] { Wr<u32>(kLitFree, 0x100); }) && ok;
        // The good's kind: for the foods of the other storages alone.
        ok = Try(way, way != kFoods, [&] { SetKind(kSetups[way].good, 4); }) && ok;
    }
    Check(ok, "the way in, road, the good forbidden, the steps, the state, the road network, free food, the kind");
    ok = true;
    for (int way = 0; way <= kOneGood; ++way) {
        for (const Is &c : {Is{0x80, true}, Is{0, false}}) {
            ok = Try(way, c.taken, [&] { Wr<u8>(Storage(1) + 8, static_cast<u8>(c.value)); }) && ok;
        }
        ok = Try(way, false, [&] { // a record without a building, though the building 0 would do
                 std::memcpy(Mem(Bld(0, 0)), Mem(Bld(kFrom, 0)), kLitSize);
                 Wr<s16>(Storage(1) + 4, 0);
             }) && ok;
        for (const Is &c : {Is{0, false}, Is{-1, false}, Is{2, true}}) {
            ok = Try(way, c.taken, [&] { Wr<s32>(kLitLastStorage, c.value); }) && ok;
        }
        ok = Try(way, true, [] { // the last record
                 Wr<u8>(Storage(1) + 8, 0);
                 Store(199, kFrom);
                 Wr<s32>(kLitLastStorage, 199);
             }) && ok;
    }
    for (const Is &c : {Is{1, true}, Is{0, false}, Is{-1, true}}) {
        ok = Try(kGranary, c.taken, [&] { SetField(kFrom, 0x5c, c.value); }) && ok;
    }
    Check(ok, "a storage record's fields, the last record's number, the stock of the type 0x39");
    ok = true;
    for (const int way : {static_cast<int>(kFoods), static_cast<int>(kOneGood)}) {
        for (const Is &c : {Is{1, true}, Is{0, false}, Is{-1, false}, Is{0x100, true}}) {
            ok = Try(way, c.taken, [&] { g_amount = c.value; }) && ok;
        }
        for (const Is &c : {Is{9, false}, Is{8, true}, Is{10, true}}) {
            ok = Try(way, c.taken, [&] { Wr<u8>(Storage(1) + 0x0a + 3, static_cast<u8>(c.value)); }) && ok;
        }
        for (const Is &c : {Is{7, false}, Is{6, true}, Is{8, true}}) {
            ok = Try(way, c.taken, [&] { Wr<u8>(Storage(1) + 0xc4 + 3, static_cast<u8>(c.value)); }) && ok;
        }
        ok = Try(way, true, [] { // the type 0x3a does not look at the second order
                 SetField(kFrom, 0x10, 0x3a);
                 Wr<u8>(Storage(1) + 0xc4 + 3, 7);
             }) && ok;
        for (const Is &c : {Is{0x38, false}, Is{0x3a, true}, Is{0x3b, false}, Is{0x3c, false}, Is{0x3d, true},
                            Is{0x3e, true}, Is{0x3f, false}, Is{-1, false}, Is{0x13d, false}}) {
            ok = Try(way, c.taken, [&] { SetField(kFrom, 0x10, c.value); }) && ok;
        }
    }
    ok = Try(kOneGood, false, [] { // the mode 1 has nothing from the type 0x39
             SetField(kFrom, 0x10, 0x39);
             SetField(kFrom, 0x5c, 1);
         }) && ok;
    Check(ok, "the other storages: the amount, the two orders, the types");
    ok = true;
    // What the shop itself has of it: +0x5e, +0x74, +0x7c.
    for (const auto &[way, field] :
         {std::pair<int, u32>{kOneGood, 0x5e}, {kFifteen, 0x74}, {kNineteen, 0x7c}}) {
        for (const Is &c : {Is{19999, true}, Is{20000, false}, Is{-0x8000, true}}) {
            ok = Try(way, c.taken, [&] { SetField(kShop, field, c.value); }) && ok;
        }
    }
    Check(ok, "the shop's own stock against 20,000");
    ok = true;
    for (const auto &[way, order] : {std::pair<int, u32>{kFifteen, 0x19}, std::pair<int, u32>{kNineteen, 0x20}}) {
        for (const Is &c : {Is{1, false}, Is{0, true}, Is{2, true}, Is{9, true}}) {
            ok = Try(way, c.taken, [&] { Wr<u8>(Storage(3) + order, static_cast<u8>(c.value)); }) && ok;
            // The record 255 is past the last: 0x931fec, where the building table lies in the game's own layout.
            ok = Try(way, c.taken, [&] {
                     Wr<u8>(Bld(kShop, 0xd1), 255);
                     Wr<u8>(0x931fec + order, static_cast<u8>(c.value));
                 }) && ok;
        }
    }
    for (const Is &c : {Is{1, true}, Is{0, false}, Is{-1, false}, Is{0x100, true}}) {
        ok = Try(kFifteen, c.taken, [&] { g_stocks = c.value; }) && ok;
    }
    for (const u32 field : {0xdcu, 0x74u}) {
        for (const Is &c : {Is{1, true}, Is{0, false}, Is{-1, false}}) {
            ok = Try(kNineteen, c.taken, [&] { SetField(kFrom, field, c.value); }) && ok;
        }
    }
    for (const int way : {static_cast<int>(kFifteen), static_cast<int>(kNineteen)}) {
        for (const Is &c : {Is{kFrom - 1, false}, Is{kFrom, true}, Is{-1, false}}) {
            ok = Try(way, c.taken, [&] { Wr<s32>(kLitHighest, c.value); }) && ok;
        }
        for (const s32 type : {0x84, 0x86, 0xd3, 0xd5}) {
            ok = Try(way, false, [&] { SetField(kFrom, 0x10, type); }) && ok;
        }
    }
    Check(ok, "the makers: whether it is wanted, what they have, the highest building, the types");
}

std::size_t Times(u32 who)
{
    std::size_t n = 0;
    for (const Made &m : g_made) {
        n += m.who == who ? 1 : 0;
    }
    return n;
}

// Values the original reads again after a call, each changed by the call before.
void ReadAgain()
{
    constexpr s32 kNext = 12;
    const auto another = [](s32 type) { // nearer than the building 10
        Place(kNext, type, 100, 100, 21, 30);
        g_ways.push_back({kFromTile + 1, 3});
    };
    u32 want = kNext;
    Ready(kFifteen);
    another(0x85);
    g_then = {kStocksFn, kLitHighest, kNext};
    Supply(kShop, 2, 0, "the highest building, after 0x40f630", &want);
    Ready(kOneGood);
    another(0x3d);
    Store(2, kNext);
    g_then = {kAmountFn, kLitLastStorage, 2};
    Supply(kShop, 1, 4, "the last storage record, after 0x48afa0", &want);
    Ready(kFifteen);
    another(0x85);
    SetField(kNext, 0x06, 200);
    Wr<s32>(kLitHighest, kNext);
    g_then = {kStocksFn, Bld(kShop, 0x10), 0xc7, true};
    Supply(kShop, 2, 0, "the shop's type for the distance, after 0x40f630", &want);
    want = kFrom;
    Ready(kFifteen);
    SetField(kShop, 0x10, 0x49);
    g_science = 0x80;
    g_then = {kScienceFn, Bld(kShop, 0x10), 0x41, true};
    Supply(kShop, 2, 0, "the shop's type for the next building, after 0x4200f0", &want);
    g_then = {};
}

void ByHand()
{
    // The two literal places of everything that moves.
    const u32 counts = g_there ? 0x8f0000 : 0xb12cc4, chosen = g_there ? 0x810000 : 0xa3fd58;
    const u32 tiles = g_there ? 0x811000 : 0xa3fdc4, candidates = g_there ? 0x880000 : 0xaa9544;
    const u32 row = g_there ? 0x4000 : 0x3e80;
    u32 want = kFrom;

    Ready(kGranary);
    SetField(kFrom, 0x06, 139);
    SetField(kFrom, 0x08, 62);
    Supply(kShop, 0x100, 99, "a storage of the type 0x39, only the low byte of the mode counts", &want);
    Check(Rd<u32>(counts) == 1 && Rd<u32>(tiles) == kFromTile && Rd<u32>(candidates) == 10 && Rd<u32>(chosen) == 10 &&
              Rd<u32>(0xf1395c) == 39 && Rd<u32>(0xf13958) == 38 && Rd<u8>(kFlooded) == 1,
          "its count, tile, number and choice; the two distances; the byte set");
    Check(g_made.size() == 5 && g_made[0] == Made{kAgoraFn, 0, {5, 0, 0, 0}} &&
              g_made[1] == Made{kFloodFn, 0, {60, 70, 0, 0}} && g_made[2] == Made{kMainFn, 0, {10, 0, 0, 0}} &&
              g_made[3].who == 0x40d840 && g_made[3].args[0] == 5 && g_made[3].args[1] == counts &&
              g_made[3].args[2] == kList && g_made[4].who == 0x40dd00 && g_made[4].args[0] == 5 &&
              g_made[4].args[1] == counts && g_made[4].args[2] == chosen,
          "the five calls, the last two with where the tables are now");

    // The modes 1 and 2 by their low byte; no other mode does anything but clear.
    Ready(kOneGood);
    Supply(kShop, 0x201, 4, "the mode 1", &want);
    Check(g_made.size() == 6 && g_made[4].who == 0x40dae0 && g_made[5].who == 0x40e090 && g_made[5].args[2] == chosen,
          "its two functions");
    Ready(kFifteen);
    Supply(kShop, -0xfe, 0, "the mode 2", &want);
    Check(g_made.size() == 5 && g_made[3].who == 0x40dc50 && g_made[4].who == 0x40e210 && Times(kMainFn) == 0,
          "its two functions; the first part of the type 0x85 not asked for");
    want = 0;
    for (const int mode : {3, 0xff, 0x103}) {
        Ready(kGranary);
        std::memset(Mem(chosen), 0x5a, 108);
        std::memset(Mem(counts), 0x5a, 108);
        std::memset(Mem(tiles), 0x5a, 27 * row);
        std::memset(Mem(candidates), 0x5a, 27 * row);
        Supply(kShop, mode, 0, "no such mode", &want);
        Check(g_made.size() == 1 && Rd<u8>(kFlooded) == 0 && Rd<u32>(tiles) == 0 &&
                  Rd<u32>(tiles + 27 * row - 4) == 0 &&
                  Rd<u32>(candidates) == 0 && Rd<u32>(candidates + 27 * row - 4) == 0 && Rd<u32>(counts + 104) == 0 &&
                  Rd<u32>(chosen + 104) == 0,
              "only the agora asked for, the tables cleared to their last cell");
    }

    // What the type 0x39 has counts until the agora's first part has 20,000 of what was taken before: the goods 1, 2
    // and 3 are the slots 5, 6 and 4.
    want = kFrom;
    for (const s32 main : {kShop, 7, 0}) {
        for (const s32 stock : {20000, 19999}) {
            Ready(kGranary);
            g_agora = main;
            for (u32 good = 1; good <= 8; ++good) {
                SetField(kFrom, 0x56 + 2 * good, 1);
            }
            SetField(main, 0x5e, stock);
            Supply(kShop, 0, 0, "eight goods in the type 0x39", &want);
            Check(Rd<u32>(counts) == (stock == 20000 ? 3u : 8u), "as many as the first part's stock leaves room for");
        }
    }
    // The other types: the shop's own, also of a good that is not of the kind 5, and after it was asked for.
    Ready(kFoods);
    std::memset(Mem(0xfe94e0), 0, 40);
    g_agora = 7;
    SetField(kShop, 0x60, 20000);
    SetKind(1, 4);
    want = 0;
    Supply(kShop, 0, 0, "enough of a good of another kind", &want);
    Check(Times(kAmountFn) == 8 && g_made.size() == 11 && Rd<u32>(counts) == 0 && Rd<u8>(kFlooded) == 0,
          "every good asked for, none taken, no distances made");
    SetKind(1, 5);
    want = kFrom;
    Supply(kShop, 0, 0, "enough of the first good", &want);
    Check(Rd<u32>(counts) == 1, "the first one taken");

    // Each slot's good, in the slot's row.
    static constexpr int kGoods[27] = {7,  6,  5,  4,  3,  1,  2,  8,  21, 20, 14, 18, -1, -1,
                                       -1, 15, -1, -1, -1, 22, -1, -1, -1, -1, -1, -1, -1};
    bool all = true;
    want = kFrom;
    for (int slot = 0; slot < 27; ++slot) {
        Ready(kOneGood);
        g_row = slot;
        const u32 r = static_cast<u32>(slot), good = static_cast<u32>(kGoods[slot]);
        all = Supply(kShop, 1, slot, nullptr, &want) && all;
        all = all && g_made.size() == 6 && g_made[1] == Made{kAmountFn, 0, {10, good, 0, 0}} &&
              Rd<u32>(counts + 4 * r) == 1 && Rd<u32>(candidates + r * row) == 10 &&
              Rd<u32>(tiles + r * row) == kFromTile;
        const u32 none = 0;
        for (const auto &[at, value] : {std::pair<u32, u8>{0xfe94e0 + 4 * good, 1}, {Storage(1) + 0x0a + good, 9},
                                        {Storage(1) + 0xc4 + good, 7}}) {
            Ready(kOneGood);
            g_row = slot;
            Wr<u8>(at, value);
            all = Supply(kShop, 1, slot, nullptr, &none) && all;
        }
    }
    Check(all, "the good of each slot 0 .. 26, -1 where it has none, and what forbids it");

    // Of two the nearer, of two as near the first.
    for (const auto &[steps, answer] : {std::pair<s32, u32>{6, 11}, {7, 10}, {8, 10}, {-1, 10}}) {
        Ready(kOneGood);
        Place(11, 0x3e, 100, 100, 21, 30);
        Store(2, 11);
        Wr<s32>(kLitLastStorage, 2);
        g_ways.push_back({kFromTile + 1, steps});
        want = answer;
        Supply(kShop, 1, 4, "two storages, the first 7 steps away", &want);
        Check(Rd<u32>(counts + 16) == 2 && Rd<u32>(tiles + 4 * row + 4) == kFromTile + 1, "both are in the row");
    }
    // None reached: the row counts none, its cells stay.
    Ready(kOneGood);
    g_ways.clear();
    want = 0;
    Supply(kShop, 1, 4, "a storage no road leads to", &want);
    Check(Rd<u32>(counts + 16) == 0 && Rd<u32>(candidates + 4 * row) == 10 && Rd<u8>(kFlooded) == 1,
          "no count, its cell still there");
    // The distances that are there already are used.
    Ready(kOneGood);
    FillDistances(0);
    Wr<u8>(kFlooded, 0x80);
    want = kFrom;
    Supply(kShop, 1, 4, "the distances are there already", &want);
    Check(Times(kFloodFn) == 0 && Rd<u8>(kFlooded) == 0x80, "none made, the byte left alone");
    // The first part, and what stands in for one of the type 0x3c.
    Ready(kOneGood);
    g_part = kFrom;
    g_first = 12;
    want = 12;
    Supply(kShop, 1, 4, "a storage's first part", &want);
    SetField(12, 0x10, 0x3c);
    SetField(12, 0x3a, -2);
    want = 0xfffffffe;
    Wr<u8>(kFlooded, 0);
    Supply(kShop, 1, 4, "a first part of the type 0x3c", &want);
    // The first and the last tile of the grid.
    for (const auto &[at, tile] : {std::pair<s32, u32>{0, 0}, {227, 51983}}) {
        Ready(kOneGood);
        Wr<s32>(kLitStart, 0);
        SetField(kFrom, 0x26, at);
        SetField(kFrom, 0x28, at);
        g_ways = {{tile, 3}};
        want = kFrom;
        Supply(kShop, 1, 4, "a tile at the grid's end", &want);
        Check(Rd<u32>(tiles + 4 * row) == tile, "its number");
    }

    // For the type 0xc7 any distance will do; the first and the last building.
    const s32 last = g_there ? 4095 : 3999;
    for (const bool both : {true, false}) {
        Ready(kFifteen);
        SetField(kShop, 0x10, 0xc7);
        Wr<s16>(Bld(kFrom, 0x10), 0);
        Place(0, 0x85, 3000, -3000, 20, 30);
        Wr<u8>(Bld(0, 0), 0);
        Place(last, 0x85, -9000, 100, 21, 30);
        g_ways.push_back({kFromTile + 1, 6});
        Wr<s32>(kLitHighest, both ? last : last - 1);
        Wr<u32>(kLitDx, 0x1111);
        Wr<u32>(kLitDy, 0x2222);
        want = both ? static_cast<u32>(last) : 0;
        Supply(kShop, 2, 0, "for the type 0xc7: the first and the last building", &want);
        Check(Rd<u32>(counts + 60) == (both ? 2u : 1u) && Times(kStocksFn) == (both ? 2u : 1u) &&
                  Rd<u32>(kLitDx) == 0x1111 && Rd<u32>(kLitDy) == 0x2222,
              "no distance measured");
    }
    // For the type 0x49 0x4200f0 is asked at every building, and says which type it is.
    Ready(kNineteen);
    want = kFrom;
    Supply(kShop, 2, 0, "for the type 0x49, the type 0xd4", &want);
    Check(Times(kScienceFn) == 11 && Times(kStocksFn) == 0 && Rd<u32>(counts + 76) == 1 &&
              Rd<u32>(candidates + 19 * row) == 10 && Rd<u32>(tiles + 19 * row) == kFromTile,
          "asked eleven times; in the row 19");
    Ready(kFifteen);
    SetField(kShop, 0x10, 0x49);
    g_science = 0;
    Supply(kShop, 2, 0, "for the type 0x49, the type 0x85", &want);
    Check(Times(kScienceFn) == 11 && Rd<u32>(counts + 60) == 1 && Rd<u32>(candidates + 15 * row) == 10,
          "asked eleven times; in the row 15");
    // Past the last storage record lies the building table, or in the larger layout what is there now.
    if (g_there) {
        Ready(kOneGood);
        Wr<u8>(Storage(1) + 8, 0);
        std::memset(Mem(0x92e658), 0, 0x10c);
        Wr<s16>(0x92e65c, kFrom);
        Wr<u8>(0x92e660, 1);
        Wr<s32>(kLitLastStorage, 200);
        Supply(kShop, 1, 4, "a storage record past the last", &want);
    }

    // The agora's first part.
    Blank();
    g_part = 30;
    g_first = 12;
    for (const auto &[type, answer] :
         {std::pair<s32, u32>{0x3f, 12}, {0x40, 12}, {0x3e, 0}, {0x41, 0}, {0x13f, 0}, {-1, 0}}) {
        SetField(12, 0x10, type);
        want = answer;
        Agora(30, "a part's first part by its type", &want);
        Check(g_made.size() == 2 && g_made[0] == Made{kMainFn, 0, {30, 0, 0, 0}} &&
                  g_made[1] == Made{kIsAgoraFn, 0, {static_cast<u32>(type), 0, 0, 0}},
              "its two calls, the type with its sign");
    }
    SetField(last, 0x10, 0x40);
    want = static_cast<u32>(last);
    Agora(last, "the last building", &want);
    SetField(0, 0x10, 0x40);
    want = 0;
    Agora(0, "the building 0", &want);
}

// --- the random cases

s32 AStock()
{
    return Pick({0, 0, 1, 1, 5, 40, -1, 6000, 19999, 20000, 0x7fff, -0x8000, Rnd(-100, 9000)});
}
void RandomBuilding(s32 b, s32 x, s32 y, bool makers)
{
    const auto away = [] {
        return Pick({0, 0, 1, -1, 39, 40, -39, -40, Rnd(-39, 39), Rnd(-39, 39), Rnd(-39, 39), Rnd(-45, 45)});
    };
    Wr<u8>(Bld(b, 0), static_cast<u8>(OneIn(8) ? Pick({0, 2, 0x81}) : 1));
    SetField(b, 0x06, x + away());
    SetField(b, 0x08, y + away());
    SetField(b, 0x10, makers ? Pick({0x85, 0x85, 0x85, 0xd4, 0xd4, 0xd4, 0x3c, Rnd(0x30, 0xd8)})
                             : Pick({0x39, 0x39, 0x39, 0x3a, 0x3a, 0x3d, 0x3e, 0x3b, 0x3c, 0x38, 0x3f, 0x85, -1}));
    Wr<u8>(Bld(b, 0x14), static_cast<u8>(OneIn(6) ? 2 : 1));
    SetField(b, 0x20, OneIn(8) ? Pick({0, -1, -0x8000}) : Pick({1, 7, 0x7fff}));
    SetField(b, 0x26, Rnd(-1, 113));
    SetField(b, 0x28, Rnd(-1, 113));
    SetField(b, 0x3a, OneIn(6) ? -Rnd(1, 9) : Rnd(0, Records() - 1));
    Wr<u8>(Bld(b, 0x44), static_cast<u8>(OneIn(8) ? 0 : Pick({1, 0x80})));
    for (u32 slot = 0; slot < 36; ++slot) {
        SetField(b, 0x56 + 2 * slot, AStock());
    }
    Wr<u8>(Bld(b, 0xa8), static_cast<u8>(g_rng()));
    Wr<u8>(Bld(b, 0xae), static_cast<u8>(g_rng()));
    SetField(b, 0xdc, OneIn(4) ? Pick({0, -1}) : Pick({1, 0x7fff}));
}
void RandomStorage(s32 n)
{
    const u32 record = Storage(n);
    Wr<s16>(record + 4, static_cast<s16>(OneIn(9) ? 0 : (OneIn(6) ? Records() - Rnd(1, 5) : Rnd(1, kFew - 1))));
    Wr<u8>(record + 8, static_cast<u8>(OneIn(8) ? 0 : Pick({1, 0x80})));
    for (u32 good = 0; good < 25; ++good) { // from the one before the good 0
        Wr<u8>(record + 9 + good, static_cast<u8>(Pick({0, 0, 1, 1, 3, 9, 8})));
        Wr<u8>(record + 0xc3 + good, static_cast<u8>(Pick({0, 0, 1, 7, 6, 8})));
    }
}

void RandomSupply(int round)
{
    g_salt = static_cast<u32>(g_rng());
    g_ways.clear();
    g_science = static_cast<u32>(Pick({0, 1, 0x80}));
    g_changing = OneIn(3);
    const int mode = Pick({0, 0, 1, 1, 2, 2, 0x100, 0x201, 0x7f02, OneIn(6) ? Pick({3, 0xff}) : 2});
    const bool makers = (mode & 0xff) == 2;
    const s32 x = Pick({0, 100, 227}), y = Pick({0, 100, 227});
    for (s32 b = 0; b < kFew; ++b) {
        RandomBuilding(b, x, y, makers);
    }
    for (s32 k = 1; k <= 5; ++k) {
        RandomBuilding(Records() - k, x, y, makers);
    }
    const s32 shop = Pick({0, Rnd(1, kFew - 1), Rnd(1, kFew - 1), Records() - 1});
    SetField(shop, 0x06, x);
    SetField(shop, 0x08, y);
    Wr<u8>(Bld(shop, 0x14), 1);
    if (makers) {
        SetField(shop, 0x10, Pick({0x49, 0x49, 0xc7, 0x3f, 0x40, 0x85}));
        for (const u32 field : {0x74u, 0x7cu}) {
            SetField(shop, field, Pick({0, 5, 19999, 20000}));
        }
    }
    const s32 settings = Pick({Rnd(0, 14), Rnd(0, 199), Rnd(200, 255)});
    Wr<u8>(Bld(shop, 0xd1), static_cast<u8>(settings));
    if (g_there) { // past the last record too: the building table's old place
        for (const u32 order : {0x19u, 0x20u}) {
            Wr<u8>(Storage(settings) + order, static_cast<u8>(Pick({0, 0, 9, 1})));
        }
    }

    const s32 storages = OneIn(25) ? 199 : Pick({0, -1, 1, Rnd(2, 14), Rnd(2, 14), Rnd(2, 14), Rnd(2, 14)});
    for (s32 n = 0; n <= (storages == 199 || round == 0 ? 199 : 14); ++n) {
        RandomStorage(n);
    }
    Wr<s32>(kLitLastStorage, storages);
    Wr<s32>(kLitHighest, OneIn(12) ? Records() - 1 : Pick({-1, 0, Rnd(0, kFew - 1), kFew - 1, kFew - 1, kFew - 1}));
    Wr<u32>(kLitFree, OneIn(6) ? 0x100 : 0);
    for (u32 good = 0; good < 25; ++good) { // from the one before the good 0
        Wr<u32>(kLitForbidden - 4 + 4 * good, OneIn(5) ? 0x100 : 0);
    }
    for (s32 good = 1; good <= 8; ++good) {
        SetKind(good, OneIn(4) ? Pick({4, 6, 0x105, -1}) : 5);
    }
    Wr<s32>(kLitStart, Rnd(300, 20000));
    Wr<u32>(kLitDx, static_cast<u32>(g_rng()));
    Wr<u32>(kLitDy, static_cast<u32>(g_rng()));
    Wr<u8>(kFlooded, static_cast<u8>(Pick({0, 0, 0, 1, 0x80})));
    if (round == 0 || (Rd<u8>(kFlooded) != 0 && OneIn(3))) {
        FillDistances(static_cast<u32>(g_rng()));
    }
    for (u32 r = 0; r < kRows; ++r) { // something to clear, at both ends of each row
        for (const u32 at : {TileCell(r, 0), TileCell(r, Row() / 4 - 1), CandidateCell(r, 0),
                             CandidateCell(r, Row() / 4 - 1), Counts(r), Chosen(r)}) {
            Wr<u32>(at, static_cast<u32>(g_rng()));
        }
    }
    Supply(shop, mode, Pick({Rnd(0, 19), Rnd(0, 19), Rnd(0, 26), 15}));
}

constexpr int kRounds = 1500;

void Random()
{
    g_plain = false;
    g_row = -1;
    for (int round = 0; round < kRounds; ++round) {
        MoveTables(round / 50 % 2 != 0);
        SetParts();
        RandomSupply(round);
    }
    for (int round = 0; round < 600; ++round) {
        MoveTables(round / 150 % 2 != 0);
        g_parts = {{0x6ef000, 0x6f4000}, {0x92e000, 0x932000}};
        g_salt = static_cast<u32>(g_rng());
        for (s32 b = 0; b < kFew; ++b) {
            SetField(b, 0x10, Pick({0x3f, 0x40, 0x3e, 0x41, 0x140, -1}));
        }
        Agora(Pick({-1, 0, Records() - 1, Rnd(0, kFew - 1), Rnd(0, kFew - 1)}));
    }
    MoveTables(false);
}

void CheckAgoraRegistration() // the harness's own check is for functions that write
{
    const ri::Replaced &r = zr::kAgoraMainOf;
    static constexpr u8 kFirst[8] = {0x8b, 0x44, 0x24, 0x04, 0x56, 0x50, 0xe8, 0x35};
    Check(std::strcmp(r.name, "agora_main") == 0 && r.address == 0x40ace0 && std::memcmp(r.expect, kFirst, 8) == 0 &&
              r.convention.conv == ri::Conv::kCdecl && r.convention.args == 1 && r.impl.kind == ri::Kind::kPure &&
              r.impl.writeCount == 0 && r.compare.mask == 0xffffffffu && r.compare.edxMask == 0 &&
              r.branches.count == 2 && r.calls.count == 2 && r.calls.list[0].kind == ri::CalleeKind::kOurs &&
              r.calls.list[0].replaced->address == 0x49b920 && r.calls.list[1].kind == ri::CalleeKind::kOurs &&
              r.calls.list[1].replaced->address == 0x40bcf0,
          "registration: agora_main 0x40ace0, 1 argument, pure, the whole eax, 2 marks; its first bytes and callees");
}

} // namespace

int main()
{
    BeginWithFar(2);
    WriteJump(kAgoraFn, reinterpret_cast<const void *>(&FakeAgoraMain));
    WriteJump(kMainFn, reinterpret_cast<const void *>(&FakeMain));
    WriteJump(kIsAgoraFn, reinterpret_cast<const void *>(&FakeIsAgora));
    WriteJump(kAmountFn, reinterpret_cast<const void *>(&FakeAmount));
    WriteJump(kScienceFn, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kStocksFn, reinterpret_cast<const void *>(&FakeStocks));
    WriteJump(kFloodFn, reinterpret_cast<const void *>(&FakeFlood));
    WriteJump(kFoodsFn, reinterpret_cast<const void *>(&FakeFoods));
    WriteJump(kFoodsSourceFn, reinterpret_cast<const void *>(&FakeFoodsSource));
    WriteJump(kGoodsFn, reinterpret_cast<const void *>(&FakeGoods));
    WriteJump(kGoodsSourceFn, reinterpret_cast<const void *>(&FakeGoodsSource));
    WriteJump(kArmsFn, reinterpret_cast<const void *>(&FakeArms));
    WriteJump(kArmsSourceFn, reinterpret_cast<const void *>(&FakeArmsSource));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    // The choices, each row of the two matrices, the counts, the two distances, the two bytes of a building its callees
    // write, and the last five as the search for the distances has them.
    std::vector<ri::Region> writes = {{0xa3fd58, 108}};
    for (const u32 matrix : {0xa3fdc4u, 0xaa9544u}) {
        for (u32 r = 0; r < 27; ++r) {
            writes.push_back({matrix + r * 0x3e80, 0x3e80});
        }
    }
    writes.insert(writes.end(), {{0xb12cc4, 108},
                                 {0xf13958, 8},
                                 {0x92e700, 1, 0x118, 4000},
                                 {0x92e706, 1, 0x118, 4000},
                                 {0x10790d0, 0xccd8 * 4},
                                 {0x10ac0a0, 0xcb10 * 4},
                                 {0x102d1c4, 4},
                                 {0x102d1f4, 12},
                                 {0x10df2c0, 4}});
    g_functions = {{&zr::kMarketFindSupply,
                    "market_supply",
                    0x40ead0,
                    {0x83, 0xec, 0x20, 0x8b, 0x54, 0x24, 0x24, 0x33},
                    C,
                    5,
                    228,
                    writes,
                    {{kOurs, kAgoraFn},
                     {kOurs, kAmountFn},
                     {kTwice, kScienceFn},
                     {kTwice, kStocksFn},
                     {kOurs, kFloodFn},
                     {kOurs, kMainFn},
                     {kOurs, kFoodsFn},
                     {kOurs, kFoodsSourceFn},
                     {kOurs, kGoodsFn},
                     {kOurs, kGoodsSourceFn},
                     {kOurs, kArmsFn},
                     {kOurs, kArmsSourceFn}}}};
    CheckRegistrations();
    CheckAgoraRegistration();
    g_functions.push_back({&zr::kAgoraMainOf,
                           "agora_main",
                           0x40ace0,
                           {0x8b, 0x44, 0x24, 0x04, 0x56, 0x50, 0xe8, 0x35},
                           C,
                           1,
                           2,
                           {},
                           {{kOurs, kMainFn}, {kOurs, kIsAgoraFn}}});
    for (const bool there : {false, true}) {
        MoveTables(there);
        std::printf("the tables %s\n", there ? "at another place, with longer rows" : "where the game has them");
        SetParts();
        Limits();
        ReadAgain();
        ByHand();
    }
    MoveTables(false);
    g_marks.assign(2, {}); // only the random cases count
    Random();
    return Finish();
}
