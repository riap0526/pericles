// The offline comparison's inputs for the herds and for the step over all companies (offline_herd_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// What the original trusts, and these states keep: a herd's place and an animal's lie in the map, some tiles from its
// edge (no step's tile is checked); a herd's kind is one a figure can have (its low word; the high one is anything); a
// company's members are figures of the table, a figure's +0x60 is a company 0 .. 99; an attacker's formation is one of
// the 0x12 there are and its event the special one (0x8c), which has a place of its own; the ways' grid is closed all
// around the map, or a search would leave the tables.
#include "games/zeus/reimpl/offline/offline_herd_inputs.h"

#include "games/zeus/reimpl/offline/offline_people_state.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline {

namespace {

using namespace people;
using core::reimpl::offline::kNoThis;

constexpr DWORD kEditorMode = 0x665e2c;
constexpr DWORD kBoarKind = 0x641f70, kBoarMask = 0x641f74, kBoarMost = 0x641f78;
constexpr DWORD kWolfKind = 0x641fa0, kWolfMask = 0x641fa4, kWolfMost = 0x641fa8, kWolvesDieOut = 0x641fac;
constexpr DWORD kEnemyGrid = 0x1046820;     // a signed byte a tile: below 0 no way
constexpr DWORD kSoldiersGrid = 0xc5bd98;   // a byte a tile
constexpr DWORD kEventCount = 0x9173f0, kSpecialEvent = 0x91b7c4;
constexpr DWORD kEventBytes = 0x7c;
constexpr DWORD kAttackers = 0xef57d4, kAttackCount = 0xef57c4; // dwords
constexpr DWORD kGroupA = 0xfeb084, kGroupB = 0xfeb0c8;         // dwords: the counts of two groups of figures
constexpr DWORD kPalace = 0xfe91e8;
constexpr DWORD kCompanyRows = 0x7851f8;    // 84 dwords a row: what the ranks of a company's kinds do
constexpr DWORD kSheepfolds = 0x91eb90, kGoatPens = 0x91eb68, kCorrals = 0x91ebb8, kMonth = 0x91ec08;

struct Map {
    int w, h, first;
    int Tile(int x, int y) const { return first + x + y * kRow; }
};
Map GameMap(Feed &f)
{
    return {Get<s32>(f, kMapWidth), Get<s32>(f, kMapHeight), Get<s32>(f, kMapFirst)};
}
// The snapshot's own map, or one of the sizes there are.
Map AnyMap(State &s)
{
    Feed &f = s.feed();
    if (f.Snapshot()) {
        return GameMap(f);
    }
    Map m;
    m.w = m.h = Choose(f, {74, 110, 146, 226});
    const int edge = (kRow - m.w) / 2;
    m.first = edge * kRow + edge;
    s.Long(kMapWidth, m.w);
    s.Long(kMapHeight, m.h);
    s.Long(kMapFirst, m.first);
    return m;
}

// --- the herds

// A tile's bits: some refuse always, two only where the kind's mask has not got them, the others never do.
int Refused(Feed &f)
{
    return Choose(f, {2, 8, 0x1000, 0x8000, 0x80000, 0x10000000, 0x10000008});
}
int Ground(Feed &f)
{
    return Choose(f, {0, 0, 0, 0x40, 0x800, 4, 0x40000, 0x40004, Refused(f)});
}

// The two kinds and the one byte about the wolves.
void Kinds(State &s)
{
    Feed &f = s.feed();
    s.Long(kEditorMode, OneIn(f, 25) ? 1 : Choose(f, {0, 0, 0, 0, 0, 2, -1, 0x10001}));
    for (const DWORD kind : {kBoarKind, kWolfKind}) {
        s.Long(kind, OneIn(f, 30) ? 0xfffb : Choose(f, {0x33, 0x3b, 0x33, 0x3b, 0x31, 0x4c}) | (OneIn(f, 3) ? 0x5a0000 : 0));
        s.Long(kind == kBoarKind ? kBoarMask : kWolfMask, Choose(f, {0, 0, 0, 4, 0x40000, 0x40004}));
        s.Long(kind == kBoarKind ? kBoarMost : kWolfMost, Choose(f, {7, 7, 7, 7, 0x307, 1, 255, 0, 0x700}));
    }
    s.Long(kWolvesDieOut, Choose(f, {0, 0x7f00, 1, 0x80})); // (only its low byte is looked at)
}

// The company n: a herd that is due for one more in most cases, or stopped by one of the questions, each value the
// function compares with and the ones beside it among them. Whether it is due but for the ground.
bool Herd(State &s, const Map &m, int n)
{
    Feed &f = s.feed();
    s.Noise(Company(n, 0), ::zeus::kArmyTable.size);
    for (DWORD k = 0; k < 16; ++k) { // no members, for the other steps of 0x4ddd30, however many there seem to be
        s.Word(Company(n, 8 + k * 2), 0);
    }
    const int stopped = OneIn(f, 3) ? f.Rnd(0, 5) : -1;
    const bool wolves = OneIn(f, 2);
    const int most = Get<u8>(f, wolves ? kWolfMost : kBoarMost);
    s.Byte(Company(n, 0), stopped == 0 ? Choose(f, {0, 2, 0xff}) : 1);
    s.Byte(Company(n, 0x42), stopped == 1 ? Choose(f, {1, 0x80}) : 0);
    s.Long(Company(n, 0x94), stopped == 2 ? Choose(f, {1, 0x10000, -1}) : 0);
    s.Byte(Company(n, 0x69), stopped == 3 ? 0 : wolves ? 1 : Choose(f, {2, 2, 3, 0x80, 0xff}));
    int count = Choose(f, {0, 0, most - 1, most - 1, most / 2});
    if (stopped == 4) {
        count = Choose(f, {most, most + 1, 0xff});
    }
    s.Byte(Company(n, 0x28), std::clamp(count, 0, 0xff));
    const int waited = stopped == 5 ? Choose(f, {0, 0x18, 0x19, 0xff}) : Choose(f, {0x1a, 0x1a, 0x1b, 0xfe, 0x7f});
    s.Byte(Company(n, 0x75), waited);
    const int x = f.Rnd(4, m.w - 5), y = f.Rnd(4, m.h - 5);
    s.Word(Company(n, 0x36), x);
    s.Word(Company(n, 0x38), y);

    // The ground: what the steps of both kinds reach. All free; anything; or every place taken, by the terrain, by
    // buildings or by both, so that all sixteen are tried; or only the herd's own tile, the last eight of the steps.
    const int way = f.Rnd(0, 7);
    for (int dy = -2; dy <= 3; ++dy) {
        for (int dx = -3; dx <= 3; ++dx) {
            const DWORD tile = static_cast<DWORD>(m.Tile(x + dx, y + dy));
            const bool own = dx == 0 && dy == 0;
            int terrain = 0, building = 0;
            switch (way) {
            case 0: break;
            case 1:
            case 2:
                terrain = Ground(f);
                building = Choose(f, {0, 0, 0, 1, -1});
                break;
            case 3: terrain = Refused(f); break;
            case 4: building = Choose(f, {1, 0x100, -1}); break;
            case 5:
            case 6:
                terrain = OneIn(f, 2) ? Refused(f) : 0;
                building = terrain == 0 ? f.Rnd(1, kGameBuildings - 1) : Choose(f, {0, 0, 7});
                break;
            default:
                terrain = own ? Refused(f) : 0;
                break;
            }
            s.Long(kTerrain + tile * 4, terrain);
            s.Word(kTileBuildings + tile * 2, building);
        }
    }
    return stopped < 0;
}

// Some herds among the companies 1 .. 99, the last one (whose way decides eax) nearly always. How many are due.
int Herds(State &s, const Map &m, int from)
{
    Feed &f = s.feed();
    std::vector<int> numbers;
    if (!OneIn(f, 6)) {
        numbers.push_back(kCompanies - 1);
    }
    for (int k = f.Rnd(0, 4); k > 0; --k) {
        numbers.push_back(k == 1 && OneIn(f, 2) ? from : f.Rnd(from, kCompanies - 1));
    }
    std::sort(numbers.begin(), numbers.end());
    numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
    int due = 0;
    for (const int n : numbers) {
        due += Herd(s, m, n) ? 1 : 0;
    }
    return due;
}

// What a new animal gets holds something else before, in the records it can get.
void NoiseInNewOnes(State &s, int most)
{
    Feed &f = s.feed();
    const int head = Get<s32>(f, kRingHead), count = std::min(Get<s32>(f, kRingCount), most);
    for (int k = 0; k < count; ++k) {
        const int n = Get<s32>(f, kRing + static_cast<DWORD>((head + k) % kRingSize) * 4);
        if (n <= 0 || n >= kGameFigures || Get<u8>(f, Figure(n, 0xe)) != 0) {
            continue;
        }
        s.Noise(Figure(n, 0xb), 1);
        s.Noise(Figure(n, 0x36), 3);
        s.Noise(Figure(n, 0x5c), 6);
        s.Noise(Figure(n, 0x92), 1);
        s.Noise(Figure(n, 0x10c), 4);
        s.Noise(Figure(n, 0x13c), 4);
    }
}

bool SpawnCase(Feed &f)
{
    State s(f, true);
    const Map m = AnyMap(s);
    Kinds(s);
    const int most = std::max(1, Herds(s, m, 1));
    Random(s);
    Input in;
    in.asItIs = AnyFreeNumbers(s, most);
    NoiseInNewOnes(s, most);
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

// --- the step over all companies

// The ways of an empty map: closed around it, open in it but for some holes. It stays for some comparisons: a grid for
// each would take most of the time.
Map WaysOfAMap(State &s)
{
    Feed &f = s.feed();
    const Map m = AnyMap(s);
    std::vector<u8> grid(static_cast<std::size_t>(kTiles + 4 * kRow), 0xff);
    const int holes = Choose(f, {0, 10, 30});
    for (int y = 0; y < m.h; ++y) {
        for (int x = 0; x < m.w; ++x) {
            grid[static_cast<std::size_t>(2 * kRow + m.Tile(x, y))] = f.Rnd(0, 99) < holes ? 0xff : 0;
        }
    }
    s.Bytes(kEnemyGrid - 2 * kRow, grid.data(), static_cast<DWORD>(grid.size()));
    return m;
}

// A soldier of the company n. On a snapshot any figure there is, whose place in the map and on its tile stays.
int Soldier(State &s, const Map &m, int n, int kind, int from, int to)
{
    Feed &f = s.feed();
    int number = f.Rnd(from, to);
    if (f.Snapshot()) {
        for (int tries = 0; tries < 50 && Get<u8>(f, Figure(number, 0xe)) != 1; ++tries) {
            number = f.Rnd(from, to);
        }
        if (Get<u8>(f, Figure(number, 0xe)) != 1) {
            return 0;
        }
    }
    else {
        s.Zero(Figure(number, 0), ::zeus::kFigureTable.size);
        const int x = f.Rnd(6, m.w - 7), y = f.Rnd(6, m.h - 7);
        s.Word(Figure(number, 0x14), x);
        s.Word(Figure(number, 0x16), y);
        s.Long(Figure(number, 0x20), m.Tile(x, y));
        s.Byte(Figure(number, 0xe), OneIn(f, 10) ? 0 : 1);
    }
    s.Byte(Figure(number, 0xa), kind);
    s.Byte(Figure(number, 0x11), f.Rnd(0, 8));
    s.Byte(Figure(number, 0x38), Choose(f, {1, 3, 4, 5, 6, 7, 0xa, 0xc}));
    s.Word(Figure(number, 0x3a), 0); // no way to give back
    s.Word(Figure(number, 0x60), n);
    s.Byte(Figure(number, 0x63), f.Rnd(0, 1));
    s.Word(Figure(number, 0x90), 0);
    s.Long(Figure(number, 0x98), f.Rnd(1, 200));
    s.Byte(Figure(number, 0x62), f.Rnd(0, 7));
    return number;
}

// The company n with soldiers: one of the city's or an attacker of the special event. Every field is small, as the
// game has it; the timers and the target are something else than what the steps leave.
void Soldiers(State &s, const Map &m, int n, bool own)
{
    Feed &f = s.feed();
    s.Zero(Company(n, 0), ::zeus::kArmyTable.size);
    s.Byte(Company(n, 0), 1);
    s.Byte(Company(n, 3), f.Rnd(0, 1));
    const int kind = own ? f.Rnd(0xb, 0xd) : f.Rnd(0x28, 0x2a);
    s.Word(Company(n, 4), kind);
    s.Word(Company(n, 6), own ? 1 : -1);
    // The numbers of a company are its own, or a figure would be counted in two.
    const int members = f.Rnd(own ? 0 : 1, 8), from = f.Snapshot() ? 1 : 1 + n * 9;
    int there = 0;
    for (int k = 0; k < members; ++k) {
        const int number = f.Snapshot() ? Soldier(s, m, n, kind, 1, kGameFigures - 1)
                                        : Soldier(s, m, n, kind, from + k, from + k);
        s.Word(Company(n, 8 + static_cast<DWORD>(k) * 2), number);
        there += number != 0 ? 1 : 0;
    }
    s.Byte(Company(n, 0x28), there);
    s.Word(Company(n, 0x2a), f.Rnd(1, 0x11));
    s.Word(Company(n, 0x2c), f.Rnd(0, 100));
    for (const DWORD field : {0x2eu, 0x32u, 0x36u, 0x3au, 0x46u}) { // places, each x and y
        s.Word(Company(n, field), f.Rnd(20, m.w - 21));
        s.Word(Company(n, field + 2), f.Rnd(20, m.h - 21));
    }
    s.Byte(Company(n, 0x42), own ? 1 : 0);
    s.Word(Company(n, 0x44), f.Rnd(0, 10));
    s.Word(Company(n, 0x4e), Choose(f, {0, 0x1e, 0x1f, 0x20, 0x21, 50}));
    for (const DWORD field : {0x50u, 0x52u, 0x54u, 0x56u, 0x5cu, 0x5eu}) {
        s.Word(Company(n, field), Choose(f, {0, 0, 1, 2, 5}));
    }
    s.Byte(Company(n, 0x66), OneIn(f, 8) ? 1 : 0);
    s.Byte(Company(n, 0x68), Choose(f, {0, 0x2f, 0x30, 0x31}));
    s.Byte(Company(n, 0x6a), f.Rnd(0, 10));
    s.Byte(Company(n, 0x6b), f.Rnd(0, 2));
    s.Byte(Company(n, 0x73), OneIn(f, 8) ? 1 : 0);
    s.Byte(Company(n, 0x75), f.Rnd(0, 3));
    s.Byte(Company(n, 0x77), f.Rnd(0, 1));
    s.Word(Company(n, 0x78), 0x8c);
    s.Word(Company(n, 0x82), OneIn(f, 2) ? -1 : 0);
    s.Byte(Company(n, 0x90), f.Rnd(0, 1));
    s.Byte(Company(n, 0x91), f.Rnd(0, 2));
}

// Some buildings the attackers can go for: kinds that are no part of a monument (those are asked for their layout).
void Targets(State &s, const Map &m)
{
    Feed &f = s.feed();
    for (int b = 1; b <= 6; ++b) {
        const int x = f.Rnd(4, m.w - 5), y = f.Rnd(4, m.h - 5);
        s.Zero(Building(b, 0), ::zeus::kBuildingTable.size);
        s.Byte(Building(b, 0), OneIn(f, 6) ? 0 : 1);
        s.Word(Building(b, 6), x);
        s.Word(Building(b, 8), y);
        s.Long(Building(b, 0xc), m.Tile(x, y));
        s.Word(Building(b, 0x10), b == 6 ? 0x75 : Choose(f, {0x39, 0x1f, 0x2c, 0x33, 0x87, 0x3a, 0x3e}));
    }
    s.Long(kHighestBuilding, 7);
    s.Long(kPalace, OneIn(f, 2) ? 6 : 0);
    s.Long(0xfeaff0, f.Rnd(0, m.w - 1));
    s.Long(0xfeaff4, f.Rnd(0, m.h - 1));
}

// The special event: under way, or not. Its own place among the events is past the count.
void AttackersEvent(State &s)
{
    Feed &f = s.feed();
    if (!f.Snapshot()) {
        s.Long(kEventCount, 0);
    }
    s.Noise(kSpecialEvent, kEventBytes);
    s.Word(kSpecialEvent, 0x8c); // its number, from which the search for the next one goes on
    s.Byte(kSpecialEvent + 2, OneIn(f, 8) ? 1 : 2);
    s.Word(kSpecialEvent + 0x4a, f.Rnd(0, 1));
    s.Long(kAttackers, Choose(f, {1, 1, 1, 0, -1}));
    s.Long(kAttackCount, f.Rnd(0, 5));
    s.Long(kGroupA, Choose(f, {0, 1, 3}));
    s.Long(kGroupB, Choose(f, {0, 1, 3}));
    s.Noise(0xef57bc, 8);
    s.Noise(kFoundTile, 8);
    s.Noise(0xf13958, 8);
}

// The ranks' numbers the attackers look at: the morale at which they give up, how often they rally.
void Ranks(State &s)
{
    Feed &f = s.feed();
    for (DWORD row = 0; row <= 10; ++row) {
        for (DWORD k = 0; k < 84; ++k) {
            s.Long(kCompanyRows + (row * 84 + k) * 4, f.Rnd(0, 100));
        }
    }
}

bool UpdateCase(Feed &f, const Map &m, int half)
{
    State s(f, true);
    Kinds(s);
    AttackersEvent(s);
    if (!f.Snapshot()) {
        Targets(s, m);
    }
    // The city's own in 1 .. 20, the attackers from 30 on, the herds behind them.
    for (int k = f.Rnd(0, 2); k > 0; --k) {
        Soldiers(s, m, f.Rnd(1, 20), true);
    }
    for (int k = f.Rnd(0, 2); k > 0; --k) {
        Soldiers(s, m, f.Rnd(30, 40), false);
    }
    const int most = std::max(1, Herds(s, m, 41));
    Random(s);
    Input in;
    in.args[0] = half;
    in.asItIs = AnyFreeNumbers(s, most);
    NoiseInNewOnes(s, most);
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

// The game gives 0 and 1 only; the others show what the two questions are.
int Half(Feed &f, int i)
{
    return i % 5 == 4 ? Choose(f, {2, -1, 0x100, 0x10001}) : i % 2;
}

// --- the animals

struct AnimalKind {
    int kind;
    DWORD buildings;
};
constexpr AnimalKind kAnimals[] = {{0x31, kSheepfolds}, {0x32, kGoatPens}, {0x4c, kCorrals}}; // in the order asked

int CountOf(Feed &f, int kind)
{
    int count = 0;
    for (int n = 1; n < static_cast<int>(::zeus::kFigureTable.Count()); ++n) {
        if (Get<u8>(f, Figure(n, 0xe)) == 1 && Get<u8>(f, Figure(n, 0x38)) != 4 && Get<u8>(f, Figure(n, 0xa)) == kind) {
            ++count;
        }
    }
    return count;
}

// A first register with which each of these turns of the random numbers gives one of the hundredth part. For the three
// births of one call (the turns 1, 3 and 5) one in a million does: found once.
u32 SeedFor(Feed &f, const std::vector<int> &turns)
{
    u32 a = f.Bits() & 0x7fffffffu;
    if (turns.empty()) {
        return a;
    }
    for (int tries = 0; tries < 10000000; ++tries) {
        a = f.Bits() & 0x7fffffffu;
        const bool all = std::all_of(turns.begin(), turns.end(),
                                     [a](int turn) { return (Turned(a, turn) & 0x7fffu) % 100 == 0; });
        if (all) {
            break;
        }
    }
    return a;
}

// all: a register for the three births at once.
bool AnimalsCase(Feed &f, u32 all)
{
    State s(f, true);
    const Map m = AnyMap(s);
    // The animals, and some that are not counted: not alive, already leaving, of another kind.
    std::vector<int> used;
    const bool none = OneIn(f, 25);
    for (const AnimalKind &k : kAnimals) {
        const int count = none ? 0 : Choose(f, {0, 1, 2, 2, 3, 7, 8, 9, 16, 17}), others = f.Rnd(0, 2);
        for (int i = 0; i < count + others; ++i) {
            int n;
            do {
                n = OneIn(f, 8) ? 1 : f.Rnd(1, kCaseFigures);
            } while (std::find(used.begin(), used.end(), n) != used.end());
            used.push_back(n);
            if (!f.Snapshot()) {
                s.Noise(Figure(n, 0), ::zeus::kFigureTable.size);
            }
            const int odd = i < count ? -1 : f.Rnd(0, 2);
            s.Byte(Figure(n, 0xa), odd == 0 ? k.kind + 2 : k.kind);
            s.Byte(Figure(n, 0xe), odd == 1 ? Choose(f, {0, 2}) : 1);
            s.Byte(Figure(n, 0x38), odd == 2 ? 4 : Choose(f, {3, 5, 1}));
            s.Word(Figure(n, 0x36), f.Rnd(1, 30000));
            s.Word(Figure(n, 0x14), f.Rnd(0, m.w - 1));
            s.Word(Figure(n, 0x16), f.Rnd(0, m.h - 1));
        }
    }
    // As many buildings as leave room, or not; also numbers whose eightfold wraps.
    std::vector<int> turns;
    int turn = 0;
    const bool every = OneIn(f, 10);
    for (const AnimalKind &k : kAnimals) {
        const int count = CountOf(f, k.kind);
        const int room = count / 8 + 1;
        const int buildings = every ? room + 1
                                    : Choose(f, {room, room, room, room, count / 8, 0, 1, 2, 0x20000000 + room, -1});
        s.Long(k.buildings, buildings);
        if (count > 1 && count < static_cast<s32>(static_cast<u32>(buildings) * 8u)) {
            ++turn;
            if (every || OneIn(f, 3)) { // this one is born, which turns the numbers once more
                turns.push_back(turn);
                ++turn;
            }
        }
    }
    s.Long(kMonth, OneIn(f, 6) ? 0x12345 : f.Rnd(0, 11));
    Random(s, RandomPlace(f), turns.size() == 3 ? all : SeedFor(f, turns), f.Bits() & 0x7fffffffu);
    Input in;
    in.self = kNoThis;
    const int most = std::max(1, static_cast<int>(turns.size()));
    in.asItIs = AnyFreeNumbers(s, most);
    NoiseInNewOnes(s, most);
    if (!f.Snapshot()) { // what a cow that could not be made is given
        s.Noise(Figure(0, 0xb), 1);
        s.Noise(Figure(0, 0x92), 1);
        s.Noise(Figure(0, 0x10c), 2);
        s.Zero(Figure(0, 0x10e), 2);
        s.Noise(Figure(0, 0x13c), 4);
    }
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

} // namespace

void HerdSpawnSynthetic(Feed &f)
{
    for (int i = 0; i < 800 * f.Scale(); ++i) {
        if (!SpawnCase(f)) {
            return;
        }
    }
}

void HerdSpawnReal(Feed &f)
{
    for (const int wait : {-1, 0x19, 0x1a}) { // the city's own herds, as they are and with every one's turn come
        State s(f, true);
        for (int n = 1; wait >= 0 && n < kCompanies; ++n) {
            s.Byte(Company(n, 0x75), wait);
        }
        Random(s);
        const bool on = f.Compare(Input{});
        s.Back();
        if (!on) {
            return;
        }
    }
    for (int i = 0; i < 150 * f.Scale(); ++i) {
        if (!SpawnCase(f)) {
            return;
        }
    }
}

void FormationUpdateSynthetic(Feed &f)
{
    for (int e = 0; e < 8 * f.Scale(); ++e) {
        State s(f, true);
        const Map m = WaysOfAMap(s);
        Ranks(s);
        s.Noise(kSoldiersGrid, static_cast<DWORD>(kTiles));
        bool on = true;
        for (int i = 0; on && i < 40; ++i) {
            on = UpdateCase(f, m, Half(f, i));
        }
        s.Back();
        if (!on) {
            return;
        }
    }
}

void FormationUpdateReal(Feed &f)
{
    for (const int half : {0, 1}) { // the city's own two steps
        State s(f, true);
        Random(s);
        Input in;
        in.args[0] = half;
        const bool on = f.Compare(in);
        s.Back();
        if (!on) {
            return;
        }
    }
    const Map m = GameMap(f);
    for (int i = 0; i < 100 * f.Scale(); ++i) {
        if (!UpdateCase(f, m, Half(f, i))) {
            return;
        }
    }
}

void HerdAnimalsSynthetic(Feed &f)
{
    const u32 all = SeedFor(f, {1, 3, 5});
    for (int i = 0; i < 700 * f.Scale(); ++i) {
        if (!AnimalsCase(f, all)) {
            return;
        }
    }
}

void HerdAnimalsReal(Feed &f)
{
    const u32 all = SeedFor(f, {1, 3, 5});
    { // the city's own animals
        Input in;
        in.self = kNoThis;
        if (!f.Compare(in)) {
            return;
        }
    }
    for (int i = 0; i < 120 * f.Scale(); ++i) {
        if (!AnimalsCase(f, all)) {
            return;
        }
    }
}

// Under the argument 1 0x500910 always ends in a search over the ways from the place of the company 0 (0x5026b0,
// 0x503a60), and while a special event's attackers are there ([0xef57d4] above 0, 0x500916) every company of theirs
// (1 .. 99: in use, +0x42, +0x69 and +0x94 are 0; 0x50099e .. 0x5009b0) looks for ways too: from its place, which is
// its first member's when that figure is in use (0x50014a .. 0x500178), and from the event's place (that of the event's
// first company, 0x500187) moved by the formation's step (0x500806 .. 0x50084c). A search (0x503a60, 0x502ee0) writes
// at the tile it begins on, asks for no edge and goes on over every tile whose way is not below 0 (0x503b14; 0x502ee0
// only up to 5): what keeps it on the map is the closed row around it, which 0x502eb0 makes (all of the grid 0xff
// before the map's own tiles). Not looked at: a company whose event is none or not of the kind 2 (0x500006 ..
// 0x50001d), and one that rests (+0x73, +0x66; 0x5000c9 .. 0x5000d9).
// Stricter than the game's own code in two ways: the second beginning is asked of every such company, though some
// timers decide whether it is used; and the formation is the one before the call, which the day may still change
// (0x4ffc71, 0x4ffd62, 0x4fff27: only of consequence when the step's direction is not 0).
bool FormationUpdateStateInDomain(Feed &f, const Input &in)
{
    if (in.args[0] != 1) {
        return true;
    }
    const Map m = GameMap(f);
    const auto onMap = [&m](int x, int y) { return x >= 0 && x < m.w && y >= 0 && y < m.h; };
    // Its +0x62 is the direction of every step. The day's work comes before the figures' turn, so that in the game this
    // is the number the last round over them ended with, one past the last (0x4cca12), whose +0x62 is that of the
    // record that lies behind the table.
    const int turn = Get<s32>(f, kCurrentFigure);
    const bool turnThere = turn >= 0 && turn <= static_cast<int>(::zeus::kFigureTable.Count());
    struct Place {
        int event, x, y, rank;
    };
    const auto closed = [&f, &m](int x, int y) {
        return Get<s8>(f, kEnemyGrid + static_cast<DWORD>(m.Tile(x, y))) < 0;
    };
    if (!onMap(Get<s16>(f, Company(0, 0x2e)), Get<s16>(f, Company(0, 0x30)))) {
        return false;
    }
    for (int x = -1; x <= m.w; ++x) {
        if (!closed(x, -1) || !closed(x, m.h)) {
            return false;
        }
    }
    for (int y = 0; y < m.h; ++y) {
        if (!closed(-1, y) || !closed(m.w, y)) {
            return false;
        }
    }
    if (Get<s32>(f, kAttackers) <= 0) {
        return true;
    }
    std::vector<Place> events;
    for (int n = 1; n < kCompanies; ++n) {
        if (Get<u8>(f, Company(n, 0)) != 1 || Get<u8>(f, Company(n, 0x42)) != 0 ||
            Get<u8>(f, Company(n, 0x69)) != 0 || Get<u32>(f, Company(n, 0x94)) != 0) {
            continue;
        }
        const int event = Get<s16>(f, Company(n, 0x78));
        if (event != 0x8c && (event < 0 || event >= Get<s32>(f, kEventCount))) {
            continue;
        }
        const DWORD record = kEventCount + 4 + static_cast<DWORD>(event) * kEventBytes;
        if (Get<u8>(f, record + 2) != 2 || Get<u8>(f, Company(n, 0x73)) != 0 || Get<u8>(f, Company(n, 0x66)) != 0) {
            continue;
        }
        int x = Get<s16>(f, Company(n, 0x2e)), y = Get<s16>(f, Company(n, 0x30));
        const int first = Get<s16>(f, Company(n, 8));
        if (first < 0 || first >= static_cast<int>(::zeus::kFigureTable.Count())) {
            return false;
        }
        if (first != 0 && Get<u8>(f, Figure(first, 0xe)) == 1) {
            x = Get<s16>(f, Figure(first, 0x14));
            y = Get<s16>(f, Figure(first, 0x16));
        }
        auto at = std::find_if(events.begin(), events.end(), [event](const Place &p) { return p.event == event; });
        if (at == events.end()) { // only an event's first company looks for ways from its own place (0x50017c)
            if (!onMap(x, y)) {
                return false;
            }
            at = events.insert(events.end(), {event, x, y, Get<s16>(f, Company(n, 0x2a))});
        }
        const int rank = at->rank;
        if (rank < 0 || rank > 0x11 || !turnThere) {
            return false;
        }
        const DWORD step = 0x5f2358u + (static_cast<DWORD>(rank) * 8 + Get<u8>(f, Figure(turn, 0x62))) * 8;
        if (!onMap(at->x + Get<s32>(f, step), at->y + Get<s32>(f, step + 4))) {
            return false;
        }
    }
    return true;
}

} // namespace zeus::reimpl::offline
