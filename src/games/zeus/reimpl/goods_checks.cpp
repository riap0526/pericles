// Eight small functions of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// around goods, the agora, storage and production, written from its disassembly.
//
// Every game variable is reached through At with the game's addresses; a building's fields through the building
// table's current place (it may have moved); the storage records, which do not move, at the address itself whatever
// the record number (core/hook/site.h AtFixed). An argument that points to memory (the caller's list, the two tables
// the agora's caller hands in, this of 0x4a98c0) is read where it points, as the original does: it is already an
// address of the running game. The arithmetic is kept in 32 bits as the original's (a building number or index
// outside its table is read where the original reads it). Writes are made in the width and order the original makes
// them. eax is
// returned whole, as the original leaves it: where the original sets only al, the rest is what its own arithmetic or
// callee left there; ecx, edx and the flags are not reproduced. Each conditional jump of the original has a mark on
// either side (numbered in the order of the code here, not by taken or not; the comment gives the jump's address) and
// each distinct target of a jump table one mark; a side the original's own code can never take has none, with the
// reason at that place.
#include "games/zeus/reimpl/goods_checks.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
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
using s64 = std::int64_t;
using u64 = std::uint64_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}

// Memory an argument points to: an address the running game already holds (no table moves it again).
u8 PointedByte(u32 address)
{
    return *reinterpret_cast<const volatile u8 *>(static_cast<std::uintptr_t>(address));
}
u32 PointedDword(u32 address)
{
    return *reinterpret_cast<const volatile u32 *>(static_cast<std::uintptr_t>(address));
}
u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
constexpr s32 SignedWord(u16 v)
{
    return static_cast<s16>(v);
}

// The high dword of a signed 32 x 32 product.
s32 MulHigh(s32 a, s32 b)
{
    return static_cast<s32>(static_cast<u32>(static_cast<u64>(static_cast<s64>(a) * b) >> 32));
}

// A signed division in 32 bits, as the original's: a divisor of 0, and 0x80000000 divided by -1, fault there
// and here too (kept a run-time division so that no faulting case is folded away).
s32 Divide(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor;
    volatile s32 q = dividend / d;
    return q;
}

// The goods list the agora's restock flags go through (not in the saved game).
constexpr DWORD kGoodsListCount = 0x10dfda8; // dword, signed
constexpr DWORD kRestockList = 0x10dfdac;      // dwords
// A good's stock slot by the jump tables at 0x40df84, 0x40dfdc and 0x40e034 (the same 22 entries, good - 1); -1 for a
// good they do not know.
constexpr s32 kSlotOfGood[22] = {5, 6, 4, 3, 2, 1, 0, 7, -1, -1, -1, -1, -1, 0xa, 0xf, -1, -1, 0xb, -1, 9, 8, 0x13};

// The day's count (0 at the start of a day) and the start of the five goods' table of 0x40cd00 (52 bytes a record, the
// good at +0xc; 0x5e86b0 the fifth record's other version).
constexpr DWORD kDayCount = 0x91ec0c;
constexpr DWORD kGoodsTable = 0x5e8578, kGoodsTableRecord = 52, kGoodsTableGood = 0xc, kGoodsTableOther = 0x5e86b0;

// The storage records (they do not move), the highest one in use, and a scenario flag that shuts out the type 0x39.
constexpr DWORD kStoreRecords = 0x9214f8, kStoreSize = 0x10c;
constexpr DWORD kStoreHighest = 0x91ebf0; // dword, signed; read again at every record
constexpr DWORD kStoreNoMarkets = 0x902c0c;
// A storage record's fields.
constexpr DWORD kStoreBuilding = 0x04; // word, signed: the building it is linked to
constexpr DWORD kStoreInUse = 0x08;    // byte
constexpr DWORD kStoreGoodState = 0x0a; // byte a good: 0 and 2 take it (type 0x39)
constexpr DWORD kStoreGoodLimit = 0x34; // word a good, signed
constexpr DWORD kStoreGoodWanted = 0xc4; // byte a good: 7 takes it (types 0x3d, 0x3e)

// The building's fields.
constexpr DWORD kType = 0x10;          // word, signed
constexpr DWORD kRisk = 0x14;          // byte, compared as a whole dword with the argument
constexpr DWORD kEntry = 0x20;         // word, signed
constexpr DWORD kLinked = 0x38;        // word, signed: another building
constexpr DWORD kWorkers = 0x40;       // word, signed
constexpr DWORD kActive = 0x44;        // byte
constexpr DWORD kProgress = 0x54;      // word, signed
constexpr DWORD kStock = 0x56;         // words, signed: the stock slots (-1 .. 0x13 by a good's slot)
constexpr DWORD kStock8 = 0x66, kStock9 = 0x68, kStock10 = 0x6a, kStock11 = 0x6c; // stock slots 8 .. 11
constexpr DWORD kAgoraSlot = 0xae;     // byte
constexpr DWORD kSeasonFlags = 0xb7;   // byte
constexpr DWORD kBeingBuilt = 0xda;    // byte
constexpr DWORD kStoreSpace = 0x114;   // word, signed
constexpr DWORD kStoreSpaceUsed = 0x116; // word, signed

constexpr DWORD kCostKind = 5; // building_cost's second argument here

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using ThreeFn = int(__cdecl *)(int a, int b, int c);
using MethodFn = int(__thiscall *)(void *self, int a);

u32 BuildingAt(s32 building)
{
    return U(building) * kBuildingTable.size + kBuildingTable;
}

} // namespace

const core::site::Site kBuildingIsFarmSite{"building_is_farm_4a9680", 0x4a9680,
                                           {0x8b, 0x54, 0x24, 0x04, 0x8d, 0x04, 0xd5, 0x00}};

