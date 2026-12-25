// Small queries of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) about
// the gods, monsters and heroes of the adventure, the heroes' halls, orchards and a few other things, written from its
// disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here, and each distinct target of a jump table one mark; the comment at each mark gives the
// original's address. A loop whose count is fixed and whose test is at its bottom has no marks of its own for "not
// entered" and "entered": the original has no jump that skips it. A side the original's own code cannot reach has no
// mark; the comment there says why.
//
// self is the address the game gives in ecx, read as it is (AtFixed). The original's
// arithmetic on addresses and numbers is kept in 32 bits (a number outside an array reads what the original reads).
// eax is returned as the original leaves it, all 32 bits, but for the function registered with a mask: on two of its
// ways the original sets only al, and the rest of eax is what the caller had there. ecx, edx and the flags are not
// reproduced. The functions of the game that are still the original's, and those of ours, are called through their
// addresses.
#include "games/zeus/reimpl/adventure_queries.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/storage_goods.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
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
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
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
u32 Address(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the
// compiler knows nothing about, so that the result is one 32-bit "or": a write of only the low byte is what clang's
// x86 pass fixup-byte-word-insts may turn into a movzx that loses the high bytes (seen with clang 23.1.3 when the
// byte is read from an address made of the same register; a volatile read does not prevent it).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
constexpr bool Al(int eax)
{
    return (static_cast<u32>(eax) & 0xffu) != 0;
}
// The high half of a signed 32 x 32 multiplication.
s32 MulHigh(s32 a, s32 b)
{
    return static_cast<s32>(static_cast<u32>(static_cast<u64>(static_cast<s64>(a) * static_cast<s64>(b)) >> 32));
}
s32 Quotient(s32 dividend, s32 divisor)
{
    const volatile s32 d = divisor; // kept a run-time division, as the original's
    return dividend / d;
}

// A building's record: where the building table is now (it can move and grow), plus building * 0x118 in 32 bits
// as the original computes it. Taken where it is used, never at namespace scope.
u32 Rec(u32 building)
{
    return building * kBuildingTable.size + kBuildingTable;
}

// The buildings' fields (offsets in a building's record).
constexpr u32 kInUse = 0;      // byte
constexpr u32 kTile = 0x0c;    // dword
constexpr u32 kType = 0x10;    // word
constexpr u32 kField12 = 0x12; // word
constexpr u32 kField2a = 0x2a; // word
constexpr u32 kField40 = 0x40; // word
constexpr u32 kFieldAb = 0xab; // byte
constexpr u32 kGrowth = 0xb6;  // word
constexpr u32 kWaits = 0xda;   // byte
constexpr u32 kFigWorksAt = 0x5a; // word of a figure's record

constexpr DWORD kAdventure = 0xffa450;     // the adventure's settings
constexpr DWORD kHeroes = 0xf0e4cc;        // hero 1's record is 28 bytes on: heroes count from 1 in the menu
constexpr DWORD kFreeBuilding = 0x665df0;  // dword: 1 while every building may be built
constexpr DWORD kMenuRows = 0x5f27d8;      // 75 dwords a category, up to a 0
constexpr DWORD kSanctuaryFree = 0x665cc8; // byte by the number in the sanctuaries' category
constexpr DWORD kMenuCounts = 0x787178;    // dword by category and place
constexpr DWORD kEnemies = 0xfeb084;       // dwords: all, and two groups of them
constexpr DWORD kEnemiesB = 0xfeb3e8;
constexpr DWORD kEnemiesC = 0xfeb3ec;
constexpr DWORD kTrackTiles = 0x642388;    // eight dwords by a building's +0x12
constexpr DWORD kRuleD6 = 0xfe931e;        // words: the types this month's work leaves out
constexpr DWORD kRule23 = 0xfe9326;
constexpr DWORD kRule24 = 0xfe9328;
constexpr DWORD kTypeOff = 0xef60b0;       // byte by building type
constexpr DWORD kGods = 0xef5dd8;          // 52 bytes a god
constexpr DWORD kTotals = 0x91ea74;        // three dwords
constexpr DWORD kShares = 0x7829bc;        // six dwords of the settings

constexpr u32 God(u32 number)
{
    return kGods + number * 52u;
}
// Divided by 4 towards 0, as C divides.
s32 Quarter(u32 v)
{
    return S(v + (S(v) < 0 ? 3u : 0u)) >> 2;
}

using SelfFn = int(__thiscall *)(void *self);
using SelfOneFn = int(__thiscall *)(void *self, int a);
using SelfTwoFn = int(__thiscall *)(void *self, int a, int b);
using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);

} // namespace

// 0x586b30.
int __thiscall AdventureGodAt(void *self, int i)
{
    return S(FixedDword(Address(self) + U(i) * 4u));
}

