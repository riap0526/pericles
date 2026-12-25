// Offline test of games/zeus/reimpl/figure/army_recount (0x4de210, 0x4ddff0, 0x4de080), against what the disassembly of
// Zeus.exe 2.1.4.0 says they do, on a copy of the game's address range with fake callees (no game, no DLL). The test
// places its data at addresses it writes as literals, not the implementation's constants.
//
// Hand-written cases with literals; random states against a second model: eax (two of the functions leave the caller's
// for the army 0), all of the copy's memory, the callees' calls in order, only declared bytes written, every branch
// mark reached; some of the states also with the tables at another place (test_moved_tables.h). Armies of more than
// eight figures are among them (their places run on into the record's other fields). This checks our code against our
// reading of the original; that it is the same as the original is shown by the comparison with the exe's own code and
// in the game.
#include "games/zeus/reimpl/figure/army_recount.h"
#include "games/zeus/reimpl/figure/test_moved_tables.h"

#include <map>

namespace {

using namespace moved_test;
namespace zr = zeus::reimpl;

constexpr u32 kLitRecount = 0x4de210, kLitAdd = 0x4de080, kLitIs33 = 0x569990, kLitIs33Or3b = 0x5699a0;
constexpr u32 kLitGapB = 0x4ffa60, kLitGapA = 0x4ff8d0, kLitSound = 0x5a3d00;
constexpr u32 kLitEventCount = 0x9173f0, kLitEvents = 0x9173f4;

enum Fn { kCount, kLoss, kAdd };

int __cdecl FakeIs33(int kind)
{
    Record(kLitIs33, 0, static_cast<u32>(kind));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(kind), 1), kind == 0x33 ? 1 : 0));
}
int __cdecl FakeIs33Or3b(int kind)
{
    Record(kLitIs33Or3b, 0, static_cast<u32>(kind));
    return static_cast<int>(AlIn(Hash(static_cast<u32>(kind), 2), kind == 0x33 || kind == 0x3b ? 1 : 0));
}
int __cdecl FakeGapB(int building) // with what is at +0xe4 then
{
    Record(kLitGapB, 0, static_cast<u32>(building), BuildingNow<u32>(static_cast<u32>(building), 0xe4));
    return static_cast<int>(BuildingNow<u32>(static_cast<u32>(building), 0x100));
}
int __cdecl FakeGapA(int building)
{
    Record(kLitGapA, 0, static_cast<u32>(building), BuildingNow<u32>(static_cast<u32>(building), 0xe4));
    return static_cast<int>(BuildingNow<u32>(static_cast<u32>(building), 0x104));
}
int __cdecl FakeSound(int number)
{
    Record(kLitSound, 0, static_cast<u32>(number), Rd<u32>(0xef57c8));
    return 0;
}
int __cdecl FakeRecount() // the armies' figures from another byte of the record
{
    Record(kLitRecount, 0);
    for (u32 n = 1; n < 100; ++n) {
        ArmyNow<u8>(n, 0x28) = ArmyNow<u8>(n, 0x67);
    }
    return static_cast<int>(Hash(1, 2));
}
int __cdecl FakeAdd(int army, int amount)
{
    Record(kLitAdd, 0, static_cast<u32>(army), static_cast<u32>(amount));
    return static_cast<int>(Hash(static_cast<u32>(army), static_cast<u32>(amount)));
}

// --- the models, from what the disassembly means

template <typename T> void Add(u32 address, u32 v)
{
    Wr<T>(address, static_cast<T>(Rd<T>(address) + v));
}

