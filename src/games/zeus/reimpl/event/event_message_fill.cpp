// What an event asks of the city put into its message (0x4745e0), a good nobody
// trades any more (0x5bad20) and the goods a god has promised (0x4e6780) of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), except two sides that cannot be reached, named where they are; each distinct target of the jump table
// has one; reads and writes have the original's width, order and number, and eax is returned whole as the original
// leaves it, the caller's own where the original does not touch it. ecx, edx and the flags are not reproduced. The
// events, the gods, the goods' states and the list of goods never move: an address counted by a number nobody checked
// here, and one the game hands over, is used as it is (core/hook/site.h AtFixed).
#include "games/zeus/reimpl/event/event_message_fill.h"

#include "games/zeus/reimpl/building/goods_receivers.h"

#include <cstdint>
#include <iterator>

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

u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
u8 Byte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
u32 Dword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetByte(u32 address, u32 v)
{
    *AtFixed<volatile u8>(address) = static_cast<u8>(v);
}
void SetWord(u32 address, u32 v)
{
    *AtFixed<volatile u16>(address) = static_cast<u16>(v);
}
void SetDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
// A variable of the game's at an address of its own.
u32 Global(u32 address)
{
    return *At<volatile u32>(address);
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

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using AddGoodsFn = int(__cdecl *)(int good, int amount, int takersFirst, int countOnly);

// The event's fields.
constexpr u32 kEvents = 0x9173f4, kEventSize = 0x7c, kEventCount = 150;
constexpr u32 kEventKind = 0x02;   // byte
constexpr u32 kEventGood = 0x04;   // word, signed
constexpr u32 kEventAmount = 0x0c; // word, signed
constexpr u32 kEventFlags = 0x28;  // dword
constexpr u32 kEventState = 0x30;  // word

// The message content's.
constexpr u32 kText = 0x00;    // word: the number of its text
constexpr u32 kTitle = 0x02;   // word
constexpr u32 kThird = 0x10;   // word
constexpr u32 kChoices = 0x16; // word: what the player can answer, 0 for nothing

constexpr u32 kGoodStates = 0x1607ec4, kGoodStateSize = 0x60, kGoodStateCount = 36; // dword a good

// The god's fields.
constexpr u32 kGods = 0xef5dd8, kGodSize = 0x34, kGodCount = 14;
constexpr u32 kGodKind = 0x14;    // dword
constexpr u32 kGodAmount = 0x28;  // dword, signed
constexpr u32 kGodSecond = 0x2c;  // dword, signed: the second good's
constexpr u32 kGodPending = 0x30; // byte

constexpr u32 kGoodsListCount = 0x10dfe3c; // dword, signed: the goods the city has some of
constexpr u32 kGoodsList = 0x10dfe40;      // dword an entry

// The last three stores of every way through 0x4e6780 but the first.
int NothingPending(u32 god)
{
    SetDword(god + kGodAmount, 0);
    SetDword(god + kGodSecond, 0);
    SetByte(god + kGodPending, 0);
    return 0;
}

int AddGoods(u32 good, u32 amount)
{
    return core::site::Function<AddGoodsFn>(kStoragesAddGoodsSite)(S(good), S(amount), 0, 0);
}

} // namespace

const core::site::Site kTradeCityAny3cSite{"trade_city_any_3c", 0x460e30,
                                           {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}};
const core::site::Site kTradeCityAny18Site{"trade_city_any_18", 0x460f10,
                                           {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x55, 0x56, 0x57}};

