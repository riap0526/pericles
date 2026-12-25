// The ring of buildings of type 0xc7 of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly: the walk round it
// (0x56f180) and the check of whether it can be used (0x56f270).
//
// The code follows the original's instructions: every conditional jump has a mark on each side that can be reached
// (the first of the two where the jump is taken), reads and writes have the original's width, order and number, and
// eax is returned whole as the original leaves it. A building's record is counted from where the building table is
// now; the grids and the table of directions do not move and are indexed by values of the game's state, so they are
// read at their own place (core/hook/site.h AtFixed). ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/building/circuit.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_shared_helpers.h"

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
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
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
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the compiler
// knows nothing about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write
// of only the low byte into a movzx that loses the high bytes).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

using TwoFn = int(__cdecl *)(int a, int b);
using MethodFn = int(__thiscall *)(void *self);

u32 Rec(u32 building)
{
    return building * kBuildingTable.size + kBuildingTable;
}

// The building's fields.
constexpr u32 kTile = 0x0c;      // dword: its tile's offset in the grids
constexpr u32 kType = 0x10;      // word
constexpr u32 kDirection = 0x12; // word, signed: which of the ring's parts it is (the mode of 0x56f0d0)
constexpr u32 kRoadX = 0x26;     // word, signed
constexpr u32 kRoadY = 0x28;     // word, signed
constexpr u32 kValue74 = 0x74;   // word, signed

// The object's bytes.
constexpr u32 kWrongLength = 4;
constexpr u32 kUsable = 5;
constexpr u32 kWalked = 6;

constexpr DWORD kCircuitObject = 0xff80d0;
constexpr DWORD kParts = 0x782f18;            // dword, signed: the number of parts asked for (the ring's size)
constexpr DWORD kFirstPart = 0xfe93c8;        // dword: the ring's first building
constexpr DWORD kHighestBuilding = 0x91ebf8;  // dword, signed
constexpr DWORD kBuildingGrid = 0xd26e98;     // word a tile, signed: the building on it
constexpr DWORD kTerrain = 0xcce128;          // dword a tile
constexpr DWORD kMapStart = 0xda2f80;         // dword: the offset of the map's first tile
constexpr DWORD kDirectionTiles = 0x5e48e0;   // dword a direction: the next tile (four of them a part)
constexpr DWORD kSizeRows = 0x6429e8;         // 7 rows of 5 dwords by the ring's size
constexpr u32 kSizeRowBytes = 20;
constexpr u32 kRowMost = 0x10;                // dword of a row, signed
constexpr DWORD kKeptByte = 0xfe6a5c;         // signed byte (in the saved game)
constexpr u32 kPartType = 0xc7;
constexpr u8 kRoad = 0x40;

} // namespace

