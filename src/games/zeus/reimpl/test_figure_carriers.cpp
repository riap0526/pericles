// Offline test of games/zeus/reimpl/figure_carriers: sixteen helpers of single kinds of figure (the grower's four, the
// herder's two, the cart's arrival, the storehouseman's facing, the donkey's caravan and pace, the vendor's assistant's
// image and vendor, the figure that may be attacked on a tile and the missile's target, the horse's two) against what
// the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift)
// with fake callees (no game, no DLL). The test places its data at addresses it writes as literals (not the
// implementation's constants), the exe's own tables included (their values as read from the exe).
//
// The callees are recorded (which, and their arguments, in order; this of the __thiscall one): figure_stat 0x4e1b20
// (still the original's) answers from its arguments and writes the company's byte as the original does; grower_unload
// 0x4ab080 and figure_attackable_at 0x4dcd30 (replaced; here fakes at their addresses, so that the test sees the call)
// record the call and then do what the model of each does. Hand-written cases with the whole eax and the memory as
// literals; random states against a model written a second way (by what each function means, not instruction by
// instruction) that calls the same fakes: the result, the calls and the memory must be the same, and every byte that
// changed must be one the registration declares. Every branch mark reached, and every entry of the jump tables tried.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure_carriers.h"

#include "core/diag/autorun.h"
#include "core/hook/site.h"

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
using s8 = std::int8_t;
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
constexpr DWORD kLitFormations = 0xdb7b40, kLitFormationSize = 0x9c, kLitFormationCount = 100;
constexpr DWORD kLitFigureGrid = 0xd0d878, kLitBuildingGrid = 0xd26e98, kLitTerrain = 0xcce128, kLitTiles = 228 * 228;
constexpr DWORD kLitView = 0xda2f88, kLitCurrent = 0xef57ec;
constexpr DWORD kLitTotal24 = 0xfe97e8, kLitTotalD9 = 0xfe97d4, kLitTotalOther = 0xfe97e4;
constexpr DWORD kLitExitPieces = 0x6429a8, kLitExitSteps = 0x642388, kLitTurnA = 0x642a74, kLitTurnB = 0x642ab4;
constexpr DWORD kLitStat = 0x4e1b20, kLitUnload = 0x4ab080, kLitAttackable = 0x4dcd30;

// The exe's tables (read from Zeus.exe 2.1.4.0): each hippodrome piece's two exits, the 64 tile steps they index, and
// the horse's two turn tables.
constexpr u32 kExitPieces[16] = {0, 3, 1, 7, 1, 7, 2, 6, 4, 7, 1, 7, 0, 6, 2, 6};
constexpr u32 kExitSteps[64] = {
    0xe4, 0xe5, 0xe6, 0xe7, 0x1c8, 0x1c9, 0x1ca, 0x1cb, 0x0, 0xe4, 0xe5, 0x1c8, 0x1c9, 0x1ca, 0x2ad, 0x2ae,
    0x1, 0x2, 0xe5, 0xe6, 0x1c9, 0x1ca, 0x2ad, 0x2ae, 0x0, 0x1, 0x2, 0xe4, 0xe5, 0xe6, 0x1c8, 0x1c9,
    0xe4, 0xe5, 0xe6, 0xe7, 0x1c8, 0x1c9, 0x1ca, 0x1cb, 0x0, 0x1, 0x2, 0xe5, 0xe6, 0xe7, 0x1ca, 0x1cb,
    0x1, 0x2, 0xe5, 0xe6, 0x1c9, 0x1ca, 0x2ad, 0x2ae, 0x0, 0xe6, 0xe7, 0x1c9, 0x1ca, 0x1cb, 0x2ad, 0x2ae};
constexpr u32 kTurnA[16] = {0x0, 0xf, 0xd, 0xc, 0x4, 0x3, 0x1, 0x0, 0x8, 0x7, 0x5, 0x4, 0xc, 0xb, 0x9, 0x8};
constexpr u32 kTurnB[16] = {0x0, 0x1, 0x3, 0x4, 0x4, 0x5, 0x7, 0x8, 0x8, 0x9, 0xa, 0xc, 0xc, 0xd, 0xf, 0x0};

// The copy of the game's range: from the image's base to past the harvest totals.
constexpr DWORD kLow = 0x400000, kHigh = 0xfec000, kSize = kHigh - kLow;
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
// Where the copy of a game address is (what the original leaves in eax when it computed that address).
u32 Where(DWORD address)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(Mem(address)));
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
// A building's, a figure's and a company's field (the number in 32 bits, as the game computes it).
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD CA(int company, DWORD field)
{
    return kLitFormations + static_cast<u32>(company) * kLitFormationSize + field;
}

// --- the callees

struct Call {
    char who;
    u32 self;
    int a, b;
    bool operator==(const Call &o) const
    {
        return who == o.who && self == o.self && a == o.a && b == o.b;
    }
};
std::vector<Call> g_calls;

u32 g_salt = 0;
u32 Mix(u32 a, u32 b, u32 c)
{
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu ^ (c + g_salt) * 0xc2b2ae35u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 13;
    return h;
}

// figure_stat: the company's byte as the original's start writes it (the figure's +0x60, sign-extended; a company
// with +0x69 0 and +0x6a 11 or more gets 10), then 10, 9, 8 or 7 by the arguments (or g_statAnswer when set).
int g_statAnswer = -1;
int __cdecl FakeStat(int figure, int item)
{
    g_calls.push_back({'s', 0, figure, item});
    const int company = Rd<s16>(FA(figure, 0x60));
    if (company != 0 && Rd<u8>(CA(company, 0x69)) == 0 && Rd<u8>(CA(company, 0x6a)) >= 11) {
        Wr<u8>(CA(company, 0x6a), 10);
    }
    if (g_statAnswer >= 0) {
        return g_statAnswer;
    }
    return 7 + static_cast<int>(Mix(static_cast<u32>(figure), static_cast<u32>(item), 5u) % 4u);
}

int ModelUnload(int building, int figure);
int ModelAttackable(int grid);

// grower_unload's address: the call (this included), then the model's unload.
int __thiscall FakeUnload(void *self, int building, int figure)
{
    g_calls.push_back({'u', static_cast<u32>(reinterpret_cast<std::uintptr_t>(self)), building, figure});
    return ModelUnload(building, figure);
}
// figure_attackable_at's address: the call, then the model's search.
int __cdecl FakeAttackable(int grid)
{
    g_calls.push_back({'a', 0, grid, 0});
    return ModelAttackable(grid);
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
    {kLitBuildings - 3 * kLitBuildingSize, kLitBuildings + (kLitBuildingCount + 4) * kLitBuildingSize},
    {kLitFigures - 3 * kLitFigureSize, kLitFigures + (kLitFigureCount + 4) * kLitFigureSize},
    {kLitFormations, kLitFormations + kLitFormationCount * kLitFormationSize},
    {kLitFigureGrid, kLitBuildingGrid + 2 * kLitTiles},
    {kLitTerrain, kLitTerrain + 4 * kLitTiles},
    {0x642380, 0x643000},
    {0xda2f80, 0xda2f90},
    {0xef57e0, 0xef5800},
    {0xfe97d0, 0xfe97f0},
};

