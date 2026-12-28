// The offline comparison's inputs for the people who come to the houses and those who leave them
// (offline_immigrant_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Assumed, as the original does not check it: the squares (the entry point, a house's, the road's beside it) lie on the
// map, so that their tiles lie in the tables of the tiles; the numbers in the list of the houses are buildings of the
// table; the figure on the way to a house is one of the table; the figures on a tile are a chain that ends. The made
// buildings that send walkers are never an agora (0x3f, 0x40): 0x4d6630 looks for one's stalls.
//
// On a snapshot the city's own state is compared first, then the same made cases as on the empty image, put back after
// each.
#include "games/zeus/reimpl/offline/offline_immigrant_inputs.h"

#include "games/zeus/reimpl/offline/offline_people_state.h"

#include <algorithm>
#include <climits>

namespace zeus::reimpl::offline {

namespace {

using namespace people;
using core::reimpl::offline::kNoThis;

constexpr DWORD kEntryX = 0x902cb4, kEntryY = 0x902cb6;           // words
constexpr DWORD kEffectCount = 0x666808, kEffectLast = 0x66680c;   // dwords
constexpr int kMostEffects = 0x2ee;
constexpr DWORD kHouseCount = 0x91ec7c, kHouseCursor = 0x91ec80;   // dwords
constexpr DWORD kSent = 0xfe9178, kNotSent = 0xfe9180, kSentTotal = 0xfe9194;
constexpr DWORD kPopulation = 0xfe6a7c, kPeopleLeft = 0xfe9150, kPopulationTop = 0xfeb0ec;
constexpr DWORD kEliteValue = 0x78b548;                            // the level table's (9, 2)
constexpr DWORD kWalkerRows = 0x65e898;                            // four times a limit and a kind
constexpr DWORD kTrailMarks = 0xb1e8f8;                            // a dword a tile

// A number of k bits: 0; 1; 2 .. 3; 4 .. 7; ... (the ranges the comparison counts its calls by).
int OfBits(Feed &f, int k)
{
    return k <= 0 ? 0 : static_cast<int>((1u << (k - 1)) | (f.Bits() & ((1u << (k - 1)) - 1u)));
}

// --- the map

struct Map {
    int width, height, first;
    int Tile(int x, int y) const { return first + y * kRow + x; }
};

// The snapshot's own, or one of 160 or 226 squares a side in the middle of the tables.
Map MakeMap(State &s)
{
    Feed &f = s.feed();
    if (!f.Snapshot()) {
        const int side = Choose(f, {160, 226}), edge = (kRow - side) / 2;
        s.Long(kMapWidth, side);
        s.Long(kMapHeight, side);
        s.Long(kMapFirst, edge * kRow + edge);
    }
    return {Get<s32>(f, kMapWidth), Get<s32>(f, kMapHeight), Get<s32>(f, kMapFirst)};
}
int Coordinate(Feed &f, int size)
{
    return OneIn(f, 8) ? size - 1 : OneIn(f, 2) ? std::min(OfBits(f, f.Rnd(0, 8)), size - 1) : f.Rnd(0, size - 1);
}

// Who stands on the tile: nobody, or one or two figures, the second perhaps really on another tile (figure_create walks
// the chain and asks each one). A figure leads to the next number or to none, so no chain runs in a circle.
void OnTile(State &s, int tile)
{
    Feed &f = s.feed();
    int first = 0;
    if (OneIn(f, 3)) {
        first = f.Rnd(1, kCaseFigures - 1);
        const int second = OneIn(f, 2) ? first + 1 : 0;
        for (const int n : {first, second}) {
            if (n != 0) {
                s.Word(Figure(n, 0x08), n == first ? second : 0);
                s.Byte(Figure(n, 0x0a), 1);
                s.Byte(Figure(n, 0x0e), 1);
                s.Long(Figure(n, 0x20), n == second && OneIn(f, 3) ? tile + 1 : tile);
            }
        }
    }
    s.Word(kTileFigures + static_cast<DWORD>(tile) * 2, first);
}

void Effects(State &s)
{
    Feed &f = s.feed();
    s.Long(kEffectCount, Choose(f, {0, 1, f.Rnd(2, 700), f.Rnd(2, 700), kMostEffects - 2, kMostEffects - 1,
                                    OneIn(f, 2) ? kMostEffects : kMostEffects + 1}));
    s.Long(kEffectLast, f.Rnd(0, 5000));
}

// Where people come into the city.
void Entry(State &s)
{
    Feed &f = s.feed();
    const Map m = MakeMap(s);
    const int x = Coordinate(f, m.width), y = Coordinate(f, m.height);
    s.Word(kEntryX, x);
    s.Word(kEntryY, y);
    const int tile = m.Tile(x, y);
    s.Long(kTerrain + static_cast<DWORD>(tile) * 4, static_cast<s32>(f.Bits())); // bit 6 goes into the figure
    OnTile(s, tile);
}

bool Put(State &s, const Input &in)
{
    const bool on = s.feed().Compare(in);
    s.Back();
    return on;
}

// --- 0x412dc0

bool CartCase(Feed &f, int i)
{
    State s(f, true);
    const Map m = MakeMap(s);
    Input in;
    in.args[0] = Coordinate(f, m.width);
    in.args[1] = Coordinate(f, m.height);
    OnTile(s, m.Tile(in.args[0], in.args[1]));
    // The flag comes with 15 bits of which 1 .. 7 are cleared; here also with any others, and the low byte alone 0.
    const int flag = OfBits(f, i % 16);
    in.args[2] = Choose(f, {flag, flag, flag, flag, flag, flag & ~0xfe, flag & ~0xff, static_cast<s32>(f.Bits())});
    in.args[3] = Choose(f, {0, 1, 0, 1, 0, 1, 0x10001, -1, 0x7fff0000});
    Effects(s);
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 1);
    return Put(s, in);
}

// --- the random numbers

// The registers' bit 31 as well, now and then: a turn shifts it down like the others. Not for numbers chosen by what
// they will draw (RandomFor leaves the bit 0).
void HighBits(State &s)
{
    Feed &f = s.feed();
    for (const DWORD at : {0xf137e0ul, 0xf137e4ul}) {
        if (OneIn(f, 3)) {
            s.Long(at, Get<s32>(f, at) | INT_MIN);
        }
    }
}

// --- 0x486c50

bool FamilyCase(Feed &f, int i)
{
    State s(f, true);
    Entry(s);
    Input in;
    const int building = OneIn(f, 12) ? kGameBuildings - 1 : std::min(OfBits(f, i % 13), kGameBuildings - 1);
    in.args[0] = building;
    in.args[1] = OneIn(f, 2) ? OfBits(f, i % 9) : Choose(f, {1, 2, 3, 4, 4, 5, 7, 8, 255, 256, 257, -1, 0x7f000004});
    s.Noise(Building(building, 0x2e), 2);
    s.Noise(Building(building, 0x4d), 1);
    Effects(s);
    Random(s);
    HighBits(s);
    in.asItIs = AnyFreeNumbers(s, 2);
    return Put(s, in);
}

// --- 0x486860

int HouseNumber(Feed &f)
{
    return OneIn(f, 15) ? Choose(f, {1, kGameBuildings - 1}) : f.Rnd(1, kGameBuildings - 1);
}
// The list: so many houses (0 or less: what there is of it is not read). A house may be in it twice.
std::vector<int> List(State &s)
{
    Feed &f = s.feed();
    const int count = OneIn(f, 15) ? Choose(f, {0, -1}) : OneIn(f, 25) ? 40 : f.Rnd(1, 12);
    s.Long(kHouseCount, count);
    s.Noise(kHouseCursor, 4);
    std::vector<int> houses;
    for (int k = 0; k < count; ++k) {
        houses.push_back(k > 0 && OneIn(f, 20) ? houses.back() : HouseNumber(f));
        s.Word(::zeus::kBuildingListTable.Start() + static_cast<DWORD>(k) * ::zeus::kBuildingListTable.size,
               houses.back());
    }
    return houses;
}

bool SendCase(Feed &f, int i)
{
    State s(f, true);
    Entry(s);
    const std::vector<int> houses = List(s);
    const int least = Choose(f, {0, 1, 5, 10, -3, 100});
    s.Long(kEliteValue, least);
    for (const int n : houses) {
        const int onTheWay = OneIn(f, 2) ? 0 : f.Rnd(1, kCaseFigures);
        if (onTheWay != 0) {
            s.Byte(Figure(onTheWay, 0x0e), Choose(f, {1, 1, 0, 2, 0xff}));
        }
        s.Word(Building(n, 0x10), Choose(f, {1, 4, 8, 9, 9, 10, 10, 11, 0x109}));
        s.Word(Building(n, 0x1c), Choose(f, {0, 0, 0, 5, -2, 0x100}));
        // The last round gives a house as many as it has room for, which may be more than a byte holds.
        s.Word(Building(n, 0x1e), Choose(f, {0, -3, 1, 3, 4, 5, 6, 7, 7, 8, 9, 20, 256, 300, -32768}));
        s.Word(Building(n, 0x20), Choose(f, {0, -1, 1, 1, 1, 1, 1, 30, 32767}));
        s.Word(Building(n, 0x2e), onTheWay);
        s.Noise(Building(n, 0x4d), 1);
        s.Byte(Building(n, 0x80), Choose(f, {least - 1, least, least + 1, -128, 127}));
    }
    s.Noise(kSent, 4);
    s.Noise(kNotSent, 4);
    s.Noise(kSentTotal, 4);
    Effects(s);
    Random(s);
    Input in;
    in.args[0] = i % 3 == 0 ? Choose(f, {0, -1, -100, 1, 3, 4, 5, 8, 9, 13, 30, INT_MIN}) : OfBits(f, i % 14);
    in.asItIs = AnyFreeNumbers(s, f.Rnd(1, static_cast<int>(houses.size()) * 2 + 2));
    return Put(s, in);
}

// --- 0x487160 and 0x4871b0

void Population(State &s, int people)
{
    Feed &f = s.feed();
    const int now = Choose(f, {0, people - 1, people, people + 1, 5000, f.Rnd(0, 20000)});
    s.Long(kPopulation, now);
    s.Long(kPopulationTop, Choose(f, {0, now, now + 1, now - people, now - people - 1, 30000}));
    s.Noise(kPeopleLeft, 4);
}

bool HomelessCase(Feed &f, int i)
{
    State s(f, true);
    const Map m = MakeMap(s);
    Input in;
    in.args[0] = Coordinate(f, m.width);
    in.args[1] = Coordinate(f, m.height);
    in.args[2] = OneIn(f, 3) ? Choose(f, {255, 256, 257, 32768, -1, -300, 0}) : OfBits(f, i % 9);
    OnTile(s, m.Tile(in.args[0], in.args[1]));
    Population(s, in.args[2]);
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 1);
    return Put(s, in);
}

