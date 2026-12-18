// Offline test of games/zeus/reimpl/house_day_jobs, city_event_methods, legion_figure_jobs, terrain_context and the
// matched year block, neighbour flags and message delays (matched/) of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57): our functions against what the disassembly says
// they do, on a copy of the game's address range (core::site::g_imageShift; none of them calls anything, no game, no
// DLL). The test places its data at addresses it writes as literals (not the implementation's constants).
// Hand-written cases with the whole eax and the memory as literals; random states against a model written a second
// way (by what each function means, not instruction by instruction); after every call, every byte that changed in the
// watched ranges must be one the registration declares; every branch mark reached. The four matched functions are in
// this test only when that folder is (not in the public repository): the same cases and model, without branch marks.
#include "games/zeus/reimpl/city_event_methods.h"
#include "games/zeus/reimpl/house_day_jobs.h"
#include "games/zeus/reimpl/legion_figure_jobs.h"
#include "games/zeus/reimpl/terrain_context.h"
#if defined(ZEUS_MATCHED_TESTS)
#include "games/zeus/reimpl/matched/matched.h"
#endif

#include "games/zeus/reimpl/test_query_harness.h"

namespace {

using namespace query_test;
namespace zr = zeus::reimpl;
using s8 = std::int8_t;

// --- the game's addresses as the disassembly has them, written here again on purpose

constexpr u32 kLitHighest = 0x91ebf8, kLitBuildings = 0x92e658, kLitBuildingSize = 0x118, kLitBuildingCount = 4000;
constexpr u32 kLitWaterCount = 0x91ec30, kLitGrid = 0xc9b4e8, kLitFootprint = 0x5f1560;
constexpr u32 kLitHouseCount = 0x91ec7c, kLitHouseList = 0x91f5b8, kLitTimerCount = 0xfeb524;
constexpr u32 kLitFood = 0x91ec84, kLitGranaries = 0x91ed14, kLitGranaryEnd = 0x91edd8, kLitGranaryCount = 0x91ede0;
constexpr u32 kLitStorageCount = 0x91ebf0, kLitStorage = 0x9214f8, kLitStorageSize = 0x10c;
constexpr u32 kLitCities = 0x8fbac0, kLitCitySize = 0x23c;
constexpr u32 kLitYear94 = 0xfe9694, kLitYear98 = 0xfe9698, kLitYear9c = 0xfe969c, kLitYearA0 = 0xfe96a0;
constexpr u32 kLitYearA8 = 0xfe96a8;
constexpr u32 kLitCoverA[4] = {0x91ea74, 0x91ea78, 0x91ea7c, 0x91ea70};
constexpr u32 kLitCoverB[4] = {0x91ea90, 0x91ea98, 0x91ea94, 0x91ea8c};
constexpr u32 kLitQueue = 0x7796d0, kLitRecord = 0x781800;
constexpr u32 kLitRoutes = 0x9034f8, kLitRouteSize = 0x144;
constexpr u32 kLitEvents = 0x9173f0, kLitEventSize = 0x7c, kLitScan = 0x91bcb4, kLitFound = 0x632708;
constexpr u32 kLitArmies = 0xdb7b40, kLitArmySize = 0x9c, kLitFigures = 0xdbd788, kLitFigureSize = 0x184;
constexpr u32 kLitTotals = 0xfeb43c, kLitBelow = 0xfeb4f4, kLitType11 = 0xfeb538, kLitType12 = 0xfeb53c, kLitType13 = 0xfeb540;
constexpr u32 kLitFlag11 = 0xfeb440, kLitFlag12 = 0xfeb444, kLitFlag13 = 0xfeb448, kLitOther = 0xfe6a74;
constexpr u32 kLitScratch = 0xef8218;
constexpr u32 kLitView = 0xda2f88, kLitNeighbours = 0xda2470, kLitVariant = 0xda23f0, kLitAqueduct = 0xda23f4;
constexpr u32 kLitPicture = 0xda23f8;
constexpr u32 kLitYearBlock = 0xfe9724, kLitDelays = 0xfd3724;
struct Table {
    u32 at;
    int count;
};
constexpr Table kLitTables[] = {{0x5e92b8, 0x2f}, {0x636d38, 0x1a}, {0x636be0, 0x11}, {0x635740, 0x18},
                                {0x634c00, 0x30}, {0x6375b0, 0x20}, {0x637830, 0x30}, {0x636820, 0x30},
                                {0x6371f0, 0x30}, {0x637098, 0x11}, {0x634fc0, 0x30}};

u32 BA(u32 b, u32 field)
{
    return kLitBuildings + b * kLitBuildingSize + field;
}
u32 SA(u32 r, u32 field)
{
    return kLitStorage + r * kLitStorageSize + field;
}
u32 CA(u32 c, u32 field)
{
    return kLitCities + c * kLitCitySize + field;
}
u32 RA(u32 r, u32 field)
{
    return kLitRoutes + r * kLitRouteSize + field;
}
u32 EA(s32 i, u32 field)
{
    return kLitEvents + 4 + static_cast<u32>(i) * kLitEventSize + field;
}
u32 AA(u32 n, u32 field)
{
    return kLitArmies + n * kLitArmySize + field;
}
u32 FA(u32 n, u32 field)
{
    return kLitFigures + n * kLitFigureSize + field;
}
u32 QA(u32 r, u32 field)
{
    return kLitQueue + 4 + r * 16 + field;
}

// --- the functions

enum Fn {
    kSvc,
    kWater,
    kDesire,
    kList,
    kTimer,
    kGranary,
    kUnlink,
    kCities,
    kYear,
    kCoverA,
    kCoverB,
    kFavor,
    kDrift,
    kSub,
    kMove,
    kQueue,
    kRoute,
    kKind4,
    kInvasion,
    kTotals,
    kDamage,
    kMaxFigs,
    kDirs,
    kUnlinkTarget,
    kScratch,
    kTerrain,
    kYearBlock,
    kInvert,
    kNormalize,
    kDelays,
    kFnAll,
};
#if defined(ZEUS_MATCHED_TESTS)
constexpr int kFnCount = kFnAll;
#else
constexpr int kFnCount = kYearBlock; // the matched ones come last
#endif

const ri::Replaced *const kRegs[kFnAll] = {
    &zr::kHouseServiceDecay,     &zr::kHouseWaterFlagsReset, &zr::kBuildingDesirabilityUpdate, &zr::kHouseListFill,
    &zr::kBuildingTimerTick,     &zr::kGranaryStocksCalculate, &zr::kBuildingUnlinkFigure,     &zr::kCitiesYearClear,
    &zr::kYearResetCounters,     &zr::kCityCoverageStatsA,   &zr::kCityCoverageStatsB,         &zr::kCityAddFavor,
    &zr::kCityFavorDrift,        &zr::kCityValueSub,         &zr::kCityValueMove,              &zr::kQueuedRecordsAdd,
    &zr::kRouteFind,             &zr::kEventNextKind4,       &zr::kInvasionEventNext,          &zr::kFormationLegionTotals,
    &zr::kLegionDamageDecrease,  &zr::kLegionMaxFiguresSet,  &zr::kFormationUpdateDirections,  &zr::kFigureUnlinkTarget,
    &zr::kFigureScratchClear,    &zr::kTerrainImageContextGet,
#if defined(ZEUS_MATCHED_TESTS)
    &zr::kYearRollBlock,         &zr::kTileNbInvert,         &zr::kTileNbNormalize,            &zr::kMsgDelaysDec,
#else
    nullptr,                     nullptr,                    nullptr,                          nullptr,
#endif
};

// The arguments of one call: this (a game address), up to four arguments.
struct Args {
    u32 self = 0;
    s32 a[4] = {};
};
int *Out(u32 address)
{
    return reinterpret_cast<int *>(Mem(address));
}

int Ours(int f, const Args &x)
{
    switch (f) {
    case kSvc: return zr::HouseServiceDecay();
    case kWater: return zr::HouseWaterFlagsReset();
    case kDesire: return zr::BuildingDesirabilityUpdate();
    case kList: return zr::HouseListFill();
    case kTimer: return zr::BuildingTimerTick();
    case kGranary: return zr::GranaryStocksCalculate();
    case kUnlink: return zr::BuildingUnlinkFigure(Self(kNoSelf), x.a[0]);
    case kCities: return zr::CitiesYearClear();
    case kYear: return zr::YearResetCounters();
    case kCoverA: return zr::CityCoverageStatsA(Out(kLitCoverA[0]), Out(kLitCoverA[1]), Out(kLitCoverA[2]), Out(kLitCoverA[3]));
    case kCoverB: return zr::CityCoverageStatsB(Out(kLitCoverB[0]), Out(kLitCoverB[1]), Out(kLitCoverB[2]), Out(kLitCoverB[3]));
    case kFavor: return zr::CityAddFavor(Self(x.self), x.a[0]);
    case kDrift: return zr::CityFavorDrift(Self(x.self));
    case kSub: return zr::CityValueSub(Self(x.self), x.a[0]);
    case kMove: return zr::CityValueMove(Self(x.self), x.a[0]);
    case kQueue: return zr::QueuedRecordsAdd(Self(x.self), Self(static_cast<u32>(x.a[0])));
    case kRoute: return zr::RouteFind(Self(x.self), x.a[0], x.a[1]);
    case kKind4: return zr::EventNextKind4(Self(x.self), Self(static_cast<u32>(x.a[0])));
    case kInvasion: return zr::InvasionEventNext(Self(x.self), Self(static_cast<u32>(x.a[0])), x.a[1]);
    case kTotals: return zr::FormationLegionTotals();
    case kDamage: return zr::LegionDamageDecrease();
    case kMaxFigs: return zr::LegionMaxFiguresSet();
    case kDirs: return zr::FormationUpdateDirections();
    case kUnlinkTarget: return zr::FigureUnlinkTarget(Self(kNoSelf), x.a[0]);
    case kScratch: return zr::FigureScratchClear();
    case kTerrain: return zr::TerrainImageContextGet(Self(static_cast<u32>(x.a[0])), x.a[1], x.a[2], x.a[3]);
#if defined(ZEUS_MATCHED_TESTS)
    case kYearBlock: zr::matched::year_roll_block(); return 0;
    case kInvert: zr::matched::tile_nb_invert(); return 0;
    case kNormalize: zr::matched::tile_nb_normalize(); return 0;
    case kDelays: zr::matched::msg_delays_dec(); return 0;
#endif
    default: return 0;
    }
}

// --- the model, written a second way

bool HouseInUse(u32 b)
{
    return Rd<u8>(BA(b, 0)) == 1 && Rd<u8>(BA(b, 5)) != 0;
}
s32 Highest()
{
    return Rd<s32>(kLitHighest);
}
// The eax of the loops that walk a pointer over the buildings: the record after the last, plus the field it was at.
u32 After(u32 field)
{
    return BA(static_cast<u32>(Highest()) + 1, field);
}
// A share of the people in hundredths, signed, 0 without people.
s32 Share(u32 sum, s32 people)
{
    return people == 0 ? 0 : static_cast<s32>(sum * 100u) / people;
}
s32 Word16(u32 address)
{
    return Rd<s16>(address);
}

u32 ModelHouses(int f, const Args &x)
{
    const s32 n = Highest();
    switch (f) {
    case kSvc:
        for (s32 b = 1; b <= n; ++b) {
            if (HouseInUse(static_cast<u32>(b))) {
                for (u32 field : {0x6cu, 0x6du, 0x6fu, 0x71u, 0x70u, 0x77u, 0x78u}) {
                    const u8 v = Rd<u8>(BA(static_cast<u32>(b), field));
                    Wr<u8>(BA(static_cast<u32>(b), field), v > 1 ? static_cast<u8>(v - 1) : 0);
                }
            }
        }
        return n < 1 ? 0 : After(0x6c);
    case kWater:
        Wr<u32>(kLitWaterCount, 0);
        for (s32 b = 1; b <= n; ++b) {
            if (HouseInUse(static_cast<u32>(b))) {
                Wr<u8>(BA(static_cast<u32>(b), 0x35), Rd<u8>(BA(static_cast<u32>(b), 0x77)) != 0 ? 1 : 0);
                Wr<u8>(BA(static_cast<u32>(b), 0x3f), 0);
            }
        }
        return n < 1 ? 0 : After(5);
    case kDesire:
        for (s32 b = 1; b <= n; ++b) {
            const u32 bb = static_cast<u32>(b);
            if (Rd<u8>(BA(bb, 0)) != 1) {
                continue;
            }
            const u32 tile = Rd<u32>(BA(bb, 0xc));
            const int size = Rd<u8>(BA(bb, 3));
            s32 best;
            if (size == 1) {
                best = Rd<u8>(kLitGrid + tile); // read unsigned here
            }
            else {
                best = -9999;
                for (int r = 0; r < size; ++r) {
                    for (int c = 0; c < size; ++c) {
                        const u32 off = Rd<u32>(kLitFootprint + static_cast<u32>(r) * 0x30 + static_cast<u32>(c) * 8);
                        best = std::max<s32>(best, Rd<s8>(kLitGrid + tile + off));
                    }
                }
            }
            Wr<u8>(BA(bb, 0xce), static_cast<u8>(best + (Rd<u8>(BA(bb, 0xd0)) != 0 ? 10 : 0)));
        }
        return n < 1 ? static_cast<u32>(n) : 0;
    case kList: {
        u32 houses = 0;
        for (s32 b = 1; b <= n; ++b) {
            if (HouseInUse(static_cast<u32>(b))) {
                Wr<u16>(kLitHouseList + houses * 2, static_cast<u16>(b));
                ++houses;
            }
        }
        Wr<u32>(kLitHouseCount, houses);
        return n < 1 ? 1 : static_cast<u32>(n) + 1;
    }
    case kTimer: {
        u32 stepped = 0;
        for (s32 b = 1; b <= n; ++b) {
            const u32 bb = static_cast<u32>(b);
            if (HouseInUse(bb) && Rd<u8>(BA(bb, 0x85)) != 0 && Rd<u32>(BA(bb, 0x100)) != 0) {
                ++stepped;
                Wr<u32>(BA(bb, 0x100), Rd<u32>(BA(bb, 0x100)) - 1);
                if (Rd<u32>(BA(bb, 0x100)) == 0) {
                    Wr<u8>(BA(bb, 0x85), 0);
                }
            }
        }
        Wr<u32>(kLitTimerCount, stepped);
        return n < 1 ? 0 : After(0x100);
    }
    case kGranary: {
        for (u32 a = kLitGranaries; a < kLitGranaries + 200; a += 4) {
            Wr<u32>(a, 0);
        }
        for (u32 a = kLitFood; a < kLitFood + 0x90; a += 4) {
            Wr<u32>(a, 0);
        }
        Wr<u32>(kLitGranaryCount, 0);
        const s32 records = Rd<s32>(kLitStorageCount);
        u32 place = kLitGranaries;
        for (s32 r = 1; r <= records; ++r) {
            const u32 rr = static_cast<u32>(r);
            const s32 b = Word16(SA(rr, 4));
            if (Rd<u8>(SA(rr, 8)) == 0 || b == 0) {
                continue;
            }
            const u32 bb = static_cast<u32>(b);
            if (Rd<u8>(BA(bb, 0)) != 1 || Rd<u16>(BA(bb, 0x10)) != 0x39 || Rd<u8>(BA(bb, 0x44)) == 0 ||
                Word16(BA(bb, 0x20)) <= 0) {
                continue;
            }
            u32 total = 0;
            for (u32 kind = 1; kind <= 8; ++kind) {
                if (Rd<u8>(SA(rr, 0xa + kind)) != 2) {
                    const u32 v = static_cast<u32>(Word16(BA(bb, 0x56 + kind * 2)));
                    total += v;
                    Wr<u32>(kLitFood + kind * 4, Rd<u32>(kLitFood + kind * 4) + v);
                }
            }
            if (static_cast<s32>(total) > 100) {
                Wr<u16>(place, static_cast<u16>(b));
                if (place < kLitGranaryEnd) {
                    Wr<u32>(kLitGranaryCount, Rd<u32>(kLitGranaryCount) + 1);
                    place += 2;
                }
            }
        }
        return records < 1 ? static_cast<u32>(records) : 0;
    }
    case kUnlink:
        for (s32 b = 1; b <= n; ++b) {
            const u32 bb = static_cast<u32>(b);
            const u16 type = Rd<u16>(BA(bb, 0x10));
            if (Rd<u8>(BA(bb, 0)) == 1 && (type == 0x23 || type == 0x24 || type == 0xd9) && Word16(BA(bb, 0x2a)) == x.a[0]) {
                Wr<u16>(BA(bb, 0x2a), 0);
            }
        }
        return n < 1 ? 0 : After(0x10);
    case kCities:
        for (u32 c = 0; c < 22; ++c) {
            if (Rd<u8>(CA(c, 0)) != 0) {
                std::memset(Mem(CA(c, 0x85)), 0, 0x16);
            }
        }
        return 0x8fec6d;
    case kYear: {
        const u32 a98 = Rd<u32>(kLitYear98);
        Wr<u32>(kLitYearA8, Rd<u32>(kLitYear94) + a98);
        for (u32 a : {kLitYear94, kLitYear98, kLitYear9c, kLitYearA0}) {
            Wr<u32>(a, 0);
        }
        for (s32 b = 1; b <= n; ++b) {
            if (HouseInUse(static_cast<u32>(b))) {
                Wr<u32>(BA(static_cast<u32>(b), 0x88), 0);
            }
        }
        return n < 1 ? a98 : After(5);
    }
    case kCoverA:
    case kCoverB: {
        s32 people = 0;
        u32 sums[5] = {};
        const u32 fields[5] = {0x6d, 0x6f, 0x71, 0x6c, 0x78};
        for (s32 b = 1; b <= n; ++b) {
            const u32 bb = static_cast<u32>(b);
            const s32 v = Word16(BA(bb, 0x1c));
            if (!HouseInUse(bb) || v == 0) {
                continue;
            }
            people = static_cast<s32>(static_cast<u32>(people) + static_cast<u32>(v));
            for (int k = 0; k < 5; ++k) {
                sums[k] += Rd<u8>(BA(bb, fields[k])) != 0 ? static_cast<u32>(v) : 0u;
            }
        }
        if (f == kCoverA) {
            for (int k = 0; k < 4; ++k) {
                Wr<s32>(kLitCoverA[k], Share(sums[k], people));
            }
            return static_cast<u32>(Share(sums[3], people));
        }
        Wr<s32>(kLitCoverB[0], 0);
        Wr<s32>(kLitCoverB[1], Share(sums[4], people));
        Wr<s32>(kLitCoverB[3], 0);
        Wr<s32>(kLitCoverB[2], 0);
        return 0;
    }
    default: return 0;
    }
}

// The queue's ranking of a record: its byte at +0xd first, then its key (signed), lowest first.
struct Rank {
    s32 low;
    s32 key;
    bool Below(const Rank &o) const
    {
        return low < o.low || (low == o.low && key < o.key);
    }
};
Rank RankAt(u32 record)
{
    return {Rd<s8>(record + 0xd), static_cast<s32>(static_cast<u32>(Rd<s8>(record + 4)) + Rd<u32>(record) * 12u)};
}

u32 ModelCity(int f, const Args &x)
{
    const u32 self = x.self;
    switch (f) {
    case kFavor: {
        const s32 sum = static_cast<s32>(Rd<u32>(self + 0x164) + static_cast<u32>(x.a[0]));
        Wr<s32>(self + 0x164, sum < 0 ? 0 : (sum > 100 ? 100 : sum));
        return static_cast<u32>(sum);
    }
    case kDrift: {
        s32 v = Rd<s32>(self + 0x164);
        v += v > 50 ? -1 : (v < 50 ? 1 : 0);
        Wr<s32>(self + 0x164, v);
        return static_cast<u32>(v);
    }
    case kSub:
    case kMove:
        Wr<u32>(self + 0x1f0, Rd<u32>(self + 0x1f0) - static_cast<u32>(x.a[0]));
        if (f == kMove) {
            Wr<u32>(self + 0x1e8, Rd<u32>(self + 0x1e8) + static_cast<u32>(x.a[0]));
        }
        return static_cast<u32>(x.a[0]);
    case kQueue: {
        const u32 given = static_cast<u32>(x.a[0]);
        if (Rd<u32>(self) == 2000) {
            int drop = -1;
            Rank lowest = RankAt(given);
            for (int i = 0; i < 2000; ++i) {
                const Rank r = RankAt(self + 4 + static_cast<u32>(i) * 16);
                if (r.Below(lowest)) {
                    lowest = r;
                    drop = i;
                }
            }
            if (drop < 0) {
                return self + 8 + 2000 * 16;
            }
            std::memmove(Mem(self + 4 + static_cast<u32>(drop) * 16), Mem(self + 4 + static_cast<u32>(drop + 1) * 16),
                         static_cast<std::size_t>(1999 - drop) * 16);
            Wr<u32>(self, 1999);
        }
        const u32 count = Rd<u32>(self);
        std::memmove(Mem(self + 4 + count * 16), Mem(given), 16);
        Wr<u32>(self, count + 1);
        return count + 1;
    }
    case kRoute:
        for (u32 r = 1; r <= 231; ++r) {
            const u32 at = self + r * kLitRouteSize;
            if (Rd<u8>(at + 0x141) <= 1) {
                Wr<u8>(at + 0x142, 0);
            }
            if (Rd<u8>(at + 0x142) == 0) {
                continue;
            }
            const s32 a = Word16(at + 0x13c), b = Word16(at + 0x13e);
            if ((a == x.a[0] && b == x.a[1]) || (b == x.a[0] && a == x.a[1])) {
                return at;
            }
        }
        return 0;
    case kKind4: {
        const s32 count = Rd<s32>(self);
        for (s32 i = x.a[0] == 0 ? 0 : Word16(static_cast<u32>(x.a[0])) + 1; i < count; ++i) {
            const u32 at = self + 4 + static_cast<u32>(i) * kLitEventSize;
            if (Rd<u8>(at + 2) == 4) {
                Wr<u16>(at, static_cast<u16>(i));
                return at;
            }
        }
        return 0;
    }
    case kInvasion: {
        const s32 start = x.a[0] == 0 ? 0 : std::max<s32>(0, Word16(static_cast<u32>(x.a[0])) + 1);
        Wr<u8>(kLitScan, 1);
        for (s32 i = start; i < Rd<s32>(self); ++i) {
            const u32 at = self + 4 + static_cast<u32>(i) * kLitEventSize;
            Wr<u16>(at, static_cast<u16>(i));
            if (Rd<u8>(at + 2) == 2) {
                Wr<s32>(kLitFound, i);
                return at;
            }
        }
        if ((x.a[1] & 0xff) != 0 && start < 0x8c) {
            const u32 at = self + 4 + 0x8c * kLitEventSize;
            Wr<u16>(at, 0x8c);
            Wr<s32>(kLitFound, 0x8c);
            return at;
        }
        Wr<s32>(kLitFound, -1);
        return 0;
    }
    default: return 0;
    }
}

u32 ModelLegions(int f, const Args &x)
{
    switch (f) {
    case kTotals: {
        u32 c11 = 0, c12 = 0, c13 = 0, f11 = 0, f12 = 0, f13 = 0, all = 0, below = 0;
        u32 other = Rd<u32>(kLitOther);
        for (u32 n = 1; n <= 20; ++n) {
            if (Rd<u8>(AA(n, 0)) != 1) {
                continue;
            }
            const s32 t = Word16(AA(n, 4));
            const bool flag = Rd<u8>(AA(n, 0x90)) != 0;
            c11 += t == 11;
            c12 += t == 12;
            c13 += t == 13;
            f11 += t == 11 && flag;
            f12 += t == 12 && flag;
            f13 += t == 13 && flag;
            ++all;
            if (Word16(AA(n, 0x82)) < 0) {
                ++below;
                other += t != 11;
            }
            if (flag && Word16(AA(n, 0x5e)) <= 0) {
                for (u32 p = 0; p < 8; ++p) {
                    const s32 m = Word16(AA(n, 8 + p * 2));
                    if (m == 0) {
                        break;
                    }
                    if (Rd<u8>(FA(static_cast<u32>(m), 0xe)) == 1) {
                        Wr<u16>(AA(n, 0x2e), Rd<u16>(FA(static_cast<u32>(m), 0x14)));
                        Wr<u16>(AA(n, 0x30), Rd<u16>(FA(static_cast<u32>(m), 0x16)));
                        break;
                    }
                }
            }
        }
        for (u32 n = 31; n <= 34; ++n) {
            other += Rd<u8>(AA(n, 0)) != 0 && Rd<u8>(AA(n, 0x28)) != 0 && Word16(AA(n, 0x82)) < 0;
        }
        const std::pair<u32, u32> set[] = {{kLitTotals, all}, {kLitBelow, below}, {kLitType11, c11}, {kLitType12, c12},
                                           {kLitType13, c13},    {kLitFlag11, f11},     {kLitFlag12, f12},  {kLitFlag13, f13},
                                           {kLitOther, other}};
        for (const auto &s : set) {
            Wr<u32>(s.first, s.second);
        }
        return AA(35, 0x28);
    }
    case kDamage:
        for (u32 n = 1; n < 2000; ++n) {
            const u8 t = Rd<u8>(FA(n, 0xa));
            if (Rd<u8>(FA(n, 0xe)) == 1 && t >= 11 && t <= 13 && Rd<u8>(FA(n, 0x38)) == 6 && Rd<u32>(FA(n, 0x98)) != 0) {
                Wr<u32>(FA(n, 0x98), Rd<u32>(FA(n, 0x98)) - 1);
            }
        }
        return FA(2000, 0xa);
    case kMaxFigs:
        for (u32 n = 1; n < 100; ++n) {
            if (Rd<u8>(AA(n, 0)) == 1 && Rd<u8>(AA(n, 0x42)) != 0) {
                Wr<u8>(AA(n, 0x29), 8);
            }
        }
        return AA(100, 0x42);
    case kDirs:
        for (u32 n = 1; n < 100; ++n) {
            if (Rd<u8>(AA(n, 0)) != 1 || Rd<u8>(AA(n, 0x69)) != 0) {
                continue;
            }
            const s32 xx = Word16(AA(n, 0x2e)), lx = Word16(AA(n, 0x6c)), yy = Word16(AA(n, 0x30)), ly = Word16(AA(n, 0x6e));
            const s32 dx = std::abs(xx - lx), dy = std::abs(yy - ly);
            const u8 countdown = Rd<u8>(AA(n, 0x70));
            int facing = -1; // -1: unchanged
            if (countdown != 0) {
                Wr<u8>(AA(n, 0x70), static_cast<u8>(countdown - 1));
            }
            else if (Rd<u16>(AA(n, 0x5c)) != 0) {
                facing = Rd<u8>(FA(static_cast<u32>(Word16(AA(n, 8))), 0x11));
            }
            else {
                const s32 layout = Word16(AA(n, 0x2a));
                if (layout == 1 || layout == 13) {
                    facing = 0;
                }
                else if (layout == 2 || layout == 12) {
                    facing = 2;
                }
                else if (layout == 14 || layout == 16) {
                    facing = 6;
                }
                else if (layout == 15 || layout == 17) {
                    facing = 4;
                }
                else if (layout == 3) {
                    if (dx > dy) {
                        facing = xx < lx ? 6 : (xx > lx ? 2 : -1);
                    }
                    else {
                        facing = yy < ly ? 0 : (yy > ly ? 4 : -1);
                    }
                }
            }
            if (facing >= 0) {
                Wr<u8>(AA(n, 0x6b), static_cast<u8>(facing));
            }
            Wr<u16>(AA(n, 0x6c), static_cast<u16>(xx));
            Wr<u16>(AA(n, 0x6e), static_cast<u16>(yy));
        }
        return AA(100, 0x6b);
    case kUnlinkTarget: {
        const u8 t = Rd<u8>(FA(static_cast<u32>(x.a[0]), 0xa));
        const u8 kind = t == 0x1e ? 0x31 : (t == 0x4c ? 0x4c : 0x32);
        for (u32 n = 1; n < 2000; ++n) {
            if (Rd<u8>(FA(n, 0xe)) == 1 && Rd<u8>(FA(n, 0xa)) == kind && Rd<s32>(FA(n, 0x138)) == x.a[0]) {
                Wr<u32>(FA(n, 0x138), 0);
            }
        }
        return kind;
    }
    case kScratch:
        std::memset(Mem(kLitScratch), 0, 8 + 50 * 0x14);
        return 0xef860c;
    default: return 0;
    }
}

u32 ModelTerrain(const Args &x)
{
    const u32 table = static_cast<u32>(x.a[0]);
    const s32 count = x.a[1], variant = x.a[2];
    const bool backwards = (x.a[3] & 0xff) != 0;
    u32 mask = 0;
    for (u32 k = 0; k < 8; ++k) {
        mask |= Rd<u32>(kLitNeighbours + k * 4) != 0 ? 1u << k : 1u << (k + 8);
    }
    for (s32 place = 0; place < count; ++place) {
        const u32 rec = table + static_cast<u32>(backwards ? count - 1 - place : place) * 0x14;
        const u32 want = Rd<u32>(rec + 0x10);
        if ((want & ~mask) != 0) {
            continue;
        }
        Wr<u32>(kLitPicture, Rd<u8>(rec + 8 + static_cast<u32>(Rd<s32>(kLitView) / 2)));
        Wr<u32>(kLitAqueduct, Rd<u8>(rec + 0xc));
        if (variant >= 0) {
            Wr<s32>(kLitVariant, variant % Rd<u8>(rec + 0xd));
        }
        else {
            u8 v = static_cast<u8>(Rd<u8>(rec + 0xe) + 1);
            if (v >= Rd<u8>(rec + 0xd)) {
                v = 0;
            }
            Wr<u8>(rec + 0xe, v);
            Wr<u32>(kLitVariant, v);
        }
        return static_cast<u32>(place + 1);
    }
    return 0;
}

u32 ModelMatched(int f)
{
    switch (f) {
    case kYearBlock:
        std::memmove(Mem(kLitYearBlock), Mem(kLitYearBlock + 0x90), 0x90);
        std::memset(Mem(kLitYearBlock + 0x90), 0, 0x90);
        break;
    case kInvert:
    case kNormalize:
        for (u32 k = 0; k < 8; ++k) {
            const bool set = Rd<u32>(kLitNeighbours + k * 4) != 0;
            Wr<u32>(kLitNeighbours + k * 4, f == kInvert ? !set : set);
        }
        break;
    case kDelays:
        for (u32 k = 0; k < 20; ++k) {
            const s32 v = Rd<s32>(kLitDelays + k * 4);
            Wr<s32>(kLitDelays + k * 4, v > 0 ? v - 1 : v);
        }
        break;
    default: break;
    }
    return 0;
}

u32 Model(int f, const Args &x)
{
    if (f <= kCoverB) {
        return ModelHouses(f, x);
    }
    if (f <= kInvasion) {
        return ModelCity(f, x);
    }
    if (f <= kScratch) {
        return ModelLegions(f, x);
    }
    if (f == kTerrain) {
        return ModelTerrain(x);
    }
    return ModelMatched(f);
}

// --- the watched ranges: what a call may change is looked for in these

struct Range {
    u32 low, size;
};
const Range kWatched[] = {
    {0x5e9000, 0x1000},   {0x632000, 0x6000},   {0x779000, 0x9000}, {0x8fb000, 0x27000}, {0x92e000, 0x112000},
    {0xda2000, 0x1000},   {0xdb7000, 0xc4000},  {0xef8000, 0x1000}, {0xfd3000, 0x1000},  {0xfe6000, 0x6000}};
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
        for (u32 i = 0; i < r.size; i += 64, at += 64) {
            const u32 n = std::min<u32>(64, r.size - i);
            if (std::memcmp(before.data() + at, after.data() + at, n) == 0) {
                continue;
            }
            for (u32 j = 0; j < n; ++j) {
                if (before[at + j] == after[at + j]) {
                    continue;
                }
                const u32 a = r.low + i + j;
                bool in = false;
                for (int k = 0; k < reg.impl.writeCount && !in; ++k) {
                    const ri::Region &w = reg.impl.writes[k];
                    in = a >= w.address && a < w.address + w.stride * w.count && (a - w.address) % w.stride < w.size;
                }
                outside += !in;
            }
        }
    }
    return outside;
}

