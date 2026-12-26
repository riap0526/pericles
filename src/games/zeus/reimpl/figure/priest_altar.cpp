// A priest's errand for a sacrifice, and the wait for the sanctuary's altar, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4e9930, 0x4ea140,
// 0x4ea1a0, 0x4ea2b0, 0x4ea390).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. A number read from a record is used as it is, counted from where the
// table is now. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/priest_altar.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building/model_queries.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/legion_figure_jobs.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s8 = std::int8_t;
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
// Where a game variable is, as a number: what the original leaves in eax when it has computed that address.
u32 AddressOf(u32 address)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(At<volatile u8>(address)));
}
void *Object(u32 address) // an object of the game as a method's this
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

using NoneFn = int(__cdecl *)();
using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using SelfOneFn = int(__thiscall *)(void *self, int a);

// The figure's fields.
constexpr u32 kFigKind = 0x0a;      // byte
constexpr u32 kFigSubKind = 0x0b;   // byte
constexpr u32 kFigState = 0x0e;     // byte: 2 to be deleted
constexpr u32 kFigDirection = 0x11; // byte
constexpr u32 kFigFacing = 0x12;    // byte
constexpr u32 kFigToX = 0x24;       // word
constexpr u32 kFigToY = 0x26;       // word
constexpr u32 kFigAction = 0x38;    // byte
constexpr u32 kFigHome = 0x5a;      // word, signed: a building
constexpr u32 kFigStorage = 0x5e;   // word: a building
constexpr u32 kFigTarget = 0x82;    // word, signed: a figure
constexpr u32 kFigBrought = 0x128;  // dword: a figure
constexpr u32 kFigClaim = 0x138;    // dword: the figure that has claimed this one

// The building's.
constexpr u32 kBldType = 0x10;      // word, signed
constexpr u32 kBldPart = 0x12;      // word, signed: how many buildings after the first part's
constexpr u32 kBldRoadX = 0x26;     // word
constexpr u32 kBldRoadY = 0x28;     // word
constexpr u32 kBldByte32 = 0x32;    // byte
constexpr u32 kBldCeremony = 0x50;  // word: 1 while the altar is in use
constexpr u32 kBldPriests = 0x9e;   // byte
constexpr u32 kBldOffering = 0x9f;  // byte: 0 none, 1 goods, 2 and 3 animals
constexpr u32 kBldQueue = 0xa1;     // byte, signed

constexpr u32 kKindBull = 0x4c;
constexpr u32 kHerds = 0xf0e4c8;  // the object of 0x4f8300, which does not read it
constexpr u32 kModels = 0xfe5100; // the object of 0x540020 and 0x546550

} // namespace

const core::site::Site kModelIsAltarSite{"model_is_altar", 0x546550, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xa6, 0x5c}};

// 0x4e9930. Marks: 0, 1 no animal (0x4e9953); 2, 3 not of the kind 0x4c (0x4e9984); 4, 5 its +0xb is not 2 (0x4e998a);
// 6, 7 no storage (0x4e99a5).
int __cdecl PriestChooseErrand(int figure)
{
    const u32 f = FigureAt(U(figure));
    const int animal = core::reimpl::Function<NoneFn>(kPriestFindAnimal)(); // 0x4e994a
    if (animal == 0) {                                                      // 0x4e9953
        Branch(0);
        const int storage = core::reimpl::Function<NoneFn>(kPriestFindStorage)(); // 0x4e999e
        if (storage == 0) {                                                       // 0x4e99a5
            Branch(6);
            return 0;
        }
        Branch(7);
        SetByte(f + kFigAction, 8);           // 0x4e99ae
        SetWord(f + kFigStorage, U(storage)); // 0x4e99b4
        const u32 b = BuildingAt(U(storage));
        SetWord(f + kFigToX, Word(b + kBldRoadX));                                       // 0x4e99cd
        SetWord(f + kFigToY, Word(b + kBldRoadY));                                       // 0x4e99d5
        const int left = core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4e99d9
        return S(WithAl(U(left), 1));
    }
    Branch(1);
    SetByte(f + kFigAction, 7);         // 0x4e995f
    SetWord(f + kFigTarget, U(animal)); // 0x4e9963
    const u32 a = FigureAt(U(animal));
    int left = core::reimpl::Function<TwoFn>(kFigureLinkTarget)(figure, animal); // 0x4e9971
    const u8 kind = Byte(a + kFigKind);                                          // 0x4e9976
    SetDword(a + kFigClaim, U(figure));                                          // 0x4e997e
    if (kind != kKindBull) {                                                     // 0x4e9984
        Branch(2);
    }
    else {
        Branch(3);
        if (Byte(a + kFigSubKind) != 2) { // 0x4e998a
            Branch(4);
        }
        else {
            Branch(5);
            left = core::reimpl::Function<SelfOneFn>(kFigureUnlinkTarget)(Object(kHerds), animal); // 0x4e9992
        }
    }
    return S(WithAl(U(left), 1));
}

