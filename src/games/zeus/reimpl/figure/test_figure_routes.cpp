// Offline test of games/zeus/reimpl/figure/figure_routes (0x4d8990, 0x4d8b10, 0x4d9750, 0x4e3220, 0x4cc850, 0x4d1ef0)
// and figure/company_orders (0x4df410, 0x4ef770, 0x569e10), against what the disassembly of Zeus.exe 2.1.4.0 says they
// do, on a copy of the game's address range with fake callees (no game, no DLL). The test places its data at addresses
// it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax (0x4cc850 and 0x4df410 leave the
// caller's on some paths), all of the copy's memory, the callees' calls in order with the figure as it is then, only
// declared bytes written, every branch mark reached; some of the states also with the tables at another place, and
// there with more figures and routes than the game has room for (test_moved_tables.h). This checks our code against
// our reading of the original; that it is the same as the original is shown by the comparison with the exe's own code
// and in the game.
#include "games/zeus/reimpl/figure/company_orders.h"
#include "games/zeus/reimpl/figure/figure_routes.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitRemove = 0x4d8990, kLitDirection = 0x58cff0, kLitTileRemove = 0x4dca70, kLitTileAdd = 0x4dc860;
constexpr u32 kLitDelta = 0x4d98e0, kLitStepY = 0x4d9b00, kLitStepX = 0x4d9b40, kLitFreeTile = 0x461c20;
constexpr u32 kLitHostile = 0x4ede40, kLitRelease = 0x4ef0f0;
constexpr u32 kLitGrid = 0xd0d878, kLitGridTiles = 228 * 228;                       // the first figure of every tile
constexpr u32 kLitRowBase = 0xda24b0, kLitRowTo = 0xda2840, kLitRowFrom = 0xda2bd0; // a dword for each row
constexpr u32 kLitWidth = 0xda2f78, kLitHeight = 0xda2f7c, kLitStart = 0xda2f80;    // the map's
constexpr u32 kLitHostiles = 0xfeb084, kLitIntruders = 0xef57d4;

enum Fn { kRemove, kDirection, kMove, kPlace, kHeads, kDest, kTimers, kGod, kNibble };
enum Tables { kHome, kMoved, kGrown };

// --- the fakes. The models call them too, while the tables are where the game has them.

u32 Tag(u32 n) // for Hash: no two callees answer the same
{
    return n * 0x10001u;
}

int __cdecl FakeRouteRemove(int figure, int second)
{
    const u32 f = static_cast<u32>(figure);
    Record(kLitRemove, 0, f, static_cast<u32>(second), FigureNow<u8>(f, 0x11), FigureNow<u8>(f, 0x38));
    u32 orders = 0; // the companies as they are when it is called
    for (u32 n = 0; n < 100; ++n) {
        orders = orders * 31 + ArmyNow<u8>(n, 0x93);
        orders = orders * 31 + ArmyNow<u8>(n, 0x66);
        orders = orders * 31 + ArmyNow<u32>(n, 0x54);
        orders = orders * 31 + ArmyNow<u16>(n, 0x50);
        orders = orders * 31 + ArmyNow<u32>(n, 0x5c);
        orders = orders * 31 + ArmyNow<u16>(n, 0x64);
    }
    Record(kLitRemove, orders, FigureNow<u32>(f, 0x24), FigureNow<u32>(f, 0x2c), FigureNow<u32>(f, 0x14c));
    const s16 route = static_cast<s16>(FigureNow<u16>(f, 0x3a));
    if (route > 0) {
        volatile u16 &owner = Now<u16>(kLitOwners, static_cast<u32>(route) * 2);
        if (static_cast<s16>(owner) == figure) {
            owner = 0;
        }
        FigureNow<u16>(f, 0x3a) = 0;
    }
    return static_cast<int>(Hash(f, Tag(1))); // the original's is the figure's number
}

int __cdecl FakeDirection(int x1, int y1, int x2, int y2)
{
    Record(kLitDirection, 0, static_cast<u32>(x1), static_cast<u32>(y1), static_cast<u32>(x2), static_cast<u32>(y2));
    const u32 table[3][3] = {{7, 6, 5}, {0, 8, 4}, {1, 2, 3}}; // x to the left, the same, to the right
    const int column = x2 < x1 ? 0 : x2 == x1 ? 1 : 2, row = y2 < y1 ? 0 : y2 == y1 ? 1 : 2;
    return static_cast<int>(AlIn(Hash(static_cast<u32>(x1 * 3 + y2), Tag(2)), table[column][row]));
}

void RecordPlace(u32 who, u32 f)
{
    Record(who, 0, f, FigureNow<u32>(f, 0x20), FigureNow<u32>(f, 0x14), FigureNow<u8>(f, 0x40));
}
// The figure before f on its tile, or the last one there (0: f is the first one, or nobody is there).
u32 Before(u32 f, u32 head)
{
    u32 p = head;
    for (int k = 0; k < 8 && p > 0 && p < g_figures && p != f; ++k) {
        const u32 next = FigureNow<u16>(p, 8);
        if (next == f || next == 0) {
            return p;
        }
        p = next;
    }
    return 0;
}
int __cdecl FakeTileRemove(int figure)
{
    const u32 f = static_cast<u32>(figure);
    RecordPlace(kLitTileRemove, f);
    const u32 tile = FigureNow<u32>(f, 0x20);
    if (tile < kLitGridTiles) {
        const u32 at = kLitGrid + tile * 2, head = Rd<u16>(at), before = Before(f, head);
        const u16 next = FigureNow<u16>(f, 8);
        if (head != 0 && head == f) {
            Wr<u16>(at, next);
            FigureNow<u16>(f, 8) = 0;
        }
        else if (before != 0 && FigureNow<u16>(before, 8) == f) {
            FigureNow<u16>(before, 8) = next;
            FigureNow<u16>(f, 8) = 0;
        }
    }
    return static_cast<int>(Hash(f, Tag(3)));
}
int __cdecl FakeTileAdd(int figure)
{
    const u32 f = static_cast<u32>(figure);
    RecordPlace(kLitTileAdd, f);
    const u32 tile = FigureNow<u32>(f, 0x20);
    if (tile < kLitGridTiles) {
        const u32 at = kLitGrid + tile * 2, head = Rd<u16>(at), before = Before(f, head);
        if (head == 0) {
            Wr<u16>(at, static_cast<u16>(f));
            FigureNow<u16>(f, 8) = 0;
        }
        else if (before != 0) {
            FigureNow<u16>(before, 8) = static_cast<u16>(f);
        }
        if (Hash(tile, Tag(4)) % 4 == 0) { // nobody can stand there
            FigureNow<u8>(f, 0x0e) = 2;
        }
    }
    return static_cast<int>(Hash(f, Tag(5)));
}

// One step along the line, as the three callees take it.
void RecordStep(u32 who, u32 f)
{
    Record(who, FigureNow<u8>(f, 0x1c), f, FigureNow<u32>(f, 0x52), FigureNow<u32>(f, 0x56), FigureNow<u32>(f, 0x4a));
}
int __cdecl FakeDelta(int figure)
{
    const u32 f = static_cast<u32>(figure);
    RecordStep(kLitDelta, f);
    const bool alongX = FigureNow<u8>(f, 0x58) == 1;
    const u32 longerAt = alongX ? 0x52 : 0x54, shorterAt = alongX ? 0x54 : 0x52;
    const u32 longer = FigureNow<u16>(f, longerAt), shorter = FigureNow<u16>(f, shorterAt);
    const u32 error = FigureNow<u16>(f, 0x56);
    const u32 less = (error & 0x8000u) != 0 ? 0 : longer;
    FigureNow<u16>(f, 0x56) = static_cast<u16>(error + 2 * (shorter - less));
    FigureNow<u16>(f, longerAt) = static_cast<u16>(longer - 1);
    return static_cast<int>(Hash(f, Tag(6)));
}
void Toward(u32 f, u32 at, u32 goal)
{
    const s16 here = static_cast<s16>(FigureNow<u16>(f, at)), there = static_cast<s16>(FigureNow<u16>(f, goal));
    if (here != there) {
        FigureNow<u16>(f, at) = static_cast<u16>(here < there ? here + 1 : here - 1);
    }
}
int __cdecl FakeStepY(int figure)
{
    RecordStep(kLitStepY, static_cast<u32>(figure));
    Toward(static_cast<u32>(figure), 0x4c, 0x50);
    return static_cast<int>(Hash(static_cast<u32>(figure), Tag(7)));
}
int __cdecl FakeStepX(int figure)
{
    RecordStep(kLitStepX, static_cast<u32>(figure));
    Toward(static_cast<u32>(figure), 0x4a, 0x4e);
    return static_cast<int>(Hash(static_cast<u32>(figure), Tag(8)));
}

