// Where an agora's buyers go for more goods in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x40ead0, 0x40ace0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side, each distinct target
// of a jump table one mark; a side the original's own code can never take has none, with the reason at the function.
// Of a pair of marks the first is where the jump is taken. Reads and writes have the original's width, order and
// number, and eax is returned whole as the original leaves it. A building's record is counted from where the building
// table is now. The candidates are in two matrices of 27 rows right after that table, a row as long as the building
// table: they move and grow with it, so a cell is counted from where the matrix and its second row are now. The
// storage records, the flags of the goods and the distances do not move and are indexed by numbers nobody checks: they,
// and the caller's byte, are reached at the address itself (core/hook/site.h AtFixed). ecx, edx and the CPU's flags
// are not reproduced.
#include "games/zeus/reimpl/building/market_supply.h"

#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building/market_shortages.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/goods_checks.h"
#include "games/zeus/reimpl/route_flood.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"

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
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
void SetFixedByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
bool Al(int eax)
{
    return (U(eax) & 0xffu) != 0;
}

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using MissingFn = int(__cdecl *)(int building, const int *offers, int *list);
using SourceFn = int(__cdecl *)(int building, const int *offers, const int *sources);

// The building's fields.
constexpr u32 kState = 0x00;         // byte: 1 in use
constexpr u32 kTileX = 0x06;         // word, signed
constexpr u32 kTileY = 0x08;         // word, signed
constexpr u32 kType = 0x10;          // word, signed
constexpr u32 kRoadNetwork = 0x14;   // byte
constexpr u32 kEntry = 0x20;         // word, signed: above 0 with a way in
constexpr u32 kRoadX = 0x26;         // word, signed
constexpr u32 kRoadY = 0x28;         // word, signed
constexpr u32 kLinked = 0x3a;        // word, signed: the building used in place of one of the type 0x3c
constexpr u32 kHasRoad = 0x44;       // byte
constexpr u32 kStocks = 0x56;        // words, signed: one a good in the type 0x39, one a slot in what sells
constexpr u32 kStock15 = 0x74;       // word, signed: the stock 15
constexpr u32 kStock19 = 0x7c;       // word, signed: the stock 19
constexpr u32 kStockCount = 0xa8;    // byte: written by 0x40f630
constexpr u32 kBuyersSlot = 0xae;    // byte: the slot the buyer is sent for
constexpr u32 kStorageRecord = 0xd1; // byte: its storage record
constexpr u32 kFieldDc = 0xdc;       // word, signed: above 0 in a building of the type 0xd4 that can give something

// The storage records: 0x10c bytes each from 0x9214f8.
constexpr u32 kStorageTable = 0x9214f8, kStorageTableSize = 0x10c;
constexpr u32 kStorageBuilding = 0x04; // word, signed
constexpr u32 kStorageInUse = 0x08;    // byte
constexpr u32 kStorageOrder = 0x0a;    // byte a good: 9 nothing is given away, in what sells 1 not wanted
constexpr u32 kStorageOrder2 = 0xc4;   // byte a good: 7 nothing is given away
constexpr u32 kLastStorage = 0x91ebf0;     // dword, signed: the last storage record's number
constexpr u32 kHighestBuilding = 0x91ebf8; // dword, signed: the last building's number

constexpr u32 kFreeFood = 0x902c0c;      // dword: not 0 when food never runs out
constexpr u32 kGoodForbidden = 0xfe94e0; // dword a good
constexpr u32 kGoodKind = 0x1607ec4, kGoodKindSize = 0x60; // dword a good: 5 for the ones wanted in the mode 0
constexpr u32 kLastDy = 0xf13958, kLastDx = 0xf1395c;      // dwords: the last distance measured

// The candidates: how many each row has, the tile of the road beside each and its building, and each row's choice.
constexpr u32 kRows = 27;
constexpr u32 kRowBytes = kBuildingTable.count * 4; // in the game's own layout; Matrix::row is the one now
constexpr u32 kChosen = 0xa3fd58, kCandidateTile = 0xa3fdc4, kCandidateBuilding = 0xaa9544, kCandidateCount = 0xb12cc4;
static_assert(kCandidateTile == kChosen + kRows * 4 && kCandidateBuilding == kCandidateTile + kRows * kRowBytes &&
                  kCandidateCount == kCandidateBuilding + kRows * kRowBytes,
              "the four tables are one right after the other");

constexpr s32 kFar = 0x28;           // tiles
constexpr s32 kStockEnough = 0x4e20;
constexpr s32 kStepsMost = 0x270f;
constexpr s32 kLastFood = 8;         // the mode 0 looks at the goods 1 .. 8
constexpr u32 kNone = 0xffffffff;

u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}
u32 StorageAt(u32 n)
{
    return kStorageTable + n * kStorageTableSize;
}

// One of the two matrices as it lies now: where it starts, and how far it is from one row to the next. A row number
// that is none of its rows goes wherever the original's own sum goes.
struct Matrix {
    u32 start, row;
    u32 Cell(u32 r, u32 index) const { return start + r * row + index * 4u; }
};
Matrix MatrixAt(u32 address)
{
    const u32 start = core::site::Map(address);
    return {start, core::site::Map(address + kRowBytes) - start};
}
u32 CountAt(u32 row)
{
    return core::site::Map(kCandidateCount) + row * 4u;
}
void Clear(u32 start, u32 bytes) // all of it set to 0
{
    volatile u32 *const at = At<volatile u32>(start);
    for (u32 i = 0; i < bytes / 4u; ++i) {
        at[i] = 0;
    }
}

