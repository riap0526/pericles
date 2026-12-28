// Offline test of games/zeus/reimpl/figure/herds (0x4df570, 0x4ddd30, 0x4f8e30), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants, and has its own copy of the
// two tables of steps, as the exe has them.
//
// Hand-written cases with literals; random states against a second model: eax (what the last company of the herds'
// loop, or the last animal sent away, left there), all of the copy's memory, the callees' calls in order, only declared
// bytes written, every branch mark reached; some of the states also with the tables at another place
// (test_moved_tables.h). This checks our code against our reading of the original; that it is the same as the original
// is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure/herds.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitAllows = 0x569d90, kLitCreate = 0x4d9fd0, kLitCountThree = 0x4f7ba0, kLitSpawn = 0x4df570;
constexpr u32 kLitTerrain = 0xcce128, kLitTileBuildings = 0xd26e98, kLitMapFirst = 0xda2f80;
constexpr u32 kLitPlace = 0xf13624, kLitList = 0xf13628, kLit15 = 0xf137d0, kLit7 = 0xf137d4, kLit3 = 0xf137d8;
constexpr u32 kLitSecond15 = 0xf137c4, kLitSecond7 = 0xf137c8, kLitSecond3 = 0xf137cc;
constexpr u32 kLitB = 0xf137e0, kLitA = 0xf137e4;
constexpr u32 kLitRing = 0xdbb84c, kLitRingHead = 0xdbb840, kLitRingCount = 0xdbb848;
constexpr int kLook[16][2] = {{-2, 1}, {-2, 0}, {-1, 1}, {-1, 2}, {-1, -1}, {-2, 2}, {-1, 2}, {-2, 1},
                              {0, 0},  {0, 0},  {0, 0},  {0, 0},  {0, 0},   {0, 0},  {0, 0},  {0, 0}};
constexpr int kWolf[16][2] = {{0, 0}, {0, -1}, {1, 0}, {0, 1}, {-1, 0}, {1, -1}, {1, 1}, {-1, 1},
                              {0, 0}, {1, 0},  {0, 1}, {1, 1}, {2, 0},  {2, 1},  {1, 2}, {0, 2}};

// What the test's fake of 0x4f7ba0 answers with (a place of the copy that nothing else uses): the counts of the kinds
// 0x32, 0x31 and 0x4c, the last number of each, eax.
constexpr u32 kAnswers = 0x480000;

constexpr int kMostFigures = 300; // the random states use the figures below it: the parts compared end there

enum Fn { kSpawn, kUpdate, kAnimals };

// --- the random numbers, as the other test of them has them: the 31 bits that come in as one long row

u32 Model31(u32 r)
{
    u8 row[31 + 32] = {};
    for (int i = 0; i < 32; ++i) {
        row[i] = static_cast<u8>((r >> i) & 1u);
    }
    for (int i = 0; i < 31; ++i) {
        row[i + 31] = static_cast<u8>(row[i + 31] | (row[i] ^ row[i + 4]));
    }
    u32 v = 0;
    for (int i = 0; i < 32; ++i) {
        v |= static_cast<u32>(row[i + 31]) << i;
    }
    return v;
}
void ModelTurn()
{
    const s32 place = Rd<s32>(kLitPlace);
    Wr<u32>(kLitList + static_cast<u32>(place) * 4, Rd<u32>(kLit7));
    Wr<s32>(kLitPlace, place + 1 >= 100 ? 0 : place + 1);
    const u32 a = Model31(Rd<u32>(kLitA)), b = Model31(Rd<u32>(kLitB));
    Wr<u32>(kLitA, a);
    Wr<u32>(kLitB, b);
    Wr<u32>(kLit15, a % 0x8000u);
    Wr<u32>(kLit7, a % 0x80u);
    Wr<u32>(kLit3, a % 8u);
    Wr<u32>(kLitSecond15, b % 0x8000u);
    Wr<u32>(kLitSecond7, b % 0x80u);
    Wr<u32>(kLitSecond3, b % 8u);
}

// --- the fakes

