// Who takes a good in the city, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x48aac0, 0x5b4440,
// 0x5b4480, 0x5b54d0, 0x488a60).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (which of the two
// where the jump is taken is said at the marks), a jump table one for each place it leads to; reads have the original's
// width, order and number, and eax is returned whole, also where only al is an answer. A number read from a record is
// used as it is, counted from where the table is now. ecx, edx and the flags are not reproduced.
//
// For a storage of the kind 0x3d the share of its workers is upside down in the original (what is needed over what is
// there, of its main building), so there it is 0 only with far more workers than needed. That is kept.
#include "games/zeus/reimpl/building/goods_receivers.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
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
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write of only the low
// byte into a movzx that loses the high bytes).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
// A signed division in 32 bits, as the original's: 0x80000000 divided by -1 faults there and here too (kept a
// run-time division so that no faulting case is folded away). No caller divides by 0.
s32 Divide(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor;
    volatile s32 q = dividend / d;
    return q;
}
u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using ThreeFn = int(__cdecl *)(int a, int b, int c);
using FourFn = int(__cdecl *)(int a, int b, int c, int d);

// The building's fields (besides the ones the headers name).
constexpr u32 kBldState = 0x00;     // byte: 0 none, 1 in use
constexpr u32 kBldArea = 0x14;      // byte
constexpr u32 kBldEntry = 0x20;     // word, signed: above 0 when it is on a road
constexpr u32 kBldRoadX = 0x26;     // word, signed
constexpr u32 kBldRoadY = 0x28;     // word, signed
constexpr u32 kBldWorkers = 0x40;   // word, signed
constexpr u32 kBldByte44 = 0x44;    // byte
constexpr u32 kBldByteC4 = 0xc4;    // byte: flags
constexpr u32 kBldByteDa = 0xda;    // byte

constexpr u32 kMapFirst = 0xda2f80; // dword: the map's first tile in the grids
constexpr u32 kAreaGrid = 0xc4f288; // byte a tile, 228 a row
constexpr u32 kGoodStopped = 0xfe94e0; // dword a good: not 0 while the city does not move it

constexpr int kWorkersNeeded = 5;       // which of a kind's ten numbers 0x433d50 answers
constexpr int kEnough = 0x190;          // the amount a receiver is asked for
constexpr int kMoreThanFits = 1000000;

// Whether the good stands still. The table does not move and the good is not checked against it.
u32 GoodStopped(u32 good)
{
    return *AtFixed<volatile u32>(good * 4u + kGoodStopped);
}

int AcceptsGood(int building, int k) // eax: al is the answer
{
    return core::reimpl::Function<TwoFn>(kBuildingCanAccept)(building, k);
}

} // namespace

const core::site::Site kStoragesAddGoodsSite{"storages_add_goods", 0x489230,
                                             {0x83, 0xec, 0x08, 0xa1, 0xf8, 0xeb, 0x91, 0x00}};

