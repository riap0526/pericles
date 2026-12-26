// Offline test of games/zeus/reimpl/figure/walker_orders (0x4ab640, 0x4ab770, 0x4b5eb0, 0x4cd450, 0x4cd5b0, 0x4ce220,
// 0x4ce2d0, 0x4ce400, 0x4d05f0, 0x4e9310, 0x4f7c40, 0x4f7ce0, 0x4f7ff0) and figure/priest_altar (0x4e9930, 0x4ea140,
// 0x4ea1a0, 0x4ea2b0, 0x4ea390), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the
// game's address range with fake callees (no game, no DLL). The test places its data at addresses it writes as
// literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: the whole of eax, all of the copy's memory,
// the callees' calls in order with what they find in the figure then, only declared bytes written, every branch mark
// reached; some of the states also with the tables at another place, half of these with more records in them
// (test_moved_tables.h). This checks our code against our reading of the original; that it is the same as the
// original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure/priest_altar.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"
#include "games/zeus/reimpl/figure/walker_orders.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitRemove = 0x4d8990, kLitFind = 0x4aa7d0, kLitLink = 0x4e3280, kLitUnlink = 0x4f8300;
constexpr u32 kLitRuin = 0x493510, kLitIdle = 0x4cd370, kLitIntruder = 0x4cd710;
constexpr u32 kLitCarries = 0x4ce260, kLitHome = 0x4ce220, kLitDone = 0x4ce2d0;
constexpr u32 kLitIs33 = 0x569990, kLitDrop = 0x4e32c0, kLitFlood = 0x588b20;
constexpr u32 kLitOwned = 0x4f8370, kLitGoHome = 0x4f7ff0, kLitNone = 0x469300;
constexpr u32 kLitAnimal = 0x4e9d90, kLitStorage = 0x4ea060;
constexpr u32 kLitPart = 0x4ea390, kLitLevel = 0x4ea330, kLitCount = 0x540020, kLitIsAltar = 0x546550;

constexpr u32 kLitFires = 0x91ec44, kLitDistance = 0x91ec38, kLitIntruders = 0xef57d4, kLitPresent = 0xef57ec;
constexpr u32 kLitFlag = 0xfe9312, kLitMapOffset = 0xda2f80, kLitSteps = 0x1079460, kLitTypeFlags = 0xef60b0;

enum Fn {
    kNext,
    kFirst,
    kTurnBack,
    kFire,
    kIntruder,
    kHome,
    kDone,
    kDoneB,
    kFree,
    kAccepts,
    kOwned,
    kReady,
    kGoHome,
    kErrand,
    kReserve,
    kWait,
    kRelease,
    kAltar
};

constexpr u32 U(int v)
{
    return static_cast<u32>(v);
}
constexpr int I(u32 v)
{
    return static_cast<int>(v);
}
int Short(u32 address)
{
    return Rd<s16>(address);
}
void Put8(u32 address, int v)
{
    Wr<u8>(address, static_cast<u8>(v));
}
void Put16(u32 address, int v)
{
    Wr<u16>(address, static_cast<u16>(v));
}
void Put32(u32 address, int v)
{
    Wr<s32>(address, v);
}

// --- the fakes

// What the callees answer in the present case. eax 0: noise, another at every call.
struct Say {
    int building, ruin, idle, intruder, owned, animal, storage, altar, level, parts, altarPart;
    int distance;    // what 0x493510 leaves in 0x91ec38
    int carries;     // the al of 0x4ce260
    int place;       // what 0x588b20 answers, -1: the last one of the list
    int steps;       // the distance it leaves at that one
    u32 eax;
};
Say g_say;
u32 g_watch = 0; // the figure the case is about

int Noise(u32 who)
{
    return I(g_say.eax != 0 ? g_say.eax : Hash(who, static_cast<u32>(g_made.size())));
}
// The figure as a callee finds it, with +0x84 of its target and the state of the figure it has brought.
void RecordFigure(u32 who, u32 f)
{
    Record(who, f, FigureNow<u32>(f, 0x24),
           FigureNow<u16>(f, 0x5e) * 0x10000u + FigureNow<u8>(f, 0x38) * 0x100u + FigureNow<u8>(f, 0x0e),
           FigureNow<u8>(f, 0x6b) * 0x1000000u + FigureNow<u8>(f, 0x80) * 0x10000u + FigureNow<u16>(f, 0x82),
           FigureNow<u16>(f, 0x36) * 0x10000u + FigureNow<u16>(f, 0x88));
    Record(who, f, FigureNow<u32>(f, 0x164), FigureNow<u16>(FigureNow<u16>(f, 0x82), 0x84),
           FigureNow<u8>(FigureNow<u32>(f, 0x128), 0x0e));
}
int __cdecl FakeRemove(int figure, int second) // the original pushes a second argument nobody reads
{
    const u32 f = U(figure), ruin = U(std::max(g_say.ruin, 0));
    Record(kLitRemove, 0, f, U(second), FigureNow<u32>(f, 0x138), BuildingNow<u16>(ruin, 0x30));
    RecordFigure(kLitRemove, f);
    const int route = static_cast<s16>(FigureNow<u16>(f, 0x3a));
    if (route > 0) {
        if (Now<u16>(kLitOwners, U(route) * 2) == static_cast<u16>(f)) {
            Now<u16>(kLitOwners, U(route) * 2) = 0;
        }
        FigureNow<u16>(f, 0x3a) = 0;
    }
    return Noise(kLitRemove);
}
int __thiscall FakeFind(void *self, int figure, int from)
{
    Record(kLitFind, Where(self), U(figure), U(from));
    RecordFigure(kLitFind, U(figure));
    return g_say.building;
}
int __cdecl FakeLink(int figure, int other)
{
    const u32 f = U(figure), n = U(other);
    Record(kLitLink, 0, f, n, FigureNow<u32>(n, 0x138), FigureNow<u16>(n, 0x84));
    RecordFigure(kLitLink, f);
    FigureNow<u16>(f, 0x82) = static_cast<u16>(n);
    const u32 flags = FigureNow<u32>(n, 0x10c);
    FigureNow<u32>(n, 0x10c) = flags | 2u;
    return Noise(kLitLink);
}
int __thiscall FakeUnlink(void *self, int other)
{
    Record(kLitUnlink, Where(self), U(other), FigureNow<u32>(U(other), 0x138), FigureNow<u32>(U(other), 0x10c));
    return Noise(kLitUnlink);
}
void SearchNumbers()
{
    Wr<u32>(0xf13958, Hash(1, static_cast<u32>(g_made.size())));
    Wr<u32>(0xf1395c, Hash(2, static_cast<u32>(g_made.size())));
}
int __cdecl FakeRuin(int x, int y)
{
    Record(kLitRuin, 0, U(x), U(y), Rd<u32>(kLitDistance));
    RecordFigure(kLitRuin, g_watch);
    Put32(kLitDistance, g_say.distance);
    Wr<u32>(0x91ec40, Hash(3, 3));
    SearchNumbers();
    return g_say.ruin;
}
int __cdecl FakeIdle(int x, int y)
{
    Record(kLitIdle, 0, U(x), U(y));
    RecordFigure(kLitIdle, g_watch);
    SearchNumbers();
    return g_say.idle;
}
int __cdecl FakeIntruder(int x, int y, int most)
{
    Record(kLitIntruder, 0, U(x), U(y), U(most));
    RecordFigure(kLitIntruder, g_watch);
    Wr<u32>(0xdbb834, Hash(4, 4));
    SearchNumbers();
    return g_say.intruder;
}
int __cdecl FakeCarries(int figure)
{
    Record(kLitCarries, 0, U(figure));
    return I(AlIn(U(Noise(kLitCarries)), U(g_say.carries)));
}
template <u32 kAddress> int __cdecl FakeOne(int a) // 0x4ce220, 0x4ce2d0 and what 0x4e9310 calls
{
    Record(kAddress, 0, U(a));
    return Noise(kAddress);
}
int __cdecl FakeNone(int building)
{
    Record(kLitNone, 0, U(building));
    return I(AlIn(U(Noise(kLitNone)), 0));
}
int __cdecl FakeIs33(int kind)
{
    Record(kLitIs33, 0, U(kind));
    return I(AlIn(U(Noise(kLitIs33)), kind == 0x33 ? 0x80 : 0));
}
int __cdecl FakeDrop(int number) // with the claims and the actions of all the figures then
{
    u32 all = 0;
    for (u32 n = 0; n < g_figures; ++n) {
        all = all * 31u + FigureNow<u32>(n, 0x138) * 7u + FigureNow<u8>(n, 0x38);
    }
    Record(kLitDrop, 0, U(number), all);
    return Noise(kLitDrop);
}
int __cdecl FakeFlood(int x, int y, int list, int count)
{
    const u32 *const tiles = reinterpret_cast<const u32 *>(U(list)); // on the caller's stack
    u32 all = 0;
    for (int i = 0; i < count; ++i) {
        all = all * 31u + tiles[i];
        Put32(kLitSteps + tiles[i] * 4, i % 2 == 0 ? -5 : 0x7ffffff0);
    }
    Record(kLitFlood, 0, U(x), U(y), U(count), all);
    const int place = g_say.place < 0 ? count : std::min(g_say.place, count);
    if (place > 0) {
        Put32(kLitSteps + tiles[place - 1] * 4, g_say.steps);
    }
    return place;
}
int __thiscall FakeOwned(void *self, int figure, int kind)
{
    Record(kLitOwned, Where(self), U(figure), U(kind));
    RecordFigure(kLitOwned, U(figure));
    return g_say.owned;
}
int __thiscall FakeGoHome(void *self, int figure, int action)
{
    Record(kLitGoHome, Where(self), U(figure), U(action));
    RecordFigure(kLitGoHome, U(figure));
    return Noise(kLitGoHome);
}
int __cdecl FakeAnimal()
{
    Record(kLitAnimal, 0);
    RecordFigure(kLitAnimal, g_watch);
    return g_say.animal;
}
int __cdecl FakeStorage()
{
    Record(kLitStorage, 0);
    RecordFigure(kLitStorage, g_watch);
    return g_say.storage;
}
int __cdecl FakePart(int building)
{
    Record(kLitPart, 0, U(building), FigureNow<u8>(g_watch, 0x11), BuildingNow<u32>(U(g_say.altar), 0x9e),
           BuildingNow<u8>(U(building), 0x9e));
    RecordFigure(kLitPart, g_watch);
    return g_say.altar;
}
int __cdecl FakeLevel(int building)
{
    const u32 b = U(building);
    Record(kLitLevel, 0, b, BuildingNow<u32>(U(g_say.altar), 0x9e), BuildingNow<u8>(b, 0x32),
           BuildingNow<u16>(b, 0x50));
    RecordFigure(kLitLevel, g_watch);
    return g_say.level;
}
int __thiscall FakeCount(void *self, int type)
{
    Record(kLitCount, Where(self), U(type));
    return g_say.parts;
}
int __thiscall FakeIsAltar(void *self, int building)
{
    Record(kLitIsAltar, Where(self), U(building));
    return I(AlIn(U(Noise(kLitIsAltar)), building == g_say.altarPart ? 0x80 : 0));
}

