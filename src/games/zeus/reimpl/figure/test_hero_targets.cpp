// Offline test of games/zeus/reimpl/figure/hero_targets (0x4e32c0, 0x4d2260, 0x4f1a60, 0x4f1b50, 0x4fc5f0, 0x4fc870,
// 0x4fca60, 0x4fca00, 0x4fcca0), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's
// address range with fake callees (no game, no DLL). The test places its data at addresses it writes as literals, not
// the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: all of eax (0x4e32c0 and 0x4d2260 leave the
// caller's on some paths), the memory (all of the copy with the tables moved and in every tenth case, else the pages the
// case can touch), the callees' calls in order with what the function had written by then, only declared bytes written, every branch mark reached; some of the states also with the tables at another
// place and grown (test_moved_tables.h). This checks our code against our reading of the original; that it is the same
// as the original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure/hero_targets.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitMonsterFn = 0x52f1d0, kLitGodFn = 0x4ea490, kLitFindFn = 0x4e1410, kLitLinkFn = 0x4e3280;
constexpr u32 kLitRemoveFn = 0x4d8990, kLitLandFn = 0x588920, kLitSeaGodFn = 0x4f1720, kLitWaterFn = 0x58b560;
constexpr u32 kLitExceptFn = 0x4fc870, kLitGodsFn = 0x4fc5f0, kLitPersonFn = 0x4fc790;
constexpr u32 kLitOfFn = 0x4fca60, kLitOtherFn = 0x4fca00;
constexpr u32 kLitMonsters = 0xfe43f0, kLitGods = 0xef5dd8, kLitDx = 0xf1395c, kLitDy = 0xf13958;
constexpr u32 kFindAnswer = 0x174; // in a figure's record: what the fake of 0x4e1410 answers for it

enum Fn { kUnlink, kAttack, kNearFigure, kNearTile, kGod, kExcept, kOf, kOther, kKinds };

// --- the fakes

// What a search has done by now: who is after the figure, and the two distances. Then the harness's own.
int __cdecl FakeStatSeen(int figure, int item)
{
    Record(kLitDx, FigureNow<u16>(static_cast<u32>(figure), 0x120), Rd<u32>(kLitDx), Rd<u32>(kLitDy));
    return FakeStat(figure, item);
}

// The two that say which figure a monster or a god is answer a living one or 0, as the original's do.
bool g_answersDead = false; // (but for the cases that see a dead one skipped)
int Living(u32 n)
{
    return n != 0 && (g_answersDead || FigureNow<u8>(n, 0x0e) == 1) ? static_cast<int>(n) : 0;
}
constexpr int kNever = -1, kByHash = -2;
int g_shorter = kNever; // at which place the monster's list loses its last one
int __thiscall FakeMonster(void *self, int place)
{
    const u32 m = Where(self);
    s32 more = std::clamp(Rd<s32>(m + 0x0c), 0, 4);
    Record(kLitMonsterFn, m, static_cast<u32>(place), static_cast<u32>(more), Rd<u32>(kLitDx), Rd<u32>(kLitDy));
    if (more > 0 && (g_shorter == kByHash ? Hash(m, static_cast<u32>(place)) % 5 == 0 : g_shorter == place)) {
        --more;
        Wr<u32>(m + 0x10 + 4 * static_cast<u32>(more), 0);
    }
    Wr<s32>(m + 0x0c, more);
    if (place == 0) {
        Wr<u32>(m + 4, static_cast<u32>(Living(Rd<u32>(m + 4))));
        return Rd<s32>(m + 4);
    }
    return place <= more ? Living(Rd<u32>(m + 0x0c + 4 * static_cast<u32>(place))) : 0;
}
int __thiscall FakeGod(void *self)
{
    const u32 g = Where(self);
    Record(kLitGodFn, g, Rd<u32>(kLitDx), Rd<u32>(kLitDy));
    const int n = Living(Rd<u32>(g + 0x18));
    if (n == 0) {
        Wr<u32>(g + 0x18, 0);
        Wr<u32>(g + 0x24, 0xffffffffu);
    }
    return n;
}

