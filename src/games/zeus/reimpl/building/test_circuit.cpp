// Offline test of games/zeus/reimpl/building/circuit (0x56f180, 0x56f270), building/harvest (0x4a9aa0, 0x4a9b00) and
// building/two_part (0x5b02e0, 0x5b04f0, 0x5b0590), against what the disassembly of Zeus.exe 2.1.4.0 says they do, on a
// copy of the game's address range with fake callees (no game, no DLL). The test places its data at addresses it
// writes as literals, not the implementation's constants.
//
// The callees are fakes that record this and their arguments, answer with bits above al set where only al is looked at,
// and write what the real ones may write. Hand-written cases with literals; random states against a second model: eax,
// all of the copy's memory, the calls, only declared bytes written, every branch mark reached. This checks our code
// against our reading of the original; that it is the same as the original is shown by the comparison with the exe's
// own code and in the game.
#include "games/zeus/reimpl/building/circuit.h"
#include "games/zeus/reimpl/building/harvest.h"
#include "games/zeus/reimpl/building/test_state_harness.h"
#include "games/zeus/reimpl/building/two_part.h"

namespace {

using namespace state_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitBuildings = 0x92e658, kLitSize = 0x118;
constexpr u32 kLitHighest = 0x91ebf8, kLitGrid = 0xd26e98, kLitTerrain = 0xcce128, kLitStart = 0xda2f80;
constexpr u32 kLitParts = 0x782f18, kLitFirst = 0xfe93c8, kLitKept = 0xfe6a5c, kLitRing = 0xff80d0;
constexpr u32 kLitDirections = 0x5e48e0, kLitRows = 0x6429e8, kLitMonths = 0x5d9288, kLitCrops = 0xdb68aa;
constexpr u32 kLitMonth = 0x91ec08, kLitDay = 0x91ec0c, kLitRects = 0x5e4958;
constexpr u32 kLitModeFn = 0x56f0d0, kLitWalkFn = 0x56f180, kLitMarkFn = 0x4a9b00, kLitFieldFn = 0x4ab100;
constexpr u32 kLitFarmFn = 0x4a9680, kLitMainFn = 0x49b920, kLitRoadFn = 0x5b0600;

u32 Bld(int n, u32 field)
{
    return kLitBuildings + static_cast<u32>(n) * kLitSize + field;
}
s32 Word(u32 a)
{
    return Rd<s16>(a);
}

// --- the callees

u32 g_walkAnswer = 0, g_walkWrong = 0;
int g_mainAnswer = 0; // 0: the building itself
u32 g_roadAnswer = 0;

// The direction is the mode (0 .. 7), with a bit above al for the odd ones (the test's table has both).
int __cdecl FakeMode(int a, int mode)
{
    Record(kLitModeFn, 0, static_cast<u32>(a), static_cast<u32>(mode));
    return (mode & 7) | ((mode & 1) << 8);
}
int __thiscall FakeWalk(void *self)
{
    Record(kLitWalkFn, Where(self));
    Wr<u8>(Where(self) + 4, static_cast<u8>(g_walkWrong));
    return static_cast<int>(g_walkAnswer);
}
int __thiscall FakeMark(void *self, int crop)
{
    Record(kLitMarkFn, Where(self), static_cast<u32>(crop));
    Wr<u8>(Bld(crop + 1, 0xb7), static_cast<u8>(Rd<u8>(Bld(crop + 1, 0xb7)) ^ 0x80u));
    return static_cast<int>(Hash(static_cast<u32>(crop), 5));
}
bool Field(s32 type)
{
    return type >= 0x1f && type <= 0x21;
}
int __thiscall FakeField(void *self, int b)
{
    Record(kLitFieldFn, Where(self), static_cast<u32>(b));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(b), 6), Field(Word(Bld(b, 0x10))) ? 1 : 0));
}
int __thiscall FakeFarm(void *self, int b)
{
    Record(kLitFarmFn, Where(self), static_cast<u32>(b));
    const s32 type = Word(Bld(b, 0x10));
    const bool farm = Field(type) || type == 0x23 || type == 0x24 || type == 0xd9;
    return static_cast<int>(AlIn(Hash(static_cast<u32>(b), 7), farm ? 1 : 0));
}
int __cdecl FakeMain(int b)
{
    Record(kLitMainFn, 0, static_cast<u32>(b));
    return g_mainAnswer ? g_mainAnswer : b;
}
int __cdecl FakeRoad(int x, int y, int direction)
{
    Record(kLitRoadFn, 0, static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(direction));
    if (g_roadAnswer) { // a tile of the map in the low words, and bits above them that the caller must not keep
        Wr<u32>(0xf13940, Hash(static_cast<u32>(x), 8) & 0xffff007fu);
        Wr<u32>(0xf13944, Hash(static_cast<u32>(y), 9) & 0xffff007fu);
    }
    return static_cast<int>(g_roadAnswer);
}

