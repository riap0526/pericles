// Offline test of games/zeus/reimpl/figure/company_making (0x4dda00, 0x4de980), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax (0x4de980 leaves the caller's, or the
// caller's with 0 in al, when there is nothing to take away), all of the copy's memory, the callees' calls in order,
// only declared bytes written (the word before the building table among them, which an enemy's company clears), every
// branch mark reached; some of the states also with the tables at another place (test_moved_tables.h). The fakes now
// and then change what the functions read after the call (the building, which companies are in use, the count of all,
// the company's selected byte). This checks our code against our reading of the original; that it is the same as the
// original is shown by the comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/figure/company_making.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitTotals = 0x4ddd70, kLitRoadTile = 0x4a3d40, kLitCreate = 0x4d9fd0, kLitDelete = 0x4da250;
constexpr u32 kLitDeselect = 0x5248d0;
constexpr u32 kLitFoundY = 0xf13940, kLitFoundX = 0xf13944, kLitAll = 0xfeb43c;

// What the fakes answer with (a place of the copy that nothing else uses): the square of the palace's road, y and x;
// the number of the next figure.
constexpr u32 kAnswerY = 0x480000, kAnswerX = 0x480004, kAnswerFigure = 0x480008;

constexpr int kMostFigures = 300, kMostBuildings = 70; // of the random states: the parts compared end there

enum Fn { kCreate, kRemove };

// The present call's building (0x4dda00) or company (0x4de980), for the fakes that change them.
int g_building = 0, g_company = 0;

// What the fakes write that the functions do not: a building's +1 and +6 .. +9.
const std::vector<ri::Region> kFakeWrites = {{kLitBuildings + 1, 1, kLitBuildingSize, 4000},
                                             {kLitBuildings + 6, 4, kLitBuildingSize, 4000}};

// The records of the companies as they are at the call: a hash of the bytes in use.
u32 InUse()
{
    u32 h = 0;
    for (u32 n = 0; n < 100; ++n) {
        h = h * 31 + ArmyNow<u8>(n, 0);
    }
    return h;
}
// Counts the companies anew, as the original does: what is added to the count afterwards is added to this.
int __cdecl FakeTotals()
{
    Record(kLitTotals, 0, InUse());
    Wr<u32>(kLitAll, InUse() % 50);
    return static_cast<int>(Hash(1, InUse()));
}
int __cdecl FakeRoadTile()
{
    Record(kLitRoadTile, 0);
    Wr<u32>(kLitFoundY, Rd<u32>(kAnswerY));
    Wr<u32>(kLitFoundX, Rd<u32>(kAnswerX));
    const u32 h = Hash(2, InUse());
    if (g_salt != 0 && h % 3 == 0) {
        const u32 b = static_cast<u32>(g_building);
        BuildingNow<u8>(b, 1) = static_cast<u8>(h >> 6);
        BuildingNow<u16>(b, 6) = static_cast<u16>(h >> 8);
        BuildingNow<u16>(b, 8) = static_cast<u16>(h >> 16);
    }
    if (g_salt != 0 && (h >> 4) % 3 == 0) {
        const u32 n = 1 + (h >> 20) % 20;
        ArmyNow<u8>(n, 0) = ArmyNow<u8>(n, 0) == 0 ? 1 : 0;
    }
    return static_cast<int>(Hash(2, 0));
}
int __cdecl FakeCreate(int owner, int kind, int x, int y, int direction, int onMap)
{
    Record(kLitCreate, 0, static_cast<u32>(owner), static_cast<u32>(kind), static_cast<u32>(x), static_cast<u32>(y));
    Record(kLitCreate, 1, static_cast<u32>(direction), static_cast<u32>(onMap), InUse());
    const s32 n = Rd<s32>(kAnswerFigure);
    if (n != 0) {
        FigureNow<u8>(static_cast<u32>(n), 0x0e) = 1;
        FigureNow<u16>(static_cast<u32>(n), 0x5a) = 0;
        FigureNow<u16>(static_cast<u32>(n), 0x60) = 0;
    }
    const u32 h = Hash(5, InUse());
    if (g_salt != 0 && h % 2 == 0) {
        Wr<u32>(kLitAll, (h >> 8) % 1000);
    }
    return n;
}
int __cdecl FakeDelete(int figure)
{
    Record(kLitDelete, 0, static_cast<u32>(figure), InUse());
    FigureNow<u8>(static_cast<u32>(figure), 0x0e) = 0;
    const u32 h = Hash(6, static_cast<u32>(figure));
    if (g_salt != 0 && h % 2 == 0) {
        ArmyNow<u8>(static_cast<u32>(g_company), 0x92) = static_cast<u8>((h >> 8) % 2);
    }
    return static_cast<int>(Hash(3, static_cast<u32>(figure)));
}
int __cdecl FakeDeselect(int company)
{
    Record(kLitDeselect, 0, static_cast<u32>(company), ArmyNow<u8>(static_cast<u32>(company), 0x92));
    return static_cast<int>(Hash(4, static_cast<u32>(company)));
}

