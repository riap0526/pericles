// Offline test of games/zeus/reimpl/figure/school_walkers (0x432960, 0x432b00, 0x432cb0, 0x432e60, 0x433010, 0x433170),
// against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake
// callees (no game, no DLL). The test places its data at addresses it writes as literals, not the implementation's
// constants.
//
// Hand-written cases with literals; random states against a second model: eax, all of the copy's memory, the callees'
// calls in order, only declared bytes written, every branch mark reached; some of the states also with the tables at
// another place (test_moved_tables.h). The fakes answer with junk in the bytes of eax nobody should look at, and note
// what is in the records when they are called: 0x432960 tells its figure its building only after 0x4d6630. This checks
// our code against our reading of the original; that it is the same as the original is shown by the comparison with the
// exe's own code and in the game.
#include "games/zeus/reimpl/figure/school_walkers.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitRoad = 0x4a3b40, kLitCost = 0x433d50, kLitCreate = 0x4d9fd0, kLitRoam = 0x4d6630;
constexpr u32 kLitY = 0xf13940, kLitX = 0xf13944, kLitFlags = 0xef60b0, kLitRoadFlag = 0xef6163;

enum Fn { kScholar, kAstronomer, kTrainees, kInventor, kWorkshop, kCurator };

// What the fakes answer in the present case.
u32 g_building = 1;
u32 g_road = 0, g_went = 0;
s32 g_cost = 0;
int g_makes[2] = {0, 0};
u8 g_more = 0; // what the callees add to the building's +0xa8

u8 g_owner = 0; // what is added to the owner whenever a figure is made: it is read again for the second
int __cdecl FakeRoad(int x, int y, int size)
{
    Record(kLitRoad, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(size));
    if (g_road != 0) {
        Wr<s32>(kLitY, y + 1);
        Wr<s32>(kLitX, x - 1);
    }
    return static_cast<int>(g_road);
}
int __cdecl FakeCost(int type, int column)
{
    Record(kLitCost, 0, static_cast<u32>(type), static_cast<u32>(column));
    return g_cost;
}
// Notes the arguments, then the building's count of days, its last figure and how many are out. The square found is
// another one afterwards, and one more is out.
int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    const auto before = std::count_if(g_made.begin(), g_made.end(),
                                      [](const Made &m) { return m.who == kLitCreate && m.self == 0; });
    Record(kLitCreate, 0, static_cast<u32>(owner), static_cast<u32>(kind), static_cast<u32>(x), static_cast<u32>(y));
    Record(kLitCreate, 1, static_cast<u32>(direction), static_cast<u32>(onMap), BuildingNow<u8>(g_building, 0x32),
           BuildingNow<u16>(g_building, 0x2a) | static_cast<u32>(BuildingNow<u8>(g_building, 0xa8)) << 16);
    Wr<s32>(kLitY, y + 100);
    Wr<s32>(kLitX, x + 200);
    BuildingNow<u8>(g_building, 0xa8) = static_cast<u8>(BuildingNow<u8>(g_building, 0xa8) + g_more);
    BuildingNow<u8>(g_building, 0x01) = static_cast<u8>(BuildingNow<u8>(g_building, 0x01) + g_owner);
    const int made = g_makes[before == 0 ? 0 : 1];
    if (made != 0) {
        FigureNow<u8>(static_cast<u32>(made), 0x0a) = static_cast<u8>(kind);
        FigureNow<u8>(static_cast<u32>(made), 0x0e) = 1;
        FigureNow<u16>(static_cast<u32>(made), 0x5a) = 0;
    }
    return made;
}
int __cdecl FakeRoam(int figure)
{
    const u32 f = static_cast<u32>(figure);
    Record(kLitRoam, 0, f, FigureNow<u16>(f, 0x5a), FigureNow<u8>(f, 0x38), BuildingNow<u16>(g_building, 0x2a));
    BuildingNow<u8>(g_building, 0xa8) = static_cast<u8>(BuildingNow<u8>(g_building, 0xa8) + g_more);
    FigureNow<u16>(f, 0x24) = 0x1234;
    return static_cast<int>(g_went);
}

