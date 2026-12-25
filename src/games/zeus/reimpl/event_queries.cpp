// Small queries of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) about
// the adventure's events, the foreign cities, the goals and the world map's routes, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here, and each distinct target of a jump table one mark; the comment at each mark gives the
// original's address. A loop whose count is fixed and whose test is at its bottom has no marks of its own for "not
// entered" and "entered": the original has no jump that skips it. A side the original's own code cannot reach has no
// mark; the comment there says why.
//
// self is the address the game gives in ecx, read as it is (AtFixed). The original's
// arithmetic on addresses and numbers is kept in 32 bits (a number outside an array reads what the original reads).
// eax is returned as the original leaves it, all 32 bits, but for the functions registered with a mask: on one or more
// of their ways (0x469440 and 0x47f910: on every one) the original sets only al, and the rest of eax is what the caller
// had there. On their other ways the rest is a value the original worked with, which is not reproduced either: the
// mask leaves it out of the comparison, and no caller reads it. ecx, edx and the flags are not reproduced. The functions of ours are called through their addresses in the game.
#include "games/zeus/reimpl/event_queries.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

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

// Everything here lies in memory that stays where it is (the events, the cities, their lists), at an address the game
// computed from a number it did not check, or handed over as a pointer: used as it is, never moved (core/hook/site.h
// AtFixed); only the company's record is in a table
// that moves.
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
s32 MovedSignedWord(u32 address)
{
    return static_cast<s16>(*At<volatile u16>(address));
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
// The original's division by a constant: the product's high half shifted right (arithmetically), plus its sign bit.
s32 DivideBy(s32 dividend, s32 factor, int shift)
{
    const s32 high = MulHigh(factor, dividend) >> shift;
    return S(U(high) + (U(high) >> 31));
}

constexpr DWORD kEventCount = 0x9173f0;   // dword: how many events are in use
constexpr DWORD kEvents = 0x9173f4;       // 124 bytes each
constexpr u32 kEventSize = 124;
constexpr s32 kSpecialEvent = 0x8c;       // found whatever the number of events in use
constexpr DWORD kSpecialRecord = 0x91b7c4; // its address: the list's event 0x8c, 0x43d4 after the list's own
constexpr DWORD kEventKinds = 0x632710;   // two flags and more by kind, 20 bytes each
constexpr DWORD kFilterFirst = 0x632708;  // dword: the first event the filter lets through
constexpr DWORD kFilterInvasions = 0x91bcb4; // byte: only events of kind 2 (else only the others)
constexpr DWORD kDueAnswer = 0x91bcbb;    // byte: the answer for an event with flag 0x20000
constexpr DWORD kFirstYear = 0x902928;    // word: the adventure's first year
constexpr DWORD kYear = 0x91ec04;         // dword
constexpr DWORD kMonth = 0x91ec08;        // dword
constexpr DWORD kCities = 0x8fbac0;
constexpr u32 kCitySize = 572;
constexpr DWORD kMapObjects = 0x8febe8;
constexpr u32 kMapObjectSize = 72;
constexpr u32 kCompanyEvent = 0x78; // word of a company's record (the army table)

using SelfFn = int(__thiscall *)(void *self);
using SelfOneFn = int(__thiscall *)(void *self, int a);

// The event's year: the adventure's first one and the event's years after it, in 32 bits.
u32 EventYear(u32 event)
{
    return U(SignedWord(event + 0x14)) + U(SignedWord(kFirstYear));
}

} // namespace

// 0x468140, 0x4681b0. The kind's byte is extended with zeros; the flag replaces the low byte of five times the kind.
int __thiscall EventKindFlagA(void *self)
{
    const u32 row = static_cast<u32>(Byte(Address(self) + 2)) * 5u;
    return S(WithAl(row, Byte(row * 4u + kEventKinds)));
}
int __thiscall EventKindFlagB(void *self)
{
    const u32 row = static_cast<u32>(Byte(Address(self) + 2)) * 5u;
    return S(WithAl(row, Byte(row * 4u + kEventKinds + 1)));
}

