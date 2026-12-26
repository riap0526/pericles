// Where a walking figure is sent next, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4ab640, 0x4ab770,
// 0x4b5eb0, 0x4cd450, 0x4cd5b0, 0x4ce220, 0x4ce2d0, 0x4ce400, 0x4d05f0, 0x4e9310, 0x4f7c40, 0x4f7ce0, 0x4f7ff0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. A number read from a record is used as it is, counted from where the
// table is now. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/walker_orders.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/agora_vendor.h"
#include "games/zeus/reimpl/event_god_queries.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure/hero_targets.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/route_flood.h"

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
// Tables that do not move, indexed by a number nobody checked.
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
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
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}
u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using ThreeFn = int(__cdecl *)(int a, int b, int c);
using FourFn = int(__cdecl *)(int a, int b, int c, int d);
using SelfTwoFn = int(__thiscall *)(void *self, int a, int b);

// The figure's fields.
constexpr u32 kFigKind = 0x0a;      // byte
constexpr u32 kFigSubKind = 0x0b;   // byte
constexpr u32 kFigState = 0x0e;     // byte: 1 alive, 2 to be deleted
constexpr u32 kFigX = 0x14;         // word, signed
constexpr u32 kFigY = 0x16;         // word, signed
constexpr u32 kFigToX = 0x24;       // word
constexpr u32 kFigToY = 0x26;       // word
constexpr u32 kFigFromX = 0x2c;     // word
constexpr u32 kFigFromY = 0x2e;     // word
constexpr u32 kFigTimer = 0x36;     // word
constexpr u32 kFigAction = 0x38;    // byte
constexpr u32 kFigHome = 0x5a;      // word, signed: a building
constexpr u32 kFigGoingTo = 0x5e;   // word, signed: a building
constexpr u32 kFigByte65 = 0x65;    // byte
constexpr u32 kFigFireCount = 0x6b; // byte
constexpr u32 kFigIntruderCount = 0x80; // byte
constexpr u32 kFigTarget = 0x82;    // word, signed: a figure
constexpr u32 kFigWord84 = 0x84, kFigWord86 = 0x86, kFigWord88 = 0x88; // words
constexpr u32 kFigReady = 0x92;     // byte
constexpr u32 kFigClaim = 0x138;    // dword: the figure or building that has claimed this one
constexpr u32 kFigCursor = 0x164;   // dword: a figure

// The building's.
constexpr u32 kBldX = 0x06;         // word
constexpr u32 kBldY = 0x08;         // word
constexpr u32 kBldType = 0x10;      // word, signed
constexpr u32 kBldRoadX = 0x26;     // word, signed
constexpr u32 kBldRoadY = 0x28;     // word, signed
constexpr u32 kBldFigure = 0x30;    // word
constexpr u32 kBldWord4a = 0x4a;    // word

constexpr u32 kFires = 0x91ec44;         // dword, signed
constexpr u32 kFireDistance = 0x91ec38;  // dword, signed: what 0x493510 found
constexpr u32 kIntruders = 0xef57d4;     // dword, signed
constexpr u32 kPresentFigure = 0xef57ec; // dword
constexpr u32 kTurnBackFlag = 0xfe9312;  // word
constexpr u32 kMapOffset = 0xda2f80;     // dword added to a tile number
constexpr u32 kSteps = 0x1079460;        // dword a tile, signed: the last search's
constexpr u32 kTypeFlags = 0xef60b0;     // byte a building type
constexpr u32 kMostListed = 300;

} // namespace

const core::site::Site kClosestIntruderSite{"closest_intruder", 0x4cd710,
    {0x51, 0x53, 0x55, 0x8b, 0x6c, 0x24, 0x14, 0x56}};
const core::site::Site kServiceAnySite{"service_any", 0x4e9160, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x56, 0xe8, 0xb5}};
const core::site::Site kServiceSite2{"service_2", 0x4e8f80, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};
const core::site::Site kServiceSite4{"service_4", 0x4e8fe0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};
const core::site::Site kServiceNoneSite{"service_none", 0x469300, {0x32, 0xc0, 0xc3, 0x90, 0x90, 0x90, 0x90, 0x90}};
const core::site::Site kServiceSite9{"service_9", 0x4e90d0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};
const core::site::Site kServiceSiteA{"service_a", 0x4e9140, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};
const core::site::Site kServiceSiteB{"service_b", 0x4e8f50, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};
const core::site::Site kServiceSiteC{"service_c", 0x4e9230, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};
const core::site::Site kServiceSiteD{"service_d", 0x4e9260, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}};

