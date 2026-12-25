// The houses' totals of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57):
// the mood, the room, the culture points and one step of a building's own counter, written from its disassembly.
//
// Every conditional jump of the original has a branch mark on each of its sides here, and each distinct target of a
// jump table one mark; the comment at each mark gives the original's address. Reads and writes have the original's
// width, order and number; the arithmetic is kept in 32 bits. A building's fields are counted from where the building
// table is now. eax is returned whole, as the original leaves it; ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/building/house_totals.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure_errands.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/house_day_jobs.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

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
void SetByte(u32 address, u8 v)
{
    *At<volatile u8>(address) = v;
}
void SetWord(u32 address, u16 v)
{
    *At<volatile u16>(address) = v;
}
void SetDword(u32 address, u32 v)
{
    *At<volatile u32>(address) = v;
}
void AddByte(u32 address, u8 v) // add byte ptr
{
    SetByte(address, static_cast<u8>(Byte(address) + v));
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
// Halved toward 0, as C divides.
constexpr s32 HalfTowardZero(s32 v)
{
    return S(U(v) + (U(v) >> 31)) >> 1;
}
// The low byte of eax replaced, as the original leaves it. The byte goes through a register the compiler knows
// nothing about, so that the result is one 32-bit "or" (a write of only the low byte is what clang's x86 pass
// fixup-byte-word-insts may turn into a movzx that loses the high bytes).
inline u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

using TwoFn = int(__cdecl *)(int a, int b);
using OneFn = int(__cdecl *)(int a);
using NoneFn = int(__cdecl *)();
using SanctuaryFn = int(__thiscall *)(void *god);

constexpr DWORD kHighestBuilding = 0x91ebf8; // dword, signed: the last building's number
constexpr DWORD kHouseCount = 0x91ec7c;      // dword, signed: how many houses the list 0x91f5b8 has
constexpr DWORD kHouseCursor = 0x91ec80;     // dword: the place in the list the walk is at
constexpr DWORD kMoodBase = 0xfe6a68;        // dword, signed: 40 less this, halved, goes into every mood
constexpr DWORD kPopulationNow = 0xfe6a7c;   // dword, signed: the population
constexpr DWORD kHousesHold = 0xfe6a8c;      // dword: the people all houses hold
constexpr DWORD kHousesRoom = 0xfe6a90;      // dword: the room left in all houses
constexpr DWORD kMoodAlways = 0xfeb0db;      // byte: not 0 when a small city's mood counts too
constexpr DWORD kPopulationTop = 0xfeb0ec;   // dword: the highest population (population_add writes it)
constexpr DWORD kExtraCultureA = 0xfeaed0;   // word: not 0, and the next one above 0: 10 culture points more
constexpr DWORD kExtraCultureB = 0xfeaed2;   // word, signed
constexpr DWORD kMoodSanctuaryGod = 0xef5fe0; // the god record whose sanctuary 0x4e9440 is asked about

// The building's fields.
constexpr DWORD kState = 0x00;      // byte: 1 in use
constexpr DWORD kHouseSize = 0x05;  // byte: not 0 for a house
constexpr DWORD kType = 0x10;       // word, signed
constexpr DWORD kLevel = 0x12;      // word, signed: the house's level
constexpr DWORD kPeople = 0x1c;     // word, signed
constexpr DWORD kRoom = 0x1e;       // word: the room left
constexpr DWORD kEntry = 0x20;      // word, signed: above 0 for a house people can reach
constexpr DWORD kPeopleTop = 0x22;  // word, signed: the most people so far
constexpr DWORD kVisitA = 0x6c;     // bytes: the four visits that give culture points
constexpr DWORD kVisitB = 0x6d;
constexpr DWORD kVisitC = 0x6f;
constexpr DWORD kVisitD = 0x71;
constexpr DWORD kVisitE = 0x78;     // byte: the one that sets +0x81
constexpr DWORD kCared = 0x7f;      // byte: not 0 for a round that counts as a good one
constexpr DWORD kCulture = 0x80;    // byte
constexpr DWORD kVisitedE = 0x81;   // byte
constexpr DWORD kFull = 0x85;       // byte: not 0 for a house that holds only the people it has
constexpr DWORD kBadRounds = 0xcc;  // byte: 0 .. 3
constexpr DWORD kCounter = 0xdb;    // byte
constexpr DWORD kMood = 0xf4;       // dword, signed

// The columns of house_model_value used here.
constexpr int kMoodColumn = 0x0e, kMoodLeastColumn = 0x0f, kCapacityColumn = 0x11;
constexpr s32 kSmallCity = 0x15e;

} // namespace

