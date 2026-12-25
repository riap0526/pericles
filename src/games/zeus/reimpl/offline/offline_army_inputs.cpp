// The offline comparison's inputs for the companies' recount and the figures that fight (offline_army_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// The synthetic states have a few companies, figures and buildings in otherwise empty tables, the last record of each
// among them, so that an end moved by one shows. A record's other bytes are at random, never 0, and what a function
// writes holds something else before the call. On a snapshot the state is the game's but for a few fields, put back
// after each comparison.
#include "games/zeus/reimpl/offline/offline_army_inputs.h"

#include "games/zeus/limit_tables.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace zeus::reimpl::offline {

using core::reimpl::offline::Feed;
using core::reimpl::offline::Input;
using core::reimpl::offline::kNoThis;

namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using s16 = std::int16_t;
using s32 = std::int32_t;

constexpr DWORD kBuildings = 0x92e658, kBuildingSize = 0x118, kHighest = 0x91ebf8;
constexpr DWORD kFigures = 0xdbd788, kFigureSize = 0x184;
constexpr DWORD kArmies = 0xdb7b40, kArmySize = 0x9c;
constexpr DWORD kEvents = 0x9173f4, kEventSize = 0x7c, kEventCount = 0x9173f0;
constexpr DWORD kFreeFigures = 0xdbb84c; // the numbers of the free figures, after the companies (1999 dwords in use)
constexpr int kLastBuilding = 3999, kLastFigure = 1999, kLastArmy = 99, kEventsAll = 150, kRow = 228;
// The most figures a company is given: the recount reads as many places as it has figures, past the eight there are,
// and from the 34th on it reads its own sums (+0x4a, +0x4c), which are no figures' numbers.
constexpr int kMostMembers = 32;
constexpr DWORD kNoArmies1 = 0xfeb084, kNoArmies2 = 0xfeb3ec; // both 0: every company's places are emptied
constexpr DWORD kWipedMarks = 0xdb69c0, kWipedEvents = 0xdb6a24; // the recount's own two lists (99 of each)
constexpr DWORD kHouseModel = 0x78b24c, kCosts = 0x782f70, kStats = 0x786068, kCompanyStats = 0x7851f8;
constexpr DWORD kPalace = 0xfe91e8, kNextHouse = 0xfeb0e8, kMonsterThis = 0xfe43b0, kMonsterRows = 0xfe42f0;
constexpr DWORD kMapFirst = 0xda2f80, kTerrain = 0xcce128, kLabels = 0xc4f288, kRings = 0x5f1680;
constexpr DWORD kHouseList = 0x91f5b8, kHouseCount = 0x91ec7c, kWorkers = 0xfe9580;
constexpr DWORD kDifficulty = 0xf2a988, kPopularity = 0xfe6a70;
constexpr DWORD kWagePointer = 0xfe6934, kWageTable = 0xfe6928, kWageCount = 0xfe692c;
constexpr DWORD kWage = 0xfe9660, kWageValues = 0x641f38; // where the game's start points the two, always

int Choose(Feed &f, std::initializer_list<int> v)
{
    return v.begin()[f.Rnd(0, static_cast<int>(v.size()) - 1)];
}
bool OneIn(Feed &f, int n) { return f.Rnd(1, n) == 1; }
// 0 .. most, each size (0, 1, 2 .. 3, 4 .. 7, ...) as likely.
int Spread(Feed &f, int most)
{
    int bits = 0;
    while (bits < 31 && (most >> bits) != 0) {
        ++bits;
    }
    const int k = f.Rnd(0, bits);
    const int v = k == 0 ? 0 : static_cast<int>((1u << (k - 1)) + (f.Bits() & ((1u << (k - 1)) - 1)));
    return v < most ? v : most;
}
s32 AnySize(Feed &f)
{
    const s32 v = Spread(f, 0x7fffffff);
    return OneIn(f, 2) ? v : -v;
}
template <typename V> V Get(Feed &f, DWORD address)
{
    V v;
    std::memcpy(&v, f.At<u8>(address), sizeof v);
    return v;
}
template <typename V> void Put(Feed &f, DWORD address, V v)
{
    std::memcpy(f.At<u8>(address), &v, sizeof v);
}

// The state's changes: committed as they are made; on a snapshot what was there is put back by Back().
class State {
public:
    explicit State(Feed &f) : f_(f), keep_(f.Snapshot()) {}
    void Keep(DWORD address, DWORD n)
    {
        if (keep_) {
            at_.push_back({address, {f_.At<u8>(address), f_.At<u8>(address) + n}});
        }
    }
    template <typename V> void Set(DWORD address, V v)
    {
        Keep(address, sizeof v);
        Put<V>(f_, address, v);
        f_.Commit(address, sizeof v);
    }
    void Byte(DWORD address, int v) { Set<u8>(address, static_cast<u8>(v)); }
    void Word(DWORD address, int v) { Set<s16>(address, static_cast<s16>(v)); }
    void Long(DWORD address, s32 v) { Set<s32>(address, v); }
    // Bytes at random, none of them 0.
    void Noise(DWORD address, DWORD n)
    {
        Keep(address, n);
        for (DWORD i = 0; i < n; ++i) {
            *f_.At<u8>(address + i) = static_cast<u8>(f_.Rnd(1, 255));
        }
        f_.Commit(address, n);
    }
    void Back()
    {
        for (auto i = at_.rbegin(); i != at_.rend(); ++i) {
            std::memcpy(f_.At<u8>(i->address), i->bytes.data(), i->bytes.size());
            f_.Commit(i->address, static_cast<DWORD>(i->bytes.size()));
        }
        at_.clear();
    }

private:
    struct Part {
        DWORD address;
        std::vector<u8> bytes;
    };
    Feed &f_;
    bool keep_;
    std::vector<Part> at_;
};

// A field of a record, counted from where its table is now: a number past the game's own count is then right in the
// larger layout too.
DWORD Building(int b, DWORD field) { return Feed::Place(kBuildings) + static_cast<DWORD>(b) * kBuildingSize + field; }
DWORD Figure(int n, DWORD field) { return Feed::Place(kFigures) + static_cast<DWORD>(n) * kFigureSize + field; }
DWORD Army(int a, DWORD field) { return Feed::Place(kArmies) + static_cast<DWORD>(a) * kArmySize + field; }

