// Small helpers of the daily jobs of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump one of whose sides the
// original's own code never reaches has a mark on the other side only, with the reason next to it.
//
// Every game variable is reached through At, with the game's addresses, and the original's arithmetic on record
// numbers is kept in 32 bits. The storage records do not move: they are read where they always are, whatever the
// record number (core/hook/site.h AtFixed). A record of the buildings or the figures is counted from where its table is now
// (games/zeus/limit_tables.h: the tables can move and get more records, core/hook/relocate.h), as the original's
// rewritten code counts it, whatever the number. Each write has the
// original's width and order. eax is returned as the original leaves it, all 32 bits; ecx, edx and the flags are not
// reproduced (no call site reads them). The functions of the game that are still the original's are called through
// their addresses.
#include "games/zeus/reimpl/day_slot_helpers.h"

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
using s64 = std::int64_t;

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
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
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
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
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
// A building record's field, the way the original addresses it (counted from where the building table is now).
u32 Field(u32 building, DWORD field)
{
    return Rec(building) + kBuildingTable + field;
}
// A storage record's setting of a good: [good + record * 67 * 4 + 0x921502].
constexpr u32 Setting(u32 record, u32 good)
{
    return good + record * 67u * 4u + kStorages + kStorageGoodSetting;
}
// A signed division in 32 bits, as the original: 0x80000000 divided by -1 faults there, and here too (the
// compiler emits the processor's own division), so that case ends the same way in both.
s32 Divide(u32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division (no folding of the overflowing case)
    return S(dividend) / d;
}

// The tables and constants of the road access of a building of two parts.
constexpr DWORD kPairSizeFirst = 0x5f7408;   // dword
constexpr DWORD kPairSizeSecond = 0x5f7428;  // dword
constexpr DWORD kPairOffsetX = 0x637e60;     // dword a direction, 8 bytes apart
constexpr DWORD kPairOffsetY = 0x637e64;
// The agora's list of goods and the two tables of stall types.
constexpr DWORD kAgoraGoodCount = 0x10dfe3c; // dword
constexpr DWORD kAgoraGoods = 0x10dfe40;     // dword a good
constexpr DWORD kStallTable = 0x5e8578;      // records of 52 bytes: +4 the building type, +0xc the good
constexpr DWORD kStallTableScience = 0x5e86b0;

using RoadFn = int(__cdecl *)(int x, int y, int size);
using CostFn = int(__cdecl *)(int type, int kind);
using ValueFn = int(__cdecl *)(int level, int value);
using AmountFn = int(__cdecl *)(int building, int good);
using ByteFn = int(__cdecl *)(int value);

} // namespace

const core::site::Site kRoadAccessSite{"map_has_road_access", 0x4a3b40, {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x53, 0x55, 0x56}};
const core::site::Site kGoodIsFoodSite{"good_is_in_range_1_8", 0x57b190, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x7e, 0x08}};
const core::site::Site kTypeIsStallSite{"building_type_is_agora_stall", 0x40aa20,
                                        {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0xbe, 0x05}};

// 0x4a4780.
int __cdecl BuildingPairRoadAccessTile(int x, int y, int direction)
{
    const RoadFn road = core::site::Function<RoadFn>(kRoadAccessSite);
    const u32 first = U(road(x, y, S(Dword(kPairSizeFirst)))); // 0x4a4780 .. 0x4a4792
    if (first != 0) {                                          // 0x4a479c
        Branch(0);
        return S(first);
    }
    Branch(1);
    const u32 d = U(direction);                 // 0x4a479e
    const u32 size = Dword(kPairSizeSecond);    // 0x4a47a2
    const u32 ecx = FixedDword(d * 8u + kPairOffsetX) + U(x); // 0x4a47a9, 0x4a47b9
    const u32 eax = FixedDword(d * 8u + kPairOffsetY) + U(y); // 0x4a47b0, 0x4a47b7
    return road(S(ecx), S(eax), S(size));                // 0x4a47bd
}

// 0x4a3c90. The two offsets are read before the first call.
int __cdecl BuildingPairHasRoadAccess(int x, int y, int direction)
{
    const RoadFn road = core::site::Function<RoadFn>(kRoadAccessSite);
    const u32 d = U(direction);
    const u32 esi = FixedDword(d * 8u + kPairOffsetX); // 0x4a3c9f
    const u32 edi = FixedDword(d * 8u + kPairOffsetY); // 0x4a3ca7
    if (road(x, y, S(Dword(kPairSizeFirst))) != 0) { // 0x4a3cc0 (not taken)
        Branch(0);
        return 1; // 0x4a3cc5
    }
    Branch(1);
    const u32 size = Dword(kPairSizeSecond);                          // 0x4a3ccc
    const u32 second = U(road(S(esi + U(x)), S(edi + U(y)), S(size))); // 0x4a3cd9
    return second != 0 ? 1 : 0;                                       // 0x4a3ce1: the answer made 0 or 1
}

