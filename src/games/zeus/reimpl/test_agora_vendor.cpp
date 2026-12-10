// Offline test of games/zeus/reimpl/agora_vendor: the agora vendor's six helpers (where it walks to fetch goods,
// whether it carries anything, the loads it may take from three kinds of building, the release of a carrier) against
// what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range
// (core::site::g_imageShift) with fake callees (no game, no DLL). The test places its data at addresses it writes as
// literals (not the implementation's constants).
//
// The callees are recorded (which, and their arguments, in order): the road access 0x4a3b40 and the food total
// 0x40cac0 (still the original's) and building_storage_amount 0x48afa0 (replaced; here a fake as well, so that the
// test chooses the stock) answer from their arguments, the road access writing its two dwords when it answers yes.
// Hand-written cases with the whole eax and the memory as literals; random states against a model written a second
// way (by what each function means, not instruction by instruction) that calls the same fakes: the result, the calls
// and the memory must be the same, and every byte that changed must be one the registration declares. Every branch
// mark reached, and every entry of the granary count's jump table tried. This checks our code against our reading of
// the original; that it is the same as the original is shown by the comparison with the exe's own code and in the
// game.
#include "games/zeus/reimpl/agora_vendor.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/building_queries.h"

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
constexpr DWORD kLitRoadResult = 0xf13940, kLitWalkOffset = 0xda2418, kLitGoodToGet = 0x91ea0c;
constexpr DWORD kLitRoad = 0x4a3b40, kLitAmount = 0x48afa0, kLitTotal = 0x40cac0;

// The copy of the game's range: from the image's base to past the road access's two dwords.
constexpr DWORD kLow = 0x400000, kHigh = 0xf20000, kSize = kHigh - kLow;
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
// A building's and a figure's field (the number in 32 bits, as the game computes it).
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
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

// The answers: a function of the arguments and a salt the cases change. The road access says no for about a third
// of its arguments (or always / never, by g_roadMode); when it says yes it writes the two dwords the original writes,
// with something in their upper halves (the callers read the lower ones). Its yes is sometimes a number whose low
// byte is 0 (0x100, 0x80000000) or a negative one: the original tests the whole eax (0x4ce13a, 0x4ce158).
u32 g_salt = 0;
int g_roadMode = 0; // 0 by the arguments, 1 always no, 2 always yes, 3 no for any size but 3
int g_roadYes = 0;  // when not 0, the answer for yes
u32 Mix(u32 a, u32 b, u32 c)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + g_salt) * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}
int __cdecl FakeRoad(int x, int y, int size)
{
    g_calls.push_back({'r', x, y, size});
    const u32 h = Mix(static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size));
    bool yes = h % 3u != 0;
    if (g_roadMode == 1) {
        yes = false;
    }
    else if (g_roadMode == 2) {
        yes = true;
    }
    else if (g_roadMode == 3) {
        yes = size == 3;
    }
    if (!yes) {
        return 0;
    }
    Wr<u32>(kLitRoadResult, 0x51000000u + static_cast<u32>(y) * 3u);
    Wr<u32>(kLitRoadResult + 4, 0x62000000u + static_cast<u32>(x) * 5u);
    if (g_roadYes != 0) {
        return g_roadYes;
    }
    switch ((h >> 8) % 5u) {
    case 0: return 0x100;
    case 1: return static_cast<int>(0x80000000u);
    case 2: return -1;
    default: return static_cast<int>(1u + (h & 0x7fu));
    }
}
// building_storage_amount: -50 .. 849, often near the steps of 100, sometimes far out.
int __cdecl FakeAmount(int building, int good)
{
    g_calls.push_back({'a', building, good, 0});
    const u32 h = Mix(static_cast<u32>(building), static_cast<u32>(good), 11u);
    switch (h % 8u) {
    case 0: return static_cast<int>((h >> 8) % 6u) * 100 - 1;
    case 1: return static_cast<int>((h >> 8) % 6u) * 100;
    case 2: return 0;
    case 3: return static_cast<int>(h >> 3); // any number
    default: return static_cast<int>((h >> 8) % 900u) - 50;
    }
}
// The food total 0x40cac0: -100 .. 1299 mostly.
int __cdecl FakeTotal(int building)
{
    g_calls.push_back({'t', building, 0, 0});
    const u32 h = Mix(static_cast<u32>(building), 5u, 23u);
    switch (h % 6u) {
    case 0: return 0;
    case 1: return static_cast<int>(h >> 2);
    default: return static_cast<int>((h >> 8) % 1400u) - 100;
    }
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the memory the cases set and check: buildings and figures -3 .. 299, the road access's dwords, 0xda2418 and
// 0x91ea0c.

struct Part {
    DWORD low, high;
};
constexpr int kTown = 300; // the buildings and figures the random states fill
constexpr Part kParts[] = {
    {kLitBuildings - 3 * kLitBuildingSize, kLitBuildings + kTown * kLitBuildingSize},
    {kLitFigures - 3 * kLitFigureSize, kLitFigures + kTown * kLitFigureSize},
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

// --- the functions

enum class Fn { kGoTo, kCarries, kCounters, kStorage, kGranary, kRelease };
constexpr int kFns = 6;

struct Args {
    int a[6];
};

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kGoTo: return zr::kVendorGoToStorage;
    case Fn::kCarries: return zr::kVendorCarriesAnything;
    case Fn::kCounters: return zr::kVendorLoadsFromCounters;
    case Fn::kStorage: return zr::kVendorLoadsFromStorage;
    case Fn::kGranary: return zr::kVendorLoadsFromGranary;
    default: return zr::kVendorReleaseCarrier;
    }
}
int Ours(Fn f, const Args &x)
{
    const int *a = x.a;
    switch (f) {
    case Fn::kGoTo: return zr::VendorGoToStorage(a[0], a[1]);
    case Fn::kCarries: return zr::VendorCarriesAnything(a[0]);
    case Fn::kCounters: return zr::VendorLoadsFromCounters(a[0], a[1], a[2], a[3], a[4], a[5]);
    case Fn::kStorage: return zr::VendorLoadsFromStorage(a[0], a[1], a[2], a[3], a[4], a[5]);
    case Fn::kGranary: return zr::VendorLoadsFromGranary(a[0], a[1], a[2], a[3], a[4], a[5]);
    default: return zr::VendorReleaseCarrier(a[0]);
    }
}

