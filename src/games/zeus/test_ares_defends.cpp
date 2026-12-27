// Offline test of games/zeus/ares_defends: the real detours on a copy of the game's address range with fake game
// functions that do what the disassembly of Zeus.exe 2.1.4.0 (SHA256
// 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57) says; one child process per scenario (no game, no
// DLL). The answers of the game's functions that count in al only come with other bits set above it.
//
//   sites     other bytes in the game (here always, the image is moved): nothing hooked
//   off       the setting off: the game's functions with the same arguments and nothing else read or changed
//   walk      Ares goes: the action, the one after it, the answer; on foot; the sound's flag as before
//   sound     no sound of appearing for him on foot, in or outside his turn; the teleport's with the setting off
//   sound_off the sound's part off: on foot, another god's flag kept
//   near      an enemy 5 tiles away or nearer: the game walks already, nothing changed
//   refused   not hostile, not another god, not at another side, not without sanctuary, enemies or target
//   enter     entering again during the fight: on foot, +0x100 set back; other gods and a hostile Ares teleport
//   stays     enemies, but none to pick: he walks on; nobody left, other gods, off: disappears
//   throws    on his way at an enemy within 5 tiles; not farther, hidden, hit already, while he teleports, other gods
//   blocked   100 ticks on the same tile: he teleports
//   keeps     on his way he keeps his enemy; sets out only near the middle of a tile
//   beside    the enemy on a tile he can never go to: the nearest good one within 4 tiles; blocked and throwing while he
//             goes after one (action 0x53); only tiles he can get to
//   dragon    goes with Ares; not with another god, a hidden, disappearing or absent one, nor without enemies
//   switched  off in the middle of the fight: entering again is the game's
//   fault_*   a fault in what is asked: off, the game's own answer
#include "core/diag/guard.h"
#include "core/log.h"
#include "games/zeus/ares_defends.h"
#include "games/zeus/god_appear_sound.h"
#include "games/zeus/limit_tables.h"
#include "games/zeus/site.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using zeus::At;
using zeus::g_imageShift;
using zeus::kFigureTable;

int g_failures = 0;

void Check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++g_failures;
    }
}

constexpr DWORD kImageBase = 0x400000, kImageSize = 0x1211000;
constexpr DWORD aGods = 0xef5dd4, aAres = 0xef5edc, aMonsters = 0xfe43b0, aAppear = 0xef618d, aCurrent = 0xef57ec;
constexpr int kAresFigure = 7, kDragonFigure = 9, kOtherFigure = 11;
constexpr unsigned kDirty = 0xabcdef00; // above al

struct Calls {
    int walk, follow, set, present, nearest, sanctuary, enter, way, chase, route, reach, link;
    void *object, *sanctuaryOf;
    int figure, side, action, after, nearestFor, sea, number, routeOf, reachX, reachY, linkTo;
} g_calls;

unsigned char g_walkAnswer = 0, g_present = 1, g_active = 1;
int g_target = 40, g_distance = 20;
bool g_presentFaults = false, g_setFaults = false;

void Thunk(DWORD address, const void *target)
{
    BYTE *p = At<BYTE>(address);
    p[0] = 0xe9;
    *reinterpret_cast<DWORD *>(p + 1) = reinterpret_cast<DWORD>(target) - reinterpret_cast<DWORD>(p + 5);
}

BYTE *Figure(int n)
{
    return At<BYTE>(kFigureTable) + static_cast<DWORD>(n) * kFigureTable.size;
}

template <typename T> T &Of(int n, DWORD field)
{
    return *reinterpret_cast<T *>(Figure(n) + field);
}

using Enter_fn = void(__fastcall *)(void *, void *, int);
using Walk_fn = unsigned char(__fastcall *)(void *, void *, int, int);
using Way_fn = void(__fastcall *)(void *, void *, int, int);
using Follow_fn = void(__fastcall *)(void *, void *, int);

template <typename F> F Hook(const zeus::Detour *list, int count, const char *name)
{
    for (int i = 0; i < count; ++i) {
        if (std::strcmp(list[i].site->name, name) == 0) {
            return reinterpret_cast<F>(list[i].detour);
        }
    }
    std::printf("  no hook %s\n", name);
    ExitProcess(4);
}

template <typename F> F Ours(const char *name)
{
    int n = 0;
    const zeus::Detour *d = zeus::ares_defends::Detours(&n);
    return Hook<F>(d, n, name);
}

void Enter(int figure)
{
    int n = 0;
    const zeus::Detour *d = zeus::god_appear_sound::Detours(&n);
    Hook<Enter_fn>(d, n, "god_engage_enter")(At<void>(aGods), nullptr, figure);
}

unsigned char Walk(int figure, int side = 9)
{
    return Ours<Walk_fn>("god_walk_check_enemies")(At<void>(aGods), nullptr, figure, side);
}

void Follow(int figure)
{
    Ours<Follow_fn>("dragon_follow_ares")(At<void>(aMonsters), nullptr, figure);
}

void Way(int figure)
{
    Ours<Way_fn>("god_engage_action")(At<void>(aGods), nullptr, figure, 3);
}

void Chase(int figure)
{
    Ours<Way_fn>("god_chase_action")(At<void>(aGods), nullptr, figure, 3);
}

// Every tile of the 226 x 226 map may be gone to; Tile changes one.
constexpr DWORD aPassable = 0x105fe40, aMap = 0xda2f78;

unsigned short &Tile(int x, int y)
{
    return At<unsigned short>(aPassable)[229 + y * 228 + x];
}