// --- the models

// The parts met one after the other; what is left of the steps decides first.
int ModelWalk(u32 self)
{
    Wr<u8>(self + 4, 0);
    const s32 first = Rd<s32>(kLitFirst);
    s32 here = first, parts = 0;
    int direction = FakeMode(-1, Word(Bld(first, 0x12)));
    for (s32 left = Rd<s32>(kLitHighest) + 1; left > 0; --left) {
        const u32 to = Rd<u32>(Bld(here, 0xc)) + 4u * Rd<u32>(kLitDirections + 4u * static_cast<u32>(direction));
        const s32 b = Word(kLitGrid + 2 * to);
        if (b != 0 && Rd<u16>(Bld(b, 0x10)) == 0xc7 && Rd<u32>(Bld(b, 0xc)) == to) {
            ++parts;
            here = b;
            if (b == first) {
                Wr<u8>(self + 4, parts != Rd<s32>(kLitParts));
                return static_cast<int>(AlIn(static_cast<u32>(parts), 1));
            }
            direction = FakeMode(direction, Word(Bld(b, 0x12)));
        }
    }
    return static_cast<int>(static_cast<u32>(direction) & ~0xffu);
}

s32 Tier(s32 size) // -1: no row
{
    s32 tier = -1;
    for (const s32 from : {4, 0xc, 0x18, 0x24, 0x3c, 0x64, 0xc8}) {
        tier += size >= from ? 1 : 0;
    }
    return tier;
}

int ModelCheck(u32 self)
{
    const s32 tier = Tier(Rd<s32>(kLitParts));
    const s32 most = tier < 0 ? 0 : Rd<s32>(kLitRows + 20u * static_cast<u32>(tier) + 0x10);
    s32 kept = std::max<s32>(Rd<std::int8_t>(kLitKept), 0);
    if (tier >= 0) {
        kept = std::min(kept, most);
    }
    Wr<u8>(kLitKept, static_cast<u8>(kept));
    Wr<u8>(self + 5, 0);
    const u32 walked = static_cast<u32>(FakeWalk(Self(self)));
    Wr<u8>(self + 6, static_cast<u8>(walked));
    if ((walked & 0xff) == 0 || Rd<u8>(self + 4) != 0) {
        return static_cast<int>(walked & ~0xffu);
    }
    const s32 first = Rd<s32>(kLitFirst);
    const u32 tile = Rd<u32>(kLitStart) + static_cast<u32>(Word(Bld(first, 0x28)) * 228 + Word(Bld(first, 0x26)));
    if (!(Rd<u32>(kLitTerrain + 4 * tile) & 0x40)) {
        return static_cast<int>((static_cast<u32>(first) * 280u) & ~0xffu);
    }
    const bool good = Word(Bld(first, 0x74)) / 100 >= most;
    Wr<u8>(self + 5, good);
    return good;
}

int ModelMonths(u32 self)
{
    int eax = 0;
    for (u32 crop = 0; crop < 6; ++crop) {
        Wr<u8>(self + crop, 0);
        for (u32 at = kLitMonths + 16 * crop; (eax = Rd<s32>(at)) != -1; at += 4) {
            if (eax == Rd<s32>(kLitMonth)) {
                Wr<u8>(self + crop, 1);
                if (Rd<s32>(kLitDay) == 0) {
                    FakeMark(Self(self), static_cast<int>(crop));
                }
            }
        }
    }
    return eax;
}