// 0x40d820. The loop runs at least once and tests at its end (no way around it). eax: the place found (below 5) with
// al set to 1, or 5 with al cleared: 1 or 0 either way. Marks: 0, 1 the value found (0x40d82c); 2, 3 the next of the
// five (0x40d835).
int __cdecl List5Has(int v, int /*unused*/, const int *p)
{
    u32 at = Address(p);
    s32 i = 0;
    for (;;) {
        if (PointedDword(at) == U(v)) { // 0x40d82a, 0x40d82c
            Branch(0);
            return 1;
        }
        Branch(1);
        ++i;
        at += 4;
        if (i < 5) { // 0x40d835
            Branch(2);
            continue;
        }
        Branch(3);
        return 0;
    }
}

namespace {

// One good of the list through the first table (0x40dd5a .. 0x40ddc6). Marks 12, 13 past the table (0x40dd5e); 14 ..
// 28 its fifteen targets.
s32 RestockSlotA(u32 good)
{
    const u32 index = good - 1u;
    if (index > 0x15u) { // 0x40dd5e (unsigned)
        Branch(12);
        return -1; // 0x40ddc6
    }
    Branch(13);
    const s32 k = kSlotOfGood[index]; // 0x40dd60
    switch (k) {
    case 0: Branch(14); break;   // 0x40dd67
    case 1: Branch(15); break;   // 0x40dd6b
    case 2: Branch(16); break;   // 0x40dd72
    case 3: Branch(17); break;   // 0x40dd79
    case 4: Branch(18); break;   // 0x40dd80
    case 5: Branch(19); break;   // 0x40dd87
    case 6: Branch(20); break;   // 0x40dd8e
    case 7: Branch(21); break;   // 0x40dd95
    case 8: Branch(22); break;   // 0x40dd9c
    case 9: Branch(23); break;   // 0x40dda3
    case 0xa: Branch(24); break; // 0x40ddaa
    case 0xb: Branch(25); break; // 0x40ddb1
    case 0xf: Branch(26); break; // 0x40ddb8
    case 0x13: Branch(27); break; // 0x40ddbf
    default: Branch(28); break;  // 0x40ddc6
    }
    return k;
}
// The second table (0x40de26 .. 0x40de92). Marks 37, 38 past it (0x40de2a); 39 .. 53 its targets.
s32 RestockSlotB(u32 good)
{
    const u32 index = good - 1u;
    if (index > 0x15u) { // 0x40de2a (unsigned)
        Branch(37);
        return -1; // 0x40de92
    }
    Branch(38);
    const s32 k = kSlotOfGood[index]; // 0x40de2c
    switch (k) {
    case 0: Branch(39); break;   // 0x40de33
    case 1: Branch(40); break;   // 0x40de37
    case 2: Branch(41); break;   // 0x40de3e
    case 3: Branch(42); break;   // 0x40de45
    case 4: Branch(43); break;   // 0x40de4c
    case 5: Branch(44); break;   // 0x40de53
    case 6: Branch(45); break;   // 0x40de5a
    case 7: Branch(46); break;   // 0x40de61
    case 8: Branch(47); break;   // 0x40de68
    case 9: Branch(48); break;   // 0x40de6f
    case 0xa: Branch(49); break; // 0x40de76
    case 0xb: Branch(50); break; // 0x40de7d
    case 0xf: Branch(51); break; // 0x40de84
    case 0x13: Branch(52); break; // 0x40de8b
    default: Branch(53); break;  // 0x40de92
    }
    return k;
}
// The third table (0x40dede .. 0x40df4a). Marks 61, 62 past it (0x40dee2); 63 .. 77 its targets.
s32 RestockSlotC(u32 good)
{
    const u32 index = good - 1u;
    if (index > 0x15u) { // 0x40dee2 (unsigned)
        Branch(61);
        return -1; // 0x40df4a
    }
    Branch(62);
    const s32 k = kSlotOfGood[index]; // 0x40dee4
    switch (k) {
    case 0: Branch(63); break;   // 0x40deeb
    case 1: Branch(64); break;   // 0x40deef
    case 2: Branch(65); break;   // 0x40def6
    case 3: Branch(66); break;   // 0x40defd
    case 4: Branch(67); break;   // 0x40df04
    case 5: Branch(68); break;   // 0x40df0b
    case 6: Branch(69); break;   // 0x40df12
    case 7: Branch(70); break;   // 0x40df19
    case 8: Branch(71); break;   // 0x40df20
    case 9: Branch(72); break;   // 0x40df27
    case 0xa: Branch(73); break; // 0x40df2e
    case 0xb: Branch(74); break; // 0x40df35
    case 0xf: Branch(75); break; // 0x40df3c
    case 0x13: Branch(76); break; // 0x40df43
    default: Branch(77); break;  // 0x40df4a
    }
    return k;
}

} // namespace