// --- the models, from what the disassembly means

// The days to wait for so many workers of those needed; 0: nobody is sent.
int Wait(s32 percent, const std::array<int, 5> &waits)
{
    constexpr int kSteps[] = {100, 75, 50, 25, 1};
    for (std::size_t k = 0; k < 5; ++k) {
        if (percent >= kSteps[k]) {
            return waits[k];
        }
    }
    return 0;
}
u32 AskRoad(u32 b)
{
    if (Rd<s16>(b + 0x18) <= 0) {
        Wr<u8>(b + 0xd3, 2);
    }
    return static_cast<u32>(FakeRoad(Rd<s16>(b + 6), Rd<s16>(b + 8), Rd<u8>(b + 3)));
}
int Make(u32 b, int kind)
{
    return FakeCreate(Rd<u8>(b + 1), kind, Rd<s32>(kLitX), Rd<s32>(kLitY), 0, 1);
}
u32 OneMoreOut(u32 b, u32 eax)
{
    Wr<u8>(b + 0xa8, static_cast<u8>(Rd<u8>(b + 0xa8) + 1));
    return AlIn(eax, Rd<u8>(b + 0xa8));
}

u32 ModelScholar(u32 n)
{
    const u32 b = Building(n, 0);
    u32 eax = AskRoad(b);
    if (eax == 0) {
        return 0;
    }
    if (Rd<u8>(kLitRoadFlag) != 0) {
        return AlIn(eax, Rd<u8>(kLitRoadFlag));
    }
    const s32 type = Rd<s16>(b + 0x10);
    const bool blessed = Rd<u8>(b + 0xdb) != 0;
    if (!blessed) {
        eax = static_cast<u32>(type);
        if (Rd<u8>(kLitFlags + static_cast<u32>(type)) != 0) {
            return eax;
        }
    }
    if (Rd<u8>(b + 0xda) != 0) {
        return AlIn(eax, Rd<u8>(b + 0xda));
    }
    const s32 cost = FakeCost(type, 5);
    if (cost <= 0) {
        return static_cast<u32>(cost);
    }
    const s32 percent = Rd<s16>(b + 0x40) * 100 / cost;
    const int wait = Wait(percent, {4, 5, 10, 17, 30});
    if (wait == 0) {
        return static_cast<u32>(percent);
    }
    Wr<u8>(b + 0x32, static_cast<u8>(Rd<u8>(b + 0x32) + 1));
    if (Rd<u8>(b + 0x32) <= wait) {
        return static_cast<u32>(wait);
    }
    Wr<u8>(b + 0x32, 0);
    if (Rd<u8>(b + 0xa8) >= (blessed ? 2 : 1)) {
        return static_cast<u32>(wait);
    }
    const u32 f = static_cast<u32>(Make(b, 0x48));
    if (f == 0) {
        return 0;
    }
    Wr<u8>(Figure(f, 0x38), 0x0a);
    eax = static_cast<u32>(FakeRoam(static_cast<int>(f)));
    Wr<u16>(b + 0x2a, static_cast<u16>(f));
    Wr<u16>(Figure(f, 0x5a), static_cast<u16>(n));
    return OneMoreOut(b, eax);
}

