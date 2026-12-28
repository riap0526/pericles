// Offline test of games/zeus/reimpl/figure/vendor_takes (0x4ce1d0, 0x4ce590, 0x4ce5e0, 0x4ce850, 0x4cf950, 0x4cfac0,
// 0x4cfc20), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with
// fake callees (no game, no DLL). The test places its data at addresses it writes as literals, not the
// implementation's constants.
//
// Hand-written cases with literals; every entry of the four tables of goods and one past each end; random states
// against a second model: eax, all of the copy's memory, the callees' calls in order, only declared bytes written,
// every branch mark reached; some of the states also with the tables at another place (test_moved_tables.h). The fakes
// that count loads and make carriers change what the vendor has, so that a value kept instead of read again shows, or
// one read too late.
#include "games/zeus/reimpl/figure/test_moved_tables.h"
#include "games/zeus/reimpl/figure/vendor_takes.h"

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitChain = 0x4ce740, kLitCounters = 0x4ce760, kLitArmLoads = 0x4ceb40, kLitStorage = 0x4cec80;
constexpr u32 kLitFoodStorage = 0x4ced40, kLitGranary = 0x4ceeb0;
constexpr u32 kLitMakeArms = 0x4ce630, kLitMakeGoods = 0x4cf020, kLitMakeArmament = 0x4cf300, kLitMakeFood = 0x4cf570;
constexpr u32 kLitTakeFood = 0x4cf950, kLitTakeGoods = 0x4cfac0, kLitTakeArmament = 0x4cfc20;
constexpr u32 kLitTurn = 0xef57ec, kLitStill = 0xfe94e0; // a dword; a dword a good from the good 0 on
constexpr u32 kElsewhere = 0xef5900;                     // a dword outside the tables, for the amount's address

enum Fn { kFoodSlot, kGoodsSlot, kArmamentSlot, kArms, kFood, kGoods, kArmament };

// What the fakes answer and whom they change: set before a call, the same for ours and for the model.
int g_loads = 0;
u32 g_vendor = 1;

int Six(u32 who, int a, int b, int c, int d, int e, int f)
{
    Record(who, 0, static_cast<u32>(a), static_cast<u32>(b), static_cast<u32>(c), static_cast<u32>(d));
    Record(who, 1, static_cast<u32>(e), static_cast<u32>(f));
    return static_cast<int>(Hash(who, static_cast<u32>(e)));
}
void Change(u32 how)
{
    for (u32 k = 0; k < 5; ++k) {
        FigureNow<u32>(g_vendor, 0xc4 + 4 * k) = FigureNow<u32>(g_vendor, 0xc4 + 4 * k) + Hash(how, k) % 1000;
    }
    Now<u32>(kElsewhere, 0) = Now<u32>(kElsewhere, 0) + Hash(how, 9) % 1000;
}
template <u32 Who> int __cdecl FakeLoads(int a, int b, int c, int d, int e, int f)
{
    Six(Who, a, b, c, d, e, f);
    Change(1);
    return g_loads;
}
template <u32 Who> int __cdecl FakeMake(int a, int b, int c, int d, int e, int f)
{
    Six(Who, a, b, c, d, e, f);
    Change(2);
    return 1;
}
template <u32 Who> int __cdecl FakeTake(int a, int b, int c, int d, int e, int f) { return Six(Who, a, b, c, d, e, f); }
// The amount's address counted from the figures' table, which may be at another place.
int __cdecl FakeTakeFood(int a, int b, int c, int d, int amountAt, int f)
{
    const u32 offset = static_cast<u32>(amountAt) - core::site::Map(kLitFigures);
    return Six(kLitTakeFood, a, b, c, d, static_cast<int>(offset), f);
}
int __cdecl FakeChain(int figure)
{
    Record(kLitChain, 0, static_cast<u32>(figure));
    return static_cast<int>(Hash(static_cast<u32>(figure), 7));
}

// The good of the stock slots 0 .. 0x13, from the tables' targets; any other slot has -1.
constexpr int kGoodOf[] = {7, 6, 5, 4, 3, 1, 2, 8, 0x15, 0x14, 0xe, 0x12, -1, -1, -1, 0xf, -1, -1, -1, 0x16};
int GoodOf(int slot) { return slot >= 0 && slot <= 0x13 ? kGoodOf[slot] : -1; }

