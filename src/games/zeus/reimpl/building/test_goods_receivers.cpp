// Offline test of games/zeus/reimpl/building/goods_receivers (0x48aac0, 0x5b4440, 0x5b4480, 0x5b54d0, 0x488a60),
// against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake
// callees (no game, no DLL). The test places its data at addresses it writes as literals, not the implementation's
// constants.
//
// The callees are fakes that record their arguments and answer with bits above al set where only al is looked at. In
// half of the random cases they also change what the caller reads again after the call (a building's kind, workers,
// good, link, the highest building in use, a good that stands still), so that a value read too early or kept shows.
// Every entry of the four jump tables and one off each end; hand-written cases with literals (among them the oddities
// of the original: the share of the workers upside down for the kind 0x3d, a step to space 0 or below passed over and
// followed from there, a building of the kind 0x84 taken although its goods are not wanted, an area compared as a whole
// 32-bit number); random buildings against a second model: eax, all of the memory, the calls, only declared bytes
// written, every branch mark reached. Half of the cases have the building table at another place, its old place filled
// with rubbish.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/goods_receivers.h"
#include "games/zeus/reimpl/building/test_state_harness.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitCount = 4000;
constexpr u32 kLitEnd = kLitBuildings + kLitCount * kLitSize;
constexpr u32 kPlace = 0x700000; // where the building table goes in the moved cases
constexpr u32 kLitHighest = 0x91ebf8, kLitMapFirst = 0xda2f80, kLitAreas = 0xc4f288, kLitStopped = 0xfe94e0;
constexpr u32 kLitCity = 0x903128, kLitUnwritten = 0x91ea0c;
constexpr u32 kNeededFn = 0x433d50, kScienceFn = 0x4200f0, kNotNeededFn = 0x4873f0, kAcceptFn = 0x48a880;
constexpr u32 kWorkshopFn = 0x5b4480, kStorageFn = 0x5b4780, kLoadsFn = 0x48afa0, kReceiverFn = 0x5b4440;
constexpr u32 kAddFn = 0x489230;

// A building's fields.
constexpr u32 kState = 0x00, kKind = 0x10, kGood = 0x12, kArea = 0x14, kEntry = 0x20, kRoadX = 0x26, kRoadY = 0x28;
constexpr u32 kMain = 0x38, kNext = 0x3a, kLoads = 0x3c, kWorkers = 0x40, kByte44 = 0x44, kFigureOut = 0xb8;
constexpr u32 kFlags = 0xc4, kByteDa = 0xda;
constexpr u32 kFields[] = {kState, kKind,    kGood,   kArea,      kEntry, kMain,  kNext,
                           kLoads, kWorkers, kByte44, kFigureOut, kFlags, kByteDa};

constexpr s32 kFew = 24;              // the first records, in use in the random cases; with them the last ones
constexpr u32 kJunk = 0x5a5a5a00;     // the bits above al in the hand-written cases
constexpr u32 kNone = 0xffffffff;

constexpr u32 U(s32 v)
{
    return static_cast<u32>(v);
}
constexpr s32 I(u32 v)
{
    return static_cast<s32>(v);
}