// The tables where the game has them. Companies 100 and 101 are given only then: what they name is the memory right
// after the companies, which stays where it is when the companies move.
bool GameLayout() { return Feed::Place(kArmies) == kArmies; }

// The game keeps these numbers without checking them, and some can be below 0 or past the table. Records -3 .. -1 are
// the memory right before a table: only read through such a number, and given only in the game's layout (a table moved
// elsewhere has no such memory).
constexpr int kBelow = 3;

// A figure's number for a field the larger layout's renumbering leaves alone (+0x8c, +0x8e): the number the record will
// have, the shift as limit_shift::Widest takes it (a multiple of 16). In the game's own layout the number itself.
int Renumbered(int n)
{
    const int count = static_cast<int>(::zeus::kFigureTable.Count());
    const int shift = (count - (kLastFigure + 1)) / 16 * 16;
    return n >= 1 && n <= kLastFigure ? n + shift : n;
}

int AnyFigure(Feed &f) { return OneIn(f, 30) ? kLastFigure : Spread(f, kLastFigure); }
int AnyBuilding(Feed &f)
{
    const int count = static_cast<int>(::zeus::kBuildingTable.Count());
    if (count > kLastBuilding + 1 && OneIn(f, 6)) { // numbers the renumbering leaves alone
        return f.Rnd(kLastBuilding + 1, count - kLastBuilding - 1);
    }
    return OneIn(f, 40) ? kLastBuilding : Spread(f, kLastBuilding);
}
int UsedBuilding(Feed &f)
{
    const int highest = Get<s32>(f, kHighest);
    return f.Rnd(0, highest < 1 ? 1 : highest > kLastBuilding ? kLastBuilding : highest);
}

// The numbers of the free figures, as the game keeps them there: 1 .. 1999, none 0. Read as companies 100 and 101 they
// hold +0x94 not 0 and +0x6a below 0xb (a number's third byte), so nothing is written through them.
void FreeFigures(Feed &f)
{
    for (int k = 0; k < kLastFigure; ++k) {
        Put<s32>(f, kFreeFigures + static_cast<DWORD>(k) * 4, f.Rnd(1, kLastFigure));
    }
    f.Commit(kFreeFigures, kLastFigure * 4);
}

// What figure_stat (0x4e1b20) answers for the values 0 and 1: every figure type's row (14 dwords each), the rows of the
// company's kinds (84 dwords each, several beside each other). Value 0 is mostly 0 or 1, which 0x4d4960 asks for.
void StatTables(Feed &f)
{
    for (DWORD at = kCompanyStats; at < kStats; at += 4) {
        Put<s32>(f, at, Choose(f, {0, 1, 2, f.Rnd(3, 60), f.Rnd(3, 60)}));
    }
    for (DWORD type = 0; type < 0x50; ++type) {
        for (DWORD k = 0; k < 14; ++k) {
            Put<s32>(f, kStats + (type * 14 + k) * 4, k == 0 ? Choose(f, {0, 1, 0, 1, 2, -1, 7}) : f.Rnd(-3, 90));
        }
    }
    f.Commit(kCompanyStats, kStats + 0x50 * 14 * 4 - kCompanyStats);
}
// The house levels' numbers (21 dwords each): of every 100 people how many arms, and the most of the two arms.
void HouseLevels(Feed &f)
{
    for (DWORD level = 0; level < 20; ++level) {
        for (DWORD k = 0; k < 21; ++k) {
            Put<s32>(f, kHouseModel + (level * 21 + k) * 4,
                     k == 5 ? Choose(f, {0, 0, 5, 10, 25, 100}) : k == 6 || k == 0xd ? f.Rnd(0, 6) : f.Rnd(1, 99));
        }
    }
    f.Commit(kHouseModel, 20 * 21 * 4);
}

// --- the recount

// The records the state before made: emptied before the next one's.
struct Used {
    std::vector<int> figures, buildings;
    void Empty(Feed &f)
    {
        for (int n : figures) {
            std::memset(f.At<u8>(Figure(n, 0)), 0, kFigureSize);
            f.Commit(Figure(n, 0), kFigureSize);
        }
        for (int b : buildings) {
            std::memset(f.At<u8>(Building(b, 0)), 0, kBuildingSize);
            f.Commit(Building(b, 0), kBuildingSize);
        }
        figures.clear();
        buildings.clear();
    }
};

// A company. Its words are figures' numbers wherever the recount can read them as a place (it reads as many places as
// the company has figures, which can be more than the eight there are), then the fields it tells companies apart by.
void Company(Feed &f, State &s, int a, int events, const std::vector<int> &figures)
{
    for (DWORD o = 0; o < kArmySize; o += 2) {
        Put<s16>(f, Army(a, o), static_cast<s16>(f.Rnd(1, kLastFigure)));
    }
    f.Commit(Army(a, 0), kArmySize);
    s.Byte(Army(a, 0), Choose(f, {1, 1, 1, 1, 1, 1, 0, 2}));
    s.Byte(Army(a, 3), Choose(f, {0, 1, 7}));
    s.Word(Army(a, 4), Choose(f, {0xd, 0xd, 0xb, 0xc, 0x10d}));
    for (DWORD k = 0; k < 8; ++k) {
        s.Word(Army(a, 8 + k * 2),
               OneIn(f, 3) ? 0 : figures[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(figures.size()) - 1))]);
    }
    s.Byte(Army(a, 0x28), f.Rnd(0, 20));
    s.Byte(Army(a, 0x29), 0);
    s.Word(Army(a, 0x2c), f.Rnd(0, 100));
    s.Byte(Army(a, 0x42), Choose(f, {0, 0, 1, 1, 0x80}));
    s.Byte(Army(a, 0x43), Choose(f, {0, 2, 0}));
    s.Word(Army(a, 0x5a), Choose(f, {0, 0, 1, 2, -1}));
    s.Byte(Army(a, 0x67), Choose(f, {0, 1, 0x80}));
    s.Byte(Army(a, 0x68), 1);
    s.Byte(Army(a, 0x69), Choose(f, {0, 0, 0, 0, 0, 1}));
    s.Byte(Army(a, 0x6a), Choose(f, {0, 3, 0xa, 0xb, 0xc, 0xff}));
    s.Byte(Army(a, 0x6b), 1);
    s.Word(Army(a, 0x78), Choose(f, {0x8c, 0x8c, -1, 0, 1, 2, events - 1, events, events + 1, f.Rnd(0, kEventsAll - 1)}));
    s.Long(Army(a, 0x94), Choose(f, {0, 0, 0, 0, 1, 0x100}));
}