bool Allows(u32 terrain, int mode)
{
    return (terrain & 2u) == 0 && (terrain & (mode == 0 ? 4u : 8u)) == 0;
}
int __cdecl FakeAllows(int terrain, int mode)
{
    Record(kLitAllows, 0, static_cast<u32>(terrain), static_cast<u32>(mode));
    const u32 t = static_cast<u32>(terrain);
    return static_cast<int>(AlIn(Hash(t, static_cast<u32>(mode)), Allows(t, mode) ? 1 : 0));
}
// The next number of the ring, 0 when there is none, when it is no number or when its figure is in use; a figure made
// turns the random numbers once, as the original does.
int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, 0, static_cast<u32>(owner), static_cast<u32>(kind), static_cast<u32>(x), static_cast<u32>(y));
    Record(kLitCreate, 1, static_cast<u32>(direction), static_cast<u32>(onMap), Rd<u32>(kLitPlace), Rd<u32>(kLitA));
    if (Rd<s32>(kLitRingCount) == 0) {
        return 0;
    }
    const u32 head = Rd<u32>(kLitRingHead);
    const s32 n = Rd<s32>(kLitRing + head * 4);
    Wr<u32>(kLitRingHead, head + 1 == 1999 ? 0 : head + 1);
    Wr<s32>(kLitRingCount, Rd<s32>(kLitRingCount) - 1);
    if (n <= 0 || FigureNow<u8>(static_cast<u32>(n), 0x0e) != 0) {
        return 0;
    }
    FigureNow<u8>(static_cast<u32>(n), 0x0e) = 1;
    FigureNow<u8>(static_cast<u32>(n), 0x0a) = static_cast<u8>(kind);
    ModelTurn();
    return n;
}
void Give(int address, u32 v)
{
    const std::uintptr_t at = static_cast<u32>(address) + core::site::g_imageShift;
    *reinterpret_cast<volatile u32 *>(at) = v;
}
int __stdcall FakeCountThree(int goats, int sheep, int cattle, int lastGoat, int lastSheep, int lastCow)
{
    Record(kLitCountThree, 0);
    const int counts[3] = {goats, sheep, cattle}, lasts[3] = {lastGoat, lastSheep, lastCow};
    for (u32 k = 0; k < 3; ++k) {
        const u32 count = Rd<u32>(kAnswers + k * 4);
        Give(counts[k], count);
        if (count != 0) { // else the caller's variable stays as it was
            Give(lasts[k], Rd<u32>(kAnswers + 12 + k * 4));
        }
    }
    return Rd<s32>(kAnswers + 24);
}
template <u32 kAddress> int __cdecl FakeStep()
{
    Record(kAddress, 0);
    return static_cast<int>(Hash(kAddress, static_cast<u32>(g_made.size())));
}

// --- the models, from what the disassembly means

int ModelSpawn()
{
    if (Rd<u32>(0x665e2c) == 1) {
        return 1;
    }
    u32 eax = 1;
    for (u32 n = 1; n <= 99; ++n) {
        const u32 g = Army(n, 0);
        if (Rd<u8>(g) != 1 || Rd<u8>(g + 0x42) != 0) {
            continue;
        }
        eax = Rd<u32>(g + 0x94);
        const u8 herd = Rd<u8>(g + 0x69);
        if (eax != 0 || herd == 0) {
            continue;
        }
        const bool wolves = herd == 1;
        const u32 kind = Rd<u16>(wolves ? 0x641fa0 : 0x641f70);
        const u8 most = Rd<u8>(wolves ? 0x641fa8 : 0x641f78), count = Rd<u8>(g + 0x28);
        Wr<u16>(g + 4, static_cast<u16>(kind));
        Wr<u8>(g + 0x29, most);
        eax = wolves ? AlIn(kind, count) : kind;
        if (count >= most || (wolves && count == 0 && Rd<u8>(0x641fac) != 0)) {
            continue;
        }
        const u8 wait = static_cast<u8>(Rd<u8>(g + 0x75) + 1);
        Wr<u8>(g + 0x75, wait < 27 ? wait : 0);
        if (wait < 27) {
            eax = AlIn(kind, wait);
            continue;
        }
        ModelTurn();
        const s32 x = Rd<s16>(g + 0x36), y = Rd<s16>(g + 0x38);
        const u32 first = Rd<u32>(kLit15) % 16;
        const int mode = wolves ? 0 : 1;
        u32 tile = 0, step = 0;
        bool found = false;
        for (u32 t = 0; t < 16 && !found; ++t) {
            step = (first + t) % 16;
            tile = static_cast<u32>(Rd<s32>(kLitMapFirst) + (y + kLook[step][1]) * 228 + x + kLook[step][0]);
            eax = static_cast<u32>(FakeAllows(Rd<s32>(kLitTerrain + tile * 4), mode));
            found = (eax & 0xff) != 0 && Rd<u16>(kLitTileBuildings + tile * 2) == 0;
        }
        if (!found && Rd<u16>(kLitTileBuildings + tile * 2) != 0) {
            continue;
        }
        eax = static_cast<u32>(FakeAllows(Rd<s32>(kLitTerrain + tile * 4), mode));
        if (!found) {
            continue;
        }
        const auto &steps = wolves ? kWolf : kLook;
        int direction = 0;
        if (wolves) {
            ModelTurn();
            direction = Rd<s32>(kLit15) % 8;
        }
        const s32 as = static_cast<s16>(kind);
        const int made = FakeCreate(as, as, x + steps[step][0], y + steps[step][1], direction, 1);
        eax = static_cast<u32>(made);
        if (made == 0) {
            continue;
        }
        const u32 f = Figure(eax, 0);
        Wr<u8>(f + 0x38, 0x13);
        Wr<u16>(f + 0x60, static_cast<u16>(n));
        Wr<u16>(f + 0x36, 10);
        if (!wolves) {
            Wr<u8>(f + 0x0b, Rd<u8>(g + 0x7a));
            Wr<u16>(f + 0x5c, 1800);
            eax = AlIn(eax, Rd<u8>(g + 0x7a));
        }
    }
    return static_cast<int>(eax);
}

