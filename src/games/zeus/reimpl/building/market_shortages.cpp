// What an agora is short of in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions: every conditional jump has a mark on each side, each distinct target
// of a jump table one mark; a side the original's own code can never take has none, with the reason at the function.
// Of a pair of marks the first is where the jump is taken: the even one, but the odd one for 21 .. 30 of 0x40d840,
// which follow a table of 15 targets. Reads and writes have the original's width, order and number, and eax is
// returned whole as the original leaves it. A building's record is counted from where the building table is now; the
// caller's tables are read and written at the addresses it gives (core/hook/site.h AtFixed). ecx, edx and the flags
// are not reproduced.
#include "games/zeus/reimpl/building/market_shortages.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/goods_checks.h"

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

s32 SignedWord(u32 address)
{
    return static_cast<s16>(*At<volatile u16>(address));
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
bool Al(int eax)
{
    return (U(eax) & 0xffu) != 0;
}

using OneFn = int(__cdecl *)(int a);
using HasFn = int(__cdecl *)(int v, int unused, const int *list);

constexpr u32 kListed = 5; // the places of a list
constexpr u32 kNone = 0xffffffff;

// The building's fields.
constexpr u32 kType = 0x10;       // word, signed
constexpr u32 kStocks = 0x56;     // words, signed: a stock a slot
constexpr u32 kBuyersSlot = 0xae; // byte: the slot the buyer is sent for

constexpr s32 kFoodEnough = 0x258;
constexpr s32 kGoodEnough = 0xc8;
constexpr s32 kGood11Enough = 0x190;
constexpr s32 kArmamentEnough = 0x12c;

u32 Rec(s32 building)
{
    return U(building) * kBuildingTable.size + kBuildingTable;
}
s32 Stock(u32 rec, u32 slot)
{
    return SignedWord(rec + kStocks + slot * 2);
}
void ClearList(u32 list)
{
    for (u32 i = 0; i < kListed; ++i) {
        SetFixedDword(list + i * 4, kNone);
    }
}

} // namespace

