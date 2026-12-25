// Helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that single
// kinds of figure use, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump table has one mark for each
// of its distinct targets. Loops whose count is fixed and tested at the bottom with no path that skips them (the
// figures from 1 on of 0x4cd370, the sentry's four tries, the priest's eight goods) have no marks of their own
// besides those of their jumps; a loop tested at the top has the marks of that test, whose taken side is reached when
// the loop runs out.
//
// Every game variable is reached through At or, where the original indexes a table that never moves with a number it
// does not check, AtFixed (core/hook/site.h). A record of a table that can move is counted from where the table is now
// (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits (a number outside an
// array reads or writes what the original reads or writes there; no range check is added). Each write has the
// original's width and order, reads and writes interleaved as there. eax is returned as the original leaves it, all 32
// bits; ecx, edx and the flags are not reproduced (no call site is known to read them). The functions of the game that
// are still the original's are called through their addresses.
#include "games/zeus/reimpl/figure_errands.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"
#include "games/zeus/reimpl/day_slot_helpers.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/storage_goods.h"
#include "games/zeus/reimpl/warning_checks.h"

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

u8 Byte(u32 address)
{
    return *At<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
// The same at an address that is never moved: a table that stays, walked for a count that is not checked
// (core/hook/site.h AtFixed).
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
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

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// building * 0x118 as the original computes it (* 7, * 5, * 8), in 32 bits.
constexpr u32 Rec(u32 building)
{
    return building * 35u * 8u;
}
// figure * 0x184 as the original computes it (* 3, * 32, + the number, * 4), in 32 bits.
constexpr u32 FigureRec(u32 figure)
{
    return figure * 97u * 4u;
}

// The figure array's ends as the loops over the figures from 1 walk them: a field of figure 1 and the same field of the
// one after the last (figure 2000 in the game's own layout; with more records the game's code has the new end there).
u32 Figure1()
{
    return kFigureTable + kFigureSize;
}
u32 FigureEnd()
{
    return kFigureTable.End();
}
// The storage records 1 .. 199 the priest walks: a field of record 1 and the same field of record 200.
constexpr u32 kStorage1 = kStorages + kStorageSize;
constexpr u32 kStorageEnd = kStorages + kStorageCount * kStorageSize;

// The three searches below compute each coordinate's distance the same way, written out where it is used so that
// each of the original's jumps has its own marks: two signed comparisons of the same pair, then the
// difference in 32 bits (0 for equal ones).

using RoadTileFn = int(__cdecl *)(int x, int y, int size, int radius);
using PopulationFn = int(__cdecl *)(int people);
using AmountFn = int(__cdecl *)(int building, int good);

} // namespace

const core::site::Site kRoadTileNearSite{"map_road_tile_near", 0x4a3a20, {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0xbe}};
const core::site::Site kPopulationAddSite{"population_add", 0x567650, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x0d, 0x7c, 0x6a}};

