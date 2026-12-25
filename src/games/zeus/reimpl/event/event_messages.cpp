// The messages of the adventure's events of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly: the attitude of the
// event's city (0x46fba0, 0x46fbc0), the message filled with the event's values (0x474500) and the numbers of two of
// its messages (0x475bf0, 0x476400).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the lower one where the
// jump is taken), except the sides that cannot be reached, named at each function; each distinct target of a jump table
// has one; reads and writes have the original's width, order and number, and eax is returned whole as the original
// leaves it. ecx, edx and the flags are not reproduced. The events and the cities never move, and every address here
// comes from a pointer the game hands over: used as it is (core/hook/site.h AtFixed).
#include "games/zeus/reimpl/event/event_messages.h"

#include "games/zeus/reimpl/bounded_writes.h"
#include "games/zeus/reimpl/event_queries.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
void SetByte(u32 address, u8 v)
{
    *AtFixed<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *AtFixed<volatile u16>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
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

using MethodFn = int(__thiscall *)(void *self);
using MethodOneFn = int(__thiscall *)(void *self, int a);
using NumberFn = int(__cdecl *)(int number);

constexpr u32 kEventKind = 0x02;    // byte
constexpr u32 kEventGood = 0x36;    // byte, a good or another number by the kind
constexpr u32 kEventSubkind = 0x60; // byte, what sort of the kind
constexpr u32 kCityName = 0x04;     // byte

// 22 foreign cities; 0x42cf10 may write the dword +0xd4.
constexpr u32 kCities = 0x8fbac0, kCitySize = 0x23c, kCityCount = 22, kCityState = 0xd4;

} // namespace

// 0x46fba0. Marks: 0, 1 no city (0x46fba7). With one, the original jumps to 0x42cf10, whose eax is the answer.
int __thiscall EventCityAttitude(void *self)
{
    const u32 city = U(Function<MethodFn>(kEventCity)(self)); // 0x46fba0
    if (city == 0) {                                          // 0x46fba7
        Branch(0);
        return 2;
    }
    Branch(1);
    return Function<MethodFn>(kCityRelation)(Object(city)); // 0x46fbab
}

// 0x46fbc0. Marks: 0, 1 a state above 5 (0x46fbc8); 2 .. 5 the jump table's targets.
int __thiscall EventCityAttitudeClass(void *self)
{
    const u32 attitude = U(Function<MethodFn>(kEventCityAttitude)(self)); // 0x46fbc0
    if (attitude > 5) {                                                   // 0x46fbc8 (unsigned)
        Branch(0);
        return 0;
    }
    Branch(1);
    switch (attitude) { // 0x46fbca
    case 1:
    case 4: // 0x46fbd1
        Branch(2);
        return 2;
    case 2: // 0x46fbd7
        Branch(3);
        return 1;
    case 3:
    case 5: // 0x46fbdd
        Branch(4);
        return 3;
    default: // 0x46fbe3 (0)
        Branch(5);
        return 0;
    }
}

