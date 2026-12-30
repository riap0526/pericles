// Offline test of games/zeus/limit_shift, called by test_relocation after the larger tables' own test, on the copy of
// Zeus.exe's image with the tables moved and enlarged: the renumbering done twice gives back every byte, done once it
// moves the records and changes each kind of field as the list says (and leaves 0, negative values and the numbers the
// game's loops stop at), the copy the trace hashes is the city as it was, and the two hooks start their searches at the
// shifted numbers.
#include "games/zeus/test_limit_shift.h"

#include "core/hook/site.h"
#include "games/zeus/limit_shift.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/site.h"

#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace zeus;
namespace ls = zeus::limit_shift;

void (*g_check)(bool, const char *);

constexpr DWORD kDataLow = 0x5e8000, kDataSize = 0x1025608;

unsigned char *Rec(const core::site::LimitTable &t, int n)
{
    return At<unsigned char>(t) + static_cast<DWORD>(n) * t.size;
}
short Short(const unsigned char *p)
{
    short v;
    std::memcpy(&v, p, 2);
    return v;
}
int Long(const unsigned char *p)
{
    int v;
    std::memcpy(&v, p, 4);
    return v;
}
void Put16(unsigned char *p, int v)
{
    const short s = static_cast<short>(v);
    std::memcpy(p, &s, 2);
}
void Put32(unsigned char *p, int v)
{
    std::memcpy(p, &v, 4);
}

unsigned char *LiveTable(const core::site::LimitTable &t)
{
    return At<unsigned char>(t);
}
unsigned char *LiveData(unsigned long a)
{
    return At<unsigned char>(a);
}

// Everything the renumbering may touch: .data as the game names it, and the larger tables whole.
std::vector<unsigned char> State()
{
    std::vector<unsigned char> s(kDataSize);
    core::site::CopyFromGame(s.data(), kDataLow, kDataSize);
    for (const core::site::LimitTable *t :
         {&kBuildingTable, &kBuildingListTable, &kFigureTable, &kRouteTable, &kRouteOwnerTable}) {
        const unsigned char *p = At<unsigned char>(*t);
        s.insert(s.end(), p, p + t->Count() * t->size);
    }
    return s;
}

// --- the two hooks' code, run alone: each jumps on to a function of ours that keeps what it found
extern "C" {
int g_gotEbp = 0, g_gotSlot = 0, g_gotEax = 0;
void *g_gotEbx = nullptr;
__attribute__((naked)) void BuildingBack(void)
{
    __asm__ volatile("movl %ebp, _g_gotEbp\n\t"
                     "movl %ebx, _g_gotEbx\n\t"
                     "movl 0x24(%esp), %eax\n\t"
                     "movl %eax, _g_gotSlot\n\t"
                     "ret\n\t");
}
__attribute__((naked)) void CallBuildingFirst(void)
{
    __asm__ volatile("pushl %ebx\n\t"
                     "pushl %ebp\n\t"
                     "subl $0x40, %esp\n\t"
                     "movl $0, 0x24(%esp)\n\t"
                     "call 1f\n\t"
                     "addl $0x40, %esp\n\t"
                     "popl %ebp\n\t"
                     "popl %ebx\n\t"
                     "ret\n\t"
                     "1:\n\t"
                     "movl $0, 0x24(%esp)\n\t"
                     "jmp _zeus_shift_building_first\n\t");
}
__attribute__((naked)) void RouteBack(void)
{
    __asm__ volatile("movl %eax, _g_gotEax\n\t"
                     "ret\n\t");
}
__attribute__((naked)) void CallRouteFirst(int *)
{
    __asm__ volatile("pushl %edi\n\t"
                     "movl 8(%esp), %edi\n\t"
                     "movl $0x55, %eax\n\t"
                     "call 1f\n\t"
                     "popl %edi\n\t"
                     "ret\n\t"
                     "1:\n\t"
                     "jmp _zeus_shift_route_first\n\t");
}
}