// 0x4745e0. The four sorts of event are told apart in this order: flagged17 (kind 0x17 with the flag bit 4), is1d (kind
// 0x1d), plain20 (kind 0x20 without the flag bit 14), any other (with the bit, flagged20, the text is 0x94e further).
// Marks: 0 .. 7 the state is 6, 7, 8, 0xa (0x4745f4, 0x4745fe, 0x474608, 0x474612); 8, 9 not the kind 0x17 (0x474633);
// 10, 11 not 0x1d (0x474647); 12, 13 not 0x20 (0x474652); 14, 15 its flag bit 14 (0x47465d); 16, 17 the state 4
// (0x474668); 18, 19 not 5 (0x474673); 20, 21 not the good 0x18 (0x47467d); 22, 23 not 0x17 (0x4746b5); 24, 25 not 0x13
// (0x4746be); 26, 27 not is1d (0x474704); 28 .. 33 the state 0, 1, 2 (0x47471b, 0x474720, 0x474726); 34, 35 not 3
// (0x47472c); 36, 37 more than there is room for (0x474740).
// Room for all of it: 38, 39 not the good 0x17 (0x474749); 40 .. 45 with it: not flagged17, is1d, plain20 (0x47474d,
// 0x47476b, 0x474789); 46 .. 51 the same without it (0x4747c8, 0x4747e6, 0x474804).
// Not for all: 52, 53 not for half of it either (0x474842).
// For half: 54, 55 not late (0x47484e); 56 .. 61 late: not flagged17, is1d, plain20 (0x474852, 0x47487c, 0x47488f);
// 62 .. 65 not late: not flagged17, plain20 (0x4748b7, 0x4748dd); 66, 67 is1d (0x474863); 68, 69 late (0x474867).
// For less: 70, 71 not late (0x474920); 72 .. 77 late: not flagged17, is1d, plain20 (0x474924, 0x474942, 0x474960);
// 78 .. 81 not late: not flagged17, plain20 (0x474999, 0x4749bf).
// The next state: 82 .. 91 it is 0, 1, 2, 3, 4 (0x4749f6, 0x4749fc, 0x474a02, 0x474a08, 0x474a0e); 92, 93 not 5
// (0x474a14).
// 94, 95 not is1d where the event is not late (0x4748ca, 0x4749ac): always so, as is1d makes it late (0x47470f); their
// other sides have no mark.
int __thiscall EventMessageFill(void *self, void *message)
{
    const u32 event = Address(self);
    const u32 to = Address(message);
    const u16 before = Word(event + kEventState); // 0x4745ec
    const auto closed = [before] {
        if (before == 6) { // 0x4745f4
            Branch(0);
            return true;
        }
        Branch(1);
        if (before == 7) { // 0x4745fe
            Branch(2);
            return true;
        }
        Branch(3);
        if (before == 8) { // 0x474608
            Branch(4);
            return true;
        }
        Branch(5);
        if (before == 0xa) { // 0x474612
            Branch(6);
            return true;
        }
        Branch(7);
        return false;
    };
    if (closed()) {
        SetWord(to + kChoices, 0); // 0x474a71
        return S(EntryRegisters().eax);
    }

    const u8 kind = Byte(event + kEventKind);       // 0x474618
    const s32 good = SignedWord(event + kEventGood); // 0x47461d
    bool flagged17 = false, is1d = false, plain20 = false, flagged20 = false;
    if (kind != 0x17) { // 0x474633
        Branch(8);
        if (kind != 0x1d) { // 0x474647
            Branch(10);
            if (kind != 0x20) { // 0x474652
                Branch(12);
            }
            else {
                Branch(13);
                flagged20 = ((Dword(event + kEventFlags) >> 14) & 1u) != 0; // 0x474654
                if (flagged20) {                                            // 0x47465d
                    Branch(14);
                }
                else {
                    Branch(15);
                    plain20 = true; // 0x47465f
                }
            }
        }
        else {
            Branch(11);
            is1d = true; // 0x474649
        }
    }
    else {
        Branch(9);
        flagged17 = ((Dword(event + kEventFlags) >> 4) & 1u) != 0; // 0x474635
    }

    bool late = true;
    if (before == 4) { // 0x474668
        Branch(16);
    }
    else {
        Branch(17);
        if (before != 5) { // 0x474673
            Branch(18);
            late = false;
        }
        else {
            Branch(19);
        }
    }

    if (good != 0x18) { // 0x47467d
        Branch(20);
    }
    else {
        Branch(21);
        SetWord(to + kTitle, 0x462); // 0x474686
        SetWord(to + kText, 0x463);  // 0x47468c
        SetWord(to + kThird, 0x464); // 0x474691
        SetWord(to + kChoices, 5);   // 0x474697
        return S(to);
    }

    const s32 amount = SignedWord(event + kEventAmount); // 0x4746a4
    s32 half = (amount + 1) / 2;                         // 0x4746a8 .. 0x4746b0, toward 0
    s32 room;
    if (good != 0x17) { // 0x4746b5
        Branch(22);
        if (good != 0x13) { // 0x4746be
            Branch(24);
            room = core::reimpl::Function<OneFn>(kStoragesRoomForGood)(good) / 100; // 0x4746df
        }
        else {
            Branch(25);
            room = core::reimpl::Function<OneFn>(kStoragesRoomForGood)(good) / 400; // 0x4746c1
        }
    }
    else {
        Branch(23);
        room = amount; // 0x4746b7
    }

    if (!is1d) { // 0x474704
        Branch(26);
    }
    else {
        Branch(27);
        half = 1;    // 0x47470a
        late = true; // 0x47470f
        const u16 state = Word(event + kEventState); // 0x474714
        bool open = true;
        if (state == 0) { // 0x47471b
            Branch(28);
        }
        else {
            Branch(29);
            if (state == 1) { // 0x474720
                Branch(30);
            }
            else {
                Branch(31);
                if (state == 2) { // 0x474726
                    Branch(32);
                }
                else {
                    Branch(33);
                    if (state != 3) { // 0x47472c
                        Branch(34);
                        open = false;
                    }
                    else {
                        Branch(35);
                    }
                }
            }
        }
        if (open) {
            SetWord(event + kEventState, 4); // 0x474732
        }
    }

    const bool forHalf = half <= room;           // 0x474738
    const u32 further = flagged20 ? 0x94eu : 0u; // no jump
    if (amount > room) {                         // 0x474740
        Branch(36);
        if (!forHalf) { // 0x474842
            Branch(52);
            if (!late) { // 0x474920
                Branch(70);
                if (!flagged17) { // 0x474999
                    Branch(78);
                    if (!is1d) { // 0x4749ac
                        Branch(95);
                        if (!plain20) { // 0x4749bf
                            Branch(80);
                            SetWord(to + kText, 0x25eu + further); // 0x4749e0
                        }
                        else {
                            Branch(81);
                            SetWord(to + kText, 0x27c); // 0x4749c5
                        }
                    }
                    else { // no mark: is1d is late
                        SetWord(to + kText, 0x29a); // 0x4749b2
                    }
                }
                else {
                    Branch(79);
                    SetWord(to + kText, 0x2b8); // 0x47499f
                }
                SetWord(to + kChoices, 3); // 0x4749e6
            }
            else {
                Branch(71);
                if (!flagged17) { // 0x474924
                    Branch(72);
                    if (!is1d) { // 0x474942
                        Branch(74);
                        if (!plain20) { // 0x474960
                            Branch(76);
                            SetWord(to + kChoices, 0);             // 0x47497d
                            SetWord(to + kText, 0x260u + further); // 0x47498f
                        }
                        else {
                            Branch(77);
                            SetWord(to + kText, 0x27e); // 0x474966
                            SetWord(to + kChoices, 0);  // 0x47496e
                        }
                    }
                    else {
                        Branch(75);
                        SetWord(to + kText, 0x29c); // 0x474948
                        SetWord(to + kChoices, 0);  // 0x474950
                    }
                }
                else {
                    Branch(73);
                    SetWord(to + kText, 0x2ba); // 0x47492a
                    SetWord(to + kChoices, 0);  // 0x474932
                }
            }
        }
        else {
            Branch(53);
            enum { kAskIs1d, kAskLate, kDone } next; // where the original goes on: 0x47485d, 0x474865, 0x4749eb
            if (!late) {                             // 0x47484e
                Branch(54);
                if (!flagged17) { // 0x4748b7
                    Branch(62);
                    if (!is1d) { // 0x4748ca
                        Branch(94);
                        if (!plain20) { // 0x4748dd
                            Branch(64);
                            SetWord(to + kChoices, 7);             // 0x4748fd
                            SetWord(to + kText, 0x25du + further); // 0x47490f
                        }
                        else {
                            Branch(65);
                            SetWord(to + kText, 0x27b); // 0x4748e3
                            SetWord(to + kChoices, 7);  // 0x4748eb
                        }
                        next = kDone;
                    }
                    else { // no mark: is1d is late
                        SetWord(to + kText, 0x299); // 0x4748d0
                        next = kAskIs1d;
                    }
                }
                else {
                    Branch(63);
                    SetWord(to + kText, 0x2b7); // 0x4748bd
                    next = kAskIs1d;
                }
            }
            else {
                Branch(55);
                if (!flagged17) { // 0x474852
                    Branch(56);
                    if (!is1d) { // 0x47487c
                        Branch(58);
                        if (!plain20) { // 0x47488f
                            Branch(60);
                            SetWord(to + kText, 0x25fu + further); // 0x4748b0
                        }
                        else {
                            Branch(61);
                            SetWord(to + kText, 0x27d); // 0x474895
                        }
                        next = kAskLate;
                    }
                    else {
                        Branch(59);
                        SetWord(to + kText, 0x29b); // 0x474882
                        next = kAskIs1d;
                    }
                }
                else {
                    Branch(57);
                    SetWord(to + kText, 0x2b9); // 0x474858
                    next = kAskIs1d;
                }
            }
            if (next == kAskIs1d) {
                if (is1d) { // 0x474863
                    Branch(66);
                    SetWord(to + kChoices, 5); // 0x474836
                    next = kDone;
                }
                else {
                    Branch(67);
                    next = kAskLate;
                }
            }
            if (next == kAskLate) {
                if (late) { // 0x474867
                    Branch(68);
                    SetWord(to + kChoices, 5); // 0x474836
                }
                else {
                    Branch(69);
                    SetWord(to + kChoices, 7); // 0x47486c
                }
            }
        }
    }
    else {
        Branch(37);
        if (good != 0x17) { // 0x474749
            Branch(38);
            if (!flagged17) { // 0x4747c8
                Branch(46);
                if (!is1d) { // 0x4747e6
                    Branch(48);
                    if (!plain20) { // 0x474804
                        Branch(50);
                        SetWord(to + kText, 0x25bu + further); // 0x474830
                    }
                    else {
                        Branch(51);
                        SetWord(to + kText, 0x279); // 0x47480a
                    }
                }
                else {
                    Branch(49);
                    SetWord(to + kText, 0x297); // 0x4747ec
                }
            }
            else {
                Branch(47);
                SetWord(to + kText, 0x2b5); // 0x4747ce
            }
            SetWord(to + kChoices, 5); // 0x4747d6, 0x4747f4, 0x474812, 0x474836
        }
        else {
            Branch(39);
            if (!flagged17) { // 0x47474d
                Branch(40);
                if (!is1d) { // 0x47476b
                    Branch(42);
                    if (!plain20) { // 0x474789
                        Branch(44);
                        SetWord(to + kChoices, 5);             // 0x4747a9
                        SetWord(to + kText, 0x25cu + further); // 0x4747bb
                    }
                    else {
                        Branch(45);
                        SetWord(to + kText, 0x27a); // 0x47478f
                        SetWord(to + kChoices, 5);  // 0x474797
                    }
                }
                else {
                    Branch(43);
                    SetWord(to + kText, 0x298); // 0x474771
                    SetWord(to + kChoices, 5);  // 0x474779
                }
            }
            else {
                Branch(41);
                SetWord(to + kText, 0x2b6); // 0x474753
                SetWord(to + kChoices, 5);  // 0x47475b
            }
        }
    }

    // One state for each two before, by whether the player has a choice (read back from the message); the comparisons
    // of that are not jumps in the original.
    const u16 state = Word(event + kEventState); // 0x4749ef
    const auto pair = [state] {
        if (state == 0) { // 0x4749f6
            Branch(82);
            return 1;
        }
        Branch(83);
        if (state == 1) { // 0x4749fc
            Branch(84);
            return 1;
        }
        Branch(85);
        if (state == 2) { // 0x474a02
            Branch(86);
            return 2;
        }
        Branch(87);
        if (state == 3) { // 0x474a08
            Branch(88);
            return 2;
        }
        Branch(89);
        if (state == 4) { // 0x474a0e
            Branch(90);
            return 3;
        }
        Branch(91);
        if (state != 5) { // 0x474a14
            Branch(92);
            return 0;
        }
        Branch(93);
        return 3;
    }();
    switch (pair) {
    case 1: {
        const u32 next = Word(to + kChoices) != 0 ? 1u : 2u; // 0x474a51
        SetWord(event + kEventState, next);                  // 0x474a62
        return S(next);
    }
    case 2:
        SetWord(event + kEventState, Word(to + kChoices) != 0 ? 3u : 4u); // 0x474a35, 0x474a46
        return S(to + kChoices);
    case 3:
        SetWord(event + kEventState, Word(to + kChoices) != 0 ? 5u : 8u); // 0x474a16, 0x474a2b
        return S(event);
    default: return S(to + kChoices);
    }
}

