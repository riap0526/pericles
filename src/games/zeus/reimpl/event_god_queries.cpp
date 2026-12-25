// Twelve small queries of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57)
// about events, gods, buildings and figures, written from its disassembly.
//
// Every conditional jump of the original has a branch mark on each of its sides here, and each distinct target of a
// jump table one mark; the comment at each mark gives the original's address. self is the address the game gives in
// ecx, read as it is (AtFixed); every game variable is read through At, the buildings, figures and routes where their
// tables are now (they may have moved). The original's arithmetic on addresses and numbers is kept in 32 bits. eax is returned as the
// original leaves it, all 32 bits, but for the three registered with a mask: on some of their ways the original sets
// only al, and the rest of eax is what the caller had there. ecx, edx and the flags are not reproduced. The functions
// of ours that these call are called through their addresses.
#include "games/zeus/reimpl/event_god_queries.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_queries.h"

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
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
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
// The low byte of eax replaced, as the original leaves it; the byte goes through a register the compiler
// knows nothing about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may otherwise turn
// a write of only the low byte into a movzx that loses the high bytes).
u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
constexpr bool Al(int eax)
{
    return (static_cast<u32>(eax) & 0xffu) != 0;
}
u32 Address(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}

using SelfFn = int(__thiscall *)(void *self);

constexpr u32 kEventKind = 0x02;      // byte
constexpr u32 kEventFlags = 0x28;     // dword
constexpr u32 kEventWord2e = 0x2e;    // word
constexpr u32 kEventStage = 0x30;     // word
constexpr u32 kEventOn = 0x32;        // byte
constexpr u32 kGodNumber = 0x14;      // dword
constexpr u32 kBuildingType = 0x10;   // word
constexpr u32 kBuildingPeople = 0x1c; // word
constexpr u32 kBuildingClosed = 0x85; // byte
constexpr u32 kFigureKind = 0x0b;     // byte
constexpr u32 kFigureTile = 0x20;     // dword
constexpr u32 kFigureRoute = 0x3a;    // word
constexpr u32 kFigurePlace = 0x3c;    // word
constexpr u32 kFigureLength = 0x3e;   // word

u32 BuildingAt(s32 building)
{
    return U(building) * kBuildingTable.size + kBuildingTable;
}
u32 FigureAt(s32 figure)
{
    return U(figure) * kFigureTable.size + kFigureTable;
}

} // namespace

// 0x477d20. Only al is set; the rest of eax is the caller's (registered with a mask). Marks: 0, 1 kind 1 (0x477d25);
// 2, 3 kind 0x1e (0x477d29).
int __thiscall EventIsType1Or1e(void *self)
{
    const u32 kind = FixedByte(Address(self) + kEventKind); // 0x477d20
    if (kind == 1) {                                     // 0x477d25
        Branch(0);
        return 1;
    }
    Branch(1);
    if (kind == 0x1e) { // 0x477d29
        Branch(2);
        return 1;
    }
    Branch(3);
    return 0;
}

// 0x4714f0. On the three early ways only al is set (registered with a mask). Marks: 0, 1 not of kind 1 or 0x1e
// (0x4714fa); 2, 3 +0x32 is 0 (0x471501); 4, 5 +0x28 has 0x40000 (0x47150a); 6, 7 the stage above 10, unsigned
// (0x471513); 8 .. 10 the table's three targets (0x47151d: stage 0, stage 1, the rest).
int __thiscall EventType1Active(void *self)
{
    const u32 event = Address(self);
    if (!Al(core::reimpl::Function<SelfFn>(kEventIsType1Or1e)(self))) { // 0x4714f3, 0x4714fa
        Branch(0);
        return 0;
    }
    Branch(1);
    if (FixedByte(event + kEventOn) == 0) { // 0x471501
        Branch(2);
        return 0;
    }
    Branch(3);
    if ((FixedDword(event + kEventFlags) & 0x40000u) != 0) { // 0x47150a
        Branch(4);
        return 0;
    }
    Branch(5);
    const u32 stage = U(FixedSignedWord(event + kEventStage)); // 0x47150c
    if (stage > 10u) {                                     // 0x471513
        Branch(6);
        return 0;
    }
    Branch(7);
    switch (stage) { // 0x47151d
    case 0:
        Branch(8); // 0x471524
        return Al(core::reimpl::Function<SelfFn>(kEventHasProgress)(self)) ? 1 : 0;
    case 1:
        Branch(9); // 0x471532
        return 1;
    default:
        Branch(10); // 0x471536
        return 0;
    }
}

// 0x46d940.
int __thiscall EventField2e(void *self)
{
    return FixedSignedWord(Address(self) + kEventWord2e);
}