// 0x485610.
int __cdecl WorkshopStartNextBatch(int building)
{
    const u32 rec = Rec(U(building));
    SetWord(rec + kBuildingTable + kBuildingProgress, 0);         // 0x485623
    if (Word(rec + kBuildingTable + kBuildingResource) == 0) {    // 0x485634
        Branch(0);
        return S(rec);
    }
    Branch(1);
    const u16 cx = Word(rec + kBuildingTable + kBuildingLoads); // 0x485636
    if (cx == 0) {                                          // 0x485640
        Branch(2);
        return S(rec);
    }
    Branch(3);
    if (Word(rec + kBuildingTable + kBuildingType) != 0x37) { // 0x48564a
        Branch(4);
        SetWord(rec + kBuildingTable + kBuildingLoads, static_cast<u16>(cx - 0x64)); // 0x48565a, 0x48565d
        return S(rec);
    }
    Branch(5);
    SetWord(rec + kBuildingTable + kBuildingLoads, static_cast<u16>(cx - 0x190)); // 0x48564c, 0x485652
    return S(rec);
}

// 0x485310. Only al is set; the rest of eax is the record's offset.
int __cdecl WorkshopNeedsMaterial(int building)
{
    const u32 rec = Rec(U(building));
    const u32 high = rec & 0xffffff00u;
    const u16 cx = Word(rec + kBuildingTable + kBuildingResource); // 0x485323, kept in cx
    if (cx == 0) { // 0x48532d
        Branch(0);
        return S(high); // 0x485359: al alone
    }
    Branch(1);
    bool below = false;
    if (Word(rec + kBuildingTable + kBuildingType) != 0x37) { // 0x485337
        Branch(2);
    }
    else {
        Branch(3);
        if (SignedWord(rec + kBuildingTable + kBuildingLoads) >= 0x190) { // 0x485342
            Branch(4);
        }
        else {
            Branch(5);
            below = true; // 0x485344: al alone
        }
    }
    if (below) {
        return S(high | 1u);
    }
    // 0x48534a: +0x12 was tested non-zero at 0x48532d and is in cx still, so the jump is never taken (no mark
    // on that side; its code is kept as the original's).
    if (cx == 0) {
        return S(high); // 0x485359
    }
    Branch(6);
    if (SignedWord(rec + kBuildingTable + kBuildingLoads) >= 0x64) { // 0x485354
        Branch(7);
        return S(high);
    }
    Branch(8);
    return S(high | 1u); // 0x485356
}