// 0x5bad20. The state is read a second time when the first question does not end it. Marks: 0, 1 not the state 5
// (0x5bad3b); 2, 3 a city still has the good (0x5bad4a); 4, 5 not the state 7 (0x5bad5a); 6, 7 a city still has it
// (0x5bad69).
int __cdecl ResourceTradeStateDrop(int good)
{
    const u32 at = kGoodStates + U(good) * kGoodStateSize;
    u32 eax = Dword(at); // 0x5bad32
    if (eax != 5) {      // 0x5bad3b
        Branch(0);
    }
    else {
        Branch(1);
        eax = U(core::site::Function<TwoFn>(kTradeCityAny3cSite)(good, 0)); // 0x5bad40
        if (eax != 0) {                                                     // 0x5bad4a
            Branch(2);
        }
        else {
            Branch(3);
            SetDword(at, 9); // 0x5bad4c
            return S(WithAl(eax, 1));
        }
    }
    if (Dword(at) != 7) { // 0x5bad5a
        Branch(4);
    }
    else {
        Branch(5);
        eax = U(core::site::Function<TwoFn>(kTradeCityAny18Site)(good, 0)); // 0x5bad5f
        if (eax != 0) {                                                     // 0x5bad69
            Branch(6);
        }
        else {
            Branch(7);
            SetDword(at, 9); // 0x5bad6b
            return S(WithAl(eax, 1));
        }
    }
    return S(WithAl(eax, 0));
}