const char *const kNames[kFnAll] = {
    "house_svc_decay", "house_water_reset", "bld_desirability", "house_list_fill",  "bld_timer_tick",
    "granary_stocks",  "bld_unlink_fig",    "cities_year_clear", "year_reset_counters", "coverage_a",
    "coverage_b",      "city_add_favor",    "city_favor_drift", "city_value_sub",   "city_value_move",
    "queued_add",      "route_find",        "event_next_kind4", "invasion_next",    "legion_totals",
    "legion_damage_dec", "legion_max_figs", "formation_dirs",   "fig_unlink_target", "fig_scratch_clear",
    "terrain_img_ctx", "year_roll_block",   "tile_nb_invert",   "tile_nb_normalize", "msg_delays_dec"};
std::vector<Entry> g_all;

// Ours against the model on the current state; the state is left as ours made it. want, when given, is the whole eax.
bool Compare(int f, const Args &x, const char *what, const u32 *want = nullptr)
{
    const ri::Replaced &reg = *kRegs[f];
    const std::vector<u8> before = Save();
    u32 got;
    {
        ri::BranchProbe probe(reg.branches.count);
        got = static_cast<u32>(Ours(f, x));
        g_marks[static_cast<std::size_t>(f)].resize(static_cast<std::size_t>(reg.branches.count), 0);
        for (int k = 0; k < reg.branches.count; ++k) {
            g_marks[static_cast<std::size_t>(f)][static_cast<std::size_t>(k)] += probe.Count(k);
        }
        g_marksOutOfRange = g_marksOutOfRange || probe.OutOfRange() != 0;
    }
    const std::vector<u8> after = Save();
    Load(before);
    const u32 model = Model(f, x);
    const std::vector<u8> modelled = Save();
    const bool sameMemory = after == modelled;
    if (!sameMemory) {
        // Where the two first differ, for the line below.
        std::size_t at = 0;
        for (const Range &r : kWatched) {
            for (u32 i = 0; i < r.size; ++i, ++at) {
                if (after[at] != modelled[at]) {
                    u32 a = 0, m = 0;
                    std::memcpy(&a, after.data() + (at & ~std::size_t{3}), 4);
                    std::memcpy(&m, modelled.data() + (at & ~std::size_t{3}), 4);
                    std::printf("     first difference at 0x%08x: ours 0x%02x, the model's 0x%02x (dwords 0x%08x, "
                                "0x%08x)\n",
                                static_cast<unsigned>(r.low + i), after[at], modelled[at], static_cast<unsigned>(a),
                                static_cast<unsigned>(m));
                    goto found;
                }
            }
        }
    found:;
    }
    Load(after);
    const long outside = OutsideDeclared(before, after, reg);
    const u32 mask = reg.compare.mask;
    const bool ok = ((got ^ model) & mask) == 0 && sameMemory && outside == 0 && (!want || ((got ^ *want) & mask) == 0);
    if (!ok || what) {
        char line[400];
        std::snprintf(line, sizeof line,
                      "%s: %s(this 0x%x, %d, %d, %d, %d) = 0x%08x (model 0x%08x%s); memory %s; %ld byte(s) outside "
                      "the declared",
                      what ? what : "random", kNames[f], static_cast<unsigned>(x.self), x.a[0], x.a[1], x.a[2], x.a[3],
                      static_cast<unsigned>(got), static_cast<unsigned>(model),
                      want && ((got ^ *want) & mask) ? ", not the expected literal" : "",
                      sameMemory ? "as the model's" : "not the model's", outside);
        Check(ok, line);
    }
    return ok;
}
bool Present(int f)
{
    return f < kFnCount;
}
void Case(int f, const Args &x, u32 eax, const char *what)
{
    if (Present(f)) {
        Compare(f, x, what, &eax);
    }
}
void Mem32(u32 address, u32 want, const char *what)
{
    char line[200];
    std::snprintf(line, sizeof line, "%s: [0x%x] = 0x%08x, expected 0x%08x", what, static_cast<unsigned>(address),
                  static_cast<unsigned>(Rd<u32>(address)), static_cast<unsigned>(want));
    Check(Rd<u32>(address) == want, line);
}
void Mem8(u32 address, u32 want, const char *what)
{
    char line[200];
    std::snprintf(line, sizeof line, "%s: [0x%x] = 0x%02x, expected 0x%02x", what, static_cast<unsigned>(address),
                  static_cast<unsigned>(Rd<u8>(address)), static_cast<unsigned>(want));
    Check(Rd<u8>(address) == want, line);
}
Args A0()
{
    return {};
}
Args Arg(u32 self, s32 a = 0, s32 b = 0, s32 c = 0, s32 d = 0)
{
    Args x;
    x.self = self;
    x.a[0] = a;
    x.a[1] = b;
    x.a[2] = c;
    x.a[3] = d;
    return x;
}