// --- the model

// amountAt: 0 for the vendor's own first amount, else the address itself.
struct Args {
    int vendor, home, source, slot, amount;
    u32 amountAt;
    int which;
};

int ModelTake(Fn f, const Args &a, int slot, int amount, u32 at)
{
    const int good = GoodOf(slot);
    if (Rd<u32>(kLitStill + static_cast<u32>(good) * 4u) != 0) {
        return 0;
    }
    int loads = 0;
    switch (f) {
    case kArms: loads = FakeLoads<kLitCounters>(good, a.vendor, a.home, a.source, amount, slot); break;
    case kGoods: loads = FakeLoads<kLitStorage>(good, a.vendor, a.home, a.source, amount, slot); break;
    case kArmament: loads = FakeLoads<kLitArmLoads>(good, a.vendor, a.home, a.source, amount, slot); break;
    default:
        loads = Rd<u16>(Building(static_cast<u32>(a.source), 0x10)) == 0x39
                    ? FakeLoads<kLitGranary>(a.vendor, good, a.home, a.source, amount, slot)
                    : FakeLoads<kLitFoodStorage>(a.vendor, good, a.home, a.source, amount, slot);
        break;
    }
    if (loads < 1) {
        return 0;
    }
    const int before = FakeChain(a.vendor);
    switch (f) {
    case kArms: FakeMake<kLitMakeArms>(good, loads, a.vendor, a.home, a.source, before); break;
    case kGoods: FakeMake<kLitMakeGoods>(good, loads, a.vendor, a.home, a.source, before); break;
    case kArmament: FakeMake<kLitMakeArmament>(good, loads, a.vendor, a.home, a.source, before); break;
    default: FakeMake<kLitMakeFood>(good, loads, a.vendor, a.home, a.source, before); break;
    }
    Wr<u32>(at, Rd<u32>(at) + static_cast<u32>(loads) * 100u);
    return 1;
}

int Model(Fn f, const Args &a)
{
    const u32 vendor = static_cast<u32>(a.vendor), k = static_cast<u32>(a.which) * 4u;
    const u32 turn = Rd<u32>(kLitTurn);
    switch (f) {
    case kFoodSlot:
        if (Rd<s32>(Figure(vendor, 0xc4)) > 799) {
            return a.vendor;
        }
        return FakeTakeFood(a.vendor, a.home, a.source, Rd<s32>(Figure(vendor, 0x9c + k)),
                            static_cast<int>(Figure(vendor, 0xc4)), a.which);
    case kGoodsSlot:
        return FakeTake<kLitTakeGoods>(a.vendor, a.home, a.source, Rd<s32>(Figure(turn, 0x9c + k)),
                                       Rd<s32>(Figure(turn, 0xc4 + k)), a.which);
    case kArmamentSlot:
        return FakeTake<kLitTakeArmament>(a.vendor, a.home, a.source, Rd<s32>(Figure(turn, 0x9c + k)),
                                          Rd<s32>(Figure(turn, 0xc4 + k)), a.which);
    case kArms:
        return ModelTake(f, a, Rd<s32>(Figure(vendor, 0x9c + k)), Rd<s32>(Figure(vendor, 0xc4 + k)),
                         Figure(vendor, 0xc4 + k));
    case kFood: {
        const u32 at = a.amountAt ? a.amountAt : Figure(vendor, 0xc4);
        return ModelTake(f, a, a.slot, Rd<s32>(at), at);
    }
    default: return ModelTake(f, a, a.slot, a.amount, Figure(vendor, 0xc4 + k));
    }
}