namespace {

// 0x493560 .. 0x49366a: one building of the ruin list. The distance and the two bests are the caller's locals.
void RuinVisit(s32 x, s32 y, s32 id, s32 &bestOccupied, s32 &bestOccupiedId, s32 &bestFree)
{
    const u32 rec = Rec(U(id)) + kBuildingTable;
    if (Byte(rec + kBuildingState) != 1) { // 0x493579, 0x493580
        Branch(2);
        return;
    }
    Branch(3);
    if (Word(rec + kBuildingPrevPart) != 0) { // 0x493586, 0x49358e
        Branch(4);
        return;
    }
    Branch(5);
    if (Word(rec + kBuildingWord4a) == 0) { // 0x493594, 0x49359c
        Branch(6);
        return;
    }
    Branch(7);
    if (Byte(rec + kBuildingByteCd) != 0) { // 0x4935a2 .. 0x4935aa
        Branch(8);
        return;
    }
    Branch(9);
    if (Word(rec + kBuildingWord20) == 0) { // 0x4935b0, 0x4935b8
        Branch(10);
        return;
    }
    Branch(11);
    const s32 bx = SignedWord(rec + kBuildingX);   // 0x4935be
    const s32 by = SignedWord(rec + kBuildingY);   // 0x4935c5
    u32 dist;    // 0x4935cc .. 0x4935de
    if (x > bx) {
        Branch(13);
        dist = U(x) - U(bx);
    }
    else {
        Branch(12);
        if (x >= bx) {
            Branch(14);
            dist = 0;
        }
        else {
            Branch(15);
            dist = U(bx) - U(x);
        }
    }
    SetDword(kDistanceX, dist);                    // 0x4935e2
    u32 dy; // 0x4935e0 .. 0x4935f8
    if (y > by) {
        Branch(17);
        dy = U(y) - U(by);
    }
    else {
        Branch(16);
        if (y >= by) {
            Branch(18);
            dy = 0;
        }
        else {
            Branch(19);
            dy = U(by) - U(y);
        }
    }
    SetDword(kDistanceY, dy);                      // 0x4935fc
    if (S(dist) >= S(dy)) {                        // 0x4935fa, 0x493602
        Branch(20);
    }
    else {
        Branch(21);
        dist = dy; // 0x493604
    }
    const s32 figure = SignedWord(rec + kBuildingFigure30); // 0x493606
    if (figure == 0) {                                      // 0x49360d, 0x49360f
        Branch(22);
    }
    else {
        Branch(23);
        const u32 f = FigureRec(U(figure)) + kFigureTable;
        bool clear = false;
        if (Byte(f + kFigureRecType) != 8) { // 0x49361c, 0x493623
            Branch(24);
            clear = true;
        }
        else {
            Branch(25);
            const u8 action = Byte(f + kFigureRecAction); // 0x493625
            if (action == 0xa) {                          // 0x49362b, 0x49362e
                Branch(26);
            }
            else {
                Branch(27);
                if (action == 0xb) { // 0x493630, 0x493633
                    Branch(28);
                }
                else {
                    Branch(29);
                    clear = true;
                }
            }
        }
        if (clear) {
            SetWord(rec + kBuildingFigure30, 0); // 0x493635
        }
    }
    if (Word(rec + kBuildingFigure30) == 0) { // 0x49363e, 0x493646
        Branch(30);
        if (S(dist) >= S(Dword(kRuinDistance))) { // 0x493658, 0x49365e
            Branch(34);
            return;
        }
        Branch(35);
        SetDword(kRuinDistance, dist); // 0x493660
        bestFree = id;                 // 0x493666
        return;
    }
    Branch(31);
    if (S(dist) >= bestOccupied) { // 0x493648, 0x49364c
        Branch(32);
        return;
    }
    Branch(33);
    bestOccupied = S(dist); // 0x49364e
    bestOccupiedId = id;    // 0x493652
}

} // namespace

// 0x493510 (x, y). The list's numbers are sign-extended words, not checked. The original keeps its place in the list
// in its own second argument's stack slot; its one caller drops that slot right after the call, so it is not written
// here.
int __cdecl ClosestBurningRuin(int x, int y)
{
    s32 bestOccupied = 10000; // 0x493520
    s32 bestFree = 0;         // 0x49352a
    s32 bestOccupiedId = 0;   // 0x493535
    SetDword(kRuinDistance, 10000);        // 0x49351a
    const s32 count = S(Dword(kRuinCount)); // 0x493524
    SetDword(kRuinCountCopy, 0);           // 0x493530
    if (count <= 0) {                      // 0x49352e, 0x493539
        Branch(0);
        return 0; // 0x493518
    }
    Branch(1);
    SetDword(kRuinCountCopy, U(count)); // 0x493554
    u32 cursor = kRuinList;
    s32 left = count;
    for (;;) {
        const s32 id = FixedSignedWord(cursor); // 0x493560
        cursor += 2u;
        RuinVisit(x, y, id, bestOccupied, bestOccupiedId, bestFree);
        --left;         // 0x49366e
        if (left != 0) { // 0x493673
            Branch(36);
            continue;
        }
        Branch(37);
        break;
    }
    if (bestFree != 0) { // 0x493680, 0x493683
        Branch(38);
        return bestFree;
    }
    Branch(39);
    if (bestOccupied > 2) { // 0x493685, 0x49368a
        Branch(40);
        return 0;
    }
    Branch(41);
    return bestOccupiedId; // 0x49368c
}