// 0x586b40. Each of the nine targets of the table at 0x586c10 has a mark.
int __thiscall AdventureMonsterAt(void *self, int place)
{
    const auto hostile = [self](int i) {
        const int god = Function<SelfOneFn>(kAdventureGodAt)(self, i);
        return Function<SelfOneFn>(kGodHostileMonster)(self, god);
    };
    const auto friendly = [self](int i) {
        const int god = Function<SelfOneFn>(kAdventureGodAt)(self, i);
        return Function<SelfOneFn>(kGodFriendlyMonster)(self, god);
    };
    if (U(place) > 8u) { // 0x586b4a (unsigned)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (place) { // 0x586b50
    case 0: Branch(2); return hostile(0);     // 0x586b57
    case 1: Branch(3); return hostile(1);     // 0x586b6c
    case 2: Branch(4); return S(FixedDword(Address(self) + 0x60)); // 0x586b81
    case 3: Branch(5); return friendly(0xc);  // 0x586b88
    case 4: Branch(6); return friendly(0xd);  // 0x586b9d
    case 5: Branch(7); return friendly(0xe);  // 0x586bb2
    case 6: Branch(8); return friendly(0xf);  // 0x586bc7
    case 7: Branch(9); return friendly(0x10); // 0x586bdc
    default: Branch(10); return friendly(0x11); // 0x586bf1: 8
    }
}

// 0x586c40.
int __thiscall AdventureHeroAt(void *self, int place)
{
    int i = 0;
    if (place == 0) { // 0x586c4a
        Branch(0);
    }
    else {
        Branch(1);
        if (place == 1) { // 0x586c4d
            Branch(2);
            i = 1;
        }
        else {
            Branch(3);
            if (place != 2) { // 0x586c50
                Branch(4);
                return -1;
            }
            Branch(5);
            return Function<SelfOneFn>(kMonsterHero)(self, S(FixedDword(Address(self) + 0x60))); // 0x586c5f
        }
    }
    const int god = Function<SelfOneFn>(kAdventureGodAt)(self, i);              // 0x586c70
    const int monster = Function<SelfOneFn>(kGodHostileMonster)(self, god);     // 0x586c78
    return Function<SelfOneFn>(kMonsterHero)(self, monster);                    // 0x586c80
}

// 0x586c90. Each of the fourteen targets of the table at 0x586d14 has a mark.
int __thiscall GodHostileMonster(void *, int god)
{
    if (U(god) > 0xdu) { // 0x586c97 (unsigned)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (god) { // 0x586c99
    case 0: Branch(2); return 3;
    case 1: Branch(3); return 1;
    case 2: Branch(4); return 5;
    case 3: Branch(5); return 0xa;
    case 4: Branch(6); return 6;
    case 5: Branch(7); return 7;
    case 6: Branch(8); return 9;
    case 7: Branch(9); return 4;
    case 8: Branch(10); return 0;
    case 9: Branch(11); return 8;
    case 0xa: Branch(12); return 0xb;
    case 0xb: Branch(13); return 2;
    case 0xc: Branch(14); return 0xc;
    default: Branch(15); return 0xd;
    }
}

// 0x586d50. The five targets of the table at 0x586d90 (through the bytes at 0x586da4).
int __thiscall GodFriendlyMonster(void *, int god)
{
    const u32 index = U(god) - 1u;
    if (index > 0xau) { // 0x586d58 (unsigned)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (index) { // 0x586d62
    case 0: Branch(2); return 1;  // 0x586d69
    case 4: Branch(3); return 7;  // 0x586d71
    case 8: Branch(4); return 8;  // 0x586d79
    case 0xa: Branch(5); return 2; // 0x586d81
    default: Branch(6); return -1; // 0x586d89
    }
}

// 0x586db0. The eight targets of the table at 0x586e04.
int __thiscall MonsterHero(void *, int monster)
{
    if (U(monster) > 0xfu) { // 0x586db7 (unsigned)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (monster) { // 0x586db9
    case 0:
    case 2: Branch(2); return 1; // 0x586dc0
    case 1:
    case 5: Branch(3); return 4; // 0x586dc8
    case 3:
    case 0xa: Branch(4); return 3; // 0x586dd0
    case 4:
    case 6: Branch(5); return 5; // 0x586dd8
    case 7:
    case 8: Branch(6); return 2; // 0x586de0
    case 9:
    case 0xb: Branch(7); return 0; // 0x586de8
    case 0xc:
    case 0xe: Branch(8); return 6; // 0x586ded
    default: Branch(9); return 7; // 0x586df5: 0xd, 0xf
    }
}

