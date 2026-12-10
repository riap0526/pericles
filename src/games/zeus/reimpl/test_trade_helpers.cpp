// Offline test of games/zeus/reimpl/trade_helpers: the helpers of the trade caravan and the trade ship (whether a
// foreign city imports a good, whether a storage building takes or gives a good, buying and selling one load, paying
// for an import, the trader's record, the check of the storage building a trader goes to) against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift)
// with fake callees (no game, no DLL). The test places its data at addresses it writes as literals (not the
// implementation's constants).
//
// Every callee is a fake at its address, recorded (which, and its arguments, in order): those still the original's
// (building_cost 0x433d50, city_can_export_goods 0x5b92e0, map_has_road_access 0x4a3b40) and the replaced ones (here
// fakes as well, so that the test chooses their answers, with other bits than al set where only al is the answer).
// Hand-written cases with the whole eax and the memory as literals; random states against a model written a second
// way (by what each function means) that calls the same fakes: the result, the calls and the memory must be the same,
// and every byte that changed must be one the registration declares. Every branch mark reached. This checks our code
// against our reading of the original; that it is the same as the original is shown by the comparison with the exe's
// own code and in the game.
#include "games/zeus/reimpl/trade_helpers.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/storage_goods.h"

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

int g_failed = 0;

void Check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++g_failed;
    }
}

// The game's addresses as the disassembly has them, written here again on purpose.
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingCount = 4000;
constexpr DWORD kLitFigures = 0xdbd788, kLitFigureSize = 0x184, kLitFigureCount = 2000;
constexpr DWORD kLitStorages = 0x9214f8, kLitStorageSize = 0x10c, kLitStorageCount = 200;
constexpr DWORD kLitTraders = 0x8f9860, kLitTraderSize = 0x58, kLitTraderCount = 100;
constexpr DWORD kLitCities = 0x8fbac0, kLitCitySize = 0x23c;
constexpr DWORD kLitMoney = 0xfe6a64, kLitIncome = 0xfe96bc, kLitExpense = 0xfe96c4, kLitPrice = 0x65b9b0;
constexpr DWORD kLitShipGood = 0xfeaeec, kLitShipOn = 0x782cec, kLitExportable = 0x1607ddc, kLitImportable = 0x1607d4c;
constexpr DWORD kLitRoadResult = 0xf13940, kLitWalkOffset = 0xda2418, kLitGoodToGet = 0x91ea0c;
constexpr DWORD kLitStockOther = 0xfe9844, kLitStockStore = 0xfeb2ac, kLitTileCache = 0xd4cfc8;
constexpr DWORD kLitMain = 0x49b920, kLitRefuses = 0x4894e0, kLitQuota = 0x5b8e00, kLitImport = 0x5b9930;
constexpr DWORD kLitExport = 0x5b92e0, kLitCost = 0x433d50, kLitAmount = 0x48afa0, kLitRemove = 0x489cc0;
constexpr DWORD kLitAdd = 0x4895b0, kLitPay = 0x5b9da0, kLitSellInto = 0x5b9990, kLitBuyFrom = 0x5b9610;
constexpr DWORD kLitSellTo = 0x5b8ee0, kLitRoad = 0x4a3b40;

// The copy of the game's range: from the image's base to past the two arrays of 22 dwords.
constexpr DWORD kLow = 0x400000, kHigh = 0x1610000, kSize = kHigh - kLow;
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
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD SA(int storage, DWORD field)
{
    return kLitStorages + static_cast<u32>(storage) * kLitStorageSize + field;
}
DWORD TA(int trader, DWORD field)
{
    return kLitTraders + static_cast<u32>(trader) * kLitTraderSize + field;
}
DWORD CA(int city, DWORD field)
{
    return kLitCities + static_cast<u32>(city) * kLitCitySize + field;
}

// --- the callees

struct Call {
    char who;
    int a, b, c, d, e;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b && c == o.c && d == o.d && e == o.e;
    }
};
std::vector<Call> g_calls;

u32 g_salt = 0;
int g_yes = 6; // a yes / no answer is yes for about one in g_yes of the argument lists
u32 Mix(u32 a, u32 b, u32 c, u32 d = 0)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + g_salt) * 0xc2b2ae35u ^ (d + 0x165667b1u) * 0x27d4eb2fu;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}
// An al answer with the other bits of eax set too.
int Al(u32 h, bool yes)
{
    return static_cast<int>((h & 0xffffff00u) | (yes ? 1u : 0u));
}
// A test-eax answer: 0, 1, or a number whose al is 0.
int Eax(u32 h, bool yes)
{
    return yes ? static_cast<int>((h >> 8) % 3u == 0 ? 0x100u : 1u) : 0;
}

int __cdecl FakeMain(int b)
{
    g_calls.push_back({'m', b, 0, 0, 0, 0});
    const s16 p = Rd<s16>(BA(b, 0x38));
    return p > 0 ? p : b;
}
int __cdecl FakeRefuses(int b, int loads, int good)
{
    g_calls.push_back({'f', b, loads, good, 0, 0});
    const u32 h = Mix(static_cast<u32>(b), static_cast<u32>(loads), static_cast<u32>(good), 1);
    return Al(h, h % 5u == 0);
}
int __cdecl FakeQuota(int b, int figure, int good, int mode, int unused)
{
    g_calls.push_back({'q', b, figure, good, mode, unused});
    const u32 h = Mix(static_cast<u32>(b), static_cast<u32>(figure), static_cast<u32>(good), static_cast<u32>(mode));
    return Al(h, h % 5u == 0);
}
int __cdecl FakeImport(int city, int good)
{
    g_calls.push_back({'i', city, good, 0, 0, 0});
    const u32 h = Mix(static_cast<u32>(city), static_cast<u32>(good), 2);
    return Eax(h, h % 3u == 0);
}
int __cdecl FakeExport(int city, int good)
{
    g_calls.push_back({'e', city, good, 0, 0, 0});
    const u32 h = Mix(static_cast<u32>(city), static_cast<u32>(good), 3);
    return Eax(h, h % 3u == 0);
}
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind, 0, 0, 0});
    const u32 h = Mix(static_cast<u32>(type), static_cast<u32>(kind), 4);
    switch (h % 8u) {
    case 0: return 0;
    case 1: return -static_cast<int>((h >> 8) % 50u);
    default: return 1 + static_cast<int>((h >> 8) % 300u);
    }
}
int __cdecl FakeAmount(int b, int good)
{
    g_calls.push_back({'a', b, good, 0, 0, 0});
    const u32 h = Mix(static_cast<u32>(b), static_cast<u32>(good), 5);
    switch (h % 6u) {
    case 0: return static_cast<int>((h >> 8) % 6u) * 100 - 1;
    case 1: return static_cast<int>((h >> 8) % 6u) * 100;
    case 2: return 0;
    default: return static_cast<int>((h >> 8) % 900u) - 50;
    }
}
int __cdecl FakeRemove(int b, int good, int loads)
{
    g_calls.push_back({'r', b, good, loads, 0, 0});
    return static_cast<int>(Mix(static_cast<u32>(b), static_cast<u32>(good), 6));
}
int __cdecl FakeAdd(int b, int good, int loads)
{
    g_calls.push_back({'d', b, good, loads, 0, 0});
    const u32 h = Mix(static_cast<u32>(b), static_cast<u32>(good), static_cast<u32>(loads), 7);
    return h % 3u == 0 ? static_cast<int>(h % 300u) : loads;
}
int __cdecl FakePay(int unused, int good)
{
    g_calls.push_back({'p', unused, good, 0, 0, 0});
    return static_cast<int>(Mix(static_cast<u32>(unused), static_cast<u32>(good), 8));
}
// The two questions of the storage building: the "can sell into" one moves the building's rotating byte on (the
// caller must read it again after the call), as the original's may.
int g_askMode = 0; // 0 by the arguments, 1 both no, 2 both yes
int Ask(char who, int figure, int b, int city)
{
    g_calls.push_back({who, figure, b, city, 0, 0});
    const u32 h = Mix(static_cast<u32>(figure), static_cast<u32>(b), static_cast<u32>(city), who == 's' ? 9u : 10u);
    if (g_askMode != 0) {
        return g_askMode == 2 ? 1 : 0;
    }
    return Eax(h, h % 2u == 0);
}
int __cdecl FakeSellInto(int figure, int b, int city)
{
    const int r = Ask('s', figure, b, city);
    const u32 s = Rd<u8>(BA(b, 0xd1));
    if (s < kLitStorageCount) {
        Wr<u8>(SA(static_cast<int>(s), 0x2e), static_cast<u8>(Rd<u8>(SA(static_cast<int>(s), 0x2e)) + 3u));
    }
    return r;
}
int __cdecl FakeBuyFrom(int figure, int b, int city)
{
    return Ask('b', figure, b, city);
}
// "Can sell to": no when the building's storage record has state 6 for the good (as the original's), else by the
// arguments, about one in g_yes.
int __cdecl FakeSellTo(int figure, int b, int good, int city)
{
    g_calls.push_back({'t', figure, b, good, city, 0});
    const u32 h = Mix(static_cast<u32>(figure), static_cast<u32>(b), static_cast<u32>(good), static_cast<u32>(city) + 11u);
    const u32 s = Rd<u8>(BA(b, 0xd1));
    if (Rd<u8>(SA(static_cast<int>(s), 0xc4 + static_cast<u32>(good))) == 6) {
        return Al(h, false);
    }
    return Al(h, h % static_cast<u32>(g_yes) == 0);
}
int g_roadMode = 0; // 0 by the arguments, 1 always no, 2 always yes
int __cdecl FakeRoad(int x, int y, int size)
{
    g_calls.push_back({'o', x, y, size, 0, 0});
    const u32 h = Mix(static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size), 12);
    bool yes = h % 2u == 0;
    if (g_roadMode != 0) {
        yes = g_roadMode == 2;
    }
    if (!yes) {
        return 0;
    }
    Wr<u32>(kLitRoadResult, 0x51000000u + static_cast<u32>(y) * 3u);
    Wr<u32>(kLitRoadResult + 4, 0x62000000u + static_cast<u32>(x) * 5u);
    return static_cast<int>(1u + (h & 0x7fu));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory the cases set and check

