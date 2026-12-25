// The helpers of the trade caravan and the trade ship of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. The loops test their count at the
// bottom; those the original enters without a test have no marks of their own besides those of their jumps. A side
// the original's own code never takes, or that a callee's answer rules out, has no mark (the comment there says why,
// naming the callee); its code is kept as the original's.
//
// Every game variable is reached through At or, where the original indexes a table that never moves with a number it
// does not check, AtFixed (core/hook/site.h). A record of a table that can move is counted from where the table is now
// (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits (a number outside an
// array reads or writes what the original reads or writes there; no range check is added). Each write has the
// original's width and order, reads and writes interleaved as there. eax is returned as the original leaves it, all 32
// bits; ecx, edx and the flags are not reproduced (no call site reads them). The functions of the game that are still
// the original's are called through their addresses, and so are the replaced ones (so that each runs as the switches
// say).
//
// What the original does that looks unintended is kept: the trader's "can buy" takes the size of a load from its loop
// counter instead of the good (always 100); the share of workers is the cost over the workers for type 0x3d and the
// workers over the cost for the others; the walks along the chain of storage spaces do not stop at a number of 0 or
// less; and the ship's check tests the last space it walked to, not the storage building.
#include "games/zeus/reimpl/trade_helpers.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/storage_goods.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// building * 0x118 as the original computes it (* 7, * 5, * 8), in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 35u * 8u;
}
// figure * 0x184 (* 3, * 32, + the number, * 4).
u32 FigureField(u32 figure, DWORD field)
{
    return figure * 97u * 4u + kFigureTable + field;
}
// storage record * 0x10c (* 33, * 2 + the number, * 4).
constexpr u32 StorageRec(u32 storage)
{
    return storage * 67u * 4u;
}
// trader record * 0x58 (* 11, * 8).
constexpr u32 TraderRec(u32 trader)
{
    return trader * 11u * 8u;
}
// A load of a good: 400 for good 0x13, else 100 (no jump in the original).
constexpr u32 Load(u32 good)
{
    return good == 0x13u ? 400u : 100u;
}

using MainFn = int(__cdecl *)(int building);
using RefusesFn = int(__cdecl *)(int building, int loads, int good);
using QuotaFn = int(__cdecl *)(int building, int figure, int good, int mode, int unused);
using CityGoodFn = int(__cdecl *)(int city, int good);
using CostFn = int(__cdecl *)(int type, int kind);
using AmountFn = int(__cdecl *)(int building, int good);
using MoveFn = int(__cdecl *)(int building, int good, int loads);
using PayFn = int(__cdecl *)(int unused, int good);
using AskFn = int(__cdecl *)(int figure, int building, int city);
using SellToFn = int(__cdecl *)(int figure, int building, int good, int city);
using RoadFn = int(__cdecl *)(int x, int y, int size);

} // namespace

const core::site::Site kCityCanExportSite{"city_can_export_goods", 0x5b92e0,
                                          {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0xc0}};

// 0x5b8e00 (building, figure, good, mode, unused). eax: the main building's record offset when its type is not 0x3d or
// 0x3e (al set to 1), else the trader record's number times 11 (al set to 0 or 1).
int __cdecl TraderQuotaReached(int building, int figure, int good, int mode, int unused)
{
    (void)unused;
    const MainFn mainOf = core::reimpl::Function<MainFn>(kBuildingMain);
    u32 m = U(mainOf(building)); // 0x5b8e05
    if (Word(Rec(m) + kBuildingTable + kBuildingType) != 0x3c) { // 0x5b8e1c, 0x5b8e24
        Branch(0);
    }
    else {
        Branch(1);
        m = U(SignedWord(Rec(m) + kBuildingTable + kBuildingNextPart)); // 0x5b8e26
    }
    const u32 rec = Rec(m);                                    // 0x5b8e2d .. 0x5b8e3c
    const u16 type = Word(rec + kBuildingTable + kBuildingType);   // 0x5b8e3f
    if (type == 0x3e) {                                        // 0x5b8e4a
        Branch(2);
    }
    else {
        Branch(3);
        if (type != 0x3d) { // 0x5b8e50
            Branch(4);
            return S((rec & ~0xffu) | 1u); // 0x5b8eda
        }
        Branch(5);
    }
    const u32 s = Byte(rec + kBuildingTable + kBuildingStorageRecord); // 0x5b8e58
    const u32 g = U(good);
    const s32 limit = FixedSignedWord((g + s * 67u * 2u) * 2u + kStorages + kStorageGoodLimit); // 0x5b8e75
    const u32 t = Byte(FigureField(U(figure), kFigureRecTrader));                          // 0x5b8e8a
    u32 unit = 100;                                                                       // 0x5b8e91
    if (g != 0x13) {                                                                      // 0x5b8e96
        Branch(6);
    }
    else {
        Branch(7);
        unit = 400; // 0x5b8e98
    }
    const u32 eax = t * 11u; // 0x5b8ea4, 0x5b8ea7
    if (U(mode) == 7) {      // 0x5b8ea1, 0x5b8eaa
        Branch(9);
        const s32 count = S(FixedByte(g + eax * 8u + kTraders + kTraderSoldGoods) * unit); // 0x5b8eae, 0x5b8eb5
        if (limit <= count) {                                                       // 0x5b8eba
            Branch(10);
            return S((eax & ~0xffu) | 1u); // 0x5b8eda
        }
        Branch(11);
        return S(eax & ~0xffu); // 0x5b8ebe
    }
    Branch(8);
    const s32 count = S(FixedByte(g + eax * 8u + kTraders + kTraderBoughtGoods) * unit); // 0x5b8ec4, 0x5b8ecb
    if (limit <= count) {                                                         // 0x5b8ed0
        Branch(12);
        return S((eax & ~0xffu) | 1u); // 0x5b8eda
    }
    Branch(13);
    return S(eax & ~0xffu); // 0x5b8ed4
}

// 0x5b8ee0 (figure, building, good, city). The four refusals set only al: the rest of eax is the storage record's
// number times 67, or what the callee left; the last answer is the import test's eax with al set to whether it is not
// 0.
int __cdecl TraderCanSellTo(int figure, int building, int good, int city)
{
    const u32 b = U(building);
    const u32 g = U(good);
    const u32 s = Byte(Rec(b) + kBuildingTable + kBuildingStorageRecord); // 0x5b8ef8
    const u32 eax = s * 67u;                                          // 0x5b8eff .. 0x5b8f08
    if (FixedByte(g + eax * 4u + kStorages + kStorageGoodStateWide) != 6) { // 0x5b8f0b, 0x5b8f13
        Branch(0);
    }
    else {
        Branch(1);
        return S(eax & ~0xffu); // 0x5b8f16
    }
    const RefusesFn refuses = core::reimpl::Function<RefusesFn>(kStorageRefusesGoods);
    const u32 r1 = U(refuses(building, 0, good)); // 0x5b8f1e
    if ((r1 & 0xffu) == 0) {                      // 0x5b8f26, 0x5b8f28
        Branch(2);
    }
    else {
        Branch(3);
        return S(r1 & ~0xffu); // 0x5b8f2b
    }
    const u32 r2 = U(refuses(building, S(Load(g)), good)); // 0x5b8f2f .. 0x5b8f47
    if ((r2 & 0xffu) == 0) {                                // 0x5b8f4f, 0x5b8f51
        Branch(4);
    }
    else {
        Branch(5);
        return S(r2 & ~0xffu); // 0x5b8f54
    }
    const QuotaFn quota = core::reimpl::Function<QuotaFn>(kTraderQuotaReached);
    const u32 r3 = U(quota(building, figure, good, 7, 0)); // 0x5b8f63
    if ((r3 & 0xffu) == 0) {                                 // 0x5b8f6b, 0x5b8f6d
        Branch(6);
    }
    else {
        Branch(7);
        return S(r3 & ~0xffu); // 0x5b8f70
    }
    const CityGoodFn imports = core::reimpl::Function<CityGoodFn>(kCityCanImportGoods);
    const u32 r4 = U(imports(city, good));                 // 0x5b8f7a
    return S((r4 & ~0xffu) | (r4 != 0 ? 1u : 0u));        // 0x5b8f82, 0x5b8f86
}

// 0x5b9930 (city, good).
int __cdecl CityCanImportGoods(int city, int good)
{
    if (S(Dword(kTreasury)) > -2000) { // 0x5b9930, 0x5b993a
        Branch(0);
    }
    else {
        Branch(1);
        return 0; // 0x5b993c
    }
    if (good < 0) { // 0x5b9943, 0x5b9945
        Branch(2);
        return 0; // 0x5b994c
    }
    Branch(3);
    if (good >= 0x17) { // 0x5b9947, 0x5b994a
        Branch(4);
        return 0; // 0x5b994c
    }
    Branch(5);
    const u32 c = U(city) * 143u * 4u + kEmpireCities; // 0x5b994f .. 0x5b995b
    const u32 g = U(good);
    if (FixedByte(c + g + kEmpireCityImports) != 0) { // 0x5b9962, 0x5b9968
        Branch(6);
    }
    else {
        Branch(7);
        return 0; // 0x5b996a
    }
    const u8 traded = FixedByte(c + g + kEmpireCityTraded); // 0x5b996d
    const u8 quota = FixedByte(c + g + kEmpireCityQuota);   // 0x5b9975
    return traded < quota ? 1 : 0;                     // 0x5b9979 .. 0x5b997e
}