// The steps to every tile, as the game's search leaves them: 7, or 0 with g_cut on the far side of x = g_cut.
constexpr DWORD aSteps = 0x1079460;
int g_cut = 0;

int __cdecl FakeReach(int x, int y, int toX, int toY)
{
    ++g_calls.reach;
    g_calls.reachX = x;
    g_calls.reachY = y;
    Check(toX == -2 && toY == -2, "every tile is looked at");
    for (int i = 0; i < 0xcb10; ++i) {
        At<int>(aSteps)[i] = 7; // beside the map as well: only the map's edges keep him off those
    }
    for (int b = 0; b < 226; ++b) {
        for (int a = 0; a < 226; ++a) {
            At<int>(aSteps)[229 + b * 228 + a] = g_cut != 0 && (a < g_cut) != (x < g_cut) ? 0 : 7;
        }
    }
    return 0;
}

void __cdecl FakeLink(int figure, int target)
{
    ++g_calls.link;
    g_calls.linkTo = target;
    Of<short>(figure, 0x82) = static_cast<short>(target);
    Of<BYTE>(target, 0x10c) |= 2;
}

short g_goalX = 0, g_goalY = 0; // the tile he goes to when the game's tick begins

bool g_again = false; // the game's tick of the way: enters the action again (0x4eb43c)
int g_hits = 0; // the game's tick of the way: he meets an enemy

void __fastcall FakeWay(void *object, void *, int figure, int number)
{
    ++g_calls.way;
    g_calls.object = object;
    g_calls.figure = figure;
    g_calls.number = number;
    g_goalX = Of<short>(figure, 0x24);
    g_goalY = Of<short>(figure, 0x26);
    if (g_hits) {
        Of<BYTE>(figure, 0x38) = 5;
    }
    if (g_again) {
        Enter(figure);
    }
}

void __fastcall FakeChase(void *object, void *edx, int figure, int number)
{
    FakeWay(object, edx, figure, number);
    --g_calls.way;
    ++g_calls.chase;
}

void __cdecl FakeRouteRemove(int figure, int)
{
    ++g_calls.route;
    g_calls.routeOf = figure;
}

unsigned __fastcall FakeWalk(void *object, void *, int figure, int side)
{
    ++g_calls.walk;
    g_calls.object = object;
    g_calls.figure = figure;
    g_calls.side = side;
    return kDirty | g_walkAnswer;
}

void __fastcall FakeFollow(void *object, void *, int figure)
{
    ++g_calls.follow;
    g_calls.object = object;
    g_calls.figure = figure;
}

void __fastcall FakeSet(void *object, void *, int figure, int action, int after)
{
    ++g_calls.set;
    g_calls.object = object;
    g_calls.figure = figure;
    g_calls.action = action;
    g_calls.after = after;
    if (g_setFaults) {
        *reinterpret_cast<volatile int *>(0x10) = 1;
    }
    Of<BYTE>(figure, 0x38) = static_cast<BYTE>(action);
    if (action == 0x51) {
        Enter(figure); // 0x4eaf48
    }
}

unsigned __fastcall FakePresent(void *, void *, int sea)
{
    ++g_calls.present;
    g_calls.sea = sea;
    if (g_presentFaults) {
        *reinterpret_cast<volatile int *>(0x10) = 1;
    }
    return kDirty | g_present;
}

int __fastcall FakeNearest(void *, void *, int figure, int sea)
{
    ++g_calls.nearest;
    g_calls.nearestFor = figure;
    g_calls.sea |= sea;
    return g_target;
}

unsigned __fastcall FakeSanctuary(void *object, void *)
{
    ++g_calls.sanctuary;
    g_calls.sanctuaryOf = object;
    return kDirty | g_active;
}

void __fastcall FakeEnter(void *, void *, int figure)
{
    ++g_calls.enter;
    int target = 0;
    if (Of<int>(figure, 0x10c) & 0x400) { // 0x4eafad
        Of<int>(figure, 0x10c) &= ~0x400;
        target = Of<short>(figure, 0x82);
    }
    if (target == 0) {
        target = g_target;
    }
    if (target != 0) {
        Of<short>(figure, 0x82) = static_cast<short>(target);
    }
    if (target == 0) {
        Of<BYTE>(figure, 0x38) = 0xb;
    }
    else if (g_distance > 5) {
        Of<BYTE>(figure, 0x10c) = static_cast<BYTE>((Of<BYTE>(figure, 0x10c) & ~8) | 4);
        *At<BYTE>(aAppear) = 1;
    }
    else {
        Of<BYTE>(figure, 0x10c) &= 0xf3;
    }
}

void PutGod(int n, BYTE which, BYTE action)
{
    std::memset(Figure(n), 0, kFigureTable.size);
    Of<BYTE>(n, 0xa) = 67;
    Of<BYTE>(n, 0xb) = which;
    Of<BYTE>(n, 0xe) = 1;
    Of<BYTE>(n, 0x38) = action;
    Of<int>(n, 0x100) = 77;
    Of<BYTE>(n, 0x10c) = 0xa9; // bits of others, and 8
}

void PutDragon(int follows)
{
    std::memset(Figure(kDragonFigure), 0, kFigureTable.size);
    Of<BYTE>(kDragonFigure, 0xa) = 68;
    Of<BYTE>(kDragonFigure, 0xe) = 1;
    Of<BYTE>(kDragonFigure, 0x38) = 0x12;
    Of<short>(kDragonFigure, 0x68) = static_cast<short>(follows);
}