struct Part {
    DWORD low, high;
};
constexpr int kTown = 120; // the buildings and figures the random states fill
// Also the last buildings and figures of their arrays and the few past them, and cities 0 .. 63.
constexpr int kLastBuildings = 3990, kLastFigures = 1990, kCities = 64;
constexpr Part kParts[] = {
    {kLitBuildings - 3 * kLitBuildingSize, kLitBuildings + kTown * kLitBuildingSize},
    {kLitBuildings + kLastBuildings * kLitBuildingSize, kLitBuildings + (kLitBuildingCount + 4) * kLitBuildingSize},
    {kLitFigures - 3 * kLitFigureSize, kLitFigures + kTown * kLitFigureSize},
    {kLitFigures + kLastFigures * kLitFigureSize, kLitFigures + (kLitFigureCount + 4) * kLitFigureSize},
    {kLitStorages, kLitStorages + kLitStorageCount * kLitStorageSize},
    {kLitTraders, kLitTraders + kLitTraderCount * kLitTraderSize},
    {kLitCities, kLitCities + kCities * kLitCitySize},
    {kLitPrice, kLitPrice + 36 * 4},
    {kLitMoney - 8, kLitMoney + 8},
    {kLitIncome - 4, kLitExpense + 8},
    {kLitShipGood - 4, kLitShipGood + 8},
    {kLitShipOn - 4, kLitShipOn + 8},
    {kLitImportable - 8, kLitExportable + 22 * 4 + 8},
    {0xf13900, 0xf13980},
    {0xda2400, 0xda2440},
    {0x91ea00, 0x91ea20},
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
bool Declared(const ri::Replaced &reg, DWORD a)
{
    for (int r = 0; r < reg.impl.writeCount; ++r) {
        const ri::Region &w = reg.impl.writes[r];
        if (a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size) {
            return true;
        }
    }
    return false;
}
DWORD OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &now, const ri::Replaced &reg)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD a = p.low; a < p.high; ++a, ++at) {
            if (before[at] != now[at] && !Declared(reg, a)) {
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

// --- the functions

enum class Fn { kQuota, kSellTo, kImport, kBuyFrom, kBuyOne, kSellInto, kSellOne, kPay, kSold, kBought, kCaravan, kShip };
constexpr int kFns = 12;

struct Args {
    int a[5];
};

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kQuota: return zr::kTraderQuotaReached;
    case Fn::kSellTo: return zr::kTraderCanSellTo;
    case Fn::kImport: return zr::kCityCanImportGoods;
    case Fn::kBuyFrom: return zr::kTraderCanBuyFrom;
    case Fn::kBuyOne: return zr::kTraderBuyOneLoad;
    case Fn::kSellInto: return zr::kTraderCanSellInto;
    case Fn::kSellOne: return zr::kTraderSellOneLoad;
    case Fn::kPay: return zr::kFinancePayImport;
    case Fn::kSold: return zr::kTraderRecordSold;
    case Fn::kBought: return zr::kTraderRecordBought;
    case Fn::kCaravan: return zr::kCaravanRecheckStorage;
    default: return zr::kShipRecheckStorage;
    }
}
int Ours(Fn f, const Args &x)
{
    const int *a = x.a;
    switch (f) {
    case Fn::kQuota: return zr::TraderQuotaReached(a[0], a[1], a[2], a[3], a[4]);
    case Fn::kSellTo: return zr::TraderCanSellTo(a[0], a[1], a[2], a[3]);
    case Fn::kImport: return zr::CityCanImportGoods(a[0], a[1]);
    case Fn::kBuyFrom: return zr::TraderCanBuyFrom(a[0], a[1], a[2]);
    case Fn::kBuyOne: return zr::TraderBuyOneLoad(a[0], a[1]);
    case Fn::kSellInto: return zr::TraderCanSellInto(a[0], a[1], a[2]);
    case Fn::kSellOne: return zr::TraderSellOneLoad(a[0], a[1]);
    case Fn::kPay: return zr::FinancePayImport(a[0], a[1]);
    case Fn::kSold: return zr::TraderRecordSold(a[0], a[1]);
    case Fn::kBought: return zr::TraderRecordBought(a[0], a[1]);
    case Fn::kCaravan: return zr::CaravanRecheckStorage(a[0], a[1], a[2], a[3], a[4]);
    default: return zr::ShipRecheckStorage(a[0], a[1], a[2], a[3], a[4]);
    }
}

// --- the model: a second reading of the disassembly, by what each function means

s32 Wrap(long long v) // the 32-bit result of the original's arithmetic
{
    return static_cast<s32>(static_cast<u32>(static_cast<unsigned long long>(v)));
}
int LoadOf(int good)
{
    return good == 0x13 ? 400 : 100;
}
u8 StateOf(int storage, int good)
{
    return Rd<u8>(SA(storage, 0xc4 + static_cast<u32>(good)));
}
int Next(int b)
{
    return Rd<s16>(BA(b, 0x3a));
}
bool Wide(int type) // the storage buildings with 15 spaces
{
    return type == 0x3d || type == 0x3e;
}
// The rotating byte moved on: 23 and above (as a byte) start again at 1.
void Bump(DWORD at)
{
    const u8 v = static_cast<u8>(Rd<u8>(at) + 1u);
    Wr<u8>(at, v >= 23 ? 1 : v);
}
// The share of workers is at least 50 % (the original's ratio, both ways round).
bool Staffed(int b)
{
    const u16 type = Rd<u16>(BA(b, 0x10));
    s32 q;
    if (type == 0x3d) {
        const int p = Rd<s16>(BA(b, 0x38));
        const int den = Rd<s16>(BA(p, 0x40));
        const int c = FakeCost(Rd<s16>(BA(p, 0x10)), 5);
        if (den == 0) {
            return false;
        }
        q = Wrap(c * 100LL) / den;
    }
    else {
        if (Rd<u8>(BA(b, 0xda)) != 0) {
            return false;
        }
        const int c = FakeCost(static_cast<s16>(type), 5);
        if (c <= 0) {
            return false;
        }
        q = Wrap(Rd<s16>(BA(b, 0x40)) * 100LL) / c;
    }
    return q >= 50;
}