// What the parts of 0x40ead0 share.
struct Search {
    u32 shop;     // its record's address
    u32 mode;     // the low byte
    u32 slot;     // the argument
    u32 main;     // the agora's first part, or 0
    u32 settings; // the shop's storage record's address
    Matrix tiles, buildings;
};

// A storage of the type 0x39, 0x40ebbd .. 0x40ed8c.
void Granary(const Search &q, u32 storage, u32 b)
{
    if (q.mode != 0) { // 0x40ebc3
        Branch(10);
        return;
    }
    Branch(11);
    if (Dword(kFreeFood) != 0) { // 0x40ebd0
        Branch(12);
        return;
    }
    Branch(13);
    if (Byte(b + kHasRoad) == 0) { // 0x40ebde
        Branch(14);
        return;
    }
    Branch(15);
    if (SignedWord(b + kEntry) <= 0) { // 0x40ebec
        Branch(16);
        return;
    }
    Branch(17);
    const u8 network = Byte(b + kRoadNetwork);    // 0x40ebf6
    if (network != Byte(q.shop + kRoadNetwork)) { // 0x40ec02
        Branch(18);
        return;
    }
    Branch(19);
    const s32 x = SignedWord(b + kTileX); // 0x40ec0c .. 0x40ec21
    const s32 shopY = SignedWord(q.shop + kTileY);
    const s32 shopX = SignedWord(q.shop + kTileX);
    const s32 y = SignedWord(b + kTileY);
    s32 dx, dy;
    if (shopX <= x) { // 0x40ec2a
        Branch(20);
        if (shopX >= x) { // 0x40ec32
            Branch(22);
            dx = 0;
        }
        else {
            Branch(23);
            dx = x - shopX;
        }
    }
    else {
        Branch(21);
        dx = shopX - x;
    }
    SetDword(kLastDx, U(dx)); // 0x40ec3c
    if (shopY <= y) {         // 0x40ec41
        Branch(24);
        if (shopY >= y) { // 0x40ec49
            Branch(26);
            dy = 0;
        }
        else {
            Branch(27);
            dy = y - shopY;
        }
    }
    else {
        Branch(25);
        dy = shopY - y;
    }
    SetDword(kLastDy, U(dy)); // 0x40ec53
    s32 distance = dy;
    if (dx < dy) { // 0x40ec59
        Branch(28);
    }
    else {
        Branch(29);
        distance = dx;
    }
    if (distance >= kFar) { // 0x40ec60
        Branch(30);
        return;
    }
    Branch(31);
    s32 sum = 0; // esi
    for (s32 good = 1;; ++good) {
        if (good > kLastFood) { // 0x40ec6e
            Branch(32);
            return;
        }
        Branch(33);
        Branch(34); // 0x40ec76: always taken (see at the function)
        Branch(35); // 0x40ec8a: never taken
        u32 slot = kNone; // ecx
        switch (good - 1) { // 0x40ec8c
        case 6: // 0x40ec93
            Branch(36);
            slot = 0;
            break;
        case 5: // 0x40ec97
            Branch(37);
            slot = 1;
            break;
        case 4: // 0x40ec9e
            Branch(38);
            slot = 2;
            break;
        case 3: // 0x40eca5
            Branch(39);
            slot = 3;
            break;
        case 2: // 0x40ecac
            Branch(40);
            slot = 4;
            break;
        case 0: // 0x40ecb3
            Branch(41);
            slot = 5;
            break;
        case 1: // 0x40ecba
            Branch(42);
            slot = 6;
            break;
        case 7: // 0x40ecc1
            Branch(43);
            slot = 7;
            break;
        default: // the goods past 8: never
            break;
        }
        if (FixedDword(kGoodForbidden + U(good) * 4u) != 0) { // 0x40ecfe
            Branch(44);
            continue;
        }
        Branch(45);
        if (Word(b + kStocks + U(good) * 2u) == 0) { // 0x40ed20
            Branch(46);
            continue;
        }
        Branch(47);
        if (sum >= kStockEnough) { // 0x40ed2c
            Branch(48);
            continue;
        }
        Branch(49);
        const s32 stock = SignedWord(BuildingAt(q.main) + kStocks + slot * 2u); // 0x40ed41: the first part's
        u32 count = Dword(CountAt(0));                                          // 0x40ed49
        sum = S(U(sum) + U(stock));
        const u32 roadY = U(SignedWord(b + kRoadY));   // 0x40ed51
        SetDword(q.buildings.Cell(0, count), storage); // 0x40ed58
        const u32 first = Dword(kMapStartOffset);
        const u32 tile = first + U(SignedWord(b + kRoadX)) + roadY * 228u;
        count = Dword(CountAt(0));              // 0x40ed7a: read again
        SetDword(q.tiles.Cell(0, count), tile); // 0x40ed7f
        SetDword(CountAt(0), count + 1u);       // 0x40ed87
    }
}

