// Offline test of games/zeus/reimpl/building/market_shortages (0x40d840, 0x40dae0, 0x40dc50, 0x40e210) and
// building/monument_goods (0x543c30), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the
// game's address range with fake callees (no game, no DLL). The test places its data at addresses it writes as
// literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments and answer with bits above al set, which must not be
// looked at but are left in eax where the original leaves them. Every entry of the three jump tables with its answer as
// a literal; hand-written cases on both sides of every signed comparison; random states against a second model: eax,
// all of the memory, the calls, only declared bytes written, every branch mark reached. Half of the random states have
// the building table at another place, its old place filled with rubbish. This checks our code against our reading of
// the original; that it is the same as the original is shown by the comparison with the exe's own code and in the
// game.
#include "games/zeus/reimpl/building/market_shortages.h"
#include "games/zeus/reimpl/building/monument_goods.h"
#include "games/zeus/reimpl/building/test_state_harness.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitEnd = kLitBuildings + 4000 * kLitSize;
constexpr u32 kPlace = 0x700000; // where the building table goes in the moved runs
constexpr u32 kLitGoods = 0x10dfda8;
constexpr u32 kLitHasFn = 0x40d820, kLitAgoraFn = 0x40bcf0, kLitScienceFn = 0x4200f0, kLitSanctFn = 0x5344a0;
constexpr u32 kLitModels = 0xfe5100;
// The caller's tables, on a page of the test's own.
constexpr u32 kPage = 0x650000, kList = kPage + 0x100, kOffers = kPage + 0x200, kSources = kPage + 0x300;

bool g_there = false;
u32 Bld(int n, u32 field)
{
    return (g_there ? kPlace : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
}
s32 Word(u32 a)
{
    return Rd<s16>(a);
}

const core::site::MovedRange kMoved[] = {{kLitBuildings, kLitEnd, kPlace - kLitBuildings}};
void MoveTable(bool there)
{
    if (there == g_there) {
        return;
    }
    const u32 size = kLitEnd - kLitBuildings;
    std::memcpy(Mem(there ? kPlace : kLitBuildings), Mem(there ? kLitBuildings : kPlace), size);
    std::memset(Mem(there ? kLitBuildings : kPlace), 0x01, size);
    g_there = there;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 1 : 0;
    core::site::g_movedLow = there ? kLitBuildings : 0;
    core::site::g_movedHigh = there ? kLitEnd : 0;
}
// What a registration declares, where the table is now.
std::vector<ri::Region> Now(const ri::Replaced &r, std::vector<ri::Region> more = {})
{
    for (int k = 0; k < r.impl.writeCount; ++k) {
        const ri::Region &w = r.impl.writes[k];
        more.push_back({core::site::Map(w.address), w.size, w.stride, w.count});
    }
    return more;
}

// --- the callees

u32 g_science = 0;

int __cdecl FakeHas(int v, int unused, const int *list)
{
    Record(kLitHasFn, 0, static_cast<u32>(v), static_cast<u32>(unused), Where(list));
    bool has = false;
    for (u32 i = 0; i < 5; ++i) {
        has = has || Rd<s32>(Where(list) + 4 * i) == v;
    }
    return static_cast<int>(AlIn(Hash(static_cast<u32>(v), 1), has ? 1 : 0));
}
int __cdecl FakeAgora(int type)
{
    Record(kLitAgoraFn, 0, static_cast<u32>(type));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(type), 2), type == 0x3f || type == 0x40));
}
int __cdecl FakeScience(int flag)
{
    Record(kLitScienceFn, 0, static_cast<u32>(flag));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(flag), 3), g_science));
}
int __thiscall FakeSanctuary(void *self, int type)
{
    Record(kLitSanctFn, Where(self), static_cast<u32>(type));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(type), 4), (type >= 0x54 && type <= 0x62) || type == 0x75));
}

// --- the models

s32 SlotOf(s32 good) // as the tables at 0x40da24 and 0x40da7c have it
{
    static const std::pair<s32, s32> kSlots[] = {{1, 5},  {2, 6},    {3, 4},    {4, 3},    {5, 2},  {6, 1},  {7, 0},
                                                 {8, 7},  {0xe, 10}, {0xf, 15}, {0x12, 11}, {0x14, 9}, {0x15, 8}, {0x16, 19}};
    for (const auto &[g, slot] : kSlots) {
        if (g == good) {
            return slot;
        }
    }
    return -1;
}
s32 Stock(int b, s32 slot)
{
    return Word(Bld(b, static_cast<u32>(0x56 + 2 * slot)));
}
void Clear()
{
    std::memset(Mem(kList), 0xff, 20);
}

