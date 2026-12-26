// Whom a hero, a soldier or a citizen in danger looks for, of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57), written from its disassembly (0x4e32c0, 0x4d2260,
// 0x4f1a60, 0x4f1b50, 0x4fc5f0, 0x4fc870, 0x4fca00, 0x4fca60, 0x4fcca0).
//
// The code follows the original's instructions: every conditional jump has a mark on each side (the even one where the
// jump is taken, unless said otherwise) but for the five sides said below to be out of reach; reads and writes have
// the original's width, order and number, and eax is returned whole. The loops over the kinds of monsters and over the
// gods have a fixed number of rounds and test at their end. A number read from a record is used as it is, counted from
// where the table is now. ecx, edx and the flags are not reproduced.
#include "games/zeus/reimpl/figure/hero_targets.h"

#include "core/hook/site.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/reimpl/event_loop_helpers.h"
#include "games/zeus/reimpl/event_shared_helpers.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure_carriers.h"
#include "games/zeus/reimpl/figure_targets.h"
#include "games/zeus/reimpl/war_and_moves.h"

#include <cstdint>

namespace zeus::reimpl {

using core::reimpl::Branch;
using core::site::At;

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
u32 Dword(u32 address)
{
    return *At<volatile u32>(address);
}
void SetByte(u32 address, u32 v)
{
    *At<volatile u8>(address) = static_cast<u8>(v);
}
void SetWord(u32 address, u32 v)
{
    *At<volatile u16>(address) = static_cast<u16>(v);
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
constexpr s32 Signed(u16 v)
{
    return static_cast<s16>(v);
}
s32 SignedWord(u32 address) // sign-extended to 32 bits
{
    return Signed(Word(address));
}
u32 FigureAt(u32 n)
{
    return kFigureTable + n * kFigureTable.size;
}
// Where a game variable is, as a number: what the original leaves in eax when it has computed that address.
int AddressOf(u32 address)
{
    return S(static_cast<u32>(reinterpret_cast<std::uintptr_t>(At<volatile u8>(address))));
}
// A record of the game as a method's this.
void *Object(u32 address)
{
    return reinterpret_cast<void *>(static_cast<std::uintptr_t>(address));
}

using OneFn = int(__cdecl *)(int a);
using TwoFn = int(__cdecl *)(int a, int b);
using FourFn = int(__cdecl *)(int a, int b, int c, int d);
using SelfFn = int(__thiscall *)(void *self);
using SelfOneFn = int(__thiscall *)(void *self, int a);

// The figure's fields.
constexpr u32 kFigKind = 0x0a;      // byte
constexpr u32 kFigSubKind = 0x0b;   // byte
constexpr u32 kFigState = 0x0e;     // byte: 1 alive
constexpr u32 kFigX = 0x14;         // word, signed
constexpr u32 kFigY = 0x16;         // word, signed
constexpr u32 kFigToX = 0x24;       // word, signed
constexpr u32 kFigToY = 0x26;       // word, signed
constexpr u32 kFigAction = 0x38;    // byte: 4 being gone
constexpr u32 kFigByte65 = 0x65;    // byte
constexpr u32 kFigTarget = 0x82;    // word, signed: a figure
constexpr u32 kFigFlags = 0x10c;    // dword: bit 1 somebody's target
constexpr u32 kFigHunter = 0x120;   // word, signed: the hero that is after this monster

constexpr u32 kKindHero = 0x45;     // the figures that are after a monster
constexpr u32 kStatMonster = 8;     // figure_stat's item 0 for a monster that can be fought
constexpr u32 kStatGod = 0x0a;      // and for a god
constexpr s32 kFarAway = 0x270f;

constexpr u32 kMonsters = 0xfe43f0, kMonsterSize = 0x20, kMonsterKinds = 18; // records, the kind first
constexpr u32 kMonstersEnd = kMonsters + kMonsterSize * kMonsterKinds;
constexpr u32 kMonsterMore = 0x0c;  // dword, signed: how many more than one there are
// The gods' records, the byte +0 is 1 for one in the game
constexpr u32 kGodRecords = 0xef5dd8, kGodRecordSize = 0x34, kGodKinds = 14;
constexpr u32 kGodsEnd = kGodRecords + kGodRecordSize * kGodKinds;

constexpr u32 kLastDx = 0xf1395c, kLastDy = 0xf13958; // dwords: the last |dx|, |dy| a search measured

static_assert(kMonstersEnd == 0xfe4630 && kGodsEnd == 0xef60b0, "the ends the original compares with");

} // namespace

const core::site::Site kMonsterFigureAtSite{"monster_figure_at", 0x52f1d0,
    {0x8b, 0x51, 0x04, 0x83, 0xec, 0x08, 0x53, 0x55}};
const core::site::Site kGodFigureSite{"god_figure", 0x4ea490, {0x8b, 0x51, 0x18, 0x85, 0xd2, 0x74, 0x33, 0x8d}};
const core::site::Site kRouteReachesWaterSite{"route_reaches_water", 0x58b560,
    {0x53, 0x55, 0x56, 0x57, 0xb9, 0x10, 0xcb, 0x00}};

// 0x4e32c0. The number after the last figure's reads and writes the record right behind the table, as the original
// does. Marks: 0, 1 the figure 0 (0x4e32c6); 2, 3 not marked (0x4e32e0); 4, 5 another target (0x4e32f0); 6, 7 more
// figures (0x4e3301).
int __cdecl FigureDropTargetLinks(int figure)
{
    if (figure == 0) { // 0x4e32c6
        Branch(0);
        return S(core::reimpl::EntryRegisters().eax);
    }
    Branch(1);
    const u32 flags = FigureAt(U(figure)) + kFigFlags;
    const u32 was = Dword(flags); // 0x4e32d7
    if ((was & 2u) == 0) {        // 0x4e32e0
        Branch(2);
        return S(was);
    }
    Branch(3);
    SetDword(flags, was & 0xfffffffdu); // 0x4e32e4
    const u32 end = kFigureTable.End() + kFigTarget;
    for (u32 target = FigureAt(1) + kFigTarget;;) {
        if (SignedWord(target) != figure) { // 0x4e32f0
            Branch(4);
        }
        else {
            Branch(5);
            SetWord(target, 0); // 0x4e32f2
        }
        target += kFigureTable.size;
        if (target < end) { // 0x4e3301
            Branch(6);
            continue;
        }
        Branch(7);
        return AddressOf(target);
    }
}

// 0x4d2260. Marks: 0, 1 it has a target (0x4d227a); 2, 3 none found (0x4d2292).
int __cdecl FigureAttackNearTarget(int figure)
{
    const u32 f = FigureAt(U(figure));
    if (Word(f + kFigTarget) != 0) { // 0x4d227a
        Branch(0);
        return S(core::reimpl::EntryRegisters().eax);
    }
    Branch(1);
    const int range = core::site::Function<TwoFn>(kFigureStatSite)(figure, 6);             // 0x4d227f
    const int found = core::reimpl::Function<TwoFn>(kFigureFindTargetNear)(figure, range); // 0x4d2286
    if (found == 0) {                                                                      // 0x4d2292
        Branch(2);
        return found;
    }
    Branch(3);
    core::reimpl::Function<TwoFn>(kFigureLinkTarget)(figure, found); // 0x4d2296
    const u32 t = FigureAt(U(found));
    SetWord(f + kFigToX, Word(t + kFigX));                               // 0x4d22b0
    SetWord(f + kFigToY, Word(t + kFigY));                               // 0x4d22be
    SetByte(f + kFigAction, 0x16);                                       // 0x4d22c5
    return core::reimpl::Function<TwoFn>(kFigureRouteRemove)(figure, 1); // 0x4d22cc
}

// 0x4f1a60. The first figure of each kind. Marks: 0, 1 none of the kind (0x4f1a8d); 2 alive (0x4f1aa5; the other side
// cannot be reached: 0x52f1d0 answers only a living figure, so from here on the odd mark is the side where the jump is
// taken); 3, 4 the action 4 (0x4f1ab2); 5, 6 not one to fight (0x4f1ac2); 7, 8 the figure's x not above the monster's
// (0x4f1aee), then 9, 10 not below it (0x4f1af4); 11 .. 14 the same for y (0x4f1b05, 0x4f1b0d); 15, 16 |dx| below |dy|
// (0x4f1b1d); 17, 18 no nearer than the best (0x4f1b25); 19, 20 more kinds (0x4f1b38).
int __cdecl MonsterNearestFigure(int figure)
{
    s32 best = kFarAway;
    int answer = 0;
    for (u32 record = kMonsters;;) {
        const int monster = core::site::Function<SelfOneFn>(kMonsterFigureAtSite)(Object(record), 0); // 0x4f1a84
        const u32 m = FigureAt(U(monster));
        if (monster == 0) { // 0x4f1a8d
            Branch(0);
        }
        else if (Branch(1), Byte(m + kFigState) != 1) { // 0x4f1aa5
            // Never: 0x52f1d0 answers only a living figure.
        }
        else if (Branch(2), Byte(m + kFigAction) == 4) { // 0x4f1ab2
            Branch(3);
        }
        else if (Branch(4), U(core::site::Function<TwoFn>(kFigureStatSite)(monster, 0)) != kStatMonster) { // 0x4f1ac2
            Branch(5);
        }
        else {
            Branch(6);
            const s32 toY = SignedWord(m + kFigY); // 0x4f1ac4
            const s32 toX = SignedWord(m + kFigX);
            const u32 f = FigureAt(U(figure));
            const s32 y = SignedWord(f + kFigY); // 0x4f1ade
            const s32 x = SignedWord(f + kFigX);
            s32 dx = 0, dy = 0;
            if (x > toX) { // 0x4f1aee
                Branch(8);
                dx = x - toX;
            }
            else if (Branch(7), x >= toX) { // 0x4f1af4
                Branch(9);
            }
            else {
                Branch(10);
                dx = toX - x;
            }
            SetDword(kLastDx, U(dx)); // 0x4f1b00
            if (y > toY) {               // 0x4f1b05
                Branch(12);
                dy = y - toY;
            }
            else if (Branch(11), y >= toY) { // 0x4f1b0d
                Branch(13);
            }
            else {
                Branch(14);
                dy = toY - y;
            }
            SetDword(kLastDy, U(dy)); // 0x4f1b17
            s32 distance = dy;
            if (dx < dy) { // 0x4f1b1d
                Branch(15);
            }
            else {
                Branch(16);
                distance = dx;
            }
            if (distance >= best) { // 0x4f1b25
                Branch(17);
            }
            else {
                Branch(18);
                answer = monster;
                best = distance;
            }
        }
        record += kMonsterSize;
        if (record < kMonstersEnd) { // 0x4f1b38
            Branch(19);
            continue;
        }
        Branch(20);
        return answer;
    }
}

// 0x4f1b50. The same from a tile; the caller's numbers are whole dwords, and the differences wrap as sub does. Marks as
// above: 0, 1 (0x4f1b83); 2 alive (0x4f1b9b; the other side cannot be reached: 0x52f1d0 answers only a living figure,
// so from here on the odd mark is the side where the jump is taken); 3, 4 (0x4f1ba4); 5, 6 (0x4f1bb4); 7, 8 (0x4f1bc6);
// 9, 10 (0x4f1bce); 11, 12 (0x4f1be0); 13, 14 (0x4f1be8); 15, 16 (0x4f1bf9); 17, 18 (0x4f1c01); 19, 20 (0x4f1c1c).
int __cdecl MonsterNearestTile(int x, int y)
{
    s32 best = kFarAway;
    int answer = 0;
    for (u32 record = kMonsters;;) {
        const int monster = core::site::Function<SelfOneFn>(kMonsterFigureAtSite)(Object(record), 0); // 0x4f1b7a
        const u32 m = FigureAt(U(monster));
        if (monster == 0) { // 0x4f1b83
            Branch(0);
        }
        else if (Branch(1), Byte(m + kFigState) != 1) { // 0x4f1b9b
            // Never: 0x52f1d0 answers only a living figure.
        }
        else if (Branch(2), Byte(m + kFigAction) == 4) { // 0x4f1ba4
            Branch(3);
        }
        else if (Branch(4), U(core::site::Function<TwoFn>(kFigureStatSite)(monster, 0)) != kStatMonster) { // 0x4f1bb4
            Branch(5);
        }
        else {
            Branch(6);
            const s32 toX = SignedWord(m + kFigX); // 0x4f1bb6
            const s32 toY = SignedWord(m + kFigY);
            u32 dx = 0, dy = 0;
            if (x > toX) { // 0x4f1bc6
                Branch(8);
                dx = U(x) - U(toX);
            }
            else if (Branch(7), x >= toX) { // 0x4f1bce
                Branch(9);
            }
            else {
                Branch(10);
                dx = U(toX) - U(x);
            }
            SetDword(kLastDx, dx); // 0x4f1bda
            if (y > toY) {            // 0x4f1be0
                Branch(12);
                dy = U(y) - U(toY);
            }
            else if (Branch(11), y >= toY) { // 0x4f1be8
                Branch(13);
            }
            else {
                Branch(14);
                dy = U(toY) - U(y);
            }
            SetDword(kLastDy, dy); // 0x4f1bf4
            s32 distance = S(dy);
            if (S(dx) < S(dy)) { // 0x4f1bf9
                Branch(15);
            }
            else {
                Branch(16);
                distance = S(dx);
            }
            if (distance >= best) { // 0x4f1c01
                Branch(17);
            }
            else {
                Branch(18);
                answer = monster;
                best = distance;
            }
        }
        record += kMonsterSize;
        if (record < kMonstersEnd) { // 0x4f1c1c
            Branch(19);
            continue;
        }
        Branch(20);
        return answer;
    }
}

// 0x4fc5f0. The first one within the limit is taken whatever its distance; the sea's god may also be reached by the way
// to where he goes. Marks: 0, 1 not in the game (0x4fc60d); 2, 3 not in person (0x4fc61c); 4 alive (0x4fc635; the other
// side cannot be reached: 0x4ea490 answers only a living figure, so from here on the odd mark is the side where the
// jump is taken); 5, 6 the action 4 (0x4fc643); 7, 8 +0x65 (0x4fc651); 9 .. 14 the actions 0x3d, 0x49, 0x0b (0x4fc659,
// 0x4fc661, 0x4fc669); 15, 16 not one to fight (0x4fc67d); 17, 18 a way there (0x4fc6bc); 19, 20 not the sea's god
// (0x4fc6c9); 21, 22 no way from there on (0x4fc6f9); 23, 24 the figure's x not above the god's (0x4fc719), then 25, 26
// not below it (0x4fc721); 27 .. 30 the same for y (0x4fc730, 0x4fc738); 31, 32 |dx| at least |dy| (0x4fc748); 33, 34
// too far (0x4fc750); 35, 36 the first one (0x4fc754); 37, 38 no nearer (0x4fc75a); 39, 40 more gods (0x4fc773).
int __cdecl HeroNearestGod(int figure, int farthest)
{
    s32 best = kFarAway;
    int answer = 0;
    // One god; true when it is the best so far.
    const auto better = [&](u32 record, int &god) {
        if (Byte(record) != 1) { // 0x4fc60d
            Branch(0);
            return false;
        }
        Branch(1);
        god = core::site::Function<SelfFn>(kGodFigureSite)(Object(record)); // 0x4fc613
        if (god == 0) {                                                     // 0x4fc61c
            Branch(2);
            return false;
        }
        Branch(3);
        const u32 g = FigureAt(U(god));
        if (Byte(g + kFigState) != 1) { // 0x4fc635
            return false; // never: 0x4ea490 answers only a living figure
        }
        Branch(4);
        const u8 action = Byte(g + kFigAction); // 0x4fc63b
        if (action == 4) {                      // 0x4fc643
            Branch(5);
            return false;
        }
        Branch(6);
        if (Byte(g + kFigByte65) != 0) { // 0x4fc651
            Branch(7);
            return false;
        }
        Branch(8);
        if (action == 0x3d) { // 0x4fc659
            Branch(9);
            return false;
        }
        Branch(10);
        if (action == 0x49) { // 0x4fc661
            Branch(11);
            return false;
        }
        Branch(12);
        if (action == 0x0b) { // 0x4fc669
            Branch(13);
            return false;
        }
        Branch(14);
        if (U(core::site::Function<TwoFn>(kFigureStatSite)(god, 0)) != kStatGod) { // 0x4fc67d
            Branch(15);
            return false;
        }
        Branch(16);
        const u32 f = FigureAt(U(figure));
        {
            const s32 toX = SignedWord(g + kFigX); // 0x4fc687
            const s32 toY = SignedWord(g + kFigY);
            const s32 y = SignedWord(f + kFigY); // 0x4fc6a2
            const s32 x = SignedWord(f + kFigX);
            if (core::reimpl::Function<FourFn>(kRouteFloodReachesB)(x, y, toX, toY) != 0) { // 0x4fc6bc
                Branch(17);
            }
            else {
                Branch(18);
                if ((U(core::reimpl::Function<OneFn>(kFigureIsPoseidon)(god)) & 0xffu) == 0) { // 0x4fc6c9
                    Branch(19);
                    return false;
                }
                Branch(20);
                const s32 y2 = SignedWord(g + kFigToY); // 0x4fc6cf
                const s32 x2 = SignedWord(g + kFigToX);
                const s32 y1 = SignedWord(g + kFigY);
                const s32 x1 = SignedWord(g + kFigX);
                if (core::site::Function<FourFn>(kRouteReachesWaterSite)(x1, y1, x2, y2) == 0) { // 0x4fc6f9
                    Branch(21);
                    return false;
                }
                Branch(22);
            }
        }
        const s32 toX = SignedWord(g + kFigX); // 0x4fc6fb
        const s32 x = SignedWord(f + kFigX);
        const s32 toY = SignedWord(g + kFigY);
        const s32 y = SignedWord(f + kFigY);
        s32 dx = 0, dy = 0;
        if (x > toX) { // 0x4fc719
            Branch(24);
            dx = x - toX;
        }
        else if (Branch(23), x >= toX) { // 0x4fc721
            Branch(25);
        }
        else {
            Branch(26);
            dx = toX - x;
        }
        SetDword(kLastDx, U(dx)); // 0x4fc72b
        if (y > toY) {               // 0x4fc730
            Branch(28);
            dy = y - toY;
        }
        else if (Branch(27), y >= toY) { // 0x4fc738
            Branch(29);
        }
        else {
            Branch(30);
            dy = toY - y;
        }
        SetDword(kLastDy, U(dy)); // 0x4fc742
        s32 distance = dx;
        if (dx >= dy) { // 0x4fc748
            Branch(31);
        }
        else {
            Branch(32);
            distance = dy;
        }
        if (distance > farthest) { // 0x4fc750
            Branch(33);
            return false;
        }
        Branch(34);
        if (answer == 0) { // 0x4fc754
            Branch(35);
        }
        else {
            Branch(36);
            if (distance >= best) { // 0x4fc75a
                Branch(37);
                return false;
            }
            Branch(38);
        }
        best = distance; // 0x4fc75e
        return true;
    };
    for (u32 record = kGodRecords;;) {
        int god = 0;
        if (better(record, god)) {
            answer = god; // 0x4fc75c
        }
        record += kGodRecordSize;
        if (record < kGodsEnd) { // 0x4fc773
            Branch(39);
            continue;
        }
        Branch(40);
        return answer;
    }
}

// 0x4fc870. How many of the kind there are is read again after each. A monster whose hero has another target, or is no
// hero any more, is given up by it before its kind is looked at. Marks: 0, 1 none of the kind (0x4fc89b); 2, 3 no
// figure there (0x4fc8ae); 4 alive (0x4fc8c6; the other side cannot be reached: 0x52f1d0 answers only a living figure,
// so from here on the odd mark is the side where the jump is taken); 5, 6 the action 4 (0x4fc8d3); 7, 8 +0x65
// (0x4fc8e1); 9, 10 nobody after it (0x4fc8f1); 11, 12 this figure is (0x4fc8f8); 13, 14 not a hero any more
// (0x4fc90c); 15, 16 the hero still is (0x4fc917); 17 .. 22 one of the three kinds (0x4fc934, 0x4fc93e, 0x4fc948); 23,
// 24 not one to fight (0x4fc95c); 25, 26 the figure's x not above the monster's (0x4fc988), then 27, 28 not below it
// (0x4fc98e); 29 .. 32 the same for y (0x4fc99f, 0x4fc9a7); 33, 34 |dx| at least |dy| (0x4fc9b7); 35, 36 above 15
// (0x4fc9be); 37, 38 no nearer (0x4fc9c4); 39, 40 more of the kind (0x4fc9d8); 41, 42 more kinds (0x4fc9eb).
int __cdecl HeroNearestMonsterExcept(int figure, int a, int b, int c)
{
    s32 best = kFarAway;
    int answer = 0;
    // One monster; true when it is the best so far.
    const auto better = [&](int monster) {
        if (monster == 0) { // 0x4fc8ae
            Branch(2);
            return false;
        }
        Branch(3);
        const u32 m = FigureAt(U(monster));
        if (Byte(m + kFigState) != 1) { // 0x4fc8c6
            return false; // never: 0x52f1d0 answers only a living figure
        }
        Branch(4);
        if (Byte(m + kFigAction) == 4) { // 0x4fc8d3
            Branch(5);
            return false;
        }
        Branch(6);
        if (Byte(m + kFigByte65) != 0) { // 0x4fc8e1
            Branch(7);
            return false;
        }
        Branch(8);
        const s32 hunter = SignedWord(m + kFigHunter); // 0x4fc8e7
        if (hunter == 0) {                             // 0x4fc8f1
            Branch(9);
        }
        else if (Branch(10), hunter == figure) { // 0x4fc8f8
            Branch(11);
        }
        else {
            Branch(12);
            const u32 h = FigureAt(U(hunter));
            if (Byte(h + kFigKind) != kKindHero) { // 0x4fc90c
                Branch(13);
            }
            else {
                Branch(14);
                if (SignedWord(h + kFigTarget) == monster) { // 0x4fc917
                    Branch(15);
                    return false;
                }
                Branch(16);
            }
            SetWord(m + kFigHunter, 0); // 0x4fc91d
        }
        const s32 kind = Byte(m + kFigSubKind); // 0x4fc92c
        if (kind == a) {                        // 0x4fc934
            Branch(17);
            return false;
        }
        Branch(18);
        if (kind == b) { // 0x4fc93e
            Branch(19);
            return false;
        }
        Branch(20);
        if (kind == c) { // 0x4fc948
            Branch(21);
            return false;
        }
        Branch(22);
        if (U(core::site::Function<TwoFn>(kFigureStatSite)(monster, 0)) != kStatMonster) { // 0x4fc95c
            Branch(23);
            return false;
        }
        Branch(24);
        const s32 toY = SignedWord(m + kFigY); // 0x4fc95e
        const s32 toX = SignedWord(m + kFigX);
        const u32 f = FigureAt(U(figure));
        const s32 y = SignedWord(f + kFigY); // 0x4fc978
        const s32 x = SignedWord(f + kFigX);
        s32 dx = 0, dy = 0;
        if (x > toX) { // 0x4fc988
            Branch(26);
            dx = x - toX;
        }
        else if (Branch(25), x >= toX) { // 0x4fc98e
            Branch(27);
        }
        else {
            Branch(28);
            dx = toX - x;
        }
        SetDword(kLastDx, U(dx)); // 0x4fc99a
        if (y > toY) {               // 0x4fc99f
            Branch(30);
            dy = y - toY;
        }
        else if (Branch(29), y >= toY) { // 0x4fc9a7
            Branch(31);
        }
        else {
            Branch(32);
            dy = toY - y;
        }
        SetDword(kLastDy, U(dy)); // 0x4fc9b1
        s32 distance = dx;
        if (dx >= dy) { // 0x4fc9b7
            Branch(33);
        }
        else {
            Branch(34);
            distance = dy;
        }
        if (distance > 0x0f) { // 0x4fc9be
            Branch(35);
            return false;
        }
        Branch(36);
        if (distance >= best) { // 0x4fc9c4
            Branch(37);
            return false;
        }
        Branch(38);
        best = distance; // 0x4fc9ca
        return true;
    };
    for (u32 record = kMonsters;;) {
        if (S(Dword(record + kMonsterMore) + 1u) <= 0) { // 0x4fc89b
            Branch(0);
        }
        else {
            Branch(1);
            for (s32 place = 0;;) {
                const int monster =
                    core::site::Function<SelfOneFn>(kMonsterFigureAtSite)(Object(record), place); // 0x4fc8a5
                if (better(monster)) {
                    answer = monster; // 0x4fc9c6
                }
                const u32 more = Dword(record + kMonsterMore); // 0x4fc9d2
                ++place;
                if (place < S(more + 1u)) { // 0x4fc9d8
                    Branch(39);
                    continue;
                }
                Branch(40);
                break;
            }
        }
        record += kMonsterSize;
        if (record < kMonstersEnd) { // 0x4fc9eb
            Branch(41);
            continue;
        }
        Branch(42);
        return answer;
    }
}

// 0x4fca60. The same but for the order (whether it can be fought before its kind), the kinds wanted instead of not, and
// no limit. Marks: 0, 1 none of the kind (0x4fca8b); 2, 3 no figure there (0x4fca9e); 4 alive (0x4fcab6; the other side
// cannot be reached: 0x52f1d0 answers only a living figure, so from here on the odd mark is the side where the jump is
// taken); 5, 6 the action 4 (0x4fcac3); 7, 8 +0x65 (0x4fcad1); 9, 10 nobody after it (0x4fcae1); 11, 12 this figure is
// (0x4fcae8); 13, 14 not a hero any more (0x4fcafc); 15, 16 the hero still is (0x4fcb07); 17, 18 not one to fight
// (0x4fcb24); 19, 20 the first kind (0x4fcb38); 21, 22 the second (0x4fcb3e); 23, 24 nor the third (0x4fcb44); 25, 26
// the figure's x not above the monster's (0x4fcb70), then 27, 28 not below it (0x4fcb76); 29 .. 32 the same for y
// (0x4fcb87, 0x4fcb8f); 33, 34 |dx| below |dy| (0x4fcb9f); 35, 36 no nearer (0x4fcba7); 37, 38 more of the kind
// (0x4fcbbb); 39, 40 more kinds (0x4fcbce).
int __cdecl HeroNearestMonsterOf(int figure, int a, int b, int c)
{
    s32 best = kFarAway;
    int answer = 0;
    // One monster; true when it is the best so far.
    const auto better = [&](int monster) {
        if (monster == 0) { // 0x4fca9e
            Branch(2);
            return false;
        }
        Branch(3);
        const u32 m = FigureAt(U(monster));
        if (Byte(m + kFigState) != 1) { // 0x4fcab6
            return false; // never: 0x52f1d0 answers only a living figure
        }
        Branch(4);
        if (Byte(m + kFigAction) == 4) { // 0x4fcac3
            Branch(5);
            return false;
        }
        Branch(6);
        if (Byte(m + kFigByte65) != 0) { // 0x4fcad1
            Branch(7);
            return false;
        }
        Branch(8);
        const s32 hunter = SignedWord(m + kFigHunter); // 0x4fcad7
        if (hunter == 0) {                             // 0x4fcae1
            Branch(9);
        }
        else if (Branch(10), hunter == figure) { // 0x4fcae8
            Branch(11);
        }
        else {
            Branch(12);
            const u32 h = FigureAt(U(hunter));
            if (Byte(h + kFigKind) != kKindHero) { // 0x4fcafc
                Branch(13);
            }
            else {
                Branch(14);
                if (SignedWord(h + kFigTarget) == monster) { // 0x4fcb07
                    Branch(15);
                    return false;
                }
                Branch(16);
            }
            SetWord(m + kFigHunter, 0); // 0x4fcb0d
        }
        if (U(core::site::Function<TwoFn>(kFigureStatSite)(monster, 0)) != kStatMonster) { // 0x4fcb24
            Branch(17);
            return false;
        }
        Branch(18);
        const s32 kind = Byte(m + kFigSubKind); // 0x4fcb30
        if (kind == a) {                        // 0x4fcb38
            Branch(19);
        }
        else if (Branch(20), kind == b) { // 0x4fcb3e
            Branch(21);
        }
        else if (Branch(22), kind != c) { // 0x4fcb44
            Branch(23);
            return false;
        }
        else {
            Branch(24);
        }
        const s32 toY = SignedWord(m + kFigY); // 0x4fcb46
        const s32 toX = SignedWord(m + kFigX);
        const u32 f = FigureAt(U(figure));
        const s32 y = SignedWord(f + kFigY); // 0x4fcb60
        const s32 x = SignedWord(f + kFigX);
        s32 dx = 0, dy = 0;
        if (x > toX) { // 0x4fcb70
            Branch(26);
            dx = x - toX;
        }
        else if (Branch(25), x >= toX) { // 0x4fcb76
            Branch(27);
        }
        else {
            Branch(28);
            dx = toX - x;
        }
        SetDword(kLastDx, U(dx)); // 0x4fcb82
        if (y > toY) {               // 0x4fcb87
            Branch(30);
            dy = y - toY;
        }
        else if (Branch(29), y >= toY) { // 0x4fcb8f
            Branch(31);
        }
        else {
            Branch(32);
            dy = toY - y;
        }
        SetDword(kLastDy, U(dy)); // 0x4fcb99
        s32 distance = dy;
        if (dx < dy) { // 0x4fcb9f
            Branch(33);
        }
        else {
            Branch(34);
            distance = dx;
        }
        if (distance >= best) { // 0x4fcba7
            Branch(35);
            return false;
        }
        Branch(36);
        best = distance; // 0x4fcbad
        return true;
    };
    for (u32 record = kMonsters;;) {
        if (S(Dword(record + kMonsterMore) + 1u) <= 0) { // 0x4fca8b
            Branch(0);
        }
        else {
            Branch(1);
            for (s32 place = 0;;) {
                const int monster =
                    core::site::Function<SelfOneFn>(kMonsterFigureAtSite)(Object(record), place); // 0x4fca95
                if (better(monster)) {
                    answer = monster; // 0x4fcba9
                }
                const u32 more = Dword(record + kMonsterMore); // 0x4fcbb5
                ++place;
                if (place < S(more + 1u)) { // 0x4fcbbb
                    Branch(37);
                    continue;
                }
                Branch(38);
                break;
            }
        }
        record += kMonsterSize;
        if (record < kMonstersEnd) { // 0x4fcbce
            Branch(39);
            continue;
        }
        Branch(40);
        return answer;
    }
}

// 0x4fca00. Marks: 0, 1 a monster (0x4fca1f); 2, 3 a god (0x4fca2e).
int __cdecl HeroFindOtherTarget(int figure, int a, int b, int c)
{
    const int monster = core::reimpl::Function<FourFn>(kHeroNearestMonsterExcept)(figure, a, b, c); // 0x4fca15
    if (monster != 0) {                                                                             // 0x4fca1f
        Branch(0);
        return monster;
    }
    Branch(1);
    const int god = core::reimpl::Function<TwoFn>(kHeroNearestGod)(figure, 0x0f); // 0x4fca24
    if (god != 0) {                                                               // 0x4fca2e
        Branch(2);
        return god;
    }
    Branch(3);
    const u32 f = FigureAt(U(figure));
    const s32 y = SignedWord(f + kFigY); // 0x4fca3b
    const s32 x = SignedWord(f + kFigX);
    return core::reimpl::Function<TwoFn>(kFigureNearestReachable28)(x, y); // 0x4fca4b
}

// 0x4fcca0. Marks: 0, 1 a monster of the two kinds (0x4fccb6).
int __cdecl HeroTargetKinds5And1(int figure)
{
    const int monster = core::reimpl::Function<FourFn>(kHeroNearestMonsterOf)(figure, 5, 1, -1); // 0x4fccac
    if (monster != 0) {                                                                          // 0x4fccb6
        Branch(0);
        return monster;
    }
    Branch(1);
    return core::reimpl::Function<FourFn>(kHeroFindOtherTarget)(figure, 5, 1, -1); // 0x4fccbf
}

using core::reimpl::Branches;
using core::reimpl::Callee;
using core::reimpl::Calls;
using core::reimpl::Cdecl;
using core::reimpl::Ours;
using core::reimpl::Region;
using core::reimpl::Replaced;
using core::reimpl::Stateful;
using core::reimpl::Twice;

namespace {

// Memory of the game: every record of a table, at the game's own address and count (core/reimpl maps them).
constexpr Region FigureField(DWORD field, DWORD size)
{
    return Region(kFigureTable.address + field, size, kFigureTable.size, kFigureTable.count);
}
// What 0x4e1b20 writes: the companies' +0x6a.
constexpr Region kArmyExperience{kArmyTable.address + 0x6a, 1, kArmyTable.size, kArmyTable.count};
constexpr Region kRouteOwners{kRouteOwnerTable.address, 2, kRouteOwnerTable.size, kRouteOwnerTable.count};
constexpr Region kDistances{kLastDy, 8};
// What 0x52f1d0 writes: the monster's first figure, and how many more there are with their list.
constexpr Region kMonsterFirst{kMonsters + 4, 4, kMonsterSize, kMonsterKinds};
constexpr Region kMonsterList{kMonsters + kMonsterMore, 0x14, kMonsterSize, kMonsterKinds};
// What 0x4ea490 writes: the god's figure and its +0x24.
constexpr Region kGodFigure{kGodRecords + 0x18, 4, kGodRecordSize, kGodKinds};
constexpr Region kGodField24{kGodRecords + 0x24, 4, kGodRecordSize, kGodKinds};
// What the route searches write (0x588920, 0x58b560): the distances with 228 dwords either side, the queue, the
// search's numbers.
constexpr DWORD kTiles = 0xcb10;
#define ZEUS_FLOOD_WRITES                                                                                              \
    {0x1079460 - 228 * 4, (kTiles + 2 * 228) * 4}, {0x10ac0a0, kTiles * 4}, {0x102d1c4, 4}, {0x102d1f4, 12},           \
        {0x10df2c0, 4}

// The record behind the figures (the number after the last one's) is the first route's.
const Region kDropWrites[] = {FigureField(kFigTarget, 2), FigureField(kFigFlags, 4),
                              {kRouteTable.address + kFigFlags, 4}};
// 0x4e1440's: the best distance (0xdbb834), the tile found, the distances.
const Region kAttackWrites[] = {FigureField(kFigToX, 4), FigureField(kFigAction, 1), FigureField(0x3a, 2),
                                FigureField(kFigTarget, 2), FigureField(kFigFlags, 4), kRouteOwners, kArmyExperience,
                                {0xdbb834, 4}, {0xf13940, 8}, kDistances};
const Region kNearestWrites[] = {kMonsterFirst, kMonsterList, kArmyExperience, kDistances};
const Region kGodWrites[] = {kGodFigure, kGodField24, kArmyExperience, kDistances, ZEUS_FLOOD_WRITES};
const Region kMonsterWrites[] = {FigureField(kFigHunter, 2), kMonsterFirst, kMonsterList, kArmyExperience, kDistances};
// The three searches' together (0x4fc790's best distance too).
const Region kOtherWrites[] = {FigureField(kFigHunter, 2), kMonsterFirst, kMonsterList, kGodFigure, kGodField24,
                               kArmyExperience, kDistances, {0xdbb834, 4}, ZEUS_FLOOD_WRITES};

#undef ZEUS_FLOOD_WRITES

const Callee kAttackCallees[] = {Twice(kFigureStatSite), Ours(kFigureFindTargetNear), Ours(kFigureLinkTarget),
                                 Ours(kFigureRouteRemove)};
const Callee kNearestCallees[] = {Twice(kMonsterFigureAtSite), Twice(kFigureStatSite)};
const Callee kGodCallees[] = {Twice(kGodFigureSite), Twice(kFigureStatSite), Ours(kRouteFloodReachesB),
                              Ours(kFigureIsPoseidon), Twice(kRouteReachesWaterSite)};
const Callee kOtherCallees[] = {Ours(kHeroNearestMonsterExcept), Ours(kHeroNearestGod),
                                Ours(kFigureNearestReachable28)};
const Callee kKindsCallees[] = {Ours(kHeroNearestMonsterOf), Ours(kHeroFindOtherTarget)};

} // namespace

const Replaced kFigureDropTargetLinks{"unlink_target", 0x4e32c0, {0x8b, 0x54, 0x24, 0x04, 0x85, 0xd2, 0x74, 0x3b},
                                      Cdecl(1), Stateful(&FigureDropTargetLinks, kDropWrites), Branches(8)};
const Replaced kFigureAttackNearTarget{"attack_near", 0x4d2260, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d},
                                       Cdecl(1), Stateful(&FigureAttackNearTarget, kAttackWrites),
                                       Calls(kAttackCallees), Branches(4)};
