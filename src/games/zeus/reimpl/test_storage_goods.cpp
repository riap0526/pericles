// Offline test of games/zeus/reimpl/storage_goods: the storage buildings' goods (putting loads in, the "does it take
// more" query, the two stock ledger functions, taking loads out) against what the disassembly of Zeus.exe 2.1.4.0 says
// they do, on a copy of the game's address range (core::site::g_imageShift) with fake callees (no game, no DLL).
//
// The copy is one block of executable memory from below building_cost (0x433d50) to past the building array's
// reach, so that our code's calls through the game's addresses reach a jump the test writes there. Every callee is
// recorded (which, and its arguments, in order). The replaced ones (building_main, building_storage_amount, and the
// unit's own query and ledgers when another of the unit calls them) jump to our implementations with their branch
// marks not counted for the caller; the originals (building_cost, storage_space_image, storage_counts_in_stock) are
// fakes: the cost returns a fixed value, the image writes a value made from its arguments into the tile image cache,
// the stock test follows its disassembly and puts other bits above al. The test places its data at addresses it writes
// as literals (not the implementation's constants).
//
// Hand-written cases with the result and the memory as literals; random storage buildings (chains of spaces, goods,
// loads around 0, 399, 400 and 401, the settings' states and limits) against a model written a second way, which calls
// the same callees: the result, the callees' calls (order and arguments) and the memory must be the same, and every
// byte that changed must be one the registration declares. Every branch mark reached. This checks our code against our
// reading of the original; that it is the same as the original is shown by the offline comparison with the exe's own
// code and in the game (the comparison and the range audit of core/reimpl).
#include "games/zeus/reimpl/storage_goods.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"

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
constexpr DWORD kLitMapOffset = 0x0c, kLitType = 0x10, kLitResource = 0x12, kLitPrev = 0x38, kLitNext = 0x3a,
                kLitLoads = 0x3c, kLitWord40 = 0x40, kLitWord4a = 0x4a, kLitRecord = 0xd1;
constexpr DWORD kLitStorages = 0x9214f8, kLitStorageSize = 0x10c;
constexpr DWORD kLitState = 0x921502, kLitStateWide = 0x9215bc, kLitLimit = 0x92152c;
constexpr DWORD kLitOther = 0xfe9844, kLitStore = 0xfeb2ac, kLitGranary = 0xfeb33c;
constexpr DWORD kLitCache = 0xd4cfc8, kLitCacheSize = 228 * 228 * 4;
constexpr DWORD kLitMain = 0x49b920, kLitAmount = 0x48afa0, kLitCost = 0x433d50, kLitImage = 0x4898c0,
                kLitCounts = 0x488bc0, kLitRefuses = 0x4894e0, kLitStockAdd = 0x488a80, kLitStockRemove = 0x488b20;

// The copy of the game's range: from below building_cost to past every building number a signed word can give.
constexpr DWORD kLow = 0x433000;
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
u16 &WordAt(DWORD a)
{
    return *reinterpret_cast<u16 *>(Mem(a));
}
s32 &DwordAt(DWORD a)
{
    return *reinterpret_cast<s32 *>(Mem(a));
}
DWORD At(int building, DWORD field)
{
    return static_cast<DWORD>(kLitBuildings + static_cast<u32>(building) * kLitSize + field);
}
s32 Type(int b)
{
    return static_cast<s16>(WordAt(At(b, kLitType)));
}
s32 Next(int b)
{
    return static_cast<s16>(WordAt(At(b, kLitNext)));
}

// --- the callees: every call recorded, in order

struct Call {
    char what; // m main, a amount, c cost, i image, s counts, r refuses, + stock add, - stock remove
    int x, y, z;
    bool operator==(const Call &o) const
    {
        return what == o.what && x == o.x && y == o.y && z == o.z;
    }
};
std::vector<Call> g_calls;

std::string Calls(const std::vector<Call> &v)
{
    std::string s;
    for (const Call &c : v) {
        s += " ";
        s += c.what;
        s += "(" + std::to_string(c.x) + "," + std::to_string(c.y) + "," + std::to_string(c.z) + ")";
    }
    return s;
}

// Our implementation of a callee, its marks not counted for the caller.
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
    g_calls.push_back({'m', b, 0, 0});
    return Quiet([&] { return zr::BuildingMain(b); });
}
int __cdecl JAmount(int b, int g)
{
    g_calls.push_back({'a', b, g, 0});
    return Quiet([&] { return zr::BuildingStorageAmount(b, g); });
}
// When set, the query answers "takes" (al 0) whenever it is asked with 0 loads: a query that does not agree with the
// state byte putting in reads after it, the only way to reach the two sides of putting in that keep the capacity.
bool g_lyingQuery = false;
int __cdecl JRefuses(int b, int n, int g)
{
    g_calls.push_back({'r', b, n, g});
    const int r = Quiet([&] { return zr::StorageRefusesGoods(b, n, g); });
    return g_lyingQuery && n == 0 ? static_cast<int>(static_cast<u32>(r) & 0xffffff00u) : r;
}
int __cdecl JStockAdd(int g, int n, int b)
{
    g_calls.push_back({'+', g, n, b});
    return Quiet([&] { return zr::CityStockAdd(g, n, b); });
}
int __cdecl JStockRemove(int g, int n, int b)
{
    g_calls.push_back({'-', g, n, b});
    return Quiet([&] { return zr::CityStockRemove(g, n, b); });
}
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind, 0});
    return 0x7777;
}
// What the fake image writes into the tile's cache dword: made from its arguments, so a wrong space or call shows.
u32 ImageValue(int space, int tile)
{
    return 0x40000000u ^ (static_cast<u32>(space) << 8) ^ static_cast<u32>(tile);
}
int __cdecl FakeImage(int space, int tile, int write)
{
    g_calls.push_back({'i', space, tile, write});
    if (write) {
        DwordAt(kLitCache + static_cast<u32>(tile) * 4u) = static_cast<s32>(ImageValue(space, tile));
    }
    return 0x1234;
}
// 0x488bc0 as its disassembly reads: the record of the building (+0xd1), the type of the building or (0x3c) of its
// +0x3a; types 0x3d and 0x3e with the good's +0xc4 state 7 or 9 give al 0, all else 1. Other bits above al.
int __cdecl FakeCounts(int b, int g)
{
    g_calls.push_back({'s', b, g, 0});
    const u32 rec = ByteAt(At(b, kLitRecord));
    int t = b;
    if (Type(b) == 0x3c) {
        t = Next(b);
    }
    const u16 ty = WordAt(At(t, kLitType));
    u32 al = 1;
    if (ty == 0x3d || ty == 0x3e) {
        const u8 st = ByteAt(static_cast<DWORD>(static_cast<u32>(g) + rec * kLitStorageSize + kLitStateWide));
        al = (st == 7 || st == 9) ? 0 : 1;
    }
    return static_cast<int>(0x5a5a5a00u | al);
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// The unit's own functions jump to ours (a caller in the unit reaches them there) except the one a case calls.
void JumpsToOurs()
{
    WriteJump(kLitRefuses, reinterpret_cast<const void *>(&JRefuses));
    WriteJump(kLitStockAdd, reinterpret_cast<const void *>(&JStockAdd));
    WriteJump(kLitStockRemove, reinterpret_cast<const void *>(&JStockRemove));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
}

// --- the memory

// The parts the cases set and check. The hand-written cases: the storage and building records, the whole tile image
// cache, the ledgers. The random ones use buildings 0 .. 409, storage records 0 .. 19 and tiles 0 .. 1023 only, and
// check the parts that holds (the whole copy is checked once, after them).
struct Part {
    DWORD low, high;
};
constexpr Part kFullParts[] = {{0x921000, 0xa40000}, {kLitCache, kLitCache + kLitCacheSize}, {0xfe9000, 0xfec000}};
constexpr Part kSmallParts[] = {{0x921000, 0x956000}, {kLitCache, kLitCache + 4096}, {0xfe9000, 0xfec000}};
struct PartSet {
    const Part *begin_, *end_;
    const Part *begin() const
    {
        return begin_;
    }
    const Part *end() const
    {
        return end_;
    }
};
PartSet kParts{kFullParts, kFullParts + 3};
void UseParts(bool small)
{
    kParts = small ? PartSet{kSmallParts, kSmallParts + 3} : PartSet{kFullParts, kFullParts + 3};
}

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

// Every byte that differs between before and now (both Save()) lies in one of the registration's regions; the first
// address that does not, or 0.
DWORD OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &now, const ri::Replaced &reg, long *count)
{
    *count = 0;
    DWORD first = 0;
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
                ++*count;
                first = first ? first : a;
            }
        }
    }
    return first;
}

