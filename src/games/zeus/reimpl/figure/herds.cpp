// The herds of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from the disassembly (0x4df570, 0x4ddd30,
// 0x4f8e30).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken; the random numbers' own marks are random_draw.h's), reads and writes have the original's width, order
// and number, and eax is returned whole, also where it is only what the last instruction left. Only the random
// numbers' eight values are always written in the order of 0x4488c0: the copies here have other orders, and nothing
// reads them in between. ecx, edx and the flags are not reproduced. Two mistakes of the original are kept: the wolves'
// place is looked for with one table of steps and used with another, so the wolf stands on another tile than the one
// that was found free (but for the ninth step, the same in both); and what a new cow gets is written into the figure 0
// when no figure could be made.
#include "games/zeus/reimpl/figure/herds.h"

#include "games/zeus/reimpl/city/random_draw.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure/army_morale.h"
#include "games/zeus/reimpl/figure/army_recount.h"
#include "games/zeus/reimpl/figure/company_orders.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/figure_army_counts.h"
#include "games/zeus/reimpl/legion_figure_jobs.h"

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
using core::reimpl::Thiscall;
using core::reimpl::Twice;
using core::site::Function;

namespace {

using namespace records;

using NoneFn = int(__cdecl *)();
using AllowsFn = int(__cdecl *)(int terrain, int mode);
using CountThreeFn = int(__stdcall *)(int outA, int outB, int outC, int lastA, int lastB, int lastC);

// 0x500910: the attacking companies' turn (their targets, their counters and those of their events).
const core::site::Site kInvasionCountersDaySite{"invasion_counters_day", 0x500910,
                                                {0xa1, 0xd4, 0x57, 0xef, 0x00, 0x53, 0x33, 0xdb}};

constexpr u32 kEditorMode = 0x665e2c;
constexpr u32 kMapFirst = 0xda2f80;
constexpr u32 kTerrain = 0xcce128;       // a dword a tile
constexpr u32 kTileBuildings = 0xd26e98; // a word a tile

// The two kinds of herds: the figure's kind and the most animals of a herd (dwords; the low word of the kind and the
// low byte of the most are used). Then the byte that, not 0, keeps a wolf herd nobody is left of from growing back: 0
// in the exe.
constexpr u32 kBoarKind = 0x641f70, kBoarMost = 0x641f78, kWolfKind = 0x641fa0, kWolfMost = 0x641fa8;
constexpr u32 kWolvesDieOut = 0x641fac;

// Sixteen steps from a herd's place, each x and y (dwords): the places looked at, and those a wolf is put on.
constexpr u32 kLookSteps = 0x5f2518, kWolfSteps = 0x5f2418;
constexpr s32 kPlaces = 16;

// The company's fields and the figure's.
constexpr u32 kKind = 4, kCount = 0x28, kMost = 0x29, kX = 0x36, kY = 0x38, kOwn = 0x42, kHerd = 0x69, kWait = 0x75;
constexpr u32 kBoarList = 0x7a, kEvent = 0x94;
constexpr u32 kFigByteB = 0xb, kFigX = 0x14, kFigY = 0x16, kFigWait = 0x36, kFigAction = 0x38, kFigWord5c = 0x5c;
constexpr u32 kFigCompany = 0x60, kFigByte92 = 0x92, kFigFlags = 0x10c, kFigMonth = 0x13c;

constexpr u32 kWaitCalls = 0x1a;
constexpr u32 kWildAction = 0x13;

struct Place {
    bool found;
    u32 step; // which of the sixteen
    u32 eax;  // the last answer of 0x569d90
};
struct Look {
    u32 tile, eax;
};

// Whether the terrain allows an animal on the tile (0x569d90); mode: 0 a wolf, 1 a boar.
u32 Allowed(u32 tile, int mode)
{
    return U(Function<AllowsFn>(kTerrainAllows)(S(FixedDword(kTerrain + tile * 4)), mode));
}
u32 BuildingOnTile(u32 tile)
{
    return FixedWord(kTileBuildings + tile * 2);
}
// The tile that many a step from the herd's place, and what the terrain says to it. The tile is not checked.
Look LookAt(u32 herd, u32 step, int mode)
{
    const u32 y = Dword(kLookSteps + step * 8 + 4) + U(SignedWord(herd + kY));
    const u32 x = U(SignedWord(herd + kX));
    u32 tile = Dword(kLookSteps + step * 8) + y * 228u;
    tile += Dword(kMapFirst) + x;
    return {tile, Allowed(tile, mode)};
}

// The two searches (0x4df6f7 .. 0x4df780, 0x4df99d .. 0x4dfa22): from the step the random number says, the first of
// sixteen whose tile the terrain allows and no building stands on. The question is asked a second time for the tile
// found, and for the last one tried when the loop ran out with no building on it: that one the terrain had refused, so
// the answer is no again. The original then still looks whether all sixteen were tried, which cannot be so there
// (after the sixteenth the loop is left with a refused tile): the side that is reached has a mark, the other has none.
Place WolvesPlace(u32 herd)
{
    u32 step = Dword(kRandom15) & 0xfu;
    Look look;
    s32 tries = 0;
    while (true) {
        look = LookAt(herd, step, 0); // 0x4df72f
        if (static_cast<u8>(look.eax) == 0) { // 0x4df739
            Branch(26);
        }
        else {
            Branch(27);
            if (BuildingOnTile(look.tile) == 0) { // 0x4df744
                Branch(28);
                break;
            }
            Branch(29);
        }
        ++step;
        if (S(step) < kPlaces) { // 0x4df74a
            Branch(30);
        }
        else {
            Branch(31);
            step = 0;
        }
        ++tries;
        if (tries < kPlaces) { // 0x4df752
            Branch(32);
            continue;
        }
        Branch(33);
        if (BuildingOnTile(look.tile) != 0) { // 0x4df75d
            Branch(34);
            return {false, step, look.eax};
        }
        Branch(35);
        break;
    }
    const u32 again = Allowed(look.tile, 0); // 0x4df76d
    if (static_cast<u8>(again) == 0) { // 0x4df777
        Branch(36);
        return {false, step, again};
    }
    Branch(37);
    if (tries >= kPlaces) { // 0x4df780: never (no mark; kept as the original has it)
        return {false, step, again};
    }
    Branch(70);
    return {true, step, again};
}
Place BoarsPlace(u32 herd)
{
    u32 step = Dword(kRandom15) & 0xfu;
    Look look;
    s32 tries = 0;
    while (true) {
        look = LookAt(herd, step, 1); // 0x4df9d5
        if (static_cast<u8>(look.eax) == 0) { // 0x4df9df
            Branch(56);
        }
        else {
            Branch(57);
            if (BuildingOnTile(look.tile) == 0) { // 0x4df9ea
                Branch(58);
                break;
            }
            Branch(59);
        }
        ++step;
        if (S(step) < kPlaces) { // 0x4df9f0
            Branch(60);
        }
        else {
            Branch(61);
            step = 0;
        }
        ++tries;
        if (tries < kPlaces) { // 0x4df9f8
            Branch(62);
            continue;
        }
        Branch(63);
        if (BuildingOnTile(look.tile) != 0) { // 0x4dfa03
            Branch(64);
            return {false, step, look.eax};
        }
        Branch(65);
        break;
    }
    const u32 again = Allowed(look.tile, 1); // 0x4dfa13
    if (static_cast<u8>(again) == 0) { // 0x4dfa1d
        Branch(66);
        return {false, step, again};
    }
    Branch(67);
    if (tries >= kPlaces) { // 0x4dfa22: never (no mark; kept as the original has it)
        return {false, step, again};
    }
    Branch(71);
    return {true, step, again};
}

} // namespace

