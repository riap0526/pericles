// The offline comparison's inputs for the missiles, the carts and what is thrown at a building
// (offline_missile_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Assumed, as the original does not check it: the square a figure is made on lies on the map, so that its tile lies in
// the tables of the tiles; the present figure (0xef57ec) and the numbers given are records of their tables. The
// target's square is not looked up anywhere: it may be any. A missile's kind is 0x2d or 0x34, as at all its call sites.
//
// 0x4104d0 asks whether a square is on the screen only for the effects 0 .. 9, so the view has no part in the effect
// 0xb here.
#include "games/zeus/reimpl/offline/offline_missile_inputs.h"

#include "games/zeus/reimpl/offline/offline_people_state.h"

#include <algorithm>

namespace zeus::reimpl::offline {

namespace {

using namespace people;

constexpr DWORD kClears92 = 0x777286;     // byte
constexpr DWORD kScience = 0x6aa4e0;      // dword: 1 while the names of the sciences' levels are in use
constexpr DWORD kScienceFirst = 0x902bb0; // word: 1, the first of them is had
constexpr DWORD kEffectCount = 0x666808, kEffectLast = 0x66680c; // dwords
constexpr int kMostEffects = 0x2ee;
constexpr int kCarrier = 4;

int AnyFigure(Feed &f) { return OneIn(f, 10) ? kGameFigures - 1 : 1 + Spread(f, kGameFigures - 2); }
int AnyBuilding(Feed &f) { return OneIn(f, 10) ? kGameBuildings - 1 : Spread(f, kGameBuildings - 1); }

// The map's size: the snapshot's own, or one of 160 squares a side in the middle of the tables.
int MapSide(State &s, DWORD side)
{
    Feed &f = s.feed();
    if (!f.Snapshot()) {
        s.Long(kMapWidth, 160);
        s.Long(kMapHeight, 160);
        s.Long(kMapFirst, 34 * kRow + 34);
    }
    return Get<s32>(f, side);
}
int Coordinate(Feed &f, int size) { return OneIn(f, 8) ? size - 1 : Spread(f, size - 1); }

// A figure in use on a square of the map, everything else in its record at random.
void Person(State &s, int n, int kind)
{
    Feed &f = s.feed();
    const int x = Coordinate(f, MapSide(s, kMapWidth)), y = Coordinate(f, MapSide(s, kMapHeight));
    s.Noise(Figure(n, 0), ::zeus::kFigureTable.size);
    s.Word(Figure(n, 8), 0); // the next one on its tile
    s.Byte(Figure(n, 0xa), kind);
    s.Byte(Figure(n, 0xe), 1);
    s.Word(Figure(n, 0x14), x);
    s.Word(Figure(n, 0x16), y);
    s.Long(Figure(n, 0x20), Get<s32>(f, kMapFirst) + y * kRow + x);
    s.Word(Figure(n, 0x3a), 0);
}

bool Put(State &s, const Input &in)
{
    const bool on = s.feed().Compare(in);
    s.Back();
    return on;
}

// --- 0x4d9d70

// A target: at the figure's own square, near it in any direction, anywhere on the map, or off it.
int Target(Feed &f, int from, int size)
{
    switch (f.Rnd(0, 7)) {
    case 0: return from;
    case 1:
    case 2:
    case 3: return from + f.Rnd(-12, 12);
    case 4: return Choose(f, {0, -1, size - 1, size, -40000, 40000});
    default: return Coordinate(f, size);
    }
}

bool LaunchCase(Feed &f, int i)
{
    State s(f, true);
    const int width = MapSide(s, kMapWidth), height = MapSide(s, kMapHeight);
    const int shooter = AnyFigure(f);
    const int kind = Choose(f, {0x27, 0x2e, 0x43, 0x43, 0x26, 0x28, 0x2d, 0x2f, 0x42, 0x44, 1, 0xff});
    Person(s, shooter, kind);
    int present = shooter;
    if (OneIn(f, 3)) { // the present figure is another, now and then the figure 0
        present = OneIn(f, 6) ? 0 : AnyFigure(f);
        if (present != shooter) {
            Person(s, present, Choose(f, {0x27, 0x2e, 0x43, 0x43, 0x26, 0x44}));
        }
    }
    s.Long(kCurrentFigure, present);
    s.Byte(Figure(shooter, 0x78), Choose(f, {0, 1, 0x7f, 0xed, 0xee, 0xff, f.Rnd(0, 255)})); // 0x12 is added to it
    s.Byte(kClears92, Choose(f, {0, 1, 1, 0x80}));
    Input in;
    in.args[0] = shooter;
    in.args[1] = Coordinate(f, width);
    in.args[2] = Coordinate(f, height);
    in.args[3] = Target(f, in.args[1], width);
    in.args[4] = Target(f, in.args[2], height);
    in.args[5] = i % 2 == 0 ? 0x2d : 0x34;
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 1);
    return Put(s, in);
}

// --- 0x4adf30

bool TrainCase(Feed &f, int i)
{
    State s(f, true);
    const int carrier = OneIn(f, 20) ? 0 : AnyFigure(f), home = AnyBuilding(f);
    Person(s, carrier, kCarrier);
    s.Long(kCurrentFigure, carrier);
    s.Noise(Building(home, 0), ::zeus::kBuildingTable.size);
    s.Byte(Building(home, 0), 1);
    s.Byte(Building(home, 1), Choose(f, {0, 1, 1, 1, 9, 0xff})); // whose it is
    s.Word(Figure(carrier, 0x5a), home);
    s.Word(Figure(carrier, 0x74), Choose(f, {100, 200, 300, 400, 0, 99, 101, 199, 299, 399, 401, 499, 500, 800, -1,
                                             -100, -101, -32768, 32767, f.Rnd(0, 900)}));
    s.Byte(Figure(carrier, 0xb), Choose(f, {0xb, 0xb, 0xa, 0xc, 1, f.Rnd(0, 255)})); // the good
    s.Long(kScience, Choose(f, {0, 0, 1, 1, 2}));
    s.Word(kScienceFirst, Choose(f, {0, 0, 1, 2, 0x101}));
    Input in;
    in.args[0] = i % 3 == 0 ? static_cast<s32>(f.Bits()) : Choose(f, {6, 0, 1, 7, 0xff, 0x106, -1, f.Rnd(0, 255)});
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 5);
    return Put(s, in);
}

