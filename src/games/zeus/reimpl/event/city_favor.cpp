// The favor of the foreign cities of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly: the step toward the
// middle (0x477270) and the amount by the size of the ring of buildings (0x56fc60).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken) and each distinct target of the jump table one, reads have the original's width, order and number,
// and eax is returned whole as the original leaves it, the caller's own where the original does not touch it. ecx, edx
// and the flags are not reproduced.
#include "games/zeus/reimpl/event/city_favor.h"

#include "core/hook/site.h"
#include "games/zeus/reimpl/bounded_writes.h"
#include "games/zeus/reimpl/city_event_methods.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::EntryRegisters;
using core::reimpl::Function;
using core::site::At;
using core::site::AtFixed;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may turn a write of only the low
// byte into a movzx that loses the high bytes).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

using MethodFn = int(__thiscall *)(void *self);
using MethodOneFn = int(__thiscall *)(void *self, int a);

constexpr DWORD kCities = 0x8fbac0; // 22 foreign cities; the byte +0 is not 0 for one in use
constexpr u32 kCitySize = 0x23c;
constexpr u32 kCityCount = 22;
constexpr DWORD kCitiesEnd = kCities + kCityCount * kCitySize;
static_assert(kCitiesEnd == 0x8febe8, "the end the original compares with");
constexpr u32 kCityState = 0xd4;  // dword, written by 0x42cf10
constexpr u32 kCityFavor = 0x164; // dword, written by 0x42d850 and 0x42ced0

constexpr u32 kUsable = 5;            // the ring object's byte
constexpr DWORD kParts = 0x782f18;    // dword, signed: the ring's size
constexpr DWORD kSizeRows = 0x6429e8; // 7 rows of 5 dwords by the ring's size
constexpr u32 kSizeRowBytes = 20;

} // namespace

// 0x477270. Marks: 0, 1 a city not in use (0x477279); 2, 3 more cities (0x47728e).
int __cdecl CitiesFavorDrift()
{
    u32 eax = EntryRegisters().eax;
    for (u32 city = kCities;;) {
        if (Byte(city) == 0) { // 0x477276, 0x477279
            Branch(0);
        }
        else {
            Branch(1);
            eax = U(Function<MethodFn>(kCityFavorDrift)(Object(city))); // 0x47727d
        }
        city += kCitySize;
        if (city < kCitiesEnd) { // 0x47728e
            Branch(2);
            continue;
        }
        Branch(3);
        return S(eax);
    }
}

