// The undo button's countdown of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Every conditional jump of the original has a branch mark on each of its sides, but two that can only fall through:
// the two tests of the kept buildings' count for 0 or less (0x4a7b13, 0x4a7b47) come after the jump that left when it
// was (0x4a7af6), and nothing between changes it. The kept buildings' loops have their test at the bottom. Every game
// variable is reached through At, the buildings where their table is now (it may have moved). Writes are made in the
// order and with the width the original makes them; eax is returned as the original leaves it.
#include "games/zeus/reimpl/undo_countdown.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>
#include <cstring>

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
// The same at an address that is never moved: a table that stays, walked for a count that is not checked
// (core/hook/site.h AtFixed).
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
// The low word of eax replaced, as the original leaves it; the word goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or".
u32 WithAx(u32 eax, u32 ax)
{
    u32 low = ax & 0xffffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffff0000u) | low;
}

constexpr u32 kUndoOn = 0xda2374;      // dword: 1 while undo is possible
constexpr u32 kUndoReady = 0xda236c;   // dword
constexpr u32 kUndoCountdown = 0xda2368;
constexpr u32 kUndoAction = 0xda2370;  // dword: the kind of the action undo would take back
constexpr u32 kUndoKeptCount = 0xda22d0;
constexpr u32 kUndoStop = 0x91bca4;    // byte
constexpr u32 kUndoButtonDirty = 0xf2a6ce; // byte: the button is drawn again
constexpr u32 kKeptNumbers = 0xd7fc08; // 500 words: the kept buildings' numbers
constexpr u32 kKeptRecords = 0xd7fff0; // 500 building records as they were
constexpr u32 kKeptNumbersSize = 0xfa * 4, kKeptRecordsSize = 0x88b8 * 4;
constexpr u32 kBldState = 0x00, kBldTile = 0x0c, kBldType = 0x10, kBldPeople = 0x1c;

u32 BuildingAt(s32 building)
{
    return U(building) * kBuildingTable.size + kBuildingTable;
}
// 0x4a7af8: undo off, the button drawn again.
void TurnOff()
{
    SetDword(kUndoOn, 0);         // 0x4a7afa
    SetByte(kUndoButtonDirty, 1); // 0x4a7b01
}

} // namespace