// --- states

void Clear()
{
    for (const Range &r : kWatched) {
        std::memset(Mem(r.low), 0, r.size);
    }
    std::memset(Mem(kLitGrid), 0, 228 * 228);
    std::memset(Mem(kLitFootprint), 0, 6 * 0x30);
}
u8 Small()
{
    return static_cast<u8>(Pick({0, 0, 1, 1, 2, 3, Rnd(0, 255)}));
}
s32 RandomValue()
{
    switch (Rnd(0, 4)) {
    case 0: return 0;
    case 1: return Rnd(-200, 200);
    case 2: return Pick({0x7fffffff, static_cast<int>(0x80000000u), -1, 1, 100, 99, 50, 51, 49});
    default: return static_cast<s32>(g_rng());
    }
}

void RandomBuildings()
{
    const s32 highest = OneIn(6) ? Pick({0, -1, static_cast<int>(0x80000000u)}) : (OneIn(10) ? Rnd(3990, 3999) : Rnd(1, 60));
    Wr<s32>(kLitHighest, highest);
    for (u32 b = 0; b <= 3999; ++b) {
        if (b > static_cast<u32>(std::max(highest, 0)) + 1 && b > 60) {
            break;
        }
        Wr<u8>(BA(b, 0), static_cast<u8>(Pick({1, 1, 1, 0, 2, 0xff})));
        Wr<u8>(BA(b, 3), static_cast<u8>(Pick({1, 1, 2, 3, 0, 4, 5, 6})));
        Wr<u8>(BA(b, 5), static_cast<u8>(Pick({0, 1, 1, 0x80})));
        Wr<u32>(BA(b, 0xc), static_cast<u32>(Rnd(6 * 229, 228 * 228 - 6 * 229)));
        Wr<u16>(BA(b, 0x10), static_cast<u16>(Pick({0x23, 0x24, 0xd9, 0x39, 0x39, 0x22, Rnd(0, 0xffff)})));
        Wr<s16>(BA(b, 0x1c), static_cast<s16>(Pick({0, Rnd(1, 300), Rnd(1, 300), Rnd(-32768, 32767)})));
        Wr<s16>(BA(b, 0x20), static_cast<s16>(Pick({0, 1, -1, Rnd(1, 900)})));
        Wr<s16>(BA(b, 0x2a), static_cast<s16>(Pick({0, Rnd(1, 5), Rnd(-2, 1999)})));
        Wr<u8>(BA(b, 0x44), Small());
        for (u32 k = 1; k <= 8; ++k) {
            Wr<s16>(BA(b, 0x56 + k * 2), static_cast<s16>(Pick({0, Rnd(1, 40), Rnd(0, 400), Rnd(-32768, 32767)})));
        }
        for (u32 k = 0x6c; k <= 0x78; ++k) {
            Wr<u8>(BA(b, k), Small());
        }
        Wr<u8>(BA(b, 0x85), Small());
        Wr<u32>(BA(b, 0x88), static_cast<u32>(RandomValue()));
        Wr<u8>(BA(b, 0xd0), Small());
        Wr<u32>(BA(b, 0x100), static_cast<u32>(Pick({0, 1, 2, Rnd(3, 100), RandomValue()})));
    }
    for (u32 t = 0; t < 228 * 228; t += 4) {
        Wr<u32>(kLitGrid + t, g_rng());
    }
    for (u32 k = 0; k < 6 * 6; ++k) {
        Wr<u32>(kLitFootprint + (k / 6) * 0x30 + (k % 6) * 8, static_cast<u32>(Rnd(0, 5) * 228 + Rnd(0, 5)));
    }
    for (u32 a = kLitYear94; a <= kLitYearA8; a += 4) {
        Wr<s32>(a, RandomValue());
    }
    // The storage records and the granaries.
    const bool many = OneIn(4);
    for (u32 r = 0; r < 200; ++r) {
        Wr<s16>(SA(r, 4), static_cast<s16>(Pick({0, Rnd(1, 60), Rnd(1, 60), -1, -2})));
        Wr<u8>(SA(r, 8), many ? 1 : Small());
        for (u32 k = 0xb; k <= 0x12; ++k) {
            Wr<u8>(SA(r, k), static_cast<u8>(many ? 0 : Pick({2, 2, 0, 1, 3})));
        }
    }
    if (many) {
        for (u32 b = 1; b <= 60; ++b) {
            Wr<u8>(BA(b, 0), 1);
            Wr<u16>(BA(b, 0x10), 0x39);
            Wr<u8>(BA(b, 0x44), 1);
            Wr<s16>(BA(b, 0x20), 5);
            for (u32 k = 1; k <= 8; ++k) {
                Wr<s16>(BA(b, 0x56 + k * 2), 20);
            }
        }
    }
    Wr<s32>(kLitStorageCount, Pick({Rnd(1, 40), Rnd(1, 199), 199, 0, -1}));
}