bool g_there = false;
u32 Bld(s32 n, u32 field)
{
    return (g_there ? kPlace : kLitBuildings) + U(n) * kLitSize + field;
}
s32 Short(u32 address)
{
    return Rd<s16>(address);
}
bool Wide(u32 field) // a word; the others are bytes
{
    return field != kState && field != kArea && field != kByte44 && field != kFlags && field != kByteDa;
}
void Put(s32 n, u32 field, s32 v)
{
    if (Wide(field)) {
        Wr<u16>(Bld(n, field), static_cast<u16>(v));
    }
    else {
        Wr<u8>(Bld(n, field), static_cast<u8>(v));
    }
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

// --- the callees

// A change of one number by a callee in a hand-written case.
constexpr u32 kHighestField = 0x1000; // not a building's field: the highest building in use
struct Change {
    u32 who = 0; // the callee, 0: none
    s32 n = 0;
    u32 field = 0;
    s32 value = 0;
};
// What they answer in a hand-written case; in a random one it comes from their arguments and the case.
struct Say {
    bool byCase = false;
    bool science = false;
    s32 needed = 5;    // the workers a kind needs
    u32 notNeeded = 0; // all of eax counts
    s32 taker = -1;    // the building that takes something (-1: every one, 0: none)
    s32 question = 0;  // the only number it says yes to (0: any)
    u32 workshop = 0, storage = 0, receiver = 0;
    s32 loads = 1;
    u32 added = 0;
    Change then;
};
Say g_say;
bool g_change = false; // they change what is read again after the call
s32 g_subject = 0;     // the storage the case is about
u32 g_tile = 0;        // the address of its area in the grid

u32 Noise(u32 who) // another at every call
{
    return g_say.byCase ? Hash(who, static_cast<u32>(g_made.size())) : kJunk;
}
int Al(u32 who, bool yes)
{
    const u32 noise = Noise(who);
    return I(AlIn(noise, yes ? (noise & 0x200 ? 1u : 0x80u) : 0));
}

s32 OneOf(std::initializer_list<s32> v, u32 h)
{
    return v.begin()[h % v.size()];
}
// A value for a building's field that is worth a case.
s32 Value(u32 field, u32 h)
{
    const u32 more = h >> 8;
    switch (field) {
    case kState:
        return OneOf({1, 1, 1, 1, 1, 0, 2}, h);
    case kKind:
        return OneOf({0x35, 0x36, 0x37, 0x85, 0x87, 0x88, 0xd4, 0x84, 0x84, 0x88, 0x88, 0x25, 0x34, 0x38, 0xd5, 0x3d,
                      0x3e, 0x3a, -1, I(more % 0xe0)},
                     h);
    case kGood:
        return OneOf({7, 9, 10, 11, 12, 13, 14, 18, 19, 0x11, 0x11, 0x11, 8, 15, 16, 6, 20, 0, -1, I(more % 0x24)}, h);
    case kArea:
        return OneOf({1, 1, 1, 1, 2, 0x81}, h);
    case kEntry:
        return OneOf({1, 5, 300, 0x100, 0, -1}, h);
    case kMain:
        return I(more % U(kFew));
    case kNext:
        return OneOf({I(more % U(kFew)), I(more % U(kFew)), I(more % U(kFew)), I(more % U(kFew)), 0, -1, -2, 3999,
                      4001},
                     h);
    case kLoads:
        return OneOf({1, 4, 100, 0x100, 0, -1}, h);
    case kWorkers:
        return OneOf({1, 5, 10, 20, 0x100, 0, -1, -20, 500, 501}, h);
    case kByte44:
        return OneOf({0, 1, 0x80}, h);
    case kFigureOut:
        return OneOf({0, 0, 1, -1, 0x100}, h);
    case kFlags:
        return OneOf({0, 0, 0x9f, 0x20, 0x40, 0x60}, h);
    default: // kByteDa
        return OneOf({0, 0, 0, 0, 0, 0, 1, 0x80}, h);
    }
}

// asked: the building the callee is asked about (0: none).
void Disturb(u32 who, s32 asked)
{
    if (const Change &c = g_say.then; c.who == who) {
        if (c.field == kHighestField) {
            Wr<s32>(kLitHighest, c.value);
        }
        else {
            Put(c.n, c.field, c.value);
        }
    }
    if (!g_change) {
        return;
    }
    const u32 h = Hash(who ^ 0x1234u, static_cast<u32>(g_made.size())), value = Hash(h, 5);
    switch (h % 12) {
    case 0:
        Wr<s32>(kLitHighest, I(value % U(kFew)));
        return;
    case 1:
        Wr<u32>(kLitStopped + 4 * (value % 20), value & 0x100);
        return;
    case 2:
        Wr<u8>(g_tile, static_cast<u8>(Value(kArea, value)));
        return;
    default:
        break;
    }
    const u32 field = kFields[(h >> 8) % std::size(kFields)];
    const s32 any = I((h >> 16) % U(kFew));
    const s32 n = (h >> 5) % 3 == 0 ? any : ((h >> 5) % 3 == 1 ? g_subject : (asked ? asked : any));
    Put(n, field, Value(field, value));
}

int __cdecl FakeNeeded(int kind, int which)
{
    Record(kNeededFn, 0, U(kind), U(which));
    Disturb(kNeededFn, 0);
    if (!g_say.byCase) {
        return g_say.needed;
    }
    const u32 h = Hash(U(kind), 41);
    const s32 needed = OneOf({1, 5, 5, 10, 20, 99, 100, 101, 500, 501, 2000, 0, -3, I(h)}, h >> 4);
    return U(needed) * 100u == 0x80000000u ? 5 : needed; // that one divided by -1 faults, as in the original
}
int __cdecl FakeScience(int flag)
{
    Record(kScienceFn, 0, U(flag));
    Disturb(kScienceFn, 0);
    const bool yes = g_change ? (Noise(42) & 0x30) != 0 : g_say.science;
    return Al(kScienceFn, yes);
}
int __cdecl FakeNotNeeded(int building)
{
    Record(kNotNeededFn, 0, U(building));
    if (Short(Bld(building, kKind)) == 0x25) { // the only kind the original looks up the player's city for
        Wr<u32>(kLitCity, Hash(U(building), 43) | 0x100);
    }
    Disturb(kNotNeededFn, building);
    if (!g_say.byCase) {
        return I(g_say.notNeeded);
    }
    const u32 h = Hash(U(building), 44);
    return h % 4 == 0 ? OneOf({1, 0x100, I(0x80000000u), -1}, h >> 8) : 0;
}
int __cdecl FakeAccept(int building, int question)
{
    Record(kAcceptFn, 0, U(building), U(question));
    Disturb(kAcceptFn, building);
    const bool yes = g_say.byCase ? Hash(U(building), U(question) + 45) % 4 == 0
                                  : (g_say.taker == -1 || g_say.taker == building) &&
                                        (g_say.question == 0 || g_say.question == question);
    return Al(kAcceptFn, yes);
}
int __cdecl FakeWorkshop(int good, int area, int building)
{
    Record(kWorkshopFn, 0, U(good), U(area), U(building));
    Wr<u32>(kLitCity, Hash(U(good), 46));
    return g_say.byCase ? Al(kWorkshopFn, Hash(U(good), 47) % 2 == 0) : I(g_say.workshop);
}
int __cdecl FakeStorage(int good, int amount, int area, int building)
{
    Record(kStorageFn, 0, U(good), U(amount), U(area), U(building));
    return g_say.byCase ? Al(kStorageFn, Hash(U(good), 48) % 2 == 0) : I(g_say.storage);
}
int __cdecl FakeReceiver(int good, int amount, int area, int building)
{
    Record(kReceiverFn, 0, U(good), U(amount), U(area), U(building));
    Wr<u32>(kLitCity, Hash(U(good), 49));
    return g_say.byCase ? Al(kReceiverFn, Hash(U(good), 50) % 3 != 0) : I(g_say.receiver);
}
int __cdecl FakeLoads(int building, int good)
{
    Record(kLoadsFn, 0, U(building), U(good));
    Disturb(kLoadsFn, building);
    const u32 h = Hash(U(good), 51);
    return g_say.byCase ? OneOf({1, 4, 0x100, 300, 0, -1, I(0x80000000u)}, h) : g_say.loads;
}
int __cdecl FakeAdd(int good, int loads, int fetchFirst, int onlyCount)
{
    Record(kAddFn, 0, U(good), U(loads), U(fetchFirst), U(onlyCount));
    return g_say.byCase ? I(Hash(U(good), 52)) : I(g_say.added);
}

// --- the models

bool WorksWithGoods(s32 kind)
{
    static constexpr s32 kKinds[] = {0x35, 0x36, 0x37, 0x85, 0x87, 0x88, 0xd4};
    return std::find(std::begin(kKinds), std::end(kKinds), kind) != std::end(kKinds);
}
// The number 0x48a880 is asked for a good; 0: the good has none.
s32 Question(s32 good)
{
    static constexpr s32 kPairs[][2] = {{7, 1},  {9, 2},  {10, 3}, {11, 8}, {12, 4},
                                        {13, 5}, {14, 6}, {18, 7}, {19, 9}};
    for (const auto &p : kPairs) {
        if (p[0] == good) {
            return p[1];
        }
    }
    return 0;
}
bool Yes(int eax)
{
    return (eax & 0xff) != 0;
}

// Whether the storage's share of workers is not 0: of what it needs, or, for the kind 0x3d, what its main building
// needs of what is there.
bool Staffed(s32 storage)
{
    const s32 kind = Short(Bld(storage, kKind));
    if (kind == 0x3d) {
        const s32 main = Short(Bld(storage, kMain));
        const s32 there = Short(Bld(main, kWorkers));
        const s32 needed = FakeNeeded(Short(Bld(main, kKind)), 5);
        return there != 0 && I(U(needed) * 100u) / there != 0;
    }
    if (Rd<u8>(Bld(storage, kByteDa)) != 0) {
        return false;
    }
    const s32 needed = FakeNeeded(kind, 5);
    return needed > 0 && 100 * Short(Bld(storage, kWorkers)) / needed != 0;
}

bool Wants(s32 i)
{
    if (Rd<u8>(Bld(i, kState)) == 0) {
        return false;
    }
    const s32 kind = Short(Bld(i, kKind));
    if (Short(Bld(i, kWorkers)) == 0 && kind != 0x84) {
        return false;
    }
    if (!WorksWithGoods(kind) && !(kind == 0x84 && Yes(FakeScience(0)))) {
        return false;
    }
    return FakeNotNeeded(i) == 0 || Short(Bld(i, kKind)) == 0x84;
}
bool TakesFrom(s32 i, s32 space, s32 area)
{
    if (space <= 0 || Short(Bld(space, kLoads)) <= 0) {
        return false;
    }
    const s32 good = Short(Bld(space, kGood));
    if (Rd<u32>(kLitStopped + 4 * U(good)) != 0 || Rd<u8>(Bld(i, kArea)) != area) {
        return false;
    }
    const s32 kind = Short(Bld(i, kKind));
    if ((kind == 0x84 || kind == 0x88) && good == 0x11 && Yes(FakeScience(0))) {
        if (Rd<u8>(Bld(i, kFlags)) & 0x60) {
            return false;
        }
        return Short(Bld(i, kKind)) != 0x88 ||
               (Rd<u8>(Bld(i, kByte44)) != 0 && Short(Bld(i, kFigureOut)) != 0);
    }
    const s32 question = Question(Short(Bld(space, kGood)));
    return question != 0 && Yes(FakeAccept(i, question));
}
int ModelFind(s32 storage)
{
    const s32 tile = Rd<s32>(kLitMapFirst) + 228 * Short(Bld(storage, kRoadY)) + Short(Bld(storage, kRoadX));
    const s32 area = Rd<u8>(kLitAreas + U(tile));
    if (!Staffed(storage)) {
        return -1;
    }
    for (s32 i = 1; i <= Rd<s32>(kLitHighest); ++i) {
        if (!Wants(i)) {
            continue;
        }
        const s32 own = Short(Bld(storage, kKind));
        s32 left = own == 0x3d || own == 0x3e ? 15 : 8;
        for (s32 space = storage; left > 0; --left) {
            space = Short(Bld(space, kNext));
            if (TakesFrom(i, space, area)) {
                return Short(Bld(space, kGood));
            }
        }
    }
    return -1;
}

int ModelWorkshop(int good, int area, int left)
{
    for (s32 i = 1; i <= Rd<s32>(kLitHighest); ++i) {
        if (i == left || Rd<u8>(Bld(i, kState)) != 1 || Short(Bld(i, kEntry)) <= 0 || Rd<u8>(Bld(i, kArea)) != area) {
            continue;
        }
        if (FakeNotNeeded(i) != 0 || !WorksWithGoods(Short(Bld(i, kKind))) || Short(Bld(i, kWorkers)) == 0) {
            continue;
        }
        const s32 question = Question(good);
        const int answer = FakeAccept(i, question ? question : -1); // a good without a number is asked for as -1
        if (Yes(answer)) {
            return I(AlIn(U(answer), 1));
        }
    }
    return I(AlIn(Rd<u32>(kLitHighest), 0));
}

int ModelReceiver(int good, int amount, int area, int building)
{
    int answer = FakeWorkshop(good, area, building);
    if (!Yes(answer)) {
        answer = FakeStorage(good, amount, area, building);
    }
    return I(AlIn(U(answer), Yes(answer) ? 1 : 0));
}

int ModelCanSend(int building, int good)
{
    if (!Staffed(building) || building <= 0 || FakeLoads(building, good) <= 0 ||
        Rd<u32>(kLitStopped + 4 * U(good)) != 0) {
        return -1;
    }
    return Yes(FakeReceiver(good, 400, Rd<u8>(Bld(building, kArea)), building)) ? good : -1;
}

// --- one call each

enum { kFnFind, kFnReceiver, kFnWorkshop, kFnCanSend, kFnRoom };

// What the fakes change besides what the functions declare.
std::vector<ri::Region> Open()
{
    if (!g_change && g_say.then.who == 0) {
        return {};
    }
    return {{Bld(-3, 0), U(kFew + 3) * kLitSize},
            {Bld(3990, 0), 14 * kLitSize},
            {kLitHighest, 4},
            {kLitStopped, 80},
            {g_tile, 1},
            {kLitCity, 4}};
}
void Subject(s32 storage)
{
    g_subject = storage;
    g_tile = kLitAreas +
             U(Rd<s32>(kLitMapFirst) + 228 * Short(Bld(storage, kRoadY)) + Short(Bld(storage, kRoadX)));
}
bool Find(s32 storage, const char *what = nullptr, const u32 *want = nullptr)
{
    Subject(storage);
    return Compare(kFnFind, [=] { return zr::StorageFindGoodToSend(storage); },
                   [=](u32) { return ModelFind(storage); }, what, want, Open());
}
bool Receiver(int good, int amount, int area, int building, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFnReceiver, [=] { return zr::GoodsReceiverExists(good, amount, area, building); },
                   [=](u32) { return ModelReceiver(good, amount, area, building); }, what, want);
}
bool Workshop(int good, int area, int building, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFnWorkshop, [=] { return zr::WorkshopReceiverExists(good, area, building); },
                   [=](u32) { return ModelWorkshop(good, area, building); }, what, want, Open());
}
bool CanSend(int building, int good, const char *what = nullptr, const u32 *want = nullptr)
{
    Subject(building);
    return Compare(kFnCanSend, [=] { return zr::StorageCanSendGood(building, good); },
                   [=](u32) { return ModelCanSend(building, good); }, what, want, Open());
}
bool Room(int good, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFnRoom, [=] { return zr::StoragesRoomForGood(good); },
                   [=](u32) { return FakeAdd(good, 1000000, 0, 1); }, what, want);
}