const u32 *g_found = nullptr; // what a hand-written case has it find
u32 g_goer = 0;               // the figure it is asked for, which it is not told
void FreeTile(u32 &x, u32 &y)
{
    Record(kLitFreeTile, 0, x, y);
    Record(kLitFreeTile, 0, FigureNow<u32>(g_goer, 0x24), FigureNow<u32>(g_goer, 0x2c),
           FigureNow<u32>(g_goer, 0x14c), FigureNow<u16>(g_goer, 0x3a));
    const u32 h = Hash(x, y ^ Tag(9));
    if (g_found) {
        x = g_found[0];
        y = g_found[1];
    }
    else if (h % 4 != 0) { // else the tile itself is free
        x = h;
        y = Hash(h, 1);
    }
}
int __cdecl FakeFreeTile(u32 *x, u32 *y)
{
    // Addresses of the game's: the test's own stack lies where the shift takes them.
    const auto real = [](u32 *p) {
        return reinterpret_cast<u32 *>(reinterpret_cast<DWORD>(p) + core::site::g_imageShift);
    };
    FreeTile(*real(x), *real(y));
    return static_cast<int>(Hash(3, Tag(10)));
}

// The answer is what the test put into the figure's record.
int __thiscall FakeHostile(void *self, int figure)
{
    Record(kLitHostile, Where(self), static_cast<u32>(figure));
    return static_cast<int>(FigureNow<u32>(static_cast<u32>(figure), kStatAnswer));
}
int __thiscall FakeRelease(void *self, int figure)
{
    const u32 f = static_cast<u32>(figure);
    Record(kLitRelease, Where(self), f);
    if ((FigureNow<u8>(f, 0x10c) & 0x10) != 0) {
        u32 p = FigureNow<u16>(f, 0x5c);
        for (int k = 0; k < 5 && p > 0 && p < g_figures; ++k) {
            if (FigureNow<u8>(p, 0x0b) != 0x44) {
                FigureNow<u8>(p, 0x0e) = 2;
            }
            FigureNow<u16>(p, 0x68) = 0;
            p = FigureNow<u16>(p, 0x5c);
        }
    }
    return static_cast<int>(Hash(f, Tag(11)));
}

// --- the models, from what the disassembly means

u32 AxIn(u32 eax, u32 ax)
{
    return (eax & 0xffff0000u) | Opaque(ax & 0xffffu);
}

int ModelRemove(int figure)
{
    const u32 f = static_cast<u32>(figure);
    const s32 route = Rd<s16>(Figure(f, 0x3a));
    if (route >= 1) {
        const u32 owner = Owner(static_cast<u32>(route));
        if (Rd<s16>(owner) == figure) {
            Wr<u16>(owner, 0);
        }
        Wr<u16>(Figure(f, 0x3a), 0);
    }
    return figure;
}

int ModelDirection(int figure)
{
    const u32 f = static_cast<u32>(figure);
    const s32 route = Rd<s16>(Figure(f, 0x3a)), done = Rd<s16>(Figure(f, 0x3c)), steps = Rd<s16>(Figure(f, 0x3e));
    if (route > 0 && done < steps) {
        Wr<u8>(Figure(f, 0x11), Rd<u8>(kLitRoutes + static_cast<u32>(route * 500 + done)));
        return route * 125;
    }
    if (route > 0) {
        const int eax = FakeRouteRemove(figure, 1);
        Wr<u8>(Figure(f, 0x11), 8);
        return eax;
    }
    const int eax = FakeDirection(Rd<s16>(Figure(f, 0x14)), Rd<s16>(Figure(f, 0x16)), Rd<s16>(Figure(f, 0x24)),
                                  Rd<s16>(Figure(f, 0x26)));
    Wr<u8>(Figure(f, 0x11), (eax & 0xff) == 8 ? 8 : 10);
    return eax;
}

void SetTile(u32 f) // from its place, which it has already
{
    const s32 x = Rd<s16>(Figure(f, 0x14)), y = Rd<s16>(Figure(f, 0x16));
    Wr<s32>(Figure(f, 0x20), Rd<s32>(kLitStart) + x + y * 228);
}
int ModelMove(int figure, int steps)
{
    const u32 f = static_cast<u32>(figure);
    FakeTileRemove(figure);
    int arrived = 0;
    for (int left = steps; left > 0; --left) {
        Wr<u8>(Figure(f, 0x1c), static_cast<u8>(std::max(Rd<u8>(Figure(f, 0x1c)) - 1, 0)));
        if (Rd<s16>(Figure(f, 0x52)) + Rd<s16>(Figure(f, 0x54)) <= 0) {
            arrived = 1;
            break;
        }
        FakeDelta(figure);
        const bool alongY = Rd<u8>(Figure(f, 0x58)) == 2;
        const u32 shorter = Figure(f, alongY ? 0x52 : 0x54);
        (alongY ? FakeStepY : FakeStepX)(figure);
        if (Rd<s16>(Figure(f, 0x56)) >= 0) {
            Wr<u16>(shorter, static_cast<u16>(Rd<u16>(shorter) - 1));
            (alongY ? FakeStepX : FakeStepY)(figure);
        }
    }
    for (u32 k = 0; k < 2; ++k) { // x, y
        const s32 tile = Rd<s16>(Figure(f, 0x4a + 2 * k)) / 15, size = Rd<s32>(kLitWidth + 4 * k);
        Wr<u16>(Figure(f, 0x14 + 2 * k), static_cast<u16>(tile < size ? tile : size - 1));
    }
    SetTile(f);
    Wr<u8>(Figure(f, 0x40), 0);
    FakeTileAdd(figure);
    return arrived;
}

int ModelPlace(int figure, int x, int y)
{
    const u32 f = static_cast<u32>(figure);
    FakeTileRemove(figure);
    Wr<u32>(Figure(f, 0x14), (static_cast<u32>(x) & 0xffffu) | (static_cast<u32>(y) << 16));
    SetTile(f);
    return FakeTileAdd(figure);
}

int ModelHeads(u32 eax)
{
    const s32 rows = Rd<s32>(kLitHeight);
    for (s32 row = 0; row < rows; ++row) {
        const u32 r = static_cast<u32>(row) * 4;
        const s32 from = Rd<s32>(kLitRowFrom + r), to = Rd<s32>(kLitRowTo + r);
        const u32 first = Rd<u32>(kLitRowBase + r); // the tile of the row's first column in the map
        eax = static_cast<u32>(from < to ? to - from : to);
        for (s32 k = 0; k < to - from; ++k) {
            const u32 tile = kLitGrid + (first + static_cast<u32>(k)) * 2;
            const u32 head = static_cast<u32>(static_cast<s32>(Rd<s16>(tile)));
            if (head == 0) {
                continue;
            }
            eax = head * 388;
            if (Rd<u8>(Figure(head, 0x0e)) == 0) {
                const u16 next = Rd<u16>(Figure(head, 8));
                Wr<u16>(tile, next);
                eax = AxIn(eax, next);
            }
        }
    }
    return static_cast<int>(eax);
}

int ModelDest(int figure, int x, int y)
{
    const u32 f = static_cast<u32>(figure);
    u32 toX = static_cast<u32>(x), toY = static_cast<u32>(y);
    FreeTile(toX, toY);
    const u32 to = (toX & 0xffffu) | (toY << 16);
    Wr<u32>(Figure(f, 0x2c), Rd<u32>(Figure(f, 0x14)));
    Wr<u32>(Figure(f, 0x24), to);
    Wr<u32>(Figure(f, 0x14c), to);
    return FakeRouteRemove(figure, 1);
}

int ModelTimers(u32 eax)
{
    for (u32 n = 1; n <= 20; ++n) {
        if (Rd<u8>(Army(n, 0)) != 1) {
            continue;
        }
        for (const u32 field : {0x64u, 0x5cu, 0x5eu, 0x50u}) {
            const u32 v = Rd<u16>(Army(n, field));
            eax = AxIn(eax, v == 0 ? 0 : v - 1);
            Wr<u16>(Army(n, field), static_cast<u16>(eax));
        }
        if (Rd<s32>(kLitHostiles) <= 0) {
            Wr<u16>(Army(n, 0x50), 0);
            Wr<u32>(Army(n, 0x5c), 0);
        }
        std::array<s32, 8> men{};
        for (u32 k = 0; k < 8; ++k) {
            men[k] = Rd<s16>(Army(n, 8 + 2 * k));
        }
        const auto action = [](s32 man) { return Rd<u8>(Figure(static_cast<u32>(man), 0x38)); };
        if (std::any_of(men.begin(), men.end(), [&](s32 man) { return action(man) == 5; })) {
            Wr<u16>(Army(n, 0x50), 6);
        }
        eax = static_cast<u32>(men[7]);
        if (Rd<u8>(Army(n, 0x73)) != 0 || Rd<u8>(Army(n, 0x66)) != 0) {
            for (const s32 man : men) {
                const u32 m = static_cast<u32>(man);
                if (man == 0) {
                    continue;
                }
                eax = m * 388;
                if (action(man) >= 3 && action(man) <= 5) {
                    continue;
                }
                if (Rd<u8>(Figure(m, 0x63)) == 0 && Rd<u8>(Army(n, 0x93)) != 0) {
                    Wr<u8>(Figure(m, 0x38), 3);
                    Wr<u8>(Army(n, 0x93), 0);
                    eax = static_cast<u32>(FakeRouteRemove(man, 1));
                }
            }
        }
        else if (Rd<u16>(Army(n, 0x2a)) == 4 && Rd<s32>(kLitIntruders) <= 0) {
            const u16 before = Rd<u16>(Army(n, 0x62));
            eax = AxIn(eax, before);
            Wr<u16>(Army(n, 0x2a), before);
        }
        else if (Rd<u16>(Army(n, 0x2a)) == 4) {
            for (const s32 man : men) {
                eax = static_cast<u32>(man);
                if (man > 0) {
                    const u8 now = action(man);
                    eax = AlIn(eax, now);
                    if (now != 4 && now != 5) {
                        Wr<u8>(Figure(static_cast<u32>(man), 0x38), 0x0c);
                    }
                }
            }
        }
    }
    return static_cast<int>(eax);
}