void ClearData()
{
    for (const Part &p : kParts) {
        std::memset(Mem(p.low), 0, p.high - p.low);
    }
    for (DWORD k = 0; k < 16; ++k) {
        Wr<u32>(kLitExitPieces + 4 * k, kExitPieces[k]);
        Wr<u32>(kLitTurnA + 4 * k, kTurnA[k]);
        Wr<u32>(kLitTurnB + 4 * k, kTurnB[k]);
    }
    for (DWORD k = 0; k < 64; ++k) {
        Wr<u32>(kLitExitSteps + 4 * k, kExitSteps[k]);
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
// The first byte that differs between a and b (only those outside the declared memory with reg), or 0. Blocks of 64
// bytes that are the same are skipped whole.
DWORD Differs(const std::vector<u8> &a, const std::vector<u8> &b, const ri::Replaced *reg)
{
    std::size_t at = 0;
    for (const Part &p : kParts) {
        for (DWORD x = p.low; x < p.high; x += 64) {
            const DWORD n = p.high - x < 64 ? p.high - x : 64;
            if (std::memcmp(a.data() + at, b.data() + at, n) != 0) {
                for (DWORD k = 0; k < n; ++k) {
                    if (a[at + k] != b[at + k] && (!reg || !Declared(x + k, *reg))) {
                        return x + k;
                    }
                }
            }
            at += n;
        }
    }
    return 0;
}

// --- the functions

enum class Fn {
    kHarvest, kUnload, kFinish, kReturn, kReached, kDeposit, kCart, kFacing, kCaravan, kLevel, kImage, kVendor,
    kAttackable, kMissile, kExit, kHorse
};
constexpr int kFns = 16;

struct Args {
    int a[2];
    u32 self;
};

const ri::Replaced &Reg(Fn f)
{
    switch (f) {
    case Fn::kHarvest: return zr::kGrowerAddHarvest;
    case Fn::kUnload: return zr::kGrowerUnload;
    case Fn::kFinish: return zr::kGrowerFinishWork;
    case Fn::kReturn: return zr::kGrowerReturnHome;
    case Fn::kReached: return zr::kHerderReachedAnimal;
    case Fn::kDeposit: return zr::kHerderDepositGoods;
    case Fn::kCart: return zr::kCartCheckArrival;
    case Fn::kFacing: return zr::kStoremanFacing;
    case Fn::kCaravan: return zr::kDonkeyCaravanOf;
    case Fn::kLevel: return zr::kDonkeyLoadLevel;
    case Fn::kImage: return zr::kAssistantImage;
    case Fn::kVendor: return zr::kAssistantVendorOf;
    case Fn::kAttackable: return zr::kFigureAttackableAt;
    case Fn::kMissile: return zr::kMissileTargetHere;
    case Fn::kExit: return zr::kHorseTileIsExit;
    default: return zr::kHorseImageDirection;
    }
}
void *Self(const Args &x)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(x.self));
}
int Ours(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kHarvest: return zr::GrowerAddHarvest(Self(x), x.a[0], x.a[1]);
    case Fn::kUnload: return zr::GrowerUnload(Self(x), x.a[0], x.a[1]);
    case Fn::kFinish: return zr::GrowerFinishWork(Self(x), x.a[0]);
    case Fn::kReturn: return zr::GrowerReturnHome(Self(x), x.a[0]);
    case Fn::kReached: return zr::HerderReachedAnimal(Self(x), x.a[0]);
    case Fn::kDeposit: return zr::HerderDepositGoods(Self(x), x.a[0], x.a[1]);
    case Fn::kCart: return zr::CartCheckArrival(x.a[0]);
    case Fn::kFacing: return zr::StoremanFacing(x.a[0]);
    case Fn::kCaravan: return zr::DonkeyCaravanOf(x.a[0]);
    case Fn::kLevel: return zr::DonkeyLoadLevel(x.a[0], x.a[1]);
    case Fn::kImage: return zr::AssistantImage(x.a[0]);
    case Fn::kVendor: return zr::AssistantVendorOf(x.a[0]);
    case Fn::kAttackable: return zr::FigureAttackableAt(x.a[0]);
    case Fn::kMissile: return zr::MissileTargetHere(x.a[0]);
    case Fn::kExit: return zr::HorseTileIsExit(x.a[0], x.a[1]);
    default: return zr::HorseImageDirection(x.a[0]);
    }
}

// --- the model: a second reading of the disassembly, by what each function means

// The word raised by the load, then held to 500 when it is 500 or more as a signed word.
void Harvest(DWORD at, u8 load)
{
    const u16 w = static_cast<u16>(Rd<u16>(at) + load);
    Wr<u16>(at, static_cast<s16>(w) >= 500 ? static_cast<u16>(500) : w);
}
int ModelHarvest(int figure, int building)
{
    const u16 type = Rd<u16>(BA(Rd<s16>(FA(figure, 0x5e)), 0x10));
    const u8 load = Rd<u8>(FA(figure, 0x6f));
    const bool crop = type == 0x24 || type == 0xd9;
    Harvest(BA(building, crop ? 0x3c : 0xdc), load);
    const DWORD total = type == 0x24 ? kLitTotal24 : type == 0xd9 ? kLitTotalD9 : kLitTotalOther;
    Wr<u32>(total, Rd<u32>(total) + load);
    return load;
}
int ModelUnload(int building, int figure)
{
    const u16 flags = Rd<u16>(BA(building, 0xb6));
    if (!(flags & 0x8000)) {
        return static_cast<int>((static_cast<u32>(building) * 7u & 0xffff0000u) | flags);
    }
    Wr<u16>(BA(building, 0xb6), static_cast<u16>(flags & 0x7fff));
    const s32 q = static_cast<s32>(Rd<s16>(BA(building, 0x54))) * 100 / 1920;
    Wr<u16>(BA(building, 0x54), 0);
    Wr<u16>(BA(building, 0x2a), 0);
    Wr<u8>(FA(figure, 0x6f), static_cast<u8>(q));
    return 0;
}
// The current figure's countdown lowered; true while it stays above 0.
bool Countdown(DWORD *at)
{
    *at = FA(Rd<s32>(kLitCurrent), 0x36);
    Wr<u16>(*at, static_cast<u16>(Rd<u16>(*at) - 1));
    return Rd<s16>(*at) > 0;
}
int ModelFinish(int figure)
{
    DWORD at = 0;
    if (Countdown(&at)) {
        return static_cast<int>((Where(at) & 0xffff0000u) | Rd<u16>(at));
    }
    Wr<u8>(FA(figure, 0x38), 6);
    const int b = Rd<s16>(FA(figure, 0x5e));
    Wr<u16>(BA(b, 0xb6), static_cast<u16>((Rd<u16>(BA(b, 0xb6)) & 0x8000) | 0xa0));
    Wr<u16>(BA(b, 0x2a), 0);
    return static_cast<int>(static_cast<u32>(figure) * kLitFigureSize);
}
int ModelReturn(u32 self, int figure)
{
    DWORD at = 0;
    if (Countdown(&at)) {
        return static_cast<int>(Where(at));
    }
    FakeUnload(reinterpret_cast<void *>(static_cast<std::uintptr_t>(self)), Rd<s16>(FA(figure, 0x5e)), figure);
    const int b = Rd<s16>(FA(figure, 0x5a));
    Wr<u16>(FA(figure, 0x24), Rd<u16>(BA(b, 0x26)));
    Wr<u16>(FA(figure, 0x26), Rd<u16>(BA(b, 0x28)));
    Wr<u8>(FA(figure, 0x38), 0xd);
    return static_cast<int>(static_cast<u32>(b) * kLitBuildingSize);
}
int ModelReached(int figure)
{
    Wr<u8>(FA(figure, 0x38), 0xd);
    Wr<u16>(FA(figure, 0x36), 20);
    Wr<u8>(FA(figure, 0x6f), 100);
    Wr<u8>(FA(Rd<s16>(FA(figure, 0x82)), 0x92), 0);
    Wr<u32>(FA(Rd<s16>(FA(figure, 0x82)), 0x168), 0);
    const int g = Rd<s16>(FA(figure, 0x82));
    Wr<u8>(FA(g, 0x10), Rd<u8>(FA(g, 0x38)));
    const int last = Rd<s16>(FA(figure, 0x82));
    Wr<u8>(FA(last, 0x38), 9);
    return last;
}
// The herder's cap for a building type.
s32 HerderCap(int type)
{
    switch (type) {
    case 41: case 42: case 50: case 211: return 500;
    case 48: case 53: case 54: case 81: case 135: case 136: return 300;
    case 49: case 133: case 213: return 800;
    case 55: case 212: return 400;
    case 122: return 100000;
    case 216: return 600;
    default: return 200;
    }
}
int ModelDeposit(int figure, int building)
{
    const DWORD at = BA(building, 0x3c);
    Wr<u16>(at, static_cast<u16>(Rd<u16>(at) + Rd<u8>(FA(figure, 0x6f))));
    const s32 cap = HerderCap(Rd<s16>(BA(building, 0x10)));
    if (Rd<s16>(at) > cap) {
        Wr<u16>(at, static_cast<u16>(cap));
    }
    return static_cast<int>(static_cast<u32>(building) * kLitBuildingSize);
}
int ModelCart(int figure)
{
    if (Rd<u8>(FA(figure, 0x38)) != 0x13) {
        return figure;
    }
    const int b = Rd<s16>(FA(figure, 0x5e));
    const int main = b - Rd<s16>(BA(b, 0x12));
    if (Rd<u8>(BA(main, 0xdb)) != 0) {
        Wr<u8>(FA(figure, 0x38), 0x17);
    }
    return static_cast<int>(static_cast<u32>(main) * 35u);
}
int ModelFacing(int figure)
{
    const u8 key = Rd<u8>(FA(figure, 0xb)) != 0 ? Rd<u8>(FA(figure, 0xb)) : Rd<u8>(FA(figure, 0x7a));
    if (key != 9 && key != 11 && key != 16 && key != 19) {
        return static_cast<int>((static_cast<u32>(key) - 9u) & 0xffffff00u);
    }
    const int start = Rd<s8>(FA(figure, 0x11));
    int c = start >= 8 ? 0 : start;
    const s32 steps[4] = {-228, 1, 228, -1};
    u32 tile = 0;
    for (int k = 0; k < 4; ++k) {
        tile = Rd<u32>(FA(figure, 0x20)) + static_cast<u32>(steps[c < 0 ? 0 : c / 2]);
        if (Rd<u8>(kLitTerrain + tile * 4) & 0x40) {
            Wr<u8>(FA(figure, 0x11), static_cast<u8>(c));
            return static_cast<int>(tile);
        }
        c = (c + 2) % 8;
    }
    Wr<u8>(FA(figure, 0x11), static_cast<u8>(start));
    return static_cast<int>(tile);
}
int ModelCaravan(int figure)
{
    const int leader = Rd<s16>(FA(figure, 0x68));
    switch (Rd<u8>(FA(leader, 0xa))) {
    case 0x13: return leader;
    case 0x15: return Rd<s16>(FA(leader, 0x68));
    default: return 0;
    }
}
int ModelLevel(int figure, int value)
{
    const int v = Rd<u8>(FA(figure, 0x160));
    switch (value) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: return 1;
    case 7: return v >= 3 ? 2 : 1;
    case 8: return v >= 2 ? 2 : 1;
    case 9: return v >= 1 ? 2 : 1;
    case 10: return v >= 2 ? 1 : 2;
    case 11: case 13: return v >= 3 ? 1 : 2;
    case 12: return 2;
    case 14: return v >= 2 ? 3 : 2;
    case 15: return v >= 1 ? 2 : 3;
    case 16: return v >= 2 ? 2 : 3;
    case 17: return v >= 3 ? 2 : 3;
    default: return 3;
    }
}
int ModelImage(int figure)
{
    if (Rd<u8>(FA(figure, 0x77)) == 0) {
        return 0x6a79;
    }
    const int a = Rd<u8>(FA(figure, 0x79)), b = Rd<u8>(FA(figure, 0x78));
    return a < b ? 0x6a7b : a > b ? 0x6a7a : 0x6a79;
}
int ModelVendor(int figure)
{
    int x = Rd<s16>(FA(figure, 0x68));
    for (int k = 0; k < 8; ++k) {
        if (Rd<u8>(FA(x, 0xa)) == 0x25) {
            return x;
        }
        x = Rd<s16>(FA(x, 0x68));
    }
    return 0;
}
int ModelAttackable(int grid)
{
    for (int g = Rd<s16>(kLitFigureGrid + 2 * static_cast<u32>(grid)); g > 0; g = Rd<s16>(FA(g, 8))) {
        if (Rd<u8>(FA(g, 0x38)) == 4 || Rd<u8>(FA(g, 0x65)) != 0) {
            continue;
        }
        switch (Rd<u8>(FA(g, 0xa))) {
        case 0x28: case 0x29: case 0x2a: case 0x3b: case 0x40: return g;
        case 0x3f:
            if (Rd<u8>(FA(g, 0x6e)) != 8) {
                return g;
            }
            break;
        case 0x43:
            if (FakeStat(g, 0) == 10) {
                return g;
            }
            break;
        case 0x44:
            if (FakeStat(g, 0) == 8) {
                return g;
            }
            break;
        default: break;
        }
    }
    return 0;
}
int ModelMissile(int figure)
{
    return FakeAttackable(Rd<s32>(FA(figure, 0x20)));
}
int ModelExit(int building, int grid)
{
    const int piece = Rd<s16>(BA(building, 0x12));
    const u32 base = Rd<u32>(BA(building, 0xc));
    for (int k = 0; k < 2; ++k) {
        const u32 entry = Rd<u32>(kLitExitPieces + 4 * static_cast<u32>(piece * 2 + k));
        if (Rd<u32>(kLitExitSteps + 4 * (entry + static_cast<u32>(piece) * 8)) + base == static_cast<u32>(grid)) {
            return static_cast<int>((base & 0xffffff00u) | 1u);
        }
    }
    return static_cast<int>(base & 0xffffff00u);
}
int ModelHorse(int figure)
{
    const int b = Rd<s16>(kLitBuildingGrid + 2 * Rd<u32>(FA(figure, 0x20)));
    const int view = Rd<s32>(kLitView);
    int d = (Rd<s8>(FA(figure, 0x11)) < 8 ? Rd<s8>(FA(figure, 0x11)) : Rd<s8>(FA(figure, 0x12))) - view;
    d = d < 0 ? d + 8 : d;
    const int fallback = 2 * d;
    const int piece = Rd<u16>(BA(b, 0x12));
    const int column = Rd<u8>(FA(figure, 0x62));
    if (piece % 2 == 0 || column == 0) {
        return fallback;
    }
    const s32 turn = Rd<s32>(FA(figure, 0x164));
    int t = turn - view;
    t = t < 0 ? t + 8 : t;
    const int r = t / 2;
    DWORD table = 0;
    if ((piece == 1 && turn == 0) || (piece == 7 && turn == 6) || (piece == 5 && turn == 4) || (piece == 3 && turn == 2)) {
        table = kLitTurnA;
    }
    else if ((piece == 1 && turn == 2) || (piece == 7 && turn == 0) || (piece == 5 && turn == 6) ||
             (piece == 3 && turn == 4)) {
        table = kLitTurnB;
    }
    if (table == 0) {
        return fallback;
    }
    const s32 v = Rd<s32>(table + 4 * static_cast<u32>(column + 4 * r));
    return v >= 0 ? v : fallback;
}
int Model(Fn f, const Args &x)
{
    switch (f) {
    case Fn::kHarvest: return ModelHarvest(x.a[0], x.a[1]);
    case Fn::kUnload: return ModelUnload(x.a[0], x.a[1]);
    case Fn::kFinish: return ModelFinish(x.a[0]);
    case Fn::kReturn: return ModelReturn(x.self, x.a[0]);
    case Fn::kReached: return ModelReached(x.a[0]);
    case Fn::kDeposit: return ModelDeposit(x.a[0], x.a[1]);
    case Fn::kCart: return ModelCart(x.a[0]);
    case Fn::kFacing: return ModelFacing(x.a[0]);
    case Fn::kCaravan: return ModelCaravan(x.a[0]);
    case Fn::kLevel: return ModelLevel(x.a[0], x.a[1]);
    case Fn::kImage: return ModelImage(x.a[0]);
    case Fn::kVendor: return ModelVendor(x.a[0]);
    case Fn::kAttackable: return ModelAttackable(x.a[0]);
    case Fn::kMissile: return ModelMissile(x.a[0]);
    case Fn::kExit: return ModelExit(x.a[0], x.a[1]);
    default: return ModelHorse(x.a[0]);
    }
}

