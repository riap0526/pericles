// Offline test of games/zeus/reimpl/city/soldiers_count (0x567910, with its jump table 0x567c44 and byte table
// 0x567c54), against what the disassembly of Zeus.exe 2.1.4.0 says it does, on a copy of the game's address range with
// fake callees (no game, no DLL). The test places its data at addresses it writes as literals, not the implementation's
// constants.
//
// The callees are fakes: the list of houses is filled over rubbish; a level's value depends on the level, the column
// and how many were asked for before it, and is recorded with the city's six numbers and the place in the list as they
// are at that moment; the palace's road answers with any bit of eax. In half of the random cases a fake also changes
// what is read again after it (the house's fields, the list's length, the place in it). Hand-written cases with
// literals: every entry of the jump table and the types beside it, and the oddities of the original (a part left over
// counts as one, below 0 too; the times without a palace are never set back). Random cities against a second model:
// eax, all of the memory, the calls, only declared bytes written, every branch mark reached. Half of the random cases
// have the building table and the list of houses at another place, their old places filled with rubbish; some have the
// city object at another address than the game's one.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/city/soldiers_count.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitCount = 4000;
constexpr u32 kLitEnd = kLitBuildings + kLitCount * kLitSize;
constexpr u32 kLitList = 0x91f5b8, kLitListEnd = kLitList + 2 * kLitCount;
constexpr u32 kPlace = 0x700000, kListPlace = 0x820000; // where they go in the moved cases
constexpr u32 kLitHouses = 0x91ec7c, kLitNext = 0x91ec80, kLitCity = 0xfe6a58, kOtherCity = 0x660000;
constexpr u32 kLitRoadY = 0xf13940, kLitRoadX = 0xf13944, kLitNote = 0xfe463c;
constexpr u32 kFillFn = 0x486050, kValueFn = 0x433d80, kRoadFn = 0x4a3d40;
constexpr u32 kMen = 0x49cc, kRoom = 0x49e4, kCompanies = 0x49f4, kTimes = 0x4448, kPalace = 0x4486;
constexpr s32 kFew = 40;