int ModelCount()
{
    const bool all = Rd<u32>(0xfeb084) == 0 && Rd<u32>(0xfeb3ec) == 0;
    for (u32 n = 1; n <= 99; ++n) {
        if (Rd<u8>(Army(n, 0)) == 1) {
            if (all || n > 20) {
                std::memset(Mem(Army(n, 8)), 0, 16);
            }
            Wr<u8>(Army(n, 0x28), 0);
            Wr<u8>(Army(n, 3), 1);
            Wr<u32>(Army(n, 0x4a), 0);
        }
    }
    for (u32 a : {0xfeb430u, 0xfeb434u, 0xfeb438u, 0xfeb458u, 0xfeb45cu, 0xfeb460u}) {
        Wr<u32>(a, 0);
    }
    Wr<u32>(0xfe91d2, 0); // two words
    const std::map<int, std::pair<u32, u32>> kinds = {{0x0b, {0xfe91d2, 1}}, {0x0c, {0xfe91d2, 2}},
                                                      {0x0d, {0xfe91d2, 3}}, {0x28, {0xfe91d4, 1}},
                                                      {0x29, {0xfe91d4, 2}}, {0x2a, {0xfe91d4, 3}}};
    for (u32 f = 1; f < g_figures; ++f) {
        if (Rd<u8>(Figure(f, 0x0e)) != 1) {
            continue;
        }
        const int kind = Rd<u8>(Figure(f, 0x0a));
        if (const auto k = kinds.find(kind); k != kinds.end()) {
            Add<u16>(k->second.first, k->second.second);
        }
        else {
            Record(kLitIs33, 0, static_cast<u32>(kind));
            if (kind != 0x33) {
                Record(kLitIs33Or3b, 0, static_cast<u32>(kind));
                if (kind != 0x3b) {
                    continue;
                }
            }
        }
        const s32 army = Rd<s16>(Figure(f, 0x60));
        const u32 a = static_cast<u32>(army);
        Add<u8>(Army(a, 0x28), 1);
        Add<u16>(Army(a, 0x4c), static_cast<u32>(FakeStat(static_cast<int>(f), 1)));
        Add<u16>(Army(a, 0x4a), Rd<u16>(Figure(f, 0x98)));
        if (Rd<u8>(Figure(f, 0x63)) != 1) {
            Wr<u8>(Army(a, 3), 0);
        }
        for (u32 j = 0; (all || army > 20) && j < 8; ++j) {
            if (Rd<u16>(Army(a, 8 + 2 * j)) == 0) {
                Wr<u8>(Figure(f, 0x62), static_cast<u8>(j));
                Wr<u16>(Army(a, 8 + 2 * j), static_cast<u16>(f));
                break;
            }
        }
    }
    std::vector<std::pair<s32, u8>> list; // the events of the armies cleared, over or not
    u32 invading = 0, invaders = 0, own = 0, ownFigures = 0;
    for (u32 n = 1; n <= 99; ++n) {
        if (Rd<u8>(Army(n, 0)) != 1 || Rd<u8>(Army(n, 0x69)) != 0) {
            continue;
        }
        const u32 figures = Rd<u8>(Army(n, 0x28));
        const u32 dword94 = Rd<u32>(Army(n, 0x94));
        if (Rd<u8>(Army(n, 0x42)) == 0 && dword94 == 0) {
            if (figures > 0) {
                ++invading;
                invaders += figures;
                continue;
            }
            const s32 event = Rd<s16>(Army(n, 0x78));
            const auto same = [event](const std::pair<s32, u8> &e) { return e.first == event; };
            if (std::none_of(list.begin(), list.end(), same)) {
                Wr<u8>(0xdb69c0 + static_cast<u32>(list.size()), 1);
                Wr<s32>(0xdb6a24 + static_cast<u32>(list.size()) * 4, event);
                list.push_back({event, 1});
            }
            std::memset(Mem(Army(n, 0)), 0, kLitArmySize);
            continue;
        }
        if (figures == 0) {
            continue;
        }
        const s16 before = Rd<s16>(Army(n, 0x5a));
        Wr<s16>(Army(n, 0x5a), 1);
        for (u32 j = 0; j < figures; ++j) {
            const s32 g = Rd<s16>(Army(n, 8 + 2 * j)); // the word the loop may have written among them
            if (g != 0 && Rd<u8>(Figure(static_cast<u32>(g), 0x11)) != 8) {
                Wr<s16>(Army(n, 0x5a), 0);
            }
            const u32 kind = Rd<u8>(Figure(static_cast<u32>(g), 0x0a));
            if (dword94 == 0 && kind >= 0x0b && kind <= 0x0d) {
                Add<u32>(0xfeb430 + (kind - 0x0b) * 4, 1);
                Add<u32>(0xfeb458 + (kind - 0x0b) * 4, Rd<u8>(Army(n, 3)) == 0 ? 1 : 0);
            }
        }
        const s16 rest = Rd<s16>(Army(n, 0x5a));
        if (rest != 0) {
            Wr<u8>(Army(n, 0x43), 1);
        }
        ++own;
        ownFigures += figures;
        if (Rd<u16>(Army(n, 4)) == 0x0d) {
            if (before == 0 && rest == 1) {
                Record(kLitSound, 0, 0x9e, ownFigures);
            }
            ownFigures += figures / 2;
        }
    }
    Wr<u32>(0xef57d4, invading);
    Wr<u32>(0xef57d0, invaders);
    Wr<u32>(0xef57cc, own);
    Wr<u32>(0xef57c8, ownFigures);

    s32 left = static_cast<s32>(Rd<u32>(0xfeb460) + Rd<u32>(0xfeb45c));
    const s32 highest = Rd<s32>(kLitHighest);
    for (s32 i = 0; i <= highest; ++i) {
        const u32 b = static_cast<u32>(i);
        const s16 type = Rd<s16>(Building(b, 0x10));
        if (Rd<u8>(Building(b, 0)) != 1 || type < 9 || type > 14) {
            continue;
        }
        const u32 p = static_cast<u32>(FakeGapB(i)), q = static_cast<u32>(FakeGapA(i));
        const s32 wants = static_cast<s32>(p + q);
        Wr<s32>(Building(b, 0xe4), std::min(wants, left));
        if (wants <= left) {
            left = static_cast<s32>(static_cast<u32>(left) - static_cast<u32>(wants));
        }
    }
    u32 eax = static_cast<u32>(highest);
    u8 sides = 0, marked = 0, sum = 0;
    for (u32 n = 1; n <= 99; ++n) {
        if (Rd<u8>(Army(n, 0)) != 1) {
            continue;
        }
        const u8 figures = Rd<u8>(Army(n, 0x28));
        if (Rd<u8>(Army(n, 0x42)) != 0) {
            ++sides;
            marked = static_cast<u8>(marked + (Rd<u8>(Army(n, 0x67)) != 0 && figures > 0 ? 1 : 0));
            sum = static_cast<u8>(sum + figures);
            eax = AlIn(eax, sum);
            continue;
        }
        eax = static_cast<u32>(list.size());
        for (std::size_t k = 0; k < list.size(); ++k) {
            if (list[k].first == Rd<s16>(Army(n, 0x78))) {
                list[k].second = 0;
                Wr<u8>(0xdb69c0 + static_cast<u32>(k), 0);
            }
        }
    }
    Wr<u8>(0xfeb0bb, sides);
    Wr<u8>(0xfeb0bc, sides);
    Wr<u8>(0xfeb0bd, marked);
    Wr<u8>(0xfeb0b6, marked);
    Wr<u8>(0xfeb0bf, sum);
    for (const auto &[event, over] : list) {
        eax = AlIn(eax, over);
        if (over == 0) {
            continue;
        }
        eax = static_cast<u32>(event);
        if (event == 0x8c || (event >= 0 && event < Rd<s32>(kLitEventCount))) {
            eax = kLitEvents + static_cast<u32>(event) * 124; // the event 0x8c is at 0x91b7c4
            Wr<u8>(eax + 0x32, 0);
        }
    }
    return static_cast<int>(eax);
}