u32 ModelSupplied(u32 n, int kind, const std::array<int, 5> &waits)
{
    const u32 b = Building(n, 0);
    u32 eax = AskRoad(b);
    if (eax == 0) {
        return 0;
    }
    if (Rd<u8>(kLitRoadFlag) != 0) {
        return AlIn(eax, Rd<u8>(kLitRoadFlag));
    }
    const s32 type = Rd<s16>(b + 0x10);
    if (Rd<u8>(kLitFlags + static_cast<u32>(type)) != 0) {
        Wr<u8>(b + 0xa9, 0);
    }
    if (Rd<u8>(b + 0xa9) == 0) {
        return AlIn(static_cast<u32>(type), 0);
    }
    const u32 most = Rd<u8>(b + 0xdb) != 0 ? 2 : 1;
    if (Rd<u8>(b + 0xa8) >= most) {
        return most;
    }
    if (Rd<u8>(b + 0xda) != 0) {
        return Rd<u8>(b + 0xda);
    }
    const s32 cost = FakeCost(type, 5);
    if (cost <= 0) {
        return static_cast<u32>(cost);
    }
    const s32 percent = Rd<s16>(b + 0x40) * 100 / cost;
    const int wait = Wait(percent, waits);
    if (wait == 0) {
        return static_cast<u32>(percent);
    }
    const u8 days = static_cast<u8>(Rd<u8>(b + 0x32) + 1);
    Wr<u8>(b + 0x32, days > wait ? u8{0} : days);
    if (days <= wait) {
        return days;
    }
    const u32 f = static_cast<u32>(Make(b, kind));
    if (f == 0) {
        return 0;
    }
    Wr<u16>(b + 0x2a, static_cast<u16>(f));
    Wr<u8>(Figure(f, 0x38), 0x0a);
    Wr<u16>(Figure(f, 0x5a), static_cast<u16>(n));
    eax = static_cast<u32>(FakeRoam(static_cast<int>(f)));
    return OneMoreOut(b, eax);
}

// The University (two figures, asked for its flags before the count) and the Workshop (one, after it).
u32 ModelTrainees(u32 n, bool university)
{
    const u32 b = Building(n, 0);
    const u32 road = AskRoad(b);
    if (road == 0) {
        return 0;
    }
    if (Rd<u8>(b + 0xda) != 0) {
        return AlIn(road, Rd<u8>(b + 0xda));
    }
    const s32 type = Rd<s16>(b + 0x10);
    const s32 cost = FakeCost(type, 5);
    if (cost <= 0) {
        return static_cast<u32>(cost);
    }
    const s32 percent = Rd<s16>(b + 0x40) * 100 / cost;
    const int wait = Wait(percent, {8, 15, 30, 50, 100});
    if (wait == 0) {
        return static_cast<u32>(percent);
    }
    const u8 ofType = Rd<u8>(kLitFlags + static_cast<u32>(type)), ofRoad = Rd<u8>(kLitRoadFlag);
    if (university && (ofType != 0 || ofRoad != 0)) {
        return AlIn(static_cast<u32>(percent), ofType != 0 ? ofType : ofRoad);
    }
    const u8 days = static_cast<u8>(Rd<u8>(b + 0x32) + 1);
    Wr<u8>(b + 0x32, days);
    if (days <= wait) {
        return days;
    }
    if (!university && (ofType != 0 || ofRoad != 0)) {
        return ofRoad != 0 ? ofRoad : ofType;
    }
    Wr<u8>(b + 0x32, 0);
    if (university) {
        if (const u32 first = static_cast<u32>(Make(b, 0x4b)); first != 0) {
            Wr<u8>(Figure(first, 0x38), 6);
            Wr<u16>(Figure(first, 0x5a), static_cast<u16>(n));
        }
    }
    const u32 f = static_cast<u32>(Make(b, university ? 0x49 : 0x4a));
    if (f == 0) {
        return 0;
    }
    Wr<u8>(Figure(f, 0x38), 6);
    Wr<u16>(Figure(f, 0x5a), static_cast<u16>(n));
    Wr<u16>(b + 0x2a, static_cast<u16>(f));
    return OneMoreOut(b, f);
}

