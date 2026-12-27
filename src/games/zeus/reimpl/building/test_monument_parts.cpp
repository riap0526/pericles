// Offline test of games/zeus/reimpl/building/monument_parts (0x534f60, 0x542610, 0x4ea3f0, 0x4ea450), against what the
// disassembly of Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no
// DLL). The test places its data at addresses it writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments, answer with bits above al set where only al is looked
// at, and write what the real ones may write. In half of the random cases they also change what the caller reads again
// after the call (a building's type and part number, the highest building in use), so that a value read too early or
// kept shows. Hand-written cases with literals (among them the oddities of the original: a sanctuary without an altar
// gets building 0's road tile, a part number is not checked against its layout, x may be written over the y that is
// read next); random buildings against a second model: eax, all of the memory, the calls, only declared bytes written,
// every branch mark reached. Half of the random cases have the building table at another place, its old place filled
// with rubbish. The number of parts is never below 1 for the walk over the monuments: with 0 the original never ends.
// This checks our code against our reading of the original; that it is the same as the original is shown by the
// comparison with the exe's own code and in the game.
#include "games/zeus/reimpl/building/monument_parts.h"
#include "games/zeus/reimpl/building/test_state_harness.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118, kLitCount = 4000;
constexpr u32 kLitEnd = kLitBuildings + kLitCount * kLitSize;
constexpr u32 kPlace = 0x700000; // where the building table goes in the moved cases
constexpr u32 kLitHighest = 0x91ebf8, kLitModels = 0xfe5100, kLitNote = 0xfe463c;
constexpr u32 kSanctuaryFn = 0x5344a0, kLiftsFn = 0x534d60, kPartsFn = 0x540020, kLayoutFn = 0x53c2c0;
constexpr u32 kEntranceFn = 0x546570, kAltarFn = 0x4ea390;
constexpr u32 kOut = 0x650000, kLayoutPlace = 0x661000;
constexpr s32 kFew = 45; // the first records, in use in the random cases; with them the last five