// 0x471560. On the early ways only al is set (registered with a mask). Marks: 0, 1 not of kind 4 (0x471564); 2, 3
// +0x32 is 0 (0x47156b); 4, 5 the stage above 11, unsigned (0x471574); 6 .. 8 the table's three targets (0x47157e,
// through the bytes at 0x4715a8: stage 0 asks, stage 11 gives 1, every other stage 0).
int __thiscall EventType4Active(void *self)
{
    const u32 event = Address(self);
    if (FixedByte(event + kEventKind) != 4) { // 0x471564
        Branch(0);
        return 0;
    }
    Branch(1);
    if (FixedByte(event + kEventOn) == 0) { // 0x47156b
        Branch(2);
        return 0;
    }
    Branch(3);
    const u32 stage = U(FixedSignedWord(event + kEventStage)); // 0x47156d
    if (stage > 11u) {                                     // 0x471574
        Branch(4);
        return 0;
    }
    Branch(5);
    switch (stage) { // 0x47157e
    case 0:
        Branch(6); // 0x471585
        return Al(core::reimpl::Function<SelfFn>(kEventHasProgress)(self)) ? 1 : 0;
    case 11:
        Branch(7); // 0x471590
        return 1;
    default:
        Branch(8); // 0x471593
        return 0;
    }
}

// 0x4e6040. Marks: 0, 1 the number above 13, unsigned (0x4e6046); 2 .. 6 the table's five targets (0x4e6048).
int __thiscall GodBaseValue(void *self)
{
    const u32 number = FixedDword(Address(self) + kGodNumber); // 0x4e6040
    if (number > 0xdu) {                                  // 0x4e6046
        Branch(0);
        return 0xe;
    }
    Branch(1);
    switch (number) { // 0x4e6048
    case 0:
    case 10:
        Branch(2); // 0x4e604f
        return 0x1a;
    case 5:
        Branch(3); // 0x4e6055
        return 0x7a;
    case 7:
    case 9:
        Branch(4); // 0x4e605b
        return 0x20;
    case 6:
    case 8:
    case 11:
    case 12:
        Branch(5); // 0x4e6061
        return 0x14;
    default: // 1 .. 4, 13
        Branch(6); // 0x4e6067
        return 0xe;
    }
}

// 0x4e60b0. Only the flag's low byte is read (no jump). Marks: 0, 1 the number above 13, unsigned
// (0x4e60b6); 2 .. 6 the table's five targets (0x4e60b8).
int __thiscall GodValueByFlag(void *self, int flag)
{
    const u32 number = FixedDword(Address(self) + kGodNumber); // 0x4e60b0
    if (number > 0xdu) {                                  // 0x4e60b6
        Branch(0);
        return 0xc;
    }
    Branch(1);
    const bool set = (U(flag) & 0xffu) != 0;
    switch (number) { // 0x4e60b8
    case 0:
    case 10:
        Branch(2); // 0x4e60bf
        return set ? 0x24 : 0x18;
    case 5:
        Branch(3); // 0x4e60e1
        return set ? 0xb4 : 0x78;
    case 7:
    case 9:
        Branch(4); // 0x4e60f2
        return set ? 0x2d : 0x1e;
    case 6:
    case 8:
    case 11:
    case 12:
        Branch(5); // 0x4e6103
        return set ? 0x1b : 0x12;
    default: // 1 .. 4, 13
        Branch(6); // 0x4e60d0
        return set ? 0x12 : 0xc;
    }
}

// 0x4e8f20. The rest of eax is the type. Marks: 0, 1 below 0x2c (0x4e8f3b); 2, 3 0x2d or below (0x4e8f40); 4, 5 not
// 0x85 (0x4e8f47).
int __cdecl BuildingIsType2c2d85(int building)
{
    const s32 type = SignedWord(BuildingAt(building) + kBuildingType); // 0x4e8f30
    if (type < 0x2c) {                                                   // 0x4e8f3b
        Branch(0);
        return S(WithAl(U(type), 0));
    }
    Branch(1);
    if (type <= 0x2d) { // 0x4e8f40
        Branch(2);
        return S(WithAl(U(type), 1));
    }
    Branch(3);
    if (type != 0x85) { // 0x4e8f47
        Branch(4);
        return S(WithAl(U(type), 0));
    }
    Branch(5);
    return S(WithAl(U(type), 1));
}

// 0x4e8fb0. The rest of eax is the type. Marks: 0, 1 0x29 (0x4e8fcb); 2, 3 0x36 (0x4e8fd0).
int __cdecl BuildingIsType2936(int building)
{
    const s32 type = SignedWord(BuildingAt(building) + kBuildingType); // 0x4e8fc0
    if (type == 0x29) {                                                  // 0x4e8fcb
        Branch(0);
        return S(WithAl(U(type), 1));
    }
    Branch(1);
    if (type == 0x36) { // 0x4e8fd0
        Branch(2);
        return S(WithAl(U(type), 1));
    }
    Branch(3);
    return S(WithAl(U(type), 0));
}