// The two route searches: what the test says, or by the tiles; one that is not 0 may have 0 in al.
int g_land = kByHash, g_water = kByHash;
int Way(int says, u32 who, int x1, int y1, int x2, int y2)
{
    Record(who, 0, static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    const u32 h = Hash(who + static_cast<u32>(x2), static_cast<u32>(y2));
    return says != kByHash ? says : h % 2 == 0 ? 0 : static_cast<int>((h & 0xffffff00u) | 0x100u);
}
int __cdecl FakeLand(int x1, int y1, int x2, int y2)
{
    return Way(g_land, kLitLandFn, x1, y1, x2, y2);
}
int __cdecl FakeWater(int x1, int y1, int x2, int y2)
{
    return Way(g_water, kLitWaterFn, x1, y1, x2, y2);
}
int __cdecl FakeSeaGod(int figure) // only al is the answer
{
    const u32 f = static_cast<u32>(figure);
    Record(kLitSeaGodFn, 0, f);
    const bool yes = FigureNow<u8>(f, 0x0a) == 0x43 && FigureNow<u8>(f, 0x0b) == 1;
    return static_cast<int>(AlIn(Hash(f, 3), yes ? 1 : 0));
}

int __cdecl FakeFind(int figure, int range)
{
    Record(kLitFindFn, 0, static_cast<u32>(figure), static_cast<u32>(range));
    return static_cast<int>(FigureNow<u32>(static_cast<u32>(figure), kFindAnswer));
}
// These two are called with the figure as it is by then: where it goes, its action, its target.
void RecordFigure(u32 who, u32 f, int second)
{
    Record(who, FigureNow<u32>(f, 0x24), f, static_cast<u32>(second), FigureNow<u8>(f, 0x38), FigureNow<u16>(f, 0x82));
}
int __cdecl FakeLink(int figure, int target)
{
    const u32 f = static_cast<u32>(figure), t = static_cast<u32>(target);
    RecordFigure(kLitLinkFn, f, target);
    if (figure > 0) {
        FigureNow<u16>(f, 0x82) = static_cast<u16>(target);
        if (target != 0) {
            FigureNow<u32>(t, 0x10c) = FigureNow<u32>(t, 0x10c) | 2u;
        }
    }
    return static_cast<int>(Hash(f, t));
}
int __cdecl FakeRemove(int figure, int second)
{
    const u32 f = static_cast<u32>(figure);
    RecordFigure(kLitRemoveFn, f, second);
    const s32 route = static_cast<s16>(FigureNow<u16>(f, 0x3a));
    if (route > 0 && Now<u16>(kLitOwners, static_cast<u32>(route) * 2) == figure) {
        Now<u16>(kLitOwners, static_cast<u32>(route) * 2) = 0;
    }
    FigureNow<u16>(f, 0x3a) = 0;
    return static_cast<int>(Hash(f, 0x3a));
}

// The searches as the last two functions call them: what the test says.
int g_exceptSays = 0, g_godsSay = 0, g_personSays = 0, g_ofSays = 0, g_otherSays = 0;
int __cdecl FakeExcept(int figure, int a, int b, int c)
{
    Record(kLitExceptFn, 0, static_cast<u32>(figure), static_cast<u32>(a), static_cast<u32>(b), static_cast<u32>(c));
    return g_exceptSays;
}
int __cdecl FakeGods(int figure, int farthest)
{
    Record(kLitGodsFn, 0, static_cast<u32>(figure), static_cast<u32>(farthest));
    return g_godsSay;
}
int __cdecl FakePerson(int x, int y)
{
    Record(kLitPersonFn, 0, static_cast<u32>(x), static_cast<u32>(y));
    return g_personSays;
}
int __cdecl FakeOf(int figure, int a, int b, int c)
{
    Record(kLitOfFn, 0, static_cast<u32>(figure), static_cast<u32>(a), static_cast<u32>(b), static_cast<u32>(c));
    return g_ofSays;
}
int __cdecl FakeOther(int figure, int a, int b, int c)
{
    Record(kLitOtherFn, 0, static_cast<u32>(figure), static_cast<u32>(a), static_cast<u32>(b), static_cast<u32>(c));
    return g_otherSays;
}

// --- the models, from what the disassembly means

// An address of the game's as this process has it: in the copy, or with the tables moved in the second one.
u32 InProcess(u32 address, bool moved)
{
    return static_cast<u32>(reinterpret_cast<std::uintptr_t>(moved ? g_second : g_memory)) + (address - kLow);
}
s32 Coordinate(int figure, u32 field)
{
    return Rd<s16>(Figure(static_cast<u32>(figure), field));
}
// Compared with their signs, taken from each other as sub does, which wraps.
s32 Apart(s32 p, s32 q)
{
    const u32 a = static_cast<u32>(std::max(p, q)), b = static_cast<u32>(std::min(p, q));
    return static_cast<s32>(a - b);
}
s32 Measure(s32 x, s32 y, int to)
{
    const s32 dx = Apart(x, Coordinate(to, 0x14)), dy = Apart(y, Coordinate(to, 0x16));
    Wr<s32>(kLitDx, dx);
    Wr<s32>(kLitDy, dy);
    return std::max(dx, dy);
}

int ModelUnlink(u32 eax, int figure, bool moved)
{
    if (figure == 0) {
        return static_cast<int>(eax);
    }
    const u32 at = Figure(static_cast<u32>(figure), 0x10c), flags = Rd<u32>(at);
    if ((flags >> 1) % 2 == 0) {
        return static_cast<int>(flags);
    }
    Wr<u32>(at, flags - 2);
    for (u32 n = g_figures - 1; n >= 1; --n) {
        if (Rd<s16>(Figure(n, 0x82)) == figure) {
            Wr<u16>(Figure(n, 0x82), 0);
        }
    }
    return static_cast<int>(InProcess(Figure(g_figures, 0x82), moved));
}
int ModelAttack(u32 eax, int figure)
{
    const u32 f = static_cast<u32>(figure);
    if (Rd<u16>(Figure(f, 0x82)) != 0) {
        return static_cast<int>(eax);
    }
    const int target = FakeFind(figure, FakeStatSeen(figure, 6));
    if (target == 0) {
        return 0;
    }
    FakeLink(figure, target);
    Wr<u32>(Figure(f, 0x24), Rd<u32>(Figure(static_cast<u32>(target), 0x14))); // both words
    Wr<u8>(Figure(f, 0x38), 0x16);
    return FakeRemove(figure, 1);
}
bool There(int n) // alive, and not on its way out
{
    return n != 0 && Rd<u8>(Figure(static_cast<u32>(n), 0x0e)) == 1 && Rd<u8>(Figure(static_cast<u32>(n), 0x38)) != 4;
}
int ModelNear(s32 x, s32 y)
{
    int found = 0;
    s32 best = 9999;
    for (u32 kind = 0; kind < 18; ++kind) {
        const int n = FakeMonster(Self(kLitMonsters + kind * 32), 0);
        if (There(n) && FakeStatSeen(n, 0) == 8) {
            const s32 d = Measure(x, y, n);
            found = d < best ? n : found;
            best = std::min(best, d);
        }
    }
    return found;
}
bool Reaches(int hero, int god)
{
    const s32 x = Coordinate(god, 0x14), y = Coordinate(god, 0x16);
    if (FakeLand(Coordinate(hero, 0x14), Coordinate(hero, 0x16), x, y) != 0) {
        return true;
    }
    return (FakeSeaGod(god) & 0xff) != 0 && FakeWater(x, y, Coordinate(god, 0x24), Coordinate(god, 0x26)) != 0;
}
int ModelGod(int figure, int farthest)
{
    int found = 0;
    s32 best = 0;
    for (u32 at = kLitGods; at < 0xef60b0; at += 52) {
        const int n = Rd<u8>(at) == 1 ? FakeGod(Self(at)) : 0;
        if (!There(n) || Rd<u8>(Figure(static_cast<u32>(n), 0x65)) != 0) {
            continue;
        }
        const u8 action = Rd<u8>(Figure(static_cast<u32>(n), 0x38));
        if (action == 0x0b || action == 0x3d || action == 0x49 || FakeStatSeen(n, 0) != 10 || !Reaches(figure, n)) {
            continue;
        }
        const s32 d = Measure(Coordinate(figure, 0x14), Coordinate(figure, 0x16), n);
        if (d <= farthest && (found == 0 || d < best)) {
            found = n;
            best = d;
        }
    }
    return found;
}
// A monster another figure is after: true when that one is still a hero with this target, else it is let go.
bool Taken(int monster, int figure)
{
    const u32 at = Figure(static_cast<u32>(monster), 0x120);
    const s32 hunter = Rd<s16>(at);
    if (hunter == 0 || hunter == figure) {
        return false;
    }
    if (Rd<u8>(Figure(static_cast<u32>(hunter), 0x0a)) == 0x45 && Coordinate(hunter, 0x82) == monster) {
        return true;
    }
    Wr<u16>(at, 0);
    return false;
}
int ModelMonster(int figure, std::array<int, 3> kinds, bool wanted)
{
    int found = 0;
    s32 best = 9999;
    for (u32 record = kLitMonsters; record < 0xfe4630; record += 32) {
        for (s32 i = 0; i < static_cast<s32>(Rd<u32>(record + 0x0c) + 1u); ++i) { // read again for each
            const int n = FakeMonster(Self(record), i);
            if (!There(n) || Rd<u8>(Figure(static_cast<u32>(n), 0x65)) != 0 || Taken(n, figure)) {
                continue;
            }
            const int kind = Rd<u8>(Figure(static_cast<u32>(n), 0x0b));
            const bool one = std::find(kinds.begin(), kinds.end(), kind) != kinds.end();
            if ((one && !wanted) || FakeStatSeen(n, 0) != 8 || one != wanted) {
                continue;
            }
            const s32 d = Measure(Coordinate(figure, 0x14), Coordinate(figure, 0x16), n);
            if (d < best && (wanted || d < 16)) {
                found = n;
                best = d;
            }
        }
    }
    return found;
}
int ModelOther(int figure, int a, int b, int c)
{
    int n = FakeExcept(figure, a, b, c);
    n = n != 0 ? n : FakeGods(figure, 15);
    return n != 0 ? n : FakePerson(Coordinate(figure, 0x14), Coordinate(figure, 0x16));
}
int ModelKinds(int figure)
{
    const int n = FakeOf(figure, 5, 1, -1);
    return n != 0 ? n : FakeOther(figure, 5, 1, -1);
}

// --- a case

struct Args {
    int a, b = 0, c = 0, d = 0;
};

void Case(Fn f, Args v, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    std::function<int()> ours;
    std::function<int(u32)> model;
    std::vector<ri::Region> buffers;
    // The registration names the records the game has; those of a grown table are the same fields of the further ones.
    const auto further = [&buffers](u32 field, u32 size) {
        if (g_figures > 2000) {
            buffers.push_back({Figure(2000, field), size, 0x184, g_figures - 2000});
        }
    };
    switch (f) {
    case kUnlink:
        further(0x82, 2);
        further(0x10c, 4);
        if (g_figures > 2000) { // the number after the last one's
            buffers.push_back({Figure(g_figures, 0x10c), 4});
        }
        ours = [v] { return zr::FigureDropTargetLinks(v.a); };
        model = [v, moved](u32 eax) { return ModelUnlink(eax, v.a, moved); };
        break;
    case kAttack:
        further(0x24, 4);
        further(0x38, 1);
        further(0x3a, 2);
        further(0x82, 2);
        further(0x10c, 4);
        ours = [v] { return zr::FigureAttackNearTarget(v.a); };
        model = [v](u32 eax) { return ModelAttack(eax, v.a); };
        break;
    case kNearFigure:
        ours = [v] { return zr::MonsterNearestFigure(v.a); };
        model = [v](u32) { return ModelNear(Coordinate(v.a, 0x14), Coordinate(v.a, 0x16)); };
        break;
    case kNearTile:
        ours = [v] { return zr::MonsterNearestTile(v.a, v.b); };
        model = [v](u32) { return ModelNear(v.a, v.b); };
        break;
    case kGod:
        ours = [v] { return zr::HeroNearestGod(v.a, v.b); };
        model = [v](u32) { return ModelGod(v.a, v.b); };
        break;
    case kExcept:
        further(0x120, 2);
        ours = [v] { return zr::HeroNearestMonsterExcept(v.a, v.b, v.c, v.d); };
        model = [v](u32) { return ModelMonster(v.a, {v.b, v.c, v.d}, false); };
        break;
    case kOf:
        further(0x120, 2);
        ours = [v] { return zr::HeroNearestMonsterOf(v.a, v.b, v.c, v.d); };
        model = [v](u32) { return ModelMonster(v.a, {v.b, v.c, v.d}, true); };
        break;
    case kOther:
        ours = [v] { return zr::HeroFindOtherTarget(v.a, v.b, v.c, v.d); };
        model = [v](u32) { return ModelOther(v.a, v.b, v.c, v.d); };
        break;
    case kKinds:
        ours = [v] { return zr::HeroTargetKinds5And1(v.a); };
        model = [v](u32) { return ModelKinds(v.a); };
        break;
    }
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want, buffers);
}

