// What a walking figure gives the buildings around it, in Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Eleven functions that one function of the game calls for a figure's tile (x, y), and the food total one of them
// calls. Ten of them walk the tiles from (x - 2, y - 2) to (x + 2, y + 2), cut to the map, read the building on each
// tile from the building grid and do their work on that building's record; the food total reads one record and the
// tile mark one dword. The code follows the original's instructions
// one by one: every conditional jump of the original has a branch mark on each of its sides here, and the comment at
// each mark gives its address. A side that no input can reach has no mark, and its comment says why.
//
// The original keeps the row, the column and the grid offset of the walk in three dwords of memory and writes them as
// it goes; they are written here at the same points with the same values. It does no range check: a building number is
// multiplied by the record size 0x118 in 32 bits and added to the field's address, a grid offset is scaled and added to
// the grid's address. That is reproduced: the addresses are computed the same way, a building's record counted from
// where the building table is now (games/zeus/limit_tables.h) and read or written through At, a grid, which never
// moves, through AtFixed (core/hook/site.h). Words are read with the original's width and sign. eax is returned as the
// original leaves all of it; ecx, edx and the flags are not reproduced (no call site reads them after the call).
#include "games/zeus/reimpl/figure_services.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/routing_path.h"
#include "games/zeus/reimpl/storage_goods.h"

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
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u16 FixedWord(u32 address)
{
    return *AtFixed<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
}
void SetFixedWord(u32 address, u16 v)
{
    *AtFixed<volatile u16>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
// building * 0x118 in 32 bits. The original multiplies in steps (by 9, by 4, less the number, by 8; in the food
// total by 8, less the number, by 5, by 8): the same product modulo 2^32.
constexpr u32 Rec(u32 building)
{
    return building * 35u * 8u;
}
u32 Field(u32 building, DWORD field)
{
    return Rec(building) + kBuildingTable + field;
}
// A word of a building's stock by slot, the way the original addresses it: [(slot + building * 140) * 2 + base].
u32 StockWord(u32 building, u32 slot, DWORD field)
{
    return (slot + building * 35u * 4u) * 2u + kBuildingTable + field;
}
// A word of a grid: [offset * 2 + grid].
constexpr u32 GridWord(DWORD grid, u32 offset)
{
    return offset * 2u + grid;
}
// The grid offset of (x, y): start + y * 228 + x (y * 19 * 3 * 4), in 32 bits.
u32 TileOffset(u32 x, u32 y)
{
    return Dword(kMapStartOffset) + y * 19u * 3u * 4u + x;
}

using MainFn = int(__cdecl *)(int building);
using CostFn = int(__cdecl *)(int type, int kind);
using ModelFn = int(__cdecl *)(int level, int column);
using ScienceFn = int(__cdecl *)(int flag);
using TotalFn = int(__cdecl *)(int building);

// 0x4a60e0, 0x4a6210, 0x4a6340, 0x4a6470: the same instructions, another byte of the record (0x4a61d3, 0x4a6303,
// 0x4a6433, 0x4a6563). The addresses in the comments are 0x4a60e0's. The rows and the columns are counted down; the
// row and the column in memory are set to the one past the last before each walk.
int CoverAny(int x, int y, DWORD field)
{
    u32 edi = static_cast<u32>(x) - 2u; // 0x4a60ed
    u32 x1 = static_cast<u32>(x) + 2u;  // 0x4a60f0: [esp + 0x18]
    u32 edx = static_cast<u32>(y) + 2u; // 0x4a6101
    u32 ecx = static_cast<u32>(y) - 2u; // 0x4a6104
    u32 count = 0;                      // 0x4a60f5: [esp + 0x10]
    if (S(edi) >= 0) { // 0x4a60f3 (the jump at 0x4a6107)
        Branch(0);
    }
    else {
        Branch(1);
        edi = 0; // 0x4a6109
    }
    if (S(ecx) >= 0) { // 0x4a610b
        Branch(2);
    }
    else {
        Branch(3);
        ecx = 0; // 0x4a610f
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x4a6117
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u; // 0x4a611b .. 0x4a6120
    }
    const u32 height = Dword(kMapHeight);
    if (S(edx) < S(height)) { // 0x4a6128
        Branch(6);
    }
    else {
        Branch(7);
        edx = height - 1u; // 0x4a612c
    }
    SetDword(kWalkY, ecx);             // 0x4a6132
    u32 ebp = TileOffset(edi, ecx);    // 0x4a612f .. 0x4a614b
    const u32 step = edi - x1 + 0xe3u; // 0x4a6147 .. 0x4a614d
    SetDword(kWalkOffset, ebp);        // 0x4a6154
    if (S(ecx) > S(edx)) {             // 0x4a6152 (the jump at 0x4a615a)
        Branch(8);
        return S(count); // 0x4a6204
    }
    Branch(9);
    u32 rows = edx - ecx + 1u;   // 0x4a6160 .. 0x4a6163
    SetDword(kWalkY, rows + ecx); // 0x4a6167 .. 0x4a6169
    for (;;) {
        SetDword(kWalkX, edi); // 0x4a6171
        if (S(edi) > S(x1)) {  // 0x4a616f (the jump at 0x4a6177)
            Branch(10);
        }
        else {
            Branch(11);
            u32 cols = x1 - edi + 1u;                 // 0x4a6179 .. 0x4a6186
            u32 at = GridWord(kBuildingGrid, ebp);    // 0x4a617d
            ebp += cols;                              // 0x4a6187
            SetDword(kWalkX, cols + edi);             // 0x4a6189 .. 0x4a618c
            for (;;) {
                const s32 id = FixedSignedWord(at); // 0x4a6192
                if (id <= 0) {                 // 0x4a6195 (signed)
                    Branch(12);
                }
                else {
                    Branch(13);
                    const u32 b = static_cast<u32>(id);
                    bool set = false;
                    bool other = false;                    // go on to the type 0x7d test (0x4a61c9)
                    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x4a61aa
                        Branch(14);
                        other = true;
                    }
                    else {
                        Branch(15);
                        if (SignedWord(Field(b, kBuildingPeople)) > 0) { // 0x4a61ae
                            Branch(16);
                            set = true;
                        }
                        else {
                            Branch(17);
                            const s32 type = SignedWord(Field(b, kBuildingType)); // 0x4a61b8
                            if (type < 9) {                                       // 0x4a61bf (signed)
                                Branch(18);
                                other = true;
                            }
                            else {
                                Branch(19);
                                if (type <= 0xe) { // 0x4a61c4 (signed)
                                    Branch(20);
                                    set = true;
                                }
                                else {
                                    Branch(21);
                                    other = true;
                                }
                            }
                        }
                    }
                    if (other) {
                        if (Word(Field(b, kBuildingType)) != 0x7d) { // 0x4a61c9
                            Branch(22);
                        }
                        else {
                            Branch(23);
                            set = true;
                        }
                    }
                    if (set) {
                        SetByte(Field(b, field), 0x60); // 0x4a61d3
                        ++count;                        // 0x4a61da .. 0x4a61df
                    }
                }
                at += 2u;        // 0x4a61e3
                --cols;          // 0x4a61e6
                if (cols != 0) { // 0x4a61e7
                    Branch(24);
                    continue;
                }
                Branch(25);
                break;
            }
        }
        ebp += step;                // 0x4a61f1
        --rows;                     // 0x4a61f3
        SetDword(kWalkOffset, ebp); // 0x4a61f4
        if (rows != 0) {            // 0x4a61fe
            Branch(26);
            continue;
        }
        Branch(27);
        break;
    }
    return S(count); // 0x4a6204
}

