// The walkers the six buildings of learning of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) send out, written from the disassembly (0x432960,
// 0x432b00, 0x432cb0, 0x432e60, 0x433010, 0x433170).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. ecx, edx and the flags are not reproduced.
//
// The order of the tests differs from one to the other, and with it what is written before one of them ends the call.
#include "games/zeus/reimpl/figure/school_walkers.h"

#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/storage_goods.h"

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;
using core::site::Function;

namespace {

using namespace records;

using RoadAccessFn = int(__cdecl *)(int x, int y, int size);
using BuildingCostFn = int(__cdecl *)(int type, int column);

constexpr u32 kFoundY = 0xf13940, kFoundX = 0xf13944; // the road tile 0x4a3b40 found
constexpr u32 kTypeForbidden = 0xef60b0;              // a byte a building type
constexpr u32 kRoadForbidden = 0xef6163;              // ... that of the type 0xb3
constexpr int kWorkersColumn = 5;

// The building's fields, from its record's start.
constexpr u32 kOwner = 0x01, kSize = 0x03, kTileX = 0x06, kTileY = 0x08, kType = 0x10, kReach = 0x18;
constexpr u32 kLastSent = 0x2a, kDays = 0x32, kWorkers = 0x40, kOut = 0xa8, kSupplied = 0xa9, kProblem = 0xd3;
constexpr u32 kIdle = 0xda, kBlessed = 0xdb;
// The figure's.
constexpr u32 kAction = 0x38, kHome = 0x5a;
constexpr u32 kRoaming = 0x0a, kGoing = 0x06;

int RoadBeside(u32 at)
{
    const s32 y = SignedWord(at + kTileY);
    const s32 x = SignedWord(at + kTileX);
    const u32 size = Byte(at + kSize);
    return Function<RoadAccessFn>(kRoadAccessSite)(x, y, S(size));
}
s32 WorkersNeeded(u32 at)
{
    return Function<BuildingCostFn>(kBuildingCostSite)(SignedWord(at + kType), kWorkersColumn);
}
// How much of its workers it has. needed: above 0.
s32 Percent(u32 at, s32 needed)
{
    return S(U(SignedWord(at + kWorkers)) * 100u) / needed;
}
int MakeFigure(u32 at, int kind, bool startAgain)
{
    const s32 y = S(Dword(kFoundY));
    const s32 x = S(Dword(kFoundX));
    if (startAgain) { // (between the two reads and the third, as the original has it)
        SetByte(at + kDays, 0);
    }
    const u32 owner = Byte(at + kOwner);
    return Function<FigureCreateFn>(kFigureCreateSite)(S(owner), kind, x, y, 0, 1);
}

// The limits for 100, 75, 50, 25 and 1 percent of the workers and more; below that nobody is sent.
constexpr s32 kAstronomerLimits[5] = {8, 15, 30, 50, 100};
constexpr s32 kInventorLimits[5] = {3, 7, 15, 29, 44};
constexpr s32 kCuratorLimits[5] = {3, 7, 15, 29, 44};

// 0x432b00, 0x432e60 and 0x433170: the same instructions, but for the limits and the figure's kind. Marks (the
// addresses in this order): 0, 1 +0x18 above 0 (0x432b1d, 0x432e7d, 0x43318d); 2, 3 no road (0x432b49, 0x432ea9,
// 0x4331b9); 4, 5 0xef6163 not 0 (0x432b56, 0x432eb6, 0x4331c6); 6, 7 the type's byte 0 (0x432b6b, 0x432ecb,
// 0x4331db); 8, 9 +0xa9 is 0 (0x432b7c, 0x432edc, 0x4331ec); 10, 11 not blessed (0x432b8f, 0x432eef, 0x4331ff); 12, 13
// enough are out (0x432ba0, 0x432f00, 0x433210); 14, 15 +0xda not 0 (0x432bae, 0x432f0e, 0x43321e); 16, 17 it needs no
// workers (0x432bca, 0x432f2a, 0x43323a); 18 .. 27 the limits (0x432be6, 0x432bf2, 0x432bfe, 0x432c0a, 0x432c16;
// 0x432f46, 0x432f52, 0x432f5e, 0x432f6a, 0x432f76; 0x433256, 0x433262, 0x43326e, 0x43327a, 0x433286); 28, 29 not yet
// (0x432c36, 0x432f96, 0x4332a6); 30, 31 no figure made (0x432c65, 0x432fc5, 0x4332d5).
int SendSupplied(int building, const s32 *limits, int kind)
{
    const u32 at = BuildingAt(building);
    if (SignedWord(at + kReach) > 0) {
        Branch(0);
    }
    else {
        Branch(1);
        SetByte(at + kProblem, 2);
    }
    const int road = RoadBeside(at);
    if (road == 0) {
        Branch(2);
        return 0;
    }
    Branch(3);
    const u32 forbidden = Byte(kRoadForbidden);
    if (forbidden != 0) {
        Branch(4);
        return S(WithLow(U(road), forbidden));
    }
    Branch(5);
    const s32 type = SignedWord(at + kType);
    if (FixedByte(kTypeForbidden + U(type)) == 0) {
        Branch(6);
    }
    else {
        Branch(7);
        SetByte(at + kSupplied, 0);
    }
    const u32 supplied = Byte(at + kSupplied);
    if (supplied == 0) {
        Branch(8);
        return S(WithLow(U(type), supplied));
    }
    Branch(9);
    s32 most = 1;
    if (Byte(at + kBlessed) == 0) {
        Branch(10);
    }
    else {
        Branch(11);
        most = 2;
    }
    if (S(Byte(at + kOut)) >= most) {
        Branch(12);
        return most;
    }
    Branch(13);
    const u32 idle = Byte(at + kIdle);
    if (idle != 0) {
        Branch(14);
        return S(WithLow(U(most), idle));
    }
    Branch(15);
    const s32 needed = WorkersNeeded(at);
    if (needed <= 0) {
        Branch(16);
        return needed;
    }
    Branch(17);
    const s32 percent = Percent(at, needed);
    s32 limit;
    if (percent >= 100) {
        Branch(19);
        limit = limits[0];
    }
    else if (Branch(18); percent >= 75) {
        Branch(21);
        limit = limits[1];
    }
    else if (Branch(20); percent >= 50) {
        Branch(23);
        limit = limits[2];
    }
    else if (Branch(22); percent >= 25) {
        Branch(25);
        limit = limits[3];
    }
    else if (Branch(24); percent >= 1) {
        Branch(27);
        limit = limits[4];
    }
    else {
        Branch(26);
        return percent;
    }
    const u32 days = (Byte(at + kDays) + 1u) & 0xffu;
    SetByte(at + kDays, days);
    if (S(days) <= limit) {
        Branch(28);
        return S(days);
    }
    Branch(29);
    const int made = MakeFigure(at, kind, true);
    if (made == 0) {
        Branch(30);
        return 0;
    }
    Branch(31);
    const u32 figure = FigureAt(made);
    SetWord(at + kLastSent, U(made));
    SetByte(figure + kAction, kRoaming);
    SetWord(figure + kHome, U(building));
    const int went = Function<FigureStartRoamingFn>(kFigureStartRoamingSite)(made);
    const u32 out = Byte(at + kOut) + 1u; // read after the call
    SetByte(at + kOut, out);
    return S(WithLow(U(went), out));
}

} // namespace