// --- the models, from what the disassembly means

int ModelCreate(int building, int kind)
{
    FakeTotals();
    FakeRoadTile();
    u32 n = 1;
    while (n <= 20 && Rd<u8>(Army(n, 0)) != 0) {
        ++n;
    }
    if (n > 20) {
        return 0;
    }
    const u16 b = static_cast<u16>(building);
    const u16 x = Rd<u16>(Building(static_cast<u32>(building), 6));
    const u16 y = Rd<u16>(Building(static_cast<u32>(building), 8));
    struct Field {
        u32 at;
        u8 v;
    };
    constexpr Field bytes[] = {{0, 1}, {1, 1}, {3, 1}, {0x42, 1}, {0x77, 0}};
    for (const Field &w : bytes) {
        Wr<u8>(Army(n, w.at), w.v);
    }
    Wr<u8>(Army(n, 2), static_cast<u8>(n - 1));
    const std::pair<u32, u16> words[] = {{4, static_cast<u16>(kind)},
                                         {6, b},
                                         {0x2a, 1},
                                         {0x2c, 50},
                                         {0x2e, x},
                                         {0x30, y},
                                         {0x32, x},
                                         {0x34, y},
                                         {0x36, Rd<u16>(kLitFoundX)},
                                         {0x38, Rd<u16>(kLitFoundY)},
                                         {0x7e, 0},
                                         {0x80, 0},
                                         {0x82, 0xffff}};
    for (const auto &[at, v] : words) {
        Wr<u16>(Army(n, at), v);
    }
    const u32 f = static_cast<u32>(FakeCreate(Rd<u8>(Building(static_cast<u32>(building), 1)), 0x0e, 0, 0, 0, 1));
    if (f != 0) {
        Wr<u16>(Figure(f, 0x5a), b);
        Wr<u16>(Figure(f, 0x60), static_cast<u16>(n));
    }
    Wr<u16>(Army(n, 0x40), static_cast<u16>(f));
    for (u32 at : {0x90u, 0x91u, 0x92u, 0x98u}) {
        Wr<u8>(Army(n, at), 0);
    }
    Wr<u8>(Army(n, 0x93), 1);
    Wr<u32>(kLitAll, Rd<u32>(kLitAll) + 1);
    return static_cast<int>(n);
}

int ModelRemove(u32 entry, int company)
{
    if (company < 1) {
        return static_cast<int>(entry);
    }
    const u32 n = static_cast<u32>(company);
    if (Rd<u8>(Army(n, 0)) == 0) {
        return static_cast<int>(entry & 0xffffff00u);
    }
    const s32 standard = Rd<s16>(Army(n, 0x40));
    Wr<u16>(Building(static_cast<u32>(static_cast<s32>(Rd<s16>(Army(n, 6)))), 0x50), 0);
    if (standard != 0) {
        FakeDelete(standard);
    }
    if (Rd<u8>(Army(n, 0x92)) != 0) {
        FakeDeselect(company);
    }
    std::memset(Mem(Army(n, 0)), 0, kLitArmySize);
    return FakeTotals();
}

// --- the states