// 0x5b9610 (figure, building, city). The building's number is also kept in a local; the original reuses the slot of
// its second argument for the count of spaces (its callers take the arguments off at once).
int __cdecl TraderCanBuyFrom(int figure, int building, int city)
{
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    const u32 b = U(building);
    const u32 rec = Rec(b);                                           // 0x5b961f .. 0x5b962d
    const u32 s = Byte(rec + kBuildingTable + kBuildingStorageRecord);    // 0x5b9630
    const u16 type0 = Word(rec + kBuildingTable + kBuildingType);         // 0x5b963a
    s32 share;
    if (type0 != 0x3d) { // 0x5b9641, 0x5b9645
        Branch(0);
        if (Byte(rec + kBuildingTable + kBuildingByteDa) != 0) { // 0x5b9688, 0x5b9690
            Branch(4);
            return 0; // 0x5b96f5
        }
        Branch(5);
        const s32 c = cost(static_cast<s16>(type0), 5); // 0x5b9692 .. 0x5b9698
        if (c <= 0) {                                    // 0x5b96a2, 0x5b96a4
            Branch(6);
            return 0;
        }
        Branch(7);
        const u32 workers = U(SignedWord(rec + kBuildingTable + kBuildingWord40)); // 0x5b96a6
        share = S(workers * 100u) / c;                                       // 0x5b96ad .. 0x5b96b7
    }
    else {
        Branch(1);
        const u32 p = U(SignedWord(rec + kBuildingTable + kBuildingPrevPart)); // 0x5b9647
        const s32 ptype = SignedWord(Rec(p) + kBuildingTable + kBuildingType); // 0x5b965f
        const s32 den = SignedWord(Rec(p) + kBuildingTable + kBuildingWord40); // 0x5b9666
        const u32 c = U(cost(ptype, 5));                                   // 0x5b966e
        if (den == 0) {                                                    // 0x5b9676, 0x5b9678
            Branch(2);
            return 0;
        }
        Branch(3);
        share = S(c * 100u) / den; // 0x5b967a .. 0x5b9684 (the original faults on 0x80000000 / -1 as this does)
    }
    if (share < 0x32) { // 0x5b96b9, 0x5b96bc
        Branch(8);
        return 0;
    }
    Branch(9);
    const u32 fa = FigureField(U(figure), 0);              // 0x5b96be .. 0x5b96d1
    const u16 type = Word(rec + kBuildingTable + kBuildingType); // 0x5b96c2
    if (Byte(fa + kFigureRecType) == 0x13) {                // 0x5b96d4, 0x5b96db
        Branch(11);
        if (type == 0x3e) { // 0x5b96e1
            Branch(12);
        }
        else {
            Branch(13);
            if (type != 0x3d) { // 0x5b96e7
                Branch(14);
                return 0;
            }
            Branch(15);
        }
        if (Byte(fa + kFigureRecBought) < 8) { // 0x5b96e9, 0x5b96f0
            Branch(16);
        }
        else {
            Branch(17);
            return 0;
        }
    }
    else {
        Branch(10);
        if (type != 0x3d) { // 0x5b96fc, 0x5b9700
            Branch(18);
            return 0;
        }
        Branch(19);
        if (Byte(fa + kFigureRecBought) >= 0xc) { // 0x5b9702, 0x5b9709
            Branch(20);
            return 0;
        }
        Branch(21);
    }
    // 0x5b970b .. 0x5b9735: the type in si is 0x3d or 0x3e here (the tests above let nothing else through and si is
    // not changed in between), so the jumps at 0x5b9711 and 0x5b9716 are never taken, the one at 0x5b9723 always is,
    // and the count is never 0 or less at 0x5b9735: those sides have no mark.
    const s32 t = static_cast<s16>(type);
    u32 spaces;
    if (t == 0x3a) {
        spaces = 8;
    }
    else {
        Branch(22);
        if (t <= 0x3c) {
            spaces = 8;
        }
        else {
            Branch(23);
            spaces = 15; // 0x5b971b
            if (t <= 0x3e) {
                Branch(24);
            }
            else {
                spaces = 8;
            }
        }
    }
    if (S(spaces) <= 0) {
        return 0;
    }
    Branch(25); // the loop is entered
    const CityGoodFn exports = core::site::Function<CityGoodFn>(kCityCanExportSite);
    const QuotaFn quota = core::reimpl::Function<QuotaFn>(kTraderQuotaReached);
    const AmountFn amount = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
    u32 x = b;                           // ebp
    for (u32 i = 0;;) {                  // ebx, 0x5b9731
        x = U(SignedWord(Rec(x) + kBuildingTable + kBuildingNextPart)); // 0x5b9737 .. 0x5b9743
        do {
            if (S(x) <= 0) { // 0x5b974b, 0x5b974d
                Branch(26);
                break;
            }
            Branch(27);
            const u32 xrec = Rec(x);                                        // 0x5b9753 .. 0x5b975f
            if (SignedWord(xrec + kBuildingTable + kBuildingLoads) <= 0) {      // 0x5b9762, 0x5b976a
                Branch(28);
                break;
            }
            Branch(29);
            const s32 g1 = SignedWord(xrec + kBuildingTable + kBuildingResource); // 0x5b976c
            if (exports(city, g1) == 0) {                                     // 0x5b9779, 0x5b9781, 0x5b9783
                Branch(30);
                break;
            }
            Branch(31);
            const s32 g2 = SignedWord(xrec + kBuildingTable + kBuildingResource); // 0x5b9789
            if (FixedByte(U(g2) + StorageRec(s) + kStorages + kStorageGoodStateWide) == 8) { // 0x5b979a, 0x5b97a2
                Branch(32);
                break;
            }
            Branch(33);
            if ((U(quota(S(x), figure, g2, 5, 0)) & 0xffu) != 0) { // 0x5b97af, 0x5b97b7, 0x5b97b9
                Branch(34);
                break;
            }
            Branch(35);
            const s32 g3 = SignedWord(xrec + kBuildingTable + kBuildingResource); // 0x5b97bb
            const u32 unit = Load(i); // 0x5b97c6 .. 0x5b97d7: from the counter, as the original does
            if (amount(building, g3) >= S(unit)) { // 0x5b97dd, 0x5b97e5, 0x5b97e7
                Branch(37);
                return 1; // 0x5b9803
            }
            Branch(36);
        } while (false);
        ++i;                    // 0x5b97ed
        if (S(i) < S(spaces)) { // 0x5b97ee, 0x5b97f0
            Branch(38);
            continue;
        }
        Branch(39);
        return 0; // 0x5b97f9
    }
}

// 0x5b9810 (building, city). The original reuses the slot of its first argument for its counter.
int __cdecl TraderBuyOneLoad(int building, int city)
{
    const u32 rec = Rec(U(building));                              // 0x5b9818 .. 0x5b9826
    const u16 type = Word(rec + kBuildingTable + kBuildingType);       // 0x5b9829
    const u32 s = Byte(rec + kBuildingTable + kBuildingStorageRecord); // 0x5b9830
    if (type == 0x3e) {                                            // 0x5b983a
        Branch(0);
    }
    else {
        Branch(1);
        if (type == 0x3d) { // 0x5b9840
            Branch(2);
        }
        else {
            Branch(3);
            return 0; // 0x5b9845
        }
    }
    if (Byte(rec + kBuildingTable + kBuildingState) == 1) { // 0x5b9849, 0x5b9850
        Branch(4);
    }
    else {
        Branch(5);
        return 0; // 0x5b9855
    }
    const CityGoodFn exports = core::site::Function<CityGoodFn>(kCityCanExportSite);
    const AmountFn amount = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
    const u32 srec = StorageRec(s); // ebp, 0x5b9859 .. 0x5b986b
    const u32 next = srec + kStorages + kStorageExportGood;
    u32 r = 0;    // edi
    u32 unit = 0; // esi
    for (u32 i = 0;;) { // [esp + 0x14], 0x5b985b
        const u8 v = static_cast<u8>(FixedByte(next) + 1u); // 0x5b986e, 0x5b9874
        SetFixedByte(next, v);                              // 0x5b9878
        if (v < 0x17) {                                // 0x5b987e, 0x5b9880
            Branch(6);
        }
        else {
            Branch(7);
            SetFixedByte(next, 1); // 0x5b9882
        }
        r = FixedByte(next); // 0x5b988b
        bool found = false;
        do {
            if (FixedByte(r + srec + kStorages + kStorageGoodStateWide) != 7) { // 0x5b9893, 0x5b989b
                Branch(8);
                break;
            }
            Branch(9);
            if (exports(city, S(r)) == 0) { // 0x5b98a3, 0x5b98ab, 0x5b98ad
                Branch(10);
                break;
            }
            Branch(11);
            unit = Load(r);                           // 0x5b98af .. 0x5b98c0
            if (amount(building, S(r)) >= S(unit)) {  // 0x5b98c6, 0x5b98ce, 0x5b98d0
                Branch(13);
                found = true;
                break;
            }
            Branch(12);
        } while (false);
        if (found) {
            break;
        }
        ++i;            // 0x5b98d6
        if (S(i) < 0x17) { // 0x5b98d7, 0x5b98de
            Branch(14);
            continue;
        }
        Branch(15);
        return 0; // 0x5b98e3
    }
    // 0x5b98e7 is reached only from 0x5b98d0, when building_storage_amount 0x48afa0 answered at least one load (100 for
    // good 0, 0x5b98af .. 0x5b98c0). For good 0 that callee adds nothing: a space whose good is 0 is skipped at 0x48b003
    // and any other good differs from 0 at 0x48b00b, so it answers 0 (0x48afd8). So the good is never 0 here and the
    // jump at 0x5b98e9 is always taken: the other side has no mark (its code is kept as the original's).
    if (r != 0) { // 0x5b98e7, 0x5b98e9
        Branch(16);
    }
    else {
        return 0; // 0x5b98ee
    }
    const MoveFn remove = core::reimpl::Function<MoveFn>(kStorageRemoveGoods);
    remove(building, S(r), S(unit));                  // 0x5b98f5: its answer is not used
    const u32 price = Dword(r * 4u + kGoodsPrice);    // 0x5b98fa
    const u32 money = Dword(kTreasury);               // 0x5b9901
    const u32 income = Dword(kExportIncome);          // 0x5b9907
    SetDword(kTreasury, money + price);               // 0x5b9919
    SetDword(kExportIncome, income + price);          // 0x5b991f
    return S(r);                                      // 0x5b9914
}