bool EvictCase(Feed &f)
{
    State s(f, true);
    const Map m = MakeMap(s);
    const std::vector<int> houses = List(s);
    int tooMany = 0;
    for (const int n : houses) {
        const int x = Coordinate(f, m.width), y = Coordinate(f, m.height);
        const int room = Choose(f, {-32768, -300, -20, -5, -5, -2, -1, -1, 0, 1, 7, 32767});
        s.Word(Building(n, 0x06), x);
        s.Word(Building(n, 0x08), y);
        s.Word(Building(n, 0x1c), Choose(f, {-room - 1, -room, -room + 1, -room + 40, 0, 32767, -4}));
        s.Word(Building(n, 0x1e), room);
        OnTile(s, m.Tile(x, y));
        tooMany = room < 0 ? -room : tooMany;
    }
    Population(s, tooMany);
    Random(s);
    Input in;
    in.asItIs = AnyFreeNumbers(s, f.Rnd(1, static_cast<int>(houses.size()) + 1));
    return Put(s, in);
}

// --- 0x5bfde0

// The tile beside a house and the ones around it: roads (0x40, 0x400), buildings (8), or nothing.
void Roads(State &s, int tile, int building)
{
    Feed &f = s.feed();
    for (const int step : {0, 1, -1, kRow, -kRow}) {
        const DWORD at = static_cast<DWORD>(tile + step);
        s.Long(kTerrain + at * 4, Choose(f, {0, 0x40, 0x40, 0x400, 0x440, 0x48, 8}));
        s.Word(kTileBuildings + at * 2, building);
        s.Long(kTrailMarks + at * 4, static_cast<s32>(f.Bits()));
    }
}

