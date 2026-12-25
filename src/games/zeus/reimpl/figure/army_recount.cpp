// The armies counted again from their figures, and their morale, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4de210, 0x4ddff0,
// 0x4de080).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), except the sides named at each function that the original's own code never takes; reads and writes
// have the original's width, order and number, and eax is returned whole. An army's or a figure's number read from a
// record is used as it is, whatever it is, counted from where the table is now; so are the ends of the walks. The
// events and the two lists of the recount do not move (core/hook/site.h AtFixed). ecx, edx and the flags are not
// reproduced.
#include "games/zeus/reimpl/figure/army_recount.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_carriers.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::EntryRegisters;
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
void SetByte(u32 address, u32 v)
{
    *At<volatile u8>(address) = static_cast<u8>(v);
}
void SetWord(u32 address, u32 v)
{
    *At<volatile u16>(address) = static_cast<u16>(v);
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
void AddToWord(u32 address, u32 v) // add word ptr: wraps
{
    volatile u16 *const p = At<volatile u16>(address);
    *p = static_cast<u16>(*p + v);
}
void Increment(u32 address) // inc dword ptr
{
    volatile u32 *const p = At<volatile u32>(address);
    *p = *p + 1u;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
constexpr s32 Signed(u16 v)
{
    return static_cast<s16>(v);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return Signed(Word(address));
}
// The low byte of eax replaced, as the original leaves it. The value goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write of only the
// low part into a movzx that loses the rest).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using NoneFn = int(__cdecl *)();

// The army's fields.
constexpr u32 kInUse = 0x00;       // byte: 1
constexpr u32 kByte03 = 0x03;    // byte: no figure's +0x63 is other than 1
constexpr u32 kType = 0x04;        // word
constexpr u32 kPlaces = 0x08;      // eight words: the figures
constexpr u32 kStrength = 0x28;     // byte: how many
constexpr u32 kMorale = 0x2c;      // word, signed
constexpr u32 kOwn = 0x42;         // byte: 0 an invading one
constexpr u32 kSeen = 0x43;        // byte
constexpr u32 kValueSum = 0x4a;    // word: its figures' +0x98
constexpr u32 kStatSum = 0x4c;     // word: its figures' item 1
constexpr u32 kAtRest = 0x5a;      // word: every figure's +0x11 is 8
constexpr u32 kByte67 = 0x67;      // byte
constexpr u32 kByte69 = 0x69;      // byte
constexpr u32 kEvent = 0x78;       // word, signed
constexpr u32 kDword94 = 0x94;     // dword

// The figure's.
constexpr u32 kFigKind = 0x0a;  // byte
constexpr u32 kFigInUse = 0x0e; // byte: 1
constexpr u32 kFigByte11 = 0x11;
constexpr u32 kFigArmy = 0x60;  // word, signed
constexpr u32 kFigPlace = 0x62; // byte
constexpr u32 kFigByte63 = 0x63; // byte
constexpr u32 kFigValue = 0x98; // its low word is read

// The building's.
constexpr u32 kBldType = 0x10;      // word, signed
constexpr u32 kBldSoldiers = 0xe4;  // dword

constexpr s32 kLastFixedArmy = 0x14; // the armies up to it keep their places unless both dwords below are 0
constexpr u32 kKeepPlacesA = 0xfeb084, kKeepPlacesB = 0xfeb3ec;

constexpr u32 kBuildingHighest = 0x91ebf8;
constexpr u32 kEventCount = 0x9173f0, kEvents = 0x9173f4, kEventSize = 0x7c, kEventActive = 0x32;
constexpr u32 kSpecialEvent = 0x8c, kSpecialRecord = 0x91b7c4; // its record is at a place of its own

// The lists of this function alone: the events of the armies that were cleared, and whether each is over.
constexpr u32 kOverFlags = 0xdb69c0; // bytes
constexpr u32 kOverEvents = 0xdb6a24; // dwords

constexpr u32 kSoldiersA = 0xfe91d2, kSoldiersB = 0xfe91d4; // words: weighted by kind
constexpr u32 kKindB = 0xfeb430, kKindC = 0xfeb434, kKindD = 0xfeb438;             // the kinds 0xb, 0xc, 0xd
constexpr u32 kCalledUpB = 0xfeb458, kCalledUpC = 0xfeb45c, kCalledUpD = 0xfeb460; // in armies whose +3 is 0
constexpr u32 kOwnFigures = 0xef57c8, kOwnArmies = 0xef57cc;
constexpr u32 kInvaders = 0xef57d0, kInvadingArmies = 0xef57d4;
constexpr u32 kMarkedAgain = 0xfeb0b6, kSides = 0xfeb0bb, kSidesAgain = 0xfeb0bc, kMarked = 0xfeb0bd,
              kSideFigures = 0xfeb0bf; // bytes

u32 ArmyAt(u32 n)
{
    return kArmyTable + n * kArmyTable.size;
}
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}

// 0x4de2ae .. 0x4de3f3: each figure in use of a soldier's kind goes into its army.
void CountFigures(bool allPlaces)
{
    const TwoFn stat = core::site::Function<TwoFn>(kFigureStatSite);
    const OneFn is33 = core::reimpl::Function<OneFn>(kTypeIs33);
    const OneFn is33Or3b = core::reimpl::Function<OneFn>(kTypeIs33Or3b);
    const u32 end = kFigureTable.End();
    u32 number = 1;
    for (u32 figure = FigureAt(1);;) {
        do {
            if (Byte(figure + kFigInUse) != 1) { // 0x4de2bc
                Branch(12);
                break;
            }
            Branch(13);
            const u8 kind = Byte(figure + kFigKind); // 0x4de2c2
            u32 army = 0;
            bool soldier = false;
            if (kind < 0x0b) { // 0x4de2c7
                Branch(14);
            }
            else {
                Branch(15);
                if (kind > 0x0d) { // 0x4de2cb
                    Branch(16);
                }
                else {
                    Branch(17);
                    soldier = true;
                }
            }
            if (soldier) {
                army = U(SignedWord(figure + kFigArmy)); // 0x4de2cd
                if (kind == 0x0b) {                      // 0x4de2d9
                    Branch(18);
                    AddToWord(kSoldiersA, 1); // 0x4de2f9
                }
                else {
                    Branch(19);
                    if (kind == 0x0c) { // 0x4de2dc
                        Branch(20);
                        AddToWord(kSoldiersA, 2); // 0x4de2ef
                    }
                    else {
                        Branch(21);
                        Branch(136);              // 0x4de2df
                        AddToWord(kSoldiersA, 3); // 0x4de2e5
                    }
                }
            }
            else {
                bool other = false;
                if (kind == 0x28) { // 0x4de304
                    Branch(22);
                    other = true;
                }
                else {
                    Branch(23);
                    if (kind == 0x2a) { // 0x4de308
                        Branch(24);
                        other = true;
                    }
                    else {
                        Branch(25);
                        if (kind == 0x29) { // 0x4de30c
                            Branch(26);
                            other = true;
                        }
                        else {
                            Branch(27);
                        }
                    }
                }
                if (other) {
                    army = U(SignedWord(figure + kFigArmy)); // 0x4de33c
                    if (kind == 0x28) {                      // 0x4de348
                        Branch(32);
                        AddToWord(kSoldiersB, 1); // 0x4de364
                    }
                    else {
                        Branch(33);
                        if (kind == 0x29) { // 0x4de34b
                            Branch(34);
                            AddToWord(kSoldiersB, 2); // 0x4de35a
                        }
                        else {
                            Branch(35);
                            Branch(137);              // 0x4de34e
                            AddToWord(kSoldiersB, 3); // 0x4de350
                        }
                    }
                }
                else {
                    if ((U(is33(kind)) & 0xffu) != 0) { // 0x4de314, 0x4de31e
                        Branch(28);
                    }
                    else {
                        Branch(29);
                        if ((U(is33Or3b(Byte(figure + kFigKind))) & 0xffu) == 0) { // 0x4de322, 0x4de330
                            Branch(30);
                            break;
                        }
                        Branch(31);
                    }
                    army = U(SignedWord(figure + kFigArmy)); // 0x4de336
                }
            }
            const u32 a = ArmyAt(army);
            SetByte(a + kStrength, Byte(a + kStrength) + 1u);           // 0x4de379
            AddToWord(a + kStatSum, U(stat(S(number), 1)));           // 0x4de37f, 0x4de384
            const u16 value = Word(figure + kFigValue);               // 0x4de38b
            const u8 byte63 = Byte(figure + kFigByte63);               // 0x4de392
            AddToWord(a + kValueSum, value);                          // 0x4de395
            if (byte63 == 1) {                                        // 0x4de3a1
                Branch(36);
            }
            else {
                Branch(37);
                SetByte(a + kByte03, 0); // 0x4de3a3
            }
            if (allPlaces) { // 0x4de3b0
                Branch(38);
            }
            else {
                Branch(39);
                if (S(army) <= kLastFixedArmy) { // 0x4de3b5
                    Branch(40);
                    break;
                }
                Branch(41);
            }
            u32 place = 0;
            for (;;) {
                if (Word(a + kPlaces + place * 2) == 0) { // 0x4de3c3
                    Branch(42);
                    SetByte(figure + kFigPlace, place);        // 0x4de3d3
                    SetWord(a + kPlaces + place * 2, number); // 0x4de3de
                    break;
                }
                Branch(43);
                ++place;
                if (place < 8) { // 0x4de3cc
                    Branch(44);
                    continue;
                }
                Branch(45);
                break;
            }
        } while (false);
        figure += kFigureTable.size; // 0x4de3e6
        ++number;
        if (S(figure) < S(end)) { // 0x4de3f3
            Branch(46);
            continue;
        }
        Branch(47);
        return;
    }
}

// 0x4de4c6 .. 0x4de5db: an army that is the city's own, or has +0x94, and has figures. Its places are read one per
// figure, past the eighth too (what follows them in the record is then taken for a figure's number).
void OneOwnArmy(u32 army)
{
    const s32 before = SignedWord(army + kAtRest); // 0x4de4c6
    SetWord(army + kAtRest, 1);                    // 0x4de4ca
    static_cast<void>(Byte(army + kStrength));      // 0x4de4d0; not 0: it was read above 0 at 0x4de4c0
    Branch(138);
    s32 k = 0;
    for (u32 place = army + kPlaces;; place += 2) {
        const s32 figure = SignedWord(place); // 0x4de4de
        const u32 f = FigureAt(U(figure));
        if (figure == 0) { // 0x4de4e3
            Branch(66);
        }
        else {
            Branch(67);
            if (Byte(f + kFigByte11) == 8) { // 0x4de4f5
                Branch(68);
            }
            else {
                Branch(69);
                SetWord(army + kAtRest, 0); // 0x4de4f7
            }
        }
        if (Dword(army + kDword94) != 0) { // 0x4de502
            Branch(70);
        }
        else {
            Branch(71);
            const u8 kind = Byte(f + kFigKind); // 0x4de50e: figure 0 too
            if (kind == 0x0b) {                 // 0x4de518
                Branch(72);
                const u32 n = Dword(kKindB); // 0x4de558
                const u8 byte03 = Byte(army + kByte03);
                SetDword(kKindB, n + 1);
                if (byte03 != 0) { // 0x4de56a
                    Branch(82);
                }
                else {
                    Branch(83);
                    Increment(kCalledUpB); // 0x4de56c
                }
            }
            else {
                Branch(73);
                if (kind == 0x0c) { // 0x4de51b
                    Branch(74);
                    const u32 n = Dword(kKindC); // 0x4de53c
                    const u8 byte03 = Byte(army + kByte03);
                    SetDword(kKindC, n + 1);
                    if (byte03 != 0) { // 0x4de54e
                        Branch(80);
                    }
                    else {
                        Branch(81);
                        Increment(kCalledUpC); // 0x4de550
                    }
                }
                else {
                    Branch(75);
                    if (kind != 0x0d) { // 0x4de51e
                        Branch(76);
                    }
                    else {
                        Branch(77);
                        const u32 n = Dword(kKindD); // 0x4de520
                        const u8 byte03 = Byte(army + kByte03);
                        SetDword(kKindD, n + 1);
                        if (byte03 != 0) { // 0x4de532
                            Branch(78);
                        }
                        else {
                            Branch(79);
                            Increment(kCalledUpD); // 0x4de534
                        }
                    }
                }
            }
        }
        ++k;
        if (k < Byte(army + kStrength)) { // 0x4de57d
            Branch(84);
            continue;
        }
        Branch(85);
        break;
    }
    if (Word(army + kAtRest) == 0) { // 0x4de588
        Branch(86);
    }
    else {
        Branch(87);
        SetByte(army + kSeen, 1); // 0x4de58a
    }
    const u32 armies = Dword(kOwnArmies);   // 0x4de58e
    const u32 figures = Dword(kOwnFigures); // 0x4de594
    const u32 here = Byte(army + kStrength);
    SetDword(kOwnArmies, armies + 1);
    const u16 type = Word(army + kType); // 0x4de5a8
    SetDword(kOwnFigures, figures + here);
    if (type != 0x0d) { // 0x4de5b3
        Branch(88);
        return;
    }
    Branch(89);
    if (before != 0) { // 0x4de5b7
        Branch(90);
    }
    else {
        Branch(91);
        if (Word(army + kAtRest) != 1) { // 0x4de5be
            Branch(92);
        }
        else {
            Branch(93);
            core::site::Function<OneFn>(kSoundStubSite)(0x9e); // 0x4de5c5
        }
    }
    const u32 now = Dword(kOwnFigures); // 0x4de5cd
    SetDword(kOwnFigures, now + (Byte(army + kStrength) >> 1));
}

// 0x4de418 .. 0x4de5ec; the answer: how many events went on the list of those whose army was cleared.
u32 CountArmies()
{
    const u32 end = kArmyTable.End();
    u32 listed = 0;
    for (u32 army = ArmyAt(1);;) {
        do {
            if (Byte(army + kInUse) != 1) { // 0x4de429
                Branch(48);
                break;
            }
            Branch(49);
            if (Byte(army + kByte69) != 0) { // 0x4de434
                Branch(50);
                break;
            }
            Branch(51);
            bool own = true;
            if (Byte(army + kOwn) != 0) { // 0x4de43d
                Branch(52);
            }
            else {
                Branch(53);
                if (Dword(army + kDword94) != 0) { // 0x4de442
                    Branch(54);
                }
                else {
                    Branch(55);
                    own = false;
                }
            }
            if (own) {
                if (Byte(army + kStrength) == 0) { // 0x4de4c0
                    Branch(64);
                    break;
                }
                Branch(65);
                OneOwnArmy(army);
                break;
            }
            const u8 figures = Byte(army + kStrength); // 0x4de444
            if (figures != 0) {                       // 0x4de449
                Branch(57);
                const u32 armies = Dword(kInvadingArmies); // 0x4de44b
                const u32 invaders = Dword(kInvaders);
                SetDword(kInvadingArmies, armies + 1);
                SetDword(kInvaders, invaders + figures);
                break;
            }
            Branch(56);
            bool known = false;
            if (listed == 0) { // 0x4de478
                Branch(58);
            }
            else {
                Branch(59);
                const u32 event = U(SignedWord(army + kEvent)); // 0x4de47a
                for (u32 k = 0;;) {
                    if (*AtFixed<volatile u32>(kOverEvents + k * 4) == event) { // 0x4de485
                        Branch(60);
                        known = true;
                        break;
                    }
                    Branch(61);
                    ++k;
                    if (S(k) < S(listed)) { // 0x4de491
                        Branch(62);
                        continue;
                    }
                    Branch(63);
                    break;
                }
            }
            if (!known) {
                const u32 event = U(SignedWord(army + kEvent));                   // 0x4de497
                *AtFixed<volatile u8>(kOverFlags + listed) = 1;                   // 0x4de49b
                *AtFixed<volatile u32>(kOverEvents + listed * 4) = event;         // 0x4de4a3
                ++listed;
            }
            for (u32 at = 0; at < 0x27; ++at) { // 0x4de4b4: the whole record cleared
                SetDword(army + at * 4, 0);
            }
        } while (false);
        army += kArmyTable.size; // 0x4de5e0
        if (S(army) < S(end)) {  // 0x4de5ec
            Branch(94);
            continue;
        }
        Branch(95);
        return listed;
    }
}

// 0x4de5f2 .. 0x4de65d: the soldiers of the kinds 0xc and 0xd in armies whose +3 is 0 (called up), given out to the
// houses of the types 9 .. 14. One that wants more than are left gets them, and they are not taken off: every later one
// that wants more gets the same. The answer: eax, the highest building number read last.
u32 HousesGiveSoldiers()
{
    const OneFn gapB = core::reimpl::Function<OneFn>(kHouseLevelGapB);
    const OneFn gapA = core::reimpl::Function<OneFn>(kHouseLevelGapA);
    const u32 calledUpD = Dword(kCalledUpD); // 0x4de5f2
    u32 left = calledUpD + Dword(kCalledUpC);
    u32 eax = Dword(kBuildingHighest); // 0x4de602
    if (S(eax) < 0) {                  // 0x4de609
        Branch(96);
        return eax;
    }
    Branch(97);
    s32 number = 0;
    for (u32 building = kBuildingTable;; building += kBuildingTable.size) {
        do {
            if (Byte(building) != 1) { // 0x4de617
                Branch(98);
                break;
            }
            Branch(99);
            const s32 type = SignedWord(building + kBldType); // 0x4de619
            if (type < 9) {                                   // 0x4de623
                Branch(100);
                break;
            }
            Branch(101);
            if (type > 0x0e) { // 0x4de628
                Branch(102);
                break;
            }
            Branch(103);
            const u32 first = U(gapB(number));       // 0x4de62b
            const u32 wants = first + U(gapA(number)); // 0x4de633
            SetDword(building + kBldSoldiers, 0);    // 0x4de63f
            if (S(wants) > S(left)) {                // 0x4de645
                Branch(104);
                SetDword(building + kBldSoldiers, left); // 0x4de64d
                break;
            }
            Branch(105);
            SetDword(building + kBldSoldiers, wants); // 0x4de647
            left -= wants;
        } while (false);
        eax = Dword(kBuildingHighest); // 0x4de64f
        ++number;
        if (number <= S(eax)) { // 0x4de65d
            Branch(106);
            continue;
        }
        Branch(107);
        return eax;
    }
}

// 0x4de65f .. 0x4de714: the city's own armies counted; a listed event is not over while another invading
// army (+0x42 0) has it. One of the city's own with the same event does not count.
u32 CountSides(u32 eax, u32 listed)
{
    SetByte(kMarked, 0); // 0x4de665
    SetByte(kSideFigures, 0);
    SetByte(kSidesAgain, 0);
    SetByte(kSides, 0);
    SetByte(kMarkedAgain, 0);
    u32 own = 0; // bl
    const u32 end = kArmyTable.End();
    for (u32 army = ArmyAt(1);;) {
        do {
            if (Byte(army + kInUse) != 1) { // 0x4de68e
                Branch(108);
                break;
            }
            Branch(109);
            if (Byte(army + kOwn) == 0) { // 0x4de693
                Branch(111);
                eax = 0;
                if (S(listed) <= 0) { // 0x4de699
                    Branch(112);
                    break;
                }
                Branch(113);
                const u32 event = U(SignedWord(army + kEvent)); // 0x4de69b
                for (;;) {
                    if (event != *AtFixed<volatile u32>(kOverEvents + eax * 4)) { // 0x4de6a6
                        Branch(114);
                    }
                    else {
                        Branch(115);
                        *AtFixed<volatile u8>(kOverFlags + eax) = 0; // 0x4de6a8
                    }
                    ++eax;
                    if (S(eax) < S(listed)) { // 0x4de6b5
                        Branch(116);
                        continue;
                    }
                    Branch(117);
                    break;
                }
                break;
            }
            Branch(110);
            const u32 sides = Byte(kSides);         // 0x4de6b9
            const u8 marked = Byte(army + kByte67); // 0x4de6bf
            ++own;
            SetByte(kSides, sides + 1); // 0x4de6c8
            if (marked == 0) {              // 0x4de6ce
                Branch(118);
            }
            else {
                Branch(119);
                if (Byte(army + kStrength) == 0) { // 0x4de6d5
                    Branch(120);
                }
                else {
                    Branch(121);
                    const u32 more = Byte(kMarked); // 0x4de6d7
                    const u32 again = Byte(kMarkedAgain);
                    SetByte(kMarked, more + 1);
                    SetByte(kMarkedAgain, again + 1);
                }
            }
            const u32 figures = Byte(army + kStrength); // 0x4de6f1
            const u32 sum = Byte(kSideFigures) + figures;
            eax = WithAl(eax, sum);
            SetByte(kSideFigures, sum); // 0x4de6fb
        } while (false);
        army += kArmyTable.size; // 0x4de700
        if (S(army) < S(end)) {  // 0x4de70c
            Branch(122);
            continue;
        }
        Branch(123);
        break;
    }
    SetByte(kSidesAgain, own); // 0x4de714
    return eax;
}

// 0x4de71a .. 0x4de765: +0x32 of each listed event that is over.
u32 EndEvents(u32 eax, u32 listed)
{
    if (S(listed) <= 0) { // 0x4de71c
        Branch(124);
        return eax;
    }
    Branch(125);
    for (u32 k = 0;;) {
        do {
            const u8 over = *AtFixed<volatile u8>(kOverFlags + k); // 0x4de723
            eax = WithAl(eax, over);
            if (over == 0) { // 0x4de72b
                Branch(126);
                break;
            }
            Branch(127);
            eax = *AtFixed<volatile u32>(kOverEvents + k * 4); // 0x4de72d
            if (eax != kSpecialEvent) {                        // 0x4de734
                Branch(128);
                if (S(eax) < 0) { // 0x4de73f
                    Branch(130);
                    break;
                }
                Branch(131);
                if (S(eax) >= S(Dword(kEventCount))) { // 0x4de747
                    Branch(132);
                    break;
                }
                Branch(133);
                eax = eax * kEventSize + kEvents; // 0x4de750
            }
            else {
                Branch(129);
                eax = kSpecialRecord; // 0x4de736
            }
            Branch(139);                                     // 0x4de759
            *AtFixed<volatile u8>(eax + kEventActive) = 0; // 0x4de75b
        } while (false);
        ++k;
        if (S(k) < S(listed)) { // 0x4de765
            Branch(134);
            continue;
        }
        Branch(135);
        return eax;
    }
}

} // namespace