bool g_there = false;
u32 Bld(s32 n, u32 field)
{
    return (g_there ? kPlace : kLitBuildings) + static_cast<u32>(n) * kLitSize + field;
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

bool g_change = false; // they change what is read again after the call
int g_parts1 = 0;      // the number of parts they answer (0: by the type, 1 or more)
int g_least = 1;       // the least of those by the type
s32 g_subject = 0;     // the building whose part number they change
u32 g_layout = 0;      // the layout they answer
int g_entrance = -1;   // the part with an entrance (-1: by the part)
int g_altar = 0;       // the altar they answer

bool IsPyramid(s32 type)
{
    return type >= 0x64 && type <= 0x72;
}
void Note(u32 h, int building) // the part a model's object was last asked about
{
    Wr<s32>(kLitNote + 16 * (h % 170), building);
}
u16 AType(u32 h)
{
    static constexpr s16 kTypes[] = {0x53, 0x54, 0x62, 0x63, 0x64, 0x65, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 5, -1,
                                     static_cast<s16>(0x8064), 0x164};
    return static_cast<u16>(kTypes[h % 16]);
}
int __thiscall FakeSanctuary(void *self, int type)
{
    Record(kSanctuaryFn, Where(self), static_cast<u32>(type));
    const u32 h = Hash(static_cast<u32>(type), 31);
    bool is = (type >= 0x54 && type <= 0x62) || type == 0x75;
    if (g_change) {
        is = is != (h % 5 == 0);
        for (s32 n = 0; n < kFew; ++n) { // the one asked about is among them
            if (Rd<s16>(Bld(n, 0x10)) == type && (h >> 8) % 3 == 0) {
                Wr<u16>(Bld(n, 0x10), AType(h >> 12));
            }
        }
    }
    return static_cast<int>(AlIn(h, is ? 1 + (h >> 20) % 255 : 0));
}
int __thiscall FakeLifts(void *self, int building)
{
    Record(kLiftsFn, Where(self), static_cast<u32>(building));
    const u32 h = Hash(static_cast<u32>(building), 32);
    Wr<u8>(Bld(building, 0xb6), static_cast<u8>(h));
    Wr<u8>(Bld(building, 0xb7), static_cast<u8>(h >> 3));
    Wr<u32>(Bld(building, 0xb8), h * 7);
    Wr<u16>(Bld(building, 0xbe), static_cast<u16>(h >> 9));
    Note(h, building);
    if (g_change && h % 3 == 0) {
        Wr<u16>(Bld(building, 0x10), AType(h >> 12));
    }
    return static_cast<int>(h);
}
int __thiscall FakeParts(void *self, int type)
{
    Record(kPartsFn, Where(self), static_cast<u32>(type));
    const u32 h = Hash(static_cast<u32>(type), 33);
    if (g_change) {
        Wr<s32>(kLitHighest, std::min(Rd<s32>(kLitHighest), kFew - 2) + static_cast<s32>(h >> 8 & 1));
        Wr<u16>(Bld(g_subject, 0x12), static_cast<u16>(Rd<u16>(Bld(g_subject, 0x12)) + 1));
    }
    return g_parts1 ? g_parts1 : g_least + static_cast<int>(h % 7);
}
int __thiscall FakeLayout(void *self, int type)
{
    Record(kLayoutFn, Where(self), static_cast<u32>(type));
    if (g_change) {
        Wr<u16>(Bld(g_subject, 0x12), static_cast<u16>(Rd<u16>(Bld(g_subject, 0x12)) + 1));
    }
    return static_cast<int>(g_layout);
}
int __thiscall FakeEntrance(void *self, int building)
{
    Record(kEntranceFn, Where(self), static_cast<u32>(building));
    const u32 h = Hash(static_cast<u32>(building), 34);
    Note(h, building);
    const bool is = g_entrance >= 0 ? building == g_entrance : h % 6 == 0;
    return static_cast<int>(AlIn(h | 0x100, is ? 1 + (h >> 20) % 255 : 0));
}
int __cdecl FakeAltar(int building)
{
    Record(kAltarFn, 0, static_cast<u32>(building));
    Note(Hash(static_cast<u32>(building), 35), building);
    return g_altar;
}

// --- the models

int ModelTick(u32 at)
{
    void *self = Self(at);
    for (s32 n = 1; n <= Rd<s32>(kLitHighest);) {
        int step = 1;
        if (Rd<u8>(Bld(n, 0)) == 1) {
            const s32 type = Rd<s16>(Bld(n, 0x10));
            if ((FakeSanctuary(self, type) & 0xff) || IsPyramid(type)) {
                if (IsPyramid(Rd<s16>(Bld(n, 0x10)))) {
                    FakeLifts(self, n);
                }
                step = FakeParts(self, Rd<s16>(Bld(n, 0x10)));
            }
        }
        n += step;
    }
    return Rd<s32>(kLitHighest);
}

int ModelIs5Or6d(int building)
{
    const u32 layout = static_cast<u32>(FakeLayout(Self(kLitModels), Rd<s16>(Bld(building, 0x10))));
    if (!layout) {
        return 0;
    }
    const u32 model = Rd<u32>(layout + static_cast<u32>(72 * Rd<s16>(Bld(building, 0x12))) + 8);
    return static_cast<int>(AlIn(model, model == 5 || model == 0x6d));
}

int ModelEntrance(int building)
{
    void *models = Self(kLitModels);
    const int parts = FakeParts(models, Rd<s16>(Bld(building, 0x10)));
    const int first = building - Rd<s16>(Bld(building, 0x12));
    for (int k = 0; k < parts; ++k) {
        if (FakeEntrance(models, first + k) & 0xff) {
            return first + k;
        }
    }
    return 0;
}

int ModelRoadTile(int building, u32 x, u32 y)
{
    const int altar = FakeAltar(building);
    Wr<s32>(x, Rd<s16>(Bld(altar, 0x26)));
    Wr<s32>(y, Rd<s16>(Bld(altar, 0x28)));
    return static_cast<int>(AlIn(y, 1));
}

// --- one call each

enum { kTick, kIs5Or6d, kEntrance, kRoadTile };

// What a fake writes besides what the registration names: the table's fields at its new place, and the changes.
std::vector<ri::Region> Extra()
{
    std::vector<ri::Region> v;
    if (g_there) {
        v.push_back({kPlace + 0xb6, 6, kLitSize, kLitCount});
        v.push_back({kPlace + 0xbe, 2, kLitSize, kLitCount});
    }
    if (g_change) {
        v.push_back({Bld(0, 0x10), 4, kLitSize, kLitCount});
        v.push_back({kLitHighest, 4});
    }
    return v;
}
bool Tick(u32 self, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kTick, [=] { return zr::MonumentsTick(Self(self)); }, [=](u32) { return ModelTick(self); }, what,
                   want, Extra());
}
bool Is5Or6d(int building, const char *what = nullptr, const u32 *want = nullptr)
{
    g_subject = building;
    return Compare(kIs5Or6d, [=] { return zr::MonumentPartIs5Or6d(Self(kNoSelf), building); },
                   [=](u32) { return ModelIs5Or6d(building); }, what, want, Extra());
}
bool Entrance(int building, const char *what = nullptr, const u32 *want = nullptr)
{
    g_subject = building;
    return Compare(kEntrance, [=] { return zr::SanctuaryEntrancePart(building); },
                   [=](u32) { return ModelEntrance(building); }, what, want, Extra());
}
bool RoadTile(int building, u32 x, u32 y, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(
        kRoadTile,
        [=] { return zr::SanctuaryAltarRoadTile(building, static_cast<int *>(Self(x)), static_cast<int *>(Self(y))); },
        [=](u32) { return ModelRoadTile(building, x, y); }, what, want, {{x, 4}, {y, 4}});
}