int ModelQuota(int b, int figure, int good, int mode)
{
    u32 m = static_cast<u32>(FakeMain(b));
    if (Rd<u16>(BA(static_cast<int>(m), 0x10)) == 0x3c) {
        m = static_cast<u32>(static_cast<s32>(Rd<s16>(BA(static_cast<int>(m), 0x3a))));
    }
    const u16 type = Rd<u16>(BA(static_cast<int>(m), 0x10));
    if (type != 0x3d && type != 0x3e) {
        return static_cast<int>(((m * 0x118u) & 0xffffff00u) | 1u);
    }
    const int s = Rd<u8>(BA(static_cast<int>(m), 0xd1));
    const int limit = Rd<s16>(SA(s, 0x34 + 2u * static_cast<u32>(good)));
    const int t = Rd<u8>(FA(figure, 0x7f));
    const int traded = Rd<u8>(TA(t, (mode == 7 ? 0x2cu : 8u) + static_cast<u32>(good)));
    return static_cast<int>(((static_cast<u32>(t) * 11u) & 0xffffff00u) | (limit > traded * LoadOf(good) ? 0u : 1u));
}
int ModelSellTo(int figure, int b, int good, int city)
{
    const int s = Rd<u8>(BA(b, 0xd1));
    if (StateOf(s, good) == 6) {
        return static_cast<int>((static_cast<u32>(s) * 67u) & 0xffffff00u);
    }
    for (int loads : {0, LoadOf(good)}) {
        const u32 r = static_cast<u32>(FakeRefuses(b, loads, good));
        if (r & 0xffu) {
            return static_cast<int>(r & 0xffffff00u);
        }
    }
    const u32 q = static_cast<u32>(FakeQuota(b, figure, good, 7, 0));
    if (q & 0xffu) {
        return static_cast<int>(q & 0xffffff00u);
    }
    const u32 i = static_cast<u32>(FakeImport(city, good));
    return static_cast<int>((i & 0xffffff00u) | (i != 0 ? 1u : 0u));
}
int ModelImport(int city, int good)
{
    if (Rd<s32>(kLitMoney) <= -2000 || good < 0 || good > 22 || Rd<u8>(CA(city, 0x3c + static_cast<u32>(good))) == 0) {
        return 0;
    }
    return Rd<u8>(CA(city, 0x84 + static_cast<u32>(good))) < Rd<u8>(CA(city, 0x60 + static_cast<u32>(good))) ? 1 : 0;
}
// Whether the trader may trade at this storage building at all: caravans at 0x3d and 0x3e, ships at 0x3d only, below a
// cap of 8 or 12.
bool TraderFits(int figure, int b, int done)
{
    const u16 type = Rd<u16>(BA(b, 0x10));
    if (Rd<u8>(FA(figure, 0xa)) == 0x13) {
        return (type == 0x3d || type == 0x3e) && done < 8;
    }
    return type == 0x3d && done < 12;
}
int ModelBuyFrom(int figure, int b, int city)
{
    if (!Staffed(b) || !TraderFits(figure, b, Rd<u8>(FA(figure, 0x6f)))) {
        return 0;
    }
    const int s = Rd<u8>(BA(b, 0xd1));
    int x = b;
    for (int i = 0; i < 15; ++i) {
        x = Next(x);
        if (x <= 0 || Rd<s16>(BA(x, 0x3c)) <= 0) {
            continue;
        }
        const int g = Rd<s16>(BA(x, 0x12));
        if (FakeExport(city, g) == 0 || StateOf(s, g) == 8 || (FakeQuota(x, figure, g, 5, 0) & 0xff) != 0) {
            continue;
        }
        if (FakeAmount(b, g) >= LoadOf(i)) {
            return 1;
        }
    }
    return 0;
}
int ModelBuyOne(int b, int city)
{
    const u16 type = Rd<u16>(BA(b, 0x10));
    if (!Wide(type) || Rd<u8>(BA(b, 0)) != 1) {
        return 0;
    }
    const int s = Rd<u8>(BA(b, 0xd1));
    for (int i = 0; i < 23; ++i) {
        Bump(SA(s, 0x30));
        const int g = Rd<u8>(SA(s, 0x30));
        if (StateOf(s, g) != 7 || FakeExport(city, g) == 0 || FakeAmount(b, g) < LoadOf(g)) {
            continue;
        }
        if (g == 0) {
            return 0;
        }
        FakeRemove(b, g, LoadOf(g));
        const u32 price = Rd<u32>(kLitPrice + 4u * static_cast<u32>(g));
        Wr<u32>(kLitMoney, Rd<u32>(kLitMoney) + price);
        Wr<u32>(kLitIncome, Rd<u32>(kLitIncome) + price);
        return g;
    }
    return 0;
}
bool SellToYes(int figure, int b, int good, int city)
{
    return (FakeSellTo(figure, b, good, city) & 0xff) != 0;
}
int ModelSellInto(int figure, int b, int city)
{
    if (!Staffed(b) || !TraderFits(figure, b, Rd<s16>(FA(figure, 0x74)))) {
        return 0;
    }
    const int s = Rd<u8>(BA(b, 0xd1));
    int count = 0;
    for (int g = 1; g <= 22; ++g) {
        count += SellToYes(figure, b, g, city) ? 1 : 0;
    }
    if (count == 0) {
        return 0;
    }
    if (!SellToYes(figure, b, Rd<u8>(SA(s, 0x2e)), city)) {
        bool found = false;
        for (int k = 0; k < 22 && !found; ++k) {
            Bump(SA(s, 0x2e));
            found = SellToYes(figure, b, Rd<u8>(SA(s, 0x2e)), city);
        }
        if (!found) {
            return 0;
        }
    }
    int x = b;
    for (int i = 0; i < 15; ++i) {
        x = Next(x);
        if (x <= 0) {
            continue;
        }
        const int loads = Rd<s16>(BA(x, 0x3c));
        if (loads >= 400) {
            continue;
        }
        if (loads == 0 || SellToYes(figure, x, Rd<s16>(BA(x, 0x12)), city)) {
            return 1;
        }
    }
    return 0;
}
int ModelSellOne(int b, int city)
{
    const u16 type = Rd<u16>(BA(b, 0x10));
    if (!Wide(type) || Rd<u8>(BA(b, 0)) != 1) {
        return 0;
    }
    const int s = Rd<u8>(BA(b, 0xd1));
    const DWORD first = SA(s, 0x2e), second = SA(s, 0x2f);
    int r = -1;
    for (int n = 0; n < 22; ++n) {
        const int g = Rd<u8>(first);
        if (StateOf(s, g) == 5 && FakeImport(city, g) != 0) {
            r = g;
            break;
        }
        Bump(first);
    }
    if (r < 0) {
        return 0;
    }
    Bump(first);
    if (FakeAdd(b, r, LoadOf(r)) == LoadOf(r)) {
        FakePay(b, r);
        return r;
    }
    for (int k = 0; k < 22; ++k) {
        Bump(second);
        const int g = Rd<u8>(second);
        if (StateOf(s, g) != 5 || FakeImport(city, g) == 0) {
            continue;
        }
        Bump(second);
        if (FakeAdd(b, g, LoadOf(g)) == LoadOf(g)) {
            FakePay(b, g);
            return g;
        }
    }
    return 0;
}
int ModelPay(int good)
{
    const u32 price = Rd<u32>(kLitPrice + 4u * static_cast<u32>(good));
    Wr<u32>(kLitMoney, Rd<u32>(kLitMoney) - price);
    Wr<u32>(kLitExpense, Rd<u32>(kLitExpense) + price);
    return static_cast<int>(price);
}
int ModelRecord(int figure, int good, DWORD count, DWORD goods, DWORD value)
{
    const int t = Rd<u8>(FA(figure, 0x7f));
    Wr<u32>(TA(t, count), Rd<u32>(TA(t, count)) + 1u);
    Wr<u8>(TA(t, goods + static_cast<u32>(good)), static_cast<u8>(Rd<u8>(TA(t, goods + static_cast<u32>(good))) + 1u));
    Wr<u32>(TA(t, value), Rd<u32>(TA(t, value)) + Rd<u32>(kLitPrice + 4u * static_cast<u32>(good)));
    return t * 0x58;
}
// The two arrays: whether the city buys and sells each good, below the trader's caps; the number that sells.
int ModelArrays(int figure, int city, int cap, bool askCityZero)
{
    int importable = 0;
    for (int r = 1; r <= 22; ++r) {
        const bool e = FakeExport(city, r) != 0 && Rd<u8>(FA(figure, 0x6f)) < cap;
        bool i = false;
        if (city != 0 || !askCityZero) {
            i = FakeImport(city, r) != 0;
        }
        i = i && Rd<s16>(FA(figure, 0x74)) < cap;
        Wr<u32>(kLitExportable + 4u * static_cast<u32>(r - 1), e ? 1u : 0u);
        Wr<u32>(kLitImportable + 4u * static_cast<u32>(r - 1), i ? 1u : 0u);
        importable += i ? 1 : 0;
    }
    return importable;
}
// "Can sell into" or else "can buy": 1 to go on, else the answer to return (0).
int AskBoth(int figure, int b)
{
    const int city = Rd<u8>(FA(figure, 0x6e));
    if (FakeSellInto(figure, b, city) != 0) {
        return 1;
    }
    return FakeBuyFrom(figure, b, city);
}
int CountSellTo(int figure, int b, int city)
{
    int count = 0;
    for (int g = 1; g <= 22; ++g) {
        count += SellToYes(figure, b, g, city) ? 1 : 0;
    }
    return count;
}
int ModelCaravan(int figure, int city)
{
    const int importable = ModelArrays(figure, city, 8, true);
    const int b = Rd<s16>(FA(figure, 0x5e));
    if (Rd<u8>(BA(b, 0)) != 1 || Rd<u8>(BA(b, 0x44)) == 0 || Rd<s16>(BA(b, 0x20)) <= 0 || !Staffed(b)) {
        return 0;
    }
    const int asked = AskBoth(figure, b);
    if (asked == 0) {
        return 0;
    }
    const int count = CountSellTo(figure, b, city);
    const int s = Rd<u8>(BA(b, 0xd1));
    int x = b;
    for (int n = Wide(Rd<s16>(BA(b, 0x10))) ? 15 : 8; n > 0; --n) {
        x = Next(x);
        if (importable == 0 || count == 0 || Rd<u8>(SA(s, 9)) != 0) {
            continue;
        }
        for (int k = 0; k < 22; ++k) {
            Bump(SA(s, 0x2e));
            if (SellToYes(figure, x, Rd<u8>(SA(s, 0x2e)), city)) {
                break;
            }
        }
    }
    if (Rd<u8>(BA(b, 0x44)) == 1) {
        Wr<s32>(0xf13944, Rd<s16>(BA(b, 0x26)));
        Wr<s32>(0xf13940, Rd<s16>(BA(b, 0x28)));
        return b;
    }
    const int size = Wide(Rd<s16>(BA(b, 0x10))) ? 4 : 3;
    const int y = Rd<s16>(BA(b, 8)), xx = Rd<s16>(BA(b, 6));
    return FakeRoad(xx, y, size) != 0 ? b : 0;
}
int ModelShip(int figure, int city)
{
    if (Rd<s32>(kLitShipOn) <= 0) {
        return 0;
    }
    const auto step = [] {
        s32 v = Rd<s32>(kLitShipGood) + 1;
        if (v >= 23) {
            v = 1;
        }
        Wr<s32>(kLitShipGood, v);
        return v;
    };
    step();
    const int importable = ModelArrays(figure, city, 12, false);
    const int b = Rd<s16>(FA(figure, 0x5e));
    const int d = Next(b);
    if (Rd<u8>(BA(d, 0)) != 1 || Rd<u16>(BA(b, 0x40)) == 0) {
        return 0;
    }
    if (AskBoth(figure, d) == 0) {
        return 0;
    }
    const int count = CountSellTo(figure, d, city);
    int x = d;
    for (int n = Wide(Rd<s16>(BA(d, 0x10))) ? 15 : 8; n > 0; --n) {
        x = Next(x);
        if (importable == 0 || count == 0) {
            continue;
        }
        for (int k = 0; k < 22; ++k) {
            if (SellToYes(figure, x, step(), city)) {
                break;
            }
        }
    }
    if (x <= 0) {
        return 0;
    }
    const int bx = Rd<s16>(BA(b, 6)), by = Rd<s16>(BA(b, 8));
    static const int kDx[4] = {1, 3, 1, -1}, kDy[4] = {-1, 1, 3, 1};
    const int facing = Rd<u8>(BA(b, 0xac));
    const int k = facing < 3 ? facing : 3;
    Wr<s32>(0xf13944, bx + kDx[k]);
    Wr<s32>(0xf13940, by + kDy[k]);
    return b;
}
int Model(Fn f, const Args &x)
{
    const int *a = x.a;
    switch (f) {
    case Fn::kQuota: return ModelQuota(a[0], a[1], a[2], a[3]);
    case Fn::kSellTo: return ModelSellTo(a[0], a[1], a[2], a[3]);
    case Fn::kImport: return ModelImport(a[0], a[1]);
    case Fn::kBuyFrom: return ModelBuyFrom(a[0], a[1], a[2]);
    case Fn::kBuyOne: return ModelBuyOne(a[0], a[1]);
    case Fn::kSellInto: return ModelSellInto(a[0], a[1], a[2]);
    case Fn::kSellOne: return ModelSellOne(a[0], a[1]);
    case Fn::kPay: return ModelPay(a[1]);
    case Fn::kSold: return ModelRecord(a[0], a[1], 4, 0x2c, 0x54);
    case Fn::kBought: return ModelRecord(a[0], a[1], 0, 8, 0x50);
    case Fn::kCaravan: return ModelCaravan(a[0], a[3]);
    default: return ModelShip(a[0], a[3]);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;
std::vector<u8> g_before; // the state every random call starts from (put back after each)

// Ours against the model from the same state; the state is put back. Prints only what is wrong.
bool Against(Fn f, const Args &x, bool inDomain = true)
{
    const ri::Replaced &reg = Reg(f);
    const std::vector<u8> &before = g_before;
    g_calls.clear();
    int got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = Ours(f, x);
        std::vector<long> &t = g_marks[static_cast<int>(f)];
        t.resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            t[static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<Call> calls = g_calls;
    const std::vector<u8> after = Save();
    Load(before);
    g_calls.clear();
    const int want = Model(f, x);
    const std::vector<Call> wantCalls = g_calls;
    const std::vector<u8> wantMem = Save();
    Load(before);
    const DWORD diff = FirstDifference(after, wantMem);
    const DWORD outside = inDomain ? OutsideDeclared(before, after, reg) : 0;
    const bool ok = got == want && calls == wantCalls && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d, %d, %d): result %d (model %d), calls %zu (model %zu), first difference "
                        "0x%lx, first byte outside the declared 0x%lx\n",
                        reg.name, x.a[0], x.a[1], x.a[2], x.a[3], x.a[4], got, want, calls.size(), wantCalls.size(),
                        static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

// A storage building of type 0x3d (or another) in use, its storage record, staffed at 50 % (workers 10, cost 20,
// unless the cost fake says otherwise: these cases pick the cost through g_costAnswer).
int g_costAnswer = 20;
int __cdecl FixedCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind, 0, 0, 0});
    return g_costAnswer;
}
void SetFake(DWORD at, const void *to)
{
    WriteJump(at, to);
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
}
// Fakes whose answers the cases choose: yes for the goods in a mask. "Can sell to" and "quota" answer in al with
// other bits of eax set; "put in" moves the whole load only for the goods of its mask.
u32 g_exportMask = 0, g_importMask = 0, g_sellToMask = 0, g_addMask = 0;
int g_fixedAmount = 0;
bool InMask(u32 mask, int good)
{
    return good >= 0 && good < 32 && ((mask >> good) & 1u) != 0;
}
int __cdecl FixedExport(int city, int good)
{
    g_calls.push_back({'e', city, good, 0, 0, 0});
    return InMask(g_exportMask, good) ? 1 : 0;
}
int __cdecl FixedImport(int city, int good)
{
    g_calls.push_back({'i', city, good, 0, 0, 0});
    return InMask(g_importMask, good) ? 1 : 0;
}
int __cdecl FixedAmount(int b, int good)
{
    g_calls.push_back({'a', b, good, 0, 0, 0});
    return g_fixedAmount;
}
int __cdecl FixedAdd(int b, int good, int loads)
{
    g_calls.push_back({'d', b, good, loads, 0, 0});
    return InMask(g_addMask, good) ? loads : loads - 1;
}
int __cdecl FixedSellTo(int figure, int b, int good, int city)
{
    g_calls.push_back({'t', figure, b, good, city, 0});
    return 0x4500 | (InMask(g_sellToMask, good) ? 1 : 0);
}
int __cdecl FixedQuota(int b, int figure, int good, int mode, int unused)
{
    g_calls.push_back({'q', b, figure, good, mode, unused});
    return 0x300;
}
int __cdecl FixedRemove(int b, int good, int loads)
{
    g_calls.push_back({'r', b, good, loads, 0, 0});
    return 0x5a5a;
}