int ModelFoods(int b)
{
    Clear();
    const s32 count = Rd<s32>(kLitGoods);
    std::vector<s32> slots;
    for (s32 i = 0; i < count; ++i) {
        const s32 good = Rd<s32>(kLitGoods + 4 + 4 * static_cast<u32>(i));
        if (good != 0) {
            Wr<s32>(kList + 4 * static_cast<u32>(slots.size()), SlotOf(good));
            slots.push_back(SlotOf(good));
            if (slots.size() == 5) {
                return 5;
            }
        }
    }
    for (const s32 slot : slots) {
        if (Rd<u32>(kOffers) != 0 && Stock(b, slot) < 600) {
            FakeHas(slot, b, static_cast<const int *>(Self(kList)));
        }
    }
    return count > 0 ? count : -1;
}

int ModelGoods(int b)
{
    Clear();
    u32 n = 0;
    const auto offered = [](s32 k) { return Rd<u32>(kOffers + 4 * static_cast<u32>(k)) != 0; };
    const auto add = [&n](s32 k) { Wr<s32>(kList + 4 * n++, k); };
    for (const s32 k : {8, 11, 10, 9}) {
        if (Stock(b, k) == 0 && offered(k)) {
            add(k);
        }
    }
    int eax = static_cast<int>(kOffers);
    for (const s32 k : {8, 11, 10, 9}) {
        eax = static_cast<int>(kOffers);
        if (offered(k) && Stock(b, k) < (k == 11 ? 400 : 200)) {
            eax = FakeHas(k, b, static_cast<const int *>(Self(kList)));
            if ((eax & 0xff) == 0) {
                add(k);
            }
        }
    }
    return eax;
}

s32 ArmamentSlot(int b)
{
    return (FakeAgora(Word(Bld(b, 0x10))) & 0xff) && (FakeScience(0) & 0xff) ? 19 : 15;
}

int ModelArmament(int b)
{
    Clear();
    const s32 slot = ArmamentSlot(b);
    const s32 stock = Stock(b, slot);
    if (Rd<u32>(kOffers + 4 * static_cast<u32>(slot)) == 0) {
        return b * 140 + slot;
    }
    if (stock == 0) {
        Wr<s32>(kList, slot);
    }
    if (stock >= 300) {
        return b * 140 + slot;
    }
    const int eax = FakeHas(slot, b, static_cast<const int *>(Self(kList)));
    Wr<s32>(kList, slot);
    return eax;
}

int ModelSource(int b)
{
    const u32 slot = static_cast<u32>(ArmamentSlot(b));
    if (Rd<u32>(kOffers + 4 * slot) == 0 || Stock(b, static_cast<s32>(slot)) >= 300) {
        return 0;
    }
    Wr<u8>(Bld(b, 0xae), static_cast<u8>(slot));
    return Rd<s32>(kSources + 4 * slot);
}

int ModelMonument(u32 self, int b, int good, int on, u32 eax)
{
    if (b == 0) {
        return static_cast<int>(eax);
    }
    const s32 type = Word(Bld(b, 0x10));
    const int is = FakeSanctuary(Self(self), type);
    if ((is & 0xff) == 0 && (type < 100 || type > 114)) {
        return is;
    }
    u32 bit = 0;
    switch (good) {
    case 9: bit = 1; break;
    case 11: bit = 2; break;
    case 16: bit = 8; break;
    case 17: bit = 16; break;
    case 19: bit = 4; break;
    default: return static_cast<int>(static_cast<u32>(good) - 9u);
    }
    const u32 at = Bld(b - Word(Bld(b, 0x12)), 0x64);
    if (on & 0xff) {
        Wr<u32>(at, Rd<u32>(at) | bit);
        return static_cast<int>(bit);
    }
    Wr<u32>(at, Rd<u32>(at) & ~bit);
    return static_cast<int>(~bit);
}

// --- one call each

enum { kFoods, kGoods, kArms, kSource, kMonument };