void Values()
{
    bool ok = ls::Swap(0, 4000, 4000) == 0 && ls::Swap(1, 4000, 4000) == 4001 && ls::Swap(3999, 4000, 4000) == 7999 &&
              ls::Swap(4000, 4000, 4000) == 4000 && ls::Swap(4001, 4000, 4000) == 1 &&
              ls::Swap(7999, 4000, 4000) == 3999 && ls::Swap(8000, 4000, 4000) == 8000 &&
              ls::Swap(-1, 4000, 4000) == -1 && ls::Swap(-230, 4000, 4000) == -230 &&
              ls::Swap(1999, 2000, 4000) == 5999 && ls::Swap(2000, 2000, 4000) == 2000 &&
              ls::Swap(6000, 2000, 4000) == 6000 && ls::Swap(999, 1000, 2000) == 2999;
    for (int v = -5; v < 9000 && ok; ++v) {
        ok = ls::Swap(ls::Swap(v, 4000, 4000), 4000, 4000) == v && ls::Swap(ls::Swap(v, 2000, 4000), 2000, 4000) == v &&
             ls::Swap(ls::Swap(v, 1000, 2000), 1000, 2000) == v;
    }
    g_check(ok, "shift: one value: 1 .. n-1 and their shifted numbers change places, 0, -1, -230, the ends stay; twice: "
                "the same");
}

