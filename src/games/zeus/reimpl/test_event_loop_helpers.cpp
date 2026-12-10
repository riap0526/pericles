// Offline test of games/zeus/reimpl/event_loop_helpers: our helpers the event loop reaches against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range (core::site::g_imageShift) with
// fake callees (no game, no DLL). The test places its data at addresses it writes as literals (not the
// implementation's constants). Hand-written cases with the whole eax as a literal; random states against a model
// written a second way (by what each function means, not instruction by instruction, with plain divisions where the
// original multiplies by a reciprocal), with the callees' calls, their arguments and their order; after every call,
// every byte that changed in the watched ranges must be one the registration declares; every branch mark reached.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/event_loop_helpers.h"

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
using s8 = std::int8_t;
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
constexpr DWORD kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitHighest = 0x91ebf8;
constexpr DWORD kLitFigures = 0xdbd790, kLitFigureSize = 0x184; // figure * 0x184 + this is the figure's +0
constexpr DWORD kLitTile = 0xda2418, kLitAnswers = 0xda2470, kLitTerrain = 0xcce128, kLitGrid = 0xd26e98;
constexpr DWORD kLitDesirability = 0xc9b4e8, kLitMapFirst = 0xda2f80;
constexpr DWORD kLitFootprints = 0x5f1680, kLitFootprintXY = 0x5f1b38, kLitFoundX = 0xf13944, kLitFoundY = 0xf13940;
constexpr DWORD kLitSettings = 0x921502, kLitWanted = 0x92152c, kLitStorageSize = 0x10c, kLitStock = 0xfeb088;
constexpr DWORD kLitDivisor = 0xf27f34, kLitCounter = 0xef5800, kLitRecords = 0xdb7bd3;
constexpr DWORD kLitScratchNext = 0x8f9858, kLitScratch = 0x8f9860, kLitHeroes = 0xf0e4e8, kLitCities = 0x8fbac0;
constexpr DWORD kLitModelTable = 0x78b24c, kLitRatings = 0x5f00f0, kLitRatingValues = 0x91ea70;
// The callees (their code in the copy is a jump to the fakes below).
constexpr DWORD kLitValue = 0x433d80, kLitHaveFlags = 0x4a1ff0, kLitCount = 0x4a6ca0;
constexpr DWORD kLitLowest = 0x432850, kLitBelow = 0x4328d0, kLitConst25 = 0x4e5ef0;

// The copy of the game's range: from the image's base to past the city's data, and past the figure 0x10000 (a number
// whose low word is 0) and the figure and path tables moved by kMovedShift (the case of moved tables).
constexpr DWORD kLow = 0x400000, kHigh = 0x2800000, kSize = kHigh - kLow;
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
DWORD BA(int building, DWORD field)
{
    return kLitBuildings + static_cast<u32>(building) * kLitBuildingSize + field;
}
DWORD FA(int figure, DWORD field)
{
    return kLitFigures + static_cast<u32>(figure) * kLitFigureSize + field;
}
// The eight neighbours, in the order of the answers.
const int kNeighbor[8] = {-228, -227, 1, 229, 228, 227, -1, -229};
u32 Terrain(s32 tile)
{
    return Rd<u32>(kLitTerrain + static_cast<u32>(tile) * 4u);
}

// --- the callees

struct Call {
    char who;
    int a, b;
    bool operator==(const Call &o) const
    {
        return who == o.who && a == o.a && b == o.b;
    }
};
std::vector<Call> g_calls;

int __cdecl FakeValue(int level, int column)
{
    g_calls.push_back({'v', level, column});
    return Rd<s32>(kLitModelTable + static_cast<u32>(column + level * 21) * 4u);
}
// Our own callees, as the model has them (so that the caller's marks are its own).
int ModelHaveFlags(int mask)
{
    const s32 tile = Rd<s32>(kLitTile);
    u32 last = 0;
    for (int k = 0; k < 8; ++k) {
        last = (Terrain(tile + kNeighbor[k]) & static_cast<u32>(mask)) != 0 ? 1u : 0u;
        Wr<u32>(kLitAnswers + static_cast<DWORD>(k) * 4, last);
    }
    return static_cast<int>(last);
}
int ModelCount()
{
    int n = 0;
    for (int k = 0; k < 8; ++k) {
        n += Rd<u32>(kLitAnswers + static_cast<DWORD>(k) * 4) != 0;
    }
    return n;
}
int __cdecl FakeHaveFlags(int mask)
{
    g_calls.push_back({'h', mask, 0});
    return ModelHaveFlags(mask);
}
int __cdecl FakeCount()
{
    g_calls.push_back({'n', 0, 0});
    return ModelCount();
}
// The threshold a rating's value falls under: the record's values at + 4 .. + 0x1c below its thresholds.
s32 RatingPick(DWORD values, DWORD thresholds, s32 v, bool fromBelow)
{
    // fromBelow: the second function's fixed thresholds 0, 20, 40, 60, 80, 100.
    if (fromBelow) {
        const s32 limits[6] = {1, 0x14, 0x28, 0x3c, 0x50, 0x64};
        for (int k = 0; k < 6; ++k) {
            if (v < limits[k]) {
                return Rd<s32>(values + static_cast<DWORD>(k) * 4);
            }
        }
        return Rd<s32>(values + 0x18);
    }
    if (v <= Rd<s32>(thresholds)) {
        return Rd<s32>(values);
    }
    for (int k = 1; k < 6; ++k) {
        if (v < Rd<s32>(thresholds + static_cast<DWORD>(k) * 4)) {
            return Rd<s32>(values + static_cast<DWORD>(k) * 4);
        }
    }
    return Rd<s32>(values + 0x18);
}
int ModelLowest()
{
    s32 lowest = 100;
    for (int r = 0; r < 7; ++r) {
        const DWORD at = kLitRatings + static_cast<DWORD>(r) * 0x38;
        const s32 v = Rd<s32>(kLitRatingValues + Rd<u32>(at - 0x20) * 4u);
        const s32 pick = RatingPick(at - 0x1c, at, v, false);
        if (pick < lowest) {
            lowest = pick;
            Wr<u32>(0x7818a8, static_cast<u32>(r));
        }
    }
    Wr<s32>(0x5f00c8, lowest);
    return static_cast<int>(kLitRatings + 7 * 0x38);
}
int ModelBelow()
{
    const s32 lowest = Rd<s32>(0x5f00c8);
    u32 count = 0;
    s32 last = 0;
    for (int r = 0; r < 7; ++r) {
        const DWORD at = 0x5f00d4 + static_cast<DWORD>(r) * 0x38;
        const s32 v = Rd<s32>(kLitRatingValues + Rd<u32>(at - 4) * 4u);
        last = static_cast<s32>(static_cast<u32>(RatingPick(at, 0, v, true)) + 30u);
        count += last < lowest ? 5u : 0u;
    }
    Wr<u32>(0x7818a4, count);
    return last;
}
int __cdecl FakeLowest()
{
    g_calls.push_back({'l', 0, 0});
    return ModelLowest();
}
int __cdecl FakeBelow()
{
    g_calls.push_back({'b', 0, 0});
    return ModelBelow();
}
int __cdecl FakeConst25()
{
    g_calls.push_back({'c', 0, 0});
    return 25;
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
    kHaveFlags,
    kMatchFlags,
    kMark83,
    kCount,
    kFootprint,
    kInside,
    kDesirability,
    kTake,
    kReturn,
    kFind,
    kCycle,
    kRecordFlag,
    kLink,
    kTargetable,
    kHero,
    kScratch,
    kCity,
    kTax,
    kYear,
    kTotals,
    kCap,
    kLowest,
    kBelow,
    kRating,
    kBump,
    kConst,
    kPercent,
    kIs33,
    kType33,
    kRemap,
    kFnCount,
};
const ri::Replaced &Reg(int f)
{
    static const ri::Replaced *const all[kFnCount] = {
        &zr::kTileNeighborsHaveFlags, &zr::kTileNeighborsMatchFlags, &zr::kTileNeighborsMarkBuilding83,
        &zr::kTileNeighborsCount,     &zr::kFootprintTileWithFlaggedNeighbors, &zr::kMapPointInside,
        &zr::kDesirabilityClass,      &zr::kStorageTakeFromPool,    &zr::kStorageReturnToPool,
        &zr::kBuildingFind3c3eByLink, &zr::kFigureTakeCycleSlot,    &zr::kFigureRecordFlag,
        &zr::kFigureLinkTarget,       &zr::kFigureIsTargetable,     &zr::kHeroIsPresent,
        &zr::kFigureTakeScratchRecord, &zr::kCityFindByKey,         &zr::kFinanceTaxEstimate,
        &zr::kFinanceYearEstimate,    &zr::kFinanceTotals,          &zr::kFinanceCapAt7,
        &zr::kRatingLowest,           &zr::kRatingCountBelow,       &zr::kRatingUpdate,
        &zr::kCountersBumpPair,       &zr::kConst25,                &zr::kPercent25OfPopulation,
        &zr::kTypeIs33,               &zr::kTypeIs33Or3b,           &zr::kImageGroupRemap};
    return *all[f];
}
int Ours(int f, int a, int b, int c)
{
    switch (f) {
    case kHaveFlags: return zr::TileNeighborsHaveFlags(a);
    case kMatchFlags: return zr::TileNeighborsMatchFlags(a, b);
    case kMark83: return zr::TileNeighborsMarkBuilding83();
    case kCount: return zr::TileNeighborsCount();
    case kFootprint: return zr::FootprintTileWithFlaggedNeighbors(a, b, c);
    case kInside: return zr::MapPointInside(a, b);
    case kDesirability: return zr::DesirabilityClass(a);
    case kTake: return zr::StorageTakeFromPool(a, b, 1, c); // the third argument is never read
    case kReturn: return zr::StorageReturnToPool(a, b, c);
    case kFind: return zr::BuildingFind3c3eByLink(a);
    case kCycle: return zr::FigureTakeCycleSlot(a, b);
    case kRecordFlag: return zr::FigureRecordFlag(a);
    case kLink: return zr::FigureLinkTarget(a, b);
    case kTargetable: return zr::FigureIsTargetable(a);
    case kHero: return zr::HeroIsPresent(a);
    case kScratch: return zr::FigureTakeScratchRecord(a);
    case kCity: return zr::CityFindByKey(a);
    case kTax: return zr::FinanceTaxEstimate();
    case kYear: return zr::FinanceYearEstimate();
    case kTotals: return zr::FinanceTotals();
    case kCap: return zr::FinanceCapAt7();
    case kLowest: return zr::RatingLowest();
    case kBelow: return zr::RatingCountBelow();
    case kRating: return zr::RatingUpdate();
    case kBump: return zr::CountersBumpPair();
    case kConst: return zr::Const25();
    case kPercent: return zr::Percent25OfPopulation();
    case kIs33: return zr::TypeIs33(a);
    case kType33: return zr::TypeIs33Or3b(a);
    default: return zr::ImageGroupRemap(a, b);
    }
}

