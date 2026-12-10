// Offline test of games/zeus/reimpl/day_slot_helpers: our 19 helpers of the daily jobs against what the disassembly
// of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with fake
// callees (no game, no DLL). The test places its data at addresses it writes as literals (not the implementation's
// constants). Hand-written cases with the whole eax as a literal; random states against a model written a second way
// (by what each function means, not instruction by instruction), with the callees' calls, their arguments and their
// order; after every call, every byte that changed in the watched ranges must be one the registration declares; every
// branch mark reached. This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game. Four of the 19 are matched functions
// (matched/): the same cases and model, without branch marks.
#include "games/zeus/reimpl/day_slot_helpers.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "core/diag/autorun.h"
#include "core/hook/site.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingCount = 4000;
constexpr DWORD kLitFigures = 0xdbd792, kLitFigureSize = 0x184;
constexpr DWORD kLitSettings = 0x921502, kLitWanted = 0x92152c, kLitStorageSize = 0x10c;
constexpr DWORD kLitGrid = 0xd26e98;
constexpr DWORD kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitFirst = 0xda2f80, kLitSkip = 0xda2f84;
constexpr DWORD kLitRoadResult = 0xf13940, kLitGoodToGet = 0x91ea0c, kLitGone = 0x91ea40, kLitMoved = 0x91ea44;
constexpr DWORD kLitCostTable = 0x782f70, kLitModelTable = 0x78b24c;
constexpr DWORD kLitStalls = 0x5e8578, kLitStallsScience = 0x5e86b0;
constexpr DWORD kLitAgoraCount = 0x10dfe3c, kLitAgoraGoods = 0x10dfe40;
constexpr DWORD kLitSizeFirst = 0x5f7408, kLitSizeSecond = 0x5f7428, kLitOffsetX = 0x637e60, kLitOffsetY = 0x637e64;
// The callees (their code in the copy is a jump to the fakes below).
constexpr DWORD kLitRoad = 0x4a3b40, kLitCost = 0x433d50, kLitValue = 0x433d80, kLitAmount = 0x48afa0;
constexpr DWORD kLitFood = 0x57b190, kLitStall = 0x40aa20, kLitScience = 0x4200f0;

// The copy of the game's range: from the image's base to past the agora's list, and past the figure and path tables
// moved by kMovedShift (the case of moved tables).
constexpr DWORD kLow = 0x400000, kHigh = 0x2000000, kSize = kHigh - kLow;
u8 *g_memory = nullptr;