// 0x4ab640. eax is the offset of the building's record. Marks: 0, 1 a building (0x4ab670).
int __thiscall CarrierGoNextBuilding(void *self, int figure)
{
    const u32 f = FigureAt(U(figure));
    const s32 after = SignedWord(f + kFigGoingTo) + 1;                                              // 0x4ab652
    const int found = core::reimpl::Function<SelfTwoFn>(kBuildingFindForFigure)(self, figure, after); // 0x4ab65c
    core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1);                                   // 0x4ab666
    if (found != 0) {                                                                               // 0x4ab670
        Branch(0);
        const u32 b = BuildingAt(U(found));
        const u16 x = Word(b + kBldX); // 0x4ab6c1
        const u16 y = Word(b + kBldY);
        SetWord(f + kFigToX, x); // 0x4ab6cf
        SetWord(f + kFigToY, y);
        SetByte(f + kFigAction, 7);          // 0x4ab6dd
        SetWord(f + kFigGoingTo, U(found)); // 0x4ab6e4
        return S(U(found) * kBuildingTable.size);
    }
    Branch(1);
    const s32 home = SignedWord(f + kFigHome); // 0x4ab672
    const u32 b = BuildingAt(U(home));
    const u16 x = Word(b + kBldRoadX); // 0x4ab689
    const u16 y = Word(b + kBldRoadY);
    SetWord(f + kFigToX, x); // 0x4ab697
    SetWord(f + kFigToY, y);
    SetByte(f + kFigAction, 9); // 0x4ab6a5
    return S(U(home) * kBuildingTable.size);
}

// 0x4ab770. eax is the offset of the figure's record. Marks: 0, 1 a building (0x4ab78d).
int __thiscall CarrierGoFirstBuilding(void *self, int figure)
{
    const u32 f = FigureAt(U(figure));
    const int found = core::reimpl::Function<SelfTwoFn>(kBuildingFindForFigure)(self, figure, 0); // 0x4ab779
    core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1);                                 // 0x4ab783
    if (found != 0) {                                                                             // 0x4ab78d
        Branch(0);
        const u32 b = BuildingAt(U(found));
        const u16 x = Word(b + kBldX); // 0x4ab7ef
        const u16 y = Word(b + kBldY);
        SetWord(f + kFigToX, x); // 0x4ab800
        SetWord(f + kFigToY, y);
        SetByte(f + kFigAction, 0x0b);       // 0x4ab80e
        SetWord(f + kFigGoingTo, U(found)); // 0x4ab815
        return S(U(figure) * kFigureTable.size);
    }
    Branch(1);
    const u32 b = BuildingAt(U(SignedWord(f + kFigHome))); // 0x4ab79c
    const u16 x = Word(b + kBldRoadX);                     // 0x4ab7b2
    const u16 y = Word(b + kBldRoadY);
    SetWord(f + kFigToX, x); // 0x4ab7c0
    SetWord(f + kFigToY, y);
    SetByte(f + kFigAction, 9); // 0x4ab7ce
    return S(U(figure) * kFigureTable.size);
}

// 0x4b5eb0. Marks: 0, 1 the flag is 0 (0x4b5eb8).
int __cdecl FigureTurnBackIfFlag(int figure)
{
    if (Word(kTurnBackFlag) == 0) { // 0x4b5eb8
        Branch(0);
        return S(WithAl(core::reimpl::EntryRegisters().eax, 0));
    }
    Branch(1);
    const u32 f = FigureAt(U(figure));
    SetWord(f + kFigTimer, 0);                                                      // 0x4b5ecc
    SetByte(f + kFigAction, 0x0c);                                                  // 0x4b5ed5
    SetWord(f + kFigToX, Word(f + kFigFromX));                                      // 0x4b5ee3
    SetWord(f + kFigToY, Word(f + kFigFromY));                                      // 0x4b5ef1
    const int left = core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4b5ef8
    return S(WithAl(U(left), 1));
}

