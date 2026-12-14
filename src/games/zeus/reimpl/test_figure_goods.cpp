// Offline test of games/zeus/reimpl/figure_goods: four helpers for the goods figures bring to buildings and for a
// house's image group (raw goods into an industry building's stock, the delivery marks, the image group of a house
// by its level and of a house) against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the
// game's address range (core::site::g_imageShift) with fake callees (no game, no DLL). The test places its data at
// addresses it writes as literals (not the implementation's constants), the exe's two tables of house image groups
// included (their values as read from the exe).
//
// The callees are fakes at their addresses that record the call and its argument: science_names 0x4200f0 (still the
// original's) with bits above al set (so that a test of the whole eax would be seen), building_main 0x49b920 and
// house_image_group_level 0x494e40 (replaced; called through their registrations) as the model. Hand-written cases
// with the whole eax and the memory as literals; random states against a model written a second way (by what each
// function means) that calls the same fakes: the result, the calls and the memory must be the same, and every byte
// that changed must be one the registration declares. Every branch mark reached, and every entry of the type, good and
// kind tables tried. This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure_goods.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"
#include "games/zeus/reimpl/day_slot_helpers.h"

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
constexpr DWORD kLitFigures = 0xdbd788, kLitFigureSize = 0x184;
constexpr DWORD kLitBase = 0x5f6078, kLitPoseidon = 0x5f60c8;
constexpr DWORD kLitScience = 0x4200f0, kLitScienceMode = 0x6aa4e0, kLitScienceWord = 0x902bb0;
constexpr DWORD kLitMain = 0x49b920, kLitLevel = 0x494e40;

// The exe's two tables of house image groups (read from Zeus.exe 2.1.4.0): levels 0 .. 12, then zeros.
constexpr s32 kBase[20] = {0x875, 0x81a, 0x81b, 0x81c, 0x81d, 0x81e, 0x81f, 0x81c, 0x81d, 0x81d, 0x81e, 0x81e, 0x81f};
constexpr s32 kPoseidon[20] = {0x875, 0x81a, 0x6857, 0x6858, 0x6859, 0x685a, 0x685b, 0x6858, 0x6859, 0x6859, 0x685a,
                               0x685a, 0x685b};

constexpr int kBuildingsUsed = 300, kFiguresUsed = 200;

constexpr DWORD kLow = 0x400000, kHigh = 0xdf0000, kSize = kHigh - kLow;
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
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}

std::mt19937 g_rng(20261211u);
int Rnd(int lo, int hi)
{
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}
int Pick(std::initializer_list<int> v)
{
    return *(v.begin() + Rnd(0, static_cast<int>(v.size()) - 1));
}

// --- the callees

struct Call {
    char which;
    int arg;
    bool operator==(const Call &o) const
    {
        return which == o.which && arg == o.arg;
    }
};
std::vector<Call> g_calls;

int ModelLevel(int level);

