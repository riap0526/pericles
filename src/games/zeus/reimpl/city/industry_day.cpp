// The day's count of the workplaces and the farms on fertile ground, and the month's count of the goods on their way to
// each building, of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written
// from its disassembly (0x491820, 0x4a96b0, 0x4aa4f0, 0x4aa5a0, 0x4aa5d0, 0x4e1250).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. A number read from a record is used as it is, counted from where the
// table is now. ecx, edx and the flags are not reproduced.
//
// The counts by building type and by kind, the list of ten and the map's grids do not move, and some are indexed by
// numbers nobody checks, so they are read and written at the address itself (AtFixed), as are the small objects on the
// map's tiles.
#include "games/zeus/reimpl/city/industry_day.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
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
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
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
s16 SignedWord(u32 address)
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
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}
u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}
// Where a game variable is, as a number: what the original leaves in eax when it has computed that address.
u32 AddressOf(u32 address)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(At<volatile u8>(address)));
}
void *Object(u32 address) // an object of the game as a method's this
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

using SelfOneFn = int(__thiscall *)(void *self, int a);
using SelfFourFn = int(__thiscall *)(void *self, int a, int b, int c, int d);
using FiveFn = int(__cdecl *)(int a, int b, int c, int d, int e);

// The figure's fields.
constexpr u32 kFigSubKind = 0x0b; // byte
constexpr u32 kFigState = 0x0e;   // byte: 0 none, 1 alive
constexpr u32 kFigTo = 0x5e;      // word, signed: the building it goes to
constexpr u32 kFigAmount = 0x74;  // word: what it carries

// The building's.
constexpr u32 kBldState = 0x00;     // byte: 1 in use
constexpr u32 kBldHouse = 0x05;     // byte: not 0 for a house
constexpr u32 kBldX = 0x06;         // word, signed
constexpr u32 kBldY = 0x08;         // word, signed
constexpr u32 kBldType = 0x10;      // word, signed
constexpr u32 kBldPeople = 0x1c;    // word
constexpr u32 kBldFigure = 0x2e;    // word, signed: a figure
constexpr u32 kBldLinked = 0x38;    // word: a building
constexpr u32 kBldWorkers = 0x40;   // word, signed
constexpr u32 kBldServed = 0xa8;    // byte: how many of the three days below still ran
constexpr u32 kBldDaysA = 0xa9;     // byte, and the two after it: days left, one less a day
constexpr u32 kBldDaysB = 0xaa;     // byte
constexpr u32 kBldDaysC = 0xab;     // byte
constexpr u32 kBldGateCount = 0xf0; // word: the figures of the sub-kind 0x12 on their way to a type 0x88
constexpr u32 kBldGateSum = 0xf2;   // word: what they carry
constexpr u32 kBldCount = 0x114;    // word: the figures on their way to it
constexpr u32 kBldSum = 0x116;      // word: what they carry

constexpr u32 kHighest = 0x91ebf8;        // dword: the highest building number in use
constexpr u32 kIndustryActive = 0x91eac8; // 25 dwords, one a kind of workplace: the ones with workers
constexpr u32 kIndustryTotal = 0x91eb58;  // 25 dwords: all of them
constexpr int kIndustryKinds = 25;
constexpr u32 kTypeActive = 0x782888; // 221 dwords, one a building type: the ones with people or workers
constexpr u32 kTypeTotal = 0x782bfc;  // 221 dwords: all of them
constexpr int kTypes = 0xdd;
constexpr u32 kListed = 0xfeaeb8;      // ten words: the first ten buildings of the type 0x3c
constexpr u32 kPairActive = 0xfeaee0;  // word: the kinds 1 and 2 with workers together
constexpr u32 kFlockDays = 0xfeaed2;   // word: the days left (+0xa9) of the last building of the type 0xcf, or 0x50 with +0x38 0
constexpr u32 kFields = 0xdb68aa;      // the object of 0x4a96b0, which does not read it