namespace {

// 0x4873f0 (building), __cdecl: not 0 when what this building works with is not wanted in the city. All of eax.
const core::site::Site kGoodsNotNeededSite{"goods_not_needed", 0x4873f0,
                                           {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0xb3, 0x01}};

// One space of the storage against one building that may take its good (0x48ac70 .. 0x48ad76).
bool SpaceSuits(int receiver, u32 r, s32 space, u32 area)
{
    if (space <= 0) { // 0x48ac72
        Branch(37);
        return false;
    }
    Branch(38);
    const u32 c = BuildingAt(U(space));
    if (SignedWord(c + kBuildingLoads) <= 0) { // 0x48ac8f
        Branch(39);
        return false;
    }
    Branch(40);
    const u16 held = Word(c + kBuildingResource);                // 0x48ac95
    if (GoodStopped(U(static_cast<s16>(held))) != 0) {           // 0x48aca8
        Branch(41);
        return false;
    }
    Branch(42);
    if (Byte(r + kBldArea) != area) { // 0x48acb9
        Branch(43);
        return false;
    }
    Branch(44);
    const u16 kind = Word(r + kBuildingType); // 0x48acbf
    bool maybe = true;                        // a kind that is asked about the good 0x11 in its own way
    if (kind == 0x84) {                       // 0x48acc7
        Branch(45);
    }
    else {
        Branch(46);
        if (kind != 0x88) { // 0x48accd
            Branch(47);
            maybe = false;
        }
        else {
            Branch(48);
        }
    }
    if (maybe) {
        if (held != 0x11) { // 0x48acd3
            Branch(49);
        }
        else {
            Branch(50);
            if ((U(core::site::Function<OneFn>(kScienceNamesSite)(0)) & 0xffu) == 0) { // 0x48ace1
                Branch(51);
            }
            else {
                Branch(52);
                if ((Byte(r + kBldByteC4) & 0x60u) != 0) { // 0x48acea
                    Branch(53);
                    return false;
                }
                Branch(54);
                if (Word(r + kBuildingType) != 0x88) { // 0x48acf6
                    Branch(55);
                    return true;
                }
                Branch(56);
                if (Byte(r + kBldByte44) == 0) { // 0x48ad01
                    Branch(57);
                    return false;
                }
                Branch(58);
                if (Word(r + kBuildingFigure) != 0) { // 0x48ad0b
                    Branch(59);
                    return true;
                }
                Branch(60);
                return false;
            }
        }
    }
    const u32 index = U(SignedWord(c + kBuildingResource)) - 7u; // 0x48ad13
    if (index > 0xcu) {                                          // 0x48ad20 (unsigned)
        Branch(61);
        return false;
    }
    Branch(62);
    int k = 0;
    switch (index) { // 0x48ad22, the table at 0x48ae7c
    case 0:
        Branch(63);
        k = 1; // 0x48ad29
        break;
    case 2:
        Branch(64);
        k = 2; // 0x48ad61
        break;
    case 3:
        Branch(65);
        k = 3; // 0x48ad30
        break;
    case 4:
        Branch(66);
        k = 8; // 0x48ad53
        break;
    case 5:
        Branch(67);
        k = 4; // 0x48ad37
        break;
    case 6:
        Branch(68);
        k = 5; // 0x48ad3e
        break;
    case 7:
        Branch(69);
        k = 6; // 0x48ad45
        break;
    case 0xb:
        Branch(70);
        k = 7; // 0x48ad4c
        break;
    case 0xc:
        Branch(71);
        k = 9; // 0x48ad5a
        break;
    default: // the goods 8, 0xf, 0x10 and 0x11
        Branch(72);
        return false; // 0x48ad78
    }
    if ((U(AcceptsGood(receiver, k)) & 0xffu) != 0) { // 0x48ad76
        Branch(73);
        return true;
    }
    Branch(74);
    return false;
}

// Whether the building works with goods and may want some now (0x48abb8 .. 0x48ac26).
bool MayReceive(int receiver, u32 r)
{
    if (Byte(r + kBldState) == 0) { // 0x48abbd
        Branch(12);
        return false;
    }
    Branch(13);
    if (Word(r + kBldWorkers) != 0) { // 0x48abc8
        Branch(14);
    }
    else {
        Branch(15);
        if (Word(r + kBuildingType) != 0x84) { // 0x48abd0
            Branch(16);
            return false;
        }
        Branch(17);
    }
    const u16 kind = Word(r + kBuildingType); // 0x48abd6
    const u32 index = U(static_cast<s16>(kind)) - 0x35u;
    bool worksWithGoods = false;
    if (index > 0x9fu) { // 0x48abe6 (unsigned)
        Branch(18);
    }
    else {
        Branch(19);
        switch (index) { // 0x48abf0, the table at 0x48add4 through the bytes at 0x48addc
        case 0x00:
        case 0x01:
        case 0x02:
        case 0x50:
        case 0x52:
        case 0x53:
        case 0x9f:
            Branch(20);
            worksWithGoods = true;
            break;
        default:
            Branch(21);
            break;
        }
    }
    if (!worksWithGoods) {
        if (kind != 0x84) { // 0x48abfb
            Branch(22);
            return false;
        }
        Branch(23);
        if ((U(core::site::Function<OneFn>(kScienceNamesSite)(0)) & 0xffu) == 0) { // 0x48ac0d
            Branch(24);
            return false;
        }
        Branch(25);
    }
    if (core::site::Function<OneFn>(kGoodsNotNeededSite)(receiver) == 0) { // 0x48ac1e
        Branch(26);
        return true;
    }
    Branch(27);
    if (Word(r + kBuildingType) != 0x84) { // 0x48ac26
        Branch(28);
        return false;
    }
    Branch(29);
    return true;
}

} // namespace

