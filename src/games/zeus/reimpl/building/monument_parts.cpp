// The parts of the monuments of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x534f60, 0x542610,
// 0x4ea3f0, 0x4ea450).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// only al means something. A number read from a record is used as it is, counted from where the building table is now;
// a layout, and the two dwords a caller hands in, are taken at the address itself (core/hook/site.h AtFixed). ecx, edx
// and the flags are not reproduced.
#include "games/zeus/reimpl/building/monument_parts.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building/model_queries.h"
#include "games/zeus/reimpl/figure/priest_altar.h"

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
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(*At<volatile u16>(address));
}
u32 FixedDword(u32 address) // at an address that is never moved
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
u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
void *Object(u32 address) // an object of the game as a method's this
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the compiler
// knows nothing about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write
// of only the low byte into a movzx that loses the high bytes).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
u32 BuildingAt(u32 n)
{
    return kBuildingTable + n * kBuildingTable.size;
}

using OneFn = int(__cdecl *)(int a);
using SelfOneFn = int(__thiscall *)(void *self, int a);

constexpr u32 kHighest = 0x91ebf8; // the highest building in use
constexpr u32 kModels = 0xfe5100;  // the models' manager

// The building's fields.
constexpr u32 kBldState = 0;    // byte: 1 in use
constexpr u32 kBldType = 0x10;  // word, signed
constexpr u32 kBldPart = 0x12;  // word, signed: how many buildings after the first part's
constexpr u32 kBldRoadX = 0x26; // word, signed
constexpr u32 kBldRoadY = 0x28; // word, signed

constexpr s32 kFirstPyramid = 0x64, kLastPyramid = 0x72; // the types with lifts

constexpr u32 kPartBytes = 0x48; // a layout's entry for a part
constexpr u32 kPartModel = 8;    // dword of a part's entry

} // namespace

const core::site::Site kPyramidLiftsUpdateSite{"pyramid_lifts_update", 0x534d60,
                                               {0x83, 0xec, 0x24, 0x53, 0x55, 0x8b, 0x6c, 0x24}};
const core::site::Site kModelIsEntranceSite{"model_is_entrance", 0x546570,
                                            {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x86, 0x5c}};

// 0x534f60. Marks: 0, 1 no building (0x534f70); 2, 3 not in use (0x534f8a); 4, 5 of a type 0x5344a0 accepts
// (0x534f9d); 6, 7 below 0x64 (0x534fa2); 8, 9 above 0x72 (0x534fa7); a monument's type, read again: 10, 11 below 0x64
// (0x534fb3); 12, 13 above 0x72 (0x534fb8); 14, 15 more buildings (0x534fdd).
int __thiscall MonumentsTick(void *self)
{
    s32 highest = S(Dword(kHighest)); // 0x534f60
    s32 n = 1;
    if (highest < n) { // 0x534f70
        Branch(0);
        return highest;
    }
    Branch(1);
    for (;;) {
        const u32 b = BuildingAt(U(n));
        bool monument = false;
        if (Byte(b + kBldState) != 1) { // 0x534f8a
            Branch(2);
        }
        else {
            Branch(3);
            const s32 type = SignedWord(b + kBldType); // 0x534f8c
            const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(self, type)); // 0x534f96
            if ((is & 0xffu) != 0) {                                                              // 0x534f9d
                Branch(4);
                monument = true;
            }
            else {
                Branch(5);
                if (type < kFirstPyramid) { // 0x534fa2
                    Branch(6);
                }
                else {
                    Branch(7);
                    if (type > kLastPyramid) { // 0x534fa7
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        monument = true;
                    }
                }
            }
        }
        if (monument) {
            const s32 type = SignedWord(b + kBldType); // 0x534fa9
            if (type < kFirstPyramid) {                // 0x534fb3
                Branch(10);
            }
            else {
                Branch(11);
                if (type > kLastPyramid) { // 0x534fb8
                    Branch(12);
                }
                else {
                    Branch(13);
                    core::site::Function<SelfOneFn>(kPyramidLiftsUpdateSite)(self, n); // 0x534fbd
                }
            }
            const int parts =
                core::reimpl::Function<SelfOneFn>(kBuildingPartCount)(self, SignedWord(b + kBldType)); // 0x534fcc
            n = S(U(n) + U(parts) - 1u);                                                               // 0x534fd1
        }
        highest = S(Dword(kHighest)); // 0x534fd5
        n = S(U(n) + 1u);             // 0x534fda
        if (n <= highest) {           // 0x534fdd
            Branch(14);
            continue;
        }
        Branch(15);
        return highest;
    }
}

// 0x542610. The part's number is not checked against the layout's count. Marks: 0, 1 its type has a layout (0x542638);
// 2, 3 the model 5 (0x542651); 4, 5 the model 0x6d (0x542656).
int __thiscall MonumentPartIs5Or6d(void *, int building)
{
    const u32 b = BuildingAt(U(building));
    const u32 layout = U(core::reimpl::Function<SelfOneFn>(kModelLayoutTable)(Object(kModels),
                                                                              SignedWord(b + kBldType))); // 0x542631
    if (layout == 0) { // 0x542638
        Branch(1);
        return 0;
    }
    Branch(0);
    const u32 model = FixedDword(layout + U(SignedWord(b + kBldPart)) * kPartBytes + kPartModel); // 0x542640, 0x54264a
    if (model == 5) {                                                                              // 0x542651
        Branch(2);
        return S(WithAl(model, 1));
    }
    Branch(3);
    if (model == 0x6d) { // 0x542656
        Branch(4);
        return S(WithAl(model, 1));
    }
    Branch(5);
    return S(WithAl(model, 0)); // 0x542658
}