// 0x4681c0.
int __thiscall EventKindHasCity(void *self)
{
    const int a = Function<SelfFn>(kEventKindFlagA)(self); // 0x4681c3
    if (!Al(a)) { // 0x4681ca
        Branch(0);
        return S(WithAl(U(a), 0));
    }
    Branch(1);
    return Al(Function<SelfFn>(kEventKindFlagB)(self)) ? 0 : 1; // 0x4681ce: no jump
}

// 0x469440.
int __thiscall EventRequestOpen(void *self)
{
    const u32 event = Address(self);
    if (Byte(event + 2) != 1) { // 0x469444
        Branch(0);
        return 0;
    }
    Branch(1);
    const u8 state = Byte(event + 0x60);
    if (state == 0) { // 0x46944b (unsigned, not above 0)
        Branch(2);
        return 0;
    }
    Branch(3);
    if (state <= 2) { // 0x46944f (unsigned)
        Branch(4);
        return 1;
    }
    Branch(5);
    if (state != 7) { // 0x469453
        Branch(6);
        return 0;
    }
    Branch(7);
    return 1;
}

// 0x4694a0.
int __thiscall EventIsOtherLive(void *self, int number)
{
    const u32 other = U(Function<SelfOneFn>(kEventByNumber)(self, number)); // 0x4694a9
    if (other == 0) { // 0x4694b0
        Branch(0);
        return 0;
    }
    Branch(1);
    if ((Byte(other + 0x28) & 1) == 0) { // 0x4694bd
        Branch(2);
        return S(WithAl(other, 0));
    }
    Branch(3);
    const s32 own = SignedWord(Address(self)); // 0x4694c6
    return S(WithAl(U(own), number != own));
}

// 0x46d900.
int __thiscall EventByNumber(void *, int number)
{
    if (number == kSpecialEvent) { // 0x46d909
        Branch(0);
        return S(kSpecialRecord);
    }
    Branch(1);
    if (number < 0) { // 0x46d915
        Branch(2);
        return 0;
    }
    Branch(3);
    if (number >= S(Dword(kEventCount))) { // 0x46d91d
        Branch(4);
        return 0;
    }
    Branch(5);
    return S(U(number) * kEventSize + kEvents);
}

// 0x46dd90. The record is found from this, the list's address, by the same rules as 0x46d900.
int __thiscall EventPassesFilter(void *self, int number)
{
    const u32 list = Address(self);
    const s32 first = S(Dword(kFilterFirst));
    if (first < 0) { // 0x46dd98
        Branch(0);
        return 0;
    }
    Branch(1);
    if (first > number) { // 0x46dda5
        Branch(2);
        return 0;
    }
    Branch(3);
    u32 event;
    if (number == kSpecialEvent) { // 0x46ddb1
        Branch(4);
        event = list + (kSpecialRecord - kEventCount);
    }
    else {
        Branch(5);
        if (number < 0) { // 0x46ddbd: the filter's first is 0 or more and not above the number, so it is not below 0;
                          // no mark on that side
            return 0;
        }
        Branch(12);
        if (number >= S(Dword(list))) { // 0x46ddc1
            Branch(6);
            return 0;
        }
        Branch(7);
        event = U(number) * kEventSize + list + 4;
    }
    if (event == 0) { // 0x46ddd0: only a number so large that the address wraps around to 0
        Branch(8);
        return 0;
    }
    Branch(9);
    const u8 kind = Byte(event + 2);
    const u8 invasions = Byte(kFilterInvasions);
    if (kind == 2) { // 0x46dde2
        Branch(10);
        return invasions != 0;
    }
    Branch(11);
    return invasions == 0;
}

// 0x46e160.
int __thiscall EventCity(void *self)
{
    const u32 event = Address(self);
    s32 city;
    if (Byte(event + 2) == 2) { // 0x46e167
        Branch(0);
        city = SignedWord(event + 0x58);
    }
    else {
        Branch(1);
        if (!Al(Function<SelfFn>(kEventKindHasCity)(self))) { // 0x46e178
            Branch(2);
            return 0;
        }
        Branch(3);
        city = SignedWord(event + 0x1c);
    }
    if (city < 0) { // 0x46e180
        Branch(4);
        return 0;
    }
    Branch(5);
    if (city >= 0x16) { // 0x46e185
        Branch(6);
        return 0;
    }
    Branch(7);
    return S(U(city) * kCitySize + kCities);
}