// 0x4a65a0, 0x4a66b0: the same walk, for houses with people only (0x4a6679, 0x4a6789 write the byte). The addresses
// in the comments are 0x4a65a0's.
int CoverPeople(int x, int y, DWORD field)
{
    u32 edx = static_cast<u32>(y) + 2u; // 0x4a65ad
    u32 ecx = static_cast<u32>(y) - 2u; // 0x4a65b0
    u32 x1 = static_cast<u32>(x) + 2u;  // 0x4a65b3: [esp + 0x18]
    u32 edi = static_cast<u32>(x) - 2u; // 0x4a65b6
    u32 count = 0;
    if (S(edi) >= 0) { // 0x4a65b9 (the jump at 0x4a65c7)
        Branch(0);
    }
    else {
        Branch(1);
        edi = 0;
    }
    if (S(ecx) >= 0) { // 0x4a65cb
        Branch(2);
    }
    else {
        Branch(3);
        ecx = 0;
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x4a65d7
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u;
    }
    const u32 height = Dword(kMapHeight);
    if (S(edx) < S(height)) { // 0x4a65e8
        Branch(6);
    }
    else {
        Branch(7);
        edx = height - 1u;
    }
    SetDword(kWalkY, ecx);             // 0x4a65f2
    u32 ebx = TileOffset(edi, ecx);    // 0x4a65ef .. 0x4a660b
    const u32 step = edi - x1 + 0xe3u; // 0x4a6607 .. 0x4a660d
    SetDword(kWalkOffset, ebx);        // 0x4a6614
    if (S(ecx) > S(edx)) {             // 0x4a6612 (the jump at 0x4a661a)
        Branch(8);
        return S(count);
    }
    Branch(9);
    u32 rows = edx - ecx + 1u;
    SetDword(kWalkY, rows + ecx); // 0x4a6629
    for (;;) {
        SetDword(kWalkX, edi); // 0x4a6631
        if (S(edi) > S(x1)) {  // 0x4a662f (the jump at 0x4a6637)
            Branch(10);
        }
        else {
            Branch(11);
            u32 cols = x1 - edi + 1u;
            u32 at = GridWord(kBuildingGrid, ebx); // 0x4a663d
            ebx += cols;                           // 0x4a6647
            SetDword(kWalkX, cols + edi);          // 0x4a664c
            for (;;) {
                const s32 id = FixedSignedWord(at); // 0x4a6652
                if (id <= 0) {                 // 0x4a6656 (signed)
                    Branch(12);
                }
                else {
                    Branch(13);
                    const u32 b = static_cast<u32>(id);
                    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x4a666b
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        if (SignedWord(Field(b, kBuildingPeople)) <= 0) { // 0x4a666f
                            Branch(16);
                        }
                        else {
                            Branch(17);
                            SetByte(Field(b, field), 0x60); // 0x4a6679
                            ++count;
                        }
                    }
                }
                at += 2u;        // 0x4a6689
                --cols;          // 0x4a668c
                if (cols != 0) { // 0x4a668d
                    Branch(18);
                    continue;
                }
                Branch(19);
                break;
            }
        }
        ebx += step;                // 0x4a6697
        --rows;                     // 0x4a6699
        SetDword(kWalkOffset, ebx); // 0x4a669a
        if (rows != 0) {            // 0x4a66a4
            Branch(20);
            continue;
        }
        Branch(21);
        break;
    }
    return S(count); // 0x4a66a6
}

} // namespace

const core::site::Site kHouseModelValueSite{"house_model_value", 0x433d80,
                                            {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x8b, 0xc6, 0x83}};
const core::site::Site kScienceNamesSite{"science_names", 0x4200f0, {0x8b, 0x0d, 0xe0, 0xa4, 0x6a, 0x00, 0xb8, 0x01}};

int __cdecl FigureServiceCover6c(int x, int y)
{
    return CoverAny(x, y, kBuildingCover6c);
}
int __cdecl FigureServiceCover6d(int x, int y)
{
    return CoverAny(x, y, kBuildingCover6d);
}
int __cdecl FigureServiceCover6f(int x, int y)
{
    return CoverAny(x, y, kBuildingCover6f);
}
int __cdecl FigureServiceCover71(int x, int y)
{
    return CoverAny(x, y, kBuildingCover71);
}
int __cdecl FigureServiceCover77(int x, int y)
{
    return CoverPeople(x, y, kBuildingCover77);
}
int __cdecl FigureServiceCover78(int x, int y)
{
    return CoverPeople(x, y, kBuildingCover78);
}