// 0x5b9990 (figure, building, city). The original reuses the slot of its second argument for a count.
int __cdecl TraderCanSellInto(int figure, int building, int city)
{
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    const SellToFn sellTo = core::reimpl::Function<SellToFn>(kTraderCanSellTo);
    const u32 b = U(building);                                   // edi
    const u32 rec = Rec(b);                                      // ebp, 0x5b9998 .. 0x5b99a4
    const u16 type0 = Word(rec + kBuildingTable + kBuildingType);    // 0x5b99a7
    s32 share;
    if (type0 != 0x3d) { // 0x5b99ae, 0x5b99b2
        Branch(0);
        if (Byte(rec + kBuildingTable + kBuildingByteDa) != 0) { // 0x5b99f5, 0x5b99fd
            Branch(4);
            return 0; // 0x5b9a63
        }
        Branch(5);
        const s32 c = cost(static_cast<s16>(type0), 5); // 0x5b99ff .. 0x5b9a05
        if (c <= 0) {                                    // 0x5b9a0f, 0x5b9a11
            Branch(6);
            return 0;
        }
        Branch(7);
        const u32 workers = U(SignedWord(rec + kBuildingTable + kBuildingWord40)); // 0x5b9a13
        share = S(workers * 100u) / c;                                       // 0x5b9a1a .. 0x5b9a24
    }
    else {
        Branch(1);
        const u32 p = U(SignedWord(rec + kBuildingTable + kBuildingPrevPart)); // 0x5b99b4
        const s32 den = SignedWord(Rec(p) + kBuildingTable + kBuildingWord40); // 0x5b99cc
        const s32 ptype = SignedWord(Rec(p) + kBuildingTable + kBuildingType); // 0x5b99d3
        const u32 c = U(cost(ptype, 5));                                   // 0x5b99db
        if (den == 0) {                                                    // 0x5b99e3, 0x5b99e5
            Branch(2);
            return 0;
        }
        Branch(3);
        share = S(c * 100u) / den; // 0x5b99e7 .. 0x5b99f1 (the original faults on 0x80000000 / -1 as this does)
    }
    if (share < 0x32) { // 0x5b9a26, 0x5b9a29
        Branch(8);
        return 0;
    }
    Branch(9);
    const u32 fa = FigureField(U(figure), 0); // 0x5b9a2b .. 0x5b9a37
    if (Byte(fa + kFigureRecType) == 0x13) {  // 0x5b9a3a, 0x5b9a41
        Branch(11);
        const u16 type = Word(rec + kBuildingTable + kBuildingType); // 0x5b9a43
        if (type == 0x3e) {                                      // 0x5b9a4e
            Branch(12);
        }
        else {
            Branch(13);
            if (type != 0x3d) { // 0x5b9a54
                Branch(14);
                return 0;
            }
            Branch(15);
        }
        if (SignedWord(fa + kFigureRecSold) < 8) { // 0x5b9a56, 0x5b9a5e
            Branch(16);
        }
        else {
            Branch(17);
            return 0;
        }
    }
    else {
        Branch(10);
        if (Word(rec + kBuildingTable + kBuildingType) != 0x3d) { // 0x5b9a67, 0x5b9a6f
            Branch(18);
            return 0;
        }
        Branch(19);
        if (SignedWord(fa + kFigureRecSold) >= 0xc) { // 0x5b9a71, 0x5b9a79
            Branch(20);
            return 0;
        }
        Branch(21);
    }
    u32 count = 0;                                                  // the second argument's slot, 0x5b9a7d
    const u32 s = Byte(rec + kBuildingTable + kBuildingStorageRecord);  // 0x5b9a85
    for (u32 g = 1;;) {                                             // esi, 0x5b9a8b; entered by the jump to 0x5b9a96
        if ((U(sellTo(figure, building, S(g), city)) & 0xffu) != 0) { // 0x5b9a9e, 0x5b9aa6, 0x5b9aa8
            Branch(23);
            ++count; // 0x5b9aaa
        }
        else {
            Branch(22);
        }
        ++g;               // 0x5b9aae
        if (S(g) < 0x17) { // 0x5b9aaf, 0x5b9ab2
            Branch(24);
            continue;
        }
        Branch(25);
        break;
    }
    if (S(count) <= 0) { // 0x5b9ab8, 0x5b9aba
        Branch(26);
        return 0;
    }
    Branch(27);
    const u32 at = StorageRec(s) + kStorages + kStorageImportGood; // esi, 0x5b9abc .. 0x5b9ad0
    if ((U(sellTo(figure, building, S(U(FixedByte(at))), city)) & 0xffu) != 0) { // 0x5b9ad4 .. 0x5b9ae7
        Branch(29);
    }
    else {
        Branch(28);
        for (u32 k = 1;;) { // ebx, 0x5b9ae9
            const u8 v = static_cast<u8>(FixedByte(at) + 1u); // 0x5b9aee, 0x5b9af4
            SetFixedByte(at, v);                              // 0x5b9af8
            if (v < 0x17) {                              // 0x5b9afe, 0x5b9b00
                Branch(30);
            }
            else {
                Branch(31);
                SetFixedByte(at, 1); // 0x5b9b02
            }
            if ((U(sellTo(figure, building, S(U(FixedByte(at))), city)) & 0xffu) != 0) { // 0x5b9b14 .. 0x5b9b27
                Branch(33);
                break;
            }
            Branch(32);
            ++k;               // 0x5b9b29
            if (S(k) < 0x17) { // 0x5b9b2a, 0x5b9b2d
                Branch(34);
                continue;
            }
            Branch(35);
            return 0; // 0x5b9b32
        }
    }
    // 0x5b9b3a .. 0x5b9b5e: the type is 0x3d or 0x3e here (0x5b9a43 .. 0x5b9a79 let nothing else through; in between
    // only the storage record's rotating byte is written (0x5b9af8, 0x5b9b02), which never falls on a building's type
    // word: their addresses differ by 0x9214f8 + 0x2e - 0x92e658 - 0x10 (- 1 for the type's high byte) + 0x10c *
    // record - 0x118 * building, which is 2 (or 1) modulo 4, never 0; and the callee trader_can_sell_to 0x5b8ee0,
    // called at 0x5b9a9e, 0x5b9add and 0x5b9b1d, writes no memory, nor do its callees 0x4894e0, 0x48afa0, 0x5b8e00,
    // 0x49b920 and 0x5b9930). So the jumps at 0x5b9b44 and 0x5b9b49 are never taken, the one at 0x5b9b53 always is,
    // and the count is never 0 or less at 0x5b9b5e: those sides have no mark.
    const s32 t = SignedWord(rec + kBuildingTable + kBuildingType);
    u32 spaces;
    if (t == 0x3a) {
        spaces = 8;
    }
    else {
        Branch(36);
        if (t <= 0x3c) {
            spaces = 8;
        }
        else {
            Branch(37);
            spaces = 15; // 0x5b9b4e
            if (t <= 0x3e) {
                Branch(38);
            }
            else {
                spaces = 8;
            }
        }
    }
    if (S(spaces) <= 0) {
        return 0;
    }
    Branch(39); // the loop is entered
    u32 x = b;
    for (u32 i = 0;;) { // ebp, 0x5b9b5a
        x = U(SignedWord(Rec(x) + kBuildingTable + kBuildingNextPart)); // 0x5b9b64 .. 0x5b9b70
        do {
            if (S(x) <= 0) { // 0x5b9b78, 0x5b9b7a
                Branch(40);
                break;
            }
            Branch(41);
            const u32 xrec = Rec(x);                                                   // 0x5b9b7c .. 0x5b9b88
            const s16 loads = static_cast<s16>(Word(xrec + kBuildingTable + kBuildingLoads)); // 0x5b9b8b
            if (loads >= 0x190) {                                                      // 0x5b9b92, 0x5b9b97
                Branch(42);
                break;
            }
            Branch(43);
            if (loads == 0) { // 0x5b9b99, 0x5b9b9c
                Branch(44);
                return 1; // 0x5b9bc8
            }
            Branch(45);
            const s32 g = SignedWord(xrec + kBuildingTable + kBuildingResource);       // 0x5b9b9e
            if ((U(sellTo(figure, S(x), g, city)) & 0xffu) != 0) {                 // 0x5b9bad .. 0x5b9bb7
                Branch(47);
                return 1; // 0x5b9bc8
            }
            Branch(46);
        } while (false);
        ++i;                    // 0x5b9bb9
        if (S(i) < S(spaces)) { // 0x5b9bba, 0x5b9bbc
            Branch(48);
            continue;
        }
        Branch(49);
        return 0; // 0x5b9bc1
    }
}