void Renumbering()
{
    // A small city: building 5 (its figure 7, the building 9 next to it), figure 7 (kind 1: +0x5c is building 5),
    // figure 8 (kind 0x3e: +0x5c is an amount), route 3 owned by figure 7.
    Rec(kBuildingTable, 5)[0] = 1;
    Put16(Rec(kBuildingTable, 5) + 0x2a, 7);
    Put16(Rec(kBuildingTable, 5) + 0x38, 9);
    Put16(Rec(kBuildingTable, 5) + 0x10, 132); // a kind whose +0xb6 is a figure
    Put16(Rec(kBuildingTable, 5) + 0xb6, 0x8000 | 7);
    Rec(kBuildingTable, 6)[0] = 1;
    Put16(Rec(kBuildingTable, 6) + 0x10, 36); // a kind whose +0xb6 is an amount
    Put16(Rec(kBuildingTable, 6) + 0xb6, 150);
    Rec(kBuildingTable, 7)[0] = 1;
    Put16(Rec(kBuildingTable, 7) + 0x10, 14); // a kind whose +0x2c and +0x5c are amounts
    Put16(Rec(kBuildingTable, 7) + 0x2c, 3);
    Put32(Rec(kBuildingTable, 7) + 0x5c, 20);
    Put16(Rec(kFigureTable, 7) + 0x7e, 2); // a small number, not a figure
    Put16(Rec(kBuildingTable, 6) + 0xc2, 8);  // kind 36: not one of the kinds with four figures
    Put16(Rec(kBuildingTable, 7) + 0xbc, -1560); // what other kinds keep there
    Put16(At<unsigned char>(0xdb7b40 + 0x9c + 0x6), 9); // army 1's building
    Put32(At<unsigned char>(0xef5dd8 + 52 + 0x8), 9);  // god 1's temple
    Put32(At<unsigned char>(0xef5dd8 + 52 + 0x18), 8); // god 1 in the city
    Put32(At<unsigned char>(0xf0e4e8 + 28 + 0x0), 8);  // hero 1's figure
    Put32(At<unsigned char>(0xf0e4e8 + 28 + 0x4), 9);  // and hall
    Put32(At<unsigned char>(0xf0e4e8 + 28 + 0x8), 1);  // its index: not a number
    Put32(At<unsigned char>(0xfe43f0 + 32 + 0x4), 7);  // monster kind 1's figure
    Put32(At<unsigned char>(0xfe43f0 + 32 + 0x8), -1); // its next field: not a number
    Put32(At<unsigned char>(0xfe43f0 + 32 + 0x1c), 8); // its fourth more
    Put32(Rec(kBuildingTable, 5) + 0x5c, 8);
    Rec(kBuildingTable, 9)[0] = 1;
    Put16(Rec(kFigureTable, 7) + 0xe, 1);
    Put16(Rec(kFigureTable, 7) + 0xa, 1);
    Put16(Rec(kFigureTable, 7) + 0x5c, 5);
    Put16(Rec(kFigureTable, 7) + 0x5a, 5);
    Put16(Rec(kFigureTable, 7) + 0x3a, 3);
    Put16(Rec(kFigureTable, 7) + 0x82, -1);
    Put16(Rec(kFigureTable, 8) + 0xe, 1);
    Put16(Rec(kFigureTable, 8) + 0xa, 0x3e);
    Put16(Rec(kFigureTable, 8) + 0x5c, 100);
    Put32(Rec(kFigureTable, 7) + 0x164, 8);  // kind 1: not a number there
    Put16(Rec(kFigureTable, 12) + 0xe, 1);
    Put16(Rec(kFigureTable, 12) + 0xa, 0x1e); // a kind whose +0x164 names a figure
    Put32(Rec(kFigureTable, 12) + 0x164, 8);
    Put16(Rec(kBuildingTable, 9) + 0x10, 93); // the kind whose +0x5c names a figure
    Rec(kBuildingTable, 10)[0] = 1;
    Put16(Rec(kBuildingTable, 10) + 0x10, 136); // +0xb6 names a figure (its worker)
    Put16(Rec(kBuildingTable, 10) + 0xb6, 0x8000 | 7);
    Put16(Rec(kBuildingTable, 10) + 0x2c, 7); // kind 136: not a number there
    Rec(kBuildingTable, 11)[0] = 1;
    Put16(Rec(kBuildingTable, 11) + 0x10, 212); // +0x2c names a figure
    Put16(Rec(kBuildingTable, 11) + 0x2c, 7);
    Put16(Rec(kBuildingTable, 11) + 0xb6, 7); // kind 212: not a number there
    Put16(Rec(kBuildingTable, 11) + 0x30, 8); // a figure
    Rec(kBuildingTable, 12)[0] = 1;
    Put16(Rec(kBuildingTable, 12) + 0x10, 82); // +0x30 names a building
    Put16(Rec(kBuildingTable, 12) + 0x30, 9);
    Put16(Rec(kFigureTable, 16) + 0xe, 1);
    Put16(Rec(kFigureTable, 16) + 0xa, 0x41); // +0x128 names a figure (the cart behind)
    Put32(Rec(kFigureTable, 16) + 0x128, 7);
    Put16(Rec(kFigureTable, 17) + 0xe, 1);
    Put16(Rec(kFigureTable, 17) + 0xa, 0x19); // +0x128 an amount
    Put32(Rec(kFigureTable, 17) + 0x128, 100);
    Put16(Rec(kFigureTable, 18) + 0xe, 1);
    Put16(Rec(kFigureTable, 18) + 0xa, 6);
    Rec(kFigureTable, 18)[0x16c] = 0x11;      // kind 6 with a building in +0x178
    Put16(Rec(kFigureTable, 18) + 0x178, 9);
    Put16(Rec(kFigureTable, 11) + 0xb4, 9);   // kind 0x25: a building
    Put16(Rec(kFigureTable, 11) + 0xb8, 9);   // and a third
    Put32(At<unsigned char>(0xfe43f0 + 3 * 32), 10); // monster record 3: a kind that walks to a map point
    Put32(At<unsigned char>(0xfe43f0 + 4 * 32), 2);  // monster record 4: one that goes to a building
    Put16(Rec(kFigureTable, 19) + 0xe, 1);
    Put16(Rec(kFigureTable, 19) + 0xa, 0x44);
    Rec(kFigureTable, 19)[0xb] = 3;
    Put16(Rec(kFigureTable, 19) + 0x5e, 1);   // which point: not a number
    Put16(Rec(kFigureTable, 20) + 0xe, 1);
    Put16(Rec(kFigureTable, 20) + 0xa, 0x44);
    Rec(kFigureTable, 20)[0xb] = 4;
    Put16(Rec(kFigureTable, 20) + 0x5e, 9);   // a building
    Put16(Rec(kFigureTable, 21) + 0xe, 1);
    Put16(Rec(kFigureTable, 21) + 0xa, 0x125); // kind 0x25 (the byte), +0xb not 0: still kind 0x25
    Put16(Rec(kFigureTable, 21) + 0xb0, 9);
    Put32(Rec(kBuildingTable, 9) + 0x5c, 7);
    Put16(Rec(kFigureTable, 7) + 0x178, 9);  // kind 1: not a number there
    Put16(Rec(kFigureTable, 13) + 0xe, 1);
    Put16(Rec(kFigureTable, 13) + 0xa, 6);
    Rec(kFigureTable, 13)[0x16c] = 0xc;       // kind 6 with a building in +0x178
    Put16(Rec(kFigureTable, 13) + 0x178, 9);
    Put16(Rec(kFigureTable, 14) + 0xe, 1);
    Put16(Rec(kFigureTable, 14) + 0xa, 6);
    Rec(kFigureTable, 14)[0x16c] = 0x12;      // kind 6 with a flag there
    Put16(Rec(kFigureTable, 14) + 0x178, 1);
    Put16(Rec(kFigureTable, 15) + 0xe, 1);
    Put16(Rec(kFigureTable, 15) + 0xa, 0x2d); // +0x5a names a figure
    Put16(Rec(kFigureTable, 15) + 0x5a, 8);
    Put16(Rec(kFigureTable, 9) + 0xe, 1);
    Put16(Rec(kFigureTable, 9) + 0xa, 0x41); // a kind that keeps a constant in +0x164
    Put32(Rec(kFigureTable, 9) + 0x164, 49);
    Put16(At<unsigned char>(0xdb7b40 + 0x9c + 0x3e), 7); // the building army 1 is sent to
    Rec(kBuildingTable, 8)[0] = 1;
    Put16(Rec(kBuildingTable, 8) + 0x10, 133); // a kind with six 16-bit figures in +0x56..+0x60
    Put16(Rec(kBuildingTable, 8) + 0x5a, 7);
    Put16(Rec(kBuildingTable, 8) + 0x5c, 8);
    Put16(Rec(kBuildingTable, 8) + 0x5e, 9);
    Put16(Rec(kFigureTable, 10) + 0xe, 1);
    Put16(Rec(kFigureTable, 10) + 0xa, 0x33); // +0x138 names a building
    Put32(Rec(kFigureTable, 10) + 0x138, 9);
    Put16(Rec(kFigureTable, 10) + 0xb0, 7);   // only kind 0x25 keeps a building there
    Put16(Rec(kFigureTable, 22) + 0xe, 1);
    Put16(Rec(kFigureTable, 22) + 0xa, 0x4c); // +0x138 names a figure
    Put32(Rec(kFigureTable, 22) + 0x138, 7);
    Put16(Rec(kFigureTable, 23) + 0xe, 1);
    Put16(Rec(kFigureTable, 23) + 0xa, 0x43); // a god: +0x138 names its missile
    Put32(Rec(kFigureTable, 23) + 0x138, 15);
    Put16(Rec(kFigureTable, 25) + 0xe, 1);
    Put16(Rec(kFigureTable, 25) + 0xa, 0x34); // the enemy's missile: +0x5a names the one that shot it
    Put16(Rec(kFigureTable, 25) + 0x5a, 26);
    Put16(Rec(kFigureTable, 26) + 0xe, 1);
    Put16(Rec(kFigureTable, 26) + 0xa, 0x28); // a fighter: the two it fights with
    Put16(Rec(kFigureTable, 26) + 0x8c, 24);
    Put16(Rec(kFigureTable, 26) + 0x8e, 23);
    Put16(Rec(kFigureTable, 27) + 0xe, 1);
    Put16(Rec(kFigureTable, 27) + 0xa, 0x4c); // +0x164 names a figure
    Put32(Rec(kFigureTable, 27) + 0x164, 28);
    Put16(Rec(kFigureTable, 28) + 0xe, 1);
    Put16(Rec(kFigureTable, 28) + 0xa, 0x4d); // +0x5c names a figure
    Put16(Rec(kFigureTable, 28) + 0x5c, 27);
    Put16(Rec(kFigureTable, 24) + 0xe, 1);
    Put16(Rec(kFigureTable, 24) + 0xa, 0x45); // a kind not listed: stays
    Put32(Rec(kFigureTable, 24) + 0x138, 15);
    Put16(Rec(kFigureTable, 11) + 0xe, 1);
    Put16(Rec(kFigureTable, 11) + 0xa, 0x25);
    Put16(Rec(kFigureTable, 11) + 0xb0, 7);
    Put16(Rec(kRouteOwnerTable, 3), 7);
    Rec(kRouteTable, 3)[0] = 0x11;
    Put16(Rec(kBuildingListTable, 0), 5);
    Put16(Rec(kBuildingListTable, 1), 9);
    Put16(At<unsigned char>(0xd26e98), 5);     // tile 0's building
    Put16(At<unsigned char>(0xd0d878 + 2), 8); // tile 1's figure
    Put32(At<unsigned char>(0xdbb84c), 12);    // the ring's first free number
    Put16(At<unsigned char>(0xdb7b40 + 0x9c + 0x8), 7); // army 1's first member
    Put32(At<unsigned char>(0x91ebf8), 9);     // the highest building in use
    Put32(At<unsigned char>(0x91ebf4), 4000);  // a number a loop stops at: stays
    // Save block 13 (150 records of 124 bytes): its +2 is a kind with flags (0x401108 compares the byte with 4,
    // 0x46158e with 1), not a building: a value in the buildings' range stays.
    Put16(At<unsigned char>(0x9173f4 + 124 + 2), 0x813);
    // A message's +0x1e is one of the parameters the poster copies in whole (0x521b51), not a figure.
    Put16(At<unsigned char>(0xfd3838 + 60 + 0x1e), 2);

    // The pieces of a sanctuary or a monument name another piece in three fields; the kinds beside them keep amounts.
    const unsigned short pieces[] = {0x53, 0x54, 0x62, 0x63, 0x64, 0x67, 0x72, 0x73, 0x74, 0x75, 0x76};
    const bool isPiece[] = {false, true, true, false, true, true, true, false, false, true, false};
    for (int i = 0; i < 11; ++i) {
        unsigned char *r = Rec(kBuildingTable, 30 + i);
        r[0] = 1;
        Put16(r + 0x10, static_cast<short>(pieces[i]));
        Put32(r + 0xa4, 30);
        Put32(r + 0xb0, 31);
        Put16(r + 0xc4, static_cast<short>(30 + i));
        Put16(r + 0xbe, 9); // how far it is, not a figure
        Put32(r + 0x5c, 15);
    }
    unsigned char *flags = Rec(kBuildingTable, 41); // a piece whose +0xc4 holds flags: building 8 is not of its kind
    flags[0] = 1;
    Put16(flags + 0x10, 0x59);
    Put16(flags + 0xc4, 8);
    unsigned char *four = Rec(kBuildingTable, 42); // a kind with four figures
    four[0] = 1;
    Put16(four + 0x10, 61);
    for (int i = 0; i < 4; ++i) {
        Put16(four + 0xbc + 2 * i, static_cast<short>(23 + i));
    }
    unsigned char *other = Rec(kBuildingTable, 43); // its +0xc4 is the number of a piece, but of another kind
    other[0] = 1;
    Put16(other + 0x10, 0x59);
    Put16(other + 0xc4, 31);
    unsigned char *second = Rec(kBuildingTable, 44); // the other kind with four figures
    second[0] = 1;
    Put16(second + 0x10, 62);
    for (int i = 0; i < 4; ++i) {
        Put16(second + 0xbc + 2 * i, static_cast<short>(23 + i));
    }
    Put16(At<unsigned char>(0x9173f4 + 124 + 0x46), 5); // the building an invasion goes for

    const std::vector<unsigned char> before = State();
    const ls::Memory live{&LiveTable, &LiveData};
    ls::Shift s;
    s.figures = 5000; // not the buildings' shift: a field listed as the other kind is seen
    ls::Renumber(live, s);
    bool moved = Rec(kBuildingTable, 5)[0] == 0 && Rec(kBuildingTable, 4005)[0] == 1 && Rec(kBuildingTable, 4009)[0] == 1 &&
                 Short(Rec(kFigureTable, 7) + 0xe) == 0 && Short(Rec(kFigureTable, 5007) + 0xe) == 1 &&
                 Short(Rec(kRouteOwnerTable, 3)) == 0 && Rec(kRouteTable, 3)[0] == 0 && Rec(kRouteTable, 2003)[0] == 0x11;
    g_check(moved, "shift: the records moved up (building 5 to 4,005, figure 7 to 5,007, route 3 to 2,003, its owner)");
    g_check(Long(Rec(kFigureTable, 5023) + 0x138) == 5015 && Long(Rec(kFigureTable, 5024) + 0x138) == 15,
            "shift: a god names its missile in +0x138; a kind not listed keeps its bytes");
    g_check(Short(Rec(kFigureTable, 5025) + 0x5a) == 5026 && Short(Rec(kFigureTable, 5026) + 0x8c) == 5024 &&
                Short(Rec(kFigureTable, 5026) + 0x8e) == 5023 && Long(Rec(kFigureTable, 5027) + 0x164) == 5028 &&
                Short(Rec(kFigureTable, 5028) + 0x5c) == 5027,
            "shift: a missile names the one that shot it, a fighter the two it fights with; +0x164 and +0x5c by kind");
    bool named = true;
    for (int i = 0; i < 11; ++i) {
        const unsigned char *r = Rec(kBuildingTable, 4030 + i);
        const int up = isPiece[i] ? 4000 : 0;
        named = named && Long(r + 0xa4) == 30 + up && Long(r + 0xb0) == 31 + up && Short(r + 0xc4) == 30 + i + up &&
                Long(r + 0x5c) == 15 + (isPiece[i] ? 5000 : 0) && Short(r + 0xbe) == 9;
    }
    g_check(named, "shift: a piece of a sanctuary or a monument names other pieces in three fields and its artisan in one; the "
                   "kinds beside: amounts");
    const unsigned char *n4 = Rec(kBuildingTable, 4042);
    const unsigned char *m4 = Rec(kBuildingTable, 4044);
    g_check(Short(m4 + 0xbc) == 5023 && Short(m4 + 0xbe) == 5024 && Short(m4 + 0xc0) == 5025 && Short(m4 + 0xc2) == 5026 &&
                Short(Rec(kBuildingTable, 4043) + 0xc4) == 31,
            "shift: the second kind with four figures; a piece's third word that is the number of another kind of piece stays");
    g_check(Short(Rec(kBuildingTable, 4041) + 0xc4) == 8 && Short(n4 + 0xbc) == 5023 && Short(n4 + 0xbe) == 5024 &&
                Short(n4 + 0xc0) == 5025 && Short(n4 + 0xc2) == 5026 &&
                Short(At<unsigned char>(0x9173f4 + 124 + 0x46)) == 4005,
            "shift: flags in a piece's third word stay; a building's four figures; the building an invasion goes for");
    const unsigned char *b = Rec(kBuildingTable, 4005), *f = Rec(kFigureTable, 5007), *g = Rec(kFigureTable, 5008);
    const bool fields = Short(b + 0x2a) == 5007 && Short(b + 0x38) == 4009 &&
                        static_cast<unsigned short>(Short(b + 0xb6)) == (0x8000 | 5007) && Long(b + 0x5c) == 8 && static_cast<unsigned short>(Short(Rec(kBuildingTable, 4010) + 0xb6)) == (0x8000 | 5007) && Short(Rec(kBuildingTable, 4010) + 0x2c) == 7 && Short(Rec(kBuildingTable, 4011) + 0x2c) == 5007 && Short(Rec(kBuildingTable, 4011) + 0xb6) == 7 && Short(Rec(kBuildingTable, 4011) + 0x30) == 5008 && Short(Rec(kBuildingTable, 4012) + 0x30) == 4009 && Long(Rec(kFigureTable, 5016) + 0x128) == 5007 && Long(Rec(kFigureTable, 5017) + 0x128) == 100 && Short(Rec(kFigureTable, 5018) + 0x178) == 4009 && Short(Rec(kFigureTable, 5011) + 0xb4) == 4009 && Short(Rec(kFigureTable, 5011) + 0xb8) == 4009 && Short(Rec(kFigureTable, 5019) + 0x5e) == 1 && Short(Rec(kFigureTable, 5020) + 0x5e) == 4009 && Short(Rec(kFigureTable, 5021) + 0xb0) == 4009 && Long(Rec(kBuildingTable, 4009) + 0x5c) == 5007 &&
                        Short(f + 0x5c) == 4005 && Short(f + 0x5a) == 4005 && Short(f + 0x3a) == 2003 && Short(f + 0x82) == -1 &&
                        Short(g + 0x5c) == 100 && Short(Rec(kRouteOwnerTable, 2003)) == 5007 &&
                        Short(Rec(kBuildingListTable, 0)) == 4005 && Short(Rec(kBuildingListTable, 1)) == 4009 &&
                        Short(At<unsigned char>(0xd26e98)) == 4005 && Short(At<unsigned char>(0xd0d878 + 2)) == 5008 &&
                        Long(At<unsigned char>(0xdbb84c)) == 5012 &&
                        Short(At<unsigned char>(0xdb7b40 + 0x9c + 0x8)) == 5007 &&
                        Long(At<unsigned char>(0x91ebf8)) == 4009 && Long(At<unsigned char>(0x91ebf4)) == 4000 &&
                        Short(At<unsigned char>(0x9173f4 + 124 + 2)) == 0x813 &&
                        Short(At<unsigned char>(0xfd3838 + 60 + 0x1e)) == 2 &&
                        Short(Rec(kBuildingTable, 4006) + 0xb6) == 150 &&
                        Short(Rec(kBuildingTable, 4007) + 0x2c) == 3 && Long(Rec(kBuildingTable, 4007) + 0x5c) == 20 &&
                        Short(f + 0x7e) == 2 && Long(f + 0x164) == 8 && Long(Rec(kFigureTable, 5012) + 0x164) == 5008 && Short(f + 0x178) == 9 && Short(Rec(kFigureTable, 5013) + 0x178) == 4009 &&
                        Short(Rec(kFigureTable, 5014) + 0x178) == 1 && Short(Rec(kFigureTable, 5015) + 0x5a) == 5008 &&
                        Long(Rec(kFigureTable, 5009) + 0x164) == 49 &&Short(Rec(kBuildingTable, 4006) + 0xc2) == 8 &&
                        Short(Rec(kBuildingTable, 4007) + 0xbc) == -1560 &&
                        Short(At<unsigned char>(0xdb7b40 + 0x9c + 0x6)) == 4009 &&
                        Short(At<unsigned char>(0xdb7b40 + 0x9c + 0x3e)) == 4007 &&
                        Short(Rec(kBuildingTable, 4008) + 0x5a) == 5007 && Short(Rec(kBuildingTable, 4008) + 0x5c) == 5008 &&
                        Short(Rec(kBuildingTable, 4008) + 0x5e) == 5009 &&
                        Long(Rec(kFigureTable, 5010) + 0x138) == 4009 && Long(Rec(kFigureTable, 5022) + 0x138) == 5007 && Short(Rec(kFigureTable, 5010) + 0xb0) == 7 &&
                        Short(Rec(kFigureTable, 5011) + 0xb0) == 4007 &&
                        Long(At<unsigned char>(0xef5dd8 + 52 + 0x8)) == 4009 &&
                        Long(At<unsigned char>(0xef5dd8 + 52 + 0x18)) == 5008 &&
                        Long(At<unsigned char>(0xf0e4e8 + 28 + 0x0)) == 5008 &&
                        Long(At<unsigned char>(0xf0e4e8 + 28 + 0x4)) == 4009 &&
                        Long(At<unsigned char>(0xf0e4e8 + 28 + 0x8)) == 1 &&
                        Long(At<unsigned char>(0xfe43f0 + 32 + 0x4)) == 5007 &&
                        Long(At<unsigned char>(0xfe43f0 + 32 + 0x8)) == -1 &&
                        Long(At<unsigned char>(0xfe43f0 + 32 + 0x1c)) == 5008;
    g_check(fields, "shift: each kind of field (16, 32 and 15 bits, by kind, in a table, in .data, the army) renumbered; "
                    "-1, an amount, the loop's end 4,000, save block 13's kind, a message's parameter, the amounts some kinds keep in +0x2c, +0x5c and +0xb6, figure +0x7e and a constant in +0x164 kept; the gods', the "
                    "heroes' and the monsters' numbers renumbered");
    ls::Renumber(live, s);
    g_check(State() == before, "shift: renumbered twice: every byte of .data and of the larger tables as before");
}

