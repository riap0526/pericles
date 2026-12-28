// Two buildings of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that
// send somebody out for goods or with them, written from the disassembly (0x4f70b0, 0x495b20).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), but for the one that closes the five turns (0x495d48), which has no way around it and always ends
// after the fifth. Reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. ecx, edx and the flags are not reproduced.
//
// 0x495b20 hands 0x40ead0 two places of its own: the five dwords of its frame, all -1, and a byte of its argument's
// slot, 0. Here they are two variables; the three bytes after that byte are never read.
#include "games/zeus/reimpl/figure/cart_senders.h"

#include "games/zeus/reimpl/building/market_supply.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

const core::site::Site kGoodTotalOrMarketSite{
    "good_total_or_market", 0x40f890, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0c, 0x85, 0xe0}};

namespace {

using namespace records;

using RoadAccessFn = int(__cdecl *)(int x, int y, int size);
using BuildingCostFn = int(__cdecl *)(int type, int column);
using FindSupplyFn = int(__cdecl *)(int shop, int mode, int *list, unsigned char *flooded, int slot);
using GoodTotalFn = int(__cdecl *)(int good);
using AssignSlotFn = int(__cdecl *)(int figure);
using PairRoadFn = int(__cdecl *)(int x, int y, int direction);

constexpr u32 kFoundY = 0xf13940, kFoundX = 0xf13944; // the road tile 0x4a3b40 and 0x4a3c90 found
constexpr u32 kGoodFourTotal = 0xfeb51c;              // dword
constexpr u32 kGoodsOfTheYear = 0xfe97b4;             // a dword a good, by a number nobody checks
constexpr u32 kGoods = 36;

// The building's fields, from its record's start.
constexpr u32 kOwner = 0x01, kSize = 0x03, kTileX = 0x06, kTileY = 0x08, kType = 0x10, kReach = 0x18;
constexpr u32 kStartX = 0x26, kStartY = 0x28, kLastSent = 0x2a, kBuyer = 0x2c, kDays = 0x32, kLoad = 0x3c;
constexpr u32 kWorkers = 0x40, kGood = 0x43, kStock = 0x74, kDirection = 0xac, kProblem = 0xd3, kIdle = 0xda;
constexpr u32 kBlessed = 0xdb, kMissing = 0xe0;
// The figure's.
constexpr u32 kKind = 0x0a, kCarried = 0x0b, kState = 0x0e, kGoalX = 0x24, kGoalY = 0x26, kWait = 0x36;
constexpr u32 kAction = 0x38, kHome = 0x5a, kGoalBuilding = 0x5e, kAmount = 0x74;
constexpr u32 kWanted = 0x9c, kOrdered = 0xb0, kHeld = 0xc4; // five dwords each

constexpr int kArmament = 0x0f;
constexpr int kLists = 5;

} // namespace

// 0x4f70b0. Marks: 0, 1 not blessed (0x4f70d3); 2, 3 another good than 4 (0x4f70e8); 4, 5 no figure made (0x4f7119).
int __thiscall CorralSendCart(void *, int building)
{
    const u32 at = BuildingAt(building);
    u32 amount = 100;
    if (Byte(at + kBlessed) == 0) { // 0x4f70c9
        Branch(0);
    }
    else {
        Branch(1);
        amount = 400;
        SetByte(at + kBlessed, 0);
    }
    if (Byte(at + kGood) != 4) { // 0x4f70e1
        Branch(2);
    }
    else {
        Branch(3);
        SetDword(kGoodFourTotal, Dword(kGoodFourTotal) + amount);
    }
    const s32 y = SignedWord(at + kStartY);
    const s32 x = SignedWord(at + kStartX);
    const u32 owner = Byte(at + kOwner);
    const int made = core::site::Function<FigureCreateFn>(kFigureCreateSite)(S(owner), 4, x, y, 4, 1); // 0x4f710f
    if (made == 0) {
        Branch(4);
        return 0;
    }
    Branch(5);
    const u32 carried = Byte(at + kGood); // 0x4f711b
    const u32 cart = FigureAt(made);
    SetWord(at + kLastSent, U(made));
    const u32 good = Byte(at + kGood); // 0x4f7135: read again
    SetByte(cart + kAction, 6);
    SetWord(cart + kAmount, amount);
    SetByte(cart + kCarried, carried);
    SetWord(cart + kHome, U(building));
    SetWord(cart + kWait, 0x1e);
    const u32 year = FixedDword(kGoodsOfTheYear + good * 4) + amount; // 0x4f715f
    SetWord(at + kLoad, Word(at + kLoad) - 100u);
    SetFixedDword(kGoodsOfTheYear + good * 4, year);
    return S(good);
}