int ModelGod(void *self, int figure)
{
    u32 eax = static_cast<u32>(FakeHostile(self, figure));
    if ((eax & 0xffu) == 0) {
        return static_cast<int>(eax);
    }
    const u32 god = Rd<u8>(Figure(static_cast<u32>(figure), 0x0b));
    if (god == 6 || god == 10) {
        return FakeRelease(self, figure);
    }
    eax = AlIn(static_cast<u32>(figure) * 97, god);
    if (god != 4 && god != 5) {
        return static_cast<int>(eax);
    }
    const u32 kind = god == 5 ? 10 : 4;
    for (u32 s = 1; s < g_figures; ++s) {
        if (Rd<u8>(Figure(s, 0x0e)) != 1 || Rd<u8>(Figure(s, 0x0a)) != 0x29 || Rd<u8>(Figure(s, 0x38)) == 4) {
            continue;
        }
        const u32 company = static_cast<u32>(static_cast<s32>(Rd<s16>(Figure(s, 0x60))));
        eax = company == 0 ? 0 : kind;
        if (company != 0 && Rd<u8>(Army(company, 0x6a)) == kind) {
            Wr<u8>(Figure(s, 0x38), 3);
            eax = static_cast<u32>(FakeRouteRemove(static_cast<int>(s), 1));
            Wr<u32>(Army(company, 0x54), 0x00ff00ff); // two words
            Wr<u8>(Army(company, 0x66), 1);
        }
    }
    return static_cast<int>(eax);
}

int ModelNibble(int figure, int place, int amount)
{
    const u32 at = Figure(static_cast<u32>(figure), 0x5c), k = static_cast<u32>(place) & 7u;
    std::array<u32, 8> digits{}; // the word has four, the others are 0
    for (u32 i = 0; i < 4; ++i) {
        digits[i] = (static_cast<u32>(Rd<u16>(at)) >> (4 * i)) % 16;
    }
    const s32 sum = static_cast<s32>(digits[k] + static_cast<u32>(amount)); // it wraps
    digits[k] = static_cast<u32>(std::clamp<s32>(sum, 0, 15));
    Wr<u16>(at, static_cast<u16>(digits[0] + digits[1] * 0x10 + digits[2] * 0x100 + digits[3] * 0x1000));
    return static_cast<int>(digits[k] << (4 * k));
}

// --- a case

struct Args {
    int a = 0, b = 0, c = 0;
    u32 self = kNoSelf;
};

std::array<long, 9> g_whole{}; // the random cases that had the whole memory compared (Compare: one in ten)

// more: what it writes outside the records it is made for.
void Case(Fn f, Args g, const char *what = nullptr, const u32 *want = nullptr, Tables tables = kHome,
          std::vector<ri::Region> more = {})
{
    const std::function<int()> ours = [f, g]() -> int {
        switch (f) {
        case kRemove:
            return zr::FigureRouteRemove(g.a);
        case kDirection:
            return zr::FigureRouteNextDirection(g.a);
        case kMove:
            return zr::CrossCountryMove(g.a, g.b);
        case kPlace:
            return zr::FigurePlaceAt(g.a, g.b, g.c);
        case kHeads:
            return zr::TileHeadsDropDead();
        case kDest:
            return zr::FigureDestNearTile(g.a, g.b, g.c);
        case kTimers:
            return zr::CompaniesTimersUpdate();
        case kGod:
            return zr::GodTurnSoldiersBack(Self(g.self), g.a);
        case kNibble:
            break;
        }
        return zr::FigureNibbleAdd(Self(g.self), g.a, g.b, g.c);
    };
    const std::function<int(u32)> model = [f, g](u32 eax) -> int {
        switch (f) {
        case kRemove:
            return ModelRemove(g.a);
        case kDirection:
            return ModelDirection(g.a);
        case kMove:
            return ModelMove(g.a, g.b);
        case kPlace:
            return ModelPlace(g.a, g.b, g.c);
        case kHeads:
            return ModelHeads(eax);
        case kDest:
            return ModelDest(g.a, g.b, g.c);
        case kTimers:
            return ModelTimers(eax);
        case kGod:
            return ModelGod(Self(g.self), g.a);
        case kNibble:
            break;
        }
        return ModelNibble(g.a, g.b, g.c);
    };
    if (tables == kGrown) { // the same fields of the records the game has no room for
        g_figures = 2500;
        g_routes = 1400;
        for (ri::Region w : g_functions[f].writes) {
            if (w.count == 2000 || w.count == 1000) {
                w.count = w.count == 2000 ? g_figures : g_routes;
                more.push_back(w);
            }
        }
    }
    if (!what && g_compared % 10 == 0) {
        ++g_whole[f];
    }
    g_goer = static_cast<u32>(g.a);
    const std::function<int()> elsewhere = [&ours] { return WithMovedTables(ours); };
    Compare(f, tables == kHome ? ours : elsewhere, model, what, want, more);
    g_figures = 2000;
    g_routes = 1000;
}

// --- the states

void ClearAll()
{
    std::memset(Mem(0xd0d000), 0, 0x1a000);
    std::memset(Mem(0xda2000), 0, 0x1000);
    std::memset(Mem(0xdb7000), 0, 0xf27000 - 0xdb7000); // the armies, the figures, the routes, more of them
    std::memset(Mem(0xfeb000), 0, 0x1000);
    g_salt = 0;
}
// Routes for the random cases. (The figures from 2000 on lie where the first 388 of them do.)
void FillRoutes()
{
    Fill(kLitRoutes, 1000 * 500);
    Fill(Route(1020, 0), 380 * 500);
}

Tables TablesFor(int e)
{
    return e % 50 == 0 ? kGrown : e % 50 == 1 ? kMoved : kHome;
}
int AnyFigure(Tables t)
{
    return t == kGrown ? Pick({2000, 2499, Rnd(2000, 2499), Rnd(1, 1999)}) : Pick({0, 1, 1999, Rnd(0, 1999)});
}
// Most have a route and own it. Beyond the game's own only those whose owners' words are nothing else's.
void GiveRoute(int figure, Tables t)
{
    const int route = t == kGrown ? Rnd(1020, 1399) : Pick({1, 999, Rnd(1, 999), Rnd(1, 999), 0, -1, -32768});
    Wr<s16>(Figure(static_cast<u32>(figure), 0x3a), static_cast<s16>(route));
    if (route >= 0) {
        const int other = Pick({0, figure ^ 1, -1, 1999});
        Wr<s16>(Owner(static_cast<u32>(route)), static_cast<s16>(OneIn(3) ? other : figure));
    }
}
int AnyMan(Tables t)
{
    return t == kGrown ? Rnd(2400, 2499) : OneIn(20) ? 1999 : Rnd(1, 40);
}

void RandomDirection(int figure, Tables t)
{
    const u32 f = static_cast<u32>(figure);
    const int steps = Pick({0, 1, 2, 499, 500, Rnd(0, 500), -1, -32768, 32767});
    const int done = Pick({0, steps - 1, steps, steps + 1, Rnd(0, 499), Rnd(0, 499)});
    const int least = OneIn(4) ? -1 : 0; // the byte before the route's first
    Wr<s16>(Figure(f, 0x3e), static_cast<s16>(steps));
    Wr<s16>(Figure(f, 0x3c), static_cast<s16>(std::clamp(done, least, 499)));
    const u32 place = static_cast<u32>(Pick({0, 0x7fff, 0x8000, Rnd(0, 227)})) * 0x10001u;
    Wr<u32>(Figure(f, 0x14), OneIn(3) ? static_cast<u32>(g_rng()) : place);
    Wr<u32>(Figure(f, 0x24), Rd<u32>(Figure(f, 0x14)) + static_cast<u32>(Pick({0, 0, 1, 0x10000, -1})));
    Case(kDirection, {figure}, nullptr, nullptr, t);
}
void RandomDest(int figure, Tables t)
{
    const auto high = [] { return OneIn(2) ? 0u : static_cast<u32>(g_rng()) << 16; };
    const int x = static_cast<int>(high() | static_cast<u32>(Rnd(0, 227)));
    const int y = static_cast<int>(high() | static_cast<u32>(Rnd(0, 227)));
    Case(kDest, {figure, x, OneIn(8) ? -1 : y}, nullptr, nullptr, t);
}
void RandomNibble(int figure, Tables t)
{
    const int amount = Pick({0, 1, -1, 15, 16, -15, -16, Rnd(-16, 16), Rnd(-16, 16), 0x7fffffff, 0x7ffffff0,
                             static_cast<int>(0x80000000u), static_cast<int>(g_rng())});
    Wr<u16>(Figure(static_cast<u32>(figure), 0x5c),
            static_cast<u16>(OneIn(4) ? Pick({0, 0xffff, 0xf0f0}) : Rnd(0, 0xffff)));
    const int digit = OneIn(3) ? Pick({4, 5, 6, 7, 8, 9, -1, 0x100, 0x40000001}) : Rnd(0, 3);
    Case(kNibble, {figure, digit, amount, static_cast<u32>(g_rng())}, nullptr, nullptr, t);
}