// 0x40dd00. p and q are read where they point (the caller hands in fixed tables; they move with the building table).
// The first loop returns q[0] at the first good of the list that is not 0 when p[0] is not 0, so the second and third
// loops see p[0] = 0 at every good they look at: between the first loop and them nothing is written (only registers
// and the original's own local), and the list, its count and p are the same memory. Their jumps on p[0] (0x40ddd0,
// 0x40de9c) are always taken: the code after them (0x40ddd2 .. 0x40ddef, 0x40de9e .. 0x40deb7, with the jumps at
// 0x40ddeb and 0x40deb5) is never reached, has no marks, and is written here only as the original has it. Its local
// stays -1, so the jump at 0x40de02 is never taken (no mark there either) and the last loop looks for slot -1: the byte
// written is always 0xff. Marks: 0, 1 an empty list (0x40dd1c); 2, 3 a good 0 (0x40dd26); 4, 5 p[0] not 0
// (0x40dd2f); 6, 7 the first loop's next good (0x40dd3b); 8, 9 an empty list (0x40dd43); 10, 11 a good 0 (0x40dd54);
// 12 .. 28 the first table; 29 p[0] 0 (0x40ddd0, taken); 30, 31 the second loop's next good (0x40ddf7); 32 the local
// still -1 (0x40de02, not taken); 33, 34 an empty list (0x40de0a); 35, 36 a good 0 (0x40de20); 37 .. 53 the second
// table; 54 p[0] 0 (0x40de9c, taken); 55, 56 the third loop's next good (0x40debf); 57, 58 an empty list (0x40dec9);
// 59, 60 a good 0 (0x40dedc); 61 .. 77 the third table; 78, 79 the slot the local (0x40df4f);
// 80, 81 the last loop's next good (0x40df57).
int __cdecl AgoraRestockFlags(int building, const int *p, const int *q)
{
    const s32 count = S(Dword(kGoodsListCount)); // ebx
    const u32 pAt = Address(p), qAt = Address(q);
    s32 local = -1; // [esp + 0x10]
    s32 least = 0x32; // esi
    if (count <= 0) { // 0x40dd1c
        Branch(0);
    }
    else {
        Branch(1);
        u32 at = kRestockList;
        for (s32 i = 0;;) {
            if (Dword(at) == 0) { // 0x40dd23, 0x40dd26
                Branch(2);
            }
            else {
                Branch(3);
                if (PointedDword(pAt) != 0) { // 0x40dd2c, 0x40dd2f
                    Branch(4);
                    return S(PointedDword(qAt)); // 0x40df78 .. 0x40df7f
                }
                Branch(5);
            }
            ++i;
            at += 4;
            if (i < count) { // 0x40dd3b
                Branch(6);
                continue;
            }
            Branch(7);
            break;
        }
    }
    bool skipThird = false;
    if (count <= 0) { // 0x40dd43 (the flags of the count's test)
        Branch(8);
    }
    else {
        Branch(9);
        u32 at = kRestockList;
        s32 left = count; // edi
        for (;;) {
            const u32 good = Dword(at); // 0x40dd50
            if (good == 0) {            // 0x40dd54
                Branch(10);
            }
            else {
                Branch(11);
                const s32 k = RestockSlotA(good);
                if (PointedDword(pAt) == 0) { // 0x40ddcd, 0x40ddd0
                    Branch(29);
                }
                else { // never reached (see above)
                    const s32 w = SignedWord(Word(BuildingAt(building) + kStock + U(k) * 2u)); // 0x40dde1
                    if (w < least) { // 0x40ddeb
                        least = w;
                        local = k;
                    }
                }
            }
            at += 4;
            --left;
            if (left != 0) { // 0x40ddf7
                Branch(30);
                continue;
            }
            Branch(31);
            break;
        }
        if (local != -1) { // 0x40de02: never taken (see above)
            skipThird = true;
        }
        else {
            Branch(32);
        }
    }
    if (!skipThird) {
        if (count <= 0) { // 0x40de0a
            Branch(33);
        }
        else {
            Branch(34);
            u32 at = kRestockList;
            s32 left = count; // esi
            for (;;) {
                const u32 good = Dword(at); // 0x40de1c
                if (good == 0) {            // 0x40de20
                    Branch(35);
                }
                else {
                    Branch(36);
                    const s32 k = RestockSlotB(good);
                    if (PointedDword(pAt) == 0) { // 0x40de99, 0x40de9c
                        Branch(54);
                    }
                    else { // never reached (see above)
                        const s32 w = SignedWord(Word(BuildingAt(building) + kStock + U(k) * 2u)); // 0x40dead
                        if (w < 600) { // 0x40deb5
                            local = k;
                        }
                    }
                }
                at += 4;
                --left;
                if (left != 0) { // 0x40debf
                    Branch(55);
                    continue;
                }
                Branch(56);
                break;
            }
        }
    }
    // 0x40dec5
    if (count <= 0) { // 0x40dec9
        Branch(57);
        return 0; // 0x40df60
    }
    Branch(58);
    u32 at = kRestockList;
    for (s32 i = 0;;) {
        const u32 good = Dword(at); // 0x40ded8
        if (good == 0) {            // 0x40dedc
            Branch(59);
        }
        else {
            Branch(60);
            const s32 k = RestockSlotC(good);
            if (local == k) { // 0x40df4f
                Branch(78);
                SetByte(BuildingAt(building) + kAgoraSlot, static_cast<u8>(k)); // 0x40df71
                return S(PointedDword(qAt));                                    // 0x40df78 .. 0x40df7f
            }
            Branch(79);
        }
        ++i;
        at += 4;
        if (i < count) { // 0x40df57
            Branch(80);
            continue;
        }
        Branch(81);
        return 0; // 0x40df60
    }
}

