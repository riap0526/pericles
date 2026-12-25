// The monsters' strength and what a fight with one lets go, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x532290, 0x4d4960).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. A figure's
// number read from a record is used as it is, counted from where the table is now; this and the row are addresses the
// game hands over (core/hook/site.h AtFixed). ecx and the flags are not reproduced, edx only for 0x532290.
#include "games/zeus/reimpl/figure/monster_fight.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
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
void SetByte(u32 address, u32 v)
{
    *At<volatile u8>(address) = static_cast<u8>(v);
}
void SetWord(u32 address, u32 v)
{
    *At<volatile u16>(address) = static_cast<u16>(v);
}
u32 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
void SetFixed(u32 address, u32 v)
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
constexpr u32 Extended(u32 v) // the low word, sign-extended
{
    return U(static_cast<s16>(static_cast<u16>(v)));
}
// The low byte or word of eax replaced, as the original leaves it. The value goes through a register the compiler
// knows nothing about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write
// of only the low part into a movzx that loses the rest).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
inline u32 WithAx(u32 eax, u32 ax)
{
    u32 low = ax & 0xffffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffff0000u) | low;
}

using TwoFn = int(__cdecl *)(int a, int b);

// The figure's fields.
constexpr u32 kKind = 0x0a;        // byte
constexpr u32 kEarlier = 0x10;     // byte: the action to go back to
constexpr u32 kAction = 0x38;      // byte
constexpr u32 kLevel = 0x7b;       // byte
constexpr u32 kTarget = 0x82;      // word, signed: a figure
constexpr u32 kFighterA = 0x8c;    // word, signed: a figure
constexpr u32 kFighterB = 0x8e;    // word, signed: a figure
constexpr u32 kOpponent = 0x90;    // word, signed: a figure
constexpr u32 kLevelBytes = 0x115; // three bytes

constexpr u32 kMonster = 0x44, kHero = 0x45, kFighting = 5;

u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}

} // namespace

// 0x532290. Marks: the level 0, 1 0 (0x5322b0); 2, 3 1 (0x5322b3); 4, 5 2 (0x5322b6); 6, 7 more of the three bytes
// (0x53232b; the loop is tested at its bottom with a fixed count of 3, nothing skips it).
std::uint64_t __thiscall MonsterStatsLoad(void *self, int figure, int row)
{
    const u32 object = static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
    const u32 from = U(row);
    const u32 eax = U(figure) * kFigureTable.size;
    const u32 f = kFigureTable + eax;
    const u32 level = Byte(f + kLevel); // 0x5322a7
    u32 edx = 0;
    if (level == 0) { // 0x5322b0
        Branch(0);
        edx = 0x2710;
        SetFixed(object + 8, edx); // 0x5322fd
    }
    else {
        Branch(1);
        u32 pair = 4;
        if (level == 1) { // 0x5322b3
            Branch(2);
            pair = 0;
        }
        else {
            Branch(3);
            if (level == 2) { // 0x5322b6
                Branch(4);
                pair = 2;
            }
            else {
                Branch(5);
            }
        }
        SetFixed(object + 8, FixedByte(from + pair)); // 0x5322ea, 0x5322d5, 0x5322bf
        const u32 low = FixedByte(from + pair);
        edx = FixedByte(from + pair + 1) - low;
    }
    SetFixed(object + 0x0c, edx);                 // 0x532300
    SetFixed(object + 0x04, FixedByte(from + 8)); // 0x532308
    SetFixed(object + 0x10, FixedByte(from + 6)); // 0x532313
    for (edx = 0;;) {
        const u32 v = Byte(f + edx + kLevelBytes); // 0x53231d
        ++edx;
        SetFixed(object + 0x10 + edx * 4, v); // 0x532325
        if (S(edx) < 3) {                     // 0x53232b
            Branch(6);
            continue;
        }
        Branch(7);
        return core::reimpl::EaxEdx(eax, edx);
    }
}