// 0x48a580. The spaces of a storage building are walked through +0x3a, 8 of them or 15 (types 0x3d and 0x3e). With a
// non-zero flag, the original adds up two sums over the spaces for every good set to 2 and uses neither (the first
// is cleared at 0x48a6e3, the second is never read); the walks are kept for their branch marks. The storage table is
// not moved: its settings and limits are read where the game's code reads them, whatever the record number
// (core/hook/site.h AtFixed).
int __cdecl StoragePickGoodToGet(int building, int flag)
{
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    const u32 ebp = Rec(U(building));
    const u32 record = Byte(ebp + kBuildingTable + kBuildingStorageRecord); // 0x48a59c
    const u16 ownType = Word(ebp + kBuildingTable + kBuildingType);         // 0x48a5a4
    s32 percent;
    if (ownType != 0x3d) { // 0x48a5b3
        Branch(0);
        if (Byte(ebp + kBuildingTable + kBuildingByteDa) != 0) { // 0x48a602
            Branch(4);
            return -1;
        }
        Branch(5);
        const s32 ecx = cost(static_cast<s16>(ownType), 5); // 0x48a608 .. 0x48a60e
        if (ecx <= 0) {                                     // 0x48a61a (signed)
            Branch(6);
            return -1;
        }
        Branch(7);
        percent = Divide(U(SignedWord(ebp + kBuildingTable + kBuildingWord40)) * 100u, ecx); // 0x48a620 .. 0x48a631
    }
    else {
        Branch(1);
        const u32 other = Rec(U(SignedWord(ebp + kBuildingTable + kBuildingPrevPart))); // 0x48a5b5 .. 0x48a5ca
        const s32 otherType = SignedWord(other + kBuildingTable + kBuildingType);       // 0x48a5cd
        const s32 esi = SignedWord(other + kBuildingTable + kBuildingWord40);           // 0x48a5d4
        const u32 eax = U(cost(otherType, 5));                                      // 0x48a5dc
        if (esi == 0) {                                                             // 0x48a5e6
            Branch(2);
            return -1;
        }
        Branch(3);
        percent = Divide(eax * 100u, esi); // 0x48a5ec .. 0x48a5f6
    }
    if (percent < 0x32) { // 0x48a636 (signed)
        Branch(8);
        return -1;
    }
    Branch(9);
    if (flag == 0) { // 0x48a642
        Branch(10);
    }
    else {
        Branch(11);
        u32 good = 1; // 0x48a64a; the original keeps it in the flag's stack slot
        for (;;) {
            if (*core::site::AtFixed<volatile u8>(Setting(record, good)) != 2) { // 0x48a663 .. 0x48a66b
                Branch(12);
            }
            else {
                Branch(13);
                const s32 type = SignedWord(ebp + kBuildingTable + kBuildingType); // 0x48a671
                u32 spaces;
                if (type == 0x3a) { // 0x48a67f
                    Branch(14);
                    spaces = 8;
                }
                else {
                    Branch(15);
                    if (type <= 0x3c) { // 0x48a684 (signed)
                        Branch(16);
                        spaces = 8;
                    }
                    else {
                        Branch(17);
                        if (type <= 0x3e) { // 0x48a68e (signed)
                            Branch(18);
                            spaces = 0xf;
                        }
                        else {
                            Branch(19);
                            spaces = 8;
                        }
                    }
                }
                u32 walker = U(building); // 0x48a67d
                u32 sum = 0;
                do {
                    walker = U(SignedWord(Field(walker, kBuildingNextPart))); // 0x48a6a3
                    if (S(walker) <= 0) {                                     // 0x48a6ad
                        Branch(20);
                    }
                    else {
                        Branch(21);
                        const s32 loads = SignedWord(Field(walker, kBuildingLoads)); // 0x48a6be
                        if (loads <= 0) {                                            // 0x48a6c8 (signed)
                            Branch(22);
                        }
                        else {
                            Branch(23);
                            if (SignedWord(Field(walker, kBuildingResource)) != S(good)) { // 0x48a6d5
                                Branch(24);
                            }
                            else {
                                Branch(25);
                                sum += U(loads); // 0x48a6da
                            }
                        }
                    }
                    --spaces;
                    if (spaces != 0) { // 0x48a6dd
                        Branch(26);
                    }
                    else {
                        Branch(27);
                    }
                } while (spaces != 0);
                sum = 0; // 0x48a6e3
                if (type == 0x3a) { // 0x48a6e8
                    Branch(28);
                    spaces = 8;
                }
                else {
                    Branch(29);
                    if (type <= 0x3c) { // 0x48a6ed (signed)
                        Branch(30);
                        spaces = 8;
                    }
                    else {
                        Branch(31);
                        if (type <= 0x3e) { // 0x48a6f7 (signed)
                            Branch(32);
                            spaces = 0xf;
                        }
                        else {
                            Branch(33);
                            spaces = 8;
                        }
                    }
                }
                walker = U(building); // 0x48a6df
                do {
                    walker = U(SignedWord(Field(walker, kBuildingNextPart))); // 0x48a70c
                    if (S(walker) <= 0) {                                     // 0x48a716
                        Branch(34);
                    }
                    else {
                        Branch(35);
                        const s32 loads = SignedWord(Field(walker, kBuildingLoads)); // 0x48a727
                        if (loads > 0) {                                             // 0x48a731 (signed)
                            Branch(36);
                        }
                        else {
                            Branch(37);
                            sum += 0x190; // 0x48a733
                        }
                        if (SignedWord(Field(walker, kBuildingResource)) != S(good)) { // 0x48a744
                            Branch(38);
                        }
                        else {
                            Branch(39);
                            sum += 0x190u - U(loads); // 0x48a749 .. 0x48a750
                        }
                    }
                    --spaces;
                    if (spaces != 0) { // 0x48a753
                        Branch(40);
                    }
                    else {
                        Branch(41);
                    }
                } while (spaces != 0);
                static_cast<void>(sum);
                const AmountFn amount = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
                const s32 stock = amount(building, S(good)); // 0x48a755 .. 0x48a75f
                const s32 wanted = static_cast<s16>(*core::site::AtFixed<volatile u16>(
                    (good + record * 134u) * 2u + kStorages + kStorageGoodWanted)); // 0x48a764 .. 0x48a77c
                if (stock <= wanted) { // 0x48a786 (signed)
                    Branch(42);
                    SetDword(kStorageGoodToGet, good); // 0x48a847
                    return 0;
                }
                Branch(43);
            }
            ++good;               // 0x48a794
            if (S(good) < 0x17) { // 0x48a79c
                Branch(44);
                continue;
            }
            Branch(45);
            break;
        }
    }
    const s32 type = SignedWord(ebp + kBuildingTable + kBuildingType); // 0x48a7a2
    u32 spaces;
    if (type == 0x3a) { // 0x48a7ae
        Branch(46);
        spaces = 8;
    }
    else {
        Branch(47);
        if (type <= 0x3c) { // 0x48a7b3 (signed)
            Branch(48);
            spaces = 8;
        }
        else {
            Branch(49);
            if (type <= 0x3e) { // 0x48a7bd (signed)
                Branch(50);
                spaces = 0xf;
            }
            else {
                Branch(51);
                spaces = 8;
            }
        }
    }
    // 0x48a7c8: the count was just set to 8 or 15, so the jump is never taken (no mark on that side; its code is
    // kept as the original's).
    if (S(spaces) <= 0) {
        return -1; // 0x48a870
    }
    Branch(52);
    u32 walker = U(building); // 0x48a7ac
    u32 index = 0;
    for (;;) {
        walker = U(SignedWord(Field(walker, kBuildingNextPart))); // 0x48a7dc
        if (S(walker) <= 0) {                                     // 0x48a7e6
            Branch(53);
        }
        else {
            Branch(54);
            const s32 loads = SignedWord(Field(walker, kBuildingLoads)); // 0x48a7f7
            if (loads <= 0) {                                            // 0x48a801 (signed)
                Branch(55);
            }
            else {
                Branch(56);
                const u16 good = Word(Field(walker, kBuildingResource)); // 0x48a803
                bool skip = false;
                if (good != 0x13) { // 0x48a80e
                    Branch(57);
                }
                else {
                    Branch(58);
                    if (loads < 0x190) { // 0x48a815 (signed)
                        Branch(59);
                        skip = true;
                    }
                    else {
                        Branch(60);
                    }
                }
                if (!skip) {
                    const u32 listed = U(static_cast<s32>(static_cast<s16>(good)));
                    if (*core::site::AtFixed<volatile u8>(Setting(record, listed)) == 3) { // 0x48a828 .. 0x48a82f
                        Branch(61);
                        return SignedWord(Field(walker, kBuildingResource)); // 0x48a854 .. 0x48a864
                    }
                    Branch(62);
                }
            }
        }
        ++index;                    // 0x48a831
        if (S(index) < S(spaces)) { // 0x48a834
            Branch(63);
            continue;
        }
        Branch(64);
        break;
    }
    return -1; // 0x48a839
}