constexpr u32 kMapFirst = 0xda2f80;    // dword: the grid's number of the map's first tile
constexpr u32 kTile = 0xda2418;        // dword: the grid's number of the tile looked at
constexpr u32 kRowOffsets = 0x5f1560;  // a square's tiles from its first one: rows of 6 entries of two dwords
constexpr u32 kTileObjects = 0x666930; // dword a tile: a small object on it (on the heap), or 0
constexpr u32 kTerrain = 0xcce128;     // dword a tile
constexpr u32 kObjectBare = 0x18;      // the object's byte that is 0 on fertile ground
constexpr u32 kFertile = 0x10000;      // the terrain's bit

// So many dwords set to 0.
void Clear(u32 address, int dwords)
{
    for (int i = 0; i < dwords; ++i) {
        SetDword(address + U(i) * 4, 0);
    }
}

// One more building of the type, and whether it has workers (+0x40 above 0), read in between.
bool CountType(u32 b, s32 type)
{
    const u32 n = FixedDword(kTypeTotal + U(type) * 4) + 1u;
    const s16 workers = SignedWord(b + kBldWorkers);
    SetFixedDword(kTypeTotal + U(type) * 4, n);
    return workers > 0;
}
void CountTypeActive(s32 type)
{
    SetFixedDword(kTypeActive + U(type) * 4, FixedDword(kTypeActive + U(type) * 4) + 1u);
}

// The same for a kind of workplace.
bool CountIndustry(u32 b, u32 kind)
{
    const u32 n = FixedDword(kIndustryTotal + kind * 4) + 1u;
    const s16 workers = SignedWord(b + kBldWorkers);
    SetFixedDword(kIndustryTotal + kind * 4, n);
    return workers > 0;
}
void CountActive(u32 kind)
{
    SetFixedDword(kIndustryActive + kind * 4, FixedDword(kIndustryActive + kind * 4) + 1u);
}
void CountActiveOfPair(u32 kind)
{
    const u32 n = FixedDword(kIndustryActive + kind * 4);
    SetWord(kPairActive, Word(kPairActive) + 1u); // 0x491ce9, 0x491d21
    SetFixedDword(kIndustryActive + kind * 4, n + 1u);
}