// 0x40e090. p and q are read where they point. The second pick keeps its slot in s, which is only ever 0, 8, 0xa or
// 0xb: 9 is taken at once (0x40e1a2). So at 0x40e1ec s is 0, and its jump (0x40e1ef) is always taken: the side that
// falls through has no mark. Marks: 0, 1 stock 8 not 0 (0x40e0bc); 2, 3 p[8] 0 (0x40e0c3); 4, 5 stock 11 not 0
// (0x40e0e2); 6, 7 p[11] 0 (0x40e0e9); 8, 9 stock 10 not 0 (0x40e106); 10, 11 p[10] 0 (0x40e10d); 12, 13 stock 9 not
// 0 (0x40e12c); 14, 15 p[9] 0 (0x40e132); 16, 17 p[11] 0 (0x40e14b); 18, 19 stock 11 from 400 (0x40e156); 20, 21 p[8]
// 0 (0x40e164); 22, 23 stock 8 from twice the least (0x40e16e); 24, 25 p[10] 0 (0x40e17c); 26, 27 stock 10 from twice
// the least (0x40e18a); 28, 29 p[9] 0 (0x40e198); 30, 31 stock 9 below twice the least (0x40e1a2); 32, 33 s not 8
// (0x40e1a7); 34, 35 s not 0xb (0x40e1bf); 36, 37 s not 0xa (0x40e1d7); 38 s not 9 (0x40e1ef, taken).
int __cdecl AgoraStockFlags(int building, const int *p, const int *q)
{
    const u32 pAt = Address(p), qAt = Address(q);
    const u32 at = BuildingAt(building);
    const u16 w8 = Word(at + kStock8); // bx (0x40e0b2)
    if (w8 != 0) {                     // 0x40e0bc
        Branch(0);
    }
    else {
        Branch(1);
        if (PointedDword(pAt + 0x20) == 0) { // 0x40e0be, 0x40e0c3
            Branch(2);
        }
        else {
            Branch(3);
            SetByte(at + kAgoraSlot, 8);           // 0x40e0c5
            return S(PointedDword(qAt + 0x20));    // 0x40e0d2
        }
    }
    const u16 w11 = Word(at + kStock11); // cx (0x40e0d8)
    if (w11 != 0) {                      // 0x40e0e2
        Branch(4);
    }
    else {
        Branch(5);
        if (PointedDword(pAt + 0x2c) == 0) { // 0x40e0e4, 0x40e0e9
            Branch(6);
        }
        else {
            Branch(7);
            SetByte(at + kAgoraSlot, 0xb);        // 0x40e0f1
            return S(PointedDword(qAt + 0x2c));   // 0x40e0f8
        }
    }
    if (Word(at + kStock10) != 0) { // 0x40e0fe, 0x40e106
        Branch(8);
    }
    else {
        Branch(9);
        if (PointedDword(pAt + 0x28) == 0) { // 0x40e108, 0x40e10d
            Branch(10);
        }
        else {
            Branch(11);
            SetByte(at + kAgoraSlot, 0xa);        // 0x40e115
            return S(PointedDword(qAt + 0x28));   // 0x40e11c
        }
    }
    const u16 w9 = Word(at + kStock9); // bp (0x40e122)
    if (w9 != 0) {                     // 0x40e12c
        Branch(12);
    }
    else {
        Branch(13);
        if (PointedDword(pAt + 0x24) == 0) { // 0x40e12e, 0x40e132
            Branch(14);
        }
        else {
            Branch(15);
            SetByte(at + kAgoraSlot, 9);          // 0x40e134
            return S(PointedDword(qAt + 0x24));   // 0x40e141
        }
    }
    s32 least = 100; // edx
    s32 s = 0;       // esi
    if (PointedDword(pAt + 0x2c) == 0) { // 0x40e147, 0x40e14b
        Branch(16);
    }
    else {
        Branch(17);
        if (SignedWord(w11) >= 0x190) { // 0x40e150, 0x40e156
            Branch(18);
        }
        else {
            Branch(19);
            least = SignedWord(w11);
            s = 0xb;
        }
    }
    if (PointedDword(pAt + 0x20) == 0) { // 0x40e15f, 0x40e164
        Branch(20);
    }
    else {
        Branch(21);
        if (SignedWord(w8) >= S(U(least) * 2u)) { // 0x40e16c, 0x40e16e
            Branch(22);
        }
        else {
            Branch(23);
            least = SignedWord(w8);
            s = 8;
        }
    }
    if (PointedDword(pAt + 0x28) == 0) { // 0x40e177, 0x40e17c
        Branch(24);
    }
    else {
        Branch(25);
        const s32 w10 = SignedWord(Word(at + kStock10)); // 0x40e17e
        if (w10 >= S(U(least) * 2u)) {                   // 0x40e188, 0x40e18a
            Branch(26);
        }
        else {
            Branch(27);
            least = w10;
            s = 0xa;
        }
    }
    if (PointedDword(pAt + 0x24) == 0) { // 0x40e193, 0x40e198
        Branch(28);
    }
    else {
        Branch(29);
        if (SignedWord(w9) < S(U(least) * 2u)) { // 0x40e1a0, 0x40e1a2
            Branch(30);
            SetByte(at + kAgoraSlot, 9);        // 0x40e1f1
            return S(PointedDword(qAt + 0x24)); // 0x40e1fe
        }
        Branch(31);
    }
    if (s != 8) { // 0x40e1a7
        Branch(32);
    }
    else {
        Branch(33);
        SetByte(at + kAgoraSlot, 8);        // 0x40e1a9
        return S(PointedDword(qAt + 0x20)); // 0x40e1b6
    }
    if (s != 0xb) { // 0x40e1bf
        Branch(34);
    }
    else {
        Branch(35);
        SetByte(at + kAgoraSlot, 0xb);      // 0x40e1c7
        return S(PointedDword(qAt + 0x2c)); // 0x40e1ce
    }
    if (s != 0xa) { // 0x40e1d7
        Branch(36);
    }
    else {
        Branch(37);
        SetByte(at + kAgoraSlot, 0xa);      // 0x40e1df
        return S(PointedDword(qAt + 0x28)); // 0x40e1e6
    }
    if (s != 9) { // 0x40e1ef: always taken (see above)
        Branch(38);
        return 0; // 0x40e207
    }
    SetByte(at + kAgoraSlot, 9);        // 0x40e1f1
    return S(PointedDword(qAt + 0x24)); // 0x40e1fe
}