// The answer as a literal, in the hand-written cases.
void FindIs(u32 want, const char *what)
{
    Find(2, what, &want);
}
void WorkshopIs(u32 want, const char *what, int good = 9, int area = 1, int building = 2)
{
    Workshop(good, area, building, what, &want);
}
void CanSendIs(u32 want, const char *what, int building = 2, int good = 9)
{
    CanSend(building, good, what, &want);
}
bool Called(std::size_t n, u32 who, std::array<u32, 4> args)
{
    return n < g_made.size() && g_made[n].who == who && g_made[n].self == 0 && g_made[n].args == args;
}

// --- the cases

void Clean()
{
    for (s32 n = -3; n < 300; ++n) {
        std::memset(Mem(Bld(n, 0)), 0, kLitSize);
    }
    for (s32 n = 3990; n < 4004; ++n) {
        std::memset(Mem(Bld(n, 0)), 0, kLitSize);
    }
    std::memset(Mem(kLitAreas), 0, 0x3000);
    std::memset(Mem(kLitStopped - 0x40), 0, 0x100);
    Wr<u32>(kLitCity, 0x77);
    Wr<u32>(kLitUnwritten, 0x88);
    Wr<s32>(kLitMapFirst, 300);
    g_change = false;
    g_say = Say{};
}
// Storage 2 with one load of the good 9 in its first space (3), and building 4, which takes it. The road tile of the
// storage lies in area 1, those around it in area 2.
void Scene()
{
    Clean();
    Put(2, kState, 1);
    Put(2, kKind, 0x3a);
    Put(2, kArea, 1);
    Put(2, kRoadX, 3);
    Put(2, kRoadY, 2);
    Put(2, kWorkers, 5);
    Put(2, kNext, 3);
    Put(3, kGood, 9);
    Put(3, kLoads, 1);
    Put(4, kState, 1);
    Put(4, kKind, 0x35);
    Put(4, kArea, 1);
    Put(4, kEntry, 1);
    Put(4, kWorkers, 1);
    const u32 tile = kLitAreas + 300 + 2 * 228 + 3;
    for (const u32 beside : {tile - 1, tile + 1, tile - 228, tile + 228}) {
        Wr<u8>(beside, 2);
    }
    Wr<u8>(tile, 1);
    Wr<s32>(kLitHighest, 4);
    g_say.workshop = kJunk;
    g_say.storage = kJunk;
    g_say.receiver = kJunk | 1;
}