// 0x4918e0 .. 0x491e18: building number, at b and not a house, into the counts of its type (each type in one arm).
void CountByType(u32 b, u32 number)
{
    s16 type = SignedWord(b + kBldType); // 0x4918e0
    bool ownCount = false;
    if (type == 0x4a) { // 0x4918eb
        Branch(10);
        ownCount = true;
    }
    else {
        Branch(11);
        if (type == 0x4b) { // 0x4918f5
            Branch(12);
            ownCount = true;
        }
        else {
            Branch(13);
        }
    }
    if (ownCount) {
        if (!CountType(b, type)) { // 0x491e10
            Branch(136);
        }
        else {
            Branch(137);
            CountTypeActive(type); // 0x491e12
        }
        return;
    }
    if (type != 0x1f) { // 0x4918ff
        Branch(14);
    }
    else {
        Branch(15);
        if (!CountIndustry(b, 7)) { // 0x491916
            Branch(16);
        }
        else {
            Branch(17);
            CountActive(7);
        }
        return;
    }
    if (type != 0x20) { // 0x49192b
        Branch(18);
    }
    else {
        Branch(19);
        if (!CountIndustry(b, 6)) { // 0x491942
            Branch(20);
        }
        else {
            Branch(21);
            CountActive(6);
        }
        return;
    }
    if (type != 0x21) { // 0x491957
        Branch(22);
    }
    else {
        Branch(23);
        if (!CountIndustry(b, 5)) { // 0x49196e
            Branch(24);
        }
        else {
            Branch(25);
            CountActive(5);
        }
        return;
    }
    if (type != 0x2e) { // 0x491983
        Branch(26);
    }
    else {
        Branch(27);
        if (!CountIndustry(b, 3)) { // 0x49199a
            Branch(28);
        }
        else {
            Branch(29);
            CountActive(3);
        }
        return;
    }
    if (type != 0x23) { // 0x4919af
        Branch(30);
    }
    else {
        Branch(31);
        if (!CountIndustry(b, 12)) { // 0x4919c6
            Branch(32);
        }
        else {
            Branch(33);
            CountActive(12);
        }
        return;
    }
    if (type != 0x35) { // 0x4919db
        Branch(34);
    }
    else {
        Branch(35);
        if (!CountIndustry(b, 21)) { // 0x4919f2
            Branch(36);
        }
        else {
            Branch(37);
            CountActive(21);
        }
        return;
    }
    if (type != 0x24) { // 0x491a07
        Branch(38);
    }
    else {
        Branch(39);
        if (!CountIndustry(b, 13)) { // 0x491a1e
            Branch(40);
        }
        else {
            Branch(41);
            CountActive(13);
        }
        return;
    }
    if (type != 0xd9) { // 0x491a33
        Branch(42);
    }
    else {
        Branch(43);
        if (!CountIndustry(b, 8)) { // 0x491a4a
            Branch(44);
        }
        else {
            Branch(45);
            CountActive(8);
        }
        return;
    }
    if (type != 0x29) { // 0x491a5f
        Branch(46);
    }
    else {
        Branch(47);
        if (!CountIndustry(b, 14)) { // 0x491a76
            Branch(48);
        }
        else {
            Branch(49);
            CountActive(14);
        }
        return;
    }
    if (type != 0x2a) { // 0x491a8b
        Branch(50);
    }
    else {
        Branch(51);
        if (!CountIndustry(b, 4)) { // 0x491aa2
            Branch(52);
        }
        else {
            Branch(53);
            CountActive(4);
        }
        return;
    }
    if (type != 0x33) { // 0x491ab7
        Branch(54);
    }
    else {
        Branch(55);
        if (!CountIndustry(b, 9)) { // 0x491ace
            Branch(56);
        }
        else {
            Branch(57);
            CountActive(9);
        }
        return;
    }
    if (type != 0x31) { // 0x491ae3
        Branch(58);
    }
    else {
        Branch(59);
        if (!CountIndustry(b, 11)) { // 0x491afa
            Branch(60);
        }
        else {
            Branch(61);
            CountActive(11);
        }
        return;
    }
    if (type != 0xd5) { // 0x491b0f
        Branch(62);
    }
    else {
        Branch(63);
        if (!CountIndustry(b, 16)) { // 0x491b26
            Branch(64);
        }
        else {
            Branch(65);
            CountActive(16);
        }
        return;
    }
    if (type != 0x32) { // 0x491b3b
        Branch(66);
    }
    else {
        Branch(67);
        if (!CountIndustry(b, 10)) { // 0x491b52
            Branch(68);
        }
        else {
            Branch(69);
            CountActive(10);
        }
        return;
    }
    if (type != 0xd3) { // 0x491b67
        Branch(70);
    }
    else {
        Branch(71);
        if (!CountIndustry(b, 17)) { // 0x491b7e
            Branch(72);
        }
        else {
            Branch(73);
            CountActive(17);
        }
        return;
    }
    if (type != 0x87) { // 0x491b93
        Branch(74);
    }
    else {
        Branch(75);
        if (!CountIndustry(b, 18)) { // 0x491baa
            Branch(76);
        }
        else {
            Branch(77);
            CountActive(18);
        }
        return;
    }
    if (type != 0x36) { // 0x491bbf
        Branch(78);
    }
    else {
        Branch(79);
        if (!CountIndustry(b, 20)) { // 0x491bd6
            Branch(80);
        }
        else {
            Branch(81);
            CountActive(20);
        }
        return;
    }
    if (type != 0x37) { // 0x491beb
        Branch(82);
    }
    else {
        Branch(83);
        if (!CountIndustry(b, 19)) { // 0x491c02
            Branch(84);
        }
        else {
            Branch(85);
            CountActive(19);
        }
        return;
    }
    if (type != 0xd4) { // 0x491c17
        Branch(86);
    }
    else {
        Branch(87);
        if (!CountIndustry(b, 22)) { // 0x491c2e
            Branch(88);
        }
        else {
            Branch(89);
            CountActive(22);
        }
        return;
    }
    if (type != 0xd8) { // 0x491c43
        Branch(90);
    }
    else {
        Branch(91);
        if (!CountIndustry(b, 24)) { // 0x491c5a
            Branch(92);
        }
        else {
            Branch(93);
            CountActive(24);
        }
        return;
    }
    if (type != 0x85) { // 0x491c6f
        Branch(94);
    }
    else {
        Branch(95);
        if (!CountIndustry(b, 15)) { // 0x491c86
            Branch(96);
        }
        else {
            Branch(97);
            CountActive(15);
        }
        return;
    }
    if (type != 0x30) { // 0x491c9b
        Branch(98);
    }
    else {
        Branch(99);
        if (!CountIndustry(b, 23)) { // 0x491cb2
            Branch(100);
        }
        else {
            Branch(101);
            CountActive(23);
        }
        return;
    }
    if (type != 0x2c) { // 0x491cc7
        Branch(102);
    }
    else {
        Branch(103);
        if (!CountIndustry(b, 2)) { // 0x491cde
            Branch(104);
        }
        else {
            Branch(105);
            CountActiveOfPair(2);
        }
        return;
    }
    if (type != 0x2d) { // 0x491cff
        Branch(106);
    }
    else {
        Branch(107);
        if (!CountIndustry(b, 1)) { // 0x491d16
            Branch(108);
        }
        else {
            Branch(109);
            CountActiveOfPair(1);
        }
        return;
    }
    if (type != 0x3c) { // 0x491d37
        Branch(110);
    }
    else {
        Branch(111);
        const u32 n = Dword(kTypeTotal + 0x3c * 4); // 0x491d39
        if (S(n) >= 10) {                           // 0x491d41
            Branch(112);
        }
        else {
            Branch(113);
            *AtFixed<volatile u16>(kListed + n * 2) = static_cast<u16>(number); // 0x491d47
            SetDword(kTypeTotal + 0x3c * 4, n + 1u);                            // 0x491d50
        }
        return;
    }
    SetFixedDword(kTypeTotal + U(type) * 4, FixedDword(kTypeTotal + U(type) * 4) + 1u); // 0x491d5d, 0x491d69
    bool flock = true;
    if (type == 0x52) { // 0x491d70
        Branch(114);
    }
    else {
        Branch(115);
        if (type == 0x51) { // 0x491d76
            Branch(116);
        }
        else {
            Branch(117);
            if (type == 0x50) { // 0x491d7c
                Branch(118);
            }
            else {
                Branch(119);
                if (type == 0xcb) { // 0x491d82
                    Branch(120);
                }
                else {
                    Branch(121);
                    if (type == 0xcd) { // 0x491d88
                        Branch(122);
                    }
                    else {
                        Branch(123);
                        if (type != 0xcf) { // 0x491d8e
                            Branch(124);
                            flock = false;
                        }
                        else {
                            Branch(125);
                        }
                    }
                }
            }
        }
    }
    if (flock) {
        const u8 days = Byte(b + kBldDaysA); // 0x491d90
        if (days == 0) {                     // 0x491d98
            Branch(126);
        }
        else {
            Branch(127);
            SetByte(b + kBldDaysA, days - 1u); // 0x491d9c
        }
        type = SignedWord(b + kBldType); // 0x491da2
        if (type != 0x50) {              // 0x491dad
            Branch(128);
            if (type != 0xcf) { // 0x491dce
                Branch(132);
            }
            else {
                Branch(133);
                SetWord(kFlockDays, Byte(b + kBldDaysA)); // 0x491dd8
            }
        }
        else {
            Branch(129);
            if (Word(b + kBldLinked) != 0) { // 0x491db7
                Branch(130);
            }
            else {
                Branch(131);
                SetWord(kFlockDays, Byte(b + kBldDaysA)); // 0x491dc1
            }
        }
    }
    if (SignedWord(b + kBldWorkers) <= 0) { // 0x491de7
        Branch(134);
    }
    else {
        Branch(135);
        CountTypeActive(type); // 0x491dec
    }
}

} // namespace