// The mode 0 at a storage of the other types, 0x40ee46 .. 0x40efa7: a candidate for each good, all in the row 0.
void Foods(const Search &q, u32 storage, u32 b, u32 record, bool not3a)
{
    s32 sum = 0; // [esp + 0x20]
    for (s32 good = 1;; ++good) {
        if (good > kLastFood) { // 0x40ee50
            Branch(76);
            return;
        }
        Branch(77);
        Branch(78); // 0x40ee58: always taken
        Branch(79); // 0x40ee6c: never taken
        u32 slot = kNone; // esi
        switch (good - 1) { // 0x40ee6e
        case 6: // 0x40ee75
            Branch(80);
            slot = 0;
            break;
        case 5: // 0x40ee79
            Branch(81);
            slot = 1;
            break;
        case 4: // 0x40ee80
            Branch(82);
            slot = 2;
            break;
        case 3: // 0x40ee87
            Branch(83);
            slot = 3;
            break;
        case 2: // 0x40ee8e
            Branch(84);
            slot = 4;
            break;
        case 0: // 0x40ee95
            Branch(85);
            slot = 5;
            break;
        case 1: // 0x40ee9c
            Branch(86);
            slot = 6;
            break;
        case 7: // 0x40eea3
            Branch(87);
            slot = 7;
            break;
        default: // the goods past 8: never
            break;
        }
        if (FixedDword(kGoodForbidden + U(good) * 4u) != 0) { // 0x40eee0
            Branch(88);
            continue;
        }
        Branch(89);
        if (core::reimpl::Function<TwoFn>(kBuildingStorageAmount)(S(storage), good) <= 0) { // 0x40eeec, 0x40eef6
            Branch(90);
            continue;
        }
        Branch(91);
        if (FixedByte(record + kStorageOrder + U(good)) == 9) { // 0x40ef08
            Branch(92);
            continue;
        }
        Branch(93);
        if (!not3a) { // 0x40ef14
            Branch(94);
        }
        else {
            Branch(95);
            if (FixedByte(record + kStorageOrder2 + U(good)) == 7) { // 0x40ef1e
                Branch(96);
                continue;
            }
            Branch(97);
        }
        if (sum >= kStockEnough) { // 0x40ef2c
            Branch(98);
            continue;
        }
        Branch(99);
        sum = S(U(sum) + U(SignedWord(q.shop + kStocks + slot * 2u))); // 0x40ef49: the shop's own, before the next test
        if (Dword(kGoodKind + U(good) * kGoodKindSize) != 5) {         // 0x40ef64
            Branch(100);
            continue;
        }
        Branch(101);
        const u32 roadY = U(SignedWord(b + kRoadY)); // 0x40ef6a
        const u32 first = Dword(kMapStartOffset);
        const u32 count = Dword(CountAt(0));
        SetDword(q.buildings.Cell(0, count), storage); // 0x40ef80
        const u32 tile = first + U(SignedWord(b + kRoadX)) + roadY * 228u;
        SetDword(CountAt(0), count + 1u);       // 0x40ef9a
        SetDword(q.tiles.Cell(0, count), tile); // 0x40efa0
    }
}

// The mode 1, 0x40efac .. 0x40f0cc: the one good of the slot, in the slot's row.
void OneGood(const Search &q, u32 storage, u32 b, u32 record, bool not3a)
{
    u32 good = kNone; // esi
    if (q.slot > 0x13) { // 0x40efb3
        Branch(102);
    }
    else {
        Branch(103);
        switch (q.slot) { // 0x40efb5
        case 0: // 0x40efbc
            Branch(104);
            good = 7;
            break;
        case 1: // 0x40efc3
            Branch(105);
            good = 6;
            break;
        case 2: // 0x40efca
            Branch(106);
            good = 5;
            break;
        case 3: // 0x40efd1
            Branch(107);
            good = 4;
            break;
        case 4: // 0x40efd8
            Branch(108);
            good = 3;
            break;
        case 5: // 0x40efdf
            Branch(109);
            good = 1;
            break;
        case 6: // 0x40efe6
            Branch(110);
            good = 2;
            break;
        case 7: // 0x40efed
            Branch(111);
            good = 8;
            break;
        case 8: // 0x40eff4
            Branch(112);
            good = 0x15;
            break;
        case 9: // 0x40effb
            Branch(113);
            good = 0x14;
            break;
        case 0xa: // 0x40f002
            Branch(114);
            good = 0xe;
            break;
        case 0xb: // 0x40f009
            Branch(115);
            good = 0x12;
            break;
        case 0xf: // 0x40f010
            Branch(116);
            good = 0xf;
            break;
        case 0x13: // 0x40f017
            Branch(117);
            good = 0x16;
            break;
        default: // 0x40f01e: 0xc .. 0xe, 0x10 .. 0x12
            Branch(118);
            break;
        }
    }
    if (FixedDword(kGoodForbidden + good * 4u) != 0) { // 0x40f02a
        Branch(119);
        return;
    }
    Branch(120);
    if (core::reimpl::Function<TwoFn>(kBuildingStorageAmount)(S(storage), S(good)) <= 0) { // 0x40f036, 0x40f040
        Branch(121);
        return;
    }
    Branch(122);
    if (FixedByte(record + kStorageOrder + good) == 9) { // 0x40f052
        Branch(123);
        return;
    }
    Branch(124);
    if (!not3a) { // 0x40f05a
        Branch(125);
    }
    else {
        Branch(126);
        if (FixedByte(record + kStorageOrder2 + good) == 7) { // 0x40f064
            Branch(127);
            return;
        }
        Branch(128);
    }
    if (SignedWord(q.shop + kStocks + q.slot * 2u) >= kStockEnough) { // 0x40f083
        Branch(129);
        return;
    }
    Branch(130);
    const u32 roadY = U(SignedWord(b + kRoadY)); // 0x40f085
    const u32 count = Dword(CountAt(q.slot));    // 0x40f08c
    const u32 roadX = U(SignedWord(b + kRoadX));
    const u32 tile = Dword(kMapStartOffset) + roadX + roadY * 228u;
    SetDword(q.buildings.Cell(q.slot, count), storage); // 0x40f0c0
    SetDword(q.tiles.Cell(q.slot, count), tile);        // 0x40f0c6
    SetDword(CountAt(q.slot), count + 1u);              // 0x40f0cc
}