const int *Offers()
{
    return static_cast<const int *>(Self(kOffers));
}
int *List()
{
    return static_cast<int *>(Self(kList));
}
bool Foods(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFoods, [b] { return zr::MarketMissingFoods(b, Offers(), List()); },
                   [b](u32) { return ModelFoods(b); }, what, want, {{kList, 20}});
}
bool Goods(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kGoods, [b] { return zr::MarketMissingGoods(b, Offers(), List()); },
                   [b](u32) { return ModelGoods(b); }, what, want, {{kList, 20}});
}
bool Arms(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kArms, [b] { return zr::MarketMissingArmament(b, Offers(), List()); },
                   [b](u32) { return ModelArmament(b); }, what, want, {{kList, 20}});
}
bool Source(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kSource,
                   [b] { return zr::MarketArmamentSource(b, Offers(), static_cast<const int *>(Self(kSources))); },
                   [b](u32) { return ModelSource(b); }, what, want, Now(zr::kMarketArmamentSource));
}
bool Monument(int b, int good, int on, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kMonument, [=] { return zr::MonumentGoodsFlag(Self(kLitModels), b, good, on); },
                   [=](u32 eax) { return ModelMonument(kLitModels, b, good, on, eax); }, what, want,
                   Now(zr::kMonumentGoodsFlag));
}
bool ListIs(std::initializer_list<int> v)
{
    u32 at = kList;
    for (int x : v) {
        if (Rd<s32>(at) != x) {
            return false;
        }
        at += 4;
    }
    return true;
}

// --- the cases

void GoodsInPlay(std::initializer_list<int> v)
{
    Wr<s32>(kLitGoods, static_cast<s32>(v.size()));
    u32 at = kLitGoods + 4;
    for (int x : v) {
        Wr<s32>(at, x);
        at += 4;
    }
}