// 0x4cd450. The count goes on while the search finds nothing. Marks: 0, 1 a fire (0x4cd45a); 2 .. 17 not the action 5,
// 4, 6, 7, 0xa, 0xb, 0xc, 0xd (0x4cd479 .. 0x4cd4bf); 18, 19 the 20th time (0x4cd4d9); 20, 21 a burning building
// (0x4cd4fd); 22, 23 not above 25 away (0x4cd50c); 24, 25 nobody idle (0x4cd544); 26, 27 this one is it (0x4cd548).
int __cdecl SuperintendentSeekFire(int figure)
{
    if (S(Dword(kFires)) > 0) { // 0x4cd45a
        Branch(0);
    }
    else {
        Branch(1);
        return 0;
    }
    const u32 f = FigureAt(U(figure));
    const u8 action = Byte(f + kFigAction); // 0x4cd471
    if (action == 5) {                      // 0x4cd479
        Branch(3);
        return 0;
    }
    Branch(2);
    if (action == 4) { // 0x4cd483
        Branch(5);
        return 0;
    }
    Branch(4);
    if (action == 6) { // 0x4cd48d
        Branch(7);
        return 0;
    }
    Branch(6);
    if (action == 7) { // 0x4cd497
        Branch(9);
        return 0;
    }
    Branch(8);
    if (action == 0x0a) { // 0x4cd4a1
        Branch(11);
        return 0;
    }
    Branch(10);
    if (action == 0x0b) { // 0x4cd4ab
        Branch(13);
        return 0;
    }
    Branch(12);
    if (action == 0x0c) { // 0x4cd4b5
        Branch(15);
        return 0;
    }
    Branch(14);
    if (action == 0x0d) { // 0x4cd4bf
        Branch(17);
        return 0;
    }
    Branch(16);
    const u8 count = static_cast<u8>(Byte(f + kFigFireCount) + 1u); // 0x4cd4c7
    SetByte(f + kFigFireCount, count);                              // 0x4cd4d1
    if (count >= 0x14) {                                            // 0x4cd4d9
        Branch(18);
    }
    else {
        Branch(19);
        return 0;
    }
    const s32 y = SignedWord(f + kFigY); // 0x4cd4e1
    const s32 x = SignedWord(f + kFigX);
    const int fire = core::reimpl::Function<TwoFn>(kClosestBurningRuin)(x, y); // 0x4cd4f1
    if (fire > 0) {                                                            // 0x4cd4fd
        Branch(20);
    }
    else {
        Branch(21);
        return 0;
    }
    if (S(Dword(kFireDistance)) <= 0x19) { // 0x4cd50c
        Branch(22);
    }
    else {
        Branch(23);
        return 0;
    }
    SetByte(f + kFigFireCount, 0); // 0x4cd51b
    const u32 b = BuildingAt(U(fire));
    const s32 toY = SignedWord(b + kBldRoadY); // 0x4cd52a
    const s32 toX = SignedWord(b + kBldRoadX);
    const int idle = core::reimpl::Function<TwoFn>(kClosestIdleSuperintendent)(toX, toY); // 0x4cd53a
    int sent = figure;
    if (idle == 0) { // 0x4cd544
        Branch(24);
    }
    else {
        Branch(25);
        if (idle == figure) { // 0x4cd548
            Branch(26);
        }
        else {
            Branch(27);
            sent = idle; // 0x4cd54a
        }
    }
    const u16 roadX = Word(b + kBldRoadX); // 0x4cd54f
    const u16 roadY = Word(b + kBldRoadY); // 0x4cd559
    const u32 s = FigureAt(U(sent));
    SetByte(s + kFigFireCount, 0);                              // 0x4cd568
    SetByte(s + kFigAction, 0x0a);                              // 0x4cd56f
    SetWord(s + kFigToX, roadX);                                // 0x4cd576
    SetWord(s + kFigToY, roadY);                                // 0x4cd57d
    SetWord(s + kFigGoingTo, U(fire));                          // 0x4cd584
    core::reimpl::Function<TwoFn>(kFigureRouteRemove)(sent, 1); // 0x4cd58b
    SetWord(b + kBldFigure, U(sent));                           // 0x4cd593
    return 1;
}

// 0x4cd5b0. Unlike above, the count starts again before the search, and once more after it. Marks: 0, 1 an intruder
// (0x4cd5ba); 2 .. 17 not the action 5, 4, 6, 7, 0xa, 0xb, 0xc, 0xd (0x4cd5da .. 0x4cd620); 18, 19 the 10th time
// (0x4cd63a); 20, 21 one near enough (0x4cd667); 22, 23 nobody idle (0x4cd69c); 24, 25 this one is it (0x4cd6a0).
int __cdecl SuperintendentSeekIntruder(int figure)
{
    if (S(Dword(kIntruders)) > 0) { // 0x4cd5ba
        Branch(0);
    }
    else {
        Branch(1);
        return 0;
    }
    const u32 f = FigureAt(U(figure));
    const u8 action = Byte(f + kFigAction); // 0x4cd5d2
    if (action == 5) {                      // 0x4cd5da
        Branch(3);
        return 0;
    }
    Branch(2);
    if (action == 4) { // 0x4cd5e4
        Branch(5);
        return 0;
    }
    Branch(4);
    if (action == 6) { // 0x4cd5ee
        Branch(7);
        return 0;
    }
    Branch(6);
    if (action == 7) { // 0x4cd5f8
        Branch(9);
        return 0;
    }
    Branch(8);
    if (action == 0x0a) { // 0x4cd602
        Branch(11);
        return 0;
    }
    Branch(10);
    if (action == 0x0b) { // 0x4cd60c
        Branch(13);
        return 0;
    }
    Branch(12);
    if (action == 0x0c) { // 0x4cd616
        Branch(15);
        return 0;
    }
    Branch(14);
    if (action == 0x0d) { // 0x4cd620
        Branch(17);
        return 0;
    }
    Branch(16);
    const u8 count = static_cast<u8>(Byte(f + kFigIntruderCount) + 1u); // 0x4cd628
    SetByte(f + kFigIntruderCount, count);                              // 0x4cd632
    if (count >= 0x0a) {                                                // 0x4cd63a
        Branch(18);
    }
    else {
        Branch(19);
        return 0;
    }
    SetByte(f + kFigIntruderCount, 0);   // 0x4cd642
    const s32 y = SignedWord(f + kFigY); // 0x4cd64b
    const s32 x = SignedWord(f + kFigX);
    const int intruder = core::site::Function<ThreeFn>(kClosestIntruderSite)(x, y, 0x1e); // 0x4cd65b
    if (intruder > 0) {                                                                   // 0x4cd667
        Branch(20);
    }
    else {
        Branch(21);
        return 0;
    }
    SetByte(f + kFigIntruderCount, 0); // 0x4cd678
    const u32 t = FigureAt(U(intruder));
    const s32 toY = SignedWord(t + kFigY); // 0x4cd682
    const s32 toX = SignedWord(t + kFigX);
    const int idle = core::reimpl::Function<TwoFn>(kClosestIdleSuperintendent)(toX, toY); // 0x4cd692
    int sent = figure;
    if (idle == 0) { // 0x4cd69c
        Branch(22);
    }
    else {
        Branch(23);
        if (idle == figure) { // 0x4cd6a0
            Branch(24);
        }
        else {
            Branch(25);
            sent = idle; // 0x4cd6a2
        }
    }
    const u32 s = FigureAt(U(sent));
    SetByte(s + kFigIntruderCount, 0);                             // 0x4cd6b2
    SetByte(s + kFigAction, 0x0c);                                 // 0x4cd6b9
    SetWord(s + kFigToX, Word(t + kFigX));                         // 0x4cd6c7
    SetWord(s + kFigToY, Word(t + kFigY));                         // 0x4cd6d5
    core::reimpl::Function<TwoFn>(kFigureLinkTarget)(sent, intruder); // 0x4cd6dc
    SetWord(t + kFigWord84, U(sent));                              // 0x4cd6e1
    SetWord(s + kFigWord88, Word(t + kFigWord86));                 // 0x4cd6f2
    core::reimpl::Function<TwoFn>(kFigureRouteRemove)(sent, 1);    // 0x4cd6f9
    return 1;
}