// A building of any type but 0x39, 0x40ed91 .. 0x40efac: the types 0x3a, 0x3d and 0x3e are storages.
void OtherStorage(const Search &q, u32 storage, u32 b, u32 record, u16 type)
{
    const u32 entry = U(static_cast<s16>(type)) - 0x39u;
    if (entry > 5) { // 0x40ed9a
        Branch(50);
        return;
    }
    Branch(51);
    switch (entry) { // 0x40eda0
    case 1:
    case 4:
    case 5: // 0x40eda7 (the entry 0 too: never)
        Branch(52);
        break;
    default: // 0x40f0d3: 0x3b and 0x3c
        Branch(53);
        return;
    }
    if (q.mode == 1) { // 0x40edad
        Branch(54);
    }
    else {
        Branch(55);
        if (q.mode != 0) { // 0x40edb1
            Branch(56);
            return;
        }
        Branch(57);
    }
    if (Byte(b + kHasRoad) == 0) { // 0x40edbf
        Branch(58);
        return;
    }
    Branch(59);
    if (SignedWord(b + kEntry) <= 0) { // 0x40edcd
        Branch(60);
        return;
    }
    Branch(61);
    const s32 x = SignedWord(b + kTileX); // 0x40edd7 .. 0x40edec
    const s32 shopY = SignedWord(q.shop + kTileY);
    const s32 shopX = SignedWord(q.shop + kTileX);
    const s32 y = SignedWord(b + kTileY);
    s32 dx, dy;
    if (shopX <= x) { // 0x40edf5
        Branch(62);
        if (shopX >= x) { // 0x40edfd
            Branch(64);
            dx = 0;
        }
        else {
            Branch(65);
            dx = x - shopX;
        }
    }
    else {
        Branch(63);
        dx = shopX - x;
    }
    SetDword(kLastDx, U(dx)); // 0x40ee07
    if (shopY <= y) {         // 0x40ee0c
        Branch(66);
        if (shopY >= y) { // 0x40ee14
            Branch(68);
            dy = 0;
        }
        else {
            Branch(69);
            dy = y - shopY;
        }
    }
    else {
        Branch(67);
        dy = shopY - y;
    }
    SetDword(kLastDy, U(dy)); // 0x40ee1e
    s32 distance = dy;
    if (dx < dy) { // 0x40ee24
        Branch(70);
    }
    else {
        Branch(71);
        distance = dx;
    }
    if (distance >= kFar) { // 0x40ee2b
        Branch(72);
        return;
    }
    Branch(73);
    const bool not3a = type != 0x3a; // 0x40ee39
    if (q.mode != 0) {               // 0x40ee40
        Branch(74);
        OneGood(q, storage, b, record, not3a);
    }
    else {
        Branch(75);
        Foods(q, storage, b, record, not3a);
    }
}

// The storage records, 0x40eb32 .. 0x40f0e4, from the record 1 on.
void Storages(const Search &q)
{
    if (S(Dword(kLastStorage)) < 1) { // 0x40eb4c
        Branch(0);
        return;
    }
    Branch(1);
    for (s32 n = 1;;) {
        const u32 record = StorageAt(U(n));
        if (FixedByte(record + kStorageInUse) == 0) { // 0x40eb75
            Branch(2);
        }
        else {
            Branch(3);
            const s32 storage = FixedSignedWord(record + kStorageBuilding); // 0x40eb7b
            if (storage == 0) {                                             // 0x40eb88
                Branch(4);
            }
            else {
                Branch(5);
                const u32 b = BuildingAt(U(storage));
                if (Byte(b + kState) != 1) { // 0x40eba6
                    Branch(6);
                }
                else {
                    Branch(7);
                    const u16 type = Word(b + kType); // 0x40ebac
                    if (type != 0x39) {               // 0x40ebb7
                        Branch(8);
                        OtherStorage(q, U(storage), b, record, type);
                    }
                    else {
                        Branch(9);
                        Granary(q, U(storage), b);
                    }
                }
            }
        }
        const s32 last = S(Dword(kLastStorage)); // 0x40f0d7
        ++n;
        if (n <= last) { // 0x40f0e4
            Branch(131);
            continue;
        }
        Branch(132);
        return;
    }
}