int CountedType(Feed &f)
{
    return Choose(f, {0xb, 0xc, 0xd, 0xb, 0xc, 0xd, 0x28, 0x29, 0x2a, 0x33, 0x3b});
}
void CountedFigure(Feed &f, State &s, int n, int type, int company, bool settled)
{
    s.Noise(Figure(n, 0), kFigureSize);
    s.Byte(Figure(n, 0xa), type);
    s.Byte(Figure(n, 0xe), Choose(f, {1, 1, 1, 1, 1, 1, 1, 1, 0, 2}));
    s.Byte(Figure(n, 0x11), settled ? 8 : Choose(f, {8, 8, 7, 9, 0}));
    s.Word(Figure(n, 0x5a), f.Rnd(0, 60));
    s.Word(Figure(n, 0x60), company);
    s.Byte(Figure(n, 0x63), Choose(f, {1, 1, 1, 1, 0, 2}));
    s.Long(Figure(n, 0x98), Choose(f, {static_cast<int>(f.Bits()), f.Rnd(1, 200)}));
}

// A house of the best kinds or a building beside them, with people and arms around what its level allows.
void House(Feed &f, State &s, int b, int type)
{
    s.Noise(Building(b, 0), kBuildingSize);
    s.Byte(Building(b, 0), Choose(f, {1, 1, 1, 1, 1, 0, 2}));
    s.Word(Building(b, 0x10), type);
    s.Word(Building(b, 0x12), f.Rnd(0, 19));
    s.Word(Building(b, 0x1c), Choose(f, {f.Rnd(0, 60), f.Rnd(0, 60), f.Rnd(1, 10), 0, -5}));
    s.Word(Building(b, 0x6a), f.Rnd(0, 7));
    s.Word(Building(b, 0x72), f.Rnd(0, 7));
}

// The recount's whole state. focus: a company that gets members figures of its own (below 0: none does).
void Recount(Feed &f, State &s, Used &used, int focus, int members, bool labor)
{
    used.Empty(f);
    const int events = Choose(f, {0, 1, 3, 10, 139, 140, 141, 145, kEventsAll});
    s.Long(kEventCount, events);
    for (int e = 0; e < kEventsAll; ++e) {
        s.Byte(kEvents + static_cast<DWORD>(e) * kEventSize + 0x32, f.Rnd(1, 255));
    }
    const bool clearAll = OneIn(f, 2);
    s.Long(kNoArmies1, clearAll ? 0 : Choose(f, {0, 1, 0x100}));
    s.Long(kNoArmies2, clearAll ? 0 : Choose(f, {0, 1, 0x100}));

    // The figures, few or some tens; the first and the last number among them.
    const int count = labor ? Choose(f, {0, 3, 8, 20}) : Choose(f, {0, 2, 10, 25, 25, 60});
    std::vector<int> figures;
    for (int k = 0; k < count; ++k) {
        figures.push_back(k == 0 ? kLastFigure : k == 1 ? 1 : f.Rnd(1, kLastFigure));
    }
    figures.push_back(f.Rnd(1, kLastFigure));

    // The companies: up to all 99, the borders the recount has (20 and 21, 99) often in use. The rest is not in use.
    std::memset(f.At<u8>(Army(0, 0)), 0, kArmySize * (kLastArmy + 1));
    f.Commit(Army(0, 0), kArmySize * (kLastArmy + 1));
    std::vector<int> companies;
    const int many = Choose(f, {0, 1, 2, 4, 4, 8, 30});
    for (int k = 0; k < many; ++k) {
        companies.push_back(Choose(f, {1, 2, 20, 21, kLastArmy, kLastArmy, f.Rnd(1, kLastArmy), f.Rnd(1, kLastArmy)}));
    }
    companies.push_back(focus >= 0 && focus <= kLastArmy ? focus : OneIn(f, 4) ? 0 : f.Rnd(1, kLastArmy));
    for (int a : companies) {
        Company(f, s, a, events, figures);
    }
    Company(f, s, 0, events, figures); // looked at by no loop, but figures without a company are counted in it

    const bool settled = OneIn(f, 2); // every figure at its place (+0x11 is 8)
    int taken[kLastArmy + 1] = {};
    for (int n : figures) {
        const int type = f.Rnd(0, 5) ? CountedType(f)
                                     : Choose(f, {0xa, 0xe, 0x27, 0x2b, 0x32, 0x34, 0x3a, 0x3c, 0, 0xff});
        // Few companies with many figures (more than the eight places at times), or spread over all.
        int company = companies[static_cast<std::size_t>(OneIn(f, 2) ? 0 : f.Rnd(0, static_cast<int>(companies.size()) - 1))];
        company = OneIn(f, 25) || taken[company] == kMostMembers ? 0 : company;
        ++taken[company];
        CountedFigure(f, s, n, type, company, settled);
        used.figures.push_back(n);
    }
    // Figure 0 is not counted, but an empty place's type is read from it.
    CountedFigure(f, s, 0, Choose(f, {0, 0xb, 0xc, 0xd, 0xe}), companies[0], settled);
    if (focus >= 0) {
        for (int n : used.figures) { // only the ones made for it are its own
            if (Get<s16>(f, Figure(n, 0x60)) == focus) {
                s.Byte(Figure(n, 0xe), 0);
            }
        }
        for (int k = 0; k < members && focus <= kLastArmy; ++k) {
            const int n = f.Rnd(1, kLastFigure);
            CountedFigure(f, s, n, CountedType(f), focus, settled);
            s.Byte(Figure(n, 0xe), 1);
            used.figures.push_back(n);
        }
        if (focus <= kLastArmy) {
            s.Byte(Army(focus, 0), OneIn(f, 12) ? 0 : 1);
            s.Long(Army(focus, 0x94), OneIn(f, 8) ? 1 : 0);
            s.Byte(Army(focus, 0x42), OneIn(f, 4) ? 0 : 1); // 0: emptied whole when nobody is left
            s.Word(Army(focus, 0x2c), Choose(f, {100, f.Rnd(40, 100), f.Rnd(0, 40)}));
        }
    }

    // The houses, building 0 and the highest one among them, and one past it.
    const int highest = Choose(f, {f.Rnd(1, 40), f.Rnd(1, 40), f.Rnd(1, 5), 0, -1, OneIn(f, 10) ? kLastBuilding : 3});
    s.Long(kHighest, highest);
    for (int b = 0; b <= (highest < 40 ? highest + 1 : 40); ++b) {
        House(f, s, b, Choose(f, {f.Rnd(9, 0xe), f.Rnd(9, 0xe), 0xe, 0xc, 0xd, 8, 0xf, 0x109}));
        used.buildings.push_back(b);
    }
    if (highest == kLastBuilding) {
        House(f, s, kLastBuilding, Choose(f, {0xc, 0xd, 0xe}));
        used.buildings.push_back(kLastBuilding);
    }

    // What it counts anew, not at 0 before; the words beside the words too.
    for (DWORD at : {0xfeb430u, 0xfeb434u, 0xfeb438u, 0xfeb458u, 0xfeb45cu, 0xfeb460u, 0xef57c8u, 0xef57ccu, 0xef57d0u,
                     0xef57d4u, 0xfe91d2u}) {
        s.Long(at, static_cast<s32>(f.Bits() | 0x10001u));
    }
    for (DWORD at : {0xfeb0b6u, 0xfeb0bbu, 0xfeb0bcu, 0xfeb0bdu, 0xfeb0bfu}) {
        s.Byte(at, f.Rnd(1, 255));
    }
    s.Noise(kWipedMarks, kWipedEvents - kWipedMarks);
    for (DWORD k = 0; k < 99; ++k) {
        s.Long(kWipedEvents + k * 4, f.Rnd(-2, kEventsAll));
    }
}

