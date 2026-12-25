// Five counts of Zeus.exe 2.1.4.0 (SHA256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) over the
// figures and the companies, written from its disassembly.
//
// The figures and the companies are read where those tables are now (they may have moved), and the loops over them end
// where the original's do: the table's end for the figures, a fixed company number for the companies (the original's
// end address is company 34's field, not the table's end); the four companies the original singles out by their
// address are singled out by their number. Every function writes only to buffers its callers hand in; those writes are
// made in the order and with the width the original makes them, and a counter is read back from memory where the
// original reads it back (two pointers may be the same). eax is returned whole, as the original leaves it; ecx, edx and
// the flags are not reproduced (no caller reads them).
#include "games/zeus/reimpl/figure_army_counts.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"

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
// The same at an address that is never moved: a table that stays, indexed by a number that is not checked
// (core/hook/site.h AtFixed).
s32 FixedSignedWord(u32 address)
{
    return static_cast<s16>(*AtFixed<volatile u16>(address));
}
// The dwords are the map's first tile, which does not move, and what the callers' pointers name, already present
// addresses: neither is mapped (core/hook/site.h AtFixed).
u32 Dword(u32 address)
{
    return *AtFixed<volatile u32>(address);
}
void SetDword(u32 address, u32 v)
{
    *AtFixed<volatile u32>(address) = v;
}
constexpr s32 S(u32 v)
{
    return static_cast<s32>(v);
}
constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
// The low byte of eax replaced, as the original leaves it; the byte goes through a register the compiler knows nothing
// about, so that the result is one 32-bit "or" (clang's x86 pass fixup-byte-word-insts may otherwise turn a write of
// only the low byte into a movzx that loses the high bytes).
u32 WithAl(u32 eax, u32 al)
{
    u32 low = al & 0xffu;
    __asm__("" : "+r"(low));
    return (eax & 0xffffff00u) | low;
}

// A figure (0x184 bytes).
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}
constexpr u32 kFigKind = 0x0a;     // byte
constexpr u32 kFigSub = 0x0b;      // byte
constexpr u32 kFigState = 0x0e;    // byte: 1 alive
constexpr u32 kFigFlagF = 0x0f;    // byte
constexpr u32 kFigLeader = 0x68;   // word: the figure it follows
constexpr u32 kFigX = 0x14, kFigY = 0x16; // words
constexpr u32 kFigNext = 0x08;     // word: the next figure on the same tile
constexpr u32 kFigAction = 0x38;   // byte
constexpr u32 kFigHundred = 0x92;  // byte
constexpr u32 kFigWord132 = 0x132; // word

// A company (0x9c bytes).
u32 ArmyAt(u32 n)
{
    return kArmyTable + n * kArmyTable.size;
}
constexpr u32 kArmyState = 0x00; // byte: 1 in use
constexpr u32 kArmyType = 0x04;  // word
constexpr u32 kArmyCount = 0x28; // byte
constexpr u32 kArmy82 = 0x82;    // word

constexpr u32 kFigureGrid = 0xd0d878; // word a tile: the first figure on it
constexpr u32 kMapFirst = 0xda2f80;   // dword: the grid offset of the map's first tile
// The ring: eight words in a row; range k is [word k, word k + 1) (two ranges share a word), each the words of the
// tile offsets it indexes.
constexpr u32 kRingTable = 0x5f07f4, kRingTableEnd = 0x5f0802, kRingOffsets = 0x78ad6c;

} // namespace

// 0x4c3600. __cdecl (2 arguments). The loop is entered at least once and is tested at its bottom with a fixed count of
// 8 (no marks for not entering it). Marks: 0, 1 kind 4 (0x4c3638); 2, 3 kind 9 (0x4c363d); 4, 5 kind 0x24 (0x4c3642);
// 6, 7 fewer than 8 steps taken (0x4c3654). eax is the figure the chain stopped at, or 0 after 8 steps.
int __cdecl FigureChainLeader(int figure, int out)
{
    const u32 counter = U(out);
    s32 at = SignedWord(FigureAt(U(figure)) + kFigLeader); // 0x4c3614
    SetDword(counter, 1);                                  // 0x4c361c
    s32 steps = 0;
    for (;;) {
        const u32 f = FigureAt(U(at));
        const u8 kind = Byte(f + kFigKind); // 0x4c362f
        if (kind == 4) {                    // 0x4c3638
            Branch(0);
            return at;
        }
        Branch(1);
        if (kind == 9) { // 0x4c363d
            Branch(2);
            return at;
        }
        Branch(3);
        if (kind == 0x24) { // 0x4c3642
            Branch(4);
            return at;
        }
        Branch(5);
        SetDword(counter, Dword(counter) + 1); // 0x4c3644 .. 0x4c3648
        ++steps;
        at = SignedWord(f + kFigLeader); // 0x4c364d
        if (steps < 8) {                 // 0x4c3654
            Branch(6);
        }
        else {
            Branch(7);
            return 0; // 0x4c3656
        }
    }
}