// 0x48aac0. The spaces are followed from the storage through +0x3a, a step for each of its 8 or 15 spaces; a step to 0
// or below is passed over, but the next one goes on from there. Marks: 0, 1 not the kind 0x3d (0x48ab15); 2, 3 no
// workers in its main building (0x48ab48); 4, 5 its +0xda is not 0 (0x48ab64); 6, 7 no workers needed (0x48ab7c); 8, 9
// a share of 0 (0x48ab97); 10, 11 no buildings (0x48abad); 12 .. 29 the building (MayReceive): 12, 13 none (0x48abbd);
// 14, 15 with workers (0x48abc8); 16, 17 nor the kind 0x84 (0x48abd0); 18, 19 a kind past the table (0x48abe6); 20, 21
// the table's two targets; 22, 23 not the kind 0x84 (0x48abfb); 24, 25 0x4200f0 says no (0x48ac0d); 26, 27 its goods
// are wanted (0x48ac1e); 28, 29 not the kind 0x84 (0x48ac26). How many spaces: 30, 31 the kind 0x3a (0x48ac36); 32, 33
// up to 0x3c (0x48ac3b); 34, 35 up to 0x3e (0x48ac45); 36 the number is above 0 (0x48ac56 is never taken: it is 8 or
// 15, so that side has no mark). 37 .. 74 a space (SpaceSuits): 37, 38 none (0x48ac72); 39, 40 empty (0x48ac8f); 41, 42
// a good that stands still (0x48aca8); 43, 44 another area (0x48acb9); 45, 46 the kind 0x84 (0x48acc7); 47, 48 nor 0x88
// (0x48accd); 49, 50 not the good 0x11 (0x48acd3); 51, 52 0x4200f0 says no (0x48ace1); 53, 54 flags 0x60 (0x48acea);
// 55, 56 not the kind 0x88 (0x48acf6); 57, 58 its +0x44 is 0 (0x48ad01); 59, 60 it has a figure out (0x48ad0b); 61, 62
// a good past the table (0x48ad20); 63 .. 72 the table's ten targets; 73, 74 it is taken (0x48ad76). 75, 76 more spaces
// (0x48ad83); 77, 78 more buildings (0x48ada7).
int __cdecl StorageFindGoodToSend(int building)
{
    const u32 b = BuildingAt(U(building));
    const u32 row = U(SignedWord(b + kBldRoadY)) * 228u;    // 0x48aade
    const u32 first = Dword(kMapFirst);                     // 0x48aaeb
    const u32 column = U(SignedWord(b + kBldRoadX));        // 0x48aaf4
    const u32 area = *AtFixed<volatile u8>(first + column + row + kAreaGrid); // 0x48aaff
    const u16 kind = Word(b + kBuildingType);               // 0x48ab0a
    s32 share;
    if (kind != 0x3d) { // 0x48ab15
        Branch(0);
        if (Byte(b + kBldByteDa) != 0) { // 0x48ab64
            Branch(4);
            return -1;
        }
        Branch(5);
        const s32 needed =
            core::site::Function<TwoFn>(kBuildingCostSite)(static_cast<s16>(kind), kWorkersNeeded); // 0x48ab70
        if (needed <= 0) {                                                                          // 0x48ab7c
            Branch(6);
            return -1;
        }
        Branch(7);
        share = Divide(S(U(SignedWord(b + kBldWorkers)) * 100u), needed); // 0x48ab82 .. 0x48ab93
    }
    else {
        Branch(1);
        const u32 main = BuildingAt(U(SignedWord(b + kBuildingPrevPart))); // 0x48ab17
        const s32 mainKind = SignedWord(main + kBuildingType);             // 0x48ab2f
        const s32 workers = SignedWord(main + kBldWorkers);                // 0x48ab36
        const s32 needed = core::site::Function<TwoFn>(kBuildingCostSite)(mainKind, kWorkersNeeded); // 0x48ab3e
        if (workers == 0) {                                                                          // 0x48ab48
            Branch(2);
            return -1;
        }
        Branch(3);
        share = Divide(S(U(needed) * 100u), workers); // 0x48ab4e .. 0x48ab58
    }
    if (share == 0) { // 0x48ab97
        Branch(8);
        return -1;
    }
    Branch(9);
    if (S(Dword(kBuildingHighestIdInUse)) < 1) { // 0x48abad
        Branch(10);
        return -1;
    }
    Branch(11);
    for (s32 i = 1;;) {
        const u32 r = BuildingAt(U(i));
        if (MayReceive(i, r)) {
            const s32 own = SignedWord(b + kBuildingType); // 0x48ac2c
            s32 spaces = 8;
            if (own == 0x3a) { // 0x48ac36
                Branch(30);
            }
            else {
                Branch(31);
                if (own <= 0x3c) { // 0x48ac3b
                    Branch(32);
                }
                else {
                    Branch(33);
                    if (own <= 0x3e) { // 0x48ac45
                        Branch(34);
                        spaces = 0xf;
                    }
                    else {
                        Branch(35);
                    }
                }
            }
            Branch(36); // 0x48ac56
            s32 space = building;
            for (s32 step = 0;;) {
                space = SignedWord(BuildingAt(U(space)) + kBuildingNextPart); // 0x48ac68
                if (SpaceSuits(i, r, space, area)) {
                    return SignedWord(BuildingAt(U(space)) + kBuildingResource); // 0x48adc8
                }
                ++step;
                if (step < spaces) { // 0x48ad83
                    Branch(75);
                    continue;
                }
                Branch(76);
                break;
            }
        }
        const s32 highest = S(Dword(kBuildingHighestIdInUse)); // 0x48ad95
        i = S(U(i) + 1u);
        if (i <= highest) { // 0x48ada7
            Branch(77);
            continue;
        }
        Branch(78);
        return -1;
    }
}