int ModelLoss(u32 entry, int army)
{
    if (army == 0) {
        return static_cast<int>(entry);
    }
    FakeRecount();
    const int figures = Rd<u8>(Army(static_cast<u32>(army), 0x28));
    const int losses[] = {30, 30, 30, 30, 25, 18, 12, 8, 5}; // by the figures left, 8 or more the last
    const int loss = losses[std::min(figures, 8)];
    return FakeAdd(army, -loss);
}

int ModelAdd(u32 entry, int army, int amount)
{
    if (army == 0) {
        return static_cast<int>(entry);
    }
    const u32 a = static_cast<u32>(army);
    if (Rd<u32>(Army(a, 0x94)) == 0) {
        const s16 v = static_cast<s16>(static_cast<u16>(Rd<u16>(Army(a, 0x2c)) + static_cast<u32>(amount)));
        Wr<s16>(Army(a, 0x2c), std::clamp<s16>(v, 0, 100));
    }
    return static_cast<int>(a * 156);
}

// --- the states

int Kind()
{
    return Pick({0x0b, 0x0b, 0x0c, 0x0c, 0x0d, 0x0d, 0x28, 0x29, 0x2a, 0x33, 0x3b, 0x0a, 0x0e, 0x27, 0x2b, 0xff});
}

void ClearAll() // nothing in use anywhere
{
    std::memset(Mem(0x9173f0), 0, 0x4a00);
    std::memset(Mem(kLitBuildings), 0, 64 * kLitBuildingSize);
    std::memset(Mem(0xdb6900), 0, 0xe7c000 - 0xdb6900);
    std::memset(Mem(0xef5700), 0, 0x100);
    std::memset(Mem(0xfe9100), 0, 0x200);
    std::memset(Mem(0xfeb000), 0, 0x500);
    Wr<s32>(kLitHighest, -1);
}