int ModelUpdate(int half)
{
    if (half == 0) {
        FakeStep<0x4ddd70>();
        FakeStep<0x4de210>();
    }
    FakeStep<0x4de830>();
    FakeStep<0x4ddee0>();
    if (half == 0) {
        FakeStep<0x4ddf20>();
    }
    FakeStep<0x4de770>();
    FakeStep<0x4df410>();
    if (half == 1) {
        FakeStep<0x500910>();
    }
    return FakeStep<0x4df570>();
}

int ModelAnimals()
{
    Record(kLitCountThree, 0);
    const u32 any = Rd<u32>(kAnswers + 24);
    if ((any & 0xff) == 0) {
        return static_cast<int>(any);
    }
    struct Kind {
        int kind;
        u32 answer, buildings;
    };
    constexpr Kind kinds[] = {{0x31, 1, 0x91eb90}, {0x32, 0, 0x91eb68}, {0x4c, 2, 0x91ebb8}};
    s32 count[3], limit[3];
    u32 last[3];
    for (int k = 0; k < 3; ++k) {
        count[k] = Rd<s32>(kAnswers + kinds[k].answer * 4);
        last[k] = Rd<u32>(kAnswers + 12 + kinds[k].answer * 4);
        limit[k] = static_cast<s32>(Rd<u32>(kinds[k].buildings) << 3);
    }
    for (int k = 0; k < 3; ++k) {
        if (count[k] < 2 || count[k] >= limit[k]) {
            continue;
        }
        ModelTurn();
        if (Rd<u32>(kLit15) % 100 != 0) {
            continue;
        }
        const u32 parent = Figure(last[k], 0);
        const int made = FakeCreate(1, kinds[k].kind, Rd<s16>(parent + 0x14), Rd<s16>(parent + 0x16), 0, 1);
        if (k == 2) { // the figure 0 as well
            const u32 cow = Figure(static_cast<u32>(made), 0);
            Wr<u32>(cow + 0x13c, Rd<u32>(0x91ec08));
            Wr<u8>(cow + 0x92, 1);
            Wr<u8>(cow + 0x0b, 3);
            Wr<u8>(cow + 0x10e, static_cast<u8>(Rd<u8>(cow + 0x10e) | 4));
        }
    }
    u32 eax = static_cast<u32>(count[1]);
    for (int k = 0; k < 3; ++k) {
        if (count[k] > 0 && count[k] > limit[k]) {
            Wr<u8>(Figure(last[k], 0x38), 4);
            Wr<u16>(Figure(last[k], 0x36), 0);
            eax = k == 0 ? eax : last[k] * 388;
        }
    }
    return static_cast<int>(eax);
}

// --- the states