// 0x471f00.
int __thiscall EventDueThisMonth(void *self, int anyState)
{
    const u32 event = Address(self);
    const u32 flags = Dword(event + 0x28);
    if ((flags & 0x20000) != 0) { // 0x471f0b
        Branch(0);
        return S(WithAl(flags, Byte(kDueAnswer)));
    }
    Branch(1);
    if (static_cast<u8>(anyState) != 0) { // 0x471f1b: the argument's low byte
        Branch(2);
    }
    else {
        Branch(3);
        if ((flags & 0x20005) != 0) { // 0x471f22
            Branch(4);
            return S(WithAl(flags, 0));
        }
        Branch(5);
    }
    const u32 year = EventYear(event);
    if (Dword(kYear) != year) { // 0x471f3e
        Branch(6);
        return S(WithAl(year, 0));
    }
    Branch(7);
    return Dword(kMonth) == Byte(event + 3); // 0x471f52: the rest of eax is 0, a byte was extended
}

// 0x471f60.
int __thiscall EventNotYetDue(void *self)
{
    const u32 event = Address(self);
    const u32 year = EventYear(event);
    const s32 now = S(Dword(kYear));
    if (now < S(year)) { // 0x471f75
        Branch(0);
        return S(WithAl(year, 1));
    }
    Branch(1);
    if (now > S(year)) { // 0x471f7a
        Branch(2);
        return S(WithAl(year, 0));
    }
    Branch(3);
    return S(Dword(kMonth)) < static_cast<s32>(Byte(event + 3)); // 0x471f8c
}

// 0x471f90.
int __thiscall EventUnderWay(void *self)
{
    const u32 event = Address(self);
    if ((Dword(event + 0x28) & 0x20001) != 0) { // 0x471f9a
        Branch(0);
        return 0;
    }
    Branch(1);
    if (Al(Function<SelfFn>(kEventNotYetDue)(self))) { // 0x471fa9
        Branch(2);
        return 0;
    }
    Branch(3);
    if ((Dword(event + 0x28) & 4) != 0) { // 0x471fb7
        Branch(4);
        return 0;
    }
    Branch(5);
    const u32 years = Dword(kYear) - U(SignedWord(event + 0x14)) - U(SignedWord(kFirstYear)); // 0x471fbd .. 0x471fd4
    const u32 months = years * 12u - Byte(event + 3) + Dword(kMonth);
    return S(months) <= SignedWord(event + 0x2c); // 0x471fed
}

// 0x472000.
int __thiscall EventMonthsLeft(void *self)
{
    const u32 event = Address(self);
    const u32 years = EventYear(event) - Dword(kYear);
    return S(U(SignedWord(event + 0x2c)) + years * 12u + Byte(event + 3) - Dword(kMonth));
}

// 0x4757b0.
int __thiscall EventOfMessage(void *self, int message)
{
    const u32 list = Address(self);
    const s32 number = SignedWord(U(message) + 0x28);
    if (number == kSpecialEvent) { // 0x4757bd
        Branch(0);
        return S(list + (kSpecialRecord - kEventCount));
    }
    Branch(1);
    if (number < 0) { // 0x4757ca
        Branch(2);
        return 0;
    }
    Branch(3);
    if (number >= S(Dword(list))) { // 0x4757ce
        Branch(4);
        return 0;
    }
    Branch(5);
    return S(U(number) * kEventSize + list + 4);
}

// 0x47f630. Each of the four targets of the table at 0x47f690 (through the bytes at 0x47f6a0) has a mark.
int __thiscall EventHasProgress(void *self)
{
    const u32 event = Address(self);
    const u32 index = static_cast<u32>(Byte(event + 2)) - 1u;
    if (index > 0x1du) { // 0x47f639 (unsigned)
        Branch(0);
        return S(WithAl(index, 0));
    }
    Branch(1);
    switch (index) { // 0x47f643
    case 0:
    case 0x1d: {
        Branch(2); // 0x47f64a
        if (Byte(event + 0x32) == 0) { // 0x47f64f
            Branch(6);
            return 0;
        }
        Branch(7);
        if ((Dword(event + 0x28) & 0x40) != 0) { // 0x47f65e
            Branch(8);
            return 1;
        }
        Branch(9);
        if (SignedWord(event + 0x2e) <= SignedWord(event + 0x2c)) { // 0x47f668
            Branch(10);
            return 1;
        }
        Branch(11);
        if (SignedWord(event + 0x30) != 1) { // 0x47f66e
            Branch(12);
            return 0;
        }
        Branch(13);
        return 1;
    }
    case 3:
        Branch(3); // 0x47f671
        if (SignedWord(event + 0x30) != 0xa) { // 0x47f676
            Branch(14);
            return Byte(event + 0x32) != 0;
        }
        Branch(15);
        return 1;
    case 0x19:
        Branch(4); // 0x47f684
        return SignedWord(event + 0x30) != 0;
    default:
        Branch(5); // 0x47f68d
        return 0;
    }
}