// --- the people who can work

// The recount's state besides: the difficulty, the wage beside each of the six in the exe's table, the popularity
// around the four steps, the list of houses, and the two kinds of building served first (0x88 beside a road, 0x84 in
// the palace's region), what each takes around what is left.
void Labor(Feed &f, State &s, Used &used)
{
    Recount(f, s, used, -1, 0, true);
    s.Long(kDifficulty, f.Rnd(0, 4));
    s.Long(kPopularity, Choose(f, {0, 0x13, 0x14, 0x15, 0x22, 0x23, 0x24, 0x40, 0x41, 0x42, 0x4f, 0x50, 0x51, 100, -1, AnySize(f)}));
    // The game's start points these two at the wage and at the table, and nothing else does.
    s.Long(kWagePointer, static_cast<s32>(Feed::Place(kWage)));
    s.Long(kWageTable, static_cast<s32>(Feed::Place(kWageValues)));
    s.Long(kWageCount, 6);
    s.Long(kWage, Get<s32>(f, kWageValues + static_cast<DWORD>(f.Rnd(0, 5)) * 4) + f.Rnd(-3, 3));
    s.Long(0x91ec80, static_cast<s32>(f.Bits()));
    s.Long(kWorkers, static_cast<s32>(f.Bits()));

    const int highest = Choose(f, {f.Rnd(1, 30), f.Rnd(1, 30), f.Rnd(1, 4), 0, -1, OneIn(f, 10) ? kLastBuilding : 1});
    s.Long(kHighest, highest);
    s.Long(kMapFirst, Choose(f, {229, 229, 229 + f.Rnd(0, 40)}));
    const int first = Get<s32>(f, kMapFirst);
    s.Long(kPalace, OneIn(f, 6) ? 0 : f.Rnd(1, 30));
    s.Long(0xfeaf24, Choose(f, {0, 1, 1, 1, -1, 0x100}));
    s.Word(0xfeaede, Choose(f, {0, 0, 1, -1, 0x100}));
    s.Long(0xfeaea0, Choose(f, {3, 4, 5, 0, -1, 4, 0x100}));
    for (int type : {0x84, 0x88}) { // the workers they take (the dword 5), another number on each side
        const DWORD at = kCosts + static_cast<DWORD>(type) * 40;
        s.Long(at + 16, f.Rnd(41, 90));
        s.Long(at + 20, Choose(f, {f.Rnd(0, 40), f.Rnd(0, 40), 6, 12, 0, 0x10005, -5}));
        s.Long(at + 24, f.Rnd(41, 90));
    }
    std::vector<int> made;
    for (int b = 0; b <= 31; ++b) {
        made.push_back(b);
    }
    made.push_back(kLastBuilding);
    for (std::size_t i = 0; i < made.size(); ++i) {
        const int b = made[i];
        House(f, s, b, Choose(f, {0x88, 0x88, 0x88, 0x84, 0x84, 0x84, 0x83, 0x85, 0x87, 0x89, 8, 9, 0xe, 0xf, 0xb, 1, 2, -0x78}));
        used.buildings.push_back(b);
        // Each in a field of 12 x 12 tiles of its own, at most one road on the tiles around it.
        const int x = 8 + 12 * static_cast<int>(i % 16), y = 8 + 12 * static_cast<int>(i / 16), size = f.Rnd(0, 6);
        s.Byte(Building(b, 3), size);
        s.Word(Building(b, 6), x);
        s.Word(Building(b, 8), y);
        s.Byte(Building(b, 0xc4), f.Rnd(0, 127) * 2 + (OneIn(f, 5) ? 1 : 0));
        s.Byte(Building(b, 0xda), Choose(f, {0, 0, 0, 1, 0x80}));
        const int road = OneIn(f, 3) ? -1 : f.Rnd(0, size < 1 ? 0 : size * 4 - 1);
        for (int k = 0; k < 24; ++k) {
            const s32 step = Get<s32>(f, kRings + static_cast<DWORD>(size) * 0x60 + static_cast<DWORD>(k) * 4);
            if (step == 0) {
                break;
            }
            const u32 noise = f.Bits() & ~0x4cu;
            s.Long(kTerrain + static_cast<DWORD>(first + x + kRow * y + step) * 4,
                   static_cast<s32>(noise | (k == road ? 0x40u : 0u)));
        }
        const int doorX = x + f.Rnd(-1, 1), doorY = y + f.Rnd(-1, 1);
        s.Word(Building(b, 0x26), doorX);
        s.Word(Building(b, 0x28), doorY);
        s.Byte(kLabels + static_cast<DWORD>(first + doorX + kRow * doorY), Choose(f, {1, 1, 1, 2, 0x81}));
    }
    const int houses = Choose(f, {0, 1, 3, 8, 12, 12, 30, -1});
    s.Long(kHouseCount, houses);
    for (int k = 0; k < 32; ++k) { // the entries past the count hold houses too
        s.Word(kHouseList + static_cast<DWORD>(k) * 2, OneIn(f, 12) ? kLastBuilding : f.Rnd(0, 31));
    }
    if (OneIn(f, 6)) { // many people: the sum times the percentage goes past 16 bits
        for (int b : {1, 2, 3, 4, kLastBuilding}) {
            s.Word(Building(b, 0x1c), f.Rnd(1000, 32767));
        }
    }
}

