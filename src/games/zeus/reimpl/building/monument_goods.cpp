// The goods on their way to a monument in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x543c30).
//
// Every conditional jump has a mark on each side (the even one where the jump is taken) and each distinct target of the
// jump table one mark. Reads and writes have the original's width, order and number; eax is returned whole. The
// records are counted from where the building table is now; neither the building's number nor the one of its first part
// is checked, as in the original. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/building/monument_goods.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building/model_queries.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

namespace {

using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

s32 SignedWord(u32 address)
{
    return static_cast<s16>(*At<volatile u16>(address));
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

using SelfOneFn = int(__thiscall *)(void *self, int a);

// The building's fields.
constexpr u32 kType = 0x10;  // word, signed
constexpr u32 kPart = 0x12;  // word, signed: how many records after the first part's
constexpr u32 kGoods = 0x64; // dword: the first part's bits

} // namespace

// 0x543c30. Marks: 0, 1 building 0 (0x543c39); 2, 3 a type 0x5344a0 accepts (0x543c5d); 4, 5 a type below 0x64
// (0x543c62); 6, 7 above 0x72 (0x543c67); 8, 9 a good past the table (0x543c7c); 10 .. 15 the table's targets
// (0x543c86); 16, 17 the bit is cleared (0x543cbb).
int __thiscall MonumentGoodsFlag(void *self, int building, int good, int on)
{
    if (building == 0) { // 0x543c39
        Branch(0);
        return S(core::reimpl::EntryRegisters().eax);
    }
    Branch(1);
    const u32 table = kBuildingTable;
    const u32 rec = table + U(building) * kBuildingTable.size;
    const s32 type = SignedWord(rec + kType);                                                   // 0x543c4e
    const int accepted = core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(self, type); // 0x543c56
    if ((U(accepted) & 0xffu) != 0) {                                                           // 0x543c5d
        Branch(2);
    }
    else {
        Branch(3);
        if (type < 0x64) { // 0x543c62
            Branch(4);
            return accepted;
        }
        Branch(5);
        if (type > 0x72) { // 0x543c67
            Branch(6);
            return accepted;
        }
        Branch(7);
    }
    const u32 first = U(building) - U(SignedWord(rec + kPart)); // 0x543c69, 0x543c74
    const u32 index = U(good) - 9u;
    if (index > 0xa) { // 0x543c7c
        Branch(8);
        return S(index);
    }
    Branch(9);
    u32 bit;
    switch (index) { // 0x543c86
    case 0:          // 0x543c8d
        Branch(10);
        bit = 1;
        break;
    case 2: // 0x543c94
        Branch(11);
        bit = 2;
        break;
    case 7: // 0x543c9b
        Branch(12);
        bit = 8;
        break;
    case 0xa: // 0x543ca2
        Branch(13);
        bit = 4;
        break;
    case 8: // 0x543ca9
        Branch(14);
        bit = 0x10;
        break;
    default: // 0x543cdd: 1, 3 .. 6, 9
        Branch(15);
        return S(index);
    }
    volatile u32 *const goods = At<volatile u32>(table + first * kBuildingTable.size + kGoods);
    if ((U(on) & 0xffu) == 0) { // 0x543cbb
        Branch(16);
        *goods = *goods & ~bit; // 0x543cd6
        return S(~bit);
    }
    Branch(17);
    *goods = *goods | bit; // 0x543cc5
    return S(bit);
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// The game's own address and count (core/reimpl moves them when the table moves).
const Region kGoodsWrites[] = {{kBuildingTable.address + kGoods, 4, kBuildingTable.size, kBuildingTable.count}};
const Callee kGoodsCallees[] = {Twice(kTypeIsSanctuarySite)};

} // namespace

const Replaced kMonumentGoodsFlag{"monument_goods", 0x543c30, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x85},
                                  Thiscall(3), Stateful(&MonumentGoodsFlag, kGoodsWrites), Calls(kGoodsCallees),
                                  Branches(18)};

} // namespace zeus::reimpl