// --- the random states

std::vector<u32> g_pool; // the figures in use
int FromPool()
{
    return static_cast<int>(g_pool[static_cast<std::size_t>(Rnd(0, static_cast<int>(g_pool.size()) - 1))]);
}
int Place()
{
    return OneIn(12) ? Pick({-32768, 32767, -1, 0, 9999, 10098, 10099, 10100}) : Rnd(88, 118);
}

void RandomFigures()
{
    g_pool.clear();
    for (u32 n = 1; n <= 28; ++n) {
        g_pool.push_back(n);
    }
    for (u32 n = 1994; n < 2000; ++n) {
        g_pool.push_back(n);
    }
    if (g_figures > 2000) {
        g_pool.insert(g_pool.end(), {2000, 2001, 2250, 2400, 2498, 2499});
    }
    for (const u32 n : g_pool) {
        const u32 f = Figure(n, 0);
        const bool god = OneIn(3);
        Fill(f, kLitFigureSize);
        Wr<u8>(f + 0x0a, static_cast<u8>(god ? 0x43 : Pick({0x44, 0x44, 0x44, 0x45})));
        Wr<u8>(f + 0x0b, static_cast<u8>(Pick({1, 1, 2, 5, 5, 7, 0x81, 0xff})));
        Wr<u8>(f + 0x0e, static_cast<u8>(OneIn(10) ? Pick({0, 2, 3, 0x81}) : 1));
        Wr<s16>(f + 0x14, static_cast<s16>(Place()));
        Wr<s16>(f + 0x16, static_cast<s16>(Place()));
        Wr<u8>(f + 0x38, static_cast<u8>(OneIn(4) ? Pick({4, 0x3d, 0x49, 0x0b}) : Pick({0, 1, 5, 0x84, 0x3c})));
        Wr<s16>(f + 0x3a, static_cast<s16>(OneIn(2) ? Pick({0, -1, 999}) : Rnd(1, 999)));
        Wr<s16>(f + 0x60, static_cast<s16>(Rnd(0, 99)));
        Wr<u8>(f + 0x65, static_cast<u8>(OneIn(8) ? Pick({1, 0x80, 0xff}) : 0));
        Wr<s16>(f + 0x82, static_cast<s16>(OneIn(2) ? 0 : FromPool()));
        Wr<s16>(f + 0x120, static_cast<s16>(OneIn(2) ? 0 : FromPool()));
        Wr<s32>(f + kStatAnswer, OneIn(6) ? Pick({0, 7, 9, 11, 0x108, 0x10a, 0x10008, -8}) : god ? 10 : 8);
        Wr<s32>(f + kFindAnswer, OneIn(4) ? 0 : FromPool());
    }
    // Monsters with a hero after them, some of whom have another target or are not heroes.
    for (const u32 n : g_pool) {
        if (OneIn(4)) {
            const u32 hunter = static_cast<u32>(FromPool());
            Wr<s16>(Figure(n, 0x120), static_cast<s16>(hunter));
            Wr<u8>(Figure(hunter, 0x0a), static_cast<u8>(OneIn(6) ? 0x44 : 0x45));
            Wr<s16>(Figure(hunter, 0x82), static_cast<s16>(OneIn(6) ? FromPool() : static_cast<int>(n)));
        }
    }
    for (u32 n = 0; n < 100; ++n) {
        Wr<u8>(Army(n, 0x69), static_cast<u8>(Pick({0, 0, 1})));
        Wr<u8>(Army(n, 0x6a), static_cast<u8>(Pick({0, 10, 11, 0xff})));
    }
}