// --- the cases

void Put(s32 n, u8 state, u16 type, s16 part = 0)
{
    Wr<u8>(Bld(n, 0), state);
    Wr<u16>(Bld(n, 0x10), type);
    Wr<s16>(Bld(n, 0x12), part);
}
bool Called(const std::vector<Made> &calls)
{
    return g_made == calls;
}

void Hand()
{
    // The walk: nothing in use, then monuments of three parts among other buildings.
    u32 want = 0;
    Put(0, 1, 0x64);
    Put(1, 1, 0x64);
    Wr<s32>(kLitHighest, 0);
    Tick(kLitModels, "no buildings", &want);
    Check(g_made.empty(), "nothing asked");
    Wr<s32>(kLitHighest, -1);
    want = 0xffffffffu;
    Tick(kLitModels, "the highest building is -1", &want);
    g_parts1 = 3;
    Put(2, 1, 0x64, 1);
    Put(3, 1, 0x64, 2);
    Put(4, 1, 5);
    Put(5, 0, 0x64);
    Put(6, 1, 0x72);
    Put(9, 1, 0x54);
    Put(12, 1, 0x73);
    Put(13, 1, 0x63);
    Put(14, 2, 0x64);
    Put(15, 1, 0x64);
    Wr<s32>(kLitHighest, 14);
    want = 14;
    Tick(0x12345678, "monuments of three parts", &want);
    const u32 self = 0x12345678;
    Check(Called({{kSanctuaryFn, self, {0x64}}, {kLiftsFn, self, {1}}, {kPartsFn, self, {0x64}},
                  {kSanctuaryFn, self, {5}}, {kSanctuaryFn, self, {0x72}}, {kLiftsFn, self, {6}},
                  {kPartsFn, self, {0x72}}, {kSanctuaryFn, self, {0x54}}, {kPartsFn, self, {0x54}},
                  {kSanctuaryFn, self, {0x73}}, {kSanctuaryFn, self, {0x63}}}),
          "the first parts 1, 6 and 9, no lifts for the type 0x54, nothing for 5 (not in use), 14 and 15");
    std::memset(Mem(Bld(1, 0)), 0, 15 * kLitSize);
    Put(3999, 1, 0x72);
    Wr<s32>(kLitHighest, 3999);
    want = 3999;
    Tick(kLitModels, "one monument, the last record", &want);
    Check(g_made.size() == 3 && g_made[1] == Made{kLiftsFn, kLitModels, {3999}}, "its lifts, once");

    // The model of a part.
    g_layout = kLayoutPlace;
    const auto part = [&](s32 building, s16 number, u32 model, u32 answer, const char *what) {
        Put(building, 0, 0x64, number);
        Wr<u32>(kLayoutPlace + static_cast<u32>(number * 0x48) + 8, model);
        Is5Or6d(building, what, &answer);
        Check(Called({{kLayoutFn, 0xfe5100, {0x64}}}), "its type's layout asked for");
    };
    part(1, 0, 5, 1, "the model 5");
    part(2, 3, 0x6d, 1, "the model 0x6d");
    part(2, 4, 4, 0, "the model 4");
    part(2, 5, 6, 0, "the model 6");
    part(2, 6, 0x6c, 0, "the model 0x6c");
    part(2, 7, 0x6e, 0, "the model 0x6e");
    part(3999, 8, 0x105, 0x100, "0x105: only al is 0");
    part(3, 9, 0x1006d, 0x10000, "0x1006d");
    part(3, -1, 5, 1, "the part -1, before the layout's first");
    part(3, 500, 0x6d, 1, "the part 500");
    g_layout = 0;
    want = 0;
    Is5Or6d(1, "a type without a layout", &want);

    // The part with the entrance: of building 10, the third of four parts, 8 .. 11.
    Put(10, 1, 0x54, 2);
    g_parts1 = 4;
    g_entrance = 9;
    want = 9;
    Entrance(10, "the second part has the entrance", &want);
    Check(Called({{kPartsFn, 0xfe5100, {0x54}}, {kEntranceFn, 0xfe5100, {8}}, {kEntranceFn, 0xfe5100, {9}}}),
          "the parts 8 and 9 asked");
    g_entrance = 11;
    want = 11;
    Entrance(10, "the last part", &want);
    g_entrance = 12;
    want = 0;
    Entrance(10, "none of the four", &want);
    Check(g_made.size() == 5 && g_made[4].args[0] == 11, "all four asked, none after them");
    g_parts1 = -1;
    g_entrance = 8;
    Entrance(10, "fewer than no parts", &want);
    Check(g_made.size() == 1, "none asked");

    // The altar's road tile. eax is the address of y with al 1: x and y lie 256 bytes or more apart, so that the
    // address of x would show in the bytes above al.
    Put(7, 1, 0x54);
    Wr<s16>(Bld(7, 0x26), -3);
    Wr<s16>(Bld(7, 0x28), 0x7fff);
    g_altar = 7;
    want = 0x650201;
    RoadTile(5, 0x650100, 0x6502fc, "the altar is building 7, y after x", &want);
    Check(Rd<s32>(0x650100) == -3 && Rd<s32>(0x6502fc) == 0x7fff && Called({{kAltarFn, 0, {5}}}), "(-3, 32767)");
    RoadTile(5, 0x6507f0, 0x650204, "y before x", &want);
    want = 0x650101;
    RoadTile(5, Bld(7, 0x28), 0x650100, "x written over the altar's y", &want);
    Check(Rd<s32>(0x650100) == -3, "that y is read");
    g_altar = 0;
    Wr<s16>(Bld(0, 0x26), 0x11);
    Wr<s16>(Bld(0, 0x28), 0x22);
    RoadTile(5, 0x650404, 0x650100, "no altar", &want);
    Check(Rd<s32>(0x650404) == 0x11 && Rd<s32>(0x650100) == 0x22, "building 0's road tile");
}