// --- the model, written a second way

u32 Al(u32 eax, bool v)
{
    return (eax & 0xffffff00u) | (v ? 1u : 0u);
}
int Model(int f, int a, int b, int c)
{
    switch (f) {
    case kHaveFlags:
        return ModelHaveFlags(a);
    case kMatchFlags: {
        // The original reads one tile ahead of the answer it writes (two at the end): the terrain of tiles 0 .. k+1
        // is read before answer k is written, and of all eight before answer 5.
        const s32 tile = Rd<s32>(kLitTile);
        u32 seen[8] = {};
        seen[0] = Terrain(tile + kNeighbor[0]);
        seen[1] = Terrain(tile + kNeighbor[1]);
        for (int k = 0; k < 8; ++k) {
            if (k >= 1 && k <= 4) {
                seen[k + 1] = Terrain(tile + kNeighbor[k + 1]);
            }
            if (k == 5) {
                seen[6] = Terrain(tile + kNeighbor[6]);
                seen[7] = Terrain(tile + kNeighbor[7]);
            }
            Wr<u32>(kLitAnswers + static_cast<DWORD>(k) * 4, (seen[k] & static_cast<u32>(a)) == static_cast<u32>(b) ? 1u : 0u);
        }
        return static_cast<int>(seen[7] & static_cast<u32>(a));
    }
    case kMark83: {
        const s32 tile = Rd<s32>(kLitTile);
        u32 eax = static_cast<u32>(tile);
        const struct {
            int offset, want, answer;
        } dirs[4] = {{-228, 1, 0}, {1, 2, 2}, {228, 1, 4}, {-1, 2, 6}};
        for (const auto &d : dirs) {
            if ((Terrain(tile + d.offset) & 0x8000u) == 0) {
                continue;
            }
            const s16 bld = Rd<s16>(kLitGrid + static_cast<u32>(tile + d.offset) * 2u);
            if (d.offset == -1) {
                eax = static_cast<u32>(bld) * kLitBuildingSize;
            }
            if (Rd<u16>(BA(bld, 0x10)) == 0x83 && Rd<u16>(BA(bld, 0x12)) == d.want) {
                Wr<u32>(kLitAnswers + static_cast<DWORD>(d.answer) * 4, 1);
            }
        }
        return static_cast<int>(eax);
    }
    case kCount:
        return ModelCount();
    case kFootprint: {
        const u32 first = Rd<u32>(kLitMapFirst) + static_cast<u32>(b) * 228u + static_cast<u32>(a);
        for (int i = 0; i < 24; ++i) {
            const DWORD listAt = kLitFootprints + static_cast<u32>(c) * 96u + static_cast<DWORD>(i) * 4;
            const u32 offset = Rd<u32>(listAt);
            if (offset == 0) {
                return 0;
            }
            const u32 t = offset + first;
            const u32 terrain = Rd<u32>(kLitTerrain + t * 4u);
            if ((terrain & 4u) == 0 || (terrain & 8u) != 0) {
                continue;
            }
            Wr<u32>(kLitTile, t);
            FakeHaveFlags(4);
            if (FakeCount() >= 8) {
                const DWORD at = kLitFootprintXY + (static_cast<u32>(c) * 24u + static_cast<u32>(i)) * 8u;
                Wr<u32>(kLitFoundX, Rd<u32>(at) + static_cast<u32>(a));
                Wr<u32>(kLitFoundY, Rd<u32>(at + 4) + static_cast<u32>(b));
                return 1;
            }
        }
        return 0;
    }
    case kInside: {
        const s32 ex = Rd<s32>(0xda2fa0), ey = Rd<s32>(0xda2fa4);
        const u32 sum = static_cast<u32>(a) + static_cast<u32>(b), diff = static_cast<u32>(a) - static_cast<u32>(b);
        if (a <= ex && b <= ey) {
            return static_cast<int>(Al(sum, static_cast<s32>(sum) >= static_cast<s32>(Rd<u32>(0xda2f90) + static_cast<u32>(ey))));
        }
        if (a <= ex) {
            return static_cast<int>(Al(diff, static_cast<s32>(diff) >= static_cast<s32>(static_cast<u32>(ex) - Rd<u32>(0xda2f9c))));
        }
        if (b <= ey) {
            return static_cast<int>(Al(diff, static_cast<s32>(diff) <= static_cast<s32>(Rd<u32>(0xda2f98) - static_cast<u32>(ey))));
        }
        return static_cast<int>(Al(sum, static_cast<s32>(sum) <= static_cast<s32>(Rd<u32>(0xda2f98) + static_cast<u32>(ey) + 1u)));
    }
    case kDesirability: {
        const s8 d = Rd<s8>(kLitDesirability + static_cast<u32>(a));
        return d < 0 ? 0 : d < 16 ? 1 : d < 30 ? 2 : 3;
    }
    case kTake: {
        if (a <= 0) {
            return 1;
        }
        if (Rd<u16>(BA(a, 0x10)) != 0x39 || b < 1 || b > 8) {
            return 0;
        }
        const s16 pool = Rd<s16>(BA(a, 0x56));
        if (pool <= 0) {
            return 0;
        }
        const u32 record = Rd<u8>(BA(a, 0xd1));
        const u8 setting = Rd<u8>(kLitSettings + record * kLitStorageSize + static_cast<u32>(b));
        const DWORD goodAt = BA(a, 0x56 + static_cast<DWORD>(b) * 2);
        const s16 wanted = Rd<s16>(kLitWanted + record * kLitStorageSize + static_cast<u32>(b) * 2u);
        const s16 have = Rd<s16>(goodAt);
        if (setting == 1 || ((setting == 0 || setting == 2) && wanted <= have)) {
            return 0;
        }
        const s32 space = wanted - have;
        s32 moved = space;
        if (pool <= c) {
            moved = space < pool ? space : pool;
        }
        else if (space >= c) {
            moved = c;
        }
        Wr<u16>(goodAt, static_cast<u16>(have + moved));
        Wr<u16>(BA(a, 0x56), static_cast<u16>(Rd<u16>(BA(a, 0x56)) - static_cast<u16>(moved)));
        return moved;
    }
    case kReturn: {
        if (c <= 0) {
            return 0;
        }
        const DWORD goodAt = BA(a, 0x56 + static_cast<DWORD>(b) * 2), stockAt = kLitStock + static_cast<u32>(b) * 4u;
        const s16 have = Rd<s16>(goodAt);
        const s32 moved = have <= c ? have : c;
        Wr<u32>(stockAt, Rd<u32>(stockAt) - static_cast<u32>(moved));
        // Good 0 is the pool itself: the order of the two word writes decides what stays (all moved: the pool
        // first, then the good cleared; a part: the good first, then the pool).
        if (have <= c) {
            Wr<u16>(BA(a, 0x56), static_cast<u16>(Rd<u16>(BA(a, 0x56)) + static_cast<u16>(moved)));
            Wr<u16>(goodAt, 0);
        }
        else {
            Wr<u16>(goodAt, static_cast<u16>(have - moved));
            Wr<u16>(BA(a, 0x56), static_cast<u16>(Rd<u16>(BA(a, 0x56)) + static_cast<u16>(moved)));
        }
        return have <= c ? c - have : 0;
    }
    case kFind:
        for (int i = 1; i <= Rd<s32>(kLitHighest); ++i) {
            const u8 state = Rd<u8>(BA(i, 0));
            const u16 type = Rd<u16>(BA(i, 0x10));
            if ((state == 1 || state == 3) && (type == 0x3c || type == 0x3e) && Rd<s16>(BA(i, 0x12)) == a) {
                return i;
            }
        }
        return 0;
    case kCycle: {
        const s32 divisor = Rd<s32>(kLitDivisor + static_cast<u32>(b) * 8u);
        const DWORD counterAt = kLitCounter + static_cast<u32>(b) * 4u;
        const s32 counter = Rd<s32>(counterAt);
        Wr<u16>(FA(a, 0x68), static_cast<u16>(divisor != 0 ? counter % divisor : 0));
        Wr<u32>(counterAt, static_cast<u32>(counter) + 1u);
        return static_cast<int>(static_cast<u32>(counter) + 1u);
    }
    case kRecordFlag: {
        const u32 rec = static_cast<u32>(a) * kLitFigureSize;
        if (Rd<u8>(FA(a, 0x30)) == 3) {
            return static_cast<int>(Al(rec, false));
        }
        const s32 record = Rd<s16>(FA(a, 0x58));
        return static_cast<int>(Al(static_cast<u32>(record), Rd<u8>(kLitRecords + static_cast<u32>(record) * 0x9cu) != 0));
    }
    case kLink:
        if (a <= 0) {
            return a;
        }
        Wr<u16>(FA(a, 0x7a), static_cast<u16>(b));
        if (b == 0) {
            return 0;
        }
        Wr<u32>(FA(b, 0x104), Rd<u32>(FA(b, 0x104)) | 2u);
        return static_cast<int>(FA(b, 0x104));
    case kTargetable: {
        const u8 state = Rd<u8>(FA(a, 0x30));
        const bool no = (Rd<u32>(FA(a, 0x104)) & 0x2010u) != 0 || state == 0x3c || state == 0x3d || state == 0x3e ||
                        state == 0xa || state == 0xb || state == 0x49;
        return static_cast<int>(Al(static_cast<u32>(a) * kLitFigureSize, !no));
    }
    case kHero: {
        const s32 figure = Rd<s32>(kLitHeroes + static_cast<u32>(a) * 0x1cu);
        if (figure == 0) {
            return static_cast<int>(Al(static_cast<u32>(a) * 7u, false));
        }
        const u32 rec = static_cast<u32>(figure) * kLitFigureSize;
        const bool yes = Rd<u8>(FA(figure, 2)) == 0x45 && Rd<u8>(FA(figure, 3)) == static_cast<u32>(a) &&
                         Rd<u8>(FA(figure, 6)) == 1;
        return static_cast<int>(Al(rec, yes));
    }
    case kScratch: {
        const u32 next = Rd<u32>(kLitScratchNext);
        Wr<u8>(FA(a, 0x77), static_cast<u8>(next));
        std::memset(Mem(kLitScratch + next * 0x58u), 0, 0x58);
        Wr<u32>(kLitScratchNext, static_cast<s32>(next + 1u) < 100 ? next + 1u : 0u);
        return 0;
    }
    case kCity:
        for (int i = 0; i < 22; ++i) {
            const DWORD at = kLitCities + static_cast<DWORD>(i) * 0x23c;
            if (Rd<u8>(at) != 0 && static_cast<u32>(Rd<u8>(at + 4)) == static_cast<u32>(a)) {
                return i;
            }
        }
        return 0;
    case kTax: {
        u32 low = 0, high = 0;
        for (int i = 1; i <= Rd<s32>(kLitHighest); ++i) {
            if (Rd<u8>(BA(i, 0)) != 1 || Rd<u8>(BA(i, 5)) == 0) {
                continue;
            }
            const s16 level = Rd<s16>(BA(i, 0x12));
            const u32 v = static_cast<u32>(FakeValue(level, 0x12));
            if (Rd<u8>(BA(i, 0x4e)) == 0) {
                continue;
            }
            (level >= 9 ? high : low) += static_cast<u32>(static_cast<s32>(Rd<s16>(BA(i, 0x1c)))) * v;
        }
        const u32 base = Rd<u32>(0xfe9694) + Rd<u32>(0xfe9698);
        const u32 rate = Rd<u32>(0xfe6a60);
        const s32 diff = Rd<s32>(0x5f7f1c + Rd<u32>(0xf2a988) * 4u);
        const s32 h = static_cast<s32>(static_cast<u32>(static_cast<s32>(rate * high) / 100) * static_cast<u32>(diff)) / 100;
        const s32 l = static_cast<s32>(static_cast<u32>(static_cast<s32>(rate * low) / 100) * static_cast<u32>(diff)) / 100;
        const u32 year = (static_cast<u32>(h) + static_cast<u32>(l)) * (12u - Rd<u32>(0x91ec08)) + base;
        Wr<u32>(0xfe96ac, low);
        Wr<u32>(0xfe96b4, high);
        Wr<u32>(0xfe96a4, base);
        Wr<u32>(0xfeb03c, year);
        return static_cast<int>(year);
    }
    case kYear: {
        const s32 tenth = static_cast<s32>(Rd<u32>(0xfe9660) * Rd<u32>(0xfe964c)) / 10;
        const u32 months = 12u - Rd<u32>(0x91ec08);
        Wr<u32>(0xfe9670, Rd<u32>(0xfe966c));
        Wr<u32>(0xfeb0f0, static_cast<u32>(tenth / 12) * months + Rd<u32>(0xfe966c));
        return static_cast<int>(months);
    }
    case kTotals: {
        u32 income = 0, expenses = 0;
        for (DWORD at : {0xfeb500u, 0xfe968cu, 0xfeb200u, 0xfeaeb0u, 0xfe96a4u, 0xfe96bcu}) {
            income += Rd<u32>(at);
        }
        for (DWORD at : {0xfeaf38u, 0xfeb1a8u, 0xfe96e4u, 0xfe9670u, 0xfe96c4u}) {
            expenses += Rd<u32>(at);
        }
        Wr<u32>(0xfe9708, income);
        Wr<u32>(0xfe9710, expenses);
        Wr<u32>(0xfe9714, Rd<u32>(0xfe9704) - Rd<u32>(0xfe970c));
        Wr<u32>(0xfe9718, income - expenses);
        Wr<u32>(0xfe9720, Rd<u32>(0xfe971c) + income - expenses);
        return static_cast<int>(income - expenses);
    }
    case kCap: {
        const s32 v = Rd<s32>(0xfeaf90);
        Wr<s32>(0xfeae68, v > 6 ? 7 : v);
        return v;
    }
    case kLowest:
        return ModelLowest();
    case kBelow:
        return ModelBelow();
    case kRating:
        FakeLowest();
        return FakeBelow();
    case kBump:
        Wr<u32>(0x666808, Rd<u32>(0x666808) + 1u);
        Wr<u32>(0x66680c, Rd<u32>(0x66680c) + 1u);
        return static_cast<int>(Rd<u32>(0x66680c));
    case kConst:
        return 25;
    case kPercent:
        return static_cast<s32>(Rd<u32>(0xfe6a7c) * static_cast<u32>(FakeConst25())) / 100;
    case kIs33:
        return static_cast<int>(Al(static_cast<u32>(a), a == 0x33));
    case kType33:
        return static_cast<int>(Al(static_cast<u32>(a), a == 0x33 || a == 0x3b));
    default:
        return b == 10 ? 0x2c : b == 6 ? 0x2a : b == 12 ? 0x2d : b == 8 ? 0x2b : b;
    }
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    DWORD low, size;
};
const Range kWatched[] = {
    {0x5f0000, 0x2000},                       // the ratings' lowest value, the footprint tables
    {0x666000, 0x1000},                       // the two counters
    {0x781000, 0x1000},                       // the ratings' index and count
    {0x8f9000, 0x6000},                       // the scratch records, the cities
    {kLitBuildings, 4000 * kLitBuildingSize}, // the buildings
    {0xda2000, 0x1000},                       // the current tile, the answers, the map's numbers
    {kLitFigures, 2000 * kLitFigureSize},     // the figures
    {0xef5000, 0x1000},                       // the counters by kind
    {0xf13000, 0x1000},                       // the tile found
    {0xfe6000, 0x6000},                       // the city's data
};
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

