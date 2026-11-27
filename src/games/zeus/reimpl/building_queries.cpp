// Six queries of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) over the
// building array, written from its disassembly.
//
// None of them calls another function or writes memory: they read words of the building records (or only their
// argument). The code follows the original one by one: every conditional jump, and every byte it sets from a comparison
// without a jump, has a branch mark on each of its sides here; the comment at each mark gives the original's address.
//
// The original does no range check on its arguments: a building number is multiplied by the record size 0x118 in 32
// bits (an index of 0x20000000 more reads the same record) and added to the field's address, also in 32 bits. That is
// reproduced: the address is computed the same way, with no check and no clamping, and read through At. The words are
// read with the original's width and sign. eax is returned as the original leaves all of it, including the high bits
// an instruction left there before the result was set in al; ecx, edx and the flags are not reproduced: no call site
// reads them after the call.
#include "games/zeus/reimpl/building_queries.h"

#include "core/hook/site.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

namespace {

using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

// The word at the game's address, as the original reads it (16 bits, or sign-extended to 32).
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address)
{
    return static_cast<s16>(Word(address));
}

// building * 0x118, the way the original computes it (x * 7, then * 5, then * 8), in 32 bits.
constexpr u32 Times35(u32 building)
{
    return building * 35u;
}
constexpr u32 RecordOffset(u32 building)
{
    return Times35(building) * 8u;
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

} // namespace

// 0x49b920. eax holds the building number from the start, so a chain that ends at once returns the argument as it
// was given, all 32 bits.
int __cdecl BuildingMain(int building)
{
    u32 eax = static_cast<u32>(building); // 0x49b920
    u32 edx = 0;                          // 0x49b924: the steps
    for (;;) {
        const s32 prev = SignedWord(RecordOffset(eax) + kBuildings + kBuildingPrevPart); // 0x49b926 .. 0x49b932
        if (prev <= 0) { // 0x49b93d (signed, the 16 bits)
            Branch(0);
            break;
        }
        Branch(1);
        ++edx;                       // 0x49b93f
        eax = static_cast<u32>(prev); // 0x49b946
        if (S(edx) < 500) {           // 0x49b949
            Branch(2);
            continue;
        }
        Branch(3);
        eax = 0; // 0x49b94b
        break;
    }
    // The loop: no step at all (the chain ends at the argument) or at least one.
    if (edx == 0) {
        Branch(4);
    }
    else {
        Branch(5);
    }
    return static_cast<int>(eax); // 0x49b94d
}

// 0x48afa0. The good is compared with all 32 bits of the argument against the space's sign-extended word, so only a
// good from -32768 to -1 or from 1 to 32767 (as a signed 32-bit value) can match: -1 matches the word 0xffff, 0xffff
// matches nothing. A chain of spaces that ends before the count is reached returns 0: the loads added so far are
// dropped.
int __cdecl BuildingStorageAmount(int building, int resource)
{
    u32 ecx = RecordOffset(static_cast<u32>(building));      // 0x48afa7 .. 0x48afb3
    const s32 type = SignedWord(ecx + kBuildings + kBuildingType); // 0x48afb6
    u32 edi;
    if (type == 0x3a) { // 0x48afc0
        Branch(0);
        edi = 8; // 0x48afd1
    }
    else {
        Branch(1);
        if (type <= 0x3c) { // 0x48afc5 (signed)
            Branch(2);
            edi = 8; // 0x48afd1
        }
        else {
            Branch(3);
            edi = 15;           // 0x48afca
            if (type <= 0x3e) { // 0x48afcf (signed)
                Branch(4);
            }
            else {
                Branch(5);
                edi = 8; // 0x48afd1
            }
        }
    }
    u32 esi = 0; // 0x48afd6
    u32 eax = 0; // 0x48afd8
    if (S(edi) <= 0) { // 0x48afdc: never taken (edi is 8 or 15), so that side has no mark
        return static_cast<int>(eax); // 0x48b023 .. 0x48b026
    }
    Branch(6); // the loop is entered
    const u32 ebx = static_cast<u32>(resource); // 0x48afde
    for (;;) {
        const s32 next = SignedWord(ecx + kBuildings + kBuildingNextPart); // 0x48afe2
        if (next <= 0) { // 0x48afeb (signed)
            Branch(7);
            return 0; // 0x48b021
        }
        Branch(8);
        ecx = RecordOffset(static_cast<u32>(next));                // 0x48afed .. 0x48aff9
        const u16 good = Word(ecx + kBuildings + kBuildingResource); // 0x48affc
        if (good == 0) { // 0x48b006
            Branch(9);
        }
        else {
            Branch(10);
            if (static_cast<u32>(static_cast<s32>(static_cast<s16>(good))) != ebx) { // 0x48b00d (sign-extended)
                Branch(11);
            }
            else {
                Branch(12);
                eax += static_cast<u32>(SignedWord(ecx + kBuildings + kBuildingLoads)); // 0x48b00f, 0x48b016
            }
        }
        ++esi;               // 0x48b018
        if (S(esi) < S(edi)) { // 0x48b01b
            Branch(13);
            continue;
        }
        Branch(14);
        return static_cast<int>(eax); // 0x48b020
    }
}