// 0x586e50: 24 dwords, the test at the bottom (0x586e61).
int __thiscall AdventureGodSlot(void *self, int god)
{
    for (int i = 0;;) {
        if (S(FixedDword(Address(self) + U(i) * 4u)) == god) { // 0x586e58
            Branch(0);
            return i;
        }
        Branch(1);
        ++i;
        if (i < 0x18) {
            Branch(2);
            continue;
        }
        Branch(3);
        return -1;
    }
}

// 0x586e70: places 0 .. 8, the test at the bottom (0x586e8b).
int __thiscall AdventureMonsterSlot(void *self, int monster)
{
    for (int i = 0;;) {
        if (Function<SelfOneFn>(kAdventureMonsterAt)(self, i) == monster) { // 0x586e85
            Branch(0);
            return i;
        }
        Branch(1);
        ++i;
        if (i < 9) {
            Branch(2);
            continue;
        }
        Branch(3);
        return -1;
    }
}

// 0x586ea0: places 0 .. 2, the test at the bottom (0x586ebb).
int __thiscall AdventureHeroSlot(void *self, int hero)
{
    for (int i = 0;;) {
        if (Function<SelfOneFn>(kAdventureHeroAt)(self, i) == hero) { // 0x586eb5
            Branch(0);
            return i;
        }
        Branch(1);
        ++i;
        if (i < 3) {
            Branch(2);
            continue;
        }
        Branch(3);
        return -1;
    }
}

// 0x587020. 0x587032, a test of the place for more than 8, has no mark on its taken side: 0x586e70 answers -1 .. 8.
int __thiscall AdventureMonsterFriendly(void *self, int monster)
{
    const int place = Function<SelfOneFn>(kAdventureMonsterSlot)(self, monster); // 0x587025
    if (place < 3) { // 0x58702d
        Branch(0);
        return S(WithAl(U(place), 0));
    }
    Branch(1);
    if (place > 8) { // 0x587032
        return S(WithAl(U(place), 0));
    }
    Branch(2);
    return S(WithAl(U(place), 1));
}

// 0x587080. The two targets of the table at 0x5870a8.
int __thiscall AdventureSlotSide(void *, int place)
{
    if (U(place) > 0x17u) { // 0x587087 (unsigned)
        Branch(0);
        return 2;
    }
    Branch(1);
    if (place <= 3 || (place >= 0xc && place <= 0x11)) { // 0x587089
        Branch(2); // 0x587090
        return 1;
    }
    Branch(3); // 0x587098
    return 0;
}