void RandomWorld()
{
    g_salt = static_cast<u32>(g_rng());
    RandomFigures();
    for (u32 kind = 0; kind < 18; ++kind) {
        const u32 m = kLitMonsters + kind * 32;
        Fill(m, 32);
        Wr<u32>(m, kind);
        Wr<s32>(m + 4, OneIn(5) ? 0 : FromPool());
        Wr<s32>(m + 0x0c, OneIn(8) ? Pick({-1, -2, static_cast<int>(0x80000000u), 5, 100, 0x7fffffff})
                                   : Pick({0, 0, 1, 2, 3, 4}));
        for (u32 at = 0x10; at < 0x20; at += 4) {
            Wr<s32>(m + at, OneIn(6) ? 0 : FromPool());
        }
    }
    for (u32 god = 0; god < 14; ++god) {
        const u32 g = kLitGods + god * 52;
        Fill(g, 52);
        Wr<u8>(g, static_cast<u8>(OneIn(5) ? Pick({0, 2, 0x81}) : 1));
        int n = FromPool();
        for (int again = 0; again < 3 && Rd<s32>(Figure(static_cast<u32>(n), kStatAnswer)) != 10; ++again) {
            n = FromPool();
        }
        Wr<s32>(g + 0x18, OneIn(8) ? 0 : n);
    }
    Wr<u32>(kLitDx, static_cast<u32>(g_rng()));
    Wr<u32>(kLitDy, static_cast<u32>(g_rng()));
}

void RandomUnlink(bool moved)
{
    const int count = static_cast<int>(g_figures);
    const int figure = Pick({0, 1, 1999, count - 1, count, count, Rnd(1, count - 1)});
    const u32 flags = static_cast<u32>(g_rng());
    Wr<u32>(Figure(static_cast<u32>(figure), 0x10c), OneIn(4) ? flags & ~2u : flags | 2u);
    for (int i = 0; i < 12; ++i) {
        const int n = Pick({0, 1, count - 1, count, Rnd(1, count - 1), Rnd(1, count - 1), Rnd(1, count - 1)});
        Wr<s16>(Figure(static_cast<u32>(n), 0x82),
                static_cast<s16>(OneIn(4) ? Pick({-1, figure + 1, figure ^ 0x100, Rnd(0, count)}) : figure));
    }
    Case(kUnlink, {figure}, nullptr, nullptr, moved);
}

// One of the functions about a figure of the present state.
void RandomSearch(Fn f, bool moved)
{
    const int figure = FromPool();
    const u32 at = Figure(static_cast<u32>(figure), 0);
    if (OneIn(3)) {
        Wr<s16>(at + 0x14, 100);
        Wr<s16>(at + 0x16, 100);
    }
    for (int i = 0; i < 3; ++i) {
        Wr<s16>(Figure(static_cast<u32>(FromPool()), 0x120), static_cast<s16>(figure));
    }
    const auto kind = [] { return Pick({5, 1, 2, 7, 0x81, 0xff, -1, 0x105, 0}); };
    const auto whole = [] { // a dword
        const int edge = Pick({0x7fffffff, static_cast<int>(0x80000000u), -1, 0, 10098, 10099, 0x10064});
        return OneIn(6) ? edge : Rnd(88, 118);
    };
    Args v{figure};
    switch (f) {
    case kNearTile:
        v = {whole(), whole()};
        break;
    case kGod:
        v.b = Pick({15, 15, 15, 5, 0, -1, 9999, 40000, 70000});
        break;
    case kExcept:
    case kOf:
    case kOther:
        v = {figure, kind(), kind(), kind()};
        break;
    default:
        break;
    }
    for (int *const says : {&g_exceptSays, &g_godsSay, &g_personSays, &g_ofSays, &g_otherSays}) {
        *says = Pick({0, 0, 7, 0x10000, -1});
    }
    Case(f, v, nullptr, nullptr, moved);
}

void RandomCases()
{
    g_shorter = kByHash;
    g_land = g_water = kByHash;
    const struct {
        Fn f;
        int times;
    } rounds[] = {{kUnlink, 400}, {kAttack, 300}, {kNearFigure, 500}, {kNearTile, 500}, {kGod, 900},
                  {kExcept, 900}, {kOf, 900},     {kOther, 150},      {kKinds, 100}};
    for (const auto &[f, times] : rounds) {
        for (int e = 0; e < times; ++e) {
            const bool moved = e % 25 == 0;
            g_figures = e % 50 == 0 ? 2500 : 2000;
            // What the case can touch: the armies and all the figures, or only the pages of those in use; the gods and
            // the routes' owners, the distances, the monsters. With the tables moved, all of the copy.
            const bool all = f == kUnlink || g_figures > 2000;
            g_parts = {{0xdb7000, all ? 0xef4000 : 0xdc1000}, {0xe7a000, 0xe7c000}, {0xef4000, 0xef7000},
                       {0xf13000, 0xf14000}, {0xfe4000, 0xfe5000}};
            if (moved) {
                g_parts.clear();
            }
            if (f != kUnlink || e % 50 < 2) {
                RandomWorld();
            }
            if (f == kUnlink) {
                RandomUnlink(moved);
            }
            else {
                RandomSearch(f, moved);
            }
        }
    }
    g_figures = 2000;
    g_shorter = kNever;
}

// --- the hand-written cases

void ClearAll()
{
    std::memset(Mem(kLitArmies), 0, 0xef7000 - kLitArmies);
    std::memset(Mem(0xfe4000), 0, 0x1000);
    Wr<u32>(kLitDx, 77);
    Wr<u32>(kLitDy, 78);
    g_salt = 0;
}
bool Distances(u32 dx, u32 dy)
{
    return Rd<u32>(kLitDx) == dx && Rd<u32>(kLitDy) == dy;
}
long CallsOf(u32 who) // in the last call of ours
{
    const auto same = [who](const Made &m) { return m.who == who; };
    return static_cast<long>(std::count_if(g_made.begin(), g_made.end(), same));
}
void Put(u32 n, u8 type, u8 kind, int x, int y, int stat)
{
    Wr<u8>(Figure(n, 0x0a), type);
    Wr<u8>(Figure(n, 0x0b), kind);
    Wr<u8>(Figure(n, 0x0e), 1);
    Wr<s16>(Figure(n, 0x14), static_cast<s16>(x));
    Wr<s16>(Figure(n, 0x16), static_cast<s16>(y));
    Wr<s32>(Figure(n, kStatAnswer), stat);
}
void PutMonster(u32 record, u32 first, std::initializer_list<u32> more = {})
{
    const u32 m = kLitMonsters + record * 32;
    Wr<u32>(m + 4, first);
    Wr<u32>(m + 0x0c, static_cast<u32>(more.size()));
    u32 at = m + 0x10;
    for (const u32 n : more) {
        Wr<u32>(at, n);
        at += 4;
    }
}
void PutGod(u32 record, u32 n)
{
    Wr<u8>(kLitGods + record * 52, 1);
    Wr<u32>(kLitGods + record * 52 + 0x18, n);
}
const u32 kNone = 0;

