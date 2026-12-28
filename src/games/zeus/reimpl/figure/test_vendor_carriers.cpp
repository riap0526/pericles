// Offline test of games/zeus/reimpl/figure/vendor_carriers (0x4ce630, 0x4cf020, 0x4cf300, 0x4cf570), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no
// DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; every entry of the three tables of stock slots and one past each end; random states
// against a second model: eax, all of the copy's memory, the callees' calls in order, only declared bytes written,
// every branch mark reached; some of the states also with the tables at another place (test_moved_tables.h). The fake
// that makes a figure moves the vendor and changes its building, so that a value kept instead of read again shows.
#include "games/zeus/reimpl/figure/test_moved_tables.h"
#include "games/zeus/reimpl/figure/vendor_carriers.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitCreate = 0x4d9fd0, kLitRelease = 0x4cf270, kLitRemove = 0x489cc0, kLitPool = 0x48b830;

enum Fn { kArms, kGoods, kArmament, kFood };

// What the fakes answer and whom they change: set before a call, the same for ours and for the model.
int g_answers[24] = {};
u32 g_vendor = 1, g_source = 1;

std::size_t Made0() // how many figures were asked for so far
{
    return static_cast<std::size_t>(std::count_if(g_made.begin(), g_made.end(), [](const Made &m) {
        return m.who == kLitCreate && m.self == 0;
    }));
}

int __cdecl FakeCreate(int a, int kind, int x, int y, int direction, int b)
{
    const std::size_t k = Made0();
    Record(kLitCreate, 0, static_cast<u32>(a), static_cast<u32>(kind), static_cast<u32>(x), static_cast<u32>(y));
    // With what the source's counters are then.
    Record(kLitCreate, 1, static_cast<u32>(direction), static_cast<u32>(b), BuildingNow<u16>(g_source, 0x74),
           BuildingNow<u16>(g_source, 0xdc));
    const u32 change = Hash(static_cast<u32>(k), 3);
    FigureNow<u16>(g_vendor, 0x14) = static_cast<u16>(change);
    FigureNow<u16>(g_vendor, 0x16) = static_cast<u16>(change >> 16);
    FigureNow<u16>(g_vendor, 0x5a) = static_cast<u16>(change >> 8);
    return k < 24 ? g_answers[k] : 0;
}
// Every callee moves the vendor and gives it another building: what is read too early or too late is seen.
void MoveVendor(u32 change)
{
    FigureNow<u16>(g_vendor, 0x14) = static_cast<u16>(change);
    FigureNow<u16>(g_vendor, 0x16) = static_cast<u16>(change >> 16);
    FigureNow<u16>(g_vendor, 0x5a) = static_cast<u16>(change >> 8);
}
int __cdecl FakeRelease(int building) // with what the figure just made has by then
{
    const std::size_t k = Made0();
    const u32 last = k > 0 && k <= 24 ? static_cast<u32>(g_answers[k - 1]) : 0;
    Record(kLitRelease, 0, static_cast<u32>(building), FigureNow<u16>(last, 0x68), FigureNow<u8>(last, 0x7a),
           FigureNow<u16>(last, 0x5a));
    MoveVendor(Hash(static_cast<u32>(k), 7));
    return static_cast<int>(Hash(static_cast<u32>(building), 4));
}
int Took(u32 who, int building, int good, int amount)
{
    Record(who, 0, static_cast<u32>(building), static_cast<u32>(good), static_cast<u32>(amount));
    MoveVendor(Hash(static_cast<u32>(good), 5));
    return static_cast<int>(Hash(static_cast<u32>(amount), 6));
}
int __cdecl FakeRemove(int building, int good, int amount) { return Took(kLitRemove, building, good, amount); }
int __cdecl FakePool(int building, int good, int amount) { return Took(kLitPool, building, good, amount); }

// The stock slot of the goods 1 .. 0x16, from the tables' targets; any other good has -1.
constexpr int kSlotOf[] = {5,  6,  4,   3,  2,   1,  0,  7,  -1, -1, -1,
                           -1, -1, 0xa, 0xf, -1, -1, 0xb, -1, 9,  8,  0x13};
int SlotOf(int good) { return good >= 1 && good <= 0x16 ? kSlotOf[good - 1] : -1; }

// --- the model

struct Args {
    int good, loads, vendor, home, source, before;
};

int ModelMake(int follows, int slot, u32 vendor, int direction)
{
    const int made = FakeCreate(1, 0x2f, Rd<s16>(Figure(vendor, 0x14)), Rd<s16>(Figure(vendor, 0x16)), direction, 1);
    if (made != 0) {
        const u32 m = static_cast<u32>(made);
        Wr<u16>(Figure(m, 0x68), static_cast<u16>(follows));
        Wr<u8>(Figure(m, 0x7a), static_cast<u8>(slot));
        Wr<u16>(Figure(m, 0x5a), Rd<u16>(Figure(vendor, 0x5a)));
    }
    return made;
}