// The figure and path tables moved as core/hook/relocate publishes a move: one shift for both.
constexpr DWORD kMovedShift = 0x1000000, kMovedLow = 0xdbd788, kMovedMid = 0xe7aec8, kMovedHigh = 0xef4fe8;
const core::site::MovedRange kMovedTables[] = {{kMovedLow, kMovedMid, kMovedShift}, {kMovedMid, kMovedHigh, kMovedShift}};
void PublishMove(bool on)
{
    namespace cs = core::site;
    cs::g_moved = on ? kMovedTables : nullptr;
    cs::g_movedCount = on ? 2 : 0;
    cs::g_movedLow = on ? kMovedLow : 0;
    cs::g_movedHigh = on ? kMovedHigh : 0;
    cs::g_movedNewLow = on ? kMovedLow + kMovedShift : 0;
    cs::g_movedNewHigh = on ? kMovedHigh + kMovedShift : 0;
}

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
// A building's field (the number in 32 bits, as the game computes it).
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
DWORD SettingAt(u32 record, int good)
{
    return kLitSettings + record * kLitStorageSize + static_cast<u32>(good);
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

// The road access: an answer made from its arguments (0 for a third of them), and when it is not 0 the two dwords
// the original writes.
int __cdecl FakeRoad(int x, int y, int size)
{
    g_calls.push_back({'r', x, y, size});
    const u32 h = static_cast<u32>(x) * 31u + static_cast<u32>(y) * 17u + static_cast<u32>(size);
    if (h % 3u == 0) {
        return 0;
    }
    Wr<s32>(kLitRoadResult, y);
    Wr<s32>(kLitRoadResult + 4, x);
    return static_cast<int>(0x100u + (h & 0xffu));
}
int __cdecl FakeCost(int type, int kind)
{
    g_calls.push_back({'c', type, kind, 0});
    return Rd<s32>(kLitCostTable + static_cast<u32>(kind + type * 10) * 4u);
}
int __cdecl FakeValue(int level, int value)
{
    g_calls.push_back({'v', level, value, 0});
    return Rd<s32>(kLitModelTable + static_cast<u32>(value + level * 21) * 4u);
}
int __cdecl FakeAmount(int building, int good)
{
    g_calls.push_back({'a', building, good, 0});
    return static_cast<int>((static_cast<u32>(building) * 7u + static_cast<u32>(good) * 131u) % 900u) - 50;
}
// The three answers in al only; the rest of eax is noise a caller must not use.
int __cdecl FakeFood(int good)
{
    g_calls.push_back({'f', good, 0, 0});
    return static_cast<int>(0xabcdef00u | ((good >= 1 && good <= 8) ? 1u : 0u));
}
bool g_science = false;
bool StallTypeKnown(int type)
{
    for (int i = 5; i >= 0; --i) {
        const DWORD entry = (i == 5 && g_science) ? kLitStallsScience : kLitStalls + static_cast<DWORD>(i) * 52;
        if (Rd<s32>(entry + 4) == type) {
            return true;
        }
    }
    return false;
}
int __cdecl FakeStall(int type)
{
    g_calls.push_back({'s', type, 0, 0});
    return static_cast<int>(0x13572400u | (StallTypeKnown(type) ? 1u : 0u));
}
int __cdecl FakeScience(int flag)
{
    g_calls.push_back({'n', flag, 0, 0});
    return static_cast<int>(0x24681000u | (g_science ? 1u : 0u));
}

void WriteJump(DWORD at, const void *to)
{
    u8 *p = Mem(at);
    const DWORD from = reinterpret_cast<DWORD>(p) + 5;
    const DWORD rel = reinterpret_cast<DWORD>(to) - from;
    p[0] = 0xe9;
    std::memcpy(p + 1, &rel, 4);
}

// --- the functions

enum Fn {
    kRoadTile,
    kRoadHas,
    kProgress,
    kNextBatch,
    kMaterial,
    kFigureCount,
    kCheckFigure,
    kNonzero,
    kGet,
    kEmpty,
    kSetting,
    kStock,
    kCostSum,
    kConsume,
    kTile,
    kResetCounters,
    kResetPair,
    kResetScratch,
    kCount57,
    kFnCount,
};
// The four matched functions (matched/) are in this test only when that folder is (not in the public repository).
#if defined(ZEUS_MATCHED_TESTS)
#define MATCHED_REG(x) &zr::x
#else
#define MATCHED_REG(x) nullptr
#endif
constexpr bool Present(int f)
{
#if defined(ZEUS_MATCHED_TESTS)
    static_cast<void>(f);
    return true;
#else
    return f != kProgress && f != kFigureCount && f != kCheckFigure && f != kNonzero;
#endif
}
const ri::Replaced &Reg(int f)
{
    static const ri::Replaced *const all[kFnCount] = {
        &zr::kBuildingPairRoadAccessTile, &zr::kBuildingPairHasRoadAccess, MATCHED_REG(kWorkshopProgressFull),
        &zr::kWorkshopStartNextBatch,     &zr::kWorkshopNeedsMaterial,     MATCHED_REG(kFigureCountOfBuilding),
        MATCHED_REG(kBuildingCheckFigure), MATCHED_REG(kCountNonzeroPair), &zr::kStoragePickGoodToGet,
        &zr::kStoragePickGoodToEmpty,     &zr::kAgoraGoodSetting,          &zr::kAgoraStallsStock,
        &zr::kAgoraStallsCostSum,         &zr::kHouseConsumeGoods,         &zr::kHouseCheckTile,
        &zr::kHouseResetDayCounters,      &zr::kCityResetPairIfValid,      &zr::kDayResetScratch,
        &zr::kFigureCountType57};
    return *all[f];
}
int Ours(int f, int a, int b, int c)
{
    switch (f) {
    case kRoadTile: return zr::BuildingPairRoadAccessTile(a, b, c);
    case kRoadHas: return zr::BuildingPairHasRoadAccess(a, b, c);
#if defined(ZEUS_MATCHED_TESTS)
    case kProgress: return zr::matched::workshop_progress_full(a);
#endif
    case kNextBatch: return zr::WorkshopStartNextBatch(a);
    case kMaterial: return zr::WorkshopNeedsMaterial(a);
#if defined(ZEUS_MATCHED_TESTS)
    case kFigureCount: return zr::matched::figure_count_of_building(a, b);
    case kCheckFigure: return zr::matched::building_check_figure(a, b, c);
    case kNonzero: return zr::matched::count_nonzero_pair(a, b);
#endif
    case kGet: return zr::StoragePickGoodToGet(a, b);
    case kEmpty: return zr::StoragePickGoodToEmpty(a, b);
    case kSetting: return zr::AgoraGoodSetting(a, b);
    case kStock: return zr::AgoraStallsStock(a, b);
    case kCostSum: return zr::AgoraStallsCostSum(a);
    case kConsume: return zr::HouseConsumeGoods(a);
    case kTile: return zr::HouseCheckTile(a);
    case kResetCounters: return zr::HouseResetDayCounters();
    case kResetPair: return zr::CityResetPairIfValid();
    case kResetScratch: return zr::DayResetScratch();
    default: return zr::FigureCountType57();
    }
}

// --- the model, written a second way

s32 Percent(s32 part, s32 whole) // part * 100 / whole as the game's 32-bit arithmetic gives it
{
    return static_cast<s32>(static_cast<s64>(static_cast<s32>(static_cast<u32>(part) * 100u)) / whole);
}
int Spaces(int type)
{
    return (type == 0x3d || type == 0x3e) ? 15 : 8;
}
int Model(int f, int a, int b, int c)
{
    switch (f) {
    case kRoadTile:
    case kRoadHas: {
        int r = FakeRoad(a, b, Rd<s32>(kLitSizeFirst));
        if (r == 0) {
            const u32 d = static_cast<u32>(c) * 8u;
            r = FakeRoad(static_cast<int>(static_cast<u32>(a) + Rd<u32>(kLitOffsetX + d)),
                         static_cast<int>(static_cast<u32>(b) + Rd<u32>(kLitOffsetY + d)), Rd<s32>(kLitSizeSecond));
        }
        return f == kRoadTile ? r : (r != 0 ? 1 : 0);
    }
    case kProgress:
        return Rd<s16>(BA(a, 0x54)) >= (Rd<u16>(BA(a, 0x12)) != 0 ? 320 : 160) ? 1 : 0;
    case kNextBatch: {
        Wr<u16>(BA(a, 0x54), 0);
        const u16 loads = Rd<u16>(BA(a, 0x3c));
        if (Rd<u16>(BA(a, 0x12)) != 0 && loads != 0) {
            Wr<u16>(BA(a, 0x3c), static_cast<u16>(loads - (Rd<u16>(BA(a, 0x10)) == 0x37 ? 400 : 100)));
        }
        return static_cast<int>(static_cast<u32>(a) * 280u);
    }
    case kMaterial: {
        const s16 loads = Rd<s16>(BA(a, 0x3c));
        const bool needs = Rd<u16>(BA(a, 0x12)) != 0 && ((Rd<u16>(BA(a, 0x10)) == 0x37 && loads < 400) || loads < 100);
        return static_cast<int>(((static_cast<u32>(a) * 280u) & 0xffffff00u) | (needs ? 1u : 0u));
    }
    case kFigureCount: {
        int n = 0;
        for (int i = 1999; i >= 1; --i) {
            n += Rd<u8>(FA(i, 4)) == 1 && static_cast<int>(Rd<u8>(FA(i, 0))) == b && Rd<s16>(FA(i, 0x50)) == a;
        }
        return n;
    }
    case kCheckFigure: {
        const s16 figure = Rd<s16>(BA(a, 0xb8));
        if (figure <= 0) {
            return 0;
        }
        const int type = Rd<u8>(FA(figure, 0));
        if (Rd<u8>(FA(figure, 4)) != 0 && (type == b || type == c) && Rd<s16>(FA(figure, 0x50)) == a) {
            return 1;
        }
        Wr<u16>(BA(a, 0xb8), 0);
        return 0;
    }
    case kNonzero:
        return (a != 0) + (b != 0);
    case kGet: {
        const u32 record = Rd<u8>(BA(a, 0xd1));
        const int type = Rd<s16>(BA(a, 0x10));
        s32 percent;
        if (type == 0x3d) {
            const int other = Rd<s16>(BA(a, 0x38));
            const s32 whole = Rd<s16>(BA(other, 0x40));
            const s32 part = FakeCost(Rd<s16>(BA(other, 0x10)), 5);
            if (whole == 0) {
                return -1;
            }
            percent = Percent(part, whole);
        }
        else {
            if (Rd<u8>(BA(a, 0xda)) != 0) {
                return -1;
            }
            const s32 whole = FakeCost(type, 5);
            if (whole <= 0) {
                return -1;
            }
            percent = Percent(Rd<s16>(BA(a, 0x40)), whole);
        }
        if (percent < 50) {
            return -1;
        }
        if (b != 0) {
            for (int good = 1; good <= 22; ++good) {
                if (Rd<u8>(SettingAt(record, good)) == 2 &&
                    FakeAmount(a, good) <= Rd<s16>(kLitWanted + record * kLitStorageSize + static_cast<u32>(good) * 2u)) {
                    Wr<s32>(kLitGoodToGet, good);
                    return 0;
                }
            }
        }
        int space = a;
        for (int i = 0; i < Spaces(type); ++i) {
            space = Rd<s16>(BA(space, 0x3a));
            if (space <= 0) {
                continue;
            }
            const s16 loads = Rd<s16>(BA(space, 0x3c));
            const s16 good = Rd<s16>(BA(space, 0x12));
            if (loads > 0 && !(good == 0x13 && loads < 400) && Rd<u8>(SettingAt(record, good)) == 3) {
                return good;
            }
        }
        return -1;
    }
    case kEmpty: {
        const u32 record = Rd<u8>(BA(a, 0xd1));
        if (Rd<u8>(BA(a, 0xda)) != 0) {
            return -1;
        }
        const s32 whole = FakeCost(Rd<s16>(BA(a, 0x10)), 5);
        if (whole <= 0 || Percent(Rd<s16>(BA(a, 0x40)), whole) < 50) {
            return -1;
        }
        if (b != 0) {
            for (int good = 1; good <= 8; ++good) {
                if (Rd<u8>(SettingAt(record, good)) == 2) {
                    return 0;
                }
            }
        }
        for (int good = 1; good <= 8; ++good) {
            if (Rd<u8>(SettingAt(record, good)) == 3 && Rd<u16>(BA(a, 0x56 + static_cast<DWORD>(good) * 2)) != 0) {
                return good;
            }
        }
        return -1;
    }
    case kSetting: {
        const u32 record = Rd<u8>(BA(a, 0xd1));
        if ((FakeFood(b) & 0xff) != 0) {
            for (int i = 0; i < Rd<s32>(kLitAgoraCount); ++i) {
                const int listed = Rd<s32>(kLitAgoraGoods + static_cast<DWORD>(i) * 4);
                if ((FakeFood(listed) & 0xff) != 0) {
                    return Rd<u8>(SettingAt(record, listed));
                }
            }
        }
        return Rd<u8>(SettingAt(record, b));
    }
    case kStock:
    case kCostSum: {
        u32 total = 0;
        for (int stall = Rd<s16>(BA(a, 0x3a)); stall != 0; stall = Rd<s16>(BA(stall, 0x3a))) {
            const int type = Rd<s16>(BA(stall, 0x10));
            if ((FakeStall(type) & 0xff) == 0) {
                continue;
            }
            if (f == kCostSum) {
                total += static_cast<u32>(FakeCost(type, 5));
                continue;
            }
            bool holds;
            if ((FakeFood(b) & 0xff) != 0) {
                holds = type == 0x44;
            }
            else if (b < 0) {
                holds = true;
            }
            else {
                // The good of the first record, from the last one down, with the stall's type.
                const bool science = (FakeScience(0) & 0xff) != 0;
                int held = 0;
                for (int i = 5; i >= 0; --i) {
                    const DWORD entry = (i == 5 && science) ? kLitStallsScience : kLitStalls + static_cast<DWORD>(i) * 52;
                    if (Rd<s32>(entry + 4) == type) {
                        held = Rd<s32>(entry + 0xc);
                        break;
                    }
                }
                holds = held == b;
            }
            if (holds) {
                total += static_cast<u32>(static_cast<s32>(Rd<s16>(BA(stall, 0x40))));
            }
        }
        return static_cast<int>(total);
    }
    case kConsume: {
        if (Rd<u16>(BA(a, 0x1c)) == 0) {
            return static_cast<int>(static_cast<u32>(a) * 7u);
        }
        const int level = Rd<s16>(BA(a, 0x12));
        const s32 v9 = FakeValue(level, 9), v10 = FakeValue(level, 10), v11 = FakeValue(level, 11);
        u32 eax = static_cast<u32>(v11);
        if (v11 > 0) {
            const u16 stock = Rd<u16>(BA(a, 0x64));
            Wr<u16>(BA(a, 0x64), v11 <= static_cast<s16>(stock) ? static_cast<u16>(stock - v11) : 0);
        }
        const struct {
            s32 v;
            DWORD field;
        } rest[2] = {{v9, 0x68}, {v10, 0x66}};
        for (const auto &r : rest) {
            if (r.v <= 0) {
                continue;
            }
            const u16 stock = Rd<u16>(BA(a, r.field));
            eax = (eax & 0xffff0000u) | stock;
            if (r.v <= static_cast<s16>(stock)) {
                eax -= static_cast<u32>(r.v);
                Wr<u16>(BA(a, r.field), static_cast<u16>(eax));
            }
            else {
                Wr<u16>(BA(a, r.field), 0);
            }
        }
        return static_cast<int>(eax);
    }
    case kTile: {
        const u32 first = Rd<u32>(kLitFirst);
        const u32 expected = first + static_cast<u32>(static_cast<s32>(Rd<s16>(BA(a, 6)))) +
                             static_cast<u32>(static_cast<s32>(Rd<s16>(BA(a, 8)))) * 228u;
        const u32 tile = Rd<u32>(BA(a, 0xc));
        Wr<u8>(BA(a, 0x7e), 0);
        if (tile == expected && Rd<s16>(kLitGrid + tile * 2u) == a) {
            return static_cast<int>(expected);
        }
        Wr<s32>(kLitMoved, Rd<s32>(kLitMoved) + 1);
        const s32 width = Rd<s32>(kLitWidth), height = Rd<s32>(kLitHeight);
        const u32 rowStep = static_cast<u32>(width > 0 ? width : 0) + Rd<u32>(kLitSkip);
        for (s32 row = 0; row < height; ++row) {
            for (s32 column = 0; column < width; ++column) {
                const u32 at = first + static_cast<u32>(row) * rowStep + static_cast<u32>(column);
                if (Rd<s16>(kLitGrid + at * 2u) == a) {
                    const s32 offset = static_cast<s32>(at - first);
                    Wr<u32>(BA(a, 0xc), at);
                    Wr<u16>(BA(a, 6), static_cast<u16>(offset % 228));
                    Wr<u16>(BA(a, 8), static_cast<u16>(offset / 228));
                    return offset < 0 ? 1 : 0;
                }
            }
        }
        Wr<u8>(BA(a, 0), 4);
        Wr<s32>(kLitGone, Rd<s32>(kLitGone) + 1);
        return Rd<s32>(kLitGone);
    }
    case kResetCounters:
        Wr<s32>(0xfead80, 0);
        Wr<s32>(0xfead8c, 0);
        return 0;
    case kResetPair:
        if (Rd<s32>(0xfe6a64) >= 0) {
            Wr<s32>(0xfeb27c, 0);
            Wr<s32>(0xfeb280, 0);
        }
        return 0;
    case kResetScratch:
        for (DWORD at : {0x91ea48u, 0x91ea4cu, 0x91ea5cu, 0x91ea60u}) {
            Wr<s32>(at, 0);
        }
        return 0;
    default: {
        u8 all = 0, negative = 0;
        for (int i = 1; i <= 1999; ++i) {
            if (Rd<u8>(FA(i, 4)) != 0 && Rd<u8>(FA(i, 5)) == 1 && Rd<u8>(FA(i, 0)) == 0x39) {
                ++all;
                negative = static_cast<u8>(negative + (Rd<s16>(FA(i, 0x128)) < 0));
            }
        }
        Wr<u8>(0xfeb0b8, all);
        Wr<u8>(0xfeb0b9, negative);
        return static_cast<int>(kLitFigures + 2000 * kLitFigureSize + 5);
    }
    }
}

// --- the watched ranges: what a call may change is looked for in these (the building array, the settings, the
// globals around the counts, the city's data, the map's grid and numbers, the road access result)

struct Range {
    DWORD low, size;
};
const Range kWatched[] = {{0x91e000, 0x3000},  {kLitBuildings, kLitBuildingCount * kLitBuildingSize},
                          {0xd26e98, 228 * 228 * 2}, {0xda2000, 0x1000},
                          {0xf13000, 0x1000},  {0xfe6000, 0x6000}};
std::vector<u8> Save()
{
    std::vector<u8> s;
    for (const Range &r : kWatched) {
        s.insert(s.end(), Mem(r.low), Mem(r.low) + r.size);
    }
    return s;
}
void Load(const std::vector<u8> &s)
{
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        std::memcpy(Mem(r.low), s.data() + at, r.size);
        at += r.size;
    }
}
// How many bytes that changed lie outside the registration's regions.
long OutsideDeclared(const std::vector<u8> &before, const std::vector<u8> &after, const ri::Replaced &reg)
{
    long outside = 0;
    std::size_t at = 0;
    for (const Range &r : kWatched) {
        for (DWORD i = 0; i < r.size; ++i, ++at) {
            if (before[at] == after[at]) {
                continue;
            }
            const DWORD a = r.low + i;
            bool in = false;
            for (int k = 0; k < reg.impl.writeCount && !in; ++k) {
                const ri::Region &w = reg.impl.writes[k];
                if (a >= w.address && a < w.address + w.stride * w.count) {
                    in = (a - w.address) % w.stride < w.size;
                }
            }
            outside += !in;
        }
    }
    return outside;
}
u32 FigureSum()
{
    u32 h = 2166136261u;
    const u8 *p = Mem(kLitFigures);
    for (DWORD i = 0; i < 2000 * kLitFigureSize; ++i) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

std::vector<long> g_marks[kFnCount];
bool g_marksOutOfRange = false;

struct Outcome {
    int result;
    std::vector<Call> calls;
    std::vector<u8> after;
};
// Ours on the current state (its marks added to the function's total); the state is left as ours made it.
Outcome RunOurs(int f, int a, int b, int c)
{
    const ri::Replaced &reg = Reg(f);
    Outcome o{};
    g_calls.clear();
    {
        ri::BranchProbe probe(reg.branches.count);
        o.result = Ours(f, a, b, c);
        g_marks[f].resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            g_marks[f][static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    o.calls = g_calls;
    o.after = Save();
    return o;
}
// Ours against the model on the current state; the state put back. False when anything differs.
bool Against(int f, int a, int b, int c, bool inDomain, const char *what)
{
    if (!Present(f)) {
        return true;
    }
    const std::vector<u8> before = Save();
    const Outcome o = RunOurs(f, a, b, c);
    Load(before);
    g_calls.clear();
    const int want = Model(f, a, b, c);
    const bool sameCalls = o.calls == g_calls;
    const bool sameMemory = o.after == Save();
    Load(before);
    const long outside = OutsideDeclared(before, o.after, Reg(f));
    const bool ok = o.result == want && sameCalls && sameMemory && (outside == 0 || !inDomain);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line, "%s: %s(%d, %d, %d) = 0x%08x (model 0x%08x); calls %s; memory %s; %ld byte(s) "
                      "outside the declared", what ? what : "random", Reg(f).name, a, b, c, static_cast<unsigned>(o.result),
                      static_cast<unsigned>(want), sameCalls ? "as the model" : "not the model's",
                      sameMemory ? "as the model" : "not the model's", outside);
        Check(ok, line);
    }
    return ok;
}
// One hand-written case: the whole eax as a literal, and the model agreeing.
void Case(int f, int a, int b, int c, u32 eax, const char *what)
{
    if (!Present(f)) {
        return;
    }
    const std::vector<u8> before = Save();
    const Outcome o = RunOurs(f, a, b, c);
    Load(before);
    char line[300];
    std::snprintf(line, sizeof line, "%s: %s(%d, %d, %d) = 0x%08x, expected 0x%08x", what, Reg(f).name, a, b, c,
                  static_cast<unsigned>(o.result), static_cast<unsigned>(eax));
    Check(static_cast<u32>(o.result) == eax, line);
    Against(f, a, b, c, true, what);
}

// --- states

std::mt19937 g_rng(0x5eed7u);
int Rnd(int lo, int hi)
{
    return static_cast<int>(lo + static_cast<int>(g_rng() % static_cast<u32>(hi - lo + 1)));
}
int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}
int g_stallTypes[7];
std::vector<int> g_storages, g_agoras, g_houses;

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
    std::memset(Mem(kLitFigures), 0, 2000 * kLitFigureSize);
    std::memset(Mem(0x921000), 0, 0xd000);
    std::memset(Mem(kLitCostTable), 0, 0x91 * 40);
    std::memset(Mem(kLitModelTable), 0, 21 * 21 * 4);
    Wr<s32>(kLitAgoraCount, 0);
    Wr<s32>(kLitFirst, 229);
    Wr<s32>(kLitWidth, 12);
    Wr<s32>(kLitHeight, 9);
    Wr<s32>(kLitSkip, 228 - 12);
    g_science = false;
}
// The constant tables (the exe's own data in the game): the stall records, the two sizes, the directions' offsets.
void Tables()
{
    static const int types[7] = {0x41, 0x42, 0x43, 0x44, 0x46, 0x47, 0x48};
    static const int goods[7] = {9, 10, 11, 12, 13, 14, 15};
    for (int i = 0; i < 7; ++i) {
        const DWORD entry = i == 6 ? kLitStallsScience : kLitStalls + static_cast<DWORD>(i) * 52;
        Wr<s32>(entry + 4, types[i]);
        Wr<s32>(entry + 0xc, goods[i]);
        g_stallTypes[i] = types[i];
    }
    Wr<s32>(kLitSizeFirst, 2);
    Wr<s32>(kLitSizeSecond, 3);
    for (int d = -2; d < 10; ++d) {
        Wr<s32>(kLitOffsetX + static_cast<u32>(d) * 8u, d * 3 - 5);
        Wr<s32>(kLitOffsetY + static_cast<u32>(d) * 8u, 7 - d * 2);
    }
}
void RandomState()
{
    Clear();
    g_storages.clear();
    g_agoras.clear();
    g_houses.clear();
    g_science = Rnd(0, 2) == 0;
    for (int i = 0; i < 4000; ++i) {
        Wr<u8>(BA(i, 0), static_cast<u8>(Rnd(0, 5) ? 1 : Rnd(0, 4)));
        Wr<s16>(BA(i, 6), static_cast<s16>(Rnd(0, 11)));
        Wr<s16>(BA(i, 8), static_cast<s16>(Rnd(0, 8)));
        Wr<s32>(BA(i, 0xc), Rnd(0, 4000));
        Wr<s16>(BA(i, 0x10), static_cast<s16>(Rnd(0, 2) ? Pick({0x37, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x44, 0x13})
                                                         : (Rnd(0, 1) ? g_stallTypes[Rnd(0, 6)] : Rnd(0, 0x90))));
        Wr<u16>(BA(i, 0x12), static_cast<u16>(Rnd(0, 3) ? Rnd(0, 20) : (Rnd(0, 1) ? 0 : 0x13)));
        Wr<u16>(BA(i, 0x1c), static_cast<u16>(Rnd(0, 3) ? Rnd(1, 50) : 0));
        Wr<s16>(BA(i, 0x38), static_cast<s16>(Rnd(0, 3999)));
        Wr<s16>(BA(i, 0x3a), 0);
        Wr<s16>(BA(i, 0x3c), static_cast<s16>(Pick({Rnd(-2, 40), 99, 100, 101, 399, 400, 401, Rnd(0, 800), 0})));
        Wr<s16>(BA(i, 0x40), static_cast<s16>(Pick({Rnd(0, 3000), Rnd(-50, 50), 0, Rnd(0, 32767)})));
        Wr<s16>(BA(i, 0x54), static_cast<s16>(Pick({Rnd(0, 400), 159, 160, 161, 319, 320, 321, Rnd(-300, -1)})));
        for (DWORD at = 0x56; at < 0x6a; at += 2) {
            Wr<s16>(BA(i, at), static_cast<s16>(Rnd(0, 2) ? 0 : (Rnd(0, 9) ? Rnd(1, 500) : Rnd(-32768, 32767))));
        }
        Wr<u8>(BA(i, 0x7e), static_cast<u8>(Rnd(0, 255)));
        Wr<s16>(BA(i, 0xb8), static_cast<s16>(Rnd(0, 3) ? Rnd(1, 1999) : Rnd(-1, 0)));
        Wr<u8>(BA(i, 0xd1), static_cast<u8>(Rnd(0, 199)));
        Wr<u8>(BA(i, 0xda), static_cast<u8>(Rnd(0, 5) ? 0 : Rnd(1, 255)));
    }
    for (int i = 0; i < 2000; ++i) {
        Wr<u8>(FA(i, 0), static_cast<u8>(Pick({0x39, 5, 0x37, 0x39, Rnd(0, 255)})));
        Wr<u8>(FA(i, 4), static_cast<u8>(Rnd(0, 3) ? 1 : Pick({0, 2, Rnd(0, 255)})));
        Wr<u8>(FA(i, 5), static_cast<u8>(Rnd(0, 2) ? 1 : Rnd(0, 3)));
        Wr<s16>(FA(i, 0x50), static_cast<s16>(Rnd(0, 1) ? Rnd(0, 60) : Rnd(-1, 3999)));
        Wr<s16>(FA(i, 0x128), static_cast<s16>(Rnd(-3, 3)));
    }
    for (int i = 1; i < 4000; i += Rnd(1, 3)) {
        const s16 figure = Rd<s16>(BA(i, 0xb8));
        if (figure > 0 && Rnd(0, 2)) {
            Wr<s16>(FA(figure, 0x50), static_cast<s16>(i));
        }
    }
    for (u32 r = 0; r < 200; ++r) {
        for (int g = 0; g < 42; ++g) {
            Wr<u8>(SettingAt(r, g), static_cast<u8>(Rnd(0, 2) ? Rnd(0, 1) : Rnd(2, 3)));
            Wr<s16>(kLitWanted + r * kLitStorageSize + static_cast<u32>(g) * 2u,
                    static_cast<s16>(Pick({Rnd(0, 900), Rnd(-60, 5), 400, 32767})));
        }
    }
    int next = 1000;
    while (next < 2980) {
        const int main = next++;
        const int type = Pick({0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3e, 0x3a});
        Wr<s16>(BA(main, 0x10), static_cast<s16>(type));
        Wr<u8>(BA(main, 0xda), static_cast<u8>(Rnd(0, 9) ? 0 : 1));
        Wr<s16>(BA(main, 0x40), static_cast<s16>(Pick({Rnd(0, 3000), 3000, Rnd(0, 60), 0})));
        Wr<s16>(BA(main, 0x38), static_cast<s16>(Rnd(1000, 2999)));
        const int length = Rnd(0, 9) ? Spaces(type) : Rnd(0, Spaces(type));
        int at = main;
        for (int s = 0; s < length; ++s) {
            Wr<s16>(BA(at, 0x3a), static_cast<s16>(next));
            at = next++;
            Wr<u16>(BA(at, 0x12), static_cast<u16>(Pick({Rnd(0, 22), Rnd(1, 8), 0x13, 0})));
            Wr<s16>(BA(at, 0x3c), static_cast<s16>(Pick({Rnd(1, 400), 400, 399, 0, -1, Rnd(1, 30)})));
        }
        Wr<s16>(BA(at, 0x3a), static_cast<s16>(Rnd(-2, 0)));
        g_storages.push_back(main);
    }
    next = 3000;
    while (next < 3890) {
        const int main = next++;
        int at = main;
        for (int s = Rnd(0, 6); s > 0; --s) {
            Wr<s16>(BA(at, 0x3a), static_cast<s16>(next));
            at = next++;
            Wr<s16>(BA(at, 0x10), static_cast<s16>(Rnd(0, 4) ? g_stallTypes[Rnd(0, 6)] : Pick({0x44, 0x3a, Rnd(0, 0x90)})));
            Wr<s16>(BA(at, 0x40), static_cast<s16>(Rnd(0, 9) ? Rnd(0, 800) : Rnd(-32768, 32767)));
        }
        Wr<s16>(BA(at, 0x3a), 0);
        g_agoras.push_back(main);
    }
    const int width = Rnd(0, 5) ? Rnd(3, 14) : Pick({0, -1, 1});
    const int height = Rnd(0, 3) ? Rnd(3, 10) : Pick({0, -1});
    Wr<s32>(kLitWidth, width);
    Wr<s32>(kLitHeight, height);
    Wr<s32>(kLitSkip, 228 - width);
    for (int i = 1; i <= 120; ++i) {
        const int x = Rnd(0, width > 2 ? width - 1 : 2), y = Rnd(0, height > 2 ? height - 1 : 2);
        const int tile = 229 + x + y * 228, kind = Rnd(0, 9);
        Wr<s16>(BA(i, 6), static_cast<s16>(x));
        Wr<s16>(BA(i, 8), static_cast<s16>(y));
        Wr<s32>(BA(i, 0xc), tile);
        if (kind < 8) {
            Wr<s16>(kLitGrid + static_cast<u32>(tile) * 2u, static_cast<s16>(i));
        }
        if (kind == 5) {
            Wr<s32>(BA(i, 0xc), tile + Rnd(1, 3));
        }
        else if (kind == 6) {
            Wr<s16>(BA(i, 6), static_cast<s16>(x + 1));
        }
        Wr<s16>(BA(i, 0x12), static_cast<s16>(Rnd(0, 20)));
        g_houses.push_back(i);
    }
    Wr<s32>(kLitAgoraCount, Rnd(0, 3) ? Rnd(1, 6) : Rnd(-1, 0));
    const bool noFood = Rnd(0, 2) == 0;
    for (int i = 0; i < 8; ++i) {
        Wr<s32>(kLitAgoraGoods + static_cast<DWORD>(i) * 4, (noFood || Rnd(0, 2)) ? Rnd(9, 20) : Rnd(0, 9));
    }
    for (int t = 0; t <= 0x90; ++t) {
        Wr<s32>(kLitCostTable + static_cast<u32>(t * 10 + 5) * 4u, Pick({Rnd(1, 2000), Rnd(1, 60), 0, -3, Rnd(1, 300)}));
    }
    for (int level = 0; level <= 20; ++level) {
        for (int v = 9; v <= 11; ++v) {
            Wr<s32>(kLitModelTable + static_cast<u32>(v + level * 21) * 4u, Pick({Rnd(1, 40), 0, -1, Rnd(1, 600), Rnd(1, 5)}));
        }
    }
    Wr<s32>(0xfe6a64, Rnd(-2, 2));
    Wr<s32>(kLitGone, Rnd(0, 100));
    Wr<s32>(kLitMoved, Rnd(0, 100));
    for (DWORD at : {0x91ea48u, 0x91ea4cu, 0x91ea5cu, 0x91ea60u, 0xfead80u, 0xfead8cu, 0xfeb27cu, 0xfeb280u, 0x91ea0cu}) {
        Wr<s32>(at, Rnd(1, 1000000));
    }
    Wr<u16>(0xfeb0b8, static_cast<u16>(Rnd(0, 65535)));
}
int From(const std::vector<int> &v)
{
    return v[static_cast<std::size_t>(Rnd(0, static_cast<int>(v.size()) - 1))];
}
// Random arguments for one function, all in its domain (a building 0 .. 3999).
void RandomArguments(int f, int *a, int *b, int *c)
{
    *a = Rnd(0, 3999);
    *b = *c = 0;
    switch (f) {
    case kRoadTile:
    case kRoadHas:
        *a = Rnd(-3, 230);
        *b = Rnd(-3, 230);
        *c = Rnd(0, 30) ? Rnd(0, 7) : Rnd(-2, 9);
        break;
    case kFigureCount:
        *a = Rnd(0, 2) ? Rnd(0, 60) : Rnd(0, 3999);
        *b = Pick({0x39, 5, 0x37, Rnd(0, 255), Rnd(-2, 300)});
        break;
    case kCheckFigure:
        *b = Pick({0x39, 5, 0x37, Rnd(0, 255)});
        *c = Pick({0x39, 5, 0x37, Rnd(0, 255), 0});
        break;
    case kNonzero:
        *a = Pick({0, 0, 1, Rnd(-2, 2), static_cast<int>(g_rng())});
        *b = Pick({0, 0, 1, Rnd(-2, 2), static_cast<int>(g_rng())});
        break;
    case kGet:
    case kEmpty:
        *a = Rnd(0, 9) ? From(g_storages) : Rnd(0, 3999);
        *b = Pick({0, 1, 1, Rnd(-2, 2)});
        break;
    case kSetting:
        *b = Rnd(0, 20) ? Rnd(-1, 22) : Rnd(-3, 40);
        break;
    case kStock:
    case kCostSum:
        *a = Rnd(0, 9) ? From(g_agoras) : Rnd(0, 999); // below 1000 no chain starts (the storage chains end below 0)
        *b = Pick({-1, Rnd(0, 15), Rnd(1, 8), Rnd(9, 15), 0, Rnd(-3, 40)});
        break;
    case kConsume:
    case kTile:
        *a = Rnd(0, 9) ? From(g_houses) : Rnd(0, 3999);
        break;
    default:
        break;
    }
}