void UnlinkCases()
{
    ClearAll();
    Case(kUnlink, {0}, "unlink_target: the figure 0, the caller's eax");
    Wr<u32>(Figure(8, 0x10c), 0xfffffffd);
    Wr<s16>(Figure(9, 0x82), 8);
    const u32 unmarked = 0xfffffffd;
    Case(kUnlink, {8}, "unlink_target: nobody's target, its flags", &unmarked);
    Check(Rd<s16>(Figure(9, 0x82)) == 8, "unlink_target: the figure 9 keeps it");
    Wr<u32>(Figure(8, 0x10c), 0xffffffff);
    for (const u32 n : {0u, 1u, 9u, 1999u, 2000u}) {
        Wr<s16>(Figure(n, 0x82), 8);
    }
    Wr<s16>(Figure(10, 0x82), 0x0108);
    const u32 end = InProcess(0xe7af4a, false), movedEnd = InProcess(0xe7af4a, true);
    Case(kUnlink, {8}, "unlink_target: the target of 1, 9 and 1999, the address after the last", &end);
    Check(Rd<u32>(Figure(8, 0x10c)) == 0xfffffffd && Rd<s16>(Figure(1, 0x82)) == 0 && Rd<s16>(Figure(9, 0x82)) == 0 &&
              Rd<s16>(Figure(1999, 0x82)) == 0,
          "unlink_target: the mark and the three gone");
    Check(Rd<s16>(Figure(0, 0x82)) == 8 && Rd<s16>(Figure(2000, 0x82)) == 8 && Rd<s16>(Figure(10, 0x82)) == 0x0108,
          "unlink_target: the records 0 and 2000 and the target 0x108 kept");

    // The number after the last one's: its record is the first route's.
    for (const bool moved : {false, true}) {
        ClearAll();
        Wr<u32>(0xe7afd4, 0x12345602);
        Wr<s16>(Figure(1999, 0x82), 2000);
        Wr<s16>(Figure(1, 0x82), 1999);
        Case(kUnlink, {2000}, moved ? "unlink_target: 2000, the tables moved" : "unlink_target: 2000",
             moved ? &movedEnd : &end, moved);
        Check(Rd<u32>(0xe7afd4) == 0x12345600 && Rd<s16>(Figure(1999, 0x82)) == 0 && Rd<s16>(Figure(1, 0x82)) == 1999,
              "unlink_target: the mark in the first route's record and the figure 1999's target gone");
    }
    ClearAll();
    g_figures = 2500;
    Wr<u32>(0xeaa5a4, 0xff000002);
    for (const u32 n : {1u, 2000u, 2499u, 2500u}) {
        Wr<s16>(Figure(n, 0x82), 2500);
    }
    const u32 grownEnd = InProcess(0xeaa51a, true);
    Case(kUnlink, {2500}, "unlink_target: 2500, the number after a larger table's last", &grownEnd, true);
    Check(Rd<u32>(0xeaa5a4) == 0xff000000 && Rd<s16>(Figure(1, 0x82)) == 0 && Rd<s16>(Figure(2000, 0x82)) == 0 &&
              Rd<s16>(Figure(2499, 0x82)) == 0 && Rd<s16>(Figure(2500, 0x82)) == 2500,
          "unlink_target: up to the figure 2499");
    Wr<u32>(Figure(2000, 0x10c), 2);
    Wr<s16>(Figure(2400, 0x82), 2000);
    Case(kUnlink, {2000}, "unlink_target: 2000, a figure like any other there", &grownEnd, true);
    Check(Rd<u32>(Figure(2000, 0x10c)) == 0 && Rd<s16>(Figure(2400, 0x82)) == 0,
          "unlink_target: its mark and the figure 2400's target gone");
    g_figures = 2000;
}

void AttackCases()
{
    ClearAll();
    Put(3, 0x0b, 0, 100, 100, 12);
    Wr<u16>(Figure(3, 0x82), 0x8000);
    Case(kAttack, {3}, "attack_near: it has a target, the caller's eax");
    Check(g_made.empty(), "attack_near: nothing called");
    Wr<u16>(Figure(3, 0x82), 0);
    Case(kAttack, {3}, "attack_near: none near", &kNone);
    Check(g_made.size() == 3 && g_made[1] == Made{0x4e1b20, 0, {3, 6}} && g_made[2] == Made{0x4e1410, 0, {3, 12}} &&
              Rd<u8>(Figure(3, 0x38)) == 0,
          "attack_near: item 6 of its statistics is the range");
    const u32 answer = Hash(3, 0x3a);
    for (const u32 target : {1999u, 2400u}) {
        const bool grown = target > 2000;
        g_figures = grown ? 2500 : 2000;
        Put(target, 0x44, 0, 50, -2, 0);
        Wr<u32>(Figure(3, kFindAnswer), target);
        Wr<u16>(Figure(3, 0x82), 0);
        Wr<s16>(Figure(3, 0x3a), 5);
        Wr<u16>(Owner(5), 3);
        Case(kAttack, {3}, grown ? "attack_near: the figure 2400 of a larger table" : "attack_near: the figure 1999",
             &answer, grown);
        Check(Rd<s16>(Figure(3, 0x24)) == 50 && Rd<s16>(Figure(3, 0x26)) == -2 && Rd<u8>(Figure(3, 0x38)) == 0x16 &&
                  Rd<u16>(Figure(3, 0x82)) == target && Rd<u32>(Figure(target, 0x10c)) == 2 && Rd<u16>(Owner(5)) == 0,
              "attack_near: it goes to 50, -2 with the action 0x16 and without its route");
    }
    g_figures = 2000;
}