// 0x40ca40. Only the flag's low byte is read (0x40ca40). Each way out sets only al, the rest of eax is what the
// callee returned. Marks: 0, 1 not a food (0x40ca65); 2, 3 the good 0xf (0x40ca7f); 4, 5 0x16 (0x40ca84); 6, 7 0x12
// (0x40ca89).
int __cdecl BuildingGoodsBelow(int building, int good, int flag)
{
    const u32 limit = (U(flag) & 0xffu) != 0 ? 400u : 1000u; // 0x40ca4a .. 0x40ca54: no jump
    const u32 food = U(core::site::Function<OneFn>(kGoodIsFoodSite)(good)); // 0x40ca5b
    if ((food & 0xffu) == 0) {                                              // 0x40ca63, 0x40ca65
        Branch(0);
    }
    else {
        Branch(1);
        const u32 total = U(core::site::Function<OneFn>(kBuildingFoodTotalSite)(building)); // 0x40ca6c
        return S((total & ~0xffu) | (S(total) < S(limit) ? 1u : 0u));                     // 0x40ca74, 0x40ca76
    }
    u32 below;
    if (good == 0xf) { // 0x40ca7f
        Branch(2);
        below = 300;
    }
    else {
        Branch(3);
        if (good == 0x16) { // 0x40ca84
            Branch(4);
            below = 300;
        }
        else {
            Branch(5);
            if (good == 0x12) { // 0x40ca89
                Branch(6);
                below = 300;
            }
            else {
                Branch(7);
                below = 200;
            }
        }
    }
    const u32 stock = U(core::reimpl::Function<TwoFn>(kBuildingGoodsByKind)(building, good)); // 0x40ca91, 0x40caaa
    return S((stock & ~0xffu) | (S(stock) < S(below) ? 1u : 0u)); // 0x40ca99 / 0x40cab2: no jump
}

// 0x40cd00. The loop runs the five goods 1 .. 5 and tests at its end (no way around it). Marks: 0, 1 not the fifth
// (0x40cd1a); 2, 3 science_names' al 0 (0x40cd28); 4, 5 the next good (0x40cd51).
int __cdecl BuildingGoodsTotal5(int building)
{
    u32 sum = U(core::site::Function<OneFn>(kBuildingFoodTotalSite)(building)); // 0x40cd08
    for (s32 i = 1;;) {
        u32 record;
        if (i != 5) { // 0x40cd1a
            Branch(0);
            record = U(i) * kGoodsTableRecord + kGoodsTable;
        }
        else {
            Branch(1);
            const u32 other = U(core::site::Function<OneFn>(kScienceNamesSite)(0)); // 0x40cd1e
            if ((other & 0xffu) == 0) {                                             // 0x40cd26, 0x40cd28
                Branch(2);
                record = U(i) * kGoodsTableRecord + kGoodsTable;
            }
            else {
                Branch(3);
                record = kGoodsTableOther;
            }
        }
        const s32 good = S(Dword(record + kGoodsTableGood));                                    // 0x40cd3e
        sum += U(core::reimpl::Function<TwoFn>(kBuildingGoodsByKind)(building, good));          // 0x40cd43, 0x40cd4b
        ++i;
        if (i < 6) { // 0x40cd51
            Branch(4);
            continue;
        }
        Branch(5);
        return S(sum);
    }
}

// 0x4a9880. The division by 1920 as the original's: the high half of the product with 0x88888889, plus the dividend,
// shifted by 10 with its sign, plus its sign bit. this is not read.
int __thiscall BuildingProgressPercent(void * /*self*/, int building)
{
    const s32 w = SignedWord(Word(BuildingAt(building) + kProgress)); // 0x4a9890
    const s32 dividend = S(U(w) * 100u);                             // 0x4a9898 .. 0x4a98a3
    const s32 high = MulHigh(static_cast<s32>(0x88888889u), dividend); // 0x4a98a6
    const s32 t = S(U(high) + U(dividend)) >> 10;                    // 0x4a98aa, 0x4a98ac
    return S(U(t) + (U(t) >> 31));                                   // 0x4a98af .. 0x4a98b4
}

// 0x4a98c0. this is the original's: the byte picked is read at this + the slot (this - 1 for slot -1). The farm test
// 0x4a9680 (still the original, run on both sides when compared) reads the same type word and answers 1 through
// 0x4a9590 exactly for the types 0x1f, 0x20, 0x21, 0x23, 0x24 and 0xd9 (its byte table at 0x4a95c0 maps these six to
// its case 0, every other entry to case 1, and a type past the table to 0), and nothing is written in between. So when
// it says yes, the type is one of the six: the jump past the table (0x4a98ff) is never taken and the table's default
// (0x4a9935 by its case 6) is never reached from it. Both still have a mark (13, 14), since the reason lies in another
// function: only a farm test that says yes to other types reaches them. Marks: 0, 1 a day count not 0 (0x4a98cb);
// 2, 3 not a farm (0x4a98e1); 4 inside the table, 13 past it (0x4a98ff); 5 .. 10 the table's six slots, 14 its
// default; 11, 12 the byte 0 (0x4a993b).
int __thiscall OrchardSeasonFlag(void *self, int building)
{
    if (Dword(kDayCount) != 0) { // 0x4a98c0, 0x4a98cb
        Branch(0);
        return 0;
    }
    Branch(1);
    s32 slot = -1; // edi
    const u32 farm = U(core::site::Function<MethodFn>(kBuildingIsFarmSite)(self, building)); // 0x4a98da
    if ((farm & 0xffu) == 0) { // 0x4a98df, 0x4a98e1
        Branch(2);
    }
    else {
        Branch(3);
        const u32 index = U(SignedWord(Word(BuildingAt(building) + kType))) - 0x1fu; // 0x4a98ef, 0x4a98f7
        if (index > 0xbau) { // 0x4a98ff: never taken (see above)
            Branch(13);
        }
        else {
            Branch(4);
            switch (index) { // 0x4a9903, 0x4a9909
            case 0: Branch(5); slot = 2; break;    // 0x4a9922
            case 1: Branch(6); slot = 3; break;    // 0x4a9929
            case 2: Branch(7); slot = 4; break;    // 0x4a9930
            case 4: Branch(8); slot = 0; break;    // 0x4a9910
            case 5: Branch(9); slot = 1; break;    // 0x4a9914
            case 0xba: Branch(10); slot = 5; break; // 0x4a991b
            default: Branch(14); break;            // 0x4a9935: never reached (see above)
            }
        }
    }
    if (PointedByte(Address(self) + U(slot)) == 0) { // 0x4a9935, 0x4a993b
        Branch(11);
    }
    else {
        Branch(12);
        const u32 at = BuildingAt(building) + kSeasonFlags;
        SetByte(at, static_cast<u8>(Byte(at) | 0x80u)); // 0x4a9949
    }
    return 0; // 0x4a9952
}