// The mode 2 for a shop of the type 0x49 where 0x4200f0 says so, 0x40f12d .. 0x40f23b: the type 0xd4, in the row 19.
void Maker19(const Search &q, u32 n, u32 b)
{
    if (Word(b + kType) != 0xd4) { // 0x40f132
        Branch(141);
        return;
    }
    Branch(142);
    if (Byte(b + kHasRoad) == 0) { // 0x40f13d
        Branch(143);
        return;
    }
    Branch(144);
    if (SignedWord(b + kEntry) <= 0) { // 0x40f148
        Branch(145);
        return;
    }
    Branch(146);
    const s32 x = SignedWord(b + kTileX); // 0x40f14e .. 0x40f15d
    const s32 shopX = SignedWord(q.shop + kTileX);
    const s32 y = SignedWord(b + kTileY);
    const s32 shopY = SignedWord(q.shop + kTileY);
    s32 dx, dy;
    if (shopX <= x) { // 0x40f166
        Branch(147);
        if (shopX >= x) { // 0x40f16e
            Branch(149);
            dx = 0;
        }
        else {
            Branch(150);
            dx = x - shopX;
        }
    }
    else {
        Branch(148);
        dx = shopX - x;
    }
    SetDword(kLastDx, U(dx)); // 0x40f178
    if (shopY <= y) {         // 0x40f17d
        Branch(151);
        if (shopY >= y) { // 0x40f185
            Branch(153);
            dy = 0;
        }
        else {
            Branch(154);
            dy = y - shopY;
        }
    }
    else {
        Branch(152);
        dy = shopY - y;
    }
    SetDword(kLastDy, U(dy)); // 0x40f18f
    s32 distance = dy;
    if (dx < dy) { // 0x40f195
        Branch(155);
    }
    else {
        Branch(156);
        distance = dx;
    }
    if (distance >= kFar) { // 0x40f19c
        Branch(157);
        return;
    }
    Branch(158);
    if (Dword(kGoodForbidden + 0x16u * 4u) != 0) { // 0x40f1a9
        Branch(159);
        return;
    }
    Branch(160);
    if (SignedWord(b + kFieldDc) <= 0) { // 0x40f1b7
        Branch(161);
        return;
    }
    Branch(162);
    if (SignedWord(b + kStock15) <= 0) { // 0x40f1c2
        Branch(163);
        return;
    }
    Branch(164);
    if (FixedByte(q.settings + kStorageOrder + 0x16u) == 1) { // 0x40f1de
        Branch(165);
        return;
    }
    Branch(166);
    if (SignedWord(q.shop + kStock19) >= kStockEnough) { // 0x40f1fe
        Branch(167);
        return;
    }
    Branch(168);
    const u32 roadY = U(SignedWord(b + kRoadY)); // 0x40f204
    const u32 first = Dword(kMapStartOffset);
    const u32 count = Dword(CountAt(0x13));
    SetDword(q.buildings.Cell(0x13, count), n); // 0x40f217
    const u32 tile = first + U(SignedWord(b + kRoadX)) + roadY * 228u;
    SetDword(CountAt(0x13), count + 1u);       // 0x40f22e
    SetDword(q.tiles.Cell(0x13, count), tile); // 0x40f234
}

// The mode 2 otherwise, 0x40f240 .. 0x40f33a: the type 0x85, in the row 15.
void Maker15(const Search &q, u32 n, u32 b)
{
    if (Word(b + kType) != 0x85) { // 0x40f245
        Branch(169);
        return;
    }
    Branch(170);
    if (Byte(b + kHasRoad) == 0) { // 0x40f250
        Branch(171);
        return;
    }
    Branch(172);
    if (SignedWord(b + kEntry) <= 0) { // 0x40f25b
        Branch(173);
        return;
    }
    Branch(174);
    if (Word(q.shop + kType) == 0xc7) { // 0x40f26a: any distance, and none is measured
        Branch(175);
    }
    else {
        Branch(176);
        const s32 x = SignedWord(b + kTileX); // 0x40f26c .. 0x40f27b
        const s32 shopX = SignedWord(q.shop + kTileX);
        const s32 y = SignedWord(b + kTileY);
        const s32 shopY = SignedWord(q.shop + kTileY);
        s32 dx, dy;
        if (shopX <= x) { // 0x40f284
            Branch(177);
            if (shopX >= x) { // 0x40f28c
                Branch(179);
                dx = 0;
            }
            else {
                Branch(180);
                dx = x - shopX;
            }
        }
        else {
            Branch(178);
            dx = shopX - x;
        }
        SetDword(kLastDx, U(dx)); // 0x40f296
        if (shopY <= y) {         // 0x40f29b
            Branch(181);
            if (shopY >= y) { // 0x40f2a3
                Branch(183);
                dy = 0;
            }
            else {
                Branch(184);
                dy = y - shopY;
            }
        }
        else {
            Branch(182);
            dy = shopY - y;
        }
        SetDword(kLastDy, U(dy)); // 0x40f2ad
        s32 distance = dy;
        if (dx < dy) { // 0x40f2b3
            Branch(185);
        }
        else {
            Branch(186);
            distance = dx;
        }
        if (distance >= kFar) { // 0x40f2ba
            Branch(187);
            return;
        }
        Branch(188);
    }
    if (Dword(kGoodForbidden + 0xfu * 4u) != 0) { // 0x40f2c7
        Branch(189);
        return;
    }
    Branch(190);
    if (core::site::Function<OneFn>(kBuildingCountStocksSite)(S(n)) <= 0) { // 0x40f2ca, 0x40f2d4
        Branch(191);
        return;
    }
    Branch(192);
    if (FixedByte(q.settings + kStorageOrder + 0xfu) == 1) { // 0x40f2ec
        Branch(193);
        return;
    }
    Branch(194);
    if (SignedWord(q.shop + kStock15) >= kStockEnough) { // 0x40f308
        Branch(195);
        return;
    }
    Branch(196);
    const u32 roadY = U(SignedWord(b + kRoadY)); // 0x40f30a
    const u32 first = Dword(kMapStartOffset);
    const u32 count = Dword(CountAt(0xf));
    SetDword(q.buildings.Cell(0xf, count), n); // 0x40f31d
    const u32 tile = first + U(SignedWord(b + kRoadX)) + roadY * 228u;
    SetDword(CountAt(0xf), count + 1u);       // 0x40f334
    SetDword(q.tiles.Cell(0xf, count), tile); // 0x40f33a
}

