// The offline comparison's inputs for the two buildings that send somebody out for goods or with them
// (offline_cart_sender_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Assumed, as the originals do not check it: what offline_school_inputs.cpp assumes of a building; a place to start
// from (+0x26, +0x28) lies on the map; the corral's good (+0x43) is one of the 36 of the totals from 0xfe97b4 on; the
// buyer noted in +0x2c is a figure of the table; +0xac of a building with the good is one of the four directions
// (0x4a3c90 takes its second square from the table at 0x637e60 by it).
//
// 0x40ead0 looks for the good on behalf of the agora the building is a part of. This one is a part of none, so the
// building 0 stands in: its stock (+0x74) decides whether anything is wanted, and its +0xae is written. It is never of
// the type of an agora here.
//
// On a snapshot the city's own buildings come first, as they are and with their wait over; then the same made cases as
// on the empty image, on the city's map, put back after each.
#include "games/zeus/reimpl/offline/offline_cart_sender_inputs.h"

#include "games/zeus/reimpl/offline/offline_people_state.h"
#include "games/zeus/reimpl/offline/offline_school_inputs.h"

#include <algorithm>
#include <vector>

namespace zeus::reimpl::offline {

namespace {

using namespace people;
using namespace senders;
using core::reimpl::offline::kNoThis;

constexpr int kFactory = 0xd4, kCorral = 0xd8, kRanch = 0x85, kGoods = 36;
constexpr DWORD kGoodFourTotal = 0xfeb51c, kGoodsOfTheYear = 0xfe97b4;
constexpr DWORD kWays = 0x105fe40;                                // a word a tile: the search needs a bit of 0x10c
constexpr DWORD kStorages = 0x9214f8, kStorageSize = 0x10c;       // the settings; a byte a good from +0x0a on
constexpr DWORD kLastStorage = 0x91ebf0;                          // dword
constexpr DWORD kArmamentForbidden = 0xfe94e0 + 0xf * 4;          // dword
constexpr DWORD kStoredA = 0xfeb2ac + 0xf * 4, kStoredB = 0xfeb33c + 0xf * 4; // the city's stock of it, two dwords
constexpr DWORD kScienceMode = 0x6aa4e0, kScienceWord = 0x902bb0; // what 0x4200f0 answers from

int AnyBuilding(Feed &f)
{
    return OneIn(f, 10) ? kGameBuildings - 1 : 1 + Spread(f, kGameBuildings - 2);
}

// --- 0x4f70b0

bool CorralCase(Feed &f)
{
    State s(f, true);
    const Ground g = GroundOf(s);
    NobodyOnTheMap(s);
    const int b = AnyBuilding(f);
    const Square at = AnySquare(f, g);
    SenderBuilding(s, b, OneIn(f, 4) ? AnyType(f) : kCorral, at, f.Rnd(1, 6), 100, 0);
    s.Word(Building(b, 0x26), Choose(f, {at.x, at.x, 0, g.width - 1}));
    s.Word(Building(b, 0x28), Choose(f, {at.y, at.y, 0, g.height - 1}));
    s.Word(Building(b, 0x3c), Choose(f, {100, 99, 0, 400, -32768, f.Rnd(-32768, 32767)}));
    s.Byte(Building(b, 0x43), Choose(f, {4, 4, 4, 3, 5, 0, kGoods - 1, f.Rnd(0, kGoods - 1)}));
    s.Byte(Building(b, 0xdb), Choose(f, {0, 0, 1, 0x80, 0xff}));
    s.Long(kGoodFourTotal, Choose(f, {0, f.Rnd(0, 100000), 0x7fffffff, -50}));
    s.Noise(kGoodsOfTheYear, kGoods * 4);
    Random(s);
    Input in;
    in.self = kNoThis;
    in.args[0] = b;
    in.asItIs = AnyFreeNumbers(s, 1);
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

bool OwnCorrals(Feed &f)
{
    const int width = Get<s32>(f, kMapWidth), height = Get<s32>(f, kMapHeight);
    int found = 0;
    for (int b = 1; b < kGameBuildings && found < 12; ++b) {
        const int x = Get<s16>(f, Building(b, 0x26)), y = Get<s16>(f, Building(b, 0x28));
        if (Get<u8>(f, Building(b, 0)) != 1 || Get<s16>(f, Building(b, 0x10)) != kCorral || x < 0 || x >= width ||
            y < 0 || y >= height || Get<u8>(f, Building(b, 0x43)) >= kGoods) {
            continue;
        }
        ++found;
        Input in;
        in.self = kNoThis;
        in.args[0] = b;
        if (!f.Compare(in)) {
            return false;
        }
    }
    return true;
}

void Corrals(Feed &f, int count)
{
    if (f.Snapshot() && !OwnCorrals(f)) {
        return;
    }
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!CorralCase(f)) {
            return;
        }
    }
}

// --- 0x495b20

// Ways all over a piece of ground around a square, with some holes.
void WaysAround(State &s, const Ground &g, const Square &at)
{
    Feed &f = s.feed();
    constexpr int kReach = 42;
    const int x0 = std::max(1, at.x - kReach), x1 = std::min(g.width - 2, at.x + kReach);
    const int holes = Choose(f, {0, 0, 5, 20});
    std::vector<u16> row(static_cast<std::size_t>(x1 - x0 + 1));
    for (int y = std::max(1, at.y - kReach); y <= std::min(g.height - 2, at.y + kReach); ++y) {
        for (u16 &v : row) {
            v = static_cast<u16>(f.Rnd(1, 100) <= holes ? 0 : Choose(f, {4, 8, 0x100, 0x10c}));
        }
        s.Bytes(kWays + static_cast<DWORD>(g.Tile(x0, y)) * 2, row.data(), static_cast<DWORD>(row.size() * 2));
    }
}
void Way(State &s, const Ground &g, int building, bool open)
{
    Feed &f = s.feed();
    const int tile = g.Tile(Get<s16>(f, Building(building, 0x26)), Get<s16>(f, Building(building, 0x28)));
    s.Word(kWays + static_cast<DWORD>(tile) * 2, open ? 4 : 0);
}

// A building that has the good, up to 40 tiles away, now and then with one thing that speaks against it.
void Ranch(State &s, const Ground &g, const Square &from, int building)
{
    Feed &f = s.feed();
    const auto beside = [&f](int middle, int size) {
        const int away = Choose(f, {f.Rnd(-12, 12), f.Rnd(-12, 12), f.Rnd(-12, 12), 39, -39, 40, -40});
        return std::clamp(middle + away, 7, size - 15);
    };
    const Square at{beside(from.x, g.width), beside(from.y, g.height)};
    SenderBuilding(s, building, OneIn(f, 10) ? 0x86 : kRanch, at, 3, 1, 0);
    s.Byte(Building(building, 0), Choose(f, {1, 1, 1, 0, 2}));
    s.Word(Building(building, 0x20), OneIn(f, 10) ? Choose(f, {0, -1}) : Choose(f, {1, 12}));
    s.Byte(Building(building, 0x44), OneIn(f, 10) ? 0 : 1);
    if (OneIn(f, 8)) {
        s.Zero(Building(building, 0x56), 36 * 2);
    }
    Way(s, g, building, !OneIn(f, 6));
    RoadsBeside(s, g, at, 3, Choose(f, {0, 1, 2}));
}

// The figure noted in +0x2c: none, this building's man, somebody's, or a record that is free.
void Noted(State &s, int building)
{
    Feed &f = s.feed();
    if (OneIn(f, 2)) {
        s.Word(Building(building, 0x2c), Choose(f, {0, 0, -1, -32768}));
        return;
    }
    const int n = Choose(f, {1, f.Rnd(1, kCaseFigures), kCaseFigures});
    s.Word(Building(building, 0x2c), n);
    s.Byte(Figure(n, 0xa), Choose(f, {0x25, 0x25, 0x25, 0, 0, 0x24, 0x26}));
    s.Byte(Figure(n, 0xe), OneIn(f, 4) ? 0 : Choose(f, {1, 1, 2, 0xff}));
    s.Word(Figure(n, 0x5a), OneIn(f, 4) ? building : Choose(f, {0, building - 1, f.Rnd(1, kGameBuildings - 1)}));
}

bool ChariotCase(Feed &f)
{
    static constexpr int kLimits[5] = {2, 3, 4, 5, 10};
    State s(f, true);
    const Ground g = GroundOf(s);
    NobodyOnTheMap(s);
    s.Long(kMapTurn, 2 * f.Rnd(0, 3));
    const Square at = AnySquare(f, g);
    const int size = OneIn(f, 25) ? 0 : f.Rnd(1, 6);
    const int b = AnyBuilding(f);
    const int cost = AnyCost(f), workers = AnyWorkers(f, cost), limit = LimitOf(workers, cost, kLimits);
    s.Byte(0xef6163, 0);
    s.Long(kScienceMode, f.Rnd(0, 1));
    s.Word(kScienceWord, f.Rnd(0, 1));
    s.Long(kLastStorage, 0);
    s.Long(kArmamentForbidden, OneIn(f, 12) ? 1 : 0);
    s.Long(kStoredA, Choose(f, {0, 0, 5}));
    s.Long(kStoredB, Choose(f, {0, 0, 700}));

    SenderBuilding(s, 0, OneIn(f, 2) ? 1 : 0x3a, at, 2, 1, 0);
    s.Byte(Building(0, 0), 0);
    s.Word(Building(0, 0x74), Choose(f, {0, 0, 1, 299, 299, 300, -1}));

    // The buildings with the good, numbered up to the highest one there is, and one after it, which nobody asks.
    WaysAround(s, g, at);
    const int highest = Choose(f, {f.Rnd(3, 12), f.Rnd(12, 300)});
    s.Long(kHighestBuilding, highest);
    std::vector<int> ranches;
    if (OneIn(f, 8)) {
        ranches.push_back(highest + 1);
    }
    for (int k = OneIn(f, 8) ? 0 : f.Rnd(1, 3); k > 0; --k) {
        ranches.push_back(OneIn(f, 3) ? highest : f.Rnd(1, highest));
    }
    for (const int n : ranches) {
        if (n != b) {
            Ranch(s, g, at, n);
        }
    }

    SenderBuilding(s, b, OneIn(f, 20) ? 0xd3 : kFactory, at, size, cost, 0);
    s.Byte(Building(b, 0x32), AnyDays(f, limit));
    s.Word(Building(b, 0x40), workers);
    s.Word(Building(b, 0x74), Choose(f, {0, 100, 199, 200, 200, 201, 300, -1}));
    s.Byte(Building(b, 0xd3), f.Rnd(3, 255));
    s.Byte(Building(b, 0xda), OneIn(f, 14) ? Choose(f, {1, 0x80, 0xff}) : 0);
    const int settings = f.Rnd(0, 3);
    s.Byte(Building(b, 0xd1), settings);
    s.Byte(kStorages + static_cast<DWORD>(settings) * kStorageSize + 0x0a + 0xf, OneIn(f, 10) ? 1 : Choose(f, {0, 2}));
    s.Noise(kFoundTile, 8); // (what 0x4a3b40 leaves alone when it finds none)
    RoadsBeside(s, g, at, size, OneIn(f, 25) ? 0 : f.Rnd(1, 3));
    Random(s);
    Input in;
    in.args[0] = b;
    in.asItIs = AnyFreeNumbers(s, 1);
    Noted(s, b); // after the free numbers: these may take every free record
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

bool OwnFactories(Feed &f)
{
    int found = 0;
    for (int b = 1; b < kGameBuildings && found < 8; ++b) {
        if (Get<u8>(f, Building(b, 0)) != 1 || Get<s16>(f, Building(b, 0x10)) != kFactory) {
            continue;
        }
        ++found;
        Input in;
        in.args[0] = b;
        if (!f.Compare(in)) {
            return false;
        }
        State s(f, true);
        s.Byte(Building(b, 0x32), 200);
        s.Word(Building(b, 0x2c), 0);
        s.Word(Building(b, 0x74), 0);
        const bool on = f.Compare(in);
        s.Back();
        if (!on) {
            return false;
        }
    }
    return true;
}

void Factories(Feed &f, int count)
{
    if (f.Snapshot() && !OwnFactories(f)) {
        return;
    }
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!ChariotCase(f)) {
            return;
        }
    }
}

} // namespace

void CorralCartSynthetic(Feed &f) { Corrals(f, 500); }
void CorralCartReal(Feed &f) { Corrals(f, 120); }
void ChariotBuyerSynthetic(Feed &f) { Factories(f, 800); }
void ChariotBuyerReal(Feed &f) { Factories(f, 100); }

} // namespace zeus::reimpl::offline