// 0x5b4440. Marks: 0, 1 no building that works with it takes it (0x5b445c).
int __cdecl GoodsReceiverExists(int good, int amount, int area, int building)
{
    const u32 workshop = U(core::reimpl::Function<ThreeFn>(kWorkshopReceiverExists)(good, area, building)); // 0x5b4452
    if ((workshop & 0xffu) == 0) {                                                                          // 0x5b445c
        Branch(0);
        const u32 storage =
            U(core::reimpl::Function<FourFn>(kStorageFindReceiver)(good, amount, area, building)); // 0x5b446c
        return S(WithAl(storage, (storage & 0xffu) != 0 ? 1u : 0u));                               // 0x5b4478
    }
    Branch(1);
    return S(WithAl(workshop, 1));
}

// 0x5b4480. A good the table does not know is asked for as -1. Marks: 0, 1 no buildings (0x5b4490); 2, 3 not in use
// (0x5b44a7); 4, 5 not on a road (0x5b44b1); 6, 7 another area (0x5b44c2); 8, 9 the one left out (0x5b44ca); 10, 11 its
// goods are not wanted (0x5b44db); 12, 13 a kind past the table (0x5b44ed); 14, 15 the table's two targets; 16, 17 no
// workers (0x5b4503); 18, 19 a good past the table (0x5b450b); 20 .. 29 the table's ten targets; 30, 31 it is taken
// (0x5b4562); 32, 33 more buildings (0x5b4572).
int __cdecl WorkshopReceiverExists(int good, int area, int building)
{
    u32 highest = Dword(kBuildingHighestIdInUse); // 0x5b4480
    if (S(highest) < 1) {                         // 0x5b4490
        Branch(0);
        return S(WithAl(highest, 0));
    }
    Branch(1);
    for (s32 i = 1;;) {
        const u32 r = BuildingAt(U(i));
        do {
            if (Byte(r + kBldState) != 1) { // 0x5b44a7
                Branch(2);
                break;
            }
            Branch(3);
            if (SignedWord(r + kBldEntry) <= 0) { // 0x5b44b1
                Branch(4);
                break;
            }
            Branch(5);
            if (Byte(r + kBldArea) != U(area)) { // 0x5b44c2: all 32 bits of the argument
                Branch(6);
                break;
            }
            Branch(7);
            if (i == building) { // 0x5b44ca
                Branch(8);
                break;
            }
            Branch(9);
            if (core::site::Function<OneFn>(kGoodsNotNeededSite)(i) != 0) { // 0x5b44db
                Branch(10);
                break;
            }
            Branch(11);
            const u32 index = U(SignedWord(r + kBuildingType)) - 0x35u; // 0x5b44e1
            if (index > 0x9fu) {                                        // 0x5b44ed (unsigned)
                Branch(12);
                break;
            }
            Branch(13);
            bool worksWithGoods = false;
            switch (index) { // 0x5b44f7, the table at 0x5b4588 through the bytes at 0x5b4590
            case 0x00:
            case 0x01:
            case 0x02:
            case 0x50:
            case 0x52:
            case 0x53:
            case 0x9f:
                Branch(14);
                worksWithGoods = true;
                break;
            default:
                Branch(15);
                break;
            }
            if (!worksWithGoods) {
                break;
            }
            if (Word(r + kBldWorkers) == 0) { // 0x5b4503
                Branch(16);
                break;
            }
            Branch(17);
            int k = -1;                       // 0x5b4553
            const u32 which = U(good) - 7u;   // 0x5b4505
            if (which > 0xcu) {               // 0x5b450b (unsigned)
                Branch(18);
            }
            else {
                Branch(19);
                switch (which) { // 0x5b450d, the table at 0x5b4630
                case 0:
                    Branch(20);
                    k = 1; // 0x5b4514
                    break;
                case 2:
                    Branch(21);
                    k = 2; // 0x5b454c
                    break;
                case 3:
                    Branch(22);
                    k = 3; // 0x5b451b
                    break;
                case 4:
                    Branch(23);
                    k = 8; // 0x5b453e
                    break;
                case 5:
                    Branch(24);
                    k = 4; // 0x5b4522
                    break;
                case 6:
                    Branch(25);
                    k = 5; // 0x5b4529
                    break;
                case 7:
                    Branch(26);
                    k = 6; // 0x5b4530
                    break;
                case 0xb:
                    Branch(27);
                    k = 7; // 0x5b4537
                    break;
                case 0xc:
                    Branch(28);
                    k = 9; // 0x5b4545
                    break;
                default: // the goods 8, 0xf, 0x10 and 0x11
                    Branch(29);
                    break;
                }
            }
            const u32 accepts = U(AcceptsGood(i, k)); // 0x5b4558
            if ((accepts & 0xffu) != 0) {             // 0x5b4562
                Branch(30);
                return S(WithAl(accepts, 1));
            }
            Branch(31);
        } while (false);
        highest = Dword(kBuildingHighestIdInUse); // 0x5b4564
        i = S(U(i) + 1u);
        if (i <= S(highest)) { // 0x5b4572
            Branch(32);
            continue;
        }
        Branch(33);
        return S(WithAl(highest, 0));
    }
}