// 0x4df570. The loop over the 99 companies is tested at its bottom (no marks for not entering it). The random numbers
// are three copies in the original: before each kind's search, and the direction of a new wolf. Marks: 0, 1 the editor
// (0x4df580); 2, 3 not in use (0x4df5c9); 4, 5 the city's own (0x4df5d2); 6, 7 +0x94 is set (0x4df5df); 8, 9 no herd
// (0x4df5ea); 10, 11 not wolves (0x4df5f2).
// Wolves: 12, 13 as many as there may be (0x4df609); 14, 15 a herd may come back from none (0x4df617); 16, 17 none left
// (0x4df61b); 18, 19 the wait is not over (0x4df62d); 20 .. 25 the random numbers (0x4df652, 0x4df68e, 0x4df698);
// 26, 27 the terrain refuses (0x4df739); 28, 29 no building (0x4df744); 30, 31 not past the last step (0x4df74a);
// 32, 33 not tried sixteen (0x4df752); 34, 35 a building on the last one (0x4df75d); 36, 37 the second time refused
// (0x4df777); 70 found before all were tried (0x4df780, one side only); 38 .. 43 the random numbers (0x4df7a1,
// 0x4df7e4, 0x4df7ee); 44, 45 no figure made (0x4df880).
// Boars: 46, 47 as many as there may be (0x4df8c1); 48, 49 the wait is not over (0x4df8d3); 50 .. 55 the random numbers
// (0x4df8f8, 0x4df934, 0x4df93e); 56 .. 67 and 71 their place, as the wolves' (0x4df9df, 0x4df9ea, 0x4df9f0, 0x4df9f8,
// 0x4dfa03, 0x4dfa1d; 0x4dfa22 one side only); 68, 69 no figure made (0x4dfa54).
int __cdecl FormationHerdSpawn()
{
    if (Dword(kEditorMode) == 1) { // 0x4df57e
        Branch(0);
        return 1;
    }
    Branch(1);
    const u32 wolfKind = Dword(kWolfKind); // 0x4df586
    const u32 boarKind = Dword(kBoarKind);
    const u32 boarMost = Dword(kBoarMost);
    const u32 wolfMost = Dword(kWolfMost);
    u32 eax = 1;
    for (s32 n = 1; n <= 99; ++n) {
        const u32 herd = CompanyAt(n);
        if (Byte(herd) != 1) { // 0x4df5c5
            Branch(2);
            continue;
        }
        Branch(3);
        if (Byte(herd + kOwn) != 0) { // 0x4df5cf
            Branch(4);
            continue;
        }
        Branch(5);
        eax = Dword(herd + kEvent); // 0x4df5d8
        if (eax != 0) {
            Branch(6);
            continue;
        }
        Branch(7);
        const u8 which = Byte(herd + kHerd); // 0x4df5e5
        eax = which;
        if (which == 0) {
            Branch(8);
            continue;
        }
        Branch(9);
        if (which != 1) { // 0x4df5f0
            Branch(10);
            eax = static_cast<u16>(boarKind);
            SetWord(herd + kKind, boarKind); // 0x4df8b7
            SetByte(herd + kMost, boarMost);
            if (Byte(herd + kCount) >= static_cast<u8>(boarMost)) { // 0x4df8be
                Branch(46);
                continue;
            }
            Branch(47);
            const u8 waited = static_cast<u8>(Byte(herd + kWait) + 1u);
            eax = WithLow(eax, waited);
            SetByte(herd + kWait, waited); // 0x4df8ce
            if (waited <= kWaitCalls) {
                Branch(48);
                continue;
            }
            Branch(49);
            SetByte(herd + kWait, 0); // 0x4df8e4
            RandomDraw(50);
            const Place place = BoarsPlace(herd);
            eax = place.eax;
            if (!place.found) {
                continue;
            }
            const u32 y = Dword(kLookSteps + place.step * 8 + 4) + U(SignedWord(herd + kY)); // 0x4dfa24
            const s32 kind = SignedWord(herd + kKind);
            const u32 x = Dword(kLookSteps + place.step * 8) + U(SignedWord(herd + kX));
            const s32 made = Function<FigureCreateFn>(kFigureCreateSite)(kind, kind, S(x), S(y), 0, 1); // 0x4dfa4a
            eax = U(made);
            if (made == 0) { // 0x4dfa52
                Branch(68);
                continue;
            }
            Branch(69);
            const u32 boar = FigureAt(made);
            const u8 list = Byte(herd + kBoarList); // 0x4dfa63, after the call
            eax = WithLow(eax, list);
            SetByte(boar + kFigAction, kWildAction);
            SetWord(boar + kFigCompany, U(n));
            SetWord(boar + kFigWait, 0xa);
            SetByte(boar + kFigByteB, list);
            SetWord(boar + kFigWord5c, 0x708); // 0x4dfa86
            continue;
        }
        Branch(11);
        eax = static_cast<u16>(wolfKind);
        SetWord(herd + kKind, wolfKind); // 0x4df5fd
        SetByte(herd + kMost, wolfMost);
        const u8 count = Byte(herd + kCount); // 0x4df604
        eax = WithLow(eax, count);
        if (count >= static_cast<u8>(wolfMost)) {
            Branch(12);
            continue;
        }
        Branch(13);
        if (Byte(kWolvesDieOut) == 0) { // 0x4df60f
            Branch(14);
        }
        else {
            Branch(15);
            if (count == 0) { // 0x4df619
                Branch(16);
                continue;
            }
            Branch(17);
        }
        const u8 waited = static_cast<u8>(Byte(herd + kWait) + 1u);
        eax = WithLow(eax, waited);
        SetByte(herd + kWait, waited); // 0x4df628
        if (waited <= kWaitCalls) {
            Branch(18);
            continue;
        }
        Branch(19);
        SetByte(herd + kWait, 0); // 0x4df63e
        RandomDraw(20);
        const Place place = WolvesPlace(herd);
        eax = place.eax;
        if (!place.found) {
            continue;
        }
        RandomDraw(38); // 0x4df786
        const s32 direction = S(Dword(kRandom15) & 7u);
        const u32 y = Dword(kWolfSteps + place.step * 8 + 4) + U(SignedWord(herd + kY)); // 0x4df83e
        const u32 x = Dword(kWolfSteps + place.step * 8) + U(SignedWord(herd + kX));
        const s32 kind = SignedWord(herd + kKind);
        const s32 made =
            Function<FigureCreateFn>(kFigureCreateSite)(kind, kind, S(x), S(y), direction, 1); // 0x4df876
        eax = U(made);
        if (made == 0) { // 0x4df87e
            Branch(44);
            continue;
        }
        Branch(45);
        const u32 wolf = FigureAt(made);
        SetByte(wolf + kFigAction, kWildAction); // 0x4df896
        SetWord(wolf + kFigCompany, U(n));
        SetWord(wolf + kFigWait, 0xa);
    }
    return S(eax);
}