void HandCases()
{
    Clear();
    // The road access: the fake answers 0 when x * 31 + y * 17 + size is a multiple of 3.
    // (1, 1, size 2): 31 + 17 + 2 = 50, a road. (1, 0, size 2): 33, none; then direction 0 asks (-4, 7, size 3):
    // -124 + 119 + 3 = -2, in 32 bits 0xfffffffe, a road; direction 1 asks (-1, 5, 3): 57, none; direction 4 asks
    // (8, -1, 3): 234, none.
    Case(kRoadTile, 1, 1, 0, 0x100 + 50, "the first part has a road");
    Case(kRoadTile, 1, 0, 0, 0x100 + 0xfe, "the first part has none, the second has (direction 0)");
    Case(kRoadTile, 1, 0, 1, 0, "neither part has (direction 1)");
    Case(kRoadHas, 1, 1, 0, 1, "either part: the first");
    Case(kRoadHas, 1, 0, 0, 1, "either part: the second (direction 0)");
    Case(kRoadHas, 1, 0, 4, 0, "neither part (direction 4)");
    // A workshop's progress, batch and material.
    Wr<s16>(BA(7, 0x54), 160);
    Case(kProgress, 7, 0, 0, 1, "progress 160 without a good: full");
    Wr<u16>(BA(7, 0x12), 3);
    Case(kProgress, 7, 0, 0, 0, "progress 160 with a good: 320 is needed");
    Wr<s16>(BA(7, 0x54), 320);
    Case(kProgress, 7, 0, 0, 1, "progress 320 with a good: full");
    Wr<s16>(BA(7, 0x3c), 150);
    Case(kNextBatch, 7, 0, 0, 7 * 280, "the next batch: 100 loads taken");
    Case(kMaterial, 7, 0, 0, (7 * 280) & 0xffffff00u, "150 loads: enough for a batch");
    Wr<s16>(BA(7, 0x3c), 99);
    Case(kMaterial, 7, 0, 0, ((7 * 280) & 0xffffff00u) | 1, "99 loads: material is needed");
    Wr<u16>(BA(7, 0x10), 0x37);
    Wr<s16>(BA(7, 0x3c), 399);
    Case(kMaterial, 7, 0, 0, ((7 * 280) & 0xffffff00u) | 1, "type 0x37 with 399 loads: material is needed");
    Wr<s16>(BA(7, 0x3c), 400);
    Case(kMaterial, 7, 0, 0, (7 * 280) & 0xffffff00u, "type 0x37 with 400 loads: enough");
    Case(kNextBatch, 7, 0, 0, 7 * 280, "the next batch of type 0x37: 400 loads taken");
    // The figures of a building.
    for (int i : {3, 4, 1999}) {
        Wr<u8>(FA(i, 0), 0x39);
        Wr<u8>(FA(i, 4), 1);
        Wr<u8>(FA(i, 5), 1);
        Wr<s16>(FA(i, 0x50), 7);
    }
    Wr<s16>(FA(4, 0x128), -1);
    Wr<u8>(FA(0, 0), 0x39);
    Wr<u8>(FA(0, 4), 1);
    Wr<u8>(FA(0, 5), 1);
    Wr<s16>(FA(0, 0x50), 7);
    Case(kFigureCount, 7, 0x39, 0, 3, "three figures of type 0x39 in building 7 (figure 0 is not counted)");
    Case(kFigureCount, 7, 5, 0, 0, "none of type 5");
    Wr<s16>(BA(7, 0xb8), 4);
    Case(kCheckFigure, 7, 5, 0x39, 1, "the building's figure is in use, of the second type, and its own");
    Case(kCheckFigure, 7, 5, 6, 0, "the figure is of neither type: forgotten");
    Case(kCount57, 0, 0, 0, kLitFigures + 2000 * kLitFigureSize + 5, "the figures of type 0x39: 3, one with a negative +0x128");
    // The two counts are bytes: 255, 256 and 300 counted figures, every one with a negative +0x128.
    for (const int n : {255, 256, 300}) {
        const std::vector<u8> keep = Save();
        for (int i = 1; i <= n; ++i) {
            Wr<u8>(FA(i, 0), 0x39);
            Wr<u8>(FA(i, 4), 1);
            Wr<u8>(FA(i, 5), 1);
            Wr<s16>(FA(i, 0x128), -1);
        }
        char what[80];
        std::snprintf(what, sizeof what, "%d figures of type 0x39, all with a negative +0x128: both bytes wrap", n);
        Case(kCount57, 0, 0, 0, kLitFigures + 2000 * kLitFigureSize + 5, what);
        Load(keep);
    }
    // The tables moved: the figures are read at their new place, and eax is the loop's end there (that end lies in
    // the path table, moved by the same shift). The old place holds none of type 0x39.
    {
        const std::vector<u8> keep = Save();
        for (int i : {3, 4, 1999}) {
            Wr<u8>(FA(i, 0), 0);
        }
        for (int i : {5, 6, 1999}) {
            const DWORD at = FA(i, 0) + kMovedShift;
            Wr<u8>(at, 0x39);
            Wr<u8>(at + 4, 1);
            Wr<u8>(at + 5, 1);
            Wr<s16>(at + 0x128, static_cast<s16>(i == 6 ? -2 : 0));
        }
        PublishMove(true);
        const u32 eax = static_cast<u32>(zr::FigureCountType57());
        PublishMove(false);
        char line[200];
        std::snprintf(line, sizeof line, "the tables moved: eax 0x%08x (expected 0x%08x), counts %u and %u (expected 3 and 1)",
                      static_cast<unsigned>(eax), static_cast<unsigned>(kLitFigures + 2000 * kLitFigureSize + 5 + kMovedShift),
                      Rd<u8>(0xfeb0b8), Rd<u8>(0xfeb0b9));
        Check(eax == kLitFigures + 2000 * kLitFigureSize + 5 + kMovedShift && Rd<u8>(0xfeb0b8) == 3 &&
                  Rd<u8>(0xfeb0b9) == 1,
              line);
        std::memset(Mem(kMovedLow + kMovedShift), 0, kMovedHigh - kMovedLow);
        Load(keep);
    }
    Case(kNonzero, 0, 5, 0, 1, "one of the two is not 0");
    Case(kNonzero, -1, 5, 0, 2, "both are not 0");
    // A storehouse (type 0x3b, record 2) with eight spaces 21 .. 28.
    Wr<s16>(BA(20, 0x10), 0x3b);
    Wr<u8>(BA(20, 0xd1), 2);
    Wr<s16>(BA(20, 0x40), 10);
    Wr<s32>(kLitCostTable + (5 + 0x3b * 10) * 4, 20);
    for (int s = 0; s < 8; ++s) {
        Wr<s16>(BA(20 + s, 0x3a), static_cast<s16>(21 + s));
        Wr<u16>(BA(21 + s, 0x12), static_cast<u16>(4 + s));
        Wr<s16>(BA(21 + s, 0x3c), 50);
    }
    Case(kGet, 20, 0, 0, 0xffffffffu, "10 of 20 workers: 50 per cent, nothing set to 3");
    Wr<u8>(SettingAt(2, 6), 3);
    Case(kGet, 20, 0, 0, 6, "good 6 is set to be emptied and a space holds it");
    Wr<s16>(BA(20, 0x40), 9);
    Case(kGet, 20, 0, 0, 0xffffffffu, "9 of 20 workers: below 50 per cent");
    Wr<s16>(BA(20, 0x40), 10);
    Wr<u8>(SettingAt(2, 5), 2);
    Wr<s16>(kLitWanted + 2 * kLitStorageSize + 5 * 2, 800); // the fake stock of (20, 5) is 795 - 50
    Case(kGet, 20, 1, 0, 0, "with the flag: good 5 is set to be fetched and the stock is not above what is wanted");
    Wr<u16>(BA(20, 0x56 + 6 * 2), 1);
    Case(kEmpty, 20, 0, 0, 6, "good 6 is set to be emptied and the building holds some");
    Case(kEmpty, 20, 1, 0, 0, "with the flag: good 5 is set to 2");
    // An agora 40 with stalls 41 (type 0x42, good 10), 42 (type 0x44), 43 (not a stall).
    Tables();
    Wr<s16>(BA(40, 0x3a), 41);
    Wr<s16>(BA(41, 0x3a), 42);
    Wr<s16>(BA(42, 0x3a), 43);
    Wr<s16>(BA(41, 0x10), 0x42);
    Wr<s16>(BA(42, 0x10), 0x47);
    Wr<s16>(BA(43, 0x10), 0x3a);
    Wr<s16>(BA(41, 0x40), 30);
    Wr<s16>(BA(42, 0x40), 7);
    Wr<s16>(BA(43, 0x40), 1000);
    Wr<s32>(kLitCostTable + (5 + 0x42 * 10) * 4, 4);
    Wr<s32>(kLitCostTable + (5 + 0x47 * 10) * 4, 6);
    Case(kStock, 40, -1, 0, 37, "every stall's stock");
    Case(kStock, 40, 10, 0, 30, "the stock of good 10: the stall of type 0x42");
    Case(kStock, 40, 14, 0, 7, "the stock of good 14: the stall of type 0x47");
    Case(kStock, 40, 3, 0, 0, "a food (1 .. 8): only stalls of type 0x44, and there is none");
    Wr<s16>(BA(43, 0x10), 0x44);
    Case(kStock, 40, 3, 0, 1000, "a food: the stall of type 0x44");
    Case(kStock, 40, 12, 0, 1000, "the stock of good 12: the same stall, by the table");
    Wr<s16>(BA(43, 0x10), 0x3a);
    Case(kCostSum, 40, 0, 0, 10, "the two stalls' workers");
    Case(kStock, 43, -1, 0, 0, "no stall behind the last one");
    Wr<u8>(BA(40, 0xd1), 2);
    Wr<s32>(kLitAgoraCount, 2);
    Wr<s32>(kLitAgoraGoods, 9);
    Wr<s32>(kLitAgoraGoods + 4, 6);
    Case(kSetting, 40, 5, 0, 3, "a food: the setting of the list's first food (good 6)");
    Case(kSetting, 40, 12, 0, 0, "not a food: its own setting");
    // A house 50 of level 3 at (4, 2).
    Wr<u16>(BA(50, 0x1c), 1);
    Wr<u16>(BA(50, 0x12), 3);
    Wr<s32>(kLitModelTable + (9 + 3 * 21) * 4, 5);
    Wr<s32>(kLitModelTable + (10 + 3 * 21) * 4, 0);
    Wr<s32>(kLitModelTable + (11 + 3 * 21) * 4, 0x10002);
    Wr<u16>(BA(50, 0x64), 10);
    Wr<u16>(BA(50, 0x68), 9);
    Case(kConsume, 50, 0, 0, 0x10004, "the house consumes 2 of one good and 5 of another");
    Wr<s16>(BA(50, 6), 4);
    Wr<s16>(BA(50, 8), 2);
    Wr<s32>(BA(50, 0xc), 229 + 4 + 2 * 228);
    Wr<s16>(kLitGrid + (229 + 4 + 2 * 228) * 2, 50);
    Case(kTile, 50, 0, 0, 229 + 4 + 2 * 228, "the house is where its coordinates say");
    Wr<s16>(BA(50, 6), 5);
    Case(kTile, 50, 0, 0, 0, "the coordinates do not match: found on the map and put right");
    Wr<s16>(kLitGrid + (229 + 4 + 2 * 228) * 2, 0);
    Wr<s32>(kLitGone, 41);
    Case(kTile, 50, 0, 0, 42, "the house is not on the map");
    // Edges of the values (the review's list of gaps).
    // A figure count for building -1: a figure that belongs to -1 counts (the comparison is of signed words).
    Wr<u8>(FA(9, 0), 5);
    Wr<u8>(FA(9, 4), 1);
    Wr<s16>(FA(9, 0x50), -1);
    Case(kFigureCount, -1, 5, 0, 1, "building -1: the figure that belongs to -1");
    // A workshop's loads at the 16-bit edge: -32,700 minus 100 wraps to 32,736 (a word written back).
    Wr<u16>(BA(8, 0x12), 2);
    Wr<u16>(BA(8, 0x10), 0x30);
    Wr<s16>(BA(8, 0x3c), -32700);
    Case(kNextBatch, 8, 0, 0, 8 * 280, "the loads wrap round at 16 bits");
    Wr<s16>(BA(8, 0x3c), 32736);
    Case(kMaterial, 8, 0, 0, (8 * 280) & 0xffffff00u, "32,736 loads (what the wrap leaves): enough");
    Wr<s16>(BA(8, 0x3c), -5);
    Case(kMaterial, 8, 0, 0, ((8 * 280) & 0xffffff00u) | 1, "-5 loads (a signed comparison): material is needed");
    // A house whose values have their high 16 bits set: the stock's low word replaces eax's, then the value is
    // taken off in 32 bits.
    Wr<u16>(BA(51, 0x1c), 1);
    Wr<u16>(BA(51, 0x12), 4);
    Wr<s32>(kLitModelTable + (9 + 4 * 21) * 4, 3);
    Wr<s32>(kLitModelTable + (10 + 4 * 21) * 4, 0x00020001);
    Wr<s32>(kLitModelTable + (11 + 4 * 21) * 4, -7);
    Wr<u16>(BA(51, 0x68), 10);
    Wr<u16>(BA(51, 0x66), 5);
    Case(kConsume, 51, 0, 0, 0xffff0005u, "values 3, 0x20001 and -7: -7 skipped; eax -7 with its low word 10, less 3; then 5, too few for 0x20001");
    // The agora's list longer than its 8 entries the generator fills: the setting of the 10th good listed.
    Wr<s32>(kLitAgoraCount, 10);
    for (int i = 0; i < 10; ++i) {
        Wr<s32>(kLitAgoraGoods + static_cast<DWORD>(i) * 4, i < 9 ? 20 : 7);
    }
    Wr<u8>(SettingAt(2, 7), 1);
    Case(kSetting, 40, 4, 0, 1, "a food: the list's 10th entry is the first food (good 7)");
    // A space holding a good whose word is 0x8001 (negative when sign-extended): its setting is read 0x7fff bytes before.
    Wr<u16>(BA(21, 0x12), 0x8001);
    Wr<s16>(BA(21, 0x3c), 5);
    Wr<u8>(SettingAt(2, -32767), 3);
    Case(kGet, 20, 0, 0, 0xffff8001u, "a space's good 0x8001: a negative good, its setting found 0x7fff before");
    Wr<u16>(BA(21, 0x12), 4);
    // Type 0x3d with its other building out of the array (+0x38 = 4000): read where the original reads.
    Wr<s16>(BA(60, 0x10), 0x3d);
    Wr<s16>(BA(60, 0x38), 4000);
    Case(kGet, 60, 0, 0, 0xffffffffu, "type 0x3d whose other building is 4000: its +0x40 there is 0");
    // The same, with the record past the array holding workers 1 and cost 100 (100 * 100 / 1 per cent), and good 1
    // set to be fetched below what is wanted (the fake stock of (60, 1) is 501): fetched.
    Wr<s16>(BA(4000, 0x40), 1);
    Wr<s32>(kLitCostTable + 5 * 4, 100);
    Wr<u8>(SettingAt(0, 1), 2);
    Wr<s16>(kLitWanted + 1 * 2, 600);
    Case(kGet, 60, 1, 0, 0, "type 0x3d whose other building is 4000: read past the array, as the original");
    Wr<s16>(BA(4000, 0x40), 0);
    Wr<u8>(SettingAt(0, 1), 0);
    Case(kResetCounters, 0, 0, 0, 0, "the two counters");
    Case(kResetPair, 0, 0, 0, 0, "the pair");
    Case(kResetScratch, 0, 0, 0, 0, "the four scratch values");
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
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitValue, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(kLitAmount, reinterpret_cast<const void *>(&FakeAmount));
    WriteJump(kLitFood, reinterpret_cast<const void *>(&FakeFood));
    WriteJump(kLitStall, reinterpret_cast<const void *>(&FakeStall));
    WriteJump(kLitScience, reinterpret_cast<const void *>(&FakeScience));
    Tables();

    // The registrations, as the disassembly gives them.
    struct R {
        const char *name;
        DWORD address;
        BYTE bytes[8];
        int args;
        ri::Kind kind;
        int marks;
    };
    const R regs[kFnCount] = {
        {"building_pair_road_access_tile", 0x4a4780, {0xa1, 0x08, 0x74, 0x5f, 0x00, 0x56, 0x8b, 0x74}, 3, ri::Kind::kStateful, 2},
        {"building_pair_has_road_access", 0x4a3c90, {0x8b, 0x44, 0x24, 0x0c, 0x53, 0x8b, 0x5c, 0x24}, 3, ri::Kind::kStateful, 2},
        {"workshop_progress_full", 0x4855d0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, ri::Kind::kPure, 0},
        {"workshop_start_next_batch", 0x485610, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, ri::Kind::kStateful, 6},
        {"workshop_needs_material", 0x485310, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, 1, ri::Kind::kPure, 9},
        {"figure_count_of_building", 0x48ced0, {0x8b, 0x54, 0x24, 0x08, 0x53, 0x56, 0x8b, 0x74}, 2, ri::Kind::kPure, 0},
        {"building_check_figure", 0x48cf10, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04}, 3, ri::Kind::kStateful, 0},
        {"count_nonzero_pair", 0x48a120, {0x8b, 0x4c, 0x24, 0x04, 0x33, 0xc0, 0x85, 0xc9}, 2, ri::Kind::kPure, 0},
        {"storage_pick_good_to_get", 0x48a580, {0x83, 0xec, 0x08, 0x53, 0x8b, 0x5c, 0x24, 0x10}, 2, ri::Kind::kStateful, 65},
        {"storage_pick_good_to_empty", 0x48aeb0, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8d}, 2, ri::Kind::kStateful, 20},
        {"agora_good_setting", 0x40cd60, {0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x08}, 2, ri::Kind::kStateful, 8},
        {"agora_stalls_stock", 0x40c7d0, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x33, 0xd2, 0x89}, 2, ri::Kind::kStateful, 22},
        {"agora_stalls_cost_sum", 0x40c8c0, {0x8b, 0x4c, 0x24, 0x04, 0x57, 0x33, 0xff, 0x8d}, 1, ri::Kind::kStateful, 6},
        {"house_consume_goods", 0x484c50, {0x8b, 0x4c, 0x24, 0x04, 0x55, 0x56, 0x8d, 0x04}, 1, ri::Kind::kStateful, 14},
        {"house_check_tile", 0x494d40, {0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x10, 0x57}, 1, ri::Kind::kStateful, 14},
        {"house_reset_day_counters", 0x484d10, {0x33, 0xc0, 0xa3, 0x80, 0xad, 0xfe, 0x00, 0xa3}, 0, ri::Kind::kStateful, 0},
        {"city_reset_pair_if_valid", 0x461520, {0x8b, 0x0d, 0x64, 0x6a, 0xfe, 0x00, 0x33, 0xc0}, 0, ri::Kind::kStateful, 2},
        {"day_reset_scratch", 0x4936a0, {0x33, 0xc0, 0xa3, 0x60, 0xea, 0x91, 0x00, 0xa3}, 0, ri::Kind::kStateful, 0},
        {"figure_count_type_57", 0x4df3c0, {0x32, 0xd2, 0x32, 0xc9, 0x88, 0x15, 0xb9, 0xb0}, 0, ri::Kind::kStateful, 10},
    };
    for (int f = 0; f < kFnCount; ++f) {
        if (!Present(f)) {
            continue;
        }
        const R &x = regs[f];
        const ri::Replaced &r = Reg(f);
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, %s, the whole eax, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.kind == ri::Kind::kPure ? "pure" : "stateful", x.marks);
        Check(std::strcmp(r.name, x.name) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == ri::Conv::kCdecl && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == 0xffffffffu && r.branches.count == x.marks,
              line);
    }
    // core/reimpl refuses a pure registration that calls an original run in both sides (Twice): every one with such
    // a callee must be stateful, and the four queries declare the one dword at 0x91ea0c.
    {
        bool ok = true;
        for (int f = 0; f < kFnCount; ++f) {
            if (!Present(f)) {
                continue;
            }
            const ri::Replaced &r = Reg(f);
            for (int k = 0; k < r.calls.count; ++k) {
                ok = ok && !(r.calls.list[k].kind == ri::CalleeKind::kTwice && r.impl.kind == ri::Kind::kPure);
            }
        }
        for (int f : {kEmpty, kSetting, kStock, kCostSum}) {
            const ri::Replaced &r = Reg(f);
            ok = ok && r.impl.writeCount == 1 && r.impl.writes[0].address == kLitGoodToGet && r.impl.writes[0].size == 4 &&
                 r.impl.writes[0].count == 1;
        }
        Check(ok, "registrations: no pure one calls an original twice; the four queries declare 0x91ea0c, 4 bytes");
    }
    Check(zr::kRoadAccessSite.address == kLitRoad && zr::kHouseModelValueSite.address == kLitValue &&
              zr::kGoodIsFoodSite.address == kLitFood && zr::kTypeIsStallSite.address == kLitStall &&
              zr::kScienceNamesSite.address == kLitScience && zr::kBuildingCostSite.address == kLitCost &&
              zr::kBuildingStorageAmount.address == kLitAmount,
          "sites: the road access 0x4a3b40, the house's value 0x433d80, the food test 0x57b190, the stall test 0x40aa20, "
          "science_names 0x4200f0, building_cost 0x433d50; replaced: building_storage_amount 0x48afa0");
    Check(zr::kFigures == kLitFigures && zr::kFigureSize == kLitFigureSize && zr::kBuildingGrid == kLitGrid &&
              zr::kMapWidth == kLitWidth && zr::kMapHeight == kLitHeight && zr::kMapFirstTile == kLitFirst &&
              zr::kMapRowSkip == kLitSkip && zr::kRoadAccessResult == kLitRoadResult &&
              zr::kStorageGoodToGet == kLitGoodToGet && zr::kHouseTileGone == kLitGone && zr::kHouseTileMoved == kLitMoved &&
              zr::kStorages + zr::kStorageGoodSetting == kLitSettings && zr::kStorages + zr::kStorageGoodWanted == kLitWanted,
          "constants: the implementation's addresses are the disassembly's");

    HandCases();

    const u32 figuresBefore = 0;
    static_cast<void>(figuresBefore);
    long compared = 0, wrong = 0;
    for (int state = 0; state < 12; ++state) {
        RandomState();
        const u32 figures = FigureSum();
        for (int f = 0; f < kFnCount; ++f) {
            const int n = (f == kTile || f == kFigureCount || f == kCount57) ? 25 : 60;
            for (int i = 0; i < n; ++i) {
                int a, b, c;
                RandomArguments(f, &a, &b, &c);
                ++compared;
                wrong += !Against(f, a, b, c, true, nullptr);
            }
        }
        if (FigureSum() != figures) {
            ++wrong;
            Check(false, "the figure array changed");
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model (result, callees' calls, memory, only "
                  "the declared bytes written), %ld wrong", compared, wrong);
    Check(wrong == 0, line);

    for (int f = 0; f < kFnCount; ++f) {
        if (!Present(f)) {
            continue;
        }
        const ri::Replaced &r = Reg(f);
        std::string unreached;
        for (int k = 0; k < r.branches.count; ++k) {
            if (g_marks[f].size() <= static_cast<std::size_t>(k) || g_marks[f][static_cast<std::size_t>(k)] == 0) {
                unreached += " " + std::to_string(k);
            }
        }
        std::snprintf(line, sizeof line, "%s: every one of the %d branch marks reached (unreached:%s)", r.name,
                      r.branches.count, unreached.empty() ? " none" : unreached.c_str());
        Check(unreached.empty(), line);
    }
    Check(!g_marksOutOfRange, "no branch mark out of range");
    std::printf("%s\n", g_failed ? "FAILED" : "all passed");
    return g_failed ? 1 : 0;
}