// 0x4cd370 (x, y). The action picks the side through the table at 0x4cd430 with the bytes at 0x4cd438 (action - 4 =
// 0 .. 9: actions 4 .. 7 and 10 .. 13 to 0x4cd410, 8 and 9 to 0x4cd3c0); an action below 4 or above 13 (unsigned)
// goes to 0x4cd3c0 as well.
int __cdecl ClosestIdleSuperintendent(int x, int y)
{
    s32 best = 10000; // 0x4cd37f
    s32 bestId = 0;   // 0x4cd387
    u32 id = 1;       // 0x4cd38f
    u32 at = Figure1() + kFigureRecType; // 0x4cd394: edi, figure 1's +0xa
    const u32 end = FigureEnd() + kFigureRecType;
    for (;;) {
        bool look = false;
        if (Byte(at - kFigureRecType + kFigureRecState) != 1) { // 0x4cd399, 0x4cd39d
            Branch(0);
        }
        else {
            Branch(1);
            if (Byte(at) != 8) { // 0x4cd39f, 0x4cd3a2
                Branch(2);
            }
            else {
                Branch(3);
                const u32 index = static_cast<u32>(Byte(at - kFigureRecType + kFigureRecAction)) - 4u; // 0x4cd3a6
                if (index > 9u) { // 0x4cd3ac, 0x4cd3af
                    Branch(4);
                    look = true;
                }
                else {
                    Branch(5);
                    switch (index) { // 0x4cd3b9
                    case 4:
                    case 5:
                        Branch(7);
                        look = true; // 0x4cd3c0
                        break;
                    default: // 0 .. 3, 6 .. 9
                        Branch(6);
                        break; // 0x4cd410
                    }
                }
            }
        }
        if (look) {
            const s32 fx = SignedWord(at - kFigureRecType + kFigureRecTileX); // 0x4cd3c0
            const s32 fy = SignedWord(at - kFigureRecType + kFigureRecTileY); // 0x4cd3c4
            u32 dx;                    // 0x4cd3c8 .. 0x4cd3da
            if (fx > x) {
                Branch(9);
                dx = U(fx) - U(x);
            }
            else {
                Branch(8);
                if (fx >= x) {
                    Branch(10);
                    dx = 0;
                }
                else {
                    Branch(11);
                    dx = U(x) - U(fx);
                }
            }
            SetDword(kDistanceX, dx);                                        // 0x4cd3de
            u32 dist;                      // 0x4cd3dc .. 0x4cd3f4
            if (fy > y) {
                Branch(13);
                dist = U(fy) - U(y);
            }
            else {
                Branch(12);
                if (fy >= y) {
                    Branch(14);
                    dist = 0;
                }
                else {
                    Branch(15);
                    dist = U(y) - U(fy);
                }
            }
            SetDword(kDistanceY, dist);                                      // 0x4cd3f8
            if (S(dx) < S(dist)) {                                           // 0x4cd3f6, 0x4cd3fe
                Branch(16);
            }
            else {
                Branch(17);
                dist = dx; // 0x4cd400
            }
            if (S(dist) >= best) { // 0x4cd402, 0x4cd406
                Branch(18);
            }
            else {
                Branch(19);
                best = S(dist);  // 0x4cd408
                bestId = S(id);  // 0x4cd40c
            }
        }
        at += kFigureSize;              // 0x4cd410
        ++id;                           // 0x4cd416
        if (S(at) < S(end)) { // 0x4cd417, 0x4cd41d
            Branch(20);
            continue;
        }
        Branch(21);
        return bestId; // 0x4cd423
    }
}

