// Offline test of games/zeus/reimpl/goods_checks: a value in a list of five (0x40d820), the agora's restock flags
// (0x40dd00) and stock flags (0x40e090), a building's stock below its limit (0x40ca40) and its goods added up
// (0x40cd00), its production in percent (0x4a9880), the orchard flag of the day (0x4a98c0) and a storage record's
// building that takes a good (0x5b4780), and the matched layers of a storage space (0x489b50), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with
// fake callees (no game, no DLL). The test places its data at addresses it writes as literals, not the
// implementation's constants.
//
// The callees are recorded (which, their arguments and this, in order): 0x57b190 (al 1 for the goods 1 .. 8), 0x40cac0
// and building_goods_by_kind 0x40cc10 (values by their arguments, with upper bits), science_names 0x4200f0 (a value
// the case sets), building_cost 0x433d50, storage_refuses_goods 0x4894e0 and building_chain_needs_work 0x5b4670
// (answers by their arguments, al 0 with upper bits too), and the farm test 0x4a9680 (al 1 for the six types its
// original answers for, or for every type when a case asks it to). Hand-written cases with the answer and the memory as
// literals; every entry of the four jump tables, by the mark it reaches; random states against a model written from
// the disassembly: the answer (all of eax), all the memory, the callees' calls, and every byte that changed one the
// registration declares. Every branch mark reached. This checks our code against our reading of the original; that it
// is the same as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/goods_checks.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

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
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118;
constexpr DWORD kLitStorages = 0x9214f8, kLitStorageSize = 0x10c, kLitStorageHighest = 0x91ebf0;
constexpr DWORD kLitNoMarkets = 0x902c0c, kLitDayCount = 0x91ec0c, kLitGoodToGet = 0x91ea0c;
constexpr DWORD kLitListCount = 0x10dfda8, kLitList = 0x10dfdac;
constexpr DWORD kLitP = 0xb12cc4, kLitQ = 0xa3fd58, kLitThis = 0xdb68aa;
constexpr DWORD kLitGoodsTable = 0x5e8578, kLitGoodsOther = 0x5e86b0;
constexpr DWORD kLitBuffer = 0x700000; // the caller's five dwords of 0x40d820 (a stack array in the game)
constexpr DWORD kLitGoodFn = 0x57b190, kLitFoodFn = 0x40cac0, kLitKindFn = 0x40cc10, kLitScienceFn = 0x4200f0;
constexpr DWORD kLitCostFn = 0x433d50, kLitRefusesFn = 0x4894e0, kLitChainFn = 0x5b4670, kLitFarmFn = 0x4a9680;

// From 0x400000 to 0x10e0000: the callees' entries, the tables and every building a storage record names here.
constexpr DWORD kLow = 0x400000, kHigh = 0x10e0000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;
char g_debug[200] = "";

u8 *Mem(DWORD address)
{
    if (address < kLow || address >= kHigh) {
        std::printf("FAIL the test touched 0x%08lx, outside its copy of the game's range\n",
                    static_cast<unsigned long>(address));
        std::printf("     in the call (function, arguments): %s\n", g_debug);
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
DWORD Bld(s32 n, DWORD field)
{
    return kLitBuildings + static_cast<u32>(n) * kLitBuildingSize + field;
}
DWORD Rec(u32 i, DWORD field)
{
    return kLitStorages + i * kLitStorageSize + field;
}
template <typename T> T *Ptr(DWORD address)
{
    return reinterpret_cast<T *>(Mem(address));
}

std::mt19937 g_rng(20261219u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the callees

struct Call {
    char who;
    int a, b, c;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && c == o.c;
    }
};
std::vector<Call> g_calls;
u32 g_salt = 0;
u32 g_science = 0;       // what science_names answers
bool g_farmLies = false; // the farm test says yes for every type

u32 Hash(u32 a, u32 b, u32 c)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + 0x1234567u) * 0x27d4eb2fu ^ g_salt * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    return h ^ (h >> 12);
}
// The upper bits of an al-only answer: 0 now and then, else anything.
u32 High(u32 h)
{
    return h % 3u == 0 ? 0u : (h * 0x9e3779b1u) & 0xffffff00u;
}