// 0x56f180. The steps are compared with [0x91ebf8] before each one, so there are [0x91ebf8] + 1 of them (none below
// 0); neither the direction nor the building number read from the grid is checked. Marks: 0, 1 the steps used up
// (0x56f1da); 2, 3 no building there (0x56f1f7); 4, 5 not of type 0xc7 (0x56f211); 6, 7 not the building's own tile
// (0x56f21b); 8, 9 the first part again (0x56f22a).
int __thiscall CircuitWalk(void *self)
{
    const u32 object = Address(self);
    const TwoFn next = Function<TwoFn>(kModeValue56f0d0);
    const u32 parts = Dword(kParts);                           // 0x56f183
    SetByte(object + kWrongLength, 0);                         // 0x56f190
    const u32 first = Dword(kFirstPart);                       // 0x56f193
    u32 count = 0;                                             // [esp + 0x14]
    u32 steps = 0;                                             // [esp + 0x10]
    u32 direction = U(next(-1, SignedWord(Rec(first) + kDirection))); // 0x56f1b6, 0x56f1c0: eax
    u32 tile = Dword(Rec(first) + kTile);                      // 0x56f1c5
    for (;;) {
        if (S(steps) > S(Dword(kHighestBuilding))) { // 0x56f1d2 .. 0x56f1da
            Branch(0);
            return S(WithAl(direction, 0)); // 0x56f242
        }
        Branch(1);
        const u32 at = tile + *AtFixed<volatile u32>(kDirectionTiles + direction * 4) * 4; // 0x56f1dc, 0x56f1ea
        ++steps;                                                                            // 0x56f1e5
        const u32 building = U(static_cast<s16>(*AtFixed<volatile u16>(kBuildingGrid + at * 2))); // 0x56f1ed
        if (building == 0) { // 0x56f1f7
            Branch(2);
            continue;
        }
        Branch(3);
        const u32 rec = Rec(building);
        if (Word(rec + kType) != kPartType) { // 0x56f208, 0x56f211
            Branch(4);
            continue;
        }
        Branch(5);
        const u32 own = Dword(rec + kTile); // 0x56f213
        if (own != at) {                    // 0x56f21b
            Branch(6);
            continue;
        }
        Branch(7);
        ++count;    // 0x56f221
        tile = own; // 0x56f228
        if (building == first) { // 0x56f222, 0x56f22a
            Branch(8);
            SetByte(object + kWrongLength, count != parts ? 1 : 0); // 0x56f255 .. 0x56f25d
            return S(WithAl(count, 1));                             // 0x56f260
        }
        Branch(9);
        direction = U(next(S(direction), SignedWord(rec + kDirection))); // 0x56f22c .. 0x56f235
    }
}