// 0x4cfd80 (figure). The building is the figure's +0x5a, sign-extended, not checked. The first try reads the
// direction before the call and turns it after a success (read again); each of the four others turns it first and
// moves by the direction read then. Marks: the first move 0 .. 15 (jumps 0x4cfdbd .. 0x4cfdff), the call 16, 17
// (0x4cfe14), its turn 18, 19 (0x4cfe29), the loop's turn 20, 21 (0x4cfe55), its move 22 .. 37 (0x4cfe6e ..
// 0x4cfeb0), its call 38, 39 (0x4cfec5) and the loop 40, 41 (0x4cfecf). Each move goes by the direction's exact
// value 0, 2, 4 or 6 (others leave the tile), then onto the map; a turn adds 2 to the direction byte and makes it 0
// when the result is above 6 (an unsigned byte compare). Both are written out where they happen, so that each jump
// has its own marks.
int __cdecl SentryPickPatrol(int figure)
{
    const RoadTileFn tileNear = core::site::Function<RoadTileFn>(kRoadTileNearSite);
    const s32 building = SignedWord(FigureRec(U(figure)) + kFigureTable + kFigureRecHome); // 0x4cfd8e
    const u32 rec = Rec(U(building)) + kBuildingTable;
    const u32 dirAt = rec + kBuildingPatrolDir;
    const u32 direction = Byte(dirAt);        // 0x4cfda7
    s32 x = SignedWord(rec + kBuildingX);     // 0x4cfdad
    s32 y = SignedWord(rec + kBuildingY);     // 0x4cfdb4
    if (direction != 0) {        // 0x4cfdbb .. 0x4cfe01
        Branch(0);
        if (direction != 2) {
            Branch(2);
            if (direction != 4) {
                Branch(4);
                if (direction != 6) {
                    Branch(6);
                }
                else {
                    Branch(7);
                    x = S(U(x) - U(8));
                }
            }
            else {
                Branch(5);
                y = S(U(y) + U(8));
            }
        }
        else {
            Branch(3);
            x = S(U(x) + U(8));
        }
    }
    else {
        Branch(1);
        y = S(U(y) - U(8));
    }
    if (x >= 0) {
        Branch(8);
    }
    else {
        Branch(9);
        x = 0;
    }
    if (y >= 0) {
        Branch(10);
    }
    else {
        Branch(11);
        y = 0;
    }
    {
        const s32 width = S(Dword(kMapWidth));
        if (x < width) {
            Branch(12);
        }
        else {
            Branch(13);
            x = S(U(width) - 1u);
        }
        const s32 height = S(Dword(kMapHeight));
        if (y < height) {
            Branch(14);
        }
        else {
            Branch(15);
            y = S(U(height) - 1u);
        }
    }
    if (tileNear(x, y, 1, 6) != 0) {              // 0x4cfe0a, 0x4cfe14
        Branch(17);
        const u8 turned = static_cast<u8>(Byte(dirAt) + 2u); // 0x4cfe16 .. 0x4cfe2b
        SetByte(dirAt, turned);
        if (turned <= 6) {
            Branch(18);
        }
        else {
            Branch(19);
            SetByte(dirAt, 0);
        }
        return 1;                                                     // 0x4cfe33
    }
    Branch(16);
    int found = 0;
    for (int k = 0;;) {
        const u8 old = Byte(dirAt);                          // 0x4cfe3c
        const u8 turned = static_cast<u8>(old + 2u); // 0x4cfe44 .. 0x4cfe57
        SetByte(dirAt, turned);
        if (turned <= 6) {
            Branch(20);
        }
        else {
            Branch(21);
            SetByte(dirAt, 0);
        }
        s32 tx = SignedWord(rec + kBuildingX);               // 0x4cfe5e
        s32 ty = SignedWord(rec + kBuildingY);               // 0x4cfe65
        if (old != 0) {                      // 0x4cfe6c .. 0x4cfeb2
            Branch(22);
            if (old != 2) {
                Branch(24);
                if (old != 4) {
                    Branch(26);
                    if (old != 6) {
                        Branch(28);
                    }
                    else {
                        Branch(29);
                        tx = S(U(tx) - U(3));
                    }
                }
                else {
                    Branch(27);
                    ty = S(U(ty) + U(3));
                }
            }
            else {
                Branch(25);
                tx = S(U(tx) + U(3));
            }
        }
        else {
            Branch(23);
            ty = S(U(ty) - U(3));
        }
        if (tx >= 0) {
            Branch(30);
        }
        else {
            Branch(31);
            tx = 0;
        }
        if (ty >= 0) {
            Branch(32);
        }
        else {
            Branch(33);
            ty = 0;
        }
        {
            const s32 width = S(Dword(kMapWidth));
            if (tx < width) {
                Branch(34);
            }
            else {
                Branch(35);
                tx = S(U(width) - 1u);
            }
            const s32 height = S(Dword(kMapHeight));
            if (ty < height) {
                Branch(36);
            }
            else {
                Branch(37);
                ty = S(U(height) - 1u);
            }
        }
        found = tileNear(tx, ty, 2, 6);                         // 0x4cfebb
        if (found != 0) {                                    // 0x4cfec3, 0x4cfec5
            Branch(38);
            return 1; // 0x4cfe33
        }
        Branch(39);
        ++k;        // 0x4cfecb
        if (k < 4) { // 0x4cfecc, 0x4cfecf
            Branch(40);
            continue;
        }
        Branch(41);
        return found; // 0x4cfed7: the last call's 0
    }
}

