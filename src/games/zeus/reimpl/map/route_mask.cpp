// Who can walk on each tile of the map, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x5876f0, 0x587b30).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. The tile is
// not checked against the grids, as in the original, and the grids do not move, so they are reached at the address
// itself (core/hook/site.h AtFixed), as is what a pointer of the game leads to. ecx, edx and the flags are not
// reproduced.
#include "games/zeus/reimpl/map/route_mask.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/adventure_queries.h"
#include "games/zeus/reimpl/building/model_queries.h"
#include "games/zeus/reimpl/map/enemy_routes.h"
#include "games/zeus/reimpl/route_reach.h"
#include "games/zeus/reimpl/routing_path.h"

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

u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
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

// At an address that is never moved.
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
void SetFixedByte(u32 address, u32 v)
{
    *AtFixed<volatile u8>(address) = static_cast<u8>(v);
}
void SetFixedWord(u32 address, u32 v)
{
    *AtFixed<volatile u16>(address) = static_cast<u16>(v);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetFixedDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}

constexpr u32 kMaskTiles = 0xcb10; // 228 rows of 228 tiles
constexpr u32 kMaskRow = 0xe4;

constexpr DWORD kMaskBuildingGrid = 0xd26e98; // word a tile, signed: the building on it
constexpr DWORD kMaskGrowthGrid = 0xc1c648;   // byte a tile; 0xff counts as nothing there
constexpr DWORD kMaskEdgeGrid = 0xd404b8;     // byte a tile
constexpr DWORD kMaskFlagsGrid = 0xd00d68;    // byte a tile
constexpr DWORD kMaskImageGrid = 0xd4cfc8;    // dword a tile: the image drawn there
constexpr DWORD kMaskTileObjects = 0x666930;  // dword a tile: a pointer to its small object, or 0
constexpr DWORD kMaskRepairs = 0x10df2dc;     // dword: one more at each repair

// The loaded image packs' record of pack 5: where its groups are (8 bytes each, +4 the group's first image) and how
// many. An image's number is the pack's shifted left by 14 and its place in the pack.
constexpr DWORD kPackGroups = 0x12ef940, kPackGroupCount = 0x12fc574;
constexpr u32 kPackImages = 0x14000;

constexpr DWORD kMaskMapWide = 0xda2f78, kMaskMapHigh = 0xda2f7c; // dwords
constexpr u32 kMaskBldType = 0x10;                                // word, signed
constexpr u32 kMaskModels = 0xfe5100;                             // the object of two of the methods
constexpr u32 kMaskTracks = 0xff80d0;                             // and of the third, which does not read it

using FiveFn = int(__cdecl *)(int a, int b, int c, int d, int e);
using SelfOneFn = int(__thiscall *)(void *self, int a);
using SelfTwoFn = int(__thiscall *)(void *self, int a, int b);
void *Object(u32 address) // an object of the game as a method's this
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

u32 TypeAt(s32 building) // where the building's type is now
{
    return kBuildingTable + U(building) * kBuildingTable.size + kMaskBldType;
}
void AddLow(u32 tile, u32 bits) // to the low byte of the tile's word
{
    const u32 at = tile * 2u + kRoutingBits;
    SetFixedByte(at, FixedByte(at) | bits);
}
void AddHigh(u32 tile, u32 bits) // to its high byte
{
    const u32 at = tile * 2u + kRoutingBits + 1u;
    SetFixedByte(at, FixedByte(at) | bits);
}

// 0x587850 .. 0x587872 and 0x587932 .. 0x587951, then 0x587958 for both: the rest of a repair, once it is known which
// group's entry gives the image. One of eight images by the tile's random byte.
void RepairImage(u32 tile, u32 entry)
{
    const u32 first = FixedDword(entry + 4u) + kPackImages;
    const u32 image = (FixedByte(tile + kRandomGrid) & 7u) + first;
    SetFixedByte(tile + kMaskEdgeGrid, 0x40);
    SetFixedDword(tile * 4u + kMaskImageGrid, image);
    const u32 flags = FixedByte(tile + kMaskFlagsGrid);
    const u32 repairs = Dword(kMaskRepairs);
    SetFixedByte(tile + kMaskFlagsGrid, flags & 0xf0u);
    SetDword(kMaskRepairs, repairs + 1u);
}

