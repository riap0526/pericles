// What a company's men are told, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4df410, 0x4ef770,
// 0x569e10).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole: it is
// followed through each path, since nothing sets it on purpose. The loops over the companies and their men have a
// fixed number of rounds and test at their end. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/company_orders.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure_targets.h"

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
void SetByte(u32 address, u32 v)
{
    *At<volatile u8>(address) = static_cast<u8>(v);
}
void SetWord(u32 address, u32 v)
{
    *At<volatile u16>(address) = static_cast<u16>(v);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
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
// The same for the low word.
inline u32 WithAx(u32 eax, u32 ax)
{
    u32 low = ax & 0xffffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffff0000u) | low;
}
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}

using TwoFn = int(__cdecl *)(int a, int b);
using SelfOneFn = int(__thiscall *)(void *self, int a);

// The figure's fields.
constexpr u32 kFigKind = 0x0a;    // byte
constexpr u32 kFigSubKind = 0x0b; // byte: which god
constexpr u32 kFigState = 0x0e;   // byte: 1 alive
constexpr u32 kFigAction = 0x38;  // byte: 4 being gone, 5 fighting
constexpr u32 kFigNibbles = 0x5c; // word
constexpr u32 kFigArmy = 0x60;    // word, signed
constexpr u32 kFigByte63 = 0x63;  // byte

// The company's.
constexpr u32 kArmyInUse = 0x00;  // byte: 1
constexpr u32 kArmyMen = 0x08;    // eight words, signed: figures
constexpr u32 kArmyOrder = 0x2a;  // word
constexpr u32 kArmyCount50 = 0x50, kArmyCount5c = 0x5c, kArmyCount5e = 0x5e, kArmyCount64 = 0x64; // words: countdowns
constexpr u32 kArmyWord54 = 0x54, kArmyWord56 = 0x56;                                             // words
constexpr u32 kArmyOrderKept = 0x62; // word
constexpr u32 kArmyByte66 = 0x66;    // byte
constexpr u32 kArmyKind = 0x6a;      // byte
constexpr u32 kArmyByte73 = 0x73;    // byte
constexpr u32 kArmyByte93 = 0x93;    // byte
constexpr u32 kCompanies = 20, kMen = 8;

constexpr u32 kDword0xfeb084 = 0xfeb084; // dword, signed: above 0 the three countdowns go on
constexpr u32 kIntruders = 0xef57d4;     // dword, signed

} // namespace

const core::site::Site kGodFollowersReleaseSite{"god_followers_release", 0x4ef0f0,
                                                {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}};