// 0x4fa5d0.
int __thiscall HeroHall(void *self)
{
    const u32 hero = Address(self);
    const u32 building = FixedDword(hero + 4);
    if (building == 0) { // 0x4fa5d5
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 rec = Rec(building);
    if (Word(rec + kType) != 0x7d) { // 0x4fa5f1
        Branch(2);
        return 0;
    }
    Branch(3);
    if (SignedWord(rec + kField12) != S(FixedDword(hero + 8))) { // 0x4fa606
        Branch(4);
        return 0;
    }
    Branch(5);
    return Byte(rec + kInUse) != 0 ? S(building) : 0; // 0x4fa60b: no jump
}

// 0x4fa620.
int __thiscall HeroCanBuildHall(void *self)
{
    const u32 hero = Address(self);
    if (Dword(kFreeBuilding) == 1) { // 0x4fa630
        Branch(0);
        return 1;
    }
    Branch(1);
    const int place = Function<SelfOneFn>(kAdventureHeroSlot)(Object(kAdventure), S(FixedDword(hero + 8))); // 0x4fa63b
    if (place == -1) { // 0x4fa643
        Branch(2);
        return S(WithAl(U(place), 0));
    }
    Branch(3);
    if (FixedByte(hero + 0xc) == 0) { // 0x4fa64e
        Branch(4);
        return S(WithAl(U(place), 0));
    }
    Branch(5);
    const int hall = Function<SelfFn>(kHeroHall)(self); // 0x4fa656
    return S(WithAl(U(hall), hall == 0));
}

// 0x403d40. eax at the end is the last value the loop left there: the row's 0 when the row has one within its 75
// places, as every row of the exe has.
int __cdecl BuildMenuHasItem(int category)
{
    bool found = false;
    u32 eax = 0;
    u32 at = U(category) * 300u;
    for (int i = 0;;) { // the test at the bottom (0x403dd9)
        eax = FixedDword(at + kMenuRows);
        if (eax == 0) { // 0x403d60
            Branch(0);
            break;
        }
        Branch(1);
        bool now = false;
        if (category == 0x16) { // 0x403d65
            Branch(2);
            if (found) { // 0x403d69
                Branch(3);
                now = true;
            }
            else {
                Branch(4);
                now = FixedByte(eax + kSanctuaryFree) != 0; // 0x403d73
                if (now) {
                    Branch(5);
                }
                else {
                    Branch(6);
                }
            }
        }
        else {
            Branch(7);
            if (category == 0x17) { // 0x403d7a
                Branch(8);
                if (found) { // 0x403d7e
                    Branch(9);
                    now = true;
                }
                else {
                    Branch(10);
                    eax = U(Function<SelfFn>(kHeroCanBuildHall)(Object(eax * 28u + kHeroes))); // 0x403d90
                    now = Al(S(eax));                                                         // 0x403d97
                    if (now) {
                        Branch(11);
                    }
                    else {
                        Branch(12);
                    }
                }
            }
            else {
                Branch(13);
                if (category == 0xb) { // 0x403d9e
                    Branch(14);
                    if (found) { // 0x403da2
                        Branch(15);
                        now = true;
                    }
                    else {
                        Branch(16);
                        eax = U(Function<OneFn>(kForeignCityCheck)(S(eax - 1u))); // 0x403da6
                        now = Al(S(eax));                                         // 0x403db0
                        if (now) {
                            Branch(17);
                        }
                        else {
                            Branch(18);
                        }
                    }
                }
                else {
                    Branch(19);
                    eax = U(Function<OneFn>(kTypeCategory)(S(eax))); // 0x403db5
                    if (eax != 0xffffffffu) { // 0x403dc0
                        Branch(20);
                    }
                    else {
                        Branch(21);
                        if (found) { // 0x403dc4
                            Branch(22);
                            now = true;
                        }
                        else {
                            Branch(23);
                            eax = FixedDword(at + kMenuCounts);
                            now = eax != 0; // 0x403dce
                            if (now) {
                                Branch(24);
                            }
                            else {
                                Branch(25);
                            }
                        }
                    }
                }
            }
        }
        found = found || now;
        ++i;
        at += 4;
        if (i < 0x4b) {
            Branch(26);
            continue;
        }
        Branch(27);
        break;
    }
    return S(WithAl(eax, found));
}

// 0x4ac7c0.
int __thiscall EnemiesPresent(void *, int which)
{
    if (static_cast<u8>(which) != 0) { // 0x4ac7c6: the argument's low byte
        Branch(0);
        const u32 c = Dword(kEnemiesC);
        if (S(c) > 0) { // 0x4ac7cf
            Branch(1);
            return S(WithAl(c, 1));
        }
        Branch(2);
        const u32 b = Dword(kEnemiesB);
        return S(WithAl(b, S(b) > 0));
    }
    Branch(3);
    const u32 others = Dword(kEnemies) - Dword(kEnemiesB) - Dword(kEnemiesC);
    return S(WithAl(others, S(others) > 0)); // 0x4ac7fa .. 0x4ac7ff
}

// 0x56f3b0: eight offsets, the test at the bottom (0x56f3f3).
int __thiscall TrackTileListed(void *, int tile, int building)
{
    const u32 rec = Rec(U(building));
    const u32 list = (U(SignedWord(rec + kField12)) << 5) + kTrackTiles;
    const u32 offset = U(tile) - Dword(rec + kTile);
    for (int i = 0;;) {
        const u32 entry = Dword(list + U(i) * 4u);
        if (entry == 0) { // 0x56f3e6
            Branch(0);
        }
        else {
            Branch(1);
            if (entry == offset) { // 0x56f3ea
                Branch(2);
                return 1; // al of a count below 8
            }
            Branch(3);
        }
        ++i;
        if (i < 8) {
            Branch(4);
            continue;
        }
        Branch(5);
        return 0;
    }
}

// 0x546db0. Each of the fourteen targets of the table at 0x546e38 has a mark (0x55 and 0x62 share one).
int __thiscall BuildingTypeGod(void *, int type)
{
    const u32 index = U(type) - 0x54u;
    if (index > 0xeu) { // 0x546dba (unsigned)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (index) { // 0x546dbc
    case 0: Branch(2); return 0;
    case 2: Branch(3); return 2;
    case 3: Branch(4); return 3;
    case 4: Branch(5); return 4;
    case 5: Branch(6); return 5;
    case 6: Branch(7); return 6;
    case 7: Branch(8); return 7;
    case 8: Branch(9); return 8;
    case 9: Branch(10); return 9;
    case 0xa: Branch(11); return 0xa;
    case 0xb: Branch(12); return 0xb;
    case 0xc: Branch(13); return 0xc;
    case 0xd: Branch(14); return 0xd;
    default: Branch(15); return 1; // 0x546e28: 1, 0xe
    }
}

// 0x52f190. The two targets of the table at 0x52f1ac (through the bytes at 0x52f1b8).
int __thiscall MonsterWalksOnLand(void *self)
{
    const u32 kind = FixedDword(Address(self));
    if (kind > 0x11u) { // 0x52f195 (unsigned)
        Branch(0);
        return S(WithAl(kind, 1));
    }
    Branch(1);
    if (kind == 1 || kind == 0xa) { // 0x52f19f
        Branch(2); // 0x52f1a6
        return S(WithAl(kind, 0));
    }
    Branch(3); // 0x52f1a9
    return S(WithAl(kind, 1));
}

// 0x4a96e0.
int __thiscall BuildingIsOrchardTree(void *, int building)
{
    const s32 type = SignedWord(Rec(U(building)) + kType);
    if (type < 0x23) { // 0x4a96fb
        Branch(0);
        return S(WithAl(U(type), 0));
    }
    Branch(1);
    if (type <= 0x24) { // 0x4a9700
        Branch(2);
        return S(WithAl(U(type), 1));
    }
    Branch(3);
    if (type != 0xd9) { // 0x4a9707
        Branch(4);
        return S(WithAl(U(type), 0));
    }
    Branch(5);
    return S(WithAl(U(type), 1));
}

// 0x4a9720.
int __thiscall OrchardYieldPercent(void *self, int building, int whole)
{
    if (Al(Function<SelfOneFn>(kBuildingIsOrchardTree)(self, building))) { // 0x4a9730
        Branch(0);
        return Function<SelfTwoFn>(kOrchardTreeYield)(self, building, whole); // 0x4a973a
    }
    Branch(1);
    const u32 rec = Rec(U(building));
    s32 share;
    if (static_cast<u8>(whole) != 0) { // 0x4a974a: the argument's low byte
        Branch(2);
        share = 100;
    }
    else {
        Branch(3);
        const s32 full = Function<TwoFn>(kBuildingCostSite)(SignedWord(rec + kType), 5); // 0x4a976c
        if (full == 0) { // 0x4a9778
            Branch(4);
            share = 0;
        }
        else {
            Branch(5);
            share = Quotient(SignedWord(rec + kField40) * 100, full); // 0x4a978b
        }
    }
    const s32 high = MulHigh(0x51eb851f, S(U(share) * 10u)) >> 5; // 0x4a9791 .. 0x4a97ae: by 100
    const u32 tenth = U(high) + (U(high) >> 31);
    if (Byte(rec + kFieldAb) == 0) { // 0x4a97be
        Branch(6);
        return S(tenth);
    }
    Branch(7);
    return S(tenth << 1);
}

// 0x4aa780.
int __thiscall OrchardTreeYield(void *, int building, int whole)
{
    if (static_cast<u8>(whole) != 0) { // 0x4aa786: the argument's low byte
        Branch(0);
        return 0x13;
    }
    Branch(1);
    const u32 age = Word(Rec(U(building)) + kGrowth) & 0xffu;
    if (age > 0x50u) { // 0x4aa7b0 (unsigned)
        Branch(2);
        return 0x13;
    }
    Branch(3);
    return age != 0 ? 8 : 0; // 0x4aa7bd: no jump
}

// 0x4aa7d0. 0x4aa859, which asks for type 0x23 again, is reached only with type 0x24: no mark for its side not taken.
int __thiscall BuildingFindForFigure(void *, int figure, int first)
{
    const s32 worksAt = SignedWord(U(figure) * kFigureTable.size + kFigureTable + kFigWorksAt);
    const bool isD6 = Word(Rec(U(worksAt)) + kType) == 0xd6; // 0x4aa7fd
    if (isD6) { // 0x4aa802
        Branch(0);
        if (Word(kRuleD6) != 0) { // 0x4aa80c
            Branch(1);
            return 0;
        }
        Branch(2);
    }
    else {
        Branch(3);
    }
    const s32 last = S(Dword(kBuildingHighestIdInUse));
    if (first > last) { // 0x4aa81e
        Branch(4);
        return 0;
    }
    Branch(5);
    const auto match = [&](u32 rec) {
        if (Byte(rec + kInUse) != 1) { // 0x4aa837
            Branch(6);
            return false;
        }
        Branch(7);
        const u16 type = Word(rec + kType);
        if (isD6) { // 0x4aa83e
            Branch(8);
            if (type != 0xd9) { // 0x4aa845
                Branch(9);
                return false;
            }
            Branch(10);
        }
        else {
            Branch(11);
            if (type == 0x23) { // 0x4aa84d
                Branch(12);
            }
            else {
                Branch(13);
                if (type != 0x24) { // 0x4aa853
                    Branch(14);
                    return false;
                }
                Branch(15);
                Branch(16); // 0x4aa859, taken
            }
            if (type == 0x23) {
                if (Word(kRule23) != 0) { // 0x4aa863
                    Branch(17);
                    return false;
                }
                Branch(18);
            }
            if (type != 0x24) { // 0x4aa869
                Branch(19);
            }
            else {
                Branch(20);
                if (Word(kRule24) != 0) { // 0x4aa873
                    Branch(21);
                    return false;
                }
                Branch(22);
            }
        }
        if (FixedByte(U(static_cast<s16>(type)) + kTypeOff) != 0) { // 0x4aa87f (unsigned, above 0)
            Branch(23);
            return false;
        }
        Branch(24);
        if (SignedWord(rec + kField2a) == figure) { // 0x4aa887
            Branch(25);
            return true;
        }
        Branch(26);
        return false;
    };
    for (s32 i = first;;) { // the test at the bottom (0x4aa892)
        if (match(Rec(U(i)))) {
            return i;
        }
        i = S(U(i) + 1u);
        if (i <= last) {
            Branch(27);
            continue;
        }
        Branch(28);
        return 0;
    }
}

// 0x4ab100. The two targets of the table at 0x4ab13c (through the bytes at 0x4ab148).
int __thiscall BuildingIsField(void *, int building)
{
    const u32 index = U(SignedWord(Rec(U(building)) + kType)) - 0x1fu;
    if (index > 0xbau) { // 0x4ab120 (unsigned)
        Branch(0);
        return S(WithAl(index, 0));
    }
    Branch(1);
    if (index <= 2) { // 0x4ab12a
        Branch(2); // 0x4ab131
        return S(WithAl(index, 1));
    }
    Branch(3); // 0x4ab136
    return S(WithAl(index, 0));
}

// 0x4e6010.
int __thiscall GodCanBuildSanctuary(void *self)
{
    const u32 god = Address(self);
    if (FixedByte(god + 1) != 1) { // 0x4e6017
        Branch(0);
        return 0;
    }
    Branch(1);
    if (FixedByte(god) != 0) { // 0x4e6020
        Branch(2);
        return 0;
    }
    Branch(3);
    const int building = Function<SelfFn>(kGodSanctuaryGetSite)(self); // 0x4e6028
    if (building != 0) { // 0x4e602f
        Branch(4);
        return S(WithAl(U(building), 0));
    }
    Branch(5);
    return FixedByte(god + 0x21) != 0; // 0x4e603b
}

// 0x565d40. Each of the four targets of the table at 0x565e18 has a mark.
int __thiscall ClassCostEstimate(void *, int which)
{
    const u32 each = Dword(kShares + 12); // 0x7829c8
    const u32 a = U(Quarter(Dword(kTotals))) + Dword(kShares) + Dword(kShares + 16);
    const u32 b = U(Quarter(Dword(kTotals + 4))) + each + Dword(kShares + 8) + each * 4u;
    const u32 c = U(Quarter(Dword(kTotals + 8))) + Dword(kShares + 4) + Dword(kShares + 20);
    u32 extra = 0;
    if (Al(Function<SelfFn>(kGodSanctuaryActiveSite)(Object(God(3))))) { // 0x565db4
        Branch(0);
        extra = 0x14;
    }
    else {
        Branch(1);
    }
    if (U(which) > 3u) { // 0x565dc2 (unsigned)
        Branch(2);
        return 0;
    }
    Branch(3);
    switch (which) { // 0x565dc4
    case 1: Branch(4); return S(a + extra); // 0x565dcb
    case 2: Branch(5); return S(b + extra); // 0x565dd5
    case 3: Branch(6); return S(c + extra); // 0x565ddf
    default: {
        Branch(7); // 0x565de9
        const u32 third = U(MulHigh(0x55555556, S(a + b + c)));
        return S(third + (third >> 31) + extra + Dword(kShares + 12) * 4u); // 0x565df6 reads it again
    }
    }
}

// 0x5ba890. Each of the five targets of the table at 0x5ba958 (through the bytes at 0x5ba96c) has a mark.
int __cdecl GoodsGodWaiting(int good)
{
    const u32 index = U(good) - 8u;
    if (index > 0xdu) { // 0x5ba89a (unsigned)
        Branch(0);
        return S(WithAl(index, 0));
    }
    Branch(1);
    const auto sanctuary = [](u32 god) { return U(Function<SelfFn>(kGodSanctuaryGetSite)(Object(God(god)))); };
    const auto waits = [](u32 building) { return Byte(Rec(building) + kWaits) == 0; };
    switch (index) { // 0x5ba8a8
    case 2: { // 0x5ba8af
        Branch(2);
        const u32 building = sanctuary(9);
        if (building == 0) { // 0x5ba8bb
            Branch(7);
            return 0;
        }
        Branch(8);
        if (!waits(building)) { // 0x5ba8d6
            Branch(9);
            return S(WithAl(building, 0));
        }
        Branch(10);
        return S(WithAl(building, 1));
    }
    case 5:
    case 0xc: { // 0x5ba8db
        Branch(3);
        const u32 building = sanctuary(8);
        if (building == 0) { // 0x5ba8e7
            Branch(11);
            return 0;
        }
        Branch(12);
        if (!waits(building)) { // 0x5ba8fe: here eax is 35 times the number
            Branch(13);
            return S(WithAl(building * 35u, 0));
        }
        Branch(14);
        return S(WithAl(building * 35u, 1));
    }
    case 4:
    case 0xd: { // 0x5ba903
        Branch(4);
        const u32 building = sanctuary(10);
        if (building == 0) { // 0x5ba90f
            Branch(15);
            return 0;
        }
        Branch(16);
        if (!waits(building)) { // 0x5ba926
            Branch(17);
            return S(WithAl(building, 0));
        }
        Branch(18);
        return S(WithAl(building, 1));
    }
    case 0: { // 0x5ba92b
        Branch(5);
        const u32 building = sanctuary(12);
        if (building == 0) { // 0x5ba937
            Branch(19);
            return 0;
        }
        Branch(20);
        if (!waits(building)) { // 0x5ba94e
            Branch(21);
            return S(WithAl(building, 0));
        }
        Branch(22);
        return S(WithAl(building, 1));
    }
    default: // 0x5ba953
        Branch(6);
        return S(WithAl(index, 0));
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
using core::reimpl::ReturnMask;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// What foreign_city_chk (0x903128) and type_category declare; this function writes nothing itself.
const Region kMenuWrites[] = {{0x903128, 4}, {kStorageGoodToGet, 4}};
// Writes nothing, and calls originals that write nothing (0x433d50, 0x4e8bf0 and 0x4e9440 read only). Registered as
// stateful all the same, because core/reimpl lets a pure registration call only pure replaced functions, not an original run in both
// sides. A stateful registration needs a region: a dword outside the saved game that only 0x48a580 writes (neither
// this nor its callees reach it), so declaring it changes nothing in what the comparison sees.
const Region kQueryWrites[] = {{kStorageGoodToGet, 4}};

const Callee kMonsterAtCallees[] = {Ours(kAdventureGodAt), Ours(kGodHostileMonster), Ours(kGodFriendlyMonster)};
const Callee kHeroAtCallees[] = {Ours(kAdventureGodAt), Ours(kGodHostileMonster), Ours(kMonsterHero)};
const Callee kMonsterSlotCallees[] = {Ours(kAdventureMonsterAt)};
const Callee kHeroSlotCallees[] = {Ours(kAdventureHeroAt)};
const Callee kFriendlyCallees[] = {Ours(kAdventureMonsterSlot)};
const Callee kCanBuildCallees[] = {Ours(kAdventureHeroSlot), Ours(kHeroHall)};
const Callee kMenuCallees[] = {Ours(kHeroCanBuildHall), Ours(kForeignCityCheck), Ours(kTypeCategory)};
const Callee kYieldCallees[] = {Ours(kBuildingIsOrchardTree), Ours(kOrchardTreeYield), Twice(kBuildingCostSite)};
const Callee kSanctuaryCallees[] = {Twice(kGodSanctuaryGetSite)};
const Callee kEstimateCallees[] = {Twice(kGodSanctuaryActiveSite)};

} // namespace

const Replaced kAdventureGodAt{"adv_god_at", 0x586b30, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x04, 0x81, 0xc2}, Thiscall(1),
                               Pure(&AdventureGodAt), Branches(0)};
const Replaced kAdventureMonsterAt{"adv_monster_at", 0x586b40, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x83, 0xf8, 0x08},
                                   Thiscall(1), Pure(&AdventureMonsterAt), Calls(kMonsterAtCallees), Branches(11)};