void HandFind()
{
    Scene();
    FindIs(9, "find: a building that takes the good 9");
    Check(g_made.size() == 3 && Called(0, kNeededFn, {0x3a, 5, 0, 0}) && Called(1, kNotNeededFn, {4, 0, 0, 0}) &&
              Called(2, kAcceptFn, {4, 2, 0, 0}),
          "the workers needed, the goods wanted, the question 2");
    Put(4, kState, 2);
    FindIs(9, "find: any state but 0");
    Put(4, kArea, 2);
    FindIs(kNone, "find: it is in another area");
    Scene();
    Put(4, kWorkers, 0);
    FindIs(kNone, "find: it has no workers");
    Put(4, kKind, 0x84);
    FindIs(kNone, "find: the kind 0x84, 0x4200f0 says no");
    g_say.science = true;
    g_say.notNeeded = 1;
    FindIs(9, "find: the kind 0x84 without workers, though its goods are not wanted");
    Scene();
    g_say.notNeeded = 0x100;
    FindIs(kNone, "find: goods not wanted, the whole of eax");

    // The good 0x11.
    Scene();
    g_say.science = true;
    g_say.taker = 0;
    Put(3, kGood, 0x11);
    Put(4, kKind, 0x88);
    Put(4, kByte44, 0x80);
    Put(4, kFigureOut, 0x100);
    FindIs(0x11, "find: the good 0x11, the kind 0x88 with a figure out");
    Check(g_made.size() == 3, "0x48a880 is not asked");
    Put(4, kFlags, 0x9f);
    FindIs(0x11, "find: every flag but 0x60");
    Put(4, kFlags, 0x20);
    FindIs(kNone, "find: the flag 0x20");
    Put(4, kFlags, 0x40);
    FindIs(kNone, "find: the flag 0x40");
    Put(4, kFlags, 0);
    Put(4, kFigureOut, 0);
    FindIs(kNone, "find: no figure out");
    Put(4, kFigureOut, 1);
    Put(4, kByte44, 0);
    FindIs(kNone, "find: its +0x44 is 0");
    Put(4, kKind, 0x84);
    Put(4, kFigureOut, 0);
    FindIs(0x11, "find: the kind 0x84 needs neither");
    g_say.science = false;
    g_say.taker = -1;
    Put(4, kKind, 0x88);
    Put(4, kByte44, 1);
    Put(4, kFigureOut, 1);
    FindIs(kNone, "find: the good 0x11 without 0x4200f0's yes has no number to ask for");

    Scene();
    Wr<u32>(kLitStopped + 4 * 9, 0x100);
    FindIs(kNone, "find: a good that stands still");
    Scene();
    Put(3, kLoads, 0);
    FindIs(kNone, "find: an empty space");
    Put(3, kLoads, -1);
    FindIs(kNone, "find: a space with less than nothing");

    // How many spaces are looked at.
    bool ok = true;
    for (const s32 kind : {0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f}) {
        const bool more = kind == 0x3d || kind == 0x3e;
        for (const s32 number : {1, 8, 9, 15, 16}) {
            Scene();
            Put(2, kKind, kind);
            Put(2, kMain, 5);
            Put(5, kWorkers, 5);
            Put(2, kNext, 101);
            for (s32 n = 101; n < 120; ++n) {
                Put(n, kGood, 9);
                Put(n, kLoads, n == 100 + number);
                Put(n, kNext, n + 1);
            }
            const u32 want = number <= (more ? 15 : 8) ? 9 : kNone;
            ok = Find(2, nullptr, &want) && ok;
        }
    }
    Check(ok, "find: 8 spaces, 15 for the kinds 0x3d and 0x3e: the first, the last and the one after");
    Scene();
    Put(2, kNext, 0);
    Put(0, kNext, 3);
    FindIs(9, "find: a step to 0 is passed over, the next goes on from there");
    Put(2, kNext, -1);
    Put(-1, kNext, 3);
    Put(-1, kGood, 12);
    Put(-1, kLoads, 1);
    FindIs(9, "find: a step to -1 the same");
    Scene();
    Put(2, kNext, 4001);
    Put(4001, kGood, 12);
    Put(4001, kLoads, 1);
    FindIs(12, "find: a space's number is not checked");

    // The share of the workers.
    Scene();
    g_say.needed = 500;
    FindIs(9, "find: 5 workers of 500 are 1 in a hundred");
    g_say.needed = 501;
    FindIs(kNone, "find: 5 workers of 501 are 0");
    g_say.needed = 0;
    FindIs(kNone, "find: no workers needed");
    g_say.needed = -500;
    FindIs(kNone, "find: less than none needed");
    g_say.needed = 5;
    Put(2, kWorkers, -5);
    FindIs(9, "find: a share below 0 is not 0");
    Put(2, kWorkers, 5);
    Put(2, kByteDa, 0x80);
    FindIs(kNone, "find: its +0xda is not 0");
    Check(g_made.empty(), "nothing is asked");
    Scene();
    Put(2, kKind, 0x3d);
    Put(2, kWorkers, 0);
    Put(2, kByteDa, 1);
    Put(2, kMain, 5);
    Put(5, kKind, 0x99);
    Put(5, kWorkers, 500);
    FindIs(9, "find: the kind 0x3d, 5 needed for 500 there; its own workers and +0xda do not count");
    Check(Called(0, kNeededFn, {0x99, 5, 0, 0}), "asked for its main building's kind");
    Put(5, kWorkers, 501);
    FindIs(kNone, "find: 5 needed for 501 there");
    Put(5, kWorkers, -500);
    FindIs(9, "find: 5 needed for -500 there");
    g_say.needed = 0;
    FindIs(kNone, "find: none needed for -500 there");
    g_say.needed = 5;
    Put(5, kWorkers, 0);
    FindIs(kNone, "find: no workers in the main building");
    Check(g_made.size() == 1, "found out only after the number needed was asked");

    // The first and the last building.
    Scene();
    Wr<s32>(kLitHighest, 3);
    FindIs(kNone, "find: the highest building in use is the one before");
    Wr<s32>(kLitHighest, 0);
    FindIs(kNone, "find: no building");
    Wr<s32>(kLitHighest, -1);
    FindIs(kNone, "find: less than no building");
    Scene();
    std::memcpy(Mem(Bld(3999, 0)), Mem(Bld(4, 0)), kLitSize);
    std::memcpy(Mem(Bld(1, 0)), Mem(Bld(4, 0)), kLitSize);
    Put(4, kState, 0);
    Wr<s32>(kLitHighest, 1);
    FindIs(9, "find: building 1");
    Put(1, kState, 0);
    Wr<s32>(kLitHighest, 3999);
    FindIs(9, "find: building 3999");
    Wr<s32>(kLitHighest, 3998);
    FindIs(kNone, "find: not looked at any more");

    // The first building decides, not the first space.
    Scene();
    Put(3, kGood, 0x11);
    Put(3, kNext, 6);
    Put(6, kGood, 9);
    Put(6, kLoads, 1);
    std::memcpy(Mem(Bld(5, 0)), Mem(Bld(4, 0)), kLitSize);
    Put(5, kKind, 0x84);
    g_say.science = true;
    Wr<s32>(kLitHighest, 5);
    FindIs(9, "find: building 4 takes the second space's good, building 5 would take the first's");
    Put(4, kState, 0);
    FindIs(0x11, "find: building 5 alone");

    Scene();
    Put(2, kRoadX, -3);
    Put(2, kRoadY, -1);
    FindIs(kNone, "find: coordinates below 0, a tile in area 0");
    Wr<u8>(kLitAreas + 300 - 228 - 3, 1);
    FindIs(9, "find: the same in area 1");
    // The grid does not move: a tile so far before it that it lies where the buildings were is read there.
    Put(2, kRoadX, 3);
    Put(2, kRoadY, -10000);
    const u32 distant = 0xc4f288 + 300 + 3 - 2280000;
    Check(distant > kLitBuildings && distant < kLitEnd, "a tile where the buildings were");
    Wr<u8>(distant, 1);
    FindIs(9, "find: the area is read where the original reads it");
    Wr<u8>(distant, 0);
}