// --- the model: a second reading of the disassembly, by what each function means

s32 Wrap(long long v) // the 32-bit result of the original's arithmetic
{
    return static_cast<s32>(static_cast<u32>(static_cast<unsigned long long>(v)));
}
// The room for loads: 0 when there is none; else its hundreds, at least 1.
s32 Cap(s32 room)
{
    if (room <= 0) {
        return 0;
    }
    return room / 100 < 1 ? 1 : room / 100;
}
int Clip(int bucket, int cap)
{
    const int r = bucket < cap ? bucket : cap;
    return r > 0 ? r : 0;
}

int ModelGoTo(int g, int b)
{
    Wr<u8>(FA(g, 0x38), 6);
    Wr<u16>(FA(g, 0x5e), static_cast<u16>(b));
    Wr<u8>(FA(g, 0x11), 0);
    const int x = Rd<s16>(BA(b, 6)), y = Rd<s16>(BA(b, 8));
    if (FakeRoad(x, y, Rd<u8>(BA(b, 3))) != 0 || FakeRoad(x, y, 3) != 0) {
        Wr<u16>(FA(g, 0x24), Rd<u16>(kLitRoadResult + 4));
        Wr<u16>(FA(g, 0x26), Rd<u16>(kLitRoadResult));
        return 0;
    }
    Wr<u8>(FA(g, 0x38), 7);
    Wr<u16>(FA(g, 0x24), Rd<u16>(FA(g, 0x2c)));
    Wr<u16>(FA(g, 0x26), Rd<u16>(FA(g, 0x2e)));
    return 0;
}
int ModelCarries(int g)
{
    for (int i = 0; i < 5; ++i) {
        if (Rd<u32>(FA(g, 0xc4 + 4 * static_cast<DWORD>(i))) != 0) {
            return 1;
        }
    }
    return 0;
}
s32 SlotOf(int b, int slot)
{
    return Rd<s16>(kLitBuildings + 0x56 + static_cast<u32>(b) * kLitBuildingSize + static_cast<u32>(slot) * 2u);
}
int ModelCounters(const int *a)
{
    const s32 cap = Cap(Wrap(400LL - SlotOf(a[2], a[5]) - static_cast<long long>(a[4])));
    if (cap == 0) {
        return 0;
    }
    const int dc = Rd<s16>(BA(a[3], 0xdc)) / 100, c74 = Rd<s16>(BA(a[3], 0x74)) / 100;
    const int s = dc < c74 ? dc : c74;
    const int bucket = s >= 4 ? 4 : (s >= 1 ? s : 0);
    return Clip(bucket, cap);
}
int ModelStorage(const int *a)
{
    const s32 cap = Cap(Wrap(400LL - SlotOf(a[2], a[5]) - static_cast<long long>(a[4])));
    if (cap == 0) {
        return 0;
    }
    const int n = FakeAmount(a[3], a[0]);
    const int bucket = n >= 400 ? 4 : (n >= 100 ? n / 100 : (n > 0 ? 1 : 0));
    return Clip(bucket, cap);
}
int ModelGranary(const int *a)
{
    s32 room;
    if (static_cast<u32>(a[5]) < 8u) {
        room = Wrap(1100LL - static_cast<long long>(a[4]) - FakeTotal(a[2]));
    }
    else {
        room = Wrap(800LL - SlotOf(a[2], a[5]) - static_cast<long long>(a[4]));
    }
    const s32 cap = Cap(room);
    if (cap == 0) {
        return 0;
    }
    const int s = SlotOf(a[3], a[1]);
    const int bucket = s >= 800 ? 8 : (s >= 100 ? s / 100 : (s > 0 ? 1 : 0));
    return Clip(bucket, cap);
}
int ModelRelease(int b)
{
    for (int i = 0; i < 6; ++i) {
        const DWORD slot = BA(b, 0x56 + 2 * static_cast<DWORD>(i));
        const int id = Rd<s16>(slot);
        if (id != 0 && Rd<u8>(FA(id, 0xe)) != 2) {
            Wr<u8>(FA(id, 0xe), 2);
            Wr<s16>(slot, 0);
            Wr<u8>(BA(b, 0xa8), static_cast<u8>(Rd<u8>(BA(b, 0xa8)) - 1));
            return static_cast<int>(((static_cast<u32>(b) * 35u) & 0xffffff00u) | 1u);
        }
    }
    return 0;
}
int Model(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kGoTo: return ModelGoTo(x.a[0], x.a[1]);
    case Fn::kCarries: return ModelCarries(x.a[0]);
    case Fn::kCounters: return ModelCounters(x.a);
    case Fn::kStorage: return ModelStorage(x.a);
    case Fn::kGranary: return ModelGranary(x.a);
    default: return ModelRelease(x.a[0]);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

// Ours against the model from the same state; the state is put back. Prints only what is wrong.
bool Against(Fn f, const Args &x, bool inDomain = true)
{
    const ri::Replaced &reg = Reg(f);
    const std::vector<u8> before = Save();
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
            std::printf("FAIL %s(%d, %d, %d, %d, %d, %d): result %d (model %d), calls %zu (model %zu), first difference "
                        "0x%lx, first byte outside the declared 0x%lx\n",
                        reg.name, x.a[0], x.a[1], x.a[2], x.a[3], x.a[4], x.a[5], got, want, calls.size(),
                        wantCalls.size(), static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

void GoToCases()
{
    ClearData();
    Wr<u8>(BA(12, 3), 2);
    Wr<s16>(BA(12, 6), 40);
    Wr<s16>(BA(12, 8), 55);
    Wr<s16>(FA(7, 0x2c), 101);
    Wr<s16>(FA(7, 0x2e), 102);
    Wr<u8>(FA(7, 0x11), 9);
    Wr<u8>(FA(7, 0x38), 1);
    g_roadMode = 2;
    g_calls.clear();
    int r = zr::VendorGoToStorage(7, 12);
    Check(r == 0 && g_calls.size() == 1 && g_calls[0] == Call{'r', 40, 55, 2} && Rd<u8>(FA(7, 0x38)) == 6 &&
              Rd<u16>(FA(7, 0x5e)) == 12 && Rd<u8>(FA(7, 0x11)) == 0 && Rd<u16>(FA(7, 0x24)) == 200 &&
              Rd<u16>(FA(7, 0x26)) == 165,
          "go_to_storage, a road at the first question (x 40, y 55, size 2): action 6, building 12, +0x11 0, the "
          "destination the low words of 0xf13944 (200) and 0xf13940 (165); 0");
    ClearData();
    Wr<u8>(BA(12, 3), 0);
    Wr<s16>(BA(12, 6), 40);
    Wr<s16>(BA(12, 8), 55);
    g_roadMode = 3;
    g_calls.clear();
    r = zr::VendorGoToStorage(7, 12);
    Check(r == 0 && g_calls.size() == 2 && g_calls[0] == Call{'r', 40, 55, 0} && g_calls[1] == Call{'r', 40, 55, 3} &&
              Rd<u8>(FA(7, 0x38)) == 6 && Rd<u16>(FA(7, 0x24)) == 200 && Rd<u16>(FA(7, 0x26)) == 165,
          "go_to_storage, no road for the building's size, one for size 3: the destination from the second answer");
    ClearData();
    Wr<s16>(BA(-2, 6), -3);
    Wr<s16>(BA(-2, 8), 70);
    Wr<u8>(BA(-2, 3), 5);
    Wr<s16>(FA(7, 0x2c), 101);
    Wr<s16>(FA(7, 0x2e), -102);
    Wr<u32>(kLitRoadResult, 0x11112222u);
    Wr<u32>(kLitRoadResult + 4, 0x33334444u);
    g_roadMode = 1;
    g_calls.clear();
    r = zr::VendorGoToStorage(7, -2);
    Check(r == 0 && g_calls.size() == 2 && g_calls[0] == Call{'r', -3, 70, 5} && g_calls[1] == Call{'r', -3, 70, 3} &&
              Rd<u8>(FA(7, 0x38)) == 7 && Rd<u16>(FA(7, 0x5e)) == 0xfffe && Rd<s16>(FA(7, 0x24)) == 101 &&
              Rd<s16>(FA(7, 0x26)) == -102 && Rd<u32>(kLitRoadResult) == 0x11112222u,
          "go_to_storage, no road at all: action 7, the destination is the figure's own tile; building -2 (not "
          "checked) is read before the array and its low word 0xfffe stored");
    // The size byte is zero-extended (0x4ce101, 0x4ce11b): 0xff is passed as 255, not -1.
    ClearData();
    Wr<u8>(BA(12, 3), 0xff);
    Wr<s16>(BA(12, 6), 40);
    Wr<s16>(BA(12, 8), 55);
    g_roadMode = 3;
    g_calls.clear();
    r = zr::VendorGoToStorage(7, 12);
    Check(r == 0 && g_calls.size() == 2 && g_calls[0] == Call{'r', 40, 55, 255} && g_calls[1] == Call{'r', 40, 55, 3} &&
              Rd<u8>(FA(7, 0x38)) == 6 && Rd<u16>(FA(7, 0x24)) == 200 && Rd<u16>(FA(7, 0x26)) == 165,
          "go_to_storage, size byte 0xff: the road access is asked with size 255, then with 3");
    // The road access's answer is tested as a whole eax (0x4ce13a): a yes whose low byte is 0 is a yes.
    const int yeses[] = {0x100, static_cast<int>(0x80000000u), -1};
    bool whole = true;
    for (const int yes : yeses) {
        ClearData();
        Wr<u8>(BA(12, 3), 2);
        Wr<s16>(BA(12, 6), 40);
        Wr<s16>(BA(12, 8), 55);
        Wr<s16>(FA(7, 0x2c), 101);
        Wr<s16>(FA(7, 0x2e), 102);
        g_roadMode = 2;
        g_roadYes = yes;
        g_calls.clear();
        r = zr::VendorGoToStorage(7, 12);
        whole = whole && r == 0 && g_calls.size() == 1 && g_calls[0] == Call{'r', 40, 55, 2} &&
                Rd<u8>(FA(7, 0x38)) == 6 && Rd<u16>(FA(7, 0x24)) == 200 && Rd<u16>(FA(7, 0x26)) == 165;
    }
    g_roadYes = 0;
    Check(whole, "go_to_storage, the road access answers 0x100, 0x80000000 or -1 at the first question: a yes (one "
                 "call, action 6, the destination from 0xf13944 and 0xf13940); 0");
    g_roadMode = 0;
}

void CarriesCases()
{
    ClearData();
    Check(zr::VendorCarriesAnything(5) == 0, "carries_anything, five zero dwords: 0");
    Wr<u32>(FA(5, 0xd4), 0x80000000u);
    Check(zr::VendorCarriesAnything(5) == 1, "carries_anything, the fifth dword not 0: 1 (all of eax)");
    Wr<u32>(FA(5, 0xc4), 1);
    Check(zr::VendorCarriesAnything(5) == 1 && zr::VendorCarriesAnything(4) == 0,
          "carries_anything, the first dword not 0: 1; another figure: 0");
    Wr<u32>(FA(-1, 0xd0), 7); // the record before the array, read as the original would
    Check(zr::VendorCarriesAnything(-1) == 1, "carries_anything, figure -1 reads the bytes before the array");
}

void CountersCases()
{
    ClearData();
    // Building 3 slot 2 holds 120; carried 50: room 230, cap 2. Building 4: +0xdc 350, +0x74 510: s = 3.
    Wr<s16>(BA(3, 0x56 + 4), 120);
    Wr<s16>(BA(4, 0xdc), 350);
    Wr<s16>(BA(4, 0x74), 510);
    Check(zr::VendorLoadsFromCounters(77, 88, 3, 4, 50, 2) == 2, "loads_from_counters: room 230 (cap 2), stock 3: 2");
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, 0, 2) == 2 && zr::VendorLoadsFromCounters(0, 0, 3, 4, 200, 2) == 1,
          "loads_from_counters: room 280 (cap 2): 2; room 80 (cap at least 1): 1");
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, 280, 2) == 0 && zr::VendorLoadsFromCounters(0, 0, 3, 4, 281, 2) == 0,
          "loads_from_counters: room 0 or below: 0");
    Wr<s16>(BA(4, 0x74), 99);
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, -2000, 2) == 0,
          "loads_from_counters: the smaller counter 99 (0 hundreds): 0, however large the room");
    Wr<s16>(BA(4, 0x74), 30000);
    Wr<s16>(BA(4, 0xdc), 30000);
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, -2000, 2) == 4, "loads_from_counters: both counters 300 hundreds: 4");
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, 0x7fffffff, 2) == 0,
          "loads_from_counters: 400 - 120 - 0x7fffffff is below 0: 0");
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, static_cast<int>(0x80000000u), 2) == 0,
          "loads_from_counters: 400 - 120 + 0x80000000 wraps below 0: 0");
    Wr<s16>(BA(3, 0x54), -500); // slot -1
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, 0, -1) == 4, "loads_from_counters: slot -1 reads +0x54 (room 900)");
    // (slot + building * 140) * 2 is taken in 32 bits: slot 0x7fffffff is slot -1's word, 0x80000000 slot 0's.
    Wr<s16>(BA(3, 0x56), 250);
    Check(zr::VendorLoadsFromCounters(0, 0, 3, 4, 0, 0x7fffffff) == 4 &&
              zr::VendorLoadsFromCounters(0, 0, 3, 4, 0, static_cast<int>(0x80000000u)) == 1,
          "loads_from_counters: slot 0x7fffffff reads +0x54 (room 900): 4; slot 0x80000000 reads +0x56 (250, room "
          "150): 1");
}