// The first address where two Save()s differ, or 0.
DWORD FirstDifference(const std::vector<u8> &a, const std::vector<u8> &b)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        const std::size_t n = p.high - p.low;
        if (std::memcmp(a.data() + at, b.data() + at, n) != 0) {
            for (std::size_t i = 0; i < n; ++i) {
                if (a[at + i] != b[at + i]) {
                    return static_cast<DWORD>(p.low + i);
                }
            }
        }
        at += n;
    }
    return 0;
}

// --- setting up a storage building

void SetBuilding(int b, s16 type, int record)
{
    WordAt(At(b, kLitType)) = static_cast<u16>(type);
    ByteAt(At(b, kLitRecord)) = static_cast<u8>(record);
}
// A chain of spaces after b: b's +0x3a is the first, each space's +0x3a the next; the last's +0x3a is end.
void SetChain(int b, const std::vector<int> &spaces, s16 end)
{
    int prev = b;
    for (int s : spaces) {
        WordAt(At(prev, kLitNext)) = static_cast<u16>(s);
        prev = s;
    }
    WordAt(At(prev, kLitNext)) = static_cast<u16>(end);
}
void SetSpace(int s, s16 good, s16 loads, int tile)
{
    WordAt(At(s, kLitResource)) = static_cast<u16>(good);
    WordAt(At(s, kLitLoads)) = static_cast<u16>(loads);
    DwordAt(At(s, kLitMapOffset)) = tile;
}
u8 &State(int record, int good)
{
    return ByteAt(static_cast<DWORD>(kLitStorages + static_cast<u32>(record) * kLitStorageSize + 0x0a + static_cast<u32>(good)));
}
u8 &StateWide(int record, int good)
{
    return ByteAt(static_cast<DWORD>(kLitStorages + static_cast<u32>(record) * kLitStorageSize + 0xc4 + static_cast<u32>(good)));
}
u16 &Limit(int record, int good)
{
    return WordAt(static_cast<DWORD>(kLitStorages + static_cast<u32>(record) * kLitStorageSize + 0x34 +
                                  2u * static_cast<u32>(good)));
}

// --- the model: a second reading of the disassembly, calling the same callees (so the order of the calls is the
// model's, not ours)

int ModelStock(int g, int n, int building, bool add)
{
    int m = JMain(building);
    if (Type(m) == 0x3c) {
        m = Next(m);
    }
    const bool counts = (static_cast<u32>(FakeCounts(m, g)) & 0xffu) != 0;
    const DWORD at = static_cast<DWORD>(static_cast<u32>(g) * 4u +
                                        (!counts ? kLitOther : (WordAt(At(m, kLitType)) == 0x3a ? kLitGranary : kLitStore)));
    const u32 v = add ? static_cast<u32>(DwordAt(at)) + static_cast<u32>(n) : static_cast<u32>(DwordAt(at)) - static_cast<u32>(n);
    DwordAt(at) = static_cast<s32>(v);
    return counts && WordAt(At(m, kLitType)) != 0x3a ? n : static_cast<int>(v);
}

int ModelRefuses(int b, int n, int g)
{
    const u32 rec = ByteAt(At(b, kLitRecord));
    const u16 ty = WordAt(At(b, kLitType));
    const bool wide = ty == 0x3d || ty == 0x3e;
    const u8 st = ByteAt(static_cast<DWORD>(static_cast<u32>(g) + rec * kLitStorageSize + (wide ? kLitStateWide : kLitState)));
    if (wide ? !(st == 5 || st == 7) : !(st == 0 || st == 2)) {
        return 1;
    }
    const s32 limit = static_cast<s16>(
        WordAt(static_cast<DWORD>(2u * static_cast<u32>(g) + rec * kLitStorageSize + kLitLimit)));
    const u32 sum = static_cast<u32>(JAmount(b, g)) + static_cast<u32>(n);
    const bool refuse = n != 0 ? static_cast<s32>(sum) > limit : static_cast<s32>(sum) >= limit;
    return static_cast<int>((sum & 0xffffff00u) | (refuse ? 1u : 0u));
}

int ModelAdd(int building, int g, int n)
{
    int m = JMain(building);
    if (Type(m) == 0x3c) {
        m = Next(m);
    }
    s32 w40;
    if (WordAt(At(m, kLitType)) == 0x3d) {
        const int part = static_cast<s16>(WordAt(At(m, kLitPrev)));
        w40 = static_cast<s16>(WordAt(At(part, kLitWord40)));
        FakeCost(Type(part), 5);
    }
    else {
        w40 = static_cast<s16>(WordAt(At(m, kLitWord40)));
    }
    if (w40 <= 0 || WordAt(At(m, kLitWord4a)) != 0) {
        return 0;
    }
    if ((static_cast<u32>(JRefuses(m, 0, g)) & 0xffu) != 0) {
        return 0;
    }
    const s32 t = Type(building);
    const u32 cap = t == 0x3a ? 3200u : (t > 0x3c && t <= 0x3e ? 6000u : 3200u);
    const u32 rec = ByteAt(At(m, kLitRecord));
    const u16 mt = WordAt(At(m, kLitType));
    const bool wide = mt == 0x3d || mt == 0x3e;
    const u8 st = ByteAt(static_cast<DWORD>(static_cast<u32>(g) + rec * kLitStorageSize + (wide ? kLitStateWide : kLitState)));
    const bool allow = wide ? (st == 5 || st == 7) : (st == 0 || st == 2);
    const u32 lim = allow ? static_cast<u32>(static_cast<s32>(static_cast<s16>(
                                WordAt(static_cast<DWORD>(2u * static_cast<u32>(g) + rec * kLitStorageSize + kLitLimit)))))
                          : cap;
    u32 count = static_cast<u32>(n);
    if ((static_cast<u32>(JRefuses(m, n, g)) & 0xffu) != 0) {
        count = lim - static_cast<u32>(JAmount(m, g));
    }
    if (static_cast<s32>(count) <= 0) {
        return static_cast<int>(count);
    }
    int from = building;
    for (u32 put = 0; put < count; ++put) {
        int at = JMain(from);
        if (Type(at) == 0x3c) {
            at = Next(at);
        }
        const int spaces = Type(at) > 0x3c && Type(at) <= 0x3e ? 15 : 8;
        int best = -1, space = 0, cur = at;
        for (int k = 0; k < spaces; ++k) {
            const int nx = Next(cur);
            if (nx <= 0) {
                return 0;
            }
            cur = nx;
            const s16 held = static_cast<s16>(WordAt(At(cur, kLitResource)));
            const s16 loads = static_cast<s16>(WordAt(At(cur, kLitLoads)));
            if ((held == 0 || held == g) && loads < 400 && loads > best) {
                best = loads;
                space = cur;
            }
        }
        if (space <= 0) {
            return 0;
        }
        JStockAdd(g, 1, m);
        WordAt(At(space, kLitResource)) = static_cast<u16>(g);
        WordAt(At(space, kLitLoads)) = static_cast<u16>(WordAt(At(space, kLitLoads)) + 1);
        FakeImage(space, DwordAt(At(space, kLitMapOffset)), 1);
        from = space;
    }
    return static_cast<int>(count);
}