// 0x48aeb0. In each of the two loops the good was just raised by 1 from 0 or more and found not above 8, so the
// signed jump after it is always taken, and the four instructions behind it (which raise the good, compare it
// with 8 again and jump back to the test) never run: one mark for that jump, none for the jump behind it. Their code
// is kept as the original's. The storage table is not moved: its settings are read where the game's code reads
// them, whatever the record number (core/hook/site.h AtFixed).
int __cdecl StoragePickGoodToEmpty(int building, int flag)
{
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    const u32 esi = Rec(U(building));
    const u32 record = Byte(esi + kBuildingTable + kBuildingStorageRecord); // 0x48aec8
    if (Byte(esi + kBuildingTable + kBuildingByteDa) != 0) {                // 0x48aed8
        Branch(0);
        return -1;
    }
    Branch(1);
    const s32 ecx = cost(SignedWord(esi + kBuildingTable + kBuildingType), 5); // 0x48aede .. 0x48aee8
    if (ecx <= 0) {                                                        // 0x48aef4 (signed)
        Branch(2);
        return -1;
    }
    Branch(3);
    const s32 percent = Divide(U(SignedWord(esi + kBuildingTable + kBuildingWord40)) * 100u, ecx); // 0x48aefa .. 0x48af0b
    if (percent < 0x32) { // 0x48af10 (signed)
        Branch(4);
        return -1;
    }
    Branch(5);
    if (flag == 0) { // 0x48af18
        Branch(6);
    }
    else {
        Branch(7);
        u32 good = 0;
        for (;;) {
            ++good;          // 0x48af1e
            if (S(good) > 8) { // 0x48af22
                Branch(8);
                break;
            }
            Branch(9);
            bool past = false;
            while (S(good) <= 0) { // 0x48af26 not taken: 0x48af28 .. 0x48af2e
                ++good;
                if (S(good) > 8) {
                    past = true;
                    break;
                }
            }
            if (past) {
                break; // 0x48af2c, to 0x48af49
            }
            Branch(10); // 0x48af26, always taken
            if (*core::site::AtFixed<volatile u8>(Setting(record, good)) != 2) { // 0x48af3a .. 0x48af41
                Branch(11);
                continue;
            }
            Branch(12);
            return 0; // 0x48af45
        }
    }
    u32 good = 0;
    for (;;) {
        ++good;            // 0x48af4d
        if (S(good) > 8) { // 0x48af51
            Branch(13);
            return -1;
        }
        Branch(14);
        while (S(good) <= 0) { // 0x48af55 not taken: 0x48af57 .. 0x48af5d
            ++good;
            if (S(good) > 8) {
                return -1; // 0x48af5b, to 0x48af90
            }
        }
        Branch(15); // 0x48af55, always taken
        if (*core::site::AtFixed<volatile u8>(Setting(record, good)) != 3) { // 0x48af69 .. 0x48af70
            Branch(16);
            continue;
        }
        Branch(17);
        if (Word((good + U(building) * 140u) * 2u + kBuildingTable + kBuildingGoodCount) == 0) { // 0x48af8a
            Branch(18);
            continue;
        }
        Branch(19);
        return S(good);
    }
}

// 0x40cd60. The storage table is not moved: the setting is read where the game's code reads it, whatever the record
// number (core/hook/site.h AtFixed).
int __cdecl AgoraGoodSetting(int building, int good)
{
    const ByteFn isFood = core::site::Function<ByteFn>(kGoodIsFoodSite);
    const u32 record = Byte(Field(U(building), kBuildingStorageRecord)); // 0x40cd7b
    if ((U(isFood(good)) & 0xffu) == 0) {                                // 0x40cd8e
        Branch(0);
    }
    else {
        Branch(1);
        if (S(Dword(kAgoraGoodCount)) <= 0) { // 0x40cd99
            Branch(2);
        }
        else {
            Branch(3);
            u32 index = 0;
            u32 edi = kAgoraGoods; // 0x40cd9b
            for (;;) {
                const u32 listed = Dword(edi);              // 0x40cda0
                if ((U(isFood(S(listed))) & 0xffu) != 0) {  // 0x40cdad
                    Branch(4);
                    return *core::site::AtFixed<volatile u8>(Setting(record, listed)); // 0x40cddb .. 0x40cdeb
                }
                Branch(5);
                const s32 count = S(Dword(kAgoraGoodCount)); // 0x40cdaf
                ++index;
                edi += 4;
                if (S(index) < count) { // 0x40cdba
                    Branch(6);
                    continue;
                }
                Branch(7);
                break;
            }
        }
    }
    return *core::site::AtFixed<volatile u8>(Setting(record, U(good))); // 0x40cdbc .. 0x40cdd8
}