// 0x587890 .. 0x5878a3: a building of the type 0xc7, whose tiles are not all open: only the ones its list names.
void TrackTile(u32 tile, s32 building)
{
    const int listed = core::reimpl::Function<SelfTwoFn>(kTrackTileListed)(Object(kMaskTracks), S(tile), building);
    if ((U(listed) & 0xffu) == 0) { // 0x58789d
        Branch(32);
        AddLow(tile, 2);
        return;
    }
    Branch(33);
    AddHigh(tile, 2);
}

// 0x58780c .. 0x5878ab: a tile with a road.
void RoadTile(u32 tile, u32 terrain, u32 kinds)
{
    AddLow(tile, 4);
    if ((kinds & 0x8008u) == 0) { // 0x587823
        Branch(24);
        return;
    }
    Branch(25);
    const s32 building = static_cast<s16>(*AtFixed<volatile u16>(tile * 2u + kMaskBuildingGrid)); // 0x587829
    if (building != 0) {                                                                          // 0x587833
        Branch(26);
        if (Word(TypeAt(building)) != 0xc7) { // 0x587889
            Branch(30);
            return;
        }
        Branch(31);
        TrackTile(tile, building);
        return;
    }
    Branch(27);
    // A building that is not there. Only the bit 8 goes: with 0x8000 as well (or alone) the tile still says so, and is
    // repaired again the next time. Its bits stay as they are.
    SetFixedDword(tile * 4u + kTerrainGrid, terrain & ~8u); // 0x587837
    const s32 groups = S(Dword(kPackGroupCount));
    const u32 list = Dword(kPackGroups);
    if (groups < 9) { // 0x58784b (the entry 9 is asked for when there are 9, one too few)
        Branch(28);
        RepairImage(tile, list);
        return;
    }
    Branch(29);
    RepairImage(tile, list + 0x48u);
}

// 0x58790b .. 0x587a43: a tile with a building and no road.
void BuildingTile(u32 tile, u32 terrain)
{
    const s32 building = static_cast<s16>(*AtFixed<volatile u16>(tile * 2u + kMaskBuildingGrid)); // 0x58790b
    if (building == 0) {                                                                          // 0x587915
        Branch(49);
        SetFixedDword(tile * 4u + kTerrainGrid, terrain & ~8u); // 0x587919, as in RoadTile
        const s32 groups = S(Dword(kPackGroupCount));
        const u32 list = Dword(kPackGroups);
        if (groups < 9) { // 0x58792d
            Branch(50);
            RepairImage(tile, list);
            return;
        }
        Branch(51);
        RepairImage(tile, list + 0x48u);
        return;
    }
    Branch(48);
    const u32 typeAt = TypeAt(building);
    const u32 type = Word(typeAt); // 0x587988
    if (type == 0x7b) {            // 0x587994
        Branch(53);
        AddLow(tile, 4);
        return;
    }
    Branch(52);
    if (type == 0xa4) { // 0x5879a7
        Branch(55);
        AddLow(tile, 0x20);
        return;
    }
    Branch(54);
    if (type == 0x24) { // 0x5879ba
        Branch(56);
        AddLow(tile, 0x10);
        return;
    }
    Branch(57);
    if (type == 0x23) { // 0x5879c4
        Branch(58);
        AddLow(tile, 0x10);
        return;
    }
    Branch(59);
    if (type == 0xd9) { // 0x5879ce
        Branch(60);
        AddLow(tile, 0x10);
        return;
    }
    Branch(61);
    if (type == 0x76) { // 0x5879d8
        Branch(62);
        AddLow(tile, 0x10);
        return;
    }
    Branch(63);
    if (type == 0x7e) { // 0x5879e2
        Branch(64);
        AddLow(tile, 0x10);
        return;
    }
    Branch(65);
    if (type == 0x86) { // 0x5879ec
        Branch(67);
        AddLow(tile, 0x40);
        return;
    }
    Branch(66);
    const s32 kind = static_cast<s16>(type);
    bool monument = true; // a sanctuary's or a pyramid's part
    if ((U(core::site::Function<SelfOneFn>(kTypeIsSanctuarySite)(Object(kMaskModels), kind)) & 0xffu) != 0) { // 0x587a0b
        Branch(68);
    }
    else {
        Branch(69);
        if (kind < 0x64) { // 0x587a10
            Branch(70);
            monument = false;
        }
        else {
            Branch(71);
            if (kind > 0x72) { // 0x587a15
                Branch(72);
                monument = false;
            }
            else {
                Branch(73);
            }
        }
    }
    if (monument) {
        if ((U(core::site::Function<SelfOneFn>(kModelSays9cSite)(Object(kMaskModels), building)) & 0xffu) == 0) { // 0x587a24
            Branch(74);
            AddLow(tile, 2);
            return;
        }
        Branch(75);
        AddLow(tile, 0x20);
        return;
    }
    if (Word(typeAt) != 0xc7) { // 0x587a3c
        Branch(76);
        AddLow(tile, 2);
        return;
    }
    Branch(77);
    TrackTile(tile, building);
}