// 0x495b20. Marks: 0, 1 +0x18 above 0 (0x495b5a); 2, 3 no road (0x495b86); 4, 5 +0xda not 0 (0x495b94); 6, 7 it needs
// no workers (0x495bb0); 8 .. 17 below 100, 75, 50, 25 and 1 percent of them (0x495bcc, 0x495bd8, 0x495be4, 0x495bf0,
// 0x495bfc); 18, 19 not yet (0x495c1c); 20, 21 no buyer noted (0x495c31); 22, 23 his record is free (0x495c49); 24, 25
// it is one of the kind 0x25 (0x495c54); 26, 27 of another kind than 0 (0x495c58); 28, 29 he is this building's
// (0x495c63); 30, 31 the stock above 200 (0x495c79); 32, 33 nothing found (0x495cbf); 34, 35 the city has none
// (0x495db1); 36, 37 no figure made (0x495cea).
int __cdecl ChariotFactorySendBuyer(int building)
{
    int wanted[kLists] = {-1, -1, -1, -1, -1}; // 0x495b2b .. 0x495b3e
    const u32 at = BuildingAt(building);
    if (SignedWord(at + kReach) > 0) { // 0x495b52
        Branch(0);
    }
    else {
        Branch(1);
        SetByte(at + kProblem, 2);
    }
    const RoadAccessFn roadBeside = core::site::Function<RoadAccessFn>(kRoadAccessSite);
    {
        const s32 y = SignedWord(at + kTileY);
        const s32 x = SignedWord(at + kTileX);
        const u32 size = Byte(at + kSize);
        const int road = roadBeside(x, y, S(size)); // 0x495b7c
        if (road == 0) {
            Branch(2);
            return 0;
        }
        Branch(3);
        const u32 idle = Byte(at + kIdle); // 0x495b8c
        if (idle != 0) {
            Branch(4);
            return S(WithLow(U(road), idle));
        }
        Branch(5);
    }
    const s32 needed =
        core::site::Function<BuildingCostFn>(kBuildingCostSite)(SignedWord(at + kType), 5); // 0x495ba4
    if (needed <= 0) {
        Branch(6);
        return needed;
    }
    Branch(7);
    const s32 percent = S(U(SignedWord(at + kWorkers)) * 100u) / needed; // 0x495bc7
    s32 limit;
    if (percent >= 100) {
        Branch(9);
        limit = 2;
    }
    else {
        Branch(8);
        if (percent >= 75) {
            Branch(11);
            limit = 3;
        }
        else {
            Branch(10);
            if (percent >= 50) {
                Branch(13);
                limit = 4;
            }
            else {
                Branch(12);
                if (percent >= 25) {
                    Branch(15);
                    limit = 5;
                }
                else {
                    Branch(14);
                    if (percent < 1) {
                        Branch(16);
                        return percent;
                    }
                    Branch(17);
                    limit = 10;
                }
            }
        }
    }
    const u32 days = (Byte(at + kDays) + 1u) & 0xffu; // 0x495c07
    SetByte(at + kDays, days);
    if (S(days) <= limit) { // 0x495c1a
        Branch(18);
        return S(days);
    }
    Branch(19);

    const u32 noted = Word(at + kBuyer); // 0x495c22
    unsigned char flooded = 0;
    u32 eax = noted;
    if (static_cast<s16>(noted) <= 0) { // 0x495c2e
        Branch(20);
    }
    else {
        Branch(21);
        const s32 number = static_cast<s16>(noted);
        eax = U(number) * 0x184u; // (the way there from the table's start, wherever that is)
        const u32 buyer = FigureAt(number);
        bool his = false;
        if (Byte(buyer + kState) == 0) { // 0x495c42
            Branch(22);
        }
        else {
            Branch(23);
            const u32 kind = Byte(buyer + kKind); // 0x495c4b
            if (kind == 0x25) {
                Branch(24);
                his = true;
            }
            else {
                Branch(25);
                if (kind != 0) { // 0x495c56
                    Branch(26);
                }
                else {
                    Branch(27);
                    his = true;
                }
            }
        }
        if (his) {
            if (SignedWord(buyer + kHome) == building) { // 0x495c61
                Branch(28);
                return S(eax);
            }
            Branch(29);
        }
        SetWord(at + kBuyer, 0); // 0x495c69
    }
    if (SignedWord(at + kStock) > 200) { // 0x495c70
        Branch(30);
        return S(eax);
    }
    Branch(31);
    {
        const s32 y = SignedWord(at + kTileY); // 0x495c7f
        const s32 x = SignedWord(at + kTileX);
        SetByte(at + kDays, 0);
        const u32 size = Byte(at + kSize);
        roadBeside(x, y, S(size)); // 0x495c9f: once more, its answer not looked at
    }
    const int found = core::reimpl::Function<FindSupplyFn>(kMarketFindSupply)(building, 2, wanted, &flooded,
                                                                              kArmament); // 0x495cb3
    if (found <= 0) { // 0x495cbf
        Branch(32);
        const int total = core::site::Function<GoodTotalFn>(kGoodTotalOrMarketSite)(kArmament); // 0x495da7
        if (total == 0) {
            Branch(34);
            return 0;
        }
        Branch(35);
        SetDword(at + kMissing, 2);
        return total;
    }
    Branch(33);
    const s32 y = S(Dword(kFoundY)); // 0x495cc5
    const s32 x = S(Dword(kFoundX));
    const u32 owner = Byte(at + kOwner);
    const int made = core::site::Function<FigureCreateFn>(kFigureCreateSite)(S(owner), 0x25, x, y, 0, 1); // 0x495ce0
    if (made == 0) {
        Branch(36);
        SetDword(at + kMissing, 0);
        return 0;
    }
    Branch(37);
    const u32 buyer = FigureAt(made);
    SetByte(buyer + kAction, 6);
    SetWord(at + kBuyer, U(made));
    SetWord(buyer + kHome, U(building));
    core::reimpl::Function<AssignSlotFn>(kFigureAssignCycleSlot)(made); // 0x495d11: again, now with his building
    SetWord(buyer + kGoalBuilding, U(found));
    for (u32 i = 0; i < kLists; ++i) { // 0x495d20 ..
        SetDword(buyer + kWanted + i * 4, U(wanted[i]));
        SetDword(buyer + kOrdered + i * 4, 0);
        SetDword(buyer + kHeld + i * 4, 0);
    }
    const u32 supplier = BuildingAt(found);
    const u32 direction = Byte(supplier + kDirection);
    const s32 supplierY = SignedWord(supplier + kTileY);
    const s32 supplierX = SignedWord(supplier + kTileX);
    const int road = core::reimpl::Function<PairRoadFn>(kBuildingPairHasRoadAccess)(supplierX, supplierY,
                                                                                    S(direction)); // 0x495d72
    // Without a road there the two are still this building's own: he is sent to where he stands.
    u32 goalX = Word(kFoundX); // 0x495d77
    const u32 goalY = Word(kFoundY);
    SetWord(buyer + kGoalX, goalX);
    SetWord(buyer + kGoalY, goalY);
    SetDword(at + kMissing, 0);
    __asm__("" : "+r"(goalX)); // (moved into ax alone: see WithLow)
    return S((U(road) & 0xffff0000u) | goalX);
}