void HandWorkshop()
{
    Scene();
    Wr<s32>(kLitHighest, 0x104);
    WorkshopIs(kJunk | 1, "workshop: a building that takes the good 9");
    Check(g_made.size() == 2 && Called(0, kNotNeededFn, {4, 0, 0, 0}) && Called(1, kAcceptFn, {4, 2, 0, 0}),
          "the goods wanted, then the question 2");
    Wr<u32>(kLitStopped + 4 * 9, 1);
    WorkshopIs(kJunk | 1, "workshop: a good that stands still is not told apart");
    WorkshopIs(0x100, "workshop: it is left out", 9, 1, 4);
    WorkshopIs(0x100, "workshop: another area", 9, 2);
    WorkshopIs(0x100, "workshop: the area is all 32 bits of the argument", 9, 0x101);
    g_say.taker = 0;
    WorkshopIs(0x100, "workshop: it takes nothing");
    g_say.taker = -1;
    g_say.notNeeded = 0x100;
    WorkshopIs(0x100, "workshop: goods not wanted, the whole of eax");
    g_say.notNeeded = 0;
    Put(4, kState, 2);
    WorkshopIs(0x100, "workshop: only the state 1");
    Put(4, kState, 1);
    Put(4, kEntry, 0);
    WorkshopIs(0x100, "workshop: not on a road");
    Put(4, kEntry, -1);
    WorkshopIs(0x100, "workshop: a road tile below 0");
    Check(g_made.empty(), "nothing is asked");
    Put(4, kEntry, 0x100);
    Put(4, kWorkers, 0x100);
    WorkshopIs(kJunk | 1, "workshop: both are words");
    Put(4, kWorkers, 0);
    WorkshopIs(0x100, "workshop: no workers");
    Check(g_made.size() == 1, "found out only after the goods wanted were asked");
    Put(4, kWorkers, 1);
    g_say.science = true;
    Put(4, kKind, 0x84);
    WorkshopIs(0x100, "workshop: the kind 0x84 is none of them");
    Put(4, kKind, 0x25);
    WorkshopIs(0x100, "workshop: the kind 0x25 neither");
    Check(Rd<u32>(kLitCity) != 0x77, "but it was asked about, and the city's number was looked up");
    Scene();
    Put(4, kArea, 0x81);
    WorkshopIs(kJunk | 1, "workshop: the area's byte has no sign", 9, 0x81);
    WorkshopIs(0, "workshop: the area -127", 9, -127);
    g_say.question = -1;
    Put(4, kArea, 1);
    WorkshopIs(kJunk | 1, "workshop: a good without a number is asked for as -1", 8);

    Scene();
    Wr<s32>(kLitHighest, 0);
    WorkshopIs(0, "workshop: no building");
    Wr<u32>(kLitHighest, 0x80000000);
    WorkshopIs(0x80000000, "workshop: the highest building's number stays above al");
    Wr<u32>(kLitHighest, 0xffffffff);
    WorkshopIs(0xffffff00, "workshop: -1 the same");
    Scene();
    std::memcpy(Mem(Bld(3999, 0)), Mem(Bld(4, 0)), kLitSize);
    std::memcpy(Mem(Bld(1, 0)), Mem(Bld(4, 0)), kLitSize);
    Put(4, kState, 0);
    Wr<s32>(kLitHighest, 1);
    WorkshopIs(kJunk | 1, "workshop: building 1");
    WorkshopIs(0, "workshop: building 1 left out", 9, 1, 1);
    Wr<s32>(kLitHighest, 3999);
    WorkshopIs(kJunk | 1, "workshop: building 3999", 9, 1, 1);
    Put(1, kState, 0);
    WorkshopIs(0xf00, "workshop: building 3999 left out", 9, 1, 3999);
    Wr<s32>(kLitHighest, 3998);
    WorkshopIs(0xf00, "workshop: not looked at any more", 9, 1, 1);
}