// --- the models, from what the disassembly means

bool g_elsewhere = false; // the tables are at the other place when ours runs

// Where a building's record is in this process: what the original leaves in eax.
u32 PlaceOfBuilding(u32 b)
{
    const u32 second = reinterpret_cast<DWORD>(g_second) - reinterpret_cast<DWORD>(g_memory);
    return Building(b, 0) + core::site::g_imageShift + (g_elsewhere ? second : 0);
}
// To the tile at from (two words side by side), with the action.
void Send(u32 f, u32 from, int action)
{
    Wr<u32>(Figure(f, 0x24), Rd<u32>(from));
    Put8(Figure(f, 0x38), action);
}

int ModelCarrier(void *self, u32 f, bool next)
{
    const int to = FakeFind(self, I(f), next ? Short(Figure(f, 0x5e)) + 1 : 0);
    FakeRemove(I(f), 1);
    const int home = Short(Figure(f, 0x5a));
    if (to != 0) {
        Send(f, Building(U(to), 0x06), next ? 7 : 0x0b);
        Put16(Figure(f, 0x5e), to);
    }
    else {
        Send(f, Building(U(home), 0x26), 9);
    }
    return next ? 280 * (to != 0 ? to : home) : 388 * I(f);
}

int ModelTurnBack(u32 eax, u32 f)
{
    if (Rd<u16>(kLitFlag) == 0) {
        return I(AlIn(eax, 0));
    }
    Put16(Figure(f, 0x36), 0);
    Send(f, Figure(f, 0x2c), 0x0c);
    return I(AlIn(U(FakeRemove(I(f), 1)), 1));
}

// Counts its turn; true every so many of them, for a superintendent that is not busy already.
bool ItsTurn(u32 f, u32 wanted, u32 counter, int turns)
{
    const int action = Rd<u8>(Figure(f, 0x38));
    if (Rd<s32>(wanted) <= 0 || (action >= 4 && action <= 7) || (action >= 0x0a && action <= 0x0d)) {
        return false;
    }
    const u8 count = static_cast<u8>(Rd<u8>(Figure(f, counter)) + 1);
    Put8(Figure(f, counter), count);
    return count >= turns;
}
int ModelFire(u32 f)
{
    if (!ItsTurn(f, kLitFires, 0x6b, 20)) {
        return 0;
    }
    const int ruin = FakeRuin(Short(Figure(f, 0x14)), Short(Figure(f, 0x16)));
    if (ruin <= 0 || Rd<s32>(kLitDistance) > 25) {
        return 0;
    }
    Put8(Figure(f, 0x6b), 0);
    const u32 b = U(ruin);
    const int idle = FakeIdle(Short(Building(b, 0x26)), Short(Building(b, 0x28)));
    const u32 who = idle != 0 ? U(idle) : f;
    Put8(Figure(who, 0x6b), 0);
    Send(who, Building(b, 0x26), 0x0a);
    Put16(Figure(who, 0x5e), ruin);
    FakeRemove(I(who), 1);
    Put16(Building(b, 0x30), I(who));
    return 1;
}
int ModelIntruder(u32 f)
{
    if (!ItsTurn(f, kLitIntruders, 0x80, 10)) {
        return 0;
    }
    Put8(Figure(f, 0x80), 0);
    const int intruder = FakeIntruder(Short(Figure(f, 0x14)), Short(Figure(f, 0x16)), 30);
    if (intruder <= 0) {
        return 0;
    }
    const u32 n = U(intruder);
    const int idle = FakeIdle(Short(Figure(n, 0x14)), Short(Figure(n, 0x16)));
    const u32 who = idle != 0 ? U(idle) : f;
    Put8(Figure(who, 0x80), 0);
    Send(who, Figure(n, 0x14), 0x0c);
    FakeLink(I(who), intruder);
    Put16(Figure(n, 0x84), I(who));
    Put16(Figure(who, 0x88), Short(Figure(n, 0x86)));
    FakeRemove(I(who), 1);
    return 1;
}

int ModelHome(u32 f)
{
    Send(f, Figure(f, 0x2c), 7);
    return FakeRemove(I(f), 1);
}
int ModelDone(u32 f)
{
    if ((U(FakeCarries(I(f))) & 0xffu) != 0) {
        return FakeOne<kLitHome>(I(f));
    }
    Put8(Figure(f, 0x0e), 2);
    return I(f * 97);
}

int ModelFree(int x, int y, int steps, int kind, int flag)
{
    std::vector<u32> numbers, tiles;
    const u32 present = Rd<u32>(kLitPresent);
    for (u32 n = 1; n < g_figures && numbers.size() < 300; ++n) {
        const u32 r = Figure(n, 0);
        if (Rd<u8>(r + 0x0e) != 1 || Rd<u8>(r + 0x65) != 0 || (U(FakeIs33(Rd<u8>(r + 0x0a))) & 0xffu) == 0) {
            continue;
        }
        const int action = Rd<u8>(r + 0x38);
        const u32 claim = Rd<u32>(r + 0x138);
        const bool foreign = claim != 0 && claim != U(Short(Figure(present, 0x5a)));
        if (action == 4 || action == 10 || (foreign && (flag & 0xff) == 0) ||
            (kind != -1 && Rd<u8>(r + 0x0b) != kind)) {
            continue;
        }
        if (foreign) {
            if (Rd<u16>(Building(claim, 0x10)) != 0x2e) {
                continue;
            }
            for (u32 m = 1; m < g_figures; ++m) {
                if (Rd<u8>(Figure(m, 0x0a)) == 0x35 && Short(Figure(m, 0x82)) == I(n)) {
                    Put8(Figure(m, 0x38), 6);
                }
            }
            FakeDrop(I(g_figures));
            Put32(r + 0x138, 0);
        }
        numbers.push_back(n);
        tiles.push_back(U(Rd<s32>(kLitMapOffset) + Short(r + 0x14) + 228 * Short(r + 0x16)));
    }
    if (numbers.empty()) {
        return 0;
    }
    const u32 list = static_cast<u32>(reinterpret_cast<std::uintptr_t>(tiles.data()));
    const int place = FakeFlood(x, y, I(list), static_cast<int>(numbers.size()));
    if (place == 0 || Rd<s32>(kLitSteps + 4 * tiles[U(place - 1)]) > steps) {
        return 0;
    }
    FakeRemove(I(present), 1);
    return I(numbers[U(place - 1)]);
}

// By the walker's sub-kind.
constexpr u32 kServices[14] = {0x4e9160, 0x4e8f20, 0x4e8f80, 0x4e9000, 0x4e8fe0, 0x469300, 0x4e9100,
                               0x469300, 0x4e8fb0, 0x4e90d0, 0x4e9140, 0x4e8f50, 0x4e9230, 0x4e9260};
int ModelAccepts(u32 f, u32 b)
{
    if (Rd<u8>(kLitTypeFlags + U(Short(Building(b, 0x10)))) != 0 || Rd<u16>(Building(b, 0x4a)) != 0) {
        return I(AlIn(b * 280, 0));
    }
    const u32 kind = Rd<u8>(Figure(f, 0x0b));
    if (kind >= 14) {
        return 0; // the kind with al cleared
    }
    Record(kServices[kind], 0, b);
    return kServices[kind] == kLitNone ? 0 : Noise(kServices[kind]);
}

int ModelOwned(void *self, u32 f)
{
    const int kind = Rd<u8>(Figure(f, 0x0a));
    const int animal = FakeOwned(self, I(f), kind == 0x1e ? 0x31 : kind == 0x4c ? 0x4c : 0x32);
    if (animal == 0) {
        return FakeGoHome(self, I(f), 9);
    }
    Send(f, Figure(U(animal), 0x14), 7);
    Put32(Figure(f, 0x164), animal);
    return FakeRemove(I(f), 1);
}
int ModelReady(void *self, u32 f)
{
    const int wanted = Rd<u8>(Figure(f, 0x0a)) == 0x1e ? 0x31 : 0x32;
    for (u32 n = 1; n < g_figures; ++n) {
        const u32 r = Figure(n, 0);
        if (Rd<u8>(r + 0x0e) == 1 && Rd<u8>(r + 0x38) != 4 && Rd<u8>(r + 0x65) == 0 && Rd<u8>(r + 0x0a) == wanted &&
            Rd<u32>(r + 0x138) == f && Rd<u8>(r + 0x92) >= 100) {
            Wr<u32>(Figure(f, 0x24), Rd<u32>(r + 0x14));
            FakeLink(I(f), I(n));
            Put8(Figure(f, 0x38), 0x0c);
            Wr<u32>(r + 0x138, f);
            return FakeRemove(I(f), 1);
        }
    }
    return FakeGoHome(self, I(f), 0x0e);
}
int ModelGoHome(u32 f, int action)
{
    Wr<u32>(Figure(f, 0x24), Rd<u32>(Building(U(Short(Figure(f, 0x5a))), 0x26)));
    const int left = FakeRemove(I(f), 1);
    Put8(Figure(f, 0x38), action);
    return left;
}