// 0x432960. Marks: 0, 1 +0x18 above 0 (0x43297f); 2, 3 no road (0x4329ab); 4, 5 0xef6163 not 0 (0x4329b8); 6, 7 not
// blessed (0x4329cb); 8, 9 the type's byte not 0 (0x4329e3), asked only then; 10, 11 +0xda not 0 (0x4329f1); 12, 13 it
// needs no workers (0x432a0d); 14 .. 23 the limits (0x432a29, 0x432a35, 0x432a41, 0x432a4d, 0x432a59); 24, 25 not yet
// (0x432a7f); 26, 27 enough are out (0x432a92), asked after the count went back to 0; 28, 29 no figure made (0x432abc).
int __cdecl BibliothekeSendScholar(int building)
{
    const u32 at = BuildingAt(building);
    if (SignedWord(at + kReach) > 0) { // 0x432977
        Branch(0);
    }
    else {
        Branch(1);
        SetByte(at + kProblem, 2);
    }
    const int road = RoadBeside(at); // 0x4329a1
    if (road == 0) {
        Branch(2);
        return 0;
    }
    Branch(3);
    const u32 forbidden = Byte(kRoadForbidden); // 0x4329b1
    if (forbidden != 0) {
        Branch(4);
        return S(WithLow(U(road), forbidden));
    }
    Branch(5);
    u32 eax = U(road); // (its low byte does not matter from here on)
    s32 most = 2;
    if (Byte(at + kBlessed) == 0) { // 0x4329be
        Branch(6);
        most = 1;
        const s32 type = SignedWord(at + kType); // 0x4329d4
        if (FixedByte(kTypeForbidden + U(type)) != 0) {
            Branch(8);
            return type;
        }
        Branch(9);
        eax = U(type);
    }
    else {
        Branch(7);
    }
    const u32 idle = Byte(at + kIdle); // 0x4329e9
    if (idle != 0) {
        Branch(10);
        return S(WithLow(eax, idle));
    }
    Branch(11);
    const s32 needed = WorkersNeeded(at); // 0x432a01
    if (needed <= 0) {
        Branch(12);
        return needed;
    }
    Branch(13);
    const s32 percent = Percent(at, needed); // 0x432a24
    s32 chosen;
    if (percent >= 100) {
        Branch(15);
        chosen = 8;
    }
    else if (Branch(14); percent >= 75) {
        Branch(17);
        chosen = 10;
    }
    else if (Branch(16); percent >= 50) {
        Branch(19);
        chosen = 20;
    }
    else if (Branch(18); percent >= 25) {
        Branch(21);
        chosen = 35;
    }
    else if (Branch(20); percent >= 1) {
        Branch(23);
        chosen = 60;
    }
    else {
        Branch(22);
        return percent;
    }
    const u32 days = (Byte(at + kDays) + 1u) & 0xffu; // 0x432a64
    const s32 limit = chosen / 2;
    SetByte(at + kDays, days);
    if (S(days) <= limit) { // 0x432a7d
        Branch(24);
        return limit;
    }
    Branch(25);
    SetByte(at + kDays, 0);            // 0x432a83
    if (S(Byte(at + kOut)) >= most) { // 0x432a8a
        Branch(26);
        return limit;
    }
    Branch(27);
    const int made = MakeFigure(at, 0x48, false); // 0x432ab0
    if (made == 0) {
        Branch(28);
        return 0;
    }
    Branch(29);
    const u32 figure = FigureAt(made);
    SetByte(figure + kAction, kRoaming);                                            // 0x432aca
    const int went = Function<FigureStartRoamingFn>(kFigureStartRoamingSite)(made); // 0x432ad1
    SetWord(at + kLastSent, U(made));                                               // 0x432ad6
    const u32 out = Byte(at + kOut) + 1u;
    SetWord(figure + kHome, U(building)); // 0x432ae8: only now
    SetByte(at + kOut, out);
    return S(WithLow(U(went), out));
}