const Replaced kAdventureHeroAt{"adv_hero_at", 0x586c40, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x83, 0xe8, 0x00},
                                Thiscall(1), Pure(&AdventureHeroAt), Calls(kHeroAtCallees), Branches(6)};
const Replaced kGodHostileMonster{"god_hostile_mon", 0x586c90, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x0d, 0x77},
                                  Thiscall(1), Pure(&GodHostileMonster), Branches(16)};
const Replaced kGodFriendlyMonster{"god_friendly_mon", 0x586d50, {0x8b, 0x44, 0x24, 0x04, 0x48, 0x83, 0xf8, 0x0a},
                                   Thiscall(1), Pure(&GodFriendlyMonster), Branches(7)};
const Replaced kMonsterHero{"monster_hero", 0x586db0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x0f, 0x77}, Thiscall(1),
                            Pure(&MonsterHero), Branches(10)};
const Replaced kAdventureGodSlot{"adv_god_slot", 0x586e50, {0x8b, 0x54, 0x24, 0x04, 0x33, 0xc0, 0x39, 0x11},
                                 Thiscall(1), Pure(&AdventureGodSlot), Branches(4)};
const Replaced kAdventureMonsterSlot{"adv_monster_slot", 0x586e70, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8b},
                                     Thiscall(1), Pure(&AdventureMonsterSlot), Calls(kMonsterSlotCallees),
                                     Branches(4)};