// 0x4a67c0. The row, the column and the offset in memory go up a tile at a time here. The flag is read as a byte
// ([esp + 0x20] into bl). When the rows are none, eax is esi, which is still the 0 of 0x4a67cd.
int __cdecl FigureServiceCover4e(int x, int y, int flag)
{
    const ModelFn model = core::site::Function<ModelFn>(kHouseModelValueSite);
    u32 eax = static_cast<u32>(y) - 2u; // 0x4a67d8
    u32 edi = static_cast<u32>(x) - 2u; // 0x4a67d5
    u32 y1 = static_cast<u32>(y) + 2u;  // 0x4a67cf: [esp + 0x1c]
    u32 x1 = static_cast<u32>(x) + 2u;  // 0x4a67d2: [esp + 0x18], edx
    u32 count = 0;                      // 0x4a67dd
    SetDword(kHighestTaxValue, 0);      // 0x4a67e1
    if (S(edi) >= 0) {                  // 0x4a67db (the jump at 0x4a67ef)
        Branch(0);
    }
    else {
        Branch(1);
        edi = 0;
    }
    if (S(eax) >= 0) { // 0x4a67f3
        Branch(2);
    }
    else {
        Branch(3);
        eax = 0;
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x4a67ff
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u; // 0x4a6803 .. 0x4a6808
    }
    const u32 height = Dword(kMapHeight);
    if (S(y1) < S(height)) { // 0x4a6810
        Branch(6);
    }
    else {
        Branch(7);
        y1 = height - 1u; // 0x4a6814
    }
    SetDword(kWalkY, eax);             // 0x4a6824
    const u32 step = edi - x1 + 0xe3u; // 0x4a6822 .. 0x4a682e
    u32 ecx = TileOffset(edi, eax);    // 0x4a681f .. 0x4a683e
    SetDword(kWalkOffset, ecx);        // 0x4a6842
    if (S(eax) > S(y1)) {              // 0x4a6840 (the jump at 0x4a6848)
        Branch(8);
        return 0; // 0x4a690f: esi is 0 here
    }
    Branch(9);
    const u8 bl = static_cast<u8>(static_cast<u32>(flag)); // 0x4a684e
    for (;;) {
        SetDword(kWalkX, edi); // 0x4a6854
        if (S(edi) > S(x1)) {  // 0x4a6852 (the jump at 0x4a685a)
            Branch(10);
        }
        else {
            Branch(11);
            for (;;) {
                const s32 id = FixedSignedWord(GridWord(kBuildingGrid, ecx)); // 0x4a6860
                if (id <= 0) {                                           // 0x4a6868 (signed)
                    Branch(12);
                }
                else {
                    Branch(13);
                    const u32 b = static_cast<u32>(id);
                    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x4a687d
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        if (SignedWord(Field(b, kBuildingPeople)) <= 0) { // 0x4a6881
                            Branch(16);
                        }
                        else {
                            Branch(17);
                            const u32 value =
                                static_cast<u32>(model(SignedWord(Field(b, kBuildingResource)), 0x12)); // 0x4a6895
                            if (S(value) <= S(Dword(kHighestTaxValue))) { // 0x4a68a3
                                Branch(18);
                            }
                            else {
                                Branch(19);
                                SetDword(kHighestTaxValue, value); // 0x4a68a7
                            }
                            ecx = Dword(kWalkOffset);                                    // 0x4a68ae
                            SetByte(Field(b, kBuildingTaxCoverage), 0x32);               // 0x4a68bb
                            SetByte(Field(b, kBuildingByte84), bl != 0 ? 1u : 0u);       // 0x4a68b8, 0x4a68c2
                            ++count;                                                     // 0x4a68c8
                        }
                    }
                }
                const u32 col = Dword(kWalkX) + 1u; // 0x4a68cc .. 0x4a68d1
                ++ecx;                              // 0x4a68d2
                SetDword(kWalkX, col);              // 0x4a68d5
                SetDword(kWalkOffset, ecx);         // 0x4a68da
                if (S(col) <= S(x1)) {              // 0x4a68d3 (the jump at 0x4a68e0)
                    Branch(20);
                    continue;
                }
                Branch(21);
                break;
            }
        }
        const u32 row = Dword(kWalkY) + 1u; // 0x4a68e6 .. 0x4a68ef
        ecx += step;                        // 0x4a68f0
        SetDword(kWalkY, row);              // 0x4a68f4
        SetDword(kWalkOffset, ecx);         // 0x4a68f9
        if (S(row) <= S(y1)) {              // 0x4a68f2 (the jump at 0x4a68ff)
            Branch(22);
            continue;
        }
        Branch(23);
        break;
    }
    return S(count); // 0x4a6905
}

// 0x4a5d90. A building's main part has both words lowered by building_cost(0x79, 9), asked for again each time; a
// tile without a building whose terrain has bit 0x4000 has its damage word lowered the same way.
int __cdecl FigureServiceReduceRisks(int x, int y)
{
    const MainFn mainFn = core::reimpl::Function<MainFn>(kBuildingMain);
    const CostFn cost = core::site::Function<CostFn>(kBuildingCostSite);
    u32 y1 = static_cast<u32>(y) + 2u;  // 0x4a5d9f: [esp + 0x1c]
    u32 x1 = static_cast<u32>(x) + 2u;  // 0x4a5da2: [esp + 0x18]
    u32 edi = static_cast<u32>(x) - 2u; // 0x4a5da5
    u32 ecx = static_cast<u32>(y) - 2u; // 0x4a5dad
    u32 count = 0;                      // 0x4a5db2
    SetDword(kHighestRisk46, 0x3e8);    // 0x4a5db6
    SetDword(kHighestRisk48, 0x3e8);    // 0x4a5dbb
    if (S(edi) >= 0) {                  // 0x4a5db0 (the jump at 0x4a5dc8)
        Branch(0);
    }
    else {
        Branch(1);
        edi = 0;
    }
    if (S(ecx) >= 0) { // 0x4a5dcc
        Branch(2);
    }
    else {
        Branch(3);
        ecx = 0;
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x4a5dd7
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u;
    }
    const u32 height = Dword(kMapHeight);
    if (S(y1) < S(height)) { // 0x4a5de5
        Branch(6);
    }
    else {
        Branch(7);
        y1 = height - 1u;
    }
    SetDword(kWalkY, ecx);             // 0x4a5df7
    u32 eax = TileOffset(edi, ecx);    // 0x4a5dee .. 0x4a5e11
    const u32 step = edi - x1 + 0xe3u; // 0x4a5df5 .. 0x4a5e13
    SetDword(kWalkOffset, eax);        // 0x4a5e1b
    if (S(ecx) > S(y1)) {              // 0x4a5e19 (the jump at 0x4a5e20)
        Branch(8);
        return S(count); // 0x4a5f63
    }
    Branch(9);
    for (;;) {
        SetDword(kWalkX, edi); // 0x4a5e28
        if (S(edi) > S(x1)) {  // 0x4a5e26 (the jump at 0x4a5e2e)
            Branch(10);
        }
        else {
            Branch(11);
            for (;;) {
                const s32 id = FixedSignedWord(GridWord(kBuildingGrid, eax)); // 0x4a5e34
                if (id <= 0) {                                           // 0x4a5e3c (signed)
                    Branch(12);
                    if ((FixedDword(eax * 4u + kTerrainGrid) & 0x4000u) == 0) { // 0x4a5ee6
                        Branch(26);
                    }
                    else {
                        Branch(27);
                        const u32 at = GridWord(kDamageGrid, eax);     // 0x4a5f05
                        const s32 damage = FixedSignedWord(at);             // 0x4a5eeb
                        if (damage <= S(Dword(kHighestRisk46))) {      // 0x4a5ef3
                            Branch(28);
                        }
                        else {
                            Branch(29);
                            SetDword(kHighestRisk46, static_cast<u32>(damage)); // 0x4a5efb
                        }
                        const u32 less = static_cast<u32>(cost(0x79, 9));              // 0x4a5f01 .. 0x4a5f0c
                        SetFixedWord(at, static_cast<u16>(FixedWord(at) - static_cast<u16>(less))); // 0x4a5f11
                        if (static_cast<s16>(FixedWord(at)) >= 0) {                         // 0x4a5f17
                            Branch(30);
                        }
                        else {
                            Branch(31);
                            SetFixedWord(at, 0); // 0x4a5f1c
                        }
                        eax = Dword(kWalkOffset); // 0x4a5f1f
                    }
                }
                else {
                    Branch(13);
                    const u32 b = static_cast<u32>(mainFn(id)); // 0x4a5e44 .. 0x4a5e45
                    const u32 r46 = Field(b, kBuildingRisk46);
                    const u32 r48 = Field(b, kBuildingRisk48);
                    if (SignedWord(r46) <= S(Dword(kHighestRisk46))) { // 0x4a5e65
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        SetDword(kHighestRisk46, static_cast<u32>(SignedWord(r46))); // 0x4a5e69
                    }
                    u32 less = static_cast<u32>(cost(0x79, 9));                          // 0x4a5e6e .. 0x4a5e72
                    SetWord(r46, static_cast<u16>(Word(r46) - static_cast<u16>(less))); // 0x4a5e77
                    if (static_cast<s16>(Word(r46)) >= 0) {                              // 0x4a5e81
                        Branch(16);
                    }
                    else {
                        Branch(17);
                        SetWord(r46, 0); // 0x4a5e8a
                    }
                    if (SignedWord(r48) <= S(Dword(kHighestRisk48))) { // 0x4a5e98
                        Branch(18);
                    }
                    else {
                        Branch(19);
                        SetDword(kHighestRisk48, static_cast<u32>(SignedWord(r48))); // 0x4a5ea0
                    }
                    less = static_cast<u32>(cost(0x79, 9));                              // 0x4a5ea5 .. 0x4a5ea9
                    SetWord(r48, static_cast<u16>(Word(r48) - static_cast<u16>(less))); // 0x4a5eae
                    if (static_cast<s16>(Word(r48)) >= 0) {                              // 0x4a5eb8
                        Branch(20);
                    }
                    else {
                        Branch(21);
                        SetWord(r48, 0); // 0x4a5ec1
                    }
                    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x4a5ec8
                        Branch(22);
                    }
                    else {
                        Branch(23);
                        if (SignedWord(Field(b, kBuildingPeople)) <= 0) { // 0x4a5ed0
                            Branch(24);
                        }
                        else {
                            Branch(25);
                            ++count; // 0x4a5ed9
                        }
                    }
                    eax = Dword(kWalkOffset); // 0x4a5f1f
                }
                const u32 col = Dword(kWalkX) + 1u; // 0x4a5f24 .. 0x4a5f2e
                ++eax;                              // 0x4a5f2f
                SetDword(kWalkX, col);              // 0x4a5f32
                SetDword(kWalkOffset, eax);         // 0x4a5f38
                if (S(col) <= S(x1)) {              // 0x4a5f30 (the jump at 0x4a5f3d)
                    Branch(32);
                    continue;
                }
                Branch(33);
                break;
            }
        }
        const u32 row = Dword(kWalkY) + 1u; // 0x4a5f43 .. 0x4a5f4b
        eax += step;                        // 0x4a5f49
        SetDword(kWalkOffset, eax);         // 0x4a5f4c
        SetDword(kWalkY, row);              // 0x4a5f51
        if (S(row) <= S(y1)) {              // 0x4a5f59
            Branch(34);
            continue;
        }
        Branch(35);
        break;
    }
    return S(count); // 0x4a5f63
}