// 0x4ce220. No jump.
int __cdecl VendorGoHome(int figure)
{
    const u32 f = FigureAt(U(figure));
    SetByte(f + kFigAction, 7);                                          // 0x4ce232
    SetWord(f + kFigToX, Word(f + kFigFromX));                           // 0x4ce240
    SetWord(f + kFigToY, Word(f + kFigFromY));                           // 0x4ce24e
    return core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4ce255
}

// 0x4ce2d0. Marks: 0, 1 nothing left to carry (0x4ce2e0).
int __cdecl VendorHomeOrDone(int figure)
{
    if ((U(core::reimpl::Function<OneFn>(kVendorCarriesAnything)(figure)) & 0xffu) == 0) { // 0x4ce2e0
        Branch(0);
        SetByte(FigureAt(U(figure)) + kFigState, 2); // 0x4ce2f6
        return S(U(figure) * 97u);
    }
    Branch(1);
    return core::reimpl::Function<OneFn>(kVendorGoHome)(figure); // 0x4ce2e3
}

// 0x4ce400. No jump.
int __cdecl VendorHomeOrDoneB(int figure)
{
    return core::reimpl::Function<OneFn>(kVendorHomeOrDone)(figure); // 0x4ce405
}

// 0x4d05f0. One claimed by another building than the present figure's (with the flag) is let go when that building is
// of the type 0x2e: the figures of the kind 0x35 that go for it get the action 6, and 0x4e32c0 is called with the
// number after the last figure's instead of its own, as in the original. Marks: 0, 1 not alive (0x4d0614); 2, 3 +0x65
// (0x4d0622); 4, 5 not of the kind (0x4d063b); 6, 7 the action 4 (0x4d0649); 8, 9 0xa (0x4d0651); 10, 11 not claimed
// (0x4d0661); 12, 13 by the present figure's building (0x4d0675); 14, 15 no flag (0x4d0679); 16, 17 any +0xb will do
// (0x4d0687); 18, 19 another +0xb (0x4d0698); 20, 21 that building again (0x4d06b0); 22, 23 not claimed again
// (0x4d06b4); 24, 25 a building of another type (0x4d06cb); 26, 27 another target (0x4d06d8); 28, 29 not of the kind
// 0x35 (0x4d06dd); 30, 31 more figures (0x4d06ed); 32, 33 the list is full (0x4d0736); 34, 35 more figures (0x4d0745);
// 36, 37 nobody (0x4d074d); 38, 39 no way to any (0x4d0771); 40, 41 too far (0x4d0787).
int __cdecl FindFreeKind33(int x, int y, int steps, int kind, int flag)
{
    volatile u32 tiles[kMostListed];
    u32 figures[kMostListed];
    u32 listed = 0;
    const u32 end = kFigureTable.End();
    u32 number = 1;
    for (u32 f = FigureAt(1);;) {
        // Whether the figure goes on the list.
        const bool free = [&] {
            if (Byte(f + kFigState) != 1) { // 0x4d0614
                Branch(0);
                return false;
            }
            Branch(1);
            if (Byte(f + kFigByte65) != 0) { // 0x4d0622
                Branch(2);
                return false;
            }
            Branch(3);
            const int is33 = core::reimpl::Function<OneFn>(kTypeIs33)(Byte(f + kFigKind)); // 0x4d0631
            if ((U(is33) & 0xffu) == 0) {                                                  // 0x4d063b
                Branch(4);
                return false;
            }
            Branch(5);
            const u8 action = Byte(f + kFigAction); // 0x4d0641
            if (action == 4) {                      // 0x4d0649
                Branch(6);
                return false;
            }
            Branch(7);
            if (action == 0x0a) { // 0x4d0651
                Branch(8);
                return false;
            }
            Branch(9);
            const u32 claim = Dword(f + kFigClaim);                    // 0x4d0657
            const u32 home = FigureAt(Dword(kPresentFigure)) + kFigHome; // 0x4d0659
            if (claim == 0) {                                          // 0x4d0661
                Branch(10);
            }
            else if (Branch(11), claim == U(SignedWord(home))) { // 0x4d0675
                Branch(12);
            }
            else if (Branch(13), (U(flag) & 0xffu) == 0) { // 0x4d0679
                Branch(14);
                return false;
            }
            else {
                Branch(15);
            }
            if (kind == -1) { // 0x4d0687
                Branch(16);
            }
            else {
                Branch(17);
                if (Byte(f + kFigSubKind) != U(kind)) { // 0x4d0698
                    Branch(18);
                    return false;
                }
                Branch(19);
            }
            if (claim == U(SignedWord(home))) { // 0x4d06b0
                Branch(20);
                return true;
            }
            Branch(21);
            if (claim == 0) { // 0x4d06b4
                Branch(22);
                return true;
            }
            Branch(23);
            if (Word(BuildingAt(claim) + kBldType) != 0x2e) { // 0x4d06cb
                Branch(24);
                return false;
            }
            Branch(25);
            for (u32 other = FigureAt(1);;) {
                if (U(SignedWord(other + kFigTarget)) != number) { // 0x4d06d8
                    Branch(26);
                }
                else if (Branch(27), Byte(other + kFigKind) != 0x35) { // 0x4d06dd
                    Branch(28);
                }
                else {
                    Branch(29);
                    SetByte(other + kFigAction, 6); // 0x4d06df
                }
                other += kFigureTable.size;
                if (other < end) { // 0x4d06ed
                    Branch(30);
                    continue;
                }
                Branch(31);
                break;
            }
            core::reimpl::Function<OneFn>(kFigureDropTargetLinks)(S(kFigureTable.Count())); // 0x4d06f4
            SetDword(f + kFigClaim, 0);                                                     // 0x4d06fc
            return true;
        }();
        if (free) {
            const u32 fy = U(SignedWord(f + kFigY)); // 0x4d0702
            const u32 fx = U(SignedWord(f + kFigX));
            figures[listed] = number;                              // 0x4d0713
            tiles[listed] = Dword(kMapOffset) + fx + fy * 228u; // 0x4d071d, 0x4d0732
            if (++listed == kMostListed) {                         // 0x4d0736
                Branch(32);
                break;
            }
            Branch(33);
        }
        f += kFigureTable.size;
        ++number;
        if (f < end) { // 0x4d0745
            Branch(34);
            continue;
        }
        Branch(35);
        break;
    }
    if (listed == 0) { // 0x4d074d
        Branch(36);
        return 0;
    }
    Branch(37);
    const u32 list = static_cast<u32>(reinterpret_cast<std::uintptr_t>(&tiles[0])); // 0x4d075d
    const int place = core::reimpl::Function<FourFn>(kFloodFirstListed)(x, y, S(list), S(listed)); // 0x4d0765
    if (place == 0) {                                                                              // 0x4d0771
        Branch(38);
        return 0;
    }
    Branch(39);
    const u32 at = U(place) - 1u;
    if (S(FixedDword(tiles[at] * 4u + kSteps)) > steps) { // 0x4d0787
        Branch(40);
        return 0;
    }
    Branch(41);
    core::reimpl::Function<TwoFn>(kFigureRouteRemove)(S(Dword(kPresentFigure)), 1); // 0x4d0791
    return S(figures[at]);
}