// 0x4df410. A place without a man is the figure 0, whose action is read too. eax: the entry's while no company is in
// use; then the last number read into it, whole or in its low half (a man's number, a countdown after its step, +0x62,
// an action), the man's record offset, or what 0x4d8990 leaves. Marks: 0, 1 not in use (0x4df41f); 2, 3 +0x64 is 0
// (0x4df42c); 4, 5 +0x5c (0x4df43a); 6, 7 +0x5e (0x4df447); 8, 9 +0x50 (0x4df454); 10, 11 0xfeb084 above 0 (0x4df461);
// 12, 13 a man not fighting (0x4df48b); 14, 15 more men (0x4df497); 16, 17 +0x73 (0x4df49c); 18, 19 +0x66 (0x4df4a1);
// 20, 21 the order not 4 (0x4df4a8); 22, 23 intruders (0x4df4b4). With the order 4 and intruders: 24, 25 no man
// (0x4df4cd); 26, 27 fighting (0x4df4e7); 28, 29 the action 4 (0x4df4eb); 30, 31 more men (0x4df4f4). With +0x73 or
// +0x66: 32, 33 no man (0x4df504); 34 .. 39 the actions 5, 4, 3 (0x4df51a, 0x4df51f, 0x4df524); 40, 41 +0x63
// (0x4df52c); 42, 43 +0x93 is 0 (0x4df531); 44, 45 more men (0x4df54c). 46, 47 more companies (0x4df55a).
int __cdecl CompaniesTimersUpdate()
{
    u32 eax = core::reimpl::EntryRegisters().eax;
    // A word read into ax, and one less written back unless it is 0; true when it is.
    const auto finished = [&eax](u32 address) {
        eax = WithAx(eax, Word(address));
        if ((eax & 0xffffu) == 0) {
            return true;
        }
        --eax;
        SetWord(address, eax);
        return false;
    };
    u32 army = kArmyTable + kArmyTable.size;
    for (u32 company = 1;;) {
        if (Byte(army + kArmyInUse) != 1) { // 0x4df41f
            Branch(0);
        }
        else {
            Branch(1);
            if (finished(army + kArmyCount64)) { // 0x4df42c
                Branch(2);
            }
            else {
                Branch(3);
            }
            if (finished(army + kArmyCount5c)) { // 0x4df43a
                Branch(4);
            }
            else {
                Branch(5);
            }
            if (finished(army + kArmyCount5e)) { // 0x4df447
                Branch(6);
            }
            else {
                Branch(7);
            }
            if (finished(army + kArmyCount50)) { // 0x4df454
                Branch(8);
            }
            else {
                Branch(9);
            }
            if (S(Dword(kDword0xfeb084)) > 0) { // 0x4df461
                Branch(10);
            }
            else {
                Branch(11);
                SetWord(army + kArmyCount50, 0); // 0x4df463
                SetWord(army + kArmyCount5e, 0);
                SetWord(army + kArmyCount5c, 0);
            }
            for (u32 man = 0;;) {
                eax = U(SignedWord(army + kArmyMen + man * 2u));  // 0x4df478
                if (Byte(FigureAt(eax) + kFigAction) != 5) {      // 0x4df48b
                    Branch(12);
                }
                else {
                    Branch(13);
                    SetWord(army + kArmyCount50, 6); // 0x4df48d
                }
                if (++man < kMen) { // 0x4df497
                    Branch(14);
                    continue;
                }
                Branch(15);
                break;
            }
            bool stand = true;
            if (Byte(army + kArmyByte73) != 0) { // 0x4df49c
                Branch(16);
            }
            else {
                Branch(17);
                if (Byte(army + kArmyByte66) != 0) { // 0x4df4a1
                    Branch(18);
                }
                else {
                    Branch(19);
                    stand = false;
                }
            }
            if (!stand) {
                if (Word(army + kArmyOrder) != 4) { // 0x4df4a8
                    Branch(20);
                }
                else {
                    Branch(21);
                    if (S(Dword(kIntruders)) > 0) { // 0x4df4b4
                        Branch(22);
                        for (u32 man = 0;;) {
                            eax = U(SignedWord(army + kArmyMen + man * 2u)); // 0x4df4c8
                            if (S(eax) <= 0) {                               // 0x4df4cd
                                Branch(24);
                            }
                            else {
                                Branch(25);
                                const u32 action = FigureAt(eax) + kFigAction;
                                eax = WithAl(eax, Byte(action)); // 0x4df4d7
                                if ((eax & 0xffu) == 5) {        // 0x4df4e7
                                    Branch(26);
                                }
                                else {
                                    Branch(27);
                                    if ((eax & 0xffu) == 4) { // 0x4df4eb
                                        Branch(28);
                                    }
                                    else {
                                        Branch(29);
                                        SetByte(action, 0x0c); // 0x4df4ed
                                    }
                                }
                            }
                            if (++man < kMen) { // 0x4df4f4
                                Branch(30);
                                continue;
                            }
                            Branch(31);
                            break;
                        }
                    }
                    else {
                        Branch(23);
                        eax = WithAx(eax, Word(army + kArmyOrderKept)); // 0x4df4b6
                        SetWord(army + kArmyOrder, eax);                // 0x4df4ba
                    }
                }
            }
            else {
                for (u32 man = 0;;) {
                    const s32 figure = SignedWord(army + kArmyMen + man * 2u); // 0x4df4ff
                    if (figure == 0) {                                         // 0x4df504
                        Branch(32);
                    }
                    else {
                        Branch(33);
                        eax = U(figure) * kFigureTable.size; // 0x4df506 .. 0x4df50e
                        const u32 f = FigureAt(U(figure));
                        const u8 action = Byte(f + kFigAction); // 0x4df511
                        if (action == 5) {                      // 0x4df51a
                            Branch(34);
                        }
                        else if (Branch(35), action == 4) { // 0x4df51f
                            Branch(36);
                        }
                        else if (Branch(37), action == 3) { // 0x4df524
                            Branch(38);
                        }
                        else if (Branch(39), Byte(f + kFigByte63) != 0) { // 0x4df52c
                            Branch(40);
                        }
                        else if (Branch(41), Byte(army + kArmyByte93) == 0) { // 0x4df531
                            Branch(42);
                        }
                        else {
                            Branch(43);
                            SetByte(f + kFigAction, 3);                                        // 0x4df536
                            SetByte(army + kArmyByte93, 0);                                    // 0x4df53d
                            eax = U(core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1)); // 0x4df540
                        }
                    }
                    if (++man < kMen) { // 0x4df54c
                        Branch(44);
                        continue;
                    }
                    Branch(45);
                    break;
                }
            }
        }
        army += kArmyTable.size;
        if (++company <= kCompanies) { // 0x4df55a
            Branch(46);
            continue;
        }
        Branch(47);
        return S(eax);
    }
}

