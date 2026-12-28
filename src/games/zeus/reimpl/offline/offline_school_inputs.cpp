// The offline comparison's inputs for the walkers the buildings of learning send out (offline_school_inputs.h).
// Zeus.exe 2.1.4.0, SHA-256 382bcd286192a06eb8fdc45f5c37390a19999f5db9c940c3ce2dfcd775e90a57.
//
// Assumed, as the original does not check it: a building's square and the tiles around it lie on the map, its size is 0
// to 6 (the table of the tiles around a square, 0x5f1680, has no more), and its type is one that the tables have (the
// byte 0xef60b0 and the dword 0x782f70 + 40 a type + 20). 0xef6163 is the byte of the type 0xb3, so no building
// here has that one.
//
// The scholar of 0x432960 is sent roaming while his building is still 0: the building 0 gets a place and a type here.
// It is never an agora (0x3f, 0x40), for which 0x4d6630 looks for a place through an object on the stack, and so is no
// other building.
//
// On a snapshot the city's own buildings of these types come first, as they are and with their wait over; then the same
// made cases as on the empty image, on the city's map, put back after each.
#include "games/zeus/reimpl/offline/offline_school_inputs.h"

#include <algorithm>

namespace zeus::reimpl::offline {

using namespace people;

namespace senders {

namespace {

constexpr DWORD kAround = 0x5f1680;         // 24 dwords a size: the offsets of the tiles around it, 0 after the last
constexpr DWORD kRegions = 0xc4f288;        // a byte a tile
constexpr DWORD kRegionsLargest = 0xfeb0fc; // ten labels, 8 bytes apart
constexpr DWORD kTypeForbidden = 0xef60b0;  // a byte a type
constexpr DWORD kCosts = 0x782f70;          // ten dwords a type, the needed workers the sixth

} // namespace

Ground GroundOf(State &s)
{
    Feed &f = s.feed();
    if (!f.Snapshot()) {
        const int side = Choose(f, {74, 110, 160});
        const int edge = (kRow - side) / 2;
        s.Long(kMapWidth, side);
        s.Long(kMapHeight, side);
        s.Long(kMapFirst, edge * kRow + edge);
    }
    return {Get<s32>(f, kMapWidth), Get<s32>(f, kMapHeight), Get<s32>(f, kMapFirst)};
}

void NobodyOnTheMap(State &s)
{
    if (s.feed().Snapshot()) {
        s.Zero(kTileFigures, kTiles * 2);
    }
}

Square AnySquare(Feed &f, const Ground &g)
{
    return {f.Rnd(7, g.width - 15), f.Rnd(7, g.height - 15)};
}

void RoadsBeside(State &s, const Ground &g, const Square &at, int size, int roads)
{
    Feed &f = s.feed();
    std::vector<int> around;
    for (DWORD k = 0; k < 24; ++k) {
        const s32 offset = Get<s32>(f, kAround + static_cast<DWORD>(size) * 96 + k * 4);
        if (offset == 0) {
            break;
        }
        around.push_back(g.Tile(at.x, at.y) + offset);
        s.Long(kTerrain + static_cast<DWORD>(around.back()) * 4, 0);
    }
    for (DWORD k = 0; k < 10; ++k) {
        s.Long(kRegionsLargest + k * 8, f.Rnd(0, 12));
    }
    for (int n = around.empty() ? 0 : roads; n > 0; --n) {
        const int tile = around[static_cast<std::size_t>(f.Rnd(0, static_cast<int>(around.size()) - 1))];
        s.Long(kTerrain + static_cast<DWORD>(tile) * 4, Choose(f, {0x40, 0x40, 0x40, 0x40, 0x40, 0x440, 0x44}));
        s.Byte(kRegions + static_cast<DWORD>(tile), f.Rnd(0, 12));
        const int ways = f.Rnd(0, 15);
        for (int k = 0; k < 4; ++k) {
            constexpr int kSteps[] = {-kRow, 1, kRow, -1};
            if ((ways >> k & 1) != 0) {
                s.Long(kTerrain + static_cast<DWORD>(tile + kSteps[k]) * 4, Choose(f, {0x40, 0x40, 0x400}));
            }
        }
    }
}

void SenderBuilding(State &s, int building, int type, const Square &at, int size, int cost, int forbidden)
{
    Feed &f = s.feed();
    s.Noise(Building(building, 0), ::zeus::kBuildingTable.size);
    s.Byte(Building(building, 0), 1);
    s.Byte(Building(building, 1), f.Rnd(0, 8));
    s.Byte(Building(building, 3), size);
    s.Word(Building(building, 6), at.x);
    s.Word(Building(building, 8), at.y);
    s.Word(Building(building, 0x10), type);
    s.Word(Building(building, 0x18), Choose(f, {1, 1, 500, 32767, 0, -1, -32768}));
    s.Word(Building(building, 0x26), at.x + f.Rnd(-3, 3));
    s.Word(Building(building, 0x28), at.y + f.Rnd(-3, 3));
    for (const DWORD field : {0x2au, 0x2cu, 0x2eu, 0x30u, 0xb8u, 0xbcu, 0xbeu, 0xc0u, 0xc2u}) {
        s.Word(Building(building, field), f.Rnd(0, kCaseFigures));
    }
    s.Long(Building(building, 0x38), 0);
    s.Long(Building(building, 0x7c), 0);
    s.Byte(Building(building, 0xac), f.Rnd(0, 3));
    s.Byte(kTypeForbidden + static_cast<DWORD>(type), forbidden);
    s.Long(kCosts + static_cast<DWORD>(type * 10 + 5) * 4, cost);
}

int AnyType(Feed &f)
{
    for (;;) {
        const int type = f.Rnd(1, 0xdb);
        if (type != 0x3f && type != 0x40 && type != 0xb3) {
            return type;
        }
    }
}

int AnyCost(Feed &f)
{
    return OneIn(f, 14) ? Choose(f, {0, -1, -100}) : Choose(f, {100, 100, 100, 1, 3, 7, 12, 50, 1000});
}

int AnyWorkers(Feed &f, int cost)
{
    if (cost <= 0 || OneIn(f, 12)) {
        return Choose(f, {0, -1, -cost, 32767, -32768, f.Rnd(0, 200)});
    }
    const int step = Choose(f, {100, 75, 50, 25, 1});
    const int just = (step * cost + 99) / 100; // the fewest that reach it
    return just + Choose(f, {0, 0, -1, 1, 0});
}

int LimitOf(int workers, int cost, const int (&limits)[5])
{
    if (cost <= 0) {
        return 0;
    }
    const int percent = workers * 100 / cost;
    return percent >= 100 ? limits[0]
           : percent >= 75 ? limits[1]
           : percent >= 50 ? limits[2]
           : percent >= 25 ? limits[3]
           : percent >= 1  ? limits[4]
                           : 0;
}

int AnyDays(Feed &f, int limit)
{
    return Choose(f, {limit, limit, limit, limit + 1, f.Rnd(limit, 254), 254, std::max(limit - 1, 0), 0, 255});
}

} // namespace senders

namespace {

using namespace senders;

struct School {
    int type;
    int limits[5]; // the days a call waits for, halved already where the original halves them
    int figures;   // how many it makes
    bool roams, supplied;
};
constexpr School kScholar{0xca, {4, 5, 10, 17, 30}, 1, true, false};
constexpr School kAstronomer{0xcb, {8, 15, 30, 50, 100}, 1, true, true};
constexpr School kTrainees{0xcc, {8, 15, 30, 50, 100}, 2, false, false};
constexpr School kInventor{0xcd, {3, 7, 15, 29, 44}, 1, true, true};
constexpr School kWorkshop{0xce, {8, 15, 30, 50, 100}, 1, false, false};
constexpr School kCurator{0xcf, {3, 7, 15, 29, 44}, 1, true, true};

bool SchoolCase(Feed &f, const School &w)
{
    State s(f, true);
    const Ground g = GroundOf(s);
    NobodyOnTheMap(s);
    s.Long(kMapTurn, 2 * f.Rnd(0, 3));
    const Square at = AnySquare(f, g);
    const int size = OneIn(f, 16) ? 0 : f.Rnd(1, 6);
    const int b = OneIn(f, 10) ? kGameBuildings - 1 : 1 + Spread(f, kGameBuildings - 2);
    // Many more workers than needed and kept in all the same: the answer has the share of them above its low byte.
    const bool crowded = OneIn(f, 25);
    const int cost = crowded ? 1 : AnyCost(f), workers = crowded ? f.Rnd(3, 300) : AnyWorkers(f, cost);
    const int limit = LimitOf(workers, cost, w.limits);

    // The building 0, which the scholar is sent off for.
    const Square other = AnySquare(f, g);
    SenderBuilding(s, 0, AnyType(f), other, 2, 1, 0);
    s.Word(Building(0, 0x26), Choose(f, {other.x, 0, -1, g.width - 1, g.width, g.width + 40}));
    s.Word(Building(0, 0x28), Choose(f, {other.y, 0, -1, g.height - 1, g.height, g.height + 40}));

    const int forbidden = crowded || OneIn(f, 9) ? Choose(f, {1, 0x80, 0xff}) : 0;
    SenderBuilding(s, b, OneIn(f, 4) ? AnyType(f) : w.type, at, size, cost, forbidden);
    s.Byte(0xef6163, OneIn(f, 14) ? Choose(f, {1, 0x80, 0xff}) : 0);
    s.Byte(Building(b, 0x32), AnyDays(f, limit));
    s.Word(Building(b, 0x40), workers);
    s.Byte(Building(b, 0xa8), Choose(f, {0, 0, 0, 1, 1, 2, 255}));
    s.Byte(Building(b, 0xa9), w.supplied && OneIn(f, 12) ? 0 : Choose(f, {1, 0xff}));
    s.Byte(Building(b, 0xd3), f.Rnd(3, 255));
    s.Byte(Building(b, 0xda), OneIn(f, 14) ? Choose(f, {1, 0x80, 0xff}) : 0);
    s.Byte(Building(b, 0xdb), Choose(f, {0, 1, 0x80}));
    s.Noise(kFoundTile, 8); // (what 0x4a3b40 leaves alone when it finds none)
    RoadsBeside(s, g, at, size, OneIn(f, 14) ? 0 : f.Rnd(1, 3));
    if (w.roams) {
        s.Noise(0xda2470, 0x20); // the four directions 0x4d6210 looks at
    }
    Random(s);
    Input in;
    in.args[0] = b;
    in.asItIs = AnyFreeNumbers(s, w.figures);
    const bool on = f.Compare(in);
    s.Back();
    return on;
}

// Up to twelve of the city's own buildings of the six types: as they are, then with their wait over.
bool OwnBuildings(Feed &f)
{
    int found = 0;
    for (int b = 1; b < kGameBuildings && found < 12; ++b) {
        const int type = Get<s16>(f, Building(b, 0x10));
        if (Get<u8>(f, Building(b, 0)) != 1 || type < 0xca || type > 0xcf) {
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
        s.Byte(Building(b, 0xa8), 0);
        s.Byte(Building(b, 0xa9), 1);
        const bool on = f.Compare(in);
        s.Back();
        if (!on) {
            return false;
        }
    }
    return true;
}

void Sends(Feed &f, const School &w, int count)
{
    if (f.Snapshot() && !OwnBuildings(f)) {
        return;
    }
    for (int i = 0; i < count * f.Scale(); ++i) {
        if (!SchoolCase(f, w)) {
            return;
        }
    }
}

} // namespace

void ScholarSendSynthetic(Feed &f) { Sends(f, kScholar, 800); }
void ScholarSendReal(Feed &f) { Sends(f, kScholar, 120); }
void AstronomerSendSynthetic(Feed &f) { Sends(f, kAstronomer, 800); }
void AstronomerSendReal(Feed &f) { Sends(f, kAstronomer, 120); }
void TraineesSendSynthetic(Feed &f) { Sends(f, kTrainees, 800); }
void TraineesSendReal(Feed &f) { Sends(f, kTrainees, 120); }
void InventorSendSynthetic(Feed &f) { Sends(f, kInventor, 800); }
void InventorSendReal(Feed &f) { Sends(f, kInventor, 120); }
void WorkshopTraineeSynthetic(Feed &f) { Sends(f, kWorkshop, 800); }
void WorkshopTraineeReal(Feed &f) { Sends(f, kWorkshop, 120); }
void CuratorSendSynthetic(Feed &f) { Sends(f, kCurator, 800); }
void CuratorSendReal(Feed &f) { Sends(f, kCurator, 120); }

} // namespace zeus::reimpl::offline