int g_amountAnswer = 0;
int __cdecl FixedAmount(int building, int good)
{
    g_calls.push_back({'a', building, good, 0});
    return g_amountAnswer;
}

void StorageCases()
{
    ClearData();
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FixedAmount));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    Wr<s16>(BA(3, 0x56 + 6), 50); // slot 3
    const int answers[] = {-5, 0, 1, 99, 100, 199, 200, 299, 300, 399, 400, 100000};
    const int want[] = {0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 3}; // room 350: cap 3
    bool all = true;
    for (int i = 0; i < 12; ++i) {
        g_amountAnswer = answers[i];
        g_calls.clear();
        const int r = zr::VendorLoadsFromStorage(9, 77, 3, 25, 0, 3);
        all = all && r == want[i] && g_calls.size() == 1 && g_calls[0] == Call{'a', 25, 9, 0};
    }
    Check(all, "loads_from_storage: building_storage_amount (25, 9) of -5, 0, 1, 99, 100 .. 400 and more with room "
               "350: 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 3 (1 .. 99 gives 1)");
    g_calls.clear();
    Check(zr::VendorLoadsFromStorage(9, 77, 3, 25, 350, 3) == 0 && g_calls.empty(),
          "loads_from_storage: no room: 0 before the stock is asked");
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
}