namespace {

// The rest of eax at the way out of 0x5b48fe and 0x5b4925: the high half of the stock slot's index (good + building *
// 140, 0x5b48e1) with the stock word moved into ax (0x5b48e5); al then set to 1.
u32 StockWordEax(u32 good, s32 building, u16 have)
{
    return ((good + U(building) * 140u) & 0xffff0000u) | (have & 0xff00u) | 1u;
}

// Type 0x39 (0x5b481f .. 0x5b492b).
bool ReceiverMarket(u32 rec, u32 at, s32 building, s32 type, u32 good, int value, u32 &eax)
{
    if (Dword(kStoreNoMarkets) != 0) { // 0x5b481f .. 0x5b4826
        Branch(14);
        return false;
    }
    Branch(15);
    if (S(good) <= 0) { // 0x5b482e
        Branch(16);
        return false;
    }
    Branch(17);
    if (S(good) > 8) { // 0x5b4837
        Branch(18);
        return false;
    }
    Branch(19);
    if (Byte(at + kActive) == 0) { // 0x5b4845
        Branch(20);
        return false;
    }
    Branch(21);
    if (SignedWord(Word(at + kEntry)) <= 0) { // 0x5b484b, 0x5b4853
        Branch(22);
        return false;
    }
    Branch(23);
    if (U(Byte(at + kRisk)) != U(value)) { // 0x5b485f .. 0x5b4867
        Branch(24);
        return false;
    }
    Branch(25);
    if (Byte(at + kBeingBuilt) != 0) { // 0x5b4875
        Branch(26);
        return false;
    }
    Branch(27);
    const s32 cost = core::site::Function<TwoFn>(kBuildingCostSite)(type, S(kCostKind)); // 0x5b487e
    if (cost <= 0) { // 0x5b488a
        Branch(28);
        return false;
    }
    Branch(29);
    if (Divide(S(U(SignedWord(Word(at + kWorkers))) * 100u), cost) < 50) { // 0x5b4890 .. 0x5b48a6
        Branch(30);
        return false;
    }
    Branch(31);
    if (Word(at + kStock) == 0) { // 0x5b48ac, 0x5b48b4
        Branch(32);
        return false;
    }
    Branch(33);
    const u32 state = FixedByte(rec + kStoreGoodState + good); // edx (0x5b48bc)
    if (state == 0) {                                     // 0x5b48c3
        Branch(34);
    }
    else {
        Branch(35);
        if (state - 2u != 0) { // 0x5b48c8
            Branch(36);
            return false;
        }
        Branch(37);
    }
    const u16 limit = FixedWord(rec + kStoreGoodLimit + good * 2u); // cx (0x5b48d2)
    const u16 have = Word(at + kStock + good * 2u);          // ax (0x5b48e5)
    if (static_cast<s16>(limit) <= static_cast<s16>(have)) { // 0x5b48ed, 0x5b48f0
        Branch(38);
        return false;
    }
    Branch(39);
    if (SignedWord(Word(at + kStoreSpace)) <= 0) { // 0x5b48f6, 0x5b48fe
        Branch(40);
        eax = StockWordEax(good, building, have);
        return true;
    }
    Branch(41);
    // edx is still the state, 0 or 2 (0x5b48c3, 0x5b48c8; nothing writes edx in between): the jump at 0x5b490c is
    // never taken, that side has no mark.
    if (state == 0) { // 0x5b4907
        Branch(42);
    }
    else {
        Branch(43);
        if (state - 2u != 0) { // 0x5b490c
            return false;
        }
        Branch(44);
    }
    const s32 left = SignedWord(limit) - SignedWord(Word(at + kStoreSpaceUsed)) - SignedWord(have); // 0x5b4912 .. 0x5b4921
    if (left > 0) { // 0x5b4925
        Branch(45);
        eax = StockWordEax(good, building, have);
        return true;
    }
    Branch(46);
    return false;
}

// The storage refusal twice and the chain's need of work: from 0x5b49b1 (marks 65 .. 70) and 0x5b4aad (91 .. 96).
// Written out twice with the marks of each place.
bool ReceiverAskA(s32 building, u32 good, int amount, u32 &eax)
{
    const ThreeFn refuses = core::reimpl::Function<ThreeFn>(kStorageRefusesGoods);
    if ((U(refuses(building, 0, S(good))) & 0xffu) != 0) { // 0x5b49b5, 0x5b49bf
        Branch(65);
        return false;
    }
    Branch(66);
    if ((U(refuses(building, amount, S(good))) & 0xffu) != 0) { // 0x5b49cc, 0x5b49d6
        Branch(67);
        return false;
    }
    Branch(68);
    const u32 r = U(core::reimpl::Function<TwoFn>(kBuildingChainNeedsWork)(building, S(good))); // 0x5b49de
    if ((r & 0xffu) != 0) {                                                                    // 0x5b49e8
        Branch(69);
        eax = (r & ~0xffu) | 1u; // 0x5b4b16
        return true;
    }
    Branch(70);
    return false;
}
bool ReceiverAskB(s32 building, u32 good, int amount, u32 &eax)
{
    const ThreeFn refuses = core::reimpl::Function<ThreeFn>(kStorageRefusesGoods);
    if ((U(refuses(building, 0, S(good))) & 0xffu) != 0) { // 0x5b4ab1, 0x5b4abb
        Branch(91);
        return false;
    }
    Branch(92);
    if ((U(refuses(building, amount, S(good))) & 0xffu) != 0) { // 0x5b4ac4, 0x5b4ace
        Branch(93);
        return false;
    }
    Branch(94);
    const u32 r = U(core::reimpl::Function<TwoFn>(kBuildingChainNeedsWork)(building, S(good))); // 0x5b4ad2
    if ((r & 0xffu) != 0) {                                                                    // 0x5b4adc
        Branch(95);
        eax = (r & ~0xffu) | 1u; // 0x5b4b16
        return true;
    }
    Branch(96);
    return false;
}

// Type 0x3a (0x5b4930 .. 0x5b49ee).
bool ReceiverWorkshop(u32 at, s32 building, s32 type, u32 good, int amount, int value, u32 &eax)
{
    if (S(good) <= 0) { // 0x5b4932
        Branch(47);
    }
    else {
        Branch(48);
        if (S(good) > 8) { // 0x5b4937
            Branch(49);
        }
        else {
            Branch(50);
            if (good != 7) { // 0x5b493c
                Branch(51);
                return false;
            }
            Branch(52);
        }
    }
    if (Byte(at + kActive) == 0) { // 0x5b494a
        Branch(53);
        return false;
    }
    Branch(54);
    if (SignedWord(Word(at + kEntry)) <= 0) { // 0x5b4958
        Branch(55);
        return false;
    }
    Branch(56);
    if (U(Byte(at + kRisk)) != U(value)) { // 0x5b496c
        Branch(57);
        return false;
    }
    Branch(58);
    if (Byte(at + kBeingBuilt) != 0) { // 0x5b497a
        Branch(59);
        return false;
    }
    Branch(60);
    const s32 cost = core::site::Function<TwoFn>(kBuildingCostSite)(type, S(kCostKind)); // 0x5b4983
    if (cost <= 0) { // 0x5b498f
        Branch(61);
        return false;
    }
    Branch(62);
    if (Divide(S(U(SignedWord(Word(at + kWorkers))) * 100u), cost) < 50) { // 0x5b4995 .. 0x5b49ab
        Branch(63);
        return false;
    }
    Branch(64);
    return ReceiverAskA(building, good, amount, eax);
}

// Types 0x3d and 0x3e (0x5b49f3 .. 0x5b4adc). For 0x3d the quotient is the linked building's cost * 100 over its
// workers (a dword that may wrap, over a word that may be -1), the other way round from the other types.
bool ReceiverStore(u32 rec, u32 at, s32 building, u16 typeWord, s32 type, u32 good, int amount, int value, u32 &eax)
{
    if (Byte(at + kActive) == 0) { // 0x5b49fb
        Branch(71);
        return false;
    }
    Branch(72);
    if (SignedWord(Word(at + kEntry)) <= 0) { // 0x5b4a09
        Branch(73);
        return false;
    }
    Branch(74);
    if (U(Byte(at + kRisk)) != U(value)) { // 0x5b4a1b
        Branch(75);
        return false;
    }
    Branch(76);
    if (typeWord != 0x3d) { // 0x5b4a21, 0x5b4a25
        Branch(77);
        if (Byte(at + kBeingBuilt) != 0) { // 0x5b4a79
            Branch(83);
            return false;
        }
        Branch(84);
        const s32 cost = core::site::Function<TwoFn>(kBuildingCostSite)(type, S(kCostKind)); // 0x5b4a7e
        if (cost <= 0) { // 0x5b4a8a
            Branch(85);
            return false;
        }
        Branch(86);
        if (Divide(S(U(SignedWord(Word(at + kWorkers))) * 100u), cost) < 50) { // 0x5b4a8c .. 0x5b4aa2
            Branch(87);
            return false;
        }
        Branch(88);
    }
    else {
        Branch(78);
        const s32 linked = SignedWord(Word(at + kLinked));                    // 0x5b4a27
        const u32 other = BuildingAt(linked);
        const s32 otherType = SignedWord(Word(other + kType));                // 0x5b4a3f
        const s32 otherWorkers = SignedWord(Word(other + kWorkers));          // 0x5b4a46
        const s32 cost = core::site::Function<TwoFn>(kBuildingCostSite)(otherType, S(kCostKind)); // 0x5b4a4e
        if (otherWorkers == 0) { // 0x5b4a58
            Branch(79);
            return false;
        }
        Branch(80);
        if (Divide(S(U(cost) * 100u), otherWorkers) < 50) { // 0x5b4a5e .. 0x5b4a6d
            Branch(81);
            return false;
        }
        Branch(82);
    }
    if (FixedByte(rec + kStoreGoodWanted + good) != 7) { // 0x5b4aa4, 0x5b4aab
        Branch(89);
        return false;
    }
    Branch(90);
    return ReceiverAskB(building, good, amount, eax);
}

} // namespace

