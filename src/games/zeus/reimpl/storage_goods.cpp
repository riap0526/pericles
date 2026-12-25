// The goods of the storage buildings of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Five functions that call each other and the game: putting loads in calls the "does it take more" query and the
// stock ledger; taking loads out calls the ledger. Every game function is called through its address in the game
// (Function), in the original's order and with the original's arguments, so that the comparison's rules for nested
// calls apply. The code follows the original's instructions one by one: every conditional jump of the original has a
// branch mark on each of its sides here, and the comment at each mark gives its address. A side that no input can
// reach has no mark, and its comment says why (the code there is still the original's).
//
// The original does no range check: a building number is multiplied by the record size 0x118 in 32 bits and added to
// the field's address, a good is added to a storage record's address or scaled by 4 onto a ledger's, all in 32 bits.
// That is reproduced: the addresses are computed the same way. A building's record is counted from where the building
// table is now (games/zeus/limit_tables.h) and read or written through At; the storage records and the three stock
// ledgers do not move, and their address is taken as it is, whatever the number (core/hook/site.h AtFixed). Words are
// read with the original's width and sign. eax is returned as the original leaves all of it; ecx, edx and the flags
// are not
// reproduced (no call site reads them after the call).
#include "games/zeus/reimpl/storage_goods.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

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
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}

// A storage record's byte or signed word: the storage table is not moved, so its address is never mapped.
u8 StorageByteAt(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
s32 StorageSignedWordAt(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}

// building * 0x118 as the original computes it (* 7, * 5, * 8), in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 35u * 8u;
}
// The building record's field, the way the original addresses it: Rec(building) + the field's address (counted from
// where the building table is now).
u32 Field(u32 building, DWORD field)
{
    return Rec(building) + kBuildingTable + field;
}
// A storage record's byte per good: good + record * 0x10c + the field's address (edx = record * 67; [good + edx * 4]).
constexpr u32 StorageByte(u32 record, u32 good, DWORD field)
{
    return good + record * 67u * 4u + kStorages + field;
}
// A storage record's word per good: [(good + record * 134) * 2 + the field's address].
constexpr u32 StorageWord(u32 record, u32 good, DWORD field)
{
    return (good + record * 134u) * 2u + kStorages + field;
}
// A ledger's dword: [good * 4 + the ledger].
constexpr u32 Ledger(DWORD ledger, u32 good)
{
    return good * 4u + ledger;
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

using MainFn = int(__cdecl *)(int building);
using AmountFn = int(__cdecl *)(int building, int resource);
using CostFn = int(__cdecl *)(int type, int kind);
using ImageFn = int(__cdecl *)(int space, int tile, int write);
using CountsFn = int(__cdecl *)(int building, int resource);
using RefusesFn = int(__cdecl *)(int building, int amount, int resource);
using StockFn = int(__cdecl *)(int resource, int amount, int building);

// The two stock functions: 0x488a80 adds, 0x488b20 takes off (their code differs only in add / sub).
int Stock(int resource, int amount, int building, bool add)
{
    const MainFn mainFn = core::reimpl::Function<MainFn>(kBuildingMain);
    u32 esi = static_cast<u32>(mainFn(building)); // 0x488a86 .. 0x488a8c
    if (Word(Field(esi, kBuildingType)) != 0x3c) { // 0x488aa0
        Branch(0);
    }
    else {
        Branch(1);
        esi = static_cast<u32>(SignedWord(Field(esi, kBuildingNextPart))); // 0x488aaa
    }
    const u32 edi = static_cast<u32>(resource); // 0x488ab1
    const CountsFn counts = core::site::Function<CountsFn>(kStorageCountsInStock);
    const u32 in = static_cast<u32>(counts(S(esi), S(edi))); // 0x488ab5 .. 0x488abc
    const u32 n = static_cast<u32>(amount);
    if ((in & 0xffu) == 0) { // 0x488abf
        Branch(2);
        const u32 eax = add ? FixedDword(Ledger(kCityStockOther, edi)) + n
                            : FixedDword(Ledger(kCityStockOther, edi)) - n;
        SetFixedDword(Ledger(kCityStockOther, edi), eax); // 0x488b15
        return S(eax);
    }
    Branch(3);
    if (Word(Field(esi, kBuildingType)) != 0x3a) { // 0x488acf
        Branch(4);
        const u32 ecx = add ? FixedDword(Ledger(kCityStockStorehouse, edi)) + n
                            : FixedDword(Ledger(kCityStockStorehouse, edi)) - n;
        SetFixedDword(Ledger(kCityStockStorehouse, edi), ecx); // 0x488afe
        return S(n);                                      // eax is the loads (0x488af1)
    }
    Branch(5);
    const u32 eax = add ? FixedDword(Ledger(kCityStockGranary, edi)) + n
                        : FixedDword(Ledger(kCityStockGranary, edi)) - n;
    SetFixedDword(Ledger(kCityStockGranary, edi), eax); // 0x488ae7
    return S(eax);
}

} // namespace