// 0x587a5a .. 0x587aad: a tile whose small object has 0 at +0x18, by which image of a group it shows.
void ObjectTile(u32 tile)
{
    u32 entry;
    if (S(Dword(kPackGroupCount)) < 0x11) { // 0x587a61 (the entry 17 is asked for when there are 17, one too few)
        Branch(82);
        entry = Dword(kPackGroups);
    }
    else {
        Branch(83);
        entry = Dword(kPackGroups) + 0x88u;
    }
    const u32 first = FixedDword(entry + 4u) + kPackImages; // 0x587a76
    const s32 place = S(FixedDword(tile * 4u + kMaskImageGrid) - first);
    if (place < 0) { // 0x587a88
        Branch(84);
    }
    else {
        Branch(85);
        if (place >= 6) { // 0x587a8d
            Branch(86);
        }
        else {
            Branch(87);
            AddLow(tile, 0x10);
            return;
        }
    }
    if (place == 0xa) { // 0x587a9c
        Branch(88);
        AddLow(tile, 1);
        return;
    }
    Branch(89);
    if (place == 6) { // 0x587aa1
        Branch(90);
        AddLow(tile, 1);
        return;
    }
    Branch(91);
    if (place == 0xc) { // 0x587aa6
        Branch(92);
        AddLow(tile, 1);
        return;
    }
    Branch(93);
    if (place != 8) { // 0x587aab
        Branch(94);
        AddLow(tile, 2);
        return;
    }
    Branch(95);
    AddLow(tile, 1);
}

// 0x587ab7 .. 0x587af3: a tile with nothing of the above, by the rest of its terrain.
void OpenTile(u32 tile, u32 kinds)
{
    if ((kinds & 0x10000u) == 0) { // 0x587abd
        Branch(96);
    }
    else {
        Branch(97);
        // 0x587ac2 never jumps: with the bit 4 as well the tile has left at 0x5877dc.
        if ((kinds & 4u) == 0) {
            Branch(108);
            AddLow(tile, 0x10);
            return;
        }
    }
    if ((kinds & 0x10061001u) == 0) { // 0x587ad4 (the bit 0x10000000 is not in kinds)
        Branch(98);
    }
    else {
        Branch(99);
        if ((kinds & 4u) != 0) { // 0x587ad9
            Branch(100);
        }
        else {
            Branch(101);
            AddLow(tile, 0x10);
            return;
        }
    }
    if (kinds != 0) { // 0x587ae7
        Branch(102);
        AddLow(tile, 2);
        return;
    }
    Branch(103);
    AddLow(tile, 0x10);
}