// 0x566f20. The score left when no house counted is the 0 it starts with. Marks: 0, 1 no buildings (0x566f4c); 2, 3
// not in use (0x566f5f); 4, 5 no house (0x566f6d); 6, 7 people in it (0x566f7b); 8, 9 a type below 9 (0x566f92); 10,
// 11 up to 0xe (0x566f97); 12, 13 350 people or more (0x566fa3); 14, 15 0xfeb0db is 0 (0x566fac); 16, 17 no sanctuary
// (0x566fba); 18, 19 not below the level's least mood (0x566ff1); 20, 21 100 or less (0x56700a); 22, 23 +0x7f is 0
// (0x567017); 24, 25 3 bad rounds or fewer (0x567030); 26, 27 fewer than 3 (0x56703b); 28, 29 more buildings
// (0x567066); 30, 31 no house counted (0x56706e); 32, 33 the remainder half or less (0x567092); 34, 35 the sum not
// below 0 (0x567096); 36, 37 the average not below 0 (0x56709f); 38, 39 350 people or more (0x5670ab); 40, 41 0xfeb0db
// not 0 (0x5670b4).
int __cdecl HousesMoodChange()
{
    const TwoFn value = core::site::Function<TwoFn>(kHouseModelValueSite);
    const s32 base = HalfTowardZero(S(0x28u - Dword(kMoodBase))); // edi: 0x566f24 .. 0x566f44
    u32 sum = 0;                                                  // [esp + 0x10]
    s32 houses = 0;                                               // ebx
    if (S(Dword(kHighestBuilding)) < 1) {                         // 0x566f4c
        Branch(0);
        return 0;
    }
    Branch(1);
    u32 at = kBuildingTable + kBuildingTable.size; // esi less 0xf4
    s32 n = 1;                                     // ebp
    for (;;) {
        do {
            if (Byte(at + kState) != 1) { // 0x566f5f
                Branch(2);
                break;
            }
            Branch(3);
            if (Byte(at + kHouseSize) == 0) { // 0x566f6d
                Branch(4);
                break;
            }
            Branch(5);
            if (Word(at + kPeople) == 0) { // 0x566f7b
                Branch(7);
                SetDword(at + kMood, 0); // 0x566f7d
                break;
            }
            Branch(6);
            const s32 type = SignedWord(at + kType); // 0x566f88
            bool kept = false;                       // the mood stays as it is
            if (type < 9) {                          // 0x566f92
                Branch(8);
            }
            else {
                Branch(9);
                if (type <= 0xe) { // 0x566f97
                    Branch(10);
                    kept = true;
                }
                else {
                    Branch(11);
                }
            }
            if (!kept) {
                bool change = true;
                if (S(Dword(kPopulationNow)) >= kSmallCity) { // 0x566fa3
                    Branch(12);
                }
                else {
                    Branch(13);
                    if (Byte(kMoodAlways) == 0) { // 0x566fac
                        Branch(14);
                        change = false;
                    }
                    else {
                        Branch(15);
                    }
                }
                if (change) {
                    const u32 sanctuary = U(core::site::Function<SanctuaryFn>(kGodSanctuaryActiveSite)(
                        reinterpret_cast<void *>(static_cast<std::uintptr_t>(kMoodSanctuaryGod)))); // 0x566fb3
                    if ((sanctuary & 0xffu) != 0) {                                                 // 0x566fba
                        Branch(17);
                        SetDword(at + kMood, Dword(at + kMood) - 0x14u); // 0x566fbc
                    }
                    else {
                        Branch(16);
                        const u32 add = U(value(SignedWord(at + kLevel), kMoodColumn)); // 0x566fcb
                        SetDword(at + kMood, Dword(at + kMood) + (add + U(base)));      // 0x566fd0 .. 0x566fd9
                    }
                }
                const s32 least = value(SignedWord(at + kLevel), kMoodLeastColumn); // 0x566fe5
                if (S(Dword(at + kMood)) >= least) {                                // 0x566ff1
                    Branch(18);
                }
                else {
                    Branch(19);
                    SetDword(at + kMood, U(value(SignedWord(at + kLevel), kMoodLeastColumn))); // 0x566ffd, 0x567005
                }
                if (S(Dword(at + kMood)) <= 0x64) { // 0x56700a
                    Branch(20);
                }
                else {
                    Branch(21);
                    SetDword(at + kMood, 0x64); // 0x56700c
                }
            }
            u32 score = 0;               // ecx
            if (Byte(at + kCared) != 0) { // 0x567017
                Branch(23);
                score = 2;
                SetByte(at + kBadRounds, 0); // 0x56701e
            }
            else {
                Branch(22);
                const u8 rounds = static_cast<u8>(Byte(at + kBadRounds) + 1); // 0x567024
                SetByte(at + kBadRounds, rounds);                             // 0x56702b
                if (rounds <= 3) {                                            // 0x567030
                    Branch(24);
                }
                else {
                    Branch(25);
                    SetByte(at + kBadRounds, 3); // 0x567032
                }
                const u8 now = Byte(at + kBadRounds); // 0x567036
                if (now >= 3) {                       // 0x56703b
                    Branch(27);
                    score = U(-3);
                }
                else {
                    Branch(26);
                    score = now < 2 ? U(-1) : U(-2); // 0x567044 .. 0x56704a: no jump
                }
            }
            ++houses;     // 0x567051
            sum += score; // 0x567052
        } while (false);
        const s32 highest = S(Dword(kHighestBuilding)); // 0x567058
        ++n;
        at += kBuildingTable.size;
        if (n <= highest) { // 0x567066
            Branch(28);
            continue;
        }
        Branch(29);
        break;
    }
    s32 average = 0;   // ecx
    if (houses == 0) { // 0x56706e
        Branch(30);
    }
    else {
        Branch(31);
        const s32 total = S(sum);
        average = total / houses;              // 0x567077 (houses is above 0)
        const s32 rest = total % houses;       // 0x56707e
        const s32 size = rest < 0 ? -rest : rest; // 0x567082 .. 0x567089
        if (size <= HalfTowardZero(houses)) {  // 0x567092
            Branch(32);
        }
        else {
            Branch(33);
            if (total >= 0) { // 0x567096
                Branch(34);
                ++average;
            }
            else {
                Branch(35);
                --average;
            }
        }
    }
    if (average >= 0) { // 0x56709f
        Branch(36);
        return average;
    }
    Branch(37);
    if (S(Dword(kPopulationNow)) >= kSmallCity) { // 0x5670ab
        Branch(38);
        return average;
    }
    Branch(39);
    if (Byte(kMoodAlways) != 0) { // 0x5670b4
        Branch(40);
        return average;
    }
    Branch(41);
    return 0;
}