// 0x40c7d0. The stall tables are six records of 52 bytes from 0x5e8578 (index 5 down to 0); with science_names(0)
// the record at 0x5e86b0 stands in for index 5.
int __cdecl AgoraStallsStock(int building, int good)
{
    const ByteFn isStall = core::site::Function<ByteFn>(kTypeIsStallSite);
    const ByteFn isFood = core::site::Function<ByteFn>(kGoodIsFoodSite);
    const ByteFn science = core::site::Function<ByteFn>(kScienceNamesSite);
    u32 total = 0;                                                         // 0x40c7d7
    u32 stall = U(SignedWord(Field(U(building), kBuildingNextPart)));      // 0x40c7e7
    if (stall == 0) {                                                      // 0x40c7f1
        Branch(0);
        return 0;
    }
    Branch(1);
    for (;;) {
        const u32 edi = Rec(stall); // 0x40c7fb .. 0x40c807
        if ((U(isStall(SignedWord(edi + kBuildingTable + kBuildingType))) & 0xffu) == 0) { // 0x40c81c
            Branch(2);
        }
        else {
            Branch(3);
            bool add = false;
            if ((U(isFood(good)) & 0xffu) == 0) { // 0x40c82d
                Branch(4);
                if (good < 0) { // 0x40c83d (signed)
                    Branch(8);
                    add = true;
                }
                else {
                    Branch(9);
                    const s32 type = SignedWord(edi + kBuildingTable + kBuildingType); // 0x40c83f
                    u32 held = 0;                                                  // 0x40c846
                    s32 index = 5;
                    for (;;) {
                        u32 entry;
                        bool normal = true;
                        if (index != 5) { // 0x40c850
                            Branch(10);
                        }
                        else {
                            Branch(11);
                            if ((U(science(0)) & 0xffu) == 0) { // 0x40c85e
                                Branch(12);
                            }
                            else {
                                Branch(13);
                                normal = false;
                            }
                        }
                        if (normal) {
                            entry = U(index) * 13u * 4u + kStallTable; // 0x40c867 .. 0x40c86d
                        }
                        else {
                            entry = kStallTableScience; // 0x40c860
                        }
                        if (S(Dword(entry + 4)) == type) { // 0x40c877
                            Branch(14);
                            // 0x40c880: the entry's address is never 0, so the jump is never taken (no mark on
                            // that side; its code is kept as the original's).
                            if (entry != 0) {
                                Branch(15);
                                held = Dword(entry + 0xc); // 0x40c882
                            }
                            break;
                        }
                        Branch(16);
                        --index;
                        // 0x40c87a: the stall test above found the type in these same records, so the search
                        // finds it before the index goes below 0, and the jump is always taken (no mark on the other
                        // side; its code, which leaves the held good 0, is kept as the original's).
                        if (index < 0) {
                            break;
                        }
                        Branch(17);
                    }
                    if (held != U(good)) { // 0x40c889
                        Branch(18);
                    }
                    else {
                        Branch(19);
                        add = true;
                    }
                }
            }
            else {
                Branch(5);
                if (Word(edi + kBuildingTable + kBuildingType) != 0x44) { // 0x40c837
                    Branch(6);
                }
                else {
                    Branch(7);
                    add = true;
                }
            }
            if (add) {
                total += U(SignedWord(edi + kBuildingTable + kBuildingWord40)); // 0x40c88b, 0x40c892
            }
        }
        stall = U(SignedWord(edi + kBuildingTable + kBuildingNextPart)); // 0x40c896
        if (stall != 0) {                                            // 0x40c89f
            Branch(20);
            continue;
        }
        Branch(21);
        break;
    }
    return S(total);
}

// 0x40c8c0.
int __cdecl AgoraStallsCostSum(int building)
{
    const ByteFn isStall = core::site::Function<ByteFn>(kTypeIsStallSite);
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    u32 total = 0;
    u32 stall = U(SignedWord(Field(U(building), kBuildingNextPart))); // 0x40c8d3
    if (stall == 0) {                                                 // 0x40c8dd
        Branch(0);
        return 0;
    }
    Branch(1);
    for (;;) {
        const u32 esi = Rec(stall);
        if ((U(isStall(SignedWord(esi + kBuildingTable + kBuildingType))) & 0xffu) == 0) { // 0x40c901
            Branch(2);
        }
        else {
            Branch(3);
            total += U(cost(SignedWord(esi + kBuildingTable + kBuildingType), 5)); // 0x40c903 .. 0x40c915
        }
        stall = U(SignedWord(esi + kBuildingTable + kBuildingNextPart)); // 0x40c917
        if (stall != 0) {                                            // 0x40c920
            Branch(4);
            continue;
        }
        Branch(5);
        break;
    }
    return S(total);
}