// --- running

std::vector<long> g_marks[kFns];
bool g_marksOutOfRange = false;
long g_compared = 0, g_wrong = 0;

// Ours against the model from the same state; the state is put back. Prints only what is wrong.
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
            std::printf("FAIL %s(%d, %d): result %d (model %d), calls %zu (model %zu), first difference 0x%lx, first "
                        "byte outside the declared 0x%lx\n",
                        reg.name, x.a[0], x.a[1], got, want, calls.size(), wantCalls.size(),
                        static_cast<unsigned long>(diff), static_cast<unsigned long>(outside));
        }
        ++g_failed;
    }
    return ok;
}

// --- the hand-written cases

void GrowerCases()
{
    ClearData();
    void *const self = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xdb68aa));
    // Figure 5 of home building 40 (type 0x24), load 30; building 41's +0x3c 480: 510, held to 500.
    Wr<s16>(FA(5, 0x5e), 40);
    Wr<u16>(BA(40, 0x10), 0x24);
    Wr<u8>(FA(5, 0x6f), 30);
    Wr<u16>(BA(41, 0x3c), 480);
    Wr<u32>(kLitTotal24, 7);
    int r = zr::GrowerAddHarvest(self, 5, 41);
    Check(r == 30 && Rd<u16>(BA(41, 0x3c)) == 500 && Rd<u32>(kLitTotal24) == 37 && Rd<u16>(BA(41, 0xdc)) == 0,
          "grower_add_harvest, type 0x24: +0x3c 480 + 30 held to 500; 0xfe97e8 7 + 30; eax 30");
    Wr<u16>(BA(40, 0x10), 0xd9);
    Wr<u16>(BA(41, 0x3c), 100);
    r = zr::GrowerAddHarvest(self, 5, 41);
    Check(r == 30 && Rd<u16>(BA(41, 0x3c)) == 130 && Rd<u32>(kLitTotalD9) == 30,
          "grower_add_harvest, type 0xd9: +0x3c 100 + 30; 0xfe97d4 + 30");
    Wr<u16>(BA(40, 0x10), 0x124); // 0x24 in the low byte only: another type (16-bit compare)
    Wr<u16>(BA(41, 0xdc), 0x7ff0);
    r = zr::GrowerAddHarvest(self, 5, 41);
    Check(r == 30 && Rd<u16>(BA(41, 0xdc)) == 0x800e && Rd<u32>(kLitTotalOther) == 30,
          "grower_add_harvest, type 0x124: +0xdc 0x7ff0 + 30 wraps below 0 and is not held; 0xfe97e4 + 30");
    // grower_unload: bit 15 clear: nothing; eax building * 7 with the word in ax.
    Wr<u16>(BA(0x1234, 0xb6), 0x1234);
    r = zr::GrowerUnload(self, 0x1234, 6);
    Check(static_cast<u32>(r) == ((0x1234u * 7u & 0xffff0000u) | 0x1234u) && Rd<u16>(BA(0x1234, 0xb6)) == 0x1234,
          "grower_unload, bit 15 clear: nothing written; eax building * 7 with ax the word");
    Wr<u16>(BA(50, 0xb6), 0x80a5);
    Wr<s16>(BA(50, 0x54), 1919);
    Wr<u16>(BA(50, 0x2a), 9);
    r = zr::GrowerUnload(self, 50, 6);
    Check(r == 0 && Rd<u16>(BA(50, 0xb6)) == 0xa5 && Rd<u16>(BA(50, 0x54)) == 0 && Rd<u16>(BA(50, 0x2a)) == 0 &&
              Rd<u8>(FA(6, 0x6f)) == 99,
          "grower_unload, bit 15 set: cleared; 1919 * 100 / 1920 = 99 to the figure; +0x54, +0x2a 0; eax 0");
    Wr<u16>(BA(50, 0xb6), 0x8000);
    Wr<s16>(BA(50, 0x54), -1921);
    zr::GrowerUnload(self, 50, 6);
    Check(Rd<u8>(FA(6, 0x6f)) == static_cast<u8>(-100), "grower_unload: -1921 * 100 / 1920 = -100 (toward 0)");
    // grower_finish_work: the current figure 7's countdown 3: 2, eax its address with 2 in the low half.
    Wr<s32>(kLitCurrent, 7);
    Wr<u16>(FA(7, 0x36), 3);
    r = zr::GrowerFinishWork(self, 8);
    Check(static_cast<u32>(r) == ((Where(FA(7, 0x36)) & 0xffff0000u) | 2u) && Rd<u16>(FA(7, 0x36)) == 2,
          "grower_finish_work, countdown 3: 2, nothing else; eax the countdown's address with 2 in ax");
    Wr<u16>(FA(7, 0x36), 1);
    Wr<s16>(FA(8, 0x5e), 60);
    Wr<u16>(BA(60, 0xb6), 0xffff);
    Wr<u16>(BA(60, 0x2a), 5);
    r = zr::GrowerFinishWork(self, 8);
    Check(r == 8 * 0x184 && Rd<u16>(FA(7, 0x36)) == 0 && Rd<u8>(FA(8, 0x38)) == 6 && Rd<u16>(BA(60, 0xb6)) == 0x80a0 &&
              Rd<u16>(BA(60, 0x2a)) == 0 && Rd<u8>(FA(7, 0x38)) == 0,
          "grower_finish_work, countdown 1: 0; the argument's figure 8: action 6, building 60's +0xb6 0xffff -> "
          "0x80a0, +0x2a 0; eax 8 * 0x184");
    // grower_return_home: countdown 5: eax the full address; at 1: the unload of the home building with this.
    Wr<u16>(FA(7, 0x36), 5);
    g_calls.clear();
    r = zr::GrowerReturnHome(self, 8);
    Check(static_cast<u32>(r) == Where(FA(7, 0x36)) && Rd<u16>(FA(7, 0x36)) == 4 && g_calls.empty(),
          "grower_return_home, countdown 5: 4; eax the countdown's address");
    Wr<u16>(FA(7, 0x36), 1);
    Wr<s16>(FA(8, 0x5a), 70);
    Wr<u16>(BA(70, 0x26), 33);
    Wr<u16>(BA(70, 0x28), 44);
    Wr<u16>(BA(60, 0xb6), 0x8000);
    Wr<s16>(BA(60, 0x54), 3840);
    r = zr::GrowerReturnHome(self, 8);
    Check(r == 70 * 0x118 && g_calls.size() == 1 && g_calls[0] == Call{'u', 0xdb68aa, 60, 8} &&
              Rd<u8>(FA(8, 0x6f)) == 200 && Rd<u16>(FA(8, 0x24)) == 33 && Rd<u16>(FA(8, 0x26)) == 44 &&
              Rd<u8>(FA(8, 0x38)) == 0xd,
          "grower_return_home, countdown 1: grower_unload(this 0xdb68aa, 60, 8) (load 200), destination (33, 44) of "
          "building 70, action 0xd; eax 70 * 0x118");
}