void PutSteps()
{
    for (u32 k = 0; k < 16; ++k) {
        for (u32 i = 0; i < 2; ++i) {
            Wr<s32>(0x5f2518 + k * 8 + i * 4, kLook[k][i]);
            Wr<s32>(0x5f2418 + k * 8 + i * 4, kWolf[k][i]);
        }
    }
}
void Numbers(u32 a, u32 b, s32 place)
{
    Wr<u32>(kLitA, a);
    Wr<u32>(kLitB, b);
    Wr<s32>(kLitPlace, place);
    Wr<u32>(kLit7, 0x55);
}
void RandomNumbers()
{
    Numbers(static_cast<u32>(g_rng()) & 0x7fffffffu, static_cast<u32>(g_rng()) & 0x7fffffffu,
            OneIn(2) ? Rnd(94, 99) : Rnd(0, 99));
}
// These numbers are free, in this order (0 or less: no number; one of a figure in use stays so).
void Ring(std::initializer_list<int> numbers, u32 head = 0)
{
    u32 at = head;
    for (int n : numbers) {
        Wr<s32>(kLitRing + at * 4, n);
        at = at + 1 == 1999 ? 0 : at + 1;
    }
    Wr<u32>(kLitRingHead, head);
    Wr<s32>(kLitRingCount, static_cast<s32>(numbers.size()));
}
void RandomRing()
{
    int n[4];
    for (int &v : n) {
        v = Rnd(1, kMostFigures - 1);
        Wr<u8>(Figure(static_cast<u32>(v), 0x0e), static_cast<u8>(OneIn(8) ? 1 : 0));
    }
    if (OneIn(8)) {
        n[Rnd(0, 3)] = -Rnd(0, 3);
    }
    Ring({n[0], n[1], n[2], n[3]}, static_cast<u32>(OneIn(3) ? 1997 : Rnd(0, 1998)));
    if (OneIn(8)) {
        Wr<s32>(kLitRingCount, Rnd(0, 2));
    }
}

void PutKinds(u32 wolfMost, u32 boarMost, u8 dieOut)
{
    Wr<u32>(0x641fa0, 0x3b);
    Wr<u32>(0x641f70, 0x33);
    Wr<u32>(0x641fa8, wolfMost);
    Wr<u32>(0x641f78, boarMost);
    Wr<u32>(0x641fac, 0x7f00u | dieOut);
}
void PutHerd(u32 n, u8 herd, u8 count, u8 wait, s16 x, s16 y)
{
    std::memset(Mem(Army(n, 0)), 0xee, kLitArmySize);
    Wr<u8>(Army(n, 0), 1);
    Wr<u8>(Army(n, 0x42), 0);
    Wr<u32>(Army(n, 0x94), 0);
    Wr<u8>(Army(n, 0x69), herd);
    Wr<u8>(Army(n, 0x28), count);
    Wr<u8>(Army(n, 0x75), wait);
    Wr<s16>(Army(n, 0x36), x);
    Wr<s16>(Army(n, 0x38), y);
}
void PutTile(s32 x, s32 y, u32 terrain, u16 building)
{
    const u32 tile = static_cast<u32>(Rd<s32>(kLitMapFirst) + y * 228 + x);
    Wr<u32>(kLitTerrain + tile * 4, terrain);
    Wr<u16>(kLitTileBuildings + tile * 2, building);
}
void PutGround(s32 x, s32 y, u32 terrain, u16 building)
{
    for (s32 dy = -2; dy <= 3; ++dy) {
        for (s32 dx = -3; dx <= 3; ++dx) {
            PutTile(x + dx, y + dy, terrain, building);
        }
    }
}

void RandomHerds()
{
    g_salt = static_cast<u32>(g_rng());
    Wr<s32>(0x665e2c, Pick({0, 0, 0, 0, 0, 0, 0, 0, 2, 1, -1, 0x10001}));
    PutKinds(static_cast<u32>(Pick({7, 7, 0x107, 1, 0, 255})), static_cast<u32>(Pick({7, 7, 0x107, 1, 0, 255})),
             static_cast<u8>(Pick({0, 0, 1, 0x80})));
    Wr<u32>(0x641fa0, static_cast<u32>(Pick({0x3b, 0x5003b, 0x3b3b, 0xfffb})));
    Wr<u32>(0x641f70, static_cast<u32>(Pick({0x33, 0x50033, 0x3333, 0xfff3})));
    Wr<s32>(kLitMapFirst, Pick({229, 229 + 228 * 20, 3000}));
    for (u32 n = 0; n < 100; ++n) {
        Wr<u8>(Army(n, 0), static_cast<u8>(OneIn(20) ? 2 : 0));
    }
    for (int i = Rnd(1, 5); i > 0; --i) {
        const u32 n = i == 1 ? 99 : static_cast<u32>(Rnd(1, 98));
        const bool before = Rd<s32>(kLitMapFirst) >= 3000 && OneIn(3); // left of and above the map, inside the grid
        const s16 x = static_cast<s16>(before ? Rnd(-4, 4) : Rnd(4, 90));
        const s16 y = static_cast<s16>(before ? Rnd(-4, 4) : Rnd(4, 90));
        const u8 most = Rd<u8>(OneIn(2) ? 0x641fa8 : 0x641f78);
        PutHerd(n, static_cast<u8>(Pick({1, 1, 1, 2, 2, 255, 0})), static_cast<u8>(OneIn(3) ? 0 : most + Rnd(-2, 1)),
                static_cast<u8>(Pick({0x19, 0x1a, 0x1a, 0x1a, 0x1a, 0x1b, 0xfe, 0xff})), x, y);
        Fill(Army(n, 0x7a), 1);
        Wr<u8>(Army(n, 0), static_cast<u8>(OneIn(12) ? 0 : 1));
        Wr<u8>(Army(n, 0x42), static_cast<u8>(OneIn(12) ? 0x80 : 0));
        Wr<u32>(Army(n, 0x94), OneIn(12) ? 0x100u : 0u);
        const int way = Rnd(0, 5);
        PutGround(x, y, way == 1 ? 2 : 0, way == 2 ? 0x100 : 0);
        for (s32 dy = -2; way >= 3 && dy <= 3; ++dy) {
            for (s32 dx = -3; dx <= 3; ++dx) {
                const bool taken = way == 3 || (way == 4 && dx == 0 && dy == 0) || (way == 5 && OneIn(2));
                const u32 terrain = !taken ? 0u : static_cast<u32>(Pick({0, 2, 4, 8, 6}));
                PutTile(x + dx, y + dy, terrain, static_cast<u16>(taken ? Pick({0, 0, 1, 0x8000}) : 0));
            }
        }
    }
    RandomNumbers();
    RandomRing();
}