// 0x40d840. The second pass is only reached when the first one ran to the end, so every good's slot is in the list by
// then and 0x40d820 always finds it: 0x40d9ec is always taken (one mark, 52) and 0x40d9ff never reached (none). Marks:
// 0, 1 no goods in play (0x40d86c); 2, 3 an empty entry (0x40d87b); 4, 5 past the table (0x40d885); 6 .. 20 the
// table's targets (0x40d887); 21, 22 the list is full (0x40d901); 23, 24 more goods (0x40d913); 25, 26 no goods in
// play (0x40d927); 27, 28 an empty entry (0x40d942); 29, 30 past the table (0x40d94c); 31 .. 45 its targets
// (0x40d94e); 46, 47 the first entry of the offers is 0 (0x40d9be: that one whatever the slot); 48, 49 600 or more in
// stock (0x40d9d9); 50, 51 more goods (0x40da15); 52 listed already (0x40d9ec).
int __cdecl MarketMissingFoods(int building, const int *offers, int *list)
{
    const HasFn has = core::reimpl::Function<HasFn>(kList5Has);
    const u32 rec = Rec(building);
    const u32 out = Address(list);
    ClearList(out);                 // 0x40d852 .. 0x40d861
    s32 listed = 0;                 // [esp + 0x10]
    s32 count = S(Dword(kGoodsCount)); // edx: 0x40d864
    if (count <= 0) {               // 0x40d86c
        Branch(0);
    }
    else {
        Branch(1);
        for (s32 i = 0;;) {
            const u32 good = Dword(kGoodsList + U(i) * 4); // 0x40d877
            if (good == 0) {                               // 0x40d87b
                Branch(2);
            }
            else {
                Branch(3);
                u32 slot = kNone;
                if (good - 1 > 0x15) { // 0x40d885
                    Branch(4);
                }
                else {
                    Branch(5);
                    switch (good - 1) { // 0x40d887
                    case 6: // 0x40d88e
                        Branch(6);
                        slot = 0;
                        break;
                    case 5: // 0x40d892
                        Branch(7);
                        slot = 1;
                        break;
                    case 4: // 0x40d899
                        Branch(8);
                        slot = 2;
                        break;
                    case 3: // 0x40d8a0
                        Branch(9);
                        slot = 3;
                        break;
                    case 2: // 0x40d8a7
                        Branch(10);
                        slot = 4;
                        break;
                    case 0: // 0x40d8ae
                        Branch(11);
                        slot = 5;
                        break;
                    case 1: // 0x40d8b5
                        Branch(12);
                        slot = 6;
                        break;
                    case 7: // 0x40d8bc
                        Branch(13);
                        slot = 7;
                        break;
                    case 0x14: // 0x40d8c3
                        Branch(14);
                        slot = 8;
                        break;
                    case 0x13: // 0x40d8ca
                        Branch(15);
                        slot = 9;
                        break;
                    case 0xd: // 0x40d8d1
                        Branch(16);
                        slot = 0xa;
                        break;
                    case 0x11: // 0x40d8d8
                        Branch(17);
                        slot = 0xb;
                        break;
                    case 0xe: // 0x40d8df
                        Branch(18);
                        slot = 0xf;
                        break;
                    case 0x15: // 0x40d8e6
                        Branch(19);
                        slot = 0x13;
                        break;
                    default: // 0x40d8ed: 8 .. 0xc, 0xf, 0x10, 0x12
                        Branch(20);
                        break;
                    }
                }
                SetFixedDword(out + U(listed) * 4, slot); // 0x40d8f0
                ++listed;
                if (listed >= S(kListed)) { // 0x40d901
                    Branch(21);
                    return listed;
                }
                Branch(22);
                count = S(Dword(kGoodsCount)); // 0x40d907
            }
            ++i;
            if (i < count) { // 0x40d913
                Branch(23);
                continue;
            }
            Branch(24);
            break;
        }
    }
    if (count <= 0) { // 0x40d927
        Branch(25);
        return S(kNone);
    }
    Branch(26);
    for (s32 i = 0;;) {
        const u32 good = Dword(kGoodsList + U(i) * 4); // 0x40d93d
        if (good == 0) {                               // 0x40d942
            Branch(27);
        }
        else {
            Branch(28);
            u32 slot = kNone;
            if (good - 1 > 0x15) { // 0x40d94c
                Branch(29);
            }
            else {
                Branch(30);
                switch (good - 1) { // 0x40d94e
                case 6: // 0x40d955
                    Branch(31);
                    slot = 0;
                    break;
                case 5: // 0x40d959
                    Branch(32);
                    slot = 1;
                    break;
                case 4: // 0x40d960
                    Branch(33);
                    slot = 2;
                    break;
                case 3: // 0x40d967
                    Branch(34);
                    slot = 3;
                    break;
                case 2: // 0x40d96e
                    Branch(35);
                    slot = 4;
                    break;
                case 0: // 0x40d975
                    Branch(36);
                    slot = 5;
                    break;
                case 1: // 0x40d97c
                    Branch(37);
                    slot = 6;
                    break;
                case 7: // 0x40d983
                    Branch(38);
                    slot = 7;
                    break;
                case 0x14: // 0x40d98a
                    Branch(39);
                    slot = 8;
                    break;
                case 0x13: // 0x40d991
                    Branch(40);
                    slot = 9;
                    break;
                case 0xd: // 0x40d998
                    Branch(41);
                    slot = 0xa;
                    break;
                case 0x11: // 0x40d99f
                    Branch(42);
                    slot = 0xb;
                    break;
                case 0xe: // 0x40d9a6
                    Branch(43);
                    slot = 0xf;
                    break;
                case 0x15: // 0x40d9ad
                    Branch(44);
                    slot = 0x13;
                    break;
                default: // 0x40d9b4: 8 .. 0xc, 0xf, 0x10, 0x12
                    Branch(45);
                    break;
                }
            }
            if (FixedDword(Address(offers)) == 0) { // 0x40d9be
                Branch(46);
            }
            else {
                Branch(47);
                if (Stock(rec, slot) >= kFoodEnough) { // 0x40d9d9 (slot -1: the word before the stocks)
                    Branch(48);
                }
                else {
                    Branch(49);
                    if (!Al(has(S(slot), building, list))) { // 0x40d9ec: always taken (see above)
                        SetFixedDword(out + U(listed) * 4, slot); // 0x40d9f2
                        ++listed;
                        if (listed >= S(kListed)) { // 0x40d9ff
                            return listed;
                        }
                    }
                    else {
                        Branch(52);
                    }
                    count = S(Dword(kGoodsCount)); // 0x40da01
                }
            }
        }
        ++i;
        if (i < count) { // 0x40da15
            Branch(50);
            continue;
        }
        Branch(51);
        return i;
    }
}