int ModelRemove(int building, int g, int n)
{
    if (n <= 0) {
        return 0;
    }
    const u16 ty = WordAt(At(building, kLitType));
    if (ty != 0x3a && ty != 0x3d && ty != 0x3e) {
        return n;
    }
    s32 left = n;
    for (;;) {
        // Every search reads the building's type again (only a write that reaches the type word between two
        // searches, outside the domain, makes it differ from the entry's).
        int cur = building;
        if (WordAt(At(building, kLitType)) == 0x3c) {
            cur = Next(building);
        }
        const s32 t = Type(cur);
        const int spaces = t == 0x3a ? 8 : (t > 0x3c && t <= 0x3e ? 15 : 8);
        s32 fewest = 401;
        int space = 0;
        for (int k = 0; k < spaces; ++k) {
            cur = Next(cur); // a number of 0 or less is read as a building next time round
            if (cur <= 0) {
                continue;
            }
            const s16 loads = static_cast<s16>(WordAt(At(cur, kLitLoads)));
            if (static_cast<s16>(WordAt(At(cur, kLitResource))) == g && loads > 0 && (g != 0x13 || loads >= 400) &&
                loads < fewest) {
                fewest = loads;
                space = cur;
            }
        }
        if (space == 0) {
            return left;
        }
        const s32 loads = static_cast<s16>(WordAt(At(space, kLitLoads)));
        bool again = false;
        if (loads <= left) {
            JStockRemove(g, loads, space);
            left -= static_cast<s16>(WordAt(At(space, kLitLoads)));
            WordAt(At(space, kLitLoads)) = 0;
            WordAt(At(space, kLitResource)) = 0;
            again = left > 0;
        }
        else {
            JStockRemove(g, left, space);
            WordAt(At(space, kLitLoads)) = static_cast<u16>(WordAt(At(space, kLitLoads)) - static_cast<u16>(left));
            left = 0;
        }
        FakeImage(space, DwordAt(At(space, kLitMapOffset)), 1);
        if (!again) {
            return left;
        }
    }
}

// --- running a case: ours, then the model on the same state

enum class Fn { kAdd, kRefuses, kStockAdd, kStockRemove, kRemove };

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kAdd: return zr::kStorageAddGoods;
    case Fn::kRefuses: return zr::kStorageRefusesGoods;
    case Fn::kStockAdd: return zr::kCityStockAdd;
    case Fn::kStockRemove: return zr::kCityStockRemove;
    default: return zr::kStorageRemoveGoods;
    }
}

int Ours(Fn f, int a, int b, int c)
{
    switch (f) {
    case Fn::kAdd: return zr::StorageAddGoods(a, b, c);
    case Fn::kRefuses: return zr::StorageRefusesGoods(a, b, c);
    case Fn::kStockAdd: return zr::CityStockAdd(a, b, c);
    case Fn::kStockRemove: return zr::CityStockRemove(a, b, c);
    default: return zr::StorageRemoveGoods(a, b, c);
    }
}
int Model(Fn f, int a, int b, int c)
{
    switch (f) {
    case Fn::kAdd: return ModelAdd(a, b, c);
    case Fn::kRefuses: return ModelRefuses(a, b, c);
    case Fn::kStockAdd: return ModelStock(a, b, c, true);
    case Fn::kStockRemove: return ModelStock(a, b, c, false);
    default: return ModelRemove(a, b, c);
    }
}

struct Marks {
    std::vector<long> total[5];
    bool outOfRange = false;
};
Marks g_marks;

struct Outcome {
    int result;
    std::vector<Call> calls;
    std::vector<u8> after;
};

// Ours on the current state (its marks added to the function's total), the state put back afterwards.
Outcome RunOurs(Fn f, int a, int b, int c)
{
    const std::vector<u8> before = Save();
    const ri::Replaced &reg = Reg(f);
    Outcome o{};
    g_calls.clear();
    {
        ri::BranchProbe probe(reg.branches.count);
        o.result = Ours(f, a, b, c);
        std::vector<long> &t = g_marks.total[static_cast<int>(f)];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[k] += probe.Count(k);
        }
        g_marks.outOfRange = g_marks.outOfRange || probe.OutOfRange() != 0;
    }
    o.calls = g_calls;
    o.after = Save();
    Load(before);
    return o;
}

// Ours against the model on the current state; the state put back. Returns ours' outcome.
Outcome Against(Fn f, int a, int b, int c, const char *what, bool print, bool inDomain = true)
{
    const std::vector<u8> before = Save();
    const Outcome o = RunOurs(f, a, b, c);
    g_calls.clear();
    const int want = Model(f, a, b, c);
    const std::vector<Call> wantCalls = g_calls;
    const std::vector<u8> wantMem = Save();
    Load(before);
    long outside = 0;
    const DWORD out = OutsideDeclared(before, o.after, Reg(f), &outside);
    const DWORD diff = FirstDifference(o.after, wantMem);
    // Outside the domain (a good past the ledgers' 36) the original writes past the declared memory too: there only the
    // model is checked.
    const bool ok = o.result == want && o.calls == wantCalls && diff == 0 && (outside == 0 || !inDomain);
    if (print || !ok) {
        char line[1200];
        std::snprintf(line, sizeof line, "%s: %s(%d, %d, %d) = 0x%08x (model 0x%08x); calls%s%s; memory %s; %ld byte(s) "
                      "outside the declared (first 0x%08lx)", what, Reg(f).name, a, b, c, static_cast<unsigned>(o.result),
                      static_cast<unsigned>(want), Calls(o.calls).c_str(),
                      o.calls == wantCalls ? " (as the model)" : (" but the model:" + Calls(wantCalls)).c_str(),
                      diff ? ("differs at 0x" + std::to_string(diff)).c_str() : "as the model", outside,
                      static_cast<unsigned long>(out));
        Check(ok, line);
    }
    return o;
}

// --- hand-written cases (the results and the memory as literals)

// A value of a Save() (of the parts in use) at the game's address.
std::size_t Offset(DWORD a)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        if (a >= p.low && a < p.high) {
            return at + (a - p.low);
        }
        at += p.high - p.low;
    }
    std::printf("FAIL 0x%08lx is not in the parts saved\n", static_cast<unsigned long>(a));
    std::exit(1);
}
s32 DwordOf(const std::vector<u8> &v, DWORD a)
{
    s32 x;
    std::memcpy(&x, v.data() + Offset(a), 4);
    return x;
}
s32 WordOf(const std::vector<u8> &v, DWORD a)
{
    s16 x;
    std::memcpy(&x, v.data() + Offset(a), 2);
    return x;
}

bool Same(const std::vector<Call> &a, std::initializer_list<Call> b)
{
    return a == std::vector<Call>(b);
}

void StockCases()
{
    // A granary (0x3a, record 3); a part (0x3c) whose +0x3a is a store (0x3d, record 5, +0xc4 state 0: counted); a
    // store (0x3e, record 6) whose +0xc4 state for good 4 is 7 (not counted: the other ledger); a building whose +0x38
    // is the granary (its main building).
    for (int add = 0; add < 2; ++add) {
        ClearData();
        SetBuilding(100, 0x3a, 3);
        SetBuilding(200, 0x3c, 4);
        WordAt(At(200, kLitNext)) = 201;
        SetBuilding(201, 0x3d, 5);
        SetBuilding(300, 0x3e, 6);
        StateWide(6, 4) = 7;
        WordAt(At(400, kLitPrev)) = 100;
        DwordAt(kLitGranary + 16) = 10;
        DwordAt(kLitStore + 16) = 20;
        DwordAt(kLitOther + 16) = 30;
        const Fn f = add ? Fn::kStockAdd : Fn::kStockRemove;
        const char *name = add ? "stock add" : "stock remove";
        char what[200];
        std::snprintf(what, sizeof what, "%s: a granary", name);
        Outcome o = Against(f, 4, 5, 100, what, true);
        Check(o.result == (add ? 15 : 5) && DwordOf(o.after, kLitGranary + 16) == (add ? 15 : 5) &&
                  DwordOf(o.after, kLitStore + 16) == 20 && DwordOf(o.after, kLitOther + 16) == 30 &&
                  Same(o.calls, {{'m', 100, 0, 0}, {'s', 100, 4, 0}}),
              add ? "stock add: a granary: its ledger 10 + 5, eax 15; main(100), counts(100, 4)"
                  : "stock remove: a granary: its ledger 10 - 5, eax 5; main(100), counts(100, 4)");
        std::snprintf(what, sizeof what, "%s: a part (0x3c) of a store", name);
        o = Against(f, 4, 5, 200, what, true);
        Check(o.result == 5 && DwordOf(o.after, kLitStore + 16) == (add ? 25 : 15) &&
                  DwordOf(o.after, kLitGranary + 16) == 10 && Same(o.calls, {{'m', 200, 0, 0}, {'s', 201, 4, 0}}),
              add ? "stock add: a part of a store: the store ledger 20 + 5, eax the loads 5; counts on its +0x3a (201)"
                  : "stock remove: a part of a store: the store ledger 20 - 5, eax the loads 5");
        std::snprintf(what, sizeof what, "%s: a store not counted in stock", name);
        o = Against(f, 4, 5, 300, what, true);
        Check(o.result == (add ? 35 : 25) && DwordOf(o.after, kLitOther + 16) == (add ? 35 : 25) &&
                  DwordOf(o.after, kLitStore + 16) == 20,
              add ? "stock add: not counted (+0xc4 state 7): the other ledger 30 + 5, eax 35"
                  : "stock remove: not counted: the other ledger 30 - 5, eax 25");
        std::snprintf(what, sizeof what, "%s: a building whose main building is the granary", name);
        o = Against(f, 4, 2, 400, what, true);
        Check(o.result == (add ? 12 : 8) && Same(o.calls, {{'m', 400, 0, 0}, {'s', 100, 4, 0}}),
              add ? "stock add: through the main building (+0x38): the granary's ledger, eax 12"
                  : "stock remove: through the main building: eax 8");
        // A good far from the ledgers' 36 (the original does no check): good 40 lands 0x10 past the other ledger's
        // end, 0x4c0 into the next table.
        DwordAt(kLitOther + 40 * 4) = 7;
        StateWide(6, 40) = 7;
        std::snprintf(what, sizeof what, "%s: good 40 (no range check)", name);
        o = Against(f, 40, 1, 300, what, true, false);
        Check(o.result == (add ? 8 : 6), add ? "stock add: good 40: the dword at 0xfe98e4 + 1, eax 8"
                                            : "stock remove: good 40: eax 6");
    }
}