// A register whose turn-th turn gives a number the hundred divides.
u32 SeedFor(int turn)
{
    u32 a = 0;
    for (int tries = 0; tries < 3000; ++tries) {
        a = static_cast<u32>(g_rng()) & 0x7fffffffu;
        u32 v = a;
        for (int i = 0; i < turn; ++i) {
            v = Model31(v);
        }
        if ((v % 0x8000u) % 100 == 0) {
            break;
        }
    }
    return a;
}

void PutAnswers(std::initializer_list<int> v)
{
    u32 at = kAnswers;
    for (int x : v) {
        Wr<s32>(at, x);
        at += 4;
    }
}
void RandomAnimals()
{
    g_salt = static_cast<u32>(g_rng());
    for (int i = 0; i < 6; ++i) {
        Fill(Figure(static_cast<u32>(Rnd(0, kMostFigures - 1)), 0), kLitFigureSize);
    }
    int count[3], sum = 0;
    for (int &c : count) {
        c = Pick({0, 1, 2, 2, 7, 8, 9, 16, 17});
        sum += c;
    }
    const int al = sum > 0 ? 1 : 0;
    PutAnswers({count[0], count[1], count[2], Rnd(1, kMostFigures - 1), Rnd(1, kMostFigures - 1),
                Rnd(1, kMostFigures - 1), static_cast<int>(AlIn(static_cast<u32>(g_rng()), static_cast<u32>(al)))});
    for (u32 at : {0x91eb90u, 0x91eb68u, 0x91ebb8u}) {
        Wr<s32>(at, Pick({0, 1, 2, 3, 3, 3, 0x20000001, -1}));
    }
    Wr<s32>(0x91ec08, OneIn(6) ? 0x12345 : Rnd(0, 11));
    RandomNumbers();
    if (!OneIn(4)) {
        Wr<u32>(kLitA, SeedFor(Rnd(1, 3)));
    }
    RandomRing();
}

void Case(Fn f, int half = 0, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [f, half] {
        return f == kSpawn    ? zr::FormationHerdSpawn()
               : f == kUpdate ? zr::FormationUpdateAll(half)
                              : zr::HerdAnimalsBreedAndCull(Self(kNoSelf));
    };
    const auto model = [f, half](u32) {
        return f == kSpawn ? ModelSpawn() : f == kUpdate ? ModelUpdate(half) : ModelAnimals();
    };
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want);
}

void RandomCases()
{
    for (int e = 0; e < 2000; ++e) {
        RandomHerds();
        Case(kSpawn, 0, nullptr, nullptr, e % 50 == 0);
    }
    for (int e = 0; e < 1200; ++e) {
        RandomAnimals();
        Case(kAnimals, 0, nullptr, nullptr, e % 50 == 0);
    }
    for (int e = 0; e < 60; ++e) {
        g_salt = static_cast<u32>(g_rng());
        Case(kUpdate, Pick({0, 0, 1, 1, 2, -1, 0x100, 0x10000, 0x10001}));
    }
}

bool MadeAt(std::size_t at, u32 who, u32 a, u32 b, u32 c, u32 d)
{
    return g_made.size() > at && g_made[at].who == who && g_made[at].args == std::array<u32, 4>{a, b, c, d};
}