// --- a company's morale

int AnyCompany(Feed &f)
{
    if (GameLayout() && OneIn(f, 8)) {
        return f.Rnd(100, 101);
    }
    return OneIn(f, 12) ? kLastArmy : Spread(f, kLastArmy);
}
Input Morale(Feed &f, State &s, bool change)
{
    Input in;
    const int a = AnyCompany(f);
    const int add = Choose(f, {-30, -25, -18, -12, -8, -5, 0, 1, 5, 10, 20, Spread(f, 100), -Spread(f, 100), f.Rnd(-32768, 32767)});
    if (change && a <= kLastArmy) {
        if (!f.Snapshot()) {
            s.Noise(Army(a, 0), kArmySize);
        }
        s.Long(Army(a, 0x94), Choose(f, {0, 0, 0, 0, 0, 1, 0x10000, -1}));
        // So that the sum is around 0 and 100, or anything.
        const int to = Choose(f, {-1, 0, 1, 99, 100, 101, f.Rnd(0, 100)});
        s.Word(Army(a, 0x2c), OneIn(f, 5) ? f.Rnd(-32768, 32767) : to - add);
    }
    in.args[0] = a;
    in.args[1] = OneIn(f, 6) ? static_cast<s32>((f.Bits() & 0xffff0000u) | static_cast<u32>(add & 0xffff)) : add;
    return in;
}

// --- a monster's numbers

Input Monster(Feed &f, State &s, bool change)
{
    Input in;
    in.self = kMonsterThis;
    const int n = AnyFigure(f), row = Spread(f, 15);
    const DWORD at = kMonsterRows + static_cast<DWORD>(row) * 12;
    if (change) {
        if (!f.Snapshot()) {
            s.Noise(Figure(n, 0), kFigureSize);
        }
        s.Byte(Figure(n, 0x7b), Choose(f, {0, 1, 2, 3, 3, 4, 0x81, 0xff}));
        for (DWORD k = 0; k < 12; ++k) {
            s.Byte(at + k, Choose(f, {f.Rnd(0, 255), f.Rnd(0, 255), 0, 0xff}));
        }
        for (DWORD o = 4; o < 0x20; o += 4) {
            s.Long(kMonsterThis + o, static_cast<s32>(f.Bits() | 0x10000u));
        }
    }
    in.args[0] = n;
    in.args[1] = static_cast<s32>(at);
    return in;
}

// --- the fighters a monster lets go

// Two figures, one of them mostly a monster (0x44) that fights (+0x38 is 5) the hero (0x45) its +0x90 names, with one
// or two others that joined (+0x8c, +0x8e): none, the hero itself, or a figure whose value 0 is 0, 1 or another.
void Fighter(Feed &f, State &s, int n, int type)
{
    s.Noise(Figure(n, 0), kFigureSize);
    s.Byte(Figure(n, 0xa), type);
    s.Byte(Figure(n, 0xb), f.Rnd(0, 13));
    s.Word(Figure(n, 0x5a), f.Rnd(0, 60));
    s.Word(Figure(n, 0x60), OneIn(f, 3) ? 0 : GameLayout() && OneIn(f, 6) ? f.Rnd(100, 101) : f.Rnd(1, kLastArmy));
    s.Byte(Figure(n, 0x38), f.Rnd(6, 200));
}
int FighterType(Feed &f)
{
    return Choose(f, {0x28, 0x29, 0x2a, 0x3f, 0x40, 0x33, 0xb, 0xc, 0x45, 0x43, 0x44, f.Rnd(0, 0x26), f.Rnd(0, 0x26), f.Rnd(0, 0x26)});
}
void Fight(Feed &f, State &s, int n, int hero, int one, int two, int walksTo)
{
    s.Byte(Figure(n, 0x38), Choose(f, {5, 5, 5, 5, 4, 6}));
    s.Word(Figure(n, 0x82), walksTo);
    s.Word(Figure(n, 0x90), hero);
    s.Word(Figure(n, 0x8c), Renumbered(Choose(f, {one, one, one, 0, hero > 0 ? hero : one})));
    s.Word(Figure(n, 0x8e), Renumbered(Choose(f, {two, two, two, 0, hero > 0 ? hero : two, one})));
}
Input Release(Feed &f, State &s, bool change)
{
    Input in;
    int n[6]; // the two, the hero, the two others, the one a monster walks to
    for (int i = 0; i < 6; ++i) {
        bool again = true;
        while (again) {
            n[i] = i < 2 ? AnyFigure(f) : f.Rnd(1, kLastFigure);
            again = false;
            for (int k = 0; k < i; ++k) {
                again = again || n[k] == n[i];
            }
        }
    }
    if (change) {
        int hero = OneIn(f, 8) ? 0 : n[2], walksTo = OneIn(f, 8) ? 0 : n[5];
        if (GameLayout()) { // (+0x8c and +0x8e never below 0: the figure there is written)
            hero = OneIn(f, 8) ? -f.Rnd(1, kBelow) : hero;
            walksTo = OneIn(f, 8) ? -f.Rnd(1, kBelow) : walksTo;
            for (int k = -kBelow; k < 0; ++k) {
                s.Byte(Figure(k, 0xa), Choose(f, {0x45, 0x45, 0x44, 0x46}));
            }
        }
        Fighter(f, s, 0, OneIn(f, 2) ? 0x45 : 0);
        const int who = f.Rnd(0, 9); // the second a monster, the first, both, neither
        Fighter(f, s, n[0], who >= 5 && who <= 8 ? 0x44 : FighterType(f));
        Fighter(f, s, n[1], who <= 4 || who == 8 ? 0x44 : FighterType(f));
        Fighter(f, s, n[2], OneIn(f, 8) ? Choose(f, {0x44, 0x46, 0}) : 0x45);
        Fighter(f, s, n[3], FighterType(f));
        Fighter(f, s, n[4], FighterType(f));
        Fighter(f, s, n[5], OneIn(f, 2) ? 0x45 : Choose(f, {0x44, 0x46, 0}));
        Fight(f, s, n[0], hero, n[3], n[4], walksTo);
        Fight(f, s, n[1], hero, n[3], n[4], walksTo);
        for (int a = 1; a <= kLastArmy; a += f.Rnd(1, 9)) {
            s.Byte(Army(a, 0x69), Choose(f, {0, 0, 0, 1}));
            s.Byte(Army(a, 0x6a), Choose(f, {0, 1, 0xa, 0xb, 0xc, 0xff}));
        }
    }
    in.args[0] = n[0];
    in.args[1] = OneIn(f, 12) ? n[0] : n[1];
    return in;
}