void GranaryCases()
{
    ClearData();
    // Granary 6 holds 650 of good 2 (word 2 of +0x56): 6 loads; building 3's slot 9 holds 300.
    Wr<s16>(BA(6, 0x56 + 4), 650);
    Wr<s16>(BA(3, 0x56 + 18), 300);
    g_calls.clear();
    int r = zr::VendorLoadsFromGranary(1, 2, 3, 6, 100, 9);
    Check(r == 4 && g_calls.empty(), "loads_from_granary, slot 9: room 800 - 300 - 100 = 400 (cap 4), stock 6: 4");
    // Every entry of the table: 0 .. 7 ask the food total, 8 .. 19 and the slots past them read the slot's word.
    bool table = true;
    for (int slot = -2; slot <= 22; ++slot) {
        g_calls.clear();
        zr::VendorLoadsFromGranary(1, 2, 3, 6, 100, slot);
        const bool food = slot >= 0 && slot <= 7;
        table = table && (food ? (g_calls.size() == 1 && g_calls[0] == Call{'t', 3, 0, 0}) : g_calls.empty());
    }
    Check(table, "loads_from_granary: slots 0 .. 7 ask the food total of the building (0x40cac0), slots -2, -1, 8 .. 22 "
                 "do not");
    // Slots above 19 as unsigned take the jump at 0x4ceeb7; the word's address is taken in 32 bits, so 0x7fffffff reads
    // slot -1's word (+0x54) and 0x80000000 slot 0's (+0x56).
    Wr<s16>(BA(3, 0x54), 500);
    g_calls.clear();
    r = zr::VendorLoadsFromGranary(1, 2, 3, 6, 100, 0x7fffffff);
    const bool high = r == 2 && g_calls.empty();
    r = zr::VendorLoadsFromGranary(1, 2, 3, 6, 100, static_cast<int>(0x80000000u));
    Check(high && r == 6 && g_calls.empty(),
          "loads_from_granary: slot 0x7fffffff reads +0x54 (500; room 200, cap 2): 2; slot 0x80000000 reads +0x56 (0; "
          "room 700, cap 7), stock 6: 6; neither asks the food total");
    Wr<s16>(BA(3, 0x54), 0);
    const s16 stocks[] = {-1, 0, 1, 99, 100, 250, 300, 400, 500, 600, 700, 799, 800, 32767, -32768};
    const int loads[] = {0, 0, 1, 1, 1, 2, 3, 4, 5, 6, 7, 7, 8, 8, 0};
    bool ladder = true;
    for (int i = 0; i < 15; ++i) {
        Wr<s16>(BA(6, 0x56 + 4), stocks[i]);
        ladder = ladder && zr::VendorLoadsFromGranary(1, 2, 3, 6, -10000, 9) == loads[i];
    }
    Check(ladder, "loads_from_granary: stock -1, 0, 1, 99, 100, 250 .. 800, 32767, -32768 as a signed word with room "
                  "for 100 loads: 0, 0, 1, 1, 1, 2, 3, 4, 5, 6, 7, 7, 8, 8, 0");
    Wr<s16>(BA(6, 0x56 + 4), 800);
    Check(zr::VendorLoadsFromGranary(1, 2, 3, 6, 700, 9) == 0 && zr::VendorLoadsFromGranary(1, 2, 3, 6, 450, 9) == 1,
          "loads_from_granary: no room (800 - 300 - 700): 0; room 50: at least 1");
    Wr<s16>(BA(6, 0x54), 300);
    Check(zr::VendorLoadsFromGranary(1, -1, 3, 6, 0, 9) == 3, "loads_from_granary: good -1 reads +0x54");
}