// 0x4ddd30. Marks: 0, 1 not the first half (0x4ddd37, 0 the jump taken); 2, 3 the same again (0x4ddd4f); 4, 5 not the
// second half (0x4ddd64). It ends in a jump into 0x4df570, whose eax is so its own.
int __cdecl FormationUpdateAll(int half)
{
    if (half != 0) { // 0x4ddd35
        Branch(0);
    }
    else {
        Branch(1);
        Function<NoneFn>(kFormationLegionTotals)(); // 0x4ddd39
        Function<NoneFn>(kArmiesRecount)();         // 0x4ddd3e
    }
    Function<NoneFn>(kFormationUpdateDirections)(); // 0x4ddd43
    Function<NoneFn>(kLegionDamageDecrease)();      // 0x4ddd48
    if (half != 0) {                                // 0x4ddd4d
        Branch(2);
    }
    else {
        Branch(3);
        Function<NoneFn>(kArmiesMoraleDay)(); // 0x4ddd51
    }
    Function<NoneFn>(kLegionMaxFiguresSet)();   // 0x4ddd56
    Function<NoneFn>(kCompaniesTimersUpdate)(); // 0x4ddd5b
    if (half != 1) {                            // 0x4ddd60
        Branch(4);
    }
    else {
        Branch(5);
        Function<NoneFn>(kInvasionCountersDaySite)(); // 0x4ddd66
    }
    return Function<NoneFn>(kFormationHerdSpawn)(); // 0x4ddd6b
}