void NearCases()
{
    const struct {
        Fn f;
        Args v;
        const char *name;
    } both[] = {{kNearFigure, {3}, "monster_near_fig"}, {kNearTile, {100, 100}, "monster_near_tile"}};
    for (const auto &[f, v, name] : both) {
        const auto run = [&](const char *what, const u32 *want, bool moved = false) {
            Case(f, v, (std::string(name) + ": " + what).c_str(), want, moved);
        };
        const u32 ten = 10, twelve = 12, late = 2400;
        ClearAll();
        Put(3, 0x45, 0, 100, 100, 0);
        Put(10, 0x44, 0, 103, 98, 8);
        Put(11, 0x44, 5, 97, 100, 8);
        PutMonster(0, 10, {12});
        PutMonster(5, 11);
        Put(12, 0x44, 17, 100, 102, 8);
        run("two 3 tiles away, the first", &ten);
        Check(Distances(3, 0) && CallsOf(kLitMonsterFn) == 18 && g_made[0] == Made{0x52f1d0, 0xfe43f0, {0, 1, 77, 78}},
              "the distances are the last one's; one call for each kind, with the place 0");
        PutMonster(17, 12);
        run("the last kind's, 2 tiles away", &twelve);
        Check(Distances(0, 2), "0 and 2");
        PutMonster(17, 0);
        Wr<u32>(kLitDx, 77);
        Wr<u32>(kLitDy, 78);
        Wr<u8>(Figure(10, 0x38), 4);
        Wr<s32>(Figure(11, kStatAnswer), 0x108);
        run("one with the action 4, one not to be fought", &kNone);
        Check(Distances(77, 78) && CallsOf(0x4e1b20) == 1, "no distance written; only the second asked about");
        Wr<u8>(Figure(10, 0x38), 5);
        Wr<s16>(Figure(10, 0x14), 10099);
        run("9999 tiles away", &kNone);
        Check(Distances(9999, 2), "9999 written all the same");
        Wr<s16>(Figure(10, 0x14), 10098);
        run("9998 tiles away", &ten);
        // Not what the original's callee ever answers.
        g_answersDead = true;
        Wr<u8>(Figure(10, 0x0e), 2);
        Wr<u8>(Figure(11, 0x0e), 0);
        run("a figure that is not alive", &kNone);
        Check(CallsOf(0x4e1b20) == 0, "not asked about");
        g_answersDead = false;
        g_figures = 2500;
        Put(2400, 0x44, 0, 100, 101, 8);
        PutMonster(16, 2400);
        run("the figure 2400 of a larger table", &late, true);
        g_figures = 2000;
    }
    // Whole dwords: 0x7fffffff less -1 wraps to the least number there is, nearer than anything.
    ClearAll();
    Put(10, 0x44, 0, -1, 100, 8);
    Put(11, 0x44, 0, 100, 100, 8);
    PutMonster(3, 10);
    PutMonster(4, 11);
    const u32 ten = 10, none = 0;
    Case(kNearTile, {0x7fffffff, static_cast<int>(0x80000064u)}, "monster_near_tile: both differences below 0", &ten);
    PutMonster(4, 0);
    Case(kNearTile, {0x7fffffff, 100}, "monster_near_tile: the 0 of the other side counts", &ten);
    Check(Distances(0x80000000, 0), "monster_near_tile: 0x80000000 and 0");
    Case(kNearTile, {0x10000 - 1, 100}, "monster_near_tile: 0xffff is not -1", &none);
}

void GodCases()
{
    const u32 first = 20, second = 21, late = 2400;
    ClearAll();
    g_land = 0x100;
    g_water = 0;
    Put(3, 0x45, 0, 100, 100, 0);
    Put(20, 0x43, 0, 110, 100, 10);
    Put(21, 0x43, 0, 100, 91, 10);
    PutGod(0, 20);
    PutGod(13, 21);
    Case(kGod, {3, 15}, "hero_god: the last god, 9 tiles away", &second);
    Check(Distances(0, 9) && CallsOf(0x4ea490) == 2 && CallsOf(0x4f1720) == 0, "hero_god: 0 and 9; two gods are there");
    Wr<s16>(Figure(21, 0x16), 90);
    Case(kGod, {3, 10}, "hero_god: two 10 tiles away, the first", &first);
    Case(kGod, {3, 9}, "hero_god: none within 9", &kNone);
    Check(Distances(0, 10), "hero_god: the distances of one too far");
    Wr<u8>(kLitGods + 13 * 52, 2);
    Wr<s16>(Figure(20, 0x14), 20100);
    Case(kGod, {3, 20000}, "hero_god: 20000 tiles away", &first);
    Case(kGod, {3, 19999}, "hero_god: not within 19999", &kNone);
    Check(CallsOf(0x4ea490) == 1, "hero_god: a god whose first byte is 2 is not in the game");
    Wr<s16>(Figure(20, 0x14), 110);
    for (const int action : {4, 0x3d, 0x49, 0x0b}) {
        Wr<u8>(Figure(20, 0x38), static_cast<u8>(action));
        Case(kGod, {3, 15}, "hero_god: an action that rules him out", &kNone);
        Check(CallsOf(0x4e1b20) == 0, "hero_god: not asked about");
    }
    Wr<u8>(Figure(20, 0x38), 0);
    Wr<u8>(Figure(20, 0x65), 0x80);
    Case(kGod, {3, 15}, "hero_god: +0x65 set", &kNone);
    Wr<u8>(Figure(20, 0x65), 0);
    Wr<s32>(Figure(20, kStatAnswer), 8);
    Case(kGod, {3, 15}, "hero_god: not one to fight", &kNone);
    Check(CallsOf(0x588920) == 0, "hero_god: no way looked for");
    Wr<s32>(Figure(20, kStatAnswer), 10);
    // No way by land.
    g_land = 0;
    g_water = 0x100;
    Wr<s16>(Figure(20, 0x24), 7);
    Wr<s16>(Figure(20, 0x26), -8);
    Case(kGod, {3, 15}, "hero_god: no way, and not the sea's god", &kNone);
    Check(CallsOf(0x58b560) == 0, "hero_god: no way by water looked for");
    Wr<u8>(Figure(20, 0x0b), 1);
    Case(kGod, {3, 15}, "hero_god: the sea's god", &first);
    Check(g_made.size() == 6 && g_made[3] == Made{0x588920, 0, {100, 100, 110, 100}} &&
              g_made[5] == Made{0x58b560, 0, {110, 100, 7, static_cast<u32>(-8)}},
          "hero_god: by land from the hero to him, by water from him to where he goes");
    g_water = 0;
    Case(kGod, {3, 15}, "hero_god: the sea's god without a way", &kNone);
    g_land = 1;
    g_answersDead = true;
    Wr<u8>(Figure(20, 0x0e), 2);
    Case(kGod, {3, 15}, "hero_god: a figure that is not alive", &kNone);
    Check(CallsOf(0x4e1b20) == 0, "hero_god: the dead one is not asked about");
    g_answersDead = false;
    g_figures = 2500;
    Put(2400, 0x43, 0, 101, 101, 10);
    PutGod(5, 2400);
    Case(kGod, {3, 15}, "hero_god: the figure 2400 of a larger table", &late, true);
    g_figures = 2000;
}