void RandomRoutes()
{
    for (int e = 0; e < 400; ++e) {
        g_salt = static_cast<u32>(g_rng());
        const Tables t = TablesFor(e);
        g_parts = {{0xdb7000, 0xe7c000}, {0xef4000, 0xef6000}};
        if (t == kGrown) {
            g_parts = {{0xdb7000, 0xf27000}};
        }
        const int figure = AnyFigure(t);
        const u32 f = static_cast<u32>(figure);
        Fill(Figure(f, 0), kLitFigureSize);
        // In another order each time, so that the comparison of the whole memory falls on each of them.
        for (int turn = 0; turn < 4; ++turn) {
            GiveRoute(figure, t);
            switch ((turn + e) % 4) {
            case 0:
                Case(kRemove, {figure}, nullptr, nullptr, t);
                break;
            case 1:
                RandomDirection(figure, t);
                break;
            case 2:
                RandomDest(figure, t);
                break;
            default:
                RandomNibble(figure, t);
                break;
            }
        }
    }
}

void RandomPlaces()
{
    for (int e = 0; e < 900; ++e) {
        g_salt = static_cast<u32>(g_rng());
        const Tables t = TablesFor(e);
        g_parts = {{0xd0d000, 0xd27000}, {0xdb7000, t == kGrown ? 0xeab000 : 0xe7c000}};
        const int width = Pick({40, 80, 160, 227, 228}), height = Pick({40, 80, 160, 227, 228});
        Wr<s32>(kLitWidth, width);
        Wr<s32>(kLitHeight, height);
        Wr<s32>(kLitStart, (228 - height) / 2 * 228 + (228 - width) / 2);
        const int figure = std::max(AnyFigure(t), 1);
        const u32 f = static_cast<u32>(figure);
        Fill(Figure(f, 0), kLitFigureSize);
        // Now on a tile, or on none: the only one there, or with another before or after it.
        const u32 tile = static_cast<u32>(Pick({0, 51983, Rnd(0, 51983)})), other = f == 7 ? 8 : 7;
        Wr<s32>(Figure(f, 0x20), OneIn(8) ? -1 : static_cast<s32>(tile));
        const bool second = OneIn(3);
        Wr<u16>(kLitGrid + tile * 2, static_cast<u16>(second ? other : f));
        Wr<u16>(Figure(other, 8), static_cast<u16>(second ? f : 0));
        Wr<u16>(Figure(f, 8), static_cast<u16>(!second && OneIn(3) ? other : 0));

        if (OneIn(3)) {
            const u32 high = OneIn(2) ? 0u : static_cast<u32>(g_rng()) << 16;
            const u32 x = static_cast<u32>(Rnd(0, width - 1)), y = static_cast<u32>(Rnd(0, height - 1));
            const int column = OneIn(20) ? -1 : static_cast<int>(x + high); // -1: before the first
            Case(kPlace, {figure, column, static_cast<int>(y - high)}, nullptr, nullptr, t);
            continue;
        }
        const auto along = [](int size) { // fifteen to a tile
            return Pick({0, 14, 15, size * 15 - 1, size * 15, Rnd(0, size * 15 - 1), Rnd(0, size * 15 - 1)});
        };
        const int x = OneIn(20) ? Pick({-1, -14, -15, -16, 32767, -32768}) : along(width);
        const int y = OneIn(20) ? Pick({-1, -14, -15, -16, 32767, -32768}) : along(height);
        const int dx = Pick({0, 1, 2, Rnd(0, 40)}), dy = Pick({0, 1, 2, Rnd(0, 40)});
        const bool alongX = dx > dy;
        Wr<s16>(Figure(f, 0x4a), static_cast<s16>(x));
        Wr<s16>(Figure(f, 0x4c), static_cast<s16>(y));
        Wr<s16>(Figure(f, 0x4e), static_cast<s16>(x + (OneIn(2) ? dx : -dx)));
        Wr<s16>(Figure(f, 0x50), static_cast<s16>(y + (OneIn(2) ? dy : -dy)));
        Wr<s16>(Figure(f, 0x52), static_cast<s16>(dx));
        Wr<s16>(Figure(f, 0x54), static_cast<s16>(dy));
        Wr<s16>(Figure(f, 0x56), static_cast<s16>(OneIn(4) ? Rnd(-3, 3) : 2 * std::min(dx, dy) - std::max(dx, dy)));
        Wr<u8>(Figure(f, 0x58), static_cast<u8>(OneIn(8) ? Pick({0, 3, 0x82, 0xff}) : alongX ? 1 : 2));
        if (OneIn(8)) { // the sum of the two around 0, and beyond a word
            const int left = Pick({1, 32767, -32768, Rnd(-20, 20)});
            const int rest = left == 32767 && OneIn(2) ? 32767 : Rnd(-1, 2) - left;
            Wr<s16>(Figure(f, 0x52), static_cast<s16>(left));
            Wr<s16>(Figure(f, 0x54), static_cast<s16>(rest));
        }
        Wr<u8>(Figure(f, 0x1c), static_cast<u8>(Pick({0, 1, 2, 0x7f, 0x80, 0xff, 5})));
        const int none = static_cast<int>(0x80000000u);
        Case(kMove, {figure, Pick({0, -1, none, 1, 1, 2, 3, 4, 15, Rnd(1, 40), Rnd(1, 90)})}, nullptr, nullptr, t);
    }
}

void RandomHeads()
{
    for (int e = 0; e < 400; ++e) {
        const Tables t = TablesFor(e);
        g_parts = {{0xd0d000, 0xd27000}, {0xdb7000, 0xe7c000}};
        for (u32 k = 0; k <= 40; ++k) { // everyone AnyMan() gives, or in the grown table most of them
            const u32 man = t == kGrown ? 2499 - k : k == 40 ? 1999 : k + 1;
            Fill(Figure(man, 0), kLitFigureSize);
            Wr<u8>(Figure(man, 0x0e), static_cast<u8>(Pick({0, 0, 1, 2, 0x80})));
            Wr<u16>(Figure(man, 8), static_cast<u16>(OneIn(3) ? 0 : AnyMan(t)));
        }
        const bool whole = e % 100 == 2; // a map as large as the table
        const s32 rows = whole ? 228 : Pick({0, -1, 1, 1, 2, 3, 6, 40});
        Wr<s32>(kLitHeight, rows);
        for (s32 row = 0; row < 228; ++row) {
            const u32 r = static_cast<u32>(row) * 4;
            const s32 left = whole ? 0 : Rnd(0, 20), right = whole ? 228 : left + Pick({0, -1, 1, 1, 2, 5, 12});
            const s32 first = whole ? row * 228 : OneIn(30) ? 51984 - 12 : Rnd(0, 51984 - 12);
            Wr<s32>(kLitRowFrom + r, left);
            Wr<s32>(kLitRowTo + r, right);
            Wr<s32>(kLitRowBase + r, first);
            for (s32 tile = first - 1; row < rows && tile <= first + right - left; ++tile) { // one more on each side
                if (tile >= 0 && tile < 51984) {
                    Wr<u16>(kLitGrid + static_cast<u32>(tile) * 2, static_cast<u16>(OneIn(3) ? 0 : AnyMan(t)));
                }
            }
        }
        Case(kHeads, {}, nullptr, nullptr, t);
    }
}

void RandomCompanies()
{
    for (int e = 0; e < 800; ++e) {
        g_salt = static_cast<u32>(g_rng());
        const Tables t = TablesFor(e);
        g_parts = {{0xdb7000, 0xe7c000}, {0xef4000, 0xef6000}, {0xfeb000, 0xfec000}};
        if (t == kGrown) {
            g_parts = {{0xdb7000, 0xef6000}, {0xfeb000, 0xfec000}};
        }
        const int minus = static_cast<int>(0x80000000u);
        Wr<s32>(kLitHostiles, Pick({0, 1, -1, 0x10000, minus}));
        Wr<s32>(kLitIntruders, Pick({0, 1, 1, 0x10000, -1, minus}));
        const bool peace = OneIn(2);
        for (u32 k = 0; k <= 41; ++k) { // the figure 0 too: an empty place reads it
            const u32 f = k == 41 ? 0 : t == kGrown ? 2499 - k : k == 40 ? 1999 : k + 1;
            const int action = Pick({0, 1, 2, 3, 4, 6, 0x0c, 0x84, 0x85, peace ? 7 : 5});
            Fill(Figure(f, 0), kLitFigureSize);
            Wr<u8>(Figure(f, 0x38), static_cast<u8>(f == 0 && action == 5 && !OneIn(4) ? 0 : action));
            Wr<u8>(Figure(f, 0x63), static_cast<u8>(Pick({0, 0, 0, 1, 0x80})));
            GiveRoute(static_cast<int>(f), t);
        }
        const int inUse = Pick({0, 1, 2, 20});
        for (u32 n = 0; n <= 21; ++n) {
            Fill(Army(n, 0), kLitArmySize);
            const bool on = inUse == 20 || (inUse > 0 && OneIn(20 / inUse));
            Wr<u8>(Army(n, 0), static_cast<u8>(on ? 1 : Pick({0, 2, 0xff})));
            for (const u32 field : {0x50u, 0x5cu, 0x5eu, 0x64u}) {
                Wr<u16>(Army(n, field), static_cast<u16>(Pick({0, 0, 1, 2, 0x100, 0x8000, 0xffff, Rnd(0, 0xffff)})));
            }
            for (u32 k = 0; k < 8; ++k) {
                Wr<u16>(Army(n, 8 + 2 * k), static_cast<u16>(OneIn(3) ? 0 : AnyMan(t)));
            }
            Wr<u16>(Army(n, 0x2a), static_cast<u16>(Pick({4, 4, 4, 4, 0, 3, 0x104})));
            Wr<u16>(Army(n, 0x62), static_cast<u16>(Rnd(0, 0xffff)));
            Wr<u8>(Army(n, 0x66), static_cast<u8>(Pick({0, 0, 0, 1, 0x80})));
            Wr<u8>(Army(n, 0x73), static_cast<u8>(Pick({0, 0, 0, 1, 0x80})));
            Wr<u8>(Army(n, 0x93), static_cast<u8>(Pick({0, 1, 1, 0x80})));
        }
        Case(kTimers, {}, nullptr, nullptr, t);
    }
}

