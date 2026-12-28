// The offline comparison's inputs for a sanctuary's priests sent out and arriving (offline_priest_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Assumed, as the original does not check it: the entrance's square and the priest's lie on the map; the numbers in the
// priest's record (its sanctuary, its animal, its storage) and in a storage's chain of spaces are records of their
// tables; a space's tile lies in the table of the tiles.
//
// A sanctuary is one building a part, one after another; its type's layout says which model each part is. The layouts
// are the generator's own (in the tool's scratch memory): one with an altar, one without, the same for the entrance.
// Without either the original goes on with the building 0, so that one has a square on the map as well.
//
// 0x4898c0, which draws a storage's space, reads two tables through pointers the game sets to memory it allocates.
// They lead to two small tables of the generator's own, on a snapshot too; that is the only change that stays there.
#include "games/zeus/reimpl/offline/offline_priest_inputs.h"

#include "games/zeus/reimpl/offline/offline_monument_inputs.h"
#include "games/zeus/reimpl/offline/offline_people_state.h"

#include <algorithm>

namespace zeus::reimpl::offline {

namespace {

using namespace people;

constexpr DWORD kDay = 0x91ec0c;   // dword
constexpr DWORD kCosts = 0x782f70; // ten dwords a building type: the sixth is how many workers it takes
constexpr DWORD kLayouts = 0xfe5100 + 0x270, kPartCounts = 0xfe5100 + 0x958; // a dword a building type
constexpr DWORD kPartBytes = 0x48; // a part in a layout: +8 which model it is
constexpr int kMostParts = 40;
constexpr DWORD kGoodClosed = 0xfe94e0; // a dword a good, 0 .. 8: not 0, nothing of it is given out
constexpr DWORD kImageTable = 0x15479bc, kImageTable2 = 0x12e2cfc;
constexpr DWORD kImageTableSize = 0x120, kImageTable2Size = 0x400;
constexpr int kRoutes = 1000;
constexpr int kPriest = 0x41;

int AnyFigure(Feed &f) { return OneIn(f, 10) ? kGameFigures - 1 : 1 + Spread(f, kGameFigures - 2); }

DWORD RouteOwner(int route)
{
    return ::zeus::kRouteOwnerTable.Start() + static_cast<DWORD>(route) * ::zeus::kRouteOwnerTable.size;
}

struct Sanctuary {
    int first, parts, type;
    int altar, entrance; // buildings, 0 without
};

// The memory the cases have in common.
class Places {
public:
    explicit Places(Feed &f)
        : models_(f, !f.Snapshot()), // (it sets the models' methods, which the exe's own data does not have)
          layout_(f.Scratch(kMostParts * kPartBytes)), images_(f.Scratch(kImageTableSize)),
          images2_(f.Scratch(kImageTable2Size))
    {
    }
    bool Room() const { return layout_ != 0 && images_ != 0 && images2_ != 0; }
    DWORD Layout() const { return layout_; }
    void ImageTables(Feed &f) const
    {
        for (DWORD i = 0; i < kImageTableSize; i += 4) {
            *f.At<u32>(images_ + i) = 0x01000000u + i * 0x10u;
        }
        for (DWORD i = 0; i < kImageTable2Size; i += 4) {
            *f.At<u32>(images2_ + i) = 0x02000000u + i * 0x10u;
        }
        f.Commit(images_, kImageTableSize);
        f.Commit(images2_, kImageTable2Size);
        *f.At<u32>(kImageTable) = images_;
        *f.At<u32>(kImageTable2) = images2_;
        f.Commit(kImageTable, 4);
        f.Commit(kImageTable2, 4);
    }

private:
    PalaceMaker models_;
    DWORD layout_, images_, images2_;
};

// A building in use, everything else in its record at random, its squares on the map.
void House(State &s, int b, int type, int part)
{
    Feed &f = s.feed();
    s.Noise(Building(b, 0), ::zeus::kBuildingTable.size);
    s.Byte(Building(b, 0), 1);
    s.Byte(Building(b, 5), 0);
    s.Word(Building(b, 0x10), type);
    s.Word(Building(b, 0x12), part);
    s.Word(Building(b, 0x26), f.Rnd(1, 60));
    s.Word(Building(b, 0x28), f.Rnd(1, 60));
    s.Word(Building(b, 0x38), 0);
    s.Word(Building(b, 0x3a), 0);
}

Sanctuary MakeSanctuary(State &s, const Places &places)
{
    Feed &f = s.feed();
    Sanctuary t{};
    t.type = OneIn(f, 8) ? Choose(f, {0x75, 0x64, 0x72, 0x53, 0x63, 0x76, 0x0a}) : f.Rnd(0x54, 0x62);
    t.parts = Choose(f, {1, 2, 3, 5, f.Rnd(3, 12), f.Rnd(3, 12), OneIn(f, 6) ? f.Rnd(13, kMostParts) : 4});
    t.first = OneIn(f, 10) ? kGameBuildings - t.parts : 1 + Spread(f, kGameBuildings - 1 - t.parts);
    const bool laidOut = (t.type >= 0x54 && t.type <= 0x62) || (t.type >= 0x64 && t.type <= 0x72) || t.type == 0x75;
    const int altar = OneIn(f, 10) ? -1 : f.Rnd(0, t.parts - 1);
    const int entrance = OneIn(f, 8) ? -1 : f.Rnd(0, t.parts - 1); // (the altar when it is that one)
    for (int p = 0; p < kMostParts; ++p) { // the parts after the last: another altar, that must not be found
        const DWORD at = places.Layout() + static_cast<DWORD>(p) * kPartBytes;
        for (DWORD o = 0; o < kPartBytes; o += 4) {
            *f.At<u32>(at + o) = f.Bits();
        }
        int model = Choose(f, {1, 3, 5, f.Rnd(3, 0x6d), 0x9d, 0xa4, -1, 1000, 1007});
        if (p == altar || p >= t.parts) {
            model = 2;
        }
        else if (p == entrance) {
            model = Choose(f, {0, 0x6e, 0x9e});
        }
        *f.At<s32>(at + 8) = model;
    }
    f.Commit(places.Layout(), kMostParts * kPartBytes);
    if (laidOut) {
        const DWORD k = static_cast<DWORD>(t.type) * 4;
        s.Long(kLayouts + k, static_cast<s32>(places.Layout()));
        s.Long(kPartCounts + k, t.parts);
        t.altar = altar < 0 ? 0 : t.first + altar;
        t.entrance = entrance < 0 || entrance == altar ? 0 : t.first + entrance;
    }
    for (int p = 0; p < t.parts; ++p) {
        House(s, t.first + p, t.type, p);
    }
    House(s, 0, 0, 0); // whose squares are taken when there is no altar or no entrance
    return t;
}

// --- 0x4e97d0

// How many priests, workers and days: around each number the original compares with.
void SpawnFields(State &s, int b, int altar)
{
    Feed &f = s.feed();
    s.Long(kDay, Choose(f, {0, 0, 1, 15, f.Rnd(2, 14), 0x12345}));
    s.Byte(Building(b, 0x32), Choose(f, {0, 1, 19, 20, 21, f.Rnd(1, 19), f.Rnd(1, 19), f.Rnd(1, 19), 0xff}));
    s.Byte(Building(b, 0x9e), Choose(f, {0, 0, 0, 1, 1, 2, 2, 3, 0xff}));
    const int type = Get<s16>(f, Building(b, 0x10));
    const int cost = f.Rnd(1, 80);
    if (type >= 0 && type < 0xdd) {
        s.Long(kCosts + static_cast<DWORD>(type) * 40 + 20, cost);
    }
    s.Byte(Building(b, 0xda), OneIn(f, 6) ? 1 : 0); // still being built: any number of workers from 0 on will do
    s.Word(Building(b, 0x40), Choose(f, {cost, cost, cost + 1, cost + f.Rnd(0, 20), cost - 1, 0, -1}));
    s.Word(Building(altar, 0x50), OneIn(f, 6) ? Choose(f, {1, 0x100}) : 0);
}

bool SpawnCase(Feed &f, const Places &places)
{
    State s(f, true);
    const Sanctuary t = MakeSanctuary(s, places);
    Input in;
    in.args[0] = OneIn(f, 5) ? t.first + f.Rnd(0, t.parts - 1) : t.first;
    SpawnFields(s, in.args[0], t.altar);
    Random(s);
    in.asItIs = AnyFreeNumbers(s, 1);
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

// --- 0x4e99f0

// A figure in use on a square of the map, everything else in its record at random, no route.
void Person(State &s, int n, int kind)
{
    Feed &f = s.feed();
    const int x = f.Rnd(1, 60), y = f.Rnd(1, 60);
    s.Noise(Figure(n, 0), ::zeus::kFigureTable.size);
    s.Word(Figure(n, 8), 0); // the next one on its tile
    s.Byte(Figure(n, 0xa), kind);
    s.Byte(Figure(n, 0xe), 1);
    s.Word(Figure(n, 0x14), x);
    s.Word(Figure(n, 0x16), y);
    s.Long(Figure(n, 0x20), Get<s32>(f, kMapFirst) + y * kRow + x);
    s.Word(Figure(n, 0x3a), 0);
}

// A route of its own, one another figure has by now, or none.
void Route(State &s, int n)
{
    Feed &f = s.feed();
    if (OneIn(f, 3)) {
        return;
    }
    const int route = OneIn(f, 4) ? Choose(f, {1, kRoutes - 1}) : f.Rnd(1, kRoutes - 1);
    s.Word(Figure(n, 0x3a), route);
    s.Word(RouteOwner(route), OneIn(f, 3) ? f.Rnd(1, kGameFigures - 1) : n);
}

void Animal(State &s, int p, int t)
{
    Feed &f = s.feed();
    s.Byte(Figure(p, 0x38), 7);
    s.Word(Figure(p, 0x82), t);
    if (t != 0) {
        Person(s, t, OneIn(f, 8) ? Choose(f, {0x30, 0x33, 0x4b, 0x4d, 0x4e}) : Choose(f, {0x4c, 0x4c, 0x31, 0x32}));
        s.Byte(Figure(t, 0xe), OneIn(f, 8) ? Choose(f, {0, 2, 0xff}) : 1);
        s.Byte(Figure(t, 0xb), Choose(f, {2, 2, 2, 3, 1, 0x82}));
        s.Long(Figure(t, 0x138), OneIn(f, 8) ? f.Rnd(0, kGameFigures - 1) : p);
    }
    const int x = Get<s16>(f, Figure(t, 0x14)), y = Get<s16>(f, Figure(t, 0x16));
    const int way = f.Rnd(0, 4); // where it goes: to the animal's square, or one that differs in x, in y or in both
    s.Word(Figure(p, 0x24), way == 1 || way == 3 ? x + Choose(f, {1, -1, 0x100}) : x);
    s.Word(Figure(p, 0x26), way == 2 || way == 3 ? y + Choose(f, {1, -1, 0x100}) : y);
    s.Byte(Figure(p, 0x39), Choose(f, {0, 1, 1, 0x80}));
    s.Byte(Figure(p, 0x11), Choose(f, {0, 7, 8, 9, 0x7f, 0x80, 0xff}));
    const s32 tile = Get<s32>(f, Figure(t, 0x20));
    s.Long(Figure(p, 0x20), OneIn(f, 4) ? tile + Choose(f, {1, -kRow, 0x10000}) : tile);
}

// So many buildings one after another that no part of the sanctuary is among them, nor the one given.
int Apart(Feed &f, const Sanctuary &t, int many, int other)
{
    while (true) {
        const int first = 1 + Spread(f, kGameBuildings - 1 - many);
        if ((first + many <= t.first || first >= t.first + t.parts) && (other < first || other >= first + many)) {
            return first;
        }
    }
}

int Load(Feed &f) { return Choose(f, {0, 0, 100, 200, 400, 399, 401, f.Rnd(1, 99), f.Rnd(1, 500)}); }

// The storage it is at, of the kinds the jump table knows and the ones beside them. The amounts lie around the 400 that
// it takes, some of the goods are closed, and now and then the room (+0x56) says there is more than there is: then a
// part is taken and the answer is no.
void Storage(State &s, int p, const Sanctuary &t)
{
    Feed &f = s.feed();
    const int kind = OneIn(f, 6) ? Choose(f, {0x38, 0x3f, 0, -1, 0x139}) : f.Rnd(0x39, 0x3e);
    const int store = Apart(f, t, 1, 0);
    House(s, store, kind, 0);
    s.Byte(Building(store, 0xd1), f.Rnd(0, 199)); // its record among the storages'
    const bool open = OneIn(f, 2);
    for (DWORD good = 0; good <= 8; ++good) {
        s.Long(kGoodClosed + good * 4, !open && OneIn(f, 3) ? 1 : 0);
    }
    if (kind == 0x39) {
        int all = 0;
        for (DWORD k = 0; k < 8; ++k) {
            const int load = Load(f);
            s.Word(Building(store, 0x58 + k * 2), load);
            all += load;
        }
        s.Word(Building(store, 0x56), 0xc80 - (OneIn(f, 4) ? Choose(f, {399, 400, 401, 0}) : all));
    }
    else {
        const int spaces = kind == 0x3d || kind == 0x3e ? 15 : 8;
        const int first = Apart(f, t, spaces, store);
        const int cut = OneIn(f, 12) ? f.Rnd(0, spaces - 1) : spaces; // the chain ends early: it then has nothing
        s.Word(Building(store, 0x3a), cut == 0 ? 0 : first);
        const int one = f.Rnd(1, 8);
        for (int k = 0; k < spaces; ++k) {
            const int b = first + k;
            House(s, b, 0x3c, OneIn(f, 2) ? one : Choose(f, {0, 1, 8, 9, 0x10, f.Rnd(1, 8)}));
            s.Word(Building(b, 0x38), OneIn(f, 5) ? 0 : store);
            s.Word(Building(b, 0x3a), k + 1 >= cut ? 0 : b + 1);
            s.Word(Building(b, 0x3c), Load(f));
            s.Long(Building(b, 0xc), f.Rnd(0, kTiles - 1));
            s.Byte(Building(b, 0xd1), f.Rnd(0, 199));
        }
    }
    s.Byte(Figure(p, 0x38), 8);
    s.Byte(Figure(p, 0x11), OneIn(f, 8) ? Choose(f, {7, 9, 0, 0x80}) : 8);
    s.Word(Figure(p, 0x5e), store);
}

bool CollectCase(Feed &f, const Places &places)
{
    State s(f, true);
    const Sanctuary t = MakeSanctuary(s, places);
    const int p = AnyFigure(f);
    Person(s, p, kPriest);
    Route(s, p);
    s.Word(Figure(p, 0x5a), t.first + f.Rnd(0, t.parts - 1));
    const int what = f.Rnd(0, 20);
    if (what < 11) {
        int animal = OneIn(f, 25) ? 0 : AnyFigure(f);
        while (animal == p) {
            animal = f.Rnd(1, kGameFigures - 1);
        }
        Animal(s, p, animal); // (no figure is made on this way)
    }
    else if (what < 20) {
        Storage(s, p, t);
    }
    else {
        s.Byte(Figure(p, 0x38), Choose(f, {6, 9, 0, 0xff}));
    }
    Input in;
    in.args[0] = p;
    Random(s);
    in.asItIs = what >= 11 && AnyFreeNumbers(s, 1);
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

template <typename C> void Cases(Feed &f, const Places &places, int count, C one)
{
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!one(f, places)) {
            return;
        }
    }
}

} // namespace

void PriestSpawnSynthetic(Feed &f)
{
    const Places places(f);
    if (places.Room()) { // (without it the run says that it compared nothing)
        Cases(f, places, 800, SpawnCase);
    }
}

void PriestSpawnReal(Feed &f)
{
    const Places places(f);
    if (!places.Room()) {
        return;
    }
    for (int b = 1; b < kGameBuildings; ++b) { // the city's own sanctuaries, as they are and with other numbers
        const int type = Get<s16>(f, Building(b, 0x10));
        if (Get<u8>(f, Building(b, 0)) != 1 || type < 0x54 || type > 0x62 || Get<s16>(f, Building(b, 0x12)) != 0) {
            continue;
        }
        for (int k = 0; k < 6; ++k) {
            State s(f, true);
            if (k > 0) {
                SpawnFields(s, b, b);
                Random(s);
            }
            Input in;
            in.args[0] = b;
            const bool on = f.Compare(in);
            s.Back();
            if (!on) {
                return;
            }
        }
    }
    Cases(f, places, 150, SpawnCase);
}

void PriestCollectSynthetic(Feed &f)
{
    const Places places(f);
    if (places.Room()) {
        places.ImageTables(f);
        Cases(f, places, 1500, CollectCase);
    }
}

void PriestCollectReal(Feed &f)
{
    const Places places(f);
    if (!places.Room()) {
        return;
    }
    places.ImageTables(f);
    for (int n = 1; n < kGameFigures; ++n) { // the city's own priests, as they are and at the end of their way
        if (Get<u8>(f, Figure(n, 0xe)) != 1 || Get<u8>(f, Figure(n, 0xa)) != kPriest) {
            continue;
        }
        for (const bool there : {false, true}) {
            State s(f, true);
            if (there) {
                const int animal = Get<s16>(f, Figure(n, 0x82));
                s.Byte(Figure(n, 0x11), 8);
                if (animal > 0 && animal < kGameFigures) {
                    s.Long(Figure(n, 0x20), Get<s32>(f, Figure(animal, 0x20)));
                }
            }
            Input in;
            in.args[0] = n;
            const bool on = f.Compare(in);
            s.Back();
            if (!on) {
                return;
            }
        }
    }
    Cases(f, places, 150, CollectCase);
}

} // namespace zeus::reimpl::offline