void RandomState()
{
    g_salt = static_cast<u32>(g_rng());
    const bool few = OneIn(4); // only the crowded armies in use, so that now and then none is cleared
    Wr<u32>(0xfeb084, static_cast<u32>(Pick({0, 0, 0, 1, 0x10000})));
    Wr<u32>(0xfeb3ec, static_cast<u32>(Pick({0, 0, 0, 1, 0x10000})));
    Fill(0xdb69c0, 496);
    Fill(0xef57c8, 16);
    Fill(0xfe91d2, 4);
    Fill(0xfeb0b0, 32);
    Fill(0xfeb430, 0x40);
    for (u32 n = 0; n < 102; ++n) {
        // Every word a figure's number, as an army of many figures reads them.
        for (u32 at = 0; at < kLitArmySize; at += 2) {
            Wr<s16>(Army(n, at), static_cast<s16>(OneIn(3) ? 0 : Rnd(-40, 2100)));
        }
        const bool crowd = n == 3 || n == 20 || n == 21 || n == 40 || n == 99;
        Wr<u8>(Army(n, 0), static_cast<u8>(!few ? Pick({1, 1, 1, 0, 2}) : crowd ? Rnd(0, 1) : 0));
        Wr<u16>(Army(n, 4), static_cast<u16>(Pick({0x0d, 0x0d, 1, 0x010d})));
        Wr<u16>(Army(n, 0x28), static_cast<u16>(Rnd(0, 255)));
        Wr<u16>(Army(n, 0x42), static_cast<u16>(Pick({0, 0, 1, 1, 0x80})));
        Wr<u16>(Army(n, 0x5a), static_cast<u16>(Pick({0, 0, 1, 0x100})));
        Wr<u8>(Army(n, 0x67), static_cast<u8>(Pick({0, 1, 0x80})));
        Wr<u8>(Army(n, 0x69), static_cast<u8>(Pick({0, 0, 0, 0, 1})));
        Wr<u8>(Army(n, 0x6a), static_cast<u8>(Pick({0, 10, 11, 0x90})));
        Wr<s16>(Army(n, 0x78), static_cast<s16>(Pick({Rnd(0, 12), 0x8c, -1, -32768, 149, 32767})));
        Wr<u32>(Army(n, 0x94), static_cast<u32>(Pick({0, 0, 0, 0x10000})));
        if (n > 0 && OneIn(3)) { // at least the first places filled or not
            Wr<u32>(Army(n, 8), 0);
        }
    }
    for (u32 f = 0; f < 2110; ++f) {
        Wr<u8>(Figure(f, 0x0e), 0);
        Wr<u8>(Figure(f, 0x0a), static_cast<u8>(OneIn(4) ? Rnd(0, 255) : Kind()));
        Wr<u8>(Figure(f, 0x11), static_cast<u8>(OneIn(12) ? Rnd(0, 255) : 8));
    }
    int inArmy[100] = {};
    const int soldiers = Rnd(0, 160);
    const bool crowded = few || OneIn(3);
    for (int i = 0; i < soldiers; ++i) {
        const u32 f = i == 0 ? 1 : i == 1 ? 1999 : static_cast<u32>(Rnd(1, 1999));
        int army = crowded ? Pick({0, 3, 20, 21, 40, 99}) : Rnd(0, 99);
        if (inArmy[army] >= 26) { // so that the places read stay among the words above
            army = Rnd(1, 99);
        }
        if (inArmy[army] >= 26 || Rd<u8>(Figure(f, 0x0e)) != 0) {
            continue;
        }
        ++inArmy[army];
        Wr<u8>(Figure(f, 0x0e), static_cast<u8>(Pick({1, 1, 1, 1, 1, 2, 0xff})));
        Wr<u8>(Figure(f, 0x0a), static_cast<u8>(Kind()));
        Wr<s16>(Figure(f, 0x60), static_cast<s16>(army));
        Wr<u16>(Figure(f, 0x62), static_cast<u16>(Pick({0x01ff, 0x01ff, 0x01ff, 0x01ff, 0x00ff, 0x02ff})));
        Wr<u32>(Figure(f, 0x98), static_cast<u32>(g_rng()));
        Wr<u32>(Figure(f, kStatAnswer), static_cast<u32>(g_rng()));
    }
    Wr<s32>(kLitHighest, Pick({-1, 0, 1, 40, Rnd(0, 40)}));
    for (u32 b = 0; b < 42; ++b) {
        Wr<u8>(Building(b, 0), static_cast<u8>(Pick({1, 1, 1, 0, 2})));
        Wr<s16>(Building(b, 0x10), static_cast<s16>(Pick({8, 9, 0x0e, 0x0f, Rnd(9, 14), Rnd(9, 14), -32760, 0x0109})));
        Wr<u32>(Building(b, 0xe4), static_cast<u32>(g_rng()));
        Wr<s32>(Building(b, 0x100), Pick({0, 1, 2, 8, -3}));
        Wr<s32>(Building(b, 0x104), Pick({0, 1, 2, 8, -3}));
    }
    Wr<s32>(kLitEventCount, Pick({0, -1, 5, 140, 150}));
    for (u32 e = 0; e < 150; ++e) {
        Wr<u32>(kLitEvents + e * 124 + 0x30, 0x7f7f7f7f);
    }
}