void HerderCases()
{
    ClearData();
    void *const self = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xf0e4c8));
    Wr<s16>(FA(3, 0x82), 9);
    Wr<u8>(FA(9, 0x38), 0x21);
    Wr<u8>(FA(9, 0x92), 5);
    Wr<u32>(FA(9, 0x168), 0x12345678);
    int r = zr::HerderReachedAnimal(self, 3);
    Check(r == 9 && Rd<u8>(FA(3, 0x38)) == 0xd && Rd<u16>(FA(3, 0x36)) == 20 && Rd<u8>(FA(3, 0x6f)) == 100 &&
              Rd<u8>(FA(9, 0x92)) == 0 && Rd<u32>(FA(9, 0x168)) == 0 && Rd<u8>(FA(9, 0x10)) == 0x21 &&
              Rd<u8>(FA(9, 0x38)) == 9,
          "herder_reached_animal: the herder 0xd, 20, 100; the animal 9: +0x92 0, +0x168 0, its action 0x21 kept in "
          "+0x10, action 9; eax 9");
    Wr<s16>(FA(3, 0x82), 3); // its own animal: the kept action is the 0xd just written, then 9 over it
    zr::HerderReachedAnimal(self, 3);
    Check(Rd<u8>(FA(3, 0x10)) == 0xd && Rd<u8>(FA(3, 0x38)) == 9, "herder_reached_animal on itself: +0x10 0xd, then 9");
    Wr<s16>(FA(3, 0x82), -1);
    r = zr::HerderReachedAnimal(self, 3);
    Check(r == -1 && Rd<u8>(FA(-1, 0x38)) == 9, "herder_reached_animal, animal -1: written before figure 0; eax -1");
    // herder_deposit_goods: every type of the two tables at the cap and one above it.
    bool table = true;
    for (int type = -2; type <= 260; ++type) {
        const s32 cap = HerderCap(type);
        const int caps[] = {41, 42, 50, 211, 48, 53, 54, 81, 135, 136, 49, 133, 213, 55, 212, 122, 216};
        bool listed = false;
        for (int c : caps) {
            listed = listed || c == type;
        }
        table = table && (listed ? cap != 200 : cap == 200);
        Wr<s16>(BA(80, 0x10), static_cast<s16>(type));
        Wr<u8>(FA(4, 0x6f), 1);
        const s32 at = cap > 32767 ? 32766 : cap - 1;
        Wr<s16>(BA(80, 0x3c), static_cast<s16>(at));
        r = zr::HerderDepositGoods(self, 4, 80);
        table = table && r == 80 * 0x118 && Rd<s16>(BA(80, 0x3c)) == at + 1;
        Wr<s16>(BA(80, 0x3c), static_cast<s16>(at + 1 > 32767 ? 32767 : at + 1));
        zr::HerderDepositGoods(self, 4, 80);
        table = table && Rd<s16>(BA(80, 0x3c)) == (cap > 32767 ? -32768 : cap);
    }
    Check(table, "herder_deposit_goods: types 41, 42, 50, 211 cap 500, 48, 53, 54, 81, 135, 136 300, 49, 133, 213 800, "
                 "55, 212 400, 216 600, 122 100000 (never reached: the word wraps to -32768), every other 200");
    Wr<s16>(BA(80, 0x10), 41);
    Wr<u8>(FA(4, 0x6f), 0xff);
    Wr<u16>(BA(80, 0x3c), 0x7f80);
    zr::HerderDepositGoods(self, 4, 80);
    Check(Rd<u16>(BA(80, 0x3c)) == 0x807f, "herder_deposit_goods: 0x7f80 + 255 wraps below 0 and is not held");
}

void SmallCases()
{
    ClearData();
    // The cart: action 0x13, building 30's +0x12 2: main 28 with +0xdb set: action 0x17.
    Wr<u8>(FA(11, 0x38), 0x13);
    Wr<s16>(FA(11, 0x5e), 30);
    Wr<s16>(BA(30, 0x12), 2);
    Wr<u8>(BA(28, 0xdb), 1);
    int r = zr::CartCheckArrival(11);
    Check(r == 28 * 35 && Rd<u8>(FA(11, 0x38)) == 0x17, "cart_check_arrival: main 28 has +0xdb: action 0x17; eax 28 * 35");
    r = zr::CartCheckArrival(11);
    Check(r == 11 && Rd<u8>(FA(11, 0x38)) == 0x17, "cart_check_arrival, action not 0x13: eax the argument");
    Wr<u8>(FA(11, 0x38), 0x13);
    Wr<u8>(BA(28, 0xdb), 0);
    r = zr::CartCheckArrival(11);
    Check(r == 28 * 35 && Rd<u8>(FA(11, 0x38)) == 0x13, "cart_check_arrival, +0xdb 0: action kept");
    // The donkey's caravan.
    Wr<s16>(FA(12, 0x68), 13);
    Wr<u8>(FA(13, 0xa), 0x13);
    Check(zr::DonkeyCaravanOf(12) == 13, "donkey_caravan_of: leader of kind 0x13: it");
    Wr<u8>(FA(13, 0xa), 0x15);
    Wr<s16>(FA(13, 0x68), -5);
    Check(zr::DonkeyCaravanOf(12) == -5, "donkey_caravan_of: leader of kind 0x15: its leader (-5, not checked)");
    Wr<u8>(FA(13, 0xa), 0x14);
    Check(zr::DonkeyCaravanOf(12) == 0, "donkey_caravan_of: leader of another kind: 0");
    // The donkey's pace: every entry of the table, paces 0 .. 3.
    bool table = true;
    const int want[18][4] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1},
                             {1, 1, 1, 1}, {1, 1, 1, 2}, {1, 1, 2, 2}, {1, 2, 2, 2}, {2, 2, 1, 1}, {2, 2, 2, 1},
                             {2, 2, 2, 2}, {2, 2, 2, 1}, {2, 2, 3, 3}, {3, 2, 2, 2}, {3, 3, 2, 2}, {3, 3, 3, 2}};
    for (int value = 0; value < 18; ++value) {
        for (int pace = 0; pace < 4; ++pace) {
            Wr<u8>(FA(14, 0x160), static_cast<u8>(pace));
            table = table && zr::DonkeyLoadLevel(14, value) == want[value][pace];
        }
    }
    Check(table && zr::DonkeyLoadLevel(14, 18) == 3 && zr::DonkeyLoadLevel(14, -1) == 3,
          "donkey_load_level: the 18 entries by pace 0 .. 3 as the table's targets give them; 18 and -1: 3");
    // The vendor's assistant.
    Check(zr::AssistantImage(15) == 0x6a79, "assistant_image, +0x77 0: 0x6a79");
    Wr<u8>(FA(15, 0x77), 1);
    Wr<u8>(FA(15, 0x79), 3);
    Wr<u8>(FA(15, 0x78), 200);
    Check(zr::AssistantImage(15) == 0x6a7b, "assistant_image, 3 below 200 (unsigned): 0x6a7b");
    Wr<u8>(FA(15, 0x79), 201);
    Check(zr::AssistantImage(15) == 0x6a7a, "assistant_image, 201 above 200: 0x6a7a");
    Wr<u8>(FA(15, 0x79), 200);
    Check(zr::AssistantImage(15) == 0x6a79, "assistant_image, equal: 0x6a79");
    for (int k = 0; k < 10; ++k) {
        Wr<s16>(FA(100 + k, 0x68), static_cast<s16>(101 + k));
    }
    Wr<u8>(FA(109, 0xa), 0x25);
    Check(zr::AssistantVendorOf(100) == 0 && zr::AssistantVendorOf(101) == 109,
          "assistant_vendor_of: from 100 the vendor 109 is the ninth along the chain: 0; from 101 the eighth: 109");
}