void Hand()
{
    const int b = 7;
    std::memset(Mem(Bld(b, 0)), 0, kLitSize);
    std::memset(Mem(kPage), 0, 0x1000);
    u32 want = 0xffffffff;
    GoodsInPlay({});
    Foods(b, "no goods in play", &want);
    Check(ListIs({-1, -1, -1, -1, -1}), "the list holds nothing");
    Wr<s32>(kLitGoods, -3);
    Foods(b, "a number of goods below 0", &want);
    want = 3;
    GoodsInPlay({4, 0, 2});
    Foods(b, "two goods and an empty entry", &want);
    Check(ListIs({3, 6, -1, -1, -1}), "slots 3 and 6");
    want = 5;
    GoodsInPlay({1, 2, 3, 4, 5, 6, 7, 8});
    Foods(b, "eight goods, room for five", &want);
    Check(ListIs({5, 6, 4, 3, 2}), "the first five");
    Wr<u32>(kOffers, 1);
    want = 1;
    // Slot 3 is the word at +0x5c.
    for (const auto &[stock, calls] : {std::pair<int, std::size_t>{599, 1}, {600, 0}, {-1, 1}, {0x7fff, 0}}) {
        GoodsInPlay({4});
        Wr<s16>(Bld(b, 0x5c), static_cast<s16>(stock));
        Foods(b, "one good and its stock against 600", &want);
        Check(g_made.size() == calls, "looked for in the list only below 600");
    }
    // Every entry of the two tables, and past them.
    static const int kSlots[0x18] = {-1, 5, 6, 4, 3, 2, 1, 0, 7, -1, -1, -1, -1, -1, 10, 15, -1, -1, 11, -1, 9, 8, 19, -1};
    bool all = true;
    for (int good = 1; good < 0x18; ++good) {
        std::memset(Mem(Bld(b, 0x50)), 0, 0x40);
        GoodsInPlay({good});
        all = Foods(b) && all;
        all = all && ListIs({kSlots[good], -1, -1, -1, -1}) && g_made.size() == 1 &&
              g_made[0].args[0] == static_cast<u32>(kSlots[good]);
    }
    Check(all, "every entry of the two tables of slots, in both passes");

    std::memset(Mem(Bld(b, 0)), 0, kLitSize);
    std::memset(Mem(kPage), 0, 0x1000);
    want = kOffers;
    Goods(b, "nothing on offer", &want);
    Check(ListIs({-1, -1, -1, -1, -1}), "the list holds nothing");
    for (u32 k : {8u, 9u, 10u, 11u}) {
        Wr<u32>(kOffers + 4 * k, 5);
    }
    Goods(b, "all four on offer, none in stock");
    Check(ListIs({8, 11, 10, 9, -1}), "8, 11, 10, 9");
    Wr<s16>(Bld(b, 0x66), 199);
    Wr<s16>(Bld(b, 0x6c), 399);
    Wr<s16>(Bld(b, 0x6a), -5);
    Wr<s16>(Bld(b, 0x68), 0);
    Goods(b, "9 none, the others just too few");
    Check(ListIs({9, 8, 11, 10, -1}), "9, 8, 11, 10");
    Wr<s16>(Bld(b, 0x66), 200);
    Wr<s16>(Bld(b, 0x6c), 400);
    Wr<s16>(Bld(b, 0x6a), 200);
    Wr<s16>(Bld(b, 0x68), 200);
    Goods(b, "all just enough", &want);
    Check(ListIs({-1, -1, -1, -1, -1}), "the list holds nothing");

    std::memset(Mem(Bld(b, 0)), 0, kLitSize);
    std::memset(Mem(kPage), 0, 0x1000);
    Wr<u32>(kSources + 4 * 15, 0x1234);
    Wr<u32>(kSources + 4 * 19, 0x4321);
    want = 7 * 140 + 15;
    Arms(b, "no agora, no armament on offer", &want);
    want = 0;
    Source(b, "no agora, no armament on offer: no source", &want);
    Wr<u32>(kOffers + 4 * 15, 1);
    want = 0x1234;
    for (const auto &[stock, few] : {std::pair<int, bool>{0, true}, {299, true}, {300, false}, {-7, true}}) {
        Wr<s16>(Bld(b, 0x74), static_cast<s16>(stock));
        Arms(b, "armament on offer, its stock against 300");
        Check(ListIs({few ? 15 : -1, -1, -1, -1, -1}), "slot 15 only below 300");
        Wr<u32>(Bld(b, 0xac), 0xa1a2a3a4);
        want = few ? 0x1234 : 0;
        Source(b, "its source", &want);
        Check(Rd<u32>(Bld(b, 0xac)) == (few ? 0xa10fa3a4 : 0xa1a2a3a4), "one byte written, or none");
    }
    Wr<s16>(Bld(b, 0x10), 0x40);
    g_science = 0x80;
    want = 7 * 140 + 19;
    Arms(b, "an agora with the other armament, not on offer", &want);
    Wr<u32>(kOffers + 4 * 19, 1);
    want = 0x4321;
    Source(b, "an agora with the other armament", &want);
    Check(Rd<u8>(Bld(b, 0xae)) == 19, "slot 19 kept");
    want = 0x4321;
    Wr<s16>(Bld(0, 0x10), 0x3f);
    Wr<s16>(Bld(0, 0x7c), 0);
    Source(0, "record 0 is written too", &want);
    Check(Rd<u8>(Bld(0, 0xae)) == 19, "slot 19 kept in record 0");

    // The monument: number 20, its first part 17.
    Wr<s16>(Bld(20, 0x10), 0x54);
    Wr<s16>(Bld(20, 0x12), 3);
    struct Bit {
        int good;
        u32 bit;
    };
    for (const Bit &c : {Bit{9, 1}, Bit{11, 2}, Bit{16, 8}, Bit{17, 0x10}, Bit{19, 4}}) {
        Wr<u32>(Bld(17, 0x64), 0);
        want = c.bit;
        Monument(20, c.good, 0x101, "a good set", &want);
        Check(Rd<u32>(Bld(17, 0x64)) == c.bit, "its bit in the first part");
        Wr<u32>(Bld(17, 0x64), 0xffffffff);
        want = ~c.bit;
        Monument(20, c.good, 0x100, "a good cleared: only the low byte counts", &want);
        Check(Rd<u32>(Bld(17, 0x64)) == ~c.bit, "only its bit cleared");
    }
    for (int good : {-1, 0, 8, 10, 12, 13, 14, 15, 18, 20, 0x109}) {
        want = static_cast<u32>(good) - 9u;
        Monument(20, good, 1, "a good without a bit", &want);
    }
    for (const auto &[type, is] : {std::pair<int, bool>{0x53, false}, {0x54, true}, {0x62, true}, {0x63, false},
                                   {0x64, true}, {0x72, true}, {0x73, false}, {0x75, true}, {0x76, false}, {-4, false}}) {
        Wr<s16>(Bld(20, 0x10), static_cast<s16>(type));
        Wr<u32>(Bld(17, 0x64), 0);
        Monument(20, 9, 1, "a type");
        Check((Rd<u32>(Bld(17, 0x64)) == 1) == is, "a monument's types only");
    }
}