namespace {

// 0x4e9da6 .. 0x4e9de5: figure at (its +0xa) as a first-pass animal. Here and in the second pass, a claim (the
// figure's +0x138) leaves the animal free when there is none or the claimer's kind is not 0x41.
bool FirstPassAnimal(u32 at)
{
    if (Byte(at - kFigureRecType + kFigureRecState) != 1) { // 0x4e9da6, 0x4e9daa
        Branch(2);
        return false;
    }
    Branch(3);
    if (Byte(at - kFigureRecType + kFigureRecAction) == 4) { // 0x4e9dac, 0x4e9db0
        Branch(4);
        return false;
    }
    Branch(5);
    const u8 kind = Byte(at); // 0x4e9db2
    if (kind == 0x31) {       // 0x4e9db7
        Branch(6);
    }
    else {
        Branch(7);
        if (kind == 0x32) { // 0x4e9dbc
            Branch(8);
        }
        else {
            Branch(9);
            if (kind != 0x4c) { // 0x4e9dc1
                Branch(10);
                return false;
            }
            Branch(11);
            if (Byte(at - kFigureRecType + kFigureRecByte0b) != 2) { // 0x4e9dc3, 0x4e9dc7
                Branch(12);
                return false;
            }
            Branch(13);
        }
    }
    const u32 claim = Dword(at - kFigureRecType + kFigureRecClaim); // 0x4e9dc9 .. 0x4e9de3
    if (claim == 0) {
        Branch(14);
        return true;
    }
    Branch(15);
    if (Byte(FigureRec(claim) + kFigureTable + kFigureRecType) == 0x41) {
        Branch(16);
        return false;
    }
    Branch(17);
    return true;
}

// 0x4e9e08 .. 0x4e9e3b: figure at (its +0x38) as a second-pass animal.
bool SecondPassAnimal(u32 at)
{
    if (Byte(at - kFigureRecAction + kFigureRecState) != 1) { // 0x4e9e08, 0x4e9e0c
        Branch(24);
        return false;
    }
    Branch(25);
    if (Byte(at) == 4) { // 0x4e9e0e, 0x4e9e11
        Branch(26);
        return false;
    }
    Branch(27);
    if (Byte(at - kFigureRecAction + kFigureRecType) != 0x4c) { // 0x4e9e13, 0x4e9e17
        Branch(28);
        return false;
    }
    Branch(29);
    if (Byte(at - kFigureRecAction + kFigureRecByte0b) != 3) { // 0x4e9e19, 0x4e9e1d
        Branch(30);
        return false;
    }
    Branch(31);
    const u32 claim = Dword(at - kFigureRecAction + kFigureRecClaim); // 0x4e9e1f .. 0x4e9e39
    if (claim == 0) {
        Branch(32);
        return true;
    }
    Branch(33);
    if (Byte(FigureRec(claim) + kFigureTable + kFigureRecType) == 0x41) {
        Branch(34);
        return false;
    }
    Branch(35);
    return true;
}

} // namespace

// 0x4e9d90 (). Each pass tests its end at the top and goes on while nothing is found; the claimer's number is a dword,
// not checked.
int __cdecl PriestFindAnimal()
{
    u32 found = 0; // 0x4e9d92
    u32 id = 1;    // 0x4e9d94
    const u32 typeEnd = FigureEnd() + kFigureRecType;
    for (u32 at = Figure1() + kFigureRecType;;) { // 0x4e9d99
        if (S(at) >= S(typeEnd)) { // 0x4e9d9e, 0x4e9da4
            Branch(0);
            break;
        }
        Branch(1);
        if (FirstPassAnimal(at)) {
            found = id; // 0x4e9de5
        }
        ++id;              // 0x4e9de7
        at += kFigureSize; // 0x4e9de8
        if (found == 0) {  // 0x4e9dee, 0x4e9df0
            Branch(18);
            continue;
        }
        Branch(19);
        break;
    }
    if (found != 0) { // 0x4e9df2, 0x4e9df9
        Branch(20);
        return S(found);
    }
    Branch(21);
    id = 1; // 0x4e9df4
    const u32 actionEnd = FigureEnd() + kFigureRecAction;
    for (u32 at = Figure1() + kFigureRecAction;;) { // 0x4e9dfb
        if (S(at) >= S(actionEnd)) { // 0x4e9e00, 0x4e9e06
            Branch(22);
            break;
        }
        Branch(23);
        if (SecondPassAnimal(at)) {
            found = id; // 0x4e9e3b
        }
        ++id;              // 0x4e9e3d
        at += kFigureSize; // 0x4e9e3e
        if (found == 0) {  // 0x4e9e44, 0x4e9e46
            Branch(36);
            continue;
        }
        Branch(37);
        break;
    }
    return S(found); // 0x4e9e48
}