void RandomCities()
{
    for (u32 c = 0; c < 22; ++c) {
        Wr<u8>(CA(c, 0), Small());
        for (u32 a = 0x85; a < 0x9b; ++a) {
            Wr<u8>(CA(c, a), static_cast<u8>(Rnd(0, 255)));
        }
        Wr<s32>(CA(c, 0x164), Pick({0, 50, 49, 51, 100, 101, -1, Rnd(0, 100), RandomValue()}));
        Wr<s32>(CA(c, 0x1e8), RandomValue());
        Wr<s32>(CA(c, 0x1f0), RandomValue());
    }
}
void QueueRecord(u32 at)
{
    Wr<s32>(at, Pick({0, 1, Rnd(0, 30), RandomValue()}));
    Wr<u8>(at + 4, static_cast<u8>(Pick({0, 1, Rnd(0, 11), Rnd(0, 255)})));
    for (u32 k = 5; k < 16; ++k) {
        Wr<u8>(at + k, static_cast<u8>(Rnd(0, 255)));
    }
    Wr<u8>(at + 0xd, static_cast<u8>(Pick({0, 1, 2, 3, Rnd(0, 255)})));
}
void RandomQueue()
{
    for (u32 r = 0; r < 2000; ++r) {
        QueueRecord(QA(r, 0));
    }
    if (OneIn(3)) {
        for (u32 r = 0; r < 2000; ++r) {
            Wr<u8>(QA(r, 0xd), static_cast<u8>(Rnd(0, 3)));
        }
        Wr<u8>(QA(static_cast<u32>(Pick({1999, 1999, 1998, 0, Rnd(0, 1999)})), 0xd), 0xf0);
    }
    Wr<s32>(kLitQueue, Pick({2000, 2000, 2000, 1999, 0, 1, Rnd(0, 1999)}));
    QueueRecord(kLitRecord);
}
void RandomRoutes()
{
    for (u32 r = 0; r < 232; ++r) {
        Wr<s16>(RA(r, 0x13c), static_cast<s16>(Rnd(0, 4)));
        Wr<s16>(RA(r, 0x13e), static_cast<s16>(Rnd(0, 4)));
        Wr<u8>(RA(r, 0x141), static_cast<u8>(Pick({0, 1, 2, 2, 3})));
        Wr<u8>(RA(r, 0x142), Small());
    }
}
void RandomEvents()
{
    for (s32 i = 0; i < 150; ++i) {
        Wr<s16>(EA(i, 0), static_cast<s16>(Pick({i, i, -1, Rnd(-1, 149)})));
        Wr<u8>(EA(i, 2), static_cast<u8>(Pick({0, 1, 3, 5, 2, 4, Rnd(0, 255)})));
    }
    Wr<s32>(kLitEvents, Pick({150, 0, 1, Rnd(1, 150), 140, 141}));
}
void RandomArmies()
{
    for (u32 n = 0; n < 2000; ++n) {
        Wr<u8>(FA(n, 0xa), static_cast<u8>(Pick({11, 12, 13, 10, 14, 0x1e, 0x4c, 0x31, 0x32, Rnd(0, 255)})));
        Wr<u8>(FA(n, 0xe), static_cast<u8>(Pick({1, 1, 0, 2})));
        Wr<u8>(FA(n, 0x11), static_cast<u8>(Rnd(0, 255)));
        Wr<s16>(FA(n, 0x14), static_cast<s16>(Rnd(0, 228)));
        Wr<s16>(FA(n, 0x16), static_cast<s16>(Rnd(0, 228)));
        Wr<u8>(FA(n, 0x38), static_cast<u8>(Pick({6, 6, 5, Rnd(0, 255)})));
        Wr<u32>(FA(n, 0x98), static_cast<u32>(Pick({0, 1, 2, RandomValue()})));
        Wr<s32>(FA(n, 0x138), Pick({0, Rnd(1, 8), RandomValue()}));
    }
    for (u32 n = 0; n < 100; ++n) {
        Wr<u8>(AA(n, 0), static_cast<u8>(Pick({1, 1, 1, 0, 2})));
        Wr<s16>(AA(n, 4), static_cast<s16>(Pick({11, 12, 13, 10, Rnd(-5, 40)})));
        const int filled = Rnd(0, 8);
        for (u32 p = 0; p < 8; ++p) {
            Wr<s16>(AA(n, 8 + p * 2), static_cast<s16>(static_cast<int>(p) < filled ? Pick({Rnd(1, 1999), Rnd(1, 1999), Rnd(1, 1999), -1, -2}) : Pick({0, 0, Rnd(1, 1999)})));
        }
        if (OneIn(4)) {
            for (u32 p = 0; p < 8; ++p) {
                Wr<u8>(FA(static_cast<u32>(Word16(AA(n, 8 + p * 2))), 0xe), 0);
            }
        }
        Wr<u8>(AA(n, 0x28), Small());
        Wr<s16>(AA(n, 0x2a), static_cast<s16>(Pick({Rnd(1, 17), Rnd(1, 17), 3, 0, 18, Rnd(-32768, 32767)})));
        Wr<s16>(AA(n, 0x2e), static_cast<s16>(Rnd(0, 228)));
        Wr<s16>(AA(n, 0x30), static_cast<s16>(Rnd(0, 228)));
        Wr<u8>(AA(n, 0x42), Small());
        Wr<u16>(AA(n, 0x5c), static_cast<u16>(Pick({0, 0, 1, Rnd(0, 0xffff)})));
        Wr<s16>(AA(n, 0x5e), static_cast<s16>(Pick({0, 0, 1, -1, Rnd(-32768, 32767)})));
        Wr<u8>(AA(n, 0x69), static_cast<u8>(Pick({0, 0, 0, 1})));
        const s16 xx = Word16(AA(n, 0x2e)), yy = Word16(AA(n, 0x30));
        Wr<s16>(AA(n, 0x6c), static_cast<s16>(Pick({xx, xx, xx - 1, xx + 1, xx - 3, xx + 3})));
        Wr<s16>(AA(n, 0x6e), static_cast<s16>(Pick({yy, yy, yy - 1, yy + 1, yy - 3, yy + 3})));
        Wr<u8>(AA(n, 0x70), static_cast<u8>(Pick({0, 0, 0, 1, 2})));
        Wr<s16>(AA(n, 0x82), static_cast<s16>(Pick({0, 1, -1})));
        Wr<u8>(AA(n, 0x90), Small());
    }
    Wr<u32>(kLitOther, static_cast<u32>(RandomValue()));
    for (u32 a = kLitScratch; a < kLitScratch + 8 + 50 * 0x14; a += 4) {
        Wr<u32>(a, OneIn(2) ? 0 : g_rng());
    }
}
void RandomTerrain()
{
    for (const Table &t : kLitTables) {
        for (int r = 0; r < t.count; ++r) {
            const u32 rec = t.at + static_cast<u32>(r) * 0x14;
            u32 mask = 0;
            for (u32 k = 0; k < 8; ++k) {
                const u8 cond = static_cast<u8>(Rnd(0, 2));
                Wr<u8>(rec + k, cond);
                mask |= cond == 1 ? 1u << k : (cond == 0 ? 1u << (k + 8) : 0u);
            }
            for (u32 k = 8; k < 0xd; ++k) {
                Wr<u8>(rec + k, static_cast<u8>(Rnd(0, 255)));
            }
            Wr<u8>(rec + 0xd, static_cast<u8>(Rnd(1, 6)));
            Wr<u8>(rec + 0xe, static_cast<u8>(Rnd(0, 7)));
            Wr<u32>(rec + 0x10, OneIn(8) ? 0 : mask);
        }
    }
    for (u32 k = 0; k < 8; ++k) {
        Wr<s32>(kLitNeighbours + k * 4, Pick({0, 0, 1, 1, 2, -1, RandomValue()}));
    }
    Wr<s32>(kLitView, Pick({0, 2, 4, 6, 1, 7, -1}));
    for (u32 k = 0; k < 20; ++k) {
        Wr<s32>(kLitDelays + k * 4, Pick({0, 0, 1, 2, -1, Rnd(3, 50), RandomValue()}));
    }
    for (u32 a = kLitYearBlock; a < kLitYearBlock + 0x120; a += 4) {
        Wr<s32>(a, RandomValue());
    }
}
void RandomState()
{
    Clear();
    RandomBuildings();
    RandomCities();
    RandomQueue();
    RandomRoutes();
    RandomEvents();
    RandomArmies();
    RandomTerrain();
}
// Random arguments of a function on the state as it is.
Args RandomArgs(int f)
{
    switch (f) {
    case kUnlink: return Arg(kNoSelf, Pick({Rnd(0, 5), Rnd(0, 1999), -1}));
    case kUnlinkTarget: return Arg(kNoSelf, Pick({Rnd(0, 8), Rnd(0, 1999)}));
    case kFavor:
    case kDrift:
    case kSub:
    case kMove: return Arg(CA(static_cast<u32>(Rnd(0, 21)), 0), Pick({0, 1, -1, 5, -5, 100, -100, RandomValue()}));
    case kQueue: return Arg(kLitQueue, static_cast<s32>(kLitRecord));
    case kRoute: return Arg(kLitRoutes, Rnd(0, 4), Rnd(0, 4));
    case kKind4: return Arg(kLitEvents, OneIn(4) ? 0 : static_cast<s32>(EA(Rnd(0, 149), 0)));
    case kInvasion: {
        const s32 j = Rnd(0, 149);
        if (OneIn(5)) {
            Wr<s16>(EA(j, 0), static_cast<s16>(Rnd(-32768, -2)));
        }
        return Arg(kLitEvents, OneIn(4) ? 0 : static_cast<s32>(EA(j, 0)), Pick({0, 1, 0x100, Rnd(0, 255)}));
    }
    case kTerrain: {
        const Table &t = kLitTables[Rnd(0, 10)];
        return Arg(0, static_cast<s32>(t.at), t.count, Pick({-1, -1, 0, 1, 5, Rnd(0, 255)}), Rnd(0, 1));
    }
    default: return A0();
    }
}