int Ours(Fn f, const Args &a)
{
    switch (f) {
    case kFoodSlot: return zr::VendorTakeFoodSlot(a.vendor, a.home, a.source, a.which);
    case kGoodsSlot: return zr::VendorTakeGoodsSlot(a.vendor, a.home, a.source, a.which);
    case kArmamentSlot: return zr::VendorTakeArmamentSlot(a.vendor, a.home, a.source, a.which);
    case kArms: return zr::VendorTakeArms(a.vendor, a.home, a.source, a.which);
    case kFood: { // a pointer into the table where it is now, as its caller makes it
        const u32 own = core::site::Map(kLitFigures) + static_cast<u32>(a.vendor) * kLitFigureSize + 0xc4;
        return zr::VendorTakeFood(a.vendor, a.home, a.source, a.slot, static_cast<int>(a.amountAt ? a.amountAt : own),
                                  a.which);
    }
    case kGoods: return zr::VendorTakeGoods(a.vendor, a.home, a.source, a.slot, a.amount, a.which);
    default: return zr::VendorTakeArmament(a.vendor, a.home, a.source, a.slot, a.amount, a.which);
    }
}

void Case(Fn f, const Args &a, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    g_vendor = static_cast<u32>(a.vendor);
    const std::function<int()> ours = [f, a] { return Ours(f, a); };
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, [f, a](u32) { return Model(f, a); }, what,
            want);
}

// --- the states

// The numbers the random cases use lie in the parts compared (main).
int AnyFigure() { return OneIn(4) ? Rnd(1990, 1999) : Rnd(1, 60); }
int AnyBuilding() { return OneIn(4) ? Rnd(3990, 3999) : Rnd(1, 40); }
int AnySlot() { return OneIn(12) ? static_cast<int>(g_rng()) : Rnd(-2, 0x15); }

void Slots(u32 figure)
{
    for (u32 k = 0; k < 5; ++k) {
        Wr<s32>(Figure(figure, 0x9c + 4 * k), AnySlot());
        Wr<s32>(Figure(figure, 0xc4 + 4 * k),
                Pick({0, 100, 799, 800, 801, -1, Rnd(0, 1200), static_cast<int>(g_rng())}));
    }
}

void RandomState(const Args &a)
{
    g_salt = static_cast<u32>(g_rng());
    g_loads = Pick({0, -1, 1, 2, 3, 4, 8, static_cast<int>(g_rng())});
    Slots(static_cast<u32>(a.vendor));
    const int turn = OneIn(2) ? a.vendor : AnyFigure();
    if (turn != a.vendor) {
        Slots(static_cast<u32>(turn));
    }
    Wr<s32>(kLitTurn, turn);
    Wr<u32>(kElsewhere, static_cast<u32>(g_rng()));
    Wr<u16>(Building(static_cast<u32>(a.source), 0x10), static_cast<u16>(Pick({0x39, 0x39, 0x3a, 0x38, 0x139})));
    for (u32 good = 0; good < 0x18; ++good) { // from the good -1 on
        Wr<u32>(kLitStill - 4 + good * 4, static_cast<u32>(Pick({0, 0, 0, 1, 0x100, -1})));
    }
}

void RandomCases()
{
    for (int e = 0; e < 4200; ++e) {
        const Fn f = static_cast<Fn>(e % 7);
        const Args a{AnyFigure(), AnyBuilding(), AnyBuilding(), AnySlot(), static_cast<int>(g_rng()),
                     OneIn(3) ? kElsewhere : 0,
                     f == kFood ? static_cast<int>(g_rng()) : Rnd(0, 4)}; // 0x4cf950 does not read its last one
        RandomState(a);
        Case(f, a, nullptr, nullptr, e % 210 < 7);
    }
}

// Every entry of the tables, and past both ends of them: the good the loads are counted of, and its own dword.
void TableCases()
{
    for (const Fn f : {kArms, kFood, kGoods, kArmament}) {
        bool right = true;
        for (int slot = -2; slot <= 0x16; ++slot) {
            const Args a{7, 9, 11, slot, 0, 0, 2};
            RandomState(a);
            g_loads = 1;
            Wr<s32>(Figure(7, 0x9c + 8), slot);
            for (u32 good = 0; good < 0x18; ++good) {
                Wr<u32>(kLitStill - 4 + good * 4, static_cast<int>(good) - 1 == GoodOf(slot) ? 0 : 1);
            }
            Case(f, a);
            const std::size_t at = f == kFood ? 1 : 0; // the first argument, for the food the second
            right = right && g_made.size() == 5 && g_made[0].args[at] == static_cast<u32>(GoodOf(slot)) &&
                    g_made[3].args[0] == static_cast<u32>(GoodOf(slot));
            Wr<u32>(kLitStill + static_cast<u32>(GoodOf(slot)) * 4u, 1);
            Case(f, a);
            right = right && g_made.empty();
        }
        Check(right, "every stock slot's good, -1 for the slots 0x14 and -1 and the ones without; none while it stays");
    }
}