const core::site::Site kSoundStubSite{"sound_stub", 0x5a3d00, {0x33, 0xc0, 0xc3, 0x90, 0x90, 0x90, 0x90, 0x90}};

// 0x4de210. Marks, both sides of each jump in the order of the code: 0 0x4de220, 2 0x4de228, 4 0x4de248, 6 0x4de24c,
// 8 0x4de253, 10 0x4de27e; 12 .. 47 CountFigures; 48 .. 65, 94, 95 CountArmies; 66 .. 93 OneOwnArmy; 96 .. 107
// HousesGiveSoldiers; 108 .. 123 CountSides; 124 .. 135 EndEvents. One side only, the other is never taken: 136
// (0x4de2df: the kind is 0xb .. 0xd here, and 0xb and 0xc are gone), 137 (0x4de34e: 0x28 .. 0x2a, 0x28 and 0x29 gone),
// 138 (0x4de4d5: the same byte was above 0 at 0x4de4c0, with only +0x5a written since), 139 (0x4de759: the address is
// 0x91b7c4, or 0x9173f4 + 124 times a number of 0 .. 32767, never 0).
int __cdecl ArmiesRecount()
{
    bool allPlaces = false;          // [esp + 3]
    if (Dword(kKeepPlacesA) != 0) { // 0x4de220
        Branch(0);
    }
    else {
        Branch(1);
        if (Dword(kKeepPlacesB) != 0) { // 0x4de228
            Branch(2);
        }
        else {
            Branch(3);
            allPlaces = true;
        }
    }
    const u32 end = kArmyTable.End();
    const u32 lastFixed = ArmyAt(U(kLastFixedArmy));
    for (u32 army = ArmyAt(1);;) {
        if (Byte(army + kInUse) != 1) { // 0x4de248
            Branch(4);
        }
        else {
            Branch(5);
            bool clear = true;
            if (allPlaces) { // 0x4de24c
                Branch(6);
            }
            else {
                Branch(7);
                if (S(army) <= S(lastFixed)) { // 0x4de253
                    Branch(8);
                    clear = false;
                }
                else {
                    Branch(9);
                }
            }
            if (clear) {
                SetDword(army + kPlaces, 0); // 0x4de259
                SetDword(army + kPlaces + 4, 0);
                SetDword(army + kPlaces + 8, 0);
                SetDword(army + kPlaces + 12, 0);
            }
            SetByte(army + kStrength, 0); // 0x4de264
            SetByte(army + kByte03, 1);
            SetWord(army + kValueSum, 0);
            SetWord(army + kStatSum, 0);
        }
        army += kArmyTable.size; // 0x4de274
        if (S(army) < S(end)) {  // 0x4de27e
            Branch(10);
            continue;
        }
        Branch(11);
        break;
    }
    SetWord(kSoldiersA, 0); // 0x4de282
    SetDword(kKindD, 0);
    SetDword(kKindB, 0);
    SetDword(kKindC, 0);
    SetDword(kCalledUpD, 0);
    SetDword(kCalledUpB, 0);
    SetDword(kCalledUpC, 0);
    SetWord(kSoldiersB, 0);
    CountFigures(allPlaces);
    SetDword(kInvadingArmies, 0); // 0x4de400
    SetDword(kInvaders, 0);
    SetDword(kOwnArmies, 0);
    SetDword(kOwnFigures, 0);
    const u32 listed = CountArmies();
    u32 eax = HousesGiveSoldiers();
    eax = CountSides(eax, listed);
    return S(EndEvents(eax, listed));
}