// 0x491820. Marks: 0, 1 no buildings (0x49187e); 2, 3 state 1 (0x49189c); 4, 5 not state 3 (0x4918a0); 6, 7 not a house
// (0x4918ae); 8, 9 a house without people (0x4918cf); 10, 11 the type 0x4a (0x4918eb); 12, 13 0x4b (0x4918f5); 14 ..
// 109 the 24 workplaces, four each: another type, this type, no workers, workers (the two jumps' addresses are beside
// each); 110, 111 not 0x3c (0x491d37); 112, 113 the list is full (0x491d41); 114 .. 123 the types 0x52, 0x51, 0x50,
// 0xcb, 0xcd (0x491d70, 0x491d76, 0x491d7c, 0x491d82, 0x491d88); 124, 125 not 0xcf (0x491d8e); 126, 127 no days left
// (0x491d98); 128, 129 not 0x50 (0x491dad); 130, 131 linked to another (0x491db7); 132, 133 not 0xcf (0x491dce); 134,
// 135 no workers (0x491de7), and for 0x4a and 0x4b 136, 137 (0x491e10); 138, 139 no figure (0x491e21); 140, 141 it is
// not alive (0x491e35); 142, 143 it goes to this building (0x491e40); 144, 145 no farm on fertile ground (0x491e58);
// 146 .. 151 none left of each of the three days (0x491e64, 0x491e7b, 0x491e8e); 152, 153 more buildings (0x491ea7).
//
// The type is not checked: one outside 0 .. 220 is counted outside the two tables. Houses keep their +0x2e whatever it
// names, and a house of the type 0x3c takes a place in the list without being put there.
int __cdecl IndustryDayCount()
{
    Clear(kIndustryActive, kIndustryKinds); // 0x49182d
    Clear(kIndustryTotal, kIndustryKinds);  // 0x491839
    SetWord(kPairActive, 0);                // 0x49183b
    SetDword(kListed, 0);                   // 0x491841
    SetDword(kListed + 4, 0);               // 0x491846
    SetDword(kListed + 8, 0);               // 0x491850
    SetDword(kListed + 12, 0);              // 0x49185a
    Clear(kTypeTotal, kTypes);              // 0x49185f
    Clear(kTypeActive, kTypes);             // 0x49186b
    SetDword(kListed + 16, 0);              // 0x49186d
    s32 highest = S(Dword(kHighest));       // 0x491872
    if (highest < 1) {                      // 0x49187e
        Branch(0);
        return highest;
    }
    Branch(1);
    s32 i = 1;
    for (;;) {
        const u32 b = BuildingAt(U(i));
        const u8 state = Byte(b + kBldState); // 0x491894
        bool counted = true;
        if (state == 1) { // 0x49189c
            Branch(2);
        }
        else {
            Branch(3);
            if (state != 3) { // 0x4918a0
                Branch(4);
                counted = false;
            }
            else {
                Branch(5);
            }
        }
        if (counted) {
            if (Byte(b + kBldHouse) != 0) { // 0x4918ae
                Branch(7);
                const s32 type = SignedWord(b + kBldType); // 0x4918b0
                const u32 n = FixedDword(kTypeTotal + U(type) * 4) + 1u;
                const u16 people = Word(b + kBldPeople);
                SetFixedDword(kTypeTotal + U(type) * 4, n); // 0x4918c9
                if (people == 0) {                          // 0x4918cf
                    Branch(8);
                }
                else {
                    Branch(9);
                    CountTypeActive(type); // 0x4918d5
                }
            }
            else {
                Branch(6);
                CountByType(b, U(i));
                const s32 figure = SignedWord(b + kBldFigure); // 0x491e18
                if (figure == 0) {                             // 0x491e21
                    Branch(138);
                }
                else {
                    Branch(139);
                    const u32 f = FigureAt(U(figure));
                    bool here = false;
                    if (Byte(f + kFigState) != 1) { // 0x491e35
                        Branch(140);
                    }
                    else {
                        Branch(141);
                        if (SignedWord(f + kFigTo) == i) { // 0x491e40
                            Branch(142);
                            here = true;
                        }
                        else {
                            Branch(143);
                        }
                    }
                    if (!here) {
                        SetWord(b + kBldFigure, 0); // 0x491e42
                    }
                }
                const int farm =
                    core::reimpl::Function<SelfOneFn>(kFarmOnFertileGround)(Object(kFields), i); // 0x491e51
                if ((U(farm) & 0xffu) == 0) {                                                    // 0x491e58
                    Branch(144);
                }
                else {
                    Branch(145);
                    u32 left = 0;
                    const u8 a = Byte(b + kBldDaysA); // 0x491e5a
                    if (a == 0) {                     // 0x491e64
                        Branch(146);
                    }
                    else {
                        Branch(147);
                        left = 1;
                        SetByte(b + kBldDaysA, a - 1u); // 0x491e6d
                    }
                    const u8 second = Byte(b + kBldDaysB); // 0x491e73
                    if (second == 0) {                     // 0x491e7b
                        Branch(148);
                    }
                    else {
                        Branch(149);
                        ++left;
                        SetByte(b + kBldDaysB, second - 1u); // 0x491e80
                    }
                    const u8 third = Byte(b + kBldDaysC); // 0x491e86
                    if (third == 0) {                     // 0x491e8e
                        Branch(150);
                    }
                    else {
                        Branch(151);
                        ++left;
                        SetByte(b + kBldDaysC, third - 1u); // 0x491e93
                    }
                    SetByte(b + kBldServed, left); // 0x491e99
                }
            }
        }
        highest = S(Dword(kHighest)); // 0x491e9f
        ++i;
        if (i <= highest) { // 0x491ea7
            Branch(152);
            continue;
        }
        Branch(153);
        return highest;
    }
}