void QuotaCases()
{
    ClearData();
    Wr<s16>(BA(10, 0x10), 0x3d);
    Wr<u8>(BA(10, 0xd1), 7);
    Wr<s16>(SA(7, 0x34 + 2 * 5), 300); // the limit of good 5
    Wr<u8>(FA(4, 0x7f), 20);            // trader 20
    Wr<u8>(TA(20, 0x2c + 5), 2);        // sold 2 of good 5
    Wr<u8>(TA(20, 0x08 + 5), 3);        // bought 3
    g_calls.clear();
    int r = zr::TraderQuotaReached(10, 4, 5, 7, 99);
    Check(r == 0x00 && g_calls.size() == 1 && g_calls[0] == Call{'m', 10, 0, 0, 0, 0},
          "quota_reached: limit 300 above sold 2 x 100: al 0, the rest of eax 20 * 11 = 220 = 0xdc (al cleared: 0)");
    r = zr::TraderQuotaReached(10, 4, 5, 5, 0);
    Check(r == 0x01, "quota_reached: mode 5, bought 3 x 100 = 300, not below the limit 300: 1 (0xdc with al 1)");
    Wr<u8>(FA(4, 0x7f), 50); // trader 50: 50 * 11 = 550 = 0x226
    Wr<s16>(SA(7, 0x34 + 2 * 0x13), 900);
    Wr<u8>(TA(50, 0x2c + 0x13), 2);
    r = zr::TraderQuotaReached(10, 4, 0x13, 7, 0);
    Check(r == 0x200, "quota_reached: good 0x13 loads of 400: 900 above 800: al 0, eax 0x226 with al cleared");
    Wr<u8>(TA(50, 0x2c + 0x13), 3);
    Check(zr::TraderQuotaReached(10, 4, 0x13, 7, 0) == 0x201, "quota_reached: 900 below 1200: 0x201");
    Wr<s16>(BA(10, 0x10), 0x3c);
    Wr<s16>(BA(10, 0x3a), 12);
    Wr<s16>(BA(12, 0x10), 0x3b);
    Check(zr::TraderQuotaReached(10, 4, 0x13, 7, 0) == static_cast<int>((12u * 0x118u & ~0xffu) | 1u),
          "quota_reached: a part of type 0x3c leads to building 12, of type 0x3b: 1 with the rest of 12 * 0x118");
}

void SellToCases()
{
    ClearData();
    Wr<u8>(BA(10, 0xd1), 3);
    Wr<u8>(SA(3, 0xc4 + 4), 6);
    g_calls.clear();
    int r = zr::TraderCanSellTo(4, 10, 4, 2);
    Check(r == static_cast<int>(3u * 67u & ~0xffu) && g_calls.empty(),
          "can_sell_to: state 6 for the good: al 0, the rest of 3 * 67 = 201 (0); nothing asked");
    Wr<u8>(BA(10, 0xd1), 9); // 9 * 67 = 603 = 0x25b
    g_calls.clear();
    r = zr::TraderCanSellTo(4, 10, 4, 2);
    Check(!g_calls.empty() && g_calls[0] == Call{'f', 10, 0, 4, 0, 0} && r == ModelSellTo(4, 10, 4, 2),
          "can_sell_to: state 0: refuses (10, 0, 4) asked first; the answer as the model's");
}

void ImportCases()
{
    ClearData();
    Wr<s32>(kLitMoney, -1999);
    Wr<u8>(CA(3, 0x3c + 7), 1);
    Wr<u8>(CA(3, 0x60 + 7), 5);
    Wr<u8>(CA(3, 0x84 + 7), 4);
    Check(zr::CityCanImportGoods(3, 7) == 1, "can_import: money -1999, sells good 7, 4 traded of 5: 1");
    Wr<u8>(CA(3, 0x84 + 7), 5);
    Check(zr::CityCanImportGoods(3, 7) == 0, "can_import: 5 of 5: 0");
    Wr<u8>(CA(3, 0x84 + 7), 0xff);
    Wr<u8>(CA(3, 0x60 + 7), 0xfe);
    Check(zr::CityCanImportGoods(3, 7) == 0, "can_import: bytes compared unsigned (0xff of 0xfe): 0");
    Wr<u8>(CA(3, 0x84 + 7), 0x80);
    Check(zr::CityCanImportGoods(3, 7) == 1, "can_import: 0x80 of 0xfe: 1");
    Wr<s32>(kLitMoney, -2000);
    Check(zr::CityCanImportGoods(3, 7) == 0, "can_import: money -2000: 0");
    Wr<s32>(kLitMoney, 0);
    Check(zr::CityCanImportGoods(3, -1) == 0 && zr::CityCanImportGoods(3, 23) == 0, "can_import: goods -1 and 23: 0");
    Wr<u8>(CA(3, 0x3c + 22), 1);
    Wr<u8>(CA(3, 0x60 + 22), 1);
    Check(zr::CityCanImportGoods(3, 22) == 1, "can_import: good 22 is in range");
}

void BuyFromCases()
{
    ClearData();
    SetFake(kLitCost, reinterpret_cast<const void *>(&FixedCost));
    // Building 20 of type 0x3e, staffing 10 of cost 20 = 50 %; a caravan (figure 4); its spaces 21 .. 23.
    Wr<s16>(BA(20, 0x10), 0x3e);
    Wr<s16>(BA(20, 0x40), 10);
    Wr<u8>(BA(20, 0xd1), 5);
    Wr<u8>(FA(4, 0xa), 0x13);
    Wr<u8>(FA(4, 0x6f), 7);
    Wr<s16>(BA(20, 0x3a), 21);
    Wr<s16>(BA(21, 0x3a), -1);
    g_costAnswer = 20;
    g_calls.clear();
    int r = zr::TraderCanBuyFrom(4, 20, 3);
    // The walk: 21 holds nothing; then building -1 (not checked) is read, whose +0x3a is 0 here: 15 rounds, 0.
    Check(r == 0 && g_calls.size() == 1 && g_calls[0] == Call{'c', 0x3e, 5, 0, 0, 0},
          "can_buy_from: 50 %, caravan of 7 bought, spaces empty or 0 or less: 0 after asking the cost only");
    g_costAnswer = 21;
    g_calls.clear();
    Check(zr::TraderCanBuyFrom(4, 20, 3) == 0 && g_calls.size() == 1, "can_buy_from: 10 * 100 / 21 = 47 %: 0");
    g_costAnswer = 20;
    Wr<u8>(FA(4, 0x6f), 8);
    Check(zr::TraderCanBuyFrom(4, 20, 3) == 0, "can_buy_from: a caravan that bought 8: 0");
    Wr<u8>(FA(4, 0xa), 0x14); // a ship: only type 0x3d
    Check(zr::TraderCanBuyFrom(4, 20, 3) == 0, "can_buy_from: a ship at a building of type 0x3e: 0");
    SetFake(kLitCost, reinterpret_cast<const void *>(&FakeCost));
}

void PayAndRecordCases()
{
    ClearData();
    Wr<s32>(kLitMoney, 1000);
    Wr<s32>(kLitExpense, 7);
    Wr<s32>(kLitPrice + 4 * 9, 120);
    int r = zr::FinancePayImport(12345, 9);
    Check(r == 120 && Rd<s32>(kLitMoney) == 880 && Rd<s32>(kLitExpense) == 127,
          "pay_import: good 9 at 120: money 1000 -> 880, expense 7 -> 127; eax the price");
    Wr<u8>(FA(6, 0x7f), 30);
    Wr<u32>(TA(30, 4), 5);
    Wr<u8>(TA(30, 0x2c + 9), 0xff);
    Wr<u32>(TA(30, 0x54), 1000);
    r = zr::TraderRecordSold(6, 9);
    Check(r == 30 * 0x58 && Rd<u32>(TA(30, 4)) == 6 && Rd<u8>(TA(30, 0x2c + 9)) == 0 && Rd<u32>(TA(30, 0x54)) == 1120,
          "record_sold: trader 30: count 5 -> 6, good 9's byte 0xff -> 0 (wraps), value 1000 -> 1120; eax 30 * 0x58");
    r = zr::TraderRecordBought(6, 9);
    Check(r == 30 * 0x58 && Rd<u32>(TA(30, 0)) == 1 && Rd<u8>(TA(30, 8 + 9)) == 1 && Rd<u32>(TA(30, 0x50)) == 120,
          "record_bought: trader 30: count 1, good 9's byte 1, value 120");
}

void ShipFacingCases()
{
    ClearData();
    Wr<s32>(kLitShipOn, 1);
    Wr<s32>(kLitShipGood, 22); // moved on to 23: back to 1
    Wr<s16>(FA(4, 0x5e), 30);
    Wr<s16>(BA(30, 0x3a), 31);
    Wr<s16>(BA(30, 0x40), 1);
    Wr<s16>(BA(30, 6), 100);
    Wr<s16>(BA(30, 8), 50);
    Wr<u8>(BA(31, 0), 1);
    Wr<s16>(BA(31, 0x10), 0x3d);
    int x = 31;
    for (int i = 0; i < 15; ++i) { // a chain of 15 spaces after the dock's storage building
        Wr<s16>(BA(x, 0x3a), static_cast<s16>(40 + i));
        x = 40 + i;
    }
    g_askMode = 2;
    const int dx[4] = {1, 3, 1, -1}, dy[4] = {-1, 1, 3, 1};
    bool all = true;
    for (int facing = 0; facing < 5; ++facing) {
        Wr<u8>(BA(30, 0xac), static_cast<u8>(facing));
        const int k = facing < 3 ? facing : 3;
        const int r = zr::ShipRecheckStorage(4, 0, 0, 2, 0);
        all = all && r == 30 && Rd<s32>(0xf13944) == 100 + dx[k] && Rd<s32>(0xf13940) == 50 + dy[k];
    }
    Check(all && Rd<s32>(kLitShipGood) >= 1 && Rd<s32>(kLitShipGood) <= 22,
          "ship_recheck: facing 0, 1, 2, 3 and 4: the road tile (x + 1, y - 1), (x + 3, y + 1), (x + 1, y + 3), "
          "(x - 1, y + 1) and as 3; eax the figure's building 30");
    Wr<s16>(BA(53, 0x3a), 0); // the 14th space ends the chain: the 15th step lands on 0
    Check(zr::ShipRecheckStorage(4, 0, 0, 2, 0) == 0,
          "ship_recheck: the chain ends before the 15th space: 0 (the last space walked to is tested, not the dock)");
    Wr<s32>(kLitShipOn, 0);
    const s32 before = Rd<s32>(kLitShipGood);
    Check(zr::ShipRecheckStorage(4, 0, 0, 2, 0) == 0 && Rd<s32>(kLitShipGood) == before,
          "ship_recheck: 0x782cec not above 0: 0, nothing written");
    g_askMode = 0;
}