const core::site::Site kBuildingCostSite{"building_cost", 0x433d50, {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x83, 0xfe, 0x06}};
const core::site::Site kStorageSpaceImage{"storage_space_image", 0x4898c0,
                                          {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04}};
const core::site::Site kStorageCountsInStock{"storage_counts_in_stock", 0x488bc0,
                                             {0x8b, 0x4c, 0x24, 0x04, 0x33, 0xd2, 0x8d, 0x04}};

// 0x488a80.
int __cdecl CityStockAdd(int resource, int amount, int building)
{
    return Stock(resource, amount, building, true);
}

// 0x488b20 (the same instructions as 0x488a80, sub for add: 0x488b85, 0x488b9c, 0x488bb3).
int __cdecl CityStockRemove(int resource, int amount, int building)
{
    return Stock(resource, amount, building, false);
}

// 0x4894e0. eax: the storage record number (a byte) until the result is set in al, so a refusal by the state returns
// 1; after the stock query eax is the stock (plus the loads), and al is set over it.
int __cdecl StorageRefusesGoods(int building, int amount, int resource)
{
    const u32 edi = static_cast<u32>(building);
    const u32 record = Byte(Field(edi, kBuildingStorageRecord)); // 0x4894f3 .. 0x4894f8: zero-extended
    const u16 type = Word(Field(edi, kBuildingType));            // 0x4894fe
    const u32 good = static_cast<u32>(resource);                 // 0x48951d / 0x489542
    bool wide;
    if (type == 0x3d) { // 0x489505
        Branch(0);
        wide = true;
    }
    else {
        Branch(1);
        if (type == 0x3e) { // 0x48950b
            Branch(2);
            wide = true;
        }
        else {
            Branch(3);
            wide = false;
        }
    }
    if (!wide) {
        const u32 state = StorageByteAt(StorageByte(record, good, kStorageGoodState)); // 0x489521
        if (state == 0) { // 0x48952a
            Branch(4);
        }
        else {
            Branch(5);
            if (state - 2u != 0) { // 0x48952f (2 is taken off, then compared with 0)
                Branch(6);
                return 1; // 0x48959e: al alone (eax held the record number, a byte)
            }
            Branch(7);
        }
    }
    else {
        const u32 state = StorageByteAt(StorageByte(record, good, kStorageGoodStateWide)); // 0x489546
        if (state - 5u == 0) { // 0x48954f (5 is taken off, then compared with 0)
            Branch(8);
        }
        else {
            Branch(9);
            if (state - 7u != 0) { // 0x489554 (2 more is taken off: 7 in all)
                Branch(10);
                return 1; // 0x48959e
            }
            Branch(11);
        }
    }
    const u32 ebx = static_cast<u32>(amount);                                   // 0x48955b
    const s32 limit = StorageSignedWordAt(StorageWord(record, good, kStorageGoodLimit)); // 0x48956e
    const AmountFn stock = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
    if (ebx != 0) { // 0x489565 (not taken)
        Branch(12);
        const u32 eax = static_cast<u32>(stock(building, resource)) + ebx; // 0x489578 .. 0x48957d
        if (limit < S(eax)) {                                               // 0x489582
            Branch(13);
            return S((eax & 0xffffff00u) | 1u); // 0x4895a0: al alone
        }
        Branch(14);
        return S(eax & 0xffffff00u); // 0x489588: al alone
    }
    Branch(15);
    const u32 eax = static_cast<u32>(stock(building, resource)); // 0x48958c
    if (limit <= S(eax)) {                                       // 0x489594
        Branch(16);
        return S((eax & 0xffffff00u) | 1u); // 0x4895a0
    }
    Branch(17);
    return S(eax & 0xffffff00u); // 0x48959a
}