// 0x40dae0. There are four goods and the second pass takes none twice, so the list never has five: 0x40db7d, 0x40dbb0,
// 0x40dbe7 and 0x40dc1a are never taken (one mark each, where they are not: 40 .. 43). Marks, for the slots 8, 11, 10
// and 9 in the original's order: 0, 1 a stock that is not 0 (0x40db1b); 2, 3 not on offer (0x40db22); 4 .. 7
// (0x40db37, 0x40db3e); 8 .. 11 (0x40db50, 0x40db57); 12 .. 15 (0x40db69, 0x40db70). Again: 16, 17 not on offer
// (0x40db88); 18, 19 200 or more (0x40db93); 20, 21 listed already (0x40dba3); 22 .. 27 (0x40dbbf, 0x40dbca: 400,
// 0x40dbda); 28 .. 33 (0x40dbf2, 0x40dbfd, 0x40dc0d); 34 .. 39 (0x40dc25, 0x40dc30, 0x40dc40).
int __cdecl MarketMissingGoods(int building, const int *offers, int *list)
{
    const HasFn has = core::reimpl::Function<HasFn>(kList5Has);
    const u32 rec = Rec(building);
    const u32 out = Address(list), offered = Address(offers);
    ClearList(out); // 0x40daf3 .. 0x40dafe
    u32 n = 0;      // esi
    if (Stock(rec, 8) != 0) { // 0x40db1b
        Branch(0);
    }
    else {
        Branch(1);
        if (FixedDword(offered + 8 * 4) == 0) { // 0x40db22
            Branch(2);
        }
        else {
            Branch(3);
            SetFixedDword(out, 8); // 0x40db24
            n = 1;
        }
    }
    if (Stock(rec, 0xb) != 0) { // 0x40db37
        Branch(4);
    }
    else {
        Branch(5);
        if (FixedDword(offered + 0xb * 4) == 0) { // 0x40db3e
            Branch(6);
        }
        else {
            Branch(7);
            SetFixedDword(out + n * 4, 0xb); // 0x40db40
            ++n;
        }
    }
    if (Stock(rec, 0xa) != 0) { // 0x40db50
        Branch(8);
    }
    else {
        Branch(9);
        if (FixedDword(offered + 0xa * 4) == 0) { // 0x40db57
            Branch(10);
        }
        else {
            Branch(11);
            SetFixedDword(out + n * 4, 0xa); // 0x40db59
            ++n;
        }
    }
    if (Stock(rec, 9) != 0) { // 0x40db69
        Branch(12);
    }
    else {
        Branch(13);
        if (FixedDword(offered + 9 * 4) == 0) { // 0x40db70
            Branch(14);
        }
        else {
            Branch(15);
            SetFixedDword(out + n * 4, 9); // 0x40db72
            ++n;
            if (n >= kListed) { // 0x40db7d: never (see above)
                return S(offered);
            }
            Branch(40);
        }
    }
    if (FixedDword(offered + 8 * 4) == 0) { // 0x40db88
        Branch(16);
    }
    else {
        Branch(17);
        if (Stock(rec, 8) >= kGoodEnough) { // 0x40db93
            Branch(18);
        }
        else {
            Branch(19);
            const int found = has(8, building, list); // 0x40db99
            if (Al(found)) {                          // 0x40dba3
                Branch(20);
            }
            else {
                Branch(21);
                SetFixedDword(out + n * 4, 8); // 0x40dba5
                ++n;
                if (n >= kListed) { // 0x40dbb0: never
                    return found;
                }
                Branch(41);
            }
        }
    }
    if (FixedDword(offered + 0xb * 4) == 0) { // 0x40dbbf
        Branch(22);
    }
    else {
        Branch(23);
        if (Stock(rec, 0xb) >= kGood11Enough) { // 0x40dbca
            Branch(24);
        }
        else {
            Branch(25);
            const int found = has(0xb, building, list); // 0x40dbd0
            if (Al(found)) {                            // 0x40dbda
                Branch(26);
            }
            else {
                Branch(27);
                SetFixedDword(out + n * 4, 0xb); // 0x40dbdc
                ++n;
                if (n >= kListed) { // 0x40dbe7: never
                    return found;
                }
                Branch(42);
            }
        }
    }
    if (FixedDword(offered + 0xa * 4) == 0) { // 0x40dbf2
        Branch(28);
    }
    else {
        Branch(29);
        if (Stock(rec, 0xa) >= kGoodEnough) { // 0x40dbfd
            Branch(30);
        }
        else {
            Branch(31);
            const int found = has(0xa, building, list); // 0x40dc03
            if (Al(found)) {                            // 0x40dc0d
                Branch(32);
            }
            else {
                Branch(33);
                SetFixedDword(out + n * 4, 0xa); // 0x40dc0f
                ++n;
                if (n >= kListed) { // 0x40dc1a: never
                    return found;
                }
                Branch(43);
            }
        }
    }
    if (FixedDword(offered + 9 * 4) == 0) { // 0x40dc25
        Branch(34);
        return S(offered);
    }
    Branch(35);
    if (Stock(rec, 9) >= kGoodEnough) { // 0x40dc30
        Branch(36);
        return S(offered);
    }
    Branch(37);
    const int found = has(9, building, list); // 0x40dc36
    if (Al(found)) {                          // 0x40dc40
        Branch(38);
        return found;
    }
    Branch(39);
    SetFixedDword(out + n * 4, 9); // 0x40dc42
    return found;
}