// 0x4e9000. The rest of eax is the type less 0x4f. Marks: 0, 1 above 0x80 past 0x4f, unsigned (0x4e9020); 2, 3 the
// table's two targets (0x4e902a, through the bytes at 0x4e9040).
int __cdecl BuildingIsTypeSet4f(int building)
{
    const u32 k = U(SignedWord(BuildingAt(building) + kBuildingType)) - 0x4fu; // 0x4e9010, 0x4e9018
    if (k > 0x80u) {                                                           // 0x4e9020
        Branch(0);
        return S(WithAl(k, 0));
    }
    Branch(1);
    switch (k) { // 0x4e902a
    case 0:
    case 1:
    case 2:
    case 3:
    case 123:
    case 124:
    case 126:
    case 128:
        Branch(2); // 0x4e9031
        return S(WithAl(k, 1));
    default:
        Branch(3); // 0x4e9034
        return S(WithAl(k, 0));
    }
}

// 0x4e9100. The rest of eax is the building's address. Marks: 0, 1 the type below 2 (0x4e9122); 2, 3 above 14
// (0x4e9127); 4, 5 +0x1c is 0 (0x4e912e); 6, 7 +0x85 is not 0 (0x4e9138).
int __cdecl BuildingIsLivedHouse(int building)
{
    const u32 at = BuildingAt(building);                 // 0x4e9118
    const s32 type = SignedWord(at + kBuildingType);     // 0x4e9110
    if (type < 2) {                                      // 0x4e9122
        Branch(0);
        return S(WithAl(at, 0));
    }
    Branch(1);
    if (type > 0xe) { // 0x4e9127
        Branch(2);
        return S(WithAl(at, 0));
    }
    Branch(3);
    if (Word(at + kBuildingPeople) == 0) { // 0x4e912e
        Branch(4);
        return S(WithAl(at, 0));
    }
    Branch(5);
    if (Byte(at + kBuildingClosed) != 0) { // 0x4e9138
        Branch(6);
        return S(WithAl(at, 0));
    }
    Branch(7);
    return S(WithAl(at, 1));
}

// 0x4e2800. The map is 228 tiles wide (written into the directions' steps). Marks: 0, 1 no route (0x4e281b); 2, 3 the
// place at or after the length, signed words (0x4e2832); 4, 5 place + n below the length less 1 (0x4e2843); 6, 7 the place at
// or after the end (0x4e284f); 8, 9 a direction above 7 (0x4e286d); 10 .. 17 the table's eight targets (0x4e286f);
// 18, 19 more steps (0x4e28a6).
int __cdecl FigureRouteTileAhead(int figure, int steps)
{
    const u32 at = FigureAt(figure);
    const s32 route = SignedWord(at + kFigureRoute); // 0x4e2811
    if (route == 0) {                                // 0x4e281b
        Branch(0);
        return 0;
    }
    Branch(1);
    const s32 place = SignedWord(at + kFigurePlace);   // 0x4e2821
    const s32 length = SignedWord(at + kFigureLength); // 0x4e2828
    if (place >= length) {                             // 0x4e2832
        Branch(2);
        return 0;
    }
    Branch(3);
    const s32 last = S(U(length) - 1u); // 0x4e2840
    s32 end = S(U(steps) + U(place));   // 0x4e283e
    if (end < last) {                   // 0x4e2843
        Branch(4);
    }
    else {
        Branch(5);
        end = last; // 0x4e2845
    }
    u32 tile = Dword(at + kFigureTile); // 0x4e2847
    if (place >= end) {                 // 0x4e284f
        Branch(6);
        return S(tile);
    }
    Branch(7);
    u32 count = U(end) - U(place);                                         // 0x4e2854
    u32 step = U(route) * kRouteTable.size + kRouteTable + U(place);       // 0x4e2851 .. 0x4e285f
    for (;;) {
        const u32 direction = Byte(step); // 0x4e2868
        if (direction > 7u) {             // 0x4e286d
            Branch(8);
        }
        else {
            Branch(9);
            switch (direction) { // 0x4e286f
            case 0:
                Branch(10); // 0x4e2876
                tile -= 0xe4u;
                break;
            case 1:
                Branch(11); // 0x4e287d
                tile -= 0xe3u;
                break;
            case 2:
                Branch(12); // 0x4e2884
                tile += 1u;
                break;
            case 3:
                Branch(13); // 0x4e2887
                tile += 0xe5u;
                break;
            case 4:
                Branch(14); // 0x4e288e
                tile += 0xe4u;
                break;
            case 5:
                Branch(15); // 0x4e2895
                tile += 0xe3u;
                break;
            case 6:
                Branch(16); // 0x4e289c
                tile -= 1u;
                break;
            default:
                Branch(17); // 0x4e289f
                tile -= 0xe5u;
                break;
            }
        }
        ++step;  // 0x4e28a4
        --count; // 0x4e28a5
        if (count == 0) { // 0x4e28a6
            Branch(19);
            return S(tile);
        }
        Branch(18);
    }
}