// 0x4ef770. Marks: 0, 1 not a hostile god in person (0x4ef780); 2, 3 the god 6 (0x4ef797); 4, 5 the god 0xa
// (0x4ef79f); 6, 7 not the god 5 (0x4ef7a7); 8, 9 nor 4 (0x4ef7b5); 10, 11 not alive (0x4ef7d8); 12, 13 not a soldier
// (0x4ef7dd); 14, 15 the action 4 (0x4ef7e3); 16, 17 in no company (0x4ef7eb); 18, 19 of another kind (0x4ef806); 20,
// 21 more figures (0x4ef839).
int __thiscall GodTurnSoldiersBack(void *self, int figure)
{
    const int hostile = core::reimpl::Function<SelfOneFn>(kGodHostileInPerson)(self, figure); // 0x4ef779
    if ((U(hostile) & 0xffu) == 0) {                                                          // 0x4ef780
        Branch(0);
        return hostile;
    }
    Branch(1);
    const u8 god = Byte(FigureAt(U(figure)) + kFigSubKind); // 0x4ef78e
    u32 eax = WithAl(U(figure) * 97u, god);
    u32 kind = 0;
    if (god == 6) { // 0x4ef797
        Branch(2);
        return core::site::Function<SelfOneFn>(kGodFollowersReleaseSite)(self, figure); // 0x4ef845
    }
    Branch(3);
    if (god == 0x0a) { // 0x4ef79f
        Branch(4);
        return core::site::Function<SelfOneFn>(kGodFollowersReleaseSite)(self, figure); // 0x4ef845
    }
    Branch(5);
    if (god != 5) { // 0x4ef7a7
        Branch(6);
        if (god != 4) { // 0x4ef7b5
            Branch(8);
            return S(eax);
        }
        Branch(9);
        kind = 4; // 0x4ef7bb
    }
    else {
        Branch(7);
        kind = 0x0a; // 0x4ef7a9
    }
    const u32 end = kFigureTable.End() + kFigKind;
    int number = 1;
    for (u32 man = FigureAt(1) + kFigKind;; ++number) {
        const u32 f = man - kFigKind;
        if (Byte(f + kFigState) != 1) { // 0x4ef7d8
            Branch(10);
        }
        else if (Branch(11), Byte(f + kFigKind) != 0x29) { // 0x4ef7dd
            Branch(12);
        }
        else if (Branch(13), Byte(f + kFigAction) == 4) { // 0x4ef7e3
            Branch(14);
        }
        else {
            Branch(15);
            const s32 company = SignedWord(f + kFigArmy); // 0x4ef7e5
            eax = U(company);
            if (company == 0) { // 0x4ef7eb
                Branch(16);
            }
            else {
                Branch(17);
                const u32 army = kArmyTable + U(company) * kArmyTable.size;
                eax = kind;                          // 0x4ef7f7
                if (Byte(army + kArmyKind) != kind) { // 0x4ef806
                    Branch(18);
                }
                else {
                    Branch(19);
                    SetByte(f + kFigAction, 3);                                            // 0x4ef80b
                    eax = U(core::reimpl::Function<TwoFn>(kFigureRouteRemove)(number, 1)); // 0x4ef80f
                    SetWord(army + kArmyWord56, 0xff);                                     // 0x4ef814
                    SetWord(army + kArmyWord54, 0xff);
                    SetByte(army + kArmyByte66, 1); // 0x4ef825
                }
            }
        }
        man += kFigureTable.size;
        if (man < end) { // 0x4ef839
            Branch(20);
            continue;
        }
        Branch(21);
        return S(eax);
    }
}

