// The offline comparison's inputs for the table lookups and the target object's constructor. Every write of these four
// functions goes into a variable or a record the caller hands in (a buffer the tool makes and fills; see the rows the
// registration list gives them), so every input is in the domain as long as the pointer arguments are those buffers:
// nothing else is written, whatever the other arguments are. What the generators keep in range is what is read: a
// table's index stays inside the table, so that both sides read the game's own data.
#include "games/zeus/reimpl/offline_lookup_inputs.h"

#include <cstdint>
#include <initializer_list>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using core::reimpl::offline::kNoThis;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

s32 Choose(Feed &f, std::initializer_list<s32> values)
{
    const int k = f.Rnd(0, static_cast<int>(values.size()) - 1);
    return values.begin()[k];
}

// Any number, each size as likely, either sign.
s32 BySize(Feed &f)
{
    const int k = f.Rnd(0, 31);
    const u32 v = k == 0 ? 0 : (1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1));
    return f.Rnd(0, 1) ? static_cast<s32>(v) : static_cast<s32>(0u - v);
}

void SetDword(Feed &f, DWORD address, u32 v)
{
    *f.At<u32>(address) = v;
    f.Commit(address, 4);
}
void SetWord(Feed &f, DWORD address, u16 v)
{
    *f.At<u16>(address) = v;
    f.Commit(address, 2);
}
void SetByte(Feed &f, DWORD address, u8 v)
{
    *f.At<u8>(address) = v;
    f.Commit(address, 1);
}

// The buildings (0x92e658, 0x118 bytes each, 4,000): the kind word at +0x12, the cell at +0xc, the two words at +6 and
// +8 and the byte at +0xac.
constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kBuildingCount = 4000;
constexpr DWORD kBuildingType = 0x12, kBuildingCell = 0x0c, kBuildingX = 0x06, kBuildingY = 0x08, kBuildingAc = 0xac;
// The slot records (24 bytes each), the cells (8 dwords a kind) and the tile records (36 bytes a kind, 9 dwords), the
// view's origin, and the global the target object's first form copies.
constexpr DWORD kSlotRecords = 0x63b3d0, kSlotCells = 0x642388, kSlotTiles = 0x642888, kViewOrigin = 0xda2f80;
constexpr DWORD kTargetGlobal = 0x665e44;

// A value of the kinds a cell number or an offset takes: on the map (0 .. 51,983), a little below 0, any.
s32 CellValue(Feed &f)
{
    return Choose(f, {0, f.Rnd(0, 51983), f.Rnd(0, 51983), f.Rnd(0, 51983), -f.Rnd(1, 500), BySize(f),
                      static_cast<s32>(f.Bits())});
}

// ---- trade_flags_pct: the percentages, the mode (0, 1 and the rest), the three variables are buffers.

// A value from lo .. hi (lo >= 0) spread evenly over the power-of-two buckets the offline comparison counts the game's
// range in (0, 1, 2 .. 3, 4 .. 7, ...): each bucket of the range gets about the same share of the calls.
s32 Spread(Feed &f, s32 lo, s32 hi)
{
    int bits = 0;
    while (bits < 31 && (static_cast<u32>(hi) >> bits) != 0) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    s32 v = k == 0 ? 0 : static_cast<s32>((1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1)));
    v = v < lo ? lo : v;
    return v > hi ? hi : v;
}

s32 Percent(Feed &f)
{
    return Choose(f, {0, 1, 49, 50, 51, 99, 100, 101, 150, 200, -1, -50, 0x7fffffff, static_cast<s32>(0x80000000u),
                      f.Rnd(0, 150), f.Rnd(0, 150), BySize(f), Spread(f, 0, 150), Spread(f, 0, 150)});
}

s32 Mode(Feed &f)
{
    switch (f.Rnd(0, 9)) {
    case 0: return 0;
    case 1:
    case 2: return 1;
    case 3: return Choose(f, {2, 3, -1, 0x100, 0x7fffffff, static_cast<s32>(0x80000000u), BySize(f)});
    default: return 2;
    }
}