int ModelMark(u32 self, int crop)
{
    for (int b = 1; b <= Rd<s32>(kLitHighest); ++b) {
        if (Rd<u8>(Bld(b, 0)) != 1 || !(FakeField(Self(self), b) & 0xff)) {
            continue;
        }
        FakeFarm(Self(self), b);
        if (Word(Bld(b, 0x10)) - 0x1d == crop) { // 0x1f: 2, 0x20: 3, 0x21: 4
            Wr<u8>(Bld(b, 0xb7), static_cast<u8>(Rd<u8>(Bld(b, 0xb7)) | 0x80));
        }
    }
    return Rd<s32>(kLitHighest);
}

int ModelSpan(int b, const u32 (&to)[4])
{
    const int m = FakeMain(b);
    const u32 rect = kLitRects + 224u * Rd<u8>(Bld(m, 0xac));
    Wr<u32>(to[0], static_cast<u32>(Word(Bld(m, 6))) + Rd<u32>(rect));
    Wr<u32>(to[1], static_cast<u32>(Word(Bld(m, 8))) + Rd<u32>(rect + 4));
    Wr<u32>(to[2], Rd<u32>(to[0]) + Rd<u32>(rect + 0x20) - 1);
    Wr<u32>(to[3], Rd<u32>(to[1]) + Rd<u32>(rect + 0x24) - 1);
    return static_cast<int>(to[3]);
}

int ModelRefresh(int b)
{
    const int from = FakeMain(b) == b ? b : Word(Bld(b, 0x38));
    const int road = FakeRoad(Word(Bld(b, 6)), Word(Bld(b, 8)), Rd<u8>(Bld(from, 0xac)));
    if (road) {
        Wr<u16>(Bld(b, 0x20), 0);
        Wr<u16>(Bld(b, 0x26), Rd<u16>(0xf13944));
        Wr<u16>(Bld(b, 0x28), Rd<u16>(0xf13940));
    }
    return road;
}

int ModelFlag(int b)
{
    int eax = FakeMain(b);
    bool road = false;
    if (eax == b) {
        eax = Word(Bld(b, 0x26));
        const u32 tile = Rd<u32>(kLitStart) + static_cast<u32>(eax + 228 * Word(Bld(b, 0x28)));
        road = (Rd<u32>(kLitTerrain + 4 * tile) & 0x40) != 0;
    }
    Wr<u16>(Bld(b, 0x18), road ? 100 : 0);
    return road ? 100 : eax;
}

// --- one call each

enum { kWalk, kCheck, kMonths, kMark, kSpan, kRefresh, kFlag };

bool Walk(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kWalk, [] { return zr::CircuitWalk(Self(kLitRing)); }, [](u32) { return ModelWalk(kLitRing); }, what,
                   want);
}
bool CheckRing(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kCheck, [] { return zr::CircuitCheck(Self(kLitRing)); }, [](u32) { return ModelCheck(kLitRing); },
                   what, want);
}
bool Months(const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kMonths, [] { return zr::HarvestMonthsRefresh(Self(kLitCrops)); },
                   [](u32) { return ModelMonths(kLitCrops); }, what, want);
}
bool Mark(int crop, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kMark, [crop] { return zr::HarvestMarkFarms(Self(kLitCrops), crop); },
                   [crop](u32) { return ModelMark(kLitCrops, crop); }, what, want);
}
bool Span(int b, const u32 (&to)[4], const char *what = nullptr, const u32 *want = nullptr)
{
    const auto p = [&to](int k) { return static_cast<int *>(Self(to[k])); };
    return Compare(kSpan, [&] { return zr::Building50TileSpan(b, p(0), p(1), p(2), p(3)); },
                   [&](u32) { return ModelSpan(b, to); }, what, want, {{to[0], 4}, {to[1], 4}, {to[2], 4}, {to[3], 4}});
}
bool Refresh(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kRefresh, [b] { return zr::Building50RoadRefresh(b); }, [b](u32) { return ModelRefresh(b); }, what,
                   want);
}
bool Flag(int b, const char *what = nullptr, const u32 *want = nullptr)
{
    return Compare(kFlag, [b] { return zr::Building50RoadFlag(b); }, [b](u32) { return ModelFlag(b); }, what, want);
}

// --- the states