const Replaced kAdventureHeroSlot{"adv_hero_slot", 0x586ea0, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8b},
                                  Thiscall(1), Pure(&AdventureHeroSlot), Calls(kHeroSlotCallees), Branches(4)};
const Replaced kAdventureMonsterFriendly{"adv_mon_friendly", 0x587020, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x46, 0xfe},
                                         Thiscall(1), Pure(&AdventureMonsterFriendly), Calls(kFriendlyCallees),
                                         Branches(3)};
const Replaced kAdventureSlotSide{"adv_slot_side", 0x587080, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x17, 0x77},
                                  Thiscall(1), Pure(&AdventureSlotSide), Branches(4)};
const Replaced kHeroHall{"hero_hall", 0x4fa5d0, {0x8b, 0x51, 0x04, 0x85, 0xd2, 0x75, 0x03, 0x33}, Thiscall(0),
                         Pure(&HeroHall), Branches(6)};
const Replaced kHeroCanBuildHall{"hero_can_build", 0x4fa620, {0x56, 0x8b, 0xf1, 0x8b, 0x0d, 0xf0, 0x5d, 0x66},
                                 Thiscall(0), Pure(&HeroCanBuildHall), Calls(kCanBuildCallees), Branches(6)};
const Replaced kBuildMenuHasItem{"menu_has_item", 0x403d40, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x14}, Cdecl(1),
                                 Stateful(&BuildMenuHasItem, kMenuWrites), Calls(kMenuCallees), Branches(28)};