// The buildings, 0x40f0ea .. 0x40f34f, from the record 0 on.
void Makers(const Search &q)
{
    if (q.mode != 2) { // 0x40f0ef
        Branch(133);
        return;
    }
    Branch(134);
    if (S(Dword(kHighestBuilding)) < 0) { // 0x40f0fe
        Branch(135);
        return;
    }
    Branch(136);
    for (s32 n = 0;;) {
        const u32 b = BuildingAt(U(n));
        if (Word(q.shop + kType) != 0x49) { // 0x40f115
            Branch(137);
            Maker15(q, U(n), b);
        }
        else {
            Branch(138);
            if (!Al(core::site::Function<OneFn>(kScienceNamesSite)(0))) { // 0x40f11d, 0x40f127: asked at every building
                Branch(139);
                Maker15(q, U(n), b);
            }
            else {
                Branch(140);
                Maker19(q, U(n), b);
            }
        }
        const s32 highest = S(Dword(kHighestBuilding)); // 0x40f341
        ++n;
        if (n <= highest) { // 0x40f34f
            Branch(197);
            continue;
        }
        Branch(198);
        return;
    }
}

// The distances from the shop, 0x40f35b .. 0x40f392, when they are not there yet and any row has a candidate.
void MakeDistances(const Search &q, u32 flooded)
{
    if (FixedByte(flooded) != 0) { // 0x40f362
        Branch(199);
        return;
    }
    Branch(200);
    for (u32 row = 0;;) {
        if (Dword(CountAt(row)) != 0) { // 0x40f36c
            Branch(201);
            break;
        }
        Branch(202);
        ++row;
        if (row < kRows) { // 0x40f376
            Branch(203);
            continue;
        }
        Branch(204);
        return;
    }
    const s32 roadY = SignedWord(q.shop + kRoadY); // 0x40f37a
    const s32 roadX = SignedWord(q.shop + kRoadX);
    core::reimpl::Function<TwoFn>(kFloodAll)(roadX, roadY); // 0x40f38a
    SetFixedByte(flooded, 1);                               // 0x40f392
}

// The nearest candidate of each row, 0x40f395 .. 0x40f467; a row none of whose candidates is reached counts none.
void Choose(const Search &q)
{
    for (u32 row = 0;;) {
        const u32 count = Dword(CountAt(row)); // 0x40f3a3
        if (count == 0) {                      // 0x40f3ab
            Branch(205);
        }
        else {
            Branch(206);
            Branch(207); // 0x40f3bc: never taken (see at the function)
            u32 best = 0;            // edx: the cell's number and 1
            s32 least = kStepsMost; // edi
            for (u32 i = 0;;) {
                const u32 tile = Dword(q.tiles.Cell(row, i));                      // 0x40f3c2
                const s32 steps = S(FixedDword(kRoutingDistanceGrid + tile * 4u)); // 0x40f3c4
                if (steps <= 0) {                                                  // 0x40f3cd
                    Branch(208);
                }
                else {
                    Branch(209);
                    if (steps >= least) { // 0x40f3d1
                        Branch(210);
                    }
                    else {
                        Branch(211);
                        least = steps;
                        best = i + 1u;
                    }
                }
                ++i;
                if (S(i) < S(count)) { // 0x40f3de
                    Branch(212);
                    continue;
                }
                Branch(213);
                break;
            }
            if (best == 0) { // 0x40f3e2
                Branch(214);
                SetDword(CountAt(row), 0); // 0x40f43a
            }
            else {
                Branch(215);
                u32 building = Dword(q.buildings.Cell(row, best - 1u)); // 0x40f3ea
                if (Word(BuildingAt(building) + kType) == 0x85) {       // 0x40f407
                    Branch(216);
                }
                else {
                    Branch(217);
                    building = U(core::reimpl::Function<OneFn>(kBuildingMain)(S(building))); // 0x40f40a
                }
                const u32 b = BuildingAt(building);
                if (Word(b + kType) != 0x3c) { // 0x40f429
                    Branch(218);
                }
                else {
                    Branch(219);
                    building = U(SignedWord(b + kLinked)); // 0x40f42b
                }
                SetDword(core::site::Map(kChosen) + row * 4u, building); // 0x40f432
            }
        }
        ++row;
        if (row < kRows) { // 0x40f467
            Branch(220);
            continue;
        }
        Branch(221);
        return;
    }
}

} // namespace

const core::site::Site kBuildingCountStocksSite{"building_count_stocks", 0x40f630,
                                                {0x8b, 0x4c, 0x24, 0x04, 0xba, 0x24, 0x00, 0x00}};

