// The daily look at the armies' morale of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4ddf20).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is carried as the original's
// register is (the caller's own until the first army in use; a byte or word set keeps the rest). The armies are counted
// from where their table is now, and the walk ends at the table's end (the original's 0xdbb8a3 is that plus 0x73).
// ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/army_morale.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::EntryRegisters;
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
void IncrementByte(u32 address) // inc byte ptr: wraps
{
    volatile u8 *const p = At<volatile u8>(address);
    *p = static_cast<u8>(*p + 1u);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr s32 Signed(u16 v)
{
    return static_cast<s16>(v);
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

using OneFn = int(__cdecl *)(int a);

// The army's fields.
constexpr u32 kState = 0x00;     // byte: 1 in use
constexpr u32 kByte03 = 0x03;    // byte
constexpr u32 kMorale = 0x2c;    // word, signed
constexpr u32 kSide = 0x42;      // byte: which of the two sides
constexpr u32 kLowDays = 0x66;   // byte: times seen with a morale of 11 .. 20
constexpr u32 kByte69 = 0x69;    // byte
constexpr u32 kBrokenDays = 0x73; // byte: times seen with a morale of 10 or less
constexpr u32 kWord82 = 0x82;    // word, signed
constexpr u32 kDword94 = 0x94;   // dword

constexpr s32 kLowMorale = 0x14;
constexpr s32 kBrokenMorale = 0x0a;

} // namespace

// Both functions start with the same eight bytes.
const core::site::Site kArmiesMoraleAddWithSite{"armies_morale_add_with_42", 0x4de0e0,
                                                {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0xbf}};
const core::site::Site kArmiesMoraleAddWithoutSite{"armies_morale_add_without_42", 0x4de120,
                                                   {0x55, 0x8b, 0x6c, 0x24, 0x08, 0x56, 0x57, 0xbf}};

// 0x4ddf20. The morale compared first is read again after the two callees, which may have moved it. Marks: 0, 1 not in
// use (0x4ddf30); 2, 3 +0x69 not 0 (0x4ddf3b); 4, 5 +0x94 not 0 (0x4ddf46); 6, 7 +0x42 not 0 (0x4ddf51). With +0x42 0:
// 8, 9 a morale above 20 (0x4ddf57); 10, 11 +0x66 not 0 (0x4ddf5e); 12, 13 +0x73 not 0 (0x4ddf63); 14, 15 above 10
// (0x4ddf7e); 16, 17 above 20 (0x4ddf87). With +0x42 not 0: 18, 19 +3 not 0 (0x4ddf90); 20, 21 +0x82 not below 0
// (0x4ddf97); 22, 23 a morale above 20 (0x4ddf9d); 24, 25 +0x66 not 0 (0x4ddfa4); 26, 27 +0x73 not 0 (0x4ddfa9); 28, 29
// above 10 (0x4ddfc4); 30, 31 above 20 (0x4ddfcd). 32, 33 more armies (0x4ddfde).
int __cdecl ArmiesMoraleDay()
{
    const OneFn addWith = core::site::Function<OneFn>(kArmiesMoraleAddWithSite);
    const OneFn addWithout = core::site::Function<OneFn>(kArmiesMoraleAddWithoutSite);
    const u32 end = kArmyTable.End();
    u32 eax = EntryRegisters().eax;
    for (u32 army = kArmyTable + kArmyTable.size;;) {
        do {
            if (Byte(army + kState) != 1) { // 0x4ddf30
                Branch(0);
                break;
            }
            Branch(1);
            eax = WithAl(eax, Byte(army + kByte69)); // 0x4ddf36
            if ((eax & 0xffu) != 0) {                // 0x4ddf3b
                Branch(2);
                break;
            }
            Branch(3);
            eax = Dword(army + kDword94); // 0x4ddf41
            if (eax != 0) {               // 0x4ddf46
                Branch(4);
                break;
            }
            Branch(5);
            eax = WithAl(eax, Byte(army + kSide)); // 0x4ddf4c
            if ((eax & 0xffu) == 0) {              // 0x4ddf51
                Branch(7);
                if (Signed(Word(army + kMorale)) > kLowMorale) { // 0x4ddf57
                    Branch(8);
                }
                else {
                    Branch(9);
                    eax = WithAl(eax, Byte(army + kLowDays)); // 0x4ddf59
                    if ((eax & 0xffu) != 0) {                 // 0x4ddf5e
                        Branch(10);
                    }
                    else {
                        Branch(11);
                        if (Byte(army + kBrokenDays) != 0) { // 0x4ddf63
                            Branch(12);
                        }
                        else {
                            Branch(13);
                            addWith(3);                             // 0x4ddf67
                            eax = static_cast<u32>(addWithout(-3)); // 0x4ddf6e
                        }
                    }
                }
                const u16 morale = Word(army + kMorale); // 0x4ddf76
                eax = WithAx(eax, morale);
                if (Signed(morale) > kBrokenMorale) { // 0x4ddf7e
                    Branch(14);
                    if (Signed(morale) > kLowMorale) { // 0x4ddf87
                        Branch(16);
                        break;
                    }
                    Branch(17);
                    IncrementByte(army + kLowDays); // 0x4ddfcf
                    break;
                }
                Branch(15);
                IncrementByte(army + kBrokenDays); // 0x4ddf80
                break;
            }
            Branch(6);
            eax = WithAl(eax, Byte(army + kByte03)); // 0x4ddf8b
            if ((eax & 0xffu) != 0) {                // 0x4ddf90
                Branch(18);
                break;
            }
            Branch(19);
            if (Signed(Word(army + kWord82)) >= 0) { // 0x4ddf97
                Branch(20);
                break;
            }
            Branch(21);
            if (Signed(Word(army + kMorale)) > kLowMorale) { // 0x4ddf9d
                Branch(22);
            }
            else {
                Branch(23);
                eax = WithAl(eax, Byte(army + kLowDays)); // 0x4ddf9f
                if ((eax & 0xffu) != 0) {                 // 0x4ddfa4
                    Branch(24);
                }
                else {
                    Branch(25);
                    if (Byte(army + kBrokenDays) != 0) { // 0x4ddfa9
                        Branch(26);
                    }
                    else {
                        Branch(27);
                        addWith(-3);                           // 0x4ddfad
                        eax = static_cast<u32>(addWithout(3)); // 0x4ddfb4
                    }
                }
            }
            const u16 morale = Word(army + kMorale); // 0x4ddfbc
            eax = WithAx(eax, morale);
            if (Signed(morale) > kBrokenMorale) { // 0x4ddfc4
                Branch(28);
                if (Signed(morale) > kLowMorale) { // 0x4ddfcd
                    Branch(30);
                    break;
                }
                Branch(31);
                IncrementByte(army + kLowDays); // 0x4ddfcf
                break;
            }
            Branch(29);
            IncrementByte(army + kBrokenDays); // 0x4ddfc6
        } while (false);
        army += kArmyTable.size;  // 0x4ddfd2
        if (S(army) < S(end)) { // 0x4ddfde
            Branch(32);
            continue;
        }
        Branch(33);
        return S(eax);
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// Fields of every army (the game's own table address and count: core/reimpl maps them); the morale is written by the
// two callees (through 0x4de080).
const Region kMoraleWrites[] = {
    {kArmyTable.address + kMorale, 2, kArmyTable.size, kArmyTable.count},
    {kArmyTable.address + kLowDays, 1, kArmyTable.size, kArmyTable.count},
    {kArmyTable.address + kBrokenDays, 1, kArmyTable.size, kArmyTable.count},
};
const Callee kMoraleCallees[] = {Twice(kArmiesMoraleAddWithSite), Twice(kArmiesMoraleAddWithoutSite)};

} // namespace

const Replaced kArmiesMoraleDay{"armies_morale", 0x4ddf20, {0x56, 0x57, 0xbe, 0x4f, 0x7c, 0xdb, 0x00, 0xbf}, Cdecl(0),
                                Stateful(&ArmiesMoraleDay, kMoraleWrites), Calls(kMoraleCallees), Branches(34)};

} // namespace zeus::reimpl