// 0x4e9310. Marks: 0, 1 the type's byte is not 0 (0x4e9334); 2, 3 +0x4a is not 0 (0x4e9342); 4, 5 a kind above 0xd
// (0x4e9360); 6 .. 19 the fourteen places the jump table 0x4e93fc leads to, by the kind.
int __cdecl WalkerAcceptsBuilding(int figure, int building)
{
    const u32 b = BuildingAt(U(building));
    const u32 left = U(building) * kBuildingTable.size;
    if (FixedByte(U(SignedWord(b + kBldType)) + kTypeFlags) != 0) { // 0x4e9334
        Branch(0);
        return S(WithAl(left, 0));
    }
    Branch(1);
    if (Word(b + kBldWord4a) != 0) { // 0x4e9342
        Branch(2);
        return S(WithAl(left, 0));
    }
    Branch(3);
    const u32 kind = Byte(FigureAt(U(figure)) + kFigSubKind); // 0x4e9356
    if (kind > 0x0d) {                                        // 0x4e9360
        Branch(4);
        return S(WithAl(kind, 0));
    }
    Branch(5);
    // 0x469300 only clears al: the rest of eax is the caller's, the kind here (at most 0xd).
    const auto none = [&] {
        return S(WithAl(kind, U(core::site::Function<OneFn>(kServiceNoneSite)(building)) & 0xffu));
    };
    switch (kind) { // 0x4e9366
    case 0:
        Branch(6);
        return core::site::Function<OneFn>(kServiceAnySite)(building); // 0x4e936e
    case 1:
        Branch(7);
        return core::reimpl::Function<OneFn>(kBuildingIsType2c2d85)(building); // 0x4e9378
    case 2:
        Branch(8);
        return core::site::Function<OneFn>(kServiceSite2)(building); // 0x4e938c
    case 3:
        Branch(9);
        return core::reimpl::Function<OneFn>(kBuildingIsTypeSet4f)(building); // 0x4e93aa
    case 4:
        Branch(10);
        return core::site::Function<OneFn>(kServiceSite4)(building); // 0x4e93a0
    case 5:
        Branch(11);
        return none(); // 0x4e93b4
    case 6:
        Branch(12);
        return core::reimpl::Function<OneFn>(kBuildingIsLivedHouse)(building); // 0x4e93c8
    case 7:
        Branch(13);
        return none(); // 0x4e93d2
    case 8:
        Branch(14);
        return core::reimpl::Function<OneFn>(kBuildingIsType2936)(building); // 0x4e9396
    case 9:
        Branch(15);
        return core::site::Function<OneFn>(kServiceSite9)(building); // 0x4e93be
    case 0x0a:
        Branch(16);
        return core::site::Function<OneFn>(kServiceSiteA)(building); // 0x4e93dc
    case 0x0b:
        Branch(17);
        return core::site::Function<OneFn>(kServiceSiteB)(building); // 0x4e9382
    case 0x0c:
        Branch(18);
        return core::site::Function<OneFn>(kServiceSiteC)(building); // 0x4e93e6
    default:
        Branch(19);
        return core::site::Function<OneFn>(kServiceSiteD)(building); // 0x4e93f0
    }
}