bool g_there = false;
u32 Bld(s32 n, u32 field)
{
    return (g_there ? kPlace : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
}
u32 List(s32 k)
{
    return (g_there ? kListPlace : kLitList) + 2 * static_cast<u32>(k);
}

const core::site::MovedRange kMoved[] = {{kLitList, kLitListEnd, kListPlace - kLitList},
                                         {kLitBuildings, kLitEnd, kPlace - kLitBuildings}};
void MoveTables(bool there)
{
    if (there == g_there) {
        return;
    }
    for (const core::site::MovedRange &m : kMoved) {
        const u32 to = m.from + m.shift, size = m.to - m.from;
        std::memcpy(Mem(there ? to : m.from), Mem(there ? m.from : to), size);
        std::memset(Mem(there ? m.from : to), 0x04, size);
    }
    g_there = there;
    core::site::g_moved = there ? kMoved : nullptr;
    core::site::g_movedCount = there ? 2 : 0;
    core::site::g_movedLow = there ? kLitList : 0;
    core::site::g_movedHigh = there ? kLitEnd : 0;
}

// --- the callees

u32 g_city = kLitCity;       // this
std::vector<s16> g_houses;   // what the list gets
int g_length = 0;            // its length as 0x91ec7c says
bool g_literal = false;      // the values below, by the column alone
int g_percent = 0, g_most72 = 0, g_mostArms = 0;
bool g_change = false;       // the fakes change what is read again
u32 g_road = 0;              // the palace's road
u32 g_asked = 0;             // how many values were asked for in this call

int __cdecl FakeFill()
{
    Record(kFillFn, 0);
    for (std::size_t k = 0; k < g_houses.size(); ++k) {
        Wr<s16>(List(static_cast<s32>(k)), g_houses[k]);
    }
    Wr<s32>(kLitHouses, g_length);
    return -1;
}
int __cdecl FakeValue(int level, int column)
{
    u32 state = Rd<u32>(kLitNext);
    for (u32 k = 0; k < 3; ++k) {
        state = state * 31 + Rd<u32>(g_city + kMen + 4 * k);
        state = state * 31 + Rd<u32>(g_city + kCompanies + 4 * k);
    }
    Record(kValueFn, 0, static_cast<u32>(level), static_cast<u32>(column), state);
    ++g_asked;
    if (g_literal) {
        return column == 5 ? g_percent : (column == 6 ? g_most72 : g_mostArms);
    }
    const u32 h = Hash(static_cast<u32>(level * 16 + column), g_asked);
    if (g_change) {
        const s32 house = Rd<s16>(List(Rd<s32>(kLitNext) - 1));
        const u32 fields[] = {0x12, 0x1c, 0x6a, 0x72};
        const u32 field = fields[h >> 8 & 3];
        if ((h >> 10) % 3 == 0) {
            Wr<s16>(Bld(house, field), static_cast<s16>(h >> 14 & 15));
        }
        switch ((h >> 18) % 12) {
        case 0: Wr<s32>(kLitHouses, Rd<s32>(kLitHouses) - 1); break;
        case 1: Wr<s32>(kLitNext, Rd<s32>(kLitNext) + 1); break;
        default: break;
        }
    }
    if (h % 40 == 0) {
        return static_cast<int>(h * 0x9e3779b1u);
    }
    const u32 v = h >> 4;
    return column == 5 ? static_cast<int>(v % 14) * 10 - 10 : static_cast<int>(v % 14) - 1;
}
int __cdecl FakeRoad()
{
    Record(kRoadFn, 0, Rd<u32>(g_city + kMen), Rd<u32>(g_city + kCompanies), Rd<u32>(g_city + kCompanies + 4),
           Rd<u32>(g_city + kCompanies + 8));
    Wr<u32>(kLitNote + 16 * (g_salt % 170), g_salt);
    if (g_road) {
        Wr<u32>(kLitRoadX, 0x1111);
        Wr<u32>(kLitRoadY, 0x2222);
    }
    return static_cast<int>(g_road);
}

// --- the model

s32 Rounded(s32 v, s32 by) // toward 0, and one more for any part left over
{
    return v / by + (v % by != 0);
}
void Add(u32 field, s32 v)
{
    Wr<u32>(g_city + field, Rd<u32>(g_city + field) + static_cast<u32>(v));
}
// The groups by the jump table: 0 nothing, 1 the second group, 2 the second and the third, 3 the first.
int Group(s32 type)
{
    static constexpr int kGroups[13] = {0, 0, 3, 3, 3, 3, 3, 0, 0, 0, 1, 1, 2};
    return type >= 2 && type <= 14 ? kGroups[type - 2] : 3;
}
s32 AtMost(s32 house, u32 field, int column) // the field, asked against its level's value; the value itself asked again
{
    const s32 level = Rd<s16>(Bld(house, 0x12)), v = Rd<s16>(Bld(house, field));
    return v < FakeValue(level, column) ? v : FakeValue(Rd<s16>(Bld(house, 0x12)), column);
}

int Model()
{
    FakeFill();
    Wr<u32>(kLitNext, 0);
    for (u32 k = 0; k < 3; ++k) {
        Wr<u32>(g_city + kMen + 4 * k, 0);
        Wr<u32>(g_city + kCompanies + 4 * k, 0);
    }
    while (Rd<s32>(kLitNext) < Rd<s32>(kLitHouses)) {
        const s32 k = Rd<s32>(kLitNext), house = Rd<s16>(List(k));
        Wr<s32>(kLitNext, k + 1);
        const int group = Group(Rd<s16>(Bld(house, 0x10)));
        if (group == 0) {
            continue;
        }
        const u32 percent = static_cast<u32>(FakeValue(Rd<s16>(Bld(house, 0x12)), 5));
        const s32 men = Rounded(static_cast<s32>(percent * static_cast<u32>(Rd<s16>(Bld(house, 0x1c)))), 100);
        if (group == 3) {
            Add(kMen, men);
        }
        else if (group == 1) {
            Add(kMen + 4, std::min(men, AtMost(house, 0x6a, 0xd)));
        }
        else {
            const s32 goods = AtMost(house, 0x72, 6), arms = AtMost(house, 0x6a, 0xd);
            const s32 both = std::min({men, goods, arms});
            const s32 menLeft = static_cast<s32>(static_cast<u32>(men) - static_cast<u32>(both));
            const s32 armsLeft = static_cast<s32>(static_cast<u32>(arms) - static_cast<u32>(both));
            Add(kMen + 4, std::min(menLeft, armsLeft));
            Add(kMen + 8, both);
        }
    }
    s32 room = 20, company[3];
    Wr<s32>(g_city + kMen, Rounded(Rd<s32>(g_city + kMen), 6));
    const bool most = Rd<s32>(g_city + kRoom) > 19;
    for (int k = 2; k >= 0; --k) {
        s32 &c = company[k];
        c = Rounded(Rd<s32>(g_city + kMen + 4 * static_cast<u32>(k)), 8);
        if (most) {
            c = std::min(c, room);
            room = static_cast<s32>(static_cast<u32>(room) - static_cast<u32>(c));
        }
        Wr<s32>(g_city + kCompanies + 4 * static_cast<u32>(k), c);
    }
    bool none;
    if (Rd<u16>(g_city + kPalace)) {
        none = FakeRoad() == 0;
    }
    else {
        Add(kTimes, 1);
        none = Rd<s32>(g_city + kTimes) >= 5;
    }
    for (u32 k = 0; none && k < 3; ++k) {
        Wr<u32>(g_city + kMen + 4 * k, 0);
        Wr<u32>(g_city + kCompanies + 4 * k, 0);
    }
    return 0;
}

// --- one call

bool Count(const char *what = nullptr)
{
    const u32 want = 0;
    std::vector<ri::Region> extra;
    if (g_there) {
        extra.push_back({kListPlace, 8000});
    }
    if (g_change) {
        for (const u32 field : {0x12u, 0x1cu, 0x6au, 0x72u}) {
            extra.push_back({Bld(0, field), 2, kLitSize, kLitCount});
        }
    }
    if (g_city != kLitCity) {
        extra.push_back({g_city + kTimes, 4});
        extra.push_back({g_city + kMen, 12});
        extra.push_back({g_city + kCompanies, 12});
    }
    return Compare(
        0,
        [] {
            g_asked = 0;
            return zr::CitySoldiersCount(Self(g_city));
        },
        [](u32) {
            g_asked = 0;
            return Model();
        },
        what, &want, extra);
}

// --- the cases

void House(s32 n, int type, int people, int arms = 0, int good72 = 0, int level = 3)
{
    Wr<s16>(Bld(n, 0x10), static_cast<s16>(type));
    Wr<s16>(Bld(n, 0x12), static_cast<s16>(level));
    Wr<s16>(Bld(n, 0x1c), static_cast<s16>(people));
    Wr<s16>(Bld(n, 0x6a), static_cast<s16>(arms));
    Wr<s16>(Bld(n, 0x72), static_cast<s16>(good72));
}
void Houses(std::initializer_list<int> list)
{
    g_houses.clear();
    for (const int n : list) {
        g_houses.push_back(static_cast<s16>(n));
    }
    g_length = static_cast<int>(list.size());
}
void Is(std::initializer_list<int> men, std::initializer_list<int> companies, const char *what)
{
    bool ok = true;
    for (u32 k = 0; k < 3; ++k) {
        ok = ok && Rd<s32>(g_city + kMen + 4 * k) == men.begin()[k] &&
             Rd<s32>(g_city + kCompanies + 4 * k) == companies.begin()[k];
    }
    Check(ok, what);
}

void Hand()
{
    g_literal = true;
    g_road = 0x100; // the whole of eax is looked at
    Wr<u16>(g_city + kPalace, 1);
    Wr<s32>(g_city + kRoom, 0);
    for (u32 k = 0; k < 3; ++k) {
        Wr<u32>(g_city + kMen + 4 * k, 0xdead);
        Wr<u32>(g_city + kCompanies + 4 * k, 0xdead);
    }
    Wr<u32>(kLitNext, 0xdead);
    Houses({});
    Count("no houses");
    Is({0, 0, 0}, {0, 0, 0}, "nothing left of before");
    Check(Rd<u32>(kLitNext) == 0 && g_made.size() == 2, "the list's place 0, only the list and the road");

    // One house of each type of the jump table and beside it: 505 people, 10 of a hundred: 50.5, so 51 men; at most 40
    // for arms and 30 of +0x72.
    g_percent = 10;
    g_most72 = 30;
    g_mostArms = 40;
    for (int type = -1; type <= 16; ++type) {
        House(1, type, 505, 50, 50);
        Houses({1});
        char line[60];
        std::snprintf(line, sizeof line, "a house of the type %d", type);
        Count(line);
        switch (type) {
        case 2:
        case 3:
        case 9:
        case 10:
        case 11: Is({0, 0, 0}, {0, 0, 0}, "no men"); break;
        case 12:
        case 13: Is({0, 40, 0}, {0, 5, 0}, "40 in the second group, 5 companies"); break;
        // 30 with both, then the 10 arms left for the 21 men left.
        case 14: Is({0, 10, 30}, {0, 2, 4}, "10 and 30, 2 and 4 companies"); break;
        default: Is({9, 0, 0}, {2, 0, 0}, "51 / 6 is 9 with its part, 2 companies"); break;
        }
    }
    House(1, 0x4004, 505);
    Count("the type 0x4004");
    Is({9, 0, 0}, {2, 0, 0}, "as a type beside the table");

    // The last record of the table; both of its fields below the level's values; exact shares.
    House(3999, 14, 100, 5, 3);
    House(2, 12, 80, 8);
    House(3, 4, 480);
    Houses({3999, 2, 3});
    g_percent = 10;
    Count("three houses, the first the last record");
    Is({8, 10, 3}, {1, 2, 1}, "48 / 6; 2 and 8; 3");
    Check(g_made.size() == 8 && g_made[1].args[0] == 3 && g_made[1].args[1] == 5 && g_made[2].args[1] == 6 &&
              g_made[3].args[1] == 0xd && Rd<u32>(kLitNext) == 3,
          "the columns 5, 6 and 13; a value that is not reached is asked once");

    // Below 0 the part left over is added too: -1 / 8 gives 1.
    House(1, 4, -50);
    g_percent = 10;
    Houses({1});
    Count("-5 men");
    Is({1, 0, 0}, {1, 0, 0}, "-5 / 6 is 0 and its part 1");
    House(1, 12, 100, -1);
    Count("-1 arms");
    Is({0, -1, 0}, {0, 1, 0}, "-1 / 8 is 0 and its part 1");

    // Twenty companies at most, the last group first, once +0x49e4 is 20.
    g_most72 = g_mostArms = 1000;
    g_percent = 100;
    House(1, 14, 100, 1000, 72);  // 72 with both, 28 more
    House(2, 12, 60, 1000);       // 60: with the 28 88, 11 companies
    House(3, 4, 300);             // 300: 50 of them, 7 companies
    Houses({1, 2, 3});
    Wr<s32>(g_city + kRoom, 19);
    Count("+0x49e4 is 19");
    Is({50, 88, 72}, {7, 11, 9}, "27 companies");
    Wr<s32>(g_city + kRoom, 20);
    Count("+0x49e4 is 20");
    Is({50, 88, 72}, {0, 11, 9}, "9 and 11, no room for the first group");
    House(2, 12, 44, 1000);
    Count("the same with 72 men in the second group");
    Is({50, 72, 72}, {2, 9, 9}, "room for 2 of 7");

    // No palace: the fifth time everything is 0, and from then on.
    Wr<u16>(g_city + kPalace, 0);
    Wr<u16>(g_city + kPalace + 2, 1); // not part of it
    Wr<s32>(g_city + kTimes, 3);
    Count("no palace, the fourth time");
    Is({50, 72, 72}, {2, 9, 9}, "still counted");
    Count("no palace, the fifth time");
    Is({0, 0, 0}, {0, 0, 0}, "nothing");
    Check(Rd<s32>(g_city + kTimes) == 5, "5 times");
    Wr<u16>(g_city + kPalace, 0x8000);
    Count("a palace again");
    Is({50, 72, 72}, {2, 9, 9}, "counted");
    Check(Rd<s32>(g_city + kTimes) == 5, "the times are not set back");
    g_road = 0;
    Count("no road to the palace");
    Is({0, 0, 0}, {0, 0, 0}, "nothing");
    Check(g_made.back() == Made{kRoadFn, 0, {50, 2, 9, 9}}, "asked with the numbers already written");

    // As long a list as the table holds.
    g_road = 1;
    g_houses.assign(4000, 3);
    g_length = 4000;
    House(3, 4, 1);
    Wr<s32>(g_city + kRoom, 0);
    Count("4,000 houses");
    Is({667, 0, 0}, {84, 0, 0}, "4000 / 6 and 667 / 8, their parts counted");
    g_literal = false;
}

int AType()
{
    return Pick({2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12, 12, 13, 13, 14, 14, 14, 14, 1, 15, 0, -1, 0x72, 0x7fff});
}
void Random()
{
    g_parts = {{kOtherCity + 0x4000, kOtherCity + 0x5000}, {kPlace, kPlace + 0x4000},
               {kPlace + 0x111000, kPlace + 0x112000},     {kListPlace, kListPlace + 0x2000},
               {0x91e000, 0x922000},                       {0x92e000, 0x932000},
               {0xa3f000, 0xa40000},                       {0xf13000, 0xf14000},
               {0xfe4000, 0xfe6000},                       {0xfea000, 0xfec000}};
    for (int round = 0; round < 2800; ++round) {
        MoveTables(round / 200 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_change = OneIn(2);
        g_city = OneIn(5) ? kOtherCity : kLitCity;
        g_road = static_cast<u32>(Pick({0, 0, 1, 1, 0x100, static_cast<int>(0x80000000u)}));
        const bool many = OneIn(4); // enough men for more companies than there is room for
        for (s32 n = 0; n < kFew + 1; ++n) {
            House(n == kFew ? 3999 : n, AType(), Pick({0, 1, 10, -3, many ? 900 : 30, Rnd(0, 200), Rnd(-32768, 32767)}),
                  Pick({0, 1, 12, -1, many ? 300 : 5, Rnd(0, 13), Rnd(-32768, 32767)}),
                  Pick({0, 1, 12, -1, many ? 300 : 5, Rnd(0, 13), Rnd(0, 13)}), Rnd(-1, 20));
        }
        g_houses.clear();
        const int length = Pick({0, 1, 1, 2, 3, Rnd(4, 30)});
        for (int k = 0; k < length + 40; ++k) { // past the length too: a changed place can go beyond it
            g_houses.push_back(static_cast<s16>(OneIn(12) ? 3999 : Rnd(1, kFew - 1)));
        }
        g_length = length == 0 ? Pick({0, -1}) : length;
        for (u32 at : {kMen, kMen + 4, kMen + 8, kCompanies, kCompanies + 4, kCompanies + 8, kMen + 12, kMen + 16,
                       kMen + 20, kMen + 28, kMen + 36}) {
            Wr<u32>(g_city + at, static_cast<u32>(g_rng()));
        }
        Wr<u32>(kLitNext, static_cast<u32>(g_rng()));
        Wr<s32>(g_city + kRoom, Pick({19, 20, 20, 21, 0, -1, static_cast<int>(g_rng())}));
        Wr<u16>(g_city + kPalace, static_cast<u16>(Pick({0, 0, 1, 0x8000, 0x100})));
        Wr<u16>(g_city + kPalace + 2, static_cast<u16>(Rnd(0, 1)));
        Wr<s32>(g_city + kTimes, Pick({0, 2, 3, 4, 5, 100, -1, 0x7fffffff}));
        Count();
    }
    MoveTables(false);
}

} // namespace

int main()
{
    Begin(1);
    WriteJump(kFillFn, reinterpret_cast<const void *>(&FakeFill));
    WriteJump(kValueFn, reinterpret_cast<const void *>(&FakeValue));
    WriteJump(kRoadFn, reinterpret_cast<const void *>(&FakeRoad));
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    g_functions = {{&zr::kCitySoldiersCount,
                    "soldiers_count",
                    0x567910,
                    {0x83, 0xec, 0x0c, 0x53, 0x55, 0x56, 0x8b, 0xd9},
                    ri::Conv::kThiscall,
                    0,
                    52,
                    {{0xfeaea0, 4},
                     {0xfeb424, 12},
                     {0xfeb44c, 12},
                     {0x91ec7c, 4},
                     {0x91ec80, 4},
                     {0x91f5b8, 8000},
                     {0xf13940, 8},
                     {0xfe463c, 4, 16, 170}},
                    {{kOurs, kFillFn}, {kTwice, kValueFn}, {kTwice, kRoadFn}}}};
    CheckRegistrations();
    Hand();
    Random();
    return Finish();
}