// 0x484c50. eax at the ret: building * 7 when the house consumes nothing; else the third value, its low word
// replaced by each stock that is read after it, and lowered by the value where the stock is enough.
int __cdecl HouseConsumeGoods(int building)
{
    const ValueFn value = core::site::Function<ValueFn>(kHouseModelValueSite);
    const u32 esi = Rec(U(building));
    if (Word(esi + kBuildingTable + kBuildingWord1c) == 0) { // 0x484c6d
        Branch(0);
        return S(U(building) * 7u);
    }
    Branch(1);
    const s32 level = SignedWord(esi + kBuildingTable + kBuildingResource); // 0x484c75
    const s32 ebx = value(level, 9);                                    // 0x484c7f
    const s32 ebp = value(level, 0xa);                                  // 0x484c89
    u32 eax = U(value(level, 0xb));                                     // 0x484c93
    if (S(eax) <= 0) {                                                  // 0x484c9f
        Branch(2);
    }
    else {
        Branch(3);
        const u16 cx = Word(esi + kBuildingTable + kBuildingHouseGoodC); // 0x484ca1
        if (S(eax) <= static_cast<s16>(cx)) {                        // 0x484cad
            Branch(4);
            SetWord(esi + kBuildingTable + kBuildingHouseGoodC, static_cast<u16>(cx - static_cast<u16>(eax))); // 0x484cba
        }
        else {
            Branch(5);
            SetWord(esi + kBuildingTable + kBuildingHouseGoodC, 0); // 0x484caf
        }
    }
    if (ebx <= 0) { // 0x484cc3 (signed)
        Branch(6);
    }
    else {
        Branch(7);
        eax = (eax & 0xffff0000u) | Word(esi + kBuildingTable + kBuildingHouseGoodA); // 0x484cc5
        if (ebx <= static_cast<s16>(static_cast<u16>(eax))) {                     // 0x484cd1
            Branch(8);
            eax -= U(ebx);                                                         // 0x484cdc
            SetWord(esi + kBuildingTable + kBuildingHouseGoodA, static_cast<u16>(eax)); // 0x484cde
        }
        else {
            Branch(9);
            SetWord(esi + kBuildingTable + kBuildingHouseGoodA, 0); // 0x484cd3
        }
    }
    if (ebp <= 0) { // 0x484ce9 (signed)
        Branch(10);
        return S(eax);
    }
    Branch(11);
    eax = (eax & 0xffff0000u) | Word(esi + kBuildingTable + kBuildingHouseGoodB); // 0x484ceb
    if (ebp <= static_cast<s16>(static_cast<u16>(eax))) {                     // 0x484cf7
        Branch(12);
        eax -= U(ebp);                                                         // 0x484d03
        SetWord(esi + kBuildingTable + kBuildingHouseGoodB, static_cast<u16>(eax)); // 0x484d05
        return S(eax);
    }
    Branch(13);
    SetWord(esi + kBuildingTable + kBuildingHouseGoodB, 0); // 0x484cf9
    return S(eax);
}

// 0x494d40. eax at the ret: the tile the coordinates give when the house is there; the new count when it is not on
// the map; after a move, the sign bit of the row's quotient.
int __cdecl HouseCheckTile(int building)
{
    const u32 ecx = Rec(U(building));
    const u32 y = U(SignedWord(ecx + kBuildingTable + kBuildingY));  // 0x494d57
    const u32 x = U(SignedWord(ecx + kBuildingTable + kBuildingX));  // 0x494d5e
    const u32 tile = Dword(ecx + kBuildingTable + kBuildingMapOffset); // 0x494d68
    SetByte(ecx + kBuildingTable + kBuildingByte7e, 0);              // 0x494d6e
    const u32 first = Dword(kMapFirstTile);                      // 0x494d78
    const u32 expected = first + x + y * 228u;                   // 0x494d65 .. 0x494d85
    if (tile != expected) {                                      // 0x494d8b
        Branch(0);
    }
    else {
        Branch(1);
        if (FixedSignedWord(tile * 2u + kBuildingGrid) == building) { // 0x494d97
            Branch(2);
            return S(expected);
        }
        Branch(3);
    }
    const u32 moved = Dword(kHouseTileMoved);       // 0x494d99
    const s32 firstHeight = S(Dword(kMapHeight));   // 0x494d9f
    SetDword(kHouseTileMoved, moved + 1u);          // 0x494da4, 0x494da7
    u32 row = 0;
    u32 edx = first;                  // 0x494dad
    if (firstHeight <= 0) {           // 0x494db1 (signed)
        Branch(4);
    }
    else {
        Branch(5);
        const s32 width = S(Dword(kMapWidth)); // 0x494db3: read once (the row loop goes back to 0x494db9)
        for (;;) {
            u32 column = 0;
            if (width <= 0) { // 0x494dbd (signed)
                Branch(6);
            }
            else {
                Branch(7);
                for (;;) {
                    if (FixedSignedWord(edx * 2u + kBuildingGrid) == building) { // 0x494dcd
                        Branch(8);
                        const u32 offset = edx - Dword(kMapFirstTile);     // 0x494e01 .. 0x494e08
                        SetDword(ecx + kBuildingTable + kBuildingMapOffset, edx); // 0x494e0a
                        SetWord(ecx + kBuildingTable + kBuildingX, static_cast<u16>(S(offset) % 0xe4)); // 0x494e18, 0x494e20
                        // 0x494e1a .. 0x494e35: offset / 228 by the reciprocal 0x8fb823ef.
                        const s32 high =
                            static_cast<s32>((static_cast<s64>(S(0x8fb823efu)) * static_cast<s64>(S(offset))) >> 32);
                        u32 quotient = U(S(U(high) + offset) >> 7);
                        const u32 sign = quotient >> 31;
                        quotient += sign;
                        SetWord(ecx + kBuildingTable + kBuildingY, static_cast<u16>(quotient)); // 0x494e38
                        return S(sign);
                    }
                    Branch(9);
                    ++column;
                    ++edx;
                    if (S(column) < width) { // 0x494dd6
                        Branch(10);
                        continue;
                    }
                    Branch(11);
                    break;
                }
            }
            const u32 skip = Dword(kMapRowSkip);     // 0x494dd8
            const s32 height = S(Dword(kMapHeight)); // 0x494dde
            ++row;
            edx += skip;
            if (S(row) < height) { // 0x494de8
                Branch(12);
                continue;
            }
            Branch(13);
            break;
        }
    }
    const u32 gone = Dword(kHouseTileGone);         // 0x494dea
    SetByte(ecx + kBuildingTable + kBuildingState, 4);  // 0x494def
    SetDword(kHouseTileGone, gone + 1u);            // 0x494df7
    return S(gone + 1u);
}

