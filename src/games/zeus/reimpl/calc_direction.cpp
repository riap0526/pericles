// The three direction functions of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly.
//
// Each one reads only its four stack arguments (x1, y1, x2, y2), writes no memory and calls nothing. The code follows
// the original's jumps one by one: every conditional jump, and every al it sets to 1 or 0 from a comparison without a
// jump, has a branch mark on each of its sides here; the comment at each mark gives the original's address.
// Two marks of one instruction are "taken" (the jump is made, al is set to 1) and "not taken".
//
// The whole eax is the original's: the original sets only al on most paths, and the bits above are whatever eax held
// (an argument, or the percentage below). Every arithmetic step is done on 32-bit unsigned values, so a difference or a
// multiplication wraps around as the original's does; the comparisons are signed, as the original's jumps are. ecx,
// edx and the flags are not reproduced (no call site reads them after the call).
#include "games/zeus/reimpl/calc_direction.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;

namespace {

using u32 = std::uint32_t;
using s32 = std::int32_t;

constexpr u32 U(int v)
{
    return static_cast<u32>(v);
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
// eax with al replaced (the bits above it are kept).
constexpr u32 Al(u32 eax, u32 al)
{
    return (eax & 0xffffff00u) | (al & 0xffu);
}
constexpr int Ret(u32 eax)
{
    return static_cast<int>(eax);
}
// Signed: the dividend is eax sign-extended, the quotient rounds toward zero. The original faults only for
// 0x80000000 / -1; so does this (the same instruction).
s32 Divide(u32 dividend, u32 divisor)
{
    return S(dividend) / S(divisor);
}

} // namespace

// 0x58cff0. eax = x1, ecx = x2, compared; every return path the arguments can reach loads eax = y1 first. Three sides
// cannot be reached by any arguments (each is excluded by the two comparisons of the same pair of values just before
// it) and have no mark: 0x58d012 taken, 0x58d02f taken, 0x58d049 not taken. They still return what the original
// would.
int __cdecl CalcGeneralDirection(int x1, int y1, int x2, int y2)
{
    u32 eax;
    if (x1 <= x2) { // 0x58cffa
        Branch(0);
        goto at_58d017;
    }
    Branch(1);
    eax = U(y1); // 0x58cffc
    if (y1 <= y2) { // 0x58d006
        Branch(2);
        if (y1 != y2) { // 0x58d00b
            Branch(4);
            if (y1 >= y2) { // 0x58d012 (taken: cannot be reached)
                return Ret(Al(eax, 8));
            }
            Branch(6);
            return Ret(Al(eax, 5));
        }
        Branch(5);
        return Ret(Al(eax, 6));
    }
    Branch(3);
    return Ret(Al(eax, 7));

at_58d017:
    if (x1 != x2) { // 0x58d017 (the flags of x1 : x2)
        Branch(7);
        eax = U(x1);
        if (x1 >= x2) { // 0x58d02f (taken: cannot be reached; eax is still x1 there)
            return Ret(Al(eax, 8));
        }
        Branch(13);
        eax = U(y1); // 0x58d031
        if (y1 <= y2) { // 0x58d03b
            Branch(14);
            if (y1 != y2) { // 0x58d040
                Branch(16);
                if (y1 < y2) { // 0x58d049 (al is 3 already; not taken: cannot be reached)
                    Branch(18);
                    return Ret(Al(eax, 3));
                }
                return Ret(Al(eax, 8));
            }
            Branch(17);
            return Ret(Al(eax, 2));
        }
        Branch(15);
        return Ret(Al(eax, 1));
    }
    Branch(8);
    eax = U(y1); // 0x58d019
    if (y1 <= y2) { // 0x58d023
        Branch(9);
        if (y1 >= y2) { // 0x58d028
            Branch(11);
            return Ret(Al(eax, 8));
        }
        Branch(12);
        return Ret(Al(eax, 4));
    }
    Branch(10);
    return Ret(Al(eax, 0)); // al alone
}

// 0x58d1f0. The first part (up to 0x58d263) is the same as 0x58d050's: dx = |x1 - x2| (esi) and dy = |y1 - y2| (ecx),
// each the larger minus the smaller, then the percentage p (eax): dx > dy: 0 when dy is 0, else 100 dx / dy; dx = dy:
// 100; dx < dy: 0 when dx is 0, else -(100 dy / dx).
int __cdecl CalcMissileShooterDirection(int x1, int y1, int x2, int y2)
{
    u32 dx, dy, p, eax;
    if (x1 <= x2) { // 0x58d1fe
        Branch(0);
        dx = U(x2) - U(x1);
    }
    else {
        Branch(1);
        dx = U(x1) - U(x2);
    }
    if (y1 <= y2) { // 0x58d214
        Branch(2);
        dy = U(y2) - U(y1);
    }
    else {
        Branch(3);
        dy = U(y1) - U(y2);
    }
    if (S(dx) <= S(dy)) { // 0x58d222
        Branch(4);
        if (S(dx) >= S(dy)) { // 0x58d23e
            Branch(8);
            p = 100; // 0x58d25e
        }
        else {
            Branch(9);
            if (dx == 0) { // 0x58d242
                Branch(10);
                p = 0; // the 0 is negated as well
            }
            else {
                Branch(11);
                p = 0u - U(Divide(dy * 100u, dx)); // signed; the quotient is negated
            }
        }
    }
    else {
        Branch(5);
        if (dy == 0) { // 0x58d226
            Branch(6);
            p = 0;
        }
        else {
            Branch(7);
            p = U(Divide(dx * 100u, dy)); // signed
        }
    }

    // 0x58d263: x1 and x2 are compared
    if (x1 != x2) { // 0x58d265
        Branch(12);
        goto at_58d27a;
    }
    Branch(13);
    if (y1 > y2) { // 0x58d269
        Branch(14);
        return Ret(Al(p, 0)); // 0x58d30e
    }
    Branch(15);
    if (y1 >= y2) { // 0x58d26f (on to 0x58d278: x1 and x2 compared again)
        Branch(16);
        goto at_58d27a;
    }
    Branch(17);
    return Ret(Al(p, 4));

at_58d27a:
    if (x1 <= x2) { // 0x58d27a
        Branch(18);
        goto at_58d2c6;
    }
    Branch(19);
    if (y1 == y2) { // 0x58d27e (not taken)
        Branch(21);
        return Ret(Al(p, 6));
    }
    Branch(20);
    if (y1 <= y2) { // 0x58d287
        Branch(22);
        if (S(p) < 400) { // 0x58d2ad
            Branch(28);
            // 0x58d2b6: al is 1 above -400, else 0; then 4 is added to the whole eax
            if (S(p) > -400) {
                Branch(30);
                eax = Al(p, 1);
            }
            else {
                Branch(31);
                eax = Al(p, 0);
            }
            return Ret(eax + 4u);
        }
        Branch(29);
        return Ret(Al(p, 6));
    }
    Branch(23);
    if (S(p) < 400) { // 0x58d28e
        Branch(24);
        // 0x58d297: al is 1 up to -400, else 0; then the whole eax is lowered by 1 and cut to 3 bits
        if (S(p) <= -400) {
            Branch(26);
            eax = Al(p, 1);
        }
        else {
            Branch(27);
            eax = Al(p, 0);
        }
        return Ret((eax - 1u) & 7u);
    }
    Branch(25);
    return Ret(Al(p, 6));

at_58d2c6:
    if (x1 >= x2) { // 0x58d2c6 (the flags of x1 : x2)
        Branch(32);
        return Ret(Al(p, 0)); // 0x58d30e
    }
    Branch(33);
    if (y1 == y2) { // 0x58d2ca (not taken)
        Branch(35);
        return Ret(Al(p, 2));
    }
    Branch(34);
    if (y1 <= y2) { // 0x58d2d3
        Branch(36);
        if (S(p) < 400) { // 0x58d2f5
            Branch(42);
            // 0x58d2fe: al is 1 up to -400, else 0; then 3 is added to the whole eax
            if (S(p) <= -400) {
                Branch(44);
                eax = Al(p, 1);
            }
            else {
                Branch(45);
                eax = Al(p, 0);
            }
            return Ret(eax + 3u);
        }
        Branch(43);
        return Ret(Al(p, 2));
    }
    Branch(37);
    if (S(p) < 400) { // 0x58d2da
        Branch(38);
        // 0x58d2e3: al is 1 above -400, else 0
        if (S(p) > -400) {
            Branch(40);
            return Ret(Al(p, 1));
        }
        Branch(41);
        return Ret(Al(p, 0));
    }
    Branch(39);
    return Ret(Al(p, 2));
}

// 0x58d050. The first part is the same as 0x58d1f0's (above); the thresholds are 500, 200, -200 and -500.
int __cdecl CalcMissileDirection(int x1, int y1, int x2, int y2)
{
    u32 dx, dy, p, eax;
    if (x1 <= x2) { // 0x58d05e
        Branch(0);
        dx = U(x2) - U(x1);
    }
    else {
        Branch(1);
        dx = U(x1) - U(x2);
    }
    if (y1 <= y2) { // 0x58d074
        Branch(2);
        dy = U(y2) - U(y1);
    }
    else {
        Branch(3);
        dy = U(y1) - U(y2);
    }
    if (S(dx) <= S(dy)) { // 0x58d082
        Branch(4);
        if (S(dx) >= S(dy)) { // 0x58d09e
            Branch(8);
            p = 100; // 0x58d0be
        }
        else {
            Branch(9);
            if (dx == 0) { // 0x58d0a2
                Branch(10);
                p = 0; // the 0 is negated as well
            }
            else {
                Branch(11);
                p = 0u - U(Divide(dy * 100u, dx)); // signed; the quotient is negated
            }
        }
    }
    else {
        Branch(5);
        if (dy == 0) { // 0x58d086
            Branch(6);
            p = 0;
        }
        else {
            Branch(7);
            p = U(Divide(dx * 100u, dy)); // signed
        }
    }

    // 0x58d0c3: x1 and x2 are compared
    if (x1 != x2) { // 0x58d0c5
        Branch(12);
        goto at_58d0da;
    }
    Branch(13);
    if (y1 > y2) { // 0x58d0c9
        Branch(14);
        return Ret(Al(p, 0)); // 0x58d1e2
    }
    Branch(15);
    if (y1 >= y2) { // 0x58d0cf (on to 0x58d0d8: x1 and x2 compared again)
        Branch(16);
        goto at_58d0da;
    }
    Branch(17);
    return Ret(Al(p, 8));

at_58d0da:
    if (x1 <= x2) { // 0x58d0da
        Branch(18);
        goto at_58d162;
    }
    Branch(19);
    if (y1 == y2) { // 0x58d0e2 (not taken)
        Branch(21);
        return Ret(Al(p, 12));
    }
    Branch(20);
    if (y1 <= y2) { // 0x58d0eb
        Branch(22);
        if (S(p) >= 500) { // 0x58d12d (not taken)
            Branch(33);
            return Ret(Al(p, 12));
        }
        Branch(32);
        if (S(p) >= 200) { // 0x58d13b (not taken)
            Branch(35);
            return Ret(Al(p, 11));
        }
        Branch(34);
        if (S(p) > -200) { // 0x58d149 (not taken)
            Branch(37);
            return Ret(Al(p, 10));
        }
        Branch(36);
        // 0x58d152: al is 1 above -500, else 0; then 8 is added to the whole eax
        if (S(p) > -500) {
            Branch(38);
            eax = Al(p, 1);
        }
        else {
            Branch(39);
            eax = Al(p, 0);
        }
        return Ret(eax + 8u);
    }
    Branch(23);
    if (S(p) >= 500) { // 0x58d0f2 (not taken)
        Branch(25);
        return Ret(Al(p, 12));
    }
    Branch(24);
    if (S(p) >= 200) { // 0x58d100 (not taken)
        Branch(27);
        return Ret(Al(p, 13));
    }
    Branch(26);
    if (S(p) > -200) { // 0x58d10e (not taken)
        Branch(29);
        return Ret(Al(p, 14));
    }
    Branch(28);
    // 0x58d117: al is 1 up to -500, else 0; then the whole eax is lowered by 1 and cut to 4 bits
    if (S(p) <= -500) {
        Branch(30);
        eax = Al(p, 1);
    }
    else {
        Branch(31);
        eax = Al(p, 0);
    }
    return Ret((eax - 1u) & 0xfu);

at_58d162:
    if (x1 >= x2) { // 0x58d162 (the flags of x1 : x2)
        Branch(40);
        return Ret(Al(p, 0)); // 0x58d1e2
    }
    Branch(41);
    if (y1 == y2) { // 0x58d166 (not taken)
        Branch(43);
        return Ret(Al(p, 4));
    }
    Branch(42);
    if (y1 <= y2) { // 0x58d16f
        Branch(44);
        if (S(p) >= 500) { // 0x58d1ad (not taken)
            Branch(55);
            return Ret(Al(p, 4));
        }
        Branch(54);
        if (S(p) >= 200) { // 0x58d1bb (not taken)
            Branch(57);
            return Ret(Al(p, 5));
        }
        Branch(56);
        if (S(p) > -200) { // 0x58d1c9 (not taken)
            Branch(59);
            return Ret(Al(p, 6));
        }
        Branch(58);
        // 0x58d1d2: al is 1 up to -500, else 0; then 7 is added to the whole eax
        if (S(p) <= -500) {
            Branch(60);
            eax = Al(p, 1);
        }
        else {
            Branch(61);
            eax = Al(p, 0);
        }
        return Ret(eax + 7u);
    }
    Branch(45);
    if (S(p) >= 500) { // 0x58d176 (not taken)
        Branch(47);
        return Ret(Al(p, 4));
    }
    Branch(46);
    if (S(p) >= 200) { // 0x58d184 (not taken)
        Branch(49);
        return Ret(Al(p, 3));
    }
    Branch(48);
    if (S(p) > -200) { // 0x58d192 (not taken)
        Branch(51);
        return Ret(Al(p, 2));
    }
    Branch(50);
    // 0x58d19b: al is 1 above -500, else 0
    if (S(p) > -500) {
        Branch(52);
        return Ret(Al(p, 1));
    }
    Branch(53);
    return Ret(Al(p, 0));
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Pure;
using core::reimpl::Replaced;

const Replaced kCalcGeneralDirection{"calc_general_direction", 0x58cff0,
                                     {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x4c, 0x24, 0x0c}, Cdecl(4),
                                     Pure(&CalcGeneralDirection), Branches(19)};
const Replaced kCalcMissileShooterDirection{"calc_missile_shooter_direction", 0x58d1f0,
                                            {0x8b, 0x54, 0x24, 0x0c, 0x53, 0x55, 0x8b, 0x6c}, Cdecl(4),
                                            Pure(&CalcMissileShooterDirection), Branches(46)};
const Replaced kCalcMissileDirection{"calc_missile_direction", 0x58d050,
                                     {0x8b, 0x54, 0x24, 0x0c, 0x53, 0x55, 0x8b, 0x6c}, Cdecl(4),
                                     Pure(&CalcMissileDirection), Branches(62)};

} // namespace zeus::reimpl