// 0x4a5f70. A tile's building number is tested against 0 only (a number below 0 goes on), and so is the people
// word. eax at the end is the row the walk stopped at: the first row when there are none, else one past the last.
int __cdecl FigureServiceReduceF4(int x, int y, int amount)
{
    const ModelFn model = core::site::Function<ModelFn>(kHouseModelValueSite);
    u32 y1 = static_cast<u32>(y) + 2u;  // 0x4a5f7b: [esp + 0x10]
    u32 eax = static_cast<u32>(y) - 2u; // 0x4a5f7e
    SetDword(kHighestF4, 0);            // 0x4a5f81
    u32 x1 = static_cast<u32>(x) + 2u;  // 0x4a5f8b: ebp
    u32 edi = static_cast<u32>(x) - 2u; // 0x4a5f8e
    if (S(edi) >= 0) {                  // 0x4a5f91 (the jump at 0x4a5f97)
        Branch(0);
    }
    else {
        Branch(1);
        edi = 0;
    }
    if (S(eax) >= 0) { // 0x4a5f9b
        Branch(2);
    }
    else {
        Branch(3);
        eax = 0;
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x4a5fa7
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u; // 0x4a5fab
    }
    const u32 height = Dword(kMapHeight);
    if (S(y1) < S(height)) { // 0x4a5fb4
        Branch(6);
    }
    else {
        Branch(7);
        y1 = height - 1u; // 0x4a5fb8
    }
    const u32 step = edi - x1 + 0xe3u; // 0x4a5fc0 .. 0x4a5fcc
    SetDword(kWalkY, eax);             // 0x4a5fc4
    u32 ecx = TileOffset(edi, eax);    // 0x4a5fbd .. 0x4a5fe2
    SetDword(kWalkOffset, ecx);        // 0x4a5fe6
    if (S(eax) > S(y1)) {              // 0x4a5fe4 (the jump at 0x4a5fec)
        Branch(8);
        return S(eax); // 0x4a60da: eax is the first row
    }
    Branch(9);
    for (;;) {
        SetDword(kWalkX, edi); // 0x4a5ff5
        if (S(edi) > S(x1)) {  // 0x4a5ff3 (the jump at 0x4a5ffb)
            Branch(10);
        }
        else {
            Branch(11);
            for (;;) {
                const s32 id = FixedSignedWord(GridWord(kBuildingGrid, ecx)); // 0x4a6001
                if (id == 0) {                                           // 0x4a6009
                    Branch(12);
                }
                else {
                    Branch(13);
                    const u32 b = static_cast<u32>(id);
                    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x4a6022
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        if (Word(Field(b, kBuildingPeople)) == 0) { // 0x4a6026
                            Branch(16);
                        }
                        else {
                            Branch(17);
                            const u32 f4 = Field(b, kBuildingValueF4);
                            const u32 before = Dword(f4);          // 0x4a6030
                            if (S(before) <= S(Dword(kHighestF4))) { // 0x4a603c
                                Branch(18);
                            }
                            else {
                                Branch(19);
                                SetDword(kHighestF4, before); // 0x4a6040
                            }
                            SetDword(f4, before - static_cast<u32>(amount)); // 0x4a6045 .. 0x4a604d
                            const u32 least =
                                static_cast<u32>(model(SignedWord(Field(b, kBuildingResource)), 0xf)); // 0x4a605b
                            if (S(Dword(f4)) >= S(least)) { // 0x4a6069
                                Branch(20);
                            }
                            else {
                                Branch(21);
                                SetDword(f4, static_cast<u32>(model(SignedWord(Field(b, kBuildingResource)),
                                                                    0xf))); // 0x4a606d .. 0x4a607f
                            }
                            if (S(Dword(f4)) <= 0x64) { // 0x4a6090
                                Branch(22);
                            }
                            else {
                                Branch(23);
                                SetDword(f4, 0x64); // 0x4a6094
                            }
                        }
                    }
                }
                const u32 col = Dword(kWalkX) + 1u; // 0x4a609a .. 0x4a60a5
                ecx = Dword(kWalkOffset) + 1u;      // 0x4a609f .. 0x4a60a6
                SetDword(kWalkX, col);              // 0x4a60a9
                SetDword(kWalkOffset, ecx);         // 0x4a60ae
                if (S(col) <= S(x1)) {              // 0x4a60a7 (the jump at 0x4a60b4)
                    Branch(24);
                    continue;
                }
                Branch(25);
                break;
            }
        }
        eax = Dword(kWalkY) + 1u;   // 0x4a60ba .. 0x4a60c3
        ecx += step;                // 0x4a60c4
        SetDword(kWalkY, eax);      // 0x4a60c8
        SetDword(kWalkOffset, ecx); // 0x4a60cd
        if (S(eax) <= S(y1)) {      // 0x4a60c6 (the jump at 0x4a60d3)
            Branch(26);
            continue;
        }
        Branch(27);
        break;
    }
    return S(eax); // 0x4a60d9
}