void RandomState()
{
    g_salt = static_cast<u32>(g_rng());
    const int freeOne = Pick({1, 2, 20, 20, 21, 21, Rnd(1, 20)}); // the first one not in use; 21: none
    for (u32 n = 0; n < 100; ++n) {
        Wr<u8>(Army(n, 0), static_cast<u8>(static_cast<int>(n) == freeOne ? 0 : Pick({1, 1, 1, 2, 0x80})));
        if (static_cast<int>(n) > freeOne && OneIn(2)) {
            Wr<u8>(Army(n, 0), 0);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const u32 b = static_cast<u32>(Rnd(0, kMostBuildings - 1));
        Fill(Building(b, 0), kLitBuildingSize);
    }
    Wr<u32>(kAnswerY, static_cast<u32>(g_rng()));
    Wr<u32>(kAnswerX, static_cast<u32>(g_rng()));
    Wr<s32>(kAnswerFigure, OneIn(4) ? 0 : Rnd(1, kMostFigures - 1));
}
void RandomCompany(u32 n)
{
    Fill(Army(n, 1), kLitArmySize - 1);
    Wr<s16>(Army(n, 6), static_cast<s16>(OneIn(3) ? -1 : Rnd(0, kMostBuildings - 1)));
    Wr<s16>(Army(n, 0x40), static_cast<s16>(OneIn(3) ? 0 : Rnd(1, kMostFigures - 1)));
    Wr<u8>(Army(n, 0x92), static_cast<u8>(Pick({0, 0, 1, 0x80})));
    Wr<u16>(Building(static_cast<u32>(static_cast<s32>(Rd<s16>(Army(n, 6)))), 0x50), 0x7777);
}

void Case(Fn f, int a, int b, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [f, a, b] {
        return f == kCreate ? zr::CompanyCreateForBuilding(a, b) : zr::CompanyRemove(a);
    };
    const auto model = [f, a, b](u32 eax) { return f == kCreate ? ModelCreate(a, b) : ModelRemove(eax, a); };
    g_building = f == kCreate ? a : 0;
    g_company = f == kRemove ? a : 0;
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want, kFakeWrites);
}

void RandomCases()
{
    for (int e = 0; e < 1000; ++e) {
        RandomState();
        const int building = Rnd(0, kMostBuildings - 1), kind = Pick({0x0b, 0x0c, 0x0d, 0x5a000c, -3});
        Case(kCreate, building, kind, nullptr, nullptr, e % 40 == 0);
    }
    for (int e = 0; e < 1000; ++e) {
        RandomState();
        const int n = OneIn(10) ? Pick({0, -1, -100}) : Rnd(1, 99);
        if (n > 0) {
            RandomCompany(static_cast<u32>(n));
        }
        Case(kRemove, n, 0, nullptr, nullptr, e % 40 == 0);
    }
}

bool MadeAt(std::size_t at, u32 who, u32 a, u32 b = 0, u32 c = 0, u32 d = 0)
{
    return g_made.size() > at && g_made[at].who == who && g_made[at].args == std::array<u32, 4>{a, b, c, d};
}