// 0x4a96b0. Marks: 0, 1 not a farm (0x4a96c0); 2, 3 not on fertile ground (0x4a96cc). this is only handed on.
int __thiscall FarmOnFertileGround(void *self, int building)
{
    const int farm = core::site::Function<SelfOneFn>(kBuildingIsFarmSite)(self, building); // 0x4a96b9
    if ((U(farm) & 0xffu) == 0) {                                                          // 0x4a96c0
        Branch(0);
        return 0;
    }
    Branch(1);
    const int fertile = core::reimpl::Function<SelfOneFn>(kBuildingOnFertileGround)(self, building); // 0x4a96c5
    if ((U(fertile) & 0xffu) == 0) {                                                                 // 0x4a96cc
        Branch(2);
        return 0;
    }
    Branch(3);
    return 1;
}

// 0x4aa4f0. Marks: 0, 1 no rows (0x4aa523); 2, 3 no columns (0x4aa536); 4, 5 the mask without 0x10000 (0x4aa54a); 6, 7
// no object on the tile (0x4aa555); 8, 9 its byte is 0 (0x4aa55b); 10, 11 the terrain matches (0x4aa568); 12, 13 more
// columns (0x4aa570); 14, 15 no more rows (0x4aa58c).
//
// The table of offsets has 6 columns and 6 rows: a wider square takes its next columns from the next row, as in the
// original.
int __cdecl FootprintHasTerrain(int x, int y, int width, int height, int mask)
{
    const u32 first = U(x) + U(y) * 228u + Dword(kMapFirst); // 0x4aa50d
    SetDword(kTile, first);                                  // 0x4aa51d
    if (height <= 0) {                                       // 0x4aa523
        Branch(0);
        return S(WithAl(U(height), 0));
    }
    Branch(1);
    u32 rowAt = kRowOffsets;
    s32 row = 0;
    for (;;) {
        if (width <= 0) { // 0x4aa536
            Branch(2);
        }
        else {
            Branch(3);
            u32 at = rowAt;
            s32 column = 0;
            for (;;) {
                const u32 tile = first + FixedDword(at); // 0x4aa542
                if ((U(mask) & kFertile) == 0) {         // 0x4aa54a
                    Branch(4);
                }
                else {
                    Branch(5);
                    const u32 object = FixedDword(kTileObjects + tile * 4); // 0x4aa54c
                    if (object == 0) {                                      // 0x4aa555
                        Branch(6);
                    }
                    else {
                        Branch(7);
                        if (*AtFixed<volatile u8>(object + kObjectBare) == 0) { // 0x4aa55b
                            Branch(8);
                            return S(WithAl(tile, 1));
                        }
                        Branch(9);
                    }
                }
                if ((FixedDword(kTerrain + tile * 4) & U(mask)) != 0) { // 0x4aa568
                    Branch(10);
                    return S(WithAl(tile, 1));
                }
                Branch(11);
                ++column;
                at += 8;
                if (column < width) { // 0x4aa570
                    Branch(12);
                    continue;
                }
                Branch(13);
                break;
            }
        }
        ++row;
        rowAt += 0x30;
        if (row >= height) { // 0x4aa58c
            Branch(14);
            return S(WithAl(U(row), 0));
        }
        Branch(15);
    }
}