// 0x4ea060 (). The building is the record's +4, sign-extended, not checked. For type 0x39 the amount is 0xc80 less the
// building's word +0x56; for the others the table at 0x4ea11c takes type - 0x39 (0 .. 5; above, unsigned, goes on to
// the next record): 0, 1, 4 and 5 to 0x4ea0c6 (the sum of building_storage_amount over goods 1 .. 8 whose dword at
// 0xfe94e0 is 0), 2 and 3 to 0x4ea0fd (the next record). Entry 0 is never used: type 0x39 is taken apart at 0x4ea09e
// before, on the same word. A building whose amount is 400 or more ends the walk, but a building 0 found so leaves the
// result 0 and the walk goes on.
int __cdecl PriestFindStorage()
{
    const AmountFn amount = core::reimpl::Function<AmountFn>(kBuildingStorageAmount);
    u32 result = 0; // 0x4ea06e
    for (u32 cursor = kStorage1 + kStorageBuilding;;) { // 0x4ea067
        if (S(cursor) >= S(kStorageEnd + kStorageBuilding)) { // 0x4ea076, 0x4ea07c
            Branch(0);
            return S(result);
        }
        Branch(1);
        const s32 building = SignedWord(cursor); // 0x4ea082
        u32 sum = 0;                             // 0x4ea085
        const u32 rec = Rec(U(building)) + kBuildingTable;
        bool test = false;
        if (Word(rec + kBuildingType) == 0x39) { // 0x4ea096, 0x4ea09e
            Branch(3);
            sum = 0xc80u - U(SignedWord(rec + kBuildingStock56)); // 0x4ea0a0 .. 0x4ea0ac
            test = true;
        }
        else {
            Branch(2);
            const u32 index = U(SignedWord(rec + kBuildingType)) - 0x39u; // 0x4ea0b0, 0x4ea0b7
            if (index > 5u) {                                            // 0x4ea0ba, 0x4ea0bd
                Branch(4);
            }
            else {
                Branch(5);
                switch (index) { // 0x4ea0bf
                case 2:
                case 3:
                    Branch(7);
                    break; // 0x4ea0fd
                default:   // 0 (never: see above), 1, 4, 5
                    Branch(6);
                    test = true;
                    u32 good = 1;                    // 0x4ea0c6
                    for (u32 at = kPriestGoodSkip + 4u;;) { // 0x4ea0cb
                        if (Dword(at) != 0) {        // 0x4ea0d0, 0x4ea0d3
                            Branch(8);
                        }
                        else {
                            Branch(9);
                            sum += U(amount(building, S(good))); // 0x4ea0d7, 0x4ea0df
                        }
                        at += 4u;                            // 0x4ea0e1
                        ++good;                              // 0x4ea0e4
                        if (S(at) <= S(kPriestGoodSkip + 32u)) { // 0x4ea0e5, 0x4ea0eb
                            Branch(10);
                            continue;
                        }
                        Branch(11);
                        break;
                    }
                    break;
                }
            }
        }
        if (test) {
            if (S(sum) < 0x190) { // 0x4ea0f1, 0x4ea0f7
                Branch(12);
            }
            else {
                Branch(13);
                result = U(building); // 0x4ea0f9
            }
        }
        cursor += kStorageSize; // 0x4ea101
        if (result == 0) {      // 0x4ea107, 0x4ea10d
            Branch(14);
            continue;
        }
        Branch(15);
        return S(result);
    }
}

namespace {

// 0x486bb5 .. 0x486c21: building i (at its +5) as a house for the homeless.
void HouseVisit(s32 x, s32 y, u32 i, u32 at, s32 &min, s32 &best)
{
    if (Byte(at - kBuildingByte5 + kBuildingState) != 1) { // 0x486bb5, 0x486bb9
        Branch(2);
        return;
    }
    Branch(3);
    if (Byte(at) == 0) { // 0x486bbb, 0x486bbe
        Branch(4);
        return;
    }
    Branch(5);
    if (SignedWord(at - kBuildingByte5 + kBuildingWord20) <= 0) { // 0x486bc0, 0x486bc5
        Branch(6);
        return;
    }
    Branch(7);
    if (SignedWord(at - kBuildingByte5 + kBuildingWord1e) <= 0) { // 0x486bc7, 0x486bcc
        Branch(8);
        return;
    }
    Branch(9);
    if (Word(at - kBuildingByte5 + kBuildingWord2e) != 0) { // 0x486bce, 0x486bd3
        Branch(10);
        return;
    }
    Branch(11);
    const s32 bx = SignedWord(at - kBuildingByte5 + kBuildingX); // 0x486bd5
    const s32 by = SignedWord(at - kBuildingByte5 + kBuildingY); // 0x486bd9
    u32 dx;              // 0x486bdd .. 0x486bef
    if (x > bx) {
        Branch(13);
        dx = U(x) - U(bx);
    }
    else {
        Branch(12);
        if (x >= bx) {
            Branch(14);
            dx = 0;
        }
        else {
            Branch(15);
            dx = U(bx) - U(x);
        }
    }
    SetDword(kDistanceX, dx);                                    // 0x486bf3
    u32 dist;                  // 0x486bf1 .. 0x486c09
    if (y > by) {
        Branch(17);
        dist = U(y) - U(by);
    }
    else {
        Branch(16);
        if (y >= by) {
            Branch(18);
            dist = 0;
        }
        else {
            Branch(19);
            dist = U(by) - U(y);
        }
    }
    SetDword(kDistanceY, dist);                                  // 0x486c0d
    if (S(dx) < S(dist)) {                                       // 0x486c0b, 0x486c13
        Branch(20);
    }
    else {
        Branch(21);
        dist = dx; // 0x486c15
    }
    if (S(dist) >= min) { // 0x486c17, 0x486c1b
        Branch(22);
        return;
    }
    Branch(23);
    min = S(dist); // 0x486c1d
    best = S(i);   // 0x486c21
}

} // namespace