// 0x4860a0. Both the place and the count are read again after each house. Marks: 0, 1 no houses (0x4860b9); 2, 3
// +0x20 is 0 or below (0x4860ef); 4, 5 not of type 9 (0x4860ff); 6, 7 +0x85 is 0 (0x486124); 8, 9 not more people
// than ever (0x48616e); 10, 11 more houses (0x486184).
int __cdecl HousesRoomRefresh()
{
    core::reimpl::Function<NoneFn>(kClearTwoCnt)();   // 0x4860a0
    core::reimpl::Function<NoneFn>(kHouseListFill)(); // 0x4860a5
    const TwoFn value = core::site::Function<TwoFn>(kHouseModelValueSite);
    const u32 table = kBuildingTable;
    const u32 list = kBuildingListTable;
    const s32 count = S(Dword(kHouseCount)); // 0x4860aa
    u32 place = 0;                           // eax
    SetDword(kHouseCursor, 0);               // 0x4860b4
    if (count <= 0) {                        // 0x4860b9
        Branch(0);
        return 0;
    }
    Branch(1);
    for (;;) {
        const s32 building = SignedWord(list + place * kBuildingListTable.size); // 0x4860c1
        ++place;
        SetDword(kHouseCursor, place); // 0x4860ca
        const u32 at = table + U(building) * kBuildingTable.size;
        SetWord(at + kRoom, 0);             // 0x4860de
        if (SignedWord(at + kEntry) <= 0) { // 0x4860ef
            Branch(2);
        }
        else {
            Branch(3);
            u32 level = 0;
            if (Word(at + kType) != 9) { // 0x4860ff
                Branch(4);
                level = U(SignedWord(at + kLevel)); // 0x48610c
            }
            else {
                Branch(5);
                level = U(SignedWord(at + kLevel)) + 1u; // 0x486101, 0x486108
            }
            u32 hold = U(value(S(level), kCapacityColumn)); // 0x486114
            if (Byte(at + kFull) == 0) {                    // 0x486124
                Branch(6);
            }
            else {
                Branch(7);
                hold = U(SignedWord(at + kPeople)); // 0x486126
            }
            const u32 held = Dword(kHousesHold);                                    // 0x48612d
            const u16 people = Word(at + kPeople);                                  // 0x486133
            SetDword(kHousesHold, held + hold);                                     // 0x48613f
            const u32 roomSum = Dword(kHousesRoom);                                 // 0x48614b
            SetWord(at + kRoom, static_cast<u16>(hold - people));                   // 0x486151
            const s32 again = SignedWord(at + kPeople);                             // 0x486158
            const s32 top = SignedWord(at + kPeopleTop);                            // 0x486161
            SetDword(kHousesRoom, roomSum + (hold - U(static_cast<s16>(people)))); // 0x486168
            if (again <= top) {                                                     // 0x48616e
                Branch(8);
            }
            else {
                Branch(9);
                SetWord(at + kPeopleTop, static_cast<u16>(again)); // 0x486170
            }
        }
        place = Dword(kHouseCursor);                // 0x486177
        if (S(place) < S(Dword(kHouseCount))) { // 0x486184
            Branch(10);
            continue;
        }
        Branch(11);
        return S(place);
    }
}