void ReleaseCases()
{
    ClearData();
    Wr<s16>(BA(20, 0x56), 0);
    Wr<s16>(BA(20, 0x58), 31);
    Wr<s16>(BA(20, 0x5a), 32);
    Wr<u8>(BA(20, 0xa8), 0);
    Wr<u8>(FA(31, 0xe), 2);
    Wr<u8>(FA(32, 0xe), 1);
    int r = zr::VendorReleaseCarrier(20);
    Check(r == 0x201 && Rd<u8>(FA(32, 0xe)) == 2 && Rd<s16>(BA(20, 0x5a)) == 0 && Rd<s16>(BA(20, 0x58)) == 31 &&
              Rd<u8>(BA(20, 0xa8)) == 0xff,
          "release_carrier: slot 0 empty, slot 1's figure already 2, slot 2's let go (state 2, slot 0, +0xa8 0 - 1 = "
          "0xff); eax 0x201 (20 * 35 = 0x2bc with al 1)");
    r = zr::VendorReleaseCarrier(20);
    Check(r == 0 && Rd<u8>(BA(20, 0xa8)) == 0xff, "release_carrier: nobody left to let go: 0, nothing written");
    Wr<s16>(BA(20, 0x60), -1);
    Wr<u8>(FA(-1, 0xe), 1);
    r = zr::VendorReleaseCarrier(20);
    Check(r == 0x201 && Rd<u8>(FA(-1, 0xe)) == 2 && Rd<s16>(BA(20, 0x60)) == 0 && Rd<u8>(BA(20, 0xa8)) == 0xfe,
          "release_carrier: slot 5 names figure -1 (the record before the array, not checked): let go");
}