std::vector<long> g_marks[kFnCount];
bool g_marksOutOfRange = false;

struct Outcome {
    int result;
    std::vector<Call> calls;
    std::vector<u8> after;
};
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
bool Against(int f, int a, int b, int c, bool inDomain, const char *what)
{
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
void Case(int f, int a, int b, int c, u32 eax, const char *what)
{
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

std::mt19937 g_rng(0x11e0u);
int Rnd(int lo, int hi)
{
    return static_cast<int>(lo + static_cast<int>(g_rng() % static_cast<u32>(hi - lo + 1)));
}
int Pick(std::initializer_list<int> v)
{
    return v.begin()[Rnd(0, static_cast<int>(v.size()) - 1)];
}

// The small map the states use: tiles of rows 1 .. 12, columns 1 .. 12 (offset 229 + row * 228 + column).
constexpr int kMapFirst = 229;
int TileAt(int x, int y)
{
    return kMapFirst + y * 228 + x;
}

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
    std::memset(Mem(kLitTerrain - 0x1000), 0, 228 * 30 * 4 + 0x2000);
    std::memset(Mem(kLitGrid - 0x1000), 0, 228 * 30 * 2 + 0x2000);
    std::memset(Mem(kLitDesirability), 0, 228 * 228);
    std::memset(Mem(0x921000), 0, 0xd000);
    std::memset(Mem(kLitModelTable), 0, 21 * 21 * 4);
    std::memset(Mem(0xdb7000), 0, 0x6000);
    std::memset(Mem(kLitDivisor), 0, 0x800);
    std::memset(Mem(kLitHeroes), 0, 0x100);
    std::memset(Mem(0x5f7f00), 0, 0x40);
    Wr<s32>(kLitMapFirst, kMapFirst);
}
// The footprint lists: sizes 0 .. 3, each a few offsets on the small map, then 0; their (x, y) pairs.
void Footprints()
{
    for (int size = 0; size < 4; ++size) {
        const int n = size == 3 ? 24 : 1 + size * 3; // size 3 fills the whole list (the loop ends by its count)
        for (int i = 0; i < 24; ++i) {
            const DWORD at = kLitFootprints + static_cast<DWORD>(size) * 96 + static_cast<DWORD>(i) * 4;
            Wr<s32>(at, i < n ? 1 + (i % 4) + (i / 4) * 228 : 0);
            const DWORD xy = kLitFootprintXY + static_cast<DWORD>(size * 24 + i) * 8;
            Wr<s32>(xy, 1 + i % 4);
            Wr<s32>(xy + 4, i / 4);
        }
    }
}
void RandomState()
{
    Clear();
    Footprints();
    const bool flat = Rnd(0, 2) == 0; // most tiles with bit 4: the footprint search finds one
    for (int y = 0; y < 18; ++y) {
        for (int x = 0; x < 18; ++x) {
            const int t = TileAt(x, y);
            u32 bits = 0;
            if (flat ? Rnd(0, 12) != 0 : Rnd(0, 1) != 0) {
                bits |= 4;
            }
            if (Rnd(0, 6) == 0) {
                bits |= 8;
            }
            if (Rnd(0, 2) == 0) {
                bits |= 0x8000;
            }
            bits |= static_cast<u32>(Rnd(0, 3)) << 20;
            Wr<u32>(kLitTerrain + static_cast<u32>(t) * 4u, bits);
            Wr<s16>(kLitGrid + static_cast<u32>(t) * 2u, static_cast<s16>(Rnd(0, 3) ? Rnd(1, 60) : 0));
            Wr<s8>(kLitDesirability + static_cast<u32>(t), static_cast<s8>(Pick({Rnd(-128, 127), -1, 0, 15, 16, 29, 30})));
        }
    }
    Wr<s32>(kLitTile, TileAt(Rnd(1, 16), Rnd(1, 16)));
    Wr<s32>(kLitHighest, Pick({Rnd(1, 80), 0, Rnd(-2, 3), 80}));
    for (int i = 0; i < 100; ++i) {
        Wr<u8>(BA(i, 0), static_cast<u8>(Pick({1, 1, 1, 3, 0, Rnd(0, 5)})));
        Wr<u8>(BA(i, 5), static_cast<u8>(Rnd(0, 4) ? 1 : 0));
        Wr<u16>(BA(i, 0x10), static_cast<u16>(Pick({0x83, 0x39, 0x3c, 0x3e, 0x83, Rnd(0, 0x90)})));
        Wr<s16>(BA(i, 0x12), static_cast<s16>(Pick({1, 2, Rnd(0, 20), Rnd(-3, 3), 9, 8})));
        Wr<s16>(BA(i, 0x1c), static_cast<s16>(Pick({Rnd(0, 60), Rnd(-5, 5)})));
        Wr<u8>(BA(i, 0x4e), static_cast<u8>(Rnd(0, 3) ? 1 : 0));
        Wr<s16>(BA(i, 0x56), static_cast<s16>(Pick({Rnd(1, 300), 0, Rnd(-5, 5), Rnd(-32768, 32767)})));
        for (int g = 1; g <= 8; ++g) {
            Wr<s16>(BA(i, 0x56 + static_cast<DWORD>(g) * 2), static_cast<s16>(Pick({0, Rnd(0, 400), Rnd(-30, 30), 32767})));
        }
        Wr<u8>(BA(i, 0xd1), static_cast<u8>(Rnd(0, 9)));
    }
    for (u32 r = 0; r < 10; ++r) {
        for (int g = 0; g <= 8; ++g) {
            Wr<u8>(kLitSettings + r * kLitStorageSize + static_cast<u32>(g), static_cast<u8>(Rnd(0, 4)));
            Wr<s16>(kLitWanted + r * kLitStorageSize + static_cast<u32>(g) * 2u,
                    static_cast<s16>(Pick({Rnd(0, 800), Rnd(-5, 5), 400})));
        }
    }
    for (int g = 0; g < 40; ++g) {
        Wr<u32>(kLitStock + static_cast<u32>(g) * 4u, static_cast<u32>(Rnd(0, 5000)));
    }
    for (int i = 0; i < 80; ++i) {
        Wr<u8>(FA(i, 2), static_cast<u8>(Pick({0x45, 0x45, Rnd(0, 255)})));
        Wr<u8>(FA(i, 3), static_cast<u8>(Rnd(0, 9)));
        Wr<u8>(FA(i, 6), static_cast<u8>(Pick({1, 1, 0, 2})));
        Wr<u8>(FA(i, 0x30), static_cast<u8>(Pick({3, 0x3c, 0x3d, 0x3e, 0xa, 0xb, 0x49, Rnd(0, 0x60), Rnd(0, 0x60)})));
        Wr<s16>(FA(i, 0x58), static_cast<s16>(Rnd(0, 20)));
        Wr<u32>(FA(i, 0x104), Pick({0, 0, 0x10, 0x2000, 2, Rnd(0, 0xffff)}));
    }
    for (int r = 0; r < 21; ++r) {
        Wr<u8>(kLitRecords + static_cast<DWORD>(r) * 0x9c, static_cast<u8>(Rnd(0, 1)));
    }
    for (int k = 0; k < 30; ++k) {
        Wr<s32>(kLitDivisor + static_cast<DWORD>(k) * 8, Pick({0, Rnd(1, 9), -3, 7}));
        Wr<s32>(kLitCounter + static_cast<DWORD>(k) * 4, Pick({Rnd(0, 1000), Rnd(-50, 50)}));
    }
    Wr<u32>(kLitScratchNext, static_cast<u32>(Pick({Rnd(0, 99), 98, 99, 0})));
    for (int h = 0; h < 8; ++h) {
        Wr<s32>(kLitHeroes + static_cast<DWORD>(h) * 0x1c, Rnd(0, 2) ? Rnd(1, 79) : 0);
    }
    for (int i = 0; i < 22; ++i) {
        Wr<u8>(kLitCities + static_cast<DWORD>(i) * 0x23c, static_cast<u8>(Rnd(0, 3) ? 1 : 0));
        Wr<u8>(kLitCities + static_cast<DWORD>(i) * 0x23c + 4, static_cast<u8>(Rnd(0, 30)));
    }
    for (int i = 0; i < 21 * 21; ++i) {
        Wr<s32>(kLitModelTable + static_cast<DWORD>(i) * 4, Rnd(0, 3) ? Rnd(0, 30) : Rnd(-100000, 100000));
    }
    // The city's numbers: everything the finance functions read.
    for (DWORD at = 0xfe6a58; at < 0xfeb548; at += 4) {
        Wr<s32>(at, Rnd(0, 4) ? Rnd(-2000, 20000) : static_cast<s32>(g_rng()));
    }
    Wr<s32>(0xfe6a60, Pick({Rnd(0, 25), 7, Rnd(-10, 300)}));
    Wr<s32>(0xfeaf90, Pick({Rnd(0, 10), 6, 7, Rnd(-5, 5)}));
    Wr<u32>(0xf2a988, static_cast<u32>(Rnd(0, 4)));
    for (int d = 0; d < 5; ++d) {
        Wr<s32>(0x5f7f1c + static_cast<DWORD>(d) * 4, Pick({50, 75, 100, 125, 150, Rnd(0, 300)}));
    }
    Wr<s32>(0x91ec08, Rnd(0, 11));
    // The ratings: seven records of 0x38 bytes, their index at -0x20 (from the lowest's loop) and the values.
    for (int r = 0; r < 7; ++r) {
        const DWORD at = kLitRatings + static_cast<DWORD>(r) * 0x38;
        Wr<s32>(at - 0x20, Rnd(0, 9));
        for (int k = 0; k < 7; ++k) {
            Wr<s32>(at - 0x1c + static_cast<DWORD>(k) * 4, Rnd(0, 3) ? Rnd(0, 100) : Rnd(-50, 200));
        }
        int t = Rnd(-10, 20);
        for (int k = 0; k < 6; ++k) {
            Wr<s32>(at + static_cast<DWORD>(k) * 4, t);
            t += Rnd(0, 25);
        }
    }
    for (int i = 0; i < 10; ++i) {
        Wr<s32>(kLitRatingValues + static_cast<DWORD>(i) * 4, Pick({Rnd(-5, 120), 0, 20, 40, 60, 80, 100}));
    }
    Wr<s32>(0x5f00c8, Rnd(0, 120));
    Wr<s32>(0xda2f90, Rnd(100, 250));
    Wr<s32>(0xda2f98, Rnd(100, 250));
    Wr<s32>(0xda2f9c, Rnd(50, 150));
    Wr<s32>(0xda2fa0, Rnd(50, 150));
    Wr<s32>(0xda2fa4, Rnd(50, 150));
}
void RandomArguments(int f, int *a, int *b, int *c)
{
    *a = *b = *c = 0;
    switch (f) {
    case kHaveFlags:
        *a = Pick({4, 8, 0x8000, 0xc, Rnd(0, 0xffff), static_cast<int>(g_rng())});
        break;
    case kMatchFlags:
        *a = Pick({4, 0xc, 0x8004, Rnd(0, 0xffff)});
        *b = Pick({0, 4, 8, *a, Rnd(0, 0xffff)});
        break;
    case kFootprint:
        *a = Rnd(0, 6);
        *b = Rnd(0, 6);
        *c = Rnd(0, 3);
        break;
    case kInside:
        *a = Pick({Rnd(-5, 260), Rnd(0, 230)});
        *b = Pick({Rnd(-5, 260), Rnd(0, 230)});
        break;
    case kDesirability:
        *a = TileAt(Rnd(0, 17), Rnd(0, 17));
        break;
    case kTake:
        *a = Pick({Rnd(1, 99), Rnd(-2, 0), Rnd(1, 99)});
        *b = Pick({Rnd(1, 8), Rnd(-1, 9)});
        *c = Pick({Rnd(1, 400), Rnd(-2, 2), Rnd(1, 40)});
        break;
    case kReturn:
        *a = Rnd(0, 99);
        *b = Pick({Rnd(1, 8), Rnd(0, 39)});
        *c = Pick({Rnd(1, 400), Rnd(-2, 2), Rnd(1, 40)});
        break;
    case kFind:
        *a = Pick({1, 2, Rnd(0, 20), Rnd(-3, 3), 9});
        break;
    case kCycle:
        *a = Rnd(0, 79);
        *b = Rnd(0, 29);
        break;
    case kRecordFlag:
    case kTargetable:
        *a = Rnd(0, 79);
        break;
    case kLink:
        *a = Pick({Rnd(1, 79), Rnd(-2, 0)});
        *b = Pick({Rnd(1, 79), 0});
        break;
    case kHero:
        *a = Rnd(0, 7);
        break;
    case kScratch:
        *a = Rnd(0, 79);
        break;
    case kCity:
        *a = Pick({Rnd(0, 30), Rnd(-2, 300)});
        break;
    case kIs33:
    case kType33:
        *a = Pick({0x33, 0x3b, Rnd(0, 0x60), Rnd(-2, 300), static_cast<int>(g_rng())});
        break;
    case kRemap:
        *a = Rnd(0, 3);
        *b = Pick({10, 6, 12, 8, Rnd(-2, 20), static_cast<int>(g_rng())});
        break;
    default:
        break;
    }
}

// Before each random call of a function without arguments that reads a part of the state, that part made again (in
// the watched ranges, so the comparison puts it back like the rest).
void Prepare(int f)
{
    if (f == kMark83 || f == kCount) {
        const int t = TileAt(Rnd(1, 16), Rnd(1, 16));
        Wr<s32>(kLitTile, t);
        const int offsets[4] = {-228, 1, 228, -1};
        for (int k = 0; k < 4; ++k) {
            const int n = t + offsets[k];
            u32 bits = Rd<u32>(kLitTerrain + static_cast<u32>(n) * 4u) & ~0x8000u;
            bits |= Rnd(0, 2) ? 0x8000u : 0u;
            Wr<u32>(kLitTerrain + static_cast<u32>(n) * 4u, bits);
            const int b = Rnd(0, 9) ? Rnd(61, 99) : Rnd(-30, -1); // a word of 0x8000 .. 0xffff: a negative building
            Wr<s16>(kLitGrid + static_cast<u32>(n) * 2u, static_cast<s16>(b));
            Wr<u16>(BA(b, 0x10), static_cast<u16>(Rnd(0, 2) ? 0x83 : Rnd(0, 0x90)));
            Wr<u16>(BA(b, 0x12), static_cast<u16>(Pick({1, 2, 1, 2, 0, 3})));
        }
        for (int k = 0; k < 8; ++k) {
            Wr<u32>(kLitAnswers + static_cast<DWORD>(k) * 4, static_cast<u32>(Rnd(0, 1) ? 0 : Rnd(1, 3)));
        }
    }
    if (f == kLowest || f == kBelow || f == kRating) {
        for (int i = 0; i < 10; ++i) {
            Wr<s32>(kLitRatingValues + static_cast<DWORD>(i) * 4, Pick({Rnd(-5, 120), 0, 20, 40, 60, 80, 100}));
        }
        Wr<s32>(0x5f00c8, Rnd(0, 120));
    }
    if (f == kCap) {
        Wr<s32>(0xfeaf90, Pick({Rnd(0, 10), 6, 7, Rnd(-5, 5)}));
    }
}

void HandCases()
{
    Clear();
    Footprints();
    // The neighbours of tile (5, 5): north has bit 4, west 4 and 8, north-west 8.
    const int t = TileAt(5, 5);
    Wr<s32>(kLitTile, t);
    Wr<u32>(kLitTerrain + static_cast<u32>(t - 228) * 4u, 4);
    Wr<u32>(kLitTerrain + static_cast<u32>(t - 1) * 4u, 0xc);
    Wr<u32>(kLitTerrain + static_cast<u32>(t - 229) * 4u, 8);
    Case(kHaveFlags, 4, 0, 0, 0, "bit 4: north and west; the north-west answer (0) in eax");
    Case(kHaveFlags, 8, 0, 0, 1, "bit 8: west and north-west; eax 1");
    Case(kMatchFlags, 0xc, 8, 0, 8, "terrain & 0xc == 8: north-west only; eax the north-west's terrain & 0xc");
    Case(kMatchFlags, 0xc, 0, 0, 8, "== 0: the six without bits; eax 8");
    // A tile far off the map whose north-east terrain lies on the north answer (217525 * 4 - 227 * 4 + 0xcce128 =
    // 0xda2470): the original reads it before it writes the north answer, so the old answer (0) is what it sees.
    {
        const std::vector<u8> before = Save();
        Wr<s32>(kLitTile, 217525);
        Wr<u32>(kLitAnswers, 0);
        Wr<u32>(0xda246c, 2); // the north tile's terrain: bit 0 clear
        Case(kMatchFlags, 1, 0, 0, 0, "tile 217525: the north-east terrain is the north answer, read before it is written");
        const Outcome o = RunOurs(kMatchFlags, 1, 0, 0);
        u32 ne;
        std::memcpy(&ne, o.after.data() + (0xda2474 - 0xda2000) + 0x2000 + 0x1000 + 0x1000 + 0x6000 +
                             4000 * kLitBuildingSize, 4);
        Load(before);
        Check(ne == 1, "tile 217525: the north-east answer is 1 (the old north answer 0 was read), as the original");
        Load(before);
    }
    // A type 0x83 building to the west, +0x12 = 2: marked; eax its record offset.
    Wr<u32>(kLitTerrain + static_cast<u32>(t - 1) * 4u, 0x8000);
    Wr<s16>(kLitGrid + static_cast<u32>(t - 1) * 2u, 7);
    Wr<u16>(BA(7, 0x10), 0x83);
    Wr<u16>(BA(7, 0x12), 2);
    Case(kMark83, 0, 0, 0, 7 * 0x118, "west: building 7 of type 0x83, +0x12 2: marked; eax 7 * 0x118");
    Wr<u16>(BA(7, 0x12), 1);
    Case(kMark83, 0, 0, 0, 7 * 0x118, "west: +0x12 1 is not the west's: not marked; eax still the record offset");
    Wr<u32>(kLitTerrain + static_cast<u32>(t - 1) * 4u, 0);
    Case(kMark83, 0, 0, 0, static_cast<u32>(t), "no terrain bit to the west: eax the current tile");
    for (int k = 0; k < 8; ++k) {
        Wr<u32>(kLitAnswers + static_cast<DWORD>(k) * 4, k % 3 == 0 ? 5u : 0u);
    }
    Case(kCount, 0, 0, 0, 3, "three answers not 0");
    // A footprint of size 1 whose first tile is bare and second has 4 everywhere around.
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            Wr<u32>(kLitTerrain + static_cast<u32>(TileAt(x, y)) * 4u, 4);
        }
    }
    Wr<u32>(kLitTerrain + static_cast<u32>(TileAt(3, 2) + 1) * 4u, 0);
    Case(kFootprint, 2, 2, 1, 1, "size 1: the second tile has bit 4 all around");
    Case(kFootprint, 2, 2, 0, 0, "size 0: its one tile has a neighbour without bit 4, and the list ends");
    Wr<u32>(kLitTerrain + static_cast<u32>(TileAt(2, 2) + 1) * 4u, 0xc);
    Case(kFootprint, 2, 2, 0, 0, "size 0: its tile has bit 8: none");
    // The map's diamond: edges A 200, B 200, C 100, X 100, Y 100.
    Wr<s32>(0xda2f90, 200);
    Wr<s32>(0xda2f98, 200);
    Wr<s32>(0xda2f9c, 100);
    Wr<s32>(0xda2fa0, 100);
    Wr<s32>(0xda2fa4, 100);
    Case(kInside, 100, 100, 0, 0, "x, y at the edges: 200 >= 300 is false; eax the sum 0xc8 with al 0");
    Case(kInside, 100, 120, 0, 0xffffff00u, "y beyond: -20 >= 0 is false; eax -20 with al 0");
    Case(kInside, 120, 50, 0, 1, "x beyond, y inside: 70 <= 100: al 1 replaces 0x46's low byte");
    Case(kInside, 120, 120, 0, 1, "both beyond: 240 <= 301: al 1 replaces 0xf0's low byte");
    Case(kInside, 0x150, 120, 0, 0x100, "both beyond: 456 > 301: al 0 over the sum 0x1c8");
    Wr<s8>(kLitDesirability + 100, -3);
    Wr<s8>(kLitDesirability + 101, 15);
    Wr<s8>(kLitDesirability + 102, 29);
    Wr<s8>(kLitDesirability + 103, 30);
    Case(kDesirability, 100, 0, 0, 0, "-3: class 0");
    Case(kDesirability, 101, 0, 0, 1, "15: class 1");
    Case(kDesirability, 102, 0, 0, 2, "29: class 2");
    Case(kDesirability, 103, 0, 0, 3, "30: class 3");
    // A storage building of type 0x39, record 2, pool 50; good 3 set to 3 (no limit), limit 40, has 10.
    Wr<u16>(BA(9, 0x10), 0x39);
    Wr<u8>(BA(9, 0xd1), 2);
    Wr<s16>(BA(9, 0x56), 50);
    Wr<s16>(BA(9, 0x5c), 10);
    Wr<u8>(kLitSettings + 2 * kLitStorageSize + 3, 3);
    Wr<s16>(kLitWanted + 2 * kLitStorageSize + 6, 40);
    Case(kTake, 9, 3, 20, 20, "pool 50 > 20, space 30 >= 20: 20 moved");
    Case(kTake, 9, 3, 45, 30, "pool 50 > 45, space 30 < 45: the space, 30");
    Case(kTake, 9, 3, 60, 30, "pool 50 <= 60: the less of the space and the pool, 30");
    Wr<u8>(kLitSettings + 2 * kLitStorageSize + 3, 1);
    Case(kTake, 9, 3, 20, 0, "setting 1: nothing");
    Wr<u8>(kLitSettings + 2 * kLitStorageSize + 3, 2);
    Wr<s16>(BA(9, 0x5c), 40);
    Case(kTake, 9, 3, 20, 0, "setting 2 and full: nothing");
    Case(kTake, 0, 3, 20, 1, "building 0: 1");
    Case(kTake, 9, 9, 20, 0, "good 9: nothing");
    Wr<u32>(kLitStock + 3 * 4, 500);
    Case(kReturn, 9, 3, 15, 0, "40 of good 3, 15 back: none left over");
    Case(kReturn, 9, 3, 55, 15, "40 of good 3, 55 asked: 15 left over");
    Case(kReturn, 9, 3, 0, 0, "nothing asked");
    // Building 4 of type 0x3c, state 3, +0x12 = 12.
    Wr<s32>(kLitHighest, 10);
    Wr<u8>(BA(4, 0), 3);
    Wr<u16>(BA(4, 0x10), 0x3c);
    Wr<s16>(BA(4, 0x12), 12);
    Case(kFind, 12, 0, 0, 4, "building 4 (type 0x3c, state 3)");
    Case(kFind, 13, 0, 0, 0, "none");
    Wr<s32>(kLitDivisor + 5 * 8, 7);
    Wr<s32>(kLitCounter + 5 * 4, 23);
    Case(kCycle, 11, 5, 0, 24, "23 mod 7 = 2 into +0x68; the counter 24");
    Wr<u8>(FA(11, 0x30), 3);
    Case(kRecordFlag, 11, 0, 0, (11u * 0x184u) & 0xffffff00u, "state 3: al 0 over the record offset");
    Wr<u8>(FA(11, 0x30), 4);
    Wr<s16>(FA(11, 0x58), 2);
    Wr<u8>(kLitRecords + 2 * 0x9c, 9);
    Case(kRecordFlag, 11, 0, 0, 1, "record 2's flag set: eax 2 with al 1");
    Case(kLink, 11, 12, 0, kLitFigures + 12 * 0x184 + 0x104, "figure 11 to 12: eax the address of 12's flags");
    Case(kLink, 0, 12, 0, 0, "figure 0: nothing");
    // Numbers past the generator's: negative, the array's last and past it, and 0x10000, whose word written is 0 while
    // the test of the whole number goes on to the flags. A number outside 0 .. 1999 writes outside the declared range,
    // as the original does: compared with the model, not with the declaration.
    for (const int other : {-1, -61, -62, 80, 1999, 2000, 3293, 3294, 0x10000}) {
        char what[80];
        std::snprintf(what, sizeof what, "figure 11 to %d: eax the address of its flags", other);
        const std::vector<u8> before = Save();
        const u32 eax = static_cast<u32>(RunOurs(kLink, 11, other, 0).result);
        Load(before);
        Check(eax == FA(other, 0x104), what);
        Against(kLink, 11, other, 0, other >= 0 && other < 2000, what);
    }
    Case(kLink, 12, 12, 0, FA(12, 0x104), "figure 12 to itself");
    Against(kLink, 2500, 12, 0, false, "figure 2500, past the array, to 12");
    // The tables moved: the word and the flags are written at the new place, and eax is the new address.
    {
        const std::vector<u8> keep = Save();
        Wr<u32>(FA(12, 0x104) + kMovedShift, 0x10);
        const u16 oldTarget = Rd<u16>(FA(11, 0x7a));
        const u32 oldFlags = Rd<u32>(FA(12, 0x104));
        PublishMove(true);
        const u32 eax = static_cast<u32>(zr::FigureLinkTarget(11, 12));
        PublishMove(false);
        char line[200];
        std::snprintf(line, sizeof line, "the tables moved: figure 11 to 12: eax 0x%08x (expected 0x%08x)",
                      static_cast<unsigned>(eax), static_cast<unsigned>(FA(12, 0x104) + kMovedShift));
        Check(eax == FA(12, 0x104) + kMovedShift && Rd<u16>(FA(11, 0x7a) + kMovedShift) == 12 &&
                  Rd<u32>(FA(12, 0x104) + kMovedShift) == 0x12 && Rd<u16>(FA(11, 0x7a)) == oldTarget &&
                  Rd<u32>(FA(12, 0x104)) == oldFlags,
              line);
        std::memset(Mem(kMovedLow + kMovedShift), 0, kMovedHigh - kMovedLow);
        Load(keep);
    }
    Wr<u8>(FA(12, 0x30), 0x49);
    Case(kTargetable, 12, 0, 0, (12u * 0x184u) & 0xffffff00u, "state 0x49: not");
    Wr<s32>(kLitHeroes + 3 * 0x1c, 12);
    Wr<u8>(FA(12, 2), 0x45);
    Wr<u8>(FA(12, 3), 3);
    Wr<u8>(FA(12, 6), 1);
    Case(kHero, 3, 0, 0, ((12u * 0x184u) & 0xffffff00u) | 1, "hero 3 is figure 12, present");
    Case(kHero, 4, 0, 0, 0, "hero 4 has no figure: al 0 over 4 * 7 (0x1c)");
    Wr<u32>(kLitScratchNext, 99);
    Case(kScratch, 11, 0, 0, 0, "the last record: the next wraps to 0");
    Wr<u8>(kLitCities + 5 * 0x23c, 1);
    Wr<u8>(kLitCities + 5 * 0x23c + 4, 17);
    Case(kCity, 17, 0, 0, 5, "city 5 has key 17");
    Case(kCity, 18, 0, 0, 0, "no city has key 18");
    Wr<s32>(0xfeaf90, 9);
    Case(kCap, 0, 0, 0, 9, "9 read, 7 written");
    Wr<u32>(0x66680c, 0xffffffffu);
    Case(kBump, 0, 0, 0, 0, "the second counter wraps to 0");
    Case(kConst, 0, 0, 0, 25, "25");
    Wr<s32>(0xfe6a7c, -10);
    Case(kPercent, 0, 0, 0, 0xfffffffeu, "a quarter of -10: -2 (rounded toward 0)");
    Case(kType33, 0x133, 0, 0, 0x100, "0x133: al 0 over 0x100");
    Case(kIs33, 0x33, 0, 0, 1, "0x33: al 1");
    Case(kIs33, 0x3b, 0, 0, 0, "0x3b: al 0 (only 0x33)");
    Case(kIs33, 0x1233, 0, 0, 0x1200, "0x1233: not 0x33; al 0 over the argument's upper bits");
    // The original compares the whole dword: a low byte of 0x33 with any upper bit set is not 0x33.
    Case(kIs33, 0x10033, 0, 0, 0x10000, "0x10033: not 0x33 (the whole dword compared)");
    Case(kIs33, static_cast<int>(0x80000033u), 0, 0, 0x80000000u, "0x80000033: not 0x33");
    Case(kIs33, -205, 0, 0, 0xffffff00u, "0xffffff33: not 0x33");
    Case(kType33, 0x3b, 0, 0, 1, "0x3b");
    Case(kRemap, 0, 12, 0, 0x2d, "12 to 0x2d");
    Case(kRemap, 0, 13, 0, 13, "13 kept");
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
    WriteJump(kLitValue, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(kLitHaveFlags, reinterpret_cast<const void *>(&FakeHaveFlags));
    WriteJump(kLitCount, reinterpret_cast<const void *>(&FakeCount));
    WriteJump(kLitLowest, reinterpret_cast<const void *>(&FakeLowest));
    WriteJump(kLitBelow, reinterpret_cast<const void *>(&FakeBelow));
    WriteJump(kLitConst25, reinterpret_cast<const void *>(&FakeConst25));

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
        {"tile_nbr_any", 0x4a1ff0, {0xa1, 0x18, 0x24, 0xda, 0x00, 0x8b, 0x4c, 0x24}, 1, ri::Kind::kStateful, 0},
        {"tile_nbr_match", 0x4a20b0, {0xa1, 0x18, 0x24, 0xda, 0x00, 0x8b, 0x4c, 0x24}, 2, ri::Kind::kStateful, 0},
        {"tile_nbr_b83", 0x4a3570, {0xa1, 0x18, 0x24, 0xda, 0x00, 0x55, 0x56, 0x57}, 0, ri::Kind::kStateful, 24},
        {"tile_nbr_count", 0x4a6ca0, {0x33, 0xc0, 0xb9, 0x70, 0x24, 0xda, 0x00, 0x83}, 0, ri::Kind::kPure, 4},
        {"footprint_nbr_tile", 0x4a3fd0, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x10, 0x8b, 0x15}, 3, ri::Kind::kStateful, 10},
        {"map_inside", 0x496010, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0d, 0xa0, 0x2f}, 2, ri::Kind::kPure, 6},
        {"desir_class", 0x4a0450, {0x8b, 0x44, 0x24, 0x04, 0x8a, 0x80, 0xe8, 0xb4}, 1, ri::Kind::kPure, 4},
        {"store_take_pool", 0x48b680, {0x8b, 0x54, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, 4, ri::Kind::kStateful, 24},
        {"store_return_pool", 0x48b830, {0x8b, 0x44, 0x24, 0x0c, 0x85, 0xc0, 0x7f, 0x03}, 3, ri::Kind::kStateful, 4},
        {"bld_find_3c3e", 0x5b95c0, {0x56, 0x8b, 0x35, 0xf8, 0xeb, 0x91, 0x00, 0xb8}, 1, ri::Kind::kPure, 14},
        {"fig_cycle_slot", 0x4dd040, {0x8b, 0x4c, 0x24, 0x08, 0x56, 0x8b, 0x34, 0xcd}, 2, ri::Kind::kStateful, 2},
        {"fig_record_flag", 0x4dd0f0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, 1, ri::Kind::kPure, 2},
        {"fig_link_target", 0x4e3280, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e, 0x33}, 2, ri::Kind::kStateful, 4},
        {"fig_targetable", 0x4ee270, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}, 1, ri::Kind::kPure, 14},
        {"hero_present", 0x4fa4a0, {0x8b, 0x54, 0x24, 0x04, 0x8d, 0x04, 0xd5, 0x00}, 1, ri::Kind::kPure, 6},
        {"fig_scratch_rec", 0x5b9df0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x58, 0x98}, 1, ri::Kind::kStateful, 2},
        {"city_find_key", 0x4614f0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x33, 0xc0, 0xb9}, 1, ri::Kind::kPure, 6},
        {"fin_tax_estimate", 0x4885b0, {0x33, 0xc0, 0x53, 0xa3, 0xac, 0x96, 0xfe, 0x00}, 0, ri::Kind::kStateful, 12},
        {"fin_year_estimate", 0x488900, {0x8b, 0x0d, 0x60, 0x96, 0xfe, 0x00, 0xb8, 0x67}, 0, ri::Kind::kStateful, 0},
        {"fin_totals", 0x488960, {0xa1, 0x00, 0xb5, 0xfe, 0x00, 0x8b, 0x0d, 0x8c}, 0, ri::Kind::kStateful, 0},
        {"fin_cap7", 0x567680, {0xa1, 0x90, 0xaf, 0xfe, 0x00, 0x83, 0xf8, 0x06}, 0, ri::Kind::kStateful, 2},
        {"rating_lowest", 0x432850, {0x56, 0x57, 0xbe, 0x64, 0x00, 0x00, 0x00, 0x33}, 0, ri::Kind::kStateful, 16},
        {"rating_below", 0x4328d0, {0x8b, 0x15, 0xc8, 0x00, 0x5f, 0x00, 0x56, 0x33}, 0, ri::Kind::kStateful, 16},
        {"rating_update", 0x432950, {0xe8, 0xfb, 0xfe, 0xff, 0xff, 0xe9, 0x76, 0xff}, 0, ri::Kind::kStateful, 0},
        {"bump_pair", 0x410490, {0xa1, 0x08, 0x68, 0x66, 0x00, 0x40, 0xa3, 0x08}, 0, ri::Kind::kStateful, 0},
        {"const_25", 0x4e5ef0, {0xb8, 0x19, 0x00, 0x00, 0x00, 0xc3, 0x90, 0x90}, 0, ri::Kind::kPure, 0},
        {"pct25_population", 0x519520, {0xe8, 0xcb, 0xc9, 0xfc, 0xff, 0x8b, 0x0d, 0x7c}, 0, ri::Kind::kPure, 0},
        {"type_is_33", 0x569990, {0x83, 0x7c, 0x24, 0x04, 0x33, 0x0f, 0x94, 0xc0}, 1, ri::Kind::kPure, 0},
        {"type_is_33_3b", 0x5699a0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x33, 0x74}, 1, ri::Kind::kPure, 4},
        {"image_group_remap", 0x58cc70, {0x8b, 0x44, 0x24, 0x08, 0x83, 0xf8, 0x0a, 0x75}, 2, ri::Kind::kPure, 8},
    };
    for (int f = 0; f < kFnCount; ++f) {
        const R &x = regs[f];
        const ri::Replaced &r = Reg(f);
        char line[200];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, __cdecl %d, %s, %s, %d marks", x.name,
                      static_cast<unsigned long>(x.address), x.args, x.kind == ri::Kind::kPure ? "pure" : "stateful", f == kIs33 ? "al alone" : "the whole eax", x.marks);
        Check(std::strcmp(r.name, x.name) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == ri::Conv::kCdecl && r.convention.args == x.args && r.impl.kind == x.kind &&
                  r.compare.mask == (f == kIs33 ? 0xffu : 0xffffffffu) && r.branches.count == x.marks,
              line);
    }
    {
        bool ok = true;
        for (int f = 0; f < kFnCount; ++f) {
            const ri::Replaced &r = Reg(f);
            for (int k = 0; k < r.calls.count; ++k) {
                ok = ok && !(r.calls.list[k].kind == ri::CalleeKind::kTwice && r.impl.kind == ri::Kind::kPure);
            }
        }
        Check(ok, "registrations: no pure one calls an original twice");
    }

    HandCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 24; ++state) {
        RandomState();
        for (int f = 0; f < kFnCount; ++f) {
            const int n = f == kTax ? 6 : 40;
            for (int i = 0; i < n; ++i) {
                int a, b, c;
                RandomArguments(f, &a, &b, &c);
                Prepare(f);
                ++compared;
                wrong += !Against(f, a, b, c, true, nullptr);
            }
        }
    }
    char line[200];
    std::snprintf(line, sizeof line, "random states: %ld calls against the model (result, callees' calls, memory, only "
                  "the declared bytes written), %ld wrong", compared, wrong);
    Check(wrong == 0, line);

    for (int f = 0; f < kFnCount; ++f) {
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