// 0x569e10. A place above 7 gives shifts of 32 bits and more, taken modulo 32 as the processor does. Marks: 0, 1 not
// above 15 (0x569e64); 2, 3 not below 0 (0x569e6f).
int __thiscall FigureNibbleAdd(void *self, int figure, int place, int amount)
{
    static_cast<void>(self);
    const u32 shift = U(place) * 4u & 31u; // 0x569e20
    const u32 mask = 0x0fu << shift;       // 0x569e2a
    const u32 at = FigureAt(U(figure)) + kFigNibbles;
    const u32 word = Word(at); // 0x569e34
    s32 value = S(((word & mask) >> shift) + U(amount));
    if (value <= 0x0f) { // 0x569e64
        Branch(0);
        if (value >= 0) { // 0x569e6f
            Branch(2);
        }
        else {
            Branch(3);
            value = 0; // 0x569e71
        }
    }
    else {
        Branch(1);
        value = 0x0f; // 0x569e66
    }
    const u32 eax = (U(value) & 0x0fu) << shift; // 0x569e78
    SetWord(at, (~mask & word) | eax);           // 0x569e80
    return S(eax);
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

// Memory of the game: every record of a table, at the game's own address and count (core/reimpl maps them).
constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}
constexpr Region ArmyField(DWORD field, DWORD size)
{
    return Region(kArmyTable.address + field, size, kArmyTable.size, kArmyTable.count);
}
constexpr Region kRouteOwners{kRouteOwnerTable.address, 2, kRouteOwnerTable.size, kRouteOwnerTable.count};

const Region kTimersWrites[] = {ArmyField(kArmyOrder, 2),   ArmyField(kArmyCount50, 2), ArmyField(kArmyCount5c, 4),
                                ArmyField(kArmyCount64, 2), ArmyField(kArmyByte93, 1),  FigureField(kFigAction, 1),
                                FigureField(0x3a, 2),       kRouteOwners};
// 0x4ef0f0 writes the followers' +0xe and +0x68.
const Region kTurnWrites[] = {ArmyField(kArmyWord54, 4),  ArmyField(kArmyByte66, 1), FigureField(kFigState, 1),
                              FigureField(kFigAction, 1), FigureField(0x3a, 2),      FigureField(0x68, 2),
                              kRouteOwners};
const Region kNibbleWrites[] = {FigureField(kFigNibbles, 2)};

const Callee kTimersCallees[] = {Ours(kFigureRouteRemove)};
const Callee kTurnCallees[] = {Ours(kGodHostileInPerson), Twice(kGodFollowersReleaseSite), Ours(kFigureRouteRemove)};

} // namespace

const Replaced kCompaniesTimersUpdate{"company_timers", 0x4df410, {0x53, 0x55, 0x56, 0x57, 0xbe, 0x3a, 0x7c, 0xdb},
                                      Cdecl(0), Stateful(&CompaniesTimersUpdate, kTimersWrites),
                                      Calls(kTimersCallees), Branches(48)};
const Replaced kGodTurnSoldiersBack{"god_soldiers", 0x4ef770, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9},
                                    Thiscall(1), Stateful(&GodTurnSoldiersBack, kTurnWrites), Calls(kTurnCallees),
                                    Branches(22)};
const Replaced kFigureNibbleAdd{"nibble_add", 0x569e10, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x8b, 0x5c, 0x24},
                                Thiscall(3), Stateful(&FigureNibbleAdd, kNibbleWrites), Branches(4)};

} // namespace zeus::reimpl