void RefusesCases()
{
    // A granary (record 7) with 8 spaces of good 2, 5 loads each: a stock of 40.
    ClearData();
    SetBuilding(500, 0x3a, 7);
    std::vector<int> spaces;
    for (int k = 0; k < 8; ++k) {
        spaces.push_back(501 + k);
        SetSpace(501 + k, 2, 5, 0);
    }
    SetChain(500, spaces, 0);
    Limit(7, 2) = 50;
    struct C {
        int amount, state, limit, want;
        const char *what;
    };
    const C cases[] = {
        {0, 0, 50, 0, "state 0, 0 loads: 40 < 50, takes (0)"},
        {10, 0, 50, 0, "state 0, 10 loads: 50 is not over 50 (0)"},
        {11, 0, 50, 1, "state 0, 11 loads: 51 over 50 (1)"},
        {0, 2, 40, 1, "state 2, 0 loads: 40 at the limit 40 (1)"},
        {0, 2, 41, 0, "state 2, 0 loads: 40 below 41 (0)"},
        {-41, 0, -2, static_cast<int>(0xffffff01u), "state 0, -41 loads, limit -2: -1 over -2 (signed), al 1 over -1's high bits (0xffffff01)"},
        {0, 1, 50, 1, "state 1: refused whatever the stock (1)"},
        {0, 3, 50, 1, "state 3: refused (1)"},
        {300, 0, 1000, 0x100, "state 0, 300 loads: eax holds 340's high bits (0x100)"},
        {300, 0, 339, 0x101, "state 0, 300 loads over 339: al 1 over 340's high bits (0x101)"},
    };
    for (const C &c : cases) {
        State(7, 2) = static_cast<u8>(c.state);
        Limit(7, 2) = static_cast<u16>(c.limit);
        char what[200];
        std::snprintf(what, sizeof what, "refuses: a granary: %s", c.what);
        const Outcome o = Against(Fn::kRefuses, 500, c.amount, 2, what, true);
        const int want = c.want;
        Check(o.result == want && (c.state == 1 || c.state == 3 ? o.calls.empty() : Same(o.calls, {{'a', 500, 2, 0}})),
              (std::string("refuses: ") + c.what + ": the whole eax and the stock query (none when refused by the "
                                                   "state)").c_str());
    }
    // A store (0x3d and 0x3e): the +0xc4 state, 5 and 7 take the good.
    for (s16 type : {s16(0x3d), s16(0x3e)}) {
        WordAt(At(500, kLitType)) = static_cast<u16>(type);
        for (int st : {5, 7, 6, 0, 2}) {
            StateWide(7, 2) = static_cast<u8>(st);
            State(7, 2) = 0;
            Limit(7, 2) = 50;
            char what[200];
            std::snprintf(what, sizeof what, "refuses: type 0x%x, +0xc4 state %d", type, st);
            const Outcome o = Against(Fn::kRefuses, 500, 0, 2, what, true);
            Check(o.result == (st == 5 || st == 7 ? 0 : 1), what);
        }
    }
}

void AddCases()
{
    // A granary (record 9) whose 8 spaces 601 .. 608 have +0x38 = 600 (so their main building is the granary):
    // 603 holds 10 of good 3, 605 holds 399 of good 3, 606 holds 50 of good 4, the rest are empty.
    const auto granary = [] {
        ClearData();
        SetBuilding(600, 0x3a, 9);
        WordAt(At(600, kLitWord40)) = 5;
        std::vector<int> spaces;
        for (int k = 0; k < 8; ++k) {
            const int s = 601 + k;
            spaces.push_back(s);
            WordAt(At(s, kLitPrev)) = 600;
            SetSpace(s, 0, 0, 1000 + k);
        }
        SetChain(600, spaces, 0);
        SetSpace(603, 3, 10, 1002);
        SetSpace(605, 3, 399, 1004);
        SetSpace(606, 4, 50, 1005);
        Limit(9, 3) = 2000;
    };
    granary();
    Outcome o = Against(Fn::kAdd, 600, 3, 3, "add: 3 loads of good 3 into a granary", true);
    Check(o.result == 3 && WordOf(o.after, At(605, kLitLoads)) == 400 && WordOf(o.after, At(603, kLitLoads)) == 12 &&
              WordOf(o.after, At(603, kLitResource)) == 3 && WordOf(o.after, At(601, kLitLoads)) == 0 &&
              DwordOf(o.after, kLitGranary + 12) == 3 &&
              static_cast<u32>(DwordOf(o.after, kLitCache + 1004 * 4)) == ImageValue(605, 1004) &&
              static_cast<u32>(DwordOf(o.after, kLitCache + 1002 * 4)) == ImageValue(603, 1002),
          "add: 3 put: the first into 605 (399, the most below 400), then 603 twice (10 is the most below 400); the "
          "granary ledger + 3; the images of 605 and 603");
    Check(o.calls.size() >= 6 && o.calls[0] == Call{'m', 600, 0, 0} && o.calls[1] == Call{'r', 600, 0, 3} &&
              o.calls[2] == Call{'a', 600, 3, 0} && o.calls[3] == Call{'r', 600, 3, 3} &&
              o.calls[4] == Call{'a', 600, 3, 0} && o.calls[5] == Call{'m', 600, 0, 0},
          "add: the calls begin main(600), refuses(600, 0, 3), its stock, refuses(600, 3, 3), its stock, main(600)");
    // Over the limit: 409 in stock, limit 411: 2 put of the 5 asked.
    granary();
    Limit(9, 3) = 411;
    o = Against(Fn::kAdd, 600, 3, 5, "add: 5 asked, the limit leaves room for 2", true);
    Check(o.result == 2, "add: the limit 411 less the stock 409: 2");
    // At the limit: refused at once (0, nothing called after the first query).
    granary();
    Limit(9, 3) = 409;
    o = Against(Fn::kAdd, 600, 3, 5, "add: at the limit", true);
    Check(o.result == 0 && o.calls.size() == 3, "add: at the limit: 0 after main and the first query");
    // State 1: refused.
    granary();
    State(9, 3) = 1;
    o = Against(Fn::kAdd, 600, 3, 5, "add: state 1", true);
    Check(o.result == 0, "add: state 1: 0");
    // +0x40 0 or +0x4a not 0: 0 at once.
    granary();
    WordAt(At(600, kLitWord40)) = 0;
    o = Against(Fn::kAdd, 600, 3, 5, "add: +0x40 is 0", true);
    Check(o.result == 0 && o.calls.size() == 1, "add: +0x40 0: 0 after main only");
    granary();
    WordAt(At(600, kLitWord4a)) = 1;
    o = Against(Fn::kAdd, 600, 3, 5, "add: +0x4a is 1", true);
    Check(o.result == 0 && o.calls.size() == 1, "add: +0x4a 1: 0 after main only");
    // 0 and -2 loads asked: nothing put; the count itself returned.
    granary();
    o = Against(Fn::kAdd, 600, 3, -2, "add: -2 loads", true);
    Check(o.result == -2, "add: -2 asked: -2 returned (the count, 0 or less)");
    // No space below 400 after the first load: 1 put, then 0 returned (the load put stays: the original's way).
    granary();
    for (int k = 0; k < 8; ++k) {
        SetSpace(601 + k, 3, 400, 1000 + k);
    }
    SetSpace(604, 3, 399, 1003);
    Limit(9, 3) = 5000;
    o = Against(Fn::kAdd, 600, 3, 2, "add: one space left below 400, 2 asked", true);
    Check(o.result == 0 && WordOf(o.after, At(604, kLitLoads)) == 400 && DwordOf(o.after, kLitGranary + 12) == 1,
          "add: the space fills with the first load, then none is left: 0, the load put stays (+1 in the ledger)");
    // The chain ends before 8 spaces: 0, nothing put.
    granary();
    WordAt(At(605, kLitNext)) = 0;
    o = Against(Fn::kAdd, 600, 3, 1, "add: the chain ends after 5 spaces", true);
    Check(o.result == 0 && WordOf(o.after, At(605, kLitLoads)) == 399, "add: a chain of 5 spaces: 0, nothing put");
    // A store (0x3d): the cost of its +0x38 part is asked for (the answer not used), its +0x40 is read from that part.
    // (Its limit 5000 is what counts here: the capacity is put only where the state does not allow the good, which
    // the original's own query rules out; MoreCases reaches it with a query that says otherwise.)
    ClearData();
    SetBuilding(700, 0x3d, 11);
    WordAt(At(700, kLitPrev)) = 0;
    WordAt(At(0, kLitWord40)) = 3;  // the part read is building 0 (+0x38 of the store is 0)
    WordAt(At(0, kLitType)) = 0x2a;
    StateWide(11, 5) = 5;
    Limit(11, 5) = 5000;
    std::vector<int> sp;
    for (int k = 0; k < 15; ++k) {
        sp.push_back(701 + k);
        WordAt(At(701 + k, kLitPrev)) = 700;
        SetSpace(701 + k, 0, 0, 2000 + k);
    }
    SetChain(700, sp, 0);
    o = Against(Fn::kAdd, 700, 5, 1, "add: a store (0x3d), 15 spaces", true);
    Check(o.result == 1 && o.calls.size() >= 2 && o.calls[1] == Call{'c', 0x2a, 5, 0} &&
              WordOf(o.after, At(701, kLitLoads)) == 1,
          "add: a store: building_cost(0x2a, 5) asked for, 1 put into the first empty space");
}

