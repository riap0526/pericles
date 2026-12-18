// Six jobs of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) over the
// companies and the figures, written from its disassembly.
//
// The companies and the figures are read and written where those tables are now (they may have moved), and the
// loops over them end where the original's do: the table's end (or a fixed number of companies). An address the
// original keeps in eax is that moved address. Writes are made in the order and with the width the original makes
// them; eax is returned whole, as the original leaves it; ecx, edx and the flags are not reproduced (no caller reads
// them).
#include "games/zeus/reimpl/legion_figure_jobs.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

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
void Increment(u32 address)
{
    SetDword(address, Dword(address) + 1);
}

// A company (0x9c bytes).
u32 ArmyAt(u32 n)
{
    return kArmyTable + n * kArmyTable.size;
}
constexpr u32 kArmyState = 0x00;   // byte: 1 in use
constexpr u32 kArmyType = 0x04;    // word
constexpr u32 kArmyMembers = 0x08; // 8 words: figure numbers
constexpr u32 kArmyLayout = 0x2a;  // word
constexpr u32 kArmyX = 0x2e, kArmyY = 0x30; // words
constexpr u32 kArmy5c = 0x5c, kArmy5e = 0x5e; // words
constexpr u32 kArmyFlag69 = 0x69;  // byte
constexpr u32 kArmyFacing = 0x6b;  // byte
constexpr u32 kArmyLastX = 0x6c, kArmyLastY = 0x6e; // words
constexpr u32 kArmyCountdown = 0x70; // byte
constexpr u32 kArmy82 = 0x82;      // word
constexpr u32 kArmyFlag90 = 0x90;  // byte

// A figure (0x184 bytes).
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}
constexpr u32 kFigureType = 0x0a;   // byte
constexpr u32 kFigureState = 0x0e;  // byte: 1 alive
constexpr u32 kFigureX = 0x14, kFigureY = 0x16; // words
constexpr u32 kFigureFacing = 0x11; // byte
constexpr u32 kFigureAction = 0x38; // byte
constexpr u32 kFigureDamage = 0x98; // dword
constexpr u32 kFigureTarget = 0x138; // dword

// The city's counts of the companies (block 4).
constexpr u32 kAllCompanies = 0xfeb43c, kBelowZero = 0xfeb4f4, kType13 = 0xfeb540, kType11 = 0xfeb538,
              kType12 = 0xfeb53c, kType13Flag = 0xfeb448, kType11Flag = 0xfeb440, kType12Flag = 0xfeb444;
constexpr u32 kOtherBelowZero = 0xfe6a74;

constexpr u32 kScratch = 0xef8220, kScratchRecord = 0x14, kScratchCount = 50;
constexpr u32 kScratch21c = 0xef821c, kScratch218 = 0xef8218;

} // namespace