// The calls as a list, for the cases below.
std::vector<Call> SellToEach(int figure, int b, int city)
{
    std::vector<Call> v;
    for (int g = 1; g <= 22; ++g) {
        v.push_back({'t', figure, b, g, city, 0});
    }
    return v;
}

void BuyFromLoadCases()
{
    // The size of a load in the walk comes from the loop counter (0x5b97c6 .. 0x5b97d7 work on the counter, not the
    // good): at the first space it is 100 even for good 0x13, whose load is 400 elsewhere.
    ClearData();
    SetFake(kLitCost, reinterpret_cast<const void *>(&FixedCost));
    SetFake(kLitExport, reinterpret_cast<const void *>(&FixedExport));
    SetFake(kLitQuota, reinterpret_cast<const void *>(&FixedQuota));
    SetFake(kLitAmount, reinterpret_cast<const void *>(&FixedAmount));
    g_costAnswer = 20;
    g_exportMask = 1u << 0x13;
    Wr<s16>(BA(20, 0x10), 0x3e);
    Wr<s16>(BA(20, 0x40), 10);
    Wr<u8>(BA(20, 0xd1), 5);
    Wr<u8>(FA(4, 0xa), 0x13);
    Wr<s16>(BA(20, 0x3a), 21);
    Wr<s16>(BA(21, 0x3c), 2);
    Wr<s16>(BA(21, 0x12), 0x13);
    const std::vector<Call> asked = {{'c', 0x3e, 5, 0, 0, 0},
                                     {'e', 2, 0x13, 0, 0, 0},
                                     {'q', 21, 4, 0x13, 5, 0},
                                     {'a', 20, 0x13, 0, 0, 0}};
    const int stocks[] = {100, 250, 399};
    bool all = true;
    for (const int stock : stocks) {
        g_fixedAmount = stock;
        g_calls.clear();
        all = all && zr::TraderCanBuyFrom(4, 20, 2) == 1 && g_calls == asked;
    }
    Check(all, "can_buy_from: the first space holds good 0x13 and the stock is 100, 250 or 399: 1 (a load of 100, "
               "from the counter 0); asked the cost (0x3e, 5), export (2, 0x13), quota (21, 4, 0x13, 5, 0), stock "
               "(20, 0x13)");
    g_fixedAmount = 99;
    g_calls.clear();
    Check(zr::TraderCanBuyFrom(4, 20, 2) == 0 && g_calls == asked,
          "can_buy_from: the same with a stock of 99: 0 (the chain ends at 0 after the first space)");
    SetFake(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    SetFake(kLitExport, reinterpret_cast<const void *>(&FakeExport));
    SetFake(kLitQuota, reinterpret_cast<const void *>(&FakeQuota));
    SetFake(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
}

void BuyOneCases()
{
    ClearData();
    SetFake(kLitExport, reinterpret_cast<const void *>(&FixedExport));
    SetFake(kLitAmount, reinterpret_cast<const void *>(&FixedAmount));
    SetFake(kLitRemove, reinterpret_cast<const void *>(&FixedRemove));
    Wr<s16>(BA(20, 0x10), 0x3d);
    Wr<u8>(BA(20, 0), 1);
    Wr<u8>(BA(20, 0xd1), 5);
    Wr<u8>(SA(5, 0x30), 3);
    Wr<u8>(SA(5, 0xc4 + 4), 7);
    Wr<s32>(kLitPrice + 4 * 4, 70);
    Wr<s32>(kLitPrice + 4 * 0x13, 30);
    Wr<s32>(kLitMoney, 1000);
    Wr<s32>(kLitIncome, 5);
    g_exportMask = 1u << 4;
    g_fixedAmount = 150;
    g_calls.clear();
    int r = zr::TraderBuyOneLoad(20, 2);
    std::vector<Call> want = {{'e', 2, 4, 0, 0, 0}, {'a', 20, 4, 0, 0, 0}, {'r', 20, 4, 100, 0, 0}};
    Check(r == 4 && g_calls == want && Rd<u8>(SA(5, 0x30)) == 4 && Rd<s32>(kLitMoney) == 1070 &&
              Rd<s32>(kLitIncome) == 75,
          "buy_one_load: the byte 3 -> 4, good 4 in state 7, exported, stock 150: take out (20, 4, 100); money "
          "1000 -> 1070, export income 5 -> 75 (price 70); 4");
    // Good 0x13: a load of 400 (0x5b98af .. 0x5b98c0 work on the good). 399 is not enough: 23 rounds, the byte goes
    // 0x13, 0x14, 0x15, 0x16, 1, 2 .. 19 and good 0x13 is asked at the first and the last.
    Wr<u8>(SA(5, 0xc4 + 4), 0);
    Wr<u8>(SA(5, 0xc4 + 0x13), 7);
    Wr<u8>(SA(5, 0x30), 0x12);
    g_exportMask = 1u << 0x13;
    g_fixedAmount = 399;
    g_calls.clear();
    r = zr::TraderBuyOneLoad(20, 2);
    want = {{'e', 2, 0x13, 0, 0, 0}, {'a', 20, 0x13, 0, 0, 0}, {'e', 2, 0x13, 0, 0, 0}, {'a', 20, 0x13, 0, 0, 0}};
    Check(r == 0 && g_calls == want && Rd<u8>(SA(5, 0x30)) == 0x13 && Rd<s32>(kLitMoney) == 1070,
          "buy_one_load: good 0x13 with a stock of 399: 0 after 23 rounds (the byte ends at 0x13), money unchanged");
    Wr<u8>(SA(5, 0x30), 0x12);
    g_fixedAmount = 400;
    g_calls.clear();
    r = zr::TraderBuyOneLoad(20, 2);
    want = {{'e', 2, 0x13, 0, 0, 0}, {'a', 20, 0x13, 0, 0, 0}, {'r', 20, 0x13, 400, 0, 0}};
    Check(r == 0x13 && g_calls == want && Rd<s32>(kLitMoney) == 1100 && Rd<s32>(kLitIncome) == 105,
          "buy_one_load: good 0x13 with a stock of 400: take out (20, 0x13, 400); money 1070 -> 1100, income 75 -> "
          "105 (price 30); 0x13");
    SetFake(kLitExport, reinterpret_cast<const void *>(&FakeExport));
    SetFake(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    SetFake(kLitRemove, reinterpret_cast<const void *>(&FakeRemove));
}

void SellIntoCases()
{
    ClearData();
    SetFake(kLitCost, reinterpret_cast<const void *>(&FixedCost));
    SetFake(kLitSellTo, reinterpret_cast<const void *>(&FixedSellTo));
    g_costAnswer = 20;
    g_sellToMask = 1u << 5;
    // Building 30 of type 0x3e, 10 workers of cost 20 (50 %); a caravan that sold 3; the rotating byte names good 5,
    // which it can sell; its spaces 31, 32.
    Wr<s16>(BA(30, 0x10), 0x3e);
    Wr<s16>(BA(30, 0x40), 10);
    Wr<u8>(BA(30, 0xd1), 5);
    Wr<u8>(FA(4, 0xa), 0x13);
    Wr<s16>(FA(4, 0x74), 3);
    Wr<u8>(SA(5, 0x2e), 5);
    Wr<s16>(BA(30, 0x3a), 31);
    Wr<s16>(BA(31, 0x3a), 32);
    std::vector<Call> want = {{'c', 0x3e, 5, 0, 0, 0}};
    for (const Call &c : SellToEach(4, 30, 2)) {
        want.push_back(c);
    }
    want.push_back({'t', 4, 30, 5, 2, 0});
    g_calls.clear();
    int r = zr::TraderCanSellInto(4, 30, 2);
    Check(r == 1 && g_calls == want && Rd<u8>(SA(5, 0x2e)) == 5,
          "can_sell_into: one good of 22 sells (eax 0x4501), the rotating byte's good 5 too, the first space holds "
          "0 loads: 1 (0x5b9b9c)");
    Wr<s16>(BA(31, 0x3c), 0x190);
    Wr<s16>(BA(32, 0x3c), 150);
    Wr<s16>(BA(32, 0x12), 5);
    want.push_back({'t', 4, 32, 5, 2, 0});
    g_calls.clear();
    r = zr::TraderCanSellInto(4, 30, 2);
    Check(r == 1 && g_calls == want,
          "can_sell_into: the first space full (0x190 loads, skipped), the second holds 150 of good 5, which sells "
          "to space 32: 1 (0x5b9bb7)");
    Wr<s16>(BA(32, 0x12), 6);
    want.back() = {'t', 4, 32, 6, 2, 0};
    Wr<s16>(BA(32, 0x3a), 0);
    g_calls.clear();
    r = zr::TraderCanSellInto(4, 30, 2);
    Check(r == 0 && g_calls == want,
          "can_sell_into: the second space's good 6 does not sell (eax 0x4500, al 0), the chain ends at 0: 0");
    g_sellToMask = 0;
    SetFake(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    SetFake(kLitSellTo, reinterpret_cast<const void *>(&FakeSellTo));
}

void SellOneCases()
{
    ClearData();
    SetFake(kLitImport, reinterpret_cast<const void *>(&FixedImport));
    SetFake(kLitAdd, reinterpret_cast<const void *>(&FixedAdd));
    Wr<s16>(BA(20, 0x10), 0x3e);
    Wr<u8>(BA(20, 0), 1);
    Wr<u8>(BA(20, 0xd1), 5);
    // The first search finds good 4 (state 5, imported) at once, but putting it in moves only 99: the second search
    // moves +0x2f on to 0x13 (state 5, imported), puts in 400 of it and pays for 0x13 (0x5b9d6b, then 0x5b9cb6).
    Wr<u8>(SA(5, 0x2e), 4);
    Wr<u8>(SA(5, 0x2f), 0x12);
    Wr<u8>(SA(5, 0xc4 + 4), 5);
    Wr<u8>(SA(5, 0xc4 + 0x13), 5);
    g_importMask = (1u << 4) | (1u << 0x13);
    g_addMask = 1u << 0x13;
    g_calls.clear();
    int r = zr::TraderSellOneLoad(20, 2);
    std::vector<Call> want = {{'i', 2, 4, 0, 0, 0},
                              {'d', 20, 4, 100, 0, 0},
                              {'i', 2, 0x13, 0, 0, 0},
                              {'d', 20, 0x13, 400, 0, 0},
                              {'p', 20, 0x13, 0, 0, 0}};
    Check(r == 0x13 && g_calls == want && Rd<u8>(SA(5, 0x2e)) == 5 && Rd<u8>(SA(5, 0x2f)) == 0x14,
          "sell_one_load: good 4 found first but only 99 put in; the second search's good 0x13 put in (400) and paid "
          "for: 0x13; the bytes 4 -> 5 and 0x12 -> 0x14");
    // The same with good 7 in the second search: 100 put in, paid for, 7 (0x5b9d82, then 0x5b9cdc).
    Wr<u8>(SA(5, 0x2e), 4);
    Wr<u8>(SA(5, 0x2f), 6);
    Wr<u8>(SA(5, 0xc4 + 7), 5);
    g_importMask = (1u << 4) | (1u << 7);
    g_addMask = 1u << 7;
    g_calls.clear();
    r = zr::TraderSellOneLoad(20, 2);
    want = {{'i', 2, 4, 0, 0, 0}, {'d', 20, 4, 100, 0, 0}, {'i', 2, 7, 0, 0, 0}, {'d', 20, 7, 100, 0, 0},
            {'p', 20, 7, 0, 0, 0}};
    Check(r == 7 && g_calls == want && Rd<u8>(SA(5, 0x2e)) == 5 && Rd<u8>(SA(5, 0x2f)) == 8,
          "sell_one_load: the second search's good 7 put in (100) and paid for: 7; the bytes 4 -> 5 and 6 -> 8");
    g_importMask = 0;
    g_addMask = 0;
    SetFake(kLitImport, reinterpret_cast<const void *>(&FakeImport));
    SetFake(kLitAdd, reinterpret_cast<const void *>(&FakeAdd));
}

void CaravanRoadCases()
{
    ClearData();
    SetFake(kLitExport, reinterpret_cast<const void *>(&FixedExport));
    SetFake(kLitCost, reinterpret_cast<const void *>(&FixedCost));
    SetFake(kLitSellTo, reinterpret_cast<const void *>(&FixedSellTo));
    g_costAnswer = 20;
    g_exportMask = 1u << 3;
    g_sellToMask = 0;
    g_askMode = 2; // "can sell into" says yes (and its fake moves the rotating byte on by 3)
    // Caravan 4 goes to building 30 (type 0x3e, in use, +0x44 1, +0x20 5, 50 % staffed); its own city byte 2, the
    // city argument 0 (no import is asked); nothing sells, so the walk asks nothing.
    Wr<s16>(FA(4, 0x5e), 30);
    Wr<u8>(FA(4, 0x6e), 2);
    Wr<u8>(BA(30, 0), 1);
    Wr<u8>(BA(30, 0x44), 1);
    Wr<s16>(BA(30, 0x20), 5);
    Wr<s16>(BA(30, 0x10), 0x3e);
    Wr<s16>(BA(30, 0x40), 10);
    Wr<u8>(BA(30, 0xd1), 5);
    Wr<s16>(BA(30, 0x26), -7);
    Wr<s16>(BA(30, 0x28), 120);
    Wr<s16>(BA(30, 6), 44);
    Wr<s16>(BA(30, 8), 66);
    for (DWORD k = 0; k < 22; ++k) {
        Wr<u32>(kLitExportable + 4 * k, 0xffffffffu);
        Wr<u32>(kLitImportable + 4 * k, 0xffffffffu);
    }
    std::vector<Call> want;
    for (int g = 1; g <= 22; ++g) {
        want.push_back({'e', 0, g, 0, 0, 0});
    }
    want.push_back({'c', 0x3e, 5, 0, 0, 0});
    want.push_back({'s', 4, 30, 2, 0, 0});
    for (const Call &c : SellToEach(4, 30, 0)) {
        want.push_back(c);
    }
    g_calls.clear();
    int r = zr::CaravanRecheckStorage(4, 11, 12, 0, 13);
    bool arrays = true;
    for (DWORD k = 0; k < 22; ++k) {
        arrays = arrays && Rd<u32>(kLitExportable + 4 * k) == (k == 2 ? 1u : 0u) && Rd<u32>(kLitImportable + 4 * k) == 0;
    }
    Check(r == 30 && g_calls == want && arrays && Rd<s32>(0xf13944) == -7 && Rd<s32>(0xf13940) == 120 &&
              Rd<u8>(SA(5, 0x2e)) == 3,
          "caravan_recheck: +0x44 is 1: the road tile is +0x26, +0x28 sign-extended (0xf13944 -7, 0xf13940 120); "
          "the arrays 0 but good 3's export; can sell into asked with the figure's city 2; 30");
    Wr<u8>(BA(30, 0x44), 2);
    Wr<u32>(kLitRoadResult, 0x11112222u);
    Wr<u32>(kLitRoadResult + 4, 0x33334444u);
    g_roadMode = 1;
    want.push_back({'o', 44, 66, 4, 0, 0});
    g_calls.clear();
    r = zr::CaravanRecheckStorage(4, 11, 12, 0, 13);
    Check(r == 0 && g_calls == want && Rd<u32>(kLitRoadResult) == 0x11112222u && Rd<u32>(kLitRoadResult + 4) == 0x33334444u,
          "caravan_recheck: +0x44 is 2: the road access asked (44, 66, size 4 for type 0x3e) says no: its answer 0");
    g_roadMode = 2;
    g_calls.clear();
    r = zr::CaravanRecheckStorage(4, 11, 12, 0, 13);
    Check(r == 30 && g_calls == want, "caravan_recheck: the road access says yes: 30");
    g_roadMode = 0;
    g_askMode = 0;
    g_exportMask = 0;
    SetFake(kLitExport, reinterpret_cast<const void *>(&FakeExport));
    SetFake(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    SetFake(kLitSellTo, reinterpret_cast<const void *>(&FakeSellTo));
}

// The trader record number is the figure's byte +0x7f (0 .. 255) and the good is not checked, so the original writes
// past the 100 records the registration declares. The addresses as the original computes them (record * 0x58, + the
// field, + the good), checked here one by one.
std::vector<DWORD> Changed(DWORD low, DWORD high, const std::vector<u8> &before)
{
    std::vector<DWORD> v;
    for (DWORD a = low; a < high; ++a) {
        if (Rd<u8>(a) != before[a - low]) {
            v.push_back(a);
        }
    }
    return v;
}
void RecordBeyondCases()
{
    ClearData();
    constexpr DWORD low = kLitTraders, high = kLitTraders + 0x8000;
    // Trader 200 (200 * 0x58 = 0x44c0, at 0x8fdd20), good 40 (price at 0x65ba50): the count at 0x8fdd24; the good's
    // byte at +0x2c + 40 = +0x54, the low byte of the value dword 0x8fdd74, which is then added to (0x5b9e6f before
    // 0x5b9e86: 0xff + 1 wraps to 0, then + 0x10).
    Wr<u8>(FA(6, 0x7f), 200);
    Wr<s32>(0x65ba50, 0x10);
    Wr<u32>(0x8fdd24, 7);
    Wr<u32>(0x8fdd74, 0xff);
    std::vector<u8> before(Mem(low), Mem(low) + (high - low));
    int r = zr::TraderRecordSold(6, 40);
    std::vector<DWORD> changed = Changed(low, high, before);
    Check(r == 0x44c0 && Rd<u32>(0x8fdd24) == 8 && Rd<u32>(0x8fdd74) == 0x10 &&
              changed == std::vector<DWORD>{0x8fdd24, 0x8fdd74} && !Declared(zr::kTraderRecordSold, 0x8fdd24) &&
              !Declared(zr::kTraderRecordSold, 0x8fdd74),
          "record_sold, trader 200, good 40: the count at 0x8fdd24 7 -> 8; the good's byte is the value's low byte "
          "(0x8fdd74: 0xff -> 0, then + 0x10 = 0x10); nothing else written; outside the declared records; eax 0x44c0");
    // Trader 255 (0x57a8, at 0x8ff008), good 36 (price at 0x65ba40): the count at 0x8ff008, the good's byte at
    // +8 + 36 = 0x8ff034, the value at 0x8ff058.
    Wr<u8>(FA(6, 0x7f), 255);
    Wr<s32>(0x65ba40, 0x25);
    Wr<u32>(0x8ff008, 1);
    Wr<u8>(0x8ff034, 4);
    Wr<u32>(0x8ff058, 0x100);
    before.assign(Mem(low), Mem(low) + (high - low));
    r = zr::TraderRecordBought(6, 36);
    changed = Changed(low, high, before);
    Check(r == 0x57a8 && Rd<u32>(0x8ff008) == 2 && Rd<u8>(0x8ff034) == 5 && Rd<u32>(0x8ff058) == 0x125 &&
              changed == std::vector<DWORD>{0x8ff008, 0x8ff034, 0x8ff058} && !Declared(zr::kTraderRecordBought, 0x8ff008) &&
              !Declared(zr::kTraderRecordBought, 0x8ff034) && !Declared(zr::kTraderRecordBought, 0x8ff058),
          "record_bought, trader 255, good 36: count 0x8ff008 1 -> 2, the good's byte 0x8ff034 4 -> 5, value 0x8ff058 "
          "0x100 -> 0x125; nothing else written; outside the declared records; eax 0x57a8");
    Wr<s32>(0x65ba50, 0);
    Wr<s32>(0x65ba40, 0);
    ClearData();
}

// --- random states

std::mt19937 g_rng(0x7ade1234u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}

std::vector<int> g_stores; // the storage buildings of the last random state

void RandomState()
{
    ClearData();
    g_salt = static_cast<u32>(g_rng());
    g_yes = Pick({3, 6, 6, 12});
    g_askMode = Pick({0, 0, 0, 1, 2});
    g_roadMode = Pick({0, 0, 1, 2});
    // The storage records first: buildings -3 .. -1 lie on records 196 .. 199 (the storage array ends where the
    // building array starts), so the buildings name records 0 .. 195 only.
    for (int s = 0; s < static_cast<int>(kLitStorageCount); ++s) {
        Wr<u8>(SA(s, 9), static_cast<u8>(Pick({0, 0, 0, 1})));
        Wr<u8>(SA(s, 0x2e), static_cast<u8>(Pick({Rnd(1, 22), Rnd(0, 255), 22, 0xff, 0})));
        Wr<u8>(SA(s, 0x2f), static_cast<u8>(Pick({Rnd(1, 22), Rnd(0, 255), 22, 0xff, 0})));
        Wr<u8>(SA(s, 0x30), static_cast<u8>(Pick({Rnd(1, 22), Rnd(0, 255), 22, 0xff, 0})));
        const bool only22 = Rnd(0, 9) == 0; // every good refused but 22
        // The limit good -1 reads (+0x32: the word before good 0's), so that a good of -1 meets one that is not 0.
        Wr<s16>(SA(s, 0x32), static_cast<s16>(Pick({0, 100, 300, 800, 3200, Rnd(-5, 2000)})));
        for (int g = 0; g <= 40; ++g) {
            Wr<s16>(SA(s, 0x34 + 2 * static_cast<u32>(g)), static_cast<s16>(Pick({0, 100, 300, 800, 3200, Rnd(-5, 2000)})));
            Wr<u8>(SA(s, 0xc4 + static_cast<u32>(g)), static_cast<u8>(only22 && g != 22 ? 6 : Pick({5, 7, 6, 8, 0, 5, 7})));
        }
    }
    for (int b = -3; b < static_cast<int>(kLitBuildingCount) + 4; ++b) {
        if (b == kTown) {
            b = kLastBuildings;
        }
        Wr<u8>(BA(b, 0), static_cast<u8>(Pick({1, 1, 1, 0, 2})));
        Wr<s16>(BA(b, 6), static_cast<s16>(Rnd(-3, 230)));
        Wr<s16>(BA(b, 8), static_cast<s16>(Rnd(-3, 230)));
        Wr<s16>(BA(b, 0x10), static_cast<s16>(Pick({0x3d, 0x3e, 0x3a, 0x3c, 0x3b, 0x3f, 0x10, 0x3d, 0x3e})));
        Wr<u16>(BA(b, 0x12), static_cast<u16>(Pick({Rnd(1, 22), Rnd(1, 22), 0x13, 0, Rnd(0, 22)})));
        Wr<s16>(BA(b, 0x20), static_cast<s16>(Pick({1, 5, 0, -1})));
        Wr<s16>(BA(b, 0x26), static_cast<s16>(Rnd(-3, 230)));
        Wr<s16>(BA(b, 0x28), static_cast<s16>(Rnd(-3, 230)));
        Wr<s16>(BA(b, 0x38), static_cast<s16>(Pick({0, Rnd(0, kTown - 1), Rnd(0, kTown - 1), -1})));
        Wr<s16>(BA(b, 0x3a), static_cast<s16>(Pick({0, Rnd(1, kTown - 1), Rnd(1, kTown - 1), -1, -2})));
        Wr<s16>(BA(b, 0x3c), static_cast<s16>(Pick({0, 0, 100, 400, 399, Rnd(1, 450), -1})));
        Wr<s16>(BA(b, 0x40), static_cast<s16>(Pick({0, 10, 20, Rnd(-5, 60), Rnd(1, 30)})));
        Wr<u8>(BA(b, 0x44), static_cast<u8>(Pick({1, 1, 0, 2})));
        Wr<u8>(BA(b, 0xac), static_cast<u8>(Rnd(0, 4)));
        Wr<u8>(BA(b, 0xd1), static_cast<u8>(Rnd(0, 195)));
        Wr<u8>(BA(b, 0xda), static_cast<u8>(Pick({0, 0, 0, 1})));
    }
    // A few chains of 8 or 15 spaces, as storage buildings have.
    g_stores.clear();
    for (int k = 0; k < 20; ++k) {
        const int main = Rnd(1, 59);
        g_stores.push_back(main);
        const int length = Rnd(0, 3) ? 15 : Rnd(0, 15);
        int at = main;
        for (int i = 0; i < length; ++i) {
            const int next = Rnd(60, kTown - 1);
            Wr<s16>(BA(at, 0x3a), static_cast<s16>(next));
            at = next;
        }
        Wr<s16>(BA(at, 0x3a), static_cast<s16>(Pick({0, 0, -1, Rnd(1, kTown - 1)})));
    }
    for (int t = 0; t < static_cast<int>(kLitTraderCount); ++t) {
        for (DWORD i = 0; i < kLitTraderSize; ++i) {
            Wr<u8>(TA(t, i), static_cast<u8>(Rnd(0, 3) ? Rnd(0, 4) : Rnd(0, 255)));
        }
    }
    for (int c = 0; c < kCities; ++c) {
        for (DWORD i = 0; i < 23; ++i) {
            Wr<u8>(CA(c, 0x3c + i), static_cast<u8>(Pick({0, 1, 1})));
            Wr<u8>(CA(c, 0x60 + i), static_cast<u8>(Pick({0, 5, 10, 255, Rnd(0, 255)})));
            Wr<u8>(CA(c, 0x84 + i), static_cast<u8>(Pick({0, 5, 9, 10, 255, Rnd(0, 255)})));
        }
    }
    for (DWORD g = 0; g < 36; ++g) {
        Wr<s32>(kLitPrice + 4 * g, Pick({0, 20, 100, Rnd(-50, 500)}));
    }
    Wr<s32>(kLitMoney, Pick({-2001, -2000, -1999, 0, 5000, Rnd(-5000, 5000)}));
    Wr<s32>(kLitIncome, Rnd(-100, 100));
    Wr<s32>(kLitExpense, Rnd(-100, 100));
    Wr<s32>(kLitShipOn, Pick({1, 1, 0, -1, 7}));
    Wr<s32>(kLitShipGood, Pick({Rnd(1, 22), 22, 0, -5, 30}));
    for (int f = -3; f < static_cast<int>(kLitFigureCount) + 4; ++f) {
        if (f == kTown) {
            f = kLastFigures;
        }
        Wr<u8>(FA(f, 0xa), static_cast<u8>(Pick({0x13, 0x14})));
        Wr<s16>(FA(f, 0x5e), static_cast<s16>(Rnd(0, 3) ? g_stores[static_cast<size_t>(Rnd(0, 19))] : Rnd(-2, kTown - 1)));
        Wr<u8>(FA(f, 0x6e), static_cast<u8>(Pick({0, 1, 2, Rnd(0, 21), Rnd(0, kCities - 1)})));
        Wr<u8>(FA(f, 0x6f), static_cast<u8>(Pick({0, 7, 8, 11, 12, 13, Rnd(0, 255)})));
        Wr<s16>(FA(f, 0x74), static_cast<s16>(Pick({0, 7, 8, 11, 12, -1, Rnd(-30, 30)})));
        Wr<u8>(FA(f, 0x7f), static_cast<u8>(Rnd(0, kLitTraderCount - 1)));
    }
    for (DWORD a = kLitImportable - 8; a < kLitExportable + 22 * 4 + 8; a += 4) {
        Wr<u32>(a, g_rng());
    }
    Wr<u32>(kLitRoadResult, g_rng());
    Wr<u32>(kLitRoadResult + 4, g_rng());
}

int Building()
{
    if (Rnd(0, 4)) {
        return g_stores[static_cast<size_t>(Rnd(0, 19))];
    }
    return Rnd(0, 3) ? Rnd(-2, kTown - 1) : Rnd(kLastBuildings, static_cast<int>(kLitBuildingCount) + 3);
}
int Figure()
{
    return Rnd(0, 7) ? Rnd(-1, kTown - 1) : Rnd(kLastFigures, static_cast<int>(kLitFigureCount) + 3);
}
int Good() // -1 too: the original does not check the good (read before the storage record's arrays)
{
    return Pick({Rnd(1, 22), Rnd(1, 22), 0x13, 0, 22, Rnd(0, 22), -1});
}

void RandomCases()
{
    for (int epoch = 0; epoch < 60; ++epoch) {
        RandomState();
        g_before = Save();
        for (int i = 0; i < 150; ++i) {
            const int fig = Figure(), city = Pick({0, 1, 2, Rnd(0, 21), Rnd(0, kCities - 1)});
            // The mode: 7 reads the sold counts, anything else the bought ones (0x5b8ea1).
            Against(Fn::kQuota, {{Building(), fig, Good(), Pick({7, 5, 7, 5, 0, 6, 8, -1}),
                                  Rnd(0, 3) ? 0 : static_cast<int>(g_rng())}});
            Against(Fn::kSellTo, {{fig, Building(), Good(), city}});
            Against(Fn::kImport, {{Rnd(0, kCities - 1), Pick({Rnd(0, 22), -1, 23, 22, 0})}});
            Against(Fn::kBuyFrom, {{fig, Building(), city}});
            Against(Fn::kBuyOne, {{Building(), city}});
            Against(Fn::kSellInto, {{fig, Building(), city}});
            Against(Fn::kSellOne, {{Building(), city}});
            Against(Fn::kPay, {{static_cast<int>(g_rng()), Rnd(0, 35)}});
            Against(Fn::kSold, {{fig, Rnd(0, 35)}});
            Against(Fn::kBought, {{fig, Rnd(0, 35)}});
            const int x = Rnd(0, 228), y = Rnd(0, 228), un = Rnd(0, 3) ? 0 : static_cast<int>(g_rng());
            // The city argument is mostly the figure's own byte (the callers pass it), sometimes another.
            const int own = Rd<u8>(FA(fig, 0x6e));
            Against(Fn::kCaravan, {{fig, x, y, Rnd(0, 4) ? own : city, un}});
            Against(Fn::kShip, {{fig, x, y, Rnd(0, 4) ? own : city, un}});
        }
    }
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
    std::setvbuf(stdout, nullptr, _IONBF, 0); // every line out before a fault, if there is one
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    WriteJump(kLitMain, reinterpret_cast<const void *>(&FakeMain));
    WriteJump(kLitRefuses, reinterpret_cast<const void *>(&FakeRefuses));
    WriteJump(kLitQuota, reinterpret_cast<const void *>(&FakeQuota));
    WriteJump(kLitImport, reinterpret_cast<const void *>(&FakeImport));
    WriteJump(kLitExport, reinterpret_cast<const void *>(&FakeExport));
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    WriteJump(kLitRemove, reinterpret_cast<const void *>(&FakeRemove));
    WriteJump(kLitAdd, reinterpret_cast<const void *>(&FakeAdd));
    WriteJump(kLitPay, reinterpret_cast<const void *>(&FakePay));
    WriteJump(kLitSellInto, reinterpret_cast<const void *>(&FakeSellInto));
    WriteJump(kLitBuyFrom, reinterpret_cast<const void *>(&FakeBuyFrom));
    WriteJump(kLitSellTo, reinterpret_cast<const void *>(&FakeSellTo));
    WriteJump(kLitRoad, reinterpret_cast<const void *>(&FakeRoad));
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
        {&zr::kTraderQuotaReached, "trader_quota_reached", 0x5b8e00, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x16, 0x2b}, 5, ri::Kind::kPure, 14},
        {&zr::kTraderCanSellTo, "trader_can_sell_to", 0x5b8ee0, {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x33, 0xc9, 0x57}, 4, ri::Kind::kPure, 8},
        {&zr::kCityCanImportGoods, "city_can_import_goods", 0x5b9930, {0x81, 0x3d, 0x64, 0x6a, 0xfe, 0x00, 0x30, 0xf8}, 2, ri::Kind::kPure, 8},
        {&zr::kTraderCanBuyFrom, "trader_can_buy_from", 0x5b9610, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24}, 3, ri::Kind::kStateful, 40},
        {&zr::kTraderBuyOneLoad, "trader_buy_one_load", 0x5b9810, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x55, 0x33, 0xc9}, 2, ri::Kind::kStateful, 17},
        {&zr::kTraderCanSellInto, "trader_can_sell_into", 0x5b9990, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x18}, 3, ri::Kind::kStateful, 50},
        {&zr::kTraderSellOneLoad, "trader_sell_one_load", 0x5b9bd0, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x33, 0xc9}, 2, ri::Kind::kStateful, 39},
        {&zr::kFinancePayImport, "finance_pay_import", 0x5b9da0, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x0d, 0x64, 0x6a}, 2, ri::Kind::kStateful, 0},
        {&zr::kTraderRecordSold, "trader_record_sold", 0x5b9e40, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, 2, ri::Kind::kStateful, 0},
        {&zr::kTraderRecordBought, "trader_record_bought", 0x5b9e90, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, 2, ri::Kind::kStateful, 0},
        {&zr::kCaravanRecheckStorage, "caravan_recheck_storage", 0x5b8f90, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x14, 0x53}, 5, ri::Kind::kStateful, 65},
        {&zr::kShipRecheckStorage, "ship_recheck_storage", 0x5ba3a0, {0xa1, 0xec, 0x2c, 0x78, 0x00, 0x83, 0xec, 0x0c}, 5, ri::Kind::kStateful, 54},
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
    // The declared writes, each as (address, size, stride, count).
    struct W {
        const ri::Replaced *r;
        std::vector<std::vector<DWORD>> regions;
    };
    const DWORD storeWrites[][4] = {{kLitBuildings + 0x12, 2, kLitBuildingSize, kLitBuildingCount},
                                    {kLitBuildings + 0x3c, 2, kLitBuildingSize, kLitBuildingCount},
                                    {kLitStockOther, 36 * 4, 36 * 4, 1},
                                    {kLitStockStore, 2 * 36 * 4, 2 * 36 * 4, 1},
                                    {kLitTileCache, 228 * 228 * 4, 228 * 228 * 4, 1}};
    std::vector<std::vector<DWORD>> buyOne = {{kLitStorages + 0x30, 1, kLitStorageSize, kLitStorageCount},
                                              {kLitMoney, 4, 4, 1},
                                              {kLitIncome, 4, 4, 1}};
    std::vector<std::vector<DWORD>> sellOne = {{kLitStorages + 0x2e, 2, kLitStorageSize, kLitStorageCount},
                                               {kLitMoney, 4, 4, 1},
                                               {kLitExpense, 4, 4, 1}};
    for (const auto &w : storeWrites) {
        buyOne.push_back({w[0], w[1], w[2], w[3]});
        sellOne.push_back({w[0], w[1], w[2], w[3]});
    }
    const W writes[] = {
        {&zr::kTraderQuotaReached, {}},
        {&zr::kTraderCanSellTo, {}},
        {&zr::kCityCanImportGoods, {}},
        {&zr::kTraderCanBuyFrom, {{kLitGoodToGet, 4, 4, 1}}},
        {&zr::kTraderBuyOneLoad, buyOne},
        {&zr::kTraderCanSellInto, {{kLitStorages + 0x2e, 1, kLitStorageSize, kLitStorageCount}}},
        {&zr::kTraderSellOneLoad, sellOne},
        {&zr::kFinancePayImport, {{kLitMoney, 4, 4, 1}, {kLitExpense, 4, 4, 1}}},
        {&zr::kTraderRecordSold, {{kLitTraders + 4, 4, kLitTraderSize, kLitTraderCount},
                                  {kLitTraders + 0x2c, 0x24, kLitTraderSize, kLitTraderCount},
                                  {kLitTraders + 0x54, 4, kLitTraderSize, kLitTraderCount}}},
        {&zr::kTraderRecordBought, {{kLitTraders + 0, 4, kLitTraderSize, kLitTraderCount},
                                    {kLitTraders + 8, 0x24, kLitTraderSize, kLitTraderCount},
                                    {kLitTraders + 0x50, 4, kLitTraderSize, kLitTraderCount}}},
        {&zr::kCaravanRecheckStorage, {{kLitExportable, 88, 88, 1},
                                       {kLitImportable, 88, 88, 1},
                                       {kLitStorages + 0x2e, 1, kLitStorageSize, kLitStorageCount},
                                       {kLitRoadResult, 8, 8, 1},
                                       {kLitWalkOffset, 4, 4, 1},
                                       {kLitGoodToGet, 4, 4, 1}}},
        {&zr::kShipRecheckStorage, {{kLitShipGood, 4, 4, 1},
                                    {kLitExportable, 88, 88, 1},
                                    {kLitImportable, 88, 88, 1},
                                    {kLitStorages + 0x2e, 1, kLitStorageSize, kLitStorageCount},
                                    {kLitRoadResult, 8, 8, 1},
                                    {kLitGoodToGet, 4, 4, 1}}},
    };
    bool regionsOk = true;
    for (const W &w : writes) {
        bool ok = w.r->impl.writeCount == static_cast<int>(w.regions.size());
        for (int k = 0; ok && k < w.r->impl.writeCount; ++k) {
            const ri::Region &g = w.r->impl.writes[k];
            const std::vector<DWORD> &e = w.regions[static_cast<size_t>(k)];
            ok = g.address == e[0] && g.size == e[1] && g.stride == e[2] && g.count == e[3];
        }
        if (!ok) {
            std::printf("FAIL the declared writes of %s\n", w.r->name);
        }
        regionsOk = regionsOk && ok;
    }
    Check(regionsOk, "registrations: the declared writes (storage records' +0x2e, +0x2f, +0x30; the money, export "
                     "income, import expense; the trader records' fields; the two arrays; the road tile and 0xda2418; "
                     "the dword can buy declares; what putting in and taking out declare)");
    // The callees: kind and target, in the order of the lists.
    struct C {
        const ri::Replaced *r;
        std::vector<const void *> callees; // a Site or a Replaced
    };
    const C calls[] = {
        {&zr::kTraderQuotaReached, {&zr::kBuildingMain}},
        {&zr::kTraderCanSellTo, {&zr::kStorageRefusesGoods, &zr::kTraderQuotaReached, &zr::kCityCanImportGoods}},
        {&zr::kCityCanImportGoods, {}},
        {&zr::kTraderCanBuyFrom, {&zr::kBuildingCostSite, &zr::kCityCanExportSite, &zr::kTraderQuotaReached, &zr::kBuildingStorageAmount}},
        {&zr::kTraderBuyOneLoad, {&zr::kCityCanExportSite, &zr::kBuildingStorageAmount, &zr::kStorageRemoveGoods}},
        {&zr::kTraderCanSellInto, {&zr::kBuildingCostSite, &zr::kTraderCanSellTo}},
        {&zr::kTraderSellOneLoad, {&zr::kCityCanImportGoods, &zr::kStorageAddGoods, &zr::kFinancePayImport}},
        {&zr::kFinancePayImport, {}},
        {&zr::kTraderRecordSold, {}},
        {&zr::kTraderRecordBought, {}},
        {&zr::kCaravanRecheckStorage, {&zr::kCityCanExportSite, &zr::kCityCanImportGoods, &zr::kBuildingCostSite,
                                       &zr::kTraderCanSellInto, &zr::kTraderCanBuyFrom, &zr::kTraderCanSellTo, &zr::kRoadAccessSite}},
        {&zr::kShipRecheckStorage, {&zr::kCityCanExportSite, &zr::kCityCanImportGoods, &zr::kTraderCanSellInto,
                                    &zr::kTraderCanBuyFrom, &zr::kTraderCanSellTo}},
    };
    bool callsOk = true;
    for (const C &c : calls) {
        bool ok = c.r->calls.count == static_cast<int>(c.callees.size());
        for (int k = 0; ok && k < c.r->calls.count; ++k) {
            const ri::Callee &e = c.r->calls.list[k];
            const void *want = c.callees[static_cast<size_t>(k)];
            ok = e.kind == ri::CalleeKind::kTwice ? static_cast<const void *>(e.site) == want
                                                    : static_cast<const void *>(e.replaced) == want;
        }
        if (!ok) {
            std::printf("FAIL the callees of %s\n", c.r->name);
        }
        callsOk = callsOk && ok;
    }
    const BYTE exportBytes[8] = {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0xc0};
    Check(callsOk && zr::kCityCanExportSite.address == kLitExport &&
              std::strcmp(zr::kCityCanExportSite.name, "city_can_export_goods") == 0 &&
              std::memcmp(zr::kCityCanExportSite.expect, exportBytes, 8) == 0 && zr::kBuildingCostSite.address == kLitCost &&
              zr::kRoadAccessSite.address == kLitRoad,
          "registrations: the callees (run twice: building_cost, city_can_export_goods 0x5b92e0, map_has_road_access; "
          "the replaced ones of this file and of the storage and query files)");
    Check(zr::kTraders == kLitTraders && zr::kTraderSize == kLitTraderSize && zr::kEmpireCities == kLitCities &&
              zr::kEmpireCitySize == kLitCitySize && zr::kTreasury == kLitMoney && zr::kExportIncome == kLitIncome &&
              zr::kImportExpense == kLitExpense && zr::kGoodsPrice == kLitPrice && zr::kShipImportGood == kLitShipGood &&
              zr::kShipTradeOn == kLitShipOn && zr::kExportable == kLitExportable && zr::kImportable == kLitImportable &&
              zr::kFigureRecType == 0xa && zr::kFigureRecCity == 0x6e && zr::kFigureRecBought == 0x6f &&
              zr::kFigureRecSold == 0x74 && zr::kFigureRecTrader == 0x7f && zr::kBuildingWord20 == 0x20 &&
              zr::kBuildingRoadX == 0x26 && zr::kBuildingRoadY == 0x28 && zr::kBuildingHasRoad == 0x44 &&
              zr::kBuildingFacing == 0xac && zr::kStorageEmptyAll == 9 && zr::kStorageImportGood == 0x2e &&
              zr::kStorageImportGood2 == 0x2f && zr::kStorageExportGood == 0x30,
          "constants: the implementation's addresses and fields are the disassembly's");

    QuotaCases();
    SellToCases();
    ImportCases();
    BuyFromCases();
    PayAndRecordCases();
    ShipFacingCases();
    BuyFromLoadCases();
    BuyOneCases();
    SellIntoCases();
    SellOneCases();
    CaravanRoadCases();
    RecordBeyondCases();
    for (auto &t : g_marks) { // the hand-written cases ran without the totals; only the random ones count the marks
        t.clear();
    }
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);

    for (int fi = 0; fi < kFns; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char text[400];
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks[fi], r.branches.count, &none).c_str());
        Check(none, text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