void Reset()
{
    g_calls = {};
    g_walkAnswer = 0;
    g_present = g_active = 1;
    g_target = 40;
    g_distance = 20;
    *At<BYTE>(aAppear) = 0;
    *At<BYTE>(aAres) = 0;
    PutGod(kAresFigure, 5, 8);
    PutGod(kOtherFigure, 7, 8);
    PutDragon(kAresFigure);
    g_hits = 0;
    g_again = false;
    g_cut = 0;
    std::memset(Figure(40), 0, kFigureTable.size);
    At<int>(aMap)[0] = At<int>(aMap)[1] = 226;
    At<int>(aMap)[2] = 229;
    for (int y = 0; y < 226; ++y) {
        for (int x = 0; x < 226; ++x) {
            Tile(x, y) = 0x10;
        }
    }
}

// Ares on his way at 50,60 with the nearest enemy at x, y.
void OnTheWay(int x, int y)
{
    Reset();
    Of<BYTE>(kAresFigure, 0x38) = 0x51;
    Of<BYTE>(kAresFigure, 0x10c) = 0xa1;
    Of<short>(kAresFigure, 0x14) = 50;
    Of<short>(kAresFigure, 0x16) = 60;
    std::memset(Figure(g_target), 0, kFigureTable.size);
    Of<BYTE>(g_target, 0xe) = 1;
    Of<short>(g_target, 0x14) = static_cast<short>(x);
    Of<short>(g_target, 0x16) = static_cast<short>(y);
}

void Setup()
{
    BYTE *block = static_cast<BYTE *>(VirtualAlloc(nullptr, kImageSize, MEM_COMMIT | MEM_RESERVE,
                                                   PAGE_EXECUTE_READWRITE));
    if (!block) {
        std::printf("cannot allocate the game's address range\n");
        ExitProcess(3);
    }
    g_imageShift = reinterpret_cast<DWORD>(block) - kImageBase;
    Thunk(0x4eba10, reinterpret_cast<void *>(&FakeWalk));
    Thunk(0x533670, reinterpret_cast<void *>(&FakeFollow));
    Thunk(0x4abaf0, reinterpret_cast<void *>(&FakeSet));
    Thunk(0x4ac7c0, reinterpret_cast<void *>(&FakePresent));
    Thunk(0x4ac570, reinterpret_cast<void *>(&FakeNearest));
    Thunk(0x4e9440, reinterpret_cast<void *>(&FakeSanctuary));
    Thunk(0x4eb180, reinterpret_cast<void *>(&FakeWay));
    Thunk(0x588920, reinterpret_cast<void *>(&FakeReach));
    Thunk(0x4e3280, reinterpret_cast<void *>(&FakeLink));
    Thunk(0x4eb7a0, reinterpret_cast<void *>(&FakeChase));
    Thunk(0x4d8990, reinterpret_cast<void *>(&FakeRouteRemove));
    Thunk(0x4eaf90, reinterpret_cast<void *>(&FakeEnter));
    Reset();
}

std::vector<BYTE> Figures()
{
    const BYTE *p = At<BYTE>(kFigureTable);
    return std::vector<BYTE>(p, p + 20 * kFigureTable.size);
}

void Sites()
{
    zeus::ares_defends::Attach();
    Check(!zeus::ares_defends::Attached() && *At<BYTE>(0x4eba10) == 0xe9, "other bytes there: not attached");
}

void Off()
{
    zeus::ares_defends::SetForTest(false);
    const std::vector<BYTE> before = Figures();
    for (int answer = 0; answer < 2; ++answer) {
        g_calls = {};
        g_walkAnswer = static_cast<unsigned char>(answer);
        Check(Walk(kAresFigure) == answer, "the game's answer");
        Check(g_calls.walk == 1 && g_calls.object == At<void>(aGods) && g_calls.figure == kAresFigure &&
                  g_calls.side == 9,
              "the game's function with its arguments");
        Follow(kDragonFigure);
        Check(g_calls.follow == 1 && g_calls.object == At<void>(aMonsters) && g_calls.figure == kDragonFigure,
              "the Dragon: the game's function with its arguments");
        Way(kAresFigure);
        Check(g_calls.way == 1 && g_calls.object == At<void>(aGods) && g_calls.figure == kAresFigure &&
                  g_calls.number == 3,
              "the way: the game's function with its arguments");
        Check(g_calls.set == 0 && g_calls.present == 0 && g_calls.nearest == 0 && g_calls.sanctuary == 0 &&
                  g_calls.route == 0,
              "nothing else asked");
    }
    Check(Figures() == before, "no figure changed");
    Enter(kAresFigure);
    Check(g_calls.enter == 1 && Of<BYTE>(kAresFigure, 0x10c) == ((0xa9 & ~8) | 4) && Of<int>(kAresFigure, 0x100) == 77,
          "entering: the game's teleport kept");
    OnTheWay(52, 60);
    for (int i = 0; i < 200; ++i) {
        Way(kAresFigure);
    }
    Check(g_calls.way == 200 && g_calls.set == 0 && g_calls.nearest == 0 && Of<BYTE>(kAresFigure, 0x10c) == 0xa1,
          "on the way, an enemy near, not moving: only the game's function");
}

