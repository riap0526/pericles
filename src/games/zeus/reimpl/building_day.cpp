// Two daily steps of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) over
// the building array, written from its disassembly.
//
// Neither function takes an argument or calls another one; they read and write fixed addresses of the game's .data
// only. The code follows the original's instructions one by one, so that every conditional jump of the original has a
// branch mark on each of its sides here; the comment at each mark gives the original's address. The two marks of
// one jump are "taken" and "not taken".
//
// Every game variable is reached through Var or At, with the game's addresses: the pointers the original walks
// through the arrays are kept here as the game's addresses too (not as our pointers), because the last one is what the
// original leaves in eax, and its loop bounds are signed comparisons of those addresses. Each write has the original's
// width, and the writes are volatile and in the original's order (including the values it writes first and overwrites
// later), so that our side writes what the original writes, in the same order. ecx, edx and the flags are not
// reproduced: no call site reads them after the call.
#include "games/zeus/reimpl/building_day.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;
using core::site::Var;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

const Var<s32> kStorageHighest{kStorageHighestIdInUse};
const Var<s32> kHighestEver{kBuildingHighestIdEver};
const Var<s32> kHighestInUse{kBuildingHighestIdInUse};

volatile u8 &Byte(u32 address)
{
    return *At<volatile u8>(address);
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

} // namespace

// 0x4889f0. Two loops of a fixed length, both tested at the bottom (no jump skips either of them), so neither has a
// "not entered" side.
int __cdecl BuildingUpdateHighestId()
{
    u32 edx = 0;                 // 0x4889f0
    *kHighestInUse = 0;          // 0x4889f2
    u32 ecx = 1;                 // 0x4889f8
    u32 eax = kBuildingTable + kBuildingSize + kBuildingState; // 0x4889fd: building 1's state byte (0x92e770)
    // 0x488a10: the end of the records, 0xa3fd58 in the game's own layout; with more records the game's code has the
    // new end there, so this is the end of the table as it is now.
    const u32 buildingsEnd = kBuildingTable.End() + kBuildingState;
    for (;;) {
        if (Byte(eax) == 0) { // 0x488a05
            Branch(0);
        }
        else {
            Branch(1);
            edx = ecx; // 0x488a07
        }
        eax += kBuildingSize; // 0x488a09
        ++ecx;                // 0x488a0e
        if (S(eax) < S(buildingsEnd)) { // 0x488a14
            Branch(2);
            continue;
        }
        Branch(3);
        break;
    }
    const s32 ever = *kHighestEver; // 0x488a16
    *kHighestInUse = S(edx);        // 0x488a1b
    if (S(edx) <= ever) {           // 0x488a23 (signed)
        Branch(4);
    }
    else {
        Branch(5);
        *kHighestEver = S(edx); // 0x488a25
    }
    *kStorageHighest = 0; // 0x488a2b
    ecx = 1;              // 0x488a35
    eax = kStorages + kStorageSize + kStorageInUse; // 0x488a3a: record 1's in-use byte (0x92160c)
    const u32 storagesEnd = kStorages + kStorageCount * kStorageSize + kStorageInUse; // 0x92e660
    for (;;) {
        if (Byte(eax) == 0) { // 0x488a42
            Branch(6);
        }
        else {
            Branch(7);
            *kStorageHighest = S(ecx); // 0x488a44, once for every record in use
        }
        eax += kStorageSize; // 0x488a4a
        ++ecx;               // 0x488a4f
        if (S(eax) < S(storagesEnd)) { // 0x488a55
            Branch(8);
            continue;
        }
        Branch(9);
        break;
    }
    return static_cast<int>(eax); // 0x488a57: eax is the end of the storage loop, the game's address 0x92e660
}

// 0x488220. n is read once; the loop runs n times from building 1 with no other bound (the original writes past the
// array if n is above the last building number; it is reproduced, not checked). Only al changes in the loop, so eax
// returns n with its low byte replaced by the tax byte of the last building in state 1 as it is after this call
// (lowered by 1 unless it was 0), or n unchanged when no building is in state 1.
int __cdecl HouseDecayTaxCoverage()
{
    u32 eax = static_cast<u32>(*kHighestInUse); // 0x488220
    if (S(eax) < 1) {                           // 0x488228 (signed)
        Branch(0);
        return static_cast<int>(eax); // 0x48824a
    }
    Branch(1);
    u32 ecx = kBuildingTable + kBuildingSize + kBuildingTaxCoverage; // 0x48822a: building 1's tax byte (0x92e7be)
    u32 edx = eax;                                               // 0x48822f
    for (;;) {
        if (Byte(ecx - kBuildingTaxCoverage + kBuildingState) != 1) { // 0x488235
            Branch(2);
        }
        else {
            Branch(3);
            u8 al = Byte(ecx); // 0x488237
            eax = (eax & 0xffffff00u) | al;
            if (al == 0) { // 0x48823b
                Branch(4);
            }
            else {
                Branch(5);
                al = static_cast<u8>(al - 1); // 0x48823d: al alone
                eax = (eax & 0xffffff00u) | al;
                Byte(ecx) = al; // 0x48823f
            }
        }
        ecx += kBuildingSize; // 0x488241
        --edx;                // 0x488247
        if (edx != 0) {       // 0x488248
            Branch(6);
            continue;
        }
        Branch(7);
        break;
    }
    return static_cast<int>(eax); // 0x48824a
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;

namespace {

// 0x91ebf0, 0x91ebf4, 0x91ebf8: three dwords next to each other (0x91ebfc is not written).
const Region kHighestIdWrites[] = {{kStorageHighestIdInUse, 12}};
// The tax byte of every building, building 0 included (never written: the loop starts at 1).
const Region kTaxCoverageWrites[] = {
    {kBuildingTable.address + kBuildingTaxCoverage, 1, kBuildingTable.size, kBuildingTable.count}};

} // namespace

const Replaced kBuildingUpdateHighestId{"building_update_highest_id", 0x4889f0,
                                        {0x33, 0xd2, 0x89, 0x15, 0xf8, 0xeb, 0x91, 0x00}, Cdecl(0),
                                        Stateful(&BuildingUpdateHighestId, kHighestIdWrites), Branches(10)};
const Replaced kHouseDecayTaxCoverage{"house_decay_tax_coverage", 0x488220,
                                      {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x83, 0xf8, 0x01}, Cdecl(0),
                                      Stateful(&HouseDecayTaxCoverage, kTaxCoverageWrites), Branches(8)};

} // namespace zeus::reimpl