// 0x432b00. Marks: 0 .. 31 those of SendSupplied.
int __cdecl ObservatorySendAstronomer(int building)
{
    return SendSupplied(building, kAstronomerLimits, 0x49);
}

// 0x432e60. Marks: 0 .. 31 those of SendSupplied.
int __cdecl LaboratorySendInventor(int building)
{
    return SendSupplied(building, kInventorLimits, 0x4a);
}

// 0x433170. Marks: 0 .. 31 those of SendSupplied.
int __cdecl MuseumSendCurator(int building)
{
    return SendSupplied(building, kCuratorLimits, 0x4b);
}

// 0x432cb0. Marks: 0, 1 +0x18 above 0 (0x432ccd); 2, 3 no road (0x432cf9); 4, 5 +0xda not 0 (0x432d07); 6, 7 it needs
// no workers (0x432d23); 8 .. 17 the limits (0x432d3f, 0x432d4b, 0x432d57, 0x432d63, 0x432d6f); 18, 19 the type's byte
// not 0 (0x432d89); 20, 21 0xef6163 not 0 (0x432d96); 22, 23 not yet (0x432db1); 24, 25 the first figure not made
// (0x432de4); 26, 27 the second not made (0x432e25), tried all the same.
int __cdecl UniversitySendTrainees(int building)
{
    const u32 at = BuildingAt(building);
    if (SignedWord(at + kReach) > 0) { // 0x432cc5
        Branch(0);
    }
    else {
        Branch(1);
        SetByte(at + kProblem, 2);
    }
    const int road = RoadBeside(at); // 0x432cef
    if (road == 0) {
        Branch(2);
        return 0;
    }
    Branch(3);
    const u32 idle = Byte(at + kIdle); // 0x432cff
    if (idle != 0) {
        Branch(4);
        return S(WithLow(U(road), idle));
    }
    Branch(5);
    const s32 needed = WorkersNeeded(at); // 0x432d17
    if (needed <= 0) {
        Branch(6);
        return needed;
    }
    Branch(7);
    const s32 percent = Percent(at, needed); // 0x432d3a
    s32 limit;
    if (percent >= 100) {
        Branch(9);
        limit = 8;
    }
    else if (Branch(8); percent >= 75) {
        Branch(11);
        limit = 15;
    }
    else if (Branch(10); percent >= 50) {
        Branch(13);
        limit = 30;
    }
    else if (Branch(12); percent >= 25) {
        Branch(15);
        limit = 50;
    }
    else if (Branch(14); percent >= 1) {
        Branch(17);
        limit = 100;
    }
    else {
        Branch(16);
        return percent;
    }
    const s32 type = SignedWord(at + kType); // 0x432d7a
    const u32 typeForbidden = FixedByte(kTypeForbidden + U(type));
    if (typeForbidden != 0) {
        Branch(18);
        return S(WithLow(U(percent), typeForbidden));
    }
    Branch(19);
    const u32 forbidden = Byte(kRoadForbidden); // 0x432d8f
    if (forbidden != 0) {
        Branch(20);
        return S(WithLow(U(percent), forbidden));
    }
    Branch(21);
    const u32 days = (Byte(at + kDays) + 1u) & 0xffu; // 0x432d9c
    SetByte(at + kDays, days);
    if (S(days) <= limit) { // 0x432daf
        Branch(22);
        return S(days);
    }
    Branch(23);
    const int first = MakeFigure(at, 0x4b, true); // 0x432dda
    if (first == 0) {
        Branch(24);
    }
    else {
        Branch(25);
        const u32 trainee = FigureAt(first);
        SetByte(trainee + kAction, kGoing); // 0x432df1
        SetWord(trainee + kHome, U(building));
    }
    const int second = MakeFigure(at, 0x49, false); // 0x432e1b: the place and the owner read again
    if (second == 0) {
        Branch(26);
        return 0;
    }
    Branch(27);
    const u32 trainee = FigureAt(second);
    SetWord(at + kLastSent, U(second)); // 0x432e2a
    const u32 out = Byte(at + kOut) + 1u;
    SetByte(trainee + kAction, kGoing); // 0x432e41
    SetWord(trainee + kHome, U(building));
    SetByte(at + kOut, out);
    return S(WithLow(U(second), out));
}