// 0x4ddd70. The two loops run over a fixed number of companies, tested at their end (no marks for not entering
// them); so does the members' loop, which has 8 places. Marks: 0, 1 not in use (0x4dddb4); 2, 3 type 11 (0x4dddc7);
// 4, 5 type 12 (0x4dddca); 6, 7 not type 13 (0x4dddcd); 8, 9 type 13 without +0x90 (0x4dddd4); 10, 11 type 12
// without it (0x4dddea); 12, 13 type 11 without it (0x4dde05); 14, 15 +0x82 not below 0 (0x4dde1f); 16, 17 type 11
// (0x4dde25); 18, 19 +0x90 is 0 (0x4dde36); 20, 21 +0x5e above 0 (0x4dde3d); 22, 23 an empty place (0x4dde4c); 24,
// 25 a living member (0x4dde5e); 26, 27 more places (0x4dde67); 28, 29 more companies (0x4dde98); 30, 31 the second
// loop's company not in use (0x4ddebe); 32, 33 its +0x28 is 0 (0x4ddec3); 34, 35 its +0x82 not below 0 (0x4ddeca);
// 36, 37 more companies (0x4dded7). eax is the second loop's end.
int __cdecl FormationLegionTotals()
{
    u32 count13 = 0, flag13 = 0;
    SetDword(kAllCompanies, 0); // 0x4ddd7a
    SetDword(kBelowZero, 0);    // 0x4ddd7f
    SetDword(kType13, 0);       // 0x4ddd84
    SetDword(kType11, 0);       // 0x4ddd8a
    SetDword(kType12, 0);       // 0x4ddd90
    SetDword(kType13Flag, 0);   // 0x4ddd96
    SetDword(kType11Flag, 0);   // 0x4ddd9c
    SetDword(kType12Flag, 0);   // 0x4ddda2
    for (u32 n = 1;; ++n) {
        const u32 at = ArmyAt(n);
        if (Byte(at + kArmyState) != 1) { // 0x4dddad
            Branch(0);
        }
        else {
            Branch(1);
            const u16 type = Word(at + kArmyType); // 0x4dddba
            const s32 t = static_cast<s16>(type);
            if (t == 11) { // 0x4dddc4
                Branch(2);
                Increment(kType11);               // 0x4dddf4 .. 0x4dddff
                if (Byte(at + kArmyFlag90) == 0) { // 0x4dddfa
                    Branch(12);
                }
                else {
                    Branch(13);
                    Increment(kType11Flag); // 0x4dde07
                }
            }
            else {
                Branch(3);
                if (t == 12) { // 0x4dddc9
                    Branch(4);
                    Increment(kType12);               // 0x4dddd9 .. 0x4ddde4
                    if (Byte(at + kArmyFlag90) == 0) { // 0x4ddddf
                        Branch(10);
                    }
                    else {
                        Branch(11);
                        Increment(kType12Flag); // 0x4dddec
                    }
                }
                else {
                    Branch(5);
                    if (t != 13) { // 0x4dddcc
                        Branch(6);
                    }
                    else {
                        Branch(7);
                        ++count13;                        // 0x4dddd1
                        if (Byte(at + kArmyFlag90) == 0) { // 0x4dddcf
                            Branch(8);
                        }
                        else {
                            Branch(9);
                            ++flag13; // 0x4dddd6
                        }
                    }
                }
            }
            Increment(kAllCompanies);                    // 0x4dde0d .. 0x4dde19
            if (static_cast<s16>(Word(at + kArmy82)) >= 0) { // 0x4dde14
                Branch(14);
            }
            else {
                Branch(15);
                if (type == 11) { // 0x4dde21
                    Branch(16);
                }
                else {
                    Branch(17);
                    Increment(kOtherBelowZero); // 0x4dde27
                }
                Increment(kBelowZero); // 0x4dde2d
            }
            if (Byte(at + kArmyFlag90) == 0) { // 0x4dde33
                Branch(18);
            }
            else {
                Branch(19);
                if (static_cast<s16>(Word(at + kArmy5e)) > 0) { // 0x4dde38
                    Branch(20);
                }
                else {
                    Branch(21);
                    for (u32 place = 0;;) {
                        const s32 member = static_cast<s16>(Word(at + kArmyMembers + place * 2)); // 0x4dde47
                        if (member == 0) {                                                     // 0x4dde4a
                            Branch(22);
                            break;
                        }
                        Branch(23);
                        const u32 f = FigureAt(static_cast<u32>(member));
                        if (Byte(f + kFigureState) == 1) { // 0x4dde56
                            Branch(24);
                            const u16 x = Word(f + kFigureX); // 0x4dde76
                            const u16 y = Word(f + kFigureY); // 0x4dde7d
                            SetWord(at + kArmyX, x);          // 0x4dde84
                            SetWord(at + kArmyY, y);          // 0x4dde88
                            break;
                        }
                        Branch(25);
                        ++place; // 0x4dde60
                        if (S(place) < 8) { // 0x4dde64
                            Branch(26);
                            continue;
                        }
                        Branch(27);
                        break;
                    }
                }
            }
        }
        if (n < 20) { // 0x4dde92: up to company 20
            Branch(28);
            continue;
        }
        Branch(29);
        break;
    }
    u32 other = Dword(kOtherBelowZero); // 0x4dde9e
    SetDword(kType13, count13);         // 0x4ddea4
    SetDword(kType13Flag, flag13);      // 0x4ddeab
    u32 at = ArmyAt(31);
    for (u32 n = 31;; ++n) {
        if (Byte(at + kArmyState) == 0) { // 0x4ddeb9
            Branch(30);
        }
        else {
            Branch(31);
            if (Byte(at + 0x28) == 0) { // 0x4ddec0
                Branch(32);
            }
            else {
                Branch(33);
                if (static_cast<s16>(Word(at + kArmy82)) >= 0) { // 0x4ddec5
                    Branch(34);
                }
                else {
                    Branch(35);
                    ++other; // 0x4ddecc
                }
            }
        }
        at += kArmyTable.size; // 0x4ddecd
        if (n < 34) {          // 0x4dded2: up to company 34
            Branch(36);
            continue;
        }
        Branch(37);
        break;
    }
    SetDword(kOtherBelowZero, other); // 0x4dded9
    return S(at + 0x28);
}