// 0x5b54d0. Marks: 0, 1 not the kind 0x3d (0x5b54f1); 2, 3 no workers in its main building (0x5b5524); 4, 5 its +0xda
// is not 0 (0x5b5540); 6, 7 no workers needed (0x5b5554); 8, 9 a share of 0 (0x5b556b); 10, 11 the building 0 or below,
// looked at already (0x5b556f); 12, 13 none of the good (0x5b5581); 14, 15 the good stands still (0x5b558c); 16, 17
// nobody takes it (0x5b55a8).
int __cdecl StorageCanSendGood(int building, int good)
{
    const u32 b = BuildingAt(U(building));
    const u16 kind = Word(b + kBuildingType); // 0x5b54e6
    s32 share;
    if (kind != 0x3d) { // 0x5b54f1
        Branch(0);
        if (Byte(b + kBldByteDa) != 0) { // 0x5b5540
            Branch(4);
            return -1;
        }
        Branch(5);
        const s32 needed =
            core::site::Function<TwoFn>(kBuildingCostSite)(static_cast<s16>(kind), kWorkersNeeded); // 0x5b5548
        if (needed <= 0) {                                                                          // 0x5b5554
            Branch(6);
            return -1;
        }
        Branch(7);
        share = Divide(S(U(SignedWord(b + kBldWorkers)) * 100u), needed); // 0x5b5556 .. 0x5b5567
    }
    else {
        Branch(1);
        const u32 main = BuildingAt(U(SignedWord(b + kBuildingPrevPart))); // 0x5b54f3
        const s32 workers = SignedWord(main + kBldWorkers);                // 0x5b550b
        const s32 mainKind = SignedWord(main + kBuildingType);             // 0x5b5512
        const s32 needed = core::site::Function<TwoFn>(kBuildingCostSite)(mainKind, kWorkersNeeded); // 0x5b551a
        if (workers == 0) {                                                                          // 0x5b5524
            Branch(2);
            return -1;
        }
        Branch(3);
        share = Divide(S(U(needed) * 100u), workers); // 0x5b552a .. 0x5b5534
    }
    if (share == 0) { // 0x5b556b
        Branch(8);
        return -1;
    }
    Branch(9);
    if (building <= 0) { // 0x5b556f
        Branch(10);
        return -1;
    }
    Branch(11);
    if (core::reimpl::Function<TwoFn>(kBuildingStorageAmount)(building, good) <= 0) { // 0x5b5581
        Branch(12);
        return -1;
    }
    Branch(13);
    if (GoodStopped(U(good)) != 0) { // 0x5b558c
        Branch(14);
        return -1;
    }
    Branch(15);
    const u32 area = Byte(b + kBldArea); // 0x5b5591
    if ((U(core::reimpl::Function<FourFn>(kGoodsReceiverExists)(good, kEnough, S(area), building)) & 0xffu) ==
        0) { // 0x5b55a8
        Branch(16);
        return -1;
    }
    Branch(17);
    return good;
}