// 0x4f7c40. The kind of animal is chosen without a jump for any but 0x1e. Marks: 0, 1 not of the kind 0x1e (0x4f7c5c);
// 2, 3 an animal (0x4f7c7b).
int __thiscall HunterGoOwnedAnimal(void *self, int figure)
{
    const u32 f = FigureAt(U(figure));
    const u8 kind = Byte(f + kFigKind); // 0x4f7c54
    int wanted = 0x31;
    if (kind != 0x1e) { // 0x4f7c5c
        Branch(0);
        wanted = kind == 0x4c ? 0x4c : 0x32; // 0x4f7c65 .. 0x4f7c6d
    }
    else {
        Branch(1);
    }
    const int animal = core::reimpl::Function<SelfTwoFn>(kNextOwnedOfKind)(self, figure, wanted); // 0x4f7c74
    if (animal != 0) {                                                                            // 0x4f7c7b
        Branch(2);
        const u32 a = FigureAt(U(animal));
        SetWord(f + kFigToX, Word(a + kFigX));                               // 0x4f7ca2
        SetWord(f + kFigToY, Word(a + kFigY));                               // 0x4f7cb0
        SetByte(f + kFigAction, 7);                                          // 0x4f7cb7
        SetDword(f + kFigCursor, U(animal));                                 // 0x4f7cbe
        return core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4f7cc4
    }
    Branch(3);
    return core::reimpl::Function<SelfTwoFn>(kFigureGoHomeWithAction)(self, figure, 9); // 0x4f7c82
}

// 0x4f7ce0. Marks: 0, 1 not alive (0x4f7d13); 2, 3 the action 4 (0x4f7d18); 4, 5 +0x65 (0x4f7d1f); 6, 7 another kind
// (0x4f7d28); 8, 9 another's (0x4f7d30); 10, 11 ready (0x4f7d36); 12, 13 more figures (0x4f7d43); 14, 15 one was found
// (0x4f7d4b).
int __thiscall HunterGoReadyAnimal(void *self, int figure)
{
    const u32 f = FigureAt(U(figure));
    const u32 wanted = 0x31u + (Byte(f + kFigKind) != 0x1e ? 1u : 0u); // 0x4f7cfb .. 0x4f7d05
    const u32 count = kFigureTable.Count();
    const u32 end = kFigureTable.End();
    u32 animal = 1;
    for (u32 a = FigureAt(1);;) {
        if (Byte(a + kFigState) != 1) { // 0x4f7d13
            Branch(0);
        }
        else if (Branch(1), Byte(a + kFigAction) == 4) { // 0x4f7d18
            Branch(2);
        }
        else if (Branch(3), Byte(a + kFigByte65) != 0) { // 0x4f7d1f
            Branch(4);
        }
        else if (Branch(5), Byte(a + kFigKind) != wanted) { // 0x4f7d28
            Branch(6);
        }
        else if (Branch(7), Dword(a + kFigClaim) != U(figure)) { // 0x4f7d30
            Branch(8);
        }
        else if (Branch(9), Byte(a + kFigReady) >= 0x64) { // 0x4f7d36
            Branch(10);
            break;
        }
        else {
            Branch(11);
        }
        a += kFigureTable.size;
        ++animal;
        if (a < end) { // 0x4f7d43
            Branch(12);
            continue;
        }
        Branch(13);
        break;
    }
    if (animal != count) { // 0x4f7d4b
        Branch(14);
        const u32 a = FigureAt(animal);
        SetWord(f + kFigToX, Word(a + kFigX));                               // 0x4f7d70
        SetWord(f + kFigToY, Word(a + kFigY));                               // 0x4f7d7e
        core::reimpl::Function<TwoFn>(kFigureLinkTarget)(figure, S(animal)); // 0x4f7d85
        SetByte(f + kFigAction, 0x0c);                                       // 0x4f7d8c
        SetDword(a + kFigClaim, U(figure));                                  // 0x4f7d94
        return core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4f7d9a
    }
    Branch(15);
    return core::reimpl::Function<SelfTwoFn>(kFigureGoHomeWithAction)(self, figure, 0x0e); // 0x4f7d50
}