// The figure 7 (its slot 2 for the food 7), the figure 8 whose turn it is, the storage 11; nothing stands still.
void Hand(int loads)
{
    g_salt = 0;
    g_loads = loads;
    std::memset(Mem(kLitStill - 4), 0, 0x18 * 4);
    for (u32 k = 0; k < 5; ++k) {
        Wr<s32>(Figure(7, 0x9c + 4 * k), 10 + static_cast<int>(k));
        Wr<s32>(Figure(7, 0xc4 + 4 * k), 100 * static_cast<int>(k + 1));
        Wr<s32>(Figure(8, 0x9c + 4 * k), 5 + static_cast<int>(k));
        Wr<s32>(Figure(8, 0xc4 + 4 * k), 60 + static_cast<int>(k));
    }
    Wr<u32>(kLitTurn, 8);
    Wr<u16>(Building(11, 0x10), 0x3a);
}
bool CallIs(std::size_t k, u32 who, u32 self, u32 a, u32 b, u32 c, u32 d)
{
    return k < g_made.size() && g_made[k] == Made{who, self, {a, b, c, d}};
}
// What the fakes add to the vendor's k-th amount in a call that makes carriers.
u32 Changed(u32 k) { return Hash(1, k) % 1000 + Hash(2, k) % 1000; }