void RandomBuildings()
{
    const auto one = [](s32 n) {
        Fill(Bld(n, 0), kLitSize);
        Put(n, static_cast<u8>(Pick({0, 1, 1, 1, 1, 2, 0x81, 0xff})), AType(static_cast<u32>(g_rng())),
            static_cast<s16>(Pick({0, 0, 1, 2, 6, -1, Rnd(-3, 30)})));
    };
    for (s32 n = 0; n < kFew; ++n) {
        one(n);
    }
    for (s32 n = 3995; n < 4000; ++n) {
        one(n);
    }
}
int ABuilding()
{
    return Pick({1, 1, 0, Rnd(2, kFew - 1), Rnd(2, kFew - 1), 3998, 3999});
}

void Random()
{
    g_parts = {{0x650000, 0x651000}, {kPlace, kPlace + 0x4000},  {kPlace + 0x111000, kPlace + 0x112000},
               {0x91e000, 0x91f000}, {0x92e000, 0x932000},       {0xa3f000, 0xa40000},
               {0xfe4000, 0xfe6000}};
    std::memset(Mem(Bld(1, 0)), 0, 3999 * kLitSize);
    g_entrance = -1;
    for (int round = 0; round < 600; ++round) {
        MoveTable(round / 100 % 2 != 0);
        g_salt = static_cast<u32>(g_rng());
        g_change = OneIn(2);
        RandomBuildings();

        g_parts1 = OneIn(6) ? Pick({1, 60}) : 0;
        g_least = 1;
        Wr<s32>(kLitHighest, Pick({-1, 0, 1, 2, Rnd(3, kFew - 1), Rnd(3, kFew - 1), kFew - 1, 3995, 3998, 3999}));
        g_subject = ABuilding();
        Tick(OneIn(2) ? kLitModels : static_cast<u32>(g_rng()));

        g_parts1 = 0;
        g_least = Pick({-1, 0, 1, 5});
        Entrance(ABuilding());

        const int building = ABuilding();
        // Also a layout where the table was: that address is not the table's any more.
        g_layout = OneIn(6) ? 0 : (g_there && OneIn(3) ? kLitBuildings + 0x1000 : kLayoutPlace);
        if (g_layout) {
            const u32 at = g_layout + static_cast<u32>(0x48 * (Rd<s16>(Bld(building, 0x12)) + g_change)) + 8;
            Wr<u32>(at, static_cast<u32>(Pick({5, 5, 0x6d, 0x6d, 4, 6, 0x6c, 0x6e, 0x105, 0x16d, 0,
                                               static_cast<int>(g_rng())})));
        }
        Is5Or6d(building);

        g_altar = ABuilding();
        const u32 x = kOut + static_cast<u32>(Rnd(0, 0x7f0)), y = kOut + 0x800 + static_cast<u32>(Rnd(0, 0x7f0));
        switch (Rnd(0, 7)) {
        case 0: RoadTile(ABuilding(), x, x); break;
        case 1: RoadTile(ABuilding(), Bld(g_altar, 0x28), y); break;
        case 2: RoadTile(ABuilding(), x, Bld(g_altar, 0x26)); break;
        case 3: RoadTile(ABuilding(), kLitBuildings + 5 * kLitSize + 0x26, y); break; // its old place, when it moved
        default: RoadTile(static_cast<int>(g_rng()), x, y); break;
        }
    }
    MoveTable(false);
}

} // namespace