// 0x4f7ff0. No jump. The action is written after the call.
int __thiscall FigureGoHomeWithAction(void *self, int figure, int action)
{
    static_cast<void>(self);
    const u32 f = FigureAt(U(figure));
    const u32 b = BuildingAt(U(SignedWord(f + kFigHome))); // 0x4f8003
    const u16 x = Word(b + kBldRoadX);                     // 0x4f8019
    const u16 y = Word(b + kBldRoadY);
    SetWord(f + kFigToX, x); // 0x4f8027
    SetWord(f + kFigToY, y);
    const int left = core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4f8035
    SetByte(f + kFigAction, U(action));                                            // 0x4f8041
    return left;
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
constexpr Region BuildingField(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}
// What 0x4d8990 writes, with the routes' owners.
constexpr Region kRoute{kFigureTable.address + 0x3a, 2, kFigureTable.size, kFigureTable.count};
constexpr Region kRouteOwners{kRouteOwnerTable.address, 2, kRouteOwnerTable.size, kRouteOwnerTable.count};
constexpr Region kDistances{0xf13958, 8}; // |dy| and |dx| of the searches

const Region kCarrierWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1), FigureField(kFigGoingTo, 2),
                                 kRoute, kRouteOwners};
const Region kTurnBackWrites[] = {FigureField(kFigToX, 4), FigureField(kFigTimer, 2), FigureField(kFigAction, 1),
                                  kRoute, kRouteOwners};
// 0x493510's distance and count of ruins, and every building's +0x30.
const Region kFireWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1), FigureField(kFigGoingTo, 2),
                              FigureField(kFigFireCount, 1), BuildingField(kBldFigure, 2), {kFireDistance, 4},
                              {0x91ec40, 4}, kDistances, kRoute, kRouteOwners};
constexpr DWORD kTiles = 0xcb10;
// What the search over a list writes (0x588b20): its marks, the distances with 228 dwords either side, the queue, the
// search's numbers.
#define ZEUS_FLOOD_LIST_WRITES                                                                                         \
    {0xffa580, kTiles * 4}, {kSteps - 228 * 4, (kTiles + 2 * 228) * 4}, {0x10ac0a0, kTiles * 4}, {0x102d1c4, 4},       \
        {0x102d1f4, 12}, {0x10df2c0, 4}
// 0x4cd710: its best distance and count, and its two lists of 100 dwords.
const Region kIntruderWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1),
                                  FigureField(kFigIntruderCount, 1), FigureField(kFigTarget, 4),
                                  FigureField(kFigWord88, 2), FigureField(0x10c, 4), {0xdbb834, 4}, {0xdb6ed4, 4},
                                  {0xdb6d44, 400}, {0xdb6bb4, 400}, kDistances, kRoute, kRouteOwners,
                                  ZEUS_FLOOD_LIST_WRITES};
const Region kGoHomeWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1), kRoute, kRouteOwners};
const Region kVendorWrites[] = {FigureField(kFigState, 1), FigureField(kFigToX, 4), FigureField(kFigAction, 1), kRoute,
                                kRouteOwners};
// 0x4e32c0's too: with the number after the last figure's it writes to the first route's record.
const Region kFindWrites[] = {FigureField(kFigAction, 1), FigureField(kFigTarget, 2), FigureField(0x10c, 4),
                              FigureField(kFigClaim, 4), {kRouteTable.address + 0x10c, 4}, kRoute, kRouteOwners,
                              ZEUS_FLOOD_LIST_WRITES};
const Region kOwnedWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1), FigureField(kFigCursor, 4), kRoute,
                               kRouteOwners};
const Region kReadyWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1), FigureField(kFigTarget, 2),
                               FigureField(0x10c, 4), FigureField(kFigClaim, 4), kRoute, kRouteOwners};
// Nothing. Not pure: some of its callees are the original's, and core/reimpl lets a pure function call only pure ones.
const Region kNoWrites[] = {{0x91ea0c, 4}};

#undef ZEUS_FLOOD_LIST_WRITES

const Callee kCarrierCallees[] = {Ours(kBuildingFindForFigure), Ours(kFigureRouteRemove)};
const Callee kRemoveCallees[] = {Ours(kFigureRouteRemove)};
const Callee kFireCallees[] = {Ours(kClosestBurningRuin), Ours(kClosestIdleSuperintendent), Ours(kFigureRouteRemove)};
const Callee kIntruderCallees[] = {Twice(kClosestIntruderSite), Ours(kClosestIdleSuperintendent),
                                   Ours(kFigureLinkTarget), Ours(kFigureRouteRemove)};