void PutSoldier(u32 f, int company, int kind = 0x29, int state = 1, int action = 0)
{
    Wr<u8>(Figure(f, 0x0a), static_cast<u8>(kind));
    Wr<u8>(Figure(f, 0x0e), static_cast<u8>(state));
    Wr<u8>(Figure(f, 0x38), static_cast<u8>(action));
    Wr<s16>(Figure(f, 0x60), static_cast<s16>(company));
}

void RandomGods()
{
    std::vector<u32> used;
    for (int e = 0; e < 600; ++e) {
        g_salt = static_cast<u32>(g_rng());
        const Tables t = TablesFor(e);
        g_parts = {{0xdb7000, 0xe7c000}, {0xef4000, 0xef6000}};
        if (t == kGrown) {
            g_parts = {{0xdb7000, 0xef6000}};
        }
        for (const u32 f : used) {
            std::memset(Mem(Figure(f, 0)), 0, kLitFigureSize);
        }
        used.clear();
        for (u32 n = 0; n < 100; ++n) {
            Fill(Army(n, 0), kLitArmySize);
            Wr<u8>(Army(n, 0x6a), static_cast<u8>(Pick({4, 4, 10, 10, 5, 0, 0x84})));
            Wr<u32>(Army(n, 0x54), static_cast<u32>(g_rng()));
            Wr<u8>(Army(n, 0x66), static_cast<u8>(Pick({0, 2})));
        }
        const int god = AnyFigure(t);
        const u32 g = static_cast<u32>(god);
        used.push_back(g);
        Fill(Figure(g, 0), kLitFigureSize);
        const int soldiers = Pick({0, 1, 2, 5, 30});
        for (int k = 0; k < soldiers; ++k) {
            const int man = t == kGrown ? Pick({1999, 2000, 2499, Rnd(1, 2499)}) : Pick({0, 1, 1999, Rnd(1, 1999)});
            const u32 f = static_cast<u32>(man);
            used.push_back(f);
            const bool plain = !OneIn(3);
            Fill(Figure(f, 0), kLitFigureSize);
            PutSoldier(f, OneIn(6) ? 0 : Pick({1, 99, Rnd(1, 99)}), plain ? 0x29 : Pick({0x28, 0x2a, 0x29, 0xa9}),
                       plain ? 1 : Pick({0, 1, 2, 0x81}), Pick({0, 3, 4, 5, 0x84, 0x0c}));
            GiveRoute(man, t);
        }
        Wr<u8>(Figure(g, 0x0b), static_cast<u8>(Pick({4, 4, 5, 5, 6, 10, 0, 3, 7, 9, 11, 0x84, 0xff})));
        const int high = static_cast<int>(static_cast<u32>(g_rng()) & 0xffffff00u);
        Wr<s32>(Figure(g, kStatAnswer), Pick({1, 1, high | 1, high | 0x80, high | 1, 0, high}));
        Wr<u8>(Figure(g, 0x10c), static_cast<u8>(Pick({0x10, 0xef, 0xff})));
        u32 p = g;
        for (int k = 0; k < 3; ++k) { // the ones that follow it
            const u32 next = static_cast<u32>(t == kGrown ? Rnd(2000, 2499) : Rnd(1, 1999));
            Wr<u16>(Figure(p, 0x5c), static_cast<u16>(OneIn(4) ? 0 : next));
            Wr<u16>(Figure(p, 0x68), 0x7777);
            used.push_back(next);
            p = next;
        }
        Case(kGod, {god, 0, 0, static_cast<u32>(g_rng())}, nullptr, nullptr, t);
    }
}

// --- the hand-written cases

bool CalledWith(std::size_t k, u32 who, u32 a, u32 b)
{
    return k < g_made.size() && g_made[k].who == who && g_made[k].args[0] == a && g_made[k].args[1] == b;
}

void HandRoutes()
{
    ClearAll();
    const u32 five = 5, zero = 0, big = 2400;
    Wr<s16>(Figure(5, 0x3a), 7);
    Wr<s16>(Owner(7), 5);
    Wr<s16>(Owner(8), 5);
    Case(kRemove, {5}, "route_remove: its own route", &five);
    Check(Rd<u16>(Figure(5, 0x3a)) == 0 && Rd<u16>(Owner(7)) == 0 && Rd<u16>(Owner(8)) == 5,
          "route_remove: the route 7 has no owner, the figure no route");
    Wr<s16>(Figure(5, 0x3a), 7);
    Wr<s16>(Owner(7), 6);
    Case(kRemove, {5}, "route_remove: another's route", &five);
    Check(Rd<u16>(Figure(5, 0x3a)) == 0 && Rd<u16>(Owner(7)) == 6, "route_remove: the other one keeps it");
    Wr<s16>(Owner(0), 5);
    Case(kRemove, {5}, "route_remove: no route", &five);
    Check(Rd<u16>(Owner(0)) == 5, "route_remove: the route 0 is none");
    Wr<u16>(Figure(5, 0x3a), 0x8000);
    Case(kRemove, {5}, "route_remove: a route below 0", &five);
    Check(Rd<u16>(Figure(5, 0x3a)) == 0x8000, "route_remove: it is left");
    Wr<s16>(Figure(0, 0x3a), 999);
    Case(kRemove, {0}, "route_remove: the figure 0 and the last route", &zero);
    Check(Rd<u16>(Figure(0, 0x3a)) == 0, "route_remove: its route is forgotten");
    Wr<s16>(Figure(2400, 0x3a), 1200);
    Wr<s16>(Owner(1200), 2400);
    Case(kRemove, {2400}, "route_remove: the figure 2400 and the route 1200 of larger tables", &big, kGrown);
    Check(Rd<u16>(Figure(2400, 0x3a)) == 0 && Rd<u16>(Owner(1200)) == 0, "route_remove: both forgotten there");

    ClearAll();
    const u32 at7 = 875, at1200 = 150000;
    Wr<s16>(Figure(5, 0x3a), 7);
    Wr<s16>(Figure(5, 0x3c), 2);
    Wr<s16>(Figure(5, 0x3e), 3);
    Wr<u8>(0xe7aec8 + 3502, 0x86);
    Case(kDirection, {5}, "route_next_dir: the last step of the route 7", &at7);
    Check(Rd<u8>(Figure(5, 0x11)) == 0x86 && Rd<u16>(Figure(5, 0x3a)) == 7 && g_made.empty(),
          "route_next_dir: its third byte");
    Wr<s16>(Figure(5, 0x3c), -1);
    Wr<u8>(0xe7aec8 + 3499, 0x43);
    Case(kDirection, {5}, "route_next_dir: the step -1 of the route 7", &at7);
    Check(Rd<u8>(Figure(5, 0x11)) == 0x43, "route_next_dir: the last byte of the route 6");
    Wr<u8>(Figure(5, 0x11), 0x86);
    Wr<s16>(Figure(5, 0x3c), 3);
    Wr<s16>(Owner(7), 5);
    Case(kDirection, {5}, "route_next_dir: the route's end");
    Check(Rd<u8>(Figure(5, 0x11)) == 8 && Rd<u16>(Owner(7)) == 0 && CalledWith(0, kLitRemove, 5, 1) &&
              g_made[0].args[2] == 0x86,
          "route_next_dir: given back, then the direction 8");
    Wr<u8>(Figure(5, 0x11), 0);
    Wr<u32>(Figure(5, 0x14), 0xfffe0003);
    Wr<u32>(Figure(5, 0x24), 0xfffe0003);
    Case(kDirection, {5}, "route_next_dir: no route, at its destination");
    Check(Rd<u8>(Figure(5, 0x11)) == 8 && CalledWith(0, kLitDirection, 3, 0xfffffffe),
          "route_next_dir: 8, asked with (3, -2)");
    Wr<u32>(Figure(5, 0x24), 0xfffe0004);
    Case(kDirection, {5}, "route_next_dir: no route, elsewhere");
    Check(Rd<u8>(Figure(5, 0x11)) == 10 && CalledWith(0, kLitDirection, 3, 0xfffffffe) && g_made[0].args[2] == 4,
          "route_next_dir: 10");
    Wr<s16>(Figure(2400, 0x3a), 1200);
    Wr<s16>(Figure(2400, 0x3c), 499);
    Wr<s16>(Figure(2400, 0x3e), 500);
    Wr<u8>(0xe7aec8 + 600499, 5);
    Case(kDirection, {2400}, "route_next_dir: the last byte of the route 1200 of a larger table", &at1200, kGrown);
    Check(Rd<u8>(Figure(2400, 0x11)) == 5, "route_next_dir: 5");

    ClearAll();
    const u32 found[2] = {0x0007001e, 0xffff801f};
    g_found = found;
    for (const u32 f : {5u, 2400u}) {
        Wr<u32>(Figure(f, 0x14), 0x000b000a);
        Wr<s16>(Figure(f, 0x3a), 7);
        Wr<s16>(Owner(7), static_cast<s16>(f));
        Case(kDest, {static_cast<int>(f), 20, 21},
             f == 5 ? "dest_near_tile: (30, -32737) found near (20, 21)" : "dest_near_tile: the figure 2400", nullptr,
             f == 5 ? kHome : kGrown);
        Check(Rd<u32>(Figure(f, 0x24)) == 0x801f001e && Rd<u32>(Figure(f, 0x14c)) == 0x801f001e &&
                  Rd<u32>(Figure(f, 0x2c)) == 0x000b000a && Rd<u16>(Figure(f, 0x3a)) == 0 && Rd<u16>(Owner(7)) == 0 &&
                  CalledWith(0, kLitFreeTile, 20, 21) && CalledWith(2, kLitRemove, f, 1),
              "dest_near_tile: the destination and the goal, from (10, 11); the route given back last");
    }
    g_found = nullptr;
}