// A building of the case; how many times it turns the random numbers (as long as nobody comes out).
int WalkerHouse(State &s, const Map &m, int n)
{
    Feed &f = s.feed();
    const int state = Choose(f, {1, 1, 1, 1, 1, 0, 2, 0xff}), size = Choose(f, {1, 1, 1, 3, 0xff, 0});
    const int type = Choose(f, {1, 3, 4, 7, 8, 8, 9, 0xc, 0xe, 0xf, 0x10, -1});
    const int people = Choose(f, {5, 5, 20, 1, -1, 0});
    const s32 wealth =
        Choose(f, {69, 70, 71, 79, 80, 81, 89, 90, 91, 99, 100, 101, 100, 1000, INT_MAX, -1, INT_MIN});
    const int x = f.Rnd(4, m.width - 5), y = f.Rnd(4, m.height - 5);
    s.Byte(Building(n, 0x00), state);
    s.Byte(Building(n, 0x01), f.Rnd(0, 8));
    s.Byte(Building(n, 0x05), size);
    s.Word(Building(n, 0x10), type);
    s.Word(Building(n, 0x1c), people);
    s.Word(Building(n, 0x26), x);
    s.Word(Building(n, 0x28), y);
    s.Word(Building(n, 0x2a), OneIn(f, 5) ? f.Rnd(1, kCaseFigures) : 0); // then nobody comes out
    s.Noise(Building(n, 0x34), 1);
    s.Noise(Building(n, 0x4d), 1);
    s.Long(Building(n, 0xf4), wealth);
    const int tile = m.Tile(x, y);
    Roads(s, tile, n);
    OnTile(s, tile);
    int turns = 0;
    if (state == 1 && size != 0 && (type < 9 || type > 0xe) && people != 0) {
        for (DWORD row = 0; row < 4; ++row) {
            turns += wealth >= Get<s32>(f, kWalkerRows + row * 8) ? 1 : 0;
        }
    }
    return turns;
}

