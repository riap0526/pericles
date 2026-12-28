// The people who move to the city of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from the disassembly (0x412dc0, 0x486c50,
// 0x486860).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole. ecx, edx and
// the flags are not reproduced.
//
// Not so for the two turns of the random numbers in 0x486c50 (random_draw.h). The mark of the list's index that wraps
// is even where the jump (0x486d02, 0x486d6f) is not taken. The original writes 11 dwords (12 when the second turn
// wraps the index): the first turn only its place in the list, the index and the values staying in registers; ours
// writes both turns in full. The order of the eight values drawn and the order of the reads differ too. No call or
// return lies between, and the memory is the same at the next one.
//
// Kept as the original has it: people for whom no figure could be made count as sent all the same, and their house is
// tried again in the next round.
#include "games/zeus/reimpl/figure/immigrants.h"

#include "games/zeus/reimpl/city/random_draw.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/figure_services.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Function;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;
using core::site::Function;

namespace {

using namespace records;

using TwoFn = int(__cdecl *)(int, int);
using CartFn = int(__cdecl *)(int x, int y, int flag, int value);

constexpr u32 kEntryX = 0x902cb4, kEntryY = 0x902cb6; // words, signed: where people come into the city
constexpr u32 kTerrain = 0xcce128;                    // a dword a tile
constexpr u32 kHouseCount = 0x91ec7c;                 // dword: how many houses the list has
constexpr u32 kHouseCursor = 0x91ec80;                // dword: the place after the one looked at
constexpr u32 kSent = 0xfe9178;                       // dword: the people sent
constexpr u32 kNotSent = 0xfe9180;                    // dword: those of a call that could send nobody
constexpr u32 kSentTotal = 0xfe9194;                  // dword

// The building's fields.
constexpr u32 kType = 0x10;        // word
constexpr u32 kPeople = 0x1c;      // word
constexpr u32 kRoom = 0x1e;        // word, signed
constexpr u32 kReached = 0x20;     // word, signed: above 0 for a house people can reach
constexpr u32 kImmigrant = 0x2e;   // word: the figure on its way to it
constexpr u32 kSeed = 0x4d;        // byte
constexpr u32 kDesirability = 0x80; // byte, signed
// The figure's.
constexpr u32 kInUse = 0x0e; // byte: 1 in use

constexpr int kFamilyKind = 1, kCartKind = 0x12;
constexpr int kFamilySize = 4; // the most people of the first two rounds' families
constexpr int kEliteLevel = 9, kLevelColumn = 2;

u32 HouseAt(s32 place)
{
    return ::zeus::kBuildingListTable.Start() + U(place) * ::zeus::kBuildingListTable.size;
}

void SendFamily(s32 house, s32 people)
{
    Function<TwoFn>(kImmigrantFamilyCreate)(house, people);
}

} // namespace

// 0x412dc0. Marks: 0, 1 no figure made (0x412de4).
int __cdecl ImmigrantCartCreate(int x, int y, int flag, int value)
{
    const u32 cart = U(Function<EffectCreateFn>(kEffectCreateSite)(kCartKind, x, y, 8, 8, 0, 0, 0, 0, 0)); // 0x412dda
    if (cart == 0) { // 0x412de2
        Branch(0);
        return 0;
    }
    Branch(1);
    SetFixedWord(cart + 0x178, (U(flag) & 0xffu) == 0 ? 1u : 0u); // 0x412df6: the record's address as it is now
    SetFixedWord(cart + 0x17a, U(value));                         // 0x412dfd
    return S(cart);
}