void FacingCases()
{
    ClearData();
    // Figure 20 at grid offset 1000 carrying good 9 (+0xb), direction 2: east (1001) not a road, south (1228) is.
    Wr<u8>(FA(20, 0xb), 9);
    Wr<u8>(FA(20, 0x11), 2);
    Wr<u32>(FA(20, 0x20), 1000);
    Wr<u8>(kLitTerrain + 4 * 1228, 0x40);
    int r = zr::StoremanFacing(20);
    Check(r == 1228 && Rd<u8>(FA(20, 0x11)) == 4, "storeman_facing: east not a road, south is: direction 4; eax 1228");
    Wr<u8>(FA(20, 0x11), 9); // 8 and above start north
    Wr<u8>(kLitTerrain + 4 * 1228, 0);
    r = zr::StoremanFacing(20);
    Check(r == 999 && Rd<u8>(FA(20, 0x11)) == 9,
          "storeman_facing, direction 9: from north (8 and above), no road around: the byte 9 written back; eax the "
          "last tile looked at (west, 999)");
    Wr<u8>(FA(20, 0x11), 0xff); // -1: -1 / 2 = 0 (north), then 1 (north again), then 3 (east)
    Wr<u8>(kLitTerrain + 4 * 1001, 0x40);
    r = zr::StoremanFacing(20);
    Check(r == 1001 && Rd<u8>(FA(20, 0x11)) == 3,
          "storeman_facing, direction -1: north twice (-1 / 2 and 1 / 2 are 0), then east: direction 3");
    // Every entry of the two tables: keys 0 .. 30 through +0xb and through +0x7a.
    bool table = true;
    Wr<u8>(kLitTerrain + 4 * 1001, 0);
    for (int key = 0; key <= 30; ++key) {
        const bool taken = key == 9 || key == 11 || key == 16 || key == 19;
        for (int via = 0; via < 2; ++via) {
            Wr<u8>(FA(20, 0xb), static_cast<u8>(via == 0 ? key : 0));
            Wr<u8>(FA(20, 0x7a), static_cast<u8>(via == 1 ? key : 77));
            Wr<u8>(FA(20, 0x11), 0);
            const u32 want = taken ? 999u : (static_cast<u32>(via == 0 && key == 0 ? 77 : key) - 9u) & 0xffffff00u;
            r = zr::StoremanFacing(20);
            table = table && static_cast<u32>(r) == want;
        }
    }
    Check(table, "storeman_facing: keys 9, 11, 16, 19 face (either field), the others write nothing; eax the key less "
                 "9 with its low byte 0");
}

void AttackableCases()
{
    ClearData();
    // Tile 500: figures 40 -> 41 -> 42 -> 43. 40 in action 4, 41 with +0x65, 42 of kind 0x3f with +0x6e 8, 43 kind 0x2a.
    Wr<s16>(kLitFigureGrid + 2 * 500, 40);
    const int chain[][3] = {{40, 41, 0x28}, {41, 42, 0x28}, {42, 43, 0x3f}, {43, 0, 0x2a}};
    for (const auto &c : chain) {
        Wr<s16>(FA(c[0], 8), static_cast<s16>(c[1]));
        Wr<u8>(FA(c[0], 0xa), static_cast<u8>(c[2]));
    }
    Wr<u8>(FA(40, 0x38), 4);
    Wr<u8>(FA(41, 0x65), 1);
    Wr<u8>(FA(42, 0x6e), 8);
    Check(zr::FigureAttackableAt(500) == 43, "figure_attackable_at: 40 in action 4, 41 with +0x65, 42 of kind 0x3f with "
                                             "+0x6e 8 passed by: 43");
    Check(zr::FigureAttackableAt(501) == 0, "figure_attackable_at: an empty tile: 0");
    // Every kind 0 .. 0x50 alone on the tile; kinds 0x43 and 0x44 asked of figure_stat (10 and 8 answer yes).
    bool table = true;
    Wr<s16>(kLitFigureGrid + 2 * 600, 50);
    for (int kind = 0; kind <= 0x50; ++kind) {
        Wr<u8>(FA(50, 0xa), static_cast<u8>(kind));
        for (int answer : {10, 8, 7}) {
            g_statAnswer = answer;
            g_calls.clear();
            const int r = zr::FigureAttackableAt(600);
            const bool yes = kind == 0x28 || kind == 0x29 || kind == 0x2a || kind == 0x3b || kind == 0x40 || kind == 0x3f ||
                             (kind == 0x43 && answer == 10) || (kind == 0x44 && answer == 8);
            const bool asked = kind == 0x43 || kind == 0x44;
            table = table && r == (yes ? 50 : 0) && g_calls.size() == (asked ? 1u : 0u) &&
                    (!asked || g_calls[0] == Call{'s', 0, 50, 0});
        }
    }
    g_statAnswer = -1;
    Check(table, "figure_attackable_at: kinds 0x28, 0x29, 0x2a, 0x3b, 0x40, 0x3f (+0x6e not 8) yes; 0x43 when "
                 "figure_stat(f, 0) is 10, 0x44 when 8; the others no");
    // The company's byte written by figure_stat.
    Wr<u8>(FA(50, 0xa), 0x43);
    Wr<s16>(FA(50, 0x60), 7);
    Wr<u8>(CA(7, 0x6a), 30);
    zr::FigureAttackableAt(600);
    Check(Rd<u8>(CA(7, 0x6a)) == 10, "figure_attackable_at: figure_stat lowered company 7's +0x6a to 10");
    // The missile: its own tile through figure_attackable_at's address.
    Wr<u32>(FA(51, 0x20), 500);
    g_calls.clear();
    Check(zr::MissileTargetHere(51) == 43 && g_calls.size() == 1 && g_calls[0] == Call{'a', 0, 500, 0},
          "missile_target_here: figure_attackable_at(500) called at its address; its 43");
}