void HandCases()
{
    const u32 zero = 0, one = 1, seven = 7;
    const Args slot2{7, 9, 11, 0, 0, 0, 2};
    Hand(1);
    Case(kFoodSlot, slot2, "vendor_food_slot: it has 100");
    Check(CallIs(0, kLitTakeFood, 0, 7, 9, 11, 12) && CallIs(1, kLitTakeFood, 1, 7 * 0x184 + 0xc4, 2, 0, 0),
          "vendor_food_slot: the third stock slot, the address of the first amount");
    Wr<s32>(Figure(7, 0xc4), 799);
    Case(kFoodSlot, slot2, "vendor_food_slot: it has 799");
    Check(g_made.size() == 2, "vendor_food_slot: 799 is not enough");
    Wr<s32>(Figure(7, 0xc4), 800);
    Case(kFoodSlot, slot2, "vendor_food_slot: it has 800", &seven);
    Check(g_made.empty(), "vendor_food_slot: nothing is taken, the answer is the vendor");
    Case(kGoodsSlot, slot2, "vendor_goods_slot: the figure 8 has the turn");
    Check(CallIs(0, kLitTakeGoods, 0, 7, 9, 11, 7) && CallIs(1, kLitTakeGoods, 1, 62, 2, 0, 0),
          "vendor_goods_slot: the vendor 7 with the stock slot and the amount of 8");
    Case(kArmamentSlot, slot2, "vendor_arm_slot: the figure 8 has the turn");
    Check(CallIs(0, kLitTakeArmament, 0, 7, 9, 11, 7) && CallIs(1, kLitTakeArmament, 1, 62, 2, 0, 0),
          "vendor_arm_slot: the same");

    Hand(3);
    Wr<s32>(Figure(7, 0x9c + 8), 0x13);
    Case(kArms, slot2, "vendor_arms_take: three loads", &one);
    const u32 before = static_cast<u32>(FakeChain(7));
    Check(CallIs(0, kLitCounters, 0, 0x16, 7, 9, 11) && CallIs(1, kLitCounters, 1, 300, 0x13, 0, 0) &&
              CallIs(2, kLitChain, 0, 7, 0, 0, 0) && CallIs(3, kLitMakeArms, 0, 0x16, 3, 7, 9) &&
              CallIs(4, kLitMakeArms, 1, 11, before, 0, 0),
          "vendor_arms_take: the good 0x16, 300 before; then the carriers");
    Check(Rd<u32>(Figure(7, 0xc4 + 8)) == 600 + Changed(2) && Rd<u32>(Figure(7, 0xc4)) == 100 + Changed(0),
          "vendor_arms_take: 300 added to the third amount as it is after the carriers were made");
    Hand(0);
    Case(kArms, slot2, "vendor_arms_take: no load", &zero);
    Check(g_made.size() == 2, "vendor_arms_take: no carrier");

    Hand(8);
    Case(kFood, {7, 9, 11, 0, 0, 0, 2}, "vendor_food_take: eight loads out of a storage", &one);
    Check(CallIs(0, kLitFoodStorage, 0, 7, 7, 9, 11) && CallIs(1, kLitFoodStorage, 1, 100, 0, 0, 0) &&
              CallIs(3, kLitMakeFood, 0, 7, 8, 7, 9),
          "vendor_food_take: 0x4ced40, the vendor before the good; the makers the good first");
    Check(Rd<u32>(Figure(7, 0xc4)) == 900 + Changed(0) && Rd<u32>(Figure(7, 0xc4 + 8)) == 300 + Changed(2),
          "vendor_food_take: 800 added where the address points, not at the slot");
    Hand(1);
    Wr<u16>(Building(11, 0x10), 0x39);
    Wr<u32>(kElsewhere, 40);
    Case(kFood, {7, 9, 11, 5, 0, kElsewhere, 2}, "vendor_food_take: one load out of a granary", &one);
    Check(CallIs(0, kLitGranary, 0, 7, 1, 9, 11) && CallIs(1, kLitGranary, 1, 40, 5, 0, 0) &&
              Rd<u32>(kElsewhere) == 140 + Changed(9),
          "vendor_food_take: 0x4ceeb0, with the amount at the address given");

    Hand(4);
    Case(kGoods, {7, 9, 11, 9, 55, 0, 4}, "vendor_goods_take: four loads", &one);
    Check(CallIs(0, kLitStorage, 0, 0x14, 7, 9, 11) && CallIs(1, kLitStorage, 1, 55, 9, 0, 0) &&
              CallIs(3, kLitMakeGoods, 0, 0x14, 4, 7, 9) && Rd<u32>(Figure(7, 0xc4 + 16)) == 900 + Changed(4),
          "vendor_goods_take: the amount given is only counted with; 400 added to what the vendor has");
    Hand(4);
    Wr<u32>(kLitStill + 0x14 * 4, 1);
    Case(kGoods, {7, 9, 11, 9, 55, 0, 4}, "vendor_goods_take: the good stands still", &zero);
    Check(g_made.empty(), "vendor_goods_take: nothing is asked");

    Hand(2);
    Case(kArmament, {7, 9, 11, 0xf, 55, 0, 1}, "vendor_arm_take: two loads", &one);
    Check(CallIs(0, kLitArmLoads, 0, 0xf, 7, 9, 11) && CallIs(1, kLitArmLoads, 1, 55, 0xf, 0, 0) &&
              CallIs(3, kLitMakeArmament, 0, 0xf, 2, 7, 9) && Rd<u32>(Figure(7, 0xc4 + 4)) == 400 + Changed(1),
          "vendor_arm_take: 200 added to the second amount");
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
    const std::vector<ri::Region> arms =
        with({{kLitBuildings + 0x74, 2, 0x118, 4000}, {kLitBuildings + 0xdc, 2, 0x118, 4000}});
    const std::vector<ri::Region> goods = with({{kLitBuildings + 0x12, 2, 0x118, 4000},
                                                {kLitBuildings + 0x3c, 2, 0x118, 4000},
                                                {0xfe9844, 144},
                                                {0xfeb2ac, 288},
                                                {0xd4cfc8, 207936}});
    const std::vector<ri::Region> armament =
        with({{kLitBuildings + 0x56, 12, 0x118, 4000}, {kLitBuildings + 0xa8, 1, 0x118, 4000}});
    const std::vector<ri::Region> food = with({{kLitBuildings, 1120000},
                                               {0xfeb088, 0x400},
                                               {0xfe9844, 144},
                                               {0xfeb2ac, 288},
                                               {0xd4cfc8, 207936},
                                               {0x91ea0c, 4}});
    g_functions = {
        {&zr::kVendorTakeFoodSlot,
         "vendor_food_slot",
         0x4ce1d0,
         {0x8b, 0x44, 0x24, 0x04, 0x8d, 0x0c, 0x40, 0xc1},
         C,
         4,
         2,
         food,
         {{O, kLitTakeFood}}},
        {&zr::kVendorTakeGoodsSlot,
         "vendor_goods_slot",
         0x4ce590,
         {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8b, 0x4c, 0x24},
         C,
         4,
         0,
         goods,
         {{O, kLitTakeGoods}}},
        {&zr::kVendorTakeArmamentSlot,
         "vendor_arm_slot",
         0x4ce5e0,
         {0xa1, 0xec, 0x57, 0xef, 0x00, 0x8b, 0x4c, 0x24},
         C,
         4,
         0,
         armament,
         {{O, kLitTakeArmament}}},
        {&zr::kVendorTakeArms,
         "vendor_arms_take",
         0x4ce850,
         {0x8b, 0x4c, 0x24, 0x10, 0x53, 0x55, 0x8b, 0x6c},
         C,
         4,
         21,
         arms,
         {{O, kLitCounters}, {W, kLitChain}, {O, kLitMakeArms}}},
        {&zr::kVendorTakeFood,
         "vendor_food_take",
         kLitTakeFood,
         {0x8b, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x83},
         C,
         6,
         23,
         food,
         {{W, kLitFoodStorage}, {O, kLitGranary}, {W, kLitChain}, {O, kLitMakeFood}}},
        {&zr::kVendorTakeGoods,
         "vendor_goods_take",
         kLitTakeGoods,
         {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x83},
         C,
         6,
         21,
         goods,
         {{O, kLitStorage}, {W, kLitChain}, {O, kLitMakeGoods}}},
        {&zr::kVendorTakeArmament,
         "vendor_arm_take",
         kLitTakeArmament,
         {0x8b, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x83},
         C,
         6,
         21,
         armament,
         {{W, kLitArmLoads}, {W, kLitChain}, {O, kLitMakeArmament}}},
    };
    Begin(g_functions.size());
    // The figures 0 .. 60 and 1990 .. 1999, the buildings 0 .. 40 and 3990 .. 3999, the turn, the goods that stay.
    g_parts = {{0x92e000, 0x932000}, {0xa3f000, 0xa40000}, {0xdbd000, 0xdc4000},
               {0xe79000, 0xe7b000}, {0xef5000, 0xef6000}, {0xfe9000, 0xfea000}};
    const std::pair<u32, const void *> fakes[] = {
        {kLitChain, reinterpret_cast<const void *>(&FakeChain)},
        {kLitCounters, reinterpret_cast<const void *>(&FakeLoads<kLitCounters>)},
        {kLitArmLoads, reinterpret_cast<const void *>(&FakeLoads<kLitArmLoads>)},
        {kLitStorage, reinterpret_cast<const void *>(&FakeLoads<kLitStorage>)},
        {kLitFoodStorage, reinterpret_cast<const void *>(&FakeLoads<kLitFoodStorage>)},
        {kLitGranary, reinterpret_cast<const void *>(&FakeLoads<kLitGranary>)},
        {kLitMakeArms, reinterpret_cast<const void *>(&FakeMake<kLitMakeArms>)},
        {kLitMakeGoods, reinterpret_cast<const void *>(&FakeMake<kLitMakeGoods>)},
        {kLitMakeArmament, reinterpret_cast<const void *>(&FakeMake<kLitMakeArmament>)},
        {kLitMakeFood, reinterpret_cast<const void *>(&FakeMake<kLitMakeFood>)},
        {kLitTakeFood, reinterpret_cast<const void *>(&FakeTakeFood)},
        {kLitTakeGoods, reinterpret_cast<const void *>(&FakeTake<kLitTakeGoods>)},
        {kLitTakeArmament, reinterpret_cast<const void *>(&FakeTake<kLitTakeArmament>)},
    };
    for (const auto &[at, fake] : fakes) {
        WriteJump(at, fake);
    }
    CheckRegistrations();
    HandCases();
    TableCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