// 0x4ddee0. The figures 1 .. the table's last are looked at, tested at the loop's end (no marks for not entering it).
// Marks: 0, 1 not alive (0x4ddeeb); 2, 3 a type below 11 (0x4ddef2); 4, 5 above 13 (0x4ddef7); 6, 7 not at rest
// (0x4ddefc); 8, 9 +0x98 is 0 (0x4ddf06); 10, 11 more figures (0x4ddf19). eax is the loop's end (the table's end plus
// 0xa).
int __cdecl LegionDamageDecrease()
{
    const u32 end = FigureAt(kFigureTable.Count()) + kFigureType;
    u32 at = FigureAt(1) + kFigureType;
    for (;;) {
        const u32 f = at - kFigureType;
        if (Byte(f + kFigureState) != 1) { // 0x4ddee7
            Branch(0);
        }
        else {
            Branch(1);
            const u8 type = Byte(f + kFigureType); // 0x4ddeed
            if (type < 11) {                       // 0x4ddeef
                Branch(2);
            }
            else if (Branch(3), type > 13) { // 0x4ddef4
                Branch(4);
            }
            else if (Branch(5), Byte(f + kFigureAction) != 6) { // 0x4ddef9
                Branch(6);
            }
            else {
                Branch(7);
                const u32 v = Dword(f + kFigureDamage); // 0x4ddefe
                if (v == 0) {                            // 0x4ddf04
                    Branch(8);
                }
                else {
                    Branch(9);
                    SetDword(f + kFigureDamage, v - 1); // 0x4ddf09
                }
            }
        }
        at += kFigureTable.size; // 0x4ddf0f
        if (S(at) < S(end)) {    // 0x4ddf14
            Branch(10);
            continue;
        }
        Branch(11);
        return S(at);
    }
}

// 0x4de770. The companies 1 .. 99, tested at the loop's end (no marks for not entering it). Marks: 0, 1 not in use
// (0x4de77c); 2, 3 +0x42 is 0 (0x4de781); 4, 5 more companies (0x4de790). eax is the loop's end (the table's end plus
// 0x42).
int __cdecl LegionMaxFiguresSet()
{
    const u32 end = ArmyAt(kArmyTable.Count()) + 0x42;
    u32 at = ArmyAt(1) + 0x42;
    for (;;) {
        if (Byte(at - 0x42 + kArmyState) != 1) { // 0x4de779
            Branch(0);
        }
        else {
            Branch(1);
            if (Byte(at) == 0) { // 0x4de77e
                Branch(2);
            }
            else {
                Branch(3);
                SetByte(at - 0x42 + 0x29, 8); // 0x4de783
            }
        }
        at += kArmyTable.size; // 0x4de786
        if (S(at) < S(end)) {  // 0x4de78b
            Branch(4);
            continue;
        }
        Branch(5);
        return S(at);
    }
}

