// The buildings' models of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57):
// four lookups in the models' manager, five methods of a building's model object, and the farm-like test of a building
// type, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here, and each distinct target of a jump table one mark; the comment at each mark gives the
// original's address. Reads are made in the original's order, so that a read that faults faults at the same place.
//
// self is the address the game gives in ecx. The buildings are read through At where their table is now; self, the
// layouts it leads to and the height of a tile, whose number is not checked, at the address itself (core/hook/site.h
// AtFixed). The bytes by building type at 0x4a95c0 are read through At: they lie in the code section, their index is
// checked, and no moved table is there. The original's arithmetic on addresses and numbers is kept in 32 bits (a
// number outside an array reads what the original reads, except a broken 32-bit building number whose address comes
// round to where a moved table was; a part number is not checked against the layout's count, as in the original). eax
// is returned as the original leaves it, all 32 bits. ecx, edx and the flags are not reproduced. The sanctuary test
// 0x5344a0 is still the original's; it and our lookup are called through their addresses.
#include "games/zeus/reimpl/building/model_queries.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Function;
using core::site::At;
using core::site::AtFixed;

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
s32 FixedSignedByte(u32 address) // sign-extended; the address is never moved
{
    return static_cast<s8>(*AtFixed<volatile u8>(address));
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended
{
    return static_cast<s16>(Word(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u32 FixedDword(u32 address) // the same at an address that is never moved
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
u32 Address(const void *self)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
}
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the
// compiler knows nothing about, so that the result is one 32-bit "or" (a write of only the low byte is what clang's
// x86 pass fixup-byte-word-insts may turn into a movzx that loses the high bytes).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}
// Halved toward 0, as C divides.
constexpr s32 HalfTowardZero(s32 v)
{
    return S(U(v) + (U(v) >> 31)) >> 1;
}

using SelfOneFn = int(__thiscall *)(void *self, int a);

// A building's record: where the building table is now (it can move and grow), plus building * 0x118 in 32 bits
// as the original computes it. Taken where it is used, never at namespace scope.
u32 Rec(u32 building)
{
    return building * kBuildingTable.size + kBuildingTable;
}

// The buildings' fields (offsets in a building's record).
constexpr u32 kTile = 0x0c;   // dword
constexpr u32 kType = 0x10;   // word
constexpr u32 kPart = 0x12;   // word: which part of a monument or sanctuary
constexpr u32 kHeight = 0x6c; // byte
constexpr u32 kLayers = 0xb5; // byte: a bit for each layer shown

constexpr u32 kModels = 0xfe5100;        // the models' manager
constexpr u32 kModelBuilding = 4;        // a model object's dword: the building it answers for
constexpr u32 kPartBytes = 0x48;         // a layout's entry for a part
constexpr u32 kPartKind = 8;             // dword of a part's entry
constexpr u32 kPartStage = 0x10;         // dword of a part's entry
constexpr DWORD kTileHeights = 0x8e01fa; // signed byte by tile
constexpr DWORD kFarmTypes = 0x4a95c0;   // byte by type less 0x1f (0xbb of them), in the code section

constexpr s32 kTypeWithTop = 0x62; // the type whose 0x7a part is told apart
constexpr u32 kTopPart = 0x7a;

// The building of a model object (its +4), and the layout of the building's type (0x53c2c0 with the manager).
u32 ModelBuilding(const void *self)
{
    return FixedDword(Address(self) + kModelBuilding);
}
u32 LayoutOf(s32 type)
{
    return U(Function<SelfOneFn>(kModelLayoutTable)(Object(kModels), type));
}
u32 PartEntry(u32 layout, u32 building) // the layout's entry for the building's part (the part read now)
{
    return layout + U(SignedWord(Rec(building) + kPart)) * kPartBytes;
}

} // namespace

// 0x53c2c0. Marks: 0, 1 sanctuary-like (0x53c2d0); 2, 3 below 0x64 (0x53c2d5); 4, 5 at most 0x72 (0x53c2da).
int __thiscall ModelLayoutTable(void *self, int type)
{
    const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(self, type)); // 0x53c2c9
    if ((is & 0xffu) == 0) {                                                              // 0x53c2d0
        Branch(1);
        if (type < 0x64) { // 0x53c2d5
            Branch(2);
            return 0;
        }
        Branch(3);
        if (type > 0x72) { // 0x53c2da
            Branch(5);
            return 0;
        }
        Branch(4);
    }
    else {
        Branch(0);
    }
    return S(FixedDword(Address(self) + U(type) * 4 + 0x270)); // 0x53c2e3
}

// 0x53c330. Marks as 0x53c2c0's (0x53c340, 0x53c345, 0x53c34a).
int __thiscall ModelTable5e4(void *self, int type)
{
    const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(self, type)); // 0x53c339
    if ((is & 0xffu) == 0) {                                                              // 0x53c340
        Branch(1);
        if (type < 0x64) { // 0x53c345
            Branch(2);
            return 0;
        }
        Branch(3);
        if (type > 0x72) { // 0x53c34a
            Branch(5);
            return 0;
        }
        Branch(4);
    }
    else {
        Branch(0);
    }
    return S(FixedDword(Address(self) + U(type) * 4 + 0x5e4)); // 0x53c353
}