// 0x484d10.
int __cdecl HouseResetDayCounters()
{
    SetDword(kHouseDayCounterA, 0); // 0x484d12
    SetDword(kHouseDayCounterB, 0); // 0x484d17
    return 0;
}

// 0x461520.
int __cdecl CityResetPairIfValid()
{
    if (S(Dword(kCityPairGuard)) < 0) { // 0x46152a
        Branch(0);
        return 0;
    }
    Branch(1);
    SetDword(kCityPair, 0);      // 0x46152c
    SetDword(kCityPair + 4, 0);  // 0x461531
    return 0;
}

// 0x4936a0.
int __cdecl DayResetScratch()
{
    SetDword(kDayScratch + 0x18, 0); // 0x4936a2: 0x91ea60
    SetDword(kDayScratch + 0x14, 0); // 0x4936a7: 0x91ea5c
    SetDword(kDayScratch + 4, 0);    // 0x4936ac: 0x91ea4c
    SetDword(kDayScratch, 0);        // 0x4936b1: 0x91ea48
    return 0;
}

// 0x4df3c0. The two counts are bytes and wrap; eax is the loop's last address.
int __cdecl FigureCountType57()
{
    u8 dl = 0;
    u8 cl = 0;
    SetByte(kCityFigureCount57 + 1, dl); // 0x4df3c4
    SetByte(kCityFigureCount57, cl);     // 0x4df3ca
    // eax is returned whole: with the figures moved (core/hook/relocate.h) it is their new place, as the game has it.
    // Both are counted from where the figure table is now (kFigures is a field of figure 0, not the table's start).
    const u32 figures = kFigureTable + (kFigures - kFigureTable.address);
    u32 eax = figures + kFigureSize + kFigureByte5; // 0x4df3d0: figure 1's +5 (0xdbd91b)
    // 0x4df3fa: the end, 0xe7aed7 in the game's own layout (past the last figure, in the path table); with more
    // records the game's code has the end of the figures as they are now there.
    const u32 end = figures + kFigureTable.Count() * kFigureSize + kFigureByte5;
    for (;;) {
        if (Byte(eax - kFigureByte5 + kFigureState) == 0) { // 0x4df3d9
            Branch(0);
        }
        else {
            Branch(1);
            if (Byte(eax) != 1) { // 0x4df3de
                Branch(2);
            }
            else {
                Branch(3);
                if (Byte(eax - kFigureByte5 + kFigureType) != 0x39) { // 0x4df3e4
                    Branch(4);
                }
                else {
                    Branch(5);
                    cl = static_cast<u8>(cl + 1);                              // 0x4df3e6
                    if (SignedWord(eax - kFigureByte5 + kFigureWord128) >= 0) { // 0x4df3f0
                        Branch(6);
                    }
                    else {
                        Branch(7);
                        dl = static_cast<u8>(dl + 1); // 0x4df3f2
                    }
                }
            }
        }
        eax += kFigureSize;    // 0x4df3f4
        if (S(eax) < S(end)) { // 0x4df3fe
            Branch(8);
            continue;
        }
        Branch(9);
        break;
    }
    SetByte(kCityFigureCount57 + 1, dl); // 0x4df400
    SetByte(kCityFigureCount57, cl);     // 0x4df406
    return S(eax);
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

// The two dwords the original's road access function writes.
const Region kRoadWrites[] = {{kRoadAccessResult, 8}};
// One field of every building.
const Region kBatchWrites[] = {
    {kBuildingTable.address + kBuildingLoads, 2, kBuildingTable.size, kBuildingTable.count},
    {kBuildingTable.address + kBuildingProgress, 2, kBuildingTable.size, kBuildingTable.count}};
const Region kGoodToGetWrites[] = {{kStorageGoodToGet, 4}};
// Four of the queries write nothing themselves and call originals that write nothing (building_cost with kind 5,
// the 1 .. 8 test, the stall type test, science_names: their code reads only). They are registered as stateful all
// the same, because core/reimpl lets a pure registration call only pure replaced functions, not an original run in
// both sides. A stateful registration needs a region: this one, a dword outside the saved game that only 0x48a580
// writes (it is none of the four, and none of their callees reaches it), so declaring it changes nothing in what
// the comparison sees and costs four bytes to back up.
const Region kQueryWrites[] = {{kStorageGoodToGet, 4}};
// +0x64, +0x66 and +0x68 of every building.
const Region kConsumeWrites[] = {
    {kBuildingTable.address + kBuildingHouseGoodC, 6, kBuildingTable.size, kBuildingTable.count}};
// The state, the coordinates and the tile (+0 .. +0xf), and +0x7e of every building; the two counts.
const Region kTileWrites[] = {{kBuildingTable.address, 0x10, kBuildingTable.size, kBuildingTable.count},
                              {kBuildingTable.address + kBuildingByte7e, 1, kBuildingTable.size, kBuildingTable.count},
                              {kHouseTileGone, 8}};
const Region kHouseCounterWrites[] = {{kHouseDayCounterA, 4}, {kHouseDayCounterB, 4}};
const Region kCityPairWrites[] = {{kCityPair, 8}};
const Region kScratchWrites[] = {{kDayScratch, 8}, {kDayScratch + 0x14, 8}};
const Region kFigureCountWrites[] = {{kCityFigureCount57, 2}};

const Callee kRoadCallees[] = {Twice(kRoadAccessSite)};
const Callee kGetCallees[] = {Twice(kBuildingCostSite), Ours(kBuildingStorageAmount)};
const Callee kEmptyCallees[] = {Twice(kBuildingCostSite)};
const Callee kSettingCallees[] = {Twice(kGoodIsFoodSite)};
const Callee kStockCallees[] = {Twice(kTypeIsStallSite), Twice(kGoodIsFoodSite), Twice(kScienceNamesSite)};
const Callee kCostSumCallees[] = {Twice(kTypeIsStallSite), Twice(kBuildingCostSite)};
const Callee kConsumeCallees[] = {Twice(kHouseModelValueSite)};

} // namespace