void MonsterCases()
{
    const u32 ten = 10, eleven = 11, last = 14, late = 2400;
    ClearAll();
    Put(3, 0x45, 0, 100, 100, 0);
    Put(10, 0x44, 7, 115, 100, 8);
    PutMonster(4, 10);
    Case(kExcept, {3, 5, 1, -1}, "hero_monster_not: 15 tiles away", &ten);
    Wr<s16>(Figure(10, 0x14), 84);
    Case(kExcept, {3, 5, 1, -1}, "hero_monster_not: 16 tiles away", &kNone);
    Check(Distances(16, 0) && CallsOf(kLitMonsterFn) == 18, "hero_monster_not: 16 and 0; every kind looked at");
    Case(kOf, {3, 5, 1, 7}, "hero_monster_of: at any distance", &ten);
    Wr<s16>(Figure(10, 0x14), 10099);
    Case(kOf, {3, 5, 7, 1}, "hero_monster_of: 9999 tiles away", &kNone);
    Wr<s16>(Figure(10, 0x14), 10098);
    Case(kOf, {3, 7, 5, 1}, "hero_monster_of: 9998 tiles away", &ten);
    Case(kOf, {3, 0x107, 5, -1}, "hero_monster_of: another kind", &kNone);
    Check(CallsOf(0x4e1b20) == 1, "hero_monster_of: asked about before its kind is looked at");
    Wr<s16>(Figure(10, 0x14), 101);
    Case(kExcept, {3, 0x107, -249, 1}, "hero_monster_not: 0x107 is not the kind 7", &ten);
    Case(kExcept, {3, 5, 1, 7}, "hero_monster_not: a kind left out", &kNone);
    Check(CallsOf(0x4e1b20) == 0, "hero_monster_not: its kind is looked at first");
    Wr<u8>(Figure(10, 0x0b), 0xff);
    Case(kExcept, {3, 5, 1, -1}, "hero_monster_not: the kind 0xff is not -1", &ten);

    for (const Fn f : {kExcept, kOf}) {
        const Args v = f == kExcept ? Args{3, 5, 1, -1} : Args{3, 5, 1, 7};
        const auto run = [&](const char *what, const u32 *want, bool moved = false) {
            Case(f, v, ((f == kExcept ? "hero_monster_not: " : "hero_monster_of: ") + std::string(what)).c_str(), want,
                 moved);
        };
        ClearAll();
        Put(3, 0x45, 0, 100, 100, 0);
        Put(10, 0x44, 7, 101, 100, 8);
        PutMonster(17, 10);
        // Somebody after it.
        Put(6, 0x45, 0, 0, 0, 0);
        Wr<s16>(Figure(6, 0x82), 10);
        Wr<s16>(Figure(10, 0x120), 6);
        run("another hero is after it", &kNone);
        Check(Rd<s16>(Figure(10, 0x120)) == 6, "that stays");
        Wr<s16>(Figure(6, 0x82), 11);
        run("a hero who has another target", &ten);
        Check(Rd<s16>(Figure(10, 0x120)) == 0, "forgotten");
        Wr<s16>(Figure(10, 0x120), 6);
        Wr<s16>(Figure(6, 0x82), 10);
        Wr<u8>(Figure(6, 0x0a), 0x44);
        Wr<u8>(Figure(10, 0x0b), static_cast<u8>(f == kExcept ? 5 : 6));
        run("no hero any more, and the monster's kind is not asked for", &kNone);
        Check(Rd<s16>(Figure(10, 0x120)) == 0, "forgotten all the same");
        Wr<u8>(Figure(10, 0x0b), 7);
        Wr<s16>(Figure(10, 0x120), 3);
        run("this figure itself is after it", &ten);
        Check(Rd<s16>(Figure(10, 0x120)) == 3, "that stays too");
        Wr<u8>(Figure(10, 0x65), 1);
        run("+0x65 set", &kNone);
        Wr<u8>(Figure(10, 0x65), 0);
        Wr<u8>(Figure(10, 0x38), 4);
        run("the action 4", &kNone);
        // More than one of a kind; the list gets shorter on the way.
        PutMonster(17, 0);
        for (u32 n = 11; n <= 14; ++n) {
            Put(n, 0x44, 7, 100, static_cast<int>(120 - n), 8);
        }
        PutMonster(0, 0, {11, 12, 13, 14});
        run("the last of four", &last);
        Check(CallsOf(kLitMonsterFn) == 17 + 5, "five places of the first kind");
        g_shorter = 1;
        const u32 thirteen = 13;
        run("one fewer from the second place on", &thirteen);
        Check(CallsOf(kLitMonsterFn) == 17 + 4 && Rd<u32>(kLitMonsters + 0x0c) == 3, "four places");
        g_shorter = kNever;
        Wr<s16>(Figure(12, 0x16), 109);
        Wr<s16>(Figure(13, 0x16), 91);
        run("three 9 tiles away, the first", &eleven);
        for (const u32 none : {0xffffffffu, 0x80000000u, 0x7fffffffu}) {
            Wr<u32>(kLitMonsters + 0x0c, none);
            run("a count of none", &kNone);
            Check(CallsOf(kLitMonsterFn) == 17 && Rd<u32>(kLitMonsters + 0x0c) == none, "the kind left alone");
        }
        ClearAll();
        Put(3, 0x45, 0, 100, 100, 0);
        Put(10, 0x44, 7, 101, 100, 8);
        PutMonster(0, 10);
        g_answersDead = true;
        Wr<u8>(Figure(10, 0x0e), 2);
        Wr<s16>(Figure(10, 0x120), 6);
        run("a figure that is not alive", &kNone);
        Check(CallsOf(0x4e1b20) == 0 && Rd<s16>(Figure(10, 0x120)) == 6, "nothing asked or changed about it");
        g_answersDead = false;
        g_figures = 2500;
        Put(2400, 0x44, 7, 101, 100, 8);
        Wr<s16>(Figure(2400, 0x120), 2401);
        PutMonster(9, 2400);
        run("the figure 2400 of a larger table", &late, true);
        Check(Rd<s16>(Figure(2400, 0x120)) == 0, "the figure 2401 is no hero");
        Wr<s16>(Figure(2400, 0x120), 2401);
        Put(2401, 0x45, 0, 0, 0, 0);
        Wr<s16>(Figure(2401, 0x82), 2400);
        run("the hero 2401 after it", &kNone, true);
        g_figures = 2000;
    }
}