void Case(Fn f, int a = 0, int b = 0, const char *what = nullptr, const u32 *want = nullptr, bool moved = false)
{
    const std::function<int()> ours = [f, a, b] {
        return f == kCount ? zr::ArmiesRecount() : f == kLoss ? zr::ArmyMoraleLossOnDeath(a) : zr::ArmyMoraleAdd(a, b);
    };
    const auto model = [f, a, b](u32 eax) {
        return f == kCount ? ModelCount() : f == kLoss ? ModelLoss(eax, a) : ModelAdd(eax, a, b);
    };
    Compare(f, moved ? [&ours] { return WithMovedTables(ours); } : ours, model, what, want);
}

void RandomCases()
{
    ClearAll();
    for (int e = 0; e < 1200; ++e) {
        RandomState();
        Case(kCount, 0, 0, nullptr, nullptr, e % 20 == 0);
    }
    for (int e = 0; e < 1200; ++e) {
        for (int k = 0; k < 4; ++k) {
            const u32 n = static_cast<u32>(Rnd(0, 101));
            Wr<u8>(Army(n, 0x28), static_cast<u8>(Rnd(0, 10)));
            Wr<u8>(Army(n, 0x67), static_cast<u8>(OneIn(8) ? Rnd(0, 255) : Rnd(0, 10)));
            Wr<s16>(Army(n, 0x2c), static_cast<s16>(OneIn(4) ? Rnd(-32768, 32767) : Rnd(0, 100)));
            Wr<u32>(Army(n, 0x94), static_cast<u32>(Pick({0, 0, 0, 0x1000000})));
        }
        // The armies 100 and 101 are read past the table's end, where the figures' free list begins.
        const int army = OneIn(12) ? 0 : OneIn(12) ? Rnd(100, 101) : Rnd(1, 99);
        Case(kLoss, army, 0, nullptr, nullptr, e % 40 == 0);
        const int written = army >= 100 ? 0 : army; // it writes: only the armies declared
        Case(kAdd, written, OneIn(4) ? static_cast<int>(g_rng()) : Rnd(-101, 101), nullptr, nullptr, e % 40 == 1);
    }
}