// 0x5b4780. A record's fields are reached at the original's sums (32 bits, wrapping): the good is not checked against
// the record's tables. The building number comes from the record and is not checked either. Each way out sets only
// al: 0 at the end, with the record counter (one past the last) in the rest of eax, or 0 when there is no record; 1
// with the rest of eax as 0x5b48e5 or 0x5b4670 left it. Marks: 0, 1 no record (0x5b4798); 2, 3 not in use (0x5b47d7);
// 4, 5 no building (0x5b47e3); 6, 7 the building left out (0x5b47ed); 8, 9 a type past the table (0x5b4812); 10 .. 13
// the table's four targets; 14 .. 46 the type 0x39; 47 .. 70 0x3a; 71 .. 96 0x3d and 0x3e; 97, 98 the next record
// (0x5b4b03).
int __cdecl StorageFindReceiver(int good, int amount, int value, int skip)
{
    const u32 k = U(good); // ebp
    u32 i = 1;             // [esp + 0x10]
    if (S(Dword(kStoreHighest)) < 1) { // 0x5b4791, 0x5b4798
        Branch(0);
        return 0; // 0x5b4b0c: eax 1, al cleared
    }
    Branch(1);
    for (;;) {
        const u32 rec = kStoreRecords + i * kStoreSize;
        u32 eax = 0;
        bool found = false;
        do {
            if (FixedByte(rec + kStoreInUse) == 0) { // 0x5b47d3, 0x5b47d7
                Branch(2);
                break;
            }
            Branch(3);
            const s32 building = SignedWord(FixedWord(rec + kStoreBuilding)); // edi (0x5b47dd)
            if (building == 0) {                                        // 0x5b47e3
                Branch(4);
                break;
            }
            Branch(5);
            if (building == skip) { // 0x5b47e9, 0x5b47ed
                Branch(6);
                break;
            }
            Branch(7);
            const u32 at = BuildingAt(building);
            const u16 typeWord = Word(at + kType); // cx (0x5b4802)
            const s32 type = SignedWord(typeWord); // edx
            const u32 index = U(type) - 0x39u;
            if (index > 5u) { // 0x5b480f, 0x5b4812 (unsigned)
                Branch(8);
                break;
            }
            Branch(9);
            switch (index) { // 0x5b4818, the table at 0x5b4b20
            case 0:
                Branch(10);
                found = ReceiverMarket(rec, at, building, type, k, value, eax);
                break;
            case 1:
                Branch(11);
                found = ReceiverWorkshop(at, building, type, k, amount, value, eax);
                break;
            case 2:
            case 3:
                Branch(12); // 0x5b4ade
                break;
            default:
                Branch(13);
                found = ReceiverStore(rec, at, building, typeWord, type, k, amount, value, eax);
                break;
            }
        } while (false);
        if (found) {
            return S(eax);
        }
        ++i; // 0x5b4aec
        if (S(i) <= S(Dword(kStoreHighest))) { // 0x5b4ae6, 0x5b4af9, 0x5b4b03
            Branch(97);
            continue;
        }
        Branch(98);
        return S(i & ~0xffu); // 0x5b4b0c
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
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// The game's own addresses and counts (core/reimpl moves them when the tables move).
constexpr DWORD kBuildingsAt = kBuildingTable.address, kBuildingsSize = kBuildingTable.size;
constexpr DWORD kBuildingsCount = kBuildingTable.count;

// Every building's agora slot byte (+0xae), and every building's season flags (+0xb7).
const Region kSlotWrites[] = {{kBuildingsAt + kAgoraSlot, 1, kBuildingsSize, kBuildingsCount}};
const Region kSeasonWrites[] = {{kBuildingsAt + kSeasonFlags, 1, kBuildingsSize, kBuildingsCount}};
// These three write nothing themselves and call originals that write nothing (0x57b190, 0x40cac0 its own local only,
// 0x4200f0, building_cost) and replaced functions that are pure. They are registered as stateful all the same,
// because core/reimpl lets a pure registration call only pure replaced functions, not an original run in both sides.
// A stateful registration needs a region: a dword outside the saved game that only 0x48a580 writes (neither these, nor
// their callees, reach it), so declaring it changes nothing in what the comparison sees.
const Region kQueryWrites[] = {{kStorageGoodToGet, 4}};

const Callee kBelowCallees[] = {Twice(kGoodIsFoodSite), Twice(kBuildingFoodTotalSite), Ours(kBuildingGoodsByKind)};
const Callee kTotalCallees[] = {Twice(kBuildingFoodTotalSite), Twice(kScienceNamesSite), Ours(kBuildingGoodsByKind)};
const Callee kSeasonCallees[] = {Twice(kBuildingIsFarmSite)};
const Callee kReceiverCallees[] = {Twice(kBuildingCostSite), Ours(kStorageRefusesGoods),
                                   Ours(kBuildingChainNeedsWork)};

} // namespace

const Replaced kList5Has{"list5_has", 0x40d820, {0x8b, 0x4c, 0x24, 0x0c, 0x8b, 0x54, 0x24, 0x04}, Cdecl(3),
                         Pure(&List5Has), Branches(4)};
const Replaced kAgoraRestockFlags{"restock_flags", 0x40dd00, {0x51, 0x53, 0x8b, 0x1d, 0xa8, 0xfd, 0x0d, 0x01},
                                  Cdecl(3), Stateful(&AgoraRestockFlags, kSlotWrites), Branches(82)};
const Replaced kAgoraStockFlags{"stock_flags", 0x40e090, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, Cdecl(3),
                                Stateful(&AgoraStockFlags, kSlotWrites), Branches(39)};
const Replaced kBuildingGoodsBelow{"goods_below", 0x40ca40, {0x8a, 0x44, 0x24, 0x0c, 0x56, 0x8b, 0x74, 0x24},
                                   Cdecl(3), Stateful(&BuildingGoodsBelow, kQueryWrites), Calls(kBelowCallees),
                                   Branches(8)};
const Replaced kBuildingGoodsTotal5{"goods_total_5", 0x40cd00, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x53},
                                    Cdecl(1), Stateful(&BuildingGoodsTotal5, kQueryWrites), Calls(kTotalCallees),
                                    Branches(6)};
const Replaced kBuildingProgressPercent{"progress_pct", 0x4a9880, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                        Thiscall(1), Pure(&BuildingProgressPercent), Branches(0)};
const Replaced kOrchardSeasonFlag{"orchard_flag", 0x4a98c0, {0xa1, 0x0c, 0xec, 0x91, 0x00, 0x53, 0x85, 0xc0},
                                  Thiscall(1), Stateful(&OrchardSeasonFlag, kSeasonWrites), Calls(kSeasonCallees),
                                  Branches(15)};
const Replaced kStorageFindReceiver{"storage_receiver", 0x5b4780, {0x83, 0xec, 0x0c, 0x8b, 0x0d, 0xf0, 0xeb, 0x91},
                                    Cdecl(4), Stateful(&StorageFindReceiver, kQueryWrites), Calls(kReceiverCallees),
                                    Branches(99)};

} // namespace zeus::reimpl