// 0x56fc60. The amount is kept from one city to the next: a city whose state is 3 or above 4 gets the one before it
// got, as in the original. The row is read again for every city. Marks: 0, 1 the byte +5 is 0 (0x56fc65); 2, 3 a size
// below 4: no row (0x56fc76); 4, 5 from 0xc (0x56fc7b); 6, 7 from 0x18 (0x56fcb4); 8, 9 from 0x24 (0x56fcc0); 10, 11
// from 0x3c (0x56fccc); 12, 13 from 0x64 (0x56fcd8; 0xc8 has no jump); 14, 15 a city not in use (0x56fc93); 16, 17 a
// state above 4 (0x56fc9f, unsigned); 18, 19, 20 the jump table's targets for the states 0, 1, 4 (0x56fcf6), 2
// (0x56fca8) and 3 (0x56fcfc); 21, 22 state 2 without a row (0x56fcaa); 23, 24 states 0, 1, 4 without one (0x56fcf8);
// 25, 26 more cities (0x56fd10).
int __thiscall TierCityFavor(void *self)
{
    const u32 object = static_cast<u32>(reinterpret_cast<std::uintptr_t>(self));
    const u32 usable = *AtFixed<volatile u8>(object + kUsable); // 0x56fc60 (the caller's pointer: not mapped)
    if (usable == 0) {                                                                        // 0x56fc65
        Branch(0);
        return S(WithAl(EntryRegisters().eax, 0));
    }
    Branch(1);
    u32 eax = Dword(kParts); // 0x56fc6b
    const s32 size = S(eax);
    u32 row = 0;    // edi
    if (size < 4) { // 0x56fc76
        Branch(2);
    }
    else {
        Branch(3);
        if (size >= 0xc) { // 0x56fc7b
            Branch(4);
            if (size >= 0x18) { // 0x56fcb4
                Branch(6);
                if (size >= 0x24) { // 0x56fcc0
                    Branch(8);
                    if (size >= 0x3c) { // 0x56fccc
                        Branch(10);
                        if (size >= 0x64) { // 0x56fcd8
                            Branch(12);
                            eax = size >= 0xc8 ? 6 : 5; // 0x56fce3 .. 0x56fcee
                        }
                        else {
                            Branch(13);
                            eax = 4;
                        }
                    }
                    else {
                        Branch(11);
                        eax = 3;
                    }
                }
                else {
                    Branch(9);
                    eax = 2;
                }
            }
            else {
                Branch(7);
                eax = 1;
            }
        }
        else {
            Branch(5);
            eax = 0;
        }
        row = kSizeRows + eax * kSizeRowBytes; // 0x56fc82
    }
    u32 amount = 0; // ebx
    for (u32 city = kCities;;) {
        if (Byte(city) == 0) { // 0x56fc90, 0x56fc93
            Branch(14);
        }
        else {
            Branch(15);
            const u32 state = U(Function<MethodFn>(kCityRelation)(Object(city))); // 0x56fc97
            if (state > 4) {                                                      // 0x56fc9f
                Branch(16);
            }
            else {
                Branch(17);
                switch (state) { // 0x56fca1
                case 2:          // 0x56fca8
                    Branch(19);
                    if (row == 0) { // 0x56fcaa
                        Branch(21);
                    }
                    else {
                        Branch(22);
                        amount = Dword(row + 4); // 0x56fcac
                    }
                    break;
                case 3: // 0x56fcfc
                    Branch(20);
                    break;
                default: // 0x56fcf6: 0, 1, 4
                    Branch(18);
                    if (row == 0) { // 0x56fcf8
                        Branch(23);
                    }
                    else {
                        Branch(24);
                        amount = Dword(row); // 0x56fcfa
                    }
                    break;
                }
            }
            eax = U(Function<MethodOneFn>(kCityAddFavor)(Object(city), S(amount))); // 0x56fcff
        }
        city += kCitySize;
        if (city < kCitiesEnd) { // 0x56fd10
            Branch(25);
            continue;
        }
        Branch(26);
        return S(eax);
    }
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Thiscall;

namespace {

// Neither writes anything itself; these are what the methods of a city they call write.
const Region kDriftWrites[] = {{kCities + kCityFavor, 4, kCitySize, kCityCount}};
const Region kTierWrites[] = {{kCities + kCityState, 4, kCitySize, kCityCount},
                              {kCities + kCityFavor, 4, kCitySize, kCityCount}};

const Callee kDriftCallees[] = {Ours(kCityFavorDrift)};
const Callee kTierCallees[] = {Ours(kCityRelation), Ours(kCityAddFavor)};

} // namespace

const Replaced kCitiesFavorDrift{"cities_drift", 0x477270, {0x56, 0xbe, 0xc0, 0xba, 0x8f, 0x00, 0x80, 0x3e}, Cdecl(0),
                                 Stateful(&CitiesFavorDrift, kDriftWrites), Calls(kDriftCallees), Branches(4)};
const Replaced kTierCityFavor{"tier_city_favor", 0x56fc60, {0x8a, 0x41, 0x05, 0x84, 0xc0, 0x0f, 0x84, 0xae},
                              Thiscall(0), Stateful(&TierCityFavor, kTierWrites), Calls(kTierCallees), Branches(27)};

} // namespace zeus::reimpl