// 0x4de830. The layout's jump table (0x4de928, by the bytes at 0x4de940) has six destinations, one mark each. At
// 0x4de8ea (x compared again after |dx| > |dy| >= 0 and x not below the last x) the jump is never taken: x differs from
// the last x there (no marks). Marks: 0, 1 not in use (0x4de83d); 2, 3 +0x69 not 0 (0x4de848); 4, 5 x not below the
// last (0x4de859); 6, 7 y not below the last (0x4de878); 8, 9 the countdown 0 (0x4de893); 10, 11 +0x5c is 0
// (0x4de8a1); 12, 13 the layout out of the table (0x4de8be); 14 .. 19 the table's destinations 0x4de8cf, 0x4de8ec,
// 0x4de8d4, 0x4de8e5, 0x4de8fd, 0x4de900; 20, 21 |dx| not above |dy| (0x4de8d6); 22, 23 x not below the last
// (0x4de8e3); 24, 25 y not below the last (0x4de8f4); 26, 27 y not above it (0x4de8fb); 28, 29 more companies
// (0x4de91a). eax is the loop's end (the table's end plus 0x6b).
int __cdecl FormationUpdateDirections()
{
    const u32 end = ArmyAt(kArmyTable.Count()) + kArmyFacing;
    u32 at = ArmyAt(1);
    for (;;) {
        if (Byte(at + kArmyState) != 1) { // 0x4de839
            Branch(0);
        }
        else if (Branch(1), Byte(at + kArmyFlag69) != 0) { // 0x4de843
            Branch(2);
        }
        else {
            Branch(3);
            const s32 x = static_cast<s16>(Word(at + kArmyX));     // 0x4de84e
            const s32 lastX = static_cast<s16>(Word(at + kArmyLastX)); // 0x4de852
            s32 dx;
            if (x >= lastX) { // 0x4de856
                Branch(4);
                dx = x - lastX;
            }
            else {
                Branch(5);
                dx = lastX - x;
            }
            const s32 y = static_cast<s16>(Word(at + kArmyY));     // 0x4de86d
            const s32 lastY = static_cast<s16>(Word(at + kArmyLastY)); // 0x4de871
            s32 dy;
            if (y >= lastY) { // 0x4de875
                Branch(6);
                dy = y - lastY;
            }
            else {
                Branch(7);
                dy = lastY - y;
            }
            const s32 member = static_cast<s16>(Word(at + kArmyMembers)); // 0x4de888
            const u8 countdown = Byte(at + kArmyCountdown);               // 0x4de88e
            if (countdown != 0) {                                         // 0x4de891
                Branch(9);
                SetByte(at + kArmyCountdown, static_cast<u8>(countdown - 1)); // 0x4de897
            }
            else {
                Branch(8);
                if (Word(at + kArmy5c) != 0) { // 0x4de89c
                    Branch(11);
                    SetByte(at + kArmyFacing, Byte(FigureAt(static_cast<u32>(member)) + kFigureFacing)); // 0x4de8ab
                }
                else {
                    Branch(10);
                    const u32 layout = static_cast<u32>(static_cast<s16>(Word(at + kArmyLayout))) - 1; // 0x4de8b6
                    if (layout > 0x10) {                                                            // 0x4de8bb
                        Branch(12);
                    }
                    else {
                        Branch(13);
                        static constexpr u8 kCase[17] = {0, 1, 2, 5, 5, 5, 5, 5, 5, 5, 5, 1, 0, 3, 4, 3, 4};
                        switch (kCase[layout]) { // 0x4de8c2: the bytes at 0x4de940
                        case 0:
                            Branch(14);
                            SetByte(at + kArmyFacing, 0); // 0x4de8cf
                            break;
                        case 1:
                            Branch(15);
                            SetByte(at + kArmyFacing, 2); // 0x4de8ec
                            break;
                        case 2:
                            Branch(16);
                            if (dx > dy) { // 0x4de8d4
                                Branch(21);
                                const s16 x2 = static_cast<s16>(Word(at + kArmyX));     // 0x4de8d8
                                const s16 last2 = static_cast<s16>(Word(at + kArmyLastX)); // 0x4de8dc
                                if (x2 < last2) {                                       // 0x4de8e0
                                    Branch(23);
                                    SetByte(at + kArmyFacing, 6); // 0x4de8e5
                                }
                                else {
                                    Branch(22);
                                    if (x2 > last2) { // 0x4de8ea: never equal here
                                        SetByte(at + kArmyFacing, 2); // 0x4de8ec
                                    }
                                }
                            }
                            else {
                                Branch(20);
                                if (y < lastY) { // 0x4de8f1: the y and the last y read at 0x4de86d
                                    Branch(25);
                                    SetByte(at + kArmyFacing, 0); // 0x4de8f6
                                }
                                else {
                                    Branch(24);
                                    if (y <= lastY) { // 0x4de8fb
                                        Branch(26);
                                    }
                                    else {
                                        Branch(27);
                                        SetByte(at + kArmyFacing, 4); // 0x4de8fd
                                    }
                                }
                            }
                            break;
                        case 3:
                            Branch(17);
                            SetByte(at + kArmyFacing, 6); // 0x4de8e5
                            break;
                        case 4:
                            Branch(18);
                            SetByte(at + kArmyFacing, 4); // 0x4de8fd
                            break;
                        default:
                            Branch(19); // 0x4de900
                            break;
                        }
                    }
                }
            }
            SetWord(at + kArmyLastX, Word(at + kArmyX)); // 0x4de900
            SetWord(at + kArmyLastY, Word(at + kArmyY)); // 0x4de908
        }
        at += kArmyTable.size; // 0x4de910
        if (S(at + kArmyFacing) < S(end)) { // 0x4de915
            Branch(28);
            continue;
        }
        Branch(29);
        return S(at + kArmyFacing);
    }
}