// 0x474500. The message is only written, never read. Marks: 0, 1 no city (0x47450b); 2, 3 no other event at +0x34
// (0x474554); 4, 5 +0x64 negative: +0x10 not written (0x47455d); 6, 7 +0x63 is 0 (0x474568); 8, 9 not a request of
// sort 7 (0x474592).
int __thiscall EventFillMessage(void *self, void *message)
{
    const u32 event = Address(self);
    const u32 to = Address(message);
    u32 city = U(Function<MethodFn>(kEventCity)(self)); // 0x474504
    if (city == 0) {                                    // 0x47450b
        Branch(0);
    }
    else {
        Branch(1);
        city = Byte(city + kCityName); // 0x47450f
    }
    SetWord(to + 0x06, static_cast<u16>(city)); // 0x474518
    SetWord(to + 0x12, static_cast<u16>(city)); // 0x47451c
    SetWord(to + 0x18, Word(event + 0x0c));     // 0x474520, 0x474524
    SetWord(to + 0x1a, Word(event + 0x04));     // 0x474528, 0x47452c
    SetByte(to + 0x1d, Byte(event + 0x36));     // 0x474530, 0x474533
    const u8 other = Byte(event + 0x6f);        // 0x474536
    SetByte(to + 0x1e, other);                  // 0x474539
    SetByte(to + 0x1f, other);                  // 0x47453c
    SetWord(to + 0x28, Word(event));            // 0x47453f, 0x474544
    const s32 number = static_cast<s16>(Word(event + 0x34));           // 0x474548
    if (Function<MethodOneFn>(kEventByNumber)(self, number) == 0) {    // 0x47454d, 0x474554
        Branch(2);
    }
    else {
        Branch(3);
        const u16 amount = Word(event + 0x64);  // 0x474556
        if (static_cast<s16>(amount) < 0) {     // 0x47455d
            Branch(4);
        }
        else {
            Branch(5);
            SetWord(to + 0x10, amount); // 0x47455f
        }
        const u8 name = Byte(event + 0x63); // 0x474563
        if (name == 0) {                    // 0x474568
            Branch(6);
        }
        else {
            Branch(7);
            SetWord(to + 0x12, name); // 0x47456f
        }
        SetWord(to + 0x18, Word(event + 0x68)); // 0x474573, 0x474577
        SetWord(to + 0x1a, Word(event + 0x66)); // 0x47457b, 0x47457f
        SetByte(to + 0x1d, Byte(event + 0x37)); // 0x474583, 0x474586
        const u32 kind7 = U(core::site::Function<MethodFn>(kEventIsRequestKind7Site)(self)); // 0x47458b
        if ((kind7 & 0xffu) == 0) {                                                          // 0x474592
            Branch(8);
        }
        else {
            Branch(9);
            SetByte(to + 0x1e, Byte(event + 0x36)); // 0x474594, 0x474597
        }
    }
    SetWord(to + 0x04, 0xffff);             // 0x47459a
    SetWord(to + 0x08, Word(event + 0x0c)); // 0x4745a0, 0x4745a4
    SetWord(to + 0x0a, Word(event + 0x04)); // 0x4745a8, 0x4745ac
    SetWord(to + 0x0c, Word(event + 0x2c)); // 0x4745b0, 0x4745b6
    const u32 months = U(Function<MethodFn>(kEventMonthsLeft)(self)); // 0x4745ba
    SetWord(to + 0x0e, static_cast<u16>(months));                     // 0x4745bf
    SetWord(to + 0x14, 0);                                            // 0x4745c3
    const u8 good = Byte(event + kEventGood);                         // 0x4745c9
    SetByte(to + 0x1c, good);                                         // 0x4745cc
    SetByte(to + 0x20, Byte(event + kEventGood));                     // 0x4745cf, 0x4745d2
    SetWord(to + 0x16, 0);                                            // 0x4745d5
    return S(WithAl(months, good));
}