void HandOthers()
{
    Scene();
    u32 want = 0x12345601;
    g_say.workshop = 0x12345680;
    Receiver(9, 400, 1, 2, "receiver: a workshop", &want);
    Check(g_made.size() == 1 && Called(0, kWorkshopFn, {9, 1, 2, 0}), "no storage is asked");
    g_say.workshop = 0x12345600;
    g_say.storage = 0xabcdef80;
    want = 0xabcdef01;
    Receiver(9, 400, 1, 2, "receiver: only a storage", &want);
    Check(g_made.size() == 2 && Called(1, kStorageFn, {9, 400, 1, 2}), "all four arguments go to it");
    g_say.storage = 0xabcdef00;
    want = 0xabcdef00;
    Receiver(9, 400, 1, 2, "receiver: nobody", &want);

    Scene();
    CanSendIs(9, "can send: some there, taken elsewhere");
    Check(g_made.size() == 3 && Called(0, kNeededFn, {0x3a, 5, 0, 0}) && Called(1, kLoadsFn, {2, 9, 0, 0}) &&
              Called(2, kReceiverFn, {9, 400, 1, 2}),
          "400 of it, in its own area, itself left out");
    Put(2, kArea, 0x81);
    CanSendIs(9, "can send: area 0x81");
    Check(Called(2, kReceiverFn, {9, 400, 0x81, 2}), "the area's byte has no sign");
    g_say.receiver = 0x100;
    CanSendIs(kNone, "can send: nobody takes it, only al");
    g_say.receiver = 0x80;
    Wr<u32>(kLitStopped + 4 * 9, 0x100);
    CanSendIs(kNone, "can send: the good stands still");
    Check(g_made.size() == 2, "nobody is asked");
    CanSendIs(10, "can send: another good does not", 2, 10);
    g_say.loads = 0;
    CanSendIs(kNone, "can send: none there", 2, 10);
    g_say.loads = I(0x80000000u);
    CanSendIs(kNone, "can send: less than none there", 2, 10);
    Scene();
    g_say.needed = 500;
    CanSendIs(9, "can send: 5 workers of 500");
    g_say.needed = 501;
    CanSendIs(kNone, "can send: 5 workers of 501");
    g_say.needed = 0;
    CanSendIs(kNone, "can send: no workers needed");
    g_say.needed = 5;
    Put(2, kByteDa, 1);
    CanSendIs(kNone, "can send: its +0xda is not 0");
    Check(g_made.empty(), "nothing is asked");
    Put(2, kKind, 0x3d);
    Put(2, kWorkers, 0);
    Put(2, kMain, 5);
    Put(5, kKind, 0x99);
    Put(5, kWorkers, 500);
    CanSendIs(9, "can send: the kind 0x3d, 5 needed for 500 there");
    Check(Called(0, kNeededFn, {0x99, 5, 0, 0}), "asked for its main building's kind");
    Put(5, kWorkers, 501);
    CanSendIs(kNone, "can send: 5 needed for 501 there");
    Put(5, kWorkers, 0);
    CanSendIs(kNone, "can send: no workers in the main building");
    Scene();
    for (const s32 n : {-1, 0, 1, 3999}) {
        std::memcpy(Mem(Bld(n, 0)), Mem(Bld(2, 0)), kLitSize);
    }
    CanSendIs(kNone, "can send: building 0", 0);
    Check(g_made.size() == 1, "only its workers were asked for");
    CanSendIs(kNone, "can send: building -1", -1);
    CanSendIs(9, "can send: building 1", 1);
    CanSendIs(9, "can send: building 3999", 3999);
    // The table of the goods does not move either, and the good is not checked against it.
    constexpr u32 kOffset = 1000024;
    constexpr s32 kFarGood = -1514252;
    Check(kLitStopped + 4 * U(kFarGood) == kLitBuildings + kOffset, "a good where the buildings were");
    Wr<u32>(kPlace + kOffset, 5);
    Wr<u32>(kLitBuildings + kOffset, 0);
    CanSendIs(U(kFarGood), "can send: a good's number far below 0", 2, kFarGood);
    Wr<u32>(kPlace + kOffset, 0);
    Wr<u32>(kLitBuildings + kOffset, 5);
    CanSendIs(kNone, "can send: the same standing still", 2, kFarGood);
    Wr<u32>(kLitBuildings + kOffset, 0);

    g_say.added = 0xdeadbeef;
    want = 0xdeadbeef;
    Room(9, "room: whatever is counted", &want);
    Check(g_made.size() == 1 && Called(0, kAddFn, {9, 1000000, 0, 1}), "a million, all storages at once, only counted");
}