int __cdecl FakeGood(int good)
{
    g_calls.push_back({'g', good, 0, 0});
    return static_cast<int>(High(Hash(static_cast<u32>(good), 1, 0)) | (good >= 1 && good <= 8 ? 1u : 0u));
}
int __cdecl FakeFood(int building)
{
    g_calls.push_back({'f', building, 0, 0});
    const u32 h = Hash(static_cast<u32>(building), 2, 0);
    return h % 9u == 0 ? static_cast<int>(h) : static_cast<int>(h % 1500u);
}
int __cdecl FakeKind(int building, int good)
{
    g_calls.push_back({'k', building, good, 0});
    const u32 h = Hash(static_cast<u32>(building), static_cast<u32>(good), 3);
    return h % 9u == 0 ? static_cast<int>(h) : static_cast<int>(h % 450u);
}
int __cdecl FakeScience(int flag)
{
    g_calls.push_back({'s', flag, 0, 0});
    return static_cast<int>(g_science);
}
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind, 0});
    const u32 h = Hash(static_cast<u32>(type), static_cast<u32>(kind), 4);
    const u32 r = h % 20u;
    return r == 0 ? 0 : (r == 1 ? -static_cast<int>(h % 50u) - 1 : (r == 2 ? static_cast<int>(h % 1000000u) : static_cast<int>(h % 300u) + 1));
}
int __cdecl FakeRefuses(int building, int amount, int good)
{
    g_calls.push_back({'r', building, amount, good});
    const u32 h = Hash(static_cast<u32>(building), static_cast<u32>(amount), static_cast<u32>(good) + 5u);
    return static_cast<int>(High(h) | (h % 4u == 0 ? 1u : 0u));
}
int __cdecl FakeChain(int building, int good)
{
    g_calls.push_back({'n', building, good, 0});
    const u32 h = Hash(static_cast<u32>(building), static_cast<u32>(good), 6);
    return static_cast<int>(High(h) | ((h >> 7) % 2u));
}
int __thiscall FakeFarm(void *self, int building)
{
    const DWORD at = static_cast<DWORD>(reinterpret_cast<std::uintptr_t>(self)) - core::site::g_imageShift;
    g_calls.push_back({'m', building, static_cast<int>(at), 0});
    const s32 t = Rd<s16>(Bld(building, 0x10));
    const bool yes = g_farmLies || t == 0x1f || t == 0x20 || t == 0x21 || t == 0x23 || t == 0x24 || t == 0xd9;
    return static_cast<int>(High(Hash(static_cast<u32>(building), 7, 0)) | (yes ? 1u : 0u));
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr Part kParts[] = {
    {kLitGoodsTable, kLitGoodsTable + 0x180},
    {kLitBuffer, kLitBuffer + 0x40},
    {0x902c00, 0x902c20},
    {0x91ea00, 0x91ec20},
    {kLitStorages, kLitBuildings + 4000 * kLitBuildingSize + 0x200},
    {kLitQ, kLitQ + 0x80},
    {kLitP, kLitP + 0x80},
    {kLitThis - 0x10, kLitThis + 0x10},
    {kLitListCount, kLitListCount + 0x100},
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
        for (DWORD n = 0; n < w.count; ++n) {
            const DWORD lo = w.address + n * w.stride;
            if (a >= lo && a < lo + w.size) {
                return true;
            }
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

enum Fn { kList, kRestock, kStock, kBelow, kTotal, kProgress, kOrchard, kReceiver, kFns };
const ri::Replaced *Reg(int f)
{
    switch (f) {
    case kList: return &zr::kList5Has;
    case kRestock: return &zr::kAgoraRestockFlags;
    case kStock: return &zr::kAgoraStockFlags;
    case kBelow: return &zr::kBuildingGoodsBelow;
    case kTotal: return &zr::kBuildingGoodsTotal5;
    case kProgress: return &zr::kBuildingProgressPercent;
    case kOrchard: return &zr::kOrchardSeasonFlag;
    default: return &zr::kStorageFindReceiver;
    }
}
const char *const kNames[kFns] = {"list5_has",    "restock_flags", "stock_flags",  "goods_below",
                                  "goods_total_5", "progress_pct",  "orchard_flag", "storage_receiver"};

struct Args {
    int a, b, c, d;
};

int Ours(int f, const Args &x)
{
    void *const self = Ptr<void>(kLitThis);
    switch (f) {
    case kList: return zr::List5Has(x.a, x.b, Ptr<const int>(kLitBuffer));
    case kRestock: return zr::AgoraRestockFlags(x.a, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    case kStock: return zr::AgoraStockFlags(x.a, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    case kBelow: return zr::BuildingGoodsBelow(x.a, x.b, x.c);
    case kTotal: return zr::BuildingGoodsTotal5(x.a);
    case kProgress: return zr::BuildingProgressPercent(nullptr, x.a);
    case kOrchard: return zr::OrchardSeasonFlag(self, x.a);
    default: return zr::StorageFindReceiver(x.a, x.b, x.c, x.d);
    }
}

// --- the models, from the disassembly

// A good's stock slot by the three tables 0x40df84, 0x40dfdc, 0x40e034 (good - 1); -1 for any other.
s32 SlotOf(u32 good)
{
    switch (good) {
    case 1: return 5;
    case 2: return 6;
    case 3: return 4;
    case 4: return 3;
    case 5: return 2;
    case 6: return 1;
    case 7: return 0;
    case 8: return 7;
    case 14: return 0xa;
    case 15: return 0xf;
    case 18: return 0xb;
    case 20: return 9;
    case 21: return 8;
    case 22: return 0x13;
    default: return -1;
    }
}

int ModelList(int v)
{
    for (int i = 0; i < 5; ++i) {
        if (Rd<s32>(kLitBuffer + 4u * static_cast<u32>(i)) == v) {
            return 1;
        }
    }
    return 0;
}

// What 0x40dd00 does on every path it can take: the second and third loops change nothing.
int ModelRestock(int b)
{
    const s32 n = Rd<s32>(kLitListCount);
    for (s32 i = 0; i < n; ++i) {
        if (Rd<u32>(kLitList + 4u * static_cast<u32>(i)) != 0 && Rd<u32>(kLitP) != 0) {
            return Rd<s32>(kLitQ);
        }
    }
    for (s32 i = 0; i < n; ++i) {
        const u32 v = Rd<u32>(kLitList + 4u * static_cast<u32>(i));
        if (v != 0 && SlotOf(v) == -1) {
            Wr<u8>(Bld(b, 0xae), 0xff);
            return Rd<s32>(kLitQ);
        }
    }
    return 0;
}

int ModelStock(int b)
{
    const s32 w8 = Rd<s16>(Bld(b, 0x66)), w9 = Rd<s16>(Bld(b, 0x68)), w10 = Rd<s16>(Bld(b, 0x6a));
    const s32 w11 = Rd<s16>(Bld(b, 0x6c));
    const auto p = [](int k) { return Rd<u32>(kLitP + 4u * static_cast<u32>(k)); };
    const auto set = [b](int slot) {
        Wr<u8>(Bld(b, 0xae), static_cast<u8>(slot));
        return Rd<s32>(kLitQ + 4u * static_cast<u32>(slot));
    };
    if (w8 == 0 && p(8) != 0) {
        return set(8);
    }
    if (w11 == 0 && p(11) != 0) {
        return set(11);
    }
    if (w10 == 0 && p(10) != 0) {
        return set(10);
    }
    if (w9 == 0 && p(9) != 0) {
        return set(9);
    }
    s32 m = 100, s = 0;
    if (p(11) != 0 && w11 < 400) {
        m = w11;
        s = 11;
    }
    if (p(8) != 0 && w8 < 2 * m) {
        m = w8;
        s = 8;
    }
    if (p(10) != 0 && w10 < 2 * m) {
        m = w10;
        s = 10;
    }
    if (p(9) != 0 && w9 < 2 * m) {
        return set(9);
    }
    return s == 0 ? 0 : set(s);
}

int ModelBelow(int b, int good, int flag)
{
    const s32 limit = (flag & 0xff) != 0 ? 400 : 1000;
    if ((FakeGood(good) & 0xff) != 0) {
        const u32 t = static_cast<u32>(FakeFood(b));
        return static_cast<int>((t & 0xffffff00u) | (static_cast<s32>(t) < limit ? 1u : 0u));
    }
    const s32 below = good == 0xf || good == 0x16 || good == 0x12 ? 300 : 200;
    const u32 s = static_cast<u32>(FakeKind(b, good));
    return static_cast<int>((s & 0xffffff00u) | (static_cast<s32>(s) < below ? 1u : 0u));
}

int ModelTotal(int b)
{
    u32 sum = static_cast<u32>(FakeFood(b));
    for (u32 i = 1; i <= 5; ++i) {
        DWORD rec = kLitGoodsTable + i * 52u;
        if (i == 5 && (FakeScience(0) & 0xff) != 0) {
            rec = kLitGoodsOther;
        }
        sum += static_cast<u32>(FakeKind(b, Rd<s32>(rec + 0xc)));
    }
    return static_cast<int>(sum);
}

int ModelProgress(int b)
{
    return Rd<s16>(Bld(b, 0x54)) * 100 / 1920;
}

int ModelOrchard(int b)
{
    if (Rd<u32>(kLitDayCount) != 0) {
        return 0;
    }
    s32 e = -1;
    if ((FakeFarm(Ptr<void>(kLitThis), b) & 0xff) != 0) {
        switch (Rd<s16>(Bld(b, 0x10))) {
        case 0x23: e = 0; break;
        case 0x24: e = 1; break;
        case 0x1f: e = 2; break;
        case 0x20: e = 3; break;
        case 0x21: e = 4; break;
        case 0xd9: e = 5; break;
        default: break;
        }
    }
    if (Rd<u8>(kLitThis + static_cast<u32>(e)) != 0) {
        Wr<u8>(Bld(b, 0xb7), static_cast<u8>(Rd<u8>(Bld(b, 0xb7)) | 0x80));
    }
    return 0;
}

bool ModelAsk(s32 b, s32 k, int amount, u32 &eax)
{
    if ((FakeRefuses(b, 0, k) & 0xff) != 0 || (FakeRefuses(b, amount, k) & 0xff) != 0) {
        return false;
    }
    const u32 r = static_cast<u32>(FakeChain(b, k));
    if ((r & 0xff) == 0) {
        return false;
    }
    eax = (r & 0xffffff00u) | 1u;
    return true;
}
// +0x44 set, +0x20 above 0, +0x14 the value.
bool ModelCommon(s32 b, int value)
{
    return Rd<u8>(Bld(b, 0x44)) != 0 && Rd<s16>(Bld(b, 0x20)) > 0 && static_cast<int>(Rd<u8>(Bld(b, 0x14))) == value;
}
// Not being built, a cost above 0 and the workers * 100 / cost at least 50.
bool ModelStaffed(s32 b, s32 t)
{
    if (Rd<u8>(Bld(b, 0xda)) != 0) {
        return false;
    }
    const s32 c = FakeCost(t, 5);
    return c > 0 && Rd<s16>(Bld(b, 0x40)) * 100 / c >= 50;
}
bool ModelRecord(u32 i, s32 k, int amount, int value, int skip, u32 &eax)
{
    if (Rd<u8>(Rec(i, 8)) == 0) {
        return false;
    }
    const s32 b = Rd<s16>(Rec(i, 4));
    if (b == 0 || b == skip) {
        return false;
    }
    const s32 t = Rd<s16>(Bld(b, 0x10));
    if (t == 0x39) {
        if (Rd<u32>(kLitNoMarkets) != 0 || k <= 0 || k > 8 || !ModelCommon(b, value) || !ModelStaffed(b, t) ||
            Rd<s16>(Bld(b, 0x56)) == 0) {
            return false;
        }
        const u8 s = Rd<u8>(Rec(i, 0xa) + static_cast<u32>(k));
        if (s != 0 && s != 2) {
            return false;
        }
        const s16 lim = Rd<s16>(Rec(i, 0x34) + 2u * static_cast<u32>(k));
        const u16 have = Rd<u16>(Bld(b, 0x56) + 2u * static_cast<u32>(k));
        if (lim <= static_cast<s16>(have)) {
            return false;
        }
        const u32 v = ((static_cast<u32>(k) + static_cast<u32>(b) * 140u) & 0xffff0000u) | (have & 0xff00u) | 1u;
        if (Rd<s16>(Bld(b, 0x114)) <= 0 || lim - Rd<s16>(Bld(b, 0x116)) - static_cast<s16>(have) > 0) {
            eax = v;
            return true;
        }
        return false;
    }
    if (t == 0x3a) {
        if ((k >= 1 && k <= 8 && k != 7) || !ModelCommon(b, value) || !ModelStaffed(b, t)) {
            return false;
        }
        return ModelAsk(b, k, amount, eax);
    }
    if (t == 0x3d || t == 0x3e) {
        if (!ModelCommon(b, value)) {
            return false;
        }
        if (t == 0x3d) {
            const s32 b2 = Rd<s16>(Bld(b, 0x38));
            const s32 t2 = Rd<s16>(Bld(b2, 0x10));
            const s32 v2 = Rd<s16>(Bld(b2, 0x40));
            const s32 c2 = FakeCost(t2, 5);
            if (v2 == 0 || static_cast<s32>(static_cast<u32>(c2) * 100u) / v2 < 50) {
                return false;
            }
        }
        else if (!ModelStaffed(b, t)) {
            return false;
        }
        if (Rd<u8>(Rec(i, 0xc4) + static_cast<u32>(k)) != 7) {
            return false;
        }
        return ModelAsk(b, k, amount, eax);
    }
    return false;
}
int ModelReceiver(int k, int amount, int value, int skip)
{
    if (Rd<s32>(kLitStorageHighest) < 1) {
        return 0;
    }
    for (u32 i = 1;; ++i) {
        u32 eax = 0;
        if (ModelRecord(i, k, amount, value, skip, eax)) {
            return static_cast<int>(eax);
        }
        if (static_cast<s32>(i + 1) > Rd<s32>(kLitStorageHighest)) {
            return static_cast<int>((i + 1) & 0xffffff00u);
        }
    }
}

int Model(int f, const Args &x)
{
    switch (f) {
    case kList: return ModelList(x.a);
    case kRestock: return ModelRestock(x.a);
    case kStock: return ModelStock(x.a);
    case kBelow: return ModelBelow(x.a, x.b, x.c);
    case kTotal: return ModelTotal(x.a);
    case kProgress: return ModelProgress(x.a);
    case kOrchard: return ModelOrchard(x.a);
    default: return ModelReceiver(x.a, x.b, x.c, x.d);
    }
}

// --- one call against the model

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

int RunOurs(int f, const Args &x, std::vector<long> *counts)
{
    const ri::Replaced &reg = *Reg(f);
    ri::BranchProbe probe(reg.branches.count);
    const int r = Ours(f, x);
    if (counts) {
        counts->assign(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            (*counts)[static_cast<std::size_t>(k)] = probe.Count(k);
        }
    }
    g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    return r;
}

bool Against(int f, const Args &x, std::vector<long> *counts = nullptr)
{
    std::snprintf(g_debug, sizeof g_debug, "%s (%d, %d, %d, %d)", kNames[f], x.a, x.b, x.c, x.d);
    const std::vector<u8> before = Save();
    g_calls.clear();
    const int want = Model(f, x);
    const std::vector<u8> wantMemory = Save();
    const std::vector<Call> wantCalls = g_calls;
    Load(before);
    g_calls.clear();
    std::vector<long> mine;
    const int got = RunOurs(f, x, &mine);
    std::vector<long> &t = g_marks[f];
    t.resize(mine.size(), 0);
    for (std::size_t k = 0; k < mine.size(); ++k) {
        t[k] += mine[k];
    }
    if (counts) {
        *counts = mine;
    }
    const std::vector<u8> gotMemory = Save();
    const DWORD differs = Differs(wantMemory, gotMemory, nullptr);
    const DWORD undeclared = Differs(before, gotMemory, Reg(f));
    const bool ok = got == want && differs == 0 && undeclared == 0 && g_calls == wantCalls;
    ++g_compared;
    if (!ok) {
        ++g_wrong;
        if (g_wrong <= 10) {
            std::printf("FAIL %s: ours 0x%x, model 0x%x; memory differs at 0x%lx; undeclared 0x%lx; calls %zu / %zu%s\n",
                        g_debug, static_cast<unsigned>(got), static_cast<unsigned>(want),
                        static_cast<unsigned long>(differs), static_cast<unsigned long>(undeclared), g_calls.size(),
                        wantCalls.size(), g_calls == wantCalls ? "" : " (not the same)");
        }
    }
    Load(before);
    return ok;
}

// --- the states

s16 Word16()
{
    return static_cast<s16>(Rnd(-32768, 32767));
}

void RandomGoodsTable()
{
    for (u32 i = 1; i <= 5; ++i) {
        Wr<s32>(kLitGoodsTable + i * 52u + 0xc, Pick({Rnd(0, 25), Rnd(0, 25), Rnd(-3, 40)}));
    }
    Wr<s32>(kLitGoodsOther + 0xc, Pick({Rnd(0, 25), Rnd(-3, 40)}));
}

void RandomBuilding(s32 b)
{
    Wr<s16>(Bld(b, 0x10), static_cast<s16>(Pick({Rnd(0x39, 0x3e), Rnd(0x39, 0x3e), Pick({0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9}),
                                                 Rnd(0x1e, 0xda), Rnd(0, 300), Word16()})));
    Wr<u8>(Bld(b, 0x14), static_cast<u8>(Pick({Rnd(0, 5), Rnd(0, 255)})));
    Wr<s16>(Bld(b, 0x20), static_cast<s16>(Pick({Rnd(1, 20), Rnd(1, 20), 0, Rnd(-3, 0)})));
    Wr<s16>(Bld(b, 0x38), static_cast<s16>(Rnd(0, 6) ? Rnd(1, 3999) : Rnd(-3, 0)));
    Wr<s16>(Bld(b, 0x40), static_cast<s16>(Pick({Rnd(0, 2000), Rnd(0, 50), 0, -1, Rnd(-50, 50), Word16()})));
    Wr<u8>(Bld(b, 0x44), static_cast<u8>(Rnd(0, 5) ? Rnd(1, 255) : 0));
    Wr<s16>(Bld(b, 0x54), static_cast<s16>(Pick({Rnd(0, 1920), Rnd(-1920, 1920), Word16()})));
    for (u32 s = 0; s < 0x16; ++s) { // the stock words +0x54 .. +0x80
        Wr<s16>(Bld(b, 0x54 + 2 * s), static_cast<s16>(Pick({0, Rnd(1, 600), Rnd(0, 450), Rnd(-100, 100), Word16()})));
    }
    Wr<u8>(Bld(b, 0xae), static_cast<u8>(Rnd(0, 255)));
    Wr<u8>(Bld(b, 0xb7), static_cast<u8>(Rnd(0, 255)));
    Wr<u8>(Bld(b, 0xda), static_cast<u8>(Rnd(0, 5) ? 0 : Rnd(1, 255)));
    Wr<s16>(Bld(b, 0x114), static_cast<s16>(Pick({0, Rnd(-2, 0), Rnd(1, 400), Rnd(1, 400)})));
    Wr<s16>(Bld(b, 0x116), static_cast<s16>(Rnd(0, 400)));
}

void RandomState()
{
    for (s32 b = 0; b < 4000; ++b) {
        RandomBuilding(b);
    }
    for (u32 i = 0; i < 200; ++i) {
        Wr<s16>(Rec(i, 4), static_cast<s16>(Rnd(0, 9) ? Rnd(1, 3999) : Rnd(-3, 0)));
        Wr<u8>(Rec(i, 8), static_cast<u8>(Rnd(0, 5) ? 1 : 0));
        for (u32 g = 0; g < 0x20; ++g) {
            Wr<u8>(Rec(i, 0xa) + g, static_cast<u8>(Pick({0, 2, 0, 2, 1, Rnd(0, 255)})));
            Wr<u8>(Rec(i, 0xc4) + g, static_cast<u8>(Pick({7, 7, 7, Rnd(0, 9)})));
        }
        for (u32 g = 0; g < 0x30; ++g) {
            Wr<s16>(Rec(i, 0x34) + 2 * g, static_cast<s16>(Pick({Rnd(-10, 600), Rnd(0, 600), Word16()})));
        }
    }
    Wr<s32>(kLitStorageHighest, Pick({Rnd(1, 6), Rnd(1, 30), 0, Rnd(-3, 0), Rnd(150, 199)}));
    Wr<u32>(kLitNoMarkets, Rnd(0, 4) ? 0u : static_cast<u32>(Rnd(1, 1000)));
    Wr<u32>(kLitDayCount, Rnd(0, 4) ? 0u : static_cast<u32>(g_rng()));
    for (DWORD a = kLitThis - 1; a <= kLitThis + 5; ++a) {
        Wr<u8>(a, static_cast<u8>(Rnd(0, 1) ? 0 : Rnd(1, 255)));
    }
    Wr<s32>(kLitListCount, Pick({Rnd(1, 8), Rnd(1, 30), 0, Rnd(-2, 0)}));
    for (u32 i = 0; i < 30; ++i) {
        Wr<s32>(kLitList + 4 * i, Pick({0, Rnd(1, 22), Rnd(1, 22), Rnd(1, 30), Rnd(-3, -1), static_cast<int>(g_rng())}));
    }
    for (u32 i = 0; i < 28; ++i) {
        Wr<u32>(kLitP + 4 * i, Rnd(0, 2) ? 0u : static_cast<u32>(g_rng()));
        Wr<u32>(kLitQ + 4 * i, static_cast<u32>(g_rng()));
    }
    for (u32 i = 0; i < 5; ++i) {
        Wr<s32>(kLitBuffer + 4 * i, Pick({-1, Rnd(0, 30), static_cast<int>(g_rng())}));
    }
    RandomGoodsTable();
    g_science = (Rnd(0, 1) ? 0u : static_cast<u32>(g_rng()) & 0xffffff00u) | static_cast<u32>(Pick({0, 1, Rnd(2, 255)}));
}

// Before a call of 0x5b4780: a few records whose buildings mostly pass the checks for this good and value.
void PlantReceiver(Args &x)
{
    const int n = Pick({Rnd(1, 6), Rnd(1, 6), Rnd(1, 6), 0, Rnd(-2, 0), Rnd(7, 12)});
    Wr<s32>(kLitStorageHighest, n);
    const s32 k = x.a;
    for (int i = 1; i <= n && i <= 8; ++i) {
        const u32 r = static_cast<u32>(i);
        Wr<u8>(Rec(r, 8), static_cast<u8>(Rnd(0, 6) ? 1 : 0));
        const s32 b = Rnd(1, 3999);
        Wr<s16>(Rec(r, 4), static_cast<s16>(Rnd(0, 12) ? b : Pick({0, x.d})));
        Wr<s16>(Bld(b, 0x10), static_cast<s16>(Rnd(0, 8) ? Rnd(0x39, 0x3e) : Rnd(0, 200)));
        Wr<u8>(Bld(b, 0x44), static_cast<u8>(Rnd(0, 6) ? 1 : 0));
        Wr<s16>(Bld(b, 0x20), static_cast<s16>(Rnd(0, 6) ? Rnd(1, 9) : Rnd(-1, 0)));
        Wr<u8>(Bld(b, 0x14), static_cast<u8>(Rnd(0, 6) ? x.c & 0xff : Rnd(0, 255)));
        Wr<u8>(Bld(b, 0xda), static_cast<u8>(Rnd(0, 6) ? 0 : 1));
        Wr<s16>(Bld(b, 0x40), static_cast<s16>(Rnd(0, 6) ? Rnd(200, 3000) : Rnd(0, 30)));
        Wr<s16>(Bld(b, 0x56), static_cast<s16>(Rnd(0, 6) ? Rnd(1, 400) : 0));
        Wr<u8>(Rec(r, 0xa) + static_cast<u32>(k), static_cast<u8>(Pick({0, 2, 0, 2, 1, 3})));
        Wr<s16>(Rec(r, 0x34) + 2u * static_cast<u32>(k), static_cast<s16>(Rnd(0, 600)));
        Wr<s16>(Bld(b, 0x56) + 2u * static_cast<u32>(k), static_cast<s16>(Rnd(0, 6) ? Rnd(0, 300) : Word16()));
        Wr<s16>(Bld(b, 0x114), static_cast<s16>(Pick({0, Rnd(1, 400), Rnd(1, 400)})));
        Wr<s16>(Bld(b, 0x116), static_cast<s16>(Rnd(0, 400)));
        Wr<u8>(Rec(r, 0xc4) + static_cast<u32>(k), static_cast<u8>(Rnd(0, 6) ? 7 : 6));
        const s32 b2 = Rnd(1, 3999);
        Wr<s16>(Bld(b, 0x38), static_cast<s16>(b2));
        Wr<s16>(Bld(b2, 0x40), static_cast<s16>(Pick({0, -1, Rnd(1, 20), Rnd(1, 20), Rnd(-20, 20)})));
    }
}

void RandomCases()
{
    for (int e = 0; e < 12; ++e) {
        RandomState();
        g_salt = static_cast<u32>(e);
        for (int i = 0; i < 300; ++i) {
            const int b = Rnd(0, 3999);
            Against(kList, Args{Pick({Rnd(-2, 40), -1, static_cast<int>(g_rng())}), static_cast<int>(g_rng()), 0, 0});
            if (i % 50 == 0) {
                for (u32 j = 0; j < 5; ++j) {
                    Wr<s32>(kLitBuffer + 4 * j, Pick({-1, Rnd(0, 30)}));
                }
            }
            if (i % 3 == 0) {
                Wr<s32>(kLitListCount, Pick({Rnd(1, 8), Rnd(1, 4), 0, Rnd(-2, 0)}));
                for (u32 j = 0; j < 8; ++j) {
                    Wr<s32>(kLitList + 4 * j, Pick({0, Rnd(1, 22), Rnd(1, 22), Rnd(1, 30), Rnd(-3, -1)}));
                }
                Wr<u32>(kLitP, Rnd(0, 2) ? 0u : static_cast<u32>(Rnd(1, 9)));
            }
            Against(kRestock, Args{b, 0, 0, 0});
            if (i % 2 == 0) {
                for (u32 s = 0; s < 4; ++s) {
                    Wr<s16>(Bld(b, 0x66 + 2 * s), static_cast<s16>(Pick({0, 0, Rnd(1, 600), Rnd(-100, 100), Rnd(0, 250)})));
                    Wr<u32>(kLitP + 0x20 + 4 * s, Rnd(0, 2) ? 0u : static_cast<u32>(Rnd(1, 9)));
                }
            }
            Against(kStock, Args{b, 0, 0, 0});
            Against(kBelow, Args{b, Pick({Rnd(1, 8), 0xf, 0x16, 0x12, Rnd(0, 30), Rnd(-3, 0)}),
                                 Pick({0, 1, 0x100, 0x101, static_cast<int>(g_rng())}), 0});
            if (i % 10 == 0) {
                RandomGoodsTable();
                g_science = (Rnd(0, 1) ? 0u : static_cast<u32>(g_rng()) & 0xffffff00u) | static_cast<u32>(Pick({0, 1}));
            }
            Against(kTotal, Args{b, 0, 0, 0});
            Against(kProgress, Args{b, 0, 0, 0});
            if (i % 4 == 0) {
                Wr<u32>(kLitDayCount, Rnd(0, 4) ? 0u : 1u);
                for (DWORD a = kLitThis - 1; a <= kLitThis + 5; ++a) {
                    Wr<u8>(a, static_cast<u8>(Rnd(0, 1) ? 0 : Rnd(1, 255)));
                }
                Wr<s16>(Bld(b, 0x10), static_cast<s16>(Pick({0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9, Rnd(0x1e, 0xda)})));
            }
            g_farmLies = Rnd(0, 7) == 0;
            Against(kOrchard, Args{b, 0, 0, 0});
            g_farmLies = false;
            Args r{Pick({Rnd(1, 8), Rnd(1, 8), 7, 0, Rnd(-3, -1), Rnd(9, 20)}), Pick({0, Rnd(1, 400)}), Rnd(0, 3),
                   Pick({0, Rnd(1, 3999)})};
            PlantReceiver(r);
            Against(kReceiver, r);
        }
    }
}

// --- hand-written cases and every entry of the jump tables

std::vector<u8> g_clean;

void HandCases()
{
    Load(g_clean);
    // The list of five.
    const s32 five[5] = {3, -1, 9, 9, 40};
    for (u32 i = 0; i < 5; ++i) {
        Wr<s32>(kLitBuffer + 4 * i, five[i]);
    }
    Check(zr::List5Has(9, 77, Ptr<const int>(kLitBuffer)) == 1 && zr::List5Has(40, 0, Ptr<const int>(kLitBuffer)) == 1 &&
              zr::List5Has(4, 0, Ptr<const int>(kLitBuffer)) == 0 && zr::List5Has(-1, 0, Ptr<const int>(kLitBuffer)) == 1,
          "list5_has: 9, 40 and -1 found, 4 not; eax 1 or 0");

    // Restock: a list (7, 12) with p[0] 0: 12 has no slot: +0xae = 0xff, q[0] returned.
    Load(g_clean);
    Wr<s32>(kLitListCount, 2);
    Wr<s32>(kLitList, 7);
    Wr<s32>(kLitList + 4, 12);
    Wr<u32>(kLitP, 0);
    Wr<u32>(kLitQ, 0x12345678u);
    Wr<u8>(Bld(33, 0xae), 4);
    int r = zr::AgoraRestockFlags(33, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    Check(r == 0x12345678 && Rd<u8>(Bld(33, 0xae)) == 0xff, "restock_flags: a good without a slot: +0xae 0xff, q[0]");
    Wr<u32>(kLitP, 5);
    Wr<u8>(Bld(33, 0xae), 4);
    r = zr::AgoraRestockFlags(33, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    Check(r == 0x12345678 && Rd<u8>(Bld(33, 0xae)) == 4, "restock_flags: p[0] not 0: q[0], nothing written");
    Wr<u32>(kLitP, 0);
    Wr<s32>(kLitList + 4, 8);
    r = zr::AgoraRestockFlags(33, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    Check(r == 0 && Rd<u8>(Bld(33, 0xae)) == 4, "restock_flags: every good with a slot: 0, nothing written");

    // Stock flags.
    Load(g_clean);
    for (u32 k = 0; k < 28; ++k) {
        Wr<u32>(kLitQ + 4 * k, 0x100u + k);
    }
    Wr<u32>(kLitP + 0x20, 1);
    Wr<s16>(Bld(40, 0x66), 0);
    r = zr::AgoraStockFlags(40, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    Check(r == 0x108 && Rd<u8>(Bld(40, 0xae)) == 8, "stock_flags: stock 8 empty and wanted: slot 8, q[8]");
    Wr<s16>(Bld(40, 0x66), 250);
    Wr<s16>(Bld(40, 0x6c), 120);
    Wr<s16>(Bld(40, 0x68), 5);
    Wr<s16>(Bld(40, 0x6a), 5);
    Wr<u32>(kLitP + 0x2c, 1);
    r = zr::AgoraStockFlags(40, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    Check(r == 0x10b && Rd<u8>(Bld(40, 0xae)) == 0xb,
          "stock_flags: stock 11 120 (below 400), stock 8 250 (not below 240): slot 0xb");
    Wr<u32>(kLitP + 0x2c, 0);
    Wr<u32>(kLitP + 0x20, 0);
    Wr<u8>(Bld(40, 0xae), 0x55);
    r = zr::AgoraStockFlags(40, Ptr<const int>(kLitP), Ptr<const int>(kLitQ));
    Check(r == 0 && Rd<u8>(Bld(40, 0xae)) == 0x55, "stock_flags: nothing wanted: 0, nothing written");

    // Progress: 960 / 1920 * 100 = 50; -1 * 100 / 1920 rounds to 0; -1920 is -100.
    Wr<s16>(Bld(7, 0x54), 960);
    Wr<s16>(Bld(8, 0x54), -1);
    Wr<s16>(Bld(9, 0x54), -1920);
    Check(zr::BuildingProgressPercent(nullptr, 7) == 50 && zr::BuildingProgressPercent(nullptr, 8) == 0 &&
              zr::BuildingProgressPercent(nullptr, 9) == -100,
          "progress_pct: 960 -> 50, -1 -> 0, -1920 -> -100");

    // The orchard flag: type 0x24 picks this + 1.
    Load(g_clean);
    Wr<u32>(kLitDayCount, 0);
    Wr<s16>(Bld(12, 0x10), 0x24);
    Wr<u8>(kLitThis + 1, 3);
    Wr<u8>(Bld(12, 0xb7), 0x05);
    g_calls.clear();
    r = zr::OrchardSeasonFlag(Ptr<void>(kLitThis), 12);
    Check(r == 0 && Rd<u8>(Bld(12, 0xb7)) == 0x85 && g_calls.size() == 1 && g_calls[0] == Call{'m', 12, 0xdb68aa, 0},
          "orchard_flag: type 0x24, its byte (this + 1) set: bit 7 of +0xb7; 0x4a9680 called with this 0xdb68aa");
    Wr<s16>(Bld(13, 0x10), 0x30); // not a farm: this - 1
    Wr<u8>(kLitThis - 1, 1);
    r = zr::OrchardSeasonFlag(Ptr<void>(kLitThis), 13);
    Check(r == 0 && (Rd<u8>(Bld(13, 0xb7)) & 0x80) != 0, "orchard_flag: not a farm: the byte at this - 1 read");

    // A storage record for type 0x3a and good 7.
    Load(g_clean);
    Wr<s32>(kLitStorageHighest, 1);
    Wr<u8>(Rec(1, 8), 1);
    Wr<s16>(Rec(1, 4), 0);
    r = zr::StorageFindReceiver(7, 10, 0, 0);
    Check(r == 0, "storage_receiver: no building on the one record: al 0, eax the counter 2 with al cleared (0)");
    Wr<s32>(kLitStorageHighest, 0x2ff);
    r = zr::StorageFindReceiver(7, 10, 0, 0);
    Check(r == 0x300, "storage_receiver: 0x2ff records, none takes it: eax 0x300 (the counter, al cleared)");
    Wr<s32>(kLitStorageHighest, 0);
    Check(zr::StorageFindReceiver(7, 10, 0, 0) == 0, "storage_receiver: no record: 0");
}

void TableEntries()
{
    // 0x40dd00: one good in the list, p[0] 0: each table's entry reaches its target's mark.
    const int markA[22] = {19, 20, 18, 17, 16, 15, 14, 21, 28, 28, 28, 28, 28, 24, 26, 28, 28, 25, 28, 23, 22, 27};
    long wrong = 0, tried = 0;
    for (int v = -1; v <= 23; ++v) {
        Load(g_clean);
        Wr<s32>(kLitListCount, 1);
        Wr<s32>(kLitList, v);
        Wr<u32>(kLitP, 0);
        std::vector<long> c;
        if (!Against(kRestock, Args{5, 0, 0, 0}, &c)) {
            ++wrong;
            continue;
        }
        ++tried;
        if (v == 0) {
            wrong += c[10] == 1 && c[35] == 1 && c[59] == 1 ? 0 : 1;
            continue;
        }
        const bool past = v < 1 || v > 22;
        const int a = past ? 12 : markA[v - 1];
        if (c[static_cast<std::size_t>(a)] != 1 || c[static_cast<std::size_t>(past ? 37 : a + 25)] != 1 ||
            c[static_cast<std::size_t>(past ? 61 : a + 49)] != 1) {
            ++wrong;
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "restock_flags: every entry of the three tables (goods -1 .. 23): %ld tried, %ld wrong",
                  tried, wrong);
    Check(wrong == 0 && tried == 25, line);

    // 0x4a98c0: the farm test saying yes for any type; the six types' marks, the others none of the table's.
    wrong = 0;
    for (int t = 0x1e; t <= 0xda; ++t) {
        Load(g_clean);
        Wr<u32>(kLitDayCount, 0);
        Wr<s16>(Bld(20, 0x10), static_cast<s16>(t));
        for (DWORD a = kLitThis - 1; a <= kLitThis + 5; ++a) {
            Wr<u8>(a, static_cast<u8>(a - kLitThis + 2)); // this - 1 holds 1, this + k holds k + 2
        }
        g_farmLies = true;
        std::vector<long> c;
        const bool ok = Against(kOrchard, Args{20, 0, 0, 0}, &c);
        g_farmLies = false;
        int want = -1;
        switch (t) {
        case 0x1f: want = 5; break;
        case 0x20: want = 6; break;
        case 0x21: want = 7; break;
        case 0x23: want = 8; break;
        case 0x24: want = 9; break;
        case 0xd9: want = 10; break;
        default: break;
        }
        long table = 0;
        for (int k = 5; k <= 10; ++k) {
            table += c[static_cast<std::size_t>(k)];
        }
        const std::size_t other = t < 0x1f || t > 0xd9 ? 13 : 14; // past the table, or its default
        if (!ok || (want >= 0 ? c[static_cast<std::size_t>(want)] != 1 || table != 1
                              : table != 0 || c[other] != 1)) {
            ++wrong;
        }
    }
    std::snprintf(line, sizeof line, "orchard_flag: the types 0x1e .. 0xda through the two-level table, %ld wrong", wrong);
    Check(wrong == 0, line);

    // 0x5b4780: the types 0x38 .. 0x3f on the first record.
    wrong = 0;
    const int markT[8] = {8, 10, 11, 12, 12, 13, 13, 8};
    for (int t = 0x38; t <= 0x3f; ++t) {
        Load(g_clean);
        Wr<s32>(kLitStorageHighest, 1);
        Wr<u8>(Rec(1, 8), 1);
        Wr<s16>(Rec(1, 4), 50);
        Wr<s16>(Bld(50, 0x10), static_cast<s16>(t));
        std::vector<long> c;
        if (!Against(kReceiver, Args{3, 1, 0, 0}, &c) || c[static_cast<std::size_t>(markT[t - 0x38])] != 1) {
            ++wrong;
        }
    }
    std::snprintf(line, sizeof line, "storage_receiver: the types 0x38 .. 0x3f through the table, %ld wrong", wrong);
    Check(wrong == 0, line);
}

#if defined(ZEUS_MATCHED_TESTS)
void MatchedCases()
{
    long wrong = 0, n = 0;
    const auto model = [](int x) { return x == 400 ? 3 : (x >= 300 && x < 400 ? 2 : (x >= 200 && x < 300 ? 1 : 0)); };
    for (int x = -10; x <= 1000; ++x, ++n) {
        wrong += zr::matched::space_layers(x) == model(x) ? 0 : 1;
    }
    for (int x : {0x7fffffff, static_cast<int>(0x80000000u), 199, 200, 299, 300, 399, 400, 401}) {
        wrong += zr::matched::space_layers(x) == model(x) ? 0 : 1;
        ++n;
    }
    char line[200];
    std::snprintf(line, sizeof line, "space_layers (matched): %ld values, %ld wrong", n, wrong);
    Check(wrong == 0, line);
}
#endif

std::string Unreached(const std::vector<long> &t, int n)
{
    std::string s;
    for (int k = 0; k < n; ++k) {
        if (static_cast<std::size_t>(k) >= t.size() || t[static_cast<std::size_t>(k)] == 0) {
            s += " " + std::to_string(k);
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
    WriteJump(kLitGoodFn, reinterpret_cast<const void *>(&FakeGood));
    WriteJump(kLitFoodFn, reinterpret_cast<const void *>(&FakeFood));
    WriteJump(kLitKindFn, reinterpret_cast<const void *>(&FakeKind));
    WriteJump(kLitScienceFn, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kLitCostFn, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitRefusesFn, reinterpret_cast<const void *>(&FakeRefuses));
    WriteJump(kLitChainFn, reinterpret_cast<const void *>(&FakeChain));
    WriteJump(kLitFarmFn, reinterpret_cast<const void *>(&FakeFarm));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    g_clean = Save();

    // The registrations, as the disassembly gives them.
    struct R {
        int f;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args;
        ri::Kind kind;
        int marks;
    };
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::Kind S = ri::Kind::kStateful, P = ri::Kind::kPure;
    const R regs[] = {
        {kList, 0x40d820, {0x8b, 0x4c, 0x24, 0x0c, 0x8b, 0x54, 0x24, 0x04}, C, 3, P, 4},
        {kRestock, 0x40dd00, {0x51, 0x53, 0x8b, 0x1d, 0xa8, 0xfd, 0x0d, 0x01}, C, 3, S, 82},
        {kStock, 0x40e090, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, C, 3, S, 39},
        {kBelow, 0x40ca40, {0x8a, 0x44, 0x24, 0x0c, 0x56, 0x8b, 0x74, 0x24}, C, 3, S, 8},
        {kTotal, 0x40cd00, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x53}, C, 1, S, 6},
        {kProgress, 0x4a9880, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, T, 1, P, 0},
        {kOrchard, 0x4a98c0, {0xa1, 0x0c, 0xec, 0x91, 0x00, 0x53, 0x85, 0xc0}, T, 1, S, 15},
        {kReceiver, 0x5b4780, {0x83, 0xec, 0x0c, 0x8b, 0x0d, 0xf0, 0xeb, 0x91}, C, 4, S, 99},
    };
    for (const R &x : regs) {
        const ri::Replaced &r = *Reg(x.f);
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %d arguments, the whole eax, %d marks", kNames[x.f],
                      static_cast<unsigned long>(x.address), x.args, x.marks);
        Check(std::strcmp(r.name, kNames[x.f]) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == 0xffffffffu && r.branches.count == x.marks,
              line);
    }
#if defined(ZEUS_MATCHED_TESTS)
    {
        const ri::Replaced &r = zr::kSpaceLayers;
        const BYTE b[8] = {0x8b, 0x44, 0x24, 0x04, 0x3d, 0x90, 0x01, 0x00};
        Check(std::strcmp(r.name, "space_layers") == 0 && r.address == 0x489b50 && std::memcmp(r.expect, b, 8) == 0 &&
                  r.convention.conv == C && r.convention.args == 1 && r.impl.kind == P &&
                  r.compare.mask == 0xffffffffu && r.branches.count == 0 && r.calls.count == 0,
              "registration: space_layers 0x489b50 (matched), 1 argument, pure, the whole eax, no marks");
    }
#endif
    const auto has = [](const ri::Replaced &r, DWORD a, DWORD size, DWORD stride, DWORD count) {
        for (int k = 0; k < r.impl.writeCount; ++k) {
            const ri::Region &w = r.impl.writes[k];
            if (w.address == a && w.size == size && (count <= 1 ? w.count <= 1 : w.stride == stride && w.count == count)) {
                return true;
            }
        }
        return false;
    };
    Check(zr::kAgoraRestockFlags.impl.writeCount == 1 &&
              has(zr::kAgoraRestockFlags, kLitBuildings + 0xae, 1, kLitBuildingSize, 4000) &&
              zr::kAgoraStockFlags.impl.writeCount == 1 &&
              has(zr::kAgoraStockFlags, kLitBuildings + 0xae, 1, kLitBuildingSize, 4000),
          "restock_flags and stock_flags declare every building's +0xae");
    Check(zr::kOrchardSeasonFlag.impl.writeCount == 1 &&
              has(zr::kOrchardSeasonFlag, kLitBuildings + 0xb7, 1, kLitBuildingSize, 4000),
          "orchard_flag declares every building's +0xb7");
    Check(zr::kBuildingGoodsBelow.impl.writeCount == 1 && has(zr::kBuildingGoodsBelow, kLitGoodToGet, 4, 0, 1) &&
              zr::kBuildingGoodsTotal5.impl.writeCount == 1 && has(zr::kBuildingGoodsTotal5, kLitGoodToGet, 4, 0, 1) &&
              zr::kStorageFindReceiver.impl.writeCount == 1 && has(zr::kStorageFindReceiver, kLitGoodToGet, 4, 0, 1),
          "goods_below, goods_total_5 and storage_receiver declare only the dword at 0x91ea0c");
    const auto callee = [](const ri::Replaced &r, int k, ri::CalleeKind kind, DWORD address) {
        if (k >= r.calls.count || r.calls.list[k].kind != kind) {
            return false;
        }
        const ri::Callee &c = r.calls.list[k];
        return kind == ri::CalleeKind::kTwice ? c.site && c.site->address == address
                                              : c.replaced && c.replaced->address == address;
    };
    const ri::CalleeKind tw = ri::CalleeKind::kTwice, ou = ri::CalleeKind::kOurs;
    Check(zr::kBuildingGoodsBelow.calls.count == 3 && callee(zr::kBuildingGoodsBelow, 0, tw, kLitGoodFn) &&
              callee(zr::kBuildingGoodsBelow, 1, tw, kLitFoodFn) && callee(zr::kBuildingGoodsBelow, 2, ou, kLitKindFn) &&
              zr::kBuildingGoodsTotal5.calls.count == 3 && callee(zr::kBuildingGoodsTotal5, 0, tw, kLitFoodFn) &&
              callee(zr::kBuildingGoodsTotal5, 1, tw, kLitScienceFn) &&
              callee(zr::kBuildingGoodsTotal5, 2, ou, kLitKindFn) && zr::kOrchardSeasonFlag.calls.count == 1 &&
              callee(zr::kOrchardSeasonFlag, 0, tw, kLitFarmFn) && zr::kStorageFindReceiver.calls.count == 3 &&
              callee(zr::kStorageFindReceiver, 0, tw, kLitCostFn) &&
              callee(zr::kStorageFindReceiver, 1, ou, kLitRefusesFn) &&
              callee(zr::kStorageFindReceiver, 2, ou, kLitChainFn) && zr::kList5Has.calls.count == 0 &&
              zr::kAgoraRestockFlags.calls.count == 0 && zr::kAgoraStockFlags.calls.count == 0 &&
              zr::kBuildingProgressPercent.calls.count == 0,
          "registrations: the callees (run twice: 0x57b190, 0x40cac0, 0x4200f0, 0x4a9680, 0x433d50; ours: 0x40cc10, "
          "0x4894e0, 0x5b4670)");
    const BYTE farm[8] = {0x8b, 0x54, 0x24, 0x04, 0x8d, 0x04, 0xd5, 0x00};
    Check(zr::kBuildingIsFarmSite.address == kLitFarmFn &&
              std::strcmp(zr::kBuildingIsFarmSite.name, "building_is_farm_4a9680") == 0 &&
              std::memcmp(zr::kBuildingIsFarmSite.expect, farm, 8) == 0,
          "site: building_is_farm_4a9680 0x4a9680");

    HandCases();
#if defined(ZEUS_MATCHED_TESTS)
    MatchedCases();
#endif
    for (auto &t : g_marks) { // the hand-written cases count no marks
        t.clear();
    }
    TableEntries();
    Load(g_clean);
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int f = 0; f < kFns; ++f) {
        const ri::Replaced *r = Reg(f);
        char text[600];
        const std::string unreached = Unreached(g_marks[f], r->branches.count);
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r->name,
                      r->branches.count, unreached.c_str());
        Check(unreached == " none", text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