void WalkGoes()
{
    zeus::ares_defends::SetForTest(true);
    for (const BYTE action : {static_cast<BYTE>(8), static_cast<BYTE>(9)}) {
        for (const BYTE flag : {static_cast<BYTE>(0), static_cast<BYTE>(1)}) {
            Reset();
            Of<BYTE>(kAresFigure, 0x38) = action;
            *At<BYTE>(aAppear) = flag;
            Check(Walk(kAresFigure) == 1, "answers 1");
            Check(g_calls.walk == 1 && g_calls.set == 1 && g_calls.object == At<void>(aGods) &&
                      g_calls.figure == kAresFigure && g_calls.action == 0x51 && g_calls.after == action,
                  "action 0x51, to go back to the one now");
            Check(g_calls.sanctuaryOf == At<void>(aAres) && g_calls.nearestFor == kAresFigure && g_calls.sea == 0,
                  "Ares's sanctuary, enemies on land, nearest to him");
            Check(g_calls.enter == 1 && Of<BYTE>(kAresFigure, 0x10c) == (0xa9 & ~8), "on foot: neither bit 4 nor 8");
            Check(Of<int>(kAresFigure, 0x100) == 0, "+0x100 set back");
            Check(*At<BYTE>(aAppear) == flag, "the flag of appearing as before");
        }
    }
    Reset();
    g_walkAnswer = 1;
    Check(Walk(kAresFigure) == 1 && g_calls.set == 0 && g_calls.present == 0, "the game went itself: left alone");
}

// The flag as the game finds it at the end of Ares's turn, the sound's part on: set only by a teleport.
unsigned char InTurn(void (*f)())
{
    *At<int>(aCurrent) = kAresFigure;
    zeus::god_appear_sound::BeforeTurn();
    if (f) {
        f();
    }
    const unsigned char flag = *At<BYTE>(aAppear);
    zeus::god_appear_sound::AfterTurn();
    return flag;
}

void Sound()
{
    zeus::god_appear_sound::SetForTest(true);
    zeus::ares_defends::SetForTest(true);
    Check(InTurn([] { Walk(kAresFigure); }) == 0, "he goes on foot in his own turn: no sound of appearing");
    Check(InTurn(nullptr) == 0, "nor in the next turn");
    Of<BYTE>(kAresFigure, 0x38) = 0x51;
    Enter(kAresFigure);
    Check(InTurn(nullptr) == 0, "entered outside his turn: none owed");
    zeus::ares_defends::SetForTest(false);
    Check(InTurn([] { Enter(kAresFigure); }) == 1, "off: the teleport's sound in his turn");
    Enter(kAresFigure);
    Check(InTurn(nullptr) == 1, "off: outside his turn, played in the next one");
}

void SoundOff()
{
    zeus::god_appear_sound::SetForTest(false);
    zeus::ares_defends::SetForTest(true);
    for (const BYTE flag : {static_cast<BYTE>(0), static_cast<BYTE>(1)}) {
        Reset();
        *At<BYTE>(aAppear) = flag;
        Check(Walk(kAresFigure) == 1 && (Of<BYTE>(kAresFigure, 0x10c) & 4) == 0 && *At<BYTE>(aAppear) == flag,
              "the sound's part off: on foot all the same, another god's flag left as it was");
    }
}

void Near()
{
    zeus::ares_defends::SetForTest(true);
    g_distance = 5;
    Check(Walk(kAresFigure) == 1 && Of<BYTE>(kAresFigure, 0x38) == 0x51, "goes");
    Check(Of<BYTE>(kAresFigure, 0x10c) == (0xa9 & 0xf3) && Of<int>(kAresFigure, 0x100) == 77 &&
              *At<BYTE>(aAppear) == 0,
          "near enough: as the game does it");
}

void Refused()
{
    zeus::ares_defends::SetForTest(true);
    const struct {
        const char *what;
        void (*make)();
        int figure, side;
    } cases[] = {
        {"a hostile Ares", [] { *At<BYTE>(aAres) = 1; }, kAresFigure, 9},
        {"called for the other side", [] {}, kAresFigure, 10},
        {"another god", [] {}, kOtherFigure, 9},
        {"not a god", [] { Of<BYTE>(kAresFigure, 0xa) = 66; }, kAresFigure, 9},
        {"a free record", [] { Of<BYTE>(kAresFigure, 0xe) = 0; }, kAresFigure, 9},
        {"a dying one", [] { Of<BYTE>(kAresFigure, 0xe) = 2; }, kAresFigure, 9},
        {"no sanctuary", [] { g_active = 0; }, kAresFigure, 9},
        {"no enemies on land", [] { g_present = 0; }, kAresFigure, 9},
        {"nobody he may pick", [] { g_target = 0; }, kAresFigure, 9},
        {"figure 0", [] { PutGod(0, 5, 8); }, 0, 9},
        {"past the table", [] {}, 2000, 9},
        {"a negative number", [] {}, -1, 9},
    };
    for (const auto &c : cases) {
        Reset();
        c.make();
        const std::vector<BYTE> before = Figures();
        Check(Walk(c.figure, c.side) == 0 && g_calls.walk == 1 && g_calls.set == 0 && Figures() == before, c.what);
    }
}