// 0x40dc50. Marks: 0, 1 not an agora (0x40dc90); 2, 3 0x4200f0 says so (0x40dca2); 4, 5 some in stock (0x40dcc5); 6, 7
// none and not on offer (0x40dccb); 8, 9 not on offer (0x40dcd8); 10, 11 300 or more (0x40dce4); 12, 13 listed already
// (0x40dcf3).
int __cdecl MarketMissingArmament(int building, const int *offers, int *list)
{
    const u32 rec = Rec(building);
    const u32 out = Address(list);
    ClearList(out); // 0x40dc5c .. 0x40dc6e
    u32 slot = 0xf; // esi: 0x40dca4
    if (!Al(core::reimpl::Function<OneFn>(kBuildingTypeIsAgora)(SignedWord(rec + kType)))) { // 0x40dc90
        Branch(0);
    }
    else {
        Branch(1);
        if (Al(core::site::Function<OneFn>(kScienceNamesSite)(0))) { // 0x40dca2
            Branch(2);
            slot = 0x13;
        }
        else {
            Branch(3);
        }
    }
    const u32 eax = U(building) * 140u + slot; // 0x40dcb5
    const u32 offer = Address(offers) + slot * 4;
    u32 n = 0;                    // ebp
    if (Stock(rec, slot) != 0) { // 0x40dcc5
        Branch(4);
    }
    else {
        Branch(5);
        if (FixedDword(offer) == 0) { // 0x40dccb
            Branch(6);
            return S(eax);
        }
        Branch(7);
        SetFixedDword(out, slot); // 0x40dccd
        n = 1;
    }
    if (FixedDword(offer) == 0) { // 0x40dcd8
        Branch(8);
        return S(eax);
    }
    Branch(9);
    if (Stock(rec, slot) >= kArmamentEnough) { // 0x40dce4
        Branch(10);
        return S(eax);
    }
    Branch(11);
    const int found = core::reimpl::Function<HasFn>(kList5Has)(S(slot), building, list); // 0x40dce9
    if (Al(found)) {                                                                    // 0x40dcf3
        Branch(12);
        return found;
    }
    Branch(13);
    SetFixedDword(out + n * 4, slot); // 0x40dcf5
    return found;
}