int ModelErrand(u32 f)
{
    int left;
    if (const int animal = FakeAnimal(); animal != 0) {
        const u32 a = U(animal);
        Put8(Figure(f, 0x38), 7);
        Put16(Figure(f, 0x82), animal);
        left = FakeLink(I(f), animal);
        Wr<u32>(Figure(a, 0x138), f);
        if (Rd<u16>(Figure(a, 0x0a)) == 0x024c) { // the kind 0x4c, the sub-kind 2
            left = FakeUnlink(Self(0xf0e4c8), animal);
        }
    }
    else {
        const int storage = FakeStorage();
        if (storage == 0) {
            return 0;
        }
        Send(f, Building(U(storage), 0x26), 8);
        Put16(Figure(f, 0x5e), storage);
        left = FakeRemove(I(f), 1);
    }
    return I(AlIn(U(left), 1));
}
int ModelReserve(u32 f)
{
    const u32 altar = U(FakePart(Short(Figure(f, 0x5a))));
    Put8(Figure(f, 0x38), 0x0c);
    Put8(Figure(f, 0x11), Rd<u8>(Figure(f, 0x12)));
    Put8(Building(altar, 0xa1), Rd<u8>(Building(altar, 0xa1)) - 1);
    return I(PlaceOfBuilding(altar));
}
int ModelWait(u32 f)
{
    const int home = Short(Figure(f, 0x5a));
    const u32 busy = Building(U(home), 0x50), altar = U(FakePart(home)), queue = Building(altar, 0xa1);
    if (Rd<u8>(Building(altar, 0x9f)) == 0) {
        Put16(busy, 0);
    }
    if (static_cast<signed char>(Rd<u8>(queue)) > 0 || Rd<u16>(busy) != 0) {
        return I(AlIn(altar * 35, Rd<u8>(queue)));
    }
    int offering = 1;
    if (const u32 brought = Rd<u32>(Figure(f, 0x128)); brought != 0) {
        offering = 2;
        Put8(Figure(brought, 0x0e), 2);
    }
    else if (const int target = Short(Figure(f, 0x82)); target != 0 && Rd<u8>(Figure(U(target), 0x0a)) == 0x4c) {
        offering = 3;
    }
    Put8(Figure(f, 0x0e), 2);
    Put16(busy, 1);
    Put8(Building(altar, 0x9f), offering);
    Put8(queue, Rd<u8>(queue) - 1);
    Put8(Building(U(home), 0x32), 0x18);
    const int left = -FakeLevel(home);
    if (static_cast<signed char>(Rd<u8>(queue)) == left) {
        Put8(queue, 0);
    }
    return left;
}
int ModelRelease(u32 f)
{
    const u32 home = U(Short(Figure(f, 0x5a)));
    u32 eax = home * 35;
    if (Rd<u8>(Figure(f, 0x38)) != 0x0c) {
        const u32 altar = U(FakePart(I(home)));
        const u8 less = static_cast<u8>(Rd<u8>(Building(altar, 0xa1)) - 1);
        Put8(Building(altar, 0xa1), less >= 0x80 ? 0 : less);
        eax = PlaceOfBuilding(altar);
    }
    Put8(Building(home, 0x9e), Rd<u8>(Building(home, 0x9e)) - 1);
    return I(AlIn(eax, Rd<u8>(Building(home, 0x9e))));
}
int ModelAltar(int building)
{
    const u32 b = U(building);
    const int parts = FakeCount(Self(0xfe5100), Short(Building(b, 0x10)));
    const int first = building - Short(Building(b, 0x12));
    for (int k = 0; k < parts; ++k) {
        if ((U(FakeIsAltar(Self(0xfe5100), first + k)) & 0xffu) != 0) {
            return first + k;
        }
    }
    return 0;
}

// --- a case

using Args = std::array<int, 5>;

int RunOurs(Fn fn, void *self, const Args &a)
{
    switch (fn) {
    case kNext:
        return zr::CarrierGoNextBuilding(self, a[0]);
    case kFirst:
        return zr::CarrierGoFirstBuilding(self, a[0]);
    case kTurnBack:
        return zr::FigureTurnBackIfFlag(a[0]);
    case kFire:
        return zr::SuperintendentSeekFire(a[0]);
    case kIntruder:
        return zr::SuperintendentSeekIntruder(a[0]);
    case kHome:
        return zr::VendorGoHome(a[0]);
    case kDone:
        return zr::VendorHomeOrDone(a[0]);
    case kDoneB:
        return zr::VendorHomeOrDoneB(a[0]);
    case kFree:
        return zr::FindFreeKind33(a[0], a[1], a[2], a[3], a[4]);
    case kAccepts:
        return zr::WalkerAcceptsBuilding(a[0], a[1]);
    case kOwned:
        return zr::HunterGoOwnedAnimal(self, a[0]);
    case kReady:
        return zr::HunterGoReadyAnimal(self, a[0]);
    case kGoHome:
        return zr::FigureGoHomeWithAction(self, a[0], a[1]);
    case kErrand:
        return zr::PriestChooseErrand(a[0]);
    case kReserve:
        return zr::PriestAltarReserve(a[0]);
    case kWait:
        return zr::PriestAltarWait(a[0]);
    case kRelease:
        return zr::PriestAltarRelease(a[0]);
    case kAltar:
        return zr::BuildingAltarPart(a[0]);
    }
    return 0;
}
int RunModel(Fn fn, u32 eax, void *self, const Args &a)
{
    const u32 f = U(a[0]);
    switch (fn) {
    case kNext:
    case kFirst:
        return ModelCarrier(self, f, fn == kNext);
    case kTurnBack:
        return ModelTurnBack(eax, f);
    case kFire:
        return ModelFire(f);
    case kIntruder:
        return ModelIntruder(f);
    case kHome:
        return ModelHome(f);
    case kDone:
        return ModelDone(f);
    case kDoneB:
        return FakeOne<kLitDone>(a[0]);
    case kFree:
        return ModelFree(a[0], a[1], a[2], a[3], a[4]);
    case kAccepts:
        return ModelAccepts(f, U(a[1]));
    case kOwned:
        return ModelOwned(self, f);
    case kReady:
        return ModelReady(self, f);
    case kGoHome:
        return ModelGoHome(f, a[1]);
    case kErrand:
        return ModelErrand(f);
    case kReserve:
        return ModelReserve(f);
    case kWait:
        return ModelWait(f);
    case kRelease:
        return ModelRelease(f);
    case kAltar:
        return ModelAltar(a[0]);
    }
    return 0;
}

void Case(Fn fn, const Args &a, const char *what = nullptr, const u32 *want = nullptr, bool moved = false,
          u32 object = kNoSelf)
{
    void *const self = Self(object);
    g_watch = fn == kFree || fn == kAltar ? 0 : U(a[0]);
    g_elsewhere = moved;
    std::vector<ri::Region> more; // the records a larger table has past the declared ones
    if (g_figures > 2000) {
        more.push_back({Figure(2000, 0), (g_figures - 2000) * kLitFigureSize});
    }
    if (g_buildings > 4000) {
        more.push_back({Building(4000, 0), (g_buildings - 4000) * kLitBuildingSize});
    }
    std::function<int()> ours = [&] { return RunOurs(fn, self, a); };
    Compare(
        fn, moved ? [&ours] { return WithMovedTables(ours); } : ours,
        [&](u32 eax) { return RunModel(fn, eax, self, a); }, what, want, more);
}
// A hand-written one with its answer.
void Want(Fn fn, const Args &a, const char *what, u32 want, bool moved = false)
{
    Case(fn, a, what, &want, moved);
}

// --- the states

void ClearAll()
{
    std::memset(Mem(kLitBuildings), 0, 4200 * kLitBuildingSize);
    std::memset(Mem(kLitArmies), 0, 0xeab000 - kLitArmies);
    std::memset(Mem(kLitOwners), 0, 2000);
    std::memset(Mem(0xef6000), 0, 0x300); // the types' bytes, from below the type 0
    for (const u32 a : {kLitFires, kLitDistance, kLitIntruders, kLitPresent, kLitFlag, kLitMapOffset}) {
        Wr<u32>(a, 0);
    }
    g_say = {};
}

std::vector<int> g_f, g_b; // the numbers of the records in use
int AFigure()
{
    return g_f[U(Rnd(0, static_cast<int>(g_f.size()) - 1))];
}
int ABuilding()
{
    return g_b[U(Rnd(0, static_cast<int>(g_b.size()) - 1))];
}
int FigureAbove0()
{
    return std::max(1, AFigure());
}
int BuildingAbove0()
{
    return std::max(1, ABuilding());
}