void ChoiceCases()
{
    ClearAll();
    Put(3, 0x45, 0, -5, 200, 0);
    const u32 high = 0x10000, god = 21, person = 30, none = 0;
    g_exceptSays = 0x10000;
    g_godsSay = 21;
    g_personSays = 30;
    Case(kOther, {3, 5, 1, -1}, "hero_other: a monster", &high);
    Check(g_made.size() == 1 && g_made[0] == Made{0x4fc870, 0, {3, 5, 1, 0xffffffff}}, "hero_other: no other tried");
    g_exceptSays = 0;
    Case(kOther, {3, 5, 1, -1}, "hero_other: a god", &god);
    Check(g_made.size() == 2 && g_made[1] == Made{0x4fc5f0, 0, {3, 15}}, "hero_other: within 15 tiles");
    g_godsSay = 0;
    Case(kOther, {3, 5, 1, -1}, "hero_other: somebody else", &person);
    Check(g_made.size() == 3 && g_made[2] == Made{0x4fc790, 0, {0xfffffffb, 200}}, "hero_other: from -5, 200");
    g_personSays = 0;
    Case(kOther, {3, 5, 1, -1}, "hero_other: nobody", &none);
    g_figures = 2500;
    Put(2400, 0x45, 0, 9, 8, 0);
    g_personSays = 30;
    Case(kOther, {2400, 5, 1, -1}, "hero_other: the figure 2400 of a larger table", &person, true);
    Check(g_made.size() == 3 && g_made[2] == Made{0x4fc790, 0, {9, 8}}, "hero_other: from 9, 8");
    g_figures = 2000;

    g_ofSays = 0x10000;
    g_otherSays = 21;
    Case(kKinds, {3}, "hero_target_4: one of the kinds 5 and 1", &high);
    Check(g_made.size() == 1 && g_made[0] == Made{0x4fca60, 0, {3, 5, 1, 0xffffffff}}, "hero_target_4: no other tried");
    g_ofSays = 0;
    Case(kKinds, {3}, "hero_target_4: another", &god);
    Check(g_made.size() == 2 && g_made[1] == Made{0x4fca00, 0, {3, 5, 1, 0xffffffff}}, "hero_target_4: the same kinds");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const auto figures = [](u32 field, u32 size) { return ri::Region{kLitFigures + field, size, 0x184, 2000}; };
    const ri::Region armies{0xdb7baa, 1, 0x9c, 100}, distances{0xf13958, 8}, nearest{0xdbb834, 4};
    const ri::Region first{0xfe43f4, 4, 0x20, 18}, list{0xfe43fc, 0x14, 0x20, 18};
    const ri::Region godFigure{0xef5df0, 4, 0x34, 14}, godField{0xef5dfc, 4, 0x34, 14};
    // The route searches': the steps with a row of tiles either side, the queue, the numbers.
    const ri::Region steps{0x10790d0, 0x33360}, queue{0x10ac0a0, 0x32c40}, searches{0x102d1c4, 4};
    const ri::Region ends{0x102d1f4, 12}, running{0x10df2c0, 4};
    g_functions = {
        {&zr::kFigureDropTargetLinks,
         "unlink_target",
         0x4e32c0,
         {0x8b, 0x54, 0x24, 0x04, 0x85, 0xd2, 0x74, 0x3b},
         C,
         1,
         8,
         {figures(0x82, 2), figures(0x10c, 4), {0xe7afd4, 4}},
         {}},
        {&zr::kFigureAttackNearTarget,
         "attack_near",
         0x4d2260,
         {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d},
         C,
         1,
         4,
         {figures(0x24, 4), figures(0x38, 1), figures(0x3a, 2), figures(0x82, 2), figures(0x10c, 4),
          {0xef4fe8, 2, 2, 1000}, armies, nearest, {0xf13940, 8}, distances},
         {{W, 0x4e1b20}, {O, 0x4e1410}, {O, 0x4e3280}, {O, 0x4d8990}}},
        {&zr::kMonsterNearestFigure,
         "monster_near_fig",
         0x4f1a60,
         {0x83, 0xec, 0x08, 0x53, 0x55, 0x8b, 0x6c, 0x24},
         C,
         1,
         21,
         {first, list, armies, distances},
         {{W, 0x52f1d0}, {W, 0x4e1b20}}},
        {&zr::kMonsterNearestTile,
         "monster_near_tile",
         0x4f1b50,
         {0x83, 0xec, 0x0c, 0x53, 0x8b, 0x5c, 0x24, 0x18},
         C,
         2,
         21,
         {first, list, armies, distances},
         {{W, 0x52f1d0}, {W, 0x4e1b20}}},
        {&zr::kHeroNearestGod,
         "hero_god",
         0x4fc5f0,
         {0x83, 0xec, 0x08, 0x53, 0x55, 0xb9, 0xd8, 0x5d},
         C,
         2,
         41,
         {godFigure, godField, armies, distances, steps, queue, searches, ends, running},
         {{W, 0x4ea490}, {W, 0x4e1b20}, {O, 0x588920}, {O, 0x4f1720}, {W, 0x58b560}}},
        {&zr::kHeroNearestMonsterExcept,
         "hero_monster_not",
         0x4fc870,
         {0x83, 0xec, 0x0c, 0x53, 0x55, 0x8b, 0x6c, 0x24},
         C,
         4,
         43,
         {figures(0x120, 2), first, list, armies, distances},
         {{W, 0x52f1d0}, {W, 0x4e1b20}}},
        {&zr::kHeroNearestMonsterOf,
         "hero_monster_of",
         0x4fca60,
         {0x83, 0xec, 0x0c, 0x53, 0x55, 0x8b, 0x6c, 0x24},
         C,
         4,
         41,
         {figures(0x120, 2), first, list, armies, distances},
         {{W, 0x52f1d0}, {W, 0x4e1b20}}},
        {&zr::kHeroFindOtherTarget,
         "hero_other",
         0x4fca00,
         {0x8b, 0x44, 0x24, 0x10, 0x8b, 0x4c, 0x24, 0x0c},
         C,
         4,
         4,
         {figures(0x120, 2), first, list, godFigure, godField, armies, distances, nearest, steps, queue, searches, ends,
          running},
         {{O, 0x4fc870}, {O, 0x4fc5f0}, {O, 0x4fc790}}},
        {&zr::kHeroTargetKinds5And1,
         "hero_target_4",
         0x4fcca0,
         {0x56, 0x8b, 0x74, 0x24, 0x08, 0x6a, 0xff, 0x6a},
         C,
         1,
         2,
         {figures(0x120, 2), first, list, godFigure, godField, armies, distances, nearest, steps, queue, searches, ends,
          running},
         {{O, 0x4fca60}, {O, 0x4fca00}}},
    };
    CheckRegistrations();
    Begin(g_functions.size());
    const std::pair<u32, const void *> fakes[] = {
        {kLitStatFn, reinterpret_cast<const void *>(&FakeStatSeen)},
        {kLitMonsterFn, reinterpret_cast<const void *>(&FakeMonster)},
        {kLitGodFn, reinterpret_cast<const void *>(&FakeGod)},
        {kLitLandFn, reinterpret_cast<const void *>(&FakeLand)},
        {kLitWaterFn, reinterpret_cast<const void *>(&FakeWater)},
        {kLitSeaGodFn, reinterpret_cast<const void *>(&FakeSeaGod)},
        {kLitFindFn, reinterpret_cast<const void *>(&FakeFind)},
        {kLitLinkFn, reinterpret_cast<const void *>(&FakeLink)},
        {kLitRemoveFn, reinterpret_cast<const void *>(&FakeRemove)},
        {kLitExceptFn, reinterpret_cast<const void *>(&FakeExcept)},
        {kLitGodsFn, reinterpret_cast<const void *>(&FakeGods)},
        {kLitPersonFn, reinterpret_cast<const void *>(&FakePerson)},
        {kLitOfFn, reinterpret_cast<const void *>(&FakeOf)},
        {kLitOtherFn, reinterpret_cast<const void *>(&FakeOther)},
    };
    for (const auto &[at, fake] : fakes) {
        WriteJump(at, fake);
    }
    WithMovedTables([] { return 0; }); // so that the second copy is there: a model names an address in it
    UnlinkCases();
    AttackCases();
    NearCases();
    GodCases();
    MonsterCases();
    ChoiceCases();
    RandomCases();
    Check(g_movedRuns >= 180, "some of the calls with the tables at another place");
    return Finish();
}