// --- the hand-written cases (each result read from the disassembly)

void HouseCases()
{
    // Two houses in use (1, 3), one not in use (2), one not a house (4); the count 4.
    const auto houses = [] {
        Clear();
        Wr<s32>(kLitHighest, 4);
        for (u32 b = 1; b <= 4; ++b) {
            Wr<u8>(BA(b, 0), b == 2 ? 0 : 1);
            Wr<u8>(BA(b, 5), b == 4 ? 0 : 1);
            for (u32 k = 0x6c; k <= 0x78; ++k) {
                Wr<u8>(BA(b, k), 5);
            }
        }
        Wr<u8>(BA(1, 0x6c), 1);
        Wr<u8>(BA(1, 0x6d), 0);
    };
    houses();
    Case(kSvc, A0(), 0x92e658 + 5 * 0x118 + 0x6c, "services: four buildings, eax the fifth record's +0x6c");
    Mem8(BA(1, 0x6c), 0, "services: 1 becomes 0");
    Mem8(BA(1, 0x6d), 0, "services: 0 stays 0");
    Mem8(BA(1, 0x6f), 4, "services: 5 becomes 4");
    Mem8(BA(1, 0x6e), 5, "services: +0x6e is not one of the seven");
    Mem8(BA(2, 0x6f), 5, "services: not in use, unchanged");
    Mem8(BA(4, 0x78), 5, "services: not a house, unchanged");
    houses();
    Wr<s32>(kLitHighest, 0);
    Case(kSvc, A0(), 0, "services: no buildings (the original leaves the caller's eax; 0 here)");
    Mem8(BA(1, 0x6f), 5, "services: no buildings, unchanged");

    houses();
    Wr<u32>(kLitWaterCount, 77);
    Wr<u8>(BA(1, 0x77), 0);
    Wr<u8>(BA(3, 0x35), 9);
    Wr<u8>(BA(2, 0x3f), 5);
    Case(kWater, A0(), 0x92e658 + 5 * 0x118 + 5, "water: eax the fifth record's +5");
    Mem32(kLitWaterCount, 0, "water: the count cleared");
    Mem8(BA(1, 0x35), 0, "water: no source, 0");
    Mem8(BA(3, 0x35), 1, "water: a source, 1");
    Mem8(BA(3, 0x3f), 0, "water: +0x3f cleared");
    Mem8(BA(2, 0x3f), 5, "water: not in use, unchanged");

    // Desirability: a size 1 building reads its tile unsigned; size 2 the highest signed of its four tiles; +0xd0
    // adds 10.
    Clear();
    Wr<s32>(kLitHighest, 3);
    Wr<u8>(BA(1, 0), 1);
    Wr<u8>(BA(1, 3), 1);
    Wr<u32>(BA(1, 0xc), 1000);
    Wr<u8>(kLitGrid + 1000, 0xf0);
    Wr<u8>(BA(2, 0), 1);
    Wr<u8>(BA(2, 3), 2);
    Wr<u32>(BA(2, 0xc), 2000);
    Wr<u8>(BA(2, 0xd0), 1);
    Wr<u32>(kLitFootprint + 0, 0);
    Wr<u32>(kLitFootprint + 8, 1);
    Wr<u32>(kLitFootprint + 0x30, 228);
    Wr<u32>(kLitFootprint + 0x38, 229);
    Wr<u8>(kLitGrid + 2000, 0xfb); // -5
    Wr<u8>(kLitGrid + 2001, 0xfe); // -2
    Wr<u8>(kLitGrid + 2228, 0xf6);
    Wr<u8>(kLitGrid + 2229, 0x80);
    Wr<u8>(BA(3, 0), 1);
    Wr<u8>(BA(3, 3), 0);
    Case(kDesire, A0(), 0, "desirability: three buildings, eax 0");
    Mem8(BA(1, 0xce), 0xf0, "desirability: size 1, the tile's byte");
    Mem8(BA(2, 0xce), 8, "desirability: size 2, the highest -2, plus 10");
    Mem8(BA(3, 0xce), 0xf1, "desirability: size 0, -9999 as a byte");
    Wr<s32>(kLitHighest, -3);
    Case(kDesire, A0(), 0xfffffffdu, "desirability: a count below 1 is eax");

    houses();
    Wr<u16>(kLitHouseList + 4, 0x7777);
    Case(kList, A0(), 5, "house list: eax the count plus 1");
    Mem32(kLitHouseCount, 2, "house list: two houses");
    Check(Rd<u16>(kLitHouseList) == 1 && Rd<u16>(kLitHouseList + 2) == 3 && Rd<u16>(kLitHouseList + 4) == 0x7777,
          "house list: 1, 3, the rest unchanged");
    Wr<s32>(kLitHighest, 0);
    Case(kList, A0(), 1, "house list: no buildings, eax 1");
    Mem32(kLitHouseCount, 0, "house list: no buildings, 0");

    houses();
    Wr<u8>(BA(1, 0x85), 1);
    Wr<u32>(BA(1, 0x100), 1);
    Wr<u8>(BA(3, 0x85), 1);
    Wr<u32>(BA(3, 0x100), 7);
    Case(kTimer, A0(), 0x92e658 + 5 * 0x118 + 0x100, "timer: eax the fifth record's +0x100");
    Mem32(kLitTimerCount, 2, "timer: two stepped");
    Mem8(BA(1, 0x85), 0, "timer: at 0 the flag cleared");
    Mem32(BA(3, 0x100), 6, "timer: 7 becomes 6");

    // Granaries: record 1 a granary of 60 + 50 (the kind 2 set to 2 is left out), record 2 one of 50.
    Clear();
    Wr<s32>(kLitStorageCount, 2);
    for (u32 r = 1; r <= 2; ++r) {
        Wr<u8>(SA(r, 8), 1);
        Wr<s16>(SA(r, 4), static_cast<s16>(10 + r));
        Wr<u8>(BA(10 + r, 0), 1);
        Wr<u16>(BA(10 + r, 0x10), 0x39);
        Wr<u8>(BA(10 + r, 0x44), 1);
        Wr<s16>(BA(10 + r, 0x20), 1);
        Wr<s16>(BA(10 + r, 0x58), static_cast<s16>(r == 1 ? 60 : 50));
    }
    Wr<s16>(BA(11, 0x5c), 50);
    Wr<s16>(BA(11, 0x5a), 30);
    Wr<u8>(SA(1, 0xc), 2);
    Wr<u32>(kLitGranaries, 0x55555555);
    Case(kGranary, A0(), 0, "granaries: two records, eax 0");
    Mem32(kLitFood + 4, 110, "granaries: kind 1, 60 + 50");
    Mem32(kLitFood + 8, 0, "granaries: kind 2 left out");
    Mem32(kLitFood + 12, 50, "granaries: kind 3");
    Mem32(kLitGranaryCount, 1, "granaries: one above 100");
    Mem32(kLitGranaries, 11, "granaries: building 11 listed, the rest cleared");

    houses();
    Wr<u16>(BA(1, 0x10), 0xd9);
    Wr<s16>(BA(1, 0x2a), 9);
    Wr<u16>(BA(3, 0x10), 0x25);
    Wr<s16>(BA(3, 0x2a), 9);
    Case(kUnlink, Arg(kNoSelf, 9), 0x92e658 + 5 * 0x118 + 0x10, "unlink: eax the fifth record's +0x10");
    Check(Rd<u16>(BA(1, 0x2a)) == 0 && Rd<u16>(BA(3, 0x2a)) == 9, "unlink: type 0xd9 cleared, type 0x25 not");
    // The figure is compared as a whole dword with the sign-extended word: 9 with high bits clears nothing.
    Wr<s16>(BA(1, 0x2a), 9);
    Compare(kUnlink, Arg(kNoSelf, 9 + 0x10000), "unlink: the figure 9 with high bits");
    Check(Rd<u16>(BA(1, 0x2a)) == 9, "unlink: the figure 9 with high bits, nothing cleared");

    // Granaries: totals of exactly 100 and 101 (only the second counts as above 100).
    Clear();
    Wr<s32>(kLitStorageCount, 2);
    for (u32 r = 1; r <= 2; ++r) {
        Wr<u8>(SA(r, 8), 1);
        Wr<s16>(SA(r, 4), static_cast<s16>(10 + r));
        Wr<u8>(BA(10 + r, 0), 1);
        Wr<u16>(BA(10 + r, 0x10), 0x39);
        Wr<u8>(BA(10 + r, 0x44), 1);
        Wr<s16>(BA(10 + r, 0x20), 1);
        Wr<s16>(BA(10 + r, 0x58), static_cast<s16>(r == 1 ? 100 : 101));
    }
    Case(kGranary, A0(), 0, "granaries: totals 100 and 101, eax 0");
    Mem32(kLitGranaryCount, 1, "granaries: only 101 above 100");
    Mem32(kLitGranaries, 12, "granaries: building 12 listed");

    Clear();
    Wr<u8>(CA(0, 0), 1);
    Wr<u8>(CA(21, 0), 1);
    for (u32 c = 0; c < 22; ++c) {
        std::memset(Mem(CA(c, 0x84)), 0x11, 0x18);
    }
    Case(kCities, A0(), 0x8fec6d, "cities: eax the loop's end");
    Check(Rd<u8>(CA(0, 0x85)) == 0 && Rd<u8>(CA(0, 0x9a)) == 0 && Rd<u8>(CA(0, 0x84)) == 0x11 &&
              Rd<u8>(CA(0, 0x9b)) == 0x11 && Rd<u8>(CA(1, 0x85)) == 0x11 && Rd<u8>(CA(21, 0x90)) == 0,
          "cities: +0x85 .. +0x9a of the two in use cleared, nothing else");

    houses();
    Wr<u32>(kLitYear94, 3);
    Wr<u32>(kLitYear98, 4);
    Wr<u32>(BA(1, 0x88), 9);
    Wr<u32>(BA(2, 0x88), 9);
    Case(kYear, A0(), 0x92e658 + 5 * 0x118 + 5, "year: eax the fifth record's +5");
    Check(Rd<u32>(kLitYearA8) == 7 && Rd<u32>(kLitYear94) == 0 && Rd<u32>(kLitYear98) == 0 &&
              Rd<u32>(BA(1, 0x88)) == 0 && Rd<u32>(BA(2, 0x88)) == 9,
          "year: the sum 7 kept, the counters and the house's +0x88 cleared");
    Wr<s32>(kLitHighest, 0);
    Wr<u32>(kLitYear98, 0x1234);
    Case(kYear, A0(), 0x1234, "year: no buildings, eax [0xfe9698]");

    // Coverage: 300 people (100 + 200), 100 of them with +0x6d, all with +0x6c.
    houses();
    Wr<s16>(BA(1, 0x1c), 100);
    Wr<s16>(BA(3, 0x1c), 200);
    for (u32 b : {1u, 3u}) {
        for (u32 k = 0x6c; k <= 0x78; ++k) {
            Wr<u8>(BA(b, k), 0);
        }
        Wr<u8>(BA(b, 0x6c), 1);
    }
    Wr<u8>(BA(1, 0x6d), 1);
    Wr<u8>(BA(3, 0x78), 1);
    Case(kCoverA, A0(), 100, "coverage A: eax the fourth share, 100");
    Check(Rd<s32>(kLitCoverA[0]) == 33 && Rd<s32>(kLitCoverA[1]) == 0 && Rd<s32>(kLitCoverA[3]) == 100,
          "coverage A: 33, 0, 0, 100");
    Case(kCoverB, A0(), 0, "coverage B: eax 0");
    Check(Rd<s32>(kLitCoverB[1]) == 66 && Rd<s32>(kLitCoverB[0]) == 0, "coverage B: the second 66, the first 0");
    // Houses with no people at all: every share takes its no-people path.
    Wr<s16>(BA(1, 0x1c), 0);
    Wr<s16>(BA(3, 0x1c), 0);
    Case(kCoverA, A0(), 0, "coverage A: houses with no people, eax 0");
    Case(kCoverB, A0(), 0, "coverage B: houses with no people, eax 0");

    // Granaries: 110 records, each its own granary above 100, so the list reaches its last place.
    Clear();
    Wr<s32>(kLitStorageCount, 110);
    for (u32 r = 1; r <= 110; ++r) {
        Wr<u8>(SA(r, 8), 1);
        Wr<s16>(SA(r, 4), static_cast<s16>(r));
        Wr<u8>(BA(r, 0), 1);
        Wr<u16>(BA(r, 0x10), 0x39);
        Wr<u8>(BA(r, 0x44), 1);
        Wr<s16>(BA(r, 0x20), 1);
        Wr<s16>(BA(r, 0x58), 120);
    }
    Case(kGranary, A0(), 0, "granaries: 110 above 100, eax 0");
    Check(Rd<u16>(kLitGranaryEnd) == 110, "granaries: the last place holds the last building");
}