void RemoveCases()
{
    // A granary 800 with spaces 801 .. 808: 802 holds 30 of good 3, 804 holds 10, 806 holds 400.
    const auto granary = [] {
        ClearData();
        SetBuilding(800, 0x3a, 0);
        std::vector<int> spaces;
        for (int k = 0; k < 8; ++k) {
            spaces.push_back(801 + k);
            WordAt(At(801 + k, kLitPrev)) = 800; // the main building of each space is the granary
            SetSpace(801 + k, 0, 0, 3000 + k);
        }
        SetChain(800, spaces, 0);
        SetSpace(802, 3, 30, 3001);
        SetSpace(804, 3, 10, 3003);
        SetSpace(806, 3, 400, 3005);
        DwordAt(kLitGranary + 12) = 440;
    };
    granary();
    Outcome o = Against(Fn::kRemove, 800, 3, 15, "remove: 15 of good 3", true);
    Check(o.result == 0 && WordOf(o.after, At(804, kLitLoads)) == 0 && WordOf(o.after, At(804, kLitResource)) == 0 &&
              WordOf(o.after, At(802, kLitLoads)) == 25 && WordOf(o.after, At(802, kLitResource)) == 3 &&
              DwordOf(o.after, kLitGranary + 12) == 425 &&
              Same(o.calls, {{'-', 3, 10, 804}, {'m', 804, 0, 0}, {'s', 800, 3, 0}, {'i', 804, 3003, 1},
                             {'-', 3, 5, 802}, {'m', 802, 0, 0}, {'s', 800, 3, 0}, {'i', 802, 3001, 1}}),
          "remove: 15: all 10 of 804 (the fewest; cleared), then 5 of 802 (30 left 25); 0 left; the ledger - 15");
    granary();
    o = Against(Fn::kRemove, 800, 3, 1000, "remove: more than there is", true);
    Check(o.result == 1000 - 440 && WordOf(o.after, At(806, kLitLoads)) == 0, "remove: 1000 asked: 560 not taken");
    granary();
    o = Against(Fn::kRemove, 800, 0x13, 5, "remove: good 0x13 (only full spaces)", true);
    Check(o.result == 5, "remove: good 0x13 with none of it: 5 not taken");
    granary();
    SetSpace(802, 0x13, 399, 3001);
    SetSpace(806, 0x13, 400, 3005);
    o = Against(Fn::kRemove, 800, 0x13, 5, "remove: good 0x13, a space of 399 and one of 400", true);
    Check(o.result == 0 && WordOf(o.after, At(806, kLitLoads)) == 395 && WordOf(o.after, At(802, kLitLoads)) == 399,
          "remove: good 0x13: only the space of 400 is taken from");
    granary();
    o = Against(Fn::kRemove, 800, 3, 0, "remove: 0 loads", true);
    Check(o.result == 0 && o.calls.empty(), "remove: 0 asked: 0, nothing called");
    granary();
    WordAt(At(800, kLitType)) = 0x3b;
    o = Against(Fn::kRemove, 800, 3, 7, "remove: type 0x3b", true);
    Check(o.result == 7 && o.calls.empty(), "remove: not a storage type: the 7 asked returned, nothing called");
    // The chain ends early: the number 0 or less is read as the next building (building 0, whose +0x3a is 0).
    granary();
    WordAt(At(803, kLitNext)) = 0;
    o = Against(Fn::kRemove, 800, 3, 50, "remove: the chain ends after 3 spaces", true);
    Check(o.result == 20, "remove: a chain of 3: only 802's 30 taken, 20 not taken");
}

// --- cases the independent review asked for