// 0x540020. Marks as 0x53c2c0's (0x540030, 0x540035, 0x54003a).
int __thiscall BuildingPartCount(void *self, int type)
{
    const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(self, type)); // 0x540029
    if ((is & 0xffu) == 0) {                                                              // 0x540030
        Branch(1);
        if (type < 0x64) { // 0x540035
            Branch(2);
            return 0;
        }
        Branch(3);
        if (type > 0x72) { // 0x54003a
            Branch(5);
            return 0;
        }
        Branch(4);
    }
    else {
        Branch(0);
    }
    return S(FixedDword(Address(self) + U(type) * 4 + 0x958)); // 0x540043
}

// 0x540090. Marks as 0x53c2c0's (0x5400a0, 0x5400a5, 0x5400aa).
int __thiscall ModelTableCcc(void *self, int type)
{
    const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(self, type)); // 0x540099
    if ((is & 0xffu) == 0) {                                                              // 0x5400a0
        Branch(1);
        if (type < 0x64) { // 0x5400a5
            Branch(2);
            return 0;
        }
        Branch(3);
        if (type > 0x72) { // 0x5400aa
            Branch(5);
            return 0;
        }
        Branch(4);
    }
    else {
        Branch(0);
    }
    return S(FixedDword(Address(self) + U(type) * 4 + 0xccc)); // 0x5400b3
}

// 0x5358e0. Marks: 0, 1 no building (0x5358ea); 2, 3 type 0x62 (0x535932); 4, 5 its part is the 0x7a one (0x535943);
// 6, 7 one less (the test of bl at 0x535967, bl set only on the 0x7a part of 0x62); 8, 9 sanctuary-like (0x535986).
int __thiscall ModelStageIndex(void *self)
{
    const u32 building = ModelBuilding(self); // 0x5358e5
    if (building == 0) {                      // 0x5358ea
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 layout = LayoutOf(SignedWord(Rec(building) + kType)); // 0x5358fe, 0x53590c
    bool top = false;                                               // bl
    const u32 again = ModelBuilding(self);                      // 0x535911
    const s32 type = static_cast<s16>(Word(Rec(again) + kType)); // 0x535927
    bool compute = false;
    if (type == kTypeWithTop) { // 0x535932
        Branch(2);
        if (FixedDword(PartEntry(layout, again) + kPartKind) == kTopPart) { // 0x535934 .. 0x535943
            Branch(4);
            top = true;
            compute = true;
        }
        else {
            Branch(5);
        }
    }
    else {
        Branch(3);
    }
    if (!compute) {
        const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(Object(kModels), type)); // 0x53597f
        if ((is & 0xffu) != 0) { // 0x535986
            Branch(8);
            return 0;
        }
        Branch(9);
    }
    u32 stage = FixedDword(PartEntry(layout, ModelBuilding(self)) + kPartStage); // 0x535947 .. 0x535963
    if (top) {                                                              // 0x535967
        Branch(6);
        stage -= 1;
    }
    else {
        Branch(7);
    }
    return S(U(HalfTowardZero(S(stage))) << 2); // 0x53596a .. 0x535972
}

// 0x535600. Marks: 0, 1 type 0x62 (0x535645); 2, 3 its part is the 0x7a one (0x535656); 4, 5 sanctuary-like
// (0x535668).
int __thiscall ModelIsTopPart(void *self)
{
    const u32 layout = LayoutOf(SignedWord(Rec(ModelBuilding(self)) + kType)); // 0x535613, 0x535621
    const u32 again = ModelBuilding(self);                      // 0x535626
    const s32 type = static_cast<s16>(Word(Rec(again) + kType)); // 0x53563a
    bool compute = false;
    if (type == kTypeWithTop) { // 0x535645
        Branch(0);
        if (FixedDword(PartEntry(layout, again) + kPartKind) == kTopPart) { // 0x535647 .. 0x535656
            Branch(2);
            compute = true;
        }
        else {
            Branch(3);
        }
    }
    else {
        Branch(1);
    }
    if (!compute) {
        const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(Object(kModels), type)); // 0x535661
        if ((is & 0xffu) != 0) { // 0x535668
            Branch(4);
            return S(WithAl(is, 1)); // 0x53566b
        }
        Branch(5);
    }
    const u32 building = ModelBuilding(self);                       // 0x53566f
    const u32 part = U(SignedWord(Rec(building) + kPart));          // 0x535683
    const u32 extra = Byte(Rec(building) + kHeight);                // 0x53568a
    const u32 need = FixedDword(layout + part * kPartBytes + kPartStage) + extra; // 0x535693, 0x535698
    const u32 tile = Dword(Rec(building) + kTile);                  // 0x53569a
    const s32 height = FixedSignedByte(kTileHeights + tile);        // 0x5356a1
    return S(WithAl(U(height), height >= S(need) ? 1u : 0u));       // 0x5356a8, 0x5356aa
}