// --- the next house to attack

// The table empty but for a few buildings, each a house that fits the soldier but for at most a field or two. The
// place the round goes on from: right before one, at one (which is then the last of the 3999 looked at), the table's
// two ends.
Input NextHouse(Feed &f, State &s, Used &used, bool change)
{
    Input in;
    f.Buffers(in);
    const int n = AnyFigure(f);
    in.args[0] = n;
    if (!change) {
        return in;
    }
    const int type = Choose(f, {0xb, 0xb, 0xc, 0xc, 0xd, 0xd, 0xe, 0, 0x28});
    if (f.Snapshot()) {
        s.Byte(Figure(n, 0xa), type);
        s.Long(kNextHouse, UsedBuilding(f));
        return in;
    }
    used.Empty(f);
    s.Noise(Figure(n, 0), kFigureSize);
    s.Byte(Figure(n, 0xa), type);
    used.figures.push_back(n);
    const int houses = Choose(f, {0, 1, 1, 2, 3, 6});
    const bool below = GameLayout() && OneIn(f, 6);
    for (int k = 0; k < houses; ++k) {
        const int b = below && k == 0 ? -f.Rnd(1, kBelow)
                                      : Choose(f, {1, kLastBuilding, f.Rnd(1, kLastBuilding), f.Rnd(1, kLastBuilding)});
        s.Noise(Building(b, 0), kBuildingSize);
        s.Byte(Building(b, 0), OneIn(f, 12) ? Choose(f, {0, 2, 0x81}) : 1);
        s.Byte(Building(b, 5), OneIn(f, 12) ? 0 : Choose(f, {1, 0x80}));
        s.Word(Building(b, 0x20), OneIn(f, 10) ? Choose(f, {0, -1}) : f.Rnd(1, 300));
        s.Word(Building(b, 0x1c), OneIn(f, 10) ? Choose(f, {0, -1}) : f.Rnd(1, 300));
        const int fits = type == 0xb ? Choose(f, {8, 0xf, 1, 0x58, -1}) : Choose(f, {0xe, 0xe, 0xe, 0xc, 0xd, 0xb, 9});
        s.Word(Building(b, 0x10), OneIn(f, 6) ? f.Rnd(8, 0xf) : fits);
        s.Word(Building(b, 0x12), f.Rnd(0, 19));
        s.Word(Building(b, 0x72), Choose(f, {0, 1, 2, 3, 1, 2, -1}));
        s.Word(Building(b, 0x6a), Choose(f, {0, 1, 2, 3, 1, 2, -1}));
        s.Word(Building(b, 0x26), Choose(f, {f.Rnd(0, 227), -1}));
        s.Word(Building(b, 0x28), Choose(f, {f.Rnd(0, 227), -1}));
        used.buildings.push_back(b);
    }
    const int one = used.buildings.empty() ? f.Rnd(1, kLastBuilding) : used.buildings[0];
    s.Long(kNextHouse, Choose(f, {one - 1, one, one, 0, kLastBuilding, kLastBuilding - 1, f.Rnd(0, kLastBuilding)}));
    if (below) { // the round starts below 0 (from -4500 on it never gets to building 1)
        s.Long(kNextHouse, Choose(f, {one - 1, one - 1, -1, -2, -kBelow - 1, -100, -3000, -4500}));
    }
    else if (GameLayout() && OneIn(f, 10)) { // past the last: goes on from 1
        s.Long(kNextHouse, Choose(f, {kLastBuilding + 1, kLastBuilding + 2, 0x10000, 0x7ffffffe}));
    }
    const int palace = OneIn(f, 3) ? 0 : f.Rnd(1, kLastBuilding);
    s.Long(kPalace, palace);
    if (palace) {
        s.Word(Building(palace, 0x26), Choose(f, {f.Rnd(0, 227), -2}));
        s.Word(Building(palace, 0x28), Choose(f, {f.Rnd(0, 227), -2}));
        used.buildings.push_back(palace);
    }
    return in;
}

// --- the way to a building, the head of a chain

Input Attack(Feed &f, State &s, bool change)
{
    Input in;
    const int n = AnyFigure(f), b = f.Snapshot() ? UsedBuilding(f) : AnyBuilding(f);
    if (change) {
        if (!f.Snapshot()) {
            s.Noise(Figure(n, 0), kFigureSize);
            s.Noise(Building(b, 0), kBuildingSize);
        }
        s.Long(Figure(n, 0x10c), static_cast<s32>(f.Bits()));
        s.Byte(Figure(n, 0x38), f.Rnd(8, 255));
        s.Word(Figure(n, 0x44), f.Rnd(1, 32767));
        for (DWORD o : {0x4au, 0x4cu}) {
            s.Word(Figure(n, o), Choose(f, {f.Rnd(0, 3400), f.Rnd(0, 3400), f.Rnd(0, 3400), -1, f.Rnd(-32768, 32767)}));
        }
        if (!f.Snapshot()) {
            const bool there = OneIn(f, 8); // the way along one axis, or none
            const int x = f.Rnd(0, 227), y = f.Rnd(0, 227);
            s.Word(Building(b, 0x26), Choose(f, {x, x, x, x, -1, f.Rnd(-32768, 32767)}));
            s.Word(Building(b, 0x28), Choose(f, {y, y, y, y, -1, f.Rnd(-32768, 32767)}));
            if (there) {
                s.Word(Figure(n, 0x4a), x * 15);
                s.Word(Figure(n, 0x4c), y * 15 + Choose(f, {0, 7, -7}));
            }
        }
    }
    in.args[0] = n;
    in.args[1] = b;
    return in;
}