void HandCases()
{
    std::memset(Mem(kLitArmies), 0, 100 * kLitArmySize);
    // The company 2 is the first free one; the last building of the game's table, at (30, 40), of the owner 3; the
    // palace's road at y 7, x 8; the standard is the figure 1999.
    Wr<u8>(Army(1, 0), 1);
    std::memset(Mem(Army(2, 1)), 0xee, kLitArmySize - 1);
    Wr<u8>(Building(3999, 1), 3);
    Wr<u16>(Building(3999, 6), 30);
    Wr<u16>(Building(3999, 8), 40);
    Wr<u32>(kAnswerY, 7);
    Wr<u32>(kAnswerX, 8);
    Wr<s32>(kAnswerFigure, 1999);
    const u32 two = 2;
    Case(kCreate, 3999, 0x5a000c, "company_create: the company 2", &two);
    Check(g_made.size() == 4 && g_made[0].who == kLitTotals && g_made[1].who == kLitRoadTile &&
              MadeAt(2, kLitCreate, 3, 0x0e, 0, 0) && g_made[3].args[0] == 0 && g_made[3].args[1] == 1,
          "company_create: the count, the palace's road, then the standard at the map's corner");
    Check(Rd<u8>(Army(2, 0)) == 1 && Rd<u8>(Army(2, 1)) == 1 && Rd<u8>(Army(2, 2)) == 1 && Rd<u8>(Army(2, 3)) == 1 &&
              Rd<u16>(Army(2, 4)) == 0x0c && Rd<u16>(Army(2, 6)) == 3999 && Rd<u8>(Army(2, 0x42)) == 1 &&
              Rd<u8>(Army(2, 0x43)) == 0xee,
          "company_create: its number less one, the kind's low word, the building; +0x43 stays");
    Check(Rd<u16>(Army(2, 0x2a)) == 1 && Rd<u16>(Army(2, 0x2c)) == 50 && Rd<u16>(Army(2, 0x2e)) == 30 &&
              Rd<u16>(Army(2, 0x30)) == 40 && Rd<u16>(Army(2, 0x32)) == 30 && Rd<u16>(Army(2, 0x34)) == 40 &&
              Rd<u16>(Army(2, 0x36)) == 8 && Rd<u16>(Army(2, 0x38)) == 7 && Rd<u16>(Army(2, 0x40)) == 1999,
          "company_create: its places, home twice and the palace's road; its standard");
    Check(Rd<u16>(Army(2, 0x7e)) == 0 && Rd<u16>(Army(2, 0x80)) == 0 && Rd<u16>(Army(2, 0x82)) == 0xffff &&
              Rd<u8>(Army(2, 0x77)) == 0 && Rd<u8>(Army(2, 0x90)) == 0 && Rd<u8>(Army(2, 0x91)) == 0 &&
              Rd<u8>(Army(2, 0x92)) == 0 && Rd<u8>(Army(2, 0x93)) == 1 && Rd<u8>(Army(2, 0x98)) == 0,
          "company_create: the rest of its fields");
    Check(Rd<u16>(Figure(1999, 0x5a)) == 3999 && Rd<u16>(Figure(1999, 0x60)) == 2, "company_create: the standard's");
    // All twenty in use: only the two calls.
    for (u32 n = 1; n <= 20; ++n) {
        Wr<u8>(Army(n, 0), 1);
    }
    const u32 none = 0;
    Case(kCreate, 3999, 0x0c, "company_create: all twenty in use, the twenty-first not", &none);
    Check(g_made.size() == 2 && Rd<u8>(Army(21, 0)) == 0, "company_create: nothing made");

    // An enemy's company: its building is -1, whose +0x50 is the word at 0x92e590.
    std::memset(Mem(Army(34, 0)), 0xee, kLitArmySize);
    Wr<u8>(Army(34, 0), 1);
    Wr<s16>(Army(34, 6), -1);
    Wr<u16>(Army(34, 0x40), 0);
    Wr<u8>(Army(34, 0x92), 0);
    Wr<u16>(0x92e590, 0x1234);
    Case(kRemove, 34, 0, "company_remove: an enemy's, with no standard");
    Check(Rd<u16>(0x92e590) == 0 && g_made.size() == 1 && g_made[0].who == kLitTotals,
          "company_remove: the word before the building table; only the count");
    bool clear = true;
    for (u32 k = 0; k < kLitArmySize; ++k) {
        clear = clear && Rd<u8>(Army(34, k)) == 0;
    }
    Check(clear, "company_remove: the whole record is 0");
    // The city's own, with its standard and selected.
    Wr<u16>(Army(2, 0x40), 1999);
    Wr<u16>(Army(2, 6), 3999);
    Wr<u8>(Army(2, 0x92), 1);
    Wr<u16>(Building(3999, 0x50), 2);
    Case(kRemove, 2, 0, "company_remove: the city's own");
    Check(g_made.size() == 3 && g_made[0].who == kLitDelete && g_made[0].args[0] == 1999 &&
              MadeAt(1, kLitDeselect, 2, 1) && g_made[2].who == kLitTotals && Rd<u16>(Building(3999, 0x50)) == 0,
          "company_remove: the standard, the list of the selected ones, then the count");
    Case(kRemove, 2, 0, "company_remove: the same again, not in use now (eax: the caller's, al 0)");
    Case(kRemove, 0, 0, "company_remove: no company (eax: the caller's)");
    Check(g_made.empty(), "company_remove: nothing called");
}

} // namespace

