// The great buildings the adventure asks for, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly: the building of each
// entry (0x525ef0), the entry of a building (0x5875a0) and the types with a variant (0x587660).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole as the
// original leaves it. A building's address is counted from where the building table is now; no number is checked, as in
// the original. ecx, edx and the flags are not reproduced, nor the exception frame of 0x5875a0 (nothing in it can
// throw).
#include "games/zeus/reimpl/event/monument_goals.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building/model_queries.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

// Of a building, or a variable at a fixed address.
u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
s32 SignedWord(u32 address)
{
    return *At<volatile s16>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
// Through a pointer the caller gives, or in a list that never moves with a number nothing checked.
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
u32 Address(const void *p)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(p));
}
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

using MethodFn = int(__thiscall *)(void *self);
using MethodOneFn = int(__thiscall *)(void *self, int a);

constexpr u32 kHighestBuilding = 0x91ebf8; // dword, signed
constexpr u32 kBuildingInUse = 0x00;       // byte
constexpr u32 kBuildingType = 0x10;        // word
constexpr u32 kBuildingSort = 0xb4;        // byte, the variant

constexpr u32 kSettings = 0xffa450; // the adventure's settings
constexpr u32 kEntries = 0xe4, kEntrySize = 12;
constexpr s32 kEntryCount = 6;
constexpr u32 kModels = 0xfe5100; // the building models' manager
// The number of the building of each entry: 6 dwords, addressed from 1000 entries before them, so that a building
// without an entry (0) writes the dword at the start.
constexpr u32 kFound = 0xfe428c, kFoundBase = 0xfe32ec;
static_assert(kFoundBase + 1000 * 4 == kFound);

} // namespace

// 0x525ef0. Starts at building 0. A part count of 0 would keep it at one building for ever, as the original. Marks:
// 0, 1 no buildings (0x525f09); 2, 3 not in use (0x525f22); 4, 5 a type below 0x64 (0x525f2e); 6, 7 above 0x72
// (0x525f33); 8, 9 more buildings (0x525f65).
int __cdecl ObjectiveMonumentsLocate()
{
    for (u32 k = 0; k < 6; ++k) { // 0x525f00
        SetFixedDword(kFound + k * 4, 0);
    }
    u32 building = 0;
    u32 eax = Dword(kHighestBuilding); // 0x525f02
    if (S(eax) < 0) {                  // 0x525f09
        Branch(0);
        return S(eax);
    }
    Branch(1);
    for (;;) {
        const u32 record = kBuildingTable + building * kBuildingTable.size;
        if (Byte(record + kBuildingInUse) == 0) { // 0x525f22
            Branch(2);
        }
        else {
            Branch(3);
            const s32 type = SignedWord(record + kBuildingType); // 0x525f24
            if (type < 0x64) {                                   // 0x525f2e
                Branch(4);
            }
            else {
                Branch(5);
                if (type > 0x72) { // 0x525f33
                    Branch(6);
                }
                else {
                    Branch(7);
                    const u32 slot =
                        U(Function<MethodOneFn>(kAdventureMonumentSlot)(Object(kSettings), S(building))); // 0x525f3b
                    SetFixedDword(kFoundBase + slot * 4, building);                                       // 0x525f40
                    const s32 again = SignedWord(record + kBuildingType);                                 // 0x525f4c
                    const u32 parts = U(Function<MethodOneFn>(kBuildingPartCount)(Object(kModels), again)); // 0x525f54
                    building += parts - 1u; // 0x525f59
                }
            }
        }
        eax = Dword(kHighestBuilding); // 0x525f5d
        ++building;
        if (S(building) <= S(eax)) { // 0x525f65
            Branch(8);
            continue;
        }
        Branch(9);
        return S(eax);
    }
}

// 0x5875a0. The original copies each entry to its own stack and gives 0x587660 the copy. Marks: 0, 1 another type
// (0x5875f9); 2, 3 a type without a variant: the type alone is enough (0x587606); 4, 5 the same variant, the building's
// +0xb4 (0x587616); 6, 7 more entries (0x58761f).
int __thiscall AdventureMonumentSlot(void *self, int building)
{
    u32 entry = Address(self) + kEntries; // 0x5875c5
    const u32 record = kBuildingTable + U(building) * kBuildingTable.size;
    for (s32 i = 0;;) {
        u32 copy[3];
        copy[0] = FixedDword(entry);                         // 0x5875dc
        copy[1] = FixedDword(entry + 4);                     // 0x5875e2
        const s32 type = SignedWord(record + kBuildingType); // 0x5875e9
        copy[2] = FixedDword(entry + 8);                     // 0x5875f0
        if (type != S(copy[0])) {                            // 0x5875f9
            Branch(0);
        }
        else {
            Branch(1);
            if ((U(Function<MethodFn>(kMonumentKindHasVariant)(copy)) & 0xffu) == 0) { // 0x5875ff, 0x587606
                Branch(2);
                return i + 0x3e8; // 0x58763b
            }
            Branch(3);
            if (Byte(record + kBuildingSort) == copy[1]) { // 0x587616
                Branch(4);
                return i + 0x3e8;
            }
            Branch(5);
        }
        ++i;
        entry += kEntrySize;
        if (i < kEntryCount) { // 0x58761f
            Branch(6);
            continue;
        }
        Branch(7);
        return 0;
    }
}

// 0x587660. Marks: 0, 1 a type below 0x6b (0x587665); 2, 3 above 0x6d (0x58766a).
int __thiscall MonumentKindHasVariant(void *self)
{
    const u32 type = FixedDword(Address(self)); // 0x587660
    // Only al is set, the rest of the type stays in eax; the byte goes through a register the compiler knows
    // nothing about, so that the result is one 32-bit "or".
    const auto with = [type](u32 al) {
        __asm__("" : "+r"(al));
        return S((type & 0xffffff00u) | al);
    };
    if (S(type) < 0x6b) { // 0x587665
        Branch(0);
        return with(0);
    }
    Branch(1);
    if (S(type) > 0x6d) { // 0x58766a
        Branch(2);
        return with(0);
    }
    Branch(3);
    return with(1);
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

// The last is what 0x540020 declares: it writes nothing, but its registration names a dword that nothing here touches,
// and what a callee declares must lie inside its caller's.
const Region kLocateWrites[] = {{kFound, 24}, {kFoundBase, 4}, {0x91ea0c, 4}};

const Callee kLocateCallees[] = {Ours(kAdventureMonumentSlot), Ours(kBuildingPartCount)};
const Callee kSlotCallees[] = {Ours(kMonumentKindHasVariant)};

} // namespace

const Replaced kObjectiveMonumentsLocate{"obj_monuments", 0x525ef0, {0x56, 0x57, 0xb9, 0x06, 0x00, 0x00, 0x00, 0x33},
                                         Cdecl(0), Stateful(&ObjectiveMonumentsLocate, kLocateWrites),
                                         Calls(kLocateCallees), Branches(10)};
const Replaced kAdventureMonumentSlot{"adv_monument", 0x5875a0, {0x6a, 0xff, 0x68, 0xa8, 0x70, 0x5d, 0x00, 0x64},
                                      Thiscall(1), Pure(&AdventureMonumentSlot), Calls(kSlotCallees), Branches(8)};
const Replaced kMonumentKindHasVariant{"monument_variant", 0x587660, {0x8b, 0x01, 0x83, 0xf8, 0x6b, 0x7c, 0x08, 0x83},
                                     Thiscall(0), Pure(&MonumentKindHasVariant), Branches(4)};

} // namespace zeus::reimpl