void MoreCases()
{
    // The two sides of putting in that keep the capacity (no mark: the original's own query, asked with 0 loads just
    // before, refuses whenever the state byte read after it is another value). Only a query that says "takes" while
    // the state does not reaches them; there the capacity of the first argument's type is what is put: 15 x 400 for
    // 0x3d, 8 x 400 for 0x3a, 0xc80 for the rest (here a store of 15 empty spaces, its state 1, nothing in stock).
    struct C {
        s16 argType;
        int want;
        const char *what;
    };
    const C caps[] = {{0x3d, 6000, "the argument a store (0x3d): 15 x 400"},
                      {0x3e, 6000, "the argument of type 0x3e: 15 x 400"},
                      {0x3a, 3200, "the argument a granary (0x3a): 8 x 400"},
                      {0x10, 3200, "the argument of type 0x10: 0xc80"},
                      {0x3f, 3200, "the argument of type 0x3f: 0xc80"}};
    for (const C &c : caps) {
        ClearData();
        SetBuilding(900, 0x3d, 12);
        WordAt(At(900, kLitPrev)) = 0;
        WordAt(At(0, kLitWord40)) = 1; // the store's +0x38 is 0: building 0's +0x40 is read
        StateWide(12, 4) = 1;          // not 5 or 7: the real query refuses
        Limit(12, 4) = 10;             // not read: the state does not allow the good
        std::vector<int> sp;
        for (int k = 0; k < 15; ++k) {
            sp.push_back(901 + k);
            WordAt(At(901 + k, kLitPrev)) = 900;
            SetSpace(901 + k, 0, 0, 4000 + k);
        }
        SetChain(900, sp, 0);
        // The argument: a building of the given type whose main building is the store.
        SetBuilding(950, c.argType, 12);
        WordAt(At(950, kLitPrev)) = 900;
        g_lyingQuery = true;
        char what[200];
        std::snprintf(what, sizeof what, "add with a query that says it takes: %s", c.what);
        const Outcome o = Against(Fn::kAdd, 950, 4, c.want + 5, what, false);
        g_lyingQuery = false;
        Check(o.result == c.want && WordOf(o.after, At(915, kLitLoads)) == (c.want == 6000 ? 400 : 0),
              (std::string(what) + ": " + std::to_string(o.result) + " put").c_str());
    }

    // The ledger gets the main building, not the argument or the space: the argument 960 has +0x38 = 600.
    ClearData();
    SetBuilding(600, 0x3a, 9);
    WordAt(At(600, kLitWord40)) = 5;
    std::vector<int> spaces;
    for (int k = 0; k < 8; ++k) {
        spaces.push_back(601 + k);
        WordAt(At(601 + k, kLitPrev)) = 600;
        SetSpace(601 + k, 0, 0, 1000 + k);
    }
    SetChain(600, spaces, 0);
    Limit(9, 3) = 2000;
    WordAt(At(960, kLitPrev)) = 600;
    Outcome o = Against(Fn::kAdd, 960, 3, 1, "add through a building whose main building is the granary", false);
    bool stockArg = false;
    for (const Call &c : o.calls) {
        stockArg = stockArg || (c.what == '+' && c.x == 3 && c.y == 1 && c.z == 600);
    }
    Check(o.result == 1 && stockArg, "add: the ledger is called with the main building 600 (not 960, not the space)");

    // The query: the stock plus the loads past 2^31 compares as a negative number (signed), so 0x7fffffff loads
    // onto 40 in stock under a limit of 50 is taken; eax holds 0x80000027's high bits.
    ClearData();
    SetBuilding(500, 0x3a, 7);
    std::vector<int> sp2;
    for (int k = 0; k < 8; ++k) {
        sp2.push_back(501 + k);
        SetSpace(501 + k, 2, 5, 0);
    }
    SetChain(500, sp2, 0);
    Limit(7, 2) = 50;
    o = Against(Fn::kRefuses, 500, 0x7fffffff, 2, "refuses: 0x7fffffff loads onto 40 (signed overflow)", true);
    Check(o.result == static_cast<int>(0x80000000u), "refuses: 40 + 0x7fffffff wraps below 50: taken, eax 0x80000000");
    o = Against(Fn::kRefuses, 500, -0x7fffffff - 1, 2, "refuses: -2^31 loads", true);
    Check(o.result == static_cast<int>(0x80000000u), "refuses: 40 - 2^31 is below 50: taken, eax 0x80000000");

    // A good past 16 bits: putting in writes its low 16 bits, taking out compares the sign-extended word with all 32.
    ClearData();
    SetBuilding(600, 0x3a, 9);
    WordAt(At(600, kLitWord40)) = 5;
    SetChain(600, spaces, 0);
    for (int k = 0; k < 8; ++k) {
        WordAt(At(601 + k, kLitPrev)) = 600;
        SetSpace(601 + k, 0, 0, 1000 + k);
    }
    Limit(9, 0x10003) = 2000; // the limit word of good 0x10003 (the original adds no check either)
    o = Against(Fn::kAdd, 600, 0x10003, 1, "add: good 0x10003 (past 16 bits)", true, false);
    Check(WordOf(o.after, At(601, kLitResource)) == 3, "add: good 0x10003: the space's word is 3");
    SetSpace(602, static_cast<s16>(0x8003), 10, 1001);
    o = Against(Fn::kRemove, 600, 0x8003, 5, "remove: good 0x8003, a space holding the word 0x8003", true, false);
    Check(o.result == 5, "remove: 0x8003 is not the sign-extended word 0xffff8003: nothing taken, 5 returned");
    o = Against(Fn::kRemove, 600, static_cast<int>(0xffff8003u), 5, "remove: good 0xffff8003", true, false);
    Check(o.result == 0, "remove: 0xffff8003 is the sign-extended word: 5 taken");

    // A part (0x3c) whose +0x3a is 0 or -1: the ledger's building is building 0 or -1.
    for (s16 next : {s16(0), s16(-1)}) {
        ClearData();
        SetBuilding(200, 0x3c, 4);
        WordAt(At(200, kLitNext)) = static_cast<u16>(next);
        SetBuilding(0, 0x3a, 4);
        SetBuilding(-1, 0x3e, 4);
        DwordAt(kLitGranary + 16) = 10;
        DwordAt(kLitStore + 16) = 20;
        char what[200];
        std::snprintf(what, sizeof what, "stock add: a part whose +0x3a is %d", next);
        o = Against(Fn::kStockAdd, 4, 5, 200, what, true);
        Check(o.result == (next == 0 ? 15 : 5) && Same(o.calls, {{'m', 200, 0, 0}, {'s', next, 4, 0}}),
              next == 0 ? "stock add: +0x3a 0: building 0 (a granary here), its ledger 10 + 5"
                        : "stock add: +0x3a -1: building -1 (0x3e here), the store ledger, eax the loads");
    }

    // The argument 0, negative and past the array (4005): read as the original reads them.
    for (int b : {0, -3, 4005}) {
        ClearData();
        // Each a granary with 8 spaces of good 3 (building 0's and -3's records differ, so reading one for the other
        // shows): -3 lies in the storage records' end, 4005 past the array; their spaces are 701 .. 708.
        SetBuilding(b, 0x3a, 9);
        WordAt(At(b, kLitWord40)) = 5;
        std::vector<int> chain;
        for (int k = 0; k < 8; ++k) {
            chain.push_back(701 + k);
            WordAt(At(701 + k, kLitPrev)) = static_cast<u16>(b);
            SetSpace(701 + k, 3, static_cast<s16>(10 * k), 60 + k);
        }
        SetChain(b, chain, 0);
        Limit(9, 3) = 3000;
        char what[200];
        std::snprintf(what, sizeof what, "building %d", b);
        Against(Fn::kAdd, b, 3, 2, (std::string("add: ") + what).c_str(), true);
        Against(Fn::kRemove, b, 3, 2, (std::string("remove: ") + what).c_str(), true);
        Against(Fn::kRefuses, b, 2, 3, (std::string("refuses: ") + what).c_str(), true);
        Against(Fn::kStockAdd, 3, 2, b, (std::string("stock add: ") + what).c_str(), true);
    }

    // Taking out from a building past the array whose type word is a ledger entry (building 25231: +0x10 is
    // 0xfeb2d0, the store ledger's good 9): taking a load of good 9 lowers that entry from 0x3d to 0x3c, so the next
    // search runs the sides that are not reached in the domain (the type 0x3c, then its +0x3a's type).
    ClearData();
    const int past = 25231;
    Check(At(past, kLitType) == kLitStore + 9 * 4, "building 25231's type word is the store ledger's good 9 (0xfeb2d0)");
    DwordAt(kLitStore + 9 * 4) = 0x3d;
    // Its chain: 300 (type 0x3d, 1 load of good 9), then 301 .. 308 empty, then 309 (3 loads of good 9).
    WordAt(At(past, kLitNext)) = 300;
    SetSpace(300, 9, 1, 50);
    WordAt(At(300, kLitType)) = 0x3d;
    std::vector<int> chain;
    for (int k = 301; k <= 309; ++k) {
        chain.push_back(k);
        SetSpace(k, 0, 0, 40 + k - 300);
    }
    SetChain(300, chain, 0);
    SetSpace(309, 9, 3, 51);
    o = Against(Fn::kRemove, past, 9, 3, "remove: building 25231, its type a ledger entry", true, false);
    Check(o.result == 0 && DwordOf(o.after, kLitStore + 9 * 4) == 0x3c - 2 && WordOf(o.after, At(309, kLitLoads)) == 1,
          "remove: after the first load (300's) the type is 0x3c: the search starts at its +0x3a (300) and counts 15 by "
          "300's type 0x3d, so it reaches 309 and takes 2 of its 3 (from 25231 itself with 8 it would not)");
}

// --- random storage buildings against the model

struct Scene {
    int main, arg;
    int good;
};

int Pick(std::mt19937 &r, std::initializer_list<int> v)
{
    return *(v.begin() + std::uniform_int_distribution<int>(0, static_cast<int>(v.size()) - 1)(r));
}
int Rnd(std::mt19937 &r, int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(r);
}