void HandMoves()
{
    ClearAll();
    Wr<s32>(kLitWidth, 160);
    Wr<s32>(kLitHeight, 150);
    Wr<s32>(kLitStart, 100);
    const u32 no = 0, yes = 1;
    for (const u32 f : {5u, 2400u}) {
        const Tables t = f == 5 ? kHome : kGrown;
        const int figure = static_cast<int>(f);
        Wr<s16>(Figure(f, 0x4a), 150);
        Wr<s16>(Figure(f, 0x4c), 75);
        Wr<s16>(Figure(f, 0x4e), 154);
        Wr<s16>(Figure(f, 0x50), 76);
        Wr<s16>(Figure(f, 0x52), 4);
        Wr<s16>(Figure(f, 0x54), 1);
        Wr<s16>(Figure(f, 0x56), -2);
        Wr<u8>(Figure(f, 0x58), 1);
        Wr<u8>(Figure(f, 0x1c), 2);
        Wr<u8>(Figure(f, 0x40), 9);
        Case(kMove, {figure, 3}, "cross_move: three steps along x, the first along y too", &no, t);
        Check(Rd<s16>(Figure(f, 0x4a)) == 153 && Rd<s16>(Figure(f, 0x4c)) == 76 && Rd<s16>(Figure(f, 0x52)) == 1 &&
                  Rd<s16>(Figure(f, 0x54)) == 0 && Rd<s16>(Figure(f, 0x56)) == -6 && Rd<u8>(Figure(f, 0x1c)) == 0 &&
                  Rd<u32>(Figure(f, 0x14)) == 0x0005000a && Rd<u32>(Figure(f, 0x20)) == 1250 &&
                  Rd<u8>(Figure(f, 0x40)) == 0 && Rd<u16>(0xd0d878 + 2500) == f && g_made.size() == 9,
              "cross_move: at 153, 76, the tile (10, 5), 1250");
        Case(kMove, {figure, 5}, "cross_move: one step more and there", &yes, t);
        Check(Rd<s16>(Figure(f, 0x4a)) == 154 && g_made.size() == 4, "cross_move: at 154, one step taken of five");
        Wr<u16>(0xd0d878 + 2500, 0);
    }
    Wr<u32>(Figure(6, 0x4a), 0);
    Wr<u32>(Figure(6, 0x4e), 0x000a000a);
    Wr<u32>(Figure(6, 0x52), 0x00050005);
    Wr<u8>(Figure(6, 0x58), 2);
    Case(kMove, {6, 1}, "cross_move: a step along y, and x too at an error of 0", &no);
    Check(g_made.size() == 5 && g_made[2].who == kLitStepY && g_made[3].who == kLitStepX &&
              Rd<u32>(Figure(6, 0x52)) == 0x00040004 && Rd<u32>(Figure(6, 0x4a)) == 0x00010001,
          "cross_move: y first");
    Wr<u32>(Figure(6, 0x4a), 0x08ca095f); // 2399, 2250
    Case(kMove, {6, 0}, "cross_move: no steps, y at the map's edge", &no);
    Check(Rd<u32>(Figure(6, 0x14)) == 0x0095009f && g_made.size() == 2, "cross_move: the tile (159, 149)");
    Wr<u32>(Figure(6, 0x4a), 0xfff20960); // 2400, -14
    Case(kMove, {6, -1}, "cross_move: x at the map's edge, y at -14", &no);
    Check(Rd<u32>(Figure(6, 0x14)) == 0x0000009f, "cross_move: the tile (159, 0)");
    Wr<u32>(Figure(6, 0x4a), 0xfffffff2); // -14, -1
    Case(kMove, {6, 0}, "cross_move: x at -14, y at -1", &no);
    Check(Rd<u32>(Figure(6, 0x14)) == 0 && Rd<u32>(Figure(6, 0x20)) == 100, "cross_move: the tile (0, 0)");
    Wr<u32>(Figure(6, 0x4a), 0xffe2fff1); // -15, -30
    Case(kMove, {6, 0}, "cross_move: x at -15, y at -30", &no);
    Check(Rd<u32>(Figure(6, 0x14)) == 0xfffeffff, "cross_move: the tile (-1, -2)");
    Wr<u32>(Figure(6, 0x52), 0x7fff7fff);
    Case(kMove, {6, 1}, "cross_move: 65534 steps left are more than none", &no);
    Wr<u32>(Figure(6, 0x52), 0xffff0001);
    Wr<u8>(Figure(6, 0x1c), 0x80);
    Case(kMove, {6, 1}, "cross_move: 1 and -1 left are none", &yes);
    Check(Rd<u8>(Figure(6, 0x1c)) == 0x7f, "cross_move: +0x1c counted before it is seen");
}

void HandPlaces()
{
    ClearAll();
    Wr<s32>(kLitStart, 100);
    for (const u32 f : {5u, 2499u}) {
        Wr<u32>(Figure(f, 0x14), 0x00090008);
        Wr<u32>(Figure(f, 0x20), 777);
        Wr<u16>(0xd0d878 + 1554, static_cast<u16>(f));
        Case(kPlace, {static_cast<int>(f), 0x00010003, 0x7fff0002}, "place_at: the low words 3 and 2", nullptr,
             f == 5 ? kHome : kGrown);
        Check(Rd<u32>(Figure(f, 0x14)) == 0x00020003 && Rd<u32>(Figure(f, 0x20)) == 559 &&
                  Rd<u16>(0xd0d878 + 1554) == 0 && Rd<u16>(0xd0d878 + 1118) == f &&
                  CalledWith(0, kLitTileRemove, f, 777) && g_made[0].args[2] == 0x00090008 &&
                  CalledWith(1, kLitTileAdd, f, 559),
              "place_at: from the tile 777 to 100 + 3 + 2 * 228");
        Wr<u16>(0xd0d878 + 1118, 0);
    }
    Case(kPlace, {5, 0xffff, 1}, "place_at: the word 0xffff is -1");
    Check(Rd<u32>(Figure(5, 0x20)) == 327, "place_at: the tile 100 - 1 + 228");
    Wr<s32>(kLitStart, 1000);
    Case(kPlace, {5, 3, 0xffff}, "place_at: the same for y");
    Check(Rd<u32>(Figure(5, 0x20)) == 775, "place_at: the tile 1000 + 3 - 228");
}