int __cdecl FakeScience(int flag)
{
    g_calls.push_back({'s', flag});
    const bool yes = Rd<s32>(kLitScienceMode) == 1 && ((flag & 0xff) != 0 || Rd<u16>(kLitScienceWord) == 1);
    return static_cast<int>(0x5a5a5a00u | (yes ? 1u : 0u));
}
// building_main: +0x38 followed while above 0, at most 500 steps (0 after 500).
int __cdecl FakeMain(int building)
{
    g_calls.push_back({'m', building});
    int b = building;
    for (int k = 0; k < 500; ++k) {
        const int prev = Rd<s16>(BA(b, 0x38));
        if (prev <= 0) {
            return b;
        }
        b = prev;
    }
    return 0;
}
int __cdecl FakeLevel(int level)
{
    g_calls.push_back({'l', level});
    return ModelLevel(level);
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
constexpr Part kParts[] = {
    {kLitBuildings - 2 * kLitBuildingSize, kLitBuildings + (kBuildingsUsed + 2) * kLitBuildingSize},
    {kLitFigures, kLitFigures + kFiguresUsed * kLitFigureSize},
    {kLitScienceMode, kLitScienceMode + 4},
    {kLitScienceWord, kLitScienceWord + 2},
};

void ClearData()
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    for (DWORD k = 0; k < 20; ++k) {
        Wr<s32>(kLitBase + 4 * k, kBase[k]);
        Wr<s32>(kLitPoseidon + 4 * k, kPoseidon[k]);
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
bool Declared(DWORD a, const ri::Replaced &reg)
{
    for (int r = 0; r < reg.impl.writeCount; ++r) {
        const ri::Region &w = reg.impl.writes[r];
        if (a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size) {
            return true;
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

enum class Fn { kInput, kDelivery, kLevel, kHouse };
constexpr int kFns = 4;

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kInput: return zr::kBuildingAddInputGoods;
    case Fn::kDelivery: return zr::kDeliveryMarkBuilding;
    case Fn::kLevel: return zr::kHouseImageGroupLevel;
    default: return zr::kHouseImageGroup;
    }
}
struct Args {
    int a[3];
};
int Ours(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kInput: return zr::BuildingAddInputGoods(x.a[0], x.a[1], x.a[2]);
    case Fn::kDelivery: return zr::DeliveryMarkBuilding(x.a[0]);
    case Fn::kLevel: return zr::HouseImageGroupLevel(x.a[0]);
    default: return zr::HouseImageGroup(x.a[0]);
    }
}

// --- the model

int Cap(int type)
{
    switch (type) {
    case 53: case 54: case 135: case 136: return 300;
    case 55: case 212: return 400;
    default: return 800; // 133
    }
}
int Wanted(int good)
{
    switch (good) {
    case 7: return 1;
    case 9: return 2;
    case 10: return 3;
    case 12: return 4;
    case 13: return 5;
    case 14: return 6;
    case 18: return 7;
    case 11: return 8;
    case 19: return 9;
    default: return -1;
    }
}
// What is taken into a stock word: up to the cap (the sums 32-bit, the word stored as 16 bits).
int Take(int b, DWORD field, int amount, int cap)
{
    const int s = Rd<s16>(BA(b, field));
    const int over = s + amount < cap ? 0 : s + amount - cap;
    Wr<u16>(BA(b, field), static_cast<u16>(s + amount - over));
    return amount - over;
}
int ModelInput(int b, int amount, int good)
{
    if (b <= 0) {
        return 0;
    }
    const int type = Rd<s16>(BA(b, 0x10));
    if (type != 53 && type != 54 && type != 55 && type != 133 && type != 135 && type != 136 && type != 212) {
        return 0;
    }
    if (type == 136 && good == 18) {
        if (Rd<u16>(BA(b, 0xde)) != 7 || Rd<s16>(BA(b, 0xdc)) >= 300) {
            return 0;
        }
        return Take(b, 0xdc, amount, 300);
    }
    if (Rd<s16>(BA(b, 0x12)) != Wanted(good) || Rd<s16>(BA(b, 0x3c)) >= Cap(type)) {
        return 0;
    }
    return Take(b, 0x3c, amount, Cap(type));
}
int ModelDelivery(int g)
{
    const int kind = Rd<u8>(FA(g, 0xa));
    const int b = Rd<s16>(FA(g, 0x5e));
    if (kind == 15) {
        Wr<u8>(BA(FakeMain(b), 0xa9), 0x20);
    }
    else if (kind == 16 || kind == 18 || kind == 73 || kind == 74 || kind == 75) {
        Wr<u8>(BA(b, 0xa9), 0x20);
    }
    const u8 count = static_cast<u8>(Rd<u8>(BA(b, 0xab)) + 1);
    Wr<u8>(BA(b, 0xab), count < 5 ? count : 0);
    return b * 35;
}
int ModelLevel(int level)
{
    const bool poseidon = (FakeScience(0) & 0xff) != 0;
    return Rd<s32>((poseidon ? kLitPoseidon : kLitBase) + 4 * static_cast<u32>(level));
}
int ModelHouse(int b)
{
    return FakeLevel(Rd<s16>(BA(b, 0x12)));
}
int Model(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kInput: return ModelInput(x.a[0], x.a[1], x.a[2]);
    case Fn::kDelivery: return ModelDelivery(x.a[0]);
    case Fn::kLevel: return ModelLevel(x.a[0]);
    default: return ModelHouse(x.a[0]);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

bool Against(Fn f, const Args &x)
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
    const DWORD diff = Differs(after, wantMem, nullptr);
    const DWORD outside = Differs(before, after, &reg);
    const bool ok = got == want && calls == wantCalls && diff == 0 && outside == 0;
    ++g_compared;
    if (!ok) {
        if (++g_wrong <= 10) {
            std::printf("FAIL %s(%d, %d, %d): result %d (model %d), calls %zu (model %zu), first difference 0x%lx, "
                        "first byte outside the declared 0x%lx\n",
                        reg.name, x.a[0], x.a[1], x.a[2], got, want, calls.size(), wantCalls.size(),
                        static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

void HandCases()
{
    ClearData();
    // Building 5 of type 55 (cap 400) wanting good 13 (5), +0x3c 390: 30 given, 10 taken, +0x3c 400.
    Wr<u16>(BA(5, 0x10), 55);
    Wr<s16>(BA(5, 0x12), 5);
    Wr<s16>(BA(5, 0x3c), 390);
    int r = zr::BuildingAddInputGoods(5, 30, 13);
    Check(r == 10 && Rd<s16>(BA(5, 0x3c)) == 400, "building_add_input_goods: type 55, 390 + 30 capped at 400: 10 taken");
    r = zr::BuildingAddInputGoods(5, 30, 13);
    Check(r == 0 && Rd<s16>(BA(5, 0x3c)) == 400, "building_add_input_goods: already at the cap: 0, nothing written");
    // Type 136, good 18, +0xde 7: +0xdc 100 + 50.
    Wr<u16>(BA(6, 0x10), 136);
    Wr<u16>(BA(6, 0xde), 7);
    Wr<s16>(BA(6, 0xdc), 100);
    r = zr::BuildingAddInputGoods(6, 50, 18);
    Check(r == 50 && Rd<s16>(BA(6, 0xdc)) == 150 && Rd<s16>(BA(6, 0x3c)) == 0,
          "building_add_input_goods: type 136, good 18, +0xde 7: into +0xdc");
    // An unmapped good (8) wants -1: a building whose +0x12 is -1 takes it.
    Wr<u16>(BA(7, 0x10), 133);
    Wr<s16>(BA(7, 0x12), -1);
    r = zr::BuildingAddInputGoods(7, 20, 8);
    Check(r == 20 && Rd<s16>(BA(7, 0x3c)) == 20, "building_add_input_goods: good 8 wants -1; +0x12 -1 takes it");
    Check(zr::BuildingAddInputGoods(0, 20, 8) == 0, "building_add_input_goods: building 0: 0");
    // Delivery: kind 16 to building 9: +0xa9 0x20, +0xab 4 -> 5 -> 0; eax 9 * 35.
    Wr<u8>(FA(3, 0xa), 16);
    Wr<s16>(FA(3, 0x5e), 9);
    Wr<u8>(BA(9, 0xab), 4);
    r = zr::DeliveryMarkBuilding(3);
    Check(r == 9 * 35 && Rd<u8>(BA(9, 0xa9)) == 0x20 && Rd<u8>(BA(9, 0xab)) == 0,
          "delivery_mark_building, kind 16: +0xa9 0x20; +0xab 4 + 1 cleared; eax building * 35");
    // Kind 15: the flag on the main building (10 -> 9), the count on 10.
    Wr<u8>(FA(3, 0xa), 15);
    Wr<s16>(FA(3, 0x5e), 10);
    Wr<s16>(BA(10, 0x38), 9);
    Wr<u8>(BA(9, 0xa9), 0);
    g_calls.clear();
    zr::DeliveryMarkBuilding(3);
    Check(Rd<u8>(BA(9, 0xa9)) == 0x20 && Rd<u8>(BA(10, 0xa9)) == 0 && Rd<u8>(BA(10, 0xab)) == 1 &&
              g_calls.size() == 1 && g_calls[0].which == 'm' && g_calls[0].arg == 10,
          "delivery_mark_building, kind 15: building_main(10); the flag on 9, the count on 10");
    // The image groups: level 3 of the base game and of Poseidon.
    Wr<s32>(kLitScienceMode, 0);
    Check(zr::HouseImageGroupLevel(3) == 0x81c, "house_image_group_level 3, the base game: 0x81c");
    Wr<s32>(kLitScienceMode, 1);
    Wr<u16>(kLitScienceWord, 1);
    Check(zr::HouseImageGroupLevel(3) == 0x6858, "house_image_group_level 3, science_names 1: 0x6858");
    Wr<s16>(BA(11, 0x12), 2);
    g_calls.clear();
    Check(zr::HouseImageGroup(11) == 0x6857 && g_calls.size() == 2 && g_calls[0].which == 'l' && g_calls[0].arg == 2,
          "house_image_group: house_image_group_level of the building's +0x12 (2)");
}

// --- the random states

void RandomState()
{
    ClearData();
    for (int b = -2; b < kBuildingsUsed + 2; ++b) {
        Wr<u16>(BA(b, 0x10), static_cast<u16>(Pick({53, 54, 55, 133, 135, 136, 136, 212, Rnd(40, 220), Rnd(0, 0xffff)})));
        Wr<s16>(BA(b, 0x12), static_cast<s16>(Pick({Rnd(1, 9), Rnd(1, 9), -1, Rnd(-2, 12), Rnd(-30000, 30000)})));
        Wr<s16>(BA(b, 0x3c), static_cast<s16>(Pick({Rnd(0, 820), Rnd(280, 320), Rnd(380, 420), Rnd(780, 820), Rnd(-40, 0),
                                                    Rnd(0x7f00, 0x7fff)})));
        Wr<s16>(BA(b, 0xdc), static_cast<s16>(Pick({Rnd(0, 320), Rnd(280, 320), Rnd(-40, 0)})));
        Wr<u16>(BA(b, 0xde), static_cast<u16>(Pick({7, 7, Rnd(0, 10)})));
        Wr<u8>(BA(b, 0xa9), static_cast<u8>(Rnd(0, 255)));
        Wr<u8>(BA(b, 0xab), static_cast<u8>(Pick({Rnd(0, 5), 4, 0xff})));
        Wr<s16>(BA(b, 0x38), static_cast<s16>(b > 3 && Rnd(0, 3) == 0 ? b - Rnd(1, 3) : 0));
    }
    for (int g = 0; g < kFiguresUsed; ++g) {
        Wr<u8>(FA(g, 0xa), static_cast<u8>(Pick({15, 16, 17, 18, 19, 73, 74, 75, 76, 14, Rnd(0, 255)})));
        Wr<s16>(FA(g, 0x5e), static_cast<s16>(Rnd(0, kBuildingsUsed - 1)));
    }
    Wr<s32>(kLitScienceMode, Pick({1, 1, 0, 2}));
    Wr<u16>(kLitScienceWord, static_cast<u16>(Pick({1, 1, 0})));
}

void RandomCases()
{
    for (int epoch = 0; epoch < 16; ++epoch) {
        RandomState();
        for (int i = 0; i < 400; ++i) {
            const int b = Pick({Rnd(1, kBuildingsUsed - 1), Rnd(1, kBuildingsUsed - 1), 0, -1});
            const int good = Pick({Rnd(7, 19), 18, Rnd(0, 25)});
            int amount = Pick({Rnd(1, 100), Rnd(1, 400), Rnd(-50, 50)});
            if (Rnd(0, 3) == 0 && b > 0) { // a good the building wants
                const int want = Rd<s16>(BA(b, 0x12));
                static const int kGood[10] = {-1, 7, 9, 10, 12, 13, 14, 18, 11, 19};
                if (want >= 1 && want <= 9) {
                    Against(Fn::kInput, {{b, amount, kGood[want]}});
                }
            }
            Against(Fn::kInput, {{b, amount, good}});
            Against(Fn::kDelivery, {{Rnd(0, kFiguresUsed - 1)}});
            Against(Fn::kLevel, {{Pick({Rnd(0, 6), Rnd(0, 19)})}});
            if (i % 25 == 0) {
                Wr<s32>(kLitScienceMode, Pick({1, 1, 0, 2}));
            }
            Wr<s16>(BA(b > 0 ? b : 1, 0x12), static_cast<s16>(Rnd(-1, 19)));
            Against(Fn::kHouse, {{b > 0 ? b : 1}});
        }
    }
    // Every entry of the tables: every type 0x30 .. 0xe0 with every good -1 .. 22; every kind 10 .. 80.
    RandomState();
    for (int type = 0x30; type <= 0xe0; ++type) {
        for (int good = -1; good <= 22; ++good) {
            Wr<u16>(BA(5, 0x10), static_cast<u16>(type));
            Wr<s16>(BA(5, 0x12), static_cast<s16>(Wanted(good)));
            Wr<s16>(BA(5, 0x3c), 10);
            Against(Fn::kInput, {{5, 20, good}});
        }
    }
    for (int kind = 10; kind <= 80; ++kind) {
        Wr<u8>(FA(4, 0xa), static_cast<u8>(kind));
        Against(Fn::kDelivery, {{4}});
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
    WriteJump(kLitScience, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kLitMain, reinterpret_cast<const void *>(&FakeMain));
    WriteJump(kLitLevel, reinterpret_cast<const void *>(&FakeLevel));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    struct R {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        int args;
        int marks;
    };
    const R regs[] = {
        {&zr::kBuildingAddInputGoods, "building_add_input_goods", 0x48c410, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x55, 0x56, 0x33}, 3, 46},
        {&zr::kDeliveryMarkBuilding, "delivery_mark_building", 0x491ef0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0x49}, 1, 7},
        {&zr::kHouseImageGroupLevel, "house_image_group_level", 0x494e40, {0x6a, 0x00, 0xe8, 0xa9, 0xb2, 0xf8, 0xff, 0x83}, 1, 2},
        {&zr::kHouseImageGroup, "house_image_group", 0x494e70, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, 0},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, stateful, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == ri::Conv::kCdecl &&
                  x.r->convention.args == x.args && x.r->impl.kind == ri::Kind::kStateful &&
                  x.r->compare.mask == 0xffffffffu && x.r->branches.count == x.marks,
              line);
    }
    const auto B = [](DWORD field, DWORD size) { return ri::Region(kLitBuildings + field, size, kLitBuildingSize, kLitBuildingCount); };
    struct W {
        const ri::Replaced *r;
        std::vector<ri::Region> want;
    };
    const W writes[] = {
        {&zr::kBuildingAddInputGoods, {B(0x3c, 2), B(0xdc, 2)}},
        {&zr::kDeliveryMarkBuilding, {B(0xa9, 1), B(0xab, 1)}},
        {&zr::kHouseImageGroupLevel, {{0x91ea0c, 4}}},
        {&zr::kHouseImageGroup, {{0x91ea0c, 4}}},
    };
    bool regions = true;
    for (const W &w : writes) {
        regions = regions && w.r->impl.writeCount == static_cast<int>(w.want.size());
        for (std::size_t k = 0; regions && k < w.want.size(); ++k) {
            const ri::Region &a = w.r->impl.writes[k];
            regions = a.address == w.want[k].address && a.size == w.want[k].size && a.stride == w.want[k].stride &&
                      a.count == w.want[k].count;
        }
    }
    Check(regions, "registrations: the declared writes (+0x3c, +0xdc; +0xa9, +0xab of every building; the two image "
                   "groups a dword nothing of theirs writes, 0x91ea0c)");
    const bool calls = zr::kBuildingAddInputGoods.calls.count == 0 && zr::kDeliveryMarkBuilding.calls.count == 1 &&
                       zr::kDeliveryMarkBuilding.calls.list[0].kind == ri::CalleeKind::kOurs &&
                       zr::kDeliveryMarkBuilding.calls.list[0].replaced == &zr::kBuildingMain &&
                       zr::kHouseImageGroupLevel.calls.count == 1 &&
                       zr::kHouseImageGroupLevel.calls.list[0].kind == ri::CalleeKind::kTwice &&
                       zr::kHouseImageGroupLevel.calls.list[0].site == &zr::kScienceNamesSite &&
                       zr::kHouseImageGroup.calls.count == 1 &&
                       zr::kHouseImageGroup.calls.list[0].kind == ri::CalleeKind::kOurs &&
                       zr::kHouseImageGroup.calls.list[0].replaced == &zr::kHouseImageGroupLevel &&
                       zr::kBuildingMain.address == kLitMain && zr::kScienceNamesSite.address == kLitScience;
    Check(calls, "registrations: the callees (building_main ours; science_names 0x4200f0 run twice; "
                 "house_image_group_level ours); adding goods calls nothing");
    Check(zr::kHouseGroups == kLitBase && zr::kHouseGroupsPoseidon == kLitPoseidon && zr::kBuildingByteA9 == 0xa9 &&
              zr::kBuildingByteAb == 0xab && zr::kBuildingWordDe == 0xde && zr::kBuildings == kLitBuildings &&
              zr::kStorageGoodToGet == 0x91ea0c && zr::kFigureRecords == kLitFigures,
          "constants: the implementation's addresses and fields are the disassembly's");

    HandCases();
    for (auto &t : g_marks) {
        t.clear();
    }
    RandomCases();
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model, %ld wrong", g_compared, g_wrong);
    Check(g_wrong == 0 && g_compared > 0, line);
    for (int fi = 0; fi < kFns; ++fi) {
        const ri::Replaced &r = Reg(static_cast<Fn>(fi));
        bool none = false;
        char text[600];
        std::snprintf(text, sizeof text, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, Unreached(g_marks[fi], r.branches.count, &none).c_str());
        Check(none, text);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
