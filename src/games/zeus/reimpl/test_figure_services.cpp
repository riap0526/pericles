// Offline test of games/zeus/reimpl/figure_services: what a walking figure gives the buildings around it (the seven
// coverage functions, the two that lower values, the market's handout, the food total, the tile mark) against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with
// fake callees (no game, no DLL).
//
// The copy is one block of executable memory from below science_names (0x4200f0) to past the goods in play, so that
// our code's calls through the game's addresses reach a jump the test writes there. Every callee is recorded (which,
// and its arguments, in order). The replaced ones (building_main, and the food total when the handout calls it) jump
// to our implementations with their branch marks not counted for the caller; the originals (building_cost,
// house_model_value, science_names) are fakes that follow their disassembly on the test's own tables. The test places
// its data at addresses it writes as literals (not the implementation's constants).
//
// Hand-written cases with the result and the memory as literals; random small towns against a model written a second
// way (tile by tile from the rectangle's corners, with its own arithmetic), which calls the same callees: the result,
// the callees' calls (order and arguments) and the memory must be the same, and every byte that changed must be one
// the registration declares. Every branch mark reached. This checks our code against our reading of the original;
// that it is the same as the original is shown by the offline comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure_services.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/storage_goods.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>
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
constexpr DWORD kLitBuildings = 0x92e658, kLitSize = 0x118, kLitCount = 4000;
constexpr DWORD kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitStart = 0xda2f80;
constexpr DWORD kLitGrid = 0xd26e98, kLitDamage = 0xc753b8, kLitTerrain = 0xcce128, kLitMarks = 0xb1e8f8;
constexpr DWORD kLitWalkY = 0xf13940, kLitWalkX = 0xf13944, kLitWalkOffset = 0xda2418;
constexpr DWORD kLitHighF4 = 0xb51538, kLitHigh46 = 0xb5153c, kLitHigh48 = 0xb51540, kLitHighTax = 0xb51544;
constexpr DWORD kLitGoodsCount = 0x10dfda8, kLitGoods = 0x10dfdac;
constexpr DWORD kLitHandout = 0x5e8578;
constexpr DWORD kLitLevels = 0x78b24c, kLitCosts = 0x782f70, kLitScienceMode = 0x6aa4e0, kLitScienceWord = 0x902bb0;
constexpr DWORD kLitMain = 0x49b920, kLitCost = 0x433d50, kLitModel = 0x433d80, kLitScience = 0x4200f0,
                kLitTotal = 0x4ff7b0;

// The copy of the game's range.
constexpr DWORD kLow = 0x420000;
constexpr DWORD kHigh = 0x1200000;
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
u8 &ByteAt(DWORD a)
{
    return *Mem(a);
}
s16 &WordAt(DWORD a)
{
    return *reinterpret_cast<s16 *>(Mem(a));
}
s32 &DwordAt(DWORD a)
{
    return *reinterpret_cast<s32 *>(Mem(a));
}
DWORD B(int building, DWORD field)
{
    return static_cast<DWORD>(kLitBuildings + static_cast<u32>(building) * kLitSize + field);
}
DWORD Tile(int x, int y) // with the map's start at 229, as the hand-written cases set it
{
    return static_cast<DWORD>(229 + y * 228 + x);
}
s16 &GridAt(int x, int y)
{
    return WordAt(kLitGrid + Tile(x, y) * 2);
}

// --- the callees: every call recorded, in order

struct Call {
    char what; // m main, c cost, v level value, s science, t total
    int x, y;
    bool operator==(const Call &o) const
    {
        return what == o.what && x == o.x && y == o.y;
    }
};
std::vector<Call> g_calls;

template <typename F> auto Quiet(F f)
{
    ri::BranchCounters *saved = ri::t_branches;
    ri::t_branches = nullptr;
    auto r = f();
    ri::t_branches = saved;
    return r;
}

int __cdecl JMain(int b)
{
    g_calls.push_back({'m', b, 0});
    return Quiet([&] { return zr::BuildingMain(b); });
}
int __cdecl JTotal(int b)
{
    g_calls.push_back({'t', b, 0});
    return Quiet([&] { return zr::BuildingGoodsTotal(b); });
}
// 0x433d50 for a kind other than 6: [(kind + type * 10) * 4 + 0x782f70].
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind});
    return DwordAt(static_cast<DWORD>(kLitCosts + (static_cast<u32>(kind) + static_cast<u32>(type) * 10u) * 4u));
}
// 0x433d80 for a column other than 0, 1 and 14: [(column + level * 21) * 4 + 0x78b24c].
int __cdecl FakeModel(int level, int column)
{
    g_calls.push_back({'v', level, column});
    return DwordAt(static_cast<DWORD>(kLitLevels + (static_cast<u32>(column) + static_cast<u32>(level) * 21u) * 4u));
}
// 0x4200f0: al = 1 when [0x6aa4e0] is 1 and (the flag's low byte is not 0 or word [0x902bb0] is 1); eax above al is
// 0 in every case.
int __cdecl FakeScience(int flag)
{
    g_calls.push_back({'s', flag, 0});
    if (DwordAt(kLitScienceMode) != 1) {
        return 0;
    }
    return (static_cast<u32>(flag) & 0xffu) != 0 || WordAt(kLitScienceWord) == 1 ? 1 : 0;
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory the cases set and check: the first 300 building records and the three before them, the first rows
// of each grid, the values the walks leave, the goods in play, the callees' tables.

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {kLitBuildings - 3 * kLitSize, kLitBuildings + 300 * kLitSize},
    {kLitMarks, kLitMarks + 0x4000},
    {0xb51500, 0xb51580},
    {kLitDamage, kLitDamage + 0x2000},
    {kLitTerrain, kLitTerrain + 0x4000},
    {kLitGrid, kLitGrid + 0x2000},
    {0xda2400, 0xda2440},
    {0xda2f60, 0xda2fa0},
    {0xf13900, 0xf13980},
    {kLitGoodsCount, kLitGoodsCount + 0x100},
    {kLitLevels, kLitLevels + 64 * 21 * 4},
    {kLitCosts, kLitCosts + 0x1400},
    {kLitScienceMode, kLitScienceMode + 4},
    {kLitScienceWord, kLitScienceWord + 2},
    {kLitHandout, kLitHandout + 7 * 0x34},
};

void ClearData()
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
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
// Every byte that differs between before and now lies in one of the registration's regions; the first that does not.
DWORD OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &now, const ri::Replaced &reg)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD a = p.low; a < p.high; ++a, ++at) {
            if (before[at] == now[at]) {
                continue;
            }
            bool in = false;
            for (int r = 0; r < reg.impl.writeCount && !in; ++r) {
                const ri::Region &w = reg.impl.writes[r];
                if (a >= w.address && a < w.address + w.stride * w.count) {
                    in = (a - w.address) % w.stride < w.size;
                }
            }
            if (!in) {
                return a;
            }
        }
    }
    return 0;
}
DWORD FirstDifference(const std::vector<u8> &a, const std::vector<u8> &b)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD x = p.low; x < p.high; ++x, ++at) {
            if (a[at] != b[at]) {
                return x;
            }
        }
    }
    return 0;
}

// The handout table as Zeus.exe 2.1.4.0 has it at 0x5e8578 (records 1 to 6: +0x10, +0x1c, +0x2c).
// In the exe records 5 and 6 are the same in the three fields read, so which of them is used does not show; with
// otherSixth the test gives record 6 values of its own (slot 12, word 0, column 5).
void WriteHandoutTable(bool otherSixth = false)
{
    static const int kSlot[] = {0, 0xa, 9, 8, 0xb, 0xf, 0xf};
    static const int kWord[] = {0, 2, 1, 3, 0, 4, 4};
    static const int kColumn[] = {8, 9, 0xa, 0xb, 0xc, 7, 7};
    for (int k = 0; k < 7; ++k) {
        const DWORD e = kLitHandout + static_cast<DWORD>(k) * 0x34;
        DwordAt(e + 0x10) = kSlot[k];
        DwordAt(e + 0x1c) = kWord[k];
        DwordAt(e + 0x2c) = kColumn[k];
    }
    if (otherSixth) {
        const DWORD e = kLitHandout + 6 * 0x34;
        DwordAt(e + 0x10) = 0xc;
        DwordAt(e + 0x1c) = 0;
        DwordAt(e + 0x2c) = 5;
    }
}