int Model(Fn f, u32 n)
{
    switch (f) {
    case kScholar: return static_cast<int>(ModelScholar(n));
    case kAstronomer: return static_cast<int>(ModelSupplied(n, 0x49, {8, 15, 30, 50, 100}));
    case kTrainees: return static_cast<int>(ModelTrainees(n, true));
    case kInventor: return static_cast<int>(ModelSupplied(n, 0x4a, {3, 7, 15, 29, 44}));
    case kWorkshop: return static_cast<int>(ModelTrainees(n, false));
    default: return static_cast<int>(ModelSupplied(n, 0x4b, {3, 7, 15, 29, 44}));
    }
}
int Ours(Fn f, int n)
{
    switch (f) {
    case kScholar: return zr::BibliothekeSendScholar(n);
    case kAstronomer: return zr::ObservatorySendAstronomer(n);
    case kTrainees: return zr::UniversitySendTrainees(n);
    case kInventor: return zr::LaboratorySendInventor(n);
    case kWorkshop: return zr::InventorsWorkshopSendTrainee(n);
    default: return zr::MuseumSendCurator(n);
    }
}

// What the fakes write that the functions do not: a building's owner.
const std::vector<ri::Region> kFakeWrites = {{kLitBuildings + 1, 1, kLitBuildingSize, 4000}};

void Case(Fn f, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const u32 n = g_building;
    const std::function<int()> ours = [f, n] { return Ours(f, static_cast<int>(n)); };
    const auto model = [f, n](u32) { return Model(f, n); };
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want, kFakeWrites);
}

// --- the states

void RandomState(Fn f)
{
    static constexpr int kWaits[][5] = {{4, 5, 10, 17, 30}, {8, 15, 30, 50, 100}, {8, 15, 30, 50, 100},
                                        {3, 7, 15, 29, 44}, {8, 15, 30, 50, 100}, {3, 7, 15, 29, 44}};
    g_building = static_cast<u32>(Pick({1, 2, 3999}));
    const u32 b = Building(g_building, 0);
    Fill(b, 0x118);
    const int type = Pick({0xca + f, 0xca + f, 0xca + f, 0, 0xb3, 0xdc, 0x1ca, -1, -300});
    Wr<s16>(b + 0x10, static_cast<s16>(type));
    std::memset(Mem(kLitFlags - 0x200), 0, 0x500);
    Wr<u8>(kLitFlags + static_cast<u32>(type), static_cast<u8>(OneIn(9) ? Pick({1, 0x80}) : 0));
    if (OneIn(12)) {
        Wr<u8>(kLitRoadFlag, static_cast<u8>(Pick({1, 0xff})));
    }
    Wr<s16>(b + 6, static_cast<s16>(Pick({Rnd(0, 200), Rnd(0, 200), -3})));
    Wr<s16>(b + 8, static_cast<s16>(Pick({Rnd(0, 200), Rnd(0, 200), -3})));
    Wr<u8>(b + 3, static_cast<u8>(Pick({3, 5, 0x83})));
    Wr<u8>(b + 1, static_cast<u8>(Pick({1, 7, 0x90})));
    Wr<s16>(b + 0x18, static_cast<s16>(Pick({1, 0, -1, 32767, -32768})));
    Wr<u8>(b + 0xda, static_cast<u8>(OneIn(12) ? Pick({1, 0x80}) : 0));
    Wr<u8>(b + 0xdb, static_cast<u8>(Pick({0, 1, 0x80})));
    Wr<u8>(b + 0xa8, static_cast<u8>(Pick({0, 0, 0, 1, 2, 255})));
    Wr<u8>(b + 0xa9, static_cast<u8>(OneIn(10) ? 0 : Pick({1, 0x80})));
    g_cost = OneIn(12) ? Pick({0, -1, -70000}) : Pick({100, 100, 7, 12, 1});
    const int step = Rnd(0, 4);
    const int share[] = {100, 75, 50, 25, 1};
    const int workers = OneIn(10) ? Pick({0, -1, -32768, 32767})
                                  : g_cost <= 0 ? 5 : (share[step] * g_cost + 99) / 100 + Pick({0, 0, 0, -1, 1});
    Wr<s16>(b + 0x40, static_cast<s16>(workers));
    const int wait = kWaits[f][step];
    Wr<u8>(b + 0x32, static_cast<u8>(Pick({wait, wait, wait - 1, wait + 1, 254, 254, 255, 0})));
    g_road = OneIn(14) ? 0 : static_cast<u32>(g_rng()) | 0x100u;
    g_went = static_cast<u32>(g_rng());
    g_more = static_cast<u8>(Pick({0, 1, 0xff}));
    g_owner = static_cast<u8>(Pick({0, 1, 7}));
    g_makes[0] = OneIn(6) ? 0 : Pick({1, 1999});
    g_makes[1] = OneIn(6) ? 0 : 5;
    for (u32 n : {1u, 5u, 1999u}) {
        Fill(Figure(n, 0), 0x184);
    }
}