// 0x4895b0. The main building's number is kept in the first argument's slot ([esp + 0x18]) and passed to the
// queries and the ledger; the capacity is the first argument's own type's (not the main building's); every load after
// the first starts from the space the last one went into (0x489861).
int __cdecl StorageAddGoods(int building, int resource, int amount)
{
    const MainFn mainFn = core::reimpl::Function<MainFn>(kBuildingMain);
    const RefusesFn refuses = core::reimpl::Function<RefusesFn>(kStorageRefusesGoods);
    const AmountFn stock = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
    const StockFn stockAdd = core::reimpl::Function<StockFn>(kCityStockAdd);
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    const ImageFn image = core::site::Function<ImageFn>(kStorageSpaceImage);
    const u32 good = static_cast<u32>(resource);

    u32 mainB = static_cast<u32>(mainFn(building)); // 0x4895b9 .. 0x4895c4: [esp + 0x18]
    if (Word(Field(mainB, kBuildingType)) != 0x3c) { // 0x4895d7
        Branch(0);
    }
    else {
        Branch(1);
        mainB = static_cast<u32>(SignedWord(Field(mainB, kBuildingNextPart))); // 0x4895e1 .. 0x4895ec
    }
    const u32 record = Byte(Field(mainB, kBuildingStorageRecord)); // 0x489607
    s32 ebp;
    if (Word(Field(mainB, kBuildingType)) != 0x3d) { // 0x48960d
        Branch(2);
        ebp = SignedWord(Field(mainB, kBuildingWord40)); // 0x48964e
    }
    else {
        Branch(3);
        const u32 part = static_cast<u32>(SignedWord(Field(mainB, kBuildingPrevPart))); // 0x489619
        ebp = SignedWord(Field(part, kBuildingWord40));                               // 0x489631
        cost(SignedWord(Field(part, kBuildingType)), 5); // 0x489620 .. 0x489640: the answer is not used
    }
    if (ebp <= 0) { // 0x489655 (signed; not taken)
        Branch(4);
        return 0; // 0x48965c
    }
    Branch(5);
    if (Word(Field(mainB, kBuildingWord4a)) != 0) { // 0x489661 (not taken)
        Branch(6);
        return 0; // 0x48966e
    }
    Branch(7);
    if ((static_cast<u32>(refuses(S(mainB), 0, resource)) & 0xffu) != 0) { // 0x489673 .. 0x489683 (not taken)
        Branch(8);
        return 0; // 0x48968a
    }
    Branch(9);

    // The capacity, by the first argument's type: 8 x 400 for 0x3a, 15 x 400 for 0x3d and 0x3e, else 0xc80.
    const s32 argType = SignedWord(Field(static_cast<u32>(building), kBuildingType)); // 0x48969b
    u32 capacity;
    if (argType == 0x3a) { // 0x4896a3
        Branch(10);
        capacity = 8u * 5u * 5u * 16u; // 0x4896cc; 0x4896d1 .. 0x4896d7: * 5, * 5, * 16
    }
    else {
        Branch(11);
        if (argType <= 0x3c) { // 0x4896a8 (signed)
            Branch(12);
            capacity = 0xc80; // 0x4896b2
        }
        else {
            Branch(13);
            if (argType <= 0x3e) { // 0x4896ad (signed)
                Branch(14);
                // 0x4896b9 .. 0x4896c8: without a jump, 8 when the type is above 0x3e, else 15. The
                // jump just taken leaves eax at most 0x3e, so the count is 15 (no jump here, so it has
                // no mark).
                const u32 spaces = ((static_cast<u32>(argType > 0x3e) - 1u) & 7u) + 8u;
                capacity = spaces * 5u * 5u * 16u; // 0x4896d1 .. 0x4896d7
            }
            else {
                Branch(15);
                capacity = 0xc80; // 0x4896b2
            }
        }
    }

    // The limit the settings give, when the state allows the good. Here the state always allows it: the query above
    // (0x48967b, with 0 loads) answered 0, and it refuses whenever this same byte of the same record is another value
    // (nothing is written in between). So the "another value" sides below have no mark.
    s32 ebpLimit = S(capacity); // 0x4896e1
    const u16 mainType = Word(Field(mainB, kBuildingType)); // 0x4896da
    bool wide;
    if (mainType == 0x3d) { // 0x4896e3
        Branch(16);
        wide = true;
    }
    else {
        Branch(17);
        if (mainType == 0x3e) { // 0x4896e9
            Branch(18);
            wide = true;
        }
        else {
            Branch(19);
            wide = false;
        }
    }
    bool useLimit;
    if (!wide) {
        const u32 state = StorageByteAt(StorageByte(record, good, kStorageGoodState)); // 0x4896ff
        if (state == 0) { // 0x489708
            Branch(20);
            useLimit = true;
        }
        else {
            Branch(21);
            if (state - 2u != 0) { // 0x48970d (2 is taken off): not reached (see above), no mark
                useLimit = false;
            }
            else {
                Branch(22);
                useLimit = true;
            }
        }
    }
    else {
        const u32 state = StorageByteAt(StorageByte(record, good, kStorageGoodStateWide)); // 0x489724
        if (state - 5u == 0) { // 0x48972b (5 is taken off, then compared with 0)
            Branch(23);
            useLimit = true;
        }
        else {
            Branch(24);
            if (state - 7u != 0) { // 0x489730 (2 more is taken off: 7 in all): not reached (see above), no mark
                useLimit = false;
            }
            else {
                Branch(25);
                useLimit = true;
            }
        }
    }
    if (useLimit) {
        ebpLimit = StorageSignedWordAt(StorageWord(record, good, kStorageGoodLimit)); // 0x489742
    }

    // How many to put: all of them, or (when that many is refused) the limit less the stock.
    const u32 n = static_cast<u32>(amount); // 0x48974e esi
    u32 eax;
    if ((static_cast<u32>(refuses(S(mainB), amount, resource)) & 0xffu) != 0) { // 0x489756 .. 0x489761 (not taken)
        Branch(26);
        eax = static_cast<u32>(stock(S(mainB), resource)) + (n - static_cast<u32>(ebpLimit)); // 0x489765 .. 0x489777
    }
    else {
        Branch(27);
        eax = 0; // 0x48977b: the local set to 0 at 0x4895f9
    }
    const u32 count = n - eax; // 0x48977f: [esp + 0x10]
    if (S(count) <= 0) {       // 0x489789
        Branch(28);
        return S(count); // 0x4898ae
    }
    Branch(29);

    u32 from = static_cast<u32>(building); // ebx
    for (u32 put = 0;;) {                  // put: [esp + 0x20]
        u32 at = static_cast<u32>(mainFn(S(from))); // 0x489795 .. 0x48979b
        s32 most = -1;                              // 0x489796
        u32 space = 0;                              // 0x489799
        if (Word(Field(at, kBuildingType)) != 0x3c) { // 0x4897b2
            Branch(30);
        }
        else {
            Branch(31);
            at = static_cast<u32>(SignedWord(Field(at, kBuildingNextPart))); // 0x4897bc
        }
        const s32 type = SignedWord(Field(at, kBuildingType)); // 0x4897d2
        u32 spaces;
        if (type == 0x3a) { // 0x4897d9
            Branch(32);
            spaces = 8; // 0x4897ed
        }
        else {
            Branch(33);
            if (type <= 0x3c) { // 0x4897de (signed)
                Branch(34);
                spaces = 8; // 0x4897ed
            }
            else {
                Branch(35);
                spaces = 15;         // 0x4897e6
                if (type <= 0x3e) {  // 0x4897e3 (signed)
                    Branch(36);
                }
                else {
                    Branch(37);
                    spaces = 8; // 0x4897ed
                }
            }
        }
        // 0x4897f4, to 0x489687: the count was just set to 8 or 15, so that side (the loop not entered)
        // is never taken and has no mark.
        if (S(spaces) <= 0) {
            return 0;
        }
        Branch(38); // the loop is entered
        u32 cur = at;
        for (u32 k = 0;;) { // edi
            const s32 next = SignedWord(Field(cur, kBuildingNextPart)); // 0x4897fc
            if (next <= 0) {                                            // 0x489803 (signed)
                Branch(39);
                return 0; // 0x489687: the chain ends before the count (the loads put so far stay)
            }
            Branch(40);
            cur = static_cast<u32>(next);
            const u16 held = Word(Field(cur, kBuildingResource)); // 0x48981a
            bool open;
            if (held == 0) { // 0x489821
                Branch(41);
                open = true;
            }
            else {
                Branch(42);
                if (static_cast<u32>(static_cast<s32>(static_cast<s16>(held))) != good) { // 0x489829
                    Branch(43);
                    open = false;
                }
                else {
                    Branch(44);
                    open = true;
                }
            }
            if (open) {
                const s16 loads = static_cast<s16>(Word(Field(cur, kBuildingLoads))); // 0x48982f
                if (loads >= 0x190) { // 0x489836 (signed)
                    Branch(45);
                }
                else {
                    Branch(46);
                    if (static_cast<s32>(loads) <= most) { // 0x489840
                        Branch(47);
                    }
                    else {
                        Branch(48);
                        most = loads; // 0x489844
                        space = cur;  // 0x489846
                    }
                }
            }
            ++k;                     // 0x489848
            if (S(k) < S(spaces)) { // 0x489849
                Branch(49);
                continue;
            }
            Branch(50);
            break;
        }
        if (S(space) <= 0) { // 0x48984d
            Branch(51);
            return 0; // 0x489687: no space found (the loads put so far stay)
        }
        Branch(52);
        stockAdd(resource, 1, S(mainB)); // 0x489855 .. 0x489863
        from = space;                   // 0x489861
        SetWord(Field(space, kBuildingResource), static_cast<u16>(good));          // 0x489879
        SetWord(Field(space, kBuildingLoads), static_cast<u16>(Word(Field(space, kBuildingLoads)) + 1u)); // 0x489880
        image(S(space), S(Dword(Field(space, kBuildingMapOffset))), 1);            // 0x489887 .. 0x48988f
        ++put;                                                                      // 0x48989f
        if (S(put) < S(count)) { // 0x4898a0
            Branch(53);
            continue;
        }
        Branch(54);
        return S(count); // 0x4898ac
    }
}