// 0x4e9290. Marks: 0, 1 the kind above 13 (0x4e92a8); 2 .. 6 the table's five targets (0x4e92aa).
int __cdecl FigureKindPercent(int figure)
{
    const u32 kind = Byte(FigureAt(figure) + kFigureKind); // 0x4e929e
    if (kind > 0xdu) {                                     // 0x4e92a8
        Branch(0);
        return 0;
    }
    Branch(1);
    switch (kind) { // 0x4e92aa
    case 0:
    case 6:
        Branch(2); // 0x4e92b1
        return 10;
    case 1:
    case 9:
    case 10:
        Branch(3); // 0x4e92b7
        return 25;
    case 2:
    case 11:
    case 12:
    case 13:
        Branch(4); // 0x4e92bd
        return 33;
    case 3:
    case 4:
    case 8:
        Branch(5); // 0x4e92c3
        return 50;
    default: // 5, 7
        Branch(6); // 0x4e92c9
        return 0;
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Replaced;
using core::reimpl::ReturnMask;
using core::reimpl::Thiscall;

namespace {

const Callee kType1Callees[] = {Ours(kEventIsType1Or1e), Ours(kEventHasProgress)};
const Callee kType4Callees[] = {Ours(kEventHasProgress)};

} // namespace

const Replaced kEventIsType1Or1e{"event_is_kind1", 0x477d20, {0x8a, 0x41, 0x02, 0x3c, 0x01, 0x74, 0x07, 0x3c},
                                 Thiscall(0), Pure(&EventIsType1Or1e), ReturnMask(0xff), Branches(4)};
const Replaced kEventType1Active{"event_kind1_on", 0x4714f0, {0x56, 0x8b, 0xf1, 0xe8, 0x28, 0x68, 0x00, 0x00},
                                 Thiscall(0), Pure(&EventType1Active), ReturnMask(0xff), Calls(kType1Callees),
                                 Branches(11)};
const Replaced kEventField2e{"event_field_2e", 0x46d940, {0x0f, 0xbf, 0x41, 0x2e, 0xc3, 0x90, 0x90, 0x90},
                             Thiscall(0), Pure(&EventField2e), Branches(0)};
const Replaced kEventType4Active{"event_kind4_on", 0x471560, {0x80, 0x79, 0x02, 0x04, 0x75, 0x2d, 0x8a, 0x41},
                                 Thiscall(0), Pure(&EventType4Active), ReturnMask(0xff), Calls(kType4Callees),
                                 Branches(9)};
const Replaced kGodBaseValue{"god_base_value", 0x4e6040, {0x8b, 0x41, 0x14, 0x83, 0xf8, 0x0d, 0x77, 0x1f},
                             Thiscall(0), Pure(&GodBaseValue), Branches(7)};
const Replaced kGodValueByFlag{"god_value_flag", 0x4e60b0, {0x8b, 0x41, 0x14, 0x83, 0xf8, 0x0d, 0x77, 0x5c},
                               Thiscall(1), Pure(&GodValueByFlag), Branches(7)};
const Replaced kBuildingIsType2c2d85{"bld_type_2c_85", 0x4e8f20, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                     Cdecl(1), Pure(&BuildingIsType2c2d85), Branches(6)};
const Replaced kBuildingIsType2936{"bld_type_29_36", 0x4e8fb0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                   Cdecl(1), Pure(&BuildingIsType2936), Branches(4)};
const Replaced kBuildingIsTypeSet4f{"bld_type_set_4f", 0x4e9000, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                    Cdecl(1), Pure(&BuildingIsTypeSet4f), Branches(4)};
const Replaced kBuildingIsLivedHouse{"bld_house_lived", 0x4e9100, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                     Cdecl(1), Pure(&BuildingIsLivedHouse), Branches(8)};
const Replaced kFigureRouteTileAhead{"fig_route_ahead", 0x4e2800, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x04},
                                     Cdecl(2), Pure(&FigureRouteTileAhead), Branches(20)};
const Replaced kFigureKindPercent{"fig_kind_pct", 0x4e9290, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                  Cdecl(1), Pure(&FigureKindPercent), Branches(7)};

} // namespace zeus::reimpl