// 0x40e210. Marks: 0, 1 not an agora (0x40e237); 2, 3 0x4200f0 says so (0x40e24a); 4, 5 on offer (0x40e259); 6, 7 none
// in stock (0x40e27a); 8, 9 below 300 (0x40e280).
int __cdecl MarketArmamentSource(int building, const int *offers, const int *sources)
{
    const u32 rec = Rec(building);
    u32 slot = 0xf; // ecx: 0x40e24c
    if (!Al(core::reimpl::Function<OneFn>(kBuildingTypeIsAgora)(SignedWord(rec + kType)))) { // 0x40e237
        Branch(0);
    }
    else {
        Branch(1);
        if (Al(core::site::Function<OneFn>(kScienceNamesSite)(0))) { // 0x40e24a
            Branch(2);
            slot = 0x13;
        }
        else {
            Branch(3);
        }
    }
    if (FixedDword(Address(offers) + slot * 4) != 0) { // 0x40e259
        Branch(4);
    }
    else {
        Branch(5);
        return 0;
    }
    const s32 stock = Stock(rec, slot); // 0x40e26f: read once
    if (stock == 0) {                   // 0x40e27a
        Branch(6);
    }
    else {
        Branch(7);
        if (stock < kArmamentEnough) { // 0x40e280
            Branch(8);
        }
        else {
            Branch(9);
            return 0;
        }
    }
    SetByte(rec + kBuyersSlot, static_cast<u8>(slot)); // 0x40e28b
    return S(FixedDword(Address(sources) + slot * 4)); // 0x40e293
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::StatefulBuffers;
using core::reimpl::Twice;

namespace {

// The game's own address and count (core/reimpl moves them when the table moves).
const Region kSourceWrites[] = {
    {kBuildingTable.address + kBuyersSlot, 1, kBuildingTable.size, kBuildingTable.count}};

const Callee kListCallees[] = {Ours(kList5Has)};
const Callee kArmamentCallees[] = {Ours(kBuildingTypeIsAgora), Twice(kScienceNamesSite), Ours(kList5Has)};
const Callee kSourceCallees[] = {Ours(kBuildingTypeIsAgora), Twice(kScienceNamesSite)};

} // namespace

// The three lists are their callers' own five dwords: no fixed memory written.
const Replaced kMarketMissingFoods{"market_foods", 0x40d840, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x8b, 0x74}, Cdecl(3),
                                   StatefulBuffers(&MarketMissingFoods), Calls(kListCallees), Branches(53)};
const Replaced kMarketMissingGoods{"market_goods", 0x40dae0, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x1c}, Cdecl(3),
                                   StatefulBuffers(&MarketMissingGoods), Calls(kListCallees), Branches(44)};
const Replaced kMarketMissingArmament{"market_arms", 0x40dc50, {0x53, 0x8b, 0x5c, 0x24, 0x10, 0x8b, 0xcb, 0x83},
                                      Cdecl(3), StatefulBuffers(&MarketMissingArmament), Calls(kArmamentCallees),
                                      Branches(14)};
const Replaced kMarketArmamentSource{"market_arms_src", 0x40e210, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04},
                                     Cdecl(3), Stateful(&MarketArmamentSource, kSourceWrites), Calls(kSourceCallees),
                                     Branches(10)};

} // namespace zeus::reimpl