void CityCases()
{
    Clear();
    const u32 city = CA(3, 0);
    Wr<s32>(city + 0x164, 90);
    Case(kFavor, Arg(city, 20), 110, "favor: 90 + 20, eax 110");
    Mem32(city + 0x164, 100, "favor: kept at 100");
    Case(kFavor, Arg(city, -130), 0xffffffe2u, "favor: 100 - 130, eax -30");
    Mem32(city + 0x164, 0, "favor: kept at 0");
    Wr<s32>(city + 0x164, 60);
    Case(kDrift, Arg(city), 59, "drift: 60 to 59");
    Wr<s32>(city + 0x164, 50);
    Case(kDrift, Arg(city), 50, "drift: 50 stays");
    Wr<s32>(city + 0x164, 10);
    Case(kDrift, Arg(city), 11, "drift: 10 to 11");
    Wr<s32>(city + 0x1f0, 100);
    Wr<s32>(city + 0x1e8, 5);
    Case(kSub, Arg(city, 30), 30, "sub: eax the amount");
    Mem32(city + 0x1f0, 70, "sub: 100 - 30");
    Case(kMove, Arg(city, 20), 20, "move: eax the amount");
    Check(Rd<s32>(city + 0x1f0) == 50 && Rd<s32>(city + 0x1e8) == 25, "move: 70 - 20, 5 + 20");

    // The queue: 3 records, one added; full, the last one dropped; full, the given one the lowest.
    Clear();
    Wr<u32>(kLitQueue, 3);
    Wr<u32>(kLitRecord, 0xabc);
    Wr<u8>(kLitRecord + 0xd, 7);
    Case(kQueue, Arg(kLitQueue, static_cast<s32>(kLitRecord)), 4, "queue: 3 records, eax 4");
    Check(Rd<u32>(QA(3, 0)) == 0xabc && Rd<u8>(QA(3, 0xd)) == 7, "queue: the record added at 3");
    Clear();
    Wr<u32>(kLitQueue, 2000);
    for (u32 r = 0; r < 2000; ++r) {
        Wr<u32>(QA(r, 0), r);
        Wr<u8>(QA(r, 0xd), 5);
    }
    Wr<u8>(QA(7, 0xd), 1);
    Wr<u32>(kLitRecord, 0x999);
    Wr<u8>(kLitRecord + 0xd, 3);
    Case(kQueue, Arg(kLitQueue, static_cast<s32>(kLitRecord)), 2000, "queue: full, record 7 the lowest, eax 2000");
    Check(Rd<u32>(QA(6, 0)) == 6 && Rd<u32>(QA(7, 0)) == 8 && Rd<u32>(QA(1998, 0)) == 1999 &&
              Rd<u32>(QA(1999, 0)) == 0x999,
          "queue: 7 dropped, the rest moved down, the record last");
    Wr<u8>(kLitRecord + 0xd, 0);
    Case(kQueue, Arg(kLitQueue, static_cast<s32>(kLitRecord)), kLitQueue + 8 + 2000 * 16,
         "queue: full, the given one the lowest: nothing added, eax past the records");

    Clear();
    Wr<u8>(RA(5, 0x141), 2);
    Wr<u8>(RA(5, 0x142), 1);
    Wr<s16>(RA(5, 0x13c), 3);
    Wr<s16>(RA(5, 0x13e), 1);
    Wr<u8>(RA(4, 0x141), 1);
    Wr<u8>(RA(4, 0x142), 1);
    Wr<s16>(RA(4, 0x13c), 1);
    Wr<s16>(RA(4, 0x13e), 3);
    Case(kRoute, Arg(kLitRoutes, 1, 3), RA(5, 0), "route: route 4 closed (state 1), route 5 the other way round");
    Mem8(RA(4, 0x142), 0, "route: route 4's open flag cleared");
    Case(kRoute, Arg(kLitRoutes, 2, 3), 0, "route: none");
    // The cities are compared as whole dwords: the same low 16 bits with other high bits match nothing.
    Wr<u8>(RA(4, 0x142), 1);
    Case(kRoute, Arg(kLitRoutes, 1 + 0x10000, 3), 0, "route: the first city with high bits, none");
    Case(kRoute, Arg(kLitRoutes, 1, 3 + 0x10000), 0, "route: the second city with high bits, none");

    Clear();
    Wr<s32>(kLitEvents, 10);
    Wr<u8>(EA(6, 2), 4);
    Wr<s16>(EA(2, 0), 2);
    Case(kKind4, Arg(kLitEvents, static_cast<s32>(EA(2, 0))), EA(6, 0), "kind 4: after event 2, event 6");
    Check(Rd<u16>(EA(6, 0)) == 6, "kind 4: its number written");
    Case(kKind4, Arg(kLitEvents, static_cast<s32>(EA(6, 0))), 0, "kind 4: after event 6, none");

    Clear();
    Wr<s32>(kLitEvents, 150);
    Wr<u8>(EA(9, 2), 2);
    Case(kInvasion, Arg(kLitEvents, 0, 0), EA(9, 0), "invasion: from 0, event 9");
    Check(Rd<u16>(EA(5, 0)) == 5 && Rd<u32>(kLitFound) == 9 && Rd<u8>(kLitScan) == 1,
          "invasion: the numbers written on the way, 9 found");
    Wr<s16>(EA(9, 0), 9);
    Case(kInvasion, Arg(kLitEvents, static_cast<s32>(EA(9, 0)), 1), EA(0x8c, 0), "invasion: none after 9, the flag: event 0x8c");
    Mem32(kLitFound, 0x8c, "invasion: 0x8c found");
    Case(kInvasion, Arg(kLitEvents, static_cast<s32>(EA(9, 0)), 0x100), 0, "invasion: none, the flag's low byte 0");
    Mem32(kLitFound, 0xffffffffu, "invasion: -1 found");
}