void EnterAgain()
{
    zeus::ares_defends::SetForTest(true);
    Of<BYTE>(kAresFigure, 0x38) = 0x51;
    *At<int>(aCurrent) = kAresFigure;
    zeus::god_appear_sound::BeforeTurn();
    Enter(kAresFigure);
    zeus::god_appear_sound::AfterTurn();
    Check(Of<BYTE>(kAresFigure, 0x10c) == (0xa9 & ~8) && Of<int>(kAresFigure, 0x100) == 0 && *At<BYTE>(aAppear) == 0,
          "the next enemy: on foot, silent");
    g_target = 0;
    g_present = 0;
    g_calls = {};
    Enter(kAresFigure);
    Check(Of<BYTE>(kAresFigure, 0x38) == 0xb && g_calls.enter == 1 && g_calls.route == 0,
          "nobody left: he disappears as in the game");

    Reset();
    PutGod(kOtherFigure, 4, 0x51);
    Enter(kOtherFigure);
    Check((Of<BYTE>(kOtherFigure, 0x10c) & 4) != 0 && Of<int>(kOtherFigure, 0x100) == 77, "another god teleports");

    Reset();
    *At<BYTE>(aAres) = 1;
    Of<BYTE>(kAresFigure, 0x38) = 0x51;
    Enter(kAresFigure);
    Check((Of<BYTE>(kAresFigure, 0x10c) & 4) != 0 && Of<int>(kAresFigure, 0x100) == 77, "a hostile Ares teleports");
}

// Enemies are there, but none he may pick now.
void Stays()
{
    zeus::ares_defends::SetForTest(true);
    Of<BYTE>(kAresFigure, 0x38) = 0x51;
    g_target = 0;
    Enter(kAresFigure);
    Check(Of<BYTE>(kAresFigure, 0x38) == 8 && g_calls.enter == 0 && g_calls.route == 1 &&
              g_calls.routeOf == kAresFigure && *At<BYTE>(aAppear) == 0,
          "he walks on, his way to the last one given up; the game's function left out");
    Reset();
    PutGod(kOtherFigure, 4, 0x51);
    g_target = 0;
    Enter(kOtherFigure);
    Check(Of<BYTE>(kOtherFigure, 0x38) == 0xb && g_calls.enter == 1, "another god disappears");
    Reset();
    zeus::ares_defends::SetForTest(false);
    Of<BYTE>(kAresFigure, 0x38) = 0x51;
    g_target = 0;
    Enter(kAresFigure);
    Check(Of<BYTE>(kAresFigure, 0x38) == 0xb && g_calls.enter == 1, "off: he disappears as in the game");
}

// What he does on his way: throws at an enemy within 5 tiles.
void Throws()
{
    zeus::ares_defends::SetForTest(true);
    const int within[][2] = {{55, 60}, {45, 60}, {50, 65}, {50, 55}, {55, 65}, {50, 60}, {45, 55}};
    for (const auto &p : within) {
        OnTheWay(p[0], p[1]);
        Way(kAresFigure);
        Check(g_calls.way == 1 && g_calls.set == 1 && g_calls.action == 0x52 && g_calls.after == 0x51 &&
                  g_calls.figure == kAresFigure && g_calls.object == At<void>(aGods) &&
                  Of<short>(kAresFigure, 0x82) == g_target,
              "within 5 tiles: throws at it, then goes on");
        Check(g_calls.link == 1 && (Of<BYTE>(g_target, 0x10c) & 2) != 0, "the target knows");
    }
    const int beyond[][2] = {{56, 60}, {44, 60}, {50, 66}, {50, 54}};
    for (const auto &p : beyond) {
        OnTheWay(p[0], p[1]);
        Way(kAresFigure);
        Check(g_calls.way == 1 && g_calls.set == 0, "6 tiles away: walks on");
    }
    for (int step = 0; step <= 15; ++step) {
        OnTheWay(52, 60);
        Of<BYTE>(kAresFigure, 0x39) = static_cast<BYTE>(step);
        Way(kAresFigure);
        Check(g_calls.set == (step <= 1 || step >= 14), "only near the middle of a tile");
    }
    OnTheWay(52, 60);
    g_hits = 1;
    Way(kAresFigure);
    Check(g_calls.set == 0, "he hits one he met: no throw");
    OnTheWay(52, 60);
    Of<BYTE>(g_target, 0x65) = 1;
    Way(kAresFigure);
    Check(g_calls.set == 0, "a hidden one: not");
    for (const BYTE bit : {static_cast<BYTE>(4), static_cast<BYTE>(8)}) {
        OnTheWay(52, 60);
        Of<BYTE>(kAresFigure, 0x10c) |= bit;
        Way(kAresFigure);
        Check(g_calls.set == 0, "not while he teleports");
    }
    OnTheWay(52, 60);
    *At<BYTE>(aAres) = 1;
    Way(kAresFigure);
    Check(g_calls.way == 1 && g_calls.set == 0, "a hostile Ares: the game's way");
    OnTheWay(52, 60);
    PutGod(kOtherFigure, 12, 0x51);
    Of<short>(kOtherFigure, 0x14) = 52;
    Of<short>(kOtherFigure, 0x16) = 60;
    Way(kOtherFigure);
    Check(g_calls.set == 0, "another god: the game's way");
}

// On the same tile for 100 ticks: teleports.
void Blocked()
{
    zeus::ares_defends::SetForTest(true);
    OnTheWay(80, 60);
    for (int i = 0; i < 100; ++i) {
        Way(kAresFigure);
    }
    Check((Of<BYTE>(kAresFigure, 0x10c) & 4) == 0 && *At<BYTE>(aAppear) == 0, "100 ticks: not yet");
    Way(kAresFigure);
    Check(Of<BYTE>(kAresFigure, 0x10c) == (0xa1 | 4) && *At<BYTE>(aAppear) == 1, "then he teleports, with its sound");
    Of<BYTE>(kAresFigure, 0x10c) = 0xa1;
    *At<BYTE>(aAppear) = 0;
    for (int i = 0; i < 1000; ++i) {
        if (i % 90 == 0) {
            ++Of<short>(kAresFigure, i % 180 ? 0x14 : 0x16);
            Of<short>(g_target, 0x14) = static_cast<short>(Of<short>(kAresFigure, 0x14) + 20);
        }
        Way(kAresFigure);
    }
    Check((Of<BYTE>(kAresFigure, 0x10c) & 4) == 0 && *At<BYTE>(aAppear) == 0, "he moves: never");
}

