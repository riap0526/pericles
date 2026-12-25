// Five checks of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that post
// a city warning, written from their disassembly.
//
// Each one reads a few fixed addresses of the game's .data and, when its condition holds, calls the original's
// function that posts a warning (0x5231e0), through its address in the game, once, with the original's arguments. Two
// of them then set one byte (the background is drawn again). The code follows the original's instructions one by one,
// so that every conditional jump of the original has a branch mark on each of its sides here; the comment at each mark
// gives the original's address. Two jumps have one side the original's own arithmetic cannot reach; they are
// written out and carry no mark (said where they are).
//
// The divisions by ten are the original's signed ones (times 0x66666667, shifted by 2, the sign bit added), toward
// zero, which is what a signed division by 10 does here. The subtractions are done on 32-bit unsigned values, so they
// wrap as the original's do.
//
// eax is not reproduced: none of the five sets a return value. What the original leaves in eax is the caller's own
// value, a half-done sum, or, after a warning was posted, an address inside the slot the posting function found free,
// which depends on how long ago the earlier warnings were posted. No call site reads eax.
#include "games/zeus/reimpl/warning_checks.h"

#include "games/zeus/limit_tables.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

namespace {

using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}

// The two bytes of a figure record (warning_checks.h names them in figure 0), counted from the record's start: the
// figure table's start is taken where they are read, so that it is where the table is now.
constexpr DWORD kEncounterTypeOffset = kEncounterType - kFigureTable.address;       // 0x0a
constexpr DWORD kEncounterSubtypeOffset = kEncounterSubtype - kFigureTable.address; // 0x0b

s32 Dword(DWORD address)
{
    return *At<volatile s32>(address);
}

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}

using ShowFn = int(__cdecl *)(int id, int value, int zero);
using ReasonFn = int(__cdecl *)();

void Show(int id, int value)
{
    core::site::Function<ShowFn>(kCityWarningShow)(id, value, 0);
}

// The original tests al only (the callee sets al alone) and jumps when it is 0: where this is true, no jump is taken.
bool Al(int eax)
{
    return (static_cast<u32>(eax) & 0xffu) != 0;
}

} // namespace

const core::site::Site kCityWarningShow{"city_warning_show", 0x5231e0, {0xa0, 0xc9, 0xa7, 0xf2, 0x00, 0x81, 0xec, 0xf4}};
const core::site::Site kPopularityReasonCheck1{"popularity_reason_check_1", 0x518a50,
                                               {0xa1, 0xe8, 0x96, 0xfe, 0x00, 0x8b, 0x0d, 0x7c}};
const core::site::Site kPopularityReasonCheck2{"popularity_reason_check_2", 0x518a70,
                                               {0xe8, 0x5b, 0xe6, 0x04, 0x00, 0x85, 0xc0, 0x0f}};
const core::site::Site kPopularityReasonCheck3{"popularity_reason_check_3", 0x518a10,
                                               {0xe8, 0x0b, 0xe7, 0x04, 0x00, 0x85, 0xc0, 0x0f}};
const core::site::Site kPopularityReasonCheck4{"popularity_reason_check_4", 0x518a20,
                                               {0xe8, 0x4b, 0xe7, 0x04, 0x00, 0x85, 0xc0, 0x0f}};
const core::site::Site kPopularityReasonCheck5{"popularity_reason_check_5", 0x518a40,
                                               {0xe8, 0xab, 0xe4, 0x04, 0x00, 0x85, 0xc0, 0x0f}};
const core::site::Site kPopularityReasonCheck6{"popularity_reason_check_6", 0x518a30,
                                               {0xe8, 0x3b, 0xe4, 0x04, 0x00, 0x85, 0xc0, 0x0f}};

// 0x523710.
int __cdecl CityWarningCheckFood(int n)
{
    if (Dword(kEditorMode) == 1) { // 0x523717
        Branch(0);
        return 0;
    }
    Branch(1);
    if (Dword(kCityPopulation) < 300) { // 0x523723 (signed)
        Branch(2);
        return 0;
    }
    Branch(3);
    const s32 need = Dword(kFoodNeeded); // 0x523725
    const s32 stock = Dword(kFoodStock); // 0x52372a
    if (stock > need / 2) {              // 0x523737 (the need halved toward zero at 0x523730)
        Branch(4);
        return 0;
    }
    Branch(5);
    if (n == 0) { // 0x52373f
        Branch(6);
        Show(0x91, 0); // 0x523758
        return 0;
    }
    Branch(7);
    if (n != 2) { // 0x523744
        Branch(8);
        return 0;
    }
    Branch(9);
    Show(0x90, 0); // 0x523746
    return 0;
}