void LegionCases()
{
    Clear();
    // Company 1 of type 11 with +0x90, a position from its second member; company 2 of type 13 below 0.
    Wr<u8>(AA(1, 0), 1);
    Wr<s16>(AA(1, 4), 11);
    Wr<u8>(AA(1, 0x90), 1);
    Wr<s16>(AA(1, 8), 5);
    Wr<s16>(AA(1, 10), 6);
    Wr<u8>(FA(6, 0xe), 1);
    Wr<s16>(FA(6, 0x14), 40);
    Wr<s16>(FA(6, 0x16), 41);
    Wr<u8>(AA(2, 0), 1);
    Wr<s16>(AA(2, 4), 13);
    Wr<s16>(AA(2, 0x82), -1);
    Wr<u8>(AA(32, 0), 1);
    Wr<u8>(AA(32, 0x28), 1);
    Wr<s16>(AA(32, 0x82), -1);
    Wr<u32>(kLitOther, 10);
    Case(kTotals, A0(), AA(35, 0x28), "totals: eax company 35's +0x28");
    Check(Rd<u32>(kLitTotals) == 2 && Rd<u32>(kLitType11) == 1 && Rd<u32>(kLitFlag11) == 1 && Rd<u32>(kLitType13) == 1 &&
              Rd<u32>(kLitBelow) == 1 && Rd<u32>(kLitOther) == 12 && Rd<u16>(AA(1, 0x2e)) == 40 &&
              Rd<u16>(AA(1, 0x30)) == 41,
          "totals: 2 companies, one of 11 with the flag, one of 13 below 0; the other count 10 + 2; the position 40, 41");

    Clear();
    Wr<u8>(FA(3, 0xe), 1);
    Wr<u8>(FA(3, 0xa), 12);
    Wr<u8>(FA(3, 0x38), 6);
    Wr<u32>(FA(3, 0x98), 4);
    Wr<u8>(FA(4, 0xe), 1);
    Wr<u8>(FA(4, 0xa), 14);
    Wr<u8>(FA(4, 0x38), 6);
    Wr<u32>(FA(4, 0x98), 4);
    Case(kDamage, A0(), FA(2000, 0xa), "damage: eax the table's end plus 0xa");
    Check(Rd<u32>(FA(3, 0x98)) == 3 && Rd<u32>(FA(4, 0x98)) == 4, "damage: type 12 3, type 14 unchanged");

    Clear();
    Wr<u8>(AA(9, 0), 1);
    Wr<u8>(AA(9, 0x42), 1);
    Wr<u8>(AA(10, 0x42), 1);
    Case(kMaxFigs, A0(), AA(100, 0x42), "max figures: eax the table's end plus 0x42");
    Check(Rd<u8>(AA(9, 0x29)) == 8 && Rd<u8>(AA(10, 0x29)) == 0, "max figures: 8 for the one in use");

    Clear();
    Wr<u8>(AA(1, 0), 1);
    Wr<s16>(AA(1, 0x2a), 3);
    Wr<s16>(AA(1, 0x2e), 10);
    Wr<s16>(AA(1, 0x6c), 14);
    Wr<s16>(AA(1, 0x30), 10);
    Wr<s16>(AA(1, 0x6e), 11);
    Wr<u8>(AA(2, 0), 1);
    Wr<s16>(AA(2, 0x2a), 15);
    Wr<u8>(AA(2, 0x70), 3);
    Wr<u8>(AA(3, 0), 1);
    Wr<s16>(AA(3, 0x2a), 16);
    Case(kDirs, A0(), AA(100, 0x6b), "directions: eax the table's end plus 0x6b");
    Check(Rd<u8>(AA(1, 0x6b)) == 6 && Rd<u16>(AA(1, 0x6c)) == 10 && Rd<u16>(AA(1, 0x6e)) == 10 &&
              Rd<u8>(AA(2, 0x70)) == 2 && Rd<u8>(AA(2, 0x6b)) == 0 && Rd<u8>(AA(3, 0x6b)) == 6,
          "directions: layout 3 moving west 6; the countdown 3 to 2; layout 16 6");

    Clear();
    Wr<u8>(FA(7, 0xa), 0x1e);
    Wr<u8>(FA(8, 0xe), 1);
    Wr<u8>(FA(8, 0xa), 0x31);
    Wr<u32>(FA(8, 0x138), 7);
    Wr<u8>(FA(9, 0xe), 1);
    Wr<u8>(FA(9, 0xa), 0x32);
    Wr<u32>(FA(9, 0x138), 7);
    Case(kUnlinkTarget, Arg(kNoSelf, 7), 0x31, "unlink target: a figure of type 0x1e, eax 0x31");
    Check(Rd<u32>(FA(8, 0x138)) == 0 && Rd<u32>(FA(9, 0x138)) == 7, "unlink target: only the kind 0x31 cleared");
    // No case with high bits in the target: it is also the figure table's index (0x4f830e), so such a value reads far
    // outside the table in the original as well.

    // The layout's jump table, every entry and one on each side of it (the countdown 0 and +0x5c 0, so the table is
    // reached), with a company moving along x and one along y.
    for (int layout = 0; layout <= 18; ++layout) {
        Clear();
        for (u32 n = 1; n <= 2; ++n) {
            Wr<u8>(AA(n, 0), 1);
            Wr<s16>(AA(n, 0x2a), static_cast<s16>(layout));
            Wr<s16>(AA(n, 0x2e), 10);
            Wr<s16>(AA(n, 0x30), 10);
            Wr<u8>(AA(n, 0x6b), 0x55); // the facing, so that a destination writing nothing differs from the others
        }
        Wr<s16>(AA(1, 0x6c), 14);
        Wr<s16>(AA(1, 0x6e), 11);
        Wr<s16>(AA(2, 0x6c), 9);
        Wr<s16>(AA(2, 0x6e), 6);
        char what[64];
        std::snprintf(what, sizeof what, "directions: layout %d", layout);
        Compare(kDirs, A0(), what);
    }

    Clear();
    std::memset(Mem(kLitScratch - 4), 0x22, 0x400);
    Case(kScratch, A0(), 0xef860c, "scratch: eax 0xef860c");
    Check(Rd<u32>(kLitScratch) == 0 && Rd<u32>(kLitScratch + 0x3ec) == 0 && Rd<u32>(kLitScratch + 0x3f0) == 0x22222222 &&
              Rd<u32>(kLitScratch - 4) == 0x22222222,
          "scratch: 0xef8218 .. 0xef8607 cleared, nothing around");
}

void TerrainCases()
{
    // Table 0x636be0, count 0x11: record 2 wants neighbour 0 set (bit 0); the flags: neighbour 0 set, the others 0.
    Clear();
    const u32 t = 0x636be0;
    for (int r = 0; r < 0x11; ++r) {
        Wr<u32>(t + static_cast<u32>(r) * 0x14 + 0x10, 0x2u); // neighbour 1 set: never here
    }
    const u32 rec = t + 2 * 0x14;
    Wr<u32>(rec + 0x10, 0x1u | 0x200u); // neighbour 0 set, neighbour 1 clear
    Wr<u8>(rec + 8 + 2, 0x44);           // the picture for view 4
    Wr<u8>(rec + 0xc, 0x33);
    Wr<u8>(rec + 0xd, 3);
    Wr<u8>(rec + 0xe, 2);
    Wr<u32>(kLitNeighbours, 1);
    Wr<u32>(kLitView, 4);
    Case(kTerrain, Arg(0, static_cast<s32>(t), 0x11, -1, 0), 3, "terrain: forwards, record 2, eax 3");
    Check(Rd<u32>(kLitPicture) == 0x44 && Rd<u32>(kLitAqueduct) == 0x33 && Rd<u8>(rec + 0xe) == 0 &&
              Rd<u32>(kLitVariant) == 0,
          "terrain: the picture, +0xc, the variant 2 + 1 wraps to 0");
    Case(kTerrain, Arg(0, static_cast<s32>(t), 0x11, 7, 1), 0x11 - 2, "terrain: backwards, eax 15");
    Mem32(kLitVariant, 1, "terrain: the variant 7 % 3");
    Wr<u32>(kLitNeighbours, 0);
    Case(kTerrain, Arg(0, static_cast<s32>(t), 0x11, -1, 0), 0, "terrain: no record matches, eax 0");

#if defined(ZEUS_MATCHED_TESTS)
    Clear();
    Wr<s32>(kLitNeighbours, 5);
    Wr<s32>(kLitNeighbours + 4, 0);
    Wr<s32>(kLitNeighbours + 28, -1);
    Case(kInvert, A0(), 0, "neighbours: inverted");
    Check(Rd<u32>(kLitNeighbours) == 0 && Rd<u32>(kLitNeighbours + 4) == 1 && Rd<u32>(kLitNeighbours + 28) == 0,
          "neighbours: 5, 0, -1 become 0, 1, 0");
    Wr<s32>(kLitNeighbours + 8, 9);
    Case(kNormalize, A0(), 0, "neighbours: made 0 or 1");
    Check(Rd<u32>(kLitNeighbours + 4) == 1 && Rd<u32>(kLitNeighbours + 8) == 1, "neighbours: 1 and 9 become 1");
    Wr<s32>(kLitDelays, 3);
    Wr<s32>(kLitDelays + 4, 0);
    Wr<s32>(kLitDelays + 76, -4);
    Case(kDelays, A0(), 0, "delays: counted down");
    Check(Rd<s32>(kLitDelays) == 2 && Rd<s32>(kLitDelays + 4) == 0 && Rd<s32>(kLitDelays + 76) == -4,
          "delays: 3 to 2, 0 and -4 unchanged");
    Wr<s32>(kLitYearBlock + 0x90, 11);
    Wr<s32>(kLitYearBlock + 0x11c, 12);
    Case(kYearBlock, A0(), 0, "year block: moved down");
    Check(Rd<s32>(kLitYearBlock) == 11 && Rd<s32>(kLitYearBlock + 0x8c) == 12 && Rd<s32>(kLitYearBlock + 0x90) == 0,
          "year block: 0xfe97b4 to 0xfe9724, 0xfe9840 to 0xfe97b0, the source cleared");
#endif
}

} // namespace