void HandHeads()
{
    ClearAll();
    // The map's first row has the columns 3 and 4, from the tile 1000 on; the second one nothing.
    Wr<s32>(kLitHeight, 2);
    Wr<u32>(kLitRowBase, 1000);
    Wr<s32>(kLitRowFrom, 3);
    Wr<s32>(kLitRowTo, 5);
    Wr<s32>(kLitRowFrom + 4, 4);
    Wr<s32>(kLitRowTo + 4, 4);
    const auto heads = [](u16 a, u16 b) { // the tiles 999 .. 1003
        const u16 tiles[5] = {1999, a, b, 1999, 1999};
        std::memcpy(Mem(0xd0d878 + 1998), tiles, sizeof tiles);
    };
    heads(1999, 8);
    Wr<u16>(Figure(1999, 8), 9);
    Wr<u16>(Figure(8, 8), 10);
    Wr<u8>(Figure(8, 0x0e), 1);
    const u32 two = 2, four = 4, last = 0x000b0009, alive = 8 * 388, grown = 0x000e09c3;
    Case(kHeads, {}, "tile_heads: two tiles, then an empty row", &four);
    Check(Rd<u16>(0xd0d878 + 1998) == 1999 && Rd<u16>(0xd0d878 + 2000) == 9 && Rd<u16>(0xd0d878 + 2002) == 8 &&
              Rd<u16>(0xd0d878 + 2004) == 1999,
          "tile_heads: 9 instead of 1999, 8 stays, nothing else");
    Wr<s32>(kLitHeight, 1);
    heads(1999, 8);
    Case(kHeads, {}, "tile_heads: the last figure is there", &alive);
    heads(0, 1999);
    Case(kHeads, {}, "tile_heads: the last one is not", &last);
    heads(0, 0);
    Case(kHeads, {}, "tile_heads: nobody", &two);
    const u32 below = 0xffff0009; // -388, with 9 in its low half
    Wr<u16>(Figure(static_cast<u32>(-1), 8), 9);
    heads(0, 0xffff);
    Case(kHeads, {}, "tile_heads: the figure -1, the record before the table's first", &below);
    Check(Rd<u16>(0xd0d878 + 2002) == 9, "tile_heads: 9 stood behind it");
    for (const int rows : {0, -1}) {
        Wr<s32>(kLitHeight, rows);
        heads(1999, 1999);
        Case(kHeads, {}, "tile_heads: no rows, the caller's eax");
        Check(Rd<u16>(0xd0d878 + 2000) == 1999, "tile_heads: nothing changed");
    }
    Wr<s32>(kLitHeight, 1);
    Wr<u16>(Figure(2400, 8), 2499);
    heads(0, 2400);
    Case(kHeads, {}, "tile_heads: the figure 2400 of a larger table", &grown, kGrown);
    Check(Rd<u16>(0xd0d878 + 2002) == 2499, "tile_heads: 2499 stood behind it");
}

void PutMen(u32 company, const std::array<int, 8> &men)
{
    Wr<u8>(Army(company, 0), 1);
    for (u32 k = 0; k < 8; ++k) {
        Wr<s16>(Army(company, 8 + 2 * k), static_cast<s16>(men[k]));
    }
}

void HandCompanies()
{
    ClearAll();
    const u32 zero = 0;
    Case(kTimers, {}, "company_timers: no company in use, the caller's eax");
    const auto timers = [](u32 n) {
        Wr<u16>(Army(n, 0x64), 1);
        Wr<u16>(Army(n, 0x5c), 0);
        Wr<u16>(Army(n, 0x5e), 0x8000);
        Wr<u16>(Army(n, 0x50), 3);
    };
    for (const u32 n : {0u, 1u, 20u, 21u}) {
        PutMen(n, {5, 0, 0, 0, 0, 0, 0, 0});
        timers(n);
    }
    Wr<u32>(0xfeb084, 1);
    Case(kTimers, {}, "company_timers: the companies 1 and 20 of 0, 1, 20 and 21", &zero);
    for (const u32 n : {1u, 20u}) {
        Check(Rd<u16>(Army(n, 0x64)) == 0 && Rd<u16>(Army(n, 0x5c)) == 0 && Rd<u16>(Army(n, 0x5e)) == 0x7fff &&
                  Rd<u16>(Army(n, 0x50)) == 2,
              "company_timers: 0, 0, 0x7fff and 2");
    }
    Check(Rd<u16>(Army(0, 0x50)) == 3 && Rd<u16>(Army(21, 0x50)) == 3, "company_timers: 0 and 21 as they were");
    timers(1);
    Wr<u32>(0xfeb084, 0);
    Case(kTimers, {}, "company_timers: no hostile soldiers", &zero);
    Check(Rd<u16>(Army(1, 0x64)) == 0 && Rd<u32>(Army(1, 0x5c)) == 0 && Rd<u16>(Army(1, 0x50)) == 0,
          "company_timers: three of them cleared");
    Wr<u8>(Figure(0, 0x38), 5);
    Case(kTimers, {}, "company_timers: the figure 0 fights", &zero);
    Check(Rd<u16>(Army(1, 0x50)) == 6, "company_timers: 6 for every company with an empty place");

    ClearAll();
    const u32 order = 0x8123, action = 0x101, offset = 8 * 388, late = 2499 * 388;
    PutMen(20, {5, 6, 7, -1, 0, 0, 0, 0});
    Wr<u16>(Army(20, 0x2a), 4);
    Wr<u16>(Army(20, 0x62), 0x8123);
    Case(kTimers, {}, "company_timers: the order 4 and no intruders", &order);
    Check(Rd<u16>(Army(20, 0x2a)) == 0x8123, "company_timers: the order it had before");
    PutMen(20, {5, 6, 7, -1, 0, 0, 0, 300});
    Wr<u16>(Army(20, 0x2a), 4);
    Wr<u32>(0xef57d4, 1);
    Wr<u8>(Figure(6, 0x38), 4);
    Wr<u8>(Figure(7, 0x38), 5);
    Wr<u8>(Figure(300, 0x38), 1);
    Case(kTimers, {}, "company_timers: the order 4 and intruders", &action);
    Check(Rd<u8>(Figure(5, 0x38)) == 12 && Rd<u8>(Figure(6, 0x38)) == 4 && Rd<u8>(Figure(7, 0x38)) == 5 &&
              Rd<u8>(Figure(300, 0x38)) == 12 && Rd<u8>(Figure(0, 0x38)) == 0 &&
              Rd<u8>(Figure(static_cast<u32>(-1), 0x38)) == 0 && Rd<u16>(Army(20, 0x50)) == 6 && g_made.empty(),
          "company_timers: 5 and 300 told, the two that fight not, nor 0 and -1");
    for (const u32 field : {0x73u, 0x66u}) {
        ClearAll();
        PutMen(3, {5, 6, 7, 0, 8, 0, 0, 0});
        Wr<u8>(Army(3, field), 1);
        Wr<u8>(Army(3, 0x93), 1);
        Wr<u16>(Army(3, 0x2a), 4);
        Wr<u32>(0xef57d4, 1);
        Wr<u8>(Figure(5, 0x38), 3);
        Wr<u8>(Figure(6, 0x63), 1);
        Case(kTimers, {}, "company_timers: one man of the company sent back", &offset);
        Check(Rd<u8>(Figure(7, 0x38)) == 3 && Rd<u8>(Figure(8, 0x38)) == 0 && Rd<u8>(Figure(6, 0x38)) == 0 &&
                  Rd<u8>(Army(3, 0x93)) == 0 && g_made.size() == 2 && CalledWith(0, kLitRemove, 7, 1) &&
                  g_made[0].args[3] == 3,
              "company_timers: the figure 7, its route given back after its new action");
    }
    ClearAll();
    const u32 before = 0xfffffe7c; // -388
    PutMen(3, {0, 0, 0, 0, 0, 0, 0, -1});
    Wr<u8>(Army(3, 0x73), 1);
    Wr<u8>(Army(3, 0x93), 1);
    Wr<u8>(Figure(static_cast<u32>(-1), 0x38), 4);
    Case(kTimers, {}, "company_timers: the man -1 is looked at here, and fights", &before);
    Check(Rd<u8>(Army(3, 0x93)) == 1 && g_made.empty(), "company_timers: nobody sent back");
    PutMen(3, {2400, 0, 0, 0, 0, 0, 0, 2499});
    Wr<u8>(Army(3, 0x93), 1);
    Case(kTimers, {}, "company_timers: men beyond the game's figures", &late, kGrown);
    Check(Rd<u8>(Figure(2400, 0x38)) == 3 && CalledWith(0, kLitRemove, 2400, 1), "company_timers: 2400 sent back");
}