// 0x4f8300. The kind looked for: 0x31 for a figure of type 0x1e, 0x4c for one of type 0x4c, else 0x32 (0x4f8320 ..
// 0x4f8328, without a jump). The figures 1 .. the table's last are looked at, tested at the loop's end (no marks for
// not entering it). Marks: 0, 1 not type 0x1e (0x4f8317); 2, 3 not alive (0x4f8338); 4, 5 not of the kind (0x4f8344);
// 6, 7 +0x138 not the figure (0x4f8348); 8, 9 more figures (0x4f835c). eax is the kind.
int __thiscall FigureUnlinkTarget(void *, int figure)
{
    const u8 type = Byte(FigureAt(static_cast<u32>(figure)) + kFigureType); // 0x4f830e
    u32 kind;
    if (type == 0x1e) { // 0x4f8315
        Branch(1);
        kind = 0x31;
    }
    else {
        Branch(0);
        kind = type == 0x4c ? 0x4cu : 0x32u; // 0x4f8320 .. 0x4f8328
    }
    const u32 end = FigureAt(kFigureTable.Count()) + kFigureTarget;
    u32 at = FigureAt(1) + kFigureTarget;
    for (;;) {
        const u32 f = at - kFigureTarget;
        if (Byte(f + kFigureState) != 1) { // 0x4f8332
            Branch(2);
        }
        else if (Branch(3), Byte(f + kFigureType) != kind) { // 0x4f833c
            Branch(4);
        }
        else if (Branch(5), Dword(at) != static_cast<u32>(figure)) { // 0x4f8346
            Branch(6);
        }
        else {
            Branch(7);
            SetDword(at, 0); // 0x4f834a
        }
        at += kFigureTable.size; // 0x4f8350
        if (S(at) < S(end)) {    // 0x4f8356
            Branch(8);
            continue;
        }
        Branch(9);
        return S(kind);
    }
}