// 0x4ddff0. Marks: 0, 1 army 0 (0x4ddffa); 2, 3 at least one figure left (0x4de04e); 4, 5 at most 8 (0x4de057). The
// callee gets the army's number, never 0 here, so what it leaves in eax is its own.
int __cdecl ArmyMoraleLossOnDeath(int army)
{
    if (army == 0) { // 0x4ddffa
        Branch(0);
        return S(EntryRegisters().eax);
    }
    Branch(1);
    const s32 losses[8] = {-30, -30, -30, -25, -18, -12, -8, -5}; // on the original's stack
    core::reimpl::Function<NoneFn>(kArmiesRecount)();              // 0x4de035
    s32 k = static_cast<s32>(Byte(ArmyAt(U(army)) + kStrength)) - 1; // 0x4de044
    if (k >= 0) {                                                  // 0x4de04e
        Branch(2);
        if (k < 8) { // 0x4de057
            Branch(4);
        }
        else {
            Branch(5);
            k = 7;
        }
    }
    else {
        Branch(3);
        k = 0;
    }
    return core::reimpl::Function<TwoFn>(kArmyMoraleAdd)(army, losses[k]); // 0x4de064
}

// 0x4de080. Marks: 0, 1 army 0 (0x4de086); 2, 3 its +0x94 not 0 (0x4de09b); 4, 5 at most 100 (0x4de0b4); 6, 7 not
// below 0 (0x4de0c7). The sum wraps in 16 bits before it is looked at.
int __cdecl ArmyMoraleAdd(int army, int amount)
{
    if (army == 0) { // 0x4de086
        Branch(0);
        return S(EntryRegisters().eax);
    }
    Branch(1);
    const u32 eax = U(army) * kArmyTable.size; // 0x4de088 .. 0x4de090
    const u32 a = kArmyTable + eax;
    if (Dword(a + kDword94) != 0) { // 0x4de09b
        Branch(2);
        return S(eax);
    }
    Branch(3);
    AddToWord(a + kMorale, U(amount));       // 0x4de0a2
    if (SignedWord(a + kMorale) <= 0x64) { // 0x4de0b4
        Branch(4);
    }
    else {
        Branch(5);
        SetWord(a + kMorale, 0x64); // 0x4de0b6
    }
    if (SignedWord(a + kMorale) >= 0) { // 0x4de0c7
        Branch(6);
    }
    else {
        Branch(7);
        SetWord(a + kMorale, 0); // 0x4de0c9
    }
    return S(eax);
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

// The records are the game's own address and count (core/reimpl maps them). An army that is cleared is written whole;
// that has every other field written in it, the morale of 0x4de080 and +0x6a (0x4e1b20) with them. 0x91ea0c is written
// by none of these: the two house functions declare it.
const Region kRecountWrites[] = {
    {kArmyTable.address, kArmyTable.size, kArmyTable.size, kArmyTable.count},
    {kFigureTable.address + kFigPlace, 1, kFigureTable.size, kFigureTable.count},
    {kBuildingTable.address + kBldSoldiers, 4, kBuildingTable.size, kBuildingTable.count},
    {kEvents + kEventActive, 1, kEventSize, 150},
    {kOverFlags, 99},
    {kOverEvents, 99 * 4},
    {kOwnFigures, 16},
    {kSoldiersA, 4},
    {kMarkedAgain, 1},
    {kSides, 3},
    {kSideFigures, 1},
    {kKindB, 12},
    {kCalledUpB, 12},
    {0x91ea0c, 4},
};
const Region kMoraleWrites[] = {{kArmyTable.address + kMorale, 2, kArmyTable.size, kArmyTable.count}};
const Callee kRecountCallees[] = {Ours(kTypeIs33),       Ours(kTypeIs33Or3b),   Twice(kFigureStatSite),
                                  Twice(kSoundStubSite), Ours(kHouseLevelGapB), Ours(kHouseLevelGapA)};
const Callee kLossCallees[] = {Ours(kArmiesRecount), Ours(kArmyMoraleAdd)};

} // namespace

const Replaced kArmiesRecount{"companies_count", 0x4de210, {0x83, 0xec, 0x08, 0xa1, 0x84, 0xb0, 0xfe, 0x00}, Cdecl(0),
                              Stateful(&ArmiesRecount, kRecountWrites), Calls(kRecountCallees), Branches(140)};
const Replaced kArmyMoraleLossOnDeath{"morale_loss", 0x4ddff0, {0x83, 0xec, 0x20, 0x56, 0x8b, 0x74, 0x24, 0x28},
                                      Cdecl(1), Stateful(&ArmyMoraleLossOnDeath, kRecountWrites), Calls(kLossCallees),
                                      Branches(6)};
const Replaced kArmyMoraleAdd{"morale_add", 0x4de080, {0x8b, 0x4c, 0x24, 0x04, 0x85, 0xc9, 0x74, 0x4a}, Cdecl(2),
                              Stateful(&ArmyMoraleAdd, kMoraleWrites), Branches(8)};

} // namespace zeus::reimpl