void TradeArguments(Feed &f, Input &in)
{
    in.args[0] = Percent(f);
    in.args[1] = Percent(f);
    in.args[2] = Mode(f);
    f.Buffers(in); // the byte variables (arguments 3 and 4) and the dword variable (5)
}

// ---- slot_record_copy: this a hero (objects), [this+8] the group, the argument 1 the slot in it.

void SlotCopyArguments(Feed &f, Input &in, bool synthetic)
{
    in.self = f.Object(f.Rnd(0, f.Objects() - 1));
    s32 index = f.Rnd(0, 4); // the call sites give 0 .. 4
    if (synthetic) {
        index = Choose(f, {0, 1, 2, 3, 4, 0, 4, f.Rnd(0, 4), 5, 9, -1}); // the last three only read beside the table
        const s32 group = Choose(f, {0, 1, 2, 7, 100, 150, 200, f.Rnd(0, 200), f.Rnd(0, 40)});
        SetDword(f, in.self + 8, static_cast<u32>(group));
        const DWORD from = kSlotRecords + (5u * static_cast<u32>(group) + static_cast<u32>(index)) * 24;
        for (DWORD i = 0; i < 24; i += 4) {
            SetDword(f, from + i, static_cast<u32>(Choose(f, {0, static_cast<s32>(f.Bits()), -1, BySize(f)})));
        }
    }
    in.args[1] = index;
    f.Buffers(in); // the destination (argument 0), 24 bytes
}

// ---- bld_slot_tile: building (argument 2) -> kind -> tile record -> cell; the index (argument 6) picks a dword of the
// record. The call sites give 0 (0x44e150) and a loop count modulo 4, 0 .. 3 (0x56f72b): every one stays inside the
// function's 36-byte copy.

s32 LiveBuilding(Feed &f)
{
    // A building whose kind word is a kind the tables have (0 .. 39).
    for (int attempt = 0; attempt < 40; ++attempt) {
        const s32 b = Choose(f, {0, 1, f.Rnd(0, 300), f.Rnd(0, static_cast<int>(kBuildingCount) - 1)});
        const s16 type = *f.At<s16>(kBuildings + static_cast<u32>(b) * kBuildingSize + kBuildingType);
        if (type >= 0 && type < 40) {
            return b;
        }
    }
    return 0;
}

void SlotTileArguments(Feed &f, Input &in, bool synthetic)
{
    s32 building, index = 0;
    if (synthetic) {
        building = Choose(f, {0, 1, 3999, f.Rnd(0, 3999), f.Rnd(0, 60), f.Rnd(0, 60)});
        const s32 type = Choose(f, {0, 1, 2, 38, 39, f.Rnd(0, 39), f.Rnd(0, 39), f.Rnd(0, 39), -1, -2, -3});
        index = Choose(f, {0, 0, 0, 0, 1, 2, 3});
        const DWORD rec = kBuildings + static_cast<u32>(building) * kBuildingSize;
        SetWord(f, rec + kBuildingType, static_cast<u16>(type));
        SetDword(f, rec + kBuildingCell, static_cast<u32>(CellValue(f)));
        // The tile record of the kind: four small numbers (a cell's place in the kind's eight), then the dword given out
        // and four more whose low byte is the one given out.
        const DWORD tile = kSlotTiles + static_cast<u32>(type) * 36;
        s32 k[4];
        for (int i = 0; i < 4; ++i) {
            k[i] = f.Rnd(0, 7);
            SetDword(f, tile + 4 * static_cast<DWORD>(i), static_cast<u32>(k[i]));
        }
        SetDword(f, tile + 16, f.Bits());
        for (DWORD i = 20; i < 36; i += 4) {
            SetDword(f, tile + i, f.Bits());
        }
        SetDword(f, kSlotCells + 4 * static_cast<u32>(k[index] + type * 8), static_cast<u32>(CellValue(f)));
        SetDword(f, kViewOrigin, static_cast<u32>(CellValue(f)));
    }
    else {
        building = LiveBuilding(f);
        index = f.Rnd(0, 3);
    }
    in.self = kNoThis; // this is not read
    in.args[1] = Choose(f, {0, 1, BySize(f)}); // not read
    in.args[2] = building;
    in.args[5] = Choose(f, {0, 1, BySize(f)}); // not read
    in.args[6] = index;
    f.Buffers(in); // the position (argument 0, 8 bytes), the dword (3), the byte (4)
}