namespace {

constexpr int kGoatKind = 0x32, kSheepKind = 0x31, kCowKind = 0x4c;
constexpr u32 kSheepfolds = 0x91eb90, kGoatPens = 0x91eb68, kCorrals = 0x91ebb8; // dwords: how many buildings
constexpr u32 kMonth = 0x91ec08;

constexpr u32 kSentAway = 4; // the action of an animal that leaves

// A local's address as the game's functions take it.
int AddressOf(const volatile u32 *local)
{
    return S(static_cast<u32>(reinterpret_cast<std::uintptr_t>(local)) - core::site::g_imageShift);
}

// The number just drawn is one of the hundredth part that has a young one born.
bool OneInHundred()
{
    return S(Dword(kRandom15)) % 100 < 1;
}

// A new animal where the last one of its kind is.
s32 Birth(int kind, u32 last)
{
    const u32 parent = FigureAt(S(last));
    const s32 y = SignedWord(parent + kFigY);
    const s32 x = SignedWord(parent + kFigX);
    return Function<FigureCreateFn>(kFigureCreateSite)(1, kind, x, y, 0, 1);
}

// The last one of a kind sent away. What it leaves in eax: the record's distance from the table's start.
u32 SendAway(u32 last)
{
    const u32 animal = FigureAt(S(last));
    SetByte(animal + kFigAction, kSentAway);
    SetWord(animal + kFigWait, 0);
    return last * ::zeus::kFigureTable.size;
}

} // namespace