// 0x484de0. Marks: 0, 1 no buildings (0x484ded); 2, 3 not in use (0x484dfd); 4, 5 a house (0x484e08); 6, 7 not of
// type 0x7d (0x484e0f); 8, 9 science_names answers no (0x484e27). When it answers yes: 10 .. 17 the visits +0x6c,
// +0x6d, +0x6f, +0x71, the even mark where the byte is 0 (0x484e2b, 0x484e35, 0x484e3f, 0x484e49); 18, 19 0xfeaed0 is 0
// (0x484e56); 20, 21 0xfeaed2 0 or below (0x484e60). When no: 22 .. 29 the visits (0x484e66, 0x484e70, 0x484e7a,
// 0x484e84); 30, 31 (0x484e91); 32, 33 (0x484e9b). 34, 35 +0x78 is 0 (0x484ea9); 36, 37 more buildings (0x484ebd).
int __cdecl HousesCulturePoints()
{
    u32 highest = Dword(kHighestBuilding); // 0x484de0
    if (S(highest) < 1) {                  // 0x484ded
        Branch(0);
        return S(highest);
    }
    Branch(1);
    u32 at = kBuildingTable + kBuildingTable.size; // esi less 0x80
    s32 n = 1;                                     // edi
    for (;;) {
        do {
            if (Byte(at + kState) != 1) { // 0x484dfd
                Branch(2);
                break;
            }
            Branch(3);
            if (Byte(at + kHouseSize) != 0) { // 0x484e08
                Branch(4);
            }
            else {
                Branch(5);
                if (Word(at + kType) != 0x7d) { // 0x484e0f
                    Branch(6);
                    break;
                }
                Branch(7);
            }
            SetByte(at + kCulture, 0);                                                    // 0x484e17
            const u32 science = U(core::site::Function<OneFn>(kScienceNamesSite)(0)); // 0x484e1a
            const u8 visitA = Byte(at + kVisitA);                                         // 0x484e24
            bool extra = true;
            if ((science & 0xffu) != 0) { // 0x484e27
                Branch(9);
                if (visitA == 0) { // 0x484e2b
                    Branch(10);
                }
                else {
                    Branch(11);
                    AddByte(at + kCulture, 0x14);
                }
                if (Byte(at + kVisitB) == 0) { // 0x484e35
                    Branch(12);
                }
                else {
                    Branch(13);
                    AddByte(at + kCulture, 0x14);
                }
                if (Byte(at + kVisitC) == 0) { // 0x484e3f
                    Branch(14);
                }
                else {
                    Branch(15);
                    AddByte(at + kCulture, 0x0f);
                }
                if (Byte(at + kVisitD) == 0) { // 0x484e49
                    Branch(16);
                }
                else {
                    Branch(17);
                    AddByte(at + kCulture, 0x19);
                }
                if (Word(kExtraCultureA) == 0) { // 0x484e56
                    Branch(18);
                    extra = false;
                }
                else {
                    Branch(19);
                    if (SignedWord(kExtraCultureB) <= 0) { // 0x484e60
                        Branch(20);
                        extra = false;
                    }
                    else {
                        Branch(21);
                    }
                }
            }
            else {
                Branch(8);
                if (visitA == 0) { // 0x484e66
                    Branch(22);
                }
                else {
                    Branch(23);
                    AddByte(at + kCulture, 0x14);
                }
                if (Byte(at + kVisitB) == 0) { // 0x484e70
                    Branch(24);
                }
                else {
                    Branch(25);
                    AddByte(at + kCulture, 0x0f);
                }
                if (Byte(at + kVisitC) == 0) { // 0x484e7a
                    Branch(26);
                }
                else {
                    Branch(27);
                    AddByte(at + kCulture, 0x14);
                }
                if (Byte(at + kVisitD) == 0) { // 0x484e84
                    Branch(28);
                }
                else {
                    Branch(29);
                    AddByte(at + kCulture, 0x19);
                }
                if (Word(kExtraCultureA) == 0) { // 0x484e91
                    Branch(30);
                    extra = false;
                }
                else {
                    Branch(31);
                    if (SignedWord(kExtraCultureB) <= 0) { // 0x484e9b
                        Branch(32);
                        extra = false;
                    }
                    else {
                        Branch(33);
                    }
                }
            }
            if (extra) {
                AddByte(at + kCulture, 0x0a); // 0x484e9d
            }
            SetByte(at + kVisitedE, 0);    // 0x484ea0
            if (Byte(at + kVisitE) == 0) { // 0x484ea9
                Branch(34);
            }
            else {
                Branch(35);
                SetByte(at + kVisitedE, 1); // 0x484eab
            }
        } while (false);
        highest = Dword(kHighestBuilding); // 0x484eaf
        ++n;
        at += kBuildingTable.size;
        if (n <= S(highest)) { // 0x484ebd
            Branch(36);
            continue;
        }
        Branch(37);
        return S(highest);
    }
}