const Callee kVendorCallees[] = {Ours(kVendorCarriesAnything), Ours(kVendorGoHome)};
const Callee kVendorBCallees[] = {Ours(kVendorHomeOrDone)};
const Callee kFindCallees[] = {Ours(kTypeIs33), Ours(kFigureDropTargetLinks), Ours(kFloodFirstListed),
                               Ours(kFigureRouteRemove)};
const Callee kAcceptsCallees[] = {Twice(kServiceAnySite), Ours(kBuildingIsType2c2d85), Twice(kServiceSite2),
                                  Ours(kBuildingIsTypeSet4f), Twice(kServiceSite4), Twice(kServiceNoneSite),
                                  Ours(kBuildingIsLivedHouse), Ours(kBuildingIsType2936), Twice(kServiceSite9),
                                  Twice(kServiceSiteA), Twice(kServiceSiteB), Twice(kServiceSiteC),
                                  Twice(kServiceSiteD)};
const Callee kOwnedCallees[] = {Ours(kNextOwnedOfKind), Ours(kFigureGoHomeWithAction), Ours(kFigureRouteRemove)};
const Callee kReadyCallees[] = {Ours(kFigureLinkTarget), Ours(kFigureGoHomeWithAction), Ours(kFigureRouteRemove)};

} // namespace

const Replaced kCarrierGoNextBuilding{"carrier_next", 0x4ab640, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d},
                                      Thiscall(1), Stateful(&CarrierGoNextBuilding, kCarrierWrites),
                                      Calls(kCarrierCallees), Branches(2)};
const Replaced kCarrierGoFirstBuilding{"carrier_first", 0x4ab770, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x6a, 0x00},
                                       Thiscall(1), Stateful(&CarrierGoFirstBuilding, kCarrierWrites),
                                       Calls(kCarrierCallees), Branches(2)};
const Replaced kFigureTurnBackIfFlag{"turn_back", 0x4b5eb0, {0x66, 0x83, 0x3d, 0x12, 0x93, 0xfe, 0x00, 0x00},
                                     Cdecl(1), Stateful(&FigureTurnBackIfFlag, kTurnBackWrites), Calls(kRemoveCallees),
                                     Branches(2)};
const Replaced kSuperintendentSeekFire{"seek_fire", 0x4cd450, {0xa1, 0x44, 0xec, 0x91, 0x00, 0x55, 0x56, 0x57},
                                       Cdecl(1), Stateful(&SuperintendentSeekFire, kFireWrites), Calls(kFireCallees),
                                       Branches(28)};
const Replaced kSuperintendentSeekIntruder{"seek_intruder", 0x4cd5b0, {0xa1, 0xd4, 0x57, 0xef, 0x00, 0x53, 0x55, 0x56},
                                           Cdecl(1), Stateful(&SuperintendentSeekIntruder, kIntruderWrites),
                                           Calls(kIntruderCallees), Branches(26)};
const Replaced kVendorGoHome{"vendor_home", 0x4ce220, {0x8b, 0x4c, 0x24, 0x04, 0x6a, 0x01, 0x51, 0x8d}, Cdecl(1),
                             Stateful(&VendorGoHome, kGoHomeWrites), Calls(kRemoveCallees), Branches(0)};
const Replaced kVendorHomeOrDone{"vendor_done", 0x4ce2d0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x56, 0xe8, 0x85},
                                 Cdecl(1), Stateful(&VendorHomeOrDone, kVendorWrites), Calls(kVendorCallees),
                                 Branches(2)};
const Replaced kVendorHomeOrDoneB{"vendor_done_b", 0x4ce400, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xc6, 0xfe}, Cdecl(1),
                                  Stateful(&VendorHomeOrDoneB, kVendorWrites), Calls(kVendorBCallees), Branches(0)};
const Replaced kFindFreeKind33{"free_kind33", 0x4d05f0, {0x81, 0xec, 0x60, 0x09, 0x00, 0x00, 0x53, 0x8a}, Cdecl(5),
                               Stateful(&FindFreeKind33, kFindWrites), Calls(kFindCallees), Branches(42)};
const Replaced kWalkerAcceptsBuilding{"walker_accepts", 0x4e9310, {0x8b, 0x4c, 0x24, 0x08, 0x53, 0x8d, 0x04, 0xcd},
                                      Cdecl(2), Stateful(&WalkerAcceptsBuilding, kNoWrites), Calls(kAcceptsCallees),
                                      Branches(20)};
const Replaced kHunterGoOwnedAnimal{"hunter_owned", 0x4f7c40, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8b},
                                    Thiscall(1), Stateful(&HunterGoOwnedAnimal, kOwnedWrites), Calls(kOwnedCallees),
                                    Branches(4)};
const Replaced kHunterGoReadyAnimal{"hunter_ready", 0x4f7ce0, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57},
                                    Thiscall(1), Stateful(&HunterGoReadyAnimal, kReadyWrites), Calls(kReadyCallees),
                                    Branches(16)};
const Replaced kFigureGoHomeWithAction{"go_home_action", 0x4f7ff0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x6a, 0x01, 0x51},
                                       Thiscall(2), Stateful(&FigureGoHomeWithAction, kGoHomeWrites),
                                       Calls(kRemoveCallees), Branches(0)};

} // namespace zeus::reimpl
