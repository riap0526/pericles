// Three functions of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) for the
// building of type 0x50, written from its disassembly: its tiles (0x5b02e0), its road (0x5b04f0) and whether it has one
// (0x5b0590).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole as the
// original leaves it. A building's record is counted from where the building table is now; the terrain and the table
// of directions do not move and are indexed by values of the game's state, so they are read at their own place
// (core/hook/site.h AtFixed). ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/building/two_part.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/tile_search.h"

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
s32 SignedWord(u32 address) // sign-extended
{
    return static_cast<s16>(Word(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}

using OneFn = int(__cdecl *)(int a);
using ThreeFn = int(__cdecl *)(int a, int b, int c);

u32 Rec(u32 building)
{
    return building * kBuildingTable.size + kBuildingTable;
}

// The building's fields.
constexpr u32 kX = 0x06;         // word, signed
constexpr u32 kY = 0x08;         // word, signed
constexpr u32 kHasRoad = 0x18;   // word: 100 or 0
constexpr u32 kWord20 = 0x20;    // word
constexpr u32 kRoadX = 0x26;     // word, signed
constexpr u32 kRoadY = 0x28;     // word, signed
constexpr u32 kPrevious = 0x38;  // word, signed: the part before it
constexpr u32 kDirection = 0xac; // byte

constexpr DWORD kRects = 0x5e4958;    // 0xe0 bytes a direction: +0, +4 the offset, +0x20, +0x24 the size
constexpr u32 kRectBytes = 0xe0;
constexpr DWORD kTerrain = 0xcce128;  // dword a tile
constexpr DWORD kMapStart = 0xda2f80; // dword: the offset of the map's first tile
constexpr DWORD kFoundY = 0xf13940;   // dword: the road tile the search found
constexpr DWORD kFoundX = 0xf13944;   // dword
constexpr u8 kRoad = 0x40;

} // namespace

// 0x5b02e0. No conditional jump. The first tile is read back through the caller's pointers after it was written, as
// the original does.
int __cdecl Building50TileSpan(int building, int *x0, int *y0, int *x1, int *y1)
{
    volatile s32 *const left = At<volatile s32>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(x0)));
    volatile s32 *const top = At<volatile s32>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(y0)));
    volatile s32 *const right = At<volatile s32>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(x1)));
    volatile s32 *const bottom = At<volatile s32>(static_cast<u32>(reinterpret_cast<std::uintptr_t>(y1)));
    const u32 rec = Rec(U(Function<OneFn>(kBuildingMain)(building))); // 0x5b02e6
    const u32 rect = kRects + Byte(rec + kDirection) * kRectBytes;    // 0x5b02fc .. 0x5b031a
    const u32 x = U(SignedWord(rec + kX));                            // 0x5b030a
    *left = S(x + FixedDword(rect));                                  // 0x5b031f .. 0x5b0327
    const u32 y = U(SignedWord(rec + kY));                            // 0x5b0329
    *top = S(y + FixedDword(rect + 4));                               // 0x5b032d .. 0x5b0336
    const u32 width = FixedDword(rect + 0x20);                        // 0x5b0338
    *right = S(width + U(*left) - 1u);                                // 0x5b033b .. 0x5b0345
    const u32 height = FixedDword(rect + 0x24);                       // 0x5b0347
    *bottom = S(height + U(*top) - 1u);                               // 0x5b034a .. 0x5b0355
    return static_cast<s32>(reinterpret_cast<std::uintptr_t>(y1));    // 0x5b0351
}