void HandGods()
{
    ClearAll();
    Wr<u8>(Army(3, 0x6a), 10);
    Wr<u8>(Army(4, 0x6a), 4);
    Wr<u8>(Figure(50, 0x0b), 5);
    const u32 no = 0x100, idle = 0x1205, other = 0x1207, kind = 10, zero = 0;
    Wr<u32>(Figure(50, kStatAnswer), 0x100);
    PutSoldier(1, 3);
    Case(kGod, {50, 0, 0, 0x1234}, "god_soldiers: al 0, no hostile god in person", &no);
    Check(Rd<u8>(Figure(1, 0x38)) == 0 && g_made.size() == 1 && g_made[0].self == 0x1234,
          "god_soldiers: nothing done");
    PutSoldier(1, 3, 0x29, 2);
    Wr<u32>(Figure(50, kStatAnswer), 0xffffff80);
    Case(kGod, {50}, "god_soldiers: the god 5 and no soldiers", &idle);
    Wr<u8>(Figure(50, 0x0b), 7);
    Case(kGod, {50}, "god_soldiers: the god 7", &other);
    Wr<u8>(Figure(50, 0x0b), 5);
    for (const u32 f : {1u, 1999u, 2000u}) {
        PutSoldier(f, 3);
    }
    PutSoldier(60, 0);
    PutSoldier(61, 3, 0x29, 1, 4);
    PutSoldier(62, 4);
    PutSoldier(63, 3, 0x28);
    Case(kGod, {50}, "god_soldiers: the god 5, the companies of the kind 10");
    Check(g_made.size() == 5 && CalledWith(1, kLitRemove, 1, 1) && CalledWith(3, kLitRemove, 1999, 1) &&
              Rd<u8>(Figure(1, 0x38)) == 3 && Rd<u8>(Figure(1999, 0x38)) == 3 && Rd<u8>(Figure(2000, 0x38)) == 0,
          "god_soldiers: the figures 1 and 1999, not what follows the table");
    Check(Rd<u32>(Army(3, 0x54)) == 0x00ff00ff && Rd<u8>(Army(3, 0x66)) == 1 && Rd<u32>(Army(4, 0x54)) == 0,
          "god_soldiers: their company goes back");
    Wr<u8>(Figure(1999, 0x0e), 0);
    PutSoldier(1998, 4);
    Case(kGod, {50}, "god_soldiers: the last soldier's company is of another kind", &kind);
    PutSoldier(1998, 0);
    Case(kGod, {50}, "god_soldiers: the last soldier is in no company", &zero);
    const u32 none = static_cast<u32>(-1); // the record before the companies'
    PutSoldier(1998, -1);
    Wr<u8>(Army(none, 0x6a), 10);
    Case(kGod, {50}, "god_soldiers: the last soldier is in the company -1", nullptr, kHome,
         {{Army(none, 0x54), 4}, {Army(none, 0x66), 1}});
    Check(CalledWith(3, kLitRemove, 1998, 1) && Rd<u32>(Army(none, 0x54)) == 0x00ff00ff &&
              Rd<u8>(Army(none, 0x66)) == 1,
          "god_soldiers: he turns back, and the record before the first is written");
    PutSoldier(1998, 0);
    Wr<u8>(Figure(50, 0x0b), 4);
    Case(kGod, {50}, "god_soldiers: the god 4, the companies of the kind 4");
    Check(g_made.size() == 3 && CalledWith(1, kLitRemove, 62, 1), "god_soldiers: the figure 62");
    for (const int god : {6, 10}) {
        Wr<u8>(Figure(50, 0x0b), static_cast<u8>(god));
        Wr<u8>(Figure(50, 0x10c), 0x10);
        Wr<u16>(Figure(50, 0x5c), 70);
        Wr<u8>(Figure(70, 0x0e), 1);
        Case(kGod, {50, 0, 0, 0x5678}, "god_soldiers: the gods 6 and 10");
        Check(g_made.size() == 2 && CalledWith(1, kLitRelease, 50, 0) && g_made[1].self == 0x5678 &&
                  Rd<u8>(Figure(70, 0x0e)) == 2,
              "god_soldiers: their followers let go");
    }

    ClearAll();
    Wr<u8>(Army(99, 0x6a), 4);
    Wr<u8>(Figure(2100, 0x0b), 4);
    Wr<u32>(Figure(2100, kStatAnswer), 1);
    for (const u32 f : {2000u, 2499u, 2500u}) {
        PutSoldier(f, 99);
    }
    Case(kGod, {2100}, "god_soldiers: figures beyond the game's", nullptr, kGrown);
    Check(g_made.size() == 5 && Rd<u8>(Figure(2000, 0x38)) == 3 && Rd<u8>(Figure(2499, 0x38)) == 3 &&
              Rd<u8>(Figure(2500, 0x38)) == 0,
          "god_soldiers: 2000 and 2499, not 2500");
}

void HandNibbles()
{
    ClearAll();
    const struct {
        int place, amount;
        u16 word;
        u32 eax;
    } steps[] = {{1, 5, 0x1284, 0x80},       {3, -5, 0x0284, 0},      {0, 11, 0x028f, 0x0f},
                 {0, 1, 0x028f, 0x0f},       {3, 20, 0xf28f, 0xf000}, {2, -2, 0xf08f, 0},
                 {7, 3, 0xf08f, 0x30000000}, {4, -1, 0xf08f, 0},      {9, 1, 0xf09f, 0x90},
                 {1, 0x7fffffff, 0xf00f, 0}, {2, 0x7fffffff, 0xff0f, 0x0f00}};
    for (const u32 f : {5u, 2400u}) {
        Wr<u32>(Figure(f, 0x5c), 0x55551234);
        for (const auto &s : steps) {
            char what[80];
            std::snprintf(what, sizeof what, "nibble_add: the number %d and %d", s.place, s.amount);
            Case(kNibble, {static_cast<int>(f), s.place, s.amount}, what, &s.eax, f == 5 ? kHome : kGrown);
            Check(Rd<u32>(Figure(f, 0x5c)) == (0x55550000u | s.word), "nibble_add: the word");
        }
    }
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const auto figures = [](u32 field, u32 size) { return ri::Region{0xdbd788 + field, size, 0x184, 2000}; };
    const auto armies = [](u32 field, u32 size) { return ri::Region{0xdb7b40 + field, size, 0x9c, 100}; };
    const ri::Region owners{0xef4fe8, 2, 2, 1000}, grid{0xd0d878, 103968};
    g_functions = {
        {&zr::kFigureRouteRemove,
         "route_remove",
         0x4d8990,
         {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
         C,
         1,
         4,
         {figures(0x3a, 2), owners},
         {}},
        {&zr::kFigureRouteNextDirection,
         "route_next_dir",
         0x4d8b10,
         {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x34, 0x40},
         C,
         1,
         6,
         {figures(0x11, 1), figures(0x3a, 2), owners},
         {{O, kLitDirection}, {O, kLitRemove}}},
        {&zr::kCrossCountryMove,
         "cross_move",
         0x4d9750,
         {0x51, 0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24},
         C,
         2,
         18,
         {figures(8, 2), figures(0x0e, 1), figures(0x14, 4), figures(0x1c, 1), figures(0x20, 4), figures(0x40, 1),
          figures(0x4a, 4), figures(0x52, 6), grid},
         {{W, kLitTileRemove}, {O, kLitDelta}, {O, kLitStepY}, {O, kLitStepX}, {W, kLitTileAdd}}},
        {&zr::kFigurePlaceAt,
         "place_at",
         0x4e3220,
         {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x56, 0xe8},
         C,
         3,
         0,
         {figures(8, 2), figures(0x0e, 1), figures(0x14, 4), figures(0x20, 4), grid},
         {{W, kLitTileRemove}, {W, kLitTileAdd}}},
        {&zr::kTileHeadsDropDead,
         "tile_heads",
         0x4cc850,
         {0x53, 0x8b, 0x1d, 0x7c, 0x2f, 0xda, 0x00, 0x56},
         C,
         0,
         12,
         {grid},
         {}},
        {&zr::kFigureDestNearTile,
         "dest_near_tile",
         0x4d1ef0,
         {0x8d, 0x44, 0x24, 0x0c, 0x8d, 0x4c, 0x24, 0x08},
         C,
         3,
         0,
         {figures(0x24, 4), figures(0x2c, 4), figures(0x3a, 2), figures(0x14c, 4), owners},
         {{W, kLitFreeTile}, {O, kLitRemove}}},
        {&zr::kCompaniesTimersUpdate,
         "company_timers",
         0x4df410,
         {0x53, 0x55, 0x56, 0x57, 0xbe, 0x3a, 0x7c, 0xdb},
         C,
         0,
         48,
         {armies(0x2a, 2), armies(0x50, 2), armies(0x5c, 4), armies(0x64, 2), armies(0x93, 1), figures(0x38, 1),
          figures(0x3a, 2), owners},
         {{O, kLitRemove}}},
        {&zr::kGodTurnSoldiersBack,
         "god_soldiers",
         0x4ef770,
         {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8b, 0xf9},
         T,
         1,
         22,
         {armies(0x54, 4), armies(0x66, 1), figures(0x0e, 1), figures(0x38, 1), figures(0x3a, 2), figures(0x68, 2),
          owners},
         {{O, kLitHostile}, {W, kLitRelease}, {O, kLitRemove}}},
        {&zr::kFigureNibbleAdd,
         "nibble_add",
         0x569e10,
         {0x8b, 0x44, 0x24, 0x04, 0x53, 0x8b, 0x5c, 0x24},
         T,
         3,
         4,
         {figures(0x5c, 2)},
         {}},
    };
    Begin(g_functions.size());
    WriteJump(kLitRemove, reinterpret_cast<const void *>(&FakeRouteRemove));
    WriteJump(kLitDirection, reinterpret_cast<const void *>(&FakeDirection));
    WriteJump(kLitTileRemove, reinterpret_cast<const void *>(&FakeTileRemove));
    WriteJump(kLitTileAdd, reinterpret_cast<const void *>(&FakeTileAdd));
    WriteJump(kLitDelta, reinterpret_cast<const void *>(&FakeDelta));
    WriteJump(kLitStepY, reinterpret_cast<const void *>(&FakeStepY));
    WriteJump(kLitStepX, reinterpret_cast<const void *>(&FakeStepX));
    WriteJump(kLitFreeTile, reinterpret_cast<const void *>(&FakeFreeTile));
    WriteJump(kLitHostile, reinterpret_cast<const void *>(&FakeHostile));
    WriteJump(kLitRelease, reinterpret_cast<const void *>(&FakeRelease));
    CheckRegistrations();
    HandRoutes();
    HandMoves();
    HandPlaces();
    HandHeads();
    HandCompanies();
    HandGods();
    HandNibbles();
    ClearAll();
    FillRoutes();
    RandomRoutes();
    RandomPlaces();
    ClearAll();
    RandomHeads();
    ClearAll();
    RandomCompanies();
    ClearAll();
    RandomGods();
    Check(std::all_of(g_whole.begin(), g_whole.end(), [](long n) { return n > 0; }),
          "random cases of every function with the whole memory compared");
    Check(g_movedRuns > 150, "some of the calls with the tables at another place");
    return Finish();
}