// --- the functions

enum class Fn { kCover6c, kCover6d, kCover6f, kCover71, kCover77, kCover78, kCover4e, kRisks, kF4, kTotal, kMarket, kTrail };
constexpr int kFns = 12;

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kCover6c: return zr::kFigureServiceCover6c;
    case Fn::kCover6d: return zr::kFigureServiceCover6d;
    case Fn::kCover6f: return zr::kFigureServiceCover6f;
    case Fn::kCover71: return zr::kFigureServiceCover71;
    case Fn::kCover77: return zr::kFigureServiceCover77;
    case Fn::kCover78: return zr::kFigureServiceCover78;
    case Fn::kCover4e: return zr::kFigureServiceCover4e;
    case Fn::kRisks: return zr::kFigureServiceReduceRisks;
    case Fn::kF4: return zr::kFigureServiceReduceF4;
    case Fn::kTotal: return zr::kBuildingGoodsTotal;
    case Fn::kMarket: return zr::kFigureMarketDistribute;
    default: return zr::kFigureTrailMark;
    }
}
int Ours(Fn f, int a, int b, int c)
{
    switch (f) {
    case Fn::kCover6c: return zr::FigureServiceCover6c(a, b);
    case Fn::kCover6d: return zr::FigureServiceCover6d(a, b);
    case Fn::kCover6f: return zr::FigureServiceCover6f(a, b);
    case Fn::kCover71: return zr::FigureServiceCover71(a, b);
    case Fn::kCover77: return zr::FigureServiceCover77(a, b);
    case Fn::kCover78: return zr::FigureServiceCover78(a, b);
    case Fn::kCover4e: return zr::FigureServiceCover4e(a, b, c);
    case Fn::kRisks: return zr::FigureServiceReduceRisks(a, b);
    case Fn::kF4: return zr::FigureServiceReduceF4(a, b, c);
    case Fn::kTotal: return zr::BuildingGoodsTotal(a);
    case Fn::kMarket: return zr::FigureMarketDistribute(a, b, c);
    default: return zr::FigureTrailMark(a, b);
    }
}

// --- the model: a second reading of the disassembly

// The rectangle of a walk around (x, y) on the map, and what the walk leaves in memory when it ends.
struct Walk {
    int x0, y0, x1, y1;
    bool rows, cols;
};
Walk Around(int x, int y)
{
    Walk w{};
    w.x0 = x - 2 < 0 ? 0 : x - 2;
    w.y0 = y - 2 < 0 ? 0 : y - 2;
    w.x1 = x + 2 >= DwordAt(kLitWidth) ? DwordAt(kLitWidth) - 1 : x + 2;
    w.y1 = y + 2 >= DwordAt(kLitHeight) ? DwordAt(kLitHeight) - 1 : y + 2;
    w.rows = w.y0 <= w.y1;
    w.cols = w.x0 <= w.x1;
    return w;
}
// The row, the column and the offset in memory after the walk: the first row and its first tile when there is no
// row; else the row past the last, the column past the last (the first column when a row has no tile), and the offset
// moved a grid row (228) a row walked, or by the first column less the last plus 227 a row without tiles.
void WalkEnds(const Walk &w)
{
    const int first = DwordAt(kLitStart) + w.y0 * 228 + w.x0;
    if (!w.rows) {
        DwordAt(kLitWalkY) = w.y0;
        DwordAt(kLitWalkOffset) = first;
        return;
    }
    const int rows = w.y1 - w.y0 + 1;
    DwordAt(kLitWalkY) = w.y1 + 1;
    DwordAt(kLitWalkX) = w.cols ? w.x1 + 1 : w.x0;
    DwordAt(kLitWalkOffset) = first + rows * (w.cols ? 228 : w.x0 - w.x1 + 227);
}
int IdAt(int x, int y)
{
    return WordAt(static_cast<DWORD>(kLitGrid + static_cast<u32>(DwordAt(kLitStart) + y * 228 + x) * 2u));
}
bool Lived(int id) // a record in use with people
{
    return ByteAt(B(id, 5)) != 0 && WordAt(B(id, 0x1c)) > 0;
}