// 0x475bf0. A walk through jump tables: first by the kind (+2) less 1, then for the kinds 1, 0x13 and 0x1f by +0x60,
// and for the requests (kind 1) by the city's attitude or its class. An attitude of 2 has no message for the sorts 1
// and 7. 0x46fbc0 answers only 0 .. 3, so the taken sides of the five checks of the class have no mark (0x475c37,
// 0x475ce3, 0x475d13, 0x475d43, 0x475d73); they still return -1. The answer of the first call is not used. Marks, in
// the order of the code below: two for each bounds check and each other conditional jump (the taken side first), one
// for each distinct target of a jump table; 0x475f63, the target for "no message", has its own in each table naming
// it.
int __thiscall EventMessageTitle(void *self)
{
    const u32 event = Address(self);
    Function<MethodFn>(kEventCity)(self);                                      // 0x475bf4
    const u32 attClass = U(Function<MethodFn>(kEventCityAttitudeClass)(self)); // 0x475bfb
    const u32 attitude = U(Function<MethodFn>(kEventCityAttitude)(self));      // 0x475c04
    const u32 index = static_cast<u32>(Byte(event + kEventKind)) - 1u;         // 0x475c0b
    if (index > 0x26) { // 0x475c12 (unsigned: also kind 0)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (index) { // 0x475c18
    case 0: { // 0x475c1f
        Branch(2);
        const u32 request = Byte(event + kEventSubkind); // 0x475c21
        if (request > 9) { // 0x475c27 (unsigned)
            Branch(3);
            return -1;
        }
        Branch(4);
        switch (request) { // 0x475c2d
        case 0: // 0x475c34
            Branch(5);
            if (attClass > 3) { // 0x475c37: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(6);
            switch (attClass) { // 0x475c3d
            case 0: // 0x475c44
                Branch(7);
                return 0x6a;
            case 1: // 0x475c4c
                Branch(8);
                return 0x75;
            case 2: // 0x475c54
                Branch(9);
                return 0x80;
            default: // 0x475c5c (3)
                Branch(10);
                return 0x8b;
            }
        case 1: // 0x475c64
            Branch(11);
            if (attitude > 4) { // 0x475c67 (unsigned)
                Branch(12);
                return -1;
            }
            Branch(13);
            switch (attitude) { // 0x475c6d
            case 0: // 0x475c74
                Branch(14);
                return 0x1e0;
            case 1: // 0x475c7c
                Branch(15);
                return 0x1f6;
            case 3: // 0x475c84
                Branch(16);
                return 0x222;
            case 4: // 0x475c8c
                Branch(17);
                return 0x20c;
            default: // 0x475f63
                Branch(18);
                return -1;
            }
        case 2: // 0x475cc4
            Branch(19);
            if (attitude == 0) { // 0x475cc7
                Branch(20);
                return 0x238;
            }
            Branch(21);
            if (attitude != 1) { // 0x475cca
                Branch(22);
                return -1;
            }
            Branch(23);
            return 0x24e;
        case 3: // 0x475ce0
            Branch(24);
            if (attClass > 3) { // 0x475ce3: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(25);
            switch (attClass) { // 0x475ce9
            case 0: // 0x475cf0
                Branch(26);
                return 0x11a;
            case 1: // 0x475cf8
                Branch(27);
                return 0x125;
            case 2: // 0x475d00
                Branch(28);
                return 0x130;
            default: // 0x475d08 (3)
                Branch(29);
                return 0x13b;
            }
        case 4: // 0x475d10
            Branch(30);
            if (attClass > 3) { // 0x475d13: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(31);
            switch (attClass) { // 0x475d19
            case 0: // 0x475d20
                Branch(32);
                return 0xc2;
            case 1: // 0x475d28
                Branch(33);
                return 0xcd;
            case 2: // 0x475d30
                Branch(34);
                return 0xd8;
            default: // 0x475d38 (3)
                Branch(35);
                return 0xe3;
            }
        case 5: // 0x475d40
            Branch(36);
            if (attClass > 3) { // 0x475d43: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(37);
            switch (attClass) { // 0x475d49
            case 0: // 0x475d50
                Branch(38);
                return 0x12;
            case 1: // 0x475d58
                Branch(39);
                return 0x1d;
            case 2: // 0x475d60
                Branch(40);
                return 0x28;
            default: // 0x475d68 (3)
                Branch(41);
                return 0x33;
            }
        case 6: // 0x475d70
            Branch(42);
            if (attClass > 3) { // 0x475d73: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(43);
            switch (attClass) { // 0x475d79
            case 0: // 0x475d80
                Branch(44);
                return 0x168;
            case 1: // 0x475d88
                Branch(45);
                return 0x173;
            case 2: // 0x475d90
                Branch(46);
                return 0x17e;
            default: // 0x475d98 (3)
                Branch(47);
                return 0x189;
            }
        case 7: // 0x475c94
            Branch(48);
            if (attitude > 4) { // 0x475c97 (unsigned)
                Branch(49);
                return -1;
            }
            Branch(50);
            switch (attitude) { // 0x475c9d
            case 0: // 0x475ca4
                Branch(51);
                return 0x886;
            case 1: // 0x475cac
                Branch(52);
                return 0x89c;
            case 3: // 0x475cb4
                Branch(53);
                return 0x8c8;
            case 4: // 0x475cbc
                Branch(54);
                return 0x8b2;
            default: // 0x475f63
                Branch(55);
                return -1;
            }
        default: // 0x475f63
            Branch(56);
            return -1;
        }
    }
    case 1: // 0x475da0
        Branch(57);
        return 0x2db;
    case 7: // 0x475da8
        Branch(58);
        return 0x339;
    case 8: // 0x475db0
        Branch(59);
        return 0x341;
    case 0xc: // 0x475dc8
        Branch(60);
        return 0x309;
    case 0xd: // 0x475dd0
        Branch(61);
        return 0x311;
    case 0xe: // 0x475dd8
        Branch(62);
        return 0x329;
    case 0xf: // 0x475de0
        Branch(63);
        return 0x331;
    case 0x10: // 0x475de8
        Branch(64);
        return 0x388;
    case 0x11: // 0x475df0
        Branch(65);
        return 0x38e;
    case 0x12: { // 0x475df8
        Branch(66);
        const u32 type = Byte(event + kEventSubkind); // 0x475dfa
        if (type > 0x16) { // 0x475e00 (unsigned)
            Branch(67);
            return -1;
        }
        Branch(68);
        switch (type) { // 0x475e06
        case 0: // 0x475e0d
            Branch(69);
            return 0x2ec;
        case 1: // 0x475e15
            Branch(70);
            return 0x2f2;
        case 2: // 0x475e1d
            Branch(71);
            return 0x2f9;
        case 3: // 0x475e25
            Branch(72);
            return 0x301;
        case 4: // 0x475e2d
            Branch(73);
            return 0x348;
        case 5: // 0x475e35
            Branch(74);
            return 0x34e;
        case 6: // 0x475e3d
            Branch(75);
            return 0x354;
        case 7: // 0x475e45
            Branch(76);
            return 0x35a;
        case 8: // 0x475e4d
            Branch(77);
            return 0x3e2;
        case 9: // 0x475e55
            Branch(78);
            return 0x3a0;
        case 0xa:
        case 0xc: // 0x475e65
            Branch(79);
            return 0x3a6;
        case 0xb: // 0x475e5d
            Branch(80);
            return 0x3ac;
        case 0xd: // 0x475e6d
            Branch(81);
            return core::site::Function<NumberFn>(kEventMessageBase3Site)(Byte(event + kEventGood)); // 0x475e73
        case 0xe: // 0x475e7e
            Branch(82);
            return 0x369;
        case 0xf: // 0x475e86
            Branch(83);
            return 0x371;
        case 0x10: // 0x475e8e
            Branch(84);
            return 0x379;
        case 0x11: // 0x475e96
            Branch(85);
            return 0x381;
        case 0x16: // 0x475e9e
            Branch(86);
            return core::site::Function<NumberFn>(kEventMessageBase15Site)(Byte(event + kEventGood)); // 0x475ea4
        default: // 0x475f63
            Branch(87);
            return -1;
        }
    }
    case 0x13: // 0x475eaf
        Branch(88);
        if (Byte(event + kEventSubkind) != 0) { // 0x475eb4
            Branch(89);
            return -1;
        }
        Branch(90);
        return 0x43d;
    case 0x14: // 0x475db8
        Branch(91);
        return 0x319;
    case 0x15: // 0x475dc0
        Branch(92);
        return 0x321;
    case 0x16: // 0x475ec2
        Branch(93);
        return 0x268;
    case 0x1c: // 0x475eca
        Branch(94);
        return 0x2a4;
    case 0x1d: // 0x475ed2
        Branch(95);
        return 0x1ca;
    case 0x1e: { // 0x475eda
        Branch(96);
        const u32 number = Byte(event + kEventSubkind); // 0x475edc
        if (number > 9) { // 0x475ee2 (unsigned)
            Branch(97);
            return -1;
        }
        Branch(98);
        switch (number) { // 0x475ee4
        case 0: // 0x475eeb
            Branch(99);
            return 0x400;
        case 1: // 0x475ef3
            Branch(100);
            return 0x406;
        case 2: // 0x475efb
            Branch(101);
            return 0x40c;
        case 3: // 0x475f03
            Branch(102);
            return 0x412;
        case 4: // 0x475f0b
            Branch(103);
            return 0x418;
        case 5: // 0x475f13
            Branch(104);
            return 0x41e;
        case 6: // 0x475f1b
            Branch(105);
            return 0x424;
        case 7: // 0x475f23
            Branch(106);
            return 0x42a;
        case 8: // 0x475f2b
            Branch(107);
            return 0x430;
        default: // 0x475f33 (9)
            Branch(108);
            return 0x436;
        }
    }
    case 0x1f: // 0x475f3b
        Branch(109);
        return 0x286;
    case 0x20: // 0x475f43
        Branch(110);
        return 0x3f4;
    case 0x21: // 0x475f4b
        Branch(111);
        return 0x45e;
    case 0x22: // 0x475f53
        Branch(112);
        return 0x4b2;
    case 0x23: // 0x475f5b
        Branch(113);
        return 0x4b8;
    default: // 0x475f63
        Branch(114);
        return -1;
    }
}

// 0x476400. The same walk with other numbers; only the kinds 1, 2, 0x17, 0x1d and 0x1e have one. The four checks of the
// class (0x476447, 0x4764f3, 0x476523, 0x47654f) are never taken, as in 0x475bf0. Marks as there.
int __thiscall EventMessageFirst(void *self)
{
    const u32 event = Address(self);
    Function<MethodFn>(kEventCity)(self);                                      // 0x476404
    const u32 attClass = U(Function<MethodFn>(kEventCityAttitudeClass)(self)); // 0x47640b
    const u32 attitude = U(Function<MethodFn>(kEventCityAttitude)(self));      // 0x476414
    const u32 index = static_cast<u32>(Byte(event + kEventKind)) - 1u;         // 0x47641b
    if (index > 0x26) { // 0x476422 (unsigned: also kind 0)
        Branch(0);
        return -1;
    }
    Branch(1);
    switch (index) { // 0x476428
    case 0: { // 0x47642f
        Branch(2);
        const u32 request = Byte(event + kEventSubkind); // 0x476431
        if (request > 9) { // 0x476437 (unsigned)
            Branch(3);
            return -1;
        }
        Branch(4);
        switch (request) { // 0x47643d
        case 0: // 0x476444
            Branch(5);
            if (attClass > 3) { // 0x476447: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(6);
            switch (attClass) { // 0x47644d
            case 0: // 0x476454
                Branch(7);
                return 0x67;
            case 1: // 0x47645c
                Branch(8);
                return 0x72;
            case 2: // 0x476464
                Branch(9);
                return 0x7d;
            default: // 0x47646c (3)
                Branch(10);
                return 0x88;
            }
        case 1: // 0x476474
            Branch(11);
            if (attitude > 4) { // 0x476477 (unsigned)
                Branch(12);
                return -1;
            }
            Branch(13);
            switch (attitude) { // 0x47647d
            case 0: // 0x476484
                Branch(14);
                return 0x1dc;
            case 1: // 0x47648c
                Branch(15);
                return 0x1f2;
            case 3: // 0x476494
                Branch(16);
                return 0x21e;
            case 4: // 0x47649c
                Branch(17);
                return 0x208;
            default: // 0x476598
                Branch(18);
                return -1;
            }
        case 2: // 0x4764d4
            Branch(19);
            if (attitude == 0) { // 0x4764d7
                Branch(20);
                return 0x234;
            }
            Branch(21);
            if (attitude != 1) { // 0x4764da
                Branch(22);
                return -1;
            }
            Branch(23);
            return 0x24a;
        case 3: // 0x4764f0
            Branch(24);
            if (attClass > 3) { // 0x4764f3: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(25);
            switch (attClass) { // 0x4764f9
            case 0: // 0x476500
                Branch(26);
                return 0x117;
            case 1: // 0x476508
                Branch(27);
                return 0x122;
            case 2: // 0x476510
                Branch(28);
                return 0x12d;
            default: // 0x476518 (3)
                Branch(29);
                return 0x138;
            }
        case 4: // 0x476520
            Branch(30);
            if (attClass > 3) { // 0x476523: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(31);
            switch (attClass) { // 0x476525
            case 0: // 0x47652c
                Branch(32);
                return 0xbf;
            case 1: // 0x476534
                Branch(33);
                return 0xca;
            case 2: // 0x47653c
                Branch(34);
                return 0xd5;
            default: // 0x476544 (3)
                Branch(35);
                return 0xe0;
            }
        case 5: // 0x47654c
            Branch(36);
            if (attClass > 3) { // 0x47654f: never taken (the class is 0 .. 3), so that side has no mark
                return -1;
            }
            Branch(37);
            switch (attClass) { // 0x476551
            case 0: // 0x476558
                Branch(38);
                return 0xf;
            case 1: // 0x476560
                Branch(39);
                return 0x1a;
            case 2: // 0x476568
                Branch(40);
                return 0x25;
            default: // 0x476570 (3)
                Branch(41);
                return 0x30;
            }
        case 7: // 0x4764a4
            Branch(42);
            if (attitude > 4) { // 0x4764a7 (unsigned)
                Branch(43);
                return -1;
            }
            Branch(44);
            switch (attitude) { // 0x4764ad
            case 0: // 0x4764b4
                Branch(45);
                return 0x882;
            case 1: // 0x4764bc
                Branch(46);
                return 0x898;
            case 3: // 0x4764c4
                Branch(47);
                return 0x8c4;
            case 4: // 0x4764cc
                Branch(48);
                return 0x8ae;
            default: // 0x476598
                Branch(49);
                return -1;
            }
        default: // 0x476598
            Branch(50);
            return -1;
        }
    }
    case 1: // 0x476578
        Branch(51);
        return 0x2da;
    case 0x16: // 0x476580
        Branch(52);
        return 0x265;
    case 0x1c: // 0x476588
        Branch(53);
        return 0x2a1;
    case 0x1d: // 0x476590
        Branch(54);
        return 0x1c7;
    default: // 0x476598
        Branch(55);
        return -1;
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::StatefulBuffers;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

const core::site::Site kEventIsRequestKind7Site{"event_is_request_kind7", 0x469420,
                                                {0x8a, 0x51, 0x02, 0xb0, 0x01, 0x3a, 0xd0, 0x75}};
const core::site::Site kEventMessageBase3Site{"event_message_base_plus3", 0x4735c0,
                                              {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xe6, 0xfe}};
const core::site::Site kEventMessageBase15Site{"event_message_base_plus15", 0x4735e0,
                                               {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xc6, 0xfe}};

namespace {

// None of the four writes anything itself; 0x42cf10 may set the state of a city.
const Region kStateWrites[] = {{kCities + kCityState, 4, kCitySize, kCityCount}};

const Callee kAttitudeCallees[] = {Ours(kEventCity), Ours(kCityRelation)};
const Callee kClassCallees[] = {Ours(kEventCityAttitude)};
const Callee kFillCallees[] = {Ours(kEventCity), Ours(kEventByNumber), Twice(kEventIsRequestKind7Site),
                               Ours(kEventMonthsLeft)};
const Callee kTitleCallees[] = {Ours(kEventCity), Ours(kEventCityAttitudeClass), Ours(kEventCityAttitude),
                                Twice(kEventMessageBase3Site), Twice(kEventMessageBase15Site)};
const Callee kFirstCallees[] = {Ours(kEventCity), Ours(kEventCityAttitudeClass), Ours(kEventCityAttitude)};

} // namespace

const Replaced kEventCityAttitude{"event_attitude", 0x46fba0, {0xe8, 0xbb, 0xe5, 0xff, 0xff, 0x85, 0xc0, 0x74},
                                  Thiscall(0), Stateful(&EventCityAttitude, kStateWrites), Calls(kAttitudeCallees),
                                  Branches(2)};
const Replaced kEventCityAttitudeClass{"event_att_class", 0x46fbc0, {0xe8, 0xdb, 0xff, 0xff, 0xff, 0x83, 0xf8, 0x05},
                                       Thiscall(0), Stateful(&EventCityAttitudeClass, kStateWrites),
                                       Calls(kClassCallees), Branches(6)};
// The message is on the caller's stack: no fixed memory written.
const Replaced kEventFillMessage{"event_fill_msg", 0x474500, {0x56, 0x57, 0x8b, 0xf9, 0xe8, 0x57, 0x9c, 0xff},
                                 Thiscall(1), StatefulBuffers(&EventFillMessage), Calls(kFillCallees), Branches(10)};
const Replaced kEventMessageTitle{"event_msg_title", 0x475bf0, {0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x67, 0x85, 0xff},
                                  Thiscall(0), Stateful(&EventMessageTitle, kStateWrites), Calls(kTitleCallees),
                                  Branches(115)};
const Replaced kEventMessageFirst{"event_msg_first", 0x476400, {0x56, 0x57, 0x8b, 0xf1, 0xe8, 0x57, 0x7d, 0xff},
                                  Thiscall(0), Stateful(&EventMessageFirst, kStateWrites), Calls(kFirstCallees),
                                  Branches(56)};

} // namespace zeus::reimpl