// Looks for a way to a tile that nobody of his kind can go to: the nearest good one within 4 tiles instead.
void Keeps()
{
    zeus::ares_defends::SetForTest(true);
    OnTheWay(90, 60);
    Of<short>(kAresFigure, 0x82) = 33;
    g_again = true;
    Way(kAresFigure);
    Check(g_calls.enter == 1 && Of<short>(kAresFigure, 0x82) == 33 && (Of<int>(kAresFigure, 0x10c) & 0x400) == 0 &&
              (Of<BYTE>(kAresFigure, 0x10c) & 12) == 0,
          "looks again on his way: the same enemy, on foot");
    OnTheWay(90, 60);
    Of<short>(kAresFigure, 0x82) = 33;
    g_target = 0;
    g_again = true;
    Way(kAresFigure);
    Check(g_calls.enter == 1 && Of<BYTE>(kAresFigure, 0x38) == 0x51 && Of<short>(kAresFigure, 0x82) == 33,
          "none may be picked now, but he has one: goes on");
    OnTheWay(90, 60);
    g_again = true;
    Way(kAresFigure);
    Check(Of<short>(kAresFigure, 0x82) == g_target, "his is gone: the nearest");
    OnTheWay(90, 60);
    g_target = 0;
    g_again = true;
    Way(kAresFigure);
    Check(g_calls.enter == 0 && Of<BYTE>(kAresFigure, 0x38) == 8 && (Of<int>(kAresFigure, 0x10c) & 0x400) == 0,
          "his is gone, and none may be picked now: walks on");
    OnTheWay(90, 60);
    Of<short>(kAresFigure, 0x14) = Of<short>(0, 0x14);
    Of<short>(kAresFigure, 0x16) = Of<short>(0, 0x16);
    g_target = 0;
    Way(kAresFigure);
    Check(g_calls.link == 0 && g_calls.set == 0, "none may be picked now: nothing thrown at figure 0's place");
    OnTheWay(90, 60);
    Of<short>(kAresFigure, 0x82) = 33;
    Enter(kAresFigure);
    Check(Of<short>(kAresFigure, 0x82) == g_target, "entered in another way: the nearest");
    OnTheWay(90, 60);
    PutGod(kOtherFigure, 12, 0x51);
    Of<short>(kOtherFigure, 0x82) = 33;
    g_again = true;
    Way(kOtherFigure);
    Check(Of<short>(kOtherFigure, 0x82) == g_target, "another god: the nearest, as in the game");
    zeus::ares_defends::SetForTest(false);
    OnTheWay(90, 60);
    Of<short>(kAresFigure, 0x82) = 33;
    g_again = true;
    Way(kAresFigure);
    Check(Of<short>(kAresFigure, 0x82) == g_target, "off: the nearest, as in the game");
    zeus::ares_defends::SetForTest(true);
    for (int step = 0; step <= 15; ++step) {
        Reset();
        Of<BYTE>(kAresFigure, 0x39) = static_cast<BYTE>(step);
        Check(Walk(kAresFigure) == (step <= 1 || step >= 14), "he sets out near the middle of a tile");
    }
    Reset();
    Of<BYTE>(g_target, 0x65) = 1;
    Check(Walk(kAresFigure) == 0 && g_calls.set == 0, "only a hidden one: he walks on");
}

void Goal(BYTE action, short x, short y)
{
    OnTheWay(90, 90);
    Of<BYTE>(kAresFigure, 0x38) = action;
    Of<BYTE>(kAresFigure, 0x72) = 3;
    Of<short>(kAresFigure, 0x24) = x;
    Of<short>(kAresFigure, 0x26) = y;
}

void Bad(int x, int y, int ring)
{
    for (int b = y - ring; b <= y + ring; ++b) {
        for (int a = x - ring; a <= x + ring; ++a) {
            if (a >= 0 && b >= 0) {
                Tile(a, b) = 0xfee3; // every bit but the ones asked for
            }
        }
    }
}

void Go(BYTE action, int figure = kAresFigure)
{
    if (action == 0x51) {
        Way(figure);
    }
    else {
        Chase(figure);
    }
}