// 0x4aa5a0. No jump. this is not read.
int __thiscall FootprintIsFertile(void *, int x, int y, int width, int height)
{
    return core::reimpl::Function<FiveFn>(kFootprintHasTerrain)(x, y, width, height, S(kFertile)); // 0x4aa5b9
}

// 0x4aa5d0. No jump. Always 3 by 3 tiles, whatever the building's size. this is only handed on.
int __thiscall BuildingOnFertileGround(void *self, int building)
{
    const u32 b = BuildingAt(U(building));
    const s32 y = SignedWord(b + kBldY); // 0x4aa5e7
    const s32 x = SignedWord(b + kBldX); // 0x4aa5ee
    return core::reimpl::Function<SelfFourFn>(kFootprintIsFertile)(self, x, y, 3, 3); // 0x4aa5f7
}

// 0x4e1250. Marks: 0, 1 a building not in use (0x4e125d); 2, 3 more buildings (0x4e127a); 4, 5 no figure (0x4e1289);
// 6, 7 it carries nothing (0x4e1291); 8, 9 the building's type is not 0x88 (0x4e12b6); 10, 11 the sub-kind is not 0x12
// (0x4e12bc); 12, 13 a type past the table (0x4e12d7); 14, 15 the table's two targets: the types 0x35, 0x36, 0x37,
// 0x85, 0x87, 0x88 and 0xd4, and all others (0x4e12e1); 16, 17 not 0x39 (0x4e12ec); 18, 19 more figures (0x4e1308).
//
// Both loops end where the table ends and run at least once. Only buildings in use are set to 0, but any is counted
// for: one of these types in another state keeps growing, as in the original.
int __cdecl IncomingGoodsCount()
{
    const s32 buildings = S(kBuildingTable.Count());
    for (s32 n = 1;;) {
        const u32 b = BuildingAt(U(n));
        if (Byte(b + kBldState) != 1) { // 0x4e125d
            Branch(0);
        }
        else {
            Branch(1);
            SetWord(b + kBldCount, 0);     // 0x4e1261
            SetWord(b + kBldSum, 0);       // 0x4e1264
            SetWord(b + kBldGateCount, 0); // 0x4e1268
            SetWord(b + kBldGateSum, 0);   // 0x4e126c
        }
        ++n;
        if (n < buildings) { // 0x4e127a
            Branch(2);
            continue;
        }
        Branch(3);
        break;
    }
    u32 eax = AddressOf(kBuildingTable.End() + kBldCount); // where the first loop stopped
    const s32 figures = S(kFigureTable.Count());
    for (s32 n = 1;;) {
        const u32 f = FigureAt(U(n));
        const u8 state = Byte(f + kFigState); // 0x4e1284
        eax = WithAl(eax, state);
        if (state == 0) { // 0x4e1289
            Branch(4);
        }
        else {
            Branch(5);
            const u16 amount = Word(f + kFigAmount); // 0x4e128b
            if (amount == 0) {                       // 0x4e1291
                Branch(6);
            }
            else {
                Branch(7);
                const s32 building = SignedWord(f + kFigTo); // 0x4e1293
                eax = U(building) * kBuildingTable.size;
                const u32 b = BuildingAt(U(building));
                const s32 type = SignedWord(b + kBldType); // 0x4e12a6
                bool gate = false, counted = false;
                if (type != 0x88) { // 0x4e12b6
                    Branch(8);
                }
                else {
                    Branch(9);
                    if (Byte(f + kFigSubKind) != 0x12) { // 0x4e12bc
                        Branch(10);
                    }
                    else {
                        Branch(11);
                        gate = true;
                    }
                }
                if (gate) {
                    SetWord(b + kBldGateCount, Word(b + kBldGateCount) + 1u); // 0x4e12be
                    SetWord(b + kBldGateSum, Word(b + kBldGateSum) + amount); // 0x4e12c5
                }
                else {
                    if (U(type) - 0x35u > 0x9fu) { // 0x4e12d7
                        Branch(12);
                    }
                    else {
                        Branch(13);
                        switch (type) { // 0x4e12e1, by the bytes at 0x4e131c
                        case 0x35:
                        case 0x36:
                        case 0x37:
                        case 0x85:
                        case 0x87:
                        case 0x88:
                        case 0xd4:
                            Branch(14);
                            counted = true;
                            break;
                        default: Branch(15); break;
                        }
                    }
                    if (!counted) {
                        if (type != 0x39) { // 0x4e12ec
                            Branch(16);
                        }
                        else {
                            Branch(17);
                            counted = true;
                        }
                    }
                    if (counted) {
                        SetWord(b + kBldCount, Word(b + kBldCount) + 1u); // 0x4e12ee
                        SetWord(b + kBldSum, Word(b + kBldSum) + amount); // 0x4e12f5
                    }
                }
            }
        }
        ++n;
        if (n < figures) { // 0x4e1308
            Branch(18);
            continue;
        }
        Branch(19);
        return S(eax);
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// A field of every building, at the game's own address and count (core/reimpl maps them).
constexpr Region BuildingField(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}
constexpr Region kTileLookedAt{kTile, 4};

const Region kDayWrites[] = {{kIndustryActive, kIndustryKinds * 4}, {kIndustryTotal, kIndustryKinds * 4},
                             {kTypeActive, kTypes * 4},             {kTypeTotal, kTypes * 4},
                             {kListed, 20},                         {kFlockDays, 2},
                             {kPairActive, 2},                      BuildingField(kBldFigure, 2),
                             BuildingField(kBldServed, 4),          kTileLookedAt};
const Region kTileWrites[] = {kTileLookedAt};
const Region kIncomingWrites[] = {BuildingField(kBldGateCount, 4), BuildingField(kBldCount, 4)};

const Callee kDayCallees[] = {Ours(kFarmOnFertileGround)};
const Callee kFarmCallees[] = {Twice(kBuildingIsFarmSite), Ours(kBuildingOnFertileGround)};
const Callee kFertileCallees[] = {Ours(kFootprintHasTerrain)};
const Callee kGroundCallees[] = {Ours(kFootprintIsFertile)};

} // namespace

const Replaced kIndustryDayCount{"industry_day", 0x491820, {0x57, 0xb9, 0x19, 0x00, 0x00, 0x00, 0x33, 0xc0}, Cdecl(0),
                                 Stateful(&IndustryDayCount, kDayWrites), Calls(kDayCallees), Branches(154)};
const Replaced kFarmOnFertileGround{"farm_fertile", 0x4a96b0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1},
                                    Thiscall(1), Stateful(&FarmOnFertileGround, kTileWrites), Calls(kFarmCallees),
                                    Branches(4)};
const Replaced kFootprintHasTerrain{"footprint_terrain", 0x4aa4f0, {0x8b, 0x44, 0x24, 0x08, 0x53, 0x55, 0x56, 0x8d},
                                    Cdecl(5), Stateful(&FootprintHasTerrain, kTileWrites), Branches(16)};
const Replaced kFootprintIsFertile{"footprint_fertile", 0x4aa5a0, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c},
                                   Thiscall(4), Stateful(&FootprintIsFertile, kTileWrites), Calls(kFertileCallees),
                                   Branches(0)};
const Replaced kBuildingOnFertileGround{"building_fertile", 0x4aa5d0, {0x8b, 0x54, 0x24, 0x04, 0x6a, 0x03, 0x6a, 0x03},
                                        Thiscall(1), Stateful(&BuildingOnFertileGround, kTileWrites),
                                        Calls(kGroundCallees), Branches(0)};
const Replaced kIncomingGoodsCount{"incoming_goods", 0x4e1250, {0xb8, 0x84, 0xe8, 0x92, 0x00, 0xb1, 0x01, 0x38},
                                   Cdecl(0), Stateful(&IncomingGoodsCount, kIncomingWrites), Branches(20)};

} // namespace zeus::reimpl