// 0x56f270. The division by 100 is the original's product with 0x51eb851f, shifted by 5 with its sign bit added:
// C's division toward 0. Marks: 0, 1 a size below 4: no row (0x56f27c); 2, 3 from 0xc (0x56f285); 4, 5 from 0x18
// (0x56f2d2); 6, 7 from 0x24 (0x56f2de); 8, 9 from 0x3c (0x56f2ea); 10, 11 from 0x64 (0x56f2f6; 0xc8 has no jump); 12,
// 13 the kept byte not below 0 (0x56f29a); 14, 15 no row (0x56f2a5); 16, 17 the byte not above the row's number
// (0x56f2af); 18, 19 the walk came back (0x56f2c7); 20, 21 the right number of parts (0x56f31f); 22, 23 a road at the
// first part (0x56f36c); 24 a row (0x56f37b); 25, 26 +0x74 / 100 reaches the row's number (0x56f39a). The other side
// of 0x56f37b (no row) has no mark: there the walk came back with [0x782f18] parts, fewer than 4, and none is that
// short. 0x56f0d0 only answers 0, 2, 4 or 6 here (-1 first, then its own answers), so each part lies -228, 1, 228 or
// -1 (times 4) from the one before it, and back at the first these add up to 0: one or three of them never do, and
// two only when they are opposite, but 0x56f0d0 never answers with the direction opposite to the one it is given.
int __thiscall CircuitCheck(void *self)
{
    const u32 object = Address(self);
    const s32 size = S(Dword(kParts)); // 0x56f270
    u32 row = 0;                       // esi
    if (size < 4) {                    // 0x56f27c
        Branch(0);
    }
    else {
        Branch(1);
        u32 tier = 0;
        if (size >= 0xc) { // 0x56f285
            Branch(2);
            if (size >= 0x18) { // 0x56f2d2
                Branch(4);
                if (size >= 0x24) { // 0x56f2de
                    Branch(6);
                    if (size >= 0x3c) { // 0x56f2ea
                        Branch(8);
                        if (size >= 0x64) { // 0x56f2f6
                            Branch(10);
                            tier = size >= 0xc8 ? 6 : 5; // 0x56f301 .. 0x56f30c
                        }
                        else {
                            Branch(11);
                            tier = 4;
                        }
                    }
                    else {
                        Branch(9);
                        tier = 3;
                    }
                }
                else {
                    Branch(7);
                    tier = 2;
                }
            }
            else {
                Branch(5);
                tier = 1;
            }
        }
        else {
            Branch(3);
        }
        row = kSizeRows + tier * kSizeRowBytes; // 0x56f28c
    }
    u8 kept = Byte(kKeptByte);          // 0x56f293
    if (static_cast<s8>(kept) >= 0) {   // 0x56f29a
        Branch(12);
    }
    else {
        Branch(13);
        kept = 0;
        SetByte(kKeptByte, 0); // 0x56f29e
    }
    if (row == 0) { // 0x56f2a5
        Branch(14);
    }
    else {
        Branch(15);
        const u32 most = Dword(row + kRowMost);   // 0x56f2a7
        if (static_cast<s8>(kept) <= S(most)) {   // 0x56f2af
            Branch(16);
        }
        else {
            Branch(17);
            SetByte(kKeptByte, static_cast<u8>(most)); // 0x56f2b1
        }
    }
    SetByte(object + kUsable, 1);                                       // 0x56f2b9
    const u32 walked = U(Function<MethodFn>(kCircuitWalk)(self));       // 0x56f2bd
    SetByte(object + kWalked, static_cast<u8>(walked));                 // 0x56f2c4
    if ((walked & 0xffu) == 0) {                                        // 0x56f2c7
        Branch(19);
        SetByte(object + kUsable, 0); // 0x56f2c9
        return S(walked);
    }
    Branch(18);
    if (Byte(object + kWrongLength) != 0) { // 0x56f31a .. 0x56f31f
        Branch(21);
        SetByte(object + kUsable, 0);  // 0x56f321
        return S(WithAl(walked, 0));   // 0x56f326
    }
    Branch(20);
    const u32 first = Dword(kFirstPart); // 0x56f32a
    const u32 start = Dword(kMapStart);  // 0x56f331
    const u32 offset = first * kBuildingTable.size; // 0x56f337 .. 0x56f343: eax
    const u32 rec = offset + kBuildingTable;
    const u32 y = U(SignedWord(rec + kRoadY));      // 0x56f346
    const u32 x = U(SignedWord(rec + kRoadX));      // 0x56f353
    const u32 tile = start + x + y * 228u;          // 0x56f34d .. 0x56f35f
    if ((*AtFixed<volatile u8>(kTerrain + tile * 4) & kRoad) == 0) { // 0x56f364, 0x56f36c
        Branch(23);
        SetByte(object + kUsable, 0); // 0x56f36e
        return S(WithAl(offset, 0));  // 0x56f373
    }
    Branch(22);
    s32 most = 0;
    if (row != 0) { // 0x56f37b
        Branch(24);
        most = S(Dword(row + kRowMost)); // 0x56f37d
    }
    if (SignedWord(rec + kValue74) / 100 >= most) { // 0x56f380 .. 0x56f39a
        Branch(25);
        return 1; // 0x56f3a6: the rest of eax is 0 (the shifted sign bit was bit 0)
    }
    Branch(26);
    SetByte(object + kUsable, 0); // 0x56f39c
    return 0;                     // 0x56f3a1
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

const Region kWalkWrites[] = {{kCircuitObject + kWrongLength, 1}};
const Region kCheckWrites[] = {{kKeptByte, 1}, {kCircuitObject + kWrongLength, 3}};

const Callee kWalkCallees[] = {Ours(kModeValue56f0d0)};
const Callee kCheckCallees[] = {Ours(kCircuitWalk)};

} // namespace

const Replaced kCircuitWalk{"circuit_walk", 0x56f180, {0x83, 0xec, 0x10, 0xa1, 0x18, 0x2f, 0x78, 0x00}, Thiscall(0),
                            Stateful(&CircuitWalk, kWalkWrites), Calls(kWalkCallees), Branches(10)};
const Replaced kCircuitCheck{"circuit_check", 0x56f270, {0xa1, 0x18, 0x2f, 0x78, 0x00, 0x56, 0x57, 0x83}, Thiscall(0),
                             Stateful(&CircuitCheck, kCheckWrites), Calls(kCheckCallees), Branches(27)};

} // namespace zeus::reimpl