// 0x433010. Marks: 0, 1 +0x18 above 0 (0x43302d); 2, 3 no road (0x433059); 4, 5 +0xda not 0 (0x433067); 6, 7 it needs
// no workers (0x433083); 8 .. 17 the limits (0x43309f, 0x4330ab, 0x4330b7, 0x4330c3, 0x4330cf); 18, 19 not yet
// (0x4330ef); 20, 21 0xef6163 not 0 (0x4330f8) and 22, 23 the type's byte not 0 (0x433109), where the count stays past
// the limit; 24, 25 no figure made (0x433138).
int __cdecl InventorsWorkshopSendTrainee(int building)
{
    const u32 at = BuildingAt(building);
    if (SignedWord(at + kReach) > 0) { // 0x433025
        Branch(0);
    }
    else {
        Branch(1);
        SetByte(at + kProblem, 2);
    }
    const int road = RoadBeside(at); // 0x43304f
    if (road == 0) {
        Branch(2);
        return 0;
    }
    Branch(3);
    const u32 idle = Byte(at + kIdle); // 0x43305f
    if (idle != 0) {
        Branch(4);
        return S(WithLow(U(road), idle));
    }
    Branch(5);
    const s32 needed = WorkersNeeded(at); // 0x433077
    if (needed <= 0) {
        Branch(6);
        return needed;
    }
    Branch(7);
    const s32 percent = Percent(at, needed); // 0x43309a
    s32 limit;
    if (percent >= 100) {
        Branch(9);
        limit = 8;
    }
    else if (Branch(8); percent >= 75) {
        Branch(11);
        limit = 15;
    }
    else if (Branch(10); percent >= 50) {
        Branch(13);
        limit = 30;
    }
    else if (Branch(12); percent >= 25) {
        Branch(15);
        limit = 50;
    }
    else if (Branch(14); percent >= 1) {
        Branch(17);
        limit = 100;
    }
    else {
        Branch(16);
        return percent;
    }
    const u32 days = (Byte(at + kDays) + 1u) & 0xffu; // 0x4330da
    SetByte(at + kDays, days);
    if (S(days) <= limit) { // 0x4330ed
        Branch(18);
        return S(days);
    }
    Branch(19);
    const u32 forbidden = Byte(kRoadForbidden); // 0x4330f1
    if (forbidden != 0) {
        Branch(20);
        return S(WithLow(days, forbidden));
    }
    Branch(21);
    const s32 type = SignedWord(at + kType); // 0x4330fa
    const u32 typeForbidden = FixedByte(kTypeForbidden + U(type));
    if (typeForbidden != 0) {
        Branch(22);
        return S(WithLow(days, typeForbidden));
    }
    Branch(23);
    const int made = MakeFigure(at, 0x4a, true); // 0x43312e
    if (made == 0) {
        Branch(24);
        return 0;
    }
    Branch(25);
    const u32 trainee = FigureAt(made);
    SetWord(at + kLastSent, U(made)); // 0x43313d
    const u32 out = Byte(at + kOut) + 1u;
    SetByte(trainee + kAction, kGoing); // 0x433154
    SetWord(trainee + kHome, U(building));
    SetByte(at + kOut, out);
    return S(WithLow(U(made), out));
}