// 0x4f8e30. The limits are read once, before the births; the counts are those of before them. The number of the last
// animal of a kind is written by 0x4f7ba0 only when there is one, and read here only then. Marks: 0, 1 no animals at
// all (0x4f8e5a). Births: 2, 3 one sheep or none (0x4f8e9b); 4, 5 not below the limit (0x4f8ea3); 6 .. 11 the random
// numbers (0x4f8ec6, 0x4f8f05, 0x4f8f0f); 12, 13 not this time (0x4f8f77); 14 .. 25 the same for the goats (0x4f8fc7,
// 0x4f8fd1, 0x4f8fe8, 0x4f901b, 0x4f9025, 0x4f908d); 26 .. 37 for the cattle (0x4f90dd, 0x4f90e7, 0x4f90fe, 0x4f9133,
// 0x4f913d, 0x4f91a1). Sent away: 38, 39 no sheep (0x4f9218); 40, 41 not above the limit (0x4f921e); 42 .. 45 the goats
// (0x4f9242, 0x4f9248); 46 .. 49 the cattle (0x4f9268, 0x4f926e).
int __thiscall HerdAnimalsBreedAndCull(void *unused)
{
    (void)unused;
    volatile u32 goats = 0, sheep = 0, cattle = 0, lastGoat = 0, lastSheep = 0, lastCow = 0;
    const int any = Function<CountThreeFn>(kFigureCountThree)(AddressOf(&goats), AddressOf(&sheep), AddressOf(&cattle),
                                                              AddressOf(&lastGoat), AddressOf(&lastSheep),
                                                              AddressOf(&lastCow)); // 0x4f8e53
    if (static_cast<u8>(any) == 0) {                                                // 0x4f8e58
        Branch(0);
        return any;
    }
    Branch(1);
    const s32 sheepLimit = S(Dword(kSheepfolds) * 8u); // 0x4f8e60
    const s32 goatLimit = S(Dword(kGoatPens) * 8u);
    const s32 cattleLimit = S(Dword(kCorrals) * 8u);
    if (S(sheep) <= 1) { // 0x4f8e9b
        Branch(2);
    }
    else {
        Branch(3);
        if (S(sheep) >= sheepLimit) { // 0x4f8ea3
            Branch(4);
        }
        else {
            Branch(5);
            RandomDraw(6);
            if (!OneInHundred()) { // 0x4f8f77
                Branch(12);
            }
            else {
                Branch(13);
                Birth(kSheepKind, lastSheep); // 0x4f8fa0
            }
        }
    }
    if (S(goats) <= 1) { // 0x4f8fc7
        Branch(14);
    }
    else {
        Branch(15);
        if (S(goats) >= goatLimit) { // 0x4f8fd1
            Branch(16);
        }
        else {
            Branch(17);
            RandomDraw(18);
            if (!OneInHundred()) { // 0x4f908d
                Branch(24);
            }
            else {
                Branch(25);
                Birth(kGoatKind, lastGoat); // 0x4f90b6
            }
        }
    }
    if (S(cattle) <= 1) { // 0x4f90dd
        Branch(26);
    }
    else {
        Branch(27);
        if (S(cattle) >= cattleLimit) { // 0x4f90e7
            Branch(28);
        }
        else {
            Branch(29);
            RandomDraw(30);
            if (!OneInHundred()) { // 0x4f91a1
                Branch(36);
            }
            else {
                Branch(37);
                const s32 made = Birth(kCowKind, lastCow); // 0x4f91ca
                const u32 month = Dword(kMonth);
                const u32 cow = FigureAt(made); // the figure 0 when none was made: not tested
                SetDword(cow + kFigMonth, month);
                SetByte(cow + kFigByte92, 1);
                SetByte(cow + kFigByteB, 3);
                SetDword(cow + kFigFlags, Dword(cow + kFigFlags) | 0x40000u); // 0x4f9206
            }
        }
    }
    if (S(sheep) <= 0) { // 0x4f9218
        Branch(38);
    }
    else {
        Branch(39);
        if (sheepLimit >= S(sheep)) { // 0x4f921e
            Branch(40);
        }
        else {
            Branch(41);
            SendAway(lastSheep);
        }
    }
    u32 eax = goats; // 0x4f923c
    if (S(goats) <= 0) { // 0x4f9242
        Branch(42);
    }
    else {
        Branch(43);
        if (goatLimit >= S(goats)) { // 0x4f9248
            Branch(44);
        }
        else {
            Branch(45);
            eax = SendAway(lastGoat);
        }
    }
    if (S(cattle) <= 0) { // 0x4f9268
        Branch(46);
    }
    else {
        Branch(47);
        if (cattleLimit >= S(cattle)) { // 0x4f926e
            Branch(48);
        }
        else {
            Branch(49);
            eax = SendAway(lastCow);
        }
    }
    return S(eax);
}