// --- random states

std::mt19937 g_rng(0x5eed1234u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}
s16 Stock()
{
    return static_cast<s16>(Pick({0, 0, 1, 99, 100, 101, 199, 200, 300, 399, 400, 500, 600, 700, 799, 800, Rnd(0, 900),
                                  Rnd(-50, 1200), -1, 32767, -32768}));
}

void RandomState()
{
    ClearData();
    g_salt = static_cast<u32>(g_rng());
    for (int b = 0; b < kTown; ++b) {
        Wr<u8>(BA(b, 3), static_cast<u8>(Rnd(0, 3) ? Rnd(0, 6) : Rnd(0x80, 0xff))); // zero-extended
        Wr<s16>(BA(b, 6), static_cast<s16>(Rnd(-3, 230)));
        Wr<s16>(BA(b, 8), static_cast<s16>(Rnd(-3, 230)));
        for (DWORD at = 0x52; at <= 0x84; at += 2) {
            Wr<s16>(BA(b, at), Stock());
        }
        Wr<s16>(BA(b, 0x74), Stock());
        Wr<s16>(BA(b, 0xdc), Stock());
        Wr<u8>(BA(b, 0xa8), static_cast<u8>(Rnd(0, 255)));
    }
    for (int g = 0; g < kTown; ++g) {
        Wr<u8>(FA(g, 0xe), static_cast<u8>(Pick({1, 1, 2, 2, 0, Rnd(0, 255)})));
        Wr<u8>(FA(g, 0x11), static_cast<u8>(Rnd(0, 255)));
        Wr<s16>(FA(g, 0x2c), static_cast<s16>(Rnd(-5, 300)));
        Wr<s16>(FA(g, 0x2e), static_cast<s16>(Rnd(-5, 300)));
        Wr<u8>(FA(g, 0x38), static_cast<u8>(Rnd(0, 20)));
        const int carried = Rnd(0, 5); // 5: nothing carried
        for (int i = 0; i < 5; ++i) {
            Wr<u32>(FA(g, 0xc4 + 4 * static_cast<DWORD>(i)),
                    i == carried || (carried < 5 && Rnd(0, 3) == 0) ? static_cast<u32>(Pick({1, 100, -1, Rnd(1, 1000)})) : 0u);
        }
    }
    // The buildings whose carriers are let go: figure numbers 0 .. 299 in their six slots.
    for (int b = 200; b < kTown; ++b) {
        for (int i = 0; i < 6; ++i) {
            Wr<s16>(BA(b, 0x56 + 2 * static_cast<DWORD>(i)), static_cast<s16>(Rnd(0, 2) ? Rnd(1, kTown - 1) : 0));
        }
    }
    Wr<u32>(kLitRoadResult, g_rng());
    Wr<u32>(kLitRoadResult + 4, g_rng());
}
int Carried()
{
    return Pick({0, 0, 50, 100, 250, 399, 400, Rnd(-100, 1500), Rnd(0, 900), 0x7fffffff, static_cast<int>(0x80000000u)});
}