// 0x5b9bd0 (building, city). After a hit of the first search the import test's answer (1) is in eax with the good
// read into al; the good is taken as that byte. A load of good 0x13 returns the constant 0x13 (the same number).
int __cdecl TraderSellOneLoad(int building, int city)
{
    const u32 rec = Rec(U(building));                              // 0x5b9bda .. 0x5b9be6
    const u16 type = Word(rec + kBuildingTable + kBuildingType);       // 0x5b9be9
    const u32 s = Byte(rec + kBuildingTable + kBuildingStorageRecord); // 0x5b9bf0
    if (type == 0x3e) {                                            // 0x5b9bf6, 0x5b9bfa
        Branch(0);
    }
    else {
        Branch(1);
        if (type != 0x3d) { // 0x5b9bfc, 0x5b9c00
            Branch(2);
            return 0; // 0x5b9d95
        }
        Branch(3);
    }
    if (Byte(rec + kBuildingTable + kBuildingState) != 1) { // 0x5b9c06, 0x5b9c0d
        Branch(4);
        return 0;
    }
    Branch(5);
    const CityGoodFn imports = core::reimpl::Function<CityGoodFn>(kCityCanImportGoods);
    const MoveFn add = core::reimpl::Function<MoveFn>(kStorageAddGoods);
    const PayFn pay = core::reimpl::Function<PayFn>(kFinancePayImport);
    const u32 srec = StorageRec(s); // esi, 0x5b9c13 .. 0x5b9c22
    const u32 first = srec + kStorages + kStorageImportGood;
    const u32 second = srec + kStorages + kStorageImportGood2;
    u32 n = 1; // edi, 0x5b9c15
    for (;;) {
        const u32 g = FixedByte(first); // 0x5b9c25, 0x5b9c27
        bool hit = false;
        if (FixedByte(g + srec + kStorages + kStorageGoodStateWide) != 5) { // 0x5b9c2d, 0x5b9c35
            Branch(6);
        }
        else {
            Branch(7);
            if (imports(city, S(g)) != 0) { // 0x5b9c3d, 0x5b9c45, 0x5b9c47
                Branch(9);
                hit = true;
            }
            else {
                Branch(8);
            }
        }
        if (hit) {
            break;
        }
        const u8 v = static_cast<u8>(FixedByte(first) + 1u); // 0x5b9c49, 0x5b9c4f
        SetFixedByte(first, v);                              // 0x5b9c53
        if (v < 0x17) {                                 // 0x5b9c59, 0x5b9c5b
            Branch(10);
        }
        else {
            Branch(11);
            SetFixedByte(first, 1); // 0x5b9c5d
        }
        ++n;               // 0x5b9c64
        if (S(n) < 0x17) { // 0x5b9c65, 0x5b9c68
            Branch(12);
            continue;
        }
        Branch(13);
        return 0; // 0x5b9c6d
    }
    // 0x5b9c71: reached only through the hit above, with the counter 1 .. 22 (the loop goes on only while it is below
    // 23), so the jump at 0x5b9c74 is never taken: that side has no mark.
    if (S(n) >= 0x17) {
        return 0;
    }
    Branch(14);
    u32 r = FixedByte(first); // 0x5b9c7a, 0x5b9c80, 0x5b9c82
    {
        const u8 v = static_cast<u8>(r + 1u); // 0x5b9c88
        SetFixedByte(first, v);                    // 0x5b9c8c
        if (v < 0x17) {                       // 0x5b9c8a, 0x5b9c92
            Branch(15);
        }
        else {
            Branch(16);
            SetFixedByte(first, 1); // 0x5b9c94
        }
    }
    bool paid13 = false;
    bool paid = false;
    if (r != 0x13) { // 0x5b9c9b, 0x5b9c9e
        Branch(17);
        if (add(building, S(r), 0x64) != 0x64) { // 0x5b9ccf, 0x5b9cd7, 0x5b9cda
            Branch(21);
        }
        else {
            Branch(22);
            paid = true;
        }
    }
    else {
        Branch(18);
        if (add(building, S(r), 0x190) != 0x190) { // 0x5b9ca7, 0x5b9caf, 0x5b9cb4
            Branch(19);
        }
        else {
            Branch(20);
            paid13 = true;
        }
    }
    if (!paid && !paid13) {
        for (u32 k = 1;;) { // ebx, 0x5b9ced
            const u8 v = static_cast<u8>(FixedByte(second) + 1u); // 0x5b9cf2, 0x5b9cf8
            SetFixedByte(second, v);                              // 0x5b9cfc
            if (v < 0x17) {                                  // 0x5b9d02, 0x5b9d04
                Branch(23);
            }
            else {
                Branch(24);
                SetFixedByte(second, 1); // 0x5b9d06
            }
            const u32 g = FixedByte(second); // 0x5b9d0d, 0x5b9d0f
            do {
                if (FixedByte(g + srec + kStorages + kStorageGoodStateWide) != 5) { // 0x5b9d15, 0x5b9d1d
                    Branch(25);
                    break;
                }
                Branch(26);
                if (imports(city, S(g)) == 0) { // 0x5b9d25, 0x5b9d2d, 0x5b9d2f
                    Branch(27);
                    break;
                }
                Branch(28);
                r = FixedByte(second); // 0x5b9d31, 0x5b9d37, 0x5b9d39
                const u8 w = static_cast<u8>(r + 1u); // 0x5b9d3f
                SetFixedByte(second, w);                   // 0x5b9d43
                if (w < 0x17) {                       // 0x5b9d41, 0x5b9d49
                    Branch(29);
                }
                else {
                    Branch(30);
                    SetFixedByte(second, 1); // 0x5b9d4b
                }
                if (r != 0x13) { // 0x5b9d52, 0x5b9d55
                    Branch(31);
                    if (add(building, S(r), 0x64) == 0x64) { // 0x5b9d77, 0x5b9d7f, 0x5b9d82
                        Branch(35);
                        paid = true;
                        break;
                    }
                    Branch(36);
                }
                else {
                    Branch(32);
                    if (add(building, S(r), 0x190) == 0x190) { // 0x5b9d5e, 0x5b9d66, 0x5b9d6b
                        Branch(33);
                        paid13 = true;
                        break;
                    }
                    Branch(34); // 0x5b9d71
                }
            } while (false);
            if (paid || paid13) {
                break;
            }
            ++k;               // 0x5b9d88
            if (S(k) < 0x17) { // 0x5b9d89, 0x5b9d8c
                Branch(37);
                continue;
            }
            Branch(38);
            return 0; // 0x5b9d95
        }
    }
    if (paid13) {
        pay(building, 0x13); // 0x5b9cb9
        return 0x13;         // 0x5b9cc1
    }
    pay(building, S(r)); // 0x5b9cde
    return S(r);         // 0x5b9ce6
}

// 0x5b9da0 (unused, good). The money is read before the price.
int __cdecl FinancePayImport(int unused, int good)
{
    (void)unused;
    const u32 money = Dword(kTreasury);                // 0x5b9da4
    const u32 price = FixedDword(U(good) * 4u + kGoodsPrice); // 0x5b9daa
    SetDword(kTreasury, money - price);                // 0x5b9db3
    SetDword(kImportExpense, Dword(kImportExpense) + price); // 0x5b9db9 .. 0x5b9dc1
    return S(price);
}