// 0x5877b9 .. 0x587af3: one tile's bits. The first rule that holds ends it.
void MaskTile(u32 tile)
{
    const u32 terrain = FixedDword(tile * 4u + kTerrainGrid); // 0x5877b9
    if ((terrain & 0x80000u) != 0) {                          // 0x5877c8
        Branch(12);
        AddLow(tile, 2);
        return;
    }
    Branch(13);
    if ((terrain & 0x10004u) == 0x10004u) { // 0x5877dc
        Branch(14);
        AddLow(tile, 2);
        return;
    }
    Branch(15);
    const u32 kinds = terrain & 0x2dffd66fu; // 0x5877e4
    if ((terrain & 0x400u) == 0) {           // 0x5877f0
        Branch(16);
    }
    else {
        Branch(17);
        if ((terrain & 0x40u) == 0) { // 0x5877f4
            Branch(18);
        }
        else {
            Branch(19);
            if ((terrain & 0x800000u) != 0) { // 0x5877fb
                Branch(20);
            }
            else {
                Branch(21);
                SetFixedWord(tile * 2u + kRoutingBits, 0x100); // set, not added
                return;
            }
        }
    }
    if ((kinds & 0x40u) != 0) { // 0x58780f
        Branch(23);
        RoadTile(tile, terrain, kinds);
        return;
    }
    Branch(22);
    if ((terrain & 0x400u) != 0) { // 0x5878b2
        Branch(34);
        AddLow(tile, 0x10);
        return;
    }
    Branch(35);
    if ((terrain & 0x20u) != 0) { // 0x5878ba
        Branch(36);
        AddLow(tile, 0x10);
        return;
    }
    Branch(37);
    if ((terrain & 0x200u) != 0) { // 0x5878c3
        Branch(38);
        AddLow(tile, 2);
        return;
    }
    Branch(39);
    if ((terrain & 0x20000u) == 0) { // 0x5878ce
        Branch(40);
    }
    else {
        Branch(41);
        if (FixedByte(tile + kMaskGrowthGrid) == 0xff) { // 0x5878dc
            Branch(42);
        }
        else {
            Branch(43);
            AddLow(tile, 0x80);
            return;
        }
    }
    if ((terrain & 0x10000000u) != 0) { // 0x5878f0
        Branch(45);
        AddLow(tile, 0x20);
        return;
    }
    Branch(44);
    if ((kinds & 0x8008u) != 0) { // 0x587905
        Branch(47);
        BuildingTile(tile, terrain);
        return;
    }
    Branch(46);
    const u32 object = FixedDword(tile * 4u + kMaskTileObjects); // 0x587a48
    if (object == 0) {                                           // 0x587a51
        Branch(78);
    }
    else {
        Branch(79);
        if (FixedByte(object + 0x18u) != 0) { // 0x587a58
            Branch(80);
        }
        else {
            Branch(81);
            ObjectTile(tile);
            return;
        }
    }
    OpenTile(tile, kinds);
}

} // namespace

// 0x5876f0. Marks: 0 .. 7 the rectangle's four sides kept in the map (0x5876f9, 0x587709, 0x587719, 0x58772c; the even
// one where they were in it); 8, 9 no row (0x587760); 10, 11 no tile in the row (0x587772); 12 .. 23 the tile's first
// rules (0x5877c8, 0x5877dc, 0x5877f0, 0x5877f4, 0x5877fb, 0x58780f); 24 .. 31 a road's (0x587823, 0x587833, 0x58784b,
// 0x587889); 32, 33 the building's list of tiles (0x58789d, for a road and without); 34 .. 47 the rules after a road's
// (0x5878b2, 0x5878ba, 0x5878c3, 0x5878ce, 0x5878dc, 0x5878f0, 0x587905); 48 .. 51 a building that is not there
// (0x587915, 0x58792d); 52 .. 67 its type (0x587994, 0x5879a7, 0x5879ba, 0x5879c4, 0x5879ce, 0x5879d8, 0x5879e2,
// 0x5879ec); 68 .. 77 a monument (0x587a0b, 0x587a10, 0x587a15, 0x587a24, 0x587a3c); 78 .. 95 the tile's object and
// image (0x587a51, 0x587a58, 0x587a61, 0x587a88, 0x587a8d, 0x587a9c, 0x587aa1, 0x587aa6, 0x587aab); 96 .. 103 the rest
// (0x587abd, 0x587ad4, 0x587ad9, 0x587ae7); 104, 105 more tiles in the row (0x587b05); 106, 107 more rows (0x587b1e);
// 108 the one side of 0x587ac2 there is (it never jumps). A mark is the even one where the jump is taken.
int __cdecl RouteMaskUpdate(int x1, int y1, int x2, int y2, int)
{
    s32 left = x1, top = y1, right = x2, bottom = y2;
    if (left >= 0) { // 0x5876f9
        Branch(0);
    }
    else {
        Branch(1);
        left = 0;
    }
    if (top >= 0) { // 0x587709
        Branch(2);
    }
    else {
        Branch(3);
        top = 0;
    }
    const u32 width = Dword(kMaskMapWide); // 0x58770d
    if (right < S(width)) {                // 0x587719
        Branch(4);
    }
    else {
        Branch(5);
        right = S(width - 1u);
    }
    const u32 height = Dword(kMaskMapHigh); // 0x587724
    if (bottom < S(height)) {               // 0x58772c
        Branch(6);
    }
    else {
        Branch(7);
        bottom = S(height - 1u);
    }
    u32 tile = Dword(kMapStartOffset) + U(top) * kMaskRow + U(left); // 0x587746
    const u32 rest = U(left) - U(right) + kMaskRow - 1u;             // 0x58774f: from past a row's end to the next one
    if (top > bottom) {                                              // 0x587760
        Branch(8);
        return top;
    }
    Branch(9);
    for (u32 rows = U(bottom) - U(top) + 1u;;) {
        if (left > right) { // 0x587772
            Branch(10);
        }
        else {
            Branch(11);
            for (u32 tiles = U(right) - U(left) + 1u;;) {
                MaskTile(tile);
                ++tile;
                if (--tiles != 0) { // 0x587b05
                    Branch(104);
                    continue;
                }
                Branch(105);
                break;
            }
        }
        tile += rest;      // 0x587b17
        if (--rows != 0) { // 0x587b1e
            Branch(106);
            continue;
        }
        Branch(107);
        return 0; // the counter's
    }
}