int main()
{
    Begin(4);
    WriteJump(kSanctuaryFn, reinterpret_cast<const void *>(&FakeSanctuary));
    WriteJump(kLiftsFn, reinterpret_cast<const void *>(&FakeLifts));
    WriteJump(kPartsFn, reinterpret_cast<const void *>(&FakeParts));
    WriteJump(kLayoutFn, reinterpret_cast<const void *>(&FakeLayout));
    WriteJump(kEntranceFn, reinterpret_cast<const void *>(&FakeEntrance));
    WriteJump(kAltarFn, reinterpret_cast<const void *>(&FakeAltar));
    constexpr auto kOurs = ri::CalleeKind::kOurs, kTwice = ri::CalleeKind::kTwice;
    constexpr auto C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::Region note{kLitNote, 4, 16, 170}, unwritten{0x91ea0c, 4};
    g_functions = {
        {&zr::kMonumentsTick, "monuments_tick", 0x534f60, {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x57, 0xbf}, T, 0, 16,
         {{0x92e70e, 6, 0x118, 4000}, {0x92e716, 2, 0x118, 4000}, note, unwritten},
         {{kTwice, kSanctuaryFn}, {kTwice, kLiftsFn}, {kOurs, kPartsFn}}},
        {&zr::kMonumentPartIs5Or6d, "monument_5_6d", 0x542610, {0x8b, 0x4c, 0x24, 0x04, 0x56, 0x8d, 0x04, 0xcd}, T, 1,
         6, {unwritten}, {{kOurs, kLayoutFn}}},
        {&zr::kSanctuaryEntrancePart, "sanct_entrance", 0x4ea3f0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x8d, 0x04}, C,
         1, 6, {note, unwritten}, {{kOurs, kPartsFn}, {kTwice, kEntranceFn}}},
        {&zr::kSanctuaryAltarRoadTile, "altar_road_tile", 0x4ea450, {0x8b, 0x44, 0x24, 0x04, 0x50, 0xe8, 0x36, 0xff},
         C, 3, 0, {note, unwritten}, {{kOurs, kAltarFn}}}};
    CheckRegistrations();
    Hand();
    Random();
    return Finish();
}