void TheCopy()
{
    const std::vector<unsigned char> before = State();
    // padded as smoke.py pads it in a traced run
    SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_SHIFT", (std::wstring(L"on") + std::wstring(600, L' ')).c_str());
    const bool on = ls::On();
    const core::diag::trace::View *v = ls::View();
    g_check(on && v != nullptr, "shift: asked for with the larger counts: on, a copy for the trace");
    if (!on || !v) {
        return;
    }
    g_check(!v->prepare(), "shift: no copy before the city is renumbered (the trace stops)");
    ls::SetInstallForTest([] { return true; });
    // A run shifts each kind as far up as its larger table allows, by a multiple of 16.
    const ls::Shift w = ls::Widest();
    g_check(w.buildings == 12000 && w.figures == 6000 && w.routes == 2992 && kBuildingTable.Count() == 16000 &&
                kFigureTable.Count() == 8000 && kRouteTable.Count() == 4000,
            "shift: the widest shifts with 16,000, 8,000 and 4,000 records: 12,000, 6,000 and 2,992");
    const int moved = 5 + w.buildings;
    const bool shifted = ls::BeforeEntry() && Rec(kBuildingTable, moved)[0] == 1 && Rec(kBuildingTable, 5)[0] == 0;
    g_check(shifted, "shift: before the first tick: the city renumbered (building 5 is 12,005)");
    g_check(ls::BeforeEntry() && Rec(kBuildingTable, moved)[0] == 1, "  and only once");
    g_check(v->prepare(), "shift: the copy made");
    std::vector<unsigned char> data(kDataSize);
    v->copyData(data.data());
    const unsigned char *blocks = static_cast<const unsigned char *>(
        v->locate(reinterpret_cast<unsigned long>(At<unsigned char>(kBuildingTable)), kBuildingTable.count * kBuildingTable.size));
    const unsigned char *grid = static_cast<const unsigned char *>(
        v->locate(reinterpret_cast<unsigned long>(At<unsigned char>(0xd26e98)), 2 * 51984));
    const unsigned char *army = static_cast<const unsigned char *>(
        v->locate(reinterpret_cast<unsigned long>(At<unsigned char>(0xdb7b40)), 0x9c * 100));
    bool same = std::memcmp(data.data(), before.data(), kDataSize) == 0 && blocks && grid && army &&
                std::memcmp(blocks, before.data() + kDataSize, kBuildingTable.count * kBuildingTable.size) == 0 &&
                std::memcmp(grid, before.data() + (0xd26e98 - kDataLow), 2 * 51984) == 0 &&
                std::memcmp(army, before.data() + (0xdb7b40 - kDataLow), 0x9c * 100) == 0;
    g_check(same, "shift: the copy is the city as it was: .data, a larger table, a block of .data, a moved table");
    g_check(ls::Records(kBuildingTable)[5 * kBuildingTable.size] == 1 &&
                ls::Records(kBuildingTable)[static_cast<DWORD>(moved) * kBuildingTable.size] == 0,
            "shift: the check after a tick reads the copy (building 5 in use, 12,005 not)");
    unsigned char dummy[8];
    g_check(v->locate(reinterpret_cast<unsigned long>(dummy), 8) == nullptr, "shift: memory of neither: not in the copy");

    // The hooks' code alone: the searches start at the shifted numbers.
    ls::SetHooksForTest(reinterpret_cast<void *>(&BuildingBack), reinterpret_cast<void *>(&RouteBack), 4001,
                        Rec(kBuildingTable, 4001), 2001);
    reinterpret_cast<void (*)()>(&CallBuildingFirst)();
    int route = 0x77;
    CallRouteFirst(&route);
    g_check(g_gotEbp == 4001 && g_gotSlot == 4001 && g_gotEbx == Rec(kBuildingTable, 4001) && route == 2001 &&
                g_gotEax == 1,
            "shift: building_create's search starts at 4,001 (ebp, its variable, ebx the record), the routes' at 2,001 "
            "with eax 1");
    SetEnvironmentVariableW(L"IMPRESSIONS_LIMIT_SHIFT", nullptr);
}

} // namespace

void LimitShift(void (*check)(bool ok, const char *what))
{
    g_check = check;
    Values();
    Renumbering();
    TheCopy();
}