namespace {

const Region kHerdSpawnWrites[] = {ZEUS_FIGURE_CREATE_WRITES, CompanyField(kKind, 2), CompanyField(kMost, 1),
                                   CompanyField(kWait, 1)};
const Callee kHerdSpawnCallees[] = {Ours(kTerrainAllows), Twice(kFigureCreateSite)};

// Every company is written whole by 0x4de210 (one without soldiers is cleared), and the figures' fields are among those
// of a new figure. The rest is what the steps leave in the city's counts, the events, and, under the argument 1, what a
// search of an attacker's way over the map uses.
const Region kUpdateWrites[] = {
    ZEUS_FIGURE_CREATE_WRITES,
    CompanyField(0, ::zeus::kArmyTable.size),
    {0xfeb43c, 16}, {0xfeb4f4, 4}, {0xfeb538, 12}, {0xfe6a74, 4}, // 0x4ddd70
    BuildingField(0xe4, 4),
    {0x9173f4, 0x7c, 0x7c, 150},                     // the events
    {0xdb69c0, 99}, {0xdb6a24, 99 * 4},              // 0x4de210's lists
    {0xef57bc, 0xef57d8 - 0xef57bc},                 // the attackers' and the city's totals, 0x500910's count
    {0xfe91d2, 4}, {0xfeb0b6, 1}, {0xfeb0bb, 3}, {0xfeb0bf, 1}, {0xfeb430, 12}, {0xfeb458, 12}, {0x91ea0c, 4},
    {::zeus::kRouteOwnerTable.address, 2, ::zeus::kRouteOwnerTable.size, ::zeus::kRouteOwnerTable.count},
    {0x632708, 4}, {0x91bcb4, 1},                    // 0x46d520
    {0xc5bd98, 228 * 228},                           // 0x501f20: a byte a tile
    kFoundTileWrites, {0xf13958, 8},
    {0x1079460 - 228 * 4, (228 * 228 + 2 * 228) * 4}, // the ways' distances, with a row on either side
    {0x10ac0a0, 228 * 228 * 4},                      // the ways' queue
    {0x102d1c4, 8}, {0x102d1f4, 12}, {0x10df2c0, 0x10df2d9 - 0x10df2c0},
    kModelBuildingWrites,
};
const Callee kUpdateCallees[] = {Ours(kFormationLegionTotals), Ours(kArmiesRecount), Ours(kFormationUpdateDirections),
                                 Ours(kLegionDamageDecrease),  Ours(kArmiesMoraleDay), Ours(kLegionMaxFiguresSet),
                                 Ours(kCompaniesTimersUpdate), Twice(kInvasionCountersDaySite),
                                 Ours(kFormationHerdSpawn)};

const Region kAnimalsWrites[] = {ZEUS_FIGURE_CREATE_WRITES};
const Callee kAnimalsCallees[] = {Ours(kFigureCountThree), Twice(kFigureCreateSite)};

} // namespace

const Replaced kFormationHerdSpawn{"herd_spawn", 0x4df570, {0x8b, 0x0d, 0x2c, 0x5e, 0x66, 0x00, 0xb8, 0x01}, Cdecl(0),
                                   Stateful(&FormationHerdSpawn, kHerdSpawnWrites), Calls(kHerdSpawnCallees),
                                   Branches(72)};
const Replaced kFormationUpdateAll{"formation_update", 0x4ddd30, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x85, 0xf6, 0x75},
                                   Cdecl(1), Stateful(&FormationUpdateAll, kUpdateWrites), Calls(kUpdateCallees),
                                   Branches(6)};
const Replaced kHerdAnimalsBreedAndCull{"herd_animals", 0x4f8e30, {0x83, 0xec, 0x24, 0x8d, 0x44, 0x24, 0x1c, 0x8d},
                                        Thiscall(0), Stateful(&HerdAnimalsBreedAndCull, kAnimalsWrites),
                                        Calls(kAnimalsCallees), Branches(50)};

} // namespace zeus::reimpl