namespace {

const Region kCartWrites[] = {ZEUS_FIGURE_CREATE_WRITES,   BuildingField(kLastSent, 2), BuildingField(kLoad, 2),
                              BuildingField(kBlessed, 1), {kGoodFourTotal, 4},          {kGoodsOfTheYear, kGoods * 4}};

// What 0x40ead0 writes (kMarketFindSupply): its choices, its two matrices a row at a time (when the rows grow each has
// a place of its own), its counts, the last distance, two bytes of a building, and the search for the distances.
constexpr DWORD kRows = 27, kRowBytes = ::zeus::kBuildingTable.count * 4;
constexpr DWORD kCandidateTile = 0xa3fdc4, kCandidateBuilding = 0xaa9544;
constexpr DWORD kTiles = 228 * 228;
#define ZEUS_ROW(matrix, row) {(matrix) + (row) * kRowBytes, kRowBytes}
#define ZEUS_THREE_ROWS(matrix, row)                                                                                   \
    ZEUS_ROW(matrix, (row) + 0), ZEUS_ROW(matrix, (row) + 1), ZEUS_ROW(matrix, (row) + 2)
#define ZEUS_ALL_ROWS(matrix)                                                                                          \
    ZEUS_THREE_ROWS(matrix, 0), ZEUS_THREE_ROWS(matrix, 3), ZEUS_THREE_ROWS(matrix, 6), ZEUS_THREE_ROWS(matrix, 9),    \
        ZEUS_THREE_ROWS(matrix, 12), ZEUS_THREE_ROWS(matrix, 15), ZEUS_THREE_ROWS(matrix, 18),                         \
        ZEUS_THREE_ROWS(matrix, 21), ZEUS_THREE_ROWS(matrix, 24)

const Region kBuyerWrites[] = {ZEUS_FIGURE_CREATE_WRITES,
                               kFoundTileWrites, // 0x4a3b40, and 0x4a3c90 through it
                               BuildingField(kBuyer, 2),
                               BuildingField(kDays, 1),
                               BuildingField(kProblem, 1),
                               BuildingField(kMissing, 4),
                               {kStorageGoodToGet, 4}, // what 0x4dd0b0's own registration declares; nobody writes it
                               {0xa3fd58, kRows * 4},
                               ZEUS_ALL_ROWS(kCandidateTile),
                               ZEUS_ALL_ROWS(kCandidateBuilding),
                               {0xb12cc4, kRows * 4},
                               {0xf13958, 8},
                               BuildingField(0xa8, 1),
                               BuildingField(0xae, 1),
                               {kRoutingDistanceGrid - 228 * 4, (kTiles + 2 * 228) * 4},
                               {kRoutingQueue, kTiles * 4},
                               {kRoutingSearchCount, 4},
                               {kRoutingDestOffset, 12},
                               {kRoutingFlag, 4}};

#undef ZEUS_ALL_ROWS
#undef ZEUS_THREE_ROWS
#undef ZEUS_ROW

const Callee kCartCallees[] = {Twice(kFigureCreateSite)};
const Callee kBuyerCallees[] = {Twice(kRoadAccessSite),        Twice(kBuildingCostSite),
                                Ours(kMarketFindSupply),       Twice(kGoodTotalOrMarketSite),
                                Twice(kFigureCreateSite),      Ours(kFigureAssignCycleSlot),
                                Ours(kBuildingPairHasRoadAccess)};

} // namespace

const Replaced kCorralSendCart{"corral_cart", 0x4f70b0, {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0x8d}, Thiscall(1),
                               Stateful(&CorralSendCart, kCartWrites), Calls(kCartCallees), Branches(6)};
const Replaced kChariotFactorySendBuyer{"chariot_buyer", 0x495b20, {0x83, 0xec, 0x14, 0x83, 0xc8, 0xff, 0x53, 0x8b},
                                        Cdecl(1), Stateful(&ChariotFactorySendBuyer, kBuyerWrites),
                                        Calls(kBuyerCallees), Branches(38)};

} // namespace zeus::reimpl