void RandomWorld()
{
    ClearAll();
    g_salt = static_cast<u32>(g_rng());
    const int figures = I(g_figures), buildings = I(g_buildings);
    g_f = {0, 1, figures - 1};
    g_b = {0, 1, buildings - 1};
    for (int i = 0; i < 24; ++i) {
        g_f.push_back(figures > 2000 && i < 8 ? Rnd(2000, figures - 1) : Rnd(1, figures - 1));
        g_b.push_back(buildings > 4000 && i < 8 ? Rnd(4000, buildings - 1) : Rnd(1, buildings - 1));
    }
    for (const int n : g_b) {
        const u32 b = Building(U(n), 0);
        Fill(b, kLitBuildingSize);
        Put16(b + 0x10, Pick({0x2e, 5, -2, 0x12e, Rnd(0, 200)}));
        Wr<u32>(b + 0x26, static_cast<u32>(g_rng()));
        Put16(b + 0x4a, Pick({0, 0, 0, 0, 1, 0x100}));
        Put16(b + 0x50, Pick({0, 0, 0, 1, 0x100}));
        Put8(b + 0x9f, Pick({0, 0, 1, 2, 3, 0xff}));
        Put8(b + 0xa1, Pick({0, 0, 0, 1, 2, 0x7f, 0x80, 0x81, 0xfc, 0xfd, 0xfe, 0xff}));
    }
    for (const int n : g_f) {
        const u32 f = Figure(U(n), 0);
        Fill(f, kLitFigureSize);
        Put8(f + 0x0a, Pick({0x1e, 0x31, 0x32, 0x33, 0x35, 0x4c, 0x4c, 0x4b, 0xcc}));
        Put8(f + 0x0b, Pick({2, 2, 3, 0, 0xff}));
        Put8(f + 0x0e, Pick({1, 1, 1, 2, 0}));
        Put16(f + 0x14, OneIn(10) ? -1 : Rnd(0, 227));
        Put16(f + 0x16, Rnd(1, 227));
        Wr<u32>(f + 0x2c, static_cast<u32>(g_rng()));
        Put8(f + 0x38, Pick({1, 4, 9, 0x0c, 0x0c, 0xff}));
        const int route = Pick({0, -1, Rnd(1, 999), Rnd(1, 999)});
        Put16(f + 0x3a, route);
        if (route > 0) {
            Put16(Owner(U(route)), OneIn(3) ? n + 1 : n);
        }
        Put16(f + 0x5a, ABuilding());
        Put16(f + 0x5e, ABuilding());
        Put8(f + 0x65, Pick({0, 0, 0, 0, 1, 0x80}));
        Put16(f + 0x82, OneIn(3) ? 0 : AFigure());
        Put8(f + 0x92, Pick({0, 99, 100, 101, 0x7f, 0x80, 0xff}));
        Put32(f + 0x128, OneIn(2) ? 0 : AFigure());
        Put32(f + 0x138, OneIn(2) ? 0 : AFigure());
    }
}

// Figures one after the other, most of them free, for 0x4d05f0.
Args RandomFree()
{
    ClearAll();
    g_salt = static_cast<u32>(g_rng());
    const int most = I(g_figures) - 1, count = Pick({0, 1, 2, 5, 40, 40, 299, 300, 320, 320});
    const int first = OneIn(3) ? most - count + 1 : Rnd(1, most - count + 1);
    const int rare = count > 40 ? 250 : 12, home = OneIn(8) ? 0 : 11, same = Pick({0, 2, 3, 0x80, 0xfe});
    for (const u32 b : {0u, 11u, 12u, 13u, 14u}) {
        Put16(Building(b, 0x10), b == 12 || (b == 11 && OneIn(2)) ? 0x2e : Pick({0x2d, 0x2f, 0x012e, 0}));
    }
    for (int n = first; n < first + count; ++n) {
        const u32 f = Figure(U(n), 0);
        Put8(f + 0x0e, OneIn(rare) ? Pick({0, 2, 0x81}) : 1);
        Put8(f + 0x65, OneIn(rare) ? Pick({1, 0x80}) : 0);
        Put8(f + 0x0a, OneIn(rare) ? Pick({0x32, 0x35, 0x3b, 0xb3}) : 0x33);
        Put8(f + 0x0b, OneIn(rare) ? 5 - same : same);
        Put8(f + 0x38, OneIn(rare) ? Pick({4, 0x0a}) : Pick({0, 3, 5, 9, 0x0b, 0x84, 0x8a}));
        Put32(f + 0x138, OneIn(count > 40 ? 40 : 3) ? Pick({12, 12, 13, 14}) : Pick({0, home}));
        Put16(f + 0x14, Rnd(0, 227));
        Put16(f + 0x16, Rnd(1, 195));
        if (OneIn(10)) {
            Put16(f + 0x14, -1);
        }
    }
    for (int i = 0; i < 30; ++i) { // on their way to one of them
        const u32 f = Figure(U(Rnd(1, most)), 0);
        Put8(f + 0x0a, OneIn(4) ? 0x34 : 0x35);
        Put16(f + 0x82, Rnd(std::min(first, most), std::min(first + 6, most)));
    }
    const int present = Rnd(1, most);
    Put32(kLitPresent, present);
    Put16(Figure(U(present), 0x5a), home);
    Put16(Figure(U(present), 0x3a), Rnd(-1, 999));
    Put32(kLitMapOffset, Pick({0, 114, 5130}));
    const int steps = Pick({0, 10, 100, -1, 0x7ffffffe, -0x7fffffff});
    g_say.steps = steps + Rnd(-1, 1);
    g_say.place = Pick({0, 1, -1, -1, Rnd(1, 300)});
    return {Rnd(-1, 227), Rnd(-1, 227), steps, Pick({-1, -1, 2, same, same, 0x100 + same, same - 0x100}),
            Pick({0, 1, 1, 0x80, 0x100, 0x101, -1})};
}

// What the functions but 0x4d05f0 get.
Args RandomState(Fn fn)
{
    RandomWorld();
    const int f = AFigure();
    const u32 r = Figure(U(f), 0);
    Args a{f};
    g_say.building = OneIn(3) ? 0 : ABuilding();
    g_say.carries = Pick({0, 0, 1, 0x80, 0xff});
    g_say.owned = OneIn(3) ? 0 : AFigure();
    g_say.animal = OneIn(3) ? 0 : AFigure();
    g_say.storage = OneIn(3) ? 0 : ABuilding();
    g_say.altar = OneIn(3) ? Short(r + 0x5a) : OneIn(6) ? 0 : ABuilding();
    g_say.idle = Pick({0, f, AFigure(), AFigure()});
    Wr<u32>(kLitFlag, static_cast<u32>(Pick({0, 0, 1, 0x100, 0x8000})) | 0x10000u); // the word after it is not read
    const u8 action = static_cast<u8>(OneIn(3) ? Rnd(3, 14) : Pick({0, 1, 3, 8, 9, 0x0e, 0x85}));
    switch (fn) {
    case kFire:
        Put8(r + 0x38, action);
        Put32(kLitFires, OneIn(6) ? Pick({0, -1, -0x7fffffff}) : Pick({1, 5, 0x7fffffff}));
        Put8(r + 0x6b, Pick({0, 18, 19, 19, 20, 0x7e, 0x7f, 0x80, 0xfe, 0xff}));
        Put32(kLitDistance, Pick({0, 100}));
        g_say.ruin = OneIn(5) ? Pick({0, -1, -0x7fffffff}) : BuildingAbove0();
        g_say.distance = Pick({-1, 0, 24, 25, 25, 26, 0x7fffffff});
        break;
    case kIntruder:
        Put8(r + 0x38, action);
        Put32(kLitIntruders, OneIn(6) ? Pick({0, -1, -0x7fffffff}) : Pick({1, 5, 0x7fffffff}));
        Put8(r + 0x80, Pick({0, 8, 9, 9, 10, 0x7e, 0x7f, 0x80, 0xfe, 0xff}));
        g_say.intruder = OneIn(5) ? Pick({0, -1, -0x7fffffff}) : FigureAbove0();
        break;
    case kAccepts: {
        a[1] = ABuilding();
        Put8(r + 0x0b, OneIn(10) ? Pick({0x0e, 0x0f, 0x7f, 0x80, 0xff}) : Rnd(0, 13));
        const u32 type = U(Short(Building(U(a[1]), 0x10)));
        Put8(kLitTypeFlags + type - 1, 1);
        Put8(kLitTypeFlags + type, OneIn(6) ? Pick({1, 0x80, 0xff}) : 0);
        Put8(kLitTypeFlags + type + 1, 1);
        break;
    }
    case kReady: { // several of its own
        const bool onlyLast = OneIn(4);
        for (const int n : g_f) {
            const u32 g = Figure(U(n), 0);
            if (n != f && OneIn(2)) {
                Put32(g + 0x138, OneIn(6) ? f + 0x10000 * Pick({1, 0x7fff}) : f);
                Put8(g + 0x0a, Pick({0x31, 0x32}));
            }
            if (onlyLast) {
                Put8(g + 0x92, Pick({0, 99}));
            }
        }
        if (onlyLast && OneIn(2)) {
            const u32 g = Figure(g_figures - 1, 0);
            Put8(g + 0x0a, Rd<u8>(r + 0x0a) == 0x1e ? 0x31 : 0x32);
            Put8(g + 0x0e, 1);
            Put8(g + 0x38, 1);
            Put8(g + 0x65, 0);
            Put8(g + 0x92, 100);
            Put32(g + 0x138, f);
        }
        break;
    }
    case kErrand:
        if (g_say.animal != 0) {
            Wr<u32>(Figure(U(g_say.animal), 0x138), static_cast<u32>(g_rng())); // written over, whatever it is
        }
        break;
    case kGoHome:
        a[1] = Pick({0, 9, 0x0e, 0x1ff, -1});
        break;
    case kWait: {
        const int queue = static_cast<signed char>(Rd<u8>(Building(U(g_say.altar), 0xa1)));
        g_say.level = OneIn(2) ? 1 - queue : Pick({0, 1, 2, 3, 128, -127, 0x101});
        break;
    }
    case kAltar: {
        a[0] = Rnd(6, I(g_buildings) - 8);
        const int part = Rnd(-1, 4);
        Put16(Building(U(a[0]), 0x10), Pick({5, -2, 0x12e, 0x7fff}));
        Put16(Building(U(a[0]), 0x12), part);
        g_say.parts = Pick({0, -1, 1, 2, 6});
        g_say.altarPart = a[0] - part + Rnd(-1, 6);
        break;
    }
    default:
        break;
    }
    return a;
}