// 0x5b9e40 (figure, good).
int __cdecl TraderRecordSold(int figure, int good)
{
    const u32 t = TraderRec(Byte(FigureField(U(figure), kFigureRecTrader))); // 0x5b9e4e .. 0x5b9e5b
    SetDword(t + kTraders + kTraderSold, Dword(t + kTraders + kTraderSold) + 1u); // 0x5b9e5e .. 0x5b9e65
    const u32 at = t + U(good) + kTraders + kTraderSoldGoods;
    SetFixedByte(at, static_cast<u8>(FixedByte(at) + 1u)); // 0x5b9e6f .. 0x5b9e78
    const u32 price = FixedDword(U(good) * 4u + kGoodsPrice); // 0x5b9e7f
    SetDword(t + kTraders + kTraderSoldValue, Dword(t + kTraders + kTraderSoldValue) + price); // 0x5b9e86
    return S(t);
}

// 0x5b9e90 (figure, good).
int __cdecl TraderRecordBought(int figure, int good)
{
    const u32 t = TraderRec(Byte(FigureField(U(figure), kFigureRecTrader))); // 0x5b9e9e .. 0x5b9eab
    SetDword(t + kTraders + kTraderBought, Dword(t + kTraders + kTraderBought) + 1u); // 0x5b9eae .. 0x5b9eb5
    const u32 at = t + U(good) + kTraders + kTraderBoughtGoods;
    SetFixedByte(at, static_cast<u8>(FixedByte(at) + 1u)); // 0x5b9ebf .. 0x5b9ec8
    const u32 price = FixedDword(U(good) * 4u + kGoodsPrice); // 0x5b9ecf
    SetDword(t + kTraders + kTraderBoughtValue, Dword(t + kTraders + kTraderBoughtValue) + price); // 0x5b9ed6
    return S(t);
}

// 0x5b8f90 (figure, unused, unused, city, unused). The two "can sell" and "can buy" questions take the city from the
// figure's byte again, the others from the argument. Each pass of the walk only moves the storage record's rotating
// byte on; what it finds is not kept.
int __cdecl CaravanRecheckStorage(int figure, int unused1, int unused2, int city, int unused3)
{
    (void)unused1;
    (void)unused2;
    (void)unused3;
    const CityGoodFn exports = core::site::Function<CityGoodFn>(kCityCanExportSite);
    const CityGoodFn imports = core::reimpl::Function<CityGoodFn>(kCityCanImportGoods);
    const u32 fa = FigureField(U(figure), 0); // edi, 0x5b8f9b .. 0x5b8fa8
    for (u32 r = 1, at = 0;;) {               // ebp, esi
        if (exports(city, S(r)) != 0) {       // 0x5b8fb3, 0x5b8fbb, 0x5b8fbd
            Branch(1);
            SetDword(at + kExportable, 1); // 0x5b8fbf
        }
        else {
            Branch(0);
            SetDword(at + kExportable, 0); // 0x5b8fcb
        }
        if (Byte(fa + kFigureRecBought) < 8) { // 0x5b8fd5, 0x5b8fdc
            Branch(2);
        }
        else {
            Branch(3);
            SetDword(at + kExportable, 0); // 0x5b8fde
        }
        if (city == 0) { // 0x5b8fe8, 0x5b8fea
            Branch(4);
            SetDword(at + kImportable, 0); // 0x5b9006
        }
        else {
            Branch(5);
            if (imports(city, S(r)) != 0) { // 0x5b8fee, 0x5b8ff6, 0x5b8ff8
                Branch(7);
                SetDword(at + kImportable, 1); // 0x5b8ffa
            }
            else {
                Branch(6);
                SetDword(at + kImportable, 0); // 0x5b9006
            }
        }
        if (SignedWord(fa + kFigureRecSold) < 8) { // 0x5b9010, 0x5b9018
            Branch(8);
        }
        else {
            Branch(9);
            SetDword(at + kImportable, 0); // 0x5b901a
        }
        at += 4u;              // 0x5b9024
        ++r;                   // 0x5b9027
        if (S(at) < 0x58) {    // 0x5b9028, 0x5b902b
            Branch(10);
            continue;
        }
        Branch(11);
        break;
    }
    u32 importable = 0; // ecx, 0x5b902d
    for (u32 a = kImportable;;) {
        if (Dword(a) == 1) { // 0x5b9038, 0x5b903b
            Branch(13);
            ++importable; // 0x5b903d
        }
        else {
            Branch(12);
        }
        a += 4u;                          // 0x5b903e
        if (S(a) < S(kImportable + 0x58)) { // 0x5b9041, 0x5b9046
            Branch(14);
            continue;
        }
        Branch(15);
        break;
    }
    const s32 target = SignedWord(fa + kFigureRecBuilding5e); // ebx, 0x5b9048
    const u32 b = U(target);
    const u32 rec = Rec(b); // ebp, 0x5b9057 .. 0x5b9063
    if (Byte(rec + kBuildingTable + kBuildingState) == 1) { // 0x5b9066, 0x5b906d
        Branch(16);
    }
    else {
        Branch(17);
        return 0; // 0x5b9072
    }
    if (Byte(rec + kBuildingTable + kBuildingHasRoad) != 0) { // 0x5b9079, 0x5b9081
        Branch(18);
    }
    else {
        Branch(19);
        return 0; // 0x5b9086
    }
    if (SignedWord(rec + kBuildingTable + kBuildingWord20) > 0) { // 0x5b908d, 0x5b9095
        Branch(20);
    }
    else {
        Branch(21);
        return 0; // 0x5b909a
    }
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    const u16 type0 = Word(rec + kBuildingTable + kBuildingType); // 0x5b90a1
    s32 share;
    if (type0 != 0x3d) { // 0x5b90a8, 0x5b90ac
        Branch(22);
        if (Byte(rec + kBuildingTable + kBuildingByteDa) != 0) { // 0x5b90ef, 0x5b90f7
            Branch(26);
            return 0; // 0x5b9128
        }
        Branch(27);
        const s32 c = cost(static_cast<s16>(type0), 5); // 0x5b90f9 .. 0x5b90ff
        if (c <= 0) {                                    // 0x5b9109, 0x5b910b
            Branch(28);
            return 0;
        }
        Branch(29);
        const u32 workers = U(SignedWord(rec + kBuildingTable + kBuildingWord40)); // 0x5b910d
        share = S(workers * 100u) / c;                                       // 0x5b9114 .. 0x5b911e
    }
    else {
        Branch(23);
        const u32 p = U(SignedWord(rec + kBuildingTable + kBuildingPrevPart)); // 0x5b90ae
        const s32 den = SignedWord(Rec(p) + kBuildingTable + kBuildingWord40); // 0x5b90c6
        const s32 ptype = SignedWord(Rec(p) + kBuildingTable + kBuildingType); // 0x5b90cd
        const u32 c = U(cost(ptype, 5));                                   // 0x5b90d5
        if (den == 0) {                                                    // 0x5b90dd, 0x5b90df
            Branch(24);
            return 0;
        }
        Branch(25);
        share = S(c * 100u) / den; // 0x5b90e1 .. 0x5b90eb (the original faults on 0x80000000 / -1 as this does)
    }
    if (share >= 0x32) { // 0x5b9120, 0x5b9123
        Branch(30);
    }
    else {
        Branch(31);
        return 0; // 0x5b9128
    }
    const AskFn sellInto = core::reimpl::Function<AskFn>(kTraderCanSellInto);
    const AskFn buyFrom = core::reimpl::Function<AskFn>(kTraderCanBuyFrom);
    if (sellInto(figure, target, S(U(Byte(fa + kFigureRecCity)))) != 0) { // 0x5b9135 .. 0x5b9148
        Branch(32);
    }
    else {
        Branch(33);
        const int asked = buyFrom(figure, target, S(U(Byte(fa + kFigureRecCity)))); // 0x5b914c .. 0x5b9155
        if (asked != 0) {                                                          // 0x5b915d, 0x5b915f
            Branch(34);
        }
        else {
            Branch(35);
            return asked; // 0x5b9168: that answer, 0
        }
    }
    const SellToFn sellTo = core::reimpl::Function<SellToFn>(kTraderCanSellTo);
    u32 count = 0;                                                 // [esp + 0x10], 0x5b916b
    const u32 s = Byte(rec + kBuildingTable + kBuildingStorageRecord); // 0x5b9173
    for (u32 g = 1;;) {                                            // esi, 0x5b9179
        if ((U(sellTo(figure, target, S(g), city)) & 0xffu) != 0) { // 0x5b9192, 0x5b919a, 0x5b919c
            Branch(37);
            ++count; // 0x5b919e
        }
        else {
            Branch(36);
        }
        ++g;               // 0x5b91a2
        if (S(g) < 0x17) { // 0x5b91a3, 0x5b91a6
            Branch(38);
            continue;
        }
        Branch(39);
        break;
    }
    // 0x5b91a8 .. 0x5b91c1 and 0x5b9296 .. 0x5b92af: the type here is 0x3d or 0x3e, as the callees guarantee. Only a
    // building of type 0x3d or 0x3e gets a non-zero answer from trader_can_sell_into 0x5b9990 (gates at 0x5b9a4a ..
    // 0x5b9a54 and 0x5b9a67 .. 0x5b9a6f; its only non-zero return is the 1 at 0x5b9bc8) or from trader_can_buy_from
    // 0x5b9610 (gates at 0x5b96dd .. 0x5b9700; its only non-zero return is the 1 at 0x5b9803), and 0x5b9148 / 0x5b915f
    // go on only after such an answer for this building (ebx, ebp = its record). After those gates the callees write
    // nothing but the storage record's byte 0x921526 + 0x10c * record (0x5b9af8, 0x5b9b02), as does the walk below
    // (0x5b921e, 0x5b9228); that byte is 2 modulo 4 and a type word 0x92e668 + 0x118 * building is 0 and 1 modulo 4, so
    // it never falls on the type. 0x5b9990 and 0x5b9610 also write their own argument slots, on the stack, not on the
    // type. trader_can_sell_to 0x5b8ee0, city_can_export_goods 0x5b92e0, trader_quota_reached 0x5b8e00 and
    // building_storage_amount 0x48afa0, called after the gates, write no memory, and neither do the functions they call
    // (0x4894e0, 0x49b920 and 0x5b9930 under 0x5b8ee0; 0x42c9f0 and 0x42c9c0 under 0x5b92e0). So the jumps at
    // 0x5b91b2, 0x5b91b7, 0x5b92a0 and 0x5b92a5 are never taken and those at 0x5b91c1 and 0x5b92af always are: those
    // sides have no mark (their code is kept as the original's).
    const s32 t = SignedWord(rec + kBuildingTable + kBuildingType); // 0x5b91a8
    u32 spaces;
    if (t == 0x3a) { // 0x5b91af, 0x5b91b2
        spaces = 8; // 0x5b91c3
    }
    else {
        Branch(40);
        if (t <= 0x3c) { // 0x5b91b4, 0x5b91b7
            spaces = 8;
        }
        else {
            Branch(41);
            spaces = 15;     // 0x5b91bc
            if (t <= 0x3e) { // 0x5b91b9, 0x5b91c1
                Branch(42);
            }
            else {
                spaces = 8;
            }
        }
    }
    // 0x5b91ca: the count was just set to 8 or 15, so the jump is never taken (no mark on that side; its code is kept
    // as the original's).
    if (S(spaces) > 0) {
        Branch(43); // the walk is entered
        u32 x = b;  // edi
        const u32 at = StorageRec(s) + kStorages + kStorageImportGood;
        for (u32 left = spaces;;) { // [esp + 0x18]
            x = U(SignedWord(Rec(x) + kBuildingTable + kBuildingNextPart)); // 0x5b91d4 .. 0x5b91e6
            do {
                if (importable == 0) { // 0x5b91e0, 0x5b91e4, 0x5b91ee
                    Branch(44);
                    break;
                }
                Branch(45);
                if (count == 0) { // 0x5b91f0, 0x5b91f4, 0x5b91f6
                    Branch(46);
                    break;
                }
                Branch(47);
                if (FixedByte(StorageRec(s) + kStorages + kStorageEmptyAll) != 0) { // 0x5b9205, 0x5b920b, 0x5b920d
                    Branch(48);
                    break;
                }
                Branch(49);
                for (u32 k = 1;;) { // ebx, 0x5b920f
                    const u8 v = static_cast<u8>(FixedByte(at) + 1u); // 0x5b9214, 0x5b921a
                    SetFixedByte(at, v);                              // 0x5b921e
                    if (v < 0x17) {                              // 0x5b9224, 0x5b9226
                        Branch(50);
                    }
                    else {
                        Branch(51);
                        SetFixedByte(at, 1); // 0x5b9228
                    }
                    if ((U(sellTo(figure, S(x), S(U(FixedByte(at))), city)) & 0xffu) != 0) { // 0x5b923a .. 0x5b924d
                        Branch(53);
                        break;
                    }
                    Branch(52);
                    ++k;               // 0x5b924f
                    if (S(k) < 0x17) { // 0x5b9250, 0x5b9253
                        Branch(54);
                        continue;
                    }
                    Branch(55);
                    break;
                }
            } while (false);
            --left;          // 0x5b925d
            if (left != 0) { // 0x5b9262
                Branch(56);
                continue;
            }
            Branch(57);
            break;
        }
    }
    if (Byte(rec + kBuildingTable + kBuildingHasRoad) == 1) { // 0x5b9268, 0x5b926f
        Branch(58);
        const s32 rx = SignedWord(rec + kBuildingTable + kBuildingRoadX); // 0x5b9271
        const s32 ry = SignedWord(rec + kBuildingTable + kBuildingRoadY); // 0x5b9278
        SetDword(kWalkX, U(rx));                                    // 0x5b927f
        SetDword(kWalkY, U(ry));                                    // 0x5b9284
        return target;                                              // 0x5b928a
    }
    Branch(59);
    // The type is 0x3d or 0x3e here too (see at 0x5b91a8 above): the jumps at 0x5b92a0 and 0x5b92a5 are never taken and
    // the one at 0x5b92af always is; those sides have no mark.
    const s32 t2 = SignedWord(rec + kBuildingTable + kBuildingType); // 0x5b9296
    int size;
    if (t2 == 0x3a) { // 0x5b929d, 0x5b92a0
        size = 3; // 0x5b92b1
    }
    else {
        Branch(60);
        if (t2 <= 0x3c) { // 0x5b92a2, 0x5b92a5
            size = 3;
        }
        else {
            Branch(61);
            size = 4;         // 0x5b92aa
            if (t2 <= 0x3e) { // 0x5b92a7, 0x5b92af
                Branch(62);
            }
            else {
                size = 3;
            }
        }
    }
    const RoadFn road = core::site::Function<RoadFn>(kRoadAccessSite);
    const s32 y = SignedWord(rec + kBuildingTable + kBuildingY); // 0x5b92b6
    const s32 x = SignedWord(rec + kBuildingTable + kBuildingX); // 0x5b92bf
    const int found = road(x, y, size);                      // 0x5b92c7
    if (found != 0) {                                        // 0x5b92cf, 0x5b92d1
        Branch(63);
        return target; // 0x5b928a
    }
    Branch(64);
    return found; // 0x5b92da: that answer, 0
}