// 0x587b30. No jump. Its return is 0x5876f0's.
int __cdecl RouteMaskRebuild()
{
    for (u32 i = 0; i < kMaskTiles * 2u; i += 4) { // 0x587b3d: all of it cleared
        SetFixedDword(kRoutingBits + i, 0);
    }
    const u32 height = Dword(kMaskMapHigh); // 0x587b3f
    const u32 width = Dword(kMaskMapWide);  // 0x587b44
    return core::reimpl::Function<FiveFn>(kRouteMaskUpdate)(0, 0, S(width - 1u), S(height - 1u), 1); // 0x587b54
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

constexpr Region kMasks{kRoutingBits, kMaskTiles * 2};
// What a repair writes: any tile's terrain, image and two bytes, and the count.
constexpr Region kRepairTerrain{kTerrainGrid, kMaskTiles * 4};
constexpr Region kRepairImages{kMaskImageGrid, kMaskTiles * 4};
constexpr Region kRepairEdges{kMaskEdgeGrid, kMaskTiles};
constexpr Region kRepairFlags{kMaskFlagsGrid, kMaskTiles};
constexpr Region kRepairCount{kMaskRepairs, 4};
// 0x546530 looks up the part's model (0x53c200), which notes the building in the model's object, +4 (16 bytes each,
// 170 of them; set anew before every use).
constexpr Region kModelBuilding{0xfe4638 + 4, 4, 16, 170};

const Region kRouteMaskWrites[] = {kMasks,       kRepairTerrain, kRepairImages, kRepairEdges,
                                   kRepairFlags, kRepairCount,   kModelBuilding};

const Callee kMaskUpdateCallees[] = {Ours(kTrackTileListed), Twice(kTypeIsSanctuarySite), Twice(kModelSays9cSite)};
const Callee kMaskRebuildCallees[] = {Ours(kRouteMaskUpdate)};

} // namespace

const Replaced kRouteMaskUpdate{"route_mask", 0x5876f0, {0x8b, 0x44, 0x24, 0x04, 0x83, 0xec, 0x10, 0x85}, Cdecl(5),
                                Stateful(&RouteMaskUpdate, kRouteMaskWrites), Calls(kMaskUpdateCallees), Branches(109)};
const Replaced kRouteMaskRebuild{"route_mask_all", 0x587b30, {0x57, 0xb9, 0x88, 0x65, 0x00, 0x00, 0x33, 0xc0}, Cdecl(0),
                                 Stateful(&RouteMaskRebuild, kRouteMaskWrites), Calls(kMaskRebuildCallees), Branches(0)};

} // namespace zeus::reimpl