void RandomCases()
{
    for (int epoch = 0; epoch < 60; ++epoch) {
        RandomState();
        for (int i = 0; i < 400; ++i) {
            Args x{};
            Against(Fn::kGoTo, {{Rnd(0, kTown - 1), Rnd(0, kTown - 1)}});
            Against(Fn::kCarries, {{Rnd(-3, kTown - 1)}}, true);
            for (int k = 0; k < 6; ++k) {
                x.a[k] = static_cast<int>(g_rng());
            }
            x.a[2] = Rnd(0, kTown - 1);
            x.a[3] = Rnd(0, kTown - 1);
            x.a[4] = Carried();
            // Slots -2 .. 22 and the two whose word's address wraps in 32 bits back to slot -1 and slot 0
            // (0x7fffffff, 0x80000000); other slots far out read far from the copy.
            x.a[5] = Rnd(0, 7) ? Rnd(-2, 22) : Pick({0x7fffffff, static_cast<int>(0x80000000u)});
            Against(Fn::kCounters, x);
            x.a[0] = Rnd(-1, 22);
            Against(Fn::kStorage, x);
            x.a[1] = Rnd(-1, 22);
            // 0x7fffffff and 0x80000000 take the jump at 0x4ceeb7 as large unsigned numbers and read slot -1's and
            // slot 0's word (the address wraps in 32 bits).
            x.a[5] = Rnd(0, 3) ? Rnd(0, 19) : Pick({-1, -2, 20, 21, 22, 0x7fffffff, static_cast<int>(0x80000000u)});
            Against(Fn::kGranary, x);
            // Only the buildings whose slots hold figure numbers of the town (the others hold stocks, numbers past
            // the copy of the figure array).
            Against(Fn::kRelease, {{Rnd(200, kTown - 1)}});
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
    g_memory = static_cast<u8 *>(VirtualAlloc(nullptr, kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (!g_memory) {
        std::printf("FAIL no memory for the copy of the game's range\n");
        return 1;
    }
    core::site::g_imageShift = reinterpret_cast<DWORD>(g_memory) - kLow;
    WriteJump(kLitRoad, reinterpret_cast<const void *>(&FakeRoad));
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    WriteJump(kLitTotal, reinterpret_cast<const void *>(&FakeTotal));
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
        {&zr::kVendorGoToStorage, "vendor_go_to_storage", 0x4ce0e0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x08}, 2, ri::Kind::kStateful, 4},
        {&zr::kVendorCarriesAnything, "vendor_carries_anything", 0x4ce260, {0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0, 0x8d, 0x14}, 1, ri::Kind::kPure, 4},
        {&zr::kVendorLoadsFromCounters, "vendor_loads_from_counters", 0x4ce760, {0x8b, 0x4c, 0x24, 0x0c, 0x8d, 0x04, 0xcd, 0x00}, 6, ri::Kind::kPure, 16},
        {&zr::kVendorLoadsFromStorage, "vendor_loads_from_storage", 0x4cec80, {0x8b, 0x4c, 0x24, 0x0c, 0x8d, 0x04, 0xcd, 0x00}, 6, ri::Kind::kPure, 14},
        {&zr::kVendorLoadsFromGranary, "vendor_loads_from_granary", 0x4ceeb0, {0x8b, 0x54, 0x24, 0x18, 0x83, 0xfa, 0x13, 0x77}, 6, ri::Kind::kStateful, 26},
        {&zr::kVendorReleaseCarrier, "vendor_release_carrier", 0x4cf270, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}, 1, ri::Kind::kStateful, 6},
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
    const ri::Replaced &go = zr::kVendorGoToStorage, &granary = zr::kVendorLoadsFromGranary,
                       &release = zr::kVendorReleaseCarrier;
    const bool regions =
        go.impl.writeCount == 6 && region(go, 0, kLitFigures + 0x11, 1, kLitFigureSize, kLitFigureCount) &&
        region(go, 1, kLitFigures + 0x24, 4, kLitFigureSize, kLitFigureCount) &&
        region(go, 2, kLitFigures + 0x38, 1, kLitFigureSize, kLitFigureCount) &&
        region(go, 3, kLitFigures + 0x5e, 2, kLitFigureSize, kLitFigureCount) && region(go, 4, kLitRoadResult, 8, 8, 1) &&
        region(go, 5, kLitWalkOffset, 4, 4, 1) && granary.impl.writeCount == 1 &&
        region(granary, 0, kLitGoodToGet, 4, 4, 1) && release.impl.writeCount == 3 &&
        region(release, 0, kLitFigures + 0xe, 1, kLitFigureSize, kLitFigureCount) &&
        region(release, 1, kLitBuildings + 0x56, 12, kLitBuildingSize, kLitBuildingCount) &&
        region(release, 2, kLitBuildings + 0xa8, 1, kLitBuildingSize, kLitBuildingCount) &&
        zr::kVendorCarriesAnything.impl.writeCount == 0 && zr::kVendorLoadsFromCounters.impl.writeCount == 0 &&
        zr::kVendorLoadsFromStorage.impl.writeCount == 0;
    Check(regions, "registrations: go_to_storage +0x11, +0x24 .. +0x27, +0x38, +0x5e of every figure, 0xf13940 + 8 and "
                   "0xda2418; the granary count the dword 0x91ea0c nothing writes; release_carrier the figures' +0xe, "
                   "the buildings' +0x56 .. +0x61 and +0xa8; the three others nothing");
    const bool calls =
        go.calls.count == 1 && go.calls.list[0].kind == ri::CalleeKind::kTwice && go.calls.list[0].site == &zr::kRoadAccessSite &&
        granary.calls.count == 1 && granary.calls.list[0].kind == ri::CalleeKind::kTwice &&
        granary.calls.list[0].site == &zr::kBuildingFoodTotalSite && zr::kVendorLoadsFromStorage.calls.count == 1 &&
        zr::kVendorLoadsFromStorage.calls.list[0].kind == ri::CalleeKind::kOurs &&
        zr::kVendorLoadsFromStorage.calls.list[0].replaced == &zr::kBuildingStorageAmount &&
        zr::kVendorCarriesAnything.calls.count == 0 && zr::kVendorLoadsFromCounters.calls.count == 0 &&
        release.calls.count == 0;
    Check(calls, "registrations: the callees (run twice: the road access, the food total; replaced: "
                 "building_storage_amount); the three others call nothing");
    const BYTE totalBytes[8] = {0x51, 0x8b, 0x0d, 0xa8, 0xfd, 0x0d, 0x01, 0x53};
    Check(zr::kBuildingFoodTotalSite.address == kLitTotal && std::strcmp(zr::kBuildingFoodTotalSite.name, "building_food_total_a") == 0 &&
              std::memcmp(zr::kBuildingFoodTotalSite.expect, totalBytes, 8) == 0 && zr::kRoadAccessSite.address == kLitRoad &&
              zr::kBuildingStorageAmount.address == kLitAmount,
          "sites: building_food_total_a 0x40cac0, map_has_road_access 0x4a3b40; building_storage_amount 0x48afa0");
    Check(zr::kFigureRecords == kLitFigures && zr::kFigureRecState == 0xe && zr::kFigureRecByte11 == 0x11 &&
              zr::kFigureRecDestX == 0x24 && zr::kFigureRecDestY == 0x26 && zr::kFigureRecX == 0x2c &&
              zr::kFigureRecY == 0x2e && zr::kFigureRecAction == 0x38 && zr::kFigureRecBuilding5e == 0x5e &&
              zr::kFigureRecCarried == 0xc4 && zr::kBuildingCounter74 == 0x74 && zr::kBuildingCarrierCount == 0xa8 &&
              zr::kBuildingCounterDc == 0xdc,
          "constants: the implementation's addresses and fields are the disassembly's");

    GoToCases();
    CarriesCases();
    CountersCases();
    StorageCases();
    GranaryCases();
    ReleaseCases();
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