void HandHerds()
{
    Wr<s32>(kLitMapFirst, 229);
    PutKinds(7, 7, 0);
    PutGround(10, 20, 0, 0);
    // The editor: nothing is looked at.
    PutHerd(99, 1, 0, 0x1a, 10, 20);
    Wr<u32>(0x665e2c, 1);
    const u32 one = 1;
    Case(kSpawn, 0, "herd_spawn: in the editor", &one);
    Check(g_made.empty() && Rd<u8>(Army(99, 0x75)) == 0x1a, "herd_spawn: nothing done there");
    Wr<u32>(0x665e2c, 0);

    // Registers of 0 stay 0: the first step, the direction 0. The place two to the left and one down is free, and the
    // wolf stands on the herd's own.
    Numbers(0, 0, 99);
    Ring({1999});
    const u32 last = 1999;
    Case(kSpawn, 0, "herd_spawn: a wolf of the company 99, the figure 1999", &last);
    Check(g_made.size() == 4 && MadeAt(0, kLitAllows, 0, 0, 0, 0) && MadeAt(1, kLitAllows, 0, 0, 0, 0) &&
              MadeAt(2, kLitCreate, 0x3b, 0x3b, 10, 20) && MadeAt(3, kLitCreate, 0, 1, 1, 0),
          "herd_spawn: asked twice, then the wolf at (10, 20) facing 0, after two turns of the numbers");
    Check(Rd<u8>(Figure(1999, 0x38)) == 0x13 && Rd<u16>(Figure(1999, 0x60)) == 99 && Rd<u16>(Figure(1999, 0x36)) == 10,
          "herd_spawn: the wolf's fields");
    Check(Rd<u16>(Army(99, 4)) == 0x3b && Rd<u8>(Army(99, 0x29)) == 7 && Rd<u8>(Army(99, 0x75)) == 0,
          "herd_spawn: the herd's fields");
    // A building on that place: the second step is looked at, and the wolf stands one up from the herd's own.
    PutTile(8, 21, 0x40, 5);
    Wr<u8>(Army(99, 0x75), 0x1a);
    Wr<u8>(Figure(1999, 0x0e), 0);
    Numbers(0, 0, 5);
    Ring({1999});
    Case(kSpawn, 0, "herd_spawn: the first place has a building", &last);
    Check(MadeAt(0, kLitAllows, 0x40, 0, 0, 0) && MadeAt(1, kLitAllows, 0, 0, 0, 0) &&
              MadeAt(3, kLitCreate, 0x3b, 0x3b, 10, 19),
          "herd_spawn: the wolf at (10, 19)");
    // The same for boars: it stands where was looked, and brings the herd's list; eax ends in that.
    PutHerd(99, 2, 6, 0x1a, 10, 20);
    Wr<u8>(Army(99, 0x7a), 5);
    PutTile(8, 21, 0, 0);
    Wr<u8>(Figure(1999, 0x0e), 0);
    Numbers(0, 0, 5);
    Ring({1999});
    const u32 boar = 0x705;
    Case(kSpawn, 0, "herd_spawn: a boar of the company 99, the figure 1999", &boar);
    Check(g_made.size() == 4 && MadeAt(0, kLitAllows, 0, 1, 0, 0) && MadeAt(2, kLitCreate, 0x33, 0x33, 8, 21) &&
              MadeAt(3, kLitCreate, 0, 1, 6, 0),
          "herd_spawn: the boar at (8, 21) facing 0, after one turn of the numbers");
    Check(Rd<u8>(Figure(1999, 0x0b)) == 5 && Rd<u16>(Figure(1999, 0x5c)) == 0x708 && Rd<u8>(Figure(1999, 0x38)) == 0x13,
          "herd_spawn: the boar's fields");
    // Not its turn yet, and as many as there may be.
    PutHerd(99, 1, 6, 0x19, 10, 20);
    const u32 waits = 0x1a;
    Case(kSpawn, 0, "herd_spawn: the 26th call", &waits);
    Check(Rd<u8>(Army(99, 0x75)) == 0x1a && g_made.empty(), "herd_spawn: only counted");
    PutHerd(99, 1, 7, 0x1a, 10, 20);
    const u32 seven = 7;
    Case(kSpawn, 0, "herd_spawn: seven wolves", &seven);
    Check(Rd<u8>(Army(99, 0x75)) == 0x1a, "herd_spawn: not even counted");
    // No place: the sixteen looked at, and with no building on the last one it is asked once more.
    PutHerd(99, 2, 0, 0x1a, 10, 20);
    PutGround(10, 20, 0, 9);
    Case(kSpawn, 0, "herd_spawn: buildings everywhere");
    Check(g_made.size() == 16, "herd_spawn: sixteen questions");
    Wr<u8>(Army(99, 0x75), 0x1a);
    PutGround(10, 20, 2, 0);
    Case(kSpawn, 0, "herd_spawn: no ground for them");
    Check(g_made.size() == 17 && Rd<u8>(Army(99, 0x75)) == 0, "herd_spawn: seventeen, and the wait starts again");
    Wr<u8>(Army(99, 0), 0);
}