// The numbers for a function that turns them so often: a turn that lets somebody come out (the remainder 0x7f of 200),
// one beside it, or any numbers.
void WalkerNumbers(State &s, int turns)
{
    Feed &f = s.feed();
    if (turns <= 0 || OneIn(f, 5)) {
        Random(s);
        HighBits(s);
        return;
    }
    const int left = OneIn(f, 6) ? Choose(f, {126, 128}) : 127;
    RandomFor(s, f.Rnd(1, turns), [left](s32 v) { return v % 200 == left; });
}

bool WalkersCase(Feed &f)
{
    State s(f, true);
    const Map m = MakeMap(s);
    if (OneIn(f, 8)) { // the rows are read from memory each time
        for (DWORD row = 0; row < 4; ++row) {
            s.Long(kWalkerRows + row * 8, f.Rnd(60, 110));
        }
    }
    const int count = OneIn(f, 15) ? Choose(f, {0, -1, INT_MIN}) : f.Rnd(1, 10);
    int turns = 0;
    for (int n = 1; n <= count; ++n) {
        turns += WalkerHouse(s, m, n);
    }
    int highest = count;
    if (count > 0 && OneIn(f, 40)) {
        highest = kGameBuildings - 1;
        turns += WalkerHouse(s, m, highest);
    }
    s.Long(kHighestBuilding, highest);
    s.Noise(kFoundTile, 8);
    WalkerNumbers(s, turns);
    Input in;
    in.self = kNoThis;
    in.asItIs = AnyFreeNumbers(s, OneIn(f, 2) ? 1 : 3);
    return Put(s, in);
}

template <typename C> void Cases(Feed &f, int count, C one)
{
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!one(f, i)) {
            return;
        }
    }
}

} // namespace

void ImmigrantCartSynthetic(Feed &f) { Cases(f, 800, CartCase); }
void ImmigrantCartReal(Feed &f) { Cases(f, 100, CartCase); }

void ImmigrantFamilySynthetic(Feed &f) { Cases(f, 800, FamilyCase); }
void ImmigrantFamilyReal(Feed &f)
{
    for (const int people : {1, 4, 7}) { // the city as it is, a house of its list
        Input in;
        in.args[0] = std::max<int>(1, Get<s16>(f, ::zeus::kBuildingListTable.Start()));
        in.args[1] = people;
        if (!f.Compare(in)) {
            return;
        }
    }
    Cases(f, 100, FamilyCase);
}

void ImmigrantsSendSynthetic(Feed &f) { Cases(f, 700, SendCase); }
void ImmigrantsSendReal(Feed &f)
{
    for (const int people : {4, 5, 12, 60, 1000}) { // the city's own houses
        Input in;
        in.args[0] = people;
        if (!f.Compare(in)) {
            return;
        }
    }
    Cases(f, 100, SendCase);
}

void HomelessCreateSynthetic(Feed &f) { Cases(f, 800, HomelessCase); }
void HomelessCreateReal(Feed &f) { Cases(f, 100, HomelessCase); }

void HousesEvictSynthetic(Feed &f)
{
    Cases(f, 500, [](Feed &g, int) { return EvictCase(g); });
}
void HousesEvictReal(Feed &f)
{
    if (f.Compare(Input{})) {
        Cases(f, 100, [](Feed &g, int) { return EvictCase(g); });
    }
}

void HouseWalkersSynthetic(Feed &f)
{
    Cases(f, 700, [](Feed &g, int) { return WalkersCase(g); });
}
void HouseWalkersReal(Feed &f)
{
    Input own;
    own.self = kNoThis;
    if (!f.Compare(own)) {
        return;
    }
    for (int i = 0; i < 40 * f.Scale(); ++i) { // the city's own houses, one of their first turns a hit
        State s(f, true);
        WalkerNumbers(s, f.Rnd(1, 150));
        if (!Put(s, own)) {
            return;
        }
    }
    Cases(f, 100, [](Feed &g, int) { return WalkersCase(g); });
}

} // namespace zeus::reimpl::offline