// 0x4ea3f0. Marks: 0, 1 no parts (0x4ea428); 2, 3 the entrance (0x4ea437); 4, 5 more parts (0x4ea43c).
int __cdecl SanctuaryEntrancePart(int building)
{
    const u32 b = BuildingAt(U(building));
    const s32 type = SignedWord(b + kBldType);                                                      // 0x4ea402
    const int parts = core::reimpl::Function<SelfOneFn>(kBuildingPartCount)(Object(kModels), type); // 0x4ea417
    s32 part = S(U(building) - U(SignedWord(b + kBldPart)));                                        // 0x4ea41c
    const s32 last = S(U(part) + U(parts) - 1u);                                                    // 0x4ea422
    if (part > last) {                                                                              // 0x4ea428
        Branch(0);
        return 0;
    }
    Branch(1);
    for (;;) {
        const u32 is = U(core::site::Function<SelfOneFn>(kModelIsEntranceSite)(Object(kModels), part)); // 0x4ea430
        if ((is & 0xffu) != 0) {                                                                        // 0x4ea437
            Branch(2);
            return part;
        }
        Branch(3);
        part = S(U(part) + 1u); // 0x4ea439
        if (part <= last) {     // 0x4ea43c
            Branch(4);
            continue;
        }
        Branch(5);
        return 0;
    }
}

// 0x4ea450. No jump: that there is no altar (0x4ea390 answers 0) is not noticed. y is read after x is written.
int __cdecl SanctuaryAltarRoadTile(int building, int *x, int *y)
{
    const u32 b = BuildingAt(U(core::reimpl::Function<OneFn>(kBuildingAltarPart)(building))); // 0x4ea455
    SetFixedDword(Address(x), U(SignedWord(b + kBldRoadX)));                                  // 0x4ea469, 0x4ea47c
    SetFixedDword(Address(y), U(SignedWord(b + kBldRoadY)));                                  // 0x4ea47e, 0x4ea486
    return S(WithAl(Address(y), 1));                                                          // 0x4ea482, 0x4ea488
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
constexpr Region BuildingField(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}
// None of the four writes the game's memory itself. 0x534d60, 0x546570 and the search for the altar look up each part's
// model (0x53c200), which notes the part in the model's object, +4 (16 bytes each, 170 of them).
constexpr Region kModelBuilding{0xfe4638 + 4, 4, 16, 170};
// A dword the registrations of 0x53c2c0 and 0x540020 name, which write nothing either (building/model_queries.cpp says
// why they have one).
constexpr Region kUnwritten{0x91ea0c, 4};

// 0x534d60: a lift's state, its height and what it carries (+0xb6, +0xb7, dword +0xb8), its phase and delay (+0xbe,
// +0xbf).
const Region kTickWrites[] = {BuildingField(0xb6, 6), BuildingField(0xbe, 2), kModelBuilding, kUnwritten};
const Region kIs5Or6dWrites[] = {kUnwritten};
const Region kPartWrites[] = {kModelBuilding, kUnwritten};

const Callee kTickCallees[] = {Twice(kTypeIsSanctuarySite), Twice(kPyramidLiftsUpdateSite), Ours(kBuildingPartCount)};
const Callee kIs5Or6dCallees[] = {Ours(kModelLayoutTable)};
const Callee kEntranceCallees[] = {Ours(kBuildingPartCount), Twice(kModelIsEntranceSite)};
const Callee kRoadTileCallees[] = {Ours(kBuildingAltarPart)};

} // namespace

const Replaced kMonumentsTick{"monuments_tick", 0x534f60, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x57, 0xbf}, Thiscall(0),
                              Stateful(&MonumentsTick, kTickWrites), Calls(kTickCallees), Branches(16)};
// Not registered as pure although it writes nothing: a pure registration may only call pure ones, and 0x53c2c0's is
// not.
const Replaced kMonumentPartIs5Or6d{"monument_5_6d", 0x542610, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xcd},
                                    Thiscall(1), Stateful(&MonumentPartIs5Or6d, kIs5Or6dWrites),
                                    Calls(kIs5Or6dCallees), Branches(6)};
const Replaced kSanctuaryEntrancePart{"sanct_entrance", 0x4ea3f0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04},
                                      Cdecl(1), Stateful(&SanctuaryEntrancePart, kPartWrites), Calls(kEntranceCallees),
                                      Branches(6)};
const Replaced kSanctuaryAltarRoadTile{"altar_road_tile", 0x4ea450, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x36, 0xff},
                                       Cdecl(3), Stateful(&SanctuaryAltarRoadTile, kPartWrites),
                                       Calls(kRoadTileCallees), Branches(0)};

} // namespace zeus::reimpl