// 0x4a7a50. Marks: 0 .. 3 not on, not ready (0x4a7a61, 0x4a7a6d); 4 .. 7 the countdown at 0 or below, the stop byte set
// (0x4a7a7c, 0x4a7a88); 8 .. 23 the eight action kinds that end here (0x4a7aa3 .. 0x4a7ae8); 24, 25 buildings kept
// (0x4a7af6); 26, 27 action 2 (0x4a7b0d); 28 .. 33 the first loop (0x4a7b20, 0x4a7b39, 0x4a7b41); 34 .. 47 the second
// (0x4a7b5d, 0x4a7b7a .. 0x4a7b8c, 0x4a7b9b, 0x4a7bab, 0x4a7bbd).
int __cdecl UndoReduceTimeAvailable()
{
    if (Dword(kUndoOn) != 1) { // 0x4a7a61
        Branch(0);
        return 1;
    }
    Branch(1);
    if (Dword(kUndoReady) != 1) { // 0x4a7a6d
        Branch(2);
        return 1;
    }
    Branch(3);
    bool clear;
    if (S(Dword(kUndoCountdown)) <= 0) { // 0x4a7a7c
        Branch(4);
        clear = true;
    }
    else {
        Branch(5);
        if (Byte(kUndoStop) != 0) { // 0x4a7a88
            Branch(6);
            clear = true;
        }
        else {
            Branch(7);
            clear = false;
        }
    }
    if (clear) { // 0x4a7bc4
        SetDword(kUndoOn, 0);                                                          // 0x4a7bd0
        std::memset(At<u8>(kKeptRecords), 0, kKeptRecordsSize);                        // 0x4a7bd6
        SetByte(kUndoButtonDirty, 1);                                                  // 0x4a7be2
        std::memset(At<u8>(kKeptNumbers), 0, kKeptNumbersSize);                       // 0x4a7be9
        return 0;
    }
    const u32 countdown = Dword(kUndoCountdown) - 1u; // 0x4a7a8e, 0x4a7a99
    const u32 action = Dword(kUndoAction);            // 0x4a7a94
    SetDword(kUndoCountdown, countdown);              // 0x4a7a9d
    if (action == 0x1d) { // 0x4a7aa3
        Branch(8);
        return S(action);
    }
    Branch(9);
    if (action == 0x1c) { // 0x4a7aac
        Branch(10);
        return S(action);
    }
    Branch(11);
    if (action == 0x82) { // 0x4a7ab7
        Branch(12);
        return S(action);
    }
    Branch(13);
    if (action == 0x78) { // 0x4a7ac0
        Branch(14);
        return S(action);
    }
    Branch(15);
    if (action == 0xc9) { // 0x4a7acb
        Branch(16);
        return S(action);
    }
    Branch(17);
    if (action == 0x7e) { // 0x4a7ad4
        Branch(18);
        return S(action);
    }
    Branch(19);
    if (action == 0x80) { // 0x4a7adf
        Branch(20);
        return S(action);
    }
    Branch(21);
    if (action == 0x76) { // 0x4a7ae8
        Branch(22);
        return S(action);
    }
    Branch(23);
    const s32 kept = S(Dword(kUndoKeptCount)); // 0x4a7aee
    if (kept <= 0) {                           // 0x4a7af6
        Branch(24);
        TurnOff();
        return S(action);
    }
    Branch(25);
    u32 eax = action;
    if (action != 2) { // 0x4a7b0d
        Branch(26);
    }
    else {
        Branch(27);
        for (s32 i = 0;;) {
            const u32 number = FixedWord(kKeptNumbers + U(i) * 2u); // 0x4a7b1a
            eax = WithAx(eax, number);
            if (number == 0) { // 0x4a7b20
                Branch(28);
            }
            else {
                Branch(29);
                const s32 b = static_cast<s16>(number);
                eax = U(b) * 35u; // 0x4a7b22 .. 0x4a7b2e
                if (Word(BuildingAt(b) + kBldPeople) != 0) { // 0x4a7b31, 0x4a7b39
                    Branch(30);
                    TurnOff();
                    return S(eax);
                }
                Branch(31);
            }
            ++i;          // 0x4a7b3b
            if (i < kept) { // 0x4a7b41
                Branch(32);
                continue;
            }
            Branch(33);
            break;
        }
    }
    for (s32 i = 0;;) {
        const u32 number = FixedWord(kKeptNumbers + U(i) * 2u); // 0x4a7b57
        eax = WithAx(eax, number);
        if (number == 0) { // 0x4a7b5d
            Branch(34);
        }
        else {
            Branch(35);
            const s32 b = static_cast<s16>(number);
            eax = U(b) * 0x118u; // 0x4a7b5f .. 0x4a7b6e
            const u32 at = BuildingAt(b);
            const u32 state = Byte(at + kBldState); // 0x4a7b71
            if (state == 2) {                       // 0x4a7b7a
                Branch(36);
                TurnOff();
                return S(eax);
            }
            Branch(37);
            if (state == 4) { // 0x4a7b83
                Branch(38);
                TurnOff();
                return S(eax);
            }
            Branch(39);
            if (state == 5) { // 0x4a7b8c
                Branch(40);
                TurnOff();
                return S(eax);
            }
            Branch(41);
            const u32 record = kKeptRecords + U(i) * 0x118u;
            if (Dword(at + kBldTile) != FixedDword(record + kBldTile)) { // 0x4a7b92 .. 0x4a7b9b
                Branch(42);
                TurnOff();
                return S(eax);
            }
            Branch(43);
            const u32 type = Word(at + kBldType); // 0x4a7ba1
            eax = WithAx(eax, type);
            if (type != FixedWord(record + kBldType)) { // 0x4a7ba8, 0x4a7bab
                Branch(44);
                TurnOff();
                return S(eax);
            }
            Branch(45);
        }
        ++i;            // 0x4a7bb1
        if (i < kept) { // 0x4a7bbd
            Branch(46);
            continue;
        }
        Branch(47);
        return S(eax);
    }
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

const Region kUndoWrites[] = {{kUndoCountdown, 4}, {kUndoOn, 4}, {kUndoButtonDirty, 1}, {kKeptNumbers, kKeptNumbersSize},
                              {kKeptRecords, kKeptRecordsSize}};

} // namespace

const Replaced kUndoReduceTimeAvailable{"undo_time", 0x4a7a50, {0x8b, 0x0d, 0x74, 0x23, 0xda, 0x00, 0x53, 0xb8},
                                        Cdecl(0), Stateful(&UndoReduceTimeAvailable, kUndoWrites), Branches(48)};

} // namespace zeus::reimpl