// 0x40ead0. Two of the original's oddities are kept: a storage of the type 0x39 adds up the stocks of the agora's first
// part (the record 0 when the shop is no agora's), the other types those of the shop itself; and these add a good's
// stock before they look whether the good is one that counts.
//
// Sides that are never taken: the count of the goods begins at 0 and has just gone up, so 0x40ec76 and 0x40ee58 are
// always taken (one mark, and none for the code up to 0x40ec82 and 0x40ee64); it stops at 8, so 0x40ec8a and 0x40ee6c
// never are, and only the first eight entries of the two tables are used; the entry 0 of the table at 0x40f570 is the
// type 0x39, taken away at 0x40ebb7; at 0x40f3bc a row's count is not 0 (0x40f3ab) and only ever went up from 0. Marks:
//   the storages: 0, 1 none (0x40eb4c); 2, 3 not in use (0x40eb75); 4, 5 without a building (0x40eb88); 6, 7 which is
//   not in use (0x40eba6); 8, 9 not of the type 0x39 (0x40ebb7);
//   that type: 10, 11 not the mode 0 (0x40ebc3); 12, 13 0x902c0c (0x40ebd0); 14, 15 no road (0x40ebde); 16, 17 no
//   way in (0x40ebec); 18, 19 another road network (0x40ec02); 20 .. 23 x (0x40ec2a, 0x40ec32); 24 .. 27 y (0x40ec41,
//   0x40ec49); 28, 29 y the larger (0x40ec59); 30, 31 too far (0x40ec60); 32, 33 past the last good (0x40ec6e); 34
//   0x40ec76, taken; 35 0x40ec8a, not taken; 36 .. 43 the table's targets (0x40ec8c); 44, 45 forbidden (0x40ecfe);
//   46, 47 none there (0x40ed20); 48, 49 enough (0x40ed2c);
//   the others: 50, 51 past the table (0x40ed9a); 52, 53 its targets (0x40eda0); 54, 55 the mode 1 (0x40edad); 56, 57
//   not the mode 0 (0x40edb1); 58, 59 no road (0x40edbf); 60, 61 no way in (0x40edcd); 62 .. 65 x (0x40edf5,
//   0x40edfd); 66 .. 69 y (0x40ee0c, 0x40ee14); 70, 71 y the larger (0x40ee24); 72, 73 too far (0x40ee2b); 74, 75 the
//   mode 1 (0x40ee40);
//   the mode 0: 76, 77 past the last good (0x40ee50); 78 0x40ee58, taken; 79 0x40ee6c, not taken; 80 .. 87 the table's
//   targets (0x40ee6e); 88, 89 forbidden (0x40eee0); 90, 91 none there (0x40eef6); 92, 93 the order 9 (0x40ef08); 94,
//   95 the type 0x3a (0x40ef14); 96, 97 the second order 7 (0x40ef1e); 98, 99 enough (0x40ef2c); 100, 101 not the kind
//   5 (0x40ef64);
//   the mode 1: 102, 103 past the table (0x40efb3); 104 .. 118 its targets (0x40efb5); 119, 120 forbidden (0x40f02a);
//   121, 122 none there (0x40f040); 123, 124 the order 9 (0x40f052); 125, 126 the type 0x3a (0x40f05a); 127, 128 the
//   second order 7 (0x40f064); 129, 130 enough (0x40f083);
//   131, 132 more storages (0x40f0e4);
//   the buildings: 133, 134 not the mode 2 (0x40f0ef); 135, 136 none (0x40f0fe); 137, 138 not for the type 0x49
//   (0x40f115); 139, 140 0x4200f0 says no (0x40f127);
//   the type 0xd4: 141, 142 not it (0x40f132); 143, 144 no road (0x40f13d); 145, 146 no way in (0x40f148); 147 .. 150
//   x (0x40f166, 0x40f16e); 151 .. 154 y (0x40f17d, 0x40f185); 155, 156 y the larger (0x40f195); 157, 158 too far
//   (0x40f19c); 159, 160 forbidden (0x40f1a9); 161, 162 +0xdc not above 0 (0x40f1b7); 163, 164 none there (0x40f1c2);
//   165, 166 not wanted (0x40f1de); 167, 168 enough (0x40f1fe);
//   the type 0x85: 169, 170 not it (0x40f245); 171, 172 no road (0x40f250); 173, 174 no way in (0x40f25b); 175, 176
//   for the type 0xc7 (0x40f26a); 177 .. 180 x (0x40f284, 0x40f28c); 181 .. 184 y (0x40f29b, 0x40f2a3); 185, 186 y the
//   larger (0x40f2b3); 187, 188 too far (0x40f2ba); 189, 190 forbidden (0x40f2c7); 191, 192 none there (0x40f2d4);
//   193, 194 not wanted (0x40f2ec); 195, 196 enough (0x40f308);
//   197, 198 more buildings (0x40f34f);
//   the distances: 199, 200 there already (0x40f362); 201, 202 a candidate (0x40f36c); 203, 204 more rows (0x40f376);
//   the choice: 205, 206 no candidate (0x40f3ab); 207 0x40f3bc, not taken; 208, 209 not reached (0x40f3cd); 210, 211
//   not nearer (0x40f3d1); 212, 213 more candidates (0x40f3de); 214, 215 none reached (0x40f3e2); 216, 217 the type
//   0x85 (0x40f407); 218, 219 its first part not of the type 0x3c (0x40f429); 220, 221 more rows (0x40f467);
//   the mode: 222, 223 0 (0x40f479); 224, 225 1 (0x40f47c); 226, 227 2 (0x40f47f).
int __cdecl MarketFindSupply(int shop, int mode, int *list, unsigned char *flooded, int slot)
{
    Search q;
    q.shop = BuildingAt(U(shop));
    q.mode = U(mode) & 0xffu;
    q.slot = U(slot);
    q.tiles = MatrixAt(kCandidateTile);
    q.buildings = MatrixAt(kCandidateBuilding);
    q.settings = StorageAt(Byte(q.shop + kStorageRecord));         // 0x40eaf6
    Clear(CountAt(0), kRows * 4u);                                 // 0x40eb07
    Clear(q.tiles.start, kRows * q.tiles.row);                     // 0x40eb13
    Clear(q.buildings.start, kRows * q.buildings.row);             // 0x40eb1f
    Clear(core::site::Map(kChosen), kRows * 4u);                   // 0x40eb2b
    q.main = U(core::reimpl::Function<OneFn>(kAgoraMainOf)(shop)); // 0x40eb2d
    Storages(q);
    Makers(q);
    MakeDistances(q, static_cast<u32>(reinterpret_cast<std::uintptr_t>(flooded)));
    Choose(q);
    const int *const counts = At<const int>(kCandidateCount); // where the two tables are now
    const int *const chosen = At<const int>(kChosen);
    const s32 main = S(q.main);
    if (q.mode == 0) { // 0x40f479
        Branch(222);
        core::reimpl::Function<MissingFn>(kMarketMissingFoods)(main, counts, list);        // 0x40f4f8
        return core::reimpl::Function<SourceFn>(kAgoraRestockFlags)(main, counts, chosen); // 0x40f508
    }
    Branch(223);
    if (q.mode == 1) { // 0x40f47c
        Branch(224);
        core::reimpl::Function<MissingFn>(kMarketMissingGoods)(main, counts, list);      // 0x40f4c9
        return core::reimpl::Function<SourceFn>(kAgoraStockFlags)(main, counts, chosen); // 0x40f4d9
    }
    Branch(225);
    if (q.mode == 2) { // 0x40f47f
        Branch(226);
        core::reimpl::Function<MissingFn>(kMarketMissingArmament)(main, counts, list);        // 0x40f49a
        return core::reimpl::Function<SourceFn>(kMarketArmamentSource)(main, counts, chosen); // 0x40f4aa
    }
    Branch(227);
    return 0;
}