int main()
{
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const auto building = [](u32 field, u32 size) {
        return ri::Region(kLitBuildings + field, size, kLitBuildingSize, 4000);
    };
    g_functions = {
        {&zr::kCompanyCreateForBuilding,
         "company_create",
         0x4dda00,
         {0x53, 0xe8, 0x6a, 0x03, 0x00, 0x00, 0xe8, 0x35},
         ri::Conv::kCdecl,
         2,
         6,
         {{kLitFigures, 0x184, 0x184, 2000},
          {0xdbb838, 0x14},
          {0xdbb84c, 1999 * 4},
          {0xef57f0, 4},
          {0xef5800, 0x5bc},
          {0xd0d878, 228 * 228 * 2},
          {0x8f9858, 8808},
          {0xfeb084, 4},
          {0xfeb0c8, 4},
          {0xf13624, 0x1c4},
          {0xfeb43c, 16},
          {0xfeb4f4, 4},
          {0xfeb538, 12},
          {0xfe6a74, 4},
          {0xf13940, 8},
          {0xfe463c, 4, 16, 170},
          {kLitArmies, 0x9c, 0x9c, 100}},
         {{O, kLitTotals}, {W, kLitRoadTile}, {W, kLitCreate}}},
        {&zr::kCompanyRemove,
         "company_remove",
         0x4de980,
         {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x85},
         ri::Conv::kCdecl,
         1,
         8,
         {{kLitFigures, 0x184, 0x184, 2000},
          {0xdbb838, 0x14},
          {0xdbb84c, 1999 * 4},
          {0xd0d878, 228 * 228 * 2},
          {0xfeb084, 4},
          {0xfeb0c8, 4},
          {0xef4fe8, 2000},
          building(0x1c, 4),
          building(0x2a, 8),
          building(0x56, 12),
          building(0x6a, 2),
          building(0x72, 2),
          building(0x9e, 1),
          building(0xa1, 1),
          building(0xa8, 2),
          building(0xb8, 2),
          building(0xbc, 8),
          building(0xc4, 2),
          building(0xc8, 4),
          building(0xf0, 4),
          building(0x114, 4),
          {kLitArmies + 8, 16, 0x9c, 100},
          {kLitArmies + 0x84, 4, 0x9c, 100},
          {0x8fbacc, 2, 0x23c, 22},
          {0x8fbad2, 6, 0x23c, 22},
          {0xf13958, 8},
          {0xfe6a5c, 1},
          {0xfe6a7c, 4},
          {0xfe9174, 2},
          {0xfeb0e8, 8},
          {0xfeb3e8, 8},
          {0xf0e4e8, 4, 0x1c, 8},
          {0xfe463c, 4, 16, 170},
          {0xfeb43c, 16},
          {0xfeb4f4, 4},
          {0xfeb538, 12},
          {0xfe6a74, 4},
          building(0x50, 2),
          {kLitArmies, 0x9c, 0x9c, 100},
          {0x92e590, 2},
          {0x7818e4, 80},
          {0x782884, 4}},
         {{O, kLitTotals}, {W, kLitDelete}, {W, kLitDeselect}}},
    };
    Begin(g_functions.size());
    // The buildings below kMostBuildings, the companies and the figures below kMostFigures, the square, the count.
    g_parts = {{0x92e000, 0x934000}, {0xdb7000, 0xdda000}, {0xf13000, 0xf14000}, {0xfeb000, 0xfec000}};
    WriteJump(kLitTotals, reinterpret_cast<const void *>(&FakeTotals));
    WriteJump(kLitRoadTile, reinterpret_cast<const void *>(&FakeRoadTile));
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitDelete, reinterpret_cast<const void *>(&FakeDelete));
    WriteJump(kLitDeselect, reinterpret_cast<const void *>(&FakeDeselect));
    CheckRegistrations();
    HandCases();
    RandomCases();
    Check(g_movedRuns > 40, "some of the calls with the tables at another place");
    return Finish();
}