// What is read before a call and kept, and what is read again after it.
void HandReadAgain()
{
    Scene();
    Put(2, kWorkers, 0);
    g_say.then = {kNeededFn, 2, kWorkers, 5};
    FindIs(9, "find: the workers are read after the number needed");
    Put(2, kWorkers, 0); // a call leaves the memory changed
    CanSendIs(9, "can send: the same");
    Scene();
    Put(2, kKind, 0x3d);
    Put(2, kMain, 5);
    g_say.then = {kNeededFn, 5, kWorkers, 5};
    FindIs(kNone, "find: those of a main building before it");
    Put(5, kWorkers, 0);
    CanSendIs(kNone, "can send: the same");
    Scene();
    Put(3, kLoads, 0);
    for (s32 n = 101; n < 110; ++n) {
        Put(n, kNext, n + 1);
    }
    Put(2, kNext, 101);
    Put(109, kGood, 12);
    Put(109, kLoads, 1);
    FindIs(kNone, "find: a good in the ninth space");
    g_say.then = {kNotNeededFn, 2, kKind, 0x3e};
    FindIs(12, "find: the storage's kind is read again for the number of spaces");
    Scene();
    g_say.notNeeded = 1;
    g_say.then = {kNotNeededFn, 4, kKind, 0x84};
    FindIs(9, "find: the building's kind is read again when its goods are not wanted");
    Scene();
    g_say.then = {kAcceptFn, 3, kGood, 12};
    FindIs(12, "find: the answer is read from the space again");
    Scene();
    g_say.science = true;
    Put(3, kGood, 0x11);
    Put(4, kKind, 0x88);
    g_say.then = {kScienceFn, 4, kKind, 0x35};
    FindIs(0x11, "find: the kind 0x88 is looked for again after 0x4200f0");
    g_say.science = false;
    Put(4, kKind, 0x88);
    g_say.then = {kScienceFn, 3, kGood, 9};
    FindIs(9, "find: the good is read again after 0x4200f0");
    Scene();
    std::memcpy(Mem(Bld(5, 0)), Mem(Bld(4, 0)), kLitSize);
    g_say.taker = 5;
    FindIs(kNone, "find: building 5 is past the highest");
    WorkshopIs(0, "workshop: the same");
    g_say.then = {kAcceptFn, 0, kHighestField, 5};
    FindIs(9, "find: the highest building in use is read again");
    Wr<s32>(kLitHighest, 4);
    WorkshopIs(kJunk | 1, "workshop: the same");
    Scene();
    Put(4, kKind, 0x25);
    g_say.then = {kNotNeededFn, 4, kKind, 0xd4};
    WorkshopIs(kJunk | 1, "workshop: the kind is read after the goods wanted were asked");
    Scene();
    Put(4, kWorkers, 0);
    g_say.then = {kNotNeededFn, 4, kWorkers, 1};
    WorkshopIs(kJunk | 1, "workshop: the workers too");
    Scene();
    g_say.then = {kLoadsFn, 2, kArea, 2};
    CanSendIs(9, "can send: the area is read after the loads were asked");
    Check(Called(2, kReceiverFn, {9, 400, 2, 2}), "the new one is asked for");
}

// Every entry of the four jump tables, and past them.
void Tables()
{
    static constexpr s32 kNumbers[13] = {1, 0, 2, 3, 8, 4, 5, 6, 0, 0, 0, 7, 9}; // the goods 7 .. 19
    bool ok = true;
    for (s32 kind = 0x32; kind < 0xe0; ++kind) {
        const bool known =
            (kind >= 0x35 && kind <= 0x37) || kind == 0x85 || kind == 0x87 || kind == 0x88 || kind == 0xd4;
        for (const bool science : {false, true}) {
            Scene();
            g_say.science = science;
            Put(4, kKind, kind);
            const u32 want = known || (kind == 0x84 && science) ? 9 : kNone;
            ok = Find(2, nullptr, &want) && ok;
        }
        const u32 want = known ? kJunk | 1 : 0;
        ok = Workshop(9, 1, 2, nullptr, &want) && ok;
    }
    Check(ok, "every kind of building, in both tables");
    ok = true;
    for (s32 good = -1; good < 0x24; ++good) {
        const s32 number = good >= 7 && good <= 19 ? kNumbers[good - 7] : 0;
        Scene();
        Put(3, kGood, good);
        g_say.question = number; // no other is answered with yes
        u32 want = number ? U(good) : kNone;
        ok = Find(2, nullptr, &want) && ok;
        g_say.question = number ? number : -1;
        want = kJunk | 1;
        ok = Workshop(good, 1, 2, nullptr, &want) && ok;
    }
    Check(ok, "every good, in both tables");
}

void RandomBuildings()
{
    const auto fill = [](s32 n) {
        for (u32 at = 0; at < kLitSize; at += 4) { // what lies beside a field is not 0
            Wr<u32>(Bld(n, at), static_cast<u32>(g_rng()));
        }
        for (const u32 field : kFields) {
            Put(n, field, Value(field, static_cast<u32>(g_rng())));
        }
        Put(n, kRoadX, Rnd(-5, 40));
        Put(n, kRoadY, Rnd(-1, 50));
    };
    for (s32 n = -2; n < kFew; ++n) {
        fill(n);
    }
    for (s32 n = 3997; n <= 4001; ++n) {
        fill(n);
    }
    for (s32 good = -1; good < 0x24; ++good) {
        Wr<u32>(kLitStopped + 4 * U(good), OneIn(6) ? static_cast<u32>(g_rng()) : 0);
    }
    Wr<s32>(kLitHighest, OneIn(40) ? Pick({3998, 3999, 4001})
                                   : Pick({0, -1, 1, kFew - 1, kFew - 1, kFew - 1, Rnd(1, kFew - 1)}));
}
// A building as a storage, more often one that has workers.
s32 AStorage()
{
    const s32 n = OneIn(20) ? 3999 : Rnd(0, kFew - 1);
    Put(n, kKind, Pick({0x3a, 0x3b, 0x3c, 0x3d, 0x3d, 0x3e, 0x3f, 0x39}));
    if (!OneIn(4)) {
        Put(n, kWorkers, Pick({5, 20, 100}));
        Put(n, kNext, Rnd(1, kFew - 1));
    }
    return n;
}