// Every figure's type and the figure its +0x68 names (0 .. 1999, as the game keeps it). How often a type ends the walk
// (4, 9, 0x24) decides how long it is: up to the eight steps it is given at most.
void Chains(Feed &f)
{
    const int ends = Choose(f, {0, 3, 10, 30, 70});
    const int first = GameLayout() ? -kBelow : 0;
    const bool below = first < 0 && OneIn(f, 2);
    for (int n = first; n <= kLastFigure; ++n) {
        Put<u8>(f, Figure(n, 0xa),
                static_cast<u8>(f.Rnd(1, 100) <= ends ? Choose(f, {4, 9, 0x24}) : Choose(f, {0, 3, 5, 8, 0xa, 0x23, 0x25, f.Rnd(0, 255)})));
        Put<s16>(f, Figure(n, 0x68),
                 static_cast<s16>(Choose(f, {n < kLastFigure ? n + 1 : 0, n > 0 ? n - 1 : 0, f.Rnd(0, kLastFigure),
                                             f.Rnd(0, kLastFigure), f.Rnd(0, kLastFigure), 0, kLastFigure,
                                             below ? -f.Rnd(1, kBelow) : 0})));
    }
    f.Commit(Figure(first, 0), static_cast<DWORD>(kLastFigure + 1 - first) * kFigureSize);
}

// The company 0x4ddff0 is given: any, with 0 .. 10 figures left (its table has eight places), at times more.
Input MoraleLoss(Feed &f, State &s, Used &used)
{
    Input in;
    in.args[0] = AnyCompany(f);
    Recount(f, s, used, in.args[0], OneIn(f, 20) ? f.Rnd(11, kMostMembers) : f.Rnd(0, 10), false);
    return in;
}

} // namespace

void CompanySynthetic(Feed &f, CompanyInput which)
{
    State s(f);
    Used used;
    StatTables(f);
    HouseLevels(f);
    if (GameLayout()) {
        FreeFigures(f);
    }
    const int count = which == kCompanyMoraleAdd || which == kCompanyMonster || which == kCompanyAttack ? 3000
                      : which == kCompanyRelease || which == kCompanyLeader                             ? 6000
                      : which == kCompanyNextHouse                                                      ? 4000
                                                                                                        : 1500;
    for (int i = 0; i < count * f.Scale(); ++i) {
        Input in;
        if (i % 50 == 49) {
            StatTables(f);
            HouseLevels(f);
        }
        switch (which) {
        case kCompanyRecount:
            // A company with many figures now and then: more than it has places, all read.
            Recount(f, s, used, OneIn(f, 6) ? f.Rnd(1, kLastArmy) : -1, Choose(f, {7, 8, 9, 12, kMostMembers}), false);
            break;
        case kCompanyMoraleLoss: in = MoraleLoss(f, s, used); break;
        case kCompanyLabor: Labor(f, s, used); break;
        case kCompanyMoraleAdd: in = Morale(f, s, true); break;
        case kCompanyMonster: in = Monster(f, s, true); break;
        case kCompanyRelease: in = Release(f, s, true); break;
        case kCompanyNextHouse: in = NextHouse(f, s, used, true); break;
        case kCompanyAttack: in = Attack(f, s, true); break;
        case kCompanyLeader:
            if (i % 50 == 0) {
                Chains(f);
            }
            in.args[0] = AnyFigure(f);
            break;
        }
        if (which != kCompanyMonster && in.self == 0) {
            in.self = kNoThis;
        }
        if (!f.Compare(in)) {
            return;
        }
    }
}

// On a snapshot: the first input on the state as it is, then a few fields around the values the function tells apart.
void CompanyReal(Feed &f, CompanyInput which)
{
    State s(f);
    Used used;
    const int count = which == kCompanyRecount || which == kCompanyMoraleLoss || which == kCompanyLabor ? 60 : 300;
    for (int i = 0; i < count * f.Scale(); ++i) {
        Input in;
        const bool change = i > 0;
        switch (which) {
        case kCompanyRecount:
        case kCompanyMoraleLoss:
        case kCompanyLabor:
            for (int k = 0; change && k < 6; ++k) { // a few figures come or go, a few companies change
                const int n = f.Rnd(1, kLastFigure);
                if (Get<u8>(f, Figure(n, 0xe)) == 1) {
                    s.Byte(Figure(n, 0xe), 0);
                }
                const int a = f.Rnd(1, kLastArmy);
                s.Byte(Army(a, 0x67), f.Rnd(0, 1));
                s.Word(Army(a, 0x5a), f.Rnd(0, 1));
            }
            if (which == kCompanyMoraleLoss) {
                in.args[0] = Spread(f, kLastArmy);
            }
            if (which == kCompanyLabor && change) {
                s.Long(kDifficulty, f.Rnd(0, 4));
                s.Long(kPopularity, Choose(f, {0x13, 0x14, 0x22, 0x23, 0x40, 0x41, 0x4f, 0x50}));
            }
            break;
        case kCompanyMoraleAdd:
            do {
                in = Morale(f, s, false);
            } while (in.args[0] > kLastArmy); // (what lies after the companies is the game's here)
            break;
        case kCompanyMonster: in = Monster(f, s, change); break;
        case kCompanyRelease: in = Release(f, s, change); break;
        case kCompanyNextHouse: in = NextHouse(f, s, used, change); break;
        case kCompanyAttack: in = Attack(f, s, change); break;
        case kCompanyLeader: in.args[0] = AnyFigure(f); break;
        }
        if (which == kCompanyRelease && !change) {
            in.inDomain = ReleaseStateInDomain(f, in);
        }
        if (which != kCompanyMonster) {
            in.self = kNoThis;
        }
        const bool ok = f.Compare(in);
        s.Back();
        if (!ok) {
            return;
        }
    }
}

// Whether the exe's image has these four bytes (its headers to the end of its resources). Past it the original faults
// when it reads them, before it writes.
bool InImage(DWORD address) { return address >= 0x400000 && address <= 0x1611000 - 4; }