// 0x4e6780. An amount of 0 or less with a second one above it goes to the storages as it is for the kinds 4, 8 and 10,
// and for 2 when the city's first good is one of its three. What is left when they are full is dropped. Marks: 0, 1
// nothing pending (0x4e67ab); 2, 3 an amount (0x4e67b8); 4, 5 a second one (0x4e67bd); 6, 7 a kind outside 1 .. 10
// (0x4e67d8, unsigned); the jump table's targets: 8 the kind 1, 9 the kind 2, 10 the kind 4, 11 the kind 8, 12 the kind
// 10, 13 the others.
// The kind 1: 14, 15 the list is empty (0x4e67ec); 16, 17 an entry is not 1 (0x4e67fe); 18, 19 not 2 (0x4e6807); 20, 21
// more entries (0x4e6812); 22, 23 no 1 (0x4e6816); 24, 25 no amount (0x4e681a); 26, 27 no 2 (0x4e6837); 28, 29 no
// amount left (0x4e6842).
// The kind 2: 30, 31 the list is empty (0x4e687b); 32, 33 the entry is not this one of the three (0x4e6897); 34, 35 no
// amount left (0x4e68b6); 36, 37 more of the three (0x4e68c3); 38, 39 no amount (0x4e68ca); 40, 41 more entries
// (0x4e68ec).
int __thiscall GodDeliverPendingGoods(void *self)
{
    const u32 god = Address(self);
    const u8 pending = Byte(god + kGodPending); // 0x4e6792
    if (pending == 0) {                         // 0x4e67ab
        Branch(0);
        return S(WithAl(EntryRegisters().eax, 0));
    }
    Branch(1);
    const u32 amount = Dword(god + kGodAmount); // 0x4e67b1
    if (S(amount) > 0) {                        // 0x4e67b8
        Branch(2);
    }
    else {
        Branch(3);
        if (S(Dword(god + kGodSecond)) > 0) { // 0x4e67bd
            Branch(4);
        }
        else {
            Branch(5);
            NothingPending(god); // 0x4e67bf .. 0x4e67c5
            return S(WithAl(EntryRegisters().eax, pending));
        }
    }

    const u32 kind = Dword(god + kGodKind); // 0x4e67d0
    if (kind - 1u > 9u) {                   // 0x4e67d8 (unsigned)
        Branch(6);
        return NothingPending(god);
    }
    Branch(7);
    switch (kind) { // 0x4e67de
    case 1: {       // 0x4e67e5
        Branch(8);
        const s32 entries = S(Global(kGoodsListCount));
        if (entries <= 0) { // 0x4e67ec
            Branch(14);
            return NothingPending(god);
        }
        Branch(15);
        bool first = false, second = false;
        u32 at = kGoodsList;
        s32 left = entries;
        for (;;) {
            const u32 good = Dword(at); // 0x4e67f9
            if (good != 1) {            // 0x4e67fe
                Branch(16);
                if (good != 2) { // 0x4e6807
                    Branch(18);
                }
                else {
                    Branch(19);
                    second = true; // 0x4e6809
                }
            }
            else {
                Branch(17);
                first = true; // 0x4e6800
            }
            at += 4;
            --left;
            if (left != 0) { // 0x4e6812
                Branch(20);
                continue;
            }
            Branch(21);
            break;
        }
        if (!first) { // 0x4e6816
            Branch(22);
        }
        else {
            Branch(23);
            if (S(amount) <= 0) { // 0x4e681a
                Branch(24);
            }
            else {
                Branch(25);
                const u32 stored = U(AddGoods(1, amount));                          // 0x4e6821
                SetDword(god + kGodAmount, Dword(god + kGodAmount) - stored); // 0x4e6826, 0x4e682e
            }
        }
        if (!second) { // 0x4e6837
            Branch(26);
            return NothingPending(god);
        }
        Branch(27);
        const u32 rest = Dword(god + kGodAmount); // 0x4e683d
        if (S(rest) <= 0) {                       // 0x4e6842
            Branch(28);
            return NothingPending(god);
        }
        Branch(29);
        const u32 stored = U(AddGoods(2, rest));                            // 0x4e684d
        SetDword(god + kGodAmount, Dword(god + kGodAmount) - stored); // 0x4e6852, 0x4e685c
        return NothingPending(god);
    }
    case 2: { // 0x4e6870
        Branch(9);
        constexpr u32 kGoods[] = {7, 5, 6}; // 0x4e678a, 0x4e6795, 0x4e679f
        if (S(Global(kGoodsListCount)) <= 0) { // 0x4e687b
            Branch(30);
            return NothingPending(god);
        }
        Branch(31);
        u32 at = kGoodsList;
        s32 entry = 0;
        for (;;) {
            const u32 good = Dword(at); // 0x4e6893
            int k = 0;
            for (;;) {
                if (good != kGoods[k]) { // 0x4e6897
                    Branch(32);
                }
                else {
                    Branch(33);
                    const u32 stored = U(AddGoods(good, Dword(god + kGodAmount))); // 0x4e6899, 0x4e68a2
                    const u32 rest = Dword(god + kGodAmount) - stored;             // 0x4e68a7
                    SetDword(god + kGodAmount, rest);                              // 0x4e68b1
                    if (S(rest) <= 0) {                                            // 0x4e68b6
                        Branch(34);
                        return NothingPending(god);
                    }
                    Branch(35);
                }
                ++k;
                if (k < 3) { // 0x4e68c3
                    Branch(36);
                    continue;
                }
                Branch(37);
                break;
            }
            if (S(Dword(god + kGodAmount)) <= 0) { // 0x4e68ca
                Branch(38);
                return NothingPending(god);
            }
            Branch(39);
            const s32 entries = S(Global(kGoodsListCount)); // 0x4e68d8
            ++entry;
            at += 4;
            if (entry < entries) { // 0x4e68ec
                Branch(40);
                continue;
            }
            Branch(41);
            return NothingPending(god);
        }
    }
    case 4: // 0x4e6921
        Branch(10);
        AddGoods(3, amount); // 0x4e6926
        return NothingPending(god);
    case 8: // 0x4e6941
        Branch(11);
        AddGoods(0x14, amount);                  // 0x4e6946
        AddGoods(0xd, Dword(god + kGodSecond)); // 0x4e694b, 0x4e6953
        return NothingPending(god);
    case 10: // 0x4e6901
        Branch(12);
        AddGoods(0x15, amount); // 0x4e6906
        return NothingPending(god);
    default: // 0x4e695b (3, 5, 6, 7, 9)
        Branch(13);
        return NothingPending(god);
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

// Six of the seven call sites hand in a message on their own stack (not declared: core/reimpl has no such memory); the
// one at 0x4f2671 hands in one of the city's list of messages. The dword 0x91ea0c is the one 0x488a60's registration
// names; it writes nothing.
constexpr u32 kMessages = 0xfd3848, kMessageSize = 0x3c, kMessageCount = 1000;
const Region kFillWrites[] = {{kEvents + kEventState, 2, kEventSize, kEventCount},
                              {kMessages + kText, 4, kMessageSize, kMessageCount}, // and the title
                              {kMessages + kThird, 2, kMessageSize, kMessageCount},
                              {kMessages + kChoices, 2, kMessageSize, kMessageCount},
                              {0x91ea0c, 4}};
const Region kDropWrites[] = {{kGoodStates, 4, kGoodStateSize, kGoodStateCount}};
// The god's three fields, and what 0x489230 writes as it puts the goods in: entry by entry, as the list is one array.
static_assert(std::size(kStoragesAddGoodsWrites) == 6);
const Region kDeliverWrites[] = {{kGods + kGodAmount, kGodPending + 1 - kGodAmount, kGodSize, kGodCount},
                                 kStoragesAddGoodsWrites[0],
                                 kStoragesAddGoodsWrites[1],
                                 kStoragesAddGoodsWrites[2],
                                 kStoragesAddGoodsWrites[3],
                                 kStoragesAddGoodsWrites[4],
                                 kStoragesAddGoodsWrites[5]};

const Callee kFillCallees[] = {Ours(kStoragesRoomForGood)};
const Callee kDropCallees[] = {Twice(kTradeCityAny3cSite), Twice(kTradeCityAny18Site)};
const Callee kDeliverCallees[] = {Twice(kStoragesAddGoodsSite)};

} // namespace

const Replaced kEventMessageFill{"event_msg_fill", 0x4745e0, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x8b, 0xf1},
                                 Thiscall(1), Stateful(&EventMessageFill, kFillWrites), Calls(kFillCallees),
                                 Branches(96)};
const Replaced kResourceTradeStateDrop{"trade_state_drop", 0x5bad20, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04},
                                       Cdecl(1), Stateful(&ResourceTradeStateDrop, kDropWrites), Calls(kDropCallees),
                                       Branches(8)};
const Replaced kGodDeliverPendingGoods{"god_goods", 0x4e6780, {0x83, 0xec, 0x18, 0x53, 0x55, 0x56, 0x8b, 0xf1},
                                       Thiscall(0), Stateful(&GodDeliverPendingGoods, kDeliverWrites),
                                       Calls(kDeliverCallees), Branches(42)};

} // namespace zeus::reimpl