// 0x486b80 (x, y). The highest building in use is read again after every building. The distances left at
// 0xf1395c and 0xf13958 are those of the last house that passed the tests, not of the nearest.
int __cdecl ClosestHouseWithRoom(int x, int y)
{
    s32 min = 1000; // 0x486b93
    s32 best = 0;   // 0x486b9b
    if (S(Dword(kBuildingHighestIdInUse)) < 1) { // 0x486b83, 0x486b9f
        Branch(0);
        return 0; // 0x486b8f
    }
    Branch(1);
    u32 i = 1;                                       // 0x486b8a
    u32 at = kBuildingTable + kBuildingSize + kBuildingByte5; // 0x486bb0: building 1's +5
    for (;;) {
        HouseVisit(x, y, i, at, min, best);
        const s32 highest = S(Dword(kBuildingHighestIdInUse)); // 0x486c25
        ++i;                                                   // 0x486c2b
        at += kBuildingSize;                                   // 0x486c2c
        if (S(i) <= highest) {                                 // 0x486c32, 0x486c34
            Branch(24);
            continue;
        }
        Branch(25);
        return best; // 0x486c3a
    }
}

// 0x5675e0 (people). The count is lowered before the call; the callee's eax is returned.
int __cdecl PopulationAddHomeless(int people)
{
    const u32 left = Dword(kCityHomeless) - U(people); // 0x5675e4, 0x5675ea
    SetDword(kCityHomeless, left);                     // 0x5675ed
    return core::site::Function<PopulationFn>(kPopulationAddSite)(people); // 0x5675f3
}

// 0x4104b0 ().
int __cdecl AmbientCountsShift()
{
    SetDword(kAmbientLive, Dword(kAmbientLive) - 1u); // 0x4104b0 .. 0x4104b6
    const u32 gone = Dword(kAmbientGone) + 1u;        // 0x4104bb, 0x4104c0
    SetDword(kAmbientGone, gone);                     // 0x4104c1
    return S(gone);
}