// 0x4e8d80. The number is not checked. al holds the counter also where it was set back to 0. Marks: 0, 1 the counter
// is 0 (0x4e8da4); 2, 3 a type outside 2 .. 0xcf (0x4e8dbf, unsigned); 4 .. 7 the jump table's targets by the type
// (0x4e8dc9): 0x4e8dd0 the houses, 0x4e8e29, 0x4e8e1c the type 0x85, 0x4e8e33 every other one; 8, 9 a house's counter
// 0xf or less (0x4e8dd2); 10, 11 fewer than 5 move in (0x4e8dfb); 12, 13 the type 0x85's 0x21 or less (0x4e8e1e); 14,
// 15 the others' 0xf or less (0x4e8e2b).
int __cdecl BuildingDbCounterStep(int building)
{
    const u32 times = U(building) * 35u; // 0x4e8d88 .. 0x4e8d91
    const u32 at = kBuildingTable + U(building) * kBuildingTable.size;
    u8 counter = Byte(at + kCounter); // 0x4e8d9b
    if (counter == 0) {               // 0x4e8da4
        Branch(0);
        return S(WithAl(times, 0));
    }
    Branch(1);
    const u32 index = U(SignedWord(at + kType)) - 2u; // 0x4e8daa, 0x4e8dae
    ++counter;
    SetByte(at + kCounter, counter); // 0x4e8db9
    const s32 eax = S(WithAl(times, counter));
    if (index > 0xcdu) { // 0x4e8dbf
        Branch(2);
        return eax;
    }
    Branch(3);
    switch (index) { // the 206 bytes at 0x4e8e48
    case 0x00:
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    case 0x06:
    case 0x07:
    case 0x08:
    case 0x09:
    case 0x0a:
    case 0x0b:
    case 0x0c: { // 0x4e8dd0
        Branch(4);
        if (counter <= 0xf) { // 0x4e8dd2
            Branch(8);
            return eax;
        }
        Branch(9);
        const s32 level = SignedWord(at + kLevel); // 0x4e8dd4
        SetByte(at + kCounter, 0);                 // 0x4e8ddb
        const u32 capacity = U(core::site::Function<TwoFn>(kHouseModelValueSite)(level, kCapacityColumn)); // 0x4e8de1
        const u16 room = static_cast<u16>(capacity - Word(at + kPeople)); // 0x4e8dec
        SetWord(at + kRoom, room);                                        // 0x4e8df0
        s32 in = static_cast<s16>(room);                                  // 0x4e8df8
        if (in < 5) {                                                     // 0x4e8dfb
            Branch(10);
        }
        else {
            Branch(11);
            in = 5;
        }
        SetWord(at + kPeople, static_cast<u16>(Word(at + kPeople) + U(in))); // 0x4e8e02
        SetWord(at + kRoom, static_cast<u16>(capacity - Word(at + kPeople))); // 0x4e8e06 .. 0x4e8e0d
        return core::site::Function<OneFn>(kPopulationAddSite)(in);           // 0x4e8e11
    }
    case 0x3d:
    case 0x3e:
    case 0x42:
    case 0x43:
    case 0x44:
    case 0x45:
    case 0x46:
    case 0x47:
    case 0x4d:
    case 0x4e:
    case 0x4f:
    case 0x50:
    case 0x78:
    case 0xc8:
    case 0xc9:
    case 0xcb:
    case 0xcd: // 0x4e8e29
        Branch(5);
        if (counter <= 0xf) { // 0x4e8e2b
            Branch(14);
            return eax;
        }
        Branch(15);
        SetByte(at + kCounter, 0); // 0x4e8e2d
        return eax;
    case 0x83: // 0x4e8e1c
        Branch(6);
        if (counter <= 0x21) { // 0x4e8e1e
            Branch(12);
            return eax;
        }
        Branch(13);
        SetByte(at + kCounter, 0); // 0x4e8e20
        return eax;
    default: // 0x4e8e33
        Branch(7);
        return eax;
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
using core::reimpl::Twice;

namespace {

// The game's own addresses and counts (core/reimpl moves them when the tables move).
constexpr DWORD kRecords = kBuildingTable.address, kRecordSize = kBuildingTable.size;
constexpr DWORD kRecordCount = kBuildingTable.count;

const Region kMoodWrites[] = {{kRecords + kMood, 4, kRecordSize, kRecordCount},
                              {kRecords + kBadRounds, 1, kRecordSize, kRecordCount}};
// The list and its count (0x486050 writes them), the place in it next to the count, and the two sums (0x566d20 clears
// them).
static_assert(kHouseCursor == kHouseCount + 4 && kHousesRoom == kHousesHold + 4);
const Region kRoomWrites[] = {{kHouseCount, 8},
                              {kBuildingListTable.address, kBuildingListTable.count * kBuildingListTable.size},
                              {kHousesHold, 8},
                              {kRecords + kRoom, 2, kRecordSize, kRecordCount},
                              {kRecords + kPeopleTop, 2, kRecordSize, kRecordCount}};
static_assert(kVisitedE == kCulture + 1);
const Region kCultureWrites[] = {{kRecords + kCulture, 2, kRecordSize, kRecordCount}};
// The counter, the people and the room, and what population_add writes (the population, and the highest one).
static_assert(kRoom == kPeople + 2);
const Region kCounterWrites[] = {{kRecords + kCounter, 1, kRecordSize, kRecordCount},
                                 {kRecords + kPeople, 4, kRecordSize, kRecordCount},
                                 {kPopulationNow, 4},
                                 {kPopulationTop, 4}};

const Callee kMoodCallees[] = {Twice(kGodSanctuaryActiveSite), Twice(kHouseModelValueSite)};
const Callee kRoomCallees[] = {Ours(kClearTwoCnt), Ours(kHouseListFill), Twice(kHouseModelValueSite)};
const Callee kCultureCallees[] = {Twice(kScienceNamesSite)};
const Callee kCounterCallees[] = {Twice(kHouseModelValueSite), Twice(kPopulationAddSite)};

} // namespace

const Replaced kHousesMoodChange{"houses_mood", 0x566f20, {0x51, 0x53, 0x55, 0x57, 0x8b, 0x3d, 0x68, 0x6a}, Cdecl(0),
                                 Stateful(&HousesMoodChange, kMoodWrites), Calls(kMoodCallees), Branches(42)};
const Replaced kHousesRoomRefresh{"houses_room", 0x4860a0, {0xe8, 0x7b, 0x0c, 0x0e, 0x00, 0xe8, 0xa6, 0xff}, Cdecl(0),
                                  Stateful(&HousesRoomRefresh, kRoomWrites), Calls(kRoomCallees), Branches(12)};
const Replaced kHousesCulturePoints{"houses_culture", 0x484de0, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x57, 0xbf, 0x01},
                                    Cdecl(0), Stateful(&HousesCulturePoints, kCultureWrites), Calls(kCultureCallees),
                                    Branches(38)};
const Replaced kBuildingDbCounterStep{"bld_db_step", 0x4e8d80, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0x32, 0xd2},
                                      Cdecl(1), Stateful(&BuildingDbCounterStep, kCounterWrites),
                                      Calls(kCounterCallees), Branches(16)};

} // namespace zeus::reimpl