// 0x488a60. No jump.
int __cdecl StoragesRoomForGood(int good)
{
    return core::site::Function<FourFn>(kStoragesAddGoodsSite)(good, kMoreThanFits, 0, 1); // 0x488a6e
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// None of these functions writes anything itself.
//
// What 0x4873f0 writes: only the number of the player's city, looked up anew when it is out of date (0x4621e0 through
// 0x460f90), and only for a building of the kind 0x25. The count of the goods in a building's +0xa8 (0x40f630), further
// down its calls, is not reached: 0x460f90 is asked there for the goods 0xc and 0xd alone and leaves at 0x460fbf.
constexpr Region kPlayerCityCache{0x903128, 4};
// A dword only 0x48a580 writes, outside the saved game. It stands for "nothing": a stateful registration has to name
// some memory. 0x5b4780's registration declares it for the same reason.
constexpr Region kUnwritten{kStorageGoodToGet, 4};

// 0x48aac0 asks 0x4873f0 only for kinds it answers without the city's number.
const Region kNoWrites[] = {kUnwritten};
const Region kWorkshopWrites[] = {kPlayerCityCache};
const Region kReceiverWrites[] = {kPlayerCityCache, kUnwritten};

const Callee kFindCallees[] = {Twice(kBuildingCostSite), Twice(kScienceNamesSite), Twice(kGoodsNotNeededSite),
                               Ours(kBuildingCanAccept)};
const Callee kReceiverCallees[] = {Ours(kWorkshopReceiverExists), Ours(kStorageFindReceiver)};
const Callee kWorkshopCallees[] = {Twice(kGoodsNotNeededSite), Ours(kBuildingCanAccept)};
const Callee kCanSendCallees[] = {Twice(kBuildingCostSite), Ours(kBuildingStorageAmount), Ours(kGoodsReceiverExists)};
const Callee kRoomCallees[] = {Twice(kStoragesAddGoodsSite)};

} // namespace

const Replaced kStorageFindGoodToSend{"storage_send_find", 0x48aac0, {0x83, 0xec, 0x10, 0x53, 0x55, 0x56, 0x57, 0x8b},
                                      Cdecl(1), Stateful(&StorageFindGoodToSend, kNoWrites), Calls(kFindCallees),
                                      Branches(79)};
const Replaced kGoodsReceiverExists{"goods_receiver", 0x5b4440, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x8b, 0x74},
                                    Cdecl(4), Stateful(&GoodsReceiverExists, kReceiverWrites), Calls(kReceiverCallees),
                                    Branches(2)};
const Replaced kWorkshopReceiverExists{"workshop_receiver", 0x5b4480, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x55, 0x56},
                                       Cdecl(3), Stateful(&WorkshopReceiverExists, kWorkshopWrites),
                                       Calls(kWorkshopCallees), Branches(34)};
const Replaced kStorageCanSendGood{"storage_can_send", 0x5b54d0, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8d},
                                   Cdecl(2), Stateful(&StorageCanSendGood, kReceiverWrites), Calls(kCanSendCallees),
                                   Branches(18)};
const Replaced kStoragesRoomForGood{"storages_room", 0x488a60, {0x8b, 0x44, 0x24, 0x04, 0x6a, 0x01, 0x6a, 0x00},
                                    Cdecl(1), Stateful(&StoragesRoomForGood, kNoWrites), Calls(kRoomCallees),
                                    Branches(0)};

} // namespace zeus::reimpl