namespace {

// The square 0x4a3b40 finds, a new figure, and the building's own fields.
#define SCHOOL_WRITES                                                                                                  \
    ZEUS_FIGURE_CREATE_WRITES, kFoundTileWrites, BuildingField(kLastSent, 2), BuildingField(kDays, 1),                 \
        BuildingField(kProblem, 1)
// ... and what sending it off to roam writes: +0x34 of the building the figure names, for the scholar the building 0.
#define SCHOOL_ROAMING_WRITES kRoamingScratchWrites, kAgoraPairWrites, BuildingField(0x34, 1)

const Region kScholarWrites[] = {SCHOOL_WRITES, SCHOOL_ROAMING_WRITES, BuildingField(kOut, 1)};
const Region kSuppliedWrites[] = {SCHOOL_WRITES, SCHOOL_ROAMING_WRITES, BuildingField(kOut, 2)}; // and kSupplied
const Region kTraineeWrites[] = {SCHOOL_WRITES, BuildingField(kOut, 1)};
static_assert(kSupplied == kOut + 1, "the two bytes one after the other");

#undef SCHOOL_ROAMING_WRITES
#undef SCHOOL_WRITES

const Callee kRoamingCallees[] = {Twice(kRoadAccessSite), Twice(kBuildingCostSite), Twice(kFigureCreateSite),
                                  Twice(kFigureStartRoamingSite)};
const Callee kTraineeCallees[] = {Twice(kRoadAccessSite), Twice(kBuildingCostSite), Twice(kFigureCreateSite)};

} // namespace

const Replaced kBibliothekeSendScholar{"scholar_send", 0x432960, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57},
                                       Cdecl(1), Stateful(&BibliothekeSendScholar, kScholarWrites),
                                       Calls(kRoamingCallees), Branches(30)};
const Replaced kObservatorySendAstronomer{"astronomer_send", 0x432b00, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
                                          Cdecl(1), Stateful(&ObservatorySendAstronomer, kSuppliedWrites),
                                          Calls(kRoamingCallees), Branches(32)};
const Replaced kUniversitySendTrainees{"trainees_send", 0x432cb0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
                                       Cdecl(1), Stateful(&UniversitySendTrainees, kTraineeWrites),
                                       Calls(kTraineeCallees), Branches(28)};
const Replaced kLaboratorySendInventor{"inventor_send", 0x432e60, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
                                       Cdecl(1), Stateful(&LaboratorySendInventor, kSuppliedWrites),
                                       Calls(kRoamingCallees), Branches(32)};
const Replaced kInventorsWorkshopSendTrainee{"workshop_trainee", 0x433010,
                                             {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04}, Cdecl(1),
                                             Stateful(&InventorsWorkshopSendTrainee, kTraineeWrites),
                                             Calls(kTraineeCallees), Branches(26)};
const Replaced kMuseumSendCurator{"curator_send", 0x433170, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04}, Cdecl(1),
                                  Stateful(&MuseumSendCurator, kSuppliedWrites), Calls(kRoamingCallees), Branches(32)};

} // namespace zeus::reimpl