// 0x47f910.
int __thiscall EventIsHelpRequest(void *self)
{
    const u32 event = Address(self);
    if (Byte(event + 2) != 1) { // 0x47f917
        Branch(0);
        return 0;
    }
    Branch(1);
    if (SignedWord(event + 4) != 0x18) { // 0x47f91e
        Branch(2);
        return 0;
    }
    Branch(3);
    if (Byte(event + 0x60) == 9) { // 0x47f924
        Branch(4);
        return 1;
    }
    Branch(5);
    return 0;
}

// 0x466e30.
int __thiscall EventAmount(void *self, int good)
{
    const u32 event = Address(self);
    if (good == 0x17) { // 0x466e37
        Branch(0);
        return SignedWord(event + 0xc);
    }
    Branch(1);
    if (good == 0x18) { // 0x466e3c
        Branch(2);
        return SignedWord(event + 0xc);
    }
    Branch(3);
    const u32 amount = U(SignedWord(event + 0xc)) * 25u;
    if (good == 0x13) { // 0x466e4b
        Branch(4);
        return S(amount << 4);
    }
    Branch(5);
    return S(amount << 2);
}

// 0x4e2a60. 0x4e2aa2, a test of the event's address for 0, has no mark on its taken side: the number is a word and
// the address 0x9173f4 + 124 times it, or 0x91b7c4; neither can be 0.
int __cdecl CompanyEventCity(int company)
{
    if (company == 0) { // 0x4e2a66
        Branch(0);
        return -1;
    }
    Branch(1);
    const s32 number = MovedSignedWord(U(company) * kArmyTable.size + kArmyTable + kCompanyEvent);
    u32 event;
    if (number == kSpecialEvent) { // 0x4e2a7d
        Branch(2);
        event = kSpecialRecord;
    }
    else {
        Branch(3);
        if (number < 0) { // 0x4e2a88
            Branch(4);
            return -1;
        }
        Branch(5);
        if (number >= S(Dword(kEventCount))) { // 0x4e2a90
            Branch(6);
            return -1;
        }
        Branch(7);
        event = U(number) * kEventSize + kEvents;
    }
    Branch(10); // 0x4e2aa2, not taken
    const u32 city = U(Function<SelfFn>(kEventCity)(Object(event))); // 0x4e2aa4
    if (city == 0) { // 0x4e2aab
        Branch(8);
        return -1;
    }
    Branch(9);
    return Byte(city + 4);
}

// 0x42c9b0.
int __thiscall CityGoodsFlag(void *self, int good)
{
    return S(WithAl(U(good), Byte(U(good) + Address(self) + 0x60) != 0)); // above 0, unsigned: no jump
}

// 0x42c9c0.
int __thiscall CityRecordOpen(void *self)
{
    const u32 city = Address(self);
    const u8 kind = Byte(city + 2);
    if (kind == 5) { // 0x42c9c5
        Branch(0);
        return 0;
    }
    Branch(1);
    if (kind == 6) { // 0x42c9c9
        Branch(2);
        return 0;
    }
    Branch(3);
    if (kind == 0) { // 0x42c9cd
        Branch(4);
        return 0;
    }
    Branch(5);
    if (Dword(city + 0x170) == 0) { // 0x42c9d7
        Branch(6);
        return 0;
    }
    Branch(7);
    if ((Byte(city + 0x174) & 4) != 0) { // 0x42c9e0
        Branch(8);
        return 0;
    }
    Branch(9);
    return Dword(city + 0xd4) != 1; // 0x42c9e9
}