// 0x5247a0. The jump table at 0x524840 has six entries with six targets: one mark a target.
int __cdecl CityWarningCheckUnrest(int before)
{
    const u32 index = static_cast<u32>(Dword(kUnrestLevel)) + 0xffffff76u; // 0x5247a5: the level - 0x8a
    if (index > 5) {                                                       // 0x5247ad (unsigned)
        Branch(0);
        return 0;
    }
    Branch(1);
    switch (index) { // 0x5247b3: the table at 0x524840
    case 5:          // 0x5247ba
        Branch(2);
        if (before == 0x8f) { // 0x5247c2
            Branch(3);
            return 0;
        }
        Branch(4);
        Show(0xae, 0);
        break;
    case 4: // 0x5247d7
        Branch(5);
        if (before == 0x8e) { // 0x5247df
            Branch(6);
            return 0;
        }
        Branch(7);
        Show(0xad, 0);
        break;
    case 3: // 0x5247f4
        Branch(8);
        Show(0xac, 0);
        break;
    case 2: // 0x524807
        Branch(9);
        Show(0xab, 0);
        break;
    case 1: // 0x52481a
        Branch(10);
        Show(0xaa, 0);
        break;
    default: // 0: 0x52482d
        Branch(11);
        Show(0xa9, 0);
        break;
    }
    return 0;
}

// 0x5246b0.
int __cdecl CityWarningCheckHygiene(int before, int improving)
{
    const s32 now = Dword(kHygiene); // 0x5246b5
    s32 id = 0;
    if ((static_cast<u32>(improving) & 0xffu) == 0) { // 0x5246bb (the jump at 0x5246c2)
        Branch(0);
        bool post = false;
        if (before / 10 == now / 10) { // 0x52474c
            Branch(1);
        }
        else {
            Branch(2);
            if (Dword(kCityPopulation) > 300) { // 0x524758 (signed)
                Branch(3);
                post = true;
            }
            else {
                Branch(4);
            }
        }
        if (!post) {
            if (now >= 0x14) { // 0x52475d (signed)
                Branch(5);
                return 0;
            }
            Branch(6);
        }
        if (now == 0) { // 0x524761
            Branch(7);
            id = 0x93; // 0x52477e
        }
        else {
            Branch(8);
            id = S(static_cast<u32>(now) - 1u) / 10 + 0x93; // 0x524763 .. 0x524775
        }
    }
    else {
        Branch(9);
        if (before / 10 == now / 10) { // 0x5246e9
            Branch(10);
            return 0;
        }
        Branch(11);
        if (Dword(kCityPopulation) <= 300) { // 0x5246f9 (signed)
            Branch(12);
            return 0;
        }
        Branch(13);
        if (now < 10) { // 0x524702 (signed): the byte alone
            Branch(14);
            *At<volatile u8>(kScreenRedraw) = 1; // 0x524790
            return 0;
        }
        Branch(15);
        id = S(static_cast<u32>(now) - 1u) / 10 + 0x9d; // 0x524708 .. 0x52471a
        // 0x524723 (the number is 0): its taken side is not reachable, now is 10 or more here, so the number is
        // 0x9d or more. That side has no mark.
        if (id == 0) {
            *At<volatile u8>(kScreenRedraw) = 1;
            return 0;
        }
        Branch(16);
    }
    Show(id, 0);                         // 0x524783
    *At<volatile u8>(kScreenRedraw) = 1; // 0x524790
    return 0;
}