// --- 0x4127e0

bool EffectCase(Feed &f, int)
{
    State s(f, true);
    Input in;
    in.args[0] = AnyFigure(f);
    in.args[1] = AnyBuilding(f);
    Person(s, in.args[0], f.Rnd(1, 0x60));
    const int x = Get<s16>(f, Figure(in.args[0], 0x14)), y = Get<s16>(f, Figure(in.args[0], 0x16));
    const int width = MapSide(s, kMapWidth), height = MapSide(s, kMapHeight);
    s.Noise(Building(in.args[1], 0), ::zeus::kBuildingTable.size);
    s.Word(Building(in.args[1], 6), OneIn(f, 12) ? Choose(f, {-32768, 32767, -1}) : Target(f, x, width));
    s.Word(Building(in.args[1], 8), OneIn(f, 12) ? Choose(f, {-32768, 32767, -1}) : Target(f, y, height));
    s.Long(kEffectCount, OneIn(f, 5) ? Choose(f, {kMostEffects - 1, kMostEffects, kMostEffects + 1, -1})
                                     : Choose(f, {0, 1, f.Rnd(2, 700), f.Rnd(2, 700)}));
    s.Long(kEffectLast, f.Rnd(0, 5000));
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 1);
    return Put(s, in);
}

template <typename C> bool Cases(Feed &f, int count, C one)
{
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!one(f, i)) {
            return false;
        }
    }
    return true;
}

// The city's own figures in use, at most so many, from one chosen at random on.
template <typename C> bool OwnFigures(Feed &f, int most, C one)
{
    int n = f.Rnd(1, kGameFigures - 1);
    for (int i = 1; i < kGameFigures && most > 0; ++i, n = n % (kGameFigures - 1) + 1) {
        if (Get<u8>(f, Figure(n, 0xe)) != 1) {
            continue;
        }
        --most;
        if (!one(f, n)) {
            return false;
        }
    }
    return true;
}

} // namespace

void MissileLaunchSynthetic(Feed &f) { Cases(f, 800, LaunchCase); }

void MissileLaunchReal(Feed &f)
{
    const auto own = [](Feed &g, int n) { // the figure n at the city's next one, or beside itself
        State s(g, true);
        const int x = Get<s16>(g, Figure(n, 0x14)), y = Get<s16>(g, Figure(n, 0x16));
        Input in;
        in.args[0] = n;
        in.args[1] = x;
        in.args[2] = y;
        in.args[3] = x + g.Rnd(-12, 12);
        in.args[4] = y + g.Rnd(-12, 12);
        in.args[5] = OneIn(g, 2) ? 0x2d : 0x34;
        s.Long(kCurrentFigure, n);
        Random(s);
        return Put(s, in);
    };
    if (OwnFigures(f, 60, own)) {
        Cases(f, 150, LaunchCase);
    }
}

void CartTrainSynthetic(Feed &f) { Cases(f, 800, TrainCase); }

void CartTrainReal(Feed &f)
{
    const auto own = [](Feed &g, int n) {
        State s(g, true);
        const int home = Get<s16>(g, Figure(n, 0x5a));
        if (home < 0 || home >= kGameBuildings) {
            return true;
        }
        s.Long(kCurrentFigure, n);
        s.Word(Figure(n, 0x74), 100 * g.Rnd(1, 5));
        Random(s);
        Input in;
        in.args[0] = 6;
        return Put(s, in);
    };
    if (OwnFigures(f, 60, own) && Cases(f, 150, TrainCase)) {
        // The game's end values come after these, on the state they leave. The function is a figure's own turn, and
        // between two rounds, where a snapshot is taken, the figure whose turn it is lies one past the last.
        int turn = 1; // a city without people
        for (int n = 1; n < kGameFigures; ++n) {
            const int home = Get<s16>(f, Figure(n, 0x5a));
            if (Get<u8>(f, Figure(n, 0xe)) == 1 && home > 0 && home < kGameBuildings) {
                turn = n;
                break;
            }
        }
        *f.At<s32>(kCurrentFigure) = turn;
        f.Commit(kCurrentFigure, 4);
    }
}

void EffectAtBuildingSynthetic(Feed &f) { Cases(f, 600, EffectCase); }

void EffectAtBuildingReal(Feed &f)
{
    const auto own = [](Feed &g, int n) { // at a building of the city, or the building 0
        State s(g, true);
        Input in;
        in.args[0] = n;
        for (int tries = 0; tries < 50 && Get<u8>(g, Building(in.args[1], 0)) != 1; ++tries) {
            in.args[1] = g.Rnd(0, std::clamp(Get<s32>(g, kHighestBuilding), 0, kGameBuildings - 1));
        }
        Random(s);
        return Put(s, in);
    };
    if (OwnFigures(f, 60, own)) {
        Cases(f, 150, EffectCase);
    }
}

} // namespace zeus::reimpl::offline