// 0x42c9f0.
int __thiscall CityRecordIsActive(void *self)
{
    if (!Al(Function<SelfFn>(kCityRecordOpen)(self))) { // 0x42c9fa
        Branch(0);
        return 0;
    }
    Branch(1);
    return Byte(Address(self) + 5) != 0;
}

// 0x42cae0.
int __thiscall CityRecordVisible(void *self)
{
    const u32 city = Address(self);
    const u8 kind = Byte(city + 2);
    if (kind == 4) { // 0x42cae5
        Branch(0);
        return 0;
    }
    Branch(1);
    if (kind == 5) { // 0x42cae9
        Branch(2);
        return 0;
    }
    Branch(3);
    if (kind == 6) { // 0x42caed
        Branch(4);
        return 0;
    }
    Branch(5);
    if (Dword(city + 0x170) == 0) { // 0x42caf7
        Branch(6);
        return 0;
    }
    Branch(7);
    return (Byte(city + 0x174) & 4) == 0; // 0x42caf9 .. 0x42cb04
}

// 0x42cb10.
int __thiscall CityVisibleOrActive(void *self)
{
    if (Al(Function<SelfFn>(kCityRecordVisible)(self))) { // 0x42cb1a
        Branch(0);
        return 1;
    }
    Branch(1);
    if (Al(Function<SelfFn>(kCityRecordIsActive)(self))) { // 0x42cb25
        Branch(2);
        return 1;
    }
    Branch(3);
    return 0;
}

// 0x42d9c0, 0x42d9d0, 0x42da10.
int __thiscall CityStrength(void *self)
{
    return S(Dword(Address(self) + 0x1e8));
}
int __thiscall CityStrengthThreeFifths(void *self)
{
    return DivideBy(S(Dword(Address(self) + 0x1e8) * 3u), 0x66666667, 1);
}
int __thiscall CityThreeSum(void *self)
{
    const u32 city = Address(self);
    return S(Dword(city + 0x1f4) + Dword(city + 0x1f0) + Dword(city + 0x1ec));
}

// 0x42e270 and 0x42e2a0: four bytes, each compared as a number of 0 .. 255 with the whole argument. The loop's count
// is fixed and its test at its bottom (0x42e288, 0x42e2b8). Marks 0, 1: the byte is the good or not; 2, 3: the loop
// goes on or ends.
namespace {

int CityListHas(u32 bytes, int good)
{
    for (int i = 0;;) {
        if (static_cast<s32>(Byte(bytes + U(i))) == good) { // 0x42e282, 0x42e2b2
            Branch(0);
            return 1; // al of a count below 4
        }
        Branch(1);
        ++i;
        if (i < 4) {
            Branch(2);
            continue;
        }
        Branch(3);
        return 0;
    }
}

} // namespace

int __thiscall CityListBcHas(void *self, int good)
{
    return CityListHas(Address(self) + 0xbc, good);
}
int __thiscall CityListC4Has(void *self, int good)
{
    return CityListHas(Address(self) + 0xc4, good);
}

// 0x460b40.
int __cdecl MapCityListA8Has(int object, int value)
{
    const u32 city = U(Function<SelfFn>(kMapObjectCity)(Object(U(object) * kMapObjectSize + kMapObjects))); // 0x460b4f
    if (city == 0) { // 0x460b56
        Branch(0);
        return 0;
    }
    Branch(1);
    for (int i = 0;;) { // 14 bytes, the test at the bottom (0x460b6f)
        if (static_cast<s32>(Byte(city + U(i) + 0xa8)) == value) { // 0x460b69
            Branch(2);
            return 1;
        }
        Branch(3);
        ++i;
        if (i < 0xe) {
            Branch(4);
            continue;
        }
        Branch(5);
        return 0;
    }
}

// 0x460b80.
int __cdecl MapCityListBcHas(int object, int good)
{
    const u32 city = U(Function<SelfFn>(kMapObjectCity)(Object(U(object) * kMapObjectSize + kMapObjects))); // 0x460b8e
    if (city == 0) { // 0x460b95
        Branch(0);
        return 0;
    }
    Branch(1);
    return Al(Function<SelfOneFn>(kCityListBcHas)(Object(city), good)); // 0x460b9f: no jump
}

