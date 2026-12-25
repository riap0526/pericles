// The buildings soldiers and monsters go to, and the leader of a figure's chain, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4cdc50, 0x4c8eb0,
// 0x4c3660).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. A number
// read from a record is used as it is, counted from where the table is now; the callers' pointers are addresses the
// game hands over (core/hook/site.h AtFixed). ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/attack_target.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/figure_army_counts.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/figure_targets.h"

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
void Answer(int address, u32 v) // through a caller's pointer
{
    *AtFixed<volatile u32>(static_cast<u32>(address)) = v;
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

using TwoFn = int(__cdecl *)(int a, int b);
using SixFn = int(__cdecl *)(int a, int b, int c, int d, int e, int f);

// The figure's fields.
constexpr u32 kFigKind = 0x0a;    // byte
constexpr u32 kFigToX = 0x24;     // word
constexpr u32 kFigToY = 0x26;     // word
constexpr u32 kFigAction = 0x38;  // byte
constexpr u32 kFigWait = 0x44;    // word
constexpr u32 kFigCrossX = 0x4a;  // word, signed
constexpr u32 kFigCrossY = 0x4c;  // word, signed
constexpr u32 kFigFlags = 0x10c;  // dword

// The building's.
constexpr u32 kBldInUse = 0x00;   // byte: 1
constexpr u32 kBldByte05 = 0x05;  // byte
constexpr u32 kBldType = 0x10;    // word, signed
constexpr u32 kBldLevel = 0x12;   // word, signed
constexpr u32 kBldPeople = 0x1c;  // word, signed
constexpr u32 kBldWord20 = 0x20;  // word, signed
constexpr u32 kBldRoadX = 0x26;   // word, signed
constexpr u32 kBldRoadY = 0x28;   // word, signed
constexpr u32 kBldWeapons = 0x6a; // word, signed
constexpr u32 kBldSecond = 0x72;  // word, signed

constexpr u32 kLastHouse = 0xfeb0e8; // dword: the last building that was a candidate
constexpr u32 kCityBuilding = 0xfe91e8;

u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

} // namespace