constexpr int kFunctionCount = 18;
void RandomCases()
{
    for (int k = 0; k < kFunctionCount; ++k) {
        const Fn fn = static_cast<Fn>(k);
        g_parts = {{0x91e000, 0x91f000}, {0x92e000, 0xa4e000}, {0xdb7000, 0xeab000},
                   {0xef4000, 0xef6000}, {0xf13000, 0xf14000}};
        if (fn == kFree) {
            g_parts.push_back({0x1079000, 0x10ad000}); // the distances
        }
        const int cases = fn == kFree ? 200 : fn == kFire || fn == kIntruder || fn == kAccepts ? 240 : 100;
        for (int e = 0; e < cases; ++e) {
            const bool moved = e % 20 == 0;
            g_figures = e % 40 == 0 ? 2500 : 2000;
            g_buildings = e % 40 == 0 ? 4200 : 4000;
            const Args a = fn == kFree ? RandomFree() : RandomState(fn);
            Case(fn, a, nullptr, nullptr, moved, static_cast<u32>(Pick({I(kNoSelf), 0xf0e4c8, 0, -1})));
        }
    }
    g_figures = 2000;
    g_buildings = 4000;
}

// The figure 3 of the building 10, on its way to 11; the figures 5 and 6, the building 12.
constexpr u32 kLeft = 0x5a5a5a5a; // what every callee without an answer of its own leaves in eax
void Fresh()
{
    ClearAll();
    g_say.eax = kLeft;
    for (const u32 n : {3u, 5u, 6u}) {
        Put8(Figure(n, 0x0e), 1);
        Put8(Figure(n, 0x38), 1);
        Put16(Figure(n, 0x5a), 10);
    }
    Put16(Figure(3, 0x14), 7);
    Put16(Figure(3, 0x16), -2);
    Put16(Figure(3, 0x2c), 21);
    Put16(Figure(3, 0x2e), 22);
    Put16(Figure(3, 0x5e), 11);
    Put16(Figure(6, 0x14), 33);
    Put16(Figure(6, 0x16), 44);
    Put16(Building(10, 0x26), 100);
    Put16(Building(10, 0x28), -3);
    Put16(Building(12, 0x06), 70);
    Put16(Building(12, 0x08), 80);
    Put16(Building(12, 0x26), 71);
    Put16(Building(12, 0x28), 81);
}
bool Goes(u32 f, int x, int y, int action)
{
    return Short(Figure(f, 0x24)) == x && Short(Figure(f, 0x26)) == y && Rd<u8>(Figure(f, 0x38)) == action;
}
// The first call of a callee, if it had any.
const Made *Called(u32 who)
{
    const auto at = std::find_if(g_made.begin(), g_made.end(), [who](const Made &m) { return m.who == who; });
    return at == g_made.end() ? nullptr : &*at;
}
bool CalledWith(u32 who, u32 self, u32 a, u32 b = 0)
{
    const Made *const m = Called(who);
    return m && m->self == self && m->args[0] == a && m->args[1] == b;
}

void HandCarriersAndVendors()
{
    Fresh();
    g_say.building = 12;
    Want(kNext, {3}, "carrier_next: the building 12", 12 * 280);
    Check(Goes(3, 70, 80, 7) && Short(Figure(3, 0x5e)) == 12 && CalledWith(kLitFind, kNoSelf, 3, 12) &&
              CalledWith(kLitRemove, 0, 3, 1),
          "carrier_next: looked for after 11, with the caller's this");
    Fresh();
    Want(kNext, {3}, "carrier_next: home", 2800);
    Check(Goes(3, 100, -3, 9) && Short(Figure(3, 0x5e)) == 11, "carrier_next: to the road of the building 10");
    Put16(Figure(3, 0x5e), -1);
    Want(kNext, {3}, "carrier_next: after the building -1", 2800);
    Check(CalledWith(kLitFind, kNoSelf, 3, 0), "carrier_next: from 0");
    Fresh();
    g_say.building = 12;
    Want(kFirst, {3}, "carrier_first: the building 12", 3 * 388);
    Check(Goes(3, 70, 80, 0x0b) && Short(Figure(3, 0x5e)) == 12 && CalledWith(kLitFind, kNoSelf, 3, 0),
          "carrier_first: looked for from 0");
    Fresh();
    Want(kFirst, {3}, "carrier_first: home", 3 * 388);
    Check(Goes(3, 100, -3, 9), "carrier_first: to the road of the building 10");
    // Records the game has no room for, in tables moved and grown.
    std::memcpy(Mem(Figure(2400, 0)), Mem(Figure(3, 0)), kLitFigureSize);
    std::memcpy(Mem(Building(4150, 0)), Mem(Building(12, 0)), kLitBuildingSize);
    g_figures = 2500;
    g_buildings = 4200;
    g_say.building = 4150;
    Want(kNext, {2400}, "carrier_next: the figure 2400 to the building 4150", 1162000, true);
    Check(Goes(2400, 70, 80, 7) && Short(Figure(2400, 0x5e)) == 4150, "carrier_next: there");
    g_figures = 2000;
    g_buildings = 4000;

    Fresh();
    Case(kTurnBack, {3}, "turn_back: the flag is 0");
    Check(g_made.empty() && Rd<u8>(Figure(3, 0x38)) == 1, "turn_back: nothing done");
    Put16(kLitFlag, 0x100);
    Put16(Figure(3, 0x36), 77);
    Want(kTurnBack, {3}, "turn_back: the flag is 0x100", 0x5a5a5a01);
    Check(Goes(3, 21, 22, 0x0c) && Rd<u16>(Figure(3, 0x36)) == 0, "turn_back: to 21, 22");
    Fresh();
    Want(kHome, {3}, "vendor_home: what the callee left", kLeft);
    Check(Goes(3, 21, 22, 7), "vendor_home: to 21, 22");
    g_say.carries = 0x80;
    Want(kDone, {3}, "vendor_done: something left to carry", kLeft);
    Check(CalledWith(kLitHome, 0, 3) && Rd<u8>(Figure(3, 0x0e)) == 1, "vendor_done: home");
    g_say.carries = 0;
    Want(kDone, {3}, "vendor_done: nothing, with noise above al", 3 * 97);
    Check(!Called(kLitHome) && Rd<u8>(Figure(3, 0x0e)) == 2, "vendor_done: to be deleted");
    Want(kDoneB, {3}, "vendor_done_b: what the callee left", kLeft);
    Check(CalledWith(kLitDone, 0, 3), "vendor_done_b: one call");

    Fresh();
    Want(kGoHome, {3, 0x1ff}, "go_home_action: the action 0x1ff", kLeft);
    Check(Goes(3, 100, -3, 0xff) && g_made.size() == 3 && g_made[1].args[1] == 0x000b0101,
          "go_home_action: 0xff, written after the call");
}

void HandSuperintendents()
{
    Fresh();
    Put32(kLitFires, 1);
    Put8(Figure(3, 0x6b), 18);
    g_say.ruin = 12;
    g_say.distance = 25;
    Want(kFire, {3}, "seek_fire: the 19th time", 0);
    Check(Rd<u8>(Figure(3, 0x6b)) == 19 && g_made.empty(), "seek_fire: counted");
    Want(kFire, {3}, "seek_fire: the 20th time", 1);
    Check(Goes(3, 71, 81, 0x0a) && Rd<u8>(Figure(3, 0x6b)) == 0 && Short(Figure(3, 0x5e)) == 12 &&
              Short(Building(12, 0x30)) == 3 && CalledWith(kLitRuin, 0, 7, U(-2)) && CalledWith(kLitIdle, 0, 71, 81),
          "seek_fire: the figure itself to the building 12");
    Put8(Figure(3, 0x38), 1);
    Put8(Figure(3, 0x6b), 30);
    Put8(Figure(5, 0x6b), 9);
    g_say.distance = 26;
    Want(kFire, {3}, "seek_fire: 26 away", 0);
    Check(Rd<u8>(Figure(3, 0x6b)) == 31 && !Called(kLitIdle), "seek_fire: the count goes on");
    g_say.distance = -1;
    g_say.idle = 5;
    Want(kFire, {3}, "seek_fire: the figure 5 is nearer", 1);
    Check(Goes(5, 71, 81, 0x0a) && Rd<u8>(Figure(3, 0x38)) == 1 && Rd<u8>(Figure(3, 0x6b)) == 0 &&
              Rd<u8>(Figure(5, 0x6b)) == 0 && Short(Building(12, 0x30)) == 5,
          "seek_fire: the figure 5 goes, both counts 0");
    Put8(Figure(3, 0x6b), 0xff);
    Want(kFire, {3}, "seek_fire: the count at 255", 0);
    Check(Rd<u8>(Figure(3, 0x6b)) == 0 && g_made.empty(), "seek_fire: 0, not 256");

    Fresh();
    Put32(kLitIntruders, 1);
    Put8(Figure(3, 0x80), 8);
    g_say.intruder = 6;
    g_say.idle = 5;
    Put16(Figure(6, 0x86), 555);
    Want(kIntruder, {3}, "seek_intruder: the 9th time", 0);
    Check(Rd<u8>(Figure(3, 0x80)) == 9 && g_made.empty(), "seek_intruder: counted");
    Want(kIntruder, {3}, "seek_intruder: the 10th time", 1);
    Check(Goes(5, 33, 44, 0x0c) && Short(Figure(5, 0x82)) == 6 && Short(Figure(6, 0x84)) == 5 &&
              Short(Figure(5, 0x88)) == 555 && Rd<u8>(Figure(3, 0x80)) == 0 && Rd<u8>(Figure(3, 0x38)) == 1 &&
              Called(kLitIntruder) && Called(kLitIntruder)->args[2] == 30 && CalledWith(kLitLink, 0, 5, 6),
          "seek_intruder: the figure 5 for the figure 6, within 30");
    Put8(Figure(3, 0x80), 0x7f);
    g_say.intruder = -1;
    Want(kIntruder, {3}, "seek_intruder: none, the count at 0x80", 0);
    Check(Rd<u8>(Figure(3, 0x80)) == 0 && Called(kLitIntruder), "seek_intruder: the count starts again");
    // The actions that keep them busy: 4 .. 7 and 0xa .. 0xd.
    Put32(kLitFires, 1);
    for (int action = 0; action < 16; ++action) {
        const bool busy = (action >= 4 && action <= 7) || (action >= 10 && action <= 13);
        Put8(Figure(3, 0x38), action);
        Put8(Figure(3, 0x6b), 40);
        Put8(Figure(3, 0x80), 40);
        g_say.ruin = g_say.intruder = 0;
        char line[80];
        std::snprintf(line, sizeof line, "seek_fire, seek_intruder: the action 0x%x", static_cast<unsigned>(action));
        Want(kFire, {3}, line, 0);
        Want(kIntruder, {3}, line, 0);
        Check(Rd<u8>(Figure(3, 0x6b)) == (busy ? 40 : 41) && Rd<u8>(Figure(3, 0x80)) == (busy ? 40 : 0), line);
    }
}