int Model(Fn f, const Args &a)
{
    const u32 vendor = static_cast<u32>(a.vendor), source = static_cast<u32>(a.source);
    int last = a.before;
    if (f == kArms) {
        const s32 figures = static_cast<s32>(static_cast<u32>(a.loads) * 2u);
        for (s32 k = 0; k < figures; k += 2) {
            last = ModelMake(last, 0xf, vendor, 8);
            last = ModelMake(last, 0x13, vendor, 8);
            for (u32 field : {0xdcu, 0x74u}) {
                Wr<u16>(Building(source, field), static_cast<u16>(Rd<u16>(Building(source, field)) - 100));
            }
        }
        return 1;
    }
    const int amount = static_cast<int>(static_cast<u32>(a.loads) * 100u);
    if (f == kFood && Rd<u16>(Building(source, 0x10)) == 0x39) {
        FakePool(a.source, a.good, amount);
    }
    else if (f != kArmament) {
        FakeRemove(a.source, a.good, amount);
    }
    const int most = std::clamp(a.loads, 1, f == kFood ? 8 : 4);
    for (int k = 0; k < most; ++k) {
        last = ModelMake(last, SlotOf(a.good), vendor, f == kArmament && k == 0 ? 8 : 0);
        if (last == 0 && f == kFood) {
            break;
        }
        if (last != 0 && f == kArmament) {
            FakeRelease(a.source);
        }
    }
    return 1;
}

// --- the states

// The numbers the random cases use lie in the parts compared (main).
int AnyFigure() { return OneIn(4) ? Rnd(1990, 1999) : Rnd(1, 60); }
int AnyBuilding() { return OneIn(4) ? Rnd(3990, 3999) : Rnd(1, 40); }

void Case(Fn f, const Args &a, const char *what = nullptr, bool moved = false)
{
    g_vendor = static_cast<u32>(a.vendor);
    g_source = static_cast<u32>(a.source);
    const std::function<int()> ours = [f, a] {
        switch (f) {
        case kArms: return zr::VendorCreateArmsCarriers(a.good, a.loads, a.vendor, a.home, a.source, a.before);
        case kGoods: return zr::VendorCreateGoodsCarriers(a.good, a.loads, a.vendor, a.home, a.source, a.before);
        case kArmament:
            return zr::VendorCreateArmamentCarriers(a.good, a.loads, a.vendor, a.home, a.source, a.before);
        default: return zr::VendorCreateFoodCarriers(a.good, a.loads, a.vendor, a.home, a.source, a.before);
        }
    };
    const u32 one = 1;
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, [f, a](u32) { return Model(f, a); }, what,
            &one);
}

void RandomState(const Args &a, int oneFails)
{
    g_salt = static_cast<u32>(g_rng());
    for (int &n : g_answers) {
        n = OneIn(oneFails) ? 0 : AnyFigure();
        n = n == a.vendor ? 0 : n;
        if (n != 0) {
            for (u32 field : {0x68u, 0x7au, 0x5au}) {
                Wr<u16>(Figure(static_cast<u32>(n), field), static_cast<u16>(g_rng()));
            }
        }
    }
    const u32 v = static_cast<u32>(a.vendor), s = static_cast<u32>(a.source);
    Wr<s16>(Figure(v, 0x14), static_cast<s16>(OneIn(4) ? Rnd(-32768, 32767) : Rnd(0, 227)));
    Wr<s16>(Figure(v, 0x16), static_cast<s16>(OneIn(4) ? Rnd(-32768, 32767) : Rnd(0, 227)));
    Wr<u16>(Figure(v, 0x5a), static_cast<u16>(g_rng()));
    Wr<u16>(Building(s, 0x10), static_cast<u16>(Pick({0x39, 0x39, 0x3a, 0x38, 0x139})));
    Wr<u16>(Building(s, 0x74), static_cast<u16>(Pick({0, 99, 100, 400, Rnd(0, 65535)})));
    Wr<u16>(Building(s, 0xdc), static_cast<u16>(Pick({0, 99, 100, 400, Rnd(0, 65535)})));
}