// ---- goto_target_ctor: kind 1 copies x, y and the global; any other kind reads the building.

void GotoArguments(Feed &f, Input &in, bool synthetic)
{
    // The kind: the byte compared is the low one, so 0x101 and -255 are 1 as well.
    const s32 kind = synthetic ? Choose(f, {1, 1, 1, 0, 0, 2, 0xff, 0x101, 0x1ff, -1, -255, 0x7f, f.Rnd(0, 255), BySize(f)})
                               : Choose(f, {0, 0, 1, 1, 2});
    const bool one = (kind & 0xff) == 1;
    s32 building = f.Rnd(0, static_cast<int>(kBuildingCount) - 1);
    if (synthetic) {
        building = Choose(f, {0, 1, 3999, f.Rnd(0, 3999), f.Rnd(0, 60)});
        const DWORD rec = kBuildings + static_cast<u32>(building) * kBuildingSize;
        SetWord(f, rec + kBuildingX, static_cast<u16>(Choose(f, {0, 1, 0x7fff, 0x8000, 0xffff, f.Rnd(0, 0xffff)})));
        SetWord(f, rec + kBuildingY, static_cast<u16>(Choose(f, {0, 1, 0x7fff, 0x8000, 0xffff, f.Rnd(0, 0xffff)})));
        SetByte(f, rec + kBuildingAc, static_cast<u8>(Choose(f, {0, 1, 0x7f, 0x80, 0xff, f.Rnd(0, 255)})));
        SetDword(f, kTargetGlobal, f.Bits());
        if (one) {
            building = Choose(f, {0, 1, -1, BySize(f), building}); // stored only
        }
    }
    else if (one) {
        building = Choose(f, {0, 0, building}); // stored only
    }
    in.args[0] = building;
    in.args[1] = kind;
    in.args[2] = Choose(f, {0, 1, -1, BySize(f), f.Rnd(0, 300), static_cast<s32>(f.Bits()), Spread(f, 0, 300),
                            Spread(f, 0, 300)});
    in.args[3] = Choose(f, {0, 1, -1, BySize(f), f.Rnd(0, 300), static_cast<s32>(f.Bits()), Spread(f, 0, 300),
                            Spread(f, 0, 300)});
    f.Buffers(in); // this, the 0x18-byte record on the caller's stack
}

void Arguments(Feed &f, LookupInput which, Input &in, bool synthetic)
{
    switch (which) {
    case kLookupTradeFlags: TradeArguments(f, in); break;
    case kLookupSlotCopy: SlotCopyArguments(f, in, synthetic); break;
    case kLookupSlotTile: SlotTileArguments(f, in, synthetic); break;
    case kLookupGotoTarget: GotoArguments(f, in, synthetic); break;
    }
}

} // namespace

void LookupSynthetic(Feed &f, LookupInput which)
{
    const int base = which == kLookupTradeFlags ? 600 : which == kLookupSlotTile ? 400 : 300;
    for (int i = 0; i < base * f.Scale(); ++i) {
        Input in;
        Arguments(f, which, in, true);
        if (!f.Compare(in)) {
            return;
        }
    }
}

void LookupReal(Feed &f, LookupInput which)
{
    // The state is the game's: arguments (and, for the two with an object or a buffer, the buffer's bytes) only.
    for (int i = 0; i < 200 * f.Scale(); ++i) {
        Input in;
        Arguments(f, which, in, false);
        if (!f.Compare(in)) {
            return;
        }
    }
}

} // namespace zeus::reimpl::offline