// 0x4f7b20. __thiscall with 4 stack arguments; the first thing it does is read the fourth. The loop over the figures
// 1 .. the last is tested at its bottom (no marks for not entering it). Marks: 0, 1 not alive (0x4f7b4b); 2, 3 action 4
// (0x4f7b50); 4, 5 kind differs (0x4f7b59); 6, 7 sub-kind not asked for (0x4f7b5e); 8, 9 sub-kind differs
// (0x4f7b67); 10, 11 +0x92 is not 100 (0x4f7b73); 12, 13 more figures (0x4f7b81). eax is the sum of the two counts with
// its low byte replaced by 1 when the sum is above 0, else 0.
int __thiscall FigureCountType(void *unused, int kind, int sub, int outHundred, int outCount)
{
    (void)unused;
    const u32 hundred = U(outHundred), total = U(outCount);
    SetDword(hundred, 0); // 0x4f7b3b
    SetDword(total, 0);   // 0x4f7b41
    const u32 count = kFigureTable.Count();
    for (u32 n = 1; n < count; ++n, (n < count ? Branch(12) : Branch(13))) { // 0x4f7b81
        const u32 f = FigureAt(n);
        if (Byte(f + kFigState) != 1) { // 0x4f7b4b
            Branch(0);
            continue;
        }
        Branch(1);
        if (Byte(f + kFigAction) == 4) { // 0x4f7b50
            Branch(2);
            continue;
        }
        Branch(3);
        if (U(Byte(f + kFigKind)) != U(kind)) { // 0x4f7b59
            Branch(4);
            continue;
        }
        Branch(5);
        if (sub == -1) { // 0x4f7b5e
            Branch(6);
        }
        else {
            Branch(7);
            if (U(Byte(f + kFigSub)) != U(sub)) { // 0x4f7b67
                Branch(8);
                continue;
            }
            Branch(9);
        }
        SetDword(total, Dword(total) + 1); // 0x4f7b69 .. 0x4f7b6c
        if (Byte(f + kFigHundred) != 0x64) { // 0x4f7b73
            Branch(10);
            continue;
        }
        Branch(11);
        SetDword(hundred, Dword(hundred) + 1); // 0x4f7b75
    }
    const s32 sum = S(Dword(hundred) + Dword(total)); // 0x4f7b83 .. 0x4f7b87
    return S(WithAl(U(sum), sum > 0 ? 1u : 0u));
}