// 0x4cdc50. Every building once (never the building 0 when 0xfeb0e8 is a building's number), from the one after
// 0xfeb0e8 on and back to 1 after the table's end; a candidate goes into 0xfeb0e8 before its own conditions are looked
// at. The figure's kind is read again for each (0x4cdd13). Marks: 0, 1 not past the table's end (0x4cdc89); 2, 3 not in
// use (0x4cdca2); 4, 5 +5 is 0 (0x4cdcb0); 6, 7 +0x20 not above 0 (0x4cdcbe); 8, 9 +0x1c not above 0 (0x4cdccc); 10, 11
// a figure of the kind 0xb (0x4cdce2); for the others 12, 13 a type below 9 (0x4cdce7) and 14, 15 up to 0xe (0x4cdcf0);
// for 0xb 16, 17 below 9 (0x4cdcfa) and 18, 19 up to 0xe (0x4cdcff); 20, 21 the kind 0xb again (0x4cdd11); 22, 23 not
// the kind 0xd (0x4cdd16). The kind 0xd: 24, 25 a type other than 0xe (0x4cdd1c); 26, 27 +0x72 below 1 (0x4cdd25); 28,
// 29 +0x6a 1 or more (0x4cdd2e). The others: 30, 31 a type below 0xc (0x4cdd3a); 32, 33 not 0xe (0x4cdd40); 34, 35
// +0x72 below 2 (0x4cdd4d); 36, 37 +0x6a 2 or more (0x4cdd57); 38, 39 +0x72 not 1 (0x4cdd5c); 40, 41 +0x6a 1
// (0x4cdd65); 42, 43 +0x72 below 2 (0x4cdd6b); 44, 45 +0x6a 1 or more (0x4cdd74); 46, 47 +0x6a 1 or more (0x4cdd7d).
// The kind 0xb: 48, 49 column 5 of the level table not 0 (0x4cdd95). 50, 51 more buildings (0x4cdd9e); 52, 53 no
// building 0xfe91e8 (0x4cddac).
int __cdecl SoldierNextHouse(int figure, int x, int y, int building)
{
    const TwoFn value = core::site::Function<TwoFn>(kHouseModelValueSite);
    const u32 f = kFigureTable + U(figure) * kFigureTable.size;
    const s32 count = S(kBuildingTable.Count());
    const u8 first = Byte(f + kFigKind); // 0x4cdc60
    u32 at = Dword(kLastHouse);          // 0x4cdc67
    const bool other = first != 0x0b;
    for (s32 step = 1;;) {
        do {
            ++at;
            if (S(at) < count) { // 0x4cdc89
                Branch(0);
            }
            else {
                Branch(1);
                at = 1;
            }
            const u32 b = BuildingAt(at);
            if (Byte(b + kBldInUse) != 1) { // 0x4cdca2
                Branch(2);
                break;
            }
            Branch(3);
            if (Byte(b + kBldByte05) == 0) { // 0x4cdcb0
                Branch(4);
                break;
            }
            Branch(5);
            if (SignedWord(b + kBldWord20) <= 0) { // 0x4cdcbe
                Branch(6);
                break;
            }
            Branch(7);
            if (SignedWord(b + kBldPeople) <= 0) { // 0x4cdccc
                Branch(8);
                break;
            }
            Branch(9);
            const s32 type = SignedWord(b + kBldType); // 0x4cdcd8
            if (!other) {                              // 0x4cdce2
                Branch(10);
                if (type < 9) { // 0x4cdcfa
                    Branch(16);
                }
                else {
                    Branch(17);
                    if (type <= 0x0e) { // 0x4cdcff
                        Branch(18);
                        break;
                    }
                    Branch(19);
                }
            }
            else {
                Branch(11);
                if (type < 9) { // 0x4cdce7
                    Branch(12);
                    break;
                }
                Branch(13);
                if (type > 0x0e) { // 0x4cdcf0
                    Branch(15);
                    break;
                }
                Branch(14);
            }
            SetDword(kLastHouse, at); // 0x4cdd09
            if (!other) {             // 0x4cdd11
                Branch(20);
                if (value(SignedWord(b + kBldLevel), 5) == 0) { // 0x4cdd8b, 0x4cdd95
                    Branch(49);
                    break;
                }
                Branch(48);
            }
            else {
                Branch(21);
                if (Byte(f + kFigKind) == 0x0d) { // 0x4cdd16
                    Branch(23);
                    if (type != 0x0e) { // 0x4cdd1c
                        Branch(24);
                        break;
                    }
                    Branch(25);
                    if (SignedWord(b + kBldSecond) < 1) { // 0x4cdd25
                        Branch(26);
                        break;
                    }
                    Branch(27);
                    if (SignedWord(b + kBldWeapons) < 1) { // 0x4cdd2e
                        Branch(29);
                        break;
                    }
                    Branch(28);
                }
                else {
                    Branch(22);
                    if (type < 0x0c) { // 0x4cdd3a
                        Branch(30);
                        break;
                    }
                    Branch(31);
                    if (type != 0x0e) { // 0x4cdd40
                        Branch(32);
                    }
                    else {
                        Branch(33);
                        const s32 second = SignedWord(b + kBldSecond); // 0x4cdd42
                        if (second < 2) {                              // 0x4cdd4d
                            Branch(34);
                        }
                        else {
                            Branch(35);
                            if (SignedWord(b + kBldWeapons) >= 2) { // 0x4cdd57
                                Branch(36);
                                break;
                            }
                            Branch(37);
                        }
                        if (second != 1) { // 0x4cdd5c
                            Branch(38);
                        }
                        else {
                            Branch(39);
                            if (Word(b + kBldWeapons) == 1) { // 0x4cdd65
                                Branch(40);
                                break;
                            }
                            Branch(41);
                        }
                        if (second < 2) { // 0x4cdd6b
                            Branch(42);
                        }
                        else {
                            Branch(43);
                            if (SignedWord(b + kBldWeapons) >= 1) { // 0x4cdd74
                                Branch(44);
                                break;
                            }
                            Branch(45);
                        }
                    }
                    if (SignedWord(b + kBldWeapons) < 1) { // 0x4cdd7d
                        Branch(47);
                        break;
                    }
                    Branch(46);
                }
            }
            Answer(x, U(SignedWord(b + kBldRoadX))); // 0x4cddfd
            const u32 eax = U(SignedWord(b + kBldRoadY));
            Answer(y, eax);         // 0x4cde0e
            Answer(building, at); // 0x4cde10
            return S(eax);
        } while (false);
        ++step;
        if (step < count) { // 0x4cdd9e
            Branch(50);
            continue;
        }
        Branch(51);
        break;
    }
    const u32 city = Dword(kCityBuilding); // 0x4cdda4
    if (city == 0) {                       // 0x4cddac
        Branch(52);
        Answer(x, 0xffffffffu); // 0x4cde23
        Answer(y, 0xffffffffu);
        Answer(building, 0xffffffffu);
        return building;
    }
    Branch(53);
    const u32 b = BuildingAt(city);
    Answer(x, U(SignedWord(b + kBldRoadX))); // 0x4cddc9
    Answer(y, U(SignedWord(b + kBldRoadY)));
    Answer(building, city);
    return building;
}