void Beside()
{
    zeus::ares_defends::SetForTest(true);
    for (const BYTE action : {static_cast<BYTE>(0x51), static_cast<BYTE>(0x53)}) {
        Goal(action, 80, 60);
        Go(action);
        Check(g_goalX == 80 && g_goalY == 60, "a good tile: kept");
        Check((action == 0x51 ? g_calls.way : g_calls.chase) == 1 && g_calls.way + g_calls.chase == 1 &&
                  g_calls.object == At<void>(aGods) && g_calls.number == 3,
              "the game's own tick, once");
        for (const unsigned short bit : {0x4, 0x8, 0x10, 0x100}) {
            Goal(action, 80, 60);
            Tile(80, 60) = bit;
            Go(action);
            Check(g_goalX == 80 && g_goalY == 60, "each of the bits makes a tile good");
        }
        for (int ring = 0; ring < 4; ++ring) {
            Goal(action, 80, 60); // he is at 50,60: straight to the west of it
            Bad(80, 60, ring);
            Go(action);
            Check(g_goalX == 80 - ring - 1 && g_goalY == 60, "the nearest ring with a good tile, its tile nearest to him");
        }
        Goal(action, 80, 60);
        Bad(80, 60, 0);
        g_cut = 80; // his side: x below 80
        Go(action);
        Check(g_goalX == 79 && g_goalY == 60 && g_calls.reach == 1 && g_calls.reachX == 50 && g_calls.reachY == 60,
              "the search begins where he is");
        Goal(action, 80, 60);
        g_cut = 78;
        Go(action);
        Check(g_goalX == 77 && g_goalY == 60, "a good tile he can't get to: the nearest one he can");
        Goal(action, 80, 60);
        g_cut = 76;
        Go(action);
        Check(g_goalX == 80 && g_goalY == 60, "no tile within 4 that he can get to: the game's way");
        Goal(action, 80, 60);
        Bad(80, 60, 4);
        Go(action);
        Check(g_goalX == 80 && g_goalY == 60, "none within 4 tiles: the game's way (it teleports)");
        Goal(action, 80, 60);
        Bad(80, 60, 2);
        Tile(81, 62) = 0x10;
        Go(action);
        Check(g_goalX == 81 && g_goalY == 62, "the only good one of its ring");
        Goal(action, 0, 0);
        Bad(0, 0, 1);
        Tile(-1, 0) = Tile(-1, 1) = Tile(0, -1) = Tile(1, -1) = 0x10;
        Go(action);
        Check(g_goalX == 2 && g_goalY == 2, "a corner of the map: nothing outside it");
        Goal(action, 225, 225);
        Bad(225, 225, 1);
        Tile(226, 225) = Tile(226, 224) = Tile(225, 226) = Tile(224, 226) = 0x10;
        Go(action);
        Check(g_goalX == 223 && g_goalY == 223, "the other corner");
        Goal(action, 80, 60);
        Bad(80, 60, 0);
        Of<short>(kAresFigure, 0x3a) = 12;
        Go(action);
        Check(g_goalX == 80, "he has his way already: kept");
        Goal(action, 80, 60);
        Bad(80, 60, 0);
        Of<BYTE>(kAresFigure, 0x72) = 2;
        Go(action);
        Check(g_goalX == 80, "another kind of way: kept");
        for (const BYTE bit : {static_cast<BYTE>(4), static_cast<BYTE>(8)}) {
            Goal(action, 80, 60);
            Bad(80, 60, 0);
            Of<BYTE>(kAresFigure, 0x10c) |= bit;
            Go(action);
            Check(g_goalX == 80, "he teleports: kept");
        }
        Goal(action, 80, 60);
        Bad(80, 60, 0);
        *At<BYTE>(aAres) = 1;
        Go(action);
        Check(g_goalX == 80, "a hostile Ares: kept");
        Goal(action, 80, 60);
        Bad(80, 60, 0);
        PutGod(kOtherFigure, 12, action);
        Of<BYTE>(kOtherFigure, 0x72) = 3;
        Of<short>(kOtherFigure, 0x24) = 80;
        Of<short>(kOtherFigure, 0x26) = 60;
        Go(action, kOtherFigure);
        Check(g_goalX == 80, "another god: kept");
        zeus::ares_defends::SetForTest(false);
        Goal(action, 80, 60);
        Bad(80, 60, 0);
        Go(action);
        Check(g_goalX == 80 && g_calls.nearest == 0 && g_calls.set == 0, "off: kept");
        zeus::ares_defends::SetForTest(true);
    }
    Goal(0x53, 80, 60);
    for (int i = 0; i < 101; ++i) {
        Chase(kAresFigure);
    }
    Check(g_calls.set == 1 && g_calls.action == 0x51 && Of<BYTE>(kAresFigure, 0x38) == 0x51 &&
              (Of<BYTE>(kAresFigure, 0x10c) & 12) == 4 && *At<BYTE>(aAppear) == 1,
          "blocked while he goes after one: teleports, back in the action that does");
    Goal(0x53, 80, 60);
    for (int i = 0; i < 100; ++i) {
        Chase(kAresFigure);
    }
    g_target = 0;
    Chase(kAresFigure);
    Check(Of<BYTE>(kAresFigure, 0x38) == 8 && (Of<BYTE>(kAresFigure, 0x10c) & 12) == 0,
          "blocked, and none may be picked now: walks on");
    OnTheWay(54, 60);
    Of<BYTE>(kAresFigure, 0x38) = 0x53;
    Chase(kAresFigure);
    Check(g_calls.set == 1 && g_calls.action == 0x52, "going after one, another within 5 tiles: throws");
}