// A storage building (or another type), its spaces and settings, in buildings 1 .. 409, records 0 .. 19, tiles
// 0 .. 1023.
Scene RandomScene(std::mt19937 &r)
{
    ClearData();
    Scene s{};
    s.good = Rnd(r, 0, 9) ? Rnd(r, 1, 6)
                          : Pick(r, {0, 0x13, -1, 36, 40, -500, 800}); // the ledgers' part holds -529 .. 816
    const int m = Rnd(r, 1, 409);
    const int rec = Rnd(r, 0, 19);
    const s16 type = static_cast<s16>(Rnd(r, 0, 5) ? Pick(r, {0x3a, 0x3d, 0x3e}) : Pick(r, {0x3b, 0x3c, 0x3f, 0x10, 0}));
    SetBuilding(m, type, rec);
    int storage = m;
    if (type == 0x3c) { // a part whose +0x3a is the storage building
        storage = Rnd(r, 1, 409);
        WordAt(At(m, kLitNext)) = static_cast<u16>(Rnd(r, 0, 9) ? storage : Pick(r, {0, -1}));
        SetBuilding(storage, static_cast<s16>(Pick(r, {0x3a, 0x3d, 0x3e})), rec);
    }
    WordAt(At(storage, kLitWord40)) = static_cast<u16>(Rnd(r, 0, 5) ? Rnd(r, 1, 9) : Rnd(r, -1, 0));
    WordAt(At(storage, kLitWord4a)) = static_cast<u16>(Rnd(r, 0, 9) ? 0 : 1);
    if (Rnd(r, 0, 3) == 0) { // its +0x38: a part (read for 0x3d, and followed by building_main)
        const int part = Rnd(r, 1, 409);
        if (part != storage) {
            WordAt(At(storage, kLitPrev)) = static_cast<u16>(part);
            WordAt(At(part, kLitWord40)) = static_cast<u16>(Rnd(r, -1, 5));
            WordAt(At(part, kLitType)) = static_cast<u16>(Pick(r, {0x3a, 0x3c, 0x3d, 0x20}));
            WordAt(At(part, kLitNext)) = static_cast<u16>(Rnd(r, 0, 3) ? 0 : storage);
        }
    }
    const int st = Type(storage);
    const int n = (st > 0x3c && st <= 0x3e ? 15 : 8) + (Rnd(r, 0, 5) ? 0 : Rnd(r, -6, 2));
    std::vector<int> spaces;
    for (int k = 0; k < n; ++k) {
        int sp = Rnd(r, 1, 409);
        while (sp == m || sp == storage) {
            sp = Rnd(r, 1, 409);
        }
        spaces.push_back(sp);
    }
    SetChain(storage, spaces, static_cast<s16>(Pick(r, {0, 0, -1, -3, Rnd(r, 1, 409)})));
    for (int sp : spaces) {
        if (Rnd(r, 0, 4)) {
            WordAt(At(sp, kLitPrev)) = static_cast<u16>(storage);
        }
        const int held = Rnd(r, 0, 2) ? (Rnd(r, 0, 1) ? s.good : 0) : Pick(r, {Rnd(r, 0, 8), 0x8003});
        const int loads = Pick(r, {0, 1, Rnd(r, 2, 398), 399, 400, 401, Rnd(r, -2, 30), Rnd(r, 200, 420)});
        SetSpace(sp, static_cast<s16>(held), static_cast<s16>(loads), Rnd(r, 0, 1023));
        if (Rnd(r, 0, 20) == 0) {
            WordAt(At(sp, kLitType)) = static_cast<u16>(Pick(r, {0x3c, 0x3f, 0x3a}));
        }
    }
    for (int g = -1; g <= 40; ++g) {
        State(rec, g) = static_cast<u8>(Rnd(r, 0, 3) ? Pick(r, {0, 2}) : Pick(r, {1, 3, 2}));
        StateWide(rec, g) = static_cast<u8>(Rnd(r, 0, 3) ? Pick(r, {5, 7}) : Pick(r, {6, 9, 0}));
        Limit(rec, g) = static_cast<u16>(Pick(r, {Rnd(r, 0, 3200), 3200, 6000, Rnd(r, 0, 50), Rnd(r, -5, 5), 32767}));
    }
    for (DWORD a = kLitOther; a < kLitOther + 0x90; a += 4) {
        DwordAt(a) = Rnd(r, -10, 1000);
    }
    for (DWORD a = kLitStore; a < kLitStore + 0x120; a += 4) {
        DwordAt(a) = Rnd(r, -10, 1000);
    }
    s.main = m;
    s.arg = Rnd(r, 0, 4) ? m : (Rnd(r, 0, 1) ? storage : spaces.empty() ? m : spaces[0]);
    if (Rnd(r, 0, 40) == 0) {
        s.arg = Pick(r, {0, -3, 4005});
    }
    return s;
}

void RandomCases()
{
    UseParts(true);
    std::mt19937 r(20261128);
    int bad[5] = {}, n[5] = {};
    for (int i = 0; i < 4000; ++i) {
        for (int fi = 0; fi < 5; ++fi) {
            const Fn f = static_cast<Fn>(fi);
            const Scene s = RandomScene(r);
            int a = s.arg, b = s.good, c = 0;
            const int amount = Pick(r, {Rnd(r, 1, 20), Rnd(r, -2, 2), 400, Rnd(r, 100, 3300), 6000});
            switch (f) {
            case Fn::kAdd:
            case Fn::kRemove: c = amount; break;
            case Fn::kRefuses: b = amount; c = s.good; break;
            default: a = s.good; b = amount; c = s.arg; break;
            }
            const std::vector<u8> before = Save();
            const Outcome o = RunOurs(f, a, b, c);
            g_calls.clear();
            const int want = Model(f, a, b, c);
            const std::vector<Call> wantCalls = g_calls;
            const std::vector<u8> wantMem = Save();
            Load(before);
            long outside = 0;
            if (s.good >= 0 && s.good < 36) { // the domain the declared memory is for (the ledgers' 36 goods)
                OutsideDeclared(before, o.after, Reg(f), &outside);
            }
            ++n[fi];
            if (o.result != want || o.calls != wantCalls || FirstDifference(o.after, wantMem) != 0 || outside != 0) {
                if (++bad[fi] <= 3) {
                    char line[1000];
                    std::snprintf(line, sizeof line, "random %d: %s(%d, %d, %d) = %d, model %d; calls%s; model%s; "
                                  "%ld byte(s) outside", i, Reg(f).name, a, b, c, o.result, want,
                                  Calls(o.calls).c_str(), Calls(wantCalls).c_str(), outside);
                    Check(false, line);
                }
            }
        }
    }
    for (int fi = 0; fi < 5; ++fi) {
        char line[200];
        std::snprintf(line, sizeof line, "random: %s: %d of %d random storage buildings as the model says (result, "
                      "calls, memory, only the declared bytes)", Reg(static_cast<Fn>(fi)).name, n[fi] - bad[fi], n[fi]);
        Check(bad[fi] == 0, line);
    }
    UseParts(false);
}