void RandomCases()
{
    for (int e = 0; e < 3200; ++e) {
        const Fn f = static_cast<Fn>(e % 4);
        Args a{};
        a.good = OneIn(10) ? static_cast<int>(g_rng()) : Rnd(-1, 0x18);
        a.loads = OneIn(12) && f != kArms ? Pick({100, 0x02000000, 0x7fffffff, static_cast<int>(0x80000000u)})
                  : f == kFood ? Pick({Rnd(1, 8), Rnd(1, 8), 8, 8, 9, 0, -1})
                  : f == kArms ? Pick({Rnd(1, 4), Rnd(1, 4), 6, 0, -1, 0x40000000, static_cast<int>(0x80000001u)})
                               : Pick({Rnd(1, 4), Rnd(1, 4), 4, 5, 0, -1});
        a.vendor = AnyFigure();
        a.home = static_cast<int>(g_rng());
        a.source = AnyBuilding();
        a.before = OneIn(2) ? a.vendor : static_cast<int>(g_rng());
        RandomState(a, f == kFood ? 14 : 5);
        Case(f, a, nullptr, e % 96 < 4);
    }
}

// Every entry of the tables, and past both ends of them.
void TableCases()
{
    for (const Fn f : {kGoods, kArmament, kFood}) {
        bool right = true;
        for (int good = -2; good <= 0x19; ++good) {
            const Args a{good, 1, 7, 9, 11, 7};
            RandomState(a, 1000000);
            g_answers[0] = 20;
            Case(f, a);
            right = right && Rd<u8>(Figure(20, 0x7a)) == static_cast<u8>(SlotOf(good));
        }
        Check(right, "every good's stock slot, and -1 for 0, 0x17 and the others that have none");
    }
}

void Hand(int first, int second, int third, int fourth)
{
    std::fill(std::begin(g_answers), std::end(g_answers), 0);
    g_answers[0] = first;
    g_answers[1] = second;
    g_answers[2] = third;
    g_answers[3] = fourth;
    for (u32 n = 20; n < 24; ++n) {
        Wr<u16>(Figure(n, 0x68), 0x7777);
        Wr<u8>(Figure(n, 0x7a), 0x77);
        Wr<u16>(Figure(n, 0x5a), 0x7777);
    }
    Wr<s16>(Figure(7, 0x14), 33);
    Wr<s16>(Figure(7, 0x16), -44);
    Wr<u16>(Building(11, 0x10), 0x3a);
}
bool Follows(u32 figure, u16 before, u8 slot)
{
    return Rd<u16>(Figure(figure, 0x68)) == before && Rd<u8>(Figure(figure, 0x7a)) == slot;
}
bool CallIs(std::size_t k, u32 who, u32 self, u32 a, u32 b, u32 c, u32 d)
{
    return k < g_made.size() && g_made[k] == Made{who, self, {a, b, c, d}};
}

