// Helpers of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) that many
// kinds of figure share when they look for something to attack, written from its disassembly.
//
// The code follows the original's instructions, so that every conditional jump of the original has a branch mark on
// each of its sides here; the comment at each mark gives the original's address. A jump table has one mark for each
// of its distinct targets, besides the two of the range check before it. Where the original's code is shared by two
// table cases (missile_target_by_priority's tail of the distance in y), the shared part is reached here by goto, so
// that it has one set of marks as in the original.
//
// Every game variable is reached through At or, where the original indexes a table that never moves with a number it
// does not check, AtFixed (core/hook/site.h). A record of a table that can move is counted from where the table is now
// (games/zeus/limit_tables.h). The original's arithmetic on record numbers is kept in 32 bits (a number outside an
// array reads or writes what the original reads or writes there; no range check is added). Each write has the
// original's width and order. eax is returned as the original leaves it, all 32 bits; ecx, edx and the flags are not
// reproduced (the call sites that could be followed do not read them). The searches write their own argument slots in
// the original; no caller reads them after the call, so they are not reproduced. The functions of the game that are
// still the original's are called through their addresses, and the replaced ones through the addresses of their
// registrations.
#include "games/zeus/reimpl/figure_targets.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/building_day.h"
#include "games/zeus/reimpl/building_queries.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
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
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
u8 FixedByte(u32 address)
{
    return *AtFixed<volatile u8>(address);
}
u16 Word(u32 address)
{
    return *At<volatile u16>(address);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return static_cast<s16>(Word(address));
}
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
u32 FixedDword(u32 address)
{
    return *AtFixed<volatile u32>(address);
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
void DecWord(u32 address)
{
    SetWord(address, static_cast<u16>(Word(address) - 1u));
}

constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}

// figure * 0x184 as the original computes it (* 3, * 32, + the number, * 4), in 32 bits.
constexpr u32 FigureRec(u32 figure)
{
    return figure * 97u * 4u;
}
// company * 0x9c as the original computes it (* 5, * 8, - the number, * 4), in 32 bits.
constexpr u32 FormationRec(u32 company)
{
    return company * 39u * 4u;
}

using FigureStatFn = int(__cdecl *)(int figure, int item);
using MissileFn = int(__cdecl *)(int figure, int distance);
using LaunchFn = int(__cdecl *)(int x1, int y1, int x2, int y2);
using StepFn = int(__cdecl *)(int figure);
using InitFn = int(__cdecl *)(int figure, int x1, int y1, int x2, int y2, int flag);
using SanctuaryFn = int(__thiscall *)(void *god);
using GodsFn = int(__thiscall *)(void *gods, int first, int second);
using PairFn = int(__cdecl *)(int first, int second);

} // namespace

const core::site::Site kCrossCountryInitSite{"cross_country_init", 0x4d9980, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8b}};
const core::site::Site kGodSanctuaryGetSite{"god_sanctuary_get", 0x4e8bf0, {0x56, 0x57, 0x8b, 0x79, 0x08, 0x85, 0xff, 0x75}};
const core::site::Site kGodSanctuaryActiveSite{"god_sanctuary_active", 0x4e9440,
                                               {0xe8, 0xab, 0xf7, 0xff, 0xff, 0x85, 0xc0, 0x74}};
const core::site::Site kGodsMayFightSite{"gods_may_fight", 0x4ee5b0, {0x51, 0x53, 0x8b, 0x5c, 0x24, 0x0c, 0x55, 0x56}};
const core::site::Site kHeroMonsterCheckSite{"hero_monster_check", 0x4fcd60,
                                             {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1}};