// 0x5ba3a0 (figure, unused, unused, city, unused). Unlike the caravan's check: a dword that must be above 0 first,
// the ship's own rotating good (a dword, compared signed) moved on at once and in the walk, no test of the city 0
// before the import question, caps of 12, the dock's storage building (+0x3a of the figure's building) asked, no
// share of workers, and the road tile from the building's facing.
int __cdecl ShipRecheckStorage(int figure, int unused1, int unused2, int city, int unused3)
{
    (void)unused1;
    (void)unused2;
    (void)unused3;
    if (S(Dword(kShipTradeOn)) > 0) { // 0x5ba3a0, 0x5ba3a8, 0x5ba3ae
        Branch(0);
    }
    else {
        Branch(1);
        return 0; // 0x5ba3b3
    }
    {
        const u32 v = Dword(kShipImportGood) + 1u; // 0x5ba3ba, 0x5ba3bf
        SetDword(kShipImportGood, v);              // 0x5ba3c3
        if (S(v) < 0x17) {                         // 0x5ba3c0, 0x5ba3c8
            Branch(2);
        }
        else {
            Branch(3);
            SetDword(kShipImportGood, 1); // 0x5ba3ca
        }
    }
    const CityGoodFn exports = core::site::Function<CityGoodFn>(kCityCanExportSite);
    const CityGoodFn imports = core::reimpl::Function<CityGoodFn>(kCityCanImportGoods);
    const u32 fa = FigureField(U(figure), 0); // ebp, 0x5ba3d4 .. 0x5ba3e5
    for (u32 r = 1, at = 0;;) {               // edi, esi
        if (exports(city, S(r)) != 0) {       // 0x5ba3f0, 0x5ba3f8, 0x5ba3fa
            Branch(5);
            SetDword(at + kExportable, 1); // 0x5ba3fc
        }
        else {
            Branch(4);
            SetDword(at + kExportable, 0); // 0x5ba408
        }
        if (Byte(fa + kFigureRecBought) < 0xc) { // 0x5ba412, 0x5ba419
            Branch(6);
        }
        else {
            Branch(7);
            SetDword(at + kExportable, 0); // 0x5ba41b
        }
        if (imports(city, S(r)) != 0) { // 0x5ba427, 0x5ba42f, 0x5ba431
            Branch(9);
            SetDword(at + kImportable, 1); // 0x5ba433
        }
        else {
            Branch(8);
            SetDword(at + kImportable, 0); // 0x5ba43f
        }
        if (SignedWord(fa + kFigureRecSold) < 0xc) { // 0x5ba449, 0x5ba451
            Branch(10);
        }
        else {
            Branch(11);
            SetDword(at + kImportable, 0); // 0x5ba453
        }
        at += 4u;           // 0x5ba45d
        ++r;                // 0x5ba460
        if (S(at) < 0x58) { // 0x5ba461, 0x5ba464
            Branch(12);
            continue;
        }
        Branch(13);
        break;
    }
    u32 importable = 0; // ecx, 0x5ba466
    for (u32 a = kImportable;;) {
        if (Dword(a) == 1) { // 0x5ba471, 0x5ba474
            Branch(15);
            ++importable; // 0x5ba476
        }
        else {
            Branch(14);
        }
        a += 4u;                            // 0x5ba477
        if (S(a) < S(kImportable + 0x58)) { // 0x5ba47a, 0x5ba47f
            Branch(16);
            continue;
        }
        Branch(17);
        break;
    }
    const s32 target = SignedWord(fa + kFigureRecBuilding5e);                  // 0x5ba485
    const u32 brec = Rec(U(target));                                           // ebx, 0x5ba490 .. 0x5ba49c
    const s32 dock = SignedWord(brec + kBuildingTable + kBuildingNextPart);        // esi, 0x5ba49f
    const u32 drec = Rec(U(dock));                                             // edi, 0x5ba4a6 .. 0x5ba4b2
    if (Byte(drec + kBuildingTable + kBuildingState) == 1) { // 0x5ba4b5, 0x5ba4bc
        Branch(18);
    }
    else {
        Branch(19);
        return 0; // 0x5ba4c1
    }
    if (Word(brec + kBuildingTable + kBuildingWord40) != 0) { // 0x5ba4c8, 0x5ba4d0
        Branch(20);
    }
    else {
        Branch(21);
        return 0; // 0x5ba4d5
    }
    const AskFn sellInto = core::reimpl::Function<AskFn>(kTraderCanSellInto);
    const AskFn buyFrom = core::reimpl::Function<AskFn>(kTraderCanBuyFrom);
    if (sellInto(figure, dock, S(U(Byte(fa + kFigureRecCity)))) != 0) { // 0x5ba4e2 .. 0x5ba4f5
        Branch(22);
    }
    else {
        Branch(23);
        const int asked = buyFrom(figure, dock, S(U(Byte(fa + kFigureRecCity)))); // 0x5ba4fd .. 0x5ba506
        if (asked != 0) {                                                        // 0x5ba50e, 0x5ba510
            Branch(24);
        }
        else {
            Branch(25);
            return asked; // 0x5ba519: that answer, 0
        }
    }
    const SellToFn sellTo = core::reimpl::Function<SellToFn>(kTraderCanSellTo);
    u32 count = 0;      // [esp + 0x10], 0x5ba51a
    for (u32 g = 1;;) { // ebp, 0x5ba522
        if ((U(sellTo(figure, dock, S(g), city)) & 0xffu) != 0) { // 0x5ba533, 0x5ba53b, 0x5ba53d
            Branch(27);
            ++count; // 0x5ba53f
        }
        else {
            Branch(26);
        }
        ++g;               // 0x5ba543
        if (S(g) < 0x17) { // 0x5ba544, 0x5ba547
            Branch(28);
            continue;
        }
        Branch(29);
        break;
    }
    // 0x5ba549 .. 0x5ba562: the storage building's type is 0x3d or 0x3e here, as the callees guarantee. Only a building
    // of type 0x3d or 0x3e gets a non-zero answer from trader_can_sell_into 0x5b9990 (gates at 0x5b9a4a .. 0x5b9a54 and
    // 0x5b9a67 .. 0x5b9a6f; its only non-zero return is the 1 at 0x5b9bc8) or from trader_can_buy_from 0x5b9610 (gates
    // at 0x5b96dd .. 0x5b9700; its only non-zero return is the 1 at 0x5b9803), and 0x5ba4f5 / 0x5ba510 go on only after
    // such an answer for this building (esi, edi = its record). After those gates the callees write nothing but the
    // storage record's byte 0x921526 + 0x10c * record (0x5b9af8, 0x5b9b02), which is 2 modulo 4 while a type word
    // 0x92e668 + 0x118 * building is 0 and 1 modulo 4, so it never falls on the type; 0x5b9990 and 0x5b9610 also write
    // their own argument slots, on the stack, not on the type. trader_can_sell_to 0x5b8ee0, city_can_export_goods
    // 0x5b92e0, trader_quota_reached 0x5b8e00 and building_storage_amount 0x48afa0, called after the gates, write no
    // memory, and neither do the functions they call (0x4894e0, 0x49b920 and 0x5b9930 under 0x5b8ee0; 0x42c9f0 and
    // 0x42c9c0 under 0x5b92e0). So the jumps at 0x5ba553 and 0x5ba558 are never taken and the one at 0x5ba562 always
    // is: those sides have no mark (their code is kept as the original's).
    const s32 t = SignedWord(drec + kBuildingTable + kBuildingType); // 0x5ba549
    u32 spaces;
    if (t == 0x3a) { // 0x5ba550, 0x5ba553
        spaces = 8; // 0x5ba564
    }
    else {
        Branch(30);
        if (t <= 0x3c) { // 0x5ba555, 0x5ba558
            spaces = 8;
        }
        else {
            Branch(31);
            spaces = 15;    // 0x5ba55d
            if (t <= 0x3e) { // 0x5ba55a, 0x5ba562
                Branch(32);
            }
            else {
                spaces = 8;
            }
        }
    }
    u32 x = U(dock); // esi
    // 0x5ba56b: the count was just set to 8 or 15, so the jump is never taken (no mark on that side; its code is kept
    // as the original's).
    if (S(spaces) > 0) {
        Branch(33); // the walk is entered
        for (u32 left = spaces;;) { // ebp
            x = U(SignedWord(Rec(x) + kBuildingTable + kBuildingNextPart)); // 0x5ba56f .. 0x5ba57b
            do {
                if (importable == 0) { // 0x5ba583, 0x5ba587, 0x5ba589
                    Branch(34);
                    break;
                }
                Branch(35);
                if (count == 0) { // 0x5ba58b, 0x5ba58f, 0x5ba591
                    Branch(36);
                    break;
                }
                Branch(37);
                for (u32 k = 1;;) { // edi, 0x5ba593
                    u32 v = Dword(kShipImportGood) + 1u; // 0x5ba598, 0x5ba59d
                    SetDword(kShipImportGood, v);        // 0x5ba5a1
                    if (S(v) < 0x17) {                   // 0x5ba59e, 0x5ba5a6
                        Branch(38);
                    }
                    else {
                        Branch(39);
                        v = 1;                        // 0x5ba5a8
                        SetDword(kShipImportGood, v); // 0x5ba5ad
                    }
                    if ((U(sellTo(figure, S(x), S(v), city)) & 0xffu) != 0) { // 0x5ba5be, 0x5ba5c6, 0x5ba5c8
                        Branch(41);
                        break;
                    }
                    Branch(40);
                    ++k;               // 0x5ba5ca
                    if (S(k) < 0x17) { // 0x5ba5cb, 0x5ba5ce
                        Branch(42);
                        continue;
                    }
                    Branch(43);
                    break;
                }
            } while (false);
            --left;          // 0x5ba5d0
            if (left != 0) { // 0x5ba5d1
                Branch(44);
                continue;
            }
            Branch(45);
            break;
        }
    }
    if (S(x) > 0) { // 0x5ba5d3, 0x5ba5d5: the last space walked to, not the storage building
        Branch(46);
    }
    else {
        Branch(47);
        return 0; // 0x5ba5da
    }
    const u8 facing = Byte(brec + kBuildingTable + kBuildingFacing); // 0x5ba5e1
    const s32 bx = SignedWord(brec + kBuildingTable + kBuildingX);
    const s32 by = SignedWord(brec + kBuildingTable + kBuildingY);
    if (facing == 0) { // 0x5ba5e7, 0x5ba5e9
        Branch(49);
        SetDword(kWalkX, U(bx) + 1u); // 0x5ba5eb, 0x5ba5f9, 0x5ba5fd
        SetDword(kWalkY, U(by) - 1u); // 0x5ba5f2, 0x5ba5fb, 0x5ba607
        return target;               // 0x5ba602
    }
    Branch(48);
    if (facing == 1) { // 0x5ba612, 0x5ba614
        Branch(51);
        SetDword(kWalkY, U(by) + 1u); // 0x5ba61d, 0x5ba627, 0x5ba62a
        SetDword(kWalkX, U(bx) + 3u); // 0x5ba616, 0x5ba624, 0x5ba634
        return target;               // 0x5ba62f
    }
    Branch(50);
    if (facing == 2) { // 0x5ba63f, 0x5ba641
        Branch(53);
        SetDword(kWalkX, U(bx) + 1u); // 0x5ba643, 0x5ba655, 0x5ba65c
        SetDword(kWalkY, U(by) + 3u); // 0x5ba64a, 0x5ba657, 0x5ba662
        return target;               // 0x5ba651
    }
    Branch(52);
    SetDword(kWalkX, U(bx) - 1u); // 0x5ba66d, 0x5ba67b, 0x5ba67f
    SetDword(kWalkY, U(by) + 1u); // 0x5ba674, 0x5ba67d, 0x5ba689
    return target;               // 0x5ba684
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// A field of every building.
constexpr Region EveryBuilding(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}

// The trader can buy writes nothing; nor do its callees (building_cost and city_can_export_goods, still the
// original's, read their tables; the two replaced ones are pure). It is registered as stateful all the same, because
// core/reimpl lets a pure registration call only pure replaced functions, not an original run in both sides. A
// stateful registration needs a region: this dword outside the saved game, which only 0x48a580 writes (none of these
// functions reaches it), so declaring it changes nothing in what the comparison sees.
const Region kBuyFromWrites[] = {{kStorageGoodToGet, 4}};
// Buying a load: the storage records' byte +0x30, the money and the export income; and what storage_remove_goods
// declares: the good and the loads word of every building record, the city's three ledgers, the tile image cache.
const Region kBuyOneWrites[] = {Region(kStorages + kStorageExportGood, 1, kStorageSize, kStorageCount),
                                {kTreasury, 4},
                                {kExportIncome, 4},
                                EveryBuilding(kBuildingResource, 2),
                                EveryBuilding(kBuildingLoads, 2),
                                {kCityStockOther, kCityStockGoods * 4},
                                {kCityStockStorehouse, 2 * kCityStockGoods * 4},
                                {kTileImageCache, kTileImageCacheSize}};
// Can sell into: the storage records' byte +0x2e.
const Region kSellIntoWrites[] = {Region(kStorages + kStorageImportGood, 1, kStorageSize, kStorageCount)};
// Selling a load: the storage records' bytes +0x2e and +0x2f, the money and the import expense (finance_pay_import),
// and what storage_add_goods declares (as storage_remove_goods above).
const Region kSellOneWrites[] = {Region(kStorages + kStorageImportGood, 2, kStorageSize, kStorageCount),
                                 {kTreasury, 4},
                                 {kImportExpense, 4},
                                 EveryBuilding(kBuildingResource, 2),
                                 EveryBuilding(kBuildingLoads, 2),
                                 {kCityStockOther, kCityStockGoods * 4},
                                 {kCityStockStorehouse, 2 * kCityStockGoods * 4},
                                 {kTileImageCache, kTileImageCacheSize}};
const Region kPayWrites[] = {{kTreasury, 4}, {kImportExpense, 4}};
// The trader records' fields: the two counts and values, and the two byte arrays (any good).
const Region kSoldWrites[] = {Region(kTraders + kTraderSold, 4, kTraderSize, kTraderCount),
                              Region(kTraders + kTraderSoldGoods, kTraderGoods, kTraderSize, kTraderCount),
                              Region(kTraders + kTraderSoldValue, 4, kTraderSize, kTraderCount)};
const Region kBoughtWrites[] = {Region(kTraders + kTraderBought, 4, kTraderSize, kTraderCount),
                                Region(kTraders + kTraderBoughtGoods, kTraderGoods, kTraderSize, kTraderCount),
                                Region(kTraders + kTraderBoughtValue, 4, kTraderSize, kTraderCount)};
// The caravan's check: the two arrays of 22 dwords, the storage records' byte +0x2e (its own walk and can sell into),
// the two dwords of the road tile (its own and the original road access function's), 0xda2418 with them (declared
// for the road access function, although that function writes only the two dwords: a declared byte that stays as it
// was changes nothing in what is compared), and the dword can buy declares.
const Region kCaravanWrites[] = {{kExportable, kTradeGoods * 4},
                                 {kImportable, kTradeGoods * 4},
                                 Region(kStorages + kStorageImportGood, 1, kStorageSize, kStorageCount),
                                 {kRoadAccessResult, 8},
                                 {kWalkOffset, 4},
                                 {kStorageGoodToGet, 4}};
// The ship's check: the ship's rotating good, the two arrays, the two dwords of the road tile, and what can sell into
// (the storage records' byte +0x2e) and can buy declare.
const Region kShipWrites[] = {{kShipImportGood, 4},
                              {kExportable, kTradeGoods * 4},
                              {kImportable, kTradeGoods * 4},
                              Region(kStorages + kStorageImportGood, 1, kStorageSize, kStorageCount),
                              {kRoadAccessResult, 8},
                              {kStorageGoodToGet, 4}};

const Callee kQuotaCallees[] = {Ours(kBuildingMain)};
const Callee kSellToCallees[] = {Ours(kStorageRefusesGoods), Ours(kTraderQuotaReached), Ours(kCityCanImportGoods)};
const Callee kBuyFromCallees[] = {Twice(kBuildingCostSite), Twice(kCityCanExportSite), Ours(kTraderQuotaReached),
                                  Ours(kBuildingStorageAmount)};
const Callee kBuyOneCallees[] = {Twice(kCityCanExportSite), Ours(kBuildingStorageAmount), Ours(kStorageRemoveGoods)};
const Callee kSellIntoCallees[] = {Twice(kBuildingCostSite), Ours(kTraderCanSellTo)};
const Callee kSellOneCallees[] = {Ours(kCityCanImportGoods), Ours(kStorageAddGoods), Ours(kFinancePayImport)};
const Callee kCaravanCallees[] = {Twice(kCityCanExportSite), Ours(kCityCanImportGoods), Twice(kBuildingCostSite),
                                  Ours(kTraderCanSellInto),  Ours(kTraderCanBuyFrom),   Ours(kTraderCanSellTo),
                                  Twice(kRoadAccessSite)};
const Callee kShipCallees[] = {Twice(kCityCanExportSite), Ours(kCityCanImportGoods), Ours(kTraderCanSellInto),
                               Ours(kTraderCanBuyFrom), Ours(kTraderCanSellTo)};

} // namespace