// 0x524580.
int __cdecl CityWarningCheckPopularity()
{
    const s32 before = Dword(kPopularityBefore) / 10; // 0x524580 .. 0x5245a3
    const s32 current = Dword(kPopularity);           // 0x524593
    const s32 now = current / 10;                     // 0x5245a5 .. 0x5245af
    s32 id = 0;
    if (before == now) { // 0x5245b3
        Branch(0);
        return 0;
    }
    Branch(1);
    if (before < now) { // 0x5245b9 (signed; not taken)
        Branch(2);
        id = S(static_cast<u32>(now) + 0x63u); // 0x5245bb
    }
    else {
        Branch(3);
        if (Dword(kCityPopulation) <= 0x15e) { // 0x5245cd (signed)
            Branch(4);
            return 0;
        }
        Branch(5);
        if (current >= 0x32) { // 0x5245d6 (signed)
            Branch(6);
            id = S(static_cast<u32>(now) + 0x59u); // 0x524687
        }
        else {
            Branch(7);
            const s32 reason = Dword(kPopularityReason); // 0x5245dc
            u32 r = static_cast<u32>(reason) - 1u;       // 0x524660: what every path without an answer ends in
            if (reason == 3) {                           // 0x5245e5 (not taken)
                Branch(8);
                if (Al(core::site::Function<ReasonFn>(kPopularityReasonCheck3)())) { // 0x5245ee
                    Branch(9);
                    r = 6;
                }
                else {
                    Branch(10);
                }
            }
            else {
                Branch(11);
                if (reason == 4) { // 0x5245fa (not taken)
                    Branch(12);
                    if (Al(core::site::Function<ReasonFn>(kPopularityReasonCheck4)())) { // 0x524603
                        Branch(13);
                        r = 7;
                    }
                    else {
                        Branch(14);
                    }
                }
                else {
                    Branch(15);
                    if (reason == 5) { // 0x52460f (not taken)
                        Branch(16);
                        if (Al(core::site::Function<ReasonFn>(kPopularityReasonCheck5)())) { // 0x524618
                            Branch(17);
                            r = 8;
                        }
                        else {
                            Branch(18);
                        }
                    }
                    else {
                        Branch(19);
                        if (reason == 6) { // 0x524624 (not taken)
                            Branch(20);
                            if (Al(core::site::Function<ReasonFn>(kPopularityReasonCheck6)())) { // 0x52462d
                                Branch(21);
                                r = 9;
                            }
                            else {
                                Branch(22);
                            }
                        }
                        else {
                            Branch(23);
                            if (reason == 1) { // 0x524639 (not taken)
                                Branch(24);
                                if (Al(core::site::Function<ReasonFn>(kPopularityReasonCheck1)())) { // 0x524642
                                    Branch(25);
                                    r = 0xa;
                                }
                                else {
                                    Branch(26);
                                }
                            }
                            else {
                                Branch(27);
                                if (reason == 2) { // 0x52464e (not taken)
                                    Branch(28);
                                    if (Al(core::site::Function<ReasonFn>(kPopularityReasonCheck2)())) { // 0x524657
                                        Branch(29);
                                        r = 0xb;
                                    }
                                    else {
                                        Branch(30);
                                    }
                                }
                                else {
                                    Branch(31);
                                }
                            }
                        }
                    }
                }
            }
            const s32 again = Dword(kPopularity); // 0x524661: read once more
            if (again > 0) {                      // 0x524669 (signed)
                Branch(32);
                id = S(r + static_cast<u32>(again / 10) * 8u + 0x36u); // 0x524670 .. 0x524681
            }
            else {
                Branch(33);
                id = S(r + 0x2eu); // 0x52466b
            }
        }
    }
    if (id == 0) { // 0x52468c
        Branch(34);
    }
    else {
        Branch(35);
        Show(id, 0); // 0x52468e
    }
    *At<volatile u8>(kScreenRedraw) = 1; // 0x52469b
    return 0;
}