s16 AStock()
{
    return static_cast<s16>(Pick({0, 0, 1, -1, 199, 200, 299, 300, 399, 400, 599, 600, 0x7fff, -0x8000, Rnd(-100, 900)}));
}

void Random()
{
    g_parts = {{0x650000, 0x651000},
               {kPlace, kPlace + 0x112000},
               {0x92e000, 0xa40000},
               {0x10df000, 0x10e0000}};
    for (int round = 0; round < 600; ++round) {
        MoveTable(round / 50 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_science = static_cast<u32>(Pick({0, 0, 1, 0x80}));
        const int b = Pick({0, 1, 25, 3999, Rnd(0, 60)});
        Fill(Bld(b, 0), kLitSize);
        for (u32 f = 0x54; f <= 0x7c; f += 2) {
            Wr<s16>(Bld(b, f), AStock());
        }
        Wr<s16>(Bld(b, 0x10), static_cast<s16>(Pick({0x3f, 0x40, 0x3e, Rnd(-9, 300)})));
        for (u32 i = 0; i < 32; ++i) {
            Wr<u32>(kOffers + 4 * i, OneIn(3) ? 0 : static_cast<u32>(g_rng()) | 0x100u);
            Wr<u32>(kSources + 4 * i, static_cast<u32>(g_rng()));
        }
        Fill(kList, 20);
        Wr<s32>(kLitGoods, Pick({0, -1, 1, 2, 4, 5, 8, Rnd(1, 12)}));
        for (u32 i = 1; i <= 12; ++i) {
            Wr<s32>(kLitGoods + 4 * i, Pick({0, 0, Rnd(1, 8), Rnd(1, 0x18), Rnd(1, 0x18), static_cast<int>(g_rng())}));
        }
        Foods(b);
        Goods(b);
        Arms(b);
        Source(b);
        Wr<s16>(Bld(b, 0x10), static_cast<s16>(Pick({0x54, 0x62, 0x63, 0x64, 0x72, 0x73, 0x75, -1, Rnd(0x50, 0x78)})));
        Wr<s16>(Bld(b, 0x12), static_cast<s16>(b > 3900 ? Rnd(0, 9) : Rnd(b - 90, b)));
        Monument(b, Pick({9, 11, 16, 17, 19, Rnd(0, 25)}), Pick({0, 1, 0x100, 0x80, 0x7f00}));
    }
    MoveTable(false);
}

} // namespace

int main()
{
    Begin(5);
    WriteJump(kLitHasFn, reinterpret_cast<const void *>(&FakeHas));
    WriteJump(kLitAgoraFn, reinterpret_cast<const void *>(&FakeAgora));
    WriteJump(kLitScienceFn, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kLitSanctFn, reinterpret_cast<const void *>(&FakeSanctuary));
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    g_functions = {
        {&zr::kMarketMissingFoods, "market_foods", 0x40d840, {0x83, 0xec, 0x08, 0x53, 0x55, 0x56, 0x8b, 0x74}, C, 3, 53,
         {}, {{kOurs, kLitHasFn}}},
        {&zr::kMarketMissingGoods, "market_goods", 0x40dae0, {0x53, 0x55, 0x56, 0x57, 0x8b, 0x7c, 0x24, 0x1c}, C, 3, 44,
         {}, {{kOurs, kLitHasFn}}},
        {&zr::kMarketMissingArmament, "market_arms", 0x40dc50, {0x53, 0x8b, 0x5c, 0x24, 0x10, 0x8b, 0xcb, 0x83}, C, 3,
         14, {}, {{kOurs, kLitAgoraFn}, {kTwice, kLitScienceFn}, {kOurs, kLitHasFn}}},
        {&zr::kMarketArmamentSource, "market_arms_src", 0x40e210, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04}, C,
         3, 10, {{0x92e706, 1, 0x118, 4000}}, {{kOurs, kLitAgoraFn}, {kTwice, kLitScienceFn}}},
        {&zr::kMonumentGoodsFlag, "monument_goods", 0x543c30, {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x85},
         ri::Conv::kThiscall, 3, 18, {{0x92e6bc, 4, 0x118, 4000}}, {{kTwice, kLitSanctFn}}}};
    CheckRegistrations();
    Hand();
    Random();
    return Finish();
}