int ModelCover(int x, int y, DWORD field, bool peopleOnly)
{
    const Walk w = Around(x, y);
    int n = 0;
    for (int yy = w.y0; w.rows && w.cols && yy <= w.y1; ++yy) {
        for (int xx = w.x0; xx <= w.x1; ++xx) {
            const int id = IdAt(xx, yy);
            if (id <= 0) {
                continue;
            }
            const int type = WordAt(B(id, 0x10));
            const bool set = peopleOnly ? Lived(id)
                                        : (ByteAt(B(id, 5)) != 0 && (WordAt(B(id, 0x1c)) > 0 || (type >= 9 && type <= 14))) ||
                                              type == 0x7d;
            if (set) {
                ByteAt(B(id, field)) = 0x60;
                ++n;
            }
        }
    }
    WalkEnds(w);
    return n;
}
int ModelCover4e(int x, int y, int flag)
{
    const Walk w = Around(x, y);
    int n = 0;
    DwordAt(kLitHighTax) = 0;
    for (int yy = w.y0; w.rows && w.cols && yy <= w.y1; ++yy) {
        for (int xx = w.x0; xx <= w.x1; ++xx) {
            const int id = IdAt(xx, yy);
            if (id <= 0 || !Lived(id)) {
                continue;
            }
            const int v = FakeModel(WordAt(B(id, 0x12)), 0x12);
            if (v > DwordAt(kLitHighTax)) {
                DwordAt(kLitHighTax) = v;
            }
            ByteAt(B(id, 0x4e)) = 0x32;
            ByteAt(B(id, 0x84)) = (static_cast<u32>(flag) & 0xffu) != 0;
            ++n;
        }
    }
    WalkEnds(w);
    return w.rows ? n : 0;
}
// A word lowered by the cost (asked for each time), not below 0; the highest value before goes to *high.
void Lower(DWORD at, DWORD high)
{
    if (WordAt(at) > DwordAt(high)) {
        DwordAt(high) = WordAt(at);
    }
    const s16 v = static_cast<s16>(static_cast<u16>(WordAt(at)) - static_cast<u16>(FakeCost(0x79, 9)));
    WordAt(at) = v < 0 ? 0 : v;
}
int ModelRisks(int x, int y)
{
    const Walk w = Around(x, y);
    int n = 0;
    DwordAt(kLitHigh46) = 1000;
    DwordAt(kLitHigh48) = 1000;
    for (int yy = w.y0; w.rows && w.cols && yy <= w.y1; ++yy) {
        for (int xx = w.x0; xx <= w.x1; ++xx) {
            const int id = IdAt(xx, yy);
            const u32 offset = static_cast<u32>(DwordAt(kLitStart) + yy * 228 + xx);
            if (id > 0) {
                const int m = JMain(id);
                Lower(B(m, 0x46), kLitHigh46);
                Lower(B(m, 0x48), kLitHigh48);
                n += Lived(m) ? 1 : 0;
            }
            else if (static_cast<u32>(DwordAt(static_cast<DWORD>(kLitTerrain + offset * 4u))) & 0x4000u) {
                Lower(static_cast<DWORD>(kLitDamage + offset * 2u), kLitHigh46);
            }
        }
    }
    WalkEnds(w);
    return n;
}
int ModelF4(int x, int y, int amount)
{
    const Walk w = Around(x, y);
    DwordAt(kLitHighF4) = 0;
    for (int yy = w.y0; w.rows && w.cols && yy <= w.y1; ++yy) {
        for (int xx = w.x0; xx <= w.x1; ++xx) {
            const int id = IdAt(xx, yy);
            if (id == 0 || ByteAt(B(id, 5)) == 0 || WordAt(B(id, 0x1c)) == 0) {
                continue;
            }
            s32 &v = DwordAt(B(id, 0xf4));
            if (v > DwordAt(kLitHighF4)) {
                DwordAt(kLitHighF4) = v;
            }
            v = static_cast<s32>(static_cast<u32>(v) - static_cast<u32>(amount));
            if (v < FakeModel(WordAt(B(id, 0x12)), 0xf)) {
                v = FakeModel(WordAt(B(id, 0x12)), 0xf);
            }
            if (v > 100) {
                v = 100;
            }
        }
    }
    WalkEnds(w);
    return w.rows ? w.y1 + 1 : w.y0;
}
// The stock slot of a good: the 22 entries of the jump tables at 0x4ff870 and 0x40d5bc (good 1 first), -1 for the
// goods they send to the default and for every other number.
int SlotOf(int good)
{
    static const int kSlots[22] = {5, 6, 4, 3, 2, 1, 0, 7, -1, -1, -1, -1, -1, 10, 15, -1, -1, 11, -1, 9, 8, 19};
    return good >= 1 && good <= 22 ? kSlots[good - 1] : -1;
}
int ModelTotal(int building)
{
    if (ByteAt(B(building, 5)) == 0) {
        return 0;
    }
    u32 sum = 0;
    for (int i = 0; i < DwordAt(kLitGoodsCount); ++i) {
        const int slot = SlotOf(DwordAt(kLitGoods + static_cast<DWORD>(i) * 4));
        sum += static_cast<u32>(static_cast<s32>(WordAt(static_cast<DWORD>(B(building, 0x54) + static_cast<u32>(slot * 2)))));
    }
    return static_cast<int>(sum);
}
s16 &Stock(int building, int slot, DWORD field)
{
    return WordAt(static_cast<DWORD>(B(building, field) + static_cast<u32>(slot * 2)));
}
void ModelServe(int market, int id)
{
    const int people = WordAt(B(id, 0x1c));
    const int raw = WordAt(B(id, 0x12));
    const int level = raw == 12 || raw == 6 ? raw : raw + 1;
    const int give = people == 0 ? 20 : (people / 2 < 1 ? 1 : people / 2);
    const int limit = people == 0 ? 80 : people * 2;
    int have = JTotal(id);
    if (have < limit) {
        for (int i = 0; i < DwordAt(kLitGoodsCount); ++i) {
            const int good = DwordAt(kLitGoods + static_cast<DWORD>(i) * 4);
            if (good == 0) {
                continue;
            }
            const int slot = SlotOf(good);
            const int stock = Stock(market, slot, 0x56);
            int n = limit - have < give ? limit - have : give;
            if (stock <= 0 || n <= 0) {
                continue;
            }
            n = n < stock ? n : stock;
            if (good >= 1 && good <= 8) {
                Stock(id, slot, 0x54) = static_cast<s16>(Stock(id, slot, 0x54) + n);
                Stock(market, slot, 0x56) = static_cast<s16>(Stock(market, slot, 0x56) - n);
                have += n;
            }
        }
    }
    for (int k = 1; k <= 5; ++k) {
        const bool other = k == 5 && (static_cast<u32>(FakeScience(0)) & 0xffu) != 0;
        const DWORD e = kLitHandout + static_cast<DWORD>(other ? 6 : k) * 0x34;
        u32 want;
        if (WordAt(B(id, 0x1c)) == 0 && k <= 2) {
            want = 10;
        }
        else {
            want = static_cast<u32>(FakeModel(level, DwordAt(e + 0x2c)));
            if (ByteAt(B(id, 3)) > 1) {
                want *= 4u;
            }
            const int type = WordAt(B(id, 0x10));
            if (type >= 9 && type <= 14) {
                want *= 2u;
            }
            if (want == 0) {
                continue;
            }
        }
        Stock(market, DwordAt(e + 0x1c), 0x9e) = 10;
        const int slot = DwordAt(e + 0x10);
        if (Stock(market, slot, 0x56) <= 0) {
            continue;
        }
        s32 n = static_cast<s32>(want * 2u);
        if (k >= 4) {
            const s32 cap = FakeModel(WordAt(B(id, 0x12)), k == 5 ? 6 : 13);
            n = n > cap ? cap : n;
        }
        n = static_cast<s32>(static_cast<u32>(n) - static_cast<u32>(static_cast<s32>(Stock(id, slot, 0x54))));
        if (n <= 0) {
            continue;
        }
        const int unit = k >= 4 ? 100 : 1;
        const int can = Stock(market, slot, 0x56) / unit;
        const int moved = n < can ? n : can;
        Stock(id, slot, 0x54) = static_cast<s16>(static_cast<u16>(Stock(id, slot, 0x54)) + static_cast<u16>(moved));
        Stock(market, slot, 0x56) =
            static_cast<s16>(static_cast<u16>(Stock(market, slot, 0x56)) - static_cast<u16>(unit * moved));
    }
}
int ModelMarket(int market, int x, int y)
{
    const Walk w = Around(x, y);
    int n = 0;
    for (int yy = w.y0; w.rows && w.cols && yy <= w.y1; ++yy) {
        for (int xx = w.x0; xx <= w.x1; ++xx) {
            const int id = IdAt(xx, yy);
            if (id <= 0 || ByteAt(B(id, 5)) == 0) {
                continue;
            }
            const int type = WordAt(B(id, 0x10));
            if (WordAt(B(id, 0x1c)) > 0 || (type >= 9 && type <= 14)) {
                ++n;
                ModelServe(market, id);
            }
        }
    }
    WalkEnds(w);
    return n;
}
int ModelTrail(int group, int index)
{
    if (group < 0) {
        return group;
    }
    u32 &mark = *reinterpret_cast<u32 *>(Mem(static_cast<DWORD>(kLitMarks + static_cast<u32>(index) * 4u)));
    const u32 shift = static_cast<u32>(group * 2) % 32u;
    if (((mark >> shift) & 3u) == 3u) {
        return static_cast<int>(mark);
    }
    mark = (mark & ~(3u << shift)) | (7u << shift);
    return static_cast<int>(7u << shift);
}
int Model(Fn f, int a, int b, int c)
{
    switch (f) {
    case Fn::kCover6c: return ModelCover(a, b, 0x6c, false);
    case Fn::kCover6d: return ModelCover(a, b, 0x6d, false);
    case Fn::kCover6f: return ModelCover(a, b, 0x6f, false);
    case Fn::kCover71: return ModelCover(a, b, 0x71, false);
    case Fn::kCover77: return ModelCover(a, b, 0x77, true);
    case Fn::kCover78: return ModelCover(a, b, 0x78, true);
    case Fn::kCover4e: return ModelCover4e(a, b, c);
    case Fn::kRisks: return ModelRisks(a, b);
    case Fn::kF4: return ModelF4(a, b, c);
    case Fn::kTotal: return ModelTotal(a);
    case Fn::kMarket: return ModelMarket(a, b, c);
    default: return ModelTrail(a, b);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;

struct Outcome {
    int result;
    std::vector<Call> calls;
    std::vector<u8> after;
};

// Ours on the current state (its marks added to the function's total); the state stays as ours left it.
Outcome RunOurs(Fn f, int a, int b, int c)
{
    const ri::Replaced &reg = Reg(f);
    Outcome o{};
    g_calls.clear();
    {
        ri::BranchProbe probe(reg.branches.count);
        o.result = Ours(f, a, b, c);
        std::vector<long> &t = g_marks[static_cast<int>(f)];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[k] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    o.calls = g_calls;
    o.after = Save();
    return o;
}

long g_compared = 0, g_wrong = 0;

// Ours against the model from the same state; the state is put back. Prints only what is wrong. inDomain false: the
// state has what the declared memory does not hold for (a building number below 0 on the grid, which reduce_f4 goes
// on with), so the bytes changed are compared with the model's but not with the declaration.
bool Against(Fn f, int a, int b, int c, bool inDomain = true)
{
    const std::vector<u8> before = Save();
    const Outcome o = RunOurs(f, a, b, c);
    Load(before);
    g_calls.clear();
    const int want = Model(f, a, b, c);
    const std::vector<Call> wantCalls = g_calls;
    const std::vector<u8> wantMem = Save();
    Load(before);
    const DWORD diff = FirstDifference(o.after, wantMem);
    const DWORD outside = inDomain ? OutsideDeclared(before, o.after, Reg(f)) : 0;
    const bool ok = o.result == want && o.calls == wantCalls && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d): result %d (model %d), calls %zu (model %zu), first difference 0x%lx, first "
                        "byte outside the declared 0x%lx\n",
                        Reg(f).name, a, b, c, o.result, want, o.calls.size(), wantCalls.size(),
                        static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

void SetMap(int width, int height, int start = 229)
{
    DwordAt(kLitWidth) = width;
    DwordAt(kLitHeight) = height;
    DwordAt(kLitStart) = start;
}
void House(int id, int people, s16 type, s16 level)
{
    ByteAt(B(id, 5)) = 1;
    WordAt(B(id, 0x1c)) = static_cast<s16>(people);
    WordAt(B(id, 0x10)) = type;
    WordAt(B(id, 0x12)) = level;
}
// Four buildings around (5, 5): 7 a house with 3 people, 8 of type 0x7d with byte +5 0, 9 an empty house of type 9,
// 10 an empty building of type 8.
void SmallTown()
{
    ClearData();
    SetMap(226, 226);
    House(7, 3, 0x10, 4);
    WordAt(B(8, 0x10)) = 0x7d;
    House(9, 0, 9, 2);
    House(10, 0, 8, 2);
    GridAt(5, 5) = 7;
    GridAt(6, 5) = 8;
    GridAt(4, 4) = 9;
    GridAt(7, 7) = 10;
}
bool WalkIs(int y, int x, int offset)
{
    return DwordAt(kLitWalkY) == y && DwordAt(kLitWalkX) == x && DwordAt(kLitWalkOffset) == offset;
}

void CoverCases()
{
    SmallTown();
    {
        ri::BranchProbe probe(28);
        const int r = zr::FigureServiceCover6c(5, 5);
        Check(r == 3 && ByteAt(B(7, 0x6c)) == 0x60 && ByteAt(B(8, 0x6c)) == 0x60 && ByteAt(B(9, 0x6c)) == 0x60 &&
                  ByteAt(B(10, 0x6c)) == 0 && WalkIs(8, 8, 916 + 5 * 228),
              "cover_6c at (5, 5): the house with people, the type 0x7d record and the empty house of type 9 get 0x60 "
              "at +0x6c, the building of type 8 does not; 3; the walk ends at row 8, column 8, offset 916 + 5 rows");
    }
    SmallTown();
    Check(zr::FigureServiceCover6d(5, 5) == 3 && ByteAt(B(7, 0x6d)) == 0x60 && ByteAt(B(7, 0x6c)) == 0 &&
              zr::FigureServiceCover6f(5, 5) == 3 && ByteAt(B(9, 0x6f)) == 0x60 && zr::FigureServiceCover71(5, 5) == 3 &&
              ByteAt(B(8, 0x71)) == 0x60,
          "cover_6d, cover_6f, cover_71: the same three buildings, at +0x6d, +0x6f, +0x71");
    SmallTown();
    Check(zr::FigureServiceCover77(5, 5) == 1 && ByteAt(B(7, 0x77)) == 0x60 && ByteAt(B(8, 0x77)) == 0 &&
              ByteAt(B(9, 0x77)) == 0 && WalkIs(8, 8, 916 + 5 * 228) && zr::FigureServiceCover78(5, 5) == 1 &&
              ByteAt(B(7, 0x78)) == 0x60 && ByteAt(B(9, 0x78)) == 0,
          "cover_77, cover_78: only the house with people (+0x77, +0x78); 1");
    SmallTown();
    Check(zr::FigureServiceCover6c(0, 0) == 0 && WalkIs(3, 3, 229 + 3 * 228) && zr::FigureServiceCover6c(5, 300) == 0 &&
              WalkIs(298, 3, 229 + 298 * 228 + 3),
          "cover_6c at the map's corner (rows and columns 0 to 2: nothing there), and far below the map (no row: the "
          "row in memory is the first one, the column is left alone)");
    SmallTown();
    DwordAt(kLitLevels + (0x12 + 4 * 21) * 4) = 77;
    Check(zr::FigureServiceCover4e(5, 5, 0x100) == 1 && ByteAt(B(7, 0x4e)) == 0x32 && ByteAt(B(7, 0x84)) == 0 &&
              DwordAt(kLitHighTax) == 77 && ByteAt(B(9, 0x4e)) == 0 && zr::FigureServiceCover4e(5, 5, 1) == 1 &&
              ByteAt(B(7, 0x84)) == 1 && zr::FigureServiceCover4e(5, -9, 1) == 0 && DwordAt(kLitHighTax) == 0,
          "cover_4e: the house with people gets 50 at +0x4e and the flag's low byte (0x100: 0, 1: 1) at +0x84; the "
          "highest level value (column 0x12 of level 4: 77) is left; no row: 0 and the highest value 0");
}

void LowerCases()
{
    SmallTown();
    DwordAt(kLitCosts + (9 + 0x79 * 10) * 4) = 12;
    WordAt(B(7, 0x46)) = 1500;
    WordAt(B(7, 0x48)) = 5;
    WordAt(B(9, 0x46)) = 30;
    WordAt(B(9, 0x48)) = 30;
    DwordAt(kLitTerrain + Tile(3, 3) * 4) = 0x4000;
    WordAt(kLitDamage + Tile(3, 3) * 2) = 20;
    DwordAt(kLitTerrain + Tile(3, 4) * 4) = 0x0fff;
    WordAt(kLitDamage + Tile(3, 4) * 2) = 20;
    const int r = zr::FigureServiceReduceRisks(5, 5);
    Check(r == 1 && WordAt(B(7, 0x46)) == 1488 && WordAt(B(7, 0x48)) == 0 && WordAt(B(9, 0x46)) == 18 &&
              WordAt(B(9, 0x48)) == 18 && WordAt(B(8, 0x46)) == 0 && WordAt(kLitDamage + Tile(3, 3) * 2) == 8 &&
              WordAt(kLitDamage + Tile(3, 4) * 2) == 20 && DwordAt(kLitHigh46) == 1500 && DwordAt(kLitHigh48) == 1000 &&
              WalkIs(8, 8, 916 + 5 * 228),
          "reduce_risks with a cost of 12: 1500 and 5 become 1488 and 0, 30 becomes 18, the damage of the tile with "
          "terrain bit 0x4000 goes from 20 to 8 and the other tile's stays; the highest values 1500 and 1000; one "
          "house with people");
    SmallTown();
    DwordAt(kLitLevels + (0xf + 4 * 21) * 4) = 45;
    DwordAt(B(7, 0xf4)) = 50;
    DwordAt(B(9, 0xf4)) = 50;
    const int r2 = zr::FigureServiceReduceF4(5, 5, 10);
    Check(r2 == 8 && DwordAt(B(7, 0xf4)) == 45 && DwordAt(B(9, 0xf4)) == 50 && DwordAt(kLitHighF4) == 50,
          "reduce_f4 by 10: 50 becomes 40, raised to the level's 45; the empty house is passed by; the highest value "
          "50; eax is the row past the last (8)");
    DwordAt(B(7, 0xf4)) = 500;
    Check(zr::FigureServiceReduceF4(5, 5, 10) == 8 && DwordAt(B(7, 0xf4)) == 100 && DwordAt(kLitHighF4) == 500 &&
              zr::FigureServiceReduceF4(5, 400, 10) == 398 && DwordAt(kLitHighF4) == 0,
          "reduce_f4: 500 less 10 is cut to 100; with no row eax is the first row (398)");
}

void GoodsCases()
{
    SmallTown();
    WriteHandoutTable();
    DwordAt(kLitGoodsCount) = 5;
    const int goods[] = {1, 7, 15, 0, 23};
    for (int i = 0; i < 5; ++i) {
        DwordAt(kLitGoods + static_cast<DWORD>(i) * 4) = goods[i];
    }
    WordAt(B(7, 0x52)) = 1000; // the word before the stock: goods 0 and 23 read it
    Stock(7, 5, 0x54) = 3;
    Stock(7, 0, 0x54) = 40;
    Stock(7, 15, 0x54) = 200;
    Check(zr::BuildingGoodsTotal(7) == 3 + 40 + 200 + 1000 + 1000 && zr::BuildingGoodsTotal(8) == 0,
          "goods_total: goods 1, 7, 15 read slots 5, 0, 15; good 0 and good 23 read the word before the stock; a "
          "record with byte +5 0 gives 0");
    DwordAt(kLitGoodsCount) = 0;
    Check(zr::BuildingGoodsTotal(7) == 0, "goods_total: no goods in play gives 0");

    SmallTown();
    WriteHandoutTable();
    WordAt(B(7, 0x1c)) = 10;
    DwordAt(kLitGoodsCount) = 1;
    DwordAt(kLitGoods) = 7;
    Stock(20, 0, 0x56) = 100;
    GridAt(4, 4) = 0;
    const int r = zr::FigureMarketDistribute(20, 5, 5);
    Check(r == 1 && Stock(7, 0, 0x54) == 5 && Stock(20, 0, 0x56) == 95 && WalkIs(8, 8, 916 + 5 * 228),
          "market_distribute: a house of 10 people takes 5 of good 7 (half its people; slot 0) from the market's 100; "
          "the level table gives 0 for every other good, so nothing else moves; 1 house");
    // The empty house of type 9: 20 of the food (up to 80), 10 of the first two goods asked for without the table,
    // doubled for the type, twice that wanted; the market has 6 of the first (slot 10) and none of the second.
    SmallTown();
    WriteHandoutTable();
    GridAt(5, 5) = 0;
    DwordAt(kLitGoodsCount) = 1;
    DwordAt(kLitGoods) = 7;
    Stock(20, 0, 0x56) = 100;
    Stock(20, 10, 0x56) = 6;
    const int r2 = zr::FigureMarketDistribute(20, 5, 5);
    Check(r2 == 1 && Stock(9, 0, 0x54) == 20 && Stock(20, 0, 0x56) == 80 && Stock(9, 10, 0x54) == 6 &&
              Stock(20, 10, 0x56) == 0 && Stock(20, 2, 0x9e) == 10 && Stock(20, 1, 0x9e) == 10 && Stock(20, 3, 0x9e) == 0,
          "market_distribute: an empty house of type 9 takes 20 of the food and all 6 of the first good (it wants "
          "20); the market's words for the first two goods are set to 10");
}

void TrailCases()
{
    ClearData();
    u32 *mark = reinterpret_cast<u32 *>(Mem(kLitMarks + 5 * 4));
    const int r = zr::FigureTrailMark(2, 5);
    const bool first = r == 0x70 && *mark == 0x70u;
    *mark = 0x12345600u | 0x30u;
    const int r2 = zr::FigureTrailMark(2, 5);
    const bool second = r2 == 0x12345630 && *mark == 0x12345630u;
    const int r3 = zr::FigureTrailMark(-1, 5);
    Check(first && second && r3 == -1 && *mark == 0x12345630u,
          "trail_mark: group 2 of an empty mark puts 7 << 4 in (the bit above the group's two is set too) and returns "
          "it; with the two bits already 3 the mark stays and is returned; a group below 0 does nothing and is returned");
}

// The cases the review asked for by hand (the random towns reach them too, against the model only).
void MoreCases()
{
    // Each good on its own: the slot it reads (the word 100 + slot; 99 is the word before the stock), by the jump
    // table's 22 entries, and 0, 23 and a number below 0.
    SmallTown();
    for (int slot = -1; slot <= 19; ++slot) {
        Stock(7, slot, 0x54) = static_cast<s16>(100 + slot);
    }
    static const int kWant[23] = {105, 106, 104, 103, 102, 101, 100, 107, 99, 99, 99, 99,
                                  99,  110, 115, 99,  99,  111, 99,  109, 108, 119, 99};
    bool each = true;
    DwordAt(kLitGoodsCount) = 1;
    for (int good = 1; good <= 23; ++good) {
        DwordAt(kLitGoods) = good;
        each = each && zr::BuildingGoodsTotal(7) == kWant[good - 1];
    }
    DwordAt(kLitGoods) = 0;
    each = each && zr::BuildingGoodsTotal(7) == 99;
    DwordAt(kLitGoods) = -5;
    each = each && zr::BuildingGoodsTotal(7) == 99;
    Check(each, "goods_total: each good 1 .. 22 reads its slot (5 6 4 3 2 1 0 7, then 10 for 14, 15 for 15, 11 for 18, "
                "9 for 20, 8 for 21, 19 for 22, the word before the stock for the others, for 0, 23 and -5)");

    // The handout's food, each good on its own: goods 1 .. 8 move 5 from the market's slot to the house's same slot;
    // goods 9 .. 22 move nothing.
    static const int kFoodSlot[8] = {5, 6, 4, 3, 2, 1, 0, 7};
    bool food = true;
    for (int good = 1; good <= 22; ++good) {
        SmallTown();
        WriteHandoutTable();
        WordAt(B(7, 0x1c)) = 10;
        GridAt(4, 4) = 0;
        DwordAt(kLitGoodsCount) = 1;
        DwordAt(kLitGoods) = good;
        for (int slot = -1; slot <= 19; ++slot) {
            Stock(20, slot, 0x56) = 100;
        }
        const std::vector<u8> before = Save();
        food = food && zr::FigureMarketDistribute(20, 5, 5) == 1;
        for (int slot = 0; slot <= 19; ++slot) {
            const bool moved = good <= 8 && kFoodSlot[good - 1] == slot;
            food = food && Stock(7, slot, 0x54) == (moved ? 5 : 0) && Stock(20, slot, 0x56) == (moved ? 95 : 100);
        }
        (void)before;
    }
    Check(food, "market_distribute: of the goods in play only 1 .. 8 are handed out as food, each from and to its "
                "own slot (5 6 4 3 2 1 0 7)");

    // The fourth good: the level's column 12 (5), four times for byte +3 above 1 (20), twice that wanted (40), under
    // column 13 of the house's own level (50), less the 20 it has; the market's 2,550 are 25 units of 100, 20 move.
    SmallTown();
    WriteHandoutTable();
    WordAt(B(7, 0x1c)) = 10;
    WordAt(B(7, 0x12)) = 3;
    ByteAt(B(7, 3)) = 2;
    GridAt(4, 4) = 0;
    DwordAt(kLitLevels + (0xc + 4 * 21) * 4) = 5;
    DwordAt(kLitLevels + (0xd + 3 * 21) * 4) = 50;
    Stock(7, 0xb, 0x54) = 20;
    Stock(20, 0xb, 0x56) = 2550;
    const int r4 = zr::FigureMarketDistribute(20, 5, 5);
    Check(r4 == 1 && Stock(7, 0xb, 0x54) == 40 && Stock(20, 0xb, 0x56) == 550 && Stock(20, 0, 0x9e) == 10 &&
              Stock(20, 4, 0x9e) == 0,
          "market_distribute: the fourth good in units of 100: 5 four times for byte +3, wanted 40 (under the level's "
          "50), less the 20 held, 20 moved for 2,000 of the market's 2,550");

    // The cap of the fourth good: 30 four times (120), wanted 240, cut to the level's 50, less 20 held: 30 wanted,
    // but the market's 2,550 are only 25 units of 100.
    SmallTown();
    WriteHandoutTable();
    WordAt(B(7, 0x1c)) = 10;
    WordAt(B(7, 0x12)) = 3;
    ByteAt(B(7, 3)) = 2;
    GridAt(4, 4) = 0;
    DwordAt(kLitLevels + (0xc + 4 * 21) * 4) = 30;
    DwordAt(kLitLevels + (0xd + 3 * 21) * 4) = 50;
    Stock(7, 0xb, 0x54) = 20;
    Stock(20, 0xb, 0x56) = 2550;
    Check(zr::FigureMarketDistribute(20, 5, 5) == 1 && Stock(7, 0xb, 0x54) == 45 && Stock(20, 0xb, 0x56) == 50,
          "market_distribute: the fourth good's cap: wanted 240, cut to the level's 50, less the 20 held, and only 25 "
          "units of 100 in the market: 25 moved");

    // The fifth good: record 5, or record 6 when science_names says so (given other values here: slot 12, the
    // market's word 0, column 5).
    for (int on = 0; on < 2; ++on) {
        SmallTown();
        WriteHandoutTable(true);
        WordAt(B(7, 0x1c)) = 10;
        WordAt(B(7, 0x12)) = 3;
        GridAt(4, 4) = 0;
        DwordAt(kLitScienceMode) = on;
        WordAt(kLitScienceWord) = 1;
        DwordAt(kLitLevels + (5 + 4 * 21) * 4) = 3;
        DwordAt(kLitLevels + (6 + 3 * 21) * 4) = 4;
        Stock(20, 0xc, 0x56) = 1000;
        Stock(20, 0xf, 0x56) = 1000;
        const int r5 = zr::FigureMarketDistribute(20, 5, 5);
        const bool six = Stock(7, 0xc, 0x54) == 4 && Stock(20, 0xc, 0x56) == 600 && Stock(20, 0, 0x9e) == 10 &&
                         Stock(20, 0xf, 0x56) == 1000;
        const bool five = Stock(7, 0xc, 0x54) == 0 && Stock(20, 0xc, 0x56) == 1000 && Stock(20, 0, 0x9e) == 0 &&
                          Stock(20, 0xf, 0x56) == 1000 && Stock(20, 4, 0x9e) == 0;
        Check(r5 == 1 && (on ? six : five),
              on ? "market_distribute: with science_names on the fifth good uses record 6 (slot 12: wanted 6, cut to "
                   "4, 4 units of 100 moved)"
                 : "market_distribute: with science_names off the fifth good uses record 5 (its column gives 0: "
                   "nothing moves, the market's word is not set)");
    }

    // The market is the house itself: its food slot 0 as a market (+0x56) is its own slot 1 as a house.
    SmallTown();
    WriteHandoutTable();
    WordAt(B(7, 0x1c)) = 10;
    GridAt(4, 4) = 0;
    DwordAt(kLitGoodsCount) = 1;
    DwordAt(kLitGoods) = 7;
    WordAt(B(7, 0x56)) = 50;
    Check(zr::FigureMarketDistribute(7, 5, 5) == 1 && WordAt(B(7, 0x54)) == 5 && WordAt(B(7, 0x56)) == 45,
          "market_distribute: a house that is its own market moves 5 from its +0x56 word to its +0x54 word");

    // A part of a building: the main building's words are lowered, the part's are not; a cost above 16 bits takes
    // its low word (0x10005: 5), and a word goes through -32768 (0x8003 less 5 is 0x7ffe, not below 0).
    SmallTown();
    GridAt(5, 5) = 30;
    WordAt(B(30, 0x38)) = 31;
    WordAt(B(30, 0x46)) = 40;
    WordAt(B(31, 0x46)) = 40;
    WordAt(B(31, 0x48)) = static_cast<s16>(0x8003);
    GridAt(6, 5) = 0;
    GridAt(4, 4) = 0;
    GridAt(7, 7) = 0;
    DwordAt(kLitCosts + (9 + 0x79 * 10) * 4) = 0x10005;
    const int rr = zr::FigureServiceReduceRisks(5, 5);
    Check(rr == 0 && WordAt(B(30, 0x46)) == 40 && WordAt(B(31, 0x46)) == 35 && WordAt(B(31, 0x48)) == 0x7ffe &&
              DwordAt(kLitHigh46) == 1000 && DwordAt(kLitHigh48) == 1000,
          "reduce_risks: a part's main building is the one lowered; the cost's low 16 bits are taken off; -32765 "
          "less 5 wraps to 32766 and stays");

    // A level value below 0 is not above the highest (signed): the highest stays 0.
    SmallTown();
    DwordAt(kLitLevels + (0x12 + 4 * 21) * 4) = -9;
    Check(zr::FigureServiceCover4e(5, 5, 1) == 1 && DwordAt(kLitHighTax) == 0,
          "cover_4e: a level value of -9 does not replace the highest value 0 (a signed comparison)");

    // A building number below 0 on a tile: reduce_f4 goes on with it (the record before the array), the others pass
    // it by.
    SmallTown();
    GridAt(5, 5) = -2;
    ByteAt(B(-2, 5)) = 1;
    WordAt(B(-2, 0x1c)) = 4;
    DwordAt(B(-2, 0xf4)) = 60;
    const int rn = zr::FigureServiceReduceF4(5, 5, 10);
    const bool lowered = rn == 8 && DwordAt(B(-2, 0xf4)) == 50 && DwordAt(kLitHighF4) == 60;
    Check(lowered && zr::FigureServiceCover77(5, 5) == 0 && ByteAt(B(-2, 0x77)) == 0 &&
              zr::FigureServiceCover6c(5, 5) == 2 && ByteAt(B(-2, 0x6c)) == 0 && zr::FigureServiceCover4e(5, 5, 1) == 0 &&
              zr::FigureMarketDistribute(20, 5, 5) == 1 && zr::FigureServiceReduceRisks(5, 5) == 0,
          "building -2 on a tile: reduce_f4 lowers its +0xf4 (60 to 50, the highest 60); the coverage functions, "
          "the handout and reduce_risks pass it by (they find the two other buildings and the empty house)");

    // The map's start offset is read, not taken as 229: the same town 100 tiles further on.
    SmallTown();
    DwordAt(kLitStart) = 329;
    WordAt(kLitGrid + (Tile(5, 5) + 100) * 2) = 9; // the empty house of type 9, where building 7 would be
    Check(zr::FigureServiceCover6c(5, 5) == 1 && ByteAt(B(9, 0x6c)) == 0x60 && ByteAt(B(7, 0x6c)) == 0 &&
              WalkIs(8, 8, 1016 + 5 * 228),
          "cover_6c with the map's start at 329: the tiles are read 100 further on");

    // Far coordinates, where x + 2 or y + 2 wraps around: no column (the rows are still walked: the offset moves by
    // the first column less the last plus 227 a row), or no row.
    SmallTown();
    const int edge = 0x7fffffff;
    const int r7 = zr::FigureServiceCover6c(edge, 5);
    const u32 firstTile = 229u + 3u * 228u + 0x7ffffffdu;
    const bool noColumn = r7 == 0 && DwordAt(kLitWalkY) == 8 && DwordAt(kLitWalkX) == 0x7ffffffd &&
                          static_cast<u32>(DwordAt(kLitWalkOffset)) == firstTile + 5u * 223u;
    const int r8 = zr::FigureServiceReduceF4(5, edge, 1);
    Check(noColumn && r8 == 0x7ffffffd && DwordAt(kLitWalkY) == 0x7ffffffd && zr::FigureServiceCover4e(edge, edge, 1) == 0 &&
              zr::FigureMarketDistribute(20, edge, 5) == 0 && zr::FigureServiceReduceRisks(-edge, 5) == 0,
          "x or y at 0x7fffffff (x + 2, y + 2 wrap below 0): no column or no row, nothing read, the walk's values "
          "as the 32-bit arithmetic gives them");

    // The mark: an index below 0 (the dword before the marks), and groups whose doubled number is 32 or more (the
    // shift takes its low five bits: 16 is a shift of 0, 17 of 2, 0x40000000 of 0).
    ClearData();
    u32 *before = reinterpret_cast<u32 *>(Mem(kLitMarks - 4));
    *before = 0;
    const int m1 = zr::FigureTrailMark(1, -1);
    const bool belowZero = m1 == 0x1c && *before == 0x1cu;
    u32 *mark = reinterpret_cast<u32 *>(Mem(kLitMarks + 9 * 4));
    const int m2 = zr::FigureTrailMark(16, 9);
    const bool sixteen = m2 == 7 && *mark == 7u;
    const int m3 = zr::FigureTrailMark(17, 9);
    const bool seventeen = m3 == 0x1c && *mark == 0x1fu;
    const int m4 = zr::FigureTrailMark(0x40000000, 9);
    Check(belowZero && sixteen && seventeen && m4 == 0x1f && *mark == 0x1fu,
          "trail_mark: index -1 writes the dword before the marks; group 16 shifts by 0, 17 by 2, 0x40000000 by 0 "
          "(its two bits are 3 by then: the mark is returned)");
    *before = 0;
}

// --- random small towns

std::mt19937 g_rng(0x6a09e667u);
int Rnd(int lo, int hi)
{
    return static_cast<int>(lo + static_cast<int>(g_rng() % static_cast<u32>(hi - lo + 1)));
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

// wild: building numbers below 0 on some tiles (outside what the declared memory holds for).
void RandomTown(bool wild)
{
    ClearData();
    WriteHandoutTable(Rnd(0, 1) != 0);
    SetMap(Rnd(0, 3) ? 226 : Pick({1, 2, 3, 5, 8, 0, -1}), Rnd(0, 7) ? Rnd(1, 8) : Pick({0, -2}),
           Pick({229, 229, 0, 1, 457}));
    for (int id = -3; id < 300; ++id) {
        ByteAt(B(id, 3)) = static_cast<u8>(Pick({0, 1, 2, 3}));
        ByteAt(B(id, 5)) = static_cast<u8>(Rnd(0, 4) ? 1 : 0);
        WordAt(B(id, 0x10)) = static_cast<s16>(Pick({0, 8, 9, 0xc, 0xe, 0xf, 0x7d, 0x10, 0x10, 0x79}));
        WordAt(B(id, 0x12)) = static_cast<s16>(Pick({0, 1, 5, 6, 0xb, 0xc, 0xd, Rnd(0, 20)}));
        WordAt(B(id, 0x1c)) = static_cast<s16>(Pick({0, 0, 1, 2, 3, 9, Rnd(1, 90), -1, -8}));
        WordAt(B(id, 0x38)) = static_cast<s16>(Rnd(0, 5) ? 0 : Rnd(0, 299));
        WordAt(B(id, 0x46)) = static_cast<s16>(Pick({0, 3, Rnd(0, 60), 999, 1000, 1001, Rnd(900, 1300), -5, 32767, -32768, -32760}));
        WordAt(B(id, 0x48)) = static_cast<s16>(Pick({0, 3, Rnd(0, 60), 999, 1000, 1001, Rnd(900, 1300), -5, 32767, -32768, -32760}));
        for (DWORD at = 0x52; at <= 0x7c; at += 2) {
            WordAt(B(id, at)) = static_cast<s16>(Pick({0, 0, 1, 2, Rnd(0, 30), Rnd(0, 400), Rnd(100, 3000), -1, -40, 32767, 32760, -32768}));
        }
        DwordAt(B(id, 0xf4)) = Pick({0, Rnd(0, 100), 100, 101, Rnd(90, 130), Rnd(-30, 30), 100000});
    }
    for (int t = 0; t < 0x1000; ++t) {
        WordAt(kLitGrid + static_cast<DWORD>(t) * 2) =
            static_cast<s16>(Rnd(0, 2) ? 0 : (wild && Rnd(0, 9) == 0 ? Rnd(-3, -1) : Rnd(1, 299)));
        WordAt(kLitDamage + static_cast<DWORD>(t) * 2) = static_cast<s16>(Pick({0, 1, Rnd(0, 50), 999, 1001, Rnd(900, 1300), -7}));
        DwordAt(kLitTerrain + static_cast<DWORD>(t) * 4) = static_cast<s32>(g_rng() & (Rnd(0, 1) ? 0xffffffffu : ~0x4000u));
        DwordAt(kLitMarks + static_cast<DWORD>(t) * 4) = static_cast<s32>(Rnd(0, 3) ? g_rng() : (Rnd(0, 1) ? 0u : 0xffffffffu));
    }
    DwordAt(kLitGoodsCount) = Rnd(0, 5) ? Rnd(1, 24) : Pick({0, -1});
    for (int i = 0; i < 32; ++i) {
        DwordAt(kLitGoods + static_cast<DWORD>(i) * 4) = Rnd(0, 5) ? (Rnd(0, 1) ? Rnd(1, 22) : Rnd(1, 8)) : Pick({0, -1, -7, 23, 100});
    }
    for (int level = 0; level < 42; ++level) {
        for (int c = 0; c < 21; ++c) {
            DwordAt(kLitLevels + static_cast<DWORD>(level * 21 + c) * 4) =
                Pick({0, 0, 1, 2, Rnd(0, 12), Rnd(0, 120), Rnd(50, 400), -1, -50, 40000});
        }
    }
    DwordAt(kLitCosts + (9 + 0x79 * 10) * 4) = Pick({0, 1, 2, 5, Rnd(0, 40), Rnd(0, 1200), -3, 70000, 0x10005, 40000});
    DwordAt(kLitScienceMode) = Rnd(0, 2) ? 1 : 0;
    WordAt(kLitScienceWord) = static_cast<s16>(Rnd(0, 2) ? 1 : 0);
}

void RandomCases()
{
    for (int town = 0; town < 400; ++town) {
        const bool wild = town % 4 == 3;
        RandomTown(wild);
        const int w = DwordAt(kLitWidth), h = DwordAt(kLitHeight);
        for (int i = 0; i < 12; ++i) {
            const int x = Rnd(0, 3) ? Rnd(-4, (w > 0 ? w : 0) + 4) : Rnd(-4, 12);
            const int y = Rnd(-4, (h > 0 ? h : 0) + 4);
            for (int fi = 0; fi < kFns; ++fi) {
                const Fn f = static_cast<Fn>(fi);
                switch (f) {
                case Fn::kCover4e: Against(f, x, y, Pick({0, 1, 0x100, 0xff, 0x7f00})); break;
                case Fn::kF4: Against(f, x, y, Pick({0, 1, 5, Rnd(0, 40), Rnd(-20, 200)}), !wild); break;
                case Fn::kTotal: Against(f, Rnd(0, 299), 0, 0); break;
                case Fn::kMarket: Against(f, Rnd(0, 299), x, y); break;
                case Fn::kTrail: Against(f, Rnd(0, 9) ? Rnd(0, 7) : Pick({-1, 15, 16, 31, 40}), Rnd(0, 0xfff), 0); break;
                default: Against(f, x, y, 0); break;
                }
            }
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "random small towns: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared == 400L * 12 * kFns, line);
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
    WriteJump(kLitMain, reinterpret_cast<const void *>(&JMain));
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitModel, reinterpret_cast<const void *>(&FakeModel));
    WriteJump(kLitScience, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kLitTotal, reinterpret_cast<const void *>(&JTotal));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    // The registrations, as the disassembly gives them.
    struct R {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        int args;
        ri::Kind kind;
        int marks;
    };
    const R regs[] = {
        {&zr::kFigureServiceCover6c, "figure_service_cover_6c", 0x4a60e0, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 28},
        {&zr::kFigureServiceCover6d, "figure_service_cover_6d", 0x4a6210, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 28},
        {&zr::kFigureServiceCover6f, "figure_service_cover_6f", 0x4a6340, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 28},
        {&zr::kFigureServiceCover71, "figure_service_cover_71", 0x4a6470, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 28},
        {&zr::kFigureServiceCover77, "figure_service_cover_77", 0x4a65a0, {0x51, 0x8b, 0x4c, 0x24, 0x0c, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 22},
        {&zr::kFigureServiceCover78, "figure_service_cover_78", 0x4a66b0, {0x51, 0x8b, 0x4c, 0x24, 0x0c, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 22},
        {&zr::kFigureServiceCover4e, "figure_service_cover_4e", 0x4a67c0, {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x53, 0x55, 0x56}, 3, ri::Kind::kStateful, 24},
        {&zr::kFigureServiceReduceRisks, "figure_service_reduce_risks", 0x4a5d90, {0x51, 0x8b, 0x4c, 0x24, 0x0c, 0x53, 0x55, 0x56}, 2, ri::Kind::kStateful, 36},
        {&zr::kFigureServiceReduceF4, "figure_service_reduce_f4", 0x4a5f70, {0x8b, 0x44, 0x24, 0x08, 0x53, 0x55, 0x57, 0x8b}, 3, ri::Kind::kStateful, 28},
        {&zr::kBuildingGoodsTotal, "building_goods_total", 0x4ff7b0, {0x8b, 0x54, 0x24, 0x04, 0x56, 0x33, 0xc0, 0x8d}, 1, ri::Kind::kPure, 23},
        {&zr::kFigureMarketDistribute, "figure_market_distribute", 0x40d160, {0x83, 0xec, 0x24, 0x8b, 0x44, 0x24, 0x30, 0x53}, 3, ri::Kind::kStateful, 106},
        {&zr::kFigureTrailMark, "figure_trail_mark", 0x4a3100, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x85, 0xc0, 0x7c}, 2, ri::Kind::kStateful, 4},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.kind == ri::Kind::kPure ? "pure" : "stateful", x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == ri::Conv::kCdecl &&
                  x.r->convention.args == x.args && x.r->impl.kind == x.kind && x.r->compare.mask == 0xffffffffu &&
                  x.r->branches.count == x.marks,
              line);
    }
    const auto region = [](const ri::Replaced &r, int k, DWORD a, DWORD size, DWORD stride, DWORD count) {
        return k < r.impl.writeCount && r.impl.writes[k].address == a && r.impl.writes[k].size == size &&
               r.impl.writes[k].stride == stride && r.impl.writes[k].count == count;
    };
    // The walk's three dwords close every walking function's list.
    const auto walkAt = [&](const ri::Replaced &r, int k) {
        return r.impl.writeCount == k + 2 && region(r, k, kLitWalkY, 8, 8, 1) && region(r, k + 1, kLitWalkOffset, 4, 4, 1);
    };
    bool regions = true;
    const std::pair<const ri::Replaced *, DWORD> covers[] = {
        {&zr::kFigureServiceCover6c, 0x6c}, {&zr::kFigureServiceCover6d, 0x6d}, {&zr::kFigureServiceCover6f, 0x6f},
        {&zr::kFigureServiceCover71, 0x71}, {&zr::kFigureServiceCover77, 0x77}, {&zr::kFigureServiceCover78, 0x78}};
    for (const auto &c : covers) {
        regions = regions && region(*c.first, 0, kLitBuildings + c.second, 1, kLitSize, kLitCount) && walkAt(*c.first, 1);
    }
    const ri::Replaced &tax = zr::kFigureServiceCover4e, &risks = zr::kFigureServiceReduceRisks,
                       &f4 = zr::kFigureServiceReduceF4, &market = zr::kFigureMarketDistribute;
    regions = regions && region(tax, 0, kLitBuildings + 0x4e, 1, kLitSize, kLitCount) &&
              region(tax, 1, kLitBuildings + 0x84, 1, kLitSize, kLitCount) && region(tax, 2, kLitHighTax, 4, 4, 1) &&
              walkAt(tax, 3);
    regions = regions && region(risks, 0, kLitBuildings + 0x46, 4, kLitSize, kLitCount) &&
              region(risks, 1, kLitDamage, 228 * 228 * 2, 228 * 228 * 2, 1) && region(risks, 2, kLitHigh46, 8, 8, 1) &&
              walkAt(risks, 3);
    regions = regions && region(f4, 0, kLitBuildings + 0xf4, 4, kLitSize, kLitCount) &&
              region(f4, 1, kLitHighF4, 4, 4, 1) && walkAt(f4, 2);
    regions = regions && region(market, 0, kLitBuildings + 0x54, 0x22, kLitSize, kLitCount) &&
              region(market, 1, kLitBuildings + 0x9e, 10, kLitSize, kLitCount) && walkAt(market, 2);
    regions = regions && zr::kFigureTrailMark.impl.writeCount == 1 &&
              region(zr::kFigureTrailMark, 0, kLitMarks, 228 * 228 * 4, 228 * 228 * 4, 1) &&
              zr::kBuildingGoodsTotal.impl.writeCount == 0;
    Check(regions, "registrations: each coverage function writes its byte of the 4,000 records; cover_4e +0x4e, +0x84 "
                   "and 0xb51544; reduce_risks +0x46 .. +0x49, the damage grid and 0xb5153c + 8; reduce_f4 +0xf4 and "
                   "0xb51538; the handout +0x54 .. +0x75 and +0x9e .. +0xa7; the walks 0xf13940 + 8 and 0xda2418; "
                   "the mark its grid; the food total nothing");
    const auto calls = [](const ri::Replaced &r, std::initializer_list<std::pair<const void *, bool>> want) {
        if (r.calls.count != static_cast<int>(want.size())) {
            return false;
        }
        int k = 0;
        for (const auto &w : want) {
            const ri::Callee &c = r.calls.list[k++];
            if (w.second ? (c.kind != ri::CalleeKind::kOurs || c.replaced != w.first)
                         : (c.kind != ri::CalleeKind::kTwice || c.site != w.first)) {
                return false;
            }
        }
        return true;
    };
    Check(calls(tax, {{&zr::kHouseModelValueSite, false}}) &&
              calls(risks, {{&zr::kBuildingMain, true}, {&zr::kBuildingCostSite, false}}) &&
              calls(f4, {{&zr::kHouseModelValueSite, false}}) &&
              calls(market, {{&zr::kBuildingGoodsTotal, true}, {&zr::kHouseModelValueSite, false}, {&zr::kScienceNamesSite, false}}) &&
              zr::kFigureServiceCover6c.calls.count == 0 && zr::kFigureServiceCover77.calls.count == 0 &&
              zr::kBuildingGoodsTotal.calls.count == 0 && zr::kFigureTrailMark.calls.count == 0,
          "registrations: the callees (replaced: building_main, the food total; run twice: building_cost, "
          "house_model_value, science_names); the coverage leaves, the food total and the mark call nothing");
    const BYTE modelBytes[8] = {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x8b, 0xc6, 0x83};
    const BYTE scienceBytes[8] = {0x8b, 0x0d, 0xe0, 0xa4, 0x6a, 0x00, 0xb8, 0x01};
    Check(zr::kHouseModelValueSite.address == kLitModel && std::memcmp(zr::kHouseModelValueSite.expect, modelBytes, 8) == 0 &&
              zr::kScienceNamesSite.address == kLitScience &&
              std::memcmp(zr::kScienceNamesSite.expect, scienceBytes, 8) == 0 && zr::kBuildingCostSite.address == kLitCost,
          "sites: house_model_value 0x433d80, science_names 0x4200f0, building_cost 0x433d50");
    Check(zr::kMapWidth == kLitWidth && zr::kMapHeight == kLitHeight && zr::kBuildingGrid == kLitGrid &&
              zr::kDamageGrid == kLitDamage && zr::kWalkY == kLitWalkY && zr::kWalkX == kLitWalkX &&
              zr::kWalkOffset == kLitWalkOffset && zr::kHighestF4 == kLitHighF4 && zr::kHighestRisk46 == kLitHigh46 &&
              zr::kHighestRisk48 == kLitHigh48 && zr::kHighestTaxValue == kLitHighTax && zr::kGoodsCount == kLitGoodsCount &&
              zr::kGoodsList == kLitGoods && zr::kHandoutTable == kLitHandout && zr::kHandoutRecord == 0x34 &&
              zr::kTrailMarks == kLitMarks && zr::kBuildingByte3 == 3 && zr::kBuildingByte5 == 5 &&
              zr::kBuildingPeople == 0x1c && zr::kBuildingStock54 == 0x54 && zr::kBuildingStock56 == 0x56 &&
              zr::kBuildingWords9e == 0x9e && zr::kBuildingValueF4 == 0xf4 && zr::kBuildingByte84 == 0x84,
          "constants: the implementation's addresses and fields are the disassembly's");

    CoverCases();
    LowerCases();
    GoodsCases();
    TrailCases();
    MoreCases();
    for (auto &t : g_marks) { // the hand-written cases ran without the totals; only the random ones count the marks
        t.clear();
    }
    RandomCases();

    for (int fi = 0; fi < kFns; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char line[600];
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks[fi], r.branches.count, &none).c_str());
        Check(none, line);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