// 0x4e3310.
int __cdecl FigureWarningEncounter(int a, int b)
{
    if (a <= 0) { // 0x4e3316 (signed)
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 ra = static_cast<u32>(a) * kEncounterRecord; // 0x4e331c .. 0x4e3324
    const u8 type = Byte(kFigureTable + kEncounterTypeOffset + ra);           // 0x4e3327
    u32 id = 0;
    if (type == 0x43) { // 0x4e332f (not taken)
        Branch(2);
        const u32 rb = static_cast<u32>(b) * kEncounterRecord; // 0x4e3335 .. 0x4e333d
        const u8 other = Byte(kFigureTable + kEncounterTypeOffset + rb);          // 0x4e3340
        if (other == 0x43) {                              // 0x4e3349 (not taken)
            Branch(3);
            const u32 first = Byte(kFigureTable + kEncounterSubtypeOffset + ra); // 0x4e334d
            id = Byte(kFigureTable + kEncounterSubtypeOffset + rb) + first * 7u * 2u; // 0x4e3355 .. 0x4e3366
        }
        else {
            Branch(4);
            if (other != 0x45) { // 0x4e336e
                Branch(5);
                return 0;
            }
            Branch(6);
            const u32 first = Byte(kFigureTable + kEncounterSubtypeOffset + ra);         // 0x4e3372
            id = Byte(kFigureTable + kEncounterSubtypeOffset + rb) + first * 8u + 0x144u; // 0x4e337a .. 0x4e3380
        }
    }
    else {
        Branch(7);
        if (type != 0x44) { // 0x4e338b
            Branch(8);
            return 0;
        }
        Branch(9);
        const u32 rb = static_cast<u32>(b) * kEncounterRecord; // 0x4e3391 .. 0x4e3399
        if (Byte(kFigureTable + kEncounterTypeOffset + rb) != 0x45) {             // 0x4e33a3
            Branch(10);
            return 0;
        }
        Branch(11);
        const u32 first = Byte(kFigureTable + kEncounterSubtypeOffset + ra);        // 0x4e33a7
        id = Byte(kFigureTable + kEncounterSubtypeOffset + rb) + first * 8u + 0xc4u; // 0x4e33af .. 0x4e33b5
    }
    // 0x4e33bf (the number is -1): its taken side is not reachable, each number above is a sum of bytes and a
    // constant of 0 or more. That side has no mark.
    if (id == 0xffffffffu) {
        return 0;
    }
    Branch(12);
    Show(0x3e9, S(id)); // 0x4e33c1
    return 0;
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Effect;
using core::reimpl::NoReturn;
using core::reimpl::Once;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Twice;
using core::reimpl::Value;

namespace {

const Region kRedrawWrites[] = {{kScreenRedraw, 1}};

// The posting function's three arguments are plain numbers (the warning, its value, a zero).
const Callee kShowCallees[] = {Effect(kCityWarningShow, Cdecl(3), Value, Value, Value)};
const Callee kPopularityCallees[] = {Effect(kCityWarningShow, Cdecl(3), Value, Value, Value),
                                     Twice(kPopularityReasonCheck1),
                                     Twice(kPopularityReasonCheck2),
                                     Twice(kPopularityReasonCheck3),
                                     Twice(kPopularityReasonCheck4),
                                     Twice(kPopularityReasonCheck5),
                                     Twice(kPopularityReasonCheck6)};

} // namespace

const Replaced kCityWarningCheckFood{"city_warning_check_food", 0x523710, {0x83, 0x3d, 0x2c, 0x5e, 0x66, 0x00, 0x01, 0x74},
                                     Cdecl(1), Once(&CityWarningCheckFood), NoReturn(), Calls(kShowCallees),
                                     Branches(10)};
const Replaced kCityWarningCheckUnrest{"city_warning_check_unrest", 0x5247a0,
                                       {0xa1, 0x44, 0xb5, 0xfe, 0x00, 0x05, 0x76, 0xff},
                                       Cdecl(1), Once(&CityWarningCheckUnrest), NoReturn(), Calls(kShowCallees),
                                       Branches(12)};
const Replaced kCityWarningCheckHygiene{"city_warning_check_hygiene", 0x5246b0,
                                        {0x8a, 0x44, 0x24, 0x08, 0x56, 0x8b, 0x35, 0x70},
                                        Cdecl(2), Once(&CityWarningCheckHygiene, kRedrawWrites), NoReturn(),
                                        Calls(kShowCallees), Branches(17)};
const Replaced kCityWarningCheckPopularity{"city_warning_check_popularity", 0x524580,
                                           {0x8b, 0x0d, 0x88, 0xaf, 0xfe, 0x00, 0xb8, 0x67},
                                           Cdecl(0), Once(&CityWarningCheckPopularity, kRedrawWrites), NoReturn(),
                                           Calls(kPopularityCallees), Branches(36)};
const Replaced kFigureWarningEncounter{"figure_warning_encounter", 0x4e3310,
                                       {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x0f, 0x8e},
                                       Cdecl(2), Once(&FigureWarningEncounter), NoReturn(), Calls(kShowCallees),
                                       Branches(13)};

} // namespace zeus::reimpl