// 0x4ff7b0. A good's stock slot comes from the jump table at 0x4ff870 (22 entries, good - 1): each of its fifteen
// targets has a mark. A good the table does not know (and good 0, whose index wraps) reads the word before the
// stock (slot -1).
int __cdecl BuildingGoodsTotal(int building)
{
    const u32 b = static_cast<u32>(building);
    u32 eax = 0;                               // 0x4ff7b5
    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x4ff7d1
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 left = Dword(kGoodsCount); // 0x4ff7d9
    if (S(left) <= 0) {            // 0x4ff7df
        Branch(2);
        return 0;
    }
    Branch(3);
    u32 at = kGoodsList; // 0x4ff7e8
    for (;;) {
        const u32 index = Dword(at) - 1u; // 0x4ff7ef .. 0x4ff7f1
        u32 slot;
        if (index > 0x15u) { // 0x4ff7f2 (unsigned)
            Branch(4);
            slot = 0xffffffffu; // 0x4ff85d
        }
        else {
            Branch(5);
            switch (index) { // 0x4ff7f7: the table at 0x4ff870
            case 6:
                Branch(6);
                slot = 0; // 0x4ff7fe
                break;
            case 5:
                Branch(7);
                slot = 1; // 0x4ff802
                break;
            case 4:
                Branch(8);
                slot = 2; // 0x4ff809
                break;
            case 3:
                Branch(9);
                slot = 3; // 0x4ff810
                break;
            case 2:
                Branch(10);
                slot = 4; // 0x4ff817
                break;
            case 0:
                Branch(11);
                slot = 5; // 0x4ff81e
                break;
            case 1:
                Branch(12);
                slot = 6; // 0x4ff825
                break;
            case 7:
                Branch(13);
                slot = 7; // 0x4ff82c
                break;
            case 20:
                Branch(14);
                slot = 8; // 0x4ff833
                break;
            case 19:
                Branch(15);
                slot = 9; // 0x4ff83a
                break;
            case 13:
                Branch(16);
                slot = 0xa; // 0x4ff841
                break;
            case 17:
                Branch(17);
                slot = 0xb; // 0x4ff848
                break;
            case 14:
                Branch(18);
                slot = 0xf; // 0x4ff84f
                break;
            case 21:
                Branch(19);
                slot = 0x13; // 0x4ff856
                break;
            default: // 8 .. 12, 15, 16, 18
                Branch(20);
                slot = 0xffffffffu; // 0x4ff85d
                break;
            }
        }
        eax += static_cast<u32>(SignedWord(Field(b, kBuildingStock54) + slot * 2u)); // 0x4ff860 .. 0x4ff865
        at += 4u;                                                                    // 0x4ff867
        --left;                                                                      // 0x4ff86a
        if (left != 0) {                                                             // 0x4ff86b
            Branch(21);
            continue;
        }
        Branch(22);
        break;
    }
    return S(eax);
}