// 0x4d4960. The one with the second figure as the monster comes first, and only there an opponent of the kind 0x45 at
// +0x82 is enough. Marks: 0, 1 a is b (0x4d496d). b the monster: 2, 3 not one (0x4d4985); 4, 5 not fighting
// (0x4d4992); 6, 7 no +0x90 (0x4d49a2); 8, 9 which is not a hero (0x4d49bb); a's item 0: 10, 11 0 (0x4d49ce), 12, 13
// not 1 (0x4d49d3); +0x8c: 14, 15 0 (0x4d49e3), 16, 17 the same as +0x90 (0x4d49f1), its item 0: 18, 19 0 (0x4d4a00),
// 20, 21 not 1 (0x4d4a05); +0x8e the same way: 22, 23 (0x4d4a31), 24, 25 (0x4d4a43), 26, 27 (0x4d4a56), 28, 29
// (0x4d4a5f); 30, 31 +0x82 is not a hero (0x4d4a81). a the monster: 32, 33 (0x4d4a9c); 34, 35 (0x4d4aa9); 36, 37
// (0x4d4ab9); 38, 39 (0x4d4ad2); 40, 41 (0x4d4ae5); 42, 43 (0x4d4aea); 44, 45 (0x4d4afa); 46, 47 (0x4d4b08); 48, 49
// (0x4d4b17); 50, 51 (0x4d4b1c); 52, 53 (0x4d4b48); 54, 55 (0x4d4b56); 56, 57 (0x4d4b65); 58, 59 (0x4d4b6a).
int __cdecl MonsterReleaseFighters(int a, int b)
{
    const TwoFn stat = core::site::Function<TwoFn>(kFigureStatSite);
    u32 eax = EntryRegisters().eax;
    // An opponent let go: its earlier action back, and its place in the monster's record 0 (0x4d4a07, 0x4d4b1e,
    // 0x4d4b6c). The answer: eax.
    const auto letGo = [](u32 monster, u32 fighter, u32 place) {
        const u32 offset = fighter * kFigureTable.size;
        const u32 at = kFigureTable + offset;
        SetByte(at + kAction, Byte(at + kEarlier));
        SetWord(monster + place, 0);
        return offset;
    };
    if (a == b) { // 0x4d496d
        Branch(0);
        return S(WithAl(eax, 0));
    }
    Branch(1);
    u32 f = FigureAt(U(b));
    do {
        if (Byte(f + kKind) != kMonster) { // 0x4d4985
            Branch(2);
            break;
        }
        Branch(3);
        if (Byte(f + kAction) != kFighting) { // 0x4d4992
            Branch(4);
            eax = Extended(Word(f + kTarget));            // 0x4d4a6a
            if (Byte(FigureAt(eax) + kKind) != kHero) { // 0x4d4a81
                Branch(30);
                break;
            }
            Branch(31);
            return S(WithAl(eax, 1));
        }
        Branch(5);
        const u16 opponent = Word(f + kOpponent); // 0x4d4998
        eax = WithAx(eax, opponent);
        if (opponent == 0) { // 0x4d49a2
            Branch(6);
            break;
        }
        Branch(7);
        eax = Extended(opponent);                     // 0x4d49a8
        if (Byte(FigureAt(eax) + kKind) != kHero) { // 0x4d49bb
            Branch(8);
            break;
        }
        Branch(9);
        eax = U(stat(a, 0)); // 0x4d49c4
        if (eax == 0) {      // 0x4d49ce
            Branch(10);
        }
        else {
            Branch(11);
            if (eax != 1) { // 0x4d49d3
                Branch(12);
                break;
            }
            Branch(13);
        }
        const u16 first = Word(f + kFighterA); // 0x4d49d9
        eax = WithAx(eax, first);
        if (first == 0) { // 0x4d49e3
            Branch(14);
        }
        else {
            Branch(15);
            const u32 other = Extended(Word(f + kOpponent)); // 0x4d49e5
            const u32 fighter = Extended(first);
            if (fighter == other) { // 0x4d49f1
                Branch(16);
            }
            else {
                Branch(17);
                eax = U(stat(S(fighter), 0)); // 0x4d49f6
                bool go = true;
                if (eax == 0) { // 0x4d4a00
                    Branch(18);
                }
                else {
                    Branch(19);
                    if (eax != 1) { // 0x4d4a05
                        Branch(20);
                        go = false;
                    }
                    else {
                        Branch(21);
                    }
                }
                if (go) {
                    eax = letGo(f, fighter, kFighterA); // 0x4d4a07
                }
            }
        }
        const u16 second = Word(f + kFighterB); // 0x4d4a27
        eax = WithAx(eax, second);
        if (second == 0) { // 0x4d4a31
            Branch(22);
            return S(WithAl(eax, 1));
        }
        Branch(23);
        const u32 other = Extended(Word(f + kOpponent)); // 0x4d4a37
        const u32 fighter = Extended(second);
        if (fighter == other) { // 0x4d4a43
            Branch(24);
            return S(WithAl(eax, 1));
        }
        Branch(25);
        eax = U(stat(S(fighter), 0)); // 0x4d4a4c
        if (eax == 0) {               // 0x4d4a56
            Branch(26);
        }
        else {
            Branch(27);
            if (eax != 1) { // 0x4d4a5f
                Branch(28);
                return S(WithAl(eax, 1));
            }
            Branch(29);
        }
        eax = letGo(f, fighter, kFighterB); // 0x4d4b6c
        return S(WithAl(eax, 1));
    } while (false);

    f = FigureAt(U(a));                  // 0x4d4a89
    if (Byte(f + kKind) != kMonster) { // 0x4d4a9c
        Branch(32);
        return S(WithAl(eax, 0));
    }
    Branch(33);
    if (Byte(f + kAction) != kFighting) { // 0x4d4aa9
        Branch(34);
        return S(WithAl(eax, 0));
    }
    Branch(35);
    const u16 opponent = Word(f + kOpponent); // 0x4d4aaf
    eax = WithAx(eax, opponent);
    if (opponent == 0) { // 0x4d4ab9
        Branch(36);
        return S(WithAl(eax, 0));
    }
    Branch(37);
    eax = Extended(opponent);                     // 0x4d4abf
    if (Byte(FigureAt(eax) + kKind) != kHero) { // 0x4d4ad2
        Branch(38);
        return S(WithAl(eax, 0));
    }
    Branch(39);
    eax = U(stat(b, 0)); // 0x4d4adb
    if (eax == 0) {      // 0x4d4ae5
        Branch(40);
    }
    else {
        Branch(41);
        if (eax != 1) { // 0x4d4aea
            Branch(42);
            return S(WithAl(eax, 0));
        }
        Branch(43);
    }
    const u16 first = Word(f + kFighterA); // 0x4d4af0
    eax = WithAx(eax, first);
    if (first == 0) { // 0x4d4afa
        Branch(44);
    }
    else {
        Branch(45);
        const u32 other = Extended(Word(f + kOpponent)); // 0x4d4afc
        const u32 fighter = Extended(first);
        if (fighter == other) { // 0x4d4b08
            Branch(46);
        }
        else {
            Branch(47);
            eax = U(stat(S(fighter), 0)); // 0x4d4b0d
            bool go = true;
            if (eax == 0) { // 0x4d4b17
                Branch(48);
            }
            else {
                Branch(49);
                if (eax != 1) { // 0x4d4b1c
                    Branch(50);
                    go = false;
                }
                else {
                    Branch(51);
                }
            }
            if (go) {
                eax = letGo(f, fighter, kFighterA); // 0x4d4b1e
            }
        }
    }
    const u16 second = Word(f + kFighterB); // 0x4d4b3e
    eax = WithAx(eax, second);
    if (second == 0) { // 0x4d4b48
        Branch(52);
        return S(WithAl(eax, 1));
    }
    Branch(53);
    const u32 other = Extended(Word(f + kOpponent)); // 0x4d4b4a
    const u32 fighter = Extended(second);
    if (fighter == other) { // 0x4d4b56
        Branch(54);
        return S(WithAl(eax, 1));
    }
    Branch(55);
    eax = U(stat(S(fighter), 0)); // 0x4d4b5b
    if (eax == 0) {               // 0x4d4b65
        Branch(56);
    }
    else {
        Branch(57);
        if (eax != 1) { // 0x4d4b6a
            Branch(58);
            return S(WithAl(eax, 1));
        }
        Branch(59);
    }
    eax = letGo(f, fighter, kFighterB); // 0x4d4b6c
    return S(WithAl(eax, 1));
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::ReturnEdx;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// this of 0x532290 is the one object at 0xfe43b0 (its one call site, 0x4c88d4).
const Region kStatsWrites[] = {{0xfe43b4, 0x1c}};
// The records are the game's own address and count (core/reimpl maps them); the armies' +0x6a is written by 0x4e1b20.
const Region kFightWrites[] = {
    {kFigureTable.address + kAction, 1, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + kFighterA, 4, kFigureTable.size, kFigureTable.count},
    {kArmyTable.address + 0x6a, 1, kArmyTable.size, kArmyTable.count},
};
const Callee kFightCallees[] = {Twice(kFigureStatSite)};

} // namespace

const Replaced kMonsterStatsLoad{"monster_stats", 0x532290, {0x8b, 0x54, 0x24, 0x04, 0x53, 0x56, 0x8b, 0x74},
                                 Thiscall(2), Stateful(&MonsterStatsLoad, kStatsWrites), ReturnEdx(0xffffffff),
                                 Branches(8)};
const Replaced kMonsterReleaseFighters{"monster_release", 0x4d4960, {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0x8b},
                                       Cdecl(2), Stateful(&MonsterReleaseFighters, kFightWrites), Calls(kFightCallees),
                                       Branches(60)};

} // namespace zeus::reimpl