const Replaced kEnemiesPresent{"enemies_present", 0x4ac7c0, {0x8a, 0x44, 0x24, 0x04, 0x84, 0xc0, 0x74, 0x1b},
                               Thiscall(1), Pure(&EnemiesPresent), Branches(4)};
const Replaced kTrackTileListed{"track_tile", 0x56f3b0, {0x8b, 0x4c, 0x24, 0x08, 0x8b, 0x54, 0x24, 0x04}, Thiscall(2),
                                Pure(&TrackTileListed), Branches(6)};
const Replaced kBuildingTypeGod{"type_god", 0x546db0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xac, 0x83}, Thiscall(1),
                                Pure(&BuildingTypeGod), Branches(16)};
const Replaced kMonsterWalksOnLand{"monster_on_land", 0x52f190, {0x8b, 0x01, 0x83, 0xf8, 0x11, 0x77, 0x12, 0x33},
                                   Thiscall(0), Pure(&MonsterWalksOnLand), Branches(4)};
const Replaced kBuildingIsOrchardTree{"bld_is_orchard", 0x4a96e0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                      Thiscall(1), Pure(&BuildingIsOrchardTree), Branches(6)};
const Replaced kOrchardYieldPercent{"orchard_yield", 0x4a9720, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1},
                                    Thiscall(2), Stateful(&OrchardYieldPercent, kQueryWrites), Calls(kYieldCallees),
                                    Branches(8)};