// A building of learning that sends on its next day: the square found is 9, 21, all of its 100 workers there.
void Ready(Fn f, u8 days)
{
    std::memset(Mem(kLitFlags - 0x200), 0, 0x500);
    std::memset(Mem(kLitBuildings), 0, 8 * 0x118);
    std::memset(Mem(kLitFigures), 0, 8 * 0x184);
    g_building = 3;
    const u32 b = 0x92e658 + 3 * 0x118;
    Wr<u8>(b + 1, 2);
    Wr<u8>(b + 3, 4);
    Wr<s16>(b + 6, 10);
    Wr<s16>(b + 8, 20);
    Wr<s16>(b + 0x10, static_cast<s16>(0xca + f));
    Wr<s16>(b + 0x18, 1);
    Wr<u16>(b + 0x2a, 0x77);
    Wr<u8>(b + 0x32, days);
    Wr<s16>(b + 0x40, 100);
    Wr<u8>(b + 0xa9, 1);
    g_road = 0x55667701;
    g_cost = 100;
    g_went = 0x0badf00d;
    g_more = 0;
    g_owner = 0;
    g_makes[0] = 5;
    g_makes[1] = 6;
}

void HandCases()
{
    const u32 b = 0x92e658 + 3 * 0x118;
    const auto called = [](std::size_t k, u32 who, u32 self, u32 a0, u32 a1, u32 a2, u32 a3) {
        return k < g_made.size() && g_made[k] == Made{who, self, {a0, a1, a2, a3}};
    };

    Ready(kScholar, 4);
    u32 want = 0x0badf001;
    Case(kScholar, "scholar_send: the fifth day with all the workers", &want);
    Check(g_made.size() == 5 && called(0, 0x4a3b40, 0, 10, 20, 4, 0) && called(1, 0x433d50, 0, 0xca, 5, 0, 0) &&
              called(2, 0x4d9fd0, 0, 2, 0x48, 9, 21) && called(3, 0x4d9fd0, 1, 0, 1, 0, 0x77) &&
              called(4, 0x4d6630, 0, 5, 0, 0x0a, 0x77),
          "scholar_send: he is sent roaming before he and the building know of each other");
    Check(Rd<u16>(b + 0x2a) == 5 && Rd<u8>(b + 0xa8) == 1 && Rd<u8>(b + 0x32) == 0 && Rd<u16>(Figure(5, 0x5a)) == 3 &&
              Rd<u8>(Figure(5, 0x38)) == 0x0a && Rd<u8>(b + 0xd3) == 0,
          "scholar_send: what is written");
    Ready(kScholar, 3);
    want = 4;
    Case(kScholar, "scholar_send: the fourth day", &want);
    Check(Rd<u8>(b + 0x32) == 4 && g_made.size() == 2, "scholar_send: only counted");
    Ready(kScholar, 200);
    Wr<u8>(b + 0xa8, 1);
    Wr<s16>(b + 0x40, 74);
    want = 10;
    Case(kScholar, "scholar_send: one is out: the count starts again all the same", &want);
    Check(Rd<u8>(b + 0x32) == 0 && Rd<u8>(b + 0xa8) == 1, "scholar_send: nobody made");

    Ready(kAstronomer, 8);
    want = 0x0badf001;
    Case(kAstronomer, "astronomer_send: the ninth day", &want);
    Check(g_made.size() == 5 && called(2, 0x4d9fd0, 0, 2, 0x49, 9, 21) && called(4, 0x4d6630, 0, 5, 3, 0x0a, 5),
          "astronomer_send: he knows his building when he is sent roaming");
    Ready(kAstronomer, 8);
    Wr<u8>(kLitFlags + 0xcb, 1);
    want = 0;
    Case(kAstronomer, "astronomer_send: the type's byte takes the supply away", &want);
    Check(Rd<u8>(b + 0xa9) == 0 && Rd<u8>(b + 0x32) == 8, "astronomer_send: +0xa9 is 0, the count is as it was");
    Ready(kAstronomer, 255);
    want = 0;
    Case(kAstronomer, "astronomer_send: the count wraps", &want);

    Ready(kInventor, 3);
    Wr<u8>(b + 0xdb, 1);
    Wr<u8>(b + 0xa8, 1);
    want = 0x0badf002;
    Case(kInventor, "inventor_send: the fourth day, blessed, a second one", &want);
    Check(called(2, 0x4d9fd0, 0, 2, 0x4a, 9, 21), "inventor_send: the kind 0x4a");
    Ready(kCurator, 44);
    Wr<s16>(b + 0x40, 1);
    want = 0x0badf001;
    Case(kCurator, "curator_send: the 45th day with one worker of a hundred", &want);
    Check(called(2, 0x4d9fd0, 0, 2, 0x4b, 9, 21), "curator_send: the kind 0x4b");

    Ready(kTrainees, 8);
    want = 1;
    Case(kTrainees, "trainees_send: the ninth day (the figure 6 with the count 1 in its low byte)", &want);
    Check(g_made.size() == 6 && called(2, 0x4d9fd0, 0, 2, 0x4b, 9, 21) && called(4, 0x4d9fd0, 0, 2, 0x49, 209, 121),
          "trainees_send: 0x4b, then 0x49 on the square as it is by then");
    Check(Rd<u16>(b + 0x2a) == 6 && Rd<u8>(b + 0xa8) == 1 && Rd<u16>(Figure(5, 0x5a)) == 3 &&
              Rd<u16>(Figure(6, 0x5a)) == 3 && Rd<u8>(Figure(5, 0x38)) == 6 && Rd<u8>(Figure(6, 0x38)) == 6,
          "trainees_send: both know the building, the building knows the second");
    Ready(kTrainees, 8);
    Wr<u8>(kLitRoadFlag, 0x80);
    want = 0x80; // of the 100 in the low byte nothing is left
    Case(kTrainees, "trainees_send: 0xef6163 is asked before the count", &want);
    Check(Rd<u8>(b + 0x32) == 8, "trainees_send: not counted");
    Ready(kTrainees, 8);
    Wr<u8>(kLitRoadFlag, 0x80);
    g_cost = 1;
    Wr<s16>(b + 0x40, 5);
    want = 0x180; // 500 of a hundred: 0x1f4, its low byte replaced
    Case(kTrainees, "trainees_send: kept in with five times the workers needed", &want);

    Ready(kWorkshop, 8);
    want = 1;
    Case(kWorkshop, "workshop_trainee: the ninth day", &want);
    Check(g_made.size() == 4 && called(2, 0x4d9fd0, 0, 2, 0x4a, 9, 21) && Rd<u8>(Figure(5, 0x38)) == 6,
          "workshop_trainee: the kind 0x4a");
    Ready(kWorkshop, 8);
    Wr<u8>(kLitRoadFlag, 0x80);
    want = 0x80;
    Case(kWorkshop, "workshop_trainee: 0xef6163 is asked after the count", &want);
    Check(Rd<u8>(b + 0x32) == 9 && g_made.size() == 2, "workshop_trainee: the count runs on past the limit");
}