void PutFigure(u32 f, u8 kind, s16 army)
{
    Wr<u8>(Figure(f, 0x0e), 1);
    Wr<u8>(Figure(f, 0x0a), kind);
    Wr<s16>(Figure(f, 0x60), army);
    Wr<u8>(Figure(f, 0x63), 1);
    Wr<u8>(Figure(f, 0x11), 8);
    Wr<u32>(Figure(f, kStatAnswer), 0x10007);
    Wr<u32>(Figure(f, 0x98), 0x5000a);
}

void HandCases()
{
    ClearAll();
    // The city's own army 3 with the figures 5 (0xc) and 9 (0xd, its +0x63 0), the invading army 30 with one (0x29),
    // the invading army 31 without any: its event 7 is over; the army 32 like it, but the army 30 has its event 8.
    for (u32 n : {3u, 30u, 31u, 32u}) {
        Wr<u8>(Army(n, 0), 1);
    }
    Wr<u8>(Army(3, 0x42), 1);
    Wr<u16>(Army(3, 4), 0x0d);
    Wr<s16>(Army(30, 0x78), 8);
    Wr<s16>(Army(31, 0x78), 7);
    Wr<s16>(Army(32, 0x78), 8);
    PutFigure(5, 0x0c, 3);
    PutFigure(9, 0x0d, 3);
    Wr<u8>(Figure(9, 0x63), 0);
    PutFigure(12, 0x29, 30);
    Wr<s32>(kLitEventCount, 9);
    Wr<u8>(kLitEvents + 7 * 124 + 0x32, 1);
    Wr<u8>(kLitEvents + 8 * 124 + 0x32, 1);
    // Two soldiers for the houses: 1 wants 1, 2 wants 3 and 3 wants 5, and both get the one that is left.
    Wr<s32>(kLitHighest, 3);
    for (u32 b = 1; b <= 3; ++b) {
        Wr<u8>(Building(b, 0), 1);
        Wr<s16>(Building(b, 0x10), 0x0d);
        Wr<u32>(Building(b, 0x100), b - 1);
        Wr<u32>(Building(b, 0x104), b);
    }
    const u32 want = kLitEvents + 7 * 124; // the list's last, the event 8, is not over: al 0
    const u32 wantLast = want & 0xffffff00u;
    Case(kCount, 0, 0, "companies_count: two armies, one cleared with its event, one whose event goes on", &wantLast);
    Check(Rd<u8>(Army(3, 0x28)) == 2 && Rd<u16>(Army(3, 8)) == 5 && Rd<u16>(Army(3, 10)) == 9 &&
              Rd<u16>(Army(3, 0x4a)) == 20 && Rd<u16>(Army(3, 0x4c)) == 14 && Rd<u8>(Army(3, 3)) == 0 &&
              Rd<u16>(Army(3, 0x5a)) == 1 && Rd<u8>(Army(3, 0x43)) == 1 && Rd<u8>(Figure(9, 0x62)) == 1,
          "companies_count: the army 3 has 2 figures, 5 and 9, 20 and 14, and its +3 is 0");
    Check(Rd<u8>(Army(31, 0)) == 0 && Rd<u8>(Army(32, 0)) == 0 && Rd<u8>(kLitEvents + 7 * 124 + 0x32) == 0 &&
              Rd<u8>(kLitEvents + 8 * 124 + 0x32) == 1,
          "companies_count: the armies 31 and 32 cleared, the event 7 over, 8 not");
    Check(Rd<u16>(0xfe91d2) == 5 && Rd<u16>(0xfe91d4) == 2 && Rd<u32>(0xef57c8) == 3 && Rd<u32>(0xef57cc) == 1 &&
              Rd<u32>(0xef57d0) == 1 && Rd<u32>(0xef57d4) == 1 && Rd<u32>(0xfeb45c) == 1 && Rd<u32>(0xfeb460) == 1,
          "companies_count: the city's counts");
    Check(Rd<u32>(Building(1, 0xe4)) == 1 && Rd<u32>(Building(2, 0xe4)) == 1 && Rd<u32>(Building(3, 0xe4)) == 1,
          "companies_count: the house that gets the last soldier does not use him up");
    Check(g_made.size() == 10 && g_made[3].who == kLitSound && g_made[4].who == kLitGapB && g_made[5].who == kLitGapA,
          "companies_count: the values of 3 figures, the sound, then each house asked twice, 0x4ffa60 first");
    // Eleven figures in the army 21: the last three have no place, and what follows the places is read instead.
    ClearAll();
    Wr<u8>(Army(21, 0), 1);
    Wr<u8>(Army(21, 0x42), 1);
    for (u32 f = 100; f < 111; ++f) {
        PutFigure(f, 0x0b, 21);
    }
    Wr<u16>(Army(21, 0x18), 100); // read as the ninth figure; the tenth and the eleventh are figure 0
    Case(kCount, 0, 0, "companies_count: eleven figures in one army");
    Check(Rd<u8>(Army(21, 0x28)) == 11 && Rd<u32>(0xfeb430) == 9 && Rd<u16>(Army(21, 0x16)) == 107,
          "companies_count: 9 soldiers counted of 11, the word after the places among them");
    // 257 figures in one army: the byte that counts them wraps to 1, and one place is read. (Armies of 33 .. 255 are
    // not tried: their places run on into the record's own sums, any 16-bit number, and a figure of such a number lies
    // up to 12 MB from the table, outside this copy of the game's range.)
    ClearAll();
    Wr<u8>(Army(21, 0), 1);
    Wr<u8>(Army(21, 0x42), 1);
    for (u32 f = 100; f < 357; ++f) {
        PutFigure(f, 0x0b, 21);
    }
    Case(kCount, 0, 0, "companies_count: 257 figures in one army");
    Check(Rd<u8>(Army(21, 0x28)) == 1 && Rd<u16>(0xfe91d2) == 257 && Rd<u32>(0xfeb430) == 1 && Rd<u8>(0xfeb0bf) == 1,
          "companies_count: counted as 1, but each of them in the city's own count");
    // Twelve armies of 24: 288 figures, 32 in the byte 0xfeb0bf.
    ClearAll();
    for (u32 n = 30; n < 42; ++n) {
        Wr<u8>(Army(n, 0), 1);
        Wr<u8>(Army(n, 0x42), 1);
        for (u32 k = 0; k < 24; ++k) {
            PutFigure(1 + (n - 30) * 24 + k, 0x33, static_cast<s16>(n));
        }
    }
    Case(kCount, 0, 0, "companies_count: 288 figures in twelve armies");
    Check(Rd<u8>(0xfeb0bf) == 32 && Rd<u8>(0xfeb0bb) == 12 && Rd<u32>(0xef57c8) == 288,
          "companies_count: the byte 0xfeb0bf wraps, the dword 0xef57c8 does not");
    // An event over although an army of the city's own has it.
    ClearAll();
    for (u32 n : {3u, 30u}) {
        Wr<u8>(Army(n, 0), 1);
        Wr<s16>(Army(n, 0x78), 7);
    }
    Wr<u8>(Army(3, 0x42), 1);
    PutFigure(5, 0x0c, 3);
    Wr<s32>(kLitEventCount, 9);
    Wr<u8>(kLitEvents + 7 * 124 + 0x32, 1);
    Case(kCount, 0, 0, "companies_count: the city's own army with the event of the one cleared");
    Check(Rd<u8>(kLitEvents + 7 * 124 + 0x32) == 0, "companies_count: the event is over");
    // More figures than the game has room for, in tables moved and grown.
    ClearAll();
    g_figures = 2100;
    Wr<u8>(Army(99, 0), 1);
    Wr<u8>(Army(99, 0x42), 1);
    PutFigure(2099, 0x0b, 99);
    Case(kCount, 0, 0, "companies_count: the figure 2099 of a larger table", nullptr, true);
    Check(Rd<u16>(Army(99, 8)) == 2099, "companies_count: it is in its army");
    g_figures = 2000;

    ClearAll();
    Wr<s16>(Army(7, 0x2c), 50);
    const u32 at7 = 7 * 156;
    Case(kAdd, 7, 0x7fff0014, "morale_add: 20 on 50, the amount's upper half not used", &at7);
    Check(Rd<s16>(Army(7, 0x2c)) == 70, "morale_add: 70");
    Case(kAdd, 7, 31, "morale_add: above 100", &at7);
    Check(Rd<s16>(Army(7, 0x2c)) == 100, "morale_add: 100");
    Case(kAdd, 7, 32700, "morale_add: a sum past 32767 is below 0", &at7);
    Check(Rd<s16>(Army(7, 0x2c)) == 0, "morale_add: 0");
    Wr<u8>(Army(7, 0x67), 6);
    Case(kLoss, 7, 0, "morale_loss: 6 left");
    Check(g_made.size() == 2 && g_made[1].args[0] == 7 && g_made[1].args[1] == static_cast<u32>(-12),
          "morale_loss: the recount first, then -12");
    Wr<u8>(Army(100, 0x28), 200);
    Case(kLoss, 100, 0, "morale_loss: the army 100, past the table's end");
    Check(g_made.size() == 2 && g_made[1].args[0] == 100 && g_made[1].args[1] == static_cast<u32>(-5),
          "morale_loss: its byte read as a number of figures");
}

} // namespace