void FreeOnes(u32 first, u32 count)
{
    Fresh();
    Put32(kLitPresent, 3);
    Put32(kLitMapOffset, 114);
    for (u32 n = first; n < first + count; ++n) {
        Put8(Figure(n, 0x0a), 0x33);
        Put8(Figure(n, 0x0b), 2);
        Put8(Figure(n, 0x0e), 1);
        Put16(Figure(n, 0x14), I(n % 228));
        Put16(Figure(n, 0x16), 2);
    }
    g_say.place = -1;
    g_say.steps = 50;
}
void HandFree()
{
    FreeOnes(100, 0);
    Want(kFree, {1, 2, 50, -1, 1}, "free_kind33: nobody", 0);
    Check(!Called(kLitFlood) && !Called(kLitRemove), "free_kind33: no search");
    FreeOnes(100, 1);
    Want(kFree, {1, 2, 50, 2, 0}, "free_kind33: one, exactly as far as it may be", 100);
    Check(CalledWith(kLitFlood, 0, 1, 2) && Rd<s32>(kLitSteps + 4 * (114 + 100 + 456)) == 50 &&
              CalledWith(kLitRemove, 0, 3, 1),
          "free_kind33: the tile 670; the present figure's route given back");
    Want(kFree, {1, 2, 49, 2, 0}, "free_kind33: one step too far", 0);
    Check(!Called(kLitRemove), "free_kind33: the route kept");
    Want(kFree, {1, 2, 50, 3, 0}, "free_kind33: another +0xb", 0);
    Want(kFree, {1, 2, 50, 0x102, 0}, "free_kind33: the kind 0x102 is not 2", 0);
    Put8(Figure(100, 0x0b), 0);
    Want(kFree, {1, 2, 50, 0x100, 0}, "free_kind33: the kind 0x100 is not 0", 0);
    Want(kFree, {1, 2, 50, 0, 0}, "free_kind33: the kind 0", 100);
    for (const int kind : {0x80, 0xfe, 0xff}) {
        Put8(Figure(100, 0x0b), kind);
        Want(kFree, {1, 2, 50, kind, 0}, "free_kind33: a sub-kind of 0x80 or more", 100);
        if (kind != 0xff) { // -1 is any
            Want(kFree, {1, 2, 50, kind - 0x100, 0}, "free_kind33: it is not a number below 0", 0);
        }
    }
    Put8(Figure(100, 0x0b), 2);
    g_say.place = 0;
    Want(kFree, {1, 2, 50, 2, 0}, "free_kind33: no way there", 0);

    const std::pair<u32, u32> full[] = {{299, 398}, {300, 399}, {301, 399}, {340, 399}};
    for (const auto &[count, last] : full) {
        FreeOnes(100, count);
        Put32(Figure(400, 0x138), 12); // the 301st could be let go too
        Put16(Building(12, 0x10), 0x2e);
        char line[80];
        std::snprintf(line, sizeof line, "free_kind33: %u free ones, the last listed", static_cast<unsigned>(count));
        Want(kFree, {1, 2, 50, -1, 1}, line, last);
        Check(Called(kLitFlood) && Called(kLitFlood)->args[2] == std::min(count, 300u) && !Called(kLitDrop) &&
                  Rd<u32>(Figure(400, 0x138)) == 12,
              "free_kind33: at most 300 listed, the one after them not touched");
    }

    // Claimed by the building 12.
    FreeOnes(100, 1);
    Put32(Figure(100, 0x138), 12);
    Put16(Building(12, 0x10), 0x2e);
    for (const u32 n : {200u, 201u, 1999u}) {
        Put8(Figure(n, 0x0a), n == 201 ? 0x34 : 0x35);
        Put16(Figure(n, 0x82), 100);
    }
    Want(kFree, {1, 2, 50, -1, 0x100}, "free_kind33: only the flag's low byte counts", 0);
    Check(Rd<u32>(Figure(100, 0x138)) == 12, "free_kind33: still claimed");
    Want(kFree, {1, 2, 50, -1, 1}, "free_kind33: let go by the building 12", 100);
    Check(Rd<u32>(Figure(100, 0x138)) == 0 && Rd<u8>(Figure(200, 0x38)) == 6 && Rd<u8>(Figure(201, 0x38)) == 0 &&
              Rd<u8>(Figure(1999, 0x38)) == 6 && Called(kLitDrop) && Called(kLitDrop)->args[0] == 2000,
          "free_kind33: the callee gets 2000, those after it the action 6");
    Put32(Figure(100, 0x138), 12);
    Put16(Building(12, 0x10), 0x12e);
    Want(kFree, {1, 2, 50, -1, 1}, "free_kind33: a building of the type 0x12e keeps it", 0);
    Put32(Figure(100, 0x138), 10);
    Want(kFree, {1, 2, 50, -1, 0}, "free_kind33: the present figure's building's own", 100);
    Check(Rd<u32>(Figure(100, 0x138)) == 10, "free_kind33: it stays its own");
    Put32(Figure(100, 0x138), 0x1000a);
    Want(kFree, {1, 2, 50, -1, 0}, "free_kind33: 0x1000a is not the building 10", 0);

    // The last figures of the table, as the game has it and grown.
    FreeOnes(1999, 1);
    Want(kFree, {1, 2, 50, -1, 0}, "free_kind33: the figure 1999", 1999);
    for (const u32 last : {2000u, 2499u}) {
        FreeOnes(last, 1);
        Put32(Figure(last, 0x138), 12);
        Put16(Building(12, 0x10), 0x2e);
        Put8(Figure(2450, 0x0a), 0x35);
        Put16(Figure(2450, 0x82), I(last));
        g_figures = 2500;
        Want(kFree, {1, 2, 50, -1, 1}, "free_kind33: past the game's last figure", last, true);
        Check(Called(kLitDrop) && Called(kLitDrop)->args[0] == 2500 && Rd<u8>(Figure(2450, 0x38)) == 6,
              "free_kind33: the callee gets 2500");
        g_figures = 2000;
    }
}

void HandAccepts()
{
    Fresh();
    for (int kind = 0; kind < 14; ++kind) {
        Put8(Figure(3, 0x0b), kind);
        char line[80];
        std::snprintf(line, sizeof line, "walker_accepts: the sub-kind 0x%x", static_cast<unsigned>(kind));
        Want(kAccepts, {3, 12}, line, kind == 5 || kind == 7 ? 0 : kLeft);
        Check(g_made.size() == 1 && g_made[0].who == kServices[kind] && g_made[0].args[0] == 12, line);
    }
    Put8(Figure(3, 0x0b), 14);
    Want(kAccepts, {3, 12}, "walker_accepts: the sub-kind 0xe", 0);
    Put8(Figure(3, 0x0b), 0xff);
    Want(kAccepts, {3, 12}, "walker_accepts: the sub-kind 0xff", 0);
    Put8(Figure(3, 0x0b), 0);
    Put16(Building(12, 0x4a), 0x100);
    Want(kAccepts, {3, 12}, "walker_accepts: the building's +0x4a", 0xd00);
    Put16(Building(12, 0x4a), 0);
    Put16(Building(12, 0x10), -1);
    Put8(0xef60af, 0x80);
    Want(kAccepts, {3, 12}, "walker_accepts: the byte of the type -1", 0xd00);
    Check(g_made.empty(), "walker_accepts: no call");
}