// 0x4f7ba0. __stdcall (6 arguments). The loop over the figures 1 .. the last is tested at its bottom (no marks for not
// entering it). Marks: 0, 1 not alive (0x4f7bd5); 2, 3 action 4 (0x4f7bdb); 4, 5 kind not 0x31 (0x4f7be1); 6, 7 kind not
// 0x32 (0x4f7bf0); 8, 9 kind not 0x4c (0x4f7c03); 10, 11 more figures (0x4f7c1b). eax is exactly 1 when the sum of the
// three counts is above 0, else 0.
int __stdcall FigureCountThree(int outA, int outB, int outC, int lastA, int lastB, int lastC)
{
    SetDword(U(outA), 0); // 0x4f7bb4
    SetDword(U(outB), 0); // 0x4f7bbf
    SetDword(U(outC), 0); // 0x4f7bc5
    const u32 count = kFigureTable.Count();
    for (u32 n = 1; n < count; ++n, (n < count ? Branch(10) : Branch(11))) { // 0x4f7c1b
        const u32 f = FigureAt(n);
        if (Byte(f + kFigState) != 1) { // 0x4f7bd5
            Branch(0);
            continue;
        }
        Branch(1);
        if (Byte(f + kFigAction) == 4) { // 0x4f7bdb
            Branch(2);
            continue;
        }
        Branch(3);
        const u8 kind = Byte(f + kFigKind); // 0x4f7bdd
        if (kind != 0x31) {                 // 0x4f7bdf
            Branch(4);
            if (kind != 0x32) { // 0x4f7bf0
                Branch(6);
                if (kind != 0x4c) { // 0x4f7c01
                    Branch(8);
                }
                else {
                    Branch(9);
                    SetDword(U(outC), Dword(U(outC)) + 1); // 0x4f7c05 .. 0x4f7c09
                    SetDword(U(lastC), n);                 // 0x4f7c0c
                }
            }
            else {
                Branch(7);
                SetDword(U(outA), Dword(U(outA)) + 1); // 0x4f7bf4 .. 0x4f7bf7
                SetDword(U(lastA), n);                 // 0x4f7bfd
            }
        }
        else {
            Branch(5);
            SetDword(U(outB), Dword(U(outB)) + 1); // 0x4f7be3 .. 0x4f7be6
            SetDword(U(lastB), n);                 // 0x4f7bec
        }
    }
    const s32 sum = S(Dword(U(outA)) + Dword(U(outB)) + Dword(U(outC))); // 0x4f7c1d .. 0x4f7c26
    return sum > 0 ? 1 : 0;
}

// 0x568540. __thiscall with 3 stack arguments. The companies 1 .. 34 and the figures 1 .. the last are looped over with
// the test at the bottom (no marks for not entering them); the original ends the first loop at company 34's field
// 0xdb9020, so the loop ends at 34 however large the table is. Companies 33 and 34 (0xdb8f84, 0xdb9020) add to the
// first sum, 31 and 32 (0xdb8e4c, 0xdb8ee8) to the second. Marks: 0, 1 not in use (0x568560); 2, 3 +0x28 is 0
// (0x568566); 4, 5 +0x82 not below 0 (0x56856d); 6, 7 company 33 (0x568575); 8, 9 company 34 (0x56857d); 10, 11 company
// 31 (0x568585); 12, 13 company 32 (0x56858d); 14, 15 type not 0xd (0x568597); 16, 17 type not 0xc (0x5685af); 18, 19
// more companies (0x5685eb); 20, 21 figure not alive (0x5685fb); 22, 23 kind not 0x39 (0x568600); 24, 25 +0xf is not 1
// (0x568606); 26, 27 +0x132 not below 0 (0x568610); 28, 29 more figures (0x56861f). The three results are written in
// the order out0, out1, out2; eax is the out1 pointer.
int __thiscall MilitaryTotals(void *unused, int out0, int out1, int out2)
{
    (void)unused;
    u32 a = 0, b = 0, e = 0, g = 0; // eax, ebx, edi, ebp
    u32 typeD = 0, other = 0;       // [esp+0x10], [esp+0x14]
    for (u32 n = 1; n <= 34; ++n, (n <= 34 ? Branch(18) : Branch(19))) { // 0x5685eb
        const u32 at = ArmyAt(n);
        if (Byte(at + kArmyState) != 1) { // 0x568560
            Branch(0);
            continue;
        }
        Branch(1);
        const u32 cl = Byte(at + kArmyCount); // 0x568562
        if (cl == 0) {                        // 0x568566
            Branch(2);
            continue;
        }
        Branch(3);
        if (SignedWord(at + kArmy82) >= 0) { // 0x56856d
            Branch(4);
            continue;
        }
        Branch(5);
        if (n == 33) { // 0x568575
            Branch(6);
            a += cl;
            continue;
        }
        Branch(7);
        if (n == 34) { // 0x56857d
            Branch(8);
            a += cl;
            continue;
        }
        Branch(9);
        if (n == 31) { // 0x568585
            Branch(10);
            e += cl;
            continue;
        }
        Branch(11);
        if (n == 32) { // 0x56858d
            Branch(12);
            e += cl;
            continue;
        }
        Branch(13);
        const u16 type = Word(at + kArmyType); // 0x56858f
        if (type != 0xd) {                     // 0x568597
            Branch(14);
            if (type != 0xc) { // 0x5685af
                Branch(16);
                other += cl;
            }
            else {
                Branch(17);
                b += cl;
            }
        }
        else {
            Branch(15);
            typeD += cl;
        }
    }
    const u32 count = kFigureTable.Count();
    for (u32 n = 1; n < count; ++n, (n < count ? Branch(28) : Branch(29))) { // 0x56861f
        const u32 f = FigureAt(n);
        if (Byte(f + kFigState) == 0) { // 0x5685fb
            Branch(20);
            continue;
        }
        Branch(21);
        if (Byte(f + kFigKind) != 0x39) { // 0x568600
            Branch(22);
            continue;
        }
        Branch(23);
        if (Byte(f + kFigFlagF) != 1) { // 0x568606
            Branch(24);
            continue;
        }
        Branch(25);
        if (SignedWord(f + kFigWord132) >= 0) { // 0x568610
            Branch(26);
            continue;
        }
        Branch(27);
        ++g; // 0x568612
    }
    const u32 twice = (typeD + a) * 2;                 // 0x568625 .. 0x56862b
    const u32 second = twice + e + b;                  // 0x568630 .. 0x568632
    const u32 third = twice + g * 3 + e + b;           // 0x56862d, 0x568634, 0x568642, 0x568649
    const s32 otherSigned = S(other);                  // 0x568627
    const u32 first = U(otherSigned / 2) + third;      // 0x568637 .. 0x568640 (signed, toward 0)
    SetDword(U(out0), first);                          // 0x56864b
    SetDword(U(out1), second);                         // 0x568651
    SetDword(U(out2), third);                          // 0x568657
    return out1;
}