// The whole copy (not only the parts the other cases save): no byte outside the parts changes in a call in the
// domain, and in cases outside it (a good past the ledgers, a chain ending in a negative number, a building past the
// array) ours leaves the whole copy exactly as the model does.
void WholeCopy()
{
    std::vector<u8> all(g_memory, g_memory + kSize);
    ClearData();
    SetBuilding(600, 0x3a, 9);
    WordAt(At(600, kLitWord40)) = 5;
    std::vector<int> spaces;
    for (int k = 0; k < 8; ++k) {
        spaces.push_back(601 + k);
        WordAt(At(601 + k, kLitPrev)) = 600;
        SetSpace(601 + k, 3, 10, 50 + k);
    }
    SetChain(600, spaces, 0);
    Limit(9, 3) = 3000;
    const std::vector<u8> base(g_memory, g_memory + kSize);
    long changed = 0;
    for (int fi = 0; fi < 5; ++fi) {
        std::memcpy(g_memory, base.data(), kSize);
        const Fn f = static_cast<Fn>(fi);
        Ours(f, fi == 2 || fi == 3 ? 3 : 600, fi == 1 ? 5 : (fi == 2 || fi == 3 ? 5 : 3), fi == 2 || fi == 3 ? 600 : 5);
        for (std::size_t i = 0; i < kSize; ++i) {
            if (g_memory[i] == base[i]) {
                continue;
            }
            const DWORD a = kLow + static_cast<DWORD>(i);
            bool inPart = false;
            for (const Part &p : kFullParts) {
                inPart = inPart || (a >= p.low && a < p.high);
            }
            changed += inPart ? 0 : 1;
        }
    }
    char line[300];
    std::snprintf(line, sizeof line, "the whole copy: %ld byte(s) outside the records, the cache and the ledgers "
                  "changed by a call of each of the five", changed);
    Check(changed == 0, line);

    // Outside the domain: good 40 (its ledger entry is past the 36), the chain ending in -3 (read as building -3 on
    // the next round), the cells holding good 40, and building 4005 as the argument.
    std::memcpy(g_memory, base.data(), kSize);
    WordAt(At(608, kLitNext)) = static_cast<u16>(-3);
    for (int k = 0; k < 8; ++k) {
        SetSpace(601 + k, 40, static_cast<s16>(10 + k), 50 + k);
    }
    Limit(9, 40) = 3000;
    const std::vector<u8> wild(g_memory, g_memory + kSize);
    struct W {
        Fn f;
        int a, b, c;
    };
    const W cases[] = {{Fn::kAdd, 600, 40, 3},        {Fn::kRemove, 600, 40, 25},      {Fn::kRefuses, 600, 5, 40},
                       {Fn::kStockAdd, 40, 5, 600},   {Fn::kStockRemove, 40, 5, 600},  {Fn::kAdd, 4005, 40, 3},
                       {Fn::kRemove, 4005, 40, 3},    {Fn::kStockAdd, 40, 5, 4005},    {Fn::kRefuses, 4005, 2, 40}};
    long differ = 0;
    int bad = 0;
    for (const W &w : cases) {
        std::memcpy(g_memory, wild.data(), kSize);
        g_calls.clear();
        const int got = Ours(w.f, w.a, w.b, w.c);
        const std::vector<u8> ours(g_memory, g_memory + kSize);
        std::memcpy(g_memory, wild.data(), kSize);
        g_calls.clear();
        const int want = Model(w.f, w.a, w.b, w.c);
        long d = 0;
        for (std::size_t i = 0; i < kSize; ++i) {
            d += ours[i] != g_memory[i] ? 1 : 0;
        }
        differ += d;
        bad += (d != 0 || got != want) ? 1 : 0;
    }
    std::memcpy(g_memory, all.data(), kSize);
    std::snprintf(line, sizeof line, "the whole copy outside the domain (good 40, a chain ending in -3, building 4005): "
                  "%d of 9 cases as the model, %ld byte(s) of the whole copy differ", 9 - bad, differ);
    Check(bad == 0, line);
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
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&JAmount));
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitImage, reinterpret_cast<const void *>(&FakeImage));
    WriteJump(kLitCounts, reinterpret_cast<const void *>(&FakeCounts));
    JumpsToOurs();

    // The registrations, as the disassembly gives them.
    struct R {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        ri::Kind kind;
        int marks;
    };
    const R regs[] = {
        {&zr::kStorageAddGoods, "storage_add_goods", 0x4895b0, {0x51, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x56},
         ri::Kind::kStateful, 55},
        {&zr::kStorageRefusesGoods, "storage_refuses_goods", 0x4894e0, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d},
         ri::Kind::kPure, 18},
        {&zr::kCityStockAdd, "city_stock_add", 0x488a80, {0x8b, 0x44, 0x24, 0x0c, 0x56, 0x57, 0x50, 0xe8},
         ri::Kind::kStateful, 6},
        {&zr::kCityStockRemove, "city_stock_remove", 0x488b20, {0x8b, 0x44, 0x24, 0x0c, 0x56, 0x57, 0x50, 0xe8},
         ri::Kind::kStateful, 6},
        {&zr::kStorageRemoveGoods, "storage_remove_goods", 0x489cc0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
         ri::Kind::kStateful, 35},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl 3, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.kind == ri::Kind::kPure ? "pure" : "stateful", x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == ri::Conv::kCdecl &&
                  x.r->convention.args == 3 && x.r->impl.kind == x.kind && x.r->compare.mask == 0xffffffffu &&
                  x.r->branches.count == x.marks,
              line);
    }
    const ri::Replaced &add = zr::kStorageAddGoods, &rem = zr::kStorageRemoveGoods;
    const auto region = [](const ri::Replaced &r, int k, DWORD a, DWORD size, DWORD stride, DWORD count) {
        return k < r.impl.writeCount && r.impl.writes[k].address == a && r.impl.writes[k].size == size &&
               r.impl.writes[k].stride == stride && r.impl.writes[k].count == count;
    };
    bool regions = true;
    for (const ri::Replaced *p : {&add, &rem}) {
        regions = regions && p->impl.writeCount == 5 && region(*p, 0, kLitBuildings + kLitResource, 2, kLitSize, kLitCount) &&
                  region(*p, 1, kLitBuildings + kLitLoads, 2, kLitSize, kLitCount) &&
                  region(*p, 2, kLitOther, 0x90, 0x90, 1) && region(*p, 3, kLitStore, 0x120, 0x120, 1) &&
                  region(*p, 4, kLitCache, kLitCacheSize, kLitCacheSize, 1);
    }
    for (const ri::Replaced *p : {&zr::kCityStockAdd, &zr::kCityStockRemove}) {
        regions = regions && p->impl.writeCount == 2 && region(*p, 0, kLitOther, 0x90, 0x90, 1) &&
                  region(*p, 1, kLitStore, 0x120, 0x120, 1);
    }
    Check(regions, "registrations: putting in and taking out write the good and loads words of the 4,000 records, "
                   "the ledgers (0xfe9844 + 0x90, 0xfeb2ac + 0x120) and the tile image cache (0xd4cfc8 + 207,936); the "
                   "stock functions the ledgers");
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
    Check(calls(add, {{&zr::kBuildingMain, true}, {&zr::kBuildingCostSite, false}, {&zr::kStorageRefusesGoods, true},
                      {&zr::kBuildingStorageAmount, true}, {&zr::kCityStockAdd, true}, {&zr::kStorageSpaceImage, false}}) &&
              calls(rem, {{&zr::kCityStockRemove, true}, {&zr::kStorageSpaceImage, false}}) &&
              calls(zr::kStorageRefusesGoods, {{&zr::kBuildingStorageAmount, true}}) &&
              calls(zr::kCityStockAdd, {{&zr::kBuildingMain, true}, {&zr::kStorageCountsInStock, false}}) &&
              calls(zr::kCityStockRemove, {{&zr::kBuildingMain, true}, {&zr::kStorageCountsInStock, false}}),
          "registrations: the callees (replaced: building_main, building_storage_amount, the query, the ledgers; run "
          "twice: building_cost, storage_space_image, storage_counts_in_stock)");
    const BYTE costBytes[8] = {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x83, 0xfe, 0x06};
    const BYTE imageBytes[8] = {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04};
    const BYTE countsBytes[8] = {0x8b, 0x4c, 0x24, 0x04, 0x33, 0xd2, 0x8d, 0x04};
    Check(zr::kBuildingCostSite.address == kLitCost && std::memcmp(zr::kBuildingCostSite.expect, costBytes, 8) == 0 &&
              zr::kStorageSpaceImage.address == kLitImage &&
              std::memcmp(zr::kStorageSpaceImage.expect, imageBytes, 8) == 0 &&
              zr::kStorageCountsInStock.address == kLitCounts &&
              std::memcmp(zr::kStorageCountsInStock.expect, countsBytes, 8) == 0,
          "sites: building_cost 0x433d50, storage_space_image 0x4898c0, storage_counts_in_stock 0x488bc0");
    Check(zr::kCityStockOther == kLitOther && zr::kCityStockStorehouse == kLitStore && zr::kCityStockGranary == kLitGranary &&
              zr::kTileImageCache == kLitCache && zr::kTileImageCacheSize == kLitCacheSize &&
              zr::kBuildingMapOffset == kLitMapOffset && zr::kBuildingWord40 == kLitWord40 && zr::kBuildingWord4a == kLitWord4a &&
              zr::kBuildingStorageRecord == kLitRecord && zr::kStorageGoodState == 0x0a &&
              zr::kStorageGoodStateWide == 0xc4 && zr::kStorageGoodLimit == 0x34,
          "constants: the implementation's addresses and fields are the disassembly's");

    StockCases();
    RefusesCases();
    AddCases();
    RemoveCases();
    MoreCases();
    RandomCases();
    WholeCopy();

    for (int fi = 0; fi < 5; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char line[400];
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks.total[fi], r.branches.count, &none).c_str());
        Check(none, line);
    }
    Check(!g_marks.outOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