// 0x489cc0. The type is checked once on entry (0x3a, 0x3d, 0x3e); every search after the first starts again from the
// same building, and nothing this function or its callees write in the domain is a building's type, so in the search
// the type is still one of those three: the "0x3c" and "another type" sides there have no mark.
int __cdecl StorageRemoveGoods(int building, int resource, int amount)
{
    const StockFn stockRemove = core::reimpl::Function<StockFn>(kCityStockRemove);
    const ImageFn image = core::site::Function<ImageFn>(kStorageSpaceImage);
    u32 ebp = static_cast<u32>(amount); // 0x489cc5
    if (S(ebp) <= 0) {                  // 0x489cca (not taken)
        Branch(0);
        return 0; // 0x489cd2
    }
    Branch(1);
    const u32 b = static_cast<u32>(building);
    const u32 typeAt = Field(b, kBuildingType); // 0x489cf3: [esp + 0x14]
    const u16 entryType = Word(typeAt);         // 0x489cec
    if (entryType == 0x3a) { // 0x489cf9
        Branch(2);
    }
    else {
        Branch(3);
        if (entryType == 0x3e) { // 0x489d03
            Branch(4);
        }
        else {
            Branch(5);
            if (entryType != 0x3d) { // 0x489d09
                Branch(6);
                return S(ebp); // 0x489e56: the loads asked for
            }
            Branch(7);
        }
    }
    const u32 good = static_cast<u32>(resource); // [esp + 0x20]
    for (;;) {                                   // 0x489d1b
        u32 eax = b;
        u32 fewest = 0x191; // 0x489d25
        u32 space = 0;      // 0x489d1f
        if (Word(typeAt) != 0x3c) { // 0x489d21
            Branch(8);
        }
        else {
            // Not reached: the type is 0x3a, 0x3d or 0x3e (see above); no mark.
            eax = static_cast<u32>(SignedWord(Field(b, kBuildingNextPart))); // 0x489d30
        }
        const s32 type = SignedWord(Field(eax, kBuildingType)); // 0x489d43
        u32 spaces;
        if (type == 0x3a) { // 0x489d4b
            Branch(9);
            spaces = 8; // 0x489d5f
        }
        else {
            Branch(10);
            if (type <= 0x3c) { // 0x489d50: not reached (0x3d or 0x3e here), no mark
                spaces = 8;     // 0x489d5f
            }
            else {
                Branch(11);
                spaces = 15;        // 0x489d58
                if (type <= 0x3e) { // 0x489d55 (signed)
                    Branch(12);
                }
                else {
                    spaces = 8; // 0x489d5f: not reached (0x3d or 0x3e here), no mark
                }
            }
        }
        // The search (0x489d68 .. 0x489dca) runs the count down with no test before it: it is always entered. A next
        // space of 0 or less does not end it: that number is read as the next building the next time round.
        for (;;) {
            eax = static_cast<u32>(SignedWord(Field(eax, kBuildingNextPart))); // 0x489d74
            if (S(eax) <= 0) {                                                 // 0x489d7c
                Branch(13);
            }
            else {
                Branch(14);
                const s32 held = SignedWord(Field(eax, kBuildingResource)); // 0x489d93
                if (static_cast<u32>(held) != good) {                       // 0x489d9a
                    Branch(15);
                }
                else {
                    Branch(16);
                    const s16 loads = static_cast<s16>(Word(Field(eax, kBuildingLoads))); // 0x489d9e
                    if (loads <= 0) { // 0x489da5 (signed)
                        Branch(17);
                    }
                    else {
                        Branch(18);
                        bool full = true;
                        if (good != 0x13) { // 0x489daa
                            Branch(19);
                        }
                        else {
                            Branch(20);
                            if (loads < 0x190) { // 0x489daf (signed)
                                Branch(21);
                                full = false;
                            }
                            else {
                                Branch(22);
                            }
                        }
                        if (full) {
                            if (static_cast<s32>(loads) >= S(fewest)) { // 0x489db9
                                Branch(23);
                            }
                            else {
                                Branch(24);
                                fewest = static_cast<u32>(static_cast<s32>(loads)); // 0x489dbd
                                space = eax;                                         // 0x489dbf
                            }
                        }
                    }
                }
            }
            --spaces;          // 0x489dc5
            if (spaces != 0) { // 0x489dca
                Branch(25);
                continue;
            }
            Branch(26);
            break;
        }
        if (space == 0) { // 0x489dcc
            Branch(27);
            return S(ebp); // 0x489e56
        }
        Branch(28);
        bool again = false; // 0x489ddb
        const s32 loads = SignedWord(Field(space, kBuildingLoads)); // 0x489de6
        if (loads <= S(ebp)) { // 0x489ded (not taken)
            Branch(29);
            stockRemove(resource, loads, S(space));                              // 0x489df1 .. 0x489df7
            ebp -= static_cast<u32>(SignedWord(Field(space, kBuildingLoads)));   // 0x489dfc .. 0x489e03
            SetWord(Field(space, kBuildingLoads), 0);                            // 0x489e0a
            SetWord(Field(space, kBuildingResource), 0);                         // 0x489e13
            if (S(ebp) <= 0) { // 0x489e11
                Branch(30);
            }
            else {
                Branch(31);
                again = true; // 0x489e1c
            }
        }
        else {
            Branch(32);
            stockRemove(resource, S(ebp), S(space)); // 0x489e20 .. 0x489e26
            SetWord(Field(space, kBuildingLoads), static_cast<u16>(Word(Field(space, kBuildingLoads)) -
                                                                   static_cast<u16>(ebp))); // 0x489e2b
            ebp = 0;                                                                        // 0x489e35
        }
        image(S(space), S(Dword(Field(space, kBuildingMapOffset))), 1); // 0x489e37 .. 0x489e41
        if (!again) { // 0x489e49
            Branch(33);
            return S(ebp); // 0x489e57
        }
        Branch(34);
    }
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

// The ledgers: a dword per good from each base. The ledger of 0xfe9844 is 36 goods long (0x90 bytes, to the next
// table); the store and granary ledgers are next to each other (0xfeb2ac + 0x90 = 0xfeb33c). The function that
// recounts the city's stock clears 23 goods of each; the goods the game gives are fewer than 36.
const Region kStockWrites[] = {{kCityStockOther, kCityStockGoods * 4}, {kCityStockStorehouse, 2 * kCityStockGoods * 4}};
static_assert(kCityStockStorehouse + kCityStockGoods * 4 == kCityStockGranary);

// Putting in and taking out: the good and the loads word of every building record (the spaces are building records,
// reached through +0x3a), the ledgers (the stock functions they call), and the tile image cache the original
// storage_space_image writes at the space's tile offset (a tile of the 228 x 228 grid).
const Region kStorageWrites[] = {
    Region(kBuildingTable.address + kBuildingResource, 2, kBuildingTable.size, kBuildingTable.count),
    Region(kBuildingTable.address + kBuildingLoads, 2, kBuildingTable.size, kBuildingTable.count),
    {kCityStockOther, kCityStockGoods * 4},
    {kCityStockStorehouse, 2 * kCityStockGoods * 4},
    {kTileImageCache, kTileImageCacheSize},
};

const Callee kStockCallees[] = {Ours(kBuildingMain), Twice(kStorageCountsInStock)};
const Callee kRefusesCallees[] = {Ours(kBuildingStorageAmount)};
const Callee kAddCallees[] = {Ours(kBuildingMain),         Twice(kBuildingCostSite), Ours(kStorageRefusesGoods),
                              Ours(kBuildingStorageAmount), Ours(kCityStockAdd),      Twice(kStorageSpaceImage)};
const Callee kRemoveCallees[] = {Ours(kCityStockRemove), Twice(kStorageSpaceImage)};

} // namespace