void RandomCases()
{
    for (const Fn f : {kScholar, kAstronomer, kTrainees, kInventor, kWorkshop, kCurator}) {
        for (int e = 0; e < 500; ++e) {
            RandomState(f);
            Case(f, nullptr, nullptr, e % 25 == 0);
        }
    }
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind W = ri::CalleeKind::kTwice;
    const auto building = [](u32 field, u32 bytes) { return ri::Region{0x92e658 + field, bytes, 0x118, 4000}; };
    // A new figure, the square found, the building's last figure, days and problem.
    const std::vector<ri::Region> trainee = {{0xdbd788, 0x184, 0x184, 2000},
                                             {0xdbb838, 0x14},
                                             {0xdbb84c, 1999 * 4},
                                             {0xef57f0, 4},
                                             {0xef5800, 0x5bc},
                                             {0xd0d878, 103968},
                                             {0x8f9858, 8808},
                                             {0xfeb084, 4},
                                             {0xfeb0c8, 4},
                                             {0xf13624, 0x1c4},
                                             {0xf13940, 8},
                                             building(0x2a, 2),
                                             building(0x32, 1),
                                             building(0xd3, 1)};
    std::vector<ri::Region> scholar = trainee, supplied, trainees = trainee;
    trainees.push_back(building(0xa8, 1));
    scholar.insert(scholar.end(), {{0xda2470, 0x20}, {0x665e44, 4}, building(0x34, 1)});
    supplied = scholar;
    scholar.push_back(building(0xa8, 1));
    supplied.push_back(building(0xa8, 2));
    const std::vector<std::pair<ri::CalleeKind, DWORD>> three = {{W, kLitRoad}, {W, kLitCost}, {W, kLitCreate}};
    std::vector<std::pair<ri::CalleeKind, DWORD>> four = three;
    four.push_back({W, kLitRoam});
    g_functions = {
        {&zr::kBibliothekeSendScholar,
         "scholar_send",
         0x432960,
         {0x53, 0x55, 0x8b, 0x6c, 0x24, 0x0c, 0x56, 0x57},
         C,
         1,
         30,
         scholar,
         four},
        {&zr::kObservatorySendAstronomer,
         "astronomer_send",
         0x432b00,
         {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
         C,
         1,
         32,
         supplied,
         four},
        {&zr::kUniversitySendTrainees,
         "trainees_send",
         0x432cb0,
         {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
         C,
         1,
         28,
         trainees,
         three},
        {&zr::kLaboratorySendInventor,
         "inventor_send",
         0x432e60,
         {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
         C,
         1,
         32,
         supplied,
         four},
        {&zr::kInventorsWorkshopSendTrainee,
         "workshop_trainee",
         0x433010,
         {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
         C,
         1,
         26,
         trainees,
         three},
        {&zr::kMuseumSendCurator,
         "curator_send",
         0x433170,
         {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x8d, 0x04},
         C,
         1,
         32,
         supplied,
         four},
    };
    Begin(g_functions.size());
    // The buildings 1, 2 and 3999, the figures 1, 5 and 1999, the types' bytes, the square found.
    g_parts = {{0x92e000, 0x930000}, {0xa3f000, 0xa41000}, {0xdbd000, 0xdbf000},
               {0xe7a000, 0xe7c000}, {0xef5000, 0xef7000}, {0xf13000, 0xf14000}};
    WriteJump(kLitRoad, reinterpret_cast<const void *>(&FakeRoad));
    WriteJump(kLitCost, reinterpret_cast<const void *>(&FakeCost));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitRoam, reinterpret_cast<const void *>(&FakeRoam));
    CheckRegistrations();
    HandCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