int main()
{
    Begin(static_cast<std::size_t>(kFnCount));

    // The registrations, as the disassembly gives them.
    struct R {
        DWORD address;
        u8 bytes[8];
        ri::Conv conv;
        int args;
        u32 mask;
        int marks;
    };
    const auto cd = ri::Conv::kCdecl;
    const auto th = ri::Conv::kThiscall;
    const u32 all = 0xffffffffu;
    const R regs[kFnAll] = {
        {0x484d20, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xf9}, cd, 0, 0, 22},
        {0x484ed0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0xbb}, cd, 0, 0, 10},
        {0x4842a0, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xec, 0x0c}, cd, 0, all, 18},
        {0x486050, {0x56, 0x57, 0x8b, 0x3d, 0xf8, 0xeb, 0x91, 0x00}, cd, 0, all, 8},
        {0x4483f0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x33, 0xd2}, cd, 0, 0, 14},
        {0x48b570, {0x51, 0x57, 0xb9, 0x32, 0x00, 0x00, 0x00, 0x33}, cd, 0, all, 24},
        {0x4ab8c0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xf9}, th, 1, 0, 14},
        {0x461460, {0xb8, 0x45, 0xbb, 0x8f, 0x00, 0x8a, 0x88, 0x7b}, cd, 0, all, 4},
        {0x4886e0, {0xa1, 0x98, 0x96, 0xfe, 0x00, 0x8b, 0x0d, 0x94}, cd, 0, all, 8},
        {0x566a90, {0x83, 0xec, 0x08, 0x8b, 0x0d, 0xf8, 0xeb, 0x91}, cd, 4, all, 26},
        {0x5669f0, {0x8b, 0x0d, 0xf8, 0xeb, 0x91, 0x00, 0x56, 0x57}, cd, 4, all, 20},
        {0x42ced0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x91, 0x64, 0x01}, th, 1, all, 4},
        {0x42d850, {0x8b, 0x81, 0x64, 0x01, 0x00, 0x00, 0x83, 0xf8}, th, 0, all, 4},
        {0x42da80, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x91, 0xf0, 0x01}, th, 1, all, 0},
        {0x42daa0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x91, 0xf0, 0x01}, th, 1, all, 0},
        {0x42eec0, {0x51, 0x8b, 0x01, 0x53, 0x56, 0x3d, 0xd0, 0x07}, th, 1, all, 16},
        {0x462910, {0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x8b, 0xe9}, th, 2, all, 14},
        {0x46d3e0, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x75, 0x04}, th, 1, all, 8},
        {0x46d520, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x85, 0xc0, 0x56}, th, 2, all, 14},
        {0x4ddd70, {0x53, 0x55, 0x56, 0x57, 0x33, 0xc0, 0x33, 0xff}, cd, 0, all, 38},
        {0x4ddee0, {0xb8, 0x16, 0xd9, 0xdb, 0x00, 0xb2, 0x06, 0x80}, cd, 0, all, 12},
        {0x4de770, {0xb8, 0x1e, 0x7c, 0xdb, 0x00, 0xb2, 0x01, 0xb1}, cd, 0, all, 6},
        {0x4de830, {0x53, 0x55, 0x56, 0x57, 0xb8, 0x47, 0x7c, 0xdb}, cd, 0, all, 30},
        {0x4f8300, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x8d, 0x04}, th, 1, all, 10},
        {0x4f52d0, {0xb8, 0x24, 0x82, 0xef, 0x00, 0x33, 0xc9, 0x89}, cd, 0, all, 2},
        {0x4a6920, {0x51, 0xa1, 0x88, 0x2f, 0xda, 0x00, 0x53, 0x99}, cd, 4, all, 20},
        {0x4888e0, {0xb8, 0xb4, 0x97, 0xfe, 0x00, 0x8b, 0x08, 0x89}, cd, 0, 0, 0},
        {0x4a6c60, {0xb8, 0x70, 0x24, 0xda, 0x00, 0x8b, 0x10, 0x33}, cd, 0, 0, 0},
        {0x4a6c80, {0xb8, 0x70, 0x24, 0xda, 0x00, 0x8b, 0x10, 0x33}, cd, 0, 0, 0},
        {0x522320, {0xb8, 0x24, 0x37, 0xfd, 0x00, 0x8b, 0x08, 0x85}, cd, 0, 0, 0},
    };
    // The declared writes: (address, size, stride, count).
    const ri::Region building = {kLitBuildings, 1, kLitBuildingSize, kLitBuildingCount};
    const auto field = [&](u32 offset, u32 size) { return ri::Region(building.address + offset, size, kLitBuildingSize, kLitBuildingCount); };
    const auto army = [](u32 offset, u32 size) { return ri::Region(kLitArmies + offset, size, kLitArmySize, 100); };
    const auto figure = [](u32 offset, u32 size) { return ri::Region(kLitFigures + offset, size, kLitFigureSize, 2000); };
    const auto city = [](u32 offset, u32 size) { return ri::Region(kLitCities + offset, size, kLitCitySize, 22); };
    const std::vector<ri::Region> want[kFnAll] = {
        {field(0x6c, 2), field(0x6f, 3), field(0x77, 2)},
        {{kLitWaterCount, 4}, field(0x35, 1), field(0x3f, 1)},
        {field(0xce, 1)},
        {{kLitHouseCount, 4}, {kLitHouseList, 8000}},
        {{kLitTimerCount, 4}, field(0x85, 1), field(0x100, 4)},
        {{kLitFood, 0x158}, {kLitGranaryCount, 4}},
        {field(0x2a, 2)},
        {ri::Region(kLitCities + 0x85, 0x16, kLitCitySize, 22)},
        {{kLitYear94, 0x10}, {kLitYearA8, 4}, field(0x88, 4)},
        {{0x91ea70, 16}},
        {{0x91ea8c, 16}},
        {city(0x164, 4)},
        {city(0x164, 4)},
        {city(0x1f0, 4)},
        {city(0x1e8, 4), city(0x1f0, 4)},
        {{kLitQueue, 4 + 2000 * 16}},
        {ri::Region(kLitRoutes + kLitRouteSize + 0x142, 1, kLitRouteSize, 231)},
        {ri::Region(kLitEvents + 4, 2, kLitEventSize, 150)},
        {ri::Region(kLitEvents + 4, 2, kLitEventSize, 150), {kLitScan, 1}, {kLitFound, 4}},
        {{kLitTotals, 16}, {kLitBelow, 4}, {kLitType11, 12}, {kLitOther, 4}, army(0x2e, 4)},
        {figure(0x98, 4)},
        {army(0x29, 1)},
        {army(0x6b, 6)},
        {figure(0x138, 4)},
        {{kLitScratch, 0x3f0}},
        {{kLitVariant, 12}, ri::Region(0x5e92b8 + 0xe, 1, 0x14, 0x2f), ri::Region(0x636d38 + 0xe, 1, 0x14, 0x1a),
         ri::Region(0x636be0 + 0xe, 1, 0x14, 0x11), ri::Region(0x635740 + 0xe, 1, 0x14, 0x18),
         ri::Region(0x634c00 + 0xe, 1, 0x14, 0x30), ri::Region(0x6375b0 + 0xe, 1, 0x14, 0x20),
         ri::Region(0x637830 + 0xe, 1, 0x14, 0x30), ri::Region(0x636820 + 0xe, 1, 0x14, 0x30),
         ri::Region(0x6371f0 + 0xe, 1, 0x14, 0x30), ri::Region(0x637098 + 0xe, 1, 0x14, 0x11),
         ri::Region(0x634fc0 + 0xe, 1, 0x14, 0x30)},
        {{kLitYearBlock, 0x120}},
        {{kLitNeighbours, 32}},
        {{kLitNeighbours, 32}},
        {{kLitDelays, 80}},
    };
    for (int f = 0; f < kFnCount; ++f) {
        const ri::Replaced &r = *kRegs[f];
        const R &x = regs[f];
        bool ok = std::strcmp(r.name, kNames[f]) == 0 && r.address == x.address && std::memcmp(r.expect, x.bytes, 8) == 0 &&
                  r.convention.conv == x.conv && r.convention.args == x.args && r.impl.kind == ri::Kind::kStateful &&
                  r.compare.mask == x.mask && r.branches.count == x.marks && r.calls.count == 0 &&
                  r.impl.writeCount == static_cast<int>(want[f].size());
        for (std::size_t k = 0; ok && k < want[f].size(); ++k) {
            const ri::Region &a = r.impl.writes[k];
            ok = a.address == want[f][k].address && a.size == want[f][k].size && a.stride == want[f][k].stride &&
                 a.count == want[f][k].count;
        }
        char line[240];
        std::snprintf(line, sizeof line, "registration: %s 0x%lx, %s %d, stateful, mask 0x%x, %d marks, no callees; its first bytes and declared writes",
                      kNames[f], static_cast<unsigned long>(x.address), x.conv == cd ? "__cdecl" : "__thiscall", x.args,
                      static_cast<unsigned>(x.mask), x.marks);
        Check(ok, line);
        g_all.push_back({&r, nullptr, nullptr, kNames[f], x.address, x.conv, x.args, ri::Kind::kStateful, x.mask, x.marks});
    }

    HouseCases();
    CityCases();
    LegionCases();
    TerrainCases();

    long compared = 0, wrong = 0;
    for (int state = 0; state < 60; ++state) {
        RandomState();
        for (int f = 0; f < kFnCount; ++f) {
            for (int i = 0; i < 2; ++i) {
                ++compared;
                wrong += !Compare(f, RandomArgs(f), nullptr);
            }
        }
    }
    char line[200];
    std::snprintf(line, sizeof line,
                  "random states: %ld calls against the model (result, memory, only the declared bytes written), %ld wrong",
                  compared, wrong);
    Check(wrong == 0, line);
    return End(g_all);
}