// 0x4d0080 (figure). The count of enemy companies is compared signed with 0; the action is read once and compared with
// 5 and 4; the count +0x80 is raised as a byte and compared unsigned with 40, and cleared before the two calls.
int __cdecl TowerSentryPickTarget(int figure)
{
    if (S(Dword(kEnemyFormations)) <= 0) { // 0x4d0080, 0x4d0089
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 f = FigureRec(U(figure)) + kFigureTable; // 0x4d0090 .. 0x4d009c
    const u8 action = Byte(f + kFigureRecAction);        // 0x4d009f
    if (action == 5) {                                   // 0x4d00a5, 0x4d00a7
        Branch(2);
        return 0;
    }
    Branch(3);
    if (action == 4) { // 0x4d00ae, 0x4d00b0
        Branch(4);
        return 0;
    }
    Branch(5);
    if (Byte(f + kFigureRecByte40) != 0) { // 0x4d00b7, 0x4d00bf
        Branch(6);
        return 0;
    }
    Branch(7);
    const u8 wait = static_cast<u8>(Byte(f + kFigureRecSentryWait) + 1u); // 0x4d00c6, 0x4d00cc
    SetByte(f + kFigureRecSentryWait, wait);                              // 0x4d00d0
    if (wait < 0x28u) {                                                   // 0x4d00d6, 0x4d00d8
        Branch(8);
        return 0;
    }
    Branch(9);
    SetByte(f + kFigureRecSentryWait, 0);                                                        // 0x4d00e2
    const int distance = core::site::Function<FigureStatFn>(kFigureStatSite)(figure, 6);         // 0x4d00e9
    const int target = core::reimpl::Function<MissileFn>(kMissileTargetByPriority)(figure, distance); // 0x4d00f0
    if (target <= 0) {                                                                            // 0x4d00f8, 0x4d00fa
        Branch(10);
        return 0;
    }
    Branch(11);
    if (S(Dword(kTargetDistance)) > 10) { // 0x4d0101, 0x4d0108
        Branch(12);
        return 0;
    }
    Branch(13);
    SetByte(f + kFigureRecAction, 8);                          // 0x4d010f
    SetWord(f + kFigureRecDestX, Word(f + kFigureRecTileX));   // 0x4d0116, 0x4d011d
    SetWord(f + kFigureRecDestX + 2, Word(f + kFigureRecTileY)); // 0x4d0124, 0x4d012b
    return 1;
}

// 0x501940 (figure, distance). The figures from 1 to the table's last in order (the loop's test is at its bottom). The
// company filter (the searcher's company's +0x8c, not range-checked) is skipped for kind 0x3f. The kind less 0x28
// (unsigned, 0 .. 0x1c) goes through the bytes at 0x501c30 and the table at 0x501c18. Each case writes |dx| to 0xf1395c
// and |dy| to 0xf13958 (the last figure looked at, not the one taken); can_launch_missile is called before a figure is
// taken, also for one it then turns down.
int __cdecl MissileTargetByPriority(int figure, int distance)
{
    const FigureStatFn stat = core::site::Function<FigureStatFn>(kFigureStatSite);
    const LaunchFn launch = core::reimpl::Function<LaunchFn>(kCanLaunchMissile);
    const u32 s = FigureRec(U(figure)) + kFigureTable; // 0x501943 .. 0x501957
    SetDword(kTargetDistance, U(distance));             // 0x50195a
    const s32 y = SignedWord(s + kFigureRecTileY);       // 0x501968
    const s32 company = SignedWord(s + kFigureRecFormation); // 0x50196f
    const s32 x = SignedWord(s + kFigureRecTileX);       // 0x501976
    u32 best = 0;
    s32 bestPriority = 0;
    const u32 count = kFigureTable.Count(); // the end 0x501bcc has, as many records as there are now
    for (u32 i = 1;;) {
        {
            const u32 f = FigureRec(i) + kFigureTable;
            s32 fx = 0, fy = 0, dx = 0, dy = 0, d = 0, priority = 0;
            if (Byte(f + kFigureRecState) != 1) { // 0x50199a, 0x50199e
                Branch(0);
                goto next;
            }
            Branch(1);
            if (Byte(f + kFigureRecAction) == 4) { // 0x5019a4, 0x5019a7
                Branch(2);
                goto next;
            }
            Branch(3);
            if (Byte(f + kFigureRecByte65) != 0) { // 0x5019ad .. 0x5019b2
                Branch(4);
                goto next;
            }
            Branch(5);
            {
                const u8 kind = Byte(f + kFigureRecType); // 0x5019b8
                if (kind == 0x3f) {                       // 0x5019bb, 0x5019bd
                    Branch(6);
                }
                else {
                    Branch(7);
                    const s32 only = S(Dword(FormationRec(U(company)) + kArmyTable + kFormationTarget)); // 0x5019c7
                    if (only <= 0) {                                                                   // 0x5019ce, 0x5019d0
                        Branch(8);
                    }
                    else {
                        Branch(9);
                        if (SignedWord(f + kFigureRecFormation) != only) { // 0x5019d2 .. 0x5019d8
                            Branch(10);
                            goto next;
                        }
                        Branch(11);
                    }
                }
                const u32 k = static_cast<u32>(kind) - 0x28u; // 0x5019de, 0x5019e3
                if (k > 0x1cu) {                              // 0x5019e6, 0x5019e9
                    Branch(12);
                    goto next;
                }
                Branch(13);
                switch (k) { // 0x5019ef .. 0x5019f7
                case 0x00:
                case 0x01:
                case 0x02:
                    Branch(14);                        // 0x5019fe
                    fx = SignedWord(f + kFigureRecTileX); // 0x5019fe
                    fy = SignedWord(f + kFigureRecTileY); // 0x501a02
                    if (x > fx) {                      // 0x501a06, 0x501a08
                        Branch(15);
                        dx = x - fx;
                    }
                    else {
                        Branch(16);
                        if (x < fx) { // 0x501a10
                            Branch(17);
                            dx = fx - x;
                        }
                        else {
                            Branch(18);
                            dx = 0;
                        }
                    }
                    SetDword(kDistanceX, U(dx)); // 0x501a1c
                    if (y > fy) {                // 0x501a1a, 0x501a22
                        Branch(19);
                        dy = y - fy;
                        goto larger;
                    }
                    Branch(20);
                    goto smaller;
                case 0x1c:
                    Branch(21); // 0x501a2a
                    if (stat(S(i), 0) != 8) { // 0x501a31, 0x501a39, 0x501a3c
                        Branch(22);
                        goto next;
                    }
                    Branch(23);
                    fx = SignedWord(f + kFigureRecTileX); // 0x501a42
                    fy = SignedWord(f + kFigureRecTileY); // 0x501a46
                    if (x > fx) {                      // 0x501a4a, 0x501a4c
                        Branch(24);
                        dx = x - fx;
                    }
                    else {
                        Branch(25);
                        if (x < fx) { // 0x501a54
                            Branch(26);
                            dx = fx - x;
                        }
                        else {
                            Branch(27);
                            dx = 0;
                        }
                    }
                    SetDword(kDistanceX, U(dx)); // 0x501a60
                    if (y > fy) {                // 0x501a5e, 0x501a66
                        Branch(28);
                        dy = y - fy;
                        goto larger;
                    }
                    Branch(29);
                    goto smaller;
                case 0x17:
                    Branch(30);                              // 0x501a8e
                    if (Byte(f + kFigureRecByte6e) == 8) { // 0x501a8e, 0x501a92
                        Branch(31);
                        goto next;
                    }
                    Branch(32);
                    priority = Byte(f + kFigureRecByte130) != 0 ? 40 : 20; // 0x501a98 .. 0x501aa5
                    fy = SignedWord(f + kFigureRecTileY);                  // 0x501aa8
                    fx = SignedWord(f + kFigureRecTileX);                  // 0x501aae
                    if (x > fx) {                                        // 0x501ab2, 0x501ab4
                        Branch(33);
                        dx = x - fx;
                    }
                    else {
                        Branch(34);
                        if (x < fx) { // 0x501abc
                            Branch(35);
                            dx = fx - x;
                        }
                        else {
                            Branch(36);
                            dx = 0;
                        }
                    }
                    SetDword(kDistanceX, U(dx)); // 0x501aca
                    if (y > fy) {                // 0x501ad0, 0x501ad2
                        Branch(37);
                        dy = y - fy;
                    }
                    else {
                        Branch(38);
                        if (y < fy) { // 0x501ad8
                            Branch(39);
                            dy = fy - y;
                        }
                        else {
                            Branch(40);
                            dy = 0;
                        }
                    }
                    SetDword(kDistanceY, U(dy)); // 0x501ae6
                    if (dx >= dy) {              // 0x501ae4, 0x501aec
                        Branch(41);
                        d = dx;
                    }
                    else {
                        Branch(42);
                        d = dy;
                    }
                    goto take;
                case 0x18:
                    Branch(43);                        // 0x501af9
                    fx = SignedWord(f + kFigureRecTileX); // 0x501af9
                    fy = SignedWord(f + kFigureRecTileY); // 0x501afd
                    if (x > fx) {                      // 0x501b01, 0x501b03
                        Branch(44);
                        dx = x - fx;
                    }
                    else {
                        Branch(45);
                        if (x < fx) { // 0x501b0b
                            Branch(46);
                            dx = fx - x;
                        }
                        else {
                            Branch(47);
                            dx = 0;
                        }
                    }
                    SetDword(kDistanceX, U(dx)); // 0x501b17
                    if (y > fy) {                // 0x501b15, 0x501b1d
                        Branch(48);
                        dy = y - fy;
                    }
                    else {
                        Branch(49);
                        if (y < fy) { // 0x501b25
                            Branch(50);
                            dy = fy - y;
                        }
                        else {
                            Branch(51);
                            dy = 0;
                        }
                    }
                    SetDword(kDistanceY, U(dy)); // 0x501b31
                    if (dx >= dy) {              // 0x501b2f, 0x501b37
                        Branch(52);
                        d = dx;
                    }
                    else {
                        Branch(53);
                        d = dy;
                    }
                    priority = 30; // 0x501b3b
                    goto take;
                case 0x13:
                    Branch(54);                        // 0x501b42
                    fx = SignedWord(f + kFigureRecTileX); // 0x501b42
                    fy = SignedWord(f + kFigureRecTileY); // 0x501b46
                    if (x > fx) {                      // 0x501b4a, 0x501b4c
                        Branch(55);
                        dx = x - fx;
                    }
                    else {
                        Branch(56);
                        if (x < fx) { // 0x501b54
                            Branch(57);
                            dx = fx - x;
                        }
                        else {
                            Branch(58);
                            dx = 0;
                        }
                    }
                    SetDword(kDistanceX, U(dx)); // 0x501b60
                    if (y > fy) {                // 0x501b5e, 0x501b66
                        Branch(59);
                        dy = y - fy;
                    }
                    else {
                        Branch(60);
                        if (y < fy) { // 0x501b6e
                            Branch(61);
                            dy = fy - y;
                        }
                        else {
                            Branch(62);
                            dy = 0;
                        }
                    }
                    SetDword(kDistanceY, U(dy)); // 0x501b7a
                    if (dx >= dy) {              // 0x501b78, 0x501b80
                        Branch(63);
                        d = dx;
                    }
                    else {
                        Branch(64);
                        d = dy;
                    }
                    priority = 10; // 0x501b84
                    goto take;
                default:
                    Branch(65); // 0x501bc1
                    goto next;
                }
            }
        smaller: // 0x501a6e: the tail cases 0 and 0x1c share, y not above the figure's
            if (y < fy) { // 0x501a6e
                Branch(66);
                dy = fy - y;
            }
            else {
                Branch(67);
                dy = 0;
            }
        larger: // 0x501a78
            SetDword(kDistanceY, U(dy)); // 0x501a7a
            if (dx >= dy) {              // 0x501a78, 0x501a80
                Branch(68);
                d = dx;
            }
            else {
                Branch(69);
                d = dy;
            }
            priority = 50; // 0x501a84
        take:                             // 0x501b89
            if (priority <= bestPriority) { // 0x501b89, 0x501b8d
                Branch(70);
                goto next;
            }
            Branch(71);
            if (d >= S(Dword(kTargetDistance))) { // 0x501b8f, 0x501b95
                Branch(72);
                goto next;
            }
            Branch(73);
            if (launch(x, y, fx, fy) == 0) { // 0x501b97 .. 0x501ba9
                Branch(74);
                goto next;
            }
            Branch(75);
            SetDword(kTargetDistance, U(d)); // 0x501baf
            best = i;
            bestPriority = priority;
        }
    next: // 0x501bc1
        ++i;
        if (i < count) { // 0x501bcc, 0x501bd6
            Branch(76);
            continue;
        }
        Branch(77);
        break;
    }
    if (best == 0) { // 0x501be3, 0x501be6
        Branch(78);
        return 0;
    }
    Branch(79);
    const u32 b = FigureRec(best) + kFigureTable;  // 0x501bee .. 0x501bf6
    const s32 bx = SignedWord(b + kFigureRecTileX); // 0x501bf9
    const s32 by = SignedWord(b + kFigureRecTileY); // 0x501c00
    SetDword(kWalkY, U(by));                        // 0x501c07
    SetDword(kWalkX, U(bx));                        // 0x501c0c
    return S(best);
}

// 0x5017a0 (x, y, distance, figure). The figures from 1 to the table's last in order (the test at the loop's bottom).
// The searcher is not left out. |dx| and |dy| are written to 0xf1395c and 0xf13958 before the company and distance
// tests; the distance is doubled after the test against the argument; can_launch_missile is asked only by a searcher of
// kind 0xb.
int __cdecl SoldierNearestEnemy(int x, int y, int distance, int figure)
{
    const FigureStatFn stat = core::site::Function<FigureStatFn>(kFigureStatSite);
    const LaunchFn launch = core::reimpl::Function<LaunchFn>(kCanLaunchMissile);
    const u32 s = FigureRec(U(figure)) + kFigureTable; // 0x5017a3 .. 0x5017bb
    u32 best = 0;                                        // 0x5017b3
    SetDword(kTargetDistance, 10000);                    // 0x5017be
    const s32 company = SignedWord(s + kFigureRecFormation); // 0x5017d0
    const u32 count = kFigureTable.Count(); // the end 0x501918 has, as many records as there are now
    for (u32 i = 1;;) {
        {
            const u32 f = FigureRec(i) + kFigureTable;
            if (Byte(f + kFigureRecState) != 1) { // 0x5017e0, 0x5017e4
                Branch(0);
                goto next;
            }
            Branch(1);
            if (Byte(f + kFigureRecAction) == 4) { // 0x5017ea, 0x5017ee
                Branch(2);
                goto next;
            }
            Branch(3);
            if (Byte(f + kFigureRecByte65) != 0) { // 0x5017f4 .. 0x5017f9
                Branch(4);
                goto next;
            }
            Branch(5);
            {
                const u8 kind = Byte(f + kFigureRecType); // 0x5017ff
                if (kind == 0x28) {                       // 0x501802, 0x501804
                    Branch(6);
                    goto soldier;
                }
                Branch(7);
                if (kind == 0x2a) { // 0x501806, 0x501808
                    Branch(8);
                    goto soldier;
                }
                Branch(9);
                if (kind == 0x29) { // 0x50180a, 0x50180c
                    Branch(10);
                    goto soldier;
                }
                Branch(11);
                if (kind == 0x3b) { // 0x50180e, 0x501810
                    Branch(12);
                    goto soldier;
                }
                Branch(13);
                if (kind != 0x44) { // 0x501812, 0x501814
                    Branch(14);
                    goto next;
                }
                Branch(15);
                if (stat(S(i), 0) != 8) { // 0x501821, 0x501829, 0x50182c
                    Branch(16);
                    goto next;
                }
                Branch(17);
                goto measure; // 0x501832
            }
        soldier: // 0x501834
        {
            const u8 kind = Byte(s + kFigureRecType); // 0x501834
            if (kind == 0xc) {                        // 0x50183a, 0x50183c
                Branch(18);
            }
            else {
                Branch(19);
                if (kind != 0xd) { // 0x50183e, 0x501840
                    Branch(20);
                    goto measure;
                }
                Branch(21);
            }
            const u8 action = Byte(s + kFigureRecAction); // 0x501842
            if (action == 0x11) {                         // 0x501848, 0x50184a
                Branch(22);
            }
            else {
                Branch(23);
                if (action != 0xb) { // 0x50184c, 0x50184e
                    Branch(24);
                    goto measure;
                }
                Branch(25);
            }
            if ((Byte(f + kFigureRecFlags10c) & 2u) != 0) { // 0x501850, 0x501857
                Branch(26);
                goto next;
            }
            Branch(27);
        }
        measure: // 0x50185d
        {
            const s32 fx = SignedWord(f + kFigureRecTileX); // 0x50185d
            const s32 fy = SignedWord(f + kFigureRecTileY); // 0x501865
            s32 dx, dy;
            if (x > fx) { // 0x501869, 0x50186b
                Branch(28);
                dx = S(U(x) - U(fx)); // 32 bits, wrapping as the original's sub
            }
            else {
                Branch(29);
                if (x < fx) { // 0x501873
                    Branch(30);
                    dx = S(U(fx) - U(x));
                }
                else {
                    Branch(31);
                    dx = 0;
                }
            }
            SetDword(kDistanceX, U(dx)); // 0x501881
            if (y > fy) {                // 0x501887, 0x501889
                Branch(32);
                dy = S(U(y) - U(fy));
            }
            else {
                Branch(33);
                if (y < fy) { // 0x501891
                    Branch(34);
                    dy = S(U(fy) - U(y));
                }
                else {
                    Branch(35);
                    dy = 0;
                }
            }
            SetDword(kDistanceY, U(dy)); // 0x50189d
            s32 d;
            if (dx < dy) { // 0x50189b, 0x5018a4
                Branch(36);
                d = dy;
            }
            else {
                Branch(37);
                d = dx;
            }
            const s32 only = S(Dword(FormationRec(U(company)) + kArmyTable + kFormationTarget)); // 0x5018a8 .. 0x5018b4
            if (only <= 0) {                                                                   // 0x5018bb, 0x5018bd
                Branch(38);
            }
            else {
                Branch(39);
                if (SignedWord(f + kFigureRecFormation) != only) { // 0x5018bf .. 0x5018c5
                    Branch(40);
                    goto next;
                }
                Branch(41);
            }
            if (d > distance) { // 0x5018c7, 0x5018cb
                Branch(42);
                goto next;
            }
            Branch(43);
            if (Word(f + kFigureRecTargetedBy) == 0) { // 0x5018cd, 0x5018d2
                Branch(44);
            }
            else {
                Branch(45);
                d = S(U(d) + U(d)); // 0x5018d4
            }
            if (d >= S(Dword(kTargetDistance))) { // 0x5018d6, 0x5018dc
                Branch(46);
                goto next;
            }
            Branch(47);
            if (Byte(s + kFigureRecType) != 0xb) { // 0x5018de, 0x5018e5
                Branch(48);
            }
            else {
                Branch(49);
                if (launch(x, y, fx, fy) == 0) { // 0x5018e7 .. 0x5018fd
                    Branch(50);
                    goto next;
                }
                Branch(51);
            }
            SetDword(kTargetDistance, U(d)); // 0x501903
            best = i;                        // 0x501909
        }
        }
    next: // 0x50190d
        ++i;
        if (i < count) { // 0x501918, 0x501922
            Branch(52);
            continue;
        }
        Branch(53);
        break;
    }
    return S(best); // 0x501928
}

// 0x4d9b80 (x1, y1, x2, y2). Figure 0 is the scratch figure: its cross-country position starts at 15 times the first
// tile (words), cross_country_init (still the original's) is given 15 times both tiles in 32 bits. Up to 1000 rounds
// of 8 steps; after each round the tile is the position divided by 15 (toward 0) and, once 6 rounds have gone by
// when the first tile has bits 0xc000, that tile's terrain is tested (0xc001 stops it; 8 with a building's low four
// bits too). The map's start offset is read again for the tile.
int __cdecl CanLaunchMissile(int x1, int y1, int x2, int y2)
{
    const StepFn delta = core::reimpl::Function<StepFn>(kCrossCountryDelta);
    const StepFn advanceY = core::reimpl::Function<StepFn>(kCrossCountryAdvanceY);
    const StepFn advanceX = core::reimpl::Function<StepFn>(kCrossCountryAdvanceX);
    const u32 f = kFigureTable;
    const u32 start = Dword(kMapStartOffset);                                     // 0x4d9b8a
    SetWord(f + kFigureRecCrossX, static_cast<u16>(U(x1) * 15u));                 // 0x4d9b96
    SetWord(f + kFigureRecCrossY, static_cast<u16>(U(y1) * 15u));                 // 0x4d9ba6
    s32 wait = 0;                                                                 // 0x4d9b91
    const u32 first = start + U(y1) * 228u + U(x1);                               // 0x4d9bad .. 0x4d9bb9
    if ((FixedDword(kTerrainGrid + first * 4u) & 0xc000u) == 0) {                      // 0x4d9bbb, 0x4d9bc6
        Branch(0);
    }
    else {
        Branch(1);
        wait = 6; // 0x4d9bc8
    }
    core::site::Function<InitFn>(kCrossCountryInitSite)(0, S(U(x1) * 15u), S(U(y1) * 15u), S(U(x2) * 15u),
                                                        S(U(y2) * 15u), 0); // 0x4d9bf5
    for (s32 round = 0;;) {
        for (s32 step = 0;;) {
            if (SignedWord(f + kFigureRecCrossLeftX) + SignedWord(f + kFigureRecCrossLeftY) <= 0) { // 0x4d9c03 .. 0x4d9c15
                Branch(2);
                return 1;
            }
            Branch(3);
            delta(0);                                // 0x4d9c1d
            if (Byte(f + kFigureRecCrossMajor) != 2) { // 0x4d9c22 .. 0x4d9c2e
                Branch(4);
                advanceX(0);                                    // 0x4d9c52
                if (SignedWord(f + kFigureRecCrossError) < 0) { // 0x4d9c5a, 0x4d9c62
                    Branch(5);
                }
                else {
                    Branch(6);
                    DecWord(f + kFigureRecCrossLeftY); // 0x4d9c64
                    advanceY(0);                       // 0x4d9c6d
                }
            }
            else {
                Branch(7);
                advanceY(0);                                    // 0x4d9c30
                if (SignedWord(f + kFigureRecCrossError) < 0) { // 0x4d9c38, 0x4d9c40
                    Branch(8);
                }
                else {
                    Branch(9);
                    DecWord(f + kFigureRecCrossLeftX); // 0x4d9c42
                    advanceX(0);                       // 0x4d9c4b
                }
            }
            ++step;
            if (step < 8) { // 0x4d9c75 .. 0x4d9c79
                Branch(10);
                continue;
            }
            Branch(11);
            break;
        }
        const s32 cx = SignedWord(f + kFigureRecCrossX); // 0x4d9c7b
        const u16 tx = static_cast<u16>(cx / 15);         // 0x4d9c82 .. 0x4d9ca1
        const s32 cy = SignedWord(f + kFigureRecCrossY); // 0x4d9c9a
        SetWord(f + kFigureRecTileX, tx);                 // 0x4d9ca8
        const u16 ty = static_cast<u16>(cy / 15);         // 0x4d9ca4 .. 0x4d9cb7
        SetWord(f + kFigureRecTileY, ty);                 // 0x4d9cbb
        if (wait != 0) {                                  // 0x4d9cb9, 0x4d9cc2
            Branch(12);
            --wait; // 0x4d9cc4
        }
        else {
            Branch(13);
            const u32 tile = Dword(kMapStartOffset) + U(static_cast<s16>(tx)) + U(static_cast<s16>(ty)) * 228u; // 0x4d9cc7 .. 0x4d9cde
            const u32 terrain = FixedDword(kTerrainGrid + tile * 4u); // 0x4d9ce1
            if ((terrain & 0xc001u) != 0) {                                                                    // 0x4d9ce8, 0x4d9ced
                Branch(14);
                return 0;
            }
            Branch(15);
            if ((terrain & 8u) == 0) { // 0x4d9cef, 0x4d9cf1
                Branch(16);
            }
            else {
                Branch(17);
                if ((FixedByte(kBitfieldsGrid + tile) & 0xfu) != 0) { // 0x4d9cf3, 0x4d9cfa
                    Branch(18);
                    return 0;
                }
                Branch(19);
            }
        }
        ++round;
        if (round < 1000) { // 0x4d9cfc .. 0x4d9d03
            Branch(20);
            continue;
        }
        Branch(21);
        return 0;
    }
}

// 0x4d98e0 (figure). The major direction is x only when +0x58 is 1. 16-bit arithmetic, stored as words: the error term
// first, then the distance left in the major direction lowered by one.
int __cdecl CrossCountryDelta(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4d98e0 .. 0x4d98ec
    const u32 f = rec + kFigureTable;
    const u8 major = Byte(f + kFigureRecCrossMajor); // 0x4d98ef
    const u16 e = Word(f + kFigureRecCrossError);   // 0x4d98f8
    if (major != 1) {                               // 0x4d98f5, 0x4d98ff
        Branch(0);
        const u16 left = Word(f + kFigureRecCrossLeftX); // 0x4d993a
        if (static_cast<s16>(e) >= 0) {                  // 0x4d9941, 0x4d9944
            Branch(1);
            const u16 t = static_cast<u16>(left - Word(f + kFigureRecCrossLeftY)); // 0x4d995a
            SetWord(f + kFigureRecCrossError, static_cast<u16>(e + 2u * t));      // 0x4d9961, 0x4d9964
        }
        else {
            Branch(2);
            SetWord(f + kFigureRecCrossError, static_cast<u16>(e + 2u * left)); // 0x4d9946 .. 0x4d994b
        }
        DecWord(f + kFigureRecCrossLeftY); // 0x4d9952, 0x4d996b
        return S(rec);
    }
    Branch(3);
    const u16 left = Word(f + kFigureRecCrossLeftY); // 0x4d9901
    if (static_cast<s16>(e) >= 0) {                  // 0x4d9908, 0x4d990b
        Branch(4);
        const u16 t = static_cast<u16>(left - Word(f + kFigureRecCrossLeftX)); // 0x4d9921
        SetWord(f + kFigureRecCrossError, static_cast<u16>(e + 2u * t));      // 0x4d9928, 0x4d992b
    }
    else {
        Branch(5);
        SetWord(f + kFigureRecCrossError, static_cast<u16>(e + 2u * left)); // 0x4d990d .. 0x4d9912
    }
    DecWord(f + kFigureRecCrossLeftX); // 0x4d9919, 0x4d9932
    return S(rec);
}

// 0x4d9b00 (figure). The two words are compared signed; equal: nothing written.
int __cdecl CrossCountryAdvanceY(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4d9b00 .. 0x4d9b0c
    const u32 f = rec + kFigureTable;
    const s16 c = static_cast<s16>(Word(f + kFigureRecCrossY));    // 0x4d9b0f
    const s16 t = static_cast<s16>(Word(f + kFigureRecCrossDestY)); // 0x4d9b16
    if (c < t) {                                                   // 0x4d9b1d, 0x4d9b20
        Branch(0);
        SetWord(f + kFigureRecCrossY, static_cast<u16>(c + 1)); // 0x4d9b23
        return S(rec);
    }
    Branch(1);
    if (c > t) { // 0x4d9b2b
        Branch(2);
        SetWord(f + kFigureRecCrossY, static_cast<u16>(c - 1)); // 0x4d9b2e
    }
    else {
        Branch(3);
    }
    return S(rec);
}

// 0x4d9b40 (figure). As cross_country_advance_y with +0x4a and +0x4e.
int __cdecl CrossCountryAdvanceX(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4d9b40 .. 0x4d9b4c
    const u32 f = rec + kFigureTable;
    const s16 c = static_cast<s16>(Word(f + kFigureRecCrossX));    // 0x4d9b4f
    const s16 t = static_cast<s16>(Word(f + kFigureRecCrossDestX)); // 0x4d9b56
    if (c < t) {                                                   // 0x4d9b5d, 0x4d9b60
        Branch(0);
        SetWord(f + kFigureRecCrossX, static_cast<u16>(c + 1)); // 0x4d9b63
        return S(rec);
    }
    Branch(1);
    if (c > t) { // 0x4d9b6b
        Branch(2);
        SetWord(f + kFigureRecCrossX, static_cast<u16>(c - 1)); // 0x4d9b6e
    }
    else {
        Branch(3);
    }
    return S(rec);
}

// 0x4fdb70 (figure). Only al is set: the rest of eax is figure * 0x184.
int __cdecl FigureBusyOrFlag10(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4fdb70 .. 0x4fdb7c
    const u32 f = rec + kFigureTable;
    const u8 action = Byte(f + kFigureRecAction); // 0x4fdb7f
    if (action == 0xe) {                          // 0x4fdb85, 0x4fdb88
        Branch(0);
        return S((rec & ~0xffu) | 1u);
    }
    Branch(1);
    if (action == 0x10) { // 0x4fdb8a, 0x4fdb8d
        Branch(2);
        return S((rec & ~0xffu) | 1u);
    }
    Branch(3);
    if ((Byte(f + kFigureRecFlags10c) & 0x10u) != 0) { // 0x4fdb8f, 0x4fdb96
        Branch(4);
        return S((rec & ~0xffu) | 1u);
    }
    Branch(5);
    return S(rec & ~0xffu);
}

// 0x4f1720 (figure). Only al is set: the rest of eax is figure * 0x184.
int __cdecl FigureIsPoseidon(int figure)
{
    const u32 rec = FigureRec(U(figure)); // 0x4f1720 .. 0x4f172c
    const u32 f = rec + kFigureTable;
    if (Byte(f + kFigureRecType) != 0x43) { // 0x4f172f, 0x4f1736
        Branch(0);
        return S(rec & ~0xffu);
    }
    Branch(1);
    if (Byte(f + kFigureRecByte0b) != 1) { // 0x4f1738, 0x4f173f
        Branch(2);
        return S(rec & ~0xffu);
    }
    Branch(3);
    return S((rec & ~0xffu) | 1u);
}

// 0x4ede40 (figure). The god is the figure's byte +0xb (0 .. 255, not checked against the 14 gods); eax holds it
// zero-extended before al is set, so the result is a whole 0 or 1.
int __thiscall GodHostileInPerson(void *self, int figure)
{
    static_cast<void>(self);
    const u32 god = Byte(FigureRec(U(figure)) + kFigureTable + kFigureRecByte0b); // 0x4ede40 .. 0x4ede4e
    const u32 g = kGods + god * kGodSize;                                           // 0x4ede55 .. 0x4ede5d
    if (Byte(g) != 1) {                                                             // 0x4ede60, 0x4ede66
        Branch(0);
        return 0;
    }
    Branch(1);
    if (Byte(g + 1) == 1) { // 0x4ede68, 0x4ede6e
        Branch(2);
        return 1;
    }
    Branch(3);
    return 0;
}

// 0x4f7e70 (figure, rings). The chains of figures on a tile (+0x8, sign-extended) are followed while the number is
// not 0, without a guard against a chain that comes back; the tile plus each ring offset is not checked. The rings'
// bounds are the exe's words at 0x5f07f4 (an empty ring when its start is not below the next one's).
int __thiscall FindKind3bNear(void *self, int figure, int rings)
{
    static_cast<void>(self);
    const u32 tile = Dword(FigureRec(U(figure)) + kFigureTable + kFigureRecGridOffset); // 0x4f7e70 .. 0x4f7e80
    s32 g = FixedSignedWord(kFigureGrid + tile * 2u);                                         // 0x4f7e87
    if (g == 0) {                                                                         // 0x4f7e8f, 0x4f7e91
        Branch(0);
    }
    else {
        Branch(1);
        for (;;) {
            const u32 f = FigureRec(U(g)) + kFigureTable;
            if (Byte(f + kFigureRecState) == 0) { // 0x4f7e9e .. 0x4f7ea6
                Branch(2);
            }
            else {
                Branch(3);
                if (Byte(f + kFigureRecType) != 0x3b) { // 0x4f7ea8, 0x4f7eaf
                    Branch(4);
                }
                else {
                    Branch(5);
                    if (Byte(f + kFigureRecAction) != 4) { // 0x4f7eb1, 0x4f7eb8
                        Branch(6);
                        return g;
                    }
                    Branch(7);
                }
            }
            g = SignedWord(f + kFigureRecNextOnTile); // 0x4f7ebe
            if (g != 0) {                             // 0x4f7ec5, 0x4f7ec7
                Branch(8);
                continue;
            }
            Branch(9);
            break;
        }
    }
    if (rings <= 0) { // 0x4f7ed5, 0x4f7ed7
        Branch(10);
        return 0;
    }
    Branch(11);
    for (s32 r = 0;;) {
        const s32 end = FixedSignedWord(kRingStarts + U(r) * 2u + 2u); // 0x4f7ede
        s32 j = FixedSignedWord(kRingStarts + U(r) * 2u);              // 0x4f7ee2
        if (j >= end) {                                           // 0x4f7ee6, 0x4f7ee8
            Branch(12);
        }
        else {
            Branch(13);
            for (;;) {
                const u32 at = U(SignedWord(kRingOffsets + U(j) * 2u)) + tile; // 0x4f7ef1, 0x4f7ef4
                s32 e = FixedSignedWord(kFigureGrid + at * 2u);                    // 0x4f7ef6
                if (e == 0) {                                                 // 0x4f7efe, 0x4f7f00
                    Branch(14);
                }
                else {
                    Branch(15);
                    for (;;) {
                        const u32 f = FigureRec(U(e)) + kFigureTable;
                        if (Byte(f + kFigureRecState) == 0) { // 0x4f7f0d, 0x4f7f14
                            Branch(16);
                        }
                        else {
                            Branch(17);
                            if (Byte(f + kFigureRecType) != 0x3b) { // 0x4f7f16, 0x4f7f1d
                                Branch(18);
                            }
                            else {
                                Branch(19);
                                if (Byte(f + kFigureRecAction) != 4) { // 0x4f7f1f, 0x4f7f26
                                    Branch(20);
                                    return e;
                                }
                                Branch(21);
                            }
                        }
                        e = SignedWord(f + kFigureRecNextOnTile); // 0x4f7f28
                        if (e != 0) {                             // 0x4f7f2f, 0x4f7f31
                            Branch(22);
                            continue;
                        }
                        Branch(23);
                        break;
                    }
                }
                ++j;
                if (j < end) { // 0x4f7f33 .. 0x4f7f39
                    Branch(24);
                    continue;
                }
                Branch(25);
                break;
            }
        }
        ++r;
        if (r < rings) { // 0x4f7f3b .. 0x4f7f4d
            Branch(26);
            continue;
        }
        Branch(27);
        return 0; // 0x4f7f4f
    }
}

// 0x4f8370 (figure, kind). The cursor is a dword compared signed with 0 and the number of records (2000, or as many as
// there are now); the search starts after it and stops at the last one (it does not wrap). The kind is compared as a
// whole dword with the zero-extended byte.
int __thiscall NextOwnedOfKind(void *self, int figure, int kind)
{
    static_cast<void>(self);
    const s32 cursor = S(Dword(FigureRec(U(figure)) + kFigureTable + kFigureRecCursor)); // 0x4f8373 .. 0x4f837f
    if (cursor < 0) {                                                                     // 0x4f8386, 0x4f8388
        Branch(0);
        return 0;
    }
    Branch(1);
    const s32 count = S(kFigureTable.Count());
    if (cursor >= count) { // 0x4f838a, 0x4f838f
        Branch(2);
        return 0;
    }
    Branch(3);
    s32 i = cursor + 1; // 0x4f8391
    if (i >= count) {   // 0x4f8392, 0x4f8397
        Branch(4);
        return 0;
    }
    Branch(5);
    for (;;) {
        const u32 f = FigureRec(U(i)) + kFigureTable;
        if (Byte(f + kFigureRecState) != 1) { // 0x4f83ae, 0x4f83b1
            Branch(6);
        }
        else {
            Branch(7);
            if (Byte(f + kFigureRecAction) == 4) { // 0x4f83b3, 0x4f83b6
                Branch(8);
            }
            else {
                Branch(9);
                if (static_cast<u32>(Byte(f + kFigureRecType)) != U(kind)) { // 0x4f83b8 .. 0x4f83bf
                    Branch(10);
                }
                else {
                    Branch(11);
                    if (Dword(f + kFigureRecClaim) == U(figure)) { // 0x4f83c1, 0x4f83c7
                        Branch(12);
                        return i;
                    }
                    Branch(13);
                }
            }
        }
        ++i;
        if (i < count) { // 0x4f83c9 .. 0x4f83d6
            Branch(14);
            continue;
        }
        Branch(15);
        return 0; // 0x4f83d8
    }
}

// 0x4d4910 (god, monster). The second argument is not read.
int __cdecl ApolloCanFightMonster(int god, int monster)
{
    static_cast<void>(monster);
    u32 r = U(core::site::Function<FigureStatFn>(kFigureStatSite)(god, 0)); // 0x4d4918
    if (r != 9u) {                                                         // 0x4d4923
        Branch(0);
        return S(r & ~0xffu);
    }
    Branch(1);
    r = U(god) * 97u;                                            // 0x4d4925 .. 0x4d492b
    if (Byte(r * 4u + kFigureTable + kFigureRecByte0b) != 3) { // 0x4d4935
        Branch(2);
        return S(r & ~0xffu);
    }
    Branch(3);
    void *const apollo = reinterpret_cast<void *>(static_cast<std::uintptr_t>(kApolloObject));
    r = U(core::site::Function<SanctuaryFn>(kGodSanctuaryGetSite)(apollo)); // 0x4d493c
    if (S(r) <= 0) {                                                       // 0x4d4943
        Branch(4);
        return S(r & ~0xffu);
    }
    Branch(5);
    r = U(core::site::Function<SanctuaryFn>(kGodSanctuaryActiveSite)(apollo)); // 0x4d494a
    if ((r & 0xffu) == 0) {                                                   // 0x4d4951
        Branch(6);
        return S(r & ~0xffu);
    }
    Branch(7);
    return S((r & ~0xffu) | 1u);
}

// 0x4d53d0 (attacker, target).
int __cdecl FigureMayAttackMythic(int attacker, int target)
{
    const u32 upper = U(attacker) & ~0xffu; // eax holds the attacker's number until a callee is called
    const u32 attackerKind = FigureRec(U(attacker)) + kFigureTable + kFigureRecType;
    const u8 kind = Byte(FigureRec(U(target)) + kFigureTable + kFigureRecType); // 0x4d53de
    if (kind == 0x43) {                                                           // 0x4d53ec
        Branch(0);
        if (Byte(attackerKind) == 0x43) { // 0x4d53fe
            Branch(2);
            void *const gods = reinterpret_cast<void *>(static_cast<std::uintptr_t>(kGodsObject));
            const u32 r = U(core::site::Function<GodsFn>(kGodsMayFightSite)(gods, attacker, target)); // 0x4d5407
            return S((r & ~0xffu) | ((r & 0xffu) != 0 ? 1u : 0u));                                   // 0x4d5410
        }
        Branch(3);
        Branch(4); // 0x4d5417: the target's kind is 0x43 here
        // 0x4d5428: taken only when the attacker's kind is 0x43 too, which 0x4d53fe has just found it is not (nothing
        // wrote in between): that side has no mark.
        Branch(40);
        return S(upper);
    }
    Branch(1);
    Branch(5);          // 0x4d5417
    if (kind == 0x45) { // 0x4d5432
        Branch(6);
        const u8 other = Byte(attackerKind); // 0x4d543c
        if (other != 0x43) {                 // 0x4d5446
            Branch(8);
            if (other != 0x44) { // 0x4d544b
                Branch(10);
                return S(upper);
            }
            Branch(11);
            const u32 r = U(core::site::Function<PairFn>(kHeroMonsterCheckSite)(target, attacker)); // 0x4d544f
            if ((r & 0xffu) == 0) {                                                                // 0x4d5459
                Branch(12);
                return S((r & ~0xffu) | 1u);
            }
            Branch(13);
            return S(r & ~0xffu);
        }
        Branch(9);
        Branch(14); // 0x4d5463: the target's kind is not 0x44
        return S(upper | 1u);
    }
    Branch(7);
    if (kind != 0x44) { // 0x4d5463
        Branch(14);
        return S(upper | 1u);
    }
    Branch(15);
    const u8 first = Byte(attackerKind); // 0x4d546d
    if (first == 0x43) {                 // 0x4d547d
        Branch(16);
        return S(upper | 1u);
    }
    Branch(17);
    if (first == 0x45) { // 0x4d5481
        Branch(18);
        return S(upper | 1u);
    }
    Branch(19);
    if (first == 0x44) { // 0x4d5485
        Branch(20);
        return S(upper | 1u);
    }
    Branch(21);
    const u32 stat = U(core::site::Function<FigureStatFn>(kFigureStatSite)(target, 0)); // 0x4d548a
    const u32 rest = stat & ~0xffu;
    const u8 other = Byte(attackerKind); // 0x4d5495: read again
    if (stat == 8u) {                    // 0x4d5497
        Branch(22);
        if (other == 0xb) { // 0x4d549b
            Branch(24);
            return S(rest | 1u);
        }
        Branch(25);
        if (other == 0xc) { // 0x4d549f
            Branch(26);
            return S(rest | 1u);
        }
        Branch(27);
        if (other == 0xd) { // 0x4d54a3
            Branch(28);
            return S(rest | 1u);
        }
        Branch(29);
        if (other == 0x3d) { // 0x4d54a7
            Branch(30);
            return S(rest | 1u);
        }
        Branch(31);
        if (other == 0x27) { // 0x4d54ab
            Branch(32);
            return S(rest | 1u);
        }
        Branch(33);
        return S(rest);
    }
    Branch(23);
    if (other == 0x28) { // 0x4d54b4
        Branch(34);
        return S(rest | 1u);
    }
    Branch(35);
    if (other == 0x29) { // 0x4d54b8
        Branch(36);
        return S(rest | 1u);
    }
    Branch(37);
    if (other == 0x2a) { // 0x4d54bc
        Branch(38);
        return S(rest | 1u);
    }
    Branch(39);
    return S(rest);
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
using core::reimpl::Thiscall;
using core::reimpl::Twice;

namespace {

// A field of every figure.
constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}

// The figures' +0x52 .. +0x57.
const Region kDeltaWrites[] = {FigureField(kFigureRecCrossLeftX, 6)};
// The figures' +0x4c.
const Region kAdvanceYWrites[] = {FigureField(kFigureRecCrossY, 2)};
// The figures' +0x4a.
const Region kAdvanceXWrites[] = {FigureField(kFigureRecCrossX, 2)};
// Figure 0's +0x11 (cross_country_init) and +0x14 .. +0x17; every figure's +0x4a .. +0x58: this function (+0x4a and
// +0x4c) and cross_country_init (+0x4e .. +0x58) write them on figure 0 only, but the three steps called through Ours
// declare those fields of every figure, and the core takes a registration only when its declared memory holds that
// of every Ours callee.
const Region kLaunchWrites[] = {{kFigureTable.address + kFigureRecByte11, 1},
                                {kFigureTable.address + kFigureRecTileX, 4},
                                FigureField(kFigureRecCrossX, 15)};
// The distance found, the tile found (0xf13940 .. 0xf13947), |dy| and |dx| (0xf13958 .. 0xf1395f), the byte +0x6a of
// every company (figure_stat), and what can_launch_missile declares.
const Region kPriorityWrites[] = {{kTargetDistance, 4},
                                  {kWalkY, 8},
                                  {kDistanceY, 8},
                                  Region(kArmyTable.address + kFormationByte6a, 1, kArmyTable.size, kArmyTable.count),
                                  {kFigureTable.address + kFigureRecByte11, 1},
                                  {kFigureTable.address + kFigureRecTileX, 4},
                                  FigureField(kFigureRecCrossX, 15)};
// As missile_target_by_priority without the tile found.
const Region kNearestWrites[] = {{kTargetDistance, 4},
                                 {kDistanceY, 8},
                                 Region(kArmyTable.address + kFormationByte6a, 1, kArmyTable.size, kArmyTable.count),
                                 {kFigureTable.address + kFigureRecByte11, 1},
                                 {kFigureTable.address + kFigureRecTileX, 4},
                                 FigureField(kFigureRecCrossX, 15)};
// The figures' +0x24 .. +0x27, +0x38 and +0x80, and what missile_target_by_priority writes (figure 0's +0x11, +0x14
// .. +0x17, every figure's +0x4a .. +0x58).
const Region kSentryWrites[] = {FigureField(kFigureRecDestX, 4),
                                FigureField(kFigureRecAction, 1),
                                FigureField(kFigureRecSentryWait, 1),
                                {kTargetDistance, 4},
                                {kWalkY, 8},
                                {kDistanceY, 8},
                                Region(kArmyTable.address + kFormationByte6a, 1, kArmyTable.size, kArmyTable.count),
                                {kFigureTable.address + kFigureRecByte11, 1},
                                {kFigureTable.address + kFigureRecTileX, 4},
                                FigureField(kFigureRecCrossX, 15)};

// The byte +0x6a of every company (figure_stat); the other callees write nothing.
const Region kFightWrites[] = {Region(kArmyTable.address + kFormationByte6a, 1, kArmyTable.size, kArmyTable.count)};

const Callee kApolloCallees[] = {Twice(kFigureStatSite), Twice(kGodSanctuaryGetSite), Twice(kGodSanctuaryActiveSite)};
const Callee kMythicCallees[] = {Twice(kGodsMayFightSite), Twice(kHeroMonsterCheckSite), Twice(kFigureStatSite)};
const Callee kSentryCallees[] = {Twice(kFigureStatSite), Ours(kMissileTargetByPriority)};
const Callee kSearchCallees[] = {Twice(kFigureStatSite), Ours(kCanLaunchMissile)};
const Callee kLaunchCallees[] = {Twice(kCrossCountryInitSite), Ours(kCrossCountryDelta), Ours(kCrossCountryAdvanceY),
                                 Ours(kCrossCountryAdvanceX)};

} // namespace

const Replaced kTowerSentryPickTarget{"tower_sentry_pick_target", 0x4d0080, {0xa1, 0xd4, 0x57, 0xef, 0x00, 0x56, 0x85, 0xc0},
                                      Cdecl(1), Stateful(&TowerSentryPickTarget, kSentryWrites), Calls(kSentryCallees),
                                      Branches(14)};
const Replaced kMissileTargetByPriority{"missile_target_by_priority", 0x501940,
                                        {0x83, 0xec, 0x0c, 0x8b, 0x4c, 0x24, 0x10, 0x8b}, Cdecl(2),
                                        Stateful(&MissileTargetByPriority, kPriorityWrites), Calls(kSearchCallees),
                                        Branches(80)};
const Replaced kSoldierNearestEnemy{"soldier_nearest_enemy", 0x5017a0, {0x83, 0xec, 0x08, 0x8b, 0x44, 0x24, 0x18, 0x53},
                                    Cdecl(4), Stateful(&SoldierNearestEnemy, kNearestWrites), Calls(kSearchCallees),
                                    Branches(54)};
const Replaced kCanLaunchMissile{"can_launch_missile", 0x4d9b80, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
                                 Cdecl(4), Stateful(&CanLaunchMissile, kLaunchWrites), Calls(kLaunchCallees),
                                 Branches(22)};
const Replaced kCrossCountryDelta{"cross_country_delta", 0x4d98e0, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                  Cdecl(1), Stateful(&CrossCountryDelta, kDeltaWrites), Branches(6)};
const Replaced kCrossCountryAdvanceY{"cross_country_advance_y", 0x4d9b00, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                     Cdecl(1), Stateful(&CrossCountryAdvanceY, kAdvanceYWrites), Branches(4)};
const Replaced kCrossCountryAdvanceX{"cross_country_advance_x", 0x4d9b40, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                     Cdecl(1), Stateful(&CrossCountryAdvanceX, kAdvanceXWrites), Branches(4)};
const Replaced kFigureBusyOrFlag10{"figure_busy_or_flag10", 0x4fdb70, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                   Cdecl(1), Pure(&FigureBusyOrFlag10), Branches(6)};
const Replaced kFigureIsPoseidon{"figure_is_poseidon", 0x4f1720, {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x04, 0x49, 0xc1},
                                 Cdecl(1), Pure(&FigureIsPoseidon), Branches(4)};
const Replaced kGodHostileInPerson{"god_hostile_in_person", 0x4ede40, {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
                                   Thiscall(1), Pure(&GodHostileInPerson), Branches(4)};
const Replaced kFindKind3bNear{"find_kind3b_near", 0x4f7e70, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
                               Thiscall(2), Pure(&FindKind3bNear), Branches(28)};
const Replaced kNextOwnedOfKind{"next_owned_of_kind", 0x4f8370, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d},
                                Thiscall(2), Pure(&NextOwnedOfKind), Branches(16)};
const Replaced kApolloCanFightMonster{"apollo_can_fight_monster", 0x4d4910, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x6a, 0x00, 0x56},
                                      Cdecl(2), Stateful(&ApolloCanFightMonster, kFightWrites), Calls(kApolloCallees),
                                      Branches(8)};
const Replaced kFigureMayAttackMythic{"figure_may_attack_mythic", 0x4d53d0, {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d, 0x04},
                                      Cdecl(2), Stateful(&FigureMayAttackMythic, kFightWrites), Calls(kMythicCallees),
                                      Branches(41)};

} // namespace zeus::reimpl