// 0x40d160 (market, x, y). For every house on the tiles (people above 0, or a type from 9 to 14): food first, up to a
// limit by its people, from the market's stock of the goods in play (only goods 1 to 8 move); then the five other
// goods of the handout table. The count returned is the houses looked at: edi is it wherever the original leaves
// (0 until a row has been walked).
int __cdecl FigureMarketDistribute(int market, int x, int y)
{
    const TotalFn total = core::reimpl::Function<TotalFn>(kBuildingGoodsTotal);
    const ModelFn model = core::site::Function<ModelFn>(kHouseModelValueSite);
    const ScienceFn science = core::site::Function<ScienceFn>(kScienceNamesSite);
    const u32 mk = static_cast<u32>(market);
    u32 x1 = static_cast<u32>(x) + 2u;  // 0x40d16f: [esp + 0x18]
    u32 y1 = static_cast<u32>(y) + 2u;  // 0x40d174: [esp + 0x20]
    u32 x0 = static_cast<u32>(x) - 2u;  // 0x40d177: ebx, [esp + 0x3c]
    u32 eax = static_cast<u32>(y) - 2u; // 0x40d17a
    u32 count = 0;                      // 0x40d17f: [esp + 0x1c]
    if (S(x0) >= 0) {                   // 0x40d17d (the jump at 0x40d18f)
        Branch(0);
    }
    else {
        Branch(1);
        x0 = 0; // 0x40d191 .. 0x40d195
    }
    if (S(eax) >= 0) { // 0x40d197
        Branch(2);
    }
    else {
        Branch(3);
        eax = 0;
    }
    const u32 width = Dword(kMapWidth);
    if (S(x1) < S(width)) { // 0x40d1a3
        Branch(4);
    }
    else {
        Branch(5);
        x1 = width - 1u;
    }
    const u32 height = Dword(kMapHeight);
    if (S(y1) < S(height)) { // 0x40d1b2
        Branch(6);
    }
    else {
        Branch(7);
        y1 = height - 1u;
    }
    SetDword(kWalkY, eax);            // 0x40d1c4
    u32 edx = TileOffset(x0, eax);    // 0x40d1bb .. 0x40d1de
    const u32 step = x0 - x1 + 0xe3u; // 0x40d1c2 .. 0x40d1e0: [esp + 0x30]
    SetDword(kWalkOffset, edx);       // 0x40d1e8
    if (S(eax) > S(y1)) {             // 0x40d1e6 (the jump at 0x40d1f2)
        Branch(8);
        return 0; // 0x40d5af: edi is still the 0 of 0x40d172
    }
    Branch(9);
    for (;;) {
        SetDword(kWalkX, x0); // 0x40d1fa
        if (S(x0) > S(x1)) {  // 0x40d1f8 (the jump at 0x40d200)
            Branch(10);
        }
        else {
            Branch(11);
            for (;;) {
                const s32 id = FixedSignedWord(GridWord(kBuildingGrid, edx)); // 0x40d206
                bool house = false;
                u32 b = 0;
                s16 people = 0;
                if (id <= 0) { // 0x40d20e (the jump at 0x40d214; signed)
                    Branch(12);
                }
                else {
                    Branch(13);
                    b = static_cast<u32>(id);
                    if (Byte(Field(b, kBuildingByte5)) == 0) { // 0x40d22f
                        Branch(14);
                    }
                    else {
                        Branch(15);
                        people = static_cast<s16>(Word(Field(b, kBuildingPeople))); // 0x40d237
                        if (people > 0) {                                           // 0x40d23e (signed)
                            Branch(16);
                            house = true;
                        }
                        else {
                            Branch(17);
                            const s32 type = SignedWord(Field(b, kBuildingType)); // 0x40d243
                            if (type < 9) {                                       // 0x40d24a (signed)
                                Branch(18);
                            }
                            else {
                                Branch(19);
                                if (type > 0xe) { // 0x40d253 (signed)
                                    Branch(20);
                                }
                                else {
                                    Branch(21);
                                    house = true;
                                }
                            }
                        }
                    }
                }
                if (house) {
                    u32 level = static_cast<u32>(SignedWord(Field(b, kBuildingResource))); // 0x40d25c: [esp + 0x28]
                    ++count;                                                             // 0x40d263 .. 0x40d26f
                    if (level == 0xc) {                                                  // 0x40d26c
                        Branch(22);
                    }
                    else {
                        Branch(23);
                        if (level == 6) { // 0x40d275
                            Branch(24);
                        }
                        else {
                            Branch(25);
                            ++level; // 0x40d27a
                        }
                    }
                    s32 give;  // [esp + 0x10]
                    s32 limit; // [esp + 0x14]
                    if (people != 0) { // 0x40d27f
                        Branch(26);
                        const s32 n = people;                     // 0x40d296
                        const s32 half = (n - (n >> 31)) >> 1;    // 0x40d299 .. 0x40d2a6: halved, toward zero
                        give = 1;                                 // 0x40d29b
                        if (half < 1) {                           // 0x40d2a8 (signed)
                            Branch(28);
                        }
                        else {
                            Branch(29);
                            give = half; // 0x40d2ad
                        }
                        limit = S(static_cast<u32>(n) + static_cast<u32>(n)); // 0x40d2b1
                    }
                    else {
                        Branch(27);
                        give = 0x14;  // 0x40d284
                        limit = 0x50; // 0x40d28c
                    }
                    u32 have = static_cast<u32>(total(id)); // 0x40d2b8 .. 0x40d2b9
                    if (S(have) >= limit) {                 // 0x40d2c5
                        Branch(30);
                    }
                    else {
                        Branch(31);
                        u32 left = Dword(kGoodsCount); // 0x40d2cd
                        if (S(left) <= 0) {            // 0x40d2d3
                            Branch(32);
                        }
                        else {
                            Branch(33);
                            u32 at = kGoodsList; // 0x40d2db
                            for (;;) {
                                const u32 good = Dword(at); // 0x40d2e4
                                if (good == 0) {            // 0x40d2e7
                                    Branch(34);
                                }
                                else {
                                    Branch(35);
                                    const u32 index = good - 1u; // 0x40d2ef
                                    u32 slot;
                                    if (index > 0x15u) { // 0x40d2f2 (unsigned)
                                        Branch(36);
                                        slot = 0xffffffffu; // 0x40d35d
                                    }
                                    else {
                                        Branch(37);
                                        switch (index) { // 0x40d2f7: the table at 0x40d5bc
                                        case 6:
                                            Branch(90);
                                            slot = 0; // 0x40d2fe
                                            break;
                                        case 5:
                                            Branch(91);
                                            slot = 1; // 0x40d302
                                            break;
                                        case 4:
                                            Branch(92);
                                            slot = 2; // 0x40d309
                                            break;
                                        case 3:
                                            Branch(93);
                                            slot = 3; // 0x40d310
                                            break;
                                        case 2:
                                            Branch(94);
                                            slot = 4; // 0x40d317
                                            break;
                                        case 0:
                                            Branch(95);
                                            slot = 5; // 0x40d31e
                                            break;
                                        case 1:
                                            Branch(96);
                                            slot = 6; // 0x40d325
                                            break;
                                        case 7:
                                            Branch(97);
                                            slot = 7; // 0x40d32c
                                            break;
                                        case 20:
                                            Branch(98);
                                            slot = 8; // 0x40d333
                                            break;
                                        case 19:
                                            Branch(99);
                                            slot = 9; // 0x40d33a
                                            break;
                                        case 13:
                                            Branch(100);
                                            slot = 0xa; // 0x40d341
                                            break;
                                        case 17:
                                            Branch(101);
                                            slot = 0xb; // 0x40d348
                                            break;
                                        case 14:
                                            Branch(102);
                                            slot = 0xf; // 0x40d34f
                                            break;
                                        case 21:
                                            Branch(103);
                                            slot = 0x13; // 0x40d356
                                            break;
                                        default: // 8 .. 12, 15, 16, 18
                                            Branch(104);
                                            slot = 0xffffffffu; // 0x40d35d
                                            break;
                                        }
                                    }
                                    const u32 from = StockWord(mk, slot, kBuildingStock56); // 0x40d360 .. 0x40d36f
                                    const s16 stock = static_cast<s16>(Word(from));         // a signed word
                                    if (stock <= 0) { // 0x40d377 (signed)
                                        Branch(38);
                                    }
                                    else {
                                        Branch(39);
                                        s32 n = S(static_cast<u32>(limit) - have); // 0x40d37c .. 0x40d380
                                        if (give >= n) {                           // 0x40d382 (signed)
                                            Branch(40);
                                        }
                                        else {
                                            Branch(41);
                                            n = give; // 0x40d388
                                        }
                                        if (n <= 0) { // 0x40d38c (signed)
                                            Branch(42);
                                        }
                                        else {
                                            Branch(43);
                                            if (n < stock) { // 0x40d393 (signed)
                                                Branch(44);
                                            }
                                            else {
                                                Branch(45);
                                                n = stock; // 0x40d397
                                            }
                                            if (S(good) <= 0) { // 0x40d399
                                                Branch(46);
                                            }
                                            else {
                                                Branch(47);
                                                if (S(good) > 8) { // 0x40d39d
                                                    Branch(48);
                                                }
                                                else {
                                                    Branch(49);
                                                    const u32 to = StockWord(b, slot, kBuildingStock54); // 0x40d3a2
                                                    SetWord(to, static_cast<u16>(Word(to) + static_cast<u16>(n)));     // 0x40d3b1
                                                    SetWord(from, static_cast<u16>(Word(from) - static_cast<u16>(n))); // 0x40d3b9
                                                    have += static_cast<u32>(n);                                       // 0x40d3c1
                                                }
                                            }
                                        }
                                    }
                                }
                                at += 4u;        // 0x40d3cb
                                --left;          // 0x40d3ce
                                if (left != 0) { // 0x40d3d3
                                    Branch(50);
                                    continue;
                                }
                                Branch(51);
                                break;
                            }
                        }
                    }
                    for (u32 k = 1;;) { // 0x40d3d9: ebx, [esp + 0x10]
                        u32 entry;      // ebp, [esp + 0x14]
                        bool other = false;
                        if (k != 5) { // 0x40d3e2
                            Branch(52);
                        }
                        else {
                            Branch(53);
                            if ((static_cast<u32>(science(0)) & 0xffu) == 0) { // 0x40d3f1
                                Branch(54);
                            }
                            else {
                                Branch(55);
                                other = true;
                            }
                        }
                        if (other) {
                            entry = kHandoutTable + 6u * kHandoutRecord; // 0x40d3f5: 0x5e86b0
                        }
                        else {
                            entry = kHandoutTable + k * 13u * 4u; // 0x40d400 .. 0x40d406
                        }
                        u32 want = 0;
                        bool hand = false;
                        bool ask = false;
                        if (Word(Field(b, kBuildingPeople)) != 0) { // 0x40d413
                            Branch(56);
                            ask = true;
                        }
                        else {
                            Branch(57);
                            if (k == 1) { // 0x40d41d
                                Branch(58);
                                want = 0xa; // 0x40d427
                                hand = true;
                            }
                            else {
                                Branch(59);
                                if (k != 2) { // 0x40d422
                                    Branch(60);
                                    ask = true;
                                }
                                else {
                                    Branch(61);
                                    want = 0xa;
                                    hand = true;
                                }
                            }
                        }
                        if (ask) {
                            // 0x40d42e .. 0x40d437
                            want = static_cast<u32>(model(S(level), S(FixedDword(entry + 0x2c))));
                            if (Byte(Field(b, kBuildingByte3)) <= 1) {                        // 0x40d445 (unsigned)
                                Branch(62);
                            }
                            else {
                                Branch(63);
                                want <<= 2; // 0x40d44a
                            }
                            const s32 type = SignedWord(Field(b, kBuildingType)); // 0x40d44d
                            if (type < 9) {                                       // 0x40d454 (signed)
                                Branch(64);
                            }
                            else {
                                Branch(65);
                                if (type > 0xe) { // 0x40d459 (signed)
                                    Branch(66);
                                }
                                else {
                                    Branch(67);
                                    want += want; // 0x40d45e
                                }
                            }
                            if (want == 0) { // 0x40d460
                                Branch(68);
                            }
                            else {
                                Branch(69);
                                hand = true;
                            }
                        }
                        if (hand) {
                            // 0x40d468 .. 0x40d47e
                            SetWord(StockWord(mk, FixedDword(entry + 0x1c), kBuildingWords9e), 0xa);
                            const u32 slot = FixedDword(entry + 0x10);                               // 0x40d488
                            if (static_cast<s16>(Word(StockWord(mk, slot, kBuildingStock56))) <= 0) { // 0x40d48d
                                Branch(70);
                            }
                            else {
                                Branch(71);
                                u32 n = want + want; // 0x40d49f
                                bool capped = false;
                                u32 cap = 0;
                                if (k != 5) { // 0x40d49c (the jump at 0x40d4a2)
                                    Branch(72);
                                    if (k != 4) { // 0x40d4b4
                                        Branch(74);
                                    }
                                    else {
                                        Branch(75);
                                        cap = static_cast<u32>(model(SignedWord(Field(b, kBuildingResource)), 0xd));
                                        capped = true; // 0x40d4b9 .. 0x40d4c7
                                    }
                                }
                                else {
                                    Branch(73);
                                    cap = static_cast<u32>(model(SignedWord(Field(b, kBuildingResource)), 6));
                                    capped = true; // 0x40d4a4 .. 0x40d4c7
                                }
                                if (capped) {
                                    if (S(n) <= S(cap)) { // 0x40d4cf
                                        Branch(76);
                                    }
                                    else {
                                        Branch(77);
                                        n = cap; // 0x40d4d3
                                    }
                                }
                                // 0x40d4d5 .. 0x40d4e4
                                const u32 to = StockWord(b, FixedDword(entry + 0x10), kBuildingStock54);
                                u16 held = Word(to);                                                // 0x40d4e7
                                n -= static_cast<u32>(static_cast<s32>(static_cast<s16>(held)));    // 0x40d4ef .. 0x40d4f2
                                if (S(n) <= 0) { // 0x40d4f4
                                    Branch(78);
                                }
                                else {
                                    Branch(79);
                                    s32 unit = 1; // 0x40d501
                                    const s32 stock = SignedWord(StockWord(mk, slot, kBuildingStock56)); // 0x40d506
                                    if (S(k) < 4) { // 0x40d4fe (the jump at 0x40d50e)
                                        Branch(80);
                                    }
                                    else {
                                        Branch(81);
                                        // 0x40d510: the count runs from 1 to 5 (it ends at 0x40d553, before
                                        // 6), so the side taken has no mark; the side not taken has its own.
                                        if (S(k) <= 5) {
                                            Branch(105);
                                            unit = 0x64; // 0x40d515
                                        }
                                    }
                                    const s32 can = stock / unit; // 0x40d51a: signed
                                    u32 moved = n;                // 0x40d51d
                                    if (S(n) < can) {             // 0x40d51f
                                        Branch(82);
                                    }
                                    else {
                                        Branch(83);
                                        moved = static_cast<u32>(can); // 0x40d523
                                    }
                                    held = static_cast<u16>(held + static_cast<u16>(moved)); // 0x40d529
                                    SetWord(to, held);                                       // 0x40d52e
                                    // 0x40d536
                                    const u32 from = StockWord(mk, FixedDword(entry + 0x10), kBuildingStock56);
                                    SetWord(from, static_cast<u16>(Word(from) -
                                                                   static_cast<u16>(static_cast<u32>(unit) * moved))); // 0x40d53b
                                }
                            }
                        }
                        ++k;           // 0x40d552
                        if (S(k) < 6) { // 0x40d553 (the jump at 0x40d55a)
                            Branch(84);
                            continue;
                        }
                        Branch(85);
                        break;
                    }
                    edx = Dword(kWalkOffset); // 0x40d560
                }
                const u32 col = Dword(kWalkX) + 1u; // 0x40d56e .. 0x40d577
                ++edx;                              // 0x40d578
                SetDword(kWalkX, col);              // 0x40d57b
                SetDword(kWalkOffset, edx);         // 0x40d580
                if (S(col) <= S(x1)) {              // 0x40d579 (the jump at 0x40d586)
                    Branch(86);
                    continue;
                }
                Branch(87);
                break;
            }
        }
        const u32 row = Dword(kWalkY) + 1u; // 0x40d590 .. 0x40d599
        edx += step;                        // 0x40d59a
        SetDword(kWalkY, row);              // 0x40d59e
        SetDword(kWalkOffset, edx);         // 0x40d5a3
        if (S(row) <= S(y1)) {              // 0x40d59c (the jump at 0x40d5a9)
            Branch(88);
            continue;
        }
        Branch(89);
        break;
    }
    return S(count); // 0x40d5af: edi was loaded from the count at 0x40d58c
}