void Random()
{
    MoveTable(false);
    Clean();
    for (u32 at = 0; at < 0x3000; ++at) {
        Wr<u8>(kLitAreas + at, static_cast<u8>(Value(kArea, static_cast<u32>(g_rng()))));
    }
    for (int round = 0; round < 700; ++round) {
        MoveTable(round / 50 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_say = Say{};
        g_say.byCase = true;
        g_say.science = !OneIn(3);
        RandomBuildings();
        g_change = OneIn(2);
        Find(AStorage());
        Find(AStorage());
        const auto good = [] { return Value(kGood, static_cast<u32>(g_rng())); };
        Workshop(good(), Value(kArea, static_cast<u32>(g_rng())) + (OneIn(8) ? 0x100 : 0), Rnd(0, kFew - 1));
        CanSend(OneIn(6) ? Pick({0, -1}) : AStorage(), good());
        g_change = false;
        if (OneIn(4)) {
            Receiver(good(), static_cast<int>(g_rng()), static_cast<int>(g_rng()), static_cast<int>(g_rng()));
        }
        if (OneIn(10)) {
            Room(static_cast<int>(g_rng()));
        }
    }
    MoveTable(false);
}

// The first bytes of the original's callees.
void CheckSites()
{
    struct Bytes {
        u32 address;
        u8 first[8];
    };
    static constexpr Bytes kBytes[] = {{kNeededFn, {0x56, 0x8b, 0x74, 0x24, 0x0c, 0x83, 0xfe, 0x06}},
                                       {kScienceFn, {0x8b, 0x0d, 0xe0, 0xa4, 0x6a, 0x00, 0xb8, 0x01}},
                                       {kNotNeededFn, {0x8b, 0x4c, 0x24, 0x04, 0x53, 0x56, 0xb3, 0x01}},
                                       {kAddFn, {0x83, 0xec, 0x08, 0xa1, 0xf8, 0xeb, 0x91, 0x00}}};
    bool ok = true;
    for (const Function &f : g_functions) {
        for (int k = 0; k < f.reg->calls.count; ++k) {
            const ri::Callee &c = f.reg->calls.list[k];
            if (c.kind == ri::CalleeKind::kOurs) {
                continue;
            }
            bool found = false;
            for (const Bytes &b : kBytes) {
                found = found || (b.address == c.site->address && std::memcmp(b.first, c.site->expect, 8) == 0);
            }
            ok = ok && found;
        }
    }
    Check(ok, "the first bytes of the callees that are still the original's");
}

} // namespace

int main()
{
    Begin(5);
    WriteJump(kNeededFn, reinterpret_cast<const void *>(&FakeNeeded));
    WriteJump(kScienceFn, reinterpret_cast<const void *>(&FakeScience));
    WriteJump(kNotNeededFn, reinterpret_cast<const void *>(&FakeNotNeeded));
    WriteJump(kAcceptFn, reinterpret_cast<const void *>(&FakeAccept));
    WriteJump(kWorkshopFn, reinterpret_cast<const void *>(&FakeWorkshop));
    WriteJump(kStorageFn, reinterpret_cast<const void *>(&FakeStorage));
    WriteJump(kReceiverFn, reinterpret_cast<const void *>(&FakeReceiver));
    WriteJump(kLoadsFn, reinterpret_cast<const void *>(&FakeLoads));
    WriteJump(kAddFn, reinterpret_cast<const void *>(&FakeAdd));
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl;
    const ri::Region city{kLitCity, 4}, unwritten{kLitUnwritten, 4};
    g_functions = {
        {&zr::kStorageFindGoodToSend, "storage_send_find", 0x48aac0, {0x83, 0xec, 0x10, 0x53, 0x55, 0x56, 0x57, 0x8b},
         C, 1, 79, {unwritten},
         {{kTwice, kNeededFn}, {kTwice, kScienceFn}, {kTwice, kNotNeededFn}, {kOurs, kAcceptFn}}},
        {&zr::kGoodsReceiverExists, "goods_receiver", 0x5b4440, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x8b, 0x74}, C, 4,
         2, {city, unwritten}, {{kOurs, kWorkshopFn}, {kOurs, kStorageFn}}},
        {&zr::kWorkshopReceiverExists, "workshop_receiver", 0x5b4480, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x55, 0x56},
         C, 3, 34, {city}, {{kTwice, kNotNeededFn}, {kOurs, kAcceptFn}}},
        {&zr::kStorageCanSendGood, "storage_can_send", 0x5b54d0, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x8d}, C, 2,
         18, {city, unwritten}, {{kTwice, kNeededFn}, {kOurs, kLoadsFn}, {kOurs, kReceiverFn}}},
        {&zr::kStoragesRoomForGood, "storages_room", 0x488a60, {0x8b, 0x44, 0x24, 0x04, 0x6a, 0x01, 0x6a, 0x00}, C, 1,
         0, {unwritten}, {{kTwice, kAddFn}}}};
    CheckRegistrations();
    CheckSites();
    // Where everything the cases use lies, before and after the move.
    g_parts = {{0x6ff000, 0x703000}, {0x811000, 0x813000}, {0x903000, 0x904000}, {0x91e000, 0x91f000},
               {0x92e000, 0x931000}, {0xa3f000, 0xa41000}, {0xc4f000, 0xc53000}, {0xda2000, 0xda3000},
               {0xfe9000, 0xfea000}};
    for (const bool there : {false, true}) {
        MoveTable(there);
        HandFind();
        HandWorkshop();
        HandOthers();
        HandReadAgain();
        Tables();
    }
    Random();
    return Finish();
}