// 0x460bb0.
int __cdecl MapCityListC4Has(int object, int good)
{
    const u32 city = U(Function<SelfFn>(kMapObjectCity)(Object(U(object) * kMapObjectSize + kMapObjects))); // 0x460bbe
    if (city == 0) { // 0x460bc5
        Branch(0);
        return 0;
    }
    Branch(1);
    return Al(Function<SelfOneFn>(kCityListC4Has)(Object(city), good)); // 0x460bcf
}

// 0x4621b0.
int __thiscall MapObjectCity(void *self)
{
    const u32 object = Address(self);
    if (Byte(object) != 1) { // 0x4621b3
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 city = Byte(object + 0x18);
    if (city >= 0x16u) { // 0x4621ba (unsigned)
        Branch(2);
        return 0;
    }
    Branch(3);
    return S(city * kCitySize + kCities);
}

// 0x526e50.
int __thiscall GoalEventStateIs10(void *self)
{
    const s32 number = S(Dword(Address(self)));
    u32 event;
    if (number == kSpecialEvent) { // 0x526e57
        Branch(0);
        event = kSpecialRecord;
    }
    else {
        Branch(1);
        if (number < 0) { // 0x526e62
            Branch(2);
            return S(WithAl(U(number), 0));
        }
        Branch(3);
        if (number >= S(Dword(kEventCount))) { // 0x526e6a
            Branch(4);
            return S(WithAl(U(number), 0));
        }
        Branch(5);
        event = U(number) * kEventSize + kEvents;
    }
    if (event == 0) { // 0x526e7c: only a number so large that the address wraps around to 0
        Branch(6);
        return 0;
    }
    Branch(7);
    return S(WithAl(event, SignedWord(event + 0x30) == 0xa)); // 0x526e86
}

// 0x526ed0. 0x526eec, a test of the city's address for 0, has no mark on its not taken side: the number is 0 .. 21 and
// the address 0x8fbac0 + 572 times it.
int __thiscall GoalCityStateIs2(void *self)
{
    const s32 number = S(Dword(Address(self)));
    if (number < 0) { // 0x526ed4
        Branch(0);
        return S(WithAl(U(number), 1));
    }
    Branch(1);
    if (number >= 0x16) { // 0x526ed9
        Branch(2);
        return S(WithAl(U(number), 1));
    }
    Branch(3);
    const u32 city = U(number) * kCitySize + kCities;
    Branch(4); // 0x526eec, taken
    return S(WithAl(city, Dword(city + 0xd4) == 2)); // 0x526ef8
}

// 0x4625a0.
int __thiscall RouteTravelTime(void *self)
{
    const u32 route = Address(self);
    const s32 time = DivideBy(S(Dword(route + 0x134) * static_cast<u32>(Byte(route))), 0x51eb851f, 6);
    if (time >= 2) { // 0x4625c3
        Branch(0);
        return time;
    }
    Branch(1);
    return 2;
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

const Callee kHasCityCallees[] = {Ours(kEventKindFlagA), Ours(kEventKindFlagB)};
const Callee kOtherLiveCallees[] = {Ours(kEventByNumber)};
const Callee kEventCityCallees[] = {Ours(kEventKindHasCity)};
const Callee kUnderWayCallees[] = {Ours(kEventNotYetDue)};
const Callee kCompanyCallees[] = {Ours(kEventCity)};
const Callee kActiveCallees[] = {Ours(kCityRecordOpen)};
const Callee kVisibleOrActiveCallees[] = {Ours(kCityRecordVisible), Ours(kCityRecordIsActive)};
const Callee kMapA8Callees[] = {Ours(kMapObjectCity)};
const Callee kMapBcCallees[] = {Ours(kMapObjectCity), Ours(kCityListBcHas)};
const Callee kMapC4Callees[] = {Ours(kMapObjectCity), Ours(kCityListC4Has)};

} // namespace

const Replaced kEventKindFlagA{"event_flag_a", 0x468140, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x8d, 0x04, 0x80}, Thiscall(0),
                               Pure(&EventKindFlagA), Branches(0)};
const Replaced kEventKindFlagB{"event_flag_b", 0x4681b0, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x8d, 0x04, 0x80}, Thiscall(0),
                               Pure(&EventKindFlagB), Branches(0)};