void ClearGrid()
{
    std::memset(Mem(kLitGrid), 0, 228 * 228 * 2);
}
// A ring of 2 * (w + h) parts, clockwise from its upper left one, 4 tiles apart; the numbers' first in first.
std::vector<int> Ring(int w, int h, int number)
{
    ClearGrid();
    std::vector<int> parts;
    u32 tile = static_cast<u32>(228 * Rnd(4, 60) + Rnd(4, 60));
    const int n = 2 * (w + h);
    for (int i = 0; i < n; ++i) {
        const int direction = i < w ? 2 : (i < w + h ? 4 : (i < 2 * w + h ? 6 : 0));
        const int b = number + 3 * i;
        Wr<u16>(Bld(b, 0x10), 0xc7);
        Wr<u16>(Bld(b, 0x12), static_cast<u16>(direction));
        Wr<u32>(Bld(b, 0xc), tile);
        Wr<u16>(kLitGrid + 2 * tile, static_cast<u16>(b));
        parts.push_back(b);
        tile += 4u * Rd<u32>(kLitDirections + 4u * static_cast<u32>(direction));
    }
    Wr<s32>(kLitFirst, number);
    Wr<s32>(kLitHighest, 3999);
    Wr<s32>(kLitParts, n);
    return parts;
}

void RandomBuildings()
{
    for (u32 a = kLitBuildings; a < kLitBuildings + 4000 * kLitSize; a += 4) {
        Wr<u32>(a, static_cast<u32>(g_rng()));
    }
    for (int b = 0; b < 4000; ++b) {
        Wr<u8>(Bld(b, 0), static_cast<u8>(Pick({0, 1, 1, 1, 2, 3})));
        Wr<s16>(Bld(b, 0x10), static_cast<s16>(Pick({0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0xd9, Rnd(-9, 300)})));
        Wr<s16>(Bld(b, 0x26), static_cast<s16>(Rnd(0, 200)));
        Wr<s16>(Bld(b, 0x28), static_cast<s16>(Rnd(0, 200)));
        Wr<s16>(Bld(b, 0x38), static_cast<s16>(Rnd(-3, 3999)));
    }
    for (u32 t = 0; t < 228 * 228; ++t) {
        Wr<u32>(kLitTerrain + 4 * t, static_cast<u32>(g_rng()));
    }
}

void RandomWalk()
{
    const int w = Rnd(1, 8), h = Rnd(1, 8), n = 2 * (w + h);
    const std::vector<int> parts = Ring(w, h, Rnd(1, 3800));
    Wr<s32>(kLitHighest, Pick({3999, 3999, 3999, n, n - 1, n - 2, 0, -1, Rnd(0, 60)}));
    if (Rnd(0, 1)) {
        Wr<s32>(kLitParts, Pick({n + 1, n - 1, 0, static_cast<int>(g_rng())}));
    }
    const int b = parts[static_cast<std::size_t>(Rnd(0, n - 1))];
    const u32 tile = Rd<u32>(Bld(b, 0xc));
    switch (Rnd(0, 6)) {
    case 0: Wr<u16>(Bld(b, 0x10), static_cast<u16>(Pick({0xc6, 0xc8, 0x1c7}))); break;
    case 1: Wr<u32>(Bld(b, 0xc), tile + 1); break;
    case 2: Wr<u16>(kLitGrid + 2 * tile, static_cast<u16>(Pick({0, -Rnd(1, 50)}))); break;
    case 3: Wr<u16>(Bld(b, 0x12), static_cast<u16>(Rnd(0, 7))); break;
    default: break;
    }
}

// The tile a building names (+0x26, +0x28), one or both of the two below 0 but the tile itself on the map: they are
// signed words, and read as unsigned ones they name a tile far away from it.
void PlaceBelowZero(int b)
{
    const int which = Rnd(1, 3);
    Wr<u32>(kLitStart, static_cast<u32>(Rnd(228 * 10, 228 * 20)));
    Wr<s16>(Bld(b, 0x26), static_cast<s16>((which & 1) ? -Rnd(1, 200) : Rnd(0, 200)));
    Wr<s16>(Bld(b, 0x28), static_cast<s16>((which & 2) ? -Rnd(1, 8) : Rnd(0, 100)));
}