void HorseCases()
{
    ClearData();
    // Exits: piece 3 of building 90: its two exits are the tile steps at the piece table's entries 6 and 7, plus 24.
    Wr<s16>(BA(90, 0x12), 3);
    Wr<u32>(BA(90, 0xc), 0x12345600u + 10000u);
    const u32 base = 0x12345600u + 10000u;
    bool exits = true;
    for (u32 k = 0; k < 2; ++k) {
        const u32 step = kExitSteps[kExitPieces[3 * 2 + k] + 3 * 8];
        exits = exits && static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + step))) == ((base & ~0xffu) | 1u);
    }
    exits = exits && static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base))) == (base & ~0xffu);
    Check(exits, "horse_tile_is_exit, piece 3: its two exits 1 (al), another tile 0; the rest of eax the grid offset");
    // The image direction.
    Wr<u32>(FA(60, 0x20), 2000);
    Wr<s16>(kLitBuildingGrid + 2 * 2000, 91);
    Wr<s32>(kLitView, 2);
    Wr<u8>(FA(60, 0x11), 1);
    Check(zr::HorseImageDirection(60) == 14, "horse_image_direction: direction 1, view 2: (1 - 2 + 8) * 2 = 14");
    Wr<u8>(FA(60, 0x11), 8);
    Wr<u8>(FA(60, 0x12), 5);
    Check(zr::HorseImageDirection(60) == 6, "horse_image_direction: +0x11 8: +0x12 5 is used: 6");
    // Piece 1, column 2, turn 0: A[2 + 4 * ((0 - 2 + 8) / 2)] = A[14] = 9.
    Wr<u16>(BA(91, 0x12), 1);
    Wr<u8>(FA(60, 0x62), 2);
    Wr<s32>(FA(60, 0x164), 0);
    Check(zr::HorseImageDirection(60) == 9, "horse_image_direction, piece 1, turn 0: table A [2 + 4 * 3] = 9");
    Wr<s32>(FA(60, 0x164), 2);
    Check(zr::HorseImageDirection(60) == 3, "horse_image_direction, piece 1, turn 2: table B [2 + 0] = 3");
    Wr<s32>(FA(60, 0x164), 4);
    Check(zr::HorseImageDirection(60) == 6, "horse_image_direction, piece 1, turn 4: the default");
    Wr<u8>(FA(60, 0x62), 18);
    Wr<s32>(FA(60, 0x164), 2);
    Wr<u32>(kLitTurnB + 4 * 18, 0xffffff1cu);
    Check(zr::HorseImageDirection(60) == 6, "horse_image_direction: a value below 0 read past table B: the default");
    Wr<u16>(BA(91, 0x12), 2);
    Check(zr::HorseImageDirection(60) == 6, "horse_image_direction, piece 2: the default");
    // The piece is compared as 16 bits (0x56fe94): 0x101 is not piece 1 and 0x103 not piece 3,
    // so both give the default, where piece 1 with turn 0 gives table A's 9 and piece 3 with turn 2 table A's 13.
    Wr<u8>(FA(60, 0x62), 2);
    Wr<s32>(FA(60, 0x164), 0);
    Wr<u16>(BA(91, 0x12), 0x101);
    const int high1 = zr::HorseImageDirection(60);
    Wr<u16>(BA(91, 0x12), 3);
    Wr<s32>(FA(60, 0x164), 2);
    const int piece3 = zr::HorseImageDirection(60);
    Wr<u16>(BA(91, 0x12), 0x103);
    const int high3 = zr::HorseImageDirection(60);
    Check(high1 == 6 && piece3 == 13 && high3 == 6,
          "horse_image_direction: piece 0x101 the default (6), piece 3 with turn 2 table A [2 + 4 * 0] = 13, piece "
          "0x103 the default (6)");
    // Pieces outside 0 .. 7 read past the piece table (p * 8 bytes from 0x6429a8) and the step table (entry + p * 8
    // dwords from 0x642388), as the original does. Piece -1: its two entries at 0x6429a0, 0x6429a4.
    Wr<s16>(BA(90, 0x12), -1);
    Wr<u32>(kLitExitPieces - 8, 10); // entry 10 - 8 = 2 of the tile steps: 0xe6
    Wr<u32>(kLitExitPieces - 4, 12); // entry 12 - 8 = 4 of the tile steps: 0x1c8
    exits = static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + 0xe6))) == ((base & ~0xffu) | 1u) &&
            static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + 0x1c8))) == ((base & ~0xffu) | 1u) &&
            static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + 0xe4))) == (base & ~0xffu);
    Check(exits, "horse_tile_is_exit, piece -1: the entries 10 and 12 before the piece table give steps 2 and 4 (0xe6, "
                 "0x1c8): those tiles 1, another 0");
    // Piece 9: its entries at 0x6429a8 + 72 (0x6429f0, 0x6429f4), the steps at entry + 72 (0x6424a8, 0x6424ac).
    Wr<s16>(BA(90, 0x12), 9);
    Wr<u32>(0x6429f0, 0);
    Wr<u32>(0x6429f4, 1);
    Wr<u32>(0x6424a8, 0x30);
    Wr<u32>(0x6424ac, 0x40);
    exits = static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + 0x30))) == ((base & ~0xffu) | 1u) &&
            static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + 0x40))) == ((base & ~0xffu) | 1u) &&
            static_cast<u32>(zr::HorseTileIsExit(90, static_cast<int>(base + 0xe6))) == (base & ~0xffu);
    Check(exits, "horse_tile_is_exit, piece 9: the entries 0 and 1 at 0x6429f0 give the steps at 0x6424a8 (0x30) and "
                 "0x6424ac (0x40): those tiles 1, another 0");
}

// Record numbers below 0: the original sign-extends the words that hold them and does not check them, so they read and
// write the records just before the arrays (the copy keeps 3). A zero-extended reading would go 65536 records further.
void NegativeNumberCases()
{
    ClearData();
    void *const self = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xdb68aa));
    // grower_add_harvest: the home is building -1, of type 0x24.
    Wr<s16>(FA(5, 0x5e), -1);
    Wr<u16>(BA(-1, 0x10), 0x24);
    Wr<u8>(FA(5, 0x6f), 30);
    Wr<u16>(BA(41, 0x3c), 100);
    int r = zr::GrowerAddHarvest(self, 5, 41);
    Check(r == 30 && Rd<u16>(BA(41, 0x3c)) == 130 && Rd<u32>(kLitTotal24) == 30,
          "grower_add_harvest, home building -1 of type 0x24: +0x3c 100 + 30; 0xfe97e8 + 30; eax 30");
    // grower_finish_work: the current figure -2's countdown 1; the argument's home building -3.
    Wr<s32>(kLitCurrent, -2);
    Wr<u16>(FA(-2, 0x36), 1);
    Wr<s16>(FA(8, 0x5e), -3);
    Wr<u16>(BA(-3, 0xb6), 0xffff);
    Wr<u16>(BA(-3, 0x2a), 5);
    r = zr::GrowerFinishWork(self, 8);
    Check(r == 8 * 0x184 && Rd<u16>(FA(-2, 0x36)) == 0 && Rd<u8>(FA(8, 0x38)) == 6 && Rd<u16>(BA(-3, 0xb6)) == 0x80a0 &&
              Rd<u16>(BA(-3, 0x2a)) == 0,
          "grower_finish_work, current figure -2 (countdown 1 -> 0), home building -3: +0xb6 0xffff -> 0x80a0, +0x2a 0");
    // grower_return_home: home -2 unloaded, the road tile of building -1 (+0x5a).
    Wr<u16>(FA(-2, 0x36), 1);
    Wr<s16>(FA(8, 0x5e), -2);
    Wr<s16>(FA(8, 0x5a), -1);
    Wr<u16>(BA(-1, 0x26), 33);
    Wr<u16>(BA(-1, 0x28), 44);
    g_calls.clear();
    r = zr::GrowerReturnHome(self, 8);
    Check(static_cast<u32>(r) == 0xfffffee8u && g_calls.size() == 1 && g_calls[0] == Call{'u', 0xdb68aa, -2, 8} &&
              Rd<u16>(FA(8, 0x24)) == 33 && Rd<u16>(FA(8, 0x26)) == 44 && Rd<u8>(FA(8, 0x38)) == 0xd,
          "grower_return_home: grower_unload(this, -2, 8); destination (33, 44) of building -1; eax -1 * 0x118 = "
          "0xfffffee8");
    // cart_check_arrival: the figure's building -1 with +0x12 -3: main -1 - (-3) = 2.
    Wr<u8>(FA(11, 0x38), 0x13);
    Wr<s16>(FA(11, 0x5e), -1);
    Wr<s16>(BA(-1, 0x12), -3);
    Wr<u8>(BA(2, 0xdb), 1);
    r = zr::CartCheckArrival(11);
    Check(r == 2 * 35 && Rd<u8>(FA(11, 0x38)) == 0x17,
          "cart_check_arrival: building -1 less its +0x12 -3 is main 2, which has +0xdb: action 0x17; eax 2 * 35");
    Wr<u8>(FA(11, 0x38), 0x13);
    Wr<s16>(FA(11, 0x5e), 30);
    Wr<s16>(BA(30, 0x12), 32); // main -2
    Wr<u8>(BA(-2, 0xdb), 0);
    r = zr::CartCheckArrival(11);
    Check(r == -2 * 35 && Rd<u8>(FA(11, 0x38)) == 0x13,
          "cart_check_arrival: building 30 less its +0x12 32 is main -2, +0xdb 0: action kept; eax -2 * 35 = -70");
    // donkey_caravan_of: the leader -2 of kind 0x15, whose own leader is 7; the leader -1 of kind 0x13.
    Wr<s16>(FA(12, 0x68), -2);
    Wr<u8>(FA(-2, 0xa), 0x15);
    Wr<s16>(FA(-2, 0x68), 7);
    const int viaLeader = zr::DonkeyCaravanOf(12);
    Wr<s16>(FA(12, 0x68), -1);
    Wr<u8>(FA(-1, 0xa), 0x13);
    Check(viaLeader == 7 && zr::DonkeyCaravanOf(12) == -1,
          "donkey_caravan_of: leader -2 of kind 0x15: its leader 7; leader -1 of kind 0x13: -1");
    // assistant_vendor_of: 100 -> -1 -> -3, which is of kind 0x25.
    Wr<s16>(FA(100, 0x68), -1);
    Wr<u8>(FA(-1, 0xa), 0);
    Wr<s16>(FA(-1, 0x68), -3);
    Wr<u8>(FA(-3, 0xa), 0x25);
    Check(zr::AssistantVendorOf(100) == -3, "assistant_vendor_of: the chain 100, -1, -3 (kind 0x25): -3");
    // horse_image_direction: the building on the figure's tile is -2, of piece 1; column 2, turn 0, view 2.
    Wr<u32>(FA(60, 0x20), 2000);
    Wr<s16>(kLitBuildingGrid + 2 * 2000, -2);
    Wr<s32>(kLitView, 2);
    Wr<u8>(FA(60, 0x11), 1);
    Wr<u16>(BA(-2, 0x12), 1);
    Wr<u8>(FA(60, 0x62), 2);
    Wr<s32>(FA(60, 0x164), 0);
    Check(zr::HorseImageDirection(60) == 9,
          "horse_image_direction: the tile's building -2 is piece 1: table A [2 + 4 * 3] = 9");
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
bool OneIn(int n)
{
    return Rnd(0, n - 1) == 0;
}