// 0x4e8d50. eax holds the sign-extended type when al is set, so its high 24 bits are the type's.
int __cdecl BuildingIsSanctuary(int building)
{
    const s32 type = SignedWord(RecordOffset(static_cast<u32>(building)) + kBuildings + kBuildingType); // 0x4e8d60
    const u32 high = static_cast<u32>(type) & 0xffffff00u;
    if (type < 0x54) { // 0x4e8d6b (signed)
        Branch(0);
        return static_cast<int>(high); // 0x4e8d75: al alone
    }
    Branch(1);
    if (type > 0x62) { // 0x4e8d70 (signed)
        Branch(2);
        return static_cast<int>(high); // 0x4e8d75: al alone
    }
    Branch(3);
    return static_cast<int>(high | 1u); // 0x4e8d72: al alone
}

// 0x40bcf0. Only the argument (all 32 bits) is compared; eax is set whole.
int __cdecl BuildingTypeIsAgora(int type)
{
    const u32 eax = static_cast<u32>(type); // 0x40bcf0
    if (eax == 0x3f) {                     // 0x40bcf7
        Branch(0);
        return 1; // 0x40bd01
    }
    Branch(1);
    if (eax == 0x40) { // 0x40bcfc
        Branch(2);
        return 1; // 0x40bd01
    }
    Branch(3);
    return 0; // 0x40bcfe
}

// 0x40bcc0: the type word is 0x40. eax is the argument times 35 (the index before the last * 8 of the address), its
// low byte replaced by the result (made in cl and copied to al).
int __cdecl BuildingIsGrandAgora(int building)
{
    const u32 eax = Times35(static_cast<u32>(building));       // 0x40bcc4 .. 0x40bccf
    if (Word(eax * 8u + kBuildings + kBuildingType) != 0x40) { // 0x40bcd2
        Branch(0);
        return static_cast<int>(eax & 0xffffff00u); // 0x40bcdb: the result 0
    }
    Branch(1);
    return static_cast<int>((eax & 0xffffff00u) | 1u); // 0x40bcdb: the result 1
}

// 0x40bc90: the type word is 0x3f; eax as in 0x40bcc0.
int __cdecl BuildingIsCommonAgora(int building)
{
    const u32 eax = Times35(static_cast<u32>(building));       // 0x40bc94 .. 0x40bc9f
    if (Word(eax * 8u + kBuildings + kBuildingType) != 0x3f) { // 0x40bca2
        Branch(0);
        return static_cast<int>(eax & 0xffffff00u); // 0x40bcab: the result 0
    }
    Branch(1);
    return static_cast<int>((eax & 0xffffff00u) | 1u); // 0x40bcab: the result 1
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Pure;
using core::reimpl::Replaced;

// Pure: they write nothing (the original's code has no store but the pushes of the registers it saves), so there is
// nothing to put back between the two sides of a comparison; they read the building array, which neither side changes.
const Replaced kBuildingMain{"building_main", 0x49b920, {0x8b, 0x44, 0x24, 0x04, 0x33, 0xd2, 0x8d, 0x0c}, Cdecl(1),
                             Pure(&BuildingMain), Branches(6)};
const Replaced kBuildingStorageAmount{"building_storage_amount", 0x48afa0,
                                      {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x57, 0x8d}, Cdecl(2),
                                      Pure(&BuildingStorageAmount), Branches(15)};
const Replaced kBuildingIsSanctuary{"building_is_sanctuary", 0x4e8d50, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00},
                                    Cdecl(1), Pure(&BuildingIsSanctuary), Branches(4)};
const Replaced kBuildingTypeIsAgora{"building_type_is_agora", 0x40bcf0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x3f, 0x74},
                                    Cdecl(1), Pure(&BuildingTypeIsAgora), Branches(4)};
const Replaced kBuildingIsGrandAgora{"building_is_grand_agora", 0x40bcc0,
                                     {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(1),
                                     Pure(&BuildingIsGrandAgora), Branches(2)};
const Replaced kBuildingIsCommonAgora{"building_is_common_agora", 0x40bc90,
                                      {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0xcd, 0x00}, Cdecl(1),
                                      Pure(&BuildingIsCommonAgora), Branches(2)};

} // namespace zeus::reimpl