const Replaced kEventKindHasCity{"event_has_city", 0x4681c0, {0x56, 0x8b, 0xf1, 0xe8, 0x78, 0xff, 0xff, 0xff},
                                 Thiscall(0), Pure(&EventKindHasCity), Calls(kHasCityCallees), Branches(2)};
const Replaced kEventRequestOpen{"event_request", 0x469440, {0x80, 0x79, 0x02, 0x01, 0x75, 0x12, 0x8a, 0x41},
                                 Thiscall(0), Pure(&EventRequestOpen), ReturnMask(0xff), Branches(8)};
const Replaced kEventIsOtherLive{"event_other_live", 0x4694a0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8b, 0xf1},
                                 Thiscall(1), Pure(&EventIsOtherLive), Calls(kOtherLiveCallees), Branches(4)};
const Replaced kEventByNumber{"event_by_number", 0x46d900, {0x8b, 0x44, 0x24, 0x04, 0x3d, 0x8c, 0x00, 0x00},
                              Thiscall(1), Pure(&EventByNumber), Branches(6)};
const Replaced kEventPassesFilter{"event_filter", 0x46dd90, {0x8b, 0x15, 0x08, 0x27, 0x63, 0x00, 0x85, 0xd2},
                                  Thiscall(1), Pure(&EventPassesFilter), ReturnMask(0xff), Branches(13)};
const Replaced kEventCity{"event_city", 0x46e160, {0x56, 0x8b, 0xf1, 0x80, 0x7e, 0x02, 0x02, 0x75}, Thiscall(0),
                          Pure(&EventCity), Calls(kEventCityCallees), Branches(8)};
const Replaced kEventDueThisMonth{"event_due", 0x471f00, {0x8b, 0x41, 0x28, 0x8b, 0xd0, 0xc1, 0xea, 0x11}, Thiscall(1),
                                  Pure(&EventDueThisMonth), Branches(8)};
const Replaced kEventNotYetDue{"event_not_yet", 0x471f60, {0x0f, 0xbf, 0x41, 0x14, 0x0f, 0xbf, 0x15, 0x28}, Thiscall(0),
                               Pure(&EventNotYetDue), Branches(4)};
const Replaced kEventUnderWay{"event_under_way", 0x471f90, {0x56, 0x8b, 0xf1, 0xf7, 0x46, 0x28, 0x01, 0x00},
                              Thiscall(0), Pure(&EventUnderWay), ReturnMask(0xff), Calls(kUnderWayCallees),
                              Branches(6)};
const Replaced kEventMonthsLeft{"event_months", 0x472000, {0x0f, 0xbf, 0x41, 0x14, 0x0f, 0xbf, 0x15, 0x28}, Thiscall(0),
                                Pure(&EventMonthsLeft), Branches(0)};
const Replaced kEventOfMessage{"event_of_message", 0x4757b0, {0x8b, 0x44, 0x24, 0x04, 0x0f, 0xbf, 0x40, 0x28},
                               Thiscall(1), Pure(&EventOfMessage), Branches(6)};
const Replaced kEventHasProgress{"event_progress", 0x47f630, {0x33, 0xc0, 0x8a, 0x41, 0x02, 0x48, 0x83, 0xf8},
                                 Thiscall(0), Pure(&EventHasProgress), Branches(16)};
const Replaced kEventIsHelpRequest{"event_help_req", 0x47f910, {0x8a, 0x51, 0x02, 0xb0, 0x01, 0x3a, 0xd0, 0x75},
                                   Thiscall(0), Pure(&EventIsHelpRequest), ReturnMask(0xff), Branches(6)};
const Replaced kEventAmount{"event_amount", 0x466e30, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x17, 0x74}, Thiscall(1),
                            Pure(&EventAmount), Branches(6)};
const Replaced kCompanyEventCity{"company_city", 0x4e2a60, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x74, 0x4d}, Cdecl(1),
                                 Pure(&CompanyEventCity), Calls(kCompanyCallees), Branches(11)};
const Replaced kCityGoodsFlag{"city_goods_flag", 0x42c9b0, {0x8b, 0x44, 0x24, 0x04, 0x8a, 0x54, 0x08, 0x60},
                              Thiscall(1), Pure(&CityGoodsFlag), Branches(0)};