// 0x4a3100. cl is twice the group (a shift count: its low five bits). eax is the group when it is below 0, the mark's
// dword when the two bits are already 3, else the bits put in.
int __cdecl FigureTrailMark(int group, int index)
{
    if (group < 0) { // 0x4a3105 (signed)
        Branch(0);
        return group;
    }
    Branch(1);
    const u32 shift = (static_cast<u32>(group) + static_cast<u32>(group)) & 31u; // 0x4a310d (the low 5 bits)
    const u32 at = static_cast<u32>(index) * 4u + kTrailMarks;                   // 0x4a3110
    const u32 mark = FixedDword(at);
    if (((mark >> shift) & 3u) >= 3u) { // 0x4a3119 .. 0x4a311e (unsigned)
        Branch(2);
        return S(mark);
    }
    Branch(3);
    const u32 bits = 7u << shift;                 // 0x4a312e .. 0x4a3133
    SetFixedDword(at, (~(3u << shift) & mark) | bits); // 0x4a3123 .. 0x4a3137
    return S(bits);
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
using core::reimpl::Twice;

namespace {

// The row and the column of the walk are next to each other; the offset is elsewhere.
static_assert(kWalkY + 4 == kWalkX);
static_assert(kHighestRisk46 + 4 == kHighestRisk48);

// A field of every building.
constexpr Region BuildingField(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}

// Each coverage function writes its byte of every building record the grid can name, and the walk's three dwords.
const Region kCover6cWrites[] = {BuildingField(kBuildingCover6c, 1),
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
const Region kCover6dWrites[] = {BuildingField(kBuildingCover6d, 1),
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
const Region kCover6fWrites[] = {BuildingField(kBuildingCover6f, 1),
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
const Region kCover71Writes[] = {BuildingField(kBuildingCover71, 1),
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
const Region kCover77Writes[] = {BuildingField(kBuildingCover77, 1),
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
const Region kCover78Writes[] = {BuildingField(kBuildingCover78, 1),
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
const Region kCover4eWrites[] = {BuildingField(kBuildingTaxCoverage, 1),
                                 BuildingField(kBuildingByte84, 1),
                                 {kHighestTaxValue, 4},
                                 {kWalkY, 8},
                                 {kWalkOffset, 4}};
// Both risk words (next to each other), and the damage word of every tile.
static_assert(kBuildingRisk46 + 2 == kBuildingRisk48);
const Region kReduceRisksWrites[] = {BuildingField(kBuildingRisk46, 4),
                                     {kDamageGrid, kTileGridSize * 2},
                                     {kHighestRisk46, 8},
                                     {kWalkY, 8},
                                     {kWalkOffset, 4}};
const Region kReduceF4Writes[] = {BuildingField(kBuildingValueF4, 4),
                                  {kHighestF4, 4},
                                  {kWalkY, 8},
                                  {kWalkOffset, 4}};
// The stock words: slots 0 to 15 of a house from +0x54 and of the market from +0x56 (the handout table's slots are 8
// to 11 and 15, the food's 0 to 7), so +0x54 to +0x75 of a record; the market's five words from +0x9e.
const Region kDistributeWrites[] = {BuildingField(kBuildingStock54, 0x22),
                                    BuildingField(kBuildingWords9e, 10),
                                    {kWalkY, 8},
                                    {kWalkOffset, 4}};
// A dword a tile of the 228 x 228 grid (the index the caller gives is a figure's grid offset).
const Region kTrailWrites[] = {{kTrailMarks, kTileGridSize * 4}};

const Callee kCover4eCallees[] = {Twice(kHouseModelValueSite)};
const Callee kReduceRisksCallees[] = {Ours(kBuildingMain), Twice(kBuildingCostSite)};
const Callee kReduceF4Callees[] = {Twice(kHouseModelValueSite)};
const Callee kDistributeCallees[] = {Ours(kBuildingGoodsTotal), Twice(kHouseModelValueSite),
                                     Twice(kScienceNamesSite)};

} // namespace

const Replaced kFigureServiceCover6c{"figure_service_cover_6c", 0x4a60e0, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56},
                                     Cdecl(2), Stateful(&FigureServiceCover6c, kCover6cWrites), Branches(28)};
const Replaced kFigureServiceCover6d{"figure_service_cover_6d", 0x4a6210, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56},
                                     Cdecl(2), Stateful(&FigureServiceCover6d, kCover6dWrites), Branches(28)};
const Replaced kFigureServiceCover6f{"figure_service_cover_6f", 0x4a6340, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56},
                                     Cdecl(2), Stateful(&FigureServiceCover6f, kCover6fWrites), Branches(28)};
const Replaced kFigureServiceCover71{"figure_service_cover_71", 0x4a6470, {0x51, 0x8b, 0x4c, 0x24, 0x08, 0x53, 0x55, 0x56},
                                     Cdecl(2), Stateful(&FigureServiceCover71, kCover71Writes), Branches(28)};
const Replaced kFigureServiceCover77{"figure_service_cover_77", 0x4a65a0, {0x51, 0x8b, 0x4c, 0x24, 0x0c, 0x53, 0x55, 0x56},
                                     Cdecl(2), Stateful(&FigureServiceCover77, kCover77Writes), Branches(22)};
const Replaced kFigureServiceCover78{"figure_service_cover_78", 0x4a66b0, {0x51, 0x8b, 0x4c, 0x24, 0x0c, 0x53, 0x55, 0x56},
                                     Cdecl(2), Stateful(&FigureServiceCover78, kCover78Writes), Branches(22)};
const Replaced kFigureServiceCover4e{"figure_service_cover_4e", 0x4a67c0, {0x51, 0x8b, 0x44, 0x24, 0x0c, 0x53, 0x55, 0x56},
                                     Cdecl(3), Stateful(&FigureServiceCover4e, kCover4eWrites), Calls(kCover4eCallees),
                                     Branches(24)};
const Replaced kFigureServiceReduceRisks{"figure_service_reduce_risks", 0x4a5d90,
                                         {0x51, 0x8b, 0x4c, 0x24, 0x0c, 0x53, 0x55, 0x56}, Cdecl(2),
                                         Stateful(&FigureServiceReduceRisks, kReduceRisksWrites),
                                         Calls(kReduceRisksCallees), Branches(36)};
const Replaced kFigureServiceReduceF4{"figure_service_reduce_f4", 0x4a5f70, {0x8b, 0x44, 0x24, 0x08, 0x53, 0x55, 0x57, 0x8b},
                                      Cdecl(3), Stateful(&FigureServiceReduceF4, kReduceF4Writes),
                                      Calls(kReduceF4Callees), Branches(28)};
const Replaced kFigureMarketDistribute{"figure_market_distribute", 0x40d160, {0x83, 0xec, 0x24, 0x8b, 0x44, 0x24, 0x30, 0x53},
                                       Cdecl(3), Stateful(&FigureMarketDistribute, kDistributeWrites),
                                       Calls(kDistributeCallees), Branches(106)};
// Pure: no store but the pushes of the registers it keeps; it reads a building record and the goods in play.
const Replaced kBuildingGoodsTotal{"building_goods_total", 0x4ff7b0, {0x8b, 0x54, 0x24, 0x04, 0x56, 0x33, 0xc0, 0x8d},
                                   Cdecl(1), Pure(&BuildingGoodsTotal), Branches(23)};
const Replaced kFigureTrailMark{"figure_trail_mark", 0x4a3100, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x85, 0xc0, 0x7c},
                                Cdecl(2), Stateful(&FigureTrailMark, kTrailWrites), Branches(4)};

} // namespace zeus::reimpl