int main()
{
    const ri::Conv C = ri::Conv::kCdecl;
    const ri::CalleeKind O = ri::CalleeKind::kOurs, W = ri::CalleeKind::kTwice;
    const std::vector<ri::Region> recount = {{kLitArmies, 0x9c, 0x9c, 100},
                                             {kLitFigures + 0x62, 1, 0x184, 2000},
                                             {kLitBuildings + 0xe4, 4, 0x118, 4000},
                                             {kLitEvents + 0x32, 1, 124, 150},
                                             {0xdb69c0, 99},
                                             {0xdb6a24, 396},
                                             {0xef57c8, 16},
                                             {0xfe91d2, 4},
                                             {0xfeb0b6, 1},
                                             {0xfeb0bb, 3},
                                             {0xfeb0bf, 1},
                                             {0xfeb430, 12},
                                             {0xfeb458, 12},
                                             {0x91ea0c, 4}};
    g_functions = {
        {&zr::kArmiesRecount,
         "companies_count",
         kLitRecount,
         {0x83, 0xec, 0x08, 0xa1, 0x84, 0xb0, 0xfe, 0x00},
         C,
         0,
         140,
         recount,
         {{O, kLitIs33}, {O, kLitIs33Or3b}, {W, kLitStatFn}, {W, kLitSound}, {O, kLitGapB}, {O, kLitGapA}}},
        {&zr::kArmyMoraleLossOnDeath,
         "morale_loss",
         0x4ddff0,
         {0x83, 0xec, 0x20, 0x56, 0x8b, 0x74, 0x24, 0x28},
         C,
         1,
         6,
         recount,
         {{O, kLitRecount}, {O, kLitAdd}}},
        {&zr::kArmyMoraleAdd,
         "morale_add",
         kLitAdd,
         {0x8b, 0x4c, 0x24, 0x04, 0x85, 0xc9, 0x74, 0x4a},
         C,
         2,
         8,
         {{kLitArmies + 0x2c, 2, 0x9c, 100}},
         {}},
    };
    Begin(g_functions.size());
    g_parts = {{0x917000, 0x91f000}, {0x92e000, 0x932000}, {0xdb6000, 0xe7c000},
               {0xef5000, 0xef6000}, {0xfe9000, 0xfea000}, {0xfeb000, 0xfec000}};
    WriteJump(kLitRecount, reinterpret_cast<const void *>(&FakeRecount));
    WriteJump(kLitAdd, reinterpret_cast<const void *>(&FakeAdd));
    WriteJump(kLitIs33, reinterpret_cast<const void *>(&FakeIs33));
    WriteJump(kLitIs33Or3b, reinterpret_cast<const void *>(&FakeIs33Or3b));
    WriteJump(kLitStatFn, reinterpret_cast<const void *>(&FakeStat));
    WriteJump(kLitGapB, reinterpret_cast<const void *>(&FakeGapB));
    WriteJump(kLitGapA, reinterpret_cast<const void *>(&FakeGapA));
    WriteJump(kLitSound, reinterpret_cast<const void *>(&FakeSound));
    CheckRegistrations();
    HandCases();
    RandomCases();
    Check(g_movedRuns > 100, "some of the calls with the tables at another place");
    return Finish();
}