// Pure: no store but the pushes of the registers it keeps; it reads the building and storage records.
const Replaced kStorageRefusesGoods{"storage_refuses_goods", 0x4894e0, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d},
                                    Cdecl(3), Pure(&StorageRefusesGoods), Calls(kRefusesCallees), Branches(18)};
const Replaced kCityStockAdd{"city_stock_add", 0x488a80, {0x8b, 0x44, 0x24, 0x0c, 0x56, 0x57, 0x50, 0xe8}, Cdecl(3),
                             Stateful(&CityStockAdd, kStockWrites), Calls(kStockCallees), Branches(6)};
const Replaced kCityStockRemove{"city_stock_remove", 0x488b20, {0x8b, 0x44, 0x24, 0x0c, 0x56, 0x57, 0x50, 0xe8},
                                Cdecl(3), Stateful(&CityStockRemove, kStockWrites), Calls(kStockCallees),
                                Branches(6)};
const Replaced kStorageAddGoods{"storage_add_goods", 0x4895b0, {0x51, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x56},
                                Cdecl(3), Stateful(&StorageAddGoods, kStorageWrites), Calls(kAddCallees),
                                Branches(55)};
const Replaced kStorageRemoveGoods{"storage_remove_goods", 0x489cc0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                   Cdecl(3), Stateful(&StorageRemoveGoods, kStorageWrites), Calls(kRemoveCallees),
                                   Branches(35)};

} // namespace zeus::reimpl