const Replaced kOrchardTreeYield{"orchard_tree", 0x4aa780, {0x8a, 0x44, 0x24, 0x08, 0x84, 0xc0, 0x74, 0x08},
                                 Thiscall(2), Pure(&OrchardTreeYield), Branches(4)};
const Replaced kBuildingFindForFigure{"bld_for_figure", 0x4aa7d0, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x8d},
                                      Thiscall(2), Pure(&BuildingFindForFigure), Branches(29)};
const Replaced kBuildingIsField{"bld_is_field", 0x4ab100, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                Thiscall(1), Pure(&BuildingIsField), Branches(4)};
const Replaced kGodCanBuildSanctuary{"god_can_build", 0x4e6010, {0x56, 0x8b, 0xf1, 0x80, 0x7e, 0x01, 0x01, 0x74},
                                     Thiscall(0), Stateful(&GodCanBuildSanctuary, kQueryWrites), ReturnMask(0xff),
                                     Calls(kSanctuaryCallees), Branches(6)};
const Replaced kClassCostEstimate{"class_cost", 0x565d40, {0xa1, 0x74, 0xea, 0x91, 0x00, 0x8b, 0x0d, 0xbc}, Thiscall(1),
                                  Stateful(&ClassCostEstimate, kQueryWrites), Calls(kEstimateCallees), Branches(8)};
const Replaced kGoodsGodWaiting{"goods_god_wait", 0x5ba890, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xf8, 0x83}, Cdecl(1),
                                Stateful(&GoodsGodWaiting, kQueryWrites), Calls(kSanctuaryCallees), Branches(23)};

} // namespace zeus::reimpl