void HandCases()
{
    Hand(20, 0, 21, 22);
    Wr<u16>(Building(11, 0x74), 150);
    Wr<u16>(Building(11, 0xdc), 200);
    Case(kArms, {0x16, 2, 7, 9, 11, 0x12345}, "vendor_arms_make: two loads, the second figure not made");
    Check(Follows(20, 0x2345, 0xf) && Follows(21, 0, 0xf) && Follows(22, 21, 0x13),
          "vendor_arms_make: 20 follows the one given, 21 nobody, 22 follows 21");
    Check(Rd<u16>(Building(11, 0x74)) == 0xffce && Rd<u16>(Building(11, 0xdc)) == 0,
          "vendor_arms_make: the counters 150 and 200 are -50 and 0");
    Check(CallIs(0, kLitCreate, 0, 1, 0x2f, 33, 0xffffffd4u),
          "vendor_arms_make: figure_create(1, 0x2f, 33, -44, ...)");
    Check(CallIs(1, kLitCreate, 1, 8, 1, 150, 200) && CallIs(5, kLitCreate, 1, 8, 1, 50, 100),
          "vendor_arms_make: the direction 8, and the counters go down after each pair");
    Hand(20, 21, 22, 23);
    Case(kArms, {0x16, 0, 7, 9, 11, 7}, "vendor_arms_make: no load");
    Check(g_made.empty() && Follows(20, 0x7777, 0x77), "vendor_arms_make: nothing is made");

    Hand(20, 0, 22, 23);
    Case(kGoods, {0x15, 3, 7, 9, 11, 7}, "vendor_goods_make: three loads, the second carrier not made");
    Check(Follows(20, 7, 8) && Follows(22, 0, 8) && Follows(23, 0x7777, 0x77),
          "vendor_goods_make: 20 follows the vendor, 22 nobody, no fourth");
    Check(g_made.size() == 7 && CallIs(0, kLitRemove, 0, 11, 0x15, 300, 0) && g_made[2].args[0] == 0,
          "vendor_goods_make: 300 taken out of the storage before the first; the direction 0");

    Hand(20, 0, 22, 23);
    Case(kArmament, {0xf, 4, 7, 9, 11, 7}, "vendor_arm_make: four loads, the second carrier not made");
    Check(Follows(20, 7, 0xf) && Follows(22, 0, 0xf) && Follows(23, 22, 0xf),
          "vendor_arm_make: 20 follows the vendor, 22 nobody, 23 follows 22");
    Check(g_made.size() == 11 && g_made[1].args[0] == 8 && g_made[4].args[0] == 0 && g_made[2].who == kLitRelease &&
              g_made[2].args[0] == 11 && g_made[2].args[1] == 7 && g_made[5].who == kLitCreate,
          "vendor_arm_make: the first direction 8, the others 0; one let go for each carrier made, after its fields");

    Hand(20, 21, 0, 23);
    Case(kFood, {7, 8, 7, 9, 11, 7}, "vendor_food_make: eight loads out of a storage, the third carrier not made");
    Check(Follows(20, 7, 0) && Follows(21, 20, 0) && Follows(23, 0x7777, 0x77) && g_made.size() == 7 &&
              CallIs(0, kLitRemove, 0, 11, 7, 800, 0),
          "vendor_food_make: all 800 taken, two carriers, no other after the one that failed");
    Hand(20, 21, 22, 23);
    Wr<u16>(Building(11, 0x10), 0x39);
    Case(kFood, {1, 1, 7, 9, 11, 7}, "vendor_food_make: one load out of a granary");
    Check(Follows(20, 7, 5) && Follows(21, 0x7777, 0x77) && CallIs(0, kLitPool, 0, 11, 1, 100, 0),
          "vendor_food_make: the granary's own function, one carrier");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    // What making a figure may write comes first in each.
    const std::vector<ri::Region> create = {{kLitFigures, 0x184, 0x184, 2000},
                                            {0xdbb838, 0x14},
                                            {0xdbb84c, 7996},
                                            {0xef57f0, 4},
                                            {0xef5800, 0x5bc},
                                            {0xd0d878, 103968},
                                            {0x8f9858, 8808},
                                            {0xfeb084, 4},
                                            {0xfeb0c8, 4},
                                            {0xf13624, 0x1c4}};
    const auto with = [&create](const std::vector<ri::Region> &more) {
        std::vector<ri::Region> all = create;
        all.insert(all.end(), more.begin(), more.end());
        return all;
    };
    g_functions = {
        {&zr::kVendorCreateArmsCarriers,
         "vendor_arms_make",
         0x4ce630,
         {0x8b, 0x54, 0x24, 0x08, 0x8b, 0x4c, 0x24, 0x04},
         C,
         6,
         8,
         with({{kLitBuildings + 0x74, 2, 0x118, 4000}, {kLitBuildings + 0xdc, 2, 0x118, 4000}}),
         {{W, kLitCreate}}},
        {&zr::kVendorCreateGoodsCarriers,
         "vendor_goods_make",
         0x4cf020,
         {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
         C,
         6,
         31,
         with({{kLitBuildings + 0x12, 2, 0x118, 4000},
               {kLitBuildings + 0x3c, 2, 0x118, 4000},
               {0xfe9844, 144},
               {0xfeb2ac, 288},
               {0xd4cfc8, 207936}}),
         {{O, kLitRemove}, {W, kLitCreate}}},
        {&zr::kVendorCreateArmamentCarriers,
         "vendor_arm_make",
         0x4cf300,
         {0x8b, 0x44, 0x24, 0x04, 0x53, 0x48, 0x55, 0x56},
         C,
         6,
         31,
         with({{kLitBuildings + 0x56, 12, 0x118, 4000}, {kLitBuildings + 0xa8, 1, 0x118, 4000}}),
         {{W, kLitCreate}, {O, kLitRelease}}},
        {&zr::kVendorCreateFoodCarriers,
         "vendor_food_make",
         0x4cf570,
         {0x8b, 0x54, 0x24, 0x04, 0x53, 0x55, 0x56, 0x8d},
         C,
         6,
         49,
         with({{kLitBuildings, 1120000}, {0xfeb088, 0x400}, {0xfe9844, 144}, {0xfeb2ac, 288}, {0xd4cfc8, 207936}}),
         {{O, kLitPool}, {O, kLitRemove}, {W, kLitCreate}}},
    };
    Begin(g_functions.size());
    // The figures 0 .. 60 and 1990 .. 1999, the buildings 0 .. 40 and 3990 .. 3999.
    g_parts = {{0x92e000, 0x932000}, {0xa3f000, 0xa40000}, {0xdbd000, 0xdc4000}, {0xe79000, 0xe7b000}};
    WriteJump(kLitCreate, reinterpret_cast<const void *>(&FakeCreate));
    WriteJump(kLitRelease, reinterpret_cast<const void *>(&FakeRelease));
    WriteJump(kLitRemove, reinterpret_cast<const void *>(&FakeRemove));
    WriteJump(kLitPool, reinterpret_cast<const void *>(&FakePool));
    CheckRegistrations();
    HandCases();
    TableCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