// 0x5356b0. Marks: 0, 1 type 0x62 (0x5356f5); 2, 3 its part is the 0x7a one (0x535706); 4, 5 sanctuary-like
// (0x535718); 6, 7 the stage is the larger (0x535750).
int __thiscall ModelWorkersCap(void *self, int n)
{
    const u32 layout = LayoutOf(SignedWord(Rec(ModelBuilding(self)) + kType)); // 0x5356c3, 0x5356d1
    const u32 again = ModelBuilding(self);                      // 0x5356d6
    const s32 type = static_cast<s16>(Word(Rec(again) + kType)); // 0x5356ea
    bool compute = false;
    if (type == kTypeWithTop) { // 0x5356f5
        Branch(0);
        if (FixedDword(PartEntry(layout, again) + kPartKind) == kTopPart) { // 0x5356f7 .. 0x535706
            Branch(2);
            compute = true;
        }
        else {
            Branch(3);
        }
    }
    else {
        Branch(1);
    }
    if (!compute) {
        const u32 is = U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(Object(kModels), type)); // 0x535711
        if ((is & 0xffu) != 0) { // 0x535718
            Branch(4);
            return 0;
        }
        Branch(5);
    }
    const u32 entry = PartEntry(layout, ModelBuilding(self));                  // 0x535721 .. 0x535738
    const s32 stage = S(FixedDword(entry + kPartStage));                       // 0x53573f
    const s32 quarter = S(U(n) + ((U(n) >> 31) ? 3u : 0u)) >> 2;               // 0x535743 .. 0x535749
    const s32 most = S(U(quarter) << 1);                                       // 0x53574c
    if (stage >= most) { // 0x535750
        Branch(6);
        return most;
    }
    Branch(7);
    return stage; // 0x535752
}

// 0x53a3d0. No conditional jump.
int __thiscall ModelLayerShownA(void *self)
{
    const u32 layout = LayoutOf(SignedWord(Rec(ModelBuilding(self)) + kType)); // 0x53a3e2, 0x53a3f0
    const u32 building = ModelBuilding(self);                                  // 0x53a3f5
    const s32 stage = S(FixedDword(PartEntry(layout, building) + kPartStage)); // 0x53a407 .. 0x53a411
    const u32 bit = 1u << (U(HalfTowardZero(stage)) & 31u);                    // 0x53a415 .. 0x53a421
    const u32 layers = Byte(Rec(building) + kLayers);                          // 0x53a423
    return S(WithAl(bit, (layers & bit & 0xffu) != 0 ? 1u : 0u));             // 0x53a42a, 0x53a42c
}

// 0x55bf30. Marks: 0, 1 type 0x62 (0x55bf4e). For 0x62 eax is the building times 35 (the record's offset before it is
// scaled by 8) with its low 16 bits replaced by the type word, then al cleared: the high 16 bits of building * 35.
int __thiscall ModelLayerShownB(void *self)
{
    const u32 building = ModelBuilding(self);              // 0x55bf33
    const u16 typeWord = Word(Rec(building) + kType);      // 0x55bf42
    if (typeWord == kTypeWithTop) {                        // 0x55bf4a, 0x55bf4e
        Branch(0);
        return S(WithAl(((building * 35u) & 0xffff0000u) | typeWord, 0)); // 0x55bf50
    }
    Branch(1);
    const u32 layout = LayoutOf(static_cast<s16>(typeWord));              // 0x55bf54 .. 0x55bf5d
    const u32 at = ModelBuilding(self);                                   // 0x55bf62
    const s32 stage = S(FixedDword(PartEntry(layout, at) + kPartStage));  // 0x55bf74 .. 0x55bf7e
    const u32 bit = 1u << (U(HalfTowardZero(stage)) & 31u);               // 0x55bf82 .. 0x55bf8e
    const u32 layers = Byte(Rec(at) + kLayers);                           // 0x55bf90
    return S(WithAl(bit, (layers & bit & 0xffu) != 0 ? 1u : 0u));        // 0x55bf97, 0x55bf99
}