void HandUpdate()
{
    const auto who = [](std::initializer_list<u32> v) {
        std::vector<u32> made;
        for (const Made &m : g_made) {
            made.push_back(m.who);
        }
        return made == std::vector<u32>(v);
    };
    Case(kUpdate, 0, "formation_update: the first half");
    Check(who({0x4ddd70, 0x4de210, 0x4de830, 0x4ddee0, 0x4ddf20, 0x4de770, 0x4df410, 0x4df570}),
          "formation_update: its eight steps in order");
    Case(kUpdate, 1, "formation_update: the second half");
    Check(who({0x4de830, 0x4ddee0, 0x4de770, 0x4df410, 0x500910, 0x4df570}), "formation_update: its six");
    Case(kUpdate, 0x100, "formation_update: another number, its low byte 0");
    Check(who({0x4de830, 0x4ddee0, 0x4de770, 0x4df410, 0x4df570}), "formation_update: five");
}

void HandAnimals()
{
    for (u32 at : {0x91eb90u, 0x91eb68u, 0x91ebb8u}) {
        Wr<u32>(at, 1);
    }
    const u32 junk = 0x12345600;
    PutAnswers({0, 0, 0, 1, 2, 3, static_cast<int>(junk)});
    Case(kAnimals, 0, "herd_animals: none at all", &junk);

    // Registers of 0: every kind's turn gives 0, a birth. Two sheep and two cows; one number is free.
    std::memset(Mem(Figure(0, 0)), 0, kLitFigureSize);
    PutAnswers({0, 2, 2, 1, 40, 41, 1});
    Wr<s16>(Figure(40, 0x14), 11);
    Wr<s16>(Figure(40, 0x16), 12);
    Wr<s16>(Figure(41, 0x14), 13);
    Wr<s16>(Figure(41, 0x16), 14);
    Wr<u32>(0x91ec08, 9);
    Wr<u8>(Figure(1999, 0x0e), 0);
    Wr<u32>(Figure(0, 0x10c), 0x81);
    Numbers(0, 0, 0);
    Ring({1999});
    const u32 none = 0;
    Case(kAnimals, 0, "herd_animals: a lamb, and a calf no figure is left for", &none);
    Check(g_made.size() == 5 && MadeAt(1, kLitCreate, 1, 0x31, 11, 12) && MadeAt(2, kLitCreate, 0, 1, 1, 0) &&
              MadeAt(3, kLitCreate, 1, 0x4c, 13, 14) && MadeAt(4, kLitCreate, 0, 1, 3, 0),
          "herd_animals: each beside the last of its kind, a turn before each and one for the figure made");
    Check(Rd<u32>(Figure(0, 0x13c)) == 9 && Rd<u8>(Figure(0, 0x92)) == 1 && Rd<u8>(Figure(0, 0x0b)) == 3 &&
              Rd<u32>(Figure(0, 0x10c)) == 0x40081,
          "herd_animals: the calf's fields in the figure 0");
    // Nine goats and nine cows for eight each: one of each leaves; eight sheep stay eight.
    PutAnswers({9, 8, 9, 7, 40, 41, 1});
    const u32 cow = 41 * 388;
    Case(kAnimals, 0, "herd_animals: a goat and a cow too many", &cow);
    Check(g_made.size() == 1 && Rd<u8>(Figure(7, 0x38)) == 4 && Rd<u16>(Figure(7, 0x36)) == 0 &&
              Rd<u8>(Figure(41, 0x38)) == 4 && Rd<u8>(Figure(40, 0x38)) != 4,
          "herd_animals: the last of the two kinds sent away");
    PutAnswers({8, 9, 0, 7, 40, 41, 1});
    const u32 eight = 8;
    Case(kAnimals, 0, "herd_animals: a sheep too many", &eight);
    Check(Rd<u8>(Figure(40, 0x38)) == 4, "herd_animals: it leaves; eax is the goats' count all the same");
}

} // namespace