const Replaced kCityRecordOpen{"city_record_open", 0x42c9c0, {0x8a, 0x41, 0x02, 0x3c, 0x05, 0x74, 0x26, 0x3c},
                               Thiscall(0), Pure(&CityRecordOpen), ReturnMask(0xff), Branches(10)};
const Replaced kCityRecordIsActive{"city_active", 0x42c9f0, {0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xff, 0xff, 0xff},
                                   Thiscall(0), Pure(&CityRecordIsActive), ReturnMask(0xff), Calls(kActiveCallees),
                                   Branches(2)};
const Replaced kCityRecordVisible{"city_visible", 0x42cae0, {0x8a, 0x41, 0x02, 0x3c, 0x04, 0x74, 0x20, 0x3c},
                                  Thiscall(0), Pure(&CityRecordVisible), ReturnMask(0xff), Branches(8)};
const Replaced kCityVisibleOrActive{"city_vis_or_act", 0x42cb10, {0x56, 0x8b, 0xf1, 0xe8, 0xc8, 0xff, 0xff, 0xff},
                                    Thiscall(0), Pure(&CityVisibleOrActive), ReturnMask(0xff),
                                    Calls(kVisibleOrActiveCallees), Branches(4)};
const Replaced kCityStrength{"city_strength", 0x42d9c0, {0x8b, 0x81, 0xe8, 0x01, 0x00, 0x00, 0xc3, 0x90}, Thiscall(0),
                             Pure(&CityStrength), Branches(0)};
const Replaced kCityStrengthThreeFifths{"city_strength_35", 0x42d9d0, {0x8b, 0x81, 0xe8, 0x01, 0x00, 0x00, 0x8d, 0x0c},
                                        Thiscall(0), Pure(&CityStrengthThreeFifths), Branches(0)};
const Replaced kCityThreeSum{"city_three_sum", 0x42da10, {0x8b, 0x81, 0xf4, 0x01, 0x00, 0x00, 0x8b, 0x91}, Thiscall(0),
                             Pure(&CityThreeSum), Branches(0)};
const Replaced kCityListBcHas{"city_bc_has", 0x42e270, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x33, 0xc0, 0x33}, Thiscall(1),
                              Pure(&CityListBcHas), Branches(4)};
const Replaced kCityListC4Has{"city_c4_has", 0x42e2a0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x33, 0xc0, 0x33}, Thiscall(1),
                              Pure(&CityListC4Has), Branches(4)};
const Replaced kMapCityListA8Has{"map_city_a8_has", 0x460b40, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xc0},
                                 Cdecl(2), Pure(&MapCityListA8Has), Calls(kMapA8Callees), Branches(6)};
const Replaced kMapCityListBcHas{"map_city_bc_has", 0x460b80, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x04, 0xc0, 0x8d},
                                 Cdecl(2), Pure(&MapCityListBcHas), Calls(kMapBcCallees), Branches(2)};
const Replaced kMapCityListC4Has{"map_city_c4_has", 0x460bb0, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x04, 0xc0, 0x8d},
                                 Cdecl(2), Pure(&MapCityListC4Has), Calls(kMapC4Callees), Branches(2)};
const Replaced kMapObjectCity{"map_object_city", 0x4621b0, {0x80, 0x39, 0x01, 0x75, 0x1c, 0x8a, 0x41, 0x18},
                              Thiscall(0), Pure(&MapObjectCity), Branches(4)};
const Replaced kGoalEventStateIs10{"goal_event_10", 0x526e50, {0x8b, 0x01, 0x3d, 0x8c, 0x00, 0x00, 0x00, 0x75},
                                   Thiscall(0), Pure(&GoalEventStateIs10), Branches(8)};
const Replaced kGoalCityStateIs2{"goal_city_2", 0x526ed0, {0x8b, 0x01, 0x85, 0xc0, 0x7c, 0x18, 0x83, 0xf8}, Thiscall(0),
                                 Pure(&GoalCityStateIs2), Branches(5)};
const Replaced kRouteTravelTime{"route_time", 0x4625a0, {0x33, 0xc0, 0x8a, 0x01, 0x8b, 0x89, 0x34, 0x01}, Thiscall(0),
                                Pure(&RouteTravelTime), Branches(2)};

} // namespace zeus::reimpl