const Replaced kBuildingPairRoadAccessTile{"building_pair_road_access_tile", 0x4a4780,
                                           {0xa1, 0x08, 0x74, 0x5f, 0x00, 0x56, 0x8b, 0x74}, Cdecl(3),
                                           Stateful(&BuildingPairRoadAccessTile, kRoadWrites), Calls(kRoadCallees),
                                           Branches(2)};
const Replaced kBuildingPairHasRoadAccess{"building_pair_has_road_access", 0x4a3c90,
                                          {0x8b, 0x44, 0x24, 0x0c, 0x53, 0x8b, 0x5c, 0x24}, Cdecl(3),
                                          Stateful(&BuildingPairHasRoadAccess, kRoadWrites), Calls(kRoadCallees),
                                          Branches(2)};
const Replaced kWorkshopStartNextBatch{"workshop_start_next_batch", 0x485610,
                                       {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(1),
                                       Stateful(&WorkshopStartNextBatch, kBatchWrites), Branches(6)};
const Replaced kWorkshopNeedsMaterial{"workshop_needs_material", 0x485310,
                                      {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(1),
                                      Pure(&WorkshopNeedsMaterial), Branches(9)};
const Replaced kStoragePickGoodToGet{"storage_pick_good_to_get", 0x48a580,
                                     {0x83, 0xec, 0x08, 0x53, 0x8b, 0x5c, 0x24, 0x10}, Cdecl(2),
                                     Stateful(&StoragePickGoodToGet, kGoodToGetWrites), Calls(kGetCallees),
                                     Branches(65)};
const Replaced kStoragePickGoodToEmpty{"storage_pick_good_to_empty", 0x48aeb0,
                                       {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8d}, Cdecl(2),
                                       Stateful(&StoragePickGoodToEmpty, kQueryWrites), Calls(kEmptyCallees), Branches(20)};
const Replaced kAgoraGoodSetting{"agora_good_setting", 0x40cd60, {0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x54, 0x24, 0x08},
                                 Cdecl(2), Stateful(&AgoraGoodSetting, kQueryWrites), Calls(kSettingCallees), Branches(8)};
const Replaced kAgoraStallsStock{"agora_stalls_stock", 0x40c7d0, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x33, 0xd2, 0x89},
                                 Cdecl(2), Stateful(&AgoraStallsStock, kQueryWrites), Calls(kStockCallees), Branches(22)};
const Replaced kAgoraStallsCostSum{"agora_stalls_cost_sum", 0x40c8c0, {0x8b, 0x4c, 0x24, 0x04, 0x57, 0x33, 0xff, 0x8d},
                                   Cdecl(1), Stateful(&AgoraStallsCostSum, kQueryWrites), Calls(kCostSumCallees), Branches(6)};
const Replaced kHouseConsumeGoods{"house_consume_goods", 0x484c50, {0x8b, 0x4c, 0x24, 0x04, 0x55, 0x56, 0x8d, 0x04},
                                  Cdecl(1), Stateful(&HouseConsumeGoods, kConsumeWrites), Calls(kConsumeCallees),
                                  Branches(14)};
const Replaced kHouseCheckTile{"house_check_tile", 0x494d40, {0x53, 0x55, 0x56, 0x8b, 0x74, 0x24, 0x10, 0x57}, Cdecl(1),
                               Stateful(&HouseCheckTile, kTileWrites), Branches(14)};
const Replaced kHouseResetDayCounters{"house_reset_day_counters", 0x484d10,
                                      {0x33, 0xc0, 0xa3, 0x80, 0xad, 0xfe, 0x00, 0xa3}, Cdecl(0),
                                      Stateful(&HouseResetDayCounters, kHouseCounterWrites), Branches(0)};
const Replaced kCityResetPairIfValid{"city_reset_pair_if_valid", 0x461520,
                                     {0x8b, 0x0d, 0x64, 0x6a, 0xfe, 0x00, 0x33, 0xc0}, Cdecl(0),
                                     Stateful(&CityResetPairIfValid, kCityPairWrites), Branches(2)};
const Replaced kDayResetScratch{"day_reset_scratch", 0x4936a0, {0x33, 0xc0, 0xa3, 0x60, 0xea, 0x91, 0x00, 0xa3}, Cdecl(0),
                                Stateful(&DayResetScratch, kScratchWrites), Branches(0)};
const Replaced kFigureCountType57{"figure_count_type_57", 0x4df3c0, {0x32, 0xd2, 0x32, 0xc9, 0x88, 0x15, 0xb9, 0xb0},
                                  Cdecl(0), Stateful(&FigureCountType57, kFigureCountWrites), Branches(10)};

} // namespace zeus::reimpl