void RandomCheck()
{
    const s32 size =
        Pick({3, 4, 0xb, 0xc, 0x17, 0x18, 0x23, 0x24, 0x3b, 0x3c, 0x63, 0x64, 0xc7, 0xc8, -1, Rnd(0, 250)});
    Wr<s32>(kLitParts, size);
    const int first = Rnd(0, 3999);
    Wr<s32>(kLitFirst, first);
    Wr<u32>(kLitStart, static_cast<u32>(Rnd(0, 228 * 20)));
    if (OneIn(3)) {
        PlaceBelowZero(first);
    }
    Wr<u8>(kLitKept, static_cast<u8>(Pick({0, 5, 200, 127, 128, Rnd(0, 255), Rnd(0, 30)})));
    for (u32 r = 0; r < 7; ++r) {
        Wr<s32>(kLitRows + 20 * r + 0x10, Pick({4, 8, 12, 24, 24, Rnd(0, 30), Rnd(-3, 600)}));
    }
    const s32 tier = Tier(size);
    const s32 most = tier < 0 ? 0 : Rd<s32>(kLitRows + 20u * static_cast<u32>(tier) + 0x10);
    Wr<s16>(Bld(first, 0x74),
            static_cast<s16>(Pick({most * 100, most * 100 - 1, most * 100 + 99, -99, -100, Rnd(-400, 4000)})));
    if (Rnd(0, 2)) {
        const u32 tile = Rd<u32>(kLitStart) + static_cast<u32>(228 * Word(Bld(first, 0x28)) + Word(Bld(first, 0x26)));
        Wr<u32>(kLitTerrain + 4 * tile, Rd<u32>(kLitTerrain + 4 * tile) | 0x40u);
    }
    g_walkAnswer = AlIn(static_cast<u32>(g_rng()), static_cast<u32>(Pick({0, 1, 1, 1, 0x80})));
    g_walkWrong = static_cast<u32>(Pick({0, 0, 0, 1, 0x40}));
    Fill(kLitRing, 16);
}

void RandomCases()
{
    for (int e = 0; e < 3; ++e) {
        g_salt = static_cast<u32>(e);
        RandomBuildings();
        for (int i = 0; i < 100; ++i) {
            RandomCheck();
            CheckRing();
            RandomWalk();
            Walk();
            for (u32 d = 0; d < 6; ++d) {
                Wr<u8>(kLitCrops + d, static_cast<u8>(Rnd(0, 255)));
            }
            Wr<s32>(kLitMonth, Rnd(-1, 11));
            Wr<s32>(kLitDay, Pick({0, 0, 1, -1, Rnd(0, 15)}));
            Months();
            Wr<s32>(kLitHighest, i == 0 ? 3999 : Pick({0, -1, 1, 2, Rnd(1, 90), static_cast<int>(0x80000000u)}));
            Mark(Pick({2, 3, 4, 2, 3, 4, Rnd(-1, 6)}));
            // The four places in any order, now and then two of them the same one.
            const u32 at = 0x8f0000u + 16u * static_cast<u32>(Rnd(0, 9));
            const u32 to[4] = {at + 4u * static_cast<u32>(Rnd(0, 3)), at + 4u * static_cast<u32>(Rnd(0, 3)), at + 16,
                               at + 20};
            g_mainAnswer = Pick({0, Rnd(1, 3999)});
            Span(Rnd(0, 3999), to);
            for (int k = 0; k < 2; ++k) {
                g_mainAnswer = Pick({0, 0, Rnd(1, 3999)});
                g_roadAnswer = static_cast<u32>(Pick({0, 1, 1, 0x100}));
                Refresh(Rnd(1, 3999));
                g_mainAnswer = Pick({0, 0, 0, Rnd(1, 3999)});
                const int flagged = Rnd(1, 3999);
                if (OneIn(3)) {
                    PlaceBelowZero(flagged);
                }
                Flag(flagged);
            }
        }
    }
}

// --- hand-written cases