void HandHunters()
{
    Fresh();
    g_say.owned = 6;
    const std::pair<int, u32> kinds[] = {{0x1e, 0x31}, {0x4c, 0x4c}, {0x4b, 0x32}, {0x4d, 0x32}, {0, 0x32}};
    for (const auto &[kind, wanted] : kinds) {
        Put8(Figure(3, 0x0a), kind);
        Want(kOwned, {3}, "hunter_owned: to the figure 6", kLeft);
        Check(CalledWith(kLitOwned, kNoSelf, 3, wanted) && Goes(3, 33, 44, 7) && Rd<u32>(Figure(3, 0x164)) == 6,
              "hunter_owned: the kind it asks for, with the caller's this");
    }
    g_say.owned = 0;
    Want(kOwned, {3}, "hunter_owned: none", kLeft);
    Check(CalledWith(kLitGoHome, kNoSelf, 3, 9), "hunter_owned: home with the action 9");

    const auto animal = [](u32 n, int kind, int ready) {
        Put8(Figure(n, 0x0e), 1);
        Put8(Figure(n, 0x0a), kind);
        Put16(Figure(n, 0x14), 33);
        Put16(Figure(n, 0x16), 44);
        Put8(Figure(n, 0x92), ready);
        Put32(Figure(n, 0x138), 3);
    };
    Fresh();
    Put8(Figure(3, 0x0a), 0x1e);
    animal(6, 0x31, 99);
    Want(kReady, {3}, "hunter_ready: at 99", kLeft);
    Check(CalledWith(kLitGoHome, kNoSelf, 3, 14), "hunter_ready: home with the action 0xe");
    animal(6, 0x31, 100);
    Want(kReady, {3}, "hunter_ready: at 100", kLeft);
    Check(Goes(3, 33, 44, 0x0c) && CalledWith(kLitLink, 0, 3, 6) && Short(Figure(3, 0x82)) == 6,
          "hunter_ready: to the figure 6");
    animal(6, 0x31, 100);
    Put32(Figure(6, 0x138), 0x10003);
    Want(kReady, {3}, "hunter_ready: claimed by 0x10003, not 3", kLeft);
    Check(CalledWith(kLitGoHome, kNoSelf, 3, 14), "hunter_ready: another's");
    animal(6, 0x32, 0xff);
    Want(kReady, {3}, "hunter_ready: the kind 0x32 for the kind 0x1e", kLeft);
    Check(!Called(kLitLink), "hunter_ready: not that one");
    Put8(Figure(3, 0x0a), 0x1f);
    Want(kReady, {3}, "hunter_ready: the kind 0x32 for the kind 0x1f", kLeft);
    Check(CalledWith(kLitLink, 0, 3, 6), "hunter_ready: that one");
    // The last figure, and the number that means none: 2000 in the game, the count of a larger table.
    const struct {
        u32 number, count;
        bool found;
        const char *what;
    } ends[] = {{1999, 2000, true, "hunter_ready: the figure 1999"},
                {2000, 2000, false, "hunter_ready: a record past the last of 2000 figures"},
                {2000, 2500, true, "hunter_ready: the figure 2000 of 2500"},
                {2499, 2500, true, "hunter_ready: the figure 2499 of 2500"},
                {2500, 2500, false, "hunter_ready: a record past the last of 2500 figures"}};
    for (const auto &e : ends) {
        Fresh();
        Put8(Figure(3, 0x0a), 0x1e);
        animal(e.number, 0x31, 100);
        g_figures = e.count;
        Want(kReady, {3}, e.what, kLeft, e.count > 2000);
        Check(e.found ? CalledWith(kLitLink, 0, 3, e.number) : CalledWith(kLitGoHome, kNoSelf, 3, 14), e.what);
        g_figures = 2000;
    }
}