// Buildings 0 .. 3999, figures 0 .. 1999 and companies with the fields the sixteen read; the grids; the data past the
// horse's tables. Every building and figure a field names is in its array, every chain of figures on a tile goes up in
// number (so it ends), every direction byte of a storehouseman is -1 .. 127.
void RandomState()
{
    ClearData();
    g_salt = static_cast<u32>(g_rng());
    for (int b = 0; b < 4000; ++b) {
        Wr<u16>(BA(b, 0x10), static_cast<u16>(Pick({0x24, 0xd9, 0x124, Rnd(0, 0x100), Rnd(40, 217), 122, Pick({49, 133, 213, 216, 55, 48, 41, 211, 42, 50}), Rnd(0, 0xffff)})));
        Wr<s16>(BA(b, 0x12), static_cast<s16>(Pick({0, 0, 1, 2, Rnd(0, 7), Rnd(0, 7), Rnd(0, b < 8 ? b : 8)})));
        if (Rd<s16>(BA(b, 0x12)) > b) {
            Wr<s16>(BA(b, 0x12), 0);
        }
        Wr<u32>(BA(b, 0xc), Pick({Rnd(229, 51000), static_cast<int>(g_rng())}));
        Wr<u16>(BA(b, 0x26), static_cast<u16>(Rnd(0, 0xffff)));
        Wr<u16>(BA(b, 0x28), static_cast<u16>(Rnd(0, 0xffff)));
        Wr<u16>(BA(b, 0x2a), static_cast<u16>(Rnd(0, 0xffff)));
        Wr<s16>(BA(b, 0x3c), static_cast<s16>(Pick({Rnd(0, 520), Rnd(180, 820), Rnd(550, 900), Rnd(0x7f00, 0x7fff), Rnd(-40, 0)})));
        Wr<s16>(BA(b, 0x54), static_cast<s16>(Pick({Rnd(0, 2000), Rnd(-32768, 32767)})));
        Wr<u16>(BA(b, 0xb6), static_cast<u16>(Rnd(0, 0xffff)));
        Wr<u8>(BA(b, 0xdb), static_cast<u8>(OneIn(2) ? 0 : Rnd(1, 255)));
        Wr<s16>(BA(b, 0xdc), static_cast<s16>(Pick({Rnd(0, 520), Rnd(0x7f00, 0x7fff), Rnd(-40, 0)})));
    }
    for (int g = 0; g < 2000; ++g) {
        Wr<s16>(FA(g, 8), static_cast<s16>(OneIn(3) && g + 1 < 2000 ? Rnd(g + 1, g + 40 < 1999 ? g + 40 : 1999) : Pick({0, -1})));
        Wr<u8>(FA(g, 0xa), static_cast<u8>(Pick({0x13, 0x15, 0x25, 0x28, 0x3f, 0x43, 0x44, Rnd(0x26, 0x46), Rnd(0, 255)})));
        Wr<u8>(FA(g, 0xb), static_cast<u8>(Pick({0, 0, 9, 11, 16, 19, Rnd(0, 30)})));
        Wr<u8>(FA(g, 0x11), static_cast<u8>(Pick({Rnd(0, 10), Rnd(0, 127), 0xff})));
        Wr<u8>(FA(g, 0x12), static_cast<u8>(Rnd(0, 255)));
        Wr<u32>(FA(g, 0x20), static_cast<u32>(Rnd(229, 51983 - 229)));
        Wr<s16>(FA(g, 0x36), static_cast<s16>(Pick({1, 2, 0, -1, Rnd(-32768, 32767)})));
        Wr<u8>(FA(g, 0x38), static_cast<u8>(Pick({0x13, 4, Rnd(0, 30)})));
        Wr<s16>(FA(g, 0x5a), static_cast<s16>(Rnd(0, 3999)));
        Wr<s16>(FA(g, 0x5e), static_cast<s16>(Rnd(0, 3999)));
        Wr<s16>(FA(g, 0x60), static_cast<s16>(Pick({0, 0, Rnd(1, 99)})));
        Wr<u8>(FA(g, 0x62), static_cast<u8>(Pick({0, 1, 2, 3, 18, 34, Rnd(0, 255)})));
        Wr<u8>(FA(g, 0x65), static_cast<u8>(OneIn(4) ? 1 : 0));
        Wr<s16>(FA(g, 0x68), static_cast<s16>(Rnd(0, 1999)));
        Wr<u8>(FA(g, 0x6e), static_cast<u8>(Pick({8, Rnd(0, 10)})));
        Wr<u8>(FA(g, 0x6f), static_cast<u8>(Rnd(0, 255)));
        Wr<u8>(FA(g, 0x77), static_cast<u8>(Pick({0, 1, Rnd(0, 255)})));
        Wr<u8>(FA(g, 0x78), static_cast<u8>(Rnd(0, 3)));
        Wr<u8>(FA(g, 0x79), static_cast<u8>(Rnd(0, 3)));
        Wr<u8>(FA(g, 0x7a), static_cast<u8>(Pick({9, 11, 16, 19, Rnd(0, 30)})));
        Wr<s16>(FA(g, 0x82), static_cast<s16>(Rnd(0, 1999)));
        Wr<u8>(FA(g, 0x160), static_cast<u8>(Pick({0, 1, 2, 3, Rnd(0, 255)})));
        Wr<s32>(FA(g, 0x164), Pick({0, 2, 4, 6, Rnd(-8, 20)}));
    }
    for (int c = 0; c < 100; ++c) {
        Wr<u8>(CA(c, 0x69), static_cast<u8>(OneIn(2) ? 0 : 1));
        Wr<u8>(CA(c, 0x6a), static_cast<u8>(Rnd(0, 20)));
    }
    for (DWORD t = 0; t < kLitTiles; ++t) {
        Wr<s16>(kLitFigureGrid + 2 * t, static_cast<s16>(OneIn(2) ? Rnd(1, 1999) : Pick({0, -1})));
        Wr<s16>(kLitBuildingGrid + 2 * t, static_cast<s16>(Rnd(0, 3999)));
        Wr<u8>(kLitTerrain + 4 * t, static_cast<u8>(OneIn(4) ? 0x40 : Rnd(0, 255) & 0xbf));
    }
    for (DWORD a = 0x642a40; a < 0x642f80; a += 4) {
        if (a < kLitTurnA || a >= kLitTurnB + 64) {
            Wr<s32>(a, Pick({Rnd(0, 15), -1, Rnd(-300, 300)}));
        }
    }
    Wr<s32>(kLitView, Rnd(0, 7));
    Wr<s32>(kLitCurrent, Rnd(0, 1999));
    Wr<u32>(kLitTotal24, g_rng());
    Wr<u32>(kLitTotalD9, g_rng());
    Wr<u32>(kLitTotalOther, g_rng());
}