// 0x4c8eb0. No jump. Both coordinates are read from the building before either is written; the first of them and the
// figure's own position are read again for the call.
int __cdecl FigureStartAttackBuilding(int figure, int building)
{
    const u32 f = kFigureTable + U(figure) * kFigureTable.size;
    const u32 b = BuildingAt(U(building));
    SetDword(f + kFigFlags, Dword(f + kFigFlags) & 0xffffffefu); // 0x4c8ece
    SetByte(f + kFigAction, 7);                                  // 0x4c8edd
    const u16 toX = Word(b + kBldRoadX);                         // 0x4c8eea
    const u16 toY = Word(b + kBldRoadY);
    SetWord(f + kFigToX, toX); // 0x4c8ef8
    SetWord(f + kFigToY, toY);
    const s32 x2 = SignedWord(f + kFigToX) * 15; // 0x4c8f10
    const s32 y1 = SignedWord(f + kFigCrossY);   // 0x4c8f1d
    const s32 x1 = SignedWord(f + kFigCrossX);   // 0x4c8f26
    const int eax =
        core::site::Function<SixFn>(kCrossCountryInitSite)(figure, x1, y1, x2, Signed(toY) * 15, 0); // 0x4c8f2f
    SetWord(f + kFigWait, 0); // 0x4c8f37
    return eax;
}

// 0x4c3660. No jump. The count of steps goes into the original's own argument slot, which nothing reads afterwards.
int __cdecl FigureChainLeaderOf(int figure)
{
    volatile u32 slot = U(figure);
    const u32 address = static_cast<u32>(reinterpret_cast<std::uintptr_t>(&slot)) - core::site::g_imageShift;
    return core::reimpl::Function<TwoFn>(kFigureChainLeader)(figure, S(address)); // 0x4c366a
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

const Region kHouseWrites[] = {{kLastHouse, 4}};
// The records are the game's own address and count (core/reimpl maps them); +0x11 and +0x4e .. +0x58 are written by
// 0x4d9980.
const Region kAttackWrites[] = {
    {kFigureTable.address + 0x11, 1, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + kFigToX, 4, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + kFigAction, 1, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + kFigWait, 2, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + 0x4e, 11, kFigureTable.size, kFigureTable.count},
    {kFigureTable.address + kFigFlags, 4, kFigureTable.size, kFigureTable.count},
};
const Callee kHouseCallees[] = {Twice(kHouseModelValueSite)};
const Callee kAttackCallees[] = {Twice(kCrossCountryInitSite)};
const Callee kLeaderCallees[] = {Ours(kFigureChainLeader)};

} // namespace

const Replaced kSoldierNextHouse{"soldier_next_bld", 0x4cdc50, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
                                 Cdecl(4), Stateful(&SoldierNextHouse, kHouseWrites), Calls(kHouseCallees),
                                 Branches(54)};
const Replaced kFigureStartAttackBuilding{"attack_building", 0x4c8eb0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8b, 0x54, 0x24},
                                          Cdecl(2), Stateful(&FigureStartAttackBuilding, kAttackWrites),
                                          Calls(kAttackCallees), Branches(0)};
// Its only write is its own argument slot. Not pure: the callee writes through a pointer, and core/reimpl lets a pure
// function call only pure ones.
const Replaced kFigureChainLeaderOf{"chain_leader_of", 0x4c3660, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x44, 0x24, 0x04},
                                    Cdecl(1), StatefulBuffers(&FigureChainLeaderOf), Calls(kLeaderCallees),
                                    Branches(0)};

} // namespace zeus::reimpl