// Pure: no store but the pushes of the registers they keep; the replaced functions they call are pure.
const Replaced kTraderQuotaReached{"trader_quota_reached", 0x5b8e00, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x16, 0x2b},
                                   Cdecl(5), Pure(&TraderQuotaReached), Calls(kQuotaCallees), Branches(14)};
const Replaced kTraderCanSellTo{"trader_can_sell_to", 0x5b8ee0, {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x33, 0xc9, 0x57},
                                Cdecl(4), Pure(&TraderCanSellTo), Calls(kSellToCallees), Branches(8)};
const Replaced kCityCanImportGoods{"city_can_import_goods", 0x5b9930, {0x81, 0x3d, 0x64, 0x6a, 0xfe, 0x00, 0x30, 0xf8},
                                   Cdecl(2), Pure(&CityCanImportGoods), Branches(8)};
const Replaced kTraderCanBuyFrom{"trader_can_buy_from", 0x5b9610, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                 Cdecl(3), Stateful(&TraderCanBuyFrom, kBuyFromWrites), Calls(kBuyFromCallees),
                                 Branches(40)};
const Replaced kTraderBuyOneLoad{"trader_buy_one_load", 0x5b9810, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x55, 0x33, 0xc9},
                                 Cdecl(2), Stateful(&TraderBuyOneLoad, kBuyOneWrites), Calls(kBuyOneCallees),
                                 Branches(17)};