// 0x4ea140. No jump.
int __cdecl PriestAltarReserve(int figure)
{
    const u32 f = FigureAt(U(figure));
    const int altar = core::reimpl::Function<OneFn>(kBuildingAltarPart)(SignedWord(f + kFigHome)); // 0x4ea15d
    SetByte(f + kFigAction, 0x0c);                                                                 // 0x4ea169
    SetByte(f + kFigDirection, Byte(f + kFigFacing));                                              // 0x4ea178
    const u32 b = BuildingAt(U(altar));
    SetByte(b + kBldQueue, Byte(b + kBldQueue) - 1u); // 0x4ea17b, 0x4ea18c
    return S(AddressOf(b));
}

// 0x4ea1a0. Marks: 0, 1 the altar has an offering (0x4ea1f7); 2, 3 the ceremony is over already (0x4ea1fe); 4, 5 others
// are first (0x4ea20e); 6, 7 a ceremony (0x4ea219); 8, 9 no figure brought along (0x4ea22c); 10, 11 no target
// (0x4ea24e); 12, 13 which is not of the kind 0x4c (0x4ea263); 14, 15 not all have had their turn (0x4ea2a0).
int __cdecl PriestAltarWait(int figure)
{
    const u32 f = FigureAt(U(figure));
    const s32 home = SignedWord(f + kFigHome); // 0x4ea1b0
    const u32 h = BuildingAt(U(home));
    const int altar = core::reimpl::Function<OneFn>(kBuildingAltarPart)(home); // 0x4ea1d3
    const u32 b = BuildingAt(U(altar));
    if (Byte(b + kBldOffering) != 0) { // 0x4ea1f7
        Branch(0);
    }
    else {
        Branch(1);
        if (Word(h + kBldCeremony) == 0) { // 0x4ea1fe
            Branch(2);
        }
        else {
            Branch(3);
            SetWord(h + kBldCeremony, 0); // 0x4ea200
        }
    }
    const u8 queue = Byte(b + kBldQueue);                 // 0x4ea206
    const u32 notYet = WithAl(U(altar) * 35u, queue); // eax on the two ways out
    if (static_cast<s8>(queue) > 0) {                     // 0x4ea20e
        Branch(4);
        return S(notYet);
    }
    Branch(5);
    if (Word(h + kBldCeremony) != 0) { // 0x4ea219
        Branch(6);
        return S(notYet);
    }
    Branch(7);
    const u32 brought = Dword(f + kFigBrought); // 0x4ea21f
    u32 offering = 1;
    if (brought == 0) { // 0x4ea22c
        Branch(8);
        const s32 target = SignedWord(f + kFigTarget); // 0x4ea244
        if (target == 0) {                             // 0x4ea24e
            Branch(10);
        }
        else {
            Branch(11);
            if (Byte(FigureAt(U(target)) + kFigKind) != kKindBull) { // 0x4ea263
                Branch(12);
            }
            else {
                Branch(13);
                offering = 3; // 0x4ea265
            }
        }
    }
    else {
        Branch(9);
        offering = 2;                              // 0x4ea231
        SetByte(FigureAt(brought) + kFigState, 2); // 0x4ea23b
    }
    SetByte(f + kFigState, 2);                                                        // 0x4ea26a
    SetWord(h + kBldCeremony, 1);                                                     // 0x4ea26e
    const u8 waiting = Byte(b + kBldQueue);                                           // 0x4ea274
    SetByte(b + kBldOffering, offering);                                              // 0x4ea27a
    SetByte(b + kBldQueue, waiting - 1u);                                             // 0x4ea283
    SetByte(h + kBldByte32, 0x18);                                                    // 0x4ea289
    const u32 least = 0u - U(core::reimpl::Function<OneFn>(kBuildingClass3Level)(home)); // 0x4ea28d, 0x4ea299
    if (static_cast<s32>(static_cast<s8>(Byte(b + kBldQueue))) != S(least)) {         // 0x4ea2a0
        Branch(14);
    }
    else {
        Branch(15);
        SetByte(b + kBldQueue, 0); // 0x4ea2a2
    }
    return S(least);
}

// 0x4ea2b0. Marks: 0, 1 it has queued (0x4ea2e4); 2, 3 the queue is not below 0 (0x4ea311).
int __cdecl PriestAltarRelease(int figure)
{
    const u32 f = FigureAt(U(figure));
    const s32 home = SignedWord(f + kFigHome); // 0x4ea2c4
    const u32 h = BuildingAt(U(home));
    u32 eax = U(home) * 35u;
    if (Byte(f + kFigAction) == 0x0c) { // 0x4ea2e4
        Branch(0);
    }
    else {
        Branch(1);
        const int altar = core::reimpl::Function<OneFn>(kBuildingAltarPart)(home); // 0x4ea2e7
        const u32 b = BuildingAt(U(altar));
        const u8 queue = static_cast<u8>(Byte(b + kBldQueue) - 1u); // 0x4ea302
        SetByte(b + kBldQueue, queue);                              // 0x4ea30b
        if (static_cast<s8>(queue) >= 0) {                          // 0x4ea311
            Branch(2);
        }
        else {
            Branch(3);
            SetByte(b + kBldQueue, 0); // 0x4ea313
        }
        eax = AddressOf(b);
    }
    const u8 priests = static_cast<u8>(Byte(h + kBldPriests) - 1u); // 0x4ea31a
    SetByte(h + kBldPriests, priests);                              // 0x4ea322
    return S(WithAl(eax, priests));
}