// 0x4de080 adds to the company's +0x2c only when its +0x94 is 0 (0x4de093 .. 0x4de0a2) and it is not company 0
// (0x4de084), and checks the number in no other way. Around a moved table lies nothing of the game's, but for what
// moves along right behind the companies: the list of the free numbers, where company 100's fields read here lie.
bool CompanyStateInDomain(Feed &f, const Input &in)
{
    const int a = in.args[0];
    if (a >= 0 && a <= kLastArmy) {
        return true;
    }
    if (!GameLayout() && a != kLastArmy + 1) {
        return false;
    }
    const DWORD at = Army(a, 0x94);
    return (GameLayout() && !InImage(at)) || Get<s32>(f, at) != 0;
}

// 0x4ddff0 recounts first (0x4de035), then hands the company on to 0x4de080. The +0x94 that decides must then be one
// the recount leaves as it is: not in the figures, the buildings or the events, nor among what it counts anew.
bool CompanyLossStateInDomain(Feed &f, const Input &in)
{
    if (!CompanyStateInDomain(f, in)) {
        return false;
    }
    const int a = in.args[0];
    if (a >= 0 && a <= kLastArmy) {
        return true;
    }
    const DWORD at = Army(a, 0x94);
    const struct {
        DWORD from, to;
    } written[] = {{kFigures, kFigures + (kLastFigure + 1) * kFigureSize}, {kBuildings, kBuildings + (kLastBuilding + 1) * kBuildingSize},
                   {kEvents, kEvents + kEventsAll * kEventSize}, {kArmies, kArmies + (kLastArmy + 1) * kArmySize},
                   {kWipedMarks, kWipedEvents + 99 * 4}, {0xef57c8, 0xef57d8}, {0xfe91d2, 0xfe91d6}, {0xfeb0b6, 0xfeb0c0},
                   {0xfeb430, 0xfeb464}};
    for (const auto &w : written) {
        if (at + 4 > w.from && at < w.to) {
            return false;
        }
    }
    return true;
}

// --- 0x4d4960 step by step, as far as its writes go

// A figure whose fields can be read: one of the table, or in the game's layout any the exe's image has.
bool InTable(int n) { return n >= 0 && n < static_cast<int>(::zeus::kFigureTable.Count()); }
bool Readable(int n) { return InTable(n) || (GameLayout() && InImage(Figure(n, 0)) && InImage(Figure(n, kFigureSize - 4))); }
int TypeOf(Feed &f, int n) { return Readable(n) ? Get<u8>(f, Figure(n, 0xa)) : -1; }

// figure_stat (0x4e1b20) sets the +0x6a of the figure's company to 0xa when it is 0xb or more and its +0x69 is 0
// (0x4e1b40 .. 0x4e1b66; not for company 0): whether that stays in the companies' table.
bool StatStays(Feed &f, int n)
{
    if (!Readable(n)) {
        return GameLayout(); // faults there; around a moved table nothing is known
    }
    const int a = Get<s16>(f, Figure(n, 0x60));
    if (a >= 0 && a <= kLastArmy) {
        return true;
    }
    if (!GameLayout() && a != kLastArmy + 1) {
        return false;
    }
    return (GameLayout() && !InImage(Army(a, 0x68))) || Get<u8>(f, Army(a, 0x69)) != 0 ||
           Get<u8>(f, Army(a, 0x6a)) < 0xb;
}
// Its value 0 is 0 or 1: from the type's row, or for five types from the row of the company's +0x6a (0x4e1c6f ..
// 0x4e1d46); 7 .. 10 for the types 0x43 and 0x44.
bool StatLow(Feed &f, int n)
{
    if (!Readable(n)) {
        return false;
    }
    const int type = TypeOf(f, n);
    if (type == 0x43 || type == 0x44) {
        return false;
    }
    DWORD at = kStats + static_cast<DWORD>(type) * 14 * 4;
    const DWORD rows = type == 0x28   ? 0x785230
                       : type == 0x29 ? 0x7851f8
                       : type == 0x2a ? 0x785268
                       : type == 0x40 ? 0x7852a0
                       : type == 0x3f ? 0x7852d8
                                      : 0;
    if (rows != 0) {
        int a = Get<s16>(f, Figure(n, 0x60));
        if (GameLayout() && !InImage(Army(a, 0x68))) {
            return false;
        }
        a = a != 0 && Get<u8>(f, Army(a, 0x69)) != 0 ? 0 : a;
        const int row = Get<u8>(f, Army(a, 0x6a));
        at = rows + static_cast<DWORD>(a != 0 && row >= 0xb ? 0xa : row) * 84 * 4;
    }
    const s32 value = Get<s32>(f, at);
    return value == 0 || value == 1;
}

// One of the function's two halves (0x4d4973 .. 0x4d4a65, 0x4d4a89 .. 0x4d4b8c): monster may be the 0x44, other the
// figure asked about first. ends: the function returns after it. +0x8c and +0x8e are looked at only once the hero of
// +0x90 is a 0x45 and the other figure's value is 0 or 1, and the figure there is written (+0x38) only when its own is.
bool HalfStays(Feed &f, int monster, int other, bool &ends)
{
    ends = false;
    if (!Readable(monster)) {
        return GameLayout();
    }
    if (TypeOf(f, monster) != 0x44) {
        return true;
    }
    if (Get<u8>(f, Figure(monster, 0x38)) != 5) {
        ends = TypeOf(f, Get<s16>(f, Figure(monster, 0x82))) == 0x45; // (the second half ends the function anyway)
        return true;
    }
    const int hero = Get<s16>(f, Figure(monster, 0x90));
    if (hero == 0 || TypeOf(f, hero) != 0x45) {
        return true;
    }
    if (!StatStays(f, other)) {
        return false;
    }
    if (!StatLow(f, other)) {
        return true;
    }
    ends = true;
    if (!InTable(monster)) {
        return false; // its +0x8c or +0x8e may be cleared
    }
    for (DWORD field : {0x8cu, 0x8eu}) {
        const int joined = Get<s16>(f, Figure(monster, field));
        if (joined == 0 || joined == hero) {
            continue;
        }
        if (!StatStays(f, joined) || (StatLow(f, joined) && !InTable(joined))) {
            return false;
        }
    }
    return true;
}

bool ReleaseStateInDomain(Feed &f, const Input &in)
{
    const int a = in.args[0], b = in.args[1];
    if (a == b) { // 0x4d496b
        return true;
    }
    bool ends = false;
    if (!HalfStays(f, b, a, ends)) {
        return false;
    }
    return ends || HalfStays(f, a, b, ends);
}

} // namespace zeus::reimpl::offline