void RandomCases()
{
    for (int epoch = 0; epoch < 16; ++epoch) {
        RandomState();
        for (int i = 0; i < 40; ++i) {
            const u32 self = Pick({0, 0xdb68aa, 0xf0e4c8, Rnd(1, 1000)});
            const int g = Rnd(0, 1999), b = Rnd(0, 3999);
            Against(Fn::kHarvest, {{g, b}, self});
            Against(Fn::kUnload, {{b, g}, self});
            Wr<s32>(kLitCurrent, Pick({g, Rnd(0, 1999)}));
            Against(Fn::kFinish, {{g, 0}, self});
            Against(Fn::kReturn, {{g, 0}, self});
            Against(Fn::kReached, {{g, 0}, self});
            Against(Fn::kDeposit, {{g, b}, self});
            Against(Fn::kCart, {{g, 0}, 0});
            Against(Fn::kFacing, {{g, 0}, 0});
            Against(Fn::kCaravan, {{g, 0}, 0});
            Against(Fn::kLevel, {{g, Pick({Rnd(-2, 20), Rnd(0, 17)})}, 0});
            Against(Fn::kImage, {{g, 0}, 0});
            Against(Fn::kVendor, {{g, 0}, 0});
            Against(Fn::kAttackable, {{Rnd(0, static_cast<int>(kLitTiles) - 1), 0}, 0});
            Against(Fn::kMissile, {{g, 0}, 0});
            const int piece = Rd<s16>(BA(b, 0x12));
            const u32 base = Rd<u32>(BA(b, 0xc));
            int grid = static_cast<int>(base + Rnd(0, 0x2b0));
            if (piece >= 0 && piece < 8 && OneIn(2)) {
                grid = static_cast<int>(base + kExitSteps[kExitPieces[piece * 2 + Rnd(0, 1)] + static_cast<u32>(piece) * 8]);
            }
            Against(Fn::kExit, {{b, grid}, 0});
            Against(Fn::kHorse, {{g, 0}, 0});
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
    WriteJump(kLitStat, reinterpret_cast<const void *>(&FakeStat));
    WriteJump(kLitUnload, reinterpret_cast<const void *>(&FakeUnload));
    WriteJump(kLitAttackable, reinterpret_cast<const void *>(&FakeAttackable));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);

    // The registrations, as the disassembly gives them.
    struct R {
        const ri::Replaced *r;
        const char *name;
        DWORD address;
        BYTE bytes[8];
        ri::Conv conv;
        int args;
        ri::Kind kind;
        int marks;
    };
    constexpr ri::Conv kThis = ri::Conv::kThiscall, kC = ri::Conv::kCdecl;
    constexpr ri::Kind kS = ri::Kind::kStateful, kP = ri::Kind::kPure;
    const R regs[] = {
        {&zr::kGrowerAddHarvest, "grower_add_harvest", 0x4aaf60, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, kThis, 2, kS, 10},
        {&zr::kGrowerUnload, "grower_unload", 0x4ab080, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, kThis, 2, kS, 2},
        {&zr::kGrowerFinishWork, "grower_finish_work", 0x4ab6f0, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x0c, 0x40}, kThis, 1, kS, 2},
        {&zr::kGrowerReturnHome, "grower_return_home", 0x4ab830, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x14, 0x40}, kThis, 1, kS, 2},
        {&zr::kHerderReachedAnimal, "herder_reached_animal", 0x4f7f60, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x33, 0xd2, 0x8d}, kThis, 1, kS, 0},
        {&zr::kHerderDepositGoods, "herder_deposit_goods", 0x4f8050, {0x8b, 0x4c, 0x24, 0x08, 0x56, 0x8d, 0x04, 0xcd}, kThis, 2, kS, 19},
        {&zr::kCartCheckArrival, "cart_check_arrival", 0x4ae100, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x14, 0x40, 0xc1}, kC, 1, kS, 4},
        {&zr::kStoremanFacing, "storeman_facing", 0x4adaa0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x10, 0x56}, kC, 1, kS, 18},
        {&zr::kDonkeyCaravanOf, "donkey_caravan_of", 0x4cde40, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, kC, 1, kP, 4},
        {&zr::kDonkeyLoadLevel, "donkey_load_level", 0x4d1530, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x11, 0x0f}, kC, 2, kP, 13},
        {&zr::kAssistantImage, "assistant_image", 0x4ada60, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, kC, 1, kP, 6},
        {&zr::kAssistantVendorOf, "assistant_vendor_of", 0x4d05b0, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, kC, 1, kP, 4},
        {&zr::kFigureAttackableAt, "figure_attackable_at", 0x4dcd30, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x0f, 0xbf}, kC, 1, kS, 21},
        {&zr::kMissileTargetHere, "missile_target_here", 0x4dce00, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1}, kC, 1, kS, 0},
        {&zr::kHorseTileIsExit, "horse_tile_is_exit", 0x56f8e0, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8d}, kC, 2, kP, 4},
        {&zr::kHorseImageDirection, "horse_image_direction", 0x56fe40, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, kC, 1, kP, 42},
    };
    for (const R &x : regs) {
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.conv == kThis ? "__thiscall" : "__cdecl", x.args,
                      x.kind == ri::Kind::kPure ? "pure" : "stateful", x.marks);
        Check(std::strcmp(x.r->name, x.name) == 0 && x.r->address == x.address &&
                  std::memcmp(x.r->expect, x.bytes, 8) == 0 && x.r->convention.conv == x.conv &&
                  x.r->convention.args == x.args && x.r->impl.kind == x.kind && x.r->compare.mask == 0xffffffffu &&
                  x.r->branches.count == x.marks,
              line);
    }
    // Each registration's declared writes, as (address, size, stride, count).
    struct W {
        const ri::Replaced *r;
        std::vector<ri::Region> want;
    };
    const auto B = [](DWORD field, DWORD size) { return ri::Region(kLitBuildings + field, size, kLitBuildingSize, kLitBuildingCount); };
    const auto F = [](DWORD field, DWORD size) { return ri::Region(kLitFigures + field, size, kLitFigureSize, kLitFigureCount); };
    const ri::Region company(kLitFormations + 0x6a, 1, kLitFormationSize, kLitFormationCount);
    const W writes[] = {
        {&zr::kGrowerAddHarvest, {B(0x3c, 2), B(0xdc, 2), {kLitTotalD9, 4}, {kLitTotalOther, 8}}},
        {&zr::kGrowerUnload, {B(0x2a, 2), B(0x54, 2), B(0xb6, 2), F(0x6f, 1)}},
        {&zr::kGrowerFinishWork, {F(0x36, 2), F(0x38, 1), B(0xb6, 2), B(0x2a, 2)}},
        {&zr::kGrowerReturnHome, {F(0x24, 4), F(0x36, 2), F(0x38, 1), B(0x2a, 2), B(0x54, 2), B(0xb6, 2), F(0x6f, 1)}},
        {&zr::kHerderReachedAnimal, {F(0x10, 1), F(0x36, 2), F(0x38, 1), F(0x6f, 1), F(0x92, 1), F(0x168, 4)}},
        {&zr::kHerderDepositGoods, {B(0x3c, 2)}},
        {&zr::kCartCheckArrival, {F(0x38, 1)}},
        {&zr::kStoremanFacing, {F(0x11, 1)}},
        {&zr::kFigureAttackableAt, {company}},
        {&zr::kMissileTargetHere, {company}},
        {&zr::kDonkeyCaravanOf, {}},
        {&zr::kDonkeyLoadLevel, {}},
        {&zr::kAssistantImage, {}},
        {&zr::kAssistantVendorOf, {}},
        {&zr::kHorseTileIsExit, {}},
        {&zr::kHorseImageDirection, {}},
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
    Check(regions, "registrations: the declared writes (the harvest +0x3c, +0xdc and 0xfe97d4, 0xfe97e4 + 8; the unload "
                   "+0x2a, +0x54, +0xb6, the figures' +0x6f; finishing +0x36, +0x38, +0xb6, +0x2a; going home +0x24 + 4, "
                   "+0x36, +0x38 and the unload's; the herder's six fields of figures and the buildings' +0x3c; the cart "
                   "+0x38; the facing +0x11; the attack search and the missile the companies' +0x6a; six pure)");
    const ri::Replaced &home = zr::kGrowerReturnHome, &attack = zr::kFigureAttackableAt, &missile = zr::kMissileTargetHere;
    bool calls = home.calls.count == 1 && home.calls.list[0].kind == ri::CalleeKind::kOurs &&
                 home.calls.list[0].replaced == &zr::kGrowerUnload && attack.calls.count == 1 &&
                 attack.calls.list[0].kind == ri::CalleeKind::kTwice && attack.calls.list[0].site == &zr::kFigureStatSite &&
                 missile.calls.count == 1 && missile.calls.list[0].kind == ri::CalleeKind::kOurs &&
                 missile.calls.list[0].replaced == &zr::kFigureAttackableAt;
    for (const R &x : regs) {
        if (x.r != &home && x.r != &attack && x.r != &missile) {
            calls = calls && x.r->calls.count == 0;
        }
    }
    Check(calls, "registrations: the callees (replaced: grower_unload, figure_attackable_at; run twice: figure_stat); "
                 "the thirteen others call nothing");
    const BYTE statBytes[8] = {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x57, 0x8d};
    Check(zr::kFigureStatSite.address == kLitStat && std::strcmp(zr::kFigureStatSite.name, "figure_stat") == 0 &&
              std::memcmp(zr::kFigureStatSite.expect, statBytes, 8) == 0,
          "site: figure_stat 0x4e1b20");
    Check(zr::kFigureRecNextOnTile == 8 && zr::kFigureRecSavedAction == 0x10 && zr::kFigureRecByte12 == 0x12 &&
              zr::kFigureRecGridOffset == 0x20 && zr::kFigureRecWait == 0x36 && zr::kFigureRecFormation == 0x60 &&
              zr::kFigureRecByte62 == 0x62 && zr::kFigureRecByte65 == 0x65 && zr::kFigureRecLeader == 0x68 &&
              zr::kFigureRecByte6e == 0x6e && zr::kFigureRecLoad == 0x6f && zr::kFigureRecByte77 == 0x77 &&
              zr::kFigureRecByte78 == 0x78 && zr::kFigureRecByte79 == 0x79 && zr::kFigureRecKey7a == 0x7a &&
              zr::kFigureRecTarget == 0x82 && zr::kFigureRecByte92 == 0x92 && zr::kFigureRecPace == 0x160 &&
              zr::kFigureRecTurn == 0x164 && zr::kFigureRecDword168 == 0x168 && zr::kBuildingWord12 == 0x12 &&
              zr::kBuildingWord2a == 0x2a && zr::kBuildingStock3c == 0x3c && zr::kBuildingFieldFlags == 0xb6 &&
              zr::kBuildingByteDb == 0xdb && zr::kGrowerTotal24 == kLitTotal24 && zr::kGrowerTotalD9 == kLitTotalD9 &&
              zr::kGrowerTotalOther == kLitTotalOther && zr::kFigureGrid == kLitFigureGrid &&
              zr::kViewDirection == kLitView && zr::kFormations == kLitFormations &&
              zr::kFormationSize == kLitFormationSize && zr::kFormationCount == kLitFormationCount &&
              zr::kFormationByte6a == 0x6a && zr::kHorseExitPieces == kLitExitPieces &&
              zr::kHorseExitSteps == kLitExitSteps && zr::kHorseTurnA == kLitTurnA && zr::kHorseTurnB == kLitTurnB,
          "constants: the implementation's addresses and fields are the disassembly's");

    GrowerCases();
    HerderCases();
    SmallCases();
    FacingCases();
    AttackableCases();
    HorseCases();
    NegativeNumberCases();
    for (auto &t : g_marks) { // only the random ones count the marks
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