// 0x4a9590. this is not read. The byte table holds only 0 and 1 (0 for the types 0x1f, 0x20, 0x21, 0x23, 0x24, 0xd9),
// and the jump table after it has two entries: byte 0 jumps to 0x4a95ad (al 1), byte 1 to 0x4a95b2 (al 0, the same
// place the jump past the table goes). The table is read from the game's code, as the original reads it. Marks: 0, 1
// past the table (0x4a959c, unsigned); 2, 3 the jump table's two targets (0x4a95a6).
int __thiscall BuildingTypeFarmlike(void *, int type)
{
    const u32 index = U(type) - 0x1fu; // 0x4a9594
    if (index > 0xbau) {               // 0x4a9597, 0x4a959c
        Branch(0);
        return S(WithAl(index, 0)); // 0x4a95b2
    }
    Branch(1);
    if (Byte(kFarmTypes + index) == 0) { // 0x4a95a0, 0x4a95a6
        Branch(2);
        return S(WithAl(index, 1)); // 0x4a95ad
    }
    Branch(3);
    return S(WithAl(index, 0)); // 0x4a95b2
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

const core::site::Site kTypeIsSanctuarySite{"building_type_is_sanctuary_or_75", 0x5344a0,
                                            {0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x54, 0x7c}};

namespace {

// Nothing here writes anything, and the original they call (0x5344a0) writes nothing either. They are registered as
// stateful all the same, because core/reimpl lets a pure registration call only pure replaced functions, not an
// original run in both sides. A stateful registration needs a region: a dword outside the saved game that only
// 0x48a580 writes (none of these nor their callees reach it), so declaring it changes nothing in what the comparison
// sees.
constexpr DWORD kUnwritten = 0x91ea0c;
const Region kNoWrites[] = {{kUnwritten, 4}};

const Callee kSanctuaryTestCallees[] = {Twice(kTypeIsSanctuarySite)};
const Callee kLayoutAndTestCallees[] = {Ours(kModelLayoutTable), Twice(kTypeIsSanctuarySite)};
const Callee kLayoutCallees[] = {Ours(kModelLayoutTable)};

} // namespace

const Replaced kModelLayoutTable{"model_layout", 0x53c2c0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9},
                                 Thiscall(1), Stateful(&ModelLayoutTable, kNoWrites), Calls(kSanctuaryTestCallees),
                                 Branches(6)};
const Replaced kModelTable5e4{"model_table_5e4", 0x53c330, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9},
                              Thiscall(1), Stateful(&ModelTable5e4, kNoWrites), Calls(kSanctuaryTestCallees),
                              Branches(6)};
const Replaced kBuildingPartCount{"model_part_count", 0x540020, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9},
                                  Thiscall(1), Stateful(&BuildingPartCount, kNoWrites), Calls(kSanctuaryTestCallees),
                                  Branches(6)};
const Replaced kModelTableCcc{"model_table_ccc", 0x540090, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9},
                              Thiscall(1), Stateful(&ModelTableCcc, kNoWrites), Calls(kSanctuaryTestCallees),
                              Branches(6)};
const Replaced kModelStageIndex{"model_stage", 0x5358e0, {0x53, 0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x4e, 0x04},
                                Thiscall(0), Stateful(&ModelStageIndex, kNoWrites), Calls(kLayoutAndTestCallees),
                                Branches(10)};
const Replaced kModelIsTopPart{"model_top_part", 0x535600, {0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x4e, 0x04, 0x8d},
                               Thiscall(0), Stateful(&ModelIsTopPart, kNoWrites), Calls(kLayoutAndTestCallees),
                               Branches(6)};
const Replaced kModelWorkersCap{"model_workers", 0x5356b0, {0x56, 0x8b, 0xf1, 0x57, 0x8b, 0x4e, 0x04, 0x8d},
                                Thiscall(1), Stateful(&ModelWorkersCap, kNoWrites), Calls(kLayoutAndTestCallees),
                                Branches(8)};
const Replaced kModelLayerShownA{"model_layer_a", 0x53a3d0, {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0x8d, 0x04},
                                 Thiscall(0), Stateful(&ModelLayerShownA, kNoWrites), Calls(kLayoutCallees),
                                 Branches(0)};
const Replaced kModelLayerShownB{"model_layer_b", 0x55bf30, {0x56, 0x8b, 0xf1, 0x8b, 0x4e, 0x04, 0x8d, 0x04},
                                 Thiscall(0), Stateful(&ModelLayerShownB, kNoWrites), Calls(kLayoutCallees),
                                 Branches(2)};
const Replaced kBuildingTypeFarmlike{"type_farmlike", 0x4a9590, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xc0, 0xe1, 0x3d},
                                     Thiscall(1), Pure(&BuildingTypeFarmlike), Branches(4)};

} // namespace zeus::reimpl