// 0x40ace0. Marks: 0, 1 an agora (0x40ad0c).
int __cdecl AgoraMainOf(int building)
{
    const int main = core::reimpl::Function<OneFn>(kBuildingMain)(building); // 0x40ace6
    const s32 type = SignedWord(BuildingAt(U(main)) + kType);                // 0x40acf9
    if (Al(core::reimpl::Function<OneFn>(kBuildingTypeIsAgora)(type))) {     // 0x40ad02, 0x40ad0c
        Branch(0);
        return main;
    }
    Branch(1);
    return 0;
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

// Memory of the game, at the game's own addresses and counts (core/reimpl moves them when the tables move).
constexpr Region BuildingByte(DWORD field)
{
    return Region(kBuildingTable.address + field, 1, kBuildingTable.size, kBuildingTable.count);
}
constexpr DWORD kTiles = 228 * 228;

// The matrices a row at a time: when the rows grow, each has a place of its own, and a region must lie in one place.
#define ZEUS_ROW(matrix, row) {(matrix) + (row) * kRowBytes, kRowBytes}
#define ZEUS_THREE_ROWS(matrix, row)                                                                                   \
    ZEUS_ROW(matrix, (row) + 0), ZEUS_ROW(matrix, (row) + 1), ZEUS_ROW(matrix, (row) + 2)
#define ZEUS_ALL_ROWS(matrix)                                                                                          \
    ZEUS_THREE_ROWS(matrix, 0), ZEUS_THREE_ROWS(matrix, 3), ZEUS_THREE_ROWS(matrix, 6), ZEUS_THREE_ROWS(matrix, 9),    \
        ZEUS_THREE_ROWS(matrix, 12), ZEUS_THREE_ROWS(matrix, 15), ZEUS_THREE_ROWS(matrix, 18),                         \
        ZEUS_THREE_ROWS(matrix, 21), ZEUS_THREE_ROWS(matrix, 24)

// The last five are what the search for the distances (0x58b3c0) writes: the distances with 228 dwords either side, the
// queue, its numbers.
const Region kSupplyWrites[] = {{kChosen, kRows * 4},
                                ZEUS_ALL_ROWS(kCandidateTile),
                                ZEUS_ALL_ROWS(kCandidateBuilding),
                                {kCandidateCount, kRows * 4},
                                {kLastDy, 8},              // and kLastDx
                                BuildingByte(kStockCount), // 0x40f630
                                BuildingByte(kBuyersSlot), // 0x40dd00, 0x40e090, 0x40e210
                                {kRoutingDistanceGrid - 228 * 4, (kTiles + 2 * 228) * 4},
                                {kRoutingQueue, kTiles * 4},
                                {kRoutingSearchCount, 4},
                                {kRoutingDestOffset, 12},
                                {kRoutingFlag, 4}};
static_assert(sizeof kSupplyWrites / sizeof kSupplyWrites[0] == 2 * kRows + 10, "every row of both matrices");

#undef ZEUS_ALL_ROWS
#undef ZEUS_THREE_ROWS
#undef ZEUS_ROW

const Callee kSupplyCallees[] = {Ours(kAgoraMainOf),           Ours(kBuildingStorageAmount),
                                 Twice(kScienceNamesSite),     Twice(kBuildingCountStocksSite),
                                 Ours(kFloodAll),              Ours(kBuildingMain),
                                 Ours(kMarketMissingFoods),    Ours(kAgoraRestockFlags),
                                 Ours(kMarketMissingGoods),    Ours(kAgoraStockFlags),
                                 Ours(kMarketMissingArmament), Ours(kMarketArmamentSource)};
const Callee kMainCallees[] = {Ours(kBuildingMain), Ours(kBuildingTypeIsAgora)};

} // namespace

const Replaced kMarketFindSupply{"market_supply", 0x40ead0, {0x83, 0xec, 0x20, 0x8b, 0x54, 0x24, 0x24, 0x33}, Cdecl(5),
                                 Stateful(&MarketFindSupply, kSupplyWrites), Calls(kSupplyCallees), Branches(228)};
const Replaced kAgoraMainOf{"agora_main", 0x40ace0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x50, 0xe8, 0x35}, Cdecl(1),
                            Pure(&AgoraMainOf), Calls(kMainCallees), Branches(2)};

} // namespace zeus::reimpl