// 0x4ea390. Marks: 0, 1 no parts (0x4ea3c8); 2, 3 the altar (0x4ea3d7); 4, 5 more parts (0x4ea3dc).
int __cdecl BuildingAltarPart(int building)
{
    const u32 b = BuildingAt(U(building));
    const s32 type = SignedWord(b + kBldType);                                                           // 0x4ea3a2
    const int parts = core::reimpl::Function<SelfOneFn>(kBuildingPartCount)(Object(kModels), type);     // 0x4ea3b7
    s32 part = S(U(building) - U(SignedWord(b + kBldPart)));                                             // 0x4ea3bc
    const s32 last = S(U(part) + U(parts) - 1u);                                                         // 0x4ea3c2
    if (part > last) {                                                                                   // 0x4ea3c8
        Branch(0);
        return 0;
    }
    Branch(1);
    for (;;) {
        if ((U(core::site::Function<SelfOneFn>(kModelIsAltarSite)(Object(kModels), part)) & 0xffu) != 0) { // 0x4ea3d7
            Branch(2);
            return part;
        }
        Branch(3);
        part = S(U(part) + 1u); // 0x4ea3d9
        if (part <= last) {     // 0x4ea3dc
            Branch(4);
            continue;
        }
        Branch(5);
        return 0;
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
constexpr Region kRouteOwners{kRouteOwnerTable.address, 2, kRouteOwnerTable.size, kRouteOwnerTable.count};
// The search for the altar writes nothing itself; 0x546550 looks up each part's model (0x53c200), which notes the part
// in the model's object, +4 (16 bytes each, 170 of them; set anew before every use).
constexpr Region kModelBuilding{0xfe4638 + 4, 4, 16, 170};
// A dword 0x540020's registration names, and 0x4ea330's, which write nothing either (their own callees are not pure).
constexpr Region kUnwritten{0x91ea0c, 4};

const Region kErrandWrites[] = {FigureField(kFigToX, 4),    FigureField(kFigAction, 1),  FigureField(0x3a, 2),
                                FigureField(kFigStorage, 2), FigureField(kFigTarget, 2), FigureField(0x10c, 4),
                                FigureField(kFigClaim, 4),  kRouteOwners};
const Region kReserveWrites[] = {FigureField(kFigDirection, 1), FigureField(kFigAction, 1), BuildingField(kBldQueue, 1),
                                 kModelBuilding, kUnwritten};
const Region kWaitWrites[] = {FigureField(kFigState, 1),      BuildingField(kBldByte32, 1),
                              BuildingField(kBldCeremony, 2), BuildingField(kBldOffering, 1),
                              BuildingField(kBldQueue, 1),    kModelBuilding,
                              kUnwritten};
const Region kReleaseWrites[] = {BuildingField(kBldPriests, 1), BuildingField(kBldQueue, 1), kModelBuilding,
                                 kUnwritten};
const Region kAltarWrites[] = {kModelBuilding, kUnwritten};

const Callee kErrandCallees[] = {Ours(kPriestFindAnimal), Ours(kFigureLinkTarget), Ours(kFigureUnlinkTarget),
                                 Ours(kPriestFindStorage), Ours(kFigureRouteRemove)};
const Callee kReserveCallees[] = {Ours(kBuildingAltarPart)};
const Callee kWaitCallees[] = {Ours(kBuildingAltarPart), Ours(kBuildingClass3Level)};
const Callee kReleaseCallees[] = {Ours(kBuildingAltarPart)};
const Callee kAltarCallees[] = {Ours(kBuildingPartCount), Twice(kModelIsAltarSite)};

} // namespace

const Replaced kPriestChooseErrand{"priest_errand", 0x4e9930, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57},
                                   Cdecl(1), Stateful(&PriestChooseErrand, kErrandWrites), Calls(kErrandCallees),
                                   Branches(8)};
const Replaced kPriestAltarReserve{"altar_reserve", 0x4ea140, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0x40},
                                   Cdecl(1), Stateful(&PriestAltarReserve, kReserveWrites), Calls(kReserveCallees),
                                   Branches(0)};
const Replaced kPriestAltarWait{"altar_wait", 0x4ea1a0, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, Cdecl(1),
                                Stateful(&PriestAltarWait, kWaitWrites), Calls(kWaitCallees), Branches(16)};
const Replaced kPriestAltarRelease{"altar_release", 0x4ea2b0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0x40},
                                   Cdecl(1), Stateful(&PriestAltarRelease, kReleaseWrites), Calls(kReleaseCallees),
                                   Branches(4)};
const Replaced kBuildingAltarPart{"altar_part", 0x4ea390, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04}, Cdecl(1),
                                  Stateful(&BuildingAltarPart, kAltarWrites), Calls(kAltarCallees), Branches(6)};

} // namespace zeus::reimpl
