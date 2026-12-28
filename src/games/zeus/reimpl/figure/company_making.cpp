// The companies of soldiers of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) made and taken away, written from the disassembly
// (0x4dda00, 0x4de980).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/company_making.h"

#include "games/zeus/reimpl/city/soldiers_count.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/legion_figure_jobs.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::EntryRegisters;
using core::reimpl::Function;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;
using core::site::Function;

namespace {

using namespace records;

using NoneFn = int(__cdecl *)();
using OneFn = int(__cdecl *)(int);

// 0x5248d0 (company): out of the list of the selected ones (0x7818e4), whose count goes down also when it was not in it.
const core::site::Site kCompanyDeselectSite{"company_deselect", 0x5248d0,
                                            {0x8b, 0x54, 0x24, 0x04, 0x33, 0xc9, 0xb8, 0xe4}};

constexpr u32 kFoundY = 0xf13940, kFoundX = 0xf13944;
constexpr u32 kAllCompanies = 0xfeb43c;
constexpr s32 kLastForBuildings = 20;
constexpr int kStandard = 0xe;

} // namespace

// 0x4dda00. The loop looks at a company before it asks for the end (no marks for not entering it). Marks: 0, 1 the
// company is free (0x4dda18); 2, 3 not the last yet (0x4dda25); 4, 5 no figure made (0x4ddb1b).
int __cdecl CompanyCreateForBuilding(int building, int kind)
{
    Function<NoneFn>(kFormationLegionTotals)(); // 0x4dda01
    Function<NoneFn>(kPalaceRoadTileSite)();    // 0x4dda06
    s32 n = 1;
    while (true) {
        if (Byte(CompanyAt(n)) == 0) { // 0x4dda15
            Branch(0);
            break;
        }
        Branch(1);
        ++n;
        if (n <= kLastForBuildings) { // 0x4dda20
            Branch(2);
        }
        else {
            Branch(3);
            return 0;
        }
    }
    const u32 at = CompanyAt(n);
    SetByte(at + 0x00, 1); // 0x4dda41
    SetByte(at + 0x42, 1);
    SetByte(at + 0x01, 1);
    SetWord(at + 0x04, U(kind));
    SetWord(at + 0x06, U(building));
    SetWord(at + 0x2a, 1);
    SetWord(at + 0x2c, 0x32);
    SetByte(at + 0x03, 1);
    SetWord(at + 0x82, 0xffff);
    SetByte(at + 0x77, 0);
    SetByte(at + 0x02, U(n) - 1u); // 0x4ddaa0
    const u32 home = BuildingAt(building);
    const u16 x = Word(home + 6), y = Word(home + 8);
    SetWord(at + 0x2e, x); // 0x4ddab4
    SetWord(at + 0x30, y);
    SetWord(at + 0x32, x);
    const u16 foundY = Word(kFoundY);
    SetWord(at + 0x34, y);
    const u16 foundX = Word(kFoundX);
    SetWord(at + 0x36, foundX); // 0x4ddade
    const u8 owner = Byte(home + 1);
    SetWord(at + 0x38, foundY);
    SetWord(at + 0x80, 0);
    SetWord(at + 0x7e, 0);
    const s32 made = Function<FigureCreateFn>(kFigureCreateSite)(owner, kStandard, 0, 0, 0, 1); // 0x4ddb11
    if (made == 0) {                                                                            // 0x4ddb1b
        Branch(4);
    }
    else {
        Branch(5);
        const u32 standard = FigureAt(made);
        SetWord(standard + 0x5a, U(building));
        SetWord(standard + 0x60, U(n));
    }
    SetWord(at + 0x40, U(made)); // 0x4ddb36
    const u32 all = Dword(kAllCompanies);
    SetByte(at + 0x90, 0);
    SetByte(at + 0x91, 0);
    SetByte(at + 0x92, 0);
    SetByte(at + 0x98, 0);
    SetByte(at + 0x93, 1);
    SetDword(kAllCompanies, all + 1u); // 0x4ddb66
    return n;
}

// 0x4de980. Marks: 0, 1 the number is 0 or less (0x4de989); 2, 3 the company is not in use (0x4de9a4); 4, 5 it has no
// standard (0x4de9cc); 6, 7 it is not among the selected ones (0x4de9df).
int __cdecl CompanyRemove(int company)
{
    const u32 entry = EntryRegisters().eax;
    if (company <= 0) { // 0x4de989
        Branch(0);
        return S(entry);
    }
    Branch(1);
    const u32 at = CompanyAt(company);
    const u8 state = Byte(at); // 0x4de996
    if (state == 0) {
        Branch(2);
        return S(WithLow(entry, state));
    }
    Branch(3);
    const s32 building = SignedWord(at + 0x06); // 0x4de9a6
    const s32 standard = SignedWord(at + 0x40);
    SetWord(BuildingAt(building) + 0x50, 0); // 0x4de9c2
    if (standard == 0) {
        Branch(4);
    }
    else {
        Branch(5);
        Function<FigureDeleteFn>(kFigureDeleteSite)(standard); // 0x4de9cf
    }
    if (Byte(at + 0x92) == 0) { // 0x4de9d7
        Branch(6);
    }
    else {
        Branch(7);
        Function<OneFn>(kCompanyDeselectSite)(company); // 0x4de9e2
    }
    for (u32 k = 0; k < ::zeus::kArmyTable.size; k += 4) { // 0x4de9f1
        SetDword(at + k, 0);
    }
    return Function<NoneFn>(kFormationLegionTotals)(); // 0x4de9f3
}

namespace {

// What 0x4ddd70 writes of the city's counts (the companies' position lies in their whole records).
#define COMPANY_COUNTS {0xfeb43c, 16}, {0xfeb4f4, 4}, {0xfeb538, 12}, {0xfe6a74, 4}

const Region kCreateWrites[] = {ZEUS_FIGURE_CREATE_WRITES, COMPANY_COUNTS, kFoundTileWrites,
                                kModelBuildingWrites, CompanyField(0, ::zeus::kArmyTable.size)};
const Callee kCreateCallees[] = {Ours(kFormationLegionTotals), Twice(kPalaceRoadTileSite), Twice(kFigureCreateSite)};

// The word before the building table is the original's +0x50 of a building -1. In the larger layout it lies between
// two tables that moved, at no address of the game's: it cannot be named there.
const Region kRemoveWrites[] = {ZEUS_FIGURE_DELETE_WRITES, COMPANY_COUNTS, BuildingField(0x50, 2),
                                CompanyField(0, ::zeus::kArmyTable.size), {0x92e658 - 0x118 + 0x50, 2},
                                {0x7818e4, 20 * 4}, {0x782884, 4}};
const Callee kRemoveCallees[] = {Ours(kFormationLegionTotals), Twice(kFigureDeleteSite), Twice(kCompanyDeselectSite)};

#undef COMPANY_COUNTS

} // namespace

const Replaced kCompanyCreateForBuilding{"company_create", 0x4dda00, {0x53, 0xe8, 0x6a, 0x03, 0x00, 0x00, 0xe8, 0x35},
                                         Cdecl(2), Stateful(&CompanyCreateForBuilding, kCreateWrites),
                                         Calls(kCreateCallees), Branches(6)};
const Replaced kCompanyRemove{"company_remove", 0x4de980, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x85},
                              Cdecl(1), Stateful(&CompanyRemove, kRemoveWrites), Calls(kRemoveCallees), Branches(8)};

} // namespace zeus::reimpl
