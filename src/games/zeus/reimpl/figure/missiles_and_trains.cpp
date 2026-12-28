// What a figure of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) sends off or takes along, written from the
// disassembly (0x4d9d70, 0x4adf30, 0x4127e0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken), reads and writes have the original's width, order and number, and eax is returned whole, also where
// it is only what the last instruction left. The sides the original cannot reach have no mark (each says why); the
// other sides of those jumps have the last numbers. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/missiles_and_trains.h"

#include "games/zeus/reimpl/calc_direction.h"
#include "games/zeus/reimpl/figure/figure_making.h"
#include "games/zeus/reimpl/figure/record_access.h"
#include "games/zeus/reimpl/figure_services.h"
#include "games/zeus/reimpl/figure_targets.h"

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

using OneFn = int(__cdecl *)(int);
using DirectionFn = int(__cdecl *)(int x1, int y1, int x2, int y2);
using CrossInitFn = int(__cdecl *)(int figure, int x1, int y1, int x2, int y2, int flag);

constexpr u32 kPresentFigure = 0xef57ec; // dword
constexpr u32 kClears92 = 0x777286;      // byte: 0 leaves the present figure's +0x92 alone
constexpr int kCart = 0x1c, kThrown = 0xb;

} // namespace

// 0x4d9d70. The last part is about the present figure, which need not be the one that shoots. Marks: 0, 1 no figure
// made (0x4d9d92); the present figure's kind: 2, 3 0x27 (0x4d9e4a); 4, 5 0x2e (0x4d9e4f); 6, 7 not 0x43 (0x4d9e54);
// 8, 9 the byte 0x777286 is 0 (0x4d9e5e).
int __cdecl FigureLaunchMissile(int shooter, int x, int y, int targetX, int targetY, int kind)
{
    const s32 made = Function<FigureCreateFn>(kFigureCreateSite)(1, kind, x, y, 0, 1); // 0x4d9d86
    if (made == 0) {                                                                   // 0x4d9d92
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 m = FigureAt(made);
    SetByte(m + 0x1c, 0xa); // 0x4d9db4
    SetWord(m + 0x5a, U(shooter));
    SetWord(m + 0x24, U(targetX));
    SetWord(m + 0x26, U(targetY));
    const s32 y1 = SignedWord(m + 0x4c); // 0x4d9dd3
    const s32 x1 = SignedWord(m + 0x4a);
    Function<CrossInitFn>(kCrossCountryInitSite)(made, x1, y1, S(U(targetX) * 15u), S(U(targetY) * 15u), 1); // 0x4d9df0
    const u32 way = U(Function<DirectionFn>(kCalcMissileDirection)(x, y, targetX, targetY));                 // 0x4d9e05
    SetByte(m + 0x11, way << 1);                                                                             // 0x4d9e17
    const u8 height = Byte(FigureAt(shooter) + 0x78);                                                        // 0x4d9e1d
    const u32 present = FigureAt(S(Dword(kPresentFigure)));
    SetByte(m + 0x78, height + 0x12u);   // 0x4d9e30
    const u8 its = Byte(present + 0x0a); // 0x4d9e41
    if (its == 0x27) {
        Branch(2);
    }
    else {
        Branch(3);
        if (its == 0x2e) {
            Branch(4);
        }
        else {
            Branch(5);
            if (its != 0x43) {
                Branch(6);
                return made;
            }
            Branch(7);
        }
    }
    if (Byte(kClears92) == 0) { // 0x4d9e5e
        Branch(8);
        return made;
    }
    Branch(9);
    SetByte(present + 0x92, 0); // 0x4d9e60
    return made;
}

namespace {

// 0x4adfb5: a cart could not be made. eax: the present figure's number.
int CartFailed()
{
    const u32 present = Dword(kPresentFigure);
    SetByte(FigureAt(S(present)) + 0x0e, 2); // 0x4adfc6
    return S(present);
}

} // namespace

// 0x4adf30. The carts follow one another by +0x68: the first of the loop follows the present figure, each other one the
// one before it, and the one made first (the state 7) comes last. Marks: 0, 1 the load's hundreds less 1 are above 3
// (0x4adf6f); 2, 3 not below 0 (0x4adf73); 4, 5 they are not 3 (0x4adfe3); 6, 7 the present figure's +0xb is not 0xb
// (0x4adfec); 8, 9 the first cart is made (0x4adfb3); 10, 11 0x4200f0 says no (0x4ae000); 12, 13 another cannot be
// made (0x4ae051); 14, 15 more to make (0x4ae08a).
// Two sides have no mark: 0x4adfd5 always jumps (the only way to it is from 0x4adf73, with 3 or less): 16; and
// 0x4ae011, which passes the loop over for a count of 0 or less, never does (the count is 1 .. 4 on every way there):
// 17.
int __cdecl CartTrainCreate(int state)
{
    const u32 present = Dword(kPresentFigure); // 0x4adf30
    const u32 c = FigureAt(S(present));
    const s32 load = SignedWord(c + 0x74); // 0x4adf4c
    const s32 home = SignedWord(c + 0x5a); // 0x4adf5b
    const s32 hundreds = load / 100 - 1;   // 0x4adf53 .. 0x4adf68
    s32 count;
    bool full = false;
    if (hundreds > 3) { // 0x4adf6f
        Branch(0);
        count = 3;
        full = true;
    }
    else {
        Branch(1);
        if (hundreds >= 0) { // 0x4adf73
            Branch(2);
            if (hundreds <= 3) { // 0x4adfd5: always (no mark on the other side)
                Branch(16);
                count = hundreds;
                if (count != 3) { // 0x4adfe3
                    Branch(4);
                    ++count;
                }
                else {
                    Branch(5);
                    full = true;
                }
            }
            else {
                count = 3;
                full = true;
            }
        }
        else {
            Branch(3);
            count = 1;
        }
    }
    if (full) {
        if (Byte(c + 0x0b) != 0xb) { // 0x4adfec
            Branch(6);
            ++count;
        }
        else {
            Branch(7);
            count = 1;
        }
    }
    const u32 b = BuildingAt(home);
    const s32 y = SignedWord(c + 0x16); // 0x4adf78
    const s32 x = SignedWord(c + 0x14);
    const s32 first = Function<FigureCreateFn>(kFigureCreateSite)(Byte(b + 1), kCart, x, y, 0, 1); // 0x4adfa7
    if (first == 0) {                                                                               // 0x4adfb3
        Branch(9);
        return CartFailed();
    }
    Branch(8);
    if ((U(Function<OneFn>(kScienceNamesSite)(0)) & 0xffu) == 0) { // 0x4adff6
        Branch(10);
    }
    else {
        Branch(11);
        count = 1;
    }
    u32 before = present;
    if (count > 0) { // 0x4ae011: always (no mark on the other side)
        Branch(17);
        for (s32 i = 0;;) {
            const u32 now = FigureAt(S(Dword(kPresentFigure))); // 0x4ae013
            const s32 toY = SignedWord(now + 0x16);             // 0x4ae029
            const s32 toX = SignedWord(now + 0x14);
            const s32 made =
                Function<FigureCreateFn>(kFigureCreateSite)(Byte(b + 1), kCart, toX, toY, 0, 1); // 0x4ae047
            if (made == 0) {                                                                     // 0x4ae051
                Branch(12);
                return CartFailed();
            }
            Branch(13);
            ++i;
            const u32 t = FigureAt(made);
            SetByte(t + 0x38, 6); // 0x4ae063
            SetWord(t + 0x68, before);
            SetWord(t + 0x5a, 0);
            SetWord(t + 0x36, 0);
            SetWord(t + 0x44, 0);
            before = U(made);
            if (i < count) { // 0x4ae08a
                Branch(14);
                continue;
            }
            Branch(15);
            break;
        }
    }
    const u32 last = FigureAt(S(Dword(kPresentFigure))); // 0x4ae090
    const u32 f = FigureAt(first);
    SetByte(f + 0x38, 7);                  // 0x4ae0ac
    SetByte(f + 0x0b, Byte(last + 0x7a)); // 0x4ae0b9
    SetWord(f + 0x68, before);
    SetWord(f + 0x5a, 0);
    SetWord(f + 0x36, 0);
    SetWord(f + 0x44, 0);
    SetWord(last + 0x36, 0x1e);     // 0x4ae0e1
    SetByte(last + 0x38, U(state)); // 0x4ae0eb
    return S(WithLow(U(first) * ::zeus::kFigureTable.size, U(state)));
}

// 0x4127e0. 0x4104d0 answers with the address of the new figure's record, which is where the table is now: the record
// is reached through that address, not counted anew. Marks: 0, 1 no figure made (0x412833).
int __cdecl EffectShootAtBuilding(int figure, int building)
{
    const u32 f = FigureAt(figure);
    const s32 fromY = SignedWord(f + 0x16); // 0x41280c
    const s32 fromX = SignedWord(f + 0x14);
    const u32 r =
        U(Function<EffectCreateFn>(kEffectCreateSite)(kThrown, fromX, fromY, 0, 0, 0, 0, 0, 0, 0)); // 0x412827
    if (r == 0) {                                                                                   // 0x412833
        Branch(0);
        return 0;
    }
    Branch(1);
    const u32 b = BuildingAt(building);
    const s32 toX = SignedWord(b + 6); // 0x412835
    SetFixedWord(r + 0x24, U(toX));
    const s32 toY = SignedWord(b + 8);
    SetFixedWord(r + 0x26, U(toY));
    SetFixedByte(r + 0x59, 2);
    const s32 x1 = FixedSignedWord(r + 0x4a); // 0x412858
    const s32 y1 = FixedSignedWord(r + 0x4c);
    // The record's number (0x41286b .. 0x412880).
    const s32 n = S(r - ::zeus::kFigureTable.Start()) / static_cast<s32>(::zeus::kFigureTable.size);
    Function<CrossInitFn>(kCrossCountryInitSite)(n, x1, y1, toX * 15, toY * 15, 1); // 0x412883
    const s32 y2 = FixedSignedWord(r + 0x26);                                       // 0x412888
    const s32 x2 = FixedSignedWord(r + 0x24);
    const s32 yNow = FixedSignedWord(r + 0x16);
    const s32 xNow = FixedSignedWord(r + 0x14);
    SetFixedByte(r + 0x11, U(Function<DirectionFn>(kCalcMissileShooterDirection)(xNow, yNow, x2, y2))); // 0x4128a1
    SetFixedWord(r + 0x178, U(building));                                                               // 0x4128a7
    return S(r);
}

namespace {

// All that the three write themselves, and 0x4d9980 for them, lies in figures' records.
const Region kMissileWrites[] = {ZEUS_FIGURE_CREATE_WRITES};
const Region kTrainWrites[] = {ZEUS_FIGURE_CREATE_WRITES};
const Region kThrownWrites[] = {ZEUS_FIGURE_CREATE_WRITES, kEffectCountWrites};

const Callee kMissileCallees[] = {Twice(kFigureCreateSite), Twice(kCrossCountryInitSite), Ours(kCalcMissileDirection)};
const Callee kTrainCallees[] = {Twice(kFigureCreateSite), Twice(kScienceNamesSite)};
const Callee kThrownCallees[] = {Twice(kEffectCreateSite), Twice(kCrossCountryInitSite),
                                 Ours(kCalcMissileShooterDirection)};

} // namespace

const Replaced kFigureLaunchMissile{"missile_launch", 0x4d9d70, {0x8b, 0x44, 0x24, 0x0c, 0x8b, 0x4c, 0x24, 0x08},
                                    Cdecl(6), Stateful(&FigureLaunchMissile, kMissileWrites), Calls(kMissileCallees),
                                    Branches(10)};
const Replaced kCartTrainCreate{"cart_train", 0x4adf30, {0xa1, 0xec, 0x57, 0xef, 0x00, 0x83, 0xec, 0x08}, Cdecl(1),
                                Stateful(&CartTrainCreate, kTrainWrites), Calls(kTrainCallees), Branches(18)};
const Replaced kEffectShootAtBuilding{"effect_at_building", 0x4127e0, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x8b, 0x5c, 0x24},
                                      Cdecl(2), Stateful(&EffectShootAtBuilding, kThrownWrites), Calls(kThrownCallees),
                                      Branches(2)};

} // namespace zeus::reimpl