void HandPriests()
{
    Fresh();
    Want(kErrand, {3}, "priest_errand: nothing to do", 0);
    g_say.storage = 12;
    Want(kErrand, {3}, "priest_errand: the storage 12", 0x5a5a5a01);
    Check(Goes(3, 71, 81, 8) && Short(Figure(3, 0x5e)) == 12, "priest_errand: to its road");
    Fresh();
    g_say.animal = 6;
    Put8(Figure(6, 0x0a), 0x4c);
    Put8(Figure(6, 0x0b), 3);
    Want(kErrand, {3}, "priest_errand: the animal 6", 0x5a5a5a01);
    Check(Rd<u8>(Figure(3, 0x38)) == 7 && Short(Figure(3, 0x82)) == 6 && Rd<u32>(Figure(6, 0x138)) == 3 &&
              !Called(kLitUnlink) && !Called(kLitStorage),
          "priest_errand: claimed");
    Put8(Figure(6, 0x0b), 2);
    Put32(Figure(6, 0x138), 0x7fff0005);
    Want(kErrand, {3}, "priest_errand: of the kind 0x4c, 2", 0x5a5a5a01);
    Check(CalledWith(kLitUnlink, 0xf0e4c8, 6, 3),
          "priest_errand: those the animal has claimed itself are let go, after it is claimed");

    Fresh();
    g_say.altar = 12;
    Put8(Figure(3, 0x12), 6);
    Want(kReserve, {3}, "altar_reserve: the address of the altar's record", 0x92f378 + core::site::g_imageShift);
    Check(Rd<u8>(Building(12, 0xa1)) == 0xff && Rd<u8>(Figure(3, 0x38)) == 12 && Rd<u8>(Figure(3, 0x11)) == 6 &&
              CalledWith(kLitPart, 0, 10),
          "altar_reserve: from 0 to -1");

    Put8(Building(12, 0xa1), 1);
    Put16(Building(10, 0x50), 1);
    Want(kWait, {3}, "altar_wait: one is first", 0x101);
    Check(Rd<u16>(Building(10, 0x50)) == 0 && Rd<u8>(Figure(3, 0x0e)) == 1, "altar_wait: the ceremony is over");
    Put8(Building(12, 0xa1), 0x80);
    Put8(Building(12, 0x9f), 1);
    Put16(Building(10, 0x50), 0x100);
    Want(kWait, {3}, "altar_wait: a ceremony", 0x180);
    Check(Rd<u16>(Building(10, 0x50)) == 0x100 && !Called(kLitLevel), "altar_wait: it goes on");
    // Three priests: with a figure brought along, for a figure of the kind 0x4c, with goods.
    Put8(Building(12, 0xa1), 0);
    Put8(Building(12, 0x9f), 0);
    Put32(Figure(3, 0x128), 6);
    g_say.level = 1;
    Want(kWait, {3}, "altar_wait: a figure brought along, the last of 1", 0xffffffff);
    Check(Rd<u8>(Figure(6, 0x0e)) == 2 && Rd<u8>(Figure(3, 0x0e)) == 2 && Rd<u8>(Building(12, 0x9f)) == 2 &&
              Rd<u8>(Building(12, 0xa1)) == 0 && Rd<u16>(Building(10, 0x50)) == 1 && Rd<u8>(Building(10, 0x32)) == 24,
          "altar_wait: the offering 2, the queue from 0 again");
    Put16(Building(10, 0x50), 0);
    Put8(Building(12, 0xa1), 0x80);
    Put32(Figure(3, 0x128), 0);
    Put16(Figure(3, 0x82), 6);
    Put8(Figure(6, 0x0a), 0x4c);
    Want(kWait, {3}, "altar_wait: a figure of the kind 0x4c", 0xffffffff);
    Check(Rd<u8>(Building(12, 0x9f)) == 3 && Rd<u8>(Building(12, 0xa1)) == 0x7f, "altar_wait: 3; -128 wraps to 127");
    Put16(Building(10, 0x50), 0);
    Put8(Building(12, 0xa1), 0);
    Put8(Figure(6, 0x0a), 0x4b);
    g_say.level = 5;
    Want(kWait, {3}, "altar_wait: goods, the first of 5", 0xfffffffb);
    Check(Rd<u8>(Building(12, 0x9f)) == 1 && Rd<u8>(Building(12, 0xa1)) == 0xff, "altar_wait: 1; the queue at -1");

    Fresh();
    g_say.altar = 12;
    Put8(Figure(3, 0x38), 0x0c);
    Put8(Building(12, 0xa1), 5);
    Want(kRelease, {3}, "altar_release: it has queued", 0x1ff); // 10 * 35, al from 0 to 255
    Check(Rd<u8>(Building(12, 0xa1)) == 5 && Rd<u8>(Building(10, 0x9e)) == 0xff && g_made.empty(),
          "altar_release: only the priests' number");
    Put8(Figure(3, 0x38), 1);
    const u32 record = 0x92f378 + core::site::g_imageShift;
    const std::pair<int, int> queues[] = {{5, 4}, {1, 0}, {0, 0}, {0xff, 0}, {0x81, 0}, {0x80, 0x7f}};
    for (const auto &[before, after] : queues) {
        Put8(Building(12, 0xa1), before);
        Put8(Building(10, 0x9e), 0x34);
        Want(kRelease, {3}, "altar_release: before it has queued", (record & 0xffffff00u) | 0x33);
        Check(Rd<u8>(Building(12, 0xa1)) == after, "altar_release: one less, not below 0");
    }

    Fresh();
    Put16(Building(20, 0x10), 5);
    Put16(Building(20, 0x12), 2);
    g_say.parts = 4;
    g_say.altarPart = 21;
    Want(kAltar, {20}, "altar_part: the last of the parts 18 .. 21", 21);
    Check(g_made.size() == 5 && CalledWith(kLitCount, 0xfe5100, 5) && CalledWith(kLitIsAltar, 0xfe5100, 18),
          "altar_part: from the first part, with the object 0xfe5100");
    g_say.parts = 3;
    Want(kAltar, {20}, "altar_part: past the last of 3 parts", 0);
    Check(g_made.size() == 4, "altar_part: three asked");
    g_say.parts = 0;
    g_say.altarPart = 18;
    Want(kAltar, {20}, "altar_part: no parts", 0);
    Check(g_made.size() == 1, "altar_part: none asked");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const auto figures = [](u32 field, u32 size) { return ri::Region{0xdbd788 + field, size, 0x184, 2000}; };
    const auto buildings = [](u32 field, u32 size) { return ri::Region{0x92e658 + field, size, 0x118, 4000}; };
    const ri::Region to = figures(0x24, 4), action = figures(0x38, 1), route = figures(0x3a, 2);
    const ri::Region owners{0xef4fe8, 2, 2, 1000}, numbers{0xf13958, 8};
    const ri::Region part{0xfe463c, 4, 16, 170}, unwritten{0x91ea0c, 4};
    const std::vector<ri::Region> carrier = {to, action, figures(0x5e, 2), route, owners};
    const std::vector<ri::Region> vendor = {figures(0x0e, 1), to, action, route, owners};
    // The search over a list: 0xcb10 tiles, the distances with a row more on either side.
    const std::vector<ri::Region> search = {{0xffa580, 0x32c40},  {0x10790d0, 0x33360}, {0x10ac0a0, 0x32c40},
                                            {0x102d1c4, 4},       {0x102d1f4, 12},      {0x10df2c0, 4}};
    const auto with = [&search](std::vector<ri::Region> v) {
        v.insert(v.end(), search.begin(), search.end());
        return v;
    };
    // In the order of Fn.
    g_functions = {
        {&zr::kCarrierGoNextBuilding, "carrier_next", 0x4ab640, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8d}, T, 1,
         2, carrier, {{O, kLitFind}, {O, kLitRemove}}},
        {&zr::kCarrierGoFirstBuilding, "carrier_first", 0x4ab770, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x6a, 0x00}, T,
         1, 2, carrier, {{O, kLitFind}, {O, kLitRemove}}},
        {&zr::kFigureTurnBackIfFlag, "turn_back", 0x4b5eb0, {0x66, 0x83, 0x3d, 0x12, 0x93, 0xfe, 0x00, 0x00}, C, 1, 2,
         {to, figures(0x36, 2), action, route, owners}, {{O, kLitRemove}}},
        {&zr::kSuperintendentSeekFire, "seek_fire", 0x4cd450, {0xa1, 0x44, 0xec, 0x91, 0x00, 0x55, 0x56, 0x57}, C, 1,
         28, {to, action, figures(0x5e, 2), figures(0x6b, 1), buildings(0x30, 2), {0x91ec38, 4}, {0x91ec40, 4},
              numbers, route, owners}, {{O, kLitRuin}, {O, kLitIdle}, {O, kLitRemove}}},
        {&zr::kSuperintendentSeekIntruder, "seek_intruder", 0x4cd5b0, {0xa1, 0xd4, 0x57, 0xef, 0x00, 0x53, 0x55, 0x56},
         C, 1, 26, with({to, action, figures(0x80, 1), figures(0x82, 4), figures(0x88, 2), figures(0x10c, 4),
                         {0xdbb834, 4}, {0xdb6ed4, 4}, {0xdb6d44, 400}, {0xdb6bb4, 400}, numbers, route, owners}),
         {{W, kLitIntruder}, {O, kLitIdle}, {O, kLitLink}, {O, kLitRemove}}},
        {&zr::kVendorGoHome, "vendor_home", 0x4ce220, {0x8b, 0x4c, 0x24, 0x04, 0x6a, 0x01, 0x51, 0x8d}, C, 1, 0,
         {to, action, route, owners}, {{O, kLitRemove}}},
        {&zr::kVendorHomeOrDone, "vendor_done", 0x4ce2d0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x56, 0xe8, 0x85}, C, 1, 2,
         vendor, {{O, kLitCarries}, {O, kLitHome}}},
        {&zr::kVendorHomeOrDoneB, "vendor_done_b", 0x4ce400, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0xc6, 0xfe}, C, 1, 0,
         vendor, {{O, kLitDone}}},
        {&zr::kFindFreeKind33, "free_kind33", 0x4d05f0, {0x81, 0xec, 0x60, 0x09, 0x00, 0x00, 0x53, 0x8a}, C, 5, 42,
         with({action, figures(0x82, 2), figures(0x10c, 4), figures(0x138, 4), {0xe7afd4, 4}, route, owners}),
         {{O, kLitIs33}, {O, kLitDrop}, {O, kLitFlood}, {O, kLitRemove}}},
        {&zr::kWalkerAcceptsBuilding, "walker_accepts", 0x4e9310, {0x8b, 0x4c, 0x24, 0x08, 0x53, 0x8d, 0x04, 0xcd}, C,
         2, 20, {unwritten},
         {{W, 0x4e9160}, {O, 0x4e8f20}, {W, 0x4e8f80}, {O, 0x4e9000}, {W, 0x4e8fe0}, {W, 0x469300}, {O, 0x4e9100},
          {O, 0x4e8fb0}, {W, 0x4e90d0}, {W, 0x4e9140}, {W, 0x4e8f50}, {W, 0x4e9230}, {W, 0x4e9260}}},
        {&zr::kHunterGoOwnedAnimal, "hunter_owned", 0x4f7c40, {0x53, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x10, 0x8b}, T, 1, 4,
         {to, action, figures(0x164, 4), route, owners}, {{O, kLitOwned}, {O, kLitGoHome}, {O, kLitRemove}}},
        {&zr::kHunterGoReadyAnimal, "hunter_ready", 0x4f7ce0, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57}, T, 1,
         16, {to, action, figures(0x82, 2), figures(0x10c, 4), figures(0x138, 4), route, owners},
         {{O, kLitLink}, {O, kLitGoHome}, {O, kLitRemove}}},
        {&zr::kFigureGoHomeWithAction, "go_home_action", 0x4f7ff0, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x6a, 0x01, 0x51}, T,
         2, 0, {to, action, route, owners}, {{O, kLitRemove}}},
        {&zr::kPriestChooseErrand, "priest_errand", 0x4e9930, {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57}, C, 1, 8,
         {to, action, route, figures(0x5e, 2), figures(0x82, 2), figures(0x10c, 4), figures(0x138, 4), owners},
         {{O, kLitAnimal}, {O, kLitLink}, {O, kLitUnlink}, {O, kLitStorage}, {O, kLitRemove}}},
        {&zr::kPriestAltarReserve, "altar_reserve", 0x4ea140, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0x40}, C, 1, 0,
         {figures(0x11, 1), action, buildings(0xa1, 1), part, unwritten}, {{O, kLitPart}}},
        {&zr::kPriestAltarWait, "altar_wait", 0x4ea1a0, {0x8b, 0x44, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d}, C, 1, 16,
         {figures(0x0e, 1), buildings(0x32, 1), buildings(0x50, 2), buildings(0x9f, 1), buildings(0xa1, 1), part,
          unwritten}, {{O, kLitPart}, {O, kLitLevel}}},
        {&zr::kPriestAltarRelease, "altar_release", 0x4ea2b0, {0x8b, 0x44, 0x24, 0x04, 0x56, 0x8d, 0x0c, 0x40}, C, 1, 4,
         {buildings(0x9e, 1), buildings(0xa1, 1), part, unwritten}, {{O, kLitPart}}},
        {&zr::kBuildingAltarPart, "altar_part", 0x4ea390, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04}, C, 1, 6,
         {part, unwritten}, {{O, kLitCount}, {W, kLitIsAltar}}},
    };
    CheckRegistrations();
    Begin(g_functions.size());
    const std::pair<u32, const void *> fakes[] = {
        {kLitRemove, reinterpret_cast<const void *>(&FakeRemove)},
        {kLitFind, reinterpret_cast<const void *>(&FakeFind)},
        {kLitLink, reinterpret_cast<const void *>(&FakeLink)},
        {kLitUnlink, reinterpret_cast<const void *>(&FakeUnlink)},
        {kLitRuin, reinterpret_cast<const void *>(&FakeRuin)},
        {kLitIdle, reinterpret_cast<const void *>(&FakeIdle)},
        {kLitIntruder, reinterpret_cast<const void *>(&FakeIntruder)},
        {kLitCarries, reinterpret_cast<const void *>(&FakeCarries)},
        {kLitHome, reinterpret_cast<const void *>(&FakeOne<kLitHome>)},
        {kLitDone, reinterpret_cast<const void *>(&FakeOne<kLitDone>)},
        {kLitIs33, reinterpret_cast<const void *>(&FakeIs33)},
        {kLitDrop, reinterpret_cast<const void *>(&FakeDrop)},
        {kLitFlood, reinterpret_cast<const void *>(&FakeFlood)},
        {kLitOwned, reinterpret_cast<const void *>(&FakeOwned)},
        {kLitGoHome, reinterpret_cast<const void *>(&FakeGoHome)},
        {kLitNone, reinterpret_cast<const void *>(&FakeNone)},
        {kLitAnimal, reinterpret_cast<const void *>(&FakeAnimal)},
        {kLitStorage, reinterpret_cast<const void *>(&FakeStorage)},
        {kLitPart, reinterpret_cast<const void *>(&FakePart)},
        {kLitLevel, reinterpret_cast<const void *>(&FakeLevel)},
        {kLitCount, reinterpret_cast<const void *>(&FakeCount)},
        {kLitIsAltar, reinterpret_cast<const void *>(&FakeIsAltar)},
        {0x4e9160, reinterpret_cast<const void *>(&FakeOne<0x4e9160>)},
        {0x4e8f20, reinterpret_cast<const void *>(&FakeOne<0x4e8f20>)},
        {0x4e8f80, reinterpret_cast<const void *>(&FakeOne<0x4e8f80>)},
        {0x4e9000, reinterpret_cast<const void *>(&FakeOne<0x4e9000>)},
        {0x4e8fe0, reinterpret_cast<const void *>(&FakeOne<0x4e8fe0>)},
        {0x4e9100, reinterpret_cast<const void *>(&FakeOne<0x4e9100>)},
        {0x4e8fb0, reinterpret_cast<const void *>(&FakeOne<0x4e8fb0>)},
        {0x4e90d0, reinterpret_cast<const void *>(&FakeOne<0x4e90d0>)},
        {0x4e9140, reinterpret_cast<const void *>(&FakeOne<0x4e9140>)},
        {0x4e8f50, reinterpret_cast<const void *>(&FakeOne<0x4e8f50>)},
        {0x4e9230, reinterpret_cast<const void *>(&FakeOne<0x4e9230>)},
        {0x4e9260, reinterpret_cast<const void *>(&FakeOne<0x4e9260>)}};
    for (const auto &[at, fake] : fakes) {
        WriteJump(at, fake);
    }
    WithMovedTables([] { return 0; }); // the other place is there from now on (PlaceOfBuilding)
    HandCarriersAndVendors();
    HandSuperintendents();
    HandFree();
    HandAccepts();
    HandHunters();
    HandPriests();
    RandomCases();
    Check(g_movedRuns >= 110, "some of the calls with the tables at another place");
    return Finish();
}