const Replaced kMonsterNearestFigure{"monster_near_fig", 0x4f1a60, {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                     Cdecl(1), Stateful(&MonsterNearestFigure, kNearestWrites), Calls(kNearestCallees),
                                     Branches(21)};
const Replaced kMonsterNearestTile{"monster_near_tile", 0x4f1b50, {0x83, 0xec, 0x0c, 0x53, 0x8b, 0x5c, 0x24, 0x18},
                                   Cdecl(2), Stateful(&MonsterNearestTile, kNearestWrites), Calls(kNearestCallees),
                                   Branches(21)};
const Replaced kHeroNearestGod{"hero_god", 0x4fc5f0, {0x83, 0xec, 0x08, 0x53, 0x55, 0xb9, 0xd8, 0x5d}, Cdecl(2),
                               Stateful(&HeroNearestGod, kGodWrites), Calls(kGodCallees), Branches(41)};
const Replaced kHeroNearestMonsterExcept{"hero_monster_not", 0x4fc870, {0x83, 0xec, 0x0c, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                         Cdecl(4), Stateful(&HeroNearestMonsterExcept, kMonsterWrites),
                                         Calls(kNearestCallees), Branches(43)};
const Replaced kHeroNearestMonsterOf{"hero_monster_of", 0x4fca60, {0x83, 0xec, 0x0c, 0x53, 0x55, 0x8b, 0x6c, 0x24},
                                     Cdecl(4), Stateful(&HeroNearestMonsterOf, kMonsterWrites), Calls(kNearestCallees),
                                     Branches(41)};
const Replaced kHeroFindOtherTarget{"hero_other", 0x4fca00, {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c},
                                    Cdecl(4), Stateful(&HeroFindOtherTarget, kOtherWrites), Calls(kOtherCallees),
                                    Branches(4)};
const Replaced kHeroTargetKinds5And1{"hero_target_4", 0x4fcca0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x6a, 0xff, 0x6a},
                                     Cdecl(1), Stateful(&HeroTargetKinds5And1, kOtherWrites), Calls(kKindsCallees),
                                     Branches(2)};

} // namespace zeus::reimpl