// 0x4b0880 (). Called through the figure action table (0x63982c) with no arguments; the caller reads ebx after it,
// which this function keeps as any function does. The building is the figure's +0x5e, sign-extended, not checked; its
// type word is compared with the figure's byte +0xb as 16 bits. The three tests are independent: each may write +0xe.
int __cdecl FireFigureAction()
{
    const u32 rec0 = FigureRec(Dword(kFigureCurrent)); // 0x4b0880 .. 0x4b088e
    const u32 f = rec0 + kFigureTable;
    SetByte(f + kFigureRecByte0c, 1);                                // 0x4b0891
    const s32 building = SignedWord(f + kFigureRecBuilding5e);       // 0x4b0898
    const u32 rec = Rec(U(building)) + kBuildingTable;
    if (Word(rec + kBuildingWord4a) != 0) { // 0x4b08b0, 0x4b08b8
        Branch(0);
    }
    else {
        Branch(1);
        SetByte(f + kFigureRecState, 2); // 0x4b08ba
    }
    const u16 type = Byte(f + kFigureRecByte0b); // 0x4b08c1
    if (Word(rec + kBuildingType) == type) {     // 0x4b08c9, 0x4b08d1
        Branch(2);
    }
    else {
        Branch(3);
        SetByte(f + kFigureRecState, 2); // 0x4b08d3
    }
    if (Byte(rec + kBuildingState) != 4) { // 0x4b08da .. 0x4b08e4
        Branch(4);
    }
    else {
        Branch(5);
        SetByte(f + kFigureRecState, 2); // 0x4b08e6
    }
    return S(rec0); // eax: the figure's number times 0x184
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Pure;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// A field of every figure.
constexpr Region EveryFigure(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}
// A field of every building.
constexpr Region EveryBuilding(DWORD field, DWORD size)
{
    return Region(kBuildingTable.address + field, size, kBuildingTable.size, kBuildingTable.count);
}

// The ruin's distance and the copy of the count; the two distances; +0x30 of every building.
const Region kRuinWrites[] = {{kRuinDistance, 4},
                              {kRuinCountCopy, 4},
                              {kDistanceY, 8},
                              EveryBuilding(kBuildingFigure30, 2)};
// The two distances (0xf13958 and 0xf1395c).
const Region kDistanceWrites[] = {{kDistanceY, 8}};
// +0x34 of every building; what the original's 0x4a3a20 writes through 0x4a3a70: the tile it found (0xf13940,
// 0xf13944) and its grid offset (0xda2418).
const Region kPatrolWrites[] = {EveryBuilding(kBuildingPatrolDir, 1),
                                {kRoadAccessResult, 8},
                                {kWalkOffset, 4}};
// The homeless count; what the original's 0x567650 writes: the population, and through 0x566930 the highest one.
const Region kHomelessWrites[] = {{kCityHomeless, 4}, {kCityPopulation, 4}, {kCityPopulationHighest, 4}};
const Region kAmbientWrites[] = {{kAmbientLive, 4}, {kAmbientGone, 4}};
// +0xc and +0xe of every figure.
const Region kFireWrites[] = {EveryFigure(kFigureRecByte0c, 1),
                              EveryFigure(kFigureRecState, 1)};

const Callee kPatrolCallees[] = {Twice(kRoadTileNearSite)};
const Callee kPriestStorageCallees[] = {Ours(kBuildingStorageAmount)};
const Callee kHomelessCallees[] = {Twice(kPopulationAddSite)};

} // namespace

const Replaced kClosestBurningRuin{"closest_burning_ruin", 0x493510, {0x83, 0xec, 0x10, 0xb9, 0x10, 0x27, 0x00, 0x00},
                                   Cdecl(2), Stateful(&ClosestBurningRuin, kRuinWrites), Branches(42)};
const Replaced kClosestIdleSuperintendent{"closest_idle_superintendent", 0x4cd370,
                                          {0x83, 0xec, 0x08, 0x53, 0x8b, 0x5c, 0x24, 0x10}, Cdecl(2),
                                          Stateful(&ClosestIdleSuperintendent, kDistanceWrites), Branches(22)};
const Replaced kSentryPickPatrol{"sentry_pick_patrol", 0x4cfd80, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8d, 0x0c},
                                 Cdecl(1), Stateful(&SentryPickPatrol, kPatrolWrites), Calls(kPatrolCallees),
                                 Branches(42)};
const Replaced kPriestFindAnimal{"priest_find_animal", 0x4e9d90, {0x56, 0x57, 0x33, 0xc0, 0xbe, 0x01, 0x00, 0x00},
                                 Cdecl(0), Pure(&PriestFindAnimal), Branches(38)};
const Replaced kPriestFindStorage{"priest_find_storage", 0x4ea060, {0x83, 0xec, 0x08, 0x53, 0x55, 0x33, 0xc0, 0xb9},
                                  Cdecl(0), Pure(&PriestFindStorage), Calls(kPriestStorageCallees), Branches(16)};
const Replaced kClosestHouseWithRoom{"closest_house_with_room", 0x486b80,
                                     {0x83, 0xec, 0x08, 0x8b, 0x0d, 0xf8, 0xeb, 0x91}, Cdecl(2),
                                     Stateful(&ClosestHouseWithRoom, kDistanceWrites), Branches(26)};
const Replaced kPopulationAddHomeless{"population_add_homeless", 0x5675e0,
                                      {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x15, 0x50, 0x91}, Cdecl(1),
                                      Stateful(&PopulationAddHomeless, kHomelessWrites), Calls(kHomelessCallees),
                                      Branches(0)};
const Replaced kAmbientCountsShift{"ambient_counts_shift", 0x4104b0, {0xa1, 0x08, 0x68, 0x66, 0x00, 0x48, 0xa3, 0x08},
                                   Cdecl(0), Stateful(&AmbientCountsShift, kAmbientWrites), Branches(0)};
const Replaced kFireFigureAction{"fire_figure_action", 0x4b0880, {0x8b, 0x0d, 0xec, 0x57, 0xef, 0x00, 0x8d, 0x04},
                                 Cdecl(0), Stateful(&FireFigureAction, kFireWrites), Branches(6)};

} // namespace zeus::reimpl