// 0x56a9f0. __thiscall with 3 stack arguments (the figure and two pointers). The original also writes a byte and then
// a dword into its own first argument slot on the stack (0x56aaa8, 0x56aac6): the slot is gone when it returns and no
// caller sees it, so only the ring's end it holds is kept (as a local). Marks: 0, 1 no figure on the tile (0x56aa47);
// 2, 3 not alive (0x56aa5c); 4, 5 kind 0x1e (0x56aa67); 6, 7 kind not 0x1f (0x56aa6c); 8, 9 +0x38 not 4 (0x56aa75); 10,
// 11 kind not 0x4c (0x56aa86); 12, 13 +0xb not 2 (0x56aa8f); 14, 15 +0x38 not 4 (0x56aa98); 16, 17 more figures
// (0x56aab5); 18, 19 empty ring range (0x56aaca); 20, 21 no figure on the ring tile (0x56aae8); 22, 23 not alive
// (0x56ab02); 24, 25 +0x38 is 4 (0x56ab0b); 26, 27 kind 0x1e (0x56ab16); 28, 29 kind 0x1f (0x56ab1f); 30, 31 state is
// 0 (0x56ab27); 32, 33 kind not 0x4c (0x56ab30); 34, 35 +0xb not 2 (0x56ab39); 36, 37 +0x38 not 4 (0x56ab42); 38, 39
// state not 1 (0x56ab4b); 40, 41 +0x38 is 4 (0x56ab54); 42, 43 kind below 0x31 (0x56ab5f); 44, 45 kind up to 0x32
// (0x56ab64); 46, 47 kind not 0x4c (0x56ab69); 48, 49 *out2 already set (0x56ab7b); 50, 51 more figures (0x56ab90);
// 52, 53 more tiles of the range (0x56aba0); 54, 55 more ranges (0x56abaf). Not marked, on the original's own
// grounds: 0x56aa7d and 0x56aaa0 test the state byte again after 0x56aa5c has found it not 0 (it is not changed in
// between, so they never jump); 0x56ab83 compares the ring pointer with 0x5f0800 (the pointer runs 0x5f07f4 ..
// 0x5f0800, so it is never above it); 0x56ab72 (+0xb is 2) never jumps: it is reached only with the state 1, the
// action not 4 and the kind 0x4c, and with +0xb 2 such a figure has already returned at 0x56ab42. These four tests
// are written as the original has them, without marks. A figure found returns with *out1 set to it and eax the out1
// pointer with its low byte replaced by 1; when none is found eax is *out2 with its low byte replaced by whether
// *out2 is not 0.
int __thiscall FigureRingTarget(void *unused, int figure, int out1, int out2)
{
    (void)unused;
    const u32 first = U(out1), second = U(out2);
    SetDword(second, 0); // 0x56a9fb
    SetDword(first, 0);  // 0x56aa01
    const u32 own = FigureAt(U(figure));
    const s32 y = SignedWord(own + kFigY), x = SignedWord(own + kFigX); // 0x56aa18, 0x56aa25
    const u32 cell = Dword(kMapFirst) + U(x) + U(y) * 228u;             // 0x56aa2c .. 0x56aa36

    // The figures on the figure's own tile.
    s32 id = FixedSignedWord(kFigureGrid + cell * 2u); // 0x56aa3d
    if (id == 0) {                                // 0x56aa47
        Branch(0);
    }
    else {
        Branch(1);
        for (;;) {
            const u32 f = FigureAt(U(id));
            const u8 state = Byte(f + kFigState); // 0x56aa54
            if (state == 0) {                     // 0x56aa5c
                Branch(2);
            }
            else {
                Branch(3);
                bool atOneE; // reaches 0x56aa6e
                const u8 kind = Byte(f + kFigKind); // 0x56aa5e
                if (kind == 0x1e) {                 // 0x56aa67
                    Branch(4);
                    atOneE = true;
                }
                else {
                    Branch(5);
                    if (kind != 0x1f) { // 0x56aa6c
                        Branch(6);
                        atOneE = false;
                    }
                    else {
                        Branch(7);
                        atOneE = true;
                    }
                }
                if (atOneE) {
                    if (Byte(f + kFigAction) != 4) { // 0x56aa75
                        Branch(8);
                        SetDword(first, U(id));
                        return S(WithAl(first, 1));
                    }
                    Branch(9);
                }
                if (state != 0) {                     // 0x56aa7d (never 0 here)
                    if (Byte(f + kFigKind) != 0x4c) { // 0x56aa86
                        Branch(10);
                    }
                    else {
                        Branch(11);
                        if (Byte(f + kFigSub) != 2) { // 0x56aa8f
                            Branch(12);
                        }
                        else {
                            Branch(13);
                            if (Byte(f + kFigAction) != 4) { // 0x56aa98
                                Branch(14);
                                SetDword(first, U(id));
                                return S(WithAl(first, 1));
                            }
                            Branch(15);
                        }
                    }
                    if (state != 0) {           // 0x56aaa0 (never 0 here)
                        (void)Byte(f + kFigKind); // 0x56aaa2
                    }
                }
            }
            id = SignedWord(f + kFigNext); // 0x56aaac
            if (id != 0) {                 // 0x56aab5
                Branch(16);
            }
            else {
                Branch(17);
                break;
            }
        }
    }

    // The seven ranges of the ring around it.
    for (u32 ring = kRingTable;;) { // 0x56aab7
        const s32 end = SignedWord(ring + 2); // 0x56aabc
        const s32 start = SignedWord(ring);   // 0x56aac0
        if (start >= end) {                   // 0x56aaca
            Branch(18);
        }
        else {
            Branch(19);
            u32 offsetAt = kRingOffsets + U(start) * 2u; // 0x56aad0
            for (s32 i = start;;) {
                const s32 offset = SignedWord(offsetAt);                       // 0x56aad7
                const u32 tile = U(offset) + cell;                             // 0x56aada
                s32 ring_id = FixedSignedWord(kFigureGrid + tile * 2u);             // 0x56aade
                if (ring_id == 0) {                                            // 0x56aae8
                    Branch(20);
                }
                else {
                    Branch(21);
                    for (;;) {
                        const u32 f = FigureAt(U(ring_id));
                        const u8 state = Byte(f + kFigState); // 0x56aaf9
                        if (state != 1) {                     // 0x56ab02
                            Branch(22);
                        }
                        else {
                            Branch(23);
                            if (Byte(f + kFigAction) == 4) { // 0x56ab0b
                                Branch(24);
                            }
                            else {
                                Branch(25);
                                const u8 kind = Byte(f + kFigKind); // 0x56ab0d
                                if (kind == 0x1e) {                 // 0x56ab16
                                    Branch(26);
                                    SetDword(first, U(ring_id));
                                    return S(WithAl(first, 1));
                                }
                                Branch(27);
                                if (kind == 0x1f) { // 0x56ab1f
                                    Branch(28);
                                    SetDword(first, U(ring_id));
                                    return S(WithAl(first, 1));
                                }
                                Branch(29);
                            }
                        }
                        if (state == 0) { // 0x56ab27
                            Branch(30);
                        }
                        else {
                            Branch(31);
                            if (Byte(f + kFigKind) != 0x4c) { // 0x56ab30
                                Branch(32);
                            }
                            else {
                                Branch(33);
                                if (Byte(f + kFigSub) != 2) { // 0x56ab39
                                    Branch(34);
                                }
                                else {
                                    Branch(35);
                                    if (Byte(f + kFigAction) != 4) { // 0x56ab42
                                        Branch(36);
                                        SetDword(first, U(ring_id));
                                        return S(WithAl(first, 1));
                                    }
                                    Branch(37);
                                }
                            }
                        }
                        if (state != 1) { // 0x56ab4b
                            Branch(38);
                        }
                        else {
                            Branch(39);
                            if (Byte(f + kFigAction) == 4) { // 0x56ab54
                                Branch(40);
                            }
                            else {
                                Branch(41);
                                const u8 kind = Byte(f + kFigKind); // 0x56ab56
                                bool write = false;
                                if (kind < 0x31) { // 0x56ab5f
                                    Branch(42);
                                }
                                else {
                                    Branch(43);
                                    if (kind <= 0x32) { // 0x56ab64
                                        Branch(44);
                                        write = true;
                                    }
                                    else {
                                        Branch(45);
                                        if (kind != 0x4c) { // 0x56ab69
                                            Branch(46);
                                        }
                                        else {
                                            Branch(47);
                                            if (Byte(f + kFigSub) != 2) { // 0x56ab6b, 0x56ab72 (never 2 here)
                                                write = true;
                                            }
                                        }
                                    }
                                }
                                if (write) {
                                    if (Dword(second) != 0) { // 0x56ab7b
                                        Branch(48);
                                    }
                                    else {
                                        Branch(49);
                                        if (ring <= 0x5f0800u) {          // 0x56ab7d, 0x56ab83 (never above it)
                                            SetDword(second, U(ring_id)); // 0x56ab85
                                        }
                                    }
                                }
                            }
                        }
                        ring_id = SignedWord(f + kFigNext); // 0x56ab87
                        if (ring_id != 0) {                 // 0x56ab90
                            Branch(50);
                        }
                        else {
                            Branch(51);
                            break;
                        }
                    }
                }
                ++i;         // 0x56ab9a
                offsetAt += 2; // 0x56ab9b
                if (i < end) { // 0x56aba0
                    Branch(52);
                }
                else {
                    Branch(53);
                    break;
                }
            }
        }
        ring += 2;                    // 0x56aba6
        if (ring < kRingTableEnd) {   // 0x56abaf
            Branch(54);
        }
        else {
            Branch(55);
            break;
        }
    }
    const u32 v = Dword(second); // 0x56abbc
    return S(WithAl(v, v != 0 ? 1u : 0u));
}