const Replaced kTraderCanSellInto{"trader_can_sell_into", 0x5b9990, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x18},
                                  Cdecl(3), Stateful(&TraderCanSellInto, kSellIntoWrites), Calls(kSellIntoCallees),
                                  Branches(50)};
const Replaced kTraderSellOneLoad{"trader_sell_one_load", 0x5b9bd0, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x33, 0xc9},
                                  Cdecl(2), Stateful(&TraderSellOneLoad, kSellOneWrites), Calls(kSellOneCallees),
                                  Branches(39)};
const Replaced kFinancePayImport{"finance_pay_import", 0x5b9da0, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x0d, 0x64, 0x6a},
                                 Cdecl(2), Stateful(&FinancePayImport, kPayWrites), Branches(0)};
const Replaced kTraderRecordSold{"trader_record_sold", 0x5b9e40, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                 Cdecl(2), Stateful(&TraderRecordSold, kSoldWrites), Branches(0)};
const Replaced kTraderRecordBought{"trader_record_bought", 0x5b9e90, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                   Cdecl(2), Stateful(&TraderRecordBought, kBoughtWrites), Branches(0)};
const Replaced kCaravanRecheckStorage{"caravan_recheck_storage", 0x5b8f90,
                                      {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x14, 0x53}, Cdecl(5),
                                      Stateful(&CaravanRecheckStorage, kCaravanWrites), Calls(kCaravanCallees),
                                      Branches(65)};
const Replaced kShipRecheckStorage{"ship_recheck_storage", 0x5ba3a0, {0xa1, 0xec, 0x2c, 0x78, 0x00, 0x83, 0xec, 0x0c},
                                   Cdecl(5), Stateful(&ShipRecheckStorage, kShipWrites), Calls(kShipCallees),
                                   Branches(54)};

} // namespace zeus::reimpl