void Dragon()
{
    zeus::ares_defends::SetForTest(true);
    Follow(kDragonFigure);
    Check(g_calls.follow == 0 && g_calls.set == 1 && g_calls.object == At<void>(aMonsters) &&
              g_calls.figure == kDragonFigure && g_calls.action == 0xf && g_calls.after == 0x10 &&
              g_calls.nearestFor == kDragonFigure,
          "it goes: action 0xf, then 0x10; the game's following not run after it");
    const struct {
        const char *what;
        void (*make)();
        int figure;
    } cases[] = {
        {"follows another god", [] { PutDragon(kOtherFigure); }, kDragonFigure},
        {"follows nobody", [] { PutDragon(0); }, kDragonFigure},
        {"a number of a figure that cannot be", [] { PutDragon(-5); }, kDragonFigure},
        {"a hostile Ares", [] { *At<BYTE>(aAres) = 1; }, kDragonFigure},
        {"Ares hidden", [] { Of<BYTE>(kAresFigure, 0x65) = 1; }, kDragonFigure},
        {"Ares disappears (4)", [] { Of<BYTE>(kAresFigure, 0x38) = 4; }, kDragonFigure},
        {"Ares disappears (0xb)", [] { Of<BYTE>(kAresFigure, 0x38) = 0xb; }, kDragonFigure},
        {"Ares helps elsewhere (0xf)", [] { Of<BYTE>(kAresFigure, 0x38) = 0xf; }, kDragonFigure},
        {"Ares with the army (0x22)", [] { Of<BYTE>(kAresFigure, 0x38) = 0x22; }, kDragonFigure},
        {"Ares helps elsewhere (0x35)", [] { Of<BYTE>(kAresFigure, 0x38) = 0x35; }, kDragonFigure},
        {"Ares gone", [] { Of<BYTE>(kAresFigure, 0xe) = 0; }, kDragonFigure},
        {"no enemies", [] { g_present = 0; }, kDragonFigure},
        {"nobody it may pick", [] { g_target = 0; }, kDragonFigure},
        {"no sanctuary", [] { g_active = 0; }, kDragonFigure},
        {"not a monster", [] { Of<BYTE>(kDragonFigure, 0xa) = 66; }, kDragonFigure},
    };
    for (const auto &c : cases) {
        Reset();
        c.make();
        const std::vector<BYTE> before = Figures();
        Follow(c.figure);
        Check(g_calls.follow == 1 && g_calls.set == 0 && Figures() == before, c.what);
    }
    for (const BYTE action : {static_cast<BYTE>(8), static_cast<BYTE>(0xe), static_cast<BYTE>(0x36),
                              static_cast<BYTE>(0x51)}) {
        Reset();
        Of<BYTE>(kAresFigure, 0x38) = action;
        Follow(kDragonFigure);
        Check(g_calls.set == 1, "goes while Ares walks or fights");
    }
}

void Switched()
{
    zeus::ares_defends::SetForTest(true);
    Check(Walk(kAresFigure) == 1, "he goes");
    zeus::ares_defends::SetForTest(false);
    Of<int>(kAresFigure, 0x100) = 51;
    Enter(kAresFigure);
    Check((Of<BYTE>(kAresFigure, 0x10c) & 4) != 0 && Of<int>(kAresFigure, 0x100) == 51, "off: the game's teleport");
    zeus::ares_defends::SetForTest(true);
    Enter(kAresFigure);
    Check((Of<BYTE>(kAresFigure, 0x10c) & 4) == 0 && Of<int>(kAresFigure, 0x100) == 0, "on again: on foot");
}

void FaultAsking()
{
    zeus::ares_defends::SetForTest(true);
    g_presentFaults = true;
    Check(Walk(kAresFigure) == 0 && g_calls.set == 0, "a fault while asking: the game's own answer");
    g_presentFaults = false;
    g_calls = {};
    Check(Walk(kAresFigure) == 0 && g_calls.walk == 1 && g_calls.present == 0, "off afterwards");
    Follow(kDragonFigure);
    Check(g_calls.follow == 1 && g_calls.set == 0, "the Dragon as in the game too");
}

void FaultGoing()
{
    zeus::ares_defends::SetForTest(true);
    g_setFaults = true;
    Check(Walk(kAresFigure) == 1, "a fault while the action changes: he does nothing more this tick");
    g_setFaults = false;
    g_calls = {};
    Check(Walk(kAresFigure) == 0 && g_calls.set == 0, "off afterwards");
}

void FaultDragon()
{
    zeus::ares_defends::SetForTest(true);
    g_presentFaults = true;
    Follow(kDragonFigure);
    Check(g_calls.follow == 1 && g_calls.set == 0, "a fault while asking: the game's following");
}

struct Scenario {
    const char *name;
    void (*run)();
};

const Scenario kScenarios[] = {
    {"sites", &Sites},       {"off", &Off},           {"walk", &WalkGoes},
    {"sound", &Sound},       {"sound_off", &SoundOff}, {"near", &Near},         {"refused", &Refused},   {"enter", &EnterAgain},
    {"stays", &Stays},       {"throws", &Throws},     {"blocked", &Blocked},
    {"keeps", &Keeps}, {"beside", &Beside}, {"dragon", &Dragon},     {"switched", &Switched}, {"fault_asking", &FaultAsking},
    {"fault_going", &FaultGoing}, {"fault_dragon", &FaultDragon},
};

} // namespace

int main(int argc, char **argv)
{
    if (argc >= 2) {
        for (const Scenario &s : kScenarios) {
            if (std::strcmp(argv[1], s.name) == 0) {
                DeleteFileA("test_ares_defends.log");
                core_log_open(GetModuleHandleW(nullptr), "test_ares_defends.log");
                core::diag::InstallExceptionLog();
                Setup();
                s.run();
                return g_failures ? 1 : 0;
            }
        }
        std::printf("unknown scenario %s\n", argv[1]);
        return 2;
    }
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    int failed = 0;
    for (const Scenario &s : kScenarios) {
        std::printf("%s\n", s.name);
        std::fflush(stdout);
        char cmd[MAX_PATH + 64];
        std::snprintf(cmd, sizeof(cmd), "\"%s\" %s", self, s.name);
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        DWORD code = 99;
        if (CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 30000);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        }
        if (code != 0) {
            std::printf("  scenario %s FAILED (exit code %lu)\n", s.name, code);
            ++failed;
        }
    }
    std::printf("RESULT: %s (%d scenario(s) failed)\n", failed ? "FAIL" : "PASS", failed);
    return failed ? 1 : 0;
}