// 0x5b04f0. Marks: 0, 1 not the main part (0x5b0514); 2, 3 the main part finds no road (0x5b0533); 4, 5 another part
// finds none (0x5b056c).
int __cdecl Building50RoadRefresh(int building)
{
    const u32 rec = Rec(U(building));
    const ThreeFn road = Function<ThreeFn>(kRoadAccessTwo);
    const s32 main = Function<OneFn>(kBuildingMain)(building); // 0x5b050a
    s32 found;
    if (main != building) { // 0x5b0514
        Branch(0);
        const u32 previous = U(SignedWord(rec + kPrevious)); // 0x5b0537
        const s32 y = SignedWord(rec + kY);                  // 0x5b053b
        const u32 direction = Byte(Rec(previous) + kDirection); // 0x5b054d
        const s32 x = SignedWord(rec + kX);                  // 0x5b055b
        found = road(x, y, S(direction));                    // 0x5b0562
        if (found == 0) {                                    // 0x5b056c
            Branch(4);
            return found;
        }
        Branch(5);
    }
    else {
        Branch(1);
        const s32 y = SignedWord(rec + kY);           // 0x5b0516
        const s32 x = SignedWord(rec + kX);           // 0x5b051a
        const u32 direction = Byte(rec + kDirection); // 0x5b0520
        found = road(x, y, S(direction));             // 0x5b0529
        if (found == 0) {                             // 0x5b0533
            Branch(2);
            return found;
        }
        Branch(3);
    }
    SetWord(rec + kWord20, 0);            // 0x5b056e
    SetWord(rec + kRoadX, Word(kFoundX)); // 0x5b0574, 0x5b057b
    SetWord(rec + kRoadY, Word(kFoundY)); // 0x5b057f, 0x5b0586
    return found;
}

// 0x5b0590. Marks: 0, 1 not the main part (0x5b05b7); 2, 3 no road on the tile (0x5b05dd).
int __cdecl Building50RoadFlag(int building)
{
    const u32 rec = Rec(U(building));
    s32 eax = Function<OneFn>(kBuildingMain)(building); // 0x5b05ad
    if (eax != building) {                              // 0x5b05b7
        Branch(0);
    }
    else {
        Branch(1);
        const u32 y = U(SignedWord(rec + kRoadY));        // 0x5b05b9
        const u32 start = Dword(kMapStart);               // 0x5b05c3
        eax = SignedWord(rec + kRoadX);                   // 0x5b05cc
        const u32 tile = start + U(eax) + y * 228u;       // 0x5b05bd .. 0x5b05d2
        if ((*AtFixed<volatile u8>(kTerrain + tile * 4) & kRoad) != 0) { // 0x5b05d5, 0x5b05dd
            Branch(3);
            SetWord(rec + kHasRoad, 100); // 0x5b05e4
            return 100;
        }
        Branch(2);
    }
    SetWord(rec + kHasRoad, 0); // 0x5b05ec
    return eax;
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::StatefulBuffers;

namespace {

// Fields of every building (the game's own table address and count: core/reimpl maps them), and the two dwords the
// road search leaves its tile in.
const Region kRefreshWrites[] = {
    {kBuildingTable.address + kWord20, 2, kBuildingTable.size, kBuildingTable.count},
    {kBuildingTable.address + kRoadX, 4, kBuildingTable.size, kBuildingTable.count},
    {kFoundY, 8},
};
const Region kFlagWrites[] = {{kBuildingTable.address + kHasRoad, 2, kBuildingTable.size, kBuildingTable.count}};

const Callee kMainCallees[] = {Ours(kBuildingMain)};
const Callee kRefreshCallees[] = {Ours(kBuildingMain), Ours(kRoadAccessTwo)};

} // namespace

const Replaced kBuilding50TileSpan{"bld50_span", 0x5b02e0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x50, 0xe8, 0x35}, Cdecl(5),
                                   StatefulBuffers(&Building50TileSpan), Calls(kMainCallees), Branches(0)};
const Replaced kBuilding50RoadRefresh{"bld50_road", 0x5b04f0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x57, 0x8d},
                                      Cdecl(1), Stateful(&Building50RoadRefresh, kRefreshWrites),
                                      Calls(kRefreshCallees), Branches(6)};
const Replaced kBuilding50RoadFlag{"bld50_road_flag", 0x5b0590, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x56},
                                   Cdecl(1), Stateful(&Building50RoadFlag, kFlagWrites), Calls(kMainCallees),
                                   Branches(4)};

} // namespace zeus::reimpl