// 0x486c50. Marks: 0, 1 no family made (0x486c75); 2 .. 7 the first turn of the random numbers (0x486d02, 0x486d3d,
// 0x486d46); 8 .. 13 the second (0x486d6f, 0x486da4, 0x486dad); 14, 15 no cart made (0x486e2a).
int __cdecl ImmigrantFamilyCreate(int building, int people)
{
    const s32 y = SignedWord(kEntryY); // 0x486c50
    const s32 x = SignedWord(kEntryX);
    const s32 family = Function<FigureCreateFn>(kFigureCreateSite)(1, kFamilyKind, x, y, 0, 1); // 0x486c69
    if (family == 0) {                                                                          // 0x486c73
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 figure = FigureAt(family);
    const u32 house = BuildingAt(building);
    SetByte(figure + 0x38, 6); // 0x486c9b
    SetWord(figure + 0x5c, U(building));
    SetWord(house + kImmigrant, U(family));                      // 0x486ca9
    SetWord(figure + 0x36, (Byte(house + kSeed) & 0x7fu) + 10u); // 0x486cc6
    SetByte(figure + 0x64, U(people));
    const u32 tile = Dword(figure + 0x20);                                // 0x486cd3
    SetByte(figure + 0x41, (FixedDword(kTerrain + tile * 4) >> 6) & 1u); // 0x486ced: the tile is not checked
    RandomDraw(2); // 0x486cd9
    RandomDraw(8); // 0x486d5b
    const u32 drawn = Dword(kRandom15);
    const s32 nextY = SignedWord(kEntryY); // 0x486dff
    const s32 nextX = SignedWord(kEntryX);
    // 0x486df7 clears the bits 1 .. 7 of the third argument alone: those above come along.
    const s32 cart = Function<CartFn>(kImmigrantCartCreate)(nextX, nextY, S(drawn & 0xffffff01u), S(drawn & 1u));
    if (cart == 0) { // 0x486e25
        Branch(14);
    }
    else {
        Branch(15);
        SetFixedWord(U(cart) + 0x68, U(family)); // 0x486e2c
    }
    return cart;
}

namespace {

// What a house must be to be given people while the empty ones are looked at: an empty one that people can reach,
// with room and nobody on the way; of the types 9 and 10 only when its +0x80 is not below the level table's value.
bool TakesFirstFamily(u32 house)
{
    if (SignedWord(house + kReached) <= 0) { // 0x486902
        Branch(14);
        return false;
    }
    Branch(15);
    if (Word(house + kPeople) != 0) { // 0x48690c
        Branch(16);
        return false;
    }
    Branch(17);
    if (Word(house + kRoom) == 0) { // 0x486916
        Branch(18);
        return false;
    }
    Branch(19);
    if (Word(house + kImmigrant) != 0) { // 0x486920
        Branch(20);
        return false;
    }
    Branch(21);
    const u16 type = Word(house + kType);
    if (type == 9) { // 0x48692d
        Branch(22);
    }
    else {
        Branch(23);
        if (type != 10) { // 0x486933
            Branch(24);
            return true;
        }
        Branch(25);
    }
    const s32 least = Function<TwoFn>(kHouseModelValueSite)(kEliteLevel, kLevelColumn); // 0x486939
    if (SignedByte(house + kDesirability) < least) {                                     // 0x48694a
        Branch(26);
        return false;
    }
    Branch(27);
    return true;
}

} // namespace

// 0x486860. Marks: the walkers that are gone: 0, 1 no houses (0x486876); 2, 3 no people (0x486881); 4, 5 the house has
// no figure on the way (0x4868a1); 6, 7 that figure is in use (0x4868b5); 8, 9 another house (0x4868c9). The empty
// houses: 10, 11 no houses (0x4868cf); 12, 13 nobody left (0x4868d7); 14 .. 27 TakesFirstFamily; 28, 29 four or fewer
// left (0x48694f); 30, 31 another house (0x48697a). Those with room for eight: 32, 33 no houses (0x486984); 34, 35
// nobody left (0x48698d); 36, 37 people cannot reach it (0x4869b5); 38, 39 less room (0x4869be); 40, 41 somebody is on
// the way (0x4869c8); 42, 43 four or fewer left (0x4869cd); 44, 45 another house (0x4869f9). Those with any room: 46,
// 47 no houses (0x486a04); 48, 49 nobody left (0x486a08); 50, 51 people cannot reach it (0x486a2f); 52, 53 no room
// (0x486a3b); 54, 55 somebody is on the way (0x486a45); 56, 57 no more left than there is room for (0x486a4c); 58, 59
// another house (0x486a75). 60, 61 all were sent (0x486a9b); 62, 63 some were (0x486a9f).
int __cdecl HousesSendImmigrants(int people)
{
    s32 left = people;
    s32 count = S(Dword(kHouseCount)); // 0x486860
    if (count <= 0) {                  // 0x486874
        Branch(0);
    }
    else {
        Branch(1);
        s32 place = 0;
        while (true) {
            if (left <= 0) { // 0x48687f
                Branch(2);
                break;
            }
            Branch(3);
            const u32 house = BuildingAt(SignedWord(HouseAt(place))); // 0x486883
            ++place;
            const u16 walker = Word(house + kImmigrant); // 0x486896
            if (walker == 0) {
                Branch(4);
            }
            else {
                Branch(5);
                if (Byte(FigureAt(static_cast<s16>(walker)) + kInUse) == 1) { // 0x4868ae
                    Branch(6);
                }
                else {
                    Branch(7);
                    SetWord(house + kImmigrant, 0); // 0x4868b7
                }
            }
            count = S(Dword(kHouseCount)); // 0x4868c1
            if (place < count) {
                Branch(8);
            }
            else {
                Branch(9);
                break;
            }
        }
    }

    if (count <= 0) { // 0x4868cd
        Branch(10);
    }
    else {
        Branch(11);
        s32 place = 0;
        while (true) {
            if (left <= 0) { // 0x4868d5
                Branch(12);
                break;
            }
            Branch(13);
            const s32 number = SignedWord(HouseAt(place)); // 0x4868dd
            SetDword(kHouseCursor, U(place) + 1u);         // 0x4868e6
            if (TakesFirstFamily(BuildingAt(number))) {
                if (left <= kFamilySize) { // 0x48694c
                    Branch(28);
                    SendFamily(number, left); // 0x486963
                    left = 0;
                }
                else {
                    Branch(29);
                    SendFamily(number, kFamilySize); // 0x486954
                    left -= kFamilySize;
                }
            }
            place = S(Dword(kHouseCursor)); // 0x48696d
            count = S(Dword(kHouseCount));
            if (place < count) { // 0x486978
                Branch(30);
            }
            else {
                Branch(31);
                break;
            }
        }
    }

    if (count <= 0) { // 0x486982
        Branch(32);
    }
    else {
        Branch(33);
        s32 place = 0;
        while (true) {
            if (left <= 0) { // 0x48698b
                Branch(34);
                break;
            }
            Branch(35);
            const s32 number = SignedWord(HouseAt(place)); // 0x48698f
            ++place;
            SetDword(kHouseCursor, U(place)); // 0x48699f
            const u32 house = BuildingAt(number);
            if (SignedWord(house + kReached) <= 0) { // 0x4869b5
                Branch(36);
            }
            else {
                Branch(37);
                if (SignedWord(house + kRoom) < 8) { // 0x4869be
                    Branch(38);
                }
                else {
                    Branch(39);
                    if (Word(house + kImmigrant) != 0) { // 0x4869c8
                        Branch(40);
                    }
                    else {
                        Branch(41);
                        if (left <= kFamilySize) { // 0x4869ca
                            Branch(42);
                            SendFamily(number, left); // 0x4869e1
                            left = 0;
                        }
                        else {
                            Branch(43);
                            SendFamily(number, kFamilySize); // 0x4869d2
                            left -= kFamilySize;
                        }
                        place = S(Dword(kHouseCursor)); // 0x4869eb: only after a call
                    }
                }
            }
            count = S(Dword(kHouseCount)); // 0x4869f1
            if (place < count) {
                Branch(44);
            }
            else {
                Branch(45);
                break;
            }
        }
    }

    SetDword(kHouseCursor, 0); // 0x4869ff
    if (count <= 0) {          // 0x486a04
        Branch(46);
    }
    else {
        Branch(47);
        s32 place = 0;
        while (true) {
            if (left <= 0) { // 0x486a06
                Branch(48);
                break;
            }
            Branch(49);
            const s32 number = SignedWord(HouseAt(place)); // 0x486a0a
            SetDword(kHouseCursor, U(place) + 1u);         // 0x486a13
            const u32 house = BuildingAt(number);
            if (SignedWord(house + kReached) <= 0) { // 0x486a2f
                Branch(50);
            }
            else {
                Branch(51);
                const s32 room = SignedWord(house + kRoom); // 0x486a31
                if (room <= 0) {
                    Branch(52);
                }
                else {
                    Branch(53);
                    if (Word(house + kImmigrant) != 0) { // 0x486a45
                        Branch(54);
                    }
                    else {
                        Branch(55);
                        if (left <= room) { // 0x486a4a
                            Branch(56);
                            SendFamily(number, left); // 0x486a5e
                            left = 0;
                        }
                        else {
                            Branch(57);
                            SendFamily(number, room); // 0x486a50: as many as there is room for, not four
                            left -= room;
                        }
                    }
                }
            }
            place = S(Dword(kHouseCursor)); // 0x486a68
            count = S(Dword(kHouseCount));
            if (place < count) { // 0x486a73
                Branch(58);
            }
            else {
                Branch(59);
                break;
            }
        }
    }

    const u32 sent = Dword(kSent) + (U(people) - U(left)); // 0x486a7b
    const u32 total = Dword(kSentTotal) + sent;            // 0x486a86: the whole of the first is added again
    SetDword(kSent, sent);                                 // 0x486a8e
    SetDword(kSentTotal, total);
    if (left == 0) { // 0x486a9b
        Branch(60);
    }
    else {
        Branch(61);
        if (people != left) { // 0x486a9f
            Branch(62);
        }
        else {
            Branch(63);
            SetDword(kNotSent, Dword(kNotSent) + U(left)); // 0x486aa1
        }
    }
    return S(sent);
}

namespace {

const Region kCartWrites[] = {ZEUS_FIGURE_CREATE_WRITES, kEffectCountWrites};
const Callee kCartCallees[] = {Twice(kEffectCreateSite)};

const Region kFamilyWrites[] = {ZEUS_FIGURE_CREATE_WRITES, kEffectCountWrites, BuildingField(kImmigrant, 2)};
const Callee kFamilyCallees[] = {Twice(kFigureCreateSite), Ours(kImmigrantCartCreate)};

const Region kSendWrites[] = {ZEUS_FIGURE_CREATE_WRITES, kEffectCountWrites, BuildingField(kImmigrant, 2),
                              {kHouseCursor, 4}, {kSent, 4}, {kNotSent, 4}, {kSentTotal, 4}};
const Callee kSendCallees[] = {Twice(kHouseModelValueSite), Ours(kImmigrantFamilyCreate)};

} // namespace

const Replaced kImmigrantCartCreate{"immigrant_cart", 0x412dc0, {0x8b, 0x44, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04},
                                    Cdecl(4), Stateful(&ImmigrantCartCreate, kCartWrites), Calls(kCartCallees),
                                    Branches(2)};
const Replaced kImmigrantFamilyCreate{"immigrant_family", 0x486c50, {0x0f, 0xbf, 0x05, 0xb6, 0x2c, 0x90, 0x00, 0x0f},
                                      Cdecl(2), Stateful(&ImmigrantFamilyCreate, kFamilyWrites),
                                      Calls(kFamilyCallees), Branches(16)};
const Replaced kHousesSendImmigrants{"immigrants_send", 0x486860, {0x8b, 0x0d, 0x7c, 0xec, 0x91, 0x00, 0x53, 0x55},
                                     Cdecl(1), Stateful(&HousesSendImmigrants, kSendWrites), Calls(kSendCallees),
                                     Branches(64)};

} // namespace zeus::reimpl