void HandCases()
{
    u32 want = 0;
    // The walk.
    std::vector<int> parts = Ring(3, 2, 100);
    Wr<u8>(kLitRing + 4, 7);
    want = 0x001; // ten parts, al 1
    Walk("a ring of ten parts, ten asked for", &want);
    Check(Rd<u8>(kLitRing + 4) == 0 && g_made.size() == 10, "circuit_walk: +4 is 0, ten directions asked");
    Wr<s32>(kLitParts, 12);
    Walk("ten parts, twelve asked for", &want);
    Check(Rd<u8>(kLitRing + 4) == 1, "circuit_walk: +4 is 1");
    Wr<s32>(kLitHighest, 9);
    Walk("the highest building 9: ten steps are enough", &want);
    Wr<s32>(kLitHighest, 8);
    want = 0;
    Walk("the highest building 8: one step too few", &want);
    Check(Rd<u8>(kLitRing + 4) == 0, "circuit_walk: +4 is 0 when the steps are used up");
    Wr<u16>(Bld(parts[0], 0x12), 7);
    Wr<s32>(kLitHighest, 3);
    want = 0x100;
    Walk("no way on from the first part: the direction with al 0", &want);

    // The check. Size 0x18 (row 2, number 8).
    Wr<s32>(kLitParts, 0x18);
    Wr<s32>(kLitFirst, 300);
    Wr<u32>(kLitStart, 1000);
    Wr<s16>(Bld(300, 0x26), 10);
    Wr<s16>(Bld(300, 0x28), 2);
    Wr<s16>(Bld(300, 0x74), 800);
    Wr<u32>(kLitTerrain + 4 * (1000 + 10 + 456), 0x40);
    Wr<u8>(kLitKept, 9);
    g_walkAnswer = 0x1801;
    g_walkWrong = 0;
    want = 1;
    CheckRing("a ring that can be used", &want);
    Check(Rd<u8>(kLitKept) == 8 && Rd<u8>(kLitRing + 5) == 1 && Rd<u8>(kLitRing + 6) == 1,
          "circuit_check: the kept byte down to 8, +5 and +6 are 1");
    Wr<s16>(Bld(300, 0x26), -1);
    Wr<s16>(Bld(300, 0x28), 3);
    Wr<u32>(kLitTerrain + 4 * (1000 - 1 + 684), 0x40);
    CheckRing("the road at x -1", &want);
    Wr<s16>(Bld(300, 0x26), 10);
    Wr<s16>(Bld(300, 0x28), -1);
    Wr<u32>(kLitTerrain + 4 * (1000 + 10 - 228), 0x40);
    CheckRing("the road at y -1", &want);
    Wr<s16>(Bld(300, 0x28), 2);
    Wr<s16>(Bld(300, 0x74), 799);
    want = 0;
    CheckRing("+0x74 one below: 7 of 8", &want);
    Check(Rd<u8>(kLitRing + 5) == 0 && Rd<u8>(kLitRing + 6) == 1, "circuit_check: +5 is 0");
    Wr<u32>(kLitTerrain + 4 * (1000 + 10 + 456), 0xffffffbf);
    want = (300u * 280u) & ~0xffu;
    CheckRing("no road", &want);
    g_walkWrong = 1;
    want = 0x1800;
    CheckRing("the wrong number of parts", &want);
    g_walkAnswer = 0x700;
    want = 0x700;
    CheckRing("the walk did not come back", &want);

    // The months: 9, 0, 6, 3, 3, 10.
    Wr<s32>(kLitMonth, 3);
    Wr<s32>(kLitDay, 1);
    want = 0xffffffff;
    Months("month 3, another day", &want);
    Check(g_made.empty() && Rd<u32>(kLitCrops) == 0x01000000 && Rd<u16>(kLitCrops + 4) == 1,
          "harvest_months: the crops 3 and 4, nothing marked");
    Wr<s32>(kLitDay, 0);
    Months("month 3, day 0", &want);
    Check(g_made.size() == 2 && g_made[0] == Made{kLitMarkFn, kLitCrops, {3}} &&
              g_made[1] == Made{kLitMarkFn, kLitCrops, {4}},
          "harvest_months: the crops 3 and 4 marked");

    // The marks: a field of each type and an orchard.
    for (int b = 1; b <= 5; ++b) {
        Wr<u8>(Bld(b, 0), 1);
        Wr<s16>(Bld(b, 0x10), static_cast<s16>(0x1e + b));
        Wr<u8>(Bld(b, 0xb7), 1);
    }
    Wr<s32>(kLitHighest, 5);
    want = 5;
    Mark(3, "crop 3", &want);
    Check(Rd<u8>(Bld(1, 0xb7)) == 1 && Rd<u8>(Bld(2, 0xb7)) == 0x81 && Rd<u8>(Bld(3, 0xb7)) == 1,
          "harvest_mark: only the type 0x20");
    Wr<s32>(kLitHighest, 0);
    want = 0;
    Mark(3, "no buildings", &want);

    // The tiles: direction 1 of a table of the test's own.
    g_mainAnswer = 40;
    Wr<u8>(Bld(40, 0xac), 1);
    Wr<s16>(Bld(40, 6), 20);
    Wr<s16>(Bld(40, 8), -3);
    Wr<s32>(kLitRects + 224, -5);
    Wr<s32>(kLitRects + 228, 2);
    Wr<s32>(kLitRects + 224 + 0x20, 10);
    Wr<s32>(kLitRects + 224 + 0x24, 5);
    const u32 to[4] = {0x8f0000, 0x8f0004, 0x8f0008, 0x8f000c};
    want = 0x8f000c;
    Span(41, to, "the main part's rectangle", &want);
    Check(Rd<s32>(to[0]) == 15 && Rd<s32>(to[1]) == -1 && Rd<s32>(to[2]) == 24 && Rd<s32>(to[3]) == 3,
          "bld50_span: 15, -1 to 24, 3");

    // The road: another part takes the direction of the one before it.
    Wr<s16>(Bld(41, 0x38), 40);
    Wr<u8>(Bld(41, 0xac), 3);
    Wr<s16>(Bld(41, 6), 7);
    Wr<s16>(Bld(41, 8), 9);
    Wr<u16>(Bld(41, 0x20), 5);
    g_roadAnswer = 1;
    want = 1;
    Refresh(41, "another part", &want);
    Check(g_made.size() == 2 && g_made[1] == Made{kLitRoadFn, 0, {7, 9, 1}} && Rd<u16>(Bld(41, 0x20)) == 0 &&
              Rd<u16>(Bld(41, 0x26)) == Rd<u16>(0xf13944) && Rd<u16>(Bld(41, 0x28)) == Rd<u16>(0xf13940),
          "bld50_road: asked with 7, 9 and the direction 1; the tile kept");
    g_mainAnswer = 0;
    Refresh(41, "the main part itself", &want);
    Check(g_made[1] == Made{kLitRoadFn, 0, {7, 9, 3}}, "bld50_road: its own direction 3");

    // The flag.
    Wr<s16>(Bld(41, 0x26), 10);
    Wr<s16>(Bld(41, 0x28), 2);
    Wr<u32>(kLitTerrain + 4 * (1000 + 10 + 456), 0x40);
    want = 100;
    Flag(41, "a road", &want);
    Check(Rd<u16>(Bld(41, 0x18)) == 100, "bld50_road_flag: +0x18 is 100");
    Wr<u32>(kLitTerrain + 4 * (1000 + 10 + 456), 0);
    want = 10;
    Flag(41, "no road", &want);
    Wr<s16>(Bld(41, 0x26), -1);
    Wr<u32>(kLitTerrain + 4 * (1000 - 1 + 456), 0);
    want = 0xffffffff;
    Flag(41, "no road at x -1: the whole of eax is -1", &want);
    Wr<u32>(kLitTerrain + 4 * (1000 - 1 + 456), 0x40);
    want = 100;
    Flag(41, "a road at x -1", &want);
    Wr<s16>(Bld(41, 0x26), 10);
    Wr<s16>(Bld(41, 0x28), -1);
    Wr<u32>(kLitTerrain + 4 * (1000 + 10 - 228), 0x40);
    Flag(41, "a road at y -1", &want);
    g_mainAnswer = 40;
    want = 40;
    Flag(41, "another part", &want);
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl, T = ri::Conv::kThiscall;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const ri::Region mark{kLitBuildings + 0xb7, 1, kLitSize, 4000};
    g_functions = {
        {&zr::kCircuitWalk,
         "circuit_walk",
         0x56f180,
         {0x83, 0xec, 0x10, 0xa1, 0x18, 0x2f, 0x78, 0x00},
         T,
         0,
         10,
         {{0xff80d4, 1}},
         {{O, kLitModeFn}}},
        {&zr::kCircuitCheck,
         "circuit_check",
         0x56f270,
         {0xa1, 0x18, 0x2f, 0x78, 0x00, 0x56, 0x57, 0x83},
         T,
         0,
         27,
         {{0xfe6a5c, 1}, {0xff80d4, 3}},
         {{O, kLitWalkFn}}},
        {&zr::kHarvestMonthsRefresh,
         "harvest_months",
         0x4a9aa0,
         {0x51, 0x53, 0x55, 0x56, 0xbb, 0x88, 0x92, 0x5d},
         T,
         0,
         9,
         {{0xdb68aa, 6}, mark},
         {{O, kLitMarkFn}}},
        {&zr::kHarvestMarkFarms,
         "harvest_mark",
         0x4a9b00,
         {0xa1, 0xf8, 0xeb, 0x91, 0x00, 0x53, 0x55, 0xbd},
         T,
         1,
         15,
         {mark},
         {{O, kLitFieldFn}, {W, kLitFarmFn}}},
        {&zr::kBuilding50TileSpan,
         "bld50_span",
         0x5b02e0,
         {0x8b, 0x44, 0x24, 0x04, 0x56, 0x50, 0xe8, 0x35},
         C,
         5,
         0,
         {},
         {{O, kLitMainFn}}},
        {&zr::kBuilding50RoadRefresh,
         "bld50_road",
         0x5b04f0,
         {0x56, 0x57, 0x8b, 0x7c, 0x24, 0x0c, 0x57, 0x8d},
         C,
         1,
         6,
         {{kLitBuildings + 0x20, 2, kLitSize, 4000}, {kLitBuildings + 0x26, 4, kLitSize, 4000}, {0xf13940, 8}},
         {{O, kLitMainFn}, {O, kLitRoadFn}}},
        {&zr::kBuilding50RoadFlag,
         "bld50_road_flag",
         0x5b0590,
         {0x53, 0x56, 0x8b, 0x74, 0x24, 0x0c, 0x57, 0x56},
         C,
         1,
         4,
         {{kLitBuildings + 0x18, 2, kLitSize, 4000}},
         {{O, kLitMainFn}}},
    };
    Begin(g_functions.size());
    g_parts = {{0x5e4000, 0x5e5000}, {0x642000, 0x643000}, {0x8f0000, 0xa40000}, {0xdb6000, 0xdb8000},
               {0xf13000, 0xf14000}, {0xfe6000, 0xfea000}, {0xff8000, 0xff9000}};
    WriteJump(kLitModeFn, reinterpret_cast<const void *>(&FakeMode));
    WriteJump(kLitWalkFn, reinterpret_cast<const void *>(&FakeWalk));
    WriteJump(kLitMarkFn, reinterpret_cast<const void *>(&FakeMark));
    WriteJump(kLitFieldFn, reinterpret_cast<const void *>(&FakeField));
    WriteJump(kLitFarmFn, reinterpret_cast<const void *>(&FakeFarm));
    WriteJump(kLitMainFn, reinterpret_cast<const void *>(&FakeMain));
    WriteJump(kLitRoadFn, reinterpret_cast<const void *>(&FakeRoad));
    FlushInstructionCache(GetCurrentProcess(), g_memory, kSize);
    // The exe's tables: the eight directions (again 0x100 further, for the fake's answers with a bit above al), the
    // sizes' rows (only +0x10), the crops' months. The rectangles are the test's own.
    const s32 directions[8] = {-228, -227, 1, 229, 228, 227, -1, -229};
    for (u32 d = 0; d < 8; ++d) {
        Wr<s32>(kLitDirections + 4 * d, directions[d]);
        Wr<s32>(kLitDirections + 4 * (0x100 + d), directions[d]);
    }
    const s32 numbers[7] = {4, 4, 8, 8, 12, 12, 24};
    for (u32 r = 0; r < 7; ++r) {
        Wr<s32>(kLitRows + 20 * r + 0x10, numbers[r]);
    }
    const s32 months[6] = {9, 0, 6, 3, 3, 10};
    for (u32 k = 0; k < 6; ++k) {
        for (u32 i = 0; i < 4; ++i) {
            Wr<s32>(kLitMonths + 16 * k + 4 * i, i ? -1 : months[k]);
        }
    }
    CheckRegistrations();
    HandCases();
    for (u32 a = kLitRects; a < kLitRects + 256 * 224; a += 4) {
        if (a < kLitDirections + 4 * 0x100 || a >= kLitDirections + 4 * 0x108) {
            Wr<u32>(a, static_cast<u32>(g_rng()));
        }
    }
    RandomCases();
    return Finish();
}