// 0x4f52d0. The 50 records, tested at the loop's end (no marks for not entering it). Marks: 0, 1 more records
// (0x4f52ed). eax is the loop's end, 0xef860c.
int __cdecl FigureScratchClear()
{
    u32 at = kScratch + 4;
    for (;;) {
        SetDword(at - 4, 0);   // 0x4f52d7
        SetDword(at, 0);       // 0x4f52da
        SetDword(at + 4, 0);   // 0x4f52dc
        SetDword(at + 8, 0);   // 0x4f52df
        SetDword(at + 0xc, 0); // 0x4f52e2
        at += kScratchRecord;  // 0x4f52e5
        if (S(at) < S(kScratch + 4 + kScratchCount * kScratchRecord)) { // 0x4f52e8
            Branch(0);
            continue;
        }
        Branch(1);
        break;
    }
    SetDword(kScratch21c, 0); // 0x4f52ef
    SetDword(kScratch218, 0); // 0x4f52f5
    return S(at);
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

// Fields of every company and every figure (the game's own table address and count: core/reimpl maps them).
#define ARMY_FIELD(offset, bytes) {kArmyTable.address + (offset), (bytes), kArmyTable.size, kArmyTable.count}
#define FIGURE_FIELD(offset, bytes) {kFigureTable.address + (offset), (bytes), kFigureTable.size, kFigureTable.count}
// The city's counts (0xfeb43c .. 0xfeb448, 0xfeb4f4, 0xfeb538 .. 0xfeb540, 0xfe6a74) and the companies' position.
const Region kTotalsWrites[] = {{kAllCompanies, 16}, {kBelowZero, 4}, {kType11, 12}, {kOtherBelowZero, 4},
                                ARMY_FIELD(kArmyX, 4)};
const Region kDamageWrites[] = {FIGURE_FIELD(kFigureDamage, 4)};
const Region kMaxFiguresWrites[] = {ARMY_FIELD(0x29, 1)};
const Region kDirectionsWrites[] = {ARMY_FIELD(kArmyFacing, 6)};
const Region kUnlinkTargetWrites[] = {FIGURE_FIELD(kFigureTarget, 4)};
#undef ARMY_FIELD
#undef FIGURE_FIELD
const Region kScratchWrites[] = {{kScratch218, 8 + kScratchCount * kScratchRecord}};

} // namespace

const Replaced kFormationLegionTotals{"legion_totals", 0x4ddd70, {0x53, 0x55, 0x56, 0x57, 0x33, 0xc0, 0x33, 0xff},
                                      Cdecl(0), Stateful(&FormationLegionTotals, kTotalsWrites), Branches(38)};
const Replaced kLegionDamageDecrease{"legion_damage_dec", 0x4ddee0, {0xb8, 0x16, 0xd9, 0xdb, 0x00, 0xb2, 0x06, 0x80},
                                     Cdecl(0), Stateful(&LegionDamageDecrease, kDamageWrites), Branches(12)};
const Replaced kLegionMaxFiguresSet{"legion_max_figs", 0x4de770, {0xb8, 0x1e, 0x7c, 0xdb, 0x00, 0xb2, 0x01, 0xb1},
                                    Cdecl(0), Stateful(&LegionMaxFiguresSet, kMaxFiguresWrites), Branches(6)};
const Replaced kFormationUpdateDirections{"formation_dirs", 0x4de830, {0x53, 0x55, 0x56, 0x57, 0xb8, 0x47, 0x7c, 0xdb},
                                          Cdecl(0), Stateful(&FormationUpdateDirections, kDirectionsWrites),
                                          Branches(30)};
const Replaced kFigureUnlinkTarget{"fig_unlink_target", 0x4f8300, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x8d, 0x04},
                                   Thiscall(1), Stateful(&FigureUnlinkTarget, kUnlinkTargetWrites), Branches(10)};
const Replaced kFigureScratchClear{"fig_scratch_clear", 0x4f52d0, {0xb8, 0x24, 0x82, 0xef, 0x00, 0x33, 0xc9, 0x89},
                                   Cdecl(0), Stateful(&FigureScratchClear, kScratchWrites), Branches(2)};

} // namespace zeus::reimpl