using core::reimpl::Branches;
using core::reimpl::Cdecl;
using core::reimpl::Replaced;
using core::reimpl::StatefulBuffers;
using core::reimpl::Stdcall;
using core::reimpl::Thiscall;

// All five write only the buffers their callers hand in (core/reimpl has no such memory to declare), so none declares a
// range.
const Replaced kFigureChainLeader{"fig_chain_leader", 0x4c3600, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8b, 0x7c},
                                  Cdecl(2), StatefulBuffers(&FigureChainLeader), Branches(8)};
const Replaced kFigureCountType{"fig_count_type", 0x4f7b20, {0x8b, 0x4c, 0x24, 0x10, 0x53, 0x55, 0x8b, 0x6c},
                                Thiscall(4), StatefulBuffers(&FigureCountType), Branches(14)};
const Replaced kFigureCountThree{"fig_count_three", 0x4f7ba0, {0x53, 0x8b, 0x5c, 0x24, 0x1c, 0x55, 0x8b, 0x6c},
                                 Stdcall(6), StatefulBuffers(&FigureCountThree), Branches(12)};
const Replaced kMilitaryTotals{"military_totals", 0x568540, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x57, 0x33},
                               Thiscall(3), StatefulBuffers(&MilitaryTotals), Branches(30)};
const Replaced kFigureRingTarget{"fig_ring_target", 0x56a9f0, {0x51, 0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24},
                                 Thiscall(3), StatefulBuffers(&FigureRingTarget), Branches(56)};

} // namespace zeus::reimpl