int main()
{
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const std::vector<ri::Region> create = {{kLitFigures, 0x184, 0x184, 2000},
                                            {0xdbb838, 0x14},
                                            {0xdbb84c, 1999 * 4},
                                            {0xef57f0, 4},
                                            {0xef5800, 0x5bc},
                                            {0xd0d878, 228 * 228 * 2},
                                            {0x8f9858, 8808},
                                            {0xfeb084, 4},
                                            {0xfeb0c8, 4},
                                            {0xf13624, 0x1c4}};
    const auto with = [&create](std::initializer_list<ri::Region> more) {
        std::vector<ri::Region> v = create;
        v.insert(v.end(), more.begin(), more.end());
        return v;
    };
    g_functions = {
        {&zr::kFormationHerdSpawn,
         "herd_spawn",
         kLitSpawn,
         {0x8b, 0x0d, 0x2c, 0x5e, 0x66, 0x00, 0xb8, 0x01},
         ri::Conv::kCdecl,
         0,
         72,
         with({{kLitArmies + 4, 2, 0x9c, 100}, {kLitArmies + 0x29, 1, 0x9c, 100}, {kLitArmies + 0x75, 1, 0x9c, 100}}),
         {{O, kLitAllows}, {W, kLitCreate}}},
        {&zr::kFormationUpdateAll,
         "formation_update",
         0x4ddd30,
         {0x56, 0x8b, 0x74, 0x24, 0x08, 0x85, 0xf6, 0x75},
         ri::Conv::kCdecl,
         1,
         6,
         with({{kLitArmies, 0x9c, 0x9c, 100},
               {0xfeb43c, 16},
               {0xfeb4f4, 4},
               {0xfeb538, 12},
               {0xfe6a74, 4},
               {kLitBuildings + 0xe4, 4, 0x118, 4000},
               {0x9173f4, 124, 124, 150},
               {0xdb69c0, 99},
               {0xdb6a24, 396},
               {0xef57bc, 28},
               {0xfe91d2, 4},
               {0xfeb0b6, 1},
               {0xfeb0bb, 3},
               {0xfeb0bf, 1},
               {0xfeb430, 12},
               {0xfeb458, 12},
               {0x91ea0c, 4},
               {kLitOwners, 2, 2, 1000},
               {0x632708, 4},
               {0x91bcb4, 1},
               {0xc5bd98, 51984},
               {0xf13940, 8},
               {0xf13958, 8},
               {0x10790d0, 209760},
               {0x10ac0a0, 207936},
               {0x102d1c4, 8},
               {0x102d1f4, 12},
               {0x10df2c0, 25},
               {0xfe463c, 4, 16, 170}}),
         {{O, 0x4ddd70},
          {O, 0x4de210},
          {O, 0x4de830},
          {O, 0x4ddee0},
          {O, 0x4ddf20},
          {O, 0x4de770},
          {O, 0x4df410},
          {W, 0x500910},
          {O, kLitSpawn}}},
        {&zr::kHerdAnimalsBreedAndCull,
         "herd_animals",
         0x4f8e30,
         {0x83, 0xec, 0x24, 0x8d, 0x44, 0x24, 0x1c, 0x8d},
         ri::Conv::kThiscall,
         0,
         50,
         create,
         {{O, kLitCountThree}, {W, kLitCreate}}},
    };
    Begin(g_functions.size());
    // The companies, the ring and the figures below kMostFigures; the random numbers.
    g_parts = {{0xdb7000, 0xdda000}, {0xf13000, 0xf14000}};
    PutSteps();
    WriteJump(kLitAllows, reinterpret_cast<const void *>(&FakeAllows));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitCountThree, reinterpret_cast<const void *>(&FakeCountThree));
    WriteJump(0x4ddd70, reinterpret_cast<const void *>(&FakeStep<0x4ddd70>));
    WriteJump(0x4de210, reinterpret_cast<const void *>(&FakeStep<0x4de210>));
    WriteJump(0x4de830, reinterpret_cast<const void *>(&FakeStep<0x4de830>));
    WriteJump(0x4ddee0, reinterpret_cast<const void *>(&FakeStep<0x4ddee0>));
    WriteJump(0x4ddf20, reinterpret_cast<const void *>(&FakeStep<0x4ddf20>));
    WriteJump(0x4de770, reinterpret_cast<const void *>(&FakeStep<0x4de770>));
    WriteJump(0x4df410, reinterpret_cast<const void *>(&FakeStep<0x4df410>));
    WriteJump(0x500910, reinterpret_cast<const void *>(&FakeStep<0x500910>));
    WriteJump(kLitSpawn, reinterpret_cast<const void *>(&FakeStep<0x4df570>));
    CheckRegistrations();
    HandHerds();
    HandUpdate();
    HandAnimals();
    RandomCases();
    Check(g_movedRuns > 50, "some of the calls with the tables at another place");
    return Finish();
}
